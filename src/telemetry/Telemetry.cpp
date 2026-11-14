#include "telemetry/Telemetry.hpp"

QString stateName(FlightState state) {
  switch (state) {
  case FlightState::Boot:
    return "BOOT";
  case FlightState::Calibrating:
    return "CALIBRATING";
  case FlightState::Disarmed:
    return "DISARMED";
  case FlightState::Armed:
    return "ARMED";
  case FlightState::Manual:
    return "MANUAL";
  case FlightState::Stabilize:
    return "STABILIZE";
  case FlightState::FailsafeShort:
    return "FAILSAFE (SHORT)";
  case FlightState::FailsafeLong:
    return "FAILSAFE (LONG)";
  case FlightState::Emergency:
    return "EMERGENCY";
  }
  return "UNKNOWN";
}

bool isArmed(FlightState state) {
  switch (state) {
  case FlightState::Boot:
  case FlightState::Calibrating:
  case FlightState::Disarmed:
  case FlightState::Emergency:
    return false;
  default:
    return true;
  }
}

bool isFlying(FlightState state) {
  return state == FlightState::Manual || state == FlightState::Stabilize ||
         state == FlightState::FailsafeShort ||
         state == FlightState::FailsafeLong;
}

bool isFailsafe(FlightState state) {
  return state == FlightState::FailsafeShort ||
         state == FlightState::FailsafeLong || state == FlightState::Emergency;
}
