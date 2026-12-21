"""Emit the modeled round reset in the original assignment order."""
import re
from amiga_attacks import ROOT, ALIASES, FIELDS

IGNORED={'sensimageA','sensimageB','xSPRt2','sonrigole','gnomerigole','Finishedderigoler'}
ALIASES={**ALIASES,'Game':'jeu','entreeSorceror':'entreesorcier','tempsFinished':'tempsfini',
         'transitionFinishede':'transitionfinie'}


def round_reset():
    text=(ROOT/'reference/amiga-remake/barbarian.c').read_text()
    body=re.search(r'^InitVariables:\s*\n(.*?)^decor:',text,re.M|re.S)[1]
    code=['/* Generated from original InitVariables, preserving assignment order. */',
          'static void BarbarianResetRound(BarbarianState *g){']
    ignored=[]
    for line in body.splitlines():
        line=line.split("'",1)[0].strip()
        if not line or line.startswith('//'): continue
        for statement in line.split(':'):
            statement=statement.strip()
            if not statement: continue
            field,value=re.fullmatch(r'(\w+)\s*=\s*(.+)',statement).groups()
            if field in IGNORED:
                ignored.append(field);continue
            field=ALIASES.get(field,field)
            if field not in FIELDS: raise ValueError(field)
            if value.startswith('"'):
                value=str({'normal':6,'debout':0,'InProgress':1}[value.strip('"')])
            def qualify(match):
                name=ALIASES.get(match[0],match[0])
                if name not in FIELDS: raise ValueError(name)
                return 'g->'+name
            value=re.sub(r'\b[A-Za-z_]\w*\b',qualify,value)
            code.append(f'    g->{field} = {value};')
    code.append('    g->chronoPart = 0; /* Amiga-ROM round timer fraction. */')
    code.append('}')
    return '\n'.join(code)+'\n',ignored


def restore_intro(text):
    pattern=re.compile(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*entree\s*==\s*1\s*\)\s*\{')
    for match in pattern.finditer(text):
        end,depth=match.end(),1
        while depth:
            depth+=(text[end]=='{')-(text[end]=='}');end+=1
        if 'lancerintro' not in text[match.end():end]: continue
        replacement='''if ( GOTOU == 0 && entree == 1 ) {
         if ( lancerintro == 1 ) {
             Mix_PlayChannel(1, prepare, 0);
             lancerintro = 0;
         }
         levier1 = 6; GOTOU = 25;
     }'''
        return text[:match.start()]+replacement+text[end:]
    return text


def restore_rom_round_timer(text):
    # The supplied 1988 Amiga binary starts 450 internal tenths (HUD 45).
    # Keep the remake's whole-unit bonus path; reset the fractional clock too.
    return re.sub(r'chronometre\s*=\s*60\s*;',
                  'chronometre = 45; g->chronoPart = 0; chrono = temps;', text)
