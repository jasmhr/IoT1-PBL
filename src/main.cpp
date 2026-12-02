// Internet of Things 1 (243-3E5-DW)
// PBL - Smart Study Room Station
// Made By James Hamdi & Desire Gonyora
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
#include <Wifi.h> // WiFi Library
#include <Wire.h> // I2C Library

// Pin Numbers
#define GREEN_LED 33
#define RED_LED 4
#define FAN_LED 25
#define POT_PIN 34
#define SPI_SCK 18
#define SPI_MISO 19
#define SPI_MOSI 23
#define RFID_SS 5
#define RFID_RST 16
#define SD_CS 13
#define OLED_CS 14
#define OLED_DC 27
#define OLED_RST 17
#define BMP_SDA 21
#define BMP_SCL 22
#define HELP_BUTTON 32


// Event and Status Byte (Done by Desire, 3/3)

// Status Byte (lecture 2 slides)
const byte OCCUPIED_MASK = 0b00000001;
const byte HOT_MASK      = 0b00000010;
const byte HELP_MASK     = 0b00000100;
byte statusByte = 0;

void printStatusByte()
{
    Serial.print("Status byte: ");

    for (int bit = 7; bit >= 0; bit--)
    {
        Serial.print((statusByte >> bit) & 1);
    }

    Serial.println();
}

void changeStatus(byte mask, bool turnOn)
{
    byte previous = statusByte;

    if (turnOn == true)
    {
        statusByte |= mask;
    }
    else
    {
        statusByte &= ~mask;
    }

    if (previous != statusByte)
    {
        printStatusByte();
    }
}

bool statusOn(byte mask)
{
    bool result = false;

    if ((statusByte & mask) != 0)
    {
        result = true;
    }

    return result;
}

void setOccupied(bool occupied)
{
    changeStatus(OCCUPIED_MASK, occupied);

    if (occupied == true)
    {
        Serial.println("Room occupied");
    }
    else
    {
        Serial.println("Room free");
    }
}


// Help Button - Lab 10

volatile bool helpFlag = false;
unsigned long lastHelpTime = 0;
const unsigned long HELP_DEBOUNCE = 250;

void IRAM_ATTR helpISR()
{
    helpFlag = true;
}

void checkHelpButton()
{
    if (helpFlag == true)
    {
        noInterrupts();
        helpFlag = false;
        interrupts();

        unsigned long now = millis();

        if (lastHelpTime == 0 ||
            now - lastHelpTime >= HELP_DEBOUNCE)
        {
            if (digitalRead(HELP_BUTTON) == LOW)
            {
                lastHelpTime = now;
                changeStatus(HELP_MASK, true);
                Serial.println("Help Button Pressed");
            }
        }
    }
}


// RFID Check-In (Done by James, 1/3)


// Sensing & Display (Done by Desire, 1/3)

// SENSING AND AVERAGING VARIABLES Lab 6 & 11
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

void deselectSPI()
{
    digitalWrite(RFID_SS, HIGH);
    digitalWrite(SD_CS, HIGH);
    digitalWrite(OLED_CS, HIGH);
}

// calculating averages of store tmp valuesLab 11
float getAverage()
{
    float sum = 0;
    float average = 0;

    if (tempCount > 0)
    {
        for (int i = 0; i < tempCount; i++)
        {
            sum = sum + temperatures[i];
        }

        average = sum / tempCount;
    }

    return average;
}

// storing new temp values in the array
void readTemperature()
{
    if (sensorReady)
    {
        float currentTemp = bmp.readTemperature();

        if (!isnan(currentTemp))
        {
            temperatures[tempIndex] = currentTemp;
            tempIndex++;

            if (tempIndex == 10)
            {
                tempIndex = 0;
            }

            if (tempCount < 10)
            {
                tempCount++;
            }

            averageTemperature = getAverage();

            Serial.print("Average temperature: ");
            Serial.println(averageTemperature, 1);
        }
    }
}


// Fan Control - Lab 12 is used as reference (Done by Desire, 2/3)

// pwm fan control - Lab 12
#define FAN_CHANNEL 0
#define FAN_FREQ 5000
#define FAN_RESOLUTION 8

// FAN CONTROL VARIABLES - Lab 12
float tempPoint = 24.0;
int fanLevel = 0;

