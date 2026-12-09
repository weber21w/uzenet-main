# UzeNet Radio v5 pairing

The Radio sidecar and Uzebox Radio client are a paired pre-release protocol.
Protocol v5 requires `Hello 5 03FF` and the complete 0x03FF capability set; there
is intentionally no compatibility mode for earlier development clients.

The Room login itself is certificate-based. UNTool owns persistent Wi-Fi,
preferred-host, certificate, and 9600-baud configuration. The Radio ROM sends
only its certificate-only Room probe before the Radio v5 handshake.

For recovery, `Ping` must return OK/`PONG`. A client that receives PONG restarts
only its station source. A missing PONG indicates a deeper Room/TLS/autolink
problem and the client may ask the ESP extension to reopen the saved SSL link.

The client repository contains `tools/check_server_contract.py`; run it against
this directory's `uzenet-radio-protocol.h` whenever either side changes.
