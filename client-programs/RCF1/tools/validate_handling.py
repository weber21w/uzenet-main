"""Measure real physics at 60 updates/sec, comparing tuned and NES handling."""
from pathlib import Path
import json,shutil,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
 binaries=[]
 for original in (0,1):
  binary=Path(tmp)/('physics-'+str(original));binaries.append(binary)
  subprocess.run([shutil.which('gcc'),'-O2','-std=c99','-Wno-unused-result','-DRCP_HOST_TEST','-DRCP_HOST_FLAT_ROAD',
   '-DRCP_NES_HANDLING='+str(original),'-Itools/nes_equiv/shim','-I.',
   'tools/nes_equiv/host_main.c','car_physics.c','assets/track_surface.c','-o',str(binary)],cwd=r,check=True)
 def run(original,level,commands):
  p=subprocess.run([str(binaries[original])],input=f'0 {level} {level} 0\n'+commands,text=True,capture_output=True,check=True)
  return [tuple(map(int,line.split())) for line in p.stdout.splitlines()]
 def frames(count,input=4):return ''.join(f'F {input} {f&255}\n' for f in range(count))
 tuned=run(0,0,frames(60,6));stock=run(1,0,frames(60,6))
 def rotation(states):return sum((b[4]-a[4])&255 for a,b in zip([(0,)*13]+states,states))
 assert rotation(tuned)==150 and rotation(stock)==180
 accel=[];recovery=[]
 for level in range(5):
  starts=[run(mode,level,frames(360)) for mode in (0,1)]
  half=[next(i+1 for i,row in enumerate(rows) if row[5]>=38) for rows in starts]
  accel.append(half)
  assert half[0]>=half[1]
  assert starts[0][-1][12]==starts[1][-1][12], 'top speed target changed'
  if level==4:assert starts[0]==starts[1], 'maximum acceleration changed'
  decay=[run(mode,level,'I 512 0 512 0 0 72 0 0 20 0 0 0\n'+frames(15)) for mode in (0,1)]
  assert abs(decay[0][-1][8])>=abs(decay[1][-1][8]), 'base grip became stronger'
  recovery.append([rows[-1][8] for rows in decay])
  if level==4:assert decay[0]==decay[1], 'maximum grip changed'
 assert accel[0][0]>accel[0][1] and recovery[0][0]>recovery[0][1]
 assert all(accel[n][0]>accel[n+1][0] for n in range(4)), 'acceleration upgrades must help'
 assert all(recovery[n][0]>=recovery[n+1][0] for n in range(4)), 'grip upgrades must help'
 print('PASS steering: 150 versus 180 heading units/second (16.7% slower)')
 print('PASS acceleration to speed 38, tuned/NES frames:',accel)
 print('PASS slip after 15 recovery frames, tuned/NES:',recovery)
 print('PASS top-speed targets and maximum acceleration/grip retained; each upgrade helps')
