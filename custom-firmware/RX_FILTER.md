# Universal feature flags and station receive filtering

The ESP8266 build supports a volatile bitmap in normal AT command mode:

```
AT+F=01
AT+F?
AT+F=1F
AT+F=FF
AT+F=0000
```

The argument is always hexadecimal: one to four digits, without a prefix or
quotes. `AT+F=10` selects bit 4 (hex 0010), not decimal 10. The wire field has room
for 16 flags; the ESP8266 currently implements bits 3FFF. Unassigned bits return
ERROR. Commands end with CRLF, as with the existing AT commands.

| Bit | Meaning when set |
| --- | --- |
| `01` | Monitor group frames without enabling a drop category |
| `02` | Drop group UDP to mDNS port 5353 |
| `04` | Drop group UDP to SSDP port 1900 |
| `08` | Drop group UDP to LLMNR port 5355 |
| `10` | Drop group UDP to NetBIOS ports 137/138 |
| `20` | Drop IPv4 broadcast UDP, including named discovery categories |
| `40` | Drop IPv4 multicast UDP, including named discovery categories |
| `80` | Drop IPv6 multicast UDP, including named discovery categories |
| `100` | Disable IPv6 input/output and pause ND, MLD, DHCPv6 and reassembly timers |
| `200` | Suspend the SDK mDNS discovery timer and reject new mDNS queries |
| `400` | Suspend periodic gratuitous ARP and suppress self-address ARP requests |
| `800` | Disable SoftAP and reject application attempts to enable it |
| `1000` | Stop active SmartConfig/WPS and reject new provisioning starts |
| `2000` | Stop an explicit scan and reject new application scan requests |

`01` measures traffic without discarding it. `1F` monitors and drops the four
named discovery categories. `FF` enables the original eight packet-filter bits. `3FFE` selects all packet
drops and feature disables, without the separate monitor bit. Any nonzero
mask collects counters. `0` disables filtering and accounting, preserving the
normal receive path. Unknown bits or invalid arguments return ERROR without
changing the current mask. Reboot restores mask 0 and clears counters. There is
no NVS write, implicit Radio detection, or change to a game's default policy.
Programs enabling a filter must disable it or reset the ESP before handing off
to another program that needs group traffic.

`AT+F?` returns only the current four-digit mask, for example `+F:001F`.
`AT+F=?` returns the supported-bit mask, currently `+F:3FFF`.
Diagnostic counters are separate, under `AT+FD?`:

```
+FD:current_mask,supported_mask,group,broadcast,multicast,dropped,protected,unclassified
+FCLASS:class,seen,dropped
```

There are seven class rows, in the same order as bits 1 through 7. Counters are
unsigned 32-bit totals and wrap naturally; querying does not clear them. Each
counter is read atomically, but rows are an observational snapshot rather than
a transaction with the receive task.

Filtering is applied only in the station receive callback, before pbuf
allocation and TCP/IP queueing. A dropped driver buffer or heap buffer is
released exactly once. With only the original low eight bits, SoftAP provisioning, TLS/TCP, ordinary
unicast traffic, ARP, EAPOL, DHCPv4/v6, IGMP and ICMPv6 control traffic retain
their existing paths. Explicit IPv6 disable additionally drops all IPv6
Ethernet frames, including unicast and control traffic, before pbuf allocation;
its drops increase the total dropped counter but not the seven UDP class rows. Unknown Ethernet types, malformed or
truncated headers, fragmented datagrams, and unsupported extension chains pass
through to the existing stack. One or two VLAN tags and bounded IPv6 extension
headers are understood. The filter never parses application payloads.

This is a software receive filter, not a radio/PHY filter. The driver still
receives and decrypts frames, and transmitted frames still consume airtime.
Only Ethernet group-destination frames presented by the station driver are
counted; AP-converted multicast arriving with a unicast MAC destination is not
included. The low-eight-bit receive filter needs no promiscuous mode, Wi-Fi reconnection,
socket closure, power-policy change or radio-register modification.

`tools/check_rx_filter.py --checkout PATH` exercises every bitmap, protected
protocols, VLAN/IP options/extensions/fragments, truncated inputs, random
frames, AT argument validation, counters, and the actual patched SDK callback's
buffer ownership under ASan/UBSan. Hardware filtering and any improvement in
playback require a separate comparison; host tests and packet captures do not
establish that this addresses the observed delivery stalls.

