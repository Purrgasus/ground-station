#include "telemetry/SerialLink.hpp"

#include "protocol/packet.hpp"
#include "protocol/telemetry.hpp"

namespace {

constexpr int kUplinkMs = 20;
constexpr int kHeartbeatEvery = 5;
constexpr qint64 kSticksTimeoutMs = 100;
constexpr int kConfigRetryMs = 1000;
constexpr qint64 kStatusTimeoutMs = 1000;

QString reasonText(uint8_t reason) {
  switch (reason) {
  case REASON_BAD_STATE:
    return "not allowed in the current state";
  case REASON_NOT_READY:
    return "aircraft not ready";
  case REASON_BAD_ARGUMENT:
    return "invalid value";
  case REASON_UNKNOWN_COMMAND:
    return "unknown command";
  case REASON_FAILED:
    return "failed on the aircraft";
  case REASON_LOW_BATTERY:
    return "battery too low or not connected";
  case REASON_THROTTLE_UP:
    return "throttle not at zero";
  default:
    return "rejected";
  }
}

PidGains toGains(const float (&g)[GAIN_COUNT]) {
  return {g[0], g[1], g[2], g[3], g[4], g[5]};
}

} // namespace

SerialLink::SerialLink(QObject *parent) : QObject(parent) {
  connect(&port_, &QSerialPort::readyRead, this, &SerialLink::readAvailable);
  connect(&port_, &QSerialPort::errorOccurred, this,
          [this](QSerialPort::SerialPortError error) {
            if (error != QSerialPort::ResourceError || !port_.isOpen())
              return;
            const QString message = port_.errorString();
            close();
            emit failed(message);
          });

  heartbeat_.setInterval(kUplinkMs);
  heartbeat_.setTimerType(Qt::PreciseTimer);
  connect(&heartbeat_, &QTimer::timeout, this, &SerialLink::sendUplink);

  configRequest_.setInterval(kConfigRetryMs);
  connect(&configRequest_, &QTimer::timeout, this, [this] {
    CommandRequest request;
    request.command = CMD_GET_CONFIG;
    sendCommand({}, request);
  });
}

bool SerialLink::open(const QString &portName) {
  close();
  reader_ = {};
  badPackets_ = 0;
  haveGains_ = false;
  statusMs_ = -1;
  sticksMs_ = -1;
  pending_.clear();
  port_.setPortName(portName);
  port_.setBaudRate(QSerialPort::Baud115200);
  if (!port_.open(QIODevice::ReadWrite))
    return false;
  port_.setDataTerminalReady(true);
  heartbeat_.start();
  configRequest_.start();
  return true;
}

void SerialLink::close() {
  heartbeat_.stop();
  configRequest_.stop();
  if (port_.isOpen())
    port_.close();
}

void SerialLink::arm() {
  CommandRequest request;
  request.command = CMD_ARM;
  sendCommand("Arm", request);
}

void SerialLink::disarm() {
  CommandRequest request;
  request.command = CMD_DISARM;
  sendCommand("Disarm", request);
}

void SerialLink::setMode(FlightState mode) {
  CommandRequest request;
  request.command = CMD_SET_MODE;
  request.mode = static_cast<uint8_t>(mode);
  sendCommand(mode == FlightState::Manual ? "Manual" : "Stabilize", request);
}

void SerialLink::setGains(const PidGains &gains) {
  CommandRequest request;
  request.command = CMD_SET_GAINS;
  const float values[GAIN_COUNT] = {gains.pitchP, gains.pitchI, gains.pitchD,
                                    gains.rollP,  gains.rollI,  gains.rollD};
  std::copy(std::begin(values), std::end(values), request.gains);
  sendCommand("Set gains", request);
}

void SerialLink::setSticks(const Sticks &sticks) {
  sticks_ = sticks;
  sticksMs_ = monotonicMs();
}

void SerialLink::sendUplink() {
  if (sticksMs_ >= 0 && monotonicMs() - sticksMs_ < kSticksTimeoutMs)
    send(encodeSticks(txSeq_++, sticks_));
  else if (++uplinkTick_ % kHeartbeatEvery == 0)
    send(encodeHeartbeat(txSeq_++));
}

void SerialLink::setReverse(uint8_t reverse) {
  CommandRequest request;
  request.command = CMD_SET_REVERSE;
  request.reverse = reverse;
  sendCommand("Set servo direction", request);
}

void SerialLink::saveGains() {
  CommandRequest request;
  request.command = CMD_SAVE_CONFIG;
  sendCommand("Save to flash", request);
}

void SerialLink::sendCommand(const QString &name, CommandRequest request) {
  request.id = nextCommandId_++;
  pending_.insert(request.id, name);
  send(encodeCommand(txSeq_++, request));
}

void SerialLink::send(const Packet &packet) {
  if (!port_.isOpen())
    return;
  uint8_t frame[PACKET_FRAME_MAX];
  const size_t size = cobsFrame(reinterpret_cast<const uint8_t *>(&packet),
                                sizeof(packet), frame);
  port_.write(reinterpret_cast<const char *>(frame), qint64(size));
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
  if (packet.type == TELEMETRY)
    handleTelemetry(packet);
  else if (packet.type == ACK || packet.type == NACK)
    handleReply(packet);
  else if (packet.type == STATUS)
    handleStatus(packet);
}

void SerialLink::handleTelemetry(const Packet &packet) {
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
  s.uplinkQuality = attitude.linkQuality;
  s.hasOutputs = statusMs_ >= 0 && s.receivedMs - statusMs_ < kStatusTimeoutMs;
  if (s.hasOutputs) {
    s.elevator = status_.elevator;
    s.aileronL = status_.aileronL;
    s.aileronR = status_.aileronR;
    s.rudder = status_.rudder;
    s.throttle = status_.throttle;
    s.loopHz = status_.loopHz;
  }
  emit telemetry(s);
}

void SerialLink::handleStatus(const Packet &packet) {
  if (decodeStatus(packet, status_))
    statusMs_ = monotonicMs();
}

void SerialLink::handleReply(const Packet &packet) {
  CommandReply reply;
  if (!decodeReply(packet, reply))
    return;

  if (reply.hasGains) {
    emit gainsReported(toGains(reply.gains));
    emit reverseReported(reply.reverse);
    if (reply.command == CMD_GET_CONFIG) {
      haveGains_ = true;
      configRequest_.stop();
    }
  }

  const QString name = pending_.take(reply.id);
  if (!name.isEmpty())
    emit commandResult(name, reply.accepted,
                       reply.accepted ? QString() : reasonText(reply.reason));
}
