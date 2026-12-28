/* The effects the game did not have as files (included by rrdsound.c): guns, blows, weather, tyres.  They were worked out in code until 2026-12-28 (user: "can you replace all sound generated
 * from code and use the models to generate new ones"); now recorded sounds (Stable Audio 3 Medium; prompts analysis\sfx_all\gen.py, cut and levelled by analysis\sfx_all\pack.py) in fx.bin,
 * this DLL's resource 1002: 'FX01', the number of takes, then each take's FxTake head, then the samples (16-bit, 44100 Hz).  A sound's takes are played in turn, the pitch a little different
 * each time.  The exported RR_ calls (game thread) leave a request; FxMix (the mixer's thread) plays it. */
enum { FX_SHOTGUN, FX_PUMP, FX_RIFLE, FX_LEVER, FX_BBGUN, FX_FLARE, FX_UZI, FX_BLADE, FX_BALL, FX_CLANG, FX_MACE, FX_ZAP, FX_SPLASH, FX_THUNDER,
       FX_RAIN, FX_WIND, FX_COBBLE, FX_TARMAC, FX_PLANKS, FX_CLUNK, FX_POP, FX_N };   /* (gen.py's order) */
#define FX_TAKES 4
#define FX_VOICES 24
typedef struct FxTake { int id, ch, frames, off; float gain; } FxTake;   /* off: shorts from the first sample; gain: what a full-scale sample is worth */
typedef struct FxVoice { const FxTake *t; double pos, step; float l, r; int left, len; } FxVoice;   /* left: samples until it is cut (0 = played to its end), of len, the last third fading */
static const FxTake *g_fxTake[FX_N][FX_TAKES]; static int g_fxN[FX_N], g_fxLast[FX_N]; static const short *g_fxData; static FxVoice g_fxV[FX_VOICES]; static unsigned g_fxRnd=40961u;
static struct { volatile float vol, pan, sec; volatile LONG req; } g_fxReq[FX_N];
static float Fx01(float v){ return v<0?0:(v>1?1:v); }
static float FxRand(void){ g_fxRnd=g_fxRnd*1664525u+1013904223u; return (g_fxRnd>>16)/65536.0f; }   /* 0 .. 1: takes' pitch */
static int FxLoad(void)
{   static int done; HMODULE h=0; HRSRC rs; HGLOBAL g; const char *b; const FxTake *t; int i, n, size, lim;
    if(done) return done>0; done=-1;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(const char *)&g_fxN,&h);
    if(!(rs=FindResourceA(h,MAKEINTRESOURCEA(1002),MAKEINTRESOURCEA(10))) || !(g=LoadResource(h,rs)) || !(b=(const char*)LockResource(g))) return 0;
    size=(int)SizeofResource(h,rs); if(size<8 || memcmp(b,"FX01",4)) return 0; n=((const int*)b)[1]; if(n<1 || n>FX_N*FX_TAKES || size<8+n*(int)sizeof(FxTake)) return 0;
    t=(const FxTake*)(b+8); g_fxData=(const short*)(t+n); lim=(size-8-n*(int)sizeof(FxTake))/2;
    for(i=0;i<n;i++) if(t[i].id>=0 && t[i].id<FX_N && (t[i].ch==1||t[i].ch==2) && t[i].frames>8 && t[i].off>=0 && t[i].off+t[i].frames*t[i].ch<=lim && g_fxN[t[i].id]<FX_TAKES) g_fxTake[t[i].id][g_fxN[t[i].id]++]=&t[i];
    { volatile char c; for(i=0;i<size;i+=4096) c=b[i]; (void)c; }   /* (off the disk now, not at the first shot) */
    done=1; return 1; }
static const FxTake *FxNext(int id){ if(!FxLoad() || !g_fxN[id]) return 0; g_fxLast[id]=(g_fxLast[id]+1)%g_fxN[id]; return g_fxTake[id][g_fxLast[id]]; }
static void FxAsk(int id,float vol,float pan){ g_fxReq[id].vol=Fx01(vol); g_fxReq[id].pan=Fx01(pan); InterlockedExchange(&g_fxReq[id].req,1); }
static void FxPlay(int id,float vol,float pan,float sec,float wob)   /* wob: how far the pitch may wander */
{   int i, k=0; double left, least=1e18; const FxTake *t=FxNext(id); FxVoice *v; if(!t || vol<=0) return;
    for(i=0;i<FX_VOICES;i++){ left=g_fxV[i].t?g_fxV[i].t->frames-g_fxV[i].pos:0; if(left<least){ least=left; k=i; } }   /* a free voice, or the one nearest its end */
    v=&g_fxV[k]; v->t=t; v->pos=0; v->step=1+wob*(2*FxRand()-1); v->l=vol*(1.2f-pan); v->r=vol*(0.2f+pan); v->len=v->left=(int)(sec*OUT_RATE); }
