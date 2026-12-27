from pathlib import Path
p=Path('build/MC8_HEX_Data.img')
p.parent.mkdir(exist_ok=True)
with p.open('xb') as f:
    f.write(b'MC8-DATA-X7\0')
    f.truncate(72*1024*1024)
