/* The three built-in Code Lab workloads. Timings are timestamp counter
   deltas rather than estimates based on an assumed processor frequency. */
static const char *const templates[]={"sort","search","aggregate"};
static inline uint64_t cycles(void){
    unsigned lo,hi;
    __asm__ volatile("lfence; rdtsc; lfence":"=a"(lo),"=d"(hi)::"memory");
    return ((uint64_t)hi<<32)|lo;
}
static void sift(unsigned *a,int k,int n){
    unsigned x=a[k];
    while(2*k+1<n){
        int b=k*2+1;
        if(b+1<n&&a[b+1]>a[b])b++;
        if(x>=a[b])break;
        a[k]=a[b];k=b;
    }
    a[k]=x;
}
static void heapsort(unsigned *a,int n){
    for(int k=n/2-1;k>=0;k--)sift(a,k,n);
    for(int k=n-1;k>0;k--){unsigned v=a[k];a[k]=a[0];a[0]=v;sift(a,0,k);}
}
static void mergesort(unsigned *a,unsigned *tmp,int n){
    for(int size=1;size<n;size*=2){
        for(int lo=0;lo<n;lo+=size*2){
            int mid=min(lo+size,n),end=min(lo+2*size,n),l=lo,r=mid;
            for(int k=lo;k<end;k++)tmp[k]=(l<mid&&(r==end||a[l]<=a[r]))?a[l++]:a[r++];
        }
        copy(a,tmp,n*sizeof *a);
    }
}
static uint64_t pairsum(unsigned *a,int n){
    if(n>32)return pairsum(a,n/2)+pairsum(a+n/2,n-n/2);
    uint64_t v=0;for(int i=0;i<n;i++)v+=a[i];return v;
}
static uint64_t benchmark(unsigned kind,int n,int candidate){
    unsigned *a=work.code.input,t=a[n/2];
    if(!kind){
        unsigned *b=work.code.result[candidate];copy(b,a,n*sizeof *a);
        if(candidate)mergesort(b,work.code.tmp,n);else heapsort(b,n);
        return b[n/2];
    }
    if(kind==1){
        if(!candidate){for(int i=0;i<n;i++)if(a[i]==t)return i;return (uint64_t)-1;}
        int lo=0,hi=n;
        while(lo<hi){int mid=(lo+hi)/2;if(a[mid]<t)lo=mid+1;else hi=mid;}
        return lo<n&&a[lo]==t?(uint64_t)lo:(uint64_t)-1;
    }
    if(candidate)return pairsum(a,n);
    uint64_t total=0;for(int i=0;i<n;i++)total+=a[i];return total;
}
static void code_report(const CodeResult *r){
    for(unsigned i=0;i<40;i++)if(r==w->code+i&&w->log.timing[i].external){
        const Timing *timing=w->log.timing+i;
        print(templates[r->kind]);num("  n=",r->n);print(timing->equivalent?"  Equivalent":"  Different");nl();
        real("ms  baseline ",timing->ms[0]);real("  candidate ",timing->ms[1]);nl();
        return;
    }
    print(templates[r->kind]);num("  n=",r->n);num("  result ",r->value);nl();
    num("TSC  baseline ",r->elapsed[0]);num("  candidate ",r->elapsed[1]);nl();
}
static int do_benchmark(unsigned kind,int size,CodeResult *out);
static int code_lab(char **a,int n){
    if(n==2){
        if(toggle(a[1])>=0){w->code_on=toggle(a[1]);print(w->code_on?"Code enabled\n":"Code disabled\n");return 1;}
        if(EQ(a[1],"reset")){w->runs=0;print("Code history reset\n");return 1;}
        if(EQ(a[1],"status")||EQ(a[1],"history")){
            num("Completed benchmarks ",w->runs);nl();
            unsigned amount=min(w->runs,EQ(a[1],"history")?40:1);
            for(unsigned i=amount;i;i--)code_report(&w->code[(w->runs-i)%40]);
            return 1;
        }
        if(EQ(a[1],"templates")){
            print("sort       heap vs merge\nsearch     linear vs binary\naggregate  linear vs pairwise\n");return 1;
        }
    }
    if(!RANGE(n,3,4)||!EQ(a[1],"sync"))return 0;
    if(!w->code_on){print("Enable with code on\n");return 1;}
    int kind=FIND(a[2],templates),size=n==4?integer(a[3]):512;
    if(kind<0||!RANGE(size,8,4096))return 0;
    CodeResult r;if(!do_benchmark(kind,size,&r))return 0;
    unsigned reps=size<=1024?20:5;
    w->log.timing[w->runs%40]=(Timing){0};w->code[w->runs++%40]=r;print("Matching results");num("  repetitions ",reps);nl();
    code_report(&r);
    return 1;
}

static int do_benchmark(unsigned kind,int size,CodeResult *out){
    seed(&seed_stream,42);
    for(int i=0;i<size;i++){
        unsigned v;do{v=draw(&seed_stream)>>12;}while(v>=1000000);
        work.code.input[i]=v;
    }
    if(kind==1)heapsort(work.code.input,size);
    unsigned reps=size<=1024?20:5;
    CodeResult r={.kind=kind,.n=size};
    for(int alt=0;alt<2;alt++){
        volatile uint64_t result=0;
        uint64_t begin=cycles();
        for(unsigned rep=0;rep<reps;rep++)result=benchmark(kind,size,alt);
        r.elapsed[alt]=(cycles()-begin)/reps;
        if(alt&&r.value!=result)return 0;
        r.value=result;
    }
    if(!kind)for(int i=0;i<size;i++)if(work.code.result[0][i]!=work.code.result[1][i])return 0;
    *out=r;return 1;
}
