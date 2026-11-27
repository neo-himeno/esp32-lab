#include "safety.h"

namespace feeder {

Decision Safety::check(Source src, uint8_t compartments, uint32_t nowSec, uint32_t day) const {
  if (compartments == 0 || compartments > cfg_.maxCompartmentsPerFeed) {
    return {Verdict::RejectInvalidAmount, 0};
  }
  // 人がその場にいる前提の操作なので、回数と間隔の制限を外す
  if (src == Source::Override) {
    return {Verdict::Allow, 0};
  }
  if (feedsOn(day) >= cfg_.maxPerDay) {
    return {Verdict::RejectDailyLimit, 0};
  }
  if (hasLast_ && nowSec >= lastSec_) {
    const uint32_t elapsed = nowSec - lastSec_;
    if (elapsed < cfg_.minIntervalSec) {
      return {Verdict::RejectMinInterval, cfg_.minIntervalSec - elapsed};
    }
  }
  return {Verdict::Allow, 0};
}

void Safety::record(uint32_t nowSec, uint32_t day) {
  if (day != day_) {
    day_ = day;
    count_ = 0;
  }
  if (count_ < 255) count_++;
  lastSec_ = nowSec;
  hasLast_ = true;
}

void Safety::reset() {
  hasLast_ = false;
  lastSec_ = 0;
  day_ = 0;
  count_ = 0;
}

const char* sourceName(Source s) {
  switch (s) {
    case Source::Button: return "button";
    case Source::Override: return "override";
    case Source::Timer: return "timer";
    case Source::Remote: return "remote";
    case Source::Serial: return "serial";
  }
  return "unknown";
}

const char* verdictName(Verdict v) {
  switch (v) {
    case Verdict::Allow: return "allow";
    case Verdict::RejectDailyLimit: return "daily_limit";
    case Verdict::RejectMinInterval: return "min_interval";
    case Verdict::RejectInvalidAmount: return "invalid_amount";
  }
  return "unknown";
}

}  // namespace feeder
