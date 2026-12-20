#!/usr/bin/env python3
"""Controller-driven complete mixed-renderer match using private real TLS services."""
import argparse,sys,subprocess,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--emulator',type=Path,required=True);p.add_argument('--server-root',type=Path,required=True)
 p.add_argument('--network-tools',type=Path,required=True);p.add_argument('--peer-rom',type=Path,required=True)
 p.add_argument('--peer-elf',type=Path,required=True);p.add_argument('--planner',type=Path,required=True)
 p.add_argument('--break-power',type=int);p.add_argument('--work-dir',type=Path,required=True);a=p.parse_args()
 sys.path.insert(0,str(a.network_tools.resolve()));from uzenet_local import LocalNetwork
 work=a.work_dir.resolve();work.mkdir(parents=True,exist_ok=False)
 network=LocalNetwork(a.server_root,work/'network')
 try:
  network.start()
  configs=[str(record['config']) for record in network.identities]
  subprocess.run([sys.executable,str(ROOT/'tools/test_uzenet_live_match.py'),'--config',*configs,
   '--emulator',str(a.emulator.resolve()),'--planner',str(a.planner.resolve()),'--work-dir',str(work/'match'),
   '--rom',str(ROOT/'default/3dBilliards.uze'),'--peer-rom',str(a.peer_rom.resolve()),'--peer-elf',str(a.peer_elf.resolve()),
   '--race-to','1','--unthrottled','--local-fixture','--stack-guard',
   *(['--break-power',str(a.break_power)]if a.break_power is not None else [])],check=True)
 finally:network.stop()
if __name__=='__main__':main()
