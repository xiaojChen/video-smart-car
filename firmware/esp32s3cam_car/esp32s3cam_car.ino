/*
 * DevDomi ESP32-S3-CAM 小车：视频图传 + 手机网页遥控（由 esp32cam_car 4.2 移植，协议、网页、联网逻辑不变）
 *
 * 开发板：ESP32S3 Dev Module（arduino-esp32 3.3.12）
 *   FQBN：esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB
 *   （Flash 16MB、PSRAM 选 OPI PSRAM、USB CDC On Boot 打开、分区 16M Flash (3MB APP/9.9MB FATFS)）
 *
 * 连接方式（两种同时可用）：
 *   A. 直连热点：手机连 WiFi "UNO-CAR-xxxx"（默认密码 12345678），打开 http://192.168.4.1
 *   B. 同一 WiFi：在网页"设置 → 网络"里选择路由器或手机热点，小车会记住（最多 3 个）。
 *
 * 串口：
 *   - Serial0 = UART0（GPIO43 TX / GPIO44 RX）经本板 J2 → 小车 J7 接 UNO，57600 双线。协议见 firmware/PROTOCOL.md。
 *     J2 线序 5V、GND、TX、RX，和 ESP32-CAM 版相同。GPIO44 板上有 10k 上拉。
 *   - Serial  = USB（Type-C，CDC On Boot），只打印调试信息，不影响小车。
 *   注意：芯片复位时 ROM 会在 GPIO43 上以 115200 打印启动日志，UNO 以 57600 收到的是乱码，
 *         UNO 的包过滤（AA 55 包头 + 长度 ≤16 + 异或校验）会丢掉；见 docs/progress.md。
 * 下载程序：Type-C 直接接电脑（S3 自带 USB，不用 CH340）。下载前拔掉 J2 到小车的 4P 线。
 *   电脑认不到端口时：按住 BOOT，按一下 RST，再松开 BOOT。
 * 本板没有闪光灯：网页"灯光"按钮控制 GPIO21 用户灯（绿色，高电平亮）。
 */
#include "esp_camera.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <Preferences.h>
#include "esp_mac.h"
#include "esp_http_server.h"
#include "driver/gpio.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "page.h"
#include "display.h"   // 车尾圆形液晶状态屏

#define FW_VERSION "4.2-s3"
// 视频诊断计数（/status 里的 cam 字段）：发出的帧数、取帧失败次数、发送失败次数、最近一帧大小和耗时
// 芯片温度（°C，ESP32-S3 内部温度传感器），loop() 里每 5 秒读一次
volatile float chipTemp = 0;
volatile uint32_t camFrames = 0, camFail = 0, camSendFail = 0, camLastLen = 0, camGetMs = 0, camSendMs = 0;

// ================= 可选：在程序里预先写好要连的 WiFi =================
// 一般不用改：开机后在手机网页"设置 → 网络"里配网更方便。
// 教室里很多台车要连同一个 WiFi 时，可以在这里填好再烧录，开机就会自动连上。
// 只支持 2.4GHz WiFi。不用就保持空字符串 ""。
const char *PRESET_SSID = "";            // WiFi 名称，例如 "Classroom-WiFi"
const char *PRESET_PASS = "";            // WiFi 密码，没有密码就留空

// 调试：改成 1 会在 USB 串口（Serial）打印 WiFi 扫描和连接过程。S3 版调试走 USB，不会干扰 UNO
#define WIFI_DEBUG 0
#if WIFI_DEBUG
void dbgHex(const char *tag, const String &str) {
  Serial.printf("%s \"%s\" [", tag, str.c_str());
  for (size_t i = 0; i < str.length(); i++) Serial.printf("%02X", (uint8_t)str[i]);
  Serial.println("]");
}
#define DBG(...) Serial.printf(__VA_ARGS__)
#else
#define dbgHex(t, s)
#define DBG(...)
#endif
const uint8_t AP_CHANNEL = 6;            // 没连 WiFi 时热点用的信道；连上 WiFi 后自动跟随路由器的信道
const bool CAPTIVE_PORTAL = true;        // 连热点后自动弹出控制页面

// DevDomi ESP32-S3-CAM 引脚：同 ESP32-S3-EYE（C:\Work\esp32s3-cam 的 board_test / nettest_s3 已在样板上验证）
// PWDN、RESET 板上用电阻固定，不占 GPIO
#define PWDN_GPIO_NUM  -1
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM  15
#define SIOD_GPIO_NUM  4
#define SIOC_GPIO_NUM  5
#define Y9_GPIO_NUM    16
#define Y8_GPIO_NUM    17
#define Y7_GPIO_NUM    18
#define Y6_GPIO_NUM    12
#define Y5_GPIO_NUM    10
#define Y4_GPIO_NUM    8
#define Y3_GPIO_NUM    9
#define Y2_GPIO_NUM    11
#define VSYNC_GPIO_NUM 6
#define HREF_GPIO_NUM  7
#define PCLK_GPIO_NUM  13
#define FLASH_LED_PIN  21   // 本板没有闪光灯，用 GPIO21 用户灯代替（高电平亮）

// ================= 设置（保存在 flash 里） =================
Preferences prefs;
const uint8_t MAX_NETS = 3;
String carName, apPass, netSsid[MAX_NETS], netPass[MAX_NETS];
uint8_t apCh = 6;                        // 小车热点当前的信道（开机从 flash 读，见 loadConfig）
String hostName;                         // mDNS 名字（小写）

