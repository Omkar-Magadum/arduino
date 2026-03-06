// ====== INTEGRATED CARELINK SYSTEM ======
// Fall Detection + Heart Rate + Temperature + GPS Geofence

// ====== GSM MODEM SELECTION ======
#define TINY_GSM_MODEM_SIM800
#include <TinyGsmClient.h>
#include "MPU6050.h"
#include <Wire.h>

// ====== GPS ======
#include <TinyGPS++.h>
#include <HardwareSerial.h>

#define BLYNK_TEMPLATE_ID "TMPL3Hrk0V5oU"
#define BLYNK_TEMPLATE_NAME "Carelink"
#define BLYNK_AUTH_TOKEN "fLqBkInCJUbbn1K98d4l4w3b1CMljySE"
#define BLYNK_PRINT Serial
#include <BlynkSimpleEsp32.h>

// ====== MODEM PINS (SHARED) ======
#define MODEM_PWRKEY 4
#define MODEM_RST 5
#define MODEM_POWERON 23
#define MODEM_TX 27
#define MODEM_RX 26

// ====== GPS PINS ======
#define GPS_RX 32
#define GPS_TX 33

// ====== HW827 ANALOG HEART RATE SENSOR ======
#define HW827_SIGNAL_PIN 34

// ====== DS18B20 TEMPERATURE SENSOR ======
#include <OneWire.h>
#include <DallasTemperature.h>

#define DS18B20_PIN 15
#define TEMP_READ_INTERVAL 2000

OneWire oneWire(DS18B20_PIN);
DallasTemperature tempSensor(&oneWire);

unsigned long lastTempRead = 0;
float bodyTemperature = 0.0;

// ====== HARDWARE SERIAL INSTANCES ======
MPU6050 mpu;
HardwareSerial SerialAT(1);    // UART1 for SIM800
HardwareSerial GPS_Serial(2);  // UART2 for GPS
TinyGsm modem(SerialAT);
TinyGPSPlus gps;

// ====== FALL DETECTION PARAMETERS ======
float A_FREEFALL = 0.6;
float A_IMPACT = 1.3;
float G_ROTATE = 250.0;
float A_STILL = 0.9;
unsigned long T_STILL = 1;
unsigned long SAMPLE_INTERVAL = 10;

// ====== HW827 PARAMETERS ======
#define HW827_READ_INTERVAL 20
unsigned long lastHeartRateRead = 0;
int heartRate = 0;
bool fingerDetected = false;

int signalValue = 0;
int threshold = 2000;
unsigned long lastBeatTime = 0;
int beatCount = 0;
unsigned long measurementStartTime = 0;
#define MEASUREMENT_WINDOW 10000

// ====== FALL DETECTION VARIABLES ======
int stage = 0;
unsigned long t_start = 0, t_impact = 0, stillTime = 0;
float prevA = 1.0, prevG = 0.0;
bool fallNotified = false;

// ====== GEOFENCE VARIABLES ======
bool geofenceSet = false;
double fence_lat = 0;
double fence_lon = 0;
double fence_radius = 8;  // meters
bool wasInside = true;

// ====== WIFI CREDENTIALS ======
char ssid[] = "OnePlus Nord CE 3 Lite 5G";
char pass[] = "d2xza8s7";

// ====== PHONE NUMBER FOR ALERTS ======
String alertNumber = "+919663684024";

// ====== UTILITY FUNCTIONS ======
float to_g(int16_t raw) {
  return raw / 16384.0;
}

float to_dps(int16_t raw) {
  return raw / 131.0;
}

float smooth(float newVal, float oldVal, float alpha = 0.3) {
  return oldVal * (1 - alpha) + newVal * alpha;
}

// ====== HAVERSINE DISTANCE CALCULATION ======
double distanceMeters(double lat1, double lon1, double lat2, double lon2) {
  double R = 6371000; // meters
  double dLat = radians(lat2 - lat1);
  double dLon = radians(lon2 - lon1);

  double a = sin(dLat/2)*sin(dLat/2) +
             cos(radians(lat1))*cos(radians(lat2)) *
             sin(dLon/2)*sin(dLon/2);

  double c = 2 * atan2(sqrt(a), sqrt(1 - a));
  return R * c;
}

// ====== HW827 HEART RATE SENSOR FUNCTIONS ======
void initHW827() {
  pinMode(HW827_SIGNAL_PIN, INPUT);
  measurementStartTime = millis();
  Serial.println("✅ HW827 Heart Rate Sensor initialized on pin " + String(HW827_SIGNAL_PIN));
}

