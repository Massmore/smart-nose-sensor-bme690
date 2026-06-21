// Smart Nose Sensor - bme69x + IAQ + Scent Classification
#include <SPI.h>
#include <TFT_eSPI.h>
#include "config.h"
#include "bme690_sensor.h"
#include "serial_logger.h"
#include "scent_model.h"

TFT_eSPI tft = TFT_eSPI();

#define C_CYAN   0x07FF
#define C_GREEN  0x07E0
#define C_YELLOW 0xFFE0
#define C_RED    0xF800
#define C_BLUE   0x041F
#define C_ORANGE 0xFD20
#define C_MAGENTA 0xF81F
#define C_GREY   0x7BEF
#define C_DKCYAN 0x03EF
#define C_GRNYEL 0xAFE5
#define C_PURPLE 0x780F

uint16_t barColors[10] = {C_BLUE, C_CYAN, C_DKCYAN, C_GREEN, C_GRNYEL,
                          C_YELLOW, C_ORANGE, C_RED, C_MAGENTA, C_PURPLE};

// Scent class colors
uint16_t classColors[] = {C_GREY, C_ORANGE, C_MAGENTA, C_GREEN, C_CYAN, C_YELLOW, C_RED};

char collectLabel[32] = "";
bool collecting = false;
uint32_t sampleCount = 0;

uint16_t iaqColor(float iaq) {
    if (iaq <= 50) return C_GREEN;
    if (iaq <= 100) return C_YELLOW;
    if (iaq <= 200) return C_ORANGE;
    return C_RED;
}

void drawScreen(ScentFingerprint &fp, const char *scent, float confidence) {
    char buf[40];
    tft.fillScreen(TFT_BLACK);

    // Scent name (top)
    int ci = -1;
    for (int i = 0; i < MODEL_N_CLASSES; i++)
        if (strcmp(scent, MODEL_LABELS[i]) == 0) { ci = i; break; }
    uint16_t scentCol = (ci >= 0 && ci < 7) ? classColors[ci] : C_GREY;

    tft.setTextDatum(TC_DATUM);
    tft.setTextFont(4);
    tft.setTextSize(1);
    tft.setTextColor(scentCol, TFT_BLACK);
    tft.drawString(scent, 120, 2);

    // Confidence + IAQ
    tft.setTextFont(2);
    tft.setTextDatum(TL_DATUM);
    snprintf(buf, sizeof(buf), "%.0f%%", confidence * 100);
    tft.setTextColor(scentCol, TFT_BLACK);
    tft.drawString(buf, 10, 30);

    tft.setTextDatum(TR_DATUM);
    snprintf(buf, sizeof(buf), "IAQ:%.0f", fp.iaq);
    tft.setTextColor(iaqColor(fp.iaq), TFT_BLACK);
    tft.drawString(buf, 230, 30);

    // Sensor values
    tft.setTextDatum(TL_DATUM);
    tft.setTextFont(1);
    tft.setTextColor(C_GREY, TFT_BLACK);
    snprintf(buf, sizeof(buf), "T:%.1fC H:%.1f%% P:%.0fhPa", fp.temperature, fp.humidity, fp.pressure);
    tft.drawString(buf, 10, 50);

    // REC indicator
    if (collecting) {
        tft.setTextColor(C_RED, TFT_BLACK);
        snprintf(buf, sizeof(buf), "REC:%s #%lu", collectLabel, sampleCount);
        tft.drawString(buf, 10, 62);
    }

    // Fingerprint bars
    float maxG = 1;
    for (int i = 0; i < HEATER_STEPS; i++)
        if (fp.gasResistance[i] > maxG) maxG = fp.gasResistance[i];

    int by = 78, bh_max = 130;
    int bw = 220 / HEATER_STEPS - 2;
    for (int i = 0; i < HEATER_STEPS; i++) {
        int h = (int)((fp.gasResistance[i] / maxG) * bh_max);
        if (h < 2) h = 2;
        int x = 10 + i * (bw + 2);
        tft.fillRect(x, by + bh_max - h, bw, h, barColors[i]);
    }

    // Bottom
    tft.setTextDatum(BC_DATUM);
    tft.setTextColor(C_GREY, TFT_BLACK);
    tft.setTextFont(1);
    tft.drawString("Smart Nose Sensor", 120, 235);
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    tft.begin();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);

    tft.setTextColor(0xFFFF, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(4);
    tft.drawString("Smart Nose", 120, 80);
    tft.setTextColor(C_CYAN, TFT_BLACK);
    tft.setTextFont(2);
    tft.drawString("Warming up...", 120, 120);

    bme690_init();

    Serial.println("=== Smart Nose Ready ===");
    Serial.printf("Model: %d classes\n", MODEL_N_CLASSES);
    Serial.println("Commands: collect <label>, stop, header");
}

void loop() {
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        if (cmd.startsWith("collect ")) {
            strncpy(collectLabel, cmd.c_str() + 8, sizeof(collectLabel) - 1);
            collecting = true; sampleCount = 0;
            serial_printHeader();
            Serial.printf("[COLLECT] '%s'\n", collectLabel);
        } else if (cmd == "stop") {
            Serial.printf("[STOP] %lu samples\n", sampleCount);
            collecting = false;
        } else if (cmd == "header") {
            serial_printHeader();
        }
    }

    ScentFingerprint fp = {};
    if (bme690_scanFingerprint(fp)) {
        // Classify
        float confidence = 0;
        int classIdx = model_classify(fp.gasResistance, &confidence);
        const char *label = (confidence < 0.50f) ? "Detecting..." : MODEL_LABELS[classIdx];

        Serial.printf("[AI] %s (%.0f%%) IAQ:%.0f T:%.1fC H:%.1f%%\n",
            label, confidence * 100, fp.iaq, fp.temperature, fp.humidity);

        if (collecting) {
            serial_logFingerprint(fp, collectLabel);
            sampleCount++;
        }

        drawScreen(fp, label, confidence);
    }

    delay(500);
}
