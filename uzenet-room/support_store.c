/* Isolated support database: no dependency on account credentials or CA material. */
#include "support_store.h"
#include <openssl/rand.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

static sqlite3_stmt *statement(support_store *s,const char *sql){
    sqlite3_stmt *q=NULL;
    if(sqlite3_prepare_v2(s->db,sql,-1,&q,NULL)!=SQLITE_OK)return NULL;
    return q;
}
static int execute(support_store *s,const char *sql){return sqlite3_exec(s->db,sql,NULL,NULL,NULL)==SQLITE_OK;}
static uint32_t support_le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int state(support_store *s){
    sqlite3_stmt *q=statement(s,"SELECT state,generation FROM support_sessions WHERE code=?");
    if(!q)return UH_UNAVAILABLE;
    sqlite3_bind_text(q,1,s->code,-1,SQLITE_STATIC);
    int result=UH_UNAVAILABLE;
    if(sqlite3_step(q)==SQLITE_ROW){
        const char *v=(const char *)sqlite3_column_text(q,0);
        result=!strcmp(v,"waiting")?UH_WAITING:!strcmp(v,"claimed")?UH_CLAIMED:
               !strcmp(v,"expired")?UH_EXPIRED:UH_CLOSED;
        if((uint32_t)sqlite3_column_int64(q,1)!=s->generation)result=UH_STALE;
    }
    sqlite3_finalize(q);return result;
}
static int expire(support_store *s){
    /* SQLite and Python both use UTC epoch seconds. Never extend consent on traffic. */
    return execute(s,"UPDATE support_sessions SET state='expired' WHERE state IN ('waiting','claimed','disconnected') AND expires_at<=CAST(strftime('%s','now') AS INTEGER);"
                     "UPDATE support_sessions SET state='disconnected' WHERE state IN ('waiting','claimed') AND last_seen<CAST(strftime('%s','now') AS INTEGER)-20;");
}
static int support_create(support_store *s,const char *path,uint16_t uid,const uint8_t certificate[32],const uint8_t builds[8],int resumable){
    memset(s,0,sizeof(*s));
    if(!path||!*path||!uid||uid==65535)return UH_UNAVAILABLE;
    if(sqlite3_open_v2(path,&s->db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_NOMUTEX,NULL)!=SQLITE_OK)return UH_UNAVAILABLE;
    sqlite3_busy_timeout(s->db,250);
    s->resumable=resumable;s->generation=resumable?1:0;s->expires=(uint32_t)time(NULL)+UH_SECONDS;
    if(!execute(s,"PRAGMA foreign_keys=ON; BEGIN IMMEDIATE")||!expire(s))goto fail;
    /* Bounded retention, creation rate and active sessions, independent of certificate rotation. */
    if(!execute(s,"DELETE FROM support_events WHERE code IN(SELECT code FROM support_sessions WHERE created_at<CAST(strftime('%s','now') AS INTEGER)-604800);"
                  "DELETE FROM support_sessions WHERE created_at<CAST(strftime('%s','now') AS INTEGER)-604800;"
                  "DELETE FROM support_audit WHERE at<CAST(strftime('%s','now') AS INTEGER)-604800;"))goto fail;
    char fingerprint[65];
    for(unsigned n=0;n<32;n++)snprintf(fingerprint+n*2,3,"%02x",certificate[n]);
    sqlite3_stmt *q=statement(s,"SELECT (SELECT count(*) FROM support_sessions WHERE certificate=? AND created_at>CAST(strftime('%s','now') AS INTEGER)-3600),"
        "(SELECT count(*) FROM support_sessions WHERE user_id=? AND created_at>CAST(strftime('%s','now') AS INTEGER)-3600),"
        "(SELECT count(*) FROM support_sessions WHERE state IN ('waiting','claimed')),"
        "(SELECT count(*) FROM support_sessions WHERE created_at>CAST(strftime('%s','now') AS INTEGER)-3600)");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,fingerprint,-1,SQLITE_STATIC);sqlite3_bind_int(q,2,uid);
    int limited=sqlite3_step(q)!=SQLITE_ROW||sqlite3_column_int(q,0)>=3||sqlite3_column_int(q,1)>=6||
        sqlite3_column_int(q,2)>=128||sqlite3_column_int(q,3)>=1024;
    sqlite3_finalize(q);
    if(limited){execute(s,"ROLLBACK");return UH_LIMIT;}
    uint8_t random[4];if(RAND_bytes(random,sizeof(random))!=1)goto fail;
    for(unsigned n=0;n<4;n++)snprintf(s->code+n*2,3,"%02X",random[n]);
    q=statement(s,"INSERT INTO support_sessions(code,user_id,certificate,tool_build,firmware_build,state,created_at,expires_at,last_seen,resumable,generation) "
        "VALUES(?,?,?,?,?,'waiting',CAST(strftime('%s','now') AS INTEGER),CAST(strftime('%s','now') AS INTEGER)+600,CAST(strftime('%s','now') AS INTEGER),?,?)");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,s->code,-1,SQLITE_STATIC);sqlite3_bind_int(q,2,uid);
    sqlite3_bind_text(q,3,fingerprint,-1,SQLITE_STATIC);
    sqlite3_bind_int64(q,4,support_le32(builds));sqlite3_bind_int64(q,5,support_le32(builds+4));
    sqlite3_bind_int(q,6,resumable);sqlite3_bind_int(q,7,s->generation);
    int inserted=sqlite3_step(q);sqlite3_finalize(q);
    if(inserted==SQLITE_CONSTRAINT){execute(s,"ROLLBACK");memset(s->code,0,sizeof(s->code));return UH_LIMIT;}
    if(inserted!=SQLITE_DONE)goto fail;
    q=statement(s,"INSERT INTO support_audit(code,at,actor,event) VALUES(?,CAST(strftime('%s','now') AS INTEGER),?,'device.begin')");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,s->code,-1,SQLITE_STATIC);sqlite3_bind_int(q,2,uid);
    int audited=sqlite3_step(q);sqlite3_finalize(q);
    if(audited!=SQLITE_DONE||!execute(s,"COMMIT"))goto fail;
    q=statement(s,"SELECT expires_at FROM support_sessions WHERE code=?");
    if(!q)return UH_UNAVAILABLE;
    sqlite3_bind_text(q,1,s->code,-1,SQLITE_STATIC);
    if(sqlite3_step(q)==SQLITE_ROW)s->expires=(uint32_t)sqlite3_column_int64(q,0);
    sqlite3_finalize(q);
    return UH_WAITING;
