#pragma once
#include <Arduino.h>
#include <functional>
#include <lvgl.h>

/**
 * BrightnessScreen
 *
 * Test screen: a slider that controls the backlight, with the current
 * value shown below it. The slider range is TFT_BRIGHTNESS_MIN..255.
 */
class BrightnessScreen {
public:
    using BrightnessCb = std::function<void(uint8_t)>;

    /** Build the widgets and load the screen. Call after DisplayManager::begin(). */
    void create(uint8_t initialBrightness);

    void setOnBrightnessChange(BrightnessCb cb) { _onBrightness = std::move(cb); }

    lv_obj_t* screen() const { return _scr; }

private:
    lv_obj_t*    _scr    = nullptr;
    lv_obj_t*    _slider = nullptr;
    lv_obj_t*    _value  = nullptr;
    BrightnessCb _onBrightness;

    static void _onSlider(lv_event_t *e);
};
