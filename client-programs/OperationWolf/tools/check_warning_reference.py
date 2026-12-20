"""Re-execute the NES low-health cue callers independently of the port."""
import csv,hashlib,json
from pathlib import Path
from capture_nes_warning import main as capture,OUT,ROOT

def main():
 capture()
 frames=[int(row['frame'])for row in csv.DictReader((OUT/'cues.csv').open())if int(row['cue'])==15 and int(row['frame'])>=1804]
 gaps=[b-a for a,b in zip(frames,frames[1:])]
 assert len(gaps)>=2 and set(gaps)=={16},('Actual NES warning cadence',frames)
 report={'status':'passed','uze_sha256':hashlib.sha256((ROOT/'default/OPWOLF.UZE').read_bytes()).hexdigest(),
 'scope':'Actual supplied NES ROM cue callers under a forced critical-health fixture; AVR suppression checked separately in death-debug-checks',
 'nes_rom_sha256':hashlib.sha256((ROOT/'assets/Operation Wolf (USA).nes').read_bytes()).hexdigest(),
 'critical_warning_cue':15,'critical_warning_source_fields':16,'observed_frames':frames,'intervals_fields':gaps}
 (ROOT/'build/port/warning-reference-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
if __name__=='__main__':main()
