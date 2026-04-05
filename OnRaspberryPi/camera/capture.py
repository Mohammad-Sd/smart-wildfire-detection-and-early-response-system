import os
import time
from utils.config import IMAGE_PATH

def capture_image():
    os.system(f"libcamera-still -o {IMAGE_PATH} -n --timeout 1")
    time.sleep(1)
    return IMAGE_PATH
