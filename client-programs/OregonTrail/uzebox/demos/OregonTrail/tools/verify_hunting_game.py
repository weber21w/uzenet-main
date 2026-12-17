#!/usr/bin/env python3
"""Verify recovered $E003 hunting facts and the current partial Uzebox port."""
from pathlib import Path
import hashlib, re, sys

ROOT=Path(__file__).resolve().parents[1]
LC=ROOT/'reference/recovered/hunt_lc_d000_ffff.bin'
EXPECTED_SHA='5a2a820c89b3c7d3fa9ef4332504e762811c4d2719123a7b0a1d181bed859eb0'
BASE=0xD000

def fail(msg):
    print(f'ERROR: {msg}',file=sys.stderr); raise SystemExit(1)

b=LC.read_bytes()
if len(b)!=0x3000: fail(f'LC dump size {len(b)}, expected 12288')
sha=hashlib.sha256(b).hexdigest()
if sha!=EXPECTED_SHA: fail(f'LC SHA changed: {sha}')
def u8(a): return b[a-BASE]
def chunk(a,n): return bytes(u8(a+i) for i in range(n))

def sprite(base,i):
    lo=u8(base+2*i); hi=u8(base+2*i+1)
    ptr=base+lo+((hi&0x3f)<<8)
    wb=u8(ptr); h=u8(ptr+1)
    if not (1<=wb<=20 and 1<=h<=100): fail(f'bad sprite {base:04X}/{i}: {wb}x{h}')
    return wb,h,ptr,hi&0xc0

# Recovered executable/tables.
if chunk(0xE003,3)!=bytes.fromhex('4C 98 E0'): fail('$E003 is not JMP $E098')
expected_table=bytes.fromhex(
    '03 04 64 00 28 00 1c 14 '
    '03 08 c8 00 c8 00 1c 0e '
    '0b 04 a4 06 2c 01 1c 11 '
    '03 04 78 00 1e 00 1c 12 '
    '03 04 02 00 08 00 15 0a '
    '03 04 03 00 04 00 15 08')
if chunk(0xE068,48)!=expected_table: fail('$E068 animal table mismatch')
if chunk(0xED1E,8)!=b';POIK,./': fail('$ED1E expert-key table mismatch')
if bytes.fromhex('A9 C4 8D F3 ED A9 09 8D F4 ED') not in chunk(0xE6D8,32):
    fail('$09C4 hunt timer initialization missing')
if bytes.fromhex('C9 02') not in chunk(0xE0F0,32): fail('two-animal-slot CMP #$02 missing')
if chunk(0xE006,8)!=bytes([2,2,0,254,254,254,0,2]): fail('hunter dx table mismatch')
if chunk(0xE016,8)!=bytes([0,255,255,255,0,1,1,1]): fail('hunter dy table mismatch')
if chunk(0xE03E,8)!=bytes([0x87,0x84,0x01,0x04,0x07,0x0A,0x0D,0x8A]): fail('hunter frame map mismatch')
if chunk(0xE046,4)!=bytes([0,1,0,2]): fail('hunter walk-frame table mismatch')

# Exact sprite banks reached by $E537.
expected_dims=[(4,20)]*3+[(4,14)]*3+[(4,17)]*3+[(4,18)]*3+[(3,10)]*3+[(3,8)]*3
animal_dims=[sprite(0xD000,i)[:2] for i in range(1,19)]
if animal_dims!=expected_dims: fail(f'animal sprite dimensions changed: {animal_dims}')
hunter_dims=[sprite(0xF780,i)[:2] for i in range(1,16)]
if hunter_dims!=[(3,28)]*15: fail('hunter sprite bank is not 15 x 21x28 frames')

lib=(ROOT/'disk/BASIC/HUNT.LIB.txt').read_text(errors='replace')
src=(ROOT/'startup_flow.c').read_text(errors='replace')
stage=(ROOT/'raft_stage.c').read_text(errors='replace')
core=(ROOT/'hunting_game.c').read_text(errors='replace')
asset=(ROOT/'data/generated/hunting/hunt_game_assets.inc').read_text(errors='replace')
exact=(ROOT/'data/generated/hunting/hunt_engine_assets.inc').read_text(errors='replace')
blob=(ROOT/'data/generated/runtime/UZEBLOB.BIN').read_bytes()
blobmeta=__import__('json').loads((ROOT/'data/generated/runtime/runtime_blob_manifest.json').read_text())
disk=(ROOT/'reference/disks/Oregon_Trail_Disk_1_of_2.dsk').read_bytes()

