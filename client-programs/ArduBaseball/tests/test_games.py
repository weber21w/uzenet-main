#!/usr/bin/env python3
"""Simulate complete games with the real rules, compiled for this machine.

Usage: test_games.py [games per matchup] [--report]   (--report skips checks)
"""
from pathlib import Path
import re,shutil,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
args=[a for a in sys.argv[1:] if a!='--report']
with tempfile.TemporaryDirectory(prefix='baseball-games-') as directory:
    work=Path(directory)
    for name in ('Soccer','Baseball','Uzebox'):shutil.copytree(ROOT/name,work/name)
    # AVR int is 16 bits; keep the position members the rules take references to.
    for name in ('Person.h','Ball.h','Engine.h'):
        p=work/'Soccer'/name;p.write_text(re.sub(r'\bint (x, y(?:, z)?;)',r'int16_t \1',p.read_text()))
    # Uzebox's headers supply min/max; include STL headers before defining them.
    (work/'pre.h').write_text('#include <stdint.h>\n#include <stdlib.h>\n#include <algorithm>\n'
        '#define max(a,b) ((a)>(b)?(a):(b))\n#define min(a,b) ((a)<(b)?(a):(b))\n')
    sim=(ROOT/'tests/game_sim.cpp').read_text().replace('std::max(','(std::max)(')
    (work/'game_sim.cpp').write_text(sim)
    subprocess.run(['g++','-std=gnu++11','-O1','-w','-fpermissive','-fsanitize=undefined','-fno-sanitize-recover','-DUZEBOX=1',
        '-include',str(work/'pre.h'),'-I'+str(ROOT/'tests/host'),'-I'+str(work),str(work/'game_sim.cpp'),
        str(work/'Baseball/Baseball.cpp'),str(work/'Baseball/Support.cpp'),'-o',str(work/'sim')],check=True)
    command=[str(work/'sim'),args[0] if args else '200']
    if '--report' not in sys.argv:command.append('d')
    sys.exit(subprocess.run(command,timeout=600).returncode)
