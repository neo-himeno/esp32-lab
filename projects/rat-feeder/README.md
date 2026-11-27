# rat-feeder 🐀

ファンシーラット用の自動給餌器です。

- 要件: [docs/feeder/requirements.md](../../docs/feeder/requirements.md)
- 設計: [docs/feeder/design.md](../../docs/feeder/design.md)
- 開発環境の構築（Windows 11）: [docs/feeder/setup-windows.md](../../docs/feeder/setup-windows.md)

## 進捗

| Phase | 内容 | 状態 |
|---|---|---|
| 1 | モーターとボタンで給餌、安全機能 | ✅ ファーム実装済み（実機での確認待ち） |
| 2 | Web 画面・タイマー・ログ（MQTT） | 未着手 |
| 3 | 外出先からの操作・Discord 通知 | 未着手 |
| 4 | ESP32-CAM で見守り | 未着手 |

## Phase 1 の配線

| ESP32 | 接続先 |
|---|---|
| GPIO 32 / 33 / 25 / 26 | ULN2003 の IN1 / IN2 / IN3 / IN4 |
| GPIO 4 | 押しボタン（反対側は GND） |
| GPIO 23 | 1kΩ → PN2222 のベース（エミッタ → GND、コレクタ → ブザー(−)、ブザー(+) → 5V） |
| 5V (VIN) | ULN2003 (+) |
| GND | ULN2003 (−)、ボタン、PN2222 のエミッタ |

> ブザーとボタンがなくてもモーターは動きます。シリアルモニタからコマンドで操作できます。

## 使い方

| 操作 | 動作 |
|---|---|
| ボタン短押し | 給餌（既定 2 区画）。安全チェックで止められたら「ピーー」 |
| ボタン 5 秒長押し | 安全チェックを無視して給餌（「ピピピッ」） |
| 基板の LED | 2秒ごとに一瞬光る = 待機中 / 速く点滅 = 給餌中 |

### シリアルコマンド（115200bps）

```
feed [n]     n 区画ぶん給餌（安全チェックあり）
force [n]    安全チェックを無視して給餌
status       状態を表示
jog <steps>  モーターを指定ステップ回す（校正用）
zero         今の位置を区画 0 にする
reset        給餌履歴をリセット（テスト用）
```

### 実機での確認手順（Phase 1）

1. 書き込んだらシリアルモニタを開く（`[boot] rat-feeder fw=0.1.0` が出る）
2. `jog 4076` → ちょうど1周して元の位置に戻るか確認する。ずれる場合は `config.h` の `STEPS_PER_REV` を調整する
3. `force 8` を何回か繰り返す → 円盤が毎回同じ位置で止まる（ズレが溜まらない）ことを確認する
4. `feed` → `feed` と続けて実行 → 2回目は `reason=min_interval` で拒否される
5. ボタンの短押しと長押しを試す

## 開発

```sh
cd projects/rat-feeder/firmware
pio run                 # ビルド
pio run -t upload       # 書き込み（USB）
pio device monitor      # シリアルモニタ
pio test -e native      # ロジックのテスト（PC 上で実行）
```
