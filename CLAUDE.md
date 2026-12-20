# CLAUDE.md

Behavioral guidelines to reduce common LLM coding mistakes. Merge with project-specific instructions as needed.

**Tradeoff:** These guidelines bias toward caution over speed. For trivial tasks, use judgment.

## 1. Think Before Coding

**Don't assume. Don't hide confusion. Surface tradeoffs.**

Before implementing:
- State your assumptions explicitly. If uncertain, ask.
- If multiple interpretations exist, present them - don't pick silently.
- If a simpler approach exists, say so. Push back when warranted.
- If something is unclear, stop. Name what's confusing. Ask.

## 2. Simplicity First

**Minimum code that solves the problem. Nothing speculative.**

- No features beyond what was asked.
- No abstractions for single-use code.
- No "flexibility" or "configurability" that wasn't requested.
- No error handling for impossible scenarios.
- If you write 200 lines and it could be 50, rewrite it.

Ask yourself: "Would a senior engineer say this is overcomplicated?" If yes, simplify.

## 3. Surgical Changes

**Touch only what you must. Clean up only your own mess.**

When editing existing code:
- Don't "improve" adjacent code, comments, or formatting.
- Don't refactor things that aren't broken.
- Match existing style, even if you'd do it differently.
- If you notice unrelated dead code, mention it - don't delete it.

When your changes create orphans:
- Remove imports/variables/functions that YOUR changes made unused.
- Don't remove pre-existing dead code unless asked.

The test: Every changed line should trace directly to the user's request.

## 4. Goal-Driven Execution

**Define success criteria. Loop until verified.**

Transform tasks into verifiable goals:
- "Add validation" → "Write tests for invalid inputs, then make them pass"
- "Fix the bug" → "Write a test that reproduces it, then make it pass"
- "Refactor X" → "Ensure tests pass before and after"

For multi-step tasks, state a brief plan:
```
1. [Step] → verify: [check]
2. [Step] → verify: [check]
3. [Step] → verify: [check]
```

Strong success criteria let you loop independently. Weak criteria ("make it work") require constant clarification.

---

**These guidelines are working if:** fewer unnecessary changes in diffs, fewer rewrites due to overcomplication, and clarifying questions come before implementation rather than after mistakes.

## What this is

Arduino firmware for Kedi's Christmas Star: a 150-LED star board that plugs into a round base holding a Seeed XIAO ESP32-S3. The LEDs are WS2812B-style (XL-3528RGBW-2812B: RGB only, GRB byte order). The base switches and current-limits the LED supply (U1, TI TPS2553), sends the LED data and measures VBUS. Power comes only from the XIAO's USB-C, which is also the serial port.

The Hardware section below is the authoritative hardware reference. Read it before writing code. It replaced the original hardware brief, `star_hardware_prompt.md`, which was removed on December 20, 2026 and is still in git history. Code comments cite its firmware rules by number, for example "rule 1" for the current cap.

Status:
- On December 7, 2026, Task 1 steps 1–2 and Task 2's first run confirmed these on the real boards:
  - power-on and the LED_FAULT cut-off
  - the VBUS reading
  - the GRB color order
  - all 150 LEDs in chain order, and the ring map
- The Task 2 ring sweep, then the `star_rings` sketch, on Kedi's PC USB port: VBUS dipped from 5.00 V to 4.66 V at the brightest moment (about 0.91 A estimated), and the XIAO stayed only warm.
- Still unmeasured: current and heat near the cap, and U1's actual current limit.
- The seven-mode `star_modes`, with Snow, hasn't been uploaded yet.

## Working rules

