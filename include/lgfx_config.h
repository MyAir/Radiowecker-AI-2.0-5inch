#pragma once

// LovyanGFX configuration for:
//   Makerfabs Matouch ESP32-S3 Parallel TFT with Touch 5"
//   Panel:   800x480 RGB565 parallel
//   Touch:   GT911, polled manually in DisplayManager (not via LovyanGFX)
//   BL:      GPIO10 PWM, active-low (duty 0 = full brightness)

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include "HardwareConfig.h"

class LGFX : public lgfx::LGFX_Device {

    lgfx::Panel_RGB   _panel_instance;
    lgfx::Bus_RGB     _bus_instance;
    lgfx::Light_PWM   _light_instance;

public:
    LGFX() {
        {
            auto cfg = _bus_instance.config();
            cfg.panel = &_panel_instance;

            cfg.pin_pclk    = TFT_PCLK_PIN;
            cfg.pin_vsync   = TFT_VSYNC_PIN;
            cfg.pin_hsync   = TFT_HSYNC_PIN;
            cfg.pin_henable = TFT_DE_PIN;

            // Blue[0..4]
            cfg.pin_d0  = TFT_B0_PIN;
            cfg.pin_d1  = TFT_B1_PIN;
            cfg.pin_d2  = TFT_B2_PIN;
            cfg.pin_d3  = TFT_B3_PIN;
            cfg.pin_d4  = TFT_B4_PIN;

            // Green[0..5]
            cfg.pin_d5  = TFT_G0_PIN;
            cfg.pin_d6  = TFT_G1_PIN;
            cfg.pin_d7  = TFT_G2_PIN;
            cfg.pin_d8  = TFT_G3_PIN;
            cfg.pin_d9  = TFT_G4_PIN;
            cfg.pin_d10 = TFT_G5_PIN;

            // Red[0..4]
            cfg.pin_d11 = TFT_R0_PIN;
            cfg.pin_d12 = TFT_R1_PIN;
            cfg.pin_d13 = TFT_R2_PIN;
            cfg.pin_d14 = TFT_R3_PIN;
            cfg.pin_d15 = TFT_R4_PIN;

            // Timings from the manufacturer's LovyanGFX demo
            cfg.freq_write        = TFT_PCLK_HZ;
            cfg.hsync_polarity    = 0;
            cfg.hsync_front_porch = 8;
            cfg.hsync_pulse_width = 4;
            cfg.hsync_back_porch  = 8;
            cfg.vsync_polarity    = 0;
            cfg.vsync_front_porch = 8;
            cfg.vsync_pulse_width = 4;
            cfg.vsync_back_porch  = 40;   // time budget for the VSYNC ISR to restart the DMA (40 was the best of 8/24/40/100 on the alarm panel)
            cfg.pclk_idle_high    = 1;

            _bus_instance.config(cfg);
        }
        _panel_instance.setBus(&_bus_instance);

        {
            auto cfg = _panel_instance.config();
            cfg.memory_width  = TFT_WIDTH;
            cfg.memory_height = TFT_HEIGHT;
            cfg.panel_width   = TFT_WIDTH;
            cfg.panel_height  = TFT_HEIGHT;
            cfg.offset_x      = 0;
            cfg.offset_y      = 0;
            _panel_instance.config(cfg);
        }
        {
            auto cfg = _panel_instance.config_detail();
            cfg.use_psram = 1;
            _panel_instance.config_detail(cfg);
        }

        // Backlight is active-low: invert so setBrightness(255) = brightest
        {
            auto cfg = _light_instance.config();
            cfg.pin_bl      = TFT_BACKLIGHT_PIN;
            cfg.invert      = true;
            cfg.freq        = 5000;
            cfg.pwm_channel = 7;
            _light_instance.config(cfg);
            _panel_instance.light(&_light_instance);
        }

        setPanel(&_panel_instance);
    }
};
