"""Regression checks for the truncated call and mismatched title artwork."""
import hashlib,json,wave
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());data=(O/'WALK.DAT').read_bytes()
with wave.open(str(R/'build/reference-timing/intro-source/title-announcement.wav'),'rb') as w:
 rate=w.getframerate();sound=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,w.getnchannels()).mean(axis=1)
duration=len(sound)/rate
speech=float(np.sqrt(np.mean(sound[4*rate:5*rate]**2)))
tail=float(np.sqrt(np.mean(sound[-rate//4:]**2)))
assert 5.98<duration<6.01 and speech>100 and tail<speech/1000
last=data[m['archive_fmv']+(m['fmv_frames']-1)*12800:][:10240]
title=data[m['title_offset']:m['title_offset']+25600]
visible=bytearray(b''.join(title[y*200+60:y*200+140] for y in (*range(6),*range(16,128))))
menu=data[m['ui_disk_offset']+8*1152:][:1152]
for y in range(24):visible[(86+y)*80+16:(86+y)*80+64]=menu[y*48:(y+1)*48]
assert last[:16]==title[:16] and last[544:9984]==visible
assert m['audio_music_sizes'][21]*2/15180>5.98
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),
 announcement_seconds=duration,speech_rms_after_old_cutoff=speech,tail_rms=tail,
 matching_title_pixels=160*118,matching_palette_entries=16)
(O/'title-media-checks.json').write_text(json.dumps(report,indent=2));print(report)
