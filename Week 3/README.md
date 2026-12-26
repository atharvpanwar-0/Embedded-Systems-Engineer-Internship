# Week 3 - Debugging and Performance Optimization

## Project
Smart Weather Station: ESP32 Environmental Monitor

This folder documents the Week 3 source review and optimization work based on the Week 2 ESP32 firmware. The original Week 2 source is preserved as the baseline. A revised firmware build adds diagnostic counters, timing instrumentation, controlled software fault injection, clearer BMP280 device/read status, and conditional OLED frame transfers.

## Folder guide
- `Firmware/Baseline/` - unchanged Week 2 firmware used as the comparison baseline.
- `Firmware/Optimized/` - Week 3 revised firmware.
- `Reports/` - Week 3 debugging and optimization report (DOCX and PDF).
- `Debugging/` - source-review notes and issue/fix register.
- `Testing/` - test plan and blank result-record template.
- `Performance_Graphs/` - configured schedule illustration (not measured runtime data).
- `Evidence/` - add screenshots and serial logs after running the firmware.

## Main findings from the Week 2 source review
1. The OLED was redrawn and the complete display buffer transmitted every 500 ms, even though fresh sensor samples arrive every 2,500 ms. This creates repeated transfers of unchanged content.
2. The Week 2 `bmpOK` flag represented both successful device initialization and the validity of the latest sample. A transient invalid sample could therefore trigger the device reinitialization path.
3. The Week 2 code did not record sensor-read duration, OLED-transfer duration, maximum loop execution time, free heap, or cumulative error counts.
4. The code did not include a simple repeatable software fault-injection control for Week 3 tests.

## Week 3 improvements
- Separate `bmpReady` from `bmpReadingValid` and use a retry-request flag.
- Keep the 500 ms display service check, but transmit the OLED frame only when new data or status makes the display dirty.
- Record diagnostic counters and `micros()` timing values; report free heap using the ESP32 Arduino API.
- Add serial commands for controlled invalid-sample tests: `D` toggles DHT22 invalid samples, `B` toggles BMP280 invalid samples, and `N` restores normal sample mode.
- Preserve the Week 1 hardware map and 2,500 ms sensor acquisition interval.

## Run and capture evidence
1. Open the same BenchTwin project used for Week 1/Week 2.
2. Replace the code with `Firmware/Optimized/AERIS_Week3_Optimized.ino`.
3. Compile/start the simulation and inspect the OLED and serial monitor at 115200 baud.
4. Run the cases in `Testing/Week3_Test_Plan.csv`.
5. Record actual values in `Testing/Week3_Measurement_Log.csv` and save screenshots/logs in `Evidence/`.
6. Do not mark a test PASS until the expected output is observed.

## Serial test commands
- `D` - toggle forced invalid DHT22 samples (software fault injection only).
- `B` - toggle forced invalid BMP280 samples (software fault injection only).
- `N` - disable both injected faults.

These commands simulate invalid sample values in software. They do not physically disconnect a sensor or demonstrate electrical fault recovery. Physical hardware tests have not been claimed.

## Verification status
The optimized source and test procedure are prepared for execution. Runtime compile/simulation results and measured performance values remain pending until the firmware is run in BenchTwin or on the ESP32 and evidence is recorded.
