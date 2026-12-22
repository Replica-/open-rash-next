/* menupics.inc - sharp pictures on the menus (included by rrddraw.c; user, 2026-12-20 "during play selection screen the icons are abit low res"): the game draws a
 * picture into its 640 x 480 menu surface as before and also names it here (RR_MenuPic: a PNG under data\ and its 640 x 480 rectangle - ui\menu_widgets.c
 * DrawGangSymbol, the gang symbols); at each present the PNG is drawn over that rectangle at the window's resolution (as the splash's NEXT panel, splash.inc).
 * A picture stays while its rectangle on the frame shows what it showed at the first present after it was named (a checksum of those pixels); when the menu
 * draws something else there (another screen, the panel redrawn without it) it is dropped.  Drawing only.  Off: RR_MENUPICS=0. */
#include "../logo_tint.h"   /* (a "#RRGGBB" path: the player's logo recoloured) */
#define MP_MAX 16
typedef struct MpPic { char path[96]; int x, y, w, h; SDL_Texture *tex; unsigned char *mask; DWORD *ref; } MpPic;   /* (mask: w x h, 1 where the picture is solid; ref: its colour there.  The picture is drawn only while the menu frame shows those colours in its rectangle - the low-res
                                     copy the game drew: a symbol over an animated background, user 2026-12-21 "the symbol renders nicely the first frame then goes back to the blurry", and it
                                     stayed over the next screen when the character page was left: the game names the picture once more after the new page is on the surface, so a checksum of "what
                                     it showed when named" armed itself on the wrong picture) */
static MpPic g_mp[MP_MAX]; static int g_mpN; static CRITICAL_SECTION g_mpLk; static LONG g_mpLkInit;
static void MpLock(void) { if (InterlockedCompareExchange(&g_mpLkInit, 1, 0) == 0) { InitializeCriticalSection(&g_mpLk); g_mpLkInit = 2; } while (g_mpLkInit != 2) Sleep(0); EnterCriticalSection(&g_mpLk); }
static int MpOn(void) { static int on = -1; if (on < 0) { const char *e = getenv("RR_MENUPICS"); on = !(e && *e == '0'); } return on; }
static void MpFree(int i) { if (g_mp[i].tex) SDL_DestroyTexture(g_mp[i].tex); free(g_mp[i].mask); free(g_mp[i].ref); memmove(g_mp + i, g_mp + i + 1, (size_t)(g_mpN - i - 1) * sizeof g_mp[0]); g_mpN--; }
/* the game: picture `path` (relative to data\) now drawn at (x, y, w, h) in 640 x 480 units - one already at that rectangle is replaced */
__declspec(dllexport) void __stdcall RR_MenuPic(const char *path, int x, int y, int w, int h)
{   int i;
    if (!path || w <= 0 || h <= 0 || !MpOn()) return;
    MpLock();
    for (i = 0; i < g_mpN; i++) if (g_mp[i].x == x && g_mp[i].y == y && g_mp[i].w == w && g_mp[i].h == h) {   /* (the same place: the new picture there) */
        if (strcmp(g_mp[i].path, path)) { if (g_mp[i].tex) SDL_DestroyTexture(g_mp[i].tex); g_mp[i].tex = NULL; free(g_mp[i].mask); g_mp[i].mask = NULL; free(g_mp[i].ref); g_mp[i].ref = NULL; lstrcpynA(g_mp[i].path, path, sizeof g_mp[i].path); }
        break; }
    if (i == g_mpN) { if (g_mpN == MP_MAX) MpFree(0); i = g_mpN++; memset(&g_mp[i], 0, sizeof g_mp[i]); lstrcpynA(g_mp[i].path, path, sizeof g_mp[i].path); g_mp[i].x = x; g_mp[i].y = y; g_mp[i].w = w; g_mp[i].h = h; }
    LeaveCriticalSection(&g_mpLk); }
/* the game: the pictures inside (x, y, w, h) are gone - a page drawn again from scratch (ui\menu_widgets.c, the Schmooze page: a symbol of the last rider's offer stayed over the
   next rider's page when its colours happened to pass MpShown) */
__declspec(dllexport) void __stdcall RR_MenuPicClear(int x, int y, int w, int h)
{   int i;
    if (!MpOn()) return;
    MpLock();
    for (i = g_mpN - 1; i >= 0; i--) if (g_mp[i].x < x + w && g_mp[i].x + g_mp[i].w > x && g_mp[i].y < y + h && g_mp[i].y + g_mp[i].h > y) MpFree(i);
    LeaveCriticalSection(&g_mpLk); }
/* does the menu frame px show picture m in its rectangle?  The mean colour distance over the picture's solid places is small (the game's own low-res copy is a smaller version of it) */
static int MpShown(const DWORD *px, const MpPic *m)
{   int x, y, n = 0; unsigned long long d = 0;
    if (!m->mask || !m->ref) return 1;   /* (no solid places found: drawn as named) */
    for (y = m->y; y < m->y + m->h && y < 480; y++) for (x = m->x; x < m->x + m->w && x < 640; x++) if (x >= 0 && y >= 0) { int k = (y - m->y) * m->w + (x - m->x);
        if (m->mask[k]) { DWORD a = px[y * 640 + x], b = m->ref[k]; int dr = (int)((a >> 16) & 255) - (int)((b >> 16) & 255), dg = (int)((a >> 8) & 255) - (int)((b >> 8) & 255), db = (int)(a & 255) - (int)(b & 255);
            d += (unsigned)((dr < 0 ? -dr : dr) + (dg < 0 ? -dg : dg) + (db < 0 ? -db : db)); n++; } }
    return n > 0 && d / n / 3 < 55; }
