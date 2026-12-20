# Pass 190 - conservative SD -> SPI RAM recovery baseline

Pass189 had accumulated too many variables between the already-working Mode-18
scroll/sprite renderer and the first useful byte copied from SD: a permissive
fixed-address Bootloader call, F_CPU/2 FAT-sector reads, a ~944 KiB transfer,
final-only verification, and a chainload.

Pass190 narrows the problem back to the actual storage contract.

## Changes

- Restore the Bootloader 5.0.06+ signature/version check as a hard gate before
  any fixed 0xF0xx API entry is called. Pass188 intentionally called
  `BL_FAT_Init` even when the signature check failed; that can execute unrelated
  flash on an old, shifted, or emulator-provided loader and appear as a hard
  black-screen hang.
- Disable the optimistic F_CPU/2 FAT read path for this recovery pass. All file
  reads and FAT traversal use the normal `MBFS_Read_Sector()` /
  `MBFS_Next_Sector()` wrappers, which select the SD-safe SPI rate before the
  resident Bootloader routine and restore maximum SPI rate afterward.
- Limit each foreground copy step to 16 sectors before returning to a real
  video field.
- Add an immediate first-sector source check. The first sector read from outer
  UZE sector 242 must begin with `M18AD4L2`. Failure is diagnostic 6 and means
  file lookup / seek / SD read is wrong before SPI RAM is written.
- Add an immediate first-sector SPI-RAM readback. After writing that sector to
  bank 2, the same marker is read back through the SPI-RAM API. Failure is
  diagnostic 7 and proves the SD data was correct but the SPI-RAM transfer is
  not.
- Retain the existing full-image head/tail verification and Mode-1 parent
  timing from pass189. Scrolling, sprites, Mode-18 rendering, and the child ROM
  are unchanged.

## Fatal diagnostic counts

The fatal screen still shows the low five bits of the diagnostic as white tiles
on row 0. Relevant storage codes are now:

- 1: compatible Bootloader5 API signature absent
- 2: 64-bank SPI RAM probe failed
- 3: `RCPROAM.UZE` not found in root
- 4: FAT/SD sector read or traversal failed
- 5: final SPI-RAM head/tail verification failed
- 6: sector 242 did not contain the expected audio header in the 512-byte SD buffer
- 7: the correct first sector was read from SD but did not read back from SPI RAM
- 0x20 + N: resident FAT initialization returned error N

This pass deliberately favors a slower known-safe transfer. Once code 6/7 is
passed on hardware and the child boots again, the fast path can be reintroduced
as a separate optimization rather than being part of storage bring-up.
