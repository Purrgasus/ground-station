#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <functional>
#include <random>

#include "protocol/command.hpp"
#include "protocol/sticks.hpp"
#include "telemetry/Telemetry.hpp"

class SimulatedAircraft : public QObject {
  Q_OBJECT
public:
  explicit SimulatedAircraft(QObject *parent = nullptr);

  void start();
  void stop();
  bool isRunning() const { return timer_.isActive(); }

public slots:
  void arm();
  void disarm();
  void setMode(FlightState mode);
  void setGains(const PidGains &gains);
  void saveGains();
  void setReverse(uint8_t reverse);
  void setSticks(const Sticks &sticks);

signals:
  void telemetry(const TelemetrySample &sample);
  void gainsReported(const PidGains &gains);
  void reverseReported(uint8_t reverse);
  void commandResult(const QString &command, bool accepted,
                     const QString &rejection);

private:
  void step();
  void advanceState(double t);
  bool linkDown() const;
  double seconds() const { return clock_.elapsed() / 1000.0; }
  double gauss() { return gauss_(rng_); }
  void deliver(const QString &command, std::function<QString()> handle);

  QTimer timer_;
  QElapsedTimer clock_;
  std::mt19937 rng_;
  std::normal_distribution<double> gauss_{0.0, 1.0};
  std::uniform_real_distribution<double> uniform_{0.0, 1.0};

  FlightState state_ = FlightState::Boot;
  PidGains gains_;
  uint8_t seq_ = 0;
  double armedAt_ = 0;
  Sticks sticks_;
  double sticksAt_ = -1;
  bool throttleUsed_ = false;
  uint8_t reverse_ = 0;
  double soc_ = 0; // battery state of charge, 0..1
  double batteryV_ = 0;
  double throttle_ = 0; // 0..1
  double roll_ = 0, pitch_ = 0;
  double rollRate_ = 0, pitchRate_ = 0;
  double turbRoll_ = 0, turbPitch_ = 0;
};
