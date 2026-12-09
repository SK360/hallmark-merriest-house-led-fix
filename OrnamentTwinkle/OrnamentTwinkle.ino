// Production effect: multicolor Christmas-light patterns on the ornament's 6 LEDs.
// Board: Arduino Leonardo (Pro Micro 5V/16MHz). Data on pin 3 -> 330 ohm -> RGB1 DIN.
// Color order confirmed GRB by ColorOrderTest (byte 1 green, 2 red, 3 blue).
// Chain confirmed by ChainOrderTest: 0-3 = RGB1-RGB4 (house), 4-5 = base LED 1-2.
//
// Button (BUTTON_PIN to GND when pressed). Presses are counted once the button has been
// released for MULTI_CLICK_MS, so a single press acts after that short pause:
//   1 press     - lock the next pattern (quick crossfade)
//   2 presses   - brightness: 25% -> 50% -> 100% -> 25% ...
//   3 presses   - animation speed: slow -> normal -> fast -> slow ...
//                 (amber blinks show the new speed: 1 slow, 2 normal, 3 fast)
//   long press  - back to auto-cycling (all LEDs blink white twice to confirm)
// Settings are saved to EEPROM SAVE_DELAY_MS after the last press, so they survive power loss.
//
// In auto mode, patterns cycle every MODE_MS with a FADE_MS crossfade between them:
//    0 Classic    - fixed multicolor "bulbs", each breathing gently
//    1 Twinkle    - LEDs fade in and out at random, each time in a new color
//    2 Chase      - colors flow down the chain
//    3 Red/green  - alternating LEDs swap red and green
//    4 Candy cane - alternating LEDs swap red and white
//    5 Fireside   - warm candle flicker, deeper embers in the base
//    6 Snowfall   - dim icy blue with white glints
//    7 Color wash - the whole ornament fades together through the bulb colors
//    8 Wipe       - each new color paints down the chain over the last
//    9 Blinkers   - old-fashioned blinking bulbs, each on its own timer
//   10 Aurora     - slow drifting greens, teals, blues and violets
//   11 Tinsel     - gold shimmer with bright glints
//   12 Scanner    - a soft bright spot sweeps back and forth, slowly changing color
//   13 Candlelit  - house LEDs flicker like orange candles, base LEDs steady white
//   14 Cozy evening - windows glow like warm lamps, snowman icy white, Mickey head pulses red
//   15 Someone's home - window lights go on and off as if people move room to room;
//                       now and then a room has the TV on
//   16 Fireplace room - fireplace flicker in the left downstairs window, warm lamps elsewhere
//   17 Wreath glow    - round attic window under the wreath slowly turns green <-> red
//   18 Snowman magic  - calm warm house while the snowman shimmers and sparkles in icy light
//   19 Mickey's party - party lights in the windows on a 120 bpm beat; Mickey and the snowman pulse along
// Power-up: a short intro (windows light one by one, then the snowman, then Mickey),
// then a crossfade into the saved pattern. Any button press skips the rest of the intro.
// Update fallback: hold the button while plugging in power. If it's still held after
// BOOT_HOLD_MS, the LEDs turn blue and the board jumps into its bootloader for ~8 s, so it
// can be flashed without reaching RST (tools/recover-upload.sh catches that window).
// Normal uploads don't need this: the 1200-baud auto-reset still works.
// Non-blocking, no Serial: it starts running the moment power is applied.

#include <Adafruit_NeoPixel.h>
#include <EEPROM.h>
#include <avr/wdt.h>

#define PIN          3
#define N            6
#define COLOR_ORDER  NEO_GRB      // confirmed by ColorOrderTest

#define MODE_MS      30000UL      // how long each pattern runs
#define FADE_MS      2000UL       // crossfade between patterns (also the power-up fade-in)
#define FRAME_MS     20           // ~50 fps
#define INTRO_MS     4000UL       // length of the power-up intro before the pattern fades in

#define BUTTON_PIN        4       // button between this pin and GND (internal pull-up)
#define DEBOUNCE_MS       30
#define LONG_PRESS_MS     800
#define SWITCH_FADE_MS    400     // crossfade when the button changes pattern
#define SAVE_DELAY_MS     3000    // wait for the clicking to stop before writing EEPROM
#define MULTI_CLICK_MS    350     // gap that ends a run of presses
#define BOOT_HOLD_MS      300     // button held this long at power-up = enter the bootloader
#define EE_SETTING        0       // EEPROM addresses of the saved settings
#define EE_BRIGHT         1
#define EE_SPEED          2
#define AUTO              0xFF    // setting value for auto-cycle (also blank EEPROM)

