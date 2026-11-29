#pragma once
#include <Arduino.h>

/**
 * SdCard
 *
 * Mounts the microSD slot through the SD_MMC peripheral in 1-bit mode
 * (CMD/CLK/D0 pins from HardwareConfig.h). After a successful begin() the
 * card is available as the global `SD_MMC` filesystem object.
 */
class SdCard {
public:
    /** Mount the card. Returns true on success. */
    bool begin();

    bool mounted() const { return _mounted; }

private:
    bool _mounted = false;
};
