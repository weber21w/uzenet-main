# Pass 165 - RAM tile chain zero-register fix

The incomplete car was not caused by RAM-tile allocation or by entries being
lost from `ram_tiles_list[]`. The visible RAM transition loop contained a
register-lifetime bug:

```asm
mul  r19,r22       ; successor RAM tile index * 64
movw r12,r0
...
cpse r18,r1        ; BUG: r1 is no longer guaranteed to be zero
```

For RAM indices 0..3, `index*64` has a zero high byte, hiding the bug. Index 4
produces 0x0100, making r1 == 1. On a contiguous 3x3 sprite rectangle this
causes the first RAM tile whose successor is index 4 to take the ROM path,
which visually looks like the first row plus the leftmost part of the second
row while the rest of the car disappears.

The outer raster shell already keeps r24 equal to zero (`clr r24` before the
first visible line and after every rendered line). Both aligned and fine-X RAM
loops now use `cpse r18,r24`. This is a one-instruction substitution, so visible
pixel timing and HSync cadence are unchanged.
