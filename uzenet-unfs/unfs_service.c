/* Connection-owned read-only UNFS service. GPL-3.0-or-later. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "unfs_service.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <inttypes.h>

#include "external_client.inc"

void unfs_session_init(unfs_session *s){memset(s,0,sizeof(*s));s->initialized=1;s->root_fd=s->file_fd=-1;}
void unfs_session_close(unfs_session *s){
    if(s->initialized){
        if(s->file_fd>=0)close(s->file_fd);
        if(s->root_fd>=0)close(s->root_fd);
        if(s->access_query)sqlite3_finalize(s->access_query);
        if(s->access_db)sqlite3_close(s->access_db);
        if(s->db)sqlite3_close(s->db);
    }
    unfs_session_init(s);
}
static uint16_t uf_token(void){static uint32_t serial;uint16_t v;do{v=(uint16_t)__sync_add_and_fetch(&serial,1);}while(!v);return v;}
static int uf_prepare(sqlite3 *db,sqlite3_stmt **q,const char *sql){return sqlite3_prepare_v2(db,sql,-1,q,0)==SQLITE_OK;}
static int uf_allowed(unfs_session *s,unfs_principal w){
    sqlite3_stmt *q=0;int ok=0;
    if(!w.trusted||!s->db)return 0;
    if(uf_prepare(s->db,&q,"SELECT guest,members,EXISTS(SELECT 1 FROM grants WHERE export=exports.id AND uid=?) FROM exports WHERE id=?")){
        sqlite3_bind_int(q,1,w.uid);sqlite3_bind_int(q,2,s->export_id);
        if(sqlite3_step(q)==SQLITE_ROW)ok=sqlite3_column_int(q,0)||(!w.guest&&(sqlite3_column_int(q,1)||sqlite3_column_int(q,2)));
    }
    sqlite3_finalize(q);return ok;
}
static void uf_revision(const struct stat *s,char out[160]);
static int uf_current_access(unfs_session *s,unfs_principal w,const char *catalog){
    if(!catalog || w.uid!=s->owner_uid || w.guest!=s->owner_guest)return 0;
    struct stat current;
    char revision[160];
    if(stat(catalog,&current))return 0;
    uf_revision(&current,revision);
    if(!s->access_db || strcmp(revision,s->catalog_revision)){
        if(s->access_query)sqlite3_finalize(s->access_query);
        if(s->access_db)sqlite3_close(s->access_db);
        s->access_query=0;s->access_db=0;s->catalog_revision[0]=0;
        if(sqlite3_open_v2(catalog,&s->access_db,SQLITE_OPEN_READONLY|SQLITE_OPEN_NOMUTEX,0)!=SQLITE_OK)
            return 0;
        if(!uf_prepare(s->access_db,&s->access_query,
            "SELECT guest,members,EXISTS(SELECT 1 FROM grants WHERE export=exports.id AND uid=?),root FROM exports WHERE mount=?"))
            return 0;
        strcpy(s->catalog_revision,revision);
    }
    sqlite3_stmt *q=s->access_query;
    sqlite3_reset(q);sqlite3_clear_bindings(q);
    sqlite3_bind_int(q,1,w.uid);sqlite3_bind_text(q,2,s->mount_path,-1,SQLITE_TRANSIENT);
    int allowed=0;
    if(sqlite3_step(q)==SQLITE_ROW){
        allowed=sqlite3_column_int(q,0)||(!w.guest&&(sqlite3_column_int(q,1)||sqlite3_column_int(q,2)));
        if(allowed){
            int fd=open((const char*)sqlite3_column_text(q,3),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
            struct stat oldroot,newroot;
            allowed=fd>=0 && !fstat(fd,&newroot) && !fstat(s->root_fd,&oldroot) &&
                oldroot.st_dev==newroot.st_dev && oldroot.st_ino==newroot.st_ino;
            if(fd>=0)close(fd);
        }
    }
    sqlite3_reset(q);
    return allowed;
}
static void uf_revision(const struct stat *s,char out[160]){
    snprintf(out,160,"%ju:%ju:%ju:%ju:%ju",(uintmax_t)s->st_dev,(uintmax_t)s->st_ino,(uintmax_t)s->st_size,
        (uintmax_t)s->st_mtim.tv_sec*1000000000+(uintmax_t)s->st_mtim.tv_nsec,
        (uintmax_t)s->st_ctim.tv_sec*1000000000+(uintmax_t)s->st_ctim.tv_nsec);
}
static int uf_openat(int root,const char *path){
    if(!path||!*path||*path=='/')return -1;
    char *copy=strdup(path),*next=0,*part;
    if(!copy)return -1;
    int fd=fcntl(root,F_DUPFD_CLOEXEC,0);
    for(part=strtok_r(copy,"/",&next);part;part=strtok_r(0,"/",&next)){
        if(!strcmp(part,"..")||!strcmp(part,".")){close(fd);fd=-1;break;}
        int child=openat(fd,part,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK|(next&&*next?O_DIRECTORY:0));
        close(fd);fd=child;if(fd<0)break;
    }
    free(copy);return fd;
}
/* Turn plain words into quoted prefix FTS terms. Recognized field filters
 * are composed here, never passed through as SQL/FTS syntax from the client. */
