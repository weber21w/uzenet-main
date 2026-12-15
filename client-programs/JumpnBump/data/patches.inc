//////////////////////////////////////////////////
////////////Track1////////////////////////////////
//////////////////////////////////////////////////
const char patch00[] PROGMEM ={ 
0,PC_WAVE,1,
0,PC_TREMOLO_RATE,200,
0,PC_TREMOLO_LEVEL,128,
2,PC_ENV_SPEED,-25,
3,PATCH_END
};

const char patch01[] PROGMEM ={ 
0,PC_WAVE,4,
0,PC_TREMOLO_RATE,200,
0,PC_TREMOLO_LEVEL,128,
2,PC_ENV_SPEED,-25,
3,PATCH_END
};

const char patch02[] PROGMEM ={	
0,PC_WAVE,0,
0,PC_TREMOLO_RATE,200,
0,PC_TREMOLO_LEVEL,128,
4,PC_ENV_SPEED,-25,
3,PATCH_END
};

const char patch03[] PROGMEM ={
0,PC_NOISE_PARAMS,8,
0,PC_ENV_VOL,44,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8, 
2,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch04[] PROGMEM ={
0,PC_NOISE_PARAMS,5,
0,PC_ENV_VOL,33,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch05[] PROGMEM ={ 
0,PC_NOISE_PARAMS,2,
0,PC_ENV_VOL,18,
0,PC_ENV_SPEED,-8,
1,PC_ENV_SPEED,-5,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};

//////////////////////////////////////////////////
////////////Track2////////////////////////////////
//////////////////////////////////////////////////
const char patch06[] PROGMEM ={ 
0,PC_WAVE,0,
0,PC_ENV_VOL,170,//180,
0,PC_ENV_SPEED,-6,//-10,
//12/3,PC_ENV_SPEED,2,
0,PC_TREMOLO_RATE,24,
0,PC_TREMOLO_LEVEL,128,
//118/2,PC_NOTE_HOLD,
118/3,PC_ENV_SPEED,-40,
30/2,PATCH_END

/*
0,PC_WAVE,0,
0,PC_ENV_VOL,160,//180,
0,PC_ENV_SPEED,10,
3,PC_ENV_SPEED,-6,//-10,
//12/3,PC_ENV_SPEED,2,
0,PC_TREMOLO_RATE,48,
0,PC_TREMOLO_LEVEL,128,
//118/2,PC_NOTE_HOLD,
118/3,PC_ENV_SPEED,-40,
30/2,PATCH_END
*/

};

const char patch07[] PROGMEM ={ 
0,PC_WAVE,0,
0,PC_ENV_VOL,180,//180,
0,PC_ENV_SPEED,-6,//-10,
//12/3,PC_ENV_SPEED,2,
0,PC_TREMOLO_RATE,120,
0,PC_TREMOLO_LEVEL,80,
//118/2,PC_NOTE_HOLD,
118/3,PC_ENV_SPEED,-40,
30/2,PATCH_END


/*
0,PC_WAVE,3,//4
0,PC_ENV_VOL,140,//216,//80

2,PC_NOTE_UP,12,
1,PC_NOTE_DOWN,12,
2,PC_NOTE_UP,12,
1,PC_NOTE_DOWN,12,
0,PC_ENV_SPEED,-3,//2,-6
0,PC_ENV_SPEED,0,
//0,PC_NOTE_HOLD,0,
0,PC_ENV_SPEED,-6,

0,PC_LOOP_START,8+1,
2,PC_NOTE_UP,12,
1,PC_NOTE_DOWN,12,
0,PC_LOOP_END,2,
0,PC_ENV_SPEED,-12,//3,-20

0,PC_LOOP_START,17+1,
1,PC_NOTE_UP,12,
2,PC_NOTE_DOWN,12,
0,PC_LOOP_END,2,
255,PC_NOTE_CUT,0,
0,PATCH_END
*/
};

const char patch08[] PROGMEM ={	
/*
0,PC_WAVE,4,//4
0,PC_ENV_SPEED,23-8,
//0,PC_ENV_VOL,180,
//0,PC_TREMOLO_RATE,24,
//0,PC_TREMOLO_LEVEL,151,
2,PC_ENV_SPEED,0,

0,PC_NOTE_HOLD,0,

0,PC_ENV_SPEED,-8,
2,PC_NOTE_CUT,0,
0,PATCH_END
*/
/*
0,PC_WAVE,4,
0,PC_ENV_VOL,120,
//0,PC_TREMOLO_RATE,24,
//0,PC_TREMOLO_LEVEL,151,
2,PC_ENV_SPEED,-6,
4,PC_ENV_SPEED,0,
//0,PC_NOTE_HOLD,0,
0,PC_ENV_SPEED,-6,
0,PATCH_END
*/
0,PC_WAVE,4,
0,PC_ENV_VOL,110,
1,PC_ENV_SPEED,46,
1,PC_ENV_SPEED,0,//8

//0,PC_NOTE_HOLD,0,

9,PC_ENV_SPEED,-16,
2,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch09[] PROGMEM ={
0,PC_NOISE_PARAMS,8,
0,PC_ENV_VOL,44,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8, 
2,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch10[] PROGMEM ={
0,PC_NOISE_PARAMS,5,
0,PC_ENV_VOL,33,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch11[] PROGMEM ={ 
0,PC_NOISE_PARAMS,2,
0,PC_ENV_VOL,18,
0,PC_ENV_SPEED,-8,
1,PC_ENV_SPEED,-5,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};

//////////////////////////////////////////////////
////////////Track3////////////////////////////////
//////////////////////////////////////////////////
const char patch12[] PROGMEM ={ 
0,PC_WAVE,1,
0,PC_ENV_VOL,50,
0,PC_ENV_SPEED,22,
3,PC_ENV_SPEED,16,
1,PC_ENV_SPEED,0,
0,PC_ENV_SPEED,-25,
3,PATCH_END
};

const char patch13[] PROGMEM ={ 
0,PC_WAVE,0,
0,PC_ENV_VOL,170,//180,
0,PC_ENV_SPEED,-6,//-10,
//12/3,PC_ENV_SPEED,2,
0,PC_TREMOLO_RATE,24,
0,PC_TREMOLO_LEVEL,128,
//118/2,PC_NOTE_HOLD,
118/3,PC_ENV_SPEED,-40,
30/2,PATCH_END
};

const char patch14[] PROGMEM ={
/*
0,PC_WAVE,4,
0,PC_ENV_VOL,90,
0,PC_ENV_SPEED,46,
1,PC_ENV_SPEED,0,//8

//0,PC_NOTE_HOLD,0,

9,PC_ENV_SPEED,-24,
2,PC_NOTE_CUT,0,
0,PATCH_END
*/

0,PC_WAVE,4,
0,PC_ENV_VOL,120,
//0,PC_TREMOLO_RATE,24,
//0,PC_TREMOLO_LEVEL,151,
2,PC_ENV_SPEED,-6,
4,PC_ENV_SPEED,0,
//0,PC_NOTE_HOLD,0,
0,PC_ENV_SPEED,-6,
0,PATCH_END
};

const char patch15[] PROGMEM ={
0,PC_NOISE_PARAMS,8,
0,PC_ENV_VOL,44,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8, 
2,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch16[] PROGMEM ={
0,PC_NOISE_PARAMS,5,
0,PC_ENV_VOL,33,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch17[] PROGMEM ={ 
0,PC_NOISE_PARAMS,2,
0,PC_ENV_VOL,18,
0,PC_ENV_SPEED,-8,
1,PC_ENV_SPEED,-5,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};

//////////////////////////////////////////////////
////////////Track4////////////////////////////////
//////////////////////////////////////////////////
const char patch18[] PROGMEM ={ 
0,PC_WAVE,0,
0,PC_ENV_VOL,170,//180,
0,PC_ENV_SPEED,-6,//-10,
//12/3,PC_ENV_SPEED,2,
//0,PC_TREMOLO_RATE,24,
//0,PC_TREMOLO_LEVEL,128,
//118/2,PC_NOTE_HOLD,
118/5,PC_ENV_SPEED,-40,
30/2,PATCH_END
};

const char patch19[] PROGMEM ={ 
0,PC_WAVE,0,
0,PC_ENV_VOL,180,//180,
0,PC_ENV_SPEED,-6,//-10,
//12/3,PC_ENV_SPEED,2,
0,PC_TREMOLO_RATE,120,
0,PC_TREMOLO_LEVEL,80,
//118/2,PC_NOTE_HOLD,
118/5,PC_ENV_SPEED,-40,
30/2,PATCH_END
};

const char patch20[] PROGMEM ={
//0,PC_NOTE_DOWN,12,
0,PC_WAVE,4,
0,PC_ENV_VOL,130,
0,PC_ENV_SPEED,56,
1,PC_ENV_SPEED,0,//8

//0,PC_NOTE_HOLD,0,

15,PC_ENV_SPEED,-16,
40,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch21[] PROGMEM ={
0,PC_NOISE_PARAMS,8,
0,PC_ENV_VOL,44,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8, 
2,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch22[] PROGMEM ={
0,PC_NOISE_PARAMS,5,
0,PC_ENV_VOL,33,
0,PC_ENV_SPEED,-30,
1,PC_ENV_SPEED,-15,
1,PC_ENV_SPEED,-8,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};

const char patch23[] PROGMEM ={ 
0,PC_NOISE_PARAMS,2,
0,PC_ENV_VOL,18,
0,PC_ENV_SPEED,-8,
1,PC_ENV_SPEED,-5,  
1,PC_NOTE_CUT,0,
0,PATCH_END
};


//SFX Score 1/2
const char patch24[] PROGMEM ={ 
0,PC_TREMOLO_LEVEL,180,     
0,PC_TREMOLO_RATE,60, 
0,PC_WAVE,1,
0,PC_ENV_VOL,90,
0,PC_ENV_SPEED,-11,

0, PC_PITCH, 92,
2, PC_PITCH, 93,
0, PC_PITCH, 92,
2, PC_PITCH, 93,
0, PC_PITCH, 92,
2, PC_PITCH, 93,
0, PC_PITCH, 92,
2, PC_PITCH, 93,

3,PC_ENV_SPEED,-22,
3,PATCH_END
};

//SFX Score 2/2
const char patch25[] PROGMEM ={ 
0,PC_WAVE,4,
0,PC_ENV_VOL,90,

0, PC_PITCH, 92,

3,PC_ENV_SPEED,-11,
9,PATCH_END
};

//SFX Change 1/2
const char patch26[] PROGMEM ={ 
0,PC_TREMOLO_LEVEL,180,     
0,PC_TREMOLO_RATE,60, 
0,PC_WAVE,1,
0,PC_ENV_VOL,20,
0,PC_ENV_SPEED,11,
3,PC_ENV_SPEED,17,
1,PC_ENV_SPEED,22,
1,PC_ENV_SPEED,0,
//0,PC_NOTE_HOLD,0,
5,PC_ENV_SPEED,-22,
3,PATCH_END
};

//SFX Change 2/2
const char patch27[] PROGMEM ={ 
0,PC_WAVE,4,
0,PC_ENV_VOL,12,
0,PC_ENV_SPEED,16,
4,PC_ENV_SPEED,0,
3,PC_ENV_SPEED,-11,
9,PATCH_END
};


const struct PatchStruct patches[] PROGMEM = {
//Track1
{0,0,patch00,0,0},
{0,0,patch01,0,0},
{0,0,patch02,0,0},
{1,0,patch03,0,0},
{1,0,patch04,0,0},
{1,0,patch05,0,0},
//Track2
{0,0,patch06,0,0},
{0,0,patch07,0,0},
{0,0,patch08,0,0},
{1,0,patch09,0,0},
{1,0,patch10,0,0},
{1,0,patch11,0,0},
//Track3
{0,0,patch12,0,0},
{0,0,patch13,0,0},
{0,0,patch14,0,0},
{1,0,patch15,0,0},
{1,0,patch16,0,0},
{1,0,patch17,0,0},
//Track4
{0,0,patch18,0,0},
{0,0,patch19,0,0},
{0,0,patch20,0,0},
{1,0,patch21,0,0},
{1,0,patch22,0,0},
{1,0,patch23,0,0},
//SFX: Score 1/2
{0,0,patch24,0,0},
//SFX: Score 2/2
{0,0,patch25,0,0},
//SFX: Switch 1/2
{0,0,patch26,0,0},
//SFX: Switch 2/2
{0,0,patch27,0,0},
};


