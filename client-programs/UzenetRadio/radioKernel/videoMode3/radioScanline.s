/*
 *  Uzebox Kernel - Mode 3
 *  Copyright (C) 2009 Alec Bourque
 *                2017 Sandor Zsuga (Jubatian)
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Uzebox is a reserved trade mark
*/

#if SCROLLING || !RESOLUTION_EXT || SCREEN_TILES_H != 32
#error Radio inline PCM requires non-scrolling extended 32-column Mode 3
#endif

.macro RADIO_RAM_COLUMN column, next
radio_ram_px\column:
    .if \column == 21
radio_cache20_ram_last:
    lds r16,radio_center_pixels+15
    out PIXOUT,r16
    nop
.global radio_render_pcm_third_ram
radio_render_pcm_third_ram:
    sts _SFR_MEM_ADDR(OCR2A),r15
    .else
    nop
    .endif
    ld r16,Z+
    out PIXOUT,r16
    .if \column == 6 || \column == 19
    ldd r20,Y+1
    .else
    ld r20,Y+
    .endif
    ld r16,Z+
    out PIXOUT,r16
    nop
    mul r20,r14
    ld r16,Z+
    out PIXOUT,r16
    rjmp .
    ld r16,Z+
    out PIXOUT,r16
    lpm r16,Z
    ld r16,Z+
    out PIXOUT,r16
    cpi r20,RAM_TILES_COUNT
    nop
    ld r16,Z+
    out PIXOUT,r16
    brcc .Lradio_ram_rom\@
    nop
    add r0,r4
    ld r16,Z+
    out PIXOUT,r16
    adc r1,r5
    ld r16,Z+
    movw ZL,r0
    out PIXOUT,r16
    .if \column == 6 || \column == 19
    rjmp .+0
    .endif
    rjmp radio_ram_px\next
.Lradio_ram_rom\@:
    add r0,r2
    ld r16,Z+
    out PIXOUT,r16
    adc r1,r3
    ld r16,Z+
    movw ZL,r0
    out PIXOUT,r16
    .if \column == 6 || \column == 19
    rjmp .+0
    .endif
    rjmp radio_rom_px\next
.endm

.macro RADIO_COLUMN column, next, after
radio_rom_tail\column:
    lpm r16,Z+
    out PIXOUT,r16
    add r0,r2
    lpm r16,Z+
    out PIXOUT,r16
    adc r1,r3
    movw ZL,r0
radio_rom_px\column:
    .if \column == 21
radio_cache20_rom_last:
    lds r16,radio_center_pixels+15
    out PIXOUT,r16
.global radio_render_pcm_third_rom
radio_render_pcm_third_rom:
    sts _SFR_MEM_ADDR(OCR2A),r15
    .endif
    lpm r16,Z+
    out PIXOUT,r16
    nop
    lpm r16,Z+
    out PIXOUT,r16
    .if \column == 6 || \column == 19
    ldd r20,Y+1
    .else
    ld r20,Y+
    .endif
    lpm r16,Z+
    out PIXOUT,r16
    nop
    lpm r16,Z+
    out PIXOUT,r16
    mul r20,r14
    lpm r16,Z+
    out PIXOUT,r16
    cpi r20,RAM_TILES_COUNT
    lpm r16,Z+
    out PIXOUT,r16
 .if \column == 6 || \column == 19
    brcc .Lcached_rom\@
    nop
    lpm r16,Z+
    out PIXOUT,r16
    add r0,r4
    lpm r16,Z+
    out PIXOUT,r16
    adc r1,r5
    movw ZL,r0
    rjmp radio_cached_entry\next
.Lcached_rom\@:
    lpm r16,Z+
    out PIXOUT,r16
    add r0,r2
    lpm r16,Z+
    out PIXOUT,r16
    adc r1,r3
    movw ZL,r0
    rjmp radio_cached_entry\next
.else
    brcc radio_rom_tail\next
    nop
    lpm r16,Z+
    out PIXOUT,r16
    add r0,r4
    lpm r16,Z+
    out PIXOUT,r16
    adc r1,r5
    movw ZL,r0
    RADIO_RAM_COLUMN \next,\after
.endif
.endm

