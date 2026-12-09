// Chain-order test for the Hallmark ornament LEDs (Pro Micro 5V/16MHz, board: Arduino Leonardo)
// Data: pin 3 -> 330 ohm -> RGB1 DIN (lower-left pad). Color order confirmed GRB.
//
// Lights one pixel at a time, each in its own color, then all six together.
// Note which physical LED lights for each step. Serial labels at 115200.
//   Pixel 1 red, 2 green, 3 blue, 4 yellow, 5 cyan, 6 magenta.

#include <Adafruit_NeoPixel.h>

#define PIN    3
#define N      6
#define LEVEL  40    // low on purpose during testing

Adafruit_NeoPixel strip(N, PIN, NEO_GRB + NEO_KHZ800);

const uint8_t COLORS[N][3] = {
  {LEVEL, 0, 0},      // 1 red
  {0, LEVEL, 0},      // 2 green
  {0, 0, LEVEL},      // 3 blue
  {LEVEL, LEVEL, 0},  // 4 yellow
  {0, LEVEL, LEVEL},  // 5 cyan
  {LEVEL, 0, LEVEL},  // 6 magenta
};
const char* const NAMES[N] = {"red", "green", "blue", "yellow", "cyan", "magenta"};

void setPix(uint8_t i) { strip.setPixelColor(i, COLORS[i][0], COLORS[i][1], COLORS[i][2]); }

void setup() {
  Serial.begin(115200);
  unsigned long t = millis();
  while (!Serial && millis() - t < 3000) {}   // test only: wait up to 3 s for Serial Monitor
  strip.begin();
  strip.show();
  Serial.println(F("Chain order test. Note which LED lights for each pixel."));
}

void loop() {
  for (uint8_t i = 0; i < N; i++) {
    strip.clear();
    setPix(i);
    strip.show();
    Serial.print(F("Pixel ")); Serial.print(i + 1);
    Serial.print(F(" only (")); Serial.print(NAMES[i]); Serial.println(F(")"));
    delay(3000);
  }
  Serial.println(F("All six together"));
  for (uint8_t i = 0; i < N; i++) setPix(i);
  strip.show();
  delay(6000);
  Serial.println(F("Off"));
  strip.clear(); strip.show();
  delay(1500);
}
