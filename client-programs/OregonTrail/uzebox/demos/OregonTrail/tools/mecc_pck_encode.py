"""Smallest MECC PCK token stream for already ordered image bytes."""

def encode_pck(data):
    n=len(data);cost=[0]*(n+1);steps=[None]*n
    for i in range(n-1,-1,-1):
        choices=[(k+1+cost[i+k],k,bytes((k-1,))+data[i:i+k])
                 for k in range(1,min(64,n-i)+1)]
        for size,header in ((1,0x40),(2,0x80)):
            piece=data[i:i+size]
            for k in range(1,min(64,(n-i)//size)+1):
                if data[i+(k-1)*size:i+k*size]!=piece:break
                choices.append((1+size+cost[i+k*size],k*size,bytes((header+k-1,))+piece))
        length,consumed,packed=min(choices,key=lambda x:x[0])
        cost[i]=length;steps[i]=(consumed,packed)
    out=bytearray();i=0
    while i<n:
        consumed,packed=steps[i];out+=packed;i+=consumed
    return bytes(out)+b'\xc0'
