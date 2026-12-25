/* HD race dashboard (GPU races, with the widescreen art folder): the cockpit picture the game blits under the race view (Images\Bikes\<class>\<k|m>HiDash.BOB,
 * 640 x 119..121) is drawn from  <dir>\hd\hud\<CLASS>\<NAME>.png  instead (any size, stretched over the dashboard's place; made by analysis\hud_hd: AI-redrawn
 * at 4x, the gauge lettering drawn fresh).  Where the dashboard is: its BltFast from the panel surface (rr_IntroStripBlit) and, on a wide frame, RR_HudEnd's
 * shrink to its share of the width.  What the HUD draws over it (needles, bars, figures) stays on top: every dashboard pixel of the frame that is not the
 * dashboard's own colour there is drawn again over the HD picture.  The game and its frame are unchanged.  RR_HDHUD=0: off (comparisons). ---- */
static char g_hhWant[MAX_PATH], g_hhCur[MAX_PATH]; static BYTE *g_hhIdx, *g_hhIdxWant; static int g_hhH, g_hhHWant; static SRWLOCK g_hhLk=SRWLOCK_INIT;
static SDL_Texture *g_hhTex, *g_hhOv; static int g_hhOvW, g_hhOvH;
static RECT g_hhDst; static int g_hhSeen;   /* where the dashboard went in this frame (frame pixels); set by the blit, cleared at the scene's start */
static int HhOn(void){ static int env=-2; if(env==-2){ const char *e=getenv("RR_HDHUD"); env=(e && *e)?(*e!='0'):-1; } return env>=0?env:VidHdArt(); }
/* the game opened a file for reading: a dashboard -> its HD picture and its own pixels (to tell the HUD's from the dashboard's) */
static void HhNoteOpen(const char *rel)
{   char cls[64], nm[64], cand[MAX_PATH]; const char *b, *c; size_t n=strlen(rel); int i; DWORD at, got; HANDLE h; BYTE *px=NULL; int rows=0;
    if(n<12 || _stricmp(rel+n-10,"HiDash.BOB")) return;
    b=rel+n; while(b>rel && b[-1]!='/' && b[-1]!=0x5C) b--;                  /* <name>.BOB */
    c=b-1; if(c<=rel) return; while(c>rel && c[-1]!='/' && c[-1]!=0x5C) c--;   /* <class>\ */
    if(b-1-c<=0 || b-1-c>=(int)sizeof cls || strlen(b)-4>=sizeof nm) return;
    memcpy(cls,c,b-1-c); cls[b-1-c]=0; memcpy(nm,b,strlen(b)-4); nm[strlen(b)-4]=0; _strupr(cls); _strupr(nm);
    cand[0]=0;
    if(HhOn()){ if(g_mwNDir<0) MwDirs();
        for(i=0;i<g_mwNDir;i++){ char p[MAX_PATH]; _snprintf(p,sizeof p-1,"%s\\hd\\hud\\%s\\%s.png",g_mwDir[i],cls,nm); p[sizeof p-1]=0;
            at=GetFileAttributesA(p); if(at!=INVALID_FILE_ATTRIBUTES && !(at&FILE_ATTRIBUTE_DIRECTORY)){ strcpy(cand,p); break; } } }
    if(cand[0] && (h=g_realCreateFileA(rel,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL))!=INVALID_HANDLE_VALUE){   /* (the game's own file, not a mod's) */
        DWORD sz=GetFileSize(h,NULL); rows=(int)(sz/640);
        if(rows>0 && rows<=256 && (px=(BYTE*)malloc((size_t)rows*640))!=NULL && !(ReadFile(h,px,rows*640,&got,NULL) && got==(DWORD)rows*640)){ free(px); px=NULL; }
        CloseHandle(h); }
    AcquireSRWLockExclusive(&g_hhLk); free(g_hhIdxWant); g_hhIdxWant=px; g_hhHWant=px?rows:0; strcpy(g_hhWant,px?cand:""); ReleaseSRWLockExclusive(&g_hhLk); }
