"""Execute the production cartridge step for every online human seat.

Even seat zero must only display state: no physics, bot RNG or score changes.
"""
from pathlib import Path
import hashlib, json, shutil, subprocess, sys
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools'))
import cuex_source
out = root / 'tests/build/arena76-native'
out.mkdir(parents=True, exist_ok=True)
def run(args, **kw):
    return subprocess.check_output(list(map(str, args)), text=True, **kw)
elf = root / 'default/JumpnBump.elf'
symbols = {a[2]: int(a[0], 16) for line in run(['avr-nm', elf]).splitlines()
           if len(a := line.split()) == 3}
blob = out / 'game.bin'
run(['avr-objcopy', '-O', 'binary', '-R', '.eeprom', elf, blob])
rom = (root / 'default/JUMPNBMP.UZE').read_bytes()
assert rom[512:512 + blob.stat().st_size] == blob.read_bytes()
src = cuex_source.select()
names = ['cu_avr.c', 'cu_avrc.c', 'cu_avrfg.c', 'cu_hfile.c', 'cu_spi.c',
         'cu_spir.c', 'cu_spisd.c', 'cu_vfat.c', 'filesys.c']
record = cuex_source.fingerprint(src, names)
core = out / 'core'
core.mkdir(exist_ok=True)
for p in src.glob('*.h'):
    shutil.copyfile(p, core / p.name)
for name in names:
    shutil.copyfile(src / name, core / name)
p = core / 'cu_avr_n.h'
s = p.read_text()
needle = ' /* GDB stuff should be added here later */'
assert s.count(needle) == 1
s = s.replace(needle, ' extern void autostart_hook(unsigned);\n'
              ' autostart_hook(cpu_state.pc&32767U);\n' + needle)
p.write_text(s)
stub = core / 'stub/SDL2'
stub.mkdir(parents=True, exist_ok=True)
(stub / 'SDL.h').write_text('/* CPU-only test */\n')
runner_text = (root / 'tests/avr_core_runner.c').read_text().split('static unsigned read32', 1)[0]
for label, name in [('NET', 'rcproam_vm_ram_tiles'), ('LOCAL', 'jnb_un_local_mask'),
                    ('MASK', 'jnb_un_network_mask'), ('STAGE', 'jnb_un_stage'),
                    ('ACTIVE', 'jnb_un_active'), ('VSYNC', 'vsync_counter'),
                    ('RUN','run'), ('CHANGED','changed'), ('PLAYER','player'),
                    ('FRAME','jnb_frame_counter'), ('PAD','joypad1_status_lo')]:
    runner_text += f'#define {label} {symbols[name] & 4095}u\n'
runner_text += f'#define ENTRY {symbols["JnbStepGame"] // 2}u\n'
runner_text += '#define STOP (0xf804u/2)\n'
runner_text += r'''
static unsigned steps;
static unsigned char before[56];
void autostart_hook(unsigned pc){
    if(pc==STOP){
        cu_state_cpu_t *c=cu_avr_get_state();
        if(c->iors[24]!=1 || c->sram[FRAME]!=33 || memcmp(before,c->sram+PLAYER,56)){
            fprintf(stderr,"online seat failed: return=%u frame=%u changed=%u\n",c->iors[24],c->sram[FRAME],memcmp(before,c->sram+PLAYER,56));exit(1);
        }
        puts("{\"display_only\":true}");exit(0);
    }
    if(++steps>100000){fprintf(stderr,"step timeout pc=%x\n",pc*2);exit(1);}
}
int main(int argc,char **argv){
    if(argc!=3)return 2;
    cu_state_cpu_t *c=cu_avr_get_state();
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    memset(c->crom,255,sizeof c->crom);fread(c->crom,1,sizeof c->crom,f);fclose(f);
    cu_avr_autofuse(FALSE);cu_avr_reset();memset(c->sram,0,sizeof c->sram);
    c->iors[0x5d]=255;c->iors[0x5e]=16;
    /* Private test trampoline in unused boot space: CALL production step. */
    c->crom[0xf800]=0x0e;c->crom[0xf801]=0x94;
    c->crom[0xf802]=ENTRY&255;c->crom[0xf803]=ENTRY>>8;
    cu_avr_crom_update(0xf800,4);
    c->pc=0xf800/2;c->sram[LOCAL]=atoi(argv[2]);c->sram[MASK]=15;
    c->sram[STAGE]=3;c->sram[ACTIVE]=1;c->sram[RUN]=1;c->sram[CHANGED]=1;
    c->sram[FRAME]=33;c->sram[PAD]=128;
    memset(c->sram+PLAYER,0xa5,56);memcpy(before,c->sram+PLAYER,56);
    for(unsigned i=0;i<100000;i++)cu_avr_run();return 1;
}
'''
runner_c = out / 'runner.c'
runner_c.write_text(runner_text)
runner = out / 'runner'
run(['cc', '-O2', '-w', '-I' + str(stub.parent), '-I' + str(core), runner_c,
     *[core / name for name in names], '-o', runner])
cases = [1,2,4,8]
for local in cases:
    result = json.loads(run([runner, blob, local], cwd=out))
    assert result == {'display_only': True}, (local, result)
cuex_source.unchanged(src, record)
report = {'passed': True, 'cases': len(cases), 'cuex': record,
          'rom_sha256': hashlib.sha256(rom).hexdigest()}
(out / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
print('PASS production AVR: all four seats are display-only clients, including the first arrival')
