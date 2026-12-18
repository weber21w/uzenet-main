"""Verify independent logs and preserve the measured limits without extrapolation."""
from pathlib import Path
import hashlib,json,shutil

root=Path(__file__).resolve().parent
first=root/'build/hardware-controller-million'
repeat=root/'build/hardware-boundary-repeat'
for folder in (first,repeat):
    uart=(folder/'raw.csv').read_bytes().splitlines()
    sd=(folder/'sd-results.csv').read_bytes().splitlines()
    assert uart[-1]==b'#RESTORED' and uart[:-1]==sd
    manifest=json.loads((folder/'deployment.json').read_text())
    assert manifest['passed_recovery'] and manifest['after']['build']==27

def rows(folder):
    return [[int(x) for x in line.split(',')] for line in (folder/'sd-results.csv').read_text().splitlines() if line and line[0]!='#']
a=rows(first);b=rows(repeat)
controller=[r for r in a if r[0]==1];boundary=[r for r in b if r[0]==1]
assert len(controller)==13 and len(boundary)==2
assert all(r[4]==1000000 and r[5]==(1000000 if r[1]<=17 else 0) and not any(r[6:9]) for r in controller+boundary)
assert boundary[0][1]==17 and boundary[0][11:14]==[193,193,80]
assert boundary[1][1]==18
assert all(next(r for r in data if r[0]==0)[6]==1 for data in (a,b))

artifacts=repeat/'artifacts';artifacts.mkdir(exist_ok=True)
for name in ('SPI_PROBE.elf','SPI_PROBE.lss','SPI_PROBE.map','SPI_PROBE.UZE','cycle-audit.json',
             'runner.c','main.c','probe.h','probes.S','probes.h','tables.c','generate.py','Makefile',
             'restore.h','platform_disk.c','gameinfo.properties'):
    shutil.copy2(root/name,artifacts/name)
metadata=dict(files={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in artifacts.iterdir() if f.is_file() and f.name!='manifest.json'},
    compiler='avr-gcc (GCC) 5.4.0',build='make -j1; python3 verify_cycles.py',
    flash_bytes=43192,static_sram_bytes=3113,linked_headroom_bytes=983,
    cold_boot_repetitions=0,board='unknown',ram_part='unknown',nominal_cpu_hz=28636363)
(artifacts/'manifest.json').write_text(json.dumps(metadata,indent=2)+'\n')
for folder in (first,repeat):
    manifest=json.loads((folder/'deployment.json').read_text())
    assert hashlib.sha256((folder/'artifacts/SPI_PROBE.UZE').read_bytes()).hexdigest()==manifest['rom_sha256']
results=dict(physical_controller_rows=controller,physical_repeat_rows=boundary,
    minimum_sampled_no_wcol_gap_cycles=18,cycle_origin='OUT instruction start to next OUT instruction start',
    physical_controller_trials=15000000,ram_verified=False,receive_threshold=None,cs_release_threshold=None,
    emulator_controller_minimum_no_wcol_gap_cycles=16,normal_TestRig27_restored=True,
    cold_boot_repetitions=0,logic_analyzer_capture=False,measured_cpu_frequency=None)
(root/'build/results.json').write_text(json.dumps(results,indent=2)+'\n')
(root/'RESULTS.txt').write_text('''SPI timing experiment — physical console, 2026-10-29

The physical controller needs 18 instruction-start cycles between the tested
OUT SPDR instructions to avoid WCOL in these isolated-pair experiments. The
experimental emulator accepts 16 cycles. This is direct evidence that its
transmit-acceptance model is too permissive for this physical setup.

Initial sweep, one million independent pairs at EACH gap:
  gaps 12,13,14,15,16,17: 1,000,000 WCOL / 1,000,000 trials each
  gaps 18,19,20,21,22,23,24: 0 WCOL / 1,000,000 trials each

Separate AVR program reload, boundary repeat:
  gap 17: 1,000,000 WCOL / 1,000,000; first SPSR C1, SPCR 50, trial 0
  gap 18: 0 WCOL / 1,000,000
Total: 15,000,000 physical controller trials. No master-mode losses or
reference transfer timeouts were recorded. Data/idle preambles varied.

Limits independently established:
  OUT-to-next-OUT acceptance: smallest sampled no-WCOL gap is 18 cycles.
  OUT-to-correct-receive-data: NOT ESTABLISHED.
  Final OUT-to-safe-CS-release: NOT ESTABLISHED.
No SRAM data correctness conclusion follows from a WCOL-only controller test.

The conservative SRAM reference failed before the full-array passes. Mode
readback was FF instead of 40. Independent conservative writes AA to address0
and 55 to address1 both read FF at every tested SCK divider: 2,4,8,16,32,64,128
(approximately 14.32 MHz down to 223.72 kHz at nominal CPU frequency).
Slower SCK did not restore RAM access. Its cause remains unresolved; this does
not establish a RAM chip fault. All RAM timing phases were skipped on hardware.
128 KiB remains configured capacity, not verified capacity on this console.

Hardware/configuration:
  MCU signature 1e9609 (ATmega644); nominal CPU 28,636,363 Hz, not measured.
  Board revision and RAM marking unknown.
  Interrupts disabled, no video; polling UART only between batches.
  SPI mode0, master, SPI2X, divider2; RAM CS PA4, SD CS PD6.
  Hardware SS PB4 high/output; DDRB B9. Normal SD initialization completed.
  No logic-analyzer capture or cold-boot repeats. Two program reloads were used.

Timing convention:
  Gaps count from the START of one OUT to the START of the next OUT. Relative
  to completion of the first OUT's register write, this is one cycle shorter.
  The generated CS probe separately counts SBI's two cycles. External pin
  transitions have not been measured. Do not translate the measured 18 into
  a game's named "17-cycle" schedule without auditing its instruction count.
  Existing game timing remains unchanged.

Validation and recovery:
  Both physical runs logged to UART/TCP and SD; records matched exactly.
  Both verified the normal TestRig27 SD image before restoring it, then
  returned to its build27 LAN API. ESP flash was not changed.
  Final ELF disassembly passed TX/RX/CS/32-byte-unrolled-stream cycle audits;
  no SEI exists in the linked program. Build flags and artifact hashes saved.
  The native emulator passed a 1,000-trial/gap controller smoke test and a
  four-trial/full-matrix functional test with independently checked passing
  and failing cases. These are software checks, not hardware measurements.

Artifacts relative to this directory:
  build/hardware-controller-million/{raw.csv,sd-results.csv,deployment.json}
  build/hardware-controller-million/artifacts/ (exact V1 ELF/disassembly/UZE)
  build/hardware-boundary-repeat/{raw.csv,sd-results.csv,deployment.json}
  build/hardware-boundary-repeat/artifacts/ (exact V2 ELF/disassembly/UZE)
  build/emulator/result.json and build/emulator-matrix/result.json
  build/results.json (machine-readable measured limits)

Next: restore trustworthy SRAM readback before drawing receive/CS conclusions.
Compare a current known-working MegaBomber run on this same console, then
repeat the independent RAM experiments and boundary candidates after cold boot.
Do not globally add two cycles to all SPI emulator effects: transmit acceptance,
receive availability, and external CS safety have different evidence here.
''',encoding='utf-8')
print('PASS: 15 million physical trials; independent logs agree; both recoveries verified; artifacts archived')

if __name__=='__main__':pass
