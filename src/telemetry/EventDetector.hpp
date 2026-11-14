#pragma once

#include <QObject>

#include "telemetry/Telemetry.hpp"

class EventDetector : public QObject {
  Q_OBJECT
public:
  using QObject::QObject;

  void reset();
  void onSample(const TelemetrySample &sample);
  void onLinkAge(qint64 ageMs);

signals:
  void detected(Severity severity, const QString &text);

private:
  void checkState(FlightState state);
  void checkBattery(float volts);

  bool haveSample_ = false;
  FlightState state_ = FlightState::Boot;
  qint64 lastSampleMs_ = 0;
  int batteryLevel_ = 0; // 0 ok, 1 low, 2 critical
  bool linkLost_ = false;
};
