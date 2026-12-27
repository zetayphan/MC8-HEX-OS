#ifndef MC8_M12VIEW17
#define MC8_M12VIEW17
/* R17 compatibility view of a single M14. This is a coordinate
   projection, not a second simulation. The top-left 8 x 8 cells and the
   first sixteen channels are the same ones used by m11_open16 when
   importing M12 runs. Preserve original node numbers, CSV and disk ABI. */
enum {M12_COLS=8, M12_COMPONENTS=16, M12_NODES=64,
      M12_WORDS=M12_NODES*M12_COMPONENTS, M12_BYTES=16+4*M12_WORDS};
static unsigned classic_node14(unsigned node){
    return node/M12_COLS*M11_COLS+node%M12_COLS;
}
static unsigned classic_addr14(unsigned a){
    return classic_node14(a/M12_COMPONENTS)*M11_COMPONENTS+a%M12_COMPONENTS;
}
/* Recompute the numbers shown beside the 64 visible tiles. A summary
   over the entire chip could otherwise show 512 active nodes out of 64. */
static void classic_measure17(struct m11_metrics *m){
    m11_measure(m);
    uint64_t whole=0,frac=0;
    m->active_nodes=m->active_words=m->changed_words=m->peak_raw=m->peak_word=0;
    for(unsigned n=0;n<M12_NODES;n++){
        unsigned active=0;
        for(unsigned c=0;c<M12_COMPONENTS;c++){
            unsigned a=classic_node14(n)*M11_COMPONENTS+c;
            int value=m11_read(a);
            unsigned mag=value<0?0u-(unsigned)value:(unsigned)value;
            if(mag>m->peak_raw){m->peak_raw=mag;m->peak_word=n*M12_COMPONENTS+c;}
            if(mag>=M11_Q/4)m->active_words++;
            uint64_t sq=(uint64_t)mag*mag;
            whole+=sq>>32;
            frac+=(uint32_t)sq;
            if(mag>=M11_Q/4)active=1;
            if(m->marked&&m11_delta(a))m->changed_words++;
        }
        m->active_nodes+=active;
    }
    m->energy_milli=(whole+(frac>>32))*1000+(((uint64_t)(uint32_t)frac*1000)>>32);
}
#endif