/* the sample at pos of a take, channel c */
static float FxAt(const FxTake *t,double pos,int c){ int i=(int)pos, j=i+1<t->frames?i+1:0; float f=(float)(pos-i), a=g_fxData[t->off+i*t->ch+c], b=g_fxData[t->off+j*t->ch+c]; return (a+(b-a)*f)*t->gain/32768.0f; }
/* a sound that goes on (its end runs into its start): level and playing speed move towards lvl / rate */
typedef struct FxLoop { const FxTake *t; double pos; float lvl, rate; } FxLoop;
static void FxLoopMix(FxLoop *p,int id,float lvl,float rate,float ease,float mg,float *acc,int frames)
{   int i; if(lvl<=0 && p->lvl<0.0005f){ p->lvl=0; p->t=0; return; }
    if(!p->t){ if(!(p->t=FxNext(id))) return; p->pos=FxRand()*(p->t->frames-1); p->rate=rate; }
    for(i=0;i<frames;i++){ p->lvl+=(lvl-p->lvl)*ease; p->rate+=(rate-p->rate)*0.0006f;
        acc[i*2]+=FxAt(p->t,p->pos,0)*p->lvl*mg; acc[i*2+1]+=FxAt(p->t,p->pos,p->t->ch-1)*p->lvl*mg;
        p->pos+=p->rate; if(p->pos>=p->t->frames) p->pos-=p->t->frames; } }
/* a sound inside another voice's own chain (engine_synth.inc: a gear change, a pop) */
typedef struct FxHit { const FxTake *t; double pos, step; float vol; } FxHit;
static void FxHitGo(FxHit *h,int id,float vol){ h->t=FxNext(id); h->pos=0; h->step=0.92+0.16*FxRand(); h->vol=vol; }
static float FxHitNext(FxHit *h){ float x; if(!h->t) return 0; if(h->pos>=h->t->frames-1){ h->t=0; return 0; } x=FxAt(h->t,h->pos,0)*h->vol; h->pos+=h->step; return x; }

/* weather of True 3D races (the ddraw shim's weather.inc): RR_Ambience(kind 0 none / 1 rain / 2 snow: its wind, volume 0..1), RR_Thunder(strength) after a lightning flash */
static volatile int g_ambKind; static volatile float g_ambVol, g_ambThunder, g_ambSplash, g_ambSplashPan=0.5f;
__declspec(dllexport) void __stdcall RR_Ambience(int kind,float vol){ g_ambKind=kind; g_ambVol=Fx01(vol); }
__declspec(dllexport) void __stdcall RR_Thunder(float strength){ if(strength>g_ambThunder) g_ambThunder=strength; }
/* a tyre through a puddle (strength 0..1, pan 0 left .. 1 right) */
__declspec(dllexport) void __stdcall RR_Splash(float strength,float pan){ if(strength>g_ambSplash){ g_ambSplash=strength>1?1:strength; g_ambSplashPan=Fx01(pan); } }
/* the player's tyres, called every frame (speed 0..1) they roll on it; it fades out when the calls stop (~0.15 s): cobbles (user, 2026-11-18; road\course_edit.c rr_CourseEditCobble), the
   tarmac (2026-12-01; race\player_control.c), a wooden bridge's planks (2026-12-05; the ddraw shim's RR_WoodBridgeAt) */
static volatile float g_cobSpd, g_asSpd, g_plSpd; static volatile DWORD g_cobT, g_asT, g_plT;
__declspec(dllexport) void __stdcall RR_Cobble(float speed){ g_cobSpd=Fx01(speed); g_cobT=GetTickCount(); }
__declspec(dllexport) void __stdcall RR_Asphalt(float speed){ g_asSpd=Fx01(speed); g_asT=GetTickCount(); }
__declspec(dllexport) void __stdcall RR_Planks(float speed){ g_plSpd=Fx01(speed); g_plT=GetTickCount(); }
/* a blow turned by the player's guard (race\arsenal.c rr_ArsenalDefend): kind 1 a block, a dull clank; 2 a parry, steel on steel (parry_snd.h - user, 2026-12-27) */
#include "parry_snd.h"
static volatile float g_paVol, g_paPan=0.5f; static volatile LONG g_paReq;
__declspec(dllexport) void __stdcall RR_Clang(float vol,float pan,int kind){
    if(kind==2){ g_paVol=Fx01(vol); g_paPan=Fx01(pan); InterlockedExchange(&g_paReq,1); return; }
    FxAsk(FX_CLANG,vol,pan); }
/* race\arsenal.c: the taser (for sec seconds), the mace landing, a gun (kind 0 the ball-bearing gun, 1 the flare gun, 2 the shotgun, 3 its pump, 4 the rifle, 5 its lever, 6 the silenced Uzi),
   a blow on the riders' leathers (kind 0 a blade, 1 a ball bearing).  The pump's clacks are at 0.290 and 0.522 s, the lever's at 0.209 and 0.725 s: hdrider.inc's pictures (pack.py puts them there) */
