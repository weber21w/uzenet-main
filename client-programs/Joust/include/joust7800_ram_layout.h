#ifndef JOUST7800_RAM_LAYOUT_H
#define JOUST7800_RAM_LAYOUT_H

#if JOUST_PACKED_BIRD_FLAGS
#if JOUST_TRIM_TITLE_RAM
#include "joust7800_native_ram_layout.h"
#else
#include "joust7800_packed_ram_layout.h"
#endif
#else
/* Original addresses stay visible to translated code. Each live interval is
 * packed once, preserving aliases and contiguous RP() spans. MARIA dynamic
 * display lists/render queues and HSC cartridge RAM are intentionally absent.
 * End addresses are exclusive. Update native parity tests when changing this. */
#define JOUST_COMPACT_RAM_REGIONS(X) \
	X(0x000Cu, 0x000Fu, 0u) \
	X(0x0034u, 0x0001u, 15u) \
	X(0x003Cu, 0x0001u, 16u) \
	X(0x0040u, 0x00BEu, 17u) \
	X(0x014Au, 0x005Eu, 207u) \
	X(0x0280u, 0x0003u, 301u) \
	X(0x1A13u, 0x0008u, 304u) \
	X(0x1A6Du, 0x0009u, 312u) \
	X(0x1C30u, 0x000Au, 321u) \
	X(0x1C82u, 0x0014u, 331u) \
	X(0x1D43u, 0x0004u, 351u) \
	X(0x1D96u, 0x0001u, 355u) \
	X(0x1DF0u, 0x0001u, 356u) \
	X(0x1E4Bu, 0x0001u, 357u) \
	X(0x1EA5u, 0x0001u, 358u) \
	X(0x1EFFu, 0x0001u, 359u) \
	X(0x1F4Cu, 0x0018u, 360u) \
	X(0x1FA2u, 0x0018u, 384u) \
	X(0x1FC1u, 0x0014u, 408u) \
	X(0x1FD7u, 0x0014u, 428u) \
	X(0x1FF2u, 0x0014u, 448u) \
	X(0x2010u, 0x002Cu, 468u) \
	X(0x2100u, 0x0020u, 512u) \
	X(0x2200u, 0x00EFu, 544u) \
	X(0x2308u, 0x004Bu, 783u) \
	X(0x2360u, 0x0019u, 858u) \
	X(0x237Au, 0x005Bu, 883u) \
	X(0x23DAu, 0x0051u, 974u) \
	X(0x2659u, 0x009Bu, 1055u) \
	X(0x27CEu, 0x0001u, 1210u) \
	X(0x0253u, 0x0001u, 1211u) \
	X(0x026Cu, 0x0001u, 1212u)

#define JOUST_COMPACT_RAM_BYTES 1213u

#endif /* unpacked layout */
#endif
