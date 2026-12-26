"""Measure LoRa range. Gateway on this PC, node in range test mode (hold its button while switching on).

python tools/range_test.py --place "forest path" --distance 200
Results are added to data/range_results.csv
"""
import argparse
import csv
import statistics
from datetime import datetime
from pathlib import Path

from fs_serial import lines, open_port, parse_json

FIELDS = ["time", "place", "distance_m", "sf", "seconds", "expected", "received", "delivery_pct", "rssi_avg", "rssi_min", "snr_avg", "snr_min"]


def summarise(packets, seconds, gap_ms=2000):
    """Delivery rate from the test time, so losses at the start and end also count."""
    unique = {p["seq"]: p for p in packets}.values()
    if packets:
        gap_ms = packets[0]["gap_ms"]
    expected = max(1, int(seconds * 1000 // gap_ms))
    got = min(len(unique), expected)
    out = {"sf": packets[0]["sf"] if packets else "", "seconds": seconds, "expected": expected, "received": got,
           "delivery_pct": round(100 * got / expected, 1), "rssi_avg": "", "rssi_min": "", "snr_avg": "", "snr_min": ""}
    for key in ("rssi", "snr"):
        values = [p[key] for p in unique]
        if values:
            out[key + "_avg"], out[key + "_min"] = round(statistics.mean(values), 1), min(values)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--place", required=True)
    ap.add_argument("--distance", type=float, required=True, help="metres, measured on a map or by GPS")
    ap.add_argument("--seconds", type=int, default=120)
    ap.add_argument("--port")
    a = ap.parse_args()
    s = open_port(a.port)
    print(f"Listening for {a.seconds} s ...")
    packets = []
    for line in lines(s, a.seconds):
        m = parse_json(line)
        if m and m.get("ev") == "range":
            packets.append(m)
            print(f"  message {m['seq']}: RSSI {m['rssi']} dBm, SNR {m['snr']} dB")
    row = {"time": datetime.now().isoformat(timespec="seconds"), "place": a.place, "distance_m": a.distance, **summarise(packets, a.seconds)}
    out = Path(__file__).parent.parent / "data" / "range_results.csv"
    out.parent.mkdir(exist_ok=True)
    new = not out.exists()
    with out.open("a", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, FIELDS)
        if new:
            w.writeheader()
        w.writerow(row)
    print(f"Received {row['received']} of {row['expected']} ({row['delivery_pct']}%). Saved to {out}")


if __name__ == "__main__":
    main()
