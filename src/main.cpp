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
// #include <BLE_UART.h> // Bluetooth Library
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
#define FAN_LED 25
#define POT_PIN 34
#define OLED_CS 14
#define OLED_DC 27
#define OLED_RES 17
#define BMP_SDA 21
#define BMP_SCL 22
#define HELP_BUTTON 32

// ------------------------------- Sensing & Display (Done by Desire, 1/3) -------------------------------
// [1] Lab 6
// [2] Lab 11
Adafruit_BMP280 bmp;
const int NUM_SAMPLES = 10;
float temperatures[NUM_SAMPLES];
float averageTemperature = 0;
// Temperature index array & valid temperature readings
int tempIndex = 0;
int tempCount = 0;
// Sensor Initialization Flag - Lab 6
bool sensorReady = false;
// Temperature Timer - Lab 10
unsigned long lastTempTime = 0;
const unsigned long TEMP_INTERVAL = 2000;

void deselectSPI() {
    digitalWrite(RFID_SS, HIGH);
    digitalWrite(SD_CS, HIGH);
    digitalWrite(OLED_CS, HIGH);
}

// calculating averages of store tmp valuesLab 11
float getAverage() {
    float sum = 0;
    float average = 0;
    if (tempCount > 0) {
        for (int i = 0; i < tempCount; i++) {
            sum = sum + temperatures[i];
        }
        average = sum / tempCount;
    }
    return average;
}

// storing new temp values in the array
void readTemperature() {

    if (sensorReady == true) {

        float currentTemp = bmp.readTemperature();
        Serial.print("Raw temperature: ");
        Serial.println(currentTemp, 2);
        if (!isnan(currentTemp) &&
            currentTemp >= 10 &&
            currentTemp <= 32) {
            temperatures[tempIndex] = currentTemp;
            tempIndex++;
            if (tempIndex == NUM_SAMPLES) {
                tempIndex = 0;
            }

            if (tempCount < NUM_SAMPLES) {
                tempCount++;
            }

            averageTemperature = getAverage();
            Serial.print("Average temperature: ");
            Serial.println(averageTemperature, 2);
            Serial.print("Temperature count: ");
            Serial.println(tempCount);

        } else {
            Serial.println("Invalid temperature reading");
        }

    } else {
        Serial.println("BMP280 sensor not ready");
	 (}
   }
    

// ------------------------------- Data Logging (Done by James, 1/3) -------------------------------
// [3] D. Saju, “Lab #5: SPI & SD Card” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [4] D. Saju, “Lab #10: Event-Driven Programming” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [5] https://www.geeksforgeeks.org/cpp/passing-a-function-as-a-parameter-in-cpp/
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

// ------------------------------- Event and Status Byte (Done by Desire, 3/3) -------------------------------
// [6] Status Byte (lecture 2 slides)
const byte OCCUPIED_MASK = 0b00000001;
const byte HOT_MASK      = 0b00000010;
const byte HELP_MASK     = 0b00000100;

byte statusByte = 0;
void printStatusByte() {
    Serial.print("Status byte: ");
    for (int bit = 7; bit >= 0; bit--) {
        Serial.print((statusByte >> bit) & 1);
    }
    Serial.println();
}

void changeStatus(byte mask, bool turnOn) {
    byte previous = statusByte;
    if (turnOn == true) {
        statusByte |= mask;
    } else {
        statusByte &= ~mask;
    }
    if (previous != statusByte) {
        printStatusByte();
    }
}

bool statusOn(byte mask) {
    bool result = false;
    if ((statusByte & mask) != 0) {
        result = true;
    }
    return result;
}

void setOccupied(bool occupied) {
    changeStatus(OCCUPIED_MASK, occupied);

    if (occupied == true) {
        Serial.println("Room occupied");
    } else {
       changeStatus(HELP_MASK, false);
        Serial.println("Room free");
    }
}

// Help Button
// [7] Lab 10
volatile bool helpFlag = false;
unsigned long lastHelpTime = 0;
const unsigned long HELP_DEBOUNCE = 250;

void IRAM_ATTR helpISR() {
    helpFlag = true;
}

void checkHelpButton() {
    if (helpFlag == true)
    {
        noInterrupts();
        helpFlag = false;
        interrupts();
        unsigned long now = millis();
        if (lastHelpTime == 0 || now - lastHelpTime >= HELP_DEBOUNCE) {
            if (digitalRead(HELP_BUTTON) == LOW) {
                lastHelpTime = now;
                changeStatus(HELP_MASK, true);
                Serial.println("Help Button Pressed");
                onEvent("Help Requested", "Help Request Logged"); // Log Help Request (Data Logging)
            }
        }
    }
}

// ------------------------------- Fan Control (Done by Desire, 1/3) -------------------------------
// pwm fan control
// [8] Lab 12
#define FAN_FREQ 5000
#define FAN_RESOLUTION 8
// FAN CONTROL VARIABLES - Lab 12
float tempPoint = 24.0;
int fanLevel = 0;
void adjustFanSpeed() {
    int potValue = analogRead(POT_PIN);
    tempPoint = map(potValue, 0, 4095, 180, 300) / 10.0;
    bool tooHot = sensorReady && tempCount > 0 &&
                  averageTemperature > tempPoint;
    changeStatus(HOT_MASK, tooHot);
    if (statusOn(OCCUPIED_MASK) && tooHot) {
        float difference = averageTemperature - tempPoint;
        fanLevel = map((int)(difference * 10), 0, 60, 0, 255);
        if (fanLevel > 255)
            fanLevel = 255;
        if (fanLevel < 1)
            fanLevel = 1;
    } else {
        fanLevel = 0;
    }
    ledcWrite(FAN_LED, fanLevel);
}

// ------------------------------- RFID Check-In (Done by James, 2/3) -------------------------------
// [9] D. Saju, “Lab #9: MFRC522” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [10] https://docs.arduino.cc/built-in-examples/digital/BlinkWithoutDelay/ 
void setOccupied(bool occupied); // Declares the function before it is used in the RFID section.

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
  setOccupied(roomOccupied);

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
  fanLevel = 0;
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

// ------------------------------- Staff Data Page (Done by James, 3/3) -------------------------------
// [11] D. Saju, "Lab #7: ESP32 Wi-Fi Access Points and Web Servers" 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [12] D. Saju, "Lab #11: Arrays, Loops and JSON" 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [13] https://randomnerdtutorials.com/esp32-http-get-post-arduino/ 
const char* ssid = "StudyRoom01"; // Wi-Fi access point SSID
const char* password = "12345678"; // Wi-Fi access point password
WebServer server(80); // Create web server

// dataPage() serves a JSON document
void dataPage() {
  JsonDocument doc; // Create JSON document
  doc["roomOccupied"] = statusOn(OCCUPIED_MASK); // Add room status
  doc["averageTemperature"] = averageTemperature; // Add average temperature
  doc["fanLevel"] = fanLevel; // Add fan level
  doc["statusByte"] = statusByte; // Add status byte

  String json; // Create JSON string
  serializeJson(doc, json); // Serialize JSON document
  server.send(200, "application/json", json); // Send JSON
}

// ------------------------------- Staff Message over BLE (Done by Desire) -------------------------------
// String staffMessage = "";
// void checkStaffMessages() {
//     if (bleMessageAvailable() == true) {
//         staffMessage = bleReadMessage();
//         Serial.print("Received: ");
//         Serial.println(staffMessage);
//         bleSend("Message received");
//     }
// }

// Displaying on the OLED lab 6 & 8
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, OLED_DC, OLED_RES, OLED_CS);

