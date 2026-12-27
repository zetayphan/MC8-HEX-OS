"""Exercise the actual linked native GUI over the mapped ISO image.
Run with sh tests/linked.sh --plus17. No OS providers or host input."""
import ctypes as c
def run(fn,active,capture,click,symbols):
    U,I,S=c.c_uint,c.c_int,c.c_char_p
    mode=I.from_address(symbols['plus17'])
    tab=fn('system_tab15',U)
    ticks=fn('m11_ticks',U)
    offer=fn('vxi_offer17',U)
    index=fn('ram_index',I,S)
    key=fn('gui_key14',I,U,U,c.c_char)
    def send(scan,mods=0,ch=b'\0'):
        assert key(scan,mods,ch),(scan,mods,ch)
        fn('dashboard')()
        fn('display_flush')()
    def menu(k,by_click=False):
        if by_click:click(211,19)
        else:send(0x13,6,b'r')
        capture('plus17-menu')
        click(202+67+194*(k%3),227+88+52*(k//3))
    def area():
        x,y,w,h=active().geometry[:4]
        if active().kind==9:return x+10,y+36,w-20,h-75
        assert active().kind==7,active().kind
        return x+20,y+94,w-40,h-143
    def panel(x,y):
        l,t,w,h=area()
        click(l+(x if x>=0 else w+x),t+(y if y>=0 else h+y))
    def field(s):
        for ch in s:send(0x1e,0,bytes([ch]))
        send(0x1c)
    assert not mode.value
    send(0x42)
    assert tab()==7 and not mode.value
    capture('plus17-classic8')
    old=ticks()
    panel(55,-14)
    assert ticks()==old+1
    menu(2,True)
    assert mode.value and tab()==7 and ticks()==old+1
    capture('plus17-m14')
    menu(3)
    assert mode.value and tab()==6
    w=area()[2];old=ticks()
    panel(95,155+18+6)
    panel(w*7//10,57)
    assert ticks()==old
    panel(w*7//10,57)
    assert ticks()==old+17,(ticks(),old)
    panel(-268,15)
    field(b'wave')
    assert index(b'projects/wave/main.asm')>=0
    capture('plus17-workbench')
    panel(w*9//10,57)
    assert I.from_address(symbols['store_open18']).value
    panel(-330,15)
    capture('plus17-builder')
    panel(-72,-15)
    assert index(b'packages/converter-v1-1.mca')>=0
    panel(-72,-15)
    assert index(b'apps18/converter.app')>=0
    panel(-72,-15)
    assert U.from_address(symbols['launches19']).value
    capture('plus17-running')
    print('PASS classic Step, R17 badge, Ctrl+Alt+R, F7 breakpoint, continue, project, MCA2 build/install/launch')
    menu(7)
    assert active().kind==9 and offer()==102
    assert index(b'workbench/generated-1.asm')<0
    capture('plus17-vxi11')
    panel(68,65)
    assert tab()==6 and index(b'workbench/generated-1.asm')>=0 and not offer()
    menu(5)
    assert active().kind==9
    panel(area()[2]//2,-28)
    field(b'remember wave trial')
    assert offer()==103 and index(b'sys19/pins.bin')<0
    panel(60,65)
    assert not offer() and index(b'sys19/pins.bin')>=0
    menu(6);assert tab()==2
    capture('plus17-memory')
    menu(9);assert tab()==4
    capture('plus17-jobs')
    menu(8);assert tab()==9
    send(0x21,2,b'f')
    field(b'open')
    capture('plus17-log')
    panel(250,14)
    assert index(b'log-1.txt')>=0 and tab()==1
    menu(1);assert not mode.value
    send(0x41);assert tab()==6
    capture('plus17-classic7')
    print('PASS generated ASM and pin confirmations, RAM inspector, Jobs, filtered log export and return to R17')
    # Exercise the 4 MiB low-memory path. Ensure eviction preserves all
    # surviving samples and rewind can branch over a wrapped frame.
    m=fn('m11_measure',None,c.c_void_p)
    hist=fn('m11_history',I,U,U)
    event=fn('m11_event',None,U,U,I)
    read=fn('m11_read',I,U)
    metrics=(U*32)()
    states=[]
    for i in range(1200):
        states.append((read(0),read(32767)))
        event(i*97%512,i%64,179999999)
    m(metrics)
    samples=metrics[5]
    assert 2<samples<1200 and 0<fn('m14_bytes',U)()<=4*1024*1024
    for age in range(1,samples):
        assert (hist(age,0),hist(age,32767))==states[-age],age
    assert fn('m12_rewind17',I,U)(samples-1)
    assert (read(0),read(32767))==states[1-samples]
    for _ in range(3):fn('m13_fork')()
    assert fn('m14_peers',U)()==3
    assert fn('m13_set_wire',I,U,U,I)(511,0,3)
    fn('m14_automate',None,U,U,U,U)(32767,1,1,0)
    assert fn('m11_advance',I,U)(2)
    assert fn('m14_sequence',U)()==0
    print('PASS bounded M14 history, eviction, rewind, 4-way comparison, node 511 link and automated pulse')
    # A fully formed synthetic X7 generation. Seed only the checkpoint
    # cache, then use the native validation, comparison and copy actions.
    import struct
    data=c.create_string_buffer(20*1024*1024)
    reserve=fn('disk_pool17',c.c_uint64,c.c_void_p,c.c_uint64)(data,len(data))
    assert reserve>30000*3
    def record(path,payload,binary=1):
        return struct.pack('<64s8192sIII',path,payload,1,len(payload),binary)
    raw=bytearray(struct.pack('<IIII',0x4d433846,1,0,7|(3<<8))+
        record(b'projects/wave/main.asm',b'original version\n',0)+
        record(b'merge.bin',b'a'*8192)+record(b'merge.bin.001',b'b'*67))
    raw+=b'\0'*(-len(raw)%512)
    h=2166136261
    for byte in raw[:8]+raw[12:]:h=((h^byte)*16777619)&0xffffffff
    struct.pack_into('<I',raw,8,h)
    c.memmove(data,bytes(raw),len(raw))
    U.from_address(symbols['used17']).value=len(raw)
    fn('scan_points17')()
    assert fn('generation17',U,U)(0)==1
    menu(11);assert tab()==11
    panel(-175,63+(area()[3]-34-63-9-47)//6-2)
    capture('plus17-history')
    assert I.from_address(symbols['versionCount18']).value==2
    panel(-65,80)
    assert tab()==1 and index(b'recovered/0001-main.asm')>=0
    assert index(b'projects/wave/main.asm')>=0
    read_blob=fn('mc_blob_read',I,S,c.c_void_p,U)
    dest=c.create_string_buffer(10000)
    assert read_blob(b'recovered/0001-main.asm',dest,len(dest))==17
    assert dest.raw[:17]==b'original version\n'
    assert read_blob(b'projects/wave/main.asm',dest,len(dest))>17
    copy=fn('recover_file18',I,U,U,S,c.c_void_p)
    out=c.create_string_buffer(64)
    assert copy(0,1,b'merge.bin',out)==1
    assert read_blob(out.value,dest,len(dest))==8192+67
    assert dest.raw[:8192+67]==b'a'*8192+b'b'*67
    assert copy(0,2,b'merge.bin',out)==0
    data[512]=b'x'
    assert copy(0,1,b'merge.bin',out)==0
    print('PASS F12 X7 compare, non-destructive text and multi-part recovery, stale and damaged checkpoint rejection')
    # The classic and full panels use independent file formats and slots
    # while operating on the same live simulation.
    menu(1)
    send(0x42)
    for tag,size in [(b'm12/run1.bin',4112),(b'm14/run1.bin',131856)]:
        if tag.startswith(b'm14'):menu(2)
        assert tab()==7
        panel(-50,14)
        row=60+(area()[3]-114)//8-2
        panel(-255,row)
        assert fn('mc_blob_size',I,S)(tag)==size,tag
        panel(-160,14)
        panel(-50,14)
    assert index(b'm14/live1.csv')>=0
    print('PASS independent M12 / M14 saved runs and M14 CSV export')
    # A silent chip fits 8,192 states under the normal 64 MiB limit.
    memory=c.create_string_buffer(65*1024*1024)
    span=fn('trace_bind19',U,c.c_void_p,c.c_uint64)(memory,256*1024*1024)
    assert span<=len(memory)
    fn('m11_init')()
    for _ in range(9):assert fn('m11_advance',I,U)(1024)
    m(metrics)
    assert ticks()==9216 and metrics[5]==8192
    assert fn('m12_rewind17',I,U)(8191)
    assert ticks()==1025
    print('PASS 8,192-sample ring at capacity and maximum rewind')
