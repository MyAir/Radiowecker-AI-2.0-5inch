#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "lgfx_config.h"

/**
 * DisplayManager
 *
 * Owns the LGFX driver (LovyanGFX) and the LVGL runtime.
 * Call begin() once in setup(), then pollTouch() and loop() every iteration.
 */
class DisplayManager {
public:
    /** Initialise LGFX, LVGL, draw buffers, flush/touch callbacks. */
    void begin();

    /** Drives the LVGL timer engine; call from loop(). */
    void loop();

    /** Read the GT911 over Wire1 and cache the state for the LVGL indev
     *  callback. Call from the main loop so the I2C bus is only used from
     *  one task. */
    void pollTouch();

    /** Set backlight brightness (clamped to TFT_BRIGHTNESS_MIN..255, 255 = full on). */
    void setBrightness(uint8_t brightness);

    /** Expose the LGFX instance for direct drawing if needed. */
    LGFX& gfx() { return _gfx; }

private:
    LGFX _gfx;

    /** Reset pulse and Wire1 setup for the GT911. */
    void _initGT911();

    static void _lvglFlush(lv_display_t *display, const lv_area_t *area, uint8_t *px_map);
    static void _lvglTouch(lv_indev_t *indev, lv_indev_data_t *data);
};
