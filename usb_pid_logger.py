#!/usr/bin/env python3
"""Capture PID telemetry from the Destila controller over USB serial.

Usage:
    python usb_pid_logger.py --port COM4 --baud 115200 --output pid_log.csv

The device emits lines like:
    PID_LOG_HEADER,timestamp_ms,steam_c,oil_c,target_delta,actual_delta,error,duty_pct,heater,pump,manual,indik
    PID_LOG,12345,82,62,8,6,2,30,1,0,0,12

This script captures only the PID_LOG rows and writes them to CSV.
"""

from __future__ import annotations

import argparse
import csv
import os
import sys
import time
from pathlib import Path

try:
    import serial
except ImportError as exc:  # pragma: no cover
    raise SystemExit(
        "pyserial is required. Install it with: pip install pyserial"
    ) from exc


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Log Destila PID telemetry from a USB serial port."
    )
    parser.add_argument("--port", default="COM4", help="Serial port, e.g. COM4 or /dev/ttyUSB0")
    parser.add_argument("--baud", type=int, default=115200, help="Serial baud rate")
    parser.add_argument(
        "--output",
        default="pid_log.csv",
        help="CSV output file path (default: pid_log.csv)",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=3.0,
        help="Seconds to wait for serial data before reporting a connection warning",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    output_path = Path(args.output)
    output_path.parent.mkdir(parents=True, exist_ok=True)

    print(f"Opening serial port {args.port} at {args.baud} baud...")
    try:
        port = serial.Serial(args.port, args.baud, timeout=0.5)
    except serial.SerialException as exc:
        print(f"Failed to open port: {exc}", file=sys.stderr)
        return 1

    time.sleep(1.0)
    port.reset_input_buffer()

    header_written = False
    with output_path.open("w", newline="", encoding="utf-8") as csvfile:
        writer = None
        try:
            while True:
                line = port.readline()
                if not line:
                    continue

                text = line.decode("utf-8", errors="replace").strip()
                if not text:
                    continue

                parts = text.split(",")
                if len(parts) < 2:
                    continue

                if parts[0] == "PID_LOG_HEADER":
                    header = parts[1:]
                    if writer is None:
                        writer = csv.writer(csvfile)
                        writer.writerow(header)
                        header_written = True
                    print(f"Header: {header}")
                    continue

                if parts[0] == "PID_LOG":
                    if writer is None:
                        writer = csv.writer(csvfile)
                        writer.writerow([
                            "timestamp_ms",
                            "steam_c",
                            "oil_c",
                            "target_delta",
                            "actual_delta",
                            "error",
                            "duty_pct",
                            "heater",
                            "pump",
                            "manual",
                            "indik",
                        ])
                    if len(parts) != 12:
                        print(f"Malformed data: {text}")
                        continue
                    writer.writerow(parts[1:])
                    csvfile.flush()
                    print(text)
        except KeyboardInterrupt:
            print("\nStopped by user.")

    port.close()
    print(f"PID data saved to {output_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
