# AmoeNet browser release - 2026-10-22

The public library contains AmoeNet, Room ID `AMOENET1`, build 1. The complete
3,418,624-byte ROM has SHA-256
`b481b6208a70cd82ffcdc57d829edebf6cbaf37cde30d12d9ba44f39f9d23656`.
Source is `client-programs/Amoebax`; the offline Amoebax build remains separate.

Connect online before choosing UZENET on the title screen. Two local browser
clients completed the 9600-to-57600 AT bootstrap, PA7 entry, matchmaking,
asset loading, barrier and bidirectional event-driven gameplay updates. Both
occupied distinct seats and reported no network failure during the smoke test.
This is not physical-hardware validation or an extended gameplay soak test.

The browser UART adapter now follows the AVR divider and accepts the limited
provisioned-link AT bootstrap documented in README.md. SFA2 regression checks
passed cancellation/retry, matchmaking, character selection, combat and peer
departure with this adapter. Existing SFA2 and MegaDoom catalog ROMs are unchanged.

Live WASM SHA-256:
`21a9f914adefa28e80ebd2562618e6fef6d45c30cb62a888401d75bbaaa9df7b`.
Matching source archive and build manifest are published beside the emulator.
Deployment backups are in `/home/ubuntu/releases/amoenet-20261022`.
