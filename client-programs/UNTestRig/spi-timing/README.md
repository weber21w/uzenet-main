# Independent AVR SPI timing probe

This is a separate headless ATmega644 program, not a game or video-kernel build.
It never enables global interrupts. Timer 1 runs only for bounded UART/AT waits;
it has no ISR. SPI measurements contain no UART output, status polling, or video.

Configuration: nominal CPU 28,636,363 Hz, SPI mode 0, master, SPI2X=1,
SPR1:0=0, RAM CS PA4, SD CS PD6. Hardware SS PB4 is high and an output;
MOSI/SCK are outputs and MISO an input. The regular SD driver initializes the
card before SRAM access. Board revision, oscillator measurement, and SRAM part
marking remain unknown unless independently supplied. Configured capacity is
128 KiB; only the complete reference test establishes accessible capacity.

## Experiments

| Phase | Experiment | Independent check |
|---|---|---|
| 0 | Conservative mode, alias and full-array reference test | Read mode; distinct boundary data; alternating, walking-bit, deterministic PRNG passes |
| 1 | Two OUTs with all slaves deselected, gaps 12–24 | WCOL after 32 settling NOPs; master-mode retention |
| 2 | Isolated fast SRAM write pair | Conservative readback |
| 3 | Fast SRAM write streams, 32/256/2304 bytes | Conservative readback |
| 4 | Isolated receive sample | Conservative writes; changing consecutive bytes |
| 5 | 32-byte unrolled receive stream | Conservative writes; independently selected sampling and next-OUT spacing |
| 6 | Final write to CS-high, lengths 1/2/3/32/256/2304 | Conservative readback; alternating final-bit value |

Every reference transfer has 32 NOPs before status/readback, bounded SPIF
polling, and separate timeout/reference-fault counts. Reference writes and reads
are never replaced by the measured routine. A failed reference test skips all
SRAM timing phases. Controller-only results remain meaningful independently.
Mode reset and sequential-mode initialization target the 23LC1024 command set;
unknown chip identity limits conclusions if this reference fails.

`gap_cycles` uses **OUT instruction start** as time zero. For OUT-to-OUT and
OUT-to-IN it is the difference between instruction starts. For CS it is the
predicted completion of the two-cycle SBI instruction: the SBI starts at gap−2.
Relative to SPDR's end-of-instruction register write this is one cycle shorter.
The actual external CS/SCK transition has not been captured with an analyzer.
Do not equate these conventions without accounting for that cycle.

Generated assembly sweeps 12–24. Receive streams separately cover sample offsets
15–18 and next-OUT spacings 16/17/18/19/20/24 where spacing exceeds the sample
offset. `verify_cycles.py` checks the final disassembly, including all 32
unrolled samples and the taken write-loop branch. There is no LTO.

Address sequences exercise adjacent bytes, 32-byte and 64 KiB boundaries and
the end of RAM. Each RAM trial changes its data; controller trials change both
preloaded bytes and the idle preamble. The application is destructive to RAM.
This test does not establish voltage/temperature margins or cold-boot repeatability.

## Build and run

From WSL in this directory:

```sh
make -j1
python3 verify_cycles.py
avr-gcc --version
```

The Makefile records all compiler/link flags. Keep `SPI_PROBE.elf`, `.lss`,
`.map`, generated assembly and `cycle-audit.json` with each result manifest.
The packrom executable is `/tmp/packrom-und` in this workspace.

On Windows, `py test_emulator.py` runs the exact UZE with the experimental
native emulator, collects 1,000 controller trials/gap and verifies restoration
of the normal SD image. This checks functionality and the emulator model;
it is not hardware timing evidence.

```powershell
py plan.py --output build/controller-million.plan
py deploy.py --plan build/controller-million.plan --output build/hardware-controller-million --timeout 900
```

Plan flags: 1=controller, 2=write pair, 4=write streams, 8=isolated receive,
16=receive streams, 32=final CS, 64=slow-clock diagnostics after reference
failure; add them to combine. `--low/--high` select
12–24, `--trials` counts isolated/CS transactions, `--streams` counts complete
streams. Both allow up to 1,000,000. These are actual transactions, not byte
counts. A full million-trial matrix, particularly 2304-byte transactions, can
take hours. A plan requesting fewer trials is exploratory and must be labeled.

## Logging and recovery

UART uses polling at 115200 between batches and drains fully before SPI setup
for the next batch. ESP connects transparently to the PC at 192.168.0.7:33336.
Each CSV row is also persisted in its own SD sector. No API traffic is sent
during the experiment.

CSV columns, in order:

```text
phase,gap_cycles,next_out_spacing,length,trials,wcol_count,mismatching_bytes,timeouts,reference_faults,first_address,expected,actual,first_spsr,first_spcr
```

Phase 1 `first_address` is the trial index for a controller fault. RAM phases
use the SRAM address. V2 retains the first WCOL status in `actual`/`first_spsr`
with expected=0, independently of the byte mismatch count. V1's WCOL-only
first-failure fields remained zero. `trials=0` on phase 0 is not a byte count;
see its mismatch/timeout/reference-fault fields and
the final `RAM=` record. The first failure is retained; mismatch count is a
byte count and can exceed transaction count. WCOL count is the number of
transactions whose final status contains WCOL, not individual collided OUTs.

The active normal TestRig27 backup is 61,952 bytes with CRC32 c7c48ab1. The
probe checks this entire saved image before starting. Deployment uses the
existing SD staging transport to write backup + CRC-protected plan, then
**discards the firmware journal and never calls firmware commit**. ESP flash
is unchanged. The AVR updater installs only the probe's active bytes.

| File offset in UN_TEST.UZE | Contents |
|---:|---|
| 0 | Active UZE header/program, 61,952 bytes |
| 124416 | Normal TestRig27 backup, 61,952 bytes |
| 186368 | Plan, 512 bytes |
| 186880 | Results, one row per 512-byte sector |

The probe marks the plan running before measurements. If reset with this mark
set, it skips tests and restores normal. After completion it copies and
CRC-verifies the saved normal SD image and calls the existing bootloader entry
to reinstall it. Without a compatible bootloader it stops after SD restoration.
A power loss during SD writes or a damaged card still requires manual recovery.
`#RESTORED` confirms SD restoration, while the deployment manifest's returned
build27 API status separately confirms the AVR has returned to TestRig.

The recovery uses reserved ESP-image staging space on this test card. It
replaces any previous staged capture/image; it does not change the ESP itself.
Normal gameplay's 17-cycle timing has not been changed.

## Primary references

- [ATmega644 datasheet, SPI status and flag clearing](https://ww1.microchip.com/downloads/en/DeviceDoc/doc2593.pdf)
- [AVR instruction set manual, instruction timing](https://ww1.microchip.com/downloads/en/DeviceDoc/AVR-InstructionSet-Manual-DS40002198.pdf)
- [23LC1024 commands and mode register](https://ww1.microchip.com/downloads/aemDocuments/documents/MPD/ProductDocuments/DataSheets/23A1024-23LC1024-1-Mbit-SPI-Serial-SRAM-with-SDI-and-SQI-Interface-DS20005142.pdf)
