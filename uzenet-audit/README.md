# UzeNet audit logging

Application producers send metadata through a **nonblocking Unix datagram socket**.
They never write log files, run retention, fsync, or wait for the collector. The
collector has an 8192-record bounded queue and a separate disk writer. Files are
JSONL, rotated daily or at 64 MiB. There is no application payload/audio capture.

## Storage and retention

Edit `/etc/uzenet/audit.json` on the server:

```json
{
  "storage_directory": "/var/log/uzenet/audit",
  "retention_days": 60
}
```

Unspecified settings use defaults. A mounted directory can be selected instead.
Create it owned by `uzenet-audit:uzenet-audit`, mode `0700`, then restart
`uzenet-audit`. For a removable/network mount, add `RequiresMountsFor=/your/path`
to the collector service so a missing mount does not silently use the root disk.
Changing the directory does not move or remove old logs: the operator must migrate
or expire the previous directory separately. Configuration is operator-controlled,
not writable by website users. The installer preserves existing configuration.

Retention runs hourly and deletes only closed files matching the collector's
filename pattern, using their modification time. Default maximum age is 60 days
plus the hourly cleanup interval. Retention is an age limit, **not a disk quota**.
Directory selection is server configuration; there is no browser settings form.

## Inspect and export

```sh
sudo python3 /opt/uzenet/uzenet-audit/auditctl.py status
sudo python3 /opt/uzenet/uzenet-audit/auditctl.py export --user-id 123
sudo python3 /opt/uzenet/uzenet-audit/auditctl.py export --ip 203.0.113.1
sudo python3 /opt/uzenet/uzenet-audit/auditctl.py export --connection-id ID
```

Administrators can also read `/api/admin/audit-health` after signing in. Status
includes queue/storage drops, producer-reported loss, uncertain durability,
storage errors, last successful sync, queue depth, a stale-status flag and
`access_stale` when the access reader's heartbeat is missing for 15 seconds.
Check both this status and `systemctl is-active uzenet-audit-access`.

Files are mode `0600` and readable by the collector/root. Services have only
supplementary membership in the socket group; they cannot read the log directory.
Kernel-supplied PID/UID/GID are retained independently of producer claims.

## Coverage and correlation

* Caddy request metadata, including static requests, goes through its existing
  journald transport and an independent access-log follower. Headers and query
  strings are removed before journaling. This transport is separate from the
  application nonblocking socket and retains journald's own buffering/rate limits.
* API request/result records include server-derived IP, request ID, method,
  sanitized route, status, duration and response size. Authenticated authorization
  binds the account ID. Account audit attempts omit sensitive details and do not
  imply the associated database transaction committed.
* Browser connections record rejection, authentication, guest name/ID, certificate
  public-key fingerprint, Room destination, disconnect and byte counts. Guest
  identity records survive deletion/reuse of the guest database row.
* Emulator start and ROM-load-request telemetry are explicitly **client reported**.
  They cannot establish identity or prove that an emulator actually ran. Raw web
  requests and WebSocket establishment remain server-observed evidence.
* Room records accepted connections, TLS rejection, authentication, certificate
  fingerprint, tunnel requests/permission outcomes and disconnection.
* Radio and Lichess workers bind account IDs to outbound TCP connection attempts
  and initiation results, including libcurl/FFmpeg redirect destinations. An
  `EINPROGRESS` result is not proof of eventual connection success. Radio logs
  worker starts, not audio samples or high-frequency decoder callbacks.
* Enrollment records TLS attempts and handler lifecycle. The FujiNet adapter logs
  authenticated-user requests and completion. Python socket/urllib hooks capture
  outbound destinations in instrumented API, browser, enrollment and adapter code.

To trace a radio session, join `browser.credential_bound` to `room.authenticated`
by certificate fingerprint, then join worker records by user ID **and the session
time interval**. Never treat a recycled guest number alone as a permanent identity.
IP addresses identify the observed network endpoint, not necessarily a person.

This is application activity auditing, not a kernel packet capture: it does not
log every game UDP packet, resolver packet, SSH administration action, or traffic
from arbitrary future services/subprocesses. New network-capable services must
be instrumented before being enabled. In-process actor context must explicitly
be propagated to new worker threads. The Caddy follower starts with new journal
entries, so follower downtime is a coverage gap; journald may retain those entries
for operator recovery. Its availability must be monitored separately.

## Failure behavior

Traffic continues when storage or the collector is unavailable. Full socket and
queue buffers drop audit records instead of blocking users. Producer loss counts
are reported on the next successful event from that thread; a thread/process that
exits before recovery can leave an unreported gap. These logs are therefore **not
lossless** and should not be represented as proof that unlogged activity did not
occur. Counter history is in records; live status counters reset on collector
restart and are identified by a new collector-run ID.

The writer fsyncs approximately once per second. Sudden power loss can lose that
window. Disk errors count dropped records and records with uncertain durability;
a partially written final line may remain and the exporter skips invalid JSON.
Logs are not cryptographically signed or tamper-proof against privileged access.

## Installation and validation

Run `sudo bash uzenet-audit/install.sh`, install the instrumented application files
and native binaries, then add each service's drop-in:

```ini
[Service]
SupplementaryGroups=uzenet-audit
Environment=UZENET_AUDIT_SOCKET=/run/uzenet-audit/events.sock
```

Install `access.py` beside the collector and `uzenet-audit-access.service` under
`/etc/systemd/system`; enable it and add `caddy-access.snippet` inside each public
site block. Validate Caddy before reload. Restart instrumented services after
`systemctl daemon-reload`. API `audit_client.py` must be installed before imports.

On Linux, run `python3 uzenet-audit/test_audit.py` and
`python3 uzenet-audit/test_http.py`. The first covers full/absent collectors,
overflow counters, disk failure, retention, proxy spoofing and secret filtering.
Production verification should additionally exercise guest radio and check the
certificate/Room/egress correlation, not merely count log lines.

### Deployment validation (2026-10-24 UTC)

The audit-only release is deployed on uzenet.us. Six transport/collector tests,
the HTTP route/authorization tests and guest lifecycle tests passed. Full-buffer
benchmarks returned 10,000 Python emissions in 123–152 ms and 10,000 native
emissions in 114 ms on the deployment host. These are measured totals, not latency
guarantees under every host load.

Two live guest sessions searched stations and received radio data. Verification
joined guest/IP, certificate, Room, radio egress and disconnect records. Rejected
plaintext Room connections were recorded. A fake query/header secret was absent
from both Caddy's journal and the audit files. Collector and access-reader health
were fresh with no reported drops or storage errors.

The broader existing registration script stops at its expected `/api/config`
dictionary assertion on line 164. The identical assertion also fails against the
unmodified pre-deployment API; it is not counted as a passing regression suite.
Deployment backups and audit-only staging are under
`/home/ubuntu/releases/audit-20261024` on the server.
