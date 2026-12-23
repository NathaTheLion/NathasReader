from pathlib import Path
import struct
def verify(d, expected_version=None):
 def align(n):return (n+63)&~63
 header,kind,ver,cert,ticket,tmd,meta,size=struct.unpack_from('<IHHIIIIQ',d)
 start=align(align(align(header)+cert)+ticket)
 if header!=0x2020 or not size or len(d)<align(start+tmd)+size:raise ValueError('CIA incompleta')
 sig=struct.unpack_from('>I',d,start)[0]
 base=start+{0x10004:0x140,0x10003:0x240,0x10005:0x80}[sig]
 tid=d[base+76:base+84].hex().upper()
 if tid!='000400000F7B1900':raise ValueError('Title ID inesperado '+tid)
 if expected_version is not None and struct.unpack_from('>H',d,base+0x9c)[0]!=expected_version:
  raise ValueError('CIA TMD version does not match release version')
 offset=align(start+tmd)
 if d[offset+256:offset+260]!=b'NCCH':raise ValueError('NCCH ausente')
 if d[offset+280:offset+288][::-1].hex().upper()!=tid:raise ValueError('ID NCCH diferente')
 # The unencrypted NCCH exheader begins at +0x200. Its SCI dependency
 # table starts at +0x40 and contains 48 little-endian module IDs.
 deps=struct.unpack_from('<48Q',d,offset+0x200+0x40)
 if 0x0004013020004102 not in deps:raise ValueError('CIA missing New 3DS MVD hardware decoder dependency')
 # ARM11 kernel capability descriptors start at exheader +0x370.
 # A 1111110 prefix identifies the kernel release version. >=2.44
 # (0x022c) is required for modern LINEAR addresses used by MVD.
 caps=struct.unpack_from('<28I',d,offset+0x200+0x370)
 releases=[cap & 0xFFFF for cap in caps if (cap & 0xFE000000)==0xFC000000]
 if len(releases)!=1 or releases[0]<0x022C:raise ValueError('CIA requires kernel release 2.44 or newer for MVD linear memory')
 print('CIA verificada. Title ID',tid)

def verify_smdh_title(data):
 # English title slot: 8-byte magic/version header, then 0x200 bytes
 # per language, with a 0x80-byte UTF-16LE short title first.
 if len(data)<0x288 or data[:4]!=b'SMDH':raise ValueError('SMDH missing or incomplete')
 title=data[0x208:0x288].decode('utf-16le').split('\0',1)[0]
 if title!="Lion's Den":raise ValueError('Unexpected HOME Menu title: '+title)
 print('SMDH verified:',title)

if __name__=='__main__':verify(Path('LionDen.cia').read_bytes())
