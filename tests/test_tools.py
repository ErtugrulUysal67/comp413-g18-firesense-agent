import re
import sys
from pathlib import Path

ROOT = Path(__file__).parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fs_serial  # noqa: E402
import range_test  # noqa: E402
import record  # noqa: E402


def pkt(seq, rssi=-90, snr=5):
    return {"seq": seq, "sf": 9, "gap_ms": 2000, "rssi": rssi, "snr": snr}


def test_delivery_counts_losses_and_duplicates():
    r = range_test.summarise([pkt(1), pkt(1), pkt(3, -100, -2)], 20)
    assert (r["expected"], r["received"], r["delivery_pct"]) == (10, 2, 20.0)
    assert (r["rssi_avg"], r["rssi_min"], r["snr_min"]) == (-95, -100, -2)


def test_no_packets_is_zero_percent():
    assert range_test.summarise([], 60)["delivery_pct"] == 0


def test_parse_sample():
    assert record.parse_sample("D,1000,400,4095,21.50,55.0") == [1000, 400, 4095, 21.5, 55]
    assert record.parse_sample("# Node 1") is None
    assert record.parse_sample("D,1000,40") is None


def test_rows_are_evenly_spaced():
    rows, missing = record.to_rows([[1000, 1], [1205, 2], [1398, 3], [2001, 4]])
    assert [r[0] for r in rows] == [0, 200, 400, 600, 800, 1000]
    assert missing == 2 and rows[3][1] == 3 and rows[-1][1] == 4


def test_parse_json_ignores_comments():
    assert fs_serial.parse_json("# hello") is None
    assert fs_serial.parse_json('{"ev":') is None
    assert fs_serial.parse_json('{"ev":"lost","node":1}')["node"] == 1


def test_encryption_example_matches_independent_library():
    from cryptography.hazmat.primitives.ciphers.aead import AESCCM
    src = (ROOT / "firmware/firesense/crypto.h").read_text()
    grab = lambda name: bytes(int(x, 16) for x in re.search(name + r"\[\w+\] = \{([^}]*)\}", src).group(1).split(","))
    header = bytes([0x10, 0x00, 0x02])
    nonce = b"FS\x01\x01" + (0x00010002).to_bytes(4, "big") + bytes(5)
    assert header + AESCCM(bytes(range(16)), tag_length=4).encrypt(nonce, grab("plain"), header) == grab("expect")


def test_sample_rate_matches_firmware():
    cfg = (ROOT / "firmware/firesense/config.h").read_text()
    assert int(re.search(r"SAMPLE_MS (\d+)", cfg).group(1)) == record.STEP_MS
