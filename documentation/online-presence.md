# Users online

The home page lists active registered accounts, once per account. Temporary
guest identities are excluded. Hidden accounts are excluded from both names
and the count. At most 200 names are displayed; the count includes all visible
accounts.

Visible website pages send an authenticated, CSRF-protected heartbeat every
30 seconds. Sessions expire from presence after 90 seconds without a heartbeat,
or when the login cookie expires. Signing out removes that browser session;
other sessions and connected game clients can keep the account online.

Authenticated Room connections also count, including real Uzeboxes and native
or browser emulators. Room status snapshots older than five seconds are ignored.
An idle but connected game client counts as online; presence does not indicate
whether a player is available for a match.

The login checkbox **Hide my online status** saves an account-wide preference.
Users can change it under **Account → Online status**. This hides public presence
on all devices, but does not hide players from opponents or administrators.
Login clients that omit the setting preserve the saved preference.

API endpoints:

- `GET /api/presence`: public `count`, `users` (display names), and `truncated`.
- `POST /api/presence`: authenticated heartbeat with `X-CSRF-Token`.
- `GET /api/me`: includes the account's `hide_online_status` boolean.
- `PUT /api/account/presence`: authenticated, CSRF-protected update with
  `{"hide_online_status": true}` or `false`.

Presence responses are not cached. No user IDs, addresses, device details,
session identifiers or last-seen timestamps are included in the public API.
SQLite tables are created automatically alongside the existing account schema.
Only a hash of each session nonce is stored. Stale heartbeat rows are pruned on
the next heartbeat or login.
