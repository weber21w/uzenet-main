#!/bin/sh

# dd positions of banks
# iNES - skip=0     count=16
# PRG0 - skip=16    count=32784
# CHR0 - skip=16400 count=8192

INFILE=$1

if test -z "$INFILE"
then
	INFILE=/dev/zero
fi

# Directory structure
mkdir -p data/chr_obj data/chr_bg

# CHR Common
TILE_SIZE=16
BG_BANK=256

# CHR bank 00
BANKBASE=32784
BANKLEN=8192
TILES=`expr $BANKLEN / $TILE_SIZE`

I=0
while test $I -ne $BG_BANK && test $I -ne $TILES
do
	dd if=$INFILE of=data/chr_obj/tile_`printf "%.2X" $I`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done

while test $I -ne $TILES
do
	J=`expr $I - $BG_BANK`
	dd if=$INFILE of=data/chr_bg/tile_`printf "%.2X" $J`.bin bs=1 count=$TILE_SIZE skip=`expr $I \* $TILE_SIZE + $BANKBASE`
	I=`expr $I + 1`
done