These come from the original hardware brief and from Kedi.
- Before coding a task, give Kedi a short plan (files, library choice with pros and cons, numbers needed) and wait for an OK.
- Propose any number this file doesn't give (threshold, speed, brightness, timing) with reasoning, and get Kedi's approval before using it. Approved numbers are named constants at the top of each sketch and in `star_hw.h`.
- Never raise the LED supply cap of 1.155 A, which is Σ(R+G+B) ≤ 22,950 over all 150 LEDs, without Kedi's approval and a measurement.
- When LED_FAULT goes LOW: blank the LEDs, set LED_EN LOW, report over serial. Never retry automatically.
- Generate C/C++ tables from `led_map.csv` with `tools/gen_led_map.py`. Never type coordinates or ring ranges by hand.
- Test sketches go in `Test/<sketch_name>/`.
- The firmware the star runs is `star_modes/`: Kedi's mode list, switched with the XIAO's B button. It's the only animation sketch.
  - Kedi removed `star_rings/`, the Task 2 ring sweep, on December 20, 2026, because the Rings mode shows the same thing. Git history still has it (commit 1c5bd84).
- `README.md` is for people new to the project, which Kedi is open-sourcing. It covers only what the star is and how to use it; keep it short. Hardware details, rules and test status go in this file. Update the README when sketches, modes or commands change.
  - Its "Schematic and PCB layout" line is a placeholder until Kedi provides the link to the open-source hardware files.
- The LED library is FastLED; Kedi chose it over Adafruit NeoPixel. Don't update the esp32 core (3.3.10) or FastLED (3.10.3) without asking.
- Task 2 was rings moving inward in gold #B8860B, with fades of about 2 s. It's now the Rings mode of `star_modes`.
  - Kedi started it after Task 1 steps 1–2 passed and chose to skip steps 3–6. Task 2's first run therefore doubled as the color, chain and ring check, and it passed.
  - Kedi's answers to the brief's open questions: crossfade between rings, a short dark pause after ring 5, and tuning by editing constants and re-uploading, with no live serial tuning.
- Uploading flashes real hardware. Upload only when Kedi says the board is connected. The first upload to new boards also needs the bring-up pre-checks done and the star out of the base.
- When telling Kedi to plug in the star, say its LEDs face away from the XIAO; "LEDs facing the front" is ambiguous on a round base. Backwards, the star shorts 5 V to ground and U1 faults at power-on.

## Hardware

These facts come from the JLCPCB order files (November 15–16, 2026), the EasyEDA design backup and the part datasheets. Only what the status list above confirms has been checked on the real boards.

### Star board and LED map

- Six-point star PCB, 150 mm tip to tip and 130.1 mm wide. The bottom point ends in an 8.2 mm wide stem that plugs into the base; height with the stem 159.7 mm. White board with gold, faceted star art printed on the front.
- Coordinates, here and in `led_map.csv`: millimeters, origin at the star center, +x right and +y up, seen from the front (LED side). Angles run counter-clockwise from +x: top 90°, upper right 30°, lower right 330°, bottom (stem) 270°, lower left 210°, upper left 150°.
- Five rings, each a smaller copy of the star outline. The center ring is a hexagon of 6 LEDs.

| Ring | LEDs | Indexes | Tip radius | Chain direction (front view) |
|---|---|---|---|---|
| 1 (outer) | 54 = 6 × 9 | 0–53 | 67.0 mm | clockwise |
| 2 | 42 = 6 × 7 | 54–95 | 53.0 mm | counter-clockwise |
| 3 | 30 = 6 × 5 | 96–125 | 39.0 mm | clockwise |
| 4 | 18 = 6 × 3 | 126–143 | 25.0 mm | counter-clockwise |
| 5 (center) | 6 = 6 × 1 | 144–149 | 11.0 mm | clockwise |

- In each ring, every star point has one LED on its tip and the same number down each side. Ring 5 is just the 6 tips. About 7.45 mm between LEDs along a side, and about 14 mm between rings at the tips.
- Data chain: one string, LED1 to LED150 in designator order (index 0 to 149).
  - Data enters at LED1, the bottom tip of ring 1, next to the stem.
  - Every ring starts at its bottom tip (x = 0), and the direction alternates ring by ring, so the chain snakes inward. Each ring's last LED is about 7.5 mm from the next ring's first.
  - LED150's data output is not connected.
