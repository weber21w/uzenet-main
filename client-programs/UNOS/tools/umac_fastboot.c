#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/time.h>
#include <unistd.h>

/* Fast-boot preload shim for umac-headless:
 * Runs umac unthrottled (advancing virtual gettimeofday by 16,667 us/frame and
 * skipping usleep) until System 6 Finder's white menu bar appears (or max_warp
 * frames elapse), cutting Mac Plus cold boot from ~24s down to ~0.9s, then
 * locks seamlessly to real-time 60 Hz for authentic gameplay & mouse feel. */
static int (*real_gettimeofday)(struct timeval *, void *) = NULL;
static int (*real_usleep)(useconds_t) = NULL;
static int boot_done = 0;
static int warp_frames = 0;
static int max_warp = 1600;
static int64_t v_us = 0;
static int64_t real_offset_us = 0;
static const char *fb_path = NULL;
static int inited = 0;

static void fb_init(void) {
    if (inited) return;
    inited = 1;
    real_gettimeofday = dlsym(RTLD_NEXT, "gettimeofday");
    real_usleep = dlsym(RTLD_NEXT, "usleep");
    fb_path = getenv("UMAC_FASTBOOT_FB");
    const char *mw = getenv("UMAC_FASTBOOT_MAX");
    if (mw && atoi(mw) > 0) max_warp = atoi(mw);
    struct timeval tv;
    if (real_gettimeofday && real_gettimeofday(&tv, NULL) == 0) {
        v_us = (int64_t)tv.tv_sec * 1000000LL + (int64_t)tv.tv_usec;
    }
    if (!fb_path) boot_done = 1;
}

static int check_finder_ready(void) {
    if (!fb_path) return 1;
    int fd = open(fb_path, O_RDONLY);
    if (fd < 0) return 0;
    uint8_t top[20 * 64];
    ssize_t n = read(fd, top, sizeof(top));
    close(fd);
    if (n < (ssize_t)sizeof(top)) return 0;
    int white = 0;
    for (int i = 0; i < (int)sizeof(top); i++) {
        if (top[i] == 0x00) white++;
    }
    return white >= 700;
}

int gettimeofday(struct timeval *tv, void *tz) {
    fb_init();
    if (!boot_done) {
        v_us += 16667LL;
        warp_frames++;
        if (warp_frames >= max_warp ||
            (warp_frames >= 600 && (warp_frames % 20) == 0 && check_finder_ready())) {
            struct timeval rtv;
            real_gettimeofday(&rtv, NULL);
            int64_t r_us = (int64_t)rtv.tv_sec * 1000000LL + (int64_t)rtv.tv_usec;
            real_offset_us = v_us - r_us;
            boot_done = 1;
        }
        tv->tv_sec = (time_t)(v_us / 1000000LL);
        tv->tv_usec = (suseconds_t)(v_us % 1000000LL);
        return 0;
    }
    int rc = real_gettimeofday(tv, tz);
    if (rc == 0 && real_offset_us != 0) {
        int64_t cur = (int64_t)tv->tv_sec * 1000000LL + (int64_t)tv->tv_usec + real_offset_us;
        tv->tv_sec = (time_t)(cur / 1000000LL);
        tv->tv_usec = (suseconds_t)(cur % 1000000LL);
    }
    return rc;
}

int usleep(useconds_t usec) {
    fb_init();
    if (!boot_done) return 0;
    return real_usleep ? real_usleep(usec) : 0;
}
