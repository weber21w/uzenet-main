SECTIONS {
 ASSERT(MAX(ADDR(.text)+SIZEOF(.text), LOADADDR(.data)+SIZEOF(.data)) <= 61440,
        "Application exceeds 60 KiB bootloader-safe flash budget")
 ASSERT(ADDR(.bss)+SIZEOF(.bss) <= 0x800f20,
        "Static SRAM leaves less than 480 bytes for stack")
 .flash_guard (INFO) : { }
}
INSERT AFTER .data;