Adafruit_NeoPixel strip(N, PIN, COLOR_ORDER + NEO_KHZ800);

struct RGB { uint8_t r, g, b; };
struct Flame { uint8_t lvl, tgt; uint32_t next, gustEnd; };   // see flicker()

// Classic bulb colors, balanced by eye (green dies run bright, so green is trimmed).
const RGB RED   = {255,   0,   0};
const RGB GREEN = {  0, 170,   0};
const RGB BLUE  = {  0,   0, 255};
const RGB AMBER = {255,  90,   0};
const RGB WARM  = {255, 140,  45};   // warm white
const RGB SNOW  = {255, 190, 130};   // whiter white, for candy cane
const RGB PALETTE[] = {RED, GREEN, BLUE, AMBER, WARM};
const uint8_t NP = sizeof(PALETTE) / sizeof(PALETTE[0]);

// ---------- helpers ----------

RGB scale(RGB c, uint8_t level) {
  return { (uint8_t)((uint16_t)c.r * level / 255),
           (uint8_t)((uint16_t)c.g * level / 255),
           (uint8_t)((uint16_t)c.b * level / 255) };
}

RGB mix(RGB a, RGB b, uint8_t f) {   // f = 0 -> a, 255 -> b
  return { (uint8_t)(a.r + ((int16_t)b.r - a.r) * f / 255),
           (uint8_t)(a.g + ((int16_t)b.g - a.g) * f / 255),
           (uint8_t)(a.b + ((int16_t)b.b - a.b) * f / 255) };
}

float smooth(float x) { return x * x * (3 - 2 * x); }   // ease in/out, 0..1

// sin wave of the given period. Reduces t first so float precision holds after hours of running.
float wave(uint32_t t, uint16_t period, float phase) {
  return sin((t % period) * TWO_PI / period + phase);
}

// 0..1 progress through the current step of length stepMs.
float stepFrac(uint32_t t, uint16_t stepMs) { return (t % stepMs) / (float)stepMs; }

// True once t has reached `when`; safe across the 49-day millis() rollover.
bool reached(uint32_t t, uint32_t when) { return (int32_t)(t - when) >= 0; }

// Ease cur toward target by 1/div of the gap per frame, landing exactly on it at the end.
uint8_t approach(uint8_t cur, uint8_t target, uint8_t div) {
  int d = (int)target - cur;
  if (abs(d) < div) return target;
  return cur + d / div;
}

// ---------- patterns: each fills out[N] for time t (ms) ----------

void classic(uint32_t t, RGB* out) {
  for (uint8_t i = 0; i < N; i++) {
    float s = wave(t, 2600 + i * 410, i * 1.7);           // own rate and phase per LED
    out[i] = scale(PALETTE[i % NP], 190 + 65 * s);        // 125..255
  }
}

struct Tw { uint8_t c; uint32_t start; uint16_t dur; };
Tw tw[N];

void twinkle(uint32_t t, RGB* out) {
  for (uint8_t i = 0; i < N; i++) {
    Tw &s = tw[i];
    if (reached(t, s.start + s.dur)) {          // finished: queue the next twinkle
      uint8_t c;
      do { c = random(NP); } while (c == s.c);
      s.c = c;
      s.start = t + random(0, 1500);
      s.dur = random(1200, 3000);
    }
    uint8_t level = 0;
    if (reached(t, s.start)) level = 255 * sin(PI * (t - s.start) / s.dur);
    out[i] = scale(PALETTE[s.c], level);
  }
}

void chase(uint32_t t, RGB* out) {
  const uint16_t STEP_MS = 900;
  uint32_t k = t / STEP_MS;
  uint8_t f = 255 * smooth(stepFrac(t, STEP_MS));
  for (uint8_t i = 0; i < N; i++) {
    RGB from = PALETTE[(k + NP * N - i) % NP];  // color moves from RGB1 toward the base
    RGB to   = PALETTE[(k + 1 + NP * N - i) % NP];
    out[i] = mix(from, to, f);
  }
}

