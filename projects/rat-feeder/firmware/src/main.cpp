// ラット自動給餌器 Phase 1
//   - 本体ボタン: 短押しで給餌 / 5秒長押しで上限を無視して給餌
//   - 安全機能: 1日の上限回数・最短間隔（lib/feeder_core/safety）
//   - シリアルモニタ（115200bps）からもコマンドで操作できる。help で一覧を表示
//
// Phase 1 では時計（NTP）がないため、時刻は「起動からの経過時間」で扱う。
// 再起動すると給餌履歴はリセットされる（Phase 2 で NTP と NVS 保存に置き換える）。

#include <Arduino.h>
#include <esp_timer.h>

#include "config.h"
#include "feeder.h"
#include "panel.h"
#include "safety.h"

using feeder::Decision;
using feeder::Safety;
using feeder::Source;

namespace {

Feeder gFeeder;
Safety gSafety;
Button gButton(PIN_BUTTON);
Buzzer gBuzzer(PIN_BUZZER);
StatusLed gLed(PIN_STATUS_LED);

constexpr const char* kVersion = "0.1.0";

// --- 時刻（Phase 1: 起動からの経過時間） ---
uint32_t nowSec() { return static_cast<uint32_t>(esp_timer_get_time() / 1000000LL); }
uint32_t today() { return nowSec() / 86400; }

// --- 給餌要求は必ずここを通す ---
void requestFeed(Source src, uint8_t compartments) {
  if (gFeeder.busy()) {
    Serial.printf("[feed] rejected source=%s reason=busy\n", feeder::sourceName(src));
    gBuzzer.play(Buzzer::kRejected);
    return;
  }

  const Decision d = gSafety.check(src, compartments, nowSec(), today());
  if (!d.allowed()) {
    Serial.printf("[feed] rejected source=%s reason=%s", feeder::sourceName(src),
                  feeder::verdictName(d.verdict));
    if (d.retryAfterSec) Serial.printf(" retry_after=%lus", static_cast<unsigned long>(d.retryAfterSec));
    Serial.println();
    gBuzzer.play(Buzzer::kRejected);
    return;
  }

  // 開始時点で記録する（動作中の連打や二重要求を確実に止めるため）
  gSafety.record(nowSec(), today());
  gFeeder.start(compartments);
  gLed.setMode(StatusLed::Mode::Busy);
  gBuzzer.play(src == Source::Override ? Buzzer::kOverride : Buzzer::kAccepted);
  Serial.printf("[feed] start source=%s compartments=%u today=%u/%u\n", feeder::sourceName(src),
                compartments, gSafety.feedsOn(today()), gSafety.config().maxPerDay);
}

// --- シリアルコマンド ---
void printHelp() {
  Serial.println(F("commands:"));
  Serial.println(F("  feed [n]    n 区画ぶん給餌（安全チェックあり。既定は DEFAULT_PORTION）"));
  Serial.println(F("  force [n]   安全チェックを無視して給餌（ボタン長押しと同じ）"));
  Serial.println(F("  status      状態を表示"));
  Serial.println(F("  jog <steps> モーターを指定ステップ回す（校正用。負の値で逆回転）"));
  Serial.println(F("  zero        今の位置を区画 0 にする（円盤の位置合わせ後に実行）"));
  Serial.println(F("  reset       給餌履歴をリセット（テスト用）"));
}

void printStatus() {
  const uint32_t t = nowSec();
  Serial.printf("[status] fw=%s uptime=%lus busy=%d index=%u/%u today=%u/%u", kVersion,
                static_cast<unsigned long>(t), gFeeder.busy(), gFeeder.compartmentIndex(), COMPARTMENTS,
                gSafety.feedsOn(today()), gSafety.config().maxPerDay);
  if (gSafety.hasLastFeed()) {
    Serial.printf(" last_feed=%lus_ago", static_cast<unsigned long>(t - gSafety.lastFeedSec()));
  }
  Serial.println();
}

uint8_t parseCompartments(const String& arg) {
  if (arg.length() == 0) return DEFAULT_PORTION;
  const long n = arg.toInt();
  return (n > 0 && n <= 255) ? static_cast<uint8_t>(n) : 0;  // 0 は safety で拒否される
}

void handleCommand(String line) {
  line.trim();
  if (line.length() == 0) return;
  const int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? String() : line.substring(sp + 1);
  cmd.toLowerCase();
  arg.trim();

  if (cmd == "feed") {
    requestFeed(Source::Serial, parseCompartments(arg));
  } else if (cmd == "force") {
    requestFeed(Source::Override, parseCompartments(arg));
  } else if (cmd == "status") {
    printStatus();
  } else if (cmd == "jog") {
    const long steps = arg.toInt();
    if (steps == 0 || steps > STEPS_PER_REV || steps < -STEPS_PER_REV) {
      Serial.println(F("[jog] usage: jog <steps>  (-4076..4076, 0 以外)"));
    } else if (!gFeeder.jog(steps)) {
      Serial.println(F("[jog] busy"));
    } else {
      Serial.printf("[jog] %ld steps\n", steps);
    }
  } else if (cmd == "zero") {
    gFeeder.zeroHere();
    Serial.println(F("[zero] current position = compartment 0"));
  } else if (cmd == "reset") {
    gSafety.reset();
    Serial.println(F("[reset] feed history cleared"));
  } else {
    printHelp();
  }
}

void pollSerial() {
  static String buf;
  while (Serial.available()) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      handleCommand(buf);
      buf = "";
    } else if (buf.length() < 64) {
      buf += c;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(SERIAL_BAUD);
  gFeeder.begin();
  gButton.begin();
  gBuzzer.begin();
  gLed.begin();

  Serial.printf("\n[boot] rat-feeder fw=%s\n", kVersion);
  printHelp();
  gBuzzer.play(Buzzer::kAccepted);
}

void loop() {
  const uint32_t ms = millis();

  switch (gButton.update(ms)) {
    case Button::Event::ShortPress:
      requestFeed(Source::Button, DEFAULT_PORTION);
      break;
    case Button::Event::LongHold:
      requestFeed(Source::Override, DEFAULT_PORTION);
      break;
    case Button::Event::None:
      break;
  }

  pollSerial();
  gFeeder.update();

  if (gFeeder.takeFinished()) {
    gLed.setMode(StatusLed::Mode::Idle);
    gBuzzer.play(Buzzer::kDone);
    Serial.println(F("[feed] done"));
  }
  if (!gFeeder.busy()) gLed.setMode(StatusLed::Mode::Idle);

  gBuzzer.update(ms);
  gLed.update(ms);
}
