#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN         9
#define SS_1_PIN        10
#define SS_2_PIN        8
#define BUZZER_PIN      7
#define BUTTON_PIN      2
#define NR_OF_READERS   2

struct Item {
  String id;
  String name;
  float price;
};

// --- DATABASE ---
Item database[] = {
  {"042B7547B92A81", "Chips",      5.00},
  {"04527947B92A81", "Chocolate", 8.00},
  {"048F7F47B92A81", "Juice",     4.50},
  {"04398547B92A81", "Gum",       2.50},
  {"04DDAB47B92A81", "Croissant", 9.50}
};

const int dbSize = 5;

#define MAX_HISTORY 20

Item history[MAX_HISTORY];

int idCount = 0;
float totalSum = 0.0;

byte ssPins[] = {SS_1_PIN, SS_2_PIN};
MFRC522 mfrc522[NR_OF_READERS];

// Watchdog timer
unsigned long lastSuccessfulScan = 0;
const unsigned long REINIT_TIMEOUT = 10000;

// Scan cooldown protection
String lastUID = "";
unsigned long lastScanTime = 0;
const unsigned long SCAN_COOLDOWN = 1500;

void setup() {
  Serial.begin(9600);
  SPI.begin();

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Initialize RFID readers
  for (uint8_t i = 0; i < NR_OF_READERS; i++) {
    mfrc522[i].PCD_Init(ssPins[i], RST_PIN);
  }

  Serial.println("Ready to Scan");

  lastSuccessfulScan = millis();
}

void loop() {

  // =========================
  // RESET BUTTON
  // =========================
  if (digitalRead(BUTTON_PIN) == LOW) {
    resetSystem();
    delay(500);
  }

  // =========================
  // PRINT RECEIPT
  // =========================
  if (Serial.available() > 0) {
    if (toupper(Serial.read()) == 'Q') {
      printFinalReceipt();
    }
  }

  // =========================
  // RFID SCANNING
  // =========================
  for (uint8_t i = 0; i < NR_OF_READERS; i++) {

    // Disable other antennas
    for (uint8_t j = 0; j < NR_OF_READERS; j++) {
      if (j != i) {
        mfrc522[j].PCD_AntennaOff();
      }
    }

    mfrc522[i].PCD_AntennaOn();

    // Detect card
    if (!mfrc522[i].PICC_IsNewCardPresent()) {
      continue;
    }

    // Read card
    if (!mfrc522[i].PICC_ReadCardSerial()) {

      // Recover reader if failed
      mfrc522[i].PCD_Init(ssPins[i], RST_PIN);
      continue;
    }

    lastSuccessfulScan = millis();

    // Build UID string
    String currentID = "";

    for (byte b = 0; b < mfrc522[i].uid.size; b++) {

      if (mfrc522[i].uid.uidByte[b] < 0x10) {
        currentID += "0";
      }

      currentID += String(mfrc522[i].uid.uidByte[b], HEX);
    }

    currentID.toUpperCase();

    // Cooldown protection
    if (currentID == lastUID &&
        millis() - lastScanTime < SCAN_COOLDOWN) {

      mfrc522[i].PICC_HaltA();
      mfrc522[i].PCD_StopCrypto1();
      continue;
    }

    lastUID = currentID;
    lastScanTime = millis();

    processScan(currentID);

    // Clean shutdown
    mfrc522[i].PICC_HaltA();
    mfrc522[i].PCD_StopCrypto1();

    delay(50);
  }

  // =========================
  // WATCHDOG REINIT
  // =========================
  if (millis() - lastSuccessfulScan > REINIT_TIMEOUT) {

    for (uint8_t i = 0; i < NR_OF_READERS; i++) {
      mfrc522[i].PCD_Init(ssPins[i], RST_PIN);
    }

    lastSuccessfulScan = millis();
  }
}

// ======================================
// REMOVE ITEM FROM HISTORY
// ======================================
bool removeItemFromHistory(String itemName, float itemPrice) {

  for (int i = idCount - 1; i >= 0; i--) {

    if (history[i].name == itemName &&
        history[i].price == itemPrice) {

      for (int j = i; j < idCount - 1; j++) {
        history[j] = history[j + 1];
      }

      idCount--;
      return true;
    }
  }

  return false;
}

// ======================================
// PROCESS RFID SCAN
// ======================================
void processScan(String uid) {

  String name = "Unknown";
  float price = 0;
  bool found = false;

  // Search database
  for (int i = 0; i < dbSize; i++) {

    if (database[i].id == uid) {

      name = database[i].name;
      price = database[i].price;
      found = true;
      break;
    }
  }
  // =========================
  // REMOVE ITEM
  // =========================
  if (found && removeItemFromHistory(name, price)) {

    totalSum -= price;

    Serial.println("REMOVE:" + name);

    // Double beep
    tone(BUZZER_PIN, 2000, 100);
    delay(150);
    tone(BUZZER_PIN, 2000, 100);

    Serial.print("Removed: ");
    Serial.println(name);

    Serial.print("Total: $");
    Serial.println(totalSum, 2);

    return;
  }

  // =========================
  // ADD ITEM
  // =========================
  if (found) {

    totalSum += price;

    if (idCount < MAX_HISTORY) {
      history[idCount++] = {uid, name, price};
    }

    Serial.println("ADD:" + name);

    // Success beep
    tone(BUZZER_PIN, 2500, 200);

    Serial.print("Added: ");
    Serial.println(name);

    Serial.print("Price: $");
    Serial.println(price, 2);

    Serial.print("Total: $");
    Serial.println(totalSum, 2);

  } else {

    // Unknown tag
    tone(BUZZER_PIN, 500, 400);

    Serial.print("Unknown Tag: ");
    Serial.println(uid);
  }
}

// ======================================
// PRINT RECEIPT
// ======================================
void printFinalReceipt() {

  Serial.println();
  Serial.println("======= RECEIPT =======");

  for (int i = 0; i < idCount; i++) {

    Serial.print(history[i].name);
    Serial.print("   $");
    Serial.println(history[i].price, 2);
  }

  Serial.println("-----------------------");

  Serial.print("TOTAL: $");
  Serial.println(totalSum, 2);

  Serial.println("=======================");
  Serial.println();
}

// ======================================
// RESET SYSTEM
// ======================================
void resetSystem() {

  totalSum = 0;
  idCount = 0;

  // Reset sound
  tone(BUZZER_PIN, 1500, 100);
  delay(150);
  tone(BUZZER_PIN, 1500, 100);

  Serial.println("System Reset Successfully.");
  Serial.println("Total Reset -> $0.00");

  lastSuccessfulScan = millis();
}
  
