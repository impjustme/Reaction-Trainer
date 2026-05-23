# Reaction Trainer

Reaction Trainer is an embedded reflex testing game built on the ATmega328P-XMINI development board. The user reacts to randomly selected visual signals shown through two LEDs and presses the matching button as quickly as possible.

The firmware is written in C and uses direct AVR register access for GPIO, ADC, Timer1 and I2C/OLED control.

## Project Preview

![Reaction Trainer assembled project](images/reaction-trainer.png)

## Block Diagram

![Reaction Trainer block diagram](images/schemabloc.png)

## Features

- Random red/yellow LED reaction rounds
- START button and two answer buttons
- OLED display for game state and score
- Potentiometer-based difficulty control through ADC
- Timer1-based millisecond counter for reaction time measurement
- Finite state machine implementation
- Score awarded only for correct answers under 600 ms
- Bare-metal C implementation using AVR registers

## Hardware Components

| Component | Quantity | Purpose |
|---|---:|---|
| ATmega328P-XMINI | 1 | Main microcontroller board |
| Red LED | 1 | Visual reaction signal |
| Yellow LED | 1 | Visual reaction signal |
| Push-buttons | 3 | START, red answer, yellow answer |
| Potentiometer 10kΩ | 1 | Difficulty control |
| OLED display 0.96&quot; 128x64 I2C SSD1306 | 1 | Local output for messages and score |
| Resistors 330Ω | 2 | LED current limiting |
| Breadboard | 1 | Prototype assembly |
| Jumper wires | Several | Connections |

## Pin Connections

| Component | ATmega328P Pin | Description |
|---|---|---|
| Yellow LED | PB1 | Digital output |
| Red LED | PB2 | Digital output |
| START button | PD2 | Digital input with internal pull-up |
| Red button | PD3 | Digital input with internal pull-up |
| Yellow button | PD4 | Digital input with internal pull-up |
| Potentiometer | PC0 / ADC0 | Analog input |
| OLED SDA | PC4 / SDA | I2C data |
| OLED SCL | PC5 / SCL | I2C clock |
| OLED VCC | 5V0 | Power |
| OLED GND | GND | Ground |

## Software Design

The firmware is structured around a finite state machine and several hardware-control modules.

Main parts of the firmware:

- GPIO setup for LEDs and buttons
- ADC setup for reading the potentiometer
- Timer1 setup for a 1 ms system tick
- I2C/TWI communication with the SSD1306 OLED display
- OLED text display routines
- Pseudo-random signal selection
- Reaction time and scoring logic

## Finite State Machine

| State | Description |
|---|---|
| `IDLE` | Waits for the START button |
| `WAIT_RANDOM` | Waits a pseudo-random interval before showing the signal |
| `SIGNAL_ACTIVE` | Turns on one LED and measures reaction time |
| `ROUND_RESULT` | Shows result and updates score |
| `GAME_OVER` | Shows final score and waits for restart |

## OLED Output

Example OLED states:

```text
START
APASA START
```

```text
SCOR 0/5
```

```text
CORECT
SCOR 1/5
```

```text
GRESIT
SCOR 1/5
```

```text
SCOR 3/5
APASA START
```

## Repository Structure

```text
reaction-trainer/
  README.md
  CHANGELOG.md
  platformio.ini
  upload.bat
  src/
    main.c
  images/
    reaction-trainer.png
    schemabloc.png
  hardware/
```

## Requirements

- Visual Studio Code
- PlatformIO extension
- ATmega328P-XMINI board
- USB connection to the board

## Build

From the project root:

```bash
pio run
```

## Upload

From the project root:

```bash
pio run -t upload
```

Or on Windows, run:

```bat
upload.bat
```

## PlatformIO Configuration

The project uses a custom upload configuration for the ATmega328P-XMINI onboard programmer.

Expected `platformio.ini`:

```ini
[env:atmega328p]
platform = atmelavr
board = ATmega328P

platform_packages =
    tool-avrdude@~1.70200.0

upload_protocol = custom
upload_flags =
    -C
    $PROJECT_PACKAGES_DIR/tool-avrdude/avrdude.conf
    -p
    atmega328p
    -Pusb
    -c
    xplainedmini
    -e

upload_command = avrdude $UPLOAD_FLAGS -U flash:w:$SOURCE:i

monitor_speed = 9600
```

## How to Use

1. Power the board through USB.
2. Wait for the OLED display to show `START`.
3. Press the START button.
4. Wait for either the red or yellow LED to turn on.
5. Press the matching button as quickly as possible.
6. The OLED display shows whether the answer was correct or wrong and updates the score.
7. After 5 rounds, the OLED display shows the final score.
8. Press START again to restart the game.

## Future Improvements

- Add passive buzzer feedback
- Improve the OLED interface with more detailed game information
- Store best scores
- Add more reaction modes
- Improve the physical wiring layout and organize jumper wires inside a cleaner enclosure
