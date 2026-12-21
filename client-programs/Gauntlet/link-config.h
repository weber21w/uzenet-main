#pragma once
/* Both transports own the same UART. Cable support is always opt-in. */
#ifndef GAUNTLET_UZENET
#define GAUNTLET_UZENET 0
#endif
#ifndef GAUNTLET_LINK_CABLE
#define GAUNTLET_LINK_CABLE 0
#endif
#if GAUNTLET_UZENET && GAUNTLET_LINK_CABLE
#error Select Uzenet or the link cable, not both transports
#endif
