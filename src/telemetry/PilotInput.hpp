#pragma once

#include <QObject>
#include <QTimer>

#include "platform/Gamepad.hpp"
#include "protocol/sticks.hpp"
#include "telemetry/Telemetry.hpp"

class PilotInput : public QObject {
  Q_OBJECT
public:
  explicit PilotInput(Gamepad *gamepad, QObject *parent = nullptr);

  bool active() const { return active_; }
  const Sticks &sticks() const { return sticks_; }

signals:
  void sticksChanged(const Sticks &sticks);
  void armRequested();
  void armBlocked(const QString &reason);
  void disarmRequested();
  void modeRequested(FlightState mode);

private:
  void poll();

  Gamepad *gamepad_;
  QTimer timer_;
  GamepadState previous_;
  Sticks sticks_;
  bool active_ = false;
  qint64 armHoldStartMs_ = -1;
  bool armHandled_ = false;
};
