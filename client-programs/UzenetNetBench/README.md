# UzenetNetBench

A small, headless Uzebox transport test: AVR UART, the installed ESP-AT firmware
in transparent passthrough mode, Wi-Fi, and a local PC listener. It removes Radio,
audio/video work, SD/SPI traffic, Room, and the Internet relay from the bulk path.
It does not replace or reflash ESP firmware.

The default UART setting is Radio's 447443 baud, 8N1. Its serial ceiling is
44,744 bytes/s in each direction, before protocol overhead. The ESP8266's Wi-Fi
maximum is not the ceiling of this UART-connected application. Frames contain
512 payload bytes and 16 framing/CRC bytes, so payload throughput is 512/528 of
the reported wire throughput.

## Build and run

Run from this directory, replacing the address with the PC's reachable LAN IPv4:

```sh
python3 build.py --host 192.168.0.103
python3 server.py --bind 192.168.0.103 --port 18081 --output /tmp/netbench-tcp
```

Start the listener before booting the test ROM. Deploy only the generated
`build/tcp-192_168_0_103-18081-447443-radio/NETBENCH.UZE`.
**It is one padded `.uze` containing its dependency payload, packed using
`dependency=`. No separate runtime data file belongs on the SD card.**
The current direct-ISP bench uses a verified backup/restore controller instead
of the SD card; use its hardware ledger and qualified programming procedure.
Do not run a second programmer or analyzer concurrently.

The ROM has no video interface. CRC-checked progress and completion records
appear on PB7, sampled as logic-analyzer D5 on the present fixture, at roughly
9600 baud, 8N1. A PC result alone is insufficient evidence of full hardware
qualification; the controller compares PC and independent GPIO records.

Options include `--baud 115200`, `--tls`, and `--stock-features`. The last option
omits Radio's `AT+F=3FFE` feature mask; it still uses the installed custom firmware
and is not a stock-firmware comparison. Builds have separate output directories.
`--feature-mask HEX` selects an explicit volatile mask. `--tag NAME` gives an
experimental build its own directory without overwriting another image.

`--udp` builds a fixed-peer UDP passthrough comparison, served by
`python3 udp_server.py --bind PC_IPV4 --output NEW_DIRECTORY`. It counts
CRC-valid unique datagrams, missing datagrams, duplicates and arrivals beyond
an unfilled sequence gap, for up to 4096 download blocks. Missing frames make
the transfer fail after its bounded receive timeout. The GPIO summary records
the last active receive time separately from that final silence interval.

For a TLS comparison, build with `--tls` and start the listener with
`--cert /path/to/temporary-local.crt --key /path/to/temporary-local.key
--client-certificate`. The test temporarily selects ESP client-certificate slot 0
without verifying the local test server. The PC requires a client certificate,
accepts its self-signed chain, and records its public fingerprint. This is a local
test of public diagnostic data, not an identity authorization service. TLS is
restricted to version 1.2. Two frames are written per data record (1056 bytes),
with a smaller final record when needed, to exercise ESP receive-buffer resizing.
Host TLS tests pass; the physical TLS matrix has not been run because the local
plain-TCP test already reproduced a stall.

The default matrix runs downloads at 24, 32, and 40 KB/s, a 28 KB/s two-minute
soak, an unpaced download, an unpaced upload, and simultaneous 28 KB/s download
with 16 KB/s upload. KB means 1000 bytes. Rates are measured from bytes confirmed
by the receiver, using AVR elapsed time. Every frame has sequence and CRC32
checks; the PC also checks every uploaded payload against the generated pattern.
UART overruns, malformed data, missing bytes, CRC errors, disconnects, and
timeouts cannot pass. Maximum receive gaps are measured at the UART interrupt.

## Interpreting results

A passing local TCP test shows that the minimal AVR/ESP/Wi-Fi path can sustain
the tested load on this LAN. It does not clear Radio's interrupt/buffering work,
TLS, the hotspot's Internet route, or Room's relay implementation. A failing test
must first distinguish test-program CPU/UART errors from ESP or TCP stalls.
The first two bring-up attempts were rejected as fixture failures for that reason.

The AVR temporarily changes runtime baud/connection settings after `SYSSTORE=0`.
It does not provision Wi-Fi or modify the ESP flash image. A normal ESP reset
returns to the saved profile. The initial hardware controller normally restores
and verifies the original entire AVR image, EEPROM, fuses and lock bits,
including a post-boot verification, even when a test fails. Its
`--keep-installed` option retains the verified diagnostic and original recovery
backup/ownership marker, as requested for the current investigation. Never
disable programmer verification.

