#!/usr/bin/env python3
"""Linux x86-64 test of the *linked* app routines from the built ISO.

Uses the matching ELF symbol map and a memory-backed screen. This test
starts after firmware. The --protected option mirrors the kernel page
tables in a host process. No real CPU mode switch, device I/O,
guest interrupts or firmware boot is performed. Use only with a local build.
"""
import ctypes as c, sys, subprocess, platform, time
from pathlib import Path
from argparse import ArgumentParser
assert __debug__ and sys.platform=='linux' and platform.machine()=='x86_64'
build=Path(__file__).resolve().parents[1]/'build'
parser=ArgumentParser(description=__doc__)
parser.add_argument('--seconds',type=int,default=0)
parser.add_argument('--protected',action='store_true')
parser.add_argument('--memory-test',action='store_true')
parser.add_argument('--desktop12',action='store_true')
parser.add_argument('--browser13',action='store_true')
parser.add_argument('--audio14',action='store_true')
parser.add_argument('--desktop14',action='store_true')
parser.add_argument('--quick16',action='store_true')
parser.add_argument('--center15',action='store_true')
parser.add_argument('--console14',action='store_true')
parser.add_argument('--plus17',action='store_true')
parser.add_argument('--capture',type=Path)
opt=parser.parse_args()
if opt.plus17 or opt.quick16 or opt.center15 or opt.desktop14 or opt.memory_test or opt.desktop12 or opt.browser13 or opt.audio14:opt.protected=True
symbols = {t[2]: int(t[0],16) for row in subprocess.check_output(
    ['nm', str(build/'kernel.elf')],text=True).splitlines() if len(t:=row.split()) == 3}
iso=(build/'MC8_HEX_OS.iso').read_bytes()
k=(build/'offline.bin').read_bytes()
data=iso[25*2048:25*2048+len(k)]
assert data==k and 0<len(k)<=0x400000
assert symbols['offline_entry']==0x200000 and symbols['__bss_end']<=0x18000000
lib=c.CDLL(None,use_errno=True)
lib.mmap.restype=c.c_void_p
def region(addr,n):
    # Fail if an existing mapping overlaps either requested address.
    p=lib.mmap(c.c_void_p(addr),n,3,0x100022,-1,0)
    if p!=addr:raise OSError(c.get_errno(),'Need unused low addresses for the kernel test')
region(0x200000,0x600000)
region(0x800000,0x17800000)
# The default test relies on the host for lazy backing. In protected mode
# the fixture follows guest page tables and dispatches the guest fault handler.
if not opt.protected:region(0x60000000,0x20000000)
c.memmove(0x200000,data,len(k))
assert lib.mprotect(0x200000,symbols['__ro_start']-0x200000,5)==0
assert lib.mprotect(symbols['__ro_start'],symbols['__ro_end']-symbols['__ro_start'],1)==0

if opt.protected:
    fixture=build/('private_plus17.so' if opt.plus17 else 'private_quick16.so' if opt.quick16 else 'private_center15.so' if opt.center15 else 'private_desktop14.so' if opt.desktop14 else 'private_audio14.so' if opt.audio14 else 'private_pressure.so' if opt.memory_test else 'private_desktop.so' if opt.desktop12 else 'private_browser.so' if opt.browser13 else 'private_linked.so')
    subprocess.run(['gcc','-O2','-fPIC','-shared',str(Path(__file__).with_name('private_linked.c')),'-o',str(fixture)],check=True)
    private=c.CDLL(str(fixture))
    private.mount11(*[c.c_uint64(symbols[n]) for n in ['create_tables','app11_start','trap_handle','__ro_start','__ro_end','__bss_end','nx_mask']])
U,I,V=c.c_uint,c.c_int,c.c_void_p
class Mode(c.Structure):
    _fields_=[('magic',U),('count',U),('address',c.c_uint64),('width',U),('height',U),
              ('pitch',U),('bits',U),('size',c.c_ubyte*3),('shift',c.c_ubyte*3),
              ('memory',c.c_uint64*384)]
class Editor(c.Structure):
    _fields_=[('input',c.c_char*1025),('used',U),('cursor',U),('overflow',U)]
class Row(c.Structure):
    _fields_=[('s',c.c_char*128),('colors',c.c_ubyte*128),('used',c.c_ubyte)]
class Window(c.Structure):
    _fields_=[('geometry',I*8),('visible',I),('used',I),('maximized',I),('kind',U),
        ('edit',Editor),('line',U),('count',U),('scroll',U),('plot',U),('rows',Row*128)]
