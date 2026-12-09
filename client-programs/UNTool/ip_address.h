#ifndef IP_ADDRESS_H
#define IP_ADDRESS_H
#include "uzebox.h"
/* Quoted AT address payload, including its final quote and no trailing data. */
u8 EspIp4(const char* text);
u8 EspIp6(const char* text);
#endif