// Display Initialization Flag - Lab 6
bool oledReady = false;

// Display Timer - Lab 10
unsigned long lastDisplayTime = 0;
const unsigned long DISPLAY_INTERVAL = 500;

void updateDisplay() {
  if (oledReady == true) {
      deselectSPI();
      display.clearDisplay();
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.println("Smart Study Room");
      // Room Status
      if (statusOn(OCCUPIED_MASK) == true) {
        display.println("Room: Occupied");
      } else {
          display.println("Room: Free");
        }
      // Average Temperature
      display.print("Avg temp: ");
      if (tempCount > 0) {
        display.print(averageTemperature);
      } else {
          display.print("--");
        }
        display.println(" C");
        // Set Point and Fan Level
        display.print("Set point: ");
        display.print(tempPoint);
        display.println(" C");
        display.print("Fan PWM: ");
        display.println(fanLevel);
        // Help Request
        if (statusOn(HELP_MASK) == true) {
            display.println("HELP REQUESTED");
        }
        // BLE Staff Message
        // if (staffMessage != "") {
        //    display.print("Staff: ");
        //    display.println(staffMessage);
        }
        display.display();
        deselectSPI();
    }
//}

void setup() {
  // Standard Setup
  Serial.begin(115200);
  Serial.println("Program Started");
  Wire.begin(BMP_SDA, BMP_SCL);
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);

  // Pin Setup
  pinMode(GREEN_LED, OUTPUT); // RFID Check-In
  pinMode(RED_LED, OUTPUT); // RFID Check-In
  pinMode(HELP_BUTTON, INPUT_PULLUP);
  pinMode(POT_PIN, INPUT);
  pinMode(POT_PIN, INPUT);
  pinMode(RFID_SS, OUTPUT);
  pinMode(SD_CS, OUTPUT);
  pinMode(OLED_CS, OUTPUT);

  deselectSPI();

  // Lab 12 - ADC and PWM
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  ledcAttach(FAN_LED, FAN_FREQ, FAN_RESOLUTION);
  ledcWrite(FAN_LED, 0);

  // Lab 6 - BMP280
  sensorReady = bmp.begin(0x76);
  if (sensorReady == false) {
      sensorReady = bmp.begin(0x77);
    }
    if (sensorReady == false) {
      Serial.println("BMP280 not found");
    } else {
        Serial.println("BMP280 Started");
    }

  // Lab 6 & 8 - OLED
  deselectSPI();
  oledReady = display.begin(SSD1306_SWITCHCAPVCC);
  if (oledReady == false) {
      Serial.println("OLED initialization failed");
  } else {
      Serial.println("OLED Started");
  }
  deselectSPI();

  // Lab 10 - Interrupt
  attachInterrupt(digitalPinToInterrupt(HELP_BUTTON),helpISR,FALLING);
  readTemperature();
  adjustFanSpeed();
  updateDisplay();
  printStatusByte();

  // Start Bluetooth - Lab 8
  // bleBegin("SmartStudyRoom");

  // Data Logging Setup
  // [14] https://esp32io.com/tutorials/esp32-sd-card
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
  unsigned long now = millis();

  // Help Button Loop
  checkHelpButton();
  
  // Read temperature every 2 seconds
  if (now - lastTempTime >= TEMP_INTERVAL) {
      lastTempTime = now;
      readTemperature();
  }

  // Adjust fan speed
  adjustFanSpeed();

  // Update OLED every 500 ms
  if (now - lastDisplayTime >= DISPLAY_INTERVAL) {
    lastDisplayTime = now;
    updateDisplay();
  }

  // BLE Loop
  // checkStaffMessages();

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