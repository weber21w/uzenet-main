from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'tests/test_netplay.c';s=p.read_text().replace('    CN_Init(a,0);for(unsigned i=0;i<CN_LOCAL_QUEUE;', '''    /* Packed curse counts must not leak credit between the two players. */
    CN_Init(a,0);
    for(unsigned i=0;i<15;i++) { CN_Offer(a,0,0,1);CN_Offer(a,1,0,1); }
    for(unsigned p=0;p<2;p++) for(unsigned i=0;i<15;i++) assert(CN_Accept(a,p,1u<<10));
    assert(!CN_Accept(a,1,1u<<10));
    CN_Init(a,0);
    for(unsigned i=0;i<16;i++) CN_Offer(a,0,0,1);
    assert(a->failed);
    CN_Init(a,0);for(unsigned i=0;i<CN_LOCAL_QUEUE;''');p.write_text(s)
p=r/'tools/check_network_avr.py';s=p.read_text().replace("    stacks=[a.command('STACK_PROBE') for a in apis]", "    assert all(a.memory('SRAM',symbols['songStalls'],2)==bytes(2) for a in apis), 'Music underrun during network play'\n    stacks=[a.command('STACK_PROBE') for a in apis]").replace('hardware_tested=False,local_moveahead_ticks=', 'hardware_tested=False,music_underruns=0,local_moveahead_ticks=');p.write_text(s)
p=r/'README.md';s=p.read_text().replace('- `default/ColumnsNet.uze`: local VERSUS and two-console UZENET.', '- `default/COLUNET.UZE`: local VERSUS and two-console UZENET, including music.\n  `default/ColumnsNet.uze` is an identical build alias; use **COLUNET.UZE** on SD.');s=s.replace('Use two consoles running the same `ColumnsNet.uze`','Use two consoles running the same `COLUNET.UZE`');s=s.replace('make                 # default/ColumnsNet.uze','make                 # default/COLUNET.UZE (+ identical ColumnsNet.uze alias)').replace('python3 tools/check_network_avr.py','python3 tools/check_network_avr.py\npython3 tools/check_music_avr.py');s=s.replace('The network build uses 58,684 flash bytes and 3,831 static SRAM bytes.', 'The network build uses 55,232 flash bytes and 3,840 static SRAM bytes.');pos=s.index('## Build (Ubuntu WSL)');s=s[:pos]+'''## SPI RAM music

The network ROM uses the existing kernel `MUSIC_ENGINE=STREAM`,
`STREAM_MUSIC_RAM=1` consumer with a **24-byte ring (23 usable)**. The converter
reports 21 bytes in the largest original tick; tempo-aware validation finds a
22-byte burst at maximum speed. A 12-byte ring would stretch those events.
`STREAM_MUSIC_DEBUG` keeps an underrun counter for AVR verification.

Both original songs are converted by the bundled upstream `mconvert` tool.
The 6,144-byte sector-aligned music pack is appended to the UZE at byte 61,952.
At boot, Petit FatFs opens **COLUNET.UZE**, validates the pack CRC, loads it into
SPI RAM bank 0, and verifies the SPI copy. This requires the standard 128-KiB
SPI RAM expansion and the complete UZE on SD (the browser/emulator provides
those devices virtually). Missing RAM, a missing/misnamed/truncated bundle, or
corrupt data disables music; the game and sound effects remain usable.

The FAT object and 512-byte boot buffer temporarily use unused RAM tiles; neither
remains allocated during gameplay. A post-VSync callback fills the ring from
SPI RAM only. Loop boundaries are handled by the producer, so no SD reads occur
during play and no large look-ahead buffer is needed. Instruments, waveforms and
PCM sound effects remain in flash. The offline ROM keeps its original flash music.

Moving 8,085 song bytes out of flash recovers **3,452 bytes net** after adding the
loader and STREAM support, leaving **6,208 bytes** below the bootloader limit for
future title graphics and code. Network queues retain their original capacities.
To fit SRAM, startup borrows an idle receive queue, curse credits use independent
four-bit counters (overflow is rejected), and off-screen-checked debris X positions
use eight bits. Unused global sections are discarded with `-fno-common`.

'''+s[pos:];p.write_text(s)
