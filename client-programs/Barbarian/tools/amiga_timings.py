"""Import auditable animation deadlines from the authoritative remake source.

Only blocks with the same ordered number of strict timer conditions qualify.
Different shapes remain unchanged and are listed as pending, never guessed.
This changes deadlines/reference timers, not the associated port actions.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
STATE_NAMES = {0:'debout',1:'deboutR',2:'attente',3:'attenteR',32:'rouladeAV',
  33:'finderoulade',34:'rouladeAVR',35:'finderouladeR',36:'rouladeAR',37:'rouladeARR',
  38:'ProtectH1',39:'ProtectH',40:'ProtectHR1',41:'ProtectHR',42:'ProtectD1',43:'ProtectD',
  44:'ProtectDR1',45:'ProtectDR',46:'cou',47:'couR',48:'devant',49:'devantR',50:'genou',
  51:'genouR',52:'araignee',53:'araigneeR',54:'coupdepied',55:'coupdepiedR',56:'coupdetete',
  57:'coupdeteteR',58:'decapite',59:'decapiteR',60:'front',61:'frontR',62:'retourne',
  63:'retourneR',64:'vainqueur',65:'vainqueurR',66:'vainqueurKO',67:'vainqueurKOR',
  68:'touche',69:'touche1',70:'toucheR',71:'touche1R',72:'Fall',73:'Fall1',74:'FallR',
  75:'Fall1R',78:'Dead',79:'DeadR',80:'Deaddecap',81:'DeaddecapR',82:'Sorceror'}
TIMER = re.compile(r'\btemps\s*>\s*(reftempsB?)\s*\+\s*(\d+)')


def port_blocks(text, player):
    clean = re.sub(r'/\*.*?\*/|//[^\n]*', lambda m:' '*len(m[0]), text, flags=re.S)
    anchor = re.search(rf'if\s*\(\s*GOTOU\s*==\s*{24 if player=="B" else 26}\s*\)',clean)
    if not anchor:
        return {}
    found = {}
    pattern = re.compile(rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{player}\s*==\s*(\d+)\s*\)\s*\{{')
    for match in pattern.finditer(clean, anchor.end()):
        end, depth = match.end(), 1
        while depth:
            depth += (clean[end]=='{')-(clean[end]=='}')
            end += 1
        state = int(match[1])
        if state in STATE_NAMES and state not in found:
            found[state] = (match.end(),end-1)
    return found


def restore_timings(text):
    source = (ROOT/'reference/amiga-remake/barbarian.c').read_text()
    report = []
    edits = []
    for player in 'AB':
        for state, (start, end) in port_blocks(text, player).items():
            name = 'DeadSorceror' if player=='A' and state==82 else STATE_NAMES[state]
            pattern = rf'^\tif\(Player{player}\s*=\s*"{name}"\)\{{[ \t]*(?:(?://|\x27)[^\n]*)?\n(.*?)^\t\}}'
            blocks = list(re.finditer(pattern,source,re.M|re.S))
            if len(blocks)!=1:
                report.append(dict(player=player,state=state,name=name,status='pending_source_shape'))
                continue
            source_body = re.sub(r'//[^\n]*|\x27[^\n]*', '', blocks[0][1])
            original = list(TIMER.finditer(source_body))
            translated = list(TIMER.finditer(text[start:end]))
            if len(original)!=len(translated):
                report.append(dict(player=player,state=state,name=name,status='pending_condition_count',
                                   source_rows=len(original),port_rows=len(translated)))
                continue
            def order(rows):
                values=[int(row[2]) for row in rows]
                return [(b>a)-(b<a) for a,b in zip(values,values[1:])]
            if order(original)!=order(translated):
                report.append(dict(player=player,state=state,name=name,status='pending_condition_order',
                                   source_rows=len(original),port_rows=len(translated)))
                continue
            changes = 0
            for before, after in zip(translated,original):
                replacement = f'temps > {after[1]} + {after[2]}'
                if (before[1],before[2])!=(after[1],after[2]):
                    edits.append((start+before.start(),start+before.end(),replacement))
                    changes += 1
            report.append(dict(player=player,state=state,name=name,status='matched',
                               source_line=source.count('\n',0,blocks[0].start())+1,
                               source_rows=len(original),corrected_deadlines=changes,
                               source_deadlines=[int(m[2]) for m in original],
                               previous_deadlines=[int(m[2]) for m in translated]))
    for start,end,replacement in reversed(sorted(edits)):
        text = text[:start]+replacement+text[end:]
    return text, report


if __name__=='__main__':
    import json
    report=[]
    for part in ('post_a_pre_b','post_b'):
        _, rows=restore_timings((ROOT/f'tests/reference/logic_{part}.inc').read_text())
        report.extend(rows)
    print(json.dumps(report,indent=2))
