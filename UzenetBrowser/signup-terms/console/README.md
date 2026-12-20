# UNTool certificate-request agreement

Build 2026121501 adds the full versioned service notice before certificate
requests. A agrees and proceeds; B cancels. Acceptance resets on each enrollment
entry and is transmitted only after the explicit choice. New invitation and
persistent guest accounts save the version, exact policy digest, time, IP and
`console` source. Existing receipts and safe enrollment retries are preserved.
The companion approval page remains available to older UNTool builds.

The release is built from the exact public build 2026121405 source archive plus
the four client source changes, updated account documentation and focused tests.
Firmware, trust roots and other helpers remain embedded. Deployment/download
requires only `release/UN_TOOL.UZE`, using packrom's dependency support.

The enrollment deployment changes only `signup_terms.py` and
`uzenet-enroll-server.py`, using pinned live hashes and rollback copies. It
restarts only active enrollment listeners. The staged `console_accounts.py` is
for canary testing/future local sources and is not installed in production; this
does not turn on the separately controlled console email signup feature.

Validation: 19 WSGI/SQLite tests; real local TLS with disposable credentials
covering absent/stale acceptance, direct console invitation/guest acceptance and
retry; native screen cancellation and explicit acceptance; exact text matching
of all five policy paragraphs; existing UNTool host suite; AVR flash/SRAM,
video/UART/compiler interrupt and SPI timing checks. Enrollment helper flash
60,528/61,440 bytes and static SRAM 3,425 bytes. Physical hardware is untested.

`release/verification.json` records the prior source archive digest and source
changes. Operational payloads, baselines, tests and rollback files are not
published in the website document root. The public UNTool source archive
contains the client source and frozen build inputs, not operational state.
