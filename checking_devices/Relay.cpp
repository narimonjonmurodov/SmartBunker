#include <Arduino.h>

// Define the single pin you are using
const int relay = 23;

void setup() {

  Serial.begin(9600);

  Serial.println("Starting relay test...");

  pinMode(relay, OUTPUT);

  digitalWrite(relay, HIGH);

  delay(1000);

  Serial.println("Setup complete");
}

void loop() {

  Serial.println("Relay ON");
  digitalWrite(relay, LOW);

  delay(3000);

  Serial.println("Relay OFF");
  digitalWrite(relay, HIGH);

  delay(3000);
}