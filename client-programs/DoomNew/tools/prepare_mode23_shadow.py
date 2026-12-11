#!/usr/bin/env python3
"""Create a private Uzebox kernel tree with Mode 23 pointer flipping enabled."""
from pathlib import Path
import argparse, shutil


def patch_doom_sound_engine(path: Path) -> None:
    """Trim stock STREAM code to the subset emitted by Doom's converter.

    The generated score bakes MIDI/MUS channel volume into every Note-On, so
    controller events are absent. Doom also fixes track/master volume at 255.
    Removing those generic paths saves flash and one multiply per active
    channel per frame without changing patch envelopes or STREAM looping.
    """
    t=path.read_text()

    # Generated Doom STREAMs never contain 0xE0 controller events.
    marker='}else{//c2 = 0b11100000 "channel" = 7<<5 indicates Controller Event'
    if marker not in t:
        raise SystemExit('unexpected uzeboxSoundEngine.c STREAM controller block')
    a=t.index(marker)
    tail='\n\t\t\t\t\t}\n\t\t\t\t}'
    b=t.index(tail,a)
    # Consume through the controller block's closing brace, leaving the outer
    # event-command brace in place.
    t=t[:a]+'}' + t[b+len('\n\t\t\t\t\t}'):]

    # Allocated channels are fixed for Doom; the original source also used |
    # rather than &, making this condition unconditionally true anyway.
    old=(
        '\n\t\t\t\t\tif(tracks[channel].flags|TRACK_FLAGS_ALLOCATED)//allocated==true\n'
        '\t\t\t\t\t\tTriggerNote(channel,tracks[channel].patchNo,c2,c1);\n'
    )
    if old not in t:
        raise SystemExit('unexpected TriggerNote allocation block')
    t=t.replace(old,
        '\n\t\t\t\t\tTriggerNote(channel,tracks[channel].patchNo,c2,c1);\n',1)

    t=t.replace('\tmasterVolume=DEFAULT_MASTER_VOL;\n','',1)
    t=t.replace('\t\ttracks[t].trackVol=DEFAULT_TRACK_VOL;\n','',1)
    t=t.replace('\tu8 c1,c2,trackVol;','\tu8 c1,c2;',1)

    # STREAM/RAM does not use MIDI running status, and SONG_SPEED=0 compiles
    # all timing rescale logic out. Removing the dead initializations lets the
    # linker discard these generic globals when their setter/getter sections
    # are also unreferenced.
    ram_start=(
        '\t\t\tsongSpeed\t= 0;\n\n'
        '\t\t\tlastStatus\t= 0;\n'
    )
    if ram_start not in t:
        raise SystemExit('unexpected STREAM/RAM StartSong state block')
    t=t.replace(ram_start,'',1)

    start='\t\t\t//compute final frame volume\n\t\t\tif(track->flags&TRACK_FLAGS_PRIORITY){'
    if start not in t:
        raise SystemExit('unexpected stock volume block start')
    a=t.index(start)
    end='\n\t\t#if NO_PC_TREMOLO == 0\n\t\t\ttrack->tremoloPos+=track->tremoloRate;'
    b=t.index(end,a)
    repl=(
        '\t\t\t/* Doom streams bake channel volume into Note-On and always run at\n'
        '\t\t\t * full master volume. Keep only note x envelope scaling. */\n'
        '\t\t\tif(track->noteVol!=0 && track->envelopeVol!=0){\n'
        '\t\t\t\tuVol=(track->noteVol*track->envelopeVol)+0x100;\n'
        '\t\t\t\tuVol>>=8;\n'
        '\t\t\t}else{\n'
        '\t\t\t\tuVol=0;\n'
        '\t\t\t}\n'
    )
    t=t[:a]+repl+t[b:]
    path.write_text(t)


def patch_doom_pff_config(path: Path) -> None:
    """Enable stock Petit FatFs seek only in Doom's private kernel shadow."""
    import re
    t=path.read_text()
    pat=r'(?m)^(\s*#define\s+PF_USE_LSEEK\s+)0(\s*/\*.*)$'
    t2,n=re.subn(pat, r'\g<1>1\g<2>', t, count=1)
    if n==0:
        if re.search(r'(?m)^\s*#define\s+PF_USE_LSEEK\s+1(?:\s|$)', t):
            return
        raise SystemExit('unexpected pffconf.h: PF_USE_LSEEK setting not found')
    path.write_text(t2)


