/* HD engine (included by rrdsound.c; user, 2026-11-21: "a hd engine option in sound options ... rat bikes, super bikes etc need their own variety of sound
 * depending on their cc level ... include like the gear changing"; then "cant seem to match the original style"): the game's own engine sounds, made clean
 * and alive, two engines a class, with gear changes.
 *
 * The game (src\audio\engine_sound.c, Sound Mix > HD engine on) calls RR_EngineVoice every frame for each engine it hears - voice 0 the player's, 1 / 2 the two
 * nearest rivals - with the bike model (0..14), its gear (0..6), its revs (+0x2dc: 0x2000 idle .. 0xffff), the Doppler factor (0x100 = none) and the volume / pan
 * the original loop would have had (hundredths of dB, as DirectSound).  It returns 0 when there is no HD engine (the loops below could not be read): the game
 * then plays its own loops.  A voice fades out when its calls stop.
 *
 * The sound: the class's original loop (AUDIO\EFFECTS\ENGRAT / ENGSPORT / ENGSUPER.WAV, 26 / 26 / 52 ms of 11 kHz 8-bit; ENGNITRO with nitro) is taken apart
 * into its harmonics once and rebuilt as a smooth 2048-point wave, as loud as the original, - the same timbre without the 8-bit grit and the stepped playback - and played at the
 * original's pitch (the game's: playback rate = revs x Doppler / 512, one loop a cycle).  Each bike then has its own (g_engProf, by cc from the shop's text):
 * its pitch within the class (big engines lower), its brightness, how much one cycle differs from the next (a real engine never repeats exactly), a breath of
 * exhaust noise.
 *   load      from the revs: falling revs = off the throttle (quieter, darker, overrun pops); rising or steady = on it
 *   gears     a change of the gear the game reports: up = a 70 ms ignition cut, the gearbox's clunk, a bark when it fires again (the revs drop is the game's
 *             own, smoothed); down = a clunk and a throttle blip, then a pop or two
 *   takes     (user, 2026-12-27: "yes build them and group the bikes to their nearest match for ccs and class") not the loop: seven engines recorded pulling through the gears
 *             (Stable Audio 3 Medium; engines.bin, analysis\sfx_engine\cut.py), every engine cycle marked.  The voice plays the stretch recorded at the revs it has now, a
 *             few cycles at a time, each fading into the next in step - from the climbs on the throttle, from the coast down off it (TakeNext)
 *   nitro     (user, 2026-12-27: "when the nitro is fired off can you do a sound for that too") a blast as it fires and a roar while it burns (nitro_snd.h), over the bike's own engine
 *             and the engine itself (user, 2026-12-28: "when i use nitro it should rev the engine", "it goes instantly a higher rpm and should sound like its going faster"): a jump to
 *             about a third more revs as it fires, climbing on while it burns, back down when it is out - full throttle all the way, no limiter (nRev, NITRO_REV)
 *   limiter   at the redline the ignition cuts in and out
 *   flags     1 = nitro (the ENGNITRO loop), 2 = in a tunnel (two echoes), 4 = softened (k_takeWarm) */
#define ENG_VOICES 3
#define NITRO_REV 0.30f         /* the nitro: so much more revs at once ... */
#define NITRO_CLIMB 0.14f       /* ... and so much again over the first two seconds of it */
#define ENG_ECHO   4096          /* echo line (samples, ~93 ms) */
#define ENG_TAB    2048          /* points of a rebuilt loop */
#define ENG_MAKEUP 2.5f          /* +8 dB over the game's engine volume: at 100 % the game's curve leaves the engine at -8.5 dB (user, 2026-11-21: "its 100% and its the softer than the other sounds") */
enum { ENG_RAT, ENG_SPORT, ENG_SUPER, ENG_NITRO, ENG_SRC };
typedef struct EngProf {
    int cc, cls;                 /* cls: the loop (ENG_RAT / SPORT / SUPER) */
    float pitch;                 /* x the class's pitch */
    float bright;                /* low pass at full load (Hz) */
    float rough;                 /* cycle-to-cycle variation */
    float breath;                /* exhaust noise */
    float gain;
} EngProf;
/* the race's bikes 0..14: the Rats, the Supers, the Sports - not the shop's order (src\ui\menu_draw.c rr_KeyToControl turns one into the other; this table had the
   shop's until 2026-12-27).  The loops are the original's for each (race_sound.c g_sfxNames: the Supers' is EngSport, the Sports' EngSuper).  Names and cc: the shop's text */
