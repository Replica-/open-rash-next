/* HD sky (included by rrddraw.c after gpuscene.inc): in GPU races the original 720 x 320 sky panorama can be replaced by a high-resolution picture.
 * The game draws the panorama each frame with FrameBorderDraw (src\race\rider.c) and reports where it goes through RR_SkyInfo: frame column
 * left + s shows panorama column (s - x) mod period, panorama row v lands on frame row top + v (rows yoff .. rows - 1 are drawn).  GpuCompose calls HsDraw
 * after the background layer: the replacement is laid over exactly that area (wrapping around like the original), at the window's resolution.
 * Picture: <dir>\hd\horizons\<name of the horizon file>.png (dirs as for the menu strips, menuwide.inc), any size, stretched over period x rows
 * (so a 2.25 : 1 picture keeps its shape; the low-detail L*.BOB uses <name without L>.png when there is no L picture).  It wraps around a full turn:
 * left and right edges should match.  Video Options > Sky (video.ini hd_sky); RR_HDSKY=0/1 overrides (tests).  Moving clouds: see ClDraw below. ---- */
static volatile int g_hsX, g_hsXg, g_hsYoff, g_hsLeft, g_hsTop, g_hsRows, g_hsPeriod;   /* last RR_SkyInfo (g_hsXg: the game's column; g_hsX: the one drawn, HsSkyX) */
static char g_hsWant[MAX_PATH], g_hsWantUp[MAX_PATH], g_hsCur[MAX_PATH]; static SDL_Texture *g_hsTex; static SRWLOCK g_hsLk=SRWLOCK_INIT;   /* g_hsWantUp: the "slightly upscaled" panorama (hdtex.inc) */
__declspec(dllexport) void __stdcall RR_SkyInfo(int x, int yoff, int left, int top, int rows, int period)
{   g_hsXg=x; g_hsYoff=yoff; g_hsLeft=left; g_hsTop=top; g_hsRows=rows; g_hsPeriod=period; }
/* the panorama's column this frame (HsDraw, first).  The game scrolls it by its own heading (road_view.c HorizonPass: the bends' sideways drift), 0.5744 x the
   period a radian of turn.  True 3D turns the view by the 3D road's heading (world3d.inc W3RoadHeading): on road A the two agree to a column, but a fork's B is
   drawn on its own smoothed path (course3d.h C3_PushB / C3_SmoothB / C3_JoinEase) while the game turns by B's raw bends - the backdrop swung up to ~95 columns
   off the world and back (user, 2026-12-12 "the background picture while on the 2nd fork path B is moving too much").  So in True 3D the column is the 3D
   heading at the game's rate, its offset taken from the game's own column wherever neither the view nor the game is on B (eased, so leaving B does not jump) and held on B.
   Test switch RR_SKYGAME=1: the game's column as it is */
static void HsSkyX(void)
{   static double off; static int have, raw=-1; int P=g_hsPeriod, xg=g_hsXg; double K, hd, x, t, d;
    if(raw<0) raw=getenv("RR_SKYGAME")!=NULL;
    if(raw || !g_w3On || !g_w3HaveCam || g_vwHold || P<=0 || !g_w3c.n){ g_hsX=xg; have=0; return; }
    K=-0.57444*P; hd=W3RoadHeading((g_w3cam.viewPos-g_w3Piece0)/256.0);
    if(!(g_w3camB || g_w3cam.half) || !have){   /* (held while the game is on B too: B's drawn tail ends before the join, the view on A's frames, the game's sky still on B's bends) */ t=xg-K*hd; d=fmod(t-off,(double)P); if(d>P*0.5) d-=P; else if(d<-P*0.5) d+=P;
        if(!have || fabs(d)>P*0.25) off=t; else off+=d*0.15;   /* (a new race / view: from the game's) */
        have=1; }
    x=fmod(floor(off+K*hd+0.5),(double)P); if(x<0) x+=P;
    g_hsX=(int)x; }
/* the game's own panorama at the same column (src\race\rider.c rr_FrameBorderDraw, right after RR_SkyInfo): with no HD / upscaled picture the game's 8-bit sky
   showed, still turned by B's raw bends - up to ~240 columns off the world on Pacific Highway's second fork (user, 2026-12-13 "can you correct the panorama
   view errors please").  Worked out here once a frame; HsDraw then uses it as it is */
