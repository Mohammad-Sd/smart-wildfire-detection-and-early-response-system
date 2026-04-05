"""
AI CLIENT - Raspberry Pi Side

Purpose:
- Send captured image to Laptop AI Server
- Receive fire probability
- No TensorFlow on Raspberry Pi
"""

import requests
import os

# ================= CONFIG =================
AI_SERVER_IP = "192.168.10.240"   # Change if laptop IP changes
AI_SERVER_PORT = 5001

AI_ENDPOINT = "http://" + AI_SERVER_IP + ":" + str(AI_SERVER_PORT) + "/predict"

# ================= MAIN FUNCTION =================
def run_inference(image_path):
    """
    Sends image to laptop AI server and returns fire probability (0.0 to 1.0)
    """

    if not os.path.exists(image_path):
        print("[AI CLIENT] Image not found:", image_path)
        return 0.0

    try:
        with open(image_path, "rb") as img:
            files = {"image": img}
            response = requests.post(AI_ENDPOINT, files=files, timeout=10)

        if response.status_code != 200:
            print("[AI CLIENT] Server error:", response.text)
            return 0.0

        data = response.json()
        fire_prob_percent = float(data.get("fire_probability", 0.0))
        fire_prob = fire_prob_percent / 100.0

        print("[AI CLIENT] Fire Probability:", fire_prob)
        return fire_prob

    except Exception as e:
        print("[AI CLIENT ERROR]", str(e))
        return 0.0
