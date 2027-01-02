# UzeNet Phone Gateway (`uzenet-phone`)

`uzenet-phone-server` is a zero-local-bridge server-side SIP/VoIP gateway that bridges **UzeNetPhone** (real Uzebox + ESP8266 or CUzeboxEX) to real PSTN / mobile phone numbers through **VoIP.ms** or any standard SIP provider.

## Architecture

- **Control plane (`TUNNEL_PHONE = 12`):** Runs over the console's existing authenticated TLS `uzenet-room` connection (`uzenet-room` ↔ `/run/uzenet/room.sock` ↔ `uzenet-phone-server`). No separate login or local bridge required.
- **Media plane (UDP port `57431`):** Accepts UzeNet Voice `'U','V'` datagrams (`UN_VOICE_CODEC_ULAW8`, `ADPCM4`, or `PCM8`) keyed by a CSPRNG 32-bit `session_token` issued over Tunnel 12, resamples `7,867 Hz ↔ 8,000 Hz`, and bridges directly to SIP **RTP PCMU (G.711 µ-law, PT 0)** + **RFC 4733 DTMF (PT 101)**.
- **Zero external SIP library dependencies:** Pure C RFC 3261 SIP UAC (with MD5/SHA-256 Digest auth), SDP, RTP, G.711 µ-law, IMA-ADPCM4, and integer linear resampler — depends only on `libsqlite3`, `libcrypto`, and `pthread`.

## Access Policy & Anti-Abuse

- **Guests:** Strictly denied PSTN calling at both `uzenet-room` and `uzenet-phone-server`.
- **Registered users (default shared trunk):** Get a configurable daily calling allowance (default **5 minutes/day UTC**, max **3 minutes/call**, NANP `1NXXNXXXXXX` allowlist with automatic blocklist for `911`, `988`, `411`, `1900`/`1976`, and high-cost Caribbean toll-fraud NPAs, plus concurrent call and dial cooldown caps). The gateway also enforces a built-in floor on the shared trunk that admin edits cannot remove: `1900`, the `976` premium exchange and `NPA-555-1212` directory assistance under any area code, every NANP area code outside the US and Canada, the paid or non-geographic area codes (`456`, `500`, `52x`, `533`, `544`, `566`, `577`, `588`, `600`, `622`, `700`, `710`, `880`-`882`) and the reserved ones (`N9X`, `37X`, `96X`). The default admin blocklist also stops the Pacific US territories (Guam `671`, Northern Marianas `670`, American Samoa `684`), which bill like international calls; an admin may remove those. An empty allow list means NANP-only, never "any number". Usage is written while a call is up (at answer and every 15 s), so a crash or kill cannot make a call free; a call cut off that way shows as `interrupted` in the call log. A user who is suspended, loses `phone.use`, or whose shared trunk is switched off is cut off at the next checkpoint.
- **Personal BYO SIP:** Registered users can enter their own SIP server, username, password, and Caller ID on `/account.html` to call on their own plan without shared-trunk daily limits. Passwords are encrypted with HMAC-SHA256 + SHA256-CTR (`UZENET_SESSION_SECRET`) and never returned in plaintext. If a saved password cannot be decrypted (for example after the session secret changes), the call fails with "no trunk"; it never falls back to the shared trunk. The SIP server must be a public host: loopback, private, link-local and CGNAT addresses (and `localhost`, `.local`, `.internal`, `.lan`, `.home.arpa` names) are refused when saving, and the gateway checks again where the name resolves at dial time.
- **No 911 / Emergency Calls:** UzeNetPhone is not an emergency service and always blocks `911`/`1911`/`988`.

## VoIP.ms Quick Setup (Admin)

1. Create a VoIP.ms sub-account (`Sub Accounts → Create Sub Account`) using **SIP**, choose your nearest POP (e.g. `chicago1.voip.ms`), set **Allowed Codecs = ulaw**, and set a strong SIP password.
2. In VoIP.ms sub-account settings, restrict international calling (e.g. US/Canada only) and set a low per-minute / daily spend cap as an extra billing safety net.
3. Open **UzeNet Admin (`/admin/`) → UzeNet Phone — Shared SIP trunk (VoIP.ms)**, enter your POP hostname, sub-account username, password, Caller ID, and daily limit, switch **Shared trunk** to **Enabled**, and click **Save shared trunk**.
4. Open UDP port `57431` (UzeNet Voice media) in your firewall if external Uzebox/CUzeboxEX clients connect over the internet. (If the server is behind NAT, set `UZENET_PHONE_PUBLIC_IP` in `/etc/uzenet/phone.env`.)

## Call Integrity

Each call's SIP and RTP sockets listen on every interface, so the gateway only accepts traffic from the parties of the call:

- **SIP responses** must come from the exact address the INVITE went to and carry this call's Call-ID and From tag. **Requests** (BYE, re-INVITE, UPDATE, OPTIONS, INFO) must come from the carrier's host and belong to the dialog. Anything else is dropped (the first few are logged).
- **Carrier RTP** must come from the address in the carrier's SDP (or, once that has been quiet for 2 s, another port on the same host).
- **UzeNet voice (`'U','V'`)**: the 32-bit token is not trusted on its own. The first source is latched; a new port on the same IP takes over only after the old one has been quiet for 2 s (NAT rebinding).
- A call that gets no final answer within `UZENET_PHONE_RING_TIMEOUT_SEC` (default 45 s) is cancelled, even if the carrier sent `100 Trying`.
- re-INVITE/UPDATE get `200 OK` with our SDP, so carrier session timers do not drop long calls.

Environment settings (in `/etc/uzenet/phone.env`):

| Variable | Default | Meaning |
|---|---|---|
| `UZENET_PHONE_PUBLIC_IP` | auto | Address put in SIP/SDP when behind NAT |
| `UZENET_PHONE_UDP_PORT` | `57431` | UzeNet voice UDP port |
| `UZENET_PHONE_RING_TIMEOUT_SEC` | `45` | Give up on an unanswered call after this long |
| `UZENET_PHONE_CHECKPOINT_SEC` | `15` | How often an active call's usage is written and the caller re-checked |
| `UZENET_PHONE_IDLE_SEC` | `25` | End an active call when the console sends no audio this long |
| `UZENET_PHONE_COOLDOWN_SEC` | `5` | Minimum gap between shared-trunk calls per user |
| `UZENET_PHONE_ALLOW_PRIVATE_BYO` | unset | `1` lets personal trunks use private addresses. **Local tests only.** |

## Build & Test

```bash
make all
make test
```
