
;
; Mode 80 tileset; 17 cycles wide, 8 pixels tall, 10036 words
;


#include <avr/io.h>
#define  PIXOUT _SFR_IO_ADDR(PORTC)
#define  M80_CODEBLOCK_SIZE 4
#define  M80_TILE_CYCLES 17


.global m80_tilerows
.global m80_tilerow_0
.global m80_tilerow_1
.global m80_tilerow_2
.global m80_tilerow_3
.global m80_tilerow_4
.global m80_tilerow_5
.global m80_tilerow_6
.global m80_tilerow_7


.section .text

;
; Note: Due to the inadequacy of the compiler, it is not possible to
; resolve addresses here. This array so provides relative offsets only
; (high byte) to m80_tilerow_0.
;

m80_tilerows:
	.byte 0x00
	.byte 0x06
	.byte 0x0B
	.byte 0x10
	.byte 0x15
	.byte 0x1A
	.byte 0x1F
	.byte 0x23
.balign 2



.section .text.Aligned512
.balign 512


m80_tilerow_0:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+814
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+254
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+246
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+2050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2282
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+2292
	rjmp  .+2000
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2266
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+758
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+750
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+742
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+734
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2256
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+2266
	rjmp  .+6
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+1990
	rjmp  .+1950
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1134
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2194
	out   PIXOUT,  r3
	movw  ZL,      r0
	out   PIXOUT,  r2
	rjmp  .+1198
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-98
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2250
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+2080
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+1086
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+1214
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+638
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2240
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2202
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2194
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+606
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+598
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+590
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+582
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2074
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1630
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+558
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+1988
	rjmp  .+126
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1992
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+2152
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1694
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+518
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1678
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+2146
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2104
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+2144
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+478
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+470
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+462
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+454
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+446
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2102
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1598
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+1860
	rjmp  .+1672
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-138
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-146
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+2076
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1454
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1930
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1438
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-186
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+926
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+350
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+342
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+38
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+326
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1962
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+1828
	rjmp  .+1592
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-250
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1980
	rjmp  .+1586
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1988
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1826
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+54
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1326
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1318
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1794
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1954
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1778
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1752
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+1948
	rjmp  .+14
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1942
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .+1514
	rjmp  .+1502
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1906
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1350
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1876
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1334
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1860
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-402
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+574
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1850
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+1870
	rjmp  .+1530
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+1862
	rjmp  .+1558
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1826
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .+1434
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1158
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1772
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1838
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1756
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1562
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+54
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1690
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+38
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+1796
	rjmp  .+1498
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+22
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1782
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+6
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1546
	rjmp  .+14
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-10
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+1748
	rjmp  .+22
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1584
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1630
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+1724
	rjmp  .+1256
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1636
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-58
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-66
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-74
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-82
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-90
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-98
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-106
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1496
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-122
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-130
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-138
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-146
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-154
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-162
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1598
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1432
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1588
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-226
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-202
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1338
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1562
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1570
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-786
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1538
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1552
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1352
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-266
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-826
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1498
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1512
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1482
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-858
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1488
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1394
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1478
	rjmp  .+1190
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1458
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-346
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1458
	rjmp  .+1196
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-914
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1410
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1424
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-938
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1408
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1378
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1306
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1298
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-426
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1382
	rjmp  .+6
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+1042
	rjmp  .+1118
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1368
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1362
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1330
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1322
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1314
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1306
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-714
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+558
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1034
	rjmp  .+6
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1026
	rjmp  .+1048
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1080
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-538
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-546
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1206
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1198
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1238
	rjmp  .+1026
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-578
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-586
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+756
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+766
	out   PIXOUT,  r3
	movw  ZL,      r0
	out   PIXOUT,  r2
	rjmp  .+776
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+992
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+984
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+976
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1194
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-650
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-658
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1170
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1162
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-682
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1146
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1138
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+904
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-714
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+888
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+880
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-738
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+864
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-754
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+848
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+840
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1058
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-794
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1034
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-810
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1018
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-826
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1002
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+768
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+986
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-858
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-866
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+962
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+728
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-890
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-898
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+930
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+696
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+688
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-930
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-938
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-946
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+886
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+886
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-978
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-986
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-994
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1002
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1010
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1018
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1026
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1034
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-610
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+118
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+110
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+214
	rjmp  .+468
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1074
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1082
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+458
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+70
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1106
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+496
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+734
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+548
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1266
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+464
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+456
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1162
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+348
	rjmp  .+38
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1178
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1186
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1914
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+660
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+228
	rjmp  .+424
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1218
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1226
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	ijmp
	nop
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	ijmp
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1594
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r2
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ijmp
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1560
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	add   ZH,      r19
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	rjmp  .
	nop
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1192
	add   ZH,      r19
	out   PIXOUT,  r2
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	rjmp  .
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1198
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	rjmp  .-320
	out   PIXOUT,  r2
	rjmp  .
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	rjmp  .
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	rjmp  .-222
	rjmp  .
	rjmp  .
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	rjmp  .
	out   PIXOUT,  r3
	rjmp  .-132
	out   PIXOUT,  r3
	rjmp  .
	nop
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	rjmp  .
	rjmp  .
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	rjmp  .
	nop
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-18
	nop
	out   PIXOUT,  r2
	rjmp  .-1702
	out   PIXOUT,  r2
	rjmp  .
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	rjmp  .
	rjmp  .-72
	out   PIXOUT,  r2
	rjmp  .-6
	nop
	out   PIXOUT,  r3
	rjmp  .-68
	rjmp  .
	out   PIXOUT,  r2
	rjmp  .-130
	rjmp  .
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	rjmp  .
	out   PIXOUT,  r3
	rjmp  .-264
	out   PIXOUT,  r2
	rjmp  .-300
	out   PIXOUT,  r3
	rjmp  .-34
	out   PIXOUT,  r3
	rjmp  .-1374
	out   PIXOUT,  r3
	rjmp  .-610
	rjmp  .-236
	rjmp  .
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-56
	rjmp  .
	nop
	out   PIXOUT,  r2
	rjmp  .-550
	rjmp  .
	nop
	out   PIXOUT,  r3
	rjmp  .-558
	nop
	out   PIXOUT,  r2
	rjmp  .-170
	rjmp  .
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	out   PIXOUT,  r2
	rjmp  .
	add   ZH,      r19
	out   PIXOUT,  r3
	out   PIXOUT,  r2
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	rjmp  .-444
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	rjmp  .
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r3
	rjmp  .-34
	rjmp  .-492
	out   PIXOUT,  r2
	rjmp  .
	rjmp  .
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	rjmp  .
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	rjmp  .
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	rjmp  .
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-438
	out   PIXOUT,  r2
	rjmp  .-414
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r3
	rjmp  .-608
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	rjmp  .-770
	out   PIXOUT,  r2
	rjmp  .-728
	out   PIXOUT,  r3
	rjmp  .-538
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	rjmp  .-690
	out   PIXOUT,  r3
	rjmp  .
	nop
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+2048

