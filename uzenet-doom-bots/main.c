#define _POSIX_C_SOURCE 200809L
#include "transport.h"
#include <dlfcn.h>
#include <errno.h>
#include <getopt.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t stopping;
static void stop(int signal_number){(void)signal_number;stopping=1;}
typedef struct {
    void *library;
    int (*init)(const char *,uint16_t,uint8_t,uint8_t);
    size_t (*state)(uint8_t *,size_t);
    int (*restore)(const uint8_t *,size_t,uint8_t);
    void (*step)(const uint8_t *,uint8_t);
    void (*bot)(uint8_t,uint8_t *);
    uint32_t (*frame)(void);
    void (*config)(uint8_t,uint8_t *);
    const uint8_t *(*bundle_hash)(void);
    const char *name;
} Simulation;
static const char *maps[]={"E1M1","MAP01","MAP07","MAP32","GDM03","DW501"};
static int load_simulation(Simulation *s,const char *directory,unsigned map){
    char path[4096],name[16];snprintf(name,sizeof name,"%s",maps[map]);
    for(unsigned i=0;name[i];i++)if(name[i]>='A' && name[i]<='Z')name[i]+='a'-'A';
    if(snprintf(path,sizeof path,"%s/%s.so",directory,name)>=(int)sizeof path)return 0;
    memset(s,0,sizeof(*s));s->library=dlopen(path,RTLD_NOW|RTLD_LOCAL);s->name=maps[map];
    if(!s->library){fprintf(stderr,"Cannot load %s: %s\n",path,dlerror());return 0;}
#define LOAD(field,symbol) *(void **)(&s->field)=dlsym(s->library,symbol);if(!s->field)return 0
    LOAD(init,"doom_sim_init");LOAD(state,"doom_sim_state");LOAD(restore,"doom_sim_restore");
    LOAD(step,"doom_sim_step");LOAD(bot,"doom_sim_bot");LOAD(frame,"doom_sim_frame");LOAD(config,"doom_sim_config");
    LOAD(bundle_hash,"doom_sim_bundle_hash");
#undef LOAD
    return 1;
}
enum {CONNECT,POLLING,PLAY,JOIN};
typedef struct {
    BotNet net;unsigned used,stage,granted,snapshot_ready;uint16_t epoch,offset;
    uint8_t pads[12],input[3],snapshot[1536];uint32_t wire;
} Seat;
typedef struct {
    SSL_CTX *context;const BotOptions *options;uint8_t match[8],config[19];
    BotNet net;int result,done;pthread_mutex_t mutex;pthread_t thread;
} Opening;
static void *open_seat(void *data){
    Opening *job=data;int result=bot_net_open(&job->net,job->context,job->options,job->match,job->config);
    pthread_mutex_lock(&job->mutex);job->result=result;job->done=1;pthread_mutex_unlock(&job->mutex);return NULL;
}
static unsigned active_seats(Seat seats[3]){unsigned n=0;for(unsigned i=0;i<3;i++)n+=seats[i].used;return n;}
static int worker(SSL_CTX *context,const BotOptions *options,Simulation *sim,const char *bundle,
                  const uint8_t match[8],const uint8_t config[19],unsigned limit,unsigned max_bots,const char *trace_directory){
    Seat seats[3]={0};Opening job={.context=context,.options=options};
    pthread_mutex_init(&job.mutex,NULL);memcpy(job.match,match,8);memcpy(job.config,config,19);
    unsigned opening=0,initialized=0,started=0,humans=1,samples_ready=0;
    uint16_t epoch=0;uint32_t last_open=bot_now()-1000,last_log=bot_now(),last_frame=0,last_progress=bot_now();
    size_t state_size=sim->state(NULL,0);uint8_t snapshot[1536];
    if(state_size>sizeof snapshot)return 1;
    FILE *trace=NULL;size_t trace_bytes=0;
    if(trace_directory){
        char path[4096],name[17];for(unsigned i=0;i<8;i++)snprintf(name+2*i,3,"%02x",match[i]);
        if(snprintf(path,sizeof path,"%s/%s.bin",trace_directory,name)>=(int)sizeof path)return 1;
        int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
        if(fd<0){fprintf(stderr,"Cannot create state trace: %s\n",strerror(errno));return 1;}
        trace=fdopen(fd,"wb");if(!trace){close(fd);return 1;}
    }
    for(;;){
        uint32_t now=bot_now();
        if(opening){
            pthread_mutex_lock(&job.mutex);int done=job.done;pthread_mutex_unlock(&job.mutex);
            if(done){
                pthread_join(job.thread,NULL);opening=0;
                if(job.result){
                    for(unsigned i=0;i<3;i++)if(!seats[i].used){
                        memset(&seats[i],0,sizeof seats[i]);seats[i].net=job.net;seats[i].used=1;seats[i].stage=POLLING;
                        fprintf(stdout,"%s: native bot claimed seat %u\n",sim->name,job.net.seat+1u);break;
                    }
                }else if(!active_seats(seats))break;
            }
        }
        for(unsigned i=0;i<3;i++)if(seats[i].used){
            Seat *s=&seats[i];BotNet *n=&s->net;
            if(!bot_net_pump(n,now)){
                fprintf(stdout,"%s: seat %u released (network state %u, reason %u)\n",sim->name,n->seat+1u,n->client.state,n->client.error);
                bot_net_close(n);s->used=0;samples_ready=0;continue;
            }
            if(n->reply_n){
                uint8_t status=n->reply[2];unsigned length=n->reply_n;n->reply_n=0;
                if(status&(UE_ERROR|UE_REPAIR)){
                    fprintf(stderr,"%s: seat %u command failed: status %u, detail %u\n",sim->name,n->seat+1u,status,length>3?n->reply[3]:0);
                    goto fail;
                }
                if(s->stage==POLLING && (status&UE_OK)){
                    if(length!=10 || n->reply[5]!=3)goto fail;
                    if(!initialized){
                        uint16_t seed=n->reply[6]|((uint16_t)n->reply[7]<<8);
                        if(!sim->init(bundle,seed,n->reply[4],limit))goto fail;
                        initialized=1;humans=n->reply[4];
                    }
                    s->stage=PLAY;
                }else if(s->stage==PLAY){
                    if(status==UE_JOINING){
                        if(length!=5 || n->reply[3]!=2)goto fail;
                        s->stage=JOIN;s->offset=0;s->snapshot_ready=0;s->granted=0;samples_ready=0;
                    }else if(status&UE_OK){
                        if(length!=15)goto fail;
                        memcpy(s->pads,n->reply+3,12);s->wire=n->endpoint.frame;s->granted=1;
                    }
                }else if(s->stage==JOIN && (status&UE_OK)){
                    if(s->offset<state_size){
                        if(length!=19)goto fail;
                        unsigned count=state_size-s->offset;if(count>16)count=16;
                        memcpy(s->snapshot+s->offset,n->reply+3,count);s->offset+=count;
                    }else{
                        s->epoch=n->client.lobby.epoch;s->snapshot_ready=1;s->stage=PLAY;
                    }
                }
            }
            if(s->stage==POLLING)bot_net_command(n,UE_POLL,NULL,0,now);
            else if(s->stage==JOIN){
                uint8_t request[4]={s->offset,s->offset>>8,state_size,state_size>>8};
                if(s->offset==state_size)request[0]=request[1]=255;
                bot_net_command(n,UE_JOIN,request,s->offset==state_size?4:2,now);
            }else if(s->stage==PLAY && n->client.join.reset && n->client.join.primed!=2){
                const uint8_t neutral[3]={0};
                bot_net_command(n,UE_EXCHANGE,neutral,sizeof neutral,now);
            }
        }
        unsigned count=active_seats(seats);if(started && !count && !opening)break;
        unsigned ready=0,restored=0;Seat *first=NULL;
        for(unsigned i=0;i<3;i++)if(seats[i].used){
            Seat *s=&seats[i];if(!first)first=s;
            if(s->stage==PLAY)ready++;
            if(s->snapshot_ready && (s->epoch!=epoch || !restored)){
                if(!restored){memcpy(snapshot,s->snapshot,state_size);restored=1;}
                else if(memcmp(snapshot,s->snapshot,state_size))goto fail;
            }
        }
        if(count && ready==count && first){
            if(restored){
                epoch=first->net.client.lobby.epoch;humans=first->net.client.lobby.active;
                for(unsigned i=0;i<3;i++)if(seats[i].used){
                    if(!seats[i].snapshot_ready || seats[i].epoch!=epoch){ready=0;break;}
                }
                if(ready){
                    if(!sim->restore(snapshot,state_size,humans))goto fail;
                    for(unsigned i=0;i<3;i++){seats[i].snapshot_ready=0;seats[i].granted=0;}
                    samples_ready=0;fprintf(stdout,"%s: synchronized epoch %u, humans %02X, game tick %u\n",sim->name,epoch,humans,sim->frame());
                }
            }
            if(ready){
                started=1;unsigned granted=0;
                for(unsigned i=0;i<3;i++)if(seats[i].used && seats[i].granted)granted++;
                if(granted==count){
                    for(unsigned i=0;i<3;i++)if(seats[i].used &&
                        (seats[i].wire!=first->wire || memcmp(seats[i].pads,first->pads,12)))goto fail;
                    sim->step(first->pads,humans);samples_ready=0;
                    if(trace){
                        uint32_t wire=first->wire;uint8_t header[8]={epoch,epoch>>8,wire,wire>>8,wire>>16,wire>>24,state_size,state_size>>8};
                        sim->state(snapshot,sizeof snapshot);
                        if(fwrite(header,1,sizeof header,trace)!=sizeof header || fwrite(snapshot,1,state_size,trace)!=state_size || fflush(trace))goto fail;
                        trace_bytes+=sizeof header+state_size;
                        if(trace_bytes>=32u*1024u*1024u){fclose(trace);trace=NULL;}
                    }
                    for(unsigned i=0;i<3;i++)seats[i].granted=0;
                    last_progress=now;
                }
                if(!samples_ready){
                    for(unsigned i=0;i<3;i++)if(seats[i].used)sim->bot(seats[i].net.seat,seats[i].input);
                    samples_ready=1;
                }
                for(unsigned i=0;i<3;i++)if(seats[i].used && !seats[i].granted)
                    bot_net_command(&seats[i].net,UE_EXCHANGE,seats[i].input,3,now);
            }
        }
        if(!stopping && !opening && count<max_bots && now-last_open>=1000 && (!count || (ready==count && first && first->net.client.lobby.phase!=1))){
            unsigned occupied=first?(first->net.client.lobby.active|first->net.client.lobby.pending):1;
            if(occupied!=15){
                job.done=job.result=0;last_open=now;
                if(pthread_create(&job.thread,NULL,open_seat,&job))goto fail;
                opening=1;
            }
        }
        if(now-last_log>=5000 && initialized){
            uint32_t direct=0,relay=0;unsigned paths=0,owned=0;
            for(unsigned i=0;i<3;i++)if(seats[i].used){direct+=seats[i].net.direct_packets;relay+=seats[i].net.relay_packets;paths|=ud_mask(&seats[i].net.client,now);owned|=1u<<seats[i].net.seat;}
            fprintf(stdout,"%s: tick %u, %.1f Hz, bots %02X, direct peers %02X, direct packets %u, relay packets %u%s\n",sim->name,sim->frame(),(uint16_t)(sim->frame()-last_frame)*1000.0/(now-last_log),owned,paths,direct,relay,now-last_progress>5000?", waiting for peers":"");
            last_log=now;last_frame=sim->frame();
        }
        if(stopping && !count && !opening)break;
        struct pollfd sockets[3];unsigned used=0;
        for(unsigned i=0;i<3;i++)if(seats[i].used)sockets[used++]=(struct pollfd){.fd=seats[i].net.udp,.events=POLLIN};
        poll(sockets,used,1);
    }
    if(trace)fclose(trace);
    pthread_mutex_destroy(&job.mutex);return 0;
fail:
    if(opening){pthread_join(job.thread,NULL);if(job.result)bot_net_close(&job.net);}
    for(unsigned i=0;i<3;i++)if(seats[i].used)bot_net_close(&seats[i].net);
    if(trace)fclose(trace);
    pthread_mutex_destroy(&job.mutex);return 1;
}
static void print_match(const uint8_t match[8]){for(unsigned i=0;i<8;i++)printf("%02x",match[i]);}
/* Read one UNBT list: 1 = list, 0 = denied/unsupported, -1 = link failed.
 * Bytes before the header (an idle "!M" beacon sent before the first
 * command) are skipped. */
