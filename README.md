# Arduino Smart Anti-Theft Bag Controller

An ultra-low-power Arduino Nano security controller for a bag or case that detects sudden light exposure and triggers a loud buzzer alarm through a MOSFET-driven output stage.

The system is built as a small, modular C++ codebase with a non-blocking state machine, software debouncing, and adaptive light-threshold tracking so it can distinguish a real tamper event from slow ambient drift.

## Highlights

- Arduino Nano / ATmega328P friendly
- Photoresistor-based tamper detection on `A0`
- Non-blocking state machine with `millis()`
- Manual arm/disarm button with debounce
- MOSFET gate drive for the buzzer alarm
- Modular multi-file layout for maintainability

## How It Works

The bag is assumed to be closed and relatively dark during calibration. The controller samples the LDR several times to learn a baseline light level. Once armed, it keeps sampling in the background and compares the current reading to that baseline.

If the sensor sees a sharp rise in light above the adaptive threshold, the system treats it as a tamper event and immediately latches the buzzer on.

Slow changes are handled differently:

- small drift in ambient light is filtered out
- baseline slowly adapts when readings remain near the closed-bag value
- sudden spikes are still treated as suspicious

## System Architecture

```text
          +------------------+
          | Arm / Disarm Btn |
          +--------+---------+
                   |
                   v
        +------------------------+
        | Debounced Input Logic  |
        +-----------+------------+
                    |
                    v
        +------------------------+
        |   Security System      |
        |   State Machine        |
        +---+---------+----------+
            |         |
            |         v
            |   +----------------+
            |   |  LDR on A0     |
            |   |  ADC Sampling  |
            |   +----------------+
            |
            v
   +-----------------------+        +----------------------+
   | Alarm Control Output  |------->| MOSFET Gate on D3    |
   | Non-blocking, latched |        | High-current buzzer  |
   +-----------------------+        +----------------------+
```

### State Machine

The controller uses four states:

1. `DISARMED`
2. `CALIBRATION`
3. `ARMED`
4. `ALARM_TRIGGERED`

### State Flow

- `DISARMED`
  - waits for the arm button
  - buzzer off
  - LED off

- `CALIBRATION`
  - waits for the bag to settle
  - samples the LDR over multiple reads
  - builds a baseline for the closed-bag light level

- `ARMED`
  - samples the LDR periodically
  - compares current light against the learned baseline
  - filters out slow ambient drift

- `ALARM_TRIGGERED`
  - drives the buzzer output HIGH
  - keeps the alarm latched until manual disarm

## File Layout

- `config.h`
  - pin definitions
  - timing constants
  - threshold tuning
  - ADC reference values

- `security_system.h`
  - state enum
  - class declaration
  - public API for the state machine

- `security_system.cpp`
  - calibration logic
  - button debouncing
  - sensor sampling
  - adaptive thresholding
  - alarm handling

- `anti_theft_bag.ino`
  - Arduino entry point
  - `setup()`
  - `loop()`

## Hardware Pin Map

| Function | Arduino Nano Pin | Notes |
|---|---:|---|
| LDR sensor input | `A0` | Voltage divider output into the ADC |
| Buzzer control | `D3` | MOSFET gate drive, not direct buzzer power |
| Arm/Disarm button | `D2` | Uses `INPUT_PULLUP` and active-low press logic |
| Status LED | `D13` | Optional built-in LED |

## Wiring Notes

### LDR Divider

Wire the photoresistor as a voltage divider so the Arduino reads a stable analog voltage on `A0`.

Typical arrangement:

- one side of the LDR to `5V`
- the other side to `A0`
- a fixed resistor from `A0` to `GND`

This makes the ADC value rise or fall with light depending on the exact LDR orientation and resistor selection.

### Buzzer Driver

The buzzer is not driven directly from the microcontroller pin. Instead, `D3` controls a MOSFET gate.

Why this matters:

- the MCU pin only sources a tiny control current
- the MOSFET handles the buzzer current
- the Arduino stays electrically safer and more reliable
- high-current load switching stays off the ATmega328P pin

Recommended buzzer path:

- buzzer positive to `VCC`
- buzzer negative to MOSFET drain
- MOSFET source to `GND`
- Arduino `D3` to MOSFET gate through a suitable resistor
- common ground shared between Arduino and buzzer supply

## Non-Blocking Design

No active code path uses `delay()`.

Instead, the controller relies on:

- `millis()` timing
- periodic sensor sampling
- debounce timing windows
- state-specific LED timing

This keeps the system responsive even while calibrating or alarming.

## Threshold Logic

The alarm logic compares the current ADC reading against a learned baseline.

Conceptually:

```text
if current_reading > baseline + dynamic_threshold:
    alarm
```

Where:

- `baseline` represents the closed-bag light level
- `dynamic_threshold` is derived from the baseline and measured noise

The code also tracks slow drift. If readings stay close to the baseline, the baseline moves gradually so the system can adapt to small ambient changes without losing tamper sensitivity.

## ADC Math

The ADC on the ATmega328P returns a 10-bit value from `0` to `1023`.

Voltage conversion:

```text
millivolts = adc_count * Vref / 1023
```

With the default Arduino Nano reference, `Vref` is typically about `5000 mV`.

This project keeps the main logic in ADC counts because that is the most direct way to detect relative light changes, but the helper math is included for maintenance and tuning.

## Calibration Behavior

Calibration uses a short settle delay followed by multiple ADC samples.

Default behavior:

- calibration delay: `7000 ms`
- settle delay before sampling: `250 ms`
- calibration samples: `64`

This gives the user time to close the bag before the baseline is locked in.

## Tuning Parameters

All core tuning values live in `config.h`.

Useful values to experiment with:

- `CALIBRATION_DELAY_MS`
- `SAMPLE_INTERVAL_MS`
- `CALIBRATION_SAMPLE_INTERVAL_MS`
- `LIGHT_THRESHOLD`
- `DEBOUNCE_DELAY_MS`
- `BASELINE_ADAPT_SHIFT`
- `NOISE_ADAPT_SHIFT`

Guidance:

- increase `LIGHT_THRESHOLD` if false alarms happen too easily
- decrease it if the alarm is not sensitive enough
- increase `CALIBRATION_DELAY_MS` if you need more time to close the bag
- adjust `SAMPLE_INTERVAL_MS` if you want faster or slower detection

## Build Notes

This project is intended for the Arduino IDE or `arduino-cli` using a standard Arduino Nano board profile.

Suggested setup:

- Board: Arduino Nano
- Processor: ATmega328P
- Upload method: whatever your Nano clone requires

## Suggested Verification

After uploading, test the system in this order:

1. Power the board with the bag open and confirm the system starts disarmed.
2. Press the arm button to begin calibration.
3. Close the bag before calibration ends.
4. Wait for the system to enter armed mode.
5. Open the bag quickly to simulate tampering.
6. Confirm the buzzer latches on.
7. Press the button again to disarm.

## Safety Notes

- Do not drive a high-power buzzer directly from an ATmega328P pin.
- Use a MOSFET or other suitable transistor stage.
- Keep the Arduino and buzzer grounds common.
- Size the external power source for the buzzer correctly.

## Project Status

The codebase is already split into modular files and pushed to GitHub. This README documents the architecture and operating behavior so the project can be built and maintained by someone else without reverse-engineering the code first.

