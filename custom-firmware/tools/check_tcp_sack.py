"""Compile the actual pinned lwIP stack and exercise SACK wire behavior."""
from pathlib import Path
import argparse,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
a=argparse.ArgumentParser(description=__doc__);a.add_argument('checkout',type=Path);args=a.parse_args()
src=args.checkout.resolve()/'esp-idf/components/lwip/lwip/src';fixture=root/'tests/lwip_recovery'
with tempfile.TemporaryDirectory(prefix='un-tcp-sack-') as folder:
 for enabled in (0,1):
  exe=Path(folder)/f'sack{enabled}'
  cmd=['cc','-std=c99','-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=undefined','-no-pie','-DCONFIG_UN_LOW_LATENCY=1',f'-DLWIP_TCP_SACK_OUT={enabled}','-I'+str(fixture),'-I'+str(src/'include'),str(fixture/'test_sack.c')]
  cmd += [str(p) for p in sorted((src/'core').glob('*.c'))]+[str(p) for p in sorted((src/'core/ipv4').glob('*.c'))]+['-o',str(exe)]
  subprocess.run(cmd,check=True)
  for peer in ['peer-sack','peer-legacy']:subprocess.run([str(exe),peer],check=True)
