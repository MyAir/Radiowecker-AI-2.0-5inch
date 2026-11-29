# Domain — Migration of the reference project (4.3" Radiowecker-AI-2.0 → this 5" board)

## 2026-11-29 — Approach and result (user: "Migrate the features and functionality from the reference project")
- The reference (`reference-project/Radiowecker-AI-2.0`) targets arduino-esp32 2.0.17 + LVGL 9.2.2 + LovyanGFX 1.2.7 + ESP8266Audio 1.9.9, the stack this project now uses. So the whole `src/` tree was COPIED and adapted, not rewritten
- Copied: `AppConfig`, `config.h`, `serial_safe.h`, `main.cpp`, `alarm/`, `audio/` (AudioPlayer, StationsList), `display/` (MainScreen, AlarmScreen, AlarmSetupScreen, SettingsScreen, GeneralSettingsScreen, DebugScreen, WeatherSettingsPanel, keyboard_de.h, custom fonts `ui_font_ms*.c`), `network/` (WiFiConnector + OtaManager), `sensors/`, `time/` (NTP, CET/CEST), `weather/` (client + icons from SD), `web/` (WebUiServer REST API + SPA from SD `/www`)
- Result: flash ~2.4 MB (37.6 %), RAM 17.5 %; verified remotely via the web API: `/api/status`, `/api/alarms`, `/api/config`, `/api/stations` (8 stations), `/api/weather`, web UI from SD; the user verified screens, a real alarm and snooze, and a cold start
- The pre-migration test app (brightness slider + Play button, my own AudioPlayer/WiFiConnector) is gone; backup in the session folder `files/src_before_migration/`

## 2026-11-29 — Adaptations needed for the 5" board
- **SD**: SPI `SD` → SD_MMC through `include/sd_compat.h`, see `domain/sd-audio.md`
- **Pins** (`include/HardwareConfig.h`): backlight GPIO 10 (was 44), `I2C_SDA_PIN/I2C_SCL_PIN = 17/18` (shared Wire1: touch + Mabee sensors), `I2C_FREQUENCY` 100 kHz (also for touch), sensor addresses, `LIGHT_SENSOR_PIN -1`, `TFT_PCLK_HZ` 15 MHz, `TFT_BRIGHTNESS_MIN` 10 (`BRIGHTNESS_MIN` in `AppConfig.h`, was 47 on the 4.3")
- **Touch**: merged `DisplayManager` (reference OTA/busy/hotspot screens + the GT911 probing/flip code), see `domain/display-graphics.md`
- **Names**: `NET_HOSTNAME`/default device name `radiowecker5`, config.json project marker `radiowecker5`
- **Audio**: `GuardedI2SOutput`, internal-RAM decoder state, no IDF 5 branch (the pioarduino stack was dropped)
- **platformio.ini**: envs `matouch5` / `matouch5_ota`, see `tools/build-toolchain.md`
- Reference main.cpp still does: USB-device disable (`SYSTEM_USB_DEVICE_RST`) + `gpio_reset_pin(19/20)` for I2S, LittleFS mount (partition `littlefs`), blocking `network.connect()` (20 s) before the main screen, hotspot screen without WiFi credentials

## 2026-11-29 — Sensors (Mabee SGP30 + SHT31, ONE combined unit on Wire1 SDA 17 / SCL 18)
- I2C scan: `0x14`/`0x5D` (GT911), `0x44` (SHT31), `0x58` (SGP30). Code and Adafruit library versions are identical to the reference (SHT31 2.2.2, SGP30 2.0.3, BusIO 1.17.4); only the diagnostics, the `sd_compat.h` include and the Wire1 start (now `DisplayManager::_initGT911`) differ
- **SGP30 CO2 2906 ppm / TVOC 5114 ppb = stale baseline**: `SensorManager::restoreBaseline()` loaded `/iaq_baseline.json` copied from the 4.3" board. After `IAQinit()` and moving the file to `.bak`, values were normal (eco2 400-435 ppm within 2 min). Rule: NEVER copy `iaq_baseline.json` between sensors/boards; the device saves a fresh baseline after the 12 h learning period
- **SHT31 nan / `--` = under-voltage of the sensor unit (fixed by the user to 3.3 V)**: symptom = serial-number read OK (status `0x8010`) but every measurement `00 00 81 FF FF FF`, the library returns NaN. Firmware needed no change. Rule: if a sensor misbehaves, measure 3.3 V at the Mabee connector first. Backlight PWM noise was ruled out
- `/api/sensors` (GET, LAN): I2C scan, SHT31 reads/raw frames, SGP30 state/serial/baseline; `?bl=<0..255>` holds the backlight constant, `?deep=1` runs the SHT31 experiment series (leaves the SHT31 unresponsive until its next reset), `?reinit=1` restarts the SGP30 algorithm and moves the baseline file aside
- UI: `MainScreen::updateSensors` shows `--` (grey) instead of `nan`. Without SHT31 data the SGP30 gets no humidity compensation (default 11.57 g/m³). Offsets from the old config.json (temperature -1.7 °C, humidity -4 %RH) apply; raw SHT31 read 28.5 °C / 29 %RH, so the displayed values are ≈26.8 °C / 25 %RH: recalibrate against a reference thermometer on this board

## 2026-11-29 — Open / to verify
- Weather needs the API key/location in `/weather.json` (present on the card); the web API returns the key in clear text on the LAN (reference behaviour)
- Recalibrate the sensor offsets (see above)
