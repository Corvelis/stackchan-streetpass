# Stack-chan StreetPass Protocol v1

この文書は Stack-chan StreetPass ライブラリの BLE / JSON API 仕様を説明します。

この仕様は、他の firmware が同じすれ違いの仕組みに参加できるようにするための
StreetPass protocol v1 です。BLE UUID、advertisement、Public Card、
JSON command 名、保存フィールド名を固定し、実装間で互換にします。

## BLE UUID

| Item | UUID |
| --- | --- |
| Service | `9f4d1100-9a7b-4f3b-9d7f-4e5c2f1f5a10` |
| Info | `9f4d1101-9a7b-4f3b-9d7f-4e5c2f1f5a10` |
| PublicCard | `9f4d1102-9a7b-4f3b-9d7f-4e5c2f1f5a10` |
| EncounterWrite | `9f4d1103-9a7b-4f3b-9d7f-4e5c2f1f5a10` |

## BLE Roles

各デバイスは次の機能を同時に持ちます。

- advertiser: StreetPass 対応デバイスとして見つけてもらう。
- scanner: 周辺の StreetPass 対応デバイスを探す。
- GATT server: 自分の Public Card を読ませる。
- GATT client: 条件を満たした相手へ接続し、Public Card を読む。

GATT 接続が両方向で同時に起きると失敗しやすいため、`profileId` 由来の `peerToken` を使って接続開始側を決めます。通常は `ownPeerToken < peerToken` のデバイスだけが GATT client として接続します。

## Advertisement

BLE advertisement には local name と manufacturer data を入れます。

local name:

```text
STC-<cardSeq>
```

manufacturer data:

| Offset | Size | Meaning |
| --- | ---: | --- |
| 0 | 2 | dummy company id。現在は `0xff 0xff` |
| 2 | 2 | magic。ASCII `SP` |
| 4 | 4 | little-endian `peerToken` |
| 8 | 2 | little-endian `nameHash` |

`nameHash` は、同じ BLE address に対する再接続 cooldown を解除するために使います。名前が変わった場合は早めに再取得し、メッセージだけの変更では接続頻度を抑えます。

## Public Card

```json
{
  "v": 1,
  "profileId": "stc-a1b2c3d4",
  "cardSeq": 3,
  "name": "Stack-chan",
  "message": "また会ったね",
  "source": "stackchan"
}
```

フィールド:

- `v`: protocol version。現在は `1`。
- `profileId`: 同じ相手を識別する ID。
- `cardSeq`: プロフィール変更時に増える sequence。
- `name`: 表示名。UTF-8 で最大 32 bytes。
- `message`: ひとことメッセージ。UTF-8 で最大 80 bytes。
- `source`: 任意の送信元識別子。

## Encounter Conditions

scan で見えた相手は、すぐに接続せず候補として観測します。

現在の実装値:

| Parameter | Value |
| --- | ---: |
| scan duration | 5000 ms |
| idle scan interval | 12500 ms |
| busy scan interval | 60000 ms |
| observe minimum | 1500 ms |
| observe count | 2 回以上 |
| RSSI threshold | `rssiMax >= -75 dBm` |
| same-address connect retry | 3 hours |
| GATT settle delay | 1000 ms |

RSSI はマイナス値です。`-60` は `-75` より強く、近い相手として扱われます。`rssiMax == -127` は実用上「RSSI 不明」と解釈してください。これは相手から GATT write で受け取った経路など、scan RSSI を持っていない場合に起きます。

## Record Model

すれ違い履歴は最大 30 件です。

主な field:

| Field | Meaning |
| --- | --- |
| `recordId` | 本体内の履歴 ID。更新で増える場合があります。 |
| `peerKey` | 相手の `profileId`。同じ相手を識別する stable key。 |
| `peerName` | 受け取った相手の表示名。 |
| `peerMessage` | 受け取った相手のメッセージ。 |
| `cardSeq` | 相手プロフィールの版番号。 |
| `unread` | UI 上の未読状態。 |
| `synced` | 外部アプリへ保存済みかどうか。 |
| `bootId` | 記録時の起動世代。 |
| `firstSeenMs` | 履歴内で最初に見た時の `millis()`。 |
| `lastSeenMs` | 履歴内で最後に見た時の `millis()`。 |
| `seenCount` | 同じ履歴へ merge された検出回数。 |
| `rssiMax` | 観測できた最大 RSSI。`-127` は不明扱い。 |
| `seenUnix` | UTC unix time。不明なら `0`。 |
| `timeQuality` | `exact` または `unknown`。 |

