/* GPU renderer, shim side (included by rrddraw.c; every race is drawn by it).  The game side is src\render\gpu_scene.c, the interface src\platform\gpu_api.h.
 *
 * In a GPU race the game no longer rasterises its world into the 8-bit frame: its frame driver hands every polygon to RR_GpuQuad (sub-pixel vertices,
 * texture coordinates, the texture's bitmap), in its own painter's order.  At the next present the window shows three layers, all through the SDL renderer
 * at the window's own resolution:
 *   background  the 8-bit frame as it was when the frame driver started (RR_GpuSceneBegin: the sky panorama; below the viewport the dashboard)
 *   world       the polygons, drawn by the GPU: perspective-correct (each quad is cut into small cells along the projective map of its texture rectangle,
 *               see GpuEmitQuad), bilinear filtering, a box-filtered RGBA mip chain per texture with the level picked per cell
 *   overlay     everything the game drew into the viewport after the scene began (HUD, messages): RR_GpuSceneBegin filled the viewport with a marker
 *               colour that no picture uses, so the pixels that are no longer that colour are the ones drawn on top
 * Nothing the game reads changes: the game state is the same as the original game's.
 */
#include "../gpu_api.h"
#include "../arsenal_api.h"   /* the player's weapons in a Big Game (src/race/arsenal.c; shop.inc, weapons.inc) */

static void W3Blood(int fw, int fh); static void W3Draw(int w, int h, const SDL_FRect *r); static void W3RaceEnd(void); static int W3Replaces(const RrGpuQuad *q); static void W3SceneBegin(void); static void W3StartPal(Pal *p);   /* world3d.inc (true-3D world) */
static const PALETTEENTRY *volatile g_cdPal;   /* the race start countdown (weather.inc RR_RaceCountdown): its frames drawn with the race palette, not the dimmed one */
static Pal *GpuCdPal(void){ static Pal p; const PALETTEENTRY *e=g_cdPal; if(!e) return g_primary?g_primary->pal:NULL; memcpy(p.e,e,sizeof p.e); return &p; }
static void WxUpdate(void); static void WxBatchMod(SDL_Texture *t, int on); static void WxParticles(int fw, int fh); static void WxLeaves(int fw, int fh); static void WxPanel(int w, int h); static void WxGlare(int fw, int fh); static void CdDraw(int fw, int fh);   /* weather.inc */
static int WpClubSprite(int spr); static int WpChainPose(int spr); static int WpRidingPose(int spr); static int WpPicture(void); static int WpPlayerPic(int spr); static void WpClubCut(DWORD *px, int w, int h, int spr); static void WpSwingLive(int pi, int spr, int pw, int ph, int wpn, SDL_Texture *mk); static void WpWhipCut(DWORD *px, const BYTE *lab, int W, int H, int spr); static void WpWhipLive(int pi, unsigned key, int spr);   /* weapons.inc */
static int g_gpuOn;                    /* this race is drawn by the GPU renderer (RR_GpuRace at the race start) */
static int g_gpuScene;                 /* a scene (background + polygon list) is ready to compose */
static BYTE *g_gpuBg; static int g_gpuBgW, g_gpuBgH, g_gpuBgCap; static int g_gpuClip[4];
static int TxUpRows(SDL_Texture *t, const DWORD *px, int w, int y0, int y1);   /* (world3d.inc) */
static int HsCover(int *c0, int *c1);   /* (hdsky.inc) */
static int g_gpuCov[2];   /* the rows of the view the HD sky hides this scene */
static int g_cmGen;   /* (another course map: GpuDrawExtras' kept picture of it is old) */
static int g_gpuMarkStale = -1;   /* (rows converted: background, overlay; frames; whole frames - logged with RR_PROFILE) */
static int g_gpuMark = 255, g_gpuMarkPrev = -1;   /* marker colour of this scene / of the scene before (stale marker pixels in the background) */
static unsigned g_gpuFrame;            /* scene counter (texture ages) */
/* the clock of the weather and a blow's reaction: the real one - but in a race recorded with its sound (test switch RR_SNDSTEP_HZ) so many pictures a second, however long each takes to save */
static void FilmQpc(LARGE_INTEGER *t)
{   static double hz = -1; if (hz < 0) { const char *e = getenv("RR_SNDSTEP_HZ"); hz = e ? atof(e) : 0; }
    if (hz >= 10) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); t->QuadPart = (LONGLONG)((g_gpuFrame + 1.0) / hz * f.QuadPart); } else QueryPerformanceCounter(t); }
static DWORD g_gpuPal;                 /* palette the textures were built with */
static SDL_Texture *g_gpuOv;           /* overlay layer */
static int g_gpuRiderQ; static unsigned long g_gpuRiderFrames, g_gpuFrames;   /* rider tiles this scene; scenes with riders / all scenes this race (logged at the race end: test_gpu.ps1 checks it) */

/* ---------------------------------------------------------------- polygon list */
typedef struct GpuBatch { SDL_Texture *t; int v0, nv, i0, ni; int clip[4]; } GpuBatch;
static SDL_Vertex *g_gv; static int g_gnv, g_gvCap;
static int *g_gi; static int g_gni, g_giCap;
static GpuBatch *g_gb; static int g_gnb, g_gbCap;
static void *GpuGrow(void *p, int *cap, int need, int elem){ int n=*cap?*cap:1024; void *q; if(need<=*cap) return p; while(n<need) n*=2; q=realloc(p,(size_t)n*elem); if(!q) return NULL; *cap=n; return q; }
static void GpuListReset(void){ g_gnv=0; g_gni=0; g_gnb=0; }
/* room for nv more vertices / ni more indices in a batch for texture t and this clip: returns the first vertex index, -1 = out of memory */
static int GpuBatchFor(SDL_Texture *t, const int *clip, int nv, int ni)
{   GpuBatch *b; void *p;
    if(!(p=GpuGrow(g_gv,&g_gvCap,g_gnv+nv,sizeof *g_gv))) return -1; g_gv=(SDL_Vertex*)p;
    if(!(p=GpuGrow(g_gi,&g_giCap,g_gni+ni,sizeof *g_gi))) return -1; g_gi=(int*)p;
    b=g_gnb?&g_gb[g_gnb-1]:NULL;
    if(!b || b->t!=t || memcmp(b->clip,clip,sizeof b->clip)){
        if(!(p=GpuGrow(g_gb,&g_gbCap,g_gnb+1,sizeof *g_gb))) return -1; g_gb=(GpuBatch*)p;
        b=&g_gb[g_gnb++]; b->t=t; b->v0=g_gnv; b->nv=0; b->i0=g_gni; b->ni=0; memcpy(b->clip,clip,sizeof b->clip); }
    return g_gnv; }
static void GpuAddTri(int a,int b,int c){ GpuBatch *bt=&g_gb[g_gnb-1]; int base=g_gnv-bt->nv; (void)base; g_gi[g_gni++]=a-bt->v0; g_gi[g_gni++]=b-bt->v0; g_gi[g_gni++]=c-bt->v0; bt->ni+=3; }

/* ---------------------------------------------------------------- textures */
/* one entry per distinct picture: the bitmap's address, size, pitch, colour key and a hash of its contents (the game streams new sprite sets into the
   same memory, and the rider tiles are recomposed for every rider), with an RGBA mip chain of SDL textures */
#define GPU_TEXSLOTS 8192
typedef struct GpuTex { const BYTE *bits; int rspr; int w, h, pitch, key; DWORD hash; int nl; SDL_Texture *lv[RRG_MAXMIP + 4]; unsigned used; int hd, hdg, lox, loy; } GpuTex;   /* hd = extra fine levels (2: lv[0] is the 4x picture, hdtex.inc); hdg = g_hdGen it was made with; lox, loy = where the sprite's own pixel 0, 0 is in the picture (an HD Rider in-between: hdrider.inc), else 0 */
static const DWORD *RcTrueLut(void); static const DWORD *RcOrigLut(void); static const DWORD *RcRacePal(void);   /* ridercol.inc */
static int HdTexOn(void); static const DWORD *HdTexFind(const char *name8, int w, int h, const BYTE *bits, int pitch); static int g_hdGen, g_hdPolice;   /* hdtex.inc */
static int HdCarVariants(const char *name8); static const DWORD *HdCarVariantPx(const char *name8, int w, int h, int var);   /* hdtex.inc: more traffic cars */
static void HrStats(void);   /* hdrider.inc: RR_SCENELOG */
static int g_hdTrackHint;   /* hdtex.inc HdTrack: the track to look in instead of the game's (world3d.inc W3Tex, around its look-ups; 0 = the game's) */
static GpuTex g_gt2[GPU_TEXSLOTS]; static int g_gtN;
static DWORD GpuPalSum(Pal *p){ DWORD s=0; int i; if(!p) return 0; for(i=0;i<256;i++) s=s*31+((DWORD)p->e[i].peRed<<16|(DWORD)p->e[i].peGreen<<8|p->e[i].peBlue); return s; }
static void GpuTexFree(GpuTex *e){ int i; for(i=0;i<e->nl;i++) if(e->lv[i]) SDL_DestroyTexture(e->lv[i]); memset(e,0,sizeof *e); }
static void GpuTexDropAll(void){ int i; for(i=0;i<GPU_TEXSLOTS;i++) if(g_gt2[i].bits) GpuTexFree(&g_gt2[i]); g_gtN=0; }
static DWORD GpuHashBits(const BYTE *b,int w,int h,int pitch)
{   DWORD hs=2166136261u; int y, x; for(y=0;y<h;y++){ const BYTE *r=b+(size_t)y*pitch; int n4=w>>2; const DWORD *q=(const DWORD*)r; for(x=0;x<n4;x++) hs=(hs^q[x])*16777619u; for(x=n4*4;x<w;x++) hs=(hs^r[x])*16777619u; } return hs; }
/* per scene: the content hash of every bitmap is computed once (most are used by many polygons) */
#define GPU_MEMO 2048
static struct { const BYTE *bits; int w, h; unsigned frame; DWORD hash; } g_gpuMemo[GPU_MEMO];
static DWORD GpuHashMemo(const BYTE *b,int w,int h,int pitch,int snap)
{   unsigned k=(((unsigned)(size_t)b>>4)*2654435761u ^ (unsigned)w*31u ^ (unsigned)h)%GPU_MEMO; DWORD hs;
    if(snap) return GpuHashBits(b,w,h,pitch);   /* rider tiles change between polygons */
    if(g_gpuMemo[k].bits==b && g_gpuMemo[k].w==w && g_gpuMemo[k].h==h && g_gpuMemo[k].frame==g_gpuFrame) return g_gpuMemo[k].hash;
    hs=GpuHashBits(b,w,h,pitch); g_gpuMemo[k].bits=b; g_gpuMemo[k].w=w; g_gpuMemo[k].h=h; g_gpuMemo[k].frame=g_gpuFrame; g_gpuMemo[k].hash=hs; return hs; }
/* the RGBA picture of the bitmap through the palette; colour-key texels get alpha 0 and the colour of their opaque neighbours (so bilinear filtering does
   not pull a dark fringe in from the transparent black) */
static DWORD *GpuExpand(const BYTE *b,int w,int h,int pitch,int key,Pal *pal)
{   DWORD lut[256], *px=(DWORD*)malloc((size_t)w*h*4); int x, y, i, pass; PALETTEENTRY black[256]; const PALETTEENTRY *pe;
    if(!px) return NULL; memset(black,0,sizeof black); pe=pal?pal->e:black;
    for(i=0;i<256;i++) lut[i]=0xFF000000u|((DWORD)pe[i].peRed<<16)|((DWORD)pe[i].peGreen<<8)|pe[i].peBlue;
    if(key) lut[0]=0;
    for(y=0;y<h;y++){ const BYTE *r=b+(size_t)y*pitch; for(x=0;x<w;x++) px[y*w+x]=lut[r[x]]; }
    if(key) for(pass=0;pass<3;pass++){ int changed=0;   /* grow the colours of opaque texels into the transparent ones (alpha stays 0) */
        for(y=0;y<h;y++) for(x=0;x<w;x++){ DWORD *p=&px[y*w+x]; int n=0, r=0, g=0, bl=0, k; static const int dx[4]={-1,1,0,0}, dy[4]={0,0,-1,1};
            if(*p & 0xFF000000u || (*p & 0x00FFFFFFu)) continue;
            for(k=0;k<4;k++){ int xx=x+dx[k], yy=y+dy[k]; DWORD q; if(xx<0||yy<0||xx>=w||yy>=h) continue; q=px[yy*w+xx]; if(!(q&0xFF000000u) && !(q&0x00FFFFFFu)) continue; r+=(q>>16)&255; g+=(q>>8)&255; bl+=q&255; n++; }
            if(n){ r/=n; g/=n; bl/=n; if(!(r|g|bl)) bl=1; *p=((DWORD)r<<16)|((DWORD)g<<8)|(DWORD)bl; changed=1; } }
        if(!changed) break; }
    return px; }
static SDL_Texture *GpuUpload(const DWORD *px,int w,int h)
{   SDL_Texture *t=SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,w,h);
    if(!t) return NULL; SDL_UpdateTexture(t,NULL,px,w*4); SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t,SDL_SCALEMODE_LINEAR); return t; }
/* next mip level: 2x2 box filter, colours weighted by alpha (an odd size keeps its last row / column) */
static DWORD *GpuHalve(const DWORD *s,int w,int h,int *ow,int *oh)
{   int nw=w>1?w/2:1, nh=h>1?h/2:1, x, y; DWORD *d=(DWORD*)malloc((size_t)nw*nh*4); if(!d) return NULL;
    for(y=0;y<nh;y++) for(x=0;x<nw;x++){ int a=0, r=0, g=0, b=0, cr=0, cg=0, cb=0, n=0, i, j;
        for(j=0;j<2;j++) for(i=0;i<2;i++){ int xx=x*2+i, yy=y*2+j; DWORD p; if(xx>=w) xx=w-1; if(yy>=h) yy=h-1; p=s[yy*w+xx]; { int pa=p>>24; a+=pa; r+=((p>>16)&255)*pa; g+=((p>>8)&255)*pa; b+=(p&255)*pa; cr+=(p>>16)&255; cg+=(p>>8)&255; cb+=p&255; n++; } }
        if(a){ r/=a; g/=a; b/=a; } else { r=cr/n; g=cg/n; b=cb/n; }
        d[y*nw+x]=((DWORD)(a/n)<<24)|((DWORD)r<<16)|((DWORD)g<<8)|(DWORD)b; }
    *ow=nw; *oh=nh; return d; }
/* which of its family's pictures a traffic car shows (cv: 0 = the original, 1..nv = the variants, hdtex.inc HdCarVariants) and in which paint
   (cc: 0 = its own, 1..GC_NCOL = g_gcCol) - chosen at random when the car first shows (its record, RrGpuQuad.objId, and the vehicle spawned
   in it), kept until the record holds another vehicle.  Two cars in five keep their own paint */
#define GC_NCOL 14
static void GpuCarPick(unsigned id, int nv, int *cv, int *cc)
{   /* (a car is its record and the vehicle it was spawned as - record +0x1fc, road\road_features.c: kept for as long as the record holds that vehicle.  It had
       been "a record not drawn for 90 scenes is a new car": at the edge of the draw distance, behind a truck, or at a high frame rate (90 scenes = 0.4 s at 250 fps)
       a car dropped out of sight for a moment and came back in another paint - user, 2026-12-01 "some of the cars in the city are randomly changing colours") */
    static struct { unsigned id, last, r; int var; } t[128]; static unsigned seq = 0x9e3779b9u; int i, old = 0, var = id ? *(const signed char *)((const char *)(size_t)id + 0x1fc) : 0; unsigned r;
    for (i = 0; i < 128; i++) if (t[i].id == id && t[i].var == var && t[i].last) break;
    if (i < 128) { t[i].last = g_gpuFrame ? g_gpuFrame : 1; r = t[i].r; }
    else { for (i = 1; i < 128; i++) if (t[i].last < t[old].last) old = i;   /* (the one seen longest ago makes way) */
        seq = seq * 1664525u + 1013904223u ^ id * 2654435761u ^ (unsigned)g_gpuFrame; seq = seq * 1664525u + 1013904223u;
        t[old].id = id; t[old].var = var; t[old].last = g_gpuFrame ? g_gpuFrame : 1; t[old].r = r = seq; }
    *cv = (int)((r >> 4) % (unsigned)(nv + 1));
    *cc = ((r >> 12) % 100u) < 40u ? 0 : 1 + (int)((r >> 20) % GC_NCOL);
    {   static int force = -1; if (force < 0) { const char *e = getenv("RR_CARPAINT"); force = e && *e ? atoi(e) : 0; }   /* test switch RR_CARPAINT=<1..14>: every car in that paint, its family's original picture */
        if (force > 0 && force <= GC_NCOL) { *cv = 0; *cc = force; } } }
/* a car's paint in another colour - as the game's palette swap of its riders (user, 2026-11-15: "colour some of the variety cars dynamically by
   using a palette swap ... more colours"): the paint = the main hue of the saturated pixels of the ORIGINAL texture (orig, w x h: not the glass,
   chrome, tyres, lights); in dst (the same picture or its 4x HD one, dw x dh) the pixels there of about that hue - and the pale reflections on the
   paint - take colour col, each keeping its brightness and saturation relative to the paint's mean (its shading).  0 = no coloured paint (a white,
   silver or black car: left as it is) */
static const BYTE g_gcCol[GC_NCOL][3] = { { 170, 22, 28 }, { 92, 16, 26 }, { 24, 38, 98 }, { 32, 74, 172 }, { 22, 84, 48 }, { 22, 112, 118 }, { 22, 22, 24 },
    { 178, 181, 186 }, { 236, 236, 232 }, { 222, 180, 24 }, { 214, 104, 22 }, { 188, 162, 108 }, { 84, 38, 112 }, { 62, 64, 68 } };   /* (deep red, maroon, navy,
    royal blue, racing green, teal, black, silver, white, yellow, orange, beige gold, purple, charcoal) */
static void GcHsv(DWORD p, float *h, float *s, float *v)
{   float r = ((p >> 16) & 255) / 255.0f, g = ((p >> 8) & 255) / 255.0f, b = (p & 255) / 255.0f, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx - mn;
    *v = mx; *s = mx > 0 ? d / mx : 0;
    if (d <= 0) *h = 0; else if (mx == r) *h = fmodf((g - b) / d / 6.0f + 1.0f, 1.0f); else if (mx == g) *h = ((b - r) / d + 2) / 6.0f; else *h = ((r - g) / d + 4) / 6.0f; }
static DWORD GcRgb(DWORD a, float h, float s, float v)
{   float r, g, b, f, pp, qq, tt; int i;
    if (v > 1) v = 1; if (v < 0) v = 0; if (s > 1) s = 1; if (s < 0) s = 0;
    h = h * 6; i = (int)floorf(h); f = h - i; pp = v * (1 - s); qq = v * (1 - s * f); tt = v * (1 - s * (1 - f));
    switch (((i % 6) + 6) % 6) { case 0: r = v; g = tt; b = pp; break; case 1: r = qq; g = v; b = pp; break; case 2: r = pp; g = v; b = tt; break;
        case 3: r = pp; g = qq; b = v; break; case 4: r = tt; g = pp; b = v; break; default: r = v; g = pp; b = qq; }
    return (a & 0xFF000000u) | ((DWORD)(r * 255 + 0.5f) << 16) | ((DWORD)(g * 255 + 0.5f) << 8) | (DWORD)(b * 255 + 0.5f); }
