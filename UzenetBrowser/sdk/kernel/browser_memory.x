/* Keep fixed Mode 748 workspaces outside C globals and the foreground stack.
 * AVR ELF SRAM addresses include the 0x800000 data-space marker. */
SECTIONS
{
  .browser_video 0x800f00 (NOLOAD) :
  {
    __browser_video_start = .;
    . += 0x120;
    __browser_video_end = .;
  }
}
INSERT AFTER .bss;
ASSERT(__bss_end <= 0x800d00,
       "Browser globals exceed SRAM budget; preserve 512 bytes of main stack");
ASSERT(__stack == 0x0eff,
       "Link with --defsym=__stack=0x0eff to protect Mode 748 workspaces");
