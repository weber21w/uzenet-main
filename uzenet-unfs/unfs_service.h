#ifndef UZENET_UNFS_SERVICE_H
#define UZENET_UNFS_SERVICE_H
#include <stdint.h>
#include <sqlite3.h>
#include "../uzenet-common/unfs_protocol.h"
typedef struct {
    uint8_t initialized;
    sqlite3 *db, *access_db;
    sqlite3_stmt *access_query;
    char catalog_revision[160];
    uint32_t list_directory, list_maximum, list_total;
    uint8_t list_valid, list_query_length;
    char list_query[UF_QUERY_MAX];
    int root_fd, file_fd;
    uint16_t mount, file, owner_uid;
    uint8_t owner_guest;
    char mount_path[64];
    uint32_t export_id, size, crc;
    char revision[160];
} unfs_session;
typedef struct {uint16_t uid; uint8_t trusted,guest;} unfs_principal;
void unfs_session_init(unfs_session *s);
void unfs_session_close(unfs_session *s);
/* One request -> one bounded reply, owned exclusively by the caller's connection.
 * No sidecar UID routing. catalog is administrator configuration, never wire data. */
uint8_t unfs_service(unfs_session *s,unfs_principal who,const char *catalog,
                     const uint8_t *in,uint8_t len,uint8_t out[UF_PACKET_MAX]);
#endif
