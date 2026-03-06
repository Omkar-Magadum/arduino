#include <Wire.h>
#include "MPU6050.h"

MPU6050 mpu;

// ====== USER-ADJUSTABLE PARAMETERS ======
float A_FREEFALL = 0.6;   // g  (lower accel → free fall)
float A_IMPACT   = 2.0;   // g  (impact spike)
float G_ROTATE   = 250.0; // °/s (sudden wrist rotation)
float A_STILL    = 0.9;   // g  (immobility threshold)
unsigned long T_STILL = 10; // ms (immobility duration)
unsigned long SAMPLE_INTERVAL = 20; // ms (≈200 Hz)

// ====== INTERNAL VARIABLES ======
int stage = 0;                    // 0 = idle, 1 = free fall, 2 = impact
unsigned long t_start = 0;
unsigned long t_impact = 0;
unsigned long stillTime = 0;

float prevA = 1.0, prevG = 0.0;

// ====== FUNCTIONS ======
float to_g(int16_t raw) { return raw / 16384.0; } // ±2g range
float to_dps(int16_t raw) { return raw / 131.0; } // ±250°/s range

// Simple exponential smoothing filter
float smooth(float newVal, float oldVal, float alpha = 0.3) {
  return oldVal * (1 - alpha) + newVal * alpha;
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  mpu.initialize();
  if (mpu.testConnection())
    Serial.println("✅ MPU6050 connected");
  else
    Serial.println("❌ MPU6050 connection failed");

  delay(500);
  Serial.println("Starting fall detection...");
}

void loop() {
  static unsigned long lastSample = 0;
  if (millis() - lastSample < SAMPLE_INTERVAL) return;
  lastSample = millis();

  // ====== Read raw sensor data ======
  int16_t axr, ayr, azr, gxr, gyr, gzr;
  mpu.getMotion6(&axr, &ayr, &azr, &gxr, &gyr, &gzr);

  float ax = to_g(axr);
  float ay = to_g(ayr);
  float az = to_g(azr);
  float gx = to_dps(gxr);
  float gy = to_dps(gyr);
  float gz = to_dps(gzr);

  float A = sqrt(ax * ax + ay * ay + az * az);
  float G = sqrt(gx * gx + gy * gy + gz * gz);

  // Apply smoothing
  A = smooth(A, prevA);
  G = smooth(G, prevG);
  prevA = A;
  prevG = G;

  // ====== FALL DETECTION LOGIC ======
  switch (stage) {
    case 0: // Idle - look for free fall or strong rotation
      if (A < A_FREEFALL || G > G_ROTATE) {
        stage = 1;
        t_start = millis();
        Serial.println("Stage 1: Possible fall start");
      }
      break;

    case 1: // Waiting for impact
      if (A > A_IMPACT && millis() - t_start < 800) {
        stage = 2;
        t_impact = millis();
        Serial.println("Stage 2: Impact detected");
      }
      // Timeout: return to idle if no impact
      if (millis() - t_start > 800) {
        stage = 0;
      }
      break;

    case 2: // Check for stillness
      if (A < A_STILL) {
        stillTime += SAMPLE_INTERVAL;
        if (stillTime >= T_STILL) {
          Serial.println("⚠️ FALL DETECTED ⚠️");
          stage = 0;
          stillTime = 0;
        }
      } else {
        stillTime = 0; // reset if motion resumes
      }

      // Timeout after impact (no immobility found)
      if (millis() - t_impact > 2000) {
        stage = 0;
        stillTime = 0;
      }
      break;
  }

  // ====== Optional debugging ======
  Serial.print("A:"); Serial.print(A, 2);
  Serial.print("  G:"); Serial.println(G, 1);
}
