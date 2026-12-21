"""Build a private Windows UART-probe emulator from the LinksAwakening test reference.

Only this project's default/.build/network-test directory is written. Shared
emulators, firmware, provisioned connections and running user games are untouched.
"""
from pathlib import Path
import concurrent.futures
import os
import shutil
import subprocess
from build import ROOT,BUILD

OUT=BUILD/'network-test'
CC=os.environ.get('CC','C:/mingw32/bin/gcc.exe')

def build():
    source=ROOT.parent/'Amoebax/default/network-test/emulator'
    target=OUT/'emulator';target.mkdir(parents=True,exist_ok=True)
    for p in source.iterdir():
        if p.is_file() and p.suffix in ('.c','.h','.inc'):
            dest=target/p.name
            if not dest.exists() or dest.read_bytes()!=p.read_bytes():shutil.copy2(p,dest)
    # The Linux reference polls an empty async queue before ESP startup.
    # Windows critical sections require initialization; this private fixture
    # has no ESP worker until the UART probe takes over.
    esp=target/'cu_esp_net.c';text=esp.read_text()
    text=text.replace('static void cu_esp_async_drain_events(void)\n{',
                      'static void cu_esp_async_drain_events(void)\n{\n    if(!esp_state.async_sync_init)return;')
    esp.write_text(text)
    names='main cu_ufile cu_hfile cu_avr cu_avrc cu_avrfg cu_ctr cu_kbd cu_mouse cu_gun cu_multitap cu_vdev cu_spi cu_spir cu_esp_data cu_uart cu_esp_at cu_esp_ap cu_esp_net midi cu_haptic cu_vfat cu_spisd filesys eepdump romdump configcfg api_server web_server cheats remote_roms guicore audio ginput frame chars textgui conout savestate rollback netplay debug_source debug_dwarf debug_timing debug_sd_fs_history debug_sd_timing_analysis'.split()
    flags=['-std=gnu17','-O2','-DTARGET_WINDOWS_MINGW','-Dmain=SDL_main','-DENABLE_API_SERVER=1','-DENABLE_DEBUGGER=1','-DENABLE_ESP=1','-DVER_DATE=20261026','-DFLAG_GUI_VKEYBOARD_DEFAULT=0','-IC:/mingw32/include','-I'+str(target)]
    flagfile=target/'flags.txt';old_flags=flagfile.read_text() if flagfile.exists() else ''
    current_flags=' '.join(flags)
    def compile_one(name):
        src=target/(name+'.c');obj=target/(name+'.o')
        if old_flags==current_flags and obj.exists() and obj.stat().st_mtime>src.stat().st_mtime:return str(obj)
        result=subprocess.run([CC,*flags,'-c',str(src),'-o',str(obj)],capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stderr)
        return str(obj)
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:objects=list(pool.map(compile_one,names))
    subprocess.run([CC,*objects,'-LC:/mingw32/lib','-lmingw32','-lSDL2main','-lSDL2','-lws2_32','-liphlpapi','-licmp','-lwinmm','-o',str(target/'cuzebox.exe')],check=True)
    flagfile.write_text(current_flags)
    shutil.copy2('C:/mingw32/bin/SDL2.dll',target/'SDL2.dll')
    firmware=Path('C:/uzenet-master/custom-firmware')
    from prepare_network_firmware import prepare
    patched=prepare()
    sources=[firmware/'src'/f'un_{n}.c' for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')]
    sources=[patched/p.name if (patched/p.name).exists() else p for p in sources]
    subprocess.run([CC,'-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-I'+str(firmware/'include'),*map(str,sources),str(ROOT/'tools/network_fixture.c'),str(ROOT/'tools/network_crypto_windows.c'),'-lbcrypt','-o',str(OUT/'peer.dll')],check=True)
    print(target/'cuzebox.exe')

if __name__=='__main__':build()