m80_tilerow_1:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2258
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-550
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1210
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1218
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-772
	rjmp  .-2274
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1130
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-620
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2314
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2322
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-782
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-376
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-226
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-218
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-384
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-216
	out   PIXOUT,  r3
	rjmp  .-380
	out   PIXOUT,  r3
	rjmp  .+1948
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-584
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-598
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-854
	nop
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-252
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-256
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-244
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2434
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-240
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-902
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-878
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-886
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-268
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2482
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-610
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-812
	nop
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-490
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2514
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1954
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1080
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-920
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2114
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-342
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-944
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-926
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-372
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-380
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-976
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-992
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2610
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2618
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2626
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-814
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-460
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1212
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-942
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-950
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-458
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-922
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1206
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-802
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-990
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-818
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1078
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1086
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1128
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2746
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-946
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1144
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1054
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1260
	rjmp  .+1676
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-574
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1310
	rjmp  .+1732
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1384
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-598
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-606
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1342
	rjmp  .-1618
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1118
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1232
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1030
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1440
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1208
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-654
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1148
	rjmp  .+1676
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-708
	rjmp  .-3314
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-686
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-724
	rjmp  .-658
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-702
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1206
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1030
	rjmp  .+1700
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1222
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-764
	rjmp  .-1412
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1238
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-780
	rjmp  .-1670
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1134
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1060
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1342
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1336
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1392
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1492
	rjmp  .-3210
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3018
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1382
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3034
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1384
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1238
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3066
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-920
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3082
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1432
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3098
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3106
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1456
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1512
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3130
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3138
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3146
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3154
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3162
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3170
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3178
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1500
	rjmp  .-3498
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3194
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3202
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3210
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3218
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3226
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3234
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1434
	rjmp  .-2890
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1640
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1678
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1038
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1774
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1798
	rjmp  .-1762
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3290
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3298
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1590
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3314
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3322
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1720
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3338
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1630
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3354
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3362
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3370
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1662
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3386
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1876
	rjmp  .-1706
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1158
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3410
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3418
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1338
	rjmp  .-1644
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1718
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3442
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3450
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1742
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3466
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3474
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2314
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3490
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1888
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2056
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1678
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1904
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1596
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3538
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3546
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3554
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3562
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3570
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3578
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1750
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1440
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3602
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3610
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3618
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1730
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1738
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3642
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1616
	rjmp  .-1932
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1878
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1616
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1606
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+626
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2080
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2088
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2096
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1878
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3722
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3730
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1902
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1910
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3754
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1926
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1934
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2168
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3786
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2184
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2192
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3810
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2208
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3826
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2224
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2232
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2014
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2022
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3866
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2038
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3882
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2054
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3898
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2070
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2304
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2086
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3930
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3938
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2110
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2344
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3962
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3970
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2142
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2376
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2384
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4002
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4010
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4018
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2186
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2186
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4042
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4058
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4066
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4074
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4090
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1810
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3674
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3682
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1940
	rjmp  .+536
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1948
	rjmp  .-2288
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2480
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1858
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2490
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2056
	rjmp  .-2458
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1988
	rjmp  .-2430
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3114
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2576
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1820
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-2516
	rjmp  .-2440
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2258
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2608
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2616
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2276
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2624
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1962
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2602
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+64
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+74
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2002
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2010
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	ijmp
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	nop
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .-2548
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r2
	rjmp  .-3154
	nop
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r2
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ijmp
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	nop
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r2
	rjmp  .
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-4090
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .-2958
	nop
	out   PIXOUT,  r3
	rjmp  .-3094
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r2
	rjmp  .-3032
	nop
	out   PIXOUT,  r3
	rjmp  .-3402
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2498
	out   PIXOUT,  r3
	rjmp  .-3120
	nop
	out   PIXOUT,  r3
	rjmp  .-3154
	out   PIXOUT,  r3
	rjmp  .-1464
	out   PIXOUT,  r3
	rjmp  .-2972
	out   PIXOUT,  r2
	rjmp  .-2968
	out   PIXOUT,  r3
	rjmp  .-2508
	out   PIXOUT,  r2
	rjmp  .
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2954
	out   PIXOUT,  r3
	rjmp  .-3276
	out   PIXOUT,  r2
	rjmp  .
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2950
	rjmp  .-2954
	rjmp  .-154
	out   PIXOUT,  r3
	rjmp  .-2602

