#include "sim/SimulatedAircraft.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

constexpr int kPeriodMs = 20; // 50 Hz telemetry
constexpr double kDt = kPeriodMs / 1000.0;
constexpr int kAckDelayMs = 60;
constexpr double kPacketLoss = 0.02;
constexpr double kOutageFirstS = 40, kOutageEveryS = 75, kOutageLengthS = 1.8;
constexpr double kAutoDisarmS = 60;
constexpr double kCruiseSpeed = 15;
constexpr double kDegToRad = std::numbers::pi / 180.0;
constexpr double kPilotTimeoutS = 0.2;
constexpr double kMaxRollDeg = 45.0;
constexpr double kMaxPitchDeg = 25.0;
constexpr double kThrottleIdle = 0.05;

void integrate(double &angle, double &rate, double goal, double k, double zeta,
               double disturbance) {
  rate += (k * k * (goal - angle) - 2.0 * zeta * k * rate + disturbance) * kDt;
  angle += rate * kDt;
}

uint16_t pulse(double offsetUs) {
  return static_cast<uint16_t>(std::clamp(1500.0 + offsetUs, 1000.0, 2000.0));
}

} // namespace

SimulatedAircraft::SimulatedAircraft(QObject *parent)
    : QObject(parent), rng_(std::random_device{}()) {
  timer_.setInterval(kPeriodMs);
  timer_.setTimerType(Qt::PreciseTimer);
  connect(&timer_, &QTimer::timeout, this, &SimulatedAircraft::step);
}

void SimulatedAircraft::start() {
  state_ = FlightState::Boot;
  gains_ = {2.0f, 0.1f, 0.5f,
            2.0f, 0.1f, 0.5f}; // ConfigStore::defaults() in the firmware
  seq_ = 0;
  soc_ = 0.93;
  throttle_ = 0;
  roll_ = pitch_ = rollRate_ = pitchRate_ = turbRoll_ = turbPitch_ = 0;

  clock_.start();
  timer_.start();

  QTimer::singleShot(300, this, [this] {
    if (isRunning()) {
      emit gainsReported(gains_);
      emit reverseReported(reverse_);
    }
  });
}

void SimulatedAircraft::stop() { timer_.stop(); }

void SimulatedAircraft::setSticks(const Sticks &sticks) {
  if (!isRunning())
    return;
  sticks_ = sticks;
  sticksAt_ = seconds();
}

// --- Commands ---

void SimulatedAircraft::arm() {
  deliver("Arm", [this]() -> QString {
    if (state_ != FlightState::Disarmed)
      return "aircraft is " + stateName(state_);
    if (batteryV_ < limits::kCells * limits::kCellCritV)
      return "battery too low";
    if (sticksAt_ >= 0 && seconds() - sticksAt_ < kPilotTimeoutS &&
        sticks_.throttle > kThrottleIdle)
      return "throttle not at zero";
    state_ = FlightState::Armed;
    armedAt_ = seconds();
    throttleUsed_ = false;
    return {};
  });
}

void SimulatedAircraft::disarm() {
  deliver("Disarm", [this]() -> QString {
    if (!isArmed(state_))
      return "already disarmed";
    state_ = FlightState::Disarmed;
    return {};
  });
}

void SimulatedAircraft::setMode(FlightState mode) {
  deliver(mode == FlightState::Manual ? "Manual" : "Stabilize",
          [this, mode]() -> QString {
            if (state_ != FlightState::Armed && state_ != FlightState::Manual &&
                state_ != FlightState::Stabilize)
              return "arm first";
            state_ = mode;
            return {};
          });
}

void SimulatedAircraft::setGains(const PidGains &gains) {
  deliver("Set gains", [this, gains]() -> QString {
    gains_ = gains;
    emit gainsReported(gains_);
    return {};
  });
}

void SimulatedAircraft::setReverse(uint8_t reverse) {
  deliver("Set servo direction", [this, reverse]() -> QString {
    if (isArmed(state_))
      return "disarm first";
    reverse_ = reverse & REVERSE_ALL;
    emit reverseReported(reverse_);
    return {};
  });
}

void SimulatedAircraft::saveGains() {
  deliver("Save to flash", [] { return QString(); });
}

void SimulatedAircraft::deliver(const QString &command,
                                std::function<QString()> handle) {
  if (!isRunning() || linkDown())
    return;
  QTimer::singleShot(kAckDelayMs, this, [this, command, handle] {
    if (!isRunning())
      return;
    const QString rejection = handle();
    emit commandResult(command, rejection.isEmpty(), rejection);
  });
}

// --- Simulation ---

bool SimulatedAircraft::linkDown() const {
  const double t = seconds();
  return t > kOutageFirstS &&
         std::fmod(t - kOutageFirstS, kOutageEveryS) < kOutageLengthS;
}

void SimulatedAircraft::advanceState(double t) {
  if (state_ == FlightState::Boot && t > 0.4)
    state_ = FlightState::Calibrating;
  else if (state_ == FlightState::Calibrating && t > 2.8)
    state_ = FlightState::Disarmed;
  else if (state_ == FlightState::Armed && !throttleUsed_ && t - armedAt_ > kAutoDisarmS)
    state_ = FlightState::Disarmed;
}

