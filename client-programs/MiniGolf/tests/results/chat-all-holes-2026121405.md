# MiniGolf v1.4: all nine holes with chat open

All nine courses dropped below 60 redraws/sec during moving-ball testing.
Most also dropped while aiming in at least one view. The slowest measured
moving case was Plinko at about 8.7 redraws/sec. The heavier holes also fell
below 60 game updates/sec; this affects simulation speed as well as animation.

| Hole | Worst aiming FPS | Worst moving-shot FPS | Lowest game updates/sec |
| --- | ---: | ---: | ---: |
| 1. Squiggly Lane | 60.0 | 15.1 | 59.2 |
| 2. Solar System | 30.0 | 30.0 | 59.7 |
| 3. The Diamond | 30.0 | 12.6 | 56.7 |
| 4. Treadmill Twist | 20.0 | 14.2 | 56.8 |
| 5. Haunted Hallway | 30.0 | 11.2 | 44.2 |
| 6. Options | 28.2 | 10.0 | 39.6 |
| 7. Plinko | 20.0 | 8.7 | 35.2 |
| 8. Ricochet | 30.0 | 10.0 | 39.7 |
| 9. Quadrants | 30.0 | 14.7 | 58.2 |

These are the lowest measured averages across the camera/shot fixtures and
local live-network runs, in nominal 60 Hz AVR emulation. They are not the
lowest instantaneous rate of an individual frame. JSON includes one-second
windows and completed-redraw gap histograms.

## Coverage and method

- Unmodified v1.4 build 2026121405, ROM SHA-256 `906fc0e61892022d27853e0dfd7ed1f7fec4091360ad75954fb9841d92053f17`.
- Two players, full six-row text panel, a 35-character chat draft, 20-character
  configured profile names, and active emulated port-2 keyboard polling.
- 81 stationary camera views: a 3x3 sweep of each hole, 120 video frames/view.
- 27 maximum-power (150) shot fixtures: three directions/hole, 240 frames/shot.
  Maps, camera/ball placement and initial velocities are RAM fixtures; original
  rendering, physics and scanline code executes from the published ROM.
- A separate pair of actual AVR emulators used the real local Identity/TLS/UDP
  Uzenet services on all nine holes, capturing aiming and a strong live shot
  with both chat inputs open. Short-putt fixtures advanced the round between
  performance tests. This is not an unassisted nine-hole playthrough.
- Native execution tracing records completed framebuffer-copy returns and
  snapshots the video counter, game state, camera and chat-open flag. The trace
  adds no AVR instruction cycles. Frame gaps are measured directly; partial
  window-boundary fields are excluded. Game updates are counted independently.
- Network tests include live aiming traffic. Drafts stay open during capture;
  continuous typing/chat-message flooding and public Internet/hardware latency
  are outside this test.

The earlier v1.4 60-fps result was a stationary first-hole benchmark. It does
not describe all courses or moving-ball workloads. Fixed-step catch-up has a
four-update bound and cannot maintain 60 game updates/sec in the heaviest
cases: roughly 35–45 were observed on holes 5–8. Detailed window counters can
differ slightly at boundaries when update batches span video fields.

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
[the summary JSON](chat-all-holes-2026121405.json) retains every view/shot's
statistics and the live per-client results. This run records test findings;
it does not change the game ROM or claim that these slow cases are fixed.
