# Reference mechanics audit tools

Run the verifier from the project root and point it at the user-supplied reference files:

```sh
python3 tools/verify_reference_mechanics.py \
  --source TowerOfRubble.c \
  --atari-rom "/path/to/Tower-of-Rubble-NTSC-demo-2022.bin" \
  --c64-d64 "/path/to/Tower of Rubble 64.d64" \
  --out-dir reference-audit
```

Add `--extract-c64` to extract the PRG files from the D64 into the output directory. The reference ROM and disk are not copied into the project.

The verifier reconstructs the *logical* 2600 script bytes from the readable `TOR_SPR()` / `TOR_MOVE()` source initializer. This avoids comparing the Uzebox sprite-number translation itself and checks the original frame numbers, movement commands, flags, terminators, script starts, and cadence.

Generated files:

- `reference_audit.md`: concise pass/fail report and movement summary.
- `reference_audit.json`: machine-readable results.
- `tor2600_script_timeline.csv`: one summary row per named movement script.
