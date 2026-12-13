/*
 * UNO 小车扩展板（v0.4）正式驱动程序  固件 v4
 *
 * 功能：
 *   - 和 ESP32-CAM 双线串口通信（57600，协议见 firmware/PROTOCOL.md，带包头和校验）
 *   - 五种模式：手动遥控 / 超声波避障 / 四路巡线 / 跟随 / 雷达扫描
 *   - 缓启动，换向前先停稳，避免电流冲击让电池保护板断电
 *   - 安全：800ms 收不到 ESP32 的命令就停车；手动前进时前方小于 15cm 自动刹车；电池过低停车
 *
 * 上传方法：
 *   1. 先拔掉 JP1、JP2，再用 USB 上传（D0/D1 要让给 USB）。
 *   2. 上传完成后断开电池，插回 JP1、JP2，接好 ESP32-CAM，再上电。
 *   3. 这个程序串口只走二进制协议，不打印文字。要调试硬件，请用 firmware/car_test。
 *
 * 引脚按 spec/pinmap.csv，电机方向位按 spec/motor_dir.csv。
 */
#include <Servo.h>

// =================== 装车后按实测修改这一段 ===================
// 用 car_test 的 1~4 命令测："正转"时轮子往后转的，把对应位改成 true
bool MOTOR_INVERT[4] = {false, false, true, true};     // M1 左前, M2 左后, M3 右前, M4 右后（2026-11-29 手机遥控实测：右侧两个反向）
// 每个电机"刚好能转起来"的 PWM（0–255）。用 car_test 的 p 命令逐个测，填测到的值再加 5。
// 速度 1% 就从这里起步，所以低速、边走边转时内侧轮也能转；各轮起转点不同造成的"有的轮先转"也由它补齐。
uint8_t PWM_MIN[4] = {60, 60, 60, 60};                  // 待实测
// 前进后退对、但左转右转反了（M1/M2 实际装在车的右边）就填 true
const bool MOTOR_SIDES_SWAPPED = true;                  // 2026-12-09 S3 板手机遥控实测：转向反了
// 直行跑偏时的快慢修正（%）：车往右偏 = 左边快，把左侧两个调小一点（比如 95），反之亦然。
uint8_t MOTOR_TRIM[4] = {100, 100, 100, 100};           // 待实测

// 巡线模块：压到黑线时引脚是高电平就填 true（待实测：用 car_test 的 N 命令看黑线上读到的是 0 还是 1）
const bool LINE_BLACK_IS_HIGH = false;   // 2026-11-29 整机实测：白纸读 1，悬空（等同黑线）读 0
// 四个探头从车的左边到右边是 X1 X2 X3 X4 就填 false；顺序反过来就填 true
const bool LINE_REVERSED = false;

// 舵机：角度变大时超声波转向车的左边就填 true（待实测）
const bool SERVO_LEFT_IS_HIGH = true;
const uint8_t SERVO_CENTER = 90;          // 超声波正对前方时的角度，装歪了就微调

// 速度参数（单位 %，最终再乘上限 PWM_MAX）
const int8_t AVOID_SPEED = 50;            // 避障前进速度
const int8_t TURN_SPEED  = 60;            // 原地转向速度
const int8_t LINE_SPEED  = 40;            // 巡线基础速度
const int8_t LINE_KP     = 15;            // 巡线纠偏力度：转弯跟不上就加大，左右摆得厉害就减小

// 跟随模式：和前方物体（手掌、书本）保持 FOLLOW_CM 的距离
const uint8_t FOLLOW_CM      = 20;        // 想保持的距离
const uint8_t FOLLOW_LOST_CM = 60;        // 超过这个距离当作"目标丢了"，开始转头找
const uint8_t FOLLOW_KP      = 4;         // 每差 1cm 给多少 % 速度
const int8_t  FOLLOW_MAX     = 60;        // 跟随最高速度 %
const uint8_t TURN_MS_PER_DEG = 6;        // 原地转 1° 大约要多少 ms（待实测：转多了就减小）

