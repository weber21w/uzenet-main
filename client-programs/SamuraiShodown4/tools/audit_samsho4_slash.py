"""Inventory Slash commands against exported, reachable runtime special records.

The historical move sheet is a community checklist, not ROM evidence. Only
exported records (and the two legacy Haohmaru handlers) count as implemented.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

from build_samsho4 import ROSTER
from samsho4_special_commands import COMMANDS, DIRECT, DIRECT_ALIASES, MOTIONS

ROOT=Path(__file__).resolve().parents[1]
NOTES={
    'haohmaru':'Running Shippu Kogetsuzan needs its dedicated trace; the regular rising slash is not that move.',
    'genjuro':'Sanrensatsu follow-ups, card projectile/hold behavior, Kurenai and the close grab need their own state handling.',
    'kazuki':'Only light Enmetsu is present. Flame stocks and their effects on other moves are absent.',
    'jubei':'Delayed 623 captures confirm five/six/eight hits and hit-only follow-up scripts. These branches, the strong follow-up and rapid-slash repetition still need runtime support.',
    'sogetsu':'Tsukigakure is implemented with live opponent-relative destinations and its original turn/vanish timing. Water pillar and bubble projectile remain absent.',
    'kyoshiro':'Only Kaitenkyokubu is present. Fire, lion, frog and aerial effects need auxiliary actors.',
    'ukyo':'Apple slash and low/air Tsubamegaeshi remain absent. Oborogatana is captured, but its contact-dependent path is not exported as a fixed whiff animation.',
    'shizumaru':'Umbrella projectile, Samidaregiri contact-only branches, projectile reflection and held-kick release remain absent.',
    'charlotte':'Rapid Splash Fount and Tri-Slash projectile remain absent.',
    'gaira':'Ground quake, air body attack, Midareuchi and the three grab outcomes remain absent.',
    'hanzo':'Flame projectile, copies, substitutions, teleports, air shuriken and both command grabs remain absent.',
    'amakusa':'Teleports, projectile, diving follow-up, anti-air and reversal remain absent.',
    'zankuro':'Break Down Slash A/B/C and Fists of the Lawless D use executed ROM traces. Gale Slash, Immovable Force and Infinity Cannon remain absent.',
}


def audit(out):
    header=(out/'samsho4_combat_data.h').read_text()
    table=re.search(r'ss4_special_lookup\[\]\[4\]\[4\] FLASH=(.*?);',header)[1]
    lookup=json.loads(table.replace('{','[').replace('}',']'))
    evidence=json.loads((out/'special-reference.json').read_text())
    fighters=[];direct_index=0
    for index,(fighter,_) in enumerate(ROSTER):
        implemented={}
        for move,button,_ in DIRECT.get(fighter,()):
            motion=MOTIONS[next(c.motion for c in COMMANDS[fighter] if c.name==move)]
            proof=evidence[fighter][f'{move}_{button}']
            buttons=button+DIRECT_ALIASES.get(fighter,{}).get((move,button),'')
            for strength in buttons:
                assert lookup[index][motion]['ABCD'.index(strength)]==direct_index
            implemented.setdefault(move,'')
            implemented[move]+=buttons
            assert (proof['raw'] or proof['teleport_distance']) and proof['frames']>0
            direct_index+=1
        if fighter=='haohmaru':
            implemented['kogetsuzan']='ABC'
            implemented['senpu_retsuzan']='ABC'
        moves=[]
        for command in COMMANDS.get(fighter,()):
            done=implemented.get(command.name,'')
            missing=''.join(b for b in command.buttons if b not in done)
            moves.append(dict(name=command.name,motion_candidate=command.motion,
                arcade_buttons=command.buttons,setup=command.setup,
                button_input='hold/release' if command.setup=='charge' else
                    'together' if command.together or command.setup in {'rage','hurt'} else 'alternatives',
                implemented_buttons=done,missing_buttons=missing,
                status='implemented' if done and not missing else 'partial' if done else 'missing',
                command_evidence='executed ROM trace for implemented buttons; checklist candidate for missing buttons'))
        if fighter=='zankuro':
            for name in ('gale_slash','break_down_slash','fists_of_the_lawless','immovable_force','infinity_cannon'):
                if name in implemented:continue
                moves.append(dict(name=name,status='missing',implemented_buttons='',
                    command_evidence='Name from SNK SS4 character page; command not yet ROM-verified'))
        fighters.append(dict(fighter=fighter,moves=moves,notes=NOTES[fighter]))
    assert len(fighters)==13 and sum(len(DIRECT.get(n,())) for n,_ in ROSTER)==direct_index
    rom=out/'SAMSHO4.uze'
    report=dict(scope='Current 13-fighter Slash roster; Bust and removed companion fighters excluded',
        inventory_complete=True,arcade_parity_complete=False,
        evidence_policy='Missing-command candidates are not implemented or claimed ROM-verified.',
        new_move_limits=['New specials use captured mirror-match reactions; mixed defenders use existing generic hit/fall clips.',
                         'Guard/rebound rules retain the port model; per-special arcade guard/chip traces are not yet imported.',
                         'The CPU selects supported special motions using the port decision model; exact arcade AI is not reproduced.'],
        sources=[dict(kind='executed ROM',path='assets/arcade-rom',
                      special_reference=str((out/'special-reference.json').relative_to(ROOT))),
                 dict(kind='community checklist',url='https://db.hfsplay.fr/files/2018/10/06/bc212761-7bce-4711-a8fe-0b1c165bbe0f.pdf'),
                 dict(kind='SNK boss move names',url='https://samuraianiv.snk-corp.co.jp/english/character/zankuro/index.php')],
        rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest() if rom.exists() else None,
        fighters=fighters)
    (out/'slash-move-audit.json').write_text(json.dumps(report,indent=2)+'\n')
    for fighter in fighters:
        print(fighter['fighter']+': '+', '.join(m['name']+' ['+m['status']+']' for m in fighter['moves']))
    return report


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=ROOT/'build/samsho4')
    audit(parser.parse_args().output.resolve())