- `led_map.csv` columns: `index` (0–149), `ref` (LED1–LED150), `ring` (1–5), `point` (top, upper_right, lower_right, bottom, lower_left, upper_left), `from_tip` (0 for the tip LED, then 1, 2, … down the sides; the two mirror-image LEDs share a number), `x_mm`, `y_mm`, `r_mm` (distance from the center), `angle_deg`. `tools/gen_led_map.py` checks the CSV against this section.

### LEDs

XINGLIGHT XL-3528RGBW-2812B, LCSC C2890364.
- RGB only. "RGBW" is in the part number, but there is no white chip.
- WS2812B protocol: one data wire, 800 kHz, 24 bits per LED, GRB byte order, highest bit first. A low of at least 80 µs latches the frame. One 150-LED frame takes about 4.5 ms plus the latch.
- 12 mA per color at full, so 36 mA per LED at full white. About 0.5 mA per LED when dark but powered: 75 mA for all 150.
- Supply 3.5–5.5 V, fully working at 4.5–5.5 V. The data-input high threshold is 0.5 × supply (2.5 V at 5 V), so the ESP32-S3's 3.3 V output is enough. Neither board has a level shifter.
- Each LED has its own 100 nF capacitor on the back of the star. A 470 Ω resistor sits in series before LED1.

### Base board

- 70 mm round, 2 layers, 3 × M3 mounting holes. The star stands upright in two 3-pin sockets in the middle; the XIAO sits behind it, with its USB-C port at the back edge.
- Sockets: J1, the row farther from the XIAO, is 5V, 5V, DATA, left to right seen from the front. J2 is GND, GND, GND. The star's front header goes in J1.
- Power in: VBUS → XIAO 5V pin → U1. Per Seeed's layout files, the XIAO's path from USB-C to its 5V pin has no fuse or diode, and part of it is a 0.406 mm trace.
- U1, the LED power switch, is a TI TPS2553:
  - EN is active high, driven by LED_EN. A 100 kΩ pull-down keeps the LEDs unpowered during boot and reset.
  - Current limit, set by an 18 kΩ resistor: about 1.35 A minimum, 1.44 A typical, 1.52 A maximum. Scaled from TI's 20 kΩ table (1.215 / 1.295 / 1.375 A); not measured.
  - On overload it holds the current at the limit and lets the LED supply sag; it doesn't shut off. A lasting overload overheats it, and it cycles off and on. Colors brown out meanwhile.
  - FAULT is open-drain and active low. It goes low on overcurrent after about 7.5 ms (3–11 ms), on overtemperature at once and on reverse voltage after about 4 ms.
  - Soft start takes up to 3 ms in TI's test with a 1 µF load; the base has 220 µF on the output.
- LED data: GPIO9 → 330 Ω → J1 DATA → 470 Ω on the star → LED1.
- VBUS sense: VBUS → 100 kΩ / 100 kΩ divider with 100 nF → GPIO7. The pin sees VBUS / 2, so 5.0 V reads 2.50 V.
- Energy storage: 220 µF on the switched LED supply; 10 µF + 100 nF on U1's input.
- The firmware can't see what the USB charger can supply; a sagging VBUS is the only warning. Kedi recommends a 5 V / 3 A USB-C charger. A laptop port (about 0.5–0.9 A) needs much lower brightness.

### Pins (XIAO ESP32-S3)

| Net | XIAO pin | GPIO | Use |
|---|---|---|---|
| LED_DATA | D10 | 9 | Output: LED data |
| LED_EN | D9 | 8 | Output: HIGH turns LED power on (100 kΩ pull-down on the base) |
| VBUS_SENSE | D8 | 7 (ADC1 channel 6) | Analog input: VBUS / 2 |
| LED_FAULT | D0 | 1 | Input: LOW means a U1 fault (10 kΩ pull-up to 3.3 V on the base, so no internal pull-up) |
| not connected | D1–D7 | 2–6, 43, 44 | Free. D2 (GPIO3) is a strapping pin; D6/D7 (GPIO43/44) are the default UART pins. |

