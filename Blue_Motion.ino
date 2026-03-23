#include <ArduinoBLE.h>

// ---------------- BLE SETUP ----------------
BLEService sensorService("180C");
BLECharacteristic dataChar("2A56", BLERead | BLENotify, 50);

// ---------------- CONSTANTS / VARIABLES ----------------
const int delay_value = 250;              // ms between readings
const int time_for_average_sec = 10;      // averaging window (sec)
const int MAX_READINGS = (1000 / delay_value) * time_for_average_sec;

const int voltageSensorPin = A3;

const float factor = 5.0;                // divider scale factor
const float vCC = 5.00;                  // ADC reference
const float loadForwardVolt = 1.8;       // forward drop estimate
const float estVolt = loadForwardVolt + 0.45;

float readings[MAX_READINGS];
int readingIndex = 0;
int totalReadings = 0;
float peak_voltage = 0;

// ---------------- HELPERS ----------------
void addReading(float newValue) {
  readings[readingIndex] = newValue;
  readingIndex = (readingIndex + 1) % MAX_READINGS;
  if (totalReadings < MAX_READINGS) totalReadings++;
}

float getAverage() {
  float sum = 0;
  for (int i = 0; i < totalReadings; i++) sum += readings[i];
  return (totalReadings > 0) ? (sum / totalReadings) : 0;
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(9600);
  while (!Serial) { } // helps on some boards

  if (!BLE.begin()) {
    Serial.println("Starting BLE failed!");
    while (1) { }
  }

  BLE.setLocalName("VoltageSensor");
  BLE.setAdvertisedService(sensorService);

  sensorService.addCharacteristic(dataChar);
  BLE.addService(sensorService);

  dataChar.setValue("Waiting...");
  BLE.advertise();

  Serial.println("BLE now advertising as VoltageSensor.");
}

// ---------------- LOOP ----------------
void loop() {
  BLE.poll();

  // Read analog voltage and convert it
  float voltageSensorVal = analogRead(voltageSensorPin);
  float vOut = (voltageSensorVal / 1023.0) * vCC;
  float vIn  = vOut * factor;

  float printedvIn = 0;
  if (vIn <= estVolt) {
    printedvIn = vIn * 2;
  } else {
    printedvIn = vIn + estVolt;
  }

  // Store and process the voltage
  addReading(printedvIn);
  float avgVoltage = getAverage();

  // Peak voltage
  if (printedvIn > peak_voltage) peak_voltage = printedvIn;

  // Water condition
  String water_condition = "";
  if (printedvIn >= 5) {
    water_condition = "Harsh";
  } else if (printedvIn >= 2) {
    water_condition = "Moderate";
  } else if (printedvIn >= 0.8) {
    water_condition = "Mild";
  } else {
    water_condition = "No waves";
  }

  // Status
  String status = (printedvIn > 0.1) ? "Generating" : "Idle";

  // Serial output
  Serial.print("Voltage = ");
  Serial.print(printedvIn, 2);
  Serial.print(" V, Water Condition: ");
  Serial.println(water_condition);

  Serial.print("Avg Voltage: ");
  Serial.println(avgVoltage, 2);

  Serial.print("Peak Voltage: ");
  Serial.println(peak_voltage, 2);

  // BLE output (CSV)
  String dataOut = String(printedvIn, 2) + "," +
                   water_condition + "," +
                   String(avgVoltage, 2) + "," +
                   String(peak_voltage, 2) + "," +
                   status;

  Serial.println("Sending BLE data: " + dataOut);

  if (BLE.connected()) {
    dataChar.setValue(dataOut.c_str());
  }

  delay(delay_value);
}
