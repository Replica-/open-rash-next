/* In-game message box (included by rrddraw.c, after savedlg.inc).
 *
 * Replaces user32 MessageBoxA for the whole game (HookMsgBox, installed from DllMain): the question / warning is drawn over the darkened game picture and answered with the
 * keyboard or mouse, so the game never shows a native Windows dialog.  Same return values as MessageBox (IDOK, IDCANCEL, IDYES, IDNO, IDRETRY, IDABORT, IDIGNORE).
 *
 *   buttons by uType & 0xF:  0 OK | 1 OK Cancel | 2 Abort Retry Ignore | 3 Yes No Cancel | 4 Yes No | 5 Retry Cancel
 *   keys: Left/Right/Tab = move, Enter/Space = pressed button, Esc = Cancel (or No / OK when there is no cancel), Y / N / O / C / R = the matching button
 *   mouse: click a button.
 * Test hook: RR_MSGBOX_ANSWER=<id> answers every box immediately with that id (e.g. 6 = IDYES) and logs it; RR_MSGBOX=windows keeps the native boxes;
 * RR_TEST_MSGBOX=<uType> (with RR_CLOCK=time) opens one box in the menus, with RR_DUMP_DIR too it is saved as msgbox.bmp and closed (layout checks).
 */
typedef struct MbBtn { const char *label; int id; RECT r; } MbBtn;

#define MB_NOBUTTONS 0x40000000u   /* private flag: message only, any key / click / the timeout dismisses it */
static int MbButtons(UINT type, MbBtn *b)
{   int n=0;
    if(type & MB_NOBUTTONS) return 0;
    switch(type & 0xF){
    case 1: b[n].label="OK"; b[n++].id=IDOK; b[n].label="Cancel"; b[n++].id=IDCANCEL; break;
    case 2: b[n].label="Abort"; b[n++].id=IDABORT; b[n].label="Retry"; b[n++].id=IDRETRY; b[n].label="Ignore"; b[n++].id=IDIGNORE; break;
    case 3: b[n].label="Yes"; b[n++].id=IDYES; b[n].label="No"; b[n++].id=IDNO; b[n].label="Cancel"; b[n++].id=IDCANCEL; break;
    case 4: b[n].label="Yes"; b[n++].id=IDYES; b[n].label="No"; b[n++].id=IDNO; break;
    case 5: b[n].label="Retry"; b[n++].id=IDRETRY; b[n].label="Cancel"; b[n++].id=IDCANCEL; break;
    default: b[n].label="OK"; b[n++].id=IDOK; break; }
    return n; }

static int MbEscapeId(const MbBtn *b,int n)
{   int i; for(i=0;i<n;i++) if(b[i].id==IDCANCEL) return IDCANCEL; for(i=0;i<n;i++) if(b[i].id==IDNO) return IDNO; for(i=0;i<n;i++) if(b[i].id==IDIGNORE) return IDIGNORE; return b[0].id; }

/* drawn in the style of the other own screens (Video Options, Configure Input, the save screen): the darkened game picture, a dark rounded
   panel, the title in Impact (the screens' orange; red for errors), the text, rounded buttons - the selected one yellow with a pointer - and a
   line of hints.  Button rectangles (b[].r) are in frame pixels (640 x 480): MsgFramePos (winscale.inc) maps the mouse there */
static void IcBox(HDC dc,int x,int y,int w,int h,COLORREF fill,COLORREF frame,int r);   /* inputcfg.inc */
static void IcPoly(HDC dc,const POINT *pt,int n,COLORREF fill,COLORREF frame);
static void IcText(HDC dc,int x,int y,const char *t,COLORREF c,UINT al);
/* ---- the reputation cards (race\rules.c RepFlush; user 2027-01-01): each text line "\x01<leader>|<before>|<after>|<name>|<gang>|<why>" is drawn as a card - a band of the gang's colours, its emblem,
   the leader's name over the gang's, why, then the standing before, an arrow, the standing now and the change with a triangle up (green) or down (red).  Any other text as before, over the cards ---- */
