/* Check native SFX against uncompressed original-driver captures, including
 * silent channel ownership and requests arriving during an active effect. */
#include <assert.h>
#include <stdio.h>
#include "audio/game_audio.c"
extern void sms_audio_vsync(void);
static void frame(uint8_t events){game_audio_update(events,0);sms_audio_vsync();}
int main(void){
    const uint8_t commands[]={0x90,0x91,0xa0,0x98,0x96,0x9a};
    const uint8_t events[]={SFX_AXE,SFX_HURT,SFX_KILL,SFX_BLOCK,SFX_PICKUP,SFX_DEATH};
    for(unsigned e=0;e<6;e++){
        char path[96];snprintf(path,sizeof path,"default/.build/effect_reference_%02x.psg",commands[e]);
        FILE *f=fopen(path,"rb");assert(f);
        assert(fgetc(f)==commands[e]);unsigned priority=fgetc(f),frames=fgetc(f);
        game_audio_init();music_status=MUSIC_NO_FILE;
        /* Audible background makes premature channel release observable. */
        for(unsigned ch=0;ch<4;ch++)music.attenuation[ch]=0;
        for(unsigned ch=0;ch<3;ch++)music.period[ch]=400+ch*100;
        SmsPsg expected;sms_psg_reset(&expected);
        for(unsigned n=0;n<frames;n++){
            int mask=fgetc(f),count=fgetc(f);assert(mask>=0&&count>=0);
            while(count--){int b=fgetc(f);assert(b>=0);sms_psg_write(&expected,b);}
            frame(n?0:events[e]);assert(effect_mask==mask);
            assert(effect_active==(n+1==frames?0:priority));
            uint16_t steps[4]={sms_step[0],sms_step[1],sms_step[2],sms_noise_step};
            uint8_t amps[4]={sms_amp[0],sms_amp[1],sms_amp[2],sms_noise_amp};
            sms_audio_commit(&expected);sms_audio_vsync();
            for(unsigned ch=0;ch<4;ch++){
                if(mask&(1<<ch)){
                    assert(amps[ch]==(ch==3?sms_noise_amp:sms_amp[ch]));
                    if(amps[ch])assert(steps[ch]==(ch==3?sms_noise_step:sms_step[ch]));
                }else assert(amps[ch]==31);
            }
        }
        assert(fgetc(f)==EOF);fclose(f);
        frame(0);assert(!effect_mask&&!effect_active);
        for(unsigned ch=0;ch<3;ch++)assert(sms_amp[ch]==31);
    }
    game_audio_init();music_status=MUSIC_NO_FILE;
    frame(SFX_AXE|SFX_HURT|SFX_KILL|SFX_BLOCK|SFX_PICKUP);
    assert(effect_data==kill_sfx&&effect_active==KILL_SFX_PRIORITY);
    for(unsigned n=1;n<14;n++){
        frame(SFX_AXE|SFX_HURT|SFX_BLOCK|SFX_PICKUP);
        assert(effect_data==kill_sfx); // Lower requests cannot truncate/restart it.
    }
    assert(!effect_active);frame(SFX_AXE);assert(effect_active==DEMO_SFX_PRIORITY);
    frame(SFX_PICKUP);assert(effect_data==pickup_sfx);
    frame(SFX_HURT);assert(effect_data==pickup_sfx);
    frame(SFX_KILL);assert(effect_data==kill_sfx);
    uint8_t first_at=effect_at;
    frame(0);assert(effect_at>first_at);frame(SFX_KILL);assert(effect_at==first_at);
    /* A hidden music noise write must not reset an effect's noise sequence. */
    music_load();assert(music_status==MUSIC_READY);
    music_at=pgm_read_dword(&music_tracks[1][0]);music_wait=0;
    sms_lfsr=0x1234;frame(0);assert(sms_lfsr==0x1234);
    uint8_t at=effect_at,wait=effect_wait;
    game_audio_update(SFX_AXE,1);sms_audio_vsync();
    assert(effect_at==at&&effect_wait==wait&&!sms_noise_amp);
    game_audio_init();music_status=MUSIC_NO_FILE;
    frame(SFX_KILL);frame(SFX_DEATH);
    assert(effect_data==death_sfx&&effect_active==DEATH_SFX_PRIORITY);
    for(unsigned n=1;n<43;n++){
        frame(SFX_AXE|SFX_HURT|SFX_KILL|SFX_BLOCK|SFX_PICKUP);
        assert(effect_data==death_sfx);
    }
    assert(!effect_active);frame(SFX_KILL);assert(effect_data==kill_sfx);
    puts("PASS driver SFX durations/priorities/ownership, silent gaps, takeover, release, retrigger and pause");
    return 0;
}
