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
// [1] D. Saju, "Lab #6: Environmental Monitoring Using I2C Sensors and OLED Displays” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
// [2] D. Saju, "Lab #11: Arrays, Loops and JSON" 243-3E5-DW Internet of Things I, Dawson College, Fall 2026

Adafruit_BMP280 bmp;                                           // Creates BMP280 object

const int NUM_SAMPLES = 10;                                    // number of temperature readings stored 
float temperatures[NUM_SAMPLES];                               //array that stores temperature readings
float averageTemperature = 0;                                  // stores the caculated average 
// Temperature index array & valid temperature readings
int tempIndex = 0;                                             // Position where the next temperature reading will be  stored 
int tempCount = 0;                                             // number of valif temperature readings collected 
// Sensor Initialization Flag - Lab 6
bool sensorReady = false;                                      // Says if the BMP280 startup was succeful 
// Temperature Timer - Lab 10
unsigned long lastTempTime = 0;                                // Stores the time of the last measurement
const unsigned long TEMP_INTERVAL = 2000;                      // Measures every 2 seconds

void deselectSPI() {
    digitalWrite(RFID_SS, HIGH);                               // Deselects the RFID reader
    digitalWrite(SD_CS, HIGH);                                 // Deselects the SD card
    digitalWrite(OLED_CS, HIGH);                               // Deselects the OLED display
}

// calculating averages of store tmp values Lab 11
float getAverage() {                                           
    float sum = 0;                                              // stores the sum of the temperaure readings
    float average = 0;                                          // stores the calculated average 
    if (tempCount > 0) {                                        // makes sure theres one valid reading that exist 
        for (int i = 0; i < tempCount; i++) {                   // loops through the array for all valid readings
            sum = sum + temperatures[i];                        // adds each readings to the sum 
        }
        average = sum / tempCount;                              // calculates the average by dividing the sum by the number of valid readings
    }
    return average;                                             // Returns the calculated average
}

