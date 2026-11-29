"""
patch_lovyangfx.py -- PlatformIO extra_script (pre:)

Instruments the VSYNC interrupt of LovyanGFX's ESP32-S3 RGB bus (Bus_RGB.cpp).
That interrupt restarts the display DMA at the end of every frame; if it runs
late the next frame starts misaligned (picture glitches).

It counts the VSYNC interrupts and records the jitter between them (exported as
plain C symbols rw_vs_*; read by the web UI at /api/display). The interrupt
itself is left untouched: giving it a higher priority is not possible on this
stack (esp_intr_alloc returns ESP_ERR_NOT_FOUND for every level 2/3, IRAM or
exclusive request).

The library must be installed before the script runs; it is idempotent
(marker RADIOWECKER_PATCH). To re-apply after changing it, delete
.pio/libdeps/<env>/LovyanGFX and run `pio pkg install -e <env>`.
"""

import os
Import("env")  # noqa: F821  (SCons magic)

MARK = "RADIOWECKER_PATCH"

path = os.path.join(
    env.subst("$PROJECT_DIR"), ".pio", "libdeps", env.subst("$PIOENV"),
    "LovyanGFX", "src", "lgfx", "v1", "platforms", "esp32s3", "Bus_RGB.cpp",
)

GLOBALS = """// RADIOWECKER_PATCH: VSYNC interrupt statistics
extern "C" {
  volatile uint32_t rw_vs_count   = 0;
  volatile uint32_t rw_vs_min_gap = 0xFFFFFFFFu;   // shortest time between two VSYNC_END interrupts [us]
  volatile uint32_t rw_vs_max_gap = 0;             // longest
  volatile uint32_t rw_vs_dev[4]  = {0, 0, 0, 0};  // gap - min_gap: <100us, <500us, <2ms, >=2ms
  volatile int64_t  rw_vs_last_us = 0;
}

"""

STATS = """if (intr_status & LCD_LL_EVENT_VSYNC_END) {
      { // RADIOWECKER_PATCH: jitter between consecutive VSYNC interrupts
        const int64_t t = esp_timer_get_time();
        if (rw_vs_last_us != 0) {
          const uint32_t gap = (uint32_t)(t - rw_vs_last_us);
          if (gap < rw_vs_min_gap) rw_vs_min_gap = gap;
          if (gap > rw_vs_max_gap) rw_vs_max_gap = gap;
          const uint32_t d = gap - rw_vs_min_gap;
          rw_vs_dev[d < 100 ? 0 : (d < 500 ? 1 : (d < 2000 ? 2 : 3))]++;
        }
        rw_vs_last_us = t;
        rw_vs_count = rw_vs_count + 1;
      }"""

if os.path.isfile(path):
    with open(path, "rb") as fh:
        text = fh.read().decode("latin-1")      # byte-exact round trip (file has UTF-8 comments)
    if MARK not in text:
        ok = True
        for old, new in [
            ("#include <hal/gdma_ll.h>", "#include <hal/gdma_ll.h>\n#include <esp_timer.h>"),
            ("IRAM_ATTR void Bus_RGB::lcd_default_isr_handler(void *args)",
             GLOBALS + "IRAM_ATTR void Bus_RGB::lcd_default_isr_handler(void *args)"),
            ("if (intr_status & LCD_LL_EVENT_VSYNC_END) {", STATS),
        ]:
            if text.count(old) != 1:
                print(f"patch_lovyangfx.py: needle not found exactly once: {old[:50]!r}")
                ok = False
                break
            text = text.replace(old, new)
        if ok:
            print("patch_lovyangfx.py: patching Bus_RGB.cpp")
            with open(path, "wb") as fh:
                fh.write(text.encode("latin-1"))
