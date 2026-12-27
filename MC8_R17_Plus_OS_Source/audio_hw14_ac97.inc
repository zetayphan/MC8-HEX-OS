/* ICH native mixer and bus master I/O, stereo PCM-out and PCM-in boxes.
   Record Select routes both ADC channels from mic. The speaker monitor
   stays muted, so starting capture never enables microphone loopback. */
static int a_halt(unsigned dir){
    unsigned box=hw.bus+hw.s[dir].descriptor;
    pout8(box+11,0);
    for(unsigned i=0;i<5000;i++)if(pin16(box+6)&1)return 1;
    return 0;
}
static int a_prepare(unsigned dir){
    unsigned box=hw.bus+hw.s[dir].descriptor;
    if(!a_halt(dir))return 0;
    pout8(box+11,2);
    unsigned tries=5000;
    while(pin8(box+11)&2)if(!--tries)return 0;
    pout16(box+6,0x1c);
    pout32(box,(uint32_t)(uintptr_t)ring.a[dir]);
    pout8(box+5,15);
    return 1;
}
static int a_init(void){
    unsigned m=hw.mixer;
    hw.s[OUT].descriptor=0x10;hw.s[IN].descriptor=0x00;
    pout32(hw.bus+0x2c,2); /* cold reset release, two-channel operation */
    settle(1000);
    unsigned n=20000;
    while(!(pin32(hw.bus+0x30)&0x100))if(!--n)return 0;
    pout16(m,0);settle(1000);
    if(pin16(m)==0xffff)return 0;
    pout16(m+0x26,0);
    n=20000;
    while((pin16(m+0x26)&3)!=3)if(!--n)return 0;
    /* AC-link fixed-rate 48 kHz. Do not enable VRA or double-rate mode. */
    if(pin16(m+0x28)&1)pout16(m+0x2a,0);
    pout16(m+0x02,0);pout16(m+0x04,0);pout16(m+0x18,0x0808);
    pout16(m+0x0e,0x8008);pout16(m+0x1c,0x8000);
    if(!a_halt(OUT)||!a_halt(IN))return 0;
    descriptors();
    hw.capture_possible=1;
    return a_prepare(OUT);
}
static int a_capture(int on){
    unsigned m=hw.mixer;
    if(!on){pout16(m+0x1c,0x8000);return a_halt(IN);}
    if(!a_prepare(IN))return 0;
    pout16(m+0x1a,0);pout16(m+0x1c,0);
    return 1;
}
static void a_stop(void){
    pout16(hw.mixer+0x02,0x8000);pout16(hw.mixer+0x1c,0x8000);
    a_halt(OUT);a_halt(IN);
}
static int a_run(unsigned dir){
    unsigned command=hw.bus+hw.s[dir].descriptor+11;
    pout8(command,1);return (pin8(command)&1)!=0;
}
static int a_position(unsigned dir){
    unsigned box=hw.bus+hw.s[dir].descriptor;
    unsigned status=pin16(box+6);
    if(status&0x10)return -1;
    unsigned civ=pin8(box+4)&31;
    /* The advancing fence halts DMA before old samples can repeat if the
       UI thread is blocked. Extending LVI also restarts a halted channel. */
    if(status&0x1c)pout16(box+6,status&0x1c);
    pout8(box+5,(civ+15)&31);
    return (int)(civ*PERIOD);
}
