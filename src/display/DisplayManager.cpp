#include "DisplayManager.h"
#include "../config.h"
#include "../serial_safe.h"
#include <esp_heap_caps.h>
#include <Wire.h>

// ---------------------------------------------------------------------------
// GT911 register map (subset)
// ---------------------------------------------------------------------------
static constexpr uint16_t GT911_REG_STATUS   = 0x814E; // bit7 = buffer ready, bits3:0 = touch count
static constexpr uint16_t GT911_REG_POINT1   = 0x814F; // start of the first 8-byte point block
static constexpr uint8_t  GT911_BUFFER_READY = 0x80;
static constexpr uint8_t  GT911_TOUCH_MASK   = 0x0F;

// Touch state cache (written by pollTouch() in the main loop, read by _lvglTouch)
static volatile bool     s_touch_pressed = false;
static volatile uint16_t s_touch_x       = 0;
static volatile uint16_t s_touch_y       = 0;

// I2C address the GT911 answered on (0x5D or 0x14, it changes between boots
// because INT is not connected)
static uint8_t s_gt911_addr = TOUCH_I2C_ADDR;

static DisplayManager *s_instance = nullptr;

// ---------------------------------------------------------------------------
// begin()
// ---------------------------------------------------------------------------
void DisplayManager::begin() {
    s_instance = this;

    _gfx.init();
    _gfx.setRotation(0);
    _gfx.setBrightness(128);   // ~50 % on startup
    _gfx.fillScreen(TFT_BLACK);

    _initGT911();

    lv_init();
    lv_log_register_print_cb([](lv_log_level_t /*lvl*/, const char *buf) {
        serial_safe_write(buf);
    });
    // LVGL 9 uses lv_tick_set_cb(); the LV_TICK_CUSTOM macro is ignored
    lv_tick_set_cb([]() -> uint32_t { return (uint32_t)millis(); });

    // PARTIAL render mode: LVGL renders dirty rectangles into one scratch
    // buffer in internal RAM (keeps rendering off the PSRAM bus that the
    // panel DMA scans); the flush callback pushes it into the panel
    // framebuffer via writePixels(). Falls back to PSRAM if internal RAM is short.
    constexpr uint32_t BUF_LINES = 20;   // 20 lines x 800 px x 2 B = 32 kB (internal RAM is scarce while an alarm plays)
    const size_t buf_size_bytes  = (size_t)TFT_WIDTH * BUF_LINES * sizeof(lv_color16_t);

    void* draw_buf1 = heap_caps_malloc(buf_size_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const char* bufMem = "internal RAM";
    if (!draw_buf1) {
        draw_buf1 = ps_malloc(buf_size_bytes);
        bufMem = "PSRAM";
    }
    if (!draw_buf1) {
        serial_safe_println("[Display] ERROR: draw buffer allocation failed");
        return;
    }

    lv_display_t *disp = lv_display_create(TFT_WIDTH, TFT_HEIGHT);
    lv_display_set_buffers(disp, draw_buf1, nullptr, buf_size_bytes,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, _lvglFlush);
    lv_display_set_user_data(disp, this);

    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, _lvglTouch);
    lv_indev_set_user_data(touch, this);

    serial_safe_printf("[Display] LVGL %d.%d.%d, %d x %d, 1x %u B draw buffer in %s\n",
                       LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH,
                       TFT_WIDTH, TFT_HEIGHT, (unsigned)buf_size_bytes, bufMem);
}

void DisplayManager::loop() {
    lv_timer_handler();
}

// ---------------------------------------------------------------------------
// GT911 touch — manual polling over Wire1
// ---------------------------------------------------------------------------
// Plain STOP between the address write and the read (no repeated start), as in
// the known-working TAMC_GT911 library.
static bool gt911_read(uint16_t reg, uint8_t *buf, uint8_t len) {
    Wire1.beginTransmission(s_gt911_addr);
    Wire1.write((uint8_t)(reg >> 8));
    Wire1.write((uint8_t)(reg & 0xFF));
    if (Wire1.endTransmission() != 0) return false;
    if (Wire1.requestFrom((int)s_gt911_addr, (int)len) != len) return false;
    for (uint8_t i = 0; i < len; i++) buf[i] = Wire1.read();
    return true;
}

