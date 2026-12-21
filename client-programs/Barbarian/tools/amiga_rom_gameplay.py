"""Explicit original-disk scoring and non-attack state overrides.

Applied after the frozen remake and attack phase corrections. See the original
reaction tables/captures under build/amiga-other and docs/amiga-gameplay-audit.md.
"""
import re
from amiga_timings import port_blocks
from amiga_contacts import attack_roll_model

def guard_entry(p,state):
    b=int(p=='B');mirror=(state==40 or state==44);right=b==mirror
    high=state in (38,40);end=2 if b else 1;tag=24 if b else 26
    ref='reftempsB' if b else 'reftemps';x=f'x{p}'
    body=f'{x} + 4' if right else x;weapon=x if right else f'{x} + 4'
    delta='- 1' if right else '+ 1'
    lines=[' '.join(f'x{k}{p} = {body};' for k in 'FTMG'),f'xAtt{p}={weapon}; yG{p}=20;']
    attack=(52 if high else 56)+int(mirror)
    gate=f'attaque{p} == 1'+(' && demo == 0' if not b else '')
    lines.append(f'if ( GOTOU == 0 && {gate} ) {{ joueur{p}={attack}; {p}occupe=1; {ref}=temps; GOTOU={tag}; }};')
    if high:
        rows=[(14,f'protegeH{p}=1; joueur{p}={39+2*int(mirror)}; sprite{p}=17; {p}occupe=0;'),
              (8,f'sprite{p}=17;'),
              (7,f'{x}={x} {delta}; sprite{p}=17; Mix_PlayChannel({b+1}, BARB_SFX_GUARD, 0);'),
              (1,f'sprite{p}=6;'),(0,f'{x}={x} {delta}; sprite{p}=6;')]
    else:
        lines.append(f'decapite{p}=1;')
        rows=[(7,f'decapite{p}=0; protegeD{p}=1; joueur{p}={43+2*int(mirror)}; sprite{p}=18; {p}occupe=0; Mix_PlayChannel({b+1}, BARB_SFX_GUARD, 0);'),
              (0,f'sprite{p}=17;')]
    for age,actions in rows:lines.append(f'if ( GOTOU == 0 && temps >= {ref} + {age} ) {{ {actions} GOTOU={end}; }};')
    return re.sub(r'(?<![<>=!])=(?!=)', ' = ', '\n'.join(lines))+'\n'

def recovery(p,state):
    b=int(p=='B');mirror=state in (71,75);right=b==mirror
    fall=state in (73,75);ref='reftempsB' if b else 'reftemps'
    x=f'x{p}';body=x if right else f'{x}+4';weapon=body
    sign='-' if right else '+';end=b+1
    lines=[f'attente{p}=0; xAtt{p}={weapon};',
           ' '.join(f'x{k}{p}={body};' for k in 'FTMG')]
    if fall:
        lines.append(f'if ( GOTOU == 0 && temps == {ref} + 2 ) {{ BarbarianFallSound(g,{b}); }};')
    finish=28 if fall else 21
    rows=[(finish,f'sprite{p}=0; joueur{p}={int(mirror)}; {p}occupe=0;')]
    if fall:
        rows += [(21,f'sprite{p}=59;'),(14,f'sprite{p}=47;'),
                 (8,f'sprite{p}=46;'),(7,f'{x}={x}{sign}3; sang{p}=0; sprite{p}=46;'),
                 (1,f'sprite{p}=45;'),(0,f'sprite{p}=45;')]
    else:
        normal=f'{x}+4' if right else x
        rows += [(14,f'sprite{p}=0; '+ ' '.join(f'x{k}{p}={normal};' for k in 'FTMG')),
                 (8,f'sprite{p}=43;'),(7,f'{x}={x}{sign}2; sang{p}=0; sprite{p}=43;'),
                 (1,f'sprite{p}=44;'),(0,f'sprite{p}=44;')]
    for age,actions in rows:lines.append(f'if ( GOTOU == 0 && temps >= {ref} + {age} ) {{ {actions} GOTOU={end}; }};')
    return re.sub(r'(?<![<>=!])=(?!=)', ' = ', '\n'.join(lines))+'\n'