static int GcOld(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDCARPAINT") != NULL; return old; }
/* a car's 4x picture scaled to the original's brightness, not to its hue: the redrawn cars are not quite the originals' colours, and the three channels' own scales turned black
   Mazdas teal, white pickups pink and their plates lilac (user 2027-01-02) */
static void GcScale(double *f) { double a = f[0] * 0.30 + f[1] * 0.59 + f[2] * 0.11; if (!GcOld()) f[0] = f[1] = f[2] = a > 0.97 && a < 1.03 ? 1.0 : a; }
static int GcIsCar(const char *nm)
{   static const char *const k[] = { "GOLF", "HONDA", "JETTA", "MAZDA", "MZDRX", "MZRX", "MIATA", "MUSTX", "PICKPC", "PICKPG", "PICKUP", "PORCH", "SAAB", "TAXI", "TERC", "VANG", "VANC", "VANS", "VETTE", "POLICES" }; int i;
    for (i = 0; i < (int)(sizeof k / sizeof k[0]); i++) if (!_strnicmp(nm, k[i], strlen(k[i]))) return 1;
    return 0; }
static float GcHd(float a, float b) { float d = fabsf(a - b); return d > 0.5f ? 1 - d : d; }
/* the same on a 4x picture, by that picture's own pixels (user 2027-01-02 "check all cars ... irregular palette problems"): the small original's paint, pixel for pixel, no longer
   lies where the redrawn car's is - unpainted blotches on the Golfs' bonnets, painted squares in the Hondas' and Saab's glass, and some views of a car repainted, others not.
   Paint = about the main hue and at least half as saturated as the paint's mean; its pale reflections (bright, about that hue) go with it; glass, chrome, plates, lamps do not.
   RR_OLDCARPAINT=1 as before.  0 = no coloured paint */
static int GpuCarPaintHd(DWORD *dst, int w, int h, int col)
{   int hist[36], i, x, y, n0 = 0, best = 0, hv[64], q = 0, nb = 0, nw = 0; float h0, c0, th, ts, tv, vm = 0, sm = 0, sx = 0, sy = 0, hh, ss, vv, *wt, *wb; DWORD c;
    memset(hist, 0, sizeof hist); memset(hv, 0, sizeof hv);
    for (i = 0; i < w * h; i++) if ((dst[i] >> 24) >= 128) { GcHsv(dst[i], &hh, &ss, &vv); if (vv > 0.18f) { n0++; if (ss > 0.22f) hist[(int)(hh * 36) % 36]++; } }
    for (i = 1; i < 36; i++) if (hist[i] + hist[(i + 1) % 36] + hist[(i + 35) % 36] > hist[best] + hist[(best + 1) % 36] + hist[(best + 35) % 36]) best = i;
    if (!n0 || (hist[best] + hist[(best + 1) % 36] + hist[(best + 35) % 36]) * 100 < n0 * 30) return 0;
    c0 = (best + 0.5f) / 36;
    for (i = 0; i < w * h; i++) if ((dst[i] >> 24) >= 128) { GcHsv(dst[i], &hh, &ss, &vv); if (ss > 0.22f && vv > 0.18f && GcHd(hh, c0) < 0.06f) { sx += (float)cos(hh * 6.2831853f); sy += (float)sin(hh * 6.2831853f); vm += vv; sm += ss; nb++; } }
    h0 = (float)(atan2(sy, sx) / 6.2831853); if (h0 < 0) h0 += 1; vm /= nb; sm /= nb;
    for (i = 0; i < w * h; i++) if ((dst[i] >> 24) >= 128) { GcHsv(dst[i], &hh, &ss, &vv); if (ss < 0.12f && vv > vm * 1.15f) nw++; }
    if (nw * 100 > n0 * 14) return 0;   /* (a white bonnet or roof: a two-colour car, the Peninsula's cream van - 18 % and up, every other car 11 or less: left as it is) */
    if (!(wt = (float *)calloc((size_t)w * h * 2, sizeof(float)))) return 0;
    wb = wt + (size_t)w * h;
    for (i = 0; i < w * h; i++) if ((dst[i] >> 24) >= 128) { float a, b, d; GcHsv(dst[i], &hh, &ss, &vv); d = GcHd(hh, h0);
        a = (ss / sm - 0.35f) / 0.25f;                                                                              /* the paint: as saturated as it ... */
        if (vv > vm * 0.9f) { b = (ss - 0.05f) / 0.05f; if (b > a) a = b; }                                         /* ... or a bright reflection in it, of its hue */
        if (ss > sm * 1.6f && d > 0.04f) a = 0;                                                                     /* (a lamp's glass) */
        b = (0.11f - d) / 0.03f; if (b < a) a = b; b = (vv - 0.06f) / 0.06f; if (b < a) a = b;
        wt[i] = a < 0 ? 0 : a > 1 ? 1 : a; if (wt[i] > 0.5f) { hv[(int)(vv * 63)]++; q++; } }
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int dx, dy, n = 0; float a = 0;                                /* (no lone specks either way: each pixel as those round it) */
        if ((dst[y * w + x] >> 24) < 128) continue;
        for (dy = -2; dy <= 2; dy++) for (dx = -2; dx <= 2; dx++) if (x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h && (dst[(y + dy) * w + x + dx] >> 24) >= 128) { a += wt[(y + dy) * w + x + dx]; n++; }
        a = a / n; a = (a - 0.25f) * 2; wb[y * w + x] = a < 0 ? 0 : a > 1 ? 1 : a; }
    c = 0xFF000000u | ((DWORD)g_gcCol[col - 1][0] << 16) | ((DWORD)g_gcCol[col - 1][1] << 8) | g_gcCol[col - 1][2]; GcHsv(c, &th, &ts, &tv);
    {   int t = 0; float p95; for (i = 63; i > 0; i--) { t += hv[i]; if (t * 20 >= q) break; } p95 = (i + 0.5f) / 63 / vm; if (p95 > 1 && p95 * tv > 1) tv = 1 / p95; }   /* (a light paint's brightest parts just white) */
    for (i = 0; i < w * h; i++) if (wb[i] > 0) { DWORD p = dst[i], o; int k; float a = wb[i]; GcHsv(p, &hh, &ss, &vv); ss /= sm; if (ss > 1.4f) ss = 1.4f;
        o = GcRgb(p, th, ts < 0.1f ? ts : ts * ss, vv / vm * tv);
        for (k = 0; k < 24; k += 8) { int u = (int)((p >> k) & 255), v = (int)((o >> k) & 255); p = (p & ~(255u << k)) | ((DWORD)(u + (v - u) * a + 0.5f) << k); } dst[i] = p; }
    free(wt); return 1; }
static int GpuCarPaint(DWORD *dst, int dw, int dh, const DWORD *orig, int w, int h, int col)
{   int hist[36], i, x, y, n0 = 0, best = 0, sc = w > 0 ? dw / w : 1, nb = 0; float h0, th, ts, tv, lt = 0, vm = 0, sm = 0, hh, ss, vv; BYTE *m; DWORD *src;
    if (col < 1 || col > GC_NCOL || w <= 0 || h <= 0 || sc < 1) return 0;
    if (sc > 1 && !GcOld()) return GpuCarPaintHd(dst, dw, dh, col);
    memset(hist, 0, sizeof hist);
    for (i = 0; i < w * h; i++) if ((orig[i] >> 24) >= 128) { n0++; GcHsv(orig[i], &hh, &ss, &vv); if (ss > 0.22f && vv > 0.18f) hist[(int)(hh * 36) % 36]++; }
    for (i = 1; i < 36; i++) if (hist[i] > hist[best]) best = i;
    if (!n0 || (hist[best] + hist[(best + 1) % 36] + hist[(best + 35) % 36]) * 100 < n0 * 12) return 0;   /* (no coloured paint) */
    h0 = (best + 0.5f) / 36;
    if (!(m = (BYTE *)calloc((size_t)w * h, 1))) return 0;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { DWORD p = orig[y * w + x]; if ((p >> 24) < 128) continue; GcHsv(p, &hh, &ss, &vv);
        if (ss > 0.12f && vv > 0.10f && GcHd(hh, h0) < 0.09f) m[y * w + x] = 2; }   /* (2 = paint) */
    for (y = 1; y < h - 1; y++) for (x = 1; x < w - 1; x++) if (!m[y * w + x] && (orig[y * w + x] >> 24) >= 128) {   /* (3 = a pale speck inside the paint - a highlight in it, mostly
                                                                                   surrounded by paint: painted too - left as it was, a car repainted red kept white blotches over its bonnet: user, 2026-12-03 "The red car here isnt painted properly") */
        int dx, dy, np = 0; for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++) if ((dx || dy) && m[(y + dy) * w + x + dx] == 2) np++;
        if (np >= 5) m[y * w + x] = 3; }
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) if (m[y * w + x] == 2) {   /* a pixel of slack round it (the HD picture is not pixel-exact) */
        if (x > 0 && !m[y * w + x - 1]) m[y * w + x - 1] = 1; if (x < w - 1 && !m[y * w + x + 1]) m[y * w + x + 1] = 1;
        if (y > 0 && !m[(y - 1) * w + x]) m[(y - 1) * w + x] = 1; if (y < h - 1 && !m[(y + 1) * w + x]) m[(y + 1) * w + x] = 1; }
    if (!(src = (DWORD *)malloc((size_t)dw * dh * 4))) { free(m); return 0; }
    memcpy(src, dst, (size_t)dw * dh * 4);   /* (dst may be orig itself) */
    {   int nm = 0;
        for (y = 0; y < dh; y++) for (x = 0; x < dw; x++) { DWORD p = src[y * dw + x]; int mk = m[(y / sc) * w + x / sc]; if (!mk || (p >> 24) < 128) continue;
            if (mk == 3) continue;   /* (the specks: not counted) */
            nm++; GcHsv(p, &hh, &ss, &vv); if (ss > 0.15f && GcHd(hh, h0) < 0.12f) { vm += vv; sm += ss; nb++; } }
        if (getenv("RR_HDLOG")) LOG("carpaint: %dx%d hue %.2f paint px %d matched %d (%d %%)", dw, dh, h0, nm, nb, nm ? nb * 100 / nm : 0);
        {   static int oldMin = -1; if (oldMin < 0) oldMin = getenv("RR_OLDCARPAINTMIN") != NULL;   /* (under 60 % of the HD paint matching: left in its own paint - Napa's beige Golf
                                                                     matched 43 .. 58 % and came out red with white patches, user note 2026-12-18 Napa 260 "looks like a combination of white and red";
                                                                     the vans 80 .. 87 %; RR_OLDCARPAINTMIN=1 35 % as before) */
            if (nb < 8 || nb * 100 < nm * (oldMin ? 35 : 60)) { free(src); free(m); return 0; } } }   /* (little of the paint's colour where the original's paint is: a white / black variant of a
                                                                                coloured car - its white body was taken for the paint's pale reflections, tinted in patches) */
    vm /= nb; sm /= nb;
    {   int hv[64], tot = 0, q = 0; float p95; memset(hv, 0, sizeof hv);   /* (a light paint's brightest parts just white, not a flat white over half the car: Sierra's pickup in white, 2026-12-29; RR_OLDCARPAINTLIGHT=1 as before) */
        for (y = 0; y < dh; y++) for (x = 0; x < dw; x++) { DWORD p = src[y * dw + x]; if (!m[(y / sc) * w + x / sc] || (p >> 24) < 128) continue; GcHsv(p, &hh, &ss, &vv); if (ss > 0.15f && GcHd(hh, h0) < 0.12f) { hv[(int)(vv * 63)]++; tot++; } }
        for (i = 63; i > 0; i--) { q += hv[i]; if (q * 20 >= tot) break; } p95 = (i + 0.5f) / 63 / (vm > 0.02f ? vm : 0.02f); lt = p95 > 1 && !getenv("RR_OLDCARPAINTLIGHT") ? p95 : 0; }
    { DWORD c = 0xFF000000u | ((DWORD)g_gcCol[col - 1][0] << 16) | ((DWORD)g_gcCol[col - 1][1] << 8) | g_gcCol[col - 1][2]; GcHsv(c, &th, &ts, &tv); if (lt * tv > 1) tv = 1 / lt; }
    for (y = 0; y < dh; y++) for (x = 0; x < dw; x++) { DWORD p = src[y * dw + x]; int mk = m[(y / sc) * w + x / sc]; float vr; if ((p >> 24) < 128) continue;
        GcHsv(p, &hh, &ss, &vv); if (!mk && !(sc > 1 && h0 > 0.55f && h0 < 0.75f && ss > 0.45f && GcHd(hh, h0) < 0.07f)) continue;   /* (a blue car: no lamp is blue - what is its blue in the HD picture is paint, the small original's paint there or not) */
        if (mk == 3 && sc > 1 && h0 > 0.55f && h0 < 0.75f && ss > 0.17f && GcHd(hh, h0) >= 0.12f) continue;   /* (a blue car's glass, green-grey in the HD picture: no speck in the paint - the pickup's rear window got squares of it, 2026-12-29) */
         vr = vv / (vm > 0.02f ? vm : 0.02f);
        if (ss > 0.15f && GcHd(hh, h0) < 0.12f) dst[y * dw + x] = GcRgb(p, th, ts < 0.1f ? ts : ts * ss / (sm > 0.02f ? sm : 0.02f), vr * tv);   /* the paint */
        else if ((mk == 2 || mk == 3) && vv > 0.6f && ss < 0.3f) dst[y * dw + x] = GcRgb(p, th, ts * 0.55f, vv * 0.55f + (vr * tv > 1 ? 1 : vr * tv) * 0.45f);   /* a pale reflection on it (lighter paint, not white) */
        else if (mk == 3 || (mk == 2 && ss < 0.15f)) dst[y * dw + x] = GcRgb(p, th, ts * 0.8f, vr * tv); }   /* a dull speck in it: the paint at its own brightness */
    free(src); free(m); return 1; }
/* more pedestrians (user, 2026-11-20: "can we have more pedestrian types"): a pedestrian (a game object that is no car / rider: RRO_NONE with an object depth, its
   picture standing - at least 1.4 times as tall as wide) wears one of GP_NVAR outfits or its own (3 in 10), chosen by its record (RrGpuQuad.objId) - its clothes'
   colours (the saturated pixels that are not skin) turned to another hue, darker or lighter; skin, hair, grey / black / white clothes as they are.
   Test switch RR_PEDVAR=<1..7>: every pedestrian in that outfit, 0 = all their own */
#define GP_NVAR 7
static int GpuPedAnimated(const RrGpuQuad *q)   /* 1: this pedestrian (its record) has been seen in more than one picture - a walker crossing the road; its stride's wide frames failed the
                                                   "standing" test, its upright ones passed, so it swapped between another person / outfit and its own at every step (note 2026-12-15 Peninsula 54
                                                   "this pedestrian warps between different frames of differnt people"): such a one stays as it is.  RR_OLDPEDANIM=1 as before */
{   static struct { unsigned id; char nm[8]; unsigned char anim, used; } t[1024]; static int old = -1; unsigned i, j;
    if (old < 0) old = getenv("RR_OLDPEDANIM") != NULL;
    if (old) return 0;
    for (j = 0, i = (q->objId >> 3) * 2654435761u >> 22; j < 16; j++, i = (i + 1) & 1023) {
        if (!t[i].used) { t[i].used = 1; t[i].id = q->objId; memcpy(t[i].nm, q->name, 8); t[i].anim = 0; return 0; }
        if (t[i].id == q->objId) { if (!t[i].anim && memcmp(t[i].nm, q->name, 8)) t[i].anim = 1; return t[i].anim; } }
    return 1; }   /* (the table full there: as it is - safe) */
static int GpuPedJogger(const RrGpuQuad *q) { return !memcmp(q->name, "MJOG", 4) || !memcmp(q->name, "JGW", 3); }   /* (the original's joggers: MJOG100 .. 113, a man; JGW1.., a woman) */
static int GpuPedSuit(const RrGpuQuad *q) { return !memcmp(q->name, "AVGMSM", 6) || !memcmp(q->name, "BUSM", 4) || !memcmp(q->name, "BUSW", 4); }   /* (the people in suits) */
static int GpuPedVar(const RrGpuQuad *q, int w, int h)
{   unsigned r; static int force = -2;
    if (q->objDepth < 0 || q->objKind != RRO_NONE || (q->flags & RRG_SNAP) || w < 8) return 0;
    if (!(GpuPedJogger(q) && !getenv("RR_OLDJOGGERS")) && (GpuPedAnimated(q) || h < w * 1.4)) return 0;   /* (a jogger: every frame of its run in its own colours - one person, by its record;
                                                                     user note 2026-12-15 Peninsula 3747 "put more jogger varieties ... change their cloth colour randomly per jogger") */
    if (force == -2) { const char *e = getenv("RR_PEDVAR"); force = e && *e ? atoi(e) : -1; }
    if (force >= 0) return force <= GP_NVAR ? force : 0;
    r = q->objId * 2654435761u; r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
    return (r % 10u) < 3u ? 0 : 1 + (int)((r >> 8) % GP_NVAR); }
/* new pedestrians (user, 2026-12-05 "generate a few new pedestrians please in the old style / sprite style", "put them in the game please"): data\mod\peds\ped<n>.png
   (made like the originals - analysis\wear\peds\spritify.py: a photo cut out, ~32x68, the originals' colours, a shadow at the feet) drawn in place of a standing pedestrian
   (GpuPedVar's: 1 in 3 of them, by its record), the picture fitted into the original's texture, bottom aligned.  Test switch RR_NEWPED=<n>: every one ped<n>, 0 = none */
#define GP_NNEW 8
static DWORD *g_gpNewPx[GP_NNEW + 1]; static int g_gpNewW[GP_NNEW + 1], g_gpNewH[GP_NNEW + 1], g_gpNewN = -1;
static DWORD *g_gpNewHd[GP_NNEW + 1]; static int g_gpNewHdW[GP_NNEW + 1], g_gpNewHdH[GP_NNEW + 1];   /* (mod\peds\hd\ped<n>.png: the same at 4x from the photos, drawn smooth when HD art
                                                                                                    is on - user, 2026-12-05 "use the up scaled version of the new pedestrians ... dont use the
                                                                                                    pixelated ones, they dont match the HD textures"; analysis\wear\peds\hdped.py) */
static void GpuNewPedLoad(void)
{   int i; g_gpNewN = 0;
    for (i = 1; i <= GP_NNEW; i++) { char p[MAX_PATH]; SDL_Surface *s, *c; _snprintf(p, sizeof p, "mod\\peds\\hd\\ped%d.png", i); p[sizeof p - 1] = 0;
        if ((s = SDL_LoadPNG(p)) == NULL) continue;
        c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); if (!c) continue;
        if ((g_gpNewHd[i] = (DWORD *)malloc((size_t)c->w * c->h * 4)) != NULL) { int y; for (y = 0; y < c->h; y++) memcpy(g_gpNewHd[i] + (size_t)y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4);
            g_gpNewHdW[i] = c->w; g_gpNewHdH[i] = c->h; }
        SDL_DestroySurface(c); }
    for (i = 1; i <= GP_NNEW; i++) { char p[MAX_PATH]; SDL_Surface *s, *c; _snprintf(p, sizeof p, "mod\\peds\\ped%d.png", i); p[sizeof p - 1] = 0;
        if ((s = SDL_LoadPNG(p)) == NULL) break;
        c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); if (!c) break;
        if ((g_gpNewPx[i] = (DWORD *)malloc((size_t)c->w * c->h * 4)) != NULL) { int y; for (y = 0; y < c->h; y++) memcpy(g_gpNewPx[i] + (size_t)y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4);
            g_gpNewW[i] = c->w; g_gpNewH[i] = c->h; g_gpNewN = i; }
        SDL_DestroySurface(c); }
    LOG("new pedestrians: %d pictures (mod\\peds)", g_gpNewN); }
static int GpuNewPed(const RrGpuQuad *q, int w, int h)   /* 0, or which new pedestrian this standing pedestrian is drawn as */
{   unsigned r; static int force = -2;
    if (q->objDepth < 0 || q->objKind != RRO_NONE || (q->flags & RRG_SNAP) || w < 8) return 0;
    if (getenv("RR_PEDNAMELOG")) { static char seen[64][9]; static int ns; int i; for (i = 0; i < ns && memcmp(seen[i], q->name, 8); i++) ;   /* (test switch: each pedestrian picture's name, once) */
        if (i == ns && ns < 64) { memcpy(seen[ns], q->name, 8); seen[ns][8] = 0; LOG("pedname: %.8s %dx%d anim %d", seen[ns], w, h, GpuPedAnimated(q)); ns++; }
        { static unsigned ids[256]; static int ni; int j; unsigned key = q->objId * 31u + (unsigned)q->name[0] * 7u + (unsigned)q->name[1] + (unsigned)q->name[3] * 131u; for (j = 0; j < ni && ids[j] != key; j++) ; if (j == ni && ni < 256) { ids[ni++] = key; LOG("pedobj: %x %.8s", q->objId, q->name); } } }
    if (GpuPedAnimated(q) || h < w * 1.4) return 0;
    if (g_gpNewN < 0) GpuNewPedLoad();
    if (force == -2) { const char *e = getenv("RR_NEWPED"); force = e && *e ? atoi(e) : -1; }
    if (force >= 0) return force <= g_gpNewN ? force : 0;
    if (g_gpNewN <= 0) return 0;
    r = q->objId * 0x9e3779b1u ^ 0x5bd1e995u; r ^= r >> 16; r *= 0x85ebca6bu; r ^= r >> 13;
    if (GpuPedSuit(q) && !getenv("RR_OLDSUITS")) return 1 + (int)((r >> 8) % (unsigned)g_gpNewN);   /* (a standing person in a suit: always one of the new people - user note 2026-12-15
                                                                     Peninsula 3747 "can you replace the suits") */
    return (r % 3u) ? 0 : 1 + (int)((r >> 8) % (unsigned)g_gpNewN); }
static void GpuNewPedFit(DWORD *px, int w, int h, int n, int hd)   /* the new picture into the texture: as tall as it fits (the shadow at the bottom), centred, nearest - with
                                                                       HD art (hd: the texture is the 4x one) the 4x picture, each texel the mean of the picture's under it */
{   const DWORD *s = g_gpNewPx[n]; int sw = g_gpNewW[n], sh = g_gpNewH[n], x, y; double f = (double)h / sh;
    if (hd && g_gpNewHd[n]) { const DWORD *q = g_gpNewHd[n]; int qw = g_gpNewHdW[n], qh = g_gpNewHdH[n], dw, dh, x0, y0; f = (double)h / qh; if (qw * f > w) f = (double)w / qw;
        dw = (int)(qw * f + 0.5); dh = (int)(qh * f + 0.5); x0 = (w - dw) / 2; y0 = h - dh;
        memset(px, 0, (size_t)w * h * 4);
        for (y = 0; y < dh; y++) for (x = 0; x < dw; x++) { int sx0 = (int)(x / f), sx1 = (int)((x + 1) / f), sy0 = (int)(y / f), sy1 = (int)((y + 1) / f), u, v, na = 0, nc = 0; double r = 0, g = 0, b = 0;
            if (sx1 <= sx0) sx1 = sx0 + 1; if (sy1 <= sy0) sy1 = sy0 + 1; if (sx1 > qw) sx1 = qw; if (sy1 > qh) sy1 = qh;
            for (v = sy0; v < sy1; v++) for (u = sx0; u < sx1; u++) { DWORD p = q[(size_t)v * qw + u]; na++; if ((p >> 24) >= 128) { nc++; r += (p >> 16) & 255; g += (p >> 8) & 255; b += p & 255; } }
            if (nc * 2 >= na && nc && x0 + x >= 0 && x0 + x < w && y0 + y >= 0) px[(size_t)(y0 + y) * w + x0 + x] = 0xFF000000u | ((DWORD)(r / nc) << 16) | ((DWORD)(g / nc) << 8) | (DWORD)(b / nc); }
        return; }
    if (!s) return;
    if (sw * f > w) f = (double)w / sw;
    {   int dw = (int)(sw * f + 0.5), dh = (int)(sh * f + 0.5), x0 = (w - dw) / 2, y0 = h - dh;
        memset(px, 0, (size_t)w * h * 4);
        for (y = 0; y < dh; y++) for (x = 0; x < dw; x++) { int sx = (int)(x / f), sy = (int)(y / f); DWORD p; if (sx >= sw) sx = sw - 1; if (sy >= sh) sy = sh - 1;
            p = s[(size_t)sy * sw + sx]; if ((p >> 24) >= 128 && x0 + x >= 0 && x0 + x < w && y0 + y >= 0) px[(size_t)(y0 + y) * w + x0 + x] = p | 0xFF000000u; } } }