// storing new temp values in the array
void readTemperature() {

    if (sensorReady == true) {

        float currentTemp = bmp.readTemperature();              
        Serial.print("Raw temperature: ");
        Serial.println(currentTemp, 2);
        if (!isnan(currentTemp))                                 // Ensures the temperature reading is valid
        {
            temperatures[tempIndex] = currentTemp;               // Stores the new reading
            tempIndex++;                                         // Moves to the next array position
            if (tempIndex == NUM_SAMPLES) {                      // Returns to the beginning when the array is full
                tempIndex = 0;
            }

            if (tempCount < NUM_SAMPLES) {                       // Increases the number of valid readings until 10 are collected
                tempCount++;
            }

            averageTemperature = getAverage();                   // Updates the average temperature
            Serial.print("Average temperature: ");
            Serial.println(averageTemperature, 2);
            Serial.print("Temperature count: ");
            Serial.println(tempCount);

        } else {
            Serial.println("Invalid temperature reading");
        }

    } else {
        Serial.println("BMP280 sensor not ready");
	 }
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
const byte OCCUPIED_MASK = 0b00000001;                              // Bit 0 represents room occupancy
const byte HOT_MASK      = 0b00000010;                              // Bit 1 represents high temperature
const byte HELP_MASK     = 0b00000100;                              // Bit 2 represents a help request


byte statusByte = 0;                                                // Stores all room statuses in a single byte
void printStatusByte() {
    Serial.print("Status byte: ");                                  // Displays the status byte
    for (int bit = 7; bit >= 0; bit--) {                            // Loops through all 8 bits from left to right
        Serial.print((statusByte >> bit) & 1);                      // Shifts the selected bit to position 0 and extracts its value
    }
    Serial.println();
}

void changeStatus(byte mask, bool turnOn) {
    byte previous = statusByte;                                     // Saves the previous status byte
    if (turnOn == true) {
        statusByte |= mask;                                         // Sets the selected bit to 1
    } else {
        statusByte &= ~mask;                                        // Clears the selected bit to 0
    }
    if (previous != statusByte) {                                   // Prints the status byte only when its value changes
        printStatusByte();
    }
}

bool statusOn(byte mask) {
    bool result = false;                                            // Assumes the selected status is inactive
    if ((statusByte & mask) != 0) {                                 // Checks whether the selected bit is set to 1
        result = true;
    }
    return result;                                                  // Returns the state of the selected status
}

void setOccupied(bool occupied) {                                   // Updates the occupancy bit
    changeStatus(OCCUPIED_MASK, occupied);

    if (occupied == true) {
        Serial.println("Room occupied");                            // Confirms a check-in
    } else {
       changeStatus(HELP_MASK, false);                              // Clears the help request on checkout
        Serial.println("Room free");                                // Confirms a checkout
    }
}

// Help Button
// [7] D. Saju, “Lab #10: Event-Driven Programming” 243-3E5-DW Internet of Things I, Dawson College, Fall 2026                                                    
// volatile --> not assume the variable remains unchanged between accesses
volatile bool helpFlag = false;                                     // Indicates whether the interrupt detected a button press
unsigned long lastHelpTime = 0;                                     // Stores the time of the last accepted button press
const unsigned long HELP_DEBOUNCE = 250;                            // Prevents repeated button events within 250 ms
                           
void IRAM_ATTR helpISR() {                                          // Interrupt Service Routine for the help button
    helpFlag = true;                                                // Signals that the help button interrupt occurred
}                                                          

void checkHelpButton() {
    if (helpFlag == true)                                           // Checks if the interrupt detected a button press
    {
        noInterrupts();                                             // Temporarily disables interrupts
        helpFlag = false;                                           // Clears the interrupt flag
        interrupts();                                               // Re-enables interrupts
        unsigned long now = millis();                               // Gets the current program runtime
        if (lastHelpTime == 0 ||
           now - lastHelpTime >= HELP_DEBOUNCE) {                   // Checks if this is the first press or the debounce period has passed
            if (digitalRead(HELP_BUTTON) == LOW) {                  // Confirms that the button is currently pressed
                lastHelpTime = now;                                 // Stores the accepted button press time
                changeStatus(HELP_MASK, true);                      // Activates the help status bit
                Serial.println("Help Button Pressed");
                onEvent("Help Requested", "Help Request Logged");   // Log Help Request (Data Logging)
            }
        }
    }
}

// ------------------------------- Fan Control (Done by Desire, 1/3) -------------------------------
// pwm fan control
// [8] D. Saju, "Lab #12: Analog Input and Output – ADC, DAC and PWM on the ESP32" 243-3E5-DW Internet of Things I, Dawson College, Fall 2026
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
#define SCREEN_WIDTH 128                                           // OLED width in pixels
#define SCREEN_HEIGHT 64                                           // OLED height in pixels

// Creates the OLED display object using SPI communication
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, OLED_DC, OLED_RES, OLED_CS);

// Display Initialization Flag - Lab 6
bool oledReady = false;                                            // Indicates whether the OLED initialized successfully

// Display Timer - Lab 10
unsigned long lastDisplayTime = 0;                                 // Stores the last display update time
const unsigned long DISPLAY_INTERVAL = 500;                        // Refreshes the display every 500 ms

