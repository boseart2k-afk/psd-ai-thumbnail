import struct, sys
def packbits(row):
    out=bytearray(); i=0
    while i<len(row):
        n=min(128,len(row)-i); out.append(n-1); out+=row[i:i+n]; i+=n
    return bytes(out)
def make(path, W, H, mode, depth, comp, channels):
    bps=depth//8
    planes=[]
    for c in range(channels):
        rows=[]
        for y in range(H):
            r=bytearray()
            for x in range(W):
                v=(x*3+y*5+c*40)&255
                r+= bytes([v]) if bps==1 else bytes([v,7])
            rows.append(bytes(r))
        planes.append(rows)
    d=b'8BPS'+struct.pack('>H',1)+b'\0'*6+struct.pack('>HIIHH',channels,H,W,depth,mode)
    d+=struct.pack('>I',0)+struct.pack('>I',0)+struct.pack('>I',0)
    d+=struct.pack('>H',comp)
    if comp==0:
        for p in planes:
            for r in p: d+=r
    else:
        enc=[[packbits(r) for r in p] for p in planes]
        for p in enc:
            for r in p: d+=struct.pack('>H',len(r))
        for p in enc:
            for r in p: d+=r
    open(path,'wb').write(d)
make('rgb_raw.psd',640,480,3,8,0,3)
make('rgb_rle.psd',640,480,3,8,1,4)
make('rgb16_rle.psd',300,200,3,16,1,3)
make('gray_raw.psd',100,50,1,8,0,1)
make('cmyk_rle.psd',400,400,4,8,1,4)
make('big_rle.psd',4000,3000,3,8,1,3)
