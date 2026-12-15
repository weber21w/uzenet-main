#!/usr/bin/env python3
from pathlib import Path
import subprocess
import os
root=Path(__file__).resolve().parents[1]
subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-I'+str(root/'tests/include'),str(root/'tests/test_game.c'),'-lm','-o',str(root/'build/test_game')],check=True)
subprocess.run([str(root/'build/test_game')],check=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-I'+str(root/'tests/include'),str(root/'tests/test_network.c'),str(root/'network/un_minimal.c'),str(root/'network/un_wire.c'),'-o',str(root/'build/test_network')],check=True)
subprocess.run([str(root/'build/test_network')],check=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-I'+str(root/'tests/wire_include'),'-I'+str(root/'tests/include'),str(root/'tests/test_controls_wire.c'),'-o',str(root/'build/test_controls_wire')],check=True)
subprocess.run([str(root/'build/test_controls_wire')],check=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
subprocess.run(['python3',str(root/'tools/package.py'),'verify'],check=True)
