/*
 * Arduino Uno R3 - Progressive Hardware Self-Test & Diagnostics
 *
 * Disconnect ALL external wires (USB cable only) and place the Uno on a
 * non-conductive surface (wood, paper, plastic) before running this test.
 *
 * Serial Monitor: 9600 baud (arduino-cli monitor default)
 *
 * Tests run in order from simplest to most demanding, then repeat in rounds:
 *   1. Power (Vcc)     - Reads internal 1.1V bandgap to measure actual AVcc (mV).
 *   2. ALU / 32-bit    - Checks 2,560 32-bit multiply/divide ops against exact checksums.
 *   3. SRAM Integrity  - Writes/verifies 4 patterns across 1,024 bytes of SRAM.
 *   4. Flash Stability - Reads 4 KB of Flash 5 times and ensures identical checksums.
 *   5. Timer0 Stability- Checks millis()/micros() monotonicity over 3 seconds.
 *   6. PWM + Timers    - Sweeps D5, D6, D9, D10 PWM while checking millis() and math.
 *
 * How to interpret results:
 *   - Unexpected "=== UNO R3 DIAGNOSTICS BOOT ===" mid-run => spontaneous reset.
 *     - Boot count increments (2, 3, ...) => soft/brown-out/RESET-pin reset.
 *     - Boot count resets to 1            => full USB power loss.
 *   - Low or unstable Vcc (<4500 mV or >150 mV spread) => bad USB cable/port/hub.
 *   - Failures in ALU / SRAM / FLASH / TIMER with steady ~5000 mV Vcc =>
 *     faulty ATmega328P, resonator, or short on the Uno board.
 */

#include <avr/pgmspace.h>

const uint8_t PWM_PINS[4] = {5, 6, 9, 10};

// Survives soft/brown-out resets; loses value on full power-off
uint16_t bootMagic __attribute__((section(".noinit")));
uint16_t bootCount __attribute__((section(".noinit")));

// 1 KB static buffer (half of Uno R3's 2 KB SRAM; leaves plenty of stack)
static uint8_t sramBuf[1024];

unsigned long roundNum = 0;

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

bool testPower(long &avgMv) {
  long minMv = 99999;
  long maxMv = 0;
  long sumMv = 0;

  for (uint8_t i = 0; i < 10; i++) {
    long v = readVccMv();
    if (v < minMv) minMv = v;
    if (v > maxMv) maxMv = v;
    sumMv += v;
    delay(15);
  }
  avgMv = sumMv / 10;
  long spread = maxMv - minMv;
  bool ok = (minMv >= 4500 && maxMv <= 5500 && spread <= 150);

  Serial.print(F("  [1] Power (Vcc) : "));
  Serial.print(ok ? F("PASS") : F("FAIL"));
  Serial.print(F(" | min="));
  Serial.print(minMv);
  Serial.print(F("mV avg="));
  Serial.print(avgMv);
  Serial.print(F("mV max="));
  Serial.print(maxMv);
  Serial.print(F("mV (spread="));
  Serial.print(spread);
  Serial.println(F("mV)"));
  return ok;
}

bool testAlu() {
  unsigned int errors = 0;

  // Run 10 passes x 256 values = 2,560 32-bit math checks
  for (uint8_t pass = 0; pass < 10; pass++) {
    unsigned long sum = 0;
    unsigned long hash = 0;
    uint8_t prevPct = 0;

    for (uint16_t p = 0; p < 256; p++) {
      uint8_t pct = (uint8_t)(((unsigned long)p * 100UL + 127UL) / 255UL);
      if (pct > 100 || pct < prevPct) {
        if (errors < 3) {
          Serial.print(F("      ALU glitch: p="));
          Serial.print(p);
          Serial.print(F(" pct="));
          Serial.print(pct);
          Serial.print(F(" prev="));
          Serial.println(prevPct);
        }
        errors++;
      }
      prevPct = pct;
      sum += pct;
      hash = (hash * 31UL) + pct;
    }

    if (sum != 12800UL || hash != 0xCFC52752UL) {
      if (errors < 3) {
        Serial.print(F("      ALU checksum mismatch: sum="));
        Serial.print(sum);
        Serial.print(F(" hash=0x"));
        Serial.println(hash, HEX);
      }
      errors++;
    }
  }

  bool ok = (errors == 0);
  Serial.print(F("  [2] ALU 32-bit  : "));
  Serial.print(ok ? F("PASS") : F("FAIL"));
  Serial.print(F(" | errors="));
  Serial.println(errors);
  return ok;
}