void adjustFanSpeed()
{
    int potValue = analogRead(POT_PIN);
    tempPoint = map(potValue, 0, 4095, 180, 300) / 10.0;

    bool tooHot = sensorReady && tempCount > 0 &&
                  averageTemperature > tempPoint;

    changeStatus(HOT_MASK, tooHot);

    if (statusOn(OCCUPIED_MASK) && tooHot)
    {
        float difference = averageTemperature - tempPoint;
        fanLevel = map((int)(difference * 10), 0, 60, 0, 255);

        if (fanLevel > 255)
            fanLevel = 255;

        if (fanLevel < 1)
            fanLevel = 1;
    }
    else
    {
        fanLevel = 0;
    }

    ledcWrite(FAN_LED, fanLevel);
}


// Staff Message over BLE - Lab 8 (Done by Desire & James, 1/1)

String staffMessage = "";

void checkStaffMessages()
{
    if (bleMessageAvailable() == true)
    {
        staffMessage = bleReadMessage();

        Serial.print("Received: ");
        Serial.println(staffMessage);

        bleSend("Message received");
    }
}


// Displaying on the OLED lab 6 & 8

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI,
                         OLED_DC, OLED_RST, OLED_CS);

// Display Initialization Flag - Lab 6
bool oledReady = false;

// Display Timer - Lab 10
unsigned long lastDisplayTime = 0;
const unsigned long DISPLAY_INTERVAL = 500;

void updateDisplay()
{
    if (oledReady == true)
    {
        deselectSPI();

        display.clearDisplay();
        display.setTextColor(SSD1306_WHITE);
        display.setTextSize(1);
        display.setCursor(0, 0);

        display.println("Smart Study Room");

        // Room Status
        if (statusOn(OCCUPIED_MASK) == true)
        {
            display.println("Room: Occupied");
        }
        else
        {
            display.println("Room: Free");
        }

        // Average Temperature
        display.print("Avg temp: ");

        if (tempCount > 0)
        {
            display.print(averageTemperature);
        }
        else
        {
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
        if (statusOn(HELP_MASK) == true)
        {
            display.println("HELP REQUESTED");
        }

        // BLE Staff Message
        if (staffMessage != "")
        {
            display.print("Staff: ");
            display.println(staffMessage);
        }

        display.display();
        deselectSPI();
    }
}


// Data Logging (Done by James, 2/3)


// Staff Data Page (Done by James, 3/3)


// Setup

void setup()
{
    Serial.begin(115200);

    // Pin configuration
    pinMode(RFID_SS, OUTPUT);
    pinMode(SD_CS, OUTPUT);
    pinMode(OLED_CS, OUTPUT);
    pinMode(HELP_BUTTON, INPUT_PULLUP);
    pinMode(POT_PIN, INPUT);

    deselectSPI();

    // Lab 12 - ADC and PWM
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);

    ledcAttach(FAN_LED, FAN_FREQ, FAN_RESOLUTION);
    ledcWrite(FAN_LED, 0);

    // SPI and I2C
    SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
    Wire.begin(BMP_SDA, BMP_SCL);

    // Lab 6 - BMP280
    sensorReady = bmp.begin(0x76);

    if (sensorReady == false)
    {
        sensorReady = bmp.begin(0x77);
    }

    if (sensorReady == false)
    {
        Serial.println("BMP280 not found");
    }
    else
    {
        Serial.println("BMP280 Started");
    }

    // Lab 6 & 8 - OLED
    deselectSPI();

    oledReady = display.begin(SSD1306_SWITCHCAPVCC);

    if (oledReady == false)
    {
        Serial.println("OLED initialization failed");
    }
    else
    {
        Serial.println("OLED Started");
    }

    deselectSPI();

    // Lab 10 - Interrupt
    attachInterrupt(
        digitalPinToInterrupt(HELP_BUTTON),
        helpISR,
        FALLING
    );

    readTemperature();
    adjustFanSpeed();
    updateDisplay();
    printStatusByte();

    // Start Bluetooth - Lab 8
    bleBegin("SmartStudyRoom");
}


void loop()
{
    unsigned long now = millis();

    checkHelpButton();

    // Read temperature every 2 seconds
    if (now - lastTempTime >= TEMP_INTERVAL)
    {
        lastTempTime = now;
        readTemperature();
    }

    // Adjust fan speed
    adjustFanSpeed();

    // Update OLED every 500 ms
    if (now - lastDisplayTime >= DISPLAY_INTERVAL)
    {
        lastDisplayTime = now;
        updateDisplay();
    }

    // Temporary occupancy test without RFID
    if (Serial.available() > 0)
    {
        char command = Serial.read();

        if (command == 'o')
        {
            setOccupied(!statusOn(OCCUPIED_MASK));
        }
    }

    checkStaffMessages();
}