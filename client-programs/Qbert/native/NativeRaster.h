#ifndef QBERT_NATIVE_RASTER_H
#define QBERT_NATIVE_RASTER_H
/* A lossless 8x8, packed-4bpp tile compositor. Only a 8-row band is resident
 * on AVR; the host oracle can use the same code with a full-height canvas. */
typedef struct {u8 *pixels;u8 top,height,error;} NativeCanvas;
void NativeRasterCommand(NativeCanvas *canvas,const void *packet,u8 length);
u8 NativeRasterByte(const NativeCanvas *canvas,u8 y,u8 byte_x);
u8 NativePalette(u8 index);
#endif
