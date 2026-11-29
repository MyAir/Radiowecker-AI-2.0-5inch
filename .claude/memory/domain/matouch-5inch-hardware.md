# Matouch ESP32-S3 Parallel TFT with Touch 5" (Makerfabs E32S3RGB5) — Hardware Facts

Sources: manufacturer GitHub repo (example/LovyanGFX_demo, SD_demo, display_and_touch_test) and wiki. Pins marked "verified" are confirmed working in this project.

## 2026-11-29 — POWER: weak USB supply causes brownouts/crashes during audio (verified)
- With playback on a weak USB port/cable (PC behind hubs, thin cable) the board crashed within ~15 s in random ways: `rtc_brownout_isr_handler` reset (rst:0x3), `assert spinlock_acquire lock->count == 0` inside `lcd_rgb_panel_eof_handler`, `xQueueSemaphoreTake` NULL in the I2C driver, `Interrupt wdt timeout on CPU1`, and a bogus I2S sample rate (`i2s_std_calculate_clock: sample rate is too large`, audio then stays silent). A stronger supply / different USB cable removed ALL of them (user confirmed)
- Rule: when crashes look random and only occur while the speaker amp plays, suspect power first; use a good cable and a 5 V ≥2 A source (wall charger / powered hub, native USB-C port) before debugging software
- `LoggedI2SOutput` in `AudioPlayer.cpp` now ignores sample rates outside 8000..96000 so a corrupted decoder frame can no longer kill the I2S output

## 2026-11-29 — Specs
- MCU ESP32-S3-WROOM-1-N16R8: 16 MB flash, 8 MB OPI PSRAM, WiFi + BT 5.0
- LCD: 5" IPS, 800x480, 24-bit RGB interface (ST7262-class, 16-bit RGB565 wired), 5-point capacitive touch GT911
- Dual USB-C (CP2104 UART + native USB), flash + reset buttons, microSD, Mabee: 1x I2C + 1x GPIO
- Arduino IDE settings: board "ESP32S3 Dev Module", flash 16MB, partition "16M Flash (3MB APP/9.9MB FATFS)", PSRAM "OPI PSRAM"
- Manufacturer examples use Arduino_GFX 1.3.1, TAMC_GT911 1.0.2, LovyanGFX 1.2.0, JPEGDEC 1.2.7 with arduino-esp32 2.0.16

## 2026-11-29 — RGB display pins (800x480) — verified
- DE=40, VSYNC=41, HSYNC=39, PCLK=42
- R0..R4 = 45, 48, 47, 21, 14
- G0..G5 = 5, 6, 7, 15, 16, 4
- B0..B4 = 8, 3, 46, 9, 1
- Timing: hsync/vsync polarity 0; front porch 8, pulse width 4, back porch 8 (both axes); Arduino_GFX `pclk_active_neg=1` (LovyanGFX `pclk_idle_high=1`); 16 MHz pixel clock
- LovyanGFX variant of the same pins/timing (manufacturer demo; used briefly, replaced by Arduino_GFX because of the audio glitch): Bus_RGB d0..d4=B0..B4, d5..d10=G0..G5, d11..d15=R0..R4, pin_henable=DE; Panel_RGB memory/panel 800x480, offsets 0

## 2026-11-29 — Backlight
- GPIO 10, active-low PWM (duty 0 = brightest), usable level range 10..255 (≈40..1023 on a 10-bit scale) — details in `domain/brightness-slider-app.md`
- Manufacturer LovyanGFX demo does not use Light_PWM (commented out, pin_bl = GPIO 10); its Arduino_GFX demo fades with `ledcSetup(ch, 50000 Hz, 8 bit)`

## 2026-11-29 — Touch (GT911) — verified
- I2C port I2C_NUM_1, SDA=17, SCL=18, 400 kHz, RST=38, INT not connected (-1, polling mode)
- Resolution 800x480 (board v1.3; boards v1.1/v1.2 use INT=38, RST=NC, 480x272 — ignore)
- Reset sequence: RST LOW 500 ms, HIGH 500 ms, then init
- GT911 I2C address is **0x14 or 0x5D, and it changes between boots** (INT is not connected, so the level at reset floats). Both were seen on this board; a hardcoded address makes touch silently dead on some boots
- `DisplayManager::_initGT911()` probes 0x5D then 0x14 on every boot and logs `[Touch] GT911 at 0x.., configured range 800x480` (configured range is already 800x480)
- Coordinates: panel is mounted 180° rotated vs the GT911 → `x = 800 - rawX`, `y = 480 - rawY` (what TAMC_GT911 `ROTATION_NORMAL` did); on the 4.3" board raw coordinates were used directly
- Read registers with a plain STOP between address write and read (like TAMC), not a repeated start
- TAMC_GT911 library notes: its `setResolution()` config rewrite uses a buggy checksum (uninitialised var) and likely never took effect — not needed, GT911 is already configured 800x480

## 2026-11-29 — microSD (SD_MMC, NOT SPI) — verified (mounts, SDHC 14950 MB)
- SD_MMC 1-bit mode: CMD=11, CLK=12, D0=13
- Code: `SD_MMC.setPins(12 /*CLK*/, 11 /*CMD*/, 13 /*D0*/); SD_MMC.begin("/sdcard", true /*1-bit*/, true /*format if fail*/)`
- GPIO 10 is the backlight, so there is no SPI-style SD chip select on this board

## 2026-11-29 — I2S audio — pins used by the audio player (see `domain/sd-audio.md`)
- I2S_DOUT=19, I2S_BCLK=20, I2S_LRC=2
- Verify against `hardware/` schematic in the manufacturer repo before enabling audio

## 2026-11-29 — Repo layout (manufacturer GitHub)
- `example/`: LVGL_test (SquareLine export), LovyanGFX_demo, PDQgraphicstest, SD files (images for SD_demo), SD_demo, display_and_touch_test
- `PlatformIO/`: zips of LovyanGFX_demo, SD_demo, display_and_touch_test
- `hardware/` (schematic), `datasheet/`, `Youtube vedio code/`
- Wiki LVGL flow: SquareLine Studio template "MaTouch ESP32-S3 5" Parallel", copy lv_conf.h into lvgl/src; for portrait use `disp_drv.sw_rotate = 1; disp_drv.rotated = LV_DISP_ROT_90;` (LVGL 8)
- Wiki FAQ: Arduino_GFX >=1.3.7 changed API — see `domain/brightness-slider-app.md` for the form in use
