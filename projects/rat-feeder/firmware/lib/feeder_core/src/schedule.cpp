#include "schedule.h"

namespace feeder {

DueSlot Scheduler::findDue(const ScheduleTable& t, LocalTime now, uint16_t graceMin) {
  for (uint8_t i = 0; i < t.count && i < kMaxSchedules; i++) {
    const ScheduleEntry& e = t.entries[i];
    if (!e.enabled || e.lastDay == now.day) continue;
    const uint16_t slot = e.slot();
    if (now.minuteOfDay < slot) continue;
    const uint16_t late = now.minuteOfDay - slot;
    return {late <= graceMin ? SlotAction::Run : SlotAction::Skip, i};
  }
  return {SlotAction::None, 0};
}

void Scheduler::markHandled(ScheduleTable& t, uint8_t index, uint32_t day) {
  if (index < t.count && index < kMaxSchedules) t.entries[index].lastDay = day;
}

void Scheduler::markPassed(ScheduleTable& t, LocalTime now) {
  for (uint8_t i = 0; i < t.count && i < kMaxSchedules; i++) {
    ScheduleEntry& e = t.entries[i];
    if (e.slot() <= now.minuteOfDay) {
      e.lastDay = now.day;
    } else if (e.lastDay == now.day) {
      // 今日まだ来ていない枠は「未処理」に戻す（時刻を後ろにずらした場合など）
      e.lastDay = kNeverRan;
    }
  }
}

bool Scheduler::nextRun(const ScheduleTable& t, uint32_t nowEpoch, uint32_t& outEpoch) {
  const LocalTime now = toLocal(nowEpoch);
  bool found = false;
  uint32_t best = 0;
  for (uint8_t i = 0; i < t.count && i < kMaxSchedules; i++) {
    const ScheduleEntry& e = t.entries[i];
    if (!e.enabled) continue;
    const bool today = e.slot() > now.minuteOfDay && e.lastDay != now.day;
    const uint32_t ep = toEpoch(today ? now.day : now.day + 1, e.slot());
    if (!found || ep < best) {
      best = ep;
      found = true;
    }
  }
  if (found) outEpoch = best;
  return found;
}

bool Scheduler::isValid(const ScheduleTable& t, uint8_t maxPortions) {
  if (t.count > kMaxSchedules) return false;
  for (uint8_t i = 0; i < t.count; i++) {
    const ScheduleEntry& e = t.entries[i];
    if (e.hour > 23 || e.minute > 59) return false;
    if (e.portions == 0 || e.portions > maxPortions) return false;
  }
  return true;
}

ScheduleTable Scheduler::defaults() {
  ScheduleTable t{};
  t.count = 2;
  t.entries[0] = {8, 0, 2, true, kNeverRan};
  t.entries[1] = {20, 0, 2, true, kNeverRan};
  return t;
}

}  // namespace feeder
