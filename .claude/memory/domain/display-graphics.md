# Domain — Display, graphics stack & the playback glitch (current state)

Stack: LovyanGFX 1.2.7 (RGB panel scanned from the PSRAM framebuffer) + LVGL 9.2.2 on espressif32 5.4.0 / arduino-esp32 2.0.17. Files: `include/lgfx_config.h`, `include/HardwareConfig.h`, `include/lv_conf.h`, `src/display/DisplayManager.{h,cpp}`, `src/display/lv_alloc.cpp`.

## 2026-11-29 — Glitch during MP3 playback: ROOT CAUSE and FIX (verified by the user on the alarm panel)
- Cause: the MP3 decoder state (libmad frame/synth, ~35 KB, a plain `malloc` inside ESP8266Audio) landed in PSRAM and competed with the display DMA for the PSRAM bus. Diagnostic runs (since removed): alarm panel without audio = stable; decoding with muted I2S = glitch; so it is the decoder, not I2S and not the UI redraws
- Fix 1: `AudioPlayer::_newMp3()` pre-allocates the decoder state in internal RAM via `AudioGeneratorMP3(preallocateSpace, size)` (no library patch). Result: stable screen, at most a barely visible glitch
- Fix 2: LVGL PARTIAL draw buffer is ONE 32 KB buffer (20 lines x 800 px) in internal RAM (PSRAM fallback) instead of 2x160 KB PSRAM. Do NOT enlarge: 64 KB left only ~6-10 KB internal heap during an alarm; 32 KB keeps ~43 KB free (idle ~158 KB). Watch `/api/status` `heapFree` when adding features
- Fix 3 (done before 1 and 2 existed): `vsync_back_porch = 40` in `lgfx_config.h`. Alarm-panel test: 8 baseline, 24 worse, 40 best (frame 29.07 ms), 100 worse (32.4 ms). Keep 40
- The same fix is described for the 4.3" reference project in `reference-project-glitch-fix.md` (repo root)
- Dead ends (do not retry): higher VSYNC interrupt priority (`esp_intr_alloc` returns `ESP_ERR_NOT_FOUND` for every level 2/3, IRAM or exclusive request; the old `-D LCD_ISR_HIGH_PRIORITY` experiment gave frames=0 and broke OTA); SD read-ahead buffer and SD mount from a core-0 task (no visible effect); Arduino_GFX 1.7 with bounce buffers (horizontal or vertical glitches); pioarduino / arduino-esp32 3.x (much worse glitch); audio is already pinned to core 0
- `/api/display` (GET, LAN) shows the VSYNC counters added by `scripts/patch_lovyangfx.py` (frames, min/max gap, jitter buckets; `?reset=1` clears). Idle: gap ~29.07 ms, jitter <100 µs; during playback 100-500 µs is normal
- The OTA screen tears during the firmware transfer: each flash sector write disables the CPU cache, so the panel DMA cannot read PSRAM. Accepted (user: "Leave as it is")

## 2026-11-29 — Pixel clock: 15 MHz (÷16 of 240 MHz) — the other values FAILED
- LovyanGFX derives the pixel clock from 240 MHz (`Bus_RGB.cpp`), so only integer divisors are clean: 16 MHz (÷15), 15 MHz (÷16), 12 MHz (÷20), 10 MHz (÷24)
- 12 MHz: panel shows its own white/red/green/blue TEST PATTERN (no valid RGB signal; the firmware keeps running, WiFi/OTA stay reachable). 14 MHz (fractional ÷17.14): fine after software resets but the test pattern after a COLD power cycle. 16 MHz: glitches more
- `TFT_PCLK_HZ = 15000000` in `HardwareConfig.h`, verified after real power cycles. Lesson: test every timing/porch change with a real power cycle, not only an OTA reset
- Timing (`lgfx_config.h`): hsync/vsync polarity 0, hsync porches 8/4/8, vsync front 8, pulse 4, back 40, `pclk_idle_high = 1`

## 2026-11-29 — Backlight (KEY FACT: inverted, minimum 10/255)
- GPIO 10, **active-low: duty 0 = brightest** (verified). Below ~40/1023 (≈10/255) the screen goes black
- `Light_PWM` in `lgfx_config.h` (inverted, 5 kHz); `DisplayManager::setBrightness(0..255)` clamps to `TFT_BRIGHTNESS_MIN` (10) and the reference screens use the same 10..255 range (`BRIGHTNESS_MIN` in `AppConfig.h`)

## 2026-11-29 — Touch (GT911) in DisplayManager
- Manual polling over `Wire1` (SDA 17, SCL 18, 100 kHz), address PROBED each boot (0x5D or 0x14, it changes between boots), coordinates flipped 180° (`800-x`, `480-y`), read by the LVGL indev callback. `DisplayManager::_initGT911()` owns `Wire1.begin()`; `SensorManager::begin` only sets the clock. Details: `domain/matouch-5inch-hardware.md`
- DisplayManager also holds the reference's OTA / busy / hotspot screens; `tick()` services LVGL during the blocking OTA transfer

## 2026-11-29 — LVGL 9.2.2 notes
- `LV_COLOR_16_SWAP` and `LV_TICK_CUSTOM` do not exist in 9.2.2 (ignored): px_map is native RGB565, tick via `lv_tick_set_cb(millis)` in `DisplayManager::begin()`
- `lv_alloc.cpp` (`LV_USE_STDLIB_MALLOC = LV_STDLIB_CUSTOM`): internal RAM first, PSRAM fallback
- `LV_USE_OS = LV_OS_FREERTOS`: never call `lv_lock()` inside LVGL callbacks (deadlock)
- API names: `lv_obj_remove_flag`, `lv_screen_load`, `lv_display_*`, `lv_indev_*`, `lv_button_create`; `flush_cb(lv_display_t*, const lv_area_t*, uint8_t*)`, `read_cb(lv_indev_t*, lv_indev_data_t*)`. A new `lv_label` has the default text "Text": set it explicitly
- `scripts/patch_lvgl.py` stubs the ARM-only assembly files (Helium/NEON) that break Xtensa builds

## 2026-11-29 — History of the driver choice (short)
- Arduino_GFX 1.7 + LVGL 8 slider (no audio) → LovyanGFX + LVGL 9 (fine idle) → with SD/audio the picture shifted during MP3 playback → tried Arduino_GFX bounce buffers (glitches) → compared stacks on a strong supply: pioarduino 3.2.1 severe, reference stack (2.0.17) better → pclk/back-porch tuning → decoder state in internal RAM (fix)
