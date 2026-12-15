// 04_benchmark_fps.ino — Throughput & animation smoothness benchmark on GUITION JC3636W518.
// Measures FPS, avg / p50 / p95 / p99 / max frame times, jitter (p99 - p50), and MB/s for:
//   1. Solid 360x360 full-frame async DMA (120 frames)
//   2. CPU-rendered 360x360 animated radar/ring smoothness test (180 frames)
//   3. Partial 120x120 widget update (300 frames)
#include <Arduino.h>
#include <JC3636W518.h>
#include <algorithm>
#include <cmath>

jc3636::Display display;

// CPU-rendered animated band (rotating ring + moving radar sweep + wave)
static void renderAnimBand(uint16_t *buf, int y0, int h, int frame) {
  const float ang = frame * 0.09f;
  const int sx = (int)(cosf(ang) * 256.0f);
  const int sy = (int)(sinf(ang) * 256.0f);
  const int pulse = 135 + (int)(22.0f * sinf(frame * 0.12f));
  const int r_in2 = (pulse - 14) * (pulse - 14);
  const int r_out2 = pulse * pulse;
  for (int r = 0; r < h; ++r) {
    const int dy = (y0 + r) - 180;
    const int dy2 = dy * dy;
    uint16_t *row = buf + r * jc3636::Display::WIDTH;
    for (int x = 0; x < jc3636::Display::WIDTH; ++x) {
      const int dx = x - 180;
      const int d2 = dx * dx + dy2;
      if (d2 > 180 * 180) {
        row[x] = jc3636::color::BLACK;
      } else if (d2 >= r_in2 && d2 <= r_out2) {
        const int proj = (dx * sx + dy * sy) >> 8;
        const uint8_t g = (uint8_t)constrain(120 + (proj >> 1), 30, 255);
        const uint8_t b = (uint8_t)constrain(200 - (proj >> 1), 40, 255);
        row[x] = jc3636::rgb565(40, g, b);
      } else {
        const int wave = ((dx * sx - dy * sy) >> 10) + frame * 3;
        const uint8_t v = (uint8_t)((wave & 63) < 32 ? (wave & 31) * 3 : (63 - (wave & 63)) * 3);
        row[x] = jc3636::rgb565(v >> 2, v >> 1, v);
      }
    }
  }
}

static void printStats(const char *label, uint32_t *dt_us, int n, double total_s, double bytes_per_frame) {
  std::sort(dt_us, dt_us + n);
  const double fps = n / total_s;
  const double avg = (total_s * 1000.0) / n;
  const double p50 = dt_us[n / 2] * 1e-3;
  const double p95 = dt_us[(n * 95) / 100] * 1e-3;
  const double p99 = dt_us[(n * 99) / 100] * 1e-3;
  const double mx  = dt_us[n - 1] * 1e-3;
  const double mb_s = (n * bytes_per_frame) / (1024.0 * 1024.0 * total_s);
  Serial.printf("[%s] %.1f FPS | avg %.2f ms | p50 %.2f | p95 %.2f | p99 %.2f | max %.2f | jitter %.2f ms | %.2f MB/s\n",
                label, fps, avg, p50, p95, p99, mx, p99 - p50, mb_s);
}

void setup() {
  Serial.begin(115200);
  const unsigned long s0 = millis();
  while (!Serial && millis() - s0 < 2500) delay(10);
  delay(300);

  jc3636::DisplayConfig cfg;
  cfg.qspi_hz = 40000000;
  cfg.dma_buffers = 2;
  cfg.band_rows = 16;
  if (!display.begin(cfg)) {
    Serial.println("Display init failed!");
    return;
  }

  const int rows = display.bandRows();
  static uint32_t dt[300];

  Serial.println("\n=== JC3636W518-Driver QSPI DMA Benchmark (40 MHz, 2x internal DMA) ===");

  // 1. Solid Full 360x360 (120 frames)
  int64_t t_all = esp_timer_get_time();
  for (int f = 0; f < 120; ++f) {
    int64_t tf = esp_timer_get_time();
    const uint16_t col = jc3636::rgb565((f * 7) & 255, (f * 13) & 255, (f * 19) & 255);
    for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
      const int h = min(rows, jc3636::Display::HEIGHT - y);
      uint16_t *buf = display.acquireBuffer();
      for (int i = 0; i < h * jc3636::Display::WIDTH; ++i) buf[i] = col;
      display.sendBuffer(0, y, jc3636::Display::WIDTH, h);
    }
    display.waitIdle();
    dt[f] = (uint32_t)(esp_timer_get_time() - tf);
  }
  printStats("Ours   Solid 360x360", dt, 120, (esp_timer_get_time() - t_all) * 1e-6, 360.0 * 360.0 * 2.0);

  // 2. Animated 360x360 Smoothness Test (180 frames)
  t_all = esp_timer_get_time();
  for (int f = 0; f < 180; ++f) {
    int64_t tf = esp_timer_get_time();
    for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
      const int h = min(rows, jc3636::Display::HEIGHT - y);
      uint16_t *buf = display.acquireBuffer();
      renderAnimBand(buf, y, h, f);
      display.sendBuffer(0, y, jc3636::Display::WIDTH, h);
    }
    display.waitIdle();
    dt[f] = (uint32_t)(esp_timer_get_time() - tf);
  }
  printStats("Ours   Anim  360x360", dt, 180, (esp_timer_get_time() - t_all) * 1e-6, 360.0 * 360.0 * 2.0);

  // 3. Partial 120x120 Widget Update (300 frames)
  t_all = esp_timer_get_time();
  for (int f = 0; f < 300; ++f) {
    int64_t tf = esp_timer_get_time();
    const uint16_t col = jc3636::rgb565(255 - ((f * 5) & 255), (f * 11) & 255, 180);
    for (int y = 0; y < 120; y += rows) {
      const int h = min(rows, 120 - y);
      uint16_t *buf = display.acquireBuffer();
      for (int i = 0; i < h * 120; ++i) buf[i] = col;
      display.sendBuffer(120, 120 + y, 120, h);
    }
    display.waitIdle();
    dt[f] = (uint32_t)(esp_timer_get_time() - tf);
  }
  printStats("Ours   Part  120x120", dt, 300, (esp_timer_get_time() - t_all) * 1e-6, 120.0 * 120.0 * 2.0);

  const auto st = display.stats();
  Serial.printf("Stats: sent=%lu, timeouts=%lu, free_bufs=%d/%d\n",
                (unsigned long)st.sent_transfers, (unsigned long)st.dma_timeouts,
                st.free_buffers, st.total_buffers);
  Serial.println("OURS_BENCH_DONE");
}

void loop() {
  delay(1000);
}
