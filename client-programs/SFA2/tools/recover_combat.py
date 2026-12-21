"""Recover original loaded animation/collision records with code provenance.

All coordinates remain in original SNES units. No runtime balance changes.
"""
import hashlib
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/recovered-combat'
ROM = (ROOT / 'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
BUTTONS = [1, 9, 10, 0, 8, 11]
GROUPS = ['standing_whiff', 'standing_contact', 'standing_guard', 'crouching_whiff']

def word(data, offset):
    return int.from_bytes(data[offset:offset+2], 'little')

def sha(data):
    return hashlib.sha256(data).hexdigest()

def box(data):
    dx, dy, rx = struct.unpack('bbb', data[:3])
    return dict(dx=dx, dy=dy, half_width=rx, half_height=data[3])

def fighter(ram, base):
    assert ram[base+0xee] in (0x7e,0x7f)
    bank_offset=(ram[base+0xee]-0x7e)*65536
    char = ram[base+0xa2]
    animation = bank_offset+word(ram, base+0x1a)
    entry = ram[animation:animation+4]
    descriptor = bank_offset+word(ram, base+0x1c)
    expected = bank_offset+word(ram, base+0xf6) + word(ROM, 0x1f9f92 + char*2) + entry[3]*16
    # State code can explicitly replace a descriptor (e.g. recovery/guard).
    # Preserve these overrides rather than treating animation pose as hitboxes.
    descriptor_override = descriptor != expected
    record = ram[descriptor:descriptor+16]
    hurts = []
    for slot in range(3):
        if record[slot]:
            address = bank_offset+word(ram, base+0xd6+slot*2) + record[slot]*4
            hurts.append(dict(slot=slot, index=record[slot], address=address,
                              **box(ram[address:address+4])))
    attack = None
    if record[3]:
        address = bank_offset+word(ram, base+0xdc) + record[3]*28
        attack = dict(index=record[3], address=address,
                      raw=ram[address:address+28].hex(),
                      contact_pause_ticks=ram[address+13]&31,
                      **box(ram[address:address+4]))
    return dict(character=char, state=list(ram[base+4:base+8]),
                x=word(ram,base+9), y=word(ram,base+12), flip=bool(ram[base+0x13]),
                hp=word(ram,base+0x3e), pause_counter=ram[base+0x2e],
                animation=animation, entry=list(entry),
                timer=ram[base+0x1e], flags=ram[base+0x1f],
                descriptor=descriptor, descriptor_override=descriptor_override,
                descriptor_raw=record.hex(), hurts=hurts, attack=attack)

def sequence(ram, address, base):
    """Straight-line entries only; preserve terminal entry and branch operand."""
    rows=[]
    for i in range(128):
        ptr=address+i*4
        duration,flags,pose,index=ram[ptr:ptr+4]
        desc=base+index*16
        row=dict(address=ptr,duration=duration,flags=flags,pose=pose,
                 descriptor_index=index,attack_index=ram[desc+3])
        rows.append(row)
        if flags&128:
            row['next_relative_word']=word(ram,ptr+4)
            return rows
    raise ValueError('Unterminated animation sequence')

def recover(name):
    folder=ROOT/f'build/reference-timing/combat-{name}'
    initial=(folder/'003600.wram').read_bytes()
    data_start=word(initial,0x7f6); collision_start=word(initial,0x7f8)
    collision_end=word(initial,0x7fa)
    blob=initial[data_start:collision_end]
    (OUT/f'{name}-loaded-data.bin').write_bytes(blob)
    scenarios=[]; descriptors={}; attacks={}; hurtsets=[{}, {}, {}]
    for phase in range(8,32):
        frames=[]
        for age in range(150):
            number=2400+phase*150+age
            ram=(folder/f'{number:06d}.wram').read_bytes()
            assert len(ram)==131072
            players=[fighter(ram,b) for b in (0x700,0x980)]
            meta=json.loads((folder/f'{number:06d}.json').read_text())
            frames.append(dict(age=age,input_p1=meta['input_p1'],input_p2=meta['input_p2'],players=players))
            p=players[0];descriptors[p['descriptor']]=p['descriptor_raw']
            if p['attack']:attacks[p['attack']['index']]=p['attack']
            for h in p['hurts']:hurtsets[h['slot']][h['index']]=h
        # Locate the input-triggered attack state, without assigning strength names.
        action=[f for f in frames if f['age']>=10 and f['players'][0]['state'][2]==10]
        summary={}
        if action:
            first=action[0]; a=first['players'][0]
            ram=(folder/f'{2400+phase*150+first["age"]:06d}.wram').read_bytes()
            table=word(ram,0x7f6)+word(ROM,0x1f9f92+a['character']*2)
            entries=sequence(ram,a['animation'],table)
            ordinary=[e for e in entries if e['duration']!=255]
            active=[i for i,e in enumerate(ordinary) if e['attack_index']]
            summary=dict(first_observed_attack_age=first['age'],
                         last_observed_attack_age=action[-1]['age'], entries=entries,
                         stored_duration_sum=sum(e['duration'] for e in ordinary),
                         attack_record_ticks=sum(e['duration'] for e in ordinary if e['attack_index']))
            if active:
                summary['ticks_before_first_attack_record']=sum(e['duration'] for e in ordinary[:active[0]])
                summary['ticks_after_last_attack_record']=sum(e['duration'] for e in ordinary[active[-1]+1:])
        scenarios.append(dict(group=GROUPS[(phase-8)//6],libretro_button=BUTTONS[(phase-8)%6],
                              opponent_hp_start=frames[0]['players'][1]['hp'],
                              opponent_hp_end=frames[-1]['players'][1]['hp'],summary=summary,frames=frames))
    result=dict(character=name,rom_sha256=sha(ROM),loaded_data_start=data_start,
                loaded_data_end=collision_end,loaded_data_sha256=sha(blob),
                animation_bytes=collision_start-data_start,collision_bytes=collision_end-collision_start,
                observed_descriptors=descriptors,observed_attack_records=attacks,
                observed_hurtboxes=hurtsets,scenarios=scenarios)
    (OUT/f'{name}.json').write_text(json.dumps(result,indent=2)+'\n')
    compact=[]
    for s in scenarios:
        q=dict(s['summary']);q.pop('entries',None)
        row=dict(group=s['group'],button=s['libretro_button'],hp_lost=s['opponent_hp_start']-s['opponent_hp_end'],**q)
        compact.append(row);print(name,row,flush=True)
    return dict(character=name,frames_checked=3600,summary=compact,
                observed_descriptors=len(descriptors),observed_attack_records=len(attacks),
                observed_hurtboxes=[len(x) for x in hurtsets],
                descriptor_overrides=sum(p['descriptor_override'] for s in scenarios for f in s['frames'] for p in f['players']))

def main():
    OUT.mkdir(exist_ok=True)
    report=dict(rom_sha256=sha(ROM),characters=[recover(n) for n in ('ryu','ken')],
                source_sha256={p:sha((ROOT/p).read_bytes()) for p in
                    ['tools/capture.cpp','tools/recover_combat.py','tools/snes9x-visible-frame.patch']},
                available_capture_binary_sha256={p.name:sha(p.read_bytes()) for p in
                    (ROOT/'build').glob('capture*.exe')},
                provenance={
                    'animation_timer':'C1:ED3F-EDB7: decrement +1E, advance 4-byte entries, load duration/flags/pose/descriptor index',
                    'descriptor':'C1:EE94-EEB2: index*16 + word(BF:9F92 + character*2) + fighter+F6, in bank fighter+EE',
                    'attack':'C0:A1BF-A1E9: descriptor[3], nonzero index * 28 + fighter+DC',
                    'hurt':'C0:A219-A2DD: descriptor[0..2], nonzero index * 4 + fighter+D6/D8/DA',
                    'overlap':'C0:ABD1-ACD3: mirrored signed dx, signed dy subtracted from world Y, half extents, strict overlap',
                    'table_bank':'Live instruction trace establishes DB=BF; BF:9F92 maps to file 1F9F92',
                    'contact_pause':'C0:A42B-A445: attack[13]&31 -> victim+2E and attacker+2E; attacker value divided by 4 when attacker+27 is nonzero. C1:C2F6-C30E skips normal update while nonzero.',
                },limitations=[
                    'Stored animation ticks are not necessarily video fields or complete action recovery.',
                    'An attack record being selected does not prove hit eligibility: state, invulnerability and contact latches also gate collision.',
                    'Attack record bytes other than geometry and contact-pause bits are preserved raw; damage/stun/flags are not yet decoded.',
                    'Strength names are not assigned from button IDs alone.',
                    'Loaded blobs include all bytes in allocated ranges, not proof every move or record is understood.',
                    'Live descriptors sometimes override the animation-selected record; actual pointer is retained and overrides counted.',
                    'Specials, throws, air normals, cancels, complete contact-pause semantics and full pushbox rules remain outside this pass.',
                ])
    (OUT/'report.json').write_text(json.dumps(report,indent=2)+'\n')

if __name__=='__main__':main()
