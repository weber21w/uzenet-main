/* Actual FatFs + file-backed block device, including allocator internals. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ff.c"

static FILE *image;
static int fail_read, fail_write;
DSTATUS disk_initialize(BYTE d) { (void)d; return 0; }
DSTATUS disk_status(BYTE d) { (void)d; return 0; }
DRESULT disk_read(BYTE d, BYTE *b, DWORD s, BYTE n)
{
    (void)d;
    if (fail_read) { fail_read=0; return RES_ERROR; }
    return fseek(image,(long)s*512,SEEK_SET) || fread(b,512,n,image)!=n ? RES_ERROR : RES_OK;
}
DRESULT disk_write(BYTE d, const BYTE *b, DWORD s, BYTE n)
{
    (void)d;
    if (fail_write && !--fail_write) return RES_ERROR;
    return fseek(image,(long)s*512,SEEK_SET) || fwrite(b,512,n,image)!=n ? RES_ERROR : RES_OK;
}
DRESULT disk_ioctl(BYTE d, BYTE cmd, void *b)
{
    (void)d; (void)b;
    return cmd==CTRL_SYNC && !fflush(image) ? RES_OK : RES_PARERR;
}
static DWORD free_clusters(FATFS *fs)
{
    DWORD n=0;
    for(DWORD c=2;c<fs->n_fatent;c++) if(get_fat(fs,c)==0) ++n;
    return n;
}
static void check_chain(FIL *fp, DWORD size)
{
    DWORD n=size ? ((size-1)/512)/fp->fs->csize+1 : 0, c=fp->sclust;
    if(!n) { assert(!c); return; }
    for(DWORD i=1;i<n;i++) { assert(get_fat(fp->fs,c)==c+1); ++c; }
    assert(get_fat(fp->fs,c)>=fp->fs->n_fatent);
}
static BYTE pattern(DWORD p) { return (BYTE)(p*17+(p>>16)); }
static void successful(FATFS *fs, DWORD size)
{
    FIL f, other; UINT n; BYTE b[509]; DWORD before=free_clusters(fs), p=0;
    assert(f_open(&f,"RECV000.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    assert(uw_f_reserve(&f,size)==FR_OK);
    assert(f.fsize==0 && f.fptr==0);
    check_chain(&f,size);
    if(size) assert(uw_f_reserve(&f,size)==FR_DENIED);
    DWORD reserved=free_clusters(fs);
    assert(before-reserved==(size ? ((size-1)/512)/fs->csize+1 : 0));
    assert(f_open(&other,"RECV000.UZE",FA_WRITE|FA_CREATE_NEW)==FR_EXIST);
    while(p<size) {
        UINT want=size-p>sizeof b ? sizeof b : size-p;
        for(UINT i=0;i<want;i++) b[i]=pattern(p+i);
        assert(f_write(&f,b,want,&n)==FR_OK && n==want); p+=n;
    }
    assert(f_sync(&f)==FR_OK && f_close(&f)==FR_OK);
    assert(free_clusters(fs)==reserved);
    assert(f_open(&f,"RECV000.UZE",FA_READ)==FR_OK && f.fsize==size);
    check_chain(&f,size); p=0;
    do {
        assert(f_read(&f,b,sizeof b,&n)==FR_OK);
        for(UINT i=0;i<n;i++) assert(b[i]==pattern(p+i));
        p+=n;
    } while(n);
    assert(p==size && f_close(&f)==FR_OK);
    /* Still this test's newly created destination, never a pre-existing file. */
    assert(f_open(&f,"RECV000.UZE",FA_WRITE)==FR_OK);
    assert(uw_f_discard_receive(&f)==FR_OK);
    assert(free_clusters(fs)==before);
    assert(f_open(&f,"RECV000.UZE",FA_READ)==FR_NO_FILE);
}
int main(int argc,char **argv)
{
    FATFS fs; FIL f; UINT n; BYTE data[17]={0}; DWORD before;
    assert(sizeof(DWORD)==4);
    assert(argc==3 && (image=fopen(argv[1],"r+b")));
    assert(f_mount(0,&fs)==FR_OK);
    assert(f_open(&f,"KEEP.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    assert(f_write(&f,"KEEP",4,&n)==FR_OK && n==4 && f_close(&f)==FR_OK);
    assert(fs.fs_type==atoi(argv[2]));
    DWORD sizes[]={0,1,511,512,513,(DWORD)fs.csize*512-1,
                   (DWORD)fs.csize*512,(DWORD)fs.csize*512+1,70000,131075};
    for(unsigned i=0;i<sizeof sizes/sizeof *sizes;i++) successful(&fs,sizes[i]);
    /* Abort before and after partial writes releases the entire reservation. */
    for(unsigned partial=0;partial<2;partial++) {
        before=free_clusters(&fs);
        assert(f_open(&f,"ABORT.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
        assert(uw_f_reserve(&f,131075)==FR_OK);
        if(partial) assert(f_write(&f,data,sizeof data,&n)==FR_OK && n==sizeof data);
        assert(uw_f_discard_receive(&f)==FR_OK && !f.fs);
        assert(free_clusters(&fs)==before);
        assert(f_open(&f,"ABORT.UZE",FA_READ)==FR_NO_FILE);
    }
    /* Fail a FAT-sector flush after part of a long chain has been linked.
     * The first write flushes the new directory entry during the search. */
    before=free_clusters(&fs);
    assert(f_open(&f,"MIDFAIL.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    fail_write=2;
    assert(uw_f_reserve(&f,(DWORD)fs.csize*512*600+1)==FR_DISK_ERR);
    assert(f.sclust>=2);
    assert(uw_f_discard_receive(&f)==FR_OK && free_clusters(&fs)==before);
    /* Fragment every remaining free cluster into isolated holes. Enough total
     * space remains for two clusters, but no adjacent pair is available. */
    DWORD holes=0;
    BYTE *blocked=calloc(fs.n_fatent,1); assert(blocked);
    for(DWORD c=2;c<fs.n_fatent;c++) {
        if(get_fat(&fs,c)==0) {
            if(c&1) { assert(put_fat(&fs,c,0x0FFFFFFF)==FR_OK); blocked[c]=1; }
            else ++holes;
        }
    }
    assert(holes>2 && sync_fs(&fs)==FR_OK);
    before=free_clusters(&fs);
    assert(f_open(&f,"NOFIT.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    assert(uw_f_reserve(&f,(DWORD)fs.csize*512+1)==FR_DENIED);
    assert(!f.sclust && !f.fsize && free_clusters(&fs)==before);
    assert(uw_f_discard_receive(&f)==FR_OK && free_clusters(&fs)==before);
    /* OFF retains ordinary allocation, which can use these fragmented holes. */
    assert(f_open(&f,"FRAGMENT.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    DWORD bytes=(DWORD)fs.csize*512+1;
    while(bytes) {
        UINT want=bytes>sizeof data ? sizeof data : bytes;
        assert(f_write(&f,data,want,&n)==FR_OK && n==want); bytes-=n;
    }
    assert(get_fat(&fs,f.sclust)!=f.sclust+1);
    assert(uw_f_discard_receive(&f)==FR_OK && free_clusters(&fs)==before);
    /* Exhaustion / maximum advertised DWORD must fail without allocating. */
    assert(f_open(&f,"HUGE.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    assert(uw_f_reserve(&f,0xFFFFFFFF)==FR_DENIED && !f.sclust);
    assert(uw_f_discard_receive(&f)==FR_OK && free_clusters(&fs)==before);
    /* Transient block I/O failures propagate; no payload was consumed. */
    assert(f_open(&f,"IOERR.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    assert(move_window(&fs,0)==FR_OK); fail_read=1;
    assert(uw_f_reserve(&f,512)==FR_DISK_ERR && !f.sclust);
    assert(uw_f_discard_receive(&f)==FR_OK && free_clusters(&fs)==before);
    assert(f_open(&f,"WRITEERR.UZE",FA_WRITE|FA_CREATE_NEW)==FR_OK);
    fail_write=1;
    assert(uw_f_reserve(&f,512)==FR_DISK_ERR);
    assert(uw_f_discard_receive(&f)==FR_OK && free_clusters(&fs)==before);
    assert(f_open(&f,"KEEP.UZE",FA_READ)==FR_OK);
    assert(uw_f_reserve(&f,512)==FR_DENIED);
    assert(f_read(&f,data,sizeof data,&n)==FR_OK && n==4 && !memcmp(data,"KEEP",4));
    assert(f_close(&f)==FR_OK);
    for(DWORD c=2;c<fs.n_fatent;c++) if(blocked[c]) assert(put_fat(&fs,c,0)==FR_OK);
    free(blocked);
    fs.free_clust=free_clusters(&fs); fs.fsi_flag=1;
    assert(sync_fs(&fs)==FR_OK && f_mount(0,0)==FR_OK);
    assert(!fclose(image));
    puts("PASS: contiguous reservation, exact data/size, abort cleanup, no-fit, fragmented fallback and I/O errors");
}
