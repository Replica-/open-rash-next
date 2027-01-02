/* rrddraw: minimal DirectDraw 1 implementation for Road Rash, presented through SDL3.
 * Replaces ddraw.dll (DDrawCompat / dgVoodoo) - only what the game uses (see analysis\SDL_PLAN.md):
 *   IDirectDraw: CreatePalette CreateSurface GetCaps RestoreDisplayMode SetCooperativeLevel SetDisplayMode (+ Release/GetDisplayMode/WaitForVerticalBlank)
 *   IDirectDrawSurface: Blt BltFast Flip GetAttachedSurface GetDC ReleaseDC IsLost Lock Unlock Restore SetPalette SetColorKey GetSurfaceDesc GetPixelFormat GetCaps
 *   IDirectDrawPalette: SetEntries
 * All surfaces are 8-bit palettized DIB sections (so GetDC/GDI text works on the surface memory directly).
 * Environment:  RR_HEADLESS=1  -> no window output (frames still produced);  RR_DUMP_DIR=<dir> [RR_DUMP_EVERY=n] -> write every n-th presented frame as BMP;
 *               RR_DUMP_ON_FILE=<path> -> whenever that file exists, dump the next frame to <path>.bmp and delete it (lets a test grab a frame on demand).
 */
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <tlhelp32.h>
#include <ddraw.h>
#include <mmsystem.h>
#include <commdlg.h>   /* OPENFILENAMEA only (savedlg.inc): the struct, no comdlg32 import */
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")   /* ShellExecuteA (P = screenshot) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
/* getenv, cached (user, 2026-12-02 "Can you do any optimisations on any course? Fps wise?"): the shim reads its RR_* switches with getenv all over its frame - some
   inside per-piece / per-object loops - and the CRT's getenv takes a lock and compares the name against every variable of the environment each time.  Nothing here
   changes the environment, so each name is looked up once and remembered (a small table, names hashed; a lock only round an insert) */