// 喇叭：J11（D2 口）接 3 针有源蜂鸣器模块。模块是低电平响的就填 true（看模块说明）
const bool BUZZER_ACTIVE_LOW = false;
// ==========================================================

// ---------- 引脚（spec/pinmap.csv） ----------
const uint8_t PIN_M1_PWM  = 3;    // M1 左前  U1.PWMA
const uint8_t PIN_SR_SER  = 4;    // 74HC595 SER
const uint8_t PIN_M2_PWM  = 5;    // M2 左后  U1.PWMB
const uint8_t PIN_M3_PWM  = 6;    // M3 右前  U2.PWMA
const uint8_t PIN_SR_CLK  = 7;    // 74HC595 SRCLK
const uint8_t PIN_SR_LAT  = 8;    // 74HC595 RCLK
const uint8_t PIN_SERVO   = 9;    // 舵机
const uint8_t PIN_US_TRIG = 10;   // 超声波 Trig
const uint8_t PIN_M4_PWM  = 11;   // M4 右后  U2.PWMB
const uint8_t PIN_US_ECHO = 12;   // 超声波 Echo
const uint8_t PIN_LINE[4] = {A0, A1, A2, 13};   // 巡线 X1 X2 X3 X4
const uint8_t PIN_VBAT    = A3;   // 电池分压 100k/47k
const uint8_t PIN_BUZZER  = 2;    // J11 扩展口（GND / +5V / SIG）
const uint8_t PWM_PIN[4]  = {PIN_M1_PWM, PIN_M2_PWM, PIN_M3_PWM, PIN_M4_PWM};

// ---------- 固定参数 ----------
const uint8_t  PWM_MAX          = 230;    // 原为 200（占空比 78%，spec 第 7 节）；2026-12-12 用户要求提速改 230（约 90%，7.7V 电池平均约 6.9V，超出 TT 电机 3–6V 额定）
const uint16_t RAMP_UP_MS       = 300;    // 加速：从 0 加到 PWM_MAX 用的时间（太短会让电池保护板断电，不要小于 250）
const uint16_t RAMP_DOWN_MS     = 80;     // 减速：从 PWM_MAX 减到 0 用的时间。减速不从电池多取电流，可以快
const uint16_t BRAKE_MS         = 150;    // 停车 / 换向时短路制动的时间，之后才松开或反向起步（待实测：停不稳就加大）
const uint16_t LINK_TIMEOUT_MS  = 800;    // 多久收不到 ESP32 就停车
const uint8_t  BLOCK_CM         = 15;     // 手动模式：前方小于这个距离禁止前进
const uint8_t  AVOID_CM         = 25;     // 避障模式：前方小于这个距离开始绕
const uint16_t VBAT_LOW_MV      = 6800;   // 低于这个电压提示电量低
const uint16_t VBAT_CUT_MV      = 6400;   // 低于这个电压持续 3 秒就停车（spec 第 2 节：UNO 板载稳压从 VIN 输入要高于约 6.2V（估））

enum Mode : uint8_t { MODE_MANUAL = 0, MODE_AVOID = 1, MODE_LINE = 2, MODE_FOLLOW = 3, MODE_RADAR = 4 };

Servo servo;
Mode mode = MODE_MANUAL;
uint8_t speedLimit = 70;          // 速度上限 %，网页可调
uint8_t servoAngle = SERVO_CENTER;
int8_t  cmdL = 0, cmdR = 0;       // 当前左右速度命令（%），用于上报
uint16_t vbatMv = 0;
uint16_t distCm = 0;              // 0 = 无回波（前方很远或没接超声波）
uint8_t lineBits = 0;
bool linkOk = false, lowBat = false, cutOff = false, frontBlocked = false;
unsigned long lastFrameMs = 0;

// =================== 电机 ===================
uint8_t srState = 0;
int16_t target[4] = {0, 0, 0, 0};       // 目标 PWM（带符号）
int16_t cur[4]    = {0, 0, 0, 0};       // 当前 PWM（带符号）
unsigned long brakeUntil[4] = {0, 0, 0, 0};   // 制动到这个时间
int8_t  brakeDir[4] = {0, 0, 0, 0};          // 制动时保持的方向位（+1 / -1），0 = 不制动

