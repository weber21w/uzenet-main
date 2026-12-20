"""Decode the user's NSV with its original Nestopia core, without game edits."""
import argparse,concurrent.futures,csv,hashlib,json,struct,subprocess,zlib
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
REV='1ead1bd'
def chunks(data):
    at=0
    while at<len(data):
        assert at+8<=len(data),'Truncated movie chunk'
        tag=data[at:at+4];size=struct.unpack_from('<I',data,at+4)[0]
        assert at+8+size<=len(data),'Truncated movie payload'
        yield tag,data[at+8:at+8+size];at+=8+size
def main():
    p=argparse.ArgumentParser();p.add_argument('movie',type=Path);p.add_argument('--core',type=Path,required=True);p.add_argument('--reuse-trace',action='store_true');p.add_argument('--ram-frames',type=int,default=0);p.add_argument('--ram-start',type=int,default=0);a=p.parse_args()
    movie=a.movie.resolve();core=a.core.resolve();out=O/('movie-'+movie.name);out.mkdir(exist_ok=True)
    b=movie.read_bytes();assert b[:4]==b'NSV\x1a' and struct.unpack_from('<I',b,4)[0]==len(b)-8
    rom=R/'assets/Contra (USA).nes';rb=rom.read_bytes();crc=zlib.crc32(rb[16:16+rb[4]*16384]);frames=0;keys=0
    for tag,v in chunks(b[8:]):
        if tag==b'CRC\0':assert struct.unpack('<I',v)[0]==crc,'Movie uses a different ROM'
        if tag==b'KEY\0':
            keys+=1
            for t,x in chunks(v):
                if t==b'LEN\0':frames+=struct.unpack('<I',x)[0]+1
    revision=subprocess.check_output(['git','-C',str(core),'rev-parse','HEAD'],text=True).strip();assert revision.startswith(REV),revision
    build=O/'movie-tools';build.mkdir(exist_ok=True)
    original=(core/'source/core/NstTrackerMovie.cpp').read_text()
    source=original.replace('namespace Nes\n','extern void contra_movie_peek(unsigned,unsigned);\nextern void contra_movie_block(unsigned,unsigned,unsigned,unsigned);\n\nnamespace Nes\n',1)
    source=source.replace('return buffers[address][pos];','contra_movie_peek(address,buffers[address][pos]);\n\t\t\t\treturn buffers[address][pos];',1)
    # Match the APU/DMC clock side effect of Machine::Peek_4016/4017. The
    # movie replacement otherwise bypasses it, changing controller DMA reads.
    source=source.replace('address &= 0x1;\n\t\t\tconst uint pos = buffers[address].pos++;','cpu.Update(address);\n\t\t\taddress &= 0x1;\n\t\t\tconst uint pos = buffers[address].pos++;',1)
    source=source.replace('NST_VERIFY( buffers[0].pos == buffers[0].Size() && buffers[1].pos == buffers[1].Size() );','contra_movie_block(buffers[0].pos,buffers[0].Size(),buffers[1].pos,buffers[1].Size());',1)
    assert source!=original and 'contra_movie_peek(address' in source
    patched=build/'NstTrackerMovie.cpp'
    if not patched.exists() or patched.read_text()!=source:patched.write_text(source)
    sources=sorted((core/'source/core').rglob('*.cpp'))+[R/'tools/nsv_reference.cpp']
    def compile_one(s):
        target=build/(hashlib.sha256(str(s).encode()).hexdigest()[:12]+'.o')
        actual=patched if s.name=='NstTrackerMovie.cpp' else s
        stamp=target.with_suffix('.sha256');digest=hashlib.sha256(actual.read_bytes()).hexdigest()
        if not target.exists() or not stamp.exists() or stamp.read_text()!=digest:
            subprocess.run(['g++','-std=c++11','-O2','-DNDEBUG','-DNST_PRAGMA_ONCE','-I'+str(core/'source'),'-I'+str(core/'source/core'),'-c',str(actual),'-o',str(target)],check=True)
            stamp.write_text(digest)
        return str(target)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:objects=list(pool.map(compile_one,sources))
    exe=build/'nsv-reference';subprocess.run(['g++',*objects,'-lz','-o',str(exe)],check=True)
    if not a.reuse_trace:
        args=[str(exe),str(rom),str(movie),str(out/'nes-trace.csv'),str(frames)]
        if a.ram_frames:args += [str(out/(f'nes-ram-{a.ram_start}.bin' if a.ram_start else 'nes-ram.bin')),str(a.ram_frames),str(a.ram_start)]
        with (out/'capture.log').open('w') as log:subprocess.run(args,stderr=log,check=True)
    assert f'frames={frames} ' in (out/'capture.log').read_text() and 'faults=0' in (out/'capture.log').read_text()
    rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader((out/'nes-trace.csv').open())];assert len(rows)==frames
    corrected=0
    for row in rows:
        for port in range(2):row.setdefault(f'serial_pad{port}',row[f'pad{port}'])
        if row['game']==5 and row['routine']==4 and not row['demo']:
            corrected+=any(row[f'serial_pad{port}']!=row[f'accepted{port}'] for port in range(2))
            for port in range(2):row[f'pad{port}']=row[f'accepted{port}']
    with (out/'nes-trace.csv').open('w',newline='') as trace:
        writer=csv.DictWriter(trace,fieldnames=list(rows[0]));writer.writeheader();writer.writerows(rows)
    segments=[];start=None
    for i,row in enumerate(rows+[{}]):
        active=row.get('game')==5 and row.get('level')==0 and not row.get('demo') and row.get('routine')==4
        if active and start is None:start=i
        if not active and start is not None:segments.append(dict(start=start,end=i,frames=i-start,players=rows[start]['players']+1));start=None
    for i,segment in enumerate(segments):
        spawn=next((j for j in range(segment['start'],segment['end']) if rows[j]['state0']==1 and rows[j]['x0']==48 and rows[j]['y0']==32),None)
        if spawn is None:
            segment['native_replay_supported']=False
            continue
        first=spawn+1;route=[[row['pad0'],row['pad1']] for row in rows[first:segment['end']]]
        name=f'jungle-{i}-inputs.json';(out/name).write_text(json.dumps(route)+'\n')
        segment.update(native_replay_supported=True,native_start_frame=first,native_input_frames=len(route),input_file=name)
        if segment['players']==2:(out/'two-player-route.json').write_text(json.dumps(route)+'\n')
    report=dict(passed=True,movie=str(movie.relative_to(R)),movie_sha256=hashlib.sha256(b).hexdigest(),frames=frames,key_blocks=keys,
        rom_crc32=f'{crc:08x}',rom_sha256=hashlib.sha256(rb).hexdigest(),nestopia_revision=revision,jungle_segments=segments,
        levels=sorted({row['level'] for row in rows if row['game']==5 and not row['demo']}),
        reference_core_patches=['Observe movie port reads and require exact consumption of every port buffer.','Preserve Machine controller-read CPU.Update side effect in the movie replacement port, including APU/DMC DMA timing.'],
        input_source='Game-accepted controller bytes at $f1/$f2 during gameplay; raw serial decode retained separately.',dma_or_partial_poll_frames_corrected=corrected,
        trace_sha256=hashlib.sha256((out/'nes-trace.csv').read_bytes()).hexdigest(),
        limitations=['NSV stores controller bus reads, not physical button states on unpolled frames; those frames retain the previous observed input.',
            'NES playback is a reference; the native port does not claim complete original-engine parity.'])
    (out/'capture.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
