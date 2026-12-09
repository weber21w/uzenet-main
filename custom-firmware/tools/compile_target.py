"""Compile-check the patched UART translation unit against real pinned headers.
This is NOT a linked firmware image or generated complete SDK configuration.
The explicit probe configuration below uses the module's defaults plus UART
defaults. A full upstream build and hardware validation remain required.
"""
import argparse,json,pathlib,subprocess
ROOT=pathlib.Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser()
ap.add_argument('--checkout',type=pathlib.Path,default=ROOT/'upstream/esp-at')
ap.add_argument('--compiler',type=pathlib.Path,default=pathlib.Path.home()/'esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-gcc')
args=ap.parse_args();tree=args.checkout.resolve();sdk=tree/'esp-idf'
out=ROOT/'build/target-check';out.mkdir(parents=True,exist_ok=True)
lock=json.loads((ROOT/'upstream.lock.json').read_text())
for repo,expected in ((tree,lock['commit']),(sdk,lock['sdk_commit'])):
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==expected
config={}
for line in (tree/'module_config/module_esp8266_default/sdkconfig.defaults').read_text().splitlines():
    if line.startswith('CONFIG_') and '=' in line:
        key,value=line.split('=',1)
        if value!='n':config[key]='1' if value=='y' else value
config.update(CONFIG_AT_UART_DEFAULT_DATABITS='8',CONFIG_AT_UART_DEFAULT_STOPBITS='1',
    CONFIG_AT_UART_DEFAULT_PARITY_BITS='0',CONFIG_AT_UART_DEFAULT_FLOW_CONTROL='1',
    CONFIG_LWIP_TCP_OVERSIZE_MSS='1')
(out/'sdkconfig.h').write_text('\n'.join('#define '+k+' '+v for k,v in config.items())+'\n')
includes=[out,tree/'main/include',tree/'main/un',tree/'components/at/include',
    sdk/'components/freertos/port/esp8266/include',sdk/'components/freertos/port/esp8266/include/freertos',
    sdk/'components/freertos/include/freertos',sdk/'components/freertos/include/freertos/private']
includes+=sorted(p for p in (sdk/'components').rglob('include') if p.is_dir())
includes += [sdk/'components/lwip/include/apps',sdk/'components/lwip/include/apps/sntp',
             sdk/'components/lwip/port/esp8266/include/arch',sdk/'components/newlib/platform_include']
flags=['-std=gnu99','-Os','-mlongcalls','-ffunction-sections','-fdata-sections',
    '-Werror=implicit-function-declaration','-Werror=incompatible-pointer-types',
    '-include',str(out/'sdkconfig.h')]+['-I'+str(p) for p in includes]
objects=[]
def compile(source,target,extra=()):
    cmd=[str(args.compiler),*flags,*extra,'-c',str(source),'-o',str(out/target)]
    result=subprocess.run(cmd,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    if result.stdout:print(result.stdout)
    if result.returncode:raise SystemExit(result.returncode)
    objects.append(target)
uart=tree/'main/interface/uart/at_uart_task.c'
compile(uart,'uart-un-pin.o',['-DCONFIG_UN_ENABLE=1','-DCONFIG_UN_RELAY=1'])
compile(uart,'uart-un-boot.o',['-DCONFIG_UN_ENABLE=1','-DCONFIG_UN_RELAY=1','-DCONFIG_UN_BOOT_STREAM=1'])
compile(uart,'uart-un-pin-control.o',['-DCONFIG_UN_ENABLE=1'])
compile(uart,'uart-stock.o')
for name in ('un_boot_stream','un_wire','un_session','un_relay','un_client','un_direct','un_game','un_pace','un_oob','un_endpoint','un_services','un_scores'):compile(tree/'main/un'/f'{name}.c',name+'.o')
report={'status':'passed','scope':'real ESP8266 compile-only; no firmware link, no hardware execution',
        'sdkconfig':'explicit compile probe derived from module defaults, not a complete generated config',
        'compiler':subprocess.check_output([str(args.compiler),'--version'],text=True).splitlines()[0],
        'objects':objects,'esp_at_commit':lock['commit'],'sdk_commit':lock['sdk_commit']}
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS: ESP8266 compile checks, PA7 network / PA7 control only / extension disabled')