static RECT g_hhDst0; static float g_hhNd[2][4], g_hhNdShow[2][4], g_hhNdSc; static int g_hhNdOk[2], g_hhNdHas[2];   /* the dashboard's place as blitted (before a shrink); the needles as the game drew them (frame pixels) */
/* the rider named on the dash: his gang's symbol after the name, the player's standing with the gang beside it (user, 2026-12-20 note "put the symbol of the gang next to the
   player name please and the reputation with that gang Friendly or Hostile") - src\ui\hud.c gives the name's place (frame pixels, before the wide frame's shrink of the dash),
   the gang's leader (1..8: data\mod\shop\gang_<n>.png) and the reputation (-100..100; 0x7fff = not shown) each frame it draws the name */
static struct { int on, l, t, r, b, gang, rep; } g_hhRiv;
static struct { int on, pad, top, h, x0, y0, w2, h2; } g_hhStrip;   /* the wide frame's HUD strip shrink (rrddraw.c RR_HudEnd): frame pixels of the HUD as drawn -> as shown */
__declspec(dllexport) void __stdcall RR_HudRival(int l, int t, int r, int b, int gang, int rep)
{ const char *e=getenv("RR_HUDREPTEST");   /* (test switch RR_HUDREPTEST=<rep>: every named rider in gang 1 with that standing - pictures of the label outside a Big Game) */
  if(e){ if(gang<1||gang>8) gang=1; rep=atoi(e); }
  g_hhRiv.l=l; g_hhRiv.t=t; g_hhRiv.r=r; g_hhRiv.b=b; g_hhRiv.gang=gang; g_hhRiv.rep=rep; g_hhRiv.on=gang>=1 && gang<=8;
}
static void HhLight(float *mul, float *night);   /* weather.inc: the light on the dash */
/* the HUD's lettering, drawn here instead of the game's 640 x 480 GDI text (user, 2026-12-20: "replace the fonts on the hud ... to make them nicer"): src\ui\hud.c hands each
   text (its place in the HUD's own pixels, GDI format flags, colour) over; drawn sharp at the frame's size in Barlow Condensed (data\fonts) over the dash, lit by its own
   light (HhLight).  Only with the HD HUD on - otherwise RR_HudText says 0 and the game draws its own */
typedef struct HhTxt { char s[48]; int l, t, r, b; unsigned fmt, col; int tag, hi; } HhTxt;
static HhTxt g_hhTx[12]; static int g_hhTxN;
static struct { int on; float r, cy, h; SDL_Color c0; } g_hhNameEnd;   /* where the rider's name ended as drawn (frame pixels): the gang symbol follows it; h = its font size, c0 = the colour it would have without the standing */
__declspec(dllexport) int __stdcall RR_HudText(const char *s, int l, int t, int r, int b, unsigned fmt, unsigned col, int tag, int hires)
{   HhTxt *q; if(!g_gpuOn || !s || g_hhTxN>=12 || !HhOn() || getenv("RR_HUDFONT0")) return 0; if(!*s) return 1;   /* (nothing to write: no GDI either) */
   
    q=&g_hhTx[g_hhTxN++]; lstrcpynA(q->s,s,sizeof q->s); q->l=l; q->t=t; q->r=r; q->b=b; q->fmt=fmt; q->col=col; q->tag=tag; q->hi=hires; return 1; }
/* the HUD's pixels (a 640-column strip, its DC) -> frame pixels as the wide frame's shrink put them: x' = ox + x * sx, y' = oy + y * sy */
static void HhHudMap(float *sx, float *ox, float *sy, float *oy)
{   *sx=1; *ox=0; *sy=1; *oy=0;
    if(g_hhStrip.on && g_hhStrip.h>0){ *sx=g_hhStrip.w2/640.0f; *ox=(float)g_hhStrip.x0; *sy=(float)g_hhStrip.h2/g_hhStrip.h; *oy=g_hhStrip.y0-g_hhStrip.top**sy; } }   /* (x: the HUD's own 640 columns - its DC starts at the strip) */
