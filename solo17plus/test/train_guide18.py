"""Train the on-device VXi11 conditional next-word network.
Only uses the original MC-8 desktop examples below. No personal data.
The ordinary release rebuild uses the generated C include directly."""
import os
for var in ('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS','MKL_NUM_THREADS'):os.environ[var]='1'
import re
from pathlib import Path
import numpy as np
from scipy.sparse import csr_matrix
from sklearn.neural_network import MLPClassifier
# The first 31 topic indices correspond to the navigation network, in order.
sentences=[
'Use Home to reach the dock, pinned tools and recent documents. Choose a workspace number to switch desktops.|Press Ctrl+Alt+H to return Home. Drag an app onto another tile to swap them.|If your desktop appears empty, return Home and check the selected workspace and pinned tools.',
'Open Files to organize folders, inspect documents and transfer data between Windows and your guest disk.|Press F2 in System Center. Choose Import, select a file and save the disk.|When a file looks stale, save the editor draft and reopen Files. Check the Bin for missing items.',
'Notes keeps short entries together in notes.txt. Save the disk before closing Solo.|Open Notes and add an entry. Ask me to summarize notes.txt when you want a recap.|If an entry disappears after restart, check for a writable disk and wait for the save confirmation.',
'Use Paint to draw indexed images. Save your canvas before previewing another picture.|Open Paint with Ctrl+Alt+P. Save a new PNG and use Files to export it.|If your drawing vanishes, check whether you saved a picture file before loading another canvas.',
'Pictures lets you browse images stored in the guest workspace. Save your active canvas before loading a different image.|Save a picture in Paint first. Open Pictures and select the saved entry.|When an image fails to open, verify its format and size. Try opening a small PNG saved in Paint.',
'Browser reads simple web pages and links. Some websites need features that the guest browser lacks.|Use Ctrl+Alt+B to open Browser. Enter a trusted address and review any redirect before following it.|If a site fails, inspect the network adapter in F9. Try a simple text page before testing complex sites.',
'Calculator evaluates numerical expressions. The assistant also supports calculations and follow-up expressions.|Try asking me 7*(3+2) and then ans*2. Use parentheses to make the order clear.|For an unexpected result, check the position of parentheses and test the inner expression first.',
'Calendar provides a date view inside the desktop. Switch back to Home when you finish.|Ask me to open Calendar and review the proposed destination. Confirm to open the date view.|If the date looks wrong, compare the guest clock with the host clock.',
'Sound provides guest playback and recording controls. Windows supplies the audio devices.|Open Sound with Ctrl+Alt+U. Lower your volume before testing playback.|If you hear nothing, verify the Windows output device and guest volume. Start with a low setting.',
'Settings holds desktop preferences. Save the disk after customizing your workspace.|Use Ctrl+Alt+G for Settings. Check the result before saving the disk.|If a preference resets, check the current workspace and confirm that the last disk save succeeded.',
'Quantum is an interactive simulation workspace. It runs locally and uses no physical quantum processor.|Open Quantum from the app list. Change one setting and compare the output with your first result.|For a surprising simulation result, reduce the circuit and compare a single step with your expectation.',
'Research helps you inspect results from other workspace tools. Keep the original data when comparing alternatives.|Open Research from the app list. Record the original settings before changing your experiment.|When results disagree, compare the input data, sampling order and units in both runs.',
'Hex Studio Pro X is the byte workspace. You can inspect data as a field and compare neighboring cells.|Open Studio, select a cell and inspect its value. Ask me for workspace context to see the current field summary.|If neighboring cells look wrong, confirm the active dimensions and cell index before changing the field.',
'Terminal Pro X provides text commands and an output history. Most regular tasks also have graphical controls.|Open Terminal from the app list. Type help to display available commands.|If a command behaves unexpectedly, check which terminal and application currently have keyboard focus.',
'Hex Lab X lets you experiment with data and compare measurements. Keep a baseline before each sweep.|Open Lab from the app list. Change one parameter at a time and record the observed differences.|If a sweep changes too many cells, return to the baseline and vary just one input.',
'Hex Nexus X combines a code editor with debugging tools. Save your work before testing a change.|Open Nexus and inspect a saved program. Use single steps to follow changes in the program state.|When execution pauses, check the highlighted line and breakpoints. Save a copy before editing.',
'Omniverse is the desktop simulation workspace. Try varying one input while keeping a copy of the initial values.|Open Omniverse and start with a small experiment. Compare two runs with different starting values.|If a simulation slows down, reduce its workload and check active jobs with F5.',
'The applications view lists tools available in this workspace. Return Home to reach your pinned shortcuts.|Use Ctrl+Alt+A to open the application list. Choose the tool you want to launch.|If you lose a window, open the applications list and select its entry again.',
'Quick Find searches for applications, windows and guest files. It can also jump to System Center tabs.|Press Ctrl+Alt+K and enter part of the name. Select the result you want to open.|If a search misses a document, try fewer letters and check whether it was saved as a guest file.',
'New document creates a named text file in the guest workspace. Use a short unique path.|Press Ctrl+Alt+N, name the file and type your text. Choose Save disk to keep it.|If a new file fails, try a short unused name. Check file slots with F11.',
'System Center groups the twelve function key views in one window. Use the tabs to move between tools.|Press Ctrl+Alt+C and choose a tab. Return to Monitor for a performance overview.|If a function key changes the editor, open System Center first and choose the tab directly.',
'Memory reports the guest allocation. Its figures describe virtual machine pages and differ from Windows process usage.|Press F3 in System Center. Compare the page count before and after your experiment.|If memory use rises unexpectedly, pause active experiments and compare the page count in F3.',
'Graphics provides information about the guest display. The Windows client also supports full screen mode.|Press F4 in System Center. Try Ctrl+Shift+F11 to switch the Windows client into full screen.|If text looks small, use F4 to choose a lower guest resolution or try full screen.',
'Jobs displays running tasks. Inspect task state before changing any process.|Press F5 in System Center. Check which jobs are still running before closing the workspace.|When a job appears stuck, check its state and slices twice. Save other work before stopping it.',
'Diagnostics tests the guest and its services. Each result identifies the component under test.|Press F6 and run the quick checks. Ask me to explain diagnostics to review the results.|If a check fails, inspect its domain and the system log. Repeat the check after addressing the cause.',
'Workbench connects MC-8 ASM projects to Studio, Lab, Nexus and the M14 experiment grid.|Press F7 and inspect the example. Try Step before Run. Ask Debug workbench for a source check.|If a program stops, ask Debug workbench. Check the reported source line and operand limits.',
'M14 connects 512 nodes with 64 channels each. A snapshot marks the experiment state for comparison.|Press F8, choose Snapshot and Pulse, then ask me what changed in M14.|If a channel jumps, compare it against a snapshot. Check incoming links and repeat with a smaller pulse.',
'Network shows the virtual adapter and traffic counters. An enabled adapter alone does not prove internet connectivity.|Press F9 in System Center. Check the adapter state and test a trusted page in Browser.|When a connection fails, check the adapter and address in F9. An unavailable server can also cause failure.',
'The system log records recent events and notifications. Check the most recent entries after an error.|Press F10 in System Center. Review the entries around the time of the problem.|If an event is missing, check the previous log page. Events belong to this running session.',
'Storage displays file record usage. Large files occupy multiple records on the guest disk.|Press F11 in System Center. Check free space before importing large files.|When saving fails, check file slots, guest space and free space on the Windows drive.',
'Recovery lists available disk restore points. Restoring a generation can discard unsaved changes.|Press F12 in System Center. Review the generation and save important work before confirming a restore.|If a restore point fails validation, keep the original disk and try a different verified generation.',
'Assistant memory holds notes that you explicitly pin. It remains separate from saved chat archives.|Ask Remember followed by a short note. Review and confirm it, then choose Save disk. Ask Recall to list your notes.|If a note is missing after restart, check that you confirmed it and saved the disk in the same profile.',
'MC-8 ASM is the Workbench register language. Generated programs stay in the guest workspace.|Ask Generate ASM node 12 channel 3 steps 16. Review the preview and create an editable copy before running it.|If assembly fails, check register names and operand order. Ask Debug workbench for the first reported error.',
'App Center installs local tools using declarative packages. Each package requests specific services.|Open App Center and select a package. Review the permissions and grant only the access you need before installation.|If a tool cannot display data, inspect its permissions. Updating a package requires a newer version.',
'Security Center groups protection settings and checks. Use a separate backup of important guest data.|Check permissions before installing a package and use the workspace lock when leaving your computer.|If a protected item fails to open, verify the selected profile before changing any data.',
'A desktop plan proposes a sequence of views. The final destination appears in front after confirmation.|Ask Open Studio then M14 then Files. Check each destination before choosing Confirm plan.|If a plan is rejected, use two to four named views separated by then. Give each view a single name.',
'Providers can send an approved prompt to Ollama or a hosted service. Regular Ask remains on this device.|Open Providers. Choose a destination and model. Review your prompt before sending. Ollama requires a separate server on this computer.|If Ollama is unreachable, check that the service is running and that the selected model is installed.',
'Recovery points represent saved guest files. Back up important work separately on the host.|Press F12 and compare a saved generation with your current files. Use Save copy for an earlier version.|If a disk save fails, check available host space. Keep the last good copy before trying repairs.',
'Projects bring Workbench source and experiment results together. Use unique names for separate trials.|Save your source, run a small test and inspect its register values before exporting a result.|If a result looks old, check the selected source file and whether you ran the current draft.',
'The Android companion opens exported experiments and text files locally in the phone browser.|Start the companion in Termux and open the printed address. Use Files to export a saved experiment from Solo.|If the page cannot load, check that the Termux process is running and that the browser uses the same port.',
]
assert len(sentences)==40
vocab=['']+sorted(set(' '.join(sentences).replace('|',' ').split()))
v=len(vocab); pad=0; contexts=[];targets=[]
def row(i,mode,h):
    return [i,40+mode,43+h[-1],43+v+h[-2],43+2*v+h[-3]]