#define ENG_SOUNDS 7
static const unsigned char g_engSound[15] = { 0,0,1,0,2,  6,5,5,5,5,  4,4,4,3,3 };   /* the bike's engine: the nearest in its class by cc:
    Banzai 450, Corsair 400, Kamikaze 250, Killer Rat 500, Perro 125;  Banzai 1100, Raven 600, Vipera 1000, ZYX 750N, Assassino 900;  Vampiro 750, DMG M10 1000, ZYX 750, Perro 250, Aggressore 600 */
static const EngProf g_engProf[ENG_SOUNDS] = {   /* (pitch: the loop's, when the takes cannot be read) */
    { 500,  ENG_RAT,   0.92f, 10500, 0.03f, 0, 1.00f },   /* Rat 500: a single */
    { 250,  ENG_RAT,   1.08f, 10500, 0.03f, 0, 0.95f },   /* Rat 250: a twin */
    { 125,  ENG_RAT,   1.15f, 10500, 0.03f, 0, 0.90f },   /* Rat 125: a two-stroke */
    { 600,  ENG_SUPER, 1.05f, 10500, 0.02f, 0, 1.00f },   /* Sport 600: a four */
    { 750,  ENG_SUPER, 0.96f, 10500, 0.02f, 0, 1.00f },   /* Sport 750: a V-twin */
    { 1000, ENG_SPORT, 0.95f, 10500, 0.02f, 0, 1.00f },   /* Super 1000: a four */
    { 1100, ENG_SPORT, 0.92f, 10500, 0.02f, 0, 1.00f } };   /* Super 1100: a V4 */

static float g_engWave[ENG_SRC][ENG_TAB + 1];   /* the rebuilt loops (+1: the first point again, for the interpolation) */
static int g_engLen[ENG_SRC];                   /* the original loop's samples (its pitch: a loop per playback rate / len) */
static volatile int g_engTab;                   /* 0 not tried, 1 ready, -1 a loop missing */

/* an original loop (8- or 16-bit mono WAV) -> its harmonics -> g_engWave[src]: harmonics below 1/100 of the strongest (the 8-bit noise floor) left out,
   the top fifth rolled off, the loop's own loudness (RMS) */
