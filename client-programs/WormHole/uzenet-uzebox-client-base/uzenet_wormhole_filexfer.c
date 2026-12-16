#include "uzenet_wormhole_filexfer.h"
#include "../src/uw_sha256.h"
#include <string.h>

UzeWormholeTransitResult UzeWormholeSendFile(UzeWormholeTransitLink *link,
                                             uint32_t filesize,
                                             UzeWormholeFileReadFn read_fn,void *read_ctx,
                                             UzeWormholeFileProgressFn progress,void *progress_ctx,
                                             uint8_t frame[UW_TRANSIT_FRAME_MAX],
                                             uint16_t timeout_frames)
{
    uw_sha256_ctx hash;
    uint8_t digest[32];
    uint32_t done=0u;
    size_t n,plain_n;
    UzeWormholeTransitResult r=UZE_WORM_TRANSIT_IO_FAILED;
    if(!link||!read_fn||!frame) return UZE_WORM_TRANSIT_BAD_ARG;
    uw_sha256_init(&hash);
    while(done<filesize){
        const uint32_t left=filesize-done;
        const size_t want=left>UW_TRANSIT_RECORD_MAX?UW_TRANSIT_RECORD_MAX:(size_t)left;
        uint8_t *plain=frame+UW_TRANSIT_FRAME_OVERHEAD;
        if(!read_fn(read_ctx,plain,want,&n)||n==0u||n>want) goto done;
        uw_sha256_update(&hash,plain,n);
        r=UzeWormholeTransitSendRecord(link,plain,n,frame);
        if(r!=UZE_WORM_TRANSIT_OK) goto done;
        done+=(uint32_t)n;
        if(progress) progress(progress_ctx,done,filesize);
    }
    uw_sha256_final(&hash,digest);
    r=UzeWormholeTransitReceiveRecord(link,frame,&plain_n,timeout_frames);
    if(r!=UZE_WORM_TRANSIT_OK) goto done;
    if(!uw_filexfer_parse_transit_ack(frame+UW_TRANSIT_FRAME_OVERHEAD,plain_n,digest)) r=UZE_WORM_TRANSIT_CRYPTO_FAILED;
    else r=UZE_WORM_TRANSIT_OK;
done:
    memset(digest,0,sizeof(digest));
    return r;
}

UzeWormholeTransitResult UzeWormholeReceiveFile(UzeWormholeTransitLink *link,
                                                uint32_t filesize,
                                                UzeWormholeFileWriteFn write_fn,void *write_ctx,
                                                UzeWormholeFileProgressFn progress,void *progress_ctx,
                                                uint8_t frame[UW_TRANSIT_FRAME_MAX],
                                                uint16_t timeout_frames)
{
    uw_sha256_ctx hash;
    uint8_t digest[32];
    uint32_t done=0u;
    size_t n,ack_n;
    UzeWormholeTransitResult r=UZE_WORM_TRANSIT_IO_FAILED;
    if(!link||!write_fn||!frame) return UZE_WORM_TRANSIT_BAD_ARG;
    uw_sha256_init(&hash);
    while(done<filesize){
        r=UzeWormholeTransitReceiveRecord(link,frame,&n,timeout_frames);
        if(r!=UZE_WORM_TRANSIT_OK) goto done;
        if(n==0u||n>(size_t)(filesize-done)) { r=UZE_WORM_TRANSIT_IO_FAILED; goto done; }
        if(!write_fn(write_ctx,frame+UW_TRANSIT_FRAME_OVERHEAD,n)) { r=UZE_WORM_TRANSIT_IO_FAILED; goto done; }
        uw_sha256_update(&hash,frame+UW_TRANSIT_FRAME_OVERHEAD,n);
        done+=(uint32_t)n;
        if(progress) progress(progress_ctx,done,filesize);
    }
    uw_sha256_final(&hash,digest);
    if(!uw_filexfer_build_transit_ack(digest,frame+UW_TRANSIT_FRAME_OVERHEAD,
                                      UW_TRANSIT_RECORD_MAX,&ack_n)){
        r=UZE_WORM_TRANSIT_IO_FAILED;
        goto done;
    }
    r=UzeWormholeTransitSendRecord(link,frame+UW_TRANSIT_FRAME_OVERHEAD,ack_n,frame);
done:
    memset(digest,0,sizeof(digest));
    return r;
}
