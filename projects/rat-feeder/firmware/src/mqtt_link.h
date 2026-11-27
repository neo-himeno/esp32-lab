#pragma once
// HiveMQ Cloud への MQTT 接続（TLS）。
// トピック: ratfeeder/v1/{DEVICE_ID}/...（design.md 5.2）
// 受信したコマンドはキューに積み、take() で1件ずつ取り出して処理する。
// （PubSubClient は受信バッファと送信バッファが共通なので、コールバック内で返信しない）

#include <Arduino.h>

namespace mqtt {

struct Command {
  String name;     // "feed", "schedule", ... （cmd/ の後ろ）
  String payload;  // JSON
};

void begin();
// canBlock: TLS 接続は数秒かかるので、給餌中は再接続しない
void update(uint32_t nowMs, bool canBlock);

bool connected();
// 接続した直後に1回だけ true（状態の再送に使う）
bool takeJustConnected();
bool take(Command& out);

bool publish(const char* subtopic, const String& payload, bool retain = false);

}  // namespace mqtt
