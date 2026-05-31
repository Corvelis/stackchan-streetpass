# Examples

この文書は `examples/` にある firmware の役割、ビルド方法、操作方法を説明します。

## `basic_device`

通常の ESP32 dev board 向けの最小 example です。

目的:

- ライブラリの最小組み込み例を示す。
- `StackChanStreetPass::begin()` と `update()` だけで BLE 処理が動くことを確認する。

ビルド:

```bash
cd examples/basic_device
pio run
```

## `stackchan_cores3_test`

Stack-chan/CoreS3 向けの動作確認 firmware です。

目的:

- Stack-chan/CoreS3 で StreetPass ライブラリを実機確認する。
- BLE 状態、保存件数、最新履歴、履歴一覧、プロフィールを画面で確認する。
- USB Serial で Python tools から profile / encounters を操作する。

ビルド:

```bash
cd examples/stackchan_cores3_test
pio run
```

アップロード:

```bash
pio device list
pio run -t upload --upload-port /dev/cu.usbmodem101
```

CoreS3 は USB Serial/JTAG として `/dev/cu.usbmodem...` のように見えることが多いです。

## `stackchan_core2_test`

M5Stack Core2 向けの動作確認 firmware です。

目的:

- Core2 を StreetPass 相手デバイスとして使う。
- Stack-chan/CoreS3 と Core2 の 2 台で実際のすれ違いを確認する。

ビルド:

```bash
cd examples/stackchan_core2_test
pio run
```

アップロード:

```bash
pio device list
pio run -t upload --upload-port /dev/cu.usbserial-xxxx
```

Core2 は `/dev/cu.usbserial-*`、`/dev/cu.SLAB_USBtoUART` などとして見えることがあります。

## Test UI

Core2 / CoreS3 examples は同じテスト UI を持ちます。

表示:

- `BLE`: BLE 初期化、scan、advertising、pause 状態。
- `Records`: 保存済み履歴数。
- `unread`: 未読履歴数。
- `unsynced`: 外部アプリ未同期の履歴数。
- `Exchange events`: この起動中に callback で受け取った回数。

画面:

- `Latest`: 最新のすれ違い履歴。
- `List`: 最新 3 件の履歴一覧。未読は `*` と緑で表示。
- `Profile`: 自分のプロフィール。

ボタン:

- `Mark Read`: 未読を既読にする。
- `List` / `Profile` / `Latest`: 表示画面を切り替える。

`PASSED` が表示されていれば、少なくとも 1 件のすれ違い履歴があります。`List` を見ると、どの相手とすれ違ったか確認できます。

## Two-device Test

1. Stack-chan/CoreS3 に `stackchan_cores3_test` を書き込む。
2. Core2 に `stackchan_core2_test` を書き込む。
3. Python tools でそれぞれ別の名前とメッセージを設定する。
4. 2 台を近くに置く。
5. 数 scan cycle 待つ。
6. 画面の `PASSED` または `List` を確認する。
7. Python の `get_encounters.py` でも履歴を確認する。

プロフィール設定例:

```bash
python3 tools/set_profile.py \
  --port /dev/cu.usbmodem101 \
  --name "Stack-chan CoreS3" \
  --message "Hello from Stack-chan"

python3 tools/set_profile.py \
  --port /dev/cu.usbserial-59740144721 \
  --name "Core2 StreetPass" \
  --message "Hello from Core2"
```

履歴確認例:

```bash
python3 tools/get_encounters.py --port /dev/cu.usbmodem101
python3 tools/get_encounters.py --port /dev/cu.usbserial-59740144721
```
