/* menupics.inc - sharp pictures on the menus (included by rrddraw.c; user, 2026-12-20 "during play selection screen the icons are abit low res"): the game draws a
 * picture into its 640 x 480 menu surface as before and also names it here (RR_MenuPic: a PNG under data\ and its 640 x 480 rectangle - ui\menu_widgets.c
 * DrawGangSymbol, the gang symbols); at each present the PNG is drawn over that rectangle at the window's resolution (as the splash's NEXT panel, splash.inc).
 * A picture stays while its rectangle on the frame shows what it showed at the first present after it was named (a checksum of those pixels); when the menu
 * draws something else there (another screen, the panel redrawn without it) it is dropped.  Drawing only.  Off: RR_MENUPICS=0. */
#define MP_MAX 16
typedef struct MpPic { char path[96]; int x, y, w, h; unsigned sum; int armed; SDL_Texture *tex; } MpPic;
static MpPic g_mp[MP_MAX]; static int g_mpN; static CRITICAL_SECTION g_mpLk; static LONG g_mpLkInit;
static void MpLock(void) { if (InterlockedCompareExchange(&g_mpLkInit, 1, 0) == 0) { InitializeCriticalSection(&g_mpLk); g_mpLkInit = 2; } while (g_mpLkInit != 2) Sleep(0); EnterCriticalSection(&g_mpLk); }
static int MpOn(void) { static int on = -1; if (on < 0) { const char *e = getenv("RR_MENUPICS"); on = !(e && *e == '0'); } return on; }
static void MpFree(int i) { if (g_mp[i].tex) SDL_DestroyTexture(g_mp[i].tex); memmove(g_mp + i, g_mp + i + 1, (size_t)(g_mpN - i - 1) * sizeof g_mp[0]); g_mpN--; }
/* the game: picture `path` (relative to data\) now drawn at (x, y, w, h) in 640 x 480 units - one already at that rectangle is replaced */
__declspec(dllexport) void __stdcall RR_MenuPic(const char *path, int x, int y, int w, int h)
{   int i;
    if (!path || w <= 0 || h <= 0 || !MpOn()) return;
    MpLock();
    for (i = 0; i < g_mpN; i++) if (g_mp[i].x == x && g_mp[i].y == y && g_mp[i].w == w && g_mp[i].h == h) {   /* (the same place: the new picture there) */
        if (strcmp(g_mp[i].path, path)) { if (g_mp[i].tex) SDL_DestroyTexture(g_mp[i].tex); g_mp[i].tex = NULL; lstrcpynA(g_mp[i].path, path, sizeof g_mp[i].path); }
        g_mp[i].armed = 0; break; }
    if (i == g_mpN) { if (g_mpN == MP_MAX) MpFree(0); i = g_mpN++; memset(&g_mp[i], 0, sizeof g_mp[i]); lstrcpynA(g_mp[i].path, path, sizeof g_mp[i].path); g_mp[i].x = x; g_mp[i].y = y; g_mp[i].w = w; g_mp[i].h = h; }
    LeaveCriticalSection(&g_mpLk); }
static unsigned MpSum(const DWORD *px, const MpPic *m)
{   unsigned s = 2166136261u; int x, y;
    for (y = m->y; y < m->y + m->h && y < 480; y++) for (x = m->x; x < m->x + m->w && x < 640; x++) if (x >= 0 && y >= 0) { s ^= px[y * 640 + x] & 0xffffffu; s *= 16777619u; }
    return s; }
/* after the 640 x 480 menu frame px and its strips were drawn (Present) */
static void MpDraw(const DWORD *px)
{   SDL_FRect pic, r; int i, ow = 0, oh = 0, any = 0;
    if (!g_mpN || !g_ren || !px) return;
    MpLock();
    if (g_inRace || g_w != 640 || g_h != 480) { while (g_mpN) MpFree(g_mpN - 1); LeaveCriticalSection(&g_mpLk); return; }
    for (i = g_mpN - 1; i >= 0; i--) { unsigned s = MpSum(px, &g_mp[i]);
        if (!g_mp[i].armed) { g_mp[i].sum = s; g_mp[i].armed = 1; } else if (s != g_mp[i].sum) MpFree(i); }   /* (the menu drew something else there: gone) */
    for (i = 0; i < g_mpN; i++) {
        MpPic *m = &g_mp[i];
        if (!m->tex) { SDL_Surface *s = SDL_LoadPNG(m->path);
            if (s) { m->tex = SDL_CreateTextureFromSurface(g_ren, s); SDL_DestroySurface(s); if (m->tex) { SDL_SetTextureBlendMode(m->tex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(m->tex, SDL_SCALEMODE_LINEAR); } }
            if (!m->tex) { MpFree(i--); continue; } }
        if (!any) { if (!SDL_GetRenderLogicalPresentationRect(g_ren, &pic)) pic.w = 0;
            SDL_SetRenderLogicalPresentation(g_ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED); SDL_SetRenderScale(g_ren, 1.0f, 1.0f);
            SDL_GetRenderOutputSize(g_ren, &ow, &oh); if (pic.w <= 0) { pic.x = 0; pic.y = 0; pic.w = (float)ow; pic.h = (float)oh; } any = 1; }
        r.x = pic.x + m->x * pic.w / 640.0f; r.y = pic.y + m->y * pic.h / 480.0f; r.w = m->w * pic.w / 640.0f; r.h = m->h * pic.h / 480.0f;
        SDL_RenderTexture(g_ren, m->tex, NULL, &r); }
    if (any) WsApplyRenderer();
    LeaveCriticalSection(&g_mpLk); }