static int uf_search(const uint8_t *in,unsigned len,char out[512]){
    unsigned n=0,i=0;const char *column=0;
    while(i<len){
        while(i<len&&!isalnum(in[i])&&in[i]<128)i++;
        unsigned start=i;while(i<len&&(isalnum(in[i])||in[i]>=128))i++;
        if(i==start)break;
        unsigned l=i-start;
        if(i<len&&in[i]==':'){
            column=0;
            const char *names[]={"author","title","collection","tag","name","composer","game","system"};
            const char *cols[]={"author","title","collection","tags","filename","author","collection","tags"};
            for(unsigned c=0;c<8;c++)if(strlen(names[c])==l&&!strncasecmp((const char*)in+start,names[c],l))column=cols[c];
            if(column){i++;continue;}
        }
        if(n) {memcpy(out+n," AND ",5);n+=5;}
        if(column){unsigned c=strlen(column);memcpy(out+n,column,c);n+=c;out[n++]=':';}
        out[n++]='"';memcpy(out+n,in+start,l);n+=l;out[n++]='"';out[n++]='*';column=0;
    }
    out[n]=0;return n!=0;
}
static uint8_t uf_label(uint8_t *dst,const unsigned char *src,uint8_t limit){
    uint8_t n=0;if(!src)return 0;
    while(*src&&n<limit){unsigned char c=*src++;dst[n++]=(c>=32&&c<127)?c:'?';}
    return n;
}
uint8_t unfs_service(unfs_session *s,unfs_principal who,const char *catalog,const uint8_t *in,uint8_t len,uint8_t out[UF_PACKET_MAX]){
    if(!s->initialized)unfs_session_init(s);
    memset(out,0,UF_PACKET_MAX);out[1]=UF_VERSION;uint8_t n=UF_HEADER,status=UF_BAD_REQUEST;
    if(len<UF_HEADER+2||len>UF_PACKET_MAX)goto finish;
    out[0]=in[0];memcpy(out+2,in+2,2);memcpy(out+6,in+6,2);
    if(uf_crc16(in,len-2)!=uf_get16(in+len-2)){status=UF_BAD_CRC;goto finish;}
    if(in[1]!=UF_VERSION){status=UF_UNSUPPORTED;goto finish;}
    if(in[4]||in[5])goto finish;
    if(!who.trusted){status=UF_DENIED;unfs_session_close(s);goto finish;}
    const uint8_t *b=in+UF_HEADER;unsigned bl=len-UF_HEADER-2;
    if(in[0]==UF_HELLO){
        if(bl)goto finish;
        status=catalog&&*catalog&&access(catalog,R_OK)==0?UF_OK:UF_UNAVAILABLE;
        out[n++]=UF_PACKET_MAX;out[n++]=UF_DATA_MAX;out[n++]=UF_QUERY_MAX;goto finish;
    }
    if(in[0]==UF_MOUNT){
        if(!bl||bl>63||memchr(b,0,bl)||b[0]!='/')goto finish;
        unfs_session_close(s);
        if(!catalog||!*catalog||sqlite3_open_v2(catalog,&s->db,SQLITE_OPEN_READONLY|SQLITE_OPEN_NOMUTEX,0)!=SQLITE_OK){status=UF_UNAVAILABLE;unfs_session_close(s);goto finish;}
        sqlite3_busy_timeout(s->db,1000);
        if(sqlite3_exec(s->db,"BEGIN",0,0,0)!=SQLITE_OK){status=UF_IO_ERROR;unfs_session_close(s);goto finish;}
        sqlite3_stmt *q=0;status=UF_NOT_FOUND;
        if(uf_prepare(s->db,&q,"SELECT id,root FROM exports WHERE mount=?")){
            sqlite3_bind_text(q,1,(const char*)b,bl,SQLITE_TRANSIENT);
            if(sqlite3_step(q)==SQLITE_ROW){
                s->export_id=sqlite3_column_int(q,0);
                if(!uf_allowed(s,who))status=UF_DENIED;
                else{s->root_fd=open((const char*)sqlite3_column_text(q,1),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);status=s->root_fd<0?UF_UNAVAILABLE:UF_OK;}
            }
        }else status=UF_IO_ERROR;
        sqlite3_finalize(q);
        if(status!=UF_OK){unfs_session_close(s);goto finish;}
        memcpy(s->mount_path,b,bl);s->mount_path[bl]=0;s->owner_uid=who.uid;s->owner_guest=who.guest;
        s->mount=uf_token();uf_put16(out+6,s->mount);goto finish;
    }
    if(!s->mount||uf_get16(in+6)!=s->mount){status=UF_STALE;goto finish;}
    if(!uf_current_access(s,who,catalog)){status=UF_DENIED;unfs_session_close(s);goto finish;}
    if(in[0]==UF_UNMOUNT){if(bl)goto finish;unfs_session_close(s);status=UF_OK;goto finish;}
    if(in[0]==UF_CLOSE||in[0]==UF_CANCEL){
        if((in[0]==UF_CANCEL&&bl)||(in[0]==UF_CLOSE&&(bl!=2||uf_get16(b)!=s->file)))goto finish;
        if(s->file_fd>=0)close(s->file_fd);
        s->file_fd=-1;s->file=0;status=UF_OK;goto finish;
    }
    if(in[0]==UF_LIST){
        if(bl<9||b[8]>UF_QUERY_MAX||(bl!=9u+b[8]&&bl!=13u+b[8])||memchr(b+9,0,b[8]))goto finish;
        uint32_t maximum=bl==13u+b[8]?uf_get32(b+9+b[8]):UINT32_MAX;
        uint32_t directory=uf_get32(b),offset=uf_get32(b+4);char prefix[4096]="",terms[512];sqlite3_stmt *q=0;
        /* A new root search/first page may acquire validated archive files.
         * Subsequent rows/pages retain this immutable listing snapshot. */
        if(!directory&&!offset){
            uf_external_refresh(s,b+9,b[8],maximum);
            if(!uf_current_access(s,who,catalog)){status=UF_DENIED;unfs_session_close(s);goto finish;}
        }
        if(directory){
            if(!uf_prepare(s->db,&q,"SELECT path FROM entries WHERE export=? AND id=? AND kind=1")){status=UF_IO_ERROR;goto finish;}
            sqlite3_bind_int(q,1,s->export_id);sqlite3_bind_int64(q,2,directory);
            if(sqlite3_step(q)!=SQLITE_ROW){sqlite3_finalize(q);status=UF_NOT_FOUND;goto finish;}
            const unsigned char *p=sqlite3_column_text(q,0);unsigned j=0;
            while(*p&&j<sizeof(prefix)-4){if(*p=='%'||*p=='_'||*p=='!')prefix[j++]='!';prefix[j++]=*p++;}
            if(*p){sqlite3_finalize(q);status=UF_TOO_LARGE;goto finish;}
            prefix[j++]='/';prefix[j++]='%';prefix[j]=0;sqlite3_finalize(q);q=0;
        }else strcpy(prefix,"%");
        int search=uf_search(b+9,b[8],terms);
        const char *sql=search?
            "SELECT e.id,e.size,e.kind,e.label,e.author FROM search JOIN search_map m ON m.rowid=search.rowid JOIN entries e ON e.id=m.entry AND e.export=m.export WHERE m.export=? AND search MATCH ? AND e.path LIKE ? ESCAPE '!' AND e.kind=0 AND e.size<=? ORDER BY bm25(search),e.id LIMIT 1 OFFSET ?":
            "SELECT id,size,kind,label,author FROM entries WHERE export=? AND parent=? AND (kind=1 OR size<=?) ORDER BY label COLLATE NOCASE,id LIMIT 1 OFFSET ?";
        const char *count=search?
            "SELECT count(*) FROM search JOIN search_map m ON m.rowid=search.rowid JOIN entries e ON e.id=m.entry AND e.export=m.export WHERE m.export=? AND search MATCH ? AND e.path LIKE ? ESCAPE '!' AND e.kind=0 AND e.size<=?":
            "SELECT count(*) FROM entries WHERE export=? AND parent=? AND (kind=1 OR size<=?)";
        status=UF_IO_ERROR;
        uint32_t total;
        if(s->list_valid && s->list_directory==directory && s->list_maximum==maximum &&
           s->list_query_length==b[8] && !memcmp(s->list_query,b+9,b[8])){
            total=s->list_total;
        }else{
            if(!uf_prepare(s->db,&q,count))goto finish;
            sqlite3_bind_int(q,1,s->export_id);
            if(search){sqlite3_bind_text(q,2,terms,-1,SQLITE_TRANSIENT);sqlite3_bind_text(q,3,prefix,-1,SQLITE_TRANSIENT);sqlite3_bind_int64(q,4,maximum);}
            else{sqlite3_bind_int64(q,2,directory);sqlite3_bind_int64(q,3,maximum);}
            if(sqlite3_step(q)!=SQLITE_ROW){sqlite3_finalize(q);goto finish;}
            total=sqlite3_column_int64(q,0);sqlite3_finalize(q);q=0;
            s->list_valid=1;s->list_directory=directory;s->list_maximum=maximum;
            s->list_query_length=b[8];memcpy(s->list_query,b+9,b[8]);s->list_total=total;
        }
        uf_put32(out+n,offset);n+=4;uf_put32(out+n,total);n+=4;
        if(offset>=total){status=UF_OK;goto finish;}
        if(!uf_prepare(s->db,&q,sql))goto finish;
        sqlite3_bind_int(q,1,s->export_id);
        if(search){sqlite3_bind_text(q,2,terms,-1,SQLITE_TRANSIENT);sqlite3_bind_text(q,3,prefix,-1,SQLITE_TRANSIENT);sqlite3_bind_int64(q,4,maximum);sqlite3_bind_int64(q,5,offset);}else{sqlite3_bind_int64(q,2,directory);sqlite3_bind_int64(q,3,maximum);sqlite3_bind_int64(q,4,offset);}
        if(sqlite3_step(q)==SQLITE_ROW){
            uf_put32(out+UF_HEADER,offset+1);uf_put32(out+n,sqlite3_column_int64(q,0));n+=4;uf_put32(out+n,sqlite3_column_int64(q,1));n+=4;
            out[n++]=sqlite3_column_int(q,2);uint8_t l=uf_label(out+n+1,sqlite3_column_text(q,3),UF_LABEL_MAX);out[n++]=l;n+=l;
            l=uf_label(out+n+1,sqlite3_column_text(q,4),UF_AUTHOR_MAX);out[n++]=l;n+=l;status=UF_OK;
        }
        sqlite3_finalize(q);goto finish;
    }
    if(in[0]==UF_OPEN){
        if(bl!=4)goto finish;
        sqlite3_stmt *q=0;status=UF_IO_ERROR;
        if(!uf_prepare(s->db,&q,"SELECT path,size,revision,crc FROM entries WHERE export=? AND id=? AND kind=0"))goto finish;
        sqlite3_bind_int(q,1,s->export_id);sqlite3_bind_int64(q,2,uf_get32(b));
        if(sqlite3_step(q)!=SQLITE_ROW){sqlite3_finalize(q);status=UF_NOT_FOUND;goto finish;}
        int fd=uf_openat(s->root_fd,(const char*)sqlite3_column_text(q,0));struct stat st;char rev[160];
        if(fd<0||fstat(fd,&st)||!S_ISREG(st.st_mode)){if(fd>=0)close(fd);sqlite3_finalize(q);status=UF_STALE;goto finish;}
        uf_revision(&st,rev);
        if(strcmp(rev,(const char*)sqlite3_column_text(q,2))){close(fd);sqlite3_finalize(q);status=UF_STALE;goto finish;}
        if(s->file_fd>=0)close(s->file_fd);
        s->file_fd=fd;s->file=uf_token();s->size=sqlite3_column_int64(q,1);s->crc=sqlite3_column_int64(q,3);strcpy(s->revision,rev);sqlite3_finalize(q);
        uf_put16(out+n,s->file);n+=2;uf_put32(out+n,s->size);n+=4;uf_put32(out+n,s->crc);n+=4;status=UF_OK;goto finish;
    }
    if(in[0]==UF_READ){
        if(bl!=7||b[6]>UF_DATA_MAX||!b[6])goto finish;
        if(!s->file||uf_get16(b)!=s->file||s->file_fd<0){status=UF_STALE;goto finish;}
        uint32_t off=uf_get32(b+2);uint8_t count=b[6];if(off>s->size){status=UF_BAD_REQUEST;goto finish;}
        if(count>s->size-off)count=s->size-off;
        struct stat st;char rev[160];if(fstat(s->file_fd,&st)){status=UF_IO_ERROR;goto finish;}uf_revision(&st,rev);
        if(strcmp(rev,s->revision)){status=UF_STALE;goto finish;}
        uf_put16(out+n,s->file);n+=2;uf_put32(out+n,off);n+=4;out[n++]=count;
        if(pread(s->file_fd,out+n,count,off)!=count){status=UF_IO_ERROR;goto finish;}
        if(fstat(s->file_fd,&st)){status=UF_IO_ERROR;goto finish;}
        uf_revision(&st,rev);if(strcmp(rev,s->revision)){status=UF_STALE;goto finish;}
        n+=count;status=UF_OK;goto finish;
    }
    status=UF_UNSUPPORTED;
finish:
    if(status!=UF_OK)n=UF_HEADER;
    out[4]=status;uf_put16(out+n,uf_crc16(out,n));return n+2;
}
