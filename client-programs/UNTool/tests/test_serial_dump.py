from pathlib import Path
import importlib.util,subprocess,tempfile,zlib
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('decoder',ROOT/'tools/decode_serial_dump.py');decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
with tempfile.TemporaryDirectory() as folder:
    work=Path(folder);binary=work/'test'
    subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-fsanitize=address,undefined','-DUNTOOL_SERIAL_DUMP_TEST','-I'+str(ROOT/'tests/fake'),'-I'+str(ROOT),str(ROOT/'tests/serial_dump_test.c'),str(ROOT/'serial_dump.c'),str(ROOT/'platform_uart.c'),'-o',str(binary)],check=True)
    subprocess.run([str(binary),str(work)],check=True)
    good=decoder.decode((work/'good.bin').read_bytes());assert good['clean_end'] and not good['warnings'],good['warnings']
    tx=b''.join(r['data'] for r in good['records'] if r['kind']=='TX');rx=b''.join(r['data'] for r in good['records'] if r['kind']=='RX')
    assert tx==bytes(i&255 for i in range(2000))+b'\x00\xff'
    assert rx==bytes((255-i)&255 for i in range(1500))
    assert any(r['kind']=='BAUD' and int.from_bytes(r['data'],'little')==115200 for r in good['records'])
    assert any(r['kind']=='HELPER' and r['data']==b'\x40' for r in good['records'])
    overflow=decoder.decode((work/'overflow.bin').read_bytes())
    assert any('overflow' in w for w in overflow['warnings']) and any(r['kind']=='GAP' for r in overflow['records'])
    assert any('file full' in w for w in decoder.decode((work/'full.bin').read_bytes())['warnings'])
    assert any('UART faults' in w for w in decoder.decode((work/'fault.bin').read_bytes())['warnings'])
    assert not decoder.decode((work/'io.bin').read_bytes())['clean_end']
    damaged=bytearray((work/'good.bin').read_bytes());damaged[512+78]^=1
    assert any('CRC mismatch' in w for w in decoder.decode(damaged)['warnings'])
    # The CLI writes raw content to a new local file; stdout contains summary only.
    summary=subprocess.check_output(['python3',str(ROOT/'tools/decode_serial_dump.py'),str(work/'good.bin'),'--tx',str(work/'tx.bin'),'--rx',str(work/'rx.bin')],text=True)
    assert (work/'tx.bin').read_bytes()==tx and (work/'rx.bin').read_bytes()==rx and 'TX ' not in summary
print('PASS: capture decoder preserves exact binary streams, exposes gaps/errors, verifies CRCs and exports without printing UART contents')
