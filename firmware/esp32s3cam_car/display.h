// 车尾 1.28 寸圆形液晶（GC9A01，240×240，SPI）状态屏
// 接在 DevDomi ESP32-S3-CAM 的 J4：GND VCC(3.3V) SCL SDA RES DC CS BLK
// 引脚按 C:\Work\esp32s3-cam\docs\progress.md：SCL=1、SDA=2、RES=42、DC=41、CS=40、BLK=39
//
// 三个画面：
//   - 没有手机在用、小车没连上别的 WiFi：显示 WiFi 二维码，手机扫码就能连上小车热点（连上后多数手机自动弹出控制页）
//   - 没有手机在用、小车已连上家里 WiFi 或手机热点：显示小车的 IP 和网址二维码，手机连着同一个网络扫码就能打开控制页
//   - 有手机在用时：外圈电量弧、车名、模式（大字）、提示、手机/UNO 连接点、芯片温度
// 屏幕在自己的任务里刷新（每 250ms 看一次，内容变了才重画），不占 loop() 和视频的时间。
// 没插屏也不影响小车（SPI 只是发数据，不等回应）。
#pragma once
#include <Arduino_GFX_Library.h>
#include <U8g2lib.h>
#include "qrcode.h"   // ESP-IDF 自带的二维码生成（espressif/qrcode 组件）

#define USE_DISPLAY 1             // 不接屏可以改成 0
const uint8_t DISP_ROTATION = 0;  // 画面方向不对就改 0~3（每加 1 顺时针转 90°）
const int32_t TFT_SPI_HZ = 20000000;   // SPI 速度，先用 20MHz
const int TFT_SCK = 1, TFT_MOSI = 2, TFT_RST = 42, TFT_DC = 41, TFT_CS = 40, TFT_BLK = 39;

#if USE_DISPLAY
// 颜色（RGB565）
#define C_BG     0x0000
#define C_TEXT   0xFFFF
#define C_DIM    0x8410
#define C_TRACK  0x2104
#define C_CYAN   0x07FF
#define C_OK     0x07E8
#define C_WARN   0xFDA0
#define C_BAD    0xF8A2

Arduino_DataBus *tftBus = nullptr;
Arduino_GFX *tft = nullptr;
Arduino_Canvas *cv = nullptr;     // 整屏画布（放在 PSRAM），画好一次送屏，不闪

// 主程序填好这些，屏幕任务只读
struct DispData {
  bool phone;             // 有手机在用（1.5 秒内有网页请求，或热点上有设备）
  bool unoOk;             // 1 秒内收到过 UNO 的状态
  uint16_t vbatMv, distCm;
  uint8_t mode, flags;
  float temp;
  bool camOk;
  uint32_t staIp;         // 连上家里 WiFi / 手机热点后拿到的 IP（0 = 没连上）
  char staSsid[33];       // 连着的网络名
};
DispData dispIn;
portMUX_TYPE dispMux = portMUX_INITIALIZER_UNLOCKED;
String dispName, dispPass;        // 车名（热点名）和热点密码，开机设好后不再改
volatile uint8_t dispLang = 0;    // 0 = 中文，1 = English。网页打开时按手机语言发 /cmd?c=lang，主程序存进 Preferences
static const char *L(const char *zh, const char *en) { return dispLang ? en : zh; }

// ---------- 二维码 ----------
static uint8_t qrSize = 0;
static uint8_t qrBits[33 * 33];   // 版本 4 以内（33×33）够用
static void qrStore(esp_qrcode_handle_t q) {
  int n = esp_qrcode_get_size(q);
  if (n > 33) return;
  qrSize = n;
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) qrBits[y * n + x] = esp_qrcode_get_module(q, x, y);
}
// WiFi 二维码里 \ ; , : " 要加反斜杠
static String qrEsc(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) { char c = s[i]; if (strchr("\\;,:\"", c)) o += '\\'; o += c; }
  return o;
}
static void qrMake(const String &t) {
  qrSize = 0;
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = qrStore;
  cfg.max_qrcode_version = 4;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  esp_qrcode_generate(&cfg, t.c_str());
}

// ---------- 画图小工具 ----------
static void textC(const char *s, int y, uint16_t color, uint8_t size = 1) {   // 以 y 为基线水平居中
  int16_t x1, y1; uint16_t w, h;
  cv->setTextSize(size);
  cv->getTextBounds(s, 0, y, &x1, &y1, &w, &h);
  cv->setTextColor(color);
  cv->setCursor(120 - (int)w / 2 - (x1 < 0 ? x1 : 0), y);
  cv->print(s);
  cv->setTextSize(1);
}

static String apQrText() { return "WIFI:T:WPA;S:" + qrEsc(dispName) + ";P:" + qrEsc(dispPass) + ";;"; }
static String ipStr(uint32_t ip) { return IPAddress(ip).toString(); }

