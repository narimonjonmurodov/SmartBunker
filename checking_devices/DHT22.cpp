#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <DHT_U.h>

#define DATA_PIN 14
#define SENSOR_TYPE DHT22

DHT_Unified dht(DATA_PIN, SENSOR_TYPE);

unsigned long lastReadTime = 0;

void setup() {
  Serial.begin(115200);
  dht.begin();

  // Print sensor details
  sensor_t sensor;
  dht.temperature().getSensor(&sensor);
  Serial.println(F("------------------------------------"));
  Serial.println(F("Temperature Sensor Info"));
  Serial.print  (F("Sensor Type: ")); Serial.println(sensor.name);
  Serial.print  (F("Max Value:   ")); Serial.print(sensor.max_value); Serial.println(F("°C"));
  Serial.print  (F("Resolution:  ")); Serial.print(sensor.resolution); Serial.println(F("°C"));
  Serial.println(F("------------------------------------"));
}

void loop() {
  // Non-blocking timer: Only read every 2 seconds (or the sensor's min delay)
  if (millis() - lastReadTime >= 2000) {
    lastReadTime = millis();

    sensors_event_t event;

    // Get Temperature
    dht.temperature().getEvent(&event);
    if (isnan(event.temperature)) {
      Serial.println(F("Error reading temperature!"));
    } else {
      Serial.print(F("Temperature: "));
      Serial.print(event.temperature);
      Serial.println(F("°C"));
    }

    // Get Humidity
    dht.humidity().getEvent(&event);
    if (isnan(event.relative_humidity)) {
      Serial.println(F("Error reading humidity!"));
    } else {
      Serial.print(F("Humidity:    "));
      Serial.print(event.relative_humidity);
      Serial.println(F("%"));
    }
    
    Serial.println(F("---"));
  }
}