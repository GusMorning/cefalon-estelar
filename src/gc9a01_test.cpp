#include <Arduino.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>

// GC9A01A circular TFT, software SPI, 240 x 240.
// Wiring: CS=PA8, DC=PA7, MOSI/SDA=PA4, SCK/SCL=PA5, RST=PA15.
Adafruit_GC9A01A tft(PA8, PA7, PA4, PA5, PA15);

namespace {
constexpr int16_t kCenter = 120;
constexpr uint16_t kBackground = 0x0861; // deep blue-gray
constexpr uint16_t kPanel = 0x10A3;
constexpr uint16_t kWhite = 0xFFFF;
constexpr uint16_t kMuted = 0x9CF3;
const uint16_t kAccentColors[] = {0xF800, 0x07E0, 0x001F}; // red, green, blue
int16_t gMarkerX = -1;
int16_t gMarkerY = -1;
int16_t gBarWidth = 0;

void drawStaticDial() {
  tft.fillScreen(kBackground);
  tft.fillCircle(kCenter, kCenter, 111, 0x0000);
  tft.drawCircle(kCenter, kCenter, 111, 0x39E7);
  tft.drawCircle(kCenter, kCenter, 105, 0x2124);
  tft.fillCircle(kCenter, kCenter, 91, kPanel);

  // Fixed face: draw once; the loop only updates small regions over SPI.
  for (uint8_t i = 0; i < 60; ++i) {
    const float angle = (-150.0f + (i * 5.0f)) * 0.0174532925f;
    const int16_t x0 = kCenter + (int16_t)(99 * cosf(angle));
    const int16_t y0 = kCenter + (int16_t)(99 * sinf(angle));
    const int16_t x1 = kCenter + (int16_t)((i % 5 == 0 ? 107 : 103) * cosf(angle));
    const int16_t y1 = kCenter + (int16_t)((i % 5 == 0 ? 107 : 103) * sinf(angle));
    tft.drawLine(x0, y0, x1, y1, 0x4208);
  }

  tft.setTextColor(kMuted);
  tft.setTextSize(1);
  tft.setCursor(66, 48);
  tft.print("ALTO VERDE  /  TFT TEST");

  tft.setTextColor(kWhite);
  tft.setTextSize(2);
  tft.setCursor(82, 74);
  tft.print("EMBALSE");

  tft.setTextColor(kWhite);
  tft.setTextSize(5);
  tft.setCursor(58, 105);
  tft.print("00");
  tft.setTextSize(2);
  tft.print("%");

  tft.drawRoundRect(57, 158, 126, 9, 4, 0x4208);

  tft.setTextColor(kWhite);
  tft.setTextSize(1);
  tft.setCursor(76, 179);
  tft.print("SENSOR RAK-01");
  tft.setTextColor(kMuted);
  tft.setCursor(68, 195);
  tft.print("SPI SOFTWARE  |  PA4/PA5");
  tft.drawFastHLine(74, 214, 92, 0x4208);
}

void drawDynamicDial(uint16_t accent, uint8_t level, uint8_t seconds) {
  // Color arc over the fixed gray ticks.
  for (uint8_t i = 0; i < (uint8_t)(level / 2); ++i) {
    const float angle = (-150.0f + (i * 5.0f)) * 0.0174532925f;
    const int16_t x0 = kCenter + (int16_t)(99 * cosf(angle));
    const int16_t y0 = kCenter + (int16_t)(99 * sinf(angle));
    const int16_t radius = (i % 5 == 0) ? 107 : 103;
    const int16_t x1 = kCenter + (int16_t)(radius * cosf(angle));
    const int16_t y1 = kCenter + (int16_t)(radius * sinf(angle));
    tft.drawLine(x0, y0, x1, y1, accent);
  }

  // Clear only the old marker and move it around the inner ring.
  if (gMarkerX >= 0) tft.fillCircle(gMarkerX, gMarkerY, 4, kPanel);
  const float markerAngle = (-90.0f + seconds * 6.0f) * 0.0174532925f;
  gMarkerX = kCenter + (int16_t)(83 * cosf(markerAngle));
  gMarkerY = kCenter + (int16_t)(83 * sinf(markerAngle));
  tft.fillCircle(gMarkerX, gMarkerY, 4, accent);

  // Text background mode replaces old digits without clearing the whole face.
  tft.setTextColor(accent, kPanel);
  tft.setTextSize(5);
  tft.setCursor(58, 105);
  tft.print(level);
  tft.setTextSize(2);
  tft.setCursor(118, 126);
  tft.print("%");

  const int16_t newBarWidth = (int16_t)(122 * level / 100);
  if (newBarWidth > gBarWidth) {
    tft.fillRect(59 + gBarWidth, 160, newBarWidth - gBarWidth, 5, accent);
  } else if (newBarWidth < gBarWidth) {
    tft.fillRect(59 + newBarWidth, 160, gBarWidth - newBarWidth, 5, kPanel);
  }
  gBarWidth = newBarWidth;
  tft.drawFastHLine(74, 214, 92, accent);
}
} // namespace

void setup() {
  Serial.begin(115200, RAK_AT_MODE);
  delay(400);
  Serial.println("GC9A01A circular TFT | software SPI");
  Serial.println("CS PA8, DC PA7, MOSI PA4, SCK PA5, RST PA15");
  tft.begin();
  tft.setRotation(0);
  drawStaticDial();
  drawDynamicDial(kAccentColors[0], 64, 0);
}

void loop() {
  static uint32_t lastFrame = 0;
  static uint8_t seconds = 0;
  const uint32_t now = millis();
  if ((uint32_t)(now - lastFrame) >= 1000UL) {
    lastFrame = now;
    ++seconds;
    const uint8_t colorIndex = seconds % 3;
    const uint8_t level = 64 + (seconds % 9);
    drawDynamicDial(kAccentColors[colorIndex], level, seconds);
    Serial.printf("TFT frame %u | nivel demo %u%%\r\n", seconds, level);
  }
}
