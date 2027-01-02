/* "Game Options" screen (the Mods screen) (included by rrddraw.c after videocfg.inc): Restroom > Game Options (was Select Character - Big Game Mode goes to the character select by itself,
 * options.c).  The widescreen mod (the optional art folder mod\widescreen: menu side strips, upscaled sprites, HD skies, clouds) has no options any more
 * (2026-11-11, user): everything in it is on whenever the folder is there (menuwide.inc VidHdArt); the line under the title says whether it is installed.
 *
 *   Opponents           1..50 computer riders (14 = the original field, the default; Left / Right, Shift: 5 at a time) - src\race\rider_slots.c, RR_Opponents
 *   (Traffic: removed 2026-11-30, user "remove the traffic option from the game settings please" - the original rate, RR_Traffic 100; RR_TRAFFIC=<0..3> for tests)
 *   (Police: no longer an option - the level and course decide, as in the original: user 2026-12-16 "remove the police settings, they should be defined by the LEVEL and course")
 *   Course map          On (default) / Off - races: a map of the course right of the race view (gpuscene.inc; was in Video Options)
 *   HD Rider            On (default) / Off - True 3D races: the riders redrawn in high resolution, bright colours of their own, smoothed moves (hdrider.inc)
 *   Camera              Road (default, the original) / Follow bike - True 3D races: the view behind the bike, turned the way it rides (world3d.inc W3CamFollow)
 *   Show cops / assassins / wingmen    Arrows at the bottom / around the bike / a list on the right / on the course map / off - gpuscene.inc HudMark (user, 2026-12-29)
 *   (Change clothes: the Restroom's "Gang Colours" again since 2026-12-22 - ui\options.c rr_RestroomBlankItem opens ridercol.inc RR_RiderColours)
 *
 * Same look and keys as Video Options (videocfg.inc: VcState, VcMsg, the Ic* drawing helpers); saved to video.ini (winscale.inc).
 * RR_TEST_MODSCFG=<row> + RR_DUMP_DIR: that row selected, the screen saved as <RR_DUMP_DIR>\modscfg.bmp and closed (a picture for layout checks); with RR_DUMP_GPU
 * also the window as shown (gpu903.bmp: the readme picture).  RR_TEST_MODSCFG_OPEN=1 opens the screen by itself, like RR_TEST_VIDEOCFG=1 (McTestHook).
 */
static int HrInstalled(void);   /* hdrider.inc */
#define MC_ROWS 16
#define MC_NVAL (MC_RULE0 + RULE_N)                                         /* rows with a value; then Reset to defaults, Done */
#define MC_Y0 86
#define MC_DY 18
#define MC_VX 236
enum { MC_MAP, MC_CAMERA, MC_GRASS, MC_COPMARK, MC_ASSMARK, MC_WINGMARK, MC_RULE0, MC_RESET = MC_RULE0 + RULE_N, MC_DONE };   /* (MC_RULE0 + r: gameplay rule r, winscale.inc g_ruleKey - user 2026-12-20 "Put flags for each thing ... so they can be switched on and off") */   /* (Opponents: by level now - src\race\rider_slots.c Wanted, user 2026-11-30) */
static const char *const g_mcLabel[MC_ROWS] = { "Course map","Camera","Grass","Show cops","Show assassins","Show wingmen","Weather by level","Police by level","Grudge riders","Assassins","Reputation","Police bribes","Knockout bounty","Hardcore mode","Reset to defaults","Done" };
static const char *const k_mcMark[5] = { "Arrows at the bottom", "Arrows around your bike", "List on the right", "On the course map", "Off" };
static int McRowY(int i){ return MC_Y0+i*MC_DY+(i>=MC_RESET?12:0); }
static int McIndent(int i){ (void)i; return 36; }

static void McValue(int row,char *b,size_t n)
{   switch(row){
    case MC_MAP: _snprintf(b,n,"%s",g_vid.map?"On  (right of the race view)":"Off"); break;
    case MC_CAMERA: _snprintf(b,n,"Road  (Follow bike is switched off for now)"); break;
    case MC_GRASS: _snprintf(b,n,"%s",GrassName()); break;
    case MC_COPMARK: case MC_ASSMARK: case MC_WINGMARK: _snprintf(b,n,"%s",k_mcMark[g_vid.mark[row-MC_COPMARK]]); break;
    default: if(row>=MC_RULE0 && row<MC_RULE0+RULE_N){ _snprintf(b,n,"%s",(g_vid.rules>>(row-MC_RULE0))&1?"On":"Off"); break; } b[0]=0; }
    b[n-1]=0; }
