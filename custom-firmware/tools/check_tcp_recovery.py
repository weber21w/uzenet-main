#!/usr/bin/env python3
"""Run the pinned real lwIP stack with dropped feedback and reverse audio.

Usage: check_tcp_recovery.py ESP_AT_CHECKOUT
Apply the overlay first. Both low-latency and legacy policy branches compile.
The fixture injects actual IP/TCP packets and counts outgoing retransmissions;
no retransmission timer is advanced and no TCP logic is copied into the test.
"""
from pathlib import Path
import argparse,json,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
a=argparse.ArgumentParser(description=__doc__);a.add_argument('checkout',type=Path)
a.add_argument('--sanitize',action='store_true')
a.add_argument('--no-reset-hook',action='store_true');args=a.parse_args()
src=args.checkout.resolve()/'esp-idf/components/lwip/lwip/src';fixture=root/'tests/lwip_recovery'
assert (src/'core/tcp_in.c').is_file()
with tempfile.TemporaryDirectory(prefix='un-tcp-recovery-') as folder:
 for enabled in (False,True):
  exe=Path(folder)/('awake' if enabled else 'legacy')
  command=['cc','-std=c99','-O2','-I'+str(fixture),'-I'+str(src/'include')]
  if args.sanitize:command+=['-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-pie','-no-pie']
  if enabled:command+=['-DCONFIG_UN_LOW_LATENCY=1']
  if args.no_reset_hook:command+=['-DNO_RESET_HOOK=1']
  command += [str(fixture/'test.c')]+[str(p) for p in sorted((src/'core').glob('*.c'))]+[str(p) for p in sorted((src/'core/ipv4').glob('*.c'))]+['-o',str(exe)]
  subprocess.run(command,check=True)
  for mode in ('pure','interleave','data-only','window-update','new-ack'):
   print('Policy',exe.name,'case',mode,flush=True)
   subprocess.run([str(exe),mode],check=True)
  # Same stack and flags, different fixture: ACK timing while a gap is filled.
  gap=Path(folder)/(exe.name+'-gap-ack')
  subprocess.run([str(fixture/'test_gap_ack.c') if x==str(fixture/'test.c') else str(gap) if x==str(exe) else x for x in command],check=True)
  subprocess.run([str(gap)],check=True)
print('PASS: real lwIP fast recovery under reverse traffic; legacy behavior, data-only, window updates and new ACKs preserved')