void readHeartRate() {
  static int lastSignalValue = 0;
  static bool beatDetected = false;

  signalValue = analogRead(HW827_SIGNAL_PIN);

  if (signalValue > threshold && lastSignalValue <= threshold && !beatDetected) {
    beatDetected = true;
    unsigned long currentTime = millis();

    if (lastBeatTime > 0) {
      beatCount++;

      unsigned long elapsedTime = currentTime - measurementStartTime;
      if (elapsedTime >= MEASUREMENT_WINDOW) {
        heartRate = (beatCount * 60000) / elapsedTime;

        Serial.print("❤️ Heart Rate: ");
        Serial.print(heartRate);
        Serial.println(" BPM");

        if (heartRate > 40 && heartRate < 200) {
          Blynk.virtualWrite(V1, heartRate);
          fingerDetected = true;
        } else {
          Serial.println("❤️ Invalid reading - check sensor placement");
          Blynk.virtualWrite(V1, 0);
          fingerDetected = false;
        }

        beatCount = 0;
        measurementStartTime = currentTime;
      }
    }
    lastBeatTime = currentTime;
  }

  if (signalValue <= threshold) {
    beatDetected = false;
  }

  lastSignalValue = signalValue;

  if (signalValue < 100) {
    if (millis() - lastBeatTime > 3000) {
      Serial.println("❤️ No finger detected - place finger on sensor");
      fingerDetected = false;
    }
  }
}

// ====== DS18B20 TEMPERATURE SENSOR FUNCTIONS ======
void initDS18B20() {
  tempSensor.begin();
  Serial.println("✅ DS18B20 Temperature Sensor initialized on pin " + String(DS18B20_PIN));
}

void readTemperature() {
  tempSensor.requestTemperatures();
  bodyTemperature = tempSensor.getTempCByIndex(0);

  if (bodyTemperature != DEVICE_DISCONNECTED_C) {
    Serial.print("🌡️ Body Temperature: ");
    Serial.print(bodyTemperature);
    Serial.println(" °C");

    Blynk.virtualWrite(V3, bodyTemperature);
  } else {
    Serial.println("🌡️ Error: Could not read temperature from DS18B20");
  }
}

// ====== SMS SENDING FUNCTION ======
void sendSMS(String message) {
  Serial.println("📡 Sending SMS...");
  
  SerialAT.println("AT+CMGF=1");
  delay(500);

  SerialAT.print("AT+CMGS=\"");
  SerialAT.print(alertNumber);
  SerialAT.println("\"");
  delay(500);

  SerialAT.print(message);
  delay(300);

  SerialAT.write(26);   // CTRL+Z
  delay(3000);
  
  Serial.println("✅ SMS sent!");
}

// ====== FALL ALERT SMS FUNCTION ======
void sendFallAlertSMS() {
  Serial.println("📡 Initializing SIM800L for fall alert...");
  
  String message = "⚠ ALERT: A fall has been detected! Please check immediately.";
  
  if (modem.sendSMS(alertNumber, message)) {
    Serial.println("✅ Fall alert SMS sent successfully!");
  } else {
    Serial.println("❌ Fall alert SMS failed");
  }

  // Send fall alert to Blynk
  Blynk.logEvent("fall_detected", "Fall detected! Check immediately.");
  Blynk.virtualWrite(V2, "FALL DETECTED!");
}

// ====== GEOFENCE SMS FUNCTION ======
void sendGeofenceSMS(String msg) {
  Serial.println("📡 Sending geofence SMS...");
  sendSMS(msg);
}

// ====== SETUP ======
void setup() {
  Serial.begin(115200);

  // Initialize MPU6050
  Wire.begin();
  mpu.initialize();
  if (mpu.testConnection())
    Serial.println("✅ MPU6050 connected");
  else
    Serial.println("❌ MPU6050 connection failed");

  // Initialize modem power control
  pinMode(MODEM_POWERON, OUTPUT);
  digitalWrite(MODEM_POWERON, HIGH);
  delay(1000);

  // Start SIM800 Serial
  SerialAT.begin(115200, SERIAL_8N1, MODEM_RX, MODEM_TX);
  
  // Start modem
  Serial.println("Starting modem...");
  if (!modem.restart()) {
    Serial.println("❌ Modem restart failed");
  } else {
    Serial.println("✅ Modem started");
  }

  // Start GPS Serial
  GPS_Serial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
  Serial.println("✅ GPS Serial started");

  // Initialize HW827 Heart Rate Sensor
  initHW827();

  // Initialize DS18B20 Temperature Sensor
  initDS18B20();

  // Connect to Blynk
  Serial.println("Connecting to WiFi and Blynk...");
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  Serial.println("✅ System Ready!");
  Serial.println("Starting fall detection, heart rate, temperature monitoring, and GPS geofence...");
  Serial.println("Waiting for GPS fix...");
}

