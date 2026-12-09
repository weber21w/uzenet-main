#ifndef UZENET_RADIO_DEBUG_H
#define UZENET_RADIO_DEBUG_H
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef RADIO_FW_DEBUG_DIRECTORY
#define RADIO_FW_DEBUG_DIRECTORY "/var/lib/uzenet-radio/debug"
#endif
#define UR_FW_DEBUG_LIMIT (1024*1024)
static const char *g_fw_debug_directory=RADIO_FW_DEBUG_DIRECTORY;
static pthread_mutex_t g_fw_debug_lock=PTHREAD_MUTEX_INITIALIZER;
static struct {uint64_t at;uint16_t uid;uint8_t count;} g_fw_debug_budget[64];
/* Numeric UNDIAG pages 0-10 and client audio timing page 11. Caller must have authenticated the UID
 * and required Radio Hello. No response is sent into the audio/control UI. */
static int ur_fw_debug_log(uint16_t uid,const uint8_t *p,unsigned n,uint64_t now)
{
    if(!uid || uid==65535u || n!=29u || memcmp(p,"DBG\1",4) || p[4]>11u)return 0;
    pthread_mutex_lock(&g_fw_debug_lock);
    unsigned slot=64,empty=64;
    for(unsigned i=0;i<64;i++){
        if(g_fw_debug_budget[i].uid==uid){slot=i;break;}
        if(empty==64 && (!g_fw_debug_budget[i].uid || now<g_fw_debug_budget[i].at || now-g_fw_debug_budget[i].at>=60u))empty=i;
    }
    if(slot==64)slot=empty;
    int result=0,dir=-1,fd=-1;
    if(slot==64)goto done;
    if(g_fw_debug_budget[slot].uid!=uid || now<g_fw_debug_budget[slot].at || now-g_fw_debug_budget[slot].at>=60u){
        g_fw_debug_budget[slot].uid=uid;g_fw_debug_budget[slot].at=now;g_fw_debug_budget[slot].count=0;
    }
    if(g_fw_debug_budget[slot].count>=44u)goto done;
    ++g_fw_debug_budget[slot].count;
    if(mkdir(g_fw_debug_directory,0700) && errno!=EEXIST)goto done;
    dir=open(g_fw_debug_directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(dir<0)goto done;
    fd=openat(dir,"firmware-current.jsonl",O_WRONLY|O_CREAT|O_APPEND|O_NOFOLLOW|O_NONBLOCK,0600);
    if(fd<0)goto done;
    struct stat st;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode))goto done;
    if(st.st_size>=UR_FW_DEBUG_LIMIT){
        close(fd);fd=-1;
        if(renameat(dir,"firmware-current.jsonl",dir,"firmware-previous.jsonl"))goto done;
        fd=openat(dir,"firmware-current.jsonl",O_WRONLY|O_CREAT|O_APPEND|O_NOFOLLOW|O_NONBLOCK,0600);
        if(fd<0)goto done;
    }
    uint32_t w[6];
    for(unsigned i=0;i<6;i++)w[i]=(uint32_t)p[5+4*i]|(uint32_t)p[6+4*i]<<8|(uint32_t)p[7+4*i]<<16|(uint32_t)p[8+4*i]<<24;
    char line[256];
    int length=snprintf(line,sizeof line,"{\"time\":%llu,\"uid\":%u,\"page\":%u,\"words\":[%lu,%lu,%lu,%lu,%lu,%lu]}\n",
        (unsigned long long)now,uid,p[4],(unsigned long)w[0],(unsigned long)w[1],(unsigned long)w[2],(unsigned long)w[3],(unsigned long)w[4],(unsigned long)w[5]);
    if(length<=0 || (unsigned)length>=sizeof line)goto done;
    unsigned written=0;
    while(written<(unsigned)length){
        ssize_t count=write(fd,line+written,(unsigned)length-written);
        if(count<0 && errno==EINTR)continue;
        if(count<=0)goto done;
        written+=(unsigned)count;
    }
    result=1;
done:
    if(fd>=0)close(fd);
    if(dir>=0)close(dir);
    pthread_mutex_unlock(&g_fw_debug_lock);
    return result;
}
#endif
