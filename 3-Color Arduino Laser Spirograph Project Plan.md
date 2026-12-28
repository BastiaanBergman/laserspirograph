**ARDUINO BUILD PLAN**

# 3-Color Music-Reactive Laser Spirograph

*RGB dual-mirror laser projector with beat detection and Hall-sensor phase control*

---

## 1. Project Overview & Optical Principle

This project builds a music-reactive, 3-color laser light show powered by an Arduino Uno R3. Instead of projecting a single moving dot, three colored laser beams (Red 650 nm, Green 520 nm, and Blue 450 nm) bounce off two high-speed spinning mirrors mounted at a slight 2°–5° tilt. Through persistence of vision, the combined circular deflections draw glowing, morphing geometric rings, petals, and spirals across the ceiling.

A MAX9814 microphone module detects the beat of the music to vary motor speeds and directions in real time, while two A3144 Hall-effect sensors track the exact rotation of each motor shaft. This feedback allows the Arduino to pulse the lasers in sync with the mirrors for frozen dashed lines, color-segmented arcs, and locked harmonic patterns.

## 2. Expected Ceiling Projections

Aiming all three laser diodes at the center of Mirror 1 from slightly different entry angles produces layered, parallel multi-color patterns without needing expensive dichroic beam combiners. Depending on motor speed ratios and Hall-synced laser pulsing, the projector can switch between smooth continuous loops and sharp, dotted geometric bursts.

| ![Continuous RGB Mode](contineous%20laser%20spirograph.jpeg) | ![Hall-Synced Pulsed Mode](timed%20laser%20spirograph.jpeg) |
| --- | --- |
| **Continuous RGB Mode:** All three lasers remain on while Motor 1 and Motor 2 spin at different speeds or opposite directions, creating layered red, green, and blue loops. | **Hall-Synced Pulsed Mode:** Using the A3144 sensors to blink the lasers at exact fractions of each revolution turns solid rings into rotating dotted orbits and crisp geometric stars. |

## 3. Bill of Materials (BOM)

| Component | Needed | In Package | Role & Key Specifications |
| --- | --- | --- | --- |
| **Arduino Uno R3** | 1 | 0 (already owned) | Main controller. Runs logic, Hall interrupts (D2/D3), PWM motor control, and laser switching. Powered separately via USB or barrel jack. |
| **DRV8833 Dual Motor Driver** | 1 | 3 | Low-loss MOSFET H-bridge driver (1.5 A continuous / 2 A peak per channel). Controlled via PWM directly on direction inputs. |
| **Type 130 DC Motor (6V)** | 2 | 3 | High-RPM brushed hobby motors with pre-soldered Dupont leads and 2 mm shafts (8.4 mm long). |
| **Mini 5 mW RGB Laser Modules** | 3 | 1× 3-pack (650/520/450 nm) + 3× Red (650 nm) | 3-pack brass diode modules: 650 nm Red, 520 nm direct-diode Green, 450 nm Blue (3V–5V), plus 3 standalone 5V 650 nm red lasers as spares. |
| **2N2222A NPN Transistors** | 3 | 4 (+ 4× BS170 MOSFETs) | Low-side switches for the 3 lasers (Diotec 2N2222A; onsemi BS170 MOSFETs kept as spares). Pair each with a 470 Ω base resistor. |
| **Allegro A3144 Hall Sensors** | 2 | 3 | Unipolar open-collector magnetic switches for 1-pulse-per-revolution speed and phase tracking. |
| **5×2 mm Diametral Disc Magnets** | 2 | 3 | Diametrically magnetized neodymium discs (one per motor). Naturally balanced when mounted concentrically on the shaft hub. |
| **MAX9814 Microphone Module** | 1 | 1 | Sound sensor with Automatic Gain Control (AGC) for reliable beat detection across quiet and loud music. |
| **Sunshine 5V 4A Power Adapter** | 1 | 1 | Dedicated fixed-5V power rail for the DRV8833, motors, and lasers. Decoupled with 3× 47 µF (50V) capacitors in parallel (141 µF total) near the DRV8833. |
| **47 µF Electrolytic Capacitors (50V)** | 3 | 3 (own) | Wired in parallel across the 5V/GND motor rail right next to the DRV8833 (141 µF total, lower ESR) to absorb PWM switching spikes. |
| **DuPont Jumper Wires** | Set | 210 (100× 10 cm M–M, 100× 20 cm M–M, 10× 10 cm M–F) | Breadboard and off-board connections (M–F wires are ideal for the Hall sensors and MAX9814). |
| **Mirrors, Hubs & Mounting** | Set | Parts bin / own | 2× round craft mirrors (20–25 mm), 2× 2 mm press-fit plastic gears/hubs, 3× 470 Ω resistors, breadboard, hot glue, and project box. |

