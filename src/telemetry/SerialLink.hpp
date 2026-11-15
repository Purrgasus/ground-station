#pragma once

#include <QObject>
#include <QSerialPort>

#include "protocol/cobs.hpp"
#include "protocol/protocol.hpp"
#include "telemetry/Telemetry.hpp"

class SerialLink : public QObject {
  Q_OBJECT
public:
  explicit SerialLink(QObject *parent = nullptr);

  bool open(const QString &portName);
  void close();
  bool isOpen() const { return port_.isOpen(); }
  QString errorString() const { return port_.errorString(); }
  quint32 badFrames() const { return reader_.errors() + badPackets_; }

signals:
  void telemetry(const TelemetrySample &sample);
  void failed(const QString &error);

private:
  void readAvailable();
  void handleFrame(const uint8_t *data, size_t size);

  QSerialPort port_;
  CobsReader<sizeof(Packet)> reader_;
  quint32 badPackets_ = 0;
};