#define MB_CARDS 8
typedef struct MbCard { int c, before, after; char name[40], gang[40], why[100]; } MbCard;
static unsigned HrScheme(int r,int part);   /* hdrider.inc */
static void RcBlitShrunk(HDC dc,const unsigned *px,int w,int h,int x,int y,int dw,int dh);   /* ridercol.inc */
__declspec(dllexport) void __stdcall RR_MenuPic(const char *path,int x,int y,int w,int h);   /* menupics.inc */
__declspec(dllexport) void __stdcall RR_MenuPicClear(int x,int y,int w,int h);
static int MbSplit(const char *text,char *plain,int plainN,MbCard *k)   /* the cards out of text, the rest into plain; how many */
{   int n=0, o=0; const char *p=text;
    while(*p){ const char *e=strchr(p,'\n'); int len=e?(int)(e-p):(int)strlen(p);
        if(*p==1){ char l[260], *f[6], *q=l; int i; _snprintf(l,sizeof l,"%.*s",len-1,p+1); l[sizeof l-1]=0;
            for(i=0;i<6;i++){ f[i]=q?q:(char*)""; if(q){ q=strchr(q,'|'); if(q) *q++=0; } }
            if(n<MB_CARDS){ MbCard *c=&k[n++]; c->c=atoi(f[0]); c->before=atoi(f[1]); c->after=atoi(f[2]); lstrcpynA(c->name,f[3],sizeof c->name); lstrcpynA(c->gang,f[4],sizeof c->gang); lstrcpynA(c->why,f[5],sizeof c->why); } }
        else if(o+len+2<plainN){ memcpy(plain+o,p,len); o+=len; plain[o++]='\n'; }
        p=e?e+1:p+len; }
    while(o>0 && plain[o-1]=='\n') o--; plain[o]=0; return n; }
static COLORREF MbRgb(unsigned c){ return RGB((c>>16)&255,(c>>8)&255,c&255); }
static unsigned MbMix(unsigned a,unsigned b,int pct){ int i; unsigned r=0; for(i=0;i<24;i+=8) r|=((((a>>i)&255)*pct+((b>>i)&255)*(100-pct))/100)<<i; return r; }
static void MbEmblem(HDC dc,int c,int x,int y,int size,unsigned bg)   /* data\mod\shop\gang_<c>.png over bg; and named for the window's resolution (menupics.inc) */
{   static unsigned *pic[9]; static int W[9], H[9], tried[9]; char p[64]; unsigned *px; int i; if(c<1||c>8) return;
    _snprintf(p,sizeof p,"mod\\shop\\gang_%d.png",c); p[sizeof p-1]=0;
    if(!tried[c]){ SDL_Surface *s=SDL_LoadPNG(p), *a; int yy; tried[c]=1;
        if(s){ if((a=SDL_ConvertSurface(s,SDL_PIXELFORMAT_ARGB8888))!=NULL){ if((pic[c]=(unsigned*)malloc((size_t)a->w*a->h*4))!=NULL){ W[c]=a->w; H[c]=a->h; for(yy=0;yy<a->h;yy++) memcpy(pic[c]+yy*a->w,(BYTE*)a->pixels+(size_t)yy*a->pitch,(size_t)a->w*4); } SDL_DestroySurface(a); } SDL_DestroySurface(s); } }
    if(!pic[c] || !(px=(unsigned*)malloc((size_t)W[c]*H[c]*4))) return;
    for(i=0;i<W[c]*H[c];i++) px[i]=MbMix(pic[c][i]&0xffffff,bg,(int)(pic[c][i]>>24)*100/255);
    RcBlitShrunk(dc,px,W[c],H[c],x,y,size,size); free(px); RR_MenuPic(p,x,y,size,size); }
