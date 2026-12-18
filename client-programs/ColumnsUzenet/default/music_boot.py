from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'main.c';s=p.read_text().replace('\tInitMusicPlayer(patches);\n#if COLUMNS_NET\n\tColumnsMusicInit();\n#endif','\tInitMusicPlayer(patches);').replace('\t\tvram[i] = RAM_TILES_COUNT;\n\t\t/*','\t\tvram[i] = RAM_TILES_COUNT;\n#if COLUMNS_NET\n\tColumnsMusicInit();\n#endif\n\t\t/*');p.write_text(s)
p=r/'.gitignore';s=p.read_text()+'\ndefault/music-test/\ndefault/match-screenshots/\ndefault/mconvert\n';p.write_text(s)
