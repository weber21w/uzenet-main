# Pass 70: bounded D3thAdd3r frames and black title handoff

The D3thAdd3r reveal/hold/reverse animation contains 18 valid steps, but its
loop incorrectly ran 22 times. The reverse-frame expression consequently
requested resource frames 255, 254, 253, and 252 after the real seven-frame
sequence, displaying unrelated sector addresses as corrupted tiles.

The sequence length is now derived from the seven resource frames and stops
after the valid reverse tail `5,4,3,2,1,0`. The completed animation remains
unchanged in VRAM while the palette fades fully to black. Only then is the
screen replaced with ROM blank tiles and the title cache allowed to reuse
`ram_tiles[]`.

The EX intro now returns while still black. `main()` draws the complete title
screen first and begins its fade-in afterward, so neither a blank screen nor
reused logo tiles can be exposed during the handoff.
