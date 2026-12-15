# JC3636W518-Driver

Fast, lightweight, framework-agnostic **ST77916 QSPI display** and **CST816S touch** driver for the **GUITION JC3636W518** (`ESP32-S3R8`, 1.85″ 360 × 360 round IPS).

Built directly on modern ESP-IDF primitives (`esp_lcd_panel_io_spi`, `driver/i2c_master`, `driver/ledc`) with **zero UI framework dependencies** — drop it into **Arduino**, **PlatformIO**, **ESP-IDF**, or **LVGL 8/9**.

> [Русская версия README](README.ru.md) · [Before vs After Comparison](docs/BEFORE_AFTER.md) · [Hardware & Schematic Notes](docs/HARDWARE.md)

<p align="center">
  <img src="docs/assets/jc3636w518-device.png" alt="GUITION JC3636W518 1.85-inch 360x360 round ESP32-S3 display" width="420"/>
</p>

---

## Why This Driver? (Before vs After)

<p align="center">
  <img src="docs/assets/comparison-infographic.svg" alt="JC3636W518-Driver vs Official ESP32_Display_Panel Infographic" width="100%"/>
</p>

Most projects on the **GUITION JC3636W518** start from the vendor `ESP32_Display_Panel_JC3636W518` bundle, which brings a large multi-board abstraction layer and several hardware quirks that are painful to debug on real silicon.

| Area | Before (Vendor `ESP32_Display_Panel`) | After (`JC3636W518-Driver`) |
|---|---|---|
| **180° screen rotation** | Supported via heavy `ESP_Panel` / LVGL wrapper configuration. | **Built-in `setRotation(2)`** with automatic `gap = 2 px` ST77916 GRAM offset compensation + synchronized touch coordinate inversion in one call. |
| **Touch responsiveness (CST816S)** | Controller enters auto-sleep when idle, dropping first taps and producing jittery swipe velocities. | **Auto-sleep disabled (`0xFE = 0xFF`)**, 3 ms background polling for instant lift-off detection, and **10 ms decimated 8-sample ring buffer** for smooth fling velocity (`getVelocity()`). |
| **I2C driver compatibility** | Built on deprecated legacy `driver/i2c.h`, causing build conflicts on ESP-IDF 5.x / Arduino-ESP32 3.x. | Native **`driver/i2c_master.h`** (IDF 5.1+) with thread-safe shared I2C0 helpers (`addI2CDevice`, `i2cReadReg`, `i2cWriteReg`). |
| **Tearing Effect (TE) & DMA** | Assumes TE or full-frame blocking writes; PSRAM DMA transfers stall on memory bandwidth. | Verified on the vendor schematic that **`LCD_TE` is unwired** on this PCB; uses **2–4 internal-SRAM DMA band buffers** (`acquireBuffer()` / `sendBuffer()`) with async ISR completion (`~40 MHz QSPI`, smooth 60 FPS free-paced updates). |
| **RGB565 byte order** | Easy to get swapped colors (`0xFFE0` yellow rendering as pink). | Explicit `jc3636::rgb565(r, g, b)` and `jc3636::color::*` big-endian helpers verified on hardware. |
| **Footprint & portability** | **134 source files, 21,865 LOC (810 KB)**, requires external `ESP32_IO_Expander` (`ESP_IOExpander.h`) even for QSPI-only builds. | **8 source files, 1,177 LOC (36 KB — 22.5× lighter)**, zero external dependencies, works out of the box on **ESP32 Arduino 3.x / ESP-IDF 5.1+** and **LVGL 8/9**. |
| **Animated 360×360 smoothness** *(CPU render + QSPI DMA, 180 frames)* | **17.4 FPS** (`avg 57.45 ms`, `p99 61.00 ms`, **`jitter 4.00 ms`**). | **28.5 FPS** (`avg 35.05 ms`, `p99 36.00 ms`, **`jitter 1.00 ms`**) — **`+64% FPS` and `4×` lower frame-time jitter**. |
| **Solid 360×360 & Partial 120×120** *(40 MHz QSPI, same board)* | Solid: **43.5 FPS** (`23.00 ms`, `10.75 MB/s`) · Partial: **125.0 FPS** (`8.00 ms`, `3.43 MB/s`). | Solid: **58.8 FPS** (`17.00 ms`, `14.54 MB/s`, **`+35%`**) · Partial: **333.2 FPS** (`3.00 ms`, `9.15 MB/s`, **`2.67×`**). |

