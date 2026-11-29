# Domain — Brightness Slider App (current firmware)

## 2026-11-29 — KEY FACTS: backlight is INVERTED and slider minimum is 40
- Backlight: GPIO 10, 10-bit PWM @ 5 kHz, **active-low: duty 0 = brightest, duty 1023 = dimmest** (verified on hardware; matches manufacturer demo, LOW = on)
- `set_backlight(level)` writes `ledcWrite(GFX_BL, 1023 - constrain(level, BL_LEVEL_MIN, 1023))` so slider low = dim, slider high = bright (the reference code wrote the raw value, which made the slider appear inverted)
- **Lower limit = 40** (`BL_LEVEL_MIN`): below that the screen goes (nearly) black. 10 and 20 were tried first and were still too low (user-reported)
- Slider range is set in app code: `lv_slider_set_range(ui_Slider1, BL_LEVEL_MIN, BL_PWM_MAX)` after `ui_init()`. The generated `lib/ui` code still says 0..1023 — don't edit it, a SquareLine re-export would overwrite the limit

## 2026-11-29 — Current state
- All old Radiowecker code was removed from `src/`, `include/`, `scripts/`; firmware restarted from the manufacturer "Brightness_5inch" reference (`reference-project/5inch/Brightness_5inch`, LVGL 8.3.11 + SquareLine UI)
- Screen: one slider + value label (`ui_Slider1`, `ui_BrightValueTxt`, font montserrat 38), SquareLine-generated in `lib/ui`
- Files: `src/main.cpp` (display, LVGL, backlight), `src/touch.h` (GT911 via TAMC_GT911), `include/lv_conf.h` (copied from reference; `LV_COLOR_16_SWAP 0`, `LV_TICK_CUSTOM` with millis, montserrat 14 + 38)
- Status: builds, flashes and runs on the board (RAM 45.9%, flash 10.6%); starts at full brightness

## 2026-11-29 — Porting notes (reference → arduino-esp32 3.x)
- Arduino_GFX >=1.6 API: `Arduino_ESP32RGBPanel(DE,VSYNC,HSYNC,PCLK,R0..R4,G0..G5,B0..B4, hsync_pol,hfp,hpw,hbp, vsync_pol,vfp,vpw,vbp, pclk_active_neg, 16000000)` + `Arduino_RGB_Display(800,480,panel,0,true)`; `BLACK` macro gone → use `RGB565_BLACK`
- LEDC 3.x API: `ledcAttach(pin, freq, bits)` and `ledcWrite(pin, duty)` (pin-based, no channels)
- LVGL 8 flush: `gfx->draw16bitRGBBitmap(...)` (LV_COLOR_16_SWAP=0 required by SquareLine `ui.c`); draw buffer = 800*480/10 pixels in DRAM
- Touch read: `ts.read(); ts.isTouched; ts.points[0].x/y` polled in LVGL indev read_cb
