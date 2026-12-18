/* Exercise the real Identity permission loader against an in-memory account DB. */
#define main identity_server_main
#include "uzenet-identity-server.c"
#undef main
#include <assert.h>
int main(void){
    sqlite3 *db=NULL;uint32_t allowed=0,ssh=0,without_room=0,founder=0,ordinary=0;
    assert(sqlite3_open(":memory:",&db)==SQLITE_OK);
    assert(sqlite3_exec(db,"CREATE TABLE account_founders(user_id INTEGER);"
        "CREATE TABLE user_permissions(user_id INTEGER,permission TEXT);"
        "INSERT INTO user_permissions VALUES(1,'room.use'),(1,'browser.use'),"
        "(2,'room.use'),(2,'ssh.use'),(3,'browser.use'),(5,'room.use');"
        "INSERT INTO account_founders VALUES(4);",NULL,NULL,NULL)==SQLITE_OK);
    assert(load_permissions(db,1,&allowed));assert(load_permissions(db,2,&ssh));
    assert(load_permissions(db,3,&without_room));assert(load_permissions(db,4,&founder));
    assert(load_permissions(db,5,&ordinary));
    assert(allowed==(UZ_PERM_ROOM_USE|UZ_PERM_BROWSER_USE));
    assert(ssh==(UZ_PERM_ROOM_USE|UZ_PERM_SSH_USE));
    assert(without_room==UZ_PERM_BROWSER_USE && !(ordinary&UZ_PERM_BROWSER_USE));
    assert(founder==UZ_PERM_ALL && (founder&UZ_PERM_BROWSER_USE));
    assert(permission_bit("browser.use")==0x8000 && !permission_bit("unknown.use"));
    printf("%u %u %u\n",allowed,ssh,without_room);
    sqlite3_close(db);return 0;
}
