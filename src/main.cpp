// Internet of Things 1 (243-3E5-DW)
// PBL - Smart Study Room Station
// Made by James Hamdi & Desire Gonyora
// December 3rd 2026

// Libraries
#include <Adafruit_GFX.h> // Graphics Library
#include <Adafruit_BMP280.h> // Sensor Library
#include <Adafruit_Sensor.h> // Sensor Library
#include <Adafruit_SSD1306.h> // OLED Display Library
#include <Arduino.h> // Arduino Library
#include <ArduinoJson.h> // Json Library
#include <BLE_UART.h> // Bluetooth Library
#include <MFRC522.h> // RFID Library
#include <SD.h> // SD Card Library
#include <SPI.h> // SPI Library
#include <WebServer.h> // WebServer Library
#include <WiFi.h> // WiFi Library
#include <Wire.h> // I2C Library

// Pin Numbers
#define GREEN_LED 33 // RFID Check-In
#define RED_LED 4 // RFID Check-In
#define RFID_RST 5 // RFID Check-In
#define RFID_SS 15 // RFID Check-In
#define SPI_SCK 18 // RFID Check-In, Data Logging
#define SPI_MISO 19 // RFID Check-In, Data Logging
#define SPI_MOSI 23 // RFID Check-In, Data Logging
#define SD_CS 13 // Data Logging
#define FAN_LED  25
#define POT_PIN 34
#define OLED_CS 14
#define OLED_DC 27
#define OLED_RES 17
#define BMP_SDA 21
#define BMP_SCL 22
#define HELP_BUTTON 32

// Global Variables
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// ------------------------------- Data Logging (Done by James, 1/3) -------------------------------
// [1] D. Saju, “Lab #5: SPI & SD Card” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [2] D. Saju, “Lab #10: Event-Driven Programming” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [3] https://www.geeksforgeeks.org/cpp/passing-a-function-as-a-parameter-in-cpp/
File dataFile; // Create file object

// onEvent writes to the SD Card depending on the event
void onEvent(const char* eventName, const char* logMessage) {
  unsigned long timeSeconds = millis() / 1000;
  dataFile = SD.open("/log.csv", FILE_APPEND);
  if(dataFile) {
    dataFile.print(timeSeconds);
    dataFile.print(",");
    dataFile.println(eventName);
    dataFile.close();
    Serial.println(logMessage);
  }
  else {
    Serial.println("Error Opening File");
  }
}

// ------------------------------- RFID Check-In (Done by James, 2/3) -------------------------------
// [4] D. Saju, “Lab #9: MFRC522” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [5] https://docs.arduino.cc/built-in-examples/digital/BlinkWithoutDelay/ 
MFRC522 rfid(RFID_SS, RFID_RST); // Create MFRC22 object
String lastUID = ""; // Store last scanned UID
unsigned long lastScanTime = 0;  // Store last scan time
String authorizedUIDs[] = {"D0 A3 F5 5F"}; // Store authorized UIDs
int numAuthorized = 1; // Number of authorized UIDs
bool roomOccupied = false; // Track room status
bool flashRedLED = false; // Track red LED flashing
int ledState = LOW; // Variable to make the red LED flash
const long interval = 200; // Blinking interval in ms
unsigned long previousMillis = 0; // Store last LED update

// getUID() turns the card's UID bytes into text
String getUID() {
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) { // Loop through every byte of the UID array
    if (rfid.uid.uidByte[i] < 0x10) { // Check if byte value is less than 16 (0x10)
      uid = uid + "0"; // If so, append 0 for formatting (xx)
    }
    uid = uid + String(rfid.uid.uidByte[i], HEX); // Convert to hex
    if (i < rfid.uid.size - 1) { // Check if the byte is not the last in the sequence
      uid = uid + " "; // If so, append a space for formatting (xx xx xx xx)
    }
  }
  uid.toUpperCase();
  return uid;
}

// isAuthorized() checks if the card's UID is in the authorizedUIDs array
bool isAuthorized(String uid) { 
  for (int i = 0; i < numAuthorized; i++) { 
    if (uid == authorizedUIDs[i]) {
      return true; 
    } 
  } 
  return false; 
} 

// allIndicatorsOff() turns off all the LED indicators
void allIndicatorsOff() { 
  digitalWrite(GREEN_LED, LOW); 
  digitalWrite(RED_LED, LOW);
  flashRedLED = false;
} 

