"""M14 fixed-point reference model, trace and save-file interoperability.
Run from solo19 with python3 -B test/m14.py. A temporary host build only."""
import ctypes as c
import struct
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

Q = 65536
TOP = 2147483647
FLOOR = -2147483648
ROOT = Path(__file__).resolve().parents[1]/'guest'

def clamp(x):
    return max(FLOOR,min(x,TOP))

def step(x):
    out=[]
    for i,a in enumerate(x):
        n,k=divmod(i,64)
        base=n*64
        if k==10:
            f=(sum(x[base:base+10])//10-a)//4
        elif k==15:
            f=(sum(abs(y) for y in x[base:base+15])//15-a)//2
        else:
            j=k if k<10 else k-1 if k<16 else k-2
            f=(8+j//2)*x[i+1 if j%2==0 else i-1]//8
            if j%2==0:f=-f
        near=0
        if n>=32:near+=x[i-2048]-a
        if n<480:near+=x[i+2048]-a
        if n%32>0:near+=x[i-64]-a
        if n%32<31:near+=x[i+64]-a
        damping=Q//32+max(abs(a)-Q,0)//8
        out.append(clamp(a+(f+near//8-damping*a//Q)//16))
    return out

def fnv(xs):
    h=2166136261
    for x in xs:h=((h^(x&0xffffffff))*16777619)&0xffffffff
    return h

def vectors():
    x=[Q]+[0]*32767
    for i in range(1,33):
        x=step(x)
        if i in (1,32):yield fnv(x)
    x=[TOP,FLOOR]+[0]*32766
    x[32767]=-Q
    x[140]=-11
    x[32763]=17*Q
    for _ in range(8):x=step(x)
    yield fnv(x)

def model(guest):
    m=c.CDLL(str(guest))
    m.m11_delta.restype=c.c_int64
    m.m12_rate17.argtypes=[c.c_uint,c.c_uint64]
    m.m12_due17.argtypes=[c.c_uint64]
    def state():
        return [m.m11_read(i) for i in range(32768)]
    assert list(vectors())==[0xc6b9728b,0x60e657e0,0xa5cc47dc]
    assert m.m11_test()==1
    m.m11_init()
    x=[0]*32768
    for t in range(32):
        u=(61*t+511)%512;v=t%64
        offset=u*64+v
        z=(Q,-Q,TOP,FLOOR,37*Q,-43*Q,345,-1)[t%8]
        x[offset]=clamp(x[offset]+z)
        x=step(x)
        m.m11_event(u,v,z)
        assert state()==x,(t,x[:16])
        if t==16:
            m.m11_mark()
            mark=x.copy()
    assert all(m.m11_delta(i)==x[i]-mark[i] and m.m12_baseline17(i)==mark[i] for i in range(32768))
    assert m.m11_test() and m.m11_ticks()==32 and state()==x
    assert m.m11_read(32768)==0 and m.m11_history(129,0)==0
    assert not m.m11_advance(1025)
    print('PASS M14 independent 16x32 reference, all 64 channels, 1048576 fixed-point words, signed differences and isolated self-test')
    m.m11_init()
    history=[0]
    for t in range(8257):
        m.m11_event(511,63,((t%37)-18)*Q)
        history.append(m.m11_read(32767))
    assert all(m.m11_history(a,32767)==history[-1-a] for a in range(8192))
    assert m.m11_history(8192,32767)==0
    assert m.m11_ticks()==8257
    assert not m.m12_rewind17(8192) and m.m12_rewind17(8191)
    assert m.m11_ticks()==66 and m.m11_read(32767)==history[66]
    assert not m.m12_rewind17(1)
    for hz in (1,10,25,50,100):
        start=m.m11_ticks()
        now=2**32-55
        m.m12_rate17(hz,now)
        for i in range(101):m.m12_due17(now+i)
        assert m.m11_ticks()==start+hz
        assert m.m12_rewind17(hz) and not m.m12_hz17()
        assert m.m11_ticks()==start and m.m11_read(32767)==history[66]
        assert not m.m12_due17(now+1000)
    print('PASS 8192-point history wrap, five playback speeds, pause, rewind and branch')
    for release,rows,cols,channels in [(16,4,6,11),(17,8,8,16)]:
        count=rows*cols*channels
        old=[i*15-1000 for i in range(count)]
        magic=b'M11' if release==16 else b'M12'
        data=magic+bytes([1,rows*cols,channels,rows*cols-1,channels-1])+struct.pack(f'<I{count}i',349,*old)
        original=data+struct.pack('<I',fnv(data))
        assert m.m11_open16(original,len(original),None,2)
        assert m.m11_ticks()==349
        expected=[0]*32768
        for i,v in enumerate(old):
            n,k=divmod(i,channels)
            expected[((n//cols)*32+n%cols)*64+k]=v
        assert state()==expected
    print('PASS R16 and R17 grids migrate with exact register and tick preservation and zero extensions')
    words=[i*3-15 for i in range(8192)]
    data=b'M13'+bytes([1,16,32,255,31])+struct.pack('<I8192i',349,*words)+bytes([255,0,12,0])+bytes(60)
    data+=struct.pack('<I',fnv(data))
    assert m.m11_open16(data,len(data),None,2)
    assert all(m.m11_read((i//512)*2048+(i//32%16)*64+i%32)==v for i,v in enumerate(words))
    start=c.c_uint()
    assert m.m13_wire(0,c.byref(start),None)==3 and start.value==495
    assert m.m11_open16(original,len(original),None,2)
    print('PASS M13 binary and link migration into M14')
    m.m13_fork()
    assert m.m13_running()
    assert m.m13_set_wire(0,511,4)
    assert not m.m13_set_wire(-1,0,1) and not m.m13_set_wire(4,4,1) and not m.m13_set_wire(4,5,9)
    assert m.m11_advance(1)
    reference=step(expected)
    assert all(m.m13_peer(i)==reference[i] for i in range(32768))
    linked=reference.copy()
    for k in range(64):linked[32704+k]+=4*(expected[k]-expected[32704+k])//256
    assert state()==linked and linked!=reference
    assert m.m13_swap() and state()==reference and m.m13_swap() and state()==linked
    assert m.m11_advance(1) and m.m12_rewind17(1) and state()==linked and not m.m13_running()
    assert m.m13_wire(0,None,None)==4
    assert m.m13_set_wire(0,511,-2)
    assert m.m13_wire(0,None,None)==-2
    for i in range(1,128):assert m.m13_set_wire(i,511,1)
    assert not m.m13_set_wire(128,511,1)
    assert m.m13_set_wire(1,511,0)
    assert m.m13_set_wire(128,511,8)
    print('PASS directed coupling, independent lockstep control, swapping and rewind, update, removal and capacity')
    size=16+32768*4+128*6
    record=c.create_string_buffer(size)
    assert not m.m11_pack16(record,size-1,511,63)
    assert m.m11_pack16(record,size,511,63)
    assert record.raw[:8]==b'M14\x01\x20\x40\xff\xbf'
    assert record.raw[8:12+4*32768]==struct.pack('<I32768i',350,*linked)
    assert fnv(record.raw[:-4])==struct.unpack_from('<I',record.raw,size-4)[0]
    assert m.m11_advance(16)
    advanced=state()
    for i in [*range(12),*range(12,12+32768*4,4027),*range(size-68,size)]:
        v=record.raw[i]
        record[i]=v^1
        assert m.m11_open16(record,size,None,2)==0
        record[i]=v
    for loc,value in [(7,64), (size-772+1,2),(size-772+4,18),(size-772+5,1)]:
        forged=bytearray(record.raw[:-4])
        forged[loc]=value
        data=bytes(forged)+struct.pack('<I',fnv(forged))
        assert not m.m11_open16(data,size,None,2)
    assert state()==advanced
    assert m.m11_open16(record,size,None,1) and state()==advanced
    assert all(m.m11_delta(i)==advanced[i]-linked[i] for i in range(32768))
    assert m.m11_open16(record,size,None,2) and state()==linked
    assert m.m13_wire(0,None,None)==-2 and m.m13_wire(1,None,None)==8
    assert m.m11_advance(16) and state()==advanced
    m.m11_init()
    m.m13_fork()
    m.m11_event(9,5,Q)
    m.m13_fork()
    m.m11_event(9,5,Q)
    m.m13_fork()
    assert m.m14_peers()==3
    m.m11_advance(3)
    v=set()
    for i in range(1,4):
        assert m.m14_select(i)==i
        v.add(m.m13_peer(9*64+5))
    assert len(v)==3
    m.m11_init()
    m.m14_automate(32767,1,3,0)
    m.m12_rate17(100,0)
    m.m12_due17(8)
    assert m.m11_ticks()==3 and not m.m12_hz17()
    m.m11_init()
    m.m14_automate(32767,2,4,0)
    m.m12_rate17(10,0)
    for t in range(100):m.m12_due17(t)
    assert m.m11_ticks()==8 and not m.m12_hz17() and not m.m14_sequence()
    m.m14_automate(32767,0,0,1)
    m.m11_advance(100)
    assert m.m11_ticks()==9 and m.m14_trigger()
    assert m.m14_bytes()<9*131072
    print('PASS three distinct controls, sequenced pulses, magnitude break and compressed history')
    print('PASS M14 run and edge replay, corruption and format rejection, non-destructive comparison')


PANEL=r"""
#include "kernel.h"
#include "m11.h"
#include <string.h>
#include <assert.h>
#include <stdlib.h>
enum { MINT, PAPER, ICE, MUTE, PINK, AMBER };
void print(const char *s){}
void print_num(uint64_t value){}
int hex17(char c){return -1;}
volatile uint64_t timer_ticks;
static int lock;
int wm_locked(void){return lock;}
void dashboard(void){}
void gui_notify14(const char *s,int good){}
static int width,height;
static void check(int x,int y,int w,int h){
    assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=width&&y+h<=height);
}
void gui_text14(int x,int y,const char *s,unsigned fg,unsigned bg){check(x,y,strlen(s)*8,14);}
void text(int x,int y,const char *s,unsigned scale,unsigned fg){check(x,y,strlen(s)*6*scale,7*scale);}
void number(int x,int y,unsigned value,unsigned scale,unsigned fg){check(x,y,(value<10?1:2)*6*scale,7*scale);}
void rect(int x,int y,int w,int h,unsigned bg){check(x,y,w,h);}
void gui_button14(int x,int y,int w,int h,const char *s,unsigned fg,unsigned bg){check(x,y,w,h);}
int console_len14(const char *s){return strlen(s);}
static const char *draft;
int lite_find16(unsigned i,char *name,char *preview,unsigned cap){
    if(!draft||i)return 0;
    strcpy(name,draft);return 2;
}
#include "m11panel15.inc"
static void click(int x,int y){m11_panel15(66,193,892,476,x-66,y-193);}
int main(void){
    m11_init();
    click(541,464);click(867,590);
    assert(m11_node15==511&&m11_channel15==63);
    click(690,212);assert(setup18==2);click(756,651);
    assert(!setup18&&m14_watch()==32767&&m14_sequence()==4);
    m11_init();click(738,212);assert(view3d18);
    click(384,465);assert(m11_node15==511);
    click(683,212);assert(turn18==1);
    click(226,467);assert(m11_node15==31);
    click(738,212);assert(!view3d18);
    click(78,240);click(603,265);
    assert(!m11_node15&&!m11_channel15);
    click(811,212);assert(setup18);
    click(515,569);assert(dest18==511);
    click(168,651);assert(m13_running());
    click(750,254);assert(m13_wire(0,0,0)==4);
    click(407,651);assert(!setup18&&m11_compare15==2);
    click(440,654);
    assert(m11_read(32704)==1024&&m13_peer(32704)==0&&m11_value15(32704)==1024);
    click(811,212);click(544,651);assert(!m11_read(32704)&&m13_peer(32704)==1024);
    click(670,651);assert(!m13_running());
    click(908,201);assert(!setup18);
    m11_init();m11_event(511,63,6*M11_Q);
    struct m11_metrics metric;
    m11_measure(&metric);
    assert(metric.anomalies&&metric.first_anomaly==32767);
    click(594,212);assert(m11_node15==511&&m11_channel15==63);
    m11_init();m11_event(511,63,M11_Q);
    click(581,654);click(440,654);click(285,654);click(722,654);
    assert(m11_ticks()==18&&m11_compare15);
    click(140,621);assert(m12_hz17()==10);
    click(285,621);assert(m12_hz17()==25);
    m12_tick17(4);assert(m11_ticks()==19);
    click(140,621);assert(m12_hz17()==0);
    click(440,621);assert(m11_ticks()==18);
    click(581,621);assert(m11_ticks()==2);
    click(900,212);
    draft="m14/run1.bin.003";
    click(700,296);assert(ram_index("m14/run1.bin")<0);
    draft=0;
    for(int i=0;i<128;i++){
        if(i&&i%4==0)click(690,207);
        click(700,296+90*(i%4));
        assert(ram_index(m11_paths16[i])==i*17);
        m11_advance(1);
    }
    assert(m11_ticks()==130);
    for(int i=0;i<21;i++){
        click(690,207);
        click(700,296);
        assert(ram_index("m11/run1.bin")<0&&ram_index("m12/run1.bin")<0);
    }
    click(690,207);
    click(700,296);click(900,296);
    click(700,386);click(800,386);
    click(900,296);click(900,296);
    assert(m11_ticks()==130);
    draft="m14/live1.csv.001";
    click(790,207);click(790,207);
    assert(ram_index("m14/live1.csv")<0&&ram_index("m14/live2.csv")==2176);
    assert(ram_index("m14/live3.csv")>=2186);
    static char buf[1100000];
    int size=mc_blob_read("m14/live2.csv",(uint8_t*)buf,sizeof buf);
    assert(size>32768&&size<1100000);
    buf[size]=0;
    assert(!strncmp(buf,"tick,node,channel,raw_q16_16\n130,0,0,",36));
    int lines=0;
    for(char *p=buf;*p;p++)lines+=*p=='\n';
    assert(lines==32769&&strstr(buf,"130,511,63,"));
    m11_init();m11_node15=m11_channel15=0;
    click(900,296);click(800,296);
    assert(m11_ticks()==2&&!m11_runs16.open);
    click(900,212);click(800,386);
    struct m11_metrics m;
    m11_measure(&m);
    assert(m.mark_tick==130&&m.tick==2&&m.changed_words>0&&m11_compare15);
    click(900,212);click(900,477);
    ramfiles[36].data[100]^=1;
    click(800,477);
    assert(m11_ticks()==2&&m11_runs16.open);
    ramfiles[36].binary=0;
    click(700,477);click(800,477);
    assert(!ramfiles[36].binary&&m11_ticks()==2);
    click(907,207);
    m11_advance(1024);
    int widths[]={420,460,520,560,660,740,850,892,968};
    int heights[]={205,235,300,326,361,394,421,476};
    for(int i=0;i<9;i++)for(int j=0;j<8;j++){
        width=widths[i];height=heights[j];
        for(int study=0;study<4;study++){
            m11_runs16.open=0;setup18=study>=2?study-1:0;view3d18=study==1;
            m11_panel15(0,0,width,height,-1,-1);
        }
        setup18=0;
        for(int open=1;open<2;open++){
            m11_runs16.open=open;
            for(int page=0;page<53;page++){
                m11_runs16.page=page;
                m11_panel15(0,0,width,height,-1,-1);
            }
        }
    }
    return 0;
}
"""

def main():
    with TemporaryDirectory() as td:
        root=Path(td)
        (root/'runs.c').write_text(PANEL)
        args=['gcc','-Os','-fno-builtin','-Wall','-Werror','-I',str(ROOT),str(root/'runs.c'),
              str(ROOT/'m11.c'),str(ROOT/'ramfs.c'),str(ROOT/'blob.c')]
        run([*args,'-fPIC','-shared','-Wl,-Bsymbolic','-o',root/'guest.so'],check=True)
        model(root/'guest.so')
        run([*args,'-o',root/'panel'],check=True)
        run([root/'panel'],check=True)
        print('PASS M14 toolbar, 3D picking and rotation, link, A/B, anomaly focus, 128 chained slots, draft protection, restore, compare, CSV and panel bounds')

if __name__=='__main__':main()
