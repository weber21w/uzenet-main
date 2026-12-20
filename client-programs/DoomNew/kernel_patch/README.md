# Mode 23 kernel integration

The Makefile copies the Uzebox kernel into each build directory's
`obj/kernel_shadow`. `tools/prepare_mode23_shadow.py` installs
`kernel_overrides/videoMode23/videoMode23.s` and adjusts the private kernel's
headers, video hooks, audio configuration, and Petit FatFs integration.

Mode 23 declares `extern u8 *sBuffer` and defines `VM23_POINTER_FLIP`.
Display requests swap draw and scanout pointers at the presentation boundary
instead of copying the 1024-byte framebuffer. Level ROMs also support the
per-line scanline hook used by the FAST SCANLINES setup option.

The shared Uzebox kernel is not edited. The normal build performs these changes
automatically; no manual patch application is needed.
