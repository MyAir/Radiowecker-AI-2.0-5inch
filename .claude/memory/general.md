# General — Project Facts

## 2026-11-29 — Project & Hardware
- Project: pioarduino (PlatformIO) project for the Makerfabs Matouch ESP32-S3 Parallel TFT with Touch 5" (Radiowecker-AI-2.0-5inch)
- Why: memory was cleared and restarted from scratch for this 5" board; earlier notes (4.3" board) no longer apply
- Hardware details (pins, specs): see `domain/matouch-5inch-hardware.md`

## 2026-11-29 — Reference Sources
- Manufacturer GitHub repo: https://github.com/Makerfabs/Matouch_ESP32-S3_Parallel_TFT_with_Touch_5/tree/main
- Manufacturer wiki: https://wiki.makerfabs.com/Matouch_ESP32-S3_Parallel%20_TFT_with_Touch_5%27%27.html
- Why: authoritative source for pinout, display/touch drivers, and demo code

## 2026-11-29 — Current repo state
- Migrated to pioarduino (env `matouch5`, arduino-esp32 3.2.1); old 4.3" code, `include/HardwareConfig.h`, LovyanGFX config and `scripts/` patches were deleted
- Firmware is currently the graphics test (LVGL 9 + LovyanGFX brightness slider, backlight inverted, minimum 10/255): see `domain/brightness-slider-app.md`
- Plan: gradually migrate code from `reference-project/Radiowecker-AI-2.0` (4.3" project: LVGL 9.2.2 + LovyanGFX 1.2.7, screens in code, fonts, audio, sensors, WiFi, web UI). Step 1 = graphics layer (done); each step adapts pins to the 5" board (`include/HardwareConfig.h`)
- Build/upload workflow and fixes: see `tools/build-toolchain.md`
- Old 4.3" code is still in git (`ab10024 Initial commit`) and in `reference-project/Radiowecker-AI-2.0`
- 4.3" pin assignments (backlight 44, SPI SD, I2S) do not apply to the 5" board — use `domain/matouch-5inch-hardware.md`
