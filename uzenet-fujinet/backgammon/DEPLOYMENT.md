# Shared service deployment

Run from the Backgammon checkout using Python 3.10+ (standard library only):

```sh
python3 server/backgammon_service.py --bind 127.0.0.1 --port 8093
```

The service owns all 16 tables and is independent of UzeNet. Preserve
`backgammon_service.py` and `backgammon_engine.py` together when packaging it.
`GET /health` responds with a short version string. Keep it running under the
host's normal service manager. State is in memory; restart ends all sessions.

Install `backgammon_adapter.py` in the existing UzeNet sidecar with
`install_handler.py --target PATH --apply`, then add `--backgammon` and optionally
`--backgammon-port 8093` to that sidecar's existing arguments. Retain the Room
socket and all other game flags. The bridge connects only to loopback. This
installer does not start or restart services.

For direct Atari/FujiNet access, publish the same service through an HTTP(S)
reverse proxy, or bind to the intended LAN interface. Forward `/session`,
`/request`, `/health` and `/` unchanged. Disable caching and query-string access
logging for `/request`, since the URL includes a bearer session token. Configure
the proxy's connection/rate limits for public deployment. No public service has
been changed or registered by the local integration tests.

## Optional FujiNet lobby

Copy `lobby.example.json` to a deployment config. Set a public service URL,
an allocated Backgammon AppKey, and real client download URLs. Start with:

```sh
python3 server/backgammon_service.py --port 8093 --lobby-config /path/to/lobby.json
```

Registration is disabled unless this flag is supplied. The config intentionally
has an unset AppKey and empty client list, so the example cannot accidentally
advertise a nonexistent Atari client. Obtain the allocation through the FujiNet
project's usual AppKey process; no allocation has been requested here.

The publisher POSTs one record for each of the eight human tables to the
configured `/server` endpoint every 30 seconds, including player counts and the
client platform/download list. Each `serverurl` ends `/?table=N`, zero-based.
Practice tables are available directly but are not advertised. Graceful Ctrl+C
marks records offline; after a crash the lobby applies its own stale-entry policy.
Lobby outages do not interrupt games. Records follow the existing
[FujiNet registry schema](https://github.com/FujiNetWIFI/fujinet-lobby/blob/main/server/README.md).

Start with your own local registry or the appropriate QA environment. A working
direct client does not require a lobby listing; Atari and Uzebox users can select
the same table immediately after the shared service is reachable.

## Verification

```sh
python tests/test_http_game.py
python tests/test_online_server.py
python tests/test_online_rom.py --emulator /path/to/cuzebox-timer1
python tests/test_online_pair_rom.py --emulator /path/to/cuzebox-timer1
python tests/test_room_sidecar.py --integration /path/to/uzenet/fujinet/integration
```

Tests use isolated local sockets. Lobby registration is tested against a local
mock, not the public registry. The ROM tests retain the existing authentication
substitute and do not establish live Room certificate or real Atari compatibility.
