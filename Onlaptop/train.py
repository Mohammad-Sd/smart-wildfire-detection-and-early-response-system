import tensorflow as tf
import numpy as np
import cv2
import os

IMG_SIZE = 224

data = []
labels = []

# Load fire images
for img_name in os.listdir("dataset/fire"):
    img = cv2.imread(os.path.join("dataset/fire", img_name))
    if img is not None:
        img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
        img = img / 255.0
        data.append(img)
        labels.append(1)

# Load no-fire images
for img_name in os.listdir("dataset/no_fire"):
    img = cv2.imread(os.path.join("dataset/no_fire", img_name))
    if img is not None:
        img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
        img = img / 255.0
        data.append(img)
        labels.append(0)

X = np.array(data)
y = np.array(labels)

print("Training samples:", X.shape)

# Build model
model = tf.keras.Sequential([
    tf.keras.layers.Input(shape=(IMG_SIZE, IMG_SIZE, 3)),
    tf.keras.layers.Conv2D(16, (3,3), activation='relu'),
    tf.keras.layers.MaxPooling2D(),
    tf.keras.layers.Conv2D(32, (3,3), activation='relu'),
    tf.keras.layers.MaxPooling2D(),
    tf.keras.layers.Flatten(),
    tf.keras.layers.Dense(64, activation='relu'),
    tf.keras.layers.Dense(1, activation='sigmoid')
])

model.compile(
    optimizer='adam',
    loss='binary_crossentropy',
    metrics=['accuracy']
)

# Train (light training)
model.fit(X, y, epochs=5, batch_size=4)

# Save model
model.save("fire_model.h5")
print("Model saved as fire_model.h5")

