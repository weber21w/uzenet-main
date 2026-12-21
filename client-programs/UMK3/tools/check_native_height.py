"""Source-floor height queries through linked AVR ground/reaction dispatch.

Oracle uses the original PS1 ground-offset table and native multipart pieces,
independently of the exported coordinate-translation macro.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';s=Scene(api,symbols);cases=[]
    fighters=(1,2,3,5);offsets=(120,118,121,116)
    data=(out/'MK.DAT').read_bytes()
    native=json.loads((out/'reactions.json').read_text())['fighters']
    def pair(n,p,v):b=list(s.raw(n,2));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',s.raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def setup(f,p,mirror):
        reset(f,mirror);s.write('mk_no_repell',[255]);s.write('mk_no_combos',[1]);s.write('mk_dispatch_first',[p])
    def input(p,keys):
        run('mk_input_ready');k=[0,0];k[p]=keys;s.write('mk_input_raw',struct.pack('<HH',*k))
    for slot,f in enumerate(fighters):
        bounds=native[slot]['bounds'];ground=offsets[slot]
        # Include genuine box-height/floor-height disagreements and both
        # sides of the source <=81 branch, retaining real native pictures.
        selected=[]
        changed=[i for i,b in enumerate(bounds) if (b[3]-b[1]<=81)!=(ground-b[1]<=81)]
        for i in changed[:2]+[min(range(len(bounds)),key=lambda i:abs(ground-bounds[i][1]-h)) for h in (80,81,82)]:
            if i not in selected:selected.append(i)
        for p in (0,1):
            for mirror in (False,True):
                for pose in selected:
                    setup(f,p,mirror);input(p,32)
                    words('native_walk_saved',p,pose|(int(mirror)<<15));pair('mk_idle_age',p,0);pair('mk_stance',p,0);pair('mk_button_mode',p,65)
                    run('mk_camera_ready');height=ground-bounds[pose][1];short=height<=81
                    assert s.raw('mk_stance',2)[p]==1
                    assert s.raw('mk_button_mode',2)[p]==(2 if short else 0),(f,p,mirror,pose,height,'JOY_ENTRY must compare floor-to-top, not box height')
                    cases.append(dict(test='retained picture JOY_ENTRY direct duck or startup',fighter=f,player=p,mirror=mirror,pose=pose,height=height,direct=short))
                    run('mk_simulated')
        print(f'Native floor-relative duck entry passed: {f}',flush=True)
    for slot,f in enumerate(fighters):
        bounds=native[slot]['bounds'];ground=offsets[slot]
        for p in (0,1):
            for mirror in (False,True):
                for kind,limit,inclusive in ((0,87,False),(5,108,False),(6,108,True),(7,108,True)):
                    # Raise a genuine short picture to exact threshold edges;
                    # stop before reaction callbacks can replace the recipe.
                    pose=max(range(len(bounds)),key=lambda i:bounds[i][1]);base=ground-bounds[pose][1]
                    for height in (limit-1,limit,limit+1):
                        setup(f,p,mirror);input(p,0);pair('mk_action',p,14);words('frozen_pose',p,pose);pair('mk_stun',p,100);words('mk_prop_y',p,base-height)
                        pair('mk_react_pending',p,kind+1);run('mk_height_recipe_chosen')
                        expected_short=height<=limit if inclusive else height<limit
                        rule=native[slot]['reactions'][kind*2+int(expected_short)]
                        address=native[slot]['reaction_directory']+(kind*2+int(expected_short))*8
                        expected=data[address:address+8]
                        assert struct.unpack('<IBBBB',expected)[1:]==(rule['length'],rule['landing'],rule['getup'],rule['animation'])
                        assert s.raw('react_rule',16)[p*8:p*8+8]==expected,(f,p,mirror,kind,height,'wrong floor-relative reaction recipe')
                        cases.append(dict(test='exact floor-relative reaction threshold before airborne callback',fighter=f,player=p,mirror=mirror,kind=kind,height=height,short=expected_short))
                        run('mk_simulated')
        print(f'Native floor-relative reaction thresholds passed: {f}',flush=True)
    return dict(passed=True,cases=cases)


def exercise_ground_reactions(api,symbols,reset):
    """Complete grounded reaction dispatch at real pose threshold crossings."""
    out=Path(__file__).resolve().parents[1]/'build/actors';s=Scene(api,symbols)
    native=json.loads((out/'reactions.json').read_text())['fighters'];data=(out/'MK.DAT').read_bytes();cases=[]
    def pair(n,p,v):b=list(s.raw(n,2));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',s.raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    for slot,f in enumerate((1,2,3,5)):
        ground=(120,118,121,116)[slot];bounds=native[slot]['bounds']
        for kind,limit,inclusive in ((0,87,False),(5,108,False),(6,108,True),(7,108,True)):
            choose=lambda h:h<=limit if inclusive else h<limit
            poses=[]
            for short in (False,True):
                candidates=[i for i,b in enumerate(bounds) if choose(ground-b[1])==short]
                assert candidates
                changed=[i for i in candidates if choose(ground-bounds[i][1]-3)!=short]
                poses.append(min(changed or candidates,key=lambda i:abs(ground-bounds[i][1]-limit)))
            for p in (0,1):
                for mirror in (False,True):
                    for pose in poses:
                        reset(f,mirror);s.write('mk_no_repell',[255]);s.write('mk_no_combos',[1]);s.write('mk_dispatch_first',[p]);run('mk_input_ready');s.write('mk_input_raw',bytes(4))
                        pair('mk_action',p,14);pair('mk_stun',p,100);words('frozen_pose',p,pose);words('mk_prop_y',p,0);pair('mk_react_pending',p,kind+1)
                        run('mk_simulated');height=ground-bounds[pose][1];short=choose(height);r=native[slot]['reactions'][kind*2+int(short)];address=native[slot]['reaction_directory']+(kind*2+int(short))*8
                        assert s.raw('mk_reaction',2)[p]==kind+1,'grounded reaction unexpectedly diverted to air/corner handler'
                        assert s.raw('react_rule',16)[p*8:p*8+8]==data[address:address+8],(f,p,mirror,kind,pose,height,'completed grounded reaction chose wrong height variant')
                        assert struct.unpack('<HH',s.raw('react_pose',4))[p]==r['stream'][0][0],'first displayed native reaction picture'
                        cases.append(dict(test='real grounded pose source threshold and full reaction first field',fighter=f,player=p,mirror=mirror,kind=kind,pose=pose,height=height,short=short))
        print(f'Native real-pose grounded reaction variants passed: {f}',flush=True)
    return dict(passed=True,cases=cases)