## 4. System Architecture & Wiring Map

To prevent motor noise from resetting the Arduino and to allow live USB coding without back-feeding power into a computer, the circuit uses a **split power architecture**: the Arduino Uno powers itself, the MAX9814 (3.3V), and the A3144 sensors (5V), while the Sunshine 5V 4A adapter powers the DRV8833 and all three lasers. Both supplies must share a **common ground (GND)**, while their `+5V` rails stay strictly separate.

![Figure 1: Full Optical & Wiring Diagram](wiring%20diagram.jpeg)

*Figure 1: Full Optical & Wiring Diagram. Optical layout with 3 parallel RGB lasers, diametral magnets, and radial A3144 sensors (top), alongside the split-power wiring diagram for the Arduino Uno R3, DRV8833 with 3× 47 µF (50V) parallel decoupling capacitors, and 2N2222A laser switches (bottom).*

### Arduino Uno R3 Pin Allocation

| Arduino Pin | Connected Component | Connection Notes |
| --- | --- | --- |
| `D2 (INT0)` | A3144 Hall Sensor 1 (OUT) | Use `INPUT_PULLUP`; attach hardware interrupt on `FALLING` edge. |
| `D3 (INT1)` | A3144 Hall Sensor 2 (OUT) | Use `INPUT_PULLUP`; attach hardware interrupt on `FALLING` edge. |
| `D5`, `D6` (PWM) | DRV8833 `AIN1`, `AIN2` | Motor 1 forward/reverse speed control via `analogWrite()`. |
| `D9`, `D10` (PWM) | DRV8833 `BIN1`, `BIN2` | Motor 2 forward/reverse speed control via `analogWrite()`. |
| `D7` | Red Laser (650 nm) | Through 470 Ω resistor to 2N2222A Base (Emitter → GND, Collector → Laser −). |
| `D8` | Green Laser (520 nm) | Through 470 Ω resistor to 2N2222A Base (Emitter → GND, Collector → Laser −). |
| `D11` | Blue Laser (450 nm) | Through 470 Ω resistor to 2N2222A Base (Emitter → GND, Collector → Laser −). |
| `A0` | MAX9814 `OUT` | Analog audio envelope input for beat detection. |
| `3.3V` / `5V` | MAX9814 / A3144 VCC | MAX9814 runs on `3.3V` for low noise; both A3144 sensors run on Uno `5V`. |
| `GND` | Common Ground Rail | Must bridge Uno `GND` to Sunshine 5V 4A `GND`, DRV8833, and all emitters. |

### Key Wiring Details

- **DRV8833 `EEP` / `SLEEP` pin:** Tie directly to the Sunshine 5V rail (or an unused Uno digital pin set `HIGH`); otherwise the motor outputs remain disabled.
- **2N2222A Pinout (flat face toward you, legs down):** Left = Emitter (GND), Middle = Base (via 470 Ω to Uno pin), Right = Collector (Laser black wire). Connect each laser's red wire to the Sunshine 5V rail.
- **A3144 Pinout (beveled/printed face toward you, legs down):** Left = VCC (Uno 5V), Middle = GND, Right = OUT (D2 or D3).
- **Decoupling Capacitors (3× 47 µF, 50V):** Wire all three in parallel across the Sunshine 5V and GND rail right next to the DRV8833 (141 µF total). Mind the polarity: connect the longer leg to `+5V` and the shorter leg (marked with the `−` stripe) to `GND`.
- **Power Cable Prep:** Solder solid-core jumper wires or male header pins to the stripped ends of the cut Sunshine 5V 4A cable (or use a screw terminal) rather than forcing thick stranded wire into breadboard holes. Verify polarity with a multimeter first.

