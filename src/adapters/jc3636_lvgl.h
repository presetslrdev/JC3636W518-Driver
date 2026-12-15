// adapters/jc3636_lvgl.h — Header-only LVGL 8 & LVGL 9 glue for JC3636W518-Driver.
// Include <lvgl.h> before including this file.
#pragma once

#include "../JC3636W518.h"

#if defined(LVGL_VERSION_MAJOR)

namespace jc3636 {

#if LVGL_VERSION_MAJOR >= 9

inline void lvgl9FlushCb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
  auto *lcd = static_cast<Display *>(lv_display_get_user_data(disp));
  const int w = area->x2 - area->x1 + 1;
  const int h = area->y2 - area->y1 + 1;
  // ST77916 requires big-endian RGB565; swap in-place if LVGL rendered little-endian RGB565.
  lv_draw_sw_rgb565_swap(px_map, (uint32_t)(w * h));
  lcd->pushRect(area->x1, area->y1, w, h, reinterpret_cast<const uint16_t *>(px_map), true);
  lv_display_flush_ready(disp);
}

inline void lvgl9TouchCb(lv_indev_t *indev, lv_indev_data_t *data) {
  auto *tp = static_cast<Touch *>(lv_indev_get_user_data(indev));
  TouchPoint pt;
  if (tp->read(pt)) {
    data->state = LV_INDEV_STATE_PRESSED;
    data->point.x = pt.x;
    data->point.y = pt.y;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

#else  // LVGL 8.x

inline void lvgl8FlushCb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
  auto *lcd = static_cast<Display *>(drv->user_data);
  const int w = area->x2 - area->x1 + 1;
  const int h = area->y2 - area->y1 + 1;
  // Set LV_COLOR_16_SWAP 1 in lv_conf.h for zero-copy big-endian RGB565.
  lcd->pushRect(area->x1, area->y1, w, h, reinterpret_cast<const uint16_t *>(color_p), true);
  lv_disp_flush_ready(drv);
}

inline void lvgl8TouchCb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
  auto *tp = static_cast<Touch *>(drv->user_data);
  TouchPoint pt;
  if (tp->read(pt)) {
    data->state = LV_INDEV_STATE_PR;
    data->point.x = pt.x;
    data->point.y = pt.y;
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
}

#endif

}  // namespace jc3636

#endif  // LVGL_VERSION_MAJOR
