"""Apply the small browser UART overlay to a clean CUzeboxEX Git checkout."""
from pathlib import Path
import shutil
import subprocess
import sys

root=Path(sys.argv[1]).resolve()
source=Path(__file__).resolve().parent
# Keep the resident bootloader's SD and application handoff fixes in web builds.
shutil.copyfile(source/'bootloader5/default/Bootloader5.hex',root/'Bootloader.hex')
subprocess.run([sys.executable,str(root/'tools/bootloader_hex_to_c.py'),
                '--input',str(root/'Bootloader.hex'),
                '--output',str(root/'bootloader_builtin.h')],check=True)
# Keep the local speed feature reproducible on the pinned upstream checkout.
if 'cu_avr_speed_requested' not in (root/'cu_avr.h').read_text():
    subprocess.run(['git','apply','--check',str(source/'speed_hints.patch')],cwd=root,check=True)
    subprocess.run(['git','apply',str(source/'speed_hints.patch')],cwd=root,check=True)

p=root/'cu_uart.c'
s=p.read_text()
if '#include "browser_uart.inc"' not in s:
    start=s.index('void cu_esp_uzebox_write(uint8 val, auint cycle){ (void)val; (void)cycle; }')
    end=s.index('void cu_esp_reset_uart(void){}',start)+len('void cu_esp_reset_uart(void){}')
    s=s[:start]+'#ifdef TARGET_EMSCRIPTEN\n#include "browser_uart.inc"\n#else\n'+s[start:end]+'\n#endif'+s[end:]
    old='boole cu_uart_runtime_is_inert(void){ return TRUE; }'
    assert old in s
    s=s.replace(old,'boole cu_uart_runtime_is_inert(void){\n#ifdef TARGET_EMSCRIPTEN\n return FALSE;\n#else\n return TRUE;\n#endif\n}',1)
    p.write_text(s,newline='\n')
shutil.copyfile(source/'browser_uart.inc',root/'browser_uart.inc')
shutil.copyfile(source/'browser_endpoint.c',root/'browser_endpoint.c')
firmware=root/'browser_firmware'
firmware.mkdir(exist_ok=True)
for part in ('include','src'):
    shutil.copytree(source.parent/'custom-firmware'/part,firmware/part,dirs_exist_ok=True)
makefile=root/'Makefile'
make=makefile.read_text()
if 'browser_uzenet_coproc.o' not in make:
    marker='DEPS     = $(wildcard'
    at=make.index(marker)
    stanza='''ifeq ($(TSYS),emscripten)
CFLAGS += -I. -Ibrowser_firmware/include
BROWSER_FIRMWARE = wire endpoint services game client direct relay pace oob boot6_host
OBJECTS += $(OBD)/browser_endpoint.o $(addprefix $(OBD)/browser_un_,$(addsuffix .o,$(BROWSER_FIRMWARE))) $(OBD)/browser_uzenet_coproc.o $(OBD)/browser_uzenet_coproc_cpu.o
$(OBD)/browser_un_%.o: browser_firmware/src/un_%.c $(wildcard browser_firmware/include/*.h)
\t$(CC) -c -o $@ $< $(CFSPD)
$(OBD)/browser_uzenet_coproc.o: browser_firmware/src/uzenet_coproc.c $(wildcard browser_firmware/include/*.h)
\t$(CC) -c -o $@ $< $(CFSPD)
$(OBD)/browser_uzenet_coproc_cpu.o: browser_firmware/src/uzenet_coproc_cpu.c $(wildcard browser_firmware/include/*.h)
\t$(CC) -c -o $@ $< $(CFSPD)
$(OBD)/browser_endpoint.o: browser_endpoint.c $(wildcard browser_firmware/include/*.h)
\t$(CC) -c -o $@ $< $(CFSPD)
endif

'''
    if 'browser_endpoint.o' in make:
        s0=make.index('ifeq ($(TSYS),emscripten)\nCFLAGS += -I. -Ibrowser_firmware/include')
        s1=make.index('endif\n',s0)+len('endif\n')
        make=make[:s0]+stanza+make[s1:]
    else:
        make=make[:at]+stanza+make[at:]
    makefile.write_text(make,newline='\n')
print('Browser UART overlay prepared; native UART remains unchanged.')

