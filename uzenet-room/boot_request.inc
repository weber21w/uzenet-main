/* Tunnel-5 check/install. Replies stay on this connection; queued installs are
 * bound to its certificate, including when a UID has several devices. */
static void boot_request_update(client_t *c, const uint8_t *request, unsigned length)
{
    int check = length && request[0] == 1;
    uint8_t reply[6] = {check ? 'C' : 'I', 4, 0, 0, 0, 0}; /* invalid request */
    if(!c->has_client_certificate || !c->ident.user_id || c->ident.user_id == 0xffff ||
       !(c->ident.permissions & UZ_PERM_UPDATER_USE)){
        reply[1] = 5; goto respond;
    }
    if(length != 13 || (!check && (request[0] != 4 || !le32(request + 9)))) goto respond;
    char id[9], uid[8], certificate[65], build[11];
    for(unsigned i = 0; i < 8; ++i){
        uint8_t b = request[i + 1];
        if(!((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
             (b >= '0' && b <= '9') || b == '_' || b == '-')) goto respond;
        id[i] = (char)b;
    }
    id[8] = 0;
    snprintf(uid, sizeof(uid), "%u", c->ident.user_id);
    snprintf(build, sizeof(build), "%u", le32(request + 9));
    for(unsigned i = 0; i < 32; ++i)
        snprintf(certificate + 2*i, 3, "%02x", c->client_pubkey_sha256[i]);
    const char *helper = getenv("UZENET_BOOT_REQUEST_HELPER");
    if(!helper || !*helper) helper = "/usr/local/lib/uzenet-boot/request_install.py";
    int output[2];
    reply[1] = 6; /* helper unavailable/error; never claim a queued install */
    if(pipe2(output, O_CLOEXEC)) goto respond;
    posix_spawn_file_actions_t actions;
    pid_t child = -1;
    int ready = posix_spawn_file_actions_init(&actions) == 0;
    if(ready &&
       !posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0) &&
       !posix_spawn_file_actions_adddup2(&actions, output[1], 1) &&
       !posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0) &&
       !posix_spawn_file_actions_addclosefrom_np(&actions, 3)){
        char *arguments[] = {"python3", (char *)helper, uid, certificate, id, build, check ? "1" : "4", NULL};
        if(posix_spawnp(&child, "python3", &actions, NULL, arguments, environ)) child = -1;
    }
    if(ready) posix_spawn_file_actions_destroy(&actions);
    close(output[1]);
    if(child > 0){
        uint8_t response[5];
        int have = boot_pipe_read(output[0], response, sizeof(response));
        if(!have) kill(child, SIGTERM);
        int status = 0;
        pid_t done;
        do { done = waitpid(child, &status, 0); } while(done < 0 && errno == EINTR);
        if(have && done == child && WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
           response[0] <= 6) memcpy(reply + 1, response, sizeof(response));
    }
    close(output[0]);
respond:
    if(check){
        if(reply[1] == 1 && !le32(reply + 2)) reply[1] = 0; /* MISSING -> CHECK_MISSING */
        if(reply[1] > 3) memcpy(reply, "S\1FAIL", 6); /* existing service-error kind */
    }
    pthread_mutex_lock(&g_lock);
    queue_tunnel_locked(c, TUNNEL_UPDATER, reply, sizeof(reply));
    pthread_mutex_unlock(&g_lock);
}
