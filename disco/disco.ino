/*
 * Laser Spirograph - Disco Mode (Standalone Auto-Start)
 *
 * Behavior:
 *   - Starts automatically on power-up or Uno reset (no computer needed).
 *   - Soft-starts Motor 1 and Motor 2 sequentially to avoid dual-motor inrush.
 *   - Independently varies Motor 1 (28%-38%) and Motor 2 (22%-30%) speeds
 *     gradually (1% at a time, every 500 ms) at 31.4 kHz ultrasonic Slow Decay.
 *   - After reaching each target speed, each motor holds for 2.5 to 6.0 s
 *     before picking a new random target and gliding smoothly 1% at a time.
 *   - Cycles the 3 RGB lasers (via 2N2222A NPN switches) through:
 *       R -> G -> B -> RG -> RB -> GB -> RGB  (20 seconds each)
 *     synchronized with the motors: lasers turn ON only after both motors
 *     are spinning, and turn OFF immediately before stopping the motors.
 *   - Push button between D4 and GND toggles motors + lasers ON / OFF.
 *   - Optional Serial Monitor (9600 baud): shows live speed & color changes and
 *     accepts 's'/SPACE=stop, 'g'=resume, 'o'=flip M2 dir, 'l'=lasers, 'c'=next color.
 *
 * Wiring (Arduino Uno R3 <-> DRV8833, 2N2222A Laser Switches & Button):
 *   D3  (PWM, Timer2 31.4kHz) -> DRV8833 AIN1   (Motor 1)
 *   D11 (PWM, Timer2 31.4kHz) -> DRV8833 AIN2   (Motor 1)
 *   D9  (PWM, Timer1 31.4kHz) -> DRV8833 BIN1   (Motor 2)
 *   D10 (PWM, Timer1 31.4kHz) -> DRV8833 BIN2   (Motor 2)
 *   D7                        -> 470 Ohm -> 2N2222A Base (Red Laser 650 nm)
 *   D8                        -> 470 Ohm -> 2N2222A Base (Green Laser 520 nm)
 *   D12                       -> 470 Ohm -> 2N2222A Base (Blue Laser 450 nm, moved from D11)
 *   D4  (INPUT_PULLUP)        -> Push button -> GND (toggle ON/OFF)
 *   GND                       -> DRV8833 GND + all 2N2222A Emitters + Sunshine 5V 4A GND
 *
 *   Each 2N2222A (flat face toward you, legs down):
 *     Left   = Emitter   -> Common GND
 *     Middle = Base      -> 470 Ohm resistor -> Uno pin (D7 / D8 / D12)
 *     Right  = Collector -> Laser (-) black/blue wire
 *     Laser (+) red wire -> Sunshine 5V 4A (+5V) rail
 *
 *   DRV8833 VM / VCC    -> Sunshine 5V 4A (+5V) + 3x 47 uF (50V) caps
 *   DRV8833 EEP / SLEEP -> Sunshine 5V 4A (+5V)
 */

// Hardware PWM pins on Timer2 (M1) and Timer1 (M2) - both 31.4 kHz
const uint8_t IN1_PINS[2] = { 3, 9 };   // M1=D3  (Timer2), M2=D9  (Timer1)
const uint8_t IN2_PINS[2] = { 11, 10 }; // M1=D11 (Timer2), M2=D10 (Timer1)

// RGB laser low-side 2N2222A base pins (through 470 Ohm resistors)
const uint8_t LASER_RED_PIN   = 7;   // D7  -> Red (650 nm)
const uint8_t LASER_GREEN_PIN = 8;   // D8  -> Green (520 nm)
const uint8_t LASER_BLUE_PIN  = 12;  // D12 -> Blue (450 nm; D11 is used by M1)

// Momentary push button between D4 and GND (uses internal pull-up)
const uint8_t BUTTON_PIN = 4;
const unsigned long DEBOUNCE_MS = 50UL;

// Independent disco speed bounds per motor: M1 = 28%..38%, M2 = 22%..30%
const uint8_t MIN_PCT[2] = { 28, 22 };
const uint8_t MAX_PCT[2] = { 38, 30 };

