# Hallmark ornament LED retrofit: firmware

Replace the dead LED controller in a Hallmark Keepsake ornament with a Pro Micro that drives the ornament's existing addressable LEDs. User-facing build and usage docs are in `README.md`; this file holds the facts and rules for changing the firmware.

## Background (diagnosis is done; don't redo it)

- **Ornament:** Hallmark Keepsake 2024, Disney Mickey Mouse "The Merriest House in Town" (board marked `#529-QXD7041`). It runs on the Hallmark Keepsake Power Cord. Originally it showed a continuous light effect whenever powered, and a button press played "Up On the Housetop" with a synced light show.
- **Symptom:** the LEDs are dead and the button does nothing. The boot song still plays at power-up.
- **Root cause:** U1 (Nyquest NY8B062E, an 8-bit one-time-programmable MCU in SOP-16) is dead. On the reference unit its supply legs read 5.2 V / 0 V, it had been reflowed, the base LED harness had been isolated, and R2 (1 kΩ) turned out to be a resistor to GND, not a reset pull-up. U1 sends no data, and its firmware can't be recovered.
- **Button:** originally wired to U2, the sound chip under the black epoxy blob, not to U1. In this retrofit it's desoldered from the KEY pads and wired to the Pro Micro.

## Hardware

### LEDs
- Six 5050 addressable RGB LEDs from the WS2812B family: 3-byte, color order **GRB** (verified with `ColorOrderTest`).
- **Chain:** RGB1 → RGB2 → RGB3 → RGB4 on the main board → VDD/GND/OUT harness → base LED 1 → base LED 2 (verified with `ChainOrderTest`). RGB1's lower-left pad is DIN. The RGB5 footprint is empty.
- **What each lights:** pixel 1 = front door and porch window, 2 = left downstairs window, 3 = upstairs dormer, 4 = round attic window under the wreath, 5 = snowman (base LED 1), 6 = Mickey head on the right of the base (base LED 2). In code: `W_DOOR`, `W_LEFT`, `W_DORMER`, `W_ATTIC`, `SNOWMAN`, `MICKEY` (0-based).
- **Supply:** 5.2 V from the power cord at the main board's −DC+ pads (measured).

### Controller
- Pro Micro, ATmega32U4 5 V / 16 MHz (USB-C clone on the reference build), Caterina bootloader.
- 28,672 bytes flash, 2,560 bytes RAM.

### Wiring
| Pro Micro | Ornament | Notes |
|---|---|---|
| Pin 3 | RGB1 DIN (lower-left pad) | Data. Optional 330 Ω in series, near the LED end. |
| GND | DC− pad | Always connected. |
| VCC | DC+ pad | Optional Schottky in series (SS14 / 1N5817, stripe toward VCC). Without it, the cord must be UNPLUGGED whenever USB is connected. |
| Pin 4 | Ornament's button, other leg to GND | Pattern button; internal pull-up, no resistor. |

- U1's data leg (bottom row, 2nd from the right as photographed; pin 15 if pin 1 is by the dot) does NOT need lifting on the reference build: the dead U1 doesn't drive the line. Lift it or cut its trace only if the LEDs stay dark with the wiring and upload confirmed good (a failed chip could hold the line).
- The resistor and diode are optional (the reference build has neither). The resistor protects RGB1's data input; the diode only matters if USB and the cord are connected at the same time. Without the diode, the cord's 5 V back-feeds the computer's USB port if both are connected, so tell users to unplug the cord before plugging in USB.
- Diagrams: `docs/wiring-final.svg` (final install), `docs/board-solder-points.jpg` (annotated photo of the final-install solder points), `docs/board-probe-points.jpg`, `docs/board-wiring-bench-test.jpg`.

## Toolchain

- **Board:** Arduino Leonardo, FQBN `arduino:avr:leonardo` (tested with Arduino AVR Boards core 1.8.7, Arduino IDE 2.3.x, arduino-cli 1.x).
  - Never select a 3.3 V / 8 MHz Pro Micro variant: the wrong clock breaks USB.
