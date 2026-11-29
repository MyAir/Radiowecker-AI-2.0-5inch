# Domain — Graphics stack & test screen (current firmware)

## 2026-11-29 — KEY FACTS: backlight is INVERTED and brightness minimum is 10/255 (=40/1023)
- Backlight: GPIO 10, **active-low: duty 0 = brightest** (verified on hardware)
- Below ~40/1023 (≈10/255) the screen goes (nearly) black; 10, 20 (of 1023) were too low, 40 works (user-reported)
- Current code: `DisplayManager::setBrightness(0..255)` clamps to `TFT_BRIGHTNESS_MIN` (10, in `include/HardwareConfig.h`) and writes `ledcWrite(TFT_BACKLIGHT_PIN, 255 - brightness)` (8-bit LEDC, 5 kHz, `ledcAttach` pin API of arduino-esp32 3.x); the test slider range is 10..255
- Same 10..255 range as the reference project's settings brightness slider, so its screens migrate unchanged

## 2026-11-29 — Display driver: Arduino_GFX with BOUNCE BUFFERS (replaced LovyanGFX after audio glitch)
- Problem: with LovyanGFX 1.2.7 (full PSRAM framebuffer scanned directly by the LCD DMA, VSYNC-ISR restarts) the screen **shifted left/right as soon as MP3 playback started** — PSRAM/flash bandwidth contention (decoder + SD + I2S) makes the LCD DMA underrun. Same family of glitch the 4.3" reference project hit. LovyanGFX 1.2.7 Bus_RGB has no bounce-buffer option and on the S3 always keeps the whole framebuffer in PSRAM
- Fix: `moononournation/GFX Library for Arduino @ 1.7.0` (esp_lcd RGB driver) with `Arduino_ESP32RGBPanel(..., pclk_active_neg=1, 16 MHz, useBigEndian=false, de_idle_high=0, pclk_idle_high=0, bounce_buffer_size_px = 800*20)`: panel is fed from internal-RAM bounce buffers refilled by an ISR from the PSRAM framebuffer; `Arduino_RGB_Display(800, 480, panel, 0, true)`
- Timing (manufacturer): 16 MHz, hsync/vsync polarity 0, porches 8/4/8 on both axes. `RGB565_BLACK` (no `BLACK` macro in 1.7)
- Flush: `gfx->draw16bitRGBBitmap(x, y, (uint16_t*)px_map, w, h)` (LVGL 9 px_map is native RGB565)
- Removed: LovyanGFX lib, `include/lgfx_config.h`, `-D LGFX_USE_V1`, `lib_archive = no`
- Status: builds, boots, flashed; whether the shift is gone during playback → see `domain/sd-audio.md` (result of user check)
- If a shift remains: increase `BOUNCE_LINES` (must divide 480), lower pclk (12 MHz), keep audio decode away from PSRAM-heavy work, or fall back to espressif32 5.4.0 + arduino-esp32 2.0.17 like the reference

## 2026-11-29 — Graphics files & structure
- Libraries: GFX Library for Arduino 1.7.0 + `lvgl/lvgl @ 9.2.2` on pioarduino arduino-esp32 3.2.1; `pre:scripts/patch_lvgl.py`
- Files: `include/HardwareConfig.h` (all pins), `include/lv_conf.h` (LVGL 9.2.2), `include/lv_alloc.h` + `src/display/lv_alloc.cpp` (LVGL malloc → internal RAM first, PSRAM fallback; needs `LV_USE_STDLIB_MALLOC = LV_STDLIB_CUSTOM`), `src/display/DisplayManager.{h,cpp}`, `src/display/BrightnessScreen.{h,cpp}`, `src/main.cpp`
- DisplayManager (trimmed from reference): `begin()`, `loop()` (lv_timer_handler), `pollTouch()`, `setBrightness(0..255)`, `gfx()`. LVGL PARTIAL render mode, 2× 160 kB PSRAM draw buffers (`ps_malloc`)
- Touch: manual GT911 polling over `Wire1` (SDA 17, SCL 18, 400 kHz), **address probed each boot (0x14 or 0x5D)**, coordinates flipped 180° (`800-x`, `480-y`), cached in statics and read by the LVGL indev callback. See `domain/matouch-5inch-hardware.md` (Touch). `DisplayManager::_initGT911()` calls `Wire1.begin()` for now — move it to the sensor manager when sensors are migrated
- Build flags: `ARDUINO_USB_CDC_ON_BOOT=0`, `ARDUINO_USB_MODE=0` (Serial on the CP2104 UART; GPIO 19/20 stay free for I2S)

