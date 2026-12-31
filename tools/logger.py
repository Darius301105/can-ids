import argparse
import json
import time
from datetime import datetime, timezone
from pathlib import Path

import serial

REQUIRED = {"rule", "severity", "can_id", "extended", "dlc", "count", "uptime_ms"}


def parse_alert(line):
    try:
        event = json.loads(line)
    except ValueError:
        return None
    if not isinstance(event, dict) or not REQUIRED <= event.keys():
        return None
    return event


def read_lines(port):
    buffer = b""
    while True:
        buffer += port.read(port.in_waiting or 1)
        while b"\n" in buffer:
            line, buffer = buffer.split(b"\n", 1)
            yield line.decode("utf-8", "replace").strip()


def run(port_name, output):
    output.parent.mkdir(parents=True, exist_ok=True)
    while True:
        try:
            with serial.Serial(port_name, 115200, timeout=1) as port:
                print(f"Listening on {port_name}, saving to {output}", flush=True)
                for line in read_lines(port):
                    event = parse_alert(line)
                    if event is None:
                        if line:
                            print(f"[sensor] {line}", flush=True)
                        continue
                    event = {"timestamp": datetime.now(timezone.utc).isoformat(), **event}
                    text = json.dumps(event)
                    with output.open("a") as log:
                        log.write(text + "\n")
                    print(text, flush=True)
        except serial.SerialException as error:
            print(f"Serial port problem: {error}. Retrying in 2 seconds.", flush=True)
            time.sleep(2)


def main():
    parser = argparse.ArgumentParser(description="Save CAN sensor alerts as JSON lines.")
    parser.add_argument("--port", default="/dev/ttyACM0")
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parent.parent / "logs" / "alerts.json")
    args = parser.parse_args()
    try:
        run(args.port, args.output)
    except KeyboardInterrupt:
        print("Stopped.")


if __name__ == "__main__":
    main()
