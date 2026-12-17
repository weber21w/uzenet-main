"""Live work features for loss resume; no replay-indexed period sequence."""
FEATURES=('base','vars','records','height','source_carries','height_mod8','population','population_bits','zeros','negative','deaths','death_indices','copied_chars','source_indices','source_bits','final_bits','hp_bits','hp0','hp1','hp17','rock','rock1','loop_index_bits')
PHASES=(('base','vars','height','source_carries','height_mod8'),('base','vars','population','population_bits','zeros','negative','deaths','death_indices','copied_chars','source_indices','source_bits','final_bits','loop_index_bits'),('base','vars','hp_bits','hp0','hp1','hp17','rock','rock1'))
def features(e):
 s=e['before']['scalars'];a=e['before']['arrays'];n=int(s['NP']);hp=int(s['HP']);records=int(s['Z']);height=31+9*records;names=list(a['N$']['values'][:5]);conditions=a['H1']['values'];remaining=n
 d={k:0 for k in FEATURES};d.update(base=1,vars=e['variables'],records=records,height=height,source_carries=(7712+30*height)//256-7712//256,height_mod8=height%8,population=n,population_bits=n.bit_length(),hp_bits=hp.bit_length(),hp0=int(hp==0),hp1=int(hp==1),hp17=int(hp==17),rock=int(s['RO']!=-1),rock1=int(s['RO']==1))
 for i in range(n):
  d['loop_index_bits']+=i.bit_length()
  if conditions[i]==0:d['zeros']+=1
  elif conditions[i]!=-2:d['negative']+=1
  if conditions[i]==-2:
   remaining-=1;d['deaths']+=1;d['death_indices']+=i;d['source_indices']+=remaining;d['source_bits']+=remaining.bit_length();d['copied_chars']+=len(names[remaining]);names[i]=names[remaining]
 d['final_bits']=remaining.bit_length()
 return d

def targets(e):
 p=e['phase_cycles'];return [p[0],p[1]-p[0],p[2]-p[1]-e['graphics_cycles']]