void srWrite(uint8_t v) {
  srState = v;
  digitalWrite(PIN_SR_LAT, LOW);
  shiftOut(PIN_SR_SER, PIN_SR_CLK, MSBFIRST, v);   // 最后送出的 bit0 落在 Q0
  digitalWrite(PIN_SR_LAT, HIGH);
}

// 把 cur[] 写到 74HC595 和 PWM。只在速度为 0 时才会改方向（motorUpdate 保证），所以不会带载换向。
// 速度为 0 且在制动时间内：保持原来的方向位、PWM = 0，TB6612 输出为短路制动
// （东芝 TB6612FNG 数据手册 2007-06-30 第 4 页 H-SW Operating Description：PWM 低电平期间两路输出接地 = Short brake）。
// 制动结束后两个方向位都清零，电机松开。
void motorOutput() {
  unsigned long now = millis();
  uint8_t v = 0;
  for (uint8_t m = 0; m < 4; m++) {
    int16_t s = cur[m];
    if (s == 0 && brakeDir[m]) {
      if ((long)(now - brakeUntil[m]) < 0) s = brakeDir[m]; else brakeDir[m] = 0;
    }
    if (MOTOR_INVERT[m]) s = -s;
    if (s > 0) v |= 1 << (2 * m);          // IN1
    else if (s < 0) v |= 1 << (2 * m + 1); // IN2
  }
  if (v != srState) srWrite(v);
  for (uint8_t m = 0; m < 4; m++) analogWrite(PWM_PIN[m], abs(cur[m]));
}

void startBrake(uint8_t m, int16_t fromPwm) {
  if (fromPwm == 0) return;
  brakeDir[m] = fromPwm > 0 ? 1 : -1;
  brakeUntil[m] = millis() + BRAKE_MS;
}

// 立即停（急停）：所有电机马上进入短路制动
void motorsHalt() {
  for (uint8_t m = 0; m < 4; m++) {
    startBrake(m, cur[m]);
    target[m] = cur[m] = 0;
  }
  cmdL = cmdR = 0;
  motorOutput();
}

// 每 10ms 调一次，让 cur 靠近 target：
// - 加速慢（RAMP_UP_MS，限制起步电流）；减速快（RAMP_DOWN_MS）；
// - 减到起转点以下直接归零并短路制动 BRAKE_MS；要换向的电机等制动结束再反向起步（同方向不用等）；
// - 起步直接从该电机的起转点 PWM_MIN 开始。
void motorUpdate() {
  static unsigned long last = 0;
  unsigned long now = millis();
  if (now - last < 10) return;
  last = now;
  const int16_t up = max(1, (int16_t)((long)PWM_MAX * 10 / RAMP_UP_MS));
  const int16_t down = max(1, (int16_t)((long)PWM_MAX * 10 / RAMP_DOWN_MS));
  for (uint8_t m = 0; m < 4; m++) {
    int16_t c = cur[m], goal = target[m];
    if ((c > 0 && goal < 0) || (c < 0 && goal > 0)) goal = 0;          // 换向：先停
    if (c == 0) {
      // 制动中：同方向可以马上再起步；反方向要等制动结束（电机停稳再反转，起步电流小）
      bool waitRev = brakeDir[m] && (long)(now - brakeUntil[m]) < 0 && (goal > 0 ? 1 : -1) != brakeDir[m];
      if (goal != 0 && !waitRev) c = goal > 0 ? min(goal, (int16_t)PWM_MIN[m]) : max(goal, (int16_t)-PWM_MIN[m]);
    } else if (abs(goal) > abs(c)) {
      c = c > 0 ? min(goal, c + up) : max(goal, c - up);
    } else if (abs(goal) < abs(c)) {
      c = c > 0 ? max(goal, c - down) : min(goal, c + down);
      if (abs(c) < PWM_MIN[m] && goal == 0) { startBrake(m, cur[m]); c = 0; }
    }
    cur[m] = c;
  }
  motorOutput();
}

