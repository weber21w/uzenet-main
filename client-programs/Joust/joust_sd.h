#ifndef JOUST_SD_H
#define JOUST_SD_H
#include <stdint.h>
typedef struct __attribute__((packed)) {
 uint8_t flags,*buffer,cluster_size;uint16_t fat;
 uint32_t data,root,first_cluster,current_cluster;uint8_t sector;
} AudioFat;
extern uint8_t JAB_HasLoader(void),JAB_Init(AudioFat *),JAB_Read(AudioFat *),JAB_Next(AudioFat *);
extern uint8_t JAB_OpenAt(AudioFat *,uint16_t),JAB_Write(AudioFat *);
extern void JAB_Root(AudioFat *),JAB_Select(AudioFat *,uint32_t);
extern uint32_t JAB_Cluster(AudioFat *,uint8_t *);
extern uint16_t JAB_Crc16(uint16_t,uint8_t);
#endif
