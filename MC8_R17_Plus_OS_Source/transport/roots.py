"""Prepare the in-image trust set from the installed public Mozilla roots only."""
import ssl,struct
from pathlib import Path
def roots(paths):
    b=bytearray()
    for path in paths:
        der=ssl.PEM_cert_to_DER_cert(path.read_text())
        b+=struct.pack('<I',len(der))+der
    return b
if __name__=='__main__':
    cert=sorted(Path('/usr/share/ca-certificates/mozilla').glob('*.crt'))
    assert len(cert)>75
    Path('roots.derlist').write_bytes(roots(cert))
    Path('ROOTS.txt').write_text(''.join(p.stem+'\n' for p in cert))
    print(len(cert))
