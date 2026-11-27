// スケジュール・時刻・ログのテスト: pio test -e native
#include <unity.h>

#include "clock.h"
#include "feed_log.h"
#include "schedule.h"

using namespace feeder;

void setUp() {}
void tearDown() {}

// 2026-11-27 00:00 JST = 2026-11-26 15:00 UTC
static const uint32_t kMidnightJst = 1795705200;
static uint32_t at(uint16_t h, uint16_t m, uint32_t dayOffset = 0) {
  return kMidnightJst + dayOffset * 86400 + h * 3600 + m * 60;
}

// --- clock ---

void test_to_local_jst() {
  LocalTime lt = toLocal(at(8, 30));
  TEST_ASSERT_EQUAL_UINT16(8 * 60 + 30, lt.minuteOfDay);
  LocalTime next = toLocal(at(0, 0, 1));
  TEST_ASSERT_EQUAL_UINT32(lt.day + 1, next.day);
  TEST_ASSERT_EQUAL_UINT16(0, next.minuteOfDay);
  // 23:59 JST はまだ同じ日
  TEST_ASSERT_EQUAL_UINT32(lt.day, toLocal(at(23, 59)).day);
}

void test_to_epoch_roundtrip() {
  LocalTime lt = toLocal(at(20, 0));
  TEST_ASSERT_EQUAL_UINT32(at(20, 0), toEpoch(lt.day, lt.minuteOfDay));
}

// --- schedule ---

void test_runs_at_slot_time() {
  ScheduleTable t = Scheduler::defaults();
  DueSlot d = Scheduler::findDue(t, toLocal(at(8, 0)));
  TEST_ASSERT_EQUAL(SlotAction::Run, d.action);
  TEST_ASSERT_EQUAL_UINT8(0, d.index);
}

void test_nothing_due_before_slot() {
  ScheduleTable t = Scheduler::defaults();
  TEST_ASSERT_EQUAL(SlotAction::None, Scheduler::findDue(t, toLocal(at(7, 59))).action);
}

void test_runs_only_once_per_day() {
  ScheduleTable t = Scheduler::defaults();
  LocalTime now = toLocal(at(8, 0));
  Scheduler::markHandled(t, 0, now.day);
  TEST_ASSERT_EQUAL(SlotAction::None, Scheduler::findDue(t, toLocal(at(8, 1))).action);
  // 翌日はまた実行される
  TEST_ASSERT_EQUAL(SlotAction::Run, Scheduler::findDue(t, toLocal(at(8, 0, 1))).action);
}

void test_catch_up_within_grace() {
  ScheduleTable t = Scheduler::defaults();
  // 停電から 08:15 に復帰 → 1回だけ実行
  TEST_ASSERT_EQUAL(SlotAction::Run, Scheduler::findDue(t, toLocal(at(8, 15))).action);
}

void test_skip_when_too_late() {
  ScheduleTable t = Scheduler::defaults();
  DueSlot d = Scheduler::findDue(t, toLocal(at(8, 16)));
  TEST_ASSERT_EQUAL(SlotAction::Skip, d.action);
  Scheduler::markHandled(t, d.index, toLocal(at(8, 16)).day);
  TEST_ASSERT_EQUAL(SlotAction::None, Scheduler::findDue(t, toLocal(at(9, 0))).action);
}

void test_does_not_bulk_run_after_long_outage() {
  ScheduleTable t = Scheduler::defaults();
  // 21:00 に復帰（08:00 と 20:00 の両方を過ぎている）→ どちらもスキップで、実行はされない
  LocalTime now = toLocal(at(21, 0));
  for (int i = 0; i < 2; i++) {
    DueSlot d = Scheduler::findDue(t, now);
    TEST_ASSERT_EQUAL(SlotAction::Skip, d.action);
    Scheduler::markHandled(t, d.index, now.day);
  }
  TEST_ASSERT_EQUAL(SlotAction::None, Scheduler::findDue(t, now).action);
}

