"""M12 fixed-point reference model, trace and save-file interoperability.
Run from solo17 with python3 -B test/m12.py. A temporary host build only."""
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
        n,k=divmod(i,16)
        base=n*16
        if k==10:
            f=(sum(x[base:base+10])//10-a)//4
        elif k==15:
            f=(sum(abs(y) for y in x[base:base+15])//15-a)//2
        else:
            j=k if k<10 else k-1
            f=(8+j//2)*x[i+1 if j%2==0 else i-1]//8
            if j%2==0:f=-f
        near=0
        if n>=8:near+=x[i-128]-a
        if n<56:near+=x[i+128]-a
        if n%8>0:near+=x[i-16]-a
        if n%8<7:near+=x[i+16]-a
        damping=Q//32+max(abs(a)-Q,0)//8
        out.append(clamp(a+(f+near//8-damping*a//Q)//16))
    return out

def fnv(xs):
    h=2166136261
    for x in xs:h=((h^(x&0xffffffff))*16777619)&0xffffffff
    return h

def vectors():
    x=[Q]+[0]*1023
    for i in range(1,33):
        x=step(x)
        if i in (1,32):yield fnv(x)
    x=[TOP,FLOOR]+[0]*1022
    x[1023]=-Q
    x[140]=-11
    x[1019]=17*Q
    for _ in range(8):x=step(x)
    yield fnv(x)

def model(guest):
    m=c.CDLL(str(guest))
    m.m11_delta.restype=c.c_int64
    m.m12_rate17.argtypes=[c.c_uint,c.c_uint64]
    m.m12_due17.argtypes=[c.c_uint64]
    def state():
        return [m.m11_read(i) for i in range(1024)]
    assert list(vectors())==[0xff661a8b,0x77cb5d20,0xbb6896a8]
    assert m.m11_test()==1
    m.m11_init()
    x=[0]*1024
    for t in range(128):
        u=(61*t+63)%64;v=t%16
        offset=u*16+v
        z=(Q,-Q,TOP,FLOOR,37*Q,-43*Q,345,-1)[t%8]
        x[offset]=clamp(x[offset]+z)
        x=step(x)
        m.m11_event(u,v,z)
        assert state()==x,(t,x[:16])
        if t==16:
            m.m11_mark()
            mark=x.copy()
    assert all(m.m11_delta(i)==x[i]-mark[i] and m.m12_baseline17(i)==mark[i] for i in range(1024))
    assert m.m11_test() and m.m11_ticks()==128 and state()==x
    assert m.m11_read(1024)==0 and m.m11_history(129,0)==0
    assert not m.m11_advance(1025)
    print('PASS M12 independent 8x8 reference, all 16 channels, 131072 fixed-point words, signed differences and isolated self-test')
    m.m11_init()
    history=[0]
    for t in range(1089):
        m.m11_event(63,15,((t%37)-18)*Q)
        history.append(m.m11_read(1023))
    assert all(m.m11_history(a,1023)==history[-1-a] for a in range(1024))
    assert m.m11_history(1024,1023)==0
    assert m.m11_ticks()==1089
    assert not m.m12_rewind17(1024) and m.m12_rewind17(1023)
    assert m.m11_ticks()==66 and m.m11_read(1023)==history[66]
    assert not m.m12_rewind17(1)
    for hz in (1,10,25,50,100):
        start=m.m11_ticks()
        now=2**32-55
        m.m12_rate17(hz,now)
        for i in range(101):m.m12_due17(now+i)
        assert m.m11_ticks()==start+hz
        assert m.m12_rewind17(hz) and not m.m12_hz17()
        assert m.m11_ticks()==start and m.m11_read(1023)==history[66]
        assert not m.m12_due17(now+1000)
    print('PASS 1024-point history wrap, five playback speeds, pause, rewind and branch')
    old=[i*15-1000 for i in range(264)]
    data=b'M11\x01\x18\x0b\x17\x0a'+struct.pack('<I264i',349,*old)
    old_record=data+struct.pack('<I',fnv(data))
    assert m.m11_open16(old_record,len(old_record),None,2)
    assert m.m11_ticks()==349
    expected=[0]*1024
    for i,v in enumerate(old):
        n,k=divmod(i,11)
        expected[((n//6)*8+n%6)*16+k]=v
    assert state()==expected
    record=c.create_string_buffer(4112)
    assert not m.m11_pack16(record,4111,63,15)
    assert m.m11_pack16(record,4112,63,15)
    assert record.raw[:8]==b'M12\x01\x40\x10\x3f\x0f'
    assert record.raw[8:-4]==struct.pack('<I1024i',349,*expected)
    assert fnv(record.raw[:-4])==struct.unpack_from('<I',record.raw,4108)[0]
    assert m.m11_advance(16)
    advanced=state()
    for i,v in enumerate(record.raw):
        record[i]=v^1
        assert m.m11_open16(record,4112,None,2)==0
        record[i]=v
    assert state()==advanced
    assert m.m11_open16(record,4112,None,1) and state()==advanced
    assert all(m.m11_delta(i)==advanced[i]-expected[i] for i in range(1024))
    assert m.m11_open16(record,4112,None,2) and state()==expected
    assert m.m11_advance(16) and state()==advanced
    print('PASS R16 migration with preserved grid, M12 slot replay, corruption rejection at every byte and non-destructive comparison')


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
    m11_init();m11_event(63,15,M11_Q);
    click(581,654);click(440,654);click(285,654);click(722,654);
    assert(m11_ticks()==18&&m11_compare15);
    click(140,621);assert(m12_hz17()==10);
    click(285,621);assert(m12_hz17()==25);
    m12_tick17(4);assert(m11_ticks()==19);
    click(140,621);assert(m12_hz17()==0);
    click(440,621);assert(m11_ticks()==18);
    click(581,621);assert(m11_ticks()==2);
    click(900,212);
    draft="m12/run1.bin";
    click(700,296);assert(ram_index(draft)<0);
    draft=0;
    for(int i=0;i<16;i++){
        if(i&&i%4==0)click(690,207);
        click(700,296+90*(i%4));
        assert(ram_index(m11_paths16[i])==i);
        m11_advance(1);
    }
    assert(m11_ticks()==18);
    click(690,207);
    click(700,296);assert(ram_index("m11/run1.bin")<0);
    click(690,207);
    click(700,296);click(900,296);
    click(700,386);click(800,386);
    click(900,296);click(900,296);
    assert(m11_ticks()==18);
    draft="m12/live1.csv.001";
    click(790,207);click(790,207);
    assert(ram_index("m12/live1.csv")<0&&ram_index("m12/live2.csv")==16);
    assert(ram_index("m12/live3.csv")>=18);
    char buf[32768];
    int size=mc_blob_read("m12/live2.csv",(uint8_t*)buf,sizeof buf);
    assert(size>8192&&size<32768);
    buf[size]=0;
    assert(!strncmp(buf,"tick,node,channel,raw_q16_16\n18,0,0,",36));
    int lines=0;
    for(char *p=buf;*p;p++)lines+=*p=='\n';
    assert(lines==1025&&strstr(buf,"18,63,15,"));
    m11_init();m11_node15=m11_channel15=0;
    click(900,296);click(800,296);
    assert(m11_ticks()==2&&!m11_runs16.open);
    click(900,212);click(800,386);
    struct m11_metrics m;
    m11_measure(&m);
    assert(m.mark_tick==18&&m.tick==2&&m.changed_words>0&&m11_compare15);
    click(900,212);click(900,477);
    ramfiles[2].data[100]^=1;
    click(800,477);
    assert(m11_ticks()==2&&m11_runs16.open);
    ramfiles[2].binary=0;
    click(700,477);click(800,477);
    assert(!ramfiles[2].binary&&m11_ticks()==2);
    click(907,207);
    m11_advance(1024);
    int widths[]={420,460,520,560,660,740,850,892,968};
    int heights[]={205,235,300,326,361,394,421,476};
    for(int i=0;i<9;i++)for(int j=0;j<8;j++){
        width=widths[i];height=heights[j];
        for(int open=0;open<2;open++){
            m11_runs16.open=open;
            for(int page=0;page<5;page++){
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
        print('PASS M12 toolbar, all 16 slots, draft protection, restore, compare, CSV and panel bounds')

if __name__=='__main__':main()
