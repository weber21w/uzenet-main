#!/bin/sh

# dd positions of files
# iNES - skip=0     count=16
# PRG0 - skip=16    count=32768
# CHR0 - skip=32784 count=8192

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
	data/chr_obj_cls \
	data/chr_bg_kt

# CHR Common
TILE_SIZE=16
BG_BANK=256

# CGE-MARI
BANKBASE=32784
BANKLEN=8192
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	DEST="chr_obj_kt"
	if test $I -lt 58
	then
		DEST="chr_obj_cls"
	elif test $I -ge 87 && test $I -lt 90
	then
		I=`expr $I + 1`
		continue
	fi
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
	elif test $J -ge 100 && test $J -lt 116
	then
		DEST="chr_bg"
	elif test $J -ge 118 && test $J -lt 232
	then
		DEST="chr_bg"
	elif test $J -ge 250
	then
		DEST="chr_bg"
	fi

	dd if=$INFILE of=data/$DEST/tile_`printf "%.2X" $J`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done
