/* UNOS native text output for Lynx 2.9.3, included by LYCurses.c.
 * GPL-2.0-or-later, as the surrounding Lynx source. No terminal escape parser.
 * Each private datagram is an authoritative screen made of UNOS TEXT ops.
 * The Room sidecar coalesces it and supplies reliable UART credit/sequence. */
#include <stdint.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

void unos_lynx_present(void)
{
    static int fd = -1;
    static uint32_t serial;
    static unsigned char previous[4096];
    static size_t previous_size;
    struct sockaddr_un address;
    unsigned char packet[4096], cells[31][2];
    const char *path = getenv("UNOS_LYNX_SOCKET");
    size_t p = 16, n, start;
    int x, y, cy, cx, h, w, saved_y, saved_x;
    chtype cell;
    if (!path || !*path || !curscr || strlen(path) >= sizeof(address.sun_path)) return;
    getmaxyx(curscr, h, w);
    if (w < 18 || w > 31 || h < 6 || h > 15) return;
    getyx(curscr, cy, cx);
    saved_y = cy; saved_x = cx;
    for (y = 0; y < h; ++y) {
        for (x = 0; x < w; ++x) {
            unsigned char c, color;
            cell = mvwinch(curscr, y, x);
            c = (unsigned char)(cell & A_CHARTEXT);
            if (cell & A_ALTCHARSET) {
                c = c == 'q' ? '-' : c == 'x' ? '|' : '+';
            }
            if (c < 32 || c > 126) c = '?';
            color = (cell & (A_REVERSE | A_STANDOUT)) ? 13 :
                    (cell & (A_BOLD | A_UNDERLINE)) ? 7 : 4;
            cells[x][0] = c; cells[x][1] = color;
        }
        for (start = 0; start < (size_t)w; start += n) {
            for (n = 1; start+n < (size_t)w && cells[start+n][1] == cells[start][1]; ++n) {}
            packet[p++] = 4; packet[p++] = (unsigned char)y;
            packet[p++] = (unsigned char)start; packet[p++] = cells[start][1];
            packet[p++] = (unsigned char)n;
            for (x = 0; x < (int)n; ++x) packet[p++] = cells[start+x][0];
        }
    }
    wmove(curscr, saved_y, saved_x);
    memcpy(packet, "ULX1", 4);
    memset(packet+4, 0, 4);
    packet[8] = (unsigned char)w; packet[9] = (unsigned char)h;
    packet[10] = (unsigned char)(cx < 0 ? 0 : cx >= w ? w-1 : cx);
    packet[11] = (unsigned char)(cy < 0 ? 0 : cy >= h ? h-1 : cy);
    packet[12] = (unsigned char)(p-16); packet[13] = (unsigned char)((p-16)>>8);
    packet[14] = packet[15] = 0;
    if (p == previous_size && !memcmp(packet, previous, p)) return;
    if (fd < 0) fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return;
    memset(&address, 0, sizeof(address)); address.sun_family = AF_UNIX;
    memcpy(address.sun_path, path, strlen(path)+1);
    ++serial;
    packet[4] = (unsigned char)serial; packet[5] = (unsigned char)(serial>>8);
    packet[6] = (unsigned char)(serial>>16); packet[7] = (unsigned char)(serial>>24);
    if (sendto(fd, packet, p, MSG_DONTWAIT, (struct sockaddr *)&address, sizeof(address)) == (ssize_t)p) {
        memset(packet+4, 0, 4); memcpy(previous, packet, p); previous_size = p;
    }
}
