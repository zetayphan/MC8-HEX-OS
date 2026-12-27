"""Validate the FAT12 superfloppy and its actual PE32+ payload."""
import struct

def check_esp(esp,efi,kernel):
    assert esp[510:512]==b'\x55\xaa'
    bps,spc,res,fats,entries,count,media,spf=struct.unpack_from('<HBHBHHBH',esp,11)
    assert (bps,res,fats,entries,media,spf)==(512,1,2,224,240,9)
    assert spc in (1,2,4) and count==2880*spc and len(esp)==count*bps
    assert esp[512:5120]==esp[5120:9728] and esp[512:515]==b'\xf0\xff\xff'
    fat=esp[512:5120]
    def link(cl):
        return (struct.unpack_from('<H',fat,cl*3//2)[0]>>(4*(cl%2)))&4095
    def offset(cl):
        return (33+(cl-2)*spc)*bps
    for sector,index,name,attr,num in [(19,1,b'EFI',16,2),(33,2,b'BOOT',16,3),(33+spc,2,b'BOOTX64 EFI',32,4)]:
        o=sector*bps+index*32
        assert esp[o:o+11].rstrip()==name and esp[o+11]==attr and struct.unpack_from('<H',esp,o+26)[0]==num
        if attr==16:
            assert link(num)==4095 and esp[offset(num)]==46
            assert esp[offset(num)+32:offset(num)+34]==b'..'
            assert struct.unpack_from('<H',esp,offset(num)+32+26)[0]==(0 if num==2 else 2)
    assert struct.unpack_from('<I',esp,o+28)[0]==len(efi)
    cl,step=4,spc*bps
    for pos in range(0,len(efi),step):
        assert offset(cl)+step<=len(esp)
        chunk=efi[pos:pos+step]
        assert esp[offset(cl):offset(cl)+step]==chunk.ljust(step,b'\0')
        nxt=link(cl)
        assert nxt==(cl+1 if pos+step<len(efi) else 4095)
        cl=nxt
    pe=struct.unpack_from('<I',efi,60)[0]
    assert efi[:2]==b'MZ' and efi[pe:pe+6]==b'PE\0\0\x64\x86'
    assert struct.unpack_from('<H',efi,pe+24)[0]==523 and struct.unpack_from('<H',efi,pe+92)[0]==10
    assert struct.unpack_from('<Q',efi,pe+24+24)[0]>=0x18000000
    assert struct.unpack_from('<I',efi,pe+24+112+40)[0]
    assert kernel in efi and 0<len(kernel)<=4194304
    return spc