def fn(key,result=None,*params):
    addr=symbols[key]
    assert 0x200000<=addr<symbols['__ro_start']
    return c.CFUNCTYPE(result,*params)(addr)
if opt.memory_test:
    import memory11
    memory11.run(symbols,fn,private)
def capture(s):
    if opt.capture:
        opt.capture.mkdir(exist_ok=True,parents=True)
        (opt.capture/(s+'.bgra')).write_bytes(screen.raw[:1024*768*4])
screen=c.create_string_buffer(1024*768*4)
mode=Mode(0,0,0,1024,768,4096,32,(8,8,8),(16,8,0))
fn('video_attach',None,V,V,V)(c.byref(mode),screen,None)
m12trace=c.create_string_buffer(5*1024*1024)
assert fn('trace_bind19',U,V,U)(m12trace,len(m12trace))<=len(m12trace)
fn('m11_init')()
fn('m11_event',None,U,U,I)(0,0,65536)
fn('boot_banner')()
fn('welcome')()
if opt.memory_test:
    fn('app11_command',None,c.c_char_p)(b'trim')
    assert fn('mc8_memory_check',I)() and U.from_address(symbols['pages']).value<4096
    print('PASS trim reclaimed unused pages after pressure and desktop initialization')
    memory11.quarantine(symbols,fn,private)
    sys.exit(0)
focus=fn('wm_focused',U)
send=fn('command')
screen_windows=(Window*40).from_address(symbols['win'])
def active():
    return screen_windows[focus()-1]
def log():
    w=active()
    return '\n'.join(w.rows[(w.line-i)%128].s[:w.rows[(w.line-i)%128].used].decode('ascii')
                     for i in reversed(range(min(w.count,12))))
def cmd(line,expected=''):
    assert 0<len(line)<=1024
    a=active()
    assert a.visible and a.used and a.edit.used==0
    a.edit.input=line.encode()
    a.edit.cursor=a.edit.used=len(line)
    send()
    if expected:assert expected in log(),(line,expected,log())
    assert active().edit.used==0
def click(x,y):
    ptr=fn('wm_pointer',None,I,I,U)
    ptr(x,y,1);ptr(x,y,0)
    fn('display_flush')()
def view(name):
    assert active().kind=={'lite':16,'studio':11,'terminal':12,'lab':13,'nexus':14,'omni':15}[name]
    capture(name)
if opt.plus17:
    import plus17
    plus17.run(fn,active,capture,click,symbols)
    sys.exit(0)
if opt.quick16:
    import quick16
    quick16.run(fn,log,active,focus,capture,click,symbols)
    sys.exit(0)
if opt.center15:
    import center15
    center15.run(fn,log,active,focus,capture,click,symbols)
    sys.exit(0)
if opt.desktop14:
    import desktop14
    desktop14.run(fn,log,active,focus,capture,click,symbols)
    sys.exit(0)
if opt.console14:
    import console14
    console14.run(cmd,fn,log,active,focus,capture,click,screen)
    sys.exit(0)
if opt.audio14:
    import audio14_kernel
    audio14_kernel.run(cmd,fn,log,active,capture,click,symbols,region)
    sys.exit(0)
if opt.browser13:
    import browser13
    browser13.run(cmd,fn,log,active,capture,click)
    sys.exit(0)
if opt.desktop12:
    import desktop12
    desktop12.run(cmd,fn,log,active,focus,capture,private,opt.capture)
    sys.exit(0)
assert focus()==1
view('lite')
cmd('calc 7*(3+2)','35')
cmd('note Boot check','notes.txt')
cmd('notes','Boot check')
cmd('paint')
cmd('pen 3')
cmd('dot 5 6')
cmd('picture boot.art','Picture saved')
cmd('blank')
cmd('viewpic boot.art','Picture loaded')
cmd('q r h0 c01','50.00%')
cmd('exchange quantum','Samples 8')
cmd('csv q.csv','CSV in RAM')
cmd('cat q.csv','0,0.5')
cmd('exchange studio','Samples 64')
cmd('home')
# Click the actual second tab on the menu.
click(162,55)
assert focus()==2
cmd('win max')
cmd('dim 32')
cmd('set 7 aabbcc')
get=fn('lattice_cell',U,U,U)
assert get(0,7)==0xaabbcc
cmd('send lab')
assert get(2,7)==0xaabbcc
cmd('step')
view('studio')
cmd('suite lab')
cmd('send terminal')
assert get(1,7)==0xaabbcc
cmd('trace 7')
view('lab')
cmd('suite terminal')
cmd('batch xor FF 0 16')
assert get(1,7)==0xaabb33
cmd('undo')
assert get(1,7)==0xaabbcc
view('terminal')
cmd('suite nexus')
cmd('run','Average: 5.5')
cmd('print(12 * 8);','96')
view('nexus')
cmd('suite omniverse')
cmd('pause')
cmd('step')
assert 'Paused  Tick 1' in log(),log()
view('omni')
cmd('suite lite exchange world','Samples 64')
cmd('graph','64 plotted')
cmd('run','Average: 5.5')
cmd('suite lite')
print('PASS ISO payload at linked virtual addresses. Six app views and native commands,')
print('     mouse launch, Lite files and circuit, 32^3 lattice handoff, edits, Nexus VM.')
tick=c.c_uint64.from_address(symbols['timer_ticks'])
pump=fn('native_tick',None,c.c_uint64)
# R6: verify workflows against the final ISO, including files consumed by
# independent host decoders. The host only observes the guest's RAM buffers.
import io, zipfile
class File(c.Structure):
    _fields_=[('name',c.c_char*64),('data',c.c_ubyte*8192),('used',U),('length',U),('binary',U)]
