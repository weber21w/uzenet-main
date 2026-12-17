#!/usr/bin/env python3
"""Replay the supplied BK2 with the original, unmodified BizHawk 1.10 Virtu DLL.

Download/extract the official release into tests/build/tas-replay first. Firmware
is selected by the movie's hashes from a local archive, not downloaded or shipped.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import zipfile

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'tests/build/tas-replay'
VIRTU_SHA256='3dfa7bbaf3e610d23dcd24be5f7fa2876c2e1d2bd9cd8a46cf13057622073288'
JSON_SHA256='c7f49752c86e2411e81f7935084a4a6ac8725a07524ad9058cf08a0a3efa601e'


def digest(path,algorithm='sha256'):
    return hashlib.new(algorithm,path.read_bytes()).hexdigest()


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bizhawk-directory',type=Path,default=BUILD/'BizHawk-1.10.0/dll')
    p.add_argument('--firmware-archive',type=Path,default=ROOT.parent/'BASICappleii/data/APPLE+II+ROMS.zip')
    p.add_argument('--movie',type=Path,default=ROOT/'reference/adelikat-oregontrail.bk2')
    p.add_argument('--output',type=Path,default=BUILD/'full')
    p.add_argument('--tail',type=int,default=180)
    p.add_argument('--prepared-runtime',action='store_true',help='reuse hash-checked local firmware and source-matched runner, without shared build writes')
    p.add_argument('--daily-trace',action='store_true',help='observe original daily BASIC line boundaries without adding emulated cycles')
    p.add_argument('--rng-trace',action='store_true',help='observe each original RND argument and five-byte state transition')
    p.add_argument('--raft-trace',action='store_true',help='observe original FLOAT tick boundaries')
    p.add_argument('--raft-work-trace',action='store_true',help='observe original per-PC instruction-cycle histograms inside FLOAT ticks')
    p.add_argument('--raft-resume-trace',action='store_true',help='capture accepted loss-dialog input through compaction and the next FLOAT body')
    p.add_argument('--raft-dialog-trace',action='store_true',help='observe the first original SPACE poll after collision-window construction')
    p.add_argument('--raft-progress-trace',action='store_true',help='capture original visible dialog drawing operations without guest patches')
    p.add_argument('--raft-landing-trace',action='store_true',help='observe900 final PUTP and the pre-disk33000 boundary')
    p.add_argument('--score-trace',action='store_true',help='observe END handoff and WIN scoring statements without guest patches')
    p.add_argument('--river-trace',action='store_true',help='observe complete RIVER/CROSS/death phases without guest patches')
    p.add_argument('--survival-trace',action='store_true',help='observe rest, medical follow-up and terminal death without guest patches')
    p.add_argument('--snow-trace',action='store_true',help='observe winter travel scans, nested delays and daily endpoints')
    p.add_argument('--hunt-trace',action='store_true',help='observe original language-card hunt initialization, ticks and RNG')
    p.add_argument('--no-publish',action='store_true',help='keep scenario evidence out of the canonical TAS result')
    args=p.parse_args();dll=args.bizhawk_directory.resolve();out=args.output.resolve()
    if args.survival_trace:args.daily_trace=True
    if args.snow_trace:args.daily_trace=True
    if args.raft_landing_trace:args.raft_trace=True
    if args.raft_work_trace:args.raft_trace=True
    if args.raft_progress_trace:args.raft_dialog_trace=True
    if args.raft_dialog_trace:args.raft_resume_trace=True
    if args.raft_resume_trace:args.raft_trace=True
    if args.tail<0:raise ValueError('tail must be nonnegative')
    for name,want in [('Virtu.dll',VIRTU_SHA256),('Newtonsoft.Json.dll',JSON_SHA256)]:
        if digest(dll/name)!=want:raise ValueError(f'{name}: not the verified original 1.10 release binary')
    with zipfile.ZipFile(args.movie) as z:
        header=dict(s.split(' ',1) for s in z.read('Header.txt').decode().splitlines() if ' ' in s)
        if header.get('emuVersion')!='Version 1.10.0' or header.get('Core')!='Virtu':raise ValueError('unsupported movie core/version')
        if header.get('Platform')!='AppleII':raise ValueError('unsupported movie platform')
        if any(n.lower().endswith(('core.bin','savestate.bin')) for n in z.namelist()):raise ValueError('savestate starts unsupported')
        if z.read('SyncSettings.json').strip():raise ValueError('unexpected sync settings')
        frames=sum(line.startswith('|') for line in z.read('Input Log.txt').decode().splitlines())
    disks=[ROOT/f'reference/disks/Oregon_Trail_Disk_{i}_of_2.dsk' for i in (1,2)]
    bundled=hashlib.sha1(b''.join(bytes.fromhex(digest(d,'sha1')) for d in disks)).hexdigest()
    if bundled.upper()!=header['SHA1'].upper():raise ValueError('movie and multi-disk game hash differ')
    BUILD.mkdir(parents=True,exist_ok=True);firmware={}
    with zipfile.ZipFile(args.firmware_archive) as z:
        for slot in ('AppleIIe','DiskII'):
            want=header['AppleII_Firmware_'+slot].lower()
            for entry in z.infolist():
                if entry.is_dir():continue
                raw=z.read(entry)
                if hashlib.sha1(raw).hexdigest()==want:
                    path=BUILD/(slot+'.rom')
                    if args.prepared_runtime:
                        if not path.is_file() or digest(path,'sha1')!=want:raise ValueError('prepared firmware differs: '+slot)
                    else:path.write_bytes(raw)
                    firmware[slot]={'path':str(path),'archive_member':entry.filename,'sha1':want};break
            else:raise ValueError(f'local archive lacks required {slot} firmware')
    # Offline project: no NuGet packages, modified cores or machine-wide install.
    env=dict(os.environ,DOTNET_CLI_HOME='/tmp/oregon-dotnet')
    adapter={name:digest(ROOT/'tools/tas_replay'/name)for name in ('Program.cs','tas_replay.csproj')}
    prepared=BUILD/'runner/source_identity.json'
    if args.prepared_runtime:
        if not prepared.is_file() or json.loads(prepared.read_text())!=adapter:raise ValueError('prepared runner source differs; build normally first')
    else:
        subprocess.run(['dotnet','build',str(ROOT/'tools/tas_replay/tas_replay.csproj'),
                        '-p:BizHawkDirectory='+str(dll),'-o',str(BUILD/'runner')],env=env,check=True)
        prepared.write_text(json.dumps(adapter,sort_keys=True)+'\n')
    assert digest(BUILD/'runner/Virtu.dll')==VIRTU_SHA256
    out.mkdir(parents=True,exist_ok=True)
    for name in ('snapshots.zip','frames.tsv','lowram.bin.gz'):(out/name).unlink(missing_ok=True)
    command=['dotnet',str(BUILD/'runner/tas_replay.dll'),firmware['AppleIIe']['path'],firmware['DiskII']['path'],
             *map(str,disks),str(args.movie.resolve()),str(out),str(frames),str(args.tail)]
    if args.daily_trace or args.rng_trace or args.raft_trace or args.hunt_trace or args.score_trace or args.river_trace:command.append(('daily' if args.daily_trace else '')+('rng' if args.rng_trace else '')+('raftwork' if args.raft_work_trace else 'raft' if args.raft_trace else '')+('raftresume' if args.raft_resume_trace else '')+('raftdialog' if args.raft_dialog_trace else '')+('raftprogress' if args.raft_progress_trace else '')+('raftlanding' if args.raft_landing_trace else '')+('hunt' if args.hunt_trace else '')+('score' if args.score_trace else '')+('river' if args.river_trace else '')+('survival' if args.survival_trace else '')+('snow' if args.snow_trace else ''))
    subprocess.run(command,env=env,check=True)
    report={'movie_sha256':digest(args.movie),'header':header,'movie_frames':frames,'tail_frames':args.tail,
            'core_dll_sha256':VIRTU_SHA256,'json_dll_sha256':JSON_SHA256,'core_modified':False,'daily_trace':args.daily_trace,'rng_trace':args.rng_trace,'raft_trace':args.raft_trace,'raft_work_trace':args.raft_work_trace,'raft_resume_trace':args.raft_resume_trace,'raft_dialog_trace':args.raft_dialog_trace,'raft_progress_trace':args.raft_progress_trace,'raft_landing_trace':args.raft_landing_trace,'hunt_trace':args.hunt_trace,'score_trace':args.score_trace,
            'adapter_source_sha256':adapter,
            'runtime':'original Virtu.dll in .NET 8; headless adapter mirrors 1.10 AppleII.cs initialization/frame/disk behavior',
            'game_bundled_sha1':bundled,'game_hash_verified':True,'firmware':firmware,
            'disk_sha1':[digest(d,'sha1') for d in disks],
            'capture_directory':str(out.relative_to(ROOT)) if out.is_relative_to(ROOT) else str(out),
            'river_trace':args.river_trace,
            'survival_trace':args.survival_trace,
            'snow_trace':args.snow_trace,
            'capture_files':{name:digest(out/name) for name in ('frames.tsv','lowram.bin.gz','snapshots.zip','rng.tsv','hunt.tsv','raft.tsv','raft_detail.tsv','raft_resume.tsv','raft_landing.tsv','score.tsv','river.tsv','survival.tsv','snow.tsv','hunt_audio.json')},
            'source':'https://github.com/TASEmulators/BizHawk/releases/tag/1.10.0',
            'hash_algorithm_source':'https://github.com/TASEmulators/BizHawk/blob/1.10.0/BizHawk.Client.Common/XmlGame.cs',
            'adapter_source':'https://github.com/TASEmulators/BizHawk/blob/1.10.0/BizHawk.Emulation.Cores/Computers/AppleII/AppleII.cs'}
    (out/'replay_manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    if not args.no_publish:
        result=ROOT/'tests/results/tas_accuracy';result.mkdir(parents=True,exist_ok=True)
        (result/'replay_manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Original core replay completed with verified game and firmware hashes')

if __name__=='__main__':main()