void alternate(uint32_t t, RGB a, RGB b, RGB* out) {
  float x = 0.5 + 0.5 * wave(t, 5000, 0);       // one full swap-and-back every 5 s
  uint8_t f = 255 * smooth(smooth(x));          // hold on each color, then swap
  for (uint8_t i = 0; i < N; i++) out[i] = (i % 2) ? mix(b, a, f) : mix(a, b, f);
}

void redGreen(uint32_t t, RGB* out)  { alternate(t, RED, GREEN, out); }
void candyCane(uint32_t t, RGB* out) { alternate(t, RED, SNOW, out); }

uint8_t fl[N], flT[N];

void fireside(uint32_t t, RGB* out) {
  const RGB EMBER = {255, 40, 0};
  const RGB FLAME = {255, 120, 20};
  for (uint8_t i = 0; i < N; i++) {
    int d = (int)flT[i] - fl[i];
    if (abs(d) < 6) flT[i] = random(70, 256);   // reached target: pick a new flicker level
    else fl[i] += d / 5;
    bool base = i >= 4;
    out[i] = scale(mix(EMBER, FLAME, base ? fl[i] / 3 : fl[i]), fl[i]);
  }
}

// Shared by Snowfall and Tinsel: a steady bed color with random glints that decay.
void sparkle(RGB bed, RGB glint, uint16_t chance, uint8_t* sp, RGB* out) {
  for (uint8_t i = 0; i < N; i++) {
    if (random(1000) < chance) sp[i] = 255;
    out[i] = mix(bed, glint, sp[i]);
    sp[i] = (uint16_t)sp[i] * 15 / 16;          // ~1 s fade back to the bed
  }
}

uint8_t snowSp[N], tinselSp[N];
void snowfall(uint32_t t, RGB* out) { sparkle({0, 25, 90},   {255, 255, 255}, 6,  snowSp,   out); }
void tinsel(uint32_t t, RGB* out)   { sparkle({150, 70, 0},  {255, 220, 150}, 10, tinselSp, out); }

void wash(uint32_t t, RGB* out) {
  const uint16_t STEP_MS = 4000;
  uint32_t k = t / STEP_MS;
  uint8_t f = 255 * smooth(smooth(stepFrac(t, STEP_MS)));   // hold each color, then fade
  RGB c = mix(PALETTE[k % NP], PALETTE[(k + 1) % NP], f);
  for (uint8_t i = 0; i < N; i++) out[i] = c;
}

void wipe(uint32_t t, RGB* out) {
  const uint16_t STEP_MS = 350;
  const uint8_t STEPS = N + 4;                  // paint 6 pixels, then hold for 4 steps
  uint32_t s = t / STEP_MS;
  uint32_t k = s / STEPS;
  uint8_t p = s % STEPS;                        // pixel being painted
  uint8_t f = 255 * stepFrac(t, STEP_MS);
  RGB now = PALETTE[k % NP], before = PALETTE[(k + NP - 1) % NP];
  for (uint8_t i = 0; i < N; i++)
    out[i] = i < p ? now : (i == p ? mix(before, now, f) : before);
}

uint8_t blLvl[N];
bool blOn[N];
uint32_t blNext[N];

void blinkers(uint32_t t, RGB* out) {
  for (uint8_t i = 0; i < N; i++) {
    if (reached(t, blNext[i])) {
      blOn[i] = !blOn[i];
      blNext[i] = t + (blOn[i] ? random(600, 2500) : random(250, 900));
    }
    int target = blOn[i] ? 255 : 0;
    blLvl[i] = approach(blLvl[i], target, 3);   // quick incandescent-style fade
    out[i] = scale(PALETTE[(i + 2) % NP], blLvl[i]);
  }
}

void aurora(uint32_t t, RGB* out) {
  const RGB AUR[] = {{0, 200, 60}, {0, 150, 150}, {0, 40, 255}, {110, 0, 255}};
  for (uint8_t i = 0; i < N; i++) {
    float u = 1.5 + 1.5 * wave(t, 9000 + i * 1300, i * 0.9);   // 0..3 along AUR
    if (u < 0) u = 0;
    uint8_t k = u >= 2 ? 2 : (uint8_t)u;
    RGB c = mix(AUR[k], AUR[k + 1], 255 * (u - k));
    out[i] = scale(c, 170 + 85 * wave(t, 3100 + i * 500, i * 2.3));
  }
}

