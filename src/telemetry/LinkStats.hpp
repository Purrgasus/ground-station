#pragma once

#include <QtGlobal>
#include <cstddef>
#include <cstdint>
#include <deque>

class LinkStats {
public:
  void reset();
  void onPacket(uint8_t seq, qint64 nowMs);

  double packetRate(qint64 nowMs) const;
  double lossPercent() const;

private:
  static constexpr qint64 kRateWindowMs = 1000;
  static constexpr std::size_t kLossWindow = 200;

  std::deque<qint64> arrivals_;
  std::deque<int> missed_;
  int missedTotal_ = 0;
  bool haveSeq_ = false;
  uint8_t lastSeq_ = 0;
};
