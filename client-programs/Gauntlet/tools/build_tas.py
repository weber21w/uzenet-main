"""Build an isolated 64 KiB TAS reference without replacing default firmware.

Uses the Makefile's actual compile/link flags. Loose assets are hard-linked
when possible; no CUzeBox executable is copied. This requires existing exports.
"""
import argparse,concurrent.futures,hashlib,json,os,re,shlex,shutil,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--out',default='build/tas-firmware')
    p.add_argument('--normal-uzenet',action='store_true',help='Isolated 64 KiB Uzenet integration experiment; no resident BL5')
    p.add_argument('--avr-prefix',default='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-')
    args=p.parse_args();out=(ROOT/args.out).resolve()
    if not out.is_relative_to(ROOT/'build'):p.error('Output must be under this project build directory')
    objects=out/'obj';objects.mkdir(parents=True,exist_ok=True)
    make=shutil.which('mingw32-make') or 'C:/mingw32/bin/mingw32-make.exe'
    mode=0 if args.normal_uzenet else 1
    if args.normal_uzenet:subprocess.run([sys.executable,str(ROOT/'tools/network_compat.py')],check=True)
    if args.normal_uzenet and args.out=='build/tas-firmware':out=ROOT/'build/uzenet-firmware';objects=out/'obj';objects.mkdir(parents=True,exist_ok=True)
    plan=subprocess.check_output([make,'-Bn','-C',str(ROOT/'default'),f'TAS_COMPAT={mode}','BL5=0',f'PASSWORDS={mode}',f'DIAGNOSTICS={mode}',f'UZENET={1-mode}','PYTHON='+sys.executable,'AVR_PREFIX='+args.avr_prefix,'Gauntlet.elf'],text=True)
    commands=[];link=None
    for line in plan.splitlines():
        if 'avr-gcc"' not in line and not line.startswith('avr-gcc '):continue
        cmd=shlex.split(line)
        if '-c' in cmd:
            cmd[cmd.index('-o')+1]=str(objects/cmd[cmd.index('-o')+1]);commands.append(cmd)
        else:
            link=[str(objects/a) if a.endswith('.o') else a.replace('-Map=Gauntlet.map','-Map='+str(out/'Gauntlet.map')) for a in cmd]
            link[link.index('-o')+1]=str(out/'Gauntlet.elf')
    assert commands and link,'No compiler commands in Makefile plan'
    if args.normal_uzenet:
        # Exact object names in the foreground layout otherwise pull the live
        # default objects into this isolated link in addition to these objects.
        layout=(ROOT/'default/foreground-layout.ld').read_text()
        layout=re.sub(r'(?m)^(\s+)([\w-]+\.o)\(',r'\1*\2(',layout)
        (out/'foreground-layout.ld').write_text(layout)
        link=[a.replace('-T,foreground-layout.ld','-T,'+(out/'foreground-layout.ld').as_posix()) for a in link]
    def run(cmd):
        result=subprocess.run(cmd,cwd=ROOT/'default',capture_output=True,text=True)
        return result.returncode,result.stdout+result.stderr
    with concurrent.futures.ThreadPoolExecutor(4) as pool:results=list(pool.map(run,commands))
    (out/'compile.log').write_text('\n'.join(text for _,text in results))
    if any(code for code,_ in results):raise RuntimeError('Compile failed: '+str(out/'compile.log'))
    code,text=run(link);(out/'link.log').write_text(text)
    if code:raise RuntimeError('Link failed: '+str(out/'link.log'))
    for extension,format in (('bin','binary'),('hex','ihex')):
        subprocess.run([args.avr_prefix+'objcopy','-O',format,'-R','.eeprom',str(out/'Gauntlet.elf'),str(out/f'Gauntlet.{extension}')],check=True)
    (out/'Gauntlet.sym').write_bytes(subprocess.check_output([args.avr_prefix+'nm','-n',str(out/'Gauntlet.elf')]))
    (out/'.bl5-config').write_text('0\n')
    env=dict(os.environ,GAUNTLET_ALLOW_OVERSIZE='1')
    subprocess.run([sys.executable,str(ROOT/'tools/make_support.py'),'pack',str(out/'Gauntlet.bin'),str(out/'GAUNT128.UZE'),'Gauntlet'],check=True,env=env)
    subprocess.run([sys.executable,str(ROOT/'tools/make_support.py'),'size',str(out/'Gauntlet.elf'),args.avr_prefix+'size','Gauntlet'],check=True,env=env)
    for source in (ROOT/'default').glob('*.DAT'):
        if mode and source.name=='PAUSE.DAT':source=ROOT/'build/menu-effects/PAUSE-TAS.DAT'
        target=out/('PAUSE.DAT' if source.name=='PAUSE-TAS.DAT' else source.name)
        if target.exists() and os.path.samefile(source,target):continue
        if target.exists():target.unlink()
        try:target.hardlink_to(source)
        except OSError:shutil.copy2(source,target)
    memory=json.loads((out/'memory.json').read_text())
    report=dict(tas_compat=mode,passwords=mode,diagnostics=mode,uzenet=1-mode,bl5=0,flash=memory['flash'],physical_flash_remaining=65536-memory['flash'],sram=memory['sram'],stack=memory['sram_remaining_for_stack'],sha256=hashlib.sha256((out/'GAUNT128.UZE').read_bytes()).hexdigest())
    (out/'build-report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