for i,text in enumerate(sentences):
    for mode,answer in enumerate(text.split('|')):
        h=[pad]*3
        for tok in answer.split()+['']:
            contexts.append(row(i,mode,h))
            idx=vocab.index(tok)
            targets.append(idx)
            h.append(idx)
N=43+3*v; H=192
X=csr_matrix((np.ones(len(contexts)*5,dtype=np.float32),(np.repeat(np.arange(len(contexts)),5),np.ravel(contexts))),shape=(len(contexts),N))
net=MLPClassifier(hidden_layer_sizes=(H,),activation='relu',max_iter=150,random_state=18,learning_rate_init=.008,tol=.00008)
net.fit(X,targets)
W,V=[np.rint(a*128).clip(-127,127).astype(np.int32) for a in net.coefs_]
B=np.rint(net.intercepts_[0]*128).astype(np.int32)
D=np.rint(net.intercepts_[1]*16384).astype(np.int32)
def greedy(i,mode):
    h=[0]*3
    for _ in range(40):
        probs=np.maximum(0,W[row(i,mode,h)].sum(axis=0)+B)@V+D
        k=int(np.argmax(probs))
        if not k:break
        h.append(k)
    return ' '.join(vocab[word] for word in h[3:])
failures=[(a,greedy(i,m)) for i,text in enumerate(sentences) for m,a in enumerate(text.split('|')) if a!=greedy(i,m)]
count=W.size+V.size+B.size+D.size
print('tokens',len(targets),'vocab',v,'features',N,'hidden',H,'parameters',count,'incorrect training sequences',len(failures))
assert not failures,failures[:1]
p=Path(__file__).resolve().parents[1]/'guest'/'guide18.inc'
import json
with p.open('w') as f:
    print('/* Generated by test/train_guide18.py. Closed vocabulary desktop guide. */',file=f)
    print(f'enum {{ GV18={v}, GH18={H}, GP18={count} }};',file=f)
    print('static const char *const guide_words18[]={' + ','.join(map(json.dumps,vocab))+'};',file=f)
    for name,arr,kind in [('input',W,'int8_t'),('output',V,'int8_t'),('bias',B,'int'),('last',D,'int')]:
        a=arr.ravel()
        print('static const '+kind+' guide_'+name+'18[] = {',file=f)
        for i in range(0,len(a),64):print(','.join(map(str,a[i:i+64]))+',',file=f)
        print('};',file=f)
