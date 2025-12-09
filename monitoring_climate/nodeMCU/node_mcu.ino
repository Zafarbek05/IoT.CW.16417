#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <time.h>

// constants
const char * WIFI_SSID = "160-kv";
const char * WIFI_PASSWORD = "istiqbol12";
const char * FIREBASE_HOST = "smart-climate-monitoring-db-default-rtdb.firebaseio.com";
const char * FIREBASE_AUTH = "rb1AH6P7OMHIe8eFkVym4cYSCE3StRSXs9tORVL4";
const long gmtOffset_sec = 18000;
const int daylightOffset_sec = 0;
const char * ntpServer = "ntp.uz";

// firebase paths
const String commandPath = "/controls";
const String statusPath = "/current_status";
const String logPath = "/data_logs";

// firebase object
FirebaseData fbdo;
FirebaseConfig firebaseConfig;
FirebaseAuth firebaseAuth;
FirebaseJson jsonStatus;
FirebaseJson jsonLog;
FirebaseJson jsonControls;
FirebaseJsonData resultData;
FirebaseData fbdo_get;

bool streamRunning = false;
bool wifiConnected = false;
bool firebaseConnected = false;

String getValue(String data, char separator, int index) {
  int found = 0;
  int strIndex[] = {
    0,
    -1
  };
  int maxIndex = data.length() - 1;
  for (int i = 0; i <= maxIndex && found <= index; i++) {
    if (data.charAt(i) == separator || i == maxIndex) {
      found++;
      strIndex[0] = strIndex[1] + 1;
      strIndex[1] = (i == maxIndex) ? i + 1 : i;
    }
  }
  return found > index ? data.substring(strIndex[0], strIndex[1]) : "";
}

// Firebase & Arduino communication function
void streamCallback(StreamData data) {
  if (data.dataType() == "json") {
    jsonControls.setJsonData(data.jsonString());
    if (jsonControls.get(resultData, "light_override")) {
      bool lightCommandValue = resultData.to < bool > ();
      String lightCmd = lightCommandValue ? "LED:255" : "LED:0";
      Serial.println(String("COMMAND RECEIVED: Light = ") + (lightCommandValue ? "ON" : "OFF"));
      Serial.println(lightCmd);
    }
    if (jsonControls.get(resultData, "relay_override")) {
      bool relayCommandValue = resultData.to < bool > ();
      String relayCmd = relayCommandValue ? "RELAY:ON" : "RELAY:OFF";
      Serial.println(String("COMMAND RECEIVED: Relay = ") + (relayCommandValue ? "ON" : "OFF"));
      Serial.println(relayCmd);
    }
  }
  streamRunning = true;
}

// firebase timeout handling
void streamTimeoutCallback(bool timeout) {
  if (timeout) {
    Serial.println("Firebase stream timed out. Reconnecting...");
    streamRunning = false;
  }
}

void setup() {
  Serial.begin(115200);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  wifiConnected = true;
  Serial.println("\nWi-Fi connected");

  firebaseConfig.host = FIREBASE_HOST;
  firebaseConfig.signer.tokens.legacy_token = FIREBASE_AUTH;

  Firebase.begin( & firebaseConfig, & firebaseAuth);
  Firebase.reconnectWiFi(true);

  if (Firebase.setSystemTime(gmtOffset_sec)) {
    Serial.println("Firebase connected");
    firebaseConnected = true;
  } else {
    Serial.println("Firebase connection failed or time sync failed.");
  }

  if (Firebase.beginStream(fbdo, commandPath)) {
    Firebase.setStreamCallback(fbdo, streamCallback, streamTimeoutCallback);
    streamRunning = true;
  }
}

void loop() {

  // WiFi Reconnect Check
  if (WiFi.status() != WL_CONNECTED) {
    if (wifiConnected) {
      Serial.println("WiFi lost. Reconnecting...");
      wifiConnected = false;
    }
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    delay(100);
    if (WiFi.status() == WL_CONNECTED && !wifiConnected) {
      Serial.println("Wi-Fi connected");
      wifiConnected = true;
    }
    return;
  }

  // Firebase Reconnect Check
  if (WiFi.isConnected() && !Firebase.ready()) {
    if (firebaseConnected) {
      Serial.println("Firebase lost. Reconnecting...");
      firebaseConnected = false;
    }
    Firebase.reconnectWiFi(true);
    delay(100);
    if (Firebase.ready() && !firebaseConnected) {
      Serial.println("Firebase connected");
      firebaseConnected = true;
    }
    return;
  }

  // Stream Restart Check
  if (Firebase.ready() && WiFi.isConnected() && !streamRunning) {
    if (Firebase.beginStream(fbdo, commandPath)) {
      Firebase.setStreamCallback(fbdo, streamCallback, streamTimeoutCallback);
      streamRunning = true;
      Serial.println("Firebase stream resumed.");
    }
  }

  // Arduino handling and Firebase push
  if (Serial.available()) {
    String sensorString = Serial.readStringUntil('\n');
    float temp = getValue(sensorString, ',', 0).substring(2).toFloat();
    float hum = getValue(sensorString, ',', 1).substring(2).toFloat();
    int lightLvl = getValue(sensorString, ',', 2).substring(2).toInt();
    bool isOccupied = getValue(sensorString, ',', 3).substring(4).toInt();
    String relayState = getValue(sensorString, ',', 4).substring(7);
    int ledLvl = getValue(sensorString, ',', 5).substring(8).toInt();

    jsonStatus.clear();
    jsonStatus.set("temp", temp);
    jsonStatus.set("humidity", hum);
    jsonStatus.set("light_lvl", lightLvl);
    jsonStatus.set("is_occupied", isOccupied);
    jsonStatus.set("relay_state", relayState.equals("ON"));
    jsonStatus.set("light_state", ledLvl > 0);
    Firebase.setJSON(fbdo, statusPath, jsonStatus);

    jsonLog.clear();
    jsonLog.set("timestamp", Firebase.getCurrentTime());
    jsonLog.set("actuator_logs/light_state", ledLvl > 0);
    jsonLog.set("actuator_logs/relay_state", relayState.equals("ON"));
    jsonLog.set("sensor_logs/humidity", hum);
    jsonLog.set("sensor_logs/light_lvl", lightLvl);
    jsonLog.set("sensor_logs/motion_state", isOccupied);
    jsonLog.set("sensor_logs/temp", temp);

    Firebase.pushJSON(fbdo, logPath, jsonLog);
  }
}