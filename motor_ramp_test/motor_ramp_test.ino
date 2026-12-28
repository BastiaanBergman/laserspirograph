/*
 * Laser Spirograph - Dual-Motor Bidirectional 31.4 kHz PWM Test (DRV8833)
 *
 * Purpose:
 *   Drives BOTH Motor 1 and Motor 2 independently in Forward and Reverse at
 *   31.4 kHz ultrasonic PWM using Timer2 (D3/D11) and Timer1 (D9/D10),
 *   leaving Timer0 (D5/D6, millis()/micros()/delay()) untouched.
 *
 * Wiring (Arduino Uno R3 <-> DRV8833):
 *   D3  (PWM, Timer2 31.4kHz) -> DRV8833 AIN1   (Motor 1)
 *   D11 (PWM, Timer2 31.4kHz) -> DRV8833 AIN2   (Motor 1)
 *   D9  (PWM, Timer1 31.4kHz) -> DRV8833 BIN1   (Motor 2)
 *   D10 (PWM, Timer1 31.4kHz) -> DRV8833 BIN2   (Motor 2)
 *   GND                       -> DRV8833 GND + Sunshine 5V 4A GND
 *
 *   DRV8833 VM / VCC    -> Sunshine 5V 4A (+5V) + 3x 47 uF (50V) caps
 *   DRV8833 EEP / SLEEP -> Sunshine 5V 4A (+5V)
 *   DRV8833 AOUT1/AOUT2 -> Motor 1
 *   DRV8833 BOUT1/BOUT2 -> Motor 2
 *
 *   NOTE: Keep Sunshine +5V strictly separate from Arduino Uno 5V.
 *
 * Interactive Serial Commands (9600 baud):
 *   Per-motor speed (type + Enter):
 *     m1 20          - Set Motor 1 to 20% forward (leaves M2 unchanged)
 *     m2 25          - Set Motor 2 to 25% forward (leaves M1 unchanged)
 *     m1 -20         - Set Motor 1 to 20% reverse (use '-' for reverse)
 *     m1 20 m2 25    - Set both motors in one line (also accepts 'pct' or '%')
 *
 *   Instant single-key commands (no Enter needed):
 *     s / SPACE      - STOP all motors immediately ('s' works even mid-command)
 *     g              - Run BOTH motors continuously at 20% (soft-started)
 *     a              - Auto test: M1 FWD -> M1 REV -> M2 FWD -> M2 REV (0->30->0%)
 *     1 / 2 / b / o  - Select M1 / M2 / BOTH same / BOTH opposite for +/-/r
 *     + / -          - Nudge selected motor(s) by +/- 2% (0-50% cap)
 *     r              - Reverse selected motor(s) (safe 400ms coast pause)
 *     n              - Next step in auto test
 *     d              - Toggle Slow Decay <-> Fast Decay
 *     h / ?          - Show help
 */

// Hardware PWM pins on Timer2 (M1) and Timer1 (M2) - both run at 31.4 kHz
const uint8_t M1_IN1 = 3;   // D3  (OC2B - Timer2) -> DRV8833 AIN1
const uint8_t M1_IN2 = 11;  // D11 (OC2A - Timer2) -> DRV8833 AIN2
const uint8_t M2_IN1 = 9;   // D9  (OC1A - Timer1) -> DRV8833 BIN1
const uint8_t M2_IN2 = 10;  // D10 (OC1B - Timer1) -> DRV8833 BIN2

const uint8_t AUTO_MAX_PCT   = 30;
const uint8_t MANUAL_MAX_PCT = 50;
const uint8_t STEP_PCT       = 2;
const unsigned long STEP_DURATION_MS = 1500UL; // 1.5 s per 2% step
const unsigned long PHASE_PAUSE_MS   = 1500UL; // 1.5 s stop between phases
const unsigned long REVERSE_COAST_MS = 400UL;  // Safe coast before reversing

// Run modes
const uint8_t MODE_STOPPED = 0;
const uint8_t MODE_AUTO    = 1;
const uint8_t MODE_MANUAL  = 2;

// Manual target selection for +/- and r
const uint8_t TARGET_M1   = 1;
const uint8_t TARGET_M2   = 2;
const uint8_t TARGET_BOTH = 3;

// Auto-test phases
const uint8_t PHASE_M1_FWD = 0;
const uint8_t PHASE_M1_REV = 1;
const uint8_t PHASE_M2_FWD = 2;
const uint8_t PHASE_M2_REV = 3;
const uint8_t NUM_PHASES   = 4;

