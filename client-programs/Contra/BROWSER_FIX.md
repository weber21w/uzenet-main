Contra browser matchmaking fix, 2026-12-20
=========================================

The published Contra 0.3.1 / build 5 waits for the standard raw link probe
0x37 -> 0x38 before entering UART v4. The old browser adapter appended 0x37
to its AT command line and never replied. This led to NETWORK STOPPED /
CHECK UNTOOL LINK before a match request could be submitted.

The browser runtime now replies only while an authenticated browser transport
is connected and before game entry, with no AT command in progress. Radio and
UART v4 payload bytes retain their existing paths. The active browser has been
updated at https://uzenet.us/try/; reload old tabs before testing again.
The existing Contra build 5 download is unchanged. No SD sidecar is needed.

Verification: the original WASM was reproduced byte for byte from its published
source archive using Emscripten 6.0.12. Seven bootstrap regression cases pass,
and two public guest browser clients matched and entered Jungle through the
shipping launcher. Movement, jumping and camera scroll were observed. This is
a startup/gameplay smoke test, not a new full-level timing qualification.
Physical hardware and later-level network play remain unqualified.

Artifacts: bootstrap-checks.json, canonical-bootstrap-checks.json,
live-checks.json, manifest.json, and public/source-bootstrap-20261220.tar.gz.
The existing published ROM SHA-256 is
fd758dfd5e24ed62320a5b36facf1c3d82ef728441cee0abac9ca93ef64401c1.
