// Color-order test for the Hallmark ornament LEDs (Pro Micro 5V/16MHz, board: Arduino Leonardo)
// Data: pin 3 -> 330 ohm -> RGB1 DIN (lower-left pad). Grounds must be shared.
//
// NEO_RGB makes the library send bytes in exactly the order passed to setPixelColor,
// so each step lights ONE byte position on the wire. Note the color you see for each step.

#include <Adafruit_NeoPixel.h>

#define PIN    3
#define N      6     // 4 on the main board + 2 in the base
#define LEVEL  40    // low on purpose: keeps current small during testing

Adafruit_NeoPixel strip(N, PIN, NEO_RGB + NEO_KHZ800);

void fill3(uint8_t b1, uint8_t b2, uint8_t b3) {
  for (uint8_t i = 0; i < N; i++) strip.setPixelColor(i, b1, b2, b3);
  strip.show();
}

void setup() {
  Serial.begin(115200);
  unsigned long t = millis();
  while (!Serial && millis() - t < 3000) {}   // wait up to 3 s for Serial Monitor
  strip.begin();
  strip.show();                               // all off
  Serial.println(F("Color order test. Note the color shown for each byte."));
}

void loop() {
  Serial.println(F("Byte 1 only"));  fill3(LEVEL, 0, 0);  delay(3000);
  Serial.println(F("Byte 2 only"));  fill3(0, LEVEL, 0);  delay(3000);
  Serial.println(F("Byte 3 only"));  fill3(0, 0, LEVEL);  delay(3000);
  Serial.println(F("Off"));          fill3(0, 0, 0);      delay(1500);
}
