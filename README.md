# Smart Medication Box (Arduino Uno)

An Arduino-based automatic medication alert and locking dispenser system designed to prevent missed doses and accidental double-dosing for elderly users.

![Hardware Prototype](images/prototype.jpg)

## Problem Statement
Elderly individuals who manage medications independently face two critical risks: missing a scheduled dose and accidentally taking a double dose due to short-term memory lapses. Conventional smartphone alarms rely on passive notifications with no physical enforcement—making them easy to dismiss or go unheard.

This project develops a **closed-loop, hardware-enforced medication reminder system** that physically controls compartment access via a servo latch and requires explicit user confirmation after every dose.

## How the System Works (8-State FSM)
1. **Setup Phase (`STATE_IDLE` -> `SETUP_PERIOD` -> `SETUP_GAP` -> `SETUP_ALARM`):**
   - Press `A` from idle (`-`) to configure daily medication periods (`2`–`9`, confirmed with `#`) and the hourly gap between doses (`1`–`9`, validated so total daily intervals fit within 24 hours, confirmed with `#`).
   - The lid unlocks for the initial setup dose (`1`). Pressing `#` confirms intake, locks the box, and anchors the 24-hour cycle.
2. **Working Phase (`WORKING` & `SHOW_INFO`):**
   - Tracks non-blocking `millis()` countdowns until the next scheduled dose while continuously monitoring internal storage conditions via a **DHT11** sensor.
   - **Environmental Guard:** If temperature falls outside **15°C – 25°C** or humidity falls outside **40% – 50%**, the 7-segment display blinks `E` with a red LED and high-pitched warning pulse to prevent medicine degradation. Press `D` to mute/unmute the environmental buzzer.
   - Press `B` to display remaining time until the next dose, or `C` to display remaining daily doses for 2 seconds.
3. **Dose Alert (`ALARM`):**
   - When a dose is due, the servo unlocks the compartment, the red LED and dose number blink, and the buzzer runs a non-intrusive duty cycle (**10 seconds active / 60 seconds silent**).
   - Press `#` to confirm the dose was taken, relocking the lid and resetting the interval timer.
   - **Missed-Dose Failsafe:** If an entire gap interval passes without confirmation, the system automatically relocks the compartment and resets to `STATE_IDLE`.
4. **System Reset (`RESET_CONFIRM`):**
   - Pressing `A` during operation opens a 5-second confirmation window (blinking `A` with green LED). Press `#` to confirm reset to idle, or wait 5 seconds to automatically resume the `WORKING` phase.

## Finite State Machine (FSM) Flow

| State | Behavior & Outputs | Transition Triggers |
|---|---|---|
| `STATE_IDLE` | Locked; blinks `-` and alternates Red/Green LEDs | `A` -> `SETUP_PERIOD` |
| `SETUP_PERIOD` | Blinks `P` or typed daily dose count (`2`–`9`) | `#` -> `SETUP_GAP` / `A` -> `STATE_IDLE` |
| `SETUP_GAP` | Red LED on; validates `gap * periods < 24` (`h`) | `#` unlocks lid -> `SETUP_ALARM` / `A` -> `STATE_IDLE` |
| `SETUP_ALARM` | Unlocks for initial dose `1`; blinks Red LED | `#` locks lid & starts timers -> `WORKING` |
| `WORKING` | Green LED; tracks timers & DHT11 (`E` if unsafe) | Timer -> `ALARM` / `A` -> `RESET_CONFIRM` / `B`,`C` -> `SHOW_INFO` |
| `SHOW_INFO` | Displays hours left (`B`) or doses left (`C`) | 2s timeout -> `WORKING` (or `ALARM` if due) |
| `ALARM` | Unlocks lid; blinks dose #; 10s ON / 60s OFF buzzer | `#` locks lid -> `WORKING` / Missed full gap -> `STATE_IDLE` |
| `RESET_CONFIRM` | Blinks `A` and Green LED for 5-second safety window | `#` locks & resets -> `STATE_IDLE` / 5s timeout -> `WORKING` |

## Components & Pin Mapping

![Circuit Diagram](images/circuit_diagram.png)

*(Note: The simulation diagram uses a DHT22 footprint to represent the DHT11 sensor wired to `A5` in the physical prototype.)*

| Component | Qty | Arduino Uno Pin(s) | Role |
|:---|:---|:---|:---|
| Arduino Uno | 1 | — | Main microcontroller running 8-state FSM & timing |
| 4×4 Membrane Keypad | 1 | Rows: `13, 12, 11, 10` / Cols: `9, 8, 7, 6` | Schedule configuration, status queries & dose confirmation |
| 7-Segment LED Display | 1 | `A:1, B:0, C:2, D:3, E:4, F:5, G:A0` | Displays prompts (`P`, `h`, `A`, `E`), countdowns & dose numbers |
| Micro Servo SG90 | 1 | `A1` | Physically locks (`90°`) and unlocks (`0°`) the lid |
| Active-Low Buzzer Module | 1 | `A2` | Distinct audio patterns for dose and environment alerts |
| Red & Green LEDs | 2 | Red: `A3`, Green: `A4` | Visual status and alert indicators |
| DHT11 Sensor | 1 | `A5` | Monitors ambient temperature and humidity |
| Resistors | 4 | — | Current limiting for LEDs, 7-Segment, and DHT11 pull-up |

## Running the Firmware
1. Open [`src/Smart_Medication_Box.ino`](src/Smart_Medication_Box.ino) in **Arduino IDE**.
2. Install required libraries via Library Manager:
   - **Keypad** (by Mark Stanley, Alexander Brevig)
   - **DHT sensor library** (by Adafruit)
   - **Servo** (Built-in)
3. **Demo vs. Real-Time Mode:** By default, `#define TIMING MINUTE` is set so 1 scheduled hour equals **1 real minute** for bench testing and demonstrations. Change `#define TIMING HOUR` for real-world 24-hour operation.
4. **Uploading Tip:** Because 7-segment pins `A` and `B` utilize `D1` (`TX`) and `D0` (`RX`) to fit all peripherals onto a single Arduino Uno without external shift registers, briefly disconnect pins `0` and `1` if USB serial flashing fails.

## Known Limitations & Future Improvements
- **Clock Drift Mitigation:** Single-core `millis()` software timing on the ATmega328P can drift over multi-day operation; integrating a dedicated **DS3231 Real-Time Clock (RTC)** module over I2C would ensure accurate long-term scheduling.
- **Physical Intake Verification:** Integrating a weight sensor to verify medication was physically removed from the compartment before relocking.
- **Caregiver Connectivity:** Adding Wi-Fi connectivity for remote adherence monitoring by caregivers.

## Contributors
- **Nuttapong Wongwattanadech** — Designed the 8-state FSM flow & keypad interaction transitions; wrote the Arduino C++ firmware and hardware-interfacing logic
- **John Wongprasittigul** — Original project concept, product direction, hardware prototyping, and documentation
