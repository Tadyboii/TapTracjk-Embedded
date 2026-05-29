/*
 * TapTrack - ESP32 RFID Attendance System
 *
 * Flow: boot → WiFi → Firebase → wait for card tap →
 *       query Firebase for UID → signal Arduino → repeat
 */

#include <Arduino.h>
#include <SPI.h>
#include <time.h>
#include "DS1302_RTC.h"

#include "config.h"
#include "secrets.h"
#include "RFID.h"
#include "Firebase.h"
#include "WifiManager.h"
#include "indicator.h"
#include "gpio.h"

// =============================================================================
// SETUP
// =============================================================================

void setup() {
    Serial.begin(921600);
    while (!Serial) delay(10);

    Serial.println(F("\n=== TapTrack ==="));

    // Interrupt signal pins — both idle LOW
    pinMode(INTERRUPT_CARD_DETECTED_PIN, OUTPUT);
    pinMode(INTERRUPT_USER_REGISTERED_PIN, OUTPUT);
    digitalWrite(INTERRUPT_CARD_DETECTED_PIN, LOW);
    digitalWrite(INTERRUPT_USER_REGISTERED_PIN, LOW);

    SPI.begin();
    initIndicator();

    // RFID
    Serial.println(F("[RFID] Initializing..."));
    initRFID();
    if (!isRFIDHealthy()) {
        Serial.println(F("[RFID] Warning: module not detected"));
    }

    // WiFi
    Serial.println(F("[WIFI] Connecting..."));
    if (!initWiFiManager()) {
        Serial.println(F("[WIFI] Failed"));
        indicateError();
        while (true) delay(1000);
    }
    Serial.println(F("[WIFI] Connected"));
    setupAndSyncRTC(); // syncs ESP32 NTP clock + writes time to DS1302 chip

    // Firebase
    Serial.println(F("[FIREBASE] Connecting..."));
    initFirebase();

    unsigned long fbStart = millis();
    while (!app.ready() && millis() - fbStart < 10000) {
        app.loop();
        delay(50);
    }

    if (!app.ready()) {
        Serial.println(F("[FIREBASE] Timeout"));
        indicateError();
        while (true) delay(1000);
    }
    Serial.println(F("[FIREBASE] Ready"));

    Serial.println(F("[READY] Tap card"));

    // RFID interrupt
    gpio_pin_init_pullup(RFID_IRQ_PIN, GPIO_INPUT_MODE, GPIO_PULL_UP);
    enableInterrupt();
    cardDetected = false;
    attachInterrupt(digitalPinToInterrupt(RFID_IRQ_PIN), readCardISR, FALLING);
}

// =============================================================================
// MAIN LOOP
// =============================================================================

static unsigned long lastActivate = 0;
static unsigned long lastAppLoop  = 0;

void loop() {
    // Firebase keep-alive — only every 50ms so it doesn't slow RFID polling
    unsigned long now = millis();
    if (now - lastAppLoop >= 50) {
        lastAppLoop = now;
        app.loop();
        checkAndResetMFRC522();
    }

    if (!cardDetected) {
        // REQA round-trip is ~0.2ms; 5ms gives plenty of margin
        now = millis();
        if (now - lastActivate >= 5) {
            lastActivate = now;
            activateRec();
        }
        return;
    }

    Serial.printf("CARD DETECTED (INTERRUPT PIN %d)\n", INTERRUPT_CARD_DETECTED_PIN);

    delay(5);
    String uid = readCardUID();
    clearInt();
    cardDetected = false;

    if (uid.length() == 0) {
        // Silent fail — ISR will fire again on next activateRec cycle
        digitalWrite(INTERRUPT_USER_REGISTERED_PIN, LOW);
        digitalWrite(INTERRUPT_CARD_DETECTED_PIN, LOW);
        return;
    }

    // Name is instant — already in local cache from startup fetch
    String name = getUserName(uid);

    struct tm t;
    char timestamp[25] = "??:??:??";
    if (getLocalTime(&t)) strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &t);

    // Interrupt fires at the EXACT same moment as CARD READ print
    digitalWrite(INTERRUPT_USER_REGISTERED_PIN, HIGH);
    digitalWrite(INTERRUPT_CARD_DETECTED_PIN, LOW);
    Serial.printf("CARD READ (INTERRUPT PIN %d) %s @ %s\n", INTERRUPT_USER_REGISTERED_PIN, uid.c_str(), timestamp);

    beepSuccess();

    // Compute attendance status from current hour (matches original logic)
    String attendanceStatus = (t.tm_hour >= LATE_HOUR) ? "late" : "present";

    // Push to /attendance in background — does not block the interrupt
    sendAttendance(uid, name, String(timestamp), attendanceStatus);

    // Keep app.loop() running so Firebase processes the push before we reset signal
    unsigned long holdStart = millis();
    while (millis() - holdStart < 300) {
        app.loop();
        delay(10);
    }
    digitalWrite(INTERRUPT_USER_REGISTERED_PIN, LOW);
}
