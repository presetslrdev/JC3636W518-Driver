// jc3636_touch.cpp — CST816S touch driver on ESP-IDF i2c_master for GUITION JC3636W518.
#include "jc3636_touch.h"

#include "jc3636_display.h"

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <algorithm>

namespace jc3636 {

namespace {
portMUX_TYPE g_hist_mux = portMUX_INITIALIZER_UNLOCKED;
}  // namespace

uint8_t Touch::effectiveRotation() const {
  return disp_ ? disp_->rotation() : rot_;
}

bool Touch::readRegs(uint8_t reg, uint8_t *out, size_t n) {
  if (!tp_) return false;
  auto mux = static_cast<SemaphoreHandle_t>(bus_mux_);
  if (mux) xSemaphoreTake(mux, portMAX_DELAY);
  const bool ok = i2c_master_transmit_receive(tp_, &reg, 1, out, n, 20) == ESP_OK;
  if (mux) xSemaphoreGive(mux);
  return ok;
}

void Touch::clearHistory() {
  portENTER_CRITICAL(&g_hist_mux);
  hist_n_ = 0;
  live_.pressed = false;
  portEXIT_CRITICAL(&g_hist_mux);
}

bool Touch::read(TouchPoint &out) const {
  portENTER_CRITICAL(&g_hist_mux);
  out = live_;
  portEXIT_CRITICAL(&g_hist_mux);
  return out.pressed;
}

int Touch::getSamples(TouchSample *out, int max_count) const {
  if (!out || max_count <= 0) return 0;
  portENTER_CRITICAL(&g_hist_mux);
  const int n = std::min(max_count, hist_n_);
  for (int i = 0; i < n; ++i) {
    out[i] = hist_[(hist_head_ - i + HISTORY_SIZE) % HISTORY_SIZE];
  }
  portEXIT_CRITICAL(&g_hist_mux);
  return n;
}

bool Touch::getVelocity(float &vx_px_s, float &vy_px_s) const {
  TouchSample s[HISTORY_SIZE];
  const int n = getSamples(s, HISTORY_SIZE);
  if (n < 2) {
    vx_px_s = 0.0f;
    vy_px_s = 0.0f;
    return false;
  }
  const uint32_t dt_us = s[0].t_us - s[n - 1].t_us;
  if (dt_us < 1000) {
    vx_px_s = 0.0f;
    vy_px_s = 0.0f;
    return false;
  }
  const float dt_s = dt_us * 1e-6f;
  vx_px_s = (s[0].x - s[n - 1].x) / dt_s;
  vy_px_s = (s[0].y - s[n - 1].y) / dt_s;
  return true;
}

i2c_master_dev_t *Touch::addI2CDevice(uint8_t addr, uint32_t hz) {
  if (!bus_) return nullptr;
  auto b = static_cast<i2c_master_bus_handle_t>(bus_);
  auto mux = static_cast<SemaphoreHandle_t>(bus_mux_);
  if (mux) xSemaphoreTake(mux, portMAX_DELAY);
  const esp_err_t probe = i2c_master_probe(b, addr, 50);
  if (mux) xSemaphoreGive(mux);
  if (probe != ESP_OK) return nullptr;

  i2c_device_config_t cfg = {};
  cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  cfg.device_address = addr;
  cfg.scl_speed_hz = hz ? hz : 400000;
  i2c_master_dev_handle_t dev = nullptr;
  if (i2c_master_bus_add_device(b, &cfg, &dev) != ESP_OK) return nullptr;
  return dev;
}

bool Touch::i2cWriteReg(i2c_master_dev_t *dev, uint8_t reg, uint8_t val) {
  if (!dev) return false;
  const uint8_t buf[2] = {reg, val};
  auto mux = static_cast<SemaphoreHandle_t>(bus_mux_);
  if (mux) xSemaphoreTake(mux, portMAX_DELAY);
  const bool ok = i2c_master_transmit(dev, buf, 2, 20) == ESP_OK;
  if (mux) xSemaphoreGive(mux);
  return ok;
}

bool Touch::i2cReadReg(i2c_master_dev_t *dev, uint8_t reg, uint8_t *buf, size_t len) {
  if (!dev || !buf || len == 0) return false;
  auto mux = static_cast<SemaphoreHandle_t>(bus_mux_);
  if (mux) xSemaphoreTake(mux, portMAX_DELAY);
  const bool ok = i2c_master_transmit_receive(dev, &reg, 1, buf, len, 20) == ESP_OK;
  if (mux) xSemaphoreGive(mux);
  return ok;
}

void Touch::taskEntry(void *arg) {
  static_cast<Touch *>(arg)->pollLoop();
}

void Touch::pollLoop() {
  uint32_t last_ok_us = 0;
  for (;;) {
    if (!kick_) vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(cfg_.poll_ms)));
    kick_ = false;

