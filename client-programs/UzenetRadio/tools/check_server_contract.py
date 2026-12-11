#!/usr/bin/env python3
from pathlib import Path
import re, sys

radio = Path(__file__).resolve().parents[1] / "radio_client_protocol.h"
if len(sys.argv) != 2:
    raise SystemExit("usage: check_server_contract.py /path/to/uzenet-radio-protocol.h")
server = Path(sys.argv[1])
updater_server = server.parent.parent / "uzenet-roms" / "uzenet-roms-protocol.h"

def defs(path):
    out={}
    for line in path.read_text().splitlines():
        m=re.match(r"#define\s+(\w+)\s+(.+?)\s*$", line)
        if m: out[m.group(1)] = m.group(2)
    return out

def norm(v):
    v=v.replace('U','').replace('u','')
    m=re.fullmatch(r"\(\(int8_t\)'(.)'\)", v)
    if m: return ord(m.group(1))
    m=re.fullmatch(r"\(\(uint8_t\)'(.)'\)", v)
    if m: return ord(m.group(1))
    try: return int(v,0)
    except ValueError: return v

r,s=defs(radio),defs(server)
u=defs(updater_server) if updater_server.exists() else {}
pairs={
 'UR_TUNNEL_RADIO':'UZENET_RADIO_TUNNEL_ID',
 'UR_PROTOCOL_VERSION':'UZENET_RADIO_PROTOCOL_VERSION',
 'UR_CAPABILITIES_LEN':'UZENET_RADIO_CAPABILITIES_LEN',
 'UR_FEATURE_ALL':'UZENET_RADIO_FEATURE_ALL',
 'UR_MAX_TUNNEL_PAYLOAD':'UZENET_RADIO_COMPACT_TUNNEL_PAYLOAD',
 'UR_MAX_AUDIO_SAMPLES':'UZENET_RADIO_MAX_SAMPLES',
 'UR_AUDIO_HEADER':'UZENET_RADIO_AUDIO_HEADER',
 'UR_AUDIO_SPECTRUM_PREFIX':'UZENET_RADIO_AUDIO_SPECTRUM_PREFIX',
 'UR_MIN_AUDIO_BITS':'UZENET_RADIO_MIN_BITS',
 'UR_MAX_AUDIO_BITS':'UZENET_RADIO_MAX_BITS',
 'UR_STATUS_OK':'UZENET_RADIO_STATUS_OK',
 'UR_STATUS_ERROR':'UZENET_RADIO_STATUS_ERROR',
 'UR_STATUS_INFO':'UZENET_RADIO_STATUS_INFO',
 'UR_STATUS_IDLE':'UZENET_RADIO_STATUS_IDLE',
}
for suffix in ('AUDIO','AUDIO_SPECTRUM','BUFFER','STATUS','METADATA','STATION','RESULT','RESULT_END',
               'FAVORITE','FAVORITE_END','RECENT','RECENT_END','DIAGNOSTIC',
               'TRACK','TRACK_END','SETTINGS','CAPABILITIES','SPECTRUM'):
    pairs['UR_MSG_'+suffix]='UZENET_RADIO_MSG_'+suffix
for suffix in ('OVERFLOW','PARITY','OVERRUN','FRAMING'):
    pairs['UR_BUFFER_UART_'+suffix]='UZENET_RADIO_BUFFER_UART_'+suffix

updater_pairs={
 'UR_TUNNEL_UPDATER':'UZENET_ROMS_TUNNEL_ID',
 'UR_UPDATER_CMD_CHECK':'UZENET_ROMS_CMD_CHECK',
 'UR_UPDATER_MSG_CHECK':'UZENET_ROMS_MSG_CHECK',
 'UR_UPDATER_CHECK_MISSING':'UZENET_ROMS_CHECK_MISSING',
 'UR_UPDATER_CHECK_CURRENT':'UZENET_ROMS_CHECK_CURRENT',
 'UR_UPDATER_CHECK_UPDATE':'UZENET_ROMS_CHECK_UPDATE',
 'UR_UPDATER_CHECK_LOCAL_NEWER':'UZENET_ROMS_CHECK_LOCAL_NEWER',
 'UR_UPDATER_CHECK_RESPONSE_LEN':'UZENET_ROMS_CHECK_RESPONSE_LEN',
}
errors=[]
for a,b in pairs.items():
    if a not in r or b not in s: errors.append(f"missing {a} / {b}"); continue
    if norm(r[a]) != norm(s[b]): errors.append(f"{a}={r[a]} != {b}={s[b]}")
for a,b in updater_pairs.items():
    if a not in r or b not in u: errors.append(f"missing {a} / {b}"); continue
    if norm(r[a]) != norm(u[b]): errors.append(f"{a}={r[a]} != {b}={u[b]}")
if errors:
    raise SystemExit("Radio/server contract mismatch:\n  " + "\n  ".join(errors))
print(f"PASS: Radio/server protocol-v{norm(r['UR_PROTOCOL_VERSION'])} + updater contract matches")
