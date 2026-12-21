"""The compact-pass comparison shares specialized noncombat handlers.

Their intentional original-disk changes are independently checked by
check_rom_noncombat.py. The frozen remake no longer supplies these deadlines.
"""
import re

def use_rom_noncombat_helpers(text):
    edits=[]
    for p in 'AB':
        ref='reftempsB' if p=='B' else 'reftemps';b=int(p=='B')
        for state in range(24,32):
            pattern=rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{p}\s*==\s*{state}\s*\)\s*\{{'
            anchor=text.find("barb_management_"+p+":")
            if anchor<0:continue
            for m in re.compile(pattern).finditer(text,anchor):
                end=m.end();depth=1
                while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
                if state<26:body=f'BarbarianHandleJump(g,&GOTOU,temps,&{ref},{b});'
                else:body=f'BarbarianLogicContext rc={{temps,reftemps,reftempsB,GOTOU}}; BarbarianHandleCrouch(g,&rc,{b}); GOTOU=rc.jump; reftemps=rc.refA; reftempsB=rc.refB;'
                edits.append((m.end(),end-1,body))
    for a,b,s in reversed(sorted(edits)):text=text[:a]+s+text[b:]
    return text