- **Library:** Adafruit NeoPixel (tested with 1.15.6).
  - 1.15.5 once shipped with a duplicate `Adafruit_NeoPixel 2.cpp` on an iCloud-synced sketchbook, causing "multiple definition" link errors. If those appear, look for `* 2.*` files in the sketchbook's `libraries` folder.
- **CLI:**
  - Compile: `arduino-cli compile --fqbn arduino:avr:leonardo <sketch dir>`
  - Find the port: `arduino-cli board list` (the board identifies as an Arduino Leonardo)
  - Upload: `arduino-cli upload -p <port> --fqbn arduino:avr:leonardo <sketch dir>`
  - If the upload fails with "Resource busy", a serial monitor has the port open.
- **If an upload fails** with the board open: short RST to GND twice quickly to enter the bootloader (about an 8 s window), then upload again.
- **Sealed-ornament fallback (tested, works):** `OrnamentTwinkle` checks the button at power-up. If it's held for 0.3 s, the LEDs turn blue and it jumps to the Caterina bootloader (magic key 0x7777 at 0x0800, or RAMEND-1 on newer LUFA bootloaders, then a watchdog reset) for about 8 s. `tools/recover-upload.sh [sketch]` compiles, waits for the port, and uploads with the 1200-baud touch turned off. **Keep this check at the top of `setup()` in any future sketch**, or the fallback is lost. Normal uploads still use the auto-reset. It needs a real power-up: with the cord and the diode both connected, unplugging USB alone doesn't reset the board.

## Constraints

- **Brightness:** default 100% (`BRIGHT_LEVELS` index 2); user-adjustable to 25/50/100% with a double press. Six LEDs at full white draw about 360 mA; the patterns draw far less. The power cord's current rating is unknown, and on USB the 500 mA budget is shared with the sound chip.
- **Production firmware must not block on `Serial`.** The test sketches wait up to 3 s for it; that's fine for testing only.
- **Arduino auto-prototypes:** a struct used as a function parameter must be declared near the top of the sketch (next to `RGB`), or the generated prototypes break the build.
- **Time math:** reduce `millis()` with `%` before using it in floats (see `wave()`, `stepFrac()`), and compare times with `reached()`, which is rollover-safe. The ornament can run for days.

## Sketches

- `ColorOrderTest/`: uses `NEO_RGB`, so each step drives exactly one raw byte position. On the reference unit: byte 1 green, byte 2 red, byte 3 blue → `NEO_GRB`.
- `ChainOrderTest/`: lights pixel 1–6 alone for 3 s each (red, green, blue, yellow, cyan, magenta), then all six together for 6 s, then off. Labeled on Serial at 115200.
- `OrnamentTwinkle/`: production firmware.
  - 20 patterns (list in the sketch header), auto-cycling every 30 s with a 2 s crossfade. #14–19 are scene patterns built around the window / snowman / Mickey layout. Candlelit (#13) and Fireplace room (#16) share `flicker()`/`Flame`, tuned by eye on the real ornament.
  - Power-up intro (4 s: windows one by one, then snowman, then Mickey; any press skips it), then a 2 s crossfade into the saved pattern.
  - Button on pin 4 (to GND, internal pull-up): 1 press = next pattern (locks it), 2 = brightness 25/50/100%, 3 = speed slow/normal/fast (50/100/150%, amber blinks 1–3 confirm), long press (0.8 s) = auto with a white double-blink. Presses count after a 350 ms gap.
  - EEPROM: address 0 = pattern (0xFF = auto), 1 = brightness index, 2 = speed index; saved 3 s after the last press with `EEPROM.update`.
  - Speed works through a virtual pattern clock (`vt`): frames come faster or slower, and each one advances `vt` by 20 ms, so time-based and per-frame patterns scale alike. The 30 s auto cycle, crossfades and blinks stay in real time.

## Ideas not built yet

- Trigger U2's song from the Pro Micro. This needs U2's trigger line found (the old KEY pads at the bottom right of the main board) and driven from a spare pin. First check that U2 still responds by shorting the KEY pads.
- Discussed and set aside: sleep timer, shuffle, favorites, light or motion sensor, sound-reactive lights, ESP32 + WiFi / Home Assistant (WLED or ESPHome).