static void HhTextDraw(void)   /* GpuDrawExtras (frame pixels) */
{   float sx, ox, sy, oy, mul[3], night; int i; g_hhNameEnd.on=0;
    if(!g_hhTxN) return;
    HhHudMap(&sx,&ox,&sy,&oy); HhLight(mul,&night);
    for(i=0;i<g_hhTxN;i++){ const HhTxt *q=&g_hhTx[i]; int px=(int)((q->hi?28:15)*(q->tag==2?0.8f:1)*sy+0.5f), tw, th, al=(q->fmt&DT_CENTER)?1:(q->fmt&DT_RIGHT)?2:0; float x, y, w, cell=(float)(q->hi?32:18);   /* (a size smaller: user 2026-12-21 "reduce the font size on the hud a bit") */
        SDL_Color c, c0; float k; unsigned col=q->col;
        c0.r=(Uint8)(col&255); c0.g=(Uint8)(col>>8&255); c0.b=(Uint8)(col>>16&255); c0.a=255;
        if(q->tag==1 && g_hhRiv.on && g_hhRiv.rep!=0x7fff){ int rp=g_hhRiv.rep; col=rp<0?0x3746ffu:rp>0?0x64eb5au:0xd7cdcdu; }   /* (the rider's name in his standing with the player: red / green / grey - user 2026-12-21; the colour is 0xBBGGRR) */
        c.r=(Uint8)(col&255); c.g=(Uint8)(col>>8&255); c.b=(Uint8)(col>>16&255); c.a=255;
        k=night; c.r=(Uint8)(c.r*(mul[0]+(1-mul[0])*k)); c.g=(Uint8)(c.g*(mul[1]+(1-mul[1])*k)); c.b=(Uint8)(c.b*(mul[2]+(1-mul[2])*k));   /* (by day the light's colour, at night self-lit) */
        c0.r=(Uint8)(c0.r*(mul[0]+(1-mul[0])*k)); c0.g=(Uint8)(c0.g*(mul[1]+(1-mul[1])*k)); c0.b=(Uint8)(c0.b*(mul[2]+(1-mul[2])*k));
        if(!HudTextTex(q->s,px,RR_FONT_BAHN_SEMI,&tw,&th)) continue;
        x=al==1?(q->l+q->r)*0.5f:al==2?(float)q->r:(float)q->l; x=x*sx+ox;
        y=(q->t+cell*0.5f)*sy+oy-th*0.5f;
        if(night>0.05f){ SDL_Color g=c; g.a=(Uint8)(70*night); { float d; for(d=-1.5f;d<=1.5f;d+=3) { HudText(x+d*sy,y,q->s,px,RR_FONT_BAHN_SEMI,g,al); HudText(x,y+d*sy,q->s,px,RR_FONT_BAHN_SEMI,g,al); } } }   /* (a soft glow) */
        w=HudText(x,y,q->s,px,RR_FONT_BAHN_SEMI,c,al);
        if(q->tag==1){ g_hhNameEnd.on=1; g_hhNameEnd.r=(al==1?x+w/2:al==2?x:x+w)-2; g_hhNameEnd.cy=y+th*0.5f; g_hhNameEnd.h=(float)px; g_hhNameEnd.c0=c0; } } }
