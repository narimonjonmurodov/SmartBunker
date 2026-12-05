<div align="center">

# Smart Bunker Embedded Bring-Up & MQTT Test Suite

**From-scratch sensor validation, unified non-blocking ESP32 firmware synthesis, and Python/Flask MQTT hardware-in-the-loop testing.**

*Engineered by Murodov Narimonjon Muxtorovich*

![Platform](https://img.shields.io/badge/PLATFORM-ESP32_%7C_PLATFORMIO-111827?style=for-the-badge)
![Test Bench](https://img.shields.io/badge/TEST_BENCH-PYTHON_FLASK_%7C_PAHO_MQTT-0284C7?style=for-the-badge)
![Integration](https://img.shields.io/badge/TARGET-SMART_BUNKER_IOT_NODE-16A34A?style=for-the-badge)

</div>

---

## Overview & Engineering Problem

Integrating multiple asynchronous sensors, high-current actuators, and bidirectional cloud telemetry onto a single microcontroller often leads to timing deadlocks, blocking `delay()` stalls, relay chattering, and hard-to-trace packet bugs.

This repository documents the **bottom-up engineering workflow** used to build and validate the embedded subsystem from scratch:
1. **Isolated Component Bring-Up:** Verifying each sensor, actuator, and MQTT transport driver independently before integration.
2. **Unified Non-Blocking Firmware:** Combining all drivers into a deterministic `millis()`-driven state machine with NTP time synchronization, adaptive GPS reporting, shock-triggered alerts, and hysteresis cooling control.
3. **Local Hardware-in-the-Loop (HIL) Test Bench:** Validating live telemetry streams and remote JSON threshold commands locally using a multi-threaded **Python/Flask + Paho-MQTT** console before production deployment.

---

## Engineering Workflow & Architecture

```text
┌─────────────────────────────────────────────────────────────────────────┐
│             STAGE 1: ISOLATED DEVICE BRING-UP (checking_devices/)       │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐  ┌─────────────┐  │
│  │  DHT22.cpp   │  │ GY_GPS6MU2   │  │  mpu6050.cpp │  │  Relay.cpp  │  │
│  │  (GPIO 14)   │  │ (UART2 16/17)│  │ (I2C 21/22)  │  │  (GPIO 23)  │  │
│  └──────┬───────┘  └──────┬───────┘  └──────┬───────┘  └──────┬──────┘  │
└─────────┼─────────────────┼─────────────────┼─────────────────┼─────────┘
          └─────────────────┴────────┬────────┴─────────────────┘
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│         STAGE 2: UNIFIED ESP32 FIRMWARE (Smart_container/src/)          │
│   Non-Blocking millis() Scheduler • NTP UTC+5 • ArduinoJson • MQTT      │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ Pub/Sub (Port 1883)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│            STAGE 3: PYTHON/FLASK MQTT TEST CONSOLE (web/)               │
│   Thread-Safe Log Buffer (app.py) ◄──► Live Browser Monitor & Control   │
└─────────────────────────────────────────────────────────────────────────┘
```

---

## Stage 1: Standalone Device Validation (`checking_devices/`)

Each hardware module and protocol layer was tested in isolation to verify electrical wiring, bus addresses, and timing behavior before system integration:

| Module File | Hardware / Protocol | Pinout & Parameters | Verification Objective |
| :--- | :--- | :--- | :--- |
| `DHT22.cpp` | Digital Temp & Humidity | `GPIO 14` (`2000 ms` poll) | Confirmed `NaN` error handling and non-blocking `millis()` reads. |
| `GY_GPS6MU2.cpp` | NEO-6M GPS Receiver | `UART2` (`RX: 16`, `TX: 17`, `9600 bps`) | Verified NMEA sentence decoding via `TinyGPS++` and satellite lock diagnostics. |
| `mpu6050.cpp` | 6-Axis Accelerometer/Gyro | `I2C` (`SDA: 21`, `SCL: 22`) | Configured `±16G` range and `260 Hz` bandwidth; computed gravity-compensated vector magnitude (`|a| - 9.81 m/s²`) across 50-sample windows. |
| `Relay.cpp` | Optocoupler Relay Module | `GPIO 23` (Active-LOW) | Verified `LOW` = ON / `HIGH` = OFF switching state transitions for the Peltier load. |
| `lab3_mqtt_basic.cpp` | Wi-Fi & `PubSubClient` | TCP Port `1883` | Validated automatic broker reconnection and bidirectional topic pub/sub callbacks. |

---

## Stage 2: Integrated Edge Firmware (`Smart_container/`)

Once all standalone tests passed, the drivers were synthesized into `Smart_container/src/main.cpp` using **PlatformIO** and **ArduinoJson**:

* **NTP Time Synchronization:** Syncs internal RTC with `pool.ntp.org` (`UTC+5`) so every telemetry packet carries an accurate `%d/%m/%Y %H:%M:%S` timestamp.
* **Movement-Adaptive GPS Publishing (`bunker/001/location`):** Dynamically adjusts reporting frequency based on ground speed—publishing every **15 seconds** while moving (`> 5.0 km/h`) and throttling to **10 minutes** (`600,000 ms`) when parked/idling.
* **Event-Driven Shock Telemetry (`bunker/001/vibration`):** Samples acceleration every `100 ms` and immediately dispatches a shock packet (`vib_avg`, `vib_peak`, `unit: "g"`, plus current GPS coordinates) whenever peak impact exceeds `1.0 g`.
* **Hysteresis Thermal Regulation (`bunker/001/temperature` & `bunker/001/setTemp`):**
  * Polls `DHT22` every `10 s` and publishes climate state every `120 s`.
  * Subscribes to `bunker/001/setTemp` to update `maxTemp`, `minTemp`, and `turnOn` in real time.
  * Engages active-low cooling (`GPIO 23 = LOW`) when `temperature >= maxTemp` and disengages (`GPIO 23 = HIGH`) only after cooling down to `temperature <= minTemp`, preventing relay chatter.

---

## Stage 3: Python/Flask MQTT Test Bench (`web/`)

To verify firmware behavior without external cloud dependencies, a custom **Python Flask** web console (`web/app.py` + `web/templates/index.html`) was built for real-time telemetry inspection and command injection:

* **Thread-Safe Broker Listener:** Runs `paho-mqtt` in a background daemon thread, storing the latest `1,000` JSON messages inside a `collections.deque` guarded by `threading.Lock()`.
* **Live Terminal UI (`/logs`):** Polls new telemetry entries every `500 ms` and renders incoming `temperature`, `vibration`, and `location` JSON payloads in a live auto-scrolling console.
* **Remote Command Injection (`/send`):** Publishes custom JSON control payloads directly to `bunker/001/setTemp` (e.g., `{"maxTemp":30,"minTemp":25,"turnOn":true}`) to test hysteresis relay switching on the bench.

---

## Repository Structure

```text
smart-bunker-firmware-workbench/
├── checking_devices/               # Stage 1: Standalone component & protocol test sketches
│   ├── DHT22.cpp                   # Temperature & humidity sensor bring-up
│   ├── GY_GPS6MU2.cpp              # UART2 GPS NMEA parsing test
│   ├── mpu6050.cpp                 # High-bandwidth vibration & impact test
│   ├── Relay.cpp                   # Active-low relay actuation test
│   └── lab3_mqtt_basic.cpp         # Baseline Wi-Fi + MQTT pub/sub test
├── Smart_container/                # Stage 2: Integrated PlatformIO ESP32 project
│   ├── include/                    # Header files
│   ├── lib/                        # Local libraries
│   ├── src/
│   │   └── main.cpp                # Unified non-blocking firmware & hysteresis logic
│   └── platformio.ini              # Board & dependency configuration
└── web/                            # Stage 3: Local Python/Flask MQTT validation tool
    ├── templates/
    │   └── index.html              # Live log viewer & JSON command sender UI
    └── app.py                      # Flask server & threaded Paho-MQTT client
```

---

## Quick Start

### 1. Run the Local MQTT Test Console (`web/`)
```bash
cd web
python3 -m venv myvenv
source myvenv/bin/activate
pip install flask paho-mqtt
python app.py
```
Open `http://127.0.0.1:5000` in your browser to inspect incoming `bunker/001/#` logs and publish control JSON payloads.

### 2. Flash Standalone Tests or Integrated Firmware
1. Configure your Wi-Fi credentials and MQTT broker IP inside `Smart_container/src/main.cpp`.
2. Build and upload using PlatformIO:
```bash
cd Smart_container
pio run --target upload
pio device monitor -b 115200
```

---

## Production Integration

The validated firmware architecture, MQTT topic schema (`bunker/001/*`), and closed-loop thermal control logic developed in this workbench directly power the production edge repository:

* **Production Edge Node Repository:** [`narimonjonmurodov/smart-bunker-iot-node`](https://github.com/narimonjonmurodov/smart-bunker-iot-node)