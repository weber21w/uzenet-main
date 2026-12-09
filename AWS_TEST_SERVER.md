# UzeNet test server on AWS Lightsail

This walkthrough deploys the current local core source, including UNTool
browser pairing. It does not assume GitHub contains the latest local changes.
Use a separate test hostname and fresh server so existing players are unaffected.

**Validation status (2026-10-20):** deployed successfully on Ubuntu 24.04.4
in Lightsail Northern Virginia. All installer regressions passed; all nine core
services are active and `uzenet-integrity` passed. Public HTTPS `/pair.html`
returns 200 with trusted TLS. The final source manifest matches all 444 deployed
source/assets. UNTool was built with this server's public trust roots.
Hardware enrollment and two-player gameplay remain unverified. An additional
live enrollment probe was blocked by automatic tool approval review.

Ubuntu's optimized build exposed two test cleanup calls that ignored `system()`
results and a Radio IPv6 strict-aliasing bug. Cleanup results are now checked;
address structures are read using `memcpy`, preserving all URL safety checks.
The existing regression suite passes with normal optimization and warnings.

## 1. Choose the server and hostname

Use Amazon Lightsail, Linux/Unix, **OS only: Ubuntu 24.04 LTS**, public IPv4,
2 GB RAM, with instance name `uzenet-test`. Deployed region: Northern Virginia (`us-east-1`),
or a region close to the test players. This is a starting capacity for a small
test group, not a measured concurrency guarantee; Radio transcoding can need
more CPU than matchmaking.

