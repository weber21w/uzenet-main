# Pass 153 - absolute hot-renderer call + bouncing sprite

Pass152 exceeded AVR RCALL's +/-2048-word range at the call from the video shell
to `rcproam_vm_render_scanline_hot`. Pass153 uses absolute `CALL` instead. Since
CALL is one clock slower than RCALL, the immediately preceding wait is reduced
from 35 to 34 clocks, preserving the proven first-pixel phase and line cadence.

The 16x16 transparent test car now moves at one pixel/frame in screen space. Its
top-left bounds are X=0..224 and Y=0..208 on the 240x224 raster. It reverses at
each edge like a Pong ball. D-pad scrolling still moves the 128x128-tile track
independently underneath it; START resets only the camera.