// 速度 % → PWM：1% 对应该电机的起转点，100% 对应 PWM_MAX，再乘速度上限和快慢修正
int16_t pctToPwm(uint8_t m, int16_t pct) {
  pct = constrain(pct, -100, 100);
  if (pct == 0) return 0;
  long span = (long)abs(pct) * speedLimit * MOTOR_TRIM[m] / 100;          // 0–10000
  int16_t pwm = PWM_MIN[m] + (long)(PWM_MAX - PWM_MIN[m]) * span / 10000L;
  pwm = constrain(pwm, PWM_MIN[m], PWM_MAX);
  return pct > 0 ? pwm : -pwm;
}

// 四个轮子分别给速度（%），预留给麦轮
void drive4(int8_t a, int8_t b, int8_t c, int8_t d) {
  target[0] = pctToPwm(0, a); target[1] = pctToPwm(1, b);
  target[2] = pctToPwm(2, c); target[3] = pctToPwm(3, d);
  cmdL = (a + b) / 2; cmdR = (c + d) / 2;
}

// 左侧 M1 M2，右侧 M3 M4
void drive(int16_t l, int16_t r) {
  l = constrain(l, -100, 100); r = constrain(r, -100, 100);
  if (MOTOR_SIDES_SWAPPED) drive4(r, r, l, l);
  else drive4(l, l, r, r);
}

// =================== 传感器 ===================
uint16_t measureCm() {
  digitalWrite(PIN_US_TRIG, LOW);  delayMicroseconds(3);
  digitalWrite(PIN_US_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_US_TRIG, LOW);
  unsigned long us = pulseIn(PIN_US_ECHO, HIGH, 20000UL);   // 约 3.4m 超时（再远用不上，少等一点，串口和电机更及时）
  return us ? (uint16_t)(us / 58) : 0;
}

// 测一次并把 (舵机角度, 距离) 发给 ESP32，网页画雷达图用
uint16_t measureReport() {
  uint16_t d = measureCm();
  queueScan(servoAngle, d);
  return d;
}

// 0 当作"很远"，方便比较
uint16_t distOrFar(uint16_t d) { return d == 0 ? 999 : d; }

uint8_t readLine() {
  uint8_t bits = 0;
  for (uint8_t k = 0; k < 4; k++) {
    bool black = digitalRead(PIN_LINE[k]) == (LINE_BLACK_IS_HIGH ? HIGH : LOW);
    uint8_t pos = LINE_REVERSED ? 3 - k : k;
    if (black) bits |= 1 << pos;              // bit0 = 最左边的探头
  }
  return bits;
}

long readVccMv() {                            // 用内部 1.1V 基准反算 AVcc
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
  delay(2);
  ADCSRA |= _BV(ADSC);
  while (bit_is_set(ADCSRA, ADSC)) {}
  long raw = ADC;
  return raw ? 1125300L / raw : 5000;
}

uint16_t readVbatMv() {
  long vcc = readVccMv();
  analogRead(PIN_VBAT);                       // 切换通道后丢弃第一次
  long sum = 0;
  for (uint8_t i = 0; i < 8; i++) sum += analogRead(PIN_VBAT);
  return (uint16_t)(sum * vcc / 8 / 1023 * 147 / 47);
}

void setServo(int a) {
  servoAngle = constrain(a, 20, 160);
  servo.write(servoAngle);
}

int servoSide(bool left, uint8_t off) {      // 让超声波转向左边或右边 off 度
  bool high = (left == SERVO_LEFT_IS_HIGH);
  return high ? SERVO_CENTER + off : SERVO_CENTER - off;
}

// =================== 模式 ===================

// ---- 避障：前进，前方太近就停下，左右各看一眼，往远的一边转 ----
enum AvoidState : uint8_t { AV_FWD, AV_LOOK_L, AV_LOOK_R, AV_BACK, AV_TURN };
AvoidState av = AV_FWD;
unsigned long avT = 0;
uint16_t avL = 0, avR = 0;
int8_t avTurnDir = 1;                         // +1 右转，-1 左转

