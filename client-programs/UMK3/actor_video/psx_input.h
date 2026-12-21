/* Physical PS1 pad bits, matching MKOPT.H B_* hardware positions.
 * The SNES diamond has the same positions; there is no face-button rotation.
 * Both original shoulder buttons on a side share its SNES shoulder.
 */
#pragma once
#define PSX_R2 0x0001u
#define PSX_L2 0x0002u
#define PSX_R1 0x0004u
#define PSX_L1 0x0008u
#define PSX_TRIANGLE 0x0010u
#define PSX_CIRCLE 0x0020u
#define PSX_CROSS 0x0040u
#define PSX_SQUARE 0x0080u
#define PSX_SELECT 0x0100u
#define PSX_START 0x0800u
#define PSX_UP 0x1000u
#define PSX_RIGHT 0x2000u
#define PSX_DOWN 0x4000u
#define PSX_LEFT 0x8000u
#define MK_KEY_RUN 0x8000u
static u16 Ps1FromSnes(u16 raw){
    u16 pad=0;
    if(raw&BTN_Y)pad|=PSX_SQUARE;
    if(raw&BTN_X)pad|=PSX_TRIANGLE;
    if(raw&BTN_A)pad|=PSX_CIRCLE;
    if(raw&BTN_B)pad|=PSX_CROSS;
    if(raw&BTN_SL)pad|=PSX_L1|PSX_L2;
    if(raw&BTN_SR)pad|=PSX_R1|PSX_R2;
    if(raw&BTN_UP)pad|=PSX_UP;
    if(raw&BTN_RIGHT)pad|=PSX_RIGHT;
    if(raw&BTN_DOWN)pad|=PSX_DOWN;
    if(raw&BTN_LEFT)pad|=PSX_LEFT;
    if(raw&BTN_START)pad|=PSX_START;
    if(raw&BTN_SELECT)pad|=PSX_SELECT;
    return pad;
}
