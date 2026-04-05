import tensorflow as tf

# Load trained MobileNet model
model = tf.keras.models.load_model("fire_mobilenet.h5")

# Convert to TensorFlow Lite
converter = tf.lite.TFLiteConverter.from_keras_model(model)
tflite_model = converter.convert()

# Save .tflite file
with open("fire_mobilenet.tflite", "wb") as f:
    f.write(tflite_model)

print("Model converted and saved as fire_mobilenet.tflite")
