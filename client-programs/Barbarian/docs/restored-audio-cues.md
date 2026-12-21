# Neck-swing and defeat-laugh cues — 6 November 2026

## Source and scope

The checked-in gameplay reference is `reference/amiga-remake/barbarian.c`:
a hybrid BASIC/C Amiga remake credited to FL, 2012, in its own header. It is
not the original commercial Amiga game's source. No complete original-Amiga
playback timing verification was performed here.

The remake loads `decapite.ogg` separately from `Deaddecap.ogg`. Its attack
states `decapite/decapiteR` play the former at `time > reference + 14`; death
states play the latter. The translator had conflated both names into sample 5
(`decapitated`). The attack name now maps to sample 18 (`neckswing`), while
`Deaddecap` remains sample 5. Both players and directions keep their original
animation deadlines. Source translators, generated timeline pool, legacy alias
and independent source-test mapping agree on that distinction.

The remake sets `sonrigole/gnomerigole` near the goblin/body in its block around
line 6073, but has no sound-loading/playback handler for a laugh. That is not
evidence of when the original commercial game laughs. The user's explicit
correction is the implemented policy: **play the laugh immediately when a
fighter is defeated, not when the goblin arrives**. The initial approach-trigger
candidate was removed; no goblin-arrival sound hook remains.

## Behavior

Both editions play sample 16 (`laugh`) once when a recent new victim is first
observed by the presentation-side death update. Ordinary knockouts and, in the
original edition, decapitations qualify. This runs at the same death event that
schedules the existing eight bell chimes. The bell delay and waveform selection
remain unchanged. The public edition still uses intact-body knockouts.

Laughter uses dedicated logical sound channel 5 in the existing two-effect-lane
priority mixer; this adds no physical lane or buffer. An undone predicted death
halts channel 5, without stopping unrelated clashes on channel 3. Merely changing
a predicted knockout to a decapitation does not replay the laugh. Old corpse
fixtures and later goblin movement do not start it. Existing effect priority
arbitration still applies when both effect lanes are occupied.

Both formerly uncalled samples stay in the unchanged resident effect bank. The
previous music-audit suggestion to reclaim their 12,795 bytes is withdrawn.
Neither sound data nor edited art was removed or regenerated from originals.
Only two sample-ID bytes in the embedded animation action pool changed; the
SID, graphics and effect-bank assets are unchanged.

To fit the feature, the goblin walking gates were compacted into an outer
GOTOU guard and ordered else-if decisions. Movement, pose selection, time gates
and the whole post-display state pass remain identical. No extra laugh latch,
canonical-state byte, rollback snapshot byte or SRAM/SPI allocation was added.
This is a code-size change, not a frame-rate guarantee.

## Artifacts

`make -C default editions` builds both padded self-contained ROMs with packrom
`dependency=`. Copy the selected `BARBARIN.UZE` to the SD root under that name;
no separate data file is required. `default/BARBARIN.UZE` remains the original
edition after this target. Each ROM is 1,582,905 bytes.

| Edition | Flash used | Free | SHA-256 |
| --- | ---: | ---: | --- |
| Original | 61,308 | 132 | `d57e4d33ed770399e2644a625eb2bd6d9885a405d4a2203a0ba7926f1e6836df` |
| Public display | 58,678 | 2,762 | `8e02c439511bd63912e274178f037fecfe265fb758420c7ce73f9358c1e1105f` |

Both retain 3,603 static internal SRAM bytes and 130,986 reserved SPI RAM bytes.
Both consoles must use the same current edition for UzeNet compatibility.
Nothing was published or uploaded.

## Validation

Evidence and prior editions are in `build/restore-cues-20261106/`.

- `check_logic.py --spi`: 2,642,784 complete reference comparisons, including
  the corrected distinct source sound mapping.
- `check_gnome_flow.py`: 512,546 whole post-display state comparisons against
  the pre-change source; `check_gnome_flow_avr.py`: 2,500 linked AVR comparisons,
  including signed-clock boundaries.
- `check_defeat_sounds.py`: actual compiled AVR attack and defeat sound calls
  in both editions; immediate laugh, no repeat on corpse/goblin approach, no
  repeat on same-victim KO/decap correction, and cancellation on undone death.
- `check_public_display.py`: both editions' combat, corpse, public censorship
  and sync regression fixtures. `check_blood.py` includes immediate-laugh,
  repeat/cancellation and existing blood/bell checks.
- Linked mixer, foreground SPI and scanout checks on both final editions;
  unchanged 18-clock writes, 17-clock reads, 258-clock HSync wrapper and mixer
  timing. Native sync periods remain 910/1820 clocks, lows 68/136/774.
- All 107 authoritative PNG hashes still match the transferred handoff.

The fixture evidence establishes the implemented policy. It does not establish
historical fidelity of the laugh cue to the original commercial Amiga release.
