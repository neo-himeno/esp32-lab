#include "app.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "clock.h"
#include "config.h"
#include "feed_log.h"
#include "feeder.h"
#include "mqtt_link.h"
#include "net.h"
#include "notifier.h"
#include "panel.h"
#include "safety.h"
#include "schedule.h"
#include "storage.h"

using namespace feeder;

namespace {

constexpr const char* kVersion = "0.2.0";
constexpr uint8_t kMaxPortions = 24;  // 1回あたりの最大区画数（8区画 × 3回転）

// ---------------- 状態 ----------------

Feeder gFeeder;
Safety gSafety;
Button gButton(PIN_BUTTON);
Buzzer gBuzzer(PIN_BUZZER);
StatusLed gLed(PIN_STATUS_LED);

DeviceSettings gSettings;
ScheduleTable gSchedule;
FeedLog gLog;

bool gScheduleNeedsInit = false;  // 初回起動: 時刻が合ったら、過ぎた枠を処理済みにする
bool gBootNotified = false;
bool gHasUnsyncedFeed = false;    // 時刻が合う前に給餌した（長押し）
uint32_t gUnsyncedFeedUptime = 0;
uint32_t gLastStatePublishMs = 0;
uint32_t gLastScheduleTickMs = 0;

// 実行中の給餌
struct ActiveFeed {
  Source source;
  uint8_t portions;
  String cmdId;
  int8_t scheduleIndex;  // タイマー以外は -1
};
ActiveFeed gActive{Source::Button, 0, String(), -1};

String gRecentIds[RECENT_COMMAND_IDS];
uint8_t gRecentHead = 0;

// ---------------- ユーティリティ ----------------

uint32_t uptimeSec() { return static_cast<uint32_t>(esp_timer_get_time() / 1000000LL); }

String hhmm(uint8_t h, uint8_t m) {
  char buf[6];
  snprintf(buf, sizeof(buf), "%02u:%02u", h, m);
  return String(buf);
}

String hhmmOfEpoch(uint32_t epoch) {
  const LocalTime lt = toLocal(epoch);
  return hhmm(lt.minuteOfDay / 60, lt.minuteOfDay % 60);
}

const char* sourceLabelJa(Source s) {
  switch (s) {
    case Source::Button: return "ボタン";
    case Source::Override: return "ボタン長押し";
    case Source::Timer: return "タイマー";
    case Source::Remote: return "リモート";
    case Source::Serial: return "シリアル";
  }
  return "?";
}

String reasonJa(FeedReason r, uint32_t retryAfterSec) {
  switch (r) {
    case FeedReason::DailyLimit: return "今日の上限回数に達しています";
    case FeedReason::MinInterval:
      return String("前回の給餌から時間が経っていません（あと") + ((retryAfterSec + 59) / 60) + "分）";
    case FeedReason::InvalidAmount: return "量の指定が正しくありません";
    case FeedReason::Busy: return "給餌中です";
    case FeedReason::TimeNotSynced: return "時刻が未設定です";
    case FeedReason::Late: return "予定時刻から遅れて起動しました";
    case FeedReason::None: return "";
  }
  return "";
}

FeedReason reasonOf(Verdict v) {
  switch (v) {
    case Verdict::RejectDailyLimit: return FeedReason::DailyLimit;
    case Verdict::RejectMinInterval: return FeedReason::MinInterval;
    case Verdict::RejectInvalidAmount: return FeedReason::InvalidAmount;
    case Verdict::Allow: return FeedReason::None;
  }
  return FeedReason::None;
}

void applySettings() {
  SafetyConfig c;
  c.maxPerDay = gSettings.maxPerDay;
  c.minIntervalSec = static_cast<uint32_t>(gSettings.minIntervalMin) * 60;
  c.maxCompartmentsPerFeed = kMaxPortions;
  gSafety.setConfig(c);
}

bool seenRecently(const String& id) {
  if (id.length() == 0) return false;
  for (const String& r : gRecentIds) {
    if (r == id) return true;
  }
  gRecentIds[gRecentHead] = id;
  gRecentHead = (gRecentHead + 1) % RECENT_COMMAND_IDS;
  return false;
}

// ---------------- MQTT 送信 ----------------

void publishEvent(JsonDocument& doc) {
  String s;
  serializeJson(doc, s);
  mqtt::publish("event", s);
}

void publishFeedEvent(const char* result, Source src, uint8_t portions, const String& id,
                      FeedReason reason = FeedReason::None, uint32_t retryAfter = 0) {
  JsonDocument doc;
  doc["type"] = "feed";
  if (id.length()) doc["id"] = id;
  doc["ts"] = net::epochNow();
  doc["source"] = sourceName(src);
  doc["result"] = result;
  doc["portions"] = portions;
  if (reason != FeedReason::None) doc["reason"] = reasonName(reason);
  if (retryAfter) doc["retryAfter"] = retryAfter;
  publishEvent(doc);
}

void publishCmdResult(const char* cmd, const String& id, bool ok, const char* error = nullptr) {
  JsonDocument doc;
  doc["type"] = "cmd";
  doc["cmd"] = cmd;
  if (id.length()) doc["id"] = id;
  doc["ok"] = ok;
  if (error) doc["error"] = error;
  publishEvent(doc);
}

void publishState() {
  const uint32_t now = net::epochNow();
  const LocalTime lt = toLocal(now);
  JsonDocument doc;
  doc["fw"] = kVersion;
  doc["time"] = now;
  doc["timeSynced"] = now != 0;
  doc["uptime"] = uptimeSec();
  doc["rssi"] = WiFi.RSSI();
  doc["busy"] = gFeeder.busy();
  doc["feedsToday"] = now ? gSafety.feedsOn(lt.day) : 0;
  doc["maxPerDay"] = gSettings.maxPerDay;
  doc["minIntervalMin"] = gSettings.minIntervalMin;
  doc["defaultPortion"] = gSettings.defaultPortion;
  doc["maxPortions"] = kMaxPortions;
  doc["gramsPerCompartment"] = gSettings.gramsPerCompartmentX10 / 10.0;
  if (gSafety.hasLastFeed()) {
    doc["lastFeed"] = gSafety.lastFeedSec();
    doc["nextAllowed"] = gSafety.lastFeedSec() + gSafety.config().minIntervalSec;
  }
  uint32_t next = 0;
  if (now && Scheduler::nextRun(gSchedule, now, next)) doc["nextFeed"] = next;
  JsonArray arr = doc["schedules"].to<JsonArray>();
  for (uint8_t i = 0; i < gSchedule.count; i++) {
    const ScheduleEntry& e = gSchedule.entries[i];
    JsonObject o = arr.add<JsonObject>();
    o["at"] = hhmm(e.hour, e.minute);
    o["portions"] = e.portions;
    o["enabled"] = e.enabled;
  }
  String s;
  serializeJson(doc, s);
  mqtt::publish("state", s, true);
  gLastStatePublishMs = millis();
}

void publishLog(const String& id, uint8_t limit) {
  JsonDocument doc;
  if (id.length()) doc["id"] = id;
  JsonArray arr = doc["entries"].to<JsonArray>();
  const uint8_t n = min(limit, gLog.size());
  for (uint8_t i = 0; i < n; i++) {
    const LogEntry& e = gLog.newest(i);
    JsonObject o = arr.add<JsonObject>();
    o["ts"] = e.ts;
    o["source"] = sourceName(static_cast<Source>(e.source));
    o["portions"] = e.portions;
    o["result"] = resultName(static_cast<FeedResult>(e.result));
    if (e.reason) o["reason"] = reasonName(static_cast<FeedReason>(e.reason));
  }
  String s;
  serializeJson(doc, s);
  mqtt::publish("log", s);
}

// ---------------- ログ ----------------

void addLog(Source src, uint8_t portions, FeedResult result, FeedReason reason) {
  gLog.push({net::epochNow(), static_cast<uint8_t>(src), portions, static_cast<uint8_t>(result),
             static_cast<uint8_t>(reason)});
  storage::saveLog(gLog);
  Serial.printf("[log] source=%s portions=%u result=%s reason=%s\n", sourceName(src), portions,
                resultName(result), reasonName(reason));
}

// ---------------- 給餌 ----------------

void reject(Source src, uint8_t portions, const String& id, FeedReason reason, uint32_t retryAfter = 0) {
  gBuzzer.play(Buzzer::kRejected);
  addLog(src, portions, FeedResult::Rejected, reason);
  publishFeedEvent("rejected", src, portions, id, reason, retryAfter);
  // 本体ボタンの拒否は目の前で分かるので通知しない
  if (src == Source::Timer || src == Source::Remote) {
    notifier::post(String("🚫 給餌しませんでした（") + sourceLabelJa(src) + "）: " + reasonJa(reason, retryAfter));
  }
}

// 戻り値: 給餌を開始したら true
bool requestFeed(Source src, uint8_t portions, const String& id = String(), int8_t scheduleIndex = -1) {
  if (gFeeder.busy()) {
    reject(src, portions, id, FeedReason::Busy);
    return false;
  }

  const uint32_t now = net::epochNow();
  if (now == 0 && src != Source::Override) {
    // 時刻が分からないと上限回数・最短間隔を判定できない。長押し（人がいる）だけ許可する
    if (src == Source::Button || src == Source::Serial) {
      Serial.println(F("[feed] 時刻が未同期です。ボタン長押し（または force）なら給餌できます"));
    }
    reject(src, portions, id, FeedReason::TimeNotSynced);
    return false;
  }

  const uint32_t day = toLocal(now).day;
  const Decision d = gSafety.check(src, portions, now, day);
  if (!d.allowed()) {
    reject(src, portions, id, reasonOf(d.verdict), d.retryAfterSec);
    return false;
  }

  if (now) {
    gSafety.record(now, day);
    storage::saveSafety(gSafety.state());
  } else {
    gHasUnsyncedFeed = true;
    gUnsyncedFeedUptime = uptimeSec();
  }

  gFeeder.start(portions);
  gActive = {src, portions, id, scheduleIndex};
  gLed.setMode(StatusLed::Mode::Busy);
  gBuzzer.play(src == Source::Override ? Buzzer::kOverride : Buzzer::kAccepted);
  publishFeedEvent("accepted", src, portions, id);
  Serial.printf("[feed] start source=%s portions=%u\n", sourceName(src), portions);
  return true;
}

void onFeedFinished() {
  gLed.setMode(StatusLed::Mode::Idle);
  gBuzzer.play(Buzzer::kDone);
  addLog(gActive.source, gActive.portions, FeedResult::Ok, FeedReason::None);
  publishFeedEvent("ok", gActive.source, gActive.portions, gActive.cmdId);

  String msg = String("🍽 給餌しました（") + sourceLabelJa(gActive.source);
  if (gActive.scheduleIndex >= 0) {
    const ScheduleEntry& e = gSchedule.entries[gActive.scheduleIndex];
    msg += " " + hhmm(e.hour, e.minute);
  }
  msg += String("・") + gActive.portions + "区画";
  if (gSettings.gramsPerCompartmentX10) {
    msg += String("・約") + String(gActive.portions * gSettings.gramsPerCompartmentX10 / 10.0, 1) + "g";
  }
  const uint32_t now = net::epochNow();
  if (now) msg += String("・今日") + gSafety.feedsOn(toLocal(now).day) + "回目";
  msg += "）";
  notifier::post(msg);
  publishState();
}

// ---------------- タイマー ----------------

void tickSchedule() {
  const uint32_t now = net::epochNow();
  if (!now) return;
  const LocalTime lt = toLocal(now);

  if (gScheduleNeedsInit) {
    Scheduler::markPassed(gSchedule, lt);
    storage::saveSchedule(gSchedule);
    gScheduleNeedsInit = false;
  }
  if (gFeeder.busy()) return;  // 給餌中なら次の判定まで待つ

  const DueSlot due = Scheduler::findDue(gSchedule, lt, SCHEDULE_GRACE_MIN);
  if (due.action == SlotAction::None) return;

  const ScheduleEntry& e = gSchedule.entries[due.index];
  Scheduler::markHandled(gSchedule, due.index, lt.day);
  storage::saveSchedule(gSchedule);

  if (due.action == SlotAction::Run) {
    Serial.printf("[timer] %s\n", hhmm(e.hour, e.minute).c_str());
    requestFeed(Source::Timer, e.portions, String(), static_cast<int8_t>(due.index));
  } else {
    addLog(Source::Timer, e.portions, FeedResult::Skipped, FeedReason::Late);
    publishFeedEvent("skipped", Source::Timer, e.portions, String(), FeedReason::Late);
    notifier::post(String("⏭ ") + hhmm(e.hour, e.minute) + " の給餌をスキップしました（" +
                   reasonJa(FeedReason::Late, 0) + "）");
  }
}

// 時刻が合ったときに1回だけ行う処理
void onTimeSynced() {
  const uint32_t now = net::epochNow();
  if (gHasUnsyncedFeed) {
    // 時刻が合う前の給餌を、さかのぼって記録する（直後のタイマー給餌を最短間隔で止めるため）
    const uint32_t ago = uptimeSec() - gUnsyncedFeedUptime;
    const uint32_t at = now - ago;
    gSafety.record(at, toLocal(at).day);
    storage::saveSafety(gSafety.state());
    gHasUnsyncedFeed = false;
  }
  if (!gBootNotified) {
    gBootNotified = true;
    notifier::post(String("🔌 給餌器が起動しました（") + hhmmOfEpoch(now) + "・fw " + kVersion + "）");
  }
}

// ---------------- MQTT コマンド ----------------

bool parseHhmm(const char* s, uint8_t& h, uint8_t& m) {
  if (!s) return false;
  unsigned hh, mm;
  if (sscanf(s, "%u:%u", &hh, &mm) != 2 || hh > 23 || mm > 59) return false;
  h = hh;
  m = mm;
  return true;
}

void handleCommand(const mqtt::Command& c) {
  JsonDocument doc;
  if (deserializeJson(doc, c.payload)) {
    Serial.printf("[cmd] invalid json on %s\n", c.name.c_str());
    return;
  }
  const String id = doc["id"] | "";
  if (seenRecently(id)) {
    Serial.printf("[cmd] duplicate id=%s ignored\n", id.c_str());
    return;
  }
  Serial.printf("[cmd] %s id=%s\n", c.name.c_str(), id.c_str());

  if (c.name == "feed") {
    const int portions = doc["portions"] | static_cast<int>(gSettings.defaultPortion);
    requestFeed(Source::Remote, portions > 0 && portions <= 255 ? portions : 0, id);

  } else if (c.name == "schedule") {
    JsonArray arr = doc["schedules"].as<JsonArray>();
    if (arr.isNull() || arr.size() > kMaxSchedules) {
      publishCmdResult("schedule", id, false, "invalid");
      return;
    }
    ScheduleTable t{};
    for (JsonObject o : arr) {
      ScheduleEntry& e = t.entries[t.count];
      const int portions = o["portions"] | 0;
      if (!parseHhmm(o["at"], e.hour, e.minute) || portions <= 0 || portions > kMaxPortions) {
        publishCmdResult("schedule", id, false, "invalid");
        return;
      }
      e.portions = portions;
      e.enabled = o["enabled"] | true;
      e.lastDay = kNeverRan;
      t.count++;
    }
    // 同じ時刻の枠が今日すでに処理済みなら、その記録を引き継ぐ（変更直後の二重給餌を防ぐ）
    for (uint8_t i = 0; i < t.count; i++) {
      for (uint8_t j = 0; j < gSchedule.count; j++) {
        if (t.entries[i].slot() == gSchedule.entries[j].slot()) t.entries[i].lastDay = gSchedule.entries[j].lastDay;
      }
    }
    const uint32_t now = net::epochNow();
    if (now) {
      Scheduler::markPassed(t, toLocal(now));
    } else {
      gScheduleNeedsInit = true;
    }
    gSchedule = t;
    storage::saveSchedule(gSchedule);
    publishCmdResult("schedule", id, true);
    publishState();

  } else if (c.name == "config") {
    DeviceSettings s = gSettings;
    if (doc["maxPerDay"].is<int>()) s.maxPerDay = doc["maxPerDay"].as<int>();
    if (doc["minIntervalMin"].is<int>()) s.minIntervalMin = doc["minIntervalMin"].as<int>();
    if (doc["defaultPortion"].is<int>()) s.defaultPortion = doc["defaultPortion"].as<int>();
    if (doc["gramsPerCompartment"].is<float>()) {
      s.gramsPerCompartmentX10 = static_cast<uint16_t>(doc["gramsPerCompartment"].as<float>() * 10 + 0.5f);
    }
    const bool ok = s.maxPerDay >= 1 && s.maxPerDay <= 6 && s.minIntervalMin >= 30 && s.minIntervalMin <= 720 &&
                    s.defaultPortion >= 1 && s.defaultPortion <= kMaxPortions && s.gramsPerCompartmentX10 <= 1000;
    if (!ok) {
      publishCmdResult("config", id, false, "out_of_range");
      return;
    }
    gSettings = s;
    applySettings();
    storage::saveSettings(gSettings);
    publishCmdResult("config", id, true);
    publishState();

  } else if (c.name == "log") {
    const int limit = doc["limit"] | static_cast<int>(FeedLog::kCapacity);
    publishLog(id, static_cast<uint8_t>(constrain(limit, 1, static_cast<int>(FeedLog::kCapacity))));

  } else if (c.name == "ping") {
    publishState();

  } else {
    publishCmdResult(c.name.c_str(), id, false, "unknown_command");
  }
}

// ---------------- シリアル ----------------

void printHelp() {
  Serial.println(F("commands:"));
  Serial.println(F("  feed [n]    n 区画ぶん給餌（安全チェックあり）"));
  Serial.println(F("  force [n]   安全チェックを無視して給餌（ボタン長押しと同じ）"));
  Serial.println(F("  status      状態を表示"));
  Serial.println(F("  sched       スケジュールを表示"));
  Serial.println(F("  log         給餌ログを表示"));
  Serial.println(F("  jog <steps> モーターを指定ステップ回す（校正用。負の値で逆回転）"));
  Serial.println(F("  zero        今の位置を区画 0 にする"));
  Serial.println(F("  reset       給餌の回数・間隔の記録をリセット（テスト用）"));
  Serial.println(F("  wipe        保存データをすべて消して再起動"));
}

void printStatus() {
  const uint32_t now = net::epochNow();
  Serial.printf("[status] fw=%s wifi=%d mqtt=%d time=%s busy=%d index=%u/%u", kVersion, net::wifiConnected(),
                mqtt::connected(), now ? hhmmOfEpoch(now).c_str() : "unsynced", gFeeder.busy(),
                gFeeder.compartmentIndex(), COMPARTMENTS);
  if (now) Serial.printf(" today=%u/%u", gSafety.feedsOn(toLocal(now).day), gSettings.maxPerDay);
  if (gSafety.hasLastFeed()) Serial.printf(" last=%lu", static_cast<unsigned long>(gSafety.lastFeedSec()));
  uint32_t next;
  if (now && Scheduler::nextRun(gSchedule, now, next)) Serial.printf(" next=%s", hhmmOfEpoch(next).c_str());
  Serial.println();
}

void printSchedule() {
  for (uint8_t i = 0; i < gSchedule.count; i++) {
    const ScheduleEntry& e = gSchedule.entries[i];
    Serial.printf("[sched] %u: %s portions=%u %s\n", i, hhmm(e.hour, e.minute).c_str(), e.portions,
                  e.enabled ? "on" : "off");
  }
}

void printLog() {
  for (uint8_t i = 0; i < gLog.size(); i++) {
    const LogEntry& e = gLog.newest(i);
    Serial.printf("[log] %lu %s portions=%u %s %s\n", static_cast<unsigned long>(e.ts),
                  sourceName(static_cast<Source>(e.source)), e.portions,
                  resultName(static_cast<FeedResult>(e.result)), reasonName(static_cast<FeedReason>(e.reason)));
  }
}

uint8_t parsePortions(const String& arg) {
  if (arg.length() == 0) return gSettings.defaultPortion;
  const long n = arg.toInt();
  return (n > 0 && n <= 255) ? static_cast<uint8_t>(n) : 0;
}

void handleSerialLine(String line) {
  line.trim();
  if (line.length() == 0) return;
  const int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? String() : line.substring(sp + 1);
  cmd.toLowerCase();
  arg.trim();

  if (cmd == "feed") {
    requestFeed(Source::Serial, parsePortions(arg));
  } else if (cmd == "force") {
    requestFeed(Source::Override, parsePortions(arg));
  } else if (cmd == "status") {
    printStatus();
  } else if (cmd == "sched") {
    printSchedule();
  } else if (cmd == "log") {
    printLog();
  } else if (cmd == "jog") {
    const long steps = arg.toInt();
    if (steps == 0 || steps > STEPS_PER_REV || steps < -STEPS_PER_REV) {
      Serial.println(F("[jog] usage: jog <steps>  (-4076..4076, 0 以外)"));
    } else if (!gFeeder.jog(steps)) {
      Serial.println(F("[jog] busy"));
    }
  } else if (cmd == "zero") {
    gFeeder.zeroHere();
    Serial.println(F("[zero] current position = compartment 0"));
  } else if (cmd == "reset") {
    gSafety.reset();
    storage::saveSafety(gSafety.state());
    Serial.println(F("[reset] feed history cleared"));
  } else if (cmd == "wipe") {
    storage::eraseAll();
    Serial.println(F("[wipe] erased, restarting"));
    delay(200);
    ESP.restart();
  } else {
    printHelp();
  }
}

void pollSerial() {
  static String buf;
  while (Serial.available()) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      handleSerialLine(buf);
      buf = "";
    } else if (buf.length() < 64) {
      buf += c;
    }
  }
}

}  // namespace