static char *RrGetenv(const char *name)
{   enum { N = 512 }; static const char *volatile key[N]; static char *val[N]; static volatile LONG lock; unsigned h = 2166136261u; const char *s; int i;
    if (!name) return NULL;
    for (s = name; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
    for (i = 0; i < N; i++) { int j = (int)((h + i) & (N - 1)); const char *k = key[j];
        if (!k) { char *v; while (InterlockedCompareExchange(&lock, 1, 0)) YieldProcessor();
            if (!key[j]) { size_t l = strlen(name) + 1; char *c = (char *)malloc(l); v = getenv(name); if (!c) { InterlockedExchange(&lock, 0); return v; }
                memcpy(c, name, l); val[j] = v; MemoryBarrier(); key[j] = c; InterlockedExchange(&lock, 0); return v; }
            InterlockedExchange(&lock, 0); k = key[j]; }
        if (!strcmp(k, name)) return val[j]; }
    return getenv(name); }
#define getenv RrGetenv

typedef struct Pal { IDirectDrawPalette itf; LONG ref; PALETTEENTRY e[256], g[256]; } Pal;   /* e: shown; g: as the game set it (GetEntries) - they differ only while a race fades in (world3d.inc W3StartPal) */
typedef struct Surf { IDirectDrawSurface itf; LONG ref; int w,h,pitch,bpp,bytes; BYTE *bits; HBITMAP dib; HDC dc; HGDIOBJ oldBmp;
                      int isPrimary, nBack; struct Surf *back[4]; struct Surf *front; Pal *pal; int hasCK; DWORD ckLo,ckHi; } Surf;
typedef struct DD   { IDirectDraw itf; LONG ref; } DD;

static IDirectDrawVtbl ddvt; static IDirectDrawSurfaceVtbl svt; static IDirectDrawPaletteVtbl pvt;
static HWND g_hwnd; static int g_w=640,g_h=480,g_bpp=8; static Surf *g_primary;
/* a window of the game has the focus: its own window or another of this process (the SDL window it draws into) - on the Steam Deck under Proton / Gamescope the
   foreground window need not be the main one (user: "on steam deck i couldnt use the native controls"); every focus-gated input checks this */
static int RrOurFocus(void){ HWND fg=GetForegroundWindow(); DWORD pid=0; if(!g_hwnd) return 0; if(!fg || fg==g_hwnd) return 1; GetWindowThreadProcessId(fg,&pid); return pid==GetCurrentProcessId(); }   /* (no foreground window at all: under Gamescope / Proton that is the normal state - only ever a moment on Windows) */
#include <emmintrin.h>
static int g_hdrOn; static float g_hdrPeak = 3.0f; static HWND g_hdrWnd;   /* (g_hdrWnd: the HDR output's child window - not one of the game's menu windows: winscale.inc, steps.inc) */   /* HDR output (Video Options > HDR, video.ini hdr=1): set once when the renderer is made - on only if the display has HDR switched on; g_hdrPeak = how far above SDR white the 3D picture's highlights may go (hdrout.inc) */
static SDL_Texture *HdrBack(void); static void HdrSnap(void); static void HdrPresent(void); static void HdrMake(void); static int HdrInit(void);   /* (hdrout.inc) */
static SDL_Window *g_win; static SDL_Renderer *g_ren; static SDL_Texture *g_tex; static int g_upNew[3] = { 1, 1, 1 }; static unsigned g_cpRows[4]; static double g_cullN[4];   /* (W3Cull: corners in the stretch, sent; draws; frames) */   /* (UpRows, gpuscene.inc) */ static int g_headless; static int g_quiet; static char g_dumpGpu[MAX_PATH];   /* g_quiet = RR_HEADLESS=2: off-screen, never takes the focus, but renders through the real SDL (GPU) renderer; RR_DUMP_GPU=<dir> then dumps what the renderer drew */
static WNDPROC g_origProc, g_sdlProc; static SDL_FRect g_fullRect={0,0,640,480};   /* the whole frame in logical coordinates: with the stretch scaling mode a NULL destination would not be the whole picture */
static FILE *g_log; static volatile int g_trAll;   /* RR_LOG_PRESENTS: log every surface call for a few race frames */
#define TR(name,s) do{ static int n_; if(g_log && (g_trAll || ((s)->isPrimary && (n_<12 || n_%100==0)))) fprintf(g_log,"%s #%d surf=%dx%d bpp=%d prim=%d",name,n_,(s)->w,(s)->h,(s)->bpp,(s)->isPrimary), fputc(10,g_log), fflush(g_log); n_++; }while(0)
#define LOG(...) do{ if(g_log){ fprintf(g_log,"[%lu] ",GetTickCount()); fprintf(g_log,__VA_ARGS__); fputc(10,g_log); fflush(g_log);} }while(0)
/* frame profiler (test switch RR_PROFILE=1; user, 2026-11-15: "the game runs 50 fps with a lot of stuff off, is there something else taking up high
   cpu? can you profile the game"): wall-clock time per frame in each stage, averaged and logged every 300 presents - game = between two presents (the
   game's own logic and its drawing calls), present = the shim's whole frame, inside it w3 draw = the True 3D frame (live = the live stretch rebuilt,
   grass, extras = cars / hydrants / shadows / lights, render = handing the world to the GPU, sprites = the game's polygons mapped into it), flip =
   SDL_RenderPresent (waiting for the GPU / v-sync).  Works on the Steam Deck through RR_LOG too */
enum { PF_GAME, PF_PRESENT, PF_W3DRAW, PF_LIVE, PF_GRASS, PF_EXTRAS, PF_RENDER, PF_SPRITES, PF_FLIP, PF_BASE, PF_SKY, PF_POLYS, PF_HUD, PF_PANELS, PF_N };
static const char *const g_pfName[PF_N] = { "game", "present", "w3 draw", "live", "grass", "extras", "render", "sprites", "flip", "frame copy", "sky", "game polys", "hud", "panels" };
static double g_pfSum[PF_N], g_pfMax[PF_N], g_pfLastEnd, g_pfFreqMs; static int g_pfOn = -1; static unsigned g_pfFrames;
static double g_pfCur[PF_N]; static FILE *g_pfLog; static int g_pfPiece;   /* (test switch RR_FRAMELOG=<file>: every frame's stages in ms and the camera's piece - frame pacing; g_pfPiece set by world3d.inc) */
static void ProfSlow(LONGLONG t0, LONGLONG t1);   /* (inject.inc) */
static double g_pfSlp, g_pfSlpMax; static int g_pfSlpN;   /* the frame limiter's Sleep(1)s in this frame: how many, their total and longest (QPC ticks; RR_FRAMELOG: late wake-ups of the wait for the next tick) */
static double g_pfGpu[5]; static int g_pfGpuN;   /* GPU milliseconds of the shadow map, the puddle mirror, the world (render3d.h R3_GpuMark) */
static double PfNow(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart; }
#define PF_T0(v) double v = g_pfOn > 0 ? PfNow() : 0
#define PF_ADD(i, v) do { if (g_pfOn > 0) { double d_ = PfNow() - (v); g_pfSum[i] += d_; g_pfCur[i] += d_; if (d_ > g_pfMax[i]) g_pfMax[i] = d_; } } while (0)
static void PfStart(void)   /* start of a present: the game's share since the last one */
{   if (g_pfOn < 0) { LARGE_INTEGER f; const char *fl = getenv("RR_FRAMELOG"); g_pfOn = getenv("RR_PROFILE") != NULL || (fl && *fl); QueryPerformanceFrequency(&f); g_pfFreqMs = (double)f.QuadPart / 1000.0;
        if (fl && *fl && (g_pfLog = fopen(fl, "w")) != NULL) fprintf(g_pfLog, "# frame total_ms game present w3draw live grass extras render sprites flip piece sleeps sleep_ms sleep_max_ms\n"); }
    if (g_pfOn > 0 && g_pfLastEnd > 0) { double d = PfNow() - g_pfLastEnd; g_pfSum[PF_GAME] += d; g_pfCur[PF_GAME] += d; if (d > g_pfMax[PF_GAME]) g_pfMax[PF_GAME] = d; } }
static void PfEnd(void)   /* end of a present: every 300, the averages (and the worst frame) in milliseconds */
{   double t0 = g_pfLastEnd; if (g_pfOn <= 0) return;
    g_pfLastEnd = PfNow();
    static double slow; if (slow <= 0) { const char *e = getenv("RR_SLOWMS"); slow = e ? atof(e) : 20.0; if (slow <= 0) slow = 20.0; }   /* (RR_SLOWMS=<ms>: what counts as a slow frame) */
    if (t0 > 0 && (g_pfCur[PF_GAME] + g_pfCur[PF_PRESENT]) / g_pfFreqMs > slow) ProfSlow((LONGLONG)t0, (LONGLONG)g_pfLastEnd);   /* (a slow frame: the sampling profiler keeps its samples apart, RR_PROFILE=<file> -> <file>.slow) */
    if (g_pfLog) { static unsigned fr; double m = g_pfFreqMs;
        fprintf(g_pfLog, "%u %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %d %d %.2f %.2f\n", fr++, (g_pfCur[PF_GAME] + g_pfCur[PF_PRESENT]) / m, g_pfCur[PF_GAME] / m, g_pfCur[PF_PRESENT] / m, g_pfCur[PF_W3DRAW] / m,
                g_pfCur[PF_LIVE] / m, g_pfCur[PF_GRASS] / m, g_pfCur[PF_EXTRAS] / m, g_pfCur[PF_RENDER] / m, g_pfCur[PF_SPRITES] / m, g_pfCur[PF_FLIP] / m, g_pfPiece, g_pfSlpN, g_pfSlp / m, g_pfSlpMax / m);
        if (!(fr & 255)) fflush(g_pfLog); }
    memset(g_pfCur, 0, sizeof g_pfCur); g_pfSlp = g_pfSlpMax = 0; g_pfSlpN = 0;
    if (++g_pfFrames >= 300) { char t[1400]; int i, n = 0; double all = (g_pfSum[PF_GAME] + g_pfSum[PF_PRESENT]) / g_pfFrames / g_pfFreqMs;
        n += _snprintf(t + n, sizeof t - n, "profile %u frames: %.1f fps |", g_pfFrames, all > 0 ? 1000.0 / all : 0);
        for (i = 0; i < PF_N && n < (int)sizeof t - 40; i++) n += _snprintf(t + n, sizeof t - n, " %s %.2f (max %.1f)", g_pfName[i], g_pfSum[i] / g_pfFrames / g_pfFreqMs, g_pfMax[i] / g_pfFreqMs);
        if (g_cpRows[2]) n += _snprintf(t + n, sizeof t - n, " | rows redone: background %u overlay %u a frame, %u whole", g_cpRows[0] / g_cpRows[2], g_cpRows[1] / g_cpRows[2], g_cpRows[3]); memset(g_cpRows, 0, sizeof g_cpRows);
        if (g_cullN[3] > 0) n += _snprintf(t + n, sizeof t - n, " | world corners %.0f of %.0f in %.0f draws", g_cullN[1] / g_cullN[3], g_cullN[0] / g_cullN[3], g_cullN[2] / g_cullN[3]); memset(g_cullN, 0, sizeof g_cullN);
        if (g_pfGpuN) n += _snprintf(t + n, sizeof t - n, " | GPU shadow map %.2f mirror %.2f world %.2f sprites %.2f upscale %.2f", g_pfGpu[0] / g_pfGpuN, g_pfGpu[1] / g_pfGpuN, g_pfGpu[2] / g_pfGpuN, g_pfGpu[3] / g_pfGpuN, g_pfGpu[4] / g_pfGpuN);
        LOG("%s ms", t); memset(g_pfSum, 0, sizeof g_pfSum); memset(g_pfMax, 0, sizeof g_pfMax); g_pfFrames = 0; memset(g_pfGpu, 0, sizeof g_pfGpu); g_pfGpuN = 0; } }
/* the shim's fonts (user, 2026-11-14: the Steam Deck has no Impact / Bahnschrift - "i want this to support steamdeck"): open-licence fonts shipped in the
   game's fonts folder (data\fonts: Anton for Impact, Arimo - Arial's metrics - for Arial, Barlow Condensed for Bahnschrift; their licences beside them),
   loaded for this process only (FR_PRIVATE) the first time a font is wanted, from fonts\ in the current folder (the game's data) or beside the exe; the same on
   every platform.  RrFont(RR_FONT_x) = the family to ask CreateFont for (the original Windows font when the file is missing) */
enum { RR_FONT_IMPACT, RR_FONT_ARIAL, RR_FONT_BAHN, RR_FONT_BAHN_SEMI, RR_FONT_N };
static const char *RrFont(int k)
{   static const char *const file[RR_FONT_N] = { "Anton-Regular.ttf", "Arimo-Regular.ttf", "BarlowCondensed-Medium.ttf", "BarlowCondensed-SemiBold.ttf" };
    static const char *const fam[RR_FONT_N] = { "Anton", "Arimo", "Barlow Condensed Medium", "Barlow Condensed SemiBold" };
    static const char *const win[RR_FONT_N] = { "Impact", "Arial", "Bahnschrift", "Bahnschrift" };
    static int done, ok[RR_FONT_N];
    if (k < 0 || k >= RR_FONT_N) k = RR_FONT_ARIAL;
    if (!done) { char dir[2][MAX_PATH], p[MAX_PATH], *sl; int d, i; done = 1;
        strcpy(dir[0], "fonts"); GetModuleFileNameA(NULL, dir[1], MAX_PATH); sl = strrchr(dir[1], 0x5C); if (sl) strcpy(sl, "\\fonts"); else strcpy(dir[1], "fonts");
        for (i = 0; i < RR_FONT_N; i++) for (d = 0; d < 2 && !ok[i]; d++) { _snprintf(p, sizeof p - 1, "%s\\%s", dir[d], file[i]); p[sizeof p - 1] = 0; ok[i] = AddFontResourceExA(p, FR_PRIVATE, 0) > 0; }
        if (ok[RR_FONT_ARIAL]) for (d = 0; d < 2; d++) { _snprintf(p, sizeof p - 1, "%s\\Arimo-Bold.ttf", dir[d]); p[sizeof p - 1] = 0; if (AddFontResourceExA(p, FR_PRIVATE, 0) > 0) break; }   /* (Arimo's bold: FW_BOLD) */
        LOG("fonts: Anton %d, Arimo %d, Barlow Condensed %d / %d (0 = the Windows font instead)", ok[0], ok[1], ok[2], ok[3]); }
    return ok[k] ? fam[k] : win[k]; }
static volatile int *g_modePtr=(volatile int*)0x47a660;   /* address of the game-mode variable; the relinked exe tells us the real one (RR_SetModePtr) */
__declspec(dllexport) void __stdcall RR_SetModePtr(volatile int *p){ g_modePtr=p; }
static volatile int *g_framePtr;   /* the game's own frame counter (g_frameCounter: game frames run), set by the converted main loop */
__declspec(dllexport) void __stdcall RR_SetFramePtr(volatile int *p){ g_framePtr=p; }
__declspec(dllexport) void __stdcall RR_DbgLog(const char *s){ LOG("game: %s",s); }   /* debug text from the converted game code (RR_LOG_PRESENTS) */
static volatile LONG g_detOn;   /* set by the script pseudo key DET (inject.inc) */
__declspec(dllexport) int __stdcall RR_DetOn(void){ return g_detOn; }
static volatile LONG g_sceneFlag;   /* set by the game (RR_NoteSceneFrame) every time its 3D frame driver runs */
__declspec(dllexport) void __stdcall RR_NoteSceneFrame(void){ g_sceneFlag=1; }
static unsigned long g_lastSceneF; static volatile DWORD g_lastSceneTick, g_lastPresentTick;
static int g_gf0, g_gfLast; static unsigned long g_raceN; static int g_sceneThis; static unsigned long g_raceFrame0; static unsigned long g_frame; static char g_dumpDir[MAX_PATH]; static int g_dumpEvery; static char g_dumpOnFile[MAX_PATH];

static void MwNoteOpen(const char *rel);   /* menuwide.inc */
static void HsNoteOpen(const char *rel); static void HsDraw(int fw, int fh);   /* hdsky.inc */
static void HhNoteOpen(const char *rel); static void HhSceneBegin(void); static void HhDraw(const Surf *s, const DWORD *lut); static void HhRivalDraw(void); static void HhTextDraw(void);   /* hdhud.inc */
#include "inject.inc"
static void StartController(void); static void IcTestHook(void); static void VcTestHook(void); static void McTestHook(void);
static void StartJukebox(void); static void SgDraw(void); static void ScDraw(void); static void SpDraw(const DWORD *px); static void MpDraw(const DWORD *px); static void StartSongs(void); static int SgTickerUp(void); static void VpTestHook(void);   /* jukebox.inc, musicbox.inc, videoplay.inc */
/* ---------- presentation ---------- */
static int ShBackDraw(const Surf *s, const DWORD *px);   /* shop.inc: Hurt Hardware's picture across the window */
static void ToRGB32(Surf *s, DWORD *out)
{
    PALETTEENTRY black[256]; const PALETTEENTRY *pe; DWORD lut[256]; int i,x,y;
    memset(black,0,sizeof black); pe = s->pal ? s->pal->e : black;
    for (i=0;i<256;i++) lut[i] = 0xFF000000u | ((DWORD)pe[i].peRed<<16) | ((DWORD)pe[i].peGreen<<8) | pe[i].peBlue;
    if (s->bpp==16) {   /* RGB565 */
        for (y=0;y<s->h;y++) for (x=0;x<s->w;x++) { WORD v=*(WORD*)(s->bits+y*s->pitch+x*2); DWORD r=(v>>11)&31,g=(v>>5)&63,b=v&31;
            out[y*s->w+x] = 0xFF000000u | (((r<<3)|(r>>2))<<16) | (((g<<2)|(g>>4))<<8) | ((b<<3)|(b>>2)); }
        return;
    }
    for (y=0;y<s->h;y++) for (x=0;x<s->w;x++) out[y*s->w+x] = lut[s->bits[y*s->pitch+x]];
}
static void DumpBmp(Surf *s, const char *path)
{
    DWORD *px = (DWORD*)malloc((size_t)s->w*s->h*4); BITMAPFILEHEADER fh; BITMAPINFOHEADER ih; FILE *f;
    if (!px) return; ToRGB32(s,px);
    memset(&fh,0,sizeof fh); memset(&ih,0,sizeof ih);
    fh.bfType=0x4D42; fh.bfOffBits=sizeof fh+sizeof ih; fh.bfSize=fh.bfOffBits+s->w*s->h*4;
    ih.biSize=sizeof ih; ih.biWidth=s->w; ih.biHeight=-s->h; ih.biPlanes=1; ih.biBitCount=32; ih.biCompression=BI_RGB;
    f=fopen(path,"wb"); if(f){ fwrite(&fh,sizeof fh,1,f); fwrite(&ih,sizeof ih,1,f); fwrite(px,4,(size_t)s->w*s->h,f); fclose(f); }
    free(px);
    { static int dp=-1; if(dp<0){ char *e=getenv("RR_DUMP_PAL"); dp=(e && *e=='1'); }   /* RR_DUMP_PAL=1: the 8-bit frame's palette next to the dump (<path>.pal, 256 x R,G,B) */
      Pal *pl=s->pal?s->pal:(g_primary?g_primary->pal:NULL);
      if(dp && s->bpp==8 && pl){ char pp[MAX_PATH+8]; int i; _snprintf(pp,sizeof pp-1,"%s.pal",path); pp[sizeof pp-1]=0; f=fopen(pp,"wb"); if(f){ for(i=0;i<256;i++){ fputc(pl->e[i].peRed,f); fputc(pl->e[i].peGreen,f); fputc(pl->e[i].peBlue,f); } fclose(f); } } }
}
static DWORD WINAPI ExitLater(LPVOID p){ Sleep(2500); ExitProcess(0); return 0; }
/* End-of-race screens (results, WINNER!/LOSER!, payout ...) are static: the game presents only when something changes, so "n presents after the race" never reaches 150+.
 * The post-race part of a scripted run therefore ticks on the wall clock instead: pn = 10 ms ticks since the last 3D-scene present ("@post <pn> KEY ..." lines, RR_DUMP_POST=<pn,..> dumps post<pn>.bmp).
 * The race frames before it stay frame-locked/exact; these screens are static, so the timing only decides when the next key is pressed. */
static int SurfBlank(Surf *ls){ if(ls && ls->bits){ const unsigned *q=(const unsigned *)ls->bits; size_t k, n=(size_t)ls->pitch*ls->h/4; for(k=0;k<n;k++) if(q[k]) return 0; } return 1; }
static HWND HangWnd(void){ return g_hwnd; }   /* crashlog.inc HangThread */
static DWORD WINAPI PostThread(LPVOID p)
{   unsigned long pn=0, pending=0; int ended=0; char path[MAX_PATH+16]; (void)p; timeBeginPeriod(1);
    for(;;){ Sleep(10);
        { static int fl=-1; if(fl<0) fl=getenv("RR_SNDFLIP")!=NULL; if(fl && g_raceFrame0 && g_raceN>=100){ HMODULE ds=GetModuleHandleA("rrdsound.dll"); void (__stdcall *rt)(void)=ds?(void(__stdcall*)(void))GetProcAddress(ds,"RR_SndRealtime"):0; if(rt) rt(); } }   /* test switch RR_SNDFLIP=1: a race taken for ended all the time (the sound back to the mixer's thread) */
        if(!(g_raceFrame0 && g_raceN>=100 && g_lastSceneTick && (int)(GetTickCount()-g_lastSceneTick)>400)){ pn=0; pending=0; ended=0; continue; }
        if(!ended){ ended=1; { HMODULE ds=GetModuleHandleA("rrdsound.dll"); void (__stdcall *rt)(void)=ds?(void(__stdcall*)(void))GetProcAddress(ds,"RR_SndRealtime"):0; if(rt) rt(); } LOG("end of race: post-race ticks start"); }
        pn++;
        if(PostTick(pn) && g_dumpDir[0]) pending=pn;                       /* a dump is due ... */
        AcquireSRWLockShared(&g_surfLk); if(pending && g_lastShown && !SurfBlank(g_lastShown)){ sprintf(path,"%s/post%06lu.bmp",g_dumpDir,pending); DumpBmp(g_lastShown,path); pending=0; } ReleaseSRWLockShared(&g_surfLk);   /* ... and is taken as soon as something is on the screen (a fade/load shows black) */
    } }
/* SDL swallows WM_CLOSE (turns it into an SDL event); hand it to the game's own window procedure like DefWindowProc would */
static void PumpSdl(void)
{   SDL_Event ev; while(SDL_PollEvent(&ev)){ if(ev.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED && g_origProc){ CallWindowProcA(g_origProc,g_hwnd,WM_CLOSE,0,0); CreateThread(NULL,0,ExitLater,NULL,0,NULL); } } }
static int ReadPixelsArgb(DWORD *px,int w,int h);   /* SDL3 read-back (defined below) */
#include "detmenu.inc"
static void LsStep(int permille, const char *what);   /* loadscreen.inc: the race start's loading screen */
#include "winscale.inc"
#include <math.h>
#include "../viewer_api.h"   /* viewer.inc (the Course Editor's game viewer): its state, used by gpuscene.inc / world3d.inc */
static RrViewer *g_vw; static int g_vwHold; static float g_vwVp[16]; static SDL_FRect g_vwRect; static int g_vwHaveVp;
static int ViewerOn(void); static double ViewerPiece(void); static void ViewerCamera(float *eye, float *fwd, float *proj, int tw, int th); static void ViewerOverlay(void); static int ViewerSpeed(void);
#include "gpuscene.inc"
#include "whip.inc"   /* the chain poses' whip paths (generated: analysis\shop\whip_find.py) - weapons.inc WpWhipCut / WpWhipLive */
#include "riderlamps.inc"   /* the riders' tail lamps, hardcoded per HiBob sprite (generated: analysis\tools\rider_lamps.ps1 -EmitC) */
#include "world3d.inc"   /* true-3D world of GPU races (after gpuscene.inc: uses its state) */
#include "hdrout.inc"    /* HDR output: the frame drawn as in SDR, turned into linear light when presented */
#include "menuwide.inc"   /* widescreen side strips of the menu pictures */
#include "hdsky.inc"      /* GPU races: HD sky picture instead of the panorama */
#include "hdhud.inc"      /* GPU races: HD dashboard picture */
#include "weather.inc"    /* True 3D races: time of day, weather, the Esc pause panel */
#include "weapons.inc"   /* the riders' weapon drawn as another object (True 3D) */
#include "viewer.inc"    /* the Course Editor's game viewer: the course in the editor's panel with the game's own renderer (RR_VIEWER) */
static void SdTestHook(void); static void MbTestHook(void); static void FrameHashLog(Surf *s); static void StepsHook(void);
/* SDL3: read the current render target back as w x h ARGB8888 into px (pitch w*4); 0 = ok (SDL2's SDL_RenderReadPixels filled a buffer directly) */
static int ReadPixelsArgb(DWORD *px,int w,int h)
{   SDL_Surface *s=SDL_RenderReadPixels(g_ren,NULL), *c; int y, cw, ch;
    if(!s) return -1;
    c=SDL_ConvertSurface(s,SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); if(!c) return -1;
    cw=c->w<w?c->w:w; ch=c->h<h?c->h:h; memset(px,0,(size_t)w*h*4);
    for(y=0;y<ch;y++) memcpy(px+(size_t)y*w,(BYTE*)c->pixels+(size_t)y*c->pitch,(size_t)cw*4);
    SDL_DestroySurface(c); return 0; }
/* menus under Wine / Proton (the Steam Deck): every menu frame also drawn into the window with GDI (user 2026-12-16, the Deck: "in the main menu it flashes white every
   time i change a menu option or push a button ... fix the menu rendering once and for all? even if it does regular buffered drawing").  The game's menu buttons are child
   windows of the game window, so Wine composites its GPU picture (a window with children cannot present directly), and each page / focus change moves them
   (MoveWindow, ui\menu_screen.c) - Wine then shows the window's own GDI pixels there, never drawn: white until the next present (and the picture one push behind).  The GDI
   pixels now hold the frame just drawn, so whatever Wine shows is the menu.  Not on Windows (DWM shows the swap chain).  Test switch RR_GDIMIRROR=1 / 0: always / never */
static int GdiMirrorOn(void)
{   static int on = -1;
    if (on < 0) { const char *e = getenv("RR_GDIMIRROR"); HMODULE nt = GetModuleHandleA("ntdll.dll");
        on = (e && *e) ? *e != '0' : (nt && GetProcAddress(nt, "wine_get_version") != NULL); LOG("menu GDI mirror: %s", on ? "on" : "off"); }
    return on; }
static int ReadPixelsArgb(DWORD *px,int w,int h);
static void GdiMirror(void)   /* (before SDL_RenderPresent: the back buffer read while it still holds the frame) */
{   int w = 0, h = 0; DWORD *px; HDC dc; BITMAPINFO bi;
    if (!g_hwnd || !g_ren) return;
    SDL_SetRenderLogicalPresentation(g_ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);   /* (the whole window, the bars and widescreen strips too) */
    SDL_GetCurrentRenderOutputSize(g_ren, &w, &h);
    if (w > 0 && h > 0 && (px = (DWORD *)malloc((size_t)w * h * 4)) != NULL) {
        if (ReadPixelsArgb(px, w, h) == 0 && (dc = GetDCEx(g_hwnd, NULL, DCX_CACHE)) != NULL) {   /* (not GetDC: the window has WS_CLIPCHILDREN, so nothing was painted under the menu buttons - the user, 2026-12-27, the Deck: "they dont really paint properly") */
            memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
            SetDIBitsToDevice(dc, 0, 0, w, h, 0, 0, 0, h, px, &bi, DIB_RGB_COLORS); ReleaseDC(g_hwnd, dc); }
        free(px); }
    WsApplyRenderer(); }
static int DumpStrips(FILE *f,int w,int h)   /* the output into f, 60 rows at a time: Pacific Highway leaves this 32-bit program no 15 MB in one piece for a 2560x1440 picture */
{   int y, k; static DWORD row[7680];
    for(y=0;y<h;y+=60){ SDL_Rect rc; SDL_Surface *a, *c; rc.x=0; rc.y=y; rc.w=w; rc.h=h-y<60?h-y:60;
        a=SDL_RenderReadPixels(g_ren,&rc); if(!a) return -1; c=SDL_ConvertSurface(a,SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(a); if(!c) return -1;
        for(k=0;k<rc.h;k++){ memset(row,0,sizeof row); if(k<c->h) memcpy(row,(BYTE*)c->pixels+(size_t)k*c->pitch,(size_t)(c->w<w?c->w:w)*4); fwrite(row,4,(size_t)w,f); }
        SDL_DestroySurface(c); }
    return 0; }
static void DumpGpu(unsigned long label)   /* RR_DUMP_GPU: read back the SDL renderer output (the real GPU path) into a BMP */
{   int w=g_w,h=g_h; DWORD *px; char path[MAX_PATH+16]; BITMAPFILEHEADER fh; BITMAPINFOHEADER ih; FILE *f; int full=g_mwDrawn || getenv("RR_DUMP_BARS");   /* RR_DUMP_BARS=1 (tests): always the whole window, bars included */
    if(full) SDL_SetRenderLogicalPresentation(g_ren,0,0,SDL_LOGICAL_PRESENTATION_DISABLED);   /* widescreen menu strips (menuwide.inc): read the bars too */
    LOG("dump gpu %lu",label);   /* (marks the moment in calls.log: what the 3D world logs just before it is this picture) */
    SDL_GetCurrentRenderOutputSize(g_ren,&w,&h);   /* what the window really shows (the whole output, bars included) */
    px=(DWORD*)malloc((size_t)w*h*4);
    if(px && ReadPixelsArgb(px,w,h)!=0){ free(px); px=NULL; }   /* (no room: in strips, below) */
    memset(&fh,0,sizeof fh); memset(&ih,0,sizeof ih); fh.bfType=0x4D42; fh.bfOffBits=sizeof fh+sizeof ih; fh.bfSize=fh.bfOffBits+w*h*4; ih.biSize=sizeof ih; ih.biWidth=w; ih.biHeight=-h; ih.biPlanes=1; ih.biBitCount=32; ih.biCompression=BI_RGB;
    sprintf(path,"%s/gpu%06lu.bmp",g_dumpGpu,label); f=fopen(path,"wb"); if(f){ fwrite(&fh,sizeof fh,1,f); fwrite(&ih,sizeof ih,1,f); if(px) fwrite(px,4,(size_t)w*h,f); else if(w>7680 || DumpStrips(f,w,h)!=0) LOG("DumpGpu: %s",SDL_GetError()); fclose(f); } free(px); if(full) WsApplyRenderer();
    if(getenv("RR_SNDSTEP_HZ")){ static unsigned long (__stdcall *pos)(void); static int looked; static FILE *sf; if(!looked){ HMODULE ds=GetModuleHandleA("rrdsound.dll"); pos=ds?(unsigned long(__stdcall*)(void))GetProcAddress(ds,"RR_SndPos"):0; looked=1; sprintf(path,"%s/sync.txt",g_dumpGpu); sf=fopen(path,"w"); }
        if(sf){ fprintf(sf,"%lu %lu\n",label,pos?pos():0UL); fflush(sf); } } }   /* (a race recorded with its sound: sync.txt = each picture and the WAV's data bytes up to its end) */
/* P = screenshot: what the window shows now (the whole output, HUD + position overlay included) -> <RR_SHOT_DIR or screenshots>\shot_<date>_<time>.png,
   opened in the default image viewer without taking the focus from the game (the game window is brought back after the viewer starts).  Only while
   the game window has the focus; never in tests (headless / scripted).  Uses the key P (Road Rash itself does not bind it by default). */
static void GameNote(const DWORD *px, int w, int h);   /* gamenote.inc */
static volatile __int64 g_pausedQpc;   /* (gamenote.inc: how long the note stood the game still - RR_TakePaused) */
static DWORD WINAPI ShotOpen(LPVOID p)
{   char *path=(char*)p; ShellExecuteA(NULL,"open",path,NULL,NULL,SW_SHOWNOACTIVATE); Sleep(700); if(g_hwnd) SetForegroundWindow(g_hwnd); free(path); return 0; }
static void ShotKey(void)
{   static int was, dirDone; static char dir[MAX_PATH]; int down; DWORD *px; int w=g_w,h=g_h; SDL_Surface *s; char path[MAX_PATH+64]; SYSTEMTIME t;
    {   static int tn; if(!tn && getenv("RR_TESTNOTE") && g_posRoad && *g_posRoad>0x3000){ tn=1; SDL_GetCurrentRenderOutputSize(g_ren,&w,&h);   /* (test switch RR_TESTNOTE=<text>: one note sent by itself, 48 pieces in) */
            if((px=(DWORD*)malloc((size_t)w*h*4))!=NULL){ if(ReadPixelsArgb(px,w,h)==0) GameNote(px,w,h); free(px); } return; } }
    if(g_headless || getenv("RR_SCRIPT") || !RrOurFocus()) { was=0; return; }
    down=(GetAsyncKeyState('P')&0x8000)!=0; if(!down || was){ was=down; return; } was=1;
    if(!dirDone){ char *e=getenv("RR_SHOT_DIR"); strncpy(dir,(e&&*e)?e:"screenshots",MAX_PATH-1); CreateDirectoryA(dir,NULL); dirDone=1; }
    SDL_GetCurrentRenderOutputSize(g_ren,&w,&h);
    if(!(px=(DWORD*)malloc((size_t)w*h*4))) return;
    if(ReadPixelsArgb(px,w,h)!=0){ LOG("screenshot: %s",SDL_GetError()); free(px); return; }
    if(!getenv("RR_PSHOT")){ GameNote(px,w,h); free(px); return; }   /* P = a note for Claude on the picture (gamenote.inc; user, 2026-12-05) - RR_PSHOT=1: the old plain screenshot */
    GetLocalTime(&t); _snprintf(path,sizeof path-1,"%s\\shot_%04d%02d%02d_%02d%02d%02d_%03d.png",dir,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds); path[sizeof path-1]=0;
    if((s=SDL_CreateSurfaceFrom(w,h,SDL_PIXELFORMAT_ARGB8888,px,w*4))!=NULL){
        if(SDL_SavePNG(s,path)){ char *full=(char*)malloc(MAX_PATH+64); HANDLE th; LOG("screenshot: %s",path);
            if(full){ if(!GetFullPathNameA(path,MAX_PATH+64,full,NULL)) strcpy(full,path); if((th=CreateThread(NULL,0,ShotOpen,full,0,NULL))!=NULL) CloseHandle(th); else free(full); } }
        else LOG("screenshot: %s: %s",path,SDL_GetError());
        SDL_DestroySurface(s); }
    free(px); }
/* Video Options > Segment tracker (video.ini segment_tracker, default off; RR_SHOW_POS=1 / 0 overrides): where the camera is on the course, top left during races (on top of everything; after the GPU dump, so dumps never show it):
   <TRUE 3D | GPU PSEUDO 3D> T<track> SEG <road position of the view start in segments, 1/100> X <lateral position>.  The game hands the three variables over at start-up (mainloop.c). */
static volatile int *g_posRoad, *g_posLat, *g_posTrack;
static volatile int *g_posFin;   /* (the game's rr_levelFinPos: every level's finish, road positions - index 1..5, 0 = not met) */
__declspec(dllexport) void __stdcall RR_SetFinishPtr(volatile int *fin){ g_posFin=fin; }
__declspec(dllexport) void __stdcall RR_SetRoadPosPtrs(volatile int *road, volatile int *lat, volatile int *track){ g_posRoad=road; g_posLat=lat; g_posTrack=track; }
#include "gamenote.inc"   /* P: a note for Claude on the game's picture */
static unsigned **g_ringPP; static int *g_ringNP;   /* the game's road ring (src\road\road_ring.h rr_ring / rr_ringN): test switch RR_SHOT_LAYOUT */
__declspec(dllexport) void __stdcall RR_SetRingPtrs(unsigned **ring, int *n){ g_ringPP=ring; g_ringNP=n; }
static int RingLayout(int seg)   /* layout (1 single, 2 split) of the ring's piece at road segment seg; 0 = not in the ring */
{   const int *node=(const int *)(*g_ringPP)[(unsigned)seg & (unsigned)(*g_ringNP-1)];
    if(!node || IsBadReadPtr(node,0x20) || (node[2]>>8)!=seg) return 0;
    return *((const unsigned char *)node+0x1c); }
#include "hdtex.inc"      /* GPU: "slightly upscaled" sprites / textures (uses g_posTrack) */
#include "hdrider.inc"    /* Game Options > HD Rider: the riders from 4x pictures, bright colours, in-between frames (True 3D) */
#include "textup.inc"     /* the game's text replayed at the window's resolution (sharp text) */
/* RR_DEMO_ALL=1 (launch.json "Demo: all tracks, level 5"; the game races every track in turn, src\system\shutdown.c): the game speed, RR_SPEED=<percent>
   to start with (default 300); Up / Down while the window has the focus step it through g_speedSteps.  The race clock runs that much faster
   (src\system\mainloop.c asks RR_GameSpeed).  The demo's throttle is injected and the real Up / Down never reach the race (HookGKS) */
static const int g_speedSteps[] = { 0, 50, 100, 150, 200, 300, 400, 600, 800 }; static int g_speedIdx = -1;   /* (0 = paused: the race loop waits, mainloop.c) */
static void SpeedKey(void);
static int SpeedOn(void){ static int on=-1; if(on<0){ char *e=getenv("RR_DEMO_ALL"); on=(e && *e=='1'); } return on; }
static void SpeedInit(void)
{   int i, want=300, best=0; char *e=getenv("RR_SPEED"); if(g_speedIdx>=0) return; if(e && *e) want=atoi(e);
    for(i=1;i<(int)(sizeof g_speedSteps/sizeof g_speedSteps[0]);i++) if(abs(g_speedSteps[i]-want)<abs(g_speedSteps[best]-want)) best=i;
    g_speedIdx=best; }
/* the Course Editor's AI drive (RR_TESTDRIVE=ai; user, 2026-12-06 "while driving AI mode P should also pause the game. also i should be able to rewind by pushing Down and
   go faster by pushing up"): Up steps the game speed up through g_speedSteps (x1 .. x8, wrapping back to x1 past the top), Down held rewinds (src\system\rewind.c, from
   mainloop.c; the speed back to x1); neither reaches the race (HookGKS).  P's note stands the race still (RR_TakePaused).  Not in tests (headless / scripted) */
static int AiDriveOn(void){ static int on=-1; if(on<0){ char *e=getenv("RR_TESTDRIVE"); on=e && (*e=='a'||*e=='A') && ((!getenv("RR_HEADLESS") && !getenv("RR_SCRIPT")) || getenv("RR_REWINDTEST")); } return on; }
static int RewindTest(void)   /* test switch RR_REWINDTEST=<ms>,<ms>: Down held from that long after the first race scene, for that long */
{   static int t0=-1, at, len; static DWORD first; char *e=getenv("RR_REWINDTEST"); DWORD now;
    if(!e) return 0; if(t0<0){ at=atoi(e); len=strchr(e,',')?atoi(strchr(e,',')+1):3000; t0=0; }
    if(!g_lastSceneTick) return 0; now=GetTickCount(); if(!first) first=now;
    return (int)(now-first)>=at && (int)(now-first)<at+len; }
static int g_aiIdx=2;   /* (x1) */
static void AiKeys(void)
{   static int wu; int u, n=(int)(sizeof g_speedSteps/sizeof g_speedSteps[0]);
    if(!RrOurFocus()){ wu=0; return; }
    u=(GetAsyncKeyState(VK_UP)&0x8000)!=0;
    if(u && !wu){ g_aiIdx=g_aiIdx<n-1?g_aiIdx+1:2; LOG("AI drive speed %d%%",g_speedSteps[g_aiIdx]); }
    if(GetAsyncKeyState(VK_DOWN)&0x8000) g_aiIdx=2;
    wu=u; }
__declspec(dllexport) int __stdcall RR_RewindKey(void){ if(!AiDriveOn()) return -1; if(getenv("RR_REWINDTEST")){ int on=RewindTest(); static int was; if(on!=was){ was=on; LOG("rewind test: Down %s",on?"held":"released"); } return on; } return RrOurFocus() && (GetAsyncKeyState(VK_DOWN)&0x8000) ? 1 : 0; }
__declspec(dllexport) __int64 __stdcall RR_TakePaused(void){ __int64 p=g_pausedQpc; g_pausedQpc=0; return p; }
__declspec(dllexport) int __stdcall RR_GameSpeed(void){ if(ViewerOn()) return ViewerSpeed(); if(AiDriveOn()){ AiKeys(); return g_speedSteps[g_aiIdx]; } if(!SpeedOn()) return 100; SpeedInit(); SpeedKey(); return g_speedSteps[g_speedIdx]; }   /* (the keys are read here too: paused, nothing presents) */
/* Q (demo): stop everything - every other running copy of the game (OpenRash.exe; the tests' stage copies RoadRash.exe, headless runs included) is
   terminated, then this one exits at once */
static void QuitAll(void)
{   HANDLE sn=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); PROCESSENTRY32 pe; DWORD me=GetCurrentProcessId(); int n=0;
    if(sn!=INVALID_HANDLE_VALUE){ pe.dwSize=sizeof pe;
        if(Process32First(sn,&pe)) do { if(pe.th32ProcessID!=me && (!_stricmp(pe.szExeFile,"OpenRash.exe") || !_stricmp(pe.szExeFile,"RoadRash.exe"))){ HANDLE h=OpenProcess(PROCESS_TERMINATE,FALSE,pe.th32ProcessID); if(h){ if(TerminateProcess(h,1)) n++; CloseHandle(h); } } } while(Process32Next(sn,&pe));
        CloseHandle(sn); }
    LOG("Q: quit - %d other game process(es) terminated",n);
    ExitProcess(0); }
static void SpeedKey(void)
{   static int wu, wd; int u, d, n=(int)(sizeof g_speedSteps/sizeof g_speedSteps[0]);
    if(!SpeedOn() || !RrOurFocus()){ wu=wd=0; return; }
    if(GetAsyncKeyState('Q')&0x8000) QuitAll();
    SpeedInit(); u=(GetAsyncKeyState(VK_UP)&0x8000)!=0; d=(GetAsyncKeyState(VK_DOWN)&0x8000)!=0;
    if(u && !wu && g_speedIdx<n-1){ g_speedIdx++; LOG("demo speed %d%%",g_speedSteps[g_speedIdx]); }
    if(d && !wd && g_speedIdx>0){ g_speedIdx--; LOG("demo speed %d%%",g_speedSteps[g_speedIdx]); }
    wu=u; wd=d; }
static void ShowRoadPos(void)
{   static int want=-1; char t[160]; SDL_FRect bg; SDL_BlendMode bm; int r;
    if(want<0){ char *e=getenv("RR_SHOW_POS"); want=(e && *e) ? (*e=='1') : 2; }   /* 2 = no switch: Video Options > Segment tracker decides (it can change at any time) */
    if(!(want==2 ? (g_vid.segpos || SpeedOn() || AiDriveOn()) : (want || SpeedOn() || AiDriveOn())) || !g_posRoad || !g_posLat || !g_posTrack || !g_lastSceneTick || (int)(GetTickCount()-g_lastSceneTick)>500) return;   /* races only: a 3D scene was drawn just now */
    r=*g_posRoad; _snprintf(t,sizeof t,"%s  T%d SEG %d.%02d X %d",g_w3On?"TRUE 3D":"GPU PSEUDO 3D",*g_posTrack,r>>8,(r&255)*100/256,*g_posLat); t[sizeof t-1]=0;
    { const char *mt=g_w3On?W3MeshTag():NULL; if(mt){ size_t l=strlen(t); _snprintf(t+l,sizeof t-l,"  %s",mt); t[sizeof t-1]=0; } }   /* (FIXED / DYNAMIC MESH: a compiled race or built on the fly, world3d.inc) */
    if(g_posFin){ int l, np=0; for(l=1;l<=5;l++) if(g_posFin[l]>0 && r>=g_posFin[l]){ size_t n=strlen(t); _snprintf(t+n,sizeof t-n,"%sL%d",np++?",":"  FINISH PASSED: ",l); } t[sizeof t-1]=0; { static int lastNp=-1; if(np!=lastNp){ lastNp=np; LOG("segment tracker: %s (finishes %d %d %d %d %d)",t,g_posFin[1]>>8,g_posFin[2]>>8,g_posFin[3]>>8,g_posFin[4]>>8,g_posFin[5]>>8); } } }   /* (the levels' finish lines behind the player - user, 2026-11-30) */
    if(AiDriveOn()){ int sp=g_speedSteps[g_aiIdx]; size_t l=strlen(t); _snprintf(t+l,sizeof t-l,"  %s x%d.%d (Up faster, hold Down rewind, P note)",RR_RewindKey()>0?"REWIND":"SPEED",sp/100,sp%100/10); t[sizeof t-1]=0; }
    else if(SpeedOn()){ int sp=RR_GameSpeed(); size_t l=strlen(t); _snprintf(t+l,sizeof t-l,"  SPEED x%d.%d (Up/Down, Q quit)",sp/100,sp%100/10); t[sizeof t-1]=0; }
    bg.x=4; bg.y=4; bg.w=(float)strlen(t)*8+8; bg.h=14;
    SDL_GetRenderDrawBlendMode(g_ren,&bm); SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_ren,0,0,0,140); SDL_RenderFillRect(g_ren,&bg);
    SDL_SetRenderDrawColor(g_ren,90,255,90,255); SDL_RenderDebugText(g_ren,bg.x+4,bg.y+3,t);
    SDL_SetRenderDrawBlendMode(g_ren,bm); }
