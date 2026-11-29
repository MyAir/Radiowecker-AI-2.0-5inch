#include "SdCard.h"
#include <SD_MMC.h>
#include "HardwareConfig.h"

bool SdCard::begin() {
    SD_MMC.setPins(SD_CLK_PIN, SD_CMD_PIN, SD_D0_PIN);
    _mounted = SD_MMC.begin("/sdcard", true /* 1-bit mode */, false /* don't format */);
    if (!_mounted) {
        Serial.println("[SD] mount failed");
        return false;
    }

    const uint8_t type = SD_MMC.cardType();
    Serial.printf("[SD] mounted, type=%s, size=%llu MB\n",
                  type == CARD_MMC ? "MMC" : type == CARD_SD ? "SDSC" : type == CARD_SDHC ? "SDHC" : "unknown",
                  SD_MMC.cardSize() / (1024ULL * 1024ULL));
    return true;
}
