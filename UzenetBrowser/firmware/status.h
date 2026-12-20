/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef BROWSER_STATUS_H
#define BROWSER_STATUS_H
#include <stdint.h>
#include "link.h"
/* A padded, printable 64-column local footer. No terminating NUL is needed. */
void BrowserStatusFormat(const BrowserLinkStatus *status,uint8_t line[64]);
#endif
