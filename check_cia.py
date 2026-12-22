from pathlib import Path
import struct
def verify(d):
 def align(n):return (n+63)&~63
 header,kind,ver,cert,ticket,tmd,meta,size=struct.unpack_from('<IHHIIIIQ',d)
 start=align(align(align(header)+cert)+ticket)
 if header!=0x2020 or not size or len(d)<align(start+tmd)+size:raise ValueError('CIA incompleta')
 sig=struct.unpack_from('>I',d,start)[0]
 base=start+{0x10004:0x140,0x10003:0x240,0x10005:0x80}[sig]
 tid=d[base+76:base+84].hex().upper()
 if tid!='000400000F7B1900':raise ValueError('Title ID inesperado '+tid)
 offset=align(start+tmd)
 if d[offset+256:offset+260]!=b'NCCH':raise ValueError('NCCH ausente')
 if d[offset+280:offset+288][::-1].hex().upper()!=tid:raise ValueError('ID NCCH diferente')
 print('CIA verificada. Title ID',tid)
if __name__=='__main__':verify(Path('NathasReader.cia').read_bytes())
