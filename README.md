# 3-Color Music-Reactive Laser Spirograph

Arduino Uno R3 build plan, hardware tests, and standalone disco firmware for a 3-color (RGB) dual-mirror laser spirograph.

For the full optical design, BOM, mechanical build guide, alignment steps, and Stage 1–4 roadmap (including future `MAX9814` music reactivity and `A3144` Hall-sensor phase control), see [3-Color Arduino Laser Spirograph Project Plan.md](./3-Color%20Arduino%20Laser%20Spirograph%20Project%20Plan.md).

| ![Continuous RGB Mode](./contineous%20laser%20spirograph.jpeg) | ![Hall-Synced Pulsed Mode](./timed%20laser%20spirograph.jpeg) |
| --- | --- |
| **Continuous RGB Mode (Concept):** Layered red, green, and blue loops from two independently spinning tilted mirrors. | **Hall-Synced Pulsed Mode (Stage 4 Concept):** A3144 Hall-synced laser pulsing turns rings into dotted orbits and geometric stars. |

---

## Project Photos

### Hardware Build

| ![Top-down optical bench](./project%20photos/PXL_20261228_175706365.jpg) | ![Full bench enclosure](./project%20photos/PXL_20261228_175715826.jpg) |
| --- | --- |
| **Inside the optical bench:** Arduino Uno R3 (standalone 9V), breadboard with DRV8833, 3× 2N2222A laser switches, red `D4` start/stop button, 3 insulated RGB lasers, two tilted spinning mirrors, and 45° ceiling-bounce mirror. | **Complete standalone setup** in its cardboard enclosure with the external 5V 4A power supply. |

### Live Ceiling Projections (`disco/disco.ino` — 7-Color Cycle)

| ![Red loops](./project%20photos/PXL_20261228_174312937.jpg) | ![Red flower](./project%20photos/PXL_20261228_174314985.jpg) | ![Green burst](./project%20photos/PXL_20261228_174319970.jpg) |
| --- | --- | --- |
| **R** — Red loops | **R** — Red flower petals | **G** — Green burst |
| ![Green arcs](./project%20photos/PXL_20261228_174334918.jpg) | ![Blue radial](./project%20photos/PXL_20261228_174352811.jpg) | ![Red and Green petals](./project%20photos/PXL_20261228_174356601.jpg) |
| **G** — Green arcs | **B** — Blue radial burst | **RG** — Red + Green petals |
| ![Red and Green ribbon](./project%20photos/PXL_20261228_174400497.jpg) | ![Red and Green morph](./project%20photos/PXL_20261228_174404485.jpg) | ![Red and Blue sweep](./project%20photos/PXL_20261228_174429320.jpg) |
| **RG** — Red + Green ribbon | **RG** — Red + Green morphing | **RB** — Red + Blue sweep |
| ![Red and Blue star](./project%20photos/PXL_20261228_174432771.jpg) | ![Green and Blue](./project%20photos/PXL_20261228_174440826.jpg) | ![Full RGB](./project%20photos/PXL_20261228_174459022.jpg) |
| **RB** — Red + Blue star | **GB** — Green + Blue | **RGB** — Full 3-color disco |

---

## As-Built Hardware Wiring (Arduino Uno R3)

> **Why `D3`/`D11` for Motor 1 instead of `D5`/`D6`?**
> Our Type 130 hobby motors have very low DC winding resistance (`~0.4 Ω`), which trips the DRV8833 / 5V-supply overcurrent protection at Arduino's default `490/976 Hz` PWM. Driving both motors at **31.4 kHz ultrasonic PWM** (using **Timer2** on `D3`/`D11` and **Timer1** on `D9`/`D10`) lets the motor inductance smooth current spikes without touching **Timer0** (`millis()`/`micros()`/`delay()`). Blue Laser moved to `D12` to free `D11`.

| Arduino Uno Pin | Connected Component | Notes |
| --- | --- | --- |
| `D3`, `D11` (PWM, Timer2) | DRV8833 `AIN1`, `AIN2` (**Motor 1**) | 31.4 kHz Slow Decay PWM |
| `D9`, `D10` (PWM, Timer1) | DRV8833 `BIN1`, `BIN2` (**Motor 2**) | 31.4 kHz Slow Decay PWM |
| `D4` (`INPUT_PULLUP`) | Start/Stop Push Button → `GND` | Debounced toggle for motors + lasers |
| `D7` | **Red Laser (650 nm)** | Via `270 Ω` (or `470 Ω`) to 2N2222A Base |
| `D8` | **Green Laser (520 nm)** | Via `270 Ω` (or `470 Ω`) to 2N2222A Base |
| `D12` | **Blue Laser (450 nm)** | Via `270 Ω` (or `470 Ω`) to 2N2222A Base |
| `GND` | Common Ground Rail | Bridges Uno `GND`, Sunshine 5V 4A `GND`, DRV8833 `GND`, all 2N2222A Emitters, and button |

