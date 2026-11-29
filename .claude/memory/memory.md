# Memory Index — Radiowecker-AI-2.0-5inch

## Session Start
Read this file first. Load specific topic files only when relevant.

## Project Files

| File | Description | Last updated |
|------|-------------|--------------|
| `general.md` | pioarduino project for Makerfabs Matouch ESP32-S3 5"; manufacturer repo/wiki links; current repo state | 2026-11-29 |
| `domain/matouch-5inch-hardware.md` | 5" board specs and pins (RGB/touch verified; SD_MMC/I2S untested), timing, manufacturer repo layout | 2026-11-29 |
| `domain/brightness-slider-app.md` | Graphics stack: Arduino_GFX 1.7 with bounce buffers + LVGL 9.2.2 (LovyanGFX replaced after audio glitch), inverted backlight + min 10/255, touch (GT911 probing, flip) | 2026-11-29 |
| `domain/sd-audio.md` | SD_MMC mount, ESP8266Audio 2.4.3 + PDM patch, AudioPlayer task, IDF5 WDT fix, Play/Stop button | 2026-11-29 |
| `domain/network-ota.md` | /config.json `project` = device name (radiowecker5), /wifi.json, WiFiConnector, ArduinoOTA + `matouch5_ota` env, how to flash over OTA | 2026-11-29 |
| `domain/migration.md` | Migration of the reference project (all modules copied + adapted), 5" adaptations (SD_MMC shim, pins, touch), verification status, what to check on the device | 2026-11-29 |
| `tools/build-toolchain.md` | build.ps1 usage (Bypass policy), fixes (click pin, UTF-8 esptool, monitor kill by PID), DTR hardware reset, pioarduino platform + lib versions | 2026-11-29 |

## Global Memory

Read claude.md for memory rules and topic files.
