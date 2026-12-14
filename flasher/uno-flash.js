// 在浏览器里用 Web Serial 给 Arduino UNO 烧录 .hex（和 avrdude -c arduino 一样走 STK500v1 协议，UNO 的 optiboot 引导程序）。
// 浏览器和 Node 都能加载：解析 hex、协议部分不依赖浏览器；SerialIO 只在浏览器里用。

const STK = { OK: 0x10, INSYNC: 0x14, EOP: 0x20, GET_SYNC: 0x30, ENTER: 0x50, LEAVE: 0x51,
  LOAD_ADDR: 0x55, PROG_PAGE: 0x64, READ_PAGE: 0x74, READ_SIGN: 0x75 };
export const PAGE = 128;                       // ATmega328P 一页 128 字节
export const MAX_APP = 32256;                  // 32 KB 减去 optiboot 占的 512 字节
const SIGS = { "1e950f": "ATmega328P", "1e9514": "ATmega328" };
const sleep = ms => new Promise(r => setTimeout(r, ms));
const hex = b => [...b].map(x => x.toString(16).padStart(2, "0")).join("");

// Intel HEX → 从地址 0 开始的连续字节（中间空洞填 0xFF）
export function parseHex(text) {
  const mem = new Uint8Array(MAX_APP).fill(0xff);
  let base = 0, end = 0;
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.trim();
    if (!line) continue;
    if (line[0] !== ":") throw new Error("hex 格式错误 / bad hex line: " + line.slice(0, 20));
    const b = Uint8Array.from(line.slice(1).match(/../g), h => parseInt(h, 16));
    if (b.reduce((s, x) => s + x, 0) & 0xff) throw new Error("hex 校验和错误 / hex checksum error");
    const len = b[0], addr = (b[1] << 8) | b[2], type = b[3];
    if (type === 0) {
      const a = base + addr;
      if (a + len > MAX_APP) throw new Error("程序太大 / program too large");
      mem.set(b.subarray(4, 4 + len), a);
      end = Math.max(end, a + len);
    } else if (type === 1) break;
    else if (type === 2) base = ((b[4] << 8) | b[5]) << 4;
    else if (type === 4) base = ((b[4] << 8) | b[5]) << 16;
  }
  if (!end) throw new Error("hex 里没有数据 / empty hex");
  return mem.slice(0, end);
}

// 浏览器 Web Serial 的读写封装：后台一直读，read(n) 等够 n 个字节或超时
export class SerialIO {
  constructor(port) { this.port = port; this.buf = []; this.waiter = null; this.closed = false; }
  start() {
    this.reader = this.port.readable.getReader();
    this.loop = (async () => {
      try {
        for (;;) {
          const { value, done } = await this.reader.read();
          if (done) break;
          for (const x of value) this.buf.push(x);
          if (this.waiter) this.waiter();
        }
      } catch (e) { /* 取消读取时会抛异常，忽略 */ }
    })();
  }
  clear() { this.buf.length = 0; }
  async write(bytes) {
    const w = this.port.writable.getWriter();
    try { await w.write(Uint8Array.from(bytes)); } finally { w.releaseLock(); }
  }
  async read(n, timeout = 1000) {
    const t0 = Date.now();
    while (this.buf.length < n) {
      const left = timeout - (Date.now() - t0);
      if (left <= 0) break;
      await new Promise(r => { this.waiter = r; setTimeout(r, Math.min(left, 50)); });
      this.waiter = null;
    }
    return Uint8Array.from(this.buf.splice(0, Math.min(n, this.buf.length)));
  }
  async stop() {
    try { await this.reader.cancel(); } catch (e) {}
    try { await this.loop; } catch (e) {}
    try { this.reader.releaseLock(); } catch (e) {}
  }
}