void scanner(uint32_t t, RGB* out) {
  const uint16_t PERIOD = 2400;                 // there and back
  const uint16_t COLOR_MS = 6000;               // time to drift to the next color
  float x = stepFrac(t, PERIOD);
  float pos = (x < 0.5 ? x * 2 : 2 - x * 2) * (N - 1);
  uint32_t k = t / COLOR_MS;
  RGB c = mix(PALETTE[k % NP], PALETTE[(k + 1) % NP], 255 * stepFrac(t, COLOR_MS));
  for (uint8_t i = 0; i < N; i++) {
    float d = fabs(i - pos);
    float lv = d < 1.5 ? 1 - d / 1.5 : 0;
    out[i] = scale(c, 20 + 235 * lv);
  }
}

// One flickering flame: mostly steady with dips, plus occasional "gusts" (a burst of fast,
// deep flicker, as if from a draft). Tuned by eye on the real ornament.

uint8_t flicker(Flame &f, uint32_t t) {
  if (reached(t, f.next)) {                     // time for this flame's next flicker
    bool gust = !reached(t, f.gustEnd);
    if (!gust && random(100) < 2) {             // ~every 4 s per flame, at random
      f.gustEnd = t + random(400, 1500);
      gust = true;
    }
    if (gust) {
      f.tgt = random(30, 160);
      f.next = t + random(70, 150);
    } else {
      f.tgt = random(100) < 70 ? random(170, 256) : random(80, 170);
      f.next = t + random(120, 350);
    }
  }
  int d = (int)f.tgt - f.lvl;
  f.lvl = abs(d) < 2 ? f.tgt : f.lvl + d / 4;   // ease toward the target
  return f.lvl;
}

RGB flameColor(uint8_t lvl) {
  const RGB DEEP   = {255, 30, 0};              // red-orange at the bottom of a dip
  const RGB BRIGHT = {255, 110, 10};            // yellow-orange at full flame
  return scale(mix(DEEP, BRIGHT, lvl), lvl);
}

// Each house LED is its own candle, with its own timer and gusts.
Flame candles[4];

void candlelit(uint32_t t, RGB* out) {
  for (uint8_t i = 0; i < 4; i++) out[i] = flameColor(flicker(candles[i], t));
  out[4] = SNOW;                                // base: steady white
  out[5] = SNOW;
}

// ---------- scene patterns: pixels 0-3 light the house windows, 4 the snowman, 5 the Mickey head ----------

const RGB LAMPS[4] = {{255, 120, 30}, {255, 150, 60}, {255, 130, 40}, {255, 145, 55}};  // a different lamp tint per room
const RGB ICE = {170, 200, 255};     // snowman
const RGB TV  = {130, 160, 255};     // cool flickering TV light

// What each pixel lights (confirmed on the real ornament).
#define W_DOOR    0     // front door and porch window
#define W_LEFT    1     // left downstairs window
#define W_DORMER  2     // upstairs dormer
#define W_ATTIC   3     // round attic window under the wreath
#define SNOWMAN   4
#define MICKEY    5

// A window lit like a warm lamp, with a barely-there drift.
RGB lamp(uint8_t i, uint32_t t) {
  return scale(LAMPS[i], 225 + 30 * wave(t, 7000 + i * 1700, i * 2.1));
}

void cozy(uint32_t t, RGB* out) {
  for (uint8_t i = 0; i < 4; i++) out[i] = lamp(i, t);
  out[SNOWMAN] = ICE;
  out[MICKEY] = scale(RED, 150 + 105 * wave(t, 4000, 0));                     // slow red pulse
}

bool homeOn[4], homeTv[4], homeInit = false;
uint8_t homeLvl[4], tvLvl[4], tvTgt[4];
uint32_t homeNext, tvNext[4];