def patch_doom_pff_attach(path: Path) -> None:
    """Expose only PFF's internal filesystem-pointer assignment."""
    t=path.read_text()
    if 'void DoomPffAttach(FATFS *fs)' in t:
        return
    needle='static FATFS *FatFs;'
    if needle not in t:
        raise SystemExit('unexpected pff.c: FatFs pointer not found')
    t=t.replace(needle, needle+'\n\nvoid DoomPffAttach(FATFS *fs)\n{\n\tFatFs=fs;\n}\n',1)
    path.write_text(t)


def patch_scanline_hook(path: Path) -> None:
    """let Mode 23 serve render lines one pair at a time.

    When vm23_scanline is non-zero the HSYNC ISR jumps to vm23_scanline_line
    for every in-range render line instead of calling VMODE_FUNC once. The
    5-cycle flag test is taken back out of the pre-call WAIT, so the stock
    full-frame path keeps its exact 0x234 call cycle.
    """
    t=path.read_text()
    old=("\tsub ZH,r0\t\t\t\n\tcp ZL,ZH\n\tbrlo no_render\n")
    if t.count(old)!=1:
        raise SystemExit('unexpected uzeboxVideoEngineCore.s render range check')
    t=t.replace(old,old+(
        "#if VM23_SCANLINE_HOOK\n"
        "\tlds ZH,vm23_scanline\n"
        "\ttst ZH\n"
        "\tbreq 1f\n"
        "\tjmp vm23_scanline_line\n"
        "1:\n"
        "#endif\n"),1)
    old_wait='\tWAIT r16,230-(AUDIO_OUT_HSYNC_CYCLES)\n'
    if t.count(old_wait)!=1:
        raise SystemExit('unexpected uzeboxVideoEngineCore.s pre-call WAIT')
    t=t.replace(old_wait,(
        "#if VM23_SCANLINE_HOOK\n"
        "\tWAIT r16,230-(AUDIO_OUT_HSYNC_CYCLES)-5\n"
        "#else\n"+old_wait+"#endif\n"),1)
    path.write_text(t)


ap=argparse.ArgumentParser()
ap.add_argument('--kernel',required=True,type=Path)
ap.add_argument('--shadow',required=True,type=Path)
ap.add_argument('--asm',required=True,type=Path)
a=ap.parse_args()
if a.shadow.exists(): shutil.rmtree(a.shadow)
shutil.copytree(a.kernel,a.shadow)
vm=a.shadow/'videoMode23'
if not vm.is_dir(): raise SystemExit(f'missing {vm}')
shutil.copy2(a.asm,vm/'videoMode23.s')
hp=vm/'videoMode23.h'
h=hp.read_text()
if 'VM23_POINTER_FLIP' not in h:
    guard='#define VIDEOMODE23_H'
    if guard not in h: raise SystemExit('unexpected videoMode23.h include guard')
    h=h.replace(guard,guard+'\n\n#define VM23_POINTER_FLIP 1\n#define VM23_LATCHED_POINTER_FLIP 1',1)
if 'extern u8 sBuffer[VM23_BUFFER_SIZE];' in h:
    h=h.replace('extern u8 sBuffer[VM23_BUFFER_SIZE];','extern u8 *sBuffer;',1)
elif 'extern u8 *sBuffer;' not in h:
    raise SystemExit('unexpected sBuffer declaration in videoMode23.h')
hp.write_text(h)
patch_doom_sound_engine(a.shadow/'uzeboxSoundEngine.c')
patch_doom_pff_config(a.shadow/'petitfatfs'/'pffconf.h')
patch_doom_pff_attach(a.shadow/'petitfatfs'/'pff.c')
patch_scanline_hook(a.shadow/'uzeboxVideoEngineCore.s')
p=a.shadow/'uzeboxVideoEngineCore.s'
t=p.read_text()
assert t.count('sync_end:')==1
t=t.replace('sync_end:', 'sync_end:\n#if DOOM_UZENET\n\tcall NetworkUartBlank\n#endif\n')
p.write_text(t)
print(f'prepared pointer-flip Mode 23 + Doom-trimmed STREAM + stock pf_lseek/attach PFF kernel shadow at {a.shadow}')