static volatile LONG g_hsGameX;
__declspec(dllexport) int __stdcall RR_SkyX(int x)
{   g_hsXg=x; HsSkyX(); InterlockedExchange(&g_hsGameX,1); return g_hsX; }
/* the game opened a file (rel = path without "./"): a horizon picture selects the matching HD sky, or none */
static char g_hsForce[16], g_hsLastRel[MAX_PATH];   /* a course's own horizon (HsCourse: another track's panorama - the Course Editor's course setting); the horizon file the game opened last */
static void HsNoteOpen(const char *rel)
{   char pic[MAX_PATH], cand[MAX_PATH], *p, *b, fr[MAX_PATH]; size_t n=strlen(rel); int i, k; DWORD at;
    if(n<5 || n>=sizeof pic || _stricmp(rel+n-4,".BOB") || !strstr(rel,"orizon")) return;   /* Images/Horizons/<name>.BOB */
    if(rel!=g_hsLastRel){ strncpy(g_hsLastRel,rel,MAX_PATH-1); g_hsLastRel[MAX_PATH-1]=0; }
    if(g_hsForce[0]){ const char *bb=strrchr(rel,'/'), *b2=strrchr(rel,0x5C); size_t pre; if(b2>bb) bb=b2; bb=bb?bb+1:rel; pre=(size_t)(bb-rel);   /* (the course's horizon in its place; a low-detail L<name> stays low-detail) */
        if(pre+strlen(g_hsForce)+6<sizeof fr){ memcpy(fr,rel,pre); _snprintf(fr+pre,sizeof fr-pre-1,"%s%s.BOB",(bb[0]=='L'||bb[0]=='l')?"L":"",g_hsForce); fr[sizeof fr-1]=0; rel=fr; n=strlen(rel); } }
    if(!VidHdArt()){ AcquireSRWLockExclusive(&g_hsLk); g_hsWant[0]=0; g_hsWantUp[0]=0; ReleaseSRWLockExclusive(&g_hsLk); return; }   /* the widescreen mod switched off (Restroom > Game Options): no HD sky */
    if(g_mwNDir<0) MwDirs();
    memcpy(pic,rel,n-4); pic[n-4]=0; for(p=pic;*p;p++) if(*p=='/') *p=0x5C;
    b=strrchr(pic,0x5C); b=b?b+1:pic;
    {   char up[MAX_PATH]; up[0]=0;   /* <dir>\hd\horizons\<NAME>.png (the full-size panorama; a low-detail L<NAME> uses <NAME>) */
        for(i=0;i<g_mwNDir && !up[0];i++){ const char *nm=b; char c2[MAX_PATH];
            for(k=0;k<2 && !up[0];k++){ if(k==1){ if(b[0]!='L' && b[0]!='l') break; nm=b+1; }
                _snprintf(c2,sizeof c2-1,"%s\\hd\\horizons\\%s.png",g_mwDir[i],nm); c2[sizeof c2-1]=0; at=GetFileAttributesA(c2); if(at!=INVALID_FILE_ATTRIBUTES && !(at&FILE_ATTRIBUTE_DIRECTORY)) strcpy(up,c2); } }
        AcquireSRWLockExclusive(&g_hsLk); strcpy(g_hsWantUp,up); ReleaseSRWLockExclusive(&g_hsLk); }
    for(k=0;k<2;k++){   /* 0: the name itself, 1: a low-detail L<name> falls back to <name> */
        if(k==1){ if(b[0]!='L' && b[0]!='l') break; memmove(b,b+1,strlen(b)); }
        for(i=0;i<g_mwNDir;i++){ if(_snprintf(cand,sizeof cand-1,"%s%c%s.png",g_mwDir[i],0x5C,pic)<0) continue; cand[sizeof cand-1]=0;
            at=GetFileAttributesA(cand); if(at!=INVALID_FILE_ATTRIBUTES && !(at&FILE_ATTRIBUTE_DIRECTORY)){ AcquireSRWLockExclusive(&g_hsLk); strcpy(g_hsWant,cand); ReleaseSRWLockExclusive(&g_hsLk); return; } } }
    AcquireSRWLockExclusive(&g_hsLk); g_hsWant[0]=0; ReleaseSRWLockExclusive(&g_hsLk); }   /* this track has no HD sky */
