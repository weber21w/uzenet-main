# Account login and signup in UNTool

Choose **Account / register**, then **(X)[3] Account tools**. The bundled
helper offers login, email signup, and device status/repair. Phone/PC, guest, and the main menu's
invitation option remain available through their existing provisioning paths.
Only the new account flow requires Bootloader 5.0.6+ (the same loader used by
the existing console/updater). It needs no additional SD files.

- Login uses the existing UzeNet player name and password. UNTool automatically
  requests and installs a unique device certificate associated with that account.
- After login or signup, **NAME THIS DEVICE (optional)** accepts up to 40
  printable characters, such as `Living Room Uzebox`. The name appears on the
  account's existing device/certificate entry. Leave it empty to keep the
  default name. It is account metadata, not a change to the certificate subject
  or the player's name. Existing phone/PC, guest, and invitation paths retain
  their current naming behavior.
- Signup asks for an email, the eight-digit code delivered to that inbox, a
  player name (1–13 characters), and a password (10–128 printable ASCII
  characters) with confirmation. Save the displayed recovery code before
  installing the certificate. Email alone is not the login name.
- Passwords start masked, support the existing reveal control, and are cleared
  from the temporary input buffer. They are not saved to SD, EEPROM, the WiFi
  configuration, or the helper handoff. The enrollment server never logs the
  request, password, email code, or private session token.
- Existing device limits and pending device invitations still apply. If the
  response is lost after creating an account, use login; a pending invitation
  expires after ten minutes. This flow adds devices; use the existing replacement
  invitation workflow when replacing or repairing a device.

## Certificate request agreement

UNTool shows the service agreement before requesting a certificate. Choose
**A / Agree and request certificate** or **B / Cancel**. The notice covers the
project's open source, recreational purpose, prohibited unlawful or harmful use,
and activity/connection metadata logging with bounded retention. Acceptance is
scoped to the current enrollment attempt and sent as a versioned TLS request.
The server records the exact version, text digest, acceptance time and IP with
new invitation, guest and email accounts. There is no additional website step
with this UNTool build. Older builds can approve an invitation on
https://uzenet.us/console-agreement.html and then retry enrollment.

## Server configuration

Deploy the updated `uzenet-api` sources, including `console_accounts.py` and
`signup_email.py`, `console_devices.py`, `device_pairing.py`, and `account_store.py`, and restart the enrollment service and any active enrollment
bridge. Login is available independently of signup policy. Older enrollment
servers do not understand `UZACCOUNT2` and must be updated for the new options.

Console signup is a separately enabled alternative to web CAPTCHA. It always
requires verified email ownership, even when legacy web email verification is
disabled. Set these non-secret settings in the existing API environment:

```ini
UZENET_CONSOLE_SIGNUP=1
UZENET_REGISTRATION_MODE=open
```

The existing Resend/SMTP2GO sender configuration must also be complete. See
[`SIGNUP_EMAIL.md`](../../SIGNUP_EMAIL.md). The installer adds
`UZENET_CONSOLE_SIGNUP=0` when absent and preserves administrator overrides.
Invitation-only and closed modes disable console signup. No deployment, live
configuration changes, or real email delivery are performed by this change.

Email codes expire after 30 minutes and allow five verification attempts per
session. Sessions and codes are stored as digests; successful signup consumes
all sessions for that email. Email sends share the web signup address budget
(three/hour) and add a console IP budget (five/hour). Login has IP and player
name limits, and device issuance retains the pairing/device invitation limits.

## Protocol extension

Over the existing server-authenticated enrollment TLS connection on 34568 (or
the CA rotation bridge on 34569), send one LF-terminated ASCII line:

```text
UZACCOUNT2 EMAIL <hex-email>
UZACCOUNT2 LOGIN <hex-player-name> <hex-password>
UZACCOUNT2 SIGNUP <hex-session-token> <hex-email-code> <hex-player-name> <hex-password>
UZACCOUNT2 NAME <hex-approved-pairing-token> <hex-device-name>
```

Each field is independently hex encoded, including tokens and codes. Hex is
only framing; TLS provides confidentiality and server authentication. The
server bounds a request to 639 bytes and rejects non-printable decoded fields.
Existing `UZENROLL2` and `UZPAIR2` requests are unchanged.

Replies use the existing UZE2 header. Status 8 carries an eight-byte `ACCOUNT_`
label, zero recovery bytes, and a 43-byte private email session token. Status 6
carries the same label, an optional account recovery code (signup only), and a
43-byte approved pairing token. UNTool submits that token through `UZPAIR2` to
retrieve the normal, resumable certificate bundle, then uses the existing PKI
installation and saved mutual-TLS verification. Status 9 carries an account
error message in the name field and no recovery/certificate payload.

`NAME` is sent after authentication and before retrieving the certificate. It
returns the same approved pairing token with status 6. The token authorizes only
its own approved, unexpired invitation; naming is rejected once certificate
issuance begins. An in-place database migration adds an optional device label
to invitations, which is copied to the certificate-backed device entry during
issuance. Old clients and unnamed invitations retain their default labels.

## Validation

Build both targets with AVR GCC 7.3.0, as used by the existing release:

```sh
make -C default CC=/path/to/avr-gcc
make -C default-c3 CC=/path/to/avr-gcc
sh tests/run_host_tests.sh
python3 ../../uzenet-api/tests/test_console_accounts.py
```

The host UI test checks prompts, masking, confirmation, every cancellation
point, recovery display, and certificate polling. The TLS integration test uses
real local enrollment certificates and a fake mail sender; it covers account
ownership, signup policy, incorrect/expired codes, attempt limits, device
limits, retries, and delivery failure cleanup. Hardware flashing and real
email delivery still require physical/live validation.

Local verification: both AVR GCC 7.3.0 targets build and pass flash/SRAM guards;
the full UNTool host suite, native account TLS/UI tests, and production C parser
checks pass. Broader API checks passed except for two existing suite blockers:
`test_enrollment_ca_lifecycle.py` attempts root ownership changes unavailable to
this user, and `test_registration.py` expects an exact config response without
the already-present browser guest settings. Other API tests that initially
needed `/var/lib/uzenet` were rerun successfully with temporary directory
overrides. These blockers do not establish a fully green API suite.
