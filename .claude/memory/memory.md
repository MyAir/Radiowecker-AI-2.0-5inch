# Memory Index — Radiowecker-AI-2.0-5inch

## Session Start
Read this file first. Load specific topic files only when relevant.

## Project Files

| File | Description | Last updated |
|------|-------------|--------------|
| `general.md` | Project and reference links, current repo state (stack, envs, glitch fixed), workflow (OTA only) | 2026-11-29 |
| `domain/matouch-5inch-hardware.md` | 5" board specs, all pins (RGB, touch, SD_MMC, I2S, backlight), power/brownout rule, manufacturer repo layout | 2026-11-29 |
| `domain/display-graphics.md` | LovyanGFX + LVGL 9: playback-glitch root cause and fix, 15 MHz clock, back porch, backlight, touch, dead ends, LVGL notes | 2026-11-29 |
| `domain/sd-audio.md` | SD_MMC mount and `sd_compat.h`, AudioPlayer task, internal-RAM decoder, I2S pins, test endpoints | 2026-11-29 |
| `domain/network-ota.md` | Config/wifi JSON on the SD card, WiFi/NetworkManager, OTA workflow with `matouch5_ota`, diagnosis endpoints | 2026-11-29 |
| `domain/migration.md` | Migration of the 4.3" reference project, 5" adaptations, sensors (SGP30 baseline rule, SHT31 3.3 V), open items | 2026-11-29 |
| `tools/build-toolchain.md` | Envs `matouch5` / `matouch5_ota` and stack, build.ps1 usage and fixes, OTA/USB recovery, serial capture | 2026-11-29 |

## Global Memory

Read claude.md for memory rules and topic files.
