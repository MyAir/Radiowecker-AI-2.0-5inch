# Radiowecker AI 2.0 — 5" edition

Firmware for the **Makerfabs Matouch ESP32-S3 Parallel TFT with Touch 5"** (E32S3RGB5),
built with PlatformIO (pioarduino) + Arduino + LVGL 8.

The project is being rebuilt for this board by gradually migrating code from the 4.3" Radiowecker project.
Step 1 (done) is the graphics layer: LVGL 9 + LovyanGFX with a brightness-slider test screen that proves
display, touch and backlight work. The radio alarm clock features will be built on top of it.

- Manufacturer repo: <https://github.com/Makerfabs/Matouch_ESP32-S3_Parallel_TFT_with_Touch_5>
- Manufacturer wiki: <https://wiki.makerfabs.com/Matouch_ESP32-S3_Parallel%20_TFT_with_Touch_5%27%27.html>

## Hardware

| Component | Details |
|-----------|---------|
| MCU | ESP32-S3-WROOM-1-N16R8: 16 MB flash, 8 MB OPI PSRAM, WiFi + Bluetooth 5 |
| Display | 5" IPS, 800×480, RGB565 parallel (16 data lines), 16 MHz pixel clock |
| Touch | GT911, 5-point capacitive, I2C |
| USB | 2× USB-C: CP2104 UART bridge (used for flashing/monitor) and native USB |
| Storage | microSD slot, SD_MMC 1-bit |
| Extras | Flash + reset buttons, Mabee connectors (1× I2C, 1× GPIO) |

### Pin assignment

| Function | GPIO | Status |
|----------|------|--------|
| RGB control | DE 40, VSYNC 41, HSYNC 39, PCLK 42 | verified |
| RGB red R0–R4 | 45, 48, 47, 21, 14 | verified |
| RGB green G0–G5 | 5, 6, 7, 15, 16, 4 | verified |
| RGB blue B0–B4 | 8, 3, 46, 9, 1 | verified |
| Display timing | porches 8, pulse width 4, polarity 0, pclk active-negative | verified |
| Touch (I2C_NUM_1, 400 kHz) | SDA 17, SCL 18, RST 38, INT not connected (polled); GT911 at address **0x14**, coordinates flipped 180° | verified |
| Backlight (PWM) | 10 | verified, **inverted** |
| microSD (SD_MMC 1-bit) | CMD 11, CLK 12, D0 13 | manufacturer demo, untested here |
| I2S audio | DOUT 19, BCLK 20, LRC 2 | manufacturer demo, untested here |

### Backlight behaviour

- The backlight is **active-low**: PWM duty 0 is brightest, maximum duty is dimmest.
  LovyanGFX's `Light_PWM` is configured with `invert = true`, so `setBrightness(255)` is full brightness.
- The **minimum usable level is 10** (of 255, about 40 of 1023). Below that the screen goes (nearly) black,
  so `DisplayManager::setBrightness()` clamps to it and the slider range is 10–255.
- PWM at 5 kHz.

## Software Stack

| Component | Version / purpose |
|-----------|-------------------|
| pioarduino platform | 54.03.21 (arduino-esp32 3.2.1) |
| lovyan03/LovyanGFX | 1.2.7 — RGB panel driver + backlight PWM |
| lvgl/lvgl | 9.2.2 — UI (`include/lv_conf.h`, PSRAM allocator in `src/display/lv_alloc.cpp`) |

The GT911 touch controller is polled manually over `Wire1` in `DisplayManager` (no touch library).

## Project Structure

```
include/
├── HardwareConfig.h    ← all pin/address definitions
├── lgfx_config.h       ← LovyanGFX LGFX class (RGB panel + backlight)
├── lv_conf.h           ← LVGL 9.2.2 configuration
└── lv_alloc.h
scripts/
└── patch_lvgl.py       ← stubs ARM-only assembly in LVGL (needed on Xtensa)
src/
├── main.cpp
└── display/
    ├── DisplayManager.{h,cpp}   ← LovyanGFX + LVGL init, flush, GT911 polling, brightness
    ├── BrightnessScreen.{h,cpp} ← brightness slider test screen
    └── lv_alloc.cpp             ← LVGL allocator (internal RAM, PSRAM fallback)
partitions.csv          ← 16 MB: OTA×2 + LittleFS
platformio.ini          ← env `matouch5`
.claude/tools/build.ps1 ← build/upload/monitor helper
```

## Build, Upload, Monitor

Use the helper script (it wraps `pio`, stops a running serial monitor before upload and
returns pio's exit code). The system execution policy usually blocks scripts, so run it with `-ExecutionPolicy Bypass`:

```powershell
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1                      # build
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target upload       # flash over COM (CP2104)
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target monitor      # serial monitor, 115200
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target clean
```

- Add `-LogFile build_out.txt` to also write the output to a UTF-8 log file.
- The build prints a harmless `esp_idf_size: error: unrecognized arguments: --ng` line; check for `[build.ps1] SUCCESS`.
- To reset the board without reflashing, pull **DTR low and back high** on the serial port.
- Serial output goes through the CP2104 UART bridge (not native USB CDC).

### Toolchain notes

- PlatformIO's own Python environment must use `click<8.2` (`~\.platformio\penv\Scripts\python.exe -m pip install "click<8.2"`);
  click 8.3 breaks esptool 5 in the bootloader step.
- `build.ps1` forces UTF-8 for Python output; esptool's progress bar otherwise crashes on piped output and uploads hang.
- Only one program can hold the COM port: close any other serial monitor before flashing.

## UI

Screens are built directly with the LVGL 9 API in `src/display/` (one class per screen, callbacks wired
in `main.cpp`). `BrightnessScreen` is the current test screen: a slider (10–255) that sets the backlight
through `DisplayManager::setBrightness()`.