fail:
    execute(s,"ROLLBACK");memset(s->code,0,sizeof(s->code));return UH_UNAVAILABLE;
}

int support_begin(support_store *s,const char *path,uint16_t uid,const uint8_t certificate[32],const uint8_t builds[8]){
    return support_create(s,path,uid,certificate,builds,0);
}
int support_begin_v2(support_store *s,const char *path,uint16_t uid,const uint8_t certificate[32],const uint8_t builds[8]){
    return support_create(s,path,uid,certificate,builds,1);
}
unsigned support_remaining(support_store *s){
    time_t now=time(NULL);
    return s->expires>(uint64_t)now ? (unsigned)((uint64_t)s->expires-now>UH_SECONDS?UH_SECONDS:s->expires-now):0;
}
int support_resume(support_store *s,const char *path,uint16_t uid,const uint8_t certificate[32],const uint8_t code[8]){
    memset(s,0,sizeof(*s));
    for(unsigned n=0;n<8;n++)if(!((code[n]>='0'&&code[n]<='9')||(code[n]>='A'&&code[n]<='F')))return UH_INVALID;
    if(!path||!*path||!uid||uid==65535)return UH_UNAVAILABLE;
    if(sqlite3_open_v2(path,&s->db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_NOMUTEX,NULL)!=SQLITE_OK)return UH_UNAVAILABLE;
    sqlite3_busy_timeout(s->db,250);
    if(!execute(s,"BEGIN IMMEDIATE")||!expire(s))goto fail;
    char fingerprint[65];for(unsigned n=0;n<32;n++)snprintf(fingerprint+n*2,3,"%02x",certificate[n]);
    sqlite3_stmt *q=statement(s,"SELECT expires_at,generation,claimed_by,state FROM support_sessions WHERE code=? AND user_id=? AND certificate=? AND resumable=1");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,(const char*)code,8,SQLITE_STATIC);sqlite3_bind_int(q,2,uid);sqlite3_bind_text(q,3,fingerprint,-1,SQLITE_STATIC);
    if(sqlite3_step(q)!=SQLITE_ROW){sqlite3_finalize(q);execute(s,"ROLLBACK");return UH_CLOSED;}
    memcpy(s->code,code,8);s->expires=(uint32_t)sqlite3_column_int64(q,0);s->generation=(uint32_t)sqlite3_column_int64(q,1);
    int claimed=sqlite3_column_type(q,2)!=SQLITE_NULL;
    const char *v=(const char*)sqlite3_column_text(q,3);
    int ended=!strcmp(v,"expired")?UH_EXPIRED:!strcmp(v,"closed")?UH_CLOSED:-1;
    sqlite3_finalize(q);
    if(ended>=0){execute(s,"COMMIT");return ended;}
    /* Never displace a different, newly consented session on this certificate. */
    q=statement(s,"SELECT count(*) FROM support_sessions WHERE certificate=? AND code<>? AND state IN ('waiting','claimed')");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,fingerprint,-1,SQLITE_STATIC);sqlite3_bind_text(q,2,s->code,-1,SQLITE_STATIC);
    int other=sqlite3_step(q)!=SQLITE_ROW||sqlite3_column_int(q,0)!=0;sqlite3_finalize(q);
    if(other){execute(s,"ROLLBACK");return UH_CLOSED;}
    q=statement(s,"UPDATE support_sessions SET state=?,generation=generation+1,last_seen=CAST(strftime('%s','now') AS INTEGER) WHERE code=?");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,claimed?"claimed":"waiting",-1,SQLITE_STATIC);sqlite3_bind_text(q,2,s->code,-1,SQLITE_STATIC);
    int done=sqlite3_step(q);sqlite3_finalize(q);
    if(done!=SQLITE_DONE)goto fail;
    q=statement(s,"INSERT INTO support_audit(code,at,actor,event) VALUES(?,CAST(strftime('%s','now') AS INTEGER),?,'device.resume')");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,s->code,-1,SQLITE_STATIC);sqlite3_bind_int(q,2,uid);
    done=sqlite3_step(q);sqlite3_finalize(q);
    if(done!=SQLITE_DONE||!execute(s,"COMMIT"))goto fail;
    s->generation++;s->resumable=1;return claimed?UH_CLAIMED:UH_WAITING;
