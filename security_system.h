#ifndef SECURITY_SYSTEM_H
#define SECURITY_SYSTEM_H

#include <Arduino.h>

#include "config.h"

enum class State : uint8_t {
  DISARMED = 0,
  CALIBRATION,
  ARMED,
  ALARM_TRIGGERED
};

class SecuritySystem {
 public:
  void begin();
  void update();

  State state() const { return _state; }

 private:
  static uint16_t adcToMillivolts(uint16_t adcCount);
  static uint16_t absoluteDifference(uint16_t a, uint16_t b);
  static uint16_t computeAdaptiveThreshold(uint16_t baseline, uint16_t noiseFloor);

  void setState(State nextState, uint32_t now);
  void enterDisarmed(uint32_t now);
  void enterCalibration(uint32_t now);
  void enterArmed(uint32_t now);
  void enterAlarm(uint32_t now);

  void updateButton(uint32_t now);
  void updateCalibration(uint32_t now);
  void updateArmed(uint32_t now);
  void updateAlarm(uint32_t now);

  void processButtonPress(uint32_t now);
  void setBuzzer(bool on);
  void setStatusLed(bool on);

  State _state = State::DISARMED;
  uint32_t _stateStartedMs = 0UL;

  // Button debounce bookkeeping.
  bool _buttonStablePressed = false;
  bool _buttonLastRawPressed = false;
  uint32_t _buttonLastChangeMs = 0UL;

  // Calibration accumulation.
  uint32_t _calibrationSum = 0UL;
  uint16_t _calibrationMin = ADC_MAX_VALUE;
  uint16_t _calibrationMax = 0U;
  uint16_t _calibrationSamples = 0U;

  // Sensor model used while armed.
  uint16_t _baseline = 0U;
  uint16_t _noiseFloor = NOISE_FLOOR_MIN;
  uint16_t _dynamicThreshold = LIGHT_THRESHOLD;

  // Timeline tracking.
  uint32_t _lastSampleMs = 0UL;
  uint32_t _lastLedToggleMs = 0UL;
  bool _ledState = false;
};

#endif  // SECURITY_SYSTEM_H
