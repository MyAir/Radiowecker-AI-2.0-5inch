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

## 2026-11-29 — OTA screen tears during the transfer (accepted, user: "Leave as it is")
- Cause: each 4 KB flash sector erase/write in `Update` disables the CPU cache; the panel DMA cannot read the PSRAM framebuffer meanwhile, so the OTA screen tears almost continuously (~25 s). Not fixable without a framebuffer outside PSRAM. Offered and declined: dim backlight + simpler screen, or backlight off during the transfer.

## 2026-11-29 — Environments: ONLY `matouch5` (USB, default) and `matouch5_ota` (WiFi)
- RENAMED 2026-11-29 (user: "The code is no longer legacy code"): formerly `matouch5_legacy` / `matouch5_legacy_ota`. All older notes in the memory files that say `matouch5_legacy*` mean these envs; older notes that say plain `matouch5` / `matouch5_ota` / pioarduino / 3.2.1 / ESP8266Audio 2.4.3 refer to the REMOVED pioarduino stack (it did not compile with the migrated code and glitched worse).
- Stack: espressif32 5.4.0 / arduino-esp32 2.0.17 / ESP8266Audio 1.9.9. `[common]` in platformio.ini holds the shared settings; `build.ps1` accepts only the two envs (default `matouch5`). `patch_esp8266audio.py` (PDM stub, IDF 5 only) and the IDF 5 watchdog branch in AudioPlayer were removed.
- The old shared-package-folder warning no longer applies (only one stack left). If the framework folder is ever damaged: delete `~/.platformio/packages/framework-arduinoespressif32` and rebuild (~3 min re-download).
- `matouch5` (pioarduino, framework 3.2.1 zip) and `matouch5_legacy` (framework 2.0.17 git) both use `~/.platformio/packages/framework-arduinoespressif32`. Building `matouch5` after `matouch5_legacy` made PlatformIO re-install 3.2.1 into that folder and the build failed with missing headers / "Permission denied" (the legacy checkout survived and `matouch5_legacy` still builds, verified)
- Therefore: develop and flash ONLY with `matouch5_legacy` / `matouch5_legacy_ota` (default env). The migrated reference code needs the 2.0.17 stack anyway. Treat `matouch5` / `matouch5_ota` as unmaintained (not verified with the migrated code); if the framework folder is ever damaged: delete `~/.platformio/packages/framework-arduinoespressif32` and rebuild the legacy env (~3 min re-download)

## 2026-11-29 — OTA upload (verified)
- `powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target upload -Environment matouch5_ota [-UploadPort <ip>]` flashes over WiFi (`radiowecker5.local`, port 3232); use it instead of USB whenever the board is on the strong power supply. Details: `domain/network-ota.md`

## 2026-11-29 — USB recovery after a failed OTA (verified)
- Board in bootloader and serial upload fails: `upload_speed` 921600 was too fast over the CP210x (COM3); 115200 works (`platformio.ini`, ~2.5 min flash). esptool `flash_id` at 115200 is a quick link test.
- `-D LCD_ISR_HIGH_PRIORITY` (LovyanGFX level-3 IRAM VSYNC ISR) gave frames=0 and OTA transfers that stalled at 20-78% and rebooted the board; flag is now removed. Stock ISR: jitter <100 µs idle.
- Each env has its own `.pio/libdeps/<env>`; reinstall LovyanGFX there (`pio pkg install -e <env>`) so the pre-script re-patches it.

## 2026-11-29 — VSYNC back porch (verified visually on the alarm panel via Settings > Debug)
- `vsync_back_porch` in `include/lgfx_config.h`: 8 = baseline glitch, 24 worse than 40, 40 best (frame ≈29.07 ms, cold start OK), 100 worse (≈32.4 ms). Keep 40. Glitch is smaller but not gone.
- LVGL draw buffer: 2x160 KB PSRAM -> 1x64 KB internal made settings feel smoother but left only ~10 KB internal heap during an alarm (min 6 KB!); final size 1x32 KB (20 lines): ~43 KB min free during an alarm, idle ~158 KB. Audio is already pinned to core 0 (nothing to move).
- ROOT CAUSE of the playback glitch (diagnostic modes, since removed): panel redraws alone = stable; MP3 decoding with muted I2S = glitch; so the decoder, not I2S. libmad state (~35 KB malloc) sat in PSRAM; `AudioPlayer::_newMp3` now pre-allocates it in internal RAM via `AudioGeneratorMP3(preallocateSpace, size)` -> only a barely visible glitch left. Watch internal heap (`/api/status` heapFree) when adding features.
- Tried, no visible effect (reverted): SD mount from a core-0 task (SDMMC ISR on core 0) plus a 16 KB internal-RAM read-ahead buffer for SD playback.

## 2026-11-29 — VSYNC ISR priority experiment: dead end (verified over USB)
- Patched LovyanGFX allocation with error capture: level 3/2 and level 1 IRAM, shared or exclusive, all return `ESP_ERR_NOT_FOUND` (261) on this stack; only the stock shared level-1 allocation works. The earlier frames=0 was the old patch ignoring that failure. The experiment code is removed; `scripts/patch_lovyangfx.py` now only adds counters (`/api/display`: frames, min/max gap, jitter buckets).
- Playback jitter with the stock ISR: 100-500 µs, max gap ~0.6 ms vs <100 µs idle.
- Upload speed 921600 works again over USB (the earlier failure was transient).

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
