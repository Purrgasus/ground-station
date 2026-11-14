#pragma once

#include <QFile>
#include <QString>
#include <QTextStream>

#include "telemetry/Telemetry.hpp"

class TelemetryRecorder {
public:
  bool start(const QString &dir);
  void stop();
  void write(const TelemetrySample &sample);

  bool isRecording() const { return file_.isOpen(); }
  QString path() const { return file_.fileName(); }
  qint64 sampleCount() const { return count_; }
  QString errorString() const { return error_; }

private:
  QFile file_;
  QTextStream out_;
  qint64 count_ = 0;
  qint64 firstMs_ = -1;
  QString error_;
};
