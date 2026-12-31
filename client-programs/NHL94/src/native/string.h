#ifdef __VMCC__
#pragma once
#include <stddef.h>
void *memcpy(void *,const void *,size_t);void *memset(void *,int,size_t);int memcmp(const void *,const void *,size_t);

#else
#include_next <string.h>
#endif
