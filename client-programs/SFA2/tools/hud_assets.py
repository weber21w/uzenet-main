"""Six visible HUD rows in the legacy 16-row asset allocation."""
import numpy as np
GLYPHS=dict(zip('ABCDEFGHIJKLMNOPQRSTUVWXYZ',[
 '010101111101101','110101110101110','011100100100011','110101101101110',
 '111100110100111','111100110100100','011100101101011','101101111101101',
 '111010010010111','001001001101010','101101110101101','100100100100111',
 '101111111101101','101111111111101','010101101101010','110101110100100',
 '010101101111011','110101110101101','011100010001110','111010010010010',
 '101101101101111','101101101101010','101101111111101','101101010101101',
 '101101010010010','111001010100111']))
def template(names,colors):
 # Names remain a caller argument for archive compatibility; gameplay has none.
 a=np.full((16,160),colors['DARK'],dtype=np.uint8)
 for i in (0,1):
  x=3 if not i else 93
  a[0:3,x:x+64]=colors['LIGHT']
  a[4:6,x:x+64]=colors['LIFE']
 return a

def fill(a,hp=(144,144),meter=(0,0),wins=(0,0),colors=None,seconds=99):
 a=a.copy()
 for i in (0,1):
  x=4 if not i else 94
  for j in range(62):
   distance=j if not i else 61-j
   a[0:3,x+j]=colors['LIFE'] if distance<(144-hp[i])*62//144 else colors['LIGHT']
   a[4:6,x+j]=colors['DARK'] if j in (20,41) else colors['LIFE'] if distance<meter[i]*62//144 else colors['LIGHT']
  for mark in (0,1):a[0:3,(69+mark*3 if not i else 87-mark*3)]=colors['LIFE'] if wins[i]>mark else colors['DARK']
 for i,digit in enumerate((seconds//10,seconds%10)):
  bits=(0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf)[digit]
  for y in range(5):
   for x in range(3):a[y,76+4*i+x]=colors['LIGHT'] if bits&(1<<(14-y*3-x)) else colors['DARK']
 return a