void loadConfig() {
  prefs.begin("car", true);
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);    // 直接读芯片 MAC，WiFi 没启动也能用
  char def[20];
  snprintf(def, sizeof(def), "UNO-CAR-%02X%02X", mac[4], mac[5]);
  carName = prefs.getString("name", def);
  apPass = prefs.getString("appass", "12345678");
  dispLang = prefs.getUChar("lang", 0);   // 圆屏语言：上次网页用的语言（默认中文）
  apCh = prefs.getUChar("apch", AP_CHANNEL);   // 上次连上路由器时用的信道
  if (apCh < 1 || apCh > 13) apCh = AP_CHANNEL;
  for (uint8_t i = 0; i < MAX_NETS; i++) {
    netSsid[i] = prefs.getString(("s" + String(i)).c_str(), "");
    netPass[i] = prefs.getString(("p" + String(i)).c_str(), "");
  }
  prefs.end();
  // 程序里预先写好的 WiFi：没在列表里，就放进第一个空位（只放在内存里，不写进 flash）
  if (PRESET_SSID[0]) {
    bool have = false;
    for (uint8_t i = 0; i < MAX_NETS; i++) if (netSsid[i] == PRESET_SSID) have = true;
    for (uint8_t i = 0; i < MAX_NETS && !have; i++)
      if (netSsid[i].length() == 0) { netSsid[i] = PRESET_SSID; netPass[i] = PRESET_PASS; have = true; }
  }
  hostName = carName;
  hostName.toLowerCase();
}

void saveNets() {
  prefs.begin("car", false);
  for (uint8_t i = 0; i < MAX_NETS; i++) {
    prefs.putString(("s" + String(i)).c_str(), netSsid[i]);
    prefs.putString(("p" + String(i)).c_str(), netPass[i]);
  }
  prefs.end();
}

// ================= 和 UNO 的串口协议 =================
struct UnoStatus {
  uint16_t vbatMv = 0, distCm = 0;
  uint8_t line = 0, mode = 0, flags = 0, servo = 90, speed = 70;
  int8_t l = 0, r = 0;
  unsigned long rxMs = 0;
} uno;
const uint8_t RADAR_N = 29;              // 20°…160°，每 5° 一个点
uint16_t radar[RADAR_N];
unsigned long radarMs[RADAR_N];

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
volatile int8_t joyL = 0, joyR = 0;
volatile unsigned long joyMs = 0, clientMs = 0;

struct Pending { uint8_t cmd, len, data[4]; };
Pending queue[8];
volatile uint8_t qHead = 0, qTail = 0;

void enqueue(uint8_t cmd, const uint8_t *d, uint8_t n) {
  portENTER_CRITICAL(&mux);
  uint8_t next = (qHead + 1) % 8;
  if (next != qTail) {
    queue[qHead].cmd = cmd; queue[qHead].len = n;
    if (n) memcpy(queue[qHead].data, d, n);
    qHead = next;
  }
  portEXIT_CRITICAL(&mux);
}

// ---------- 和 UNO 的双线串口（小车扩展板 v0.4 + DevDomi ESP32-S3-CAM 的 J2）----------
// GPIO43 发 → 小车 JP1 → UNO D0；UNO D1 → JP2 → 470Ω → 肖特基二极管 → GPIO44 收。
// UNO 只能把 GPIO44 拉低，高电平靠本板 10k 上拉（再加芯片内部上拉）。
// CDC On Boot 打开后 Serial 是 USB 口，接 UNO 的 UART0 是 Serial0。
const uint32_t LINK_BAUD = 57600;
const uint32_t MIN_GAP_MS = 20;         // 两帧方向命令之间至少隔 20ms，别把 UNO 的接收缓冲塞满
const uint8_t LINK_RX = 44, LINK_TX = 43;
#define LINK Serial0
unsigned long lastTxMs = 0;

void linkBegin() {
  LINK.begin(LINK_BAUD, SERIAL_8N1, LINK_RX, LINK_TX);
  LINK.setDebugOutput(false);            // 系统日志不往 UNO 这条线上打
  gpio_pullup_en((gpio_num_t)LINK_RX);   // 不能用 pinMode()：3.x 里它会把引脚从串口上拆下来
}

void sendFrame(uint8_t cmd, const uint8_t *d, uint8_t n) {
  uint8_t len = n + 1, chk = len ^ cmd;
  for (uint8_t i = 0; i < n; i++) chk ^= d[i];
  uint8_t head[4] = {0xAA, 0x55, len, cmd};
  LINK.write(head, 4);
  if (n) LINK.write(d, n);
  LINK.write(chk);
  lastTxMs = millis();
}

// 诊断用：从 UNO 收到的字节数、完整帧数（显示在 /status 的 rxB、rxF 里）
volatile uint32_t rxBytes = 0, rxFrames = 0;


void handleUno(const uint8_t *b, uint8_t n) {
  rxFrames++;
  if (b[0] == 0x81 && n >= 12) {
    portENTER_CRITICAL(&mux);
    uno.vbatMv = b[1] | (b[2] << 8);
    uno.distCm = b[3] | (b[4] << 8);
    uno.line = b[5]; uno.mode = b[6]; uno.flags = b[7];
    uno.l = (int8_t)b[8]; uno.r = (int8_t)b[9];
    uno.servo = b[10]; uno.speed = b[11];
    uno.rxMs = millis();
    portEXIT_CRITICAL(&mux);
  } else if (b[0] == 0x82 && n >= 4) {   // 雷达点：角度, 距离
    int idx = ((int)b[1] - 20 + 2) / 5;
    if (idx >= 0 && idx < RADAR_N) {
      portENTER_CRITICAL(&mux);
      radar[idx] = b[2] | (b[3] << 8);
      radarMs[idx] = millis();
      portEXIT_CRITICAL(&mux);
    }
  }
}