static void gt911_write(uint16_t reg, uint8_t val) {
    Wire1.beginTransmission(s_gt911_addr);
    Wire1.write((uint8_t)(reg >> 8));
    Wire1.write((uint8_t)(reg & 0xFF));
    Wire1.write(val);
    Wire1.endTransmission();
}

void DisplayManager::pollTouch() {
    uint8_t status;
    if (!gt911_read(GT911_REG_STATUS, &status, 1)) return;

    // Only act on a frame the controller has finished writing
    if (!(status & GT911_BUFFER_READY)) {
        return;
    }

    const uint8_t n_points = status & GT911_TOUCH_MASK;
    if (n_points >= 1 && n_points <= 5) {
        // Point block (8 B): +0 track-id, +1 X_lo, +2 X_hi, +3 Y_lo, +4 Y_hi, +5/+6 size
        uint8_t p[8];
        if (gt911_read(GT911_REG_POINT1, p, sizeof(p))) {
            const int32_t rawX = (int32_t)((p[2] << 8) | p[1]);
            const int32_t rawY = (int32_t)((p[4] << 8) | p[3]);

            // The panel is mounted rotated 180 degrees relative to the GT911
            int32_t x = TFT_WIDTH  - rawX;
            int32_t y = TFT_HEIGHT - rawY;
            x = constrain(x, 0, TFT_WIDTH  - 1);
            y = constrain(y, 0, TFT_HEIGHT - 1);

#if LOG_TOUCH
            if (!s_touch_pressed) {
                serial_safe_printf("[Touch] press raw=(%d,%d) -> (%d,%d)\n",
                                   (int)rawX, (int)rawY, (int)x, (int)y);
            }
#endif
            s_touch_x = (uint16_t)x;
            s_touch_y = (uint16_t)y;
            s_touch_pressed = true;
        }
    } else {
        s_touch_pressed = false;
    }

    // Clear the status register so the controller can write the next frame
    gt911_write(GT911_REG_STATUS, 0);
}

// Reset pulse with INT not connected, then probe both possible I2C addresses.
// This owns Wire1.begin(): the Mabee sensors share the bus and are started
// afterwards by SensorManager.
void DisplayManager::_initGT911() {
    pinMode(TOUCH_RST_PIN, OUTPUT);
    digitalWrite(TOUCH_RST_PIN, LOW);
    delay(10);
    digitalWrite(TOUCH_RST_PIN, HIGH);
    delay(100);   // GT911 boot-up time
    Wire1.begin(TOUCH_SDA_PIN, TOUCH_SCL_PIN, TOUCH_I2C_FREQ);

    const uint8_t candidates[] = {TOUCH_I2C_ADDR, 0x14};
    bool found = false;
    for (uint8_t addr : candidates) {
        Wire1.beginTransmission(addr);
        if (Wire1.endTransmission() == 0) {
            s_gt911_addr = addr;
            found = true;
            break;
        }
    }
    if (!found) {
        serial_safe_println("[Touch] ERROR: GT911 not found on Wire1 (0x5D / 0x14)");
        return;
    }
    serial_safe_printf("[Touch] GT911 at 0x%02X\n", s_gt911_addr);
    gt911_write(GT911_REG_STATUS, 0);
}

// ---------------------------------------------------------------------------
// setBrightness() — clamped: below TFT_BRIGHTNESS_MIN the panel goes black
// ---------------------------------------------------------------------------
void DisplayManager::setBrightness(uint8_t brightness) {
    if (brightness < TFT_BRIGHTNESS_MIN) brightness = TFT_BRIGHTNESS_MIN;
    _gfx.setBrightness(brightness);
}

