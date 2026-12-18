#ifndef ZSNAPSHOT_H
#define ZSNAPSHOT_H
#define Z_ROLLBACK 4
#define Z_SLOTS 8
#define Z_SLOT_SIZE 1024
extern uint8_t z_storage_ready;
uint8_t ZSnapshotInit(void);
void ZSnapshotSave(uint32_t frame);
uint8_t ZSnapshotLoad(uint32_t frame);
#endif
