#pragma once
// The microSD slot of this board is wired for the SD_MMC peripheral (1-bit),
// not SPI. The code migrated from the 4.3" project uses a global `SD`
// filesystem object; this header makes `SD` an alias of SD_MMC so that code
// compiles unchanged. Include this instead of <SD.h>.
// (A reference rather than a #define: the project has an enum value named SD.)
#include <SD_MMC.h>
static fs::SDMMCFS& SD = SD_MMC;
