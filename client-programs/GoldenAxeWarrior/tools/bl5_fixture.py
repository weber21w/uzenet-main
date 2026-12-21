"""Private emulator fixture only: production GAW.UZE never includes BL5."""
import re
import struct
from build import ROOT,BUILD

def prepare(folder,frontend=False,*,image=None,application=None):
    if image is None:image=(ROOT/'default/GAW.UZE').read_bytes()
    if application is None:application=image if frontend else (BUILD/'gameplay.uze').read_bytes()
    header=(BUILD/'network-test/emulator/bootloader_builtin.h').read_text()
    boot=bytes(int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{2})U',header.split('cu_builtin_bootloader[')[1]))
    assert len(boot)==4096
    size=struct.unpack_from('<I',application,8)[0]
    program=application[512:512+size].ljust(61440,b'\xff')+boot
    records=[]
    for at in range(0,len(program),16):
        record=bytes([16,at>>8,at&255,0])+program[at:at+16]
        records.append(':'+record.hex()+f'{(-sum(record))&255:02x}')
    (folder/'services.hex').write_text('\n'.join(records)+'\n:00000001FF\n')
    (folder/'bootloader.hex').write_text('\n'.join(records[61440//16:])+'\n:00000001FF\n')
    # Explicitly erase the boot region in this test image. After exercising
    # real SPM, a direct UZE reload may intentionally retain resident BL5.
    bare=records[:61440//16]
    for at in range(61440,65536,16):
        record=bytes([16,at>>8,at&255,0])+b'\xff'*16
        bare.append(':'+record.hex()+f'{(-sum(record))&255:02x}')
    (folder/'application.hex').write_text('\n'.join(bare)+'\n:00000001FF\n')
    (folder/'GAW.UZE').write_bytes(image)
