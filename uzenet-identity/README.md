# UzeNet Identity server

Identity is an internal authentication service used by Room. Production console
login is certificate-only: Room hashes the TLS client public key and sends an
`UZCERT01` lookup over the private Identity socket. Identity maps that digest to
an enrolled device, active user ID, and permission mask. It must not be exposed
to the public internet.

Production transport is the Unix stream socket `/run/uzenet/identity.sock`.
Accounts, recovery codes, permissions, enrollment invitations, internal device
records, and certificate public-key digests are stored in
`/var/lib/uzenet/accounts.db` in WAL mode. Client certificate private keys are
never stored there.

## Production certificate protocol

Room sends:

```text
UZCERT01 + sha256_public_key[32]
```

A normal successful lookup returns exactly six bytes: 16-bit big-endian user ID
followed by the 32-bit permission mask. Unknown, revoked, suspended, or
unassociated keys cause the socket to close without a response.

During forum-invite enrollment, the certificate digest is pre-associated with a
single pending device. The first successful proof using that exact TLS key may
activate the account only when an unexpired `account_invites` row for that
device is in `enrolling` state. Activation is performed transactionally before
the normal permission reply is returned.

Only SHA-256 of the certificate's DER public-key representation is retained in
`device_certificates`; TLS proves possession of the corresponding private key on
every connection. Revoking the parent internal device record immediately
disables certificate login. Multiple device certificates may belong to one
account; Room therefore uses account UID for permissions and the certificate
public-key digest as the physical-device identity for RSVP seat reclaim.

Room may request either the full account display name or the best registered
name for a particular game width after authentication:

```text
UZNAME01 + uid_be16
UZNAME02 + uid_be16 + width_u8
```

A successful lookup returns one length byte followed by a fixed 13-byte ASCII
field. Accounts store the full 3–13 character name plus user-selected 10-, 7-,
and 4-character game aliases. `UZNAME02` returns the longest registered form
that fits the requested width; widths below four characters use the 4-character
alias truncated to fit. The older `UZNAME01` full-name query remains supported.
These private queries are used only for explicit player-name requests from a
game; names are never pushed to AVR clients automatically.

The older eight-digit request and `UZBIND01` messages remain in the internal
server protocol for current migration/test tooling, but the supported
UNTool/Radio/UzeSpy enrollment path does not expose or use those codes.

Permission constants are defined in `uzenet-permissions.h`. Normal accounts
receive Rooms, Radio, chat, gameplay, matchmaking, sideload, updater, ROM, and
score permissions. SSH and external-proxy permissions are explicit and are not
granted by enrollment. Accounts listed in `account_founders` bypass editable
permission rows and always receive `UZ_PERM_ALL`; founder privileges therefore
cannot be reduced by the web administration interface.

## Build and test

Ubuntu requires `libssl-dev` and `libsqlite3-dev`.

```sh
make
make test
```

For the complete Identity, API, Room, Radio, website, and certificate
deployment, use `../install-uzenet-core.sh` and
`../UBUNTU_CORE_INSTALL.md`.

FujiNet account override query: `UZFNAM01 + uid_be16`. The response is exactly
nine bytes: one length byte (0–8), followed by eight zero-padded ASCII bytes.
Length zero means no override or no active account. This is separate from the
existing full-name and width-based name queries.
