# Architecture

This document describes the implementation structure of StackChan StreetPass.

The library provides a reusable BLE StreetPass feature for Stack-chan and other ESP32 Arduino firmware.

## Goals

- Keep compatibility with Stack-chan StreetPass protocol v1.
- Avoid dependencies on product-specific UI, audio, camera, or power-management code.
- Keep BLE transport, profile storage, encounter storage, and JSON API in the library.
- Let firmware integrate the library with `begin()`, `update()`, and optional callbacks.

## Layers

### `StackChanStreetPass`

Public facade used by firmware.

Responsibilities:

- BLE initialization.
- Advertisement start/stop.
- Scan start/stop.
- GATT server and client.
- Candidate observation and connection decision.
- Delegation to `StreetPassController`.
- Host callback invocation.

### `StreetPassController`

BLE-independent data and API layer.

Responsibilities:

- Local profile management.
- Encounter record management.
- Preferences storage.
- LittleFS record storage.
- Public Card parsing.
- Record merge and eviction.
- JSON command handling.

This layer intentionally fixes the namespace, file path, and JSON field names as part of protocol v1 compatibility.

### `StreetPassProtocol.h`

Protocol constants:

- BLE service UUID.
- Characteristic UUIDs.
- Protocol version.

## BLE Design

Each device acts as:

- Advertiser.
- Scanner.
- GATT server.
- GATT client when selected.

To avoid both devices initiating GATT at the same time, the implementation compares `peerToken` values derived from `profileId`. Normally only the device with the smaller token initiates the connection.

## Host Callbacks

`setBusyCallback()` lets firmware pause BLE while audio, recording, camera capture, or another sensitive task is active.

`setEncounterCallback()` is called when a Public Card is stored. Firmware should update UI or notifications there.

## Storage

Settings use Preferences namespace `streetpass`.

Encounter records are stored in LittleFS:

```text
/streetpass_records.json
```

Up to 30 records are stored. Eviction order:

1. Oldest `synced=true` record.
2. Oldest read record.
3. Oldest record.

## Record Merge

The stable peer key is the peer's `profileId`.

- Same peer within 24 hours is merged when time is known.
- Same peer is also merged when time is unknown.
- Name, message, or `cardSeq` changes update the record and mark it unread and unsynced.
