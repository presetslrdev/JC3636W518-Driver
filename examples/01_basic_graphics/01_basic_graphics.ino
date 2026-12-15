// 01_basic_graphics.ino — Color fills, radial gradient, and 0°/180° bezel & gap=2 verification.
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;

static void drawRadialGradient() {
  const int rows = display.bandRows();
  for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
    const int h = min(rows, jc3636::Display::HEIGHT - y);
    uint16_t *buf = display.acquireBuffer();
    for (int r = 0; r < h; ++r) {
      const int dy = (y + r) - 180;
      for (int x = 0; x < jc3636::Display::WIDTH; ++x) {
        const int dx = x - 180;
        const int dist = (int)sqrtf((float)(dx * dx + dy * dy));
        if (dist > 180) {
          buf[r * jc3636::Display::WIDTH + x] = jc3636::color::BLACK;
        } else {
          const uint8_t red   = (uint8_t)max(0, 255 - dist * 255 / 180);
          const uint8_t green = (uint8_t)(dist * 200 / 180);
          const uint8_t blue  = (uint8_t)(80 + dist * 175 / 180);
          buf[r * jc3636::Display::WIDTH + x] = jc3636::rgb565(red, green, blue);
        }
      }
    }
    display.sendBuffer(0, y, jc3636::Display::WIDTH, h);
  }
  display.waitIdle();
}

void setup() {
  Serial.begin(115200);
  delay(200);

  jc3636::DisplayConfig cfg;
  cfg.brightness = 220;
  cfg.rotation = 0;  // Upright
  if (!display.begin(cfg)) {
    Serial.println("Display init failed!");
    return;
  }
  Serial.println("JC3636W518 Display ready (360x360 ST77916 QSPI)");
}

void loop() {
  // 1. Verify RGB565 big-endian byte order (yellow must look yellow, not pink).
  display.fillScreen(jc3636::color::RED);    delay(600);
  display.fillScreen(jc3636::color::GREEN);  delay(600);
  display.fillScreen(jc3636::color::BLUE);   delay(600);
  display.fillScreen(jc3636::color::YELLOW); delay(600);

  // 2. Smooth radial gradient streamed via async internal-DMA band buffers.
  drawRadialGradient();
  delay(1500);

  // 3. Calibration pattern at 0 deg and 180 deg (automatic 2 px RAM gap compensation).
  display.setRotation(0);
  display.drawCalibrationPattern();
  delay(1500);

  display.setRotation(2);  // 180 deg — notice zero stale 2 px stripe at the bezel edge!
  display.drawCalibrationPattern();
  delay(1500);

  display.setRotation(0);
}
