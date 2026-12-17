"""Push the list of connected Windows COM ports to the ESP32 COM Port Monitor.

Usage:  pythonw com_watcher.py [http://<esp32-ip>/ports]
        (or set the COM_MONITOR_URL environment variable)
"""
import os
import sys
import time

import requests
import serial.tools.list_ports

ESP32_URL = (sys.argv[1] if len(sys.argv) > 1
             else os.environ.get("COM_MONITOR_URL", "http://com-monitor.local/ports"))
POLL_S = 0.5
# Resend the full list periodically so the ESP32 recovers after a reboot and
# does not mark the PC offline (firmware PORTS_STALE_MS is 120 s).
HEARTBEAT_S = 30
# Ports never to show, e.g. the ESP32's own USB serial port: {"COM7"}
EXCLUDE_PORTS = set()

connected_ports = {}  # { "COM5": {"port", "desc", "time", "_since"} }


def get_current_ports():
    ports = {}
    for p in serial.tools.list_ports.comports():
        if "Bluetooth" in p.description or p.device in EXCLUDE_PORTS:
            continue
        # Clean up description to fit a small monochrome OLED
        desc = p.description.replace(f" ({p.device})", "")
        ports[p.device] = desc[:16]
    return ports


def send():
    # Newest first; sort on epoch, not "HH:MM:SS", so it holds across midnight
    entries = sorted(connected_ports.values(), key=lambda x: x["_since"], reverse=True)
    payload = [{k: v for k, v in e.items() if not k.startswith("_")} for e in entries]
    try:
        requests.post(ESP32_URL, json=payload, timeout=2)
        return True
    except requests.RequestException:
        return False


def main():
    last_sent = 0.0
    pending = True  # push the initial state on start
    while True:
        current = get_current_ports()

        for port, desc in current.items():
            if port not in connected_ports:
                now = time.time()
                connected_ports[port] = {
                    "port": port,
                    "desc": desc,
                    "time": time.strftime("%H:%M:%S", time.localtime(now)),
                    "_since": now,
                }
                pending = True

        for port in list(connected_ports):
            if port not in current:
                del connected_ports[port]
                pending = True

        if pending or time.time() - last_sent >= HEARTBEAT_S:
            # On failure keep `pending` so the change is retried next poll
            pending = not send() and pending
            last_sent = time.time()

        time.sleep(POLL_S)


if __name__ == "__main__":
    main()
