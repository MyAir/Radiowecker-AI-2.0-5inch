#pragma once

#include <Wire.h>
#include <TAMC_GT911.h>

#define TOUCH_SDA 17
#define TOUCH_SCL 18
#define TOUCH_INT -1
#define TOUCH_RST 38
#define TOUCH_WIDTH 800
#define TOUCH_HEIGHT 480

static TAMC_GT911 ts(TOUCH_SDA, TOUCH_SCL, TOUCH_INT, TOUCH_RST, TOUCH_WIDTH, TOUCH_HEIGHT);

inline void touch_init()
{
    pinMode(TOUCH_RST, OUTPUT);
    digitalWrite(TOUCH_RST, LOW);
    delay(500);
    digitalWrite(TOUCH_RST, HIGH);
    delay(500);

    ts.begin();
    ts.setRotation(ROTATION_NORMAL);
}
