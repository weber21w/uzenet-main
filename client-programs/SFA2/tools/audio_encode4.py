"""MegaBomber continuous 4-bit encoder, adapted locally for SFA2."""
from audio_codec import adpcm4_fast16_transition
def align8(raw,pad=True):return raw+bytes([128])*((-len(raw))%8)
def encode4_continuous(raw):
    raw=align8(raw,True)
    delta=[[0]*16 for _ in range(16)];nxt=[[0]*16 for _ in range(16)]
    for st in range(16):
        for code in range(16):
            ns,d=adpcm4_fast16_transition(st,code);nxt[st][code]=ns;delta[st][code]=d
    accum=0x80;state=0;out=bytearray()
    for base in range(0,len(raw),2):
        packed=0
        for symbol in range(2):
            target=raw[base+symbol];best_code=0
            best_sample=(accum+delta[state][0])&0xff;best_error=abs(best_sample-target)
            for code in range(1,16):
                sample=(accum+delta[state][code])&0xff;err=abs(sample-target)
                if err<best_error:best_error=err;best_code=code;best_sample=sample
            accum=best_sample;state=nxt[state][best_code];packed|=best_code<<(symbol*4)
        out.append(packed)
    return bytes(out)

