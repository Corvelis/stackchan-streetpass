# Examples

This document describes the firmware examples.

## `basic_device`

Minimal ESP32 example.

```bash
cd examples/basic_device
pio run
```

## `stackchan_cores3_test`

Test firmware for Stack-chan/CoreS3.

It displays BLE state, record counts, latest encounter, encounter list, and local profile. It also exposes the line-based JSON API over USB Serial.

Build:

```bash
cd examples/stackchan_cores3_test
pio run
```

Upload:

```bash
pio device list
pio run -t upload --upload-port /dev/cu.usbmodem101
```

## `stackchan_core2_test`

Test firmware for M5Stack Core2.

```bash
cd examples/stackchan_core2_test
pio run
```

Core2 often appears as `/dev/cu.usbserial-*` or `/dev/cu.SLAB_USBtoUART`.

## Test UI

Screens:

- `Latest`: latest encounter.
- `List`: latest 3 encounters. Unread records are shown with `*` and green text.
- `Profile`: local profile.

Buttons:

- `Mark Read`: mark unread records as read.
- `List` / `Profile` / `Latest`: cycle views.

`PASSED` means at least one encounter record exists.
