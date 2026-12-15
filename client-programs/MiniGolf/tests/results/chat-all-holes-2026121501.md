# MiniGolf v1.5: all nine holes with chat open

Every measured camera view and moving-shot window held 60 redraws/sec and
60 game updates/sec. The native captures had one completed redraw every video
field, with no missing fields. Both live clients also held 60 while aiming and
moving, including the named turn banners. Static SRAM remains 3,400 bytes.

| Hole | Moving FPS, v1.4 → v1.5 | Game updates/sec, v1.4 → v1.5 | v1.5 aiming FPS |
| --- | ---: | ---: | ---: |
| 1. Squiggly Lane | 15.1 → 60 | 59.2 → 60 | 60 |
| 2. Solar System | 30.0 → 60 | 59.7 → 60 | 60 |
| 3. The Diamond | 12.6 → 60 | 56.7 → 60 | 60 |
| 4. Treadmill Twist | 14.2 → 60 | 56.8 → 60 | 60 |
| 5. Haunted Hallway | 11.2 → 60 | 44.2 → 60 | 60 |
| 6. Options | 10.0 → 60 | 39.6 → 60 | 60 |
| 7. Plinko | 8.7 → 60 | 35.2 → 60 | 60 |
| 8. Ricochet | 10.0 → 60 | 39.7 → 60 | 60 |
| 9. Quadrants | 14.7 → 60 | 58.2 → 60 | 60 |

These are the lowest measured averages across the camera/shot fixtures and
local live-network captures, in nominal 60 Hz AVR emulation. JSON retains
one-second minima and completed-redraw gap histograms as well as averages.
The changes reject distant collision candidates before float calculations,
share rectangle calculations, draw repeated textures and circle rows directly,
and use specialized diagonal-line and full-font glyph paths. Differential
collision tests retain bit-for-bit agreement with v1.4.

## Coverage and method

- Unmodified packaged v1.5 build 2026121501, ROM SHA-256
  `b8c43d6da70f3a2aafa8058396e6fdb7f0ee45b851f56449fbc9f9d1cbb9a6b1`.
- Two players, full six-row text panel, a 35-character chat draft, 20-character
  configured profile names, and active emulated port-2 keyboard polling.
- 81 stationary camera views: a 3x3 sweep per hole, 120 video frames/view.
- 27 maximum-power (150) shot fixtures: three directions/hole, 240 frames/shot.
  Maps, camera/ball placement and initial velocities are RAM fixtures; original
  rendering, physics and scanline code executes from the packaged ROM.
- A separate pair of AVR emulators used real local Identity/TLS/UDP Uzenet
  services on all nine holes, capturing aiming and a strong live shot with
  both chat inputs open. Short-putt fixtures advanced the round between tests.
  This is not an unassisted nine-hole playthrough.
- Native execution tracing records completed framebuffer-copy returns and
  snapshots the video counter, game state, camera and chat-open flag. It adds
  no AVR instruction cycles. Partial window-boundary fields are excluded.
  Game updates are counted independently over full capture video-frame deltas.
- Live aiming traffic is included. Drafts stay open during capture; continuous
  typing, chat-message flooding, physical hardware and public Internet latency
  are outside this test.

The text scanline implementation is unchanged: 1,820 clocks per line, with no
text-renderer calls when the panel is hidden. Earlier v1.4 findings remain in
[the historical report](chat-all-holes-2026121405.md).

## Reproduction

```sh
python3 tools/build_chat_emulator.py /path/to/cuzebox-ex /tmp/new-chat-emulator
python3 tests/benchmark_all_holes.py --emulator-root /tmp/new-chat-emulator \
  --work /tmp/new-all-holes-test
python3 tests/test_pair_rom.py --emulator-root /tmp/new-chat-emulator \
  --server-root /path/to/uzenet-main --work /tmp/new-live-test \
  --ordinary-shots 0 --fps-check
```

Use fresh work directories. Raw capture files stay in those directories;
[the summary JSON](chat-all-holes-2026121501.json) retains every view/shot's
statistics and the live per-client results.
