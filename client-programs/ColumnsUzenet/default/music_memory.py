from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'default/network.mk';s=p.read_text().replace('-fdata-sections','-fdata-sections -fno-common');p.write_text(s)
p=r/'columns_music.c';s=p.read_text().replace('#include <avr/pgmspace.h>','#include <avr/pgmspace.h>\n#include <string.h>').replace('if(pf_open("COLUNET.UZE")!=FR_OK', 'strcpy_P((char*)buf,PSTR("COLUNET.UZE"));\n    if(pf_open((char*)buf)!=FR_OK');p.write_text(s)
