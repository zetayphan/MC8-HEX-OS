#include "legacy17_m12.inc"
#include "legacy17_vxi.inc"

/* Switch presentation while keeping the same live simulation and chat.
   A hidden confirmation must not accidentally accept the next click. */
static void classic_switch17(int advanced){
    classic_runs_close17();
    m11_home16();
    setup18=0;
    vx_sheet17=0;
    vx_close18();
    if(advanced){
        /* Keep a selection outside the R17 viewport and a peer comparison
           unless the classic inspector explicitly changed them. */
        if(classic_selection_changed17){
            m11_node15=classic_node14(classic_node17);
            m11_channel15=classic_channel17;
        }
        if(classic_comparison_changed17)m11_compare15=classic_compare17;
    }else{
        classic_selection_changed17=classic_comparison_changed17=0;
        if(m11_node15/M11_COLS<8&&m11_node15%M11_COLS<8&&m11_channel15<M12_COMPONENTS){
            classic_node17=m11_node15/M11_COLS*M12_COLS+m11_node15%M11_COLS;
            classic_channel17=m11_channel15;
        }
        classic_compare17=m11_compare15==1;
    }
}
