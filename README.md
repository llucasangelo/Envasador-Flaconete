[🇧🇷 Português](README.pt-BR.md) | 🇺🇸 English

# Vial Filling Machine (Envasador de Flaconetes)

An automatic machine for filling **10 mL** and **15 mL** vials, built for a **compounding pharmacy**. It positions vials on a 10-slot rotary table, detects whether a vial is present in each slot, doses the liquid by pump run time, and counts the units filled, all controlled from a touchscreen interface.

<!-- Main photo of the machine -->
<p align="center">
  <img src="docs/images/maquina.jpg" alt="Vial Filling Machine" width="700">
</p>

## Table of Contents

- [Overview](#overview)
- [How It Works](#how-it-works)
- [User Interface (HMI)](#user-interface-hmi)
- [Safety](#safety)
- [Hardware](#hardware)
- [Pin Map](#pin-map)
- [Software](#software)
- [Parameters and Calibration](#parameters-and-calibration)
- [Usage](#usage)
- [Repository Structure](#repository-structure)
- [Photos](#photos)
- [Author and License](#author-and-license)

## Overview

In a compounding pharmacy, filling small volumes by hand is slow and hard to standardize. This project automates that step:

- Fills **10 mL or 15 mL**, selected on the screen.
- **10 slots** on the rotary table per cycle.
- **Automatic vial detection** with a distance sensor (ToF), so no product is wasted on empty slots.
- On-screen **counter** of filled units.
- **Emergency button** that immediately cuts the pump, valve and motor.
- **Manual mode** to fill/empty the line (priming and cleaning).

## How It Works

### Automatic cycle

1. The operator selects the volume (**10 mL** or **15 mL**) and taps **Start**.
2. The table confirms it is at its initial position (*home*) using the limit switch.
3. For each of the 10 slots:
   - The ToF sensor measures the distance and decides whether a vial is there.
   - **If present:** the solenoid valve and the pump run for the time that matches the selected volume. Fill progress appears on the screen, updated in 10% steps.
   - When done, the pump and valve turn off, the counter is incremented, and the table rotates to the next slot.
   - **If absent:** nothing is dispensed and the table advances to the next slot.
4. After the 10 slots, the table **returns home** and the cycle ends.

```mermaid
flowchart TD
    A[Select 10 mL / 15 mL] --> B[Tap Start]
    B --> C{Table at home?}
    C -- no --> C
    C -- yes --> D[Read ToF sensor]
    D --> E{Vial detected?}
    E -- yes --> F[Turn on valve + pump]
    F --> G[Wait for volume time<br/>update % on screen]
    G --> H[Turn off pump + valve<br/>counter +1]
    H --> I[Rotate table to next slot]
    E -- no --> J{2 empty in a row?}
    J -- yes --> K[Return home and stop]
    J -- no --> I
    I --> L{All 10 slots done?}
    L -- no --> D
    L -- yes --> K
```

### Time-based dosing

Volume is controlled by the **pump run time**, calibrated experimentally:

| Volume | Fill time |
|--------|-----------|
| 15 mL  | 11.3 s    |
| 10 mL  | 6.8 s     |

### Table movement

The table is driven by a **stepper motor** through a driver with *enable*, *direction* and *pulse* signals. Each slot advance equals **36°** (360° ÷ 10 slots) and uses 963 pulses. After each rotation the system waits 200 ms for the vial to settle, then reads the sensor using the **average of 5 measurements** to avoid false readings.

### Vial detection

A **VL53L0X** Time-of-Flight sensor (I²C) measures the distance to the filling position. If the distance is less than or equal to the configured threshold (**155 mm**), a vial is considered present. In 10 mL mode, the threshold used after the table rotates is **115 mm**.

### Holder check (10 mL vs 15 mL)

A second sensor (digital input) reports which mechanical holder/position is installed on the machine. If the selection made on the screen **does not match** the installed holder, filling is blocked and the HMI shows a warning screen, preventing the wrong volume from being dispensed.

## User Interface (HMI)

The machine is operated from a **Nextion** touchscreen, which talks to the Arduino over serial (9600 baud).

| Page | Function |
|------|----------|
| 0 | Main screen: 10/15 mL selection, **Start**, **Reset counter**, fill percentage and unit counter |
| 1 | Manual mode: **Fill** button toggles pump and valve (line priming and cleaning) |
| 2 | **Emergency** screen |
| 4 | Warning: **selected volume does not match** the installed holder |

<!-- HMI screenshots/photos -->
<p align="center">
  <img src="docs/images/ihm-principal.jpg" alt="HMI main screen" width="320">
  <img src="docs/images/ihm-manual.jpg" alt="HMI manual mode screen" width="320">
</p>

## Safety

The firmware includes several protections:

- **Emergency button:** when pressed, it turns off the pump and valve, disables the motor driver (the table is released) and shows the emergency screen. When released, the machine returns to the main screen, re-enables the driver and goes back home if needed.
- **Vial lost during filling:** if the vial stops being detected while the pump is on, the pump and valve are turned off immediately.
- **Fill timeout:** filling is forced to stop if it exceeds 2× the expected time.
- **Two empty slots in a row:** the cycle ends and the table returns home, avoiding a full rotation with no vials.
- **Holder check:** prevents starting with a volume different from the installed holder.
- **Pump and valve off by default** at startup.

## Hardware

| Component | Function |
|-----------|----------|
| Arduino microcontroller | Main control <!-- fill in the board model (Uno, Mega, Nano...) --> |
| Nextion display | Touchscreen interface (HMI) |
| VL53L0X distance sensor | Vial presence detection (I²C) |
| Stepper motor + driver | Rotates the 10-slot table <!-- fill in motor and driver models --> |
| Pump | Liquid dosing <!-- fill in type (peristaltic, diaphragm...) --> |
| Solenoid valve | Opens/closes the filling line |
| Relay module | Switches pump and valve (active-low) |
| Limit switch | Table home reference |
| Position sensor (photoelectric) | Identifies the 10/15 mL holder |
| Emergency button | Immediate stop |

<!-- Photo of the electronics / panel -->
<p align="center">
  <img src="docs/images/painel-eletrico.jpg" alt="Electrical panel" width="500">
</p>

## Pin Map

| Pin | Name in code | Type | Function |
|-----|--------------|------|----------|
| D2 | `Bomba` | Output | Drives the pump (LOW = on) |
| D3 | `ValvulaSolenoide` | Output | Drives the valve (LOW = open) |
| D4 | `FimDeCurso` | Input (pull-up) | Home limit switch |
| D5 | `Habilita` | Output | Driver enable (LOW = motor active) |
| D6 | `Direcao` | Output | Motor direction |
| D7 | `Pulso` | Output | Step pulses |
| D8 | `Emergencia` | Input (pull-up) | Emergency button |
| D9 | `FimDeCursoTOF` | Input (pull-up) | 10/15 mL holder position sensor |
| SDA / SCL | — | I²C | VL53L0X sensor |
| TX / RX | — | Serial 9600 | Nextion display |

## Software

The firmware is a single Arduino sketch: [`Envasador_2.0/Envasador_REV2.0/Envasador_REV2.0.ino`](Envasador_2.0/Envasador_REV2.0/Envasador_REV2.0.ino).

### Libraries

- **Nextion** (ITEAD): communication and touch events with the HMI.
- **VL53L0X** (Pololu): distance sensor readings.
- **Wire**: I²C bus (included with the IDE).

### Code organization

| Function | What it does |
|----------|--------------|
| `setup()` | Initializes serial, I²C, sensor, Nextion, pins and button callbacks |
| `loop()` | Handles the HMI, checks emergency and holder, reads the sensor and runs the filling |
| `Envase()` | State machine for the filling cycle |
| `girarMotor()` | Advances the table one slot and takes a filtered sensor reading |
| `retornarHome()` | Rotates the table until the limit switch is triggered |
| `verificarEmergencia()` | Handles the emergency button |
| `verificaPosicaoSensor()` | Checks that the selected volume matches the installed holder |
| `lerDistanciaFiltrada()` | Average of several ToF readings |
| `Callback*()` | HMI button events |

## Parameters and Calibration

The main settings are at the top of the sketch:

```cpp
#define LIMITE_DETECCAO 155          // mm: max distance to consider a vial present
const int Tempo15ml = 11300;         // ms of pumping for 15 mL
const int Tempo10ml = 6800;          // ms of pumping for 10 mL
const int totalEspacos = 10;         // table slots
const Parametros ParametrosFlaconete = { 963, 300 };  // pulses per slot, µs between pulses
```

- **Wrong volume?** Adjust `Tempo15ml` / `Tempo10ml` after measuring the actual dispensed volume.
- **Table too fast or slow?** Change the second value of `ParametrosFlaconete` (higher = slower).
- **Table not stopping exactly on the slot?** Adjust the number of pulses (first value).
- **Detection failing?** Adjust `LIMITE_DETECCAO` according to the sensor and vial height.

## Usage

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) and the **Nextion** and **VL53L0X** libraries.
2. Upload the `.ino` file to the Arduino board.
3. Load the interface project onto the Nextion display.
4. Mount the holder for the desired volume and place the vials on the table.
5. With the liquid connected, use **manual mode** (page 1) to prime the pump and fill the line.
6. Go back to the main screen, choose **10 mL** or **15 mL** and tap **Start**.
7. Follow the percentage and counter on the screen. At the end of the cycle, the table returns home.

> In case of any abnormal behavior, press the **emergency** button.

## Repository Structure

```
Envasador-Flaconete/
├── Envasador_2.0/
│   └── Envasador_REV2.0/
│       └── Envasador_REV2.0.ino   # Arduino firmware
├── docs/
│   └── images/                    # project photos
├── LICENSE
├── README.md                      # English
└── README.pt-BR.md                # Portuguese
```

## Photos

<!-- Add your photos to docs/images/ and adjust the names below -->

| | |
|---|---|
| ![Overview](docs/images/foto-1.jpg) | ![Rotary table](docs/images/foto-2.jpg) |
| ![Filling nozzle](docs/images/foto-3.jpg) | ![Machine running](docs/images/foto-4.jpg) |

<!-- Optional: demo video -->
<!-- [▶ Watch the demo](VIDEO_URL) -->

## Author and License

Developed by **Lucas Angelo**.

Released under the **MIT** license. See the [LICENSE](LICENSE) file.
