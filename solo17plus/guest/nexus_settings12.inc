/* The original HEX-SETTINGS-12 exchange excludes chat, credentials and
   recovery copies. Only allowlisted fields survive a round trip. */
typedef struct {
    unsigned font,numbers,indent,theme,accent,home,interval,api,visible,advanced,tall,compact;
} Settings12;
static const char *const themes12[]={"dark","light"};
static const char *const accents12[]={"violet","blue","mint","amber"};
static const char *const homes12[]={"home","studio","files","terminal","assistant","research","quantum","blocks","automation","system","explorer","plugins"};
static const char *const api12[]={"flows","routes"};
static Settings12 settings12={.font=12,.numbers=1,.indent=2,.visible=1,.advanced=1};
static int plan_read(const char *,Span *);
static int setting_choice12(const char *s,const char *const *names,unsigned count,unsigned *v){
    for(unsigned j=0;j<count;j++)if(str_eq(s,names[j])){*v=j;return 1;}
    return 0;
}
static int setting_apply12(Settings12 *cfg,const char *name,const char *value,unsigned kind){
    if(kind==1){
        if(str_eq(name,"theme"))return setting_choice12(value,themes12,LEN(themes12),&cfg->theme);
        if(str_eq(name,"accent"))return setting_choice12(value,accents12,LEN(accents12),&cfg->accent);
        if(str_eq(name,"home"))return setting_choice12(value,homes12,LEN(homes12),&cfg->home);
        if(str_eq(name,"apiStart"))return setting_choice12(value,api12,LEN(api12),&cfg->api);
    }else if(kind==2){
        int v=parse_num(&value);if(v<0||*value)return 0;
        if(str_eq(name,"font")&&((v>=12&&v<=16)||v==18||v==20||v==22))cfg->font=v;
        else if(str_eq(name,"indent")&&(v==2||v==4))cfg->indent=v;
        else if(str_eq(name,"interval")&&(!v||v==15||v==30||v==60))cfg->interval=v;
        else return 0;
        return 1;
    }else if(kind==3){
        unsigned v=str_eq(value,"true")||str_eq(value,"on");
        if(!v&&!str_eq(value,"false")&&!str_eq(value,"off"))return 0;
        if(str_eq(name,"numbers"))cfg->numbers=v;
        else if(str_eq(name,"apiVisible"))cfg->visible=v;
        else if(str_eq(name,"advanced"))cfg->advanced=v;
        else if(str_eq(name,"tall"))cfg->tall=v;
        else return 0;
        return 1;
    }
    return 0;
}
static int settings_load12(Settings12 *cfg,const char *path){
    Span root,keys,k,v;
    if(!plan_read(path,&root)||!jmatch(jfind(root,"format"),"HEX-SETTINGS-12"))return 0;
    keys=jfind(root,"settings");
    if(!keys.p||*keys.p!='{')return 0;
    const char *cursor=0;unsigned found=0,items=0;
    while(jnext(keys,&cursor,&k,&v)){
        if(++items>128)return 0;
        char name[24],value[32];
        if(!jcopy(k,name,sizeof name))continue;
        if(*v.p=='"'){
            if(jcopy(v,value,sizeof value))found|=setting_apply12(cfg,name,value,1);
        }else if(*v.p=='t'||*v.p=='f')found|=setting_apply12(cfg,name,*v.p=='t'?"true":"false",3);
        else if(v.end-v.p<10&&digit(*v.p)){
            memcpy(value,v.p,v.end-v.p);value[v.end-v.p]=0;
            found|=setting_apply12(cfg,name,value,2);
        }
    }
    Span tiny=jfind(root,"compact");
    if(tiny.p&&(*tiny.p=='t'||*tiny.p=='f'))cfg->compact=*tiny.p=='t';
    return found;
}
static void settings_export12(const char *path){
    Settings12 p=settings12;
    if(indent_width!=2&&indent_width!=4){print("Select editor indent 2 or 4 before V12 export\n");return;}
    archive_doc.size=archive_doc.error=0;
    aws("{\"format\":\"HEX-SETTINGS-12\",\"settings\":{\"font\":");awn(p.font);
    aws(",\"numbers\":");aws(p.numbers?"true":"false");
    aws(",\"indent\":");awn(indent_width);
    aws(",\"theme\":");awq(themes12[p.theme]);aws(",\"accent\":");awq(accents12[p.accent]);
    aws(",\"home\":");awq(homes12[p.home]);aws(",\"interval\":");awn(p.interval);
    aws(",\"apiStart\":");awq(api12[p.api]);aws(",\"apiVisible\":");aws(p.visible?"true":"false");
    aws(",\"advanced\":");aws(p.advanced?"true":"false");aws(",\"tall\":");aws(p.tall?"true":"false");
    aws("},\"compact\":");aws(p.compact?"true":"false");awc('}');
    plan_write(path);
}
static int settings_command12(const char *line){
    const char *a=prefix(line,"prefs"),*path;if(!a)return 0;
    Settings12 p=settings12;p.indent=indent_width;
    if((path=prefix(a,"export"))){settings_export12(path);return 1;}
    if((path=prefix(a,"import"))){
        if(!settings_load12(&p,path)){print("Invalid or empty HEX-SETTINGS-12 file. No changes\n");return 1;}
    }else if(str_eq(a,"reset")){
        p.font=12;p.numbers=1;p.indent=2;p.theme=p.accent=0;
    }else if(*a){
        char name[24];unsigned n=0;
        while(*a&&*a!=' '&&n<sizeof name-1)name[n++]=*a++;
        name[n]=0;a=spaces(a);
        if(!setting_apply12(&p,name,a,1)&&!setting_apply12(&p,name,a,2)&&!setting_apply12(&p,name,a,3)){
            print("prefs theme dark|light   prefs numbers on|off\nprefs accent violet|blue|mint|amber\nprefs font 12..16|18|20|22   prefs indent 2|4\nprefs reset   prefs import FILE   prefs export FILE\n");
            return 1;
        }
    }
    if(!p.visible&&p.home==10)p.home=0;
    settings12=p;indent_width=p.indent;
    print("Editor ");print(themes12[p.theme]);putc(' ');print(accents12[p.accent]);print("  font ");print_num(p.font);
    print("  indent ");print_num(indent_width);print(p.numbers?"  numbers on\n":"  numbers off\n");
    return 1;
}
static int font_scale12(void){return settings12.font>=18?2:1;}
static int gutter12(void){return settings12.numbers?46:9;}
static int line_height12(void){return settings12.font;}
