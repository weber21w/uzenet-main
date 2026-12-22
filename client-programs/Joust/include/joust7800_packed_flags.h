/* Canonical byte values at the original addresses, stored in seven flag bits.
 * Directions retain zero as well as +1/-1. Only the native profile enables it.
 * No ISR writes these bytes; read/modify/write belongs to foreground gameplay.
 */
#if JOUST_PACKED_BIRD_FLAGS
static inline __attribute__((always_inline)) u8 JoustPackedReadField(u16 slot,u8 shift,u8 mask){
 u8 v=(ram[JOUST_PACKED_FLAGS_OFFSET+slot]>>shift)&mask;
 return mask==3 && v==3?255:v;
}
static inline __attribute__((always_inline)) u8 JoustPackedLocation(u16 addr){
#ifdef JOUST_NATIVE_COMPACT_FOOT_INDEX
 if((u16)(addr-0x1ff2u)<10)return 175+addr-0x1ff2u;
#endif
#ifdef JOUST_NATIVE_COMPACT_WAVE_FLAGS
 if((u16)(addr-0x98u)<5)return addr-0x98u;
 if((u16)(addr-0x26c1u)<3)return 5+addr-0x26c1u;
#endif
 if((u16)(addr-0x00f3u)<10)return 32+(addr-0x00f3u);
 if((u16)(addr-0x2272u)<25)return 64+(addr-0x2272u);
 if((u16)(addr-0x014au)<10)return 96+(addr-0x014au);
 if((u16)(addr-0x233au)<25)return 128+(addr-0x233au);
 if((u16)(addr-0x202eu)<10)return 160+(addr-0x202eu);
 return 255;
}
#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_PACKED_CODE_REFERENCE)
u8 JoustPackedReadCode(u8 code) __attribute__((pure));
void JoustPackedWriteCode(u8 code,u8 value);
#else
static inline u8 JoustPackedReadCode(u8 code){
#ifdef JOUST_NATIVE_COMPACT_WAVE_FLAGS
 if(code<8)return (ram[JOUST_WAVE_FLAGS_OFFSET]>>code)&1;
#endif
#ifdef JOUST_NATIVE_COMPACT_FOOT_INDEX
 if(code>=175 && code<185)return ram[JOUST_PACKED_FLAGS_OFFSET+(code&31)]>>5;
#endif
 u8 type=code>>5,flags=ram[JOUST_PACKED_FLAGS_OFFSET+(code&31)];
 if(type<=3)return (flags>>(type-1))&1;
 u8 v=(flags>>(type==4?3:5))&3;return v==3?255:v;
}
static inline void JoustPackedWriteCode(u8 code,u8 value){
#ifdef JOUST_NATIVE_COMPACT_WAVE_FLAGS
 if(code<8){u8 mask=1u<<code;ram[JOUST_WAVE_FLAGS_OFFSET]=(ram[JOUST_WAVE_FLAGS_OFFSET]&~mask)|((value&1)<<code);return;}
#endif
#ifdef JOUST_NATIVE_COMPACT_FOOT_INDEX
 if(code>=175 && code<185){u8 *p=ram+JOUST_PACKED_FLAGS_OFFSET+(code&31);*p=(*p&31)|((value&7)<<5);return;}
#endif
 u8 type=code>>5,shift=type<=3?type-1:type==4?3:5;
 u8 mask=type<=3?1:3,v=type<=3?value&1:(value&1)|((value>>6)&2);
 u8 *p=ram+JOUST_PACKED_FLAGS_OFFSET+(code&31);
 *p=(*p&~(mask<<shift))|(v<<shift);
}
#endif
#endif