`build/radio-local-netbench-20261130/rerun_hardware.py NUMBER` starts another
measurement using a checked read-only ISP signature operation to reset the
installed diagnostic. It neither rewrites the ROM nor restores Radio. It starts
bounded `dumpcap` and logic captures before the reset, requires a CRC-checked
GPIO idle report, and retains hardware ownership after stopping its processes.
`--mss 528`, `--download-rate 24000`, `--upload-rate 24000`, and
`--settle-seconds 20` support individual comparisons. A diagnostic replacement
with `--build ABSOLUTE_BUILD_DIRECTORY` verifies the current image, EEPROM and
fuses before writing only the new diagnostic with the pinned original
bootloader. The original Radio recovery session remains intact.

The installed trace ROM relays numeric diagnostic pages before/after each test.
Those pages can describe a **previous boot**: identify their magic, build and
boot counter before attributing values to the current transfer. The installed
loss-counting revision also relays read-only TLS timing and CIFSR address
output, with chunk CRCs and completeness/truncation checks. It retries startup
connection errors while DHCP finishes. Exact installed sources remain archived.
The close-snapshot revision labels diagnostics by `sample`:0 before transfer,
1 before socket close,2 after the close command and250ms grace. `UZNC01`
separately reports whether CIPCLOSE returned OK; text includes CIPSTATUS.
Do not merge samples1/2 or assume an unsuccessful close freed its buffers.

Use `--logic-rate 250000` on the repeat controller to compare analyzer load;
that rate captures GPIO reports, not the fast data UART. The optional
`--no-udp-checksum` PC diagnostic affects only that IPv4 UDP socket; application
CRC32 checks remain in force. The checksum comparison did not eliminate loss
and is not a recommended production setting.

`--max-outstanding-bytes 2112` is a separate Linux plain-TCP diagnostic. It
uses SIOCOUTQ to cap all queued or unacknowledged data to four528-byte frames,
while retaining the requested pacing rate and negotiated MSS. This tests
whether sender backlog/out-of-order receive pressure amplifies a loss into
long stalls. It reports the maximum observed queue and fails if the cap is
exceeded. It does not change the firmware or prove where a packet was lost.
The option is also available on the repeat controller; UDP/TLS are excluded.

The setup commands use documented ESP-AT
[temporary configuration and TCP/IP controls](https://docs.espressif.com/projects/esp-at/en/release-v2.3.0.0_esp8266/AT_Command_Set/TCP-IP_AT_Commands.html).

## Packet-burst matrix (no analyzer required)

`--burst-matrix RATE` holds the byte rate fixed while varying packet size and
burst length, in forward then reversed order. The AVR measures receive stalls in
its UART interrupt and returns them over TCP (`avr_gaps`), so the PB7 analyzer
record is optional for this comparison:

```sh
python3 build.py --host PC_IPV4 --stock-features --tag packet-burst
python3 server.py --bind PC_IPV4 --burst-matrix 24000 --seconds 10 --output NEW_DIRECTORY
```

Every burst fits the ESP's 5760-byte TCP window. Stalls only in many-packet
bursts (10x528, 36x144) implicate a packet-count limit such as lwIP's six-entry
socket mailbox. Equal stalls at 4x1440 implicate bytes, airtime or the link.
Use `over_300ms` and `over_1s`: idle time between bursts creates ordinary gaps
below about 240ms at 24000 B/s. Retransmission counts are supporting evidence
only, because Linux can probe after a delayed ACK without any packet loss.

After any plain-TCP run ends, the AVR reconnects and sends the ESP's link records.
Start `python3 link_report.py --bind PC_IPV4 --output FILE` as soon as `server.py`
exits to receive and decode the Wi-Fi disconnect reason.

## Host validation

```sh
python3 -m unittest discover -s tests -v
```

These checks run the actual C protocol core under address/undefined-behavior
sanitizers against the Python TCP listener, compare generated wire bytes with an
independent bitwise CRC reference, test corruption and disconnect failures, and
exercise timer wrap/interrupt timing and GPIO record validation. Local TLS
transport tests require PyOpenSSL and OpenSSL.

## Wi-Fi transmit status diagnostic (Linux)

For a plain TCP download, add `--wifi-tx-status` to the PC listener. It requests
`SO_WIFI_STATUS` reports and writes `wifi-tx-status.jsonl`, containing the
PC-to-access-point acknowledgement result and TCP header metadata. No application
payload is logged. A radio acknowledgement does not prove successful decryption,
forwarding, or delivery to the ESP. Reports may cover only part of the traffic;
match each reported sequence against the packet capture before attributing loss.

This option also enables the TCP timestamp flags needed to propagate the request
on the bench kernel. It changes mac80211's transmit path and is an instrumented
comparison. The default listener behavior is unchanged. In particular, the
rtw88 USB driver's ordinary successful-transmit counters can be synthetic;
those counters alone cannot establish radio delivery.
