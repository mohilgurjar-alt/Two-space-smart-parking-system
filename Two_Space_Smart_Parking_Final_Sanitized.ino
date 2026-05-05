#include <WiFiS3.h>
#include <WiFiSSLClient.h>
#include <ArduinoHttpClient.h>

/*
  Two-Space Smart Parking Occupancy and Guidance System
  Arduino UNO R4 WiFi

  FINAL WORKING VERSION FOR NOW
  - Sends all dashboard values to Blynk
  - Uses one batch request
  - Sends less often
  - Sends only if values changed meaningfully
*/

// ============================
// Wi-Fi Settings
// ============================

char ssid[] = "WhiteSky-Tivoli";
char pass[] = "YOUR_WIFI_PASSWORD";

// ============================
// Blynk Settings
// ============================

const char BLYNK_AUTH_TOKEN[] = "bCaGEAZ1E0WSBSKg4dURZBkppIIqU8UV";
const char serverAddress[] = "blynk.cloud";
const int serverPort = 443;

// ============================
// Pin Assignments
// ============================

// Sensor 1
const int trigPin1 = 9;
const int echoPin1 = 10;

// Sensor 2
const int trigPin2 = 11;
const int echoPin2 = 12;

// LEDs for Spot 1
const int greenLed1 = 5;
const int redLed1   = 6;

// LEDs for Spot 2
const int greenLed2 = 3;
const int redLed2   = 4;

// ============================
// Variables
// ============================

float distance1 = 0.0;
float distance2 = 0.0;

float threshold1 = 12.0;
float threshold2 = 12.0;

String status1 = "UNKNOWN";
String status2 = "UNKNOWN";

int statusValue1 = -1;   // 0 = vacant, 1 = occupied
int statusValue2 = -1;   // 0 = vacant, 1 = occupied

int availableSpaces = 0;

// ============================
// Blynk Timing / Change Logic
// ============================

// First send after 10 seconds, then every 30 seconds
unsigned long lastSendTime = 0;
const unsigned long firstSendDelay = 10000;
const unsigned long sendInterval = 30000;

// Wi-Fi retry timing
unsigned long lastWiFiAttempt = 0;
const unsigned long wifiRetryInterval = 10000;

// Track whether first send is done
bool firstSendDone = false;

// Last values successfully sent to Blynk
int lastSentStatusValue1 = -999;
int lastSentStatusValue2 = -999;
int lastSentAvailableSpaces = -999;
float lastSentDistance1 = -9999.0;
float lastSentDistance2 = -9999.0;

// Distance must change by at least this much to count as meaningful
const float distanceChangeThreshold = 2.0;

// ============================
// Function Prototypes
// ============================

void startWiFi();
void maintainWiFi();
float readDistance(int trigPin, int echoPin);
String getParkingStatus(float distance, float threshold);
void updateLedsForSpot1(String status);
void updateLedsForSpot2(String status);
void printSystemStatus();
bool shouldSendToBlynk();
void sendParkingDataToBlynkBatch();

// ============================
// Setup
// ============================

void setup() {
  Serial.begin(9600);
  delay(1000);

  // Sensor pins
  pinMode(trigPin1, OUTPUT);
  pinMode(echoPin1, INPUT);
  pinMode(trigPin2, OUTPUT);
  pinMode(echoPin2, INPUT);

  // LED pins
  pinMode(greenLed1, OUTPUT);
  pinMode(redLed1, OUTPUT);
  pinMode(greenLed2, OUTPUT);
  pinMode(redLed2, OUTPUT);

  // Start with LEDs off
  digitalWrite(greenLed1, LOW);
  digitalWrite(redLed1, LOW);
  digitalWrite(greenLed2, LOW);
  digitalWrite(redLed2, LOW);

  Serial.println("Two-Space Smart Parking System Starting...");
  startWiFi();
}

// ============================
// Main Loop
// ============================

void loop() {
  // Parking system logic
  distance1 = readDistance(trigPin1, echoPin1);
  delay(100);

  distance2 = readDistance(trigPin2, echoPin2);
  delay(100);

  status1 = getParkingStatus(distance1, threshold1);
  status2 = getParkingStatus(distance2, threshold2);

  // Convert status to integer values for Blynk
  if (status1 == "VACANT") {
    statusValue1 = 0;
  } else if (status1 == "OCCUPIED") {
    statusValue1 = 1;
  } else {
    statusValue1 = -1;
  }

  if (status2 == "VACANT") {
    statusValue2 = 0;
  } else if (status2 == "OCCUPIED") {
    statusValue2 = 1;
  } else {
    statusValue2 = -1;
  }

  updateLedsForSpot1(status1);
  updateLedsForSpot2(status2);

  availableSpaces = 0;
  if (status1 == "VACANT") availableSpaces++;
  if (status2 == "VACANT") availableSpaces++;

  printSystemStatus();

  // Keep Wi-Fi alive in background
  maintainWiFi();

  // Decide if it is time to send
  bool timeToSend = false;

  if (!firstSendDone) {
    if (millis() >= firstSendDelay) {
      timeToSend = true;
    }
  } else {
    if (millis() - lastSendTime >= sendInterval) {
      timeToSend = true;
    }
  }

  // Send only if connected and values changed meaningfully
  if (timeToSend) {
    if (WiFi.status() == WL_CONNECTED) {
      if (shouldSendToBlynk()) {
        sendParkingDataToBlynkBatch();
      } else {
        Serial.println("No meaningful change. Skipping Blynk update.");
        Serial.println("----------------------------");
      }
    } else {
      Serial.println("Wi-Fi not connected. Skipping Blynk update.");
      Serial.println("----------------------------");
    }

    lastSendTime = millis();
    firstSendDone = true;
  }

  delay(500);
}

