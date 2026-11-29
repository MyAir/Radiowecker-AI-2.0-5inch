# Domain — SD card & audio playback (migration step 2)

## 2026-11-29 — SD card (SD_MMC 1-bit) — verified
- `src/storage/SdCard.{h,cpp}`: `SD_MMC.setPins(CLK 12, CMD 11, D0 13)` + `SD_MMC.begin("/sdcard", true /*1-bit*/, false /*no format*/)`; after `begin()` use the global `SD_MMC` FS object
- Verified on hardware: `[SD] mounted, type=SDHC, size=14950 MB`
- Test card content (also in the project's `SD/` folder): `CatchMyBreath.mp3` (4.0 MB, used for the Play/Stop test), other MP3s, JPEGs. Files are at the card root, paths like `/CatchMyBreath.mp3`
- The 4.3" project used SPI (`SD.h`, CS 10...); on this board GPIO 10 is the backlight and the slot is wired for SD_MMC

## 2026-11-29 — Audio stack
- Library: `earlephilhower/ESP8266Audio @ 2.4.3` (uses the new `driver/i2s_std.h` + `I2S.h`, works on arduino-esp32 3.2.1). The 1.9.9 patches from the reference (SPIFFS stubs, NetworkClient→WiFiClient) are NOT needed
- `scripts/patch_esp8266audio.py` (pre: script) stubs out `AudioOutputPDM.cpp`: it does not compile with ESP-IDF 5.4 (`i2s_pdm_tx_slot_config_t` has no `data_fmt`); PDM output is unused
- File source: `AudioFileSourceFS(SD_MMC, path)` (generic FS source) instead of `AudioFileSourceSD`; decoder `AudioGeneratorMP3`, output `AudioOutputI2S` with `SetPinout(BCLK 20, LRCLK 2, DOUT 19)`, stereo, gain = volume/21
- GPIO 19/20 are the native USB pins: needs `ARDUINO_USB_CDC_ON_BOOT=0` / `ARDUINO_USB_MODE=0` (already set); if sound is white noise that dips on beats, LRCLK and DOUT are swapped
- Pins I2S DOUT 19 / BCLK 20 / LRC 2 come from the manufacturer SD_demo and the reference project's 4.3" board (same mapping)

## 2026-11-29 — AudioPlayer (src/audio, trimmed from reference)
- Dedicated FreeRTOS task `audio` on Core 0, prio 2, 24 KB stack, 8-slot command queue; public API (`playFile(path, loop)`, `stop()`, `setVolume(0..21)`, `isPlaying()`, `isActive()`) only enqueues commands and never blocks
- `isActive()` = `_wanted || _playing`: true from `playFile()` until playback really stopped; the UI uses it so the button flips instantly and also resets when the song ends or fails
- Default volume 15/21; ID3v2 tag is skipped by read-and-discard (not seek) with `vTaskDelay(1)` between chunks; SD file feeds the decoder directly (no AudioFileSourceBuffer: its first 32 KB blocking read can trip the WDT)
- Not migrated yet (needs WiFi/config): HTTP/ICY streaming, metadata callbacks, alarm fallback, loop-on-end is implemented but unused

## 2026-11-29 — WDT gotcha on arduino-esp32 3.x (ESP-IDF 5)
- Reference code did `esp_task_wdt_delete(xTaskGetIdleTaskHandleForCPU(0))` to let the audio task hog Core 0. On IDF 5 this floods serial with `E task_wdt: esp_task_wdt_reset(705): task not found` (the idle hook keeps feeding an unsubscribed task)
- Fix: `esp_task_wdt_reconfigure()` with `idle_core_mask = (1 << 1)` (Core 1 only), `timeout_ms = 5000`, `trigger_panic = true` — spam gone

## 2026-11-29 — Play/Stop test button
- `BrightnessScreen` got a 240×80 button (bottom-centre, montserrat 32, `LV_SYMBOL_PLAY " Play"` / `LV_SYMBOL_STOP " Stop"`), callback `setOnPlayToggle`, label updated via `setPlaying(bool)`
- `main.cpp`: toggle → `audio.isActive() ? stop() : playFile(TRACKS[s_track])`; default test track `/music/Fatboy Slim - Slash Dot Dash.mp3` (user's choice; 44.1 kHz stereo, ID3 tag 1264 B), other tracks from `/music/` selectable with serial `n`; `loop()` calls `brightnessScreen.setPlaying(audio.isActive())` every cycle
- Serial test commands in `main.cpp`: `p` play/stop, `n` next track, `t` touch polling on/off, `+`/`-` volume, `]`/`[` brightness
- LVGL 9 gotcha: a new `lv_label` has default text "Text" — set the initial text explicitly
