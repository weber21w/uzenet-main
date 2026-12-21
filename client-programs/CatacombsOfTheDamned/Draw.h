#ifndef DRAW_H
#define DRAW_H

#include "Defines.h"

#ifndef WITH_IMAGE_TEXTURES
#define WITH_IMAGE_TEXTURES 0
#endif

#ifndef WITH_VECTOR_TEXTURES
#define WITH_VECTOR_TEXTURES 1
#endif

#define WITH_TEXTURES (WITH_IMAGE_TEXTURES || WITH_VECTOR_TEXTURES)

#ifndef WITH_SPRITE_OUTLINES
#define WITH_SPRITE_OUTLINES 1
#endif

#ifndef SPRITE_OUTLINE_MIN_HALFSIZE
#define SPRITE_OUTLINE_MIN_HALFSIZE 8
#endif

#ifndef WITH_RENDER_OCCLUSION_EARLY_OUT
#define WITH_RENDER_OCCLUSION_EARLY_OUT 0
#endif

typedef struct ParticleSystem ParticleSystem;

typedef struct Camera{
	int16_t x;
	int16_t y;
	uint8_t angle;
	int16_t rotCos;
	int16_t rotSin;
	int16_t clipCos;
	int16_t clipSin;
	uint8_t cellX;
	uint8_t cellY;
	int8_t tilt;
	int8_t bob;
}Camera;

typedef enum DrawableType{
	DRAWABLE_SPRITE = 0,
	DRAWABLE_PARTICLE_SYSTEM = 1
}DrawableType;

typedef enum AnchorType{
	ANCHOR_FLOOR,
	ANCHOR_CENTER,
	ANCHOR_BELOW_CENTER,
	ANCHOR_CEILING
} AnchorType;

#define QUEUED_DRAWABLE_TYPE_MASK 0x01
#define QUEUED_DRAWABLE_INVERT_FLAG 0x80
#define QUEUED_DRAWABLE_MAKE_FLAGS(type, invert) ((uint8_t)(((uint8_t)(type) & QUEUED_DRAWABLE_TYPE_MASK) | ((invert) ? QUEUED_DRAWABLE_INVERT_FLAG : 0)))
#define QUEUED_DRAWABLE_GET_TYPE(drawable) ((DrawableType)((drawable)->flags & QUEUED_DRAWABLE_TYPE_MASK))
#define QUEUED_DRAWABLE_GET_INVERT(drawable) (((drawable)->flags & QUEUED_DRAWABLE_INVERT_FLAG) != 0)

typedef struct QueuedDrawable{
	union{
		const uint16_t *spriteData;
		ParticleSystem *particleSystem;
	};
	uint8_t flags;
	int8_t x;
	int8_t y;
	uint8_t halfSize;
	uint8_t inverseCameraDistance;
}QueuedDrawable;

extern Camera Renderer_camera;
extern uint8_t Renderer_wBuffer[DISPLAY_WIDTH];
extern uint8_t Renderer_globalRenderFrame;

void Renderer_Render(void);
void Renderer_DrawObject(const uint16_t *spriteData, int16_t x, int16_t y, uint8_t scale, AnchorType anchor, bool invert);
QueuedDrawable *Renderer_CreateQueuedDrawable(uint8_t inverseCameraDistance);
int8_t Renderer_GetHorizon(int16_t x);
bool Renderer_TransformAndCull(int16_t worldX, int16_t worldY, int16_t *outScreenX, int16_t *outScreenW);
void Renderer_DrawScaled(const uint16_t *data, int8_t x, int8_t y, uint8_t halfSize, uint8_t inverseCameraDistance, bool invert);

#endif