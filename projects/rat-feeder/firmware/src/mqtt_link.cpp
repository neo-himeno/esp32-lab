#include "mqtt_link.h"

#include <PubSubClient.h>
#include <WiFiClientSecure.h>

#include "certs.h"
#include "config.h"
#include "net.h"

namespace {

const String kBase = String("ratfeeder/v1/") + DEVICE_ID + "/";
const String kCmdPrefix = kBase + "cmd/";

WiFiClientSecure tls;
PubSubClient client(tls);

constexpr uint8_t kQueueSize = 4;
mqtt::Command queue[kQueueSize];
uint8_t qHead = 0;
uint8_t qCount = 0;

uint32_t lastAttemptMs = 0;
bool justConnected = false;
bool hasAttempted = false;

void onMessage(char* topic, uint8_t* payload, unsigned int len) {
  const String t(topic);
  if (!t.startsWith(kCmdPrefix)) return;
  if (qCount == kQueueSize) {
    Serial.println(F("[mqtt] command queue full, dropped"));
    return;
  }
  mqtt::Command& c = queue[(qHead + qCount) % kQueueSize];
  c.name = t.substring(kCmdPrefix.length());
  c.payload = String();
  c.payload.reserve(len);
  for (unsigned int i = 0; i < len; i++) c.payload += static_cast<char>(payload[i]);
  qCount++;
}

void connect() {
  Serial.printf("[mqtt] connecting to %s:%d\n", MQTT_HOST, MQTT_PORT);
  const String willTopic = kBase + "online";
  if (client.connect(DEVICE_ID, MQTT_USER, MQTT_PASSWORD, willTopic.c_str(), 1, true, "offline")) {
    client.subscribe((kCmdPrefix + "#").c_str(), 1);
    client.publish(willTopic.c_str(), "online", true);
    justConnected = true;
    Serial.println(F("[mqtt] connected"));
  } else {
    // -2: ネットワーク/TLS エラー（証明書・時刻・ホスト名）、5: 認証エラー（ユーザー名/パスワード）
    Serial.printf("[mqtt] connect failed state=%d\n", client.state());
  }
}

}  // namespace

namespace mqtt {

void begin() {
  tls.setCACert(kRootCaBundle);
  client.setServer(MQTT_HOST, MQTT_PORT);
  client.setBufferSize(MQTT_BUFFER_SIZE);
  client.setKeepAlive(30);
  client.setSocketTimeout(10);
  client.setCallback(onMessage);
}

void update(uint32_t nowMs, bool canBlock) {
  if (client.connected()) {
    client.loop();
    return;
  }
  // TLS の証明書検証に正しい時刻が必要なので、NTP の同期を待つ
  if (!canBlock || !net::wifiConnected() || !net::timeSynced()) return;
  if (hasAttempted && nowMs - lastAttemptMs < MQTT_RETRY_MS) return;
  hasAttempted = true;
  lastAttemptMs = nowMs;
  connect();
}

bool connected() { return client.connected(); }

bool takeJustConnected() {
  const bool j = justConnected;
  justConnected = false;
  return j;
}

bool take(Command& out) {
  if (qCount == 0) return false;
  out = queue[qHead];
  queue[qHead] = Command();
  qHead = (qHead + 1) % kQueueSize;
  qCount--;
  return true;
}

bool publish(const char* subtopic, const String& payload, bool retain) {
  if (!client.connected()) return false;
  const String topic = kBase + subtopic;
  return client.publish(topic.c_str(), reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length(),
                        retain);
}

}  // namespace mqtt
