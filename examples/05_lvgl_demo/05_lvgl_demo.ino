// 05_lvgl_demo.ino — Drop-in LVGL 9 (or LVGL 8) integration example using adapters/jc3636_lvgl.h.
// Install the `lvgl` library in Arduino IDE or PlatformIO to build this example.
#include <Arduino.h>
#include <lvgl.h>
#include <JC3636W518.h>
#include <adapters/jc3636_lvgl.h>

jc3636::Display display;
jc3636::Touch touch;

// 16-row internal DMA draw buffer (11.5 KB) — fits cleanly in ESP32-S3 internal SRAM.
static uint16_t *lv_buf = nullptr;

void setup() {
  Serial.begin(115200);
  delay(200);

  display.begin();
  touch.attachDisplay(&display);
  touch.begin();

  lv_init();
  const size_t buf_bytes = jc3636::Display::WIDTH * 16 * sizeof(uint16_t);
  lv_buf = static_cast<uint16_t *>(heap_caps_aligned_alloc(16, buf_bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));

#if LVGL_VERSION_MAJOR >= 9
  lv_display_t *disp = lv_display_create(jc3636::Display::WIDTH, jc3636::Display::HEIGHT);
  lv_display_set_user_data(disp, &display);
  lv_display_set_flush_cb(disp, jc3636::lvgl9FlushCb);
  lv_display_set_buffers(disp, lv_buf, nullptr, buf_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);

  lv_indev_t *indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_user_data(indev, &touch);
  lv_indev_set_read_cb(indev, jc3636::lvgl9TouchCb);
#else
  static lv_disp_draw_buf_t draw_buf;
  lv_disp_draw_buf_init(&draw_buf, lv_buf, nullptr, jc3636::Display::WIDTH * 16);

  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = jc3636::Display::WIDTH;
  disp_drv.ver_res = jc3636::Display::HEIGHT;
  disp_drv.flush_cb = jc3636::lvgl8FlushCb;
  disp_drv.draw_buf = &draw_buf;
  disp_drv.user_data = &display;
  lv_disp_drv_register(&disp_drv);

  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = jc3636::lvgl8TouchCb;
  indev_drv.user_data = &touch;
  lv_indev_drv_register(&indev_drv);
#endif

  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x101216), 0);

  lv_obj_t *label = lv_label_create(scr);
  lv_label_set_text(label, "JC3636W518\nST77916 QSPI + CST816S");
  lv_obj_set_style_text_color(label, lv_color_hex(0xFFF8EE), 0);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(label);
}

void loop() {
  lv_timer_handler();
  delay(5);
}
