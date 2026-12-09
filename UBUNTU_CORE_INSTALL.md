# UzeNet server deployment

This deployment installs:

- `uzenet-identity`: SQLite-backed account/certificate identity
- `uzenet-room`: public TLS Room and Radio tunnel on TCP 34567, plus gameplay UDP
- `uzenet-radio`: private Radio search/stream sidecar
- `uzenet-lichess`: private Lichess Board API sidecar on Room tunnel 6
- `uzenet-enroll`: forum-invite UNTool enrollment on TCP 34568; optional 34569 root-rotation bridge
- `uzenet-api`: accounts, recovery, administration, and encrypted Lichess-token storage
- Caddy: the HTTPS account/recovery website

Ubuntu Server 22.04, 24.04, and 26.04 LTS are supported. For a fresh install,
24.04 LTS is the conservative choice; upgrading solely for UzeNet is not needed.

## Router and firewall

Forward these ports to `192.168.1.134`:

| Public port | Protocol | Internal target | Purpose |
| --- | --- | --- | --- |
| 34567 | TCP | `192.168.1.134:34567` | TLS Room login and Radio tunnel |
| 34567 | UDP | `192.168.1.134:34567` | UzeNet gameplay |
| 34568 | TCP | `192.168.1.134:34568` | UNTool invitation enrollment |
| 34569 | TCP | `192.168.1.134:34569` | Temporary enrollment root-rotation bridge only |
| 443 | TCP | `192.168.1.134:443` | Registration and account website |
| 80 | TCP | `192.168.1.134:80` | HTTPS certificate issuance and renewal |

TCP and UDP can share port 34567 because they are separate transport
protocols. Do not forward ports 5000 or any Unix socket under `/run/uzenet`.

When UFW is active:

```sh
sudo ufw allow 34567/tcp comment 'UzeNet Room'
sudo ufw allow 34567/udp comment 'UzeNet gameplay'
sudo ufw allow 34568/tcp comment 'UzeNet enrollment'
# Only during an enrollment-root rotation overlap:
# sudo ufw allow 34569/tcp comment 'UzeNet enrollment CA rotation'
sudo ufw allow 443/tcp comment 'UzeNet website'
sudo ufw allow 80/tcp comment 'Lets Encrypt'
sudo ufw status
```

## Install

Confirm `uzenet.ddns.net` resolves to the router and forwards TCP 80 before
running the installer:

By default the installer also obtains HTTPS for `www.HOSTNAME` and redirects
it to the primary hostname, preserving the path and query string. Both DNS
names must point to the server before installation. The dynamic-DNS examples
below use `--no-www` because those providers may only offer one hostname.

```sh
cd uzenet-master
sudo ./install-uzenet-core.sh \
  --domain uzenet.ddns.net \
  --no-www \
  --cert-email YOUR_CERTIFICATE_NOTICE_ADDRESS
```

The `--cert-email` value is used only by Let's Encrypt for certificate notices. It
is not stored on UzeNet accounts and is not used to send account email.

Production account creation is invitation-only. On an interactive terminal, the
installer asks whether to configure Cloudflare Turnstile for web account
recovery. If accepted, it prompts for the public site key and reads the private
secret with terminal echo disabled. `--no-turnstile-prompt` defers web recovery
verification; it does not change invitation enrollment.

On a reinstall, if both Turnstile keys already exist in `/etc/uzenet/api.env`
for the requested hostname, the installer offers to reuse them and defaults to
**Yes**. It never displays either key. A noninteractive reinstall reuses matching
existing keys automatically. Choosing **No** launches the hidden-key prompt to
replace them. Existing keys for a different hostname are never silently reused.

For unattended installation, keep the secret out of the command line and shell
history by putting it in a root-readable file:

```sh
sudo ./install-uzenet-core.sh \
  --domain uzenet.ddns.net \
  --no-www \
  --cert-email YOUR_CERTIFICATE_NOTICE_ADDRESS \
  --turnstile-sitekey YOUR_PUBLIC_SITE_KEY \
  --turnstile-secret-file /root/uzenet-turnstile.secret
```