### Power & Switching Details
- **Split power rail:** Power the Uno via USB (when programming) or a standalone USB charger / 9V barrel jack (when unplugged from a computer). Power the DRV8833 (`VM`/`VCC` + `EEP`/`SLEEP`) and all three laser `+` leads from the **Sunshine 5V 4A** rail with **3× 47 µF (50V) capacitors in parallel** (`141 µF`) right across `VM`/`GND`. Keep the two `+5V` rails strictly separate—only share `GND`.
- **2N2222A low-side laser switches** (flat face toward you, legs down):
  - **Left (Emitter):** Common `GND`
  - **Middle (Base):** `270 Ω` (or `470 Ω`) resistor → Uno pin (`D7` / `D8` / `D12`)
  - **Right (Collector):** Laser `−` (black/blue wire)
  - **Laser `+` (red wire):** Sunshine `+5V` rail
- **Laser safety:** Isolate brass laser barrels with tape/heat-shrink so they cannot short together, always aim beams upward onto the ceiling, and never look directly into a beam or reflection.

### Diagrams & Optical Reference

![Optical Principle & Electronics Overview](./arduino%20layout.jpeg)
*Optical principle: a laser beam deflects off two tilted spinning mirrors to draw morphing spirograph geometry.*

![Full Optical & Wiring Diagram](./wiring%20diagram.jpeg)
*Full split-power wiring & 3-color optical layout. Note: in our as-built wiring above, Motor 1 moved from `D5`/`D6` → `D3`/`D11` (31.4 kHz Timer2), Blue Laser moved from `D11` → `D12`, and a start/stop push button was added on `D4`–`GND`.*

![A3144 Hall Sensor Setup](./hall%20sensor%20motor%20control.jpeg)
*Stage 3/4 reference: A3144 Hall-effect sensor pinout, pull-up wiring, and radial alignment beside the 5×2 mm diametral disc magnet.*

---

## Sketches in This Repository

### 1. `disco/disco.ino` — Standalone Disco Show (`9600` baud)
Main standalone program that starts immediately on power-up or Uno reset (no computer required).
- **Motor motion:** Staggered soft-start (M1 then M2) into opposite directions (`M1` FWD, `M2` REV) at **31.4 kHz Slow Decay**. Each motor independently holds for **2.5–6.0 s**, picks a new random speed (`M1: 28%–38%`, `M2: 22%–30%`), and glides gradually **`1%` at a time** (every `500 ms`).
- **RGB laser cycle:** Automatically cycles through **`R` → `G` → `B` → `RG` → `RB` → `GB` → `RGB`** (**20 seconds each**).
- **Safety interlock:** Lasers switch **ON** only after both mirrors are spinning, and cut **OFF immediately** *before* the motors stop.
- **Push button (`D4`–`GND`):** Press once to stop motors & lasers; press again to soft-start back into disco mode.
- **Optional Serial Monitor (`9600` baud) keys:** `s`/`SPACE` = stop, `g` = resume, `o` = flip M2 direction, `l` = toggle lasers, `c` = skip to next color.

```bash
arduino-cli compile --fqbn arduino:avr:uno disco
arduino-cli upload -p <PORT> --fqbn arduino:avr:uno disco
```

### 2. `motor_ramp_test/motor_ramp_test.ino` — Interactive Dual-Motor Calibration (`9600` baud)
Interactive bench tool for finding breakaway/stall speeds and testing both motors at **31.4 kHz** in both directions. Starts **STOPPED** at `0%` (capped at `50%` for safety).
- **Per-motor speed commands (type + Enter):**
  - `m1 20` / `m2 25` — Set Motor 1 or Motor 2 independently (leaves the other motor running)
  - `m1 20 m2 -25` — Set both in one line (use `-` for reverse; also accepts `pct` or `%`)
  - `m1 0` — Stop Motor 1 only
- **Instant single-key commands (no Enter needed):**
  - `s` / `SPACE` — Emergency stop all motors (`s` works even mid-command)
  - `g` — Soft-start both motors continuously at `20%`
  - `a` — 4-phase auto test (`M1 FWD → M1 REV → M2 FWD → M2 REV`, `0% → 30% → 0%` in `2%` steps)
  - `n` — Next auto step
  - `1` / `2` / `b` — Select M1 / M2 / BOTH for `+`/`-`/`r`
  - `o` — Flip M2 opposite M1
  - `+` / `-` — Nudge selected motor(s) by `±2%`
  - `r` — Reverse selected motor(s) (with 400 ms coast-to-stop pause)
  - `d` — Toggle Slow Decay ↔ Fast Decay
  - `h` / `?` — Print help

