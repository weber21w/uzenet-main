# MegaLemmings Pass 17a — frame-start SD/SPI arbitration fix

Pass 17 correctly moved the 16-byte STREAM-RAM refill to the first foreground
work after `waitDisplayBufferAvailable()`, but it failed to reserve the shared
SPI bus for the *next* active video field. A first-song `pf_lseek()` can take
longer than the remaining blanking interval. The next renderer could therefore
start SPI-RAM scanout while Petit FatFs still owned MOSI/MISO/SCK, corrupting
the SD transaction and the shared filesystem state. The visible result was
`NO PREVIEW`, levels that would not load, and no music.

Pass 17a adds a zero-wait frame-start SPI claim:

```c
waitDisplayBufferAvailable();
displayFrameStartSpiBegin();
Audio_FrameStart();
displayFrameStartSpiEnd();
```

Unlike `displayReserveSpi()`, this does not wait for two VSYNCs. The call site is
already after the current active renderer has retired. If the SD operation runs
long, the upcoming renderer latches `displaySpiReserved=1` and scans the stable
SRAM framebuffer for that field. If the SD operation finishes during blanking,
the flag is cleared before renderer entry and there is no visual cost.

No video timing loop, music format, level format, or SRAM allocation changed.