/* the solid places of picture s on a w x h grid: alpha 255 here and a pixel's step away on every side (the symbol's edge is blended with what is behind it) */
static unsigned char *MpMaskOf(SDL_Surface *s, int w, int h, DWORD **refOut)
{   unsigned char *mk; SDL_Surface *c; int x, y, n = 0; DWORD *ref;
    *refOut = NULL;
    if (w <= 0 || h <= 0 || w > 400 || h > 400) return NULL;
    c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); if (!c) return NULL;
    mk = (unsigned char *)calloc((size_t)w * h, 1); ref = (DWORD *)calloc((size_t)w * h, 4);
    if (!ref) { free(mk); mk = NULL; }
    if (mk) { int dx = c->w / w + 1, dy = c->h / h + 1;
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int sx = (x * 2 + 1) * c->w / (w * 2), sy = (y * 2 + 1) * c->h / (h * 2), k, ok = 1;
            static const int o[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for (k = 0; k < 5 && ok; k++) { int qx = sx + o[k][0] * dx, qy = sy + o[k][1] * dy; if (qx < 0 || qy < 0 || qx >= c->w || qy >= c->h || (((const DWORD *)((const BYTE *)c->pixels + (size_t)qy * c->pitch))[qx] >> 24) != 255) ok = 0; }
            if (ok) { mk[y * w + x] = 1; ref[y * w + x] = ((const DWORD *)((const BYTE *)c->pixels + (size_t)sy * c->pitch))[sx] & 0xffffffu; n++; } }
        if (n < 12) { free(mk); mk = NULL; } }   /* (hardly anything solid: drawn as named) */
    if (!mk) free(ref); else *refOut = ref;
    SDL_DestroySurface(c); return mk; }
/* after the 640 x 480 menu frame px and its strips were drawn (Present) */
static void MpDraw(const DWORD *px)
{   SDL_FRect pic, r; int i, ow = 0, oh = 0, any = 0;
    if (!g_mpN || !g_ren || !px) return;
    MpLock();
    if (g_inRace || g_w != 640 || g_h != 480) { while (g_mpN) MpFree(g_mpN - 1); LeaveCriticalSection(&g_mpLk); return; }
    for (i = 0; i < g_mpN; i++) {   /* (loaded first: the checksum looks at the picture's solid places only) */
        MpPic *m = &g_mp[i];
        if (!m->tex) { SDL_Surface *s; char file[96], *hash; unsigned to = 0; int tinted = 0;   /* ("<file>#RRGGBB": the player's gang logo in his colour - logo_tint.h, ridercol.inc) */
            lstrcpynA(file, m->path, sizeof file); if ((hash = strchr(file, '#')) != NULL) { *hash = 0; to = (unsigned)strtoul(hash + 1, NULL, 16) & 0xffffff; tinted = 1; }
            s = SDL_LoadPNG(file);
            if (s && tinted) { SDL_Surface *a = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); s = a;
                if (s) { int x, y, grey = strstr(file, "logo_") != NULL; for (y = 0; y < s->h; y++) { DWORD *row = (DWORD *)((BYTE *)s->pixels + (size_t)y * s->pitch);
                        for (x = 0; x < s->w; x++) if (row[x] >> 24) row[x] = (row[x] & 0xff000000u) | LogoTint(row[x], to, grey); } } }
            if (s) { m->tex = SDL_CreateTextureFromSurface(g_ren, s); free(m->mask); free(m->ref); m->mask = MpMaskOf(s, m->w, m->h, &m->ref); SDL_DestroySurface(s); if (m->tex) { SDL_SetTextureBlendMode(m->tex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(m->tex, SDL_SCALEMODE_LINEAR); } }
            if (!m->tex) { MpFree(i--); continue; } } }
    for (i = 0; i < g_mpN; i++) {
        MpPic *m = &g_mp[i];
        if (!MpShown(px, m)) continue;   /* (the menu shows something else there - another page: not drawn; named again when it is back) */
        if (!any) { if (!SDL_GetRenderLogicalPresentationRect(g_ren, &pic)) pic.w = 0;
            SDL_SetRenderLogicalPresentation(g_ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED); SDL_SetRenderScale(g_ren, 1.0f, 1.0f);
            SDL_GetRenderOutputSize(g_ren, &ow, &oh); if (pic.w <= 0) { pic.x = 0; pic.y = 0; pic.w = (float)ow; pic.h = (float)oh; } any = 1; }
        r.x = pic.x + m->x * pic.w / 640.0f; r.y = pic.y + m->y * pic.h / 480.0f; r.w = m->w * pic.w / 640.0f; r.h = m->h * pic.h / 480.0f;
        SDL_RenderTexture(g_ren, m->tex, NULL, &r); }
    if (any) WsApplyRenderer();
    LeaveCriticalSection(&g_mpLk); }
