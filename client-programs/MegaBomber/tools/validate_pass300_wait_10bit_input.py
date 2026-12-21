from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
core=(ROOT/'kernel/uzeboxVideoEngineCore.s').read_text()
vm1=(ROOT/'kernel/videoMode1/videoMode1.s').read_text()
kc=(ROOT/'kernel/uzeboxCore.c').read_text()
ih=(ROOT/'input.h').read_text()
gd=(ROOT/'gamedefines.h').read_text()
mk=(ROOT/'default/Makefile').read_text()
ps=(ROOT/'previewstream.c').read_text()
assert '.macro WAIT reg, clocks' in core
assert core.index('.macro WAIT reg, clocks') < core.index('#include VMODE_ASM_SOURCE')
for token in ('WAIT r19,1334','WAIT r19,HSYNC_USABLE_CYCLES - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT','WAIT r19,17'):
    assert token in vm1
assert 'lds ZL,sync_flags' not in vm1 and 'SYNC_FLAG_FIELD' not in vm1 and 'SYNC_FLAG_VSYNC' not in vm1
for token in ('curr_field','curr_frame','vsync_flag'):
    assert token in vm1
assert 'for(i=0;i<12;i++)' in kc
assert 'p1ButtonsLo|=(1<<11)' in kc and 'p2ButtonsLo|=(1<<9)' in kc
mb=ih[ih.index('void MbReadControllers(void){'):ih.index('#undef MB_WAIT_200NS')]
assert 'for(u8 i=0;i<30;i++)' in mb
assert 'i<12' in mb and '1U<<11' in mb and '1U<<9' in mb
assert 'mb_hwpad[chainPlayer++]=MbPackSnes(chain);' in mb
assert 'mb_hwpad[2]=0;' not in mb and 'mb_hwpad[3]=0;' not in mb
assert '-DSCREEN_TILES_V=22 -DVRAM_TILES_V=22' in mk
assert 'static char preview_stage_name[PREVIEW_STAGE_META_BYTES];' in ps
assert 'bool DetectMultitap(){ return false; }' in ih
assert 'bool multitap' not in gd
print('PASS pass301 Mode-1 old-kernel sync ABI, 22-row VRAM, P1 12-bit + P2-P4 chained 10-bit polling')
