/*
 * Lesson 4.3: line-following car (classroom version)
 *
 * Rules:
 *   1. Read the 4 line sensors and work out whether the black line is left or right of the car (error err);
 *   2. Line on the left: left wheels slower, right wheels faster, the car turns left; and the other way round;
 *   3. The further off, the harder the turn (proportional control; bigger KP = harder turns);
 *   4. No sensor sees the line: spin toward the side where it was last seen; stop if not found within 1.5 s.
 *
 * The Line mode of the main program firmware/car_main uses the same idea.
 *
 * Remove the D0 and D1 jumpers before uploading. Then unplug USB, put the car on the line and turn POWER on.
 * The Serial Monitor (115200) prints the 4 sensor readings for debugging: lift the car and wave white paper
 * and black tape under the sensors.
 */

// ======== Change these numbers ========
const int BASE_SPEED = 40;    // straight-line speed (%): lower it first if the car runs off in bends
const int KP         = 15;    // turn strength: raise if it can't keep up in bends, lower if it wobbles
const int SEARCH_SPEED = 45;  // spin speed (%) when searching for a lost line
// keep these three the same as the top of car_main (measured on the built car)
const bool MOTOR_INVERT[4] = {false, false, true, true};   // M1 M2 M3 M4
const bool MOTOR_SIDES_SWAPPED = true;    // flip it if forward/back are right but left/right are swapped
const bool LINE_BLACK_IS_HIGH = false;    // false when white reads 1 and black reads 0
// ======================================

const uint8_t PWM_PIN[4] = {3, 5, 6, 11};          // M1 M2 M3 M4
const uint8_t PIN_SER = 4, PIN_CLK = 7, PIN_LATCH = 8;
const uint8_t PIN_LINE[4] = {A0, A1, A2, 13};       // line sensors X1 X2 X3 X4 (left to right)
const uint8_t PWM_MIN = 60;                         // PWM at which a motor just starts to turn
const uint8_t PWM_MAX = 200;

// ---------- Motors ----------
// left/right speed (%, -100..100). The 74HC595 uses 2 bits per motor: IN1, IN2
void drive(int l, int r) {
  l = constrain(l, -100, 100);
  r = constrain(r, -100, 100);
  int sp[4] = {l, l, r, r};
  if (MOTOR_SIDES_SWAPPED) { sp[0] = sp[1] = r; sp[2] = sp[3] = l; }
  uint8_t bits = 0;
  for (uint8_t m = 0; m < 4; m++) {
    int s = MOTOR_INVERT[m] ? -sp[m] : sp[m];
    if (s > 0) bits |= 1 << (2 * m);
    if (s < 0) bits |= 1 << (2 * m + 1);
  }
  digitalWrite(PIN_LATCH, LOW);
  shiftOut(PIN_SER, PIN_CLK, MSBFIRST, bits);
  digitalWrite(PIN_LATCH, HIGH);
  for (uint8_t m = 0; m < 4; m++) {
    int pwm = sp[m] == 0 ? 0 : map(abs(sp[m]), 1, 100, PWM_MIN, PWM_MAX);
    analogWrite(PWM_PIN[m], pwm);
  }
}

// ---------- Line sensors ----------
// returns 4 bits: bit0 = leftmost sensor, 1 = on the black line
uint8_t readLine() {
  uint8_t bits = 0;
  for (uint8_t k = 0; k < 4; k++) {
    bool black = digitalRead(PIN_LINE[k]) == (LINE_BLACK_IS_HIGH ? HIGH : LOW);
    if (black) bits |= 1 << k;
  }
  return bits;
}

int lastErr = 0;                 // error when the line was last seen
unsigned long lostSince = 0;     // when the line was lost (0 = not lost)

void setup() {
  pinMode(PIN_SER, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_LATCH, OUTPUT);
  for (uint8_t m = 0; m < 4; m++) pinMode(PWM_PIN[m], OUTPUT);
  for (uint8_t k = 0; k < 4; k++) pinMode(PIN_LINE[k], INPUT);
  drive(0, 0);
  Serial.begin(115200);
  delay(2000);                   // wait 2 s after power-on so you can place the car
}

void loop() {
  uint8_t line = readLine();

  // print the 4 sensors: ■ = on the line, □ = white floor
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint > 200) {
    lastPrint = millis();
    for (uint8_t k = 0; k < 4; k++) Serial.print(line & (1 << k) ? F("■") : F("□"));
    Serial.println();
  }

  // sensor positions: far left -3, center left -1, center right +1, far right +3
  const int POS[4] = {-3, -1, 1, 3};
  int sum = 0, n = 0;
  for (uint8_t k = 0; k < 4; k++) {
    if (line & (1 << k)) { sum += POS[k]; n++; }
  }

  if (n == 4) {                  // all four on the line: crossroads, go straight
    drive(BASE_SPEED, BASE_SPEED);
    lostSince = 0;
  } else if (n > 0) {            // line seen: steer by the error
    int err = sum / n;           // negative = line on the left, positive = line on the right
    lastErr = err;
    lostSince = 0;
    drive(BASE_SPEED + KP * err, BASE_SPEED - KP * err);
  } else {                       // nothing seen: line lost
    if (lostSince == 0) lostSince = millis();
    if (millis() - lostSince < 1500) {
      int d = lastErr < 0 ? -1 : 1;           // spin toward where the line was last seen
      drive(SEARCH_SPEED * d, -SEARCH_SPEED * d);
    } else {
      drive(0, 0);               // not found within 1.5 s: stop
    }
  }
  delay(10);
}
