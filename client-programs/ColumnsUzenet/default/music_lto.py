from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'default/network.mk';s=p.read_text().replace('-fno-common','-fno-common -flto').replace('$(CC) -mmcu=$(MCU) -Wl','$(CC) -flto -mmcu=$(MCU) -Wl');p.write_text(s)
