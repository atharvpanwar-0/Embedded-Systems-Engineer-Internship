# Week 4 - System Integration and Final Testing

## Project
**Smart Weather Station: ESP32 Environmental Monitor** (AERIS project)

This folder contains the final integrated firmware build, interface and integration notes, a system test plan, and the Week 4 report. It carries forward the Week 1 hardware design, Week 2 firmware structure, and Week 3 debugging/diagnostic improvements.

## Integrated hardware
- DOIT ESP32 DevKit V1
- DHT22 on GPIO 4
- BMP280 on I2C GPIO 21/22 (address 0x76, with 0x77 fallback)
- SSD1306 OLED on I2C GPIO 21/22 (address 0x3C)
- USB power/USB-to-UART serial at 115200 baud

## Main firmware
`Firmware/Final/Smart_Weather_Station_Final_Integrated.ino`

It integrates periodic sensor acquisition (2,500 ms), OLED service checks (500 ms), peripheral retry scheduling (5,000 ms), DATA/METRIC serial records, status validation and diagnostic counters. Serial commands `D`, `B` and `N` provide software-only invalid-sample tests.

## Run instructions
1. Open the existing BenchTwin Weather Station project or the corresponding ESP32 Arduino project.
2. Preserve the Week 1 wiring and use the final integrated `.ino` file.
3. Confirm the DOIT ESP32 DevKit V1 / compatible ESP32 Arduino board target.
4. Install the ESP32 Arduino core, DHT sensor library, Adafruit BMP280, Adafruit GFX and Adafruit SSD1306 libraries.
5. Compile and start the simulation/upload.
6. Open Serial Monitor at 115200 baud.
7. Execute the test plan in `Testing/Week4_Test_Plan_and_Results.csv` and save screenshots/logs in `Evidence/`.

## Test commands
- `D`: toggle forced invalid DHT22 samples.
- `B`: toggle forced invalid BMP280 samples.
- `N`: restore normal sample mode.

These are software fault-injection controls, not electrical disconnection tests.

## Validation status
The test plan is supplied with statuses set to `Pending`. Run the final firmware and update the actual observations before marking any test as passed. Week 1 simulator observations are baseline evidence only; they are not Week 4 final test results. No physical hardware validation is claimed unless separately performed.

## Folder guide
- `Reports/` - Week 4 DOCX and PDF report.
- `Firmware/Final/` - final integrated firmware.
- `Firmware/Reference/` - Week 2 baseline and Week 3 optimized references.
- `Integration/` - interface matrix, code excerpts and challenge register.
- `Testing/` - test plan, validation status and evidence guide.
- `Diagrams/` - system block diagram, flowchart, timing reference and schematic.
- `Hardware/` - BenchTwin 3D circuit image.
- `Evidence/` - add Week 4 runtime screenshots and serial logs here.
