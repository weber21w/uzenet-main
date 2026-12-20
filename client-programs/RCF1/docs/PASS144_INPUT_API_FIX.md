# Pass 144 — kernel controller API fix

Pass143 used `InputDeviceHandler()`, which is not exported by this Uzebox kernel.

The kernel API for manual controller polling when `CONTROLLERS_VSYNC_READ=0` is `ReadControllers()`.

Foreground loop:

```c
WaitVsync(1);
ReadControllers();
pad = ReadJoypad(0);
```

No video, SPI, mixer, or camera timing code changed.