static void HhRivalDraw(void)   /* GpuDrawExtras (frame pixels) */
{   float sx, ox, sy, oy, x, y, hgt, sz, f, mul[3], night; int gw, gh; char k[16]; SDL_Texture *t; SDL_FRect r;
    if(!g_hhRiv.on) return;
    HhHudMap(&sx,&ox,&sy,&oy); HhLight(mul,&night);
    x=g_hhRiv.r*sx+ox; y=(g_hhRiv.t+g_hhRiv.b)*0.5f*sy+oy; hgt=(g_hhRiv.b-g_hhRiv.t)*sy; if(hgt<6) hgt=6;
    hgt*=0.62f;   /* (the font's cell -> its letters' height) */
    if(g_hhNameEnd.on){ x=g_hhNameEnd.r; y=g_hhNameEnd.cy; hgt=g_hhNameEnd.h*0.7f; }   /* (our own lettering: it ends where it ends) */
    _snprintf(k,sizeof k,"gang_%d",g_hhRiv.gang); k[sizeof k-1]=0;
    sz=hgt*1.9f; x+=hgt*0.4f;
    if((t=HudPic(k,&gw,&gh))!=NULL && gw>0 && gh>0){ f=sz/(float)(gw>gh?gw:gh); r.w=gw*f; r.h=gh*f; r.x=x; r.y=y-r.h/2;
        { float m=mul[0]+(1-mul[0])*night; SDL_SetTextureColorMod(t,(Uint8)(255*m),(Uint8)(255*(mul[1]+(1-mul[1])*night)),(Uint8)(255*(mul[2]+(1-mul[2])*night))); }
        SDL_SetTextureAlphaMod(t,255); SDL_RenderTexture(g_ren,t,NULL,&r); x+=r.w+hgt*0.35f; }
    if(g_hhRiv.rep!=0x7fff){   /* the standing with his gang (-10 .. +10, race\rules.c): just the number, coloured - green good, red bad, stronger further from 0, grey at 0 (user
                                  2026-12-21: "instead of doing neutral, enemy, friend ... +1 or -5 / Colour code it"; the colours as ui\menu_widgets.c RepCol), in the name's own font and size */
        int rp=g_hhRiv.rep, kk=rp<0?-rp:rp; char b[48]; float wd; SDL_Color c; int fp=g_hhNameEnd.on?(int)g_hhNameEnd.h:(int)(hgt*1.55f);
        if(kk>10) kk=10;
        if(!rp){ c.r=200; c.g=200; c.b=205; } else if(rp>0){ c.r=(Uint8)(190-10*kk); c.g=(Uint8)(215+3*kk); c.b=(Uint8)(170-9*kk); } else { c.r=(Uint8)(245+kk); c.g=(Uint8)(175-11*kk); c.b=(Uint8)(160-10*kk); }
        c.a=255; { float m0=mul[0]+(1-mul[0])*night, m1=mul[1]+(1-mul[1])*night, m2=mul[2]+(1-mul[2])*night; c.r=(Uint8)(c.r*m0); c.g=(Uint8)(c.g*m1); c.b=(Uint8)(c.b*m2); }   /* (lit like the rest of the dash's lettering) */
        if(rp) _snprintf(b,sizeof b,"%+d",rp); else _snprintf(b,sizeof b,"0"); b[sizeof b-1]=0;
        HudTextTex(b,fp,RR_FONT_BAHN_SEMI,&gw,&gh);
        wd=HudText(x,y-gh*0.5f,b,fp,RR_FONT_BAHN_SEMI,c,0); (void)wd; } }
static void HhSceneBegin(void){ g_hhSeen=0; g_hhNdOk[0]=g_hhNdOk[1]=0; g_hhRiv.on=0; g_hhTxN=0; g_hhStrip.on=0; }   /* RR_GpuSceneBegin: a new frame */
/* the game drew the speedometer (0) / tachometer (1) needle with LineTo on dc (src\ui\hud.c): kept to draw our own needle and leave the game's out */
__declspec(dllexport) void __stdcall RR_HudNeedle(HDC dc, int which, int x0, int y0, int x1, int y1)
{   POINT o; o.x=o.y=0; if(which<0 || which>1) return; if(dc) GetViewportOrgEx(dc,&o);
    g_hhNd[which][0]=(float)(x0+o.x); g_hhNd[which][1]=(float)(y0+o.y); g_hhNd[which][2]=(float)(x1+o.x); g_hhNd[which][3]=(float)(y1+o.y); g_hhNdOk[which]=1; }
/* does the shim draw the needles itself this frame (the HD dashboard is up)?  Then the game leaves its own out: two GDI lines a frame that were painted over again (2026-12-25) */
static int g_hhOwnNd;
__declspec(dllexport) int __stdcall RR_HudNeedleOwn(void){ return g_hhOwnNd=g_gpuOn && g_hhSeen && g_hhTex && g_hhIdx && HhOn() && !strcmp(g_hhWant,g_hhCur); }
/* a small piece of GDI drawing on the frame that is the same every frame (the arrow by the gap to the next rider, two DrawTexts): the pixels under it as last time -> the finished pixels put
   back, no GDI (2026-12-25).  RR_TextMemo(dc, rc, key, 0) = 1: done; 0: draw it, then RR_TextMemo(.., 1) keeps it.  rc in the DC's units */
