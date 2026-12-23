#!/usr/bin/env python3
"""Pure-Python Intel HEX -> Uzebox .UZE ROM packer (matches packrom v1.7 header)."""
import struct
import sys
import zlib

PERIPHERAL_MOUSE = 1
PERIPHERAL_KEYBOARD = 2
PERIPHERAL_LIGHTGUN = 4
PERIPHERAL_MULTITAP = 8
PERIPHERAL_SPIRAM = 16
PERIPHERAL_ESP8266 = 32
PERIPHERAL_ESP8266_AP = 64


def parse_ihex(path: str) -> bytes:
    buf = bytearray()
    ext_addr = 0
    with open(path, "r", encoding="ascii") as f:
        for line in f:
            line = line.strip()
            if not line or not line.startswith(":"):
                continue
            raw = bytes.fromhex(line[1:])
            length = raw[0]
            addr = (raw[1] << 8) | raw[2]
            rtype = raw[3]
            data = raw[4 : 4 + length]
            if rtype == 0x00:
                full = ext_addr + addr
                end = full + length
                if end > len(buf):
                    buf.extend(b"\xFF" * (end - len(buf)))
                buf[full:end] = data
            elif rtype == 0x01:
                break
            elif rtype == 0x02:
                ext_addr = ((data[0] << 8) | data[1]) << 4
            elif rtype == 0x04:
                ext_addr = ((data[0] << 8) | data[1]) << 16
    return bytes(buf)


def parse_props(path: str) -> dict[str, str]:
    props: dict[str, str] = {}
    with open(path, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            k, v = line.split("=", 1)
            props[k.strip().lower()] = v.strip()
    return props


def apply_periph(props: dict[str, str], key: str, bit: int, psup: int, pdef: int) -> tuple[int, int]:
    val = props.get(key, "").lower()
    if val == "support":
        psup |= bit
    elif val == "default":
        psup |= bit
        pdef |= bit
    return psup, pdef


def main() -> int:
    if len(sys.argv) < 4:
        print("Usage: packrom.py <in.hex> <out.uze> <gameinfo.properties>", file=sys.stderr)
        return 2
    prog = parse_ihex(sys.argv[1])
    props = parse_props(sys.argv[3])

    header = bytearray(512)
    header[0:6] = b"UZEBOX"
    header[6] = 1  # version
    header[7] = 0  # target: ATmega644
    struct.pack_into("<I", header, 8, len(prog))
    year = int(props.get("year", "2026")) & 0xFFFF
    struct.pack_into("<H", header, 12, year)

    name = props.get("name", "UzeNetWhiteBoard").encode("ascii", "ignore")[:31]
    author = props.get("author", "UzeNet").encode("ascii", "ignore")[:31]
    desc = props.get("description", "").encode("ascii", "ignore")[:63]
    header[0x0E : 0x0E + len(name)] = name
    header[0x2E : 0x2E + len(author)] = author

    crc = zlib.crc32(prog) & 0xFFFFFFFF
    struct.pack_into("<I", header, 0x14E, crc)

    psup = 0
    pdef = 0
    psup, pdef = apply_periph(props, "mouse", PERIPHERAL_MOUSE, psup, pdef)
    psup, pdef = apply_periph(props, "keyboard", PERIPHERAL_KEYBOARD, psup, pdef)
    psup, pdef = apply_periph(props, "lightgun", PERIPHERAL_LIGHTGUN, psup, pdef)
    psup, pdef = apply_periph(props, "multitap", PERIPHERAL_MULTITAP, psup, pdef)
    psup, pdef = apply_periph(props, "esp8266", PERIPHERAL_ESP8266, psup, pdef)
    psup, pdef = apply_periph(props, "esp8266_ap", PERIPHERAL_ESP8266_AP, psup, pdef)

    spiram_banks = 0
    if "spiram" in props:
        try:
            spiram_banks = max(0, min(255, int(props["spiram"])))
        except ValueError:
            spiram_banks = 2
        if spiram_banks > 0:
            psup |= PERIPHERAL_SPIRAM
            pdef |= PERIPHERAL_SPIRAM

    header[0x152] = psup
    header[0x153 : 0x153 + len(desc)] = desc
    header[0x193] = pdef
    header[0x199] = spiram_banks

    with open(sys.argv[2], "wb") as f:
        f.write(header)
        f.write(prog)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
