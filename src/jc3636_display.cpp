// jc3636_display.cpp — Native ESP-IDF QSPI ST77916 display driver for GUITION JC3636W518.
#include "jc3636_display.h"

#include <driver/gpio.h>
#include <driver/ledc.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_memory_utils.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <algorithm>
#include <cstring>

namespace jc3636 {

namespace {
constexpr uint8_t ST_SLPOUT  = 0x11;
constexpr uint8_t ST_DISPOFF = 0x28;
constexpr uint8_t ST_DISPON  = 0x29;
constexpr uint8_t ST_CASET   = 0x2A;
constexpr uint8_t ST_RASET   = 0x2B;
constexpr uint8_t ST_RAMWR   = 0x2C;
constexpr uint8_t ST_MADCTL  = 0x36;
constexpr uint8_t ST_COLMOD  = 0x3A;

constexpr uint8_t ST_OP_CMD   = 0x02;  // 1-line command/parameter write
constexpr uint8_t ST_OP_COLOR = 0x32;  // 4-line quad pixel write

inline int qspiCmd(uint8_t cmd, uint8_t opcode) {
  return (int)(((uint32_t)opcode << 24) | ((uint32_t)cmd << 8));
}

struct StInit {
  uint8_t cmd;
  uint8_t data[14];
  uint8_t len;
  uint8_t delay_ms;
};

const StInit kStInit[] = {
#include "st77916_init.inc"
};
}  // namespace

bool IRAM_ATTR Display::onColorDoneThunk(void *, void *, void *user_ctx) {
  auto *self = static_cast<Display *>(user_ctx);
  BaseType_t yield = pdFALSE;
  xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(self->free_sem_), &yield);
  return yield == pdTRUE;
}

void Display::lock() {
  if (disp_mux_) xSemaphoreTake(static_cast<SemaphoreHandle_t>(disp_mux_), portMAX_DELAY);
}

void Display::unlock() {
  if (disp_mux_) xSemaphoreGive(static_cast<SemaphoreHandle_t>(disp_mux_));
}

void Display::txParam(uint8_t cmd, const uint8_t *data, size_t len) {
  esp_lcd_panel_io_tx_param(static_cast<esp_lcd_panel_io_handle_t>(io_), qspiCmd(cmd, ST_OP_CMD), data, len);
}

void Display::setWindow(int x0, int x1, int y0, int y1) {
  const int ox = JC3636_PANEL_X_OFFSET + gap_x_;
  const int oy = gap_y_;
  const uint8_t cx[4] = {uint8_t((x0 + ox) >> 8), uint8_t(x0 + ox), uint8_t((x1 + ox) >> 8), uint8_t(x1 + ox)};
  const uint8_t cy[4] = {uint8_t((y0 + oy) >> 8), uint8_t(y0 + oy), uint8_t((y1 + oy) >> 8), uint8_t(y1 + oy)};
  txParam(ST_CASET, cx, 4);
  txParam(ST_RASET, cy, 4);
}

