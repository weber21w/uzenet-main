# UzeNet Phone Gateway (`uzenet-phone`)

`uzenet-phone-server` is a zero-local-bridge server-side SIP/VoIP gateway that bridges **UzeNetPhone** (real Uzebox + ESP8266 or CUzeboxEX) to real PSTN / mobile phone numbers through **VoIP.ms** or any standard SIP provider.

## Architecture

- **Control plane (`TUNNEL_PHONE = 12`):** Runs over the console's existing authenticated TLS `uzenet-room` connection (`uzenet-room` ↔ `/run/uzenet/room-svc.sock` ↔ `uzenet-phone-server`). No separate login or local bridge required.
- **Media plane (UDP port `57431`):** Accepts UzeNet Voice `'U','V'` datagrams (`UN_VOICE_CODEC_ULAW8`, `ADPCM4`, or `PCM8`) keyed by a CSPRNG 32-bit `session_token` issued over Tunnel 12, resamples `7,867 Hz ↔ 8,000 Hz`, and bridges directly to SIP **RTP PCMU (G.711 µ-law, PT 0)** + **RFC 4733 DTMF (PT 101)**.
- **Zero external SIP library dependencies:** Pure C RFC 3261 SIP UAC (with MD5/SHA-256 Digest auth), SDP, RTP, G.711 µ-law, IMA-ADPCM4, and integer linear resampler — depends only on `libsqlite3`, `libcrypto`, and `pthread`.

## Access Policy & Anti-Abuse

- **Guests:** Strictly denied PSTN calling at both `uzenet-room` and `uzenet-phone-server`.
- **Registered users (default shared trunk):** Get a configurable daily calling allowance (default **5 minutes/day UTC**, max **3 minutes/call**, NANP `1NXXNXXXXXX` allowlist with automatic blocklist for `911`, `988`, `411`, `1900`/`1976`, and high-cost Caribbean toll-fraud NPAs, plus concurrent call and dial cooldown caps).
- **Personal BYO SIP:** Registered users can enter their own SIP server, username, password, and Caller ID on `/account.html` to call on their own plan without shared-trunk daily limits. Passwords are encrypted with HMAC-SHA256 + SHA256-CTR (`UZENET_SESSION_SECRET`) and never returned in plaintext.
- **No 911 / Emergency Calls:** UzeNetPhone is not an emergency service and always blocks `911`/`1911`/`988`.

## VoIP.ms Quick Setup (Admin)

1. Create a VoIP.ms sub-account (`Sub Accounts → Create Sub Account`) using **SIP**, choose your nearest POP (e.g. `chicago1.voip.ms`), set **Allowed Codecs = ulaw**, and set a strong SIP password.
2. In VoIP.ms sub-account settings, restrict international calling (e.g. US/Canada only) and set a low per-minute / daily spend cap as an extra billing safety net.
3. Open **UzeNet Admin (`/admin/`) → UzeNet Phone — Shared SIP trunk (VoIP.ms)**, enter your POP hostname, sub-account username, password, Caller ID, and daily limit, switch **Shared trunk** to **Enabled**, and click **Save shared trunk**.
4. Open UDP port `57431` (UzeNet Voice media) in your firewall if external Uzebox/CUzeboxEX clients connect over the internet. (If the server is behind NAT, set `UZENET_PHONE_PUBLIC_IP` in `/etc/uzenet/phone.env`.)

## Build & Test

```bash
make all
make test
```
