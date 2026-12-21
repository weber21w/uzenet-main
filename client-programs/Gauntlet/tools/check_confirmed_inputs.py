"""Build/run the game-side Uzenet policy using the real portable v4 transport."""
from pathlib import Path
import os, subprocess, json,re
ROOT=Path(__file__).resolve().parents[1]
FW=Path(os.environ.get('UZENET_FIRMWARE','C:/uzenet-master/custom-firmware'))
out=ROOT/'build/uzenet';out.mkdir(parents=True,exist_ok=True)
cc=os.environ.get('CC','C:/mingw32/bin/gcc.exe')
command=[cc,'-std=c99','-O2','-Wall','-Wextra','-Werror',
         '-I'+str(ROOT/'network'),'-I'+str(FW/'include'),'-I'+str(FW/'client'),
         str(ROOT/'network/confirmed.c'),str(ROOT/'tests/confirmed_test.c'),
         str(FW/'client/un_minimal.c'),str(FW/'src/un_wire.c'),'-o',str(out/'confirmed-test.exe')]
subprocess.run(command,check=True)
result=subprocess.run([str(out/'confirmed-test.exe')],text=True,capture_output=True)
print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
def wsl(p):
    p=Path(p).resolve();return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
avr=['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-std=gnu99','-Os','-g',
     '-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
     '-I'+wsl(ROOT/'network'),'-I'+wsl(FW/'include'),'-I'+wsl(FW/'client'),
     wsl(ROOT/'network/confirmed.c'),wsl(ROOT/'tests/confirmed_test.c'),
     wsl(FW/'client/un_minimal_avr.S'),wsl(FW/'src/un_wire.c'),'-o',wsl(out/'confirmed-avr.elf')]
subprocess.run(avr,check=True)
probe=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',wsl(out/'confirmed-avr.elf'),
    '-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex',
    'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
    text=True,capture_output=True,timeout=60)
log=probe.stdout+probe.stderr;(out/'confirmed-avr.log').write_text(log)
probe.check_returncode();assert re.search(r'RESULT 1 0\b',log),log
print('AVR policy + assembly transport: passed')
(out/'confirmed-policy.json').write_text(json.dumps({
    'passed':True,'scope':'native and AVR policy with real v4 framing; modeled endpoint grants',
    'avr_assembly_transport':True,
    'paired_steps':1000,'output':result.stdout,
    'cartridge_integrated':False,'room_server_tested':False,'hardware_tested':False},indent=2)+'\n')