static volatile LONG g_vpPlaying;   /* (below) */
/* top left while the 3D shaders are compiled (user 2026-12-25 "Can you show shaders loading top left corner"): the first start, or the first after an update that changed them (render3d.h
   R3_Warm) - on the menus, the videos and the race's loading screen, gone when they are done.  The menus present only on a change: the thread asks for a repaint at each step */
static void ShaderTell(void) { if (g_hwnd && !g_vpPlaying && GetTickCount() - g_lastSceneTick > 250) InvalidateRect(g_hwnd, NULL, FALSE); }
static void ShaderNote(void)
{   int at = (int)r3_warmAt, ow = 0, oh = 0, lw = 0, lh = 0, px, w = 0, h = 0; char t[48]; SDL_RendererLogicalPresentation lm = SDL_LOGICAL_PRESENTATION_DISABLED; SDL_BlendMode bm; SDL_FRect r; SDL_Color c = { 235, 235, 240, 255 };
    if (!at || !r3_warmNew || !g_ren) return;
    _snprintf(t, sizeof t - 1, "Preparing shaders  %d of %d", at, R3_NWARM); t[sizeof t - 1] = 0;
    SDL_GetRenderLogicalPresentation(g_ren, &lw, &lh, &lm); if (lm != SDL_LOGICAL_PRESENTATION_DISABLED) SDL_SetRenderLogicalPresentation(g_ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_GetCurrentRenderOutputSize(g_ren, &ow, &oh); px = oh / 45; if (px < 12) px = 12;
    if (oh > 0 && HudTextTex(t, px, RR_FONT_ARIAL, &w, &h)) {
        SDL_GetRenderDrawBlendMode(g_ren, &bm); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        r.x = r.y = px * 0.5f; r.w = w + px * 1.0f; r.h = h + px * 0.5f; SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 150); SDL_RenderFillRect(g_ren, &r);
        r.y += r.h; r.h = px / 8.0f + 1; r.w *= (at - 1) / (float)R3_NWARM; SDL_SetRenderDrawColor(g_ren, 255, 120, 40, 255); SDL_RenderFillRect(g_ren, &r);   /* how far */
        HudText(px * 1.0f, px * 0.75f, t, px, RR_FONT_ARIAL, c, 0);
        SDL_SetRenderDrawBlendMode(g_ren, bm); }
    if (lm != SDL_LOGICAL_PRESENTATION_DISABLED) SDL_SetRenderLogicalPresentation(g_ren, lw, lh, lm); }
