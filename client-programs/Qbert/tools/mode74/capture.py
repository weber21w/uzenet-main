#!/usr/bin/env python3
"""Capture complete reference frames and their board-only tile layers."""
from pathlib import Path
import argparse,subprocess
ROOT=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser();parser.add_argument('--compact',action='store_true');args=parser.parse_args()
OUT=ROOT/'build/mode74'/('compact-capture' if args.compact else '');OUT.mkdir(exist_ok=True,parents=True)
s=(ROOT/'tests/graphics.c').read_text().replace('"../','"'+str(ROOT)+'/')
s=s.replace('static FILE *native_capture;','static FILE *board_capture,*extra_capture;\nstatic FILE *native_capture;')
if args.compact:
 s=s.replace(str(ROOT/'Qbert.c'),str(ROOT/'mode74/CompactGame.c'))
 s=s.replace('&qbert.tile_state[i]','TileStateAt(i&15,i>>4)')
s=s.replace('frames++;total_rows+=read;', '''if(extra_capture){
        s16 m[10]={qbert.colours[0],qbert.colours[1],qbert.colours[2],qbert.camerax,qbert.cameray,
          qbert.freezecounter?((qbert.freezecounter>>1)&15):0,qbert.transition_value,qbert.layout_index,qbert.gamestate,qbert.gstatecount};
        assert(fwrite(m,2,10,extra_capture)==10);
    }
    if(board_capture){
        QbertGame saved=qbert;
        typeof(scene) old_scene=scene;
        u8 old_valid=board_valid,old_building=board_building;
        for(unsigned i=0;i<QBERT_MAX_CREATURES;i++)qbert.creatures[i].active=0;
        for(unsigned i=0;i<QBERT_MAX_DISCS;i++)qbert.discs[i].active=0;
        for(unsigned i=0;i<QBERT_MAX_PARTICLES;i++)qbert.particles[i].active=0;
        oracle=1;QbertPlatformClear(0);GameDrawArena();oracle=0;
        assert(fwrite(reference_renderer.fb_pixels,1,8192,board_capture)==8192);
        qbert=saved;scene=old_scene;board_valid=old_valid;board_building=old_building;
    }
    frames++;total_rows+=read;''')
s=s.replace('if(argc>2){native_capture=', 'if(argc>5){extra_capture=fopen(argv[5],"wb");assert(extra_capture); }\n'+ 'if(argc>4){board_capture=fopen(argv[4],"wb");assert(board_capture);}\n    if(argc>2){native_capture=')
s=s.replace('return 0;\n}', 'if(board_capture)assert(!fclose(board_capture));\n    return 0;\n}')
(OUT/'capture.c').write_text(s)
fw=ROOT/'build/uzenet-current/custom-firmware'
subprocess.run(['gcc','-std=gnu99','-O2','-DCOPROC_ENABLE_68K=0','-DQBERT_MAX_CREATURES=8','-DQBERT_MAX_DISCS=6','-DQBERT_MAX_PARTICLES=6','-DQBERT_MAX_STARS=4','-I'+str(ROOT/'tests/host'),'-I'+str(fw/'include'),str(OUT/'capture.c'),str(fw/'src/uzenet_coproc.c'),str(fw/'src/uzenet_coproc_cpu.c'),'-lm','-o',str(OUT/'capture')],check=True)
subprocess.run([str(OUT/'capture'),str(OUT/'row-results.json'),str(OUT/'frames.bin'),str(OUT/'metadata.bin'),str(OUT/'boards.bin'),str(OUT/'extra.bin')],check=True,cwd=ROOT)
