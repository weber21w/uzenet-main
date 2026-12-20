#define _POSIX_C_SOURCE 200809L
#include "../protocol.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <assert.h>
static uint32_t microseconds(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return(uint32_t)((uint64_t)t.tv_sec*1000000+t.tv_nsec/1000);}
static void exact(int fd,uint8_t *p,unsigned n){while(n){int got=read(fd,p,n);if(got<=0)exit(20);p+=got;n-=got;}}
static void output(int fd,const uint8_t *p,unsigned n){
    unsigned step=1;
    while(n){unsigned count=n<step?n:step;int got=write(fd,p,count);if(got<=0)exit(21);p+=got;n-=got;step=step%23+1;}
}
int main(int argc,char **argv){
    signal(SIGPIPE,SIG_IGN);
    if(argc==2&&!strcmp(argv[1],"udp-order")){
        nb_udp_tracker t={0};
        assert(!nb_udp_add(&t,0,4));assert(!nb_udp_add(&t,2,4));
        assert(t.unique==2&&t.next==1&&t.out_of_order==1&&t.highest_plus_one==3);
        assert(nb_udp_add(&t,2,4)==1&&t.unique==2&&t.duplicates==1);
        assert(!nb_udp_add(&t,1,4)&&t.next==3);
        assert(nb_udp_add(&t,4,4)==-1&&t.unique==3);
        assert(!nb_udp_add(&t,3,4)&&t.next==4&&t.unique==4);
        memset(&t,0,sizeof(t));assert(!nb_udp_add(&t,4095,4096));
        assert(t.highest_plus_one==4096&&t.next==0&&t.unique==1);
        assert(nb_udp_add(&t,4096,4097)==-1);return 0;
    }
    if(argc==2&&!strcmp(argv[1],"gaps")){
        nb_gaps g;nb_gap_init(&g,1000);
        const uint32_t gaps[]={1,50,51,150,151,300,301,1000,1001,2};
        for(unsigned i=0;i<10;i++)if(gaps[i]>g.limits[0])nb_gap_add(&g,gaps[i],i);
        assert(g.counts[0]==7&&g.counts[1]==5&&g.counts[2]==3&&g.counts[3]==1);
        assert(g.worst==1001&&g.worst_at==8);return 0;
    }
    if(argc==2&&!strcmp(argv[1],"timing")){
        assert(!nb_expired(1000,1001,300));
        assert(!nb_expired(1000,1000,300));
        assert(!nb_expired(1300,1000,300));
        assert(nb_expired(1301,1000,300));
        assert(!nb_expired(10,0xfffffff0UL,30));
        assert(nb_expired(20,0xfffffff0UL,30));
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"golden")){
        for(unsigned d=1;d<=2;d++){nb_sender s;nb_sender_init(&s,7,0x12345678,d);for(unsigned i=0;i<3*NB_FRAME;i++)putchar(nb_send(&s));}
        return 0;
    }
    if(argc!=3)return 2;
    int fd=socket(AF_INET,SOCK_STREAM,0);struct sockaddr_in address={0};address.sin_family=AF_INET;address.sin_port=htons(atoi(argv[1]));address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(connect(fd,(void*)&address,sizeof(address)))return 3;
    int enabled=1;setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&enabled,sizeof(enabled));
    uint8_t hello[20]={'U','Z','H','1'};nb_put32(hello+4,447443);nb_put32(hello+8,64000000);nb_put16(hello+12,NB_PAYLOAD);nb_put16(hello+14,2|NB_FLAG_GAPS);nb_put32(hello+16,nb_crc(hello,16));output(fd,hello,20);
    unsigned phase_count=0;
    for(;;){
        uint8_t cmd[32];exact(fd,cmd,sizeof(cmd));
        if(memcmp(cmd,"UZC1",4)||nb_u32(cmd+28)!=nb_crc(cmd,28))return 4;
        if(!cmd[5]){close(fd);return 0;}
        nb_stats stats={0};stats.phase=cmd[4];stats.mode=cmd[5];
        uint32_t down=nb_u32(cmd+8),up=nb_u32(cmd+12),seed=nb_u32(cmd+24);
        nb_receiver rx;nb_sender tx;nb_receiver_init(&rx,&stats,seed,NB_DOWN);nb_sender_init(&tx,stats.phase,seed,NB_UP);
        uint8_t ack[12]={'U','Z','A','1',cmd[4],cmd[5],0,0};nb_put32(ack+8,nb_crc(ack,8));output(fd,ack,sizeof(ack));
        nb_gaps gap_stats;nb_gap_init(&gap_stats,1000000);uint32_t start=microseconds(),last=start;unsigned received=0;
        int old=fcntl(fd,F_GETFL);fcntl(fd,F_SETFL,old|O_NONBLOCK);
        while(stats.down_blocks<down||stats.up_blocks<up){
            struct pollfd poller={fd,POLLIN|(stats.up_blocks<up?POLLOUT:0),0};
            if(poll(&poller,1,1000)<0)return 5;
            if(poller.revents&POLLIN){
                uint8_t b;int got=read(fd,&b,1);
                if(got==0)return 6;
                if(got>0){
                    uint32_t clock=microseconds(),gap=clock-last;last=clock;if(gap>stats.max_rx_gap_ticks)stats.max_rx_gap_ticks=gap;if(gap>gap_stats.limits[0])nb_gap_add(&gap_stats,gap,stats.down_blocks*NB_FRAME+rx.at);
                    if(!strcmp(argv[2],"disconnect")&&++received==100){close(fd);return 0;}
                    if(nb_receive(&rx,b)<0){stats.status=NB_BAD_FRAME;break;}
                }
            }
            if(stats.up_blocks<up&&(poller.revents&POLLOUT)){
                uint16_t at=tx.at;uint8_t b=nb_send(&tx);
                if(!strcmp(argv[2],"corrupt-up")&&!phase_count&&at==20)b^=1;
                if(write(fd,&b,1)!=1)return 7;
                if(at>=12&&at<NB_FRAME-4)++stats.up_bytes;
                stats.up_blocks=tx.seq;
            }
            if(microseconds()-start>10000000)return 8;
        }
        fcntl(fd,F_SETFL,old);stats.elapsed_ticks=microseconds()-start;
        uint8_t result[NB_RESULT];nb_result(result,&stats);output(fd,result,sizeof(result));
        uint8_t gap_bytes[NB_GAPS];nb_gap_record(gap_bytes,&gap_stats,stats.phase,stats.down_blocks*NB_FRAME+rx.at);output(fd,gap_bytes,sizeof(gap_bytes));
        if(stats.status){close(fd);return 0;}
        /* Corrupt the first upload-bearing phase rather than download phases. */
        if(up)++phase_count;
    }
}
