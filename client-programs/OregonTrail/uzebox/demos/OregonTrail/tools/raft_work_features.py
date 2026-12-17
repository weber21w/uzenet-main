"""Source work paths used by the provisional BASIC timing calibration.

Graphics time is supplied by the exact native DALLES counter. This module
contains no tick-period sequence and no capture-specific timing adjustment.
"""
FEATURES=('base','vars','TCexp','firstN','active0','spawn0','bottom0','xexp0','yexp0','active1','spawn1','bottom1','xexp1','yexp1','left','right','clamp','hp0','hp17','move','shore','lowcoord','hpexp','firstKE','late','test0','test1','contact','firstbox','cull0','cull1','sign_start','sign_stop','trail_start','firstsign','sign','trail','sign_copy','trail_copy')
PHASES=(('base','TCexp','vars','firstN','active0','spawn0','bottom0','xexp0','yexp0','active1','spawn1','bottom1','xexp1','yexp1'),('base','vars','firstKE','left','right','clamp','hp0','hp17','move','shore','lowcoord','hpexp'),('base','vars','late','shore','test0','test1','contact','firstbox'),('base','vars','move','active0','active1','cull0','cull1','sign_start','sign_stop','trail_start','firstsign','sign','trail','sign_copy','trail_copy'))
def features(e):
 b=e['before']['scalars'];a=e['after']['scalars'];old=e['before']['arrays'];new=e['after']['arrays'];o=lambda n,i:old[n]['values'][i];n=lambda name,i:new[name]['values'][i]
 d={key:0 for key in FEATURES};d['base']=1;d['vars']=e['before_count'] if 'before_count' in e else len(bytes.fromhex(e['scalar_table_bytes']))//7;d['TCexp']=int(a['TC']).bit_length()
 present=[int(bool(o('FL',i) or n('FL',i))) for i in range(2)];spawn=[int(not o('FL',i) and n('FL',i)) for i in range(2)]
 for i in range(2):
  d['active'+str(i)]=present[i];d['spawn'+str(i)]=spawn[i];d['bottom'+str(i)]=int(spawn[i] and n('RY',i)==171);d['xexp'+str(i)]=int(abs(o('RX',i))).bit_length()*present[i];d['yexp'+str(i)]=int(abs(o('RY',i))).bit_length()*present[i];d['cull'+str(i)]=int(present[i] and not n('FL',i))
 d['firstN']=int('N' not in b and any(spawn));d['firstKE']=int('KE' not in b);key=int(a.get('KE',0));k=-1 if key in (136,139) else 1 if key in (138,149) else 0;hp=int(b['HP']);end=int(a['HP']);di=int(b['DI']);move=int(hp!=end)
 d.update(left=int(k<0 and hp>0),right=int(k>0 and hp<17),clamp=int((k<0 and hp>0 and di==-1) or (k>0 and hp<17 and di==1)),hp0=int(hp==0),hp17=int(hp==17),move=move,shore=int(move and end in (0,17)),lowcoord=int(move and end<2),hpexp=int(end).bit_length()*move,late=int(a['TC']>205))
 col=d['shore']
 for i in range(2):
  tested=int(not col and present[i]);d['test'+str(i)]=tested
  if tested:
   if 'X3' not in b and not (i and d['test0']):d['firstbox']=1
   rx=n('RX',i);ry=n('RY',i);contact=int(not(a['X2']<rx+11 or a['X1']>rx+31 or a['Y1']>ry+7 or a['Y2']<ry+1))
   if contact:d['contact']=1;col=1
 d['sign_start']=int(a['TC'] in (60,120,170));d['sign_stop']=int(a['TC'] in (97,157));d['trail_start']=int(a['TC']==175);d['firstsign']=int(d['sign_start'] and 'SX' not in b);d['sign']=int(bool(n('FL',2)));d['trail']=int(bool(n('FL',3)))
 extra=62*('H1' in old)+40*('T$' in old);d['sign_copy']=d['firstsign']*extra;d['trail_copy']=d['trail_start']*extra
 return d

def phase_targets(e):
 p=e['line_phase_cycles'];return [p['1090'],p['1115']-p['1090'],p['1140']-p['1115'],e['cycles_to_1170']-p['1140']-e['graphics_cycles']]