## 2026-11-29 — Pixel clock: 15 MHz (÷16 of 240 MHz) — 14 MHz FAILED on cold start
- LovyanGFX derives the pixel clock from a 240 MHz source (`Bus_RGB.cpp`: `calcClockDiv(..., 240 MHz, freq_write)`): only integer divisors give a clean clock: 16 MHz (÷15), 15 MHz (÷16), 12 MHz (÷20), 10 MHz (÷24). **14 MHz needs a fractional divider (÷17.14 → jitter)**
- 14 MHz looked good after OTA/software resets (idle stable, small glitch during audio) but after a cold power cycle the panel showed its white/red/green/blue TEST PATTERN while the firmware ran normally (WiFi/API up) → marginal. Lesson: always test a display timing change with a real power cycle, not only an OTA reset
- Now `TFT_PCLK_HZ = 15000000` in `include/HardwareConfig.h`: **verified by the user after a real power cycle** ("the screen is back to normal"; device rebooted 17:11, after the 17:09 OTA flash). Glitch level during playback at 15 MHz still to be reported (16 MHz: glitches more; 12 MHz: test pattern; 14 MHz: test pattern on cold start)

## 2026-11-29 — Pixel clock: 14 MHz + LovyanGFX on the legacy stack = ACCEPTED for now (user: "Let's leave it at that") — SUPERSEDED by the 15 MHz entry above
- `TFT_PCLK_HZ = 14000000` in `include/HardwareConfig.h`; tested on `matouch5_legacy_ota` (arduino-esp32 2.0.17): idle stable, during MP3 playback the glitch is "a lot smaller" (at 16 MHz: 1 px wobble idle + border line wandering down the left edge during playback). Same value the reference project needed on its 4.3" board
- Residual small glitch during playback is accepted for the moment; revisit later (ideas: timing margins/porches, decoder/SD impact, 10 MHz is NOT an option on Arduino_GFX: 12 MHz gave a test pattern there)
- Working configuration now: env `matouch5_legacy` / `matouch5_legacy_ota` (2.0.17 + LovyanGFX 1.2.7 + ESP8266Audio 1.9.9) is the one used for development; `matouch5` (pioarduino 3.2.1) is kept as an alternative

