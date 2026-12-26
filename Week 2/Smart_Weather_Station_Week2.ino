/*
  ESP32 SMART WEATHER STATION - WEEK 2 FIRMWARE
  Platform : DOIT ESP32 DEVKIT V1 (ESP32 Arduino core)
  Simulator: BenchTwin

  Hardware connections (from the submitted Week 1 design):
    DHT22 DATA  -> GPIO 4
    BMP280 SDA  -> GPIO 21
    BMP280 SCL  -> GPIO 22
    OLED SDA    -> GPIO 21
    OLED SCL    -> GPIO 22
    All modules -> 3.3 V and common GND

  I2C addresses:
    BMP280: try 0x76 first, then 0x77 as a fallback
    SSD1306: 0x3C

  Behaviour:
    - Read DHT22 and BMP280 every 2500 ms.
    - Refresh the OLED every 500 ms using the latest valid readings.
    - Send structured readings and status to Serial at 115200 baud.
    - Detect invalid/unavailable sensors and show ERR on the OLED/log.
    - Retry BMP280 and OLED initialization every 5000 ms after a failure.

  Notes:
    - DHT22 DATA requires a 4.7 kOhm to 10 kOhm pull-up to 3.3 V
      when the sensor module does not already include one.
    - For a BMP280 at address 0x76, SDO is normally tied to GND.
    - The BMP280 and OLED share the I2C bus; ensure the bus has a suitable
      pull-up arrangement (normally one effective pair on the bus).
    - This firmware does not claim physical hardware validation. Run it in
      BenchTwin or on the ESP32 and record the observed results separately.
*/

#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

// --------------------------- PIN CONFIGURATION ---------------------------
constexpr uint8_t DHT_PIN = 4;
constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;

// --------------------------- DEVICE CONFIGURATION ------------------------
constexpr uint8_t DHT_TYPE = DHT22;
constexpr uint8_t BMP_ADDRESS_PRIMARY = 0x76;
constexpr uint8_t BMP_ADDRESS_ALTERNATE = 0x77;
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr int SCREEN_WIDTH = 128;
constexpr int SCREEN_HEIGHT = 64;

// --------------------------- TIMING CONFIGURATION ------------------------
// DHT22 should not be polled faster than its specified minimum interval.
constexpr unsigned long SENSOR_INTERVAL_MS = 2500;
constexpr unsigned long DISPLAY_INTERVAL_MS = 500;
constexpr unsigned long DEVICE_RETRY_INTERVAL_MS = 5000;
constexpr unsigned long STARTUP_SETTLE_MS = 2000;
constexpr unsigned long LOOP_YIELD_MS = 5;

// --------------------------- DEVICE OBJECTS ------------------------------
DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_BMP280 bmp;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --------------------------- MEASUREMENT STATE ---------------------------
float dhtTemperatureC = NAN;
float humidityPercent = NAN;
float bmpTemperatureC = NAN;
float pressureHpa = NAN;

bool dhtOK = false;
bool bmpOK = false;
bool oledOK = false;

unsigned long lastSensorRead = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastBmpInitAttempt = 0;
unsigned long lastOledInitAttempt = 0;

// --------------------------- INITIALIZATION ------------------------------

bool initializeBMP280() {
  Serial.println("[INIT] Searching for BMP280 at 0x76...");

  if (bmp.begin(BMP_ADDRESS_PRIMARY)) {
    bmpOK = true;
    Serial.println("[INIT] BMP280 ready at 0x76");
    return true;
  }

  Serial.println("[INIT] Not found at 0x76; trying 0x77...");
  if (bmp.begin(BMP_ADDRESS_ALTERNATE)) {
    bmpOK = true;
    Serial.println("[INIT] BMP280 ready at 0x77");
    return true;
  }

  bmpOK = false;
  Serial.println("[ERROR] BMP280 unavailable at 0x76 and 0x77");
  return false;
}