The installer generates private HMAC/session secrets, initializes
`/var/lib/uzenet/accounts.db`, runs regressions, obtains the certificate,
and enables the supported core services, including invitation enrollment. Existing `/etc/uzenet/api.env` secrets and
the account database are preserved when the installer is run again. A rerun
explicitly restarts each core service so updated binaries and configuration
values take effect immediately. After restarting, the installer verifies the core services and checks the running API's invitation/recovery state against
`/etc/uzenet/api.env`.

The installer also tries the public HTTPS hostname from the server. Failure of
that non-critical check does not fail installation because many home routers
lack NAT loopback. It instead prints split-DNS guidance and a `curl --resolve`
command for testing the LAN path while retaining the correct TLS hostname.

The web configuration requires browsers to revalidate static files, and the
registration/recovery scripts use versioned URLs. This prevents a reinstall
from leaving an older cached JavaScript client paired with the updated server.

## Issue an invitation and enroll UNTool

The supported installer writes `UZENET_REGISTRATION_MODE=invite`, so the public
web registration endpoint is disabled. Create a forum/PM invitation locally:

```sh
sudo uzenet-account invite DISPLAY_NAME
```

PM the displayed `UZEN-....` code to the approved user. The user configures
Wi-Fi in UNTool and enters that code under **Enroll / Repair UzeNet**. UNTool creates
the account, receives and flashes its client credential, then activates the
account by proving the new certificate to UzeNet. The user writes down the
one-time recovery code shown by UNTool.

The installer creates the public trust image required by UNTool at:

```text
/etc/uzenet/enrollment/UZCA.BIN
```

Copy only `UZCA.BIN` to the SD-card root. Never distribute the neighboring CA
or enrollment-server private keys. See `UZENET_ESP_ENROLLMENT.md` for the full
state machine and security model.

List or revoke invitations with:

```sh
sudo uzenet-account invites
sudo uzenet-account invites --all
sudo uzenet-account invite-revoke INVITE_ID
```

## Enable web recovery

Cloudflare Turnstile is optional for enrollment but recommended for web account
recovery. Configure it with:

```sh
sudo uzenet-configure-turnstile
```

This updates `/etc/uzenet/api.env` without changing the production
`UZENET_REGISTRATION_MODE=invite`. `/recover.html` then accepts the account
display name, recovery code, a new web password, and Turnstile. Recovery rotates
the recovery code and displays its replacement once.

Every account automatically receives the safe built-in permissions:

- Rooms, Radio, chat, gameplay, and matchmaking
- Lichess chess
- Sideload/files and the global ROM updater
- ROM downloads and score submission

SSH, phone, external proxy, developer-upload, and administrative permissions
are not granted. The core installer does not install or expose the SSH, IRC,
Lynx/web-proxy, or other external proxy services.

Web passwords use scrypt. Invitation and recovery codes are HMAC-hashed and never stored in cleartext.

To enable the dedicated chess client, create a Lichess personal access token
with only `board:play` and paste it into the Lichess section of the Account
page. UzeNet validates it and stores authenticated ciphertext; it never
displays the token again.

The server administrator can also configure one shared fallback account for
players who have not connected a personal token:

```sh
sudo uzenet-account lichess-default set
sudo uzenet-account lichess-default status
sudo uzenet-account lichess-default remove
```

`set` reads the token with a hidden prompt. For an automated setup, put the
token in a root-readable file, run
`sudo uzenet-account lichess-default set --token-file /path/to/token`, then
delete the file. Use a dedicated Lichess account rather than an administrator's
personal account. Personal tokens always take priority. Because the fallback
represents one Lichess identity, it supports only one seek or live game at a
time and always creates casual games. Other players receive a shared-account
busy response until it is free.

Lichess uses the existing TLS Room connection, so no additional router port is
required.

## Account administration

```sh
sudo uzenet-account list
sudo uzenet-account suspend Player_One
sudo uzenet-account activate Player_One
sudo uzenet-account grant Player_One admin.access
sudo uzenet-account revoke Player_One radio.use
sudo uzenet-account logins --limit 100
sudo uzenet-account audit --limit 100
sudo uzenet-account lichess-default status
```