m80_tilerow_2:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2530
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2606
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-262
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3778
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1962
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3340
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3698
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3294
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-292
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2754
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-524
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3376
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2760
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3642
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3118
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2050
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3128
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3674
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3150
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2812
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2816
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3212
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2706
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2226
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3198
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3438
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3206
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3376
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-434
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3432
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3540
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2178
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2786
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2178
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-696
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4034
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-494
	nop
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-3278
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3954
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3024
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3494
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3338
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3636
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3552
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2882
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2890
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2898
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3614
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2274
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-566
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3554
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3562
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3146
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3482
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3490
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3438
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3550
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3558
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3638
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3646
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3092
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2362
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3734
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2362
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-682
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-684
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3134
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3594
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3150
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3712
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3720
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3626
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3678
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3792
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3590
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1062
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3768
	out   PIXOUT,  r3
	rjmp  .-758
	out   PIXOUT,  r2
	rjmp  .-3812
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-748
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3734
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3246
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3750
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3262
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-3824
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3880
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3782
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3888
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3798
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-868
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1116
	rjmp  .-954
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-838
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3902
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3348
	rjmp  .+30
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3952
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3952
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3290
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3778
	rjmp  .-3952
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3392
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3400
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2722
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4070
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2738
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3976
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1210
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3448
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3972
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4002
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3462
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4072
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2682
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2690
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3890
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-1006
	rjmp  .+1286
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1290
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1004
	rjmp  .-1172
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2554
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2506
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3974
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-1292
	rjmp  .-3796
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-4054
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-4062
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-4070
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2850
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3994
	rjmp  .-4094
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1080
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1084
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3538
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1092
	rjmp  .+1302
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-4082
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-4070
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2970
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3664
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3672
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3680
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3688
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3010
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3018
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3026
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3034
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2538
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2546
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2554
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1300
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1216
	rjmp  .-3982
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3026
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2794
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1238
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3170
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3178
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3186
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3730
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2602
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2386
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3860
	rjmp  .+1098
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2402
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2874
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3854
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1320
	rjmp  .+62
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1340
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1360
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3896
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2714
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3290
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2698
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3122
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-1380
	rjmp  .-4012
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1398
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4000
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1432
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3882
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3890
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2066
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2074
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1456
	rjmp  .+990
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3998
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-4006
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1754
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1744
	out   PIXOUT,  r3
	movw  ZL,      r0
	out   PIXOUT,  r2
	rjmp  .-1734
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1520
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1528
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2138
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1526
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3994
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2162
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1524
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1558
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2154
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1548
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1582
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2210
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4058
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1624
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1632
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1648
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2218
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1664
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1624
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1662
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1636
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2226
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1636
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2274
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1668
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2290
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1668
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2306
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1734
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2322
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2330
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1758
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1736
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1744
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2362
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1790
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2378
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1824
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2394
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2402
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2410
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2458
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1792
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2434
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2442
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2450
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2458
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2466
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2474
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2482
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1854
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1862
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1870
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3034
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3042
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1890
	rjmp  .+512
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2166
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3474
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2522
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2570
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1942
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3962
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+96
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2320
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2048
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2618
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2068
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1372
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2642
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2650
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3946
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2478
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2112
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2046
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2690
	nop
	out   PIXOUT,  r2
	rjmp  .-2244
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r2
	rjmp  .-38
	out   PIXOUT,  r2
	rjmp  .
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1288
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	add   ZH,      r19
	ijmp
	out   PIXOUT,  r2
	rjmp  .-1328
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1336
	out   PIXOUT,  r3
	rjmp  .-2476
	out   PIXOUT,  r3
	rjmp  .
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r3
	rjmp  .-514
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2646
	out   PIXOUT,  r2
	rjmp  .
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	rjmp  .
	rjmp  .-2734
	out   PIXOUT,  r2
	rjmp  .
	rjmp  .-2666
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	rjmp  .
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	rjmp  .
	rjmp  .
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2582
	rjmp  .-2730
	rjmp  .-2718
	rjmp  .
	nop
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .+2070
	rjmp  .-3070