static void GpuPedTint(DWORD *px, int w, int h, int var, int jog)   /* (below the head - the top fifth: face, hair - the clothes: coloured ones turned to the outfit's hue; dark ones
                                                             coloured too in every other outfit; light grey / white as they are.  Skin stays skin - orange to red, not vivid: user 2026-12-25, joggers with green
                                                             and purple arms and legs.  jog: a jogger - bare arms and legs, white kit: the kit coloured instead, all its warm colours skin) */
{   static const float dh[GP_NVAR] = { 0.17f, 0.33f, 0.50f, 0.62f, 0.78f, 0.90f, 0.42f }, dv[GP_NVAR] = { 1.0f, 0.85f, 1.1f, 0.75f, 1.0f, 1.15f, 0.6f }; int i, x, y; float hh, ss, vv;
    for (y = h / 7; y < h; y++) for (x = 0; x < w; x++) { DWORD p; int warm; i = y * w + x; p = px[i]; if ((p >> 24) < 128) continue;
        GcHsv(p, &hh, &ss, &vv); warm = hh < 0.125f || hh > 0.96f;
        if (jog) { if (y < h * 0.62f && vv >= 0.25f && (ss < 0.12f || (ss < 0.15f && !warm) || (ss < 0.19f && vv > 0.72f)))
                px[i] = GcRgb(p, dh[var - 1], vv > 0.5f ? 0.50f : 0.42f, vv * 0.92f * (dv[var - 1] < 1 ? dv[var - 1] : 1));
            continue; }
        if (warm && ss >= 0.18f && ss <= 0.70f && vv >= 0.30f) continue;
        if (ss >= 0.15f && vv >= 0.1f) px[i] = GcRgb(p, fmodf(hh + dh[var - 1], 1.0f), ss < 0.35f ? 0.35f : ss > 0.6f ? 0.6f : ss, vv * dv[var - 1]);   /* (not garish: 0.35 .. 0.6) */
        else if (y >= h / 5 && (var & 1) && vv < 0.45f && vv >= 0.06f) px[i] = GcRgb(p, dh[var - 1], 0.55f, vv * 1.25f); } }
/* the traffic's vehicles by variant (road\road_features.c: the variant a car was spawned as, its record +0x1fc): their model names (the picture's name without its
   angle - TAXIG06 -> TAXI) as they are seen, into world3d\vehicles_t<track>.txt - the Course Editor names its Map settings' vehicles from it */
static int g_w3hdTrack;
static void GpuCarLearn(int v, const char *nm8)
{   static char known[6][32][12]; char m[12]; int n = 0, t = g_w3hdTrack, i;
    if (v < 0 || v >= 32 || t < 1 || t > 5) return;
    while (n < 8 && nm8[n] && nm8[n] != ' ') n++;
    memcpy(m, nm8, n); m[n] = 0;
    while (n > 0 && m[n - 1] >= '0' && m[n - 1] <= '9') m[--n] = 0;   /* (the angle) */
    if (n > 2 && (m[n - 1] == 'G' || m[n - 1] == 'C')) m[--n] = 0;    /* (its size: G / C) */
    if (!m[0] || !strcmp(known[t][v], m)) return;
    strcpy(known[t][v], m);
    {   char fn[64], line[64]; FILE *f; char have[32][12]; memset(have, 0, sizeof have);
        _snprintf(fn, sizeof fn, "world3d\\vehicles_t%d.txt", t); fn[sizeof fn - 1] = 0;
        if ((f = fopen(fn, "r")) != NULL) { while (fgets(line, sizeof line, f)) { int k; char w[12]; if (sscanf(line, "%d %11s", &k, w) == 2 && k >= 0 && k < 32) strcpy(have[k], w); } fclose(f); }
        if (!strcmp(have[v], m)) return;
        strcpy(have[v], m);
        if ((f = fopen(fn, "w")) != NULL) { for (i = 0; i < 32; i++) if (have[i][0]) fprintf(f, "%d %s\n", i, have[i]); fclose(f); }
        LOG("vehicles: track %d variant %d is %s (%s)", t, v, m, fn); } }
/* (2026-12-21, "keep the Steam Deck at 60 fps, see what's causing the dips": the dips were frames in which the game thread built a new sprite's texture - the 4x picture loaded, scaled to
   the palette, its mip chain halved and uploaded, ~5 ms there - on top of the 60 Hz tick's work.  With RR_TEXBUDGET=<ms> (off by default: the user, 2026-12-21, wants these preloaded during the loading screen instead) a frame that has spent that long on new
   textures leaves the next new WORLD OBJECT's to the next frame - it shows a frame or two late, the same each time; never the player's rider, the HUD or the first 5 seconds of a race) */