static Surf *TxSurfOfDC(HDC dc);   /* (textup.inc) */
static int g_palGen;   /* (S_GetDC: another palette) */
__declspec(dllexport) int __stdcall RR_TextMemo(HDC dc, const RECT *rc, int key, int end)
{   static struct { BYTE *a, *b; int n, w, h, key, gen, ok, x, y; } m[4]; Surf *s=TxSurfOfDC(dc); POINT o; RECT r; int k=key&3, w, h, y;
    if(!s || s->bpp!=8 || !GetViewportOrgEx(dc,&o)) return 0;
    r=*rc; OffsetRect(&r,o.x,o.y); if(!ClipTo(&r,s)) return 0; w=r.right-r.left; h=r.bottom-r.top;
    GdiFlush();
    if(!end){ if(m[k].n<w*h){ free(m[k].a); free(m[k].b); m[k].a=(BYTE*)malloc((size_t)w*h); m[k].b=(BYTE*)malloc((size_t)w*h); m[k].n=m[k].a && m[k].b?w*h:0; m[k].ok=0; if(!m[k].n) return 0; }
        if(m[k].ok && m[k].key==key && m[k].gen==g_palGen && m[k].w==w && m[k].h==h){ for(y=0;y<h && !memcmp(m[k].a+(size_t)y*w,s->bits+(size_t)(r.top+y)*s->pitch+r.left,(size_t)w);y++){}
            if(y==h){ for(y=0;y<h;y++) memcpy(s->bits+(size_t)(r.top+y)*s->pitch+r.left,m[k].b+(size_t)y*w,(size_t)w); return 1; } }
        for(y=0;y<h;y++) memcpy(m[k].a+(size_t)y*w,s->bits+(size_t)(r.top+y)*s->pitch+r.left,(size_t)w);
        m[k].ok=0; m[k].key=key; m[k].gen=g_palGen; m[k].w=w; m[k].h=h; return 0; }
    if(m[k].key!=key || m[k].w!=w || m[k].h!=h || !m[k].n) return 0;
    for(y=0;y<h;y++) memcpy(m[k].b+(size_t)y*w,s->bits+(size_t)(r.top+y)*s->pitch+r.left,(size_t)w);
    m[k].ok=1; return 0; }
/* a needle in the dashboard's place as shown (after a shrink): from the blit's place to the shown one */
static void HhMapNd(int k, float *p)
{   float sx=(float)(g_hhDst.right-g_hhDst.left)/(g_hhDst0.right-g_hhDst0.left), sy=(float)(g_hhDst.bottom-g_hhDst.top)/(g_hhDst0.bottom-g_hhDst0.top); int i;
    for(i=0;i<2;i++){ p[i*2]=g_hhDst.left+(g_hhNd[k][i*2]+0.5f-g_hhDst0.left)*sx; p[i*2+1]=g_hhDst.top+(g_hhNd[k][i*2+1]+0.5f-g_hhDst0.top)*sy; } }
static float HhSegDist(float px, float py, const float *s)
{   float dx=s[2]-s[0], dy=s[3]-s[1], l2=dx*dx+dy*dy, t=l2>0?((px-s[0])*dx+(py-s[1])*dy)/l2:0; if(t<0) t=0; if(t>1) t=1;
    dx=s[0]+dx*t-px; dy=s[1]+dy*t-py; return (float)sqrt(dx*dx+dy*dy); }
static void HhPoly(const float *xy, int n, SDL_FColor c)   /* a convex polygon, frame pixels */
{   SDL_Vertex v[40]; int idx[120], i, ni=0; if(n>40) n=40;
    for(i=0;i<n;i++){ v[i].position.x=xy[i*2]; v[i].position.y=xy[i*2+1]; v[i].color=c; v[i].tex_coord.x=v[i].tex_coord.y=0; }
    for(i=1;i+1<n;i++){ idx[ni++]=0; idx[ni++]=i; idx[ni++]=i+1; }
    SDL_RenderGeometry(g_ren,NULL,v,n,idx,ni); }
