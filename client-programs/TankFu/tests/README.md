# Tank Fu development tests

These tests belong to the game and use the CUzeBox emulator's generic Python tools.
Build matching non-JAMMA `src/default/TankFu.uze` and `TankFu.elf` first.
Run from the Tank Fu project directory. Set PYTHONPATH to the emulator's tools
directory so the tests can import `run_game_test` and `cuzebox_api`:

```sh
export PYTHONPATH=/path/to/cuzebox/tools
python tests/test_tankfu_game.py src/default --emulator /path/to/cuzebox/cuzebox --output /path/to/new-test-output
```

PowerShell: `$env:PYTHONPATH = 'C:/path/to/cuzebox/tools'`; use the Windows
executable path. Outputs must be new directories, preferably outside the game
source tree. The tests copy game/device files into private output directories.

The suite tests boot, menu Down/Up, handle selection, local gameplay and pause/
unpause. Each case resumes an update-60 checkpoint in a second process and
compares captured records, including cycles, against uninterrupted execution.
The game owns the `Game` byte offsets (screen 0, paused 2, selection 19),
execution markers and input expectations; review these when changing its layout.
These checks do not establish complete match, renderer or hardware correctness.

`create_tankfu_smoke.py` retains the smaller splash test:

```sh
python tests/create_tankfu_smoke.py src/default /path/to/smoke.json
python /path/to/cuzebox/tools/run_game_test.py /path/to/smoke.json --emulator /path/to/cuzebox/cuzebox --output /path/to/new-smoke-output
```

For two-instance multiplayer tests and the native protocol test, see
[network modes](network-modes.md). Those Python tests use the same PYTHONPATH.
The native protocol test includes the game's `tankfu_link.h` from `src`.