On the XIAO itself: the user LED on GPIO21 (active low) and the B/BOOT button on GPIO0. Nothing uses the radio, so the antenna connector stays empty.

### Firmware rules

Every sketch follows these, through `star_hw`. Code comments cite them by number.
1. **Current cap:** keep the LED supply at or under 1.155 A, about 20% of full white on all 150 LEDs.
   - Per-frame estimate: I (mA) ≈ 75 + 12 × Σ(R + G + B) / 255, on the values actually sent (after brightness and gamma).
   - As a sum: Σ(R + G + B) over all 150 LEDs ≤ 22,950 (= 150 × 3 × 51). Scale an over-cap frame down before sending it.
   - A library power limiter must be set up with these LED numbers, or not used.
   - Why: U1's limit can be as low as 1.35 A. Going over it browns out the LEDs and heats U1 and the XIAO's thin trace.
   - Examples: ring 1 alone at full white is 2.02 A (not allowed). Ring 1 alone in gold #B8860B is about 0.91 A (allowed). Rings 1 and 2 both in full gold are about 1.56 A (not allowed).
2. **Power-on order:** LED_EN and LED_DATA LOW first. Then LED_EN HIGH, wait well past U1's turn-on time (`star_hw` waits 50 ms), send an all-off frame, then start effects.
3. **Power-off order:** send an all-off frame, then LED_EN LOW. Keep LED_DATA LOW whenever LED_EN is LOW, so the data pin doesn't feed the unpowered LEDs.
4. **Fault:** when LED_FAULT goes LOW, blank the LEDs, set LED_EN LOW, report it over serial and don't retry. Kedi decides any retry rule.
5. **USB voltage:** read VBUS_SENSE as calibrated millivolts (`analogReadMilliVolts`), double it and report it. Propose any dimming threshold to Kedi before using one.
6. Never raise the cap without Kedi's approval and a measurement.

### Bring-up checks and test steps

Before the first USB connection of new boards:
1. Look for solder bridges on U1 (the small 6-pin chip under the XIAO; lift the XIAO out of its sockets to see it) and on the socket pins.
2. With no USB cable and the star out, measure 5V to GND at J1/J2, at the XIAO's 5V pin and at the star's header pins. Expect no short. A reading that creeps up at first is the capacitors charging (220 µF on the base, 150 × 100 nF on the star).
3. Check orientation: the XIAO's USB-C at the back edge, the star's LEDs facing away from the XIAO.

Then `Test/star_power_test` runs the test steps:
1. Star out: blink the user LED, print VBUS, and print LED_FAULT with LED_EN LOW (expect HIGH).
2. Star in: run the power-on order, confirm LED_FAULT stays HIGH, print VBUS.
3. Color order: LED1 shows dim red, then green, then blue. A wrong color means the order isn't GRB.
4. Chain walk: one dim LED steps from index 0 to 149. A break darkens every LED after it.
5. Rings: each ring alone, dim. Expect 54, 42, 30, 18 and 6 LEDs.
6. Current steps: all LEDs white in steps up to the cap (about 75, 244, 499, 753, 1007 and 1155 mA), printing VBUS and LED_FAULT at each. Stop at the first fault or a VBUS sag below 4.60 V. Kedi feels U1 and the XIAO for heat and reads a USB power meter, if one is at hand.

### Known risks

- U1's current limit is an estimate, and the LED current is a typical value.
- All LED current runs through the XIAO's own thin trace: about +8 °C at 1.155 A with 1 oz copper, or about +27 °C with 0.5 oz. Seeed doesn't publish the copper weight.
- A star plugged in backwards shorts 5 V to ground; U1 limits the current.

