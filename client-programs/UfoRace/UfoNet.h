#ifndef UFORACE_NET_H
#define UFORACE_NET_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include <avr/pgmspace.h>
#include <uzebox.h>

#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif

#ifndef WITH_UZENET
#define WITH_UZENET 1
#endif

#ifndef SPISTORE_DETECT_MAX_PAGES
#define SPISTORE_DETECT_MAX_PAGES 16
#endif

#endif