fs=(File*4096).from_address(symbols['ramfiles'])
def file(name):
    return next(r for r in fs if r.used and r.name==name.encode())
def contents(name):
    f=file(name)
    return bytes(f.data[:f.length])
cmd("edit report.md","Editor open")
cmd("doc add First text","Updated in RAM")
cmd("doc insert 1 Project 6")
cmd("doc set 2 Second entry")
cmd("doc find second","Line 2")
cmd("doc save","Updated in RAM")
assert contents("report.md")==b'Project 6\nSecond entry\n'
cmd("copy report.md note.md")
cmd("trash note.md")
cmd("recover note.md")
cmd("move note.md saved.md")
assert contents("report.md")==contents("saved.md")
cmd('write report.md replaced')
cmd('doc save','Source changed')
cmd('doc save report2.md','Updated in RAM')
assert contents('report.md')==b'replaced' and contents('report2.md')==contents('saved.md')
cmd('cal 2028 2')
cmd('event 29 Leap day','Leap day')
cmd('agenda 29','Leap day')
cmd('assistant find Leap','agenda/20280229')
cmd('paint')
cmd('line 1 2 50 3')
cmd('circle 24 12 8')
cmd('png img.png','Picture saved')
cmd("wallpaper","applied")
cmd("preset save sunny","saved")
cmd("wallpaper off")
cmd("preset load sunny","loaded")
cmd("focus 1","started")
cmd("focus","60 seconds")
cmd("focus stop")
cmd('zip demo.zip report2.md img.png','ZIP created')
with zipfile.ZipFile(io.BytesIO(contents("demo.zip"))) as z:
    assert z.testzip() is None and z.namelist()==['report2.md','img.png']
    for name in z.namelist():assert z.read(name)==contents(name)
cmd('unzip demo.zip restored','ZIP extracted')
assert contents("restored/img.png")==contents("img.png") and file("restored/img.png").binary
assert contents("restored/report2.md")==contents("saved.md") and not file("restored/report2.md").binary
cmd('unzip demo.zip restored','Check archive')
file('demo.zip').data[42]^=1
cmd('unzip demo.zip broken','Check archive')
assert not any(f.used and f.name.startswith(b'broken/') for f in fs)
cmd('q ghz 8')
cmd('exchange quantum','Samples 256')
cmd('research pin','pinned')
cmd('research compare','Mean change')
cmd('research report readings.html','Updated')
assert b'255\t0.5' in contents('readings.html')
cmd('plot x^2','401/401')
cmd('slope 2','slope')
cmd('plotcsv func.csv','Saved 401')
assert contents('func.csv').count(b'\n')==402
capture('plot')
cmd('suite terminal')
cmd('alias peek = memory inspect 0 16','Saved')
cmd('peek | head 2 | count')
# The live input strip is outside history. Check the full committed pair.
assert log().endswith('mc8> peek | head 2 | count\n2\n'),log()
cmd('editor open v8_channels.hex','loaded')
cmd('editor break 3')
cmd('editor run','Breakpoint')
cmd('editor run','End of program')
cmd("workspace export session.htw","Workspace exported")
cmd("workspace import session.htw","Workspace imported")
cmd('suite nexus')
cmd('background print(27*7);')
tick=c.c_uint64.from_address(symbols['timer_ticks'])
pump=fn('native_tick',None,c.c_uint64)
cmd('suite lite')
for j in range(10):
    tick.value+=10
    pump(tick.value)
