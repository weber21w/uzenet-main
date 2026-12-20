# Pass 156: removed stale edge-cache linker reference

Pass155 intentionally removed the 464-byte `rcproam_vm_edge_pixels` cache and
loads the two edge pixels directly from the prepared ROM/RAM tile pointers in
`videoModeRcProAmSpiVramKernelGlue.s`.  One legacy setup block in
`rcproam_vm_prime_frame_start` still referenced the deleted symbol, causing the
final link to fail even though the stock-VSYNC path no longer consumed it.

Pass156 removes that stale relocation.  The seven-cycle old cursor setup is
replaced by `clr r6`, `clr r7`, and five NOPs, preserving the helper's timing.
The obsolete ADPCM4 mixer extern declaration is removed as well.

The bouncing 16x16 screen-space sprite behavior from pass155 is unchanged.
