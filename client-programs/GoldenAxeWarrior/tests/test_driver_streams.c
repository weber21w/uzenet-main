#include "audio/output.h"
#include <assert.h>
#include <stdio.h>

void sms_audio_vsync(void);
int main(int argc,char **argv) {
    int file;
    unsigned long frames=0;
    assert(argc>1);
    for(file=1;file<argc;++file) {
        FILE *f=fopen(argv[file],"rb");
        SmsPsg p;
        int count;
        assert(f);
        sms_psg_reset(&p);
        while((count=fgetc(f))!=EOF) {
            unsigned i;
            while(count--) {
                int value=fgetc(f);
                assert(value!=EOF);
                sms_audio_write(&p,(uint8_t)value);
            }
            sms_audio_commit(&p);
            sms_audio_vsync();
            if(sms_out_of_range) {
                fprintf(stderr,"Unsupported state in %s frame %lu\n",argv[file],frames);
                return 1;
            }
            for(i=0;i<3;++i) if(p.attenuation[i]<15) {
                assert(sms_step[i]==(482494UL+p.period[i]/2)/p.period[i]);
                assert(sms_amp[i]>0);
            }
            assert(sms_white==((p.noise&4)!=0));
            ++frames;
        }
        fclose(f);
    }
    printf("PASS production audio publisher: %lu ROM-derived frames, %d commands; no unsupported states\n",frames,argc-1);
    return 0;
}