static volatile LONG g_vpPlaying;   /* a video is on screen (videoplay.inc): nothing else presents (the game's WM_PAINT repaints drew the menu over it) */
static void HrMenuPaint(void);   /* (hdrider.inc) */
/* The menus drawn all the time, changed or not (user 2026-12-30: "render it despite no changes").  The game draws a menu only from WM_PAINT - when something changed - and that
   went wrong more than once: one push behind on the Steam Deck when composited, and no picture at all once another window covered the client area (the HDR output's child
   window: the game window has WS_CLIPCHILDREN, so nothing of it was ever invalid).  A thread asks for a paint whenever the game has presented nothing for 100 ms (the rate the test clock has always used) while no race or video is on screen -
   RDW_INTERNALPAINT: a WM_PAINT whatever the update region.  Not in scripted test runs (they paint by their own clocks) unless RR_MENUTICK=1; RR_MENUTICK=0 never */
static DWORD WINAPI MenuTickThread(LPVOID p)
{   int ms = (int)(INT_PTR)p;
    for (;;) { Sleep(ms);
        if (!g_hwnd || g_detOn || g_vpPlaying || IsIconic(g_hwnd)) continue;
        if (g_lastSceneTick && (int)(GetTickCount() - g_lastSceneTick) < 400) continue;   /* (a race: it presents every frame itself) */
        if ((int)(GetTickCount() - g_lastPresentTick) < ms) continue;   /* (only when the game itself has drawn nothing for that long: a paint asked for every 16 ms came before
                                                                             every WM_TIMER - the game's own clocks stood still, the menu frozen on its first picture, keys dead; 2026-12-30) */
        RedrawWindow(g_hwnd, NULL, NULL, RDW_INVALIDATE | RDW_INTERNALPAINT | RDW_NOCHILDREN | RDW_NOERASE); }
    return 0; }
static void StartMenuTick(void)
{   const char *e = getenv("RR_MENUTICK"); static int on;
    if (on || (e ? *e != '1' : (getenv("RR_HEADLESS") || getenv("RR_STEPS") || getenv("RR_CLOCK") || getenv("RR_DETERMINISTIC")))) return;
    on = 1; CreateThread(NULL, 0, MenuTickThread, (LPVOID)(INT_PTR)100, 0, NULL); LOG("menu tick started"); }

