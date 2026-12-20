"""Exercise the real editor/bootloader through controller input in CUzeBox."""
import hashlib
import json
from pathlib import Path
import shutil
import socket
import subprocess
import time
from PIL import Image

root=Path(__file__).resolve().parent
out=root/'build/emulator'
out.mkdir(exist_ok=True)
for source,name in ((root.parent/'default/emulator-romlist/cuzebox','cuzebox'),
                    (root.parent/'default/Bootloader5.hex','Bootloader.hex'),
                    (root/'build/UZENET.UZE','UZENET.UZE')):
    shutil.copy2(source,out/name)
for name in ('coderom.bin','eeprom.bin'):(out/name).unlink(missing_ok=True)
(out/'config.cfg').write_text('ResidentBootloader=1\nResidentBootloaderFile=Bootloader.hex\nSdTimingPreset=3\n')
original=(out/'UZENET.UZE').read_bytes()
fonts=(original[0xF200:0xF200+760],
       (root/'build/fonts.bin').read_bytes()[:760],
       (root/'build/fonts.bin').read_bytes()[760:])
def symbols(path):
    return {p[2]:int(p[0],16)&65535 for line in subprocess.check_output(['avr-nm','-n',str(path)],text=True).splitlines() if len(p:=line.split())==3}
app=symbols(root/'build/editor.elf')
boot=symbols(root.parent/'default/Bootloader5.elf')
with (out/'emulator.log').open('wb') as log:
    proc=subprocess.Popen([str(out/'cuzebox'),'--headless','--unthrottled','--paused','--api-port','23997','--config','config.cfg'],cwd=out,stdout=log,stderr=log)
    try:
        for _ in range(60):
            try:
                sock=socket.create_connection(('127.0.0.1',23997),timeout=.5)
                break
            except OSError:time.sleep(.1)
        else:raise RuntimeError('emulator API did not start')
        sock.settimeout(60)
        stream=sock.makefile('rb');stream.readline()
        def cmd(command):
            sock.sendall((command+'\n').encode());reply=json.loads(stream.readline())
            assert reply.get('ok'),reply
            return reply
        def read(address,length,kind='SRAM'):
            return b''.join(bytes(cmd(f'READ_MEM {kind} {address+i} {min(256,length-i)}')['values']) for i in range(0,length,256))
        def frames(n=90):
            target=cmd('GET_FRAME')['frame']+n
            cmd(f'RUN_FRAMES {n}');cmd(f'WAIT_FRAME {target} 300')
        def press(mask,n=90):
            cmd(f'SET_INPUT 0 {mask} 5');frames(n)
        def value(name):return read(app[name],1)[0]
        def capture(name):
            cmd('SCREENSHOT '+str(out/(name+'.bmp')))
            Image.open(out/(name+'.bmp')).save(out/(name+'.png'))
        frames(300)
        text=read(boot['vram']+38+1,32)
        assert bytes(c+32 for c in text).rstrip()==b'BL6 Theme Editor',('boot title',text,cmd('READ_REGS'))
        assert (cmd('READ_REGS')['pc']&0x7fff)>=0x7800, 'theme editor auto-flashed itself'
        press(8,300)
        capture('editor-colors')
        print('EDITOR', {name:value(name) for name in ('editor_status','editor_error','editor_slot','editor_bank','editor_field')},cmd('READ_REGS')['pc'],flush=True)
        assert value('editor_status')==3 and value('editor_error')==0, 'editor did not load appended theme'
        assert read(app['editor_theme'],224)==original[0xF200+760:0xF200+984]
        press(128)
        assert read(app['editor_theme']+17,1)==b'\x67', 'live red channel edit'
        assert read(app['pal_bg']+1,1)==b'\x67'
        press(8);capture('editor-preview')
        assert read(app['vram']+4*38+33,5)==bytes(ord(c)-32 for c in '+~ 3s')
        assert read(app['vram']+11*38+33,5)==bytes(ord(c)-32 for c in '+~ 3s')
        assert read(app['vram']+15*38+33,5)==bytes(ord(c)-32 for c in '+~16m')
        press(8)
        press(512,180)
        print('SAVE',value('editor_status'),value('editor_error'),flush=True)
        assert value('editor_status')==2 and not value('editor_dirty'), 'save/readback failed'
        edited=(out/'UZENET.UZE').read_bytes()
        expected=bytearray(original);expected[0xF200+777]=0x67
        assert edited==expected, 'save changed executable/header/font/padding or unrelated theme bytes'
        press(1)
        assert read(app['editor_theme']+17,1)==b'\x66' and value('editor_dirty')
        press(2);press(32);press(256,180)
        assert value('editor_status')==3 and read(app['editor_theme']+17,1)==b'\x67', 'reload lost saved edit'
        capture('editor-saved')
        before_lines=read(app['editor_theme'],224)
        press(4)
        for _ in range(3):press(32)
        assert value('editor_page')==1 and value('editor_field')==3
        press(128)
        expected_lines=bytearray(before_lines)
        for line in range(8,136):expected_lines[32+line]=(expected_lines[32+line]&0xF0)|1
        assert read(app['editor_theme'],224)==expected_lines, 'scanline range edit touched wrong lines'
        capture('editor-lines')
        press(1)
        assert read(app['editor_theme'],224)==before_lines, 'scanline undo failed'
        press(4)
        assert value('editor_page')==2 and value('editor_font')==0
        capture('editor-font-classic')
        for index,name in ((1,'terminal'),(2,'bold')):
            press(128)
            assert value('editor_font')==index and value('editor_dirty')
            assert read(app['tileset'],760)==fonts[index], 'font choice did not copy all glyphs'
            assert read(app['editor_theme'],224)==before_lines, 'font choice changed colors'
            capture('editor-font-'+name)
            press(8);capture('editor-preview-'+name);press(8)
        press(1)
        assert value('editor_font')==1 and read(app['tileset'],760)==fonts[1], 'font undo failed'
        press(1)
        assert value('editor_font')==2 and read(app['tileset'],760)==fonts[2], 'font redo failed'
        press(128)
        assert value('editor_font')==0 and read(app['tileset'],760)==fonts[0], 'right font wrap failed'
        press(64)
        assert value('editor_font')==2 and read(app['tileset'],760)==fonts[2], 'left font wrap failed'
        press(4)
        assert value('editor_page')==0, 'page cycle did not return to colors'
        press(4);press(4)
        # An externally supplied font remains valid. Undo must restore its
        # exact bitmap even though it has no built-in font ID. Reserved bytes
        # are deliberately nonzero to verify preservation during later saves.
        custom=bytearray(edited)
        custom[0xF200+(ord('A')-32)*8]^=8
        custom[0xF200+984:]=bytes(range(40))
        (out/'UZENET.UZE').write_bytes(custom);cmd('SD_RESET')
        press(2);press(32);press(256,180)
        custom_font=custom[0xF200:0xF200+760]
        assert value('editor_font')==3 and read(app['tileset'],760)==custom_font, 'custom font not recognized'
        press(1)
        assert read(app['tileset'],760)==custom_font and not value('editor_dirty'), 'reload did not clear undo'
        press(64)
        assert value('editor_font')==2 and read(app['tileset'],760)==fonts[2]
        press(1)
        assert value('editor_font')==3 and read(app['tileset'],760)==custom_font, 'custom font undo lost glyphs'
        press(1)
        assert value('editor_font')==2 and read(app['tileset'],760)==fonts[2]
        press(64)
        assert value('editor_font')==1 and read(app['tileset'],760)==fonts[1]
        press(512,180)
        assert value('editor_status')==2 and not value('editor_dirty'), 'font save/readback failed'
        expected=bytearray(custom);expected[0xF200:0xF200+760]=fonts[1]
        edited=(out/'UZENET.UZE').read_bytes()
        assert edited==expected, 'font save changed executable, colors or reserved bytes'
        press(128)
        assert value('editor_font')==2
        press(2);press(32);press(256,180)
        assert value('editor_font')==1 and read(app['tileset'],760)==fonts[1], 'saved font reload failed'
        assert read(app['editor_theme'],224)==before_lines
        capture('editor-font-saved')
        # The app must reject missing/wrong-sized targets without creating or
        # overwriting any other file. All mutations are in this disposable card.
        (out/'UZENET.UZE').rename(out/'MISSING.TMP');cmd('SD_RESET')
        press(512,180)
        assert value('editor_status')==6 and value('editor_error')==20
        assert not (out/'UZENET.UZE').exists()
        (out/'MISSING.TMP').rename(out/'UZENET.UZE')
        (out/'UZENET.UZE').write_bytes(edited[:-1]);cmd('SD_RESET')
        press(512,180)
        assert value('editor_status')==6 and value('editor_error')==21
        assert (out/'UZENET.UZE').read_bytes()==edited[:-1]
        invalid=bytearray(edited);invalid[0]=0
        (out/'UZENET.UZE').write_bytes(invalid);cmd('SD_RESET')
        press(512,180)
        assert value('editor_status')==6 and value('editor_error')==22
        assert (out/'UZENET.UZE').read_bytes()==invalid
        (out/'UZENET.UZE').write_bytes(edited);cmd('SD_RESET')
        # Save + return uses the fixed bootlib request entry and the BL6 menu
        # bypass. The loader must now read the colors from the edited tail.
        press(2)
        for _ in range(3):press(32)
        press(256,300)
        assert (cmd('READ_REGS')['pc']&0x7fff)>=0x7800, 'return did not reach BL6'
        theme=bytearray(edited[0xF200+760:0xF200+984])
        theme[15]=7;theme[31]=theme[32+boot['progress_line']]=255
        assert read(boot['pal_fg'],224)==theme, 'BL6 did not display the saved theme'
        assert read(boot['tileset'],760)==fonts[1], 'BL6 did not load the saved font'
        capture('bootloader-saved-theme')
        cmd('RESET');frames(300)
        assert value('editor_status')==3 and read(app['editor_theme']+17,1)==b'\x67', 'saved theme did not survive reset'
        assert value('editor_font')==1 and read(app['tileset'],760)==fonts[1], 'saved font did not survive reset'
        assert (out/'UZENET.UZE').read_bytes()==edited
        report={'bootloader_sha256':hashlib.sha256((out/'Bootloader.hex').read_bytes()).hexdigest(),
                'editor_sha256':hashlib.sha256(original).hexdigest(),
                'host_file_changed':edited!=original,
                'verified':'Native bootloader selection, editor boot, appended resource load, palette/scanline edits, all three fonts and wrap, preview, font/color undo and redo, custom font preservation/undo, save/readback, reload, missing/truncated/invalid-header rejection, unchanged executable/padding/reserved bytes, return to BL6 with the saved font/theme, and persistence after reset.'}
        (out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps(report,indent=2),flush=True)
        cmd('QUIT');proc.wait(timeout=5)
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=5)