bool testSram() {
  unsigned int errors = 0;
  const uint8_t patterns[3] = {0x00, 0xFF, 0xAA};

  // Fixed bit patterns
  for (uint8_t patIdx = 0; patIdx < 3; patIdx++) {
    uint8_t pat = patterns[patIdx];
    for (uint16_t i = 0; i < sizeof(sramBuf); i++) {
      sramBuf[i] = pat;
    }
    for (uint16_t i = 0; i < sizeof(sramBuf); i++) {
      if (sramBuf[i] != pat) {
        if (errors < 3) {
          Serial.print(F("      SRAM err @"));
          Serial.print(i);
          Serial.print(F(" exp=0x"));
          Serial.print(pat, HEX);
          Serial.print(F(" got=0x"));
          Serial.println(sramBuf[i], HEX);
        }
        errors++;
      }
    }
  }

  // Address-dependent pattern (catches address-line shorts)
  for (uint16_t i = 0; i < sizeof(sramBuf); i++) {
    sramBuf[i] = (uint8_t)((i * 37U + roundNum) & 0xFF);
  }
  for (uint16_t i = 0; i < sizeof(sramBuf); i++) {
    uint8_t exp = (uint8_t)((i * 37U + roundNum) & 0xFF);
    if (sramBuf[i] != exp) {
      if (errors < 3) {
        Serial.print(F("      SRAM ramp err @"));
        Serial.print(i);
        Serial.print(F(" exp=0x"));
        Serial.print(exp, HEX);
        Serial.print(F(" got=0x"));
        Serial.println(sramBuf[i], HEX);
      }
      errors++;
    }
  }

  bool ok = (errors == 0);
  Serial.print(F("  [3] SRAM (1 KB) : "));
  Serial.print(ok ? F("PASS") : F("FAIL"));
  Serial.print(F(" | errors="));
  Serial.println(errors);
  return ok;
}

uint16_t computeFlashCrc() {
  uint16_t crc = 0x1D0F;
  for (uint16_t addr = 0; addr < 4096; addr++) {
    uint8_t b = pgm_read_byte((const uint8_t*)addr);
    crc = (uint16_t)((crc << 1) | (crc >> 15)) ^ b;
  }
  return crc;
}

bool testFlash() {
  uint16_t ref = computeFlashCrc();
  unsigned int errors = 0;

  for (uint8_t pass = 1; pass < 5; pass++) {
    uint16_t c = computeFlashCrc();
    if (c != ref) {
      Serial.print(F("      Flash mismatch pass "));
      Serial.print(pass);
      Serial.print(F(": ref=0x"));
      Serial.print(ref, HEX);
      Serial.print(F(" got=0x"));
      Serial.println(c, HEX);
      errors++;
    }
  }

  bool ok = (errors == 0);
  Serial.print(F("  [4] Flash (4 KB): "));
  Serial.print(ok ? F("PASS") : F("FAIL"));
  Serial.print(F(" | crc=0x"));
  Serial.print(ref, HEX);
  Serial.print(F(" errors="));
  Serial.println(errors);
  return ok;
}

