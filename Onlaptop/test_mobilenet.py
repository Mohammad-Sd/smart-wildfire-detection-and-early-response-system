import tensorflow as tf
import cv2
import numpy as np

IMG_SIZE = 224

# Load MobileNet model
model = tf.keras.models.load_model("fire_mobilenet.h5")

# Load test image
img = cv2.imread("test.jpg")
img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
img = img / 255.0
img = np.expand_dims(img, axis=0)

# Predict
prediction = model.predict(img)[0][0]

print("Fire probability:", prediction)

if prediction > 0.6:
    print("🔥 FIRE DETECTED")
else:
    print("✅ NO FIRE")
