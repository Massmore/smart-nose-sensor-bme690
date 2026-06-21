#pragma once
#include <Arduino.h>
#include "config.h"

bool bme690_init();
bool bme690_scanFingerprint(ScentFingerprint &fp);