m80_tilerow_3:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3210
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3738
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1322
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1202
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1338
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1218
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1226
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-226
	rjmp  .+324
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-356
	rjmp  .-178
	out   PIXOUT,  r2
	rjmp  .-358
	out   PIXOUT,  r2
	rjmp  .-82
	out   PIXOUT,  r3
	rjmp  .-344
	out   PIXOUT,  r2
	rjmp  .+1994
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-602
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-496
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-2674
	rjmp  .-2784
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-270
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-272
	rjmp  .+102
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1434
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1442
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2788
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-288
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-278
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3208
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3386
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2832
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2836
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2844
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1514
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1522
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-2994
	rjmp  .-2814
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1538
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2066
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2074
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3466
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-644
	rjmp  .+110
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3482
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2228
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-388
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3336
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2154
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3522
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-416
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2976
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1642
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2918
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3562
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1666
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3578
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3008
	rjmp  .+244
	out   PIXOUT,  r3
	rjmp  .-470
	out   PIXOUT,  r2
	rjmp  .-3432
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3040
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-646
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-476
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2364
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3642
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3650
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1986
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-548
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-508
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3674
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3682
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-576
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3698
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-564
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3152
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1008
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2468
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-628
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3714
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-582
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-586
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-594
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-600
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1882
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3232
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-660
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-980
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-704
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3422
	out   PIXOUT,  r3
	rjmp  .-710
	rjmp  .-3698
	rjmp  .+1464
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-662
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-740
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-678
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-756
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3300
	rjmp  .-3408
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3320
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-710
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3412
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+1346
	rjmp  .+1460
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-716
	rjmp  .+1458
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3336
	rjmp  .-3744
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-732
	rjmp  .-3572
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-660
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3384
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3392
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-782
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3978
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2426
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-920
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-822
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-722
	rjmp  .+1530
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-838
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-762
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-762
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1310
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3488
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-746
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2804
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3512
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-1330
	rjmp  .-3796
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-1318
	rjmp  .-1122
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+1154
	rjmp  .+62
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-934
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-842
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2330
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-802
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3576
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-874
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2892
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+1090
	rjmp  .-1014
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3798
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-998
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2314
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-916
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-730
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1068
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-746
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2964
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-906
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-970
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1070
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2698
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2706
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2714
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2722
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1110
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1118
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1126
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1134
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3760
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3768
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3776
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3084
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-522
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1248
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1228
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1604
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+866
	rjmp  .-1414
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+858
	rjmp  .-1370
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+850
	rjmp  .+78
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1138
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1146
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1246
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1254
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1262
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1122
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1194
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-3830
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3212
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+590
	rjmp  .+1218
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2930
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3936
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .+746
	rjmp  .-3936
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1242
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-1750
	rjmp  .-2554
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+782
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+792
	rjmp  .+854
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1506
	rjmp  .-1114
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3976
	rjmp  .-970
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2658
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2666
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+754
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+746
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1764
	rjmp  .-1412
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1330
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1766
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1758
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1748
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+702
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4080
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4088
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4096
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4086
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1202
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+672
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1548
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+664
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1564
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1572
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+640
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+624
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1266
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+608
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+600
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1290
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+584
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1306
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+568
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+560
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+560
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1532
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1540
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1354
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1362
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1564
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1378
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1386
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1394
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+488
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1410
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1418
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+464
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+448
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+440
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1450
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+432
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+416
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+408
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1482
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1490
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1498
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1074
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1074
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1522
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1530
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1538
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1546
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1554
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1562
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+288
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+280
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+272
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+264
	out   PIXOUT,  r3
	rjmp  .-2086
	out   PIXOUT,  r3
	rjmp  .-1962
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1902
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1980
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2200
	nop
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2314
	nop
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+264
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1942
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3226
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+216
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+238
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1956
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+192
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+184
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+152
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1714
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+208
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+152
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1738
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2076
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2220
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+172
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+88
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1778
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	nop
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1460
	out   PIXOUT,  r3
	rjmp  .-64
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	rjmp  .-84
	out   PIXOUT,  r2
	rjmp  .-2268
	nop
	out   PIXOUT,  r2
	rjmp  .-94
	nop
	out   PIXOUT,  r3
	rjmp  .-100
	nop
	out   PIXOUT,  r2
	rjmp  .-110
	out   PIXOUT,  r3
	rjmp  .
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1484
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	rjmp  .-2578
	out   PIXOUT,  r2
	rjmp  .
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	add   ZH,      r19
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	add   ZH,      r19
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r2
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ijmp
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2652
	out   PIXOUT,  r3
	rjmp  .-2558
	nop
	out   PIXOUT,  r3
	rjmp  .-334
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	nop

