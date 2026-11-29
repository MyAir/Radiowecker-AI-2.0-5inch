#include "SensorManager.h"
#include "../config.h"
#include "../AppConfig.h"
#include "../serial_safe.h"
#include <math.h>
#include <time.h>
#include "sd_compat.h"
#include <ArduinoJson.h>

static constexpr const char* IAQ_BASELINE_FILE   = "/iaq_baseline.json";
static constexpr uint32_t    IAQ_SAVE_INTERVAL_MS = 60UL * 60UL * 1000UL;        // 1 h
static constexpr uint32_t    IAQ_LEARN_MS         = 12UL * 60UL * 60UL * 1000UL; // 12 h first-run learning
static constexpr time_t      IAQ_MAX_AGE_S        = 7L * 24L * 60L * 60L;        // 7 days
static constexpr time_t      MIN_VALID_EPOCH      = 1600000000;                  // NTP not yet synced below this

// SGP30 requires absolute humidity in g/m³ encoded as 8.8 fixed-point (mg/m³ * 1000).
// The Adafruit_SGP30 library 2.0+ removed the utility static method, so we define it here.
static uint32_t sgp30AbsHumidity(float tempC, float relHumPct) {
    const float ah = 216.7f * ((relHumPct / 100.0f) * 6.112f *
                     expf((17.62f * tempC) / (243.12f + tempC))) /
                     (273.15f + tempC);
    return static_cast<uint32_t>(1000.0f * ah);
}

bool SensorManager::begin() {
    // The shared I2C bus (Wire1) was already started by DisplayManager for the
    // touch controller; only make sure the clock suits the sensors.
    Wire1.setClock(I2C_FREQUENCY);

    // SGP30
    _sgp30Ok = _sgp30.begin(&Wire1);
    if (_sgp30Ok) {
#if LOG_SENSORS
        serial_safe_println("[Sensors] SGP30 found");
#endif
        // The SGP30 requires 15 s warm-up before baseline readings are stable.
        // initAirQuality must be called once to start the measurement cycle.
        _sgp30.IAQinit();
        _beginMs = millis();
        restoreBaseline();
    } else {
#if LOG_SENSORS
        serial_safe_println("[Sensors] SGP30 NOT found");
#endif
    }

    // SHT31
    _sht31Ok = _sht31.begin(SHT31_I2C_ADDR);
    if (_sht31Ok) {
#if LOG_SENSORS
        serial_safe_println("[Sensors] SHT31 found");
#endif
        _sht31.heater(false);   // heater off by default
    } else {
#if LOG_SENSORS
        serial_safe_println("[Sensors] SHT31 NOT found");
#endif
    }

    // Configure ADC for light sensor (only when a valid pin is assigned)
    if (LIGHT_SENSOR_PIN >= 0) analogReadResolution(12);   // 0–4095

    return _sgp30Ok || _sht31Ok;
}

static String hexByte(uint8_t b) {
    char s[4];
    snprintf(s, sizeof(s), "%02X", b);
    return String(s);
}

