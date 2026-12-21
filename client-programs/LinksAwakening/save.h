/* Two standard Uzebox EEPROM blocks per file. Commit the version byte last,
 * leaving the preceding generation valid if power disappears during a save.
 * Frozen records and directory live in unused SPI space, not the tile cache. */
#define SAVE_IMAGE 0x9000
#define SAVE_META 0x9040
static u8 save_slot,save_step,save_clock;
static u16 SaveCrc(const u8 *p){
    u16 crc=0xffff;
    for(u8 i=3;i<30;++i){crc^=(u16)p[i]<<8;for(u8 b=0;b<8;++b)crc=crc&0x8000?(crc<<1)^0x1021:crc<<1;}
    return crc;
}
static u8 SaveValid(u16 at){
    for(u8 i=0;i<32;++i)sprite[i]=ReadEeprom(at+i);
    return sprite[2]==1 && SaveCrc(sprite)==((u16)sprite[30]|((u16)sprite[31]<<8));
}
static void SaveLoad(void){
    for(u8 slot=0;slot<3;++slot){
        SpiRamWriteU8(1,SHELL_FLAGS+slot,0);
        SpiRamWriteU8(1,POWDER_COUNTS+slot,0);
        u16 addresses[2];u8 generation=0,active=255;
        for(u8 copy=0;copy<2;++copy){
            u16 id=0x4c40+slot*2+copy;u8 free_block=0;
            if(EepromBlockExists(id,addresses+copy,&free_block)){
                if(!free_block){save_error=1;addresses[copy]=0;continue;}
                addresses[copy]=(u16)free_block*32;
                WriteEeprom(addresses[copy]+2,0);
                WriteEeprom(addresses[copy],id);WriteEeprom(addresses[copy]+1,id>>8);
            }
            if(SaveValid(addresses[copy]) && (active==255 || (s8)(sprite[3]-generation)>0)){
                active=copy;generation=sprite[3];
            }
        }
        u16 meta=SAVE_META+slot*6;
        SpiRamWriteFrom(1,meta,addresses,4);SpiRamWriteU8(1,meta+4,generation);SpiRamWriteU8(1,meta+5,active);
        if(active==255)continue;
        SaveValid(addresses[active]);u8 bit=1<<slot,flags=sprite[9];
        created|=bit;memcpy(names[slot],sprite+4,5);
        if(flags&1)shields|=bit;if(flags&2)swords|=bit;
        if(flags&4)field_shells|=bit;if(flags&8)forest_chests|=bit;
        if(flags&16)cave_chests|=bit;if(flags&32)owl_seen|=bit;
        if(flags&64)forest_seen|=bit;if(flags&128)opening_done|=bit;
        seashells[slot]=sprite[10];wallets[slot]=(u16)sprite[11]|((u16)sprite[12]<<8);
        SpiRamWriteU8(1,SHELL_FLAGS+slot,sprite[13]);
        SpiRamWriteU8(1,POWDER_COUNTS+slot,(sprite[14]&128)?128:sprite[14]>20?20:sprite[14]);
    }
}
/* Called after rendering, once per frame. No EEPROM busy-wait in gameplay;
 * unchanged files perform no writes. Each transaction freezes one file. */
static void SaveFrame(void){
    if(save_error || (EECR&(1<<EEPE)))return;
    u16 meta=SAVE_META+save_slot*6;
    u8 active=SpiRamReadU8(1,meta+5),target=active==0?1:0;
    u16 at=SpiRamReadU16(1,meta+target*2);
    if(save_step){
        u8 index=save_step==1 || save_step==31?2:save_step+1;
        u8 value=save_step==1?0:save_step==31?1:SpiRamReadU8(1,SAVE_IMAGE+index);
        if(ReadEeprom(at+index)!=value)WriteEeprom(at+index,value);
        if(++save_step==32){
            SpiRamWriteU8(1,meta+4,SpiRamReadU8(1,SAVE_IMAGE+3));
            SpiRamWriteU8(1,meta+5,target);save_step=0;
        }
        return;
    }
    if(++save_clock<60)return;save_clock=0;
    if(created&(1<<save_slot)){
        u8 bit=1<<save_slot;memset(sprite,0,32);sprite[2]=1;
        sprite[3]=SpiRamReadU8(1,meta+4)+1;memcpy(sprite+4,names[save_slot],5);
        sprite[9]=(!!(shields&bit))|(!!(swords&bit)<<1)|(!!(field_shells&bit)<<2)|
            (!!(forest_chests&bit)<<3)|(!!(cave_chests&bit)<<4)|(!!(owl_seen&bit)<<5)|
            (!!(forest_seen&bit)<<6)|(!!(opening_done&bit)<<7);
        sprite[10]=seashells[save_slot];sprite[11]=wallets[save_slot];sprite[12]=wallets[save_slot]>>8;
        sprite[13]=FieldFlags(save_slot);
        sprite[14]=SpiRamReadU8(1,POWDER_COUNTS+save_slot);
        u8 changed=active==255;
        if(!changed){u16 old=SpiRamReadU16(1,meta+active*2);for(u8 i=4;i<30;++i)if(ReadEeprom(old+i)!=sprite[i])changed=1;}
        if(changed){u16 crc=SaveCrc(sprite);sprite[30]=crc;sprite[31]=crc>>8;SpiRamWriteFrom(1,SAVE_IMAGE,sprite,32);save_step=1;return;}
    }
    save_slot=(save_slot+1)%3;
}
