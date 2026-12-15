#ifndef JNB_CAMERA_H
#define JNB_CAMERA_H
#define JNB_CAMERA_HALF_W 120
#define JNB_CAMERA_HALF_H 80
#define JNB_CAMERA_MAX_X 112
#define JNB_CAMERA_MAX_Y 96
#ifndef __ASSEMBLER__
#include <stdint.h>
/* xy starts with the player's signed Q10.6 x and y words. */
void JnbCameraForPlayer(const int16_t *xy,uint16_t *x,uint16_t *y);
uint8_t JnbCameraFocus(void);
#endif
#endif
