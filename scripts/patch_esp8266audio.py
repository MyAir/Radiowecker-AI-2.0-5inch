"""
patch_esp8266audio.py -- PlatformIO extra_script (pre:)

ESP8266Audio 2.4.3 does not compile its PDM output (AudioOutputPDM.cpp) against
the ESP-IDF 5.4 I2S API shipped with arduino-esp32 3.2.1 (i2s_pdm_tx_slot_config_t
has no 'data_fmt'). The PDM output is not used in this project, so the source
file is stubbed out (same technique as patch_lvgl.py).

The patch is idempotent.
"""

import os
Import("env")  # noqa: F821  (SCons magic)

STUBS = {
    "AudioOutputPDM.cpp":
        "/* stubbed out: PDM output is unused and does not build with ESP-IDF 5.4 */\n",
}

libdeps_src = os.path.join(
    env.subst("$PROJECT_DIR"),
    ".pio", "libdeps",
    env.subst("$PIOENV"),
    "ESP8266Audio", "src",
)

for filename, stub in STUBS.items():
    path = os.path.join(libdeps_src, filename)
    if not os.path.isfile(path):
        continue  # library not downloaded yet — nothing to patch
    with open(path, "r") as fh:
        current = fh.read()
    if current.strip() == stub.strip():
        continue  # already patched
    print(f"patch_esp8266audio.py: stubbing {filename}")
    with open(path, "w") as fh:
        fh.write(stub)
