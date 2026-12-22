/* Portable C collision/edge routines, with separate names for AVR comparison. */
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define CheckPlatformCollisionWithPoint ReferencePlatformCollision
#define SelectEggCollisionPointAndCheck ReferenceEggCollision
#define SelectCollisionPointsAndCheckPlatform ReferenceBirdCollision
#define CheckForShallowPlatformCollision ReferenceShallowCollision
#define CheckPterryPlatformCollision ReferencePterryCollision
#define PerformPlatformEdgeCheck ReferencePlatformEdge
#define CheckIfEggSlippingOffPlatform ReferenceEggSlip
#define CheckIfBirdNearPlatformEdge ReferenceBirdEdge
#include "../src/platform_collision.c"
#undef CheckIfBirdNearPlatformEdge
#undef CheckIfEggSlippingOffPlatform
#undef PerformPlatformEdgeCheck
#undef CheckPterryPlatformCollision
#undef CheckForShallowPlatformCollision
#undef SelectCollisionPointsAndCheckPlatform
#undef SelectEggCollisionPointAndCheck
#undef CheckPlatformCollisionWithPoint
/* The game header was first included under the reference aliases. Restore
 * declarations for the native entry points as well. */
extern u8 CheckPlatformCollisionWithPoint(u8,u8);
extern u8 SelectEggCollisionPointAndCheck(u8);
extern u8 SelectCollisionPointsAndCheckPlatform(u8);
extern u8 CheckForShallowPlatformCollision(u8);
extern u8 CheckPterryPlatformCollision(u8);
extern void PerformPlatformEdgeCheck(u8,u8);
extern void CheckIfEggSlippingOffPlatform(u8);
extern void CheckIfBirdNearPlatformEdge(u8);
