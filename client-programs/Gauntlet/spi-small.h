/* Small transfers retain the kernel SPI timing but do not pass a zero high
 * count byte at each call site. The assembly adapters supply that byte once. */
#pragma once
#include <spiram.h>
void SpiReadSmall(u8 bank,u16 address,void *dst,u8 count);
void SpiWriteSmall(u8 bank,u16 address,void *src,u8 count);
void SpiReadSmall0(u16 address,void *dst,u8 count);
void SpiReadSmall1(u16 address,void *dst,u8 count);
void SpiWriteSmall0(u16 address,void *src,u8 count);
void SpiWriteSmall1(u16 address,void *src,u8 count);
#define SPI_SMALL(op,b,a,p,n) (__builtin_constant_p(b)&&((b)==0||(b)==1)?((b)?op##1(a,p,n):op##0(a,p,n)):op(b,a,p,n))
#define SpiRamReadInto(b,a,p,n) ((__builtin_constant_p((n)<=255)&&((n)<=255))?SPI_SMALL(SpiReadSmall,b,a,p,n):(SpiRamReadInto)(b,a,p,n))
#define SpiRamWriteFrom(b,a,p,n) ((__builtin_constant_p((n)<=255)&&((n)<=255))?SPI_SMALL(SpiWriteSmall,b,a,p,n):(SpiRamWriteFrom)(b,a,p,n))

u8 SpiReadByte0(u16 address);
u8 SpiReadByte1(u16 address);
void SpiWriteByte0(u16 address,u8 value);
void SpiWriteByte1(u16 address,u8 value);
#define SpiRamReadU8(b,a) (__builtin_constant_p(b)&&((b)==0||(b)==1)?((b)?SpiReadByte1(a):SpiReadByte0(a)):(SpiRamReadU8)(b,a))
#define SpiRamWriteU8(b,a,v) (__builtin_constant_p(b)&&((b)==0||(b)==1)?((b)?SpiWriteByte1(a,v):SpiWriteByte0(a,v)):(SpiRamWriteU8)(b,a,v))