static int g_w3texGen;   /* (world3d.inc) */
static LONGLONG g_gtBudSpent; static unsigned g_gtBudFrame, g_gtF0; static int g_gtGen = -1;
static LONGLONG GpuQpc(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
static int GpuTexDefer(const RrGpuQuad *q)
{   static int on = -1; static LONGLONG budT;
    if (on < 0) { const char *e = getenv("RR_TEXBUDGET"); double ms = e && *e ? atof(e) : 0; LARGE_INTEGER f; QueryPerformanceFrequency(&f); budT = (LONGLONG)(ms * (double)f.QuadPart / 1000.0); on = ms > 0; }
    if (!on || q->objDepth < 0 || q->objKind == RRO_PLAYER) return 0;
    if (g_gtGen != g_w3texGen) { g_gtGen = g_w3texGen; g_gtF0 = (unsigned)g_gpuFrame; }   /* (a new race) */
    if ((unsigned)g_gpuFrame - g_gtF0 < 300) return 0;
    if (g_gtBudFrame != (unsigned)g_gpuFrame) { g_gtBudFrame = (unsigned)g_gpuFrame; g_gtBudSpent = 0; }
    return g_gtBudSpent >= budT; }

/* ---- the course's sprite list (2026-12-21, user: "the course should be aware of the sprites being used. the editor could write or maintain that list. lets start preloading mip chains").
   mods\courses\t<track>.sprites, beside the course: every texture GpuTexFor made on that track - the original's 8-bit pixels, the variant it was drawn as (car model / paint,
   pedestrian's outfit), its name and the palette it was made under (with how many scenes each palette was on screen, so a fade's passing palettes can be told from a race's own).
     written:  at the race end when the game runs with RR_SPRITELIST=1 (the Course Editor's game viewer always does; RR_SPRITELIST=<dir> writes there instead), new entries merged in
     used:     at the race load on a Steam Deck (or RR_PREWARM=1): every listed texture of a palette shown >= 300 scenes is made then, mip chain and all (SlBuild); the first time the
               race draws that texture (same pixels, variant, palette) GpuTexFor takes it ready-made (SlAdopt) instead of making it in the middle of the race (~5 ms on the Deck).
   A made-at-the-load texture is the same texture GpuTexFor would make (GpuTexBuild); the new pedestrians (pictures loaded later) and the player's own colours / weapon are not listed.
   File: "RRSPRL1" + NUL, int npal, int nent; npal x { DWORD sum; int scenes; PALETTEENTRY e[256] }; nent x { DWORD hs, pal; int w, h, key, rspr, cv, cc, pv, cop, snap; char name[12]; w*h bytes } */
typedef struct GpuTexSrc { const BYTE *bits; int w, h, pitch, key, rspr, cv, cc, pv, pn, wpn, cop, snap, tm; DWORD hs; char name[9]; } GpuTexSrc;
static int GpuTexBuild(GpuTex *e, const GpuTexSrc *s, Pal *pal, const RrGpuQuad *q);
typedef struct SlPal { DWORD sum; int scenes; PALETTEENTRY e[256]; } SlPal;
typedef struct SlEnt { DWORD hs, pal; int w, h, key, rspr, cv, cc, pv, cop, snap; char name[12]; BYTE *px; } SlEnt;
#define SL_MAXPAL 64
#define SL_IDX 16384
static SlPal g_slPal[SL_MAXPAL]; static int g_slNPal; static SlEnt *g_slEnt; static int g_slN, g_slCap, g_slTrack, g_slNew, g_slIdx[SL_IDX];
static GpuTex *g_slPre; static int g_slPreN;   /* made at the load, entry for entry (bits NULL: not made / already taken) */
static DWORD g_texBuiltHash, *g_slPreHash;   /* (test switch RR_SLVERIFY=1: each taken texture made again the usual way, its picture compared with the one made at the load) */
static int SlRecOn(void) { static int on = -1; if (on < 0) { const char *e = getenv("RR_SPRITELIST"); on = e && *e && strcmp(e, "0") != 0; } return on; }
static unsigned SlSlot(DWORD hs, int w, int h, DWORD pal) { return (hs * 2654435761u ^ (unsigned)(w * 7 + h * 13) ^ pal * 40503u) % SL_IDX; }
static int SlFind(DWORD hs, int w, int h, int key, int rspr, DWORD pal)
{   unsigned k = SlSlot(hs, w, h, pal), i;
    for (i = 0; i < SL_IDX; i++) { int j = g_slIdx[(k + i) % SL_IDX] - 1; const SlEnt *t; if (j < 0) return -1;
        t = &g_slEnt[j]; if (t->hs == hs && t->w == w && t->h == h && t->key == key && t->rspr == rspr && t->pal == pal) return j; }
    return -1; }
static void SlIndex(int j) { const SlEnt *t = &g_slEnt[j]; unsigned k = SlSlot(t->hs, t->w, t->h, t->pal), i; for (i = 0; i < SL_IDX; i++) { int *p = &g_slIdx[(k + i) % SL_IDX]; if (!*p) { *p = j + 1; return; } } }
static int SlPalOf(const PALETTEENTRY *e, DWORD sum)   /* the palette's index in the list (added if new), -1 = table full */
{   int i; for (i = 0; i < g_slNPal; i++) if (g_slPal[i].sum == sum) return i;
    if (g_slNPal >= SL_MAXPAL) return -1;
    g_slPal[g_slNPal].sum = sum; g_slPal[g_slNPal].scenes = 0; memcpy(g_slPal[g_slNPal].e, e, sizeof g_slPal[0].e); return g_slNPal++; }
static void SlFree(void)
{   int i; for (i = 0; i < g_slPreN; i++) if (g_slPre[i].bits) GpuTexFree(&g_slPre[i]);
    free(g_slPre); g_slPre = NULL; g_slPreN = 0;
    for (i = 0; i < g_slN; i++) free(g_slEnt[i].px);
    free(g_slEnt); g_slEnt = NULL; g_slN = g_slCap = 0; g_slNPal = 0; g_slNew = 0; memset(g_slIdx, 0, sizeof g_slIdx); }
static SlEnt *SlAdd(void)
{   if (g_slN >= SL_IDX / 2) return NULL;
    if (g_slN >= g_slCap) { SlEnt *q; int c = g_slCap ? g_slCap * 2 : 512; if (!(q = (SlEnt *)realloc(g_slEnt, sizeof(SlEnt) * (size_t)c))) return NULL; g_slEnt = q; g_slCap = c; }
    memset(&g_slEnt[g_slN], 0, sizeof g_slEnt[0]); return &g_slEnt[g_slN++]; }
static void SlPath(char *p, int track)
{   const char *e = getenv("RR_SPRITELIST");
    if (e && *e && strcmp(e, "0") && strcmp(e, "1")) _snprintf(p, MAX_PATH - 1, "%s\\t%d.sprites", e, track); else _snprintf(p, MAX_PATH - 1, "mods\\courses\\t%d.sprites", track);
    p[MAX_PATH - 1] = 0; }
static void SlRead(int track)
{   char p[MAX_PATH], mg[8]; FILE *f; int np = 0, ne = 0, i;
    SlPath(p, track); if ((f = fopen(p, "rb")) == NULL) return;
    if (fread(mg, 1, 8, f) == 8 && !memcmp(mg, "RRSPRL1", 8) && fread(&np, 4, 1, f) == 1 && fread(&ne, 4, 1, f) == 1 && np >= 0 && np <= SL_MAXPAL && ne >= 0 && ne <= SL_IDX / 2) {
        for (i = 0; i < np; i++) { SlPal *pp = &g_slPal[g_slNPal]; if (fread(&pp->sum, 4, 1, f) != 1 || fread(&pp->scenes, 4, 1, f) != 1 || fread(pp->e, sizeof pp->e, 1, f) != 1) break; g_slNPal++; }
        for (i = 0; i < ne; i++) { SlEnt t, *d; memset(&t, 0, sizeof t);
            if (fread(&t.hs, 4, 1, f) != 1 || fread(&t.pal, 4, 1, f) != 1 || fread(&t.w, 4, 9, f) != 9 || fread(t.name, 1, 12, f) != 12) break;
            if (t.w <= 0 || t.h <= 0 || t.w > 1024 || t.h > 1024 || !(t.px = (BYTE *)malloc((size_t)t.w * t.h))) break;
            if (fread(t.px, 1, (size_t)t.w * t.h, f) != (size_t)t.w * t.h || !(d = SlAdd())) { free(t.px); break; }
            t.name[11] = 0; *d = t; SlIndex(g_slN - 1); } }
    fclose(f); }
static void SlWrite(void)
{   char p[MAX_PATH], tmp[MAX_PATH + 8]; FILE *f; int i;
    if (!g_slTrack || !g_slN) return;
    SlPath(p, g_slTrack); _snprintf(tmp, sizeof tmp - 1, "%s.tmp", p); tmp[sizeof tmp - 1] = 0;
    if ((f = fopen(tmp, "wb")) == NULL) { LOG("sprite list: cannot write %s", tmp); return; }
    fwrite("RRSPRL1", 1, 8, f); fwrite(&g_slNPal, 4, 1, f); fwrite(&g_slN, 4, 1, f);
    for (i = 0; i < g_slNPal; i++) { fwrite(&g_slPal[i].sum, 4, 1, f); fwrite(&g_slPal[i].scenes, 4, 1, f); fwrite(g_slPal[i].e, sizeof g_slPal[i].e, 1, f); }
    for (i = 0; i < g_slN; i++) { const SlEnt *t = &g_slEnt[i]; fwrite(&t->hs, 4, 1, f); fwrite(&t->pal, 4, 1, f); fwrite(&t->w, 4, 9, f); fwrite(t->name, 1, 12, f); fwrite(t->px, 1, (size_t)t->w * t->h, f); }
    if (fclose(f) == 0 && (MoveFileExA(tmp, p, MOVEFILE_REPLACE_EXISTING) || (CopyFileA(tmp, p, FALSE) && DeleteFileA(tmp) | 1))) LOG("sprite list: %s - %d textures (%d new this race), %d palettes", p, g_slN, g_slNew, g_slNPal);
    else LOG("sprite list: cannot write %s (error %lu)", p, (unsigned long)GetLastError()); }
/* the race load (world3d.inc, the track known): the list read; on a Deck / RR_PREWARM its textures made */
static void SlLoad(int track, int build)
{   int i, made = 0, skip = 0; DWORD t0 = GetTickCount(); static Pal pal;
    SlFree(); g_slTrack = track; if (!track) return;
    SlRead(track);
    if (!build || !g_slN) { if (g_slN) LOG("sprite list: t%d - %d textures listed", track, g_slN); return; }
    if (!(g_slPre = (GpuTex *)calloc((size_t)g_slN, sizeof(GpuTex)))) return;
    g_slPreN = g_slN; free(g_slPreHash); g_slPreHash = getenv("RR_SLVERIFY") ? (DWORD *)calloc((size_t)g_slN, sizeof(DWORD)) : NULL;
    for (i = 0; i < g_slN; i++) { const SlEnt *t = &g_slEnt[i]; GpuTexSrc s; int pi;
        for (pi = 0; pi < g_slNPal && g_slPal[pi].sum != t->pal; pi++) {}
        if (pi == g_slNPal || g_slPal[pi].scenes < 300) { skip++; continue; }   /* (a fade's passing palette) */
        memset(&s, 0, sizeof s); s.bits = t->px; s.w = t->w; s.h = t->h; s.pitch = t->w; s.key = t->key; s.hs = t->hs; s.rspr = t->rspr; s.cv = t->cv; s.cc = t->cc; s.pv = t->pv;
        s.cop = t->cop; s.snap = t->snap; memcpy(s.name, t->name, 8); s.name[8] = 0;
        memcpy(pal.e, g_slPal[pi].e, sizeof pal.e);
        if (GpuTexBuild(&g_slPre[i], &s, &pal, NULL)) { made++; if (g_slPreHash) g_slPreHash[i] = g_texBuiltHash; } else memset(&g_slPre[i], 0, sizeof g_slPre[i]); }
    LOG("sprite list: t%d - %d of %d listed textures made at the load in %lu ms (%d of passing palettes skipped)", track, made, g_slN, (unsigned long)(GetTickCount() - t0), skip); }
static int SlAdopt(GpuTex *e, const GpuTexSrc *s, Pal *pal)   /* made at the load: taken (1) */
{   int j; if (!g_slPreN || s->pn || s->wpn || s->tm || (s->key & 2)) return 0;
    j = SlFind(s->hs, s->w, s->h, s->key, s->rspr, GpuPalSum(pal));
    if (j < 0 || j >= g_slPreN || !g_slPre[j].bits || g_slPre[j].hdg != g_hdGen) return 0;
    if (g_slPreHash) { static int ok, bad; GpuTex t; memset(&t, 0, sizeof t);   /* (RR_SLVERIFY) */
        if (GpuTexBuild(&t, s, pal, NULL)) { if (g_texBuiltHash == g_slPreHash[j]) ok++; else { bad++; LOG("sprite list VERIFY: '%s' %dx%d hash %08lx differs from the one made at the load", s->name, s->w, s->h, (unsigned long)s->hs); } GpuTexFree(&t); }
        if ((ok + bad) % 100 == 0) LOG("sprite list VERIFY: %d same, %d different", ok, bad); }
    *e = g_slPre[j]; memset(&g_slPre[j], 0, sizeof g_slPre[j]);
    { static int taken; if (++taken % 100 == 0) LOG("sprite list: %d textures made at the load taken by the race so far", taken); }
    return 1; }
static void SlRecord(const GpuTexSrc *s, Pal *pal)   /* a texture made in the race: listed (RR_SPRITELIST) */
{   DWORD ps; SlEnt *t; int y;
    if (!SlRecOn() || !g_slTrack || !pal || s->pn || s->wpn || s->tm || (s->key & 2) || s->w <= 0 || s->h <= 0 || s->w > 1024 || s->h > 1024) return;
    ps = GpuPalSum(pal); if (SlPalOf(pal->e, ps) < 0 || SlFind(s->hs, s->w, s->h, s->key, s->rspr, ps) >= 0) return;
    if (!(t = SlAdd())) return;
    if (!(t->px = (BYTE *)malloc((size_t)s->w * s->h))) { g_slN--; return; }
    for (y = 0; y < s->h; y++) memcpy(t->px + (size_t)y * s->w, s->bits + (size_t)y * s->pitch, (size_t)s->w);
    t->hs = s->hs; t->pal = ps; t->w = s->w; t->h = s->h; t->key = s->key; t->rspr = s->rspr; t->cv = s->cv; t->cc = s->cc; t->pv = s->pv; t->cop = s->cop; t->snap = s->snap; memcpy(t->name, s->name, 8);
    SlIndex(g_slN - 1); g_slNew++; }
static void SlScene(void)   /* a race scene: the palette on screen counted */
{   Pal *p; int i; static unsigned n; static int saved = -1; if (!SlRecOn() || !g_slTrack || !(p = GpuCdPal())) return;
    i = SlPalOf(p->e, GpuPalSum(p)); if (i >= 0) g_slPal[i].scenes++;
    if (++n % 1800 == 0 && g_slNew != saved) { saved = g_slNew; SlWrite(); } }   /* (every 30 s of racing with new ones: kept even when the race never ends - the editor's viewer closed, a test stopped) */
static int HrMirrored(const RrGpuQuad *q);
static GpuTex *GpuTexFor(const RrGpuQuad *q)
{   if (q->objKind == RRO_CAR && q->objId && q->name[0]) GpuCarLearn(*(const signed char *)((const char *)(size_t)q->objId + 0x1fc), q->name);   /* (which vehicle each traffic variant is: the Course Editor's Map settings) */   int pitch=q->pitch?q->pitch:q->w, key=((q->flags&RRG_KEY)!=0)|((q->flags&RRG_TRUECOL)?2:0), w=q->w, h=q->h, l;   /* (key bit 2: true-colour rider tile, a texture of its own) */ DWORD hs=GpuHashMemo(q->bits[0],w,h,pitch,(q->flags&RRG_SNAP)!=0);
    int wpn=(q->objKind==RRO_PLAYER && WpClubSprite(q->riderSprite))?(WpPlayerPic(q->riderSprite)>0):0; if(wpn>0) hs^=0x9e3779b9u;   /* the player swinging a weapon of his own: the game's club cut out (weapons.inc WpClubCut; the weapon drawn live, RR_GpuQuad) - a texture of its own */
    int cv=0, cc=0; if(q->objKind==RRO_CAR && q->name[0] && !(q->flags&RRG_SNAP) && HdTexOn() && _strnicmp(q->name,"TAXI",4) && _strnicmp(q->name,"POLICE",6)) GpuCarPick(q->objId,HdCarVariants(q->name),&cv,&cc);
    if(cv) hs^=0x7f4a7c15u*(unsigned)cv; if(cc) hs^=0x5bd1e995u*(unsigned)cc;
    int tm=0; { static int old=-1; if(old<0) old=getenv("RR_OLDTAXISIGN")!=NULL;   /* (a taxi drawn mirrored: a texture of its own, its roof sign turned back - it read "IXAT", spot check 2026-12-29 City 3360; RR_OLDTAXISIGN=1 as before) */
        if(!old && q->objKind==RRO_CAR && !_strnicmp(q->name,"TAXIG",5) && !(q->flags&RRG_SNAP) && HrMirrored(q)){ tm=1; hs^=0x3c6ef372u; } }
    int pn=GpuNewPed(q,w,h), pv=pn?0:GpuPedVar(q,w,h); if(pv) hs^=0x27d4eb2fu*(unsigned)pv; if(pn) hs^=0x2c1b3c6du*(unsigned)pn;   /* (a new pedestrian: GpuNewPed) */   /* (a pedestrian in another outfit: a texture of its own) */   /* (a traffic car in one of its family's other pictures / another paint: a texture of its own; taxis and police cars keep their livery) */
    unsigned k=((((unsigned)(size_t)q->bits[0]>>4)*2654435761u) ^ hs ^ (unsigned)(w*7+h*13+key))%GPU_TEXSLOTS, i; GpuTex *e, *freeSlot=NULL; DWORD *px;
    for(i=0;i<64;i++){ e=&g_gt2[(k+i)%GPU_TEXSLOTS];
        if(!e->bits){ if(!freeSlot) freeSlot=e; break; }
        if(e->bits==q->bits[0] && e->w==w && e->h==h && e->pitch==pitch && e->key==key && e->hash==hs && e->hdg==g_hdGen){ e->used=g_gpuFrame; return e; }
        if(!freeSlot && g_gpuFrame-e->used>600) freeSlot=e; }   /* not used for 600 scenes: reuse the slot */
    if(!freeSlot) return NULL;
    if(GpuTexDefer(q)) return NULL;   /* (this frame's texture time is spent: next frame) */
    LONGLONG tcStart=GpuQpc();
    if(freeSlot->bits) GpuTexFree(freeSlot); else g_gtN++;
    e=freeSlot;
    {   GpuTexSrc s; Pal *pal=GpuCdPal(); memset(&s,0,sizeof s); s.bits=q->bits[0]; s.w=w; s.h=h; s.pitch=pitch; s.key=key; s.hs=hs; s.rspr=q->riderSprite; s.cv=cv; s.cc=cc; s.pv=pv; s.pn=pn; s.wpn=wpn; s.tm=tm;
        s.snap=(q->flags&RRG_SNAP)!=0; s.cop=q->objKind==RRO_COP && q->riderSprite<0 && s.snap;   /* the police rider: raw tiles (not HiBob sprites, so not HD Rider's) - their 4x pictures from hd\police (hdtex.inc; user, 2026-11-24 "upscale the police sprites") */
        memcpy(s.name,q->name,8); s.name[8]=0;
        if(!SlAdopt(e,&s,pal)){ if(!GpuTexBuild(e,&s,pal,q)) return NULL; SlRecord(&s,pal); }   /* (made at the load from the course's sprite list, else now - and listed) */
        e->bits=q->bits[0]; e->pitch=pitch; e->used=g_gpuFrame; }
    g_gtBudSpent += GpuQpc() - tcStart; return e; }

/* a texture made from its source: the bitmap through the palette, the player's colours / weapon, its 4x picture (scaled to the palette's colours), a car's other paint, a pedestrian's
   outfit, then its mip chain uploaded.  q = the quad that asked for it (its test dumps), NULL when made at the load from the course's sprite list */
static int GpuTexBuild(GpuTex *e, const GpuTexSrc *s, Pal *pal, const RrGpuQuad *q)
{   int w=s->w, h=s->h, pitch=s->pitch, key=s->key, cv=s->cv, cc=s->cc, pv=s->pv, pn=s->pn, wpn=s->wpn, cop=s->cop, l; DWORD hs=s->hs, *px; const BYTE *bits=s->bits; const char *nm=s->name; char nmM[9];
    if(s->tm){ memcpy(nmM,nm,9); nmM[4]='M'; nm=nmM; }   /* (a taxi drawn mirrored: its picture with the roof sign's lettering set back to front on the plate, TAXIM* - mirrored it reads TAXI, the plate leaning as the car does; analysis\\spot7\\taxi.py.  No such picture: the usual one) */
    px=GpuExpand(bits,w,h,pitch,key&1,pal); if(!px) return 0;
    if(key&2){ const DWORD *lut=RcTrueLut(); int x, y;   /* the player's tile in true-colour mode (ridercol.inc): template index -> the player's own colours */
        if(lut) for(y=0;y<h;y++){ const BYTE *r=bits+(size_t)y*pitch; for(x=0;x<w;x++) if(px[y*w+x]&0xFF000000u) px[y*w+x]=lut[r[x]]; } }
    if(wpn>0) WpClubCut(px,w,h,s->rspr);
    if(q){ static int dt=-1; static char dd[MAX_PATH]; if(dt<0){ char *sv=getenv("RR_DUMP_TEX"); dt=(sv && *sv); if(dt){ strncpy(dd,sv,MAX_PATH-1); CreateDirectoryA(dd,NULL); } }   /* RR_DUMP_TEX=<dir>: every new texture as <kind>_<w>x<h>_<hash>.raw (int w, int h, w*h ARGB) */
      if(dt){ char fn[MAX_PATH+64]; FILE *f; _snprintf(fn,sizeof fn-1,"%s\\%s_%dx%d_%08lx.raw",dd,q->objDepth>=0?"object":(q->world?"world":"other"),w,h,(unsigned long)hs); fn[sizeof fn-1]=0;
          if(GetFileAttributesA(fn)==INVALID_FILE_ATTRIBUTES && (f=fopen(fn,"wb"))!=NULL){ fwrite(&w,4,1,f); fwrite(&h,4,1,f); fwrite(px,4,(size_t)w*h,f); fclose(f); } } }
    if(q){ static int wl=-1; if(wl<0) wl=getenv("RR_WPLOG")!=NULL; if(wl && s->rspr>=0) LOG("rider texture: HiBob sprite %d %dx%d key %d", s->rspr, w, h, key); }   /* (test switch RR_WPLOG=1, weapons.inc) */
    e->bits=bits; e->rspr=s->rspr; e->w=w; e->h=h; e->pitch=pitch; e->key=key; e->hash=hs; e->used=g_gpuFrame; e->nl=0; e->hd=0; e->hdg=g_hdGen; e->lox=e->loy=0;
    if(HdTexOn() && (!s->snap || cop)){ const DWORD *hp=(g_hdPolice=cop, HdTexFind(cop && !nm[0] ? "POLICE" : nm,w,h,bits,pitch)), *hv=(g_hdPolice=0, (hp && cv)?HdCarVariantPx(nm,w,h,cv):NULL); DWORD *hx; if(!hp && s->tm) hp=HdTexFind(s->name,w,h,bits,pitch);   /* (hv: the variant's picture, coloured by the original picture's scale below) */   /* "slightly upscaled": the 4x picture (never the rider tiles) */
        if(q && getenv("RR_HDLOG")) LOG("hdtex scene %u: new '%.8s' %dx%d hash %08lx bits %p world %d -> %s", g_gpuFrame, nm, w, h, (unsigned long)hs, bits, q->world, hp?"4x":"original");   /* test switch RR_HDLOG=1 */
        if(q && cop && !hp){ static int pd=-1; static char pdd[MAX_PATH]; if(pd<0){ const char *sv=getenv("RR_POLICEDUMP"); pd=sv && *sv; if(pd){ strncpy(pdd,sv,MAX_PATH-1); CreateDirectoryA(pdd,NULL); } }   /* test switch RR_POLICEDUMP=<dir>:
                                                                    each police tile without a picture as POLICE_<w>x<h>_<hash>.raw (int w, int h, ARGB) - the hash HdTexFind looks up (analysis\police_hd) */
            if(pd){ DWORD fh=2166136261u; int x,y; char fn[MAX_PATH+64]; FILE *f; for(y=0;y<h;y++) for(x=0;x<w;x++) fh=(fh^bits[(size_t)y*pitch+x])*16777619u;
                _snprintf(fn,sizeof fn-1,"%s\\POLICE_%dx%d_%08lx.raw",pdd,w,h,(unsigned long)fh); fn[sizeof fn-1]=0;
                if(GetFileAttributesA(fn)==INVALID_FILE_ATTRIBUTES && (f=fopen(fn,"wb"))!=NULL){ fwrite(&w,4,1,f); fwrite(&h,4,1,f); fwrite(px,4,(size_t)w*h,f); fclose(f); } } }
        DWORD *rp=NULL;
        if(hp && (hx=(DWORD*)malloc((size_t)16*w*h*4))!=NULL){
            /* per channel: the picture's mean colour scaled to the texture's through the CURRENT palette (fades, palette variants) */
            double so[3]={0,0,0}, sh[3]={0,0,0}, f[3]; int i, n=w*h, c, no=0, nh=0;
            for(i=0;i<n;i++) if(px[i]&0xFF000000u){ so[0]+=(px[i]>>16)&255; so[1]+=(px[i]>>8)&255; so[2]+=px[i]&255; no++; }
            for(i=0;i<16*n;i++) if((hp[i]>>24)>=128){ sh[0]+=(hp[i]>>16)&255; sh[1]+=(hp[i]>>8)&255; sh[2]+=hp[i]&255; nh++; }
            for(c=0;c<3;c++){ f[c]=(no && nh && sh[c]>0)?(so[c]/no)/(sh[c]/nh):1.0; if(f[c]>2.0) f[c]=2.0; if(f[c]>0.97 && f[c]<1.03) f[c]=1.0; }
            if(GcIsCar(nm)) GcScale(f);
            if(hv) hp=hv;
            if(cc && (rp=(DWORD*)malloc((size_t)16*w*h*4))!=NULL){ memcpy(rp,hp,(size_t)16*w*h*4); if(GpuCarPaint(rp,4*w,4*h,px,w,h,cc)) hp=rp; }   /* (another paint, then the scale) */
            for(i=0;i<16*n;i++){ DWORD p=hp[i]; int r=(int)(((p>>16)&255)*f[0]+0.5), g=(int)(((p>>8)&255)*f[1]+0.5), b=(int)((p&255)*f[2]+0.5);
                hx[i]=(p&0xFF000000u)|((DWORD)(r>255?255:r)<<16)|((DWORD)(g>255?255:g)<<8)|(DWORD)(b>255?255:b); }
            free(px); px=hx; w*=4; h*=4; e->hd=2; }
        free(rp); }
    if(cc && !e->hd) GpuCarPaint(px,w,h,px,w,h,cc);   /* (no HD picture: the original texture repainted) */
    if(pv) GpuPedTint(px,w,h,pv,!memcmp(nm,"MJOG",4) || !memcmp(nm,"JGW",3));   /* (a pedestrian's outfit) */
    if(pn && HdTexOn() && !e->hd && g_gpNewHd[pn]){ DWORD *nx=(DWORD*)malloc((size_t)16*w*h*4); if(nx){ free(px); px=nx; w*=4; h*=4; e->hd=2; } }   /* (the original had no 4x picture: the texture made 4x for the new one) */
    if(pn) GpuNewPedFit(px,w,h,pn,e->hd);   /* (one of the new pedestrians instead) */
    { DWORD hh=2166136261u; int i; for(i=0;i<w*h;i++) hh=(hh^px[i])*16777619u; g_texBuiltHash=hh^(DWORD)(w*131+h); }   /* (RR_SLVERIFY: the picture made, to compare) */
    for(l=0;l<RRG_MAXMIP+4;l++){ DWORD *nx; int nw, nh; e->lv[l]=GpuUpload(px,w,h); e->nl=l+1; if(!e->lv[l] || (w==1 && h==1)) break; nx=GpuHalve(px,w,h,&nw,&nh); free(px); px=nx; w=nw; h=nh; if(!px) break; }
    free(px); return 1; }

/* ---------------------------------------------------------------- polygons -> triangles */
/* projective map of the unit square (0,0) (1,0) (1,1) (0,1) onto the 4 points: (x, y, w) = m * (s, t, 1); 0 = degenerate */
static int GpuSquareToQuad(const float *x,const float *y,double *m)
{   double sx=x[0]-x[1]+x[2]-x[3], sy=y[0]-y[1]+y[2]-y[3], dx1=x[1]-x[2], dx2=x[3]-x[2], dy1=y[1]-y[2], dy2=y[3]-y[2], g=0, h=0, det=dx1*dy2-dx2*dy1;
    if(sx!=0 || sy!=0){ if(det>-1e-9 && det<1e-9) return 0; g=(sx*dy2-dx2*sy)/det; h=(dx1*sy-sx*dy1)/det; }
    m[0]=x[1]-x[0]+g*x[1]; m[1]=x[3]-x[0]+h*x[3]; m[2]=x[0];
    m[3]=y[1]-y[0]+g*y[1]; m[4]=y[3]-y[0]+h*y[3]; m[5]=y[0];
    m[6]=g; m[7]=h; m[8]=1; return 1; }
static int GpuConvex(const float *x,const float *y)   /* strictly convex (either winding) */
{   int i, pos=0, neg=0; for(i=0;i<4;i++){ int j=(i+1)&3, k=(i+2)&3; double c=(double)(x[j]-x[i])*(y[k]-y[j])-(double)(y[j]-y[i])*(x[k]-x[j]); if(c>1e-6) pos++; else if(c<-1e-6) neg++; } return (pos==4) || (neg==4); }
static float GpuLen(float ax,float ay,float bx,float by){ float dx=bx-ax, dy=by-ay; return (float)sqrt(dx*dx+dy*dy); }
static float g_gpuOutScale=1.0f;       /* output pixels per frame pixel (for the cell size and the mip level) */
static const int g_gpuIdx6[6]={0,1,2,0,2,3};
static void GpuEmitQuad(const RrGpuQuad *q, GpuTex *tx)
{   double m[9], wr; int persp, N, M, a, b, lv; float lu=GpuLen(q->x[0],q->y[0],q->x[1],q->y[1]), lb=GpuLen(q->x[3],q->y[3],q->x[2],q->y[2]), ll=GpuLen(q->x[0],q->y[0],q->x[3],q->y[3]), lr=GpuLen(q->x[1],q->y[1],q->x[2],q->y[2]);
    float cell=24.0f/g_gpuOutScale, du, dv; static float px[25*25], py[25*25];
    persp=GpuConvex(q->x,q->y) && GpuSquareToQuad(q->x,q->y,m);
    wr=1.0; if(persp){ int i; double wlo=1e30, whi=0; for(i=0;i<4;i++){ static const float cs[4]={0,1,1,0}, ct[4]={0,0,1,1}; double w=m[6]*cs[i]+m[7]*ct[i]+m[8]; if(w<=1e-6){ persp=0; break; } if(w<wlo) wlo=w; if(w>whi) whi=w; } if(persp) wr=whi/wlo; }
    { static const char *lq=(const char*)-1; if(lq==(const char*)-1) lq=getenv("RR_GPULOGQ");   /* test switch RR_GPULOGQ=<name prefix>: those quads' corners, uv and mapping each scene */
      if(lq && *lq && !_strnicmp(q->name,lq,strlen(lq)>8?8:strlen(lq))) LOG("quad scene %u '%.8s' %s %.2f xy %.0f,%.0f %.0f,%.0f %.0f,%.0f %.0f,%.0f uv %.0f,%.0f %.0f,%.0f %.0f,%.0f %.0f,%.0f", g_gpuFrame, q->name, persp?"persp":"bilin", wr,
          q->x[0],q->y[0],q->x[1],q->y[1],q->x[2],q->y[2],q->x[3],q->y[3], q->u[0],q->v[0],q->u[1],q->v[1],q->u[2],q->v[2],q->u[3],q->v[3]); }
    N=(int)(((lu>lb?lu:lb))/cell)+1; M=(int)(((ll>lr?ll:lr))/cell)+1; if(N>24) N=24; if(M>24) M=24;
    /* how much perspective: the projective map's depth ratio between the corners (wr) is ~1..1.5 on the road, but thin / nearly triangular quads (the hillsides'
       slivers, each with the whole 256 x 32 hill texture) reach 10..100+ - the texture then piles into one corner and swings from frame to frame (flicker, stretching;
       software has no such step).  Full perspective up to wr 2, fading (smooth step) to the plain bilinear map at wr 4 - no sudden switch.
       Depth along one axis: the cliff faces (CLIFF3A / 3B, 2..10) are strips whose two cross edges each lie at one depth (a segment's near and far end), but the game's
       corners are not an exact projected rectangle: most get wr 2..10, so they were faded to the plain bilinear map, which has no perspective at all (the strata
       bend and swim).  When a quad has two usable cross edges (both >= 2 px, ratio <= 8), their screen lengths give 1/depth at each end, and the fade goes to a map
       that is perspective-correct along that axis only instead: it follows the edge lengths smoothly and is linear along each cross edge, so neighbouring
       segments meet exactly.  Up to wr 2 nothing changes (the projective map is right there: building fronts, the road); slivers (one edge ~0) still fade to bilinear,
       and so do the hillsides (HILL*, e.g. Sierra's HILL12A / 13A): the one-axis map made them wobble more than the plain fade (user, 2026-11-09) */
    { double al; float fa; int dax=0; double q0=1, q1=1;
      if(_strnicmp(q->name,"HILL",4)) { double l01=lu, l32=lb, l03=ll, l12=lr, rt, rs;   /* dax 1: depth changes along t (edges 0-1 / 3-2 at one depth each), 2: along s (edges 0-3 / 1-2) */
        rt=(l01>=2 && l32>=2)?(l01>l32?l01/l32:l32/l01):99; rs=(l03>=2 && l12>=2)?(l03>l12?l03/l12:l12/l03):99;
        if(rt<=8 && (rs>8 || rt>=rs) && rt>1.02){ dax=1; q0=l01; q1=l32; } else if(rs<=8 && rs>1.02){ dax=2; q0=l03; q1=l12; } }
      al=persp?(wr<=2.0?1.0:(wr>=4.0?0.0:1.0-(wr-2.0)/2.0)):0.0;
      al=al*al*(3-2*al); fa=(float)al;
    for(a=0;a<=M;a++) for(b=0;b<=N;b++){ float s=(float)b/N, t=(float)a/M, ss=s, tt=t; float *ox=&px[a*(N+1)+b], *oy=&py[a*(N+1)+b], w0, w1, w2, w3;
        if(dax==1) tt=(float)(t*q0/(t*q0+(1-t)*q1)); else if(dax==2) ss=(float)(s*q0/(s*q0+(1-s)*q1));   /* screen position of texture parameter t (s): 1/depth ~ edge length */
        w0=(1-ss)*(1-tt); w1=ss*(1-tt); w2=ss*tt; w3=(1-ss)*tt; *ox=w0*q->x[0]+w1*q->x[1]+w2*q->x[2]+w3*q->x[3]; *oy=w0*q->y[0]+w1*q->y[1]+w2*q->y[2]+w3*q->y[3];
        if(fa>0){ double w=m[6]*s+m[7]*t+m[8]; *ox+=fa*((float)((m[0]*s+m[1]*t+m[2])/w)-*ox); *oy+=fa*((float)((m[3]*s+m[4]*t+m[5])/w)-*oy); } } }
    /* texture coordinates are bilinear in (s, t) (the texture rectangle: affine); per cell: texel area of the cell / its area in output pixels -> mip level */
    du=(float)(fabs(q->u[1]-q->u[0])>fabs(q->u[3]-q->u[0])?fabs(q->u[1]-q->u[0]):fabs(q->u[3]-q->u[0]));
    dv=(float)(fabs(q->v[3]-q->v[0])>fabs(q->v[1]-q->v[0])?fabs(q->v[3]-q->v[0]):fabs(q->v[1]-q->v[0]));
    for(lv=0;lv<tx->nl;lv++){   /* one pass per mip level: the cells of that level */
        int any=0;
        for(a=0;a<M;a++) for(b=0;b<N;b++){ int i0=a*(N+1)+b, i1=i0+1, i2=i0+N+2, i3=i0+N+1, L, base, k; double area, texA, lod;
            area=fabs((double)(px[i2]-px[i0])*(py[i3]-py[i1])-(double)(py[i2]-py[i0])*(px[i3]-px[i1]))*0.5*g_gpuOutScale*g_gpuOutScale;
            texA=(double)(du/N)*(dv/M)*(double)(1<<(2*tx->hd));   /* (a 4x picture: its texels) */
            lod=area>1e-9 ? 0.5*log(texA/area)/log(2.0) : 99.0; L=lod<0.25?0:(int)(lod+0.25); if(L>tx->nl-1) L=tx->nl-1;
            if(L!=lv) continue;
            if(!any){ any=1; }
            if((base=GpuBatchFor(tx->lv[lv],q->clip,4,6))<0) return;
            { int ids[4]={i0,i1,i2,i3}; float cs[4], ct[4]; cs[0]=(float)b/N; ct[0]=(float)a/M; cs[1]=(float)(b+1)/N; ct[1]=ct[0]; cs[2]=cs[1]; ct[2]=(float)(a+1)/M; cs[3]=cs[0]; ct[3]=ct[2];
              for(k=0;k<4;k++){ SDL_Vertex *o=&g_gv[g_gnv+k]; float s=cs[k], t=ct[k], w0=(1-s)*(1-t), w1=s*(1-t), w2=s*t, w3=(1-s)*t;
                  o->position.x=px[ids[k]]; o->position.y=py[ids[k]]; o->color.r=o->color.g=o->color.b=o->color.a=1.0f;
                  o->tex_coord.x=(w0*q->u[0]+w1*q->u[1]+w2*q->u[2]+w3*q->u[3])/tx->w; o->tex_coord.y=(w0*q->v[0]+w1*q->v[1]+w2*q->v[2]+w3*q->v[3])/tx->h; } }
            g_gnv+=4; g_gb[g_gnb-1].nv+=4; GpuAddTri(base,base+1,base+2); GpuAddTri(base,base+2,base+3); } }
}
static void GpuEmitFlat(const RrGpuQuad *q)
{   int base, k; PALETTEENTRY c; float minY=q->y[0], maxY=q->y[0], yy[4];
    if((base=GpuBatchFor(NULL,q->clip,4,6))<0) return;
    memset(&c,0,sizeof c); if(g_primary && g_primary->pal) c=g_primary->pal->e[q->colour&255];
    for(k=1;k<4;k++){ if(q->y[k]<minY) minY=q->y[k]; if(q->y[k]>maxY) maxY=q->y[k]; }
    for(k=0;k<4;k++){ yy[k]=q->y[k]; if(maxY-minY<1.0f && yy[k]==maxY) yy[k]=minY+1.0f; }   /* the software filler always draws at least one row */
    for(k=0;k<4;k++){ SDL_Vertex *o=&g_gv[g_gnv+k]; o->position.x=q->x[k]; o->position.y=yy[k]; o->color.r=c.peRed/255.0f; o->color.g=c.peGreen/255.0f; o->color.b=c.peBlue/255.0f; o->color.a=1.0f; o->tex_coord.x=o->tex_coord.y=0; }
    g_gnv+=4; g_gb[g_gnb-1].nv+=4; GpuAddTri(base,base+1,base+2); GpuAddTri(base,base+2,base+3); }

/* ---------------------------------------------------------------- exports */
static int GpuWanted(void){ return g_ren && !g_headless; }   /* every race with a window (InitVideo accepts accelerated renderers only); RR_HEADLESS=1 has none: its races are not drawn */
/* start of every race (after RR_RaceBegin): 1 = the game hands its world to RR_GpuQuad */
__declspec(dllexport) int __stdcall RR_GpuRace(void)
{   g_gpuOn=GpuWanted(); g_gpuScene=0; LOG("GPU renderer: %s",g_gpuOn?"on":"off"); return g_gpuOn; }
__declspec(dllexport) void __stdcall RR_GpuSceneBegin(unsigned char *frame, int pitch, int w, int h, const int *clip)
{   int y; DWORD ps;
    if(!g_gpuOn || !frame || w<=0 || h<=0 || w>4096 || h>4096) return;
    if(g_gpuBgCap<w*h){ free(g_gpuBg); g_gpuBg=(BYTE*)malloc((size_t)w*h); g_gpuBgCap=g_gpuBg?w*h:0; if(!g_gpuBg) return; }
    g_gpuBgW=w; g_gpuBgH=h; memcpy(g_gpuClip,clip,sizeof g_gpuClip);
    if(!HsCover(&g_gpuCov[0],&g_gpuCov[1])) g_gpuCov[0]=g_gpuCov[1]=0;
    for(y=clip[1]<0?0:clip[1];y<=clip[3] && y<h;y++) if(y<g_gpuCov[0] || y>=g_gpuCov[1]) memcpy(g_gpuBg+(size_t)y*w,frame+(size_t)y*pitch,(size_t)w);   /* (only what GpuCompose reads: the view's rows the HD sky does not hide) */
    { int x0=clip[0]<0?0:clip[0], x1=clip[2]>w?w:clip[2], y0=clip[1]<0?0:clip[1], y1=clip[3]>=h?h-1:clip[3];   /* viewport -> marker colour */
      for(y=y0;y<=y1;y++) if(x1>x0) memset(frame+(size_t)y*pitch+x0,g_gpuMark,(size_t)(x1-x0)); }
    { static int sl=-1; if(sl<0) sl=getenv("RR_SCENELOG")!=NULL; if(sl && g_gpuFrame%500==0) HrStats(); }   /* test switch RR_SCENELOG=1: every 500 scenes the time + HD Rider's state */
    g_gpuMarkStale=g_gpuMarkPrev; g_gpuMarkPrev=g_gpuMark; g_gpuFrame++; GpuListReset(); W3SceneBegin(); HhSceneBegin(); g_gpuScene=1; if(g_gpuRiderQ) g_gpuRiderFrames++; g_gpuRiderQ=0; g_gpuFrames++;
    W3StartPal(g_primary?g_primary->pal:NULL);   /* (a race fading in: its full palette at once - world3d.inc) */
    ps=GpuPalSum(g_primary?g_primary->pal:NULL); if(ps!=g_gpuPal){ GpuTexDropAll(); g_gpuPal=ps; }   /* palette fades: the textures are rebuilt */
    SlScene();   /* (the course's sprite list: this palette's scenes) */
    { float sx=g_wsSx, sy=g_wsSy; g_gpuOutScale=(float)sqrt(sx*sy); if(g_gpuOutScale<0.25f) g_gpuOutScale=0.25f; } }
static int W3Sprite(const RrGpuQuad *q, const GpuTex *tx);   /* world3d.inc: into the 3D pass (with depth) */
static void GunMissLog(const RrGpuQuad *q, int hr);
static int HrQuad(const RrGpuQuad *q);   /* hdrider.inc: an HD Rider tile */
static float g_hrWhU = -1, g_hrWhV;   /* the same for every rider's on-bike picture (the spray off the tyre: world3d.inc W3Splash) -> W3Spr.whu / whv */
static float g_hrTyU = -1, g_hrTyV;   /* where the next quad's picture has its back tyre on the road (0..1 across / down, -1 not known): HrQuad -> W3Spr.tyu / tyv */
static float g_hrXDrop;   /* screen pixels HrQuad lowered the next quad by on top of the tyre fit (pose 8): W3Sprite keeps it in W3Spr.xdrop - the rider's shadow ignores it (user 2026-12-21: the bike moves, its shadow stays) */
static void WpNunOverlay(int spr, int w, int h);   /* weapons.inc: the nunchucks over the player's swing */
static int g_w3ns;   /* (world3d.inc: the sprites queued this scene - the last is the one W3Sprite just queued) */
__declspec(dllexport) void __stdcall RR_GpuQuad(const RrGpuQuad *q)
{   GpuTex *tx;
    if(!g_gpuOn || !g_gpuScene || !q || W3Replaces(q)) return;
    { static int ptx=-1, pty=-1; if(ptx==-1){ const char *e=getenv("RR_GPULOGPT"); ptx=-2; if(e) sscanf(e,"%d,%d",&ptx,&pty); }   /* test switch RR_GPULOGPT=x,y (frame pixels): every polygon over that point, in drawing order */
      if(ptx>=0){ int i; float x0=q->x[0], x1=q->x[0], y0=q->y[0], y1=q->y[0]; for(i=1;i<4;i++){ if(q->x[i]<x0) x0=q->x[i]; if(q->x[i]>x1) x1=q->x[i]; if(q->y[i]<y0) y0=q->y[i]; if(q->y[i]>y1) y1=q->y[i]; }
        if(ptx>=x0 && ptx<=x1 && pty>=y0 && pty<=y1){ void *bt[14]; char s[200]; int nb=RtlCaptureStackBackTrace(1,14,bt,NULL), k; s[0]=0;   /* (+ the call stack: map it with the exe's .map) */
            for(k=0;k<nb;k++) _snprintf(s+strlen(s),sizeof s-strlen(s)-1," %p",bt[k]);
            LOG("quadpt scene %u '%.8s' levels %d colour %d world %d clip %d,%d,%d,%d xy %.0f,%.0f %.0f,%.0f %.0f,%.0f %.0f,%.0f stack%s", g_gpuFrame, q->name, q->levels, q->colour, q->world,
            q->clip[0], q->clip[1], q->clip[2], q->clip[3], q->x[0],q->y[0],q->x[1],q->y[1],q->x[2],q->y[2],q->x[3],q->y[3], s); } } }
    if(q->levels<=0){ if(!W3Sprite(q,NULL)) GpuEmitFlat(q); return; }
    if(!q->bits[0] || q->w<=0 || q->h<=0 || q->w>2048 || q->h>2048) return;
    if(q->flags&RRG_SNAP) g_gpuRiderQ++;
    { static int rl=-1; if(rl<0) rl=getenv("RR_RIDERLOG")!=NULL;   /* test switch RR_RIDERLOG=1: every rider tile (scene, rider, HiBob sprite, size, corners, uv) */
      if(rl && q->riderSprite>=0) LOG("riderlog %u %08x %d %d %d %d %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f", g_gpuFrame, q->objId, q->objKind, q->riderSprite, q->w, q->h,
          q->x[0],q->y[0],q->x[1],q->y[1],q->x[2],q->y[2],q->x[3],q->y[3], q->u[0],q->v[0],q->u[2],q->v[2]); }
    if(HrQuad(q)){ GunMissLog(q,1); return; } GunMissLog(q,0);
    if(!(tx=GpuTexFor(q))) return;
    if(!W3Sprite(q,tx)) GpuEmitQuad(q,tx);
    else {
        if(q->objKind==RRO_PLAYER && !(q->objFlags&RRQ_SHADOW) && WpClubSprite(q->riderSprite)){ int lw=WpPlayerPic(q->riderSprite);
            if(lw>0 && !(lw&0xff00)) WpSwingLive(g_w3ns-1,q->riderSprite,q->w,q->h,lw,NULL);   /* (his weapon, live over the tile - no mask: the game's tile has none) */
            WpNunOverlay(q->riderSprite,q->w,q->h); } } }   /* (the nunchucks / the stop sign: drawn live over him, weapons.inc) */

/* ---------------------------------------------------------------- course map + FPS counter (Video Options, GPU races) */
/* The course comes from the game at the race start (RR_GpuCourse, src\road\road_build.c): per segment the curve of the road, its width and, on split
   roads, the second carriageway's lateral offset.  Here it becomes a line: heading += curve / segment length (the segment is taken as 2 road widths long:
   the physical 5 m against a 12 m road coils the line up - like every road racer of its time the game exaggerates its curves; 3 widths give the courses
   about one turn of total bending, which reads like the real roads), one step per segment; the second carriageway is drawn beside it at its offset.  The line is turned so that the
   start is at the bottom and the finish at the top and fitted into a panel on the right of the race view.  Every frame RR_GpuCourseProgress gives the
   riders' distances to the finish line (the game's own values). */
static float *g_cmX, *g_cmY, *g_cmBX, *g_cmBY, g_cmOff[RRC_MAX], g_cmRamp[RRC_MAX]; static unsigned char *g_cmSplit; static int g_cmN, g_cmFinish = -1;
static RrCourseProgress g_cmProg; static int g_cmHaveProg;
#define BT_SHOWN 5   /* bounty targets marked at once: the nearest in the picture */
static struct { float x, y, sz; int kind, gang; } g_btLab[BT_SHOWN]; static int g_btLabN;   /* (world3d.inc finds them; x, y, sz 0..1 of the picture's width, height, width) */
static int g_chSeen[4], g_wgSeen[3]; static float g_chMeX = 0.5f, g_chMeY = 0.68f;   /* the scanner's chasers drawn in this frame's picture; the player's bike across it, 0..1 (world3d.inc) */
/* how the cops, the assassins and the wingmen are pointed out, each its own way (Restroom > Game Options > Show cops / assassins / wingmen; user, 2026-12-29 "make them more subtle and put
   them at the bottom ... indicator arrows from the biker, or right hand side of the screen in the list of wingmen or on the map ... by default just give me black arrows at the bottom of the
   screen", then "you should be able to customise how cops, assassins and wingmen appear"): 0 arrows at the bottom (the cops' with the distance), 1 around the bike, 2 rows on the right
   (MkRows), 3 only dots on the course map (the map off: 0), 4 off.  Tests: RR_MARKS=<cops><assassins><wingmen>, e.g. 002 */
enum { MK_COP, MK_ASS, MK_WING };
static int HudMark(int kind)
{   static int env[3] = { -2 }; int k; if (env[0] == -2) { const char *e = getenv("RR_MARKS"); int q, ok = e && strlen(e) >= 3; for (q = 0; q < 3; q++) env[q] = ok && e[q] >= '0' && e[q] <= '4' ? e[q] - '0' : -1; }
    k = env[kind] >= 0 ? env[kind] : g_vid.mark[kind]; return k == 3 && !(CourseMapWanted() && g_cmN > 1) ? 0 : k; }
static int CourseMapWanted(void){ char *e=getenv("RR_COURSE_MAP"); if(e && *e) return *e=='1' && GpuWanted(); return GpuWanted() && g_vid.map; }
static int FpsWanted(void){ char *e=getenv("RR_FPS"); if(e && *e) return *e=='1'; return g_vid.fps; }
__declspec(dllexport) int __stdcall RR_CourseMapOn(void){ return CourseMapWanted(); }
__declspec(dllexport) void __stdcall RR_GpuCourse(const RrCourseMap *m)
{   int i, n; double h=0, x=0, y=0, wsum=0; int wn=0; float ax, ay, ang, ca, sa;
    free(g_cmX); free(g_cmY); free(g_cmBX); free(g_cmBY); free(g_cmSplit); g_cmX=g_cmY=g_cmBX=g_cmBY=NULL; g_cmSplit=NULL; g_cmN=0; g_cmHaveProg=0; g_cmGen++;
    if(!m || m->n<2) return; n=m->n>RRC_MAX?RRC_MAX:m->n;
    g_cmX=(float*)malloc(n*4); g_cmY=(float*)malloc(n*4); g_cmBX=(float*)malloc(n*4); g_cmBY=(float*)malloc(n*4); g_cmSplit=(unsigned char*)malloc(n);
    if(!g_cmX||!g_cmY||!g_cmBX||!g_cmBY||!g_cmSplit) return;
    for(i=0;i<n;i++) if(m->width[i]>0){ wsum+=m->width[i]; wn++; }
    for(i=0;i<n;i++){ double w=m->width[i]>0?m->width[i]:(wn?wsum/wn:1000.0), seg=w*2.0/1.4;   /* 2 road widths per segment (3 looked too straight against the game), bends x 1.4 (user: still too straightened) */
        h+=m->curve[i]/seg; x+=sin(h); y+=cos(h);
        g_cmX[i]=(float)x; g_cmY[i]=(float)y; g_cmSplit[i]=m->sep[i]>0?1:(m->sep[i]<0?2:0);   /* split road: which side the second carriageway is on */
        {   /* the fork (user, 2026-12-05 "it should show forks"): the second carriageway at the game's lateral offset from the first (map units: a segment's length
               = seg lateral units), across the heading - to the right for a positive offset; a road at least 1.5 units out so a narrow split still reads as two */
            double o=m->sep[i]/seg; g_cmOff[i]=(float)(o<0?-o:o);
            g_cmBX[i]=(float)x; g_cmBY[i]=(float)y; } }
    {   int a=-1; for(i=0;i<=n;i++){ int sp=i<n && g_cmSplit[i]; if(sp && a<0) a=i; if(!sp && a>=0){ int k; for(k=a;k<i;k++){ float r=(k-a+1)/10.0f, q=(i-k)/10.0f; g_cmRamp[k]=r<q?(r<1?r:1):(q<1?q:1); } a=-1; } } }   /* (10 segments in, 10 out) */
    g_cmFinish=m->finish>=0 && m->finish<n ? m->finish : n-1;
    ax=g_cmX[g_cmFinish]-g_cmX[0]; ay=g_cmY[g_cmFinish]-g_cmY[0]; ang=(float)atan2(ax,ay); ca=(float)cos(ang); sa=(float)sin(ang);   /* turn start -> finish to point up */
    for(i=0;i<n;i++){ float px=g_cmX[i], py=g_cmY[i]; g_cmX[i]=px*ca-py*sa; g_cmY[i]=px*sa+py*ca; px=g_cmBX[i]; py=g_cmBY[i]; g_cmBX[i]=px*ca-py*sa; g_cmBY[i]=px*sa+py*ca; }
    g_cmGen++; g_cmN=n; LOG("course map: %d segments, finish at %d",n,g_cmFinish);
    { int ns=0; float mx=0; for(i=0;i<n;i++) if(m->sep[i]!=0){ ns++; if(fabsf(m->sep[i])>mx) mx=fabsf(m->sep[i]); } LOG("course map: %d split segments, offset up to %.0f",ns,mx); }
    { double sa=0, sabs=0, mx=0, smin=0, smax=0, sl=0; for(i=0;i<n;i++){ double c=m->curve[i]; sa+=c; sabs+=fabs(c); if(fabs(c)>mx) mx=fabs(c); sl+=c; if(sl<smin) smin=sl; if(sl>smax) smax=sl; }
      LOG("course map stats: width avg %.1f, curve sum %.1f, sum|c| %.1f, max|c| %.1f, slope range %.1f..%.1f",wn?wsum/wn:0.0,sa,sabs,mx,smin,smax); } }
__declspec(dllexport) void __stdcall RR_GpuCourseProgress(const RrCourseProgress *p){ if(p){ g_cmProg=*p; g_cmHaveProg=1; } }

/* between ExBegin and ExFlush the segments are gathered and drawn in one call (2026-12-25, profile: the course map was some 2000 draw calls a frame, 0.7 ms) - same order, same picture */
static SDL_Vertex *g_exV; static int *g_exI, g_exN, g_exCap, g_exOn;
static void ExBegin(void){ g_exOn=1; g_exN=0; }
static void ExFlush(void){ if(g_exN) SDL_RenderGeometry(g_ren,NULL,g_exV,g_exN*4,g_exI,g_exN*6); g_exN=0; g_exOn=0; }
static void ExQuad(float x0,float y0,float x1,float y1,float wd,SDL_FColor c)   /* a thick line segment */
{   SDL_Vertex v[4]; static const int idx[6]={0,1,2,0,2,3}; float dx=x1-x0, dy=y1-y0, l=(float)sqrt(dx*dx+dy*dy), nx, ny; int k;
    if(l<1e-4f) return; nx=-dy/l*wd*0.5f; ny=dx/l*wd*0.5f;
    v[0].position.x=x0+nx; v[0].position.y=y0+ny; v[1].position.x=x1+nx; v[1].position.y=y1+ny; v[2].position.x=x1-nx; v[2].position.y=y1-ny; v[3].position.x=x0-nx; v[3].position.y=y0-ny;
    for(k=0;k<4;k++){ v[k].color=c; v[k].tex_coord.x=v[k].tex_coord.y=0; }
    if(g_exOn && g_exN==g_exCap){ int nc=g_exCap?g_exCap*2:1024, q; SDL_Vertex *nv=(SDL_Vertex*)realloc(g_exV,sizeof(SDL_Vertex)*4*nc); int *ni; if(nv) g_exV=nv; ni=(int*)realloc(g_exI,sizeof(int)*6*nc); if(ni) g_exI=ni;
        if(nv && ni){ for(q=g_exCap;q<nc;q++) for(k=0;k<6;k++) g_exI[q*6+k]=q*4+idx[k]; g_exCap=nc; } }
    if(g_exOn && g_exN<g_exCap){ memcpy(g_exV+g_exN*4,v,sizeof v); g_exN++; return; }
    SDL_RenderGeometry(g_ren,NULL,v,4,idx,6); }
static void ExDot(float x,float y,float r,SDL_FColor c){ SDL_FRect f; f.x=x-r; f.y=y-r; f.w=r*2; f.h=r*2; SDL_SetRenderDrawColorFloat(g_ren,c.r,c.g,c.b,c.a); SDL_RenderFillRect(g_ren,&f); }
static const char *IcVkName(int vk, char *buf);   /* (inputcfg.inc: a key's name) */
/* (Configure Input's own rows, controller.inc: 11 Block, 12 Use item, 13 Next item, 14 Medikit, 15 Adrenaline) */
/* ---- HUD lettering: GDI text (the dash's Impact) made into textures, kept in a small cache (the item HUD, the course map) ---- */
/* (2026-12-25: a text that changes every frame - the gap to the next rider - made a font, a bitmap and a texture each time.  Now: the fonts and each letter's picture are kept, a text is put
   together from them - the same pixels as TextOut's, whole-pixel advances - and the slot's texture is used again when it is big enough) */
typedef struct HudTx { SDL_Texture *t; char s[48]; int px, w, h, font, tw, th; DWORD used; } HudTx;   /* (tw, th: the texture's size; the text is its top left w x h) */
static HudTx g_hudTx[96];
typedef struct HudFont { int px, font, h, pad; HFONT f; struct { short adv, w; BYTE *a; } g[256]; } HudFont;   /* (a letter: w = adv + 2 pad columns of coverage, h rows) */
static HudFont *g_hudFont[24]; static int g_hudFontN;
static HudFont *HudFontGet(int px, int font)
{   int i; HudFont *q; for (i = 0; i < g_hudFontN; i++) if (g_hudFont[i]->px == px && g_hudFont[i]->font == font) return g_hudFont[i];
    if (g_hudFontN >= 24) { q = g_hudFont[0]; for (i = 0; i < 256; i++) free(q->g[i].a); DeleteObject(q->f); free(q); g_hudFontN--; memmove(g_hudFont, g_hudFont + 1, sizeof g_hudFont[0] * g_hudFontN); }   /* (the oldest: only when the window is resized a lot) */
    if (!(q = (HudFont *)calloc(1, sizeof *q))) return NULL;
    q->px = px; q->font = font; q->pad = px / 2 + 2;
    q->f = CreateFontA(-px, 0, 0, 0, font == RR_FONT_ARIAL ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(font));
    return g_hudFont[g_hudFontN++] = q; }
static int HudGlyph(HudFont *q, unsigned char ch)   /* 1 = the letter's picture is there */
{   HDC dc; HBITMAP bm, ob; HFONT of; BITMAPINFO bi; DWORD *bits; SIZE sz; int W, x, n; char s[2] = { (char)ch, 0 };
    if (q->g[ch].a) return 1;
    if (!(dc = CreateCompatibleDC(NULL))) return 0;
    of = (HFONT)SelectObject(dc, q->f); GetTextExtentPoint32A(dc, s, 1, &sz); W = sz.cx + 2 * q->pad; q->h = sz.cy;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -sz.cy; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    if ((bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0)) != NULL) {
        ob = (HBITMAP)SelectObject(dc, bm); memset(bits, 0, (size_t)W * sz.cy * 4); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255)); TextOutA(dc, q->pad, 0, s, 1); GdiFlush();
        if ((q->g[ch].a = (BYTE *)malloc((size_t)W * sz.cy)) != NULL) { n = W * sz.cy; for (x = 0; x < n; x++) { DWORD c = bits[x]; q->g[ch].a[x] = (BYTE)(((c >> 16 & 255) + (c >> 8 & 255) + (c & 255)) / 3); } q->g[ch].adv = (short)sz.cx; q->g[ch].w = (short)W; }
        SelectObject(dc, ob); DeleteObject(bm); }
    SelectObject(dc, of); DeleteDC(dc); return q->g[ch].a != NULL; }
