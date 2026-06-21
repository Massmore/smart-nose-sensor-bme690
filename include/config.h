#pragma once
#include <stdint.h>

// ============================================================
// Smart Nose Sensor - Pin & Configuration
// ESP32-WROOM-32E + BME690 + TFT ST7789 + CST816D Touch
// ============================================================

// --- BME690 Gas Sensor (I2C - Wire) ---
#define BME690_SDA      21
#define BME690_SCL      22
#define BME690_ADDR     0x77

// --- Display TFT ST7789 240x240 (SPI) ---
// Configured via build_flags in platformio.ini:
// MOSI=23, SCLK=18, CS=2, DC=16, RST=4
#define SCREEN_W        240
#define SCREEN_H        240

// --- Heater Profile ---
#define HEATER_STEPS    10

// Heater temperatures in degrees Celsius (low → high)
const uint16_t HEATER_TEMPS[HEATER_STEPS] = {
    200, 225, 250, 275, 300, 325, 350, 375, 400, 450
};

// Duration per heater step in milliseconds
#define HEATER_DURATION_MS  150

// --- Sensor Reading Interval ---
#define SENSOR_READ_INTERVAL_MS  2000

// --- Scent Fingerprint Data ---
struct ScentFingerprint {
    float gasResistance[HEATER_STEPS];  // Ohms at each heater temp
    float temperature;                   // Ambient °C
    float humidity;                      // Ambient %RH
    float pressure;                      // hPa
    float iaq;                           // IAQ 0-500 (คำนวณจาก gas resistance)
    uint32_t timestamp;                  // millis()
    bool valid;
};

// --- Air Quality Thresholds (Gas Resistance in Ohms) ---
// Higher resistance = cleaner air
#define AQ_GOOD_THRESHOLD       50000
#define AQ_MODERATE_THRESHOLD   20000
// Below MODERATE = bad

enum AirQuality {
    AQ_GOOD,
    AQ_MODERATE,
    AQ_BAD
};