The security audit is append-only in normal UzeNet operation. It permanently
records signup, successful and failed website login, successful and failed
Room/device-code login, recovery, recovery-code rotation, and device-code
management events with the source IP address. Failed website-login records
retain the attempted display name.

An hourly `uzenet-geoip.timer` enriches public IP addresses through the free
HTTPS IPWhois endpoint. Results are cached by IP for 24 hours, so repeated
logins and signup attempts do not repeat the external lookup. The first new
event after the daily freshness window gets a refreshed snapshot; older audit
rows retain the GeoIP data captured for their own time. Private and LAN
addresses are marked as such without an external request. GeoIP is approximate
and may identify an ISP gateway or VPN rather than the user's physical
location. A lookup failure never blocks account activity and is retried after
24 hours.

To enrich pending records immediately:

```sh
sudo systemctl start uzenet-geoip.service
sudo uzenet-account logins --limit 100
```

The service sends each previously unseen public IP to `https://ipwho.is/`.
The provider documents a free allowance of 1,000 requests per day; UzeNet caps
each hourly run at 25 (an absolute ceiling of 600 per day) and performs at most
one successful lookup per IP in each 24-hour freshness window.
Change `UZENET_GEOIP_ENDPOINT` in `/etc/uzenet/api.env` if a compatible
provider is used later. The endpoint template must contain `{ip}`.

The Room server requires `room.use` for registered logins and checks the named
permission for every normal service tunnel. Unknown or privileged tunnels are
denied by default.
Suspending a user or revoking an enrolled device prevents its next certificate login
immediately. Existing live sessions end when disconnected or the service is
restarted.

## Backup, restore, and ROM integrity

The core installer creates `/var/backups/uzenet` mode `0700` and installs the
root-only maintenance aliases. Before an upgrade or ROM-release batch, run:

```sh
sudo uzenet-integrity
sudo uzenet-backup
```

A backup uses SQLite's online backup API and copies the exact retained ROM
releases referenced by that database snapshot. The archive contains server
secrets and is mode `0600`. To inspect a backup without changing the server:

```sh
sudo uzenet-restore /var/backups/uzenet/uzenet-backup-....tar.gz
```

Restore is verification-only unless `--apply` is explicitly supplied. A live
restore takes another pre-restore backup, stops the core services, swaps the
persistent state, verifies SQLite and every retained ROM, automatically rolls
back failed swaps, and restarts services in dependency order. See
[`BACKUP_RESTORE.md`](BACKUP_RESTORE.md) for disaster-recovery and orphan-file
reconciliation details.

## Verify

```sh
systemctl --no-pager --full status \
  uzenet-identity uzenet-room uzenet-radio uzenet-roms uzenet-lichess uzenet-api caddy
systemctl --no-pager --full status uzenet-geoip.timer
sudo ss -lntup | grep -E ':(80|443|34567)\b'
journalctl -u uzenet-identity -u uzenet-room -u uzenet-radio -u uzenet-lichess \
  -u uzenet-api -u caddy -n 150 --no-pager
```

For the supported production enrollment test, issue a forum invitation and
complete it in UNTool. The first certificate-authenticated Room probe is the
proof-of-possession step that activates the account. The software-only
certificate/Room/Radio path can be exercised without hardware with:

```sh
cd uzenet-sim
./run-uzespy-integration-tests.sh
```

### Enrollment certificate lifecycle

Inspect enrollment PKI at any time with:

```sh
sudo uzenet-enrollment status
```

The administration dashboard also exposes enrollment-PKI state, root/leaf days
remaining, client certificates inside the renewal window, and a prominent
DEGRADED warning if the enrollment CA private key is missing.

The enrollment TLS leaf is automatically checked weekly and renewed under the
same long-lived enrollment root when it is within 60 days of expiry. This does
not change `UZCA.BIN`. A root-CA change is an explicit maintenance operation:
`prepare-ca-rotation` starts a temporary TCP 34569 bridge for the new root;
after new SD media has been distributed, `commit-ca-rotation` promotes it to
34568. See `UZENET_ESP_ENROLLMENT.md` before performing a root rotation.
