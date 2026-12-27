/* Frozen R6–R11 checkpoint ABI. The decoder first restores this exact
   prefix, then promotes its members individually. Sharing the archive arena
   with the legacy source avoids allocating a second permanent working set. */
typedef struct { double p[3],v[3],mass; float q,heat; unsigned sym; } LegacyBody;
typedef struct {
    float p[3],energy;
    union {float dna[5];struct {float speed,sense,niche,retention,learning;};};
    unsigned id,age,gen,meals,parent,founder,width,depth;
    float reward,baseline,memory[3],weights[275];
} LegacyAgent;
typedef struct {unsigned site,observed;float action[3],obs[6];} LegacySensor;
typedef struct { float re,im; } LegacyAmp;
typedef struct { uint8_t op,a,b; float angle; } LegacyGate;
typedef struct {
    unsigned batches,catalyst,precision,crowded;
    int selected;unsigned chosen,arrows,trails,tail,show_bonds;
    double yaw,pitch,zoom;
    unsigned runs,code_on;CodeResult code[40];
    int running,active,physics,chem,life,neural,confine,reactor,view,mode;
    unsigned seed,tick,n,nb,reactions,collisions,exchanges,playback,frame;
    double param[11],potential;
    LegacyBody body[BODIES]; Pair links[BONDS];
    unsigned living,cap,births,deaths,next,food,decisions,mutations;
    float climate;unsigned ready[RESOURCES],recovery,adaptive,losses[3],shifts,updates;
    LegacyAgent agent[AGENTS]; float source[RESOURCES][3]; Rng rng;
    unsigned monitor,seen,flags,when[30],alerts[30];Metric history[HIST],recent[120];
    unsigned samples; float kinetic[HIST]; uint16_t population[HIST];
    int dim,spin,projection; double rate,depth;
    Plane rotation[11];
    unsigned bits,ng,applied,qseed,qauto;
    LegacyGate circuit[64];
    float trail[10][2000][3];
    LegacyAmp wave[4096];
    struct {
        Rng qrng;
        unsigned shots,reads,sgates,sreads,last,broken;
        uint16_t hits[4096];
        LegacySensor sensor[AGENTS];float resources[RESOURCES];
    } extra;
    Journal log;
    struct { unsigned hidden,thermal,gravity,resource,last_exchange; } scene;
    /* The extension starts at the exact end of a padded R8 world. */
    struct { double yaw,tilt,scale;unsigned focus,manual_planes; } optics; /* uses previous padding */
} LegacyWorld;
typedef struct {uint32_t magic,length,layout,check;} SaveHeader;
static union {
    uint8_t data[1000*MC_DATA];
    SaveHeader h;
    LegacyWorld legacy;
    char report[4*1024*1024];
} archive;
_Static_assert(sizeof(LegacyWorld)<1000*MC_DATA,"legacy workspace");
_Static_assert(sizeof(World)<1000*MC_DATA,"new workspace");
