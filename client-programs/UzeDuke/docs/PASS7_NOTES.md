# Pass 7 notes

- Build-time maps: E1M1, E1M3, MAP01, MAP07.
- E1M1 stays on the optimized existing BSP; extra maps use native IWAD BSP data.
- MAP07 bakes its tag-666/tag-667 post-monster arena state for deathmatch.
- Original type-11 deathmatch starts: E1M1=5, E1M3=9, MAP01=4, MAP07=6.
- Tiny 3x5 HUD: `+health` and `x ammo` for the selected weapon.
- Fixed respawn ammo: 50 shells / 20 rockets / 100 cells.
- One damaging-floor class for sector specials 4/5/7/16: 5 HP every 32 sim ticks while grounded on it.
- Drop/ledge collision now allows tangent/separating movement when a player lands while their radius still overlaps a ledge that has become vertically blocking.
- Host strict compile passes for all four map selections.
- E1M3 is substantially larger; final AVR packed size is not known in this container because avr-gcc is unavailable.
