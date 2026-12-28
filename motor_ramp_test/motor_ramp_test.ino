/*
 * Laser Spirograph - Dual-Motor PWM Ramp Test (DRV8833)
 *
 * Behavior:
 *   Tests one motor at a time:
 *     1. Motor 1 ramps from 0% to 30% PWM over 1 minute (60 s),
 *        then decelerates from 30% back to 0% over 1 minute (60 s).
 *     2. Short 2 s pause with both motors off.
 *     3. Motor 2 ramps from 0% to 30% PWM over 1 minute (60 s),
 *        then decelerates from 30% back to 0% over 1 minute (60 s).
 *     4. Short 2 s pause, then repeats.
 *
 * Serial Monitor: 9600 baud (arduino-cli monitor default)
 *
 * Wiring (Arduino Uno R3 <-> DRV8833):
 *   D5  (PWM) -> DRV8833 AIN1   (Motor 1 forward/reverse)
 *   D6  (PWM) -> DRV8833 AIN2   (Motor 1 forward/reverse)
 *   D9  (PWM) -> DRV8833 BIN1   (Motor 2 forward/reverse)
 *   D10 (PWM) -> DRV8833 BIN2   (Motor 2 forward/reverse)
 *   GND       -> DRV8833 GND    (shared with Sunshine 5V 4A GND)
 *
 *   DRV8833 VM / VCC    -> Sunshine 5V 4A (+5V) with 3x 47 uF (50V) decoupling caps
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

// Ramp parameters
const uint8_t MAX_DUTY_PERCENT = 30;
const uint8_t MAX_PWM = (uint8_t)(((unsigned long)255 * MAX_DUTY_PERCENT + 50UL) / 100UL); // 77 (~30%)
const unsigned long RAMP_DURATION_MS = 60000UL;       // 60 seconds up, 60 seconds down
const unsigned long PAUSE_BETWEEN_MOTORS_MS = 2000UL; // 2 seconds off between motors

long readVccMv() {
#if defined(__AVR_ATmega328P__) || defined(__AVR_ATmega168__)
  // Measure internal 1.1V bandgap reference against AVcc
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

void stopAllMotors() {
  analogWrite(M1_IN1, 0);
  analogWrite(M1_IN2, 0);
  analogWrite(M2_IN1, 0);
  analogWrite(M2_IN2, 0);
}

void setMotorForward(uint8_t in1Pin, uint8_t in2Pin, uint8_t pwm) {
  analogWrite(in1Pin, pwm);
  analogWrite(in2Pin, 0);
}

void rampMotor(const char* label, uint8_t in1Pin, uint8_t in2Pin, bool rampUp) {
  unsigned long startMs = millis();
  int lastPwm = -1;

  Serial.print(label);
  Serial.println(rampUp ? F(" - Ramping UP (0% -> 30% over 60 s)")
                        : F(" - Ramping DOWN (30% -> 0% over 60 s)"));

  while (true) {
    unsigned long elapsed = millis() - startMs;
    if (elapsed > RAMP_DURATION_MS) {
      elapsed = RAMP_DURATION_MS;
    }

    uint8_t step = (uint8_t)((elapsed * (unsigned long)MAX_PWM) / RAMP_DURATION_MS);
    uint8_t pwm = rampUp ? step : (MAX_PWM - step);

    if ((int)pwm != lastPwm) {
      lastPwm = pwm;
      setMotorForward(in1Pin, in2Pin, pwm);

      uint8_t pct = (uint8_t)(((unsigned long)pwm * 100UL + 127UL) / 255UL);
      Serial.print(label);
      Serial.print(F(" | t="));
      Serial.print(elapsed / 1000UL);
      Serial.print(F("s | PWM="));
      Serial.print(pwm);
      Serial.print(F("/255 ("));
      Serial.print(pct);
      Serial.print(F("%) | Vcc="));
      Serial.print(readVccMv());
      Serial.println(F("mV"));
    }

    if (elapsed >= RAMP_DURATION_MS) {
      break;
    }
    delay(20);
  }
}

void setup() {
  pinMode(M1_IN1, OUTPUT);
  pinMode(M1_IN2, OUTPUT);
  pinMode(M2_IN1, OUTPUT);
  pinMode(M2_IN2, OUTPUT);
  stopAllMotors();

  Serial.begin(9600);
  Serial.println(F("Laser Spirograph - Motor PWM Ramp Test (0% <-> 30% in 60 s)"));
  Serial.print(F("Max PWM: "));
  Serial.print(MAX_PWM);
  Serial.print(F("/255 (~30%) | Vcc: "));
  Serial.print(readVccMv());
  Serial.println(F("mV"));
  delay(1000);
}

void loop() {
  // Motor 1: 0% -> 30% (60 s), then 30% -> 0% (60 s)
  rampMotor("Motor 1", M1_IN1, M1_IN2, true);
  rampMotor("Motor 1", M1_IN1, M1_IN2, false);
  stopAllMotors();
  delay(PAUSE_BETWEEN_MOTORS_MS);

  // Motor 2: 0% -> 30% (60 s), then 30% -> 0% (60 s)
  rampMotor("Motor 2", M2_IN1, M2_IN2, true);
  rampMotor("Motor 2", M2_IN1, M2_IN2, false);
  stopAllMotors();
  delay(PAUSE_BETWEEN_MOTORS_MS);
}