static void HsCourse(int t)   /* the course's horizon (RrxAssets.opt[3], the Course Editor's: a track's, 1..5 - user, 2026-11-26 "mountain territory and snow peaks": The City's course with Sierra's peaks); 0 = its own */
{   static const char *const nm[6]={ "", "CITY", "SIERRA", "PENIN", "NAPA", "PCH" }; char was[16]; strcpy(was,g_hsForce);
    strcpy(g_hsForce,t>=1 && t<=5 ? nm[t] : ""); if(strcmp(was,g_hsForce) && g_hsLastRel[0]){ char r[MAX_PATH]; strcpy(r,g_hsLastRel); HsNoteOpen(r); } }
static int HsOn(void){ static int env=-2; if(env==-2){ const char *e=getenv("RR_HDSKY"); env=(e && *e)?(*e!='0'):-1; } return env>=0?env:1; }   /* the HD picture where there is one (always; RR_HDSKY=0 = off, tests) */
/* ---- moving clouds (Video Options > Clouds, video.ini clouds; RR_CLOUDS=0/1 overrides).  Shim side only: soft cloud pictures made from noise at start-up
 * (no game artwork), drifting slowly in panorama coordinates, so they turn with the view like the sky; time = the race frame (the same picture for the same frame).
 * With an HD sky they pass behind the skyline: the picture is drawn again on top with its sky pixels transparent (g_hsFore). ---- */
#define CL_NTEX 5
#define CL_N 11
static SDL_Texture *g_clTex[CL_NTEX], *g_hsFore, *g_hsFore2, *g_hsFore2G, *g_hsFore2W; static SDL_Texture *g_hsNight[2];   /* g_hsNight: <picture>_lights.png / _beacons.png, the skyline at night (lit windows, roof lights; analysis	ools	ty_skyline.ps1) */
 static int g_clInit;   /* g_hsFore2G / W: its grey copy and its silhouette in white (True 3D: desaturated, hazed like the world - weather.inc WxForeLayers) */
   /* g_hsFore2: the same down to 92 % of the picture (True 3D time of day / weather: their sky covers all the sky; weather.inc) */
static int ClOn(void){ static int env=-2; if(env==-2){ const char *e=getenv("RR_CLOUDS"); env=(e && *e)?(*e!='0'):-1; } return env>=0?env:VidHdArt(); }   /* (always with the widescreen art folder) */
static float ClHash(int x,int y,int k){ unsigned h=(unsigned)x*374761393u+(unsigned)y*668265263u+(unsigned)k*2246822519u; h=(h^(h>>13))*1274126177u; return (float)((h^(h>>16))&0xffff)/65535.0f; }
static float ClNoise(float x,float y,int k)   /* value noise */
{   int xi=(int)floorf(x), yi=(int)floorf(y); float fx=x-xi, fy=y-yi, a, b, c, d, t, u;
    fx=fx*fx*(3-2*fx); fy=fy*fy*(3-2*fy);
    a=ClHash(xi,yi,k); b=ClHash(xi+1,yi,k); c=ClHash(xi,yi+1,k); d=ClHash(xi+1,yi+1,k);
    t=a+(b-a)*fx; u=c+(d-c)*fx; return t+(u-t)*fy; }
