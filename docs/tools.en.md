# Python Tools

The `tools/` directory contains sample Python tools for the line-based JSON serial API.

## Requirements

- Python 3
- pyserial

Use PlatformIO's Python environment:

```bash
python3 tools/get_profile.py --port /dev/cu.xxxxx
```

Or install pyserial for your normal Python:

```bash
python3 -m pip install pyserial
```

## Tools

### `set_profile.py`

Sets the local StreetPass profile.

```bash
python3 tools/set_profile.py \
  --port /dev/cu.usbmodem101 \
  --name "Stack-chan CoreS3" \
  --message "Hello from Stack-chan"
```

It sends `streetpass.profile.set`. If values change, `cardSeq` increments.

### `get_profile.py`

Reads the current local profile.

```bash
python3 tools/get_profile.py --port /dev/cu.usbmodem101
```

### `get_encounters.py`

Reads stored encounter records.

```bash
python3 tools/get_encounters.py --port /dev/cu.usbmodem101
```

Important fields:

- `peerKey`: stable peer ID.
- `peerName`: received peer display name.
- `peerMessage`: received peer message.
- `cardSeq`: peer profile revision.
- `seenCount`: merged observation count.
- `rssiMax`: strongest observed RSSI. `-127` means unknown.
- `unread`: unread state for UI.
- `synced`: whether an external app has saved the record.

The tools ignore debug log lines and print JSON responses only.