static int McRowEnabled(int row){ return row!=MC_CAMERA; }   /* (Camera: disabled for the time being, user 2026-12-10 - world3d.inc W3CamFollow) */

static void McAdjust(VcState *s,int row,int dir)
{   if(row==MC_CAMERA) return;   /* (disabled: McRowEnabled) */
    if(row>=MC_RULE0 && row<MC_RULE0+RULE_N){ g_vid.rules^=1<<(row-MC_RULE0); VcMsg(s,"Applies from the next race"); VidSave(); return; }
    if(row==MC_GRASS){ GrassStep(dir); VcMsg(s,"Applies from the next race"); VidSave(); return; }
    if(row>=MC_COPMARK && row<=MC_WINGMARK){ int *v=&g_vid.mark[row-MC_COPMARK]; *v=(*v+5+dir)%5; VidSave(); return; }
    if(row!=MC_MAP) return;
    g_vid.map=!g_vid.map; VcMsg(s,"Applies from the next race");
    VidSave(); }
static void McReset(VcState *s){ g_vid.rules=0x7f; g_vid.police=0; g_vid.map=1; g_vid.camFollow=0; g_vid.grass=1; g_vid.gtuft=1; g_vid.mark[0]=g_vid.mark[1]=0; g_vid.mark[2]=2; VidSave(); VcMsg(s,"Defaults restored"); }

static const char *const g_mcHelp[MC_ROWS][2] = {
    [MC_MAP]={ "A map of the whole course on the right of the race view: your place, the other riders,",
      "split roads, the finish line and how far it is.  Applies from the next race." },
    [MC_CAMERA]={ "Road: the original camera, looking straight down the road whatever the bike does.  Follow bike: the camera stays behind",
      "your bike and turns the way it rides - steer across the road and the view swings with you.  True 3D races." },
    [MC_GRASS]={ "The tufts of grass beside the road.  By course: each course has its own kind.  Standard: the old ones.",
      "Or one kind on every course: Meadow, Lush, Dry, Wild, Mountain." },
    [MC_COPMARK]={ "How the scanner points out the police: blue arrows at the bottom of the screen with the distance, arrows around your",
      "bike, a list on the right, only the dots on the course map, or not at all." },
    [MC_ASSMARK]={ "How the scanner points out assassins: small black arrows at the bottom of the screen, arrows around your bike, a list on",
      "the right, only the dots on the course map, or not at all.  One busy with a wingman is not shown." },
    [MC_WINGMARK]={ "How your wingmen are shown, green / yellow / red by their health: arrows at the bottom of the screen, arrows around your",
      "bike, a list on the right, dots on the course map, or not at all." },
    [MC_RULE0]={ "Level 1 daylight; 2 a random time; 3 random weather (no torrent) and time; 4 random start that changes along the course;",
      "5 weather and time cycle the further you go.  Shown on the track page, rolled again after each race.  Sierra snow beats rain." },
    [MC_RULE0+1]={ "More police the higher the level, and more of them come for you - catching up and matching your speed",
      "(level 1: now and then, level 5: nearly always)." },
    [MC_RULE0+2]={ "Riders who dislike you (Schmooze: their reputation with you) may hunt you down - from behind, or waiting",
      "ahead - and ride at your speed to attack." },
    [MC_RULE0+3]={ "Hated badly by a gang leader: two black assassin bikers, not in the race, come for you - up to",
      "5 times a race on level 5, 4 on level 4 and so on.  A warning shows once, at the start." },
    [MC_RULE0+4]={ "Knocking riders off makes them like you less; doing their bounties and knocking off their enemies makes",
      "them like you more.  Shown on Schmooze's Who's Who." },
    [MC_RULE0+5]={ "Hurt Hardware sells police bribes: caught by the police off your bike or stopped, a bribe is used instead",
      "of the bust and the police leave you alone for 2 minutes." },
    [MC_RULE0+6]={ "Schmooze can offer jobs for the next race: knock off some of a gang, make a number of riders crash (the one",
      "asking and his gang are off limits) or plain chaos, anybody counts." },
    [MC_RULE0+7]={ "Big Game only: out of money after a race and it is GAME OVER - your saves are wiped.  One autosave only (it is overwritten",
      "each race) and no manual saving.  Off by default." },
    [MC_RESET]={ "Puts the options back to their defaults: the course map on, the Road camera, grass by course, the usual markers, every rule on.", "" },
    [MC_DONE]={ "Saves everything and returns to the Restroom.", "" } };