    if (!tp_ || !enabled_) {
      if (hist_n_ || live_.pressed) clearHistory();
      vTaskDelay(pdMS_TO_TICKS(enabled_ ? 50 : 20));
      continue;
    }

    // CST816S registers 0x01..0x06: gesture, finger count, 12-bit X and Y (big-endian, 4 MSBs in low nibble).
    uint8_t p[6];
    const uint32_t now_us = (uint32_t)esp_timer_get_time();
    if (!readRegs(0x01, p, sizeof(p))) {
      if ((hist_n_ || live_.pressed) && (uint32_t)(now_us - last_ok_us) > cfg_.release_timeout_us) {
        clearHistory();
      }
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }

    const int fingers = p[1] & 0x0F;
    if (fingers < 1) {
      // Mark released immediately, but keep hist_ intact so getVelocity() can be read on lift-off.
      if (live_.pressed) {
        portENTER_CRITICAL(&g_hist_mux);
        live_.pressed = false;
        portEXIT_CRITICAL(&g_hist_mux);
      }
      continue;
    }

    int raw_x = ((p[2] & 0x0F) << 8) | p[3];
    int raw_y = ((p[4] & 0x0F) << 8) | p[5];
    // Discard uninitialized/garbage readings (e.g. 0x0FFF), but clamp mild edge overshoot (>=360) to panel bounds.
    if (raw_x > 511 || raw_y > 511) continue;
    if (raw_x >= JC3636_WIDTH) raw_x = JC3636_WIDTH - 1;
    if (raw_y >= JC3636_HEIGHT) raw_y = JC3636_HEIGHT - 1;

    // Inverse transform from physical panel coordinates into rotated display coordinates.
    int x = raw_x, y = raw_y;
    switch (effectiveRotation()) {
      case 1: x = raw_y; y = JC3636_WIDTH - 1 - raw_x; break;
      case 2: x = JC3636_WIDTH - 1 - raw_x; y = JC3636_HEIGHT - 1 - raw_y; break;
      case 3: x = JC3636_HEIGHT - 1 - raw_y; y = raw_x; break;
      default: break;
    }

    last_ok_us = now_us;
    const TouchSample sample = {(int16_t)x, (int16_t)y, now_us};

    portENTER_CRITICAL(&g_hist_mux);
    if (!live_.pressed) {
      // New stroke started: reset previous stroke's velocity history.
      hist_n_ = 0;
    }
    live_.pressed = true;
    live_.x = sample.x;
    live_.y = sample.y;
    live_.t_us = now_us;
    if (!hist_n_ || (uint32_t)(now_us - hist_at_) >= cfg_.history_every_us) {
      hist_at_ = now_us;
      hist_head_ = (hist_head_ + 1) % HISTORY_SIZE;
      hist_[hist_head_] = sample;
      if (hist_n_ < HISTORY_SIZE) hist_n_++;
    }
    portEXIT_CRITICAL(&g_hist_mux);
  }
}

bool Touch::begin(const TouchConfig &cfg) {
  if (tp_) return true;
  cfg_ = cfg;
  bus_mux_ = xSemaphoreCreateMutex();
  if (!bus_mux_) return false;

  i2c_master_bus_config_t bcfg = {};
  bcfg.i2c_port = I2C_NUM_0;
  bcfg.sda_io_num = (gpio_num_t)JC3636_PIN_TP_SDA;
  bcfg.scl_io_num = (gpio_num_t)JC3636_PIN_TP_SCL;
  bcfg.clk_source = I2C_CLK_SRC_DEFAULT;
  bcfg.glitch_ignore_cnt = 7;
  bcfg.flags.enable_internal_pullup = true;

  i2c_master_bus_handle_t bus_handle = nullptr;
  if (i2c_new_master_bus(&bcfg, &bus_handle) != ESP_OK) return false;
  bus_ = bus_handle;

  // Hardware reset CST816S before probing I2C.
  gpio_config_t rst = {};
  rst.pin_bit_mask = 1ULL << JC3636_PIN_TP_RST;
  rst.mode = GPIO_MODE_OUTPUT;
  gpio_config(&rst);
  gpio_set_level((gpio_num_t)JC3636_PIN_TP_RST, 0);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level((gpio_num_t)JC3636_PIN_TP_RST, 1);
  vTaskDelay(pdMS_TO_TICKS(50));

  tp_ = addI2CDevice(JC3636_TOUCH_ADDR, cfg_.i2c_hz);
  if (tp_ && cfg_.disable_auto_sleep) {
    // Disable CST816S auto-sleep (reg 0xFE = 0xFF) so report rate stays responsive for fast swipes.
    i2cWriteReg(tp_, 0xFE, 0xFF);
  }

  xTaskCreatePinnedToCore(&Touch::taskEntry, "jc3636_touch", 4096, this, cfg_.task_priority, nullptr, cfg_.task_core);
  return tp_ != nullptr;
}

}  // namespace jc3636