uint8_t mode = MODE_STOPPED;
uint8_t manualTarget = TARGET_BOTH;
bool    useSlowDecay = true;

// Independent state for each motor
int8_t  m1Dir = 1;
uint8_t m1Pct = 0;
int8_t  m2Dir = 1;
uint8_t m2Pct = 0;

// Auto-test state
uint8_t autoPhase = PHASE_M1_FWD;
uint8_t autoPct = 0;
bool    autoRampingUp = true;
bool    autoInPause = false;
unsigned long stepStartMs = 0;

// Line buffer for typed commands like "m1 20" or "m1 20 m2 -25"
bool    inLineCmd = false;
char    cmdBuf[40];
uint8_t cmdLen = 0;

long readVccMv() {
#if defined(__AVR_ATmega328P__) || defined(__AVR_ATmega168__)
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
  delay(2);
  ADCSRA |= _BV(ADSC);
  while (bit_is_set(ADCSRA, ADSC)) {}
  uint16_t result = ADC;
  if (result == 0) return 0;
  return 1125300L / result;
#else
  return -1;
#endif
}

uint8_t pctToPwm(uint8_t pct) {
  if (pct >= 100) return 255;
  return (uint8_t)(((unsigned long)pct * 255UL + 50UL) / 100UL);
}

void enableUltrasonicPwm() {
#if defined(__AVR_ATmega328P__) || defined(__AVR_ATmega168__)
  // Timer1 (D9, D10) prescaler 1 -> 31.37 kHz Phase-Correct PWM
  TCCR1B = (TCCR1B & 0xF8) | 0x01;
  // Timer2 (D3, D11) prescaler 1 -> 31.37 kHz Phase-Correct PWM
  TCCR2B = (TCCR2B & 0xF8) | 0x01;
#endif
}

void driveChannel(uint8_t in1Pin, uint8_t in2Pin, int8_t dir, uint8_t pct) {
  uint8_t pwm = pctToPwm(pct);
  if (pwm == 0 || dir == 0) {
    analogWrite(in1Pin, 0);
    analogWrite(in2Pin, 0);
    return;
  }

  if (dir > 0) {
    if (useSlowDecay) {
      digitalWrite(in1Pin, HIGH);
      analogWrite(in2Pin, 255 - pwm);
    } else {
      analogWrite(in1Pin, pwm);
      digitalWrite(in2Pin, LOW);
    }
  } else {
    if (useSlowDecay) {
      digitalWrite(in2Pin, HIGH);
      analogWrite(in1Pin, 255 - pwm);
    } else {
      analogWrite(in2Pin, pwm);
      digitalWrite(in1Pin, LOW);
    }
  }
}

void applyHardwareOutputs() {
  driveChannel(M1_IN1, M1_IN2, m1Dir, m1Pct);
  driveChannel(M2_IN1, M2_IN2, m2Dir, m2Pct);
}

void stopAllMotors() {
  m1Pct = 0;
  m2Pct = 0;
  applyHardwareOutputs();
}

const char* dirStr(int8_t d) {
  if (d > 0) return "FWD";
  if (d < 0) return "REV";
  return "OFF";
}

void printMotorState(const char* tag) {
  Serial.print(F("["));
  Serial.print(tag);
  Serial.print(F("] M1:"));
  Serial.print(dirStr(m1Pct ? m1Dir : 0));
  Serial.print(F(" "));
  Serial.print(m1Pct);
  Serial.print(F("% | M2:"));
  Serial.print(dirStr(m2Pct ? m2Dir : 0));
  Serial.print(F(" "));
  Serial.print(m2Pct);
  Serial.print(F("% | 31.4kHz "));
  Serial.print(useSlowDecay ? F("SlowDecay") : F("FastDecay"));
  Serial.print(F(" | Vcc="));
  Serial.print(readVccMv());
  Serial.println(F("mV"));
}

