# FrogFeast step benchmark

Would it help an online game to run its rollback on the ESP instead of the
ATmega? This runs FrogFeast's real game step on both and times them.

`extract.py` copies the step out of `client-programs/FrogFeast` at build time.
Nothing in that folder is changed, and the released game is not affected.

| Build | What it does |
|---|---|
| `make` | console ROM, `build/FROGSTEP.UZE` |
| `./run_host.sh [ROUNDS [FIRST]]` | native C against the firmware's own VM, on this computer |
| `./run_emulator.py CUZEBOX_DIR OUT_DIR` | the ROM in a headless cuzebox-ex; saves its screens |

## What the ROM measures

It plays as an online match with a four-frame delay would. Four frames use a
guess for player 2. Then a repair goes back four frames, replays them with the
real buttons, and runs the new frame. The ATmega side includes FrogFeast's SPI
RAM saves. All 64 bytes of state are compared after every request.

- **NEW FRAME, REPAIR 4+1**: the whole request, average and worst, in microseconds.
- **WAITING**: the part of it when the ESP is working and the ATmega is free.
  The rest is the ATmega busy with the serial link.
- **OVER 4MS**: repairs that took longer than 4 ms.
- **NS/INST**: time per bytecode instruction, without fixed costs.
- **LOST n c**: link errors and the last cause: 1 no reply, 2 bad reply
  (18 if the ATmega lost a byte), 3 the bytecode stopped.
- **OPEN ERROR**: 1-4 as in `un_coproc_boot.h`, 5-7 loading the bytecode failed.

The picture goes black for a few seconds in each test, because interrupts are off.

## Results so far (emulator, not hardware)

| | Average | Worst |
|---|---:|---:|
| ATmega, new frame (46 us of it is the save) | 103 us | 129 us |
| ATmega, repair | 535 us | 647 us |
| ESP at 1.79M, new frame | 975 us | 1,193 us |
| ESP at 1.79M, repair | 2,484 us | 3,432 us |
| ESP at 3.58M, new frame | 689 us | 925 us |
| ESP at 3.58M, repair | 2,108 us | 3,190 us |

The ATmega times come from cuzebox-ex's CPU timing. The ESP times rest on its
fixed estimate of 38 ESP cycles (237 ns) per instruction, so only a console can
confirm them, and only a console can show the worst case with Wi-Fi busy.

The step is about 1,600 instructions; a repair averages 7,500 and peaks at
about 14,100. The bytecode is 8,734 bytes plus 976 of data, which needs an arena of
10 KiB: more than the 8 KiB available beside a TLS connection.
