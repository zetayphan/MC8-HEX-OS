/* Names, operands and expressions match Hex Lab X engine.js traceStage.
 * Display stage numbers are one based. Cell indexes are zero based. */
static const char *const lab_stage_name[]={
    "Late Model","File Layout","Location Spec","Underlying Principle Extension",
    "Derive Structure","Derive Operation","Derive Layout","Integrate Structure",
    "Integrate Operation","Integrate Layout","Run Locations Through Late Model",
    "Run Principle Through System","Run File Through System","Output Hexadecimal",
    "Input Hexadecimal","Repeat Input Output","Save File"
};
static unsigned trace_operand(const HexTrace *t){
    switch(t->stage){
        case 0:return rot24(t->right,1);
        case 2:return t->index*0x10101;
        case 3:return (t->left^t->right)&255;
        case 4:return (t->left-t->right)&MASK;
        case 7:return rot24(t->left,3);
        case 10:return rot24(t->right^t->up^t->down,t->index%7+1);
        case 11:return (t->left+t->right+t->up+t->down)&MASK;
        case 13:return 0x45c881;
        case 14:return 0x4bf981;
        case 15:return 1;
        default:return 0;
    }
}
static void trace_expression(const HexTrace *t,int flags,int markdown_mode){
    static const char *const formula[17]={
        [0]="(input + ROL24(right,1)) & FFFFFF",
        [2]="(input XOR (index * 010101)) & FFFFFF",
        [3]="(input + ((left XOR right) & FF)) & FFFFFF",
        [4]="(input + ((left-right) & FFFFFF)) & FFFFFF",
        [7]="(input XOR ROL24(left,3)) & FFFFFF",
        [10]="(input + ROL24(right XOR up XOR down,index%7+1)) & FFFFFF",
        [11]="(input XOR ((left+right+up+down)&FFFFFF)) & FFFFFF",
        [13]="(input + 45C881) & FFFFFF",
        [14]="(input XOR 4BF981) & FFFFFF",
        [15]="ROL24(input,1)"
    };
    const char *s=formula[t->stage];
    if(t->stage==3&&!(flags&1))s="input (extension disabled)";
    emit_string(s?s:"identity");
    emit_string(markdown_mode?" \\| input=":" | input=");emit_word(t->input);
    emit_string(" operand=");
    /* Index * 010101 may exceed 24 bits prior to the stage mask. */
    unsigned op=trace_operand(t);
    if(op>>28)emit_char("0123456789ABCDEF"[op>>28]);
    if(op>>24)emit_char("0123456789ABCDEF"[op>>24&15]);
    emit_word(op);
    emit_string(" output=");emit_word(t->output);
}
static const HexTrace *matched_cell(const Recording *r,unsigned index){
    if(r)for(unsigned i=0;i<r->n;i++)if(r->slot[i][0].index==index)return r->slot[i];
    return 0;
}