__declspec(dllexport) void __stdcall RR_Zap(float vol,float pan,float sec){ g_fxReq[FX_ZAP].sec=sec<0.05f?0.05f:(sec>3?3:sec); FxAsk(FX_ZAP,vol,pan); }
__declspec(dllexport) void __stdcall RR_Punch(float vol,float pan){ FxAsk(FX_MACE,vol,pan); }
__declspec(dllexport) void __stdcall RR_Gun(float vol,float pan,int kind){ static const int k[7]={FX_BBGUN,FX_FLARE,FX_SHOTGUN,FX_PUMP,FX_RIFLE,FX_LEVER,FX_UZI}; FxAsk(k[kind<0||kind>6?0:kind],vol,pan); }
__declspec(dllexport) void __stdcall RR_Leather(float vol,float pan,int kind){ FxAsk(kind==1?FX_BALL:FX_BLADE,vol,pan); }

static double MasterGain(void)
{   const BYTE *t=g_mixTab; int gv; if(!t) return 1.0; if(t[4*24+20]) return 0.0; gv=*(const int*)(t+4*24+16); if(gv<0) gv=0; if(gv>100) gv=100; return gv/100.0; }
static void AmbMix(float *acc,int frames)
{   static FxLoop rain, wind, cob, tar, plank; static float spEnv; float mg=(float)MasterGain(), s; DWORD now=GetTickCount(); int i, k;
    if(!FxLoad()) return;
    /* tyres: louder and faster with the speed */
    s=now-g_cobT<150?g_cobSpd:0; FxLoopMix(&cob,FX_COBBLE,s,0.60f+0.70f*s,0.0005f,mg,acc,frames);
    s=now-g_plT<150?g_plSpd:0;   FxLoopMix(&plank,FX_PLANKS,s,0.75f+0.75f*s,0.0015f,mg,acc,frames);
    s=now-g_asT<150?g_asSpd:0; if(g_ambKind==2) s*=1-Fx01(g_ambVol/0.6f);   /* (none on a snowy road - user, 2026-12-28 "remove the snow under tyres sound"; back in a tunnel) */
    FxLoopMix(&tar,FX_TARMAC,s*s,0.75f+0.45f*s,0.0004f,mg,acc,frames);
    /* weather, ~0.5 s fades */
    FxLoopMix(&rain,FX_RAIN,g_ambKind==1?g_ambVol:0,1,0.00004f,mg,acc,frames); FxLoopMix(&wind,FX_WIND,g_ambKind==2?g_ambVol:0,1,0.00004f,mg,acc,frames);
    if(g_ambThunder>0){ s=g_ambThunder; g_ambThunder=0; FxPlay(FX_THUNDER,s>1.2f?1.2f:s,0.5f,0,0.10f); }
    if(g_ambSplash>0){ s=g_ambSplash; g_ambSplash=0; if(s*0.6f>spEnv){ FxPlay(FX_SPLASH,s,g_ambSplashPan,0,0.10f); spEnv=s; } }   /* (asked for every frame in the water: a new one once the last has died down) */
    spEnv*=(float)exp(-frames*0.00012);
    for(k=0;k<FX_N;k++) if(InterlockedExchange(&g_fxReq[k].req,0)) FxPlay(k,g_fxReq[k].vol,g_fxReq[k].pan,k==FX_ZAP?g_fxReq[k].sec:0,k==FX_PUMP||k==FX_LEVER?0:0.03f);
    {   static double pos=PARRY_LEN, st=1, pv, pn; static unsigned rs=4241; static int which=PARRY_N-1;   /* (a parry) */
        if(InterlockedExchange(&g_paReq,0)){ rs=rs*1664525u+1013904223u; pos=0; which=(which+1)%PARRY_N; st=0.96+0.08*(rs>>24)/255.0; pv=g_paVol; pn=g_paPan; }
        if(pos<PARRY_LEN-1){ double cg=mg*pv*1.5/32768.0;
            for(i=0;i<frames && pos<PARRY_LEN-1;i++,pos+=st){ int q=(int)pos; double f=pos-q, v=(k_parrySnd[which][q]*(1-f)+k_parrySnd[which][q+1]*f)*cg; acc[i*2]+=(float)(v*(1.2-pn)); acc[i*2+1]+=(float)(v*(0.2+pn)); } } }
    for(k=0;k<FX_VOICES;k++){ FxVoice *v=&g_fxV[k]; const FxTake *t=v->t; if(!t) continue;
        for(i=0;i<frames;i++){ float g=mg;
            if(v->len){ if(--v->left<=0){ v->t=0; break; } if(v->left*3<v->len) g*=v->left*3.0f/v->len; if(v->pos>=t->frames-1) v->pos=0; }   /* (the taser: round again until its time is up) */
            else if(v->pos>=t->frames-1){ v->t=0; break; }
            acc[i*2]+=FxAt(t,v->pos,0)*v->l*g; acc[i*2+1]+=FxAt(t,v->pos,t->ch-1)*v->r*g; v->pos+=v->step; } } }
