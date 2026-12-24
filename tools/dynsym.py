# list exported / imported symbols of an NSO
import struct,sys,lz4.block
def load(p):
    b=open(p,'rb').read(); fl=struct.unpack_from('<I',b,12)[0]; img=bytearray()
    for i,o in enumerate((16,32,48)):
        off,addr,size=struct.unpack_from('<III',b,o); cs=struct.unpack_from('<I',b,96+i*4)[0]
        raw=lz4.block.decompress(b[off:off+cs],uncompressed_size=size) if fl>>i&1 else b[off:off+size]
        img[len(img):addr]=bytes(addr-len(img)); img+=raw
    return bytes(img),struct.unpack_from('<I',b,0x3c)[0]
def dyn(img):
    m=struct.unpack_from('<I',img,4)[0]; assert img[m:m+4]==b'MOD0'; d=m+struct.unpack_from('<i',img,m+4)[0]; D={}
    while True:
        t,v=struct.unpack_from('<QQ',img,d); d+=16
        if t==0:break
        D.setdefault(t,v)
    return D
def syms(img,D):
    st,sy=D[5],D[6]; n=(st-sy)//24 if st>sy else struct.unpack_from('<I',img,D[4]+4)[0]
    for i in range(n):
        nm,info,o,shn,val,sz=struct.unpack_from('<IBBHQQ',img,sy+24*i); e=img.index(b'\0',st+nm); yield img[st+nm:e].decode(),shn,val,sz
if __name__=='__main__':
    img,bss=load(sys.argv[1]); D=dyn(img); print('size',hex(len(img)),'bss',hex(bss),{hex(k):hex(v) for k,v in D.items()})
    if len(sys.argv)>2:
        import re
        for n,s,v,z in syms(img,D):
            if re.search(sys.argv[2],n): print('EXP' if s else 'imp',hex(v),n)
def exports(p): img, _ = load(p); return {n for n, s, v, z in syms(img, dyn(img)) if s}
def imports(p): img, _ = load(p); return {n for n, s, v, z in syms(img, dyn(img)) if not s and n}