// Sensirion CRC-8 (poly 0x31, init 0xFF) over two data bytes
static uint8_t sensirionCrc(uint8_t a, uint8_t b) {
    uint8_t crc = 0xFF;
    for (uint8_t byte : {a, b}) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

// One raw SHT31 transaction: command, wait, read 6 bytes. Result is a short
// description with the bytes and whether both CRCs match.
static String sht31Raw(uint16_t cmd, uint16_t waitMs) {
    Wire1.beginTransmission(0x44);
    Wire1.write((uint8_t)(cmd >> 8));
    Wire1.write((uint8_t)(cmd & 0xFF));
    const uint8_t err = Wire1.endTransmission();
    if (err != 0) return String("write error ") + err;
    delay(waitMs);
    const uint8_t got = Wire1.requestFrom((int)0x44, 6);
    uint8_t d[6] = {0};
    String s;
    for (uint8_t i = 0; i < got && i < 6; ++i) { d[i] = Wire1.read(); s += hexByte(d[i]) + " "; }
    if (got != 6) return s + "(only " + got + " bytes)";
    const bool tOk = sensirionCrc(d[0], d[1]) == d[2];
    const bool hOk = sensirionCrc(d[3], d[4]) == d[5];
    const float t = -45.0f + 175.0f * ((d[0] << 8) | d[1]) / 65535.0f;
    const float h = 100.0f * ((d[3] << 8) | d[4]) / 65535.0f;
    return s + (tOk && hOk ? "CRC ok " : "CRC BAD ") + String(t, 2) + "C " + String(h, 1) + "%";
}

static void sht31Command(uint16_t cmd) {
    Wire1.beginTransmission(0x44);
    Wire1.write((uint8_t)(cmd >> 8));
    Wire1.write((uint8_t)(cmd & 0xFF));
    Wire1.endTransmission();
}

void SensorManager::diagnose(JsonObject out, bool deep, bool reinit) {
    if (reinit && _sgp30Ok) {
        if (SD.exists(IAQ_BASELINE_FILE)) SD.rename(IAQ_BASELINE_FILE, "/iaq_baseline.json.bak");
        _sgp30.IAQinit();               // algorithm restarts from its defaults
        _baselineValid = false;
        _beginMs = millis();
        out["reinit"] = "SGP30 restarted, baseline file moved to /iaq_baseline.json.bak";
    }

    if (deep) {
        JsonObject exp = out["sht31Experiments"].to<JsonObject>();
        exp["serialNumber_first"] = sht31Raw(0x3780, 2);   // valid ID + CRC = a real, responsive SHT3x
        sht31Command(0x30A2);                       // soft reset
        delay(20);
        exp["afterSoftReset_highRep_30ms"] = sht31Raw(0x2400, 30);
        sht31Command(0x3041);                       // clear status register
        delay(5);
        exp["afterClearStatus_highRep_30ms"] = sht31Raw(0x2400, 30);
        exp["lowRep_30ms"]        = sht31Raw(0x2416, 30);
        exp["mediumRep_30ms"]     = sht31Raw(0x240B, 30);
        exp["highRep_100ms"]      = sht31Raw(0x2400, 100);
        exp["highRep_stretch"]    = sht31Raw(0x2C06, 0);
        Wire1.setClock(50000);
        exp["highRep_30ms_50kHz"] = sht31Raw(0x2400, 30);
        Wire1.setClock(I2C_FREQUENCY);
        // periodic mode 1 mps: start, wait for the first sample, fetch (0xE000)
        sht31Command(0x2130);
        delay(1100);
        exp["periodic_fetch"]     = sht31Raw(0xE000, 0);
        sht31Command(0x3093);                       // break periodic mode
        delay(20);
    }

    // 1. Every address that acknowledges on the shared bus
    JsonArray found = out["i2cDevices"].to<JsonArray>();
    for (uint8_t a = 1; a < 127; ++a) {
        Wire1.beginTransmission(a);
        if (Wire1.endTransmission() == 0) found.add(String("0x") + hexByte(a));
    }

    // 2. SHT31: library state and a raw single-shot transfer (high repeatability)
    JsonObject sht = out["sht31"].to<JsonObject>();
    sht["libraryOk"] = _sht31Ok;
    sht["statusReg"] = _sht31Ok ? String("0x") + String(_sht31.readStatus(), HEX) : String("-");
    JsonArray tries = sht["libraryReads"].to<JsonArray>();
    for (int i = 0; i < 3; ++i) {
        JsonObject t = tries.add<JsonObject>();
        const float tc = _sht31.readTemperature();
        const float rh = _sht31.readHumidity();
        t["nan"]   = isnan(tc) || isnan(rh);
        if (!isnan(tc)) t["tempC"] = tc;
        if (!isnan(rh)) t["rh"]    = rh;
        delay(30);
    }
    for (uint8_t addr : {(uint8_t)0x44, (uint8_t)0x45}) {
        Wire1.beginTransmission(addr);
        Wire1.write((uint8_t)0x24);
        Wire1.write((uint8_t)0x00);
        const uint8_t err = Wire1.endTransmission();
        delay(20);
        const uint8_t got = err == 0 ? Wire1.requestFrom((int)addr, 6) : 0;
        String bytes;
        for (uint8_t i = 0; i < got; ++i) bytes += hexByte(Wire1.read()) + " ";
        JsonObject raw = sht[addr == 0x44 ? "raw0x44" : "raw0x45"].to<JsonObject>();
        raw["writeErr"] = err;
        raw["bytes"]    = got;
        raw["data"]     = bytes;
    }

    // 3. SGP30: state, serial number, one measurement, current baseline
    JsonObject sgp = out["sgp30"].to<JsonObject>();
    sgp["libraryOk"] = _sgp30Ok;
    if (_sgp30Ok) {
        char sn[20];
        snprintf(sn, sizeof(sn), "%04X%04X%04X", _sgp30.serialnumber[0],
                 _sgp30.serialnumber[1], _sgp30.serialnumber[2]);
        sgp["serial"] = sn;
        sgp["measureOk"] = _sgp30.IAQmeasure();
        sgp["tvocPpb"] = _sgp30.TVOC;
        sgp["eco2Ppm"] = _sgp30.eCO2;
        uint16_t be, bt;
        if (_sgp30.getIAQBaseline(&be, &bt)) {
            char b[24];
            snprintf(b, sizeof(b), "eco2=0x%04X tvoc=0x%04X", be, bt);
            sgp["baselineNow"] = b;
        }
    }
    sgp["baselineRestoredFromSd"] = _baselineValid;
    sgp["secondsSinceBegin"] = (millis() - _beginMs) / 1000;
    if (SD.exists(IAQ_BASELINE_FILE)) {
        File f = SD.open(IAQ_BASELINE_FILE, FILE_READ);
        if (f) { sgp["baselineFile"] = f.readString(); f.close(); }
    }
}

void SensorManager::restoreBaseline() {
    if (!SD.exists(IAQ_BASELINE_FILE)) return;
    File f = SD.open(IAQ_BASELINE_FILE, FILE_READ);
    if (!f) return;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err || doc["eco2"].isNull() || doc["tvoc"].isNull()) return;

    // Age can only be checked once the clock is set; otherwise trust the file.
    const time_t now = time(nullptr);
    const int64_t ts = doc["ts"] | 0;
    if (now >= MIN_VALID_EPOCH && ts > 0 && (now - ts) > IAQ_MAX_AGE_S) {
        serial_safe_println("[Sensors] IAQ baseline too old, ignored");
        return;
    }

    const uint16_t eco2 = doc["eco2"];
    const uint16_t tvoc = doc["tvoc"];
    if (_sgp30.setIAQBaseline(eco2, tvoc)) {
        _baselineValid = true;
        _lastSaveMs    = millis();
#if LOG_SENSORS
        serial_safe_printf("[Sensors] IAQ baseline restored: eCO2=0x%04X TVOC=0x%04X\n", eco2, tvoc);
#endif
    }
}

