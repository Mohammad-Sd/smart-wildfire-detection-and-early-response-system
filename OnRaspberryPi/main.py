from receiver.lora_receiver import read_lora
from camera.capture import capture_image
from utils.filters import moving_average
from utils.config import *
from ai.infer import run_inference
from dashboard.app import update_data, update_decision
import time

while True:
    data = read_lora()
    if not data:
        time.sleep(1)
        continue

    smoke = moving_average("smoke", data["smoke"])
    temp = moving_average("temp", data["temp"])
    flame = data["flame"]

    danger = smoke > SMOKE_TH or temp > TEMP_TH or flame == FLAME_TH

    update_data(data)

    if danger:
        image = capture_image()
        probs = run_inference(image)

        decision = "No Fire"
        if probs["fire"] >= FIRE_TH:
            decision = "Fire Detected"
        elif probs["fire"] >= UNCERTAIN_TH:
            decision = "Uncertain"

        update_decision({
            "decision": decision,
            "fire_prob": round(probs["fire"], 2)
        })

    time.sleep(2)
