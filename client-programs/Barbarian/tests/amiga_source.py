"""Translate narrow, audited original-source blocks for independent checks.

This adapter reads the preserved user-selected file, not port code or generated
timelines. Inline IFs in this hybrid BASIC/C source end at the newline. The
accepted grammar is deliberately small and rejects anything unrecognized.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'reference/amiga-remake/barbarian.c'
STATES = {'debout': 0, 'deboutR': 1, 'devant': 48, 'devantR': 49,
          'decapite': 58, 'decapiteR': 59, 'cou': 46, 'couR': 47,
          'saute': 24, 'sauteR': 25, 'assis': 26, 'assis2': 27, 'releve': 28,
          'assisR': 29, 'assis2R': 30, 'releveR': 31, 'genou': 50, 'genouR': 51}
for name, base in [('avance', 4), ('avanceR', 9), ('recule', 14), ('reculeR', 19)]:
    for phase in range(5):
        key = name.rstrip('R') + (str(phase) if phase else '') + ('R' if name.endswith('R') else '')
        STATES[key] = base + phase
POSES = {'debout': 0, 'marche1': 4, 'marche2': 5, 'marche3': 6,
         'saut1': 7, 'saut2': 8, 'assis1': 9, 'assis2': 10}
POSES.update({name+'R': value for name, value in list(POSES.items())})
STATES.update({
    'ProtectH1':38,'ProtectH':39,'ProtectHR1':40,'ProtectHR':41,
    'ProtectD1':42,'ProtectD':43,'ProtectDR1':44,'ProtectDR':45,
    'araignee':52,'araigneeR':53,'coupdepied':54,'coupdepiedR':55,
    'coupdetete':56,'coupdeteteR':57,'front':60,'frontR':61,
    'retourne':62,'retourneR':63,'vainqueur':64,'vainqueurR':65,'vainqueurKO':66,'vainqueurKOR':67})
STATES.update({'touche':68,'touche1':69,'toucheR':70,'touche1R':71,'Fall':72,'Fall1':73,
               'FallR':74,'Fall1R':75,'Dead':78,'DeadR':79,'Deaddecap':80,'DeaddecapR':81,
               'rouladeAV':32,'rouladeAVR':34})
STATES.update({'finderoulade':33,'finderouladeR':35,'rouladeAR':36,'rouladeARR':37,
               'DeadSorceror':82,'Sorceror':82,'SorcerorFinished':84,'attente':2,'attenteR':3,
               'clingD':76,'clingH':77})
POSES.update({'ProtectH':17,'ProtectHR':17,'ProtectD':18,'ProtectDR':18,
             'attente1':1,'attente2':2,'attente3':3,
             'cou1':17,'cou2':19,'cou3':20,'devant1':21,'devant2':22,'devant3':23,
             'genou1':24,'genou2':10,'genou3':25,'toile1':26,'toile2':27,'toile3':28,'toile4':29,
             'pied1':30,'pied2':31,'tete1':32,'tete2':33,'front1':34,'front2':35,'front3':36,
             'retourne1':37,'retourne2':38,'retourne3':39,'vainqueur1':40,'vainqueur2':41,'vainqueur3':42,
             'Dead1':9,'Dead2':48,'Dead3':49,'Dead4':50,'decap1':51,'decap2':52,'decap3':53,'decap4':54,
             'touche1':44,'touche2':43,'touche3':44,'touche4':58,'Fall1':45,'Fall2':46,'Fall3':47,'Fall4':59,
             'roulade1':11,'roulade2':12,'roulade3':13,'roulade4':14,'roulade5':15,'roulade6':16,
             'Sorceror1':55,'Sorceror2':56})
POSES.update({name+'R':value for name,value in list(POSES.items()) if not name.endswith('R')})
ALIASES={'soncling':'choixCLING','sonGrowls':'songrogne','sontouche':'choixTOUCHE',
         'BloodA':'sangA','BloodB':'sangB','ProtectDA':'protegeDA','ProtectDB':'protegeDB',
         'ProtectHA':'protegeHA','ProtectHB':'protegeHB','BlooddecapA':'sangdecapA','BlooddecapB':'sangdecapB'}
SOUNDS={'epee':'BARB_SFX_MISS','Growls1':'BARB_SFX_PAIN1','Growls2':'BARB_SFX_PAIN2',
        'cling':'BARB_SFX_BLOCK1','cling2':'BARB_SFX_BLOCK2','cling3':'BARB_SFX_BLOCK3',
        'Protect':'BARB_SFX_GUARD','decapite':'BARB_SFX_NECKSWING','DeadKO':'BARB_SFX_DEATHFALL',
        'Deaddecap':'BARB_SFX_DECAPITATED','touche':'BARB_SFX_HIT1','touche2':'BARB_SFX_HIT2',
        'touche3':'BARB_SFX_HIT3','coupdetete':'BARB_SFX_HEADHIT','coupdepied':'BARB_SFX_FOOTCUT',
        'roule':'BARB_SFX_ROLL','Fall':'BARB_SFX_FALL','feu':'BARB_SFX_FIRE','attente':'BARB_SFX_WAIT'}


def names(expression, player='A'):
    def quoted(match):
        field,operator,value=match.groups()
        table=STATES if field.startswith('Player') else POSES
        return f'{field} {operator} {table[value]}'
    expression=re.sub(r'(\w+)\s*(==|!=|=)\s*"(\w+)"',quoted,expression)
    def replace(match):
        name = ALIASES.get(match[0],match[0])
        if name == 'temps': return 'temps'
        if name in ('reftemps', 'reftempsB'):
            return '(*reference)' if name == ('reftempsB' if player == 'B' else 'reftemps') else 'g->'+name
        if name.startswith('Player'): return 'g->joueur' + name[-1]
        return 'g->' + name
    return re.sub(r'\b[A-Za-z_]\w*\b', replace, expression)


def statements(line, player='A'):
    code = []
    for statement in line.split(':'):
        statement = statement.strip().rstrip(';').strip()
        if not statement:
            continue
        stop=re.fullmatch(r'_SNDSTOP\s+Fall',statement,re.I)
        if stop:
            code.append(f'BarbarianMixHaltChannel({2 if player=="B" else 1});');continue
        sound=re.fullmatch(r'_SNDPLAY\s+(\w+)',statement,re.I)
        if sound:
            channel=3 if sound[1].startswith(('Growls','cling')) else 2 if player=='B' else 1
            code.append(f'BarbarianMixPlayChannel({channel}, {SOUNDS[sound[1]]}, 0);')
            continue
        jump = re.fullmatch(r'goto\s+(ManagementB|Management|Player2|colision|affichage|DeadB|Dead|finderouladeBR|finderouladeB|finderouladeR|finderoulade)', statement, re.I)
        if jump:
            value = {'management': 26, 'managementb': 24, 'player2': 1, 'colision': 2,'affichage':31,
                     'dead':34,'deadb':33,'finderoulade':4,'finderoulader':5,
                     'finderouladeb':6,'finderouladebr':7}[jump[1].lower()]
            code.append(f'*gotou={value}; return 1U;')
            continue
        assignment = re.fullmatch(r'(\w+)\s*=\s*("\w+"|[A-Za-z0-9_+\- ()]+)', statement)
        if not assignment:
            raise ValueError(f'Unsupported source statement: {statement}')
        target, expression = assignment.groups()
        if expression.startswith('"'):
            value = expression.strip('"')
            table={'normal':6,'inverse':9} if target=='sens' else STATES if target.startswith('Player') else POSES
            expression = str(table[value])
        code.append(f'{names(target, player)}={names(expression, player)};')
    return ' '.join(code)


def block(player, name, facing=None):
    source = SOURCE.read_text()
    # Each selected outer state block closes on its own tab-indented line.
    tabs='\t\t' if facing is not None else '\t'
    pattern = rf'^{tabs}if\(Player{player}\s*=\s*"{re.escape(name)}"\)\{{[ \t]*(?:(?://|\x27)[^\n]*)?\n(.*?)^{tabs}\}}'
    matches = list(re.finditer(pattern, source, re.M | re.S))
    if len(matches) != (2 if facing is not None else 1):
        raise ValueError(f'Expected one source block for {player}/{name}; got {len(matches)}')
    output = []
    for raw in matches[facing or 0][1].splitlines():
        line = re.split(r'//|\x27',raw,1)[0].strip()
        if not line:
            continue
        if line == '}':
            output.append('}')
            continue
        if line.startswith('if('):
            if '){' not in line and ' goto ' in line:
                condition,body=line[3:].split(' goto ',1);body='goto '+body
            else: condition, body = line[3:].split('){', 1)
            condition = condition.replace('Mode = "solo"', 'partie = 1')
            condition = re.sub(r'(?<![<>=!])=(?!=)', '==', condition)
            output.append(f'if({names(condition, player)}){{' + (f' {statements(body, player)} }}' if body.strip() else ''))
        else:
            output.append(statements(line, player))
    return '\n'.join(output)


def movement_oracle():
    functions = []
    for player in 'AB':
        output = [f'static u8 ReferenceMove{player}(BarbarianState *g, s8 *gotou, s16 temps, s16 *reference){{',
                  'if(*gotou != 0) return 0U;', f's8 original=g->joueur{player}, oldx=g->x{player};']
        for name, state in STATES.items():
            if not 4 <= state <= 23:
                continue
            original_block=block(player,name)
            # Intentional original-disk seven-tick walk override.
            phase=(state-4)%5
            if phase:
                original_block=re.sub(r'temps > \(\*reference\) \+ \d+',f'temps >= (*reference) + {phase*7}',original_block)
            output += [f'if(original=={state}){{', original_block,
                       # Preserve the port's internal next-player routing. It
                       # does not change any source-visible fighter state.
                       f'if(original>=14 || g->joueur{player}!=original || g->x{player}!=oldx) *gotou={1 if player=="A" else 2};',
                       'return 1U; }']
        output.append('return 0U; }')
        functions.append('\n'.join(output))
    return '\n'.join(functions)


def jump_oracle(crouch=False):
    functions = []
    for player in 'AB':
        lines = [f'static u8 ReferenceMove{player}(BarbarianState *g, s8 *gotou, s16 temps, s16 *reference){{',
                 'if(*gotou != 0) return 0U;']
        for name in (('assis','assis2','releve','assisR','assis2R','releveR') if crouch else ('saute', 'sauteR')):
            lines += [f'if(g->joueur{player}=={STATES[name]}){{', block(player, name),
                      ('' if crouch else f'*gotou={1 if player=="A" else 2};') + 'return 1U; }']
        lines.append('return 0U; }')
        functions.append('\n'.join(lines))
    return '\n'.join(functions)


def correct_jump_reference(text):
    """Inline original jump/crouch statements in the old full-pass comparison."""
    for player in 'AB':
        for name in ('saute', 'sauteR','assis','assis2','releve','assisR','assis2R','releveR'):
            state = STATES[name]
            pattern = rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{player}\s*==\s*{state}\s*\)\s*\{{'
            anchor = text.find(f'BarbarianHandleMove{player}(')
            if anchor < 0: continue
            match = re.compile(pattern).search(text, anchor)
            if not match:
                continue
            end, depth = match.end(), 1
            while depth:
                depth += (text[end] == '{') - (text[end] == '}')
                end += 1
            label = f'amiga_jump_{player}_{state}'
            translated = re.sub(r'g->(\w+)', r'\1', block(player, name))
            translated = translated.replace('(*reference)', 'reftempsB' if player == 'B' else 'reftemps')
            translated = re.sub(r'\*gotou=(\d+); return 1U;', rf'GOTOU=\1; goto {label};', translated)
            fallback = f'GOTOU={1 if player=="A" else 2};' if state in (24,25) else ''
            target = f'{label}:;' if f'goto {label}' in translated else ''
            replacement = (match[0] + '\n' + translated + f'\n{fallback}\n}}\n{target}')
            text = text[:match.start()] + replacement + text[end:]
    return text


def correct_attack_reference(text):
    """Uncompressed original attack statements for complete pass comparison."""
    selected=[name for name,state in STATES.items() if state<=3 or 32<=state<=75 or state in (78,79,80,81)]
    for player in 'AB':
        anchor=re.search(rf'if\s*\(\s*GOTOU\s*==\s*{26 if player=="A" else 24}\s*\)',text)
        if not anchor: continue
        entry_label='barb_management_'+player
        text=text[:anchor.start()]+entry_label+':;\n'+text[anchor.start():]
        for name in selected+['DeadSorceror' if player=='A' else 'Sorceror']:
            state=STATES[name]
            pattern=rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{player}\s*==\s*{state}\s*\)\s*\{{'
            start=re.compile(pattern).search(text,anchor.start())
            if not start: raise ValueError((player,name,'missing translated attack'))
            end,depth=start.end(),1
            while depth:
                depth+=(text[end]=='{')-(text[end]=='}');end+=1
            label=f'amiga_attack_{player}_{state}'
            body=re.sub(r'g->(\w+)',r'\1',block(player,name))
            body=body.replace('(*reference)','reftemps' if player=='A' else 'reftempsB')
            def jump(match):
                value=int(match[1])
                target=entry_label if value==(26 if player=='A' else 24) else label
                return f'GOTOU={value}; goto {target};'
            body=re.sub(r'\*gotou=(\d+); return 1U;',jump,body)
            tail=f'{label}:;' if f'goto {label};' in body else ''
            text=text[:start.end()]+ '\n'+body+'\n}\n'+tail+text[end:]
        for state,name in ((76,'clingD'),(77,'clingH')):
            pattern=rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{player}\s*==\s*{state}\s*\)\s*\{{'
            clashes=list(re.compile(pattern).finditer(text,anchor.start()))
            if len(clashes)!=2: raise ValueError((player,name,'comparison clash layout'))
            for facing,start in reversed(list(enumerate(clashes))):
                end,depth=start.end(),1
                while depth:
                    depth+=(text[end]=='{')-(text[end]=='}');end+=1
                label=f'amiga_clash_{player}_{state}_{facing}'
                body=re.sub(r'g->(\w+)',r'\1',block(player,name,facing))
                body=body.replace('(*reference)','reftemps' if player=='A' else 'reftempsB')
                def clash_jump(match):
                    value=int(match[1]);target=entry_label if value==(26 if player=='A' else 24) else label
                    return f'GOTOU={value}; goto {target};'
                body=re.sub(r'\*gotou=(\d+); return 1U;',clash_jump,body)
                text=text[:start.end()]+'\n'+body+f'\n}}\n{label}:;'+text[end:]
        exit_tag=1 if player=='A' else 2
        exit_match=re.search(rf'if\s*\(\s*GOTOU\s*==\s*{exit_tag}\s*\)',text)
        text=text[:exit_match.start()]+f'if(GOTOU=={26 if player=="A" else 24} && joueur{player}>=32 && joueur{player}<=82) goto {entry_label};\n'+text[exit_match.start():]
    return text


def correct_intro_reference(text):
    start=text.find('if ( GOTOU == 0 && entree == 1 )')
    if start<0: return text
    opening=text.find('{',start);end=opening+1;depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    if 'lancerintro' not in text[opening:end]: return text
    return text[:start]+'''if (GOTOU==0 && entree==1) {
        if(lancerintro==1){BarbarianMixPlayChannel(1,BARB_SFX_PREPARE,0);lancerintro=0;}
        levier1=6;GOTOU=25;
    }'''+text[end:]