// handleUno() 只认 0x81、0x82，别的帧丢掉
struct RxParser {
  uint8_t st = 0, len = 0, pos = 0, chk = 0, buf[16];
  uint32_t frames = 0;                   // 收到的完整、校验正确的帧数
  void feed(uint8_t b) {                 // 一个字节一个字节地拼出 AA 55 LEN CMD DATA CHK 帧
    switch (st) {
      case 0: if (b == 0xAA) st = 1; break;
      case 1: st = (b == 0x55) ? 2 : (b == 0xAA ? 1 : 0); break;
      case 2:
        if (b == 0 || b > 16) { st = 0; break; }
        len = b; pos = 0; chk = b; st = 3; break;
      case 3:
        buf[pos++] = b; chk ^= b;
        if (pos == len) st = 4;
        break;
      case 4:
        if (b == chk) { frames++; handleUno(buf, len); }
        st = 0;
        break;
    }
  }
};
RxParser rx0;

void serialPoll() {
  while (LINK.available()) { rxBytes++; rx0.feed(LINK.read()); }
}

// ================= WiFi：热点 + 连接路由器/手机热点 =================
enum StaState : uint8_t { ST_IDLE, ST_SCANNING, ST_CONNECTING, ST_CONNECTED, ST_FAILED };
volatile StaState sta = ST_IDLE;
unsigned long staT = 0;
String staSsid;                          // 正在连 / 已连上的网络
volatile uint8_t staReason = 0;          // 最近一次连接失败的原因代码（ESP-IDF WIFI_REASON_*），网页上翻译成中文
volatile bool reqScan = false, reqConnect = false, reqRestart = false;
// 连接重试：同一个网络最多试 STA_TRIES 次，中间不重新扫描
const uint8_t STA_TRIES = 3;
uint8_t staTries = 0, lastCh = 0, lastBssid[6];
int lastIdx = -1;
unsigned long retryAt = 0;               // 不为 0 时：到这个时间再试一次
char scanJson[1800] = "[]";
DNSServer dns;

void jsonEscape(String &out, const String &s) {
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((uint8_t)c < 0x20) out += ' ';
    else out += c;
  }
}

// 连接 lastIdx 这个网络（信道、地址用扫描时记下的）
void startConnect() {
  // ESP32 只有一套射频：热点和路由器不在同一个信道时，要来回切换，热点上连着手机就容易握手超时。
  // 所以先把热点搬到路由器的信道（手机会断开几秒，再自动连回），并记住，下次开机直接用这个信道。
  if (lastCh >= 1 && lastCh <= 13 && lastCh != apCh) {
    apCh = lastCh;
    WiFi.softAP(carName.c_str(), apPass.c_str(), apCh);
    prefs.begin("car", false); prefs.putUChar("apch", apCh); prefs.end();
    DBG("[ap] 热点改到信道 %d\n", apCh);
  }
  staSsid = netSsid[lastIdx];
  staReason = 0;
  staTries++;
  DBG("[connect] 第 %d 个，第 %d 次，密码 %d 位\n", lastIdx, staTries, netPass[lastIdx].length());
  // 指定扫到的那个信号的信道和地址（BSSID）去连：
  // "双频合一"的路由器 2.4G 和 5G 同名，按名字找有时会一直没有回应
  WiFi.begin(netSsid[lastIdx].c_str(), netPass[lastIdx].c_str(), lastCh, lastBssid);
  sta = ST_CONNECTING; staT = millis(); retryAt = 0;
}

void onScanDone(int n) {
  // 生成扫描结果给网页（去重，最多 15 个）
  String j = "[";
  int shown = 0;
  for (int i = 0; i < n && shown < 15; i++) {
    String s = WiFi.SSID(i);
    if (s.isEmpty()) continue;
    bool dup = false;
    for (int k = 0; k < i; k++) if (WiFi.SSID(k) == s) { dup = true; break; }
    if (dup) continue;
    if (shown++) j += ',';
    j += "{\"s\":\""; jsonEscape(j, s);
    j += "\",\"r\":" + String(WiFi.RSSI(i)) + ",\"l\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? 1 : 0) + "}";
  }
  j += "]";
  portENTER_CRITICAL(&mux);
  strlcpy(scanJson, j.c_str(), sizeof(scanJson));
  portEXIT_CRITICAL(&mux);

#if WIFI_DEBUG
  DBG("[scan] %d 个网络\n", n);
  for (int i = 0; i < n; i++) { DBG("  ch%2d %4d ", WiFi.channel(i), WiFi.RSSI(i)); dbgHex("ssid", WiFi.SSID(i)); }
  for (uint8_t k = 0; k < MAX_NETS; k++) if (netSsid[k].length()) dbgHex("[saved]", netSsid[k]);
