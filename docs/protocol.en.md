# Protocol

This document summarizes StackChan StreetPass protocol v1.

The protocol fixes the BLE UUIDs, advertisement format, Public Card JSON, command names, and stored field names so independently built firmware can exchange the same profile cards.

## BLE UUIDs

| Item | UUID |
| --- | --- |
| Service | `9f4d1100-9a7b-4f3b-9d7f-4e5c2f1f5a10` |
| Info | `9f4d1101-9a7b-4f3b-9d7f-4e5c2f1f5a10` |
| PublicCard | `9f4d1102-9a7b-4f3b-9d7f-4e5c2f1f5a10` |
| EncounterWrite | `9f4d1103-9a7b-4f3b-9d7f-4e5c2f1f5a10` |

## Advertisement

Local name:

```text
STC-<cardSeq>
```

Manufacturer data:

| Offset | Size | Meaning |
| --- | ---: | --- |
| 0 | 2 | dummy company id, currently `0xff 0xff` |
| 2 | 2 | magic, ASCII `SP` |
| 4 | 4 | little-endian `peerToken` |
| 8 | 2 | little-endian `nameHash` |

`nameHash` is used to bypass the same-address reconnect cooldown when the peer name changes.

## Public Card

```json
{
  "v": 1,
  "profileId": "stc-a1b2c3d4",
  "cardSeq": 3,
  "name": "Stack-chan",
  "message": "Hello",
  "source": "stackchan"
}
```

Fields:

- `v`: protocol version, currently `1`.
- `profileId`: stable peer identity.
- `cardSeq`: profile revision number.
- `name`: display name, up to 32 UTF-8 bytes.
- `message`: short message, up to 80 UTF-8 bytes.
- `source`: optional source identifier.

## Encounter Conditions

Current values:

| Parameter | Value |
| --- | ---: |
| scan duration | 5000 ms |
| idle scan interval | 12500 ms |
| busy scan interval | 60000 ms |
| observe minimum | 1500 ms |
| observe count | at least 2 |
| RSSI threshold | `rssiMax >= -75 dBm` |
| same-address connect retry | 3 hours |
| GATT settle delay | 1000 ms |

RSSI is negative. `-60` is stronger than `-75`. `rssiMax == -127` should be treated as unknown RSSI.

## JSON API

Commands:

- `streetpass.profile.get`
- `streetpass.profile.set`
- `streetpass.encounters.get`
- `streetpass.encounters.ack`
- `streetpass.encounters.delete`
- `streetpass.time.get`
- `streetpass.time.set`
- `streetpass.notifications.clear`
- `streetpass.debug.inject`

Requests with `requestId` include the same `requestId` in the response.

See [protocol.ja.md](protocol.ja.md) for detailed request/response examples.
