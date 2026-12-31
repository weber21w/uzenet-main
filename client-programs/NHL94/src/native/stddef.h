#ifdef __VMCC__
#pragma once
typedef unsigned int size_t;
#define NULL 0

#else
#include_next <stddef.h>
#endif
