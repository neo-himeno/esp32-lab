#pragma once
// 給餌ログ（直近 N 件のリングバッファ）。構造体ごと NVS に保存できるよう、固定長・ポインタなし。

#include <stdint.h>

namespace feeder {

enum class FeedResult : uint8_t { Ok, Rejected, Skipped, Failed };

// 拒否やスキップの理由（Verdict を含む）
enum class FeedReason : uint8_t {
  None,
  DailyLimit,
  MinInterval,
  InvalidAmount,
  Busy,
  TimeNotSynced,
  Late,  // 予定時刻から遅れすぎた（スキップ）
};

struct LogEntry {
  uint32_t ts;        // UNIX 時刻（時刻未同期なら 0）
  uint8_t source;     // Source
  uint8_t portions;
  uint8_t result;     // FeedResult
  uint8_t reason;     // FeedReason
};

class FeedLog {
 public:
  static constexpr uint8_t kCapacity = 50;

  void push(const LogEntry& e) {
    buf_[head_] = e;
    head_ = static_cast<uint8_t>((head_ + 1) % kCapacity);
    if (count_ < kCapacity) count_++;
  }

  uint8_t size() const { return count_; }

  // i = 0 が最新
  const LogEntry& newest(uint8_t i) const {
    const uint8_t idx = static_cast<uint8_t>((head_ + kCapacity - 1 - (i % kCapacity)) % kCapacity);
    return buf_[idx];
  }

  void clear() {
    head_ = 0;
    count_ = 0;
  }

 private:
  LogEntry buf_[kCapacity] = {};
  uint8_t head_ = 0;
  uint8_t count_ = 0;
};

const char* resultName(FeedResult r);
const char* reasonName(FeedReason r);

}  // namespace feeder
