#pragma once
// UNIX 時刻 → 日本時間の「日番号」と「0時からの分」

#include <stdint.h>

namespace feeder {

constexpr int32_t kJstOffsetSec = 9 * 60 * 60;  // 日本は夏時間がないので固定オフセットで十分
constexpr uint32_t kMinValidEpoch = 1700000000; // これより前なら「時刻が未同期」とみなす（2023-11）

struct LocalTime {
  uint32_t day;          // 1970-01-01 からの日数（日本時間）
  uint16_t minuteOfDay;  // 0〜1439
};

inline LocalTime toLocal(uint32_t epoch, int32_t offsetSec = kJstOffsetSec) {
  const int64_t t = static_cast<int64_t>(epoch) + offsetSec;
  return {static_cast<uint32_t>(t / 86400), static_cast<uint16_t>((t % 86400) / 60)};
}

// 日本時間の day / 分 → UNIX 時刻
inline uint32_t toEpoch(uint32_t day, uint16_t minuteOfDay, int32_t offsetSec = kJstOffsetSec) {
  return static_cast<uint32_t>(static_cast<int64_t>(day) * 86400 + minuteOfDay * 60 - offsetSec);
}

inline bool isTimeValid(uint32_t epoch) { return epoch >= kMinValidEpoch; }

}  // namespace feeder
