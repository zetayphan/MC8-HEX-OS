typedef struct {int cut,chord,free,n;double lo,hi,extent;} Section;
static Section section(void){
    Plane *p=w->rotation+w->dim;
    Section s={p->sliced?p->cut:-1,-1,w->dim-p->sliced,0,-1e8,1e8,1};
    if(s.cut>=0)for(int i=0;i<2;i++){
        int a=i?p->c:p->a,b=i?p->d:p->b;
        if(a<0||(a!=s.cut&&b!=s.cut))continue;
        double t=i?p->phi:p->theta,c=cosine(t),sn=sine(t);
        s.chord=s.cut==a?b:a;s.extent=__builtin_fabs(c)+__builtin_fabs(sn);
        for(int j=0;j<2;j++){
            double u=j?-sn:c,v=j?c:sn;
            if(s.cut==b){double q=u;u=v;v=q;}
            if(__builtin_fabs(v)<1e-10)continue;
            double x=(-1-u*p->offset)/v,y=(1-u*p->offset)/v;
            s.lo=max(s.lo,min(x,y));s.hi=min(s.hi,max(x,y));
        }
    }
    if(s.cut>=0&&__builtin_fabs(p->offset)>s.extent+1e-10)return s;
    if(s.hi-s.lo<1e-10)s.free--;
    s.n=1<<s.free;return s;
}
static void vertex(const Section *s,int id,double u[10]){
    Plane *p=w->rotation+w->dim;
    int mask=1;
    for(int j=0;j<w->dim;j++){
        if(j==s->cut)u[j]=p->offset;
        else if(j==s->chord&&s->hi-s->lo<1e-10)u[j]=(s->lo+s->hi)*.5;
        else {
            u[j]=j==s->chord?(id&mask?s->hi:s->lo):(id&mask?1:-1);
            mask<<=1;
        }
    }
    for(int i=0;i<2;i++){
        int a=i?p->c:p->a,b=i?p->d:p->b;
        if(a<0||a==s->cut||b==s->cut)continue;
        double t=i?p->phi:p->theta,c=cosine(t),sn=sine(t),x=u[a],y=u[b];
        u[a]=c*x-sn*y;u[b]=sn*x+c*y;
    }
}
static void project_vertex(double u[10],double xyz[3]){
    AX xyz[k]=u[k];
    for(int j=4;j<w->dim;j++){
        double z=(j-6.5)/3.,r=.37*root(1-z*z)*u[j];
        xyz[0]+=r*cosine((j-3)*2.39996323);xyz[1]+=r*sine((j-3)*2.39996323);
        xyz[2]+=.37*z*u[j];
    }
    if(w->dim<4||w->projection==1)return;
    double scale=w->depth/(w->depth-u[3]);
    if(w->projection==2){
        double norm=0;for(int j=0;j<w->dim;j++)norm+=sq(u[j]);
        scale=root(w->dim)/max(1e-10,root(norm)-u[3]);
    }
    AX xyz[k]*=scale;
}
