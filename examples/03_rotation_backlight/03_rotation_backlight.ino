// 03_rotation_backlight.ino — Live 0°/180° rotation, gap=2 probe, and PWM backlight control via Serial.
// Serial commands:
//   r 0 | r 2      — set rotation (0 = upright, 2 = 180 deg flipped with auto gap=2)
//   g <x> <y>      — override RAM window gap manually (e.g. "g 0 0" vs "g 0 2" at 180 deg)
//   b <0..255>     — set LEDC PWM backlight brightness
//   p 0 | p 1      — display power off / on
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;
jc3636::Touch touch;

void setup() {
  Serial.begin(115200);
  delay(200);

  display.begin();
  touch.attachDisplay(&display);
  touch.begin();
  display.drawCalibrationPattern();

  Serial.println("Commands: 'r 0' / 'r 2', 'g <x> <y>', 'b <0..255>', 'p 0|1'");
}

void loop() {
  // Draw yellow dots under finger so you can verify touch tracks 180 deg rotation too.
  jc3636::TouchPoint pt;
  if (touch.read(pt)) {
    display.drawDot(pt.x, pt.y, jc3636::color::YELLOW, 4);
  }

  if (!Serial.available()) {
    delay(10);
    return;
  }

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.startsWith("r ")) {
    const int rot = line.substring(2).toInt();
    display.setRotation((uint8_t)rot);
    int gx = 0, gy = 0;
    display.getGap(gx, gy);
    display.drawCalibrationPattern();
    Serial.printf("Rotation=%d (gap=%d,%d)\n", display.rotation(), gx, gy);
  } else if (line.startsWith("g ")) {
    int gx = 0, gy = 0;
    sscanf(line.c_str() + 2, "%d %d", &gx, &gy);
    display.setGap(gx, gy);
    display.drawCalibrationPattern();
    Serial.printf("Gap set to (%d, %d)\n", gx, gy);
  } else if (line.startsWith("b ")) {
    const int br = constrain(line.substring(2).toInt(), 0, 255);
    display.setBrightness((uint8_t)br);
    Serial.printf("Brightness=%d\n", display.brightness());
  } else if (line.startsWith("p ")) {
    const bool on = line.substring(2).toInt() != 0;
    display.setPower(on);
    Serial.printf("Power=%s\n", on ? "ON" : "OFF");
  }
}
