<div align="center">

# JC3636W518-Driver

**Быстрый, лёгкий и универсальный драйвер дисплея ST77916 (QSPI) и тача CST816S (I2C) для платы GUITION JC3636W518**

[![License: MIT](https://img.shields.io/badge/License-MIT-22C55E.svg)](LICENSE)
[![MCU: ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3R8-38BDF8.svg)](docs/HARDWARE.md)
[![ESP-IDF: 5.1+](https://img.shields.io/badge/ESP--IDF-5.1%2B-A78BFA.svg)](#установка)
[![Arduino: 3.x](https://img.shields.io/badge/Arduino--ESP32-3.x-0EA5E9.svg)](#установка)
[![LVGL: 8 & 9](https://img.shields.io/badge/LVGL-8%20%26%209-F59E0B.svg)](#lvgl-8-и-lvgl-9)
[![Dependencies: 0](https://img.shields.io/badge/Зависимости-0-10B981.svg)](#до-и-после)

[English README](README.md) · [Замеры FPS](#реальные-замеры-на-одном-железе) · [До и После](docs/BEFORE_AFTER.md) · [Схема и железо](docs/HARDWARE.md) · [Примеры](#примеры)

<br/>

<img src="docs/assets/jc3636w518-device.png" alt="GUITION JC3636W518 — круглый 1.85-дюймовый 360x360 ESP32-S3 дисплей" width="380"/>

*1.85″ 360 × 360 Round IPS · ST77916 QSPI @ 40 МГц · Тач CST816S · Без привязки к UI-фреймворкам*

</div>

---

## Главное в цифрах

- **+64% к FPS анимации и в 4× ниже джиттер** — асинхронный конвейер с 2 буферами во внутренней DMA-SRAM (`23 КБ`) совмещает рендер на CPU с передачей по QSPI 40 МГц (`0` таймаутов на `9 300` передач).
- **В 22.5× легче официального пакета** — **8 файлов, 1 177 строк (36 КБ)** против 134 файлов, 21 865 строк (810 КБ) и **ноль внешних зависимостей**.
- **Проверено на реальной плате** — поворот `180°` с авто-компенсацией `gap_y = 2 px`, отключённый автосон CST816S (`0xFE = 0xFF`), опрос 3 мс и плавный расчёт скорости свайпа (`getVelocity()`).
- **Универсальность** — написан на современных API ESP-IDF 5.1+ (`esp_lcd_panel_io_spi`, `driver/i2c_master`, `driver/ledc`) и работает в **Arduino**, **PlatformIO**, **ESP-IDF** и **LVGL 8 / 9**.

---

## Реальные замеры на одном железе

<p align="center">
  <img src="docs/assets/comparison-infographic.svg" alt="Инфографика сравнения JC3636W518-Driver и официального ESP32_Display_Panel" width="100%"/>
</p>

Оба драйвера собраны на одном тулчейне (`esp32:esp32 3.3.11`, 40 МГц QSPI, полосы по 16 строк во внутренней DMA-SRAM) и по очереди прошиты на **одну и ту же плату GUITION JC3636W518** с одинаковым 3-этапным тестом ([`04_benchmark_fps`](examples/04_benchmark_fps/04_benchmark_fps.ino)):

| Тест | Официальный `ESP32_Display_Panel 0.1.7` | `JC3636W518-Driver` | Прирост |
|---|---:|---:|:---:|
| **Анимация 360×360** *(180 кадров, CPU + DMA)* | `17.4 FPS` · `57.45 мс` · **`jitter 4.00 мс`** | **`28.5 FPS`** · `35.05 мс` · **`jitter 1.00 мс`** | **`+64% FPS` · в `4×` плавнее** |
| **Заливка 360×360** *(120 кадров, 259 КБ/кадр)* | `43.5 FPS` · `23.00 мс` · `10.75 МБ/с` | **`58.8 FPS`** · `17.00 мс` · `14.54 МБ/с` | **`+35% FPS`** |
| **Виджет 120×120** *(300 кадров, 29 КБ)* | `125.0 FPS` · `8.00 мс` · `3.43 МБ/с` | **`333.2 FPS`** · `3.00 мс` · `9.15 МБ/с` | **`2.67× FPS`** |
| **Надёжность DMA** | Блокирующий опрос шагом 1 мс | **`0` таймаутов / `9 300` передач** | **Без фризов** |
| **Размер скетча** *(Flash / Global RAM)* | `351 671 Б` / `24 624 Б` | **`347 271 Б`** / **`24 440 Б`** | **`-4.4 КБ` Flash** |

> [!TIP]
> Сырые логи Serial, разбор `p50`/`p95`/`p99`/`max` и техническое объяснение разницы — в [docs/BEFORE_AFTER.md](docs/BEFORE_AFTER.md).

---

## До и После

| Область | Официальный `ESP32_Display_Panel` | `JC3636W518-Driver` |
|---|---|---|
| **Объём кода** | **134 файла · 21 865 строк · 810 КБ** (нужна `ESP32_IO_Expander`) | **8 файлов · 1 177 строк · 36 КБ** (`-94%` файлов, **0 зависимостей**) |
| **Поворот на 180°** | Через тяжёлую обвязку `ESP_Panel` / LVGL | **`setRotation(2)`** сам ставит `gap_y = 2 px` и переворачивает тач |
| **Тач CST816S** | Автосон «съедает» первые касания; рваная скорость свайпов | **Антисон (`0xFE = 0xFF`)**, опрос 3 мс, децимация 10 мс (`getVelocity()`) |
| **Шина I2C** | Устаревший `driver/i2c.h` (конфликт с IDF 5.x) | Современный **`driver/i2c_master.h`** + потокобезопасный доступ к I2C0 |
| **DMA и `LCD_TE`** | Блокирующая отправка; расчёт на TE или PSRAM | По схеме **`LCD_TE` не разведён**; асинхронные 2–4× буферы в DMA-SRAM |
| **Порядок байт RGB565** | Легко перепутать цвета (`0xFFE0` выглядит розовым) | Проверенные big-endian хелперы `jc3636::rgb565(r, g, b)` и `color::*` |

---

## Распиновка (проверено по схеме)

Все пины подтверждены по схеме платы (`2_S3R8.pdf`, `4_LCD.pdf`) и на реальном устройстве. Любой пин переопределяется через `-D` флаги до `#include <JC3636W518.h>` (см. [src/jc3636_pins.h](src/jc3636_pins.h)).

| Подсистема | Сигнал | GPIO | Примечание |
|---|---|---:|---|
| **Дисплей ST77916 (QSPI)** | `SCLK` / `CS` | `9` / `10` | `SPI2_HOST`, 40 МГц |
| | `SD0` / `SD1` / `SD2` / `SD3` | `11` / `12` / `13` / `14` | 32-битное слово команды (`0x02` cmd, `0x32` quad pixel) |
| | `RST` / `BL` | `47` / `15` | Подсветка PWM LEDC (1220 Гц, 10 бит) |
| | `TE` | *не разведён* | Не подключён ни к одному GPIO ESP32-S3 на плате |
| **Тач CST816S (I2C0)** | `SDA` / `SCL` | `7` / `8` | 400 кГц, адрес `0x15` |
| | `TP_RST` / `TP_INT` | `40` / `41` | Опрос 3 мс; автосон отключён (`0xFE = 0xFF`) |
| **Прочее** | `BOOT` | `0` | Кнопка на плате |
| | `SD_MMC` (`CLK` / `CMD` / `D0`) | `3` / `4` / `2` | Слот microSD |

---

## Установка

<details open>
<summary><b>Arduino IDE / arduino-cli</b></summary>

Склонируйте или скачайте репозиторий в `Arduino/libraries/JC3636W518-Driver` и выберите настройки платы:

| Параметр | Рекомендуемое значение |
|---|---|
| **Плата** | `ESP32S3 Dev Module` (`esp32:esp32:esp32s3`) |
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
<summary><b>ESP-IDF (5.1+, без Arduino)</b></summary>

Поместите репозиторий в `components/JC3636W518-Driver` — `CMakeLists.txt` и `idf_component.yml` уже настроены.

</details>

---

## Быстрый старт

```cpp
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;
jc3636::Touch touch;

void setup() {
  display.begin();                   // 40 МГц QSPI, 2 внутренних DMA-буфера
  display.setRotation(2);            // Поворот 180° (авто-компенсация gap_y=2 px)

  touch.attachDisplay(&display);     // Координаты тача автоматически поворачиваются за дисплеем
  touch.begin();                     // CST816S на I2C0 с отключённым автосном

  display.drawCalibrationPattern();  // Калибровочная сетка 360x360
}

void loop() {
  jc3636::TouchPoint pt;
  if (touch.read(pt)) {
    display.drawDot(pt.x, pt.y, jc3636::color::YELLOW, 5);
  }
  delay(4);
}
```

### Асинхронный рендер полосами (максимум FPS)

```cpp
const int rows = display.bandRows();
for (int y = 0; y < jc3636::Display::HEIGHT; y += rows) {
  const int h = min(rows, jc3636::Display::HEIGHT - y);
  uint16_t *buf = display.acquireBuffer();             // 11.5 КБ во внутренней DMA-SRAM
  renderBand(buf, y, h);                               // Пишем big-endian RGB565
  display.sendBuffer(0, y, jc3636::Display::WIDTH, h); // Неблокирующая отправка по QSPI DMA
}
display.waitIdle();
```

### LVGL 8 и LVGL 9

Подключите `<adapters/jc3636_lvgl.h>` после `<lvgl.h>` — готовый пример в [`examples/05_lvgl_demo`](examples/05_lvgl_demo/05_lvgl_demo.ino).

---

## Краткий справочник API

<details>
<summary><b>Методы Display, Touch и общей шины I2C0</b></summary>

| Класс | Основные методы |
|---|---|
| `jc3636::Display` | `begin(cfg)`, `acquireBuffer()`, `sendBuffer(x, y, w, h)`, `waitIdle()`, `pushRect(...)`, `fillRect(...)`, `fillScreen(c)`, `drawDot(...)`, `drawCalibrationPattern()`, `setRotation(0..3)`, `setGap(gx, gy)`, `setBrightness(0..255)`, `setPower(on)`, `stats()` |
| `jc3636::Touch` | `attachDisplay(&display)`, `begin(cfg)`, `read(pt)`, `getVelocity(vx, vy)`, `clearHistory()`, `addI2CDevice(addr, hz)`, `i2cReadReg(...)`, `i2cWriteReg(...)` |
| `jc3636::color` | `rgb565(r, g, b)`, `BLACK`, `WHITE`, `RED`, `GREEN`, `BLUE`, `YELLOW`, `CYAN`, `MAGENTA`, `ORANGE` |

</details>

---

## Примеры

| Пример | Что показывает |
|---|---|
| [`01_basic_graphics`](examples/01_basic_graphics/01_basic_graphics.ino) | Проверка цветов RGB565, плавный радиальный градиент через async DMA, калибровка `0°` / `180°` (`gap_y = 2`). |
| [`02_touch_paint`](examples/02_touch_paint/02_touch_paint.ino) | Рисование пальцем + вывод скорости свайпа (`px/s`) в Serial. |
| [`03_rotation_backlight`](examples/03_rotation_backlight/03_rotation_backlight.ino) | Интерактивная консоль по Serial (`r 0/2`, `g x y`, `b 0..255`, `p 0/1`) + проверка тача. |
| [`04_benchmark_fps`](examples/04_benchmark_fps/04_benchmark_fps.ino) | 3-этапный бенчмарк QSPI DMA и плавности анимации (`FPS`, `p50/p95/p99/max`, `jitter`). |
| [`05_lvgl_demo`](examples/05_lvgl_demo/05_lvgl_demo.ino) | Готовое подключение к LVGL 8 / LVGL 9 через `adapters/jc3636_lvgl.h`. |

---

## Благодарности и лицензия

Драйвер разработан и проверен на реальном железе автором **presetslrdev** в ходе портирования платы GUITION JC3636W518 для [PopkaStudio](https://github.com/PopaSpinka/PopkaStudio) (MIT), после чего выделен в самостоятельную универсальную библиотеку.

Лицензия: [MIT](LICENSE).
