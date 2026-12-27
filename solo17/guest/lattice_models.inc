/* Isolated Lab X color-rule models. The neighbor inputs are independent
 * of the stateful post-processing passes of the complete simulator. */
static int coupled(unsigned k){return k==0||k==3||k==4||k==7||k==10||k==11;}
static void isolated_stage(unsigned k,const uint32_t in[8],uint32_t out[8],unsigned flags) {
    for(unsigned i=0;i<8;i++){
        uint32_t v=in[i],x=in[i^1],z=in[i^4];
        switch(k){
        case 0:v+=rot24(x,1);break;
        case 3:if(flags&1)v+=(x^x)&255;break;
        case 4:v+=x-x;break;
        case 7:v^=rot24(x,3);break;
        case 10:v+=rot24(x^z^z,i%7+1);break;
        case 11:v^=(x+x+z+z)&MASK;break;
        }
        out[i]=v&MASK;
    }
}
static void tiny_model(unsigned k,unsigned flags,unsigned mode){
    if(!coupled(k)){print("Use stage 1 4 5 8 11 or 12\n");return;}
    unsigned cells[8]={0},outputs[8];
    if(mode==1&&k==7){
        cells[0]=0x208208;cells[1]=0x041041;
        isolated_stage(k,cells,outputs,flags);
        unsigned nonzero=0;
        for(unsigned i=0;i<8;i++)nonzero|=outputs[i];
        print(nonzero?"Replay failed\n":"Reference pair maps to zero\n");
        print("2x2x2 stage 8 only\n");return;
    }
    if(mode==2&&(k==3||k==4)){
        print("For two cells per side, left\nand right are identical.\n");
        print(k==3?"XOR term is zero\n":"Difference term is zero\n");
        print("This isolated map is identity\n");return;
    }
    unsigned repeats=0;
    for(unsigned i=0;i<256;i++){
        for(unsigned j=0;j<8;j++)cells[j]=(i>>j)&1;
        isolated_stage(k,cells,outputs,flags);
        for(unsigned j=0;j<i;j++){
            unsigned diff=0;
            for(unsigned t=0;t<8;t++)diff|=outputs[t]^old[8*j+t];
            if(!diff){repeats++;break;}
        }
        memcpy(old+8*i,outputs,sizeof outputs);
    }
    num("2x2x2 stage ",k+1);num("\n256 binary inputs. Repeats ",repeats);
    print("\nOnly this finite color model\n");
}
static void rank_surrogate(void) {
    /* Jacobian of (x+y, y+z, x*x+z) at (1,2,3) used in shared/models.js. */
    int rows[3][3]={{1,1,0},{0,1,1},{2,0,1}};
    print("Surrogate Jacobian ranks\n");
    for(int count=2;count<=3;count++) {
        int work[3][3];memcpy(work,rows,sizeof rows);
        int rank=0;
        for(int c=0;c<3&&rank<count;c++){
            int pivot=rank;
            while(pivot<count&&!work[pivot][c])pivot++;
            if(pivot==count)continue;
            for(int t=0;t<3;t++){
                int tmp=work[rank][t];work[rank][t]=work[pivot][t];work[pivot][t]=tmp;
            }
            for(int r=rank+1;r<count;r++){
                int factor=work[r][c];
                for(int t=c;t<3;t++)work[r][t]=work[r][t]*work[rank][c]-work[rank][t]*factor;
            }
            rank++;
        }
        num(count==2?"Two outputs ":"Three outputs ",rank);nl();
    }
}
