#include "security_system.h"

SecuritySystem securitySystem;

void setup() {
  securitySystem.begin();
}

void loop() {
  // Keep the main loop intentionally lean: all timing, debouncing, sampling,
  // and state transitions live inside the modular state machine.
  securitySystem.update();
}
