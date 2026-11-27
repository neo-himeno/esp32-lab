# 開発環境の構築（Windows 11）

ESP32 にファームを書き込むための手順です。最初に一度だけ行います。

## 1. 必要なソフトを入れる

1. **Git**: https://git-scm.com/download/win からインストールする（設定は既定のままで OK）
2. **VS Code**: https://code.visualstudio.com/ からインストールする
3. **PlatformIO IDE**: VS Code の拡張機能で「PlatformIO IDE」を検索してインストールする
   - 初回はセットアップに数分かかる。終わったら VS Code を再起動する

## 2. ESP32 を PC につなぐ

1. ESP32 を **データ通信に対応した** USB-C ケーブルでつなぐ
   - ⚠️ 充電専用のケーブルでは認識されない。認識されないときは、まずケーブルを疑う
2. スタートボタンを右クリック → **デバイスマネージャー** →「ポート (COM と LPT)」を開く
3. `Silicon Labs CP210x USB to UART Bridge (COMx)` が表示されれば OK
   - 表示されない、または「不明なデバイス」になる場合は、ドライバを入れる
     - Silicon Labs の「CP210x USB to UART Bridge VCP Drivers」をダウンロードする
     - 展開し、`silabser.inf` を右クリックして「インストール」を選ぶ
     - ESP32 を挿し直す

## 3. リポジトリを取得する

PowerShell で次を実行する。

```powershell
cd ~\Documents
git clone https://github.com/neo-himeno/esp32-lab.git
```

VS Code で **ファイル → フォルダーを開く** から `esp32-lab\projects\rat-feeder\firmware` を開く。
（`platformio.ini` があるフォルダを開くと、PlatformIO がプロジェクトとして認識する）

## 4. ビルドと書き込み

VS Code の下部ステータスバーのアイコン、または PlatformIO のサイドバーから操作する。

| 操作 | ステータスバーのアイコン | 内容 |
|---|---|---|
| Build | ✓ | コンパイル（初回はツールのダウンロードで数分かかる） |
| Upload | → | ESP32 へ書き込み |
| Serial Monitor | 🔌 | ESP32 のログを表示、コマンドを入力 |

- 書き込みが `Connecting....____` で止まる場合は、ESP32 の **BOOT ボタンを押しっぱなし**にして、`Connecting` が終わったら離す
- シリアルモニタで `[boot] rat-feeder fw=...` が表示されれば成功
- シリアルモニタで `status` と入力して Enter → 状態が表示される

## 5. 以降の開発の流れ

```
クラウド（Claude Code）でコードを書く → GitHub に push
              ↓
自宅の PC で git pull → Upload → 実機で確認
```

PowerShell で `cd ~\Documents\esp32-lab; git pull` を実行するか、VS Code の「ソース管理」から Pull する。

> Phase 2 以降は OTA（Wi-Fi 経由の書き込み）に対応するので、USB ケーブルなしで書き込めるようになる予定。