static SDL_Texture *HudTextTex(const char *str, int px, int font, int *tw, int *th)   /* white letters, alpha = coverage (colour them with SDL_SetTextureColorMod); the text is the texture's top left tw x th */
{   int i, k = -1, W, H, x, y, pen; DWORD now = GetTickCount(), oldest = 0xffffffffu; HudFont *q; const unsigned char *c; static DWORD *bits; static int bitsN; HudTx *t;
    for (i = 0; i < 96; i++) if (g_hudTx[i].t && g_hudTx[i].px == px && g_hudTx[i].font == font && !strcmp(g_hudTx[i].s, str)) { g_hudTx[i].used = now; *tw = g_hudTx[i].w; *th = g_hudTx[i].h; return g_hudTx[i].t; }
    for (i = 0; i < 96; i++) { if (!g_hudTx[i].t) { k = i; break; } if (g_hudTx[i].used < oldest) { oldest = g_hudTx[i].used; k = i; } }
    t = &g_hudTx[k]; if (!(q = HudFontGet(px, font))) return NULL;
    for (W = 4, c = (const unsigned char *)str; *c; c++) { if (!HudGlyph(q, *c)) return NULL; W += q->g[*c].adv; }
    H = q->h + 2; if (W < 1) W = 1; if (H < 1) H = 1;
    if (!t->t || t->tw < W || t->th < H || t->tw > W * 2 + 64) { if (t->t) SDL_DestroyTexture(t->t); t->tw = (W + 31) & ~31; t->th = H; t->t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, t->tw, t->th);
        if (!t->t) return NULL; SDL_SetTextureBlendMode(t->t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t->t, SDL_SCALEMODE_LINEAR); }
    if (bitsN < t->tw * t->th) { free(bits); bitsN = t->tw * t->th; if (!(bits = (DWORD *)malloc((size_t)bitsN * 4))) { bitsN = 0; return NULL; } }
    for (i = 0; i < t->tw * t->th; i++) bits[i] = 0xffffff;
    for (pen = 2, c = (const unsigned char *)str; *c; pen += q->g[*c].adv, c++) for (y = 0; y < q->h; y++) { const BYTE *a = q->g[*c].a + (size_t)y * q->g[*c].w; DWORD *o = bits + (size_t)(y + 1) * t->tw;
        for (x = 0; x < q->g[*c].w; x++) { int X = pen - q->pad + x; DWORD v = a[x], b; if (!v || X < 0 || X >= W) continue; b = o[X] >> 24; v = v + b - (v * b + 127) / 255; o[X] = (v << 24) | 0xffffff; } }
    if (!TxUpRows(t->t, bits, t->tw, 0, t->th - 1)) SDL_UpdateTexture(t->t, NULL, bits, t->tw * 4);
    lstrcpynA(t->s, str, sizeof t->s); t->px = px; t->font = font; t->w = W; t->h = H; t->used = now;
    *tw = W; *th = H; return t->t; }