#endif
  if (sta == ST_SCANNING) {              // 在保存的网络里挑信号最强的那个去连
    int best = -1, bestRssi = -1000, bestCh = 0;
    uint8_t bssid[6];
    for (int i = 0; i < n; i++)
      for (uint8_t k = 0; k < MAX_NETS; k++)
        if (netSsid[k].length() && WiFi.SSID(i) == netSsid[k] && WiFi.RSSI(i) > bestRssi) {
          best = k; bestRssi = WiFi.RSSI(i); bestCh = WiFi.channel(i);
          memcpy(bssid, WiFi.BSSID(i), 6);
        }
    if (best >= 0) {
      lastIdx = best; lastCh = bestCh; memcpy(lastBssid, bssid, 6);
      staTries = 0;
      startConnect();
    } else { DBG("[connect] 扫描结果里没有保存的网络\n"); sta = ST_FAILED; staT = millis(); }
  }
  WiFi.scanDelete();
}

bool haveSaved() { for (auto &s : netSsid) if (s.length()) return true; return false; }

void wifiUpdate() {
  unsigned long now = millis();
  if (reqConnect) {
    reqConnect = false;
    WiFi.disconnect(false);
    staSsid = "";
    if (haveSaved()) { sta = ST_SCANNING; reqScan = true; } else sta = ST_IDLE;
  }
  if (reqScan && WiFi.scanComplete() != WIFI_SCAN_RUNNING) {
    reqScan = false;
    WiFi.scanNetworks(true);
  }
  int sc = WiFi.scanComplete();
  if (sc >= 0) onScanDone(sc);
  else if (sc == WIFI_SCAN_FAILED && sta == ST_SCANNING && !reqScan) { sta = ST_FAILED; staT = now; }
  now = millis();   // onScanDone() 里可能刚把 staT 设成新的时间，now 要重新取，否则 now - staT 会下溢变成很大的数

  // 不管现在是什么状态，只要已经拿到 IP 就算连上（路由器回应慢时，成功可能在超时之后才到）
  if (sta != ST_CONNECTED && sta != ST_SCANNING && WiFi.status() == WL_CONNECTED) { sta = ST_CONNECTED; staReason = 0; }

  switch (sta) {
    case ST_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) { sta = ST_CONNECTED; retryAt = 0; DBG("[connect] 成功 %s\n", WiFi.localIP().toString().c_str()); }
      else if (retryAt) { if ((long)(now - retryAt) >= 0) startConnect(); }   // 等着重试
      else if (staReason || now - staT > 20000) {   // 被拒绝或 20 秒没回应
        DBG("[connect] 第 %d 次失败，原因 %d\n", staTries, staReason);
        // 握手超时这类原因常常是一时的（信道切换、信号波动），先别下结论，再试几次
        if (staTries < STA_TRIES) { uint8_t r = staReason; WiFi.disconnect(false); staReason = r; retryAt = now + 3000; }
        else { if (staReason) WiFi.disconnect(false); sta = ST_FAILED; staT = now; }   // 试满了才报失败
      }
      break;
    case ST_CONNECTED:
      if (WiFi.status() != WL_CONNECTED) { sta = ST_FAILED; staT = now - 25000; }   // 断了：5 秒后重连
      break;
    case ST_FAILED: {
      // 重连要扫描信道，热点上的手机会卡 2–3 秒：热点上有人时每 2 分钟才试一次
      unsigned long wait = WiFi.softAPgetStationNum() ? 60000UL : 30000UL;
      if (haveSaved() && now - staT > wait) { sta = ST_SCANNING; reqScan = true; }
      break;
    }
    default: break;
  }
}

// ================= 网页接口 =================
httpd_handle_t webServer = NULL, streamServer = NULL;

int queryInt(httpd_req_t *req, const char *key, int def) {
  char q[96], v[16];
  if (httpd_req_get_url_query_str(req, q, sizeof(q)) != ESP_OK) return def;
  if (httpd_query_key_value(q, key, v, sizeof(v)) != ESP_OK) return def;
  return atoi(v);
}

String urlDecode(const char *s) {
  String o;
  while (*s) {
    if (*s == '+') o += ' ';
    else if (*s == '%' && isxdigit((uint8_t)s[1]) && isxdigit((uint8_t)s[2])) {
      char h[3] = {s[1], s[2], 0};
      o += (char)strtol(h, NULL, 16);
      s += 2;
    } else o += *s;
    s++;
  }
  return o;
}

bool formField(const char *body, const char *key, String &out) {
  char v[200];
  if (httpd_query_key_value(body, key, v, sizeof(v)) != ESP_OK) return false;
  out = urlDecode(v);
  return true;
}

bool readBody(httpd_req_t *req, char *buf, size_t size) {
  int len = req->content_len;
  if (len <= 0 || len >= (int)size) return false;
  int got = 0;
  while (got < len) {
    int r = httpd_req_recv(req, buf + got, len - got);
    if (r <= 0) return false;
    got += r;
  }
  buf[got] = 0;
  return true;
}

esp_err_t sendText(httpd_req_t *req, const char *s) {
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, s);
}

esp_err_t sendJson(httpd_req_t *req, const String &s) {
  httpd_resp_set_type(req, "application/json");
  return sendText(req, s.c_str());
}

esp_err_t indexHandler(httpd_req_t *req) {
  clientMs = millis();
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
}

esp_err_t driveHandler(httpd_req_t *req) {
  int l = constrain(queryInt(req, "l", 0), -100, 100);
  int r = constrain(queryInt(req, "r", 0), -100, 100);
  unsigned long t = millis();
  portENTER_CRITICAL(&mux);
  joyL = l; joyR = r; joyMs = t; clientMs = t;
  portEXIT_CRITICAL(&mux);
  return sendText(req, "ok");
}

