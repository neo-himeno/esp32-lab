#pragma once
// 給餌の安全判定（あげすぎ防止）
// Arduino に依存しない純粋なロジック。PC 上でテストできる（test/test_core）。

#include <stdint.h>

namespace feeder {

// 給餌要求の発生元
enum class Source : uint8_t {
  Button,    // 本体ボタン（短押し）
  Override,  // 本体ボタンの長押し、またはシリアルの force。安全上限を無視する
  Timer,     // タイマー（Phase 2）
  Remote,    // Web/MQTT（Phase 2〜）
  Serial,    // シリアルモニタからのコマンド（デバッグ用）
};

enum class Verdict : uint8_t {
  Allow,
  RejectDailyLimit,    // 1日の上限回数に達した
  RejectMinInterval,   // 前回から最短間隔が経っていない
  RejectInvalidAmount, // 区画数が 0、または上限超過（Override でも拒否する）
};

struct SafetyConfig {
  uint8_t maxPerDay = 3;                  // 1日の上限回数
  uint32_t minIntervalSec = 2 * 60 * 60;  // 最短間隔（秒）
  uint8_t maxCompartmentsPerFeed = 24;    // 1回あたりの最大区画数（8区画 × 3回転）
};

// 保存・復元用（NVS に丸ごと書き込む）
struct SafetyState {
  bool hasLast;
  uint32_t lastSec;
  uint32_t day;
  uint8_t count;
};

struct Decision {
  Verdict verdict;
  uint32_t retryAfterSec;  // RejectMinInterval のとき、あと何秒で受け付けるか
  bool allowed() const { return verdict == Verdict::Allow; }
};

// 時刻は「秒」と「日番号」を呼び出し側から渡す。
//   Phase 1: 起動からの経過時間（日番号 = 経過秒 / 86400）
//   Phase 2: NTP で合わせた日本時間
class Safety {
 public:
  explicit Safety(const SafetyConfig& cfg = SafetyConfig()) : cfg_(cfg) {}

  Decision check(Source src, uint8_t compartments, uint32_t nowSec, uint32_t day) const;
  void record(uint32_t nowSec, uint32_t day);
  void reset();

  uint8_t feedsOn(uint32_t day) const { return day == day_ ? count_ : 0; }
  bool hasLastFeed() const { return hasLast_; }
  uint32_t lastFeedSec() const { return lastSec_; }

  SafetyState state() const { return {hasLast_, lastSec_, day_, count_}; }
  void restore(const SafetyState& s) {
    hasLast_ = s.hasLast;
    lastSec_ = s.lastSec;
    day_ = s.day;
    count_ = s.count;
  }

  const SafetyConfig& config() const { return cfg_; }
  void setConfig(const SafetyConfig& cfg) { cfg_ = cfg; }

 private:
  SafetyConfig cfg_;
  bool hasLast_ = false;
  uint32_t lastSec_ = 0;
  uint32_t day_ = 0;
  uint8_t count_ = 0;
};

const char* sourceName(Source s);
const char* verdictName(Verdict v);

}  // namespace feeder
