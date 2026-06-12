#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Pin assignment for the Arduino Nano / ATmega328P.
// The buzzer is driven through a MOSFET gate so the MCU pin only switches
// a tiny control signal; the MOSFET carries the buzzer current.
constexpr uint8_t PIN_LDR = A0;
constexpr uint8_t PIN_BUZZER = 3;      // D3 supports fast digital output.
constexpr uint8_t PIN_BUTTON = 2;      // D2 is interrupt-capable, but we poll it.
constexpr uint8_t PIN_STATUS_LED = LED_BUILTIN;

// Button logic.
constexpr uint8_t BUTTON_PRESSED_LEVEL = LOW;

// Timing in milliseconds.
constexpr uint32_t CALIBRATION_DELAY_MS = 7000UL;   // 5-10 seconds requested; 7s default.
constexpr uint16_t CALIBRATION_SETTLE_MS = 250U;    // Short settle time after arming.
constexpr uint16_t SAMPLE_INTERVAL_MS = 40U;        // Fast enough for sharp light changes.
constexpr uint16_t CALIBRATION_SAMPLE_INTERVAL_MS = 50U;
constexpr uint16_t DEBOUNCE_DELAY_MS = 50U;
constexpr uint16_t CALIBRATION_LED_BLINK_MS = 250U;
constexpr uint16_t ALARM_LED_BLINK_MS = 125U;

// Light detection tuning.
constexpr uint16_t LIGHT_THRESHOLD = 90U;           // Absolute minimum ADC delta.
constexpr uint16_t NOISE_FLOOR_MIN = 3U;            // Prevents threshold collapse.
constexpr uint8_t BASELINE_ADAPT_SHIFT = 5U;        // 1/32 EMA toward slow drift.
constexpr uint8_t NOISE_ADAPT_SHIFT = 4U;           // 1/16 EMA for noise floor.
constexpr uint8_t CALIBRATION_SAMPLE_COUNT = 64U;   // Enough samples to average out flicker.

// ADC constants for optional voltage math/comments.
constexpr uint16_t ADC_MAX_VALUE = 1023U;
constexpr uint16_t ADC_REFERENCE_MV = 5000U;        // Typical Nano default reference.

#endif  // CONFIG_H
