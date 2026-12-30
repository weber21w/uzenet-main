# Pass 9 — manual respawn and Doom-style killer tracking

- Removed automatic player respawn. `respawn_ticks` is now a saturating death-age counter.
- Added `DA_RESPAWN` in the existing deterministic aux byte; no link packet growth.
- A fresh controller button press requests respawn. In bot mode SELECT also counts while dead; while alive it still returns to the title.
- Added `killer` to player state. Player kills store the attacker; environment deaths use `0xff`.
- Dead camera stays at the corpse, lowers from normal eye height toward floor level, and turns toward the living killer every simulation tick.
- Weapon overlay remains hidden while dead; HUD continues to show health/ammo.
- Bot requests respawn after 90 simulation ticks (~1.5 s).
- Host regression checks verify no timer auto-respawn, killer tracking, camera lowering, explicit respawn, bot respawn request, and strict compilation for E1M1/E1M3/MAP01/MAP07.