/* text at (x, y) (al: 0 left, 1 centre, 2 right), px tall, with a dark drop shadow; returns its width */
static float HudText(float x, float y, const char *str, int px, int font, SDL_Color c, int al)
{   int tw, th; SDL_FRect r, q; SDL_Texture *t;
    if (!str || !*str || px < 4) return 0;
    if (!(t = HudTextTex(str, px, font, &tw, &th))) return 0;
    q.x = q.y = 0; q.w = (float)tw; q.h = (float)th;
    r.w = (float)tw; r.h = (float)th; r.x = al == 1 ? x - tw / 2.0f : al == 2 ? x - tw : x; r.y = y;
    SDL_SetTextureColorMod(t, 0, 0, 0); SDL_SetTextureAlphaMod(t, (Uint8)(c.a * 3 / 4)); { SDL_FRect s = r; s.x += px / 14.0f + 1; s.y += px / 14.0f + 1; SDL_RenderTexture(g_ren, t, &q, &s); }
    SDL_SetTextureColorMod(t, c.r, c.g, c.b); SDL_SetTextureAlphaMod(t, c.a); SDL_RenderTexture(g_ren, t, &q, &r);
    return (float)tw; }
/* a rounded HUD plate: dark glass, a thin light rim (the dash's chrome) */
static void HudPlate(float x, float y, float w, float h, float rad, SDL_FColor fill, SDL_FColor rim)
{   SDL_Vertex v[64]; int idx[64 * 3], n = 0, ni = 0, k, c; float cx[4] = { x + w - rad, x + rad, x + rad, x + w - rad }, cy[4] = { y + rad, y + rad, y + h - rad, y + h - rad };
    if (rad < 1) rad = 1;
    v[n].position.x = x + w / 2; v[n].position.y = y + h / 2; v[n].color = fill; v[n].tex_coord.x = v[n].tex_coord.y = 0; n++;
    for (c = 0; c < 4; c++) for (k = 0; k <= 6; k++) { float a = (c * 90 + k * 15) * 3.14159265f / 180; v[n].position.x = cx[c] + cosf(a) * rad; v[n].position.y = cy[c] - sinf(a) * rad; v[n].color = fill; v[n].tex_coord.x = v[n].tex_coord.y = 0; n++; }
    for (k = 1; k < n; k++) { idx[ni++] = 0; idx[ni++] = k; idx[ni++] = k + 1 < n ? k + 1 : 1; }
    SDL_RenderGeometry(g_ren, NULL, v, n, idx, ni);
    for (k = 1; k < n; k++) { int j = k + 1 < n ? k + 1 : 1; ExQuad(v[k].position.x, v[k].position.y, v[j].position.x, v[j].position.y, 1.2f, rim); } }
/* the shop's picture of an item (data\mod\shop\<key>.png) as a texture, kept */
static SDL_Texture *HudPic(const char *key, int *w, int *h)
{   static struct { char k[24]; SDL_Texture *t; int w, h; } c[80]; static int n; int i; char p[MAX_PATH]; SDL_Surface *s;   /* (the shop's pictures and the eight gang symbols) */
    for (i = 0; i < n; i++) if (!strcmp(c[i].k, key)) { *w = c[i].w; *h = c[i].h; return c[i].t; }
    if (n >= 80) return NULL;
    lstrcpynA(c[n].k, key, sizeof c[n].k); c[n].t = NULL; c[n].w = c[n].h = 1;
    _snprintf(p, sizeof p, "mod\\shop\\%s.png", key); p[sizeof p - 1] = 0;
    if ((s = SDL_LoadPNG(p)) != NULL) { c[n].t = SDL_CreateTextureFromSurface(g_ren, s); c[n].w = s->w; c[n].h = s->h; SDL_DestroySurface(s);
        if (c[n].t) { SDL_SetTextureBlendMode(c[n].t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(c[n].t, SDL_SCALEMODE_LINEAR); } }
    *w = c[n].w; *h = c[n].h; return c[n++].t; }
static void IcHudLabel(int r, char *b, int n);   /* (inputcfg.inc: what to press for Configure Input row r - the pad's input or the key) */
/* one item tile: the picture fitted in a square of side T at (x, y), dimmed when there are none; a count bottom right, the key / pad input top left */
static void HudTile(float x, float y, float T, const char *key, int count, int sel, int row, float shake, int dim)
{   int pw, ph; SDL_Texture *t = HudPic(key, &pw, &ph); SDL_FRect r; float f; char b[24];
    x += shake;
    HudPlate(x, y, T, T, T * 0.16f, sel ? (SDL_FColor){ 0.30f, 0.24f, 0.05f, 0.80f } : (SDL_FColor){ 0.04f, 0.05f, 0.10f, 0.62f },
             sel ? (SDL_FColor){ 1, 0.85f, 0.25f, 1 } : (SDL_FColor){ 0.62f, 0.64f, 0.72f, 0.75f });
    if (t) { f = (T * 0.80f) / (pw > ph ? pw : ph); r.w = pw * f; r.h = ph * f; r.x = x + (T - r.w) / 2; r.y = y + (T - r.h) / 2;
        SDL_SetTextureColorMod(t, dim ? 110 : 255, dim ? 110 : 255, dim ? 120 : 255); SDL_SetTextureAlphaMod(t, dim ? 150 : 255); SDL_RenderTexture(g_ren, t, NULL, &r); }
    if (count >= 0) { _snprintf(b, sizeof b, "%d", count); b[sizeof b - 1] = 0; HudText(x + T - T * 0.06f, y + T - T * 0.42f, b, (int)(T * 0.36f), RR_FONT_IMPACT, count ? (SDL_Color){ 255, 255, 255, 255 } : (SDL_Color){ 160, 160, 170, 220 }, 2); }
    if (row >= 0) { IcHudLabel(row, b, sizeof b); HudText(x + T * 0.07f, y + T * 0.02f, b, (int)(T * 0.22f), RR_FONT_ARIAL, (SDL_Color){ 190, 215, 255, 230 }, 0); } }
/* the Big Game item HUD (race\arsenal.c through RR_GpuCourseProgress), top left of the window (user, 2026-12-05 "introduce a hud top left corner which has items
   listed there with their actual pictures"): a row of tiles - the weapon carried, the ranged one, medikits, adrenaline, repair kits - the
   selected one (Use item) framed in gold with the Use item / Next item inputs under it; below, the race's messages (block, parry, the bounty, the scanner) */
static void GpuItemHud(int w, int h)
{   const RrCourseProgress *p = &g_cmProg; float s = h / 480.0f, T, x, y, gap, ty; char b[64], k1[16], k2[16]; int n = 0, big; DWORD now = GetTickCount();
    SDL_Color yel = { 255, 220, 70, 255 }, wht = { 240, 240, 245, 255 }, red = { 255, 80, 60, 255 }, grn = { 120, 240, 120, 255 }, blu = { 160, 190, 255, 255 }, gry = { 170, 175, 190, 230 };
    (void)w;
    if (g_cmHaveProg && p->rulesAge >= 0 && p->rulesAge < 180 && p->rulesMsg[0]) {   /* the rules' message on the course (src\race\rules.c - user, 2026-12-20 "There should be a warning on the
                                                                     course that someone is out to get you"): big, centred, a third down, flashing for its first second, fading out */
        SDL_Color c = (p->rulesAge < 30 && (p->rulesAge / 5) & 1) ? (SDL_Color){ 255, 255, 255, 255 } : p->rulesGood ? (SDL_Color){ 120, 245, 120, 255 } : (SDL_Color){ 255, 70, 50, 255 };
        if (p->rulesAge > 140) c.a = (Uint8)(255 * (180 - p->rulesAge) / 40);
        HudText(w / 2.0f, h * 0.20f, p->rulesMsg, (int)(30 * (s < 0.75f ? 0.75f : s)), RR_FONT_IMPACT, c, 1); }
    if (!g_cmHaveProg || (p->medikits < 0 && !p->blockKey)) return;
    if (s < 0.75f) s = 0.75f;
    big = p->medikits >= 0;   /* (a Big Game: the items; any race: the block line) */
    T = 46 * s; gap = 6 * s; x = 10 * s; y = 10 * s;
    if (big) {
        float x0 = x;
        static const char *const key[RRA_N] = { "bare_knuckles", "metal_bat", "bearing_gun", "tire_iron", "bike_chain", "taser", "ninja_star", "mace", "bb_uzi", "shield", "wrench", "bo_shuriken", "flare_gun", "katana", "bb_shotgun", "bb_rifle" }, *const brk[4] = { "bare_knuckles", "brass_knuckles", "brass_knuckles_2", "brass_knuckles_3" };
        {   /* the weapon: its picture; no weapon: the fist */
            int wi = p->wpnIdx >= 0 && p->wpnIdx < RRA_N ? p->wpnIdx : 0;
            HudTile(x, y, T, wi == 0 && p->brass ? brk[p->brass & 3] : key[wi], -1, 0, -1, 0, 0);
            {   int q, any = 0; for (q = 0; q < 2; q++) if (p->wpnAlt[q] >= 0) { int aw = p->wpnAlt[q] & 0xff, sm = (int)(T * 0.48f);   /* what the weapon switch goes to: small, beside it (user 2026-12-23) */
                    if (aw < RRA_N) { HudTile(x + T + gap * 0.6f, y + q * (T - sm), (float)sm, aw == 0 && p->brass ? brk[p->brass & 3] : key[aw], -1, 0, -1, 0, 0); any = 1; } }
                if (any) x += T * 0.48f + gap * 0.6f; }
            x += T + gap * 2; }
        if (p->taser >= 0) {   /* the ranged weapon equipped: its shots left, its own key (user 2026-12-22 "put a button for it") */
            { static int warm; int a, b2; if (p->ranged != warm) { warm = p->ranged; if (RraPellet(warm)) { HudPic(warm == RRA_UZI ? "bb_uzi_a1" : warm == RRA_RIFLE ? "bb_rifle_a1" : "bb_shotgun_a1", &a, &b2); HudPic(warm == RRA_UZI ? "bb_uzi_a2" : warm == RRA_RIFLE ? "bb_rifle_a2" : "bb_shotgun_a2", &a, &b2); } } }   /* (its big picture read now, not at the first shot) */
            HudTile(x, y, T, key[p->ranged > 0 && p->ranged < RRA_N ? p->ranged : RRA_TASER], p->taser, 0, 16, p->taserNoAge >= 0 && p->taserNoAge < 12 ? (float)((p->taserNoAge & 2) ? 3 : -3) * s : 0, p->taser <= 0);
            if (p->reload >= 0 && p->reloadTicks > 0) {   /* a new clip going in: the tile fills up (user 2026-12-28 "the clip reload takes 3-4 seconds") */
                float f = p->reload / (float)p->reloadTicks; if (f > 1) f = 1; HudPlate(x, y + T * (1 - f), T, T * f, 2, (SDL_FColor){ 1, 0.55f, 0.1f, 0.35f }, (SDL_FColor){ 1, 0.6f, 0.1f, 0 });
                HudText(x + T / 2, y + T * 0.26f, "RELOAD", (int)(T * 0.27f), RR_FONT_IMPACT, yel, 1); }
            if (p->ammoGain > 0) { _snprintf(b, sizeof b, "+%d", p->ammoGain); b[sizeof b - 1] = 0; HudText(x + T - T * 0.06f, y + T + 1 * s, b, (int)(T * 0.36f), RR_FONT_IMPACT, (SDL_Color){ 115, 255, 115, 255 }, 2); }   /* (an ammo charm) */
            x += T + gap * 2; }
        {   /* medikit, adrenaline: the selectable ones */
            float sh = p->itemNoAge >= 0 && p->itemNoAge < 12 ? (float)((p->itemNoAge & 2) ? 3 : -3) * s : 0;
            HudTile(x, y, T, "medikit", p->medikits, p->itemSel == 0, 14, p->itemSel == 0 ? sh : 0, p->medikits <= 0);
            if (p->autoMed) HudText(x + T * 0.06f, y + T - (int)(T * 0.30f), "AUTO", (int)(T * 0.26f), RR_FONT_IMPACT, (SDL_Color){ 115, 255, 115, 255 }, 0);   /* (the auto medikit) */
            if (p->healAge >= 0 && p->healAge < 45) HudPlate(x, y, T, T, T * 0.16f, (SDL_FColor){ 0.3f, 1, 0.4f, 0.35f * (1 - p->healAge / 45.0f) }, (SDL_FColor){ 0.4f, 1, 0.5f, 1 });
            x += T + gap;
            HudTile(x, y, T, "adrenaline_shot", p->adrenaline, p->itemSel == 1, 15, p->itemSel == 1 ? sh : 0, p->adrenaline <= 0 && p->adrLeft <= 0);
            if (p->adrLeft > 0) {   /* the shot running: a draining bar, the seconds */
                float f = p->adrLeft / (float)RRA_ADREN_TICKS; HudPlate(x, y + T * (1 - f), T, T * f, 2, (SDL_FColor){ 1, 0.55f, 0.1f, (now / 200) & 1 ? 0.35f : 0.22f }, (SDL_FColor){ 1, 0.6f, 0.1f, 0 });
                _snprintf(b, sizeof b, "%ds", (p->adrLeft + 29) / 30); b[sizeof b - 1] = 0; HudText(x + T / 2, y + T * 0.30f, b, (int)(T * 0.40f), RR_FONT_IMPACT, yel, 1); }
            x += T + gap;   /* the repair kit: picked with Next item, no key of its own */
            HudTile(x, y, T, "repair_kit", p->repairKits, p->itemSel == 2, -1, p->itemSel == 2 ? sh : 0, p->repairKits <= 0);
            if (p->repairAge >= 0 && p->repairAge < 45) HudPlate(x, y, T, T, T * 0.16f, (SDL_FColor){ 0.3f, 1, 0.4f, 0.35f * (1 - p->repairAge / 45.0f) }, (SDL_FColor){ 0.4f, 1, 0.5f, 1 });
            {   /* under the three: Use item / Next item */
                IcHudLabel(12, k1, sizeof k1); IcHudLabel(13, k2, sizeof k2);
                _snprintf(b, sizeof b, "USE %s   NEXT %s", k1, k2); b[sizeof b - 1] = 0;
                HudText(x - 2 * (T + gap), y + T + 2 * s, b, (int)(11 * s), RR_FONT_ARIAL, gry, 0); }
            x += T + gap * 2; }
        /* (no nitro and no scanner here - user 2026-12-23 "remove the nitro icon from the top left corner no longer needed, and any other passive items": the nitro is counted on the bike's dash, hdhud.inc) */
        (void)x0;
        ty = y + T + 16 * s; }
    else ty = y;
    /* the messages, one a line */
    {   int px = (int)(17 * s); float lh = px * 1.05f;
#define LINE(str, col) do { HudText(x0l, ty + n * lh, (str), px, RR_FONT_IMPACT, (col), 0); n++; } while (0)
        float x0l = 10 * s;
        if (p->blockKey) {
            if (p->guardKind != 2 && p->guardAge >= 0 && p->guardAge < 24) LINE("BLOCKED", wht);   /* (a parry shows no word - the sparks say it: user 2026-12-21 "remove the parry word";
                                                                                                    no count either: the guard break is gone) */
            /* (no standing "PARRY / BLOCK <key>" line - user 2026-12-22 "remove the parry / block page up thing": the keys are on the pause screen's controls preview, Escape) */ }
        if (big) {
            if (p->target >= 0 && !p->jobN) { _snprintf(b, sizeof b, p->targetDone ? "%s: DONE" : "GET %s", p->targetName); b[sizeof b - 1] = 0; CharUpperA(b);
                {   /* the target's gang symbol after the name (user 2026-12-20): data\mod\shop\gang_<leader>.png */
                    float wd = HudText(x0l, ty + n * lh, b, px, RR_FONT_IMPACT, p->targetDone ? grn : red, 0); int gw, gh; char gk[16]; SDL_Texture *gt = NULL;
                    if (p->targetChar >= 1 && p->targetChar <= 8) { _snprintf(gk, sizeof gk, "gang_%d", p->targetChar); gt = HudPic(gk, &gw, &gh); }
                    if (gt) { float sz = lh * 1.5f, f = sz / (float)(gw > gh ? gw : gh); SDL_FRect r; r.w = gw * f; r.h = gh * f; r.x = x0l + wd + 8 * s; r.y = ty + n * lh + lh * 0.5f - r.h / 2;
                        SDL_SetTextureColorMod(gt, 255, 255, 255); SDL_SetTextureAlphaMod(gt, p->targetDone ? 140 : 255); SDL_RenderTexture(g_ren, gt, NULL, &r); }
                    n++; } }
            if (p->healAge >= 0 && p->healAge < 60) LINE("+HEALTH", grn);
            if (p->wpnAge >= 0 && p->wpnAge < 120 && p->wpnEvent >= 2 && p->wpnEvent <= 5) {
                static const char *const ev[6] = { "", "", "STOLE %s", "ALREADY GOT %s", "HANDS FULL", "%s BROKE" };
                _snprintf(b, sizeof b, ev[p->wpnEvent], p->wpnName); b[sizeof b - 1] = 0; CharUpperA(b); LINE(b, p->wpnEvent == 2 ? yel : wht); }

            if (p->scanner) {   /* the scanner (user 2026-12-22: one for both): a line for the cop, one for the nearer assassin; nobody about = nothing (user 2026-12-23 "remove the words Scanner: clear") */
                if (HudMark(MK_COP) < 2 && p->cop >= 0 && p->cop < p->nRivals) { float d = (p->rival[p->cop] - p->player) * 256.0f / 85600.0f; _snprintf(b, sizeof b, "COP %.1f MI %s", d < 0 ? -d : d, d < 0 ? "AHEAD" : "BEHIND"); b[sizeof b - 1] = 0; LINE(b, blu); }
                } }   /* (no line for the assassins since 2026-12-29: their markers, more subtle - GpuChaserHud) */
#undef LINE
    }
    SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 255); }
/* the scanner's markers (user 2026-12-23 "show the cops when they are behind the player with a blue indicator on the bottom of the screen pointing where the cop is, same with
   the assassin should be a black indicator with distances when the cops are out of view"): for each police rider (blue) and assassin (black) behind the player and not in the
   picture an arrow pointing down at the bottom of the screen, as far left or right of the player's bike as he rides, his distance over it */
static int g_hrGameRow;   /* hdrider.inc: the player's colour row */
static SDL_Texture *RcLogoTex(int *w, int *h);   /* ridercol.inc: the player's logo in his colour */
static SDL_Texture *HudOwnGang(int *gw, int *gh)   /* the player's gang symbol: his logo, none chosen: his character's */
{   SDL_Texture *t = RcLogoTex(gw, gh); char gk[16]; if (t) return t;
    _snprintf(gk, sizeof gk, "gang_%d", g_hrGameRow >= 1 && g_hrGameRow <= 8 ? g_hrGameRow : 1); return HudPic(gk, gw, gh); }
typedef struct { int kind, m, seen, hp; float dx; SDL_FColor c; } HudMk;   /* metres behind the player (negative = ahead), metres to his right */
static int MkList(HudMk *l)   /* wingmen, cops, assassins: at most 7 */
{   const RrCourseProgress *p = &g_cmProg; int i, k, n = 0;
    for (i = 0; i < 3; i++) if (p->wingHp[i] >= 0) { int hp = p->wingHp[i]; HudMk *q = &l[n++]; q->kind = MK_WING; q->m = p->wingM[i]; q->seen = g_wgSeen[i]; q->hp = hp; q->dx = p->wingDx[i];
        q->c = hp > 50 ? (SDL_FColor){ 0.47f, 0.92f, 0.43f, 1 } : hp > 20 ? (SDL_FColor){ 0.94f, 0.82f, 0.31f, 1 } : (SDL_FColor){ 1, 0.35f, 0.27f, 1 }; }   /* (green / yellow / red: his health) */
    for (k = MK_COP; k <= MK_ASS; k++) for (i = 0; i < p->chN && i < 4; i++) if ((p->chKind[i] != 0) == k) { HudMk *q = &l[n++]; q->kind = k; q->m = p->chM[i]; q->seen = g_chSeen[i]; q->hp = 100;
        q->dx = p->chDx[i] / 1120.0f; q->c = k == MK_COP ? (SDL_FColor){ 0.16f, 0.46f, 1, 1 } : (SDL_FColor){ 0.01f, 0.01f, 0.015f, 1 }; }   /* (chDx: 1/256 of 0x1000 across; 1120 = a metre, as rules.c rr_WingInfo) */
    return n; }
