/* Scalar names are append-only during original FLOAT; values stay live. */
static u8 name_cache[128][2],name_count;
#define OREGON_PROBE_NAME_CACHE 1
static u8 name_byte(u16 index,u8 column,u16 pointer){
 if(index>=128u)return CPUPeekByte(pointer+column);
 if(index>=name_count){
  u16 base=(u16)zp_ram[0x69]|((u16)zp_ram[0x6a]<<8);
  while(name_count<=index){u16 address=base+(u16)name_count*7u;name_cache[name_count][0]=CPUPeekByte(address);name_cache[name_count][1]=CPUPeekByte(address+1u);name_count++;}
 }
 return name_cache[index][column];
}
