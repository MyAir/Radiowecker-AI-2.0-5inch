# Domain — WiFi, device name & OTA

## 2026-11-29 — Config files on the SD card (root of the card, mirrored in the git-ignored `SD/` folder)
- `/config.json`: key **`deviceName` = device / network name** (`radiowecker5`; `project` is only the fallback). Also brightness values, alarms, snooze etc. `main.cpp` keeps an existing config.json that contains the project marker `radiowecker5`, otherwise backs it up as `config.json.bak`
- `/wifi.json`: `ssid`, `password`, `security`, `hidden`. Contains real credentials: never print the password, never copy it into memory/README/commits. `SD/` is git-ignored
- `AppConfig` (`src/AppConfig.{h,cpp}`, global `g_appConfig`) loads and saves the config; `deviceName()` is sanitised (letters/digits/`-`, max 32), default `radiowecker5` (`src/config.h`)

## 2026-11-29 — WiFi & NetworkManager (migrated from the reference)
- `src/network/NetworkManager` = class `WiFiConnector` with captive-portal hotspot when no credentials/connection exist, plus `OtaManager`. `main.cpp` connects (blocking, ~20 s) before the main screen is created. Time via NTP (CET/CEST)
- Verified: board gets an IP a few seconds after boot (`192.168.42.141`, mDNS `radiowecker5.local`)

## 2026-11-29 — OTA (env `matouch5_ota`) — verified
- `OtaManager` wraps ArduinoOTA (hostname = device name, port 3232, no password), started when WiFi is connected. mDNS `radiowecker5.local` resolves on this Windows PC and espota.py uses it; fallback `-UploadPort <ip>`
- Command: `powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target upload -Environment matouch5_ota`. First build of an env ~3.5 min; ~1-4 min afterwards, OTA transfer ~20-40 s for 2.4 MB. Verified by `Result: OK` and the device answering again. build.ps1 does NOT stop serial monitors for OTA
- The first firmware containing WiFi + OTA must go over USB; a firmware that crashes before the main loop cannot be fixed over OTA
- During an update: `audio.stop()`, OTA screen with percent bar, `display.tick()` from the progress callback (ArduinoOTA.handle() blocks loop()), main loop returns early while `ota.isUpdating()`. The OTA screen tears (flash writes disable the cache): accepted
- Why OTA: the board runs on a strong supply away from the PC; USB power from the PC browned out during audio, see `domain/matouch-5inch-hardware.md`
- Remote diagnosis endpoints (LAN): `/api/status`, `/api/display`, `/api/sensors`, `/api/sd/play|stop`
