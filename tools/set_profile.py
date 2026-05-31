#!/usr/bin/env python3
import argparse
import json
import sys
import time

try:
    import serial
except ImportError:
    print("pyserial is required: python -m pip install pyserial", file=sys.stderr)
    raise


def main() -> int:
    parser = argparse.ArgumentParser(description="Set a StreetPass profile over serial JSON.")
    parser.add_argument("--port", required=True)
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--name", required=True)
    parser.add_argument("--message", required=True)
    parser.add_argument("--enabled", action=argparse.BooleanOptionalAction, default=True)
    parser.add_argument("--share-profile", action=argparse.BooleanOptionalAction, default=True)
    args = parser.parse_args()

    request = {
        "type": "streetpass.profile.set",
        "requestId": f"profile-{int(time.time())}",
        "enabled": args.enabled,
        "shareProfile": args.share_profile,
        "name": args.name,
        "message": args.message,
    }

    with serial.Serial(args.port, args.baud, timeout=3) as ser:
        ser.write((json.dumps(request, ensure_ascii=False) + "\n").encode("utf-8"))
        ser.flush()
        response = ""
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            line = ser.readline().decode("utf-8", errors="replace").strip()
            if not line:
                continue
            try:
                parsed = json.loads(line)
            except json.JSONDecodeError:
                continue
            if parsed.get("requestId") == request["requestId"] or parsed.get("type") == "streetpass.profile":
                response = json.dumps(parsed, ensure_ascii=False, separators=(",", ":"))
                break

    if response:
        print(response)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