void test_disabled_entries_are_ignored() {
  ScheduleTable t = Scheduler::defaults();
  t.entries[0].enabled = false;
  TEST_ASSERT_EQUAL(SlotAction::None, Scheduler::findDue(t, toLocal(at(8, 0))).action);
}

void test_mark_passed_prevents_skip_spam_after_edit() {
  ScheduleTable t = Scheduler::defaults();
  LocalTime now = toLocal(at(14, 0));
  Scheduler::markPassed(t, now);
  TEST_ASSERT_EQUAL(SlotAction::None, Scheduler::findDue(t, now).action);
  // 20:00 はまだ実行される
  TEST_ASSERT_EQUAL(SlotAction::Run, Scheduler::findDue(t, toLocal(at(20, 0))).action);
}

void test_mark_passed_reopens_moved_slot() {
  ScheduleTable t = Scheduler::defaults();
  LocalTime now = toLocal(at(8, 5));
  Scheduler::markHandled(t, 0, now.day);  // 08:00 は実行済み
  t.entries[0].hour = 10;                 // 10:00 に変更
  Scheduler::markPassed(t, now);
  TEST_ASSERT_EQUAL(SlotAction::Run, Scheduler::findDue(t, toLocal(at(10, 0))).action);
}

void test_next_run() {
  ScheduleTable t = Scheduler::defaults();
  uint32_t next = 0;
  TEST_ASSERT_TRUE(Scheduler::nextRun(t, at(9, 0), next));
  TEST_ASSERT_EQUAL_UINT32(at(20, 0), next);
  TEST_ASSERT_TRUE(Scheduler::nextRun(t, at(21, 0), next));
  TEST_ASSERT_EQUAL_UINT32(at(8, 0, 1), next);
  t.entries[0].enabled = false;
  t.entries[1].enabled = false;
  TEST_ASSERT_FALSE(Scheduler::nextRun(t, at(9, 0), next));
}

void test_validation() {
  ScheduleTable t = Scheduler::defaults();
  TEST_ASSERT_TRUE(Scheduler::isValid(t, 24));
  t.entries[0].hour = 24;
  TEST_ASSERT_FALSE(Scheduler::isValid(t, 24));
  t = Scheduler::defaults();
  t.entries[1].portions = 0;
  TEST_ASSERT_FALSE(Scheduler::isValid(t, 24));
  t = Scheduler::defaults();
  t.count = kMaxSchedules + 1;
  TEST_ASSERT_FALSE(Scheduler::isValid(t, 24));
}

// --- feed log ---

void test_log_ring_buffer() {
  FeedLog log;
  for (uint32_t i = 1; i <= FeedLog::kCapacity + 5; i++) {
    log.push({i, 0, 2, 0, 0});
  }
  TEST_ASSERT_EQUAL_UINT8(FeedLog::kCapacity, log.size());
  TEST_ASSERT_EQUAL_UINT32(FeedLog::kCapacity + 5, log.newest(0).ts);
  TEST_ASSERT_EQUAL_UINT32(6, log.newest(FeedLog::kCapacity - 1).ts);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_to_local_jst);
  RUN_TEST(test_to_epoch_roundtrip);
  RUN_TEST(test_runs_at_slot_time);
  RUN_TEST(test_nothing_due_before_slot);
  RUN_TEST(test_runs_only_once_per_day);
  RUN_TEST(test_catch_up_within_grace);
  RUN_TEST(test_skip_when_too_late);
  RUN_TEST(test_does_not_bulk_run_after_long_outage);
  RUN_TEST(test_disabled_entries_are_ignored);
  RUN_TEST(test_mark_passed_prevents_skip_spam_after_edit);
  RUN_TEST(test_mark_passed_reopens_moved_slot);
  RUN_TEST(test_next_run);
  RUN_TEST(test_validation);
  RUN_TEST(test_log_ring_buffer);
  return UNITY_END();
}