同じ `peerKey` の相手は、時刻が分かる場合は 24 時間未満なら同じ履歴に merge します。時刻不明の場合も同じ相手は同じ履歴に merge します。名前、メッセージ、`cardSeq` が変わると、その履歴を更新し、`unread=false` だったものを `true` に戻し、`synced=false` に戻します。

## JSON Commands

- `streetpass.profile.get`
- `streetpass.profile.set`
- `streetpass.encounters.get`
- `streetpass.encounters.ack`
- `streetpass.encounters.delete`
- `streetpass.time.get`
- `streetpass.time.set`
- `streetpass.notifications.clear`
- `streetpass.debug.inject`

`requestId` を含む request には、response に同じ `requestId` を含めます。

### Profile Get

Request:

```json
{"type":"streetpass.profile.get","requestId":"req-1"}
```

Response:

```json
{
  "type": "streetpass.profile",
  "requestId": "req-1",
  "enabled": true,
  "shareProfile": true,
  "profileId": "stc-a1b2c3d4",
  "name": "Stack-chan",
  "message": "Konnichiwa",
  "cardSeq": 1
}
```

### Profile Set

Request:

```json
{
  "type": "streetpass.profile.set",
  "requestId": "req-2",
  "enabled": true,
  "shareProfile": true,
  "name": "Stack-chan",
  "message": "また会ったね"
}
```

Response は更新後の `streetpass.profile` です。

### Encounters Get

Request:

```json
{
  "type": "streetpass.encounters.get",
  "requestId": "req-3",
  "sinceRecordId": 0,
  "limit": 30
}
```

Response:

```json
{
  "type": "streetpass.encounters",
  "requestId": "req-3",
  "capacity": 30,
  "storedCount": 1,
  "unreadCount": 1,
  "unsyncedCount": 1,
  "droppedCount": 0,
  "records": [
    {
      "recordId": 1,
      "peerKey": "peer-profile-id",
      "peerName": "Stack-chan",
      "peerMessage": "また会ったね",
      "cardSeq": 3,
      "unread": true,
      "synced": false,
      "bootId": 1,
      "firstSeenMs": 1000,
      "lastSeenMs": 1000,
      "seenCount": 1,
      "rssiMax": -55,
      "seenUnix": 0,
      "timeQuality": "unknown"
    }
  ]
}
```

### Encounters ACK

Request:

```json
{
  "type": "streetpass.encounters.ack",
  "requestId": "req-4",
  "recordIds": [1],
  "markSynced": true,
  "markRead": true
}
```

Response:

```json
{
  "type": "streetpass.encounters.ack",
  "requestId": "req-4",
  "ok": true,
  "changed": true,
  "storedCount": 1,
  "unsyncedCount": 0,
  "unreadCount": 0
}
```

### Encounters Delete

Request:

```json
{
  "type": "streetpass.encounters.delete",
  "requestId": "req-5",
  "recordIds": [1]
}
```

Response:

```json
{
  "type": "streetpass.encounters.delete",
  "requestId": "req-5",
  "ok": true,
  "deletedCount": 1,
  "storedCount": 0,
  "unsyncedCount": 0,
  "unreadCount": 0
}
```

### Time Get / Set

Request:

```json
{"type":"streetpass.time.get","requestId":"req-6"}
```

Response:

```json
{
  "type": "streetpass.time",
  "requestId": "req-6",
  "timeSynced": false,
  "unixTime": 0,
  "timezone": "UTC",
  "bootId": 1,
  "millis": 1234
}
```

Time set:

```json
{
  "type": "streetpass.time.set",
  "requestId": "req-7",
  "unixTime": 1780123456,
  "timezone": "UTC"
}
```

### Notifications Clear

```json
{"type":"streetpass.notifications.clear","requestId":"req-8"}
```

Response:

```json
{
  "type": "streetpass.notifications",
  "requestId": "req-8",
  "unreadCount": 0
}
```

### Debug Inject

BLE なしで API と保存処理を確認するための診断 command です。

```json
{
  "type": "streetpass.debug.inject",
  "requestId": "req-9",
  "peerKey": "test-peer-001",
  "name": "テスト相手",
  "message": "こんにちは",
  "cardSeq": 1,
  "rssi": -55
}
```
