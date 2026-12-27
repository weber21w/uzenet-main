# Net auto-prelag runtime safety pass

- Bumped experimental netplay protocol to version 11.
- Increased redundant input history from 4 frames to 8 frames per input packet.
- Increased netplay packet payload capacity to fit the larger input history.
- Added safer runtime prelag adjustment:
  - changes are rate-limited
  - desync checks are temporarily suppressed immediately after a delay change
  - mirror hash history is cleared after delay changes
  - prelag is only lowered when recent remote input coverage is available
- Added peer effective-prelag reporting in SYNC packets.
- Added `AD` HUD status while auto-delay adjustment is settling.
- Fixed memory clear loops that used `u8` indexes with `sizeof(...)`; these now use `u16` so larger structs cannot wrap the clear loop.
- Host-side syntax check passes for normal offline build.
- Host-side syntax check passes for `-DNETPLAY_EXPERIMENTAL=1 -DUART=1`.
