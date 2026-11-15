#include "telemetry/PilotInput.hpp"

#include <cmath>

namespace {

constexpr int kPollMs = 20;
constexpr float kDeadzone = 0.06f;
constexpr float kExpo = 0.3f;
constexpr float kTriggerDeadzone = 0.02f;
constexpr float kThrottleIdle = 0.05f;
constexpr qint64 kArmHoldMs = 1000;

float shape(float value) {
  const float magnitude = std::abs(value);
  if (magnitude < kDeadzone)
    return 0.0f;
  const float scaled = std::copysign((magnitude - kDeadzone) / (1.0f - kDeadzone), value);
  return (1.0f - kExpo) * scaled + kExpo * scaled * scaled * scaled;
}

} // namespace

PilotInput::PilotInput(Gamepad *gamepad, QObject *parent)
    : QObject(parent), gamepad_(gamepad) {
  timer_.setInterval(kPollMs);
  timer_.setTimerType(Qt::PreciseTimer);
  connect(&timer_, &QTimer::timeout, this, &PilotInput::poll);
  timer_.start();
}

void PilotInput::poll() {
  const GamepadState state = gamepad_->read();
  active_ = state.connected;
  if (!state.connected) {
    previous_ = {};
    armHoldStartMs_ = -1;
    return;
  }

  sticks_.roll = shape(state.rightX);
  sticks_.pitch = -shape(state.rightY);
  sticks_.yaw = shape(state.leftX);
  sticks_.throttle = state.r2 < kTriggerDeadzone ? 0.0f : state.r2;
  emit sticksChanged(sticks_);

  if (state.circle && !previous_.circle)
    emit disarmRequested();
  if (state.triangle && !previous_.triangle)
    emit modeRequested(FlightState::Stabilize);
  if (state.square && !previous_.square)
    emit modeRequested(FlightState::Manual);

  if (state.l1 && state.r1) {
    const qint64 now = monotonicMs();
    if (armHoldStartMs_ < 0)
      armHoldStartMs_ = now;
    if (!armHandled_ && now - armHoldStartMs_ >= kArmHoldMs) {
      armHandled_ = true;
      if (sticks_.throttle > kThrottleIdle)
        emit armBlocked("release R2 to arm");
      else
        emit armRequested();
    }
  } else {
    armHoldStartMs_ = -1;
    armHandled_ = false;
  }

  previous_ = state;
}