/* our needle: a tapered red pointer from a little behind the hub to the game's tip, a soft shadow under it, a dark hub with a bright rim */
static void HhNeedle(const float *s, float sc)
{   float dx=s[2]-s[0], dy=s[3]-s[1], l=(float)sqrt(dx*dx+dy*dy), ux, uy, nx, ny, wb=1.25f*sc, wt=0.35f*sc, tail=l*0.2f, q[8], hub[40]; int k, i;
    SDL_FColor shadow={0,0,0,0.35f}, body={0.86f,0.10f,0.04f,1}, light={1.0f,0.42f,0.30f,1}, hubc={0.10f,0.10f,0.11f,1}, rim={0.62f,0.62f,0.64f,1};
    if(l<1) return; ux=dx/l; uy=dy/l; nx=-uy; ny=ux;
    for(k=0;k<2;k++){ float ox=k?0:0.55f*sc, oy=k?0:0.75f*sc;   /* 0: shadow, 1: the needle */
        q[0]=s[0]-ux*tail+nx*wb+ox; q[1]=s[1]-uy*tail+ny*wb+oy; q[2]=s[2]+nx*wt+ox; q[3]=s[3]+ny*wt+oy;
        q[4]=s[2]-nx*wt+ox; q[5]=s[3]-ny*wt+oy; q[6]=s[0]-ux*tail-nx*wb+ox; q[7]=s[1]-uy*tail-ny*wb+oy;
        HhPoly(q,4,k?body:shadow); }
    q[0]=s[0]-ux*tail; q[1]=s[1]-uy*tail; q[2]=s[2]; q[3]=s[3]; q[4]=s[2]+nx*wt; q[5]=s[3]+ny*wt; q[6]=s[0]-ux*tail+nx*wb; q[7]=s[1]-uy*tail+ny*wb;
    HhPoly(q,4,light);   /* (its lit half: a ridge down the middle) */
    for(k=0;k<2;k++){ float r=(k?1.45f:2.0f)*sc; for(i=0;i<20;i++){ hub[i*2]=s[0]+r*(float)cos(i*0.314159f); hub[i*2+1]=s[1]+r*(float)sin(i*0.314159f); } HhPoly(hub,20,k?hubc:rim); } }
/* S_BltFast: a blit of the dashboard into the race frame (its middle row is the dashboard's) */
static void HhNoteBlt(const Surf *s, RECT s2, RECT d2)
{   int y;
    if(!g_gpuOn || !g_hhIdx || s->bpp!=8 || s->w!=640 || s2.left!=0 || s2.right!=640 || s2.top!=0 || s2.bottom!=g_hhH) return;
    y=g_hhH/2; if(memcmp(s->bits+y*s->pitch,g_hhIdx+y*640,640)) return;
    g_hhDst=g_hhDst0=d2; g_hhSeen=1; }
