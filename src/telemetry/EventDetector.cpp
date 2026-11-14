#include "telemetry/EventDetector.hpp"

namespace {

constexpr float kBatteryHysteresisV = 0.05f;
} // namespace

void EventDetector::reset() {
  haveSample_ = false;
  batteryLevel_ = 0;
  linkLost_ = false;
}

void EventDetector::onSample(const TelemetrySample &sample) {
  if (linkLost_) {
    linkLost_ = false;
    const double outage = (sample.receivedMs - lastSampleMs_) / 1000.0;
    emit detected(
        Severity::Info,
        QString("Telemetry restored after %1 s").arg(outage, 0, 'f', 1));
  }

  checkState(sample.state);
  checkBattery(sample.batteryV);

  haveSample_ = true;
  lastSampleMs_ = sample.receivedMs;
}

void EventDetector::onLinkAge(qint64 ageMs) {
  if (haveSample_ && !linkLost_ && ageMs > limits::kLostMs) {
    linkLost_ = true;
    emit detected(Severity::Crit, "Telemetry link lost");
  }
}

void EventDetector::checkState(FlightState state) {
  if (!haveSample_) {
    state_ = state;
    emit detected(Severity::Info, "Aircraft state: " + stateName(state));
    return;
  }
  if (state == state_)
    return;

  Severity severity = Severity::Info;
  if (isFailsafe(state))
    severity = Severity::Crit;
  else if (isArmed(state) != isArmed(state_))
    severity = Severity::Warn;

  emit detected(
      severity,
      QString("State %1 → %2").arg(stateName(state_), stateName(state)));
  state_ = state;
}

void EventDetector::checkBattery(float volts) {
  const float cell = volts / limits::kCells;
  const int level = cell < limits::kCellCritV   ? 2
                    : cell < limits::kCellWarnV ? 1
                                                : 0;

  if (level > batteryLevel_) {
    batteryLevel_ = level;
    const QString text = QString("Battery %1: %2 V (%3 V/cell)")
                             .arg(level == 2 ? "critical" : "low")
                             .arg(volts, 0, 'f', 2)
                             .arg(cell, 0, 'f', 2);
    emit detected(level == 2 ? Severity::Crit : Severity::Warn, text);
  } else if (level < batteryLevel_) {
    const float threshold =
        batteryLevel_ == 2 ? limits::kCellCritV : limits::kCellWarnV;
    if (cell > threshold + kBatteryHysteresisV)
      batteryLevel_ = level;
  }
}
