#!/bin/sh

# dd positions of files
# Header       - skip=0      count=16
# PR-SIDEA     - skip=4445   count=32768
# OSHIRASE (B) - skip=37230  count=4096
# OSHIRASE (C) - skip=41343  count=4096
# TITLCHR      - skip=45456  count=8192
# ERR_CHR      - skip=53665  count=256
# OIWAI-1      - skip=88603  count=1536
# OWARI-2      - skip=96317  count=2560
# CGE-SROT     - skip=101198 count=4096
# CGE-OBJ      - skip=105311 count=3584
# CGE-MARI     - skip=108912 count=8192

INFILE=$1

if test -z "$INFILE"
then
	INFILE=/dev/zero
fi

# Directory structure
mkdir -p \
	data/chr_obj \
	data/chr_bg \
	data/chr_obj_kt \
	data/chr_bg_kt \
	data/chr_ext/oshi_b \
	data/chr_ext/oshi_c \
	data/chr_ext/title_bg \
	data/chr_ext/title_obj \
	data/chr_ext/err \
	data/chr_ext/oiwai \
	data/chr_ext/owari \
	data/chr_ext/owari_ext \
	data/chr_ext/cge_slot \
	data/chr_ext/cge_obj \
	data/chr_ext/pr_sidea_a \
	data/chr_ext/pr_sidea_b \
	data/chr_ext/pr_sidea_c \
	data/chr_ext/font_a

# CHR Common
TILE_SIZE=16
BG_BANK=256

# PR-SIDEA (a)
BANKBASE=4445
BANKLEN=4096
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/pr_sidea_a"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# PR-SIDEA (b)
BANKBASE=8541
BANKLEN=4096
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/pr_sidea_b"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# PR-SIDEA (c)
BANKBASE=12637
BANKLEN=4096
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/pr_sidea_c"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# OSHIRASE (B)
BANKBASE=37230
BANKLEN=4096
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	if test $I -ge 0 && test $I -lt 76
	then
		DEST="chr_ext/font_a"
	else
		DEST="chr_ext/oshi_b"
	fi
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`

	if test $I -eq 46 || test $I -eq 47 || test $I -eq 62 || test $I -eq 63
	then
		mv data/$DEST/tile_`printf "%.2X" $I`.bin data/$DEST/tile_`printf "%.2X" $I`.a.bin
	fi

	I=`expr $I + 1`
done

# OSHIRASE (C)
BANKBASE=41343
BANKLEN=4096
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/oshi_c"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# TITLCHR
BANKBASE=45456
BANKLEN=8192
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	if test $I -ge 0 && test $I -lt 60
	then
		I=`expr $I + 1`
		continue
	elif test $I -ge 64 && test $I -lt 76
	then
		I=`expr $I + 1`
		continue
	elif test $I -eq 61
	then
		I=`expr $I + 1`
		continue
	elif test $I -eq 62 || test $I -eq 63
	then
		DEST="chr_ext/font_a"
	else
		DEST="chr_ext/title_bg"
	fi
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`

	if test $I -eq 62 || test $I -eq 63
	then
		mv data/$DEST/tile_`printf "%.2X" $I`.bin data/$DEST/tile_`printf "%.2X" $I`.b.bin
	fi

	I=`expr $I + 1`
done

while test $I -ne $TILES
do
	J=`expr $I - $BG_BANK`
	dd if=$INFILE of=data/chr_ext/title_obj/tile_`printf "%.2X" $J`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# ERR_CHR
BANKBASE=53665
BANKLEN=256
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/err"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# OIWAI-1
BANKBASE=88603
BANKLEN=1536
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/oiwai"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# OWARI-2
BANKBASE=96317
BANKLEN=2560
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/owari"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# OWARI-2 (extra)
BANKBASE=100941
BANKLEN=208
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/owari_ext"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# CGE-SROT
BANKBASE=101198
BANKLEN=4032
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	if test $I -ge 0 && test $I -lt 46
	then
		I=`expr $I + 1`
		continue
	elif test $I -ge 48 && test $I -lt 76
	then
		I=`expr $I + 1`
		continue
	elif test $I -eq 46 || test $I -eq 47
	then
		DEST="chr_ext/font_a"
	else
		DEST="chr_ext/cge_slot"
	fi
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`

	if test $I -eq 46 || test $I -eq 47
	then
		mv data/$DEST/tile_`printf "%.2X" $I`.bin data/$DEST/tile_`printf "%.2X" $I`.b.bin
	fi

	I=`expr $I + 1`
done

# CGE-OBJ
BANKBASE=105311
BANKLEN=3584
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_ext/cge_obj"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

# CGE-MARI
BANKBASE=108912
BANKLEN=8192
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_obj_kt"
	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

while test $I -ne $TILES
do
	J=`expr $I - $BG_BANK`
	DEST="chr_bg_kt"
	if test $J -lt 57
	then
		DEST="chr_bg"
	elif test $J -ge 100 && test $J -lt 104
	then
		DEST="chr_bg"
	elif test $J -ge 114 && test $J -lt 116
	then
		DEST="chr_bg"
	elif test $J -ge 125 && test $J -lt 232
	then
		DEST="chr_bg"
	elif test $J -ge 250
	then
		DEST="chr_bg"
	fi

	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $J`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done
