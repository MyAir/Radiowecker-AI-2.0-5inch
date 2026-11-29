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
- Migrated to pioarduino (env `matouch5`, arduino-esp32 3.2.1); old 4.3" code, its `HardwareConfig.h` and `scripts/` patches were deleted and rebuilt for the 5" board
- Firmware is now the MIGRATED reference application (clock, alarms, internet radio, settings, weather, sensors, web UI, OTA) running on the `matouch5_legacy` stack, device name `radiowecker5`: see `domain/migration.md`. The earlier test app (brightness slider + Play button) is gone
- Plan history: step 1 graphics, step 2 SD + audio, step 3 WiFi + OTA, step 4 (2026-11-29) full migration of the reference project. Open: horizontal display glitch during playback is reduced at 14 MHz but not gone; verify screens, sensors (are SGP30/SHT31 connected?) and weather on the device
- Build/upload workflow and fixes: see `tools/build-toolchain.md`
- Old 4.3" code is still in git (`ab10024 Initial commit`) and in `reference-project/Radiowecker-AI-2.0`
- 4.3" pin assignments (backlight 44, SPI SD, I2S) do not apply to the 5" board — use `domain/matouch-5inch-hardware.md`