void avoidStart(uint8_t s) { av = (AvoidState)s; avT = millis(); }

void avoidUpdate() {
  unsigned long dt = millis() - avT;
  switch (av) {
    case AV_FWD:
      if (distOrFar(distCm) < AVOID_CM) {
        motorsHalt();
        setServo(servoSide(true, 60));
        avoidStart(AV_LOOK_L);
      } else drive(AVOID_SPEED, AVOID_SPEED);
      break;
    case AV_LOOK_L:
      if (dt > 450) {
        avL = distOrFar(measureReport());
        setServo(servoSide(false, 60));
        avoidStart(AV_LOOK_R);
      }
      break;
    case AV_LOOK_R:
      if (dt > 600) {
        avR = distOrFar(measureReport());
        setServo(SERVO_CENTER);
        avTurnDir = (avL > avR) ? -1 : 1;
        if (avL < AVOID_CM && avR < AVOID_CM) { drive(-AVOID_SPEED, -AVOID_SPEED); avoidStart(AV_BACK); }
        else { drive(TURN_SPEED * avTurnDir, -TURN_SPEED * avTurnDir); avoidStart(AV_TURN); }
      }
      break;
    case AV_BACK:                             // 两边都堵：后退一段再转
      if (dt > 800) { drive(TURN_SPEED * avTurnDir, -TURN_SPEED * avTurnDir); avoidStart(AV_TURN); }
      break;
    case AV_TURN:
      if (dt > 700) { drive(0, 0); avoidStart(AV_FWD); }
      break;
  }
}

// ---- 巡线：按压线的探头位置做比例纠偏，丢线后按最后的方向原地找线 ----
int8_t lineLastErr = 0;
unsigned long lineLostMs = 0;

void lineUpdate() {
  static const int8_t POS[4] = {-3, -1, 1, 3};
  int8_t sum = 0, n = 0;
  for (uint8_t k = 0; k < 4; k++) if (lineBits & (1 << k)) { sum += POS[k]; n++; }
  if (n == 4) { drive(LINE_SPEED, LINE_SPEED); lineLostMs = 0; return; }   // 十字路口，直走
  if (n > 0) {
    int8_t err = sum / n;                    // 负 = 线在左边
    lineLastErr = err;
    lineLostMs = 0;
    drive(LINE_SPEED + LINE_KP * err, LINE_SPEED - LINE_KP * err);
    return;
  }
  if (lineLostMs == 0) lineLostMs = millis();
  if (millis() - lineLostMs < 1500) {        // 丢线：往最后看到线的一边原地转
    int8_t d = lineLastErr < 0 ? -1 : 1;
    drive(TURN_SPEED * d, -TURN_SPEED * d);
  } else drive(0, 0);                        // 找了 1.5 秒还没找到，停下
}

// ---- 跟随：保持距离；目标丢了就转头找最近的物体，再转过去 ----
enum FollowState : uint8_t { FL_TRACK, FL_SEARCH, FL_TURN };
FollowState fl = FL_TRACK;
unsigned long flT = 0, flLostMs = 0;
uint8_t flAngle = 30, flBestAngle = 90;
uint16_t flBest = 999, flTurnMs = 0;

