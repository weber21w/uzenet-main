"""Inventory the supplied SMS ROM without guessing game-specific offsets."""
import argparse
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def inspect(path):
    data = path.read_bytes()
    headers = [n for n in (0x1ff0, 0x3ff0, 0x7ff0) if data[n:n+8] == b"TMR SEGA"]
    if len(data) % 0x4000 or not headers:
        raise ValueError("Expected an unheadered SMS ROM with 16 KiB banks and a Sega header")
    header = headers[-1]
    return {
        "file": path.name, "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "sega_header_offset": header, "sega_header_hex": data[header:header+16].hex(),
        "reset_bytes": data[:32].hex(), "interrupt_bytes": data[0x38:0x58].hex(),
        "banks": [{"bank": i//0x4000, "offset": i,
                   "sha256": hashlib.sha256(data[i:i+0x4000]).hexdigest()}
                  for i in range(0, len(data), 0x4000)],
        "status": "Inventory only; graphics, maps, driver and behavior offsets not yet identified",
    }

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", nargs="?", type=Path,
                        default=ROOT / "assets/Golden Axe Warrior (1991)(Sega).bin")
    args = parser.parse_args()
    report = inspect(args.rom)
    destination = ROOT / "assets/rom_inventory.json"
    destination.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{report['bytes']} bytes; {len(report['banks'])} banks; SHA256 {report['sha256']}")
    print(destination)