static void ClMake(void)
{   int k, x, y, o, W=256, H=104; DWORD *px=(DWORD*)malloc((size_t)W*H*4); g_clInit=1; if(!px) return;
    for(k=0;k<CL_NTEX;k++){
        for(y=0;y<H;y++) for(x=0;x<W;x++){ float n=0, amp=0.5f, f=1.0f/32, ex, ey, fall, a, sh; int R, G, B;
            for(o=0;o<5;o++){ n+=amp*ClNoise(x*f,y*f,k*7+o); amp*=0.5f; f*=2; }
            ex=(x-W*0.5f)/(W*0.42f); ey=(y-H*0.62f)/(H*0.42f); fall=1.0f-(ex*ex+ey*ey); if(y>H*0.62f) fall-=(y-H*0.62f)/(H*0.3f);   /* flatter base */
            ex=(x<W-1-x ? x : W-1-x)/(W*0.16f); ex=ex<1 ? 1-ex*ex*(3-2*ex) : 0;   /* towards the texture's sides (bright noise reached them: straight cut-off edges) */
            a=(n*1.25f-0.42f+fall*0.55f-ex*0.9f)*2.2f; if(a<0) a=0; if(a>1) a=1; a=a*a*(3-2*a);   /* ... the edge then follows the noise */
            sh=0.80f+0.20f*(1.0f-(float)y/H)+0.10f*(n-0.5f); if(sh>1) sh=1;   /* lit top, bluish-grey underside */
            R=(int)(sh*255); G=(int)(sh*252); B=(int)(sh*240+15); if(B>255) B=255;
            px[y*W+x]=((DWORD)(a*235)<<24)|((DWORD)R<<16)|((DWORD)G<<8)|(DWORD)B; }
        g_clTex[k]=SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,W,H);
        if(g_clTex[k]){ SDL_UpdateTexture(g_clTex[k],NULL,px,W*4); SDL_SetTextureBlendMode(g_clTex[k],SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(g_clTex[k],SDL_SCALEMODE_LINEAR); } }
    free(px); }
/* the HD picture again, with its sky pixels transparent (drawn over the clouds).  Per column, from the top: sky blue (bright, blue) and painted
 * cloud (bright, grey / white) go on until the first other pixel (hill, building, rock); the sky ends after the last sky-blue pixel of that run.
 * So painted clouds are sky (the moving clouds were cut off behind them), a snowy peak is not (rock follows it before any blue), and nothing below
 * the skyline is (the City's bay).  Upper 55 % only. */
static float ClSkyBlue(DWORD p)
{   int R=(p>>16)&255, G=(p>>8)&255, B=p&255; float s1=(B-R-30)/20.0f, s2=(B-200)/25.0f, s3=(B-G-20)/15.0f;   /* skies have B >= 250; a hazy blue hill ~210 */
    if(s1<0) s1=0; if(s1>1) s1=1; if(s2<0) s2=0; if(s2>1) s2=1; if(s3<0) s3=0; if(s3>1) s3=1; return s1*s2*s3; }