void followUpdate() {
  unsigned long now = millis();
  switch (fl) {
    case FL_TRACK: {
      uint16_t d = distCm;
      if (d == 0 || d > FOLLOW_LOST_CM) {
        drive(0, 0);
        if (flLostMs == 0) flLostMs = now;
        if (now - flLostMs > 800) {                 // 丢了 0.8 秒：开始左右扫描
          flAngle = 30; flBest = 999; flBestAngle = SERVO_CENTER;
          setServo(flAngle); fl = FL_SEARCH; flT = now;
        }
        break;
      }
      flLostMs = 0;
      int16_t err = (int16_t)d - FOLLOW_CM;
      if (abs(err) <= 3) drive(0, 0);              // 差 3cm 以内不动，免得来回抖
      else {
        int16_t sp = constrain(err * FOLLOW_KP, -FOLLOW_MAX, FOLLOW_MAX);
        drive(sp, sp);
      }
      break;
    }
    case FL_SEARCH:
      if (now - flT >= 150) {
        uint16_t d = measureReport();
        if (d > 0 && d < FOLLOW_LOST_CM && d < flBest) { flBest = d; flBestAngle = flAngle; }
        flT = now;
        if (flAngle < 150) { flAngle += 15; setServo(flAngle); break; }
        setServo(SERVO_CENTER);
        if (flBest == 999) { fl = FL_TRACK; flLostMs = now; break; }   // 没找到：过一会再扫
        int16_t off = (int16_t)flBestAngle - SERVO_CENTER;
        bool left = (off > 0) == SERVO_LEFT_IS_HIGH;
        flTurnMs = abs(off) * TURN_MS_PER_DEG;
        if (flTurnMs < 60) { fl = FL_TRACK; flLostMs = 0; break; }      // 就在正前方
        drive(left ? -TURN_SPEED : TURN_SPEED, left ? TURN_SPEED : -TURN_SPEED);
        fl = FL_TURN;
      }
      break;
    case FL_TURN:
      if (now - flT >= flTurnMs + RAMP_UP_MS / 2) { drive(0, 0); fl = FL_TRACK; flLostMs = 0; }
      break;
  }
}

// ---- 雷达：车不动，舵机来回扫，每 5° 测一次距离发给网页 ----
uint8_t rdAngle = 20;
int8_t rdStep = 5;
unsigned long rdT = 0;

void radarUpdate() {
  if (millis() - rdT < 80) return;
  rdT = millis();
  measureReport();
  if (rdAngle >= 160) rdStep = -5;
  if (rdAngle <= 20) rdStep = 5;
  rdAngle += rdStep;
  setServo(rdAngle);
}

// ---- 喇叭（不阻塞）----
unsigned long buzzUntil = 0;
void buzzer(bool on) { digitalWrite(PIN_BUZZER, on != BUZZER_ACTIVE_LOW ? HIGH : LOW); }

void setMode(uint8_t m) {
  if (m > MODE_RADAR) return;
  motorsHalt();
  setServo(SERVO_CENTER);
  mode = (Mode)m;
  av = AV_FWD;
  lineLostMs = 0;
  fl = FL_TRACK; flLostMs = 0;
  rdAngle = SERVO_CENTER;
}

// =================== 串口协议 ===================
// 扩展板 v0.4：标准双线串口。D0 收 ESP32 的 TX；D1 经 JP2、470Ω、肖特基二极管只能把 ESP32 的 RX 拉低
// （高电平靠 ESP32 一侧的上拉）。两边各说各的：UNO 每 100ms 主动发一次状态，有雷达点就随时发。
const uint32_t LINK_BAUD = 57600;
const uint16_t STATUS_MS = 100;
unsigned long statusMs = 0;
uint8_t scanA[8]; uint16_t scanD[8];
uint8_t scanHead = 0, scanTail = 0;
const uint8_t MAX_LEN = 16;
uint8_t rxBuf[MAX_LEN];
uint8_t rxState = 0, rxLen = 0, rxPos = 0, rxChk = 0;

