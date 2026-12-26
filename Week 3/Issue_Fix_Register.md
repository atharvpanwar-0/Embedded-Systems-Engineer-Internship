# Week 3 Debugging Issue / Fix Register

| ID | Finding in Week 2 baseline | Impact | Week 3 treatment | Evidence required |
|---|---|---|---|---|
| DBG-01 | `updateDisplay()` was called every 500 ms and always sent a full SSD1306 frame, although the sensors were sampled every 2,500 ms. | Repeated I2C frame transfers with unchanged content. | Keep the 500 ms display-service check but add a dirty flag; transmit only after a new sample or status change. | Compare display frame counters during a steady run. |
| DBG-02 | `bmpOK` represented both successful BMP280 initialization and validity of the latest measurement. | A single invalid sample also made the device appear uninitialized to the retry routine. | Separate `bmpReady`, `bmpReadingValid`, and `bmpRetryRequested`. | Inject an invalid BMP280 sample and observe status and retry behaviour. |
| DBG-03 | No cumulative sensor error counts or execution-time metrics were emitted. | Difficult to quantify reliability or execution timing from serial output. | Add error counters, `micros()` timings, maximum loop time, display counters and free-heap telemetry. | Save `METRIC` records from the serial log. |
| DBG-04 | No repeatable software fault-injection controls were included. | Difficult to reproduce invalid-sample handling consistently. | Add serial commands `D`, `B` and `N` for controlled invalid-sample simulation. | Save serial output and OLED screenshot for each command. |

## Deliberately retained behaviour
- The 2,500 ms sensor interval is retained to respect the Week 1 DHT22 sampling requirement.
- The 500 ms display-service interval is retained. Only redundant full-frame I2C transmissions are skipped when no displayed data/status changed.
- The 2,000 ms startup settling delay is retained as an intentional startup wait.
- The short `delay(5)` loop yield is retained for cooperative ESP32 scheduling; it is not presented as a defect.

## Limitations
- Software fault injection demonstrates invalid-data handling, not a physically disconnected sensor.
- The Adafruit SSD1306 `display()` interface used here does not return a frame-transfer success status, so the firmware cannot independently confirm every runtime OLED bus transfer.
- Actual runtime timings, free heap and transfer counts must be captured from BenchTwin or the physical ESP32 before reporting measured improvements.