static void MkArrow(float x, float y, float an, float s, float al, SDL_FColor in)   /* an arrowhead at x, y pointing an (0 = up, clockwise): a thin edge, pale round a black one so it shows on a dark road, else dark */
{   SDL_Vertex v[8]; static const int ix[12] = { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 }; static const float ex[4] = { 0, 6.2f, 0, -6.2f }, ey[4] = { -11, 7, 2.5f, 7 };   /* (longer than wide: turned, a corner was taken for the tip) */
    float c = cosf(an), n = sinf(an); int q; SDL_FColor rim = in.r + in.g + in.b < 0.2f ? (SDL_FColor){ 0.85f, 0.86f, 0.9f, 0.55f * al } : (SDL_FColor){ 0.02f, 0.02f, 0.03f, 0.8f * al }; in.a = al;
    for (q = 0; q < 8; q++) { float g = q < 4 ? 1.22f : 1, px = ex[q & 3] * s * g, py = (ey[q & 3] - (q < 4 ? 0.2f : 0)) * s * g;
        v[q].position.x = x + px * c - py * n; v[q].position.y = y + px * n + py * c; v[q].tex_coord.x = v[q].tex_coord.y = 0; v[q].color = q < 4 ? rim : in; }
    SDL_RenderGeometry(g_ren, NULL, v, 8, ix, 12); }
static float MkTop(float x, int w, int h) { float d = (x - w * 0.5f) / (h * 0.5f), y = h * (0.79f + 0.20f * d * d); return y > h * 0.985f ? h * 0.985f : y; }   /* the bottom of the screen, over the dash's curve */
/* the bounties accepted, under the course map (user 2027-01-02): a title, then a row each - the gang's symbol, a target over it for its leader; or CRASH / CHAOS - with how many are down of how many, an
   arrow to the nearest target and his metres; green when done, grey when its own gang was touched.  Returns the y under it */
static void BtRing(float x, float y, float s, float al)   /* a round target: red, white, red */
{   static const float r[4] = { 5.6f, 4.7f, 3.1f, 1.6f }; int i; for (i = 0; i < 4; i++) { SDL_FColor c = i == 0 ? (SDL_FColor){ 0, 0, 0, 0.7f * al } : i == 2 ? (SDL_FColor){ 1, 1, 1, al } : (SDL_FColor){ 1, 0.14f, 0.1f, al }; float R = r[i] * s; HudPlate(x - R, y - R, 2 * R, 2 * R, R, c, c); } }
static float BtRows(float x0, float y0, float s)   /* in columns (user 2027-01-02 "this looks very squished"): symbol | count | arrow and metres, or the job's name */
{   const RrCourseProgress *p = &g_cmProg; int i; const int px = (int)(15 * s), ps = (int)(12 * s); const float lh = 30 * s, xc = x0 + 34 * s, xr = x0 + 66 * s;
    if (p->jobN <= 0) return y0;
    y0 += 6 * s; HudText(x0 + 2 * s, y0, p->jobN > 1 ? "BOUNTIES ACCEPTED" : "BOUNTY ACCEPTED", (int)(11 * s), RR_FONT_IMPACT, (SDL_Color){ 255, 205, 90, 255 }, 0); y0 += 21 * s;
    for (i = 0; i < p->jobN && i < 4; i++, y0 += lh) { int done = p->jobHave[i] >= p->jobNeed[i], off = p->jobOff[i] && !done, tw = 0, th = 0, gw, gh, m; float cy = y0 + lh / 2; char t[32]; const char *nm; SDL_Texture *gt = NULL;
        SDL_Color c = done ? (SDL_Color){ 120, 245, 120, 255 } : off ? (SDL_Color){ 150, 150, 160, 220 } : (SDL_Color){ 255, 255, 255, 255 }, g = done ? c : (SDL_Color){ 200, 204, 216, 255 };
        if (p->jobGang[i] >= 1 && p->jobGang[i] <= 8) { char gk[16]; _snprintf(gk, sizeof gk, "gang_%d", p->jobGang[i]); gt = HudPic(gk, &gw, &gh); }
        if (gt) { float f = 23 * s / (float)(gw > gh ? gw : gh); SDL_FRect d; d.w = gw * f; d.h = gh * f; d.x = x0 + 13 * s - d.w / 2; d.y = cy - d.h / 2;
            SDL_SetTextureColorMod(gt, 255, 255, 255); SDL_SetTextureAlphaMod(gt, done || off ? 130 : 255); SDL_RenderTexture(g_ren, gt, NULL, &d); if (p->jobKind[i] == 0) BtRing(x0 + 22 * s, cy + 7 * s, s * 0.85f, done ? 0.5f : 1); }
        _snprintf(t, sizeof t, "%d/%d", p->jobHave[i], p->jobNeed[i]); t[sizeof t - 1] = 0;
        if (HudTextTex(t, px, RR_FONT_IMPACT, &tw, &th)) HudText(xc, cy - th / 2.0f, t, px, RR_FONT_IMPACT, c, 0);
        nm = off ? "OFF" : p->jobKind[i] == 2 ? "CRASH" : p->jobKind[i] == 3 ? "CHAOS" : done ? "DONE" : NULL;
        if (nm) { if (HudTextTex(nm, ps, RR_FONT_IMPACT, &tw, &th)) HudText(xr, cy - th / 2.0f, nm, ps, RR_FONT_IMPACT, off ? c : g, 0); continue; }
        if (!p->jobNear[i]) continue;
        MkArrow(xr + 5 * s, cy, (float)atan2(p->jobDx[i], -(float)p->jobM[i]), s * 0.7f, 1, (SDL_FColor){ 1, 0.25f, 0.18f, 1 }); m = p->jobM[i] < 0 ? -p->jobM[i] : p->jobM[i];
        if (m < 1000) _snprintf(t, sizeof t, "%d m", m); else _snprintf(t, sizeof t, "%.1f MI", m / 1609.0f); t[sizeof t - 1] = 0;
        if (HudTextTex(t, ps, RR_FONT_IMPACT, &tw, &th)) HudText(xr + 17 * s, cy - th / 2.0f, t, ps, RR_FONT_IMPACT, (SDL_Color){ 255, 130, 110, 255 }, 0); }
    return y0 + 6 * s; }
static void BtLabels(int w, int h)   /* a crosshair over the riders who count, with the VR Goggles worn only (user 2027-01-02 "the indicators should only be visible if you have the VR goggles. show target crosshairs btw not arrows") */
{   float s = h / 480.0f; int i, p; if (s < 0.75f) s = 0.75f;
    for (i = g_btLabN - 1; i >= 0; i--) { float bw = g_btLab[i].sz * w, k = bw / (62 * s), x = g_btLab[i].x * w, y, z, a;
        k = k < 0.6f ? 0.6f : k > 1.15f ? 1.15f : k; z = s * k; y = g_btLab[i].y * h - 32 - 10 * z;   /* (over the goggles' own label: a bar and a symbol, 30 pixels) */
        for (p = 0; p < 2; p++) { SDL_FColor c = p ? (SDL_FColor){ 1, 0.16f, 0.1f, 1 } : (SDL_FColor){ 0, 0, 0, 0.75f }; float wd = (p ? 1.5f : 3.2f) * z, e = p ? 0 : 0.8f * z; int q;
            for (q = 0; q < 20; q++) { a = q * 0.314159f; ExQuad(x + sinf(a) * 6 * z, y - cosf(a) * 6 * z, x + sinf(a + 0.33f) * 6 * z, y - cosf(a + 0.33f) * 6 * z, wd, c); }
            for (q = 0; q < 4; q++) { float dx = (float)((q == 1) - (q == 3)), dy = (float)((q == 2) - (q == 0)); ExQuad(x + dx * (3 * z - e), y + dy * (3 * z - e), x + dx * (9.5f * z + e), y + dy * (9.5f * z + e), wd, c); } }
        ExDot(x, y, 0.9f * z, (SDL_FColor){ 1, 0.16f, 0.1f, 1 }); } }
static void MkRows(int w, int h)   /* style 2, under the course map: each his symbol (the gang's, the police badge, the assassins' mask), an arrow to where he is (up = ahead), the metres */
{   HudMk l[7]; int i, n = MkList(l), px, tw, th; float s = h / 480.0f, lh, x0, y0; char t[24];
    if (s < 0.75f) s = 0.75f; px = (int)(17 * s); lh = 27 * s; x0 = w - 132 * s; y0 = CourseMapWanted() && g_cmN > 1 ? 30 * s + 221 * s + 8 * s : 30 * s;
    y0 = BtRows(x0, y0, s);
    for (i = 0; i < n; i++) { const HudMk *q = &l[i]; int gw = 0, gh = 0, m = q->m < 0 ? -q->m : q->m; float cy = y0 + lh / 2; SDL_Texture *gt; if (HudMark(q->kind) != 2) continue;
        gt = q->kind == MK_WING ? HudOwnGang(&gw, &gh) : HudPic(q->kind == MK_COP ? "vr_police" : "vr_assassin", &gw, &gh);
        if (gt) { float f = (q->kind == MK_ASS ? 20 : 25) * s / (float)(gw > gh ? gw : gh); SDL_FRect d; d.w = gw * f; d.h = gh * f; d.x = x0 + 13 * s - d.w / 2; d.y = cy - d.h / 2;
            if (q->kind == MK_ASS) HudPlate(x0 + 2 * s, cy - 11 * s, 22 * s, 22 * s, 4 * s, (SDL_FColor){ 0.72f, 0.73f, 0.77f, 0.8f }, (SDL_FColor){ 0.02f, 0.02f, 0.03f, 0.8f });   /* (a pale badge: the mask is black) */
            SDL_SetTextureColorMod(gt, 255, 255, 255); SDL_SetTextureAlphaMod(gt, 255); SDL_RenderTexture(g_ren, gt, NULL, &d); }
        MkArrow(x0 + 42 * s, cy, (float)atan2(q->dx, -(float)q->m), s * 0.9f, 1, q->c);
        if (m < 1000) _snprintf(t, sizeof t, "%d m", m); else _snprintf(t, sizeof t, "%.1f MI", m / 1609.0f); t[sizeof t - 1] = 0; tw = th = 0;
        if (HudTextTex(t, px, RR_FONT_IMPACT, &tw, &th)) HudText(x0 + 58 * s, cy - th / 2.0f, t, px, RR_FONT_IMPACT, q->kind == MK_ASS ? (SDL_Color){ 205, 208, 216, 255 } : q->kind == MK_COP ? (SDL_Color){ 120, 180, 255, 255 } :
            (SDL_Color){ (Uint8)(q->c.r * 255), (Uint8)(q->c.g * 255), (Uint8)(q->c.b * 255), 255 }, 0);
        y0 += lh; } }
static void GpuChaserHud(int w, int h)   /* styles 0 and 1, for whoever is not in the picture */
{   HudMk l[7]; float s = h / 480.0f, usedX[7], usedY[7], usedW[7], usedA[7]; int i, j, k, n = 0, na = 0, ord[7], m;
    if (!g_cmHaveProg) return;
    m = MkList(l); if (s < 0.75f) s = 0.75f;
    for (i = 0; i < m; i++) ord[i] = i;
    for (i = 1; i < m; i++) for (j = i; j > 0 && l[ord[j]].m < l[ord[j - 1]].m; j--) { k = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = k; }   /* (the nearest first: he gets the lowest place) */
    for (i = 0; i < m; i++) { const HudMk *q = &l[ord[i]]; int st = HudMark(q->kind), cop = q->kind == MK_COP, px = (int)(17 * s), tw = 0, th = 0; float x, y, hw, nr = 1 - (q->m - 10) / 90.0f, sz, al; char b[32];
        if (st > 1 || q->seen || q->m < (st == 1 && q->kind == MK_WING ? -400 : -12)) continue;   /* (level with him but outside the picture: shown too; around the bike a wingman far ahead as well) */
        nr = nr < 0 ? 0 : nr > 1 ? 1 : nr; sz = s * (0.85f + 0.4f * nr); al = 0.7f + 0.3f * nr;   /* (bigger and darker as he comes: 100 m .. 10 m) */
        if (st == 1) { float an = (float)atan2(q->dx, -(float)q->m), R = 0.20f * h, top, a0 = an; for (k = 1; k < 13; k++) { for (j = 0; j < na && (an - usedA[j] >= 0.19f || usedA[j] - an >= 0.19f); j++) ; if (j == na) break; an = a0 + (k & 1 ? 1 : -1) * ((k + 1) / 2) * 0.19f; }   /* (several the same way: fanned out) */
            usedA[na++] = an; x = g_chMeX * w + sinf(an) * R; y = g_chMeY * h - cosf(an) * R; top = MkTop(x, w, h) - 11 * s; if (y > top) y = top;   /* (never on the dash) */
            MkArrow(x, y, an, sz, al, q->c); continue; }
        x = g_chMeX * w + q->dx * 1120.0f / 256.0f * 0.0325f * h;   /* (the scale of the shots: world3d.inc g_stB.px) */
        if (x < w * 0.05f) x = w * 0.05f; if (x > w * 0.95f) x = w * 0.95f;
        y = MkTop(x, w, h) - 11 * s; hw = 13 * s;
        if (cop) { if (q->m < 1000) _snprintf(b, sizeof b, "COP %d m", q->m < 0 ? 0 : q->m); else _snprintf(b, sizeof b, "COP %.1f MI", q->m / 1609.0f); b[sizeof b - 1] = 0; if (HudTextTex(b, px, RR_FONT_IMPACT, &tw, &th)) hw = tw / 2.0f + 5 * s; }
        for (k = 0; k < n; k++) for (j = 0; j < n; j++) if (x - usedX[j] < hw + usedW[j] && usedX[j] - x < hw + usedW[j] && y - usedY[j] < 34 * s && usedY[j] - y < 34 * s) {   /* (two together: side by side, inwards at the screen's edge;
                                   at most n rounds - never an endless loop) */
            float d = hw + usedW[j] + 1; x = usedX[j] + d < w * 0.97f ? usedX[j] + d : usedX[j] - d; y = MkTop(x, w, h) - 11 * s; }
        usedX[n] = x; usedY[n] = y; usedW[n++] = hw;
        MkArrow(x, y, 3.14159f, cop ? s * 1.15f : sz, cop ? 1 : al, q->c);
        if (tw) { float tx = x; if (tx - tw / 2.0f < 6 * s) tx = 6 * s + tw / 2.0f; if (tx + tw / 2.0f > w - 6 * s) tx = w - 6 * s - tw / 2.0f; HudText(tx, y - 13 * s - th, b, px, RR_FONT_IMPACT, (SDL_Color){ 120, 180, 255, 255 }, 1); } } }
static void W3GrPanel(int w, int h);   /* (world3d.inc: the F10 grass panel) */
/* the course map's lines (some 2000 segments) drawn once into a texture as big as they are in the window, and again only when the bike reached the next piece or the race / the window changed
   (2026-12-25): the blended picture is premultiplied, so putting it on the frame gives what drawing the lines there gave */
static SDL_Texture *g_cmTx; static int g_cmTxW, g_cmTxH;
static int CmBegin(float x, float y, float w, float h, SDL_FRect *dst)
{   float sx=g_wsSx, sy=g_wsSy; int X=(int)floorf(x*sx), Y=(int)floorf(y*sy), W=(int)ceilf((x+w)*sx)-X, H=(int)ceilf((y+h)*sy)-Y;
    if(sx<=0 || sy<=0 || W<1 || H<1 || W>4096 || H>4096) return 0;
    if(!g_cmTx || g_cmTxW!=W || g_cmTxH!=H){ if(g_cmTx) SDL_DestroyTexture(g_cmTx); g_cmTx=SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,W,H); g_cmTxW=W; g_cmTxH=H; if(!g_cmTx) return 0;
        SDL_SetTextureBlendMode(g_cmTx,SDL_BLENDMODE_BLEND_PREMULTIPLIED); SDL_SetTextureScaleMode(g_cmTx,SDL_SCALEMODE_NEAREST); }
    if(!SDL_SetRenderTarget(g_ren,g_cmTx)) return 0;
    SDL_SetRenderScale(g_ren,1,1); SDL_SetRenderDrawColor(g_ren,0,0,0,0); SDL_RenderClear(g_ren); SDL_SetRenderScale(g_ren,sx,sy);
    dst->x=X/sx; dst->y=Y/sy; dst->w=W/sx; dst->h=H/sy; return 1; }
