#!/bin/sh
# Run a PIE interpreter so both low memory ranges remain available to the guest image.
set -eu
cd "$(dirname "$0")/.."
lib=$(python3 -B - <<'PY'
import sysconfig as cfg
from pathlib import Path
for folder in ('LIBDIR','LIBPL'):
    for name in ('LDLIBRARY','INSTSONAME'):
        p=Path(cfg.get_config_var(folder) or '')/(cfg.get_config_var(name) or 'missing')
        if p.is_file() and '.so' in p.name: print(p.resolve());quit()
import glob,sys
for path in glob.glob(sys.base_prefix+"/lib/libpython%d.%d.so.*"%sys.version_info[:2]):
    print(path);quit()
for path in glob.glob('/usr/lib/*/libpython%d.%d.so.*'%sys.version_info[:2]):
    print(path);quit()
PY
)
if [ -n "$lib" ]; then
    folder=$(dirname "$lib")
    trap 'rm -f build/pie-python-$$' EXIT
    gcc -fPIE -pie -x c - -x none "$lib" -Wl,-rpath,"$folder" -o build/pie-python-$$ <<'C'
extern int Py_BytesMain(int, char **);
int main(int argc,char **argv){return Py_BytesMain(argc,argv);}
C
    PYTHONHOME=$(python3 -c 'import sys;print(sys.base_prefix)')
    export PYTHONHOME
    build/pie-python-$$ -B -X faulthandler tests/payload.py "$@"
    exit $?
fi
exec python3 -B tests/payload.py "$@"
