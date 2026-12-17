#include "framebuffer_api_proto.h"
#include <string.h>

static uint32_t g_fb_base;
static A2HgrSpiReadFn g_rd;
static A2HgrSpiWriteFn g_wr;

void A2HgrSetFramebufferBase(uint32_t spi_addr){ g_fb_base = spi_addr; }
uint32_t A2HgrGetFramebufferBase(void){ return g_fb_base; }
void A2HgrBindSpi(A2HgrSpiReadFn rd, A2HgrSpiWriteFn wr){ g_rd = rd; g_wr = wr; }

static uint32_t row_addr(uint8_t y){ return g_fb_base + (uint32_t)y * A2HGR_BYTES_PER_ROW; }

void A2HgrReadRow(uint8_t y, uint8_t row[A2HGR_BYTES_PER_ROW]){
    if(y >= A2HGR_HEIGHT || !g_rd) return;
    g_rd(row_addr(y), row, A2HGR_BYTES_PER_ROW);
}

void A2HgrWriteRow(uint8_t y, const uint8_t row[A2HGR_BYTES_PER_ROW]){
    if(y >= A2HGR_HEIGHT || !g_wr) return;
    g_wr(row_addr(y), row, A2HGR_BYTES_PER_ROW);
}

void A2HgrClear(uint8_t hgr_byte){
    if(!g_wr) return;
    uint8_t row[A2HGR_BYTES_PER_ROW];
    memset(row, hgr_byte, sizeof(row));
    for(uint16_t y=0; y<A2HGR_HEIGHT; ++y) g_wr(row_addr((uint8_t)y), row, sizeof(row));
}

void A2HgrLoadLinear(const uint8_t *src7680){
    if(!g_wr || !src7680) return;
    for(uint16_t y=0; y<A2HGR_HEIGHT; ++y){
        g_wr(row_addr((uint8_t)y), src7680 + y*A2HGR_BYTES_PER_ROW, A2HGR_BYTES_PER_ROW);
    }
}

void A2HgrPlotMono(uint16_t x, uint8_t y, uint8_t on){
    if(x >= A2HGR_WIDTH || y >= A2HGR_HEIGHT || !g_rd || !g_wr) return;
    const uint8_t bx = (uint8_t)(x / 7u);
    const uint8_t bit = (uint8_t)(x - (uint16_t)bx * 7u);
    const uint32_t a = row_addr(y) + bx;
    uint8_t v;
    g_rd(a, &v, 1);
    if(on) v |= (uint8_t)(1u << bit);
    else   v &= (uint8_t)~(1u << bit);
    g_wr(a, &v, 1);
}

void A2HgrSetPhaseCell(uint8_t byte_x, uint8_t y, uint8_t phase){
    if(byte_x >= A2HGR_BYTES_PER_ROW || y >= A2HGR_HEIGHT || !g_rd || !g_wr) return;
    const uint32_t a = row_addr(y) + byte_x;
    uint8_t v;
    g_rd(a, &v, 1);
    if(phase) v |= 0x80u;
    else      v &= 0x7Fu;
    g_wr(a, &v, 1);
}
