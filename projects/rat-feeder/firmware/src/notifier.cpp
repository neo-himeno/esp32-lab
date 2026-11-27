#include "notifier.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include "certs.h"
#include "config.h"
#include "net.h"

namespace {

constexpr uint8_t kQueueSize = 8;
constexpr uint32_t kRetryMs = 30000;
constexpr uint8_t kMaxAttempts = 5;

String queue[kQueueSize];
uint8_t head = 0;
uint8_t count = 0;
uint8_t attempts = 0;
uint32_t nextTryMs = 0;
bool enabled = false;

bool send(const String& message) {
  WiFiClientSecure client;
  client.setCACert(kRootCaBundle);
  HTTPClient http;
  http.setTimeout(5000);
  if (!http.begin(client, DISCORD_WEBHOOK_URL)) return false;
  http.addHeader("Content-Type", "application/json");

  JsonDocument doc;
  doc["content"] = message;
  String body;
  serializeJson(doc, body);

  const int code = http.POST(body);
  http.end();
  if (code >= 200 && code < 300) return true;
  Serial.printf("[notify] failed http=%d\n", code);
  // 4xx（URL の間違いなど）は再送しても成功しないので捨てる
  if (code >= 400 && code < 500 && code != 429) attempts = kMaxAttempts;
  return false;
}

}  // namespace

namespace notifier {

void begin() {
  enabled = strlen(DISCORD_WEBHOOK_URL) > 0;
  Serial.printf("[notify] discord webhook %s\n", enabled ? "enabled" : "disabled");
}

void post(const String& message) {
  Serial.printf("[notify] %s\n", message.c_str());
  if (!enabled) return;
  if (count == kQueueSize) {
    // いっぱいなら一番古いものを捨てる
    head = (head + 1) % kQueueSize;
    count--;
  }
  queue[(head + count) % kQueueSize] = message;
  count++;
}

void update(bool canSend) {
  if (!enabled || count == 0 || !canSend) return;
  // TLS の証明書検証に正しい時刻が必要
  if (!net::wifiConnected() || !net::timeSynced()) return;
  if (static_cast<int32_t>(millis() - nextTryMs) < 0) return;

  if (send(queue[head]) || ++attempts >= kMaxAttempts) {
    queue[head] = String();
    head = (head + 1) % kQueueSize;
    count--;
    attempts = 0;
    nextTryMs = millis() + 1000;  // Discord のレート制限に配慮して1秒空ける
  } else {
    nextTryMs = millis() + kRetryMs;
  }
}

}  // namespace notifier