static void MbStand(HDC dc,int x,int y,int w,int h,int v,int now)   /* a standing in its box: red below 0, green above, grey at 0; the old one dim */
{   COLORREF f=v<0?(now?RGB(120,26,26):RGB(52,26,34)):v>0?(now?RGB(24,104,44):RGB(24,46,40)):RGB(44,44,62), e=v<0?(now?RGB(255,96,80):RGB(130,70,76)):v>0?(now?RGB(90,230,120):RGB(70,130,92)):RGB(120,120,150); char t[8];
    _snprintf(t,sizeof t,v>0?"+%d":"%d",v); t[sizeof t-1]=0; IcBox(dc,x,y,w,h,f,e,6); IcText(dc,x+w/2,y+(h-20)/2,t,now?RGB(255,255,255):RGB(170,170,190),TA_CENTER|TA_TOP); }
static void MbRepCards(HDC dc,const MbCard *k,int n,int x,int y,int w,int pitch)
{   int i, h=pitch-5, es=h-6; HFONT nm=CreateFontA(20,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_IMPACT)), sm=CreateFontA(13,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_ARIAL)), old;
    old=(HFONT)SelectObject(dc,sm); IcText(dc,x+w-124-17,y-15,"Before",RGB(150,150,175),TA_CENTER|TA_TOP); IcText(dc,x+w-62-17,y-15,"Now",RGB(150,150,175),TA_CENTER|TA_TOP);
    for(i=0;i<n;i++,y+=pitch){ const MbCard *c=&k[i]; unsigned jk=HrScheme(c->c,2), bg=MbMix(jk,0x10102a,16); int d=c->after-c->before, s, cy=y+h/2; RECT r; SIZE z; char t[12]; POINT a[7]; static const int part[3]={2,3,5};   /* (jacket, stripes, bike) */
        COLORREF dc2=d<0?RGB(255,80,64):d>0?RGB(80,225,110):RGB(150,150,175);
        IcBox(dc,x,y,w,h,MbRgb(bg),MbRgb(MbMix(jk,0x10102a,70)),8);
        for(s=0;s<3;s++){ HBRUSH b=CreateSolidBrush(MbRgb(HrScheme(c->c,part[s]))); SetRect(&r,x+6+s*5,y+5,x+11+s*5,y+h-5); FillRect(dc,&r,b); DeleteObject(b); }
        MbEmblem(dc,c->c,x+27,y+3,es,bg);
        s=x+27+es+8; SelectObject(dc,nm); IcText(dc,s,y+(h<36?0:2),c->name,RGB(255,255,255),TA_LEFT|TA_TOP); GetTextExtentPoint32A(dc,c->name,(int)strlen(c->name),&z);
        SelectObject(dc,sm); SetRect(&r,s+z.cx+7,y+(h<36?5:7),x+w-164,y+24); SetTextColor(dc,MbRgb(MbMix(jk,0xffffff,60))); DrawTextA(dc,c->gang,-1,&r,DT_LEFT|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        SetRect(&r,s,y+(h<36?h-15:24),x+w-164,y+h-1); SetTextColor(dc,RGB(205,205,225)); if(h>=31) DrawTextA(dc,c->why,-1,&r,DT_LEFT|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        SelectObject(dc,nm); MbStand(dc,x+w-158,cy-13,34,26,c->before,0); MbStand(dc,x+w-96,cy-13,34,26,c->after,1);
        {   int ax=x+w-119, bx=ax+18; a[0].x=ax; a[0].y=cy-2; a[1].x=bx-8; a[1].y=cy-2; a[2].x=bx-8; a[2].y=cy-7; a[3].x=bx; a[3].y=cy; a[4].x=bx-8; a[4].y=cy+7; a[5].x=bx-8; a[5].y=cy+2; a[6].x=ax; a[6].y=cy+2; IcPoly(dc,a,7,RGB(225,225,240),RGB(225,225,240)); }
        if(d){ int ty=d>0?-1:1, tx=x+w-46; a[0].x=tx-7; a[0].y=cy-5*ty; a[1].x=tx+7; a[1].y=cy-5*ty; a[2].x=tx; a[2].y=cy+6*ty; IcPoly(dc,a,3,dc2,dc2); }
        _snprintf(t,sizeof t,"%+d",d); t[sizeof t-1]=0; IcText(dc,x+w-20,cy-10,d?t:"0",dc2,TA_CENTER|TA_TOP); }
    SelectObject(dc,old); DeleteObject(nm); DeleteObject(sm); }
static void MbDraw(Surf *tmp,const Surf *base,const char *title,const char *text,UINT type,MbBtn *b,int n,int sel)
{   HDC dc; HFONT big,mid,btn,sm,old; RECT tr; int i, bw=128, bh=36, gap=18, totalW, x, y, bx=70, by=118, bwid=500, bhgt=230, th, pitch=0; char plain[1100]; MbCard card[MB_CARDS]; int nc=MbSplit(text,plain,sizeof plain,card); if(nc) text=plain;
    COLORREF accent=(type&0xF0)==MB_ICONERROR?RGB(235,70,55):RGB(255,96,40); const char *ttl=title&&title[0]?title:"Road Rash";
    if(nc){ pitch=(432-138-(plain[0]?64:0))/nc; if(pitch>50) pitch=50; if(pitch>39 && nc>4) pitch=39; bhgt=72+nc*pitch+(plain[0]?64:0)+66; if(bhgt<230) bhgt=230; if(bhgt>432) bhgt=432; by=(456-bhgt)/2; if(by>118) by=118; if(by<8) by=8; }   /* (as tall as its cards) */
    memcpy(tmp->bits,base->bits,(size_t)tmp->pitch*tmp->h); SdDarken(tmp,0,0,tmp->w,tmp->h); SdDarken(tmp,bx-6,by-6,bwid+12,bhgt+12);
    S_GetDC(&tmp->itf,&dc); SetBkMode(dc,TRANSPARENT);
    big=CreateFontA(38,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_IMPACT)); mid=CreateFontA(17,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_ARIAL));
    btn=CreateFontA(22,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_IMPACT)); sm=CreateFontA(13,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_ARIAL));
    IcBox(dc,bx,by,bwid,bhgt,RGB(16,16,34),RGB(90,90,130),12);
    old=(HFONT)SelectObject(dc,big); IcText(dc,bx+22,by+10,ttl,accent,TA_LEFT|TA_TOP);
    SelectObject(dc,mid); SetTextColor(dc,RGB(225,225,240)); SetRect(&tr,bx+24,by+62,bx+bwid-24,by+bhgt-bh-30);
    th=DrawTextA(dc,text,-1,&tr,DT_WORDBREAK|DT_NOPREFIX|DT_LEFT|DT_CALCRECT); SetRect(&tr,bx+24,by+62,bx+bwid-24,by+62+th); DrawTextA(dc,text,-1,&tr,DT_WORDBREAK|DT_NOPREFIX|DT_LEFT);
    if(nc) MbRepCards(dc,card,nc,bx+18,by+(plain[0]?62+(th>56?56:th)+18:68),bwid-36,pitch);
    totalW=n?n*bw+(n-1)*gap:0; x=bx+(bwid-totalW)/2; y=by+bhgt-bh-20;
    SelectObject(dc,btn);
    for(i=0;i<n;i++){ RECT *r=&b[i].r; int on=i==sel; SetRect(r,x,y,x+bw,y+bh);
        IcBox(dc,x,y,bw,bh,on?RGB(70,58,16):RGB(30,30,60),on?RGB(255,235,80):RGB(90,90,130),8);
        if(on){ POINT a[3]; a[0].x=x+12; a[0].y=y+bh/2-6; a[1].x=x+12; a[1].y=y+bh/2+6; a[2].x=x+22; a[2].y=y+bh/2; IcPoly(dc,a,3,RGB(255,235,80),RGB(255,235,80)); }
        IcText(dc,x+bw/2,y+(bh-24)/2,b[i].label,on?RGB(255,235,80):RGB(235,235,240),TA_CENTER|TA_TOP); x+=bw+gap; }
    SelectObject(dc,sm);
    IcText(dc,320,by+bhgt+14,n?"Left/Right: choose   Enter: confirm   Esc: cancel   or click a button":"Press any key or click to continue",RGB(150,150,175),TA_CENTER|TA_TOP);
    SelectObject(dc,old); DeleteObject(big); DeleteObject(mid); DeleteObject(btn); DeleteObject(sm); GdiFlush(); }


