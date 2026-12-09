#!/usr/bin/env python3
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td0:
    td = Path(td0)
    src = td / "UzeSpy.uze"
    out = td / "sd-root"
    header = bytearray(512)
    header[:6] = b"UZEBOX"
    program = bytes((i * 13 + 5) & 0xFF for i in range(23456))
    header[8:12] = len(program).to_bytes(4, "little")
    src.write_bytes(header + program + b"STALE-TAIL")
    subprocess.run(
        ["python3", str(root / "tools/prepare_updater_recovery.py"), str(src), str(out)],
        check=True, capture_output=True, text=True,
    )
    main = (out / "UZESPY.UZE").read_bytes()
    recovery = (out / "UZRECOVR.UZE").read_bytes()
    journal = (out / "UZUPD.JRN").read_bytes()
    assert len(main) == 61952
    assert recovery == main
    assert main[:512 + len(program)] == bytes(header) + program
    assert set(main[512 + len(program):]) == {0xFF}
    assert journal == bytes(512)
    (out/'UZUPD.JRN').write_bytes(b'UZJRN1'+bytes(506))
    before={f.name:f.read_bytes() for f in out.iterdir()}
    result=subprocess.run(['python3',str(root/'tools/prepare_updater_recovery.py'),str(src),str(out)],capture_output=True)
    assert result.returncode!=0 and {f.name:f.read_bytes() for f in out.iterdir()}==before
print("PASS: UzeSpy updater recovery-slot + zero-journal SD preparation")
