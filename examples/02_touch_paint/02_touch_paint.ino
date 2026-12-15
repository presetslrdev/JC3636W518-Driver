// 02_touch_paint.ino — Interactive finger painting + CST816S fling velocity test.
// Demonstrates anti-sleep (0xFE=0xFF), immediate release detection, and 10 ms decimated velocity.
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;
jc3636::Touch touch;

static bool was_down = false;
static int last_x = -1, last_y = -1;
static uint8_t hue_step = 0;

// Draw a continuous stroke between two touch samples so fast swipes have zero gaps.
static void drawStroke(int x0, int y0, int x1, int y1, uint16_t col, int radius) {
  const int dx = x1 - x0;
  const int dy = y1 - y0;
  const int dist = max(abs(dx), abs(dy));
  const int step = max(1, radius - 1);
  if (dist <= step) {
    display.drawDot(x1, y1, col, radius);
    return;
  }
  const int n = (dist + step - 1) / step;
  for (int i = 1; i <= n; ++i) {
    const int x = x0 + (dx * i) / n;
    const int y = y0 + (dy * i) / n;
    display.drawDot(x, y, col, radius);
  }
}

// Non-blocking Serial log: never stall ESP32-S3 USB HWCDC when no Serial Monitor is open.
#define logNonBlocking(...)                                  \
  do {                                                       \
    if (Serial && Serial.availableForWrite() >= 64) {        \
      Serial.printf(__VA_ARGS__);                            \
    }                                                        \
  } while (0)

void setup() {
  Serial.begin(115200);
  delay(200);

  display.begin();
  display.fillScreen(jc3636::color::BLACK);

  touch.attachDisplay(&display);  // Automatically tracks display.setRotation()
  if (!touch.begin()) {
    logNonBlocking("CST816S touch init failed!\n");
  } else {
    logNonBlocking("Touch ready! Paint on the screen; press BOOT (GPIO0) to clear.\n");
  }
  pinMode(JC3636_PIN_BOOT, INPUT_PULLUP);
}

void loop() {
  if (digitalRead(JC3636_PIN_BOOT) == LOW) {
    display.fillScreen(jc3636::color::BLACK);
    delay(250);
  }

  jc3636::TouchPoint pt;
  if (touch.read(pt)) {
    if (!was_down) {
      was_down = true;
      last_x = -1;
      last_y = -1;
      hue_step = (hue_step + 47) & 0xFF;
      logNonBlocking("DOWN (%d, %d)\n", pt.x, pt.y);
    }
    if (pt.x != last_x || pt.y != last_y) {
      const uint16_t col = jc3636::rgb565(hue_step, 255 - hue_step, 220);
      if (last_x >= 0) {
        drawStroke(last_x, last_y, pt.x, pt.y, col, 5);
      } else {
        display.drawDot(pt.x, pt.y, col, 5);
      }
      last_x = pt.x;
      last_y = pt.y;
    }
  } else if (was_down) {
    was_down = false;
    float vx = 0, vy = 0;
    if (touch.getVelocity(vx, vy)) {
      logNonBlocking("UP   fling velocity: vx=%.0f px/s, vy=%.0f px/s\n", vx, vy);
    } else {
      logNonBlocking("UP   (tap)\n");
    }
  }
  delay(2);
}
