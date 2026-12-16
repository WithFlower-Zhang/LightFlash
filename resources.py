from pathlib import Path
from struct import pack, unpack_from

def record(t, n, body):
    return pack('<IIHHHHIHHII', len(body),32,65535,t,65535,n,0,0x30 if t else 0,0,0,0)+body+bytes(-len(body)%4)

ico = Path('light.ico').read_bytes()
res = record(0,0,b'')+record(24,1,Path('app.manifest').read_bytes())
group = ico[:6]
for i in range(unpack_from('<H',ico,4)[0]):
    off = 6+i*16
    size, pos = unpack_from('<II',ico,off+8)
    res += record(3,i+1,ico[pos:pos+size])
    group += ico[off:off+12]+pack('<H',i+1)
Path('app.res').write_bytes(res+record(14,2,group))
