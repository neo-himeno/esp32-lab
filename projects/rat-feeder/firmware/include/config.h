#pragma once
// ピン配置と既定値（docs/feeder/design.md 2.2 / 3.3 / 4.4）

#include <stdint.h>

// --- ピン ---
// ステッピングモーター（ULN2003）
constexpr uint8_t PIN_STEPPER_IN1 = 32;
constexpr uint8_t PIN_STEPPER_IN2 = 33;
constexpr uint8_t PIN_STEPPER_IN3 = 25;
constexpr uint8_t PIN_STEPPER_IN4 = 26;
// 押しボタン（もう一方は GND。内部プルアップ）
constexpr uint8_t PIN_BUTTON = 4;
// アクティブブザー（PN2222 経由。HIGH で鳴る）
constexpr uint8_t PIN_BUZZER = 23;
// 基板上の LED
constexpr uint8_t PIN_STATUS_LED = 2;

// --- 給餌機構 ---
constexpr int32_t STEPS_PER_REV = 4076;      // 28BYJ-48 ハーフステップ（実機で調整する）
constexpr uint8_t COMPARTMENTS = 8;          // 円盤の区画数
constexpr uint8_t DEFAULT_PORTION = 2;       // ボタン1回で出す区画数
constexpr float STEPPER_MAX_SPEED = 500.0f;  // ステップ/秒
constexpr float STEPPER_ACCEL = 1000.0f;     // ステップ/秒^2
constexpr int32_t SHAKE_STEPS = 64;          // 各区画を送る前に少し戻す量（詰まり予防）

// --- ボタン ---
constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
constexpr uint32_t BUTTON_SHORT_MAX_MS = 1000;  // これより短く離したら短押し
constexpr uint32_t BUTTON_LONG_MS = 5000;       // 長押しで上限を解除して給餌

// --- シリアル ---
constexpr uint32_t SERIAL_BAUD = 115200;

// --- タイマー ---
constexpr uint16_t SCHEDULE_GRACE_MIN = 15;  // 予定時刻からこの分数以内なら追いつき実行

// --- ネットワーク ---
constexpr const char* NTP_SERVER1 = "ntp.nict.jp";
constexpr const char* NTP_SERVER2 = "pool.ntp.org";
constexpr const char* HOSTNAME = "rat-feeder";
constexpr uint32_t WIFI_RETRY_MS = 10000;
constexpr uint32_t MQTT_RETRY_MS = 5000;
constexpr uint32_t STATE_PUBLISH_MS = 5UL * 60 * 1000;  // 状態を定期的に送る間隔
constexpr uint16_t MQTT_BUFFER_SIZE = 6144;             // ログ 50 件の JSON が入る大きさ
constexpr uint8_t RECENT_COMMAND_IDS = 20;              // 二重実行を防ぐために覚えておくコマンド ID の数

// 秘密情報（secrets.h がなければ雛形でビルドだけは通す）
#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h がありません。secrets.example.h をコピーして作成してください（ダミー値でビルドします）"
#include "secrets.example.h"
#endif
