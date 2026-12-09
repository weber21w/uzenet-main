/* Run the FAT planner out of process. The child sees only this job and a
 * bounded byte-I/O RPC; TLS and device authorization stay in Room. */
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;

static int boot_pipe_read(int fd, void *data, size_t size)
{
    uint8_t *p = data;
    uint64_t deadline = now_us() + UINT64_C(30000000);
    while(size){
        struct pollfd wait = {fd, POLLIN, 0};
        int ready = poll(&wait, 1, 100);
        if(ready < 0 && errno == EINTR) continue;
        if(ready < 0 || quitting || now_us() >= deadline) return 0;
        if(!ready) continue;
        ssize_t n = read(fd, p, size);
        if(n < 0 && errno == EINTR) continue;
        if(n <= 0) return 0;
        p += n; size -= (size_t)n;
    }
    return 1;
}

static int boot_pipe_write(int fd, const void *data, size_t size)
{
    const uint8_t *p = data;
    while(size){
        ssize_t n = write(fd, p, size);
        if(n < 0 && errno == EINTR) continue;
        if(n <= 0) return 0;
        p += n; size -= (size_t)n;
    }
    return 1;
}

static enum boot_stream_result boot_install_job(const boot_stream_io *io, int job, int ready_flags)
{
    const char *helper = getenv("UZENET_BOOT_HELPER");
    if(!helper || !*helper) helper = "/usr/local/lib/uzenet-boot/boot_install.py";
    int input[2], output[2];
    if(pipe2(input, O_CLOEXEC)) return BOOT_STREAM_INVALID;
    if(pipe2(output, O_CLOEXEC)){ close(input[0]); close(input[1]); return BOOT_STREAM_INVALID; }
    int job_copy = fcntl(job, F_DUPFD_CLOEXEC, 10);
    int log = openat(job, "helper.log", O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW, 0600);
    pid_t child = -1;
    enum boot_stream_result result = BOOT_STREAM_INVALID;
    posix_spawn_file_actions_t actions;
    int actions_ready = posix_spawn_file_actions_init(&actions) == 0;
    if(!actions_ready || job_copy < 0 || log < 0) goto cleanup;
    if(posix_spawn_file_actions_adddup2(&actions, input[0], STDIN_FILENO) ||
       posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO) ||
       posix_spawn_file_actions_adddup2(&actions, log, STDERR_FILENO) ||
       posix_spawn_file_actions_adddup2(&actions, job_copy, 3) ||
       posix_spawn_file_actions_addclosefrom_np(&actions, 4)) goto cleanup;
    char *arguments[] = {"python3", (char *)helper, "--job-fd", "3", NULL};
    if(posix_spawnp(&child, "python3", &actions, NULL, arguments, environ)){
        child = -1; goto cleanup;
    }
    close(input[0]); input[0] = -1;
    close(output[1]); output[1] = -1;
    result = BOOT_STREAM_UNKNOWN;
    for(;;){
        uint8_t command, response[2], header[4];
        if(!boot_pipe_read(output[0], &command, 1)) break;
        if(command == 'B'){
            uint8_t flags = 0;
            enum boot_stream_result status;
            if(ready_flags >= 0){
                flags = (uint8_t)ready_flags;
                ready_flags = -1;
                status = BOOT_STREAM_OK;
            }else status = boot_stream_start(io, &flags);
            response[0] = status; response[1] = flags;
            if(!boot_pipe_write(input[1], response, 2)) break;
            if(status != BOOT_STREAM_OK){ result = status; break; }
        }else if(command == 'S'){
            if(!boot_pipe_read(output[0], header, 4)) break;
            uint32_t length = le32(header);
            if(length < 5 || length > 65540) break;
            uint8_t *frame = malloc(length);
            if(!frame) break;
            int have = boot_pipe_read(output[0], frame, length);
            enum boot_stream_result status = have ? boot_stream_write(io, frame, length) : BOOT_STREAM_UNKNOWN;
            free(frame);
            response[0] = status;
            if(!boot_pipe_write(input[1], response, 1)) break;
            if(status != BOOT_STREAM_OK){ result = status; break; }
        }else if(command == 'R'){
            if(!boot_pipe_read(output[0], header, 4)) break;
            unsigned timeout = le32(header);
            if(timeout > 30000) break;
            int got = io->receive(io->context, response + 1, timeout);
            response[0] = got < 0 ? 255 : (uint8_t)got;
            if(!boot_pipe_write(input[1], response, 2) || got < 0) break;
        }else if(command == 'D'){
            if(!boot_pipe_read(output[0], response, 1)) break;
            if(response[0] > BOOT_STREAM_INVALID_CARD) break;
            result = (enum boot_stream_result)response[0];
            break;
        }else break;
    }
cleanup:
    if(actions_ready) posix_spawn_file_actions_destroy(&actions);
    if(input[0] >= 0) close(input[0]);
    close(input[1]); close(output[0]);
    if(output[1] >= 0) close(output[1]);
    if(job_copy >= 0) close(job_copy);
    if(log >= 0) close(log);
    if(child > 0){
        /* A peer disconnect must not leave a worker waiting on a pipe. */
        int status;
        pid_t done = waitpid(child, &status, WNOHANG);
        if(done == 0){ kill(child, SIGTERM); do { done = waitpid(child, &status, 0); } while(done < 0 && errno == EINTR); }
        if(done < 0) result = BOOT_STREAM_UNKNOWN;
    }
    return result;
}