// ---------------------------------------------------------------------------
// showHotspotScreen()
// ---------------------------------------------------------------------------
void DisplayManager::showHotspotScreen(const char* ssid) {
    lv_lock();
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0f0f1a), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *cont = lv_obj_create(scr);
    lv_obj_set_size(cont, LV_PCT(70), LV_SIZE_CONTENT);
    lv_obj_center(cont);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_color(cont, lv_color_hex(0x1a1a30), 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_radius(cont, 12, 0);
    lv_obj_set_style_pad_all(cont, 28, 0);
    lv_obj_set_style_pad_row(cont, 12, 0);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *icon = lv_label_create(cont);
    lv_label_set_text(icon, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(0x7eb3ff), 0);

    lv_obj_t *title = lv_label_create(cont);
    lv_label_set_text(title, "WiFi Setup");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x7eb3ff), 0);

    lv_obj_t *instr = lv_label_create(cont);
    lv_label_set_text(instr, "Connect to the WiFi hotspot:");
    lv_obj_set_style_text_font(instr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(instr, lv_color_hex(0x8888aa), 0);

    lv_obj_t *ssidLabel = lv_label_create(cont);
    lv_label_set_text(ssidLabel, ssid);
    lv_obj_set_style_text_font(ssidLabel, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(ssidLabel, lv_color_hex(0xe0e0f0), 0);

    lv_obj_t *sub = lv_label_create(cont);
    lv_label_set_text(sub, "then open 192.168.4.1 in your browser");
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(sub, lv_color_hex(0x8888aa), 0);
    lv_unlock();
}

// ---------------------------------------------------------------------------
// showOtaScreen() — full-screen "OTA update in progress" with progress bar
// ---------------------------------------------------------------------------
void DisplayManager::showOtaScreen(const char* hostname) {
    lv_lock();

    lv_obj_t *scr = lv_scr_act();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0f0f1a), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *cont = lv_obj_create(scr);
    lv_obj_set_size(cont, LV_PCT(75), LV_SIZE_CONTENT);
    lv_obj_center(cont);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_color(cont, lv_color_hex(0x1a1a30), 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_radius(cont, 12, 0);
    lv_obj_set_style_pad_all(cont, 28, 0);
    lv_obj_set_style_pad_row(cont, 14, 0);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *icon = lv_label_create(cont);
    lv_label_set_text(icon, LV_SYMBOL_DOWNLOAD);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(0x7eb3ff), 0);

    lv_obj_t *title = lv_label_create(cont);
    lv_label_set_text(title, "Firmware Update");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x7eb3ff), 0);

    lv_obj_t *host = lv_label_create(cont);
    lv_label_set_text_fmt(host, "Receiving update for %s", hostname ? hostname : "device");
    lv_obj_set_style_text_font(host, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(host, lv_color_hex(0x8888aa), 0);

    // Reset last-rendered percent so the next updateOtaProgress(0) draws.
    _otaLastPct = 0xFF;

    _otaBar = lv_bar_create(cont);
    lv_obj_set_size(_otaBar, LV_PCT(95), 24);
    lv_bar_set_range(_otaBar, 0, 100);
    lv_bar_set_value(_otaBar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(_otaBar, lv_color_hex(0x0f0f1a), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_otaBar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(_otaBar, lv_color_hex(0x333355), LV_PART_MAIN);
    lv_obj_set_style_border_width(_otaBar, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(_otaBar, 6, LV_PART_MAIN);
    lv_obj_set_style_bg_color(_otaBar, lv_color_hex(0x3a7bd5), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(_otaBar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(_otaBar, 6, LV_PART_INDICATOR);

    _otaPctLbl = lv_label_create(cont);
    lv_label_set_text(_otaPctLbl, "0 %");
    lv_obj_set_style_text_font(_otaPctLbl, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(_otaPctLbl, lv_color_hex(0xe0e0f0), 0);

    _otaStatus = lv_label_create(cont);
    lv_label_set_text(_otaStatus, "Do not power off the device.");
    lv_obj_set_style_text_font(_otaStatus, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(_otaStatus, lv_color_hex(0x8888aa), 0);

    lv_unlock();

    // Force first frame so the screen is on display before the transfer begins.
    tick();
}

// ---------------------------------------------------------------------------
// updateOtaProgress() — repaint only when the integer percent advances
// ---------------------------------------------------------------------------
void DisplayManager::updateOtaProgress(uint8_t percent) {
    if (percent > 100) percent = 100;
    if (_otaBar == nullptr) return;
    if (percent == _otaLastPct) return;
    _otaLastPct = percent;
    lv_lock();
    lv_bar_set_value(_otaBar, percent, LV_ANIM_OFF);
    if (_otaPctLbl) lv_label_set_text_fmt(_otaPctLbl, "%u %%", (unsigned)percent);
    lv_unlock();
    tick();
}

void DisplayManager::showOtaError(const char* msg) {
    if (_otaStatus == nullptr) return;
    lv_lock();
    lv_label_set_text_fmt(_otaStatus, "Update failed: %s", msg ? msg : "unknown");
    lv_obj_set_style_text_color(_otaStatus, lv_color_hex(0xff6666), 0);
    if (_otaPctLbl) {
        lv_obj_set_style_text_color(_otaPctLbl, lv_color_hex(0xff6666), 0);
    }
    lv_unlock();
    tick();
}

// ---------------------------------------------------------------------------
// showBusy() / hideBusy() — hourglass overlay on the top layer
// ---------------------------------------------------------------------------
// No lv_lock(): called from LVGL callbacks that already hold the mutex.
void DisplayManager::showBusy(const char* text) {
    if (_busyOverlay) return;

    _busyOverlay = lv_obj_create(lv_layer_top());
    lv_obj_set_size(_busyOverlay, TFT_WIDTH, TFT_HEIGHT);
    lv_obj_set_pos(_busyOverlay, 0, 0);
    lv_obj_set_style_radius(_busyOverlay, 0, 0);
    lv_obj_set_style_border_width(_busyOverlay, 0, 0);
    lv_obj_set_style_bg_color(_busyOverlay, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(_busyOverlay, LV_OPA_80, 0);
    lv_obj_clear_flag(_busyOverlay, LV_OBJ_FLAG_SCROLLABLE);

    // Hourglass drawn as one polyline (no glyph for it in the fonts).
    static const lv_point_precise_t pts[] = {
        {6, 2}, {54, 2}, {30, 45}, {54, 88}, {6, 88}, {30, 45}, {6, 2}
    };
    lv_obj_t* glass = lv_line_create(_busyOverlay);
    lv_line_set_points(glass, pts, sizeof(pts) / sizeof(pts[0]));
    lv_obj_set_style_line_color(glass, lv_color_hex(0xC86E0F), 0);
    lv_obj_set_style_line_width(glass, 5, 0);
    lv_obj_set_style_line_rounded(glass, true, 0);
    lv_obj_align(glass, LV_ALIGN_CENTER, 0, -25);

    lv_obj_t* lbl = lv_label_create(_busyOverlay);
    lv_label_set_text(lbl, text ? text : "");
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xC86E0F), 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 60);
}

void DisplayManager::hideBusy() {
    if (!_busyOverlay) return;
    lv_obj_delete(_busyOverlay);
    _busyOverlay = nullptr;
}

// ---------------------------------------------------------------------------
// tick() — service LVGL once (used during a blocking OTA transfer)
// ---------------------------------------------------------------------------
void DisplayManager::tick() {
    lv_timer_handler();
}

// ---------------------------------------------------------------------------
// LVGL callbacks
// ---------------------------------------------------------------------------
void DisplayManager::_lvglFlush(lv_display_t *display, const lv_area_t *area, uint8_t *px_map) {
    const int32_t w = area->x2 - area->x1 + 1;
    const int32_t h = area->y2 - area->y1 + 1;

    auto &gfx = s_instance->_gfx;
    gfx.startWrite();
    gfx.setAddrWindow(area->x1, area->y1, w, h);
    gfx.writePixels((const lgfx::rgb565_t *)px_map, (uint32_t)w * (uint32_t)h);
    gfx.endWrite();

    lv_display_flush_ready(display);
}

void DisplayManager::_lvglTouch(lv_indev_t * /*indev*/, lv_indev_data_t *data) {
    data->state   = s_touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->point.x = static_cast<int32_t>(s_touch_x);
    data->point.y = static_cast<int32_t>(s_touch_y);
}
