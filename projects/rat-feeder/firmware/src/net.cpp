#include "net.h"

#include <ArduinoOTA.h>
#include <WiFi.h>
#include <time.h>

#include "clock.h"
#include "config.h"

namespace {

uint32_t lastWifiAttemptMs = 0;
bool wasConnected = false;
bool otaStarted = false;
bool otaRunning = false;

void startOta() {
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([] {
    otaRunning = true;
    Serial.println(F("[ota] start"));
  });
  ArduinoOTA.onEnd([] { Serial.println(F("[ota] done, rebooting")); });
  ArduinoOTA.onError([](ota_error_t e) {
    otaRunning = false;
    Serial.printf("[ota] error %u\n", e);
  });
  ArduinoOTA.begin();
  otaStarted = true;
  Serial.printf("[ota] ready: %s.local\n", HOSTNAME);
}

}  // namespace

namespace net {

void begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiAttemptMs = millis();
  // 時刻は UTC のまま扱い、日本時間への変換は clock.h で行う
  configTime(0, 0, NTP_SERVER1, NTP_SERVER2);
  Serial.printf("[wifi] connecting to %s\n", WIFI_SSID);
}

void update(uint32_t nowMs, bool otaAllowed) {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    Serial.printf("[wifi] connected ip=%s rssi=%d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    if (!otaStarted) startOta();
  } else if (!connected && wasConnected) {
    Serial.println(F("[wifi] disconnected"));
  }
  wasConnected = connected;

  if (!connected && nowMs - lastWifiAttemptMs >= WIFI_RETRY_MS) {
    lastWifiAttemptMs = nowMs;
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }

  if (connected && otaStarted && (otaAllowed || otaRunning)) ArduinoOTA.handle();
}

bool wifiConnected() { return WiFi.status() == WL_CONNECTED; }

uint32_t epochNow() {
  const time_t t = time(nullptr);
  return feeder::isTimeValid(static_cast<uint32_t>(t)) ? static_cast<uint32_t>(t) : 0;
}

bool timeSynced() { return epochNow() != 0; }

bool otaInProgress() { return otaRunning; }

}  // namespace net