static void Present(Surf *s)
{
    if (g_vpPlaying) return;
    HrMenuPaint();   /* (the player's pictures in new colours, painted behind the menus) */
    PfStart(); PF_T0(pfT);   /* (RR_PROFILE: the frame's stages) */
    DWORD *px; char path[MAX_PATH+16]; int gpuDump=0, hold; if(g_modalSurf && s!=g_modalSurf) return; g_frame++; g_lastPresentTick=GetTickCount(); g_lastShown=s;
    { static int on=-1; static DWORD t0; static unsigned long f0; if(on<0) on=getenv("RR_PRESENT_RATE")!=NULL;   /* test switch RR_PRESENT_RATE=1: presents per second in the log (speed checks) */
      if(on){ DWORD t=GetTickCount(); if(!t0){ t0=t; f0=g_frame; } else if(t-t0>=1000){ LOG("presents: %lu per s",g_frame-f0); t0=t; f0=g_frame; } } }
    { static char *tkp; static int tkinit; if(!tkinit){ tkinit=1; tkp=getenv("RR_TRACK"); } if(tkp && *tkp && !IsBadWritePtr((void*)0x4a603f,1)) *(volatile BYTE*)0x4a603f=(BYTE)atoi(tkp); }
    { static int lastMode=-99; volatile int *pm=g_modePtr; if(!IsBadReadPtr((void*)pm,4) && *pm!=lastMode){ lastMode=*pm; LOG("game mode -> %d at present #%lu",lastMode,g_frame); { char *tk=getenv("RR_TRACK"); if(tk && *tk && !IsBadWritePtr((void*)0x4a603f,1)){ *(volatile BYTE*)0x4a603f=(BYTE)atoi(tk); LOG("RR_TRACK=%s written to 0x4a603f",tk); } }
          if(lastMode==1) g_raceFrame0=g_frame; } if(g_raceFrame0 && g_frame>=g_raceFrame0+60){ char *sn=getenv("RR_SNAP"); static int snapped; if(sn && !snapped){ FILE *sf=fopen(sn,"wb"); snapped=1; if(sf){ DWORD a; for(a=0x47a000;a<0x4ea000;a+=0x1000){ static BYTE zero[0x1000]; fwrite(IsBadReadPtr((void*)a,0x1000)?zero:(void*)a,1,0x1000,sf); } fclose(sf); LOG("snapshot written"); } } } }
    /* race frames are counted in presents that drew the 3D scene (g_sceneFlag): extra presents caused by WM_PAINT / palette fades etc. happen at wall-clock moments and must not shift the race clock */
    { static int lp=-1; if(lp<0){ char *e=getenv("RR_LOG_PRESENTS"); lp=(e && *e=='1'); } if(lp && g_detOn) LOG("present #%lu scene=%d gameframe=%d",g_frame,g_sceneFlag,g_framePtr?*g_framePtr:-1); if(lp) g_trAll=(g_detOn && g_raceFrame0 && g_framePtr && *g_framePtr>=g_gf0+30 && *g_framePtr<g_gf0+33); }
    { int scene=g_sceneFlag; g_sceneThis=scene; if (g_detOn && !g_raceFrame0 && scene) { g_raceFrame0=g_frame; g_raceN=0; g_gf0=g_framePtr?*g_framePtr:0; g_gfLast=g_gf0-1; LOG("DET: race frame 0 = present #%lu (first 3D scene, game frame %d)",g_frame,g_gf0); MmKillMenuTimer(); }
      else if (g_raceFrame0 && scene) { /* race clock = the game's own frame counter: a scene drawn twice for the same game frame (repaint) is ignored */ int gf=g_framePtr?*g_framePtr:(int)(g_raceN+1+g_gf0); if (gf==g_gfLast) g_sceneThis=0; else { g_gfLast=gf; g_raceN=(unsigned long)(gf-g_gf0); } } }
    g_sceneFlag=0;
    if (g_detOn && g_raceFrame0 && g_sceneThis) { static void (__stdcall *sndStep)(void); static int looked; if(!looked){ HMODULE ds=GetModuleHandleA("rrdsound.dll"); sndStep=ds?(void(__stdcall*)(void))GetProcAddress(ds,"RR_SndStep"):0; looked=1; } if(sndStep) sndStep(); }   /* deterministic audio clock: see rrdsound.c */
    SdTestHook(); MbTestHook(); IcTestHook(); VcTestHook(); McTestHook(); VpTestHook();
    if (g_raceFrame0 && g_sceneThis) FrameHashLog(s);
    if (g_raceFrame0 && g_sceneThis && RaceTick(g_raceN) && g_dumpDir[0]) { sprintf(path,"%s/race%06lu.bmp",g_dumpDir,g_raceN); DumpBmp(s,path); gpuDump=1; }
    {   /* test switch RR_SHOT_SEGS=<seg>,<seg>,... (ascending, with RR_DUMP_DIR): the race frame on which the view first reaches each road segment (the RR_SHOW_POS
           "SEG") -> seg<n>.bmp (+ the GPU picture with RR_DUMP_GPU); analysis\fork_shots.ps1 */
        static int segs[400], ns=-1, next; char *e;
        if(ns<0){ ns=0; if((e=getenv("RR_SHOT_SEGS"))!=NULL) while(*e && ns<400){ segs[ns++]=atoi(e); while(*e && *e!=',') e++; if(*e==',') e++; } }
        while(next<ns && g_sceneThis && g_raceFrame0 && g_posRoad && g_dumpDir[0] && (*g_posRoad>>8)>=segs[next]){
            if((*g_posRoad>>8)<segs[next]+40){ sprintf(path,"%s/seg%05d.bmp",g_dumpDir,segs[next]); DumpBmp(s,path); gpuDump=1; LOG("shot seg %d at race frame %lu",segs[next],g_raceN); }
            next++; } }
    {   /* test switch RR_SHOT_BIKEALONE=1 (with RR_DUMP_DIR): the player's bike left lying (hdrider.inc) -> alone<frame>.bmp (+ GPU), at most 6, 45 frames apart */
        static unsigned long lastA; static int nA;
        if (g_hrAloneShot && g_dumpDir[0] && nA < 6 && (!lastA || g_raceN - lastA > 45)) { sprintf(path,"%s/alone%06lu.bmp",g_dumpDir,g_raceN); DumpBmp(s,path); gpuDump=1; lastA=g_raceN; nA++; LOG("shot bike alone at race frame %lu",g_raceN); }
        g_hrAloneShot = 0; }
    {   /* test switch RR_SHOT_LAYOUT=<n> (with RR_DUMP_DIR): pictures at the game's own forks / joins, wherever the rider goes (road B has its own length).  The
           road ring (RR_SetRingPtrs) is looked up n pieces ahead of the view: when its layout there changes 1 -> 2 (a fork, F) or 2 -> 1 (a join, J) the frame is
           saved as ev<segment of the change><F|J>_before.bmp, and ev<..>_after.bmp once the view is n pieces past it.  NB on road B the game's ring is single
           mid-split and split again near the join, so B gives extra J / F pairs - analysis\fork_shots.ps1 picks the right ones */
        static int m=-1, prevA=-1, pseg[32], pkind[32], np; char *e;
        if(m<0){ m=(e=getenv("RR_SHOT_LAYOUT"))!=NULL?atoi(e):0; if(m<0) m=0; }
        if(m>0 && g_sceneThis && g_raceFrame0 && g_posRoad && g_ringPP && g_ringNP && *g_ringPP && *g_ringNP>0 && g_dumpDir[0]){
            int p=*g_posRoad>>8, la=RingLayout(p+m), i;
            if(prevA>0 && la>0 && la!=prevA && np<32){ int seg=p+m; char kind=la==2?'F':'J'; sprintf(path,"%s/ev%05d%c_before.bmp",g_dumpDir,seg,kind); DumpBmp(s,path); gpuDump=1; pseg[np]=seg; pkind[np]=kind; np++; LOG("shot %c at %d (view %d)",kind,seg,p); }
            if(la>0) prevA=la;
            for(i=0;i<np;i++) if(pseg[i]>0 && p>=pseg[i]+m){ sprintf(path,"%s/ev%05d%c_after.bmp",g_dumpDir,pseg[i],pkind[i]); DumpBmp(s,path); gpuDump=1; LOG("shot %c after %d (view %d)",pkind[i],pseg[i],p); pseg[i]=-pseg[i]; } } }
    if (g_sceneThis) { g_lastSceneF=g_frame; g_lastSceneTick=GetTickCount(); }   /* end-of-race screens are static (few presents): PostThread below ticks them on the wall clock */
    if (!g_clockMode && ScriptTick(g_frame) && g_dumpDir[0]) { sprintf(path,"%s/at%06lu.bmp",g_dumpDir,g_frame); DumpBmp(s,path); gpuDump=1; }
    if (g_dumpDir[0] && g_dumpEvery>0 && g_frame % g_dumpEvery == 0){ sprintf(path,"%s\\f%06lu.bmp",g_dumpDir,g_frame); DumpBmp(s,path); }
    if (g_dumpOnFile[0] && GetFileAttributesA(g_dumpOnFile)!=INVALID_FILE_ATTRIBUTES){ sprintf(path,"%s.bmp",g_dumpOnFile); DumpBmp(s,path); DeleteFileA(g_dumpOnFile); }
    if (g_headless || !g_ren || !g_tex) return;
    hold=W3StartHold();   /* a race about to fade in: drawn (the HD sky's first picture has holes) but not shown - the loading screen stays up (world3d.inc) */
    WinFit();
    int plain = 0;   /* (a plain frame - a menu: shown twice below) */
    if (!GpuCompose(s)) {   /* GPU race: background + GPU world + overlay (gpuscene.inc) */
    plain = 1; px=(DWORD*)malloc((size_t)s->w*s->h*4); if(!px) return; { Surf *v=TxClean(s); ToRGB32(v?v:s,px); }   /* (the shown copy without the text TxDraw draws sharp) */
    SDL_UpdateTexture(g_tex,NULL,px,s->w*4); g_upNew[0]=1;
    SDL_SetRenderDrawColor(g_ren,0,0,0,255); SDL_RenderClear(g_ren); SDL_RenderTexture(g_ren,g_tex,NULL,&g_fullRect); if(!ShBackDraw(s,px)) MwDraw(px); SpDraw(px); MpDraw(px); free(px); TxDraw(s); ScDraw(); }   /* (black bars: the draw colour is whatever an overlay last set) */
    { static int shot=-1; if(shot<0){ char *e=getenv("RR_SONGS_SHOT"); shot=(e && *e=='1'); } if(shot) SgDraw(); }   /* test switch RR_SONGS_SHOT=1: the ticker before the dumps (pictures of it) */
    { static long r0=-2, r1=0, rs=1; if(r0==-2){ char *e=getenv("RR_DUMP_GPU_RANGE"); r0=-1; if(e) sscanf(e,"%ld %ld %ld",&r0,&r1,&rs); if(rs<1) rs=1; } if(r0>=0 && (long)g_frame>=r0 && (long)g_frame<=r1 && ((long)g_frame-r0)%rs==0) gpuDump=1; }   /* (test switch RR_DUMP_GPU_RANGE="<from> <to> [<step>]" + RR_DUMP_GPU: every (step'th) frame between) */
    { static int pq[24], pn=-1, pi; if(pn<0){ const char *e=getenv("RR_DUMP_PIECES"); pn=0; while(e && *e && pn<24){ pq[pn++]=atoi(e); e=strchr(e,','); if(e) e++; } } if(pi<pn && g_sceneThis && g_pfPiece>=pq[pi]){ LOG("dump piece %d (wanted %d) frame %ld", g_pfPiece, pq[pi], (long)g_frame); while(pi<pn && g_pfPiece>=pq[pi]) pi++; gpuDump=1; } }   /* (test switch RR_DUMP_PIECES="<k>,<k>.." + RR_DUMP_GPU: the picture as the camera gets to each of those pieces) */
    if (g_dumpGpu[0] && !g_sceneThis && !g_inRace && getenv("RR_SHADER_DIR")) ShaderNote();   /* (its test: in the pictures too) */
    if (g_hrReactShot) { g_hrReactShot = 0; gpuDump = 1; }   /* (test switch RR_REACTSHOT=<n>: the frames of the first n block reactions - hdrider.inc) */
    if (g_dumpGpu[0]){ if(gpuDump) DumpGpu(g_frame); else if(g_gpuReq){ unsigned long q=g_gpuReq; g_gpuReq=0; DumpGpu(q); } }   /* what the renderer drew (before the buffer flip) */
    { static int shot2=-1; if(shot2<0){ char *e=getenv("RR_SONGS_SHOT"); shot2=(e && *e=='1'); } if(!shot2) SgDraw(); }   /* "now playing" ticker of the song player (musicbox.inc; after the test dumps) */
    ShowRoadPos(); if (!g_sceneThis && !g_inRace) ShaderNote();
    ShotKey();   /* P = screenshot (after the overlay: the shot shows the position) */
    SpeedKey();   /* RR_DEMO_ALL: Up / Down = game speed */
    {   /* test switch RR_SYNC_MARK=1 (audio / video sync of a recording, analysis\rec\rec_sync_test.ps1): the first 100 ms of every even wall-clock second the whole
           picture is white; the dsound shim mixes a 1 kHz beep into the recorded mix at the same moments */
        static int mark=-1; if(mark<0){ char *e=getenv("RR_SYNC_MARK"); mark=(e && *e=='1'); }
        if(mark){ FILETIME ft; unsigned long long ms; GetSystemTimePreciseAsFileTime(&ft); ms=((((unsigned long long)ft.dwHighDateTime<<32)|ft.dwLowDateTime)/10000ULL)%2000ULL;
            if(ms<100){ SDL_SetRenderDrawColor(g_ren,255,255,255,255); SDL_RenderFillRect(g_ren,NULL); } } }
    if (plain && !hold && !g_sceneThis && !g_inRace && GdiMirrorOn()) GdiMirror();   /* (a menu under Wine: its GDI pixels the same picture - no white flash) */
    { PF_T0(pfF); if(!hold) HdrPresent(); PF_ADD(PF_FLIP, pfF); } PF_ADD(PF_PRESENT, pfT); PfEnd();
    /* a menu frame presented a second time (user 2026-12-16, the Steam Deck: "when not in exclusive fullscreen, the menu options doesnt render properly or seems to always be behind
       by one button push"): the game's menus present only when something changes, and composited (borderless / window under Proton) the last present can stay unshown until the
       next one - one push behind.  The same picture drawn and presented again pushes it out.  Not in races (they present every frame).  RR_ONEPRESENT=1 once only */
    {   static int one = -1; if (one < 0) one = getenv("RR_ONEPRESENT") != NULL;
        if (plain && !hold && !one && !g_sceneThis && !g_inRace) { DWORD *q = (DWORD*)malloc((size_t)s->w*s->h*4);
            if (q) { Surf *v=TxClean(s); ToRGB32(v?v:s,q); SDL_UpdateTexture(g_tex,NULL,q,s->w*4); g_upNew[0]=1;
                SDL_SetRenderDrawColor(g_ren,0,0,0,255); SDL_RenderClear(g_ren); SDL_RenderTexture(g_ren,g_tex,NULL,&g_fullRect); if(!ShBackDraw(s,q)) MwDraw(q); SpDraw(q); MpDraw(q); free(q); TxDraw(s); ScDraw(); SgDraw(); ShowRoadPos(); ShaderNote();   /* (MpDraw too: the sharp gang symbols were on the first present only - user 2026-12-21 "the symbols are still flickering") */
                { static int d2 = -1; if (d2 < 0) { const char *e = getenv("RR_DUMP2"); d2 = e ? atoi(e) : 0; } if (d2 > 0 && g_dumpGpu[0]) { DumpGpu(7000 + d2); d2--; } }   /* (test switch RR_DUMP2=<n> + RR_DUMP_GPU: the second present's picture of the next n menu frames, gpu007xxx.bmp) */
                HdrPresent(); } } }
    /* no SDL_PollEvent here: SDL's pump steals the game's WM_KEYDOWN messages (it polls them with PeekMessage) */
}
static void InstallTrace(void);
static void PcAfterVidLoad(void);   /* playercfg.inc: a save loaded before video.ini was read */
static void InitVideo(void)
{
    char *e; g_headless = (e=getenv("RR_HEADLESS")) && *e=='1'; g_quiet = (e && *e=='2'); if(g_quiet) g_headless=1; if((e=getenv("RR_DUMP_GPU"))){ strncpy(g_dumpGpu,e,MAX_PATH-1); CreateDirectoryA(g_dumpGpu,NULL); }
    if ((e=getenv("RR_DUMP_DIR"))) { strncpy(g_dumpDir,e,MAX_PATH-1); CreateDirectoryA(g_dumpDir,NULL); g_dumpEvery = (e=getenv("RR_DUMP_EVERY")) ? atoi(e) : 1; }
    if ((e=getenv("RR_DUMP_ON_FILE"))) strncpy(g_dumpOnFile,e,MAX_PATH-1);
    InstallTrace(); StartClock(); StartProfiler(); StartJukebox(); StartSongs(); StartMenuTick();
    if (g_headless && g_hwnd) {   /* headless: window far off-screen, tool window (no taskbar), and made the thread-active/focus window so the game sees focus (GetFocus) without stealing the real focus */
        const int shown=getenv("RR_EXTRACT")==NULL;   /* (the course extractor stays hidden: startup.c) */
        SetWindowLongA(g_hwnd,GWL_STYLE,shown?WS_POPUP|WS_VISIBLE:WS_POPUP);
        SetWindowLongA(g_hwnd,GWL_EXSTYLE,(getenv("RR_QUIET_RECORD")?0:WS_EX_TOOLWINDOW)|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT); SetLayeredWindowAttributes(g_hwnd,0,0,LWA_ALPHA);   /* (test switch
            RR_QUIET_RECORD=1: no tool window - OBS lists only normal windows; its Game Capture takes the frames from Direct3D: analysis\rec\rec_obs_test.ps1) */
        SetWindowPos(g_hwnd,HWND_BOTTOM,0,0,g_w,g_h,SWP_NOACTIVATE|(shown?SWP_SHOWWINDOW:0)|SWP_FRAMECHANGED); SetActiveWindow(g_hwnd); SetFocus(g_hwnd);
        SendMessageA(g_hwnd,WM_ACTIVATEAPP,TRUE,(LPARAM)GetCurrentThreadId()); SendMessageA(g_hwnd,WM_ACTIVATE,WA_ACTIVE,0); SendMessageA(g_hwnd,WM_SETFOCUS,0,0); }   /* fake app activation: the game skips its credits when it is not the active app */
    if (g_quiet && g_hwnd) { g_headless=0;   /* quiet GPU mode: keep the off-screen no-activate window, but go on to create the SDL renderer */
        {   int qw=0, qh=720; if ((e=getenv("RR_QUIET_SIZE"))) { if (sscanf(e,"%dx%d",&qw,&qh)!=2 || qh<240 || qh>4320) qh=720; }
            qw=(qh*16/9+1)&~1; SetWindowPos(g_hwnd,HWND_BOTTOM,0,0,qw,qh,SWP_NOACTIVATE); } }   /* test switch: the renderer's output height (e.g. 1080 to check the GPU renderer at a high resolution) - its width
                                                                                                    always 16:9: tests are widescreen only (user, 2026-12-07 "you should only be testing in widescreen please make it mandatory") */
    else if (g_headless || !g_hwnd) { PcAfterVidLoad(); return; }
    VidGfxPreset(VidOnDeck());   /* the True 3D detail defaults (High, or Steam Deck on a Deck) - quiet / test runs too, which read no video.ini */
    { char *wm=getenv("RR_WINDOW"); g_vidLegacy=(wm && *wm); if(g_quiet || g_vidLegacy) { g_vidPersist=0; if(getenv("RR_VIDEOINI")) { int sc0=g_vid.scale; VidLoad(); g_vid.scale=sc0; } } else { VidLoad(); VidApply();
        if(GdiMirrorOn()){ RECT r; HDC d=GetDCEx(g_hwnd,NULL,DCX_CACHE); if(d){ GetClientRect(g_hwnd,&r); PatBlt(d,0,0,r.right,r.bottom,BLACKNESS); ReleaseDC(g_hwnd,d); } } }   /* (Wine: white until the first picture) */   /* (test switch RR_VIDEOINI=<file>: a headless run with those detail settings - a player's video.ini; window and menu scale left as the test has them) */ PcAfterVidLoad(); if((e=getenv("RR_MENUSCALE")) && *e) g_vid.scale=VidClamp(atoi(e),VS_ASPECT,VS_WIDE); if((e=getenv("RR_FILTER")) && *e) g_vid.filter=*e==49; }   /* RR_MENUSCALE / RR_FILTER: tests; video.ini + Restroom > Video Options (winscale.inc); RR_WINDOW keeps the plain fixed window below */
    if (!g_quiet && g_vidLegacy) {   /* make the game window a normal 640x480 client-area window */
        char *wm=getenv("RR_WINDOW"); int popup=(wm && !_stricmp(wm,"popup")); RECT r; DWORD st=popup ? (WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN|WS_CLIPSIBLINGS) : (WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_THICKFRAME|WS_VISIBLE|WS_CLIPCHILDREN|WS_CLIPSIBLINGS);   /* default: a normal movable window (GetWindowRect is translated, see inject.inc); RR_WINDOW=popup: borderless at (0,0) */
        r.left=0; r.top=0; r.right=g_w; r.bottom=g_h;
        SetWindowLongA(g_hwnd,GWL_STYLE,st); SetWindowLongA(g_hwnd,GWL_EXSTYLE,0); AdjustWindowRect(&r,st,FALSE);
        SetWindowPos(g_hwnd,HWND_NOTOPMOST,popup?0:80,popup?0:60,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_SHOWWINDOW);
    }
    MiHookOn();   /* (the mouse against the keys in the menus: winscale.inc) */
    SetClassLongPtrA(g_hwnd,GCLP_HBRBACKGROUND,(LONG_PTR)GetStockObject(NULL_BRUSH));   /* the game invalidates with erase=TRUE: do not paint black over the presented frame */
    if (!SDL_Init(SDL_INIT_VIDEO)) { LOG("SDL_Init: %s",SDL_GetError()); g_headless=1; return; }
    g_origProc=(WNDPROC)GetWindowLongPtrA(g_hwnd,GWLP_WNDPROC);
    {   /* SDL3: wrap the game's own window (SDL2's SDL_CreateWindowFrom) */
        SDL_PropertiesID p=SDL_CreateProperties();
        SDL_SetPointerProperty(p,SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER,(void*)g_hwnd);
        g_win=SDL_CreateWindowWithProperties(p); SDL_DestroyProperties(p); }
    if(!g_win){ LOG("SDL window: %s",SDL_GetError()); g_headless=1; return; }
    /* SDL subclasses the window and swallows WM_PAINT / WM_CLOSE (the game redraws its menus from WM_PAINT): give the game its own window procedure back, SDL only renders.
       SDL3 learns the window's size and position only in its own procedure, so WinProc hands those messages to it (g_sdlProc, which then calls the game's) */
    g_sdlProc=(WNDPROC)GetWindowLongPtrA(g_hwnd,GWLP_WNDPROC); if(g_sdlProc==g_origProc) g_sdlProc=NULL;
    if (g_origProc) SetWindowLongPtrA(g_hwnd,GWLP_WNDPROC,(g_quiet && !getenv("RR_QUIET_WINPROC"))?(LONG_PTR)g_origProc:(LONG_PTR)WinProc);   /* (test switch RR_QUIET_WINPROC=1: a quiet run with the real window's procedure) */
    /* Direct3D 11 only: every race is True 3D (world3d.inc, render3d.h on the renderer's own device) */
    g_ren = SDL_CreateRenderer(g_win,"direct3d11");
    if (g_ren) {   /* HDR (Video Options > HDR; test switch RR_HDR=1 / 0; hdrout.inc): only when the display has HDR on - never in a quiet test run unless RR_HDR=1 asks.  Before the logical
                      presentation below: it belongs to the frame picture then */
        const char *eh = getenv("RR_HDR"); int want = eh && *eh ? *eh == '1' : (g_vid.hdr && !g_quiet), has = SDL_GetBooleanProperty(SDL_GetDisplayProperties(SDL_GetDisplayForWindow(g_win)), SDL_PROP_DISPLAY_HDR_ENABLED_BOOLEAN, false);
        /* not under Wine / Proton: the HDR picture is a child window there that Wine copies over by hand and gamescope shows in turn with the game window - black every other frame in the menus, two processor cores
           busy (user 2027-01-02, the Steam Deck: "the menus they were flickering and fps was bad"; Steam gives its games DXVK_HDR=1 on a Deck OLED).  RR_HDR=1 still asks for it */
        if (want && has && !(eh && *eh) && GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version")) { LOG("hdr: not under Wine - SDR"); want = 0; }
        if (want && has) { if (HdrInit()) { g_hdrOn = 1; HdrMake(); LOG("hdr: %s", g_hdrOn ? "on" : "off"); } }
        else if (want) LOG("hdr: asked for, but the display has HDR switched off - SDR"); }
    if (!g_ren) { LOG("no Direct3D 11 SDL renderer: %s",SDL_GetError()); if (!g_quiet) MessageBoxA(NULL,"Open Rash needs a graphics card with Direct3D 11 (no Direct3D 11 renderer could be created).","Open Rash",MB_OK|MB_ICONERROR); ExitProcess(1); }
    if (g_ren){ SDL_SetRenderLogicalPresentation(g_ren,g_w,g_h,SDL_LOGICAL_PRESENTATION_LETTERBOX); g_tex = SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,g_w,g_h); }
    r3_warmTell = ShaderTell; R3_Warm();   /* (the True 3D shaders: kept, or compiled now behind the menus - render3d.h) */
    if (g_ren){ LOG("SDL %d.%d.%d renderer: %s",SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),SDL_VERSIONNUM_MINOR(SDL_GetVersion()),SDL_VERSIONNUM_MICRO(SDL_GetVersion()),SDL_GetRendererName(g_ren)); }
    if (g_tex) SDL_SetTextureScaleMode(g_tex,SDL_SCALEMODE_NEAREST);   /* SDL3 textures default to linear filtering (SDL2: nearest); WinFit applies the Smoothing option */
    if (!g_tex) g_headless=1;
}

