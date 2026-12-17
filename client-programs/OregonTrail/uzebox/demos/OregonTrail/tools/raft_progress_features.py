"""Live dialog drawing-stage features, independent of movie/tick positions."""
import json,re
from raft_dialog_features import ROOT,ADVANCE
font=json.loads((ROOT/'data/generated/font/manifest.json').read_text())['descriptors']
HEIGHT=[d['height'] for d in font]
BASE=['base','variables','records','lines','logical','logical2','logical_variables','consumed','previous_chars','input_chars','last_line','y','y_bits','wrapped']
FEATURES=BASE+[f'height_phase{i}' for i in range(7)]+[f'cross_phase{i}' for i in range(7)]+[f'ascii{i}' for i in range(32,128)]
class TextFeatures:
 def __init__(self,v,z):self.v=v;self.z=z;self.lines=0;self.logical=0;self.previous=0;self.total=0;self.freq=[0]*96;self.phase=[0]*7;self.cross=[0]*7;self.wrapped=0
 def add(self,t):
  logical=t['logical']
  if logical!=self.logical:self.previous+=self.total;self.total=0;self.logical=logical
  self.total=t['total'];self.lines+=1;self.wrapped+=int(t['y']==46 and self.lines>1)
  x=36
  for ch in t['text']:
   i=ord(ch)-32;p=x%7;h=HEIGHT[i];self.phase[p]+=h;self.cross[p]+=h*int(p+ADVANCE[i]>7);self.freq[i]+=1;x+=ADVANCE[i]+2
  return [1,self.v,self.z,self.lines,logical,logical*logical,logical*self.v,t['consumed'],self.previous,self.previous+t['consumed'],int(t['consumed']==t['total']),t['y'],int(t['y']).bit_count(),self.wrapped]+self.phase+self.cross+self.freq
