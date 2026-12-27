/* Small indexed PNG codec shared by the two native drawing surfaces.
   Exactly one zlib stored block, filter 0, 8 bits per palette index. */
static void px_store(uint8_t *p,unsigned n){
    p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;
}
static unsigned px_crc(const uint8_t *p,unsigned n){
    unsigned v=~0u;
    while(n--){
        v^=*p++;
        for(int i=0;i<8;i++)v=(v>>1)^((v&1)?0xedb88320U:0);
    }
    return ~v;
}
static unsigned px_adler(const uint8_t *p,unsigned n){
    unsigned a=1,b=0;
    while(n--){a=(a+*p++)%65521;b=(b+a)%65521;}
    return b<<16|a;
}
static void px_tag(uint8_t *p,unsigned type,unsigned n){
    px_store(p,n);px_store(p+4,type);px_store(p+8+n,px_crc(p+4,n+4));
}
static unsigned px_encode(uint8_t *p,const uint8_t *data,unsigned width,unsigned height,const unsigned *palette,unsigned colors){
    if(!width||!height||width>112||height>64||!colors||colors>256)return 0;
    unsigned rows=height*(width+1),size=80+rows+3*colors;
    if(size>MC_DATA)return 0;
    px_store(p,0x89504e47);px_store(p+4,0x0d0a1a0a);
    px_store(p+16,width);px_store(p+20,height);p[24]=8;p[25]=3;p[26]=p[27]=p[28]=0;
    px_tag(p+8,0x49484452,13);
    for(unsigned i=0;i<colors;i++){
        p[41+i*3]=palette[i]>>16;p[42+i*3]=palette[i]>>8;p[43+i*3]=palette[i];
    }
    px_tag(p+33,0x504c5445,3*colors);
    uint8_t *stream=p+53+3*colors,*q=stream+7;
    stream[0]=0x78;stream[1]=1;stream[2]=1;
    stream[3]=rows;stream[4]=rows>>8;stream[5]=~stream[3];stream[6]=~stream[4];
    for(unsigned y=0;y<height;y++){
        *q++=0;
        for(unsigned x=0;x<width;x++){if(*data>=colors)return 0;*q++=*data++;}
    }
    px_store(q,px_adler(stream+7,rows));
    px_tag(stream-8,0x49444154,rows+11);px_tag(q+8,0x49454e44,0);return size;
}
