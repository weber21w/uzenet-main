#!/usr/bin/env python3
from __future__ import annotations
import hashlib, struct, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
BASE=61952; DEP=512+4*1024*1024; ACTIVE=BASE+DEP; JOURNAL=2*ACTIVE; TOTAL=JOURNAL+512
with tempfile.TemporaryDirectory(prefix='UNTool-sd-release-') as td:
    t=Path(td); factory=t/'factory_WROOM-02.bin'; dep=t/'ESPAT23.DEP'; out=t/'out'
    factory.write_bytes((b'ESPAT23'+bytes(range(256))*1500)[:330000])
    subprocess.run(['python3',str(ROOT/'tools/build_firmware_dependency.py'),str(factory),str(dep)],check=True,capture_output=True,text=True)
    data=bytearray(dep.read_bytes()); data[104:112]=b'UZNETFW4'; dep.write_bytes(data)
    uze=t/'UN_TOOL.UZE'; h=bytearray(512);h[:6]=b'UZEBOX';prog=b'UZROMID1UNTOOL00'+(2).to_bytes(4,'little')+b'payload';struct.pack_into('<I',h,8,len(prog));uze.write_bytes(h+prog)
    ca=t/'UZCA.BIN'; records=bytearray()
    for index in range(2):
        pem=b'-----BEGIN CERTIFICATE-----\nTEST\n-----END CERTIFICATE-----\n'
        records+=struct.pack('<BBH',1,index,len(pem))+pem+b'\xff'*((-len(pem))%4)
    ca.write_bytes(b'\xf1\xf1'+struct.pack('<HI',2,len(records))+records)
    cmd=['python3',str(ROOT/'tools/build_sd_release.py'),'--uze',str(uze),'--ca',str(ca),'--firmware-dependency',str(dep),'--output',str(out)]
    subprocess.run(cmd,check=True,capture_output=True,text=True)
    packed=(out/'UN_TOOL.UZE').read_bytes(); assert len(packed)==TOTAL
    assert int.from_bytes(packed[0x195:0x199],'little')==TOTAL-BASE
    assert packed[BASE:BASE+8]==b'UZFW2\0\0\0'
    assert packed[BASE+512:BASE+512+factory.stat().st_size]==factory.read_bytes()
    assert not (out/'UZCA.BIN').exists()
    assert packed[BASE+144:BASE+152]==b'UZCAEMB1'
    assert packed[ACTIVE-8192:ACTIVE-8192+len(ca.read_bytes())]==ca.read_bytes()
    assert packed[ACTIVE:]==b'\xff'*(ACTIVE+512)
    sums=(out/'SHA256SUMS.txt').read_text(); assert hashlib.sha256(packed).hexdigest() in sums and 'UN_TOOL.UZE' in sums
    stage=out/'UN_STAGE.UZE'
    assert not stage.exists() and 'UN_STAGE' not in sums
    console=t/'UARTCON.UZE';console.write_bytes(h+prog)
    toolcmd=cmd.copy();toolcmd[-1]=str(t/'tools');toolcmd+=['--console',str(console)]
    subprocess.run(toolcmd,check=True,capture_output=True,text=True)
    toolbundle=(t/'tools/UN_TOOL.UZE').read_bytes();assert len(toolbundle)==TOTAL
    installcmd=cmd.copy();installcmd[-1]=str(t/'install');installcmd+=['--installer',str(console)]
    subprocess.run(installcmd,check=True,capture_output=True,text=True)
    installbundle=(t/'install/UN_TOOL.UZE').read_bytes();assert len(installbundle)==TOTAL
    assert installbundle[BASE+400:BASE+408]==b'UZINST01'
    assert installbundle[BASE+512+3*1024*1024+393216:BASE+512+3*1024*1024+393216+len(h+prog)]==console.read_bytes()
    assert not (t/'install/INSTALL.UZE').exists()
    dumpcmd=installcmd.copy();dumpcmd[dumpcmd.index('--output')+1]=str(t/'dump');dumpcmd+=['--serial-dump',str(console)]
    subprocess.run(dumpcmd,check=True,capture_output=True,text=True)
    dumpbundle=(t/'dump/UN_TOOL.UZE').read_bytes()
    assert dumpbundle[BASE+432:BASE+440]==b'UZSDMP01'
    assert dumpbundle[BASE+512+3*1024*1024+458752:BASE+512+3*1024*1024+458752+len(h+prog)]==console.read_bytes()
    assert not (t/'dump/SDLOG.UZE').exists()
    tooloffset=BASE+512+3*1024*1024
    assert toolbundle[tooloffset:tooloffset+len(h+prog)]==console.read_bytes()
    assert toolbundle[BASE+176:BASE+184]==b'UZTOOL01'
    terminalcmd=toolcmd+['--terminal',str(console),'--update-output']
    subprocess.run(terminalcmd,check=True,capture_output=True,text=True)
    terminalbundle=(t/'tools/UN_TOOL.UZE').read_bytes()
    assert terminalbundle[BASE+240:BASE+248]==b'UZTERM01'
    wificmd=terminalcmd+['--wifi',str(console)]
    subprocess.run(wificmd,check=True,capture_output=True,text=True)
    wifibundle=(t/'tools/UN_TOOL.UZE').read_bytes()
    assert wifibundle[BASE+272:BASE+280]==b'UZWIFI01'
    assert wifibundle[tooloffset+131072:tooloffset+131072+len(h+prog)]==console.read_bytes()

    import zlib
    boot=t/'BJTOV5.UZE';bh=bytearray(h);struct.pack_into('<I',bh,334,zlib.crc32(prog)&0xffffffff);boot.write_bytes(bh+prog)
    bootcmd=wificmd+['--bootjacker',str(boot)]
    subprocess.run(bootcmd,check=True,capture_output=True,text=True)
    bootbundle=(t/'tools/UN_TOOL.UZE').read_bytes()
    assert bootbundle[BASE+304:BASE+312]==b'UZBOOT01'
    assert bootbundle[tooloffset+196608:tooloffset+196608+len(bh+prog)]==boot.read_bytes()
    assert not (t/'tools/BJTOV5.UZE').exists()

    diagcmd=bootcmd+['--diagnostics',str(console)]
    subprocess.run(diagcmd,check=True,capture_output=True,text=True)
    diagbundle=(t/'tools/UN_TOOL.UZE').read_bytes()
    assert diagbundle[BASE+336:BASE+344]==b'UZDIAG01'
    assert diagbundle[tooloffset+262144:tooloffset+262144+len(h+prog)]==console.read_bytes()
    assert not (t/'tools/UN_DIAG.TXT').exists()
    assert terminalbundle[tooloffset+65536:tooloffset+65536+len(h+prog)]==console.read_bytes()
    import sys
    sys.path.insert(0,str(ROOT/'tools'))
    from build_firmware_dependency import validate
    validate(dumpbundle[BASE:ACTIVE])
    importcmd=dumpcmd.copy();importcmd[importcmd.index('--output')+1]=str(t/'import');importcmd+=['--certificate-import',str(console)]
    subprocess.run(importcmd,check=True,capture_output=True,text=True)
    importbundle=(t/'import/UN_TOOL.UZE').read_bytes()
    assert len(importbundle)==TOTAL and importbundle[BASE+464:BASE+472]==b'UZSSLI01'
    assert importbundle[BASE+512+3*1024*1024+524288:BASE+512+3*1024*1024+524288+len(h+prog)]==console.read_bytes()
    assert not (t/'import/SSLIMP.UZE').exists()
    validate(importbundle[BASE:ACTIVE])
    corrupt=bytearray(importbundle[BASE:ACTIVE]);corrupt[512+3*1024*1024+524288+512]^=1
    try:validate(corrupt)
    except SystemExit as e:assert 'certificate import helper checksum' in str(e)
    else:raise AssertionError('corrupt certificate import helper accepted')
    corrupt=bytearray(importbundle[BASE:ACTIVE]);struct.pack_into('<I',corrupt,472,512+3*1024*1024+458752)
    try:validate(corrupt)
    except SystemExit as e:assert 'certificate import helper geometry' in str(e)
    else:raise AssertionError('overlapping certificate import helper accepted')
    corrupt=bytearray(dumpbundle[BASE:ACTIVE]);corrupt[512+3*1024*1024+458752+512]^=1
    try:validate(corrupt)
    except SystemExit as e:assert 'serial dump helper checksum' in str(e)
    else:raise AssertionError('corrupt serial dump helper accepted')
    corrupt=bytearray(dumpbundle[BASE:ACTIVE]);struct.pack_into('<I',corrupt,440,512+3*1024*1024+393216)
    try:validate(corrupt)
    except SystemExit as e:assert 'serial dump helper geometry' in str(e)
    else:raise AssertionError('overlapping serial dump helper accepted')
    validate(installbundle[BASE:ACTIVE])
    corrupt=bytearray(installbundle[BASE:ACTIVE]);corrupt[512+3*1024*1024+393216+512]^=1
    try:validate(corrupt)
    except SystemExit as e:assert 'installer helper checksum' in str(e)
    else:raise AssertionError('corrupt installer helper accepted')
    corrupt=bytearray(installbundle[BASE:ACTIVE]);struct.pack_into('<I',corrupt,408,512+3*1024*1024+327680)
    try:validate(corrupt)
    except SystemExit as e:assert 'installer helper geometry' in str(e)
    else:raise AssertionError('overlapping installer helper accepted')
    validate(terminalbundle[BASE:ACTIVE])
    validate(wifibundle[BASE:ACTIVE])
    validate(bootbundle[BASE:ACTIVE])
    validate(diagbundle[BASE:ACTIVE])
    enrollcmd=diagcmd+['--enrollment',str(console)]
    subprocess.run(enrollcmd,check=True,capture_output=True,text=True)
    enrollbundle=(t/'tools/UN_TOOL.UZE').read_bytes()
    assert enrollbundle[BASE+368:BASE+376]==b'UZENRL01'
    validate(enrollbundle[BASE:ACTIVE])
    broken_enroll=bytearray(enrollbundle[BASE:ACTIVE]);broken_enroll[512+3*1024*1024+327680+512]^=1
    try:validate(broken_enroll)
    except SystemExit:pass
    else:raise AssertionError('corrupt enrollment helper accepted')

    broken_diag=bytearray(diagbundle[BASE:ACTIVE]);broken_diag[tooloffset-BASE+262144+512]^=1
    try: validate(broken_diag)
    except SystemExit: pass
    else: raise AssertionError('corrupt diagnostics helper accepted')

    for off in (tooloffset-BASE+196608+512,tooloffset-BASE+196608+334):
        brokenboot=bytearray(bootbundle[BASE:ACTIVE]);brokenboot[off]^=1
        try: validate(brokenboot)
        except SystemExit: pass
        else: raise AssertionError('corrupt BootJacker accepted')
    badgeom=bytearray(bootbundle[BASE:ACTIVE]);struct.pack_into('<I',badgeom,312,512)
    try: validate(badgeom)
    except SystemExit: pass
    else: raise AssertionError('bad BootJacker offset accepted')

    badwifi=bytearray(wifibundle[BASE:ACTIVE]);badwifi[tooloffset-BASE+131072+512]^=1
    try: validate(badwifi)
    except SystemExit: pass
    else: raise AssertionError('corrupt WiFi helper accepted')

    broken=bytearray(terminalbundle[BASE:ACTIVE]);broken[tooloffset-BASE+65536+512]^=1
    try: validate(broken)
    except SystemExit: pass
    else: raise AssertionError('corrupt terminal accepted')

    recovery=t/'BJTOV5.UZE'
    rh=bytearray(h); struct.pack_into('<I',rh,334,__import__('zlib').crc32(prog)&0xffffffff)
    recovery.write_bytes(rh+prog)
    recoverycmd=cmd.copy();recoverycmd[-1]=str(t/'recovery');recoverycmd+=['--bootjacker',str(recovery)]
    subprocess.run(recoverycmd,check=True,capture_output=True,text=True)
    assert not (t/'recovery/BJTOV5.UZE').exists()
    assert not (t/'recovery/BL5.TXT').exists()
    assert 'BJTOV5.UZE' not in (t/'recovery/SHA256SUMS.txt').read_text()
    broken=bytearray(recovery.read_bytes());broken[-1]^=1;recovery.write_bytes(broken)
    rejected=subprocess.run(recoverycmd+['--update-output'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    assert rejected.returncode!=0 and 'CRC' in rejected.stdout
    assert not (t/'recovery/BJTOV5.UZE').exists()
    import sys
    sys.path.insert(0,str(ROOT/'tools'))
    from build_firmware_dependency import validate
    # A developer rebuild cannot overwrite an in-progress installation.
    packed_path=out/'UN_TOOL.UZE'
    pending=bytearray(packed);pending[JOURNAL:JOURNAL+8]=b'UNUPD002';packed_path.write_bytes(pending)
    updatecmd=cmd+['--update-output']
    rejected=subprocess.run(updatecmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    assert rejected.returncode!=0 and 'journal' in rejected.stdout
    assert packed_path.read_bytes()==pending
    packed_path.write_bytes(packed)
    stage.write_bytes(b'\xff'*(ACTIVE+512))
    subprocess.run(updatecmd,check=True,capture_output=True,text=True)
    assert not stage.exists() and packed_path.read_bytes()==packed
    # Preserve legacy recovery data until its installation has been completed.
    stage.write_bytes(b'\xff'*ACTIVE+b'UNUPD001'+b'\xff'*504)
    rejected=subprocess.run(updatecmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    assert rejected.returncode!=0 and 'journal' in rejected.stdout and stage.exists()
    stage.unlink()
    validate(toolbundle[BASE:ACTIVE])
    from build_firmware_dependency import add_one_m,ONE_M_OFFSET
    small=b'\x5a'*(1024*1024)
    dual=add_one_m(toolbundle[BASE:ACTIVE],small);validate(dual)
    assert dual[ONE_M_OFFSET:ONE_M_OFFSET+len(small)]==small
    assert dual[512:512+factory.stat().st_size]==factory.read_bytes()
    assert dual[512+3*1024*1024:512+3*1024*1024+len(h+prog)]==console.read_bytes()
    corrupt=bytearray(dual);corrupt[ONE_M_OFFSET+41]^=1
    try: validate(corrupt)
    except SystemExit as e: assert '1 MiB firmware checksum' in str(e)
    else: raise AssertionError('corrupt 1 MiB image accepted')
    corrupt=bytearray(dual);struct.pack_into('<I',corrupt,216,0)
    try: validate(corrupt)
    except SystemExit as e: assert '1 MiB firmware geometry' in str(e)
    else: raise AssertionError('overlapping 1 MiB image accepted')
    corrupt=bytearray(toolbundle[BASE:ACTIVE]);corrupt[512+3*1024*1024+520]^=1
    try: validate(corrupt)
    except SystemExit as e: assert 'tool checksum' in str(e)
    else: raise AssertionError('corrupt embedded console accepted')
    bad=bytearray(dep.read_bytes());bad[-1]=0;baddep=t/'bad.dep';baddep.write_bytes(bad)
    badcmd=cmd.copy();badcmd[badcmd.index('--firmware-dependency')+1]=str(baddep);badcmd[-1]=str(t/'bad-out')
    rejected=subprocess.run(badcmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    assert rejected.returncode!=0 and 'padding' in rejected.stdout.lower()
    stock=bytearray(dep.read_bytes());stock[104:112]=b'\xff'*8;baddep.write_bytes(stock)
    rejected=subprocess.run(badcmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    assert rejected.returncode!=0 and 'custom uzenet' in rejected.stdout.lower()
    dep.unlink(); failed=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);assert failed.returncode!=0 and 'missing' in failed.stdout.lower()
print('PASS: fixed-size single-file UNTool release, reserved staging and recovery protection')