// ---------------- 公開関数 ----------------

namespace app {

void setup() {
  Serial.begin(SERIAL_BAUD);
  Serial.printf("\n[boot] rat-feeder fw=%s\n", kVersion);

  gFeeder.begin();
  gButton.begin();
  gBuzzer.begin();
  gLed.begin();

  storage::begin();
  if (!storage::loadSettings(gSettings)) gSettings = storage::defaultSettings();
  applySettings();

  SafetyState ss;
  if (storage::loadSafety(ss)) gSafety.restore(ss);

  if (!storage::loadSchedule(gSchedule) || !Scheduler::isValid(gSchedule, kMaxPortions)) {
    gSchedule = Scheduler::defaults();
    gScheduleNeedsInit = true;
  }
  if (!storage::loadLog(gLog)) gLog.clear();

  net::begin();
  mqtt::begin();
  notifier::begin();

  printHelp();
  gBuzzer.play(Buzzer::kAccepted);
}

void loop() {
  const uint32_t ms = millis();
  const bool idle = !gFeeder.busy();

  // OTA 中はモーターを動かさない
  if (net::otaInProgress()) {
    net::update(ms, true);
    return;
  }

  switch (gButton.update(ms)) {
    case Button::Event::ShortPress:
      requestFeed(Source::Button, gSettings.defaultPortion);
      break;
    case Button::Event::LongHold:
      requestFeed(Source::Override, gSettings.defaultPortion);
      break;
    case Button::Event::None:
      break;
  }

  pollSerial();
  gFeeder.update();
  if (gFeeder.takeFinished()) onFeedFinished();
  if (!gFeeder.busy()) gLed.setMode(StatusLed::Mode::Idle);

  // ネットワーク（ブロックしうる処理は給餌中に行わない）
  net::update(ms, idle);
  mqtt::update(ms, idle);

  static bool synced = false;
  if (!synced && net::timeSynced()) {
    synced = true;
    Serial.printf("[time] synced %s JST\n", hhmmOfEpoch(net::epochNow()).c_str());
    onTimeSynced();
  }

  if (mqtt::takeJustConnected()) publishState();
  mqtt::Command cmd;
  if (mqtt::take(cmd)) handleCommand(cmd);

  if (ms - gLastScheduleTickMs >= 1000) {
    gLastScheduleTickMs = ms;
    tickSchedule();
  }
  if (mqtt::connected() && ms - gLastStatePublishMs >= STATE_PUBLISH_MS) publishState();

  notifier::update(!gFeeder.busy());
  gBuzzer.update(ms);
  gLed.update(ms);
}

}  // namespace app
