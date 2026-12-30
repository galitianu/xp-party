"""Walk the PE resource tree and compare the manifest with the source."""
import struct,sys
d=open(sys.argv[1],'rb').read(); want=open(sys.argv[2],'rb').read()
pe=struct.unpack_from('<I',d,60)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; o=pe+24+struct.unpack_from('<H',d,pe+20)[0]
rv=struct.unpack_from('<I',d,pe+24+96+16)[0]
secs=[struct.unpack_from('<IIII',d,o+i*40+8) for i in range(n)]
off=lambda r: next(r-v+p for s,v,z,p in secs if v<=r<v+max(s,z))
b=off(rv); path=[]; at=0
while True:
    a,c=struct.unpack_from('<HH',d,b+at+12); assert a+c==1,(a,c)
    i,q=struct.unpack_from('<II',d,b+at+16); path.append(i)
    if not q>>31: break
    at=q&0x7fffffff
r,s=struct.unpack_from('<II',d,b+q); got=d[off(r):off(r)+s]
ok=path[:2]==[24,1] and got==want; print(sys.argv[1],path,s,'manifest ok' if ok else 'MANIFEST WRONG'); sys.exit(not ok)
