from pathlib import Path
import importlib.util,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('decoder',ROOT/'tools/decode_serial_dump.py');decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
def build(work,name,*flags):
    binary=work/name
    subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-fsanitize=address,undefined','-DUNTOOL_SERIAL_DUMP_TEST',*flags,'-I'+str(ROOT/'tests/fake'),'-I'+str(ROOT),str(ROOT/'tests/serial_dump_ring_test.c'),str(ROOT/'serial_dump.c'),str(ROOT/'platform_uart.c'),'-o',str(binary)],check=True)
    return str(binary)
with tempfile.TemporaryDirectory() as folder:
    work=Path(folder)
    full=build(work,'full');ring=build(work,'ring','-DSERIAL_DUMP_RING_ONLY=1')
    subprocess.run([ring,str(work),'start'],check=True)
    for binary,mode in ((full,'start'),(ring,'ring'),(full,'finish')):
        subprocess.run([binary,str(work),mode],check=True)
    log=decoder.decode((work/'disk.bin').read_bytes())
    assert log['clean_end'] and not log['warnings'],log['warnings']
    tx=b''.join(r['data'] for r in log['records'] if r['kind']=='TX');rx=b''.join(r['data'] for r in log['records'] if r['kind']=='RX')
    assert tx==b'A'*100+bytes((i*7)&255 for i in range(3000))+b'Z',len(tx)
    assert rx==bytes((i*3)&255 for i in range(1000))
    assert sum(1 for r in log['records'] if r['kind']=='HELPER')>=4
print('PASS: ring-only capture (ENROLL) records across handoffs without SD access; the next full build flushes every byte in order')
