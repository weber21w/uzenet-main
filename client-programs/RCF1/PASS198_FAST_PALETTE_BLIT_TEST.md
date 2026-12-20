# Pass 198 - fast palette blit workload test

Pass197 proved that merely dropping from four cars to two did not remove the
alternating black field produced by the Pass195 overrun guard. Pass198 keeps
that exact two-car workload and changes only the expensive packed-4bpp inner
loop.

`M18Blit4bppRun` is a C-callable AVR assembly helper modeled on MegaBomber's
`BlitSprite4bpp`: it reads a packed source nibble from flash, translates it
through the car palette in flash, and writes the final BBGGGRRR byte directly
to the Mode18 RAM tile. Horizontal flip is encoded in bit7 of the starting X.

The C code still performs arbitrary sprite clipping and mask-run discovery, so
this does not reduce functionality. It only removes function/address/parity
work from the per-pixel C loop. The two-car count and overrun guard remain
unchanged for a controlled hardware comparison.