void handleFrame(uint8_t cmd, const uint8_t *d, uint8_t n) {
  if (cmd >= 0x80) return;                           // 不是 ESP32 发的命令
  if (cmd == 0x09) return;                           // POLL：旧协议的询问帧，现在状态是主动发的；也不算心跳
  lastFrameMs = millis();
  switch (cmd) {
    case 0x01:                                       // DRIVE 左 右
      if (n < 2) return;
      if (mode != MODE_MANUAL) {
        if (d[0] == 0 && d[1] == 0) return;          // 自动模式下忽略摇杆归零
        setMode(MODE_MANUAL);                        // 一动摇杆就切回手动（人工接管）
      }
      drive((int8_t)d[0], (int8_t)d[1]);
      break;
    case 0x02: setMode(MODE_MANUAL); break;          // STOP
    case 0x03: if (n >= 1 && mode == MODE_MANUAL) setServo(d[0]); break;
    case 0x04: if (n >= 1 && !cutOff) setMode(d[0]); break;
    case 0x05: if (n >= 1) speedLimit = constrain(d[0], 30, 100); break;
    case 0x06: break;                                // HEARTBEAT
    case 0x08:                                       // HORN 时长（×10ms）
      if (n >= 1) { buzzer(true); buzzUntil = millis() + d[0] * 10UL; }
      break;
    case 0x07:                                       // DRIVE4
      if (n < 4) return;
      if (mode != MODE_MANUAL) setMode(MODE_MANUAL);
      drive4(d[0], d[1], d[2], d[3]);
      break;
  }
}

void serialPoll() {
  while (Serial.available()) {
    uint8_t b = Serial.read();
    switch (rxState) {
      case 0: if (b == 0xAA) rxState = 1; break;
      case 1: rxState = (b == 0x55) ? 2 : (b == 0xAA ? 1 : 0); break;
      case 2:
        if (b == 0 || b > MAX_LEN) { rxState = 0; break; }
        rxLen = b; rxPos = 0; rxChk = b; rxState = 3; break;
      case 3:
        rxBuf[rxPos++] = b; rxChk ^= b;
        if (rxPos == rxLen) rxState = 4;
        break;
      case 4:
        if (b == rxChk) handleFrame(rxBuf[0], rxBuf + 1, rxLen - 1);
        rxState = 0;
        break;
    }
  }
}

void sendStatus() {
  uint8_t flags = (lowBat ? 1 : 0) | (cutOff ? 2 : 0) | (linkOk ? 4 : 0) | (frontBlocked ? 8 : 0) |
                  (SERVO_LEFT_IS_HIGH ? 16 : 0);
  uint8_t d[12] = {
    0x81,
    (uint8_t)(vbatMv & 0xFF), (uint8_t)(vbatMv >> 8),
    (uint8_t)(distCm & 0xFF), (uint8_t)(distCm >> 8),
    lineBits, (uint8_t)mode, flags, (uint8_t)cmdL, (uint8_t)cmdR, servoAngle, speedLimit
  };
  uint8_t chk = sizeof(d);
  for (uint8_t i = 0; i < sizeof(d); i++) chk ^= d[i];
  Serial.write(0xAA); Serial.write(0x55); Serial.write((uint8_t)sizeof(d));
  Serial.write(d, sizeof(d));
  Serial.write(chk);
}

void queueScan(uint8_t angle, uint16_t dist) {     // 先存起来，在 linkSend() 里发
  uint8_t next = (scanHead + 1) % 8;
  if (next == scanTail) scanTail = (scanTail + 1) % 8;   // 满了丢最旧的
  scanA[scanHead] = angle; scanD[scanHead] = dist; scanHead = next;
}

void sendScan(uint8_t angle, uint16_t dist) {
  uint8_t d[4] = {0x82, angle, (uint8_t)(dist & 0xFF), (uint8_t)(dist >> 8)};
  uint8_t chk = sizeof(d);
  for (uint8_t i = 0; i < sizeof(d); i++) chk ^= d[i];
  Serial.write(0xAA); Serial.write(0x55); Serial.write((uint8_t)sizeof(d));
  Serial.write(d, sizeof(d));
  Serial.write(chk);
}

// 发送缓冲（64 字节）有空位才发，保证 Serial.write 不会卡住主循环
void linkSend() {
  while (scanTail != scanHead && Serial.availableForWrite() >= 9) {
    sendScan(scanA[scanTail], scanD[scanTail]); scanTail = (scanTail + 1) % 8;
  }
  if (millis() - statusMs >= STATUS_MS && Serial.availableForWrite() >= 16) {
    sendStatus(); statusMs = millis();
  }
}

