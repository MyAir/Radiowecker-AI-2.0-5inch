# Toolchain — PlatformIO / pioarduino (verified 2026-11-29)

## 2026-11-29 — Use .claude/tools/build.ps1 (never call pio directly)
- Execution policy blocks `.\build.ps1`; run as: `powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 [-Target run|upload|uploadfs|monitor|clean] [-LogFile build_out.txt]`
- Default env `matouch5`; exits with pio's exit code; prints `[build.ps1] SUCCESS / FAILED`
- Upload stops running serial monitors by PID (command line match `device monitor` / `-t monitor`) before flashing; verified working
- Upload rule (updated 2026-11-29, user: "Always flash without asking"): build AND flash autonomously after code changes; no need to ask for a go-ahead first. Supersedes the earlier "never upload without explicit go-ahead"
- Why: script wraps full pio path `%USERPROFILE%\.platformio\penv\Scripts\pio.exe`, project-root cd, COM-port freeing

## 2026-11-29 — Fixes that were needed (all applied, don't regress)
- `taskkill /IM pio.exe` does NOT free COM3: monitor runs as platformio.exe + python.exe → kill by PID via `Get-CimInstance Win32_Process` command-line match instead
- penv had click 8.3.3 → esptool 5.x (pioarduino) crashed in bootloader.bin step (`ParamType.get_metavar() missing ... 'ctx'`); fixed with `penv\Scripts\python.exe -m pip install "click<8.2"` (click 8.1.8). Re-apply if PlatformIO upgrades penv and the error returns
- esptool progress bar prints Unicode; with piped stdout (cp1252) it crashes and the upload hangs for minutes → script sets `PYTHONUTF8=1`, `PYTHONIOENCODING=utf-8`, `[Console]::OutputEncoding` UTF-8
- With `$ErrorActionPreference="Stop"` PS 5.1 turns pio's stderr warnings into terminating errors in `-LogFile` mode → script sets `Continue` around the pio call
- Initial upload hang was also caused by a serial monitor (`platformio device monitor`) holding COM3 (PermissionError 13); build.ps1 now stops it automatically
- Build output always shows a harmless `esp_idf_size: error: unrecognized arguments: --ng` line; the build still succeeds (check exit code / SUCCESS line)

## 2026-11-29 — OTA workflow while the board is on the strong power supply (user setup)
- Board now sits on the strong supply, NOT connected to the PC: serial output is unavailable. Flash only with OTA (`-Environment matouch5_ota`); do not use `-Target upload` over USB or serial capture unless the user says the board is back on the PC USB. Tell the user when a USB connection is needed (e.g. a firmware without WiFi/OTA, or a boot crash that needs the serial log)
- Without serial, verify with `Test-Connection radiowecker5.local` (device back online after the OTA reboot) and with what the user sees on screen (status line shows the name + IP)

## 2026-11-29 — WARNING: the two stacks share ONE package folder
- `matouch5` (pioarduino, framework 3.2.1 zip) and `matouch5_legacy` (framework 2.0.17 git) both use `~/.platformio/packages/framework-arduinoespressif32`. Building `matouch5` after `matouch5_legacy` made PlatformIO re-install 3.2.1 into that folder and the build failed with missing headers / "Permission denied" (the legacy checkout survived and `matouch5_legacy` still builds, verified)
- Therefore: develop and flash ONLY with `matouch5_legacy` / `matouch5_legacy_ota` (default env). The migrated reference code needs the 2.0.17 stack anyway. Treat `matouch5` / `matouch5_ota` as unmaintained (not verified with the migrated code); if the framework folder is ever damaged: delete `~/.platformio/packages/framework-arduinoespressif32` and rebuild the legacy env (~3 min re-download)

## 2026-11-29 — OTA upload (verified)
- `powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target upload -Environment matouch5_ota [-UploadPort <ip>]` flashes over WiFi (`radiowecker5.local`, port 3232); use it instead of USB whenever the board is on the strong power supply. Details: `domain/network-ota.md`

## 2026-11-29 — Hardware reset
- Reset the board by pulling DTR low and then back high on the serial port (COM3, CP2104 bridge)
- Why: no need to press the reset button or replug USB; useful to restart the firmware (e.g. after a monitor session) without reflashing. Source: user

## 2026-11-29 — Reading serial output non-interactively (verified)
- Use pyserial from PlatformIO's Python: `penv\Scripts\python.exe` with `serial.Serial('COM3', 115200, timeout=0.2)`; pulse `s.rts = True` then `False` (DTR False) to reset the board, then read for N seconds and print — captures the boot log without a monitor session
- Port must be free (build.ps1 stops monitors on upload); do not leave the script running, it holds COM3
- Set `PYTHONUTF8=1` and print `out.decode('ascii','replace')`: boot ROM bytes otherwise crash `print` with a cp1252 UnicodeEncodeError and the capture window is lost
- The log can be huge when something spams (e.g. WDT errors): print only `len(lines)` and the first ~70 lines, then grep for `[SD]|[Audio]|[Touch]`

## 2026-11-29 — Platform & libraries (working stack)
- platform: pioarduino `https://github.com/pioarduino/platform-espressif32/archive/refs/tags/54.03.21-new.zip` (arduino-esp32 3.2.1, cached in ~/.platformio, works offline)
- board `esp32-s3-devkitc-1`, `board_build.arduino.memory_type = qio_opi`, `board_build.psram_type = opi`, 16MB flash, `partitions.csv`
- Serial via CP2104 UART bridge (COM3), no `ARDUINO_USB_CDC_ON_BOOT`; upload 921600 works (~6 s for 650 KB)
- libs: `moononournation/GFX Library for Arduino @ 1.7.0`, `lvgl/lvgl @ 9.2.2`, `earlephilhower/ESP8266Audio @ 2.4.3`, `bblanchon/ArduinoJson @ ^7.0.0` (LovyanGFX was used briefly and replaced, see `domain/brightness-slider-app.md`)
- lv_conf.h in `include/` + build flags `-I include -D LV_CONF_INCLUDE_SIMPLE`, `extra_scripts = pre:scripts/patch_lvgl.py, pre:scripts/patch_esp8266audio.py`
- Build flags also set `ARDUINO_USB_CDC_ON_BOOT=0` / `ARDUINO_USB_MODE=0` (harmless `ARDUINO_USB_MODE redefined` warning); full build ~95-150 s, incremental ~10-15 s; with audio: RAM 7.7%, flash 16.4%
- Build warning (harmless): partition `littlefs` has subtype spiffs (0x82) in partitions.csv
