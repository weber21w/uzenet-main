#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "audio/game_audio.h"
#include "audio/output.h"
#include "game/core.h"
#include "storage/music.h"
extern volatile uint8_t sms_amp[3],sms_noise_amp;
extern void sms_audio_vsync(void);
static void check_music(void) {
    unsigned total=0;
    for(unsigned command=0x81;command<=0x8d;command++) {
    char path[80];snprintf(path,sizeof(path),"default/.build/music_reference_%02x.psg",command);
    FILE *f=fopen(path,"rb");SmsPsg reference;
    assert(f);game_audio_init();game_audio_select(command);sms_psg_reset(&reference);
    for(;;) {
        uint16_t actual_step[4];uint8_t actual_amp[4],white;
        int count=fgetc(f);if(count==EOF)break;++total;
        while(count--){int b=fgetc(f);assert(b>=0);sms_psg_write(&reference,b);}
        game_audio_update(0,0);sms_audio_vsync();
        for(unsigned i=0;i<3;i++){actual_step[i]=sms_step[i];actual_amp[i]=sms_amp[i];}
        actual_step[3]=sms_noise_step;actual_amp[3]=sms_noise_amp;white=sms_white;
        sms_audio_commit(&reference);sms_audio_vsync();
        for(unsigned i=0;i<3;i++)assert(actual_step[i]==sms_step[i]&&actual_amp[i]==sms_amp[i]);
        assert(actual_step[3]==sms_noise_step&&actual_amp[3]==sms_noise_amp&&white==sms_white);
    }
    fclose(f);
    }
    printf("PASS 13 complete SPI tracks vs %u ROM-driver frames, natural loops and one-shot endings\n",total);
    game_audio_scene(1,3,0);assert(music_command==0x81);
    game_audio_scene(0,3,0);assert(music_command==0x84);
    game_audio_scene(0,1,0);assert(music_command==0x82);
    game_audio_scene(0,6,0);assert(music_command==0x87);
    game_audio_scene(0,6,1);assert(music_command==0x8a);
}
int main(void) {
    const char *path=getenv("GAW_MUSIC_FILE");assert(path);
    unsigned f;music_load();assert(music_status==MUSIC_READY);check_music();game_audio_init();
    for(f=0;f<12000;f++) {
        uint8_t events=0,paused=f%1000<100;
        if(f%24==0)events|=SFX_AXE;
        if(f%73==0)events|=SFX_KILL;
        if(f%97==0)events|=SFX_HURT;
        if(f%41==0)events|=SFX_BLOCK;
        if(f%59==0)events|=SFX_PICKUP;
        game_audio_update(events,paused);sms_audio_vsync();
        assert(!sms_out_of_range);
        if(paused)assert(!sms_amp[0]&&!sms_amp[1]&&!sms_amp[2]&&!sms_noise_amp);
    }
    puts("PASS 12000 frames of music/SFX replacement, pause/resume, and stream wrap");
    /* Missing or mismatched media must not publish partial music. */
    assert(!rename(path,"default/.build/test-music.dat"));
    music_load();assert(music_status==MUSIC_NO_FILE);
    game_audio_init();unsigned audible=0;
    for(unsigned i=0;i<60;i++){
        game_audio_update(i?0:SFX_AXE,0);sms_audio_vsync();
        audible|=sms_amp[0]|sms_amp[1]|sms_amp[2]|sms_noise_amp;
    }
    assert(audible); /* SFX remain usable without the external music bank. */
    assert(!rename("default/.build/test-music.dat",path));
    FILE *bad=fopen(path,"r+b");assert(bad);
    assert(!fseek(bad,MUSIC_FILE_SECTOR*512UL+600,SEEK_SET));int saved=fgetc(bad);assert(saved>=0);
    assert(!fseek(bad,MUSIC_FILE_SECTOR*512UL+600,SEEK_SET));fputc(saved^1,bad);fclose(bad);
    music_load();assert(music_status==MUSIC_BAD_DATA);
    bad=fopen(path,"r+b");assert(bad);
    assert(!fseek(bad,MUSIC_FILE_SECTOR*512UL+600,SEEK_SET));fputc(saved,bad);fclose(bad);
    music_load();assert(music_status==MUSIC_READY);
    puts("PASS missing/corrupt SD music rejected and restored");return 0;
}
