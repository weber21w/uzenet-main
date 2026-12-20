from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'default/network.mk';s=p.read_text().replace(' -flto','');p.write_text(s)
p=r/'columns_netplay.h';s=p.read_text().replace('#define CN_QUEUE 16u','#define CN_QUEUE 16u\n#define CN_LOCAL_QUEUE 8u').replace('local[CN_QUEUE]','local[CN_LOCAL_QUEUE]').replace('tx[25]','tx[CN_PACKET]');p.write_text(s)
p=r/'columns_netplay.c';s=p.read_text().replace('n->captured-n->sent)==CN_QUEUE','n->captured-n->sent)==CN_LOCAL_QUEUE').replace('n->local[n->captured++ & (CN_QUEUE-1u)]','n->local[n->captured++ & (CN_LOCAL_QUEUE-1u)]').replace('n->local[(n->sent+i)&(CN_QUEUE-1u)]','n->local[(n->sent+i)&(CN_LOCAL_QUEUE-1u)]');p.write_text(s)
# The 32-byte remote queue is unused during START; borrow it instead of
# permanently overallocating the 20-byte gameplay TX buffer to 25 bytes.
p=r/'columns_network.c';s=p.read_text().replace('Startup borrows the unused TX packet','Startup borrows the unused remote queue').replace('u8 *p=net.play.tx;','u8 *p=(u8*)net.play.remote;').replace('um_request(&net.serial,net.play.tx,21u)','um_request(&net.serial,(u8*)net.play.remote,21u)');p.write_text(s)
p=r/'tests/test_netplay.c';s=p.read_text().replace('i<CN_QUEUE;i++)assert(CN_Capture','i<CN_LOCAL_QUEUE;i++)assert(CN_Capture');p.write_text(s)
# All emulator runs must use the on-card short filename for the bundle.
p=r/'tools/check_network_avr.py';s=p.read_text().replace("directory/'ColumnsNet.uze'","directory/'COLUNET.UZE'");s=s.replace("a.frames(45);a.screenshot(directory/'title.png')", "assert a.memory('SRAM',symbols['music_flags'],1)[0]&1, 'Music SD/SPI load failed'\n        a.frames(45);a.screenshot(directory/'title.png')");p.write_text(s)
p=r/'tools/check_visual.py';s=p.read_text().replace("str(r/'default'/f'{name}.uze')", "str(r/'default'/('COLUNET.UZE' if name=='ColumnsNet' else f'{name}.uze'))");p.write_text(s)
