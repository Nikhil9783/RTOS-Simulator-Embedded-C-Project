# ESP32 FreeRTOS demo port

This standalone ESP-IDF project demonstrates the simulator's task and peripheral ideas using the ESP32's real FreeRTOS scheduler. It is intentionally separate from the host simulator: the host `ucontext`/Windows Fiber context backends are not used on the microcontroller.

## Included demo

- A network-event producer and logger connected by a FreeRTOS queue
- A mutex protecting shared log output (FreeRTOS mutexes provide priority inheritance)
- An LED task using a configurable GPIO
- A debounced active-low GPIO button interrupt that queues a button event from ISR context
- An ADC1 task that queues calibrated millivolt readings when eFuse calibration is available, otherwise raw ADC samples
- A periodic ESP timer that notifies a reporting task every five ticks

The example uses ESP-IDF and its bundled FreeRTOS implementation. It does not port the host scheduler, host stack watermarking, POSIX APIs, or the host memory pool.

## Requirements

- ESP-IDF 5.x with its toolchain and environment configured
- An ESP32 development board with a usable LED GPIO
- USB cable and serial port access for flashing and monitoring

Defaults are LED GPIO 2, button GPIO 4 (connect a momentary button to ground), and ADC1 channel 6 (GPIO34 on the original ESP32). Change these in `idf.py menuconfig` under **Embedded RTOS simulator ESP32 demo** to match your board. Connect the analog sensor output to the selected ADC1 pin and keep its voltage within the board's safe ADC input range. The button uses a 200 ms software debounce. ADC calibration uses the ESP-IDF line-fitting scheme when supported and available; otherwise the application reports raw readings. Calibrated millivolts are not automatically converted to sensor-specific units.

## Build and flash

From this directory, in an ESP-IDF terminal:

```bash
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p PORT flash monitor
```

Replace `PORT` with the board's serial port, such as `COM3` on Windows or `/dev/ttyUSB0` on Linux. Press `Ctrl+]` to exit the monitor.
