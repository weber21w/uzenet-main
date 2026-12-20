#include <assert.h>
#include "amoebax_input.h"

static u16 motion(s8 dx,s8 dy)
{
	u16 x=(u16)(dx<0?-dx:dx), y=(u16)(dy<0?-dy:dy);
	if(dx<0) x|=0x80u;
	if(dy<0) y|=0x80u;
	return (u16)(x | (y<<8));
}

int main(void)
{
	u16 j;
	AX_InputInit();
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE|BTN_MOUSE_LEFT,0);
	assert((j&BTN_A)!=0 && (j&BTN_B)==0);
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE|BTN_MOUSE_RIGHT,0);
	assert((j&BTN_B)!=0 && (j&BTN_A)==0);

	/* One-count jitter is ignored. */
	AX_InputInit();
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,motion(1,0));
	assert((j&(BTN_LEFT|BTN_RIGHT))==0);

	/* Accumulated deliberate motion becomes discrete column events. */
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,motion(2,0));
	assert((j&(BTN_LEFT|BTN_RIGHT))==0);
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,motion(2,0));
	assert((j&BTN_RIGHT)!=0);
	AX_InputInit();
	j=AX_InputTranslateMouse(1,MOUSE_SIGNATURE,motion(-4,0));
	assert((j&BTN_LEFT)!=0);

	/* Down drag produces a short soft-drop hold; up remains useful in menus. */
	AX_InputInit();
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,motion(0,3)); assert(j&BTN_DOWN);
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,0); assert(j&BTN_DOWN);
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,0); assert(j&BTN_DOWN);
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,0); assert(!(j&BTN_DOWN));
	j=AX_InputTranslateMouse(0,MOUSE_SIGNATURE,motion(0,-3)); assert(j&BTN_UP);
	u8 armed=0,selected=0;
	assert(!AX_InputResult(BTN_A,BTN_A,&armed,&selected));
	assert(!AX_InputResult(BTN_A,0,&armed,&selected));
	assert(!armed && selected==0);
	assert(!AX_InputResult(0,0,&armed,&selected) && armed);
	assert(!AX_InputResult(BTN_B,BTN_B,&armed,&selected));
	assert(!AX_InputResult(BTN_DOWN|BTN_A,BTN_DOWN|BTN_A,&armed,&selected));
	assert(selected==1);
	assert(!AX_InputResult(BTN_A,0,&armed,&selected));
	assert(AX_InputResult(BTN_A,BTN_A,&armed,&selected)==2);
	assert(!AX_InputResult(BTN_UP,BTN_UP,&armed,&selected));
	assert(AX_InputResult(BTN_START,BTN_START,&armed,&selected)==1);
	return 0;
}
