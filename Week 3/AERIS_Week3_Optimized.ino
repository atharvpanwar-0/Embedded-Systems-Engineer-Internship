/*
  AERIS / SMART WEATHER STATION - WEEK 3 OPTIMIZED FIRMWARE
  Board      : DOIT ESP32 DEVKIT V1 (ESP32 Arduino core)
  Simulator  : BenchTwin (or compatible ESP32 Arduino environment)

  Hardware retained from the submitted Week 1 design:
    DHT22 DATA : GPIO 4
    I2C SDA    : GPIO 21 (BMP280 + SSD1306 OLED)
    I2C SCL    : GPIO 22 (BMP280 + SSD1306 OLED)
    Supply     : USB 5 V input; 3.3 V module rail; common GND

  Addresses:
    BMP280 : 0x76, then 0x77 fallback
    SSD1306: 0x3C

  Week 3 improvements over the Week 2 baseline:
    1. Separates BMP280 initialization state from sample validity.
    2. Uses a display-dirty flag: the 500 ms scheduler check remains,
       but a full OLED frame is transmitted only when new data/status exists.
    3. Adds error counters and micros()-based timing instrumentation.
    4. Adds serial fault-injection commands for controlled software tests:
         D = toggle forced DHT22 invalid-sample test
         B = toggle forced BMP280 invalid-sample test
         N = disable both forced invalid-sample tests
    5. Keeps fixed-size/static state and avoids Arduino String allocations.

  Important:
    - D/B commands simulate invalid sample data in software. They do not
      physically disconnect a sensor or prove electrical fault recovery.
    - The OLED library's display() method does not return a transfer status;
      runtime OLED bus failures cannot be confirmed by this API alone.
    - Record actual compile/run measurements in the supplied CSV templates.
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

// --------------------------- SCHEDULING ----------------------------------
constexpr uint32_t SENSOR_INTERVAL_MS = 2500;
constexpr uint32_t DISPLAY_CHECK_INTERVAL_MS = 500;
constexpr uint32_t DEVICE_RETRY_INTERVAL_MS = 5000;
constexpr uint32_t METRIC_INTERVAL_MS = 5000;
constexpr uint32_t STARTUP_SETTLE_MS = 2000;
constexpr uint32_t LOOP_YIELD_MS = 5;

// --------------------------- DEVICE OBJECTS ------------------------------
DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_BMP280 bmp;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --------------------------- LATEST MEASUREMENTS -------------------------
float dhtTemperatureC = NAN;
float humidityPercent = NAN;
float bmpTemperatureC = NAN;
float pressureHpa = NAN;

// Device readiness is deliberately separate from reading validity.
bool bmpReady = false;
bool oledReady = false;
bool dhtReadingValid = false;
bool bmpReadingValid = false;
bool bmpRetryRequested = false;
bool displayDirty = true;

// --------------------------- FAULT-INJECTION STATE -----------------------
bool forceDhtInvalidSample = false;
bool forceBmpInvalidSample = false;

// --------------------------- DIAGNOSTICS ---------------------------------
uint32_t dhtReadCount = 0;
uint32_t bmpReadCount = 0;
uint32_t dhtErrorCount = 0;
uint32_t bmpErrorCount = 0;
uint32_t bmpInitFailureCount = 0;
uint32_t oledInitFailureCount = 0;
uint32_t displayCheckCount = 0;
uint32_t displayFrameCount = 0;
uint32_t lastDhtReadUs = 0;
uint32_t lastBmpReadUs = 0;
uint32_t lastDisplayTransferUs = 0;
uint32_t maxLoopExecutionUs = 0;

// --------------------------- SCHEDULER TIMESTAMPS ------------------------
uint32_t lastSensorReadMs = 0;
uint32_t lastDisplayCheckMs = 0;
uint32_t lastBmpRetryMs = 0;
uint32_t lastOledRetryMs = 0;
uint32_t lastMetricMs = 0;

// --------------------------- FORWARD DECLARATIONS ------------------------
void initializeSystem();
bool initializeBMP280();
bool initializeOLED();
void readDHT22();
void readBMP280();
void readAllSensors();
void processSerialCommands();
void retryUnavailableDevices(uint32_t nowMs);
void updateDisplayIfDirty();
void logSensorData();
void logMetrics();
void printValueOrNA(bool valid, float value, uint8_t decimalPlaces);

// --------------------------- INITIALIZATION ------------------------------

bool initializeBMP280() {
  Serial.println("[INIT] Searching for BMP280 at 0x76...");

  if (bmp.begin(BMP_ADDRESS_PRIMARY)) {
    bmpReady = true;
    bmpRetryRequested = false;
    Serial.println("[INIT] BMP280 ready at 0x76");
    displayDirty = true;
    return true;
  }

  Serial.println("[INIT] Not found at 0x76; trying 0x77...");
  if (bmp.begin(BMP_ADDRESS_ALTERNATE)) {
    bmpReady = true;
    bmpRetryRequested = false;
    Serial.println("[INIT] BMP280 ready at 0x77");
    displayDirty = true;
    return true;
  }

  bmpReady = false;
  bmpRetryRequested = true;
  ++bmpInitFailureCount;
  Serial.println("[ERROR] BMP280 unavailable at 0x76 and 0x77");
  return false;
}

bool initializeOLED() {
  Serial.println("[INIT] Initializing SSD1306 OLED at 0x3C...");

  oledReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (!oledReady) {
    ++oledInitFailureCount;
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

  displayDirty = true;
  Serial.println("[INIT] OLED ready");
  return true;
}

void initializeSystem() {
  Serial.begin(115200);
  delay(50); // Allow the USB-serial connection to become ready.

  Serial.println();
  Serial.println("================================================");
  Serial.println("     AERIS - WEEK 3 DEBUG / OPTIMIZATION BUILD");
  Serial.println("================================================");
  Serial.println("Commands: D=toggle DHT fault, B=toggle BMP fault, N=normal");

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  dht.begin();
  Serial.println("[INIT] DHT22 initialized on GPIO 4");

  initializeOLED();
  initializeBMP280();

  const uint32_t now = millis();
  lastOledRetryMs = now;
  lastBmpRetryMs = now;

  Serial.println("[INFO] Allowing DHT22 to settle...");
  delay(STARTUP_SETTLE_MS);
}

// --------------------------- SENSOR ACQUISITION --------------------------

void readDHT22() {
  const uint32_t startUs = micros();
  ++dhtReadCount;

  const float newTemperature = dht.readTemperature();
  const float newHumidity = dht.readHumidity();

  bool valid = isfinite(newTemperature) &&
               isfinite(newHumidity) &&
               newTemperature >= -40.0F && newTemperature <= 80.0F &&
               newHumidity >= 0.0F && newHumidity <= 100.0F;

  // Controlled software fault injection for the Week 3 debugging exercise.
  if (forceDhtInvalidSample) {
    valid = false;
  }

  if (valid) {
    dhtTemperatureC = newTemperature;
    humidityPercent = newHumidity;
    dhtReadingValid = true;
  } else {
    dhtTemperatureC = NAN;
    humidityPercent = NAN;
    dhtReadingValid = false;
    ++dhtErrorCount;
    Serial.println("[ERROR] DHT22 sample invalid/unavailable");
  }

  lastDhtReadUs = micros() - startUs;
  displayDirty = true;
}

void readBMP280() {
  const uint32_t startUs = micros();
  ++bmpReadCount;

  if (!bmpReady) {
    bmpReadingValid = false;
    bmpTemperatureC = NAN;
    pressureHpa = NAN;
    lastBmpReadUs = micros() - startUs;
    displayDirty = true;
    return;
  }

  const float newTemperature = bmp.readTemperature();
  const float newPressure = bmp.readPressure() / 100.0F;

  bool valid = isfinite(newTemperature) &&
               isfinite(newPressure) &&
               newTemperature >= -40.0F && newTemperature <= 85.0F &&
               newPressure >= 300.0F && newPressure <= 1100.0F;

  // This simulates an invalid sample, not an electrical disconnection.
  if (forceBmpInvalidSample) {
    valid = false;
  }

  if (valid) {
    bmpTemperatureC = newTemperature;
    pressureHpa = newPressure;
    bmpReadingValid = true;
  } else {
    bmpTemperatureC = NAN;
    pressureHpa = NAN;
    bmpReadingValid = false;
    ++bmpErrorCount;
    Serial.println("[ERROR] BMP280 sample invalid/unavailable");

    // Do not mark the peripheral uninitialized for a test-only forced sample.
    // For a real invalid sample, request a controlled reinitialization attempt.
    if (!forceBmpInvalidSample) {
      bmpRetryRequested = true;
    }
  }

  lastBmpReadUs = micros() - startUs;
  displayDirty = true;
}

void readAllSensors() {
  readDHT22();
  readBMP280();
  logSensorData();
}

// --------------------------- SERIAL DATA LOGGING -------------------------

void printValueOrNA(bool valid, float value, uint8_t decimalPlaces) {
  if (valid) {
    Serial.print(value, decimalPlaces);
  } else {
    Serial.print("NA");
  }
}

void logSensorData() {
  // CSV: DATA,timestamp_ms,DHT_status,temp_C,humidity_pct,
  //      BMP_ready,BMP_status,BMP_temp_C,pressure_hPa
  Serial.print("DATA,");
  Serial.print(millis());
  Serial.print(',');
  Serial.print(dhtReadingValid ? "OK" : "ERR");
  Serial.print(',');
  printValueOrNA(dhtReadingValid, dhtTemperatureC, 1);
  Serial.print(',');
  printValueOrNA(dhtReadingValid, humidityPercent, 1);
  Serial.print(',');
  Serial.print(bmpReady ? "READY" : "NOT_READY");
  Serial.print(',');
  Serial.print(bmpReadingValid ? "OK" : "ERR");
  Serial.print(',');
  printValueOrNA(bmpReadingValid, bmpTemperatureC, 1);
  Serial.print(',');
  printValueOrNA(bmpReadingValid, pressureHpa, 2);
  Serial.println();
}

void logMetrics() {
  // METRIC,timestamp_ms,DHT_read_us,BMP_read_us,OLED_transfer_us,
  //        max_loop_us,free_heap_bytes,display_checks,display_frames,
  //        DHT_errors,BMP_errors,BMP_init_failures,OLED_init_failures
  Serial.print("METRIC,");
  Serial.print(millis());
  Serial.print(',');
  Serial.print(lastDhtReadUs);
  Serial.print(',');
  Serial.print(lastBmpReadUs);
  Serial.print(',');
  Serial.print(lastDisplayTransferUs);
  Serial.print(',');
  Serial.print(maxLoopExecutionUs);
  Serial.print(',');
  Serial.print(ESP.getFreeHeap());
  Serial.print(',');
  Serial.print(displayCheckCount);
  Serial.print(',');
  Serial.print(displayFrameCount);
  Serial.print(',');
  Serial.print(dhtErrorCount);
  Serial.print(',');
  Serial.print(bmpErrorCount);
  Serial.print(',');
  Serial.print(bmpInitFailureCount);
  Serial.print(',');
  Serial.println(oledInitFailureCount);
}

// --------------------------- DISPLAY UPDATE ------------------------------

void renderDisplay() {
  if (!oledReady) {
    return;
  }

  const uint32_t startUs = micros();

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);

  display.setCursor(0, 0);
  display.print("AERIS WEATHER");
  display.setCursor(98, 0);
  display.print("LIVE");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setCursor(0, 14);
  display.print("Temp: ");
  if (dhtReadingValid) display.print(dhtTemperatureC, 1);
  else display.print("--.-");
  display.print(" C");

  display.setCursor(0, 25);
  display.print("Humidity: ");
  if (dhtReadingValid) display.print(humidityPercent, 1);
  else display.print("--.-");
  display.print(" %");

  display.setCursor(0, 36);
  display.print("Pressure: ");
  if (bmpReadingValid) display.print(pressureHpa, 1);
  else display.print("---.-");
  display.print(" hPa");

  display.setCursor(0, 47);
  display.print("BMP Temp: ");
  if (bmpReadingValid) display.print(bmpTemperatureC, 1);
  else display.print("--.-");
  display.print(" C");

  display.setCursor(0, 57);
  display.print("DHT:");
  display.print(dhtReadingValid ? "OK" : "ERR");
  display.print(" BMP:");
  display.print(bmpReadingValid ? "OK" : "ERR");

  display.display();
  lastDisplayTransferUs = micros() - startUs;
  ++displayFrameCount;
}

void updateDisplayIfDirty() {
  ++displayCheckCount;
  if (!oledReady || !displayDirty) {
    return;
  }

  renderDisplay();
  displayDirty = false;
}

// --------------------------- FAULT RECOVERY ------------------------------

void retryUnavailableDevices(uint32_t nowMs) {
  if ((!bmpReady || bmpRetryRequested) &&
      (uint32_t)(nowMs - lastBmpRetryMs) >= DEVICE_RETRY_INTERVAL_MS) {
    lastBmpRetryMs = nowMs;
    initializeBMP280();
  }

  if (!oledReady &&
      (uint32_t)(nowMs - lastOledRetryMs) >= DEVICE_RETRY_INTERVAL_MS) {
    lastOledRetryMs = nowMs;
    initializeOLED();
  }
}

// --------------------------- CONTROLLED FAULT INJECTION ------------------

void processSerialCommands() {
  while (Serial.available() > 0) {
    const char command = (char)Serial.read();

    if (command == 'D' || command == 'd') {
      forceDhtInvalidSample = !forceDhtInvalidSample;
      displayDirty = true;
      Serial.print("[TEST] Forced DHT invalid sample: ");
      Serial.println(forceDhtInvalidSample ? "ON" : "OFF");
    } else if (command == 'B' || command == 'b') {
      forceBmpInvalidSample = !forceBmpInvalidSample;
      displayDirty = true;
      Serial.print("[TEST] Forced BMP invalid sample: ");
      Serial.println(forceBmpInvalidSample ? "ON" : "OFF");
    } else if (command == 'N' || command == 'n') {
      forceDhtInvalidSample = false;
      forceBmpInvalidSample = false;
      displayDirty = true;
      Serial.println("[TEST] Normal sensor sample mode restored");
    }
  }
}

// --------------------------- ARDUINO ENTRY POINTS ------------------------

void setup() {
  initializeSystem();

  Serial.println("record_type,timestamp_ms,dht_status,temp_C,humidity_pct,bmp_ready,bmp_status,bmp_temp_C,pressure_hPa");
  Serial.println("METRIC_HEADER,timestamp_ms,dht_read_us,bmp_read_us,oled_transfer_us,max_loop_us,free_heap_bytes,display_checks,display_frames,dht_errors,bmp_errors,bmp_init_failures,oled_init_failures");

  readAllSensors();
  renderDisplay();
  displayDirty = false;

  const uint32_t now = millis();
  lastSensorReadMs = now;
  lastDisplayCheckMs = now;
  lastMetricMs = now;
}

void loop() {
  const uint32_t loopStartUs = micros();
  const uint32_t nowMs = millis();

  processSerialCommands();
  retryUnavailableDevices(nowMs);

  if ((uint32_t)(nowMs - lastSensorReadMs) >= SENSOR_INTERVAL_MS) {
    lastSensorReadMs = nowMs;
    readAllSensors();
  }

  // Keep the Week 1 500 ms display service/check interval. The I2C frame is
  // sent only when a reading or status changes, avoiding redundant transfers.
  if ((uint32_t)(nowMs - lastDisplayCheckMs) >= DISPLAY_CHECK_INTERVAL_MS) {
    lastDisplayCheckMs = nowMs;
    updateDisplayIfDirty();
  }

  const uint32_t elapsedUs = micros() - loopStartUs;
  if (elapsedUs > maxLoopExecutionUs) {
    maxLoopExecutionUs = elapsedUs;
  }

  if ((uint32_t)(nowMs - lastMetricMs) >= METRIC_INTERVAL_MS) {
    lastMetricMs = nowMs;
    logMetrics();
  }

  delay(LOOP_YIELD_MS);
}
