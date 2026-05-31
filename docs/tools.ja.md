# Python Tools

`tools/` には、StreetPass JSON API を USB Serial 経由で試すための Python サンプルがあります。

これらは「外部アプリや開発用 CLI がどうやって本体と同期・設定するか」の最小例です。すべて line-based JSON、つまり JSON 文字列 + 改行を送受信します。

## Requirements

- Python 3
- pyserial

PlatformIO の仮想環境を使う場合:

```bash
python3 tools/get_profile.py --port /dev/cu.xxxxx
```

通常の Python を使う場合:

```bash
python3 -m pip install pyserial
python3 tools/get_profile.py --port /dev/cu.xxxxx
```

## Port

接続ポートは PlatformIO で確認できます。

```bash
pio device list
```

例:

- Stack-chan/CoreS3: `/dev/cu.usbmodem101`
- Core2: `/dev/cu.usbserial-59740144721`

環境によって名前は変わります。

## `set_profile.py`

デバイスの StreetPass プロフィールを変更します。

```bash
python3 tools/set_profile.py \
  --port /dev/cu.usbmodem101 \
  --name "Stack-chan CoreS3" \
  --message "Hello from Stack-chan"
```

送信する JSON command:

```json
{
  "type": "streetpass.profile.set",
  "enabled": true,
  "shareProfile": true,
  "name": "Stack-chan CoreS3",
  "message": "Hello from Stack-chan"
}
```

役割:

- 表示名を変更する。
- ひとことメッセージを変更する。
- `enabled` / `shareProfile` を切り替える。
- 変更があると本体側の `cardSeq` が増える。

オプション:

```bash
--enabled / --no-enabled
--share-profile / --no-share-profile
--baud 115200
```

## `get_profile.py`

現在の StreetPass プロフィールを取得します。

```bash
python3 tools/get_profile.py --port /dev/cu.usbmodem101
```

返り値の例:

```json
{
  "type": "streetpass.profile",
  "enabled": true,
  "shareProfile": true,
  "profileId": "ecce540d21409220ea5800a8a73dfbc0",
  "name": "Stack-chan CoreS3",
  "message": "Hello from Stack-chan",
  "cardSeq": 20
}
```

役割:

- 外部ツールが本体の現在プロフィールを確認する。
- `profileId` を確認する。
- `cardSeq` を確認する。

## `get_encounters.py`

保存済みのすれ違い履歴を取得します。

```bash
python3 tools/get_encounters.py --port /dev/cu.usbmodem101
```

返り値の例:

```json
{
  "type": "streetpass.encounters",
  "capacity": 30,
  "storedCount": 1,
  "unreadCount": 1,
  "unsyncedCount": 1,
  "records": [
    {
      "recordId": 90,
      "peerKey": "1f634ea97db824dcfc5c45687e5e234f",
      "peerName": "Core2 StreetPass",
      "peerMessage": "Hello from Core2",
      "cardSeq": 4,
      "unread": true,
      "synced": false,
      "seenCount": 5,
      "rssiMax": -41,
      "seenUnix": 0,
      "timeQuality": "unknown"
    }
  ]
}
```

役割:

- どのデバイスとすれ違ったかを取得する。
- 相手の名前とメッセージを取得する。
- 外部アプリ側で長期保存する。
- 保存後に firmware へ ACK するための `recordId` を取得する。

主な field:

- `peerKey`: 相手の stable ID。相手の名前が変わっても同じデバイスを追跡するために使う。
- `peerName`: 受け取った相手の表示名。
- `peerMessage`: 受け取った相手のメッセージ。
- `cardSeq`: 相手プロフィールの版番号。
- `seenCount`: 同じ履歴へ merge された検出回数。
- `rssiMax`: 観測できた最大 RSSI。`-127` は RSSI 不明として扱う。
- `unread`: firmware/UI 上の未読状態。
- `synced`: 外部アプリへ保存済みかどうか。

## Notes

Python tools はデバッグログ行を無視し、JSON response だけを拾うようにしています。