static int read_bot_list(SSL *tls,uint8_t *reply){
    uint8_t b=0;
    for(unsigned skipped=0;;skipped++){
        if(skipped>=64 || !bot_tls_record(tls,NULL,0,&b,1))return -1;
        if(b=='U')break;
    }
    reply[0]=b;
    if(!bot_tls_record(tls,NULL,0,reply+1,UR_BOT_LIST_HEADER-1))return -1;
    if(memcmp(reply,"UNBT",4) || reply[4]!=1 || reply[5] || reply[6]>UR_BOT_LIST_MAX)return 0;
    if(!bot_tls_record(tls,NULL,0,reply+UR_BOT_LIST_HEADER,reply[6]*UR_BOT_LIST_RECORD))return -1;
    return 1;
}
int main(int argc,char **argv){
    BotOptions options={.port="34567"};const char *bundle=NULL,*modules="build",*trace_directory=NULL;
    unsigned max_bots=3,max_games=8;int once=0,list_only=0;
    static const struct option flags[]={
        {"server",1,0,'s'},{"port",1,0,'p'},{"cert",1,0,'c'},{"key",1,0,'k'},{"ca",1,0,'a'},
        {"bundle",1,0,'b'},{"modules",1,0,'m'},{"max-bots",1,0,'n'},{"max-games",1,0,'g'},
        {"once",0,0,'1'},{"list",0,0,'l'},{"trace-dir",1,0,'t'},{0,0,0,0}};
    int flag;
    while((flag=getopt_long(argc,argv,"",flags,NULL))!=-1)switch(flag){
    case 's':options.server=optarg;break;case 'p':options.port=optarg;break;
    case 'c':options.certificate=optarg;break;case 'k':options.key=optarg;break;case 'a':options.ca=optarg;break;
    case 'b':bundle=optarg;break;case 'm':modules=optarg;break;
    case 't':trace_directory=optarg;break;
    case 'n':max_bots=(unsigned)strtoul(optarg,NULL,10);break;case 'g':max_games=(unsigned)strtoul(optarg,NULL,10);break;
    case '1':once=1;break;case 'l':list_only=1;break;default:return 2;
    }
    if(!options.server || !options.certificate || !options.key || !bundle || !max_bots || max_bots>3 || !max_games || max_games>32){
        fprintf(stderr,"Usage: %s --server HOST --cert PEM --key PEM --bundle MEGADOOM.UZE [--ca PEM] [--port 34567] [--modules build] [--max-bots 3] [--max-games 8] [--list] [--once]\n",argv[0]);return 2;
    }
    setvbuf(stdout,NULL,_IOLBF,0);signal(SIGPIPE,SIG_IGN);signal(SIGINT,stop);signal(SIGTERM,stop);
    SSL_CTX *context=bot_tls_context(&options);if(!context){fprintf(stderr,"TLS certificate configuration failed\n");return 1;}
    Simulation simulations[6];for(unsigned i=0;i<6;i++)if(!load_simulation(&simulations[i],modules,i))return 1;
    FILE *image=fopen(bundle,"rb");EVP_MD_CTX *hash=EVP_MD_CTX_new();uint8_t block[16384],digest[32];unsigned digest_size=0;
    if(!image || !hash || EVP_DigestInit_ex(hash,EVP_sha256(),NULL)!=1){fprintf(stderr,"Cannot read the MegaDoom bundle\n");return 1;}
    size_t bytes;while((bytes=fread(block,1,sizeof block,image)))if(EVP_DigestUpdate(hash,block,bytes)!=1)return 1;
    if(ferror(image) || EVP_DigestFinal_ex(hash,digest,&digest_size)!=1 || digest_size!=32)return 1;
    fclose(image);EVP_MD_CTX_free(hash);
    for(unsigned i=0;i<6;i++)if(memcmp(digest,simulations[i].bundle_hash(),32)){
        fprintf(stderr,"The ROM does not match the native gameplay build; rebuild both from matching sources\n");return 1;
    }
    struct {pid_t pid;uint8_t match[8];} children[32]={0};unsigned failure=0;
    /* One discovery connection stays open. Room pushes a fresh list whenever it
     * changes; the bot re-asks once a minute (and whenever a worker exits) as a
     * safety net, and reconnects with growing waits if the link drops. */
    SSL *tls=NULL;int fd=-1,ask=1,awaiting=0,lost_logged=0;
    unsigned backoff=1;uint32_t retry_at=bot_now(),asked_at=0;
    for(;;){
        int status;pid_t done;
        while((done=waitpid(-1,&status,WNOHANG))>0)for(unsigned i=0;i<32;i++)if(children[i].pid==done){
            if(!WIFEXITED(status) || WEXITSTATUS(status))failure=1;
            children[i].pid=0;ask=1;
        }
        if(stopping)break;
        uint32_t now=bot_now();
        if(!tls){
            if((int32_t)(now-retry_at)<0){poll(NULL,0,250);continue;}
            tls=bot_tls_connect(context,&options,&fd);
            if(!tls){
                if(!lost_logged)fprintf(stderr,"Bot discovery connection failed; retrying with backoff\n");
                lost_logged=1;failure=1;
                if(once || list_only)break;
                retry_at=now+backoff*1000u;backoff=backoff<32?backoff*2:60;continue;
            }
            struct timeval limit={.tv_sec=10};(void)setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&limit,sizeof limit);
            ask=1;awaiting=0;
        }
        int drop=0;
        if(ask || (uint32_t)(now-asked_at)>=60000u){
            uint8_t query=UR_BOT_LIST;
            if(!bot_tls_record(tls,&query,1,NULL,0))drop=1;
            else{asked_at=now;ask=0;awaiting=1;}
        }
        if(!drop && !SSL_pending(tls)){
            struct pollfd wait={.fd=fd,.events=POLLIN};
            int ready=poll(&wait,1,1000);
            if(ready<=0){
                if(awaiting && (uint32_t)(bot_now()-asked_at)>15000u)drop=1; /* Room stopped answering. */
                else continue;
            }
        }
        uint8_t reply[UR_BOT_LIST_HEADER+UR_BOT_LIST_MAX*UR_BOT_LIST_RECORD];int got=-1;
        if(!drop)got=read_bot_list(tls,reply);
        if(got<0)drop=1;
        if(drop){
            if(!lost_logged)fprintf(stderr,"Bot discovery connection lost; reconnecting\n");
            lost_logged=1;
            SSL_free(tls);close(fd);tls=NULL;fd=-1;
            if(once || list_only){failure=1;break;}
            retry_at=bot_now()+backoff*1000u;backoff=backoff<32?backoff*2:60;continue;
        }
        awaiting=0;
        if(lost_logged){fprintf(stderr,"Bot discovery connected\n");lost_logged=0;}
        if(!got){
            fprintf(stderr,"Bot discovery denied or unsupported; check the server's bot certificate pins\n");failure=1;
            SSL_free(tls);close(fd);tls=NULL;fd=-1;
            if(once || list_only)break;
            backoff=60;retry_at=bot_now()+backoff*1000u;continue;
        }
        backoff=1;
        {
            for(unsigned i=0;i<reply[6];i++){
                uint8_t *r=reply+UR_BOT_LIST_HEADER+i*UR_BOT_LIST_RECORD;
                unsigned map=6,limit=0;
                for(unsigned m=0;m<6 && map==6;m++)for(unsigned n=0;n<4;n++){
                    uint8_t config[19];simulations[m].config(n,config);
                    if(!memcmp(config,r+8,19)){map=m;limit=n;break;}
                }
                if(map==6)continue;
                if(list_only){print_match(r);printf(" %s humans=%02x bots=%02x open=%02x\n",maps[map],r[27],r[28],r[29]);continue;}
                unsigned running=0,found=0,slot=32;
                for(unsigned n=0;n<32;n++)if(children[n].pid){running++;if(!memcmp(children[n].match,r,8))found=1;}else slot=n;
                if(found || running>=max_games || slot==32)continue;
                pid_t child=fork();if(child<0){failure=1;continue;}
                if(!child){
                    if(tls){close(fd);SSL_free(tls);}
                    return worker(context,&options,&simulations[map],bundle,r,r+8,limit,max_bots,trace_directory);
                }
                children[slot].pid=child;memcpy(children[slot].match,r,8);
                printf("Started %s worker %ld for ",maps[map],(long)child);print_match(r);puts("");
            }
        }
        if(once || list_only)break;
    }
    if(tls)SSL_free(tls);
    if(fd>=0)close(fd);
    /* Stop discovery immediately; active matches drain through their workers. */
    for(;;){pid_t child=waitpid(-1,NULL,0);if(child>0)continue;if(errno==EINTR)continue;break;}
    for(unsigned i=0;i<6;i++)dlclose(simulations[i].library);
    SSL_CTX_free(context);return (int)failure;
}
