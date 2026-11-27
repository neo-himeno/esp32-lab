#pragma once
// タイマー給餌のスケジュール判定
//
// ルール（design.md 4.4）
//   - 各スケジュールは「1日1回」。実行済みかどうかを lastDay で覚える
//   - 予定時刻から graceMin 分以内なら実行（停電から復帰した直後の追いつきも含む）
//   - それより遅れていたら実行せず「スキップ」とする（まとめて給餌しない）
//   - 猶予は日付をまたがない（23:55 の予定に 0:05 に復帰した場合は追いつかない）

#include <stdint.h>

#include "clock.h"

namespace feeder {

constexpr uint8_t kMaxSchedules = 6;
constexpr uint32_t kNeverRan = 0xFFFFFFFFu;

struct ScheduleEntry {
  uint8_t hour;
  uint8_t minute;
  uint8_t portions;
  bool enabled;
  uint32_t lastDay;  // 最後に処理した日（実行・拒否・スキップのいずれか）。kNeverRan = 未処理

  uint16_t slot() const { return static_cast<uint16_t>(hour) * 60 + minute; }
};

struct ScheduleTable {
  uint8_t count;
  ScheduleEntry entries[kMaxSchedules];
};

enum class SlotAction : uint8_t { None, Run, Skip };

struct DueSlot {
  SlotAction action;
  uint8_t index;
};

class Scheduler {
 public:
  // 今処理すべきスケジュールを1件返す（なければ None）
  static DueSlot findDue(const ScheduleTable& t, LocalTime now, uint16_t graceMin = 15);

  static void markHandled(ScheduleTable& t, uint8_t index, uint32_t day);

  // 今日すでに時刻を過ぎた枠を「処理済み」にする。
  // スケジュールを変更した直後や初回起動時に、過去の枠がスキップ通知されないようにする。
  static void markPassed(ScheduleTable& t, LocalTime now);

  // 次の給餌予定（UNIX 時刻）。有効なスケジュールがなければ false
  static bool nextRun(const ScheduleTable& t, uint32_t nowEpoch, uint32_t& outEpoch);

  // 入力チェック（時刻の範囲、件数、区画数）
  static bool isValid(const ScheduleTable& t, uint8_t maxPortions);

  static ScheduleTable defaults();
};

}  // namespace feeder
