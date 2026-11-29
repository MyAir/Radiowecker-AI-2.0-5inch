# Domain — Graphics stack & Brightness Slider screen (current firmware)

## 2026-11-29 — KEY FACTS: backlight is INVERTED and brightness minimum is 10/255 (=40/1023)
- Backlight: GPIO 10, **active-low: duty 0 = brightest** (verified on hardware)
- Below ~40/1023 (≈10/255) the screen goes (nearly) black; 10, 20 (of 1023) were too low, 40 works (user-reported)
- Current code: LovyanGFX `Light_PWM` with `cfg.invert = true` (5 kHz) in `include/lgfx_config.h`, so `setBrightness(255)` = brightest; `DisplayManager::setBrightness()` clamps to `TFT_BRIGHTNESS_MIN` (10, in `include/HardwareConfig.h`); slider range is 10..255
- Same 10..255 range as the reference project's settings brightness slider (reference-project/Radiowecker-AI-2.0), so its screens migrate unchanged

## 2026-11-29 — Graphics stack (migration step 1, replaced the Arduino_GFX + LVGL 8 + SquareLine demo)
- Libraries: `lovyan03/LovyanGFX @ 1.2.7` + `lvgl/lvgl @ 9.2.2` (same as reference project) on pioarduino arduino-esp32 3.2.1; both compile and link; `lib_archive = no`, `-D LGFX_USE_V1`, `pre:scripts/patch_lvgl.py`
- Files: `include/HardwareConfig.h` (all pins), `include/lgfx_config.h` (LGFX class, RGB bus + Light_PWM), `include/lv_conf.h` (LVGL 9.2.2), `include/lv_alloc.h` + `src/display/lv_alloc.cpp` (LVGL malloc → internal RAM first, PSRAM fallback, needs `LV_USE_STDLIB_MALLOC = LV_STDLIB_CUSTOM`), `src/display/DisplayManager.{h,cpp}`, `src/display/BrightnessScreen.{h,cpp}`, `src/main.cpp`
- DisplayManager (trimmed from reference): `begin()`, `loop()` (lv_timer_handler), `pollTouch()`, `setBrightness(0..255)`, `gfx()`. LVGL PARTIAL render mode, 2× 160 kB PSRAM draw buffers (`ps_malloc`), flush = `startWrite/setAddrWindow/writePixels((lgfx::rgb565_t*)px_map)/endWrite`
- Touch: manual GT911 polling over `Wire1` (SDA 17, SCL 18, 400 kHz), **address 0x14 (probed)**, coordinates flipped 180° (`800-x`, `480-y`), cached in statics and read by the LVGL indev callback. See `domain/matouch-5inch-hardware.md` (Touch). LovyanGFX `Touch_GT911` is NOT used (legacy I2C driver conflicts with Wire1 on arduino-esp32 3.x). `DisplayManager::_initGT911()` calls `Wire1.begin()` for now — move it to the sensor manager when sensors are migrated
- Panel timings: manufacturer values (16 MHz, porches 8/4/8 on both axes, pclk_idle_high=1). The reference's 4.3" values (14 MHz, hsync_bp 16, vsync 4/4/4) were a workaround for that board
- Build flags: `ARDUINO_USB_CDC_ON_BOOT=0`, `ARDUINO_USB_MODE=0` (Serial on the CP2104 UART; GPIO 19/20 stay free for I2S). `-mfix-esp32-psram-cache-issue` dropped (not needed for S3 on 3.x)

## 2026-11-29 — LVGL 9.2.2 notes
- `LV_COLOR_16_SWAP` does NOT exist in LVGL 9.2.2 (reference defined it, it is ignored); px_map is native RGB565, so the flush passes it as `lgfx::rgb565_t*`
- `LV_TICK_CUSTOM` is ignored too: use `lv_tick_set_cb(millis)` (done in `DisplayManager::begin()`)
- API names: `lv_obj_remove_flag`, `lv_screen_load`, `lv_display_*`, `lv_indev_*`; callback signatures `flush_cb(lv_display_t*, const lv_area_t*, uint8_t*)`, `read_cb(lv_indev_t*, lv_indev_data_t*)`
- `LV_USE_OS = LV_OS_FREERTOS`: never call `lv_lock()` inside LVGL callbacks (deadlock); only from other tasks
- Fonts enabled in lv_conf: montserrat 14, 16, 20, 24, 32, 38, 48. Reference custom fonts (`ui_font_ms*.c`) not migrated yet

## 2026-11-29 — Brightness test screen (BrightnessScreen)
- Replicates the old SquareLine screen in plain LVGL 9 code: black screen, black 99% panel, container 80%×50% centred, slider 90%×20% (top-middle, y=10), value label (white, montserrat 38) in the centre
- Callback style like the reference screens: `setOnBrightnessChange(std::function<void(uint8_t)>)`; `main.cpp` wires it to `display.setBrightness()`
- Theme is the LVGL 9 default from lv_conf (`LV_THEME_DEFAULT_DARK 1`), so slider colours differ slightly from the old light-theme screen

## 2026-11-29 — Reference project's glitch on arduino-esp32 3.x: NOT seen here
- The reference (4.3" board) saw a per-second horizontal image shift with arduino-esp32 3.x + LovyanGFX 1.2.21 and went back to 2.0.17 + LovyanGFX 1.2.7 (its notes: `reference-project/Radiowecker-AI-2.0/.claude/memory/domain/esp32-s3-lvgl.md`)
- On the 5" board LovyanGFX 1.2.7 + LVGL 9.2.2 on arduino-esp32 3.2.1 works: user confirmed the slider screen, touch and brightness work as expected (no glitch reported). Migration step 1 (graphics) is verified on hardware
- Watch for the shift again once more screens/WiFi/audio load the PSRAM bandwidth; remedies then: lower pclk (reference found 14 MHz helped) or fall back to espressif32 5.4.0 + arduino-esp32 2.0.17
