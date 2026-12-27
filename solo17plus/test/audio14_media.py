"""Optional end-to-end media fixture with X7, the guest player and WinMM.
Generate two short independent test frequencies. No external media is used."""
from array import array
import os,sys,tempfile,subprocess as sp
from pathlib import Path
from host import compile_host,base

def listen(raw):
    # Ignore startup PCM. Measure 450 ms in the middle of the expected
    # recording and require resampled, independent left and right channels.
    assert len(raw)>=2*(16320+35900),len(raw)
    tail=raw[-2*31000:-2*9400]
    for ch,hz in enumerate((457,1267)):
        data=tail[ch::2]
        assert max(data)>1000 and min(data)<-1000
        crossings=sum(u<=0<v for u,v in zip(data,data[1:]))
        assert abs(crossings-hz*.45)<3,(ch,hz,crossings)

def main(td,root):
    source=td/'samples'
    source.mkdir()
    sample=source/'probe.mp3'
    sp.run(['ffmpeg','-nostdin','-v','error','-f','lavfi','-i',
            'aevalsrc=0.22*sin(2*PI*457*t)|0.18*sin(2*PI*1267*t):s=44100:d=0.75',
            '-c:a','libmp3lame','-b:a','160k',sample],check=True,timeout=20)
    assert sample.stat().st_size>8192
    sp.run([sys.executable,'-B',root/'tools/data_disk.py','create',td/'MC8_HEX_Data.img',source,'--split'],
           check=True,timeout=30,stdout=sp.DEVNULL)
    exe=td/'board'
    compile_host(exe)
    env=dict(os.environ,LOCALAPPDATA=str(td/'profile'),MC8_TEST_WAVE_TRACE='1',MC8_TEST_IMPORT='Y')
    def run(script,**settings):
        proc=sp.run([exe],cwd=td,input=':w 60\n'+script,text=True,capture_output=True,
                    env={**env,**settings},timeout=60)
        log=proc.stdout+proc.stderr
        assert proc.returncode==0 and 'input opens 0' in log,log[-1300:]
        return array('h',(td/'speaker.raw').read_bytes()),log
    raw,log=run('audio play probe.mp3\n:w 120\naudio status\n')
    assert 'Playing MP3' in log and '44100 Hz' in log and 'File Finished' in log,log
    listen(raw)
    print('PASS Solo X7 split MP3, 44.1 kHz stereo decode and 48 kHz playback with distinct channel measurements')

if __name__=='__main__':
    if not __debug__:raise RuntimeError('Run tests with assertions enabled')
    root=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else base.parent/'MC8_HEX_OS_R18'
    with tempfile.TemporaryDirectory(prefix='mc8-media14-') as folder:main(Path(folder),root)
