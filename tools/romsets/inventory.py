"""Inventory a ROM ZIP without executing or extracting its contents."""
import argparse, csv, hashlib, json, re, struct, zipfile, zlib
from pathlib import Path, PurePosixPath

def inventory(archive, output):
    output.mkdir(parents=True, exist_ok=True)
    rows=[]; destinations=set()
    with zipfile.ZipFile(archive) as z:
        for item in sorted(z.infolist(),key=lambda x:x.filename.casefold()):
            if item.is_dir(): continue
            path=PurePosixPath(item.filename)
            if path.is_absolute() or '..' in path.parts or '\\' in item.filename: raise ValueError('unsafe archive path')
            name=path.name; ext=path.suffix.lower(); kind='rom' if ext=='.uze' else ('excluded' if ext in ('.hex','.bat','.txt') else 'asset')
            h=hashlib.sha256(); crc=0; header=b''; size=0
            with z.open(item) as f:
                while block:=f.read(1024*1024):
                    if not header: header=block[:512]
                    size+=len(block); h.update(block); crc=zlib.crc32(block,crc)
            flags=[]; program=dependency=None
            title=author=''
            if kind=='rom':
                if len(header)<512 or header[:6]!=b'UZEBOX': flags.append('invalid_uze_header')
                else:
                    program=int.from_bytes(header[8:12],'little');dependency=int.from_bytes(header[405:409],'little')
                    title=header[14:46].split(b'\0')[0].decode('latin1').strip()
                    author=header[46:78].split(b'\0')[0].decode('latin1').strip()
                    if not 0<program<=61440 or size<512+program: flags.append('invalid_program_size')
                    if dependency and size!=61952+dependency: flags.append('dependency_size_mismatch')
            proposed=name.upper()
            if kind!='excluded' and not re.fullmatch(r'[A-Z0-9_-]{1,8}\.[A-Z0-9_-]{1,3}',proposed):
                if kind=='rom':
                    proposed='R'+hashlib.sha256(name.casefold().encode()).hexdigest()[:7].upper()+'.UZE'
                    flags.append('assigned_short_filename')
                else: flags.append('needs_destination_review')
            if proposed in destinations: flags.append('destination_collision')
            destinations.add(proposed)
            xfer=max(size,61952) if kind=='rom' else size
            transfer_crc=crc
            if xfer>size: transfer_crc=zlib.crc32(b'\xff'*(xfer-size),crc)
            rows.append(dict(source_path=item.filename,kind=kind,title=title or path.stem,author=author,
                destination=proposed,id='R'+hashlib.sha256(name.casefold().encode()).hexdigest()[:7].upper(),build=1,
                size=size,transfer_size=xfer,sha256=h.hexdigest(),crc32=f'{crc:08x}',transfer_crc32=f'{transfer_crc:08x}',
                program_size=program,dependency_size=dependency,flags=flags,
                source_url='https://archive.org/details/uzebox-roms-23082026',
                license_status='not verified',dependency_links='not inferred'))
    groups={}
    for row in rows:groups.setdefault(row['sha256'],[]).append(row['source_path'])
    data=dict(format='UZENET-IMPORT-INVENTORY',version=1,archive=archive.name,
        archive_sha256=hashlib.sha256(archive.read_bytes()).hexdigest(),files=rows,
        duplicates=[v for v in groups.values() if len(v)>1])
    (output/'inventory.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    with (output/'inventory.csv').open('w',newline='',encoding='utf-8') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader()
        for row in rows:w.writerow({**row,'flags':'; '.join(row['flags'])})
    report=f'''# Archive import inventory

Archive: {archive.name}
SHA-256: {data['archive_sha256']}

{len(rows)} files; {sum(r['size'] for r in rows):,} unpacked bytes.
{sum(r['kind']=='rom' for r in rows)} ROMs; {sum(r['kind']=='asset' for r in rows)} companion files;
{sum(r['kind']=='excluded' for r in rows)} firmware/host/documentation files excluded from automatic installation.
{len(data['duplicates'])} groups of identical files.

Original bytes remain in the ZIP. Nothing has been uploaded or published.
ROM short-name aliases are deterministic; companion filenames are preserved.
Small ROM transfer representations are padded to 61,952 bytes with FF.
IDs/build=1 are proposed catalog metadata, not author release versions.
Dependency ownership and redistribution terms require review; no links or licenses are invented.
The archive changelog marks UzeSID as an emulator-only WIP build; its presence does not establish physical-console compatibility.

## Review items

'''
    report+='\n'.join(f"- {r['source_path']}: {', '.join(r['flags'])}" for r in rows if r['flags'])+'\n'
    (output/'INVENTORY.md').write_text(report,encoding='utf-8')
    print(f'Inventoried {len(rows)} files -> {output}')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('archive',type=Path);p.add_argument('output',type=Path)
    a=p.parse_args();inventory(a.archive,a.output)
