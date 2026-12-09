#define main radio_daemon_main
#include "../uzenet-radio-server.c"
#undef main
#include <assert.h>

int main(void)
{
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    g_room_fd=pair[0];
    radio_session_t *s=find_session_locked(7,1);
    s->protocol_ready=1;s->client_features=UZENET_RADIO_FEATURE_ALL;
    const char *commands[]={"ButtonPlay 0","ButtonPlay 7"};
    for(unsigned i=0;i<2;++i){
        handle_command(7,(const uint8_t*)commands[i],strlen(commands[i]));
        uint8_t reply[128];ssize_t n=recv(pair[1],reply,sizeof(reply),MSG_DONTWAIT);
        if(n!=23 || memcmp(reply+7,"BAD RADIO BUTTON",16)){
            fputs("FAIL: 12-byte ButtonPlay command was swallowed as a binary buffer report\n",stderr);
            return 1;
        }
        assert(!s->feedback_valid && !s->credit_valid);
    }
    uint8_t binary[16]={'B',0xd2,4,0,0x80,0xd3,1,0,0,0,0,1,0,0,0,0};
    handle_command(7,binary,sizeof(binary));
    assert(s->credit_valid && s->feedback_valid && s->client_buffer_samples==1234);
    assert(s->client_buffer_capacity==119680);
    s->client_features &= ~UZENET_RADIO_FEATURE_CREDIT;s->feedback_valid=0;
    binary[1]=0xd3;
    handle_command(7,binary,12);
    assert(s->feedback_valid && s->client_buffer_samples==1235);
    close(pair[0]);close(pair[1]);g_room_fd=-1;
    puts("PASS: ASCII ButtonPlay and both binary buffer formats dispatch independently");
    return 0;
}