### Checking Laser Polarity Safely

Never test unknown laser leads directly across the 5V 4A power supply—most mini brass laser modules have no reverse-polarity protection and can burn out immediately if wired backwards. Always aim the laser onto a matte surface (such as paper or a desk) away from your eyes and confirm polarity with these steps:

1. **Inspect the wires and back PCB:** Red is almost always `+` and black or blue is `−`. If the wires are unmarked or you want to be certain, check the tiny circuit board at the back of the brass barrel for printed `+` and `−` pads. Do not assume the brass housing is ground—on many 650 nm red modules, the metal case is tied to `+`.
2. **Quick multimeter check (optional, best for Red):** In *Diode Test* mode, touch the red probe to suspected `+` and the black probe to `−`. A standard multimeter (~2–3V at ~1 mA) is safe and usually makes a 650 nm red diode glow dimly. Green (520 nm) and Blue (450 nm) diodes need ~3.2–4.5V and typically will not light up on a multimeter.
3. **Current-limited 5V tap test (all 3 colors):** Place a **470 Ω or 1 kΩ resistor** in series with one laser wire on the breadboard, then briefly tap the pair across the Arduino Uno's `5V` and `GND` pins for less than a second. The resistor limits current to a few milliamps so the diode glows dimly without damage if reversed. If nothing lights up, disconnect, swap the two wires, and tap again. Once a dim dot appears, the wire on the `5V` side is confirmed as `+`.

### A3144 Hall Sensor Wiring & Alignment

Hold each A3144 sensor with the **beveled/printed face toward you** and the legs pointing down. From left to right, the pins are **VCC – GND – OUT**:

| A3144 Pin | Position (L → R) | Connects To (Arduino Uno) |
| --- | --- | --- |
| **Pin 1: VCC** | Left | Uno `5V` (logic rail, not the 5V 4A motor rail) |
| **Pin 2: GND** | Middle | Uno `GND` |
| **Pin 3: OUT** | Right | `D2 (INT0)` for Motor 1 / `D3 (INT1)` for Motor 2 |

- **Pull-up required (open-collector output):** The A3144 `OUT` pin only pulls to `GND` when the magnet's South pole passes—it never drives 5V on its own. Enable the internal pull-up in code with `pinMode(pin, INPUT_PULLUP)` and trigger interrupts on the `FALLING` edge. For long wire runs or noisy signals, add a physical **10 kΩ pull-up resistor** between `OUT` and `5V` at the breadboard.
- **Physical orientation:** Point the **beveled/printed face** radially inward toward the curved outer edge of the 5×2 mm diametral disc magnet, leaving a **2–4 mm air gap**. If it does not trigger during a hand-spin test, flip the sensor around—the A3144 is sensitive primarily on its marked face.

![Figure 2: A3144 Hall Sensor Setup](hall%20sensor%20motor%20control.jpeg)

*Figure 2: A3144 Hall Sensor Setup. Pinout and pull-up wiring to Arduino Uno D2/D3 (left), and radial alignment beside the 5×2 mm diametral disc magnet on the Type 130 motor shaft (right).*

## 5. Mechanical Assembly Plan

Build the optical bench from sturdy corrugated cardboard so you can easily adjust, test, and lock down the light path before making anything permanent.

