#include "bme690_sensor.h"
#include <Wire.h>

extern "C" {
    #include "bme69x.h"
    #include "bme69x_defs.h"
}

static struct bme69x_dev bme;
static struct bme69x_conf bme_conf;
static struct bme69x_heatr_conf heatr_conf;
static uint8_t i2c_addr = BME690_ADDR;
static bool initialized = false;

// Baseline tracking for IAQ
static float gasBaseline = 0;
static int baselineSamples = 0;

static int8_t i2c_read(uint8_t reg_addr, uint8_t *reg_data, uint32_t len, void *intf_ptr) {
    uint8_t addr = *(uint8_t *)intf_ptr;
    Wire.beginTransmission(addr);
    Wire.write(reg_addr);
    Wire.endTransmission(false);
    Wire.requestFrom(addr, (uint8_t)len);
    for (uint32_t i = 0; i < len && Wire.available(); i++)
        reg_data[i] = Wire.read();
    return 0;
}

static int8_t i2c_write(uint8_t reg_addr, const uint8_t *reg_data, uint32_t len, void *intf_ptr) {
    uint8_t addr = *(uint8_t *)intf_ptr;
    Wire.beginTransmission(addr);
    Wire.write(reg_addr);
    for (uint32_t i = 0; i < len; i++)
        Wire.write(reg_data[i]);
    return Wire.endTransmission();
}

static void delay_us(uint32_t period, void *intf_ptr) {
    delayMicroseconds(period);
}

static bool forced_read(uint16_t heater_temp, uint16_t heater_dur, struct bme69x_data *data) {
    heatr_conf.enable = BME69X_ENABLE;
    heatr_conf.heatr_temp = heater_temp;
    heatr_conf.heatr_dur = heater_dur;

    if (bme69x_set_heatr_conf(BME69X_FORCED_MODE, &heatr_conf, &bme) != BME69X_OK)
        return false;
    if (bme69x_set_op_mode(BME69X_FORCED_MODE, &bme) != BME69X_OK)
        return false;

    uint32_t meas_dur = bme69x_get_meas_dur(BME69X_FORCED_MODE, &bme_conf, &bme);
    delayMicroseconds(meas_dur);
    delay(heater_dur + 50);

    uint8_t n_data = 0;
    if (bme69x_get_data(BME69X_FORCED_MODE, data, &n_data, &bme) != BME69X_OK)
        return false;
    return (n_data > 0);
}

// Calculate IAQ from gas resistance (0=good, 500=bad)
// Based on raspi-bme680-iaq open source algorithm
// Uses absolute humidity compensation + rolling baseline
static float calcIAQ(float gasR, float humidity, float temperature) {
    // Step 1: Convert relative humidity to absolute humidity (g/m³)
    // Magnus equation for saturation vapor density
    float rhoMax = (6.112f * 100.0f * expf((17.62f * temperature) / (243.12f + temperature)))
                   / (461.52f * (temperature + 273.15f));
    float humAbs = humidity * 10.0f * rhoMax;

    // Step 2: Compensate gas resistance for humidity
    // Gas resistance drops exponentially with humidity
    float compGas = gasR * expf(0.03f * humAbs);

    // Step 3: Update baseline (rolling max of clean air readings)
    if (baselineSamples < 50) {
        // Burn-in: build initial baseline
        if (compGas > gasBaseline) gasBaseline = compGas;
        gasBaseline = (gasBaseline * baselineSamples + compGas) / (baselineSamples + 1);
        baselineSamples++;
    } else {
        // After burn-in: slowly track upward (clean air = high resistance)
        if (compGas > gasBaseline) {
            gasBaseline = gasBaseline * 0.995f + compGas * 0.005f;
        }
    }

    if (gasBaseline < 1.0f) gasBaseline = 1.0f;

    // Step 4: IAQ = quadratic ratio, 0=good, 500=bad
    float ratio = compGas / gasBaseline;
    if (ratio > 1.0f) ratio = 1.0f;

    // ratio=1 means clean air (IAQ=0), ratio=0 means very polluted (IAQ=500)
    float aq = ratio * ratio;  // Quadratic for sensitivity
    float iaq = (1.0f - aq) * 500.0f;

    if (iaq < 0) iaq = 0;
    if (iaq > 500) iaq = 500;
    return iaq;
}

bool bme690_init() {
    Wire.begin(BME690_SDA, BME690_SCL);

    bme.intf = BME69X_I2C_INTF;
    bme.read = i2c_read;
    bme.write = i2c_write;
    bme.delay_us = delay_us;
    bme.intf_ptr = &i2c_addr;
    bme.amb_temp = 25;

    if (bme69x_init(&bme) != BME69X_OK) {
        Serial.println("[BME690] Init failed!");
        return false;
    }

    bme_conf.os_temp = BME69X_OS_8X;
    bme_conf.os_pres = BME69X_OS_4X;
    bme_conf.os_hum = BME69X_OS_8X;
    bme_conf.filter = BME69X_FILTER_OFF;
    bme_conf.odr = BME69X_ODR_NONE;

    if (bme69x_set_conf(&bme_conf, &bme) != BME69X_OK) {
        Serial.println("[BME690] Set conf failed!");
        return false;
    }

    Serial.printf("[BME690] OK (chip=0x%02X)\n", bme.chip_id);
    initialized = true;
    return true;
}

bool bme690_scanFingerprint(ScentFingerprint &fp) {
    if (!initialized) return false;

    struct bme69x_data data;
    fp.valid = false;

    for (int step = 0; step < HEATER_STEPS; step++) {
        if (!forced_read(HEATER_TEMPS[step], HEATER_DURATION_MS, &data)) {
            fp.gasResistance[step] = 0;
            continue;
        }

        fp.gasResistance[step] = data.gas_resistance;

        if (step == 0) {
            fp.temperature = data.temperature;
            fp.humidity = data.humidity;
            fp.pressure = data.pressure / 100.0f;
            bme.amb_temp = (int8_t)data.temperature;
        }
    }

    // Calculate IAQ from the 300°C reading (step 4, most stable for VOC)
    fp.iaq = calcIAQ(fp.gasResistance[4], fp.humidity, fp.temperature);

    fp.timestamp = millis();
    fp.valid = true;
    return true;
}