void someonesHome(uint32_t t, RGB* out) {
  if (!homeInit) {
    homeInit = true;
    homeOn[random(4)] = true;                   // start with one or two rooms lit
    homeOn[random(4)] = true;
    homeNext = t + 3000;
  }
  if (reached(t, homeNext)) {                   // someone moves: a light goes on or off
    uint8_t lit = 0;
    for (uint8_t i = 0; i < 4; i++) lit += homeOn[i];
    bool turnOn = lit <= 1 ? true : lit >= 3 ? false : random(2);   // keep 1-3 rooms lit
    uint8_t i;
    do { i = random(4); } while (homeOn[i] == turnOn);
    homeOn[i] = turnOn;
    if (turnOn) homeTv[i] = random(100) < 20;
    homeNext = t + random(2500, 7000);
  }
  for (uint8_t i = 0; i < 4; i++) {
    homeLvl[i] = approach(homeLvl[i], homeOn[i] ? 255 : 0, 6);       // lamp switching on/off
    RGB c = LAMPS[i];
    if (homeTv[i]) {
      if (reached(t, tvNext[i])) { tvTgt[i] = random(90, 256); tvNext[i] = t + random(80, 300); }
      tvLvl[i] = approach(tvLvl[i], tvTgt[i], 3);
      c = scale(TV, tvLvl[i]);
    }
    out[i] = scale(c, homeLvl[i]);
  }
  out[4] = ICE;
  out[5] = RED;
}

Flame hearth;

void fireplaceRoom(uint32_t t, RGB* out) {
  for (uint8_t i = 0; i < 4; i++) out[i] = lamp(i, t);
  out[W_LEFT] = flameColor(flicker(hearth, t));
  out[SNOWMAN] = ICE;
  out[MICKEY] = RED;
}

void wreathGlow(uint32_t t, RGB* out) {
  for (uint8_t i = 0; i < 4; i++) out[i] = lamp(i, t);
  float x = smooth(smooth(0.5 + 0.5 * wave(t, 8000, 0)));   // hold green, change over, hold red
  float dip = 0.45 + 0.55 * fabs(2 * x - 1);                // dim through the changeover, not via yellow
  out[W_ATTIC] = scale(mix(GREEN, RED, 255 * x), 255 * dip);
  out[SNOWMAN] = ICE;
  out[MICKEY] = RED;
}

uint8_t magicSp;

void snowmanMagic(uint32_t t, RGB* out) {
  const RGB FROST = {40, 110, 255};
  for (uint8_t i = 0; i < 4; i++) out[i] = lamp(i, t);
  RGB c = mix(FROST, ICE, 255 * (0.5 + 0.5 * wave(t, 2300, 0)));          // drift between blue and ice white
  uint8_t lv = 170 + 50 * wave(t, 900, 1.0) + 35 * wave(t, 370, 2.0);     // shimmer, 85..255
  if (random(1000) < 40) magicSp = 255;                                   // ~2 glints a second
  out[SNOWMAN] = mix(scale(c, lv), RGB{255, 255, 255}, magicSp);
  magicSp = (uint16_t)magicSp * 13 / 16;                                  // quick glint fade
  out[MICKEY] = RED;
}

const RGB PARTY[] = {RED, GREEN, BLUE, AMBER, {255, 0, 170}, {0, 200, 255}, {140, 0, 255}, {255, 190, 0}};
const uint8_t NPARTY = sizeof(PARTY) / sizeof(PARTY[0]);
uint8_t partyC[5];                             // colors for the 4 windows and the snowman
uint32_t partyBeat = 0xFFFFFFFF;

void mickeyParty(uint32_t t, RGB* out) {
  const uint16_t BEAT_MS = 500;                // 120 bpm
  uint32_t beat = t / BEAT_MS;
  if (beat != partyBeat) {                     // new beat: new colors
    partyBeat = beat;
    bool unison = beat % 8 == 0;               // every 8th beat all windows hit the same color
    uint8_t u = random(NPARTY);
    for (uint8_t i = 0; i < 5; i++) {
      uint8_t c;
      do { c = random(NPARTY); } while (c == partyC[i]);
      partyC[i] = unison ? u : c;
    }
  }
  float ph = (t % BEAT_MS) / (float)BEAT_MS;
  float env = (1 - ph) * (1 - ph);             // sharp hit, quick decay
  for (uint8_t i = 0; i < 4; i++) out[i] = scale(PARTY[partyC[i]], 50 + 205 * env);
  RGB sc = (beat % 2) ? PARTY[partyC[4]] : SNOW;   // snowman: white on the beat, a color on the off-beat
  out[SNOWMAN] = scale(sc, 40 + 215 * env);
  out[MICKEY] = scale(RED, 70 + 185 * env);
}

