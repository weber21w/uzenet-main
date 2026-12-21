"""Verify the transferred handoff baseline without rebuilding or editing assets."""
from pathlib import Path
import hashlib,json,sys
R=Path(__file__).resolve().parents[1]
state=json.loads((R/'HANDOFF_STATE.json').read_text())
errors=[];checked=0
for name,expected in state['file_sha256'].items():
    path=R/name
    if not path.is_file():errors.append({'path':name,'error':'missing'});continue
    actual=hashlib.sha256(path.read_bytes()).hexdigest();checked+=1
    if actual!=expected:errors.append({'path':name,'error':'hash mismatch','actual':actual})
print(json.dumps({'passed':not errors,'checked_files':checked,'expected_files':len(state['file_sha256']),
                  'rom_sha256':state['current_rom']['sha256'],'differences':errors},indent=2))
sys.exit(bool(errors))
