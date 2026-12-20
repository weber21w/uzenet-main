"""Stage a single-UZE release only after matching gameplay/timing evidence."""
import argparse,hashlib,json,shutil,struct,tarfile,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/port'

def main():
 p=argparse.ArgumentParser();p.add_argument('--source-tree',type=Path,required=True);args=p.parse_args()
 uze=(ROOT/'default/OPWOLF.UZE').read_bytes();digest=hashlib.sha256(uze).hexdigest()
 meta=json.loads((ROOT/'official-rom.json').read_text());build=json.loads((OUT/'build.json').read_text())
 assert build['uze_sha256']==digest and build['package_verified']
 size=struct.unpack_from('<I',uze,8)[0];program=uze[512:512+size]
 assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)&0xffffffff
 assert uze[512+size:61952]==b'\xff'*(61440-size)
 assert uze[61952:]==(OUT/'WOLF.DAT').read_bytes()
 assert b'UZROMID1'+meta['room_rom_id'].encode()+struct.pack('<I',meta['build']) in program
 reports={}
 names=['checks','hybrid-video-checks','raster-checks','cursor-checks','assembly-input-checks',
        'campaign-sprite-checks','campaign-avr-checks','network-checks','endurance-checks','mouse-performance','audio-checks','audio-timing-checks','audio-synthesis-checks','audio-combat-checks','death-debug-checks','warning-reference-checks','presentation-checks','pause-continue-checks','controls-checks']
 for name in names:
  report=json.loads((OUT/(name+'.json')).read_text())
  assert report['uze_sha256']==digest and report['status']=='passed',name
  reports[name+'.json']=report
 timing=json.loads((OUT/'campaign-performance.json').read_text())
 assert timing['uze_sha256']==digest and timing['target_met'] and len(timing['windows'])==12
 reports['campaign-performance.json']=timing
 for name in ('campaign-performance.json','endurance-checks.json','mouse-performance.json'):
  for window in reports[name]['windows']:
   assert window['constant_30_met'] and window['late_pictures']==0,(name,window)
   assert window['fields']==window['source_ticks']==2*window['world_updates_30_hz']
   assert window['audio_frames_60_hz']==window['fields'] and window['audio_underruns']==0
 assert len(reports['endurance-checks.json']['windows'])==12
 assert all(w['active_combat_fields']==1800 for w in reports['endurance-checks.json']['windows'])
 assert {w['physical_mouse_ports'] for w in reports['mouse-performance.json']['windows']}=={1,2,3}
 assert len(reports['campaign-sprite-checks.json']['cases'])==30
 assert len(reports['campaign-avr-checks.json']['cases'])==12
 assert all(c['input_samples']>=400 for c in reports['campaign-avr-checks.json']['cases'])
 presentation=reports['presentation-checks.json']
 assert len(presentation['mission_transitions'])==5 and len(presentation['rescue_outcomes'])==6
 assert set(presentation['intro_visible_picture_intervals_fields'])=={'2'} and not presentation['intro_playback_SD_reads']
 assert presentation['coop_briefing_join'] and presentation['failed_camp_ends_game']
 assert presentation['full_health_on_all_mission_transitions']
 assert reports['controls-checks.json']['original_default_unchanged'] and reports['controls-checks.json']['fractional_mouse_motion_preserved']
 network=reports['network-checks.json']
 assert network['confirmed_pause_freezes_pending_state_and_other_seat_resumes']
 assert network['title_online_selection_and_speed_metadata'] and network['full_health_on_campaign_transitions']
 assert reports['pause-continue-checks.json']['statistics_match_sms']
 assert network['confirmed_retry_presentation'] and network['confirmed_ending_and_replay_presentation']
 assert reports['audio-checks.json']['cue_count']==35 and reports['audio-checks.json']['actual_avr_decoder_frames']>=5000
 assert reports['audio-checks.json']['title_underruns']==0
 assert reports['audio-timing-checks.json']['hsync_total_cycles']==208 and reports['audio-timing-checks.json']['eq_total_cycles']==66
 assert reports['audio-synthesis-checks.json']['mixed_sample_and_phase_cases']==48
 assert network['completed_gameplay_states_compared']>=500 and len(network['campaign_transitions'])==5
 assert network['online_visible_cadence']['picture_intervals_fields']==2 and network['uart_faults']==[0,0]
 cadence=json.loads((OUT/'frame-intervals/3-3/intervals.json').read_text())
 assert cadence['uze_sha256']==digest and cadence['status']=='passed' and cadence['fields']>=1200
 assert set(cadence['interval_histogram_fields'])=={'2'} and cadence['late_pictures']==0
 assert cadence['pictures']>=cadence['fields']//2-1
 reports['frame-intervals.json']=cadence
 mouse_cadence=json.loads((OUT/'frame-intervals/3-3-mouse2/intervals.json').read_text())
 assert mouse_cadence['uze_sha256']==digest and mouse_cadence['status']=='passed' and mouse_cadence['fields']>=1200
 assert mouse_cadence['physical_mouse_ports']==2 and set(mouse_cadence['interval_histogram_fields'])=={'2'}
 assert mouse_cadence['late_pictures']==0 and mouse_cadence['pictures']>=mouse_cadence['fields']//2-1
 reports['frame-intervals-p2-mouse.json']=mouse_cadence
 for item in json.loads((ROOT/'src/asm/reference_import.json').read_text())['imported_controls']:
  assert hashlib.sha256((ROOT/item['reference']).read_bytes()).hexdigest()==item['reference_sha256']
 assert (args.source_tree/'default/OPWOLF.UZE').read_bytes()==uze,'Clean source build differs'
 release=ROOT/'build/release'/('opwolf-'+str(meta['build']));release.mkdir(parents=True,exist_ok=True)
 verify=args.source_tree/'verification';verify.mkdir(exist_ok=True)
 for name,data in reports.items():
  text=json.dumps(data,indent=2)+'\n';(verify/name).write_text(text)
  (release/'verification').mkdir(exist_ok=True);(release/'verification'/name).write_text(text)
 summary={'status':'passed','official_rom':meta,'uze_sha256':digest,'uze_bytes':len(uze),
  'constant_30_measured':True,'simulation_hz':30,'aim_and_cursor_hz':60,'source_build_byte_identical':True,
  'normal_combat_windows':12,'endurance_windows':12,'physical_mouse_windows':3,
  'endurance_refills_are_test_fixtures':True,'hardware_tested':False,
  'program_bytes':build['flash_bytes'],'static_sram_bytes':build['static_sram_bytes'],
  'presentation':'SMS intro, six mission maps/briefings, clear portraits, four endings, score tally, continue, statistics and Game Over',
  'pause_and_limited_continues':True,
  'full_health_on_mission_start':True,'independent_aim_speeds':6,'default_aim_speed_unchanged':True,
  'audio':'NES-derived cues using Contra DDS synthesis','audio_cues':build['audio']['cue_count'],
  'checks':list(reports)}
 (release/'verification.json').write_text(json.dumps(summary,indent=2)+'\n')
 (verify/'release.json').write_text(json.dumps(summary,indent=2)+'\n')
 for name in ('README.txt','official-rom.json'):
  shutil.copy2(ROOT/name,release/name);shutil.copy2(ROOT/name,args.source_tree/name)
 shutil.copy2(ROOT/'default/OPWOLF.UZE',release/'OPWOLF.UZE')
 shutil.copy2(OUT/'emulator/combat.png',release/'gameplay.png')
 from PIL import Image,ImageDraw
 names=('intro','briefing','post-0','ending-4');sheet=Image.new('RGB',(768,486))
 for i,name in enumerate(names):
  image=Image.open(OUT/'presentation-check'/(name+'.png')).convert('RGB')
  # Fixed capture viewport: 167 raster lines, five host pixels per line.
  image=image.crop((5,145,1413,980)).resize((384,228),Image.Resampling.NEAREST)
  sheet.paste(image,((i%2)*384,(i//2)*243+15))
  ImageDraw.Draw(sheet).text(((i%2)*384,(i//2)*243),name,fill='white')
 sheet.save(release/'presentation.png')
 (release/'index.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Operation Wolf - UzeNet</title><style>body{max-width:900px;margin:3em auto;padding:0 1em;background:#10171d;color:#eee;font:17px/1.5 system-ui}a{color:#70d7e0}img{max-width:100%;height:auto}code{overflow-wrap:anywhere}</style>
<h1>Operation Wolf</h1><p>Uzebox &middot; v'''+meta['version']+''' &middot; Build '''+str(meta['build'])+'''</p>
<p>Six missions with solo play, local co-op and Uzenet co-op. Either player can use a joypad or mouse, with separate health and ammunition.</p>
<p><a href="OPWOLF.UZE" download>Download OPWOLF.UZE</a> &middot; <a href="README.txt">Controls and release notes</a> &middot; <a href="source.tar.gz">Source and verification</a></p>
<p>Copy only <code>OPWOLF.UZE</code> to the SD card root and keep its filename. All runtime assets are embedded. The 128 KiB SPI RAM expansion is required.</p>
<p>30 fps is verified in the included AVR-emulator combat, endurance and mouse tests, with 60 Hz aiming, cursors and NES-derived audio using Contra&rsquo;s mixer. Both players begin each mission with full life. Select during play cycles your aim speed; A2 keeps the original default, A1 is slower. Title Start/fire chooses local play, with Start/fire joining the other player; title Select chooses Uzenet. Start+Select enters/leaves online play. Online waiting/error screens, pause, normal-mission continue limits, combat statistics and Game Over are included. X refills life or bypasses presentation; Y advances the stage for testing. Physical hardware, original SMS options and the random surprise-attack interlude remain unverified or unported; see the release notes.</p>
<img src="presentation.png" alt="Original SMS intro, briefing, stage-clear portrait and ending running on the native port">
<img src="gameplay.png" alt="Operation Wolf co-op gameplay with resource icons">
<p>SHA-256: <code>'''+digest+'''</code></p><p><a href="verification.json">Verification summary</a> &middot; <a href="SHA256SUMS.txt">Checksums</a> &middot; <a href="https://github.com/weber21w/uzenet-main/tree/main/client-programs/OperationWolf">GitHub source</a> &middot; <a href="/roms.html">All downloads</a></p></html>''')
 with tarfile.open(release/'source.tar.gz','w:gz') as archive:
  for path in sorted(args.source_tree.rglob('*')):
   rel=path.relative_to(args.source_tree)
   if path.is_symlink() or any(x in ('build','__pycache__','.git') for x in rel.parts) or path.suffix.lower() in ('.sms','.nes','.pyc'):continue
   if path.is_file():archive.add(path,arcname=str(Path('OperationWolf')/rel),recursive=False)
 checksums=[]
 for path in sorted(release.rglob('*')):
  if path.is_file() and path.name!='SHA256SUMS.txt':checksums.append(hashlib.sha256(path.read_bytes()).hexdigest()+'  '+str(path.relative_to(release)))
 (release/'SHA256SUMS.txt').write_text('\n'.join(checksums)+'\n')
 print(json.dumps({'release_dir':str(release),'sha256':digest,'checks':len(reports)},indent=2))
if __name__=='__main__':main()
