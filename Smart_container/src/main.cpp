#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <TinyGPS++.h>
#include <ArduinoJson.h>
#include <time.h>
#include <Adafruit_MPU6050.h>
#include <math.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <DHT_U.h>

// Define the relay pin
#define RELAY_PIN 23
float maxTemp = 30.0;
float minTemp = 25.0;
bool relayState = false; // false = OFF, true = ON
bool turnOn = false; // is user sets temperature it will work

//define Pins for temp sensor
#define DATA_PIN 14
#define SENSOR_TYPE DHT22
unsigned long lastReadTime = 0;
DHT_Unified dht(DATA_PIN, SENSOR_TYPE);


// Define the pins for the GPS module
#define RXD2 16
#define TXD2 17
// Create a TinyGPS++ object
TinyGPSPlus gps;
// Use HardwareSerial port 2
HardwareSerial neogps(2);
//mpu
Adafruit_MPU6050 mpu;

//define time
struct tm timeinfo;
char timeBuffer[25];

// GLOBAL variables
unsigned long lastLocationPublish = 0;
unsigned long lastTempPublish = 0;
unsigned long lastTimeSV = 0;
const int vibrationInterval = 100;

//temperature
float temperature = 0;
float humidity = 0;

// WiFi credentials
const char* ssid = "N7_5G_7M";
const char* password = "narimon15";

// MQTT Broker settings
const char* mqtt_broker = "45.126.125.11";  // Free public MQTT broker
const int mqtt_port = 1883;

// Topic to publish
const char* pub_topic_temperature = "bunker/001/temperature";
const char* pub_topic_vibration = "bunker/001/vibration";    
const char* pub_topic_location = "bunker/001/location"; 
char buffer[256];   // for sending data 

// Topic to subscribe
const char* sub_topic_setTemp = "bunker/001/setTemp";    

WiFiClient espClient;
PubSubClient mqtt_client(espClient);

const long tempInterval = 120000;  // Static interval for temperature (2 minutes)
long locationInterval = 15000; // Moving: Publish every 15 seconds

// Function to connect to WiFi
void connectWiFi();
// Callback function for received MQTT messages
void mqttCallback(char* topic, byte* payload, unsigned int length);
// Function to connect/reconnect to MQTT broker
void connectMQTT();

/*************************
 * SETUP
 */
void setup() {
  Serial.begin(115200);
  delay(1000);

  configTime(18000, 0, "pool.ntp.org"); // UTC+5 for Tashkent
  
  Serial.println("\n===== MQTT Basic Example =====");
  Serial.println("Your Name, Lab 3 - MQTT Basic");
  
  // Connect to WiFi
  connectWiFi();
  
  // Setup MQTT
  mqtt_client.setServer(mqtt_broker, mqtt_port);
  mqtt_client.setCallback(mqttCallback);
  
  // Connect to MQTT broker
  connectMQTT();

    // Start the GPS Serial at 9600 baud (default for NEO-6M)
  neogps.begin(9600, SERIAL_8N1, RXD2, TXD2);

  //mpu6050
  Wire.begin(21, 22);
  mpu.begin();
  mpu.setAccelerometerRange(MPU6050_RANGE_16_G); // Max range for impact
  mpu.setFilterBandwidth(MPU6050_BAND_260_HZ);   // High bandwidth to catch fast vibrations

  //temperature
  dht.begin();

  //relay begin
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);
}


/*************************
 * LOOP
 */
