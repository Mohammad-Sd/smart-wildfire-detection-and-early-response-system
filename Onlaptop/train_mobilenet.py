import tensorflow as tf
import numpy as np
import cv2
import os
from tensorflow.keras.applications import MobileNetV2
from tensorflow.keras.layers import GlobalAveragePooling2D, Dense
from tensorflow.keras.models import Model

IMG_SIZE = 224

data = []
labels = []

# Load fire images (label = 1)
for img_name in os.listdir("dataset/fire"):
    img = cv2.imread(os.path.join("dataset/fire", img_name))
    if img is not None:
        img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
        data.append(img)
        labels.append(1)

# Load no-fire images (label = 0)
for img_name in os.listdir("dataset/no_fire"):
    img = cv2.imread(os.path.join("dataset/no_fire", img_name))
    if img is not None:
        img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
        data.append(img)
        labels.append(0)

X = np.array(data) / 255.0
y = np.array(labels)

# Shuffle data (VERY IMPORTANT)
idx = np.random.permutation(len(X))
X = X[idx]
y = y[idx]

print("Training samples:", X.shape)

# Load MobileNetV2 base model
base_model = MobileNetV2(
    weights="imagenet",
    include_top=False,
    input_shape=(IMG_SIZE, IMG_SIZE, 3)
)

base_model.trainable = False  # freeze base layers

# Add classification head
x = base_model.output
x = GlobalAveragePooling2D()(x)
x = Dense(64, activation="relu")(x)
output = Dense(1, activation="sigmoid")(x)

model = Model(inputs=base_model.input, outputs=output)

model.compile(
    optimizer="adam",
    loss="binary_crossentropy",
    metrics=["accuracy"]
)

model.summary()

# Train
model.fit(X, y, epochs=10, batch_size=4)

# Save model
model.save("fire_mobilenet.h5")
print("Model saved as fire_mobilenet.h5")