static int EngLoadLoop(int src,const char *name)
{   char path[64]; FILE *f; static BYTE raw[65536]; DWORD n=0, pos=12, sz, bits=8, ch=1; float *s, mx=0, *re, *im; int N, k, j, K;
    sprintf(path,"AUDIO\\EFFECTS\\%s.WAV",name); if(!(f=fopen(path,"rb"))) return 0; n=(DWORD)fread(raw,1,sizeof raw,f); fclose(f);
    if(n<44 || memcmp(raw,"RIFF",4)) return 0;
    for(;;){ if(pos+8>n) return 0; sz=*(DWORD*)(raw+pos+4);
        if(!memcmp(raw+pos,"fmt ",4)){ ch=*(WORD*)(raw+pos+10); bits=*(WORD*)(raw+pos+22); }
        else if(!memcmp(raw+pos,"data",4)){ pos+=8; if(pos+sz>n) sz=n-pos; break; }
        pos+=8+sz+(sz&1); }
    N=(int)(sz/(bits/8)/ch); if(N<16 || N>8192) return 0;
    s=(float*)malloc(sizeof(float)*N*3); re=s+N; im=re+N; if(!s) return 0;
    for(j=0;j<N;j++){ const BYTE *q=raw+pos+(size_t)j*ch*(bits/8); s[j]=bits==16?*(const short*)q/32768.0f:(q[0]-128)/128.0f; }
    K=N/2; for(k=1;k<K;k++){ double a=0, b=0; for(j=0;j<N;j++){ double w=6.283185307179586*k*j/N; a+=s[j]*cos(w); b-=s[j]*sin(w); } re[k]=(float)(a*2/N); im[k]=(float)(b*2/N);
        if(sqrt(a*a+b*b)*2/N>mx) mx=(float)(sqrt(a*a+b*b)*2/N); }
    for(k=1;k<K;k++){ float m=sqrtf(re[k]*re[k]+im[k]*im[k]), roll=k>K*4/5?(float)(K-k)/(K/5):1.0f; if(m<mx*0.01f) roll=0; re[k]*=roll; im[k]*=roll; }
    {   static float ct[ENG_TAB]; double e0=0, e1=0; float m=0; for(j=0;j<ENG_TAB;j++) ct[j]=(float)cos(6.283185307179586*j/ENG_TAB);
        for(j=0;j<N;j++) m+=s[j]/N; for(j=0;j<N;j++) e0+=(s[j]-m)*(s[j]-m)/N;
        for(j=0;j<ENG_TAB;j++){ float v=0; for(k=1;k<K;k++) if(re[k]!=0 || im[k]!=0){ int a=(int)(((long long)k*j)%ENG_TAB); v+=re[k]*ct[a]-im[k]*ct[(a+ENG_TAB*3/4)%ENG_TAB]; }   /* (cos(x - 90 deg) = sin x) */
            g_engWave[src][j]=v; e1+=(double)v*v/ENG_TAB; }
        if(e1>0) for(j=0;j<ENG_TAB;j++) g_engWave[src][j]*=(float)sqrt(e0/e1);   /* (as loud as the original loop) */
        g_engWave[src][ENG_TAB]=g_engWave[src][0]; }
    free(s); g_engLen[src]=N; return 1; }
static float g_engDb;   /* (tests: RR_ENGDB, dB on every engine) */
static int TakeLoad(void); static int g_engTakes, g_engOld;   /* the recorded engines are there; (the bench) the loops all the same */
static void EngLoad(void)
{   static const char *const nm[ENG_SRC]={ "ENGRAT", "ENGSPORT", "ENGSUPER", "ENGNITRO" }; int i, ok=1;
    for(i=0;i<ENG_SRC;i++) if(!EngLoadLoop(i,nm[i])) ok=0;
    if(getenv("RR_ENGDB")) g_engDb=(float)atof(getenv("RR_ENGDB"));
    if(ok) g_engTakes=TakeLoad();
    LOG("hd engine: %s",ok?(g_engTakes?"engines ready":"no recorded engines - the loops"):"a loop could not be read - the game's own engine sounds"); g_engTab=ok?1:-1; }

/* ---- the recorded engines ---- */
#include "nitro_snd.h"
#define ENGINES_RES 1001
typedef struct EngTake { int ns, nm; const float *pos, *hz; const int *seg; const short *snd; float top, idle, onLo, pw, gain; } EngTake;   /* pos: the cycles' starts (samples, 22050 Hz); hz: their rate; seg: the stretch (+256: off the throttle) */
static EngTake g_take[ENG_SOUNDS];
/* the takes' level: as loud to the ear as each other (their deep notes carry the power, not the loudness - analysis\sfx_engine\loud.py), and well over the old loops (user, 2026-12-27:
   "its 100% max but i can barely hear it at 100%, it should be increased to be more inline with the other ones"); TAKE_TOP: the peaks are rounded off below it, so the mix is not turned down for them */
static const float k_takeLoud[ENG_SOUNDS] = { 1.60f, 1.01f, 1.26f, 1.84f, 1.62f, 1.25f, 1.10f };
/* how hard each is driven into its ceiling; the ceiling; how much of the deepest notes is held back.  Were 3.2 / 0.95 / 0.45: a third of the time flat against it, a harsh, distorted sound (user,
   2026-12-28 "the vipera has distorted bike noise can you remove the distortion", then "clean them all") - now as loud with about a third of the distortion */
