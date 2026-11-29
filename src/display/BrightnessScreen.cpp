#include "BrightnessScreen.h"
#include "HardwareConfig.h"

void BrightnessScreen::create(uint8_t initialBrightness) {
    _scr = lv_obj_create(nullptr);
    lv_obj_remove_flag(_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(_scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(_scr, LV_OPA_COVER, 0);

    lv_obj_t *panel = lv_obj_create(_scr);
    lv_obj_set_size(panel, lv_pct(99), lv_pct(99));
    lv_obj_set_pos(panel, 1, 1);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);

    lv_obj_t *container = lv_obj_create(panel);
    lv_obj_remove_style_all(container);
    lv_obj_set_size(container, lv_pct(80), lv_pct(50));
    lv_obj_align(container, LV_ALIGN_CENTER, 0, 0);
    lv_obj_remove_flag(container, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));

    _slider = lv_slider_create(container);
    lv_slider_set_range(_slider, TFT_BRIGHTNESS_MIN, 255);
    lv_slider_set_value(_slider, initialBrightness, LV_ANIM_OFF);
    lv_obj_set_size(_slider, lv_pct(90), lv_pct(20));
    lv_obj_align(_slider, LV_ALIGN_TOP_MID, 0, 10);

    _value = lv_label_create(container);
    lv_obj_align(_value, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(_value, lv_color_white(), 0);
    lv_obj_set_style_text_font(_value, &lv_font_montserrat_38, 0);
    lv_label_set_text_fmt(_value, "%d", (int)lv_slider_get_value(_slider));

    lv_obj_add_event_cb(_slider, _onSlider, LV_EVENT_VALUE_CHANGED, this);

    lv_screen_load(_scr);
}

void BrightnessScreen::_onSlider(lv_event_t *e) {
    auto *self = static_cast<BrightnessScreen*>(lv_event_get_user_data(e));
    const int32_t v = lv_slider_get_value(self->_slider);
    lv_label_set_text_fmt(self->_value, "%d", (int)v);
    if (self->_onBrightness) self->_onBrightness((uint8_t)v);
}
