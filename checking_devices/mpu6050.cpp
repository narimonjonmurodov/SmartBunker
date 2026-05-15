#include <Arduino.h>
#include <Adafruit_MPU6050.h>
#include <math.h>

Adafruit_MPU6050 mpu;

void setup() {
  Serial.begin(115200);
  mpu.begin();
  
  mpu.setAccelerometerRange(MPU6050_RANGE_16_G); // Max range for impact
  mpu.setFilterBandwidth(MPU6050_BAND_260_HZ);   // High bandwidth to catch fast vibrations
}

void loop() {
  sensors_event_t a, g, temp;
  float total_vibration = 0;
  float peak_g = 0;
  int samples = 50;

  for(int i=0; i<samples; i++) {
    mpu.getEvent(&a, &g, &temp);
    
    // 1. Calculate Vector Magnitude
    float accel_mag = sqrt(pow(a.acceleration.x, 2) + pow(a.acceleration.y, 2) + pow(a.acceleration.z, 2));
    
    // 2. Subtract Gravity (assuming 9.8 m/s^2) to get vibration energy
    float vibration = abs(accel_mag - 9.81);
    
    total_vibration += vibration;
    if (vibration > peak_g) peak_g = vibration;
  }

  // 3. Average Vibration (Mean)
  float avg_vibration = total_vibration / samples;

  Serial.print("Avg Vibration: "); Serial.print(avg_vibration);
  Serial.print(" m/s^2 | Peak Impact: "); Serial.print(peak_g / 9.81);
  Serial.println(" G");

  // DAMAGE PROTECTION LOGIC
  if (peak_g / 9.81 > 3.0) { // If impact > 3G
    Serial.println("!!! WARNING: POTENTIAL DAMAGE DETECTED !!!");
  }

  delay(100);
}