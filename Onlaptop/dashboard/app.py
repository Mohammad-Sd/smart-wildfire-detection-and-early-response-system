from flask import Flask, render_template, jsonify
import random
import time
from collections import deque

app = Flask(__name__)

# -------- SYSTEM STATE --------
alert_active = False
last_event = {}
alert_history = []
MAX_HISTORY = 10

# -------- GRAPH BUFFERS (LAST 30 POINTS) --------
MAX_POINTS = 30
temp_series = deque(maxlen=MAX_POINTS)
smoke_series = deque(maxlen=MAX_POINTS)
time_series = deque(maxlen=MAX_POINTS)

@app.route("/")
def index():
    return render_template("index.html")

@app.route("/data")
def data():
    global alert_active, last_event, alert_history

    # ---- Live sensor data (simulate; later from LoRa) ----
    temperature = round(random.uniform(25, 45), 1)
    humidity = round(random.uniform(20, 60), 1)
    smoke = random.randint(100, 700)
    soil = random.randint(10, 80)

    # ---- Push to graph buffers ----
    now = time.strftime("%H:%M:%S")
    temp_series.append(temperature)
    smoke_series.append(smoke)
    time_series.append(now)

    # ---- Simulated threshold (later from real logic) ----
    threshold = random.choice([True, False, False])

    if threshold and not alert_active:
        prob = round(random.uniform(0.2, 0.95), 2)

        # ---- Decision logic (as you requested) ----
        if prob > 0.65:
            status = "Fire Detected"
            level = "fire"
            image = "/static/sample_fire.jpg"
        elif 0.5 <= prob <= 0.6:
            status = "Uncertain"
            level = "warning"
            image = "/static/sample_fire.jpg"
        else:
            status = "No Fire"
            level = "safe"
            image = "/static/sample_nofire.jpg"

        # ---- Sensor snapshot at capture time ----
        last_event = {
            "status": status,
            "prob": prob,
            "level": level,
            "image": image,
            "time": now,
            "sensors": {
                "temperature": temperature,
                "humidity": humidity,
                "smoke": smoke,
                "soil": soil
            }
        }

        alert_history.insert(0, last_event)
        alert_history[:] = alert_history[:MAX_HISTORY]

        alert_active = True

    return jsonify({
        "live": {
            "temperature": temperature,
            "humidity": humidity,
            "smoke": smoke,
            "soil": soil
        },
        "event": last_event if alert_active else None,
        "history": alert_history,
        "graphs": {
            "time": list(time_series),
            "temperature": list(temp_series),
            "smoke": list(smoke_series)
        },
        "system": {
            "lora": "Connected",
            "camera": "Ready",
            "ai": "Running"
        }
    })

@app.route("/reset", methods=["POST"])
def reset():
    global alert_active
    alert_active = False
    return jsonify({"status": "reset"})

if __name__ == "__main__":
    app.run(debug=True)
