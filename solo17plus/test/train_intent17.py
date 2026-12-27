"""Produce the VXi11 desktop intent head. Rebuilding Solo uses the embedded
quantized weights in intent17.inc and does not run this offline training step."""
import os
for key in ('OPENBLAS_NUM_THREADS','MKL_NUM_THREADS','OMP_NUM_THREADS'):os.environ[key]='1'
import numpy as np
from sklearn.neural_network import MLPClassifier
from pathlib import Path
import json,re
# Original English training phrases for safe navigation targets only.
items = {
'Home':'home|my home|desktop|start screen|home page|home screen|main screen|start page|main desktop',
'File manager':'files|my files|file manager|folders|folder|file explorer|documents folder|directory|trash|recycle bin|file browser',
'Notes':'notes|personal journal|notebook|quick notes|note taking|my notes|journal|notepad|my journal|writing notes',
'Paint':'paint|canvas|art app|sketch|drawing|draw a picture|draw something|paint an image|paintbrush|drawing app',
'Pictures':'pictures|gallery|photographs|image gallery|image viewer|photos|my pictures|view photos|my images',
'Browser':'browser|web|internet|the web|websites|web browser|online pages|a website|browse the web|a web page',
'Calculator':'calculator|calc|arithmetic|math|math calculator|add numbers|do some math|calculate numbers',
'Calendar':'calendar|agenda|schedule|appointments|daily planner|planner|upcoming events|my schedule|dates',
'Sound':'audio|sound|volume|audio mixer|microphone|recording|record audio|sound controls|music|media player|voice recorder',
'Settings':'settings|theme|preferences|themes|appearance|configuration|desktop settings|personalization|colors|change the theme',
'Quantum':'quantum|quantum circuits|quantum lab|circuit simulator|qubits|quantum simulator|circuit lab',
'Research':'research|research lab|sample data|data exchange|research workspace',
'Studio Pro X':'studio|hex studio|studio pro|hex studio pro x|studio pro x|hex editor',
'Terminal Pro X':'terminal|shell|terminal pro|hex terminal|terminal pro x|command line|console|command prompt',
'Hex Lab X':'lab|hex lab|hex lab x|laboratory|experiments|laboratory tools|hex laboratory',
'HEX Nexus X':'nexus|nexus x|hex nexus x|debugger|code editor|programming|debug a program',
'Omniverse X':'omniverse|omni|omniverse x|hex omniverse|world simulation|scene editor|simulation world',
'All apps':'apps|applications|application library|launcher|application menu|all apps|app launcher|app list|all applications',
'Quick Find':'quick find|search|desktop search|search bar|finder|file search|search window',
'New document':'new document|new text file|new file|text editor|blank page|empty document|a new document|blank text file',
'System Center':'system center|system|system health|monitor|system monitor|health dashboard|system centre|performance|system status|f1',
'Memory':'memory|ram|page allocation|memory monitor|memory usage|memory analyzer|f3',
'Graphics':'graphics|display|display controls|graphics manager|resolution|screen settings|screen resolution|f4',
'Jobs':'jobs|tasks|task manager|process manager|processes|running windows|background tasks|open windows|running apps|f5',
'Diagnostics':'diagnostics|test results|system checks|system tests|tests|self test|diagnostic panel|f6',
'Workbench':'workbench|development studio|assembly editor|ide|byte map|studio map|studio field|byte inspector|hex map|f7',
'M14':'m14|m13|node map|m14 engine|m14 lab|m14 heatmap|m12|coprocessor|m12 engine|processor|heatmap|saved runs|computational engine|m11|m12 heatmap|m12 panel|f8',
'Network':'network|network manager|connection|network status|connections|network settings|f9',
'System logs':'logs|event log|event history|system logs|log viewer|messages|system log|f10',
'Storage':'storage|disk|disk manager|storage manager|disk usage|data disk|disk space|storage settings|f11',
'Recovery':'recovery|backup|backups|restore|recovery center|snapshots|disk snapshots|recover my files|f12'
}
N=2048
def features(s):
    k=np.zeros(N,dtype=np.int8)
    for word in re.findall('[a-z0-9_]+',s.lower()):
        if len(word)<2:continue
        w='^'+word+'$'
        for i in range(len(w)-2):
            key=(ord(w[i])*37+ord(w[i+1]))*37+ord(w[i+2])
            k[key%N]=1
    return k
X=[];Y=[];checks=[]
for i,(label,aliases) in enumerate(items.items()):
    for alias in aliases.split('|'):
        for pref in ('','open the ','show ','start ','launch ','display the ','use my ','bring up ','go to ','i want to ','switch to ','can you open ','please open my ','take me to '):
            X.append(features(pref+alias));Y.append(i)
        checks.append((features('please pull up '+alias+' for me'),i))
X=np.array(X,dtype='float32')
net=MLPClassifier(hidden_layer_sizes=(96,),activation='relu',max_iter=90,random_state=17,learning_rate_init=.006,tol=.0001)
net.fit(X,Y)
w,v=[np.rint(a*256).clip(-127,127).astype(np.int32) for a in net.coefs_]
b=np.rint(net.intercepts_[0]*256).astype(np.int32)
d=np.rint(net.intercepts_[1]*65536).astype(np.int32)
def evalq(x,y):
    z=(np.maximum(0,x@w+b)@v+d)
    zs=np.sort(z,axis=1)
    return (z.argmax(axis=1)==y).sum(),(zs[:,-1]-zs[:,-2]).min()
print('Training phrases',len(X),'head shape',w.shape,v.shape,'quantized',evalq(X,Y))
print('Unseen phrasing',len(checks),evalq(np.array([c[0] for c in checks]),[c[1] for c in checks]))
vocab=sorted(set(re.findall(r'[a-z0-9_]+','|'.join(items.values())))-set('a the my and some open new an app screen something all system x pro view manager settings controls'.split()))
with (Path(__file__).resolve().parents[1]/'guest'/'intent17.inc').open('w') as f:
    print('/* Generated from original desktop examples in test/train_intent17.py. */',file=f)
    print('enum {VX_BINS17=%d,VX_INTENTS17=%d,VX_HIDDEN17=96};'%(N,len(items)),file=f)
    print('static const char *const vx_names17[]={' + ','.join(map(json.dumps,items))+'};',file=f)
    print('static const char *const vx_terms17[]={' + ','.join(map(json.dumps,vocab))+'};',file=f)
    for name,arr,kind in [('in',w,'int8_t'),('out',v,'int8_t'),('bias',b,'int'),('base',d,'int')]:
        a=arr.ravel()
        print('static const '+kind+' vx_'+name+'17[] = {',file=f)
        for i in range(0,len(a),64):print(','.join(map(str,a[i:i+64]))+',',file=f)
        print('};',file=f)