// =================== 主程序 ===================
void setup() {
  // 先把 PWM 拉低，再清 74HC595 方向位（spec 第 7 节）
  for (uint8_t m = 0; m < 4; m++) { pinMode(PWM_PIN[m], OUTPUT); digitalWrite(PWM_PIN[m], LOW); }
  // D3、D11（Timer2）默认 490Hz，D5、D6（Timer0）是 980Hz：前后轮同样的占空比转速会有差别。
  // 把 Timer2 改成快速 PWM，四个电机都是 980Hz。（Timer2 不能再给 tone() 用，本程序也不用）
  TCCR2A |= _BV(WGM21);
  pinMode(PIN_SR_SER, OUTPUT); pinMode(PIN_SR_CLK, OUTPUT); pinMode(PIN_SR_LAT, OUTPUT);
  srWrite(0);
  pinMode(PIN_US_TRIG, OUTPUT); digitalWrite(PIN_US_TRIG, LOW);
  pinMode(PIN_US_ECHO, INPUT);
  for (uint8_t k = 0; k < 4; k++) pinMode(PIN_LINE[k], INPUT);
  pinMode(PIN_BUZZER, OUTPUT); buzzer(false);

  Serial.begin(LINK_BAUD);
  servo.attach(PIN_SERVO);
  setServo(SERVO_CENTER);
  vbatMv = readVbatMv();
}

void loop() {
  unsigned long now = millis();
  serialPoll();
  linkSend();

  // 链路超时：停车并回到手动
  linkOk = lastFrameMs != 0 && now - lastFrameMs < LINK_TIMEOUT_MS;
  if (!linkOk && (mode != MODE_MANUAL || target[0] || target[1] || target[2] || target[3])) setMode(MODE_MANUAL);

  // 电池：每 250ms 测一次，平滑后判断
  static unsigned long tBat = 0, lowSince = 0;
  if (now - tBat >= 250) {
    tBat = now;
    uint16_t v = readVbatMv();
    vbatMv = (uint16_t)(((uint32_t)vbatMv * 3 + v) / 4);
    lowBat = vbatMv < VBAT_LOW_MV;
    if (vbatMv < VBAT_CUT_MV) {
      if (lowSince == 0) lowSince = now;
      if (now - lowSince > 3000 && !cutOff) { cutOff = true; setMode(MODE_MANUAL); }
    } else {
      lowSince = 0;
      if (vbatMv > VBAT_LOW_MV) cutOff = false;     // 换了电池（或打开电池开关）就恢复
    }
  }
  if (cutOff) { target[0] = target[1] = target[2] = target[3] = 0; cmdL = cmdR = 0; }

  // 超声波：每 70ms 测一次（避障在转头时自己测）
  static unsigned long tUs = 0;
  static uint8_t nearCnt = 0;                         // 连续 2 次测到太近才禁止前进，偶发误读不让车一顿一顿
  bool servoBusy = (mode == MODE_AVOID && av != AV_FWD) || (mode == MODE_FOLLOW && fl != FL_TRACK) || mode == MODE_RADAR;
  if (now - tUs >= 70 && !servoBusy) {
    tUs = now;
    distCm = measureReport();
    nearCnt = distOrFar(distCm) < BLOCK_CM ? min(nearCnt + 1, 2) : 0;
  }
  if (buzzUntil && (long)(now - buzzUntil) >= 0) { buzzer(false); buzzUntil = 0; }
  frontBlocked = nearCnt >= 2;

  lineBits = readLine();

  if (!cutOff) {
    if (mode == MODE_AVOID) avoidUpdate();
    else if (mode == MODE_LINE) lineUpdate();
    else if (mode == MODE_FOLLOW) followUpdate();
    else if (mode == MODE_RADAR) radarUpdate();
    else if (frontBlocked) {                          // 手动：前方太近，禁止前进（还能后退和原地转）
      for (uint8_t m = 0; m < 4; m++)
        if (target[m] > 0 && cmdL > 0 && cmdR > 0) target[m] = 0;
    }
  }

  motorUpdate();
  serialPoll();
  linkSend();

}
