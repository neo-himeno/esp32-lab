#pragma once
// Discord Webhook への通知。
// 送信は数百ms〜数秒ブロックするので、キューに積んでおき、給餌中でないときに1件ずつ送る。

#include <Arduino.h>

namespace notifier {

void begin();
void post(const String& message);
// canSend: 給餌中などで送信を後回しにしたいときは false
void update(bool canSend);

}  // namespace notifier