/* RR_HudEnd shrank the dashboard strip (wide frame): it now fills x0, y0, w2 x h2 */
static void HhNoteShrink(int x0, int y0, int w2, int h2){ if(g_hhSeen){ g_hhDst.left=x0; g_hhDst.top=y0; g_hhDst.right=x0+w2; g_hhDst.bottom=y0+h2; } }
/* GpuCompose, after the overlay: the HD dashboard, then the HUD's pixels over it (frame s, its palette lut) */
static void HhDraw(const Surf *s, const DWORD *lut)
{   int dw, dh, x, y, all=0, uy0=1<<20, uy1=-1; DWORD *ov; SDL_FRect r;
    static DWORD *kOv, kLut[256]; static BYTE *kFr; static short *kMk; static const BYTE *kIdx; static int kCap, kCapH, kW, kH, kX, kY, kHH, kOwn, kHas[2]; static float kNd[2][4], kBb[2][4];
    AcquireSRWLockShared(&g_hhLk);
    if(strcmp(g_hhWant,g_hhCur)){ SDL_Surface *sf; kIdx=NULL;
        if(g_hhTex){ SDL_DestroyTexture(g_hhTex); g_hhTex=NULL; } strcpy(g_hhCur,g_hhWant);
        free(g_hhIdx); g_hhIdx=NULL; g_hhH=0; if(g_hhIdxWant){ g_hhIdx=(BYTE*)malloc((size_t)g_hhHWant*640); if(g_hhIdx){ memcpy(g_hhIdx,g_hhIdxWant,(size_t)g_hhHWant*640); g_hhH=g_hhHWant; } }
        if(g_hhWant[0]){ if((sf=SDL_LoadPNG(g_hhWant))!=NULL){ g_hhTex=SDL_CreateTextureFromSurface(g_ren,sf); SDL_DestroySurface(sf);
                if(g_hhTex){ SDL_SetTextureBlendMode(g_hhTex,SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(g_hhTex,SDL_SCALEMODE_LINEAR); LOG("HD dashboard: %s",g_hhWant); } }
            else LOG("HD dashboard: %s: %s",g_hhWant,SDL_GetError()); } }
    ReleaseSRWLockShared(&g_hhLk);
    if(!g_hhSeen || !g_hhTex || !g_hhIdx || !HhOn()) return;
    dw=g_hhDst.right-g_hhDst.left; dh=g_hhDst.bottom-g_hhDst.top;
    if(dw<=0 || dh<=0 || g_hhDst.left<0 || g_hhDst.top<0 || g_hhDst.right>s->w || g_hhDst.bottom>s->h) return;
    r.x=(float)g_hhDst.left; r.y=(float)g_hhDst.top; r.w=(float)dw; r.h=(float)dh;
    {   float mul[3], night; int k, i, j; HhLight(mul,&night);   /* the dash in the light it is in; the two dials lit from within as it gets dark (user, 2026-12-20) */
        SDL_SetTextureColorMod(g_hhTex,(Uint8)(255*mul[0]),(Uint8)(255*mul[1]),(Uint8)(255*mul[2]));
        SDL_RenderTexture(g_ren,g_hhTex,NULL,&r);
        SDL_SetTextureColorMod(g_hhTex,255,255,255);
        if(night>0.02f) for(k=0;k<2;k++) if(g_hhNdOk[k]){ float p[4], cx, cy, rad, dx, dy; SDL_Vertex v[26]; int idx[72], ni=0; HhMapNd(k,p);
            cx=p[0]; cy=p[1]; dx=p[2]-p[0]; dy=p[3]-p[1]; rad=(float)sqrt(dx*dx+dy*dy)*1.32f;
            cx-=rad*0.08f;   /* (the dial is an ellipse, wider than tall, its middle a little left of the needle's hub: the lit face covers the whole ring - the numerals sat out on the dark rim, user 2026-12-21 "the speedometer text isnt positioned properly") */
            v[0].position.x=cx; v[0].position.y=cy; v[0].tex_coord.x=(cx-r.x)/r.w; v[0].tex_coord.y=(cy-r.y)/r.h;
            for(i=0;i<24;i++){ float a=i*(6.2831853f/24), px=cx+rad*1.36f*(float)cos(a), py=cy+rad*1.04f*(float)sin(a); j=i+1;
                v[j].position.x=px; v[j].position.y=py; v[j].tex_coord.x=(px-r.x)/r.w; v[j].tex_coord.y=(py-r.y)/r.h; }
            for(i=0;i<25;i++){ v[i].color.r=1.0f; v[i].color.g=0.96f; v[i].color.b=0.86f; v[i].color.a=0.97f*night; }
            for(i=1;i<=24;i++){ idx[ni++]=0; idx[ni++]=i; idx[ni++]=i<24?i+1:1; }
            SDL_RenderGeometry(g_ren,g_hhTex,v,25,idx,ni); } }
    /* (2026-12-25: the picture is kept, only the rows that changed - or that a needle left or reached - are made and sent again) */
    if(kCap<dw*dh || kCapH<dh){ free(kOv); free(kFr); free(kMk); kOv=(DWORD*)malloc((size_t)dw*dh*4); kFr=(BYTE*)malloc((size_t)dw*dh); kMk=(short*)malloc((size_t)dh*2); kCap=dw*dh; kCapH=dh; kIdx=NULL; if(!kOv || !kFr || !kMk){ kCap=0; return; } }
    ov=kOv;
    {   float nd[2][4], sc=(float)dw/(g_hhDst0.right-g_hhDst0.left), rr=2.6f*sc; int k, has[2];   /* the game's needles (3-pixel pen) stay out: ours are drawn instead */
        static int *col, colN; float bb[2][4];   /* (2026-12-02, fps: the column's divide and the needle test per pixel - now a column table, and the test only inside each needle's box grown by rr) */
        if(colN<dw){ free(col); col=(int*)malloc(sizeof(int)*dw); colN=col?dw:0; if(!col) return; }
        for(x=0;x<dw;x++) col[x]=x*640/dw;
        for(k=0;k<2;k++){ has[k]=g_hhNdOk[k]; if(has[k]){ HhMapNd(k,nd[k]);
            bb[k][0]=(nd[k][0]<nd[k][2]?nd[k][0]:nd[k][2])-rr-1; bb[k][2]=(nd[k][0]>nd[k][2]?nd[k][0]:nd[k][2])+rr+1;
            bb[k][1]=(nd[k][1]<nd[k][3]?nd[k][1]:nd[k][3])-rr-1; bb[k][3]=(nd[k][1]>nd[k][3]?nd[k][1]:nd[k][3])+rr+1; } }
        if(kIdx!=g_hhIdx || kW!=dw || kH!=dh || kX!=g_hhDst.left || kY!=g_hhDst.top || kHH!=g_hhH || memcmp(kLut,lut,sizeof kLut) || UpFull()){ all=1; kIdx=g_hhIdx; kW=dw; kH=dh; kX=g_hhDst.left; kY=g_hhDst.top; kHH=g_hhH; memcpy(kLut,lut,sizeof kLut); }
        for(y=0;y<dh;y++){ const BYTE *fr=s->bits+(size_t)(g_hhDst.top+y)*s->pitch+g_hhDst.left, *dr=g_hhIdx+(size_t)(y*g_hhH/dh)*640;   /* (the same nearest sampling as the shrink) */
            float py=g_hhDst.top+y+0.5f; int hr[2], ch=all; for(k=0;k<2;k++) hr[k]=has[k] && !g_hhOwnNd && py>=bb[k][1] && py<=bb[k][3];
            for(k=0;k<2 && !ch;k++){ int was=kHas[k] && !kOwn && py>=kBb[k][1] && py<=kBb[k][3]; if((hr[k] || was) && (has[k]!=kHas[k] || memcmp(nd[k],kNd[k],sizeof nd[k]))) ch=1; }
            if(!ch && RowSame(fr,g_gpuMarkPrev,kFr+(size_t)y*dw,kMk[y],dw)) continue;
            memcpy(kFr+(size_t)y*dw,fr,(size_t)dw); kMk[y]=(short)g_gpuMarkPrev; if(y<uy0) uy0=y; uy1=y;
            for(x=0;x<dw;x++){ int d=dr[col[x]], f=fr[x]; DWORD c=(d==0 || f==d)?0:lut[f];   /* (0 = the dashboard's colour key: the world shows there) */
                if(c && (hr[0] || hr[1])){ float px=g_hhDst.left+x+0.5f; for(k=0;k<2;k++) if(hr[k] && px>=bb[k][0] && px<=bb[k][2] && HhSegDist(px,py,nd[k])<rr){ c=0; break; } }
                ov[y*dw+x]=c; } }
        kOwn=g_hhOwnNd; g_hhOwnNd=0;
        for(k=0;k<2;k++){ kHas[k]=has[k]; if(has[k]){ memcpy(kNd[k],nd[k],sizeof nd[k]); memcpy(kBb[k],bb[k],sizeof bb[k]); } }
        memcpy(g_hhNdShow,nd,sizeof nd); g_hhNdHas[0]=has[0]; g_hhNdHas[1]=has[1]; g_hhNdSc=sc; }
    if(!g_hhOv || g_hhOvW!=dw || g_hhOvH!=dh){ if(g_hhOv) SDL_DestroyTexture(g_hhOv); g_upNew[2]=1; g_hhOv=SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,dw,dh); g_hhOvW=dw; g_hhOvH=dh;
        if(g_hhOv) SDL_SetTextureBlendMode(g_hhOv,SDL_BLENDMODE_BLEND); }
    if(g_hhOv){ SDL_SetTextureScaleMode(g_hhOv,g_vid.filter?SDL_SCALEMODE_LINEAR:SDL_SCALEMODE_NEAREST); UpRows(2,g_hhOv,ov,dw,dh,uy0,uy1); SDL_RenderTexture(g_ren,g_hhOv,NULL,&r); }
    SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_BLEND);
    for(x=0;x<2;x++) if(g_hhNdHas[x]) HhNeedle(g_hhNdShow[x],g_hhNdSc);
    SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_NONE); }
