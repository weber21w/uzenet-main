"""Translate original fighter-state blocks into the ordered port pass.

The source's single-line IF ends at the newline; multiline IF closes on its own
brace line. This pass preserves ordered assignments and stops subsequent source
statements after a source GOTO by guarding them with the existing GOTOU latch.
"""
import re
from amiga_timings import ROOT, STATE_NAMES, port_blocks

SELECTED = set(range(4)) | set(range(32,76)) | {78,79,80,81,82}
STATES = {name: number for number,name in STATE_NAMES.items()}
STATES.update({'saute':24,'sauteR':25,'assis':26,'assis2':27,'releve':28,
               'assisR':29,'assis2R':30,'releveR':31,'clingD':76,'clingH':77,
               'DeadSorceror':82,'SorcerorFinished':84})
POSES = {'debout':0,'attente1':1,'attente2':2,'attente3':3,
         'marche1':4,'marche2':5,'marche3':6,'ProtectH':17,'ProtectD':18,'cou1':17,'cou2':19,'cou3':20,
         'devant1':21,'devant2':22,'devant3':23,'genou1':24,'genou2':10,'genou3':25,
         'toile1':26,'toile2':27,'toile3':28,'toile4':29,'pied1':30,'pied2':31,
         'tete1':32,'tete2':33,'front1':34,'front2':35,'front3':36,
         'retourne1':37,'retourne2':38,'retourne3':39,'vainqueur1':40,'vainqueur2':41,'vainqueur3':42,
         'Dead1':9,'Dead2':48,'Dead3':49,'Dead4':50,'decap1':51,'decap2':52,'decap3':53,'decap4':54,
         'touche1':44,'touche2':43,'touche3':44,'touche4':58,'Fall1':45,'Fall2':46,'Fall3':47,'Fall4':59,
         'roulade1':11,'roulade2':12,'roulade3':13,'roulade4':14,'roulade5':15,'roulade6':16,
         'Sorceror1':55,'Sorceror2':56}
POSES.update({name+'R': number for name,number in list(POSES.items())})
POSES.update({'ProtectHR':17,'ProtectDR':18})
ALIASES = {'PlayerA':'joueurA','PlayerB':'joueurB','Mode':'partie','soncling':'choixCLING',
           'sonGrowls':'songrogne','sontouche':'choixTOUCHE','BloodA':'sangA','BloodB':'sangB',
           'ProtectDA':'protegeDA','ProtectDB':'protegeDB','ProtectHA':'protegeHA','ProtectHB':'protegeHB',
           'BlooddecapA':'sangdecapA','BlooddecapB':'sangdecapB'}
SAMPLES = {'epee':'BARB_SFX_MISS','Growls1':'BARB_SFX_PAIN1','Growls2':'BARB_SFX_PAIN2',
           'cling':'BARB_SFX_BLOCK1','cling2':'BARB_SFX_BLOCK2','cling3':'BARB_SFX_BLOCK3',
           'Protect':'BARB_SFX_GUARD','decapite':'BARB_SFX_NECKSWING','DeadKO':'BARB_SFX_DEATHFALL',
           'Deaddecap':'BARB_SFX_DECAPITATED','touche':'BARB_SFX_HIT1','touche2':'BARB_SFX_HIT2',
           'touche3':'BARB_SFX_HIT3','coupdetete':'BARB_SFX_HEADHIT','coupdepied':'BARB_SFX_FOOTCUT',
           'roule':'BARB_SFX_ROLL','Fall':'BARB_SFX_FALL','feu':'BARB_SFX_FIRE','attente':'BARB_SFX_WAIT'}
FIELDS = set(re.findall(r'\b(?:s8|s16|u16|s32)\s+(\w+)\s*;', (ROOT/'Barbarian.h').read_text()))


def expression(text):
    def quoted(match):
        field, op, value = match.groups()
        table = {'solo':1,'vs':2} if field=='Mode' else STATES if field.startswith('Player') else POSES
        return f'{field} {op} {table[value]}'
    text = re.sub(r'(\w+)\s*(==|!=|=)\s*"(\w+)"',quoted,text)
    text = re.sub(r'(?<![<>=!])=(?!=)','==',text)
    def identifier(match):
        name = ALIASES.get(match[0],match[0])
        if name not in FIELDS:
            raise ValueError(f'Unknown source variable: {name}')
        return name
    return re.sub(r'\b[A-Za-z_]\w*\b',identifier,text)


