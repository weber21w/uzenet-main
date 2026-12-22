"""Stage the already verified build 147 for the existing UzeNet ROM catalog."""
import hashlib, json, shutil, tarfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
n=ROOT/'default/native';out=n/'publish147';out.mkdir(exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
evidence=json.loads((n/'iteration277-verification.json').read_text())
assert evidence['build']==147 and evidence['ram_tiles']==62
assert sha(ROOT/'default/JOUST78.UZE')==evidence['rom_sha256']
archive=n/'iteration277-build147'
for rel,want in evidence['evidence_sha256'].items():assert sha(archive/rel)==want,rel
for p in (archive/'source').rglob('*'):
 if p.is_file():assert sha(p)==sha(ROOT/p.relative_to(archive/'source')),p
shutil.copy2(ROOT/'default/JOUST78.UZE',out/'JOUST78.UZE')
shutil.copy2(n/'iteration277-verification.json',out/'verification.json')
url='https://uzenet.us/downloads/joust-v1-development-build147/'
notes='''Joust v1 development, compatibility build 147. Both network players must update.
62 RAM tiles, increased from published build 142's 60. Removes obsolete native display state and packs wave flags and footstep indices; live timers retain their widths. Fixed SRAM is 1935 bytes; game state is 972 bytes. The required 176-byte stack reserve is intact, with 177 bytes available. Peak emulator stack use is 145 bytes, leaving 32 untouched.
Continued standalone AVR assembly development preserves original 7800 gameplay, textured scenery/title, simultaneous scores, two-player wave-20 attract play, late join/reentry, named waiting screen, BACK/QUIT and local input prediction. Normal games start on wave 1. The game is not yet entirely assembly; remaining C conversion continues. Program size is 61272 bytes with 168 application flash bytes free.
Video remains 160x184 at 60 Hz; simulation and composition run at 30 Hz. Copy ONLY JOUST78.UZE to the SD card using that filename. All asset/data payload, including sample audio and reserved score sectors, is embedded in this single padded file using packrom dependency= support. No separate runtime data files are required. BL5 and 128 KB SPI RAM enable sampled effects; synthesized sound works without BL5 or SPI RAM. Web hints remain spiram=2 and sd=fast.
Verified 9220 video-suite fields with zero sync, cadence, source-pixel or compositor failures. Both audio backends verify all 62 sprite tile slots. Paired networking matches 138 completed states over 178 steps per console, including late join, reentry, prediction and menus; zero UART errors. All 19 synthesized effects pass, including explicit no-SPI boots with and without BL5. Build 147 passes 1024 full-RAM background initializer comparisons, all 972 translator addresses, 66 rejected-address fixtures, 26704 join transfer cases and 384 full-state/carry AVR updates against build 146. Runtime tests use an explicit 16-byte stack guard. Physical hardware is untested.
Incoming chat still requires patches/firmware-dropin-chat.patch; no typing UI is added. Online scores remain unverified because CUEX lacks the score-service adapter. Current live authentication was not retested. This publication updates only the Joust ROM catalog and release files; no shared firmware/kernel, browser deployment or service restart.
Source, checksums and verification: '''+url+'\n'
(out/'release-notes.txt').write_text(notes)
meta=dict(room_rom_id='JOUST780',build=147,version='v1 development',title='Joust',description='Joust with 62 RAM tiles, original 7800 gameplay, textured graphics, two-player attract play, UzeNet late join and prediction, and sampled or synthesized sound, including no-SPI fallback.',release_notes=notes,file_name='JOUST78.UZE',sha256=evidence['rom_sha256'],file_size=187904,expected_previous_build=142,score_rollout='unverified; CUEX score-service adapter absent',chat_rollout='requires firmware-dropin-chat.patch; shared firmware unchanged')
(out/'release.json').write_text(json.dumps(meta,indent=2)+'\n')
(out/'index.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Joust v1 development - build 147</title><main style="max-width:52rem;margin:3rem auto;padding:0 1rem;font:17px/1.6 system-ui"><h1>Joust v1 development</h1><p>Build 147 · 160×184 · 60 Hz video · 62 RAM tiles</p><p><a href="JOUST78.UZE">Download JOUST78.UZE</a> — copy only this single file to your SD card. All asset/data payload is embedded, including sample audio and reserved score sectors.</p><p>UzeNet late join/reentry, BACK/QUIT and local input prediction. Both online players must update to matching builds. Two-player wave-20 attract play demonstrates the sprites.</p><p>BL5 and 128 KB SPI RAM support sampled effects; synthesized sound works without either. Assembly conversion continues; remaining C is still present. Incoming chat requires the firmware patch described in the release notes. Online scores remain unverified.</p><p>Verified in CUEX: all 62 tiles, 9,220 video fields, paired networking, no-SPI sound and a 145-byte peak stack with 32 bytes untouched. The 176-byte stack reserve is preserved. Physical hardware is untested.</p><ul><li><a href="source.tar.gz">Corresponding source</a></li><li><a href="verification.json">Verification</a></li><li><a href="release.json">Release metadata</a></li><li><a href="release-notes.txt">Release notes</a></li><li><a href="SHA256SUMS.txt">Checksums</a></li></ul><p><a href="/try/">Play in the browser</a> · <a href="/">UzeNet</a></p></main></html>\n''')
# Use the previous public bundle's vetted asset inventory, with current bytes,
# plus all current source/test/reference files. Never bundle identities/configs.
with tarfile.open(n/'publish142/source.tar.gz') as t:
 paths={ROOT/Path(m.name).relative_to('Joust') for m in t if m.isfile()}
for folder in ('tools','tests','docs','include','src','kernel','uzebox','firmware-client'):
 paths|={p for p in (ROOT/folder).rglob('*') if p.is_file() and p.suffix in ('.py','.c','.h','.S','.s','.inc','.txt','.md','.json','.patch') and '__pycache__' not in p.parts}
paths|={ROOT/'default/Makefile',ROOT/'AGENTS.md',ROOT/'HANDOFF.md',ROOT/'README.md'}
paths={p for p in paths if p.is_file() and p.suffix.lower() not in ('.pem','.key','.crt','.zip','.p12','.pfx','.cfg','.env')}
assert not any(p.suffix.lower() in ('.pem','.key','.crt','.zip','.p12','.pfx','.cfg','.env') for p in paths)
with tarfile.open(out/'source.tar.gz','w:gz') as t:
 for path in sorted(paths):t.add(path,arcname=str(Path('Joust')/path.relative_to(ROOT)),recursive=False)
with tarfile.open(out/'source.tar.gz') as t:
 members={m.name:m for m in t}
 for path in paths:
  name=str(Path('Joust')/path.relative_to(ROOT));assert t.extractfile(members[name]).read()==path.read_bytes()
names=('JOUST78.UZE','source.tar.gz','verification.json','release.json','release-notes.txt','index.html')
(out/'SHA256SUMS.txt').write_text(''.join(sha(out/name)+'  '+name+'\n' for name in names))
source=(n/'publish142/publish_remote.py').read_text().replace('142','147').replace('==106','==142').replace('previous_build=106','previous_build=142')
(out/'publish_remote.py').write_text(source)
print(json.dumps(dict(build=147,rom_sha256=evidence['rom_sha256'],source_files=len(paths),source_bytes=(out/'source.tar.gz').stat().st_size,release_url=url)))
