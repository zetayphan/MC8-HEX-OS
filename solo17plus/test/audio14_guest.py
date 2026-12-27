"""Exercise guest startup, mixer, waveform I/O and disk save on a test board.
Use PS/2 input exclusively. The WinMM fixture supplies a nonmusical PCM probe.
No microphone, playback endpoint or Windows installation is accessed."""
import io,os,subprocess as sp,tempfile,wave
from pathlib import Path
from accept import compile_host,read_first_slot
from array import array

def inspect_wav(data,frames):
    with wave.open(io.BytesIO(data),'rb') as src:
        assert src.getframerate()==48000 and src.getnchannels()==1 and src.getsampwidth()==2
        assert src.getnframes()==frames
        return array('h',src.readframes(frames))

def main(td):
    exe=td/'board'
    compile_host(exe)
    def run(commands,fail=''):
        env=dict(os.environ,LOCALAPPDATA=str(td/'profile'),MC8_TEST_WAVE_TRACE='1',MC8_TEST_WAVE_FAIL=fail)
        r=sp.run([exe],input=commands,text=True,cwd=td,env=env,capture_output=True,timeout=60)
        assert not r.returncode,(r.stdout[-640:],r.stderr)
        log=r.stdout+r.stderr
        raw=array('h',(td/'speaker.raw').read_bytes())
        return raw,log
    startup,log=run(':w 65\naudio status\n')
    assert 'input opens 0' in log and len(startup)>16000 and max(startup)>1000,log
    assert startup[::2]==startup[1::2]
    print('PASS Solo startup samples and stereo routing, no capture at boot')
    script=(':w 65\naudio\naudio test\n:w 125\naudio sample tone.wav\n:w 20\n'
            'audio play tone.wav\n:w 125\naudio mute\naudio play tone.wav\n:w 125\naudio unmute\n'
            'audio record clip.wav 2\n:w 230\naudio status\naudio play clip.wav\n:w 225\n'
            'audio status\naudio off\n!save\n')
    raw,log=run(script)
    assert 'Recording microphone to clip.wav' in log and 'SAVED TO MC8 DISK' in log,log
    assert 'input opens 1' in log and 'mono frames 96000' in log,log
    blob=read_first_slot(td/'profile'/'MC8-R17-Plus'/'MC8_HEX_Data.img')
    tone=inspect_wav(blob('tone.wav'),48000)
    clip=inspect_wav(blob('clip.wav'),96000)
    assert max(tone)>1000 and min(tone)<-1000
    assert all(sample==((i*10139)&16383)-8192 for i,sample in enumerate(clip))
    assert raw[:len(startup)]==startup and raw[::2]==raw[1::2]
    assert len(raw)>=len(startup)+48000*2*5,(len(raw),log)
    assert bytes(48000*4) in raw.tobytes(),log
    assert max(raw[len(startup):len(startup)+80000])>1000
    assert max(raw[-45000:])>1000 and min(raw[-45000:])<-1000
    print('PASS Solo PS/2 controls, test signal, WAV playback, mute and unmute, 96000 exact input samples, X8 commit')
    raw,log=run(':w 60\naudio play clip.wav\n:w 230\naudio record absent.wav 1\n:w 130\naudio status\n','microphone')
    assert 'Check Windows microphone access' in log and 'input opens 1' in log and 'mono frames 0' in log,log
    assert len(raw)>=len(startup)+96000*2 and max(raw[-45000:])>1000,log
    print('PASS Solo cold restart and recorded WAV replay, unavailable microphone reported without saving input')

if __name__=='__main__':
    if not __debug__:raise RuntimeError('Run tests with assertions enabled')
    with tempfile.TemporaryDirectory(prefix='mc8-guest-audio14-') as d:main(Path(d))
