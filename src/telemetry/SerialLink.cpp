#include "telemetry/SerialLink.hpp"

#include "protocol/packet.hpp"
#include "protocol/telemetry.hpp"

SerialLink::SerialLink(QObject *parent) : QObject(parent) {
  connect(&port_, &QSerialPort::readyRead, this, &SerialLink::readAvailable);
  connect(&port_, &QSerialPort::errorOccurred, this,
          [this](QSerialPort::SerialPortError error) {
            if (error != QSerialPort::ResourceError || !port_.isOpen())
              return;
            const QString message = port_.errorString();
            port_.close();
            emit failed(message);
          });
}

bool SerialLink::open(const QString &portName) {
  close();
  reader_ = {};
  badPackets_ = 0;
  port_.setPortName(portName);
  port_.setBaudRate(QSerialPort::Baud115200);
  if (!port_.open(QIODevice::ReadWrite))
    return false;
  port_.setDataTerminalReady(true);
  return true;
}

void SerialLink::close() {
  if (port_.isOpen())
    port_.close();
}

void SerialLink::readAvailable() {
  const QByteArray data = port_.readAll();
  for (const char byte : data) {
    if (reader_.push(static_cast<uint8_t>(byte)))
      handleFrame(reader_.frame(), reader_.size());
  }
}

void SerialLink::handleFrame(const uint8_t *data, size_t size) {
  Packet packet;
  if (size != sizeof(Packet) || !parsePacket(data, packet)) {
    badPackets_++;
    return;
  }

  Attitude attitude;
  if (!decodeAttitude(packet, attitude))
    return;

  TelemetrySample s;
  s.receivedMs = monotonicMs();
  s.seq = packet.seq;
  s.state = attitude.state <= static_cast<uint8_t>(FlightState::Emergency)
                ? static_cast<FlightState>(attitude.state)
                : FlightState::Boot;
  s.roll = attitude.roll;
  s.pitch = attitude.pitch;
  s.gyroX = attitude.gyroX;
  s.gyroY = attitude.gyroY;
  s.gyroZ = attitude.gyroZ;
  s.accelX = attitude.accelX;
  s.accelY = attitude.accelY;
  s.accelZ = attitude.accelZ;
  s.batteryV = attitude.batteryMv > 0
                   ? attitude.batteryMv / 1000.0f
                   : std::numeric_limits<float>::quiet_NaN();
  s.hasOutputs = false;
  emit telemetry(s);
}