/* ---------- palette ---------- */
static HRESULT __stdcall P_QI(IDirectDrawPalette *t, REFIID i, LPVOID *o){ *o=NULL; return E_NOINTERFACE; }
static ULONG __stdcall P_AddRef(IDirectDrawPalette *t){ return InterlockedIncrement(&((Pal*)t)->ref); }
static ULONG __stdcall P_Release(IDirectDrawPalette *t){ Pal *p=(Pal*)t; LONG r=InterlockedDecrement(&p->ref); if(!r){ free(p); } return r; }
static HRESULT __stdcall P_GetCaps(IDirectDrawPalette *t, LPDWORD c){ *c=DDPCAPS_8BIT|DDPCAPS_ALLOW256; return DD_OK; }
static HRESULT __stdcall P_GetEntries(IDirectDrawPalette *t, DWORD f, DWORD s, DWORD n, LPPALETTEENTRY e){ Pal*p=(Pal*)t; if(s+n>256) return DDERR_INVALIDPARAMS; memcpy(e,p->g+s,n*sizeof *e); return DD_OK; }
static HRESULT __stdcall P_Init(IDirectDrawPalette *t, LPDIRECTDRAW d, DWORD f, LPPALETTEENTRY e){ return DDERR_ALREADYINITIALIZED; }
static HRESULT __stdcall P_SetEntries(IDirectDrawPalette *t, DWORD f, DWORD s, DWORD n, LPPALETTEENTRY e){ Pal*p=(Pal*)t; if(s+n>256) return DDERR_INVALIDPARAMS; memcpy(p->g+s,e,n*sizeof *e); memcpy(p->e+s,e,n*sizeof *e);
    if(g_primary && p==g_primary->pal) W3StartPal(p);   /* a race fading in: shown at full brightness at once (user 2026-12-01) */
    return DD_OK; }

/* ---------- surfaces ---------- */
static HBITMAP MakeDib(int w,int h,int bpp,BYTE **bits)
{
    struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } bi; HDC sd; HBITMAP d; int i;
    memset(&bi,0,sizeof bi); bi.h.biSize=sizeof bi.h; bi.h.biWidth=w; bi.h.biHeight=-h; bi.h.biPlanes=1; bi.h.biBitCount=(WORD)bpp;
    if(bpp==16){ DWORD *m=(DWORD*)bi.c; bi.h.biCompression=BI_BITFIELDS; m[0]=0xF800; m[1]=0x07E0; m[2]=0x001F; }
    else { bi.h.biCompression=BI_RGB; bi.h.biClrUsed=256; for(i=0;i<256;i++) bi.c[i].rgbRed=bi.c[i].rgbGreen=bi.c[i].rgbBlue=(BYTE)i; }
    sd=GetDC(NULL); d=CreateDIBSection(sd,(BITMAPINFO*)&bi,DIB_RGB_COLORS,(void**)bits,NULL,0); ReleaseDC(NULL,sd); return d;
}
static Surf *NewSurf(int w,int h,int bpp)
{
    Surf *s=(Surf*)calloc(1,sizeof *s);
    if(bpp!=16) bpp=8;
    if(!s) return NULL; s->itf.lpVtbl=&svt; s->ref=1; s->w=w; s->h=h; s->bpp=bpp; s->bytes=bpp/8; s->pitch=(w*s->bytes+3)&~3;
    s->dib=MakeDib(w,h,bpp,&s->bits);
    if(!s->dib){ free(s); return NULL; }
    return s;
}
static void FreeSurf(Surf *s){ TxForgetSurf(s); AcquireSRWLockExclusive(&g_surfLk); if(g_lastShown==s) g_lastShown=NULL; ReleaseSRWLockExclusive(&g_surfLk); if(s->dc){ SelectObject(s->dc,s->oldBmp); DeleteDC(s->dc); } DeleteObject(s->dib); if(s->pal) P_Release(&s->pal->itf); free(s); }

/* ---------- widescreen race frame ----------
 * The game builds a new 8-bit flip chain (primary + 2 back buffers) at the start of every race (SetMode, then CreateSurface with back buffers) and drops it when the race is over (the
 * menus use a 16-bit primary).  For "Widescreen" the race chain is created wider than 640 (g_wantW, chosen by RR_RaceBegin); the game draws the 3D scene across the whole width (viewport and
 * projection centre are set by the game side, rr_RaceSetup) and its 640-wide 2D drawing (HUD, text) is centred (WidePad: Blt/BltFast/GetDC). */
static int g_wantW, g_texW=640;
static int WidePad(const Surf *s){ return s->w>640 ? (s->w-640)/2 : 0; }
static void FrameSync(void)   /* the SDL frame texture follows the frame width g_w */
{   g_fullRect.w=g_w; g_fullRect.h=g_h; g_wsDirty=1; g_wsAppF=-1;
    if(g_ren && g_tex && g_texW!=g_w){ SDL_DestroyTexture(g_tex); g_upNew[0]=1; g_tex=SDL_CreateTexture(g_ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,g_w,g_h); g_texW=g_w; if(!g_tex) g_headless=1; LOG("video: frame width %d",g_w); } }
/* called by the game at the start of every race: returns the width of the frame the race will be drawn in (0 = the normal 640). */
__declspec(dllexport) int __stdcall RR_RaceBegin(void)
{   int tw=0, th=0, ws=0; char *e;
    if((e=getenv("RR_RACEVIEW")) && *e) g_vid.race=VidClamp(atoi(e),RV_WIDE,RV_STRETCH);   /* tests */
    if(g_quiet) g_vid.race=RV_WIDE;   /* (test runs: always Widescreen, whatever RR_RACEVIEW says - user, 2026-12-07; the window is 16:9 too, above) */
    g_inRace=1; g_wsDirty=1;
    if(g_vid.race==RV_WIDE && GpuWanted()){
        if((e=getenv("RR_WIDE_W")) && *e) ws=atoi(e); else if(g_quiet) ws=g_h*16/9; else { VcTarget(&tw,&th); if(th>0) ws=(int)(g_h*(float)tw/th+0.5f); }
        ws&=~3; if(ws>1280) ws=1280; if(ws<644) ws=0; }
    g_wantW=ws; return ws; }

/* Widescreen HUD: the game calls RR_HudBegin(back buffer, top) before it draws the race HUD and RR_HudEnd(back buffer, top, percent) after it.  On a wide 8-bit
 * frame the dashboard strip (the centred 640 columns, rows top..bottom) is shrunk to `percent` %, bottom-centred: Begin keeps a copy of the strip as the 3D scene
 * left it, End takes the pixels the HUD changed, puts the scene back and draws only those pixels scaled.  On a 640 frame both do nothing. */
static BYTE *g_hudSnap; static int g_hudSnapN;
__declspec(dllexport) void __stdcall RR_HudBegin(IDirectDrawSurface *t, int top)
{   Surf *s=(Surf*)t; int pad, y, n;
    if(!s || s->w<=640 || s->bpp!=8 || top<0 || top>=s->h) return;
    pad=WidePad(s); n=640*(s->h-top);
    if(g_hudSnapN<n){ free(g_hudSnap); g_hudSnap=(BYTE*)malloc(n); g_hudSnapN=g_hudSnap?n:0; if(!g_hudSnap) return; }
    for(y=top;y<s->h;y++) memcpy(g_hudSnap+(y-top)*640, s->bits+y*s->pitch+pad, 640); }