static int ClPaleSky(DWORD p)   /* the very light blue just above the horizon (haze; a fitted sky gradient), too pale for ClSkyBlue; not snow */
{   int R=(p>>16)&255, G=(p>>8)&255, B=p&255; return B>=235 && B-R>=35 && B-G>=15; }
static int ClHaze(DWORD p)   /* near-white, still blue: the haze at the horizon (ClMakeFore: only as a smooth continuation of the sky above it) */
{   int R=(p>>16)&255, G=(p>>8)&255, B=p&255; return B>=238 && B-R>=18 && B-G>=12; }
static int ClNear(DWORD a,DWORD b,int d)   /* every channel within d */
{   int i; for(i=0;i<24;i+=8){ int k=(int)((a>>i)&255)-(int)((b>>i)&255); if(k>d || k<-d) return 0; } return 1; }
static int ClCloudy(DWORD p)
{   int R=(p>>16)&255, G=(p>>8)&255, B=p&255, lo=R<G?R:G, hi=R>G?R:G; if(B<lo) lo=B; if(B>hi) hi=B; return lo>=165 && hi-lo<=60 && B>=R-8; }
static void ClMakeFore(SDL_Surface *sf,float deep,SDL_Texture **out,SDL_Texture **outGrey,SDL_Texture **outWhite)   /* (outGrey / outWhite: NULL = not wanted) */
{   SDL_Surface *c=SDL_ConvertSurface(sf,SDL_PIXELFORMAT_ARGB8888); int x, y, ymax, last, *col, i, j, m[9];
    if(*out){ SDL_DestroyTexture(*out); *out=NULL; } if(!c) return;
    ymax=(int)(c->h*deep); col=(int*)malloc(sizeof(int)*c->w); if(!col){ SDL_DestroySurface(c); return; }
    for(x=0;x<c->w;x++){
        int hz=-1; DWORD prev=0; for(last=-1,y=0;y<ymax;y++){ DWORD p=*(DWORD*)((BYTE*)c->pixels+(size_t)y*c->pitch+x*4); int R=(p>>16)&255, sky;
            /* a sea horizon (PCH: the painted sea is sky blue too): low down, below pale haze (hz: its red), a much darker, bluer colour within a few
               pixels - the sky ends there, the sea stays */
            if(y>c->h*0.3f && hz>=0 && hz-R>45 && (int)(p&255)-R>40) break;
            sky=ClSkyBlue(p)>=0.5f || ClPaleSky(p);
            /* the near-white haze just above the hills (PCH: 216,226,250 .. 224,231,251 - too pale for ClPaleSky) is sky too while it carries on
               smoothly from the sky above it (at most 6 a channel a row: a pale blue City tower's top is a jump).  It stayed in the picture: pale bars
               over the True 3D sunset (user, 2026-11-15: "you can see the squares on where the skyline graphic meets with the dynamic sky") */
            if(!sky && ClHaze(p) && last==y-1 && y>0 && ClNear(p,prev,6)) sky=1;
            if((ClPaleSky(p) || sky) && R>=200) hz=R;
            if(sky){ last=y; prev=p; } else if(!ClCloudy(p)) break; }
        col[x]=last; }
    for(x=0;x<c->w;x++){   /* a lone column far off its neighbours (one odd pixel high in the sky, pale pixels down a hill) made a 1-pixel slit or bar: within 4 rows of the median of 9 */
        for(i=0;i<9;i++) m[i]=col[(x+i-4+c->w)%c->w];
        for(i=1;i<9;i++) for(j=i;j>0 && m[j-1]>m[j];j--){ int t=m[j]; m[j]=m[j-1]; m[j-1]=t; }
        last=col[x]; if(last>m[4]+4) last=m[4]+4; if(last<m[4]-4) last=m[4]-4;
        for(y=0;y<c->h;y++){ DWORD *q=(DWORD*)((BYTE*)c->pixels+(size_t)y*c->pitch+x*4); float sk=y<last ? 1.0f : (y<=last+2 && y<ymax ? ClSkyBlue(*q) : 0.0f);   /* soft edge from the colour */
            *q=(*q&0x00FFFFFFu)|((DWORD)((1.0f-sk)*255)<<24); } }
    free(col);
    *out=SDL_CreateTextureFromSurface(g_ren,c); if(*out) SDL_SetTextureBlendMode(*out,SDL_BLENDMODE_BLEND);
    for(i=0;i<2;i++){ SDL_Texture **o=i?outWhite:outGrey; if(!o) continue; if(*o){ SDL_DestroyTexture(*o); *o=NULL; }
        for(y=0;y<c->h;y++) for(x=0;x<c->w;x++){ DWORD *q=(DWORD*)((BYTE*)c->pixels+(size_t)y*c->pitch+x*4), p=*q; DWORD l=i?255u:(DWORD)(((p>>16)&255)*0.299f+((p>>8)&255)*0.587f+(p&255)*0.114f);
            *q=(p&0xFF000000u)|(l<<16)|(l<<8)|l; }
        *o=SDL_CreateTextureFromSurface(g_ren,c); if(*o) SDL_SetTextureBlendMode(*o,SDL_BLENDMODE_BLEND); }
    SDL_DestroySurface(c); }
/* columns u .. u+len of t (panorama units) at frame column dx: frame rows ya..yb show panorama rows pa..pb */
static void HsPiece(SDL_Texture *t,float tw,float th,int P,int R,int u,int len,float dx,float ya,float yb,float pa,float pb)
{   SDL_FRect src, dst; if(yb<=ya) return;
    src.x=u*tw/P; src.w=len*tw/P; src.y=pa*th/R; src.h=(pb-pa)*th/R;
    dst.x=dx; dst.w=(float)len; dst.y=ya; dst.h=yb-ya;
    SDL_RenderTexture(g_ren,t,&src,&dst); }
/* t stretched over the panorama like the sky (period P, R rows), frame rows y0..y1.  Sprites = Slightly upscaled: the skyline lower (8 % of R,
 * about a fifth more sky above it; much more sinks the hills behind the course's own) - the picture moved down by sh (its bottom sh rows not shown),
 * its top sh / 2 rows (plain sky) stretched over the top 1.5 sh */
