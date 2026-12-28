/*
 * Laser Spirograph - Interactive Dual-Motor Slow-Decay Test (DRV8833)
 *
 * Behavior:
 *   Drives one motor at a time using DRV8833 Slow Decay (brake) mode:
 *     IN1 = HIGH, IN2 = analogWrite(255 - pwm)   [for pwm > 0]
 *     IN1 = LOW,  IN2 = LOW                      [for pwm == 0, coast/off]
 *
 *   Default auto ramp:
 *     0% -> 10% -> 20% -> ... -> 80% -> 70% -> ... -> 0%
 *     in steps of 10% every 10 seconds, Motor 1 then Motor 2.
 *
 * Interactive Serial Commands (9600 baud, single keypress - no Enter needed):
 *   s / SPACE  - STOP all motors immediately
 *   a          - Auto ramp both motors (M1 then M2, 0% -> 80% -> 0%, 10%/10s)
 *   1          - Auto ramp Motor 1 only (or select M1 before using +/-)
 *   2          - Auto ramp Motor 2 only (or select M2 before using +/-)
 *   n          - Skip to next ramp step immediately
 *   + / -      - Manual mode: increase/decrease active motor by 5% (0-100%)
 *   k          - 50 ms startup kick at 80%, then hold current manual speed
 *   h / ?      - Print command help
 *
 * Wiring (Arduino Uno R3 <-> DRV8833):
 *   D5  (PWM) -> DRV8833 AIN1   (Motor 1)
 *   D6  (PWM) -> DRV8833 AIN2   (Motor 1)
 *   D9  (PWM) -> DRV8833 BIN1   (Motor 2)
 *   D10 (PWM) -> DRV8833 BIN2   (Motor 2)
 *   GND       -> DRV8833 GND    (shared with Sunshine 5V 4A GND)
 *
 *   DRV8833 VM / VCC    -> Sunshine 5V 4A (+5V) + 3x 47 uF (50V) decoupling caps
 *   DRV8833 EEP / SLEEP -> Sunshine 5V 4A (+5V)  [required to enable outputs!]
 *   DRV8833 AOUT1/AOUT2 -> Motor 1
 *   DRV8833 BOUT1/BOUT2 -> Motor 2
 *
 *   NOTE: Keep the Sunshine +5V rail strictly separate from the Arduino Uno 5V pin.
 */

// Pin allocation (matches Project Plan Section 4)
const uint8_t M1_IN1 = 5;   // D5 (PWM) -> DRV8833 AIN1
const uint8_t M1_IN2 = 6;   // D6 (PWM) -> DRV8833 AIN2
const uint8_t M2_IN1 = 9;   // D9 (PWM) -> DRV8833 BIN1
const uint8_t M2_IN2 = 10;  // D10 (PWM) -> DRV8833 BIN2

// Auto-ramp schedule: 0% -> 80% -> 0% in 10% steps, 10 s per step
const uint8_t RAMP_PCTS[] = {
  0, 10, 20, 30, 40, 50, 60, 70, 80,
  70, 60, 50, 40, 30, 20, 10, 0
};
const uint8_t NUM_RAMP_STEPS = sizeof(RAMP_PCTS) / sizeof(RAMP_PCTS[0]);
const unsigned long STEP_DURATION_MS = 10000UL; // 10 seconds per 10% step

enum RunMode {
  MODE_STOPPED,
  MODE_AUTO_BOTH,
  MODE_AUTO_M1,
  MODE_AUTO_M2,
  MODE_MANUAL
};

RunMode mode = MODE_AUTO_BOTH;
uint8_t activeMotor = 1;       // 1 or 2
uint8_t rampStepIndex = 0;
uint8_t manualPct = 0;
unsigned long stepStartMs = 0;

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

void stopAllMotors() {
  analogWrite(M1_IN1, 0);
  analogWrite(M1_IN2, 0);
  analogWrite(M2_IN1, 0);
  analogWrite(M2_IN2, 0);
}

void setMotorSlowDecay(uint8_t motorNum, uint8_t pct) {
  uint8_t in1Pin = (motorNum == 1) ? M1_IN1 : M2_IN1;
  uint8_t in2Pin = (motorNum == 1) ? M1_IN2 : M2_IN2;
  uint8_t pwm = pctToPwm(pct);

  // Ensure the other motor is completely off
  stopAllMotors();

  if (pwm > 0) {
    // DRV8833 Forward Slow Decay: IN1 = HIGH, IN2 = PWM(255 - duty)
    digitalWrite(in1Pin, HIGH);
    analogWrite(in2Pin, 255 - pwm);
  }
}

void printStatus(const char* tag, uint8_t motorNum, uint8_t pct) {
  uint8_t pwm = pctToPwm(pct);
  Serial.print(F("["));
  Serial.print(tag);
  Serial.print(F("] Motor "));
  Serial.print(motorNum);
  Serial.print(F(" | "));
  Serial.print(pct);
  Serial.print(F("% (PWM="));
  Serial.print(pwm);
  Serial.print(F("/255, Slow Decay) | Vcc="));
  Serial.print(readVccMv());
  Serial.println(F("mV"));
}

