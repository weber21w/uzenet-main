# Mode 23 pointer-flip reference

Pass 20 requires pointer-flip Mode 23, but it does **not** modify the user's
shared Uzebox kernel tree in place.

`default/Makefile` creates `default/obj/kernel_shadow` from `../../../kernel`,
then `tools/prepare_mode23_shadow.py` installs the project-local
`kernel_overrides/videoMode23/videoMode23.s` and patches the shadow
`videoMode23.h` declaration from the stock framebuffer array to:

    extern u8 *sBuffer;

The shadow header also defines `VM23_POINTER_FLIP`, which `UzeDuke.c`
requires at compile time. `Display()` swaps the draw/scanout pointers; it does
not copy 1024 bytes.

`CotD_Mode23_pointer_flip.patch` is retained here only as the earlier reference
implementation. It should not be applied manually for the normal DoomWireframe
build.
