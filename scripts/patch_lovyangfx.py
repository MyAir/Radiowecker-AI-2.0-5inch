"""
patch_lovyangfx.py -- PlatformIO extra_script (pre:)

Instruments / tunes the VSYNC interrupt of LovyanGFX's ESP32-S3 RGB bus
(Bus_RGB.cpp). That interrupt restarts the display DMA at the end of every
frame; if it runs late the next frame starts misaligned (horizontal / vertical
picture glitches), e.g. while the MP3 decoder, SD card and WiFi are busy.

1. Always: counts the VSYNC interrupts and records the jitter between them
   (exported as plain C symbols rw_vs_*; read by the web UI at /api/display).
2. Only with -D LCD_ISR_HIGH_PRIORITY: tries to allocate the interrupt as an
   IRAM-safe level-3, then level-2, then level-1 interrupt and falls back to
   the stock settings (level 1, shared, NOT IRAM-safe) if none can be allocated.
   Stock LovyanGFX ignores the return value of the allocation. rw_vs_flagset
   tells which attempt succeeded.

The library must be installed before the script runs; it is idempotent
(marker RADIOWECKER_PATCH). To re-apply after changing it, delete
.pio/libdeps/<env>/LovyanGFX and run `pio pkg install -e <env>`.
"""

import os
import re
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
  volatile int32_t  rw_vs_flagset = -1;            // which interrupt flag set was allocated
  volatile int32_t  rw_vs_err[4]  = {0, 0, 0, 0};  // esp_err_t of each failed attempt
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

ALLOC_RE = re.compile(
    r"esp_intr_alloc_intrstatus\(\s*sigs->irq_id,\s*isr_flags,\s*"
    r"\(uint32_t\)&dev->lc_dma_int_st,\s*LCD_LL_EVENT_VSYNC_END,\s*"
    r"lcd_default_isr_handler,\s*this,\s*&_intr_handle\s*\);"
)

ALLOC_NEW = """// RADIOWECKER_PATCH: try progressively less aggressive interrupt flags
    {
      static const int rw_flag_sets[] = {
#ifdef LCD_ISR_HIGH_PRIORITY
#ifndef LCD_ISR_NO_LEVEL3
        ESP_INTR_FLAG_INTRDISABLED | ESP_INTR_FLAG_LEVEL3,
#endif
        ESP_INTR_FLAG_INTRDISABLED | ESP_INTR_FLAG_LEVEL2,
        ESP_INTR_FLAG_INTRDISABLED,
#endif
        ESP_INTR_FLAG_INTRDISABLED | ESP_INTR_FLAG_SHARED };
      for (size_t i = 0; i < sizeof(rw_flag_sets) / sizeof(rw_flag_sets[0]); ++i) {
        const bool rw_shared = (rw_flag_sets[i] & ESP_INTR_FLAG_SHARED) != 0;
        const esp_err_t rw_err = rw_shared
          ? esp_intr_alloc_intrstatus(sigs->irq_id, rw_flag_sets[i],
                                      (uint32_t)&dev->lc_dma_int_st, LCD_LL_EVENT_VSYNC_END,
                                      lcd_default_isr_handler, this, &_intr_handle)
          : esp_intr_alloc(sigs->irq_id, rw_flag_sets[i], lcd_default_isr_handler, this, &_intr_handle);
        if (ESP_OK == rw_err) {
          rw_vs_flagset = (int32_t)i;
          break;
        }
        if (i < 4) rw_vs_err[i] = (int32_t)rw_err;
      }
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
            text, n = ALLOC_RE.subn(lambda m: ALLOC_NEW, text)
            if n != 1:
                print("patch_lovyangfx.py: interrupt allocation call not found")
                ok = False
        if ok:
            print("patch_lovyangfx.py: patching Bus_RGB.cpp")
            with open(path, "wb") as fh:
                fh.write(text.encode("latin-1"))
