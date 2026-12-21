"""Retain ROM evidence for the remaining optional-fighter work.

This is a recovery report, not a claim that every listed rule is implemented.
"""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1]
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def lorom(bank,address):
    return ((bank&63)<<15)+(address&32767)
rapid=[list(rom[lorom(0xbf,a):lorom(0xbf,a)+8]) for a in (0xf2d2,0xf2da)]
assert rapid==[[0,7,15,5,12,5,9,5],[0,112,15,5,12,5,9,5]]
duration=list(struct.unpack_from('<3H',rom,lorom(0xbf,0xff10)))
assert duration==[300,420,600]
rules={
 'rom_sha256':hashlib.sha256(rom).hexdigest(),
 'adon':{'implemented':True,'rapid_tables':rapid,'latch_updates':24,
   'level_three_gate':'C68049; C67C9D..C67CED; animation +1F low bits == 4',
   'recognizer':'C6094E/C60956 -> C60C39..C60D15',
   'finishers':'C67CF1..C67D4F; profiles 72 and 73',
   'captures':['adon-endings-whiff','adon-endings-hit']},
 'sodom_counter':{'implemented':True,
   'gate':'C0A44F reads defender animation descriptor byte 5; value 4 -> C0A4C2',
   'reaction_six':'C0A4E7: hurtbox bit 1 and attack record byte 9 == 6',
   'descending_normal':'C0A4F9: hurtbox bit 0, airborne, descending; exclude original special/super categories; attacker in front; original horizontal distance < 53',
   'transition':'C15491 sets move +B6=22; owner pause 12, victim pause 16; C1640F attaches victim',
   'capture':'sodom-counter-success; all three strengths',
   'scope':'Victim sequence, captured damage and release velocity; descent uses scaled port timeline heights. The separate failed-stance damage multiplier is not imported.'},
 'sodom_recovery':{'implemented':False,
   'command':'C61A64..C61A84, BF:F198 back/down-back/down + kick',
   'eligibility':'C10349 -> C10F27; reaction state words 0202/0202, airborne, alive, no pause; +99 and FC3E gates',
   'destination':'special +B6=12, strength +77=2; successful controller capture still needed'},
 'rose_reflect':{'implemented':False,
   'spawn':'C69331..C693B8, projectile/effect type 0x16',
   'return':'C5D0CC..C5D169: flip face, three-update delay, negate horizontal velocity and acceleration',
   'upward_velocity_table':list(struct.unpack_from('<8h',rom,lorom(0xbf,0xe916))),
   'captures':'rose-objects-reflect; MP fixture needs a later incoming projectile'},
 'rose_illusion':{'implemented':False,
   'spawn':'C6A2D4 -> FDFDE0, three type-0x17 objects; C5C90A creates charging graphics, not the delayed fighters',
   'history':'FDFF6C reads 6-byte records from 7F:7600 or 7F:7780; wraps at 0x180 (64 records)',
   'delays':[6,12,18],
   'duration_table':duration,
   'duration_reader':'FDFF59 forces Y=0; adds first duration-table word to per-copy 16/8/0 offsets in this SNES ROM',
   'handlers':'C59C96..C59D48; FDFEDE contact descriptor handling',
   'captures':'rose-objects-illusion; damaging-contact and termination captures still needed'}
}
out=R/'build/recovered-combat/remaining-move-rules.json'
out.write_text(json.dumps(rules,indent=2))
print(out)
