// 手机遥控网页（中文 / English）。竖屏和横屏都能用；改完重新编译上传即可。
// 语言：默认跟手机浏览器（zh 开头用中文，其他用英文），设置里可切换，记在手机上；同时通知小车，圆屏跟着切换。
// 静态文字：元素上写 data-en="英文"（中文就是元素本身的文字）；placeholder 用 data-enph，title 用 data-entt。脚本里的文字用 T('中文','English')。
// 不引用任何外部资源：小车热点没有外网也能正常显示。
#pragma once
static const char INDEX_HTML[] = R"rawliteral(<!doctype html>
<html lang="zh"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="theme-color" content="#05080d">
<meta name="apple-mobile-web-app-capable" content="yes">
<title>UNO·CAR 控制台</title>
<style>
:root{--bg:#05080d;--panel:rgba(8,18,28,.78);--line:rgba(0,229,255,.28);--cyan:#00e5ff;--violet:#8b5cf6;
--ok:#00e096;--warn:#ffb020;--bad:#ff3d71;--txt:#d6ecff;--dim:#6b8299;--mono:ui-monospace,"SF Mono",Menlo,Consolas,monospace;
--cut:polygon(8px 0,100% 0,100% calc(100% - 8px),calc(100% - 8px) 100%,0 100%,0 8px)}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent;user-select:none;-webkit-user-select:none;margin:0}
html,body{height:100%;overscroll-behavior:none;touch-action:manipulation;background:var(--bg);color:var(--txt);font:14px/1.35 system-ui,-apple-system,"PingFang SC","Microsoft YaHei",sans-serif;overflow:hidden}
body{background:radial-gradient(ellipse at 50% -20%,rgba(0,229,255,.12),transparent 60%),
 linear-gradient(rgba(0,229,255,.035) 1px,transparent 1px) 0 0/24px 24px,linear-gradient(90deg,rgba(0,229,255,.035) 1px,transparent 1px) 0 0/24px 24px,var(--bg)}
.app{height:100%;display:flex;flex-direction:column;padding:env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left)}
/* 顶栏 */
.top{display:flex;align-items:center;gap:10px;padding:8px 12px;border-bottom:1px solid var(--line);background:linear-gradient(90deg,rgba(0,229,255,.08),transparent)}
.brand{font-weight:800;letter-spacing:2px;font-size:15px;color:var(--cyan);text-shadow:0 0 10px rgba(0,229,255,.6)}
.brand small{color:var(--dim);font-weight:500;letter-spacing:0;margin-left:6px;font-size:12px}
.top{min-width:0}.chip{flex:none}
@media (max-width:440px){.brand small{display:none}.chip{padding:3px 6px;gap:4px}.top{gap:6px}}
.sp{flex:1}
.chip{display:flex;align-items:center;gap:5px;font:12px var(--mono);padding:3px 8px;border:1px solid var(--line);clip-path:var(--cut);background:rgba(0,0,0,.3)}
.led{width:7px;height:7px;border-radius:50%;background:var(--bad);box-shadow:0 0 6px currentColor;color:var(--bad)}
.led.ok{background:var(--ok);color:var(--ok)}.led.warn{background:var(--warn);color:var(--warn)}
.batt{width:30px;height:12px;border:1.5px solid var(--txt);border-radius:2px;position:relative;padding:1px}
.batt:after{content:"";position:absolute;right:-4px;top:3px;width:2px;height:4px;background:var(--txt)}
.batt i{display:block;height:100%;width:0;background:var(--ok);transition:width .4s}
/* 视频 */
.view{position:relative;flex:0 0 auto;aspect-ratio:4/3;max-height:34vh;width:100%;background:#000;overflow:hidden;align-self:center}
#video{position:relative;z-index:1;width:100%;height:100%;object-fit:contain;display:block}
.view:before{content:"";position:absolute;inset:0;pointer-events:none;background:repeating-linear-gradient(0deg,rgba(0,0,0,.18) 0 1px,transparent 1px 3px);z-index:2}
.corner{position:absolute;width:22px;height:22px;border:2px solid var(--cyan);z-index:2;opacity:.8}
.c1{left:8px;top:8px;border-right:0;border-bottom:0}.c2{right:8px;top:8px;border-left:0;border-bottom:0}
.c3{left:8px;bottom:8px;border-right:0;border-top:0}.c4{right:8px;bottom:8px;border-left:0;border-top:0}
.cross{position:absolute;left:50%;top:50%;width:46px;height:46px;transform:translate(-50%,-50%);z-index:2;opacity:.55}
.tag{position:absolute;z-index:3;font:600 12px var(--mono);padding:3px 8px;background:rgba(0,0,0,.55);border-left:2px solid var(--cyan)}
#modeTag{left:12px;top:36px}
#distTag{right:12px;top:36px;text-align:right;border-left:0;border-right:2px solid var(--cyan);font-size:20px}
#distTag small{display:block;font-size:10px;color:var(--dim)}
#novideo{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;color:var(--dim);font-size:13px;z-index:0}
#alert{position:absolute;left:50%;top:10px;transform:translateX(-50%);z-index:4;padding:5px 14px;font-weight:700;font-size:13px;background:rgba(255,61,113,.85);clip-path:var(--cut);display:none;white-space:nowrap}
#alert.warn{background:rgba(255,176,32,.9);color:#111}
.lineBar{position:absolute;left:50%;bottom:12px;transform:translateX(-50%);display:flex;gap:4px;z-index:3}
.lineBar i{width:20px;height:6px;background:rgba(255,255,255,.18);transition:.15s}
.lineBar i.on{background:var(--warn);box-shadow:0 0 8px var(--warn)}
/* 下方控制区 */
.dash{flex:1;display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);grid-template-areas:"joy radar" "ctrl ctrl";align-items:stretch;gap:8px;padding:8px;min-height:0;overflow:auto}
.joyP{grid-area:joy}.radarP{grid-area:radar;display:flex;flex-direction:column;justify-content:center}.ctrl{grid-area:ctrl}
.panel{background:var(--panel);border:1px solid var(--line);clip-path:var(--cut);padding:8px;position:relative}
.ptitle{font:600 10px var(--mono);color:var(--dim);letter-spacing:1px;margin-bottom:6px;display:flex;justify-content:space-between}
.joyP{display:flex;align-items:center;justify-content:center}
/* 方向键：竖屏是十字键；横屏时前后在左手边、左右在右手边 */
#pad{--k:min(12.5vw,60px);display:grid;grid-template-columns:repeat(3,var(--k));grid-template-rows:repeat(3,var(--k));
 grid-template-areas:". f ." "l . r" ". b .";gap:6px;touch-action:none}