def roll(p,state,body):
    """Original five seven-tick phases; retain the port's crossing resolver."""
    b=int(p=='B');mirror=state in (34,37);right=b==mirror
    forward=state in (32,34);ref='reftempsB' if b else 'reftemps';end=b+1
    x=f'x{p}';direction=(1 if right else -1)*(1 if forward else -1)
    first=re.search(r'if\s*\(\s*(?:GOTOU\s*==\s*0\s*&&\s*)?temps > reftempsB? \+ 38\s*\)\s*\{([^{}]*)\};?',body)
    if not first:raise ValueError(('roll shape',p,state))
    prefix=body[:first.start()];finish=first[1]
    # The final one-cell forward displacement belongs to the rising phase28.
    if forward:finish=re.sub(rf'x{p}\s*=\s*x{p}\s*[+-]\s*1;\s*','',finish)
    else:finish=f'yT{p}=16; '+finish
    lines=[prefix,f'if ( GOTOU == 0 && temps >= {ref} + 35 ) {{ {finish} }};']
    poses=[11,12,13,14,16] if forward else [16,14,13,12,11]
    moves=[1,4,2,4,1] if forward else [1,5,2,2,0]
    for phase in reversed(range(5)):
        age=phase*7;pose=poses[phase]
        # Hold rows prevent movement/contact/sound events repeating each tick.
        lines.append(f'if ( GOTOU == 0 && temps >= {ref} + {age+1} ) {{ sprite{p}={pose}; GOTOU={end}; }};')
        actions=f'sprite{p}={pose};'
        if moves[phase]:actions+=f' {x}={x}+{moves[phase]*direction};'
        if phase==2:actions+=f' Mix_PlayChannel({end}, BARB_SFX_ROLL, 0);'
        offset=(5 if right else -1) if forward and phase in (1,2,3) else (0 if right else 4)
        actions+=f' xAtt{p}={x}+{offset};'
        lines.append(f'if ( GOTOU == 0 && temps >= {ref} + {age} ) {{ {actions} GOTOU={end}; }};')
    label=re.search(r'(amiga_attack_[AB]_\d+:\s*;)',body)
    if label:lines.append(label[1])
    if b and forward:
        # A consumes B's published pulse on its next slot. Record the new roll
        # rules before the physical resolver moves B away from that pulse.
        # The existing entry state queues the reaction without adding bytes.
        if label:
            # Expanded oracle deliberately does not call the production helper.
            lines.append("{\n"+attack_roll_model("A",outgoing=True)+"""
            u8 immune=spriteA==17 && (joueurA==42 || joueurA==44 ||
                ((joueurA==28 || joueurA==31) && protegeDA==2));
            u8 eligible=(u8)spriteA<4 ||
                ((u8)(joueurA-26)<6 && (spriteA==9 || spriteA==10)) ||
                ((u8)(joueurA-38)<4 && (spriteA==6 || spriteA==17)) ||
                ((joueurA==43 || joueurA==45) && spriteA==18);
            s16 gap=sens==9?xB-xA:xA-xB;
            if((sens==6 || sens==9) && (joueurB==32 || joueurB==34) &&
                !immune && (eligible || attackRoll) && attackRule &&
                (attackRule!=1 || spriteB==12) && (u8)(spriteB-12)<3 &&
                (u16)gap<=(attackRule==3 || spriteB==13) && xAttB==(s8)(xB+(sens==9?-1:5))){
                positionSANG=yGA; joueurA=72+2*(sens==9); Aoccupe=1;
            }
            }""")
        else:
            lines.append('u8 outgoing=BarbarianContact(g,2); if(outgoing){joueurA=outgoing;Aoccupe=1;}')
    return re.sub(r'(?<![<>=!])=(?!=)', ' = ', '\n'.join(lines)).replace('+-','-')+'\n'

def restore_rom_gameplay(text):
    # An accepted neutral input leaves a one-phase middle-guard exit. Reuse
    # the seven-tick rise state with canonical protegeD==2, without new bytes.
    for p in 'AB':
        ref='reftempsB' if p=='B' else 'reftemps';tag=24 if p=='B' else 26
        match=re.search(rf'if\s*\(\s*GOTOU\s*==\s*0\s*\)\s*\{{\s*spriteavance{p}\s*=',text)
        if match:
            exit=f'if ( GOTOU == 0 && (joueur{p} == 43 || joueur{p} == 45) ) {{ joueur{p}=sens+22; protegeD{p}=2; {p}occupe=1; {ref}=temps; GOTOU={tag}; }};\n'
            text=text[:match.start()]+exit+text[match.start():]
    # Original collision tables omit hurt/falling selectors. Standing phase
    # of ordinary recovery becomes vulnerable again after fourteen ticks.
    for p in 'AB':
        tag=24 if p=='B' else 26
        ref='reftempsB' if p=='B' else 'reftemps'
        pattern=rf'(//[^\n]*degats sur joueur{p}[^\n]*\n)'
        gate=f'if ( GOTOU == 0 && ((u8)(sprite{p}-43)<5 || sprite{p}==59) ) {{ GOTOU={tag}; }};\n'
        text=re.sub(pattern,lambda m:m[0]+gate,text,count=1)
    edits=[]
    for p in 'AB':
        other='B' if p=='A' else 'A';victim=int(p=='B')
        for state,(start,end) in port_blocks(text,p).items():
            if state in (32,34,36,37):
                edits.append((start,end,roll(p,state,text[start:end])));continue
            if state in (38,40,42,44):
                edits.append((start,end,'\n'+guard_entry(p,state)));continue
            if state in (69,71,73,75):
                edits.append((start,end,'\n'+recovery(p,state)));continue
            if state not in (68,70,72,74):continue
            body=text[start:end]
            if state in (68,70):
                # Original crouch entry/rise selectors13/59 turn decapitation
                # into a normal125-point hit, even before the held duck pose.
                body=re.sub(rf'decapite{p}\s*==\s*1',f'decapite{p} == 1 && sprite{p} != 9',body)
                body=re.sub(rf'score{other}\s*=\s*score{other}\s*\+\s*250;',f'BarbarianAwardHit(g,{victim},1);',body)
                body=re.sub(rf'(vie{p}\s*=\s*vie{p}\s*-\s*1;)',f'BarbarianAwardHit(g,{victim},0); '+r'\1',body)
            else:
                body=re.sub(rf'score{other}\s*=\s*score{other}\s*\+\s*100;',f'BarbarianAwardHit(g,{victim},2);',body)
                body=re.sub(rf'score{other}\s*=\s*score{other}\s*(?:-\s*100|\+\s*150);','',body)
            mirror=state in (70,74);right=(p=='B')==mirror
            sign='-' if right else '+'
            next_state=state+1;pose=44 if state in (68,70) else 45
            body=re.sub(rf'(joueur{p}\s*=\s*{next_state}\s*[,;])',rf'\1 sprite{p}={pose}; x{p}=x{p}{sign}2;',body)
            edits.append((start,end,body))
    for start,end,body in reversed(sorted(edits)):text=text[:start]+body+text[end:]
    # All remaining 100/250 awards are pre-contact awards; do not double count.
    text,n=re.subn(r'score([AB])\s*=\s*score\1\s*\+\s*(?:100|250)\s*[,;]\s*','',text)
    if n not in (0,6):raise ValueError(('contact award shape',n))
    return text
