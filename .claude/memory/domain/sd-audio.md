# Domain — SD card & audio playback (current state)

## 2026-11-29 — SD card (SD_MMC 1-bit) — verified
- `main.cpp` mounts `SD_MMC.setPins(CLK 12, CMD 11, D0 13)` + `SD_MMC.begin("/sdcard", true /*1-bit*/)`; verified SDHC ~14950 MB. GPIO 10 is the backlight, so this board has no SPI-style SD (the 4.3" project used SPI `SD.h`)
- The reference code uses `SD.*`: `include/sd_compat.h` maps `SD` onto `SD_MMC` (`static fs::SDMMCFS& SD = SD_MMC;`; a `#define SD SD_MMC` breaks the enum `SoundType::SD`). Audio source is `AudioFileSourceFS(SD_MMC, path)`
- Card layout: config/wifi JSON at the root, web UI in `/www`, MP3s in `/music/` (e.g. `/music/Fatboy Slim - Slash Dot Dash.mp3`, 44.1 kHz stereo, ID3 tag 1264 B). The project's `SD/` folder mirrors the card and is git-ignored

## 2026-11-29 — AudioPlayer (`src/audio`, migrated from the reference)
- Library `earlephilhower/ESP8266Audio @ 1.9.9`; dedicated FreeRTOS task `audio` on core 0, prio 2, 24 KB stack, 8-slot command queue. The API (`playFile(path, loop)`, `playStream(url, alarmFallback)`, `stop()`, `setVolume(0..21)`, `isPlaying()`, metadata) only enqueues commands
- Features: SD files with ID3v2 skip (read-and-discard with `vTaskDelay(1)`, no seek), HTTP/ICY streams via a 32 KB PSRAM `AudioFileSourceBuffer`, metadata callbacks, alarm fallback to SD, loop-on-end for alarms
- SD files feed the decoder directly (no `AudioFileSourceBuffer`; its initial blocking read can trip the WDT). An extra read-ahead buffer made no visible difference
- **Decoder state is allocated in internal RAM** (`_newMp3()` / `_mp3Mem`, freed in `_stopInternal()` after the generator is deleted): this is the fix of the display glitch, see `domain/display-graphics.md`
- `GuardedI2SOutput` ignores sample rates outside 8000..96000: a corrupted decoder frame (seen on a weak supply) can no longer kill the I2S output
- Watchdog: the audio task occupies core 0 for long periods, so `esp_task_wdt_delete(IDLE0)` is called in `begin()`; IDLE1 still guards core 1
- I2S pins DOUT 19 / BCLK 20 / LRC 2 (manufacturer SD demo and the 4.3" board). GPIO 19/20 are the native USB pins: `ARDUINO_USB_CDC_ON_BOOT=0` / `ARDUINO_USB_MODE=0` must stay set. White noise that dips on beats = LRCLK and DOUT swapped
- Test endpoints: `POST /api/sd/play?path=<urlencoded>` and `POST /api/sd/stop`
