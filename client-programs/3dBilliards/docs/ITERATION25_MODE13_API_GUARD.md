# Iteration 25: Mode 13 API guard

The repaired global Mode 13 correctly removes scrolling-only `ScreenType` members and `SetScrolling()` when built with `SCROLLING=0`.

`GameInit()` now always initializes `Screen.overlayHeight`, but only accesses `tileBank`, `scrollHeight`, and `SetScrolling()` inside `#if SCROLLING == 1`.

The host Uzebox stub now mirrors the real conditional `ScreenType` layout, preventing this mismatch from passing local syntax checks again.
