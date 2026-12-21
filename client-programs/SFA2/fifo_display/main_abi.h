#ifndef SFA2_MAIN_ABI_H
#define SFA2_MAIN_ABI_H
#if SFA2_ASM_MAIN
/* Compiled with -fsyntax-only even when main.c leaves the runtime build. */
_Static_assert(SFA2_ASM_LOADER && SFA2_ASM_PRESENTATION && SFA2_ASM_SCENE && SFA2_ASM_ROW && SFA2_PLAYABLE && SFA2_NET && SFA2_ROLLBACK,"assembly main profile");
_Static_assert(offsetof(Game,previous)==22 && offsetof(Game,round_delay)==26 && offsetof(UnUart,serial.rx.data)==0,"assembly control offsets");
_Static_assert(UM_END==23 && UM_DISPLAY_NAME==30 && UMP_ROOM==4 && UMP_RUN==5 && UMP_FAILED==6 && BTN_SELECT==4 && G_START==8 && G_A==256 && G_B==1 && G_X==512 && G_Y==2,"assembly control opcodes and input");
_Static_assert(sizeof(bounds)==1536 && sizeof(history_graphics)==8 && sizeof(history)==20 && sizeof(current)==10 && sizeof(frame_cache)==28 && sizeof(walk_scanrows)==387,"assembly main storage");
#endif
#endif
