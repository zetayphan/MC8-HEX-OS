#include "asm18.h"
#include "kernel.h"
#include "native.h"
#include "m11.h"
static int arg18(const char *s,unsigned *out,unsigned reg){
    if(reg){if(s[0]!='R'||s[1]<'0'||s[1]>'7'||s[2])return 0;*out=s[1]-'0';return 1;}
    unsigned neg=*s=='-';s+=neg;
    unsigned base=10,value=0;
    if(s[0]=='0'&&s[1]=='X'){s+=2;base=16;}
    if(!*s)return 0;
    for(;*s;s++){
        unsigned d=*s>='0'&&*s<='9'?*s-'0':*s>='A'&&*s<='F'?*s-'A'+10:99;
        if(d>=base||value>(0xffffffffu-d)/base)return 0;
        value=value*base+d;
    }
    *out=neg?0u-value:value;return 1;
}
enum {ASM18_MOV,ASM18_ADD,ASM18_MUL,ASM18_SUB,ASM18_XOR,ASM18_AND,ASM18_READ,ASM18_PULSE,ASM18_STEP,ASM18_STUDIO,ASM18_TERM,ASM18_LAB,ASM18_COPY,ASM18_SUM,ASM18_OR,ASM18_DIV,ASM18_MOD,ASM18_SHL,ASM18_SHR};
int assemble18(struct program18 *p,const char *s){
    static const char *const names[]={"MOV","ADD","MUL","SUB","XOR","AND","READ","PULSE","STEP","STUDIO","TERM","LAB","COPY","SUM","OR","DIV","MOD","SHL","SHR"};
    p->count=p->errline=0;p->error=0;unsigned ticks=0;
    while(*s){
        unsigned n=0;char part[4][18]={{0}};p->errline++;
        while(*s&&*s!='\n'&&*s!=';'){
            if(*s==' '||*s=='\t'||*s=='\r'||*s==','){s++;continue;}
            if(n==4){p->error="Too many operands";return 0;}
            unsigned k=0;
            while(*s&&*s!=' '&&*s!='\n'&&*s!=','&&*s!='\t'&&*s!='\r'&&*s!=';'){
                if(k==17){p->error="Operand too long";return 0;}
                char c=*s++;part[n][k++]=c>='a'&&c<='z'?c-32:c;
            }
            n++;
        }
        while(*s&&*s!='\n')s++;
        if(*s)s++;
        if(!n)continue;
        unsigned op=0,a=0,b=0,c=0;
        unsigned total=sizeof names/sizeof *names;
        while(op<total&&!str_eq(names[op],part[0]))op++;
        if(op>=total){p->error="Unknown instruction";return 0;}
        if(p->count==256){p->error="256 instruction limit";return 0;}
        int triple=op==ASM18_PULSE||op==ASM18_READ;
        if(n!=(op==ASM18_STEP?2:triple?4:3)||!arg18(part[1],&a,op!=ASM18_STEP&&op!=ASM18_PULSE)||
           (n>=3&&!arg18(part[2],&b,op==ASM18_COPY||op==ASM18_SUM))||
           (n==4&&!arg18(part[3],&c,op==ASM18_PULSE))){
            p->error="Check operands and registers R0 to R7";return 0;
        }
        if((op==ASM18_READ&&(b>=M11_NODES||c>=M11_COMPONENTS))||
           (op==ASM18_PULSE&&(a>=M11_NODES||b>=M11_COMPONENTS))||
           (op>=ASM18_STUDIO&&op<=ASM18_LAB&&b>=512)||
           (op==ASM18_STEP&&(a==0||a>1024))){p->error="Address or tick count out of range";return 0;}
        if((op==ASM18_DIV||op==ASM18_MOD)&&!b){p->error="Divisor must be nonzero";return 0;}
        if((op==ASM18_SHL||op==ASM18_SHR)&&b>31){p->error="Shift must be 0 to 31";return 0;}
        ticks+=op==ASM18_PULSE?1:op==ASM18_STEP?a:0;
        if(ticks>2048){p->error="Use 2048 ticks or fewer per run";return 0;}
        p->ops[p->count++]=(struct op18){op,a,b,c,p->errline};
    }
    if(!p->count){p->error="Empty program";return 0;}
    return 1;
}
void execute18(const struct op18 *i,uint32_t *r){
    unsigned a=i->a,b=i->b,c=i->c;
    switch(i->code){
        case ASM18_MOV:r[a]=b;break;
        case ASM18_ADD:r[a]+=b;break;
        case ASM18_MUL:r[a]*=b;break;
        case ASM18_SUB:r[a]-=b;break;
        case ASM18_XOR:r[a]^=b;break;
        case ASM18_AND:r[a]&=b;break;
        case ASM18_OR:r[a]|=b;break;
        case ASM18_DIV:r[a]/=b;break;
        case ASM18_MOD:r[a]%=b;break;
        case ASM18_SHL:r[a]<<=b;break;
        case ASM18_SHR:r[a]>>=b;break;
        case ASM18_READ:r[a]=m11_read(b*M11_COMPONENTS+c);break;
        case ASM18_PULSE:m11_event(a,b,(int32_t)r[c]);break;
        case ASM18_STEP:m11_advance(a);break;
        case ASM18_STUDIO:case ASM18_TERM:case ASM18_LAB:r[a]=lattice_cell(i->code-ASM18_STUDIO,b);break;
        case ASM18_COPY:r[a]=r[b];break;
        case ASM18_SUM:r[a]+=r[b];break;
    }
}