m80_tilerow_4:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2298
	out   PIXOUT,  r3
	rjmp  .-2790
	out   PIXOUT,  r2
	rjmp  .-3084
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-372
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2684
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2692
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3906
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3914
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-2786
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2916
	nop
	out   PIXOUT,  r2
	rjmp  .-2918
	out   PIXOUT,  r2
	rjmp  .-556
	out   PIXOUT,  r3
	rjmp  .-2904
	out   PIXOUT,  r3
	rjmp  .+1236
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-284
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-2826
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-468
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-172
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2832
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1394
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-190
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-196
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2848
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-204
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-196
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-616
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1874
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-244
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-640
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2836
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2872
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-218
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-164
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2900
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-616
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2554
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-186
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2570
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1530
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-628
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-616
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-482
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2610
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2812
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-250
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-704
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-760
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2650
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2658
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2666
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2868
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-842
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-808
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2994
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2866
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1666
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2882
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3022
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-492
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3038
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2914
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2762
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2770
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-844
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2786
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-548
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-426
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-618
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1898
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3126
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2978
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3142
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3208
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3216
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3158
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3166
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1000
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3220
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3364
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3264
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3206
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1416
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3222
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3296
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-950
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3352
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2506
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1088
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3270
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1056
	rjmp  .-3434
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-980
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1352
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1128
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1112
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3220
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2418
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1160
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3058
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3066
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2466
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3382
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3234
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3298
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2058
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3472
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3322
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3430
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1256
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3306
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1224
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1280
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+1202
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3470
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3478
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3494
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3402
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3568
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3580
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1344
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3434
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1112
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1236
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1328
	rjmp  .+6
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1054
	rjmp  .-3710
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3548
	rjmp  .+1380
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-906
	rjmp  .-3712
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1408
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1052
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3306
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3606
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1110
	rjmp  .-3612
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3530
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2290
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2738
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2746
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2754
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2762
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3522
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2338
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2346
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2354
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1528
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1536
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1544
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2514
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3626
	rjmp  .-3770
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3746
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3772
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-3898
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3766
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3774
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3782
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3698
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3706
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1302
	rjmp  .+1096
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3814
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3822
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3682
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3904
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1672
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+828
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1688
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1704
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3886
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3802
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3902
	out   PIXOUT,  r3
	rjmp  .-3966
	out   PIXOUT,  r2
	rjmp  .-1814
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3626
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3634
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3836
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3794
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3818
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1632
	rjmp  .+6
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1622
	rjmp  .-3960
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2754
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3990
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3998
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1568
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1558
	out   PIXOUT,  r3
	movw  ZL,      r0
	out   PIXOUT,  r2
	rjmp  .-1548
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1848
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3306
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3314
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+436
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3138
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3338
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+412
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1896
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+396
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3178
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3186
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3386
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3394
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+586
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3842
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3850
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+562
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3866
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3874
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+538
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+534
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4042
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+518
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3914
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+518
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+494
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3938
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+494
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3954
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3962
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3970
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3978
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2914
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+426
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+418
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2938
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4018
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4026
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3602
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+378
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4050
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4058
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3634
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3634
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4090
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3018
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3026
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3034
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2264
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2272
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2280
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2288
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2296
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3042
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2390
	rjmp  .+2728
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3058
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+186
	out   PIXOUT,  r3
	rjmp  .+254
	out   PIXOUT,  r2
	rjmp  .+214
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3130
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3090
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3138
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2344
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2328
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3330
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2368
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2376
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3186
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3738
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3202
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2408
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2386
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .+162
	rjmp  .+328
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2232
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3962
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2472
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3258
	nop
	out   PIXOUT,  r3
	rjmp  .
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .-3360
	out   PIXOUT,  r2
	rjmp  .
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2542
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-112
	nop
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	ijmp
	out   PIXOUT,  r3
	out   PIXOUT,  r2
	rjmp  .
	add   ZH,      r19
	out   PIXOUT,  r3
	out   PIXOUT,  r2
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2472
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2740
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	add   ZH,      r19
	ijmp
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2422
	out   PIXOUT,  r2
	rjmp  .-1382
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	out   PIXOUT,  r3
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .-1460
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2986
	out   PIXOUT,  r3
	rjmp  .
	nop
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r2
	rjmp  .
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp

