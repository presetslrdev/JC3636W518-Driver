# Before vs After: `ESP32_Display_Panel` vs `JC3636W518-Driver`

> [← Back to README](../README.md) · [Русский README](../README.ru.md) · [Hardware Notes](HARDWARE.md)

This document compares the stock vendor bundle (`ESP32_Display_Panel_JC3636W518`) against **`JC3636W518-Driver`** using real source-tree measurements and apples-to-apples hardware benchmarks on the **GUITION JC3636W518** (`ESP32-S3R8`, 360 × 360 ST77916 QSPI + CST816S).

<p align="center">
  <img src="assets/comparison-infographic.svg" alt="JC3636W518-Driver vs Official ESP32_Display_Panel Infographic" width="100%"/>
</p>

---

## 1. Real Hardware Benchmarks (Same Board, 40 MHz QSPI)

Both drivers were compiled with the exact same toolchain (`esp32:esp32 3.3.11`, 40 MHz QSPI, 16-row internal DMA band buffers) and flashed sequentially to the **exact same GUITION JC3636W518 board** running the identical 3-part workload ([`examples/04_benchmark_fps`](../examples/04_benchmark_fps/04_benchmark_fps.ino)):

1. **Solid 360×360 (`120` frames):** full-screen fill (`259,200` bytes/frame).
2. **Animated 360×360 smoothness test (`180` frames):** CPU-rendered rotating ring + radar sweep + wave pattern (`renderAnimBand`), measuring per-frame `avg`, `p50`, `p95`, `p99`, `max`, and `jitter = p99 - p50`.
3. **Partial 120×120 widget (`300` frames):** localized widget update (`28,800` bytes/update).

| Benchmark | Official `ESP32_Display_Panel 0.1.7` | `JC3636W518-Driver` | Gain |
|---|---:|---:|:---:|
| **Animated 360×360** *(180 frames)* | `17.4 FPS` · `avg 57.45 ms` · `p50 57.0` · `p99 61.0` · **`jitter 4.00 ms`** | **`28.5 FPS`** · `avg 35.05 ms` · `p50 35.0` · `p99 36.0` · **`jitter 1.00 ms`** | **`+64% FPS` · `4×` lower jitter** |
| **Solid 360×360** *(120 frames)* | `43.5 FPS` · `avg 23.00 ms` · `p99 23.0` · `10.75 MB/s` | **`58.8 FPS`** · `avg 17.00 ms` · `p99 17.0` · `14.54 MB/s` | **`+35% FPS`** (`-6.0 ms`) |
| **Partial 120×120** *(300 frames)* | `125.0 FPS` · `avg 8.00 ms` · `p99 8.0` · `3.43 MB/s` | **`333.2 FPS`** · `avg 3.00 ms` · `p99 3.0` · `9.15 MB/s` | **`2.67× FPS`** (`-5.0 ms`) |
| **DMA timeouts** | N/A *(blocking poll)* | **`0` / `9,300` transfers** | **Zero stalls** |
| **Compiled sketch** *(Flash / RAM)* | `351,671 B` / `24,624 B` | **`347,271 B`** / **`24,440 B`** | **`-4.4 KB` Flash** |

### Why the Performance Gap Is So Large

> [!IMPORTANT]
> - **No 1 ms FreeRTOS tick floor per band:** Official `ESP_PanelLcd::drawBitmapWaitUntilFinish` waits in 1 ms tick steps on every band (`23 bands × 1 ms = 23 ms` floor for 360×360; `8 bands × 1 ms = 8 ms` for 120×120). `JC3636W518-Driver` wakes immediately from the `IRAM_ATTR` DMA-done ISR semaphore.
> - **CPU rendering overlaps QSPI DMA:** With 2× internal-SRAM DMA band buffers (`23 KB` total), band `N+1` is rendered by the CPU while band `N` is being clocked out at 40 MHz QSPI — cutting animated frame time from `57.45 ms` to `35.05 ms` and jitter from `4.00 ms` to `1.00 ms`.
> - **Zero external dependencies:** Compiling the vendor QSPI example on `esp32:esp32 3.3.11` fails with `fatal error: ESP_IOExpander.h: No such file or directory` unless `ESP32_IO_Expander` is also installed; `JC3636W518-Driver` builds out of the box.

<details>
<summary><b>Raw Serial Output (both firmwares on the same COM7 board)</b></summary>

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

</details>

---

## 2. Architecture & Codebase Footprint

| Metric | Vendor `ESP32_Display_Panel` | `JC3636W518-Driver` |
|---|---|---|
| Source files in `src/` | **134** | **8** (`-94.0%`) |
| Lines of code in `src/` | **21,865** | **1,177** (`18.6× smaller`) |
| Total source size in `src/` | **810 KB** | **36 KB** (`22.5× lighter`) |
| External dependencies | `ESP32_IO_Expander`, legacy `driver/i2c.h`, `ESP_Panel_Conf.h` | **None** (standard ESP-IDF 5.1+ / Arduino-ESP32 3.x only) |
| Internal DMA RAM (default) | Full or single large buffer | **23 KB** (`2 × 16 × 360 × 2` bytes) |
| LVGL 8 & LVGL 9 support | Manual version-specific glue | Header-only `adapters/jc3636_lvgl.h` |
| Native ESP-IDF (no Arduino) | Partial | **First-class** (`CMakeLists.txt` + `idf_component.yml`) |

---

## 3. Built-in 180° Rotation & 2 px GRAM Offset Handling

- **Hardware behavior:** On the JC3636W518 panel, the visible circular glass sits 2 rows offset from ST77916 controller RAM. At `0°`, those 2 rows are hidden behind the bezel; when flipping raw `MADCTL` to `0xC0` (`180°`) without shifting `RASET`, those 2 rows appear at the edge.
- **In `JC3636W518-Driver`:** `Display::setRotation(2)` automatically applies `gap_y = 2` (`JC3636_PANEL_GAP_180`), and `Touch::attachDisplay(&display)` simultaneously inverts CST816S coordinates to `(359 - x, 359 - y)`.

You can verify the offset live with [`examples/03_rotation_backlight`](../examples/03_rotation_backlight/03_rotation_backlight.ino):
```text
r 2        # 180° with automatic gap=(0, 2) -> clean bezel edge
g 0 0      # raw MADCTL without gap -> 2 px hardware offset visible
g 0 2      # clean bezel edge restored
```

---

## 4. CST816S Touch Responsiveness & Swipe Velocity

| Aspect | Before (Stock Driver) | After (`JC3636W518-Driver`) |
|---|---|---|
| **Auto-sleep** | Enabled by default — drops or delays first tap after idle | Disabled at init (**`0xFE = 0xFF`**) for instant wake |
| **Lift-off detection** | Interrupt-only / slow polling misses exact release time | Dedicated FreeRTOS task polling at **3 ms** |
| **Swipe velocity** | Noisy near-zero readings from end-of-stroke deceleration | **10 ms decimated 8-sample ring buffer** (80 ms window) → smooth `getVelocity(vx, vy)` |
| **I2C bus** | Legacy `driver/i2c.h` (conflicts on IDF 5.x) | Modern **`driver/i2c_master.h`** + mutex-protected shared I2C0 helpers |
