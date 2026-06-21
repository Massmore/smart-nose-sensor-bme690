#!/usr/bin/env python3
"""
Smart Nose Sensor - Serial Data Collector
Connects to ESP32 via Serial, filters DATA lines, saves to CSV.

Usage:
    python serial_collector.py                    # Auto-detect port
    python serial_collector.py --port /dev/cu.usbserial-10
    python serial_collector.py --port COM3 --output data/coffee_01.csv

Commands (type in terminal while running):
    collect <label>  - Send collect command to ESP32
    stop             - Stop collecting
    header           - Print CSV header
    quit / q         - Exit script
"""

import serial
import serial.tools.list_ports
import argparse
import sys
import os
import threading
from datetime import datetime


def find_esp32_port():
    """Auto-detect ESP32 serial port."""
    ports = serial.tools.list_ports.comports()
    for port in ports:
        desc = (port.description or "").lower()
        if any(k in desc for k in ["cp210", "ch340", "usb", "uart", "serial"]):
            return port.device
    # Fallback: return first available
    if ports:
        return ports[0].device
    return None


def main():
    parser = argparse.ArgumentParser(description="Smart Nose Serial Data Collector")
    parser.add_argument("--port", help="Serial port (auto-detect if omitted)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("--output", "-o", help="Output CSV file (default: data_YYYYMMDD_HHMMSS.csv)")
    args = parser.parse_args()

    # Find port
    port = args.port or find_esp32_port()
    if not port:
        print("ERROR: No serial port found. Use --port to specify.")
        sys.exit(1)

    # Output file
    if not args.output:
        os.makedirs("data", exist_ok=True)
        timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
        args.output = f"data/smartnose_{timestamp}.csv"

    print(f"=== Smart Nose Serial Collector ===")
    print(f"Port:   {port}")
    print(f"Baud:   {args.baud}")
    print(f"Output: {args.output}")
    print(f"===================================")
    print()
    print("Commands: collect <label>, stop, header, quit")
    print("Waiting for DATA lines from ESP32...")
    print()

    # Open serial
    try:
        ser = serial.Serial(port, args.baud, timeout=1)
    except serial.SerialException as e:
        print(f"ERROR: Cannot open {port}: {e}")
        sys.exit(1)

    # Open output file
    csv_file = open(args.output, "a")
    sample_count = 0
    header_written = False

    # Input thread for sending commands
    running = True

    def input_thread():
        nonlocal running
        while running:
            try:
                cmd = input()
                if cmd.strip().lower() in ("quit", "q", "exit"):
                    running = False
                    break
                # Send command to ESP32
                ser.write((cmd.strip() + "\n").encode())
                print(f"  >> Sent: {cmd.strip()}")
            except (EOFError, KeyboardInterrupt):
                running = False
                break

    t = threading.Thread(target=input_thread, daemon=True)
    t.start()

    try:
        while running:
            try:
                line = ser.readline().decode("utf-8", errors="replace").strip()
            except serial.SerialException:
                print("ERROR: Serial connection lost")
                break

            if not line:
                continue

            # Check for DATA lines
            if line.startswith("DATA,"):
                if not header_written:
                    # Write header from first DATA line structure
                    csv_file.write(line + "\n")
                    header_written = True
                else:
                    csv_file.write(line + "\n")
                csv_file.flush()
                sample_count += 1
                print(f"  [CSV #{sample_count}] {line}")
            else:
                # Print all other output from ESP32
                print(line)

    except KeyboardInterrupt:
        print("\n\nInterrupted by user")

    finally:
        csv_file.close()
        ser.close()
        print(f"\nSaved {sample_count} samples to {args.output}")


if __name__ == "__main__":
    main()
