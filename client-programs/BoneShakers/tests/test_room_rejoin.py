#!/usr/bin/env python3
"""Validate the matching Room implementation with ASan and UBSan."""
import argparse,os,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--uzenet-root',type=Path,required=True);a=p.parse_args()
with tempfile.TemporaryDirectory(prefix='bone-room-test-') as folder:
    exe=Path(folder)/'test';root=a.uzenet_root.resolve()
    subprocess.run(['cc','-std=gnu11','-O1','-g','-Wall','-Wextra','-Werror','-pthread',
        '-ffunction-sections','-fdata-sections','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie',
        f'-DBONE_ROOM_SOURCE="{root}/uzenet-room/uzenet-room-server.c"',str(Path(__file__).with_name('room_rejoin_test.c')),
        str(root/'uzenet-identity/uzenet-identity-client.c'),'-Wl,--gc-sections','-lssl','-lcrypto','-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0',UBSAN_OPTIONS='halt_on_error=1'))
