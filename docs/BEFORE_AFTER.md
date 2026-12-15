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
| Lines of code in `src/` | **21,865** | **1,174** (`18.6× smaller`) |
| Total source size in `src/` | **810 KB** | **36 KB** (`22.5× lighter`) |
| External library dependencies | `ESP32_IO_Expander`, legacy `driver/i2c.h`, `ESP_Panel_Conf.h` | **None** (standard ESP-IDF 5.1+ / Arduino-ESP32 3.x only) |
| Compiled basic sketch (ESP32-S3) | Heavy multi-layer framework | **342 KB Flash (26%), 23.2 KB RAM (7%)** |
| Internal DMA RAM used (default) | Full or single large buffer | **23 KB** (`2 × 16 × 360 × 2` bytes) |
| LVGL 8 & LVGL 9 support | Requires manual glue / version-specific config | Built-in header-only `adapters/jc3636_lvgl.h` |
| Works in ESP-IDF without Arduino | Partial | **First-class** (`CMakeLists.txt` + `idf_component.yml`) |

---

## 5. Measured Hardware Benchmarks (Real GUITION JC3636W518, 40 MHz QSPI)

Measured directly on a GUITION JC3636W518 (`ESP32-S3R8`, `esp32:esp32 3.3.11`, 40 MHz QSPI, 16-row internal DMA band buffers) via `examples/04_benchmark_fps`:

```text
=== JC3636W518 QSPI DMA Benchmark (40 MHz, 2x internal DMA buffers) ===
[Sync  360x360]   120 frames in 2.24 s -> 53.7 FPS (18.63 ms/frame, 13.27 MB/s)
[Full  360x360]   120 frames in 1.94 s -> 62.0 FPS (16.14 ms/frame, 15.31 MB/s)
[Partial 120x120] 300 frames in 0.76 s -> 396.0 FPS (2.53 ms/update)
```

- **Full-frame 360×360 (`259,200` bytes/frame):** **62.0 FPS** (`16.14 ms/frame`, `15.31 MB/s`) with async 2× internal-DMA band overlap vs **53.7 FPS** (`18.63 ms/frame`) with per-band blocking wait (`+15.5%` even on a trivial solid fill; larger gains under real UI rendering where CPU draw overlaps DMA).
- **Partial 120×120 widget update:** **396.0 FPS** (`2.53 ms/update`).
- **Out-of-the-box compilation:** Compiling the stock `ESP32_Display_Panel` QSPI example on `esp32:esp32 3.3.11` fails immediately with `fatal error: ESP_IOExpander.h: No such file or directory` unless additional vendor dependencies are installed; `JC3636W518-Driver` compiles cleanly with zero external libraries (`342 KB` Flash, `23.2 KB` global SRAM).
