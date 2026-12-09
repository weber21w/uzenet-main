# Public server directory

The directory provides opt-in discovery. Listing does not grant federation trust,
share accounts, or allow cross-server matchmaking.

## Administration

Open `/admin/directory.html`. Set the canonical HTTPS origin, public name, and
region, then enable publication. Publication is disabled on new installations.
The stable server UUID lives in `site_settings`; database backups preserve it.
This ID identifies a listing, not a cryptographic trust relationship.

Add another consenting UzeNet server by its canonical HTTPS origin. Up to 32
entries are supported. The core installer enables `uzenet-directory.timer`,
which checks entries 60 seconds after the previous check finishes. Run
`systemctl start uzenet-directory.service` for an immediate check.
Remote servers must publish the manifest below. HTTP 404 removes their cached
public listing. Remove and re-add an entry to accept a changed server ID.

## API and health

* `GET /api/health`: local observations, regardless of publication settings.
* `GET /api/server-info`: schema 1 metadata: UUID, origin, name, region,
  generation timestamp, capabilities, service states, and federation flags.
  Returns 404 when publication is disabled.
* `GET /api/servers`: cached directory with observation/check timestamps.
* `/api/admin/directory`: administrator GET; CSRF-protected PUT configures
  publication, POST adds an origin, and DELETE removes an origin.

States are `online`, `degraded`, `offline`, and `unknown`. Room, radio, and ROM
health uses fresh local runtime snapshots. Enrollment and browser checks only
test local TCP listeners, not protocol correctness or public reachability.
API health means the current request succeeded. UDP and TV remain unknown.

Remote HTTPS checks validate certificates and fetch manifests without redirects.
They measure reachability from this directory host, not from each user.
Remote service health is self-reported. Checks older than 180 seconds become
unknown; failed checks invalidate cached service health. Last successful metadata
can remain visible with an unreachable/unknown label.

## Boundaries

Only HTTPS DNS origins on port 443 are accepted. All resolved addresses must be
globally routable. Connections pin a validated address while TLS verifies the
hostname. Responses are limited to 64 KiB, with socket and body deadlines.
Only documented public fields are retained; no account, certificate, player
address, room detail, or administrative snapshot is exported. The first resolved
address is used; an unavailable IPv6 route can cause an unreachable result.
Systemd bounds each polling run to 300 seconds.

## Federation roadmap

Next: shared game discovery, then separately configured trust and cross-server
matchmaking. Identity should remain scoped to a home server and private keys
remain local. Matchmaking needs a single room coordinator, compatible game and
protocol identifiers, explicit guest policy, scoped authorization, revocation,
and direct UDP/relay selection. Directory membership must never authorize these.

### Delegated trust policy

For each directly trusted server, provide a separate **Trust servers introduced
by this server** option, off by default. With it off, introductions are suggestions
requiring local approval. With it on, accept only signed, unexpired introductions
within locally selected scopes (discovery, identity, or matchmaking). Trusting
identity must not grant administrative access or permission to publish software.

Initially allow one delegation hop only. A local explicit denial always wins;
an introduced server cannot override it or delegate further. Show the introducer,
reason, scope, expiry, and effective trust in the admin UI. Removing the introducer's
trust invalidates grants that depend on it; independent direct grants remain.
Bound introduction counts, deduplicate IDs, and reject cycles. Key rotation,
revocation, and treatment of existing matches need protocol definitions before
this setting can authorize traffic. This is a planned policy, not implemented
federation authorization.

### Hosting link

Every installation's website includes `/host.html` and `/install-server.sh`.
The script clones or fast-forwards the official repository's main branch and
executes the core installer. It refuses dirty checkouts, wrong origins, and
non-fast-forward updates. At publication time the GitHub repository contains only
its license; the download page states this and the script stops if the installer
is absent. Publish the reviewed server source before advertising working setup.

### FujiNet interoperability

FujiNet's lobby supports platform-specific clients and shared game servers:
https://github.com/FujiNetWIFI/fujinet-lobby/blob/main/server/README.md

An Uzebox client should implement each game's actual server protocol; sharing
a directory or porting its graphics alone does not create cross-platform play.
Start with one game and a locally hosted game server, then test with an existing
FujiNet client against the same server. Record protocol/version compatibility,
transport, resource requirements, and source/asset licensing for each candidate.

Coordinate with the lobby and game-server operators before using their public
infrastructure for development or adding production traffic. Prefer hosting
compatible game servers ourselves and making them discoverable to both communities
with operator agreement. Use one cached directory fetch per UzeNet server,
conditional requests where supported, jitter and exponential backoff, and respect
Retry-After. Set refresh intervals with the upstream operator; do not assume our
own one-minute UzeNet polling interval is appropriate. Do not mirror ROMs or assets
without checking redistribution permissions. No public FujiNet game servers are
polled or registered by this implementation.

## Validation

Run `python3 uzenet-api/tests/test_server_directory.py` for API authorization,
privacy, freshness, opt-out, identity pinning, and private-address rejection.
Run `node uzenet-site/test_directory_ui.js` with Playwright and Edge installed
for browser rendering, stale-display removal, and administrator publication.
