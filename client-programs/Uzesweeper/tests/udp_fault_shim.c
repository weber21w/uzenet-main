/* Test-only UDP redirection. Preserve the application's original peer addresses
 * and authenticated datagrams; TCP, UART and game memory are untouched. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>

static ssize_t (*real_sendto)(int,const void *,size_t,int,const struct sockaddr *,socklen_t);
static ssize_t (*real_recvfrom)(int,void *,size_t,int,struct sockaddr *,socklen_t *);
static struct sockaddr_in proxy;
static int enabled;
static int (*real_clock_gettime)(clockid_t,struct timespec *);
static volatile uint64_t *room_clock;
__attribute__((constructor)) static void initialize(void){
    real_sendto=dlsym(RTLD_NEXT,"sendto");real_recvfrom=dlsym(RTLD_NEXT,"recvfrom");
    real_clock_gettime=dlsym(RTLD_NEXT,"clock_gettime");
    /* Only the private Room executable uses the shared test clock. SSL
     * certificate dates, the debugger, compiler and emulator retain real time. */
    const char *clock_file=getenv("UZSW_TEST_ROOM_CLOCK");char executable[4096];
    ssize_t used=readlink("/proc/self/exe",executable,sizeof(executable)-1);
    if(clock_file && used>0){
        executable[used]=0;const char *name=strrchr(executable,'/');
        if(name && !strcmp(name+1,"room")){
            int fd=open(clock_file,O_RDONLY);
            if(fd>=0){void *map=mmap(NULL,8,PROT_READ,MAP_SHARED,fd,0);close(fd);if(map!=MAP_FAILED)room_clock=map;}
        }
    }
    const char *port=getenv("UZSW_TEST_UDP_PROXY");
    if(port){proxy.sin_family=AF_INET;proxy.sin_addr.s_addr=htonl(INADDR_LOOPBACK);proxy.sin_port=htons(atoi(port));enabled=1;}
}
int clock_gettime(clockid_t which,struct timespec *value){
    if(!real_clock_gettime)real_clock_gettime=dlsym(RTLD_NEXT,"clock_gettime");
    if(room_clock && which==CLOCK_MONOTONIC){
        uint64_t us=*room_clock;value->tv_sec=us/1000000;value->tv_nsec=(us%1000000)*1000;return 0;
    }
    return real_clock_gettime(which,value);
}
static int datagram(int fd){int type=0;socklen_t n=sizeof(type);return !getsockopt(fd,SOL_SOCKET,SO_TYPE,&type,&n)&&type==SOCK_DGRAM;}
ssize_t sendto(int fd,const void *data,size_t n,int flags,const struct sockaddr *to,socklen_t length){
    if(!enabled || !to || to->sa_family!=AF_INET || !datagram(fd))return real_sendto(fd,data,n,flags,to,length);
    if(n>65507-10){errno=EMSGSIZE;return -1;}
    const struct sockaddr_in *peer=(const struct sockaddr_in *)to;
    unsigned char packet[65507];memcpy(packet,"USFP",4);
    memcpy(packet+4,&peer->sin_addr.s_addr,4);memcpy(packet+8,&peer->sin_port,2);memcpy(packet+10,data,n);
    ssize_t sent=real_sendto(fd,packet,n+10,flags,(const struct sockaddr *)&proxy,sizeof(proxy));
    return sent<0?sent:(ssize_t)n;
}
ssize_t recvfrom(int fd,void *data,size_t n,int flags,struct sockaddr *from,socklen_t *length){
    if(!enabled || !datagram(fd))return real_recvfrom(fd,data,n,flags,from,length);
    unsigned char packet[65536];struct sockaddr_storage source;socklen_t size=sizeof(source);
    ssize_t got=real_recvfrom(fd,packet,sizeof(packet),flags,(struct sockaddr *)&source,&size);
    if(got<0)return got;
    unsigned char *body=packet;size_t used=got;
    if(used>=10&&!memcmp(packet,"USFP",4)){
        struct sockaddr_in peer={0};peer.sin_family=AF_INET;
        memcpy(&peer.sin_addr.s_addr,packet+4,4);memcpy(&peer.sin_port,packet+8,2);
        memcpy(&source,&peer,sizeof(peer));size=sizeof(peer);body+=10;used-=10;
    }
    if(from&&length){memcpy(from,&source,*length<size?*length:size);*length=size;}
    memcpy(data,body,n<used?n:used);return (flags&MSG_TRUNC)?(ssize_t)used:(ssize_t)(n<used?n:used);
}