#define HS_LOWER 0.08f
static float HsStretch(void);   /* weather.inc: the skyline taller up a mountain course */
static void HsWrap(SDL_Texture *t,int P,int R,int y0,int y1)
{   float tw, th, sh=HdTexOn()?HS_LOWER*R:0.0f, ym=g_hsTop+1.5f*sh, a, b, st=HsStretch(); int s=g_gpuClip[0]-g_hsLeft, end=g_gpuClip[2]-g_hsLeft; SDL_GetTextureSize(t,&tw,&th); SDL_SetTextureScaleMode(t,SDL_SCALEMODE_LINEAR);
    while(s<end){ int u=(s-g_hsX)%P, len; float dx; if(u<0) u+=P; len=P-u; if(len>end-s) len=end-s;   /* one unwrapped piece of the panorama */
        dx=(float)(g_hsLeft+s);
        if(st>1.001f){ float foot=(float)(g_hsTop+R), ys=foot-R*st;   /* (stretched up from its foot: the top row's sky above it, then the picture st times as tall) */
            a=(float)y0; b=ys<y1?ys:(float)y1; HsPiece(t,tw,th,P,R,u,len,dx,a,b,0.0f,1.0f);
            a=ys>y0?ys:(float)y0; b=(float)y1; HsPiece(t,tw,th,P,R,u,len,dx,a,b,R-(foot-a)/st,R-(foot-b)/st);
            s+=len; continue; }
        a=(float)y0; b=ym<y1?ym:(float)y1; HsPiece(t,tw,th,P,R,u,len,dx,a,b,(a-g_hsTop)/3.0f,(b-g_hsTop)/3.0f);   /* the stretched sky (none when sh = 0) */
        a=ym>y0?ym:(float)y0; b=(float)y1; HsPiece(t,tw,th,P,R,u,len,dx,a,b,a-g_hsTop-sh,b-g_hsTop-sh);
        s+=len; } }
/* the clouds: panorama column u is frame column left + u + x (mod P); 2.25 : 1 panorama, so a cloud w columns wide is w * 0.4 rows high in panorama units */
static int WxCloudMul(void);   /* weather.inc */
static float g_clPinX=-1e9f, g_clPinY;   /* (test switch RR_SUNCLOUDPIN=1: a cloud held over the sun - weather.inc WxSky sets where) */
static void ClDraw(int P,int R,int hd)
{   int i, k, nc=CL_N*WxCloudMul(); float t=g_w3On?(float)WxSeconds():(float)g_raceN/30.0f;   /* seconds of race time (True 3D: its own clock, weather.inc); WxCloudMul: more of them in rain / snow (weather.inc) */
    if(!g_clInit) ClMake();
    for(i=0;i<nc;i++){ SDL_Texture *tx=g_clTex[i%CL_NTEX]; float u0=ClHash(i,1,99)*P, sp=(1.5f+ClHash(i,2,99)*3.0f)*1.2f, w=P*(0.10f+0.12f*ClHash(i,3,99))*(i>=CL_N?1.5f:1.0f), v, u; SDL_FRect d;
        if(!tx) continue;
        v=(hd?0.03f:0.02f)+ClHash(i,4,99)*(hd?0.30f:0.20f);
        u=fmodf(u0+t*sp,(float)P);
        for(k=-1;k<=2;k++){ d.x=g_hsLeft+u+g_hsX+(float)k*P; d.w=w; d.y=g_hsTop+v*R; d.h=w*0.40f*R/((float)P/2.25f);
            if(d.x+d.w<g_gpuClip[0] || d.x>g_gpuClip[2]) continue; SDL_RenderTexture(g_ren,tx,NULL,&d); } }
    if(g_clPinX>-1e8f && g_clTex[0]){ SDL_FRect d; d.w=P*0.16f; d.h=d.w*0.40f*R/((float)P/2.25f); d.x=g_clPinX-d.w*0.5f; d.y=g_clPinY-d.h*0.5f; SDL_RenderTexture(g_ren,g_clTex[0],NULL,&d); } }
/* how much of frame point (X, Y) a moving cloud covers, 0 .. 1 (the clouds as ClDraw places them, each a soft ellipse in its box): the sun's glare behind one
   (weather.inc WxGlare; user 2026-12-31 "make sure it doesnt render in front of clouds ... it should light up the cloud instead") */
