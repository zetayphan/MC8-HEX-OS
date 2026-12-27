/* Paginate a snapshot of the Markdown report in a built-in Courier face.
 * All references in the PDF point to offsets in the assembled byte stream. */
enum { PDF_MAX=128, PDF_COLS=94, PDF_LINES=56 };
static unsigned pdf_xref[4+2*PDF_MAX];
static void pdf_obj(unsigned index){
    pdf_xref[index]=doc.n;emit_number(index);emit_string(" 0 obj\n");
}
static void pdf_fixed(unsigned n){
    for(unsigned d=1000000000;d;d/=10)emit_char('0'+(n/d)%10);
}
static void pdf_report(unsigned a,const char *name){
    render_markdown(a);
    if(doc.full||doc.n>sizeof jzip){print("Report too large\n");return;}
    unsigned size=doc.n;
    memcpy(jzip,doc.buf,size);doc_reset();
    emit_string("%PDF-1.4\n");
    pdf_obj(1);emit_string("<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
    pdf_obj(3);emit_string("<< /Type /Font /Subtype /Type1 /BaseFont /Courier >>\nendobj\n");
    unsigned p=0,pages=0;
    while(p<size&&pages<PDF_MAX){
        unsigned index=4+pages*2;
        pdf_obj(index);emit_string("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F 3 0 R >> >> /Contents ");
        emit_number(index+1);emit_string(" 0 R >>\nendobj\n");
        pdf_obj(index+1);emit_string("<< /Length ");unsigned marker=doc.n;pdf_fixed(0);emit_string(" >>\nstream\n");
        unsigned first=doc.n;
        emit_string("0.08 0.24 0.38 rg 36 731 540 28 re f\nBT /F 12 Tf 1 1 1 rg 46 742 Td (MC-8  /  ");
        emit_string(a==0?"HEX STUDIO PRO X":"HEX LAB X");
        emit_string("    RESEARCH NOTEBOOK     PAGE ");emit_number(++pages);
        emit_string(") Tj ET\nBT /F 9 Tf 0.1 0.15 0.22 rg 45 710 Td 11.5 TL\n");
        for(unsigned l=0;l<PDF_LINES&&p<size;l++){
            emit_char('(');
            for(unsigned j=0;j<PDF_COLS&&p<size;j++){
                unsigned char c=jzip[p++];
                if(c=='\n')break;
                if(c=='\\'||c=='('||c==')')emit_char('\\');
                emit_char(c>=32&&c<=126?c:'?');
            }
            emit_string(") Tj T*\n");
        }
        emit_string("ET\n");
        unsigned last=doc.n;doc.n=marker;pdf_fixed(last-first);doc.n=last;
        emit_string("endstream\nendobj\n");
    }
    if(p<size){print("PDF page limit\n");return;}
    pdf_obj(2);emit_string("<< /Type /Pages /Count ");emit_number(pages);emit_string(" /Kids [");
    for(unsigned j=0;j<pages;j++){emit_number(4+j*2);emit_string(" 0 R ");}
    emit_string("] >>\nendobj\n");
    unsigned xref=doc.n,objects=4+2*pages;
    emit_string("xref\n0 ");emit_number(objects);emit_string("\n0000000000 65535 f \n");
    for(unsigned j=1;j<objects;j++){pdf_fixed(pdf_xref[j]);emit_string(" 00000 n \n");}
    emit_string("trailer\n<< /Root 1 0 R /Size ");emit_number(objects);emit_string(" >>\nstartxref\n");
    emit_number(xref);emit_string("\n%%EOF\n");doc_save(name);
}
static void trace_comparison(unsigned a,unsigned ix,unsigned iy,const char *file){
    Recording *x=recent(a,ix-1),*y=recent(a,iy-1);
    if(!x||!y||x==y){print("Choose two distinct takes\n");return;}
    if(file){
        doc_reset();emit_string("# Hex Lab X / trace comparison\n\nTicks ");emit_number(x->tick);emit_string(" and ");emit_number(y->tick);
        emit_string("\n\n| Cell | Stage | A | B | XOR | Bits |\n|---:|---:|---|---|---|---:|\n");
    }
    unsigned rows=0,deltas=0,bits=0;
    for(unsigned i=0;i<x->n;i++)for(unsigned j=0;j<y->n;j++){
        unsigned cell=x->slot[i][0].index;
        if(cell!=y->slot[j][0].index)continue;
        if(!file){num("Cell ",cell);print("\nOp   Take A   Take B    Bits\n");}
        for(unsigned k=0;k<17;k++){
            unsigned l=x->slot[i][k].output,r=y->slot[j][k].output,b=bitcount(l^r);
            rows++;deltas+=l!=r;bits+=b;
            if(file){
                emit_char('|');emit_number(cell);emit_char('|');emit_number(k+1);emit_char('|');
                emit_word(l);emit_char('|');emit_word(r);emit_char('|');emit_word(l^r);emit_char('|');emit_number(b);emit_string("|\n");
            }else{
                if(k<9)putc('0');
                num("",k+1);print("   ");hex(l);print("   ");hex(r);num("   ",b);nl();
            }
        }
    }
    if(!rows){print("No shared cells in takes\n");return;}
    num("Changed rows ",deltas);num("/",rows);num("   Bits ",bits);nl();
    if(file)doc_save(file);
}
