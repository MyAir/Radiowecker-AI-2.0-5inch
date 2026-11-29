#include <Arduino.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <ui.h>
#include "touch.h"

#define GFX_BL 10

#define BL_PWM_FREQ 5000
#define BL_PWM_BITS 10
#define BL_PWM_MAX 1023 // matches slider range 0..1023
#define BL_LEVEL_MIN 40 // below this the screen goes fully black

static const uint16_t screenWidth = 800;
static const uint16_t screenHeight = 480;

static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf[screenWidth * screenHeight / 10];

Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    40 /* DE */, 41 /* VSYNC */, 39 /* HSYNC */, 42 /* PCLK */,
    45 /* R0 */, 48 /* R1 */, 47 /* R2 */, 21 /* R3 */, 14 /* R4 */,
    5 /* G0 */, 6 /* G1 */, 7 /* G2 */, 15 /* G3 */, 16 /* G4 */, 4 /* G5 */,
    8 /* B0 */, 3 /* B1 */, 46 /* B2 */, 9 /* B3 */, 1 /* B4 */,
    0 /* hsync_polarity */, 8 /* hsync_front_porch */, 4 /* hsync_pulse_width */, 8 /* hsync_back_porch */,
    0 /* vsync_polarity */, 8 /* vsync_front_porch */, 4 /* vsync_pulse_width */, 8 /* vsync_back_porch */,
    1 /* pclk_active_neg */, 16000000 /* prefer_speed */);

Arduino_RGB_Display *gfx = new Arduino_RGB_Display(
    screenWidth, screenHeight, rgbpanel, 0 /* rotation */, true /* auto_flush */);

// Backlight is active-low: duty 0 = brightest, max duty = dimmest
static void set_backlight(int32_t level)
{
    ledcWrite(GFX_BL, BL_PWM_MAX - constrain(level, BL_LEVEL_MIN, BL_PWM_MAX));
}

static void brightness_slider_cb(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    set_backlight(lv_slider_get_value(slider));
}

static void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p)
{
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);

    gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);

    lv_disp_flush_ready(disp);
}

static void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data)
{
    ts.read();
    if (ts.isTouched)
    {
        data->state = LV_INDEV_STATE_PR;
        data->point.x = ts.points[0].x;
        data->point.y = ts.points[0].y;
    }
    else
    {
        data->state = LV_INDEV_STATE_REL;
    }
}

void setup()
{
    Serial.begin(115200);
    Serial.printf("LVGL V%d.%d.%d\n", lv_version_major(), lv_version_minor(), lv_version_patch());

    lv_init();
    touch_init();

    gfx->begin();
    gfx->fillScreen(RGB565_BLACK);

    ledcAttach(GFX_BL, BL_PWM_FREQ, BL_PWM_BITS);
    set_backlight(BL_PWM_MAX);

    lv_disp_draw_buf_init(&draw_buf, buf, NULL, screenWidth * screenHeight / 10);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = screenWidth;
    disp_drv.ver_res = screenHeight;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    lv_indev_drv_register(&indev_drv);

    ui_init();

    // Limit the slider so the backlight can't be dimmed to fully black
    lv_slider_set_range(ui_Slider1, BL_LEVEL_MIN, BL_PWM_MAX);
    // Start at full brightness and let the slider control the backlight
    lv_slider_set_value(ui_Slider1, 1023, LV_ANIM_OFF);
    lv_event_send(ui_Slider1, LV_EVENT_VALUE_CHANGED, NULL); // updates the value text
    lv_obj_add_event_cb(ui_Slider1, brightness_slider_cb, LV_EVENT_VALUE_CHANGED, NULL);

    Serial.println("Setup done");
}

void loop()
{
    lv_timer_handler();
    delay(5);
}