static void McDraw(Surf *tmp,const Surf *base,const VcState *s,DWORD now)
{   HDC dc; HFONT title,row,fSm,fMid,old; int i; char t[128];
    memcpy(tmp->bits,base->bits,(size_t)tmp->pitch*tmp->h); SdDarken(tmp,0,0,tmp->w,tmp->h); SdDarken(tmp,8,8,632,472);
    S_GetDC(&tmp->itf,&dc); SetBkMode(dc,TRANSPARENT);
    title=CreateFontA(44,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_IMPACT)); row=CreateFontA(18,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_IMPACT));
    fSm=CreateFontA(13,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_ARIAL)); fMid=CreateFontA(15,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,RrFont(RR_FONT_ARIAL));
    old=(HFONT)SelectObject(dc,title); IcText(dc,18,8,"Game Options",RGB(255,96,40),TA_LEFT|TA_TOP);
    SelectObject(dc,fMid); IcText(dc,20,62,VidHdArtInstalled()?"Widescreen mod installed: widescreen menus, upscaled sprites and clouds are on":"Widescreen mod: not installed - copy the widescreen folder into the game's mod folder",RGB(190,190,215),TA_LEFT|TA_TOP);
    for(i=0;i<MC_ROWS;i++){ int y=McRowY(i), on=(i==s->sel), en=McRowEnabled(i), x=McIndent(i); COLORREF c=!en?RGB(110,110,130):(on?RGB(255,235,80):RGB(235,235,240));
        if(on){ POINT a[3]; a[0].x=x-20; a[0].y=y+4; a[1].x=x-20; a[1].y=y+16; a[2].x=x-10; a[2].y=y+10; IcPoly(dc,a,3,RGB(255,235,80),RGB(255,235,80)); }
        SelectObject(dc,row); IcText(dc,x,y,g_mcLabel[i],c,TA_LEFT|TA_TOP);
        if(i<MC_NVAL){ McValue(i,t,sizeof t); SelectObject(dc,fMid);
            if(on && en){ IcText(dc,MC_VX-18,y+2,"<",RGB(255,235,80),TA_LEFT|TA_TOP); IcText(dc,MC_VX,y+2,t,RGB(255,235,80),TA_LEFT|TA_TOP); { SIZE sz; GetTextExtentPoint32A(dc,t,(int)strlen(t),&sz); IcText(dc,MC_VX+sz.cx+8,y+2,">",RGB(255,235,80),TA_LEFT|TA_TOP); } }
            else IcText(dc,MC_VX,y+2,t,en?RGB(190,230,255):RGB(100,100,120),TA_LEFT|TA_TOP); } }
    SelectObject(dc,fSm); IcBox(dc,18,394,614,48,RGB(16,16,34),RGB(90,90,130),8);
    IcText(dc,28,400,g_mcHelp[s->sel][0],RGB(225,225,240),TA_LEFT|TA_TOP); IcText(dc,28,417,g_mcHelp[s->sel][1],RGB(225,225,240),TA_LEFT|TA_TOP);
    SelectObject(dc,fMid); if(s->msg[0] && now-s->msgT<3500) IcText(dc,18,446,s->msg,RGB(255,200,90),TA_LEFT|TA_TOP);
    SelectObject(dc,fSm); IcText(dc,18,462,"Up/Down: row   Left/Right or Enter: change   F11 / Alt+Enter: window <-> fullscreen   Esc: done",RGB(150,150,175),TA_LEFT|TA_TOP);
    SelectObject(dc,old); DeleteObject(title); DeleteObject(row); DeleteObject(fSm); DeleteObject(fMid); GdiFlush(); }

static int McRowAt(int x,int y){ int i; if(x<0 || x>=632) return -1; for(i=0;i<MC_ROWS;i++){ int yy=McRowY(i); if(y>=yy && y<yy+MC_DY-4) return i; } return -1; }
static int McActivate(VcState *s,int row)   /* 1 = finished */
{   if(row==MC_RESET){ McReset(s); return 0; } if(row==MC_DONE) return 1;
    McAdjust(s,row,1); return 0; }
static int McKeyDown(VcState *s,int vk)
{   if(vk==VK_ESCAPE) return 1;
    if(vk==VK_UP){ s->sel=(s->sel+MC_ROWS-1)%MC_ROWS; return 0; } if(vk==VK_DOWN || vk==VK_TAB){ s->sel=(s->sel+1)%MC_ROWS; return 0; }
    if(vk==VK_LEFT || vk==VK_RIGHT){ McAdjust(s,s->sel,vk==VK_LEFT?-1:1); return 0; }
    if(vk==VK_RETURN || vk==VK_SPACE) return McActivate(s,s->sel);
    return 0; }

