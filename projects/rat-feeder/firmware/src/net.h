#pragma once
// Wi-Fi 接続（自動再接続）、NTP による時刻合わせ、OTA

#include <stdint.h>

namespace net {

void begin();
// otaAllowed: 給餌中は OTA を受け付けない
void update(uint32_t nowMs, bool otaAllowed);

bool wifiConnected();
// 時刻が合っていれば UNIX 時刻、合っていなければ 0
uint32_t epochNow();
bool timeSynced();

// OTA で書き込み中か（モーターを止めておくため）
bool otaInProgress();

}  // namespace net