static int MbHasCards(const char *t){ return *t==1 || strstr(t,"\n\x01")!=NULL; }
static int MbRunT(const char *text,const char *title,UINT type,DWORD timeoutMs)
{   MbBtn b[3]; int n=MbButtons(type,b), sel=(n&&((type>>8)&3)<(UINT)n)?(int)((type>>8)&3):0, done=0, result=0, dirty=1, i; Surf *tmp,base; MSG m; char *ans=getenv("RR_MSGBOX_ANSWER"); DWORD t0=GetTickCount(), lastDraw=0; Surf *prevModal=g_modalSurf;
    for(i=0;i<3;i++) SetRectEmpty(&b[i].r);   /* (a click before the first drawing hits nothing) */
    if(!text) text=""; LOG("messagebox: [%s] %s (type 0x%x)",title?title:"",text,(unsigned)type);
    if(ans && *ans){ result=atoi(ans); LOG("messagebox: auto answer %d",result); return result; }
    if(!g_primary || !(tmp=NewSurf(g_primary->w,g_primary->h,16))) return n?MbEscapeId(b,n):IDOK;
    base=*tmp; base.bits=(BYTE*)malloc((size_t)tmp->pitch*tmp->h); if(!base.bits){ FreeSurf(tmp); return n?MbEscapeId(b,n):IDOK; } SdBaseFrame(&base);
    g_modalSurf=tmp;
    while(!done){
        while(PeekMessageA(&m,NULL,0,0,PM_REMOVE)){
            if(m.message==WM_QUIT){ PostQuitMessage((int)m.wParam); result=n?MbEscapeId(b,n):IDOK; done=1; break; }
            if(m.message==WM_KEYDOWN || m.message==WM_SYSKEYDOWN){ int vk=(int)m.wParam;
                if(!n){ result=IDOK; done=1; }
                else if(vk==VK_ESCAPE){ result=MbEscapeId(b,n); done=1; }
                else if(vk==VK_RETURN || vk==VK_SPACE){ result=b[sel].id; done=1; }
                else if(vk==VK_LEFT || (vk==VK_TAB && (GetKeyState(VK_SHIFT)&0x8000))){ sel=(sel+n-1)%n; dirty=1; }
                else if(vk==VK_RIGHT || vk==VK_TAB){ sel=(sel+1)%n; dirty=1; }
                else { int c=vk; for(i=0;i<n;i++) if(toupper((unsigned char)b[i].label[0])==c){ result=b[i].id; done=1; } }
                continue; }
            if(MSG_LDOWN(m) && !n){ result=IDOK; done=1; continue; }
            if(MSG_LDOWN(m)){ POINT p; int x, y; MsgFramePos(&m,&x,&y); p.x=x; p.y=y; for(i=0;i<n;i++) if(PtInRect(&b[i].r,p)){ result=b[i].id; done=1; } continue; }
            if(m.message==WM_MOUSEMOVE){ POINT p; int x, y; MsgFramePos(&m,&x,&y); p.x=x; p.y=y; for(i=0;i<n;i++) if(PtInRect(&b[i].r,p) && sel!=i){ sel=i; dirty=1; } continue; }
            if(m.message==WM_KEYUP || m.message==WM_SYSKEYUP || m.message==WM_CHAR || m.message==WM_LBUTTONUP) continue;
            DispatchMessageA(&m); }
        if(timeoutMs && GetTickCount()-t0>=timeoutMs){ result=-1; done=1; }
        if(GetTickCount()-lastDraw>250) dirty=1;   /* a resized / uncovered window */
        if(dirty){ MbDraw(tmp,&base,title,text,type,b,n,sel); Present(tmp); dirty=0; lastDraw=GetTickCount();
            if((getenv("RR_TEST_MSGBOX") || getenv("RR_DECKTIP") || (getenv("RR_TEST_REP") && MbHasCards(text))) && getenv("RR_DUMP_DIR")){ char p[MAX_PATH]; _snprintf(p,sizeof p,"%s\\msgbox.bmp",getenv("RR_DUMP_DIR")); p[sizeof p-1]=0; DumpBmp(tmp,p); result=n?MbEscapeId(b,n):IDOK; done=1; } }   /* test: a picture of the box */
        Sleep(15); }
    if(MbHasCards(text)) RR_MenuPicClear(0,0,640,480);   /* (the emblems) */
    g_modalSurf=prevModal; g_lastShown=g_primary; free(base.bits); FreeSurf(tmp);
    if(g_hwnd) InvalidateRect(g_hwnd,NULL,FALSE);
    if(g_primary && !prevModal) Present(g_primary);
    ModalEatClick(); LOG("messagebox: answered %d",result); return result; }