static void drawQr() {
  if (qrSize) {
    int scale = 116 / qrSize; if (scale < 1) scale = 1;
    int side = qrSize * scale, box = side + 2 * 2 * scale;      // 四周留 2 格白边
    int x0 = 120 - box / 2, y0 = 118 - box / 2;
    cv->fillRect(x0, y0, box, box, C_TEXT);
    for (int y = 0; y < qrSize; y++)
      for (int x = 0; x < qrSize; x++)
        if (qrBits[y * qrSize + x]) cv->fillRect(x0 + 2 * scale + x * scale, y0 + 2 * scale + y * scale, scale, scale, C_BG);
  }
}

static void drawQrPage() {
  cv->fillScreen(C_BG);
  qrMake(apQrText());
  // 这时还没有手机连上，不知道用户的语言：中英文都写
  textC("扫码连接小车", 30, C_CYAN);
  textC("Scan to connect", 48, C_CYAN);
  drawQr();
  textC(dispName.c_str(), 200, C_TEXT);
  String p = "密码 PW " + dispPass;
  textC(p.c_str(), 220, C_DIM);
}

// 小车连着家里 WiFi / 手机热点：手机连同一个网络，扫码打开 http://IP/
static void drawIpPage(const DispData &d) {
  cv->fillScreen(C_BG);
  String ip = ipStr(d.staIp);
  qrMake("http://" + ip + "/");
  textC("扫码打开控制页", 30, C_CYAN);
  textC("Scan to open", 48, C_CYAN);
  drawQr();
  textC(ip.c_str(), 200, C_TEXT);
  String w = String(d.staSsid);
  if (w.length() > 18) w = w.substring(0, 18) + "…";
  textC(w.c_str(), 220, C_DIM);
}

static const char *MODE_NAME[] = {"手动", "避障", "巡线", "跟随", "雷达"};
static const char *MODE_NAME_EN[] = {"Manual", "Avoid", "Line", "Follow", "Radar"};

static void drawStatusPage(const DispData &d, bool blink) {
  cv->fillScreen(C_BG);
  // 提示：从重要到次要，只显示一条
  const char *msg = nullptr; uint16_t mc = C_WARN; bool alarm = false;
  if (!d.unoOk) { msg = L("UNO 未连接", "UNO offline"); mc = C_BAD; alarm = true; }
  else if (d.flags & 2) { msg = L("电量过低 已停车", "Battery empty: stopped"); mc = C_BAD; alarm = true; }
  else if ((d.flags & 8) && d.mode == 0) { msg = L("前方太近", "Too close"); mc = C_BAD; }
  else if (d.flags & 1) msg = L("电量低", "Battery low");
  else if (!d.camOk) msg = L("摄像头未识别", "No camera");

  // 外圈电量弧：从左下 135° 顺时针到右下 405°（底部留缺口写电压）。7 节 → 6.0V 算 0%，8.4V 算 100%
  float pct = 0;
  if (d.unoOk && d.vbatMv) pct = constrain((d.vbatMv / 1000.0f - 6.0f) / 2.4f, 0.0f, 1.0f);
  uint16_t bc = pct < 0.2f ? C_BAD : pct < 0.45f ? C_WARN : C_OK;
  cv->fillArc(120, 120, 119, 110, 135, 405, C_TRACK);
  if (pct > 0.01f) cv->fillArc(120, 120, 119, 110, 135, 135 + 270 * pct, bc);
  if (alarm && blink) cv->fillArc(120, 120, 107, 103, 0, 360, C_BAD);   // 报警：内圈红环闪烁

  char buf[24];
  if (d.unoOk && d.vbatMv) snprintf(buf, sizeof(buf), "%.2fV", d.vbatMv / 1000.0f);
  else strcpy(buf, "--.--V");
  textC(buf, 228, d.unoOk ? bc : C_DIM);

  textC(dispName.c_str(), 62, C_DIM);
  textC(d.unoOk && d.mode < 5 ? (dispLang ? MODE_NAME_EN[d.mode] : MODE_NAME[d.mode]) : "--", 128, C_TEXT, dispLang ? 2 : 3);
  if (msg) textC(msg, 160, mc);
  else if (d.unoOk && d.distCm) { snprintf(buf, sizeof(buf), dispLang ? "%u cm ahead" : "前方 %u cm", d.distCm); textC(buf, 160, C_DIM); }

  // 底行：● 手机  ● UNO    温度
  int y = 188;
  cv->fillCircle(62, y - 5, 5, d.phone ? C_OK : C_TRACK);
  cv->setTextColor(C_DIM); cv->setCursor(71, y); cv->print(L("手机", "App"));
  cv->fillCircle(116, y - 5, 5, d.unoOk ? C_OK : C_BAD);
  cv->setCursor(125, y); cv->print("UNO");
  snprintf(buf, sizeof(buf), "%.0f°C", d.temp);
  cv->setTextColor(d.temp >= 75 ? C_BAD : d.temp >= 65 ? C_WARN : C_DIM);
  cv->setCursor(158, y); cv->print(buf);
}

