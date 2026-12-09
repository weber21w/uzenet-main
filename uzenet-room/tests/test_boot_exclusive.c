/* Raw upload bytes must never interleave with another Room writer. */
#define main room_server_main
#include "../uzenet-room-server.c"
#undef main
#include <assert.h>

static void *foreign_write(void *argument)
{
    client_t *c = argument;
    return (void *)(intptr_t)send_data_all(c, "FOREIGN", 7);
}

int main(void)
{
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    client_t c = {0};
    c.fd = sockets[0];
    c.boot_active = 1;
    c.boot_owner = pthread_self();
    pthread_mutex_init(&c.send_lock, NULL);
    pthread_t foreign;
    void *result;
    assert(pthread_create(&foreign, NULL, foreign_write, &c) == 0);
    pthread_join(foreign, &result);
    assert((intptr_t)result == 0);
    assert(send_data_all(&c, "BOOT", 4));
    char bytes[16];
    assert(recv(sockets[1], bytes, sizeof(bytes), MSG_DONTWAIT) == 4);
    assert(!memcmp(bytes, "BOOT", 4));
    assert(recv(sockets[1], bytes, sizeof(bytes), MSG_DONTWAIT) == -1);
    c.boot_active = 0;
    assert(pthread_create(&foreign, NULL, foreign_write, &c) == 0);
    pthread_join(foreign, &result);
    assert((intptr_t)result == 1);
    assert(recv(sockets[1], bytes, sizeof(bytes), 0) == 7);
    assert(!memcmp(bytes, "FOREIGN", 7));
    close(sockets[0]); close(sockets[1]);
    pthread_mutex_destroy(&c.send_lock);
    puts("PASS: raw boot owner excludes other Room writers; normal output resumes afterwards");
    return 0;
}
