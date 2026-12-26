"""Record sensor data from a node connected by USB, ready to upload to Edge Impulse.

python tools/record.py --label clean --session campus1 --seconds 300 --note "sunny, light wind"
Files go to data/<label>/. Edge Impulse reads the label from the start of the file name.
"""
import argparse
import csv
import json
import math
from datetime import datetime
from pathlib import Path

from fs_serial import lines, open_port

LABELS = ["clean", "fog", "exhaust", "smoulder", "flame"]
STEP_MS = 200  # must match SAMPLE_MS in config.h
HEADER = ["timestamp", "smoke", "flame", "temperature", "humidity"]


def parse_sample(line):
    """'D,ms,smoke,flame,temp,hum' -> numbers, or None if it is not a sample."""
    parts = line.split(",")
    if len(parts) != 6 or parts[0] != "D":
        return None
    try:
        return [int(parts[1])] + [float(x) for x in parts[2:]]
    except ValueError:
        return None


def to_rows(samples):
    """Put samples on an even time grid (Edge Impulse needs one) and count missing ones."""
    rows, missing = [], 0
    if not samples:
        return rows, missing
    start, prev = samples[0][0], None
    for s in samples:
        slot = round((s[0] - start) / STEP_MS)
        if prev is not None and slot <= prev:
            continue
        while prev is not None and slot > prev + 1:  # short gap: repeat the last value
            prev += 1
            missing += 1
            rows.append([prev * STEP_MS] + rows[-1][1:])
        rows.append([slot * STEP_MS] + s[1:])
        prev = slot
    return rows, missing


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--label", required=True, choices=LABELS)
    ap.add_argument("--session", required=True, help="short name without dots; keep whole sessions apart for training and testing")
    ap.add_argument("--seconds", type=int, default=300)
    ap.add_argument("--note", default="")
    ap.add_argument("--no-warmup", action="store_true", help="skip the 3-minute wait (only if the sensor has stayed powered)")
    ap.add_argument("--port")
    a = ap.parse_args()
    if not a.session.replace("-", "").replace("_", "").isalnum():
        ap.error("use only letters, numbers, - and _ in --session")
    if a.label in ("smoulder", "flame"):
        print("Reminder: smoke and fire recordings only at the approved site, under supervision.")
    s = open_port(a.port)
    if not a.no_warmup:
        print("Warming up the MQ-2 for 3 minutes ...")
        for _ in lines(s, 180):
            pass
    s.write(b"stream on\n")
    print(f"Recording '{a.label}' for {a.seconds} s ...")
    samples = [x for x in map(parse_sample, lines(s, a.seconds)) if x]
    s.write(b"stream off\n")
    if not samples:
        raise SystemExit("No data. Is this a node (not the gateway), and is the Arduino serial monitor closed?")
    if any(math.isnan(v) for x in samples for v in x[1:]):
        raise SystemExit("Not saved: the SHT31 gave no values. Check its wiring.")
    rows, missing = to_rows(samples)
    folder = Path(__file__).parent.parent / "data" / a.label
    folder.mkdir(parents=True, exist_ok=True)
    out = folder / f"{a.label}.{a.session}.{datetime.now():%Y%m%d-%H%M%S}.csv"
    with out.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(HEADER)
        w.writerows(rows)
    out.with_suffix(".json").write_text(json.dumps({**vars(a), "rows": len(rows), "filled_gaps": missing}, indent=2), encoding="utf-8")
    print(f"Saved {len(rows)} rows to {out}" + (f" ({missing} gaps filled)" if missing else ""))


if __name__ == "__main__":
    main()
