// lib/feeder_core のテスト（PC 上で実行）: pio test -e native
#include <unity.h>

#include "rotor.h"
#include "safety.h"

using namespace feeder;

static const uint32_t H = 60 * 60;

void setUp() {}
void tearDown() {}

// --- Safety ---

void test_first_feed_allowed() {
  Safety s;
  TEST_ASSERT_TRUE(s.check(Source::Button, 2, 100, 0).allowed());
}

void test_min_interval_rejects_and_reports_retry_after() {
  Safety s;
  s.record(1000, 0);
  Decision d = s.check(Source::Remote, 2, 1000 + H, 0);
  TEST_ASSERT_EQUAL(Verdict::RejectMinInterval, d.verdict);
  TEST_ASSERT_EQUAL_UINT32(H, d.retryAfterSec);
  TEST_ASSERT_TRUE(s.check(Source::Remote, 2, 1000 + 2 * H, 0).allowed());
}

void test_daily_limit() {
  Safety s;
  s.record(0, 0);
  s.record(3 * H, 0);
  s.record(6 * H, 0);
  TEST_ASSERT_EQUAL(Verdict::RejectDailyLimit, s.check(Source::Timer, 2, 9 * H, 0).verdict);
  // 日付が変われば受け付ける
  TEST_ASSERT_TRUE(s.check(Source::Timer, 2, 30 * H, 1).allowed());
  s.record(30 * H, 1);
  TEST_ASSERT_EQUAL_UINT8(1, s.feedsOn(1));
}

void test_override_ignores_limits() {
  Safety s;
  s.record(0, 0);
  s.record(1, 0);
  s.record(2, 0);
  TEST_ASSERT_TRUE(s.check(Source::Override, 2, 3, 0).allowed());
}

void test_invalid_amount_rejected_even_for_override() {
  Safety s;
  TEST_ASSERT_EQUAL(Verdict::RejectInvalidAmount, s.check(Source::Override, 0, 0, 0).verdict);
  TEST_ASSERT_EQUAL(Verdict::RejectInvalidAmount, s.check(Source::Override, 25, 0, 0).verdict);
  TEST_ASSERT_TRUE(s.check(Source::Override, 24, 0, 0).allowed());
}

void test_reset_clears_history() {
  Safety s;
  s.record(0, 0);
  s.reset();
  TEST_ASSERT_TRUE(s.check(Source::Button, 2, 1, 0).allowed());
  TEST_ASSERT_FALSE(s.hasLastFeed());
}

// --- RotorPlan ---

void test_rotor_full_revolution_is_exact() {
  RotorPlan r(4076, 8);
  TEST_ASSERT_EQUAL_INT32(0, r.positionOf(0));
  TEST_ASSERT_EQUAL_INT32(4076, r.positionOf(8));
}

void test_rotor_compartments_are_rounded_without_drift() {
  RotorPlan r(4076, 8);  // 1区画 = 509.5 ステップ
  TEST_ASSERT_EQUAL_INT32(510, r.positionOf(1));   // 509.5 → 510
  TEST_ASSERT_EQUAL_INT32(1019, r.positionOf(2));  // 1019.0
  TEST_ASSERT_EQUAL_INT32(2038, r.positionOf(4));  // 半周ちょうど
  // 各区画の移動量は 509 か 510 のどちらか
  for (uint8_t i = 0; i < 8; i++) {
    int32_t d = r.positionOf(i + 1) - r.positionOf(i);
    TEST_ASSERT_TRUE(d == 509 || d == 510);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_first_feed_allowed);
  RUN_TEST(test_min_interval_rejects_and_reports_retry_after);
  RUN_TEST(test_daily_limit);
  RUN_TEST(test_override_ignores_limits);
  RUN_TEST(test_invalid_amount_rejected_even_for_override);
  RUN_TEST(test_reset_clears_history);
  RUN_TEST(test_rotor_full_revolution_is_exact);
  RUN_TEST(test_rotor_compartments_are_rounded_without_drift);
  return UNITY_END();
}
