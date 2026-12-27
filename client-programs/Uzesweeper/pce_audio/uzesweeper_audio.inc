/* Adapted from SokobanWorld: one mounted handle for the appended PCE5 bank.
 * Discover our own UZE by its bank signature so FAT short aliases and renamed
 * downloads work without requiring a particular filename or a sidecar. */
static FATFS audioFs;
static void SweeperAudioInit(void){
	DIR dir; FILINFO file;
	uint8_t signature[8]; WORD read;
	if(pf_mount(&audioFs) || pf_opendir(&dir,"/")) return;
	while(!pf_readdir(&dir,&file) && file.fname[0]){
		if(file.fattrib&0x10 || file.fsize<62000ul) continue;
		if(pf_open(file.fname) || pf_lseek(61952ul+40ul) ||
		   pf_read(signature,8,&read) || read!=8 || memcmp_P(signature,PSTR("UZSWAS02"),8)) continue;
		PceAudioInit(&audioFs,61952ul);
		return;
	}
}
extern volatile bool fadeActive;
static bool audioInputServiced;
static void SweeperWaitVsync(uint8_t fields){
	while(fields--){
		(WaitVsync)(1);
		/* Normal frames service audio in the mouse's word-boundary gap.
		 * Long waits/flood animations still service it without an input read. */
		if(!audioInputServiced) PceAudioService();
		audioInputServiced=false;
	}
}
static void SweeperFade(uint8_t speed,bool blocking,bool in){
	if(in) (FadeIn)(speed,false); else (FadeOut)(speed,false);
	if(blocking) while(fadeActive){(WaitVsync)(1);PceAudioService();}
}
#define WaitVsync(n) SweeperWaitVsync(n)
#define FadeIn(s,b) SweeperFade(s,b,true)
#define FadeOut(s,b) SweeperFade(s,b,false)
#define SetMasterVolume(v) PceAudioSetMasterVolume(v)