// onAccessGranted() is called when a valid card is detected
void onAccessGranted() {
  allIndicatorsOff();
  roomOccupied = !roomOccupied;
  if (roomOccupied == true) {       // Runs if the room is occupied
    digitalWrite(GREEN_LED, HIGH); 
    onEvent("Check-In", "Check-In Logged");
    Serial.println("OCCUPIED"); 
  } 
  else {                            // Runs if the room is free
    onEvent("Check-Out", "Check-Out Logged");
    Serial.println("FREE");
  }
}

// onAccessDenied() is called when an invalid card is detected
void onAccessDenied() { 
  Serial.println("ACCESS DENIED"); 
  allIndicatorsOff(); 
  flashRedLED = true;
}

// onCardScanned() is called when a card is scanned
void onCardScanned(String uid) { 
  if (uid == lastUID && millis() - lastScanTime < 2000) { 
    Serial.println("Repeat ignored"); 
    return; 
  } 
  lastUID = uid; 
  lastScanTime = millis(); 
  Serial.print("Card UID: "); 
  Serial.println(uid); 
    if (isAuthorized(uid) == true) { 
      onAccessGranted(); 
    } 
    else { 
      onAccessDenied(); 
  }
}

// Sensing & Display (Done by Desire, 1/3)

// Fan Control (Done by Desire, 2/3)

// Event and Status Byte (Done by Desire, 3/3)

// ------------------------------- Staff Data Page (Done by James, 3/3) -------------------------------
// [9] D. Saju, "Lab #7: ESP32 Wi-Fi Access Points and Web Servers" 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [10] D. Saju, "Lab #11: Arrays, Loops and JSON" 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [11] https://randomnerdtutorials.com/esp32-http-get-post-arduino/ 
const char* ssid = "StudyRoom01"; // Wi-Fi access point SSID
const char* password = "12345678"; // Wi-Fi access point password
WebServer server(80); // Create web server

// dataPage() serves a JSON document
void dataPage() {
  JsonDocument doc; // Create JSON document
  doc["roomOccupied"] = roomOccupied; // Add room status
  // doc["averageTemperature"] = averageTemperature; // Add average temperature
  // doc["fanLevel"] = fanLevel; // Add fan level
  // doc["statusByte"] = statusByte; // Add status byte

  String json; // Create JSON string
  serializeJson(doc, json); // Serialize JSON document
  server.send(200, "application/json", json); // Send JSON
}

// ------------------------------- Staff Message over BLE (Done by Desire) -------------------------------

void setup() {
  // Standard Setup
  Serial.begin(115200);
  Serial.println("Program Started");
  SPI.begin();

  // Pin Setup
  pinMode(GREEN_LED, OUTPUT); // RFID Check-In
  pinMode(RED_LED, OUTPUT); // RFID Check-In

  // Data Logging Setup
  // [12] https://esp32io.com/tutorials/esp32-sd-card
  Serial.println("Initializing SD Card...");
  if(SD.begin(SD_CS)) { 
    Serial.println("SD Card Found"); 
  } 
  else { 
    Serial.println("SD Card Not Found"); 
  }
  if (SD.exists("/log.csv")) {
    Serial.println("File Already Exists");
  }
  else {
    Serial.println("Creating File...");
    dataFile = SD.open("/log.csv", FILE_WRITE);
    if(dataFile) {
      dataFile.println("Time, Event");
      dataFile.close();
      Serial.println("CSV Header Written");
    }
    else {
      Serial.println("Failed To Create File");
    }
  }

  // Wi-Fi Setup
  WiFi.softAP(ssid, password);
  Serial.print("IP Address: ");
  Serial.println( WiFi.softAPIP());

  // Server Setup
  server.begin();
  Serial.println("Web Server Started");
  server.on("/data", dataPage); // Route to /data

  // RFID Check-In Setup
  rfid.PCD_Init();
  rfid.PCD_DumpVersionToSerial();
  Serial.println("Tap a card...");
}

void loop() {
  // Server Loop
  server.handleClient();

  // RFID Check-In Loop
  if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true) { 
    String uid = getUID(); 
    onCardScanned(uid); 
    rfid.PICC_HaltA(); // Stop communication
    rfid.PCD_StopCrypto1(); // Stop encryption
  }

  // Red LED Loop
  if (flashRedLED) {
    unsigned long currentMillis = millis(); // Store current millis()
    if (currentMillis - previousMillis >= interval) { // Check if interval has elapsed
      previousMillis = currentMillis;
      if (ledState == LOW) { // If the LED is off, turn it on, and vice-versa
        ledState = HIGH;
      } else {
        ledState = LOW;
      }
      digitalWrite(RED_LED, ledState);
    }
  }
}