1. **Build a rigid 30 × 30 cm cardboard base:** Cut a 34 × 34 cm square of sturdy cardboard and score 2 cm in from all four edges. Fold the edges upward into a 1–2 cm perimeter fence and hot-glue the corners closed. This box-tray edge adds tremendous rigidity so the base will not flex and throw off your mirror alignment.
2. **Build reinforced motor pedestals (do not glue to base yet):** Construct two 1–2 cm high cardboard pedestals for Motor 1 and Motor 2, using folded triangular ribs or double-walled tabs underneath for stiffness. Hot-glue the motors onto their pedestals, but leave the pedestals loose on the base until the optical alignment step is complete.
3. **Mount the bead/hub, magnet, and tilted mirror co-axially:** Press and glue a small plastic bead or 2 mm press-fit hub onto each motor shaft to create a wider, flat mounting surface. Glue one 5×2 mm diametral disc magnet flat and centered onto the face of the hub, then glue the 20–25 mm craft mirror co-axially on top of the magnet with a tiny 2°–5° tilt (use a sliver of toothpick or a small dab of cooled hot glue on one edge as a shim).
4. **Skip the Hall sensors until Stage 3:** Leave the A3144 Hall sensors off the base for now. Mounting them later—once the motors and mirrors are permanently glued—prevents you from having to reposition them during optical alignment.
5. **Build a 45° ceiling-bounce mirror pedestal:** Make a sturdy 45° angled cardboard wedge and glue a stationary mirror onto the slope. This final mirror catches the horizontal beam coming off Motor 2 and redirects it straight up onto the ceiling.
6. **Build a laser table-pedestal (do not glue lasers yet):** Make a 1–2 cm high, 5 cm wide cardboard table-pedestal to hold up to 6 lasers (your RGB 3-pack plus optional extra red modules) at the same height as Mirror 1. Leave the lasers unglued until alignment.
7. **Position and glue the breadboard:** Place the breadboard on the 30 × 30 cm base in a convenient spot close to the motors and laser table—keeping it well clear of the laser beam paths—and hot-glue it down so jumper wires do not tug on the optical mounts.

## 6. Optical Alignment

Align the optical path step by step with only one laser powered on at a time, using a small piece of white paper as a target card to trace the beam.

1. **Level the beam height:** Place one laser on the 5 cm laser table and aim it horizontally across the base. Check with a ruler that the beam height matches the center of Mirror 1, Mirror 2, and the 45° ceiling mirror. Shim any pedestal with thin cardboard strips if needed.
2. **Position and lock Motor 1:** Place Motor 1's pedestal in front of the laser so the beam hits the dead center of Mirror 1 at roughly a 45° horizontal angle. *Check:* Spin Mirror 1 gently by hand—the reflected dot should trace a tight circle without ever slipping off the edge of Mirror 1. Hot-glue Motor 1's pedestal to the base.
3. **Position and lock Motor 2:** Place Motor 2's pedestal close to Motor 1 (a few centimeters away) so the entire circular sweep from Mirror 1 lands comfortably inside the face of Mirror 2. *Check:* Hand-spin Mirror 1 through a full 360° turn and verify that the moving dot stays at least 3–4 mm inside the rim of Mirror 2. Hot-glue Motor 2's pedestal to the base.
4. **Position and lock the 45° ceiling mirror:** Place the 45° mirror pedestal directly in the path of the beam leaving Mirror 2 so it bounces straight up to the ceiling. *Check:* Hand-spin both mirrors to confirm the combined wobble stays on the 45° mirror and projects a clean, unclipped shape overhead. Hot-glue the 45° pedestal to the base.
5. **Align and lock all RGB lasers:** Power on Red, Green, and Blue one at a time on the 5 cm laser table. Aim each barrel slightly inward so all three beams converge on the center of Mirror 1 (keep the brass housings electrically isolated from one another with a strip of tape or heat-shrink). Once all three beams hit the ceiling cleanly, hot-glue the lasers to the table.
6. **Full-speed vibration check:** Spin both motors up to medium and high PWM speeds. Verify that the cardboard pedestals do not rattle or shift, and that the ceiling projection remains crisp and centered.

## 7. Software Roadmap & Visual Modes

Build the Arduino sketch in four incremental stages so each subsystem is verified before adding complexity:

- **Stage 1 — Soft-Start Motors & Manual Patterns:** Ramp PWM values smoothly over 50–100 ms when starting or reversing the 130 motors to prevent startup current spikes from tripping the DRV8833's overcurrent protection. Include a brief 20 ms kick at higher PWM if starting from a standstill into a slow spin.
- **Stage 2 — Music Reactivity (MAX9814):** Sample `A0` continuously over a short window (e.g., 20–40 ms) to measure peak-to-peak audio amplitude against a rolling average baseline. Once you have a live loudness and beat signal, you can tune how the lights dance to the music in several ways:
  - **Beat-Triggered Direction Flips:** Whenever a sharp bass hit crosses your beat threshold, flip one motor's direction (forward ↔ reverse). This instantly turns an outward-blooming flower pattern into an inward-spinning star.
  - **Volume-to-Speed Energy Mapping:** Map the smoothed audio volume directly to motor PWM speed—quiet verses produce slow, hypnotic drifting rings, while loud choruses ramp both motors up into tight, high-energy webs.
  - **Color-by-Intensity Layering:** Keep Red on as a steady base layer, trigger Green on medium-energy hits, and flash Blue only on the loudest peaks so the ceiling literally lights up with extra colors during drops.
  - **7-Color Beat Cycling:** Treat the 3 lasers as binary RGB bits (Red, Green, Blue, Yellow, Cyan, Magenta, White) and step to the next color combination on every detected beat.
  - **Sensitivity & Cooldown Tuning:** Add a short beat-cooldown timer (e.g., 180–250 ms) so one drum hit doesn't double-trigger, and adjust the threshold multiplier in code to match your room's speaker volume.
- **Stage 3 — Measuring Motor Speed (A3144 Hall Sensors):** Now mount the two A3144 sensors beside the disc magnets and wire up the D2 and D3 interrupts to time how many microseconds each full rotation takes (*T*). Print the live RPM of both motors to the Arduino Serial Monitor while keeping the lasers steady—this stage is all about verifying that the magnets and sensors read cleanly at high speed and seeing how PWM values translate to actual RPM.
- **Stage 4 — Hall-Synced Laser Tricks (Unlocking the Magic):** Now that the Arduino knows the exact position and speed of the spinning mirrors down to the microsecond, it can blink the lasers in perfect rhythm with every single rotation. This unlocks three awesome effects on the ceiling:
  - **Frozen or Slow-Spinning Dotted Lines:** Instead of leaving a laser on the whole time, the Arduino blinks it on and off a set number of times per spin (like 12 times per rotation). Because it fires at the exact same spots every turn, the solid ring magically breaks into floating, rock-steady dashes—and by shifting the timing just a tiny bit each turn, you can make the whole dotted ring slowly rotate in mid-air.
  - **Color-Sliced Shapes:** Think of one full spin of the mirror like a 360° pizza. You can tell the Arduino to fire Red from 0°–120°, Green from 120°–240°, and Blue from 240°–360°. Instead of three overlapping rings, a single glowing shape gets cleanly sliced into distinct red, green, and blue sections.
  - **Locked-In Geometry:** Normally, if two motors drift slightly in speed, a star or flower pattern wobbles and smears. Using the live RPM numbers from Stage 3, the Arduino can automatically nudge Motor 2 faster or slower to lock it to an exact ratio of Motor 1 (like 2:3 or 3:5), freezing razor-sharp geometric petals in place until the next music beat snaps them into a brand-new shape.

## 8. Safety & Electrical Checklist

> [!CAUTION]
> - **Laser Eye Safety (Class 3R):** Uncertified 5 mW modules (especially 450 nm blue, where the human blink reflex is weak) are not eye-safe. Always keep the optical assembly enclosed with an upward-only aperture aimed at the ceiling, and never look directly into a beam or reflection.
> - **Isolate Brass Laser Housings:** The metal barrels of mini laser modules are often tied to `+` or `−`. Never let the housings touch each other or any metal bracket.
> - **Check Polarity & Heat:** Reverse polarity destroys laser diodes immediately. After wiring, test the green and blue modules for 2 minutes; if they run noticeably hot at 5V, add a standard diode (e.g., 1N4001) in series to drop ~0.7V.
> - **Decouple the 5V Rail:** Place the 3× 47 µF (50V) electrolytic capacitors in parallel (141 µF total) across the Sunshine 5V/GND rail right next to the DRV8833 to absorb brushed-motor and PWM switching noise (longer leg to `+5V`, shorter striped leg to `GND`).