def parse_statements(text, player):
    result=[]
    for statement in text.split(':'):
        statement=statement.strip().rstrip(';')
        if not statement: continue
        jump=re.fullmatch(r'goto\s+(\w+)',statement,re.I)
        if jump:
            result.append(('jump',{'Player2':1,'colision':2,'Management':26,'ManagementB':24,'affichage':31,
                                   'Dead':34,'DeadB':33,'finderoulade':4,'finderouladeR':5,
                                   'finderouladeB':6,'finderouladeBR':7}[jump[1]]))
            continue
        stop=re.fullmatch(r'_SNDSTOP\s+(\w+)',statement,re.I)
        if stop:
            if stop[1]!='Fall': raise ValueError(statement)
            result.append(('stop',2 if player=='B' else 1));continue
        sound=re.fullmatch(r'_SNDPLAY\s+(\w+)',statement,re.I)
        if sound:
            sample=SAMPLES[sound[1]]
            channel=3 if sound[1].startswith(('Growls','cling')) else (2 if player=='B' else 1)
            result.append(('sound',channel,sample));continue
        assignment=re.fullmatch(r'(\w+)\s*=\s*(.+)',statement)
        if not assignment: raise ValueError(statement)
        field,value=assignment.groups()
        if value.startswith('"'):
            table={'normal':6,'inverse':9} if field=='sens' else STATES if field.startswith('Player') else POSES
            value=str(table[value.strip('"')])
        result.append(('set',expression(field),expression(value)))
    return result


def parse_block(player,name,facing=None):
    source=(ROOT/'reference/amiga-remake/barbarian.c').read_text()
    tabs='\t\t' if facing is not None else '\t'
    pattern=rf'^{tabs}if\(Player{player}\s*=\s*"{name}"\)\{{[ \t]*(?:(?://|\x27)[^\n]*)?\n(.*?)^{tabs}\}}'
    matches=list(re.finditer(pattern,source,re.M|re.S))
    if len(matches)!=(2 if facing is not None else 1): raise ValueError((player,name,len(matches)))
    match=matches[facing or 0]
    if facing is not None:
        outer=re.findall(r'^\tif\(sens\s*=\s*"(normal|inverse)"',source[:match.start()],re.M)
        if not outer or outer[-1]!=('inverse' if facing else 'normal'):
            raise ValueError('Unexpected original clash facing order')
    root=[]; stack=[root]
    for raw in match[1].splitlines():
        line=re.split(r'//|\x27',raw,1)[0].strip()
        if not line: continue
        if line=='}':
            if len(stack)==1: raise ValueError('Unbalanced source brace')
            stack.pop();continue
        if line.startswith('if('):
            # A missing delimiter in the partial C spelling of the original
            # mirrored decapitation hold is unambiguous: IF time>ref+25 GOTO.
            if '){' not in line and ' goto ' in line:
                condition,body=line[3:].split(' goto ',1);body='goto '+body
            else:
                condition,body=line[3:].split('){',1)
            children=[]
            stack[-1].append(('if',expression(condition),children))
            if body.strip(): children.extend(parse_statements(body,player))
            else: stack.append(children)
        else: stack[-1].extend(parse_statements(line,player))
    if len(stack)!=1: raise ValueError('Unclosed source IF')
    return fold_sound_sequences(root)


def fold_sound_sequences(nodes):
    nodes=[('if',node[1],fold_sound_sequences(node[2])) if node[0]=='if' else node for node in nodes]
    output=[]; at=0
    patterns=[
        ([('set','songrogne','songrogne + 1'),
          ('if','songrogne > 6',[('set','songrogne','0')]),
          ('if','songrogne == 3',[('sound',3,'BARB_SFX_PAIN1')]),
          ('if','songrogne == 6',[('sound',3,'BARB_SFX_PAIN2')])], 'BarbarianGruntSound'),
        ([('set','choixCLING','choixCLING + 1'),
          ('if','choixCLING > 3',[('set','choixCLING','1')]),
          ('if','choixCLING == 1',[('sound',3,'BARB_SFX_BLOCK1')]),
          ('if','choixCLING == 2',[('sound',3,'BARB_SFX_BLOCK2')]),
          ('if','choixCLING == 3',[('sound',3,'BARB_SFX_BLOCK3')])], 'BarbarianClashSound')]
    def canonical(node):
        if isinstance(node,str): return re.sub(r'\s+','',node)
        if isinstance(node,(tuple,list)): return tuple(canonical(x) for x in node)
        return node
    while at<len(nodes):
        for pattern,helper in patterns:
            if canonical(nodes[at:at+len(pattern)])==canonical(pattern):
                output.append(('helper',helper));at+=len(pattern);break
        else:
            output.append(nodes[at]);at+=1
    return output