__declspec(dllexport) void __stdcall RR_HudEnd(IDirectDrawSurface *t, int top, int pct)
{   Surf *s=(Surf*)t; int pad, h, y, x, w2, h2, x0, y0; BYTE *hud; static BYTE *hudB; static int hudN, sxW; static short sxT[640];
    if(!s || s->w<=640 || s->bpp!=8 || top<0 || top>=s->h || !g_hudSnap || pct<=0 || pct>=100) return;
    pad=WidePad(s); h=s->h-top; if(hudN<640*h){ free(hudB); hudB=(BYTE*)malloc(640*h); hudN=hudB?640*h:0; } if(!(hud=hudB)) return;
    for(y=0;y<h;y++){ BYTE *row=s->bits+(top+y)*s->pitch+pad; memcpy(hud+y*640,row,640); memcpy(row,g_hudSnap+y*640,640); }   /* HUD out, scene back */
    w2=640*pct/100; if(sxW!=w2){ sxW=w2; for(x=0;x<w2;x++) sxT[x]=(short)(x*640/w2); } h2=h*pct/100; x0=pad+(640-w2)/2; y0=s->h-h2;
    g_hhStrip.pad=pad; g_hhStrip.top=top; g_hhStrip.h=h; g_hhStrip.x0=x0; g_hhStrip.y0=y0; g_hhStrip.w2=w2; g_hhStrip.h2=h2; g_hhStrip.on=1;   /* (hdhud.inc HhRivalDraw: the HUD's lettering moved with it) */
    if(g_hhSeen) HhNoteShrink(x0+(g_hhDst.left-pad)*w2/640,y0+(g_hhDst.top-top)*h2/h,(g_hhDst.right-g_hhDst.left)*w2/640,(g_hhDst.bottom-g_hhDst.top)*h2/h);   /* (the dashboard inside the strip) */
    for(y=0;y<h2;y++){ int sy=y*h/h2; BYTE *drow=s->bits+(y0+y)*s->pitch; const BYTE *hrow=hud+sy*640, *srow=g_hudSnap+sy*640;
        for(x=0;x<w2;x++){ int sx=sxT[x]; if(hrow[sx]!=srow[sx]) drow[x0+x]=hrow[sx]; } } }

static HRESULT __stdcall S_QI(IDirectDrawSurface *t, REFIID i, LPVOID *o){ *o=NULL; return E_NOINTERFACE; }
static ULONG __stdcall S_AddRef(IDirectDrawSurface *t){ return InterlockedIncrement(&((Surf*)t)->ref); }
static ULONG __stdcall S_Release(IDirectDrawSurface *t)
{   Surf *s=(Surf*)t; LONG r=InterlockedDecrement(&s->ref); if(!r) LOG("Release surface %dx%d bpp=%d prim=%d",s->w,s->h,s->bpp,s->isPrimary);
    if(!r){ int i;
        if(s->isPrimary){ for(i=0;i<s->nBack;i++) if(s->back[i]){ s->back[i]->front=NULL; FreeSurf(s->back[i]); } if(g_primary==s) g_primary=NULL; }
        else if(s->front){ for(i=0;i<s->front->nBack;i++) if(s->front->back[i]==s) s->front->back[i]=NULL; }
        FreeSurf(s); }
    return r; }
static RECT FullRect(Surf *s){ RECT r; r.left=0; r.top=0; r.right=s->w; r.bottom=s->h; return r; }
static int ClipTo(RECT *r, Surf *s){ if(r->left<0) r->left=0; if(r->top<0) r->top=0; if(r->right>s->w) r->right=s->w; if(r->bottom>s->h) r->bottom=s->h; return r->right>r->left && r->bottom>r->top; }
static void DoBlt(Surf *d, RECT dr, Surf *s, RECT sr, int useKey, DWORD kLo, DWORD kHi)
{   int dw=dr.right-dr.left, dh=dr.bottom-dr.top, sw=sr.right-sr.left, sh=sr.bottom-sr.top, x,y;
    RECT cd=dr; if(dw<=0||dh<=0||sw<=0||sh<=0||d->bpp!=s->bpp) return;
    if(!ClipTo(&cd,d)) return;
    /* (user, 2026-12-02 "optimisations ... fps wise": this was a 64-bit divide per pixel - with __alldiv ~24 % of the game's thread in a race.  The same pixels now:
       the source column stepped (quotient + remainder, exact), and an unscaled 8-bit row without a key copied whole) */
    {   int c0=cd.left-dr.left, n=cd.right-cd.left, sx0=sr.left+(int)(((long long)c0*sw)/dw), r0=(int)(((long long)c0*sw)%dw), qs=sw/dw, rs=sw%dw;
        for(y=cd.top;y<cd.bottom;y++){ int sy=sr.top+(int)(((long long)(y-dr.top)*sh)/dh), sx=sx0, r=r0; BYTE *drow=d->bits+y*d->pitch; BYTE *srow; if(sy<0||sy>=s->h) continue; srow=s->bits+sy*s->pitch;
            if(sw==dw && !useKey && d->bpp==8 && s!=d && sx0>=0 && sx0+n<=s->w){ memmove(drow+cd.left,srow+sx0,(size_t)n); continue; }
            if(sw==dw && useKey && kLo<=kHi && kHi<=255 && d->bpp==8 && s!=d && sx0>=0 && sx0+n<=s->w){   /* (keyed: sixteen pixels at a time, 2026-12-25) */
                BYTE *q=drow+cd.left; const BYTE *p=srow+sx0; const __m128i lo=_mm_set1_epi8((char)kLo), hi=_mm_set1_epi8((char)kHi), z=_mm_setzero_si128(); int i=0;
                for(;i+16<=n;i+=16){ __m128i v=_mm_loadu_si128((const __m128i*)(p+i)), k=_mm_cmpeq_epi8(_mm_or_si128(_mm_subs_epu8(v,hi),_mm_subs_epu8(lo,v)),z); int m=_mm_movemask_epi8(k);
                    if(m==0xffff) continue; if(m) v=_mm_or_si128(_mm_andnot_si128(k,v),_mm_and_si128(k,_mm_loadu_si128((const __m128i*)(q+i)))); _mm_storeu_si128((__m128i*)(q+i),v); }
                for(;i<n;i++) if(p[i]<kLo || p[i]>kHi) q[i]=p[i];
                continue; }
            for(x=cd.left;x<cd.right;x++){ DWORD p;
                if(sx>=0 && sx<s->w){ p = s->bpp==16 ? ((WORD*)srow)[sx] : srow[sx];
                    if(!(useKey && p>=kLo && p<=kHi)){ if(d->bpp==16) ((WORD*)drow)[x]=(WORD)p; else drow[x]=(BYTE)p; } }
                sx+=qs; r+=rs; if(r>=dw){ r-=dw; sx++; } } } } }
static void WideWrap(Surf *d,const RECT *o,Surf *s,RECT s2,int useKey)   /* o = the destination rectangle as the game gave it */
{   int pad=WidePad(d); RECT dl, sl;   /* (disabled) a full-width (640) bitmap: the margins of the wide frame got the picture's far edge, wrapped around.  The sky now
       draws itself across the full width (rr_FrameBorderDraw) and this repeated the bike's dashboard at both screen edges. */
    if(1 || !pad|| d->isPrimary || s->w!=640 || o->left!=0 || o->right!=640 || s2.right-s2.left!=640 || o->bottom-o->top!=s2.bottom-s2.top) return;
    dl=*o; dl.left=0; dl.right=pad; sl=s2; sl.left=s2.right-pad; DoBlt(d,dl,s,sl,useKey,s->ckLo,s->ckHi);
    dl=*o; dl.left=640+pad; dl.right=640+2*pad; sl=s2; sl.right=s2.left+pad; DoBlt(d,dl,s,sl,useKey,s->ckLo,s->ckHi); }
static HRESULT __stdcall S_Blt(IDirectDrawSurface *t, LPRECT dr, LPDIRECTDRAWSURFACE src, LPRECT sr, DWORD f, LPDDBLTFX fx)
{   Surf *d=(Surf*)t, *s=(Surf*)src; RECT d2=dr?*dr:FullRect(d); TR("Blt",d);
    if(dr && s && d->w>640 && !d->isPrimary && s->w<=640){ int pad=WidePad(d); d2.left+=pad; d2.right+=pad; }   /* HUD pieces are drawn centred in the wide race frame */
    if(f & DDBLT_COLORFILL){ int x,y; RECT c=d2; DWORD v=fx?fx->dwFillColor:0;
        if(ClipTo(&c,d)) for(y=c.top;y<c.bottom;y++){ if(d->bpp==16) for(x=c.left;x<c.right;x++) ((WORD*)(d->bits+y*d->pitch))[x]=(WORD)v; else memset(d->bits+y*d->pitch+c.left,(BYTE)v,c.right-c.left); } }
    else if(s){ RECT s2=sr?*sr:FullRect(s); int key=(f&DDBLT_KEYSRC) && s->hasCK, tx=TxBltBegin(d,d2,s,s2); DoBlt(d,d2,s,s2,key,s->ckLo,s->ckHi); if(tx) TxBltEnd(d,d2,s,s2,key); if(dr) WideWrap(d,dr,s,s2,key); }   /* (TxBlt: the text items go along, textup.inc) */
    if(d->isPrimary) Present(d); return DD_OK; }
static HRESULT __stdcall S_BltFast(IDirectDrawSurface *t, DWORD x, DWORD y, LPDIRECTDRAWSURFACE src, LPRECT sr, DWORD f)
{   Surf *d=(Surf*)t, *s=(Surf*)src; RECT s2, d2, o2; TR("BltFast",d); if(!s) return DDERR_INVALIDPARAMS; s2=sr?*sr:FullRect(s);
    d2.left=x; d2.top=y; d2.right=x+(s2.right-s2.left); d2.bottom=y+(s2.bottom-s2.top); o2=d2;
    if(d->w>640 && !d->isPrimary && s->w<=640){ int pad=WidePad(d); d2.left+=pad; d2.right+=pad; }
    { int key=(f&DDBLTFAST_SRCCOLORKEY)&&s->hasCK, tx=TxBltBegin(d,d2,s,s2); DoBlt(d,d2,s,s2,key,s->ckLo,s->ckHi); if(tx) TxBltEnd(d,d2,s,s2,key); }
    if(!d->isPrimary) HhNoteBlt(s,s2,d2);   /* (the race dashboard: hdhud.inc) */
    WideWrap(d,&o2,s,s2,(f&DDBLTFAST_SRCCOLORKEY)&&s->hasCK); if(d->isPrimary) Present(d); return DD_OK; }
static HRESULT __stdcall S_Flip(IDirectDrawSurface *t, LPDIRECTDRAWSURFACE o, DWORD f)
{   Surf *p=(Surf*)t; Surf *b; TR("Flip",p); b=o?(Surf*)o:p->back[0]; if(g_trAll) LOG("Flip primary=%p bits=%p  from=%p (arg %p back[0]=%p) bits=%p",(void*)p,(void*)p->bits,(void*)b,(void*)o,(void*)p->back[0],b?(void*)b->bits:NULL); if(b && b->bpp==p->bpp){ int y; for(y=0;y<p->h;y++) memcpy(p->bits+y*p->pitch,b->bits+y*b->pitch,p->w*p->bytes); } Present(p); return DD_OK; }
static HRESULT __stdcall S_GetAttached(IDirectDrawSurface *t, LPDDSCAPS c, LPDIRECTDRAWSURFACE *o)
{   Surf *p=(Surf*)t; *o=NULL; if((c->dwCaps&DDSCAPS_BACKBUFFER) && p->back[0]){ p->back[0]->ref++; *o=&p->back[0]->itf; return DD_OK; } return DDERR_NOTFOUND; }
static HRESULT __stdcall S_GetDC(IDirectDrawSurface *t, HDC *h)
{   Surf *s=(Surf*)t; Surf *pp; Pal *pal;
    static RGBQUAD qk[256]; static HDC qd;   /* (the colour table last set, and on which DC: not set again every frame, 2026-12-25) */
    if(!s->dc){ qd=NULL; s->dc=CreateCompatibleDC(NULL); s->oldBmp=SelectObject(s->dc,s->dib); }
    pp = s->isPrimary?s:(s->front?s->front:g_primary); pal = s->pal?s->pal:(pp?pp->pal:NULL);
    if(pal){ RGBQUAD q[256]; int i; for(i=0;i<256;i++){ q[i].rgbRed=pal->e[i].peRed; q[i].rgbGreen=pal->e[i].peGreen; q[i].rgbBlue=pal->e[i].peBlue; q[i].rgbReserved=0; } if(qd!=s->dc || memcmp(q,qk,sizeof q)){ SetDIBColorTable(s->dc,0,256,q); qd=s->dc; memcpy(qk,q,sizeof q); g_palGen++; } }
    TxNoteDC(s);   /* (text drawn on it is recorded: textup.inc) */
    SetViewportOrgEx(s->dc,WidePad(s),0,NULL);   /* wide race frame: the game's 640-wide text / HUD drawing is centred */
    *h=s->dc; return DD_OK; }
static int g_rdcN;
static HRESULT __stdcall S_ReleaseDC(IDirectDrawSurface *t, HDC h){ Surf *s=(Surf*)t; TR("ReleaseDC",s);
    if(g_dumpDir[0] && getenv("RR_DUMP_RDC") && g_rdcN<400 && !s->isPrimary){ char pth[MAX_PATH+24]; GdiFlush(); sprintf(pth,"%s/rdc%02d.bmp",g_dumpDir,g_rdcN++); DumpBmp(s,pth); } GdiFlush(); if(s->isPrimary) Present(s); return DD_OK; }
static HRESULT __stdcall S_IsLost(IDirectDrawSurface *t){ static int n; if(n++<3) LOG("IsLost %p",(void*)t); return DD_OK; }
static HRESULT __stdcall S_Restore(IDirectDrawSurface *t){ LOG("Restore %p",(void*)t); return DD_OK; }
static void FillPF(DDPIXELFORMAT *pf, int bpp){ memset(pf,0,sizeof *pf); pf->dwSize=sizeof *pf;
    if(bpp==16){ pf->dwFlags=DDPF_RGB; pf->dwRGBBitCount=16; pf->dwRBitMask=0xF800; pf->dwGBitMask=0x07E0; pf->dwBBitMask=0x001F; }
    else { pf->dwFlags=DDPF_PALETTEINDEXED8|DDPF_RGB; pf->dwRGBBitCount=8; } }
