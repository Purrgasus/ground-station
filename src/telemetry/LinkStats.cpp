#include "telemetry/LinkStats.hpp"

void LinkStats::reset() { *this = LinkStats(); }

void LinkStats::onPacket(uint8_t seq, qint64 nowMs) {
  if (haveSeq_) {
    const auto step = static_cast<uint8_t>(seq - lastSeq_);
    if (step == 0)
      return; // duplicate

    const int missed = step - 1;
    missed_.push_back(missed);
    missedTotal_ += missed;
    if (missed_.size() > kLossWindow) {
      missedTotal_ -= missed_.front();
      missed_.pop_front();
    }
  }
  haveSeq_ = true;
  lastSeq_ = seq;

  arrivals_.push_back(nowMs);
  while (nowMs - arrivals_.front() > kRateWindowMs)
    arrivals_.pop_front();
}

double LinkStats::packetRate(qint64 nowMs) const {
  int count = 0;
  for (auto it = arrivals_.rbegin();
       it != arrivals_.rend() && nowMs - *it <= kRateWindowMs; ++it)
    ++count;
  return count * 1000.0 / kRateWindowMs;
}

double LinkStats::lossPercent() const {
  const int expected = static_cast<int>(missed_.size()) + missedTotal_;
  return expected > 0 ? 100.0 * missedTotal_ / expected : 0.0;
}