def emit(nodes, indent='    '):
    lines=[]; index=0
    while index<len(nodes):
        node=nodes[index]
        if node[0]=='if':
            condition='('+node[1]+')' if '||' in node[1] else node[1]
            lines.append(indent+f'if ( GOTOU == 0 && {condition} ) {{')
            lines.extend(emit(node[2],indent+'    '));lines.append(indent+'};')
            index+=1
        else:
            group=[]
            while index<len(nodes) and nodes[index][0]!='if':
                op=nodes[index];index+=1
                if op[0]=='set': group.append(f'{op[1]} = {op[2]};')
                elif op[0]=='sound': group.append(f'Mix_PlayChannel({op[1]}, {op[2]}, 0);')
                elif op[0]=='helper': group.append(f'{op[1]}(g);')
                elif op[0]=='stop': group.append(f'Mix_HaltChannel({op[1]});')
                else:
                    group.append(f'GOTOU = {op[1]};')
                    # Original GOTOs always end their source statement group.
                    if index<len(nodes) and nodes[index][0]!='if':
                        raise ValueError('Source statements after GOTO')
            body=' '.join(group)
            # A jump in this group must not guard its own preceding writes.
            prior_guard = bool(lines)
            lines.append(indent+(f'if ( GOTOU == 0 ) {{ {body} }};' if prior_guard else body))
    return lines


def restore_attacks(text):
    edits=[]; restored=[]
    for player in 'AB':
        for state,(start,end) in port_blocks(text,player).items():
            if state not in SELECTED: continue
            name='DeadSorceror' if state==82 and player=='A' else STATE_NAMES[state]
            nodes=parse_block(player,name)
            edits.append((start,end,'\n'+'\n'.join(emit(nodes))+'\n'))
            restored.append((player,state))
    for start,end,body in reversed(sorted(edits)): text=text[:start]+body+text[end:]
    for player in 'AB':
        anchor=re.search(rf'if\s*\(\s*GOTOU\s*==\s*{24 if player=="B" else 26}\s*\)',text)
        if not anchor: continue
        clashes=[]
        for state,name in ((76,'clingD'),(77,'clingH')):
            pattern=re.compile(rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{player}\s*==\s*{state}\s*\)\s*\{{')
            matches=list(pattern.finditer(text,anchor.end()))
            if len(matches)!=2: raise ValueError((player,name,'port clash layout',len(matches)))
            for facing,match in enumerate(matches):
                end,depth=match.end(),1
                while depth:
                    depth+=(text[end]=='{')-(text[end]=='}');end+=1
                body='\n'+'\n'.join(emit(parse_block(player,name,facing)))+'\n'
                clashes.append((match.end(),end-1,body));restored.append((player,state))
        for start,end,body in reversed(sorted(clashes)): text=text[:start]+body+text[end:]
    for player in 'AB':
        if not any(side==player for side,state in restored): continue
        tag=24 if player=='B' else 26
        next_tag=2 if player=='B' else 1
        label='barb_management_'+player
        entry=re.compile(rf'if\s*\(\s*GOTOU\s*==\s*{tag}\s*\)')
        match=entry.search(text)
        text=text[:match.start()]+label+':;\n'+text[match.start():]
        exit_match=re.search(rf'if\s*\(\s*GOTOU\s*==\s*{next_tag}\s*\)',text)
        text=text[:exit_match.start()]+f'if ( GOTOU == {tag} && joueur{player} >= 32 && joueur{player} <= 82 ) {{ goto {label}; }}\n'+text[exit_match.start():]
    return text,restored


if __name__=='__main__':
    for player in 'AB':
        for state in sorted(SELECTED):
            try: parse_block(player,'DeadSorceror' if state==82 and player=='A' else STATE_NAMES[state])
            except Exception as error: print(player,state,STATE_NAMES[state],type(error).__name__,str(error))