AWS currently lists the 2 GB IPv4 Linux bundle at **USD 12/month**, before
taxes, optional snapshots, excess transfer, and domain costs. Confirm the price
in the creation screen. Do not count on promotional credits. See
[AWS bundle specifications](https://docs.aws.amazon.com/lightsail/latest/userguide/amazon-lightsail-bundles.html).

Have these ready:

- An AWS account with Lightsail access and MFA.
- A DNS hostname you control, such as `test.example.com` (replace all examples).
- A certificate-notice email address.
- An SSH key whose private half stays on your PC.

Use a short hostname: `https://HOSTNAME/pair.html` must fit in 64 ASCII
characters for the current console QR payload. Use the same hostname for
Room, enrollment, and the website. Keep the test server's trust roots and
accounts separate from production.

## 2. Create the instance, static IP, and DNS

In the [Lightsail console](https://lightsail.aws.amazon.com/), create the instance
with the choices above and your SSH public key (or download the regional
Lightsail private key through AWS). Do not paste private keys into chat.

Allocate a static IPv4 address named `uzenet-test-ip` and attach it to the new
instance. Add a DNS **A** record for the test hostname pointing at that address.
If using Cloudflare DNS, select **DNS only**: the Room/enrollment TCP ports
must reach the server directly. Leave AAAA unset unless IPv6 is also configured
and tested. No home-router port forwarding is needed for this AWS server.
See [AWS static IP instructions](https://docs.aws.amazon.com/lightsail/latest/userguide/lightsail-create-static-ip.html).

In the instance's Networking tab, set the IPv4 firewall:

| Protocol/port | Source | Purpose |
| --- | --- | --- |
| TCP 22 | Your administrator public IP `/32` | SSH |
| TCP 80 | All IPv4 | Certificate issuance/renewal |
| TCP 443 | All IPv4 | HTTPS website and browser approval |
| TCP 8443 | All IPv4 | Direct native TLS browser gameplay |
| TCP 34567 | All IPv4 | TLS Room/game connection |
| UDP 34567 | All IPv4 | Gameplay |
| TCP 34568 | All IPv4 | UNTool enrollment |

Remove any default unrestricted SSH rule. AWS provides an additional checkbox
to allow Lightsail browser SSH alongside a restricted SSH rule. Leave port
34569 closed except during a planned enrollment-root rotation. Do not expose
port 5000, private sidecars, or database ports. If IPv6 is enabled, review its
separate firewall as well. See [AWS firewall instructions](https://docs.aws.amazon.com/lightsail/latest/userguide/amazon-lightsail-editing-firewall-rules.html).

## 3. Prepare and upload the current source

From WSL Ubuntu on the development PC:

```sh
cd /mnt/c/uzenet-master
python3 tools/build_core_source_bundle.py build/uzenet-core-aws.tar.gz
tar -tzf build/uzenet-core-aws.tar.gz
```

The helper selects core source/assets, normalizes text to LF, includes a SHA-256
manifest, excludes build trees and certificate/key files, and refuses embedded
PEM private keys. Review the listing before upload. It refuses to overwrite an
existing archive; use a new release filename for later deployments. Do not use
the old whole-directory upload script: this workspace contains local credentials
and unrelated outputs. This archive deliberately omits AVR ROMs and firmware
SDKs; those are built on the development PC.

Keep the SSH private key on WSL's Linux filesystem with mode 600. Set these
variables to your real values, then upload:

```sh
SERVER_IP=203.0.113.10
SSH_KEY="$HOME/.ssh/uzenet-test.pem"
chmod 600 "$SSH_KEY"
scp -i "$SSH_KEY" build/uzenet-core-aws.tar.gz "ubuntu@$SERVER_IP:~/"
ssh -i "$SSH_KEY" "ubuntu@$SERVER_IP"
```

Verify the host fingerprint using the instance's trusted browser SSH session
(`sudo ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub`) before accepting the
first local SSH connection.

## 4. Install on the Ubuntu instance

On the server, check DNS first; it must return the static public address:

```sh
getent ahostsv4 test.example.com
mkdir -p ~/releases/aws-test-01
tar -xzf ~/uzenet-core-aws.tar.gz -C ~/releases/aws-test-01
cd ~/releases/aws-test-01/uzenet-core
sha256sum -c SOURCE_SHA256SUMS
sudo bash install-uzenet-core.sh \
  --domain test.example.com \
  --cert-email your-address@example.com
```

The installer installs dependencies, compiles and tests core services, creates
the private runtime/enrollment CAs, obtains HTTPS certificates, and enables
systemd services. Keep its output as the deployment log, but do not publish
account invitation/recovery codes or `/etc/uzenet/api.env`.

Configure Turnstile when prompted if testing browser account recovery. This
does not enable open registration: account creation remains invitation-only.
You can defer it with `--no-turnstile-prompt` and configure it later using
`sudo uzenet-configure-turnstile`.

Lightsail's firewall filters public traffic. If enabling UFW too, allow SSH
from your administrator IP and the public ports in the table **before** enabling
it, and verify a second SSH connection before closing the first.

## 5. Verify the deployed services

```sh
sudo systemctl is-active uzenet-identity uzenet-room uzenet-radio \
  uzenet-roms uzenet-score uzenet-lichess uzenet-api uzenet-enroll caddy
sudo ss -lntup
sudo journalctl -u uzenet-room -u uzenet-enroll -u uzenet-api -n 100 --no-pager
curl --fail --silent --show-error https://test.example.com/pair.html >/dev/null
sudo grep '^UZENET_PAIR_URL=' /etc/uzenet/api.env
sudo uzenet-integrity
```

Expect every listed service to be active, the pairing page to load over trusted
HTTPS, and `UZENET_PAIR_URL=https://test.example.com/pair.html`. Inspect listeners
against the firewall table. Run the HTTPS check from your PC too; a successful
server-local check does not verify the public firewall. Room uses its private
runtime CA and mutual TLS; a generic browser or unauthenticated `openssl`
connection is not a successful Room login test.

## 6. Build the matching one-file console installer

On the server, export **only the public trust image**:

```sh
sudo install -o ubuntu -g ubuntu -m 0644 \
  /etc/uzenet/enrollment/UZCA.BIN /home/ubuntu/UZCA.BIN
```

Back in local WSL, with `SERVER_IP` and `SSH_KEY` set as above:

```sh
mkdir -p /mnt/c/uzenet-master/build/aws-test
scp -i "$SSH_KEY" "ubuntu@$SERVER_IP:~/UZCA.BIN" \
  /mnt/c/uzenet-master/build/aws-test/UZCA.BIN
cd /mnt/c/uzenet-master/client-programs/UNTool/default
make -j4
make sd-release UZCA=/mnt/c/uzenet-master/build/aws-test/UZCA.BIN
```

If `UNTool-SD` already exists, preserve/rename that previous output first; the
release tool intentionally refuses to replace it. Copy the resulting
`UNTool-SD/UN_TOOL.UZE` to the SD card. Do not use the earlier `SD-LOCAL-TEST`
installer for AWS: it trusts different CAs. Remove a stale card-root `UZCA.BIN`
override or replace it with this server's public image. Never export CA private
keys, enrollment bundles, `server.key`, or the account database to the card.

## 7. Establish accounts, then test pairing and games

For public web signup with email verification, follow [Resend setup](SIGNUP_EMAIL.md).
Keep invitation mode until the provider, Turnstile, and updated code are configured.

For the first account, run `sudo uzenet-account invite Player_One` on the server
and use UNTool's **Enroll with invite code** flow. Select this test hostname,
configure Wi-Fi, enroll, and save the displayed recovery code. The account
activates after the console proves its client certificate.

Browser pairing currently requires an **already active account**. It does not
bypass invitation-only registration. To establish browser access, use the
existing account recovery flow with its recovery code and configured Turnstile,
then sign in. `Register with phone / PC` on another device displays both a QR
code and a readable text URL with an eight-character TV code. Open either,
sign in, compare the code, and explicitly approve. The new device should finish
installing its credential and connect to Room. Repeat with a separate account
for the second player; two devices on one account are not two player identities.

Test UzeSpy connection, two SFA2 clients matchmaking and playing, reboot/reconnect,
expired pairing, cancellation, interrupted enrollment, and revoked credentials.
For emulator testing, select each player's separate client certificate/key and
the matching server trust configuration; never disable TLS verification to make
a failure disappear. Record ROM, emulator, and firmware hashes with results.

## 8. Backups, updates, and ending the test

Run `sudo uzenet-backup` before updating and keep an encrypted off-instance copy.
Backups contain account data and private keys. See [backup/restore](BACKUP_RESTORE.md).
Upload each update into a fresh release directory, verify its manifest, rerun
the core installer with the same hostname, then repeat the health and gameplay
checks. Preserve `/etc/uzenet` and `/var/lib/uzenet`; rebuilding the machine
without its trust roots will invalidate installed clients' trust.

Set a billing budget/alert in AWS. Stopping a Lightsail instance is not a teardown;
check current [Lightsail pricing](https://aws.amazon.com/lightsail/pricing/) for
instance, snapshot, transfer, and unattached static-IP charges. When finished,
save the needed backup, delete the test instance, release its static IP, delete
unneeded snapshots, and remove its DNS record. Do not delete production resources.

## Deployment record

- AWS account/region/instance: 401537511492 / us-east-1a / uzenet-test
- Hostname/static IP: uzenet.us / 54.91.103.195 (`uzenet-test-ip`)
- Ohio instance and static IP: deleted; regional lists verified empty.
- Final source archive: `build/aws-virginia/uzenet-core-deployed-20261020.tar.gz`
- Source archive SHA-256: `6f11b4189b7fa478c006bb68b35f85296caecd16c5fd118f50468b71c56944c0`
- Server install log: `/home/ubuntu/uzenet-install-final.log`
- Source validation: `/home/ubuntu/uzenet-deployed-source-check.log`
- All nine services active; integrity passed; ROM catalog currently empty.
- HTTPS `/pair.html`: 200; `/api/config`: invitation-only, recovery disabled.
- Turnstile and initial player accounts: not configured.
- AWS installer: `build/aws-virginia/UNTool-SD/UN_TOOL.UZE` (4,256,768 bytes)
- UN_TOOL.UZE SHA-256: `80f639d87506819ad1193bd31053aa5f3aff4158fb58d6982b6af73e4ce3c439`
- Hardware enrollment and two-player test: pending

Related: [core installation](UBUNTU_CORE_INSTALL.md),
[browser pairing protocol](client-programs/UNTool/BROWSER_PAIRING.md).

## Public UDP endpoint for custom firmware

Lightsail exposes a public static IP through NAT; Room sees a private interface.
The installer now discovers IPv4 using two independent HTTPS services and checks
that `--domain` resolves to that address. Existing configuration is preserved.
If discovery fails or DNS disagrees, installation stops with an explanation;
use `--relay-ipv4 ADDRESS` for explicit NAT, VPN, or internal-network setups.
The result is saved as `UZENET_UN_RELAY_IPV4` in `/etc/uzenet/room-network.env`.
This is installation-time detection, not dynamic DNS: keep a static IP, or rerun
with an explicit override when the address changes. The core installer loads this optional
file for Room and preserves it on upgrades. Restart `uzenet-room` after changes.
Without this override, custom-firmware tickets can advertise the private IP and
prevent Internet UDP binding and relay fallback. Keep TCP/UDP 34567 open.

Two clients on one PC test protocol correctness, not Internet NAT traversal.
To verify hole punching, put one client on home broadband and another on a
separate network (e.g. mobile hotspot or a remote player), each with a distinct
client certificate. Verify direct-route status and traffic, then block peer UDP
and confirm relay fallback keeps the match running. Same-router peers may depend
on NAT loopback; restrictive NATs can require relay even when punching works
correctly. Do not infer direct routing solely from a successful game.

## www hostname

Point `www` to the same public IP as the primary hostname before running
`install-uzenet-core.sh`. The installer supports both names by default and
requests a certificate for both names. It redirects HTTP and HTTPS requests
for `www` to the primary HTTPS hostname,
preserving paths and query strings. Sign-in cookies stay on the primary host.

Use `--no-www` when only the primary hostname is available, including dynamic-DNS
services that do not let you create a `www` record. Supply that option on later
installs as well. With `--skip-cert`, the existing
certificate must already cover both names. Certbot renews both names using
the HTTP challenge path, which remains available on each hostname.

## Ubuntu workstation maintenance access (2026-11-03)

This workstation now has verified SSH access: `ssh uzenet-maintenance`.
The alias lives in `~/.ssh/config` and uses a dedicated local identity at
`~/.ssh/uzenet_codex_20261103`, user `ubuntu`, and host `uzenet.us`.
The private key stays on this workstation; do not copy its contents into logs,
chat, the repository, or deployment archives. The server restricts this key to
source IPv4 `67.4.17.209`, with forwarding and PTY disabled. If that address
changes, update the source restriction through an already trusted server session.
Passwordless sudo works for maintenance.

The public host key was supplied through the user's existing Lightsail SSH
session. It is pinned in `~/.ssh/known_hosts_uzenet`, fingerprint
`SHA256:IJS6xm3vhUXonjvs5lWEwWD7PqKiAIlKhYXX+edDgFE` (ED25519).
Strict host-key verification remains enabled. The internal hostname is
`ip-172-26-3-228`; use `uzenet.us` for the external connection.

Guest cleanup on this date removed 58 browser and 3 hardware guest accounts,
3 hardware certificate associations, and guest/pairing quota counters. Four
non-guest accounts and audit history were preserved. The pre-cleanup database
backup remains server-side at
`/var/backups/uzenet/accounts-before-guest-cleanup-20261103T090319Z.db`.