// Timing for gradual 1% morphing & RGB laser color cycling
const unsigned long HOLD_MIN_MS   = 2500UL;  // Min hold at target speed before next pick
const unsigned long HOLD_MAX_MS   = 6000UL;  // Max hold at target speed before next pick
const unsigned long GLIDE_STEP_MS = 500UL;   // Gradual 1% step every 500 ms (2% per second)
const unsigned long COLOR_STEP_MS = 20000UL; // 20 seconds per RGB laser combination

// 7-step laser sequence: R, G, B, RG, RB, GB, RGB (bit0=R, bit1=G, bit2=B)
const uint8_t COLOR_SEQ[] = {
  0b001, // R
  0b010, // G
  0b100, // B
  0b011, // RG
  0b101, // RB
  0b110, // GB
  0b111  // RGB
};
const char* const COLOR_NAMES[] = { "R", "G", "B", "RG", "RB", "GB", "RGB" };
const uint8_t NUM_COLORS = sizeof(COLOR_SEQ) / sizeof(COLOR_SEQ[0]);

// M1 FWD, M2 REV creates rich floral/star spirograph patterns (set false for same direction)
const bool START_OPPOSITE_DIRS = true;

int8_t        mDir[2]          = { 1, START_OPPOSITE_DIRS ? -1 : 1 };
uint8_t       mCurrentPct[2]   = { 0, 0 };
uint8_t       mTargetPct[2]    = { MIN_PCT[0], MIN_PCT[1] };
unsigned long mNextTargetMs[2] = { 0, 0 };
unsigned long mLastGlideMs[2]  = { 0, 0 };

bool running = false;
bool lasersOn = false;
uint8_t colorIndex = 0;
unsigned long lastColorChangeMs = 0;

// Button debounce state (HIGH = released, LOW = pressed)
bool btnLastRaw = HIGH;
bool btnStable  = HIGH;
unsigned long btnLastChangeMs = 0;

void enableUltrasonicPwm() {
#if defined(__AVR_ATmega328P__) || defined(__AVR_ATmega168__)
  // Timer1 (D9, D10) prescaler 1 -> 31.37 kHz Phase-Correct PWM
  TCCR1B = (TCCR1B & 0xF8) | 0x01;
  // Timer2 (D3, D11) prescaler 1 -> 31.37 kHz Phase-Correct PWM
  TCCR2B = (TCCR2B & 0xF8) | 0x01;
#endif
}

uint8_t pctToPwm(uint8_t pct) {
  if (pct >= 100) return 255;
  return (uint8_t)(((unsigned long)pct * 255UL + 50UL) / 100UL);
}

void writeMotorPct(uint8_t idx, uint8_t pct) {
  uint8_t in1Pin = IN1_PINS[idx];
  uint8_t in2Pin = IN2_PINS[idx];
  int8_t  dir    = mDir[idx];
  uint8_t pwm    = pctToPwm(pct);

  if (pwm == 0 || dir == 0) {
    analogWrite(in1Pin, 0);
    analogWrite(in2Pin, 0);
    return;
  }

  // DRV8833 Slow Decay mode
  if (dir > 0) {
    digitalWrite(in1Pin, HIGH);
    analogWrite(in2Pin, 255 - pwm);
  } else {
    digitalWrite(in2Pin, HIGH);
    analogWrite(in1Pin, 255 - pwm);
  }
}

void applyLaserMask(uint8_t mask) {
  digitalWrite(LASER_RED_PIN,   (mask & 0b001) ? HIGH : LOW);
  digitalWrite(LASER_GREEN_PIN, (mask & 0b010) ? HIGH : LOW);
  digitalWrite(LASER_BLUE_PIN,  (mask & 0b100) ? HIGH : LOW);
}

void setLasers(bool on) {
  lasersOn = on;
  if (on) {
    applyLaserMask(COLOR_SEQ[colorIndex]);
  } else {
    applyLaserMask(0);
  }
}

void updateColorCycle(unsigned long now) {
  if (!lasersOn) return;
  if ((now - lastColorChangeMs) >= COLOR_STEP_MS) {
    lastColorChangeMs = now;
    colorIndex = (colorIndex + 1) % NUM_COLORS;
    applyLaserMask(COLOR_SEQ[colorIndex]);
    Serial.print(F("[COLOR] "));
    Serial.println(COLOR_NAMES[colorIndex]);
  }
}