.dir{font-size:26px;padding:0;touch-action:none;-webkit-touch-callout:none;
 background:radial-gradient(circle at 50% 35%,rgba(0,229,255,.22),rgba(0,10,18,.7));border:1.5px solid var(--line)}
.dir.on{background:radial-gradient(circle at 50% 35%,#7df3ff,#00a8c4 70%);color:#001018;box-shadow:0 0 18px rgba(0,229,255,.7)}
.dir[data-d=f]{grid-area:f}.dir[data-d=b]{grid-area:b}.dir[data-d=l]{grid-area:l}.dir[data-d=r]{grid-area:r}
.lineBar{display:none}
.joyInfo{display:none}
#radar{width:100%;height:auto;display:block}
.ctrl{display:flex;flex-direction:column;gap:8px}
button{font:600 13px system-ui,"PingFang SC",sans-serif;color:var(--txt);background:rgba(0,229,255,.06);border:1px solid var(--line);
 padding:9px 6px;clip-path:var(--cut);cursor:pointer;transition:.15s;letter-spacing:.5px}
button:active{transform:scale(.96)}
button.on{background:linear-gradient(135deg,rgba(0,229,255,.35),rgba(139,92,246,.35));border-color:var(--cyan);color:#fff;box-shadow:0 0 14px rgba(0,229,255,.35)}
#stop{background:linear-gradient(135deg,#ff3d71,#b3124a);border:0;color:#fff;font-size:17px;letter-spacing:6px;padding:12px;box-shadow:0 0 18px rgba(255,61,113,.45)}
.grid5{display:grid;grid-template-columns:repeat(5,1fr);gap:5px}
.grid4{display:grid;grid-template-columns:repeat(4,1fr);gap:5px}
.grid5 button,.grid4 button{padding:8px 2px;font-size:12px}
.slider{display:flex;align-items:center;gap:8px;font:11px var(--mono);color:var(--dim)}
.slider b{color:var(--cyan);min-width:34px;text-align:right}
input[type=range]{flex:1;-webkit-appearance:none;appearance:none;height:4px;background:linear-gradient(90deg,var(--cyan),var(--violet));border-radius:2px;outline:0}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:18px;height:18px;border-radius:50%;background:#fff;box-shadow:0 0 10px var(--cyan)}
input[type=range]::-moz-range-thumb{width:18px;height:18px;border-radius:50%;background:#fff;border:0}
.spd{display:flex;gap:6px;align-items:center;font:11px var(--mono);color:var(--dim)}
.spd .bar{flex:1;height:6px;background:rgba(255,255,255,.08);position:relative}
.spd .bar i{position:absolute;top:0;bottom:0;left:50%;background:var(--cyan)}
/* 横屏：上=状态栏；中=[前后键][视频][左右键]；下=控制条+雷达。视频不被遮挡 */
@media (orientation:landscape){
 .app{--H:100vh;--H:100dvh;--k:min(21vh,84px);--tb:40px;--bb:82px;
  --vw:min(calc((var(--H) - var(--tb) - var(--bb) - 12px)*2),calc(100vw - 4*var(--k) - 70px));
  display:grid;grid-template-columns:minmax(0,1fr) var(--vw) minmax(0,1fr);grid-template-rows:var(--tb) minmax(0,1fr) var(--bb);
  grid-template-areas:"top top top" "padL view padR" "ctrl ctrl rad"}
 .top{grid-area:top;padding-top:0;padding-bottom:0}
 .view{grid-area:view;width:100%;height:100%;aspect-ratio:auto;max-height:100%;align-self:center;border:1px solid var(--line)}
 #video{object-fit:cover}
 .dash,.joyP,#pad{display:contents}
 #pad{--k:inherit}
 .dir{width:var(--k);height:var(--k);align-self:center}
 .dir[data-d=f]{grid-area:padL;justify-self:center;margin:0 0 calc(var(--k) + 12px) 0}
 .dir[data-d=b]{grid-area:padL;justify-self:center;margin:calc(var(--k) + 12px) 0 0 0}
 .dir[data-d=l]{grid-area:padR;justify-self:start;margin-left:18px}
 .dir[data-d=r]{grid-area:padR;justify-self:start;margin-left:calc(28px + var(--k))}
 .ctrl{grid-area:ctrl;margin:0 6px 6px calc(6px + env(safe-area-inset-left));padding:6px;display:grid;
  grid-template-columns:minmax(60px,.8fr) 5fr 5fr;grid-template-rows:minmax(0,1fr) auto;gap:5px 6px}
 #stop{grid-column:1;grid-row:1;font-size:15px;letter-spacing:3px;padding:4px}
 #modes{grid-column:2;grid-row:1}#funcs{grid-column:3;grid-row:1}
 .ctrl .grid4 button,.ctrl .grid5 button{padding:4px 2px}
 #spdRow{grid-column:1/3;grid-row:2}#svRow{grid-column:3;grid-row:2}
 .spd{display:none}
 .radarP{grid-area:rad;margin:0 calc(6px + env(safe-area-inset-right)) 6px 0;padding:4px 8px;justify-content:flex-start}
 .radarP .ptitle{margin-bottom:2px}
 #radar{height:calc(var(--bb) - 32px);width:auto;align-self:center}
}
/* 设置面板 */
.sheet{position:fixed;inset:0;z-index:50;background:rgba(0,0,0,.6);display:none;align-items:flex-end;justify-content:center}
.sheet.show{display:flex}
.card{width:min(560px,100%);max-height:88vh;overflow:auto;background:#08121c;border:1px solid var(--line);border-bottom:0;padding:14px 14px calc(14px + env(safe-area-inset-bottom));
 clip-path:polygon(14px 0,calc(100% - 14px) 0,100% 14px,100% 100%,0 100%,0 14px);user-select:text;-webkit-user-select:text}
@media (orientation:landscape){.sheet{align-items:center}.card{border-bottom:1px solid var(--line);max-height:94vh}}
.card h3{font-size:15px;color:var(--cyan);display:flex;justify-content:space-between;align-items:center;margin-bottom:10px}
.tabs{display:flex;gap:6px;margin-bottom:12px}.tabs button{flex:1}
.sec{display:none}.sec.show{display:block}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 12px;font-size:13px;margin-bottom:10px}
.kv span:nth-child(odd){color:var(--dim)}
.kv a{color:var(--cyan);font-family:var(--mono)}
.list{display:flex;flex-direction:column;gap:6px;margin:8px 0}
.item{display:flex;align-items:center;gap:8px;padding:9px 10px;border:1px solid var(--line);background:rgba(0,229,255,.04);clip-path:var(--cut)}
.item .n{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.item .s{font:11px var(--mono);color:var(--dim)}
.item button{padding:5px 10px;font-size:12px}
input[type=text],input[type=password]{width:100%;padding:10px;background:#02070c;color:var(--txt);border:1px solid var(--line);font-size:15px;outline:0;margin:4px 0 8px;user-select:text;-webkit-user-select:text}
input:focus{border-color:var(--cyan)}
.hint{font-size:12px;color:var(--dim);margin:6px 0}
.row{display:flex;gap:8px}.row>*{flex:1}
#toast{position:fixed;left:50%;bottom:22%;transform:translateX(-50%);background:rgba(0,0,0,.85);border:1px solid var(--cyan);padding:8px 16px;font-size:13px;z-index:60;display:none;clip-path:var(--cut)}
</style></head><body>
<div class="app">
 <header class="top">
  <div class="brand">UNO·CAR<small id="carName"></small></div>
  <div class="sp"></div>
  <div class="chip" title="网络" data-entt="Network"><span class="led" id="netLed"></span><span id="netTxt">--</span></div>
  <div class="chip" title="UNO 连接" data-entt="UNO link"><span class="led" id="unoLed"></span>UNO</div>
  <div class="chip"><div class="batt"><i id="battBar"></i></div><span id="vbat">--</span></div>
  <div class="chip" title="ESP32-S3 芯片温度（每 5 秒更新）" data-entt="ESP32-S3 chip temperature (updated every 5 s)"><span id="temp">--</span></div>
 </header>

 <section class="view">
  <div id="novideo" data-en="Connecting video…">视频连接中…</div>
  <img id="video" alt="">
  <i class="corner c1"></i><i class="corner c2"></i><i class="corner c3"></i><i class="corner c4"></i>
  <svg class="cross" viewBox="0 0 46 46" fill="none" stroke="#00e5ff" stroke-width="1.5"><circle cx="23" cy="23" r="9"/><path d="M23 0v12M23 34v12M0 23h12M34 23h12"/></svg>
  <div class="tag" id="modeTag">MODE · 手动</div>
  <div class="tag" id="distTag">-- <small data-en="cm ahead">前方 cm</small></div>
  <div id="alert"></div>
  <div class="lineBar"><i></i><i></i><i></i><i></i></div>
 </section>

 <section class="dash">
  <div class="panel joyP"><div id="pad"><button class="dir" data-d="f">▲</button><button class="dir" data-d="l">◀</button><button class="dir" data-d="r">▶</button><button class="dir" data-d="b">▼</button></div><div class="joyInfo" id="joyInfo">L 0 · R 0</div></div>
  <div class="panel radarP"><div class="ptitle"><span>RADAR</span><span id="servoTxt">90°</span></div><canvas id="radar" width="300" height="160"></canvas></div>
  <div class="panel ctrl">
   <button id="stop" data-en="STOP">停车</button>
   <div class="grid5" id="modes"><button data-m="0" data-en="Manual">手动</button><button data-m="1" data-en="Avoid">避障</button><button data-m="2" data-en="Line">巡线</button><button data-m="3" data-en="Follow">跟随</button><button data-m="4" data-en="Radar">雷达</button></div>
   <div class="grid5" id="funcs">
    <button id="light" data-en="Light">灯光</button><button id="snap" data-en="Photo">拍照</button><button id="setBtn" data-en="Setup">设置</button>
    <button id="flip" data-en="Flip">翻转</button><button id="res" data-en="HD">高清</button>
   </div>
   <div class="slider" id="spdRow"><span data-en="Speed">速度</span><input id="speed" type="range" min="30" max="100" value="70"><b id="spv">70%</b></div>
   <div class="slider" id="svRow"><span data-en="Servo">舵机</span><input id="servo" type="range" min="20" max="160" value="90"><b id="svv">90°</b></div>
   <div class="spd">L<div class="bar"><i id="barL"></i></div>R<div class="bar"><i id="barR"></i></div></div>
  </div>
 </section>
</div>

<div class="sheet" id="sheet"><div class="card">
 <h3><span data-en="Settings">设置</span><span><button id="langBtn" style="margin-right:6px">EN</button><button id="closeSet" data-en="Close">关闭</button></span></h3>
 <div class="tabs"><button data-t="net" class="on" data-en="Network">网络</button><button data-t="car" data-en="Car">车辆</button><button data-t="help" data-en="Help">帮助</button></div>
 <div class="sec show" id="sec-net">
  <div class="kv">
   <span data-en="Car hotspot">小车热点</span><span id="apInfo">--</span>
   <span>WiFi</span><span id="staInfo">--</span>
   <span data-en="Address">访问地址</span><span id="addrInfo">--</span>
  </div>
  <div class="ptitle"><span data-en="Saved networks (up to 3; joins the strongest)">已保存的网络（最多 3 个，自动连信号最强的）</span></div>
  <div class="list" id="savedList"></div>
  <div class="row"><button id="scanBtn">扫描附近 WiFi</button><button id="manualBtn" data-en="Enter manually">手动输入</button></div>
  <div class="list" id="scanList"></div>
  <div id="joinBox" style="display:none">
   <input type="text" id="joinSsid" placeholder="WiFi 名称" data-enph="WiFi name">
   <input type="password" id="joinPass" placeholder="密码（没有密码就留空）" data-enph="Password (leave empty if none)">
   <div class="row"><button id="joinGo" class="on" data-en="Save and connect">保存并连接</button><button id="joinCancel" data-en="Cancel">取消</button></div>
  </div>
  <p class="hint" data-en="2.4 GHz WiFi only. On an iPhone hotspot, turn on &quot;Maximize Compatibility&quot;. While the car joins a WiFi network its own hotspot may drop for a few seconds; just reconnect.">只支持 2.4GHz WiFi。苹果手机开热点时要打开"最大兼容性"。小车连上 WiFi 时，自己的热点可能会断开几秒，重新连上即可。</p>
 </div>
 <div class="sec" id="sec-car">
  <div class="slider"><span data-en="Turn while driving: inner wheels">边走边转 内侧轮</span><input id="arc" type="range" min="-60" max="40" step="10" value="0"><b id="arcv">0%</b></div>
  <p class="hint" data-en="Speed of the two inner wheels when you hold forward and press left/right. If the car won't turn, slide left (negative = inner wheels turn backward slowly); if it turns too sharply, slide right. Takes effect at once, no restart.">按住前进再按左/右时，内侧两个轮子的速度。转不过来就往左拉（负数 = 内侧轮倒转），转得太急就往右拉。马上生效，不用重启。</p>
  <p class="hint" data-en="The car name may use only letters, digits and hyphens. It is also the hotspot name and the .local address. The car restarts after saving.">车名只能用字母、数字和横线，同时也是热点名称和 .local 地址。保存后小车会重启。</p>
  <input type="text" id="cfgName" placeholder="车名，例如 CAR-01" data-enph="Car name, e.g. CAR-01">
  <input type="password" id="cfgPass" placeholder="新热点密码（至少 8 位，不改就留空）" data-enph="New hotspot password (8+ characters; leave empty to keep)">
  <button id="cfgSave" class="on" style="width:100%" data-en="Save and restart">保存并重启</button>
 </div>
 <div class="sec" id="sec-help">
  <div class="kv">
   <span data-en="Arrows">摇杆</span><span data-en="Up/down drive forward/back, left/right turn, let go to stop">上下前进后退，左右转弯，松手停车</span>
   <span data-en="Avoid">避障</span><span data-en="When something is closer than 25 cm it looks left and right and turns to the clearer side">前方小于 25cm 时左右看一眼，转向空的一边</span>
   <span data-en="Line">巡线</span><span data-en="Follows a black line; if it loses the line it turns on the spot to find it">沿黑线走，丢线后原地找线</span>
   <span data-en="Follow">跟随</span><span data-en="Hold your palm 20 cm in front; the car moves forward and back to follow it, and looks around if it loses you">把手掌放在车前 20cm，车会跟着前进后退；目标丢了会转头寻找</span>
   <span data-en="Radar">雷达</span><span data-en="The car stays still while the servo sweeps; the chart shows obstacles around it">车不动，舵机来回扫描，下方画出周围障碍物</span>
   <span data-en="Keyboard">键盘</span><span data-en="W A S D to drive, Space to stop, 1–5 to change mode, H for the horn">W A S D 开车，空格停车，1–5 切换模式，H 喇叭</span>
   <span data-en="Safety">安全</span><span data-en="The car stops within 1 s if the phone disconnects; touching an arrow in an auto mode returns to manual">手机断开 1 秒自动停车；在自动模式下一推摇杆就回到手动</span>
  </div>
  <p class="hint" id="verInfo"></p>
 </div>
</div></div>
<div id="toast"></div>

<script>
const $=id=>document.getElementById(id),host=location.hostname;
const q=(u)=>fetch(u,{cache:'no-store'}).catch(()=>{});
const cmd=(c,v)=>q('/cmd?c='+c+(v!==undefined?'&v='+v:''));
const post=(u,o)=>fetch(u,{method:'POST',body:new URLSearchParams(o)});
// ---------- 语言 ----------
let LANG=localStorage.getItem('lang')||((navigator.language||'').toLowerCase().startsWith('zh')?'zh':'en');
const T=(zh,en)=>LANG==='en'?en:zh;
function applyLang(){document.documentElement.lang=LANG==='en'?'en':'zh';
 document.title=T('UNO·CAR 控制台','UNO·CAR Console');
 document.querySelectorAll('[data-en]').forEach(e=>{if(e.dataset.zh===undefined)e.dataset.zh=e.innerHTML;e.innerHTML=LANG==='en'?e.dataset.en:e.dataset.zh});
 document.querySelectorAll('[data-enph]').forEach(e=>{if(e.dataset.zhph===undefined)e.dataset.zhph=e.placeholder;e.placeholder=LANG==='en'?e.dataset.enph:e.dataset.zhph});
 document.querySelectorAll('[data-entt]').forEach(e=>{if(e.dataset.zhtt===undefined)e.dataset.zhtt=e.title;e.title=LANG==='en'?e.dataset.entt:e.dataset.zhtt});
 $('langBtn').textContent=LANG==='en'?'中文':'EN';
 $('scanBtn').textContent=T('扫描附近 WiFi','Scan for WiFi');$('modeTag').textContent='MODE · '+MODES()[0];
 fetch('/cmd?c=lang&v='+(LANG==='en'?1:0),{cache:'no-store'}).catch(()=>{})}   // 圆屏跟着切换
function toast(t){const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(e._t);e._t=setTimeout(()=>e.style.display='none',2200)}

// ---------- 视频 ----------
const vid=$('video');
function startVideo(){vid.src='http://'+host+':81/stream?'+Date.now()}
vid.onerror=()=>setTimeout(startVideo,2000);
startVideo();

// ---------- 方向键（可以同时按：前进+左 = 边走边左转） ----------
// 速度是百分比，UNO 会再乘上"速度"滑块的上限
// 边走边转时内侧轮的速度（%）：设置→车辆 里的滑块可调，存在手机里。负数 = 内侧轮慢慢倒转，转得更急。
// 2026-12-12 实车：35、20 都转不过来（四驱差速车轮子侧滑阻力大）；默认改 0
const TURN=70;let ARC=+(localStorage.getItem('arc')??0);
const held={f:0,b:0,l:0,r:0};          // 屏幕按键
const keys={};                          // 键盘
let lastL=0,lastR=0,busy=false,pending=false;
function dirs(){const k=d=>held[d]||keys[d];return{f:k('f'),b:k('b'),l:k('l'),r:k('r')}}
function calc(){const d=dirs(),y=(d.f?1:0)-(d.b?1:0),x=(d.r?1:0)-(d.l?1:0);
 if(!y&&!x)return[0,0];
 if(!y)return[x*TURN,-x*TURN];                          // 原地转
 if(!x)return[y*100,y*100];                             // 直行：左右完全一样，四个轮同步
 return x>0?[y*100,y*ARC]:[y*ARC,y*100]}                // 边走边转
function sendDrive(force){const[l,r]=calc();
 $('joyInfo').textContent='L '+l+' · R '+r;
 if(!force&&l===lastL&&r===lastR&&!(l||r))return;
 lastL=l;lastR=r;
 if(busy){pending=true;return}                          // 上一个还没回来：等它回来马上发最新的
 busy=true;const ac=new AbortController(),to=setTimeout(()=>ac.abort(),400);   // 400ms 没回就放弃，WiFi 抖一下不会堵住后面的按键
 fetch('/drive?l='+l+'&r='+r,{cache:'no-store',signal:ac.signal}).catch(()=>{})
  .finally(()=>{clearTimeout(to);busy=false;if(pending){pending=false;sendDrive(true)}})}
$('arc').value=ARC;$('arcv').textContent=ARC+'%';
$('arc').oninput=e=>{ARC=+e.target.value;$('arcv').textContent=ARC+'%';localStorage.setItem('arc',ARC)};
const anyHeld=()=>{const d=dirs();return d.f||d.b||d.l||d.r};
setInterval(()=>{if(anyHeld())sendDrive(true)},150);   // 按住时定时重发，兼当心跳
document.querySelectorAll('.dir').forEach(b=>{const d=b.dataset.d;
 const down=e=>{e.preventDefault();b.setPointerCapture&&b.setPointerCapture(e.pointerId);if(held[d])return;
  held[d]=1;b.classList.add('on');if(navigator.vibrate)navigator.vibrate(8);sendDrive(true)};
 const up=e=>{if(!held[d])return;held[d]=0;b.classList.remove('on');sendDrive(true)};
 b.addEventListener('pointerdown',down);b.addEventListener('pointerup',up);
 b.addEventListener('pointercancel',up);b.addEventListener('lostpointercapture',up);
 b.addEventListener('contextmenu',e=>e.preventDefault());
 b.addEventListener('touchstart',e=>e.preventDefault(),{passive:false})});
// 页面切到后台或失去焦点：全部松开
const releaseAll=()=>{for(const d in held)held[d]=0;for(const k in keys)keys[k]=0;
 document.querySelectorAll('.dir').forEach(b=>b.classList.remove('on'));sendDrive(true)};
addEventListener('blur',releaseAll);document.addEventListener('visibilitychange',()=>{if(document.hidden)releaseAll()});
const KEYMAP={w:'f',arrowup:'f',s:'b',arrowdown:'b',a:'l',arrowleft:'l',d:'r',arrowright:'r'};
addEventListener('keydown',e=>{if(e.target.tagName==='INPUT')return;const k=e.key.toLowerCase();
 if(KEYMAP[k]){if(!keys[KEYMAP[k]]){keys[KEYMAP[k]]=1;sendDrive(true)}e.preventDefault();return}
 if(k===' ')stopAll();else if(k==='h')cmd('horn');else if('12345'.includes(k))$('modes').children[+k-1].click()});
addEventListener('keyup',e=>{const m=KEYMAP[e.key.toLowerCase()];if(m){keys[m]=0;sendDrive(true)}});
function stopAll(){releaseAll();cmd('stop');if(navigator.vibrate)navigator.vibrate([30,40,30])}
$('stop').onclick=stopAll;

// ---------- 按钮 ----------
const MODES_ZH=['手动','避障','巡线','跟随','雷达'],MODES_EN=['Manual','Avoid','Line','Follow','Radar'];   // 编号要和 UNO 一致（2026-12-12 用户要求放出巡线按钮）
const MODES=()=>LANG==='en'?MODES_EN:MODES_ZH;
document.querySelectorAll('#modes button').forEach(b=>b.onclick=()=>{cmd('mode',b.dataset.m);toast(T('切换到 '+MODES()[b.dataset.m]+' 模式','Mode: '+MODES()[b.dataset.m]))});
const LIGHT=[0,20,80,255];let li=0;
$('light').onclick=()=>{li=(li+1)%LIGHT.length;cmd('light',LIGHT[li]);$('light').classList.toggle('on',li>0);$('light').textContent=(li?T('灯光 ','Light ')+li:T('灯光','Light'))};
$('snap').onclick=()=>{const a=document.createElement('a');a.href='/capture?'+Date.now();
 a.download='car-'+new Date().toISOString().slice(0,19).replace(/[:T]/g,'-')+'.jpg';a.click();toast(T('已拍照','Photo saved'))};
function toggle(id,c,msg){const b=$(id);b.onclick=()=>{b.classList.toggle('on');const on=b.classList.contains('on');cmd(c,on?1:0);toast(msg[on?1:0])}}
function toggle2(id,c,zh,en){const b=$(id);b.onclick=()=>{b.classList.toggle('on');const on=b.classList.contains('on');cmd(c,on?1:0);toast((LANG==='en'?en:zh)[on?1:0])}}
toggle2('flip','flip',['画面恢复','画面已翻转'],['Picture normal','Picture flipped']);toggle2('res','res',['标清（更流畅）','高清（可能会卡）'],['Standard (smoother)','HD (may stutter)']);
let spTimer;
$('speed').oninput=e=>{$('spv').textContent=e.target.value+'%';clearTimeout(spTimer);spTimer=setTimeout(()=>cmd('speed',e.target.value),150)};
let svBusy=false;
$('servo').oninput=e=>{$('svv').textContent=e.target.value+'°';if(svBusy)return;svBusy=true;cmd('servo',e.target.value).finally(()=>setTimeout(()=>svBusy=false,60))};
$('servo').onchange=e=>cmd('servo',e.target.value);

// ---------- 雷达图 ----------
const cv=$('radar'),cx=cv.getContext('2d');let radarData=[],servoA=90,leftHigh=true;
function drawRadar(){
 const W=cv.width,H=cv.height,ox=W/2,oy=H-6,R=Math.min(W/2-6,H-12),MAX=100;
 cx.clearRect(0,0,W,H);cx.lineWidth=1;cx.font='9px monospace';
 for(let k=1;k<=4;k++){cx.strokeStyle='rgba(0,229,255,'+(k==4?.45:.18)+')';cx.beginPath();cx.arc(ox,oy,R*k/4,Math.PI,0);cx.stroke();
  cx.fillStyle='rgba(107,130,153,.9)';cx.fillText(k*25,ox+R*k/4-12,oy-2)}
 for(let a=30;a<=150;a+=30){const t=a*Math.PI/180;cx.strokeStyle='rgba(0,229,255,.12)';cx.beginPath();cx.moveTo(ox,oy);cx.lineTo(ox-R*Math.cos(t),oy-R*Math.sin(t));cx.stroke()}
 const ang=a=>(leftHigh?a:180-a)*Math.PI/180;
 const t=ang(servoA);const g=cx.createLinearGradient(ox,oy,ox-R*Math.cos(t),oy-R*Math.sin(t));
 g.addColorStop(0,'rgba(0,229,255,0)');g.addColorStop(1,'rgba(0,229,255,.9)');
 cx.strokeStyle=g;cx.lineWidth=2;cx.beginPath();cx.moveTo(ox,oy);cx.lineTo(ox-R*Math.cos(t),oy-R*Math.sin(t));cx.stroke();
 radarData.forEach((d,i)=>{if(d<=0)return;const a=ang(20+i*5),r=Math.min(d,MAX)/MAX*R;
  const c=d<25?'#ff3d71':d<50?'#ffb020':'#00e096';cx.fillStyle=c;cx.shadowColor=c;cx.shadowBlur=8;
  cx.beginPath();cx.arc(ox-r*Math.cos(a),oy-r*Math.sin(a),d>MAX?2:3.2,0,7);cx.fill();cx.shadowBlur=0});
 cx.fillStyle='#00e5ff';cx.beginPath();cx.arc(ox,oy,3,0,7);cx.fill()}
drawRadar();

// ---------- 状态 ----------
let unoOk=false;
async function poll(){
 try{
  const s=await (await fetch('/status',{cache:'no-store'})).json();
  unoOk=s.age>=0&&s.age<1000;
  $('unoLed').className='led'+(unoOk?' ok':'');
  $('netLed').className='led ok';
  const rs=s.rssi||s.aprssi;   // 连路由器时是路由器信号，连小车热点时是手机信号（−60 以上好，−75 以下差）
  $('netTxt').textContent=rs?rs+'dBm':(host==='192.168.4.1'?T('热点','Hotspot'):'WiFi');
  if(rs&&rs<-75)$('netLed').className='led';
  if(typeof s.temp==='number'){$('temp').textContent=s.temp.toFixed(0)+'°C';$('temp').style.color=s.temp>=75?'var(--bad)':s.temp>=65?'var(--warn)':''}   // 芯片温度，固件每 5 秒读一次
  const al=$('alert');
  if(s.rst==='brownout'&&s.up<600){al.textContent=T('小车 ESP32 刚因为电压不够复位过：检查 ESP32 扩展板的 5V 供电','The car ESP32 just reset from low voltage: check the 5V supply');al.className='';al.style.display='block'}
  else if(!unoOk){al.textContent=(s.age<0?T('UNO 无响应：检查 JP2、J7 排线是否同向、UNO 里是不是 car_main','UNO not responding: check the jumpers, the 4-wire cable, and that the UNO runs car_main'):T('UNO 连接中断','UNO link lost'))+T('（收到 '+s.rxB+' 字节 / '+s.rxF+' 帧）',' ('+s.rxB+' bytes / '+s.rxF+' frames)');al.className='';al.style.display='block'}
  else if(!(s.flags&4)&&performance.now()>3000){al.textContent=T('UNO 收不到手机的命令：WiFi 卡顿超过 1 秒，或者 JP1、J7 的 TX 线没接好','UNO is not getting commands: WiFi stalled over 1 s, or the TX wire / jumper is loose');al.className='';al.style.display='block'}
  else if(s.flags&2){al.textContent=T('电量过低，已停车，请充电','Battery too low: car stopped, please charge');al.className='';al.style.display='block'}
  else if(s.flags&8&&s.mode==0){al.textContent=T('前方太近','Too close ahead');al.className='warn';al.style.display='block'}
  else if(s.flags&1){al.textContent=T('电量低','Battery low');al.className='warn';al.style.display='block'}
  else al.style.display='none';
  if(unoOk){
   const v=s.vbat/1000,p=Math.max(0,Math.min(100,(v-6.0)/2.4*100));
   $('vbat').textContent=v.toFixed(2)+'V';$('battBar').style.width=p+'%';
   $('battBar').style.background=p<20?'var(--bad)':p<45?'var(--warn)':'var(--ok)';
   $('distTag').innerHTML=(s.dist?s.dist:'—')+' <small>'+T('前方 cm','cm ahead')+'</small>';
   $('distTag').style.color=s.dist&&s.dist<25?'var(--bad)':'';
   document.querySelectorAll('.lineBar i').forEach((e,i)=>e.className=(s.line>>i)&1?'on':'');
   document.querySelectorAll('#modes button').forEach(b=>b.classList.toggle('on',+b.dataset.m===s.mode));
   $('modeTag').textContent='MODE · '+(MODES()[s.mode]||'?');
   if(document.activeElement!==$('speed')){$('speed').value=s.speed;$('spv').textContent=s.speed+'%'}
   const bar=(e,v)=>{e.style.left=(v<0?50+v/2:50)+'%';e.style.width=Math.abs(v)/2+'%';e.style.background=v<0?'var(--violet)':'var(--cyan)'};
   bar($('barL'),s.l);bar($('barR'),s.r);
   servoA=s.servo;leftHigh=!!(s.flags&16);radarData=s.radar||[];$('servoTxt').textContent=s.servo+'°';drawRadar();
  }
 }catch(e){$('netLed').className='led';$('netTxt').textContent=T('断开','Offline');$('unoLed').className='led'}
 setTimeout(poll,250)}
poll();

// ---------- 设置 ----------
let wifiTimer=null,wifi={};
$('setBtn').onclick=()=>{$('sheet').classList.add('show');loadWifi();wifiTimer=setInterval(loadWifi,1200)};
$('closeSet').onclick=()=>{$('sheet').classList.remove('show');clearInterval(wifiTimer)};
document.querySelectorAll('.tabs button').forEach(b=>b.onclick=()=>{
 document.querySelectorAll('.tabs button').forEach(x=>x.classList.toggle('on',x===b));
 document.querySelectorAll('.sec').forEach(s=>s.classList.toggle('show',s.id==='sec-'+b.dataset.t))});
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const ST_ZH={idle:'未设置',scanning:'搜索中…',connecting:'连接中…',connected:'已连接',failed:'连接失败'},
 ST_EN={idle:'not set',scanning:'searching…',connecting:'connecting…',connected:'connected',failed:'failed'};
// 连接失败原因（ESP-IDF WIFI_REASON_* 代码）翻译成中文
function why(r){if(!r)return T('，稍后自动重试',', will retry shortly');
 const t=[14,15,23,202,204].includes(r)?T('试了 3 次都没通过，密码可能不对，删掉后重新输入','failed 3 times, the password may be wrong; delete it and enter it again'):
  [2,200].includes(r)?T('路由器没及时回应：靠近路由器一点，稍后会自动重试','the router did not answer in time; move closer, it will retry'):
  [201,212].includes(r)?T('找不到这个 WiFi：信号太弱，或者只有 5GHz','network not found: signal too weak, or it is 5 GHz only'):
  [20,29,210,211].includes(r)?T('加密方式不兼容：路由器改成 WPA2-PSK 试试','security mode not supported: try WPA2-PSK on the router'):
  [5,203,205].includes(r)?T('路由器拒绝连接：设备太多或开了访问限制','the router refused: too many devices or access control on'):'';
 return T('：',': ')+(t||T('未知原因','unknown reason'))+T('（代码 '+r+'）',' (code '+r+')')}
async function loadWifi(){
 try{wifi=await (await fetch('/wifi',{cache:'no-store'})).json()}catch(e){return}
 $('carName').textContent=wifi.name;$('verInfo').textContent=T('固件版本 ','Firmware ')+wifi.ver+' · '+wifi.name;
 $('apInfo').textContent=wifi.name+' · '+wifi.apIp+T('（'+wifi.apClients+' 台设备）',' ('+wifi.apClients+' devices)');
 $('staInfo').textContent=(wifi.ssid?wifi.ssid+' · ':'')+(LANG==='en'?ST_EN:ST_ZH)[wifi.sta]+(wifi.sta==='failed'?why(wifi.reason):'')+(wifi.rssi?' · '+wifi.rssi+'dBm':'');
 let h='<a href="http://'+wifi.apIp+'">'+wifi.apIp+'</a> '+T('小车热点','car hotspot');
 if(wifi.ip)h+='<br><a href="http://'+wifi.ip+'">'+wifi.ip+'</a> '+T('同一 WiFi','same WiFi')+'<br><a href="http://'+wifi.host+'">'+wifi.host+'</a> '+T('同一 WiFi（部分安卓不支持）','same WiFi (not on some Android phones)');
 $('addrInfo').innerHTML=h;
 $('savedList').innerHTML=wifi.saved.length?wifi.saved.map(s=>'<div class="item"><span class="n">'+esc(s)+(s===wifi.ssid&&wifi.sta==='connected'?' ✓':'')+'</span><button data-del="'+esc(s)+'">'+T('删除','Delete')+'</button></div>').join(''):'<p class="hint">'+T('还没有保存网络','No saved networks yet')+'</p>';
 $('savedList').querySelectorAll('[data-del]').forEach(b=>b.onclick=async()=>{await post('/wifi/del',{ssid:b.dataset.del});toast(T('已删除','Deleted'));loadWifi()});
 $('scanBtn').textContent=wifi.scanning?T('扫描中…','Scanning…'):T('扫描附近 WiFi','Scan for WiFi');
 if(wifi.scan&&wifi.scan.length)$('scanList').innerHTML=wifi.scan.map(n=>'<div class="item" data-ssid="'+esc(n.s)+'" data-lock="'+n.l+'"><span class="n">'+esc(n.s)+'</span><span class="s">'+(n.l?'🔒 ':'')+n.r+'dBm</span></div>').join('');
 $('scanList').querySelectorAll('[data-ssid]').forEach(e=>e.onclick=()=>openJoin(e.dataset.ssid))}
function openJoin(s){$('joinBox').style.display='block';$('joinSsid').value=s||'';$('joinPass').value='';(s?$('joinPass'):$('joinSsid')).focus()}
$('scanBtn').onclick=()=>{q('/wifi/scan');toast(T('正在扫描，约 3 秒','Scanning, about 3 s'))};
$('manualBtn').onclick=()=>openJoin('');
$('joinCancel').onclick=()=>$('joinBox').style.display='none';
$('joinGo').onclick=async()=>{const s=$('joinSsid').value.trim();if(!s)return toast(T('请输入 WiFi 名称','Enter the WiFi name'));
 const r=await post('/wifi/save',{ssid:s,pass:$('joinPass').value}).catch(()=>null);
 if(r&&r.ok){$('joinBox').style.display='none';toast(T('已保存，正在连接…','Saved, connecting…'))}else toast(T('保存失败','Save failed'))};
$('cfgSave').onclick=async()=>{const n=$('cfgName').value.trim(),p=$('cfgPass').value;
 if(n&&!/^[A-Za-z0-9-]{3,24}$/.test(n))return toast(T('车名只能用 3–24 个字母、数字或横线','Car name: 3–24 letters, digits or hyphens'));
 if(p&&p.length<8)return toast(T('密码至少 8 位','Password needs at least 8 characters'));
 const r=await post('/cfg/save',{name:n,appass:p}).catch(()=>null);
 toast(r&&r.ok?T('已保存，小车正在重启，请重新连接','Saved. The car is restarting, please reconnect'):T('保存失败','Save failed'))};
fetch('/wifi').then(r=>r.json()).then(w=>{$('carName').textContent=w.name}).catch(()=>{});
// 语言放最后：要用到上面定义的 MODES、li 等
applyLang();
$('langBtn').onclick=()=>{LANG=LANG==='en'?'zh':'en';localStorage.setItem('lang',LANG);applyLang();if(li)$('light').textContent=T('灯光 ','Light ')+li;loadWifi()};
</script></body></html>)rawliteral";