// Smoothly sets one motor without disturbing the other motor
void setSingleMotorTarget(uint8_t motorNum, int8_t newDir, uint8_t newPct) {
  uint8_t in1Pin = (motorNum == 1) ? M1_IN1 : M2_IN1;
  uint8_t in2Pin = (motorNum == 1) ? M1_IN2 : M2_IN2;
  int8_t  oldDir = (motorNum == 1) ? m1Dir : m2Dir;
  uint8_t oldPct = (motorNum == 1) ? m1Pct : m2Pct;

  mode = MODE_MANUAL;
  manualTarget = (motorNum == 1) ? TARGET_M1 : TARGET_M2;

  if (newPct == 0) {
    if (motorNum == 1) { m1Dir = newDir; m1Pct = 0; }
    else               { m2Dir = newDir; m2Pct = 0; }
    driveChannel(in1Pin, in2Pin, 0, 0);
    return;
  }

  // If reversing while spinning, coast to stop first
  if (oldPct > 0 && newDir != oldDir) {
    driveChannel(in1Pin, in2Pin, 0, 0);
    delay(REVERSE_COAST_MS);
    oldPct = 0;
  }

  // Soft-start if starting from 0%
  if (oldPct == 0 && newPct > 4) {
    for (uint8_t p = 4; p < newPct; p += 4) {
      driveChannel(in1Pin, in2Pin, newDir, p);
      delay(30);
    }
  }

  if (motorNum == 1) {
    m1Dir = newDir;
    m1Pct = newPct;
  } else {
    m2Dir = newDir;
    m2Pct = newPct;
  }
  driveChannel(in1Pin, in2Pin, newDir, newPct);
}

void executeLineCommand(const char* buf) {
  const char* p = buf;
  bool parsedAny = false;

  while (*p != '\0') {
    if ((*p == 'm' || *p == 'M') && (p[1] == '1' || p[1] == '2')) {
      uint8_t motorNum = (p[1] == '1') ? 1 : 2;
      p += 2;

      while (*p == ' ' || *p == ':' || *p == '=') p++;

      int8_t sign = 1;
      if (*p == '-') {
        sign = -1;
        p++;
      } else if (*p == '+') {
        p++;
      }

      if (*p >= '0' && *p <= '9') {
        int val = 0;
        while (*p >= '0' && *p <= '9') {
          val = val * 10 + (*p - '0');
          if (val > 100) val = 100;
          p++;
        }
        if (val > MANUAL_MAX_PCT) {
          Serial.print(F("[CAP] Clamped M"));
          Serial.print(motorNum);
          Serial.print(F(" from "));
          Serial.print(val);
          Serial.print(F("% to safety max "));
          Serial.print(MANUAL_MAX_PCT);
          Serial.println(F("%"));
          val = MANUAL_MAX_PCT;
        }
        setSingleMotorTarget(motorNum, sign, (uint8_t)val);
        parsedAny = true;
        continue;
      }
    }
    p++;
  }

  if (parsedAny) {
    printMotorState("MANUAL");
  } else {
    Serial.println(F("[?] Use: m1 20  |  m2 25  |  m1 20 m2 -25  (then press Enter)"));
  }
}

void applyAutoStep() {
  m1Pct = 0;
  m2Pct = 0;
  if (autoPhase == PHASE_M1_FWD) {
    m1Dir = 1;  m1Pct = autoPct;
  } else if (autoPhase == PHASE_M1_REV) {
    m1Dir = -1; m1Pct = autoPct;
  } else if (autoPhase == PHASE_M2_FWD) {
    m2Dir = 1;  m2Pct = autoPct;
  } else if (autoPhase == PHASE_M2_REV) {
    m2Dir = -1; m2Pct = autoPct;
  }
  applyHardwareOutputs();
  printMotorState("AUTO");
}

void announceAutoPhase() {
  Serial.println();
  if (autoPhase == PHASE_M1_FWD) Serial.println(F(">>> Phase 1/4: Motor 1 FORWARD (0% -> 30% -> 0%)"));
  if (autoPhase == PHASE_M1_REV) Serial.println(F(">>> Phase 2/4: Motor 1 REVERSE (0% -> 30% -> 0%)"));
  if (autoPhase == PHASE_M2_FWD) Serial.println(F(">>> Phase 3/4: Motor 2 FORWARD (0% -> 30% -> 0%)"));
  if (autoPhase == PHASE_M2_REV) Serial.println(F(">>> Phase 4/4: Motor 2 REVERSE (0% -> 30% -> 0%)"));
}

void advanceAuto() {
  if (autoInPause) {
    autoInPause = false;
    autoPhase++;
    if (autoPhase >= NUM_PHASES) {
      mode = MODE_STOPPED;
      autoPct = 0;
      stopAllMotors();
      Serial.println(F("\n[DONE] All 4 phases complete (M1 FWD/REV, M2 FWD/REV)."));
      Serial.println(F("Try 'g' (both 20%) or 'm1 20 m2 25' + Enter."));
      return;
    }
    autoRampingUp = true;
    autoPct = 0;
    stepStartMs = millis();
    announceAutoPhase();
    applyAutoStep();
    return;
  }

  if (autoRampingUp) {
    if (autoPct + STEP_PCT <= AUTO_MAX_PCT) {
      autoPct += STEP_PCT;
    } else {
      autoRampingUp = false;
      autoPct -= STEP_PCT;
    }
  } else {
    if (autoPct >= STEP_PCT) {
      autoPct -= STEP_PCT;
    } else {
      autoPct = 0;
      stopAllMotors();
      autoInPause = true;
      stepStartMs = millis();
      Serial.println(F("[PAUSE] Coasting stopped (1.5s) before next phase..."));
      return;
    }
  }

  stepStartMs = millis();
  applyAutoStep();
}