## Commands

Run these from this folder. `arduino-cli` isn't on PATH; below it means the Arduino IDE's bundled copy, `C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`.

- **Generate the LED table:** `python tools/gen_led_map.py Test/star_power_test/led_map.h`, and the same with `star_modes/led_map.h`.
  - It checks `led_map.csv` against "Star board and LED map" above and stops on the first mismatch. Python standard library only.
  - Rerun it after any change to the CSV. Each sketch needs its own copy, because Arduino only compiles files inside the sketch folder.
- **Compile** (no board needed): `arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 --warnings all Test/star_power_test`, or `star_modes` in place of the last argument.
  - The first build takes a few minutes.
  - Warnings from FastLED and the ESP-IDF headers are expected. Warnings from our own files are not.
  - Unchanged sketch files aren't recompiled, so their warnings don't show again; add `--clean` to see them.
  - The default board options already have "USB CDC On Boot" enabled.
  - The default "USB Mode" is USB-OTG (TinyUSB), so `ARDUINO_USB_MODE` is 0 and `Serial` is TinyUSB's `USBCDC`, not `HWCDC`. Checked in core 3.3.10:
    - Writes are dropped at once while no terminal holds the port open with DTR set.
    - With a terminal open, writes wait up to 250 ms for the 64-byte TX FIFO. Don't call `setTxTimeoutMs(0)`: it truncates any print longer than the FIFO.
    - Code under `#if ARDUINO_USB_MODE` only applies to hardware CDC and is compiled out by default.
  - PowerShell redirection wraps long compiler lines. Capture build logs through Bash instead.
- **Upload:** find the port with `arduino-cli board list`, then `arduino-cli upload -p COMx --fqbn esp32:esp32:XIAO_ESP32S3 Test/star_power_test`. If the upload fails: hold BOOT, tap RESET, release BOOT and try again.
- **Serial:** 115200 baud with line ending "New Line". Use the Arduino IDE Serial Monitor or `arduino-cli monitor -p COMx --config baudrate=115200`.

There's no host-side test suite.
- The generator's checks are the test for `led_map.csv`.
- The hardware test is the `star_power_test` sketch itself. In the serial monitor, type `1`–`6` to run one test step. Other commands: `n` next part or step, `x` LEDs and LED power off, `reboot`, `?` help.

## Architecture

- **LED map:** `led_map.csv` → `tools/gen_led_map.py` → `<sketch>/led_map.h`. The header defines namespace `led_map`: `kRingStart`, `kRingLen`, `kRingClockwise`, and `kLeds[]` with ring, point, from_tip, x and y for each LED. The data chain is a single string, index 0 to 149. It starts at the bottom tip of the outer ring and snakes inward ring by ring, alternating clockwise and counter-clockwise.
- **`star_hw.h/.cpp` (namespace `star`)** is the safety layer that implements the firmware rules. `Test/star_power_test/` and `star_modes/` each hold a copy; keep both identical.
  - `begin()` must run first in `setup()`. It drives LED_EN and LED_DATA LOW, sets up FastLED and attaches the LED_FAULT falling-edge interrupt.
  - Sketches write `star::leds[]`, then call `sendFrame()`. It waits for the previous frame, refuses to send if LED power is off or a fault is latched, and scales the frame down in place if it's over the cap. `showRaw()` in `star_hw.cpp` is the only `FastLED.show()` call.
  - `ledPowerOn()` and `ledPowerOff()` implement the power-on and power-off orders.
  - Call `serviceFault()` every loop. A fault stays latched until reboot.
  - `readVbusMv()` averages 16 `analogReadMilliVolts` readings and doubles the result.
