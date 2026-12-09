/* Optional local search worker. No HTTP/curl work runs in Room or under g_lock.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>
#include <time.h>
#include <errno.h>

static int64_t uf_external_ms(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return (int64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
static int uf_external_io(int fd,void *buffer,size_t size,int writing,int64_t deadline){
    uint8_t *p=buffer;
    while(size){
        int64_t left=deadline-uf_external_ms();
        if(left<=0)return 0;
        struct pollfd pollfd={fd,writing?POLLOUT:POLLIN,0};
        int ready=poll(&pollfd,1,(int)left);
        if(ready<0&&errno==EINTR)continue;
        if(ready<=0)return 0;
        ssize_t n=writing?send(fd,p,size,MSG_NOSIGNAL):recv(fd,p,size,0);
        if(n<0&&(errno==EINTR||errno==EAGAIN||errno==EWOULDBLOCK))continue;
        if(n<=0)return 0;
        p+=n;size-=(size_t)n;
    }
    return 1;
}
static void uf_external_refresh(unfs_session *s,const uint8_t *query,uint8_t length,uint32_t maximum){
    const char *path=getenv("UZENET_UNFS_EXTERNAL_SOCKET");
    struct sockaddr_un address;
    if(!path||!*path||strlen(path)>=sizeof(address.sun_path))return;
    int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
    if(fd<0)return;
    memset(&address,0,sizeof(address));address.sun_family=AF_UNIX;
    strcpy(address.sun_path,path);
    int64_t deadline=uf_external_ms()+7500;
    if(connect(fd,(struct sockaddr*)&address,sizeof(address))<0){
        if(errno!=EINPROGRESS&&errno!=EAGAIN){close(fd);return;}
        struct pollfd p={fd,POLLOUT,0};
        int error=0;socklen_t bytes=sizeof(error);
        if(poll(&p,1,100)<=0||getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&bytes)||error){close(fd);return;}
    }
    /* Only the configured Room UID (or root) may supply a snapshot pathname. */
    struct ucred peer;socklen_t peer_length=sizeof(peer);
    if(getsockopt(fd,SOL_SOCKET,SO_PEERCRED,&peer,&peer_length)||(peer.uid!=geteuid()&&peer.uid!=0)){
        close(fd);return;
    }
    uint8_t request[10+63+UF_QUERY_MAX];
    memcpy(request,"UNX1",4);request[4]=(uint8_t)strlen(s->mount_path);request[5]=length;
    uf_put32(request+6,maximum);memcpy(request+10,s->mount_path,request[4]);
    memcpy(request+10+request[4],query,length);
    uint8_t header[6];char snapshot[4096];
    int ok=uf_external_io(fd,request,10+request[4]+length,1,deadline)&&
           uf_external_io(fd,header,sizeof(header),0,deadline);
    unsigned n=ok?uf_get16(header+4):0;
    ok=ok&&!memcmp(header,"UNR1",4)&&n&&n<sizeof(snapshot);
    if(ok)ok=uf_external_io(fd,snapshot,n,0,deadline);
    close(fd);
    if(!ok||memchr(snapshot,0,n)||snapshot[0]!='/')return;
    snapshot[n]=0;
    sqlite3 *fresh=0;sqlite3_stmt *q=0;
    if(sqlite3_open_v2(snapshot,&fresh,SQLITE_OPEN_READONLY|SQLITE_OPEN_NOMUTEX,0)!=SQLITE_OK){
        if(fresh)sqlite3_close(fresh);
        return;
    }
    sqlite3_busy_timeout(fresh,100);
    int valid=sqlite3_exec(fresh,"BEGIN",0,0,0)==SQLITE_OK;
    uint32_t export=0;
    if(valid&&sqlite3_prepare_v2(fresh,"SELECT id,root FROM exports WHERE mount=?",-1,&q,0)==SQLITE_OK){
        sqlite3_bind_text(q,1,s->mount_path,-1,SQLITE_TRANSIENT);
        valid=0;
        if(sqlite3_step(q)==SQLITE_ROW){
            int root=open((const char*)sqlite3_column_text(q,1),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
            struct stat old,new;
            valid=root>=0&&!fstat(root,&new)&&!fstat(s->root_fd,&old)&&old.st_dev==new.st_dev&&old.st_ino==new.st_ino;
            if(root>=0)close(root);
            export=(uint32_t)sqlite3_column_int64(q,0);
        }
    }else valid=0;
    sqlite3_finalize(q);
    if(!valid){sqlite3_close(fresh);return;}
    sqlite3_close(s->db);s->db=fresh;s->export_id=export;s->list_valid=0;
}