void stopBoth() {
  // Safety interlock: always cut lasers FIRST before stopping mirrors
  setLasers(false);
  running = false;
  mCurrentPct[0] = 0;
  mCurrentPct[1] = 0;
  writeMotorPct(0, 0);
  writeMotorPct(1, 0);
  digitalWrite(LED_BUILTIN, LOW);
}

uint8_t pickRandomPct(uint8_t idx, uint8_t avoidCurrent) {
  uint8_t lo = MIN_PCT[idx];
  uint8_t hi = MAX_PCT[idx];
  uint8_t candidate = (uint8_t)random(lo, hi + 1);
  // Ensure the new target differs by at least 2% so the pattern visibly morphs
  if (abs((int)candidate - (int)avoidCurrent) < 2) {
    if (avoidCurrent - lo > hi - avoidCurrent) {
      candidate = (uint8_t)random(lo, avoidCurrent - 1);
    } else {
      candidate = (uint8_t)random(avoidCurrent + 2, hi + 1);
    }
  }
  return candidate;
}

void printDiscoStatus(const char* eventTag) {
  Serial.print(F("["));
  Serial.print(eventTag);
  Serial.print(F("] M1:"));
  Serial.print(mDir[0] > 0 ? F("FWD ") : F("REV "));
  Serial.print(mCurrentPct[0]);
  Serial.print(F("%->"));
  Serial.print(mTargetPct[0]);
  Serial.print(F("% | M2:"));
  Serial.print(mDir[1] > 0 ? F("FWD ") : F("REV "));
  Serial.print(mCurrentPct[1]);
  Serial.print(F("%->"));
  Serial.print(mTargetPct[1]);
  Serial.println(F("%"));
}

void softStartMotor(uint8_t idx, uint8_t targetPct) {
  for (uint8_t p = 2; p <= targetPct; p += 2) {
    mCurrentPct[idx] = p;
    writeMotorPct(idx, p);
    delay(25);
  }
  mCurrentPct[idx] = targetPct;
  mTargetPct[idx]  = targetPct;
  writeMotorPct(idx, targetPct);
}

void startDisco() {
  uint8_t start1 = (uint8_t)random(MIN_PCT[0], MAX_PCT[0] + 1);
  uint8_t start2 = (uint8_t)random(MIN_PCT[1], MAX_PCT[1] + 1);

  Serial.println(F(">>> Starting DISCO mode (staggered soft-start)..."));

  // Staggered soft-start: M1 first, then M2 (avoids combined inrush spike)
  softStartMotor(0, start1);
  delay(100);
  softStartMotor(1, start2);

  // Brief settle so both mirrors are spinning before enabling the laser cycle
  delay(100);
  colorIndex = 0;
  lastColorChangeMs = millis();
  setLasers(true);
  Serial.print(F("[COLOR] "));
  Serial.println(COLOR_NAMES[colorIndex]);

  unsigned long now = millis();
  // Stagger first target changes so M1 and M2 never change in lockstep
  mNextTargetMs[0] = now + (unsigned long)random(HOLD_MIN_MS, HOLD_MAX_MS);
  mNextTargetMs[1] = now + (unsigned long)random(HOLD_MIN_MS / 2UL, HOLD_MAX_MS);
  mLastGlideMs[0]  = now;
  mLastGlideMs[1]  = now;

  running = true;
  digitalWrite(LED_BUILTIN, HIGH);
  printDiscoStatus("DISCO");
}

void updateMotor(uint8_t idx, unsigned long now) {
  if (mCurrentPct[idx] != mTargetPct[idx]) {
    // Gradually step by 1% every GLIDE_STEP_MS until reaching target
    if ((now - mLastGlideMs[idx]) >= GLIDE_STEP_MS) {
      mLastGlideMs[idx] = now;
      if (mCurrentPct[idx] < mTargetPct[idx]) mCurrentPct[idx]++;
      else                                    mCurrentPct[idx]--;
      writeMotorPct(idx, mCurrentPct[idx]);

      // Once target is reached, start hold timer before picking next random speed
      if (mCurrentPct[idx] == mTargetPct[idx]) {
        mNextTargetMs[idx] = now + (unsigned long)random(HOLD_MIN_MS, HOLD_MAX_MS);
      }
    }
  } else if ((long)(now - mNextTargetMs[idx]) >= 0) {
    // Hold complete: pick a new random target % and begin gradual 1% glide
    mTargetPct[idx]   = pickRandomPct(idx, mCurrentPct[idx]);
    mLastGlideMs[idx] = now;
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    printDiscoStatus(idx == 0 ? "M1" : "M2");
  }
}

