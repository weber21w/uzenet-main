#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdlib.h>
#include "../uzenet-radio-debug.h"
int main(void){
    char path[]="/tmp/radio-fw-debug-XXXXXX";assert(mkdtemp(path));g_fw_debug_directory=path;
    uint8_t p[29]={'D','B','G',1,10};for(unsigned i=0;i<24;i++)p[5+i]=i;
    assert(!ur_fw_debug_log(0,p,sizeof p,100));assert(!ur_fw_debug_log(7,p,28,100));
    p[4]=12;assert(!ur_fw_debug_log(7,p,sizeof p,100));p[4]=10;
    assert(ur_fw_debug_log(7,p,sizeof p,100));
    char file[160];snprintf(file,sizeof file,"%s/firmware-current.jsonl",path);
    FILE *f=fopen(file,"r");assert(f);char line[256];assert(fgets(line,sizeof line,f));fclose(f);
    assert(strstr(line,"\"uid\":7") && strstr(line,"\"page\":10") && strstr(line,"50462976"));
    p[4]=11;assert(ur_fw_debug_log(8,p,sizeof p,100));p[4]=10;
    for(unsigned i=1;i<44;i++)assert(ur_fw_debug_log(7,p,sizeof p,100));
    assert(!ur_fw_debug_log(7,p,sizeof p,159));
    int fd=open(file,O_WRONLY);assert(fd>=0 && !ftruncate(fd,UR_FW_DEBUG_LIMIT));close(fd);
    assert(ur_fw_debug_log(7,p,sizeof p,160));
    char old[160];snprintf(old,sizeof old,"%s/firmware-previous.jsonl",path);
    struct stat st;assert(!stat(old,&st) && st.st_size==UR_FW_DEBUG_LIMIT);
    assert(!stat(file,&st) && st.st_size>0 && st.st_size<256 && (st.st_mode&0777)==0600);
    unlink(file);unlink(old);rmdir(path);
    puts("PASS: debug wire validation, little-endian values, bounded rate, private files and1MiB rotation");
}
