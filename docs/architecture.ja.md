# Architecture

この文書は StackChan StreetPass ライブラリの実装構成を説明します。初めて読む人が、どこに何があり、firmware 側で何を実装すればよいかを把握するための入口です。

## 目的

このライブラリは、Stack-chan 向けの BLE すれ違い通信を、他の ESP32 Arduino firmware でも使えるようにまとめたものです。

設計上の目標:

- Stack-chan StreetPass protocol v1 と互換にする。
- firmware ごとの UI、音声、カメラ、電源制御には依存しない。
- BLE 通信、プロフィール、履歴、JSON API をライブラリ内にまとめる。
- firmware 側は `begin()` と `update()`、必要な callback だけで使えるようにする。

## Main Layers

### `StackChanStreetPass`

公開 API です。firmware から直接使うクラスです。

主な責務:

- BLE 初期化
- advertisement 開始/停止
- scan 開始/停止
- GATT server / client
- 相手候補の観測と接続判定
- `StreetPassController` への保存/API委譲
- firmware 固有処理の callback 呼び出し

使う側の基本形:

```cpp
StackChanStreetPass streetpass;

void setup() {
  StackChanStreetPassConfig config;
  config.deviceName = "My Device StreetPass";
  config.source = "my-firmware";
  streetpass.begin(config);
}

void loop() {
  streetpass.update(millis());
}
```

### `StreetPassController`

BLE に依存しないデータ管理層です。

主な責務:

- 自分のプロフィール管理
- すれ違い履歴管理
- Preferences への設定保存
- LittleFS への履歴保存
- Public Card の parse
- 履歴 merge / eviction
- JSON command の処理

この層は実装間の互換性を強く意識しています。Preferences namespace、保存ファイル名、JSON field 名を protocol v1 として固定しています。

### `StreetPassProtocol.h`

protocol の定数です。

- BLE service UUID
- characteristic UUID
- protocol version

## BLE Design

各デバイスは同時に次の役割を持ちます。

- GATT server: 自分の Public Card を読めるようにする。
- advertiser: StreetPass 対応デバイスであることを知らせる。
- scanner: 近くの StreetPass 対応デバイスを探す。
- GATT client: 条件を満たした相手へ接続して Public Card を読む。

両方のデバイスが同時に接続しに行くと衝突しやすいため、`profileId` 由来の `peerToken` を比較します。通常は `ownPeerToken < otherPeerToken` の側だけが GATT client として接続し、もう一方は GATT server として受けます。

## Host Callbacks

### Busy Callback

```cpp
streetpass.setBusyCallback([]() {
  return audioIsPlaying || cameraIsCapturing;
});
```

`true` を返す間、scan / advertisement / outbound GATT を止めます。音声対話や録音のように BLE 処理を避けたい firmware 側の都合をここに逃がします。

### Encounter Callback

```cpp
streetpass.setEncounterCallback([](const StackChanStreetPassRecord& record) {
  // UI update, notification, sound, etc.
});
```

Public Card を保存できた時に呼ばれます。画面更新や通知はライブラリ内には持たせず、firmware 側で行います。

## Storage

設定:

- `Preferences` namespace: `streetpass`
- `enabled`
- `share`
- `profile_id`
- `name`
- `message`
- `card_seq`
- `next_id`
- `boot_id`
- `dropped`
- `time_sync`
- `time_unix`
- `time_ms`
- `timezone`

履歴:

- LittleFS path: `/streetpass_records.json`
- 最大 30 件

履歴が 30 件を超える場合、次の優先度で古い履歴を削除します。

1. `synced=true` の最古
2. `unread=false` の最古
3. それでも空きがなければ最古

## Encounter Merge

同じ相手は `profileId`、保存上は `peerKey` で識別します。

- 同じ相手かつ 24 時間未満なら同じ履歴へ merge。
- 時刻不明の場合も同じ相手は同じ履歴へ merge。
- 名前、メッセージ、`cardSeq` が変わると履歴内容を更新し、未読・未同期に戻す。

## UI Is Not Part Of The Library

Core2 / CoreS3 examples にはテスト UI がありますが、ライブラリ本体は UI を持ちません。実プロダクトでは、`writeStatus()`、`recordAt()`、`unreadCount()`、`setEncounterCallback()` を使って firmware 側で表示します。

## Current Limitations

- 複数 `StackChanStreetPass` instance の同時利用は想定していません。
- 対象は ESP32 Arduino + NimBLE-Arduino です。
- `rssiMax == -127` は RSSI 不明として扱うのが実用上の解釈です。
- Python tools は line-based JSON serial API を前提にしています。
