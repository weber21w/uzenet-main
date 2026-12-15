# Headless CUzeBox timing harness (Pass 22)

`jnbsim` runs a Jump'n Bump `.hex` in the upstream CUzeBox CPU/SPI-RAM core with
no SDL, injects controller input, and reports Mode-18 frame timing.

    ./build_jnbsim.sh            # clones + patches CUzeBox, builds ./jnbsim
    ./speed.sh ../../default/JumpnBump.hex ../../default/JumpnBump.elf 1 3600

Reports:

* **game steps** – commits per emulated field.  The main loop runs one physics
  step per commit, so anything below 100% means the *game itself* runs slower
  than 60 Hz (the old build ran at ~56-66%).
* **black-field overruns** – commits that finished inside the next active field
  (the `m18_loading_raster` guard then shows a black field).
* `min_sp` – lowest stack pointer seen (compare with `__bss_end`).

Profiling: build the game with `make CC="avr-gcc -DJNB_PROFILE"`; the main loop
then writes phase markers to GPIOR0 (1 input/physics, 2 prepare, 3 wait,
4/5/6/7 commit stages).  `JNB_PTRACE=1` prints marker transitions per scanline,
and `JNB_IPROF=file JNB_IPROF_MASK=0x70` writes a per-PC instruction histogram
for the commit phase (map it to functions with `avr-objdump -d`).
`JNB_SHOT_WHEN=<sram addr>` + a PPM prefix dumps frames while that byte != 0xff.

Raster checks (these found the Pass 18-21 raster bugs fixed in Pass 22):

* `JNB_SYNCALL=1` - counts fields whose HSync/VSync edges deviate from the
  kernel's expected timing (should be 0 after boot).  `JNB_SYNC=<frame>`
  prints every deviating pulse of one field.
* `JNB_DUMPEVERY=N` + `verify_frame.py` - compares emulated fields against
  bg.png pixel for pixel (sprites/gibs/spring masked).
* `JNB_SPILOGF=<frame> JNB_SPILOGP=<pulse>` - logs every SPI byte of one line.
* `JNB_PCW=0xaddr,... JNB_PCWF=<frame>` - cycle timestamps of chosen PCs.
* The run summary also reports SPI write collisions / reads during a transfer.
