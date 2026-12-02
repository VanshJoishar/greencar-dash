# DI0 waterproof page button — bench-test edition

This ZIP comes from the user's supplied GreenCar MicroSquirt + Wi-Fi project, with only the existing page-button implementation and CH422G read support changed. **No extra PCA9536 board.**

## Wiring (power OFF)
- Normally-open momentary button COM -> Waveshare green **GND** terminal.
- Normally-open button NO -> Waveshare green **DI0** terminal.
- Leave **DI COM** unconnected for the dry-contact configuration.
- Do not inject external voltage into DI0 for this test. Check actual labels on your 4.3B.

## Changed code
- `src/board/page_button.c` (incorrect old PCA9536/C extension) **removed**.
- `src/board/page_button.cpp` **new**, 50 ms poll and debounced one event per press.
- `src/board/ioexp.cpp` + `ioexp.h` **extended** with a CH422G DI0 read via I2C address 0x26; switch IO0-7 temporarily to input mode, restore 0x01 output mode and saved output latch immediately.
- Existing `main.cpp`, `ui.cpp`, `platformio.ini`, MicroSquirt decoder, Wi-Fi, 16 MHz display, 3-second boot logo are **unchanged**.

## Important limitation
The CH422G shares direction configuration across IO0–IO7; IO1/2/3 also control touch reset, backlight and LCD reset. This procedure **briefly tri-states them during each poll**. Restoration is immediate, but a display/backlight glitch or CAN-USB selection disturbance remains possible. Waveshare's official example uses the same mode switch to read DI inputs, but does not establish safe continuous polling with an active LCD/CAN device. Do not use as the sole on-track control until verified on the actual hardware. If flicker, LCD reset, or CAN interruption occurs, revert the build; no fully risk-free software-only approach has been established.

## Upload
1. Extract into a NEW folder; do not merge into existing `.pio` or old project.
2. In VS Code terminal, `pio run -e dash_v3_sim -t upload` and test at rest, with no ECU.
3. Tap button once to cycle RACE -> ENGINE -> DIAG -> RACE. Touchscreen still works.
4. If stable, use `pio run -e dash_v3 -t upload` with the existing CAN wiring and validate CAN data.
5. No `.pio` build artifacts or cached packages are bundled.

## Validation status
Source wiring/functionality reviewed against Waveshare's pinout and CH422G sample driver. Hardware compilation and physical button/display testing not performed in this environment.
