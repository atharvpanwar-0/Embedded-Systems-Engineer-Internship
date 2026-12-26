# Week 3 Run Instructions

## A. Capture the baseline
1. Open the Week 1/Week 2 BenchTwin weather-station project.
2. Load `Firmware/Baseline/Smart_Weather_Station_Week2_Baseline.ino`.
3. Run with stable sensor inputs for 15-30 seconds.
4. Record the OLED redraw behaviour and save serial output if available.
5. Record the total display frame calls from source analysis if runtime counters are unavailable; identify this explicitly as static source analysis rather than a runtime measurement.

## B. Run the optimized build
1. Load `Firmware/Optimized/AERIS_Week3_Optimized.ino`.
2. Keep the Week 1 wiring and board selection unchanged.
3. Compile/start the simulation.
4. Set serial monitor to 115200 baud.
5. Run for at least 15 seconds with valid inputs.
6. Save `DATA` and `METRIC` serial records.

## C. Run controlled software fault tests
- Enter `D` to toggle forced invalid DHT22 samples.
- Enter `B` to toggle forced invalid BMP280 samples.
- Enter `N` to turn both fault injections off.
- Wait for the next 2,500 ms sampling cycle after each command.
- Confirm that the relevant status becomes ERR and values become NA, while the other sensor path continues.
- Send `N` and verify recovery on subsequent valid samples.

If BenchTwin does not support serial input, change the initial values of `forceDhtInvalidSample` or `forceBmpInvalidSample` in the source and rebuild for each test. Label this as a source-configured software fault injection.

## D. Record results
1. Fill `Testing/Week3_Measurement_Log.csv` with measured values.
2. Update test statuses in `Testing/Week3_Test_Plan.csv` only after observing each expected result.
3. Save screenshots and serial logs under `Evidence/`.
4. Do not claim physical disconnection tests or measured power savings unless those tests were actually performed.
