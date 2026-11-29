# Radiowecker AI 2.0 — 5" edition

Radio alarm clock firmware for the **Makerfabs Matouch ESP32-S3 Parallel TFT with Touch 5"** (E32S3RGB5),
built with PlatformIO + Arduino + LVGL 9 + LovyanGFX. All user data (WiFi, stations, alarms, weather cache,
assets, MP3s) lives on the SD card. The code is migrated from the 4.3" Radiowecker project
(`reference-project/`, not part of the repository) and adapted to this board.

- Manufacturer repo: <https://github.com/Makerfabs/Matouch_ESP32-S3_Parallel_TFT_with_Touch_5>
- Manufacturer wiki: <https://wiki.makerfabs.com/Matouch_ESP32-S3_Parallel%20_TFT_with_Touch_5%27%27.html>

## Features

- **Big touchscreen clock** — 800×480, custom large fonts, German weekday/date, "next alarm" line, brightness settings.
- **Multiple alarms** — per-alarm time, weekday mask, sound source (internet radio station or SD-card MP3) and volume;
  master on/off switch, snooze, skip-next, maximum alarm duration.
- **Internet radio** — ICY/MP3 streams over WiFi to the I2S amplifier; station list in `stations.json`.
- **Local MP3 playback** from the SD card (`/music/`), also as alarm fallback when a stream fails.
- **Weather panel** with cached forecast and icons; **environment sensors** (SGP30, SHT31) if connected.
- **WiFi + OTA** — connects with `wifi.json`, captive-portal setup when there are no credentials,
  ArduinoOTA at `<deviceName>.local`.
- **Web interface** on port 80 (single-page app from SD `/www/`): alarms, settings, stations, weather, NTP sync, reboot.
- **NTP time** with CET/CEST handling; on-device settings UI with German QWERTZ keyboard.

## Hardware

| Component | Details |
|-----------|---------|
| MCU | ESP32-S3-WROOM-1-N16R8: 16 MB flash, 8 MB OPI PSRAM, WiFi + Bluetooth 5 |
| Display | 5" IPS, 800×480, RGB565 parallel, 15 MHz pixel clock |
| Touch | GT911, 5-point capacitive, I2C |
| USB | 2× USB-C: CP2104 UART bridge (flashing / serial monitor) and native USB |
| Storage | microSD slot, SD_MMC 1-bit |
| Extras | Flash + reset buttons, Mabee connectors (1× I2C, 1× GPIO), onboard I2S speaker amplifier |

### Pin assignment

| Function | GPIO | Status |
|----------|------|--------|
| RGB control | DE 40, VSYNC 41, HSYNC 39, PCLK 42 | verified |
| RGB red R0–R4 | 45, 48, 47, 21, 14 | verified |
| RGB green G0–G5 | 5, 6, 7, 15, 16, 4 | verified |
| RGB blue B0–B4 | 8, 3, 46, 9, 1 | verified |
| Touch (I2C_NUM_1) | SDA 17, SCL 18, RST 38, INT not connected (polled); GT911 address is **0x14 or 0x5D and changes between boots** (probed at startup); coordinates flipped 180° | verified |
| Backlight (PWM) | 10, **inverted** (duty 0 = brightest) | verified |
| microSD (SD_MMC 1-bit) | CMD 11, CLK 12, D0 13 | verified |
| I2S audio | DOUT 19, BCLK 20, LRC 2 (GPIO 19/20 are the native-USB pins, USB CDC stays off) | verified |
| Mabee I2C sensors | SDA 17, SCL 18 (shared with the touch controller), SGP30 0x58, SHT31 0x44 (one combined unit, needs a steady 3.3 V supply) | verified (both sensors work) |

### Notes on the hardware

- **Backlight:** active-low PWM. The minimum usable level is **10** (of 255, about 40 of 1023); below that the screen goes (nearly) black.
- **Power:** during MP3 playback the board draws enough current to **brown out on weak USB ports or thin cables**
  (random crashes, resets, wrong I2S rates). Use a good cable and a 5 V / ≥ 2 A supply; OTA lets you flash without the PC connection.
- **Mabee I2C bus:** the SGP30 (0x58) and SHT31 (0x44) share the bus with the touch controller and need a steady **3.3 V** supply; with an
  under-voltage the SHT31 answers on the bus but returns invalid measurements (temperature and humidity show `--`). Do not copy `/iaq_baseline.json` from another sensor:
  a foreign baseline makes the SGP30 report wrong CO₂/TVOC values for hours. `http://<deviceName>.local/api/sensors` shows an I2C scan and
  raw sensor data for diagnosis.
- **Display glitch while audio plays:** the RGB panel is scanned from PSRAM, and the MP3 decoder competed for that bus.
  What fixed it (alarm-panel test, mp3 playing: only a barely visible glitch left):
  - The libmad decoder state (~35 KB, a plain `malloc` that lands in PSRAM above 16 KB) is now allocated in internal RAM (`AudioPlayer::_newMp3`). Diagnostic runs showed the glitch comes from the decoding itself, not from I2S output and not from the alarm panel's redraws.
  - LVGL renders into a 32 KB internal-RAM draw buffer instead of 2 × 160 KB in PSRAM (`DisplayManager.cpp`). A larger buffer left only ~10 KB of internal heap during an alarm; this size keeps ~43 KB free.
  - The vertical back porch is 40 lines (`include/lgfx_config.h`): 8 and 24 were worse, 100 was worse again.
  - 15 MHz pixel clock. LovyanGFX divides 240 MHz, so only 16 / 15 / 12 MHz give a clean clock: 12 MHz makes the panel show its colour test pattern, 14 MHz (fractional divider) did so after a cold power-up, 16 MHz glitches more.

  No effect (not used): SD read-ahead buffer, mounting the SD card from a core-0 task. The VSYNC interrupt cannot be given a higher priority
  (`esp_intr_alloc` returns `ESP_ERR_NOT_FOUND` for every level 2/3, IRAM or exclusive request).
  `http://<deviceName>.local/api/display` shows the VSYNC interrupt count and jitter (`?reset=1` clears them).

