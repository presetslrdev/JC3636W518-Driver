// 02_touch_paint.ino — Interactive finger painting + CST816S fling velocity test.
// Demonstrates anti-sleep (0xFE=0xFF), immediate release detection, and 10 ms decimated velocity.
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;
jc3636::Touch touch;

static bool was_down = false;
static uint8_t hue_step = 0;

void setup() {
  Serial.begin(115200);
  delay(200);

  display.begin();
  display.fillScreen(jc3636::color::BLACK);

  touch.attachDisplay(&display);  // Automatically tracks display.setRotation()
  if (!touch.begin()) {
    Serial.println("CST816S touch init failed!");
  } else {
    Serial.println("Touch ready! Paint on the screen; double-tap BOOT (GPIO0) to clear.");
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
      hue_step = (hue_step + 47) & 0xFF;
      Serial.printf("DOWN (%d, %d)\n", pt.x, pt.y);
    }
    const uint16_t col = jc3636::rgb565(hue_step, 255 - hue_step, 220);
    display.drawDot(pt.x, pt.y, col, 5);
  } else if (was_down) {
    was_down = false;
    float vx = 0, vy = 0;
    if (touch.getVelocity(vx, vy)) {
      Serial.printf("UP   fling velocity: vx=%.0f px/s, vy=%.0f px/s\n", vx, vy);
    } else {
      Serial.println("UP   (tap)");
    }
  }
  delay(4);
}
