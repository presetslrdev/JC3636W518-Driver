// jc3636_touch.h — CST816S touch driver on ESP-IDF i2c_master for GUITION JC3636W518.
#pragma once

#include <cstddef>
#include <cstdint>

#include "jc3636_pins.h"

struct i2c_master_dev_t;

namespace jc3636 {

class Display;

struct TouchSample {
  int16_t x = 0;
  int16_t y = 0;
  uint32_t t_us = 0;
};

struct TouchPoint {
  bool pressed = false;
  int16_t x = 0;
  int16_t y = 0;
  uint32_t t_us = 0;
};

struct TouchConfig {
  uint32_t i2c_hz = 400000;          // 400 kHz fast-mode I2C
  uint16_t poll_ms = 3;              // Background poll interval (catches lift-off immediately)
  uint32_t history_every_us = 10000; // Decimate velocity history to 10 ms (spans 80 ms across 8 samples)
  uint32_t release_timeout_us = 80000;
  bool disable_auto_sleep = true;    // Write 0xFE = 0xFF so CST816S never sleeps mid-interaction
  int task_core = 0;                 // FreeRTOS core for touch polling task
  int task_priority = 12;
};

class Touch {
 public:
  static constexpr int HISTORY_SIZE = 8;

  bool begin(const TouchConfig &cfg = {});
  bool ready() const { return tp_ != nullptr; }

  // Bind a Display instance so touch coordinates automatically follow display.rotation().
  void attachDisplay(const Display *disp) { disp_ = disp; }
  // Or set manual rotation (0..3) when no Display is attached.
  void setRotation(uint8_t rot) { rot_ = rot & 3; }

  void setEnabled(bool en) { enabled_ = en; }
  bool isEnabled() const { return enabled_; }

  // Read the latest touch state (thread-safe, non-blocking).
  bool read(TouchPoint &out) const;

  // Copy up to max_count most-recent decimated samples (newest first). Returns count copied.
  int getSamples(TouchSample *out, int max_count) const;

  // Estimate finger velocity (px/s) across the decimated sample window. Returns true if >= 2 samples.
  bool getVelocity(float &vx_px_s, float &vy_px_s) const;

  // Request an immediate poll cycle.
  void kick() { kick_ = true; }

  // ---------- Shared I2C0 bus helpers (thread-safe with touch task) ----------
  i2c_master_dev_t *addI2CDevice(uint8_t addr, uint32_t hz = 400000);
  bool i2cWriteReg(i2c_master_dev_t *dev, uint8_t reg, uint8_t val);
  bool i2cReadReg(i2c_master_dev_t *dev, uint8_t reg, uint8_t *buf, size_t len);

 private:
  void pollLoop();
  void clearHistory();
  bool readRegs(uint8_t reg, uint8_t *out, size_t n);
  uint8_t effectiveRotation() const;
  static void taskEntry(void *arg);

  TouchConfig cfg_;
  const Display *disp_ = nullptr;
  void *bus_ = nullptr;      // i2c_master_bus_handle_t
  i2c_master_dev_t *tp_ = nullptr;
  void *bus_mux_ = nullptr;  // SemaphoreHandle_t
  volatile bool enabled_ = true;
  volatile bool kick_ = false;
  uint8_t rot_ = 0;

  TouchSample hist_[HISTORY_SIZE] = {};
  int hist_n_ = 0;
  int hist_head_ = 0;
  uint32_t hist_at_ = 0;
  TouchPoint live_ = {};
};

}  // namespace jc3636
