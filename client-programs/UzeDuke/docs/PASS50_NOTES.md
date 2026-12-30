# Pass 50 - Empty-weapon auto fallback

- Firing an owned weapon that cannot produce a shot now selects the best usable fallback instead of leaving the player on the empty weapon.
- Fallback priority: plasma, rocket, chaingun, SSG. The current empty weapon is excluded.
- SSG is considered usable only with at least two shells.
- If every owned weapon is empty, the current weapon remains selected and the existing dry-fire click plays.
- Manual Y weapon cycling skips unusable weapons.
- Keyboard 1-4 selection also resolves an empty selection to the best usable fallback.
- The first trigger press performs the switch; held FIRE can shoot the replacement on the following simulation tick. This prevents an unexpected shot from a weapon the player did not explicitly have selected before the trigger pull.
