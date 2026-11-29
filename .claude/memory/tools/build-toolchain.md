# Toolchain — PlatformIO (verified 2026-11-29)

## 2026-11-29 — Environments and stack: ONLY `matouch5` (USB, default) and `matouch5_ota` (WiFi)
- Stack: espressif32 5.4.0 / arduino-esp32 2.0.17 (ESP-IDF 4.4) / ESP8266Audio 1.9.9 / LovyanGFX 1.2.7 / LVGL 9.2.2 / ArduinoJson 7 / Adafruit SGP30 + SHT31 + BusIO. Flags `-mfix-esp32-psram-cache-issue`, loop task stack 16 kB; board `esp32-s3-devkitc-1`, `qio_opi`, 16 MB, `partitions.csv`; `[common]` in platformio.ini holds the shared settings
- Renamed 2026-11-29 (user: "The code is no longer legacy code") from `matouch5_legacy*`. The earlier pioarduino envs (arduino-esp32 3.2.1) were removed: they no longer compiled and glitched worse; `patch_esp8266audio.py` and the IDF 5 watchdog branch went with them
- `extra_scripts`: `pre:scripts/patch_lvgl.py`, `pre:scripts/patch_lovyangfx.py` (VSYNC counters). Each env has its own `.pio/libdeps/<env>`; a pre-script only patches an installed library, so after deleting a library folder run `pio pkg install -e <env>` first
- Build flags also set `ARDUINO_USB_CDC_ON_BOOT=0` / `ARDUINO_USB_MODE=0`. Full build ~1-4 min, harmless warning: partition `littlefs` has subtype spiffs (0x82)
- If the framework folder is ever damaged: delete `~/.platformio/packages/framework-arduinoespressif32` and rebuild (~3 min re-download)

## 2026-11-29 — Use .claude/tools/build.ps1 (never call pio directly)
- Execution policy blocks `.\build.ps1`; run as: `powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 [-Target run|upload|uploadfs|monitor|clean] [-Environment matouch5|matouch5_ota] [-UploadPort <port|ip>] [-LogFile out.txt]`
- Default env `matouch5`; exits with pio's exit code; prints `[build.ps1] SUCCESS / FAILED`. Wraps the full pio path `%USERPROFILE%\.platformio\penv\Scripts\pio.exe`
- Upload rule (user: "Always flash without asking"): build AND flash autonomously after code changes. Current setup: the board runs on a strong supply and the user said "Uploads must be made via OTA unless you tell me to switch back to serial": flash with `-Environment matouch5_ota` only, and ask the user to connect USB when serial is needed (e.g. boot crash, failed OTA)
- Fixes that were needed (don't regress): `taskkill /IM pio.exe` does not free COM3, so a monitor is killed by PID (Get-CimInstance command-line match); penv needs `click<8.2` (`penv\Scripts\python.exe -m pip install "click<8.2"`, esptool 5 crashes in the bootloader step otherwise); UTF-8 forced (`PYTHONUTF8=1`, `[Console]::OutputEncoding`) because the esptool progress bar crashes on piped cp1252 output and hangs the upload; `$ErrorActionPreference = Continue` around the pio call (PS 5.1 turns pio stderr warnings into errors); build output always shows a harmless `esp_idf_size: error: unrecognized arguments: --ng`

## 2026-11-29 — OTA upload and USB recovery (verified)
- OTA: `-Target upload -Environment matouch5_ota` (`radiowecker5.local`, port 3232); details in `domain/network-ota.md`. Without serial, verify with `/api/status` (uptime) and what the user sees
- A failed OTA (stalls at 20-78 %, board reboots) happened with the broken `-D LCD_ISR_HIGH_PRIORITY` build. Recovery over USB: `-Target upload -Environment matouch5 -UploadPort COM3` works at 921600 (115200 as fallback; esptool `flash_id` at 115200 is a quick link test). The user must connect the board to the PC first

## 2026-11-29 — Hardware reset and reading serial output
- Reset: pull DTR low and then back high on COM3 (CP2104 bridge), no reset button or replug needed
- Non-interactive capture: pyserial from `penv\Scripts\python.exe` with `serial.Serial('COM3', 115200, timeout=0.2)`; pulse RTS to reset, read N seconds, print; set `PYTHONUTF8=1` and print `out.decode('ascii','replace')` (boot ROM bytes crash `print` on cp1252); the port must be free and the script must not be left running; for spammy logs print only the first ~70 lines and grep for `[SD]|[Audio]|[Touch]`. Opening the port resets the board (it also resets any runtime setting)
