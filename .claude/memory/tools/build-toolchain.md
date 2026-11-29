# Toolchain — PlatformIO / pioarduino (verified 2026-11-29)

## 2026-11-29 — Use .claude/tools/build.ps1 (never call pio directly)
- Execution policy blocks `.\build.ps1`; run as: `powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 [-Target run|upload|uploadfs|monitor|clean] [-LogFile build_out.txt]`
- Default env `matouch5`; exits with pio's exit code; prints `[build.ps1] SUCCESS / FAILED`
- Upload stops running serial monitors by PID (command line match `device monitor` / `-t monitor`) before flashing; verified working
- Rule from user: never upload without explicit go-ahead; build (`-Target run`) is always safe
- Why: script wraps full pio path `%USERPROFILE%\.platformio\penv\Scripts\pio.exe`, project-root cd, COM-port freeing

## 2026-11-29 — Fixes that were needed (all applied, don't regress)
- `taskkill /IM pio.exe` does NOT free COM3: monitor runs as platformio.exe + python.exe → kill by PID via `Get-CimInstance Win32_Process` command-line match instead
- penv had click 8.3.3 → esptool 5.x (pioarduino) crashed in bootloader.bin step (`ParamType.get_metavar() missing ... 'ctx'`); fixed with `penv\Scripts\python.exe -m pip install "click<8.2"` (click 8.1.8). Re-apply if PlatformIO upgrades penv and the error returns
- esptool progress bar prints Unicode; with piped stdout (cp1252) it crashes and the upload hangs for minutes → script sets `PYTHONUTF8=1`, `PYTHONIOENCODING=utf-8`, `[Console]::OutputEncoding` UTF-8
- With `$ErrorActionPreference="Stop"` PS 5.1 turns pio's stderr warnings into terminating errors in `-LogFile` mode → script sets `Continue` around the pio call
- Initial upload hang was also caused by a serial monitor (`platformio device monitor`) holding COM3 (PermissionError 13); build.ps1 now stops it automatically
- Build output always shows a harmless `esp_idf_size: error: unrecognized arguments: --ng` line; the build still succeeds (check exit code / SUCCESS line)

## 2026-11-29 — Hardware reset
- Reset the board by pulling DTR low and then back high on the serial port (COM3, CP2104 bridge)
- Why: no need to press the reset button or replug USB; useful to restart the firmware (e.g. after a monitor session) without reflashing. Source: user

## 2026-11-29 — Reading serial output non-interactively (verified)
- Use pyserial from PlatformIO's Python: `penv\Scripts\python.exe` with `serial.Serial('COM3', 115200, timeout=0.2)`; pulse `s.rts = True` then `False` (DTR False) to reset the board, then read for N seconds and print — captures the boot log without a monitor session
- Port must be free (build.ps1 stops monitors on upload); do not leave the script running, it holds COM3

## 2026-11-29 — Platform & libraries (working stack)
- platform: pioarduino `https://github.com/pioarduino/platform-espressif32/archive/refs/tags/54.03.21-new.zip` (arduino-esp32 3.2.1, cached in ~/.platformio, works offline)
- board `esp32-s3-devkitc-1`, `board_build.arduino.memory_type = qio_opi`, `board_build.psram_type = opi`, 16MB flash, `partitions.csv`
- Serial via CP2104 UART bridge (COM3), no `ARDUINO_USB_CDC_ON_BOOT`; upload 921600 works (~6 s for 650 KB)
- libs: `lovyan03/LovyanGFX @ 1.2.7`, `lvgl/lvgl @ 9.2.2` (since migration step 1; before: Arduino_GFX 1.7 + TAMC_GT911 + LVGL 8.3.11)
- lv_conf.h in `include/` + build flags `-I include -D LV_CONF_INCLUDE_SIMPLE -D LGFX_USE_V1`, `lib_archive = no`, `extra_scripts = pre:scripts/patch_lvgl.py`
- Build flags also set `ARDUINO_USB_CDC_ON_BOOT=0` / `ARDUINO_USB_MODE=0`; build takes ~95 s from scratch, ~10 s incremental; RAM 7.4%, flash 12.3%
- Build warning (harmless): partition `littlefs` has subtype spiffs (0x82) in partitions.csv