bool Display::begin(const DisplayConfig &cfg) {
  if (io_) return true;

  nbufs_ = cfg.dma_buffers < 2 ? 2 : (cfg.dma_buffers > MAX_BUFFERS ? MAX_BUFFERS : cfg.dma_buffers);
  band_rows_ = cfg.band_rows < 4 ? 4 : (cfg.band_rows > HEIGHT ? HEIGHT : cfg.band_rows);
  rot_ = cfg.rotation & 3;
  gap_y_ = (rot_ == 2) ? JC3636_PANEL_GAP_180 : 0;
  gap_x_ = 0;

  // Initialize PWM backlight dark before panel init to avoid flashing uninitialized GRAM.
  ledc_timer_config_t t = {};
  t.speed_mode = LEDC_LOW_SPEED_MODE;
  t.duty_resolution = LEDC_TIMER_10_BIT;
  t.timer_num = LEDC_TIMER_0;
  t.freq_hz = cfg.pwm_hz ? cfg.pwm_hz : 1220;
  t.clk_cfg = LEDC_AUTO_CLK;
  ledc_timer_config(&t);

  ledc_channel_config_t ch = {};
  ch.gpio_num = JC3636_PIN_LCD_BL;
  ch.speed_mode = LEDC_LOW_SPEED_MODE;
  ch.channel = LEDC_CHANNEL_0;
  ch.timer_sel = LEDC_TIMER_0;
  ch.duty = 0;
  ledc_channel_config(&ch);

  // Quad-SPI bus on SPI2_HOST.
  spi_bus_config_t bus = {};
  bus.data0_io_num = JC3636_PIN_LCD_SD0;
  bus.data1_io_num = JC3636_PIN_LCD_SD1;
  bus.sclk_io_num = JC3636_PIN_LCD_SCLK;
  bus.data2_io_num = JC3636_PIN_LCD_SD2;
  bus.data3_io_num = JC3636_PIN_LCD_SD3;
  bus.max_transfer_sz = size_t(band_rows_) * WIDTH * 2 + 64;
  bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;

  esp_lcd_panel_io_spi_config_t iocfg = {};
  iocfg.cs_gpio_num = JC3636_PIN_LCD_CS;
  iocfg.dc_gpio_num = -1;  // QSPI: cmd/data encoded in 32-bit command word
  iocfg.spi_mode = 0;
  iocfg.pclk_hz = cfg.qspi_hz ? cfg.qspi_hz : 40000000;
  iocfg.trans_queue_depth = 10;
  iocfg.lcd_cmd_bits = 32;
  iocfg.lcd_param_bits = 8;
  iocfg.flags.quad_mode = 1;
  iocfg.on_color_trans_done = reinterpret_cast<esp_lcd_panel_io_color_trans_done_cb_t>(&Display::onColorDoneThunk);
  iocfg.user_ctx = this;

  esp_lcd_panel_io_handle_t io_handle = nullptr;
  if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &iocfg, &io_handle) != ESP_OK) {
    return false;
  }
  io_ = io_handle;

  // Hardware reset sequence per ST77916 datasheet.
  gpio_config_t rst = {};
  rst.pin_bit_mask = 1ULL << JC3636_PIN_LCD_RST;
  rst.mode = GPIO_MODE_OUTPUT;
  gpio_config(&rst);
  gpio_set_level((gpio_num_t)JC3636_PIN_LCD_RST, 1);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level((gpio_num_t)JC3636_PIN_LCD_RST, 0);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level((gpio_num_t)JC3636_PIN_LCD_RST, 1);
  vTaskDelay(pdMS_TO_TICKS(120));

  for (const StInit &c : kStInit) {
    txParam(c.cmd, c.data, c.len);
    if (c.delay_ms) vTaskDelay(pdMS_TO_TICKS(c.delay_ms));
  }
  const uint8_t colmod = 0x55;  // 16-bit RGB565
  txParam(ST_COLMOD, &colmod, 1);

  disp_mux_ = xSemaphoreCreateMutex();
  free_sem_ = xSemaphoreCreateCounting(MAX_BUFFERS, 0);
  if (!disp_mux_ || !free_sem_) {
    io_ = nullptr;
    return false;
  }

  const size_t bytes = size_t(band_rows_) * WIDTH * 2;
  for (int i = 0; i < nbufs_; ++i) {
    bufs_[i] = static_cast<uint16_t *>(heap_caps_aligned_alloc(16, bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (!bufs_[i]) {
      io_ = nullptr;
      return false;
    }
    memset(bufs_[i], 0, bytes);
  }

  // Apply initial rotation before GRAM clear (free_sem_ is still 0 until clear finishes).
  static constexpr uint8_t kMadctl[4] = {0x00, 0x60, 0xC0, 0xA0};
  gap_y_ = (rot_ == 2) ? JC3636_PANEL_GAP_180 : 0;
  gap_x_ = 0;
  txParam(ST_MADCTL, &kMadctl[rot_], 1);
  txParam(ST_DISPON, nullptr, 0);

  // Clear GRAM to black before raising backlight.
  for (int y = 0; y < HEIGHT; y += band_rows_) {
    const int rows = std::min(band_rows_, HEIGHT - y);
    setWindow(0, WIDTH - 1, y, y + rows - 1);
    esp_lcd_panel_io_tx_color(io_handle, qspiCmd(ST_RAMWR, ST_OP_COLOR), bufs_[0], size_t(rows) * WIDTH * 2);
    if (xSemaphoreTake(static_cast<SemaphoreHandle_t>(free_sem_), pdMS_TO_TICKS(200)) != pdTRUE) ++timeouts_;
  }
  while (uxSemaphoreGetCount(static_cast<SemaphoreHandle_t>(free_sem_)) > 0) {
    xSemaphoreTake(static_cast<SemaphoreHandle_t>(free_sem_), 0);
  }
  for (int i = 0; i < nbufs_; ++i) {
    xSemaphoreGive(static_cast<SemaphoreHandle_t>(free_sem_));
  }

  setBrightness(cfg.brightness);
  return true;
}

uint16_t *Display::acquireBuffer(uint32_t timeout_ms) {
  if (!io_ || !free_sem_) return nullptr;
  if (xSemaphoreTake(static_cast<SemaphoreHandle_t>(free_sem_), pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
    ++timeouts_;
    const int last = handed_n_ ? handed_q_[(handed_head_ + handed_n_ - 1) % MAX_BUFFERS] : next_buf_;
    return bufs_[(last + (handed_n_ ? 1 : 0)) % nbufs_];
  }
  const int idx = next_buf_;
  next_buf_ = (next_buf_ + 1) % nbufs_;
  if (handed_n_ < MAX_BUFFERS) handed_q_[(handed_head_ + handed_n_++) % MAX_BUFFERS] = idx;
  return bufs_[idx];
}

void Display::sendBuffer(int x0, int y0, int w, int rows) {
  if (!io_ || w <= 0 || rows <= 0) return;
  lock();
  setWindow(x0, x0 + w - 1, y0, y0 + rows - 1);
  ++sent_;
  int idx = next_buf_;
  if (handed_n_) {
    idx = handed_q_[handed_head_];
    handed_head_ = (handed_head_ + 1) % MAX_BUFFERS;
    --handed_n_;
  }
  esp_lcd_panel_io_tx_color(static_cast<esp_lcd_panel_io_handle_t>(io_), qspiCmd(ST_RAMWR, ST_OP_COLOR), bufs_[idx],
                            size_t(rows) * w * 2);
  unlock();
}

void Display::waitIdle(uint32_t timeout_ms) {
  if (!io_ || !free_sem_) return;
  auto sem = static_cast<SemaphoreHandle_t>(free_sem_);
  int got = 0;
  for (int i = 0; i < nbufs_; ++i) {
    if (xSemaphoreTake(sem, pdMS_TO_TICKS(timeout_ms)) == pdTRUE) ++got;
    else ++timeouts_;
  }
  for (int i = 0; i < got; ++i) xSemaphoreGive(sem);
}

void Display::txColorSync(const uint16_t *buf, size_t bytes) {
  auto sem = static_cast<SemaphoreHandle_t>(free_sem_);
  if (xSemaphoreTake(sem, pdMS_TO_TICKS(200)) != pdTRUE) {
    ++timeouts_;
    return;
  }
  ++sent_;
  esp_lcd_panel_io_tx_color(static_cast<esp_lcd_panel_io_handle_t>(io_), qspiCmd(ST_RAMWR, ST_OP_COLOR), buf, bytes);
  waitIdle();
}

void Display::pushRect(int x0, int y0, int w, int h, const uint16_t *pixels, bool wait_done) {
  if (!io_ || !pixels || w <= 0 || h <= 0) return;
  if (x0 < 0 || y0 < 0 || x0 + w > WIDTH || y0 + h > HEIGHT) return;

  const size_t total_px = size_t(w) * h;
  const size_t band_px = size_t(band_rows_) * WIDTH;
  const bool dma_ok = esp_ptr_dma_capable(pixels) && (total_px <= band_px);

  if (dma_ok) {
    lock();
    setWindow(x0, x0 + w - 1, y0, y0 + h - 1);
    auto sem = static_cast<SemaphoreHandle_t>(free_sem_);
    if (xSemaphoreTake(sem, pdMS_TO_TICKS(200)) == pdTRUE) {
      ++sent_;
      esp_lcd_panel_io_tx_color(static_cast<esp_lcd_panel_io_handle_t>(io_), qspiCmd(ST_RAMWR, ST_OP_COLOR), pixels,
                                total_px * 2);
      if (wait_done) waitIdle();
    } else {
      ++timeouts_;
    }
    unlock();
    return;
  }

  // Stream through internal DMA band buffers in chunks that fit band_px.
  const int max_rows = std::max(1, (int)(band_px / (size_t)w));
  int y = 0;
  while (y < h) {
    const int chunk = std::min(max_rows, h - y);
    uint16_t *dst = acquireBuffer();
    if (!dst) break;
    memcpy(dst, pixels + size_t(y) * w, size_t(chunk) * w * 2);
    sendBuffer(x0, y0 + y, w, chunk);
    y += chunk;
  }
  if (wait_done) waitIdle();
}

void Display::fillRect(int x0, int y0, int w, int h, uint16_t color_be) {
  if (!io_ || w <= 0 || h <= 0) return;
  if (x0 < 0) { w += x0; x0 = 0; }
  if (y0 < 0) { h += y0; y0 = 0; }
  if (x0 + w > WIDTH) w = WIDTH - x0;
  if (y0 + h > HEIGHT) h = HEIGHT - y0;
  if (w <= 0 || h <= 0) return;

  lock();
  waitIdle();
  const size_t band_px = size_t(band_rows_) * WIDTH;
  const int max_rows = std::max(1, (int)(band_px / (size_t)w));
  const int fill_rows = std::min(max_rows, h);
  uint16_t *p = bufs_[0];
  for (size_t i = 0; i < size_t(fill_rows) * w; ++i) p[i] = color_be;

  for (int y = 0; y < h; y += max_rows) {
    const int chunk = std::min(max_rows, h - y);
    setWindow(x0, x0 + w - 1, y0 + y, y0 + y + chunk - 1);
    txColorSync(p, size_t(chunk) * w * 2);
  }
  unlock();
}

void Display::fillScreen(uint16_t color_be) {
  fillRect(0, 0, WIDTH, HEIGHT, color_be);
}

void Display::drawDot(int x, int y, uint16_t color_be, int radius) {
  fillRect(x - radius, y - radius, radius * 2 + 1, radius * 2 + 1, color_be);
}

void Display::drawCalibrationPattern() {
  if (!io_) return;
  lock();
  waitIdle();
  uint16_t *row = bufs_[0];
  for (int y = 0; y < HEIGHT; ++y) {
    for (int x = 0; x < WIDTH; ++x) {
      const bool frame = x < 4 || y < 4 || x >= WIDTH - 4 || y >= HEIGHT - 4;
      const bool markx = (y < 4 || y >= HEIGHT - 4) && x >= WIDTH / 2 - 10 && x < WIDTH / 2 + 10;
      const bool marky = (x < 4 || x >= WIDTH - 4) && y >= HEIGHT / 2 - 10 && y < HEIGHT / 2 + 10;
      const bool cross = (y >= HEIGHT / 2 - 2 && y < HEIGHT / 2 + 2 && x >= WIDTH / 2 - 20 && x < WIDTH / 2 + 20) ||
                         (x >= WIDTH / 2 - 2 && x < WIDTH / 2 + 2 && y >= HEIGHT / 2 - 20 && y < HEIGHT / 2 + 20);
      const bool top = y >= 20 && y < 40 && x >= WIDTH / 2 - 20 && x < WIDTH / 2 + 20;
      row[x] = (frame || markx || marky || cross || top) ? color::WHITE : color::BLACK;
    }
    setWindow(0, WIDTH - 1, y, y);
    txColorSync(row, size_t(WIDTH) * 2);
  }
  unlock();
}

void Display::setGap(int gx, int gy) {
  gap_x_ = gx;
  gap_y_ = gy;
}

void Display::setRotation(uint8_t rot) {
  rot_ = rot & 3;
  static constexpr uint8_t kMadctl[4] = {0x00, 0x60, 0xC0, 0xA0};  // 0, 90, 180, 270 deg
  gap_y_ = (rot_ == 2) ? JC3636_PANEL_GAP_180 : 0;
  gap_x_ = 0;
  if (io_) {
    lock();
    waitIdle();
    txParam(ST_MADCTL, &kMadctl[rot_], 1);
    unlock();
  }
}

void Display::setBrightness(uint8_t level) {
  level_ = level;
  const uint32_t duty = power_ ? (1023u * level_) / 255u : 0u;
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void Display::setPower(bool on) {
  power_ = on;
  setBrightness(level_);
  if (!io_) return;
  lock();
  waitIdle();
  txParam(on ? ST_DISPON : ST_DISPOFF, nullptr, 0);
  unlock();
}

DisplayStats Display::stats() const {
  DisplayStats s;
  s.sent_transfers = sent_;
  s.dma_timeouts = timeouts_;
  s.total_buffers = nbufs_;
  s.free_buffers = free_sem_ ? (int)uxSemaphoreGetCount(static_cast<SemaphoreHandle_t>(free_sem_)) : 0;
  return s;
}

}  // namespace jc3636