static int MbRun(const char *text,const char *title,UINT type){ return MbRunT(text,title,type,0); }
/* exported for converted game code (src\game\alerts.c): returns the MessageBox id, or -1 when timeoutMs elapsed */
__declspec(dllexport) int __stdcall RR_MessageBox(const char *text,const char *title,unsigned type,unsigned timeoutMs){ return MbRunT(text,title,type,timeoutMs); }
static int WINAPI HookMessageBoxA(HWND h,LPCSTR text,LPCSTR title,UINT type){ (void)h; return MbRun(text,title,type); }
static int WINAPI HookMessageBoxW(HWND h,LPCWSTR text,LPCWSTR title,UINT type)
{   char t[1024], c[256]; (void)h; WideCharToMultiByte(CP_ACP,0,text?text:L"",-1,t,sizeof t,NULL,NULL); WideCharToMultiByte(CP_ACP,0,title?title:L"",-1,c,sizeof c,NULL,NULL); return MbRun(t,c,type); }
static void HookMsgBox(void){ char *e=getenv("RR_MSGBOX"); if(e && !_stricmp(e,"windows")) return;
    HookImportByName("user32.dll","MessageBoxA",(void*)HookMessageBoxA,NULL); HookImportByName("user32.dll","MessageBoxW",(void*)HookMessageBoxW,NULL); }