#define TAKE_TOP 1.60f
#define TAKE_DEEP 0.80f
/* [1]: Sound Mix > Bike engines > HD softened (user, 2026-12-28 "reduce the harshness on the rat bikes please more so", "maybe put an option to use original bike, hd, or softened hd"): the top notes
   taken down.  k_takeWarm: x the low pass */
static const float k_takeWarm[2][ENG_SOUNDS] = { { 1, 1, 1, 1, 1, 1, 1 }, { 0.30f, 0.20f, 0.24f, 0.30f, 0.30f, 0.30f, 0.26f } };
static const float k_takeDrive[2][ENG_SOUNDS] = { { 1.8f, 2.1f, 1.8f, 1.8f, 1.85f, 1.8f, 1.8f }, { 1.5f, 1.9f, 1.6f, 1.7f, 1.8f, 1.7f, 1.7f } };
/* engines.bin (this DLL's resource): the number of engines, then each: samples, cycles, pos[], hz[], seg[], the sound */
static int TakeLoad(void)
{   HMODULE h=0; HRSRC rs; HGLOBAL g; const char *b, *end; int i, k;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(const char *)&g_take,&h);
    if(!(rs=FindResourceA(h,MAKEINTRESOURCEA(ENGINES_RES),MAKEINTRESOURCEA(10))) || !(g=LoadResource(h,rs)) || !(b=(const char*)LockResource(g))) return 0;
    end=b+SizeofResource(h,rs); if(*(const int*)b!=ENG_SOUNDS) return 0; b+=4;
    for(i=0;i<ENG_SOUNDS;i++){ EngTake *t=&g_take[i]; const float *w=g_engWave[g_engProf[i].cls]; double e0=0, e1=0;
        t->ns=((const int*)b)[0]; t->nm=((const int*)b)[1]; b+=8; if(t->ns<1000 || t->nm<20 || b+t->nm*12+t->ns*2>end) return 0;
        t->pos=(const float*)b; b+=t->nm*4; t->hz=(const float*)b; b+=t->nm*4; t->seg=(const int*)b; b+=t->nm*4; t->snd=(const short*)b; b+=t->ns*2;
        t->top=0; t->idle=t->onLo=1e9f;
        for(k=0;k<t->nm;k++){ if(t->seg[k]&256){ if(t->hz[k]<t->idle) t->idle=t->hz[k]; } else { if(t->hz[k]>t->top) t->top=t->hz[k]; if(t->hz[k]<t->onLo) t->onLo=t->hz[k]; } }
        if(t->onLo<t->idle) t->idle=t->onLo;
        t->top*=0.98f; t->idle*=1.04f; t->pw=logf(t->top/t->idle)/logf(8.0f);   /* (the game's revs: 0x2000 idle .. 0xffff, 1 : 8) */
        for(k=0;k<ENG_TAB;k++) e0+=(double)w[k]*w[k]/ENG_TAB; for(k=0;k<t->ns;k++) e1+=(double)t->snd[k]*t->snd[k]/t->ns/1073741824.0;
        t->gain=(float)(1.08*sqrt(e0/e1)); }   /* as loud as the loop */
    return 1; }
typedef struct TakeGrain { int i0; float ph; } TakeGrain;   /* from cycle i0 of the take, ph cycles in */
typedef struct TakeLayer { TakeGrain cur, old; int last; } TakeLayer;
typedef struct TakeVoice { TakeLayer l[2]; int hop, on; float ph; } TakeVoice;   /* l: on the throttle, off it; hop: cycles from one grain to the next; ph: cycles into it */

