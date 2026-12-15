#ifndef MG_RASTER_H
#define MG_RASTER_H
#include <uzebox.h>
extern u8 sBuffer[1024];
/* Horizontal PROGMEM rows. A non-null mask copies both black and white bits;
 * otherwise image bits apply color (black, white or invert) transparently. */
void MgRasterBlit(s16 x,s16 y,const u8 *image,const u8 *mask,u8 w,u8 h,u8 color);
void MgRasterTileRect(s16 x,s16 y,u8 w,u8 h,const u8 *tile);
void MgRasterHLine(s16 x,s16 y,u8 w,u8 color);
void MgRasterVLine(s16 x,s16 y,u8 h,u8 color);
void MgRasterGlyph6x8(s16 x,s16 y,const u8 *glyph);
void MgRasterCircle(s16 x,s16 y,u8 radius);
void MgRasterLine(s16 x0,s16 y0,s16 x1,s16 y1,u8 color);
#endif