bool initializeOLED() {
  Serial.println("[INIT] Initializing SSD1306 OLED at 0x3C...");

  oledOK = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (!oledOK) {
    Serial.println("[ERROR] OLED initialization failed; retry scheduled");
    return false;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(15, 20);
  display.println("SMART WEATHER");
  display.setCursor(28, 38);
  display.println("Starting...");
  display.display();

  Serial.println("[INIT] OLED ready");
  return true;
}

void initializeSystem() {
  Serial.begin(115200);
  delay(50);

  Serial.println();
  Serial.println("================================================");
  Serial.println("       ESP32 SMART WEATHER STATION - WEEK 2");
  Serial.println("================================================");

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  dht.begin();
  Serial.println("[INIT] DHT22 initialized on GPIO 4");

  initializeOLED();
  initializeBMP280();

  lastOledInitAttempt = millis();
  lastBmpInitAttempt = millis();

  Serial.println("[INFO] Allowing sensors to settle...");
  delay(STARTUP_SETTLE_MS);
}

// --------------------------- SENSOR ACQUISITION --------------------------

void readDHT22() {
  const float newTemperature = dht.readTemperature();
  const float newHumidity = dht.readHumidity();

  const bool valid = isfinite(newTemperature) &&
                     isfinite(newHumidity) &&
                     newTemperature >= -40.0F && newTemperature <= 80.0F &&
                     newHumidity >= 0.0F && newHumidity <= 100.0F;

  if (valid) {
    dhtTemperatureC = newTemperature;
    humidityPercent = newHumidity;
    dhtOK = true;
  } else {
    dhtOK = false;
    dhtTemperatureC = NAN;
    humidityPercent = NAN;
    Serial.println("[ERROR] DHT22 read failed or returned an invalid value");
  }
}

void readBMP280() {
  if (!bmpOK) {
    return;
  }

  const float newTemperature = bmp.readTemperature();
  const float newPressure = bmp.readPressure() / 100.0F;

  const bool valid = isfinite(newTemperature) &&
                     isfinite(newPressure) &&
                     newTemperature >= -40.0F && newTemperature <= 85.0F &&
                     newPressure >= 300.0F && newPressure <= 1100.0F;

  if (valid) {
    bmpTemperatureC = newTemperature;
    pressureHpa = newPressure;
  } else {
    bmpOK = false;
    bmpTemperatureC = NAN;
    pressureHpa = NAN;
    Serial.println("[ERROR] BMP280 read failed or returned an invalid value");
  }
}

// Print a numeric CSV field, or NA when that sensor is unavailable.
void printValueOrNA(bool valid, float value, uint8_t decimalPlaces) {
  if (valid) {
    Serial.print(value, decimalPlaces);
  } else {
    Serial.print("NA");
  }
}

void logSensorData() {
  // CSV order: timestamp_ms,DHT_status,temp_C,humidity_pct,
  //            BMP_status,BMP_temp_C,pressure_hPa
  Serial.print("DATA,");
  Serial.print(millis());
  Serial.print(',');
  Serial.print(dhtOK ? "OK" : "ERR");
  Serial.print(',');
  printValueOrNA(dhtOK, dhtTemperatureC, 1);
  Serial.print(',');
  printValueOrNA(dhtOK, humidityPercent, 1);
  Serial.print(',');
  Serial.print(bmpOK ? "OK" : "ERR");
  Serial.print(',');
  printValueOrNA(bmpOK, bmpTemperatureC, 1);
  Serial.print(',');
  printValueOrNA(bmpOK, pressureHpa, 2);
  Serial.println();
}

void readAllSensors() {
  readDHT22();
  readBMP280();
  logSensorData();
}

// --------------------------- DISPLAY UPDATE ------------------------------

void updateDisplay() {
  if (!oledOK) {
    return;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);

  display.setCursor(0, 0);
  display.print("SMART WEATHER");
  display.setCursor(98, 0);
  display.print("LIVE");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setCursor(0, 14);
  display.print("Temp: ");
  if (dhtOK) display.print(dhtTemperatureC, 1);
  else display.print("--.-");
  display.print(" C");

  display.setCursor(0, 25);
  display.print("Humidity: ");
  if (dhtOK) display.print(humidityPercent, 1);
  else display.print("--.-");
  display.print(" %");

  display.setCursor(0, 36);
  display.print("Pressure: ");
  if (bmpOK) display.print(pressureHpa, 1);
  else display.print("---.-");
  display.print(" hPa");

  display.setCursor(0, 47);
  display.print("BMP Temp: ");
  if (bmpOK) display.print(bmpTemperatureC, 1);
  else display.print("--.-");
  display.print(" C");

  display.setCursor(0, 57);
  display.print("DHT:");
  display.print(dhtOK ? "OK" : "ERR");
  display.print("  BMP:");
  display.print(bmpOK ? "OK" : "ERR");
  display.display();
}

// --------------------------- FAULT RECOVERY ------------------------------

void retryUnavailableDevices(unsigned long now) {
  if (!bmpOK && (now - lastBmpInitAttempt >= DEVICE_RETRY_INTERVAL_MS)) {
    lastBmpInitAttempt = now;
    initializeBMP280();
  }

  if (!oledOK && (now - lastOledInitAttempt >= DEVICE_RETRY_INTERVAL_MS)) {
    lastOledInitAttempt = now;
    initializeOLED();
  }
}

// --------------------------- ARDUINO ENTRY POINTS ------------------------

void setup() {
  initializeSystem();

  // Print a header so serial output can be copied into a CSV file.
  Serial.println("record_type,timestamp_ms,dht_status,temp_C,humidity_pct,bmp_status,bmp_temp_C,pressure_hPa");

  readAllSensors();
  updateDisplay();

  lastSensorRead = millis();
  lastDisplayUpdate = millis();
}

void loop() {
  const unsigned long now = millis();

  // Retry I2C peripherals that were not detected or later became unavailable.
  retryUnavailableDevices(now);

  // Sensor acquisition is slower than display refresh to respect DHT22 timing.
  if (now - lastSensorRead >= SENSOR_INTERVAL_MS) {
    lastSensorRead = now;
    readAllSensors();
  }

  // The OLED redraws the most recently acquired values between sensor reads.
  if (now - lastDisplayUpdate >= DISPLAY_INTERVAL_MS) {
    lastDisplayUpdate = now;
    updateDisplay();
  }

  // Short cooperative yield; the periodic tasks are scheduled with millis().
  delay(LOOP_YIELD_MS);
}
