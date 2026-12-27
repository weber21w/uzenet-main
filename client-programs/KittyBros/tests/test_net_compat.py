"""Equivalent LF/CRLF checkouts must identify the same multiplayer rules."""
import ast
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
generator = ROOT / 'tools/generate_net_compat.py'
loop = next(node for node in ast.parse(generator.read_text()).body
            if isinstance(node, ast.For) and isinstance(node.iter, ast.List))
inputs = ast.literal_eval(loop.iter)

with tempfile.TemporaryDirectory(prefix='kitty-compat-') as temporary:
    outputs = []
    for endings in ('lf', 'crlf'):
        checkout = Path(temporary) / endings
        (checkout / 'tools').mkdir(parents=True)
        shutil.copyfile(generator, checkout / 'tools/generate_net_compat.py')
        for name in inputs:
            target = checkout / name
            target.parent.mkdir(parents=True, exist_ok=True)
            data = (ROOT / name).read_bytes().replace(b'\r\n', b'\n')
            target.write_bytes(data if endings == 'lf' else data.replace(b'\n', b'\r\n'))
        subprocess.run([sys.executable, str(checkout / 'tools/generate_net_compat.py')],
                       check=True, stdout=subprocess.PIPE)
        outputs.append((checkout / 'data/net_compat.h').read_bytes())
    assert outputs[0] == outputs[1], 'Line endings split equivalent online peers'
    changed = Path(temporary) / 'lf/game.h'
    with changed.open('ab') as stream:
        stream.write(b'\n/* Compatibility regression source change. */\n')
    subprocess.run([sys.executable, str(changed.parent / 'tools/generate_net_compat.py')],
                   check=True, stdout=subprocess.PIPE)
    assert (changed.parent / 'data/net_compat.h').read_bytes() != outputs[0]

print('PASS: LF/CRLF peers agree and changed sources are distinguished')