static HRESULT __stdcall S_Lock(IDirectDrawSurface *t, LPRECT r, LPDDSURFACEDESC d, DWORD f, HANDLE ev)
{   Surf *s=(Surf*)t; DWORD sz=d->dwSize?d->dwSize:sizeof *d; TR("Lock",s); memset(d,0,sz); d->dwSize=sz;
    d->dwFlags=DDSD_HEIGHT|DDSD_WIDTH|DDSD_PITCH|DDSD_LPSURFACE|DDSD_PIXELFORMAT; d->dwHeight=s->h; d->dwWidth=s->w; d->lPitch=s->pitch;
    d->lpSurface = r ? s->bits + r->top*s->pitch + r->left : s->bits; FillPF(&d->ddpfPixelFormat,s->bpp); return DD_OK; }
static HRESULT __stdcall S_Unlock(IDirectDrawSurface *t, LPVOID p){ Surf *s=(Surf*)t; TR("Unlock",s); if(g_trAll && !s->isPrimary && s->bpp==8){ unsigned long h=2166136261u; int y,x; for(y=0;y<320;y++) for(x=0;x<s->w;x+=3) h=(h^s->bits[y*s->pitch+x])*16777619u; LOG("Unlock hash(rows 0-319)=%08lx  frame=%d",h,g_framePtr?*g_framePtr:-1); } if(s->isPrimary) Present(s); return DD_OK; }
static HRESULT __stdcall S_SetPalette(IDirectDrawSurface *t, LPDIRECTDRAWPALETTE p){ Surf *s=(Surf*)t; TR("SetPalette",s); Pal *n=(Pal*)p; if(n) n->ref++; if(s->pal) P_Release(&s->pal->itf); s->pal=n; return DD_OK; }
static HRESULT __stdcall S_SetColorKey(IDirectDrawSurface *t, DWORD f, LPDDCOLORKEY k){ Surf *s=(Surf*)t; if(f&DDCKEY_SRCBLT){ s->hasCK=k!=NULL; if(k){ s->ckLo=k->dwColorSpaceLowValue; s->ckHi=k->dwColorSpaceHighValue; } } return DD_OK; }
static HRESULT __stdcall S_GetSurfaceDesc(IDirectDrawSurface *t, LPDDSURFACEDESC d){ Surf *s=(Surf*)t; memset(d,0,sizeof *d); d->dwSize=sizeof *d; d->dwFlags=DDSD_HEIGHT|DDSD_WIDTH|DDSD_PITCH|DDSD_PIXELFORMAT|DDSD_CAPS; d->dwHeight=s->h; d->dwWidth=s->w; d->lPitch=s->pitch; FillPF(&d->ddpfPixelFormat,s->bpp); d->ddsCaps.dwCaps=s->isPrimary?DDSCAPS_PRIMARYSURFACE:DDSCAPS_OFFSCREENPLAIN; return DD_OK; }
static HRESULT __stdcall S_GetPixelFormat(IDirectDrawSurface *t, LPDDPIXELFORMAT pf){ FillPF(pf,((Surf*)t)->bpp); return DD_OK; }
static HRESULT __stdcall S_GetCaps(IDirectDrawSurface *t, LPDDSCAPS c){ c->dwCaps=((Surf*)t)->isPrimary?DDSCAPS_PRIMARYSURFACE:DDSCAPS_OFFSCREENPLAIN; return DD_OK; }
static HRESULT __stdcall S_GetFlipStatus(IDirectDrawSurface *t, DWORD f){ return DD_OK; }
static HRESULT __stdcall S_GetBltStatus(IDirectDrawSurface *t, DWORD f){ return DD_OK; }

/* ---------- IDirectDraw ---------- */
static HRESULT __stdcall D_QI(IDirectDraw *t, REFIID i, LPVOID *o){ *o=NULL; return E_NOINTERFACE; }
static ULONG __stdcall D_AddRef(IDirectDraw *t){ return InterlockedIncrement(&((DD*)t)->ref); }
static ULONG __stdcall D_Release(IDirectDraw *t){LOG("IDirectDraw Release");  DD *d=(DD*)t; LONG r=InterlockedDecrement(&d->ref); if(!r) free(d); return r; }
static HRESULT __stdcall D_CreatePalette(IDirectDraw *t, DWORD f, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *o, IUnknown *u)
{   LOG("CreatePalette flags=%lx",f); Pal *p=(Pal*)calloc(1,sizeof *p); if(!p) return DDERR_OUTOFMEMORY; p->itf.lpVtbl=&pvt; p->ref=1; if(e){ memcpy(p->e,e,256*sizeof *e); memcpy(p->g,e,256*sizeof *e); } *o=&p->itf; return DD_OK; }
static HRESULT __stdcall D_CreateSurface(IDirectDraw *t, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *o, IUnknown *u)
{   Surf *s; *o=NULL; LOG("CreateSurface flags=%lx caps=%lx w=%lu h=%lu nb=%lu",d->dwFlags,d->ddsCaps.dwCaps,d->dwWidth,d->dwHeight,d->dwBackBufferCount);
    if(d->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE){
        int i, nb=(d->dwFlags&DDSD_BACKBUFFERCOUNT)?(int)d->dwBackBufferCount:0, pw=g_w; if(nb>4) nb=4;
        if(nb>0 && g_wantW>0 && g_bpp==8){ pw=g_wantW; g_w=pw; g_wideW=pw; FrameSync(); }   /* widescreen race: the flip chain is created wider */
        if(nb==0 && g_inRace){ g_inRace=0; g_wsDirty=1; GpuRaceEnd(); }   /* the menu screen again: the race view (and the GPU world) no longer apply */
        s=NewSurf(pw,g_h,g_bpp); if(!s) return DDERR_OUTOFMEMORY; s->isPrimary=1; s->nBack=nb;
        for(i=0;i<nb;i++){ s->back[i]=NewSurf(pw,g_h,g_bpp); if(!s->back[i]){ FreeSurf(s); return DDERR_OUTOFMEMORY; } s->back[i]->front=s; }
        g_primary=s; }
    else { int w=d->dwWidth, h=d->dwHeight; if(!(d->dwFlags&DDSD_WIDTH)||!(d->dwFlags&DDSD_HEIGHT)||w<=0||h<=0) return DDERR_INVALIDPARAMS; s=NewSurf(w,h,(d->dwFlags&DDSD_PIXELFORMAT)?(int)d->ddpfPixelFormat.dwRGBBitCount:g_bpp); if(!s) return DDERR_OUTOFMEMORY; }
    *o=&s->itf; return DD_OK; }
static HRESULT __stdcall D_GetCaps(IDirectDraw *t, LPDDCAPS drv, LPDDCAPS hel)
{   LOG("GetCaps size=%lu",drv?drv->dwSize:0); if(drv){ DWORD sz=drv->dwSize; memset(drv,0,sz); drv->dwSize=sz; drv->dwCaps=DDCAPS_BLT|DDCAPS_BLTCOLORFILL|DDCAPS_COLORKEY|DDCAPS_PALETTE; drv->dwVidMemTotal=drv->dwVidMemFree=8*1024*1024; }
    if(hel){ DWORD sz=hel->dwSize; memset(hel,0,sz); hel->dwSize=sz; } return DD_OK; }
static HRESULT __stdcall D_GetDisplayMode(IDirectDraw *t, LPDDSURFACEDESC d){ memset(d,0,sizeof *d); d->dwSize=sizeof *d; d->dwFlags=DDSD_HEIGHT|DDSD_WIDTH|DDSD_PIXELFORMAT; d->dwWidth=g_w; d->dwHeight=g_h; FillPF(&d->ddpfPixelFormat,g_bpp); return DD_OK; }
static HRESULT __stdcall D_Ok0(IDirectDraw *t){ LOG("D_Ok0 (RestoreDisplayMode/FlipToGDI)"); return DD_OK; }
static HRESULT __stdcall D_SetCoop(IDirectDraw *t, HWND h, DWORD f){LOG("SetCoop hwnd=%p flags=%lx",(void*)h,f);  if(h) g_hwnd=h; return DD_OK; }
static HRESULT __stdcall D_SetMode(IDirectDraw *t, DWORD w, DWORD h, DWORD bpp){LOG("SetMode %lux%lux%lu",w,h,bpp);  if(bpp!=8 && bpp!=16) return DDERR_INVALIDMODE; g_w=w; g_h=h; g_bpp=bpp; g_wideW=0; FrameSync(); if(!g_win && !g_ren) InitVideo(); return DD_OK; }
static HRESULT __stdcall D_WaitVB(IDirectDraw *t, DWORD f, HANDLE e){ return DD_OK; }

static void BuildVtables(void)
{   /* unused slots stay NULL: the game never calls them (see SDL_PLAN.md) */
    ddvt.QueryInterface=D_QI; ddvt.AddRef=D_AddRef; ddvt.Release=D_Release; ddvt.CreatePalette=D_CreatePalette; ddvt.CreateSurface=D_CreateSurface; ddvt.GetCaps=D_GetCaps;
    ddvt.GetDisplayMode=D_GetDisplayMode; ddvt.RestoreDisplayMode=D_Ok0; ddvt.SetCooperativeLevel=D_SetCoop; ddvt.SetDisplayMode=D_SetMode; ddvt.WaitForVerticalBlank=D_WaitVB; ddvt.FlipToGDISurface=D_Ok0;
    svt.QueryInterface=S_QI; svt.AddRef=S_AddRef; svt.Release=S_Release; svt.Blt=S_Blt; svt.BltFast=S_BltFast; svt.Flip=S_Flip; svt.GetAttachedSurface=S_GetAttached; svt.GetDC=S_GetDC; svt.ReleaseDC=S_ReleaseDC;
    svt.IsLost=S_IsLost; svt.Restore=S_Restore; svt.Lock=S_Lock; svt.Unlock=S_Unlock; svt.SetPalette=S_SetPalette; svt.SetColorKey=S_SetColorKey; svt.GetSurfaceDesc=S_GetSurfaceDesc;
    svt.GetPixelFormat=S_GetPixelFormat; svt.GetCaps=S_GetCaps; svt.GetFlipStatus=S_GetFlipStatus; svt.GetBltStatus=S_GetBltStatus;
    pvt.QueryInterface=P_QI; pvt.AddRef=P_AddRef; pvt.Release=P_Release; pvt.GetCaps=P_GetCaps; pvt.GetEntries=P_GetEntries; pvt.Initialize=P_Init; pvt.SetEntries=P_SetEntries;
}
HRESULT WINAPI DirectDrawCreate(GUID *guid, LPDIRECTDRAW *out, IUnknown *outer)
{   char *lg=getenv("RR_LOG"); DD *d; static int built; if(lg && !g_log) g_log=fopen(lg,"w"); LOG("DirectDrawCreate"); g_gameTid=GetCurrentThreadId(); if(!built){ LoadScript(); HookKeyboard(); HookFocus(); HookCreditsHold(); TxHook(); StartController(); StepsHook(); } if(!built){ BuildVtables(); built=1; }
    d=(DD*)calloc(1,sizeof *d); if(!d) return DDERR_OUTOFMEMORY; d->itf.lpVtbl=&ddvt; d->ref=1; *out=&d->itf; return DD_OK; }

#include "savedlg.inc"
#include "msgbox.inc"
#include "timetrace.inc"
#include "soundmix.inc"
#include "musicbox.inc"     /* Sound Mix > Music = Random songs: AUDIO\MUSIC\*.RRA + the now-playing ticker */
#include "savecard.inc"     /* Game Mode > Continue: the last save and its card */
#include "loadscreen.inc"   /* the race start's loading screen: a progress bar while the race is set up */
#include "splash.inc"       /* the opening splash: NEXT under the logo, the version */
#include "menupics.inc"     /* sharp pictures on the menus: the gang symbols at the window's resolution */
#include "videoplay.inc"    /* the game's videos (VIDEO_UP\*.mp4) through Media Foundation */
#include "jukebox.inc"
#include "controller.inc"
#include "../regstore_impl.h"   /* the game's settings file (the "Controls" blob is stored there, not in the registry) */
#include "inputcfg.inc"
#include "ridercol.inc"     /* Restroom > Gang Colours (the rider's colours, the gang logo) */
#include "playercfg.inc"    /* the player's settings in the save file (src\system\savegame.c) */
#include "videocfg.inc"
#include "modscfg.inc"      /* Restroom > Game Options: the widescreen mod and its options */
#include "shop.inc"         /* The Street > Hurt Hardware: the weapon shop (src\race\arsenal.c) */
#include "campaign.inc"
#include "crashlog.inc"
#include "steps.inc"
#include "setup.inc"   /* first-run setup: the original game files and the HD assets copied into the game folder */
/* The DLL is loaded (static import) before the game's WinMain runs: start the shim hooks here, before the game runs. */
void __stdcall RR_MakeShaders(HWND h,HINSTANCE i,char *dir,int show){ (void)h; (void)i; (void)show; R3_MakeShaders(dir); }   /* scripts\build_shaders.ps1 */
BOOL WINAPI DllMain(HINSTANCE inst,DWORD why,LPVOID rsv)
{   if(why==DLL_PROCESS_DETACH){ RegIsolateDone(); return TRUE; }
    if(why==DLL_PROCESS_ATTACH){ char *lg=getenv("RR_LOG"); DisableThreadLibraryCalls(inst); if(lg && !g_log) g_log=fopen(lg,"w"); LOG("rrddraw loaded"); { char *dp=getenv("RR_DPI"); if(!(dp && *dp=='0')){ BOOL (WINAPI *sda)(void)=(BOOL(WINAPI*)(void))GetProcAddress(GetModuleHandleA("user32.dll"),"SetProcessDPIAware"); if(sda) sda(); } }   /* real pixels on scaled desktops: the window and the fullscreen modes are in physical pixels */ CampInit(); StepsInit(); CrashInit(); CreateThread(NULL,0,PostThread,NULL,0,NULL); HookWindowRect(); HookMsgBox(); HookSpin(); HookMods(); HookTimeTrace(); HookMmTrace(); HookDetMenu(); HookShareRead(); HookRegIsolate(); }
    return TRUE; }












