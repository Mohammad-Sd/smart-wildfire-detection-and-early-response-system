import tensorflow as tf
import cv2
import numpy as np

IMG_SIZE = 224

# Load TFLite model using TensorFlow
interpreter = tf.lite.Interpreter(model_path="fire_mobilenet.tflite")
interpreter.allocate_tensors()

input_details = interpreter.get_input_details()
output_details = interpreter.get_output_details()

# Load test image
img = cv2.imread("test.jpg")
img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
img = img / 255.0
img = np.expand_dims(img, axis=0).astype(np.float32)

# Run inference
interpreter.set_tensor(input_details[0]['index'], img)
interpreter.invoke()

prediction = interpreter.get_tensor(output_details[0]['index'])[0][0]

print("Fire probability:", prediction)

if prediction > 0.6:
    print("🔥 FIRE DETECTED")
else:
    print("✅ NO FIRE")
