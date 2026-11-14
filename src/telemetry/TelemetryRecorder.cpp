#include "telemetry/TelemetryRecorder.hpp"

#include <QDateTime>
#include <QDir>
#include <cmath>

namespace {
QString number(float value) {
  return std::isnan(value) ? QString() : QString::number(value, 'f', 3);
}
} // namespace

bool TelemetryRecorder::start(const QString &dir) {
  stop();
  if (!QDir().mkpath(dir)) {
    error_ = "cannot create " + dir;
    return false;
  }

  const QString name =
      QDateTime::currentDateTime().toString("'flight-'yyyyMMdd-HHmmss'.csv'");
  file_.setFileName(QDir(dir).filePath(name));
  if (!file_.open(QIODevice::WriteOnly | QIODevice::Text)) {
    error_ = file_.errorString();
    return false;
  }

  out_.setDevice(&file_);
  out_ << "t_ms,seq,state,roll,pitch,roll_target,pitch_target,gyro_x,gyro_y,"
          "gyro_z,"
          "accel_x,accel_y,accel_z,elevator,aileron_l,aileron_r,rudder,"
          "throttle,battery_v,loop_hz\n";
  count_ = 0;
  firstMs_ = -1;
  return true;
}

void TelemetryRecorder::stop() {
  if (!file_.isOpen())
    return;
  out_.flush();
  file_.close();
}

void TelemetryRecorder::write(const TelemetrySample &s) {
  if (!isRecording())
    return;
  if (firstMs_ < 0)
    firstMs_ = s.receivedMs;

  const QChar sep(',');
  out_ << (s.receivedMs - firstMs_) << sep << int(s.seq) << sep
       << stateName(s.state) << sep << number(s.roll) << sep << number(s.pitch)
       << sep << number(s.rollTarget) << sep << number(s.pitchTarget) << sep
       << number(s.gyroX) << sep << number(s.gyroY) << sep << number(s.gyroZ)
       << sep << number(s.accelX) << sep << number(s.accelY) << sep
       << number(s.accelZ) << sep << s.elevator << sep << s.aileronL << sep
       << s.aileronR << sep << s.rudder << sep << s.throttle << sep
       << number(s.batteryV) << sep << s.loopHz << '\n';
  ++count_;
}
