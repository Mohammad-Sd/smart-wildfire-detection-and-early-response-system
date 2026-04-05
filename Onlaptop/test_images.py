import cv2
import os

fire_path = "dataset/fire"
nofire_path = "dataset/no_fire"

fire_images = os.listdir(fire_path)
nofire_images = os.listdir(nofire_path)

print("Fire images:", fire_images[:5])
print("No-fire images:", nofire_images[:5])

# Load and show one fire image
img = cv2.imread(os.path.join(fire_path, fire_images[0]))
img = cv2.resize(img, (400, 400))

cv2.imshow("Fire Image", img)
cv2.waitKey(0)
cv2.destroyAllWindows()
