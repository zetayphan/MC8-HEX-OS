/* HEX OS Lite Quantum Lab. Qubit zero is the low bit. All parsing, state
 * updates and rendering run on the kernel's desktop thread. */
typedef struct {uint8_t op,target,control;} QGate;
typedef struct {unsigned width,length;QGate gate[100];} QCircuit;
typedef struct {double re,im;} QAmplitude;
static QCircuit qcode={.width=3};
static QAmplitude qstate[256]={{1.,0.}};
static unsigned qhistogram[256],qshots,qrandom=0x61ea19c5u;
static int qmeasured=-1;
static unsigned quantum_count(void){return 1u<<qcode.width;}
static double qideal(unsigned i){
    if(i>=quantum_count())return 0;
    return qstate[i].re*qstate[i].re+qstate[i].im*qstate[i].im;
}
static double quantum_prob(unsigned i){
    if(qmeasured>=0)return (int)i==qmeasured;
    if(qshots&&i<quantum_count())return (double)qhistogram[i]/qshots;
    return qideal(i);
}
static void qsimulate(void){
    qshots=0;qmeasured=-1;
    unsigned n=quantum_count();
    for(unsigned i=0;i<n;i++)qstate[i]=(QAmplitude){i==0,0};
    const double h=0.7071067811865475244;
    for(unsigned g=0;g<qcode.length;g++){
        QGate op=qcode.gate[g];unsigned mask=1u<<op.target;
        for(unsigned i=0;i<n;i++){
            if((i&mask)||(op.op=='c'&&!(i&(1u<<op.control))))continue;
            unsigned j=i+mask;QAmplitude a=qstate[i],b=qstate[j];
            switch(op.op){
            case 'h':
                qstate[i]=(QAmplitude){h*(a.re+b.re),h*(a.im+b.im)};
                qstate[j]=(QAmplitude){h*(a.re-b.re),h*(a.im-b.im)};break;
            case 'x':case 'c':qstate[i]=b;qstate[j]=a;break;
            case 'y':qstate[i]=(QAmplitude){b.im,-b.re};qstate[j]=(QAmplitude){-a.im,a.re};break;
            case 'z':qstate[j]=(QAmplitude){-b.re,-b.im};break;
            case 's':qstate[j]=(QAmplitude){-b.im,b.re};break;
            case 't':qstate[j]=(QAmplitude){h*(b.re-b.im),h*(b.re+b.im)};break;
            }
        }
    }
}
static unsigned qpick(void){
    /* Repeatable xorshift32 draws for ideal simulation. */
    qrandom^=qrandom<<13;qrandom^=qrandom>>17;qrandom^=qrandom<<5;
    double p=(qrandom+.5)/4294967296.,sum=0;unsigned last=0;
    for(unsigned i=0;i<quantum_count();i++){
        double v=qideal(i);sum+=v;if(v>0)last=i;
        if(sum>=p)return i;
    }
    return last;
}
static void qsample(unsigned shots){
    static double cdf[256];double sum=0;
    qshots=shots;qmeasured=-1;
    unsigned n=quantum_count();
    for(unsigned i=0;i<n;i++){sum+=qideal(i);cdf[i]=sum;qhistogram[i]=0;}
    cdf[n-1]=1;
    for(unsigned i=0;i<shots;i++){
        qrandom^=qrandom<<13;qrandom^=qrandom>>17;qrandom^=qrandom<<5;
        double p=(qrandom+.5)/4294967296.;
        unsigned lo=0,hi=n-1;
        while(lo<hi){unsigned m=(lo+hi)/2;if(cdf[m]>=p)hi=m;else lo=m+1;}
        ++qhistogram[lo];
    }
}
static const char *qtoken(const char *s,const char *key){
    while(*key&&*s==*key){s++;key++;}
    if(*key||(*s&&*s!=' '))return 0;
    while(*s==' ')s++;
    return s;
}
static int qparse(const char **s,QGate *g,unsigned width){
    const char *p=*s;unsigned op=*p;
    if(op>='A'&&op<='Z')op+=32;
    if(op!='c'&&op!='h'&&op!='z'&&op!='x'&&op!='y'&&op!='s'&&op!='t')return 0;
    ++p;unsigned control=0;
    if(op=='c'){
        if(*p<'0'||*p>='0'+(int)width)return 0;
        control=*p++-'0';
    }
    if(*p<'0'||*p>='0'+(int)width)return 0;
    unsigned target=*p++-'0';
    if(op=='c'&&control==target)return 0;
    if(*p&&*p!=' '&&*p!=',')return 0;
    *g=(QGate){op,target,control};*s=p;return 1;
}
static int qappend(QCircuit *tmp,const char *s){
    while(*s){
        if(*s==' '||*s==','){s++;continue;}
        if((*s=='r'||*s=='R')&&(!s[1]||s[1]==' '||s[1]==',')){tmp->length=0;++s;continue;}
        if(tmp->length>=100||!qparse(&s,&tmp->gate[tmp->length],tmp->width))return 0;
        tmp->length++;
    }
    return 1;
}
static void qstate_percent(double p){
    unsigned u=(unsigned)(p*10000+.5);
    print_num(u/100);putc('.');if(u%100<10)putc('0');
    print_num(u%100);putc('%');
}
static void qdisplay(void){
    print_num(qcode.width);print(" qubits  ");print_num(qcode.length);print(" gates  ");
    if(qshots){print_num(qshots);print(" shots");}
    else if(qmeasured>=0)print("measured");
    else print("ideal");
    print("  q help\n");
    unsigned shown=0;
    for(unsigned i=0;i<quantum_count();i++){
        double p=quantum_prob(i);if(p<1e-12&&(!qshots||qideal(i)<1e-12))continue;
        if(++shown>16)continue;
        print("State ");print_num(i);print("  ");qstate_percent(p);
        if(qshots){print("  n=");print_num(qhistogram[i]);print("  ideal ");qstate_percent(qideal(i));}
        putc('\n');
    }
    if(shown>16)print("First 16 shown. Use q state N\n");
}
static void qsave(const char *name){
    if(!ram_path(name)||ram_index(name)>=0){print("Choose an unused file name\n");return;}
    ram_touch(name);int i=ram_index(name);if(i<0)return;
    struct mc_ramfile *f=&ramfiles[i];char *p=f->data;
    *p++='q';*p++='0'+qcode.width;
    for(unsigned j=0;j<qcode.length;j++){
        QGate g=qcode.gate[j];
        *p++=' ';*p++=g.op;if(g.op=='c')*p++='0'+g.control;*p++='0'+g.target;
    }
    *p=0;f->length=p-f->data;print("Circuit saved\n");
}
static void circuit(const char *s){
    const char *a;QCircuit t=qcode;
    if(!*s){qdisplay();return;}
    if(str_eq(s,"help")){
        print("q n 8   q r h0 c01   q bell   q ghz 8\n"
              "q h0 x1 y0 z1 s0 t1 c01   q list\n"
              "q insert 1 h0   q replace 1 x1\n"
              "q move 1 2   q delete 2   q undo\n"
              "q shots 1000   q measure   q ideal\n"
              "q state 0   q save NAME   q load NAME\n");
        return;
    }
    if(str_eq(s,"list")){
        for(unsigned j=0;j<t.length;j++){
            QGate op=t.gate[j];print_num(j+1);putc(' ');putc(op.op);
            if(op.op=='c')print_num(op.control);
            print_num(op.target);putc('\n');
        }
        if(!t.length)print("No gates\n");
        return;
    }
    if((a=qtoken(s,"state"))){
        int i=readval(&a,quantum_count()-1);if(i<0||*a)goto invalid;
        print("State ");print_num(i);print("  ideal ");qstate_percent(qideal(i));
        print("  observed ");qstate_percent(quantum_prob(i));
        if(qshots){print("  count ");print_num(qhistogram[i]);}
        double values[]={qstate[i].re,qstate[i].im};
        print("\nIdeal amplitude x 1000000  ");
        for(unsigned j=0;j<2;j++){
            double m=values[j];if(m<0){putc('-');m=-m;}else putc('+');
            print_num((unsigned)(m*1e6+.5));putc(j?'i':' ');
        }
        putc('\n');return;
    }
    if((a=qtoken(s,"save"))){qsave(a);return;}
    if((a=qtoken(s,"shots"))){
        int n=readval(&a,10000);if(n<1||*a)goto invalid;
        qsample(n);qdisplay();return;
    }
    if(str_eq(s,"measure")){
        qshots=0;if(qmeasured<0)qmeasured=qpick();
        qdisplay();return;
    }
    if(str_eq(s,"ideal")){qshots=0;qmeasured=-1;qdisplay();return;}
    if((a=qtoken(s,"load"))){
        int i=ram_index(a);if(i<0)goto invalid;
        struct mc_ramfile *f=&ramfiles[i];
        if(f->binary||f->length<2||f->length>402||f->data[f->length]||f->data[0]!='q'
           ||f->data[1]<'1'||f->data[1]>'8'||(f->length>2&&f->data[2]!=' '))goto invalid;
        for(unsigned j=0;j<f->length;j++)if(!f->data[j])goto invalid;
        t.width=f->data[1]-'0';t.length=0;
        if(!qappend(&t,f->data+2))goto invalid;
    }else if((a=qtoken(s,"n"))||(a=qtoken(s,"qubits"))){
        int n=readval(&a,8);if(n<1)goto invalid;
        t.width=n;t.length=0;if(!qappend(&t,a))goto invalid;
    }else if(str_eq(s,"bell")||(a=qtoken(s,"ghz"))){
        int bell=*s=='b';
        int count=bell?2:*a?readval(&a,8):(int)(t.width<3?3:t.width);
        if(!bell&&(count<3||*a))goto invalid;
        t.width=t.length=count;t.gate[0]=(QGate){'h',0,0};
        for(int i=1;i<count;i++)t.gate[i]=(QGate){'c',i,0};
    }else if(str_eq(s,"undo")){
        if(t.length)t.length--;
    }else if((a=qtoken(s,"move"))){
        int from=readval(&a,t.length),to=readval(&a,t.length);
        if(from<1||to<1||*a)goto invalid;
        QGate g=t.gate[--from];--to;
        int step=from<to?1:-1;
        for(int i=from;i!=to;i+=step)t.gate[i]=t.gate[i+step];
        t.gate[to]=g;
    }else if((a=qtoken(s,"delete"))){
        int pos=readval(&a,t.length);if(pos<1||*a)goto invalid;
        for(unsigned i=pos;i<t.length;i++)t.gate[i-1]=t.gate[i];
        t.length--;
    }else if((a=qtoken(s,"insert"))||(a=qtoken(s,"replace"))){
        unsigned add=*s=='i';int pos=readval(&a,t.length+add);
        QGate g;
        if(pos<1||t.length+add>100||!qparse(&a,&g,t.width)||*a)goto invalid;
        if(add){for(unsigned i=t.length;i>=(unsigned)pos;i--)t.gate[i]=t.gate[i-1];t.length++;}
        t.gate[pos-1]=g;
    }else{
        if(qmeasured>=0){
            t.length=0;
            for(unsigned i=0;i<t.width;i++)if(qmeasured&(1<<i))t.gate[t.length++]=(QGate){'x',i,0};
        }
        if(!qappend(&t,s))goto invalid;
    }
    qcode=t;qsimulate();qdisplay();return;
invalid:
    print("Invalid circuit. Unchanged. Type q help.\n");
}
static void quantum_draw(int x,int y,int w,int h){
    if(w<96||h<40)return;
    rect(x,y,w,h,0x101a31);
    int top=y+16,bottom=y+h-3;
    native_text(x+4,y+4,"QUBITS",1,0xa2b7df);native_num(x+46,y+4,qcode.width,1,0xeff5ff);
    if(w>=150){
        native_text(x+62,y+4,"GATES",1,0xa2b7df);native_num(x+98,y+4,qcode.length,1,0xeff5ff);
    }
    if(w>=250)native_text(x+130,y+4,qshots?"SHOTS + IDEAL":qmeasured>=0?"MEASURED":"PROBABILITIES",1,0x72e6c5);
    int size=(int)quantum_count();
    if(h>=64+(int)qcode.width*11&&w>=150){
        int wires=qcode.width,step=11;
        for(int k=0;k<wires;k++){
            native_num(x+5,top+k*step,k,1,0xb7c9e4);
            rect(x+16,top+k*step+3,w-22,1,0x455c86);
        }
        unsigned columns=(unsigned)(w-30)/19;
        unsigned first=qcode.length>columns?qcode.length-columns:0;
        for(unsigned i=first;i<qcode.length;i++){
            QGate g=qcode.gate[i];int px=x+25+(i-first)*19,py=top+step*g.target+3;
            if(g.op=='c'){
                int cy=top+step*g.control+3;
                rect(px,cy<py?cy:py,1,(cy<py?py-cy:cy-py)+1,0x80f2e5);
                rect(px-2,cy-2,5,5,0x80f2e5);
            }
            char label[2]={g.op=='c'?'X':g.op-32,0};
            rect(px-5,py-4,11,9,g.op=='c'?0x237e87:0x7157ac);
            native_text(px-2,py-3,label,1,0xffffff);
        }
        top+=wires*step+5;
    }
    int width=w-8,height=bottom-top;
    rect(x+4,bottom,width,1,0x416082);
    double peak=0;
    for(int i=0;i<size;i++){
        double p=quantum_prob(i);if(p>peak)peak=p;
        if(qshots&&qideal(i)>peak)peak=qideal(i);
    }
    if(!peak||height<=0)return;
    for(int i=0;i<size;i++){
        int px=x+4+i*width/size,pw=(i+1)*width/size-i*width/size;
        if(pw>4)pw-=2;
        if(pw<1)pw=1;
        int bar=(int)(quantum_prob(i)/peak*height+.5);
        if(bar)rect(px,bottom-bar,pw,bar,0x52d3bf);
        if(qshots&&qideal(i)>0)rect(px,bottom-(int)(qideal(i)/peak*height+.5),pw,1,0xffbb78);
        if(pw>=24&&height>=16)native_num(px+2,bottom-10,i,1,bar>10?0x14263c:0x97aec5);
    }
}
