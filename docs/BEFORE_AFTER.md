# Before vs After: `ESP32_Display_Panel_JC3636W518` vs `JC3636W518-Driver`

This document compares the stock vendor bundle (`ESP32_Display_Panel_JC3636W518`) against **`JC3636W518-Driver`** across the real hardware issues encountered on the **GUITION JC3636W518** (`ESP32-S3R8`, 360 × 360 ST77916 QSPI + CST816S).

<p align="center">
  <img src="assets/comparison-infographic.svg" alt="JC3636W518-Driver vs Official ESP32_Display_Panel Infographic" width="100%"/>
</p>

---

## 1. Built-in 180° Rotation & 2 px GRAM Offset Handling

### Hardware Behavior (Raw `MADCTL`)
On the JC3636W518 panel, the active visible glass area is physically shifted by 2 rows relative to ST77916 controller RAM. In upright (`0°`) orientation those 2 rows sit behind the round bezel; when flipping raw `MADCTL` to `0xC0` (180°) without offsetting `RASET`, those 2 rows enter the visible area.

### In `JC3636W518-Driver`
Without needing the full `ESP_Panel` stack, `Display::setRotation(2)` automatically applies `gap_y = 2` (`JC3636_PANEL_GAP_180`) in `CASET`/`RASET` windowing, and `Touch::attachDisplay(&display)` simultaneously inverts CST816S touch coordinates `(359 - x, 359 - y)`.

You can test the hardware offset live with `examples/03_rotation_backlight`:
```text
r 2        # 180° with automatic gap=(0, 2) -> clean bezel edge
g 0 0      # raw MADCTL without gap -> 2 px hardware offset visible
g 0 2      # clean bezel edge restored
```

---

## 2. CST816S Touch Responsiveness & Swipe Velocity

### Before
- CST816S ships with **auto-sleep enabled**: after brief idle periods the chip sleeps and drops or delays the first touch report.
- Interrupt-only or slow-loop polling misses the exact lift-off timestamp, causing fling/swipe velocity estimators to read near-zero speed from end-of-stroke deceleration.
- Uses deprecated ESP-IDF 4.x `driver/i2c.h`, which conflicts with `driver/i2c_master.h` on ESP-IDF 5.x / Arduino-ESP32 3.x.

### After
- Writes **`0xFE = 0xFF`** at init to disable CST816S auto-sleep.
- Runs a dedicated FreeRTOS task polling at **3 ms** so finger lift-off (`fingers == 0`) is detected immediately.
- Decimates the 8-sample ring buffer to **10 ms** intervals (covering an 80 ms gesture window), giving smooth, repeatable `getVelocity(vx, vy)` readings in `px/s`.
- Uses modern **`driver/i2c_master.h`** with a shared bus mutex so other I2C sensors on `SDA 7 / SCL 8` coexist safely.

---

## 3. QSPI DMA Pipeline & Unwired `LCD_TE`

### Before
- Full-frame PSRAM transfers contend with PSRAM cache/instruction fetches and stall QSPI DMA.
- Drivers waiting on hardware TE either time out or waste frame budget because **`LCD_TE` is not connected to any ESP32-S3 GPIO** on the JC3636W518 PCB (verified on schematic sheets `2_S3R8.pdf` and `4_LCD.pdf`).

### After
- Allocates **2–4 internal-SRAM DMA-capable band buffers** (`16 × 360 × 2 = 11.5 KB` each, 16-byte aligned, `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`).
- Uses `esp_lcd_panel_io_spi` with an `IRAM_ATTR` DMA completion callback (`on_color_trans_done`) and counting semaphore, allowing CPU rendering of band `N+1` to overlap with QSPI DMA transfer of band `N`.
- `pushRect()` also transparently streams PSRAM or Flash buffers through the internal DMA band pool without user boilerplate.

---

## 4. Architecture & Footprint Comparison

| Metric | Vendor `ESP32_Display_Panel` | `JC3636W518-Driver` |
|---|---|---|
| Source files in `src/` | **134** | **8** (`-94.0%`) |
| Lines of code in `src/` | **21,865** | **1,177** (`18.6× smaller`) |
| Total source size in `src/` | **810 KB** | **36 KB** (`22.5× lighter`) |
| External library dependencies | `ESP32_IO_Expander`, legacy `driver/i2c.h`, `ESP_Panel_Conf.h` | **None** (standard ESP-IDF 5.1+ / Arduino-ESP32 3.x only) |
| Compiled benchmark sketch (ESP32-S3) | `351,671 B` Flash (26%), `24,624 B` RAM (7%) | **`347,271 B` Flash (26%), `24,440 B` RAM (7%)** |
| Internal DMA RAM used (default) | Full or single large buffer | **23 KB** (`2 × 16 × 360 × 2` bytes) |
| LVGL 8 & LVGL 9 support | Requires manual glue / version-specific config | Built-in header-only `adapters/jc3636_lvgl.h` |
| Works in ESP-IDF without Arduino | Partial | **First-class** (`CMakeLists.txt` + `idf_component.yml`) |

---

