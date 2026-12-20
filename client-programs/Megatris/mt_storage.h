#ifndef MT_STORAGE_H
#define MT_STORAGE_H
#include <stdbool.h>
/* The complete eight-entry AI beam and online session are mutually exclusive.
 * Keep typed union members so LTO can see the aliasing. No planner compression. */
struct cpuBeamStruct {
	/* 22 x 10 occupancy bits = 220 bits = 28 bytes.  Keeping the beam packed
	 * saves 16 bytes/entry versus unsigned int rows[22], while the complete beam remains available to the active planner. */
	unsigned char packedRows[28];
	int rankScore;                 //cheap first-ply score used to retain the beam
	int firstTactical;             //attack/clear/B2B value carried into ply two
	char firstX;
	unsigned char firstRotation;
	bool firstUseHold;
	unsigned char secondPiece;
	unsigned char tailPiece;
	char holdAfter;
	unsigned char b2bAfter;
	unsigned char pendingAfter;
};


#if MEGATRIS_NET
#include "mt_network.h"
union MT_Storage {
    struct cpuBeamStruct cpuBeam[8];
    struct { MT_Network transport; MT_Netplay play; } online;
};
extern union MT_Storage mtStorage;
#endif
#endif
