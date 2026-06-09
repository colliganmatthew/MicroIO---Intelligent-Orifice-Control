# MicroIO Intelligent Orifice Controller

ESP32 · FreeRTOS · SCPI · MQTT · PlatformIO

A fully automated orifice control system for test cell use. A stepper motor
with quadrature encoder drives a 3D-printed block along a threaded rod,
covering 0–100% of a circular orifice cutout. Replaces manually-swapped
orifice plates in motor life test rigs and flow-critical test cases.

---

## Hardware

| Component          | Connection                                          |
| ------------------ | --------------------------------------------------- |
| Big Easy Driver    | STEP→GPIO25, DIR→GPIO26, SLEEP→GPIO27, RST→GPIO14   |
|                    | MS1→GPIO12, MS2→GPIO13 (1/8 microstepping default)  |
| Quadrature encoder | A→GPIO32, B→GPIO33                                  |
| SSD1306 OLED       | SDA→GPIO21, SCL→GPIO22 (I2C, addr 0x3C)            |
| DHT22/DHT11        | DATA→GPIO4 (change `DHT_TYPE` in config.h for DHT11)|
| Button NEXT        | GPIO34 (active LOW, internal pull-up)               |
| Button BACK        | GPIO35 (active LOW, internal pull-up)               |
| Button CONFIRM     | GPIO36 (active LOW, internal pull-up)               |

All GPIO assignments are in `src/config.h`.

---

## Project structure

```
src/
├── main.cpp                     Entry point — init, self-tests, task launch
├── config.h                     All tunables: pins, credentials, thresholds
├── core/
│   ├── debug.h                  DBG() macro — zero cost when disabled
│   ├── shared_state.h           OrificeState struct, mutex, queues, StateLock
│   └── shared_state.cpp
├── scpi/
│   ├── scpi_commands.h          Registry interface
│   └── scpi_commands.cpp        All command handlers + registry table
└── tasks/
    ├── task_wifi.h/.cpp         WiFi connect + reconnect         (Core 0, Pri 4)
    ├── task_serial.h/.cpp       UART reader → queue              (Core 0, Pri 4)
    ├── task_motor.h/.cpp        Stepper + stall detect + cal FSM (Core 0, Pri 4)
    ├── task_encoder.h/.cpp      Quadrature encoder + area calc   (Core 0, Pri 4)
    ├── task_scpi.h/.cpp         SCPI dispatcher                  (Core 0, Pri 3)
    ├── task_dht.h/.cpp          DHT11/22 ambient sensor          (Core 0, Pri 2)
    ├── task_mqtt.h/.cpp         MQTT telemetry publish           (Core 0, Pri 2)
    ├── task_button.h/.cpp       Debounced button events          (Core 1, Pri 3)
    ├── task_display.h/.cpp      SSD1306 OLED 5-screen UI         (Core 1, Pri 2)
    └── task_error.h/.cpp        Error queue + heap watchdog      (Core 1, Pri 1)
```

---

## Quick start

1. Edit `src/config.h` — fill in WiFi credentials, MQTT broker, GPIO pins.
2. Flash: `pio run -e esp32dev --target upload`
3. Open serial monitor at 115200 baud.
4. Send `SYST:HELP?` to list all SCPI commands.
5. Send `CAL:RUN` to run the calibration routine.
6. After calibration, send `MOT:POS 50` to move to 50% open.

---

## Calibration

The calibration routine determines the exact encoder counts at the fully-closed
and fully-open mechanical end-stops. Stall detection (no encoder movement over
3 consecutive 150 ms windows) identifies each end-stop without limit switches.
Calibration data is saved to NVS (flash) and survives power cycles.

**First boot:** calibration is required before any move commands will execute.

```
CAL:RUN         — Start calibration (also accessible from CALIBRATE screen)
CAL:STAT?       — Poll progress
CAL:CLEAR       — Erase calibration (forces recalibration)
```

From the OLED: navigate to screen 4 (CALIBRATE) with NEXT/BACK, press CONFIRM.

---

## OLED Screens

Navigate with NEXT / BACK buttons. CONFIRM on the CALIBRATE screen triggers a
calibration run.

| Screen | Content                                           |
| ------ | ------------------------------------------------- |
| 0 STATUS | Progress bar, % open, open area mm², speed    |
| 1 AMBIENT | Temperature (°C), humidity (%RH)             |
| 2 NETWORK | WiFi status + IP, MQTT status                |
| 3 MOTOR  | Encoder count, motion state, speed, cal flag  |
| 4 CALIBRATE | Calibration phase / status + instructions |

---

## SCPI commands

Connect a serial terminal at 115200 baud. Commands are case-insensitive.

### System
| Command        | Description                                |
| -------------- | ------------------------------------------ |
| `*IDN?`        | Instrument identification                  |
| `*RST`         | Reset parameters to defaults, stop motor   |
| `SYST:ERR?`    | Query and clear last error                 |
| `SYST:HELP?`   | List all registered commands               |
| `SYST:UPTIME?` | Uptime (ms)                                |
| `SYST:HEAP?`   | Free heap (bytes)                          |
| `TEST:ALL`     | Run built-in self-test                     |
| `WIFI:STAT?`   | WiFi connected: 1=yes                      |