cmd('suite nexus result 1','189')
cmd('suite lite')
saved=tuple(active().geometry[:4])
cmd('win desk 2','Desktop 2')
cmd('win right')
assert active().geometry[0]>500
cmd('win desk 1','Desktop 1')
assert saved==tuple(active().geometry[:4])
cmd('cal 2026 12')
fn("wm_recall",None,I)(1)
assert active().edit.input==b'cal 2026 12'
fn("wm_recall",None,I)(-1)
assert not active().edit.used
active().edit.input=b'suite om'
active().edit.used=8
fn('wm_complete')()
assert active().edit.input==b'suite omniverse'
send()
cmd('suite lite')
print('PASS linked editor conflict recovery, calendar, text/binary ZIP integrity, Paint PNG,')
print('     256-state Exchange, graph CSV, Terminal pipes and block breakpoints, background')
print('     Nexus work across windows, desktop layouts, input history and completion.')
# Native R7 operations executed at the exact addresses in the optical image.
def blob_data(name):
    data=contents(name)
    part=1
    while data and len(data)%8192==0 and part<1000:
        try:sub=contents(name+f'.{part:03}')
        except StopIteration:break
        data+=sub
        part+=1
    return data
def write_blob(name,data):
    source=c.create_string_buffer(data)
    assert fn('mc_blob_write',I,c.c_char_p,V,U)(name.encode(),source,len(data))==len(data)
