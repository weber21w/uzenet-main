"""Validate and index the independent NES ending capture, not native completion."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[1]
d=ROOT/'build/tas/ending'
assert (d/'done.txt').read_text()=='complete'
events=[json.loads(s) for s in (d/'events.jsonl').read_text().splitlines()]
rows=[json.loads(s) for s in (d/'boss.jsonl').read_text().splitlines()]
ram=(d/'boss.ram').read_bytes()
assert len(ram)==len(rows)*2048 and rows
heads=[i for i in range(2,128) if ram[0x400+i]==0x1b]
assert len(heads)==3, heads
deaths=[]
for slot in heads:
 death=next((r['frame'] for i,r in enumerate(rows) if not ram[i*2048+0x400+slot]),None)
 assert death is not None, ('Head never died',slot)
 deaths.append(dict(slot=slot,initial_health=ram[0x580+slot],death_frame=death))
final=(d/'final.cpu').read_bytes()
assert final[0xa3]==99 and final[0xc2]==9 and all(final[0x400+s]==0 for s in heads)
report=dict(source='https://tasvideos.org/4699S',author='FatRatKnight',
 movie_sha256=hashlib.sha256((d.parent/'published.fm2').read_bytes()).hexdigest(),
 supplied_fcm_unchanged_sha256=hashlib.sha256((ROOT/'assets/foda-gauntlet.fcm').read_bytes()).hexdigest(),
 emulator='assets/fceux64.exe',emulator_sha256=hashlib.sha256((ROOT/'assets/fceux64.exe').read_bytes()).hexdigest(),
 rom_sha256=hashlib.sha256((ROOT/'assets/Gauntlet (USA).nes').read_bytes()).hexdigest(),
 level_100_first_frame=rows[0]['frame'],boss_updates=len(rows),heads=deaths,
 last_gameplay_frame=events[-1]['last_gameplay_frame'],final_mode=final[0xc2],
 original_ending_reached=True,ending_image='build/tas/ending/last.png',
 native_ending_implemented=False,native_full_tas_passed=False,playthrough_video_ready=False,
 note='Independent modern FCEUX reference. No game-state edits. The supplied FCM remains the early native comparison source; its full replay is not certified.')
(d/'report.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
