# クラウド側の準備（HiveMQ・Discord・Web 画面）

Phase 2 のファームを動かす前に、一度だけ行います。**すべてスマホからできます。**

> ⚠️ このリポジトリは public です。パスワードや Webhook URL をチャット、Issue、commit に書かないでください。
> 書いてよいのは、自分の PC 上の `secrets.h`（git 管理外）と、Web 画面の「接続設定」（その端末のブラウザにだけ保存される）だけです。

## 1. HiveMQ Cloud（MQTT ブローカー）

1. https://console.hivemq.cloud/ でアカウントを作成する（無料プランの **Serverless**）
2. クラスタを作成する（リージョンはどこでも可）
3. クラスタの **Overview** で次の値を控える
   - **Cluster URL**（例: `abcd1234….s1.eu.hivemq.cloud`）→ `secrets.h` の `MQTT_HOST` と、Web 画面の「ホスト」に使う
   - Port は **8883**（給餌器用）と **8884**（Web 画面用、WebSocket）
4. **Access Management** → **Credentials** で、ユーザーを 2 つ作る

| ユーザー名 | 用途 | 権限 |
|---|---|---|
| `feeder-device` | 給餌器（`secrets.h`） | Publish and Subscribe |
| `owner-web` | Web 画面 | Publish and Subscribe |

パスワードは推測されにくい長いものにする（パスワード管理アプリでの生成がおすすめ）。

## 2. Discord Webhook（通知）

1. 通知を受け取りたいサーバーのチャンネルで、⚙️ **チャンネルの編集** → **連携サービス** → **ウェブフック** → **新しいウェブフック**
2. 名前を「給餌器」などにして **ウェブフック URL をコピー**
3. この URL を `secrets.h` の `DISCORD_WEBHOOK_URL` に貼る（URL が漏れると誰でもそのチャンネルに投稿できてしまう）

## 3. ファームの設定（自宅の PC）

1. `projects/rat-feeder/firmware/include/secrets.example.h` をコピーし、同じフォルダに `secrets.h` として保存する
2. `secrets.h` に、Wi-Fi・HiveMQ・Discord・OTA パスワードの値を書く
   - Wi-Fi は **2.4GHz** の SSID を使う（ESP32 は 5GHz に対応していない）
3. Upload する → シリアルモニタで次の順に表示されれば OK

```
[wifi] connected ip=192.168.x.x
[time] synced 21:05 JST
[mqtt] connected
[notify] 🔌 給餌器が起動しました（21:05・fw 0.2.0）
```

| 表示 | 原因 |
|---|---|
| `[wifi] connecting...` から進まない | SSID かパスワードの間違い、または 5GHz の SSID |
| `[mqtt] connect failed state=5` | MQTT のユーザー名かパスワードの間違い |
| `[mqtt] connect failed state=-2` | ホスト名の間違い、または TLS 証明書の問題（シリアルログを Claude に見せてください） |
| `[notify] failed http=404` | Webhook URL の間違い（ウェブフックが削除された） |

## 4. Web 画面（GitHub Pages）

### 初回だけ: Pages を有効にする

1. GitHub のリポジトリ画面 → **Settings** → **Pages**
2. **Source** を **GitHub Actions** にする
3. **Actions** タブで「Deploy web UI to GitHub Pages」を開き、**Run workflow** を押す（以降は push のたびに自動で公開される）

公開先: **https://neo-himeno.github.io/esp32-lab/**

### スマホでの設定

1. 上の URL を開く →「設定」タブの **接続設定** に入力する

| 項目 | 値 |
|---|---|
| ホスト | HiveMQ の Cluster URL |
| ポート | 8884 |
| ユーザー名 / パスワード | `owner-web` のもの |
| デバイス ID | `feeder-01`（`secrets.h` の `DEVICE_ID` と同じ） |
| TLS | オン |

2. 「保存して接続」→ 右上が **オンライン** になれば OK
3. Safari の共有ボタン →「**ホーム画面に追加**」で、アプリのように使える
