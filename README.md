# Christmas Star firmware

Arduino firmware for Kedi's Christmas Star: a six-point star board, 150 mm tip to tip, with 150 RGB LEDs in five nested star-shaped rings. The star stands upright in a round base that holds a Seeed XIAO ESP32-S3. The XIAO's USB-C port powers everything and is also its serial port. The base switches the LED power on and off, limits its current and measures the USB voltage.

**Schematic and PCB layout:** link coming soon.

## The two sketches

Each folder is a separate Arduino sketch. The XIAO runs whichever one you uploaded last.

| Sketch | What it is | Use it for |
|---|---|---|
| [star_modes](star_modes/) | The star's firmware: seven light modes, switched with the XIAO's B button. | Everyday use. |
| [Test/star_power_test](Test/star_power_test/) | A step-by-step hardware test, run from the Serial Monitor. | Checking newly built boards. |

### The modes in star_modes

| # | Mode | What you see |
|---|---|---|
| 1 | Fill, gold | The rings light one by one from the center out and stay on. The full star holds 2 s, fades out and starts over. |
| 2 | Radiate, gold | One ring at a time, each crossfading into the next, from the center ring out to the outer ring. |
| 3 | Rings, gold | The same, from the outer ring in to the center. |
| 4 | Breathe, gold | The whole star slowly brightens and dims, once every 6 s. |
| 5 | Glow, gold | Every LED on, steady. |
| 6 | Glow, white | Every LED on, steady, in white. |
| 7 | Snow, white | Flakes drift down and pile up in the bottom point. The full pile holds 5 s, melts, and the snow starts over. |

## What you need

- The assembled star and base boards, and a USB-C data cable.
- A 5 V / 3 A USB-C charger for everyday use. A PC's USB port ran the star in testing, but its voltage sagged at the brightest moments, and a weaker port may not keep up.
- Arduino IDE 2.x with:
  - the board package **esp32 by Espressif Systems**, version **3.3.10**
  - the library **FastLED**, version **3.10.3**

The code relies on details of these two exact versions, so check before updating either one.

## Getting started

1. **Plug in the star.** With USB unplugged, push the star into the two 3-pin sockets in the middle of the base with its **LEDs facing away from the XIAO**.
   - Backwards, the star shorts 5 V to ground. The base limits the current and the firmware switches LED power off within about 20 ms, but don't run it that way.
   - Always unplug USB before you plug in or remove the star.
2. **Upload.** Connect the XIAO to your PC. In the Arduino IDE, open `star_modes/star_modes.ino`, choose the board **XIAO_ESP32S3** (keep its default options) and the XIAO's port, then click Upload.
   - The first compile takes a few minutes, because FastLED is large.
   - If the upload fails or the port disappears: hold BOOT, tap RESET, release BOOT, then upload again.
3. **Done.** From now on the star lights up by itself whenever it gets power, with or without a PC, so you can move it to the charger.

Or from the command line, in this folder:

```sh
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 star_modes
arduino-cli board list          # shows the XIAO's port, for example COM5
arduino-cli upload -p COM5 --fqbn esp32:esp32:XIAO_ESP32S3 star_modes
```

For the hardware test, put `Test/star_power_test` in place of `star_modes`.

## Using the star

- **Change mode:** press **B** (the BOOT button next to the USB-C port). After mode 7 it goes back to mode 1. The star remembers its mode when unplugged.
- Don't hold B while plugging in USB or pressing RESET. That puts the XIAO in upload mode, and the star stays dark until you press RESET.
- **If the LEDs go dark and the XIAO's user LED stays on,** the base detected an LED power fault, most likely because the star is in backwards. LED power stays off until you unplug USB or press RESET.
- **Serial Monitor** (optional): 115200 baud, line ending "New Line".
  - `?` lists the modes and shows the USB voltage, now and its lowest in this mode.
  - `m <number>` jumps to a mode.
  - `x` turns the LEDs off, and `go` turns them back on.

## Changing the look

The mode list sits near the top of `star_modes.ino`, one line per mode: effect, color, time and name. Add, remove or reorder lines, then upload again. The colors are just above the list, and the effect settings just below it.

A compile-time check rejects settings that would go over the LED current cap, and the firmware scales down any frame that still would.

## Power and safety

- The firmware keeps the LEDs at or under about 1.155 A, below the base's own current limit (1.35 A at the lowest). Don't raise this cap without measuring.
- At the cap, the whole star draws about 1.2–1.3 A from USB.
- All LED current runs through a thin trace on the XIAO. Its heat near the cap hasn't been measured yet, so after running a Glow mode for a while, check that the XIAO is only warm.

## Testing new boards (Test/star_power_test)

Before the first USB connection:

1. Look for solder bridges on the socket pins and on U1, the small 6-pin chip under the XIAO (lift the XIAO out of its sockets to see it).
2. With no USB and the star out, measure 5V to GND at the base sockets, the XIAO's 5V pin and the star's header pins. There must be no short. A reading that creeps up at first is just the capacitors charging.

Then upload `Test/star_power_test`, open the Serial Monitor and type the steps in order. Nothing lights until you start a step.

| Type | Step |
|---|---|
| `1` | With the star out: the XIAO's user LED blinks, and the USB voltage and the fault signal (expect HIGH) print every second. |
| `2` | Unplug USB, plug the star in, reconnect and type `2`. LED power turns on, and the fault signal must stay HIGH. |
| `3` | The first LED shows red, then green, then blue. |
| `4` | One LED walks the chain from 0 to 149. A break in the chain darkens every LED after it, so note the first dark one. |
| `5` | Each ring alone. Expect 54, 42, 30, 18 and 6 LEDs. |
| `6` | All LEDs white, one level brighter at each `n`, up to the cap. It stops by itself on a fault or if the USB voltage drops below 4.60 V, which most PC ports will cause before the top level. |

`n` goes to the next part or step, `x` turns the LEDs and LED power off, `reboot` restarts the XIAO and `?` prints help. The Serial Monitor only takes commands, so write down what you see somewhere else.

## Files

| Path | Contents |
|---|---|
| `star_modes/`, `Test/star_power_test/` | The two sketches. Each holds its own copy of `star_hw.h` / `star_hw.cpp`, the safety layer every LED frame goes through, and of `led_map.h`. |
| `led_map.csv` | Ring, star point, position and chain index of every LED. |
| `tools/gen_led_map.py` | Checks `led_map.csv` and generates a sketch's `led_map.h`, for example `python tools/gen_led_map.py star_modes/led_map.h`. Never edit `led_map.h` by hand. |
| `MCU Xiao ESP32/` | The XIAO ESP32-S3 datasheet. |
| `CLAUDE.md` | Developer notes: hardware facts, pin map, firmware safety rules and how the code is organized. Written for Claude Code, the AI assistant used on this project, but readable by anyone. |

New effects go in star_modes. Every frame must go through `star::sendFrame()`, because calling `FastLED.show()` directly skips the current cap. CLAUDE.md lists the rules.
