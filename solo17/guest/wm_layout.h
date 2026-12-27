#ifndef MC8_WM_LAYOUT_H
#define MC8_WM_LAYOUT_H
#include "windows.h"
struct box {int x,y,w,h;};
struct layout {struct box b,restore;int known,visible,full,focus;};
struct stored_window {
    struct box b,restore;
    unsigned view,kind,visible,full;
    struct layout desk[3];
};
/* Keep the old row prefix intact for R8 through R11 sessions. */
struct layout_args {
    unsigned imported,origin,fresh,view,kind;
    char app[20],draft[97],path[256],date[40];
};
struct layout_record {
    unsigned count,desk;
    struct stored_window row[WINDOWS];
    struct layout_args args[WINDOWS];
};
#endif
