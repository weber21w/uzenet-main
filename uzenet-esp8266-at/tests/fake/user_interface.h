#ifndef USER_INTERFACE_H
#define USER_INTERFACE_H
#include "at_custom.h"
#define STATION_GOT_IP 5
typedef enum { SYSTEM_PARTITION_CUSTOMER_BEGIN=100 } partition_type_t;
uint8 wifi_station_get_connect_status(void);
#endif