/* Restroom > Game Options (options.c rr_RestroomMods): always returns 1 (handled); 0 when the screen cannot be shown */
__declspec(dllexport) int __stdcall RR_ModsConfig(void)
{   Surf *tmp,base; MSG m; VcState s; int done=0, dirty=1, gpuShot=0; Surf *prevModal=g_modalSurf; DWORD lastDraw=0;
    if(!g_primary || !(tmp=NewSurf(g_primary->w,g_primary->h,16))) return 0;
    base=*tmp; base.bits=(BYTE*)malloc((size_t)tmp->pitch*tmp->h); if(!base.bits){ FreeSurf(tmp); return 0; }
    { Surf *keep=g_modalSurf; g_modalSurf=NULL; SdBaseFrame(&base); g_modalSurf=keep; }
    g_modalSurf=tmp; memset(&s,0,sizeof s); LOG("modscfg: open");
    while(!done){
        while(PeekMessageA(&m,NULL,0,0,PM_REMOVE)){
            if(m.message==WM_QUIT){ PostQuitMessage((int)m.wParam); done=1; break; }
            if(m.message==WM_SYSKEYDOWN && m.wParam==VK_RETURN){ VidToggleFullscreen(); dirty=1; continue; }
            if(m.message==WM_KEYDOWN && m.wParam==VK_F11){ VidToggleFullscreen(); dirty=1; continue; }
            if(m.message==WM_KEYDOWN || m.message==WM_SYSKEYDOWN){ if(McKeyDown(&s,(int)m.wParam)) done=1; dirty=1; continue; }
            if(MSG_LDOWN(m) || MSG_RDOWN(m)){ int x, y, r; MsgFramePos(&m,&x,&y); if((r=McRowAt(x,y))>=0){ s.sel=r; if(McActivate(&s,r)) done=1; dirty=1; } continue; }
            if(m.message==WM_MOUSEMOVE){ int x, y, r; MsgFramePos(&m,&x,&y); if(m.wParam==0 && (r=McRowAt(x,y))>=0 && r!=s.sel){ s.sel=r; dirty=1; } continue; }
            if(m.message==WM_KEYUP || m.message==WM_SYSKEYUP || m.message==WM_CHAR || m.message==WM_LBUTTONUP || m.message==WM_RBUTTONUP) continue;
            DispatchMessageA(&m); }
        if(GetTickCount()-lastDraw>250 || SgTickerUp()) dirty=1;
        if(dirty && !done){ McDraw(tmp,&base,&s,GetTickCount()); Present(tmp); dirty=0; lastDraw=GetTickCount();
            { const char *dd=getenv("RR_DUMP_DIR"), *t=getenv("RR_TEST_MODSCFG");
              if(t && dd && *t>='0' && *t<='9'){ char p[MAX_PATH]; int r=atoi(t); if(r>=0 && r<MC_ROWS && s.sel!=r){ s.sel=r; dirty=1; continue; } if(g_dumpGpu[0] && !gpuShot){ gpuShot=1; g_gpuReq=903; dirty=1; continue; } _snprintf(p,sizeof p,"%s\\modscfg.bmp",dd); p[sizeof p-1]=0; DumpBmp(tmp,p); done=1; } } }
        Sleep(15); }
    VidSave(); ModalEatClick();
    g_modalSurf=prevModal; g_lastShown=g_primary; free(base.bits); FreeSurf(tmp);
    if(g_hwnd) InvalidateRect(g_hwnd,NULL,FALSE);
    if(g_primary && !prevModal) Present(g_primary);
    LOG("modscfg: closed"); return 1; }

/* test hook: RR_TEST_MODSCFG_OPEN=1 opens the screen once, 4 s after the start of the time clock (as VcTestHook) */
static void McTestHook(void)
{   static int fired; char *e=getenv("RR_TEST_MODSCFG_OPEN");
    if(fired || !e || !g_primary || !g_clockMode) return; { DWORD fr=(GetTickCount()-g_t0)*30/1000; if(fr<120) return; }
    fired=1; if(getenv("RR_TEST_RIDERCOL")) RR_RiderColours(); else RR_ModsConfig(); }   /* (with RR_TEST_RIDERCOL: straight into Change clothes - its picture, ridercol.inc) */
