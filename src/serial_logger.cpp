#include "serial_logger.h"

void serial_printHeader() {
    Serial.print("DATA,timestamp,label,temp,humidity,pressure,iaq");
    for (int i = 0; i < HEATER_STEPS; i++) {
        Serial.printf(",gas_%d", HEATER_TEMPS[i]);
    }
    Serial.println();
}

void serial_logFingerprint(const ScentFingerprint &fp, const char *label) {
    Serial.printf("DATA,%lu,%s,%.2f,%.2f,%.2f,%.0f",
        fp.timestamp, label,
        fp.temperature, fp.humidity, fp.pressure, fp.iaq
    );
    for (int i = 0; i < HEATER_STEPS; i++) {
        Serial.printf(",%.0f", fp.gasResistance[i]);
    }
    Serial.println();
}