## 2026-11-29 — Display glitch during audio: comparison of drivers/stacks (strong supply, user observations)
- Arduino_GFX 1.7 + bounce buffer 20 lines, 16 MHz: occasional HORIZONTAL tracking loss (+ vertical glitch earlier)
- Arduino_GFX direct (bounce 0): horizontally stable, but VERTICAL glitches every few seconds (no per-frame DMA restart)
- LovyanGFX 1.2.7 on pioarduino 3.2.1 (current `matouch5` env): tiny horizontal glitch when the slider repaints, SEVERE horizontal glitch during playback (the Play button looks worst because it is the brightest object). LovyanGFX already uses 64 B PSRAM bursts (`out_ext_mem_bk_size = 64B`, burst on)
- Root cause = display DMA starving for PSRAM bandwidth while the MP3 decoder/SD run on the IDF 5 stack. The reference (4.3") solved it with the older stack, so a second env was added to compare (user decision: "Add a second PlatformIO env on the reference stack (2.0.17), keep pioarduino as main, compare glitch")
- Envs: `matouch5` / `matouch5_ota` = pioarduino 3.2.1 (main); `matouch5_legacy` / `matouch5_legacy_ota` = espressif32 5.4.0 + arduino-esp32 2.0.17 + ESP8266Audio 1.9.9 (+ `-mfix-esp32-psram-cache-issue`, loop stack 16 kB). Same source for both: version guard `#if ESP_ARDUINO_VERSION_MAJOR >= 3` around the WDT code in `AudioPlayer.cpp` (`esp_task_wdt_reconfigure` only exists in IDF 5; IDF 4 uses `esp_task_wdt_delete(idle0)`)
- Display driver in the tree is LovyanGFX 1.2.7 (`include/lgfx_config.h`, `DisplayManager` as in commit 866a3e7) for BOTH envs; the Arduino_GFX variant is saved in the session folder `files/arduino_gfx_variant/`
- Cross-stack OTA works: flashing the 2.0.17 app over a pioarduino bootloader via OTA succeeded and the board came back online (build ~3 min per env: separate build dirs)

## 2026-11-29 — Pixel clock experiments (glitch during audio on a STRONG supply: vertical, every few seconds, bounce buffer 20 lines)
- **12 MHz does NOT work**: the panel got no valid signal and showed its built-in white/red/green/blue colour test pattern (the firmware kept running: WiFi/OTA reachable). Keep **16 MHz** (`TFT_PCLK_HZ` in `HardwareConfig.h`); do not go below ~14 MHz without testing
- A colour test pattern on the panel = panel not receiving a valid RGB signal (wrong pclk/timing or video peripheral stopped), not an LVGL/LovyanGFX pattern (user's guess, plausible)
- Still open: glitch during playback. Ideas not yet tried: bigger/smaller bounce buffer, 14 MHz, moving the libmad decoder/hot code into IRAM, audio task on a different core, SD_MMC speed, 2.0.17 stack like the reference

## 2026-11-29 — LVGL 9.2.2 notes
- `LV_COLOR_16_SWAP` does NOT exist in LVGL 9.2.2 (the reference defined it, it is ignored); px_map is native RGB565
- `LV_TICK_CUSTOM` is ignored too: use `lv_tick_set_cb(millis)` (done in `DisplayManager::begin()`)
- API names: `lv_obj_remove_flag`, `lv_screen_load`, `lv_display_*`, `lv_indev_*`, `lv_button_create`; callback signatures `flush_cb(lv_display_t*, const lv_area_t*, uint8_t*)`, `read_cb(lv_indev_t*, lv_indev_data_t*)`
- `LV_USE_OS = LV_OS_FREERTOS`: never call `lv_lock()` inside LVGL callbacks (deadlock); only from other tasks
- Fonts enabled in lv_conf: montserrat 14, 16, 20, 24, 32, 38, 48. Reference custom fonts (`ui_font_ms*.c`) not migrated yet
- A new `lv_label` has default text "Text" — set the initial text explicitly

## 2026-11-29 — Test screen (BrightnessScreen)
- Black screen, black 99% panel, container 80%×50% centred, slider 90%×20% (top-middle, y=10), value label (white, montserrat 38) in the centre, Play/Stop button (240×80, bottom-centre, montserrat 32)
- Callback style like the reference screens: `setOnBrightnessChange(std::function<void(uint8_t)>)`, `setOnPlayToggle(std::function<void()>)`, `setPlaying(bool)`; `main.cpp` wires them to `display.setBrightness()` and `audio`
- Theme is the LVGL 9 default from lv_conf (`LV_THEME_DEFAULT_DARK 1`)

## 2026-11-29 — History of the display driver choice
- Step 0: Arduino_GFX 1.7 + LVGL 8.3.11 + SquareLine slider (commit 3d8e2fe): worked, no glitch (no audio yet)
- Step 1: LovyanGFX 1.2.7 + LVGL 9.2.2 (reference stack): slider/touch fine, no glitch while idle
- Step 2: + SD/audio → left/right shift during MP3 playback → Arduino_GFX with bounce buffers + LVGL 9.2.2 (now)
