#!/usr/bin/env python3
"""
LoRa Receiver + Camera + AI + Dashboard
PURE MANUAL CONTROL VERSION

Behavior:
- Send ACK on ALERT
- Send CONTINUE ONLY when dashboard button is pressed
- NEVER send FIRE_CONFIRMED
"""

# ================= PATH FIX =================
import sys
import os
BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.append(BASE_DIR)

# ================= IMPORTS =================
import serial
import time
import threading
import subprocess
import json
from datetime import datetime
from gpiozero import LED, Buzzer

# ================= AI =================
from ai.infer import run_inference

# ================= PATHS =================
IMAGE_PATH = os.path.join(BASE_DIR, "dashboard/static/images/captured.jpg")
ALERT_JSON = os.path.join(BASE_DIR, "dashboard/alert.json")
CMD_FILE   = os.path.join(BASE_DIR, "dashboard/command.txt")

# ================= GPIO =================
red_led = LED(17)
green_led = LED(27)
buzzer = Buzzer(22)

green_led.on()
red_led.off()
buzzer.off()

# ================= LORA =================
LORA_PORT = "/dev/ttyAMA0"
LORA_BAUD = 9600

# ================= CAMERA =================
def capture_image():
    subprocess.run(
        ["rpicam-still", "-o", IMAGE_PATH, "--nopreview", "--rotation", "180"],
        check=True
    )
    print("[CAMERA] Image captured")

# ================= RECEIVER =================
class LoRaReceiver:
    def __init__(self):
        self.ser = serial.Serial(LORA_PORT, LORA_BAUD, timeout=0.2)
        time.sleep(1)
        self.ser.reset_input_buffer()
        self.running = True
        print("=== LoRa Receiver READY ===")

    def send_lora(self, msg):
        self.ser.write(f"{msg}\n".encode())
        print("[LoRa TX] <<<", msg)

    def handle_alert(self, trigger, value):
        """
        ALERT handling:
        - Capture image
        - Run AI (display only)
        - Update dashboard
        - Send ACK ONLY
        """
        print("[ALERT] Triggered:", trigger, value)

        # Camera (safe: on-demand only)
        capture_image()

        # AI (informational only)
        print("[AI] Running inference...")
        prob = run_inference(IMAGE_PATH)
        decision = "FIRE" if prob >= 0.65 else "NO_FIRE"

        # Update dashboard
        data = {
            "active": True,
            "trigger": trigger,
            "value": value,
            "probability": round(prob * 100, 2),
            "decision": decision,
            "time": datetime.now().strftime("%Y-%m-%d %H:%M:%S")
        }

        with open(ALERT_JSON, "w") as f:
            json.dump(data, f, indent=2)

        # Indicators
        red_led.on()
        green_led.off()
        buzzer.beep(0.4, 0.2, n=5, background=True)

        # ✅ ONLY MESSAGE SENT HERE
        self.send_lora("ACK")

    def check_dashboard_command(self):
        """
        Dashboard control:
        - Send CONTINUE only when button is pressed
        """
        if not os.path.exists(CMD_FILE):
            return

        with open(CMD_FILE, "r") as f:
            cmd = f.read().strip()

        if cmd == "CONTINUE":
            self.send_lora("CONTINUE")

            # Reset indicators
            green_led.on()
            red_led.off()
            buzzer.off()

            with open(ALERT_JSON, "w") as f:
                json.dump({"active": False}, f)

            # Clear command
            open(CMD_FILE, "w").close()

    def listen(self):
        print("Listening for LoRa alerts...\n")

        while self.running:
            if self.ser.in_waiting:
                msg = self.ser.readline().decode(errors="ignore").strip()

                if msg.startswith("ALERT:"):
                    try:
                        _, trigger, value = msg.split(":")
                    except ValueError:
                        trigger, value = "UNKNOWN", "--"

                    self.handle_alert(trigger, value)

            self.check_dashboard_command()
            time.sleep(0.1)

    def start(self):
        threading.Thread(target=self.listen, daemon=True).start()
        try:
            while True:
                time.sleep(1)
        except KeyboardInterrupt:
            self.running = False
            self.ser.close()
            print("\nReceiver stopped cleanly.")

# ================= MAIN =================
if __name__ == "__main__":
    LoRaReceiver().start()

