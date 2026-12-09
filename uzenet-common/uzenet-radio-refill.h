#ifndef UZENET_RADIO_REFILL_H
#define UZENET_RADIO_REFILL_H
#include <stdint.h>
/* Native47 at447443 stores encoded packets in the128KiB SPI reserve.
 * Lower depths can refill faster without raising the wire-byte ceiling.
 * The producer still requests extra speed only below its credit target. */
static inline unsigned ur_radio_encoded_refill_percent(unsigned bits)
{
    return bits==1u?200u:bits==2u?150u:bits==3u?120u:110u;
}
static inline uint32_t ur_radio_encoded_refill_rate(unsigned bits,uint32_t rate)
{
    return (uint32_t)((uint64_t)rate*ur_radio_encoded_refill_percent(bits)/100u);
}
#endif