/* Both cached columns have identical entry timing on RAM and ROM tiles. */
.set radio_ram_px7,radio_cached_entry7
.set radio_rom_px7,radio_cached_entry7
.set radio_ram_px20,radio_cached_entry20
.set radio_rom_px20,radio_cached_entry20
RADIO_RAM_COLUMN 0,1
RADIO_COLUMN 0,1,2
RADIO_COLUMN 1,2,3
RADIO_COLUMN 2,3,4
RADIO_COLUMN 3,4,5
RADIO_COLUMN 4,5,6
RADIO_COLUMN 5,6,7
RADIO_COLUMN 6,7,8

radio_cached_entry7:
    nop
    out PIXOUT,r24
    adiw YL,2
    lds r16,radio_center_pixels+1
    out PIXOUT,r16
.global radio_render_pcm_write
radio_render_pcm_write:
    sts _SFR_MEM_ADDR(OCR2A),r18
    lds r16,radio_center_pixels+2
    nop
    out PIXOUT,r16
.global radio_render_rx_capture
radio_render_rx_capture:
    lds r18,_SFR_MEM_ADDR(UCSR0A)
    lds r16,radio_center_pixels+3
    out PIXOUT,r16
    sbrc r18,RXC0
    lds r21,_SFR_MEM_ADDR(UDR0)
    lds r16,radio_center_pixels+4
    out PIXOUT,r16
    st X+,r21
    lds r16,radio_center_pixels+5
    out PIXOUT,r16
    or r25,r18
    nop
    cpi r20,RAM_TILES_COUNT
    lds r16,radio_center_pixels+6
    out PIXOUT,r16
    brcc .Lcache7_rom
    nop
    lds r16,radio_center_pixels+7
    out PIXOUT,r16
    rjmp radio_ram_px8
.Lcache7_rom:
    lds r16,radio_center_pixels+7
    out PIXOUT,r16
    rjmp radio_rom_px8
RADIO_RAM_COLUMN 8,9
RADIO_COLUMN 8,9,10
RADIO_COLUMN 9,10,11
RADIO_COLUMN 10,11,12
RADIO_COLUMN 11,12,13
RADIO_COLUMN 12,13,14
RADIO_COLUMN 13,14,15
RADIO_COLUMN 14,15,16
RADIO_COLUMN 15,16,17
RADIO_COLUMN 16,17,18
RADIO_COLUMN 17,18,19
RADIO_COLUMN 18,19,20
RADIO_COLUMN 19,20,21

radio_cached_entry20:
    nop
    out PIXOUT,r23
    adiw YL,2
    lds r16,radio_center_pixels+9
    out PIXOUT,r16
    lds r16,radio_center_pixels+10
    nop
    rjmp .
    out PIXOUT,r16
.global radio_render_rx_capture_second
radio_render_rx_capture_second:
    lds r23,_SFR_MEM_ADDR(UCSR0A)
    lds r16,radio_center_pixels+11
    out PIXOUT,r16
    sbrc r23,RXC0
    lds r24,_SFR_MEM_ADDR(UDR0)
    lds r16,radio_center_pixels+12
    out PIXOUT,r16
    or r25,r23
    nop
    lds r16,radio_center_pixels+13
    out PIXOUT,r16
    cpi r20,RAM_TILES_COUNT
    brcc .Lcache20_rom
    nop
    lds r16,radio_center_pixels+14
    out PIXOUT,r16
    rjmp radio_cache20_ram_last
.Lcache20_rom:
    lds r16,radio_center_pixels+14
    out PIXOUT,r16
    rjmp radio_cache20_rom_last

RADIO_RAM_COLUMN 21,22
RADIO_COLUMN 21,22,23
RADIO_COLUMN 22,23,24
RADIO_COLUMN 23,24,25
RADIO_COLUMN 24,25,26
RADIO_COLUMN 25,26,27
RADIO_COLUMN 26,27,28
RADIO_COLUMN 27,28,29
RADIO_COLUMN 28,29,30
RADIO_COLUMN 29,30,31
RADIO_COLUMN 30,31,32
RADIO_COLUMN 31,32,33

.set radio_rom_tail32,romloop
.set radio_rom_px32,romloop_px0
.set radio_ram_px33,ramloop_px0
.set radio_rom_px33,romloop_px0
