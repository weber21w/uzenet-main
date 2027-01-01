"""Compile verified source-native decision graphs into embedded data nodes."""
import struct,json,hashlib,re
from source_cpu_attack import extracted as attack,ACTIONS
from source_cpu_arrival import extracted as arrival

OPS=dict(distance=1,difficulty=2,corner=3,air=4,kano=5,zone=6,
         towards=7,chance=8,choose=9,short=10,remaining=11)
ACTIONS={**ACTIONS,'drone_zone':18,'d_reaction_exit':19,'d_crossover_kick':20}
def program():
    a=attack();p=arrival()
    # Labels name native control-flow points. Menus and probabilities are
    # extracted, including duplicate weights; no guessed numeric policies.
    nodes=[
        ('attack','corner',0,'corner_chance','d55'),
        ('corner_chance','chance','rpt_cornered','run_in_close','stalk_in_close'),
        ('d55','distance',55,'very_close','d96'),
        ('d96','distance',96,'close','d192'),
        ('d192','distance',192,'far','very_far'),
        ('very_close','air','rpt_counter_airborns','d_jump_up_kick','vc_kano'),
        ('vc_kano','kano','rpt_anti_kano','d_slam','vc_zone'),
        ('vc_zone','zone',0,'drone_zone','vc_choose'),
        ('vc_choose','choose','dtbl_avc',4,0),
        ('close','air','rpt_counter_airborns','close_towards','close_kano'),
        ('close_towards','towards',0,'d_jump_up_kick','d_fflip_kick_jump'),
        ('close_kano','kano','rpt_anti_kano','run_in_close_now','close_diff'),
        ('close_diff','difficulty',5,'close_hard','close_normal'),
        ('close_hard','choose','dtbl_ach',5,0),
        ('close_normal','choose','dtbl_ac',6,0),
        ('far','zone',0,'drone_zone','far_air'),
        ('far_air','air','rpt_counter_airborns','d_fflip_jump','far_choose'),
        ('far_choose','choose','dtbl_af',5,0),
        ('very_far','towards',0,'vf_zone','vf_air'),
        ('vf_air','air','rpt_counter_airborns','vf_zone','vf_choose'),
        ('vf_zone','zone',0,'drone_zone','vf_diff'),
        ('vf_diff','difficulty',6,'vf_hard','vf_choose'),
        ('vf_hard','choose','dtbl_avf',3,0),
        ('vf_choose','choose','dtbl_avf',4,0),
        ('run','kano','rpt_anti_kano','d_slam','run_diff'),
        ('run_diff','difficulty',5,'run_hard','run_short'),
        ('run_short','short',0,'d_knee','run_normal'),
        ('run_hard','choose','dtbl_rich',3,0),
        ('run_normal','choose','dtbl_ric',4,0),
        ('cross','remaining',0,'d_crossover_kick','d_reaction_exit'),
    ]
    labels={row[0]:i for i,row in enumerate(nodes)}
    assert len(labels)==len(nodes)<128
    data=bytearray(len(nodes)*4);offsets={}
    for name,values in a['odds'].items():
        offsets[name]=len(data);data+=struct.pack('<10H',*values)
    for name,values in {**a['tables'],**p['tables']}.items():
        # Unreachable w4c and the duplicate vf-hard prefix need no table.
        if not any(row[2]==name for row in nodes):continue
        offsets[name]=len(data);data+=bytes(ACTIONS[v] for v in values)
    def target(name):return labels[name] if name in labels else 128|ACTIONS[name]
    for index,(_,op,arg,yes,no) in enumerate(nodes):
        arg=offsets[arg] if isinstance(arg,str) else arg
        if op=='choose':
            assert 0<yes<=len(data)-arg
        else:yes,no=target(yes),target(no)
        data[index*4:index*4+4]=bytes((OPS[op],arg,yes,no))
    assert len(data)<256
    # Every branch must terminate without cycles; table access is bounded.
    def visit(index,seen):
        if index>=128:return
        assert index<len(nodes) and index not in seen
        op,arg,yes,no=data[index*4:index*4+4]
        if op==OPS['choose']:assert arg+yes<=len(data);return
        if op in (4,5,8):assert arg+20<=len(data)
        visit(yes,seen|{index});visit(no,seen|{index})
    for index in labels.values():visit(index,set())
    return bytes(data),dict(attack=labels['attack'],close=labels['close'],run=labels['run'],cross=labels['cross']),dict(nodes=len(nodes),bytes=len(data),tables=offsets,source_sha256=a['source_sha256'])

def export(out,allocate):
    blob,entries,info=program();address=allocate(blob)
    header=['/* Source-native AI decision data in the embedded combat bank. */','#pragma once',
            f'#define CPU_PROGRAM_ADDRESS {address}UL',f'#define CPU_PROGRAM_BYTES {len(blob)}']
    header += [f'#define CPU_PROGRAM_{key.upper()} {value}' for key,value in entries.items()]
    (out/'native_cpu_program.h').write_text('\n'.join(header)+'\n')
    (out/'cpu-program.json').write_text(json.dumps(dict(info,entries=entries,offset=address,
        sha256=hashlib.sha256(blob).hexdigest(),production_ready=False),indent=2)+'\n')
    return address

def append_to_bank(out):
    """Run after arena graphics append their resident rows, before audio.

    Adding decisions in export_psx would move the later world-layer tables
    and make the reused, unchanged asset prefix differ from a clean export.
    """
    blob,_,_=program();bank=bytearray((out/'MK.DAT').read_bytes())
    assert not bank.endswith(blob),'CPU program already appended'
    def allocate(payload):
        address=len(bank);bank.extend(payload);return address
    address=export(out,allocate)
    (out/'MK.DAT').write_bytes(bank)
    path=out/'assets.h';text,count=re.subn(r'(#define MK_ASSET_BYTES )\d+UL',
        lambda m:m[1]+str(len(bank))+'UL',path.read_text())
    assert count==1;path.write_text(text)
    return address
