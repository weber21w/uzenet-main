/* Private framebuffer/input bridge for the pinned VICE C128 headless build.
 * GPL-2.0-or-later. Included by headless/vsyncarch.c, no GTK/SDL/X dependencies.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include "machine.h"
#include "machine-video.h"
#include "keyboard.h"
#include "mouse.h"
#include "mem.h"
#include "palette.h"
#include "screenshot.h"
#include "viewport.h"
#include "videoarch.h"
#include "vdc.h"
#include "vdctypes.h"
#include "unos_headless.h"

static const mouse_func_t *unos_mouse_funcs;
static const char *unos_frame_path;
static int unos_input_fd=-1,unos_initialized,unos_vic;
static char unos_socket_path[sizeof(((struct sockaddr_un *)0)->sun_path)];
static unsigned int unos_frame,unos_input_serial;
static int unos_buttons;
static int unos_vdc_top=-1;
static unsigned int unos_vdc_frame;
static uint8_t unos_deferred[17];
static int unos_has_deferred;
static uint8_t unos_heartbeat;
static int unos_driver_ready;

void unos_headless_mouse(const mouse_func_t *funcs) { unos_mouse_funcs=funcs; }
void unos_headless_vdc_origin(unsigned int line,unsigned int frame) {
    if(frame!=unos_vdc_frame || unos_vdc_top<0 || line<(unsigned int)unos_vdc_top)unos_vdc_top=(int)line;
    unos_vdc_frame=frame;
}

static void unos_cleanup(void) {
    if(unos_input_fd>=0) {close(unos_input_fd);unlink(unos_socket_path);}
}
static void unos_init(void) {
    const char *path;
    struct sockaddr_un addr;
    if(unos_initialized)return;
    unos_initialized=1;atexit(unos_cleanup);
    unos_frame_path=getenv("UNOS_FRAME");
    path=getenv("UNOS_VIDEO");unos_vic=path && !strcmp(path,"vicii");
    path=getenv("UNOS_INPUT");if(!path)return;
    if(strlen(path)>=sizeof(addr.sun_path)) {fprintf(stderr,"UNOS_INPUT path too long\n");exit(2);}
    memset(&addr,0,sizeof(addr));addr.sun_family=AF_UNIX;strcpy(addr.sun_path,path);
    unos_input_fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if(unos_input_fd<0 || bind(unos_input_fd,(void *)&addr,sizeof(addr))<0) {perror("UNOS_INPUT bind");exit(2);}
    strcpy(unos_socket_path,path);
    if(chmod(path,0600)<0) {perror("UNOS_INPUT chmod");exit(2);}
}
static unsigned int unos_u16(const uint8_t *p) {return p[0]|((unsigned int)p[1]<<8);}
static int unos_absolute(int x,int y,int buttons) {
    unsigned int bank;uint8_t *box;
    for(bank=0;bank<2;bank++) {
        if(memcmp(mem_ram+bank*65536+0xfd0a,"UNOS128",7))continue;
        box=mem_ram+bank*65536+0xfe70;
        if(box[4]!=box[5])return 0; /* wait for the GEOS input routine */
        box[0]=(uint8_t)x;box[1]=(uint8_t)(x>>8);box[2]=(uint8_t)y;box[3]=(uint8_t)buttons;
        ++box[4];return 1;
    }
    return 0; /* driver is still loading */
}
static void unos_input(void) {
    uint8_t msg[17];int i,a,b,c;ssize_t n;
    if(unos_input_fd<0)return;
    for(i=0;i<16;i++) {
        if(unos_has_deferred) {memcpy(msg,unos_deferred,16);n=16;unos_has_deferred=0;}
        else n=recv(unos_input_fd,msg,sizeof(msg),MSG_DONTWAIT);
        if(n<0) {if(errno!=EAGAIN && errno!=EWOULDBLOCK)perror("UNOS input");break;}
        if(n!=16 || memcmp(msg,"UGI1",4) || msg[5])continue;
        a=(int16_t)unos_u16(msg+6);b=(int16_t)unos_u16(msg+8);c=(int16_t)unos_u16(msg+10);
        if(msg[4]==1 && a>=0 && a<11 && b>=0 && b<8 && (c==0 || c==1)) {
            keyboard_inject_key(a,b,c);
        } else if(msg[4]==2 && a>=-127 && a<=127 && b>=-127 && b<=127 && c>=0 && c<=3 && unos_mouse_funcs) {
            mouse_move((float)a,(float)b);
            if((c^unos_buttons)&1)unos_mouse_funcs->mbl(c&1);
            if((c^unos_buttons)&2)unos_mouse_funcs->mbr((c>>1)&1);
            unos_buttons=c;
        } else if(msg[4]==3 && a==KBD_CUSTOM_4080 && (c==0 || c==1)) {
            keyboard_custom_key_set(a,c);
        } else if(msg[4]==4 && a>=0 && a<640 && b>=0 && b<200 && c>=0 && c<=1) {
            if(!unos_absolute(a,b,c)) {memcpy(unos_deferred,msg,16);unos_has_deferred=1;break;}
        } else continue;
        unos_input_serial=(unsigned int)msg[12]|((unsigned int)msg[13]<<8)|((unsigned int)msg[14]<<16)|((unsigned int)msg[15]<<24);
        break; /* Never collapse press and release into one guest tick. */
    }
}
static void unos_put16(FILE *f,unsigned int n) {fputc(n&255,f);fputc((n>>8)&255,f);}
static void unos_put32(FILE *f,unsigned int n) {unos_put16(f,n);unos_put16(f,n>>16);}
static void unos_capture(void) {
    video_canvas_t *canvas;
    screenshot_t shot;
    FILE *file;char temp[4096];unsigned int x,y,w,h,left,top,color,bank;
    if(!unos_frame_path || unos_frame%5)return;
    canvas=machine_video_canvas_get(unos_vic?1:0);
    if(!canvas || !canvas->draw_buffer || !canvas->geometry || !canvas->palette)return;
    memset(&shot,0,sizeof(shot));
    if(machine_screenshot(&shot,canvas)<0 || !shot.draw_buffer)return;
    w=canvas->geometry->gfx_size.width;h=canvas->geometry->gfx_size.height;
    left=canvas->geometry->gfx_position.x+canvas->geometry->extra_offscreen_border_left;
    top=canvas->geometry->gfx_position.y;
    if(!unos_vic) {
        if(unos_vdc_top<0)return;
        w=vdc.charwidth*vdc.screen_text_cols;h=vdc.screen_ypix;left=vdc.border_width;top=(unsigned int)unos_vdc_top;
    }
    if(getenv("UNOS_FULL_FRAME")) {w=canvas->geometry->screen_size.width;h=canvas->geometry->last_displayed_line+1;left=top=0;}
    if(unos_frame==5)fprintf(stderr,"UNOS capture %s: %ux%u at %u,%u; buffer %ux%u\n",unos_vic?"VICII":"VDC",w,h,left,top,canvas->draw_buffer->draw_buffer_width,canvas->draw_buffer->draw_buffer_height);
    if(!w || !h || w>2048 || h>1024 || left+w>canvas->draw_buffer->draw_buffer_width || top+h>canvas->draw_buffer->draw_buffer_height)return;
    if(snprintf(temp,sizeof(temp),"%s.tmp",unos_frame_path)>=(int)sizeof(temp)) {fprintf(stderr,"UNOS_FRAME path too long\n");exit(2);}
    file=fopen(temp,"wb");if(!file) {perror("UNOS_FRAME open");exit(2);}
    fwrite("UGV1",1,4,file);unos_put32(file,unos_frame);unos_put16(file,w);unos_put16(file,h);
    unos_put16(file,mem_read(0x3a)|((unsigned int)mem_read(0x3b)<<8));unos_put16(file,mem_read(0x3c));
    for(bank=0;bank<2;bank++)if(!memcmp(mem_ram+bank*65536+0xfd0a,"UNOS128",7)) {
        uint8_t heartbeat=mem_ram[bank*65536+0xfe77];
        if(heartbeat!=unos_heartbeat)unos_driver_ready=1;
        unos_heartbeat=heartbeat;
    }
    unos_put32(file,(unos_input_serial&0x3fffffffU)|(unos_driver_ready?0x40000000U:0)|(unos_vic?0:0x80000000U));
    for(x=0;x<256;x++) {
        color=0;
        if(x<shot.palette->num_entries)color=((unsigned int)shot.palette->entries[x].red<<16)|((unsigned int)shot.palette->entries[x].green<<8)|shot.palette->entries[x].blue;
        unos_put32(file,color);
    }
    for(y=0;y<h;y++)fwrite(shot.draw_buffer+(y+top)*shot.draw_buffer_line_size+left,1,w,file);
    if(ferror(file) || fclose(file) || rename(temp,unos_frame_path)) {perror("UNOS_FRAME write");exit(2);}
}
void unos_headless_tick(void) {
    unos_init();++unos_frame;unos_input();unos_capture();
}