static void GpuDrawExtras(int w,int h)
{   SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_BLEND);
    GpuItemHud(w,h);
    BtLabels(w,h);
    GpuChaserHud(w,h);   /* the scanner: who is behind him */
    HhTextDraw();    /* the HUD's lettering (hdhud.inc) */
    HhRivalDraw();   /* the gang symbol and standing after the rider's name on the dash (hdhud.inc) */
    if(g_cmHaveProg) MkRows(w,h);   /* the list on the right: the wingmen (user 2026-12-20 / 25), the cops and assassins if so chosen */
    if(g_cmN>1 && CourseMapWanted()){
        /* the course map (user, 2026-12-05: "make the ingame map abit more accurate (eg. it should show forks) and also reflect the level start and end you are on
           more accurately ... fit into the racing hud style"): this race only - its start line (segment 0: the map is built from the player's start) to its
           finish - on a HUD plate; the forks' second road where it runs; a green start line, a chequered finish; the distance to go and the race's length in the
           dash's lettering */
        float s=h/480.0f, pw, ph, px, py, minx=1e30f, maxx=-1e30f, miny=1e30f, maxy=-1e30f, sc, ox, oy, pidx, mw, mh; int i, step, last=g_cmFinish>1?g_cmFinish:g_cmN-1, fork=1;
        SDL_FColor edge={0.02f,0.02f,0.05f,0.85f}, road={0.78f,0.79f,0.84f,1}, done={1.0f,0.62f,0.12f,1}, me={1,0.92f,0.1f,1}, them={0.95f,0.35f,0.25f,1};
        SDL_Color wht={240,240,245,255}, gry={170,175,190,230};
        char t[64];
        if(s<0.75f) s=0.75f; if(last>g_cmN-1) last=g_cmN-1;
        pw=120*s; ph=221*s; px=w-pw-10*s; py=30*s;
        static float bbx[4]; static int bbG=-1, bbL; if(bbG!=g_cmGen || bbL!=last){
        for(i=0;i<=last;i++){ float xs[2]={g_cmX[i],g_cmBX[i]}, ys[2]={g_cmY[i],g_cmBY[i]}; int k; for(k=0;k<(g_cmSplit[i] && fork?2:1);k++){ if(xs[k]<minx)minx=xs[k]; if(xs[k]>maxx)maxx=xs[k]; if(ys[k]<miny)miny=ys[k]; if(ys[k]>maxy)maxy=ys[k]; } }
        bbx[0]=minx; bbx[1]=maxx; bbx[2]=miny; bbx[3]=maxy; bbG=g_cmGen; bbL=last; } else { minx=bbx[0]; maxx=bbx[1]; miny=bbx[2]; maxy=bbx[3]; }
        mw=pw-18*s; mh=ph-66*s;   /* (the line's room: the plate less its margins and the two text lines under it) */
        sc=mw/((maxx-minx)>1?(maxx-minx):1); if(mh/((maxy-miny)>1?(maxy-miny):1)<sc) sc=mh/((maxy-miny)>1?(maxy-miny):1);
        ox=px+pw/2-(minx+maxx)/2*sc; oy=py+12*s+mh/2+(miny+maxy)/2*sc;   /* y up */
#define MX(v) (ox+(v)*sc)
#define MY(v) (oy-(v)*sc)
        /* (no plate behind the map: user, 2026-12-05 "get rid of the dark background here and frame" - the line keeps its dark edge, the text its shadow) */
        pidx = g_cmHaveProg ? g_cmFinish - g_cmProg.player : 0; if(pidx<0) pidx=0; if(pidx>last) pidx=(float)last;
        step = last>1200 ? 2 : 1;
        {   int pass; float bx0=0, by0=0; int have0=0, tex, key[8]; static int okey[8]; static SDL_FRect td; static int have; float sox=ox, soy=oy, m=30*s; static int noTex=-1; if(noTex<0) noTex=getenv("RR_MAPLINES")!=NULL;   /* (test switch: the lines every frame, as before) */
            key[0]=g_cmGen; key[1]=w; key[2]=h; key[3]=last; key[4]=(int)ceilf(pidx); key[5]=g_cmN; key[6]=(int)(g_wsSx*65536); key[7]=(int)(g_wsSy*65536);
            if(!noTex && have && g_cmTx && !memcmp(key,okey,sizeof key)) goto cmShow;
            have=0; tex=!noTex && CmBegin(px-m,py-m,pw+m+10*s,ph+2*m,&td); if(tex){ ox-=td.x; oy-=td.y; }
            ExBegin();
            for(pass=0;pass<2;pass++){ have0=0;   /* a dark edge under, then the road over it: the first carriageway and the fork's second */
            for(i=0;i+step<=last;i+=step){ int j=i+step; SDL_FColor c=pass?((i<pidx)?done:road):edge; float wd=(pass?2.6f:5.0f)*s, x0=MX(g_cmX[i]), y0=MY(g_cmY[i]), x1=MX(g_cmX[j]), y1=MY(g_cmY[j]);
                ExQuad(x0,y0,x1,y1,wd,c);
                if(fork && g_cmSplit[j]){   /* the fork's road: from where it leaves (the ramp) to where it comes back */
                    float dx=x1-x0, dy=y1-y0, l=(float)sqrt(dx*dx+dy*dy), d=g_cmOff[j]*sc, sg=g_cmSplit[j]==1?1.0f:-1.0f, bx, by;
                    if(d<6*s) d=6*s; if(d>26*s) d=26*s; d*=g_cmRamp[j]*sg;
                    if(l>1e-4f){ bx=x1-dy/l*d; by=y1+dx/l*d; if(have0) ExQuad(bx0,by0,bx,by,wd*0.85f,c); else ExQuad(x0,y0,bx,by,wd*0.85f,c); bx0=bx; by0=by; have0=1; } }
                else if(have0){ ExQuad(bx0,by0,x1,y1,wd*0.85f,c); have0=0; } } } ExFlush();
            if(tex){ SDL_SetRenderTarget(g_ren,HdrBack()); ox=sox; oy=soy; memcpy(okey,key,sizeof key); have=1;
cmShow:         SDL_RenderTexture(g_ren,g_cmTx,NULL,&td); } }
        {   /* the start line: green across the road; the finish: a chequered bar */
            int f=last>0?last:1, k; float dx=g_cmX[1]-g_cmX[0], dy=g_cmY[1]-g_cmY[0], l=(float)sqrt(dx*dx+dy*dy), L=6*s;
            if(l<1e-4f){ dx=0; dy=1; l=1; }
            ExQuad(MX(g_cmX[0])-dy/l*L,MY(g_cmY[0])-dx/l*L,MX(g_cmX[0])+dy/l*L,MY(g_cmY[0])+dx/l*L,3*s,(SDL_FColor){0.25f,0.95f,0.35f,1});
            dx=g_cmX[f]-g_cmX[f-1]; dy=g_cmY[f]-g_cmY[f-1]; l=(float)sqrt(dx*dx+dy*dy); if(l<1e-4f){ dx=0; dy=1; l=1; }
            for(k=0;k<6;k++){ float a0=-L+2*L*k/6, a1=-L+2*L*(k+1)/6; SDL_FColor c=(k&1)?(SDL_FColor){0.05f,0.05f,0.05f,1}:(SDL_FColor){1,1,1,1};
                ExQuad(MX(g_cmX[f])+dy/l*a0,MY(g_cmY[f])+dx/l*a0,MX(g_cmX[f])+dy/l*a1,MY(g_cmY[f])+dx/l*a1,4*s,c); } }
        if(g_cmHaveProg){ for(i=0;i<g_cmProg.nRivals;i++){ float r=g_cmFinish-g_cmProg.rival[i]; int k; if(r<0||r>last || (HudMark(MK_ASS)>=3 && (i==g_cmProg.ass[0]||i==g_cmProg.ass[1]))) continue; k=(int)r; ExDot(MX(g_cmX[k]),MY(g_cmY[k]),1.8f*s,them); }
            if(g_cmProg.target>=0 && g_cmProg.target<g_cmProg.nRivals && !g_cmProg.targetDone){   /* a Big Game bounty's target (race\arsenal.c): a blinking red ring, grey once taken out */
                float r=g_cmFinish-g_cmProg.rival[g_cmProg.target]; if(r>=0 && r<=last){ int k=(int)r; float x=MX(g_cmX[k]), y=MY(g_cmY[k]);
                    SDL_FColor ring=g_cmProg.targetDone?(SDL_FColor){0.6f,0.6f,0.65f,1}:(SDL_FColor){1,0.1f,0.1f,(GetTickCount()/300)&1?1.0f:0.55f}, core={0.05f,0.05f,0.08f,1};
                    ExDot(x,y,4.5f*s,ring); ExDot(x,y,2.3f*s,core); ExDot(x,y,1.3f*s,ring); } }
            if(HudMark(MK_COP)<3 && g_cmProg.scanner && g_cmProg.cop>=0 && g_cmProg.cop<g_cmProg.nRivals){   /* a police scanner: the police flashing blue / red */
                float r=g_cmFinish-g_cmProg.rival[g_cmProg.cop]; if(r>=0 && r<=last){ int k=(int)r; SDL_FColor c=(GetTickCount()/250)&1?(SDL_FColor){0.2f,0.4f,1,1}:(SDL_FColor){1,0.15f,0.15f,1}; ExDot(MX(g_cmX[k]),MY(g_cmY[k]),3.0f*s,c); } }
            if(HudMark(MK_ASS)<3 && g_cmProg.ascanner){   /* the assassin scanner (user 2026-12-20): the black bikers, a dark dot ringed in red */
                int q; for(q=0;q<2;q++){ int ai=g_cmProg.ass[q]; if(ai<0||ai>=g_cmProg.nRivals) continue;
                    { float r=g_cmFinish-g_cmProg.rival[ai]; if(r>=0 && r<=last){ int k=(int)r; SDL_FColor ring=(GetTickCount()/200)&1?(SDL_FColor){1,0.1f,0.1f,1}:(SDL_FColor){0.55f,0.05f,0.05f,1};
                        ExDot(MX(g_cmX[k]),MY(g_cmY[k]),3.6f*s,ring); ExDot(MX(g_cmX[k]),MY(g_cmY[k]),2.0f*s,(SDL_FColor){0.02f,0.02f,0.03f,1}); } } } }
            {   /* style 3: whoever is shown on the map only, each a dot in his colour.  A few hundred metres are less than a dot on a map of 8 miles: one so near is put just behind or
                   ahead of the player's dot, two there side by side */
                HudMk l[7]; int q, n=MkList(l), k0=(int)pidx, ka=k0>6?k0-6:0, kb=ka+12<last?ka+12:last, nb[2]={0,0}; float mx=MX(g_cmX[k0]), my=MY(g_cmY[k0]), dx=MX(g_cmX[kb])-MX(g_cmX[ka]), dy=MY(g_cmY[kb])-MY(g_cmY[ka]), dl=(float)sqrt(dx*dx+dy*dy);
                if(dl<1e-4f){ dx=0; dy=-1; } else { dx/=dl; dy/=dl; }
                for(q=0;q<n;q++){ float r=g_cmFinish-g_cmProg.player-l[q].m*85600.0f/1609.0f/256.0f, x, y; int k, ah=l[q].m<0; SDL_FColor c=l[q].c, e=l[q].kind==MK_ASS?(SDL_FColor){0.9f,0.12f,0.1f,1}:(SDL_FColor){0.02f,0.02f,0.03f,0.9f};
                    if(HudMark(l[q].kind)!=3) continue; if(r<0) r=0; if(r>last) r=(float)last; k=(int)r; x=MX(g_cmX[k]); y=MY(g_cmY[k]);   /* (85600 units a mile, 256 a segment) */
                    if((x-mx)*(x-mx)+(y-my)*(y-my)<49*s*s){ float a=(ah?7.5f:-7.5f)*s, b; int z=nb[ah]++; b=((z&1)?-1:1)*((z+1)/2)*6.4f*s; x=mx+dx*a-dy*b; y=my+dy*a+dx*b; }
                    if(l[q].kind==MK_COP && ((GetTickCount()/250)&1)) c=(SDL_FColor){1,0.15f,0.15f,1};   /* (blue / red) */
                    ExDot(x,y,3.0f*s,e); ExDot(x,y,2.1f*s,c); } }
            { int k=(int)pidx; ExDot(MX(g_cmX[k]),MY(g_cmY[k]),3.6f*s,(SDL_FColor){0,0,0,0.9f}); ExDot(MX(g_cmX[k]),MY(g_cmY[k]),2.6f*s,me); } }
#undef MX
#undef MY
        {   /* the distance to go (big) and the race's length */
            float ml=g_cmHaveProg && g_cmProg.miles>0 ? g_cmProg.miles : (g_cmHaveProg?0.0f:g_cmFinish*256.0f/85600.0f);
            /* (stacked by their measured heights, the small line fitted to the map's width: user, 2026-12-05 "fix the overlapping text" - fixed offsets let the big line run into it) */
            int fs=(int)(10*s), tw=0, th=0, bw=0, bh=0; float yb=py+ph-4*s;
            _snprintf(t,sizeof t,"TO GO  -  RACE %.1f MI",g_cmFinish*256.0f/85600.0f); t[sizeof t-1]=0;
            if(HudTextTex(t,fs,RR_FONT_ARIAL,&tw,&th) && tw>pw-4*s){ fs=(int)(fs*(pw-4*s)/tw); if(fs<6) fs=6; HudTextTex(t,fs,RR_FONT_ARIAL,&tw,&th); }
            HudText(px+pw/2,yb-th,t,fs,RR_FONT_ARIAL,gry,1);
            _snprintf(t,sizeof t,"%.1f MI",ml); t[sizeof t-1]=0; HudTextTex(t,(int)(22*s),RR_FONT_IMPACT,&bw,&bh);
            HudText(px+pw/2,yb-th-bh+bh*0.12f,t,(int)(22*s),RR_FONT_IMPACT,wht,1); }
        SDL_SetRenderDrawColor(g_ren,255,255,255,255); }
    if(FpsWanted()){
        static DWORD t0; static int frames, fps; char t[24]; DWORD now=GetTickCount(); SDL_FRect bg;
        frames++; if(!t0) t0=now; if(now-t0>=500){ fps=(int)(frames*1000/(now-t0)); frames=0; t0=now; }
        _snprintf(t,sizeof t,"FPS %d",fps); t[sizeof t-1]=0;
        bg.x=w-(float)strlen(t)*8-12; bg.y=4; bg.w=(float)strlen(t)*8+8; bg.h=14; SDL_SetRenderDrawColor(g_ren,0,0,0,140); SDL_RenderFillRect(g_ren,&bg);
        SDL_SetRenderDrawColor(g_ren,255,255,90,255); SDL_RenderDebugText(g_ren,bg.x+4,bg.y+3,t); }
    W3GrPanel(w,h);   /* the F10 grass panel (world3d.inc) */
    SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_NONE); }
/* the race is over / the frame chain went away */

static void GpuRaceEnd(void){ g_cmGen++; W3RaceEnd(); if(g_gpuOn && SlRecOn()) SlWrite(); if(g_gpuOn) LOG("GPU race end: %lu scenes, riders drawn in %lu",g_gpuFrames,g_gpuRiderFrames); g_gpuOn=0; g_gpuScene=0; g_gpuFrames=g_gpuRiderFrames=0; g_gpuRiderQ=0; GpuListReset(); g_cmN=0; g_cmHaveProg=0; }

/* a picture sent to the GPU: only the rows y0..y1 that changed (2026-12-25), straight into the texture's memory (world3d.inc TxUpRows: SDL_UpdateTexture makes a staging texture every time).
   k = 0 the background (g_tex), 1 the overlay, 2 the dash; g_upNew[k] = its texture is new or was written elsewhere: all of it.  RR_FULLUPLOAD=1 all of it every frame */
static int UpFull(void){ static int full=-1; if(full<0) full=getenv("RR_FULLUPLOAD")!=NULL; return full; }
static void UpRows(int k, SDL_Texture *t, const DWORD *px, int w, int h, int y0, int y1)
{   SDL_Rect r; if(g_upNew[k] || UpFull()){ g_upNew[k]=0; y0=0; y1=h-1; }
    if(y1<y0 || TxUpRows(t,px,w,y0,y1)) return;
    r.x=0; r.y=y0; r.w=w; r.h=y1-y0+1; SDL_UpdateTexture(t,&r,px+(size_t)y0*w,w*4); }
/* are two rows of the game's 8-bit frame the same picture?  a's marker colour is ma, b's mb (256 = none): a marker pixel only equals a marker pixel */
static int RowSame(const BYTE *a, int ma, const BYTE *b, int mb, int n)
{   int i=0; const __m128i A=_mm_set1_epi8((char)ma), B=_mm_set1_epi8((char)mb);
    if(ma>255 || mb>255 || ma<0 || mb<0) return !memcmp(a,b,(size_t)n);
    for(;i+16<=n;i+=16){ __m128i p=_mm_loadu_si128((const __m128i*)(a+i)), q=_mm_loadu_si128((const __m128i*)(b+i)), kp=_mm_cmpeq_epi8(p,A), kq=_mm_cmpeq_epi8(q,B);
        if(_mm_movemask_epi8(_mm_or_si128(_mm_and_si128(kp,kq),_mm_andnot_si128(_mm_or_si128(kp,kq),_mm_cmpeq_epi8(p,q))))!=0xffff) return 0; }
    for(;i<n;i++) if((a[i]==ma)!=(b[i]==mb) || (a[i]!=ma && a[i]!=b[i])) return 0;
    return 1; }

/* present of the race frame s: draw the three layers; 0 = not a GPU frame (normal path) */
static int GpuCompose(Surf *s)
{   DWORD lut[256], *bg, *ov; int bY0=1<<20, bY1=-1, oY0=1<<20, oY1=-1; PALETTEENTRY black[256]; const PALETTEENTRY *pe; Pal *pal; int x, y, w, h, i; long hist[256]; SDL_Rect cr;
    PF_T0(pfB);   /* (RR_PROFILE: frame copy = the 8-bit frame to the background + overlay pictures, their upload) */
    if(!g_gpuOn || !g_gpuScene || !g_ren || !g_tex || !s || s->bpp!=8 || s->w!=g_gpuBgW || s->h!=g_gpuBgH) return 0;
    w=s->w; h=s->h; pal=s->pal?s->pal:(g_primary?g_primary->pal:NULL); memset(black,0,sizeof black); pe=pal?pal->e:black; if(g_cdPal) pe=g_cdPal;
    for(i=0;i<256;i++) lut[i]=0xFF000000u|((DWORD)pe[i].peRed<<16)|((DWORD)pe[i].peGreen<<8)|pe[i].peBlue;
    {   /* the two pictures' buffers: made once (were 2 x 1.2 MB malloc'ed every frame) */
        static DWORD *bgB, *ovB; static int bufN; if(bufN<w*h){ free(bgB); free(ovB); bgB=(DWORD*)malloc((size_t)w*h*4); ovB=(DWORD*)malloc((size_t)w*h*4); bufN=bgB && ovB ? w*h : 0; }
        if(!bufN) return 0; bg=bgB; ov=ovB; }
    {   /* the frame -> the background and overlay pictures, only the rows that changed since the last frame (2026-12-25: it was all 480 rows converted, compared and copied, ~0.7 ms a
           frame).  A row is compared as the game's 8-bit pixels, marker pixels alike whatever this scene's marker colour is; its colour counts are kept with it */
        static BYTE *oF, *oS; static WORD *rh; static WORD *stale; static short *mF, *mS; static int capN, capH, pw, ph, pc[4]; static DWORD pl[256]; static long tot[256]; static long totStale; static BYTE *cv; int all=0, c0=0, c1=0;
        int x0=g_gpuClip[0]<0?0:g_gpuClip[0]>w?w:g_gpuClip[0], x1=g_gpuClip[2]<x0?x0:g_gpuClip[2]>w?w:g_gpuClip[2], mk=g_gpuMarkPrev, mp=g_gpuMarkStale;
        if(capN<w*h || capH<h){ free(oF); free(oS); free(rh); free(stale); free(mF); free(mS); free(cv); cv=(BYTE*)calloc((size_t)h,1); oF=(BYTE*)malloc((size_t)w*h); oS=(BYTE*)malloc((size_t)w*h); rh=(WORD*)malloc((size_t)h*512); stale=(WORD*)malloc((size_t)h*2);
            mF=(short*)malloc((size_t)h*2); mS=(short*)malloc((size_t)h*2); capN=w*h; capH=h; pw=0; if(!oF || !oS || !rh || !stale || !mF || !mS || !cv){ capN=0; return 0; } }
        if(pw!=w || ph!=h || memcmp(pc,g_gpuClip,sizeof pc) || memcmp(pl,lut,sizeof pl) || UpFull()){ all=1; pw=w; ph=h; memcpy(pc,g_gpuClip,sizeof pc); memcpy(pl,lut,sizeof pl); memset(rh,0,(size_t)h*512); memset(stale,0,(size_t)h*2); memset(tot,0,sizeof tot); totStale=0; }
        c0=g_gpuCov[0]; c1=g_gpuCov[1];
        for(y=0;y<h;y++){ const BYTE *fr=s->bits+(size_t)y*s->pitch, *sn=g_gpuBg+(size_t)y*w; DWORD *bo=bg+(size_t)y*w, *oo=ov+(size_t)y*w; BYTE *f0=oF+(size_t)y*w, *s0=oS+(size_t)y*w; WORD *hh=rh+(size_t)y*256; int a=w, b=w, dB=all, dO=all, st=0, cov=y>=c0 && y<c1;
            if(y>=g_gpuClip[1] && y<=g_gpuClip[3]){ a=x0; b=x1; }   /* (outside the view: all of it the left run) */
            if(!all){ dB=memcmp(fr,f0,(size_t)a) || (b<w && memcmp(fr+b,f0+b,(size_t)(w-b))) || cov!=cv[y] || (!cov && b>a && !RowSame(sn+a,mp,s0+a,mS[y],b-a)); dO=b>a && !RowSame(fr+a,mk,f0+a,mF[y],b-a); if(!dB && !dO) continue; }
            for(i=0;i<256;i++) tot[i]-=hh[i]; totStale-=stale[y]; memset(hh,0,512);
            memcpy(f0,fr,(size_t)w); if(!cov && b>a) memcpy(s0+a,sn+a,(size_t)(b-a)); mF[y]=(short)mk; mS[y]=(short)mp; cv[y]=(BYTE)cov;
            for(x=0;x<a;x++){ DWORD f=fr[x]; bo[x]=lut[f]; hh[f]++; }
            for(x=a;x<b;x++){ int sb=sn[x], f=fr[x]; if(cov) bo[x]=0xFF000000u; else if(sb==mp){ bo[x]=0xFF000000u; st++; } else { bo[x]=lut[sb]; hh[sb]++; } if(f==mk) oo[x]=0; else { oo[x]=lut[f]; hh[f]++; } }
            for(x=b;x<w;x++){ DWORD f=fr[x]; bo[x]=lut[f]; hh[f]++; }
            if(a>0) memset(oo,0,(size_t)a*4); if(b<w) memset(oo+b,0,(size_t)(w-b)*4);
            for(i=0;i<256;i++) tot[i]+=hh[i]; stale[y]=(WORD)st; totStale+=st;
            if(dB){ if(y<bY0) bY0=y; bY1=y; g_cpRows[0]++; } if(dO){ if(y<oY0) oY0=y; oY1=y; g_cpRows[1]++; } }
        g_cpRows[2]++; if(all) g_cpRows[3]++;
        memcpy(hist,tot,sizeof hist); if(mp>=0) hist[mp]+=totStale; }
    { int best=255; long bn=hist[255]; for(i=254;i>=1;i--) if(hist[i]<bn){ bn=hist[i]; best=i; } g_gpuMark=best; }   /* next marker: the colour this frame used least */
    if(!g_gpuOv){ g_upNew[1]=1; g_gpuOv=SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h); if(g_gpuOv) SDL_SetTextureBlendMode(g_gpuOv,SDL_BLENDMODE_BLEND); }
    else { float tw, th; SDL_GetTextureSize(g_gpuOv,&tw,&th); if((int)tw!=w || (int)th!=h){ SDL_DestroyTexture(g_gpuOv); g_upNew[1]=1; g_gpuOv=SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h); if(g_gpuOv) SDL_SetTextureBlendMode(g_gpuOv,SDL_BLENDMODE_BLEND); } }
    if(g_gpuOv) SDL_SetTextureScaleMode(g_gpuOv,g_vid.filter?SDL_SCALEMODE_LINEAR:SDL_SCALEMODE_NEAREST);
    WxUpdate();                /* True 3D time of day / weather (weather.inc) */
    UpRows(0,g_tex,bg,w,h,bY0,bY1); SDL_SetRenderDrawColor(g_ren,0,0,0,255); SDL_RenderClear(g_ren); SDL_RenderTexture(g_ren,g_tex,NULL,&g_fullRect);
    PF_ADD(PF_BASE, pfB); { PF_T0(pfH); HsDraw(w,h); { static void WxSeaStrip(int fw,int fh); WxSeaStrip(w,h); } PF_ADD(PF_SKY, pfH); }   /* HD sky over the panorama (hdsky.inc) */
    { PF_T0(pfW); W3Draw(w,h,&g_fullRect); PF_ADD(PF_W3DRAW, pfW); }   /* the true-3D world (world3d.inc), between the background and the game's remaining polygons */
    if(g_vwHold){ W3Blood(w,h); ViewerOverlay(); return 1; }   /* (the drops too: the waterfalls' mist - user 2026-12-13 "show me better pictures of the waterfall ... within the editor true 3d mode") */   /* the Course Editor's viewer (viewer.inc): the world only - no riders, overlay, HUD, countdown - with the choice framed */
    PF_T0(pfP); W3Blood(w,h);   /* blood from hit riders (world3d.inc) */
    for(i=0;i<g_gnb;i++){ GpuBatch *b=&g_gb[i]; cr.x=b->clip[0]; cr.y=b->clip[1]; cr.w=b->clip[2]-b->clip[0]; cr.h=b->clip[3]-b->clip[1]+1;
        if(cr.w<=0 || cr.h<=0) continue; SDL_SetRenderClipRect(g_ren,&cr); WxBatchMod(b->t,1); SDL_RenderGeometry(g_ren,b->t,g_gv+b->v0,b->nv,g_gi+b->i0,b->ni); WxBatchMod(b->t,0); }
    SDL_SetRenderClipRect(g_ren,NULL);
    WxParticles(w,h);          /* rain / snow in front of the world, under the HUD */
    WxLeaves(w,h);             /* leaves falling in a redwood forest (weather.inc) */
    WxGlare(w,h);              /* the sun's glare (weather.inc) */
    if(g_gpuOv){ UpRows(1,g_gpuOv,ov,w,h,oY0,oY1); SDL_RenderTexture(g_ren,g_gpuOv,NULL,&g_fullRect); }
    HdrSnap();                 /* (HDR: the picture under the HUD - hdrout.inc) */
    PF_ADD(PF_POLYS, pfP); { PF_T0(pfU); HhDraw(s,lut); PF_ADD(PF_HUD, pfU); }   /* the HD dashboard + the HUD over it (hdhud.inc) */
    PF_T0(pfX); CdDraw(w,h);   /* the start countdown, fancy (weather.inc) */
    WxPanel(w,h);             /* the Esc pause's settings */
    GpuDrawExtras(w,h);
    PF_ADD(PF_PANELS, pfX); return 1; }   /* (bg / ov: kept for the next frame) */
