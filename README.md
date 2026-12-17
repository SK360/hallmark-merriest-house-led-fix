# Hallmark "The Merriest House in Town" ornament: LED fix

Bring the lights back on a **Hallmark Keepsake 2024 Disney Mickey Mouse "The Merriest House in Town"** ornament whose LEDs have died. You replace the dead LED controller chip with a $5 Pro Micro board that drives the ornament's own LEDs, and get 20 light patterns, button control and settings that survive power loss.

> Not affiliated with or endorsed by Hallmark or Disney. Opening and modifying your ornament is at your own risk.

![The repaired ornament on the tree, running the Classic pattern](docs/finished-ornament.jpg)

![Wiring for the final install](docs/wiring-final.svg)

## Is this your problem?

- **Ornament:** the 2024 "The Merriest House in Town" Keepsake, which runs on the Hallmark Keepsake Power Cord. Its main board is marked `#529-QXD7041`.
- **Symptoms:** none of the lights come on and the button does nothing, but the song still plays when you plug it in.
- **Cause:** the LED controller, **U1** (a Nyquest NY8B062E), has failed. It's a one-time-programmable chip, so it can't be reflashed or repaired. The six LEDs are ordinary addressable WS2812-type RGB LEDs, and they're usually fine.

If you have a different ornament with the same symptoms, the test sketches in this repo can help you adapt the firmware (see [Adapting to another ornament](#adapting-to-another-ornament)).

## What you end up with

- **20 light patterns:** classic Christmas-light styles (twinkle, chase, candy cane, blinkers and more) plus scenes built around the house itself: a fireplace in the downstairs window, the wreath window turning red and green, a magic sparkling snowman, Mickey's party, and others. The full list is [below](#patterns).
- **A startup animation:** at power-up the windows light one by one, then the snowman, then Mickey.
- **Button control:** cycle patterns, brightness and speed with the ornament's own button.
- **Memory:** your pattern, brightness and speed are restored after a power cut.
- **Updates without opening it again,** if you route the USB port out of the base.

## Parts

| Part | Notes |
|---|---|
| Pro Micro, **ATmega32U4 5 V / 16 MHz** | The USB-C version is easiest. Don't use a 3.3 V / 8 MHz version. |
| *Optional:* 330 Ω resistor | Protects the first LED's data input. See [Optional parts](#optional-parts-resistor-and-diode). |
| *Optional:* Schottky diode, SS14 or 1N5817 | Only needed if you'll ever connect USB and the power cord at the same time. See [Optional parts](#optional-parts-resistor-and-diode). |
| Thin hookup wire | 28–30 AWG silicone wire is easiest to route. |
| Kapton tape or heat shrink | To insulate the Pro Micro inside the ornament. |
| *Optional:* short USB-C panel-mount extension | To update the firmware without opening the ornament. |

**Tools:** a fine-tip soldering iron and a multimeter. Only if needed: tweezers or a small pick to lift one chip leg (see [If the LEDs stay dark](#if-the-leds-stay-dark)).

## Wiring

The diagram at the top shows the finished wiring. This photo shows where each wire goes on the ornament's main board:

![Solder points on the ornament's main board](docs/board-solder-points.jpg)

These older photos, from diagnosing the board, show more of its pads:

- [Board pads and test points](docs/board-probe-points.jpg)
- [Bench-test wiring](docs/board-wiring-bench-test.jpg), a temporary setup for testing before final assembly, with the Pro Micro powered from USB. Its step 4 (lifting U1's leg) is only needed if the LEDs stay dark.

### Steps

1. **Open the ornament** and reach the main board: the one with the black blob (the sound chip, U2), the 16-pin chip U1, and the LEDs RGB1–RGB4.
2. **Data:** Pro Micro **pin 3** → **RGB1's lower-left pad** (DIN). If you're using the optional 330 Ω resistor, put it in this wire at the LED end. Leave the dead U1 in place: on the build this guide is based on, it didn't interfere. Only if the LEDs stay dark, see [If the LEDs stay dark](#if-the-leds-stay-dark).
3. **Ground:** Pro Micro **GND** → the board's **DC−** pad.
4. **Power:** the board's **DC+** pad → Pro Micro **VCC**. Use VCC, not RAW. If you're using the optional diode, put it in this wire with its stripe toward VCC.
5. **Button:** desolder the ornament's button from the **KEY** pads at the bottom right of the board, and wire it between Pro Micro **pin 4** and **GND**. Either leg can go to either one, and no resistor is needed.
6. **Base LEDs:** make sure the VDD/GND/OUT harness to the base is connected. It carries the chain on to the snowman and the Mickey head.
7. *Optional:* plug a USB-C panel-mount extension into the Pro Micro and mount its socket in the base, so you can update it later.
8. **Flash and test it** (next section) before closing up. Then insulate the Pro Micro with Kapton or heat shrink, tuck it in, and close the ornament.

> ⚠️ **Without the diode, unplug the power cord before you plug in USB.** Otherwise the cord's 5 V and your computer's USB 5 V are tied together, and current can flow back into the computer's USB port. With the cord unplugged, USB powers the whole ornament, which is fine for updates and testing.

### Optional parts: resistor and diode

Both parts are good practice, and the build works without either.

- **330 Ω resistor (data line):** a resistor in series with the data wire softens the sharp edges of the data signal and limits current into the first LED's data input. That helps with longer wires, and if the Pro Micro is ever powered while the LEDs aren't, it keeps the data pin from trying to power the LED through its input. With the short wires inside this ornament, a plain wire is normally fine.
- **Schottky diode (power):** the diode lets current flow from the cord into the Pro Micro but blocks it from flowing back. It only matters if USB and the power cord are connected at the same time, for example if you route USB out of the base and plug in a computer without unplugging the cord. If you always unplug the cord before connecting USB, you don't need it. The update fallback below needs a fresh power-up anyway, so you'll usually unplug the cord to update regardless.

## Flashing the firmware

### Arduino IDE

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. In **Library Manager**, install **Adafruit NeoPixel**.
3. Open `OrnamentTwinkle/OrnamentTwinkle.ino`.
4. Select **Tools → Board → Arduino AVR Boards → Arduino Leonardo**, and pick the Pro Micro's port.
5. Click **Upload**.

### arduino-cli

```bash
arduino-cli core install arduino:avr
arduino-cli lib install "Adafruit NeoPixel"
arduino-cli compile --fqbn arduino:avr:leonardo OrnamentTwinkle
arduino-cli board list
arduino-cli upload -p <port> --fqbn arduino:avr:leonardo OrnamentTwinkle
```

Use the port that `board list` shows for the Pro Micro (it identifies as an Arduino Leonardo).

When it works, the startup animation plays: windows one by one, then the snowman, then Mickey.

### If the LEDs stay dark

1. **Check the basics:** the Pro Micro's GND goes to DC−, the data wire is on RGB1's *lower-left* pad, the upload finished without errors, and you picked **Arduino Leonardo** as the board.
2. **Disconnect U1's data leg.** The dead U1 didn't interfere on the reference build, but a failed chip can end up holding the data line high or low and drowning out the Pro Micro. On the board as photographed it's the bottom row, second from the right, which is pin 15 if pin 1 is the one by the dot. **Check it with a multimeter first:** it should beep to RGB1's lower-left pad. Lift the leg with a hot iron and a pick, or cut its trace.

### If an upload ever fails or the board stops showing up

A bad sketch can break the USB connection, which stops the automatic reset into the bootloader. The firmware has a fallback that doesn't need the reset pin:

1. Unplug all power, including the cord.
2. **Hold the button while plugging in USB.** All the LEDs turn **blue**. That means the bootloader is open for about 8 seconds. Let go.
3. Upload within those 8 seconds:
   - **macOS / Linux:** run `tools/recover-upload.sh` *before* step 1. It walks you through the steps and uploads the moment the board appears.
   - **Arduino IDE:** with the board's port still selected from earlier, click Upload. When the status changes to "Uploading…", do step 2: the IDE waits a few seconds for the board to appear. The script is the more reliable route.

If you write your own firmware, keep the `buttonHeldAtBoot()` check at the top of `setup()`, or this fallback is lost. Without it, the only way back in is to short RST to GND twice quickly, which needs the ornament open.

## Using it

| Button | Does |
|---|---|
| 1 press | Next pattern, and stay on it |
| 2 presses | Brightness: 25% → 50% → 100% |
| 3 presses | Animation speed: slow → normal → fast. Amber blinks show the new speed: 1 = slow, 2 = normal, 3 = fast. |
| Hold (about 1 s) | Back to auto-cycling all patterns, every 30 s. All LEDs blink white twice to confirm. |
| Hold while plugging in | Update mode (blue), described above |

A single press acts after a short pause while the firmware waits for more presses. Settings are saved 3 s after your last press.

### Patterns

| # | Pattern | Description |
|---|---|---|
| 0 | Classic | Fixed multicolor "bulbs", each breathing gently |
| 1 | Twinkle | LEDs fade in and out at random, each time in a new color |
| 2 | Chase | Colors flow down the chain |
| 3 | Red/green | Alternating LEDs swap red and green |
| 4 | Candy cane | Alternating LEDs swap red and white |
| 5 | Fireside | Warm fire flicker, with deeper embers on the snowman and Mickey |
| 6 | Snowfall | Dim icy blue with white glints |
| 7 | Color wash | The whole ornament fades together through the bulb colors |
| 8 | Wipe | Each new color paints down the chain over the last |
| 9 | Blinkers | Old-fashioned blinking bulbs, each on its own timer |
| 10 | Aurora | Slow drifting greens, teals, blues and violets |
| 11 | Tinsel | Gold shimmer with bright glints |
| 12 | Scanner | A soft bright spot sweeps back and forth, slowly changing color |
| 13 | Candlelit | Each window flickers like its own candle; snowman and Mickey steady white |
| 14 | Cozy evening | Windows glow like warm lamps, snowman icy white, Mickey slowly pulses red |
| 15 | Someone's home | Room lights go on and off as people move around; sometimes the TV is on |
| 16 | Fireplace room | Fireplace flicker in the left downstairs window, warm lamps elsewhere |
| 17 | Wreath glow | The round window under the wreath slowly turns green ↔ red |
| 18 | Snowman magic | Calm warm house while the snowman shimmers and sparkles |
| 19 | Mickey's party | Party lights on a 120 bpm beat; Mickey and the snowman pulse along |

What each LED lights: 1 = front door and porch window, 2 = left downstairs window, 3 = upstairs dormer, 4 = round attic window under the wreath, 5 = snowman, 6 = Mickey head.

## Customizing

The settings are `#define`s and tables at the top of `OrnamentTwinkle.ino`:

| Setting | What it controls |
|---|---|
| `MODE_MS`, `FADE_MS` | How long each pattern runs in auto mode, and the crossfade between patterns |
| `BRIGHT_LEVELS`, `DEFAULT_BRIGHT` | Brightness steps and the default (100%) |
| `SPEEDS`, `DEFAULT_SPEED` | Speed steps and the default |
| `INTRO_MS` | Length of the startup animation |

To add a pattern, write a function `void myPattern(uint32_t t, RGB* out)` that fills `out[0..5]` for time `t` in milliseconds, then add it to the `MODES[]` list. The pixel names `W_DOOR`, `W_LEFT`, `W_DORMER`, `W_ATTIC`, `SNOWMAN` and `MICKEY` make scene patterns easy to write.

### Power

At 100% brightness, all six LEDs on full white would draw about 360 mA. No pattern does that, so real use is much lower. The Keepsake cord's current rating isn't known. If the cord or plug ever gets warm, set `DEFAULT_BRIGHT` to `1` (50%) or use a double press to lower it.

### Adapting to another ornament

Two test sketches help you work out an unknown LED chain:

- **`ColorOrderTest/`** lights byte 1, byte 2 and byte 3 of each LED in turn. Note the color each step shows: green, red, blue → `NEO_GRB`. Set that as `COLOR_ORDER`.
- **`ChainOrderTest/`** lights pixels 1–6 one at a time in different colors, so you can map each pixel to the part of the ornament it lights.

Then set `N` (the number of LEDs) and `PIN`, and adjust the scene patterns to your layout.

## Known limitations

- The ornament's button no longer plays the song, because it's now wired to the Pro Micro. On boards with a dead U1 the button didn't trigger the song anyway. The song still plays at power-up.
- If the song ever starts playing at random after you remove the button, the sound chip's KEY input is floating. Tie it to its idle level.

## License

[MIT](LICENSE) © 2026 SK360. The firmware uses the [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) library, which you install separately and which has its own license.
