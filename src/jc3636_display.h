// jc3636_display.h — Native ESP-IDF QSPI ST77916 display driver for GUITION JC3636W518.
#pragma once

#include <cstddef>
#include <cstdint>

#include "jc3636_pins.h"

namespace jc3636 {

// ST77916 expects big-endian RGB565 (high byte first).
static inline uint16_t swap16(uint16_t v) {
  return __builtin_bswap16(v);
}

// Convert 8-bit R, G, B to big-endian RGB565 ready for DMA transfer to ST77916.
static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  const uint16_t c = (uint16_t)((r & 0xF8) << 8) | (uint16_t)((g & 0xFC) << 3) | (uint16_t)(b >> 3);
  return swap16(c);
}

// Common big-endian RGB565 colors.
namespace color {
constexpr uint16_t BLACK   = 0x0000;
constexpr uint16_t WHITE   = 0xFFFF;
constexpr uint16_t RED     = 0x00F8;  // bswap16(0xF800)
constexpr uint16_t GREEN   = 0xE007;  // bswap16(0x07E0)
constexpr uint16_t BLUE    = 0x1F00;  // bswap16(0x001F)
constexpr uint16_t YELLOW  = 0xE0FF;  // bswap16(0xFFE0)
constexpr uint16_t CYAN    = 0xFF07;  // bswap16(0x07FF)
constexpr uint16_t MAGENTA = 0x1FF8;  // bswap16(0xF81F)
}  // namespace color

struct DisplayConfig {
  uint32_t qspi_hz = 40000000;   // 40 MHz QSPI clock (verified stable on JC3636W518)
  uint8_t dma_buffers = 2;       // 2..4 internal DMA band buffers
  uint16_t band_rows = 16;       // Rows per internal DMA band buffer (16 * 360 * 2 = 11.5 KB each)
  uint8_t brightness = 200;      // Initial PWM backlight level (0..255)
  uint8_t rotation = 0;          // 0 = upright (0 deg), 2 = flipped (180 deg, auto gap=2)
  uint32_t pwm_hz = 1220;        // Backlight LEDC frequency
};

struct DisplayStats {
  uint32_t sent_transfers = 0;
  uint32_t dma_timeouts = 0;
  int free_buffers = 0;
  int total_buffers = 0;
};

class Display {
 public:
  static constexpr int WIDTH = JC3636_WIDTH;
  static constexpr int HEIGHT = JC3636_HEIGHT;
  static constexpr int MAX_BUFFERS = 4;

  bool begin(const DisplayConfig &cfg = {});
  bool ready() const { return io_ != nullptr; }

  // ---------- High-throughput async DMA band pipeline ----------
  // Acquire a free internal-DMA band buffer (blocks up to timeout_ms if all are in flight).
  uint16_t *acquireBuffer(uint32_t timeout_ms = 200);
  // Enqueue the oldest acquired buffer to (x0, y0) with dimensions (w x rows) non-blockingly.
  void sendBuffer(int x0, int y0, int w, int rows);
  // Wait until all in-flight DMA transfers have completed.
  void waitIdle(uint32_t timeout_ms = 200);

  // ---------- Direct pixel push (safe for PSRAM, Flash, or internal RAM pointers) ----------
  // Pushes a big-endian RGB565 rectangle. If `pixels` is not in internal DMA-capable RAM,
  // it is streamed through the internal DMA band buffers automatically.
  void pushRect(int x0, int y0, int w, int h, const uint16_t *pixels, bool wait_done = true);

  // ---------- Convenience primitives & hardware calibration probes ----------
  void fillScreen(uint16_t color_be);
  void fillRect(int x0, int y0, int w, int h, uint16_t color_be);
  void drawDot(int x, int y, uint16_t color_be = color::YELLOW, int radius = 6);
  // Draws a 4 px border, edge ticks, center cross, and top marker to verify rotation & RAM gap.
  void drawCalibrationPattern();

  // ---------- Rotation, RAM offset, backlight, power ----------
  // Sets MADCTL rotation (0..3). Hardware-verified for 0 (0 deg) and 2 (180 deg).
  // Automatically applies JC3636_PANEL_GAP_180 (2 px) on 180 deg flip.
  void setRotation(uint8_t rot);
  uint8_t rotation() const { return rot_; }

  void setGap(int gx, int gy);
  void getGap(int &gx, int &gy) const { gx = gap_x_; gy = gap_y_; }

  void setBrightness(uint8_t level);
  uint8_t brightness() const { return level_; }

  void setPower(bool on);
  bool power() const { return power_; }

  int bandRows() const { return band_rows_; }
  DisplayStats stats() const;

 private:
  void txParam(uint8_t cmd, const uint8_t *data, size_t len);
  void setWindow(int x0, int x1, int y0, int y1);
  void txColorSync(const uint16_t *buf, size_t bytes);
  void lock();
  void unlock();

  void *io_ = nullptr;         // esp_lcd_panel_io_handle_t
  void *disp_mux_ = nullptr;   // SemaphoreHandle_t
  void *free_sem_ = nullptr;   // SemaphoreHandle_t
  uint16_t *bufs_[MAX_BUFFERS] = {};
  int nbufs_ = 0;
  int band_rows_ = 16;
  int next_buf_ = 0;
  int handed_q_[MAX_BUFFERS] = {};
  int handed_n_ = 0;
  int handed_head_ = 0;
  volatile uint32_t sent_ = 0;
  volatile uint32_t timeouts_ = 0;
  uint8_t rot_ = 0;
  int gap_x_ = 0;
  int gap_y_ = 0;
  uint8_t level_ = 255;
  bool power_ = true;

  static bool onColorDoneThunk(void *io, void *edata, void *user_ctx);
};

}  // namespace jc3636