void nudgeMotorPct(uint8_t &pct, int8_t delta) {
  int v = (int)pct + delta;
  if (v < 0) v = 0;
  if (v > MANUAL_MAX_PCT) v = MANUAL_MAX_PCT;
  pct = (uint8_t)v;
}

void printHelp() {
  Serial.println(F("\n--- Dual-Motor 31.4 kHz Control (M1=D3/D11, M2=D9/D10) ---"));
  Serial.println(F("  Per-motor speed (type + Enter):"));
  Serial.println(F("    m1 20          : Set M1 to 20% FWD (M2 unchanged)"));
  Serial.println(F("    m2 25          : Set M2 to 25% FWD (M1 unchanged)"));
  Serial.println(F("    m1 20 m2 -25   : Set both (negative = REV, 0-50% cap)"));
  Serial.println(F("  Instant single-key commands (no Enter needed):"));
  Serial.println(F("    s / SPACE      : STOP all motors immediately"));
  Serial.println(F("    g              : Run BOTH motors at 20% continuously"));
  Serial.println(F("    a              : 4-phase auto test (M1/M2 FWD & REV)"));
  Serial.println(F("    n              : Next auto step"));
  Serial.println(F("    1 / 2 / b      : Select M1 / M2 / BOTH for +/- and r"));
  Serial.println(F("    o              : Flip M2 opposite M1 (same speeds)"));
  Serial.println(F("    + / -          : Adjust selected motor(s) by +/- 2%"));
  Serial.println(F("    r              : Reverse selected motor(s)"));
  Serial.println(F("    d              : Toggle Slow Decay <-> Fast Decay"));
  Serial.println(F("    h / ?          : Show this help"));
  Serial.println(F("----------------------------------------------------------\n"));
}

void emergencyStop() {
  inLineCmd = false;
  cmdLen = 0;
  mode = MODE_STOPPED;
  autoPct = 0;
  stopAllMotors();
  printMotorState("STOP");
}