// /cmd?c=stop | mode&v=0..4 | servo&v=角度 | speed&v=30..100 | horn | light&v=0..255 | flip&v=0/1 | res&v=0/1
esp_err_t cmdHandler(httpd_req_t *req) {
  clientMs = millis();
  char q[96], c[12] = "";
  if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK) httpd_query_key_value(q, "c", c, sizeof(c));
  int v = queryInt(req, "v", 0);
  uint8_t d = (uint8_t)constrain(v, 0, 255);
  if (!strcmp(c, "stop")) {
    portENTER_CRITICAL(&mux); joyL = 0; joyR = 0; portEXIT_CRITICAL(&mux);
    enqueue(0x02, NULL, 0);
  } else if (!strcmp(c, "mode")) { enqueue(0x04, &d, 1); enqueue(0x04, &d, 1); }
  else if (!strcmp(c, "servo")) enqueue(0x03, &d, 1);
  else if (!strcmp(c, "speed")) enqueue(0x05, &d, 1);
  else if (!strcmp(c, "horn")) { uint8_t t = 30; enqueue(0x08, &t, 1); }
  else if (!strcmp(c, "light")) analogWrite(FLASH_LED_PIN, d);
  else if (!strcmp(c, "lang")) {          // 网页按手机语言发来：0 中文，1 English；圆屏跟着切换，存起来下次开机用
    uint8_t v = d ? 1 : 0;
    if (v != dispLang) { dispLang = v; prefs.begin("car", false); prefs.putUChar("lang", v); prefs.end(); }
  }
  else if (!strcmp(c, "flip")) {
    sensor_t *s = esp_camera_sensor_get();
    if (s) { s->set_vflip(s, v ? 1 : 0); s->set_hmirror(s, v ? 1 : 0); }
  } else if (!strcmp(c, "res")) {
    sensor_t *s = esp_camera_sensor_get();
    if (s) s->set_framesize(s, v ? FRAMESIZE_VGA : FRAMESIZE_QVGA);
  } else return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "unknown");
  return sendText(req, "ok");
}

esp_err_t statusHandler(httpd_req_t *req) {
  clientMs = millis();
  UnoStatus s;
  uint16_t rd[RADAR_N];
  unsigned long now = millis();
  portENTER_CRITICAL(&mux);
  s = uno;
  for (uint8_t i = 0; i < RADAR_N; i++) rd[i] = (radarMs[i] && now - radarMs[i] < 6000) ? radar[i] : 65535;
  portEXIT_CRITICAL(&mux);
  long age = s.rxMs ? (long)(now - s.rxMs) : -1;
  char buf[320];
  snprintf(buf, sizeof(buf),
           "{\"vbat\":%u,\"dist\":%u,\"line\":%u,\"mode\":%u,\"flags\":%u,\"l\":%d,\"r\":%d,"
           "\"servo\":%u,\"speed\":%u,\"age\":%ld,\"rssi\":%d,\"rxB\":%lu,\"rxF\":%lu,"
           "\"aprssi\":%d,\"up\":%lu,\"rst\":\"%s\",\"temp\":%.1f,\"radar\":[",
           s.vbatMv, s.distCm, s.line, s.mode, s.flags, s.l, s.r, s.servo, s.speed, age,
           sta == ST_CONNECTED ? (int)WiFi.RSSI() : 0, (unsigned long)rxBytes, (unsigned long)rxFrames,
           apRssi(), now / 1000, resetName(), (double)chipTemp);
  String j = buf;
  for (uint8_t i = 0; i < RADAR_N; i++) {   // -1 = 没有数据，0 = 无回波
    if (i) j += ',';
    j += rd[i] == 65535 ? String(-1) : String(rd[i]);
  }
  j += "]";
  // 诊断：摄像头型号（OV2640 = 0x26）、PSRAM、帧数/失败数、最近一帧大小(字节)、取帧和发送耗时(ms)、最少剩余内存
  sensor_t *cs = esp_camera_sensor_get();
  j += ",\"cam\":{\"pid\":" + String(cs ? cs->id.PID : 0) + ",\"psram\":" + String(ESP.getPsramSize());
  j += ",\"frames\":" + String(camFrames) + ",\"fail\":" + String(camFail) + ",\"sendFail\":" + String(camSendFail);
  j += ",\"len\":" + String(camLastLen) + ",\"getMs\":" + String(camGetMs) + ",\"sendMs\":" + String(camSendMs);
  j += ",\"minHeap\":" + String(ESP.getMinFreeHeap()) + "}}";
  return sendJson(req, j);
}

// 连在小车热点上的手机，小车这边收到的信号强度（dBm，0 = 没人连）。连着多台时取最弱的
int apRssi() {
  wifi_sta_list_t l;
  if (esp_wifi_ap_get_sta_list(&l) != ESP_OK || l.num == 0) return 0;
  int r = 0;
  for (int i = 0; i < l.num; i++) if (r == 0 || l.sta[i].rssi < r) r = l.sta[i].rssi;
  return r;
}

// 上次复位的原因（ESP-IDF esp_reset_reason）。brownout = 电压不够自动复位
const char *resetName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "poweron";
    case ESP_RST_EXT: return "ext";
    case ESP_RST_SW: return "sw";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "wdt";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
  }
}

