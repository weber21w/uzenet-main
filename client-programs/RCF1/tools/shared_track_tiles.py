"""Normalize track artwork to the fixed flash atlas without editing source PNGs."""
import numpy as np
from PIL import Image

def rgb(code):
    code=code.astype(np.int32)
    return np.stack(((code&7)*255//7,((code>>3)&7)*255//7,(code>>6)*255//3),-1)

def quantize(image):
    a=np.asarray(image).astype(np.int32)
    return ((np.rint(a[:,:,2]*3/255).astype(int)<<6)|(np.rint(a[:,:,1]*7/255).astype(int)<<3)|np.rint(a[:,:,0]*7/255).astype(int)).astype(np.uint8)

def cells(a):
    return a.reshape(128,8,128,8).transpose(0,2,1,3).reshape(-1,64)

def pattern(tile):
    labels={}
    return bytes(labels.setdefault(int(v),len(labels)) for v in tile)

def raw_codes(image):
    a=np.asarray(image).astype(np.int32)
    return (a[:,:,0]<<16)|(a[:,:,1]<<8)|a[:,:,2]

class SharedAtlas:
    def __init__(self,tiles,reference):
        self.tiles=tiles
        self.exact={bytes(t):i for i,t in enumerate(tiles)}
        raw=cells(raw_codes(reference)); q=cells(quantize(reference))
        self.patterns={}
        seen=set()
        for source,target in zip(raw,q):
            key=bytes(source)
            if key in seen: continue
            seen.add(key)
            index=self.exact[bytes(target)]
            self.patterns.setdefault(pattern(source),[]).append(index)
        self.colors=rgb(tiles)
        # Material differences dominate minor texture/color discrepancies.
        self.material=np.full(256,4,np.uint8)
        self.material[[0x9b,0x5b,0xdb,0xc9,0xd2,0xc0,0xe4,0xed]]=0
        self.material[[0x56,0x5f,0x67,0x04,0x27,0xff,0xf6]]=1
        self.material[[0xb6,0xb7,0x6e]]=2
        self.material[[0x29,0x32,0x2a,0x18,0x7a,0x75,0x10,0x20]]=3
        self.classes=self.material[tiles]

    def convert(self,image):
        raw=cells(raw_codes(image)); quant=cells(quantize(image))
        unique,first,inverse,counts=np.unique(raw,axis=0,return_index=True,return_inverse=True,return_counts=True)
        source_colors=np.unique(raw)
        source_rgb=np.stack((source_colors>>16,(source_colors>>8)&255,source_colors&255),-1)
        # Match raw pixel patterns first, before DAC quantization merges shades.
        votes=np.zeros((len(source_colors),256),np.int64)
        for tile,q,count in zip(unique,quant[first],counts):
            candidates=self.patterns.get(pattern(tile),[])
            if not candidates: continue
            source=np.stack((tile>>16,(tile>>8)&255,tile&255),-1)
            distance=np.mean((self.colors[candidates]-source)**2,axis=(1,2))
            best=candidates[int(distance.argmin())]
            np.add.at(votes,(np.searchsorted(source_colors,tile),self.tiles[best]),int(count))
        std_palette=np.array([int(np.mean((rgb(np.arange(256))-c)**2,axis=1).argmin()) for c in source_rgb],np.uint8)
        populated=votes.max(axis=1)>0
        std_palette[populated]=votes[populated].argmax(axis=1)
        normalized=std_palette[np.searchsorted(source_colors,unique)]
        if sum(bytes(q) in self.exact for q in quant[first])>=len(unique)*0.9:
            # Already-shared palettes need only geometric substitutions.
            normalized=quant[first]
        assigned=[]; substitutions=[]
        exact_cells=pattern_cells=0
        for source,q,tile,count in zip(unique,quant[first],normalized,counts):
            if bytes(q) in self.exact:
                best=self.exact[bytes(q)]; exact_cells+=int(count)
            else:
                candidates=self.patterns.get(pattern(source),[])
                if candidates:
                    distance=np.mean((self.colors[candidates]-rgb(tile))**2,axis=(1,2))
                    best=candidates[int(distance.argmin())]; pattern_cells+=int(count)
                else:
                    distance=np.mean((self.colors-rgb(tile))**2,axis=(1,2))
                    mismatch=np.mean(self.classes!=self.material[tile],axis=1)
                    best=int((distance+20000*mismatch).argmin())
                    substitutions.append(dict(tile=best,cells=int(count),changed_pixels=int(np.count_nonzero(tile!=self.tiles[best]))))
            assigned.append(best)
        tilemap=np.array(assigned,np.uint8)[inverse].reshape(128,128)
        rendered=rgb(self.tiles[tilemap]).reshape(128,128,8,8,3).transpose(0,2,1,3,4).reshape(1024,1024,3).astype(np.uint8)
        return tilemap,Image.fromarray(rendered),dict(exact_cells=exact_cells,pattern_cells=pattern_cells,
            substituted_cells=sum(s['cells'] for s in substitutions),substitutions=substitutions)