fail:
    execute(s,"ROLLBACK");return UH_UNAVAILABLE;
}

static int valid_trace(const uint8_t *p){
    uint8_t checksum=0;for(unsigned n=0;n<8;n++)checksum^=p[n];
    if(checksum)return 0;
    switch(p[2]){
        case 1:return p[3]<=3;
        case 2:return p[3]<=9&&p[4]<=2;
        case 3:return p[3]<=5;
        case 4:return p[3]<=2&&p[4]<=9;
        case 5:return p[3]==0&&p[4]==0; /* Round-trip time in Vsync ticks. */
        default:return 0;
    }
}
int support_step(support_store *s,unsigned op,const uint8_t *p,unsigned length){
    if(!s->db||!s->code[0])return UH_UNAVAILABLE;
    if(!((op==UH_TRACE&&length==8&&valid_trace(p))||((op==UH_POLL||op==UH_CLOSE||(op==UH_DETACH&&s->resumable))&&!length)))return UH_INVALID;
    if(!execute(s,"BEGIN IMMEDIATE")||!expire(s))goto fail;
    int status=state(s);
    if(status!=UH_WAITING&&status!=UH_CLAIMED){execute(s,"COMMIT");return status;}
    sqlite3_stmt *q;
    if(op==UH_TRACE){
        q=statement(s,"INSERT INTO support_events(code,seq,received_at,record) SELECT code,event_count+1,CAST(strftime('%s','now') AS INTEGER),? "
            "FROM support_sessions WHERE code=? AND event_count<720");
        if(!q)goto fail;
        sqlite3_bind_blob(q,1,p,8,SQLITE_STATIC);sqlite3_bind_text(q,2,s->code,-1,SQLITE_STATIC);
        int done=sqlite3_step(q);sqlite3_finalize(q);
        if(done!=SQLITE_DONE)goto fail;
        if(!sqlite3_changes(s->db)){execute(s,"ROLLBACK");return UH_LIMIT;}
    }
    q=statement(s,op==UH_DETACH?
        "UPDATE support_sessions SET state='disconnected',last_seen=CAST(strftime('%s','now') AS INTEGER) WHERE code=?":op==UH_CLOSE?
        "UPDATE support_sessions SET state='closed',last_seen=CAST(strftime('%s','now') AS INTEGER) WHERE code=?":
        op==UH_TRACE?"UPDATE support_sessions SET last_seen=CAST(strftime('%s','now') AS INTEGER),event_count=event_count+1 WHERE code=?":
        "UPDATE support_sessions SET last_seen=CAST(strftime('%s','now') AS INTEGER) WHERE code=?");
    if(!q)goto fail;
    sqlite3_bind_text(q,1,s->code,-1,SQLITE_STATIC);
    int done=sqlite3_step(q);sqlite3_finalize(q);
    if(done!=SQLITE_DONE||!execute(s,"COMMIT"))goto fail;
    return op==UH_CLOSE?UH_CLOSED:status;
fail:
    execute(s,"ROLLBACK");return UH_UNAVAILABLE;
}
void support_finish(support_store *s){
    if(s->db){
        sqlite3_stmt *q=statement(s,"UPDATE support_sessions SET state='disconnected' WHERE code=? AND generation=? AND state IN ('waiting','claimed')");
        if(q){sqlite3_bind_text(q,1,s->code,-1,SQLITE_STATIC);sqlite3_bind_int64(q,2,s->generation);sqlite3_step(q);sqlite3_finalize(q);}
        sqlite3_close(s->db);
    }
    memset(s,0,sizeof(*s));
}