void loop() {
  // Check WiFi connection
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected! Reconnecting...");
    connectWiFi();
  }
  
  // Check MQTT connection
  if (!mqtt_client.connected()) {
    Serial.println("MQTT disconnected! Reconnecting...");
    connectMQTT();
  }
  
  // Process incoming MQTT messages
  mqtt_client.loop();

  // Read data from the GPS module
  while (neogps.available() > 0) {
    gps.encode(neogps.read());
  }

  // Adjust interval dynamically based on movement
  if (gps.location.isValid() && gps.speed.isValid()) {
    float currentSpeed = gps.speed.kmph();

    if (currentSpeed > 5.0) {
      locationInterval = 15000;  // Moving: Publish every 15 seconds
    } else {
      locationInterval = 600000; // Parked/Idling: Publish every 10 minutes
    }
  }

  // Publish location
  unsigned long currentTime = millis();
  if (currentTime - lastLocationPublish  >= locationInterval) {
    lastLocationPublish = currentTime;
    
    JsonDocument doc;
    if (getLocalTime(&timeinfo)) {
      strftime(timeBuffer, sizeof(timeBuffer), "%d/%m/%Y %H:%M:%S", &timeinfo);
      doc["timestamp"] = timeBuffer;
    } else { 
      doc["timestamp"] = nullptr;
    }

    if (gps.location.isValid()) {
      doc["lat"]       = gps.location.lat(); // e.g., 41.3111
      doc["lng"]       = gps.location.lng(); // e.g., 69.2406
      doc["speed"]     = gps.speed.kmph();   // e.g., 65.2
    } else {
      doc["lat"]       = nullptr;
      doc["lng"]       = nullptr;
      doc["speed"]     = nullptr;
    }

    serializeJson(doc, buffer);
    mqtt_client.publish(pub_topic_location, buffer);

    Serial.println("Readable Format:");
    serializeJsonPretty(doc, Serial); // Automatically formats and prints to Serial
    Serial.println("\n----------------------------------");
  }

  //vibration handling
  if (millis() - lastTimeSV >= vibrationInterval) {
    lastTimeSV = millis();

    sensors_event_t a, g, temp;
    float total_vibration = 0;
    float peak_g = 0;
    int samples = 50;

    for(int i=0; i<samples; i++) {
      mpu.getEvent(&a, &g, &temp);

      float accel_mag = sqrt(
        a.acceleration.x * a.acceleration.x +
        a.acceleration.y * a.acceleration.y +
        a.acceleration.z * a.acceleration.z
      );

      float vibration = abs(accel_mag - 9.81);

      total_vibration += vibration;
      if (vibration > peak_g) peak_g = vibration;
    }

    float avg_vibration = total_vibration / samples;

    if (peak_g / 9.81 > 1.0) {
      JsonDocument doc;
      if (getLocalTime(&timeinfo)) {
        strftime(timeBuffer, sizeof(timeBuffer), "%d/%m/%Y %H:%M:%S", &timeinfo);
        doc["timestamp"] = timeBuffer;
      } else { 
        doc["timestamp"] = nullptr;
      }

      if (gps.location.isValid()) {
        doc["lat"]       = gps.location.lat(); // e.g., 41.3111
        doc["lng"]       = gps.location.lng(); // e.g., 69.2406
        doc["speed"]     = gps.speed.kmph();   // e.g., 65.2
      } else {
        doc["lat"]       = nullptr;
        doc["lng"]       = nullptr;
        doc["speed"]     = nullptr;
      }

      doc["vib_avg"]        = avg_vibration / 9.81;
      doc["vib_peak"]       = peak_g / 9.81;
      doc["unit"]           = "g";
      serializeJson(doc, buffer);
      mqtt_client.publish(pub_topic_vibration, buffer);

      Serial.println("Readable Format:");
      serializeJsonPretty(doc, Serial); // Automatically formats and prints to Serial
      Serial.println("\n----------------------------------");
      }
  }

  //temperature read every 10 seconds
  if (millis() - lastReadTime >= 10000) {
    lastReadTime = millis();


    sensors_event_t temp_event;
    sensors_event_t humidity_event;

    // Read temperature
    dht.temperature().getEvent(&temp_event);

    if (!isnan(temp_event.temperature)) {
      temperature = temp_event.temperature;   // STORE
    }

    // Read humidity
    dht.humidity().getEvent(&humidity_event);

    if (!isnan(humidity_event.relative_humidity)) {
      humidity = humidity_event.relative_humidity;  // STORE
    }
  }

  //temperature sending
  if (millis() - lastTempPublish >= tempInterval) {
    lastTempPublish = millis();

    JsonDocument doc;
    if (getLocalTime(&timeinfo)) {
      strftime(timeBuffer, sizeof(timeBuffer), "%d/%m/%Y %H:%M:%S", &timeinfo);
      doc["timestamp"] = timeBuffer;
    } else { 
      doc["timestamp"] = nullptr;
    }

    doc["temp"] = temperature;  
    doc["hum"]  = humidity;
    serializeJson(doc, buffer);
    mqtt_client.publish(pub_topic_temperature, buffer);

    Serial.println("Readable Format:");
    serializeJsonPretty(doc, Serial); // Automatically formats and prints to Serial
    Serial.println("\n----------------------------------");
      
  }

  //relay logic
  if (turnOn){
    // Hysteresis logic
    if (temperature >= maxTemp && !relayState) {
      relayState = true;
      digitalWrite(RELAY_PIN, LOW);
      Serial.println("Relay ON");
    }
    else if (temperature <= minTemp && relayState) {
      relayState = false;
      digitalWrite(RELAY_PIN, HIGH);
      Serial.println("Relay OFF");
    }
  }
}

/*************************
 * FUNCTIONS
 */
// Function to connect to WiFi
void connectWiFi() {
  Serial.println("\nConnecting to WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

// Callback function for received MQTT messages
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message received on topic: ");
  Serial.println(topic);

  JsonDocument doc;
  deserializeJson(doc, payload, length);
  
  maxTemp = doc["maxTemp"];
  minTemp = doc["minTemp"];
  turnOn = doc["turnOn"];

  if (!turnOn && relayState) {
    relayState = false;
    digitalWrite(RELAY_PIN, HIGH);
    Serial.println("Relay OFF");
  }

  Serial.println("Readable Format:");
  serializeJsonPretty(doc, Serial); // Automatically formats and prints to Serial
  Serial.println("\n----------------------------------");
}

// Function to connect/reconnect to MQTT broker
void connectMQTT() {
  while (!mqtt_client.connected()) {
    Serial.println("Connecting to MQTT broker...");
    
    String client_id = "esp32-client-" + String(WiFi.macAddress());
    
    if (mqtt_client.connect(client_id.c_str())) {
      Serial.println("Connected to MQTT broker!");
      
      // Subscribe to topic
        mqtt_client.subscribe(sub_topic_setTemp);
        Serial.print("Subscribed to topic: ");
        Serial.println(sub_topic_setTemp);
    } else {
      Serial.print("MQTT connection failed, rc=");
      Serial.println(mqtt_client.state());
      Serial.println("Retrying in 5 seconds...");
      delay(5000);
    }
  }
}