# Net Desync Detection Pass

- Bumped the experimental netplay protocol to version 3.
- Added delayed mirror-state hash tracking for the remote player.
- SYNC packets are now checked against the local delayed remote mirror instead of being display-only diagnostics.
- Added a small +/-1 tick tolerance to avoid false positives from frame phase differences.
- Added conservative desync counters:
  - repeated mismatch -> warning state
  - persistent mismatch -> fatal desync state
- Fatal desync now stops normal gameplay and shows a DESYNC / START screen rather than continuing an invalid match.
- Added HUD labels:
  - DS = desync warning
  - ER = fatal/desync error
- Reset desync/mirror state cleanly at each net round start.
- Host-side syntax check passes for normal and `-DNETPLAY_EXPERIMENTAL=1 -DUART=1` builds.