/* a stretch of the take recorded at about f Hz, 2 hops and a bit long: one of those within ~3 %, not the last one again */
static int TakePick(const EngTake *t,int off,float f,int hop,int last,unsigned *rnd)
{   int i, n=0, best=-1, len=hop*2+3; float bd=1e9f, lim, d; float lf=logf(f);
    for(i=0;i+len<t->nm;i++) if((t->seg[i]>>8)==off && t->seg[i+len]==t->seg[i]){ d=fabsf(logf(t->hz[i+hop])-lf); if(d<bd){ bd=d; best=i; } }
    if(best<0) return -1;
    for(lim=bd+0.03f;;lim+=0.05f){ n=0;   /* (few cycles that slow: wider, else the idle is one short loop) */
      for(i=0;i+len<t->nm;i++) if((t->seg[i]>>8)==off && t->seg[i+len]==t->seg[i] && abs(i-last)>1 && fabsf(logf(t->hz[i+hop])-lf)<=lim){ n++; *rnd=*rnd*1664525u+1013904223u; if((*rnd>>8)%n==0) best=i; }
      if(n>=10 || lim>bd+0.25f) break; }
    return best; }
static float TakeRead(const EngTake *t,const TakeGrain *g)
{   int i=(int)g->ph, j; float p; if(g->i0<0) return 0; i+=g->i0; if(i>=t->nm-1) return 0;
    p=t->pos[i]+(g->ph-(int)g->ph)*(t->pos[i+1]-t->pos[i]); j=(int)p; if(j<1 || j>=t->ns-2) return 0; p-=j;
    {   float a=t->snd[j-1], b=t->snd[j], c=t->snd[j+1], d=t->snd[j+2];   /* cubic */
        return (b+0.5f*p*(c-a+p*(2*a-5*b+4*c-d+p*(3*(b-c)+d-a))))/32768.0f; } }
/* the next sample at f Hz, load 0..1 */
static float TakeNext(TakeVoice *v,const EngTake *t,float f,float load,unsigned *rnd)
{   float dp=f/OUT_RATE, w, y=0, c=f/t->onLo, on; int k;
    c=(c-0.75f)*5.0f; c=c<0?0:(c>1?1:c); on=load*c;   /* (the climbs start above idle: below them the coast's end is the idle) */
    if(!v->on || v->ph>=v->hop){ int hop=(int)(f*0.045f+0.5f); hop=hop<1?1:(hop>12?12:hop);
        for(k=0;k<2;k++){ TakeLayer *l=&v->l[k]; l->old=l->cur; if(!v->on) l->old.i0=-1;
            l->cur.i0=TakePick(t,k,f,hop,v->on?l->last:-9,rnd); l->cur.ph=v->on?v->ph-v->hop:0; l->last=l->cur.i0; }
        v->ph=v->on?v->ph-v->hop:0; v->hop=hop; v->on=1; }
    w=v->ph/v->hop; w=w*w*(3-2*w);
    for(k=0;k<2;k++){ TakeLayer *l=&v->l[k]; float g=k?1-on:on;
        if(g>0.0001f) y+=sqrtf(g)*(TakeRead(t,&l->cur)*w+TakeRead(t,&l->old)*(1-w));
        l->cur.ph+=dp; l->old.ph+=dp; }
    v->ph+=dp;
    return y*t->gain; }

typedef struct EngVoice {
    /* from the game (RR_EngineVoice) */
    volatile int bike, gear, revs, dop, volCb, panCb, flags, id; volatile LONG seq;
    /* synth state (mixer thread) */
    LONG seen; int on, gear0, id0; float age, level;
    double ph;                   /* the loop's phase 0..1 */
    float f0, rev01, revPrev, load, loadT, cycAmp, cycPitch;
    float cut, blip, bark, popT; /* gear change: ignition cut left (s), throttle blip left (s), bark left (s), pops time left (s) */
    FxHit clunk, pops[2]; int popN, popWait;   /* the gearbox's clunk; the exhaust's pops (fx_samples.inc), one at least 45 ms after the last */
    double thPh;
    float lp, lp2, nlp, dc;
    TakeVoice take; float nRev, nT; float deep; int snd0, nBlast; float nRoar, nLev, nPos;
    float echo[ENG_ECHO]; int echoPos;
    unsigned rnd;
} EngVoice;
static EngVoice g_eng[ENG_VOICES];

