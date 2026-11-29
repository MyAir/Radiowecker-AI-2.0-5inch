#include "DisplayManager.h"
#include <Wire.h>

// GT911 register map (subset)
static constexpr uint16_t GT911_REG_STATUS   = 0x814E; // bit7 = buffer ready, bits3:0 = touch count
static constexpr uint16_t GT911_REG_POINT1   = 0x814F; // start of the first 8-byte point block
static constexpr uint8_t  GT911_BUFFER_READY = 0x80;
static constexpr uint8_t  GT911_TOUCH_MASK   = 0x0F;

// Touch state cache (written by pollTouch(), read by _lvglTouch)
static volatile bool     s_touch_pressed = false;
static volatile uint16_t s_touch_x       = 0;
static volatile uint16_t s_touch_y       = 0;

// I2C address the GT911 answered on (0x5D or 0x14, chosen by INT level at reset)
static uint8_t s_gt911_addr = TOUCH_I2C_ADDR;

static DisplayManager *s_instance = nullptr;

void DisplayManager::begin() {
    s_instance = this;

    _gfx.init();
    _gfx.setRotation(0);
    _gfx.setBrightness(128);
    _gfx.fillScreen(TFT_BLACK);

    _initGT911();

    lv_init();
    lv_log_register_print_cb([](lv_log_level_t /*lvl*/, const char *buf) {
        Serial.print(buf);
    });
    // LVGL 9 uses lv_tick_set_cb(); the LV_TICK_CUSTOM macro is ignored
    lv_tick_set_cb([]() -> uint32_t { return (uint32_t)millis(); });

    // PARTIAL render mode: LVGL renders dirty rectangles into two PSRAM
    // scratch buffers; the flush callback pushes them into the panel
    // framebuffer via writePixels().
    constexpr uint32_t BUF_LINES = 100;  // 100 lines x 800 px x 2 B = 160 kB per buffer
    const size_t buf_size_bytes  = (size_t)TFT_WIDTH * BUF_LINES * sizeof(lv_color16_t);

    void *draw_buf1 = ps_malloc(buf_size_bytes);
    void *draw_buf2 = ps_malloc(buf_size_bytes);
    if (!draw_buf1 || !draw_buf2) {
        Serial.println("[Display] ERROR: PSRAM draw buffer allocation failed");
        return;
    }

    lv_display_t *disp = lv_display_create(TFT_WIDTH, TFT_HEIGHT);
    lv_display_set_buffers(disp, draw_buf1, draw_buf2, buf_size_bytes,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, _lvglFlush);
    lv_display_set_user_data(disp, this);

    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, _lvglTouch);
    lv_indev_set_user_data(touch, this);

    Serial.printf("[Display] LVGL %d.%d.%d, %d x %d, 2x %u B PSRAM draw buffers\n",
                  LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH,
                  TFT_WIDTH, TFT_HEIGHT, (unsigned)buf_size_bytes);
}

void DisplayManager::loop() {
    lv_timer_handler();
}

// GT911 register access. Plain STOP between the address write and the read
// (no repeated start), as in the known-working TAMC_GT911 library.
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
            // (TAMC_GT911's ROTATION_NORMAL did the same flip).
            int32_t x = TFT_WIDTH  - rawX;
            int32_t y = TFT_HEIGHT - rawY;
            x = constrain(x, 0, TFT_WIDTH  - 1);
            y = constrain(y, 0, TFT_HEIGHT - 1);

            if (!s_touch_pressed) {
                Serial.printf("[Touch] press raw=(%d,%d) -> (%d,%d)\n",
                              (int)rawX, (int)rawY, (int)x, (int)y);
            }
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
// Wire1 is owned here until sensors are migrated.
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
        Serial.println("[Touch] ERROR: GT911 not found on Wire1 (0x5D / 0x14)");
        return;
    }

    uint8_t res[4] = {0};
    gt911_read(0x8048, res, sizeof(res));   // configured X/Y output range
    Serial.printf("[Touch] GT911 at 0x%02X, configured range %ux%u\n", s_gt911_addr,
                  (unsigned)(res[0] | (res[1] << 8)), (unsigned)(res[2] | (res[3] << 8)));
    gt911_write(GT911_REG_STATUS, 0);
}

void DisplayManager::setBrightness(uint8_t brightness) {
    if (brightness < TFT_BRIGHTNESS_MIN) brightness = TFT_BRIGHTNESS_MIN;
    _gfx.setBrightness(brightness);
}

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
