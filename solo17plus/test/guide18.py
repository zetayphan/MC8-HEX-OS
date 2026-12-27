"""Check quantized guide inference directly without retraining or a provider.
The expected strings are original training sequences. This is a consistency
test of all 120 available help sequences, not a generalization test."""
import ast
from pathlib import Path
import subprocess as sp
import tempfile
import time

base=Path(__file__).resolve().parent.parent

def verify():
    script=ast.parse((base/'test/train_guide18.py').read_text())
    rhs=next(x.value for x in script.body if isinstance(x,ast.Assign) and isinstance(x.targets[0],ast.Name) and x.targets[0].id=='sentences')
    expected=[s for pair in ast.literal_eval(rhs) for s in pair.split('|')]
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'guide.c'
        source.write_text('''
#include "lab.c"
extern int puts(const char*);
int main(void){
    char out[CALC_CAP];
    for(int topic=0;topic<40;topic++)for(int mode=0;mode<3;mode++){
        if(!vx_guide18(topic,mode,out))return 1;
        puts(out);
    }
    return 0;
}
''')
        sp.run(['gcc','-Os','-fno-builtin','-ffunction-sections','-fdata-sections',
                '-Wl,--gc-sections','-I',base/'guest',source,'-o',d/'guide'],check=True)
        start=time.perf_counter()
        answers=sp.check_output([d/'guide'],text=True,timeout=20).splitlines()
        elapsed=time.perf_counter()-start
        assert answers==expected and len(answers)==120
        print('PASS compiled VXi11 guide, 120 original help sequences verified in %.1f ms on Linux'%(elapsed*1000))

if __name__=='__main__':verify()