cmd("launcher")
capture("apps")
cmd("hex sample","Try hex step")
cmd("hex step","radius = 12")
cmd("hex to 4","HEX statements 3")
cmd("hex back","HEX statements 2")
cmd("hex run","75.3982236")
cmd("doc add print('well;done' + ' # ok')")
cmd("doc add print(2**3**2 + sqrt(49) + -9//4)")
cmd("doc add print(log(8, 2) + round(3.5))")
cmd("hex run","HEX statements 7")
assert 'well;done # ok' in log() and '516' in log()
cmd("doc add print(1/0)")
cmd("hex run","HEX error on line 9")
cmd("doc undo")
cmd("doc save sample.hex")
cmd("doc close")
cmd("orbit collision","Bodies 2")
cmd("orbit step 300","Bodies 1")
cmd("orbit stats","Mass 72")
cmd("orbit cluster","Bodies 39")
cmd("orbit step 12","Steps 12")
cmd("orbit save cluster.json","Orbit exported")
import json
snap=json.loads(blob_data("cluster.json"))
assert len(snap["bodies"])==39 and snap["steps"]==12
cmd("orbit binary","Bodies 7")
cmd("orbit load cluster.json","Orbit loaded")
cmd("orbit stats","Bodies 39")
cmd("orbit load report2.md","Invalid orbit snapshot")
cmd("orbit stats","Bodies 39")
capture("gravity")
print("PASS Lite HEX expressions, sample program, step, back, cursor, gravity, merge and snapshots")
cmd("system")
cmd("monitor")
cmd("taskmgr")
cmd("calculator")
box=active().geometry
height=box[3]*53//100
width=box[2]-20
for col,row in [(1,2),(3,3),(2,2),(2,3)]:
    click(box[0]+10+(2*col+1)*width//8,box[1]+36+33+(2*row+1)*(height-33)//8)
cmd("calc history","2+3 = 5")
cmd("q ghz 8")
cmd("exchange quantum")
cmd("share entangled","Added to inbox")
cmd("inbox entang","entangled")
cmd("receive entangled","Loaded sample")
cmd("workflow bell bell.json","Report saved")
cmd("workflow five five.json","Report saved")
import json
assert json.loads(contents('bell.json'))['means']['quantum']==0.25
assert len(json.loads(contents('five.json'))['means'])==5
cmd("lock")
locked=fn("wm_locked",I)
pin=fn("wm_pin_key",None,U)
assert locked()
for digits in [b"4123\n",b"4123\n",b"9999\n"]:
    for key in digits:pin(key)
assert locked()
for key in b"4123\n":pin(key)
assert not locked()
cmd("profile new work","Active file workspace  work")
assert not any(f.used and f.name==b'five.json' for f in fs)
cmd("note data for transfer","Added")
cmd("note Priority","Added")
cmd("notes pin 2","Updated")
cmd("notes find prior","1  Priority")
cmd("notes export diary.txt","Updated")
cmd("clip copy diary.txt","Text copied")
cmd("clip save duplicate.txt","Updated")
assert contents("duplicate.txt")==b"Priority\ndata for transfer\n"
cmd("favorite gravity","Updated")
cmd("favorites","Gravity")
cmd("launcher Grav","Gravity")
cmd("unfavorite gravity","Updated")
cmd("favorites","No matches")
cmd("backup profile.zip","Lite ZIP backup")
with zipfile.ZipFile(io.BytesIO(blob_data("profile.zip"))) as archive:
    assert archive.testzip() is None
    assert json.loads(archive.read("HEX-Lite-10.json"))=={"format":1}
    assert archive.read("files/notes.txt")==b"Priority\ndata for transfer\n"
cmd("profile use main","Active file workspace  main")
assert contents('report2.md')==b'Project 6\nSecond entry\n'
def external_archive(file):
    tmp=io.BytesIO()
    with zipfile.ZipFile(tmp,'w',compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr("HEX-Lite-10.json",'{"format":1}')
        z.writestr(file,b'print(5);')
        z.writestr("state/theme.json","{}")
    return tmp.getvalue()
write_blob("legacy.zip",external_archive("files/Projects/Orbit.hex"))
cmd("restore legacy.zip orbit","Active file workspace  orbit")
assert contents('projects/orbit.hex')==b'print(5);'
assert contents('.state/theme.json')==b'{}'
write_blob('key.zip',external_archive("files/.hx12.key"))
cmd('restore key.zip denied','Switch cancelled')
write_blob('bad.zip',external_archive("files/../bad"))
cmd('restore bad.zip denied','Switch cancelled')
cmd('profile use main','Active file workspace  main')
assert contents('report2.md')==b'Project 6\nSecond entry\n'
cmd("suite studio desk")
capture("studio7")
cmd('suite lab desk')
capture("lab7")
cmd("suite terminal panel editor")
capture("terminal7")
cmd("suite terminal panel cube")
cmd("suite lite")
print('PASS R7 application grid, clickable calculator, PIN screen, inbox and two research workflows,')
print('     profile switching, Lite ZIP export and import, compressed files and rollback.')
# R8 view routing, native storage and PIN verifier tests against the linked binary
def current_view():
    return fn('lite_mode',U)()
def enter_pin(digits):
    for key in (digits+'\n').encode():pin(key)
    spin=fn('wm_pin_tick',I)
    for j in range(2400):
        if not spin():return
    raise AssertionError('PIN computation did not finish')
cmd('profile pin')
assert locked()
enter_pin('7824')
enter_pin('7824')
assert not locked()
import hashlib
proof=contents('profiles/pin-main')
assert proof[16:]==hashlib.pbkdf2_hmac("sha256",b"7824",proof[:16],600000)
cmd('lock')
enter_pin('8841')
assert locked()
enter_pin('7824')
assert not locked()
cmd('profile use work','Active file workspace  work')
cmd('profile use main')
assert locked()
enter_pin('7824')
assert not locked() and contents('profiles/current')==b'main'
cmd('profile unpin')
enter_pin('7824')
assert not locked()
assert not any(f.used and f.name==b'profiles/pin-main' for f in fs)
print('PASS persistent PIN, PBKDF2 reference, lock, bad entry, protected profile switch and removal')
cmd('launcher')
main=focus()
cmd('open calculator')
calc=focus()
assert main!=calc and current_view()==12
cmd('open calendar')
cal=focus()
assert cal not in (main,calc) and current_view()==2
cmd('win focus '+str(calc))
assert current_view()==12
cmd('win focus '+str(main))
assert current_view()==9
cmd('win focus '+str(cal))
cmd('win right')
cmd('win focus '+str(calc))
cmd('win left')
cmd('win focus '+str(cal))
assert current_view()==2
capture('paired')
cmd('edit session.txt')
cmd('doc add pending changes')
cmd('session on','Session captured')
assert blob_data('desktop.session').startswith(b'MC8DS8-')
cmd('session restore','Save pending drafts')
cmd('doc undo')
cmd('doc close')
cmd('win close '+str(calc))
cmd('session restore','Session restored')
assert current_view()==7
cmd('doc show','pending changes')
cmd('doc save')
assert contents('session.txt')==b'pending changes\n'
cmd('session off')
f=file('desktop.session')
f.data[10]^=1
cmd('session restore','Restore cancelled')
assert contents('session.txt')==b'pending changes\n'
f.data[10]^=1
cmd('suite lite')
cmd('win desktop')
cmd('launcher')
capture('desktop9')
print('PASS separate tool windows, focus, snapping, draft and layout restoration, damaged state rejection')
cmd('profile new check8','Active file workspace  check8')
orig={"preferences":{"theme":"iris"},"notes":[{"title":"Orbit","content":"Test Δ 🚀","time":1781234567890,"pinned":True}],
      "events":[{"date":"2028-02-29","time":"09:30","text":"Station"}],
      "bookmarks":[{"name":"Demo","href":"https://example.org"}],"favourites":["paint","notes"]}
write_blob(".state/desktop10.json",json.dumps(orig).encode())
cmd('personal import','Transfer complete')
assert contents('memos/p0001.txt')=='Orbit\nTest Δ 🚀'.encode()
assert contents('agenda/20280229')==b'09:30 Station\n'
cmd('personal import','Transfer cancelled')
cmd('personal export recovered.json','Transfer complete')
recovered=json.loads(blob_data('recovered.json'))
for k in orig:assert orig[k]==recovered[k],(k,orig[k],recovered[k])
cmd('note R17 project created')
cmd('personal backup transfer.zip','Transfer complete')
if opt.capture:(opt.capture/'transfer.zip').write_bytes(blob_data('transfer.zip'))
with zipfile.ZipFile(io.BytesIO(blob_data('transfer.zip'))) as profile:
    assert profile.testzip() is None
    data=json.loads(profile.read('state/desktop10.json'))
    assert data['notes'][0]==orig['notes'][0] and data['notes'][1]['content']=='R17 project created\n'
    assert data['events']==orig['events']
cmd('layout export layout.json','Transfer complete')
old=json.loads(blob_data('layout.json'))
assert old['format']=='hex-layout-10' and 2<=len(old['windows'])<=40
example={"format":"hex-layout-10","windows":[{"app":"calendar","rect":[10,91,490,615],"desk":0,"mode":"","min":False},{"app":"calculator","rect":[511,91,500,615],"desk":0,"mode":"","min":False}]}
write_blob("example.json",json.dumps(example).encode())
cmd('layout import example.json','Transfer complete')
assert current_view()==12
cmd('win focus 1')
assert current_view()==2
cmd('cal 2028 2')
cmd('win focus 2')
cmd('calc 7*(2026+8)','14238')
capture('paired8')
cmd('layout export exported.json','Transfer complete')
exported=json.loads(blob_data("exported.json"))
assert [w["app"] for w in exported['windows']]==['calendar','calculator']
if opt.capture:
    (opt.capture/'layout.json').write_text(json.dumps(exported))
    (opt.capture/'personal.json').write_text(json.dumps(recovered))
cmd('template','Created')
# This test process has no CMOS port fixture. The RTC is covered in lite_shell.c and startup.c.
cmd('doc set 5 pwd')
cmd('doc script docs/report.txt','Completed 6')
assert b'75.398' in blob_data('docs/report.txt')
cmd('doc undo')
cmd('paint hd')
cmd('brush 8')
cmd('color #0bad7e')
cmd('line 30 50 900 490')
cmd('ellipse 30 50 900 490')
cmd('undo')
cmd('redo')
cmd('png scene.png')
assert blob_data('scene.png')[16:24]==bytes.fromhex('000003c00000021c')
cmd('preview scene.png')
cmd('wallphoto scene.png')
cmd('editphoto')
cmd('session save','Session captured')
assert blob_data('desktop.session').startswith(b'MC8DS9-')
cmd('wallphoto off')
cmd('blank')
cmd('session restore','Session restored')
cmd('png second.png','RGB PNG saved')
assert blob_data('scene.png')==blob_data('second.png')
cmd('blank')
cmd('png plain.png')
damaged=file('desktop.session')
damaged.data[20]^=1
cmd('session restore','Restore cancelled')
damaged.data[20]^=1
cmd('png untouched.png')
assert blob_data('plain.png')==blob_data('untouched.png')!=blob_data('scene.png')
cmd('session restore','Session restored')
print('PASS R9 HD session exact RGB PNG recovery and damaged session isolation')
cmd('paint indexed')
cmd('profile use main','Active file workspace  main')
cmd('suite terminal compute 0xFFFFFFFFFFFFFFFF + 2','18446744073709551617')
cmd('suite lite')
print('PASS Lite personal and layout JSON, Unicode, import conflicts, leap day, RGB PNG and wide arithmetic')
start=time.monotonic()
cycles=0
while time.monotonic()-start<opt.seconds:
    cmd('suite studio step')
    cmd('send lab')
    cmd('suite lab send terminal')
    for j in (0,12,128,32767):assert get(0,j)==get(1,j)==get(2,j)
    cmd('suite terminal batch xor FF 0 16')
    cmd('undo')
    assert get(0,0)==get(1,0)
    cmd('suite nexus print(12 * 8);','96')
    cmd('suite omniverse step')
    cmd('suite lite calc 7*(3+2)','35')
    tick.value+=10
    pump(tick.value)
    cycles+=1
if cycles:print(f'PASS {cycles} cycles of six linked applications in {time.monotonic()-start:.1f} host seconds')

# Run advanced R8 exports on the linked kernel, including a file exchange
# from the Omniverse renderer to the native RGB picture viewer.
cmd('suite studio dim 8')
cmd('paintbox 71ff3c','Sliders')
cmd('network add 0 11 59')
cmd('network auto 76 1200')
cmd('network step')
cmd('network','Bonds')
cmd('packz web8.hexlab','Wrote')
cmd('send lab')
cmd('suite lab watch 0 1 7','Cell 7')
cmd('tracewatch','Slots recorded 3')
cmd('cycle auto 4 2','Cycle')
for _ in range(14):
    tick.value+=10
    pump(tick.value)
cmd('review 1 analysis8.json','Wrote')
review=json.loads(blob_data('analysis8.json'))
assert review['tested_records']==4*2*3*17,review
write_blob('data8.csv',b'1\n2\n4\n8\n16\n32\n')
cmd('suite nexus dataset load data8.csv')
cmd('dataset save signal8.csv')
assert b'32' in blob_data('signal8.csv')
cmd('suite omniverse pause')
cmd('png world8.png 1280 720')
assert blob_data('world8.png')[16:24]==bytes.fromhex('00000500000002d0')
cmd('suite lite preview world8.png','RGB preview')
capture('world8')
print('PASS linked Studio weighted bonds and project, Lab 408 evidence rows, Nexus CSV and Omniverse 1280x720 PNG into Lite')
# R9 controls, exchange paths and extended editor against this exact ISO.
cmd('suite studio')
cmd('network clear')
cmd('network add 1 7 59','Bonds 1/')
cmd('network clear')
cmd('undo')
cmd('network','Bonds 1/')
cmd('studioframe graph9.json','Wrote')
assert json.loads(blob_data('graph9.json'))['extras']['persistent_bonds']
cmd('suite lab')
cmd('watch 0 1 7')
cmd('controlled')
cmd('controlled')
cmd('playback 1 2','A above B')
cmd('stagereport 1 2 pair9.md','Wrote')
assert len(blob_data('pair9.md'))>100
cmd('suite terminal')
cmd('workspace tojson terminal9.json','Wrote')
cmd('workspace fromjson terminal9.json','V8 workspace loaded')
cmd('suite nexus')
cmd('blocks sample')
capture('blocks9')
cmd('blocks open')
cmd('record')
cmd('replay save trace9.json')
assert json.loads(blob_data('trace9.json'))['trace']
cmd('suite omniverse pause')
cmd('view cube')
cmd('camera reset')
cmd('zoom in')
cmd('focus on')
capture('cube9')
assert fn('omni_focus',I)()
cmd('focus off')
cmd('view disk')
cmd('focus on')
capture('disk9')
cmd('focus off')
cmd('suite lite')
cmd('!touch input9')
full='!write input9 '+'x'*(1024-len('!write input9 '))
cmd(full,'WRITTEN')
assert contents('input9')==full[14:].encode()
fn('wm_recall',None,I)(1)
assert active().edit.input.decode()==full
fn('wm_insert',None,U)(ord('q'))
assert active().edit.overflow
send()
assert 'Command cancelled' in log()
assert contents('input9')==full[14:].encode()
print('PASS R9 linked graph undo, paired Lab report, Terminal V8 workspace, Nexus replay, camera focus, 1024-byte history and overflow cancellation')
# R10 additions exercised from the linked .text section of the optical image.
cmd('suite lite')
write_blob('portal10.json',json.dumps({'format':'hex-workspace-9','records':[
    {'path':'Docs','dir':True},{'path':'Docs/Long File.txt','content':'MC-8 '*2111}]}).encode())
cmd('workspace import portal10.json received','Transfer complete')
cmd('edit steps10.txt')
for j in range(30):cmd('doc add row'+str(j))
cmd('doc history','Undo 24  Redo 0')
for j in range(24):cmd('doc undo')
cmd('doc undo','End of edit history')
cmd('doc redo')
cmd('doc redo')
cmd('doc undo')
cmd('doc add alternate')
cmd('doc redo','End of edit history')
cmd('doc save')
assert contents('steps10.txt')==(''.join('row'+str(i)+'\n' for i in range(7))+'alternate\n').encode()
cmd('doc close')
cmd('copy received duplicate10','Updated in RAM')
cmd('trash duplicate10','Updated in RAM')
cmd('recover duplicate10','Updated in RAM')
cmd('workspace export restored10.json duplicate10','Transfer complete')
assert json.loads(blob_data('restored10.json'))==json.loads(blob_data('portal10.json'))
cmd('suite studio')
cmd('dim 8')
cmd('branch save before10','saved')
cmd('experiment after10 3 7 29 fe01 xor add rol','Operations 9')
cmd('branch compare before10 after10 diff10','Wrote')
cmd('branches export tree10','Wrote')
cmd('branches check tree10','Verified branches')
cmd('branches import tree10','Loaded branches')
assert json.loads(blob_data('tree10'))['branches']['after10']['metrics']['operations']==9
cmd('suite lab')
cmd('trace 0 1 2')
cmd('verifyframe checks','Checks passed 5/5')
cmd('book new hypothesis')
cmd('book title Redshift')
cmd('book add Check edges')
cmd('book state')
cmd('book link 1')
cmd('book save','Entry saved')
cmd('book find redshift','Matches 1')
cmd('bundle lab10.hexlab','Wrote')
assert json.loads(blob_data('lab10.hexlab'))['project']['data']['lab.notes'][-1]['title']=='Redshift'
cmd('suite terminal')
cmd('stop')
cmd('dim 8')
cmd('v6history rebase')
cmd('v6step')
cmd('v6step')
cmd('undo')
cmd('workspace toweb term10.json','Wrote')
cmd('v6history toweb event10.json','Wrote')
cmd('workspace fromweb term10.json')
cmd('v6history fromweb event10.json','cursor 1')
cmd('replay','Journal verified')
cmd('redo')
cmd('suite nexus')
cmd('editor on','Editing.')
key10=fn('nexus_key',I,U,U)
assert key10(0x1e,2)
for scan,mods in [(25,0),(19,0),(23,0),(49,0),(20,0),(10,1),(5,0),(2,0),(11,1),(39,0)]:
    assert key10(scan,mods)
assert key10(0x1f,2)
fn('dashboard')();fn('display_flush')()
capture('editor10')
assert key10(0x1c,2)
assert key10(1,0)
cmd('console','41')
cmd('vault backup team10.zip trial')
cmd('vault verify team10.zip','Verified')
assert blob_data('team10.zip').startswith(b'PK')
cmd('suite omniverse pause')
cmd('os toweb scene10.json','Offline JSON saved')
scene10=json.loads(blob_data('scene10.json'))
cmd('step')
cmd('os fromweb scene10.json','Loaded unsigned')
cmd('os toweb check10.json','Offline JSON saved')
assert json.loads(blob_data('check10.json'))['tick']==scene10['tick']
print('PASS R10 ISO native workspace tree, Studio branches, Lab notebook, Terminal history, Nexus keyboard edit and ZIP, Omniverse offline snapshot')

cmd('suite lite')
example={'format':'hex-layout-10','windows':[
    {'app':'editor','args':{'path':'Steps10.txt'},'rect':[9,100,380,310],'desk':0,'mode':'nw','min':False},
    {'app':'calendar','rect':[110,120,365,310],'desk':0,'mode':'se','min':False}]}
write_blob('layout10.json',json.dumps(example).encode())
cmd('layout import layout10.json','Transfer complete')
cmd('win focus 1')
cmd('doc show','alternate')
cmd('layout export snap10.json','Transfer complete')
snap=json.loads(blob_data('snap10.json'))
assert {e['mode'] for e in snap['windows']}=={'nw','se'}
assert next(e for e in snap['windows'] if e['app']=='editor')['args']['path']=='Steps10.txt',snap
print('PASS R10 ISO reversible 24-edit window, redo branch, named editor restore and corner layout')

cmd('suite studio')
cmd('dim 32')
cmd('network clear')
cmd('network auto 0 4000')
cmd('network scan','Bonds 11779/')
for n in range(1,61):cmd('set 7 %06x'%n)
cmd('history','Undo 48  Redo 0')
# Earlier workspace steps saved two named branches alongside the 48 edits.
cmd('history stats','Compressed 50 / 50')
for n in range(59,11,-1):
    cmd('undo')
    assert get(0,7)==n
cmd('network','Bonds 11779/')
cmd('history','Undo 0  Redo 48')
for n in range(13,61):
    cmd('redo')
    assert get(0,7)==n
cmd('network','Bonds 11779/')
print('PASS R17 linked 48 undos, 48 redos, 11779 bonds and Lite 24-revision history')
if opt.protected:
    cmd('!appmem check','APP MAPS OK')
    for _ in range(2):cmd('!appmem test','APP ISOLATION PASS 60 DENIALS')
    cmd('!appmem trim','denied 120  quarantine 0')
    print(log())
    cmd('!appmem check','APP MAPS OK')
    private.end11()