# Select a separate persistent config only after a cartridge has loaded safely.
shutil.copyfile(source/'browser_profiles.inc',root/'browser_profiles.inc')
p=root/'main.c'
s=p.read_text()
if '#include "browser_profiles.inc"' not in s:
    old='static const char main_cfgfile[] = "config.cfg";'
    assert old in s
    s=s.replace(old,'#ifdef TARGET_EMSCRIPTEN\nstatic const char* main_cfgfile = "/user/config.cfg";\n#else\n'+old+'\n#endif',1)
    marker='static boole main_load_rom_file_internal(char const* path)\n{'
    assert marker in s
    s=s.replace(marker,'#ifdef TARGET_EMSCRIPTEN\n#include "browser_profiles.inc"\n#endif\n\n'+marker,1)
    marker='\teepdump_load(&(new_eepr[0]));'
    assert s.count(marker)==1
    s=s.replace(marker,'''#ifdef TARGET_EMSCRIPTEN
 if (!main_web_select_rom_profile(new_crom, sizeof(new_crom))){
  main_system_error("ROM CONFIG LOAD FAILED");
  if (main_loaded_rom_path[0]){ filesys_setpath(main_loaded_rom_path, NULL, 0U); }
  return FALSE;
 }
#endif
'''+marker,1)
    p.write_text(s,newline='\n')

p=root/'cu_avr.c'
s=p.read_text()
if 'web_uart_gpio' not in s:
    s=s.replace('#include "cu_avr.h"', '#include "cu_avr.h"\n#ifdef TARGET_EMSCRIPTEN\nextern void web_uart_gpio(auint,auint,auint);\nextern auint web_uart_pina(auint,auint);\n#endif')
    needle='   cpu_state.iors[CU_IO_PINA] = t2|t1|t0;'
    assert needle in s
    s=s.replace(needle,needle+'\n#ifdef TARGET_EMSCRIPTEN\n   web_uart_gpio(port==CU_IO_DDRA?cval:cpu_state.iors[CU_IO_DDRA],port==CU_IO_PORTA?cval:cpu_state.iors[CU_IO_PORTA],cpu_state.cycle);\n#endif')
    needle='  case CU_IO_SPSR:\n   ret ='
    assert needle in s
    s=s.replace(needle,'#ifdef TARGET_EMSCRIPTEN\n  case CU_IO_PINA:\n   ret=web_uart_pina(cpu_state.iors[CU_IO_PINA],cpu_state.cycle);\n   break;\n#endif\n'+needle)
    p.write_text(s,newline='\n')

if 'web_uart_reset_gpio' not in s:
    s=s.replace('extern void web_uart_gpio(auint,auint,auint);',
                'extern void web_uart_gpio(auint,auint,auint);\nextern void web_uart_reset_gpio(auint,auint);')
    needle='  case CU_IO_DDRD:\n'
    assert s.count(needle)==1
    s=s.replace(needle,needle+'#ifdef TARGET_EMSCRIPTEN\n   web_uart_reset_gpio(port==CU_IO_DDRD?cval:cpu_state.iors[CU_IO_DDRD],port==CU_IO_PORTD?cval:cpu_state.iors[CU_IO_PORTD]);\n#endif\n')
    p.write_text(s,newline='\n')

if 'mui_window_available' not in (root/'microui/mui_integration.c').read_text():
    subprocess.run(['git','apply','--check',str(source/'web_ui.patch')],cwd=root,check=True)
    subprocess.run(['git','apply',str(source/'web_ui.patch')],cwd=root,check=True)

if 'function refreshPointer' not in (root/'packaging/web/pre.js').read_text():
    subprocess.run(['git','apply','--check',str(source/'pointer_coords.patch')],cwd=root,check=True)
    subprocess.run(['git','apply',str(source/'pointer_coords.patch')],cwd=root,check=True)

if '(!ctx->mouse_down || ctx->mouse_pressed)' not in (root/'microui/microui.c').read_text():
    subprocess.run(['git','apply','--check',str(source/'pointer_hit.patch')],cwd=root,check=True)
    subprocess.run(['git','apply',str(source/'pointer_hit.patch')],cwd=root,check=True)

if 'appcfg_web_input_defaults' not in (root/'configcfg.c').read_text():
    subprocess.run(['git','apply','--check',str(source/'browser_controls.patch')],cwd=root,check=True)
    subprocess.run(['git','apply',str(source/'browser_controls.patch')],cwd=root,check=True)
