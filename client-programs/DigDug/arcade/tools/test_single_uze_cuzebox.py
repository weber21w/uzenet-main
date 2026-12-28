#!/usr/bin/env python3
"""Boot/play a copy distributed as one UZE, with no adjacent ELF/bin/SD files."""
import hashlib,json,shutil,tempfile
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf';uze=elf.with_suffix('.uze')
with tempfile.TemporaryDirectory(prefix='digdug-single-uze-') as tmp:
 rom=Path(tmp)/'DIGDUG.uze';shutil.copyfile(uze,rom);assert list(Path(tmp).iterdir())==[rom]
 # ELF is read by this Python debugger only; it is not copied or supplied
 # to the emulator. Launch supplies the UZE as its only game resource.
 with launch(root/'../../../cuzebox-ex/cuzebox',rom,elf) as s:
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(16)
  assert s.memory('arcade_game_state',54)[7]==1 and s.memory('arcade_spiram_ready')==[1] and s.memory('arcade_spiram_banks')==[2]
  s.frames(600);assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
  assert list(Path(tmp).iterdir())==[rom]
  data=rom.read_bytes();assert len(data)==62688 and int.from_bytes(data[0x195:0x199],'little')==736
  report=dict(passed=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),uze_sha256=hashlib.sha256(data).hexdigest(),uze_bytes=len(data),padding_target_bytes=61952,dependency_bytes=736,adjacent_files=['DIGDUG.uze'],no_external_game_data=True,soak_fields=600,producer_overruns=0,sound_underruns=0,scope='Only UZE copied to clean game directory and supplied to official emulator. ELF read by test harness for raw-address probes; emulator receives no ELF or separate data files.',**s.stack_usage())
 (elf.parent/'cuex-single-uze.json').write_text(json.dumps(report,indent=2)+'\n')
print('Single UZE: PASS (clean-directory boot, round1 and600 fields; padded ROM +736-byte dependency; no adjacent runtime files)')