### Measured Hardware Benchmarks (Same Board, 40 MHz QSPI)

Both drivers were compiled with `esp32:esp32 3.3.11` (16-row internal DMA bands) and run sequentially on the **exact same GUITION JC3636W518** using the identical 3-part workload ([04_benchmark_fps](examples/04_benchmark_fps/04_benchmark_fps.ino)):

| Test | Official `ESP32_Display_Panel 0.1.7` | `JC3636W518-Driver` | Gain |
|---|---|---|---|
| **Animated 360×360** *(180 frames, CPU render + DMA)* | **17.4 FPS** · `avg 57.45 ms` · `p50 57.0` · `p99 61.0` · **`jitter 4.00 ms`** · `4.30 MB/s` | **28.5 FPS** · `avg 35.05 ms` · `p50 35.0` · `p99 36.0` · **`jitter 1.00 ms`** · `7.05 MB/s` | **`+64% FPS` · `4×` lower jitter** |
| **Solid 360×360** *(120 frames, 259 KB/frame)* | **43.5 FPS** · `avg 23.00 ms` · `p99 23.0` · `10.75 MB/s` | **58.8 FPS** · `avg 17.00 ms` · `p99 17.0` · `14.54 MB/s` | **`+35% FPS` (`-6.0 ms/frame`)** |
| **Partial 120×120** *(300 frames, 29 KB/update)* | **125.0 FPS** · `avg 8.00 ms` · `p99 8.0` · `max 8.46` · `3.43 MB/s` | **333.2 FPS** · `avg 3.00 ms` · `p99 3.0` · `max 3.46` · `9.15 MB/s` | **`2.67× FPS` (`-5.0 ms`)** |
| **DMA reliability & binary size** | Blocking poll · `351,671 B` Flash / `24,624 B` RAM (+ `ESP32_IO_Expander`) | **`0` timeouts / 9,300 transfers** · `347,271 B` Flash / `24,440 B` RAM (`0` deps) | **Zero stalls · `-4.4 KB` Flash** |

See [docs/BEFORE_AFTER.md](docs/BEFORE_AFTER.md) for raw Serial logs and the full technical breakdown.

---

## Hardware Pinout (Verified on Schematic)

| Subsystem | Signal | GPIO | Notes |
|---|---|---|---|
| **Display (ST77916 QSPI)** | `SCLK` / `CS` | `9` / `10` | `SPI2_HOST`, 40 MHz QSPI |
| | `SD0` / `SD1` / `SD2` / `SD3` | `11` / `12` / `13` / `14` | 32-bit cmd word (`0x02` cmd, `0x32` quad pixel) |
| | `RST` / `BL` | `47` / `15` | Active-high LEDC PWM (1220 Hz, 10-bit) |
| | `TE` | *(unwired)* | Not connected to any ESP32-S3 GPIO on this PCB |
| **Touch (CST816S I2C0)** | `SDA` / `SCL` | `7` / `8` | 400 kHz, addr `0x15` |
| | `TP_RST` / `TP_INT` | `40` / `41` | Polled at 3 ms; auto-sleep disabled (`0xFE = 0xFF`) |
| **Other** | `BOOT` | `0` | Built-in button |
| | `SD_MMC` (`CLK`/`CMD`/`D0`) | `3` / `4` / `2` | 1-bit / 4-bit SD_MMC slot |

