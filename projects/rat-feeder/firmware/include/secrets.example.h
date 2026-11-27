#pragma once
// 秘密情報の雛形。
//   1. このファイルを同じフォルダに secrets.h という名前でコピーする
//   2. secrets.h に自分の値を書く（secrets.h は .gitignore 済みなので commit されない）
// ⚠️ リポジトリは public。secrets.h 以外のファイルに本物の値を書かないこと。

// --- Wi-Fi（2.4GHz のみ対応。5GHz の SSID には接続できない）---
#define WIFI_SSID "your-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// --- MQTT（HiveMQ Cloud の Overview に表示される Cluster URL）---
#define MQTT_HOST "xxxxxxxxxxxxxxxx.s1.eu.hivemq.cloud"
#define MQTT_PORT 8883
#define MQTT_USER "feeder-device"
#define MQTT_PASSWORD "your-mqtt-password"

// トピックの {deviceId}。Web 画面の設定と合わせる
#define DEVICE_ID "feeder-01"

// --- Discord Webhook（空文字なら通知しない）---
#define DISCORD_WEBHOOK_URL ""

// --- OTA（Wi-Fi 経由の書き込み）のパスワード ---
#define OTA_PASSWORD "change-me"