/* id: which bike it is (its object) - the nearest riders change places: a voice taken over by another bike starts afresh, no gear change heard */
__declspec(dllexport) int __stdcall RR_EngineVoice(int voice,int bike,int gear,int revs,int dop,int volCb,int panCb,int flags,int id)
{   EngVoice *v; if(voice<0 || voice>=ENG_VOICES) return 0;
    if(!g_engTab) EngLoad();
    if(g_engTab<0) return 0;
    v=&g_eng[voice];
    v->bike=bike<0?0:(bike>14?14:bike); v->gear=gear; v->revs=revs; v->dop=dop; v->volCb=volCb; v->panCb=panCb; v->flags=flags; v->id=id; InterlockedIncrement(&v->seq); return 1; }

static float EngRand(EngVoice *v){ v->rnd=v->rnd*1664525u+1013904223u; return ((v->rnd>>9)&0xffff)/32768.0f-1.0f; }   /* -1 .. 1 */
static void EngVoiceMix(EngVoice *v,float *acc,int frames)
{   const EngProf *p; const float *wave; int i, upd=0, src, exh, snd; float gl, gr, want, dt=1.0f/OUT_RATE, tgtF0, tunnel;
    LONG s=v->seq;
    if(g_engTab!=1) return;
    if(s!=v->seen){ v->seen=s; v->age=0; upd=1; } else v->age+=frames*dt;
    if(!v->on){ if(!upd) return; memset((char*)v+offsetof(EngVoice,on),0,sizeof(EngVoice)-offsetof(EngVoice,on)); v->on=1; v->gear0=v->gear; v->id0=v->id; v->rnd=0x9e3779b9u*(unsigned)(v-g_eng+1); v->rev01=-1; v->load=1; v->cycAmp=1; v->cycPitch=1; v->nBlast=NITRO_BLAST*2; }
    snd=g_engSound[v->bike]; p=&g_engProf[snd]; if(snd!=v->snd0){ v->snd0=snd; v->take.on=0; v->f0=0; }   /* (another bike in this voice) */
    exh=g_engTakes && !g_engOld; src=(v->flags&1) && !exh?ENG_NITRO:p->cls; wave=g_engWave[src];
    want=(v->age<0.15f && v->volCb>-9000)?1.0f:0.0f;
    if(want==0 && v->level<0.0005f){ v->on=0; return; }
    /* his own engine: the slider's curve half as steep (it left him 16 dB down at 80 %, 8 at 100 % with the master at 82 - user, 2026-12-27 "i can barely hear it at 100%"), the fade with
       distance after the race as before; the rivals' as they were */
    gl=(v==g_eng && exh)?(float)Gain(v->volCb>-3000?v->volCb/2:v->volCb+1500)*1.8f:(float)Gain(v->volCb)*ENG_MAKEUP; gr=gl; if(v->panCb>0) gl*=(float)Gain(-v->panCb); else if(v->panCb<0) gr*=(float)Gain(v->panCb);
    tunnel=(v->flags&2)?1.0f:0.0f;
    if(exh){ if(!(v->flags&1)) v->nLev=0; else if(v->nLev==0){ v->nLev=1; v->nBlast=0; v->nT=0; v->bark=0.18f; v->cut=0; } }   /* the nitro fires */
    if(upd){   /* a new frame from the game: load from the revs' slope, gear changes */
        float r=(v->revs-0x2000)/(float)(0xffff-0x2000), d;
        if(r<0) r=0; if(r>1.02f) r=1.02f;
        if(v->id!=v->id0){ v->id0=v->id; v->gear0=v->gear; v->rev01=-1; }   /* another bike in this voice */
        if(v->rev01<0){ v->rev01=r; v->revPrev=r; v->f0=0; }
        d=r-v->revPrev; v->revPrev=r; v->rev01=r;
        v->loadT = d<-0.0005f ? 0.15f : (r<0.04f ? 0.5f : 1.0f);
        if(v->gear!=v->gear0){
            if(v->gear>v->gear0 && v->rev01>0.15f){ v->cut=0.07f; v->bark=0.11f; FxHitGo(&v->clunk,FX_CLUNK,1.0f); }
            else if(v->gear<v->gear0){ v->blip=0.12f; FxHitGo(&v->clunk,FX_CLUNK,0.75f); v->popT=0.45f; }
            v->gear0=v->gear; } }
    /* the original's pitch: playback rate revs x Doppler / 512 (engine_sound.c), one loop each len samples of it */
    {   float rv=(float)v->revs, top=0x2000+0.9f*(0xffff-0x2000);   /* near the redline the pitch climbs a third as fast, and dips a little on the limiter (user, 2026-11-30:
                                                                     "when the bike is overreving it makes an annoying noise can you reduce the pitch or tone of it please") */
        if(rv>top) rv=top+(rv-top)*0.33f;
        if(v->rev01>0.985f) rv*=0.96f;
        tgtF0=rv*(v->dop>0?v->dop:256)/512.0f/g_engLen[src]*p->pitch*(v->blip>0?1.08f:1.0f); }
    if(exh){ const EngTake *t=&g_take[snd]; float rv=(float)(v->revs<0x2000?0x2000:v->revs)/65536.0f; if(rv>0.95f) rv=0.95f+(rv-0.95f)*0.5f; if(v->rev01>0.985f) rv*=0.985f;
        tgtF0=t->top*powf(rv,t->pw)*(v->dop>0?v->dop:256)/256.0f*(v->blip>0?1.08f:1.0f); }   /* the take's own idle .. its top */
    if(v->nLev>0){ v->loadT=1; v->popT=0; }   /* (the nitro: on the throttle, whatever the game's revs do) */
    if(v->f0<=0) v->f0=tgtF0;
    for(i=0;i<frames;i++){
        float out, x, amp, lpHz, c, k=v->rev01;
        double inc, pos; int j;
        v->level+=(want-v->level)*0.0015f;
        v->f0+=(tgtF0-v->f0)*0.0012f;   /* ~20 ms: the game's revs step a frame at a time */
        v->load+=((v->blip>0?1.0f:v->loadT)-v->load)*0.0004f;
        if(v->cut>0) v->cut-=dt; else if(v->bark>0) v->bark-=dt;
        if(v->blip>0) v->blip-=dt; if(v->popT>0) v->popT-=dt;
        /* the nitro's revs: up in ~60 ms with a flick over the top, away in ~400 */
        {   float w=0; if(v->nLev>0){ v->nT+=dt; w=NITRO_REV+NITRO_CLIMB*(v->nT<2?v->nT*0.5f:1)+(v->nT<0.30f?0.08f*(1-v->nT/0.30f):0); }
            v->nRev+=(w-v->nRev)*(w>v->nRev?0.0009f:(v->nLev>0?0.0004f:0.00006f)); }
        /* the loop, one cycle after another, each a little different */
        inc=(double)v->f0*(1+v->nRev)*v->cycPitch*dt; v->ph+=inc;
        if(v->ph>=1.0){ v->ph-=1.0; if(v->ph>=1.0) v->ph=0; v->cycAmp=1.0f+p->rough*EngRand(v); v->cycPitch=1.0f+p->rough*0.25f*EngRand(v);
            if(v->cut<=0 && (v->load<0.35f || v->popT>0) && k>0.3f && EngRand(v)>(v->popT>0?0.3f:0.75f)) if(v->popWait<=0){ FxHitGo(&v->pops[v->popN^=1],FX_POP,0.6f+0.2f*(1+EngRand(v))); v->popWait=OUT_RATE*45/1000; } }   /* an overrun pop */
        pos=v->ph*ENG_TAB; j=(int)pos; if(j>=ENG_TAB) j=ENG_TAB-1;
        x=wave[j]+(wave[j+1]-wave[j])*(float)(pos-j);
        if(exh) x=TakeNext(&v->take,&g_take[snd],v->f0*(1+v->nRev)*v->cycPitch,v->load,&v->rnd);
        amp=v->cycAmp*(0.55f+0.45f*v->load);
        if(v->cut>0) amp*=0.15f;
        else if(v->bark>0) amp*=1.25f;
        amp*=1+v->nRev*0.9f;   /* (louder with it) */
        if(k>0.985f && v->nRev<0.05f && ((int)(v->thPh*18.0)&1)) amp*=0.55f;   /* the rev limiter (softer: was 0.25, a harsh chop) */
        v->thPh+=dt;
        x*=amp;
        /* a breath of exhaust noise, louder on the throttle (the old loops only: the recorded engines have their own); the pops */
        if(!exh){ float n=EngRand(v); v->nlp+=(n-v->nlp)*0.2f; x+=v->nlp*p->breath*(0.4f+0.6f*v->load)*(0.6f+0.4f*fabsf(x)); }
        if(v->popWait>0) v->popWait--; x+=FxHitNext(&v->pops[0])+FxHitNext(&v->pops[1]);
        /* darker off the throttle and low in the revs */
        lpHz=2500.0f+(p->bright-2500.0f)*(0.35f+0.65f*v->load)*(0.6f+0.4f*(k<1?k:1));
        if(k>0.97f && v->nRev<0.05f) lpHz*=0.6f;   /* (on the limiter: duller, not a shriek) */
        if(exh) lpHz*=k_takeWarm[(v->flags&4)!=0][snd];
        c=1.0f-(float)exp(-6.2831853*lpHz/OUT_RATE); v->lp+=(x-v->lp)*c; v->lp2+=(v->lp-v->lp2)*c;
        out=v->lp2; if(exh){ v->deep+=(out-v->deep)*0.0353f; out=TAKE_TOP*(float)tanh((out-v->deep*TAKE_DEEP)*k_takeLoud[snd]*k_takeDrive[(v->flags&4)!=0][snd]/TAKE_TOP); }   /* (the deepest notes, under ~250 Hz, held back 5 dB: they would use up the room) */
        out+=FxHitNext(&v->clunk);   /* the gearbox's clunk */
        /* the nitro: its snap of gas, its light hiss (up in ~50 ms, away in ~200) */
        if(v->nLev>0 || v->nRoar>0.001f){ int q=(int)v->nPos; float a=k_nitroRoar[q], z=k_nitroRoar[q+1<NITRO_ROAR?q+1:0];
            out+=(a+(z-a)*(v->nPos-q))/32768.0f*v->nRoar*0.45f; v->nPos+=0.5f; if(v->nPos>=NITRO_ROAR) v->nPos-=NITRO_ROAR; v->nRoar+=(v->nLev-v->nRoar)*(v->nLev>0?0.0004f:0.0001f); }
        if(v->nBlast<NITRO_BLAST*2-2){ int q=v->nBlast>>1; out+=(k_nitroBlast[q]+k_nitroBlast[q+(v->nBlast&1)])/65536.0f*1.9f; v->nBlast++; }
        if(g_engDb!=0) out*=(float)pow(10.0,g_engDb/20.0);
        /* gain, a soft limit only above full scale, DC out */
        out*=p->gain*0.9f; if(out>1.0f) out=2.0f-1.0f/out; else if(out<-1.0f) out=-2.0f-1.0f/out;
        v->dc+=(out-v->dc)*0.0005f; out-=v->dc;
        /* a tunnel: two echoes off the walls */
        { int e1=(v->echoPos-1900+ENG_ECHO)%ENG_ECHO, e2=(v->echoPos-3300+ENG_ECHO)%ENG_ECHO; float wet=tunnel*(v->echo[e1]*0.42f+v->echo[e2]*0.26f);
          v->echo[v->echoPos]=out+wet*0.35f; v->echoPos=(v->echoPos+1)%ENG_ECHO; out+=wet; }
        out*=v->level;
        acc[i*2]+=out*gl; acc[i*2+1]+=out*gr; } }

static void EngMix(float *acc,int frames){ int i; for(i=0;i<ENG_VOICES;i++) EngVoiceMix(&g_eng[i],acc,frames); }