All pins can be overridden via compiler `-D` flags before including `<JC3636W518.h>` (see [src/jc3636_pins.h](src/jc3636_pins.h)).

---

## Installation

### Arduino IDE / `arduino-cli`
Clone or download this repository into your `Arduino/libraries/JC3636W518-Driver` folder.
Recommended board settings for **ESP32-S3**:
- **Board:** ESP32S3 Dev Module (`esp32:esp32:esp32s3`)
- **Flash Size:** 16 MB (`QIO`)
- **PSRAM:** OPI PSRAM
- **USB CDC On Boot:** Enabled (`USBMode=hwcdc,CDCOnBoot=cdc`)

### PlatformIO
```ini
[env:jc3636w518]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
board_build.arduino.memory_type = qio_opi
board_build.flash_size = 16MB
lib_deps =
    https://github.com/presetslrdev/JC3636W518-Driver.git
```

### ESP-IDF (`>= 5.1`)
Add this repository into your project's `components/JC3636W518-Driver` directory — `CMakeLists.txt` and `idf_component.yml` are included.

---

## Quick Start

```cpp
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;
jc3636::Touch touch;

void setup() {
  display.begin();                   // 40 MHz QSPI, 2x internal DMA band buffers, backlight on
  display.setRotation(2);            // 180 deg flip (auto gap=2 px, zero edge artifact)

  touch.attachDisplay(&display);     // Touch coordinates automatically follow display rotation
  touch.begin();                     // CST816S on I2C0 with anti-sleep (0xFE=0xFF)

  display.drawCalibrationPattern();  // Verify 360x360 alignment & bezel edges
}

void loop() {
  jc3636::TouchPoint pt;
  if (touch.read(pt)) {
    display.drawDot(pt.x, pt.y, jc3636::color::YELLOW, 5);
  }
  delay(4);
}
```

### High-FPS Async Band Pipeline
```cpp
const int rows = display.bandRows();
for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
  const int h = min(rows, jc3636::Display::HEIGHT - y);
  uint16_t *buf = display.acquireBuffer();  // Internal DMA RAM (11.5 KB)
  renderBand(buf, y, h);                    // Fill big-endian RGB565 pixels
  display.sendBuffer(0, y, jc3636::Display::WIDTH, h);  // Non-blocking DMA
}
display.waitIdle();
```

### LVGL 8 & LVGL 9
Include `<adapters/jc3636_lvgl.h>` after `<lvgl.h>` — see [examples/05_lvgl_demo/05_lvgl_demo.ino](examples/05_lvgl_demo/05_lvgl_demo.ino).

---

## Examples

| Example | What it demonstrates |
|---|---|
| [01_basic_graphics](examples/01_basic_graphics/01_basic_graphics.ino) | RGB565 color check, async DMA radial gradient, 0°/180° calibration with `gap = 2`. |
| [02_touch_paint](examples/02_touch_paint/02_touch_paint.ino) | Live finger painting + swipe/fling velocity (`px/s`) over Serial. |
| [03_rotation_backlight](examples/03_rotation_backlight/03_rotation_backlight.ino) | Interactive Serial console (`r 0/2`, `g x y`, `b 0..255`, `p 0/1`) + touch dot check. |
| [04_benchmark_fps](examples/04_benchmark_fps/04_benchmark_fps.ino) | Real QSPI DMA throughput & animation smoothness benchmark (`FPS`, `p50/p95/p99/max`, `jitter`). |
| [05_lvgl_demo](examples/05_lvgl_demo/05_lvgl_demo.ino) | Drop-in LVGL 8 / LVGL 9 integration using `adapters/jc3636_lvgl.h`. |

---

## Credits & License

Originally developed and hardware-verified by **presetslrdev** while porting the GUITION JC3636W518 to [PopkaStudio](https://github.com/PopaSpinka/PopkaStudio) (MIT), then extracted into a standalone, framework-agnostic driver.

Published under the [MIT License](LICENSE).
