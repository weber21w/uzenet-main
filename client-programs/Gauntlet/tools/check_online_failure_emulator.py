"""Actual AVR bootstrap failure stays visible; START returns to selection."""
import argparse
import hashlib
import json
import shutil
from pathlib import Path
import check_saves_emulator as saves
from check_emulator import ROOT


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    folder = a.out.resolve()
    folder.mkdir(parents=True, exist_ok=True)
    for name in ('GAUNT128.UZE', 'Gauntlet.sym'):
        shutil.copy2(ROOT/'default'/name, folder/name)
    saves.folder = folder
    s = saves.Session()
    try:
        s.boot_game()
        s.put('gauntlet_frontend_skip', 0)
        start = saves.sym['__bss_end'] & 65535
        end = s.api.command('READ_REGS')['sp']-48
        assert end > start
        s.api.command(f'WRITE_MEM SRAM {start&4095} '+' '.join(['165']*(end-start)))
        s.put('gauntlet_online', 1)
        s.api.command('STEP_INTO')
        # No network module is configured. Run the real bootstrap and timeout.
        s.run('gauntlet_error_ready')
        assert s.get('link_error') == 1 and s.get('link_state') == 4
        assert s.get('s240_error') == 0 and s.get('s240_enabled') == 2
        assert s.api.memory('SRAM', saves.sym['s240_workspace']+1117, 1) == b'\x0e'
        before = s.get('monster_tick', 2)
        s.api.frames(120)
        assert s.get('monster_tick', 2) == before, 'Failure silently resumed gameplay'
        assert s.get('link_state') == 4 and s.get('s240_enabled') == 2
        s.api.screenshot(folder/'network-failed.png')
        guard = s.api.memory('SRAM', start, end-start)
        margin = next((i for i, v in enumerate(guard) if v != 165), len(guard))
        assert margin >= 32, ('network failure stack margin', margin)
        s.api.command('SET_INPUT 0 8 5')
        s.api.command('STEP_INTO')
        s.run('gauntlet_frontend_ready')
        assert s.get('gauntlet_frontend') == 1
        assert s.get('link_state') == s.get('link_error') == s.get('gauntlet_online') == 0
        s.api.frames(3)
        s.api.screenshot(folder/'retry-title.png')
        report = dict(passed=True, real_bootstrap_timeout=True, visible_error=True,
                      no_silent_solo=True, start_returns_to_title=True,
                      stack_guard=margin,
                      binary_sha256=hashlib.sha256((folder/'GAUNT128.UZE').read_bytes()).hexdigest())
        (folder/'result.json').write_text(json.dumps(report, indent=2)+'\n')
        print(json.dumps(report, indent=2), flush=True)
    finally:
        s.close()


if __name__ == '__main__':
    main()
