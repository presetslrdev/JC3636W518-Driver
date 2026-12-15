<div align="center">

# JC3636W518-Driver

**Fast, lightweight, framework-agnostic ST77916 QSPI display & CST816S touch driver for the GUITION JC3636W518**

[![License: MIT](https://img.shields.io/badge/License-MIT-22C55E.svg)](LICENSE)
[![MCU: ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3R8-38BDF8.svg)](docs/HARDWARE.md)
[![ESP-IDF: 5.1+](https://img.shields.io/badge/ESP--IDF-5.1%2B-A78BFA.svg)](#installation)
[![Arduino: 3.x](https://img.shields.io/badge/Arduino--ESP32-3.x-0EA5E9.svg)](#installation)
[![LVGL: 8 & 9](https://img.shields.io/badge/LVGL-8%20%26%209-F59E0B.svg)](#lvgl-8--lvgl-9)
[![Dependencies: 0](https://img.shields.io/badge/Dependencies-0-10B981.svg)](#before-vs-after)

[Русская версия](README.ru.md) · [Benchmarks](#real-hardware-benchmarks) · [Before vs After](docs/BEFORE_AFTER.md) · [Hardware Notes](docs/HARDWARE.md) · [Examples](#examples)

<br/>

<img src="docs/assets/jc3636w518-device.png" alt="GUITION JC3636W518 — 1.85-inch 360x360 round ESP32-S3 IPS display" width="380"/>

*1.85″ 360 × 360 Round IPS · ST77916 QSPI @ 40 MHz · CST816S Touch · Zero UI Framework Lock-in*

</div>

---

## Highlights

- **+64% faster animated UI & 4× lower jitter** — async 2× internal-SRAM DMA band pipeline (`23 KB` RAM) overlaps CPU rendering with 40 MHz QSPI transfers (`0` timeouts across `9,300` transfers).
- **22.5× lighter than the vendor stack** — **8 source files, 1,177 LOC (36 KB)** vs 134 files, 21,865 LOC (810 KB), with **zero external dependencies**.
- **Hardware-verified on real silicon** — built-in 180° rotation with `gap_y = 2 px` ST77916 GRAM compensation, CST816S anti-sleep (`0xFE = 0xFF`), 3 ms lift-off polling, and 10 ms decimated swipe velocity.
- **Works everywhere** — built directly on modern ESP-IDF 5.1+ APIs (`esp_lcd_panel_io_spi`, `driver/i2c_master`, `driver/ledc`) for **Arduino**, **PlatformIO**, **ESP-IDF**, and **LVGL 8 / 9**.

---

## Real Hardware Benchmarks

<p align="center">
  <img src="docs/assets/comparison-infographic.svg" alt="JC3636W518-Driver vs Official ESP32_Display_Panel Infographic" width="100%"/>
</p>

Both drivers were compiled with the exact same toolchain (`esp32:esp32 3.3.11`, 40 MHz QSPI, 16-row internal DMA bands) and flashed sequentially to the **exact same GUITION JC3636W518 board** running the identical 3-part workload ([`04_benchmark_fps`](examples/04_benchmark_fps/04_benchmark_fps.ino)):

| Benchmark | Official `ESP32_Display_Panel 0.1.7` | `JC3636W518-Driver` | Gain |
|---|---:|---:|:---:|
| **Animated 360×360** *(180 frames, CPU + DMA)* | `17.4 FPS` · `57.45 ms` · **`jitter 4.00 ms`** | **`28.5 FPS`** · `35.05 ms` · **`jitter 1.00 ms`** | **`+64% FPS` · `4×` smoother** |
| **Solid 360×360** *(120 frames, 259 KB/frame)* | `43.5 FPS` · `23.00 ms` · `10.75 MB/s` | **`58.8 FPS`** · `17.00 ms` · `14.54 MB/s` | **`+35% FPS`** |
| **Partial 120×120** *(300 frames, 29 KB/update)* | `125.0 FPS` · `8.00 ms` · `3.43 MB/s` | **`333.2 FPS`** · `3.00 ms` · `9.15 MB/s` | **`2.67× FPS`** |
| **DMA reliability** | Blocking 1 ms tick poll | **`0` timeouts / `9,300` transfers** | **Zero stalls** |
| **Compiled sketch** *(Flash / Global RAM)* | `351,671 B` / `24,624 B` | **`347,271 B`** / **`24,440 B`** | **`-4.4 KB` Flash** |

> [!TIP]
> See [docs/BEFORE_AFTER.md](docs/BEFORE_AFTER.md) for raw Serial logs, `p50`/`p95`/`p99`/`max` frame-time breakdowns, and why the vendor driver hits a 1 ms per-band tick floor.

---

## Before vs After

| Area | Vendor `ESP32_Display_Panel` | `JC3636W518-Driver` |
|---|---|---|
| **Codebase footprint** | **134 files · 21,865 LOC · 810 KB** (`ESP32_IO_Expander` required) | **8 files · 1,177 LOC · 36 KB** (`-94%` files, **0 dependencies**) |
| **180° rotation** | Requires full `ESP_Panel` / LVGL wrapper setup | **`setRotation(2)`** auto-applies `gap_y = 2 px` + syncs touch flip |
| **CST816S touch** | Auto-sleep drops first taps; noisy swipe velocity | **Anti-sleep (`0xFE = 0xFF`)**, 3 ms polling, 10 ms decimated `getVelocity()` |
| **I2C driver** | Legacy `driver/i2c.h` (conflicts with IDF 5.x) | Modern **`driver/i2c_master.h`** + thread-safe shared I2C0 helpers |
| **DMA & `LCD_TE`** | Blocking band waits; assumes TE or full-frame PSRAM | Verified **`LCD_TE` is unwired**; async 2–4× internal-SRAM DMA bands |
| **RGB565 endianness** | Raw little-endian swaps colors (`0xFFE0` looks pink) | Verified big-endian `jc3636::rgb565(r, g, b)` & `jc3636::color::*` |

---

## Hardware Pinout

All signals were verified against the official GUITION JC3636W518 schematic (`2_S3R8.pdf`, `4_LCD.pdf`) and real hardware. Any pin can be overridden via `-D` flags before `#include <JC3636W518.h>` (see [src/jc3636_pins.h](src/jc3636_pins.h)).

| Subsystem | Signal | GPIO | Notes |
|---|---|---:|---|
| **ST77916 Display (QSPI)** | `SCLK` / `CS` | `9` / `10` | `SPI2_HOST`, 40 MHz |
| | `SD0` / `SD1` / `SD2` / `SD3` | `11` / `12` / `13` / `14` | 32-bit cmd word (`0x02` cmd, `0x32` quad pixel) |
| | `RST` / `BL` | `47` / `15` | Active-high LEDC PWM (1220 Hz, 10-bit) |
| | `TE` | *unwired* | Not routed to any ESP32-S3 GPIO on this PCB |
| **CST816S Touch (I2C0)** | `SDA` / `SCL` | `7` / `8` | 400 kHz, 7-bit addr `0x15` |
| | `TP_RST` / `TP_INT` | `40` / `41` | 3 ms poll; auto-sleep disabled (`0xFE = 0xFF`) |
| **Other** | `BOOT` | `0` | Onboard button |
| | `SD_MMC` (`CLK` / `CMD` / `D0`) | `3` / `4` / `2` | microSD slot |

---

## Installation

<details open>
<summary><b>Arduino IDE / arduino-cli</b></summary>

Clone or download this repository into `Arduino/libraries/JC3636W518-Driver`, then select:

| Setting | Recommended Value |
|---|---|
| **Board** | `ESP32S3 Dev Module` (`esp32:esp32:esp32s3`) |
| **Flash Size / Mode** | `16 MB` / `QIO` |
| **PSRAM** | `OPI PSRAM` |
| **USB CDC On Boot** | `Enabled` (`USBMode=hwcdc,CDCOnBoot=cdc`) |

</details>

<details>
<summary><b>PlatformIO</b></summary>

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

</details>

<details>
<summary><b>ESP-IDF (5.1+, no Arduino required)</b></summary>

Drop this repository into `components/JC3636W518-Driver` — `CMakeLists.txt` and `idf_component.yml` are ready out of the box.

</details>

---

## Quick Start

```cpp
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;
jc3636::Touch touch;

void setup() {
  display.begin();                   // 40 MHz QSPI, 2x internal DMA bands, backlight on
  display.setRotation(2);            // 180 deg flip (auto gap_y=2 px, clean bezel edge)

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

### Async Band Pipeline (Max FPS)

```cpp
const int rows = display.bandRows();
for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
  const int h = min(rows, jc3636::Display::HEIGHT - y);
  uint16_t *buf = display.acquireBuffer();             // 11.5 KB internal DMA SRAM
  renderBand(buf, y, h);                               // Write big-endian RGB565 pixels
  display.sendBuffer(0, y, jc3636::Display::WIDTH, h); // Non-blocking QSPI DMA
}
display.waitIdle();
```

### LVGL 8 & LVGL 9

Include `<adapters/jc3636_lvgl.h>` after `<lvgl.h>` — see [`examples/05_lvgl_demo`](examples/05_lvgl_demo/05_lvgl_demo.ino).

---

## API at a Glance

<details>
<summary><b>Display, Touch & Shared I2C0 methods</b></summary>

| Class | Key Methods |
|---|---|
| `jc3636::Display` | `begin(cfg)`, `acquireBuffer()`, `sendBuffer(x, y, w, h)`, `waitIdle()`, `pushRect(...)`, `fillRect(...)`, `fillScreen(c)`, `drawDot(...)`, `drawCalibrationPattern()`, `setRotation(0..3)`, `setGap(gx, gy)`, `setBrightness(0..255)`, `setPower(on)`, `stats()` |
| `jc3636::Touch` | `attachDisplay(&display)`, `begin(cfg)`, `read(pt)`, `getVelocity(vx, vy)`, `clearHistory()`, `addI2CDevice(addr, hz)`, `i2cReadReg(...)`, `i2cWriteReg(...)` |
| `jc3636::color` | `rgb565(r, g, b)`, `BLACK`, `WHITE`, `RED`, `GREEN`, `BLUE`, `YELLOW`, `CYAN`, `MAGENTA`, `ORANGE` |

</details>

---

## Examples

| Example | Description |
|---|---|
| [`01_basic_graphics`](examples/01_basic_graphics/01_basic_graphics.ino) | RGB565 color verification, async DMA radial gradient, 0°/180° calibration with `gap_y = 2`. |
| [`02_touch_paint`](examples/02_touch_paint/02_touch_paint.ino) | Live finger painting + smooth swipe/fling velocity (`px/s`) over Serial. |
| [`03_rotation_backlight`](examples/03_rotation_backlight/03_rotation_backlight.ino) | Interactive Serial console (`r 0/2`, `g x y`, `b 0..255`, `p 0/1`) + touch alignment test. |
| [`04_benchmark_fps`](examples/04_benchmark_fps/04_benchmark_fps.ino) | 3-part QSPI DMA throughput & animation smoothness benchmark (`FPS`, `p50/p95/p99/max`, `jitter`). |
| [`05_lvgl_demo`](examples/05_lvgl_demo/05_lvgl_demo.ino) | Drop-in LVGL 8 / LVGL 9 integration via `adapters/jc3636_lvgl.h`. |

---

## Credits & License

Originally developed and hardware-verified by **presetslrdev** while porting the GUITION JC3636W518 to [PopkaStudio](https://github.com/PopaSpinka/PopkaStudio) (MIT), then extracted into a standalone, framework-agnostic driver.

Released under the [MIT License](LICENSE).
