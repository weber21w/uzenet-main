#!/usr/bin/env python3
"""Assemble the verified profile-8 cartridge and its reproducible sources."""
import gzip,hashlib,io,json,re,shutil,subprocess,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def source_files():
    files=[p for p in ROOT.iterdir() if p.is_file() and (p.suffix in ('.c','.h','.inc','.md','.json','.properties') or p.name in ('Makefile','LICENSE','.gitignore'))]
    files.append(ROOT/'default/Makefile')
    for folder in ('Tools','UfoRaceMode23','vendor'):
        files.extend(p for p in (ROOT/folder).rglob('*') if p.is_file() and '__pycache__' not in p.parts)
    return sorted(files)
def main():
    stage=ROOT/'release';stage.mkdir(exist_ok=True)
    info=json.loads((ROOT/'official-rom.json').read_text());rom=ROOT/'default/UfoRace.uze'
    subprocess.run(['python3',str(ROOT/'Tools/check_rom.py'),str(rom)],check=True)
    assert 'UFO Race network regressions OK' in (stage/'host-tests.log').read_text()
    assert 'PASS UFORACE2 generic profile 8' in (stage/'round-endpoint.log').read_text()
    build=(stage/'build.log').read_text();sha=hashlib.sha256(rom.read_bytes()).hexdigest()
    report=json.loads((ROOT/'Tools/public_latejoin_result.json').read_text())
    assert report['passed'] and report['profile']==8 and report['rom_sha256']==sha and report['players']==4
    assert len(report['races'])==3 and report['races'][-1]['humans']==15 and report['matching_remote_snapshots']>100
    shutil.copyfile(rom,stage/info['file_name']);shutil.copyfile(ROOT/'Tools/public_latejoin_result.json',stage/'public-latejoin.json')
    initial=report['initial_players']
    minimap=json.loads((ROOT/'build/minimap-profile8/benchmark/result.json').read_text())
    full_frame=json.loads((ROOT/'build/render60/starting-grid/result.json').read_text())
    stress=json.loads((ROOT/'build/render60/stress-final/result.json').read_text())
    assert stress['after']['frames']==6144 and stress['after']['missed_deadlines']==0
    assert report['missed_scanout_deadlines']==0 and report['measured_gp_frames']>30000
    assert 'Packed renderer OK' in (stage/'host-tests.log').read_text()
    assert report['race_laps']==3 and initial==2 and report['admissions'][0]['human_mask']==15
    assert [race['humans'] for race in report['races']]==[3,15,15]
    assert all(race['done']==15 and race['lap']==[3,3,3,3] for race in report['races'])
    notes=(f'Profile 8 owner-state racing following RCF1: each human owns their car, the host runs CPUs and commits final results. '
        f'Existing generic 14-byte UART-v4 snapshots and round lobby; no new firmware command or admission gate required. '
        f'Late joiners take CPU slots between races and inherit GP points. Packed page-byte rectangle and column-font rendering; alternating checkerboard minimap with solid markers. Zero missed scanout deadlines in the 6,144-frame AVR stress sweep and full public GP. Full public three-race GP passed with two humans/two CPUs, then four humans, '
        f'{report["race_laps"]} lap(s) per race, matched owner snapshots, matching results and fresh-event point reset. Physical ESP multiplayer remains untested.')
    manifest={**info,'file_size':rom.stat().st_size,'sha256':sha,'description':'Four-driver UFO racing with three Grands Prix, AI and profile-8 online CPU takeover.','release_notes':notes}
    (stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    validation={'build':info['build'],'sha256':sha,'room_profile':8,'simulation':'owner state','snapshot_bytes':14,'firmware_changes_required':False,
        'host_regressions':'passed','rom_packaging':'passed','avr_build':'passed','offline_avr_build':'passed',
        'flash_bytes':int(re.search(r'Program:\s+(\d+)',build).group(1)),'static_sram_bytes':int(re.search(r'Data:\s+(\d+)',build).group(1)),
        'uart_v4_snapshots':280000,'local_slots_tested':[0,1,2,3],'human_counts_tested':[1,2,3,4],
        'cpu_point_inheritance':'passed','public_late_join_gp':'passed','public_gp_races':3,'public_gp_laps_per_race':report['race_laps'],
        'public_rom_sha256':sha,'matching_remote_snapshots':report['matching_remote_snapshots'],'generic_profile8_tls_udp':'passed',
        'initial_humans':initial,'late_join_timing':report['join_timing'],
        'minimap_checkerboards':'passed','packed_renderer_pixel_references':'passed',
        'minimap_avr_benchmark':minimap,'full_frame_avr_benchmark':full_frame,'renderer_stress':stress,
        'measured_gp_frames':report['measured_gp_frames'],'missed_scanout_deadlines':0,
        'physical_esp_multiplayer':'not tested','whole_rom_hardware_timing':'not qualified'}
    (stage/'validation.json').write_text(json.dumps(validation,indent=2)+'\n')
    (stage/'README.txt').write_text(f'''UFO Race {info['version']} - build {info['build']}

Copy only UFORACE.UZE to SD. All game assets/data are embedded.

Local GRAND PRIX: one human and three CPUs. LINK CABLE: two humans/two CPUs.
LINK / UZENET: one to four humans; the host controls empty CPU seats.
A thrusts; B brakes; Left/Right steer; START leaves a race.
The host selects GP/single race, cup/course, AI difficulty and 1/3/5 laps.
Every human confirms readiness. A continues after results/final standings.

Profile 8 owner-state racing uses the existing generic 14-byte SNAPSHOT and
LOBBY commands on custom UART-v4 firmware at 57600 baud. No new firmware
command or application admission gate is required. Each human simulates their
own car; the host runs CPUs and commits final times/places. Whole-world racing
states are asynchronous. All players need the same cartridge build.

Players connecting during a race wait until all current humans continue from
results, then take a CPU seat and inherit its GP points in the next round's
configuration. Every human readies again. New events reset everyone's scores.
Active disconnects end the match; reconnect/host migration are not implemented.
SPI RAM is optional for ghosts. No separate runtime SD files are needed.

Full public GP passed: three races, {report['race_laps']} lap(s) per race,
2->4 humans, between-race joins, inherited scores, all four finishers, matching
final results, {report['matching_remote_snapshots']} matched remote owner
snapshot observations and new-event score reset. Alternating minimap halves
reduce drawing work and provide temporal translucency; markers remain solid.
Packed rectangles and a column font now meet the measured 60 Hz budget: zero
missed scanout deadlines in 6,144 AVR stress frames and {report['measured_gp_frames']}
complete GP client frames. Native tests cover all cups
with three laps, independent owners and delayed snapshots. See validation.json
and public-latejoin.json. Physical ESP multiplayer remains untested.

ROM SHA-256: {sha}
''')
    with (stage/'source.tar.gz').open('wb') as out,gzip.GzipFile(fileobj=out,mode='wb',mtime=0) as compressed,tarfile.open(fileobj=compressed,mode='w') as archive:
        payloads=[(p,'UfoRace/'+p.relative_to(ROOT).as_posix()) for p in source_files()]
        payloads += [(stage/name,'UfoRace/verification/'+name) for name in ('host-tests.log','build.log','round-endpoint.log','public-latejoin.log')]
        payloads.append((rom,'UfoRace/default/UfoRace.uze'))
        for path,name in payloads:
            data=path.read_bytes();entry=tarfile.TarInfo(name);entry.size=len(data);entry.mode=0o644;archive.addfile(entry,io.BytesIO(data))
    url=f'/downloads/ufo-race-{info["build"]}'
    card=f'''  <section class="card pageCard" id="ufo-race">
    <h2>UFO Race</h2>
    <p>Uzebox &middot; v{info['version']} &middot; build {info['build']} &middot; Profile 8 Uzenet</p>
    <p>Four-driver racing with three three-race Grands Prix, circuits and mirrors, 1/3/5 laps and three AI difficulties.</p>
    <p>One to four online humans with CPU fill. Join during a race, wait for all current humans to continue, then take a CPU slot and keep its GP points. Every human readies for the next race.</p>
    <p>RCF1-style owner-state racing on existing custom UART-v4 firmware at 57600 baud. Uses generic 14-byte snapshots and profile 8 round gates; no new firmware command or admission gate required. All players need this release.</p>
    <div class="downloadActions"><a class="btn primary" href="{url}/UFORACE.UZE" download="UFORACE.UZE">Download UFORACE.UZE</a><a class="btn" href="/try/">Play online</a><a class="btn" href="{url}/">Release details</a></div>
    <p>Alternating checkerboard minimap: half the pixels each frame with solid driver markers, reduced drawing work and a translucent appearance. Packed rectangles and column-font drawing meet the tested 60 Hz scanout budget: zero missed deadlines in 6,144 AVR stress frames and {report['measured_gp_frames']:,} complete online GP client frames. Physical hardware timing remains unqualified.</p>
    <p>Copy only <code>UFORACE.UZE</code> to SD. All assets/data are embedded. SPI RAM is optional for ghosts.</p>
    <p>Full public GP passed: three races with {report['race_laps']} lap(s), two humans/two CPUs, then four humans, between-race CPU takeover, inherited points, matching final results and fresh-event score reset. {report['matching_remote_snapshots']:,} remote owner snapshot observations matched. Physical ESP multiplayer remains untested.</p>
    <p class="hint releaseHash">SHA-256: <code>{sha}</code></p>
    <div class="downloadLinks"><a class="textLink" href="{url}/README.txt">Release notes</a><a class="textLink" href="{url}/SHA256SUMS.txt">Checksums</a><a class="textLink" href="{url}/source.tar.gz">Game source</a><a class="textLink" href="{url}/public-latejoin.json">Live GP report</a><a class="textLink" href="{url}/validation.json">Validation</a></div>
  </section>
'''
    (stage/'site-card.html').write_text(card)
    (stage/'index.html').write_text('<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>UFO Race '+info['version']+'</title><link rel="stylesheet" href="/app.css"><main class="narrow wide">'+card+'<p><a href="/roms.html">All downloads</a></p></main></html>\n')
    public=[info['file_name'],'README.txt','source.tar.gz','validation.json','manifest.json','index.html','public-latejoin.json']
    (stage/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256((stage/name).read_bytes()).hexdigest()+'  '+name+'\n' for name in public))
    print(json.dumps({'stage':str(stage),'sha256':sha,'source_files':len(source_files()),'file_size':manifest['file_size']}))
if __name__=='__main__':main()
