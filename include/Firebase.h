/*
 * TapTrack - Firebase Module
 */

#ifndef FIREBASE_H
#define FIREBASE_H

#include <Arduino.h>
#include <WiFi.h>

#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include "config.h"
#include "secrets.h"

extern UserAuth user_auth;
extern FirebaseApp app;
extern WiFiClientSecure ssl_client;
extern DefaultNetwork network;
extern AsyncClientClass aClient;
extern RealtimeDatabase Database;

void   initFirebase();
bool   isFirebaseReady();
void   processData(AsyncResult &aResult);

// Name lookup from hardcoded UID map
String getUserName(const String& uid);

// Push attendance record to /attendance
void   sendAttendance(const String& uid, const String& name,
                      const String& timestamp, const String& attendanceStatus);

#endif // FIREBASE_H
