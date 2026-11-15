#pragma once

#include <QHash>
#include <QObject>
#include <QSerialPort>
#include <QTimer>

#include "protocol/cobs.hpp"
#include "protocol/command.hpp"
#include "protocol/protocol.hpp"
#include "protocol/status.hpp"
#include "protocol/sticks.hpp"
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
  void failed(const QString &error);

private:
  void readAvailable();
  void handleFrame(const uint8_t *data, size_t size);
  void handleTelemetry(const Packet &packet);
  void handleReply(const Packet &packet);
  void handleStatus(const Packet &packet);
  void send(const Packet &packet);
  void sendUplink();
  void sendCommand(const QString &name, CommandRequest request);

  QSerialPort port_;
  CobsReader<sizeof(Packet)> reader_;
  QTimer heartbeat_;
  QTimer configRequest_;
  QHash<uint8_t, QString> pending_;
  uint8_t txSeq_ = 0;
  uint8_t nextCommandId_ = 1;
  bool haveGains_ = false;
  Status status_;
  qint64 statusMs_ = -1;
  Sticks sticks_;
  qint64 sticksMs_ = -1;
  int uplinkTick_ = 0;
  quint32 badPackets_ = 0;
};
