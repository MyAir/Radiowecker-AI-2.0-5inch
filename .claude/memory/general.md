# General — Project Facts

## 2026-11-29 — Project & hardware
- PlatformIO project for the Makerfabs Matouch ESP32-S3 Parallel TFT with Touch 5" (Radiowecker-AI-2.0-5inch, GitHub `MyAir/Radiowecker-AI-2.0-5inch`)
- The memory was cleared and restarted from scratch for this 5" board; the 4.3" notes no longer apply (4.3" pins: backlight 44, SPI SD)
- Hardware details (pins, specs, power): `domain/matouch-5inch-hardware.md`

## 2026-11-29 — Reference sources
- Manufacturer GitHub: https://github.com/Makerfabs/Matouch_ESP32-S3_Parallel_TFT_with_Touch_5/tree/main
- Manufacturer wiki: https://wiki.makerfabs.com/Matouch_ESP32-S3_Parallel%20_TFT_with_Touch_5%27%27.html
- Why: authoritative source for pinout, display/touch drivers, demo code
- Old 4.3" code: git `ab10024 Initial commit` and `reference-project/Radiowecker-AI-2.0`. Known-good brightness demo: `reference-project/5inch/Brightness_5inch`

## 2026-11-29 — Current repo state
- Firmware = the migrated reference application (clock, alarms, internet radio, settings, weather, sensors, web UI, OTA), device name `radiowecker5`: `domain/migration.md`
- Stack: espressif32 5.4.0 / arduino-esp32 2.0.17, envs `matouch5` (USB) and `matouch5_ota` (WiFi); the pioarduino stack was dropped: `tools/build-toolchain.md`
- The playback display glitch is fixed (decoder state in internal RAM, 32 KB internal draw buffer, 40-line back porch): `domain/display-graphics.md`. The same fix for the 4.3" project is written down in `reference-project-glitch-fix.md` (repo root)
- Alarm and snooze work (user-tested). Open: recalibrate the sensor offsets; the OTA screen still tears (accepted)
- Plan history: graphics → SD + audio → WiFi + OTA → full migration → glitch fix → cleanup of the envs
- Workflow: flash over OTA only while the board is on the strong supply (user setup); commit and push only on request
