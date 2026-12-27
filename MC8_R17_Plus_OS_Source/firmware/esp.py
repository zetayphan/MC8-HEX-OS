"""Build a deterministic variable-size FAT12 EFI boot volume with the removable-media path."""
import struct
from pathlib import Path
import math
def volume(efi):
    # Retain 1.44 MiB for small builds. Grow in whole powers of two
    # while keeping the cluster count and both 9-sector FATs in range.
    if not 0<len(efi)<=4*1024*1024+128*1024:
        raise ValueError("EFI executable size outside the loader budget")
    spc=next(k for k in (1,2,4) if 33+2*k+math.ceil(len(efi)/512)<=2880*k)
    sectors=2880*spc
    disk=bytearray(sectors*512)
    struct.pack_into('<3s8sHBHBHHBHHHII3BI11s8s',disk,0,b'\xeb\x3c\x90',b'MC8R11  ',
        512,spc,1,2,224,sectors,0xf0,9,18,2,0,0,0,0,0x29,0x3348434d,b'MC8 EFI    ',b'FAT12   ')
    disk[510:512]=b'\x55\xaa'
    fat=bytearray(9*512)
    fat[:3]=b'\xf0\xff\xff'
    def link(n,value):
        off=n+n//2
        if n%2:fat[off]=(fat[off]&15)|((value&15)<<4);fat[off+1]=value>>4
        else:fat[off]=value&255;fat[off+1]=(fat[off+1]&240)|(value>>8)
    def entry(sector,slot,name,attr,first,size=0):
        offset=sector*512+32*slot
        disk[offset:offset+11]=name.ljust(11,b' ')
        disk[offset+11]=attr
        struct.pack_into('<HHI',disk,offset+24,((2026-1980)<<9)|(12<<5)|25,first,size)
    entry(19,0,b'MC8 EFI',8,0)
    entry(19,1,b'EFI',16,2)
    for sector,cl,parent,name,child in [(33,2,0,b'BOOT',3),(33+spc,3,2,b'BOOTX64 EFI',4)]:
        link(cl,4095)
        entry(sector,0,b'.',16,cl);entry(sector,1,b'..',16,parent)
        entry(sector,2,name,16 if child==3 else 32,child,len(efi) if child==4 else 0)
    count=math.ceil(len(efi)/(512*spc))
    first=33+2*spc
    assert first+count*spc<=sectors and count+4<=3072
    for i in range(count):link(4+i,5+i if i<count-1 else 4095)
    disk[512:5120]=disk[5120:9728]=fat
    disk[first*512:first*512+len(efi)]=efi
    return disk
if __name__=='__main__':
    Path('build/efi.img').write_bytes(volume(Path('build/BOOTX64.EFI').read_bytes()))
