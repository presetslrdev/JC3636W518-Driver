# JC3636W518-Driver

Быстрый, лёгкий и полностью универсальный драйвер дисплея **ST77916 (QSPI)** и тача **CST816S (I2C)** для платы **GUITION JC3636W518** (`ESP32-S3R8`, круглый 1.85″ 360 × 360 IPS).

Написан на современных API ESP-IDF (`esp_lcd_panel_io_spi`, `driver/i2c_master`, `driver/ledc`) **без зависимостей от каких-либо UI-фреймворков** — работает в **Arduino IDE**, **PlatformIO**, **ESP-IDF** и **LVGL 8/9**.

> [English README](README.md) · [Сравнение «До / После»](docs/BEFORE_AFTER.md) · [Аппаратные заметки и схема](docs/HARDWARE.md)

<p align="center">
  <img src="docs/assets/jc3636w518-device.png" alt="GUITION JC3636W518 — круглый 1.85-дюймовый 360x360 ESP32-S3 дисплей" width="420"/>
</p>

---

## Чем лучше стокового драйвера (До / После)

<p align="center">
  <img src="docs/assets/comparison-infographic.svg" alt="Инфографика сравнения JC3636W518-Driver и официального ESP32_Display_Panel" width="100%"/>
</p>

Большинство проектов под **GUITION JC3636W518** начинаются со стокового пакета `ESP32_Display_Panel_JC3636W518`, который тянет за собой тяжёлую прослойку и ряд аппаратных проблем на реальной плате.

| Параметр | До (стоковый `ESP32_Display_Panel`) | После (`JC3636W518-Driver`) |
|---|---|---|
| **Поворот на 180°** | Поддерживается через тяжёлую обвязку `ESP_Panel` / LVGL. | **Встроенный `setRotation(2)`** с автоматической компенсацией аппаратного сдвига матрицы `gap = 2 px` и синхронным переворотом координат тача одним вызовом. |
| **Тач CST816S и свайпы** | Контроллер уходит в автосон в простое — пропускает первые касания и даёт «рваную» скорость свайпов. | **Автосон отключён (`0xFE = 0xFF`)**, фоновый опрос 3 мс для мгновенного отпускания пальца и **кольцевой буфер истории с децимацией 10 мс** (`getVelocity()`). |
| **I2C и совместимость** | Использует устаревший `driver/i2c.h`, конфликтующий с ESP-IDF 5.x / Arduino-ESP32 3.x. | Современный **`driver/i2c_master.h`** (IDF 5.1+) с потокобезопасным общим доступом к I2C0 (`addI2CDevice`, `i2cReadReg`, `i2cWriteReg`). |
| **TE и производительность DMA** | Рассчитывает на TE или блокирующую отправку; DMA из PSRAM упирается в пропускную способность. | По схеме платы подтверждено, что **`LCD_TE` не разведён на GPIO**; используется **2–4 полосных буфера во внутренней DMA-SRAM** (`acquireBuffer()` / `sendBuffer()`) с асинхронным ISR (`40 MHz QSPI`, стабильные 60 FPS). |
| **Порядок байт RGB565** | Легко получить перепутанные цвета (`0xFFE0` жёлтый выглядит розовым). | Готовые big-endian хелперы `jc3636::rgb565(r, g, b)` и `jc3636::color::*`, проверенные на железе. |
| **Вес и универсальность** | **134 файла, 21 865 строк кода (810 КБ)**, жёсткая привязка к `ESP_Panel` и `ESP32_IO_Expander`. | **8 файлов, 1 174 строки (36 КБ — в 22.5× легче)**, ноль внешних зависимостей, работает в **Arduino**, **PlatformIO**, **ESP-IDF** и **LVGL 8/9**. |

Подробное техническое сравнение — в [docs/BEFORE_AFTER.md](docs/BEFORE_AFTER.md).

---

## Распиновка (проверено по схеме платы)

| Подсистема | Сигнал | GPIO | Примечание |
|---|---|---|---|
| **Дисплей (ST77916 QSPI)** | `SCLK` / `CS` | `9` / `10` | `SPI2_HOST`, 40 МГц QSPI |
| | `SD0` / `SD1` / `SD2` / `SD3` | `11` / `12` / `13` / `14` | 32-битное командное слово (`0x02` cmd, `0x32` quad pixel) |
| | `RST` / `BL` | `47` / `15` | Подсветка PWM LEDC (1220 Гц, 10 бит) |
| | `TE` | *(не разведён)* | Не подключён ни к одному GPIO ESP32-S3 на этой плате |
| **Тач (CST816S I2C0)** | `SDA` / `SCL` | `7` / `8` | 400 кГц, адрес `0x15` |
| | `TP_RST` / `TP_INT` | `40` / `41` | Опрос 3 мс; автосон отключён (`0xFE = 0xFF`) |
| **Прочее** | `BOOT` | `0` | Кнопка на плате |
| | `SD_MMC` (`CLK`/`CMD`/`D0`) | `3` / `4` / `2` | Слот microSD |

---

## Быстрый старт

```cpp
#include <Arduino.h>
#include <JC3636W518.h>

jc3636::Display display;
jc3636::Touch touch;

void setup() {
  display.begin();                   // 40 МГц QSPI, 2 внутренних DMA-буфера
  display.setRotation(2);            // Поворот 180° (авто-компенсация gap=2 px)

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

---

## Примеры (`examples/`)

1. **[01_basic_graphics](examples/01_basic_graphics/01_basic_graphics.ino)** — проверка цветов RGB565, плавный радиальный градиент через асинхронный DMA, проверка калибровки на `0°` и `180°` (`gap = 2`).
2. **[02_touch_paint](examples/02_touch_paint/02_touch_paint.ino)** — рисование пальцем + вывод скорости свайпа (`px/s`) в Serial.
3. **[03_rotation_backlight](examples/03_rotation_backlight/03_rotation_backlight.ino)** — интерактивная консоль по Serial (`r 0/2`, `g x y`, `b 0..255`, `p 0/1`) + тест совпадения тача.
4. **[04_benchmark_fps](examples/04_benchmark_fps/04_benchmark_fps.ino)** — замер реального FPS и пропускной способности QSPI DMA (полный экран 360×360 и частичные обновления 120×120).
5. **[05_lvgl_demo](examples/05_lvgl_demo/05_lvgl_demo.ino)** — подключение к LVGL 8 / LVGL 9 через `adapters/jc3636_lvgl.h`.

---

## Благодарности и лицензия

Драйвер разработан и проверен на реальном железе автором **presetslrdev** в ходе портирования платы GUITION JC3636W518 для [PopkaStudio](https://github.com/PopaSpinka/PopkaStudio) (MIT), после чего выделен в самостоятельную универсальную библиотеку.

Лицензия: [MIT](LICENSE).
