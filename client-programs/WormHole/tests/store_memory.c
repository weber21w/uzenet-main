#include <assert.h>
#include <string.h>
#include "../uw_store.h"
uint8_t test_store[131072];
int uw_store_init(void){return 1;}
void uw_store_read(uint32_t address,void *dst,size_t n){assert(address<=sizeof(test_store)&&n<=sizeof(test_store)-address);memcpy(dst,test_store+address,n);}
void uw_store_write(uint32_t address,const void *src,size_t n){assert(address<=sizeof(test_store)&&n<=sizeof(test_store)-address);memcpy(test_store+address,src,n);}
uint8_t uw_store_byte(uint32_t address){assert(address<sizeof(test_store));return test_store[address];}
