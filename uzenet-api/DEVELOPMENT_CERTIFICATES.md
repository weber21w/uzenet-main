# CUzeboxEX development certificates

Every active registered account has four development slots on its account page.
Download all four or one slot at a time. The first download creates the requested
credentials; subsequent downloads return the same certificate and private key.
Expired or revoked slots receive replacements on their next download.

Extract the ZIP. In CUzeboxEX, open **CONFIG > DEVICES**, select the ESP module
and **UZENET UART V4** firmware, select a numbered folder's `client.crt` and
`client.key` and `server-ca.crt`, then **APPLY IDENTITY & RESTART ESP**. Use one folder per player
and separate `--config player1.cfg`, `--config player2.cfg`, etc. Keep server
certificate verification enabled. The public server CA is included in each folder.

The Room server distinguishes these players by certificate public key. They
remain devices of the same account, with that account's display name, permissions
and rankings. They are not four separate registered users. These four slots
are additional to the ten physical-device slots. They require no enrollment code
or administrator approval and remain available when public registration is closed.

## Lifecycle and storage

- RSA-2048 certificates last 365 days and register with the existing Identity
  service. Account suspension and ordinary device revocation apply to them.
- `UZENET_DEVELOPMENT_CA_CERT` selects the public CA included in downloads,
  defaulting to `/etc/uzenet/runtime/runtime-ca.crt`. It must be readable by the
  API service. Missing CA configuration fails the download before issuing keys.
- Revoking a slot or using **Revoke all devices** invalidates its registered
  credential and clears its stored encrypted private key. Already established
  connections follow the service's existing revocation behavior.
- Bundles are encrypted and authenticated in `development_certificates`, using
  a domain-separated key derived from `UZENET_SESSION_SECRET`. Back up the
  database and preserve that secret. Before rotating it, revoke development
  devices; users can then download replacements under the new secret.
- Credentials are never included in JSON listings or audit details. Downloads
  require an active session and CSRF token and carry `Cache-Control: no-store`.
- Each account can download 60 times/hour and generate eight credentials/hour.
  Four-slot generation is transactional: failure leaves no partially issued set.

## API

- `GET /api/account/development-certificates`: four slot statuses and expiries.
- `POST /api/account/development-certificates/download`: ZIP containing all four.
- `POST /api/account/development-certificates/{1..4}/download`: one-slot ZIP.
- `DELETE /api/account/development-certificates/{1..4}`: revoke the owner's slot.

Ownership always comes from the authenticated session, never a supplied user ID.
The schema migration is additive and runs during API initialization.

Run `python3 tests/test_development_certificates.py` from `uzenet-api`.
