# StackChan StreetPass

Reusable BLE StreetPass-style encounter library for ESP32 Arduino firmware.

Nearby compatible devices discover each other with BLE advertisements, exchange profile cards over GATT, store the received cards locally, and expose the stored encounters through a JSON API.

The primary documentation is Japanese: [README.md](README.md).

## Features

- Stack-chan compatible StreetPass protocol v1.
- BLE advertisement, scan, GATT server, and GATT client.
- Local profile storage.
- Up to 30 stored encounter records.
- JSON API for `streetpass.profile.*`, `streetpass.encounters.*`, and `streetpass.time.*`.
- Host callback for pausing BLE during firmware-specific busy periods.
- Encounter callback for UI or notification updates.
- Python sample tools for serial profile and encounter commands.
- Test firmware for M5Stack Core2 and Stack-chan/CoreS3.

## Layout

```text
src/
  StackChanStreetPass.h          Public facade used by firmware.
  StackChanStreetPass.cpp        BLE transport and high-level orchestration.
  StreetPassController.h         Profile, record, and JSON API model.
  StreetPassController.cpp       Storage, merge/eviction, JSON command handling.
  StreetPassProtocol.h           BLE UUID and protocol version constants.

examples/
  basic_device/                  Minimal ESP32 example.
  stackchan_core2_test/          M5Stack Core2 test firmware.
  stackchan_cores3_test/         Stack-chan/CoreS3 test firmware.

tools/
  set_profile.py                 Set profile over serial JSON.
  get_profile.py                 Read current profile over serial JSON.
  get_encounters.py              Read stored encounters over serial JSON.

docs/
  *.ja.md                        Primary Japanese documentation.
  *.en.md                        English companion documentation.
```

## Minimal Usage

```cpp
#include <StackChanStreetPass.h>

StackChanStreetPass streetpass;

void setup() {
  Serial.begin(115200);

  StackChanStreetPassConfig config;
  config.deviceName = "My Firmware StreetPass";
  config.source = "my-firmware";

  streetpass.begin(config);
}

void loop() {
  streetpass.update(millis());
}
```

Use `setBusyCallback()` when your firmware needs to pause BLE during audio, recording, camera capture, or other latency-sensitive work. Use `setEncounterCallback()` to update your UI when a card is received.

## Documentation

- [docs/architecture.en.md](docs/architecture.en.md)
- [docs/protocol.en.md](docs/protocol.en.md)
- [docs/tools.en.md](docs/tools.en.md)
- [docs/examples.en.md](docs/examples.en.md)

Japanese primary docs:

- [README.md](README.md)
- [docs/architecture.ja.md](docs/architecture.ja.md)
- [docs/protocol.ja.md](docs/protocol.ja.md)
- [docs/tools.ja.md](docs/tools.ja.md)
- [docs/examples.ja.md](docs/examples.ja.md)

## License

This repository is licensed under the MIT License. See [LICENSE](LICENSE).

Third-party dependency notices are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

