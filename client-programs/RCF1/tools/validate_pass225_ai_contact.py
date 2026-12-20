#!/usr/bin/env python3
"""Pass224/225: SPI track map, AI drivers, car-to-car contact, frame order.
Structural checks, then (if gcc is present) the host race + contact tests in
tools/ai_sim against the real map and the real C sources."""
from pathlib import Path
import re, sys, shutil, subprocess, tempfile
R=Path(__file__).resolve().parents[1]
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
rd=lambda p:(R/p).read_text()
g=rd('RcProAm.c'); mk=rd('default/Makefile'); ph=rd('car_physics.c'); sm=rd('rcproam_spimap.c')
ld=rd('audio/m18_audio_loader_simple.c'); au=rd('audio/m18_adpcm_audio.c')
ai=rd('rcp_ai.c'); ct=rd('rcp_contact.c'); th=rd('assets/track_map.h')
# Pass224/225 SPI map
ok('map + quad map catalog appended to the .uze', '--map ../assets/gui_bank.bin ../assets/track_catalog.bin' in mk)
ok('quad map is 64 KiB at SPI 0x010000', (R/'assets/track_map_quad.bin').stat().st_size==65536 and 'RCPROAM_TRACK_QUAD_SPI   0x010000UL' in th)
ok('loader loads audio+GUI+catalog and checks the combined sum', 'M18_AUDIO_SECTORS+RCP_GUI_SECTORS+RCP_TRACK_SECTORS+RCP_RESULTS_SECTORS);' in ld and 'RCP_GUI_SUM16+RCP_TRACK_SUM16' in ld)
ok('loader state lives in RAM tiles during boot', 'rcproam_vm_ram_tiles+1024u' in ld)
ok('physics window = one 16-byte SPI read', 'RcpMapReadWindow(ox,oy,c->map_cache);' in ph and 'map_cache[(uint8_t)(dx*4u+dy)]' in ph)
ok('SPI gate budgets the inlined transfer', 'RCP_SPI_PERBYTE 32u' in sm and 'always_inline' in sm)
ok('SPI gate is race-free (flags sampled between two Timer1 reads)', 'uint16_t t1=TCNT1;' in sm and 'uint16_t t2=TCNT1;' in sm and 't2>=t1' in sm)
ok('audio cli() sections wait for a safe HSync window', au.count('RcpWaitHsyncWindow(')>=4)
# frame order
i_prep=g.index('prepare_track_camera(camera_x,camera_y);\n#ifdef RCP_TEST_PLAYER_AI') if '#ifdef RCP_TEST_PLAYER_AI\n        rcp_dbg_line[1]' in g else g.index('prepare_track_camera(camera_x,camera_y);', g.index('WaitFreshVsync();\n'))
i_logic=g.index('drive_cars(phys,inputs,go,frame);')
ok('prepare runs before game logic each frame', g.index('WaitFreshVsync();\n')<i_prep<i_logic)
ok('late-prepare diagnostic present', 'if(GetVsyncFlag()) rcp_late_prepares++;' in g)
# AI + contact
base_objects=mk.split('BASE_OBJECTS =',1)[1].split('ifeq',1)[0]
ok('AI/contact linked; route loaded only from SD', all(o in base_objects for o in ('rcp_ai.o','rcp_contact.o')) and 'ai_line.o' not in base_objects)
ok('opponents drive through RcpCarUpdate with pad input', 'RcpAiDrive(&race_ai[ai],phys,race_prog,i,TEST_CAR_COUNT,player_value)' in g)
ok('contact after all cars moved, progress after contact', g.index('RcpCarsCollide(phys')>g.index('RcpAiDrive(&race_ai') and g.index('RcpProgressUpdate(&race_prog[i]')>g.index('RcpCarsCollide(phys'))
ok('three personalities', len(re.findall(r'^\s*\{ *\d+, *\d+, *\d+, *\d+, *\d+, *\d+, *\d+, *\d+, *\d+, *\d+, *\d+ *\},',ai,re.M))==3)
ok('slip-aware steering (travel = heading - slip)', 'e=(int8_t)(uint8_t)(h-c->heading+(uint8_t)c->slip);' in ai)
ok('difficulty levels and steering hysteresis (Pass232: reversal conviction + neutral gap)', 'RcpAiSetDifficulty' in ai and 'RCP_AI_REVERSE_EXTRA' in ai and 'ai->idle<4u' in ai)
ok('steering decided once per window, executed as one press', 'if(ai->think){ ai->think--; goto press; }' in ai)
ok('progress-based stuck recovery', 'if(wp!=ai->last_wp)' in ai and 'RcpAiRespawn(ai,&prog[self],c)' in ai)
ok('capsule contact with restitution 1/4 (Pass237) and yaw from r x J', 'find_contact' in ct and '(vn*5+4)>>3' in ct and 'tq=(int32_t)rx*dvy-(int32_t)ry*dvx' in ct)
ok('contact geometry kept off the deep stack path', '__attribute__((noinline)) uint8_t find_contact' in ct and '__attribute__((noinline)) uint8_t resolve' in ct)
line=rd('assets/ai_line.c')
ok('racing line: 237 points x 5 bytes', len(re.findall(r'\{ *\d+, *\d+, *\d+, *\d+, *\d+\}',line))==237)
# host simulation
if shutil.which('gcc'):
    sim=R/'tools/ai_sim'
    src=['car_physics.c','rcp_ai.c','rcp_contact.c','assets/ai_line.c','assets/track_surface.c']
    trace=sim/'trace.csv'
    saved_trace=trace.read_bytes() if trace.exists() else None
    work=tempfile.TemporaryDirectory(prefix='rcp_ai_validate_')
    simexe=Path(work.name)/'sim'
    b=subprocess.run(['gcc','-O2','-DRCP_HOST_TEST','-I../nes_equiv/shim','-I../..','-o',str(simexe),'sim.c']+['../../'+s for s in src],cwd=sim,capture_output=True,text=True)
    ok('host race sim builds', b.returncode==0)
    if b.returncode==0:
        level_results=[]
        for level in range(3):
            out=subprocess.run([str(simexe),'7200','2','4',str(level)],cwd=sim,capture_output=True,text=True).stdout
            laps=[int(x) for x in re.findall(r'laps (\d+)',out)]
            best=[float(x) for x in re.findall(r'best ([\d.]+)s',out)]
            print(out.strip())
            level_results.append((laps,best))
        ok('2 min host race: Easy/Normal lap; Hard finishes >= 2 per car',
           all(len(laps)==4 and min(laps)>=1 for laps,_ in level_results[:2]) and
           len(level_results[2][0])==4 and min(level_results[2][0])>=2)
        fastest=[min(best) for _,best in level_results]
        ok('difficulty raises AI pace from Easy through Hard', fastest[0]>fastest[1]>fastest[2])
    c=subprocess.run(['gcc','-O2','-I../nes_equiv/shim','-I../..','-o',str(Path(work.name)/'coltest'),'coltest.c','../../car_physics.c','../../rcp_contact.c','../../assets/track_surface.c'],cwd=sim,capture_output=True,text=True)
    if c.returncode==0:
        out=subprocess.run([str(Path(work.name)/'coltest')],cwd=sim,capture_output=True,text=True).stdout
        blk={b.split('\n')[0]:b for b in out.split('== ')[1:]}
        def first(name):
            l=[x for x in blk[name].split('\n') if x.startswith('f') and 'hit  0' not in x][0]
            return l
        re_=first('rear-end: A fast behind B')
        sa,sb=[int(x) for x in re.findall(r'sp\s*(\d+)',re_)]
        ok('rear-end: hitter slows, car ahead is shoved faster', sa<50 and sb>50)
        tc=first('T-bone centre: B parked'); tr=first('T-bone rear: B parked, hit 5px behind centre')
        kc=int(re.findall(r'kick\s*(-?\d+)',tc)[1]); kr=int(re.findall(r'kick\s*(-?\d+)',tr)[1])
        ok('T-bone at the centre: no spin; at the rear: spin', kc==0 and abs(kr)>=8)
    if saved_trace is not None: trace.write_bytes(saved_trace)
    work.cleanup()
sys.exit(1 if fails else 0)
