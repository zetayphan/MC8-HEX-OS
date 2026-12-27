/* Linux harness for actual x64 guest object code and the Solo device loop.
   Simulate only the Windows APIs and message pump, never replace the guest. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define WIN __attribute__((ms_abi))
extern WIN void entry(void),vm_request_stop(void),vm_backup(void);
extern WIN void vm_mouse(int,int,int);
extern WIN void vm_key(unsigned char);
extern WIN unsigned vm_frame(void);
extern WIN unsigned *vm_pixels(void);
extern void Sleep(unsigned);
static int first=1;
void test_put_byte(unsigned char c){if(c!='\r')putchar(c);}
static void type(const char *s){
    static const char plain[]="1234567890-=qwertyuiop[]asdfghjkl;'x\\zxcvbnm,./ \n";
    static const char shift[]="!@#$%^&*()_+QWERTYUIOP{}ASDFGHJKL:\"X|ZXCVBNM<>? \n";
    static const unsigned char keys[]={2,3,4,5,6,7,8,9,10,11,12,13,16,17,18,19,20,21,22,23,24,25,26,27,30,31,32,33,34,35,36,37,38,39,40,41,43,44,45,46,47,48,49,50,51,52,53,57,28};
    while(*s){
        int c=*s++;const char *p=strchr(plain,c);int mod=!p;
        if(mod){p=strchr(shift,c);assert(p);vm_key(42);}
        unsigned k=c=='x'||c=='X'?45:keys[p-(mod?shift:plain)];
        vm_key(k);vm_key(k|128);if(mod)vm_key(170);
    }
}
static void image(unsigned id){
    char name[64];snprintf(name,sizeof name,"screen%u.bgra",id);
    FILE *f=fopen(name,"wb");assert(f);
    extern WIN unsigned vm_dims18(void);
    unsigned *pixels=vm_pixels();unsigned d=vm_dims18(),n=(d>>16)*(d&65535);
    assert(fwrite(pixels,4,n,f)==n);
    assert(fclose(f)==0);
}
void test_step(void){
    static int delay=0;
    if(first){
        first=0;
        assert(vm_frame()>0);
        unsigned *fb=vm_pixels();
        assert(fb[0]&&fb[99239]);
        /* Exercise the public controls. There is no alternate guest build. */
        const char *mode=getenv("MC8_TEST_TOOLS");
        if(mode&&(!strcmp(mode,"widgets")||!strcmp(mode,"expanded"))){
            vm_key(29);vm_key(56);type("r");vm_key(184);vm_key(157);
            if(!strcmp(mode,"widgets")){
                vm_key(15);vm_key(143);vm_key(15);vm_key(143);
            }
            type("\n");return;
        }
    }
    if(delay){delay--;return;}
    char cmd[1040];
    if(!fgets(cmd,sizeof cmd,stdin)){vm_request_stop();return;}
    if(cmd[0]!=':'){type(cmd);return;}
    /* Text without Return, held Control, menu shortcuts and Escape.
       Like physical input, every editing action enters via the PS/2 queue. */
    if(cmd[1]=='t'||cmd[1]=='c'||cmd[1]=='g'){
        assert(cmd[2]==' ');
        char *keys=cmd+3;
        keys[strcspn(keys,"\r\n")]=0;
        if(cmd[1]=='g'){
            assert(keys[0]>='a'&&keys[0]<='z'&&!keys[1]);
            vm_key(0x1d);vm_key(0x38);type(keys);vm_key(0xb8);vm_key(0x9d);
        }else if(cmd[1]=='c'){
            vm_key(29);
            type(!strcmp(keys,"ENTER")?"\n":keys);
            vm_key(157);
        }else type(keys);
        return;
    }
    if(cmd[1]=='p'){vm_key(29);vm_key(42);type(cmd[2]=='c'?"c":"v");vm_key(170);vm_key(157);return;}
    if(cmd[1]=='k'){
        unsigned i=atoi(cmd+2);assert(i>=1&&i<=12);if(i>=11){vm_key(0x57+i-11);vm_key(0xd7+i-11);return;}
        vm_key(0x3a+i);vm_key(0xba+i);return;
    }
    if(cmd[1]=='e'){vm_key(1);vm_key(129);return;}
    if(cmd[1]=='f')image(atoi(cmd+2));
    if(cmd[1]=='m'){int x,y,b;assert(sscanf(cmd+2,"%d%d%d",&x,&y,&b)==3);vm_mouse(x,y,b);}
    if(cmd[1]=='a'){int i=atoi(cmd+2);assert(i>=1&&i<=6);vm_key(56);vm_key(i+1);vm_key(i+129);vm_key(184);}
    if(cmd[1]=='s')Sleep(atoi(cmd+2));
    if(cmd[1]=='w')delay=atoi(cmd+2);
    if(cmd[1]=='b')vm_backup();
    if(cmd[1]=='h'){puts("HOLD");fflush(stdout);sleep(2);}
}
int main(void){
    setvbuf(stdout,0,_IONBF,0);
    alarm(150);
    entry();
    return 1;
}