/* test hook: RR_TEST_MSGBOX=<uType> opens one message box after 4 s of the time clock; the (scripted) keys answer it; the answer is logged */
static void MbTestHook(void)
{   static int fired; char *e=getenv("RR_TEST_MSGBOX"); int r; if(fired || !e || !g_primary || g_primary->bpp!=16 || !g_clockMode) return; { DWORD fr=(GetTickCount()-g_t0)*30/1000; if(fr<120) return; }
    fired=1;
    if(getenv("RR_TEST_REP")){   /* (RR_TEST_REP=<1..7>: that many reputation cards; 8: two under a bounty's text) */
        static const char *const s[7]={ "\x01" "3|-1|-2|Cydney|Silver Spoons|you knocked them and their riders off the most", "\x01" "2|1|3|Bose|Giants|you finished their bounty", "\x01" "8|0|-1|Mike|Gonzo Canucks|you knocked off their riders the most", "\x01" "5|-1|0|Pearl|Rebel Punks|you knocked off someone they hate",
            "\x01" "7|9|10|Jim|Gypsy Jokers|you did their gang job", "\x01" "4|-9|-10|Jon|Brew Devils|you failed their bounty, you touched them or their gang", "\x01" "6|2|1|Rhonda|Wolves MC|you hit their gang" };
        char b[1100]; int i, n=atoi(getenv("RR_TEST_REP")), both=n==8; if(both) n=2; if(n<1) n=1; if(n>7) n=7; b[0]=0; if(both) strcpy(b,"You put Jim on the pavement.  Pearl slips you $1,500.\n\n");
        for(i=0;i<n;i++){ if(i) strcat(b,"\n"); strcat(b,s[i]); } MbRun(b,both?"Bounty collected":"Reputation",MB_OK); return; }
    r=MbRun("Do you want to save your changes before going home?  Unsaved progress will be lost.","Road Rash",(UINT)atoi(e)); LOG("TEST messagebox result=%d",r); }
