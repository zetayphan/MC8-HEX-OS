/* MC-8 R13, legacy RTL8139 PCI I/O board. One owner, no interrupts.
   The ISO's low kernel BSS is identity mapped. Only aligned, contiguous
   data below 4 GiB is handed to this 32-bit DMA controller. */
#include "net13.h"
#include <stddef.h>

#define RX_BYTES 32768u
#define RX_MASK (RX_BYTES-1u)
#define MAX_ETH 1514u
#define NIC_ID 0x813910ecu
static volatile uint8_t dma_rx[RX_BYTES+16+2048] __attribute__((aligned(256)));
static volatile uint8_t dma_tx[4][1536] __attribute__((aligned(256)));
static unsigned base,device,original_cmd,rxptr,txptr,active;
static unsigned char station[6];

#ifndef MC8_TEST_RTL13
static int kernel_mode(void){
    uint16_t cs;__asm__ volatile("mov %%cs,%0":"=r"(cs));return !(cs&3u);
}
#define PORT(bits,type,op) \
static inline type rd##bits(uint16_t port){ \
    type value;__asm__ volatile("in" op " %1,%0":"=a"(value):"d"(port):"memory");return value; \
} \
static inline void wr##bits(uint16_t port,type value){ \
    __asm__ volatile("out" op " %0,%1"::"a"(value),"d"(port):"memory"); \
}
PORT(8,uint8_t,"b")
PORT(16,uint16_t,"w")
PORT(32,uint32_t,"l")
#undef PORT
#endif
static uint32_t pci(unsigned id,unsigned field){
    wr32(0xcf8,id|field);
    return rd32(0xcfc);
}
static void pci_command(unsigned command){
    wr32(0xcf8,device|4);
    wr16(0xcfc,command);
}
static int discover(void){
    /* Follow configured PCI bridges, keeping each bus in the queue once. */
    uint8_t queue[256]={0},seen[256]={1};
    for(unsigned k=0,count=1;k<count;k++){
        unsigned bus=0x80000000u|((unsigned)queue[k]<<16);
        for(unsigned slot=0;slot<32;slot++){
            unsigned card=bus|(slot<<11),functions=1;
            for(unsigned f=0;f<functions;f++){
                unsigned id=card|(f<<8);
                uint32_t kind=pci(id,0);
                if((kind&0xffff)==0xffff)continue;
                if(!f&&(pci(id,12)&0x800000))functions=8;
                if(kind==NIC_ID){
                    unsigned bar=pci(id,0x10);
                    if((bar&1u)&&bar>=0x101u&&bar<=0xff01u&&!(bar&0xfcu)){
                        device=id;base=bar&0xff00u;return 1;
                    }
                }else if((pci(id,8)>>16)==0x0604u){
                    unsigned route=pci(id,0x18),secondary=(route>>8)&255;
                    if(secondary<=((route>>16)&255)&&!seen[secondary]&&count<256){
                        queue[count++]=secondary;seen[secondary]=1;
                    }
                }
            }
        }
    }
    return 0;
}
static int setup(void){
    wr16(base+0x3c,0);               /* mask device IRQs */
    wr8(base+0x37,0x10);
    unsigned tries=200000;
    while(rd8(base+0x37)&0x10)if(!--tries)return 0;
    wr16(base+0x3c,0);wr16(base+0x3e,0xffff);
    rxptr=txptr=0;
    wr32(base+0x30,(uint32_t)(uintptr_t)dma_rx);
    for(unsigned i=0;i<4;i++)wr32(base+0x20+4*i,(uint32_t)(uintptr_t)dma_tx[i]);
    wr8(base+0x37,0x0c);
    /* Broadcast and own MAC only. Use a wrapping 32 KiB circular buffer,
       1 KiB transfer bursts, and store a complete packet before notification. */
    wr32(base+0x44,(7u<<13)|(2u<<11)|(6u<<8)|0x0a);
    wr32(base+0x40,(3u<<24)|(6u<<8));
    wr16(base+0x38,0xfff0);
    return (rd8(base+0x37)&0x0c)==0x0c;
}
void nic13_stop(void){
    if(!active)return;
    wr16(base+0x3c,0);wr8(base+0x37,0);
    wr16(base+0x3e,0xffff);
    pci_command(original_cmd&~4u);
    active=base=device=0;
}
int nic13_start(unsigned char mac[6]){
    if(!mac)return 0;
    if(!active){
        if(!kernel_mode()||(uintptr_t)(dma_rx+sizeof dma_rx)>UINT32_MAX||
           (uintptr_t)(dma_tx+4)>UINT32_MAX||!discover())return 0;
        original_cmd=pci(device,4)&0xffff;
        pci_command(original_cmd|5u);
        if((pci(device,4)&5u)!=5u){pci_command(original_cmd);return 0;}
        active=1;wr8(base+0x52,0);
        if(!setup()){nic13_stop();return 0;}
        uint8_t any=0;
        for(unsigned i=0;i<6;i++){station[i]=rd8(base+i);any|=station[i];}
        if(!any||(station[0]&1)){nic13_stop();return 0;}
    }
    for(unsigned i=0;i<6;i++)mac[i]=station[i];
    return 1;
}
int nic13_send(const unsigned char *frame,unsigned size){
    if(!active||!frame||size<14||size>MAX_ETH)return -1;
    unsigned slot=txptr,port=base+0x10+slot*4;
    unsigned tsd=rd32(port);
    if(tsd==UINT32_MAX)return -1;
    if(!(tsd&(1u<<13)))return 0;       /* previous DMA still in flight */
    for(unsigned i=0;i<size;i++)dma_tx[slot][i]=frame[i];
    while(size<60)dma_tx[slot][size++]=0;
    __asm__ volatile("sfence":::"memory");
    wr32(port,size|(8u<<16));         /* 256-byte early transmit threshold */
    txptr=(slot+1)&3;
    return 1;
}
int nic13_recv(unsigned char *frame,unsigned capacity){
    if(!active||!frame)return -1;
    uint16_t pending=rd16(base+0x3e);
    if(pending==0xffff)return -1;
    if(pending)wr16(base+0x3e,pending);
    if(pending&0x50)return setup()?0:-1;  /* ring overrun, let TCP retransmit */
    if(rd8(base+0x37)&1)return 0;
    __asm__ volatile("lfence":::"memory");
    /* Each header starts at a 4-byte boundary. The data may wrap. */
    unsigned start=rxptr;
    unsigned status=dma_rx[start]|(dma_rx[start+1]<<8);
    unsigned length=dma_rx[start+2]|(dma_rx[start+3]<<8);
    if(length==0xfff0)return 0;           /* hardware is still copying */
    if(length<18||length>MAX_ETH+4)return setup()?0:-1;
    unsigned n=length-4;                 /* discard Ethernet FCS */
    if((status&0x3f)!=1||n>capacity)n=0;
    for(unsigned i=0;i<n;i++)frame[i]=dma_rx[(start+4+i)&RX_MASK];
    rxptr=(start+4+length+3)&(RX_MASK&~3u);
    wr16(base+0x38,(uint16_t)(rxptr-16u));
    return (int)n;
}