void printHelp() {
  Serial.println(F("\n--- Commands (single key, no Enter needed) ---"));
  Serial.println(F("  s / SPACE : STOP all motors immediately"));
  Serial.println(F("  a         : Auto ramp M1 then M2 (0->80->0%, 10%/10s)"));
  Serial.println(F("  1         : Auto ramp Motor 1 only"));
  Serial.println(F("  2         : Auto ramp Motor 2 only"));
  Serial.println(F("  n         : Next ramp step immediately"));
  Serial.println(F("  + / -     : Manual mode, +/- 5% on active motor"));
  Serial.println(F("  k         : 50 ms startup kick (80%), then hold speed"));
  Serial.println(F("  h / ?     : Show this help"));
  Serial.println(F("----------------------------------------------\n"));
}

void applyCurrentRampStep() {
  uint8_t pct = RAMP_PCTS[rampStepIndex];
  manualPct = pct;
  stepStartMs = millis();
  setMotorSlowDecay(activeMotor, pct);
  printStatus("AUTO", activeMotor, pct);
}

void advanceRampStep() {
  rampStepIndex++;
  if (rampStepIndex >= NUM_RAMP_STEPS) {
    rampStepIndex = 0;
    if (mode == MODE_AUTO_BOTH) {
      activeMotor = (activeMotor == 1) ? 2 : 1;
      Serial.print(F("\n>>> Switching to Motor "));
      Serial.println(activeMotor);
    } else {
      Serial.println(F("\n>>> Restarting ramp cycle"));
    }
  }
  applyCurrentRampStep();
}

void handleSerialCommand(char c) {
  if (c == '\r' || c == '\n') {
    return;
  }

  switch (c) {
    case 's':
    case 'S':
    case 'x':
    case 'X':
    case ' ':
      mode = MODE_STOPPED;
      manualPct = 0;
      stopAllMotors();
      Serial.print(F("[STOPPED] All motors OFF | Vcc="));
      Serial.print(readVccMv());
      Serial.println(F("mV"));
      break;

    case 'a':
    case 'A':
      mode = MODE_AUTO_BOTH;
      activeMotor = 1;
      rampStepIndex = 0;
      Serial.println(F("\n>>> Auto ramp: Motor 1 then Motor 2 (0% -> 80% -> 0%, 10%/10s)"));
      applyCurrentRampStep();
      break;

    case '1':
      mode = MODE_AUTO_M1;
      activeMotor = 1;
      rampStepIndex = 0;
      Serial.println(F("\n>>> Auto ramp: Motor 1 only (0% -> 80% -> 0%, 10%/10s)"));
      applyCurrentRampStep();
      break;

    case '2':
      mode = MODE_AUTO_M2;
      activeMotor = 2;
      rampStepIndex = 0;
      Serial.println(F("\n>>> Auto ramp: Motor 2 only (0% -> 80% -> 0%, 10%/10s)"));
      applyCurrentRampStep();
      break;

    case 'n':
    case 'N':
      if (mode == MODE_AUTO_BOTH || mode == MODE_AUTO_M1 || mode == MODE_AUTO_M2) {
        advanceRampStep();
      } else {
        Serial.println(F("[INFO] Press 'a', '1', or '2' to start an auto ramp."));
      }
      break;

    case '+':
    case '=':
      mode = MODE_MANUAL;
      manualPct = (manualPct <= 95) ? (manualPct + 5) : 100;
      setMotorSlowDecay(activeMotor, manualPct);
      printStatus("MANUAL", activeMotor, manualPct);
      break;

    case '-':
    case '_':
      mode = MODE_MANUAL;
      manualPct = (manualPct >= 5) ? (manualPct - 5) : 0;
      setMotorSlowDecay(activeMotor, manualPct);
      printStatus("MANUAL", activeMotor, manualPct);
      break;

    case 'k':
    case 'K':
      mode = MODE_MANUAL;
      Serial.print(F("[KICK] Motor "));
      Serial.print(activeMotor);
      Serial.print(F(" 80% for 50ms -> holding "));
      Serial.print(manualPct);
      Serial.println(F("%"));
      setMotorSlowDecay(activeMotor, 80);
      delay(50);
      setMotorSlowDecay(activeMotor, manualPct);
      printStatus("MANUAL", activeMotor, manualPct);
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

  Serial.begin(9600);
  delay(200);

  Serial.println(F("Laser Spirograph - Interactive Slow-Decay Motor Test (DRV8833)"));
  Serial.print(F("Vcc="));
  Serial.print(readVccMv());
  Serial.println(F("mV"));
  printHelp();

  // Start auto ramp immediately on Motor 1
  mode = MODE_AUTO_BOTH;
  activeMotor = 1;
  rampStepIndex = 0;
  applyCurrentRampStep();
}

void loop() {
  // Process interactive serial commands immediately
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    handleSerialCommand(c);
  }

  // Advance auto-ramp step every 10 seconds
  if (mode == MODE_AUTO_BOTH || mode == MODE_AUTO_M1 || mode == MODE_AUTO_M2) {
    if (millis() - stepStartMs >= STEP_DURATION_MS) {
      advanceRampStep();
    }
  }
}
