"""Original-disk phase cadence overrides after the frozen remake translation.

Seven PAL ticks per script phase, completion at the end of the last phase.
Collision checks are pulses at phase entry (the ROM checks once per update),
not repeated damage every 50 Hz tick while a damaging picture remains held.
See docs/amiga-attack-timing.md and data/amiga-rom-attack-timing.json.
"""
import re
from amiga_timings import port_blocks
MAPS={
 46:{45:34,40:27,31:14,30:13,16:7,15:6,4:0,3:None},
 48:{45:34,40:27,21:14,20:13,11:7,10:6},
 50:{45:34,40:27,21:14,20:13,11:7,10:6},
 52:{24:27,19:21,18:20,13:14,12:13,7:7,6:6},
 54:{15:6,16:7,30:13,45:20,50:27},
 56:{37:20,29:14,28:13,20:7,19:6,9:None,1:None},
 60:{45:34,35:27,30:27,24:14,23:13,6:7,5:6,3:None},
}

def decapitation(player,mirrored):
    p=player;b=int(p=='B');right=b==mirrored;d=1 if right else -1
    ref='reftempsB' if b else 'reftemps';end=2 if b else 1
    x=f'x{p}';neutral=x if right else f'{x} + 4'
    attack=f'{x} + 6' if right else f'{x} - 2'
    body=([(3,2,2,4),(1,2,2,0)][not right])
    lines=[f'decapite{p} = 0; yAtt{p} = yT{p};',
           ' '.join(f'x{k}{p} = {x} + {v};' for k,v in zip('FTMG',body))]
    rows=[(49,f'{p}occupe = 0; sprite{p} = 0; joueur{p} = {mirrored};'),
          (43,f'sprite{p} = 19; xAtt{p} = {neutral};'),
          (42,f'{x} = {x} + {d}; sprite{p} = 19; xAtt{p} = {neutral};'),
          (29,f'sprite{p} = 20; xAtt{p} = {neutral};'),
          (28,f'Mix_PlayChannel({2 if b else 1}, BARB_SFX_MISS, 0); sprite{p} = 20; xT{p} = {neutral}; xAtt{p} = {attack};'),
          (22,f'sprite{p} = 19; xAtt{p} = {neutral};'),
          (21,f'{x} = {x} + {d}; sprite{p} = 19; xAtt{p} = {neutral};'),
          (15,f'sprite{p} = 39; xAtt{p} = {neutral};'),
          (14,f'{x} = {x} + {d}; sprite{p} = 39; xAtt{p} = {neutral};'),
          (8,f'sprite{p} = 38; xAtt{p} = {neutral};'),
          (7,f'Mix_PlayChannel({2 if b else 1}, BARB_SFX_NECKSWING, 0); {x} = {x} + {d}; sprite{p} = 38; xAtt{p} = {neutral};'),
          (1,f'sprite{p} = 37; xAtt{p} = {neutral};'),
          (0,f'{x} = {x} + {2*d}; sprite{p} = 37; xAtt{p} = {neutral};')]
    for age,actions in rows:
        lines.append(f'if ( GOTOU == 0 && temps >= {ref} + {age} ) {{ {actions} GOTOU = {end}; }};')
    return '\n'.join(lines).replace('+ -', '- ')+'\n'

def restore_rom_attack_timings(text):
    edits=[]
    for player in 'AB':
        for state,(start,end) in port_blocks(text,player).items():
            base=state&~1
            if base==58:
                edits.append((start,end,'\n'+decapitation(player,state&1)));continue
            if base not in MAPS:continue
            body=text[start:end];p=player
            if player=='B' and state==48:
                # The remake omitted the early exit and overwrote pose22.
                stop=' GOTOU = 2;' + (' goto amiga_attack_B_48;' if 'amiga_attack_B_48' in body else '')
                body=re.sub(r'(spriteB\s*=\s*22;\s*yAttB\s*=\s*yMB;)(?!\s*GOTOU)',lambda m:m[1]+stop,body)
            if base==56:
                # The ROM changes the image origin, not the actor's world X.
                body=re.sub(rf'x{p}\s*=\s*x{p}\s*[+-]\s*1;\s*','',body)
                body=re.sub(rf'if\s*\(\s*(?:GOTOU\s*==\s*0\s*&&\s*)?temps > reftempsB? \+ 18\s*\)\s*\{{.*?\}};?', '',body,flags=re.S)
            def timer(m):
                old=int(m[2]);
                if old not in MAPS[base]:raise ValueError((player,state,old))
                new=MAPS[base][old]
                return f'temps >= {m[1]} + 0' if new is None else f'temps > {m[1]} + {new}'
            body=re.sub(r'temps > (reftempsB?) \+ (\d+)',timer,body)
            if base==46 and p=='A':
                # Original command18 (rotating grunt) is in phase1, not entry.
                grunt='BarbarianGruntSound(g);'
                if grunt in body:body=body.replace(grunt,'')
                else:
                    first=re.search(r'songrogne\s*=\s*songrogne\s*\+\s*1;',body)
                    last=re.search(r'if\s*\(\s*songrogne\s*==\s*6\s*\)\s*\{[^{}]+\};?',body)
                    if not first or not last:raise ValueError('neck grunt source shape')
                    grunt=body[first.start():last.end()];body=body[:first.start()]+body[last.end():]
                body,n=re.subn(r'(temps > reftemps \+ 6\s*\)\s*\{)',lambda m:m[1]+' '+grunt,body)
                if n!=1:raise ValueError('neck grunt phase')
            if base in (46,48,50,60):
                # ROM sound1 precedes the damaging selector, not the wind-up.
                body=re.sub(r'(?:Mix_PlayChannel|BarbarianMixPlayChannel)\(\d, BARB_SFX_MISS, 0\);\s*','',body)
                sound=f'Mix_PlayChannel({2 if p=="B" else 1}, BARB_SFX_MISS, 0);'
                if 'amiga_attack_' in body:sound=sound.replace('Mix_PlayChannel','BarbarianMixPlayChannel')
                pattern=r'(if\s*\(\s*(?:GOTOU\s*==\s*0\s*&&\s*)?temps > (reftempsB?) \+ 13\s*\)\s*\{)'
                body,n=re.subn(pattern,lambda m:f'if ( GOTOU == 0 && temps > {m[2]} + 13 ) {{ {sound} }};\n'+m[1],body)
                if n!=1:raise ValueError(('strike sound',p,state,n))
            if base==52:
                # Both original twirl selectors5/7 carry attack profiles.
                # The first pulse follows the same spatial attack convention.
                right=(p=='B')==(state&1)
                neutral=f'x{p}' if right else f'x{p} + 4'
                attack=f'x{p} + 5' if right else f'x{p} - 1'
                # Only the phase7 one-shot branch, before its next-player GOTO.
                neutral_pattern=rf'x{p}' if right else rf'x{p}\s*\+\s*4'
                pattern=rf'(temps > reftempsB? \+ 6\s*\)\s*\{{.*?sprite{p}\s*=\s*27;\s*)xAtt{p}\s*=\s*{neutral_pattern};'
                body,n=re.subn(pattern,lambda m:m[1]+f'xAtt{p} = {attack};',body,flags=re.S)
                if n!=1:raise ValueError(('twirl pulse',p,state,n))
            edits.append((start,end,body))
    for start,end,body in reversed(sorted(edits)):text=text[:start]+body+text[end:]
    return text
