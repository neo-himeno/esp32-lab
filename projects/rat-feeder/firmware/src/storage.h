#pragma once
// NVS（フラッシュ）への保存。停電しても消えないもの:
//   給餌の安全状態（最終給餌時刻・当日の回数）、スケジュール、ログ、設定

#include <stdint.h>

#include "feed_log.h"
#include "safety.h"
#include "schedule.h"

struct DeviceSettings {
  uint8_t maxPerDay;
  uint16_t minIntervalMin;
  uint8_t defaultPortion;
  uint16_t gramsPerCompartmentX10;  // 1区画あたりのグラム数 ×10（校正値。0 = 未校正）
};

namespace storage {

void begin();

bool loadSafety(feeder::SafetyState& out);
void saveSafety(const feeder::SafetyState& s);

bool loadSchedule(feeder::ScheduleTable& out);
void saveSchedule(const feeder::ScheduleTable& t);

bool loadLog(feeder::FeedLog& out);
void saveLog(const feeder::FeedLog& log);

bool loadSettings(DeviceSettings& out);
void saveSettings(const DeviceSettings& s);

DeviceSettings defaultSettings();

void eraseAll();

}  // namespace storage