esp_err_t wifiStatusHandler(httpd_req_t *req) {
  clientMs = millis();
  static const char *ST[] = {"idle", "scanning", "connecting", "connected", "failed"};
  String j = "{\"name\":\""; jsonEscape(j, carName);
  j += "\",\"host\":\"" + hostName + ".local\",\"ver\":\"" FW_VERSION "\"";
  j += ",\"apIp\":\"" + WiFi.softAPIP().toString() + "\",\"apClients\":" + String(WiFi.softAPgetStationNum());
  j += ",\"sta\":\"" + String(ST[sta]) + "\",\"ssid\":\""; jsonEscape(j, staSsid);
  j += "\",\"ip\":\"" + (sta == ST_CONNECTED ? WiFi.localIP().toString() : String("")) + "\"";
  j += ",\"reason\":" + String(staReason);
  j += ",\"rssi\":" + String(sta == ST_CONNECTED ? (int)WiFi.RSSI() : 0);
  j += ",\"saved\":[";
  bool first = true;
  for (uint8_t i = 0; i < MAX_NETS; i++) {
    if (!netSsid[i].length()) continue;
    if (!first) j += ',';
    first = false;
    j += "\""; jsonEscape(j, netSsid[i]); j += "\"";
  }
  j += "],\"scanning\":" + String(WiFi.scanComplete() == WIFI_SCAN_RUNNING || reqScan ? "true" : "false");
  static char sj[sizeof(scanJson)];
  portENTER_CRITICAL(&mux); memcpy(sj, scanJson, sizeof(sj)); portEXIT_CRITICAL(&mux);
  j += ",\"scan\":"; j += sj; j += "}";
  return sendJson(req, j);
}

esp_err_t wifiScanHandler(httpd_req_t *req) { reqScan = true; return sendText(req, "ok"); }

// POST /wifi/save  ssid=..&pass=..   保存后立即去连
esp_err_t wifiSaveHandler(httpd_req_t *req) {
  char body[400];
  String ssid, pass;
  if (!readBody(req, body, sizeof(body)) || !formField(body, "ssid", ssid) || ssid.isEmpty())
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "ssid");
  formField(body, "pass", pass);
  // 已有的移到第一位；新的插到第一位，挤掉最旧的
  int pos = MAX_NETS - 1;
  for (uint8_t i = 0; i < MAX_NETS; i++) if (netSsid[i] == ssid) { pos = i; break; }
  for (int i = pos; i > 0; i--) { netSsid[i] = netSsid[i - 1]; netPass[i] = netPass[i - 1]; }
  netSsid[0] = ssid; netPass[0] = pass;
  saveNets();
  reqConnect = true;
  return sendText(req, "ok");
}

esp_err_t wifiDelHandler(httpd_req_t *req) {
  char body[300];
  String ssid;
  if (!readBody(req, body, sizeof(body)) || !formField(body, "ssid", ssid)) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "ssid");
  for (uint8_t i = 0; i < MAX_NETS; i++) if (netSsid[i] == ssid) {
    for (uint8_t k = i; k + 1 < MAX_NETS; k++) { netSsid[k] = netSsid[k + 1]; netPass[k] = netPass[k + 1]; }
    netSsid[MAX_NETS - 1] = ""; netPass[MAX_NETS - 1] = "";
    break;
  }
  saveNets();
  if (ssid == staSsid) reqConnect = true;
  return sendText(req, "ok");
}

// POST /cfg/save  name=..&appass=..   车名只能用字母、数字、横线；保存后重启
esp_err_t cfgSaveHandler(httpd_req_t *req) {
  char body[300];
  String name, pass;
  if (!readBody(req, body, sizeof(body))) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "body");
  bool hasName = formField(body, "name", name) && name.length();
  bool hasPass = formField(body, "appass", pass) && pass.length();
  if (hasName) {
    bool ok = name.length() >= 3 && name.length() <= 24;
    for (size_t i = 0; i < name.length() && ok; i++) ok = isalnum((uint8_t)name[i]) || name[i] == '-';
    if (!ok) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "name");
  }
  if (hasPass && (pass.length() < 8 || pass.length() > 63)) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "appass");
  prefs.begin("car", false);
  if (hasName) prefs.putString("name", name);
  if (hasPass) prefs.putString("appass", pass);
  prefs.end();
  reqRestart = true;
  return sendText(req, "ok");
}

esp_err_t captureHandler(httpd_req_t *req) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return httpd_resp_send_500(req);
  httpd_resp_set_type(req, "image/jpeg");
  esp_err_t r = httpd_resp_send(req, (const char *)fb->buf, fb->len);
  esp_camera_fb_return(fb);
  return r;
}

// 手机连上热点后会访问各种"联网检测"网址：全部跳到控制页，手机就会自动弹出页面
esp_err_t notFoundHandler(httpd_req_t *req, httpd_err_code_t) {
  httpd_resp_set_status(req, "302 Found");
  httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
  return httpd_resp_send(req, NULL, 0);
}

#define BOUNDARY "frame"
// 视频流：每个观看者开一个单独的任务来发画面，这样 81 口的服务器不会被一个观看者占住。
// 新的观看者一来，旧的任务就自己退出（同一时间只给最新的那个发，WiFi 带宽留给控制命令）。
volatile uint32_t streamGen = 0;
const uint16_t STREAM_MIN_MS = 66;        // 两帧最少间隔（ms），66 ≈ 15 帧/秒
struct StreamArg { httpd_req_t *req; uint32_t gen; };

