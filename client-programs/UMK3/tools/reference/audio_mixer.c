/* GPL-3.0-or-later. Portable reference for actor_video/mixer/three.s.
 * One call per full line, including the9 vertical slots. Ring publication
 * happens after the current decoded sample is mixed, as on the AVR.
 * No AVR headers or platform-specific integer behavior are used here.
 */
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t accumulator,state,packed,active,volume,pending_volume;
    uint8_t head,tail,eof,underrun;
    uint8_t ring[192]; /* Aux lanes use only their first96 bytes. */
} AudioLane;
typedef struct {
    AudioLane lane[3];
    uint8_t phase,reset_pending,reset_at,boundary_pending;
} AudioReference;

size_t umk3_audio_reference_size(void){return sizeof(AudioReference);}

uint8_t umk3_audio_reference_line(AudioReference *audio,
        const uint8_t music_table[512],const uint8_t aux_table[1024],
        uint8_t mode,uint8_t decoded[3]){
    int32_t mixed=128;
    uint8_t i,selected;
    if(mode!=1 && mode!=2 && mode!=4)return 128;
    for(i=0;i<3;i++){
        AudioLane *lane=&audio->lane[i];
        const uint8_t *table=i?aux_table:music_table;
        uint16_t index=i?(uint16_t)lane->state*2+(lane->packed&3):
            (uint16_t)(lane->state|(lane->packed&15));
        lane->packed>>=i?2:4;
        lane->state=table[index+(i?512:256)];
        lane->accumulator=(uint8_t)(lane->accumulator+table[index]);
        decoded[i]=lane->accumulator;
        mixed+=(int32_t)(((uint32_t)decoded[i]*lane->volume)>>8)-
            (int32_t)(lane->volume>>1);
    }
    audio->phase=(uint8_t)((audio->phase+1)&3);
    selected=(audio->phase&1)?(audio->phase==1?1:2):0;
    {
        AudioLane *lane=&audio->lane[selected];
        if(lane->head!=lane->tail){
            if(lane->active){
                if(!selected && audio->reset_pending && audio->reset_at==lane->tail){
                    lane->state=0;lane->accumulator=128;
                    audio->reset_pending=0;audio->boundary_pending=1;
                }
                if(selected && lane->active==2){
                    lane->state=0;lane->accumulator=128;lane->active=1;
                    lane->volume=lane->pending_volume;
                }
                lane->packed=lane->ring[lane->tail];
                lane->tail++;
                if(lane->tail==(selected?96:192))lane->tail=0;
            }
        }else if((!selected && lane->active) || (selected && lane->active==1)){
            if(lane->eof){lane->active=0;lane->volume=0;}
            else lane->underrun=1;
        }
    }
    return mixed<0?0:mixed>255?255:(uint8_t)mixed;
}
