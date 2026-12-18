"""The CLI-guarding assembler wrapper must keep every branch in range.

A guard adds four bytes before each CLI after GCC has chosen its branch
forms, so a short branch across guards can stop reaching its label. The
wrapper must rewrite exactly those branches into the long form, leave the
others alone, and refuse a skip instruction that would skip only the guard.
"""
from pathlib import Path
import importlib.machinery, importlib.util, os, subprocess, tempfile

ROOT = Path(__file__).resolve().parents[1]
WRAPPER = ROOT / "tools/avr-hsync/as"
loader = importlib.machinery.SourceFileLoader("hsync_as", str(WRAPPER))
spec = importlib.util.spec_from_loader("hsync_as", loader)
hs = importlib.util.module_from_spec(spec); loader.exec_module(hs)

def program(body_nops, clis, op="brne"):
    lines = ["__SREG__ = 0x3f", "\t.text", "f:", f"\t{op} .L9", "\tbreq .L8", ".L8:"]
    for i in range(body_nops):
        lines.append("\tcli" if i < clis else "\tnop")
    lines += [".L9:", "\tret"]
    return "\n".join(lines) + "\n"

# 61 instructions (122 bytes) reach without guards; three guards add 12.
out = hs.guard(program(61, 0))
assert "long branch" not in out and out.count("call VideoSyncFence") == 0
out = hs.guard(program(61, 3))
assert out.count("call VideoSyncFence") == 3
assert "\tbreq .+2  ; long branch" in out and "\trjmp .L9" in out, out
assert "\tbreq .L8" in out  # the short branch that still reaches is untouched
# A backward branch across guards is fixed too.
back = "\t.text\n.L1:\n" + "\tcli\n" * 30 + "\tnop\n" * 10 + "\tbrcs .L1\n"
assert "\tbrcc .+2  ; long branch" in hs.guard(back)
# A skip before CLI would skip only the guard: refuse to assemble.
try:
    hs.guard("\t.text\n\tsbrs r24,0\n\tcli\n")
    raise AssertionError("skip before CLI was accepted")
except SystemExit as e:
    assert "skip instruction precedes CLI" in str(e)

# With the toolchain present, the rewritten file must assemble and link-check:
# every branch target resolves within range (no truncated relocation).
gcc = os.path.expanduser("~/.local/share/joust-dev/avr/bin/avr-gcc")  # GCC 7.3 (VALIDATION.md)
if os.path.exists(gcc):
    real = subprocess.check_output([gcc, "-print-prog-name=as"], text=True).strip()
    with tempfile.TemporaryDirectory() as tmp:
        s = Path(tmp) / "t.s"; o = Path(tmp) / "t.o"
        # VideoSyncFence is defined at link time: the wrapper skips files that define it.
        s.write_text(program(61, 3) + "VideoSyncFence_stub:\n\tret\n")
        env = dict(os.environ, UNTOOL_REAL_AS=real)
        subprocess.run([str(WRAPPER), "-mmcu=atmega644", "-o", str(o), str(s)], check=True, env=env)
        elf = Path(tmp) / "t.elf"
        subprocess.run([gcc, "-mmcu=atmega644", "-nostartfiles", "-nostdlib", str(o),
                        "-Wl,--defsym=VideoSyncFence=0x100", "-o", str(elf)], check=True)
print("PASS: CLI guards keep every conditional branch in range; only branches that no longer reach are lengthened")
