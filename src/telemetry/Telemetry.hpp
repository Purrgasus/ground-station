#pragma once

#include <QElapsedTimer>
#include <QString>
#include <cstdint>
#include <limits>

enum class FlightState : uint8_t {
  Boot,
  Calibrating,
  Disarmed,
  Armed,
  Manual,
  Stabilize,
  FailsafeShort,
  FailsafeLong,
  Emergency,
};

struct TelemetrySample {
  qint64 receivedMs = 0;
  uint8_t seq = 0;
  FlightState state = FlightState::Boot;

  float roll = 0, pitch = 0; // deg, + = right wing down / nose up
  float rollTarget =
      std::numeric_limits<float>::quiet_NaN(); // NaN when not stabilizing
  float pitchTarget = std::numeric_limits<float>::quiet_NaN();
  float gyroX = 0, gyroY = 0, gyroZ = 0;    // deg/s
  float accelX = 0, accelY = 0, accelZ = 0; // g

  uint16_t elevator = 1500, aileronL = 1500, aileronR = 1500,
           rudder = 1500;   // us
  uint16_t throttle = 1000; // us

  float batteryV = 0;
  uint16_t loopHz = 0;
  bool hasOutputs = true;
  int uplinkQuality = -1;
};

struct PidGains {
  float pitchP = 0, pitchI = 0, pitchD = 0;
  float rollP = 0, rollI = 0, rollD = 0;
};

enum class LinkHealth { Disconnected, Waiting, Live, Stale, Lost };
enum class Severity { Info, Warn, Crit };

namespace limits {
constexpr int kCells = 4; // 4S LiPo
constexpr float kCellFullV = 4.2f;
constexpr float kCellWarnV = 3.7f;
constexpr float kCellCritV = 3.5f;
constexpr qint64 kStaleMs = 300; // no packet for this long: data is stale
constexpr qint64 kLostMs = 1500; // no packet for this long: link is lost
} // namespace limits

inline qint64 monotonicMs() {
  static const QElapsedTimer timer = [] {
    QElapsedTimer t;
    t.start();
    return t;
  }();
  return timer.elapsed();
}

QString stateName(FlightState state);
bool isArmed(FlightState state);
bool isFlying(FlightState state);
bool isFailsafe(FlightState state);
