/* Commands are: delta time, command, parameter. See uzebox.org wiki "Patches" */

const char patch_push[] PROGMEM = {
	0,PC_WAVE,8, 0,PC_PITCH,38, 0,PC_ENV_SPEED,-30,
	2,PC_NOTE_DOWN,3, 5,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_chop[] PROGMEM = {
	0,PC_WAVE,7, 0,PC_PITCH,45, 0,PC_ENV_SPEED,-24,
	1,PC_NOTE_DOWN,9, 2,PC_NOTE_DOWN,9, 5,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_valve[] PROGMEM = {
	0,PC_WAVE,5, 0,PC_PITCH,50, 0,PC_ENV_SPEED,-16,
	4,PC_PITCH,57, 4,PC_PITCH,50, 5,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_ax[] PROGMEM = {
	0,PC_WAVE,8, 0,PC_PITCH,72, 0,PC_ENV_SPEED,-8,
	5,PC_PITCH,79, 5,PC_PITCH,84, 14,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_rescue[] PROGMEM = {
	0,PC_WAVE,8, 0,PC_PITCH,67, 0,PC_ENV_SPEED,-5,
	5,PC_PITCH,72, 5,PC_PITCH,76, 5,PC_PITCH,79, 5,PC_PITCH,84, 20,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_die[] PROGMEM = {
	0,PC_WAVE,5, 0,PC_PITCH,64, 0,PC_ENV_SPEED,-4,
	9,PC_PITCH,60, 9,PC_PITCH,57, 9,PC_PITCH,52, 22,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_pipe[] PROGMEM = {
	0,PC_WAVE,9, 0,PC_PITCH,90, 0,PC_ENV_SPEED,-20,
	2,PC_PITCH,83, 2,PC_PITCH,88, 8,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_step[] PROGMEM = {
	0,PC_WAVE,8, 0,PC_PITCH,30, 0,PC_ENV_SPEED,-60,
	3,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_tally[] PROGMEM = {//pitch comes from TriggerNote()
	0,PC_WAVE,8, 0,PC_ENV_SPEED,-20,
	10,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_menu[] PROGMEM = {
	0,PC_WAVE,5, 0,PC_PITCH,76, 0,PC_ENV_SPEED,-30,
	5,PC_NOTE_CUT,0, 0,PATCH_END
};

/* Noise channel: parameter is (divider<<1)|15 bit mode */
/* Only divider 0 is used: the inline mixer corrupts its divider counter(see ch4 in soundMixerInline.s) */
const char patch_explode[] PROGMEM = {
	0,PC_NOISE_PARAMS,1, 0,PC_ENV_SPEED,-4, 60,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_boom[] PROGMEM = {
	0,PC_WAVE,8, 0,PC_PITCH,45, 0,PC_ENV_SPEED,-5,
	2,PC_PITCH,38, 3,PC_PITCH,32, 4,PC_PITCH,27, 6,PC_PITCH,23, 8,PC_PITCH,20,
	25,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_spray[] PROGMEM = {//holds until replaced
	0,PC_NOISE_PARAMS,1, 0,PATCH_END
};
/* Fire: short noise bursts of different pitches(the noise divider is bits 1-6,
	 bit 0 picks the 15 bit, hissy noise), one picked at random each time */
const char patch_crackle[] PROGMEM = {//a bright snap
	0,PC_NOISE_PARAMS,1, 0,PC_ENV_SPEED,-70, 2,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_crackle_pop[] PROGMEM = {
	0,PC_NOISE_PARAMS,(5<<1)|1, 0,PC_ENV_SPEED,-50, 3,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_crackle_thud[] PROGMEM = {
	0,PC_NOISE_PARAMS,(18<<1)|1, 0,PC_ENV_SPEED,-35, 4,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_crackle_roar[] PROGMEM = {//the low rumble of a big fire
	0,PC_NOISE_PARAMS,(60<<1)|1, 0,PC_ENV_SPEED,-6, 18,PC_NOTE_CUT,0, 0,PATCH_END
};
const char patch_hush[] PROGMEM = {
	0,PC_ENV_VOL,0, 0,PC_NOTE_CUT,0, 0,PATCH_END
};

const struct PatchStruct patches[] PROGMEM = {
	{0,NULL,patch_push,0,0},
	{0,NULL,patch_chop,0,0},
	{0,NULL,patch_valve,0,0},
	{0,NULL,patch_ax,0,0},
	{0,NULL,patch_rescue,0,0},
	{0,NULL,patch_die,0,0},
	{0,NULL,patch_pipe,0,0},
	{0,NULL,patch_step,0,0},
	{0,NULL,patch_tally,0,0},
	{0,NULL,patch_menu,0,0},
	{1,NULL,patch_explode,0,0},
	{1,NULL,patch_spray,0,0},
	{1,NULL,patch_crackle,0,0},
	{1,NULL,patch_crackle_pop,0,0},
	{1,NULL,patch_crackle_thud,0,0},
	{1,NULL,patch_crackle_roar,0,0},
	{1,NULL,patch_hush,0,0},
	{0,NULL,patch_boom,0,0},
};