m80_tilerow_5:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3778
	out   PIXOUT,  r3
	rjmp  .-418
	out   PIXOUT,  r2
	rjmp  .-3802
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-172
	rjmp  .+6
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-2952
	rjmp  .-2994
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-2960
	rjmp  .+126
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-3978
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3306
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2668
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-106
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-212
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-468
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-478
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2708
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-3056
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-138
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3378
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-124
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-826
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3144
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3930
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-2764
	rjmp  .-3146
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+1878
	rjmp  .-3116
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-3176
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+1866
	rjmp  .-406
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2804
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-320
	rjmp  .+1892
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2820
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3140
	rjmp  .+14
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4034
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-600
	rjmp  .-728
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2114
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1820
	rjmp  .+1858
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4034
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4042
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4050
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2772
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1890
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2916
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-654
	rjmp  .+14
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4090
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3244
	rjmp  .-664
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3252
	rjmp  .-844
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2828
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3320
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1732
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-346
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1716
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-582
	rjmp  .-398
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3462
	rjmp  .-3348
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3368
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1938
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1946
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1834
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1962
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3078
	rjmp  .-3390
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3416
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1986
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1802
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1620
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1612
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3456
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-458
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-2978
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-490
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-346
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2058
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-862
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3182
	rjmp  .+1630
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-662
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-886
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+1528
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3214
	rjmp  .+1616
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2114
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3560
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-394
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-718
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-942
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2154
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-780
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3710
	rjmp  .+1598
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+1448
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-976
	rjmp  .+1614
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-990
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2202
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3648
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3758
	rjmp  .+6
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+1380
	rjmp  .-1136
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-482
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3782
	rjmp  .+1602
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3688
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-1054
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+1356
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-490
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3720
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-738
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-746
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-754
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2122
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-902
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2330
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1108
	rjmp  .+1520
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-642
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+1272
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-4082
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1166
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3816
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2042
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3348
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3840
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1358
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2418
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3966
	rjmp  .+1446
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-594
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-602
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+1176
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2114
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1234
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1244
	rjmp  .+1412
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-3872
	rjmp  .-1192
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-738
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1060
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3968
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+1144
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-3466
	rjmp  .+46
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3968
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3612
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-994
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2554
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1144
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1340
	rjmp  .-1492
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-874
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2394
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2402
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2410
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2418
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3694
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-922
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-930
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-938
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4088
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4096
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+1008
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2674
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2746
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+936
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-962
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-970
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1256
	rjmp  .-1312
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1264
	rjmp  .-2762
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1272
	rjmp  .+932
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1508
	rjmp  .+1298
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1516
	rjmp  .+14
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-890
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1304
	rjmp  .+1278
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1312
	rjmp  .+14
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3854
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3894
	rjmp  .-3828
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-930
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3756
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+864
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2626
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+848
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1376
	rjmp  .+1162
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1612
	rjmp  .-1282
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2850
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-946
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1002
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1010
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3836
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1186
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2554
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1702
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3868
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+666
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1680
	rjmp  .-1162
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1202
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1602
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1592
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+720
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+704
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+696
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+688
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+706
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+698
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+664
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+682
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+674
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+666
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1490
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1498
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1506
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+608
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1522
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1530
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+584
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+576
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1554
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+560
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+552
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+570
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1586
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+554
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1602
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+538
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+530
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1626
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+514
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1642
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1650
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+464
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+482
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1674
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1682
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+432
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+450
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+442
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+408
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1722
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+392
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1738
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1746
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1386
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1346
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1770
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1778
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1786
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1794
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1490
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1498
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1506
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1514
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1522
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1530
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-1944
	rjmp  .-1546
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1934
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3418
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2158
	rjmp  .-2404
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2148
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2110
	rjmp  .+624
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3450
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1890
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1914
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1922
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1930
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+184
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2192
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .+168
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2034
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1978
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1986
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2222
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2002
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2010
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1706
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2026
	out   PIXOUT,  r3
	rjmp  .-2556
	out   PIXOUT,  r3
	rjmp  .-2602
	out   PIXOUT,  r3
	rjmp  .
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	nop
	out   PIXOUT,  r2
	nop
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-3330
	out   PIXOUT,  r2
	rjmp  .-1910
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	nop
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	out   PIXOUT,  r2
	rjmp  .
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	rjmp  .-2636
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-72
	nop
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-1618
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	ijmp
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .-114
	nop
	out   PIXOUT,  r2
	rjmp  .-2764
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	out   PIXOUT,  r2
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r2
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .-2798
	nop
	out   PIXOUT,  r3
	rjmp  .-2806
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	movw  ZL,      r0
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	out   PIXOUT,  r3
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r2
	mul   r18,     r20
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	out   PIXOUT,  r3
	ijmp
	out   PIXOUT,  r3
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	rjmp  .-2590
	nop
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	rjmp  .-2496
	nop
	out   PIXOUT,  r2
	rjmp  .-326
	out   PIXOUT,  r2
	rjmp  .-322
	nop
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .-3736
	nop
	out   PIXOUT,  r3
	rjmp  .-346
	out   PIXOUT,  r3
	rjmp  .-2996
	nop
	out   PIXOUT,  r2
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-464
	out   PIXOUT,  r3
	rjmp  .-1276
	nop
	out   PIXOUT,  r3
	rjmp  .-3042
	nop
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	nop
	nop
	nop
	nop
	nop

