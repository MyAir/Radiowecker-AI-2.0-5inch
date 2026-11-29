#pragma once

// Makerfabs Matouch ESP32-S3 Parallel TFT with Touch 5" (E32S3RGB5)
// All pin/address definitions live here.

// ---------------------------------------------------------------------------
// Display: 5" IPS 800x480, RGB565 parallel
// ---------------------------------------------------------------------------
#define TFT_WIDTH         800
#define TFT_HEIGHT        480

#define TFT_PCLK_PIN      42
#define TFT_VSYNC_PIN     41
#define TFT_HSYNC_PIN     39
#define TFT_DE_PIN        40

// Backlight is active-low: duty 0 = full brightness
#define TFT_BACKLIGHT_PIN 10
// Lowest brightness (0..255) that still lights the panel; below it the screen
// goes black. Equals ~40 of 1023 on the 10-bit scale used earlier.
#define TFT_BRIGHTNESS_MIN 10

// Blue[0..4]
#define TFT_B0_PIN        8
#define TFT_B1_PIN        3
#define TFT_B2_PIN        46
#define TFT_B3_PIN        9
#define TFT_B4_PIN        1

// Green[0..5]
#define TFT_G0_PIN        5
#define TFT_G1_PIN        6
#define TFT_G2_PIN        7
#define TFT_G3_PIN        15
#define TFT_G4_PIN        16
#define TFT_G5_PIN        4

// Red[0..4]
#define TFT_R0_PIN        45
#define TFT_R1_PIN        48
#define TFT_R2_PIN        47
#define TFT_R3_PIN        21
#define TFT_R4_PIN        14

// ---------------------------------------------------------------------------
// Touch: GT911 over I2C (polled, INT not connected)
// ---------------------------------------------------------------------------
#define TOUCH_SDA_PIN     17
#define TOUCH_SCL_PIN     18
#define TOUCH_RST_PIN     38
#define TOUCH_INT_PIN     -1
#define TOUCH_I2C_ADDR    0x5D          // tried first; this board answers on 0x14 (probed at boot)
#define TOUCH_I2C_FREQ    400000

// ---------------------------------------------------------------------------
// microSD: SD_MMC 1-bit mode (not SPI)
// ---------------------------------------------------------------------------
#define SD_CMD_PIN        11
#define SD_CLK_PIN        12
#define SD_D0_PIN         13

// ---------------------------------------------------------------------------
// I2S audio (GPIO 19/20 are the native-USB pins: keep USB CDC off)
// ---------------------------------------------------------------------------
#define I2S_DOUT_PIN      19
#define I2S_BCLK_PIN      20
#define I2S_LRCLK_PIN     2
