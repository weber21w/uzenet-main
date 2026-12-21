"""Provisional room-entry checkpoints; never restore CPU stacks or pointers.

The firmware's explicit UART field table supplies relocatable simulation fields.
Restore only after loading the same room normally, at its first MonstersTick.
Changing field semantics requires bumping FORMAT, even if sizes stay unchanged.
"""
import hashlib
import json
import struct
import shutil
import subprocess
from pathlib import Path

FORMAT = 2
NM = Path(shutil.which('avr-nm') or 'C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-nm.exe')

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def assets(firmware):
    return {p.name: digest(p) for p in sorted(firmware.glob('*.DAT'))}

def fields(api, firmware):
    symbols = {}
    addresses = {}
    for line in subprocess.check_output([str(NM), '-S', str(firmware/'Gauntlet.elf')], text=True).splitlines():
        parts = line.split()
        if len(parts) == 4:
            address, size = int(parts[0],16), int(parts[1],16)
            symbols[parts[3]] = (address, size)
            if parts[2] in 'bBdD':
                addresses[address & 4095] = (parts[3], size)
    address, size = symbols['state_fields']
    table = api.memory('FLASH', address, size)
    result = []
    for (entry,) in struct.iter_unpack('<H', table):
        address = ((entry & 4095) + 256) & 4095
        size = (entry >> 12) + 1
        if size == 16:
            size = symbols['other'][1]
        name, actual_size = addresses[address]
        assert actual_size == size, ('checkpoint field size', name, size, actual_size)
        result.append((name, address, size))
    return result

def put(api, region, address, data):
    commands=[f'WRITE_MEM {region} {address+offset} ' + ' '.join(map(str,data[offset:offset+128]))
              for offset in range(0,len(data),128)]
    if region=='SRAM':
        # Api.command handles the debugger's 4 KiB SRAM address wrap.
        for command in commands:api.command(command)
        return
    for offset in range(0,len(commands),8):
        api.commands(commands[offset:offset+8])

def save(api, firmware, directory, update, level, reference_hash, schema, asset_hashes, parent=None):
    directory.mkdir(parents=True, exist_ok=True)
    path = directory/f'room-{update:05d}.json'
    spi = api.memory('SPIRAM',0,131072)
    record = dict(format=FORMAT, boundary='room-entry/MonstersTick', next_tick=update,
                  level=level, firmware_sha256=digest(firmware/'GAUNT128.UZE'),
                  reference_sha256=reference_hash, assets=asset_hashes,
                  provisional=True, parent=parent,
                  fields=[dict(name=n, size=z, value=api.memory('SRAM',a,z).hex()) for n,a,z in schema],
                  spi_sha256=hashlib.sha256(spi).hexdigest())
    path.with_suffix('.spi').write_bytes(spi)
    path.write_text(json.dumps(record,indent=2)+'\n')
    return path

def validate(path, firmware, reference_hash, allow_migration=False):
    record = json.loads(path.read_text())
    assert record['format']==FORMAT and record['boundary']=='room-entry/MonstersTick'
    assert record['reference_sha256']==reference_hash, 'Checkpoint reference changed'
    player_count=next(f for f in record['fields'] if f['name']=='player_count')
    assert bytes.fromhex(player_count['value'])==b'\x01', 'Checkpoint replay currently covers single-player TAS only'
    assert record['assets']==assets(firmware), 'Checkpoint SD assets changed'
    assert allow_migration or record['firmware_sha256']==digest(firmware/'GAUNT128.UZE'), \
        'Different firmware: explicitly allow provisional checkpoint migration'
    spi = path.with_suffix('.spi').read_bytes()
    assert len(spi)==131072 and hashlib.sha256(spi).hexdigest()==record['spi_sha256']
    return record, spi

def restore(api, record, spi, schema):
    expected=[(n,z) for n,a,z in schema]
    assert [(f['name'],f['size']) for f in record['fields']]==expected, 'Checkpoint field schema changed'
    for f in record['fields']:
        assert len(bytes.fromhex(f['value']))==f['size']
    put(api,'SPIRAM',0,spi)
    for (_,address,_), field in zip(schema,record['fields']):
        put(api,'SRAM',address,bytes.fromhex(field['value']))
    assert api.memory('SPIRAM',0,131072)==spi
    for (name,address,size), field in zip(schema,record['fields']):
        assert api.memory('SRAM',address,size).hex()==field['value'], name