void handleSerialChar(char c) {
  // Handle typed line command mode ("m1 20", "m2 25", etc.)
  if (inLineCmd) {
    if (c == 's' || c == 'S' || c == 27) {
      Serial.println();
      emergencyStop();
      return;
    }
    if (c == '\r' || c == '\n') {
      Serial.println();
      cmdBuf[cmdLen] = '\0';
      inLineCmd = false;
      cmdLen = 0;
      executeLineCommand(cmdBuf);
      return;
    }
    if (c == '\b' || c == 127) {
      if (cmdLen > 0) {
        cmdLen--;
        Serial.print(F("\b \b"));
        if (cmdLen == 0) {
          inLineCmd = false;
          Serial.println();
        }
      }
      return;
    }
    if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = c;
      Serial.print(c);
    }
    return;
  }

  // Ignore stray newlines outside line mode
  if (c == '\r' || c == '\n') {
    return;
  }

  // Enter line command mode on 'm' / 'M'
  if (c == 'm' || c == 'M') {
    inLineCmd = true;
    cmdLen = 0;
    cmdBuf[cmdLen++] = c;
    Serial.print(F("> "));
    Serial.print(c);
    return;
  }

  // Instant single-key commands
  switch (c) {
    case 's':
    case 'S':
    case 'x':
    case 'X':
    case ' ':
      emergencyStop();
      break;

    case 'g':
    case 'G':
      Serial.println(F("\n>>> Soft-starting BOTH motors to 20% continuously..."));
      setSingleMotorTarget(1, 1, 20);
      setSingleMotorTarget(2, 1, 20);
      manualTarget = TARGET_BOTH;
      printMotorState("MANUAL");
      break;

    case 'a':
    case 'A':
      stopAllMotors();
      mode = MODE_AUTO;
      autoPhase = PHASE_M1_FWD;
      autoRampingUp = true;
      autoInPause = false;
      autoPct = 0;
      stepStartMs = millis();
      announceAutoPhase();
      applyAutoStep();
      break;

    case 'n':
    case 'N':
      if (mode == MODE_AUTO) {
        advanceAuto();
      } else {
        Serial.println(F("[INFO] Press 'a' to start the 4-phase auto test."));
      }
      break;

    case '1':
      mode = MODE_MANUAL;
      manualTarget = TARGET_M1;
      Serial.println(F("[SEL] Active target: M1 (use +/-/r; M2 unchanged)"));
      printMotorState("MANUAL");
      break;

    case '2':
      mode = MODE_MANUAL;
      manualTarget = TARGET_M2;
      Serial.println(F("[SEL] Active target: M2 (use +/-/r; M1 unchanged)"));
      printMotorState("MANUAL");
      break;

    case 'b':
    case 'B':
      mode = MODE_MANUAL;
      manualTarget = TARGET_BOTH;
      Serial.println(F("[SEL] Active target: BOTH (use +/-/r)"));
      printMotorState("MANUAL");
      break;

    case 'o':
    case 'O':
      mode = MODE_MANUAL;
      manualTarget = TARGET_BOTH;
      setSingleMotorTarget(2, -m1Dir, m2Pct);
      manualTarget = TARGET_BOTH;
      printMotorState("MANUAL");
      break;

    case 'r':
    case 'R':
      mode = MODE_MANUAL;
      if (manualTarget == TARGET_M1) {
        setSingleMotorTarget(1, -m1Dir, m1Pct);
      } else if (manualTarget == TARGET_M2) {
        setSingleMotorTarget(2, -m2Dir, m2Pct);
      } else {
        uint8_t p1 = m1Pct, p2 = m2Pct;
        int8_t d1 = -m1Dir, d2 = -m2Dir;
        if (p1 > 0 || p2 > 0) {
          stopAllMotors();
          delay(REVERSE_COAST_MS);
        }
        setSingleMotorTarget(1, d1, p1);
        setSingleMotorTarget(2, d2, p2);
        manualTarget = TARGET_BOTH;
      }
      printMotorState("MANUAL");
      break;

    case '+':
    case '=':
      mode = MODE_MANUAL;
      if (manualTarget == TARGET_M1) nudgeMotorPct(m1Pct, STEP_PCT);
      else if (manualTarget == TARGET_M2) nudgeMotorPct(m2Pct, STEP_PCT);
      else {
        nudgeMotorPct(m1Pct, STEP_PCT);
        nudgeMotorPct(m2Pct, STEP_PCT);
      }
      applyHardwareOutputs();
      printMotorState("MANUAL");
      break;

    case '-':
    case '_':
      mode = MODE_MANUAL;
      if (manualTarget == TARGET_M1) nudgeMotorPct(m1Pct, -STEP_PCT);
      else if (manualTarget == TARGET_M2) nudgeMotorPct(m2Pct, -STEP_PCT);
      else {
        nudgeMotorPct(m1Pct, -STEP_PCT);
        nudgeMotorPct(m2Pct, -STEP_PCT);
      }
      applyHardwareOutputs();
      printMotorState("MANUAL");
      break;

    case 'd':
    case 'D':
      useSlowDecay = !useSlowDecay;
      if (mode != MODE_STOPPED && !autoInPause) {
        applyHardwareOutputs();
      }
      printMotorState("DECAY");
      break;

    case 'h':
    case 'H':
    case '?':
      printHelp();
      break;

    default:
      Serial.print(F("[?] Unknown key '"));
      Serial.print(c);
      Serial.println(F("' (press 'h' for help, 's' to stop)"));
      break;
  }
}

void setup() {
  pinMode(M1_IN1, OUTPUT);
  pinMode(M1_IN2, OUTPUT);
  pinMode(M2_IN1, OUTPUT);
  pinMode(M2_IN2, OUTPUT);
  stopAllMotors();

  // Set both Timer1 (D9/D10) and Timer2 (D3/D11) to 31.4 kHz
  enableUltrasonicPwm();

  Serial.begin(9600);
  delay(200);

  Serial.println(F("Laser Spirograph - Dual-Motor Bidirectional 31.4 kHz Control"));
  Serial.println(F("Wiring: M1=D3/D11 (AIN1/AIN2), M2=D9/D10 (BIN1/BIN2)"));
  printHelp();
  printMotorState("READY");
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    handleSerialChar(c);
  }

  if (mode == MODE_AUTO) {
    unsigned long waitMs = autoInPause ? PHASE_PAUSE_MS : STEP_DURATION_MS;
    if (millis() - stepStartMs >= waitMs) {
      advanceAuto();
    }
  }
}
