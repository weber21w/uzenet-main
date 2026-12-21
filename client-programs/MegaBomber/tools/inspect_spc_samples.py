from spc_samples import *
from analyze_spc import R
for name,srcs in [('03 Bomberman is Back!',[0,1,2,3,4]),('06a Bombing Melee',[0,1,10,11]),('07a Extreme Chaos',[0,1,2]),('10b The Winner!',[0]),('04 Pre-Battle Preparations',[1,2,9])]:
    spc=(R/'data/music/spc'/f'{name}.spc').read_bytes()
    for src in srcs:
        a,length,loop=decode(spc,src); z=a[-length:]; spec=abs(np.fft.rfft(z-z.mean()))
        top=np.argsort(spec[1:])[-12:]+1
        print(name,src,length,[(int(k),round(float(spec[k]/max(spec)),2)) for k in top[::-1]])