// ============================
// Start Wi-Fi Once
// ============================

void startWiFi() {
  Serial.print("Starting Wi-Fi...");
  WiFi.begin(ssid, pass);
  lastWiFiAttempt = millis();
  Serial.println();
}

// ============================
// Non-Blocking Wi-Fi Maintenance
// ============================

void maintainWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  if (millis() - lastWiFiAttempt >= wifiRetryInterval) {
    Serial.println("Wi-Fi disconnected. Trying reconnect...");
    WiFi.begin(ssid, pass);
    lastWiFiAttempt = millis();
  }
}

// ============================
// Read Distance Function
// ============================

float readDistance(int trigPin, int echoPin) {
  long duration = 0;
  float distance = 0.0;

  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  duration = pulseIn(echoPin, HIGH, 30000);

  if (duration == 0) {
    return -1.0;
  }

  distance = duration * 0.0343 / 2.0;
  return distance;
}

// ============================
// Determine Parking Status
// ============================

String getParkingStatus(float distance, float threshold) {
  if (distance < 0) {
    return "NO READING";
  }

  if (distance < threshold) {
    return "OCCUPIED";
  } else {
    return "VACANT";
  }
}

// ============================
// LED Control for Spot 1
// ============================

void updateLedsForSpot1(String status) {
  if (status == "OCCUPIED") {
    digitalWrite(redLed1, HIGH);
    digitalWrite(greenLed1, LOW);
  } 
  else if (status == "VACANT") {
    digitalWrite(redLed1, LOW);
    digitalWrite(greenLed1, HIGH);
  } 
  else {
    digitalWrite(redLed1, LOW);
    digitalWrite(greenLed1, LOW);
  }
}

// ============================
// LED Control for Spot 2
// ============================

void updateLedsForSpot2(String status) {
  if (status == "OCCUPIED") {
    digitalWrite(redLed2, HIGH);
    digitalWrite(greenLed2, LOW);
  } 
  else if (status == "VACANT") {
    digitalWrite(redLed2, LOW);
    digitalWrite(greenLed2, HIGH);
  } 
  else {
    digitalWrite(redLed2, LOW);
    digitalWrite(greenLed2, LOW);
  }
}

// ============================
// Print System Status
// ============================

void printSystemStatus() {
  Serial.print("Spot 1: ");
  Serial.print(distance1);
  Serial.print(" cm | ");
  Serial.println(status1);

  Serial.print("Spot 2: ");
  Serial.print(distance2);
  Serial.print(" cm | ");
  Serial.println(status2);

  Serial.print("Available Spaces: ");
  Serial.println(availableSpaces);

  Serial.println("----------------------------");
}

// ============================
// Check If Values Changed
// ============================

bool shouldSendToBlynk() {
  if (statusValue1 != lastSentStatusValue1) return true;
  if (statusValue2 != lastSentStatusValue2) return true;
  if (availableSpaces != lastSentAvailableSpaces) return true;

  if (abs(distance1 - lastSentDistance1) >= distanceChangeThreshold) return true;
  if (abs(distance2 - lastSentDistance2) >= distanceChangeThreshold) return true;

  return false;
}

// ============================
// Send ONE Batch Request to Blynk
// ============================

void sendParkingDataToBlynkBatch() {
  WiFiSSLClient wifiClient;
  HttpClient httpClient(wifiClient, serverAddress, serverPort);

  String url = "/external/api/batch/update?token=";
  url += BLYNK_AUTH_TOKEN;
  url += "&v0=";
  url += String(statusValue1);
  url += "&v1=";
  url += String(statusValue2);
  url += "&v2=";
  url += String(availableSpaces);
  url += "&v3=";
  url += String(distance1, 2);
  url += "&v4=";
  url += String(distance2, 2);

  Serial.println("Sending full parking data to Blynk in ONE batch request...");
  Serial.print("v0 = ");
  Serial.println(statusValue1);
  Serial.print("v1 = ");
  Serial.println(statusValue2);
  Serial.print("v2 = ");
  Serial.println(availableSpaces);
  Serial.print("v3 = ");
  Serial.println(distance1, 2);
  Serial.print("v4 = ");
  Serial.println(distance2, 2);

  httpClient.get(url);

  int statusCode = httpClient.responseStatusCode();
  String response = httpClient.responseBody();

  Serial.print("Blynk HTTP Status: ");
  Serial.println(statusCode);

  if (statusCode == 200) {
    // Update last successfully sent values
    lastSentStatusValue1 = statusValue1;
    lastSentStatusValue2 = statusValue2;
    lastSentAvailableSpaces = availableSpaces;
    lastSentDistance1 = distance1;
    lastSentDistance2 = distance2;

    Serial.println("Blynk update successful.");
  } else {
    Serial.print("Response: ");
    Serial.println(response);
  }

  httpClient.stop();
  Serial.println("----------------------------");
}
