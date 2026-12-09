#define _GNU_SOURCE
#include "native.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/syscall.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

static _Thread_local const char *component="native";
static _Thread_local unsigned uid, seq, lost;
static _Thread_local uint64_t actor_id;
void ua_actor(const char *name, unsigned user){
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
    if(!actor_id || !user || (uid && uid!=user) || strcmp(name,component))
        actor_id=(uint64_t)ts.tv_sec*1000000000+ts.tv_nsec;
    component=name;uid=user;
}
static void escape(char *out,const char *in,size_t cap){
    size_t i=0; if(!in)in="";
    for(;*in && i+7<cap;in++){
        unsigned char c=(unsigned char)*in;
        if(c<32 || c>=127 || c=='"' || c=='\\'){
            i+=(size_t)snprintf(out+i,cap-i,"\\u%04x",c);
        }else out[i++]=(char)c;
    }out[i]=0;
}
void ua_event(const char *event,const char *key,const char *value,int status){
    int saved=errno;
    const char *path=getenv("UZENET_AUDIT_SOCKET");
    if(!path || !*path){errno=saved;return;}
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    if(strlen(path)>=sizeof(addr.sun_path)){errno=saved;return;}
    strcpy(addr.sun_path,path);
    /* Per-emission socket avoids thread lifetime fd leaks and destructor work. */
    int fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if(fd<0){lost++;errno=saved;return;}
    char val[1153],ev[193],comp[193],wire[2300];
    escape(val,value,sizeof(val));escape(ev,event,sizeof(ev));escape(comp,component,sizeof(comp));
    /* Keys are static call-site constants; never use an incoming payload key. */
    if(!key || (strcmp(key,"ip") && strcmp(key,"destination") && strcmp(key,"certificate_sha256") && strcmp(key,"operation")))key="reason";
    struct timespec ts;clock_gettime(CLOCK_REALTIME,&ts);
    int n=snprintf(wire,sizeof(wire),"{\"component\":\"%s\",\"event\":\"%s\",\"user_id\":%u,\"connection_id\":\"%d-%ld-%llu\",\"pid\":%d,\"tid\":%ld,\"seq\":%u,\"producer_lost\":%u,\"time_ns\":%llu,\"%s\":\"%s\",\"status\":%d}",comp,ev,uid,getpid(),syscall(SYS_gettid),(unsigned long long)actor_id,getpid(),syscall(SYS_gettid),++seq,lost,(unsigned long long)ts.tv_sec*1000000000+ts.tv_nsec,key,val,status);
    if(n>0 && (size_t)n<sizeof(wire) && sendto(fd,wire,n,MSG_DONTWAIT|MSG_NOSIGNAL,(struct sockaddr*)&addr,sizeof(addr))==n)lost=0;else lost++;
    close(fd);errno=saved;
}
/* ELF interposition also captures libcurl/FFmpeg connections, including redirect
 * destinations. The syscall preserves libc connect semantics on Linux. EINPROGRESS
 * is an initiation result, not proof that the remote endpoint accepted it. */
int connect(int fd,const struct sockaddr *addr,socklen_t len){
    char ip[INET6_ADDRSTRLEN+16],host[INET6_ADDRSTRLEN];unsigned port=0;
    int network=0;
    if(addr && addr->sa_family==AF_INET && len>=sizeof(struct sockaddr_in)){
        const struct sockaddr_in *a=(const void*)addr;
        inet_ntop(AF_INET,&a->sin_addr,host,sizeof(host));port=ntohs(a->sin_port);network=1;
    }else if(addr && addr->sa_family==AF_INET6 && len>=sizeof(struct sockaddr_in6)){
        const struct sockaddr_in6 *a=(const void*)addr;
        inet_ntop(AF_INET6,&a->sin6_addr,host,sizeof(host));port=ntohs(a->sin6_port);network=1;
    }
    if(network){snprintf(ip,sizeof(ip),"[%s]:%u",host,port);ua_event("network.connect_attempt","destination",ip,0);}
    int rc=(int)syscall(SYS_connect,fd,addr,len);int saved=errno;
    if(network)ua_event("network.connect_result","destination",ip,rc==0?0:saved);
    errno=saved;return rc;
}
