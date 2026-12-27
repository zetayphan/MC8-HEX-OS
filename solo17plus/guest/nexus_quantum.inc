/* Native translation of Nexus X science_tools.py state-vector simulator.
 * Qubit zero is the least significant bit, angles are in radians. */
typedef struct {double re,im;} Complex;
static Complex amplitudes[32],fourier[32];
static Complex addc(Complex a,Complex b){return (Complex){a.re+b.re,a.im+b.im};}
static Complex mulc(Complex a,Complex b){return (Complex){a.re*b.re-a.im*b.im,a.re*b.im+a.im*b.re};}
static Complex polar(double t,double scale){return (Complex){scale*cosine(t),scale*sine(t)};}
static int qubit(const char **s,unsigned n){
    if(**s!=':'||!digit((*s)[1])){fail("Expected :qubit");return 0;}
    ++*s;unsigned q=0;
    while(digit(**s)){
        q=10*q+**s-'0';++*s;
        if(q>=n){fail("Qubit out of range");return 0;}
    }
    return 1<<q;
}
static double rotation(const char **s){
    const char *p=*s;
    if(*p++!=':'){fail("Expected :angle");return 0;}
    int neg=*p=='-',n=0;
    if(neg||*p=='+')++p;
    double x=0;
    while(digit(*p)){x=10*x+*p++-'0';n++;}
    if(*p=='.'){
        ++p;
        double f=.1;
        while(digit(*p)){x+=(*p++-'0')*f;f*=.1;n++;}
    }
    if(!n||x>1000){fail("Rotation out of range");return 0;}
    *s=p;
    return neg?-x:x;
}
static Value circuit(unsigned n,const char *s){
    int m=1<<n,ng=0;
    for(int i=0;i<m;i++)amplitudes[i]=(Complex){i==0,0};
    if(length(s)>3000)fail("Circuit too long");
    while(*s&&!nx.err){
        s=spaces(s);
        if(!*s)break;
        if(*s==','){++s;continue;}
        if(++ng>100){fail("Max 100 gates");break;}
        const char *begin=s;char op[5];int k=0;
        while(alpha(*s)&&k<4){op[k++]=*s>='a'?*s-32:*s;s++;}
        op[k]=0;
        int iqft=str_eq(op,"IQFT");
        if(iqft||str_eq(op,"QFT")){
            if(!charge(m*m))break;
            for(int i=0;i<m;i++){
                Complex z={0,0};
                for(int j=0;j<m;j++)z=addc(z,mulc(amplitudes[j],polar((iqft?2:-2)*PI*i*j/m,1/root(m))));
                fourier[i]=z;
            }
            for(int i=0;i<m;i++)amplitudes[i]=fourier[i];
        }else{
            if(!charge(m))break;
            int two=op[0]=='C'||str_eq(op,"SWAP");
            int ctl=two?qubit(&s,n):0;
            int target=two||*s==':'||op[0]=='R'?qubit(&s,n):1;
            int rot=op[0]=='R'||(op[0]=='C'&&op[1]=='R');
            double theta=rot?rotation(&s):0,c=cosine(theta/2),v=sine(theta/2);
            if(ctl==target)fail("Control must differ");
            if(nx.err)break;
            Complex aa={1,0},ab={0,0},ba={0,0},bb={1,0};
            int swap=str_eq(op,"SWAP");
            if(str_eq(op,"H")){aa.re=ab.re=ba.re=1/root(2);bb.re=-aa.re;}
            else if(str_eq(op,"Y")){aa.re=bb.re=0;ab.im=-1;ba.im=1;}
            else if(str_eq(op,"Z")||str_eq(op,"CZ"))bb.re=-1;
            else if(str_eq(op,"S"))bb=(Complex){0,1};
            else if(str_eq(op,"T"))bb=polar(PI/4,1);
            else if(str_eq(op,"X")||str_eq(op,"CX")||str_eq(op,"CNOT")){aa.re=bb.re=0;ab.re=ba.re=1;}
            else if(str_eq(op,"RX")||str_eq(op,"CRX")){aa.re=bb.re=c;ab.im=ba.im=-v;}
            else if(str_eq(op,"RY")||str_eq(op,"CRY")){aa.re=bb.re=c;ab.re=-v;ba.re=v;}
            else if(str_eq(op,"RZ")||str_eq(op,"CRZ")){aa=polar(-theta/2,1);bb=polar(theta/2,1);}
            else if(!swap){fail("Unknown gate");break;}
            for(int i=0;i<m;i++){
                if((i&target)||(ctl&&!(i&ctl)))continue;
                int j=i|target;
                if(swap){
                    j^=ctl;
                    Complex temp=amplitudes[i];amplitudes[i]=amplitudes[j];amplitudes[j]=temp;
                }else{
                    Complex a=amplitudes[i],b=amplitudes[j];
                    amplitudes[i]=addc(mulc(aa,a),mulc(ab,b));
                    amplitudes[j]=addc(mulc(ba,a),mulc(bb,b));
                }
            }
        }
        s=spaces(s);
        if(s-begin>40||(*s&&*s!=','))fail("Invalid gate format");
    }
    if(nx.err)return num(0);
    Value p=series(m);if(nx.err)return num(0);
    for(int i=0;i<m;i++){
        Complex z=amplitudes[i];
        data(p)[i]=rounded((z.re*z.re+z.im*z.im)*1e8)/1e8;
    }
    return p;
}
