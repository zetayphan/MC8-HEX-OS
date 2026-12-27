/* Port of the numerical endpoints from server_native.py and alpha3_science.py.
 * All functions accept HexLang values. No parser evaluates free-form formulas. */
static Value bad(const char *msg){fail(msg);return num(0);}
static Value matrix(unsigned rows,unsigned cols){
    if(rows<1||rows>8||cols<1||cols>8)return bad("Matrix dimensions 1..8");
    Value v=series(rows*cols);
    if(!nx.err){v.type=MATRIX;v.rows=rows;v.cols=cols;}
    return v;
}
#include "nexus_values.inc"
static Value container(Value *v,unsigned n,unsigned kind){
    if(n>LEN(nx.items)-nx.nitems)return bad("Container arena full");
    Value r={.type=kind,.start=nx.nitems};
    for(unsigned j=0;j<n;j++){
        if(kind==DICT){
            if(v[j].type!=TEXT&&v[j].type!=NUMBER&&v[j].type!=BOOL)return bad("Invalid key");
            int id=nx_dict_index(r,v[j]);
            if(nx.err)return num(0);
            if(id>=0){nx.items[id]=v[++j];continue;}
            nx.items[nx.nitems++]=v[j++];
        }
        nx.items[nx.nitems++]=v[j];r.size++;
    }
    return r;
}
static Value literal(Value *v,unsigned n){
    if(n){
        int numeric=1,rectangular=n<=8&&v[0].type==SERIES&&v[0].size&&v[0].size<=8;
        for(unsigned i=0;i<n;i++){
            numeric&=v[i].type==NUMBER;
            rectangular&=v[i].type==SERIES&&v[i].size==v[0].size;
        }
        if(!numeric&&!rectangular)return container(v,n,MIXED);
    }
    if(n&&v[0].type==SERIES){
        unsigned cols=v[0].size;
        Value out=matrix(n,cols);if(nx.err)return num(0);
        for(unsigned i=0;i<n;i++){
            if(v[i].type!=SERIES||v[i].size!=cols)return bad("Jagged matrix");
            for(unsigned j=0;j<cols;j++)data(out)[i*cols+j]=data(v[i])[j];
        }
        return out;
    }
    Value out=series(n);if(nx.err)return num(0);
    for(unsigned i=0;i<n;i++)data(out)[i]=scalar(v[i]);
    return out;
}
static void swap_rows(double *a,unsigned i,unsigned j,unsigned n){
    for(unsigned k=0;k<n;k++){double tmp=a[i*n+k];a[i*n+k]=a[j*n+k];a[j*n+k]=tmp;}
}
static Value matrix_fn(const char *name,Value *args,unsigned argc){
    Value a=args[0],out;
    unsigned m=a.rows,n=a.cols;
    double *x=data(a);
    if(!charge(10*m*n*n))return num(0);
    if(IS("multiply")||IS("addmat")){
        if(argc!=2||args[1].type!=MATRIX)return bad("Provide two matrices");
        Value b=args[1];double *y=data(b);unsigned w=b.cols;
        if(IS("addmat")){
            if(b.rows!=m||w!=n)return bad("Matrix dimensions differ");
            out=matrix(m,n);if(nx.err)return num(0);
            for(unsigned i=0;i<m*n;i++)data(out)[i]=checked(x[i]+y[i]);
        }else{
            if(n!=b.rows)return bad("Matrix dimensions incompatible");
            out=matrix(m,w);if(nx.err)return num(0);
            for(unsigned i=0;i<m;i++)for(unsigned j=0;j<w;j++){
                double v=0;
                for(unsigned k=0;k<n;k++)v+=x[i*n+k]*y[k*w+j];
                data(out)[i*w+j]=checked(v);
            }
        }
        return out;
    }
    if(argc!=1)return bad("Expected one matrix");
    if(IS("transpose")){
        out=matrix(n,m);if(nx.err)return num(0);
        for(unsigned i=0;i<m;i++)for(unsigned j=0;j<n;j++)data(out)[j*m+i]=x[i*n+j];
        return out;
    }
    if(m!=n)return bad("Expected square matrix");
    if(IS("eigenvalues")){
        if(n!=2)return bad("Use a 2 by 2 matrix");
        double h=(x[0]+x[3])/2,d=h*h-(x[0]*x[3]-x[1]*x[2]),r=root(mag(d));
        if(d>=0){out=series(2);if(!nx.err){data(out)[0]=checked(h+r);data(out)[1]=checked(h-r);}}
        else{out=matrix(2,2);if(!nx.err){
            data(out)[0]=data(out)[2]=h;data(out)[1]=checked(r);data(out)[3]=checked(-r);}}
        return out;
    }
    int determinant=IS("determinant"),invert=IS("inverse");
    if(!determinant&&!invert&&!IS("lower")&&!IS("upper")&&!IS("permutation"))
        return bad("Unknown matrix operation");
    double upper[64],lower[64],inverse[64],perm[8],det=1;
    for(unsigned i=0;i<n;i++){
        perm[i]=i;
        for(unsigned j=0;j<n;j++){
            unsigned k=i*n+j;upper[k]=x[k];lower[k]=inverse[k]=(i==j);
        }
    }
    for(unsigned k=0;k<n;k++){
        unsigned p=k;
        for(unsigned i=k+1;i<n;i++)if(mag(upper[i*n+k])>mag(upper[p*n+k]))p=i;
        if(mag(upper[p*n+k])<1e-12)return determinant?num(0):bad("Singular matrix");
        if(p!=k){
            swap_rows(upper,k,p,n);swap_rows(inverse,k,p,n);
            for(unsigned j=0;j<k;j++){
                double t=lower[k*n+j];lower[k*n+j]=lower[p*n+j];lower[p*n+j]=t;
            }
            double t=perm[k];perm[k]=perm[p];perm[p]=t;det=-det;
        }
        double pivot=upper[k*n+k];det*=pivot;
        for(unsigned i=0;i<n;i++){
            if(i==k||(!invert&&i<k))continue;
            double f=upper[i*n+k]/pivot;
            lower[i*n+k]=f;
            for(unsigned j=0;j<n;j++){
                upper[i*n+j]-=f*upper[k*n+j];
                inverse[i*n+j]-=f*inverse[k*n+j];
            }
            upper[i*n+k]=0;
        }
    }
    if(determinant)return num(det);
    if(IS("permutation")){
        out=series(n);if(!nx.err)for(unsigned i=0;i<n;i++)data(out)[i]=perm[i];return out;
    }
    out=matrix(n,n);if(nx.err)return num(0);
    int lo=IS("lower");
    for(unsigned k=0;k<n*n;k++)
        data(out)[k]=checked(invert?inverse[k]/upper[(k/n)*(n+1)]:lo?lower[k]:upper[k]);
    return out;
}
static double poly(const double *a,unsigned n,double x){
    double r=0;while(n)r=r*x+a[--n];return r;
}
static Value numerical(const char *name,Value *v,unsigned argc){
    unsigned n=v[0].size;double *a=data(v[0]);
    if(!n||n>12||argc!=(unsigned)(2+(IS("integrate")||IS("root_find"))))
        return bad("Polynomial coefficients or argument count");
    double x=scalar(v[1]),y=argc==3?scalar(v[2]):0;
    if(mag(x)>10000||mag(y)>10000)return bad("Bounds exceed 10000");
    if(IS("evaluate"))return num(poly(a,n,x));
    if(IS("differentiate")){
        double h=1e-4*(mag(x)>1?mag(x):1);
        return num((poly(a,n,x+h)-poly(a,n,x-h))/(2*h));
    }
    if(IS("integrate")){
        if(!charge(1000*n))return num(0);
        double h=(y-x)/1000,r=poly(a,n,x)+poly(a,n,y);
        for(unsigned i=1;i<1000;i++)r+=(i%2?4:2)*poly(a,n,x+i*h);
        return num(h*r/3);
    }
    if(!charge(100*n))return num(0);
    double fx=poly(a,n,x),fy=poly(a,n,y);
    if(x>=y||fx*fy>0)return bad("Root interval must bracket zero");
    if(!fx)return num(x);
    if(!fy)return num(y);
    for(unsigned i=0;i<100;i++){
        double mid=(x+y)*.5,u=poly(a,n,mid);
        if(mag(u)<1e-11||y-x<1e-10)return num(mid);
        if(fx*u<=0)y=mid;
        else{x=mid;fx=u;}
    }
    return num((x+y)*.5);
}
static Value fit_curve(unsigned degree,Value *args,unsigned argc){
    unsigned n=args[0].size,d=degree+1;
    if(argc!=2||args[1].type!=SERIES||args[1].size!=n||n<d||n>200)
        return bad("Expected paired data sets");
    if(!charge(n*20))return num(0);
    double *x=data(args[0]),*y=data(args[1]),mx=total(x,n)/n,my=total(y,n)/n,scale=0;
    for(unsigned i=0;i<n;i++)if(mag(x[i]-mx)>scale)scale=mag(x[i]-mx);
    if(scale<1e-12)return bad("Constant X");
    double z[4][5]={{0}};
    for(unsigned i=0;i<n;i++){
        double u=(x[i]-mx)/scale,p[7]={1};
        for(unsigned j=1;j<=2*degree;j++)p[j]=p[j-1]*u;
        for(unsigned j=0;j<d;j++){
            for(unsigned k=0;k<d;k++)z[j][k]+=p[j+k];
            z[j][d]+=y[i]*p[j];
        }
    }
    for(unsigned k=0;k<d;k++){
        unsigned pivot=k;
        for(unsigned j=k+1;j<d;j++)if(mag(z[j][k])>mag(z[pivot][k]))pivot=j;
        if(mag(z[pivot][k])<1e-12)return bad("More distinct X values needed");
        for(unsigned j=k;j<=d;j++){double t=z[k][j];z[k][j]=z[pivot][j];z[pivot][j]=t;}
        double div=z[k][k];for(unsigned j=k;j<=d;j++)z[k][j]/=div;
        for(unsigned i=0;i<d;i++)if(i!=k){
            double f=z[i][k];for(unsigned j=k;j<=d;j++)z[i][j]-=f*z[k][j];
        }
    }
    double coeff[4]={0},v[4]={0},u[4]={1},err=0,var=0;
    for(unsigned j=0;j<d;j++){
        coeff[j]=z[j][d];
        for(unsigned k=0;k<=j;k++)v[k]+=u[k]*coeff[j];
        if(j+1<d){
            for(unsigned k=j+1;k;k--)u[k]=(u[k-1]-mx*u[k])/scale;
            u[0]*=-mx/scale;
        }
    }
    for(unsigned i=0;i<n;i++){
        double e=y[i]-poly(coeff,d,(x[i]-mx)/scale);err+=e*e;var+=(y[i]-my)*(y[i]-my);
    }
    Value out=series(d+1);if(nx.err)return num(0);
    for(unsigned i=0;i<d;i++)data(out)[i]=checked(v[degree-i]);
    data(out)[d]=checked(var<1e-15?err<1e-12:err>var?0:1-err/var);
    return out;
}
static Value simulation(const char *name,Value *v,unsigned argc){
    double t[5]={0};for(unsigned i=0;i<argc&&i<5;i++)t[i]=scalar(v[i]);
    double a=t[0],b=t[1],c=t[2],d=t[3],e=t[4];
    if(nx.err||!charge(500))return num(0);
    if(IS("ode")){
        if(argc!=4||mag(a)>20||mag(b)>100||mag(c)>1000||d<=0||d>20)
            return bad("ode(a,b,y0,duration)");
        Value out=series(41);if(nx.err)return num(0);
        double dt=d/200,y=c;
        data(out)[0]=c;
        for(unsigned i=1;i<=200&&!nx.err;i++){
            double k1=a*y+b,k2=a*(y+dt*k1/2)+b,k3=a*(y+dt*k2/2)+b,k4=a*(y+dt*k3)+b;
            y=checked(y+dt*(k1+2*k2+2*k3+k4)/6);
            if(i%5==0)data(out)[i/5]=y;
        }
        return out;
    }
    if(IS("projectile")||IS("flight")){
        if(argc!=3||a<=0||a>500||b<0||b>90||c<=0||c>100)return bad("projectile(speed,angle,g)");
        double vy=a*sine(b*PI/180),vx=a*cosine(b*PI/180),time=checked(2*vy/c);
        if(IS("flight")){
            Value out=series(3);if(nx.err)return num(0);
            data(out)[0]=time;data(out)[1]=checked(vx*time);data(out)[2]=checked(vy*vy/(2*c));
            return out;
        }
        Value out=series(101);if(nx.err)return num(0);
        for(unsigned j=0;j<=100;j++){
            double time_j=time*j/100,y=vy*time_j-c*time_j*time_j*.5;
            data(out)[j]=checked(y>0?y:0);
        }
        return out;
    }
    if(IS("pendulum")){
        if(argc!=4||a<.1||a>100||b<=0||b>100||mag(c)>170||d<0||d>2)
            return bad("pendulum(length,g,angle,damping)");
        Value out=series(400);if(nx.err)return num(0);
        double angle=c*PI/180,speed=0;
        for(int i=0;i<400;i++){
            data(out)[i]=angle*180/PI;
            speed+=(-b/a*sine(angle)-d*speed)*.025;angle+=speed*.025;
        }
        return out;
    }
    if(argc!=5||a<=0||a>100||b<0||b>10||c<=0||c>100||mag(d)>100||mag(e)>100)
        return bad("oscillator(k,damping,mass,x,v)");
    Value out=series(200);if(nx.err)return num(0);
    for(int i=0;i<200&&!nx.err;i++){
        data(out)[i]=d;double acc=(-a*d-b*e)/c;e=checked(e+acc*.025);d=checked(d+e*.025);
    }
    return out;
}
static Value distribution(Value *args,unsigned argc){
    if(argc!=2||args[0].size<2||args[0].size>500)return bad("histogram(values,bins)");
    unsigned bins=whole(args[1],2,30),n=args[0].size;
    if(!charge(n))return num(0);
    double *x=data(args[0]),min=x[0],max=x[0];
    for(unsigned i=1;i<n;i++){if(x[i]<min)min=x[i];if(x[i]>max)max=x[i];}
    double width=max>min?(max-min)/bins:1;
    Value r=series(bins);if(nx.err)return num(0);
    for(unsigned i=0;i<bins;i++)data(r)[i]=0;
    for(unsigned i=0;i<n;i++){
        double u=width?(x[i]-min)/width:0;
        unsigned k=u>=bins?bins-1:(unsigned)u;data(r)[k]++;
    }
    return r;
}
static Value grover(Value *args,unsigned argc){
    if(argc!=2&&argc!=3)return bad("grover(qubits,target[,iterations])");
    int n=whole(args[0],1,5),m=1<<n,target=whole(args[1],0,m-1);
    int reps=argc==3?whole(args[2],0,30):(int)rounded(PI*root(m)/4-.5);
    Value r=series(m);if(nx.err||!charge(reps*m))return num(0);
    double *x=data(r);
    for(int i=0;i<m;i++)x[i]=1/root(m);
    for(int t=0;t<reps;t++){
        x[target]=-x[target];double twice=2*total(x,m)/m;
        for(int i=0;i<m;i++)x[i]=twice-x[i];
    }
    for(int i=0;i<m;i++)x[i]*=x[i];
    return r;
}
