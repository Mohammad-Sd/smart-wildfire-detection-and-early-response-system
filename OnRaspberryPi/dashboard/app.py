from flask import Flask, render_template, jsonify, request
import json
import os

app = Flask(__name__)

# ================= PATHS =================
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
ALERT_JSON = os.path.join(BASE_DIR, "alert.json")
CMD_FILE = os.path.join(BASE_DIR, "command.txt")

# ================= ROUTES =================
@app.route("/")
def index():
    return render_template("index.html")

@app.route("/status")
def status():
    try:
        with open(ALERT_JSON, "r") as f:
            return jsonify(json.load(f))
    except Exception:
        return jsonify({"active": False})

@app.route("/command", methods=["POST"])
def command():
    data = request.get_json(force=True)
    cmd = data.get("cmd", "").strip()

    # Allow only valid commands
    if cmd not in ("CONTINUE", "FIRE_CONFIRMED", "SAFE"):
        return jsonify({"status": "invalid command"}), 400

    # Write command for receiver to send via LoRa
    with open(CMD_FILE, "w") as f:
        f.write(cmd)

    # Reset dashboard on continue / safe
    if cmd in ("CONTINUE", "SAFE"):
        with open(ALERT_JSON, "w") as f:
            json.dump({"active": False}, f)

    return jsonify({"status": "ok", "cmd": cmd})

# ================= MAIN =================
if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000, debug=False)
