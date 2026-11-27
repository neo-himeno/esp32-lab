#pragma once
// 給餌器全体のまとめ役。
// 給餌要求（ボタン・タイマー・リモート・シリアル）は必ず app 内の requestFeed() を通り、
// safety の判定 → feeder の駆動 → ログ・保存・MQTT・Discord 通知 の順に処理される。

namespace app {

void setup();
void loop();

}  // namespace app