void streamTask(void *p) {
  StreamArg *a = (StreamArg *)p;
  httpd_req_t *req = a->req;
  uint32_t gen = a->gen;
  delete a;
  httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=" BOUNDARY);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  char part[64];
  unsigned long tFrame = 0;
  while (gen == streamGen) {
    // 限帧：最多每秒约 15 帧。信号差时视频不会把 WiFi 全部占满，控制命令和状态还能及时到
    unsigned long gap = millis() - tFrame;
    if (gap < STREAM_MIN_MS) { delay(STREAM_MIN_MS - gap); continue; }
    tFrame = millis();
    unsigned long tg = millis();
    camera_fb_t *fb = esp_camera_fb_get();
    camGetMs = millis() - tg;
    if (!fb) { camFail++; delay(10); continue; }
    unsigned long ts = millis();
    static const char SEP[] = "\r\n--" BOUNDARY "\r\n";
    esp_err_t res = httpd_resp_send_chunk(req, SEP, sizeof(SEP) - 1);
    if (res == ESP_OK) {
      int n = snprintf(part, sizeof(part), "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", fb->len);
      res = httpd_resp_send_chunk(req, part, n);
    }
    if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
    camLastLen = fb->len; camSendMs = millis() - ts;
    esp_camera_fb_return(fb);
    if (res != ESP_OK) { camSendFail++; break; }
    camFrames++;
  }
  httpd_req_async_handler_complete(req);
  vTaskDelete(NULL);
}

esp_err_t streamHandler(httpd_req_t *req) {
  httpd_req_t *copy = NULL;
  if (httpd_req_async_handler_begin(req, &copy) != ESP_OK) return ESP_FAIL;
  StreamArg *a = new StreamArg{copy, ++streamGen};   // 编号加 1：旧的任务看到编号变了就退出
  if (xTaskCreatePinnedToCore(streamTask, "stream", 4096, a, 5, NULL, 1) != pdPASS) {
    delete a; httpd_req_async_handler_complete(copy); return ESP_FAIL;
  }
  return ESP_OK;
}

void startServers() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 80;
  cfg.ctrl_port = 32768;
  cfg.max_open_sockets = 6;
  cfg.max_uri_handlers = 16;
  cfg.lru_purge_enable = true;
  httpd_uri_t uris[] = {
    {"/", HTTP_GET, indexHandler, NULL},
    {"/drive", HTTP_GET, driveHandler, NULL},
    {"/cmd", HTTP_GET, cmdHandler, NULL},
    {"/status", HTTP_GET, statusHandler, NULL},
    {"/capture", HTTP_GET, captureHandler, NULL},
    {"/wifi", HTTP_GET, wifiStatusHandler, NULL},
    {"/wifi/scan", HTTP_GET, wifiScanHandler, NULL},
    {"/wifi/save", HTTP_POST, wifiSaveHandler, NULL},
    {"/wifi/del", HTTP_POST, wifiDelHandler, NULL},
    {"/cfg/save", HTTP_POST, cfgSaveHandler, NULL},
  };
  if (httpd_start(&webServer, &cfg) == ESP_OK) {
    for (auto &u : uris) httpd_register_uri_handler(webServer, &u);
    if (CAPTIVE_PORTAL) httpd_register_err_handler(webServer, HTTPD_404_NOT_FOUND, notFoundHandler);
  }

  httpd_config_t scfg = HTTPD_DEFAULT_CONFIG();
  scfg.server_port = 81;
  scfg.ctrl_port = 32769;
  scfg.max_open_sockets = 3;
  scfg.send_wait_timeout = 2;           // 观看者断线时 2 秒就放弃，不占着摄像头
  scfg.lru_purge_enable = true;
  httpd_uri_t s = {"/stream", HTTP_GET, streamHandler, NULL};
  if (httpd_start(&streamServer, &scfg) == ESP_OK) httpd_register_uri_handler(streamServer, &s);
}

bool initCamera() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = Y2_GPIO_NUM; c.pin_d1 = Y3_GPIO_NUM; c.pin_d2 = Y4_GPIO_NUM; c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM; c.pin_d5 = Y7_GPIO_NUM; c.pin_d6 = Y8_GPIO_NUM; c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM; c.pin_pclk = PCLK_GPIO_NUM;
  c.pin_vsync = VSYNC_GPIO_NUM; c.pin_href = HREF_GPIO_NUM;
  c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM; c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.grab_mode = CAMERA_GRAB_LATEST;
  if (psramFound()) {
    c.frame_size = FRAMESIZE_VGA; c.jpeg_quality = 12; c.fb_count = 2; c.fb_location = CAMERA_FB_IN_PSRAM;
  } else {
    c.frame_size = FRAMESIZE_QVGA; c.jpeg_quality = 14; c.fb_count = 1; c.fb_location = CAMERA_FB_IN_DRAM;
  }
  if (esp_camera_init(&c) != ESP_OK) return false;
  sensor_t *s = esp_camera_sensor_get();
  if (s) s->set_framesize(s, FRAMESIZE_QVGA);
  return true;
}

bool camOk = false;

