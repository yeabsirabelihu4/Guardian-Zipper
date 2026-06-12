#include "security_system.h"

void SecuritySystem::begin() {
  pinMode(PIN_LDR, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_STATUS_LED, OUTPUT);

  setBuzzer(false);
  setStatusLed(false);

  const bool rawPressed = (digitalRead(PIN_BUTTON) == BUTTON_PRESSED_LEVEL);
  _buttonStablePressed = rawPressed;
  _buttonLastRawPressed = rawPressed;
  _buttonLastChangeMs = millis();
  _state = State::DISARMED;
  _baseline = 0U;
  _noiseFloor = NOISE_FLOOR_MIN;
  _dynamicThreshold = LIGHT_THRESHOLD;
}

void SecuritySystem::update() {
  const uint32_t now = millis();
  updateButton(now);

  switch (_state) {
    case State::DISARMED:
      break;
    case State::CALIBRATION:
      updateCalibration(now);
      break;
    case State::ARMED:
      updateArmed(now);
      break;
    case State::ALARM_TRIGGERED:
      updateAlarm(now);
      break;
  }
}

uint16_t SecuritySystem::adcToMillivolts(uint16_t adcCount) {
  // 10-bit ADC math: millivolts = counts * Vref / 1023.
  // Use 32-bit arithmetic so the multiplication never overflows on AVR.
  return static_cast<uint16_t>(
      (static_cast<uint32_t>(adcCount) * ADC_REFERENCE_MV) / ADC_MAX_VALUE);
}

uint16_t SecuritySystem::absoluteDifference(uint16_t a, uint16_t b) {
  return (a >= b) ? static_cast<uint16_t>(a - b) : static_cast<uint16_t>(b - a);
}

uint16_t SecuritySystem::computeAdaptiveThreshold(uint16_t baseline, uint16_t noiseFloor) {
  const uint16_t baselineComponent = static_cast<uint16_t>(baseline >> 4);  // 1/16 of baseline.
  const uint16_t noiseComponent = static_cast<uint16_t>(noiseFloor << 2);    // 4x noise floor.
  const uint16_t adaptive = static_cast<uint16_t>(baselineComponent + noiseComponent + 8U);
  return (adaptive > LIGHT_THRESHOLD) ? adaptive : LIGHT_THRESHOLD;
}

void SecuritySystem::setState(State nextState, uint32_t now) {
  _state = nextState;
  _stateStartedMs = now;
  _lastSampleMs = now;
  _lastLedToggleMs = now;
}

void SecuritySystem::enterDisarmed(uint32_t now) {
  setState(State::DISARMED, now);
  _baseline = 0U;
  _noiseFloor = NOISE_FLOOR_MIN;
  _dynamicThreshold = LIGHT_THRESHOLD;
  _calibrationSum = 0UL;
  _calibrationMin = ADC_MAX_VALUE;
  _calibrationMax = 0U;
  _calibrationSamples = 0U;
  _ledState = false;
  setBuzzer(false);
  setStatusLed(false);
}

void SecuritySystem::enterCalibration(uint32_t now) {
  setState(State::CALIBRATION, now);
  _calibrationSum = 0UL;
  _calibrationMin = ADC_MAX_VALUE;
  _calibrationMax = 0U;
  _calibrationSamples = 0U;
  _ledState = false;
  setBuzzer(false);
  setStatusLed(false);
}

void SecuritySystem::enterArmed(uint32_t now) {
  setState(State::ARMED, now);
  _dynamicThreshold = computeAdaptiveThreshold(_baseline, _noiseFloor);
  _ledState = true;
  setStatusLed(true);
}

void SecuritySystem::enterAlarm(uint32_t now) {
  setState(State::ALARM_TRIGGERED, now);
  // The MOSFET isolates the MCU from the buzzer load: the pin only drives the gate.
  // Driving the gate HIGH is the fastest safe way to energize the high-power alarm.
  setBuzzer(true);
  _ledState = true;
  setStatusLed(true);
}

void SecuritySystem::updateButton(uint32_t now) {
  const bool rawPressed = (digitalRead(PIN_BUTTON) == BUTTON_PRESSED_LEVEL);
  if (rawPressed != _buttonLastRawPressed) {
    _buttonLastRawPressed = rawPressed;
    _buttonLastChangeMs = now;
  }

  if ((now - _buttonLastChangeMs) < DEBOUNCE_DELAY_MS) {
    return;
  }

  if (rawPressed != _buttonStablePressed) {
    _buttonStablePressed = rawPressed;
    if (_buttonStablePressed) {
      processButtonPress(now);
    }
  }
}

void SecuritySystem::processButtonPress(uint32_t now) {
  switch (_state) {
    case State::DISARMED:
      enterCalibration(now);
      break;
    case State::CALIBRATION:
      enterDisarmed(now);
      break;
    case State::ARMED:
    case State::ALARM_TRIGGERED:
      enterDisarmed(now);
      break;
  }
}

