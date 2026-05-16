from flask import Flask, render_template, request, jsonify
import paho.mqtt.client as mqtt
import json
import threading
from collections import deque

app = Flask(__name__)

BROKER = "45.126.125.11"

SUB_TOPICS = [
    "bunker/001/temperature",
    "bunker/001/vibration",
    "bunker/001/location"
]

PUB_TOPIC = "bunker/001/setTemp"

# Thread-safe log storage (max 1000 logs)
logs = deque(maxlen=1000)
lock = threading.Lock()

# MQTT callbacks
def on_connect(client, userdata, flags, rc):
    print("Connected to MQTT")
    for topic in SUB_TOPICS:
        client.subscribe(topic)

def on_message(client, userdata, msg):
    try:
        payload = msg.payload.decode()
        data = json.loads(payload)

        log_entry = {
            "topic": msg.topic,
            "data": data
        }

        # THREAD SAFE
        with lock:
            logs.append(log_entry)

        print(log_entry)

    except Exception as e:
        print("Error:", e)

mqtt_client = mqtt.Client()
mqtt_client.on_connect = on_connect
mqtt_client.on_message = on_message

def mqtt_thread():
    mqtt_client.connect(BROKER, 1883, 60)
    mqtt_client.loop_forever()

threading.Thread(target=mqtt_thread, daemon=True).start()

@app.route("/")
def index():
    return render_template("index.html")

@app.route("/logs")
def get_logs():
    with lock:
        return jsonify(list(logs))

@app.route("/send", methods=["POST"])
def send():
    data = request.json
    mqtt_client.publish(PUB_TOPIC, json.dumps(data))
    return jsonify({"status": "sent"})

if __name__ == "__main__":
    app.run(debug=True)