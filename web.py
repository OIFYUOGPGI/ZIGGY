import json
import time
import serial

# Dictionary to hold the live counts of your cart items
cart = {"Chips": 0, "Chocolate": 0, "Juice": 0, "Gum": 0, "Croissant": 0}

FILE_PATH = "/var/www/html/cart.json"


def save_cart_to_json():
    """Saves the current cart state to the JSON file on the web server directory."""
    try:
        with open(FILE_PATH, "w") as file:
            json.dump(cart, file, indent=4)
        print(f"[JSON] File {FILE_PATH} updated successfully.")
    except PermissionError:
        print(f"[ERROR] Permission denied when writing to {FILE_PATH}!")
        print("Tip: Run this script with administrator privileges: sudo python3 script.py")
    except Exception as e:
        print(f"[ERROR] Unexpected error while saving JSON: {e}")


def display_inventory():
    """Prints a clean visual summary of the cart in the terminal."""
    print("\n==============================")
    print("      CURRENT CART ITEMS      ")
    print("==============================")
    for item, count in cart.items():
        print(f" {item:<15} : {count}")
    print("==============================\n")


if __name__ == "__main__":
    # Initialize serial connection (change port to '/dev/ttyUSB0' if needed)
    try:
        ser = serial.Serial("/dev/ttyACM0", 9600, timeout=1.0)
        ser.reset_input_buffer()
    except Exception as e:
        print(f"[SERIAL ERROR] Could not connect to Arduino: {e}")
        exit()

    print("Raspberry Pi Inventory Tracker Started...")
    
    # Initialize JSON file with all zeros on startup
    save_cart_to_json()
    display_inventory()

    try:
        while True:
            if ser.in_waiting > 0:
                # Read incoming serial data line and strip formatting characters
                line = ser.readline().decode("utf-8").strip()

                # Process item addition
                if line.startswith("ADD:"):
                    item_name = line.split(":", 1)[1]
                    if item_name in cart:
                        cart[item_name] += 1
                        print(f"[+] Added 1 {item_name}")
                        save_cart_to_json()
                        display_inventory()

                # Process item removal
                elif line.startswith("REMOVE:"):
                    item_name = line.split(":", 1)[1]
                    if item_name in cart and cart[item_name] > 0:
                        cart[item_name] -= 1
                        print(f"[-] Removed 1 {item_name}")
                        save_cart_to_json()
                        display_inventory()

                # Process a full system reset from the physical button
                elif "System Reset Successfully." in line:
                    print("[!] System Reset Triggered. Clearing cart values...")
                    for item in cart:
                        cart[item] = 0
                    save_cart_to_json()
                    display_inventory()

                # Handle other logs (such as unknown RFID tags or printable receipts)
                elif line:
                    print(f"[Arduino log]: {line}")

            time.sleep(0.01)  # Micro-delay to manage CPU load safely

    except KeyboardInterrupt:
        print("\nStopping tracker script...")
        ser.close()