bool testTimer() {
  unsigned int errors = 0;
  unsigned long prevMs = millis();
  unsigned long prevUs = micros();
  unsigned long minMsDelta = 99999;
  unsigned long maxMsDelta = 0;

  // 300 steps x 10 ms = ~3 seconds
  for (uint16_t i = 0; i < 300; i++) {
    delay(10);
    unsigned long nowMs = millis();
    unsigned long nowUs = micros();
    unsigned long dMs = nowMs - prevMs;
    unsigned long dUs = nowUs - prevUs;

    if (dMs < minMsDelta) minMsDelta = dMs;
    if (dMs > maxMsDelta) maxMsDelta = dMs;

    if (dMs < 8 || dMs > 20 || dUs < 7000UL || dUs > 20000UL) {
      if (errors < 3) {
        Serial.print(F("      Timer glitch step "));
        Serial.print(i);
        Serial.print(F(": dMs="));
        Serial.print(dMs);
        Serial.print(F(" dUs="));
        Serial.println(dUs);
      }
      errors++;
    }
    prevMs = nowMs;
    prevUs = nowUs;
  }

  bool ok = (errors == 0);
  Serial.print(F("  [5] Timer0 (3s) : "));
  Serial.print(ok ? F("PASS") : F("FAIL"));
  Serial.print(F(" | dMs=["));
  Serial.print(minMsDelta);
  Serial.print(F(".."));
  Serial.print(maxMsDelta);
  Serial.print(F("] errors="));
  Serial.println(errors);
  return ok;
}

bool testPwmAndTimers() {
  unsigned int errors = 0;
  unsigned long prevMs = millis();

  for (uint16_t pwm = 0; pwm <= 255; pwm++) {
    for (uint8_t k = 0; k < 4; k++) {
      analogWrite(PWM_PINS[k], (uint8_t)pwm);
    }
    delay(5);

    unsigned long nowMs = millis();
    unsigned long dMs = nowMs - prevMs;
    prevMs = nowMs;

    uint8_t pct = (uint8_t)(((unsigned long)pwm * 100UL + 127UL) / 255UL);
    if (dMs < 3 || dMs > 25 || pct > 100) {
      if (errors < 3) {
        Serial.print(F("      PWM glitch pwm="));
        Serial.print(pwm);
        Serial.print(F(" pct="));
        Serial.print(pct);
        Serial.print(F(" dMs="));
        Serial.println(dMs);
      }
      errors++;
    }
  }

  for (uint8_t k = 0; k < 4; k++) {
    analogWrite(PWM_PINS[k], 0);
  }

  bool ok = (errors == 0);
  Serial.print(F("  [6] PWM D5/6/9/10: "));
  Serial.print(ok ? F("PASS") : F("FAIL"));
  Serial.print(F(" | errors="));
  Serial.println(errors);
  return ok;
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  for (uint8_t k = 0; k < 4; k++) {
    pinMode(PWM_PINS[k], OUTPUT);
    analogWrite(PWM_PINS[k], 0);
  }

  if (bootMagic != 0xA55A) {
    bootMagic = 0xA55A;
    bootCount = 1;
  } else {
    bootCount++;
  }

  Serial.begin(9600);
  delay(200);

  Serial.println();
  Serial.println(F("========================================"));
  Serial.print(F("=== UNO R3 DIAGNOSTICS BOOT #"));
  Serial.print(bootCount);
  Serial.println(F(" ==="));
  Serial.println(F("========================================"));
}

void loop() {
  roundNum++;
  digitalWrite(LED_BUILTIN, HIGH);

  Serial.print(F("\n--- Round #"));
  Serial.print(roundNum);
  Serial.print(F(" (uptime="));
  Serial.print(millis() / 1000UL);
  Serial.println(F("s) ---"));

  long avgMv = 0;
  bool p1 = testPower(avgMv);
  bool p2 = testAlu();
  bool p3 = testSram();
  bool p4 = testFlash();
  bool p5 = testTimer();
  bool p6 = testPwmAndTimers();

  bool allPass = p1 && p2 && p3 && p4 && p5 && p6;
  Serial.print(F("=> ROUND #"));
  Serial.print(roundNum);
  Serial.print(allPass ? F(" ALL PASS") : F(" FAILED"));
  Serial.print(F(" (Vcc="));
  Serial.print(avgMv);
  Serial.println(F("mV)"));

  digitalWrite(LED_BUILTIN, LOW);
  delay(1000);
}