// Power-up intro, driven by e = ms since boot. Not in MODES: it plays once.
uint8_t ramp(uint32_t e, uint32_t start, uint16_t len) {   // 0 before start, eases to 255
  if (e < start) return 0;
  if (e >= start + len) return 255;
  return 255 * smooth((e - start) / (float)len);
}

void intro(uint32_t e, RGB* out) {
  for (uint8_t i = 0; i < 4; i++) out[i] = scale(LAMPS[i], ramp(e, 300 + i * 500, 400));  // windows, one by one
  out[4] = scale(ICE, ramp(e, 2500, 600));                                               // then the snowman
  out[5] = scale(RED, ramp(e, 3000, 600));                                               // then Mickey
}

typedef void (*Pattern)(uint32_t, RGB*);
const Pattern MODES[] = {classic, twinkle, chase, redGreen, candyCane,
                         fireside, snowfall, wash, wipe, blinkers, aurora, tinsel, scanner,
                         candlelit, cozy, someonesHome,
                         fireplaceRoom, wreathGlow, snowmanMagic, mickeyParty};
const uint8_t NMODES = sizeof(MODES) / sizeof(MODES[0]);

// ---------- main ----------

const uint8_t BRIGHT_LEVELS[] = {64, 128, 255};   // 25 / 50 / 100 %
const uint8_t SPEEDS[] = {50, 100, 150};          // animation speed, percent: slow / normal / fast
#define DEFAULT_BRIGHT    2
#define DEFAULT_SPEED     1

uint8_t setting;               // AUTO, or the locked pattern number
uint8_t brightIdx, speedIdx;
uint8_t cur;                   // pattern showing now
int8_t prev = -2;              // pattern fading out; -2 = the power-up intro, -1 = black
uint32_t bootTime;
uint32_t modeStart;            // real time (millis) the current pattern started
uint32_t fadeMs = FADE_MS;
uint32_t vt = 0;               // pattern clock: advances FRAME_MS per frame, and frames come
                               // faster or slower with the speed setting
uint32_t flashStart;           // blink overlay used to confirm button actions
uint8_t flashCount = 0;
RGB flashColor;
bool savePending = false;
uint32_t saveAt;

void startPattern(uint8_t next, uint32_t now, uint32_t fade) {
  prev = cur;
  cur = next;
  modeStart = now;
  fadeMs = fade;
}

void scheduleSave(uint32_t now) {
  savePending = true;
  saveAt = now + SAVE_DELAY_MS;
}

void flash(uint32_t now, uint8_t count, RGB color) {
  flashStart = now;
  flashCount = count;
  flashColor = color;
}

void nextPattern(uint32_t now) {
  uint8_t next = (cur + 1) % NMODES;
  setting = next;
  startPattern(next, now, SWITCH_FADE_MS);
  scheduleSave(now);
}

void cycleBrightness(uint32_t now) {
  brightIdx = (brightIdx + 1) % sizeof(BRIGHT_LEVELS);
  strip.setBrightness(BRIGHT_LEVELS[brightIdx]);
  scheduleSave(now);
}

void cycleSpeed(uint32_t now) {
  speedIdx = (speedIdx + 1) % sizeof(SPEEDS);
  flash(now, speedIdx + 1, AMBER);
  scheduleSave(now);
}

void autoMode(uint32_t now) {
  setting = AUTO;
  modeStart = now;             // current pattern gets a full turn before auto moves on
  flash(now, 2, SNOW);
  scheduleSave(now);
}

void pollButton(uint32_t now) {
  static bool raw = false, pressed = false, longDone = false;
  static uint32_t changedAt = 0, pressedAt = 0, releasedAt = 0;
  static uint8_t clicks = 0;
  bool r = digitalRead(BUTTON_PIN) == LOW;
  if (r != raw) { raw = r; changedAt = now; }
  if (now - changedAt >= DEBOUNCE_MS && raw != pressed) {
    pressed = raw;
    if (pressed) { pressedAt = now; longDone = false; }
    else if (!longDone) { clicks++; releasedAt = now; }
  }
  if (pressed && !longDone && now - pressedAt >= LONG_PRESS_MS) {
    longDone = true;                         // fires while still held, so the blink confirms it
    clicks = 0;
    autoMode(now);
  }
  if (!pressed && clicks && now - releasedAt >= MULTI_CLICK_MS) {
    if (clicks == 1)      nextPattern(now);
    else if (clicks == 2) cycleBrightness(now);
    else                  cycleSpeed(now);
    clicks = 0;
  }
}

