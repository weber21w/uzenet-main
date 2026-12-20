Website browser guest access, 2026-12-15.

# Guest browser access and inline-image validation

The website emulator offers separate account and **Browse as guest** actions.
Guest connection uses the existing same-origin, rate-limited, short-lived
browser identity and certificate path. Each guest has a separate UID and may
use only `room.use`, `browser.use`, `browser.guest` and the existing optional
guest-isolation marker. It receives no SSH, gameplay, matchmaking or Radio grant.
Normal game/chess guest permissions and registered users' permission checks
remain unchanged. Closing the WebSocket revokes its temporary certificate and
guest permissions. Guest IDs remain reserved for the existing retention period.

The existing global guest switch and IP quota apply (currently 30 starts/hour
per IP on production). All browser users share the four-session service cap;
idle browser sessions expire after five minutes. Existing connection metadata
logging and blocked-private-destination checks apply. The page's logging notice
is informational; it adds no browser agreement checkbox or acceptance step.

The ROM, WASM, rendering server and Room/Identity binaries do not change.
Deployment replaces two gateway Python modules and switches the preview link
to a new immutable frontend directory. It restarts only the shared website
gateway; console game servers and the web-rendering service stay running.
Hashes guard the exact live baseline, and file/link rollback never rewinds the
account database. Public source contains only explicitly listed code and build
metadata, not operational configuration, private state or test credentials.

Validation includes native guest permission/lifetime/rate tests, the real
Identity/TLS Room route, account and anonymous guest WASM/AVR rendering, exact
4,608-byte inline and 13,824-byte enlarged image comparisons, public HTTPS
navigation, JavaScript-rendered HTML with text above/below an inline image,
denied cross-account tokens, and certificate cleanup. The frontend tests keep
the account permission/sign-in checks and verify an explicit guest handshake.
