# Browser connection records

The production browser records connection metadata for abuse investigations.
This is not a CALEA certification or a content-interception system.

## Size and recycling

Optional root-owned `/etc/uzenet/browser-log.json`:

```json
{
  "directory": "/var/lib/uzenet-web/connections",
  "max_bytes": 67108864,
  "retention_days": 60
}
```

Restart **uzenet-web**, not Room, after editing this file. The defaults above
apply when the file is absent. `--log-config` selects another configuration.
The cap can be 1 MiB through 16 GiB. A different directory must be writable by
uzenet-web, private (0700), and allowed by its systemd sandbox. Moving it does
not migrate or remove old logs in the previous directory.

Segments contain compact JSON Lines compressed as gzip. Their target size is
one eighth of the cap, up to 4 MiB. Before acknowledging writes the single
writer recycles the oldest segments as needed, accounting for allocated file
blocks and a directory/lock margin. The configured cap covers managed segments
in the selected directory, including the active file; unrelated files and
operator exports are outside that budget. Lowering the cap recycles old files
at the next start. Logs are mode 0600; the directory is 0700. There is one writer.

Both space and age limits apply. Closed segments expire hourly after the
configured retention_days (default 60, range 1 through 3650). Segments also
rotate at UTC day boundaries, so expiry can exceed the age ceiling by a daily
segment and the hourly cleanup interval. There is no guaranteed minimum
number of retained days when the space cap fills first. Old connection starts may be recycled before their
completion records; every connection record repeats the account, session and
destination identity. Increasing space cannot recover already recycled history.

## What is recorded

Each outbound connection has a random connection ID and a separately generated
browser session ID. Records include UTC nanosecond time, authenticated Room
account ID, reported console MAC bytes, scheme, destination hostname, validated
IP and port, and the chosen local source port. Connected records add local IP;
completion records include outcome and elapsed time. CONNECT completions also
count forwarded encrypted tunnel bytes in each direction. These counters count
successfully forwarded payload, not IP/TCP headers or partial failed writes.

The account ID comes from Room, not page content or a console request. The
reported device bytes are client supplied and must not establish identity.
Worker and proxy threads explicitly retain their session's audit context.
Raw browser RPC tokens, URL paths/queries, headers, cookies, passwords, form
values and page/image contents are not recorded. No TLS interception occurs.

The static fetcher and Chromium's guarded proxy record outbound TCP attempts,
successful connections, failures, policy denials and connection completion.
This includes redirects, images and other Chromium subresources. Chromium uses
the per-session proxy, disables QUIC/nonproxied WebRTC UDP and blocks service
workers. These are browser-service application records; they do not cover all
host traffic, resolver packets, SSH administration, or unrelated services.
The existing Uzenet audit collector separately records web/Room authentication,
source client IP, certificates, permission outcomes and incoming disconnects.
Join those records by authenticated user and time interval when required. The
current Room sidecar envelope does not supply an incoming connection ID or
certificate, so this ledger does not claim an exact incoming-device join.

## Durable admission and failures

Network workers submit to a bounded 1024-record queue. One writer groups up to
64 records over 5 ms, compresses them and fsyncs before acknowledging. The main
Uzebox RPC loop does not write connection files. Source ports are reserved and
the attempt is durable **before** outbound connect. A successful-connect record
is acknowledged before data exchange proceeds. Full queues, writer failures
and a three-second acknowledgement timeout refuse new outbound connections.
Recycling at the configured cap is normal operation and does not block browsing.

A crash can leave a durable attempt without a result or an open connection
without a completion. Treat these as unknown outcomes, not successful/failed
connections. Disk failure can prevent final records for already-open sockets.
The export tool reads complete lines from an unfinished gzip stream; corrupt
compressed data causes an explicit error. A storage error latches the writer
closed to new egress until the service restarts. Monitor service/journal health
and free filesystem space. Privileged access can alter files; these records
are not cryptographically tamper-proof.

## Responding to a report

Take the report's UTC interval, destination IP/host and port, and source port
when available. Export retained metadata locally with administrative access:

```sh
sudo python3 /opt/uzenet/UzenetBrowser/server/connection_log.py status
sudo python3 /opt/uzenet/UzenetBrowser/server/connection_log.py export \
  --ip 203.0.113.42 --since 2026-12-14T18:00:00Z --until 2026-12-14T18:10:00Z
sudo python3 /opt/uzenet/UzenetBrowser/server/connection_log.py export --user-id 123
sudo python3 /opt/uzenet/UzenetBrowser/server/connection_log.py export --session-id ID
```

The example address is a documentation placeholder. Export is streaming and
does not load the whole history. It may overlap recycling; preserve relevant
segments promptly for an investigation. Filesystem or server-public-IP/NAT
evidence may be needed to interpret source ports in an external report. Existing
account/Room records provide the associated registered-account context; an IP
address or reported console MAC alone does not establish a person's identity.

## Checks

`python3 server/test_connection_log.py` uses real local TCP/HTTP, redirects,
Chromium subresources, two account workers, a CONNECT echo tunnel, simulated
logging failure, secret-field filtering and a 1 MiB recycling test. No real
account or browsing history is used. `deployment/runtime_health.py` checks the
same logger, attribution and completion under the production service account
with an operator-canary identity in a disposable log directory.