void handleButton(unsigned long now) {
  bool raw = digitalRead(BUTTON_PIN);
  if (raw != btnLastRaw) {
    btnLastRaw = raw;
    btnLastChangeMs = now;
  }

  if ((now - btnLastChangeMs) >= DEBOUNCE_MS && raw != btnStable) {
    btnStable = raw;
    if (btnStable == LOW) {
      // Falling edge (button pressed): toggle disco (motors + lasers) ON / OFF
      if (running) {
        stopBoth();
        Serial.println(F("[BTN] Motors & lasers OFF (press button to start)"));
      } else {
        Serial.println(F("[BTN] Starting DISCO (motors + lasers)..."));
        startDisco();
      }
    }
  }
}

void handleSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == 's' || c == 'S' || c == ' ') {
      stopBoth();
      Serial.println(F("[STOP] Motors & lasers OFF (press 'g' to resume disco)"));
    } else if (c == 'g' || c == 'G') {
      if (!running) startDisco();
    } else if (c == 'l' || c == 'L') {
      if (running) {
        setLasers(!lasersOn);
        if (lasersOn) {
          lastColorChangeMs = millis();
          Serial.print(F("[LASERS] ON ("));
          Serial.print(COLOR_NAMES[colorIndex]);
          Serial.println(F(")"));
        } else {
          Serial.println(F("[LASERS] OFF"));
        }
      } else {
        Serial.println(F("[LASERS] Blocked while motors are stopped (safety)"));
      }
    } else if (c == 'c' || c == 'C') {
      if (running && lasersOn) {
        colorIndex = (colorIndex + 1) % NUM_COLORS;
        lastColorChangeMs = millis();
        applyLaserMask(COLOR_SEQ[colorIndex]);
        Serial.print(F("[COLOR] "));
        Serial.println(COLOR_NAMES[colorIndex]);
      }
    } else if (c == 'o' || c == 'O') {
      if (running) {
        bool wasLasersOn = lasersOn;
        uint8_t saved2 = mCurrentPct[1];
        setLasers(false);
        writeMotorPct(1, 0);
        delay(400);
        mDir[1] = -mDir[1];
        softStartMotor(1, saved2);
        delay(80);
        setLasers(wasLasersOn);
        printDiscoStatus("FLIP");
      } else {
        mDir[1] = -mDir[1];
        Serial.println(F("[DIR] Flipped M2 direction"));
      }
    }
  }
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(LASER_RED_PIN, OUTPUT);
  pinMode(LASER_GREEN_PIN, OUTPUT);
  pinMode(LASER_BLUE_PIN, OUTPUT);
  setLasers(false);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  btnLastRaw = digitalRead(BUTTON_PIN);
  btnStable  = btnLastRaw;
  btnLastChangeMs = millis();

  for (uint8_t i = 0; i < 2; i++) {
    pinMode(IN1_PINS[i], OUTPUT);
    pinMode(IN2_PINS[i], OUTPUT);
  }
  stopBoth();

  enableUltrasonicPwm();

  // Seed RNG from floating analog pins for a fresh sequence every reset
  unsigned long seed = (unsigned long)analogRead(A1)
                     ^ ((unsigned long)analogRead(A2) << 10)
                     ^ ((unsigned long)analogRead(A3) << 20);
  randomSeed(seed);

  Serial.begin(9600);
  delay(150);
  Serial.println(F("Laser Spirograph - DISCO MODE (M1: 28%-38%, M2: 22%-30% + RGB Lasers)"));
  Serial.println(F("Lasers: Red=D7, Green=D8, Blue=D12 | Button: D4-GND toggles ON/OFF."));
  Serial.println(F("Optional serial keys: 's'/SPACE=stop, 'g'=resume, 'o'=flip M2, 'l'=lasers, 'c'=next color"));

  // Start immediately on boot / reset!
  startDisco();
}

void loop() {
  handleButton(millis());
  handleSerial();

  if (running) {
    unsigned long now = millis();
    updateMotor(0, now);
    updateMotor(1, now);
    updateColorCycle(now);
  }
}
