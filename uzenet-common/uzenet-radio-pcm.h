#ifndef UZENET_RADIO_PCM_H
#define UZENET_RADIO_PCM_H
#include <stdint.h>
#ifdef __AVR__
#include <util/crc16.h>
#endif
/* PCM8 uses the existing A header: depth 8, rate in bit 7, then CRC16
 * little endian in bytes 3/4. Samples are unchanged unsigned 8-bit PCM;
 * 0x80 is silence. CRC-16/CCITT-FALSE covers bytes 0..2 and 5..end. */
static inline uint16_t ur_pcm_crc_byte(uint16_t crc,uint8_t byte)
{
#ifdef __AVR__
    return _crc_xmodem_update(crc,byte);
#else
    crc^=(uint16_t)byte<<8;
    for(uint8_t bit=0;bit<8;++bit)
        crc=(uint16_t)((crc<<1)^((crc&0x8000u)?0x1021u:0u));
    return crc;
#endif
}
static inline uint16_t ur_pcm_crc(const uint8_t *packet,uint8_t length)
{
    uint16_t crc=0xffffu;
    for(uint8_t i=0;i<length;++i)
        if(i<3u || i>=5u)crc=ur_pcm_crc_byte(crc,packet[i]);
    return crc;
}
static inline uint8_t ur_pcm_valid(const uint8_t *packet,uint8_t length)
{
    return length>=6u && packet[0]=='A' && (packet[2]&0x7fu)==8u &&
        packet[1]<=240u && length==5u+packet[1] &&
        ur_pcm_crc(packet,length)==((uint16_t)packet[3]|((uint16_t)packet[4]<<8));
}
/* Native 47.2 kHz one-to-four-bit packets append a CRC, retaining both predictor
 * bytes. Validate before publishing any samples to the SPI reserve. */
static inline uint16_t ur_audio47_crc(const uint8_t *p,uint8_t n)
{
    uint16_t crc=0xffffu;
    for(uint8_t i=0;i<n;++i)crc=ur_pcm_crc_byte(crc,p[i]);
    return crc;
}
static inline uint8_t ur_audio47_valid(const uint8_t *p,uint8_t n)
{
    if(n<8u)return 0u;
    const uint8_t bits=p[2]&15u;
    return n>=8u && p[0]=='A' && (p[2]&0xf0u)==0x40u &&
        bits>=1u && bits<=4u && p[1] && p[1]<=240u &&
        n==7u+((uint16_t)p[1]*bits+7u)/8u &&
        ur_audio47_crc(p,n-2u)==((uint16_t)p[n-2u]|((uint16_t)p[n-1u]<<8));
}
/* Ordered, CRC-checked cumulative sample endpoint. A later marker releases
 * transport credit for a lost whole audio frame without inventing PCM data. */
static inline void ur_credit_sync_encode(uint8_t *p,uint32_t end)
{
    p[0]='Z';
    for(uint8_t i=0;i<4u;++i)p[1u+i]=(uint8_t)(end>>(8u*i));
    uint16_t crc=0xffffu;
    for(uint8_t i=0;i<5u;++i)crc=ur_pcm_crc_byte(crc,p[i]);
    p[5]=(uint8_t)crc;p[6]=(uint8_t)(crc>>8);
}
static inline uint8_t ur_credit_sync_accept(const uint8_t *p,uint8_t n,uint32_t *end)
{
    if(n!=7u || p[0]!='Z')return 0u;
    uint16_t crc=0xffffu;
    for(uint8_t i=0;i<5u;++i)crc=ur_pcm_crc_byte(crc,p[i]);
    if(crc!=((uint16_t)p[5]|((uint16_t)p[6]<<8)))return 0u;
    *end=(uint32_t)p[1]|((uint32_t)p[2]<<8)|((uint32_t)p[3]<<16)|((uint32_t)p[4]<<24);
    return 1u;
}
#endif
