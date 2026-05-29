/*
 * TapTrack - Firebase Module
 */

#include "Firebase.h"
#include <map>

// =============================================================================
// FIREBASE OBJECTS
// =============================================================================

UserAuth user_auth(FIREBASE_API_KEY, FIREBASE_USER_EMAIL, FIREBASE_USER_PASSWORD);
FirebaseApp app;
WiFiClientSecure ssl_client;
DefaultNetwork network;
AsyncClientClass aClient(ssl_client, getNetwork(network));
RealtimeDatabase Database;

// Module-level statics — must outlive async Firebase calls
static object_t jsonData, obj1, obj2, obj3, obj4, obj5;
static JsonWriter writer;

// =============================================================================
// USER MAP — hardcoded UID → name
// =============================================================================

static std::map<String, String> _users = {
    {"725E1A21", "Thaddeus Rosales"},
    {"D0E4E232", "Tristan Jadman"},
};

String getUserName(const String& uid) {
    String u = uid;
    u.toUpperCase();
    if (_users.count(u)) return _users[u];
    return "";
}

// =============================================================================
// INITIALIZATION
// =============================================================================

void initFirebase() {
    ssl_client.setInsecure();
    ssl_client.setTimeout(1000);
    ssl_client.setHandshakeTimeout(5);
    initializeApp(aClient, app, getAuth(user_auth), processData, "authTask");
    app.getApp<RealtimeDatabase>(Database);
    Database.url(FIREBASE_DATABASE_URL);
}

bool isFirebaseReady() { return app.ready(); }

// =============================================================================
// ASYNC RESULT HANDLER
// =============================================================================

void processData(AsyncResult &aResult) {
    String tag = String(aResult.uid().c_str());

    if (aResult.isError()) {
        Serial.printf("[FIREBASE] Error [%s]: %s\n",
                      tag.c_str(), aResult.error().message().c_str());
        if (tag.startsWith("Attendance_"))
            Serial.println(F("[FIREBASE] Attendance FAILED to send"));
        return;
    }

    if (aResult.available()) {
        const char* payload = aResult.c_str();

        // --- Attendance push confirmation ---
        if (tag.startsWith("Attendance_")) {
            Serial.println(F("[FIREBASE] Attendance sent OK"));
        }
    }
}

// =============================================================================
// ATTENDANCE UPLOAD
// =============================================================================

void sendAttendance(const String& uid, const String& name,
                    const String& timestamp, const String& attendanceStatus) {
    if (!app.ready()) {
        Serial.println(F("[FIREBASE] Not ready — attendance not sent"));
        return;
    }

    String regStatus = name.length() > 0 ? "registered" : "unregistered";

    writer.create(obj1, "uid",                uid);
    writer.create(obj2, "name",               name);
    writer.create(obj3, "timestamp",          timestamp);
    writer.create(obj4, "attendanceStatus",   attendanceStatus);
    writer.create(obj5, "registrationStatus", regStatus);
    writer.join(jsonData, 5, obj1, obj2, obj3, obj4, obj5);

    String tag = "Attendance_" + uid;
    Database.push<object_t>(aClient, "/attendance", jsonData, processData, tag.c_str());
    Serial.println(F("[FIREBASE] Sending attendance..."));
}
