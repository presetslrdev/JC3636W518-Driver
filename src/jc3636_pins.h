// jc3636_pins.h — Hardware pinout and panel constants for GUITION JC3636W518 (ESP32-S3R8).
// Verified against vendor schematics (2_S3R8.pdf and 4_LCD.pdf).
// Every macro can be overridden via build flags before including <JC3636W518.h>.
#pragma once

// ---------- Panel geometry ----------
#ifndef JC3636_WIDTH
#define JC3636_WIDTH 360
#endif
#ifndef JC3636_HEIGHT
#define JC3636_HEIGHT 360
#endif

// Panel active area is shifted vertically by 2 px relative to ST77916 controller RAM.
// Upright (0 deg): hidden behind the round bezel. Flipped (180 deg): enters visible area unless compensated.
#ifndef JC3636_PANEL_GAP_180
#define JC3636_PANEL_GAP_180 2
#endif

#ifndef JC3636_PANEL_X_OFFSET
#define JC3636_PANEL_X_OFFSET 0
#endif

// ---------- QSPI Display (ST77916 on SPI2_HOST) ----------
// Note: LCD_TE is NOT wired to any GPIO on this PCB (unconnected stub on MCU schematic sheet).
#ifndef JC3636_PIN_LCD_SCLK
#define JC3636_PIN_LCD_SCLK 9
#endif
#ifndef JC3636_PIN_LCD_CS
#define JC3636_PIN_LCD_CS 10
#endif
#ifndef JC3636_PIN_LCD_SD0
#define JC3636_PIN_LCD_SD0 11
#endif
#ifndef JC3636_PIN_LCD_SD1
#define JC3636_PIN_LCD_SD1 12
#endif
#ifndef JC3636_PIN_LCD_SD2
#define JC3636_PIN_LCD_SD2 13
#endif
#ifndef JC3636_PIN_LCD_SD3
#define JC3636_PIN_LCD_SD3 14
#endif
#ifndef JC3636_PIN_LCD_RST
#define JC3636_PIN_LCD_RST 47
#endif
#ifndef JC3636_PIN_LCD_BL
#define JC3636_PIN_LCD_BL 15  // Active-high PWM backlight
#endif

// ---------- Touch (CST816S on I2C0) ----------
#ifndef JC3636_PIN_TP_SDA
#define JC3636_PIN_TP_SDA 7
#endif
#ifndef JC3636_PIN_TP_SCL
#define JC3636_PIN_TP_SCL 8
#endif
#ifndef JC3636_PIN_TP_RST
#define JC3636_PIN_TP_RST 40
#endif
#ifndef JC3636_PIN_TP_INT
#define JC3636_PIN_TP_INT 41
#endif
#ifndef JC3636_TOUCH_ADDR
#define JC3636_TOUCH_ADDR 0x15
#endif

// ---------- Other onboard peripherals (informational) ----------
#ifndef JC3636_PIN_BOOT
#define JC3636_PIN_BOOT 0
#endif
#ifndef JC3636_PIN_SD_CLK
#define JC3636_PIN_SD_CLK 3
#endif
#ifndef JC3636_PIN_SD_CMD
#define JC3636_PIN_SD_CMD 4
#endif
#ifndef JC3636_PIN_SD_D0
#define JC3636_PIN_SD_D0 2
#endif