The bare-hex adapter runs only at the pinned AT parser's complete-command
boundary. It does not inspect or rewrite UART streams. It internally supplies
quotes to the stock string-parameter parser, whose synchronous input copy and
ABI are pinned to the verified AT core archive hashes. All other AT commands
retain their original parser input and result. Transparent and binary payloads
never enter this command adapter. Tests cover all 65536 hexadecimal values,
case and terminators, and unchanged invalid/unrelated commands.


The high bits control universal SDK/stack features, independent of ROM identity.
Every flag is independently selectable, volatile, and disabled by default.
UzenetRadio chooses `AT+F=3FFE` during its asynchronous command-mode bootstrap;
other programs retain their own policy. Set bits mean suppress that feature.
This is a complete replacement mask, not a toggle operation. `AT+F=0000` clears
all flags without rebooting the ESP or erasing its saved configuration. The
short form `AT+F=0` remains accepted; use the four-digit form in reset examples.
An unsupported bit, invalid argument or failed policy application returns ERROR.
Radio treats a rejected/missing flag reply as a feature-stage failure and does
not proceed into the audio tunnel on an unconfigured policy.

IPv6 timers are removed on the TCP/IP thread and each is rescheduled once when
cleared. Existing address lifetimes are aged over the pause, stale neighbor
state is cleared and non-loopback addresses repeat DAD. Input and output guards
also cover interfaces created while IPv6 is disabled. mDNS service registrations
remain allocated; clearing its flag resumes the timer. It does not disable
ordinary unicast DNS or implement a nonexistent SSDP/LLMNR background service.
The low-bit filters independently suppress those incoming discovery datagrams.
Gratuitous ARP suppression leaves ordinary ARP resolution and DHCPv4 running.
Do not suspend IPv6 while relying on active IPv6 sockets.

SoftAP mode changes use RAM storage and restore the caller's storage policy.
Clearing the flag restores the saved mode, unless the application selected a
different allowed mode while the flag was held. Provisioning cancellation cannot
be undone: clearing the flag permits new WPS/SmartConfig requests, but never
silently restarts enrollment. API wrappers track starts and stops. Scan control
applies to explicit public API requests; association/reconnection scans internal
to the Wi-Fi driver remain available. These flags do not change TCP_NODELAY,
power saving, beacon inactivity limits, PHY mode, or UDP-game defaults. A failure
leaves the published mask unchanged and attempts to restore mode/timer changes;
a scan or provisioning operation already canceled is not restarted on failure.

`tools/check_feature_policy.py` exercises independent flags, failed applications,
volatile mode changes, provisioning/scan guards, and the actual lwIP timer policy
under native execution and ASan/UBSan. It checks both cyclic and on-demand MLD
configurations, IPv6 lifetime aging and the timer tick wrap. It does not prove a
Wi-Fi reliability improvement; the new binaries still require hardware trials.

Lower-driver investigation: the pinned `libnet80211.a` exposes
`esp_wifi_internal_reg_rxcb` and receive/free-buffer entry points; `libpp.a`
exposes `ppEnqueueRxq` and beacon-handling symbols. These provide starting points
for disassembly, not a verified safe filtering hook. The current receive filter
runs at the first open station Ethernet callback, after the closed driver has
received/decrypted the packet. Espressif's documented promiscuous filters affect
sniffer delivery, not normal station traffic:
https://docs.espressif.com/projects/esp8266-rtos-sdk/en/latest/api-reference/wifi/esp_wifi.html
Further binary analysis could locate an earlier hook, but buffer ownership,
fragmentation, encryption, ARP/DHCP/EAPOL and beacon handling must be established
before using it. No closed-driver binary or radio register was patched here.

Further read-only inspection found `wDev_SetRxPolicy`/`wDev_SetBssid` address
matching code and an earlier decoded-frame path in `ieee80211_deliver_data`.
The latter allocates and copies a host packet before calling the open station
callback. Moving the existing classifier ahead of that copy could avoid more
work, but needs a verified descriptor/ownership/interception contract first.
No general awake-mode hardware multicast/broadcast drop API has been qualified.
The documented `recv_bdata` switch applies to power saving, and promiscuous
filters apply to sniffer delivery. Neither is an equivalent awake station filter.