### Measurements
| Command      | Description                              |
| ------------ | ---------------------------------------- |
| `MEAS:POS?`  | Current position (%)                     |
| `MEAS:AREA?` | Open orifice area (mm²)                  |
| `MEAS:ALL?`  | All measurements as JSON                 |
| `MEAS:TEMP?` | Ambient temperature (°C)                 |
| `MEAS:HUM?`  | Ambient humidity (%RH)                   |

### Motor / position
| Command          | Description                                         |
| ---------------- | --------------------------------------------------- |
| `MOT:POS <n>`    | Move to absolute position 0–100 %                   |
| `MOT:POS?`       | Query current position %                            |
| `MOT:SPEED <n>`  | Set speed (steps/s, range 50–1600)                  |
| `MOT:SPEED?`     | Query current speed                                 |
| `MOT:STOP`       | Immediate stop                                      |
| `MOT:JOG <n>`    | Relative jog in encoder steps (signed, e.g. -50)    |
| `MOT:STAT?`      | Motion state (IDLE / MOVING_OPEN / STALLED / …)    |

### Calibration
| Command      | Description                    |
| ------------ | ------------------------------ |
| `CAL:RUN`    | Start calibration routine      |
| `CAL:STAT?`  | Query calibration phase        |
| `CAL:CLEAR`  | Erase saved calibration        |

### MQTT
| Command          | Description                             |
| ---------------- | --------------------------------------- |
| `MQTT:EN ON\|OFF` | Enable/disable MQTT publishing         |
| `MQTT:EN?`       | Query enable state                      |
| `MQTT:INTV <ms>` | Set publish interval (min 500 ms)       |
| `MQTT:INTV?`     | Query publish interval                  |
| `MQTT:PUB`       | Force immediate publish                 |
| `MQTT:STAT?`     | Broker connected: 1=yes                 |

---

## MQTT topics

All topics are prefixed with `MQTT_TOPIC_BASE` (default `orifice/ctrl01`).

| Topic              | Content                                 |
| ------------------ | --------------------------------------- |
| `.../position`     | Position % (float string)               |
| `.../area`         | Open area mm² (float string)            |
| `.../temperature`  | Temperature °C                          |
| `.../humidity`     | Humidity %RH                            |
| `.../speed`        | Motor speed steps/s                     |
| `.../motion`       | Motion state string                     |
| `.../calibrated`   | `"1"` or `"0"`                          |
| `.../telemetry`    | Full JSON snapshot                      |
| `.../status`       | `"online"` / `"offline"` (LWT)          |

---

## Adding a SCPI command

1. Forward-declare the handler at the top of `scpi_commands.cpp`.
2. Implement it.
3. Add one row to `g_scpiRegistry[]`.

No other files change.

## Adding a sensor

1. `config.h` — add pin/timing constants
2. `core/shared_state.h` — add fields to `OrificeState`
3. `tasks/task_xxx.h/.cpp` — create sampling task
4. `scpi/scpi_commands.cpp` — forward declare, write handlers, add registry rows
5. `tasks/task_display.cpp` — snapshot new fields, add display row
6. `main.cpp` — call `taskXxxSelfTest()` and `taskXxxStart()`

---

## Configuration reference (`src/config.h`)

Key settings — edit before first flash:

| Define                | Default         | Description                            |
| --------------------- | --------------- | -------------------------------------- |
| `DEBUG_ENABLED`       | `1`             | Verbose debug (0 = silent)             |
| `ORIFICE_DIAMETER_MM` | `25.0`          | Circular orifice diameter (mm)         |
| `DHT_TYPE`            | `DHT22`         | Change to `DHT11` for DHT11            |
| `WIFI_SSID`           | —               | WiFi network name                      |
| `WIFI_PASSWORD`       | —               | WiFi password                          |
| `MQTT_BROKER_HOST`    | `192.168.1.100` | Broker IP or hostname                  |
| `MQTT_CLIENT_ID`      | `orifice-ctrl-01`| Unique device ID — change per unit    |
| `MQTT_TOPIC_BASE`     | `orifice/ctrl01` | MQTT topic prefix — change per unit   |
| `STEPPER_DEFAULT_SPEED_STEPS_S` | `400` | Default travel speed             |
| `STALL_TICKS_THRESHOLD`| `2`            | Encoder ticks per observation window  |
| `STALL_OBSERVE_MS`    | `150`           | Stall observation window (ms)         |
| `STALL_CONFIRM_COUNT` | `3`             | Consecutive stall windows to confirm  |

---

## Supported boards (platformio.ini)

| Environment            | Board                  |
| ---------------------- | ---------------------- |
| `esp32dev`             | Generic ESP32 devkit (primary) |
| `esp32-s3-devkitc-1`   | ESP32-S3 DevKit        |
| `esp32-c3-devkitm-1`   | ESP32-C3 (single-core) |
| `wemos_d1_mini32`      | Wemos D1 Mini32        |
| `ttgo-t1`              | TTGO T-Display ESP32   |

> **ESP32-C3 note:** single-core; set `-DSINGLE_CORE_BOARD=1` in
> `build_flags` (already done in `platformio.ini`). All tasks pin to core 0.