```bash
arduino-cli compile --fqbn arduino:avr:uno motor_ramp_test
arduino-cli upload -p <PORT> --fqbn arduino:avr:uno motor_ramp_test
arduino-cli monitor -p <PORT> -c baudrate=9600
```

### 3. `uno_diagnostics/uno_diagnostics.ino` — Uno R3 Hardware Self-Test (`9600` baud)
Disconnect all external wires (USB cable only) and run progressive self-tests in ~6-second rounds:
1. Internal `Vcc` rail voltage (via ATmega328P 1.1V bandgap)
2. 32-bit ALU multiply/divide checksums (2,560 ops/round)
3. 1 KB SRAM bit-pattern & address-ramp integrity
4. 4 KB Flash read CRC stability
5. Timer0 (`millis()`/`micros()`) monotonicity over 3 s
6. PWM sweep on `D5`/`D6`/`D9`/`D10` + boot counter (`.noinit`) to catch spontaneous resets

```bash
arduino-cli compile --fqbn arduino:avr:uno uno_diagnostics
arduino-cli upload -p <PORT> --fqbn arduino:avr:uno uno_diagnostics
arduino-cli monitor -p <PORT> -c baudrate=9600
```

### 4. `test_blink/test_blink.ino` — Upload & Serial Sanity Check (`115200` baud)
Minimal verification sketch that leaves all motor/laser pins untouched, flashes a distinctive double-blink heartbeat on the onboard `L` LED (pin 13), and prints `Heartbeat #1, #2, ...` at `115200` baud.

```bash
arduino-cli compile --fqbn arduino:avr:uno test_blink
arduino-cli upload -p <PORT> --fqbn arduino:avr:uno test_blink
arduino-cli monitor -p <PORT> -c baudrate=115200
```

---

## Setting Up `arduino-cli`

### 1. Install `arduino-cli` and AVR Board Support

**macOS (Homebrew):**
```bash
brew install arduino-cli
```
> **Apple Silicon (`arm64`) Macs:** Arduino's `arduino:avr` toolchain (`avr-g++` / `avrdude`) ships Intel `x86_64` binaries. If `arduino-cli compile` fails with `bad CPU type in executable`, install Rosetta 2 once:
> ```bash
> softwareupdate --install-rosetta --agree-to-license
> ```

**Windows (winget):**
```powershell
winget install ArduinoSA.CLI
```

**Linux (official install script):**
```bash
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh
```

Install the Arduino AVR core (required for Uno R3):
```bash
arduino-cli core update-index
arduino-cli core install arduino:avr
```

### 2. Find the Uno's Serial Port
1. Disconnect any 9V barrel-jack supply from the Uno before plugging USB into your computer.
2. Connect the Uno R3 with a **USB-B data cable** and run:
   ```bash
   arduino-cli board list
   ```
   Typical port names:
   - **macOS:** `/dev/cu.usbmodemXXXX` (official) or `/dev/cu.usbserial-XXXX` (CH340 clone)
   - **Linux:** `/dev/ttyACM0` or `/dev/ttyUSB0`
   - **Windows:** `COM3`, `COM4`, etc.

---

## Troubleshooting

- **Uno doesn't appear in `arduino-cli board list`:**
  - Unplug any **9V barrel-jack power supply** from the Uno before connecting USB to your Mac.
  - On Apple Silicon Macs, unlock the screen, replug USB, and click **Allow** on the *"Allow accessory to connect?"* prompt (or check **System Settings → Privacy & Security → Allow accessories to connect**).
  - Verify the USB cable is a **data** cable (not charge-only). For CH340 clone boards, install the WCH CH34x driver if no port appears.
- **Garbled text in Serial Monitor:** Match the monitor's `-c baudrate=...` to the sketch (`9600` for `disco`, `motor_ramp_test`, and `uno_diagnostics`; `115200` for `test_blink`).
- **Motors only whine instead of spinning:** Confirm you are running the **31.4 kHz** sketches (`disco` or `motor_ramp_test`) with Motor 1 wired to **`D3`/`D11`** and Motor 2 to **`D9`/`D10`**, and that DRV8833 `EEP`/`SLEEP` is tied to `+5V`.
- **Linux permission denied on `/dev/ttyACM0` or `/dev/ttyUSB0`:** Run `sudo usermod -aG dialout $USER` and log out/in.
- **Sketch naming rule:** `arduino-cli` requires every `.ino` file to live inside a folder with the exact same name (e.g., `disco/disco.ino`).
