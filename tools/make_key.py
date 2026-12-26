"""Create firmware/firesense/secrets.h with a random LoRa key. All boards need the same file."""
import secrets
from pathlib import Path

out = Path(__file__).parent.parent / "firmware" / "firesense" / "secrets.h"
if out.exists():
    raise SystemExit(f"{out} already exists. Delete it first if you really want a new key (then upload to every board).")
key = ", ".join(f"0x{b:02x}" for b in secrets.token_bytes(16))
out.write_text(f"// Private. Same file on every board. Do not put it on GitHub.\n#pragma once\n#define LORA_KEY {{{key}}}\n")
print("Created", out)
