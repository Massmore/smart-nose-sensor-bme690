#pragma once
#include <Arduino.h>
#include "config.h"

// Log a fingerprint as CSV line via Serial
// Format: DATA,timestamp,label,temp,humidity,pressure,gas_r_200,...,gas_r_450
void serial_logFingerprint(const ScentFingerprint &fp, const char *label);

// Print CSV header line
void serial_printHeader();
