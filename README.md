# STM32 Smart Home Monitoring & Security System

A compact smart-home monitoring and security project built around the **STM32F103C8T6 (Blue Pill)**. The firmware monitors temperature, ambient light, and motion, supports Normal and Security modes, controls indicator LEDs, and sends periodic status messages to an **Arduino Nano** over UART.

## Features

- **Temperature monitoring:** Reads an LM75 digital temperature sensor over I2C.
- **Temperature averaging:** Samples temperature every 500 ms and calculates an average over up to six samples (approximately 3 seconds).
- **Automatic lighting:** Reads the digital output of an LDR module and controls the light indicator LED.
- **Motion detection:** Reads an HC-SR501/PIR digital output. Motion indication is active only in Security mode.
- **Two operating modes:**
  - **Normal mode:** Automatic light control is active; the motion alarm output is disabled.
  - **Security mode:** Motion detection is enabled and the alarm LED turns on when motion is detected.
- **Mode selection:** A push button connected to an external interrupt toggles between Normal and Security modes.
- **UART telemetry:** Sends the current mode, averaged temperature, light state, and motion state to an Arduino Nano.

## Hardware

| Component | Purpose |
|---|---|
| STM32F103C8T6 Blue Pill | Main controller |
| LM75 | Digital temperature sensor |
| LDR module (digital output) | Ambient-light detection |
| HC-SR501 PIR sensor | Motion detection |
| Push button | Switch operating mode |
| LED | Automatic-light indicator |
| LED | Security-alarm indicator |
| Arduino Nano | Receives UART status messages |

## Pin Configuration

The following pin assignments are taken from the project's STM32CubeMX configuration and firmware.

| STM32 pin | Signal | Description |
|---|---|---|
| PA0 | BTN_MODE | Mode button; EXTI falling-edge interrupt |
| PA1 | PIR_SENSOR | PIR sensor digital output |
| PA2 | LDR_DIG | LDR module digital output |
| PA9 | USART1_TX | UART transmit to Arduino Nano |
| PA10 | USART1_RX | UART receive from Arduino Nano |
| PB0 | LED_LIGHT | Automatic-light indicator |
| PB1 | LED_ALARM | Security-alarm indicator |
| PB6 | I2C1_SCL | LM75 I2C clock |
| PB7 | I2C1_SDA | LM75 I2C data |

### Communication settings

| Interface | Configuration |
|---|---|
| I2C1 | 100 kHz, 7-bit addressing |
| LM75 address | 0x48 (7-bit default address used by the firmware) |
| USART1 | 9600 baud, 8 data bits, no parity, 1 stop bit |
| System clock | 72 MHz (HSE + PLL) |

> **Wiring notes**
> - Connect the STM32 and Arduino Nano grounds together.
> - Connect STM32 USART1_TX (PA9) to the Nano's RX input. Connect the Nano's TX to PA10 only if bidirectional communication is required.
> - Check the Nano board's logic voltage before connecting its TX pin to the STM32. The STM32F103 uses 3.3 V logic; use suitable level shifting where required.
> - Use appropriate pull-up resistors on the I2C bus if they are not already provided by the sensor module.
> - Verify the LDR module's output polarity. The current firmware treats a **HIGH** LDR digital output as darkness; change the condition in `Update_Sensors_And_Outputs()` if your module behaves the opposite way.

## UART Message Format

The STM32 periodically transmits a comma-separated status line at 9600 baud:

```text
MODE:NRM,TEMP:24.5,LDR:LIGHT,MOT:0
```

Fields:

| Field | Values | Meaning |
|---|---|---|
| `MODE` | `NRM` / `SEC` | Normal / Security mode |
| `TEMP` | Floating-point value | Averaged temperature in °C |
| `LDR` | `DARK` / `LIGHT` | Detected ambient-light state |
| `MOT` | `0` / `1` | No motion / motion detected |

Messages are terminated with CRLF (\\r\\n) and are sent approximately every 400 ms.

## Firmware Structure

Application-specific logic is separated from the CubeMX-generated initialization code.

```text
Core/
├── Inc/
│   └── app_home.h
└── Src/
    ├── app_home.c
    └── main.c

Drivers/
├── CMSIS/
└── STM32F1xx_HAL_Driver/

Final_home_system.ioc
STM32F103C8TX_FLASH.ld
```

### Main application functions

| Function | Responsibility |
|---|---|
| `AppHome_Init()` | Stores peripheral handles, initializes application state, and attempts an initial temperature read |
| `AppHome_Process()` | Runs the main application logic |
| `AppHome_OnButtonExtI()` | Handles the mode-button interrupt event |
| `LM75_ReadTemperatureC()` | Reads and converts LM75 temperature data |
| `Update_Temperature_Average()` | Samples and averages temperature |
| `Update_Sensors_And_Outputs()` | Reads LDR/PIR inputs and updates LEDs |
| `Send_Status_To_Nano()` | Formats and transmits status over UART |

The main loop calls `AppHome_Process()` continuously. The button interrupt callback forwards the event to the application layer; button handling and mode changes are processed outside the interrupt callback.

## Software Requirements

- STM32CubeIDE
- STM32CubeMX (integrated into CubeIDE)
- STM32Cube firmware package for STM32F1
- ST-LINK/V2 or a compatible SWD programmer/debugger
- A serial terminal on the Arduino Nano side, if you want to inspect the received UART data

## Build and Flash

1. Clone or download this repository.
2. Open STM32CubeIDE.
3. Import the project into the workspace.
4. Open the `.ioc` file if you need to inspect or modify the peripheral configuration.
5. Build the project.
6. Connect an ST-LINK debugger to the Blue Pill using SWD (SWDIO, SWCLK, GND, and target voltage reference).
7. Flash the firmware and reset the board.
8. Connect the sensors and indicators according to the pin table.
9. Connect the UART interface to the Arduino Nano and configure the receiving side for **9600 baud, 8-N-1**.

## Current Scope

This repository implements the core monitoring and security behavior using STM32 HAL, GPIO, EXTI, I2C, and UART. The LDR is read through its digital output; this version does not perform analog light-level measurement. The firmware uses polling in the main application loop rather than an RTOS.

## Future Improvements

- Add an OLED interface for local status display.
- Add UART command reception to control the system from the Arduino or a PC.
- Add configurable temperature and motion alarm thresholds.
- Improve sensor fault reporting and communication error handling.
- Add non-blocking UART transmission using interrupts or DMA.
- Add event logging and persistent configuration storage.

## Author

**Ali Chapari**

GitHub: [@alichapari8](https://github.com/alichapari8)

---

If you find this project useful, feel free to star the repository or open an issue with suggestions.
