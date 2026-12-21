# Cavern204 — palette work and full-field OAM cache capacity

Goal ACTIVE/unfinished: entire Link's Awakening DX playable on Uzebox. Always
one padded .UZE containing all concatenated programs/assets via dependency=.

## Changes

Mode14 span writer reuses an already resolved exact native ink for repeated
source palette tokens in the same span. The selected adapter bulk-loads all32
source sprite DAC values once per frame into sprite[88..119], after the existing
48-byte selection/span and40-byte Y cache. No palettes dropped or recoloured;
all40 OAM entries retained. Palette/glyph/OAM owners must remain stable through
consumption; invalidate/reload after actual source palette/graphics mutation.

An optional Context.commit callback runs after each completed8-row band. The
Mode14 adapter commits only that band's dirty horizontal spans with actual
FlushRows, tags current footprints with hideout_epoch, then releases all cache
slots. It checks exclusive source-sprite ownership: live cells in another band
reject. This avoids the57-tile cache limit without reducing the OAM pool or
reserving any cache slots. Existing48/88-byte APIs and absent callback remain
supported. No serialized player/FX ABI or protected SPI reservation changed.

The actual Mode14 fixture now handles40-sprite frames changing80 and215 cells,
while using at most20 cache slots. Blank successor frames restore exact clean BG.
First-ten hidden-X suppression, visible-first-two, edge fragments, all original
FX frames, source colours, actors/objects/hero state and scanout remain exact.

## Evidence and experiments

Host1784 pixel-line +64 full-frame comparisons pass with current headers;
4096 glyph-cache row checks and partial-failure invalidation pass; band commit
ordering and stop-before-later-band mutation tested. Independent per-pixel oracle
uses original loaded room graphics/palettes and original FX-generated OAM, with
explicit synthetic40-entry pressure cases. This is not a full hardware PPU test.

Five separately frozen one-UZE AVR fixtures:
- lab1: experimental two-glyph cache,72 exact frames. About3.16% SLOWER aggregate
  than203lab4 and19 missed preparations vs15. Do not enable it by default.
- lab2: glyph cache + span token reuse,72 exact frames;7 missed preparations.
- lab3: token reuse WITHOUT glyph cache,72 exact frames;6 missed preparations.
- lab4: token reuse +32-colour frame preload,72 exact frames;6 missed,12.50%
  measured aggregate consumer clocks below203lab4 (same timing window includes
  the new palette preload). No extra static RAM for these optimizations.
- lab5: selected palette path + band commits,79 exact frames/1,617,920 pixels;
  430,080 sampled IRQ pixels;99B SRAM guard; no new music underruns; max20 cache
  slots. Two pressure frames change80/215 cells (old capacity57), plus blank
  restoration and hidden-first10 cases. All119 bundled entries, prior117 bytes
  and offsets retained, no separate SD runtime file. NEVER rebuild frozen paths.

Lab5 still records39 missed preparations across79 cases,6 in the original72.
The grid40 and stagger40 cases cost5,742,151 and8,244,173 consumer clocks including
IRQ time and band flushes. This is FAR from a full-game crowded-frame budget.
Do not call it gameplay-ready or hide this behind pixel fidelity. Lab5's timing
window now includes band commits that earlier windows left to HideoutFinish;
do not compare its raw consumer timings directly with earlier variants.

cavern_source_oam_tile_cache.h is a retained EXPERIMENT, not the selected live
adapter. Its37-byte caller-owned cache passes4096 rows and bank/failure guards,
but measured workload regression rejects it for current use. All candidate ROMs
and logs retained, no executed program mutated. Selected lab5 uses only120/128
sprite scratch bytes and the same3787B fixture static SRAM as203; fixture link
sizes do not prove the full combined production engine fits flash/SRAM/time.

## Remaining integration

The tested renderer has controlled original/synthetic OAM, hidden legacy hero,
cleared legacy enemy jobs, and shared-menu graphics/mask/palette assets. It still
REPLACES an idle legacy atlas in this fixture. Production hero/sword/enemy OAM,
real source lease/facts/graphics/palette/BG-zero-mask owners, menu/scroll/room
restore and the full controller/enemy/health frame are not bound. Do not mix two
independently ordered sprite streams. The band adapter requires exclusive sprite
ownership and preserves the existing57-slot compositor capacity.

A failed source/commit operation must keep presentation gated: library stops
later bands and returns failure with earlier partial work retained, not rollback.
Live-game integration must not clear live_busy/publish after that failure. The
controlled positive fixtures do not qualify a production error/publication path.

Next: continue cost reduction using native packed spans/timing traces, bind real
asset/menu/entry ownership and actual hero/actor OAM, connect202 terrain commands
and finish ground/side/motion-state/full CavernFrame. Earn room17 fight/chest via
normal controls. New-game-to-ending/later dungeons/save/reset/powerloss unfinished.

Normal playable frontier remains181: ROM SHA
0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpoint SHA f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
No playable204 release; north still unsupported/error9 on181. Physical SD/SPM/
video/audio/controllers/EEPROM/endurance remain unverified.

204 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern204-oam-palette-band-delta-20261213/evidence.tar.gz, 29981560B, 2868members/456hardlinks, SHA 7c381317652be5332609b5daa4963fc29e04eea7b241fbcee8ddba43faf6eee2. Parent203 25ec836db462f9c5139c9620d3a7242e796793b797307203af0281e1061af240. All frozen diagnostics through204 and181/180 runtime/checkpoint reverified. Goal active; normal204 progression, whole-game frame timing and hardware incomplete.
