"""Rasterize HEX OS Lite's supplied sprites once. The runtime uses the C table."""
from pathlib import Path
import ctypes as ct,subprocess
root=Path(__file__).resolve().parent
svg=ct.CDLL('librsvg-2.so.2')
p=ct.c_void_p
def fn(name,restype,*args):
    f=getattr(svg,name);f.restype=restype;f.argtypes=args;return f
source=fn('rsvg_handle_new_from_data',p,ct.c_char_p,ct.c_size_t,p)
buffer=fn('rsvg_handle_get_pixbuf',p,p)
data=fn('gdk_pixbuf_get_pixels',p,p)
stride=fn('gdk_pixbuf_get_rowstride',ct.c_int,p)
palette=[0]
table=[]
for name in 'studiopro termpro labx nexuspro world apps files chip vxi monitor paint calculator notes calendar quantum exchange settings tasks pictures'.split():
    xml=subprocess.check_output(['node','--input-type=module','-e','import {sprite} from "./icons.mjs";console.log(sprite("'+name+'",24))'],cwd=root)
    xml=xml.replace(b'<svg ',b'<svg xmlns="http://www.w3.org/2000/svg" ')
    handle=source(xml,len(xml),None)
    assert handle
    pix=buffer(handle)
    assert stride(pix)==96
    pixels=ct.string_at(data(pix),24*96)
    row=[]
    for i in range(0,len(pixels),4):
        rgb=int.from_bytes(pixels[i:i+3],'big') if pixels[i+3]>=128 else 0
        if rgb not in palette:palette.append(rgb)
        row.append(palette.index(rgb))
    table.append(row)
assert len(palette)<=256
with (root/'sprites.inc').open('w') as f:
    f.write('/* Generated from assets/icons.mjs by pack.py */\n')
    f.write('static const uint32_t colors[]={'+','.join(map(hex,palette))+'};\n')
    f.write('static const uint8_t sprites[][576]={\n')
    for row in table:f.write('{'+','.join(map(str,row))+'},\n')
    f.write('};\n')