m80_tilerow_6:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2546
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2034
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2546
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-130
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-138
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-146
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-154
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2602
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2610
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-2752
	rjmp  .-2836
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-458
	rjmp  .-2618
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-452
	rjmp  .-172
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-442
	rjmp  .-1434
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-202
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-204
	out   PIXOUT,  r3
	rjmp  .-3090
	out   PIXOUT,  r2
	rjmp  .-50
	out   PIXOUT,  r3
	movw  ZL,      r0
	out   PIXOUT,  r2
	rjmp  .-1498
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2066
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-2824
	rjmp  .-556
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2830
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-474
	rjmp  .-614
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3118
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2410
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-608
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-280
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-288
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2754
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2762
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2770
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2778
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2770
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-354
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2802
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-334
	rjmp  .+3876
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2818
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2902
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2634
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2936
	rjmp  .+3856
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2218
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2858
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-744
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-800
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2882
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2890
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-828
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2906
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-844
	out   PIXOUT,  r3
	movw  ZL,      r0
	out   PIXOUT,  r2
	rjmp  .-1746
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2730
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2922
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2930
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2666
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-484
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2682
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3112
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-510
	rjmp  .-3516
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2706
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-966
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-940
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-948
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1842
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3034
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-972
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-574
	rjmp  .+94
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2770
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2546
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2410
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3216
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1898
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3082
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-658
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2802
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2602
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3264
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1922
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-882
	rjmp  .-3588
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3138
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2642
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2650
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2978
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-738
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2882
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-936
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2922
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1182
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3026
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-794
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-968
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2730
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1222
	nop
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3250
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1220
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2666
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1236
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3298
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3306
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3314
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2634
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-830
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3050
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2562
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3066
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2498
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1114
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3520
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-3488
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1138
	nop
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3544
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3918
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2906
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3234
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-1368
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2578
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1010
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2802
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2554
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2698
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .-1436
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1224
	nop
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2986
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3282
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3506
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1192
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1416
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1070
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3554
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3546
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3338
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2794
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3298
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2906
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2914
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2922
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2930
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3394
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3346
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3354
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3362
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3792
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3800
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3808
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3162
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2762
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3682
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2738
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3884
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3522
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3530
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3538
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2962
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3530
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3570
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3578
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1664
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3130
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1680
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1544
	out   PIXOUT,  r3
	rjmp  .-1470
	out   PIXOUT,  r3
	rjmp  .-1692
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3138
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3968
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3642
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3066
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3338
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-2706
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3874
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3882
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1384
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3898
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3906
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3730
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-1414
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-1898
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3938
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3946
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1590
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1580
	out   PIXOUT,  r3
	movw  ZL,      r0
	out   PIXOUT,  r2
	rjmp  .-1570
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1856
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1864
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1872
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1854
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1862
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1896
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1878
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1886
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1894
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4058
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4066
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1952
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4090
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1976
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-1984
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2826
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2000
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2008
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-1990
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2858
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2006
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2874
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2022
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2030
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2898
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2046
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2914
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2922
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2096
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2078
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2946
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2954
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2128
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2110
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-2118
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2152
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2994
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2168
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3010
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3018
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3946
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3906
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3042
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3058
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4042
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4050
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4058
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4066
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4074
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4082
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4090
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3034
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-1998
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2578
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2012
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2406
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3282
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3938
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3178
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2602
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2610
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2618
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2376
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2618
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2392
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3234
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3242
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3250
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3258
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-2522
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3274
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3282
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3290
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3298