// Reset into the Caterina bootloader the same way the core's 1200-baud touch does:
// leave the magic key where the bootloader looks for it, then let the watchdog reset us.
void enterBootloader() {
  const uint16_t MAGIC = 0x7777;
  bool newLufa = pgm_read_word(FLASHEND - 1) == 0xDCFB;      // newer bootloaders look at RAMEND-1
  volatile uint16_t* key = (volatile uint16_t*)(newLufa ? (RAMEND - 1) : 0x0800);
  *key = MAGIC;
  wdt_enable(WDTO_120MS);
  while (true) {}
}

bool buttonHeldAtBoot() {
  delay(5);                                   // let the pull-up settle
  uint32_t start = millis();
  while (millis() - start < BOOT_HOLD_MS)
    if (digitalRead(BUTTON_PIN) == HIGH) return false;
  return true;
}

void setup() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  if (buttonHeldAtBoot()) {
    strip.begin();
    strip.setBrightness(255);
    for (uint8_t i = 0; i < N; i++) strip.setPixelColor(i, 0, 0, 90);   // blue = update mode
    strip.show();                             // the LEDs hold this while the bootloader runs
    enterBootloader();
  }
  randomSeed(analogRead(A0));

  setting = EEPROM.read(EE_SETTING);
  if (setting != AUTO && setting >= NMODES) setting = AUTO;   // blank or stale value
  brightIdx = EEPROM.read(EE_BRIGHT);
  if (brightIdx >= sizeof(BRIGHT_LEVELS)) brightIdx = DEFAULT_BRIGHT;
  speedIdx = EEPROM.read(EE_SPEED);
  if (speedIdx >= sizeof(SPEEDS)) speedIdx = DEFAULT_SPEED;

  strip.begin();
  strip.setBrightness(BRIGHT_LEVELS[brightIdx]);
  strip.show();

  cur = (setting == AUTO) ? 0 : setting;
  bootTime = millis();
  modeStart = bootTime + INTRO_MS;            // the pattern takes over after the intro
}

void showFrame(RGB* b) {
  for (uint8_t i = 0; i < N; i++) strip.setPixelColor(i, b[i].r, b[i].g, b[i].b);
  strip.show();
}

void loop() {
  uint32_t now = millis();
  pollButton(now);

  if (savePending && reached(now, saveAt)) {
    EEPROM.update(EE_SETTING, setting);       // update() writes only if the value changed
    EEPROM.update(EE_BRIGHT, brightIdx);
    EEPROM.update(EE_SPEED, speedIdx);
    savePending = false;
  }

  static uint32_t last = 0;
  if (now - last < FRAME_MS * 100UL / SPEEDS[speedIdx]) return;
  last = now;
  vt += FRAME_MS;

  RGB a[N], b[N];
  if (!reached(now, modeStart)) {             // power-up intro still playing
    intro(now - bootTime, b);
    showFrame(b);
    return;
  }

  uint32_t inMode = now - modeStart;
  if (setting == AUTO && inMode >= MODE_MS) {
    startPattern((cur + 1) % NMODES, now, FADE_MS);
    inMode = 0;
  }

  MODES[cur](vt, b);
  if (inMode < fadeMs && prev != cur) {
    if (prev >= 0) MODES[prev](vt, a);
    else if (prev == -2) intro(now - bootTime, a);
    else for (uint8_t i = 0; i < N; i++) a[i] = {0, 0, 0};
    uint8_t f = inMode * 255 / fadeMs;
    for (uint8_t i = 0; i < N; i++) b[i] = mix(a[i], b[i], f);
  }

  uint32_t fl = now - flashStart;
  if (flashCount && fl < flashCount * 200UL) {   // blinks: 100 ms on, 100 ms off
    bool on = fl % 200 < 100;
    for (uint8_t i = 0; i < N; i++) b[i] = on ? flashColor : RGB{0, 0, 0};
  }

  showFrame(b);
}
