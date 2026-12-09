/* Exercise the actual shared output throttle over a local socket pair. */
#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
int main(void){
    client_t *c = calloc(1, sizeof(*c));
    assert(c);
    int fd[2]; assert(socketpair(AF_UNIX, SOCK_STREAM, 0, fd)==0);
    c->fd=fd[0]; pthread_mutex_init(&c->send_lock, NULL);
    c->last_refill=now_us(); c->tokens=0;
    uint8_t data[1000]={0};
    uint64_t start=now_us();
    for(int i=0;i<8;i++) assert(send_data_all(c,data,sizeof(data)));
    uint64_t elapsed=now_us()-start;
    /* 8000 / 40000 = 200 ms. Allow scheduler/clock tolerance. */
    assert(elapsed>=190000 && elapsed<2000000);
    assert(recv(fd[1],data,sizeof(data),MSG_WAITALL)==sizeof(data));
    /* The exclusive boot sender has its own per-transfer rate. It must not
     * inherit this 40 KB/s ceiling, even after the normal token bucket empties. */
    c->boot_active=1;c->boot_owner=pthread_self();c->tokens=0;
    uint64_t refill=c->last_refill;
    start=now_us();
    for(int i=0;i<64;i++) assert(send_data_all(c,data,sizeof(data)));
    elapsed=now_us()-start;
    assert(elapsed<1000000); /* A second 40 KB/s throttle would take 1.6 s. */
    assert(c->tokens==0 && c->last_refill==refill);
    c->boot_active=0;c->last_refill=now_us();
    start=now_us();assert(send_data_all(c,data,sizeof(data)));
    assert(now_us()-start>=20000); /* Normal throttle resumes after boot. */
    close(fd[0]);close(fd[1]);pthread_mutex_destroy(&c->send_lock);free(c);
    puts("PASS: normal Room output stays at 40000 bytes/sec; exclusive boot output uses its own pacing; normal limit resumes");
    return 0;
}