static float ClCover(float X,float Y)
{   int P=g_hsPeriod, R=g_hsRows, hd=g_hsTex!=NULL, i, k, nc=CL_N*WxCloudMul(); float t=g_w3On?(float)WxSeconds():(float)g_raceN/30.0f, best=0;
    if(!ClOn() || P<=0 || R<=0) return 0;
    for(i=0;i<nc;i++){ float u0=ClHash(i,1,99)*P, sp=(1.5f+ClHash(i,2,99)*3.0f)*1.2f, w=P*(0.10f+0.12f*ClHash(i,3,99))*(i>=CL_N?1.5f:1.0f), v, u, hh;
        if(!g_clTex[i%CL_NTEX]) continue;
        v=(hd?0.03f:0.02f)+ClHash(i,4,99)*(hd?0.30f:0.20f); u=fmodf(u0+t*sp,(float)P); hh=w*0.40f*R/((float)P/2.25f);
        for(k=-1;k<=2;k++){ float nx=(X-(g_hsLeft+u+g_hsX+(float)k*P+w*0.5f))/(w*0.5f), ny=(Y-(g_hsTop+v*R+hh*0.5f))/(hh*0.5f), r=sqrtf(nx*nx+ny*ny), c;
            if(r>=1.15f) continue; c=r<0.6f?1:1-(r-0.6f)/0.55f; if(c>best) best=c; } }
    if(g_clPinX>-1e8f){ float w=P*0.16f, hh=w*0.40f*R/((float)P/2.25f), nx=(X-g_clPinX)/(w*0.5f), ny=(Y-g_clPinY)/(hh*0.5f), r=sqrtf(nx*nx+ny*ny); if(r<1.15f){ float c=r<0.6f?1:1-(r-0.6f)/0.55f; if(c>best) best=c; } }
    return best; }
/* True 3D time of day / weather (weather.inc, included after this file) */
static void WxBolt(int P,int R,int y0,int y1); static int WxSkyOn(void); static void WxSky(int P,int R,int y0,int y1,int fore,const SDL_Rect *cr); static void WxCloudMod(int on); static void WxForeMod(SDL_Texture *t,int on); static int WxForeLayer(SDL_Texture *t,int haze); static int WxNightLayer(SDL_Texture *t,int beacon);
/* after the background layer of a GPU race (frame coordinates = logical coordinates): the HD sky over the panorama's area, inside the viewport, and the moving clouds */
/* the rows of the view the HD sky will cover whole, opaque, over the game's own panorama (2026-12-25: GpuCompose needs not make or send those); a row less at each end, for the smooth scaling */
static int HsCover(int *c0, int *c1)
{   int y0, y1, same; if(!g_hsTex || g_hsPeriod<=0 || g_hsRows<=0 || UpFull()) return 0;
    AcquireSRWLockShared(&g_hsLk); same=!strcmp((HsOn() && g_hsWant[0]) ? g_hsWant : (HdTexOn() ? g_hsWantUp : ""),g_hsCur); ReleaseSRWLockShared(&g_hsLk); if(!same) return 0;
    y0=g_hsTop+g_hsYoff; y1=g_hsTop+g_hsRows; if(y0<g_gpuClip[1]) y0=g_gpuClip[1]; if(y1>g_gpuClip[3]+1) y1=g_gpuClip[3]+1;
    *c0=y0+1; *c1=y1-1; return *c1>*c0; }
