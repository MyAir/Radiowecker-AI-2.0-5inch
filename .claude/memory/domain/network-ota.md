# Domain — WiFi, device name & OTA (migration step 3)

## 2026-11-29 — Config files on the SD card (root of the card, mirrored in the project's git-ignored `SD/` folder)
- `/config.json`: key **`deviceName` = device / network name** (`radiowecker5`; user corrected it on the SD card, 2026-11-29); `project` is only the fallback if `deviceName` is missing. Also has brightness values, alarms, snooze etc. (not used yet)
- `/wifi.json`: `ssid`, `password`, `security`, `hidden` (bool or string). Contains real credentials: never print the password, never copy it into memory/README/commits. `SD/` is git-ignored (`.gitignore: sd/`, checked with `git check-ignore`)
- `AppConfig` (`src/config/AppConfig.{h,cpp}`, global `g_appConfig`): `load()` reads `/config.json` via SD_MMC + ArduinoJson, `deviceName()` = sanitised `deviceName` (fallback `project`; letters/digits/`-`, max 32), default `radiowecker5` (`src/config.h`: `SD_CONFIG_FILE`, `SD_WIFI_FILE`, `DEFAULT_HOSTNAME`, `OTA_PORT 3232`)

## 2026-11-29 — WiFi (src/network/WiFiConnector) — verified
- Class named `WiFiConnector` because arduino-esp32 3.x ships its own `NetworkManager` class
- `begin(hostname)` loads `/wifi.json` and starts a NON-blocking STA connection (`persistent(false)`, `setHostname`, `setAutoReconnect(true)`, `setSleep(false)` for reliable OTA/mDNS); `loop()` fires onConnected/onDisconnected and restarts a failed attempt every 15 s. No captive portal (reference has one; not migrated)
- Verified: `[WiFi] connected, IP 192.168.42.141, RSSI -57 dBm`; the board reaches the network a few seconds after boot. Needs `bblanchon/ArduinoJson @ ^7.0.0`

## 2026-11-29 — OTA (src/network/OtaManager + env matouch5_ota) — verified
- `OtaManager` wraps ArduinoOTA (hostname = device name, port 3232, no password); started from the WiFi `onConnected` callback. mDNS name `radiowecker5.local` resolves on this Windows PC (`[System.Net.Dns]::GetHostAddresses` works) and espota.py uses it
- `platformio.ini`: `[env:matouch5_ota] extends = env:matouch5, upload_protocol = espota, upload_port = radiowecker5.local`; fallback: `--upload-port <ip>` (build.ps1 `-UploadPort`)
- Command: `powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 -Target upload -Environment matouch5_legacy_ota` (the working env; `matouch5_ota` is the unmaintained pioarduino one). First build of an env ~3.5 min; ~40-190 s afterwards (full relink 3 min, OTA transfer ~20-40 s for 2.3 MB). Verified: `Result: OK`, device back online after the update. build.ps1 does NOT stop serial monitors for OTA
- First flash of a new feature set must still go over USB; OTA only works once the firmware already contains WiFi + OTA
- During an update: `audio.stop()`, status line "OTA update: N%", `display.loop()` called from the progress callback (ArduinoOTA.handle() blocks loop()), main loop returns early while `ota.isUpdating()`
- Why OTA: lets the board run from a strong power supply (USB from the PC browns out during audio playback, see `domain/matouch-5inch-hardware.md` POWER)

## 2026-11-29 — Status line on the test screen
- `BrightnessScreen::setStatus(text)` (top-centre, montserrat 20, grey): shows `LV_SYMBOL_WIFI  radiowecker5   <ip>`, "connecting..." or the OTA progress; label only updated when the text changes
