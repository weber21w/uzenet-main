#ifndef QBERT_STOCK_RENDERER
#define QBERT_STOCK_RENDERER
#include "../nes/Game.h"
void StockVideoInit(void);
void StockSetView(u8 view);
void StockDraw(void);
void StockMenu(u8 mode,u8 selection);
void StockLobby(u8 error);
extern volatile u8 stock_peak_tiles,stock_render_error,stock_snapped;
extern volatile u8 stock_view,stock_view_height,stock_physical_lines;
#endif