static void HsDraw(int fw, int fh)
{   char want[MAX_PATH]; int P=g_hsPeriod, R=g_hsRows, y0, y1, hd, dn=WxSkyOn(); SDL_Rect cr; int k; (void)fw; (void)fh;
    if(!g_hsGameX) HsSkyX();   /* (the game asked already: RR_SkyX) */
    AcquireSRWLockShared(&g_hsLk); strcpy(want,(HsOn() && g_hsWant[0]) ? g_hsWant : (HdTexOn() ? g_hsWantUp : "")); ReleaseSRWLockShared(&g_hsLk);   /* HD picture first, else the upscaled panorama */
    if(strcmp(want,g_hsCur)){ SDL_Surface *sf; if(g_hsTex){ SDL_DestroyTexture(g_hsTex); g_hsTex=NULL; } if(g_hsFore){ SDL_DestroyTexture(g_hsFore); g_hsFore=NULL; } if(g_hsFore2){ SDL_DestroyTexture(g_hsFore2); g_hsFore2=NULL; } if(g_hsFore2G){ SDL_DestroyTexture(g_hsFore2G); g_hsFore2G=NULL; } if(g_hsFore2W){ SDL_DestroyTexture(g_hsFore2W); g_hsFore2W=NULL; } for(k=0;k<2;k++) if(g_hsNight[k]){ SDL_DestroyTexture(g_hsNight[k]); g_hsNight[k]=NULL; } strcpy(g_hsCur,want);
        if(want[0]){ sf=SDL_LoadPNG(want); if(sf){ g_hsTex=SDL_CreateTextureFromSurface(g_ren,sf); ClMakeFore(sf,0.55f,&g_hsFore,NULL,NULL); ClMakeFore(sf,0.92f,&g_hsFore2,&g_hsFore2G,&g_hsFore2W); SDL_DestroySurface(sf); if(g_hsTex){ SDL_SetTextureBlendMode(g_hsTex,SDL_BLENDMODE_NONE); LOG("HD sky: %s",want); } } else LOG("HD sky: %s: %s",want,SDL_GetError()); }
        if(want[0] && g_hsTex){ size_t n=strlen(want); for(k=0;k<2 && n>4 && n<MAX_PATH-16;k++){ char nm[MAX_PATH]; SDL_Surface *ns; memcpy(nm,want,n-4); strcpy(nm+n-4,k?"_beacons.png":"_lights.png");   /* its night layers, if the picture has them */
            if(GetFileAttributesA(nm)!=INVALID_FILE_ATTRIBUTES && (ns=SDL_LoadPNG(nm))!=NULL){ g_hsNight[k]=SDL_CreateTextureFromSurface(g_ren,ns); SDL_DestroySurface(ns); if(g_hsNight[k]){ SDL_SetTextureBlendMode(g_hsNight[k],SDL_BLENDMODE_ADD); LOG("HD sky night layer: %s",nm); } } } } }
    hd=g_hsTex!=NULL;
    if((!hd && !ClOn() && !dn) || P<=0 || R<=0) return;
    y0=g_hsTop+g_hsYoff; y1=g_hsTop+R; if(y0<g_gpuClip[1]) y0=g_gpuClip[1]; if(y1>g_gpuClip[3]+1) y1=g_gpuClip[3]+1; if(y1<=y0) return;
    cr.x=g_gpuClip[0]; cr.y=y0; cr.w=g_gpuClip[2]-g_gpuClip[0]; cr.h=y1-y0; SDL_SetRenderClipRect(g_ren,&cr);
    if(hd) HsWrap(g_hsTex,P,R,y0,y1);
    if(dn) WxSky(P,R,y0,y1,hd && g_hsFore2,&cr);   /* tinted, the sky graded, stars / sun / moon - behind the clouds and the skyline */
    if(ClOn()){ if(!g_clInit) ClMake();   /* (made before they are tinted: the first frame of a night race had white clouds - 2026-12-29) */
        WxCloudMod(1); ClDraw(P,R,hd); WxCloudMod(0); }
    WxBolt(P,R,y0,y1);   /* a lightning bolt (rain) */
    { SDL_Texture *fo=dn?g_hsFore2:g_hsFore; if(hd && fo && (ClOn() || dn)){ WxForeMod(fo,1); HsWrap(fo,P,R,y0,y1); WxForeMod(fo,0);
        if(dn){ int k; for(k=0;k<2;k++){ SDL_Texture *t=k?g_hsFore2W:g_hsFore2G; if(t && WxForeLayer(t,k)) HsWrap(t,P,R,y0,y1); } } } }   /* (True 3D: the colours washed out as the world's, then the haze / fog over it) */
    if(dn && hd){ for(k=0;k<2;k++) if(g_hsNight[k] && WxNightLayer(g_hsNight[k],k)) HsWrap(g_hsNight[k],P,R,y0,y1); }   /* True 3D at night: the lit windows, the blinking roof lights (added) */
    SDL_SetRenderClipRect(g_ren,NULL); }
