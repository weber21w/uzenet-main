#define main room_main_unused
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
static void expect(int fd,int level,int name,int expected){
    int actual=0;socklen_t n=sizeof(actual);
    assert(getsockopt(fd,level,name,&actual,&n)==0);assert(actual==expected);
}
int main(void){
    int fd=socket(AF_INET,SOCK_STREAM,0);assert(fd>=0);
    assert(set_tcp_liveness(fd));
    expect(fd,SOL_SOCKET,SO_KEEPALIVE,1);
    expect(fd,IPPROTO_TCP,TCP_KEEPIDLE,30);
    expect(fd,IPPROTO_TCP,TCP_KEEPINTVL,10);
    expect(fd,IPPROTO_TCP,TCP_KEEPCNT,3);
    expect(fd,IPPROTO_TCP,TCP_USER_TIMEOUT,60000);
    close(fd);assert(!set_tcp_liveness(-1));
    puts("PASS: kernel TCP liveness options and failure reporting");
}
