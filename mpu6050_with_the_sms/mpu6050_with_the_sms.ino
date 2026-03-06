// ======================= LIBRARIES ==========================

#include <Wire.h>
#include <TinyGsmClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "MPU6050.h"

// ======================= SIM800L SETTINGS ====================
#define MODEM_TX 27
#define MODEM_RX 26
#define MODEM_PWR 23

HardwareSerial SerialAT(1);
TinyGsm modem(SerialAT);

// ======================= MPU6050 ============================
MPU6050 mpu;

// Thresholds
float FREE_FALL = 0.5;
float IMPACT = 1.8;
float STILL = 0.9;
unsigned long STILL_TIME = 1500;

// Fall detection states
bool fallStarted = false;
unsigned long fallStartTime = 0;

// ======================= PULSE SENSOR =======================
#define PULSE_PIN 34
int BPM = 0;
unsigned long lastBeat = 0;

// ======================= DS18B20 =============================
#define DS18B20_PIN 32
OneWire oneWire(DS18B20_PIN);
DallasTemperature sensors(&oneWire);

// ======================= SEND SMS ============================
void sendSMSAlert() {
  Serial.println("Sending SMS...");

  modem.restart();
  delay(3000);

  if (modem.sendSMS("+917026477011", "FALL DETECTED! Please check.")) {
    Serial.println("SMS sent.");
  } else {
    Serial.println("SMS failed.");
  }
}

// ======================= SETUP ===============================
void setup() {
  Serial.begin(115200);

  // SIM800L
  pinMode(MODEM_PWR, OUTPUT);
  digitalWrite(MODEM_PWR, HIGH);
  delay(2000);

  SerialAT.begin(115200, SERIAL_8N1, MODEM_RX, MODEM_TX);
  delay(3000);

  // MPU6050
  Wire.begin();
  mpu.initialize();
  if (mpu.testConnection())
    Serial.println("MPU6050 Connected");
  else
    Serial.println("MPU6050 FAILED!");

  // Pulse sensor
  pinMode(PULSE_PIN, INPUT);

  // Temperature sensor
  sensors.begin();
}

// ======================= READ PULSE ==========================
void readPulse() {
  int val = analogRead(PULSE_PIN);

  if (val > 550) {
    unsigned long now = millis();
    unsigned long diff = now - lastBeat;
    if (diff > 300 && diff < 2000) BPM = 60000 / diff;
    lastBeat = now;
  }

  Serial.print("❤️ BPM: ");
  Serial.println(BPM);
}

// ======================= READ TEMPERATURE ====================
float readTemp() {
  sensors.requestTemperatures();
  float t = sensors.getTempCByIndex(0);

  Serial.print("🌡 Temp: ");
  Serial.println(t);

  return t;
}

// ======================= READ ACCELERATION ===================
float readAcceleration() {
  int16_t ax, ay, az;
  mpu.getAcceleration(&ax, &ay, &az);

  float axg = ax / 16384.0;
  float ayg = ay / 16384.0;
  float azg = az / 16384.0;

  float A = sqrt(axg * axg + ayg * ayg + azg * azg);
  return A;
}

// ======================= FALL DETECTION ======================
void detectFall() {
  float A = readAcceleration();

  Serial.print("A: ");
  Serial.println(A);

  if (!fallStarted && A < FREE_FALL) {
    fallStarted = true;
    fallStartTime = millis();
    Serial.println("Free fall detected...");
  }

  if (fallStarted && A > IMPACT) {
    Serial.println("Impact detected!");
    unsigned long stillStart = millis();

    while (millis() - stillStart < STILL_TIME) {
      float A2 = readAcceleration();
      if (A2 > STILL) {
        fallStarted = false;
        return;  // movement detected again
      }
      delay(50);
    }

    Serial.println("FINAL FALL DETECTED!");
    sendSMSAlert();

    fallStarted = false;
  }
}

// ======================= MAIN LOOP ===========================
void loop() {
  readPulse();
  readTemp();
  detectFall();

  delay(500);
}
