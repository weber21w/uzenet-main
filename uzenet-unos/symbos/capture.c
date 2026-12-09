/* Local-only research bridge for SymbOSVM. GPL-2.0-or-later.
 * Capture before the guest hardware cursor is composited. Input is a private
 * AF_UNIX datagram socket; this is not a remotely exposed service.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <errno.h>
#include <SDL.h>
#include "system.h"
#include "config.h"
#include "video.h"
#include "capture.h"

extern char keystate[SDL_NUM_SCANCODES];
static FILE *tape;
static int initialized, input_fd=-1, mouse_active, dx, dy, buttons;
static int absolute_mouse, target_x, target_y;
static uint32_t frame;
static const char *latest_path;
static char socket_path[sizeof(((struct sockaddr_un*)0)->sun_path)];

static void initialize(void) {
  if (initialized) return;
  initialized=1;
  atexit(unos_close);
  const char *path=getenv("UNOS_TAPE");
  if (path) { tape=fopen(path,"wb"); if (!tape) { perror("UNOS_TAPE"); exit(2); } }
  latest_path=getenv("UNOS_FRAME");
  path=getenv("UNOS_INPUT");
  if (!path) return;
  if (strlen(path)>=sizeof(socket_path)) { fprintf(stderr,"UNOS_INPUT too long\n"); exit(2); }
  strcpy(socket_path,path);
  input_fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK,0);
  struct sockaddr_un addr={.sun_family=AF_UNIX};
  strcpy(addr.sun_path,path);
  /* Never unlink an existing endpoint owned by another process. */
  if (input_fd<0 || bind(input_fd,(void*)&addr,sizeof(addr))<0) { perror("UNOS_INPUT bind"); exit(2); }
  if (chmod(path,0600)<0) { perror("UNOS_INPUT chmod"); exit(2); }
}

static void put16(unsigned n) { fputc(n&255,tape); fputc((n>>8)&255,tape); }
static void put32(uint32_t n) { put16(n); put16(n>>16); }

void unos_capture(uint8_t *pixels,uint32_t *palette) {
  initialize();
  ++frame;
  if ((!tape && !latest_path) || frame%5) return; /* 10 samples/sec of the 50Hz guest display */
  int w=var_video_vmresx,h=var_video_vmresy;
  if (w<1 || w>2048 || h<1 || h>2048) { fprintf(stderr,"invalid capture size\n"); exit(2); }
  char temporary[4096];
  if (latest_path) {
    if (snprintf(temporary,sizeof(temporary),"%s.tmp",latest_path)>=(int)sizeof(temporary)) exit(2);
    tape=fopen(temporary,"wb");
    if (!tape) { perror("UNOS_FRAME"); exit(2); }
  }
  fwrite("UFR1",1,4,tape); put32(frame); put16(w); put16(h);
  put16(video_mptrx); put16(video_mptry); put32(video_mode);
  for (int i=0;i<256;i++) put32(palette[i]);
  if (fwrite(pixels,1,(size_t)w*h,tape)!=(size_t)w*h || fflush(tape)) { perror("capture write"); exit(2); }
  if (latest_path) { if (fclose(tape) || rename(temporary,latest_path)) exit(2); tape=NULL; }
}

void unos_poll(void) {
  initialize();
  if (input_fd<0) return;
  uint8_t msg[9];
  ssize_t n;
  /* Bound input work per guest tick, including malformed packets. */
  for (int i=0;i<64;i++) {
    n=recv(input_fd,msg,sizeof(msg),MSG_DONTWAIT);
    if (n<0) { if (errno!=EAGAIN && errno!=EWOULDBLOCK) perror("UNOS input"); break; }
    if (n!=8 || msg[1]!=1) continue;
    int a=(int16_t)(msg[2]|msg[3]<<8);
    int b=(int16_t)(msg[4]|msg[5]<<8);
    int c=(int16_t)(msg[6]|msg[7]<<8);
    /* Apply transitions on distinct guest ticks. Host scheduling can queue a
     * press and release together; consuming both in one poll loses the press. */
    if (msg[0]==1 && a>0 && a<255 && (b==0 || b==1)) { keystate[a]=b; break; }
    if (msg[0]==2 && a>=-127 && a<=127 && b>=-127 && b<=127 && c>=0 && c<=31) {
      absolute_mouse=0;
      mouse_active=1; dx+=a; dy+=b; buttons=c;
      if (dx>127) dx=127;
      if (dx<-127) dx=-127;
      if (dy>127) dy=127;
      if (dy<-127) dy=-127;
      break;
    }
    if (msg[0]==4 && a>=0 && a<320 && b>=0 && b<200 && c>=0 && c<=3) {
      mouse_active=absolute_mouse=1;target_x=a;target_y=b;buttons=c;
      break;
    }
  }
}

int unos_mouse(void) {
  if (!mouse_active) return 0;
  if (absolute_mouse) {
    dx=target_x-video_mptrx;dy=target_y-video_mptry;
    if (dx>127)dx=127;
    if (dx<-127)dx=-127;
    if (dy>127)dy=127;
    if (dy<-127)dy=-127;
  }
  sys_mousex=dx; sys_mousey=dy; sys_mouseb=buttons;
  dx=dy=0;
  return 1;
}

void unos_close(void) {
  if (tape) { fclose(tape); tape=NULL; }
  if (input_fd>=0) { close(input_fd); input_fd=-1; unlink(socket_path); }
}