## Software stack

The code runs on the stack of the reference project: **espressif32 5.4.0 / arduino-esp32 2.0.17** (environment `matouch5_legacy`).
Newer arduino-esp32 3.x (pioarduino) showed a much worse display glitch during playback.

| Library | Version | Purpose |
|---------|---------|---------|
| lovyan03/LovyanGFX | 1.2.7 | RGB panel driver + backlight PWM |
| lvgl/lvgl | 9.2.2 | UI (`include/lv_conf.h`, PSRAM allocator in `src/display/lv_alloc.cpp`) |
| earlephilhower/ESP8266Audio | 1.9.9 | MP3 decoding, ICY streaming, I2S output |
| bblanchon/ArduinoJson | 7.x | SD card configuration files |
| Adafruit SGP30 / SHT31 / BusIO | | TVOC & eCO2, temperature & humidity |

The touch controller is polled manually over `Wire1` in `DisplayManager` (no touch library).

## Project structure

```
include/
├── HardwareConfig.h    ← all pin / address definitions
├── lgfx_config.h       ← LovyanGFX LGFX class (RGB panel + backlight)
├── lv_conf.h           ← LVGL 9.2.2 configuration
├── lv_alloc.h
└── sd_compat.h         ← maps the reference code's `SD` onto SD_MMC
scripts/
├── patch_lvgl.py           ← stubs ARM-only assembly in LVGL (needed on Xtensa)
└── patch_esp8266audio.py   ← stubs the unused PDM output (only needed on ESP-IDF 5)
src/
├── main.cpp                ← setup / loop, wiring of all modules
├── config.h, AppConfig.*   ← defaults and /config.json handling
├── serial_safe.h           ← mutex-protected Serial output
├── alarm/                  ← AlarmManager (scheduling, snooze, skip, /alarms.json)
├── audio/                  ← AudioPlayer (own task on Core 0), StationsList
├── display/                ← DisplayManager (LovyanGFX + LVGL + touch), screens, keyboard, fonts
├── network/                ← NetworkManager (WiFi + captive portal), OtaManager
├── sensors/                ← SensorManager (SGP30, SHT31)
├── time/                   ← TimeManager (NTP)
├── weather/                ← WeatherManager
└── web/                    ← WebUiServer (REST API + SPA from SD)
partitions.csv          ← 16 MB: OTA×2 + LittleFS
platformio.ini          ← envs matouch5_legacy (default), matouch5_legacy_ota, matouch5 / matouch5_ota (pioarduino, unmaintained)
.claude/tools/build.ps1 ← build / upload / monitor helper
```

## SD card

Copy the contents of the `SD/` folder to a FAT32 card (the folder is git-ignored so credentials are never committed):

| File / folder | Purpose |
|---------------|---------|
| `/config.json` | device name (`deviceName`, also the network hostname, e.g. `radiowecker5` → `radiowecker5.local`), brightness, snooze, fallback sound, sensor offsets |
| `/wifi.json` | `ssid`, `password`, `security`, `hidden` |
| `/stations.json`, `/alarms.json`, `/weather.json` | radio stations, alarms, weather settings / cache |
| `/music/*.mp3` | local alarm sounds and test tracks |
| `/assets/` | fonts and weather icons |
| `/www/` | the web interface (HTML / CSS / JS) |

## Build, upload, monitor

Use the helper script (it wraps `pio`, stops a running serial monitor before a USB upload and
returns pio's exit code). The system execution policy usually blocks scripts, so run it with `-ExecutionPolicy Bypass`:

```powershell
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1                                          # build (matouch5_legacy)
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target upload                           # flash over USB (CP2104)
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target upload -Environment matouch5_legacy_ota   # flash over WiFi
powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target monitor                          # serial monitor, 115200
```

- Add `-LogFile build_out.txt` to also write the output to a UTF-8 log file.
- The build prints a harmless `esp_idf_size: error: unrecognized arguments: --ng` line; check for `[build.ps1] SUCCESS`.
- Serial output goes through the CP2104 UART bridge (not native USB CDC). To reset the board, pull **DTR low and back high**.

### OTA (over-the-air) flashing

- The device joins the WiFi from `/wifi.json` and announces itself as `<deviceName>.local` (port 3232, no password).
- The first firmware that contains WiFi/OTA must be flashed over USB; afterwards use `matouch5_legacy_ota`.
- If the name does not resolve, pass the IP: `build.ps1 -Target upload -Environment matouch5_legacy_ota -UploadPort 192.168.x.y`.
- A firmware that crashes before reaching the main loop cannot be fixed over OTA: connect the board to the PC and flash over USB.

### Toolchain notes

- PlatformIO's own Python environment must use `click<8.2` (`~\.platformio\penv\Scripts\python.exe -m pip install "click<8.2"`);
  click 8.3 breaks esptool 5 in the bootloader step.
- `build.ps1` forces UTF-8 for Python output; esptool's progress bar otherwise crashes on piped output and uploads hang.
- Only one program can hold the COM port: close any other serial monitor before a USB upload.
- `matouch5_legacy` (framework 2.0.17) and `matouch5` (pioarduino, framework 3.2.1) share the same framework package folder; building
  both alternately makes PlatformIO re-install it. Use only `matouch5_legacy` for development.