m80_tilerow_7:

	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3306
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2754
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2762
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3330
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3338
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-2128
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .-2136
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3362
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3370
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3378
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3386
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-2650
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2232
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2628
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-2632
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2274
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3434
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3442
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2280
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3458
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3466
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3546
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3482
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	ld    r18,     X+
	rjmp  .-2906
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3498
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3506
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3514
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3522
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3530
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3538
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3546
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3554
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3562
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3570
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3578
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3586
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3594
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3602
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3610
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3618
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3626
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3634
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3642
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3650
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	rjmp  .-2282
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3666
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3674
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3682
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3690
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3698
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3706
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3714
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3722
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3730
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3738
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3746
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3754
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3762
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3770
	out   PIXOUT,  r2
	out   PIXOUT,  r3
	movw  ZL,      r0
	rjmp  .-2992
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3786
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3794
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3802
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3810
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3818
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3826
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3834
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3842
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3850
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3858
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3866
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3874
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3882
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3890
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3898
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3906
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3914
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3922
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3930
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3938
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3946
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3954
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3962
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3978
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3986
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3994
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4002
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4010
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4018
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4026
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4034
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4042
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4050
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4058
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4066
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4074
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4090
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2762
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2770
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2778
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2786
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2786
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2802
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2810
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4066
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2826
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2834
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2842
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2850
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2858
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3042
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3020
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2882
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2890
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2898
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2906
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2914
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2922
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2930
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2922
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2946
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2954
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2962
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2970
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2978
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2986
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3582
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3002
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3010
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3018
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3026
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3034
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3042
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3638
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3058
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3066
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3074
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3082
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3090
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3098
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3106
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3114
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3122
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3130
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3138
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3146
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3154
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3162
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3170
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3178
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3170
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3194
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3202
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3210
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3218
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3226
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3234
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .-3760
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3250
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3258
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3266
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3274
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3282
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3290
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3298
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3306
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3314
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3322
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3330
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3274
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3266
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3354
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3362
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3370
	out   PIXOUT,  r2
	movw  ZL,      r0
	out   PIXOUT,  r3
	rjmp  .+632
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .+642
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3888
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3904
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3912
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3920
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3902
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3910
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3944
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3926
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3934
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3942
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3474
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3482
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3490
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4000
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3506
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3514
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4024
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4032
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3538
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4048
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4056
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4038
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3570
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4054
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3586
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4070
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4078
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3610
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-4094
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3626
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3634
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2452
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+396
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3658
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3666
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2484
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+364
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .+356
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2508
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3706
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2524
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3722
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3730
	out   PIXOUT,  r3
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3554
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3530
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3754
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3762
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3410
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3418
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3426
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3434
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3442
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3450
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3458
	out   PIXOUT,  r2
	ld    r18,     X+
	out   PIXOUT,  r3
	rjmp  .-3466
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3834
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3842
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3850
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3858
	out   PIXOUT,  r3
	ld    r18,     X+
	out   PIXOUT,  r2
	rjmp  .-3442
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3874
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3882
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3890
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3898
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3906
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3914
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-2732
	out   PIXOUT,  r2
	movw  ZL,      r0
	rjmp  .+152
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3938
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3946
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3954
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3962
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3970
	out   PIXOUT,  r2
	ld    r18,     X+
	rjmp  .+122
	nop
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3986
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-3994
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4002
	out   PIXOUT,  r2
	movw  ZL,      r0
	ld    r18,     X+
	rjmp  .-4010
	out   PIXOUT,  r2
	nop
	add   ZH,      r19
	ld    r18,     X+
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	movw  ZL,      r0
	out   PIXOUT,  r3
	mul   r18,     r20
	out   PIXOUT,  r2
	nop
	out   PIXOUT,  r3
	add   ZH,      r19
	out   PIXOUT,  r2
	ijmp
	out   PIXOUT,  r2
	rjmp  .
	out   PIXOUT,  r3
	movw  ZL,      r0
	add   ZH,      r19
	out   PIXOUT,  r2
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r2
	rjmp  .
	add   ZH,      r19
	mul   r18,     r20
	ijmp
	nop
	out   PIXOUT,  r3
	rjmp  .-12
	out   PIXOUT,  r3
	nop
	out   PIXOUT,  r2
	rjmp  .
	nop
	add   ZH,      r19
	ld    r18,     X+
	mul   r18,     r20
	ijmp
	out   PIXOUT,  r3
	rjmp  .
	out   PIXOUT,  r2
	rjmp  .
	movw  ZL,      r0
	add   ZH,      r19
	mul   r18,     r20
	ijmp