static void displayTask(void *) {
  DispData last; memset(&last, 0xFF, sizeof(last)); last.staSsid[sizeof(last.staSsid) - 1] = 0;
  int lastPage = -1; bool lastBlink = false; uint8_t lastLang = 0xFF;
  for (;;) {
    DispData d;
    portENTER_CRITICAL(&dispMux); d = dispIn; portEXIT_CRITICAL(&dispMux);
    bool blink = (millis() / 500) & 1;
    int page = d.phone ? 1 : d.staIp ? 2 : 0;
    // 温度只按整度比较，电压按 10mV，避免小抖动一直重画
    bool changed = page != lastPage || d.unoOk != last.unoOk || d.phone != last.phone || d.mode != last.mode ||
                   d.flags != last.flags || d.vbatMv / 10 != last.vbatMv / 10 || d.distCm != last.distCm ||
                   (int)d.temp != (int)last.temp || d.camOk != last.camOk ||
                   d.staIp != last.staIp || strcmp(d.staSsid, last.staSsid) != 0;
    bool alarm = !d.unoOk || (d.flags & 2);
    if (page == 1 && alarm && blink != lastBlink) changed = true;
    if (dispLang != lastLang) { changed = true; lastPage = -1; lastLang = dispLang; }   // 换语言：整页重画
    if (changed) {
      if (page == 0) { if (lastPage != 0) { drawQrPage(); cv->flush(); } }
      else if (page == 2) { if (lastPage != 2 || d.staIp != last.staIp || strcmp(d.staSsid, last.staSsid)) { drawIpPage(d); cv->flush(); } }
      else { drawStatusPage(d, blink); cv->flush(); }
      last = d; lastPage = page; lastBlink = blink;
    }
    vTaskDelay(pdMS_TO_TICKS(250));
  }
}

void displayBegin(const String &name, const String &pass) {
  dispName = name; dispPass = pass;
  pinMode(TFT_BLK, OUTPUT); digitalWrite(TFT_BLK, HIGH);   // 背光
  tftBus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, GFX_NOT_DEFINED, FSPI);
  tft = new Arduino_GC9A01(tftBus, TFT_RST, DISP_ROTATION, true /* IPS */);
  cv = new Arduino_Canvas(240, 240, tft);
  if (!cv->begin(TFT_SPI_HZ)) { Serial.println("[disp] 屏幕初始化失败（内存不够？）"); return; }
  // 开机自检：直接往屏上刷红、绿、蓝各 0.3 秒（不经过画布），看屏和接线是否正常
  const uint16_t TC[] = {0xF800, 0x07E0, 0x001F};
  for (uint16_t c : TC) { tft->fillScreen(c); delay(300); }
  Serial.println("[disp] 自检：刷了红、绿、蓝");
  cv->setUTF8Print(true);
  cv->setFont(u8g2_font_wqy16_t_gb2312);
  qrMake(apQrText());
  Serial.printf("[disp] 屏幕已启动，二维码 %u×%u\n", qrSize, qrSize);
  xTaskCreatePinnedToCore(displayTask, "disp", 6144, NULL, 1, NULL, 1);
}

// 屏幕排查（USB 串口发一个字母）：
//   H = 5 根信号线（SCL SDA RES DC CS）全部输出高电平；L = 全部低电平（之后屏幕要重启才能用）
//   S = 改用软件模拟 SPI 重新初始化屏幕，刷红、绿、蓝（排除硬件 SPI 设置问题）
void displayDebug(char c) {
  const int P[] = {TFT_SCK, TFT_MOSI, TFT_RST, TFT_DC, TFT_CS};
  if (c == 'H' || c == 'L') {
    for (int p : P) { pinMode(p, OUTPUT); digitalWrite(p, c == 'H' ? HIGH : LOW); }
    Serial.printf("[disp] 信号线全部%s电平：SCL=IO%d SDA=IO%d RES=IO%d DC=IO%d CS=IO%d\n", c == 'H' ? "高" : "低",
                  TFT_SCK, TFT_MOSI, TFT_RST, TFT_DC, TFT_CS);
  } else if (c == 'S') {
    Arduino_DataBus *sw = new Arduino_SWSPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI);
    Arduino_GFX *t2 = new Arduino_GC9A01(sw, TFT_RST, DISP_ROTATION, true);
    bool ok = t2->begin();
    const uint16_t TC[] = {0xF800, 0x07E0, 0x001F};
    for (int k = 0; k < 2; k++) for (uint16_t col : TC) { t2->fillScreen(col); delay(500); }
    Serial.printf("[disp] 软件 SPI：begin %s，刷了两轮红绿蓝\n", ok ? "OK" : "失败");
  }
}

void displaySet(const DispData &d) {
  portENTER_CRITICAL(&dispMux); dispIn = d; portEXIT_CRITICAL(&dispMux);
}
#else
struct DispData { bool phone, unoOk; uint16_t vbatMv, distCm; uint8_t mode, flags; float temp; bool camOk; uint32_t staIp; char staSsid[33]; };
void displayBegin(const String &, const String &) {}
void displaySet(const DispData &) {}
void displayDebug(char) {}
volatile uint8_t dispLang = 0;
#endif