void SimulatedAircraft::step() {
  const double t = seconds();
  advanceState(t);

  const bool stabilize = state_ == FlightState::Stabilize;
  const bool flying = stabilize || state_ == FlightState::Manual;

  const bool piloted = sticksAt_ >= 0 && t - sticksAt_ < kPilotTimeoutS;
  const bool motor = isArmed(state_) && state_ != FlightState::FailsafeLong;
  if (piloted && motor && sticks_.throttle > kThrottleIdle)
    throttleUsed_ = true;

  const double throttleGoal =
      piloted ? (motor ? sticks_.throttle : 0.0)
              : (flying ? 0.45 + 0.12 * std::sin(0.07 * t) : 0.0);
  throttle_ += (throttleGoal - throttle_) * std::min(1.0, 1.5 * kDt);

  const double stickRoll =
      piloted ? sticks_.roll * kMaxRollDeg
              : 22.0 * std::sin(0.23 * t) + 9.0 * std::sin(0.71 * t + 0.5);
  const double stickPitch =
      piloted ? sticks_.pitch * kMaxPitchDeg
              : 5.0 * std::sin(0.17 * t + 1.0) + 2.5 * std::sin(0.53 * t);

  double rollGoal = 0.8, pitchGoal = -1.2; // on the bench: not quite level
  double rollK = 4, pitchK = 4, rollZeta = 1, pitchZeta = 1;
  double turbulence = 0.4;
  if (stabilize) {
    rollGoal = stickRoll - 2.5 / (1.0 + 10.0 * gains_.rollI);
    pitchGoal = stickPitch - 2.0 / (1.0 + 10.0 * gains_.pitchI);
    rollK = std::clamp(1.2 * gains_.rollP, 0.3, 10.0);
    pitchK = std::clamp(1.2 * gains_.pitchP, 0.3, 10.0);
    rollZeta = std::clamp(0.15 + 0.8 * gains_.rollD, 0.05, 2.0);
    pitchZeta = std::clamp(0.15 + 0.8 * gains_.pitchD, 0.05, 2.0);
    turbulence = 18;
  } else if (flying) {
    rollGoal = stickRoll;
    pitchGoal = stickPitch;
    rollK = pitchK = 1.8;
    rollZeta = pitchZeta = 0.45;
    turbulence = 30;
  }

  turbRoll_ += -2.0 * turbRoll_ * kDt + gauss() * turbulence * std::sqrt(kDt);
  turbPitch_ +=
      -2.0 * turbPitch_ * kDt + gauss() * turbulence * 0.6 * std::sqrt(kDt);
  integrate(roll_, rollRate_, rollGoal, rollK, rollZeta, turbRoll_);
  integrate(pitch_, pitchRate_, pitchGoal, pitchK, pitchZeta, turbPitch_);

  soc_ = std::max(0.0, soc_ - throttle_ * kDt / 300.0);
  const double cellV = 3.45 + 0.75 * soc_ - 0.18 * throttle_;
  batteryV_ = limits::kCells * cellV + gauss() * 0.015;

  TelemetrySample s;
  s.state = state_;
  s.roll = static_cast<float>(roll_);
  s.pitch = static_cast<float>(pitch_);
  if (stabilize) {
    s.rollTarget = static_cast<float>(stickRoll);
    s.pitchTarget = static_cast<float>(stickPitch);
  }

  const double gyroNoise = flying ? 0.6 : 0.15;
  const double turnRate =
      flying
          ? 9.81 / kCruiseSpeed *
                std::tan(std::clamp(roll_, -70.0, 70.0) * kDegToRad) / kDegToRad
          : 0.0;
  s.gyroX = static_cast<float>(rollRate_ + gauss() * gyroNoise);
  s.gyroY = static_cast<float>(pitchRate_ + gauss() * gyroNoise);
  s.gyroZ = static_cast<float>(turnRate + gauss() * gyroNoise);

  const double r = roll_ * kDegToRad, p = pitch_ * kDegToRad;
  const double vibration = 0.01 + 0.12 * throttle_;
  s.accelX = static_cast<float>(-std::sin(p) + gauss() * vibration);
  s.accelY =
      static_cast<float>(std::sin(r) * std::cos(p) + gauss() * vibration);
  s.accelZ =
      static_cast<float>(std::cos(r) * std::cos(p) + gauss() * vibration);

  double pitchCorrection = 0, rollCorrection = 0;
  if (stabilize) {
    pitchCorrection = gains_.pitchP * (stickPitch - pitch_) * 10 -
                      gains_.pitchD * pitchRate_ * 2;
    rollCorrection =
        gains_.rollP * (stickRoll - roll_) * 10 - gains_.rollD * rollRate_ * 2;
  } else if (flying) {
    pitchCorrection = stickPitch * 12;
    rollCorrection = stickRoll * 8;
  }
  auto sign = [this](uint8_t bit) { return (reverse_ & bit) ? -1.0 : 1.0; };
  s.elevator = pulse(sign(REVERSE_ELEVATOR) * pitchCorrection);
  s.aileronL = pulse(sign(REVERSE_AILERON_LEFT) * rollCorrection);
  s.aileronR = pulse(sign(REVERSE_AILERON_RIGHT) * -rollCorrection);
  s.rudder = pulse(sign(REVERSE_RUDDER) * turnRate * 4);
  s.throttle = static_cast<uint16_t>(1000 + throttle_ * 1000);

  s.batteryV = static_cast<float>(batteryV_);
  s.loopHz = uniform_(rng_) < 0.05 ? 99 : 100;

  s.seq = seq_++;
  if (linkDown() || uniform_(rng_) < kPacketLoss)
    return;

  s.receivedMs = monotonicMs();
  emit telemetry(s);
}