void SensorManager::saveBaseline() {
    const time_t now = time(nullptr);
    if (now < MIN_VALID_EPOCH) return;   // retry next cycle once NTP is synced

    uint16_t eco2, tvoc;
    if (!_sgp30.getIAQBaseline(&eco2, &tvoc)) return;

    JsonDocument doc;
    doc["eco2"] = eco2;
    doc["tvoc"] = tvoc;
    doc["ts"]   = (int64_t)now;

    File f = SD.open(IAQ_BASELINE_FILE, FILE_WRITE);
    if (!f) return;
    serializeJson(doc, f);
    f.close();
    _lastSaveMs = millis();
#if LOG_SENSORS
    serial_safe_printf("[Sensors] IAQ baseline saved: eCO2=0x%04X TVOC=0x%04X\n", eco2, tvoc);
#endif
}

SensorManager::Reading SensorManager::read() {
    Reading r;

    if (_sht31Ok) {
        r.temperature = _sht31.readTemperature();
        r.humidity    = _sht31.readHumidity();
        if (!isnan(r.temperature) && !isnan(r.humidity)) {
            // Offsets only; humidity is not rescaled for the temperature shift.
            r.temperature += g_appConfig.temperatureOffset();
            r.humidity = constrain(r.humidity + g_appConfig.humidityOffset(), 0.0f, 100.0f);
            // Provide abs. humidity to SGP30 for better accuracy
            if (_sgp30Ok) {
                _sgp30.setHumidity(
                    sgp30AbsHumidity(r.temperature, r.humidity));
            }
            r.valid = true;
        }
    }

    if (_sgp30Ok) {
        if (_sgp30.IAQmeasure()) {
            r.tvoc  = _sgp30.TVOC;
            r.eco2  = _sgp30.eCO2;
            r.valid = true;
        }

        const uint32_t now = millis();
        if (!_baselineValid && now - _beginMs >= IAQ_LEARN_MS) {
            _baselineValid = true;
            _lastSaveMs    = now - IAQ_SAVE_INTERVAL_MS;   // save right away
        }
        if (_baselineValid && now - _lastSaveMs >= IAQ_SAVE_INTERVAL_MS) {
            saveBaseline();
        }
    }

    r.light = (LIGHT_SENSOR_PIN >= 0) ? static_cast<uint16_t>(analogRead(LIGHT_SENSOR_PIN)) : 0;

    return r;
}
