/*
 * Laser Spirograph — Upload & Serial Verification Sketch
 *
 * Purpose:
 *   Verifies that arduino-cli can compile, upload, and communicate with
 *   your Arduino Uno R3 without touching any motor or laser pins (D5–D11).
 *
 * Expected behavior:
 *   - Built-in LED (pin 13 / "L") flashes a distinctive double-blink heartbeat
 *     every ~1.4 s (easy to distinguish from the factory 1-second blink).
 *   - Prints a heartbeat counter over Serial at 115200 baud.
 */

unsigned long cycleCount = 0;

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
  while (!Serial) {
    // Wait for serial port (no-op on Uno R3, safe across boards)
  }
  Serial.println(F("Laser Spirograph — Uno R3 upload test OK!"));
}

void loop() {
  cycleCount++;

  // Double-blink heartbeat on onboard LED (pin 13)
  digitalWrite(LED_BUILTIN, HIGH);
  delay(120);
  digitalWrite(LED_BUILTIN, LOW);
  delay(120);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(120);
  digitalWrite(LED_BUILTIN, LOW);

  Serial.print(F("Heartbeat #"));
  Serial.println(cycleCount);

  delay(1000);
}