void SecuritySystem::updateCalibration(uint32_t now) {
  const uint32_t elapsed = now - _stateStartedMs;

  if ((elapsed >= CALIBRATION_SETTLE_MS) &&
      ((now - _lastSampleMs) >= CALIBRATION_SAMPLE_INTERVAL_MS)) {
    _lastSampleMs = now;
    const uint16_t sample = static_cast<uint16_t>(analogRead(PIN_LDR));
    _calibrationSum += sample;
    _calibrationSamples++;
    if (sample < _calibrationMin) {
      _calibrationMin = sample;
    }
    if (sample > _calibrationMax) {
      _calibrationMax = sample;
    }
  }

  if ((now - _lastLedToggleMs) >= CALIBRATION_LED_BLINK_MS) {
    _lastLedToggleMs = now;
    _ledState = !_ledState;
    setStatusLed(_ledState);
  }

  if ((elapsed < CALIBRATION_DELAY_MS) || (_calibrationSamples < CALIBRATION_SAMPLE_COUNT)) {
    return;
  }

  // Average multiple ADC reads so the baseline represents a closed bag state,
  // not a single noisy sample. This is the reference used for delta detection.
  if (_calibrationSamples == 0U) {
    _baseline = static_cast<uint16_t>(analogRead(PIN_LDR));
  } else {
    _baseline = static_cast<uint16_t>(_calibrationSum / _calibrationSamples);
  }

  const uint16_t observedSpread = static_cast<uint16_t>(_calibrationMax - _calibrationMin);
  _noiseFloor = static_cast<uint16_t>(observedSpread >> 2);  // Rough estimate of ambient flicker/noise.
  if (_noiseFloor < NOISE_FLOOR_MIN) {
    _noiseFloor = NOISE_FLOOR_MIN;
  }

  _dynamicThreshold = computeAdaptiveThreshold(_baseline, _noiseFloor);

  // Comment-friendly voltage view for maintenance/debugging:
  // adcToMillivolts(_baseline) = _baseline * Vref / 1023.
  // On a default Nano reference, 1023 counts is approximately 5000 mV.
  (void)adcToMillivolts(_baseline);

  enterArmed(now);
}

void SecuritySystem::updateArmed(uint32_t now) {
  if ((now - _lastSampleMs) < SAMPLE_INTERVAL_MS) {
    return;
  }
  _lastSampleMs = now;

  const uint16_t current = static_cast<uint16_t>(analogRead(PIN_LDR));
  const uint16_t currentThreshold = computeAdaptiveThreshold(_baseline, _noiseFloor);
  _dynamicThreshold = currentThreshold;

  // Delta comparison: a sudden rise in light above the closed-bag baseline
  // is treated as tampering. Slow ambient drift is allowed to track baseline.
  if (current > static_cast<uint16_t>(_baseline + currentThreshold)) {
    enterAlarm(now);
    return;
  }

  const uint16_t delta = absoluteDifference(current, _baseline);
  const uint16_t driftBand = static_cast<uint16_t>(currentThreshold >> 2);

  if (delta <= driftBand) {
    // Slow EMA update filters out gradual leakage while still following benign
    // changes over time. This keeps the system stable without blocking.
    if (current > _baseline) {
      uint16_t step = static_cast<uint16_t>((current - _baseline) >> BASELINE_ADAPT_SHIFT);
      if (step == 0U) {
        step = 1U;
      }
      _baseline = static_cast<uint16_t>(_baseline + step);
    } else if (current < _baseline) {
      uint16_t step = static_cast<uint16_t>((_baseline - current) >> BASELINE_ADAPT_SHIFT);
      if (step == 0U) {
        step = 1U;
      }
      _baseline = static_cast<uint16_t>(_baseline - step);
    }

    if (delta > _noiseFloor) {
      uint16_t step = static_cast<uint16_t>((delta - _noiseFloor) >> NOISE_ADAPT_SHIFT);
      if (step == 0U) {
        step = 1U;
      }
      _noiseFloor = static_cast<uint16_t>(_noiseFloor + step);
    } else if (_noiseFloor > NOISE_FLOOR_MIN) {
      uint16_t step = static_cast<uint16_t>((_noiseFloor - delta) >> NOISE_ADAPT_SHIFT);
      if (step == 0U) {
        step = 1U;
      }
      if (step >= _noiseFloor - NOISE_FLOOR_MIN) {
        _noiseFloor = NOISE_FLOOR_MIN;
      } else {
        _noiseFloor = static_cast<uint16_t>(_noiseFloor - step);
      }
    }

    _dynamicThreshold = computeAdaptiveThreshold(_baseline, _noiseFloor);
  }
}

void SecuritySystem::updateAlarm(uint32_t now) {
  if ((now - _lastLedToggleMs) >= ALARM_LED_BLINK_MS) {
    _lastLedToggleMs = now;
    _ledState = !_ledState;
    setStatusLed(_ledState);
  }

  // Keep the buzzer latched on. The update loop is intentionally non-blocking,
  // so the only exit path is a manual disarm press handled by updateButton().
  setBuzzer(true);
}

void SecuritySystem::setBuzzer(bool on) {
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}

void SecuritySystem::setStatusLed(bool on) {
  digitalWrite(PIN_STATUS_LED, on ? HIGH : LOW);
}
