# GUITION JC3636W518 Hardware Notes

Hardware findings verified on real **GUITION JC3636W518** silicon and the vendor schematic (`2_S3R8.pdf` and `4_LCD.pdf`):

## 1. MCU & Memory
- **SoC:** ESP32-S3R8 (dual-core 240 MHz)
- **Flash:** 16 MB QIO
- **PSRAM:** 8 MB Octal (OPI)
- **USB:** Native USB-JTAG/CDC (`USBMode=hwcdc,CDCOnBoot=cdc`)
- **Power:** USB-powered only — no battery charger/fuel-gauge IC, no PWR button, no IMU/motion sensor, no RTC chip.

## 2. ST77916 QSPI Display
- **Resolution:** 360 × 360 round IPS
- **Bus:** Quad-SPI on `SPI2_HOST` (`SCLK=9, CS=10, SD0=11, SD1=12, SD2=13, SD3=14, RST=47`), 40 MHz verified stable.
- **QSPI Command Word:** 32-bit command word with opcode in bits `31..24` (`0x02` for 1-line commands/params, `0x32` for 4-line quad pixel writes) and ST77916 command byte in bits `15..8`.
- **RGB565 Endianness:** Big-endian (high byte first). Writing `0xFFE0` without byte-swap displays pink (`0xE0FF`) instead of yellow. Use `jc3636::rgb565(r, g, b)` or `__builtin_bswap16()`.
- **Tearing Effect (`LCD_TE`):** The `LCD_TE` net exists on the FPC connector and schematic label, but it is **not connected to any GPIO** on the ESP32-S3. Software-paced 60 Hz / async DMA updates run without visible tearing on moving edges.
- **180° Vertical Offset (`gap_y = 2`):** The active visible glass area is offset by 2 rows relative to controller RAM. At `MADCTL = 0xC0` (180°), applying `gap_y = 2` to `RASET` removes the 2 px stale-pixel stripe at the edge.
- **Backlight:** Active-high PWM on `GPIO15` (driven with LEDC 1220 Hz, 10-bit resolution).

## 3. CST816S Touch Controller
- **Bus:** `I2C0` (`SDA=7, SCL=8`, 400 kHz, 7-bit address `0x15`), `TP_RST=40`, `TP_INT=41`.
- **Registers:** Touch block starts at `0x01` (6 bytes: gesture, finger count, 12-bit X big-endian, 12-bit Y big-endian).
- **Anti-Sleep:** Writing `0xFF` to register `0xFE` disables automatic sleep, preventing dropped first touches and sluggish wake-up during fast swipes.
- **History Decimation:** Polling at 3 ms detects finger release immediately, while storing velocity samples every 10 ms across an 8-sample ring buffer spans 80 ms for accurate fling speed.

## 4. Other Onboard Peripherals
- **microSD:** `SD_MMC` (`CLK=3, CMD=4, D0=2`).
- **Audio DAC:** `PCM5100A` I2S DAC (no hardware volume codec, no microphone).
