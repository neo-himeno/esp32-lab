# esp32-lab

ELEGOO ESP-32 スターターキットで色々作るためのモノレポ。

## 構成

```
projects/   # 1作品 = 1フォルダ（例: 01-blink/）
lib/        # 作品間で共有するライブラリ（WiFi, OLED表示, ピン定義など）
docs/       # 要件定義・設計・部品メモ
```

## 開発の流れ

- コードの作成・ビルド確認: クラウド（Claude Code）でも可
- ESP32 への書き込み: USB 接続した PC から（OTA 対応後は Wi-Fi 経由も可）
