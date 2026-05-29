/*
 * TapTrack - WiFi Manager Implementation
 * Simplified: no captive portal, connect directly to hardcoded/default WiFi.
 */

#include "WifiManager.h"
#include "indicator.h"

// =============================================================================
// GLOBAL OBJECTS
// =============================================================================

static Preferences preferences;

// =============================================================================
// WIFI MANAGER IMPLEMENTATION
// =============================================================================

bool initWiFiManager() {
    String ssid, password;

    if (loadWiFiCredentials(ssid, password)) {
        Serial.println(F("📶 Found saved WiFi credentials"));
        if (connectToWiFi(ssid, password, 20000)) {
            return true;
        }
        Serial.println(F("⚠️ Saved credentials failed"));
    }

    if (String(DEFAULT_WIFI_SSID).length() > 0) {
        Serial.println(F("📶 Trying default WiFi credentials"));
        if (connectToWiFi(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASSWORD, 20000)) {
            saveWiFiCredentials(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASSWORD);
            return true;
        }
        Serial.println(F("⚠️ Default credentials failed"));
    }

    SystemMode savedMode = loadSystemMode();
    if (savedMode == MODE_FORCE_OFFLINE) {
        Serial.println(F("📴 Starting in forced offline mode"));
        return false;
    }

    Serial.println(F("📴 Starting offline mode"));
    return false;
}

void startCaptivePortal() {
    // No captive portal in this simplified implementation.
}

void handlePortal() {
    // No captive portal processing required.
}

bool isPortalActive() {
    return false;
}

void stopCaptivePortal() {
    // No captive portal to stop.
}

bool connectToWiFi(String ssid, String password, uint32_t timeout) {
    Serial.print(F("📶 Connecting to: "));
    Serial.println(ssid);

    indicateConnecting(true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), password.c_str());

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeout) {
        delay(500);
        Serial.print('.');
    }
    Serial.println();

    indicateConnecting(false);
    if (WiFi.status() == WL_CONNECTED) {
        Serial.print(F("✅ Connected! IP: "));
        Serial.println(WiFi.localIP());
        return true;
    }

    Serial.println(F("❌ Connection failed"));
    return false;
}

void saveWiFiCredentials(String ssid, String password) {
    preferences.begin("wifi", false);
    preferences.putString("ssid", ssid);
    preferences.putString("password", password);
    preferences.end();
    Serial.println(F("💾 WiFi credentials saved"));
}

bool loadWiFiCredentials(String &ssid, String &password) {
    preferences.begin("wifi", true);
    ssid = preferences.getString("ssid", "");
    password = preferences.getString("password", "");
    preferences.end();
    return ssid.length() > 0;
}

void clearWiFiCredentials() {
    preferences.begin("wifi", false);
    preferences.remove("ssid");
    preferences.remove("password");
    preferences.end();
    Serial.println(F("🗑️ WiFi credentials cleared"));
}

void saveSystemMode(SystemMode mode) {
    preferences.begin("system", false);
    preferences.putInt("mode", (int)mode);
    preferences.end();
}

SystemMode loadSystemMode() {
    preferences.begin("system", true);
    int mode = preferences.getInt("mode", DEFAULT_SYSTEM_MODE);
    preferences.end();
    return (SystemMode)mode;
}

int getWiFiSignalPercent() {
    if (WiFi.status() != WL_CONNECTED) return 0;
    int rssi = WiFi.RSSI();
    if (rssi >= -50) return 100;
    if (rssi <= -100) return 0;
    return 2 * (rssi + 100);
}

int getWiFiSignalBars() {
    int percent = getWiFiSignalPercent();
    if (percent >= 75) return 4;
    if (percent >= 50) return 3;
    if (percent >= 25) return 2;
    return 1;
}

bool isWiFiConnected() {
    return WiFi.status() == WL_CONNECTED;
}

void disconnectWiFi() {
    WiFi.disconnect(true);
    Serial.println(F("📴 WiFi disconnected"));
}

bool reconnectWiFi() {
    String ssid, password;
    if (loadWiFiCredentials(ssid, password)) {
        return connectToWiFi(ssid, password, 10000);
    }
    return false;
}