# Original public wrapper contract remains exact.
for phrase in (
    '& HUNT,Z,LM > 3 AND LM < 13,LM > 6,LM < 7,1,ZO,L,Z',
    'L =  INT (L / (2 - (L < 3)))',
    'I(8) =  > 2000',
    'only able to carry 100 pounds back to the wagon',
    'You were unable to shoot any food.',
):
    if phrase not in lib: fail(f'HUNT.LIB contract text missing: {phrase}')
if b'HUN\xD4' not in disk[0x5C00:0x5D00]: fail('MECC HUNT command token missing')
if bytes.fromhex('2c 83 c0 2c 83 c0 a9 e9 a0 8a 20 03 e0') not in disk[0x56B0:0x56E0]:
    fail('resident HUNT wrapper language-card $E003 call missing')
for token in (
    'OREGON_PHASE_HUNT','OREGON_PHASE_HUNT_RETURN','raw_meat_score<3u','2000u-trail_items[6]',
    'meat>100u','trail_consume_one_day()',
):
    if token not in src: fail(f'BASIC-side port contract missing: {token}')
for token in ('lm>3u && lm<13u','lm>6u','lm<7u','oregon_party.items[2]=result.bullets_left',
              'oregon_party.hunt_raw_score=result.raw_meat_score','OREGON_PHASE_HUNT_RETURN'):
    if token not in src: fail(f'resident hunting contract missing: {token}')
body=src.split('static void hunt_for_food(void){',1)[1].split('/* Original event notices;',1)[0]
if 'OregonHuntRun(' not in body: fail('hunting must run inside the journey executable')
for token in ('OregonCacheEnterStage','OregonPartySave','enter_raft_stage','enter_stage'):
    if token in body: fail(f'repeatable hunt must not request flashing/handoff: {token}')
if 'OregonHuntRun(' in stage: fail('raft stage must not host repeatable hunting')

# Generated exact include must identify the recovered source and key tables.
for token in (
    EXPECTED_SHA,'HUNT_ORIG_SPECIES 6u','HUNT_ORIG_ANIMAL_FRAMES 3u',
    'HUNT_ORIG_HUNTER_FRAMES 15u','hunt_orig_animals','hunt_orig_hunter',
    "{';','P','O','I','K',',','.','/'}",
    'hunt_orig_meat_base','hunt_orig_meat_rand','hunt_orig_dir_dx','hunt_orig_dir_dy',
):
    if token not in exact: fail(f'exact hunt asset include missing: {token}')

# Port must now use recovered facts while keeping large pixels out of AVR flash.
for token in (
    'HUNT_ANIMAL_SLOTS     2u','HUNT_ENGINE_TICKS     2500u','HUNT_MAX_KILLS        4u',
    'OTBLOB_HUNT_ORIG_ANIMALS_OFFSET','OTBLOB_HUNT_ORIG_HUNTER_OFFSET',
    'exact_class_raw_meat','eligible_species','OregonHuntHunterTick',
    'orig_u8(hunt_orig_delay_base','a->dx=from_left?4:-4','hunt_blob_read',
):
    if token not in core: fail(f'recovered-engine port fact missing: {token}')
for forbidden in ('HUNT_ANIMALS       3u','HUNT_RAW_HIT_SCORE','hunt_game_hunter_mask','hunt_game_animal_mask',
                  '#include "data/generated/hunting/hunt_game_assets.inc"',
                  '#include "data/generated/hunting/hunt_engine_assets.inc"'):
    if forbidden in core: fail(f'obsolete/flash-heavy hunting path still active: {forbidden}')

# Residual A027 exceptions must stay visible until replaced.
for token in (
    'HUNT_DISPLAY_FIELDS   1464u','Original regional scenery','LC RNG is exact.',
    'advance_projectile','original_region','collision resolver','projectile',
    'Uzebox-only direct aiming convenience',
):
    if token not in core: fail(f'residual hunting exception disclosure missing: {token}')
if 'Capture-derived fallback: NOT yet proven' not in asset:
    fail('remaining capture-derived field is not explicitly labeled')

# The historical capture fallback stays an engineering asset, outside the
# release. Production regional fields use the recovered D430/corpse bank.
parts={p['name']:p for p in blobmeta['parts']}
if 'hunt_game_bg_packed' in parts:fail('obsolete capture fallback still occupies the resident release')
p=parts.get('hunt_scenery')
if not p or p['length']!=2916:fail('exact scenery/corpse payload is missing or truncated')

print('Hunting-game verification PASS')
print(f'  recovered LC: {sha}')
print('  exact now: $E003 entry, 2 slots, 2500 ticks, 6 class tables, 18 animal + 15 hunter frames, controls, raw-meat ranges')
print('  exact wrapper: ammo/meat/capacity/one-day HUNT.LIB behavior')
print('  remaining A027: input-timer seed clock, variable real-time cadence and platform controls')
