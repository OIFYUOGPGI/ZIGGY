import cv2
import numpy as np
import math
import serial
import time
import glob
from pupil_apriltags import Detector
from picamera2 import Picamera2

# --- CONFIGURATION ---
TAG_SIZE = 0.095
FOCAL_LENGTH = 400
CENTER_X, CENTER_Y = 320, 240
BAUD_RATE = 115200

# --- AUTO-DETECT ARDUINO PORT ---
def find_arduino_port():
    ports = glob.glob('/dev/ttyUSB*') + glob.glob('/dev/ttyACM*')
    return ports[0] if ports else None

arduino = None
arduino_port = find_arduino_port()
if arduino_port:
    try:
        arduino = serial.Serial(port=arduino_port, baudrate=BAUD_RATE, timeout=0.01)
        time.sleep(2)
        print(f"Connected to Arduino on {arduino_port} ✅")
    except Exception as e:
        print(f"Arduino found on {arduino_port} but failed to open: {e}")
        arduino = None
else:
    print("Arduino NOT found! Check USB connection.")
    arduino = None

# --- SMART TRACKING VARIABLES ---
last_tag_time = 0
search_timeout = 0.5
last_cmd = 'S'
smoothed_dist = 0.5
TRACKING_THRESHOLD = 12

state_color_table = {
    "FORWARD":    (0, 255, 0),       # Green
    "BACKWARD":   (0, 0, 255),       # Red
    "TURN RIGHT": (0, 165, 255),     # Orange
    "TURN LEFT":  (255, 0, 0),       # Blue
    "STATIONARY": (255, 255, 0),     # Cyan
    "SEARCHING":  (0, 0, 255),       # Red
}

cmd_label_map = {
    'R': ("FORWARD",    state_color_table["FORWARD"]),
    'L': ("BACKWARD",   state_color_table["BACKWARD"]),
    'F': ("TURN RIGHT", state_color_table["TURN RIGHT"]),
    'B': ("TURN LEFT",  state_color_table["TURN LEFT"]),
    'S': ("STATIONARY", state_color_table["STATIONARY"])
}

# --- INITIALIZE CAMERA ---
print("Configuring Camera...")
picam2 = Picamera2()
config = picam2.create_preview_configuration(main={"size": (640, 480), "format": "BGR888"})
picam2.configure(config)
picam2.set_controls({"ExposureTime": 10000, "FrameRate": 30})
picam2.start()

# --- APRILTAG DETECTOR ---
detector = Detector(families='tag36h11', nthreads=4, quad_decimate=1.5, decode_sharpening=0.25)

def send_cmd(cmd):
    if arduino and arduino.is_open:
        try:
            arduino.write(bytes(cmd, 'utf-8'))
        except Exception as e:
            print(f"Serial write error: {e}")

print("System Ready. Tracking starts now...")

try:
    while True:
        frame = picam2.capture_array()
        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
        results = detector.detect(gray)
        now = time.time()

        # Draw crosshair for center
        cv2.line(frame, (CENTER_X - 20, CENTER_Y), (CENTER_X + 20, CENTER_Y), (255, 255, 255), 1)
        cv2.line(frame, (CENTER_X, CENTER_Y - 20), (CENTER_X, CENTER_Y + 20), (255, 255, 255), 1)

        if results:
            tag = results[0]
            last_tag_time = now

            corners = tag.corners.astype(int)
            px_width = np.linalg.norm(corners[0] - corners[1])
            raw_dist = (TAG_SIZE * FOCAL_LENGTH) / px_width

            smoothed_dist = (smoothed_dist * 0.6) + (raw_dist * 0.4)

            cx = int(tag.center[0])
            cy = int(tag.center[1])
            angle_x = math.degrees(math.atan2(cx - CENTER_X, FOCAL_LENGTH))

            # --- MOTION LOGIC AND COLOR LABELS ---
            if abs(angle_x) > TRACKING_THRESHOLD:
                if angle_x > 0:
                    current_cmd, state_label, color = 'F', "TURN RIGHT", state_color_table["TURN RIGHT"]
                else:
                    current_cmd, state_label, color = 'B', "TURN LEFT", state_color_table["TURN LEFT"]
            elif smoothed_dist > 0.65:
                current_cmd, state_label, color = 'R', "FORWARD", state_color_table["FORWARD"]
            elif smoothed_dist < 0.35:
                current_cmd, state_label, color = 'L', "BACKWARD", state_color_table["BACKWARD"]
            else:
                current_cmd, state_label, color = 'S', "STATIONARY", state_color_table["STATIONARY"]

            last_cmd = current_cmd
            send_cmd(current_cmd)
            print(f"ID: {tag.tag_id} | Dist: {smoothed_dist:.2f}m | Angle: {angle_x:.1f} | CMD: {state_label}")

            # --- DRAWING ---
            cv2.polylines(frame, [corners], True, color, 3)
            cv2.putText(frame, f"ID:{tag.tag_id} {smoothed_dist:.2f}m",
                        (cx - 35, cy - 42), cv2.FONT_HERSHEY_SIMPLEX,
                        0.5, (255, 255, 255), 1)
            cv2.rectangle(frame, (10, 10), (320, 110), (50, 50, 50), -1)
            cv2.putText(frame, f"STATE: {state_label}", (20, 40),
                        cv2.FONT_HERSHEY_SIMPLEX, 1.2, color, 2)
            cv2.putText(frame, f"DIST:  {smoothed_dist*100:.1f} cm", (20, 90),
                        cv2.FONT_HERSHEY_SIMPLEX, 1, (255, 255, 255), 1)
        else:
            # --- LOSS OF TRACKING, SEARCH MODE ---
            if now - last_tag_time < search_timeout:
                send_cmd(last_cmd)
                print(f"Lost tag! Retrying last move: {last_cmd}")
                state_label = cmd_label_map.get(last_cmd, ("STATIONARY", state_color_table["STATIONARY"]))[0]
                color = cmd_label_map.get(last_cmd, ("STATIONARY", state_color_table["STATIONARY"]))[1]
            else:
                send_cmd('S')
                print("Searching for Tag...")
                state_label = "SEARCHING"
                color = state_color_table["SEARCHING"]

            cv2.rectangle(frame, (10, 10), (320, 80), (50, 50, 50), -1)
            cv2.putText(frame, f"STATE: {state_label}", (20, 40),
                        cv2.FONT_HERSHEY_SIMPLEX, 1.2, color, 2)

        cv2.imshow("AprilTag Smooth Control", frame)
        if cv2.waitKey(1) & 0xFF == ord('q'):
            break

except KeyboardInterrupt:
    print("User stopped script")
finally:
    send_cmd('S')
    picam2.stop()
    if arduino and arduino.is_open:
        arduino.close()
    cv2.destroyAllWindows()
    print("Program terminated.")