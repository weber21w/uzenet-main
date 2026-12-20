#ifndef WOLF_PROFILE_H
#define WOLF_PROFILE_H
/* Debugger-only stage boundaries: labels emit no instructions or SRAM. */
#if defined(__AVR__)
#define WOLF_PROFILE_MARK(name) __asm__ __volatile__(".global WolfProfile_" #name "\nWolfProfile_" #name ":" ::: "memory")
#else
#define WOLF_PROFILE_MARK(name) ((void)0)
#endif
#endif
