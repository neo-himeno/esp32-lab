// ラット自動給餌器
//   Phase 1: ボタン給餌、安全機能、シリアルコマンド
//   Phase 2: Wi-Fi・NTP・タイマー・NVS 保存・MQTT（Web 画面から操作）・Discord 通知・OTA
// 設計: docs/feeder/design.md

#include <Arduino.h>

#include "app.h"

void setup() { app::setup(); }

void loop() { app::loop(); }