// STK500v1 编程器。io 需要 write(bytes)、read(n, timeout)、clear()
export class Stk500 {
  constructor(io, log = () => {}) { this.io = io; this.log = log; }
  async cmd(bytes, nReply = 0, timeout = 1000) {
    await this.io.write(bytes);
    const r = await this.io.read(nReply + 2, timeout);
    if (r.length !== nReply + 2 || r[0] !== STK.INSYNC || r[r.length - 1] !== STK.OK)
      throw new Error("没有应答 / no response (" + hex(r) + ")");
    return r.subarray(1, 1 + nReply);
  }
  async sync(tries = 12) {
    for (let i = 0; i < tries; i++) {
      this.io.clear();
      await this.io.write([STK.GET_SYNC, STK.EOP]);
      const r = await this.io.read(2, 250);
      if (r.length === 2 && r[0] === STK.INSYNC && r[1] === STK.OK) { this.io.clear(); return; }
      await sleep(50);
    }
    throw new Error("NOSYNC");
  }
  async signature() {
    const s = hex(await this.cmd([STK.READ_SIGN, STK.EOP], 3));
    if (!SIGS[s]) throw new Error("芯片不是 ATmega328P / unexpected chip signature " + s);
    return SIGS[s];
  }
  async loadAddr(byteAddr) {
    const w = byteAddr >> 1;                    // STK500 用字地址
    await this.cmd([STK.LOAD_ADDR, w & 0xff, w >> 8, STK.EOP]);
  }
  async writePage(addr, data) {
    await this.loadAddr(addr);
    await this.cmd([STK.PROG_PAGE, data.length >> 8, data.length & 0xff, 0x46, ...data, STK.EOP], 0, 2000);
  }
  async readPage(addr, n) {
    await this.loadAddr(addr);
    return this.cmd([STK.READ_PAGE, n >> 8, n & 0xff, 0x46, STK.EOP], n, 2000);
  }
  // 写入并校验；onProgress(阶段 'write'|'verify', 0..1)
  async program(image, onProgress = () => {}) {
    await this.cmd([STK.ENTER, STK.EOP]);
    const pages = Math.ceil(image.length / PAGE);
    for (let p = 0; p < pages; p++) {
      const chunk = new Uint8Array(PAGE).fill(0xff);
      chunk.set(image.subarray(p * PAGE, (p + 1) * PAGE));
      await this.writePage(p * PAGE, chunk);
      onProgress("write", (p + 1) / pages);
    }
    for (let p = 0; p < pages; p++) {
      const n = Math.min(PAGE, image.length - p * PAGE);
      const got = await this.readPage(p * PAGE, n);
      for (let i = 0; i < n; i++)
        if (got[i] !== image[p * PAGE + i])
          throw new Error(`校验失败 / verify failed at 0x${(p * PAGE + i).toString(16)}`);
      onProgress("verify", (p + 1) / pages);
    }
    await this.cmd([STK.LEAVE, STK.EOP]);
  }
}

// 浏览器入口：选好的 port + hex 文本 → 烧录。复位方式和 avrdude 一样拉一下 DTR/RTS
export async function flashUno(port, hexText, { onLog = () => {}, onProgress = () => {}, baudRate = 115200 } = {}) {
  const image = parseHex(hexText);
  onLog(`hex: ${image.length} B`);
  await port.open({ baudRate });
  const io = new SerialIO(port);
  io.start();
  try {
    const stk = new Stk500(io, onLog);
    let ok = false;
    for (let attempt = 0; attempt < 3 && !ok; attempt++) {
      onLog("reset");
      await port.setSignals({ dataTerminalReady: false, requestToSend: false });
      await sleep(250);
      await port.setSignals({ dataTerminalReady: true, requestToSend: true });
      await sleep(60);
      try { await stk.sync(); ok = true; } catch (e) { onLog("sync retry"); }
    }
    if (!ok) throw new Error("NOSYNC");
    onLog("chip: " + await stk.signature());
    await stk.program(image, onProgress);
    onLog("done");
    return image.length;
  } finally {
    await io.stop();
    try { await port.close(); } catch (e) {}
  }
}