void setup() {
  setCpuFrequencyMhz(160);               // 长时间推流会发热：160MHz 够用（默认 240）
  Serial.setTxTimeoutMs(0);              // USB 没接电脑时打印不卡住程序
  Serial.begin(115200);                  // USB 调试口
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);
  linkBegin();                           // 接 UNO，这个串口不要打印调试文字

  camOk = initCamera();
  sensor_t *cs = esp_camera_sensor_get();
  Serial.printf("[car] 固件 " FW_VERSION "，CPU %uMHz，PSRAM %u B，摄像头 %s PID 0x%02X\n", getCpuFrequencyMhz(),
                ESP.getPsramSize(), camOk ? "OK" : "失败", cs ? cs->id.PID : 0);
  if (!camOk) {
    for (int i = 0; i < 3; i++) { digitalWrite(FLASH_LED_PIN, HIGH); delay(80); digitalWrite(FLASH_LED_PIN, LOW); delay(300); }
  }

  loadConfig();
  displayBegin(carName, apPass);         // 液晶：先显示连接二维码
  WiFi.setHostname(hostName.c_str());    // 手机热点"已连接设备"里显示这个名字
  // 记录连接失败的原因：只在"连接中"时记，自己主动断开（代码 3、8）不算
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
    uint8_t r = info.wifi_sta_disconnected.reason;
    DBG("[event] 断开，原因 %d\n", r);
    if (sta == ST_CONNECTING && r != WIFI_REASON_AUTH_LEAVE && r != WIFI_REASON_ASSOC_LEAVE) staReason = r;
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
#if WIFI_DEBUG
  WiFi.onEvent([](WiFiEvent_t e, WiFiEventInfo_t) { DBG("[event] %d %s\n", e, WiFi.eventName(e)); });
#endif
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(false);          // 重连由 wifiUpdate() 控制
  WiFi.softAP(carName.c_str(), apPass.c_str(), apCh);
  WiFi.setSleep(false);
  if (CAPTIVE_PORTAL) dns.start(53, "*", WiFi.softAPIP());
  if (MDNS.begin(hostName.c_str())) MDNS.addService("http", "tcp", 80);
  startServers();
  if (haveSaved()) { sta = ST_SCANNING; reqScan = true; }
  chipTemp = temperatureRead();
  Serial.printf("[car] 热点 %s，信道 %u，http://192.168.4.1，芯片 %.1f°C\n", carName.c_str(), apCh, (double)chipTemp);
}

void loop() {
  serialPoll();
  wifiUpdate();
  if (CAPTIVE_PORTAL) dns.processNextRequest();
  unsigned long now = millis();

  // 发给 UNO：网页命令马上发；方向变了马上发（至少隔 20ms），没变每 100ms 重发一次兼当心跳；
  // 网页离线就发一次停车。UNO 的状态是它自己每 100ms 主动发来的，这边不用问。
  static unsigned long tSend = 0;
  static bool wasActive = false;
  static int8_t sentL = 0, sentR = 0;
  bool active = clientMs && now - clientMs < 1000;   // 网页 1 秒没有请求 = 不在线
  while (qTail != qHead) {
    Pending p;
    portENTER_CRITICAL(&mux); p = queue[qTail]; qTail = (qTail + 1) % 8; portEXIT_CRITICAL(&mux);
    sendFrame(p.cmd, p.data, p.len);
  }
  int8_t l = joyL, r = joyR;
  if (now - joyMs > 500) l = r = 0;
  if (active && now - lastTxMs >= MIN_GAP_MS && (l != sentL || r != sentR || now - tSend >= 100)) {
    uint8_t d[2] = {(uint8_t)l, (uint8_t)r};
    sendFrame(0x01, d, 2);
    sentL = l; sentR = r; tSend = now; wasActive = true;
  } else if (!active && wasActive) {
    sendFrame(0x02, NULL, 0);              // 网页离线：停车。之后不再发方向，UNO 800ms 后自己也会停
    sentL = sentR = 0; wasActive = false;
  }

  while (Serial.available()) displayDebug(Serial.read());   // USB 串口排查屏幕用

  static unsigned long tDisp = 0;
  if (now - tDisp >= 250) {              // 把状态交给液晶任务（内容变了它才重画）
    tDisp = now;
    DispData d;
    portENTER_CRITICAL(&mux);
    d.unoOk = uno.rxMs && now - uno.rxMs < 1000;
    d.vbatMv = uno.vbatMv; d.distCm = uno.distCm; d.mode = uno.mode; d.flags = uno.flags;
    portEXIT_CRITICAL(&mux);
    d.phone = WiFi.softAPgetStationNum() > 0 || (clientMs && now - clientMs < 1500);
    d.temp = chipTemp; d.camOk = camOk;
    d.staIp = sta == ST_CONNECTED ? (uint32_t)WiFi.localIP() : 0;   // 连上家里 WiFi / 手机热点时屏上显示 IP 和网址二维码
    strlcpy(d.staSsid, d.staIp ? staSsid.c_str() : "", sizeof(d.staSsid));
    displaySet(d);
  }

  static unsigned long tTemp = 0;
  if (now - tTemp >= 5000) {             // 每 5 秒读一次芯片温度，顺便在 USB 串口打印一行状态
    tTemp = now;
    chipTemp = temperatureRead();
    Serial.printf("[car] %lus 温度 %.1f°C 内存 %u 手机 %d UNO 收 %lu 帧 视频 %lu 帧\n", now / 1000, (double)chipTemp,
                  ESP.getFreeHeap(), WiFi.softAPgetStationNum(), (unsigned long)rxFrames, (unsigned long)camFrames);
  }

  static unsigned long tRestart = 0;
  if (reqRestart) { if (!tRestart) tRestart = now; else if (now - tRestart > 800) ESP.restart(); }
  delay(2);
}
