"""The original renderer addresses fonts as tile-table offsets, not pointers."""
import subprocess,sys
size=subprocess.check_output(['avr-size',sys.argv[1]],text=True).splitlines()[1].split()
assert int(size[0])+int(size[1])<=61440,'ROM exceeds the 60 KiB application limit; refuse truncated packaging'
symbols={p[-1]:int(p[0],16) for line in subprocess.check_output(
    ['avr-nm',sys.argv[1]],text=True).splitlines() if len(p:=line.split())==3}
assert symbols['zombienator_title']-symbols['tiles']==67*48,symbols['tiles']
assert symbols['fonts']-symbols['zombienator_title']==49*48,symbols['fonts']
print('Verified contiguous tile/title/font tables (67 + 49 tiles).')
