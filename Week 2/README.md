# Week 2 - Firmware Development and Implementation

## Project
Smart Weather Station: ESP32 Environmental Monitor

This folder contains the Week 2 Arduino C++ firmware for the hardware designed in Week 1. It reads temperature and humidity from a DHT22, pressure and barometric temperature from a BMP280, displays the latest readings on an SSD1306 OLED, and logs measurements and device status over USB serial.

## Hardware and pins
- ESP32 DevKit V1
- DHT22 DATA: GPIO 4
- BMP280 and OLED I2C: SDA GPIO 21, SCL GPIO 22
- OLED address: 0x3C
- BMP280 address: 0x76 first, then 0x77 fallback
- All modules: 3.3 V and common GND

## Firmware behaviour
- Samples DHT22 and BMP280 every 2500 ms.
- Refreshes OLED every 500 ms.
- Sends timestamped CSV-style readings and OK/ERR status at 115200 baud.
- Validates sensor readings and shows placeholders when data is unavailable.
- Retries BMP280 and OLED initialization every 5000 ms after failure.

## Required libraries
- ESP32 Arduino core
- DHT sensor library
- Adafruit BMP280 Library
- Adafruit GFX Library
- Adafruit SSD1306

## Run in BenchTwin
1. Open the Week 1 Weather Station project and retain its existing wiring.
2. Replace the code with `Smart_Weather_Station_Week2.ino`.
3. Confirm the DOIT ESP32 DevKit V1 board and required libraries.
4. Start the simulation and inspect the OLED and serial monitor (115200 baud).
5. Save screenshots of the running circuit, OLED and serial output.

## Run in Arduino IDE
1. Open `Smart_Weather_Station_Week2.ino`.
2. Select DOIT ESP32 DevKit V1 / ESP32 Dev Module and the correct port.
3. Install the libraries listed above, compile and upload.
4. Open Serial Monitor at 115200 baud.

## Wiring checks before physical use
- If using a bare DHT22, add a 4.7-10 kOhm DATA pull-up to 3.3 V unless the module already includes one.
- For BMP280 address 0x76, SDO is normally tied to GND; the firmware also tries 0x77.
- Ensure the shared I2C bus has an appropriate pull-up arrangement.

## Verification status
The firmware source is prepared. Capture the Week 2 compile/run output before marking tests as passed. The previous Week 1 simulation is not evidence that this updated version has been executed. No physical hardware test is claimed.
