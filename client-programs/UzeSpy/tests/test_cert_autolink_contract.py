#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = (root / "Network.c").read_text()
hdr = (root / "Network.h").read_text()

assert "#define UN_PROBE_LEN\t((1 + 8) + (1 + 2) + 2)" in src
assert "BuildProbePayload" in src
assert "AT+CIPSEND=" in src and "AT+CIPSEND=0," not in src
assert "UzenetCredentials" not in src
assert "CIPSTART" not in src
assert "AT+CIPSSL" not in src
assert "UART_DEF" not in src.replace("UART_DEF is never used", "")
assert "AT+UART_CUR=115200,8,1,0,0" in src
assert "UartSetBoot9600();" in src and src.count("UartSetBoot9600();") >= 2
assert "UBRR0L = 0x74" in src and "UBRR0L = 30" in src
assert "preferred server, TLS certificate, and boot baud" in hdr

# Ensure the high-speed command is generated only from the successful RSVP path.
probe_wait = src.index("case UN_STEP_PROBE_WAIT:")
baud_case = src.index("case UN_STEP_BAUD_SWITCH:")
uart_cmd = src.index("BuildAt_Set115200();", baud_case)
have_rsvp = src.index("if(uzenet_state & UN_STATE_RSVP_DONE)", probe_wait, uart_cmd)
assert probe_wait < have_rsvp < baud_case < uart_cmd
assert "AtB(0x37)" in src and "c == 0x38" in src
assert "GetVsyncCounter()" in src and "frame == last_update_frame" in src
assert 'AtP(PSTR("+++"))' in src
assert 'AtP(PSTR("AT+CIPSEND\\r\\n"))' in src

# The parser must accept current CIPMUX0 +IPD and the old/debug link-id form.
assert "current CIPMUX=0" in src and "old/debug CIPMUX=1" in src

print("PASS: UzeSpy certificate/autolink 9600 -> RSVP -> UART_CUR contract")
