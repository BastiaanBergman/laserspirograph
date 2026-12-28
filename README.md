# 3-Color Music-Reactive Laser Spirograph

Arduino Uno R3 build plan and firmware for a 3-color (RGB) dual-mirror music-reactive laser spirograph with beat detection (`MAX9814`) and Hall-effect phase control (`A3144`).

See the full build guide, BOM, wiring map, and software roadmap in [3-Color Arduino Laser Spirograph Project Plan.md](./3-Color%20Arduino%20Laser%20Spirograph%20Project%20Plan.md).

## Repository Contents

- `3-Color Arduino Laser Spirograph Project Plan.md` — Full project plan (Markdown translation of the original PDF).
- `test_blink/test_blink.ino` — Safe upload & serial verification sketch (uses only the onboard LED on pin 13 and USB serial; leaves motor/laser pins untouched).
- `uno_diagnostics/uno_diagnostics.ino` — Progressive Uno R3 hardware self-test (power `Vcc`, 32-bit ALU math, 1 KB SRAM patterns, 4 KB Flash checksum, Timer0 `millis()`/`micros()`, and PWM pins).
- `motor_ramp_test/motor_ramp_test.ino` — Interactive DRV8833 slow-decay dual-motor test (0% → 80% → 0% in 10%/10 s steps, one motor at a time, with instant serial stop/manual controls).

---

## Uploading Code to the Arduino Uno R3 (`arduino-cli`)

### 1. Install `arduino-cli` and AVR Board Support

**macOS (Homebrew):**
```bash
brew install arduino-cli
```

**Windows (winget):**
```powershell
winget install ArduinoSA.CLI
```

**Linux (official install script):**
```bash
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh
```

Once `arduino-cli` is installed, add the Arduino AVR core (required for the Uno R3):
```bash
arduino-cli core update-index
arduino-cli core install arduino:avr
```

### 2. Connect the Arduino Uno R3

1. Connect the Uno R3 to the computer with a **USB-B data cable**.
2. **Power safety:** Keep the external Sunshine 5V 4A motor/laser rail **strictly separate** from the Uno's `+5V` pin (only share `GND`) so external power cannot back-feed into the computer's USB port.
3. Find the board's serial port:
   ```bash
   arduino-cli board list
   ```
   Look for the port next to `Arduino Uno` (or an unknown serial device on CH340 clone boards):
   - **macOS:** `/dev/cu.usbmodemXXXX` (official) or `/dev/cu.usbserial-XXXX` (CH340 clone)
   - **Linux:** `/dev/ttyACM0` or `/dev/ttyUSB0`
   - **Windows:** `COM3`, `COM4`, etc.

### 3. Test the Upload Path (`test_blink`)

Run these commands from the repository root, replacing `<PORT>` with the port from step 2:

```bash
# Compile the test sketch
arduino-cli compile --fqbn arduino:avr:uno test_blink

# Upload to the Uno R3
arduino-cli upload -p <PORT> --fqbn arduino:avr:uno test_blink
```

Verify both the LED and serial communication:

1. **Onboard LED (`L` / pin 13):** Should flash a quick **double-blink heartbeat** every ~1.4 seconds (visibly different from the factory 1-second blink).
2. **Serial Monitor (optional):**
   ```bash
   arduino-cli monitor -p <PORT> -c baudrate=115200
   ```
   You should see:
   ```text
   Laser Spirograph — Uno R3 upload test OK!
   Heartbeat #1
   Heartbeat #2
   ```
   Press `Ctrl+C` to exit the monitor.

---

## Troubleshooting

- **No port shows up:** Make sure you are using a USB *data* cable (not charge-only). For third-party Uno R3 clones using a **CH340** chip, install the WCH CH34x driver if the OS does not recognize it automatically.
- **Linux permission denied on `/dev/ttyACM0` or `/dev/ttyUSB0`:** Add your user to the `dialout` group (`sudo usermod -aG dialout $USER`) and log out/in.
- **Sketch naming rule:** `arduino-cli` requires each `.ino` file to live inside a directory with the exact same name (for example, `test_blink/test_blink.ino`).
