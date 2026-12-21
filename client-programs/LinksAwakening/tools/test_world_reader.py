"""Check the portable AVR room reader against every generated slot/state."""
import json
import subprocess
from export_world import OUT

def test():
    manifest=json.loads((OUT/'manifest.json').read_text())
    rooms=(OUT/'ROOMS.BIN').read_bytes()
    result=subprocess.check_output([str(OUT/'check_world_reader.exe'),str(OUT/'WORLD.DAT')])
    at=0;valid=0
    for slot in manifest['slots']:
        for state in range(2):
            assert result[at]==int(slot['valid']);at+=1
            if slot['valid']:
                offset=manifest['rooms'][slot['record']]['states'][state]['offset']
                assert result[at:at+400]==rooms[offset:offset+400]
                at+=400;valid+=1
    assert at==len(result)
    report=dict(passed=True,valid_slot_states=valid,invalid_slot_states=1600-valid,
                checked_bytes=valid*400)
    (OUT/'reader-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':test()
