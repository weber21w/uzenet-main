#ifdef OREGON_PROBE_NAME_CACHE
/* Bulk semantic form of E05B..E07B. Preserve original clocks for every
 * skipped record, including first-character collisions, variable-end page
 * comparisons and pointer carry. No recorded tick periods are consulted. */
if(RPC==0xe05bu && !RY){
    u16 first=(u16)zp_ram[0x69]|((u16)zp_ram[0x6a]<<8);
    u16 end=(u16)zp_ram[0x6b]|((u16)zp_ram[0x6c]<<8);
    u16 start=(u16)RA|((u16)RX<<8);
    if(RX==zp_ram[0x9c] && start>=first && start<=end && end>=first &&
       (end-first)/7u<=128u && !((start-first)%7u) && !((end-first)%7u)){
        u16 begin=(start-first)/7u,total=(end-first)/7u;
        if(total) (void)name_byte(total-1u,0,end-7u);
        u16 index=begin,pointer=start,same_first=0,cross_second=0;
        for(;index<total;index++,pointer+=7u){
            if(name_cache[index][0]!=zp_ram[0x81])continue;
            if(name_cache[index][1]==zp_ram[0x82])break;
            same_first++;cross_second+=(u8)pointer==255u;
        }
        u16 skipped=index-begin,last_page=0;
        u16 page=end&0xff00u;
        if(start>=page)last_page=skipped;
        else{u16 preceding=(page-start+6u)/7u;if(skipped>preceding)last_page=skipped-preceding;}
        u16 clocks=30u*skipped+13u*same_first+cross_second+4u*last_page+
                   7u*((pointer>>8)-(start>>8));
        zp_ram[0x9b]=(u8)pointer;zp_ram[0x9c]=(u8)(pointer>>8);
        RX=(u8)(pointer>>8);N_FLAG=Z_FLAG=0;PFLAGS|=PFLAG_C;
        if(index<total){
            clocks+=32u+4u*(RX==zp_ram[0x6c])+((u8)pointer==255u);
            RA=zp_ram[0x82];RY=1;RPC=0xe0deu;
        }else{clocks+=14u;RA=(u8)pointer;RPC=0xe087u;}
        current_cycle+=clocks;continue;
    }
}
#else
/* Engineering accelerator for original Applesoft E05B..E07B.
 * Inserted inside the probe's CPU loop; preserves flags/registers/ZP and the
 * original cycle count. This is not linked into the normal release. */
if(RPC==0xe05bu){
    uint16_t lookup_cycles=0;
#ifdef OREGON_PROBE_NAME_CACHE
    uint16_t lookup_index=(uint16_t)(((uint16_t)zp_ram[0x9c]<<8)|RA)-(uint16_t)(zp_ram[0x69]|((uint16_t)zp_ram[0x6a]<<8));
    lookup_index/=7u;
#endif
#define LOOKUP_CMP(left,right) do { uint8_t l=(left),r=(right);N_FLAG=Z_FLAG=(uint8_t)(l-r);PFLAGS=(PFLAGS&~PFLAG_C)|(l>=r); } while(0)
    for(;;){
        zp_ram[0x9b]=RA;lookup_cycles+=3;
        LOOKUP_CMP(RX,zp_ram[0x6c]);lookup_cycles+=3;
        if(RX!=zp_ram[0x6c])lookup_cycles+=3;
        else{
            lookup_cycles+=2;LOOKUP_CMP(RA,zp_ram[0x6b]);lookup_cycles+=3;
            if(!Z_FLAG){lookup_cycles+=3;RPC=0xe087;break;}
            lookup_cycles+=2;
        }
        RA=zp_ram[0x81];N_FLAG=Z_FLAG=RA;lookup_cycles+=3;
        uint16_t pointer=(uint16_t)zp_ram[0x9b]|((uint16_t)zp_ram[0x9c]<<8);
        uint8_t byte;
#ifdef OREGON_PROBE_NAME_CACHE
        byte=RY<2u?name_byte(lookup_index,RY,pointer):read_byte((uint16_t)(pointer+RY));
#else
        byte=read_byte((uint16_t)(pointer+RY));
#endif
        LOOKUP_CMP(RA,byte);lookup_cycles+=(uint16_t)(5u+((pointer&255u)+RY>255u));
        if(Z_FLAG)lookup_cycles+=3;
        else{
            lookup_cycles+=2;RA=zp_ram[0x82];N_FLAG=Z_FLAG=RA;lookup_cycles+=3;
            RY++;N_FLAG=Z_FLAG=RY;lookup_cycles+=2;
#ifdef OREGON_PROBE_NAME_CACHE
            byte=name_byte(lookup_index,RY,pointer);
#else
            byte=read_byte((uint16_t)(pointer+RY));
#endif
            LOOKUP_CMP(RA,byte);lookup_cycles+=(uint16_t)(5u+((pointer&255u)+RY>255u));
            if(!Z_FLAG){lookup_cycles+=3;RPC=0xe0de;break;}
            lookup_cycles+=2;RY--;N_FLAG=Z_FLAG=RY;lookup_cycles+=2;
        }
        PFLAGS&=(uint8_t)~PFLAG_C;lookup_cycles+=2;
        RA=zp_ram[0x9b];N_FLAG=Z_FLAG=RA;lookup_cycles+=3;
        cpu_do_adc_op(&RA,7,&N_FLAG,&Z_FLAG,&PFLAGS);lookup_cycles+=2;
#ifdef OREGON_PROBE_NAME_CACHE
        lookup_index++;
#endif
        if(!(PFLAGS&PFLAG_C)){lookup_cycles+=3;continue;}
        lookup_cycles+=2;RX++;N_FLAG=Z_FLAG=RX;lookup_cycles+=2;
        if(RX){lookup_cycles+=3;RPC=0xe059;break;}
        lookup_cycles+=2;RPC=0xe07d;break;
    }
    current_cycle+=lookup_cycles;
#undef LOOKUP_CMP
    continue;
}

#endif
