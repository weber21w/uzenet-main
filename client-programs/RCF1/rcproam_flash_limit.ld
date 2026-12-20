/* Augment the AVR default script without changing its section placement. */
SECTIONS
{
  ASSERT(MAX(ADDR(.text) + SIZEOF(.text),
             LOADADDR(.data) + SIZEOF(.data)) <= 61440,
         "RCF1 exceeds the 60 KiB UZE application limit (.text + .data)")
  .rcp_flash_guard (INFO) :
  {
  }
}
INSERT AFTER .data;
