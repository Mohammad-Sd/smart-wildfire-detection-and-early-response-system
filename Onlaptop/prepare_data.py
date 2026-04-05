import cv2
import os
import numpy as np

IMG_SIZE = 224

data = []
labels = []

# Fire images → label 1
for img_name in os.listdir("dataset/fire"):
    img_path = os.path.join("dataset/fire", img_name)
    img = cv2.imread(img_path)
    if img is not None:
        img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
        img = img / 255.0
        data.append(img)
        labels.append(1)

# No-fire images → label 0
for img_name in os.listdir("dataset/no_fire"):
    img_path = os.path.join("dataset/no_fire", img_name)
    img = cv2.imread(img_path)
    if img is not None:
        img = cv2.resize(img, (IMG_SIZE, IMG_SIZE))
        img = img / 255.0
        data.append(img)
        labels.append(0)

data = np.array(data)
labels = np.array(labels)

print("Total images:", len(data))
print("Data shape:", data.shape)
print("Labels shape:", labels.shape)
