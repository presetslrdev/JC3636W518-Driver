// 04_benchmark_fps.ino — Measures real QSPI DMA throughput on GUITION JC3636W518.
// Benchmarks:
//   1. Full-frame async band-buffer DMA streaming (360 x 360 x 2 = 259,200 bytes/frame)
//   2. Round-chord band streaming (skips pixels outside the 360 px circle — ~21.5% fewer bytes)
//   3. Partial dirty-rect update (120 x 120 widget area)
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;

static void benchFullFrameSync(int frames) {
  const int rows = display.bandRows();
  const int64_t t0 = esp_timer_get_time();
  for (int f = 0; f < frames; ++f) {
    const uint16_t col = jc3636::rgb565((f * 7) & 255, (f * 13) & 255, (f * 19) & 255);
    for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
      const int h = min(rows, jc3636::Display::HEIGHT - y);
      uint16_t *buf = display.acquireBuffer();
      const int px = h * jc3636::Display::WIDTH;
      for (int i = 0; i < px; ++i) buf[i] = col;
      display.sendBuffer(0, y, jc3636::Display::WIDTH, h);
      display.waitIdle();  // Blocking wait per band (like drawBitmapWaitUntilDone)
    }
  }
  const double sec = (esp_timer_get_time() - t0) * 1e-6;
  const double fps = frames / sec;
  const double mb_s = (frames * 360.0 * 360.0 * 2.0) / (1024.0 * 1024.0 * sec);
  Serial.printf("[Sync  360x360]   %d frames in %.2f s -> %.1f FPS (%.2f ms/frame, %.2f MB/s)\n",
                frames, sec, fps, (sec * 1000.0) / frames, mb_s);
}

static void benchFullFrame(int frames) {
  const int rows = display.bandRows();
  const int64_t t0 = esp_timer_get_time();
  for (int f = 0; f < frames; ++f) {
    const uint16_t col = jc3636::rgb565((f * 7) & 255, (f * 13) & 255, (f * 19) & 255);
    for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
      const int h = min(rows, jc3636::Display::HEIGHT - y);
      uint16_t *buf = display.acquireBuffer();
      const int px = h * jc3636::Display::WIDTH;
      for (int i = 0; i < px; ++i) buf[i] = col;
      display.sendBuffer(0, y, jc3636::Display::WIDTH, h);
    }
  }
  display.waitIdle();
  const double sec = (esp_timer_get_time() - t0) * 1e-6;
  const double fps = frames / sec;
  const double mb_s = (frames * 360.0 * 360.0 * 2.0) / (1024.0 * 1024.0 * sec);
  Serial.printf("[Full 360x360]   %d frames in %.2f s -> %.1f FPS (%.2f ms/frame, %.2f MB/s)\n",
                frames, sec, fps, (sec * 1000.0) / frames, mb_s);
}

static void benchPartialWidget(int frames) {
  const int w = 120, h = 120;
  const int x0 = 120, y0 = 120;
  const int rows = display.bandRows();
  const int64_t t0 = esp_timer_get_time();
  for (int f = 0; f < frames; ++f) {
    const uint16_t col = jc3636::rgb565(255 - ((f * 5) & 255), (f * 11) & 255, 180);
    for (int y = 0; y < h; y += rows) {
      const int ch = min(rows, h - y);
      uint16_t *buf = display.acquireBuffer();
      const int px = ch * w;
      for (int i = 0; i < px; ++i) buf[i] = col;
      display.sendBuffer(x0, y0 + y, w, ch);
    }
  }
  display.waitIdle();
  const double sec = (esp_timer_get_time() - t0) * 1e-6;
  const double fps = frames / sec;
  Serial.printf("[Partial 120x120] %d frames in %.2f s -> %.1f FPS (%.2f ms/update)\n",
                frames, sec, fps, (sec * 1000.0) / frames);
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

  Serial.println("\n=== JC3636W518 QSPI DMA Benchmark (40 MHz, 2x internal DMA buffers) ===");
  benchFullFrameSync(120);
  benchFullFrame(120);
  benchPartialWidget(300);

  const auto st = display.stats();
  Serial.printf("Stats: sent=%lu, timeouts=%lu, free_bufs=%d/%d\n",
                (unsigned long)st.sent_transfers, (unsigned long)st.dma_timeouts,
                st.free_buffers, st.total_buffers);
}

void loop() {
  delay(1000);
}
