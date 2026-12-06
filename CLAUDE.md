# ACS Bitaxe LCD (800x480) firmware

ESP32-S3 firmware for the Waveshare 4.3" touch LCD add-on. LVGL 8.4 + Arduino-as-component on ESP-IDF 5.1. The UI gets miner data from esp-miner over a UART register protocol (BAP, see `main/BAP.cpp` and `include/BAP.h`).

## Check UI changes with the desktop simulator

Build and flash take minutes. Use the simulator in `sim/` for every UI change:

```bash
make -C sim shot SCREEN=home        # writes sim/out/home.png; open it to check the result
make -C sim shots                   # all screens
make -C sim shot SCREEN=home FIXTURE=fixtures/overheat.json
```

- Look at the PNG after each change. Do not report a UI change as done without a screenshot.
- Add a fixture in `sim/fixtures/` to show a state (alarms, offline, edge-case values).
- A new UI source file must also go into `FW_SOURCES` in `sim/CMakeLists.txt`.
- The simulator cannot show frame rate, memory limits or touch feel. Say so when a change could affect them.

See `sim/README.md` for details.