## 5. Measured Hardware Benchmarks (Official vs `JC3636W518-Driver`)

Both drivers were compiled with the exact same toolchain (`esp32:esp32 3.3.11`, 40 MHz QSPI, 16-row internal DMA band buffers) and flashed sequentially to the **exact same GUITION JC3636W518 board** running the identical 3-part workload (`examples/04_benchmark_fps`):

1. **Solid 360×360 (120 frames):** full-screen fill (`259,200` bytes/frame).
2. **Animated 360×360 smoothness test (180 frames):** CPU-rendered rotating ring + radar sweep + wave pattern (`renderAnimBand`), measuring per-frame `avg`, `p50`, `p95`, `p99`, `max`, and `jitter = p99 - p50`.
3. **Partial 120×120 widget (300 frames):** localized widget update (`28,800` bytes/update).

| Benchmark (40 MHz QSPI, same ESP32-S3) | Official `ESP32_Display_Panel` (`0.1.7`) | `JC3636W518-Driver` | Gain |
|---|---|---|---|
| **Animated 360×360** (180 frames) | **17.4 FPS** · `avg 57.45 ms` · `p50 57.00` · `p99 61.00` · **`jitter 4.00 ms`** | **28.5 FPS** · `avg 35.05 ms` · `p50 35.00` · `p99 36.00` · **`jitter 1.00 ms`** | **`+64% FPS` · `4×` lower jitter** |
| **Solid 360×360** (120 frames) | **43.5 FPS** · `avg 23.00 ms` · `p99 23.00` · `10.75 MB/s` | **58.8 FPS** · `avg 17.00 ms` · `p99 17.00` · `14.54 MB/s` | **`+35% FPS` (`-6.0 ms/frame`)** |
| **Partial 120×120** (300 frames) | **125.0 FPS** · `avg 8.00 ms` · `p99 8.00` · `3.43 MB/s` | **333.2 FPS** · `avg 3.00 ms` · `p99 3.00` · `9.15 MB/s` | **`2.67× FPS` (`-5.0 ms/update`)** |
| **DMA timeouts** | N/A (blocking poll) | **`0` / 9,300 transfers** | Zero stalls |

### Raw Serial Logs

**Official `ESP32_Display_Panel_JC3636W518` (`0.1.7` + `ESP32_IO_Expander 0.0.4`):**
```text
=== Official ESP32_Display_Panel Benchmark (40 MHz QSPI, 16-row bands) ===
[Vendor Solid 360x360] 43.5 FPS | avg 23.00 ms | p50 23.00 | p95 23.00 | p99 23.00 | max 23.00 | jitter 0.00 ms | 10.75 MB/s
[Vendor Anim  360x360] 17.4 FPS | avg 57.45 ms | p50 57.00 | p95 61.00 | p99 61.00 | max 61.00 | jitter 4.00 ms | 4.30 MB/s
[Vendor Part  120x120] 125.0 FPS | avg 8.00 ms | p50 8.00 | p95 8.00 | p99 8.00 | max 8.46 | jitter 0.00 ms | 3.43 MB/s
```

**`JC3636W518-Driver` (zero external dependencies):**
```text
=== JC3636W518-Driver QSPI DMA Benchmark (40 MHz, 2x internal DMA) ===
[Ours   Solid 360x360] 58.8 FPS | avg 17.00 ms | p50 17.00 | p95 17.00 | p99 17.00 | max 17.00 | jitter 0.00 ms | 14.54 MB/s
[Ours   Anim  360x360] 28.5 FPS | avg 35.05 ms | p50 35.00 | p95 36.00 | p99 36.00 | max 36.00 | jitter 1.00 ms | 7.05 MB/s
[Ours   Part  120x120] 333.2 FPS | avg 3.00 ms | p50 3.00 | p95 3.00 | p99 3.00 | max 3.46 | jitter 0.00 ms | 9.15 MB/s
Stats: sent=9300, timeouts=0, free_bufs=2/2
```

### Why the Difference Is So Large
- **No 1 ms tick quantization per band:** Official `ESP_PanelLcd::drawBitmapWaitUntilFinish` blocks in 1 ms FreeRTOS tick steps on every band (`23 bands × 1 ms = 23 ms` floor for 360×360; `8 bands × 1 ms = 8 ms` for 120×120). `JC3636W518-Driver` wakes immediately from the `IRAM_ATTR` DMA-done ISR semaphore.
- **CPU rendering overlaps QSPI DMA:** With 2× internal-SRAM DMA band buffers (`23 KB` total), band `N+1` is rendered by the CPU while band `N` is being clocked out over 40 MHz QSPI — cutting animated frame time from `57.45 ms` to `35.05 ms` and frame-time jitter from `4.00 ms` down to `1.00 ms`.
- **Zero external dependencies:** Compiling the stock `ESP32_Display_Panel` QSPI example on `esp32:esp32 3.3.11` fails with `fatal error: ESP_IOExpander.h: No such file or directory` until `ESP32_IO_Expander` is also installed; `JC3636W518-Driver` compiles cleanly out of the box.
