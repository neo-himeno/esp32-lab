#include "storage.h"

#include <Preferences.h>

#include "config.h"

namespace {

Preferences prefs;

// 構造体の形を変えたら上げる（古いデータを読み込まないように）
constexpr uint8_t kVersion = 1;

template <typename T>
struct Blob {
  uint8_t version;
  T data;
};

template <typename T>
bool load(const char* key, T& out) {
  Blob<T> b;
  if (prefs.getBytesLength(key) != sizeof(b)) return false;
  prefs.getBytes(key, &b, sizeof(b));
  if (b.version != kVersion) return false;
  out = b.data;
  return true;
}

template <typename T>
void save(const char* key, const T& data) {
  Blob<T> b{kVersion, data};
  prefs.putBytes(key, &b, sizeof(b));
}

}  // namespace

namespace storage {

void begin() { prefs.begin("feeder", false); }

bool loadSafety(feeder::SafetyState& out) { return load("safety", out); }
void saveSafety(const feeder::SafetyState& s) { save("safety", s); }

bool loadSchedule(feeder::ScheduleTable& out) { return load("sched", out); }
void saveSchedule(const feeder::ScheduleTable& t) { save("sched", t); }

bool loadLog(feeder::FeedLog& out) { return load("log", out); }
void saveLog(const feeder::FeedLog& log) { save("log", log); }

bool loadSettings(DeviceSettings& out) { return load("cfg", out); }
void saveSettings(const DeviceSettings& s) { save("cfg", s); }

DeviceSettings defaultSettings() { return {3, 120, DEFAULT_PORTION, 0}; }

void eraseAll() { prefs.clear(); }

}  // namespace storage
