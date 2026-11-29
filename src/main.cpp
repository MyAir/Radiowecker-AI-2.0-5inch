#include <Arduino.h>
#include "display/DisplayManager.h"
#include "display/BrightnessScreen.h"

DisplayManager   display;
BrightnessScreen brightnessScreen;

void setup() {
    Serial.begin(115200);
    Serial.println("\n=== Radiowecker AI 2.0 (5 inch) ===");

    display.begin();

    brightnessScreen.setOnBrightnessChange([](uint8_t brightness) {
        display.setBrightness(brightness);
    });
    brightnessScreen.create(255);
    display.setBrightness(255);

    Serial.println("Setup done");
}

void loop() {
    display.pollTouch();
    display.loop();
    delay(5);
}
