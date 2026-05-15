#include <Arduino.h>
#include <TinyGPS++.h>

// Define the pins for the GPS module
#define RXD2 16
#define TXD2 17

// Create a TinyGPS++ object
TinyGPSPlus gps;

// Use HardwareSerial port 2
HardwareSerial neogps(2);

void displayInfo();

void setup() {
  // Start the USB Serial for debugging
  Serial.begin(115200);
  
  // Start the GPS Serial at 9600 baud (default for NEO-6M)
  neogps.begin(9600, SERIAL_8N1, RXD2, TXD2);

  Serial.println("GPS Module Testing...");
}

void loop() {
  // Read data from the GPS module
  while (neogps.available() > 0) {
    if (gps.encode(neogps.read())) {
      displayInfo();
    }
  }
  // If no data is received for 5 seconds, report an error
  if (millis() > 5000 && gps.charsProcessed() < 10) {
    Serial.println("No GPS detected: check wiring.");
    while(true);
  }
}

void displayInfo() {
  Serial.print(F("Location: ")); 
  if (gps.location.isValid()) {
    Serial.print(gps.location.lat(), 6);
    Serial.print(F(","));
    Serial.print(gps.location.lng(), 6);
  } else {
    Serial.print(F("INVALID"));
  }

  Serial.print(F("  Sats: "));
  Serial.println(gps.satellites.value());
}