- **FastLED 3.10.3 on core 3.3.10 with the ESP32-S3** (checked in the library source):
  - `show()` sends in the background (RMT5 driver), and the next `show()` writes the driver buffer before waiting, so two frames could mix. That's why `star_hw` waits `kFrameWaitUs` (10 ms) after each show, before the next show or before LED_EN LOW.
  - Brightness 255, dithering off and no color correction keep `leds[]` equal to the bytes sent, and the cap check sums `leds[]`. If a sketch turns on FastLED brightness or dithering, the cap check must account for them.
  - FastLED's power limiter isn't used: its LED model is fixed at 16/11/15 mA per color, and this LED draws 12 mA.
  - Never call `pinMode()` on GPIO9 after the first frame. On core 3.x it silently disconnects FastLED's RMT channel.
  - Sketch code must never call `FastLED.show()`, `showColor()`, `clear(true)` or `delay()`. They bypass the cap and the power-state check.
- **`star_power_test.ino`** (Task 1) is a non-blocking state machine (`enterStepN`/`tickStepN`/`nextStepN`) driven by line-based serial commands.
  - A command ends at CR or LF, or after 100 ms of silence.
  - Blank lines are ignored, so a stray Enter can't raise the step 6 current.
- **`star_modes.ino`** grew out of the Task 2 ring sweep, generalized to a mode list. It runs the power-on order in `setup()` and animates from then on, with no waiting for a PC.
  - `kModes[]` at the top holds one line per mode: effect, color, time and name. The colors, the list and the effect settings are constants at the top, each approved by Kedi. Kedi tunes them by having them edited and re-uploading.
  - The effects are Rings, Radiate, Breathe, Glow, Fill and Snow. `drawMode()` dispatches to them.
  - All effects except Snow are pure functions of the time since the mode started.
    - Snow keeps state: the flakes in the air, and the pile in the bottom point (`kLeds[].point == kBottom`, sorted lowest first).
    - `resetSnow()` runs wherever `gModeStartMs` is reset.
    - `setupSnow()` takes the spawn edges and the pile LEDs from the LED map, so no coordinates are typed by hand.
  - `drawSweep()` draws Rings and Radiate. A sweep is dark → ring 1 → … → ring 5 → dark (reversed for Radiate), as gamma-corrected crossfades, then the pause. A static assert keeps gamma at 1 or above, so a crossfade never draws more than the brighter of its two rings.
  - Whole-star effects top out at `kWholeStarPct` (36%): all 150 LEDs at 36% draw what ring 1 alone draws at full.
  - Static asserts check every mode against the cap, and check that every mode except Glow has a time above 0.
    - Snow is skipped in the cap check, because its peak depends on where random flakes fall. A 10-minute simulation peaked near 0.6 A, and `sendFrame()` still caps it.
  - GPIO0, the B/BOOT button, is read with `INPUT_PULLUP` and debounced at 50 ms. Each press selects the next mode.
  - The mode is saved with `Preferences` (namespace `star`, key `mode`). The save happens only just before a frame is drawn, when the previous frame finished long ago: a flash write stalls code running from flash and could garble a frame still being sent.
  - The banner, with the mode list and the state, prints when a Serial Monitor opens.
  - Commands: `m <n>`, `x`, `go`, `?`. After a fault, the user LED stays on.

## Reference material

- `..\Hardware\` holds the design files the Hardware section came from:
  - `JLC ORDER 20261115\Base\` and `\Star\`: Gerbers, BOMs and pick-and-place files, as ordered. The BOMs and pick-and-place are `.xlsx`; Python's standard library can read them (`zipfile` plus `xml.etree`).
  - `EasyEDA Project Backup\ProPrj_Christmas Star_2026-11-16-1058.epro2`: the EasyEDA project, with PCB_STAR, PCB_BASE and both schematics.
  - `Inventory\base_v1_schematic.png`: a picture of the base schematic. It's titled "proposal for review, not built yet", but its nets match the Hardware section.
  - `Enclosure\`: the enclosure STEP models.
- The XIAO datasheet is `MCU Xiao ESP32\XIAO ESP32S3 Datasheet.pdf`.