void updateDisplay() {
  if (oledReady == true) {                                         // Checks whether the OLED is ready
      deselectSPI();                                               // Deselects all SPI devices
      display.clearDisplay();                                      // Clears the previous display buffer
      display.setTextColor(SSD1306_WHITE);                         // Sets the text color
      display.setTextSize(1);                                      // Sets the text size
      display.setCursor(0, 0);                                     // Positions the cursor at the top-left corner
      display.println("Smart Study Room");                         // Displays the project title
      // Room Status
      if (statusOn(OCCUPIED_MASK) == true) {                       // Displays the current room occupancy
        display.println("Room: Occupied");         
      } else {
          display.println("Room: Free");
        }
      // Average Temperature
      display.print("Avg temp: ");                                 // Displays the average temperature
      if (tempCount > 0) {
        display.print(averageTemperature);
      } else {
          display.print("--");
        }
        display.println(" C");
        // Set Point and Fan Level
        display.print("Set point: ");                              // Displays the desired temperature set point 
        display.print(tempPoint);
        display.println(" C");
        display.print("Fan PWM: ");                                // Displays the current fan PWM value
        display.println(fanLevel);
        // Help Request
        if (statusOn(HELP_MASK) == true) {                         // Displays the help request if bit 2 is active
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
  Wire.begin(BMP_SDA, BMP_SCL);                                     // Initializes I2C communication using the BMP280 pins
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);

  // Pin Setup
  pinMode(GREEN_LED, OUTPUT); // RFID Check-In
  pinMode(RED_LED, OUTPUT); // RFID Check-In
  pinMode(HELP_BUTTON, INPUT_PULLUP);                              // Configures the help button using the internal pull-up resistor
  pinMode(POT_PIN, INPUT);                                         // Configures the potentiometer as an analog input
  pinMode(RFID_SS, OUTPUT);
  pinMode(SD_CS, OUTPUT);
  pinMode(OLED_CS, OUTPUT);

  deselectSPI();

  // Lab 12 - ADC and PWM
  analogReadResolution(12);                                        // Configures the ADC to use 12-bit resolution                        
  analogSetAttenuation(ADC_11db);                                  // Configures the ADC attenuation for the potentiometer voltage range
  ledcAttach(FAN_LED, FAN_FREQ, FAN_RESOLUTION);                   // Configures the fan LED with a kHz, 8-bit PWM signal
  ledcWrite(FAN_LED, 0);                                           // Ensures the fan starts in the OFF state

  // Lab 6 - BMP280
  sensorReady = bmp.begin(0x76);                                   // Attempts to initialize the BMP280 at I2C address 0x76
  if (sensorReady == false) {
      sensorReady = bmp.begin(0x77);                               // Attempts the alternative I2C address
    }
    if (sensorReady == false) {
      Serial.println("BMP280 not found");
    } else {
        Serial.println("BMP280 Started");
    }

  // Lab 6 & 8 - OLED
  deselectSPI();                                                   // Deselects the shared SPI devices
  oledReady = display.begin(SSD1306_SWITCHCAPVCC);                 // Initializes the OLED display
  if (oledReady == false) {
      Serial.println("OLED initialization failed");
  } else {
      Serial.println("OLED Started");
  }
  deselectSPI();                                                   // Deselects the SPI devices after initialization

  // Lab 10 - Interrupt                                            // Attaches an interrupt that detects a HIGH-to-LOW button transition
  attachInterrupt(digitalPinToInterrupt(HELP_BUTTON),helpISR,FALLING);
  readTemperature();                                               // Collects the first temperature reading
  adjustFanSpeed();                                                // Calculates the initial set point and fan level
  updateDisplay();                                                 // Displays the initial room information
  printStatusByte();                                               // Displays the initial status byte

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
  unsigned long now = millis();                                     // Stores the current program runtime

  // Help Button 
  checkHelpButton();                                                // Checks for help button events 
  
  // Read temperature every 2 seconds
  if (now - lastTempTime >= TEMP_INTERVAL) {                 
      lastTempTime = now;                                           // Updates the temperature timer

      readTemperature();                                            // Reads and averages the temperature
  }

  // Adjust fan speed
  adjustFanSpeed();                                                 // Continuously adjusts the fan based on room conditions

  // Update OLED every 500 ms 
  if (now - lastDisplayTime >= DISPLAY_INTERVAL) {         
    lastDisplayTime = now;                                          // Updates the display timer
    updateDisplay();                                                // Refreshes the OLED information
  }

  // BLE 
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