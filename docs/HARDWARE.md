# GUITION JC3636W518 Hardware Notes

> [← Back to README](../README.md) · [Русский README](../README.ru.md) · [Before vs After](BEFORE_AFTER.md)

Hardware findings verified directly on **GUITION JC3636W518** silicon and the official vendor schematic (`2_S3R8.pdf` and `4_LCD.pdf`).

---

## 1. SoC & Onboard Hardware

| Component | Specification | Notes |
|---|---|---|
| **MCU** | `ESP32-S3R8` | Dual-core Xtensa LX7 @ 240 MHz |
| **Flash** | `16 MB` QIO | Recommended mode: `qio` |
| **PSRAM** | `8 MB` Octal (OPI) | Recommended mode: `opi` |
| **USB** | Native USB-JTAG / CDC | `USBMode=hwcdc,CDCOnBoot=cdc` |
| **microSD** | `SD_MMC` | `CLK = 3`, `CMD = 4`, `D0 = 2` |
| **Audio DAC** | `PCM5100A` (I2S) | Line-out DAC only (no hardware volume codec, no mic) |
| **Power & Sensors** | USB-powered only | No battery charger/fuel-gauge IC, no PWR button, no IMU, no RTC |

---

## 2. ST77916 QSPI Display

| Parameter | Value |
|---|---|
| **Resolution** | `360 × 360` round IPS |
| **SPI Host & Clock** | `SPI2_HOST`, **40 MHz** verified stable (`0 / 9,300` DMA timeouts) |
| **Pins** | `SCLK = 9`, `CS = 10`, `SD0..SD3 = 11..14`, `RST = 47`, `BL = 15` |
| **Backlight** | Active-high LEDC PWM (`1220 Hz`, 10-bit resolution) |
| **QSPI Command Word** | 32-bit word: opcode in bits `31..24` (`0x02` 1-line cmd/param, `0x32` 4-line quad pixel), ST77916 command in bits `15..8` |

> [!IMPORTANT]
> **Three hardware quirks you must account for on this board:**
> 1. **`LCD_TE` is unwired:** The net exists on the FPC connector and schematic label, but it is **not connected to any ESP32-S3 GPIO**. Do not configure hardware TE wait loops — use async internal-SRAM DMA bands instead.
> 2. **180° vertical offset (`gap_y = 2`):** The active visible glass is shifted by 2 rows relative to controller GRAM. At `MADCTL = 0xC0` (`180°`), apply `gap_y = 2` to `RASET` (handled automatically by `Display::setRotation(2)`).
> 3. **RGB565 is big-endian:** High byte first. Writing `0xFFE0` without byte-swap displays pink (`0xE0FF`) instead of yellow. Use `jc3636::rgb565(r, g, b)` or `__builtin_bswap16()`.

---

## 3. CST816S Touch Controller

| Parameter | Value |
|---|---|
| **Bus & Address** | `I2C0` (`SDA = 7`, `SCL = 8`), `400 kHz`, 7-bit address `0x15` |
| **Control Pins** | `TP_RST = 40`, `TP_INT = 41` |
| **Touch Block** | Register `0x01` (6 bytes: gesture, finger count, 12-bit big-endian X, 12-bit big-endian Y) |
| **Anti-Sleep Register** | Write **`0xFE = 0xFF`** at init to disable auto-sleep and prevent dropped first taps |
| **Polling Strategy** | Poll at **3 ms** for instant finger lift-off; decimate velocity samples every **10 ms** into an 8-sample ring buffer (80 ms window) |
