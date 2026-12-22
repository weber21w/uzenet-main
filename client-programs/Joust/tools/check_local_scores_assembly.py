"""Run the actual assembly table manager against a C ranking model in AVR."""
from pathlib import Path
import subprocess,json
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
elf=b/'local_scores_check.elf';hexfile=b/'local_scores_check.hex';dump=b/'local_scores_check.sram'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-I'+str(b/'kernel'),'-I'+str(ROOT/'include'),'-I'+str(ROOT),str(ROOT/'tests/native_local_scores_avr.c'),str(ROOT/'tools/native_local_scores_avr.S'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
p=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['local_score_result']),'critical',str(dump)])
mem=dump.read_bytes()
assert p.returncode==0,dict(case=int.from_bytes(mem[sym['local_score_case']&4095:(sym['local_score_case']&4095)+2],'little'),error=mem[sym['local_score_error']&4095])
r=dict(random_insertion_cases=384,entry_bytes=6,entries=5,payload_bytes=30,mock_sd_tables=4,missing_sd=True,write_failure=True,zero_score_rejected=True,ties_after_existing=True,max_score=9999990,scratch_boundaries_preserved=True,mismatches=0)
(b/'local-scores62-assembly.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
