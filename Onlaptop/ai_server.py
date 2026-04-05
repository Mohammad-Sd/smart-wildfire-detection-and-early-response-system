#!/usr/bin/env python3
"""
AI SERVER – Laptop Side
Receives images from Raspberry Pi and returns FIRE probability

Model:
- MobileNet TFLite
- Single sigmoid output (scalar: 0.0 → 1.0)

Port:
- 5001
"""

# ================= IMPORTS =================
from flask import Flask, request, jsonify
import numpy as np
from PIL import Image
import tensorflow as tf
import os

# ================= CONFIG =================
MODEL_PATH = "fire_mobilenet.tflite"
IMAGE_SIZE = 224
PORT = 5001

# ================= APP =================
app = Flask(__name__)

# ================= LOAD MODEL =================
interpreter = tf.lite.Interpreter(model_path=MODEL_PATH)
interpreter.allocate_tensors()

input_details = interpreter.get_input_details()
output_details = interpreter.get_output_details()

print("[AI SERVER] Model loaded")
print(f"[AI SERVER] Input size: {IMAGE_SIZE} x {IMAGE_SIZE}")

# ================= HELPERS =================
def preprocess_image(image):
    """
    Prepare image for MobileNet:
    - Resize
    - Normalize
    - Add batch dimension
    """
    image = image.resize((IMAGE_SIZE, IMAGE_SIZE))
    image = np.array(image, dtype=np.float32) / 255.0
    image = np.expand_dims(image, axis=0)
    return image

# ================= ROUTES =================
@app.route("/predict", methods=["POST"])
def predict():
    """
    Receives image and returns fire probability
    """
    if "image" not in request.files:
        return jsonify({"error": "No image provided"}), 400

    try:
        # Load image
        image_file = request.files["image"]
        image = Image.open(image_file).convert("RGB")

        # Preprocess
        input_data = preprocess_image(image)

        # Run inference
        interpreter.set_tensor(input_details[0]["index"], input_data)
        interpreter.invoke()

        # Read output (SCALAR)
        output = interpreter.get_tensor(output_details[0]["index"])
        fire_prob = float(output.squeeze())  # ✅ FIXED HERE

        return jsonify({
            "fire_probability": round(fire_prob * 100, 2)
        })

    except Exception as e:
        print("[AI ERROR]", str(e))
        return jsonify({"error": str(e)}), 500


# ================= MAIN =================
if __name__ == "__main__":
    print(f"[AI SERVER] Running on port {PORT}")
    app.run(host="0.0.0.0", port=PORT)
