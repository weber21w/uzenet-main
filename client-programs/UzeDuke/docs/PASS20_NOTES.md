# Pass 20 notes

## Mode 23 pointer flip

The stock Mode-23 header declares `sBuffer` as a 1024-byte array and the old
implementation copies that draw buffer into `front_buffer` during `Display()`.
Pass 20 does not patch the user's kernel tree in place. `default/Makefile` first
copies the kernel to `default/obj/kernel_shadow`; `tools/prepare_mode23_shadow.py`
then replaces only `videoMode23.s` and changes the shadow header declaration to
`extern u8 *sBuffer;`.

The replacement assembly owns two 1024-byte buffers and two pointer words.
`Display()` swaps the pointer words atomically, and scanout reads the current
`front_buffer` pointer. Drawing routines read the current `sBuffer` pointer. No 1024-byte display copy
remains. The swap costs four SRAM bytes for the two pointer words in addition to
the unchanged two 1024-byte framebuffer bodies.

## Chaingun

Weapon id 3 is the chaingun, fitting the existing two-bit synchronized weapon
field. It has its own bullet ammo pool (max 200). WAD THINGS 2002, 2007 and 2048
are imported as chaingun, clip and ammo box respectively. This does not grow the
8-byte link packet.

## Multi-bot local deathmatch

BOT DEATHMATCH supports one through three bots, for up to four active players.
Player collision, spawning, hitscan, projectile direct hits/splash, frags, death
camera tracking and BSP entity insertion all iterate active player slots. Bots
pick among visible opponents, making the mode a free-for-all.

To bound CPU cost, only one expensive bot LOS/steering decision is refreshed per
30-Hz game tick. Direct-link mode is unchanged at two human players.
