# Pass 15 - keyboard disabled by default

The default build removes the physical keyboard from the active input path while retaining joypad and custom Super Mouse support.

## Default behavior

- `KEYBOARD=0` is the default.
- `keyboard.o` is not linked.
- `KeyboardPoll()` and `DoomKeyboardGetState()` are not called.
- `WITH_LINK_CHAT=0`, so link chat and its AVR/network-workspace state are compiled out.
- The game still samples the joypad/Super Mouse at 60 Hz and simulates at 30 Hz.
- Mouse X = fine yaw; mouse Y = Y-shear/weapon pitch; mouse buttons retain fire/use.
- Joypad controls are unchanged.

The dormant keyboard source remains in the project so the feature can be revisited later. `make KEYBOARD=1` restores the previous keyboard/chat compile path for development comparisons.