// ====== LOOP ======
void loop() {
  Blynk.run();

  // ====== GPS PROCESSING ======
  while (GPS_Serial.available()) {
    gps.encode(GPS_Serial.read());
  }

  // ====== GPS GEOFENCE MONITORING ======
  if (gps.location.isUpdated() && gps.location.isValid()) {
    double lat = gps.location.lat();
    double lon = gps.location.lng();

    Serial.printf("📍 Current Location: LAT = %.6f , LON = %.6f\n", lat, lon);

    // Auto-set geofence center
    if (!geofenceSet) {
      static int fixCount = 0;
      fixCount++;

      if (fixCount < 5) {
        Serial.println("📍 Stabilizing GPS fix...");
      } else {
        fence_lat = lat;
        fence_lon = lon;
        geofenceSet = true;

        Serial.println("✅ GEOFENCE SET!");
        Serial.printf("Center: %.6f, %.6f\n", fence_lat, fence_lon);

        sendGeofenceSMS(
          "CareLink: Geofence set.\n"
          "Radius: 50m\n"
          "Center: https://www.google.com/maps?q=" +
          String(fence_lat, 6) + "," + String(fence_lon, 6)
        );
      }
    } else {
      // Monitor geofence
      double dist = distanceMeters(lat, lon, fence_lat, fence_lon);
      Serial.printf("📏 Distance from center: %.2f meters\n", dist);

      bool inside = (dist <= fence_radius);

      if (!inside && wasInside) {
        Serial.println("⚠️ ALERT: Patient EXITED the geofence!");

        sendGeofenceSMS(
          "CareLink ALERT: Patient is OUTSIDE geofence!\n"
          "Location: https://www.google.com/maps?q=" +
          String(lat, 6) + "," + String(lon, 6)
        );
        
        Blynk.logEvent("geofence_exit", "Patient left safe area!");
        Blynk.virtualWrite(V4, "OUTSIDE GEOFENCE");
      }

      wasInside = inside;
    }
  }

  // ====== READ HEART RATE CONTINUOUSLY ======
  if (millis() - lastHeartRateRead >= HW827_READ_INTERVAL) {
    lastHeartRateRead = millis();
    readHeartRate();
  }

  // ====== READ TEMPERATURE PERIODICALLY ======
  if (millis() - lastTempRead >= TEMP_READ_INTERVAL) {
    lastTempRead = millis();
    readTemperature();
  }

  // ====== FALL DETECTION CODE ======
  static unsigned long lastSample = 0;
  if (millis() - lastSample < SAMPLE_INTERVAL) {
    return;
  }
  lastSample = millis();

  int16_t axr, ayr, azr, gxr, gyr, gzr;
  mpu.getMotion6(&axr, &ayr, &azr, &gxr, &gyr, &gzr);

  float ax = to_g(axr), ay = to_g(ayr), az = to_g(azr);
  float gx = to_dps(gxr), gy = to_dps(gyr), gz = to_dps(gzr);

  float A = sqrt(ax * ax + ay * ay + az * az);
  float G = sqrt(gx * gx + gy * gy + gz * gz);

  A = smooth(A, prevA);
  G = smooth(G, prevG);
  prevA = A;
  prevG = G;

  switch (stage) {
    case 0:
      if (A < A_FREEFALL || G > G_ROTATE) {
        stage = 1;
        t_start = millis();
        Serial.println("Stage 1: Possible fall start");
      }
      break;

    case 1:
      if (A > A_IMPACT && millis() - t_start < 800) {
        stage = 2;
        t_impact = millis();
        Serial.println("Stage 2: Impact detected");
      }
      if (millis() - t_start > 800)
        stage = 0;
      break;

    case 2:
      if (A < A_STILL) {
        stillTime += SAMPLE_INTERVAL;
        if (stillTime >= T_STILL && !fallNotified) {
          Serial.println("⚠ FALL DETECTED ⚠");
          fallNotified = true;
          sendFallAlertSMS();
          stage = 0;
          stillTime = 0;
        }
      } else {
        stillTime = 0;
      }
      if (millis() - t_impact > 2000) {
        stage = 0;
        stillTime = 0;
      }
      break;
  }
}