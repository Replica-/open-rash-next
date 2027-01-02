/* world3d.inc - the true-3D world of GPU races (analysis\TRUE3D_PROJECT.md M4; game side src\render\world3d_feed.c, interface src\platform\gpu_api.h).
 * The course (RR_EXTRACT file) becomes a 3D mesh (src\platform\world3d\course3d.h, textures rrx_assets.h) drawn by the Direct3D 11 back end
 * (render3d.h) on the SDL renderer's own device, every frame into a transparent target texture that GpuCompose lays between the background (sky)
 * and the polygons the game still hands over (riders, traffic, debris) + the overlay (HUD).
 * Camera = the game's: the original's projection is a true perspective near the camera (1/scale = 2.07 * (depth - 1.02 segments), the scale table
 * tbl_perspectiveScale), so with the focal length F = 320 frame pixels a segment is W3_L = 2.07 * F lateral units long and the eye stands 1.02 segments past
 * the view's start, camX beside and camY above the road (heights relative to the road at the view's start, like the game's projector).
 * Every race is True 3D (Pseudo 3D is gone from the game, user 2026-11-21; the Course Editor keeps its own flat P3D view); the renderer must be Direct3D 11 (rrddraw.c). */
#include "../world3d/course3d.h"
#include "../world3d/ground_art.h"
#include "../world3d/render3d.h"

#define W3_F   320.0                    /* focal length in projection units (the projector's 320-wide space; x pxPerUnit = frame pixels) */
#define W3_L   (2.07 * W3_F)            /* segment length in lateral units */
#define W3_EYE 1.02                     /* the view depth (segments) at distance 0 = the eye: piece position view start + W3_EYE - 1 (W3Draw) */
#define W3_ZN  20.0                     /* near plane (lateral units) */
/* how far the 3D world is drawn: True 3D is always Far (W3_FAR = 150 segments) - without fog the far course would
   otherwise end as a thin sliver at the horizon, across the backdrop's mountains.  Test switch RR_W3DIST=<segments> */
static double W3Far(void) { const char *e = getenv("RR_W3DIST"); int n = e ? atoi(e) : g_vid.dist == 0 ? 70 : g_vid.dist == 1 ? 105 : W3_FAR; if (n < DD_NORMAL) n = W3_FAR; return n * W3_L; }   /* (Video Options > True 3D detail > Draw distance: near 70 / medium 105 / far 150) */
/* Game Options > Camera: 0 Road (the original: looking down the road), 1 Follow bike (W3Draw: behind the bike, turned the way it travels).  Test switch RR_CAMFOLLOW=0/1 */
static int W3CamFollow(void) { static int env = -2; if (env == -2) { const char *e = getenv("RR_CAMFOLLOW"); env = (e && *e) ? (atoi(e) != 0) : -1; } return env == 1; }   /* (disabled for the time being, user 2026-12-10: the test switch only - to bring it back: return env >= 0 ? env : g_vid.camFollow, and enable the row, modscfg.inc McRowEnabled) */

static C3Course g_w3c; static RxAssets g_w3a; static R3 g_w3r;
static int g_w3hdTrack;   /* the course file's track (t<n>_...): W3Tex looks for the hd\t<n> pictures there - the game's own track number is not set yet (or is the last race's) when the textures are made */
static R3Batch g_w3b[4096]; static int g_w3nb; static C3Batch g_w3cb[4096];
/* the stretch of the game's road ring (RrWorld3DCam.ring): a copy of the course with the ring's live decoration (wall corners, terrain heights - the
   file's differ: they come from time-animated records), its mesh rebuilt whenever that stretch or its decoration changes and drawn instead of the
   static mesh's pieces g_w3lo .. g_w3hi - 1 */
static C3Course g_w3l; static R3Batch g_w3lb[4096]; static int g_w3lnb, g_w3lo = -1, g_w3hi = -1; static void W3ObstDumpLive(void);
static R3Batch g_w3sb[8192]; static int g_w3sbi[8192]; static int g_w3snb;   /* the static batches without that stretch */
static char g_w3meshTag[24];   /* on the segment tracker line (W3MeshTag) */
static int g_w3compiled;   /* this race: 1 = the compiled mesh (cut each frame: W3StaticCut), 0 = built on the fly (the static mesh + the live stretch, W3Live) */
static int g_w3off, g_w3offB, g_w3camB;   /* g_w3camB: the camera follows B (W3Track; the game keeps its half flag on B long after B has rejoined A); the game's road position + g_w3off pieces = the file's piece on road A (g_w3offB: on road B) (W3Track) */
static int g_w3On, g_w3Init, g_w3FadeIn; static void W3StartPal(Pal *p); static int W3GroundY(float x, float z, int k0, unsigned stamp, float *y); static int g_w3Piece0;
static int g_w3forkWant;   /* (the course has the Course Editor's forks: B on its own fitted path - road\course_edit.c CeForksTell, before RR_World3DLoad; forks are always on - user, 2026-12-07) */
__declspec(dllexport) void __stdcall RR_SetForks(int on) { g_w3forkWant = on; }
static int g_w3edRec[128], g_w3nEd;   /* (the Course Editor's forks: first piece, the piece after the last - road\course_edit.c CeForksTell) */
__declspec(dllexport) void __stdcall RR_SetForkPieces(int n, const int *rec) { int i; g_w3nEd = n < 0 ? 0 : n > 64 ? 64 : n; for (i = 0; i < 2 * g_w3nEd; i++) g_w3edRec[i] = rec[i]; }
static int W3EdFork(int k)   /* piece k is on one of the Course Editor's forks */
{   int i; if (!g_w3forkWant) return 0; for (i = 0; i < g_w3nEd; i++) if (k >= g_w3edRec[2 * i] && k < g_w3edRec[2 * i + 1]) return 1; return 0; }
static void CdPrewarm(void);   /* (weather.inc) */
__declspec(dllexport) int __stdcall RR_PrewarmOn(void) { return VidOnDeck() || getenv("RR_PREWARM") != NULL; }   /* (the game, src\assets\resource_cache.c: unpack the course's sprite sets at the load too) */
static void HdPreload(void); static int g_hdPlan; static void HdPlanRun(void); static void HdPlanDone(void);   /* (hdtex.inc) */
static int g_w3texGen;   /* +1 whenever the renderer's textures are dropped (race start): textures made later (car models) know they must be made again */
static RrWorld3DCam g_w3cam; static int g_w3HaveCam;
static SDL_Texture *g_w3tex; static int g_w3tw, g_w3th; static SDL_Texture *g_w3up; static int g_w3uw, g_w3uh;   /* (g_w3up: the picture upscaled to the window's size, R3_Upscale) */

__declspec(dllexport) int __stdcall RR_World3DWanted(void)
{   const char *nm;
    if (!g_gpuOn || !g_ren) return 0;   /* (RR_HEADLESS=1: no renderer - the race runs, nothing is drawn) */
    nm = SDL_GetRendererName(g_ren); return nm && !strcmp(nm, "direct3d11"); }

/* names of every texture of the track (the course file's sprite sets + globals): a polygon the game queued in a world pass (RrGpuQuad.world) with one of
   these textures (or flat) is part of the world the 3D renderer draws; the riders / traffic the same passes sort in keep their own textures */
static unsigned long long *g_w3names; static int g_w3nn;
static int W3NameCmp(const void *a, const void *b) { unsigned long long x = *(const unsigned long long *)a, y = *(const unsigned long long *)b; return x < y ? -1 : x > y; }
static void W3Names(void)
{   int i, cap = 4096; unsigned o;
    free(g_w3names); g_w3nn = 0; g_w3names = (unsigned long long *)malloc(cap * 8);
    if (!g_w3names) return;
    for (i = 0; i < g_w3a.ntex && g_w3nn < cap; i++) memcpy(&g_w3names[g_w3nn++], g_w3a.tex[i].name, 8);   /* (globals: added at load) */
    for (i = 0; i < g_w3a.nset; i++) {
        const RxSet *s = &g_w3a.set[i];
        for (o = 0; o + 0x40 <= s->size && g_w3nn < cap; o += 4) {
            const unsigned *t = (const unsigned *)(s->buf + o);
            if (t[0] == 0xbc614e && t[8] - 1 < 2048 && t[9] - 1 < 2048) memcpy(&g_w3names[g_w3nn++], &t[4], 8);
        }
    }
    qsort(g_w3names, g_w3nn, 8, W3NameCmp); }
static int W3WorldName(const char *name)
{   unsigned long long k; memcpy(&k, name, 8);
    return g_w3names && bsearch(&k, g_w3names, g_w3nn, 8, W3NameCmp) != NULL; }
/* RR_GpuQuad: 1 = leave this polygon to the 3D world */
static int W3Replaces(const RrGpuQuad *q)
{   int r = g_w3On && q->world && (q->levels <= 0 || W3WorldName(q->name));
    if (g_w3On && r && q->levels > 0 && getenv("RR_W3LOGR")) {   /* test switch: the polygons the 3D world replaces (names + frame size, once each) */
        static unsigned long long seen[512]; static int ns; unsigned long long k = 0; int i;
        memcpy(&k, q->name, 8);
        for (i = 0; i < ns && seen[i] != k; i++) ;
        if (i == ns && ns < 512) { seen[ns++] = k; LOG("world3d 3D: '%.8s' %dx%d at %.0f,%.0f %.0f,%.0f %.0f,%.0f %.0f,%.0f", q->name, q->w, q->h, q->x[0], q->y[0], q->x[1], q->y[1], q->x[2], q->y[2], q->x[3], q->y[3]); }
    }
    if (g_w3On && !r && getenv("RR_W3LOGQ")) {   /* test switch: the polygons still drawn in 2D (names, once each) */
        static unsigned long long seen[512]; static int ns; unsigned long long k = 0; int i;
        if (q->levels > 0) memcpy(&k, q->name, 8); else k = 0x544146ull | ((unsigned long long)q->colour << 32) | ((unsigned long long)q->world << 40);
        for (i = 0; i < ns && seen[i] != k; i++) ;
        if (i == ns && ns < 512) { seen[ns++] = k; if (q->levels > 0) LOG("world3d 2D: '%.8s' world %d %dx%d", q->name, q->world, q->w, q->h); else LOG("world3d 2D: flat colour %d world %d", q->colour, q->world); }
    }
    return r; }

static unsigned char *g_w3ring;   /* forks on: per piece, the game's own ring has the split there (W3Live; course3d.h C3_SoftFrames) */
static void W3FreeSoft(void)   /* the live copy's own arrays (forks on) */
{   if (g_w3l.soft) { free(g_w3l.frame); free(g_w3l.frameB); free(g_w3l.pairA); free(g_w3l.pairB); }
    else { if (g_w3l.frame != g_w3c.frame) free(g_w3l.frame); if (g_w3l.frameB != g_w3c.frameB) free(g_w3l.frameB); if (g_w3l.pairA != g_w3c.pairA) free(g_w3l.pairA); if (g_w3l.pairB != g_w3c.pairB) free(g_w3l.pairB); }
    free(g_w3l.other); free(g_w3ring); g_w3ring = NULL;
    g_w3l.frame = g_w3l.frameB = NULL; g_w3l.pairA = g_w3l.pairB = NULL; g_w3l.other = NULL; g_w3l.soft = 0; }
static int g_w3livePend, g_w3pendLo, g_w3pendHi, g_w3pendNb;   /* a step spread over three frames (W3Live): 1 = the stretch put together in g_w3l, the GPU still drawing the old one;
                                                                    2 = handed to the GPU, the grass still the old stretch's */
static void W3Free(void)
{   W3FreeSoft(); free(g_w3l.piece); free(g_w3l.v); free(g_w3l.vpiece); memset(&g_w3l, 0, sizeof g_w3l); g_w3lnb = 0; g_w3lo = g_w3hi = -1; g_w3livePend = 0;   /* (its frames / frameB are g_w3c's) */
    free(g_w3c.piece); free(g_w3c.frame); free(g_w3c.frameB); C3_VFree(&g_w3c); free(g_w3c.bdead); free(g_w3c.bfit); free(g_w3c.pairA); free(g_w3c.pairB); free(g_w3c.bldg); memset(&g_w3c, 0, sizeof g_w3c);
    free(g_w3a.file); free(g_w3a.bind); free(g_w3a.ext); memset(&g_w3a, 0, sizeof g_w3a); }

/* ---- new buildings (urban tracks): generated facades in place of the course's (course3d.h C3_FacadeVary) - six kinds of wall (brick, stucco, concrete
   with balconies, stone with arched windows, a glass office tower, painted clapboard) in several colours, rows of windows (frames, sills, glass with
   the sky in it, blinds), a cornice, and a ground floor (a shop with its sign and awning, a cafe, a glass lobby, a garage).
   Texture alpha marks what lights up at night (render3d.h): 0.75 = a window (some of them, at random), 0.65 = a sign.  Also the course's own facades:
   their dark glass is found (W3WindowMask) and some windows marked the same way ---- */
#define GF_W 256
#define GF_H 512
#define GF_N 24
static unsigned *g_gfPx[GF_N];
static unsigned GfRgba(int r, int g, int b, int a)
{   if (r < 0) r = 0; if (r > 255) r = 255; if (g < 0) g = 0; if (g > 255) g = 255; if (b < 0) b = 0; if (b > 255) b = 255;
    return (unsigned)r | ((unsigned)g << 8) | ((unsigned)b << 16) | ((unsigned)a << 24); }
static float GfRnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return ((*s >> 8) & 0xffff) / 65535.0f; }
static int GfHash(int x, int y, unsigned s) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return (int)((h ^ (h >> 16)) & 255); }
static void GfPut(unsigned *p, int X, int Y, int r, int g, int b, int a) { if (X >= 0 && X < GF_W && Y >= 0 && Y < GF_H) p[Y * GF_W + X] = GfRgba(r, g, b, a); }
static void GfBox(unsigned *p, int x0, int y0, int x1, int y1, int r, int g, int b, int a) { int X, Y; for (Y = y0; Y <= y1; Y++) for (X = x0; X <= x1; X++) GfPut(p, X, Y, r, g, b, a); }
enum { GF_BRICK, GF_STUCCO, GF_CONCRETE, GF_STONE, GF_GLASS, GF_CLAP };
/* the wall's own texture: colour wc, kind st */
static void GfWall(unsigned *p, int st, const int *wc, unsigned s)
{   int X, Y;
    for (Y = 0; Y < GF_H; Y++) for (X = 0; X < GF_W; X++) {
        int n = GfHash(X, Y, s) % 17 - 8, r = wc[0], g = wc[1], b = wc[2], v = 0;
        switch (st) {
        case GF_BRICK: { int row = Y / 8, off = (row & 1) * 11, bx = (X + off) / 22;
            if ((Y % 8) == 7 || ((X + off) % 22) == 21) { r = 168; g = 162; b = 150; n /= 2; }   /* mortar */
            else v = GfHash(bx, row, s + 7) % 34 - 17; break; }   /* each brick a little different */
        case GF_STUCCO: v = GfHash(X / 24, Y / 24, s + 3) % 10 - 5; n = n * 2 / 3; break;
        case GF_CONCRETE: v = GfHash(X / 64, Y / 64, s + 5) % 14 - 7 - (GfHash(X / 3, 0, s) % 10) * (Y % 64) / 64;   /* panels, rain streaks */
            if ((X % 64) == 0 || (Y % 64) == 0) v -= 26; break;
        case GF_STONE: { int row = Y / 18, off = (row & 1) * 17, bx = (X + off) / 34;
            if ((Y % 18) == 17 || ((X + off) % 34) == 33) v = -30; else v = GfHash(bx, row, s + 9) % 20 - 10; break; }
        case GF_GLASS: v = (GF_H - Y) / 12 - 18; n /= 3; break;
        case GF_CLAP: { int k = Y % 9; v = k == 8 ? -40 : k == 0 ? 14 : 6 - k; n /= 2; break; } }
        p[Y * GF_W + X] = GfRgba(r + v + n, g + v + n, b + v + n, 255); } }
/* a window x0..x1 / y0..y1: frame, glass (the sky reflected, darker low down), maybe blinds, glazing bars; lit = marked to light up at night */
static void GfWindow(unsigned *p, int x0, int y0, int x1, int y1, const int *fc, int lit, int blinds, int arch, int bars, unsigned s)
{   int X, Y, w = x1 - x0, h = y1 - y0;
    GfBox(p, x0 - 3, y0 - 3, x1 + 3, y1 + 3, fc[0], fc[1], fc[2], 255);   /* frame */
    for (Y = y0; Y <= y1; Y++) for (X = x0; X <= x1; X++) {
        float k = (float)(Y - y0) / (h + 1), refl = ((X - x0) * 2 + (Y - y0)) % 40 < 7 ? 26.0f : 0.0f; int r, g, b;
        if (arch && Y - y0 < w / 2) { float dx = (X - x0 - w * 0.5f) / (w * 0.5f), dy = (Y - y0 - w * 0.5f) / (w * 0.5f); if (dx * dx + dy * dy > 1) continue; }   /* a round top */
        r = (int)(96 - 58 * k + refl); g = (int)(116 - 66 * k + refl); b = (int)(142 - 70 * k + refl);
        if (blinds && (Y - y0) < h * 0.55f) { int on = ((Y - y0) % 4) < 3; r = on ? 182 : 120; g = on ? 172 : 112; b = on ? 150 : 98; }   /* blinds half down */
        if (bars && (X == x0 + w / 2 || X == x0 + w / 2 + 1 || (bars > 1 && Y == y0 + h / 2))) { p[Y * GF_W + X] = GfRgba(fc[0], fc[1], fc[2], 255); continue; }
        p[Y * GF_W + X] = GfRgba(r + GfHash(X, Y, s) % 7, g + GfHash(X, Y, s) % 7, b, lit ? 0xBF : 255); } }
/* the ground floor y0 .. GF_H: kind gk (0 shop, 1 cafe, 2 lobby, 3 garage) */
static void GfGround(unsigned *p, int gk, int y0, const int *wc, int t, unsigned *s)
{   static const int awns[7][3] = { { 185, 32, 32 }, { 30, 115, 62 }, { 32, 64, 155 }, { 205, 145, 32 }, { 125, 42, 125 }, { 45, 45, 45 }, { 20, 120, 130 } };
    const int *aw = awns[(t * 3 + gk) % 7]; int X, Y, door = 16 + (int)(GfRnd(s) * (GF_W - 80)), sb[3];
    sb[0] = 25 + (int)(GfRnd(s) * 45); sb[1] = 20 + (int)(GfRnd(s) * 45); sb[2] = 30 + (int)(GfRnd(s) * 70);
    for (Y = y0; Y < GF_H; Y++) for (X = 0; X < GF_W; X++) {
        unsigned *q = &p[Y * GF_W + X]; int dy = Y - y0, n = GfHash(X, Y, (unsigned)t) % 9 - 4;
        if (gk == 3) {   /* a garage: a roll-up door of slats, a small door beside it, a lit name board */
            if (X >= 24 && X < 184 && dy >= 26) *q = ((dy - 26) % 9) == 8 ? GfRgba(70, 72, 74, 255) : GfRgba(132 + n, 134 + n, 136 + n, 255);
            else if (X >= 204 && X < 236 && dy >= 40) *q = X == 204 || X == 235 || dy == 40 ? GfRgba(50, 48, 46, 255) : GfRgba(92 + n, 70 + n, 52 + n, 255);
            else if (dy < 14) *q = GfRgba(sb[0] + 60, sb[1] + 60, sb[2] + 60, 0xA6);
            else *q = GfRgba(wc[0] - 30 + n, wc[1] - 30 + n, wc[2] - 30 + n, 255);
            continue; }
        if (gk == 2) {   /* a lobby: a canopy, tall glass doors (lit), a stone surround and step */
            if (dy < 18) *q = GfRgba(40 + n, 40 + n, 44 + n, 255);
            else if (Y >= GF_H - 10) *q = GfRgba(150 + n, 146 + n, 140 + n, 255);
            else if (X >= 60 && X < 196) *q = ((X - 60) % 34) < 3 ? GfRgba(180, 170, 140, 255) : GfRgba(150 + dy / 4, 140 + dy / 4, 110 + dy / 5, 0xBF);
            else *q = GfRgba(170 + n, 166 + n, 158 + n, 255);
            continue; }
        if (dy < 30) *q = GfRgba(sb[0], sb[1], sb[2], 255);   /* sign band */
        else if (dy < 52) {   /* awning: stripes (shop) or a scalloped solid one (cafe) */
            int sh = dy > 46 ? 40 : 0;
            if (gk == 1) { int sc = dy > 44 && ((X % 16) - 8) * ((X % 16) - 8) + (dy - 44) * (dy - 44) * 4 > 64; *q = sc ? GfRgba(wc[0] - 40, wc[1] - 40, wc[2] - 40, 255) : GfRgba(aw[0] - sh, aw[1] - sh, aw[2] - sh, 255); }
            else *q = ((X / 16) & 1) ? GfRgba(aw[0] - sh, aw[1] - sh, aw[2] - sh, 255) : GfRgba(235 - sh, 232 - sh, 225 - sh, 255); }
        else if (Y >= GF_H - 12) *q = GfRgba(40, 38, 36, 255);   /* kick plate */
        else if (X >= door && X < door + 44) *q = (X <= door + 1 || X >= door + 42 || dy < 58) ? GfRgba(60, 50, 45, 255) : GfRgba(74, 60, 48, (X - door) % 20 < 15 && dy < 116 ? 0xBF : 255);   /* door */
        else if ((X % 64) < 4 || dy < 58) *q = GfRgba(70, 66, 62, 255);   /* mullions */
        else { int item = ((X / 12) * 7 + (dy / 14) * 13 + t * 5) % 9;   /* display windows (lit): goods / tables */
            *q = item < 2 && dy > 96 ? GfRgba(150 + item * 40, 90 + t * 5, 70 + item * 60, 0xBF) : GfRgba(84 + dy / 5, 92 + dy / 5, 104 + dy / 5, 0xBF); } }
    if (gk <= 1) { int letters = 4 + (int)(GfRnd(s) * 6), sx = 18 + (int)(GfRnd(s) * 30), L;   /* the sign's lettering (lights up) */
        for (L = 0; L < letters; L++) for (Y = y0 + 7; Y < y0 + 23; Y++) for (X = sx + L * 21; X < sx + L * 21 + 15 && X < GF_W - 8; X++) {
            int lx = X - sx - L * 21, ly = Y - y0 - 7, shape = (L * 7 + t * 3) % 4, on;
            on = lx < 3 || ly < 2 || ly > 13 || (shape == 0 && (ly == 7 || ly == 8)) || (shape == 1 && lx > 11) || (shape == 2 && lx == ly) || (shape == 3 && (ly == 7 || lx > 11));
            if (on) p[Y * GF_W + X] = GfRgba(255 - (t * 37) % 90, 220 - (t * 53) % 140, 120 + (t * 29) % 130, 0xA6); } } }
/* the City set (user, 2026-11-14: "replace the buildings in the city ... a variety of different buildings ... signs that stick out, with some neon
   signs, get fooocus to generate them"; the rules: CITY_SCENERY.md): <mod>\hd\city\FAC<nn>.png (512 x 1024 facades) and SGN<nn>.png (256 x 768
   projecting signs), made by analysis\city_hd\scripts\facades.py.  RGBA, the alpha byte a texel code the shader reads (render3d.h: 255 wall,
   0xB2 window glass, 0x99 shop window, 0xA6 sign lettering, 0x8C neon tube, 0 none); a facade's texels (0,0) / (1,0) = its layout (alpha 0xFE).
   Returns 1 when facades were found (they replace the drawn GENFAC set).  Test switch RR_W3NOCITY=1: the drawn set */
static char g_mwDir[3][MAX_PATH]; static int g_mwNDir; static void MwDirs(void);   /* (menuwide.inc: the mod's folders) */
static int W3LoadCityArt(void)
{   char dir[MAX_PATH], p[MAX_PATH]; int d;
    if (getenv("RR_W3NOCITY")) return 0;
    if (g_mwNDir < 0) MwDirs();
    dir[0] = 0;
    for (d = 0; d < g_mwNDir && !dir[0]; d++) { DWORD at; _snprintf(p, sizeof p - 1, "%s\\hd\\city", g_mwDir[d]); p[sizeof p - 1] = 0;
        at = GetFileAttributesA(p); if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) strcpy(dir, p); }
    if (!dir[0]) return 0;
    C3G_AheadDir(dir); C3_CityArt(&g_w3a, dir); C3G_AheadDone();   /* (ground_art.h: the Course Editor loads the same) */
    LOG("world3d: City set from %s: %d facades, %d signs", dir, g_w3a.ngen, g_w3a.nsign);
    return g_w3a.ngen > 0; }
/* the rocks' texture (course3d.h C3_Rock, on the dirt: user, "make them actual rocks or models textured rocks"): 128 x 128, wrapping - a grey stone,
   blotched in two scales, dark cracks, light grains, a few lichen spots; the rock's own colour tints it */
static unsigned g_rockPx[128 * 128]; static unsigned W3Rgba(float r, float g, float b, float a);
static float W3RockN(float x, float y, int o)   /* wrapping value noise over a 128 cell period */
{   int xi = (int)floorf(x), yi = (int)floorf(y), P = o; float fx = x - xi, fy = y - yi, v[4]; int k;
    for (k = 0; k < 4; k++) { unsigned a = (unsigned)(((xi + (k & 1)) % P + P) % P), b = (unsigned)(((yi + (k >> 1)) % P + P) % P), h = a * 374761393u + b * 668265263u + (unsigned)o * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; v[k] = (h & 65535u) / 65535.0f; }
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return (v[0] + (v[1] - v[0]) * fx) + ((v[2] + (v[3] - v[2]) * fx) - (v[0] + (v[1] - v[0]) * fx)) * fy; }
static void W3RockTex(void)
{   int x, y; RxTex *t;
    g_w3a.rockTex = -1;
    if (g_w3a.ntex >= 8192) return;
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) {
        float b = W3RockN(x / 32.0f, y / 32.0f, 4) * 0.5f + W3RockN(x / 8.0f, y / 8.0f, 16) * 0.3f + W3RockN((float)x, (float)y, 128) * 0.2f;
        float cr = W3RockN(x / 16.0f + 3.3f, y / 16.0f, 8), crack = cr > 0.48f && cr < 0.52f ? 0.55f : 1.0f, li = W3RockN(x / 6.0f, y / 6.0f, 21);
        float r = (0.52f + 0.42f * b) * crack, g = (0.50f + 0.40f * b) * crack, bl = (0.47f + 0.36f * b) * crack;
        if (li > 0.82f) { r = r * 0.6f + 0.30f; g = g * 0.6f + 0.33f; bl = bl * 0.6f + 0.22f; }   /* (lichen) */
        g_rockPx[y * 128 + x] = W3Rgba(r, g, bl, 1); }
    t = &g_w3a.tex[g_w3a.ntex]; memset(t, 0, sizeof *t);
    strcpy(t->name, "GENROCK"); t->w = 128; t->h = 128; t->gen = g_rockPx; t->gpu = -1;
    g_w3a.rockTex = g_w3a.ntex++; }
static void W3GroundArt(void)   /* the extra ground pictures (ground_art.h: REDWOOD) from the mod's hd\ground */
{   char p[MAX_PATH]; int d, n;
    if (g_mwNDir < 0) MwDirs();
    for (d = 0; d < g_mwNDir; d++) { DWORD at; _snprintf(p, sizeof p - 1, "%s\\hd\\ground", g_mwDir[d]); p[sizeof p - 1] = 0;
        at = GetFileAttributesA(p); if (at == INVALID_FILE_ATTRIBUTES || !(at & FILE_ATTRIBUTE_DIRECTORY)) continue;
        _snprintf(p, sizeof p - 1, "%s\\hd", g_mwDir[d]); p[sizeof p - 1] = 0;
        {   char q[MAX_PATH]; _snprintf(q, sizeof q - 1, "%s\\ground", p); q[sizeof q - 1] = 0; C3G_AheadDir(q);
            if (g_c3GroundTrack > 0) { _snprintf(q, sizeof q - 1, "%s\\t%d\\ground", p, g_c3GroundTrack); q[sizeof q - 1] = 0; C3G_AheadDir(q); } }
        n = C3_GroundArt(&g_w3a, p); C3G_AheadDone(); LOG("world3d: %d extra ground pictures from %s\\ground (trees: %d)", n, p, g_w3a.groundTree[0] != 0); return; }
    C3_GroundArt(&g_w3a, NULL); }
static void W3GenFacades(int urban)
{   static const int pal[6][4][3] = {
        { { 150, 70, 54 }, { 122, 56, 44 }, { 176, 112, 72 }, { 104, 74, 64 } },          /* brick: red, dark red, buff, brown */
        { { 214, 204, 180 }, { 206, 170, 160 }, { 176, 196, 172 }, { 226, 222, 210 } },    /* stucco: cream, pink, sage, white */
        { { 150, 150, 152 }, { 126, 128, 132 }, { 170, 164, 154 }, { 112, 118, 124 } },    /* concrete */
        { { 196, 178, 140 }, { 170, 166, 158 }, { 182, 160, 128 }, { 140, 136, 130 } },    /* stone: sandstone, grey, ochre, slate */
        { { 54, 92, 104 }, { 48, 68, 98 }, { 96, 82, 62 }, { 70, 84, 90 } },               /* glass: teal, blue, bronze, grey */
        { { 150, 182, 208 }, { 220, 206, 140 }, { 160, 204, 180 }, { 186, 166, 204 } } };  /* clapboard: blue, yellow, mint, lavender */
    static const int trims[4][3] = { { 236, 232, 222 }, { 60, 56, 54 }, { 120, 40, 36 }, { 46, 70, 60 } };
    int t; g_w3a.gen0 = g_w3a.ntex; g_w3a.ngen = 0; g_w3a.sign0 = g_w3a.ntex; g_w3a.nsign = 0;
    if (!urban) return;
    if (W3LoadCityArt()) return;   /* the City set (Fooocus, CITY_SCENERY.md) in place of the drawn ones */
    for (t = 0; t < GF_N && g_w3a.ntex < 8192; t++) {
        unsigned s = 777u + (unsigned)t * 131u, *p; RxTex *x; int st = t % 6, ci = (t / 6) % 4, gk, top = 22, shop = 128, floors, cols, fl, f, c, X;
        const int *wc = pal[st][ci], *fc = st == GF_STUCCO || st == GF_CLAP ? trims[(t / 6 + st) % 4] : trims[(t + 1) % 2];
        if (!(p = (unsigned *)realloc(g_gfPx[t], GF_W * GF_H * 4))) break;
        g_gfPx[t] = p;
        gk = st == GF_GLASS ? 2 : (st == GF_CONCRETE && ci == 3) ? 3 : ((t * 7 / 3) % 2 ? 1 : 0);   /* the ground floor */
        if (st == GF_STONE && ci == 1) gk = 2;
        floors = st == GF_GLASS ? 9 : st == GF_CLAP ? 3 + (t & 1) : 5 + (int)(GfRnd(&s) * 3);
        cols = st == GF_GLASS ? 4 : st == GF_CLAP ? 2 + (t & 1) : 3 + (int)(GfRnd(&s) * 3);
        fl = (GF_H - shop - top) / floors;
        GfWall(p, st, wc, s);
        for (f = 0; f < floors; f++) for (c = 0; c < cols; c++) {
            int cw = GF_W / cols, y0 = top + f * fl, lit = GfRnd(&s) < 0.4f, blinds = GfRnd(&s) < 0.35f;
            if (st == GF_GLASS) {   /* curtain wall: a panel per bay, mullions and a spandrel band per floor */
                int x0 = c * cw + 3, x1 = (c + 1) * cw - 4, Y, XX;
                for (Y = y0; Y < y0 + fl; Y++) for (XX = c * cw; XX < (c + 1) * cw; XX++) {
                    int mull = XX < x0 || XX > x1, span = Y - y0 >= fl - 10, n = GfHash(XX, Y, s) % 5;
                    if (mull) GfPut(p, XX, Y, 78, 84, 90, 255);
                    else if (span) GfPut(p, XX, Y, wc[0] / 2 + 10 + n, wc[1] / 2 + 10 + n, wc[2] / 2 + 12 + n, 255);
                    else { float k = (float)(Y - y0) / fl, sky = 1.0f - (float)Y / GF_H; int rf = ((XX + Y) % 60) < 9 ? 24 : 0;
                        GfPut(p, XX, Y, (int)(wc[0] + 70 * sky - 30 * k) + rf + n, (int)(wc[1] + 80 * sky - 30 * k) + rf + n, (int)(wc[2] + 90 * sky - 30 * k) + rf + n, lit ? 0xBF : 255); } }
                continue; }
            {   int x0 = c * cw + cw / 4, x1 = c * cw + cw * 3 / 4, wy0 = y0 + fl / 5, wy1 = y0 + fl * 4 / 5, arch = st == GF_STONE && (f == floors - 1 || ci != 1);
                if (st == GF_CLAP) { x0 = c * cw + cw / 5; x1 = c * cw + cw * 4 / 5; }   /* wide windows with shutters */
                GfWindow(p, x0, wy0, x1, wy1, fc, lit, blinds, arch, x1 - x0 > 40 ? 1 + (st == GF_CLAP) : 0, s + (unsigned)(f * 31 + c));
                GfBox(p, x0 - 6, wy1 + 4, x1 + 6, wy1 + 7, fc[0] + 20, fc[1] + 20, fc[2] + 20, 255);   /* sill */
                if (st == GF_BRICK || st == GF_STONE) GfBox(p, x0 - 4, wy0 - 8, x1 + 4, wy0 - 5, wc[0] + 30, wc[1] + 30, wc[2] + 26, 255);   /* lintel */
                if (st == GF_CLAP) { GfBox(p, x0 - 14, wy0, x0 - 6, wy1, fc[0] / 2 + 30, fc[1] / 2 + 60, fc[2] / 2 + 40, 255); GfBox(p, x1 + 6, wy0, x1 + 14, wy1, fc[0] / 2 + 30, fc[1] / 2 + 60, fc[2] / 2 + 40, 255); }
                if (st == GF_CONCRETE && f > 0 && (c + f) % 2 == 0) {   /* a balcony: slab and railing */
                    int Y2; GfBox(p, x0 - 10, wy1 + 2, x1 + 10, wy1 + 6, 96, 96, 98, 255);
                    for (Y2 = wy1 - 14; Y2 < wy1 + 2; Y2++) for (X = x0 - 10; X <= x1 + 10; X++) if (Y2 == wy1 - 14 || (X % 6) == 0) GfPut(p, X, Y2, 52, 54, 58, 255); } } }
        for (X = 0; X < GF_W; X++) {   /* the cornice (stone: dentils) */
            int Y; for (Y = 0; Y < top; Y++) { int k = Y < 4 ? 36 : Y > top - 5 ? 24 : (st == GF_STONE && (X % 12) < 6 && Y > 8 && Y < 14) ? 30 : -24;
                GfPut(p, X, Y, wc[0] * 3 / 4 + k, wc[1] * 3 / 4 + k, wc[2] * 3 / 4 + k, 255); } }
        if (st == GF_BRICK && (t & 1)) { int px0 = 8 + (int)(GfRnd(&s) * 8); GfBox(p, px0, top, px0 + 3, GF_H - shop - 1, 70, 72, 74, 255); }   /* a downpipe */
        GfGround(p, gk, GF_H - shop, wc, t, &s);
        x = &g_w3a.tex[g_w3a.ntex++]; memset(x, 0, sizeof *x);
        _snprintf(x->name, sizeof x->name, "GENFAC%02d", t); x->name[8] = 0; x->w = GF_W; x->h = GF_H; x->gen = p; x->gpu = -1; x->facade = 1; g_w3a.ngen++; }
    if (getenv("RR_W3FACDUMP")) {   /* test switch RR_W3FACDUMP=<folder>: the generated facades as .bmp files */
        char fn[MAX_PATH]; int k; for (k = 0; k < g_w3a.ngen; k++) { FILE *o; BITMAPFILEHEADER bh; BITMAPINFOHEADER ih; int Y;
            _snprintf(fn, sizeof fn, "%s\\genfac%02d.bmp", getenv("RR_W3FACDUMP"), k); fn[sizeof fn - 1] = 0; if (!(o = fopen(fn, "wb"))) continue;
            memset(&bh, 0, sizeof bh); memset(&ih, 0, sizeof ih); bh.bfType = 0x4d42; bh.bfOffBits = sizeof bh + sizeof ih; bh.bfSize = bh.bfOffBits + GF_W * GF_H * 4;
            ih.biSize = sizeof ih; ih.biWidth = GF_W; ih.biHeight = GF_H; ih.biPlanes = 1; ih.biBitCount = 32;
            fwrite(&bh, sizeof bh, 1, o); fwrite(&ih, sizeof ih, 1, o);
            for (Y = GF_H - 1; Y >= 0; Y--) { int X2; for (X2 = 0; X2 < GF_W; X2++) { unsigned c = g_gfPx[k][Y * GF_W + X2], bgr = ((c & 255) << 16) | (c & 0xff00) | ((c >> 16) & 255);
                if ((c >> 24) == 0xBF) bgr = (bgr & 0xfefefe) / 2 + 0x606000; fwrite(&bgr, 4, 1, o); } }   /* (lit windows tinted yellow) */
            fclose(o); } }
    LOG("world3d: %d generated facades", g_w3a.ngen); }
/* the course's own facade pictures: dark glass (dark, not reddish) in pieces of window size; some of them (a fixed random choice) marked to light up */
static void W3WindowMask(unsigned *px, int w, int h, unsigned seed)
{   unsigned char *m = (unsigned char *)calloc((size_t)w * h, 1); int *st = (int *)malloc(sizeof(int) * w * h), *ls = (int *)malloc(sizeof(int) * w * h), i, n = w * h;
    if (!m || !st || !ls) { free(m); free(st); free(ls); return; }
    for (i = 0; i < n; i++) { unsigned c = px[i]; int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255; if ((c >> 24) == 255 && r + g + b < 230 && b + 6 >= r) m[i] = 1; }
    for (i = 0; i < n; i++) if (m[i] == 1) {   /* each piece of glass (flood fill): window sized -> lit or not */
        int sp = 0, cnt = 0, j, lit, bx0 = w, bx1 = 0, by0 = h, by1 = 0; st[sp++] = i; m[i] = 2;
        while (sp) { int k = st[--sp], x = k % w, y = k / w; ls[cnt++] = k; if (x < bx0) bx0 = x; if (x > bx1) bx1 = x; if (y < by0) by0 = y; if (y > by1) by1 = y;
            if (x > 0 && m[k - 1] == 1) { m[k - 1] = 2; st[sp++] = k - 1; } if (x < w - 1 && m[k + 1] == 1) { m[k + 1] = 2; st[sp++] = k + 1; }
            if (y > 0 && m[k - w] == 1) { m[k - w] = 2; st[sp++] = k - w; } if (y < h - 1 && m[k + w] == 1) { m[k + w] = 2; st[sp++] = k + w; } }
        {   int bw = bx1 - bx0 + 1, bh = by1 - by0 + 1;   /* a window: not too big, roughly a filled rectangle, not a long thin band */
            lit = cnt >= n / 2000 + 4 && cnt <= n / 45 && bw <= w / 3 && bh <= h / 3 && cnt * 10 >= bw * bh * 6 && bw <= bh * 3 && bh <= bw * 4 && GfRnd(&seed) < 0.38f; }   /* (bigger dark areas: doorways, shaded walls - not windows) */
        if (lit) for (j = 0; j < cnt; j++) px[ls[j]] = (px[ls[j]] & 0xFFFFFFu) | 0xBF000000u; }
    free(m); free(st); free(ls); }
/* trees, bushes, lamp posts, poles: their pictures have a shadow painted at the foot (a near-black blob trailing left).  It is taken out (W3GpuTex)
   and each of them casts a real one instead, away from the sun (W3CasterShadows) */
static void W3Casters(void);   /* (below) */
static void W3HydHideLive(void); static void W3Hydrants(void);   /* (below: the fire hydrants) */
static int W3IsCaster(const char *nm)
{   static const char *pre[] = { "TREE", "TREO", "BUSH", "BSH", "LAMPPST", "LMPPST", "PRKGLMP", "STRTLTE", "TELE", "TLIGHTTR" }; int i;
    for (i = 0; i < (int)(sizeof pre / sizeof pre[0]); i++) if (!strncmp(nm, pre[i], strlen(pre[i]))) return 1;
    return 0; }
/* the painted shadow: dark navy (the original's 8,24,40 / 14,24,30; the HD pictures' the same), in the bottom fifth -> transparent.  Only the bluish
   texels: the dark foliage and trunks there are neutral black (user, 2026-11-15: "this bush is floating" - taking every dark texel cut its foot off) */
static void W3StripShadow(unsigned *px, int w, int h, const char *nm)
{   int x, y;
    for (y = h * 4 / 5; y < h; y++) for (x = 0; x < w; x++) { unsigned c = px[y * w + x]; int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;
        if ((c >> 24) >= 128 && r + g + b < 330 && b >= g + 6 && b >= r + 10) px[y * w + x] = c & 0x00ffffffu; }
    if (!strncmp(nm, "TREO", 4)) nm = "TREE";   /* (the oaks) */
    if (!strncmp(nm, "TREE", 4) && !getenv("RR_OLDTREESHADOW")) {   /* (a tree with a bare trunk: the neutral black of its painted shadow too - ragged black patches on the lawns, 2026-12-30: all that lies beside the trunk's foot) */
        int y0 = -1, l0 = 0, h0 = w, e;
        for (y = h * 74 / 100; y < h * 95 / 100; y++) { int lo = w, hi = -1, nn = 0; for (x = 0; x < w; x++) if ((px[y * w + x] >> 24) >= 128) { if (x < lo) lo = x; if (x > hi) hi = x; nn++; } if (nn && hi - lo < h0 - l0) { l0 = lo; h0 = hi; y0 = y; } }
        if (y0 >= 0 && h0 - l0 <= w / 7) { e = (h0 - l0 + 1) / 2 + 2; for (y = y0; y < h; y++) for (x = 0; x < w; x++) if (x < l0 - e || x > h0 + e) px[y * w + x] &= 0x00ffffffu;
            if (!getenv("RR_OLDTREEFOOT")) {   /* (and the shadow left between those lines: a black box round the trunk's foot, 2026-12-29 Peninsula 1375 - the dark beside the trunk, and the rows under it that are all dark) */
#define W3_DK(c) ((c) >> 24 < 128 || ((c) & 255) + ((c) >> 8 & 255) + ((c) >> 16 & 255) < 132)
                for (y = y0; y < h; y++) { for (x = l0 - e < 0 ? 0 : l0 - e; x < l0; x++) { if (!W3_DK(px[y * w + x])) break; px[y * w + x] &= 0x00ffffffu; } for (x = h0 + e >= w ? w - 1 : h0 + e; x > h0; x--) { if (!W3_DK(px[y * w + x])) break; px[y * w + x] &= 0x00ffffffu; } }
                for (y = h - 1; y > y0; y--) { int nl = 0, na = 0; for (x = l0; x <= h0; x++) { if (px[y * w + x] >> 24 >= 128) na++; if (!W3_DK(px[y * w + x])) nl++; } if (na && nl * 4 > h0 - l0) break; for (x = 0; x < w; x++) px[y * w + x] &= 0x00ffffffu; } } } }
#undef W3_DK
    if (strncmp(nm, "TREE", 4) && strncmp(nm, "BUSH", 4) && strncmp(nm, "BSH", 3) && !getenv("RR_OLDPOLESHADOW")) {   /* (a lamp, a pole, traffic lights: the rest of the painted shadow - its neutral black specks were left lying by the
                                                                     post, 2026-12-27 "Fix 2": all that lies beyond the foot, and what is dark from the outside in; RR_OLDPOLESHADOW=1 as before) */
        int lo = w, hi = -1, m, sd;
        for (y = h * 70 / 100; y < h * 78 / 100; y++) for (x = 0; x < w; x++) if ((px[y * w + x] >> 24) >= 128) { if (x < lo) lo = x; if (x > hi) hi = x; }
        if (hi < lo || hi - lo > w / 3) return;
        m = (hi - lo + 1) * 3 / 2;
        for (y = h * 4 / 5; y < h; y++) for (sd = 0; sd < 2; sd++) for (x = sd ? w - 1 : 0; sd ? x > hi : x < lo; x += sd ? -1 : 1) { unsigned c = px[y * w + x]; int s = (int)((c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255));
            if ((c >> 24) < 128 || s < 190 || x < lo - m || x > hi + m) px[y * w + x] = c & 0x00ffffffu; else break; } } }
/* a big cut-out standing up (a tree, a bush), smoothed close by (render3d.h psmain, VO.b): the see-through pixels round it take the colour of the leaves beside them, three pixels out - the picture's
   own pale / black key colour there made a fringe */
static void W3Bleed(unsigned *px, int w, int h, const RxTex *x)
{   int ps, i, n = 0, m, *l; unsigned char *f; if (h < 500 || x->facade || !(x->key || W3IsCaster(x->name))) return;
    if (!(f = (unsigned char *)malloc((size_t)w * h)) || !(l = (int *)malloc(sizeof(int) * w * h))) { free(f); return; }
    for (i = 0; i < w * h; i++) f[i] = (px[i] >> 24) >= 128;
    for (ps = 0; ps < 3; ps++) { for (m = 0, i = 0; i < w * h; i++) if (!f[i]) { int X = i % w, Y = i / w, dx, dy; n = 0; { int r = 0, g = 0, b = 0;
            for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++) if (X + dx >= 0 && X + dx < w && Y + dy >= 0 && Y + dy < h && f[i + dy * w + dx] == 1) { unsigned c = px[i + dy * w + dx]; r += c & 255; g += c >> 8 & 255; b += c >> 16 & 255; n++; }
            if (n) { px[i] = (px[i] & 0xff000000u) | (unsigned)(b / n) << 16 | (unsigned)(g / n) << 8 | (unsigned)(r / n); l[m++] = i; } } }
        for (i = 0; i < m; i++) f[l[i]] = 1; }
    free(f); free(l); }
/* the renderer texture of course texture t (made on first use; -1 = flat colour) */
static int W3Planks(const RxTex *x) { return x->w >= 1024 && (!strcmp(x->name, "BOARDW") || !strcmp(x->name, "BRDEDGE")); }   /* (R3_CalmMips) */
static int W3GpuTex(int t)
{   RxTex *x;
    if (t < 0 || t >= g_w3a.ntex) return -1;
    x = &g_w3a.tex[t];
    if (x->gpu == -1 && x->edgeOf > 0 && x->edgeOf <= g_w3a.ntex) {   /* a ragged edge (course3d.h C3_Blend): cut from its picture as drawn - the HD one where there is one */
        RxTex *b = &g_w3a.tex[x->edgeOf - 1]; const DWORD *bh; unsigned *src = NULL, *e; int W = b->w, H = b->h, w, h, j;
        g_hdTrackHint = g_w3hdTrack; bh = HdTexOn() && !b->gen && b->bits ? HdTexFind(b->name, b->w, b->h, b->bits, b->w) : NULL; g_hdTrackHint = 0;
        if (bh && (src = (unsigned *)malloc((size_t)16 * b->w * b->h * 4)) != NULL) { W = 4 * b->w; H = 4 * b->h; for (j = 0; j < W * H; j++) { DWORD p = bh[j]; src[j] = (p & 0xFF00FF00u) | ((p >> 16) & 0xFF) | ((p & 0xFF) << 16); } }
        if (!src) src = RX_Rgba(&g_w3a, b);
        e = src ? RX_EdgeCut(src, W, H, x->edgeDir, RX_EdgeGrain(b), &w, &h) : NULL; free(src);
        x->gpu = e ? R3_Texture(&g_w3r, e, w, h) : -1; free(e);
        if (x->gpu < 0) x->gpu = -3;   /* (none: not tried again) */
        return x->gpu >= 0 ? x->gpu : -1; }
    if (x->edgeOf) return x->gpu >= 0 ? x->gpu : -1;
    if (x->gpu < 0) { const DWORD *hp; g_hdTrackHint = g_w3hdTrack;   /* (the course's track: hdtex.inc HdTrack) */
        hp = HdTexOn() && !x->gen ? HdTexFind(x->name, x->w, x->h, x->bits, x->w) : NULL;   /* "slightly upscaled" (hdtex.inc): the 4x picture, same palette as the file */
        g_hdTrackHint = 0;
        unsigned seed = 2166136261u; { const char *c; for (c = x->name; *c; c++) seed = (seed ^ (unsigned char)*c) * 16777619u; }   /* (a facade's lit windows: W3WindowMask) */
        if (hp) { unsigned *rgba = (unsigned *)malloc((size_t)16 * x->w * x->h * 4); int j;
            if (rgba) { for (j = 0; j < 16 * x->w * x->h; j++) { DWORD p = hp[j]; rgba[j] = (p & 0xFF00FF00u) | ((p >> 16) & 0xFF) | ((p & 0xFF) << 16); }   /* ARGB -> ABGR */
                        if (x->facade) W3WindowMask(rgba, 4 * x->w, 4 * x->h, seed);
                        if (W3IsCaster(x->name)) W3StripShadow(rgba, 4 * x->w, 4 * x->h, x->name);
                        W3Bleed(rgba, 4 * x->w, 4 * x->h, x);
                        x->gpu = R3_Texture(&g_w3r, rgba, 4 * x->w, 4 * x->h); free(rgba); } }
        if (x->gpu < 0) { unsigned *rgba = RX_Rgba(&g_w3a, x); if (rgba && x->facade && !x->gen) W3WindowMask(rgba, x->w, x->h, seed); if (rgba && W3IsCaster(x->name)) W3StripShadow(rgba, x->w, x->h, x->name); if (rgba) W3Bleed(rgba, x->w, x->h, x);
            if (rgba && W3Planks(x)) { R3Mips m; R3_MakeMips(rgba, x->w, x->h, &m); R3_CalmMips(&m); x->gpu = R3_TextureMips(&g_w3r, &m); } else x->gpu = R3_Texture(&g_w3r, rgba, x->w, x->h); free(rgba); } }
    return x->gpu; }
/* the textures of a race's batches made ahead, W3_TXN at a time: which picture (HdTexFind) and the renderer's textures on this thread, in the order W3GpuBatches asks for them - so with the
   same numbers -, all the pixel work (PNGs decoded, windows, torn edges, mip levels: 2.3 .. 3.3 s of Pacific Highway's load) on all cores.  The same pixels as W3GpuTex makes, which makes
   whatever is not made here.  Test switch RR_NOTEXAHEAD=1: none */
#define W3_TXN 32
typedef struct W3TxJob { RxTex *x; const DWORD *hp; unsigned *px; R3Mips m; } W3TxJob;
static unsigned *W3FromHd(const DWORD *hp, int n) { unsigned *o = (unsigned *)malloc((size_t)n * 4); int j; if (o) for (j = 0; j < n; j++) { DWORD p = hp[j]; o[j] = (p & 0xFF00FF00u) | ((p >> 16) & 0xFF) | ((p & 0xFF) << 16); } return o; }
static void W3TxOne(int i, void *ctx)
{   W3TxJob *J = (W3TxJob *)ctx + i; RxTex *x = J->x; int w = 0, h = 0; unsigned *px = NULL; J->px = NULL;
    if (x->edgeOf) { const RxTex *b = &g_w3a.tex[x->edgeOf - 1]; int W = b->w, H = b->h; unsigned *src = J->hp ? W3FromHd(J->hp, 16 * b->w * b->h) : NULL;
        if (src) { W *= 4; H *= 4; } else src = RX_Rgba(&g_w3a, b);
        if (src) px = RX_EdgeCut(src, W, H, x->edgeDir, RX_EdgeGrain(b), &w, &h); free(src); }
    else { unsigned seed = 2166136261u; const char *c; for (c = x->name; *c; c++) seed = (seed ^ (unsigned char)*c) * 16777619u;
        if (J->hp && (px = W3FromHd(J->hp, 16 * x->w * x->h)) != NULL) { w = 4 * x->w; h = 4 * x->h; if (x->facade) W3WindowMask(px, w, h, seed); }
        else if (!J->hp && (px = RX_Rgba(&g_w3a, x)) != NULL) { w = x->w; h = x->h; if (x->facade && !x->gen) W3WindowMask(px, w, h, seed); }
        if (px && W3IsCaster(x->name)) W3StripShadow(px, w, h, x->name); if (px) W3Bleed(px, w, h, x); }
    if (px) { R3_MakeMips(px, w, h, &J->m); if (W3Planks(x)) R3_CalmMips(&J->m); J->px = px; } }
static void W3TexAhead(const C3Batch *cb, int n)
{   static W3TxJob J[W3_TXN]; unsigned char *seen; int i = 0, k, nj, p; if (getenv("RR_NOTEXAHEAD") || !(seen = (unsigned char *)calloc(g_w3a.ntex + 1, 1))) return;
    (void)R3_CoverMips();   /* (its switch read once, here) */
    while (i < n) {
        for (nj = 0; i < n && nj < W3_TXN; i++) { int t = cb[i].tex; RxTex *x; if (t >= C3_BG - 1) t -= C3_BG; if (t < 0 || t >= g_w3a.ntex || seen[t]) continue;
            seen[t] = 1; x = &g_w3a.tex[t]; if (x->gpu != -1 || x->edgeOf > g_w3a.ntex) continue; J[nj].x = x; nj++; }
        for (p = 0; p < 2; p++) {   /* the files wanted, decoded; then each one's picture */
            g_hdPlan = !p; g_hdTrackHint = g_w3hdTrack;
            for (k = 0; k < nj; k++) { const RxTex *b = J[k].x->edgeOf ? &g_w3a.tex[J[k].x->edgeOf - 1] : J[k].x; J[k].hp = HdTexOn() && !b->gen && b->bits ? HdTexFind(b->name, b->w, b->h, b->bits, b->w) : NULL; }
            g_hdPlan = 0; g_hdTrackHint = 0; if (!p) HdPlanRun(); }
        HdPlanDone();
        C3_ParFor(W3TxOne, nj, J);
        for (k = 0; k < nj; k++) if (J[k].px) { J[k].x->gpu = R3_TextureMips(&g_w3r, &J[k].m); free(J[k].px); if (J[k].x->gpu < 0 && J[k].x->edgeOf) J[k].x->gpu = -3; } }
    free(seen); }
/* mesh batches -> renderer batches */
static void W3GpuBatches(const C3Batch *cb, int n, R3Batch *out)
{   int i;
    for (i = 0; i < n; i++) {
        int t = cb[i].tex, bg = t >= C3_BG - 1;
        if (bg) t -= C3_BG;   /* skirts: background batches (course3d.h C3_Skirt, render3d.h alpha 2) */
        out[i].first = cb[i].first; out[i].count = cb[i].count; out[i].tex = W3GpuTex(t); out[i].alpha = bg ? 2 : ((t >= 0 && t < g_w3a.ntex && g_w3a.tex[t].alpha) ? 1 : 0);
    } }


/* every frame: the ring's stretch of the course from the game's live pieces (RrWorld3DCam.ring); rebuilt when the stretch moved or its decoration changed */
static void W3GrassLive(void);   /* (below) */
/* the live stretch built (user, 2026-11-26: "the frame rate drops and resumes periodically" - every q pieces the whole stretch, ~200 pieces, was built again:
   80 .. 175 ms with the mod's trees on the redwood).  Each piece's vertices are kept; a step of q pieces builds only the pieces new to the stretch (and those whose
   skirts change: skirtEnd) and puts the rest back from what was kept - the same vertices in the same order as a build of the whole stretch.  Everything is built
   again on a change (changed: the hidden carriageway, the game's decoration copied in), with forks on (g_w3l.soft: the other carriageway moves with the camera)
   and in the Course Editor's viewer.  Test switch RR_W3NOPC=1: always the whole stretch */
/* what the camera cannot see is not sent (2026-12-25, the Steam Deck's battery: the whole stretch - every wall, tree and hill also beside and behind the camera - went through the graphics card
   each frame).  A segment = one road piece's triangles of one texture (they lie together in the mesh), with its bounding box, made when the piece is built; W3Cull keeps, per batch, the runs
   of segments whose box reaches into the view, in the same order.  Nothing that shows is left out.  Test switch RR_NOCULL=1: everything, as before */
typedef struct W3Seg { int first, count, piece; float c[3], h[3]; } W3Seg;
typedef struct W3SegSet { W3Seg *s; int n, cap, nb; int b0[4097]; } W3SegSet;   /* (batch i: segments b0[i] .. b0[i + 1] - 1) */
static W3SegSet g_w3sgL[2], g_w3sgS; static int g_w3sgCur;   /* the live stretch's: drawn / being made; the compiled race's */
static void W3SegBox(const C3Vert *v, int n, W3Seg *o)
{   float a[3] = { 1e30f, 1e30f, 1e30f }, b[3] = { -1e30f, -1e30f, -1e30f }; int i, q;
    for (i = 0; i < n; i++) { float w = fabsf(v[i].ox), y1 = v[i].y + v[i].oy;   /* (a billboard's corner: its foot +- the width whichever way it faces, + the height) */
        if (v[i].x - w < a[0]) a[0] = v[i].x - w; if (v[i].x + w > b[0]) b[0] = v[i].x + w; if (v[i].z - w < a[2]) a[2] = v[i].z - w; if (v[i].z + w > b[2]) b[2] = v[i].z + w;
        if (v[i].y < a[1]) a[1] = v[i].y; if (v[i].y > b[1]) b[1] = v[i].y; if (y1 < a[1]) a[1] = y1; if (y1 > b[1]) b[1] = y1; }
    for (q = 0; q < 3; q++) { o->c[q] = (a[q] + b[q]) * 0.5f; o->h[q] = (b[q] - a[q]) * 0.5f + (q == 1 ? 200.0f : 60.0f); } }   /* (+ a margin: the shader presses snow banks down) */
static int W3SegRoom(W3SegSet *t, int n) { W3Seg *s; if (n <= t->cap) return 1; if (!(s = (W3Seg *)realloc(t->s, sizeof(W3Seg) * (n + n / 2)))) { t->nb = 0; return 0; } t->s = s; t->cap = n + n / 2; return 1; }
static void W3SegScan(W3SegSet *t, const C3Vert *v, const int *vp, const C3Batch *b, int nb)   /* from a whole mesh */
{   int i, k, e; t->n = 0; t->nb = 0; if (nb > 4096 || !vp) return;
    for (i = 0; i < nb; i++) { t->b0[i] = t->n;
        for (k = b[i].first; k < b[i].first + b[i].count; k = e) { for (e = k + 3; e < b[i].first + b[i].count && vp[e] == vp[k]; e += 3) {}
            if (!W3SegRoom(t, t->n + 1)) return; t->s[t->n].first = k; t->s[t->n].count = e - k; t->s[t->n].piece = vp[k]; W3SegBox(v + k, e - k, &t->s[t->n]); t->n++; } }
    t->b0[nb] = t->n; t->nb = nb; }
typedef struct W3PieceMesh { C3Vert *v; int n, cap, sk, ok, *rt, *rn, nr; W3Seg *rb; } W3PieceMesh;   /* (rt / rn: its triangles sorted by texture - runs of rn vertices of texture rt, as C3_Batches orders them) */
static W3PieceMesh *g_w3pm; static int g_w3pmN;
static int W3LiveReserve(int n)   /* room for n vertices in the live mesh (as C3_Push grows it) */
{   while (g_w3l.cap < n) { int nc = C3_GrowTo(g_w3l.cap); C3Vert *v = (C3Vert *)realloc(g_w3l.v, sizeof(C3Vert) * nc); int *vp;
        if (!v) return 0; g_w3l.v = v; if (!(vp = (int *)realloc(g_w3l.vpiece, sizeof(int) * nc))) return 0; g_w3l.vpiece = vp; g_w3l.cap = nc; }
    return 1; }
static C3Course g_w3sc;   /* (a piece built on its own: the live stretch's course with vertices of its own - g_w3l's stay as drawn) */
static int W3PieceBuild(int k, int sk)   /* piece k built and kept (sk: its skirts | its small rocks << 1, as the stretch it goes in has them); 0 = no room */
{   W3PieceMesh *m = &g_w3pm[k]; C3Vert *sv = g_w3sc.v; int *svp = g_w3sc.vpiece, scap = g_w3sc.cap;
    g_w3sc = g_w3l; g_w3sc.v = sv; g_w3sc.vpiece = svp; g_w3sc.cap = scap; g_w3sc.nv = 0;
    g_w3sc.skirtEnd = (sk & 1) ? k + 1 : k; g_w3sc.detailEnd = (sk & 2) ? k + 1 : k;   /* (k > 0 here: the stretch starts behind the camera) */
    C3_BuildRange(&g_w3sc, k, k + 1, &g_w3a);
    g_w3l.ob = g_w3sc.ob; g_w3l.nob = g_w3sc.nob; g_w3l.obN = g_w3sc.obN; g_w3l.lp = g_w3sc.lp; g_w3l.ntr = g_w3sc.ntr; g_w3l.pc = g_w3sc.pc; g_w3l.npc = g_w3sc.npc; g_w3l.lw = g_w3sc.lw; g_w3l.sw = g_w3sc.sw;   /* (its obstacles, posts, trees, perches, lamps: the stretch's tables - all of them, else a table C3_ObRoom made here was lost and the next piece wrote through NULL) */
    if (m->cap < g_w3sc.nv) { C3Vert *v = (C3Vert *)realloc(m->v, sizeof(C3Vert) * (g_w3sc.nv + 64)); if (!v) { m->ok = 0; return 0; } m->v = v; m->cap = g_w3sc.nv + 64; }
    m->n = g_w3sc.nv; m->nr = 0; free(m->rt); free(m->rn); free(m->rb); m->rt = m->rn = NULL; m->rb = NULL;
    if (m->n) {   /* (its triangles by texture, in order within each: C3_Batches' counting sort, piece by piece) */
        int i, lo = 0x7fffffff, hi = -1, nt, *cnt, t, nr = 0;
        for (i = 0; i < m->n; i += 3) { t = (int)g_w3sc.v[i].tex; if (t < lo) lo = t; if (t > hi) hi = t; }
        nt = hi - lo + 1; cnt = (int *)calloc(nt + 1, sizeof(int));
        if (!cnt) { m->ok = 0; return 0; }
        for (i = 0; i < m->n; i += 3) cnt[(int)g_w3sc.v[i].tex - lo + 1] += 3;
        for (t = 0; t < nt; t++) if (cnt[t + 1]) nr++;
        m->rt = (int *)malloc(sizeof(int) * nr); m->rn = (int *)malloc(sizeof(int) * nr); m->rb = (W3Seg *)malloc(sizeof(W3Seg) * nr);
        if (!m->rt || !m->rn || !m->rb) { free(cnt); m->ok = 0; return 0; }
        for (t = 0, nr = 0; t < nt; t++) if (cnt[t + 1]) { m->rt[nr] = t + lo; m->rn[nr++] = cnt[t + 1]; }
        m->nr = nr;
        for (t = 0; t < nt; t++) cnt[t + 1] += cnt[t];
        for (i = 0; i < m->n; i += 3) { int o = cnt[(int)g_w3sc.v[i].tex - lo]; cnt[(int)g_w3sc.v[i].tex - lo] += 3; m->v[o] = g_w3sc.v[i]; m->v[o + 1] = g_w3sc.v[i + 1]; m->v[o + 2] = g_w3sc.v[i + 2]; }
        for (t = 0, i = 0; t < nr; t++) { W3SegBox(m->v + i, m->rn[t], &m->rb[t]); i += m->rn[t]; }
        free(cnt); }
    m->sk = sk; m->ok = 1; return 1; }
static int W3PieceSk(int k, int skirtEnd, int detailEnd) { return (skirtEnd <= 0 || k < skirtEnd) | (detailEnd <= 0 || k < detailEnd) << 1; }
static void W3PieceIdTint(const C3Batch *b, int nb)   /* test switch RR_PIECEID=1 (render3d.h psid): each vertex's colour its piece - red = piece & 255, green = piece >> 8, blue 200 on a skirt */
{   int t, i; static int on = -1; if (on < 0) on = getenv("RR_PIECEID") != NULL; if (!on || !g_w3l.vpiece) return;
    for (t = 0; t < nb; t++) for (i = b[t].first; i < b[t].first + b[t].count && i < g_w3l.nv; i++) { unsigned k = (unsigned)g_w3l.vpiece[i], rt = 0;
        if (g_w3l.frame && (int)k < g_w3l.n) { const C3Frame *F = &g_w3l.frame[k]; rt = ((g_w3l.v[i].x - F->x) * cos(F->heading) - (g_w3l.v[i].z - F->z) * sin(F->heading)) > 0; }   /* (right of the road: + 50 blue) */
        g_w3l.v[i].rgba = (g_w3l.v[i].rgba & 0xff000000u) | (k & 255u) | ((k >> 8) & 255u) << 8 | ((b[t].tex >= C3_BG - 1 ? 200u : 0u) + rt * 50u) << 16; } }
/* forks on (g_w3l.soft, every course since forks are always on): the pieces kept too, while no split piece is within C3_SEPK + 8 of the stretch (g_w3splitNear, W3Live) -
   the soft builder differs from the plain one only on split pieces and round a fork / join (C3_NearForkJoin, C3_SEPK); a stretch with a split is built whole
   (which forgets every kept piece).  Before, forks on = the whole ~200-piece stretch built again every q pieces: 11 ms on a Ryzen 5800X, a hitch every ~second on
   the Steam Deck (user, 2026-12-19 "frame rate ... tends to dip in some instances").  Test switch RR_W3SOFTNOPC=1: forks on never kept, as before */
static int g_w3splitNear = 1;
static int W3LiveCached(void) { static int nopc = -1, softNo; if (nopc < 0) { nopc = getenv("RR_W3NOPC") != NULL; softNo = getenv("RR_W3SOFTNOPC") != NULL; }
    return (!g_w3l.soft || (!g_w3splitNear && !softNo)) && !g_vwHold && !nopc; }
static int W3LiveBuild(int lo, int hi, int changed, C3Batch *out, int max)   /* the stretch built into g_w3l and batched (out: its batches); returns how many */
{   W3SegSet *sg = &g_w3sgL[!g_w3sgCur]; int *sc = NULL, ns = 0; int k, all = changed || !W3LiveCached(), *cnt = NULL, tlo = 0x7fffffff, thi = -1, nt, t, n = 0, total = 0;
    if (W3LiveCached() && g_w3pmN != g_w3c.n) { free(g_w3pm);   /* (made at the first build too - a whole one: W3LiveAhead fills it from then on; made only at the first plain step it was
                                                                   empty there, every piece of the stretch built in that frame, a 9 .. 44 ms hitch ~6 s into every race - 2026-12-02) */ g_w3pm = (W3PieceMesh *)calloc(g_w3c.n, sizeof(W3PieceMesh)); g_w3pmN = g_w3pm ? g_w3c.n : 0; }
    if (!all && g_w3pm) {
        for (k = 0; k < g_w3pmN; k++) if ((k < lo - 8 || k >= hi + 24) && g_w3pm[k].v) { free(g_w3pm[k].v); free(g_w3pm[k].rt); free(g_w3pm[k].rn); free(g_w3pm[k].rb); memset(&g_w3pm[k], 0, sizeof g_w3pm[k]); }   /* (far from the stretch - those just ahead: built in advance, W3LiveAhead) */
        for (k = lo; k < hi && !all; k++) { W3PieceMesh *m = &g_w3pm[k]; int r, sk = W3PieceSk(k, g_w3l.skirtEnd, g_w3l.detailEnd);
            if ((!m->ok || m->sk != sk) && !W3PieceBuild(k, sk)) { all = 1; break; }   /* (no room to keep it: the whole stretch as before) */
            for (r = 0; r < m->nr; r++) { if (m->rt[r] < tlo) tlo = m->rt[r]; if (m->rt[r] > thi) thi = m->rt[r]; total += m->rn[r]; } }
        if (!all && total > 0 && (!W3LiveReserve(total) || !(cnt = (int *)calloc(thi - tlo + 2, sizeof(int))))) all = 1; }
    if (all || !g_w3pm) { for (k = 0; k < g_w3pmN; k++) g_w3pm[k].ok = 0; g_w3l.nv = 0; C3_BuildRange(&g_w3l, lo, hi, &g_w3a); n = C3_Batches(&g_w3l, out, max); W3SegScan(sg, g_w3l.v, g_w3l.vpiece, out, n); return n; }
    g_w3l.nv = total; sg->nb = 0;
    if (!total) return 0;
    nt = thi - tlo + 1; sc = (int *)calloc(nt + 1, sizeof(int));   /* (the batches: every texture's triangles, piece after piece - what C3_Batches makes of the whole stretch) */
    for (k = lo; k < hi; k++) { const W3PieceMesh *m = &g_w3pm[k]; int r; for (r = 0; r < m->nr; r++) cnt[m->rt[r] - tlo + 1] += m->rn[r]; ns += m->nr; if (sc) for (r = 0; r < m->nr; r++) sc[m->rt[r] - tlo + 1]++; }
    for (t = 0; t < nt; t++) { cnt[t + 1] += cnt[t]; if (sc) sc[t + 1] += sc[t]; }
    if (sc && !W3SegRoom(sg, ns)) { free(sc); sc = NULL; }
    for (t = 0; t < nt && n < max; t++) if (cnt[t + 1] > cnt[t]) { out[n].first = cnt[t]; out[n].count = cnt[t + 1] - cnt[t]; out[n].tex = t + tlo; if (sc) sg->b0[n] = sc[t]; n++; }
    if (sc) { sg->b0[n] = sg->n = ns; sg->nb = n; }
    for (k = lo; k < hi; k++) { const W3PieceMesh *m = &g_w3pm[k]; int r, o = 0;
        for (r = 0; r < m->nr; r++) { int d = cnt[m->rt[r] - tlo], i; if (sc) { W3Seg *g = &sg->s[sc[m->rt[r] - tlo]++]; *g = m->rb[r]; g->piece = k; g->first = d; g->count = m->rn[r]; } cnt[m->rt[r] - tlo] += m->rn[r];
            memcpy(g_w3l.v + d, m->v + o, sizeof(C3Vert) * m->rn[r]); for (i = 0; i < m->rn[r]; i++) g_w3l.vpiece[d + i] = k; o += m->rn[r]; } }
    free(cnt); free(sc);
    for (t = 0; t < n; t++) if (out[t].tex >= C3_BG - 1) { int i; for (i = out[t].first; i < out[t].first + out[t].count; i++) g_w3l.v[i].tex -= (float)C3_BG; }   /* (as C3_Batches: the shader sees the texture) */
    return n; }
/* between steps: the pieces the next step needs (new to the stretch, or their skirts / small rocks changing) built in advance, two a frame - the step then only
   puts the stretch together */
static void W3LiveAhead(int q)
{   int k, n = 0, lo = g_w3lo + q, hi = g_w3hi + q, skE = getenv("RR_W3SHORTSKIRT") ? lo + RRW_LIVE + q : hi + 2, dE = getenv("RR_W3ALLDETAIL") ? 0 : lo + 56 + q;   /* (skE as the step's
                                                                    skirtEnd, W3Live: it was still the short-skirt rule after 2026-11-30 - pieces were built ahead without their skirts,
                                                                    then 70 .. 155 of them again at the step, an 11 .. 50 ms hitch every 8 pieces) */
    if (g_w3lo < 0 || !g_w3pm || g_w3pmN != g_w3c.n || !W3LiveCached()) return;
    if (hi > g_w3c.n - 1) hi = g_w3c.n - 1;
    for (k = lo; k < hi && n < 2; k++) { W3PieceMesh *m = &g_w3pm[k]; int sk = W3PieceSk(k, skE, dE); if (!m->ok || m->sk != sk) { W3PieceBuild(k, sk); n++; } } }
static float g_w3vwEye[3];   /* the Course Editor viewer's eye at the last W3Live (ViewerCamera) */
static void W3SkirtCam(int kc)   /* the live stretch's camera for C3_Skirt (a far skirt overhead is left out): the road's centre at the view piece, eye height above it */
{   const C3Frame *F = g_w3l.frame ? g_w3l.frame : g_w3c.frame;
    if (!F || kc < 0 || kc > g_w3c.n) { g_w3l.camOn = 0; return; }
    g_w3l.camOn = 1; g_w3l.camX = F[kc].x; g_w3l.camY = F[kc].y + 150; g_w3l.camZ = F[kc].z; }
static void W3Live(void)
{   static C3Batch lb[4096]; static int q; int lo = (g_w3cam.ringBack - g_w3Piece0) >> 8, hi, hiNeed, i, changed = 0, half;
    int vwk = g_vwHold ? (int)ViewerPiece() : -1;   /* the Course Editor's viewer (viewer.inc): the stretch round the piece it looks at, the draw distance both ways - not the held race's ring */
    if (vwk >= 0) lo = vwk - (int)(W3Far() / W3_L) - 2;
    /* the stretch starts on a multiple of q pieces and reaches q further: built again every q pieces, not every piece (user, 2026-11-15: the Steam Deck's
       frame rate - ~1.2 ms a frame on a Ryzen 5800X); its first few pieces are the ring's pieces of a moment ago.  Test switch RR_W3LIVEQ=1: every piece */
    if (!q) { q = getenv("RR_W3LIVEQ") ? atoi(getenv("RR_W3LIVEQ")) : 8; if (q < 1) q = 1; }
    lo -= ((lo % q) + q) % q; hi = lo + RRW_LIVE - 1 + (q - 1);
    /* ONE mesh (user, 2026-11-15: "make new meshes please and only reference one type of mesh"): this stretch reaches past the ring on to the draw
       distance - the ring's pieces with the game's own decoration, the rest as the course file has them - and the course file's static mesh is no
       longer drawn (it stays as data: grass, lamps, shadow casters are found in it).  Built again when the ring moves on q pieces or the view's end
       passes the stretch's (with q pieces to spare) */
    {   int kc = vwk >= 0 ? vwk : (g_w3cam.viewPos - g_w3Piece0) >> 8; hiNeed = kc + (int)(W3Far() / W3_L) + 2; if (hi < hiNeed + q) hi = hiNeed + q; }
    if (!g_w3l.piece || g_w3compiled) return;   /* (the compiled race: cut each frame instead - W3StaticCut) */
    {   /* a split road within the draw distance: the live stretch covers all of it - only the live mesh leaves out the carriageway the camera is not on
           (C3_HideHalf); the static mesh has both, and B's made-up path can pass over / beside A far from the fork */
        int kEnd = (vwk >= 0 ? vwk : (g_w3cam.viewPos - g_w3Piece0) >> 8) + (int)(W3Far() / W3_L) + 2, k;
        if (kEnd > lo + 400) kEnd = lo + 400;
        if (kEnd > g_w3c.n - 1) kEnd = g_w3c.n - 1;
        for (k = lo > 0 ? lo : 0; k <= kEnd; k++) if (g_w3c.piece[k].layout == 2) { if (kEnd > hi) hi = kEnd; break; } }
    if (lo < 0) lo = 0;
    if (hi > g_w3c.n - 1) hi = g_w3c.n - 1;
    if (hi <= lo) return;
    if (g_w3l.soft) { int k0 = lo - (C3_SEPK + 8), k1 = hi + q + C3_SEPK + 8, k;   /* (forks on: a split near the stretch - the pieces are not kept, W3LiveCached) */
        if (k0 < 0) k0 = 0; if (k1 > g_w3c.n - 1) k1 = g_w3c.n - 1;
        for (k = k0; k <= k1 && g_w3c.piece[k].layout != 2; k++) {}
        g_w3splitNear = k <= k1; }
    if (g_w3l.soft) for (i = lo; i <= hi; i++) {   /* (beyond the game's ring: as the file has it) */
        RoadPiece *p = &g_w3l.piece[i]; const RoadPiece *f = &g_w3c.piece[i];
        g_w3ring[i] = 1;
        if (f->layout == 2) { p->splitX = f->splitX; p->splitSlope = f->splitSlope; if (g_w3camB) p->halfA = f->halfA; else p->halfB = f->halfB; } }
    for (i = g_vwHold ? RRW_LIVE : 0; i < RRW_LIVE; i++) {   /* (the Course Editor's viewer: the course as the editor has it - not the held race's ring) */
        int k = (g_w3cam.ringBack - g_w3Piece0) / 256 + i; const RoadPiece *lp = (const RoadPiece *)g_w3cam.ring[i]; RoadPiece *p;
        if (k < 0 || k >= g_w3c.n || !lp) continue;
        p = &g_w3l.piece[k];
        if (g_w3l.soft) {   /* forks on: the game's view has the split here or not (on B it builds B alone once past the fork) - and where it has, the other
                               carriageway is the game's: on B its pieces hold A's END counted back from the join and splitX relative to B (Sierra ~8000; the
                               file's runs up to 1.6 million).  On B the ring is numbered as B (g_w3offB), A's halves there are A's pieces + the difference */
            int kb = k + (g_w3camB ? g_w3offB - g_w3off : 0); RoadPiece *pb;
            if (kb >= 0 && kb < g_w3c.n) { pb = &g_w3l.piece[kb];
                g_w3ring[kb] = lp->layout == 2;
                if (lp->layout == 2 && pb->layout == 2) { pb->splitX = lp->splitX; pb->splitSlope = lp->splitSlope; if (g_w3camB) pb->halfA = lp->halfA; else pb->halfB = lp->halfB; } } }
        if (getenv("RR_W3LOGB") && k >= atoi(getenv("RR_W3LOGB")) && k < atoi(getenv("RR_W3LOGB")) + 900) { static int seen[4096]; if (!seen[k]) { seen[k] = 1;   /* test switch RR_W3LOGB=<piece>: the game's ring pieces against the file's (900 pieces from there; after W3Track's offset) */
            LOG("w3liveB piece %d layout %d/%d: live splitX %d splitSlope %d link %d / file %d %d %d; live B curve %d A curve %d / file %d %d; half %d", k, lp->layout, p->layout, lp->splitX, lp->splitSlope, lp->link, p->splitX, p->splitSlope, p->link, lp->halfB.curve, lp->halfA.curve, p->halfB.curve, p->halfA.curve, g_w3cam.half); } }
        if (lp->halfA.curve != p->halfA.curve || lp->halfA.hill != p->halfA.hill || lp->halfA.kind != p->halfA.kind || lp->layout != p->layout) continue;   /* not the same piece: keep the file's */
        for (half = 0; half < (p->layout == 2 ? (g_w3offB == g_w3off ? 2 : 1) : 1); half++) {   /* (half B only where the game numbers B like A: W3Track) */
            const RoadSection *ls = half ? &lp->halfB : &lp->halfA; RoadSection *s = half ? &p->halfB : &p->halfA;
            /* the course file is the shape (user, 2026-11-15: "the terrain heights shouldnt change per race"): the game's ring is no longer copied into the
               mesh - the file is the game's own road, extracted once per track and level - so nothing changes shape as the ring reaches it.  Where the ring
               differs anyway, RR_W3LOG logs it (once a piece); test switch RR_W3LIVEDECO=1: copied as before */
            int dw = s->kind >= SEC_WALL1 && s->kind <= SEC_WALL_SPLIT && memcmp(s->wall, ls->wall, sizeof s->wall), dp = s->kind == SEC_PROFILE && memcmp(s->profile, ls->profile, sizeof s->profile);
            if ((dw || dp) && getenv("RR_W3LOG")) { static unsigned char told[8192]; if (k < 8192 * 8 && !(told[k >> 3] & (1 << (k & 7)))) { int b, nb = 0; const unsigned char *x = dw ? (const unsigned char *)s->wall : (const unsigned char *)s->profile, *y = dw ? (const unsigned char *)ls->wall : (const unsigned char *)ls->profile;
                told[k >> 3] |= (unsigned char)(1 << (k & 7)); for (b = 0; b < (int)(dw ? sizeof s->wall : sizeof s->profile); b++) nb += x[b] != y[b];
                LOG("world3d live: piece %d half %d: the game's %s differs from the course file's (%d bytes)%s", k, half, dw ? "wall corners" : "terrain profile", nb, getenv("RR_W3LIVEDECO") ? " - copied" : " - the file's kept"); } }
            if (getenv("RR_W3LIVEDECO")) {
                if (dw) { memcpy(s->wall, ls->wall, sizeof s->wall); changed = 1; }
                if (dp) { memcpy(s->profile, ls->profile, sizeof s->profile); changed = 1; } }
        }
    }
    if (vwk >= 0) {   /* the Course Editor's viewer: its skirts left out where they lie above its orbit camera as sheets across the sky (C3_Skirt's test, all pieces) -
                         built again when the eye moved far (user, 2026-12-03 "seems to be flying terrain here?": Pacific Highway's plateaus past 2466 seen from 2388) */
        static float le[3] = { 1e30f, 1e30f, 1e30f }; float pj[16], fw[3];
        ViewerCamera(g_w3vwEye, fw, pj, 640, 480);
        if (fabsf(g_w3vwEye[1] - le[1]) > 600 || (g_w3vwEye[0] - le[0]) * (g_w3vwEye[0] - le[0]) + (g_w3vwEye[2] - le[2]) * (g_w3vwEye[2] - le[2]) > 3000.0f * 3000.0f) { memcpy(le, g_w3vwEye, sizeof le); changed = 1; } }
    half = (g_vwHold || getenv("RR_SHOWBOTH")) ? 0 : 2 - (g_w3camB != 0);   /* (test switch RR_SHOWBOTH=1: neither left out) */   /* the live stretch leaves out the carriageway the camera is not on where it is far away (course3d.h C3_HideHalf); the editor's viewer: neither */
    if (half != g_w3l.hide) { g_w3l.hide = half; changed = 1; }
    if (g_w3l.soft) {   /* forks on (Draw distance = Original): with a split in the stretch the other carriageway is placed round the camera every frame */
        for (i = lo; i < hi && g_w3c.piece[i].layout != 2; i++) {}
        if (i < hi) { int vp = g_w3cam.viewPos - g_w3Piece0;
            C3_SoftFrames(&g_w3l, &g_w3c, g_w3camB, vp >> 8, (vp & 255) / 256.0, g_w3ring, 2 * W3Far()); changed = 1;
            if (getenv("RR_W3XOTHER")) { if (*getenv("RR_W3XOTHER") == '2') g_w3l.tintFr = g_w3camB ? g_w3l.frame : g_w3l.frameB; else if (*getenv("RR_W3XOTHER") == '3') g_w3l.tintFr = g_w3camB ? g_w3l.frameB : g_w3l.frame; else memset(g_w3l.other, 0, g_w3c.n); }   /* (test: 1 = no other carriageway, 2 = drawn red) */
            if (getenv("RR_W3LOGS")) { static int ns; if (++ns % atoi(getenv("RR_W3LOGS")) == 0) {   /* test switch RR_W3LOGS=<k>: the other carriageway every k frames */
                int k = vp >> 8, j, no = 0, nr = 0, first = -1, last = -1; char s[400]; s[0] = 0;
                for (j = lo; j < hi; j++) { if (g_w3l.other[j]) { no++; if (first < 0) first = j; last = j; } if (g_w3c.piece[j].layout == 2 && g_w3ring[j]) nr++; }
                for (j = k; j < k + 12 && j < g_w3c.n; j += 2) { double dx = g_w3l.frame[j].x - g_w3l.frameB[j].x, dz = g_w3l.frame[j].z - g_w3l.frameB[j].z;
                    _snprintf(s + strlen(s), sizeof s - strlen(s) - 1, " %d:%s%d/%.0f/dy%.0f", j, g_w3ring[j] ? "r" : "-", g_w3l.piece[j].splitX, sqrt(dx * dx + dz * dz), g_w3l.frame[j].y - g_w3l.frameB[j].y); }
                LOG("w3soft cam %d+%d camX %d camB %d offs %d %d stretch %d..%d: other %d (%d..%d), ring split %d;%s", k, vp & 255, g_w3cam.camX, g_w3camB, g_w3off, g_w3offB, lo, hi, no, first, last, nr, s);
                for (j = k; j < k + 6 && j + 1 < g_w3c.n; j++) { const C3Frame *fa = &g_w3l.frame[j], *fb = &g_w3l.frameB[j];
                    LOG("w3soft  %d other %d hide %d: A %.0f %.0f %.0f h %.3f | B %.0f %.0f %.0f h %.3f", j, g_w3l.other[j], C3_HideHalf(&g_w3l, j, 0), fa->x, fa->y, fa->z, fa->heading, fb->x, fb->y, fb->z, fb->heading); }
                if (k >= 0 && k < g_w3c.n) { const RoadSection *a = &g_w3l.piece[k].halfA, *b = &g_w3l.piece[k].halfB, *fa = &g_w3c.piece[k].halfA;
                    LOG("w3soft  A edges %d %d lanes %d %d outer %d %d kind %d (file %d %d / %d %d) B edges %d %d outer %d %d kind %d; y A %.0f B %.0f", a->edgeL, a->edgeR, a->laneEdgeL, a->laneEdgeR, a->outerL, a->outerR, a->kind,
                        fa->edgeL, fa->edgeR, fa->outerL, fa->outerR, b->edgeL, b->edgeR, b->outerL, b->outerR, b->kind, g_w3l.frame[k].y, g_w3l.frameB[k].y); } } } } }
    if (g_w3livePend == 1) {   /* the step's second frame: the new stretch to the GPU (user, 2026-12-01 "make fps more stable": the step's 8 ms in one frame - now ~4, ~2, ~2.5) */
        W3GpuBatches(lb, g_w3pendNb, g_w3lb); g_w3lnb = g_w3pendNb; g_w3sgCur ^= 1; W3HydHideLive(); W3PieceIdTint(lb, g_w3pendNb); R3_SetLive(&g_w3r, (const R3Vert *)g_w3l.v, g_w3l.nv); g_w3livePend = 2; return; }
    if (g_w3livePend == 2) { g_w3lo = g_w3pendLo; g_w3hi = g_w3pendHi; W3GrassLive(); g_w3livePend = 0; W3ObstDumpLive(); return; }   /* (the third: its grass) */
    if (!changed && g_w3lo >= 0 && W3LiveCached() && !getenv("RR_W3ONESTEP") && (lo != g_w3lo || hiNeed + 2 > g_w3hi)) {   /* a plain step: spread (test switch RR_W3ONESTEP=1: all in one frame) -
                                                                    two pieces' margin at the far end for the two frames it waits */
        g_w3l.skirtCapFrom = lo + RRW_LIVE + q; { int kc = (g_w3cam.viewPos - g_w3Piece0) >> 8; if (kc < 0) kc = 0; if (kc > g_w3c.n - 1) kc = g_w3c.n - 1; g_w3l.skirtTop = (g_w3l.frame ? g_w3l.frame[kc].y : 0) + 2500; W3SkirtCam(kc); }
        g_w3l.skirtEnd = getenv("RR_W3SHORTSKIRT") ? lo + RRW_LIVE + q : hi + 2; g_w3l.detailEnd = getenv("RR_W3ALLDETAIL") ? 0 : lo + 56 + q;
        g_w3pendNb = W3LiveBuild(lo, hi, 0, lb, 4096); g_w3pendLo = lo; g_w3pendHi = hi; g_w3livePend = 1; g_w3snb = 0;
        {   static int pr = -1; if (pr < 0) pr = getenv("RR_LIVEPROF") != NULL; if (pr) LOG("liveprof %d..%d: spread step, %d vertices", lo, hi, g_w3l.nv); }
        if (getenv("RR_LIVETEX") && g_w3l.nv > 1500000) { static int done; if (!done++) { int *n = (int *)calloc(8200 * 2, sizeof(int)), i, j; if (n) { for (i = 0; i < g_w3l.nv; i++) { int t = (int)g_w3l.v[i].tex + 1, far_ = g_w3l.vpiece[i] >= g_w3l.detailEnd; if (t < 0 || t >= 8200) t = 8199; n[t * 2 + far_]++; }   /* (test switch RR_LIVETEX=1: what a large stretch is made of) */
            for (j = 0; j < 26; j++) { int b = 0; for (i = 1; i < 8200; i++) if (n[i * 2] + n[i * 2 + 1] > n[b * 2] + n[b * 2 + 1]) b = i; LOG("livetex %-9.9s near %d far %d", b == 0 ? "(flat)" : b == 8199 ? "(other)" : b - 1 < g_w3a.ntex ? g_w3a.tex[b - 1].name : "(bg)", n[b * 2], n[b * 2 + 1]); n[b * 2] = n[b * 2 + 1] = 0; }
            memset(n, 0, 8200 * 2 * sizeof(int)); for (i = 0; i < g_w3l.nv; i++) if (g_w3l.v[i].tex < 0) { unsigned q = g_w3l.v[i].rgba, k = ((q >> 5 & 7) | (q >> 13 & 7) << 3 | (q >> 21 & 7) << 6 | (q >> 28 & 15) << 9) % 8191; n[k * 2 + (g_w3l.vpiece[i] >= g_w3l.detailEnd)]++; }
            for (j = 0; j < 14; j++) { int b = 0; for (i = 1; i < 8191; i++) if (n[i * 2] + n[i * 2 + 1] > n[b * 2] + n[b * 2 + 1]) b = i; LOG("liveflat a%x b%d g%d r%d near %d far %d", b >> 9, (b >> 6 & 7) * 32, (b >> 3 & 7) * 32, (b & 7) * 32, n[b * 2], n[b * 2 + 1]); n[b * 2] = n[b * 2 + 1] = 0; } free(n); } } }
        return; }
    if (changed || lo != g_w3lo || hiNeed > g_w3hi || g_w3lo < 0) {
        g_w3livePend = 0;
        int nb; LARGE_INTEGER t0, t1, fq; static double sum; static int nr, nch;
        QueryPerformanceCounter(&t0);
        {   int kc = vwk >= 0 ? vwk : (g_w3cam.viewPos - g_w3Piece0) >> 8; if (kc < 0) kc = 0; if (kc > g_w3c.n - 1) kc = g_w3c.n - 1;   /* the skirts: the whole stretch (they stopped RRW_LIVE pieces on -
                                                                     beyond, the hills' cut edges with the sky through them: Napa 4900 .. 5120; the editor's viewer had none round the piece it looks at) -
                                                                     past RRW_LIVE only those below the camera's road + 2500 (one higher is a sheet across the sky) */
            {   static int top = -1; if (top < 0) { const char *e = getenv("RR_SKIRTTOP"); top = e ? atoi(e) : 2500; }   /* (test switch RR_SKIRTTOP=<units>: the cap's height over the camera's road) */
                g_w3l.skirtCapFrom = vwk >= 0 ? 1 : lo + RRW_LIVE + q; g_w3l.skirtTop = vwk >= 0 ? 1e30 : (g_w3l.frame ? g_w3l.frame[kc].y : 0) + top; } W3SkirtCam(kc);
            if (vwk >= 0 && g_w3l.camOn) { g_w3l.camX = g_w3vwEye[0]; g_w3l.camY = g_w3vwEye[1]; g_w3l.camZ = g_w3vwEye[2]; } }   /* (the editor: its own eye, no height cap) */
        {   LARGE_INTEGER s0, s1, s2, s3, s4, s5; static int pr = -1; int nbu = 0, k2;
            if (pr < 0) pr = getenv("RR_LIVEPROF") != NULL;   /* (test switch RR_LIVEPROF=1: each step's parts in ms) */
            if (pr && g_w3pm && W3LiveCached()) for (k2 = lo; k2 < hi && k2 < g_w3pmN; k2++) if (!g_w3pm[k2].ok || g_w3pm[k2].sk != W3PieceSk(k2, hi + 2, getenv("RR_W3ALLDETAIL") ? 0 : lo + 56 + q)) nbu++;
            QueryPerformanceCounter(&s0);
        g_w3l.skirtEnd = getenv("RR_W3SHORTSKIRT") ? lo + RRW_LIVE + q : hi + 2; g_w3l.detailEnd = getenv("RR_W3ALLDETAIL") ? 0 : lo + 56 + q; nb = W3LiveBuild(lo, hi, changed, lb, 4096);
            QueryPerformanceCounter(&s1);
        W3GpuBatches(lb, nb, g_w3lb); g_w3lnb = nb; g_w3sgCur ^= 1;
        W3HydHideLive(); W3PieceIdTint(lb, nb); QueryPerformanceCounter(&s2); R3_SetLive(&g_w3r, (const R3Vert *)g_w3l.v, g_w3l.nv);   /* (broken hydrants stay gone) */
            QueryPerformanceCounter(&s3);
        g_w3lo = lo; g_w3hi = hi; W3GrassLive(); W3ObstDumpLive();   /* (grass on the live ground) */
            QueryPerformanceCounter(&s4); s5 = s4;
            if (pr) { LARGE_INTEGER f; double m; QueryPerformanceFrequency(&f); m = f.QuadPart / 1000.0;
                LOG("liveprof %d..%d: build %.2f (%d pieces new, changed %d) hydrants %.2f upload %.2f grass %.2f ms, %d vertices", lo, hi, (s1.QuadPart - s0.QuadPart) / m, nbu, changed,
                    (s2.QuadPart - s1.QuadPart) / m, (s3.QuadPart - s2.QuadPart) / m, (s4.QuadPart - s3.QuadPart) / m, g_w3l.nv); } (void)s5; }
        g_w3snb = 0;   /* (no static batches: the one mesh reaches the draw distance - above) */
        QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq); sum += (double)(t1.QuadPart - t0.QuadPart) / fq.QuadPart; nr++;
        if (changed) nch++;
        if (getenv("RR_W3LOG") && (double)(t1.QuadPart - t0.QuadPart) / fq.QuadPart > 0.1) LOG("world3d live: slow rebuild %d..%d: %.0f ms, %d vertices", lo, hi, (double)(t1.QuadPart - t0.QuadPart) * 1000 / fq.QuadPart, g_w3l.nv);   /* (test switch RR_W3LOG=1: a rebuild that stalls the race) */
        if (getenv("RR_W3LOG") && nr % 100 == 0) LOG("world3d live: %d rebuilds (%d for a change), %.2f ms each, %d vertices, %d batches", nr, nch, sum * 1000 / nr, g_w3l.nv, nb);
    } else W3LiveAhead(q); }

/* ---- lights (weather.inc WxDark: how much they show; police lights always): the course's lamps (sprite textures LAMPPST* / STRTLTE*) and parked police cars
   (COPCAR*), found once among the built billboards.  Each frame the nearest ones light the world (render3d.h point lights) and every one in sight gets a halo
   (a billboard added to the picture, batch alpha 3); the bike's headlight and a chasing police rider (RRO_COP) light it too ---- */
static float WxDark(void); static double WxSeconds(void); static void WxWorld(R3Frame *f); static void WxRainDraw(const R3Frame *f, const float *fwd); static void WxSprayDraw(const R3Frame *f); static float WxSunShadow(float *bear, float *len); static void WxView(double hd); static int WxEnv(const char *n, int v, int lo, int hi); static float WxSunDir(const float *fwd, const float *right, float *dir);   /* weather.inc */
typedef struct W3Lamp { float x, y, z, gox, goy, w; int piece, cop, glow, refl, fork; } W3Lamp;   /* (fork: a lamp of the lit sign before a fork, 1 left / 2 right - they flash by turns: course3d.h C3_ForkLights) */   /* (glow: a railing light - a small halo, no light; refl: a reflector post's
                                                                     circle - it shines back at the headlight, W3Lights) */
static W3Lamp *g_w3lamp; static int g_w3nlamp;
#define W3_SMKMAX 512
typedef struct W3Smk { float p[3], acc; int piece; } W3Smk;   /* a smoking chimney's mouth (course3d.h C3_Smoke), W3Smoke */
static W3Smk g_w3smk[W3_SMKMAX]; static int g_w3nsmk; static float g_w3eye[3];
static void W3SmokeAdd(const C3Course *c, const float *w)   /* (g_c3SmokeCb: a chimney as the live stretch builds it - where it is drawn; once each, the farthest from the eye
                                                              given up when the list is full) */
{   int i, fi = -1; float fd = -1;
    (void)c;
    for (i = 0; i < g_w3nsmk; i++) { float dx = g_w3smk[i].p[0] - w[0], dz = g_w3smk[i].p[2] - w[2]; if (dx * dx + dz * dz < 40.0f * 40.0f) return; }
    if (g_w3nsmk == W3_SMKMAX) { for (i = 0; i < g_w3nsmk; i++) { float dx = g_w3smk[i].p[0] - g_w3eye[0], dz = g_w3smk[i].p[2] - g_w3eye[2]; if (dx * dx + dz * dz > fd) { fd = dx * dx + dz * dz; fi = i; } } i = fi; }
    else i = g_w3nsmk++;
    g_w3smk[i].p[0] = w[0]; g_w3smk[i].p[1] = w[1]; g_w3smk[i].p[2] = w[2]; g_w3smk[i].acc = 0; g_w3smk[i].piece = 0; }
static int W3LampKind(const char *nm)   /* street lamps (LAMPPST, LMPPST3 / LMPPSTC, STRTLTE), parking-lot lamps (PRKGLMP); parked police cars (COPCAR) */
{   if (!strncmp(nm, "LAMPPST", 7) || !strncmp(nm, "LMPPST", 6) || !strncmp(nm, "STRTLTE", 7) || !strncmp(nm, "PRKGLMP", 7)) return 1;
    if (!strncmp(nm, "COPCAR", 6)) return 2;
    if (!strncmp(nm, "MARKER", 6) && !getenv("RR_NOREFLECT")) return 3;   /* (a reflector post: its orange circles - W3Refl; test switch RR_NOREFLECT=1 none) */
    return 0; }
static int W3Refl(int t, float *ru, float *rv, float *rr)   /* a reflector post's picture: its orange circles (up to 2, top and bottom) - their middles and radii as texture
                                                              fractions; returns how many (0: none found) */
{   RxTex *x = &g_w3a.tex[t]; unsigned *p = RX_Rgba(&g_w3a, x); int X, Y, n = 0, m, k; double sy = 0, cx[2] = { 0, 0 }, cy[2] = { 0, 0 }, cn[2] = { 0, 0 };
    if (!p) return 0;
#define W3_ORANGE(c) (((c) >> 24) >= 128 && ((c) & 255) > 170 && (((c) >> 8) & 255) > 50 && (((c) >> 8) & 255) < 200 && (((c) >> 16) & 255) < 110 && ((c) & 255) > (((c) >> 8) & 255) + 40)
    for (Y = 0; Y < x->h; Y++) for (X = 0; X < x->w; X++) if (W3_ORANGE(p[Y * x->w + X])) { sy += Y; n++; }
    if (n < 4) {   /* (none: its colours in the log, to tune W3_ORANGE) */
        int hist = 0; for (Y = 0; Y < x->h && hist < 6; Y += x->h / 8 + 1) for (X = 0; X < x->w && hist < 6; X += x->w / 4 + 1) { unsigned c = p[Y * x->w + X]; if ((c >> 24) >= 128) { LOG("world3d: reflector %.8s texel %d,%d = %u %u %u", x->name, X, Y, c & 255, (c >> 8) & 255, (c >> 16) & 255); hist++; } }
        free(p); return 0; }
    sy /= n;   /* (split at the orange pixels' mean height: the top circle and the bottom one) */
    for (Y = 0; Y < x->h; Y++) for (X = 0; X < x->w; X++) if (W3_ORANGE(p[Y * x->w + X])) { k = Y >= sy; cx[k] += X; cy[k] += Y; cn[k]++; }
#undef W3_ORANGE
    free(p);
    for (k = 0, m = 0; k < 2; k++) if (cn[k] >= 2) { ru[m] = (float)((cx[k] / cn[k] + 0.5) / x->w); rv[m] = (float)((cy[k] / cn[k] + 0.5) / x->h); rr[m] = (float)(sqrt(cn[k] / 3.14159) / x->w); m++; }
    return m; }
static int W3LampCmp(const void *a, const void *b) { return ((const W3Lamp *)a)->piece - ((const W3Lamp *)b)->piece; }
static void W3Bulb(int t, float *bu, float *bv)   /* the lamp's lens in its picture: the brightest pixels of the top 45 % (texture fractions) */
{   RxTex *x = &g_w3a.tex[t]; unsigned *p = RX_Rgba(&g_w3a, x); int X, Y, hy = x->h * 45 / 100, best = 0; double sx = 0, sy = 0, n = 0;
    *bu = 0.5f; *bv = 0.1f;
    if (!p) return;
    for (Y = 0; Y < hy; Y++) for (X = 0; X < x->w; X++) { unsigned c = p[Y * x->w + X]; int l = (c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255); if ((c >> 24) >= 128 && l > best) best = l; }
    for (Y = 0; Y < hy; Y++) for (X = 0; X < x->w; X++) { unsigned c = p[Y * x->w + X]; int l = (c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255); if ((c >> 24) >= 128 && l >= best - 40) { sx += X; sy += Y; n++; } }
    if (n) { *bu = (float)((sx / n + 0.5) / x->w); *bv = (float)((sy / n + 0.5) / x->h); }
    free(p); }
static void W3Lamps(void)
{   int i = 0, j, t, kind, cap = 0; float *bu = (float *)calloc(g_w3a.ntex + 1, sizeof(float) * 2); char *have = (char *)calloc(g_w3a.ntex + 1, 1);
    free(g_w3lamp); g_w3lamp = NULL; g_w3nlamp = 0; g_w3nsmk = 0; g_c3SmokeCb = W3SmokeAdd;   /* (the chimneys: from the live stretch's builds on - W3SmokeAdd) */
    if (!bu || !have) { free(bu); free(have); return; }
    while (i < g_w3c.nv) {
        const C3Vert *v = &g_w3c.v[i]; float oxa = 1e9f, oxb = -1e9f, oya = 1e9f, oyb = -1e9f, uL = 0; W3Lamp *L;
        t = (int)v->tex;
        if ((v->ox == 0 && v->oy == 0) || t < 0 || t >= g_w3a.ntex || !(kind = W3LampKind(g_w3a.tex[t].name))) { i++; continue; }
        for (j = i; j < g_w3c.nv && j < i + 6 && g_w3c.v[j].x == v->x && g_w3c.v[j].y == v->y && g_w3c.v[j].z == v->z && (int)g_w3c.v[j].tex == t; j++) {   /* one billboard (C3_Billboard) */
            const C3Vert *q = &g_w3c.v[j];
            if (q->ox < oxa) { oxa = q->ox; uL = q->u; } if (q->ox > oxb) oxb = q->ox; if (q->oy < oya) oya = q->oy; if (q->oy > oyb) oyb = q->oy; }
        if (kind == 3) {   /* a reflector post: one entry per orange circle, where it is on the picture */
            static float *rf; static int *rfn, rfCap; int c2;
            if (rfCap < g_w3a.ntex + 1) { free(rf); free(rfn); rfCap = g_w3a.ntex + 1; rf = (float *)calloc(rfCap, sizeof(float) * 6); rfn = (int *)calloc(rfCap, sizeof(int)); }
            if (!rf || !rfn) { i = j; continue; }
            if (!have[t]) { have[t] = 1; rfn[t] = W3Refl(t, &rf[6 * t], &rf[6 * t + 2], &rf[6 * t + 4]);
                LOG("world3d: reflector picture %.8s: %d circle(s)%s", g_w3a.tex[t].name, rfn[t], rfn[t] ? "" : " (no orange found)"); }
            for (c2 = 0; c2 < rfn[t]; c2++) { W3Lamp *R;
                if (g_w3nlamp == cap) { W3Lamp *nl = (W3Lamp *)realloc(g_w3lamp, sizeof(W3Lamp) * (cap = cap ? cap * 2 : 256)); if (!nl) break; g_w3lamp = nl; }
                R = &g_w3lamp[g_w3nlamp++]; R->x = v->x; R->y = v->y; R->z = v->z; R->cop = 0; R->glow = 0; R->fork = 0; R->refl = 1; R->piece = g_w3c.vpiece ? g_w3c.vpiece[i] : 0;
                R->gox = oxa + (oxb - oxa) * (uL < 0.5f ? rf[6 * t + c2] : 1 - rf[6 * t + c2]); R->goy = oyb - (oyb - oya) * rf[6 * t + 2 + c2];
                R->w = (oxb - oxa) * rf[6 * t + 4 + c2]; }   /* (w: the circle's radius) */
            i = j; continue; }
        if (!have[t]) { have[t] = 1; if (kind == 1) W3Bulb(t, &bu[2 * t], &bu[2 * t + 1]); else { bu[2 * t] = 0.5f; bu[2 * t + 1] = 0.12f; } }
        if (g_w3nlamp == cap) { W3Lamp *nl = (W3Lamp *)realloc(g_w3lamp, sizeof(W3Lamp) * (cap = cap ? cap * 2 : 256)); if (!nl) break; g_w3lamp = nl; }
        L = &g_w3lamp[g_w3nlamp++];
        L->x = v->x; L->y = v->y; L->z = v->z; L->w = oxb - oxa; L->cop = kind == 2; L->glow = 0; L->fork = 0; L->refl = 0; L->piece = g_w3c.vpiece ? g_w3c.vpiece[i] : 0;
        L->gox = oxa + (oxb - oxa) * (uL < 0.5f ? bu[2 * t] : 1 - bu[2 * t]); L->goy = oyb - (oyb - oya) * bu[2 * t + 1];
        i = j;
    }
    if (getenv("RR_W3LOGT")) {   /* test switch RR_W3LOGT=1: every billboard picture of the course, how often, its size */
        int *cnt = (int *)calloc(g_w3a.ntex + 1, sizeof(int)); if (cnt) { char ln[400]; int k, n = 0;
            for (j = 0; j < g_w3c.nv; j++) { t = (int)g_w3c.v[j].tex; if ((g_w3c.v[j].ox != 0 || g_w3c.v[j].oy != 0) && t >= 0 && t < g_w3a.ntex) cnt[t]++; }
            ln[0] = 0; for (k = 0; k < g_w3a.ntex; k++) if (cnt[k]) { _snprintf(ln + strlen(ln), sizeof ln - strlen(ln) - 1, " %s:%d(%dx%d)", g_w3a.tex[k].name, cnt[k], g_w3a.tex[k].w, g_w3a.tex[k].h);
                if (strlen(ln) > 300 || ++n % 12 == 0) { LOG("w3tex%s", ln); ln[0] = 0; } }
            if (ln[0]) LOG("w3tex%s", ln); free(cnt); }
        {   int np = 0, last = -1000; char ln[400]; ln[0] = 0;   /* the road patches laid flat (course3d.h C3_Patch: vertex alpha 243..245), where */
            for (j = 0; j < g_w3c.nv; j++) { unsigned a = g_w3c.v[j].rgba >> 24; if (a >= 0xf3 && a <= 0xf5 && g_w3c.vpiece[j] != last) { last = g_w3c.vpiece[j]; np++; if (strlen(ln) < 300) _snprintf(ln + strlen(ln), sizeof ln - strlen(ln) - 1, " %d(%u)", last, a); } }
            LOG("w3patches %d:%s", np, ln); } }
    if (getenv("RR_W3TEXNAMES")) { int k2; char ln[1100]; ln[0] = 0;   /* test switch RR_W3TEXNAMES=1: every picture's name (and size) in the log */
        for (k2 = 0; k2 < g_w3a.ntex; k2++) { _snprintf(ln + strlen(ln), sizeof ln - strlen(ln) - 1, " %d:%s:%dx%d", k2, g_w3a.tex[k2].name, g_w3a.tex[k2].w, g_w3a.tex[k2].h);
            if (strlen(ln) > 900 || k2 == g_w3a.ntex - 1) { LOG("w3tex%s", ln); ln[0] = 0; } } }
    if (getenv("RR_W3TEXDUMP")) {   /* test switch RR_W3TEXDUMP=<folder>: the course's tree / bush / lamp pictures as .bmp (alpha 0 = magenta); + RR_W3TEXALL=1: every picture */
        int k2; for (k2 = 0; k2 < g_w3a.ntex; k2++) { const RxTex *x = &g_w3a.tex[k2]; unsigned *px2; char fn[MAX_PATH]; FILE *o; int X, Y, gi, glob = -1;
            for (gi = 0; gi < 64; gi++) if (g_w3a.global[gi] == k2) glob = gi;   /* (and the road's own pictures: TEXG entries, named g<entry>_) */
            if (glob >= 0) { _snprintf(fn, sizeof fn, "%s\\g%02d_%s_%d.bmp", getenv("RR_W3TEXDUMP"), glob, x->name, k2); fn[sizeof fn - 1] = 0; }
            if (glob < 0 && !getenv("RR_W3TEXALL") && strncmp(x->name, "TREE", 4) && strncmp(x->name, "BUSH", 4) && strncmp(x->name, "LAMPPST", 7) && strncmp(x->name, "LMPPST", 6) && strncmp(x->name, "PRKGLMP", 7) && strncmp(x->name, "STRTLTE", 7)) continue;
            if (!(px2 = RX_Rgba(&g_w3a, (RxTex *)x))) continue;
            if (glob < 0) { _snprintf(fn, sizeof fn, "%s\\%s_%d.bmp", getenv("RR_W3TEXDUMP"), x->name, k2); fn[sizeof fn - 1] = 0; }
            if ((o = fopen(fn, "wb"))) { BITMAPFILEHEADER bh; BITMAPINFOHEADER ih; memset(&bh, 0, sizeof bh); memset(&ih, 0, sizeof ih);
                bh.bfType = 0x4d42; bh.bfOffBits = sizeof bh + sizeof ih; bh.bfSize = bh.bfOffBits + x->w * x->h * 4; ih.biSize = sizeof ih; ih.biWidth = x->w; ih.biHeight = x->h; ih.biPlanes = 1; ih.biBitCount = 32;
                fwrite(&bh, sizeof bh, 1, o); fwrite(&ih, sizeof ih, 1, o);
                for (Y = x->h - 1; Y >= 0; Y--) for (X = 0; X < x->w; X++) { unsigned c = px2[Y * x->w + X], b = (c >> 24) < 128 ? 0xff00ff : (((c & 255) << 16) | (c & 0xff00) | ((c >> 16) & 255)); fwrite(&b, 4, 1, o); }
                fclose(o); }
            free(px2); } }
    free(bu); free(have);
    if (g_w3c.lw && g_w3c.obN >= g_w3c.n) for (j = 0; j < g_w3c.n; j++) for (kind = 0; kind < 8; kind++) if (g_w3c.lw[j][kind][3] != 0) {   /* the lamps the course builds itself (course3d.h C3_Lamp: the bridge's) */
        W3Lamp *L; if (g_w3nlamp == cap) { W3Lamp *nl = (W3Lamp *)realloc(g_w3lamp, sizeof(W3Lamp) * (cap = cap ? cap * 2 : 256)); if (!nl) break; g_w3lamp = nl; }
        L = &g_w3lamp[g_w3nlamp++]; L->x = g_w3c.lw[j][kind][0]; L->y = g_w3c.lw[j][kind][1]; L->z = g_w3c.lw[j][kind][2]; L->gox = 0; L->cop = 0; L->refl = 0; L->piece = j;
        L->glow = g_w3c.lw[j][kind][3] < 0; L->goy = L->glow ? -g_w3c.lw[j][kind][3] : g_w3c.lw[j][kind][3]; L->w = L->glow ? 150 : 640; L->fork = 0;
        if (L->glow && L->goy > C3_FKCODE) { L->fork = L->goy > 2 * C3_FKCODE ? 2 : 1; L->goy -= (float)(L->fork * C3_FKCODE); L->gox = (float)((L->fork == 1 ? -1 : 1) * C3_FKLAMPX * C3_FKUNIT); L->glow = 0; L->w = 200; } }
    if (g_w3nlamp) qsort(g_w3lamp, g_w3nlamp, sizeof(W3Lamp), W3LampCmp);
    {   int j, lo = -1, hi = -1, nw = 0; for (j = 0; j < g_w3c.nv; j++) if ((g_w3c.v[j].rgba >> 24) == 0xfd) { int pc = g_w3c.vpiece ? g_w3c.vpiece[j] : 0; if (lo < 0 || pc < lo) lo = pc; if (pc > hi) hi = pc; nw++; }
        if (nw) LOG("world3d: water %d vertices, pieces %d..%d", nw, lo, hi); }
    LOG("world3d: %d lights (lamps, parked police cars), pieces %d..%d", g_w3nlamp, g_w3nlamp ? g_w3lamp[0].piece : -1, g_w3nlamp ? g_w3lamp[g_w3nlamp - 1].piece : -1); }
static int g_w3glow = -1, g_w3glowGen = -1;
static int W3GlowTex(void)   /* the halo picture (white, soft round; made again after the race start drops the renderer's textures) */
{   if (g_w3glowGen != g_w3texGen) { unsigned px[64 * 64]; int x, y;
        for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) { float dx = (x + 0.5f) / 32 - 1, dy = (y + 0.5f) / 32 - 1, d = dx * dx + dy * dy, a = d < 1 ? (float)(0.7 * exp(-d * 14) + 0.3 * exp(-d * 3)) * (1 - d) : 0;
            px[y * 64 + x] = ((unsigned)(a * 255) << 24) | 0xFFFFFFu; }
        g_w3glow = R3_Texture(&g_w3r, px, 64, 64); g_w3glowGen = g_w3texGen; }
    return g_w3glow; }
/* ---- grass (user, 2026-11-14: "if its green terrain can you put grass foliage"): tufts of grass blades as small billboards on the flat green ground.
   W3GrassInit (course load) collects the triangles: fixed geometry, unmarked (vertex alpha 255: not the road / footpath / snow / water), facing up,
   green (their colour, or their texture's average colour) - with their texture coordinates and shade.  W3Grass (every frame) scatters tufts on them
   out to the draw distance (W3Far, as the world fades into the sky) at hashed places (the same every frame: they stay put): ~1 per W3_GRCELL^2 units
   near the eye, beyond W3_GRNEAR fewer (1 / distance) and bigger.  A tuft takes the colour of the ground texel under it (times the ground's shade),
   so it matches the terrain; the blade picture is grey (light tips, dark roots).  Units: a lane ~250 wide.  Test switch RR_W3NOGRASS=1: none ---- */
static unsigned W3Rgba(float r, float g, float b, float a);   /* (below) */
static double W3Far(void);
#define W3_GRCELL 38.7f   /* (40 % fewer than 30) */
#define W3_GRNEAR 3000.0f   /* (user: "increase the distance ... its barely visible": was 900, with 1 / d^2 beyond) */
#define W3_GRMAX 600000   /* (user: "cap the tuffs please 20k", then "increase the tuff limit": the pop-in near the camera; Grass Extreme - 60000 - removed again;
                             then "increase the tuff count abit please 40%": 35000 -> 49000; 100000 tried, "too high"; then with the road strip "increase the cap by 400k":
                             449000 - g_grCap, the F10 panel's; this is the buffer's room, its most) */
/* True 3D detail > Effects distance: how far every distance-limited effect reaches - the grass (and how far it stays thick), the rooms behind the
   windows, their depth, the walls' relief, rain on the road (render3d.h opt.z) - all alike (user, 2026-11-15: "the same distance limit applied not
   individually").  Near / medium / far = 15 / 30 / 55 % of the draw distance (Extreme, 97 %, removed again: user, 2026-11-15) */
static double W3FxDist(void) { static const double fr[3] = { 0.15, 0.3, 0.55 }; return W3Far() * fr[g_vid.gdist < 0 ? 0 : g_vid.gdist > 2 ? 2 : g_vid.gdist]; }
/* what the camera can see this frame (user, 2026-11-15: "it shouldnt be rendered if they cant be seen"): the view's planes from its view-projection
   (W3Draw: W3ViewPlanes(f.vp)), and W3InView(x, y, z, r) = 1 when a sphere of radius r there reaches into the view.  The per-frame effects - grass,
   tree / lamp shadows, light halos, broken hydrants, drops and blood - make nothing for what is out of it */
static float g_w3pl[5][4]; static int g_w3plOk; static float g_w3fpxT = 1000;   /* (+ the focal length in the 3D picture's pixels) */
static void W3ViewPlanes(const float *vp)
{   int i, q; for (i = 0; i < 5; i++) {   /* left, right, bottom, top (w +- x, y), near (w - z: reversed depth, render3d.h R3_Persp); row vectors: clip = v * vp; inside >= 0 */
        int c = i < 2 ? 0 : i < 4 ? 1 : 2; float sg = (i & 1) || i == 4 ? -1.0f : 1.0f, l;
        for (q = 0; q < 4; q++) g_w3pl[i][q] = vp[q * 4 + 3] + sg * vp[q * 4 + c];
        l = sqrtf(g_w3pl[i][0] * g_w3pl[i][0] + g_w3pl[i][1] * g_w3pl[i][1] + g_w3pl[i][2] * g_w3pl[i][2]); if (l > 0) for (q = 0; q < 4; q++) g_w3pl[i][q] /= l; }
    g_w3plOk = 1; }
static int W3InView(float x, float y, float z, float r)
{   int i; if (!g_w3plOk) return 1;
    for (i = 0; i < 5; i++) if (g_w3pl[i][0] * x + g_w3pl[i][1] * y + g_w3pl[i][2] * z + g_w3pl[i][3] < -r) return 0;
    return 1; }
typedef struct W3GrTri { float a[3], b[3], c[3]; float ua, va, ub, vb, uc, vc; float area; int tex; unsigned rgba; float lat; int dry, piece; float fx, fz, fc, fs, eL, eR; int fork; float bx, bz, bc, bs, bL, bR; float mx, my, mz, rad, sra, dmax, dkey; } W3GrTri;   /* (m: the centre, rad: its bounding sphere, sra: sqrt(area) - worked out once, W3GrAdd) */   /* fx fz fc fs: its road piece's centre and heading (cos, sin): a point's distance from the centre line */   /* tex < 0: rgba = the colour; else rgba = the shade */
static W3GrTri *g_w3gr; static int g_w3ngr, g_w3grTex = -1, g_w3grGen = -1;
static unsigned **g_w3grPx; static int g_w3grNpx;   /* the green textures' pixels (ABGR), per course texture - blurred (W3GrBlur): the tufts' colours */
/* a green ground texture's pixels made the average of their 5 x 5 neighbourhood (wrapping; see-through ones left out), once: a tuft takes ONE pixel of
   it - the same colour at every distance (user, 2026-11-15: "the tuff changes colour the closer i ride to it": it had been 9 pixels near, 1 at mid
   range and the whole texture's average far off).  Frees px, returns the blurred copy (px itself if out of memory) */
static unsigned *W3GrBlur(unsigned *px, int w, int h)
{   unsigned *o; int x, y, dx, dy;
    if (!px || w <= 0 || h <= 0 || !(o = (unsigned *)malloc(sizeof(unsigned) * w * h))) return px;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        unsigned sr = 0, sg = 0, sb = 0, n = 0;
        for (dy = -2; dy <= 2; dy++) for (dx = -2; dx <= 2; dx++) { unsigned c = px[((y + dy + h) % h) * w + (x + dx + w) % w]; if (!(c >> 24)) continue; sr += c & 255; sg += (c >> 8) & 255; sb += (c >> 16) & 255; n++; }
        o[y * w + x] = n ? (sr / n) | ((sg / n) << 8) | ((sb / n) << 16) | 0xff000000u : 0; }
    free(px); return o; }
/* which tuft (Game Options / True 3D detail > Grass; user 2026-12-28 "do more tuffs types by course. make it an option to cycle the tuffs between off, standard and the new ones"): 0 the drawn one, 2 .. 6 those
   rendered in Blender (hd\props\TUFTA .. E.png, analysis\tufts; grey but for the blades' own differences) - meadow, lush, dry, wild, mountain; setting 1: each course its own.  RR_TUFT=<0..6> for tests */
static int W3GrType(void)
{   static const int by[6] = { 2, 3, 6, 2, 5, 4 }; static int e = -2; int t; if (e == -2) { const char *v = getenv("RR_TUFT"); e = v && *v ? atoi(v) : -1; } t = e >= 0 && e <= 6 ? e : g_vid.gtuft;
    return t == 1 ? by[g_w3hdTrack >= 1 && g_w3hdTrack <= 5 ? g_w3hdTrack : 0] : t; }
static int W3GrassTex(void)   /* a clump of blades: grey, dark at the root, light at the tips (the ground's colour comes per tuft), alpha cut-out */
{   int ty = W3GrType();
    if (ty >= 2) { static unsigned *px[7]; static int tried[7], tx[7], gen[7], d;
        if (!tried[ty]) { tried[ty] = 1; for (d = 0; d < g_mwNDir && !px[ty]; d++) { char p[MAX_PATH]; _snprintf(p, sizeof p - 1, "%s\\hd\\props\\TUFT%c.png", g_mwDir[d], 'A' + ty - 2); p[sizeof p - 1] = 0; px[ty] = C3G_LoadPng(p, 512, 256); } }
        if (px[ty]) { if (gen[ty] != g_w3texGen + 1) { gen[ty] = g_w3texGen + 1; tx[ty] = R3_Texture(&g_w3r, px[ty], 512, 256); } if (tx[ty] >= 0) return tx[ty]; } }   /* (one made the first time it is asked for in a race) */
    if (g_w3grGen != g_w3texGen) { static unsigned px[64 * 128]; int x, y, k; unsigned s = 12345u;
        memset(px, 0, sizeof px);
        for (k = 0; k < 46; k++) {   /* blades: from the bottom, leaning a random way, curving, tapering */
            float x0, lean, curve, hgt, w0; s = s * 1103515245u + 12345u; x0 = 18 + (s >> 16) % 92; s = s * 1103515245u + 12345u; lean = ((int)((s >> 16) % 200) - 100) / 100.0f * 26;
            s = s * 1103515245u + 12345u; curve = ((int)((s >> 16) % 200) - 100) / 100.0f * 12; s = s * 1103515245u + 12345u; hgt = 30 + (s >> 16) % 33; w0 = 2.2f + (k % 3) * 0.6f;
            for (y = 0; y < (int)hgt; y++) { float t = y / hgt, cx = x0 + lean * t + curve * t * t, hw = w0 * (1 - t) + 0.35f; int xa = (int)floorf(cx - hw), xb = (int)ceilf(cx + hw), yy = 63 - y;
                for (x = xa; x <= xb; x++) { int sh; if (x < 0 || x >= 128 || yy < 0) continue; sh = (int)(150 + 105 * t) - (x < cx ? 12 : 0) + (k % 4) * 5; if (sh > 255) sh = 255;
                    px[yy * 128 + x] = 0xFF000000u | ((unsigned)sh << 16) | ((unsigned)sh << 8) | (unsigned)sh; } } }   /* (grey: the tuft's colour is the ground's) */
        g_w3grTex = R3_Texture(&g_w3r, px, 128, 64); g_w3grGen = g_w3texGen; }
    return g_w3grTex; }
static int W3IsGreen(unsigned rgba) { int r = rgba & 255, g = (rgba >> 8) & 255, b = (rgba >> 16) & 255; return g > 40 && g >= r * 0.93 && g > b * 1.15; }   /* (ABGR; green or dry yellow-green grass, not brown dirt) */
static unsigned char *g_w3texGreen;   /* per course texture: 2 = not looked at yet, 1 = green ground, 0 = not */
static W3GrTri *g_w3grL; static int g_w3ngrL, g_w3grLcap;   /* the live stretch's ground triangles (W3GrassLive) */
/* the ground triangles grass grows on of course mesh cc (the static one, or the live stretch round the camera - its ground is the game's own and can
   lie higher or lower than the file's: user, "the tuft isnt following the terrain properly") */
/* a big ground triangle (an edge over W3_GRSPLIT) in four (W3GrAdd): the grass's list holds small triangles only (user, 2026-11-15: "can we not draw
   big triangles and just draw small triangles") - each culled on its own, the far ground's huge ones no longer tried tuft by tuft.  0 = small enough */
#define W3_GRSPLIT 2000.0f
static int W3GrSplit(const W3GrTri *T, W3GrTri *out)
{   float e0 = (T->b[0] - T->a[0]) * (T->b[0] - T->a[0]) + (T->b[2] - T->a[2]) * (T->b[2] - T->a[2]), e1 = (T->c[0] - T->b[0]) * (T->c[0] - T->b[0]) + (T->c[2] - T->b[2]) * (T->c[2] - T->b[2]),
          e2 = (T->a[0] - T->c[0]) * (T->a[0] - T->c[0]) + (T->a[2] - T->c[2]) * (T->a[2] - T->c[2]), ab[5], bc[5], ca[5], A5[5], B5[5], C5[5];   /* (x y z u v of the corners and the edges' middles) */
    int k, j;
    if (e0 <= W3_GRSPLIT * W3_GRSPLIT && e1 <= W3_GRSPLIT * W3_GRSPLIT && e2 <= W3_GRSPLIT * W3_GRSPLIT) return 0;
    for (k = 0; k < 3; k++) { A5[k] = T->a[k]; B5[k] = T->b[k]; C5[k] = T->c[k]; }
    A5[3] = T->ua; A5[4] = T->va; B5[3] = T->ub; B5[4] = T->vb; C5[3] = T->uc; C5[4] = T->vc;
    for (k = 0; k < 5; k++) { ab[k] = (A5[k] + B5[k]) / 2; bc[k] = (B5[k] + C5[k]) / 2; ca[k] = (C5[k] + A5[k]) / 2; }
    {   const float *t4[4][3] = { { A5, ab, ca }, { ab, B5, bc }, { ca, bc, C5 }, { ab, bc, ca } };
        for (k = 0; k < 4; k++) { W3GrTri *q = &out[k]; *q = *T; q->area = T->area / 4;
            for (j = 0; j < 3; j++) { q->a[j] = t4[k][0][j]; q->b[j] = t4[k][1][j]; q->c[j] = t4[k][2][j]; }
            q->ua = t4[k][0][3]; q->va = t4[k][0][4]; q->ub = t4[k][1][3]; q->vb = t4[k][1][4]; q->uc = t4[k][2][3]; q->vc = t4[k][2][4]; } }
    return 1; }
/* the grass's tunables - the F10 panel in a True 3D race changes them live (user, 2026-11-15: "give me options to manipulate the tuffs please distance,
   density etc, if i push f10"; W3GrPanel) */
static float g_grShare = 0.08f, g_grStrip = 0.3f, g_grStripW = 2250, g_grFull = 0, g_grFall = 600, g_grReach = 0.42f,   /* (share 0.10 -> 0.08, reach 0.35 -> 0.42: user note 2026-12-16 Napa 5357
                                                                     "with the tuff popin can you increase the distance abit maybe by 20% and just reduce the density by 20% please") */ g_grSize = 3.0f, g_grMinPx = 1.0f, g_grMip = 0.6f, g_grCap = 8000;
/* (the defaults: the user's own from the F10 panel, 2026-11-15 "These are the settings i want, can you default the game to these settings please. can you
   cap 15k please"; then shot_20261115_025517_197 - reach 0.35, size 3, cap 8000 - "make it default for the High mode") */
static int g_grLast; static float g_grLastMs;   /* (the last frame's tufts and CPU time: the panel's figures) */
/* True 3D detail > Grass density: Off / Low / Medium / High - the panel's values are High's, the others scaled from them (user, 2026-11-15: "take
   shot_20261115_025517_197 as high and then ramp it down ... just calculate it dynamically"): spots, strip and cap x 1 / 0.6 / 0.3, the reach x 1 / 0.8 / 0.65 */
static float W3GrLevel(void) { return g_vid.grass ? 1.0f : 0; }   /* (low .3 / medium .6 gone, 2026-12-26) */
static float W3GrSide(float lat);   /* (below) */
static int W3OldForkTuft(void);   /* (below) */
/* one ground triangle into the grass's list: big ones in small parts (W3GrSplit), the parts wholly outside the grass's strip by the road (W3GrSide 0)
   left out - the strip stays a few thousand small triangles, the far fields none */
static float W3GrLatMin(const W3GrTri *T)   /* triangle T's corner nearest the road (0: across it) - on a split piece the nearer of A and B (RR_OLDFORKTUFT=1: A alone;
                                               user note 2026-12-16 Napa Valley 697 "on fork b there is no tuffs at all": B's side, ~14000 off A, had been dropped) */
{   float l0 = (T->a[0] - T->fx) * T->fc - (T->a[2] - T->fz) * T->fs, l1 = (T->b[0] - T->fx) * T->fc - (T->b[2] - T->fz) * T->fs, l2 = (T->c[0] - T->fx) * T->fc - (T->c[2] - T->fz) * T->fs;
    float la = (l0 > 0) == (l1 > 0) && (l1 > 0) == (l2 > 0) ? fminf(fabsf(l0), fminf(fabsf(l1), fabsf(l2))) : 0;
    if (T->fork && !W3OldForkTuft()) { float m0 = (T->a[0] - T->bx) * T->bc - (T->a[2] - T->bz) * T->bs, m1 = (T->b[0] - T->bx) * T->bc - (T->b[2] - T->bz) * T->bs, m2 = (T->c[0] - T->bx) * T->bc - (T->c[2] - T->bz) * T->bs,
        lb = (m0 > 0) == (m1 > 0) && (m1 > 0) == (m2 > 0) ? fminf(fabsf(m0), fminf(fabsf(m1), fabsf(m2))) : 0; if (lb < la) la = lb; }
    return la; }
static void W3GrAdd(W3GrTri **arr, int *nn, int *capp, W3GrTri *T, int depth)
{   float latMin = W3GrLatMin(T); W3GrTri q[4]; int k;
    if (latMin > 9000) return;   /* (well past the grass, whatever the F10 panel sets) */
    if (depth < 8 && W3GrSplit(T, q)) { for (k = 0; k < 4; k++) W3GrAdd(arr, nn, capp, &q[k], depth + 1); return; }
    {   float mx = (T->a[0] + T->b[0] + T->c[0]) / 3, mz = (T->a[2] + T->b[2] + T->c[2]) / 3; T->lat = (float)fabs((mx - T->fx) * T->fc - (mz - T->fz) * T->fs);
        if (T->fork && !W3OldForkTuft()) { float lb = (float)fabs((mx - T->bx) * T->bc - (mz - T->bz) * T->bs); if (lb < T->lat) T->lat = lb; } }   /* (a split piece: the nearer road) */
    {   const float *V3[3] = { T->a, T->b, T->c }; float r2 = 0, e2; int q;   /* (the centre and bounding sphere W3Grass tests each frame: once here) */
        T->mx = (T->a[0] + T->b[0] + T->c[0]) / 3; T->my = (T->a[1] + T->b[1] + T->c[1]) / 3; T->mz = (T->a[2] + T->b[2] + T->c[2]) / 3;
        for (q = 0; q < 3; q++) { e2 = (V3[q][0] - T->mx) * (V3[q][0] - T->mx) + (V3[q][1] - T->my) * (V3[q][1] - T->my) + (V3[q][2] - T->mz) * (V3[q][2] - T->mz); if (e2 > r2) r2 = e2; }
        T->rad = sqrtf(r2); T->sra = sqrtf(T->area); T->dkey = -1e30f; }   /* (dmax: W3GrDensMax) */
    if (*nn == *capp) { W3GrTri *n2 = (W3GrTri *)realloc(*arr, sizeof(W3GrTri) * (*capp = *capp ? *capp * 2 : 4096)); if (!n2) return; *arr = n2; }
    (*arr)[(*nn)++] = *T; }
/* the course's sand and dirt (user, 2026-12-05 "when riding on sand or dirt terrain make sure that particles spit up from the tyre please"): the ground triangles that are
   no grass, textured in a warm colour (sand, earth - the average's red well above its blue; not asphalt, concrete, wood, brick by the picture's name) - W3Splash throws
   that colour up off the rear tyre as it does off grass and dry dirt (W3GroundAt).  Collected with the grass (W3GrassCollect, the course file's), by road piece */
typedef struct W3SoTri { float a[3], b[3], c[3], col[3]; int piece; } W3SoTri;
static W3SoTri *g_w3so; static int g_w3nso, g_w3socap, *g_w3soStart; static unsigned *g_w3texAvg;
static int W3SoilTex(int t)   /* 1: picture t is sand / earth */
{   const char *nm = g_w3a.tex[t].name; unsigned c; int r, g, b; static const char *const no[] = { "ROAD", "WOOD", "PLNK", "PLANK", "BOARD", "DECK", "BRICK", "BRK", "COBB", "PAVE", "CONC", "TILE", "ROOF", "WALL", "TRAM", "RAIL", "PIER" }; int i;
    if (!g_w3texAvg || !(c = g_w3texAvg[t])) return 0;
    for (i = 0; i < (int)(sizeof no / sizeof no[0]); i++) if (strstr(nm, no[i])) return 0;
    r = c & 255; g = (c >> 8) & 255; b = (c >> 16) & 255;
    return r >= 80 && r - b >= 28 && r >= g; }
static void W3SoilAdd(const C3Vert *A, const C3Vert *B, const C3Vert *C, int t, int pc)
{   W3SoTri *T; unsigned c; float vr, vg, vb;
    if (!W3SoilTex(t)) return;
    if (g_w3nso == g_w3socap) { W3SoTri *n2 = (W3SoTri *)realloc(g_w3so, sizeof(W3SoTri) * (g_w3socap = g_w3socap ? g_w3socap * 2 : 4096)); if (!n2) { g_w3socap = g_w3nso; return; } g_w3so = n2; }
    T = &g_w3so[g_w3nso++]; c = g_w3texAvg[t];
    T->a[0] = A->x; T->a[1] = A->y; T->a[2] = A->z; T->b[0] = B->x; T->b[1] = B->y; T->b[2] = B->z; T->c[0] = C->x; T->c[1] = C->y; T->c[2] = C->z; T->piece = pc;
    vr = vg = vb = 1.0f; (void)A;   /* (the picture's own colour: the vertex's shading made the spray a dark grey smudge on bright sand) */
    T->col[0] = (c & 255) / 255.0f * vr; T->col[1] = ((c >> 8) & 255) / 255.0f * vg; T->col[2] = ((c >> 16) & 255) / 255.0f * vb; }
static int W3SoCmp(const void *a, const void *b) { return ((const W3SoTri *)a)->piece - ((const W3SoTri *)b)->piece; }
static void W3SoilIndex(void)
{   int k, i = 0;
    free(g_w3soStart); g_w3soStart = NULL;
    if (!g_w3nso || !(g_w3soStart = (int *)malloc(sizeof(int) * (g_w3c.n + 2)))) return;
    qsort(g_w3so, g_w3nso, sizeof(W3SoTri), W3SoCmp);
    for (k = 0; k <= g_w3c.n + 1; k++) { while (i < g_w3nso && g_w3so[i].piece < k) i++; g_w3soStart[k] = i; } }
static int W3SoilAt(float x, float z, int kc, float *col)   /* 1: (x, z) is on sand / earth (near piece kc) - its colour */
{   int i, lo = kc - 40, hi = kc + 80;
    if (!g_w3soStart) return 0;
    if (lo < 0) lo = 0; if (hi > g_w3c.n) hi = g_w3c.n; if (hi < lo) return 0;
    for (i = g_w3soStart[lo]; i < g_w3soStart[hi]; i++) { const W3SoTri *T = &g_w3so[i]; float d1, d2, d3; int neg, pos;
        if ((x < T->a[0] && x < T->b[0] && x < T->c[0]) || (x > T->a[0] && x > T->b[0] && x > T->c[0]) || (z < T->a[2] && z < T->b[2] && z < T->c[2]) || (z > T->a[2] && z > T->b[2] && z > T->c[2])) continue;
        d1 = (x - T->b[0]) * (T->a[2] - T->b[2]) - (T->a[0] - T->b[0]) * (z - T->b[2]); d2 = (x - T->c[0]) * (T->b[2] - T->c[2]) - (T->b[0] - T->c[0]) * (z - T->c[2]);
        d3 = (x - T->a[0]) * (T->c[2] - T->a[2]) - (T->c[0] - T->a[0]) * (z - T->a[2]); neg = d1 < 0 || d2 < 0 || d3 < 0; pos = d1 > 0 || d2 > 0 || d3 > 0;
        if (neg && pos) continue;
        col[0] = T->col[0]; col[1] = T->col[1]; col[2] = T->col[2]; return 1; }
    return 0; }
/* the Sierra's forest floor (REDWOOD, REDWOOD DUFF, RAIL FENCE grounds) grows tufts too: in the floor's own colour, about two in five green (user notes 2026-12-15 at 514 "can you put
   some tuffs for the lawns please ... make the tuffs match the terrain colour and mix green tuffs into it", 1651 "random tuffs of grass ... all throughout the trees", 2472 "mix it with
   red and green tuffs on this terrain"); W3GrTri.dry 3.  RR_OLDSIERRATUFTS=1 as before */
static int W3PenLawnTufts(int t, int k)   /* the Peninsula's LAWN away from houses (no buildings either side of piece k): tufts, not mowed - the hills' grass (note 2026-12-15 at 2056
                                            "looks very plain"); a house's lawn mowed as before.  RR_OLDLAWNTUFTS=1: mowed everywhere */
{   static int old = -1; int sd; if (old < 0) old = getenv("RR_OLDLAWNTUFTS") != NULL;
    if (old || g_w3hdTrack != 3 || g_w3a.nground <= C3_GLAWN || t != g_w3a.ground0 + C3_GLAWN || k < 0 || k >= g_w3c.n) return 0;
    for (sd = 0; sd < 2; sd++) if (C3_SideBld(&g_w3a, &g_w3c.piece[k].halfA, k, 0, sd)) return 0;
    return 1; }
static int W3SierraTufts(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDSIERRATUFTS") != NULL; return !old && g_w3hdTrack == 2; }
static int W3SnowPiece(int k)   /* the Sierra: piece k has snow (SNOW ground) on a side - its tufts frosted */
{   int h, s;
    for (h = 0; h < 2; h++) for (s = 0; s < 2; s++) if (C3_ExtSideHas(&g_w3a, k, h, s, 28)) return 1;
    return 0; }
static int W3DuffMix(int t)
{   if (!W3SierraTufts() || t < 0 || g_w3a.nground <= C3_GFENCE) return 0;
    return t == g_w3a.ground0 || t == g_w3a.ground0 + C3_GDUFF || t == g_w3a.ground0 + C3_GFENCE
        || (t == g_w3a.ground0 + C3_GFOREST && !getenv("RR_OLDFORESTTUFT")); }   /* (FOREST's floor among its firs too - user note 2026-12-15 at 1725 "where the trees are can you random tuffs that
                                                                                   match the tree colour here, not alot") */
static void W3GrassCollect(const C3Course *cc, W3GrTri **arr, int *nn, int *capp)
{   int i;
    for (i = 0; i + 2 < cc->nv; i += 3) {
        const C3Vert *A = &cc->v[i], *B = &cc->v[i + 1], *C = &cc->v[i + 2]; float u[3], v[3], n[3], l; int t = (int)A->tex, green, mix = 0,
            dry = (A->rgba >> 24) == 0xef && (B->rgba >> 24) == 0xef && (C->rgba >> 24) == 0xef;   /* (dirt, course3d.h C3_TexDirt: sparse dry scrub) */
        if (A->ox != 0 || A->oy != 0 || B->ox != 0 || B->oy != 0 || (!dry && (((A->rgba >> 24) != 0xff && (A->rgba >> 24) != (C3_GROUNDA >> 24)) || ((B->rgba >> 24) != 0xff && (B->rgba >> 24) != (C3_GROUNDA >> 24)) || ((C->rgba >> 24) != 0xff && (C->rgba >> 24) != (C3_GROUNDA >> 24))))) continue;
        u[0] = B->x - A->x; u[1] = B->y - A->y; u[2] = B->z - A->z; v[0] = C->x - A->x; v[1] = C->y - A->y; v[2] = C->z - A->z;
        n[0] = u[1] * v[2] - u[2] * v[1]; n[1] = u[2] * v[0] - u[0] * v[2]; n[2] = u[0] * v[1] - u[1] * v[0]; l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l < 1e-3f || fabsf(n[1]) / l < 0.62f) continue;
        if (g_c3Verge && t == g_c3Verge && fabsf(n[1]) / l < 0.88f && !getenv("RR_OLDSEATUFT")) continue;   /* (the coast's bank falling away past the rail: only the tops of its tall weeds showed over the edge, as if they
                                                         grew out of the sea - 2026-12-29 Pacific 3375; RR_OLDSEATUFT=1 as before) */   /* (flat enough to grow on: up to ~50 degrees) */
        if (t < 0 && l * 0.5f < 400) continue;   /* (no tufts on the fallen leaves round the city's tree pits - user, 2026-11-15: course3d.h C3_Leaves, flat green
                                                     untextured diamonds of ~135 units at most; ground is never a flat-colour triangle smaller than one tuft) */
        if (t >= 0 && t < g_w3a.ntex && g_w3a.tex[t].edgeOf) continue;   /* (a torn blend edge, course3d.h C3_Blend: laid over ground that has its own tufts - its spots the same, each
                                                                          tuft twice, a little higher and another colour, fighting for the depth: user, 2026-11-19 "the grass tuffs is overlapping") */
        if (dry && g_w3hdTrack == 4 && t >= 0 && t < g_w3a.ntex && !_strnicmp(g_w3a.tex[t].name, "HILL11", 6) && !getenv("RR_OLDSTRAW")) dry = 0;   /* (Napa's straw hillside, laid as dirt:
                                                         grass tufts in its own colours, not the dirt's sparse scrub - user note 2026-12-16 at 697) */
        if (dry) green = 1;
        else if (t < 0 || t >= g_w3a.ntex) green = l * 0.5f >= 25000 && W3IsGreen(A->rgba);   /* (flat colour: green ground only when big - the far fields; an umbrella's panel, a towel, a
                                                            box are small: user note 2026-11-29 "Theres grass on the green umbrellas can you remove the automatic classification of grass") */
        else {
            if (g_w3texGreen && g_w3texGreen[t] == 2) {   /* the texture's average colour, once; a green one's pixels kept for the tufts' colours */
                RxTex *x = &g_w3a.tex[t]; unsigned *rgba = RX_Rgba(&g_w3a, x); double r = 0, g = 0, b = 0; int k, n2 = 0;
                g_w3texGreen[t] = 0;
                if (rgba) { for (k = 0; k < x->w * x->h; k += 3) if (rgba[k] >> 24) { r += rgba[k] & 255; g += (rgba[k] >> 8) & 255; b += (rgba[k] >> 16) & 255; n2++; } }
                if (n2) g_w3texGreen[t] = (unsigned char)W3IsGreen((unsigned)(r / n2) | ((unsigned)(g / n2) << 8) | ((unsigned)(b / n2) << 16));
                if (n2 && g_w3hdTrack == 5 && (!_strnicmp(x->name, "HILL", 4) || !_strnicmp(x->name, "TOP", 3))) g_w3texGreen[t] = _strnicmp(x->name, "HILL40", 6) != 0;   /* (Pacific Highway: every hill
                                                         grass grows tufts - the grey-green HILL41A failed the green test; their tufts take the ground's own colour - user, 2026-12-07 "they should all have the
                                                         tuffs"; the HILL40 pictures are no grass: "hill400 is not, hill40a is not hill40b, hill40c is not") */
                if (n2 && g_c3Verge && (t == g_c3Verge - 1 || t == g_c3Verge)) g_w3texGreen[t] = 1;   /* (the coast's roadside: tufts on its grass only - W3GrSpots) */
                if (n2 && g_w3hdTrack == 4 && !_strnicmp(x->name, "HILL41", 6) && !getenv("RR_OLDNAPA41")) g_w3texGreen[t] = 1;   /* (Napa's grey-green verge just missed the green test: bare pebbles beside its
                                                         neighbours' grass, 2026-12-29 at 4125; RR_OLDNAPA41=1 as before) */
                if (!_strnicmp(x->name, "SURF", 4)) g_w3texGreen[t] = 0;   /* (the sea's foam is no grass) */
                if (n2 && !_stricmp(x->name, "SANDG")) g_w3texGreen[t] = 1;
                if (n2 && g_w3hdTrack == 4 && !_strnicmp(x->name, "HILL11", 6) && !getenv("RR_OLDSTRAW")) g_w3texGreen[t] = 1;   /* (Napa's straw hillside: tufts in its own colours - user note
                                                         2026-12-16 at 697 "put tuffs on it matching the colour of the texture") */   /* (SANDG: dying grass - tufts in its own straw colour, user 2026-12-13 "tuff yellow grass please like the grass is dying") */
                if (n2 && g_w3texAvg) g_w3texAvg[t] = 0xff000000u | (unsigned)(r / n2) | ((unsigned)(g / n2) << 8) | ((unsigned)(b / n2) << 16);
                if (getenv("RR_GRASSLOG") && n2) LOG("grasslog: %.8s avg %.0f %.0f %.0f green %d mowed %d", x->name, r / n2, g / n2, b / n2, g_w3texGreen[t], C3_TexMowed(&g_w3a, t));   /* (test switch RR_GRASSLOG=1: each ground picture's grass test) */
                if (g_w3texGreen[t] == 1 && g_w3grPx) g_w3grPx[t] = W3GrBlur(rgba, x->w, x->h); else free(rgba); }
            green = g_w3texGreen ? g_w3texGreen[t] == 1 : 0;
            if (green && C3_TexMowed(&g_w3a, t) && !W3SierraTufts() && !W3PenLawnTufts(t, cc->vpiece ? cc->vpiece[i] : 0)) green = 0;   /* (mowed grass: course3d.h C3_TexMowed - on the Sierra tufts all the same: user note 2026-12-15 at 865
                                                                                     "make sure theres tuffs on this grass") */
            if (!green && W3DuffMix(t)) { green = 1; mix = 1; }
            if (g_w3hdTrack == 3 && t == g_w3a.ground0 + C3_GSANDGRASS && C3_Marsh(cc->vpiece ? cc->vpiece[i] : 0)) { green = 1; mix = 2; }
            if (g_w3hdTrack == 3 && t == g_w3a.ground0 + C3_GLAWN && C3_Marsh(cc->vpiece ? cc->vpiece[i] : 0) && !getenv("RR_OLDMARSHLAWN")) { green = 1; mix = 2; }
            if (g_w3hdTrack == 3 && g_w3a.ncab && t == g_w3a.cab0 + C3C_SWGRASS) { green = 1; mix = 2; }   /* (the marsh's own grass, SWGRASS: its tufts) */ }   /* (the marsh's land
                                                                                     - LAWN since 2026-12-15 - its tufts as the islands', not mowed: user "the grass teerrain used has no tuffs?") */   /* (the Peninsula's marsh islands - course3d.h
                                                                                     C3_MarshIslands: thick tall tufts out of the water) */
        if (!green) { if (arr == &g_w3gr && t >= 0 && t < g_w3a.ntex) W3SoilAdd(A, B, C, t, cc->vpiece ? cc->vpiece[i] : 0); continue; }
        {   W3GrTri TT, *T = &TT; int pc = cc->vpiece ? cc->vpiece[i] : 0; const C3Frame *F;
            T->a[0] = A->x; T->a[1] = A->y; T->a[2] = A->z; T->b[0] = B->x; T->b[1] = B->y; T->b[2] = B->z; T->c[0] = C->x; T->c[1] = C->y; T->c[2] = C->z;
            T->ua = A->u; T->va = A->v; T->ub = B->u; T->vb = B->v; T->uc = C->u; T->vc = C->v; T->piece = pc;
            {   static int gl = -1; if (gl < 0) gl = getenv("RR_GRTRILOG") ? atoi(getenv("RR_GRTRILOG")) : 0; if (gl && abs(pc - gl) <= 1 && g_w3c.frame) { const C3Frame *f = &g_w3c.frame[pc]; double cx = (A->x + B->x + C->x) / 3 - f->x, cz = (A->z + B->z + C->z) / 3 - f->z;   /* (test switch RR_GRTRILOG=<piece>) */
                LOG("grtri: piece %d %.8s u %.0f h %.0f ny %.2f area %.0f rgba %08x", pc, t >= 0 && t < g_w3a.ntex ? g_w3a.tex[t].name : "-", cx * cos(f->heading) - cz * sin(f->heading), (A->y + B->y + C->y) / 3 - f->y, fabsf(n[1]) / l, l * 0.5f, A->rgba); } }
            T->area = l * 0.5f; T->tex = (t >= 0 && t < g_w3a.ntex && g_w3grPx && g_w3grPx[t]) ? t : -1; T->rgba = A->rgba; T->dry = dry ? (t >= 0 && t < g_w3a.ntex && !_stricmp(g_w3a.tex[t].name, "SANDG") ? 2 : 1) : 0; if (dry) { T->tex = -1; T->rgba = T->dry == 2 ? 0xff48a8c8u : 0xff527e9au; }   /* (2: SANDG - dying grass, yellow tufts thick on it: user 2026-12-13 "yellow but with tuff yellow grass please like the grass is dying") */
            if (mix == 2) { T->dry = 5; T->tex = -1; T->rgba = getenv("RR_OLDMARSHTUFT") ? 0xff3a7646u : ((unsigned)i * 2654435761u >> 13) % 3 == 0 ? 0xff3c5c78u : 0xff5a7a68u; mix = 0; }   /* (2026-12-15 at 3520: the swamp trees' sage green, every third patch brown - "more matching colour with the swamp trees and alternate brown tuffs") */   /* (marsh: a dull olive green, W3GrSpots varies it - note 2026-12-15 Peninsula 2724 "the grass tuff colours look
                                                                                         too bright and sti8ck out too much"; was 0xff48a85a) */
            if (mix) { T->dry = 3; T->tex = -1; T->rgba = g_w3texAvg && (g_w3texAvg[t] >> 24) ? g_w3texAvg[t] : 0xff3a5a8au;
                if (t == g_w3a.ground0 + C3_GFOREST) T->rgba = 0xff2e4426u;   /* (under the firs: their dark green) */
                if (getenv("RR_GRASSLOG")) { static int nm; if (++nm % 1000 == 1) LOG("grasslog: forest-floor triangle %d (tex %d)", nm, t); } }   /* (the Sierra's forest floor: its colour, some green - W3GrSpots) */
            F = g_w3c.frame ? &g_w3c.frame[pc < 0 ? 0 : pc >= g_w3c.n ? g_w3c.n - 1 : pc] : NULL;   /* (how far from the road's centre line: tufts thicker near it) */
            T->fx = F ? (float)F->x : 0; T->fz = F ? (float)F->z : 0; T->fc = F ? (float)cos(F->heading) : 0; T->fs = F ? (float)sin(F->heading) : 0;
            {   const RoadSection *rs = &cc->piece[pc < 0 ? 0 : pc >= cc->n ? cc->n - 1 : pc].halfA; T->eL = (float)rs->edgeL; T->eR = (float)rs->edgeR; }   /* (its piece's road edges: the strip beside them, W3Grass) */
            T->fork = pc >= 0 && pc < g_w3c.n && g_w3c.frameB && g_w3c.piece[pc].layout == 2 && (W3EdFork(pc) || !W3OldForkTuft());   /* (every split piece since 2026-12-16 - a
                                                         fork's B side had no tufts, measured from A alone: user note at Napa Valley 697 "on fork b there is no tuffs at all") */   /* (a Course Editor fork: B's road too - W3GrSpots keeps the tufts off both) */
            if (T->fork) { const C3Frame *B = &g_w3c.frameB[pc]; const RoadSection *rb = &g_w3c.piece[pc].halfB; T->bx = (float)B->x; T->bz = (float)B->z; T->bc = (float)cos(B->heading); T->bs = (float)sin(B->heading);
                T->bL = (float)rb->edgeL; T->bR = (float)rb->edgeR; }
            W3GrAdd(arr, nn, capp, T, 0); } }
}
/* the file's grass triangles sorted by road piece, g_w3grStart[k] = the first of piece k (k = 0 .. n): W3Grass looks only at the pieces in view - it had
   walked all of them five times a frame (the City: 85000, ~3 ms of CPU a frame; user, 2026-11-15: "is there something else taking up high cpu?") */
static int *g_w3grStart;
static int W3GrCmp(const void *a, const void *b) { return ((const W3GrTri *)a)->piece - ((const W3GrTri *)b)->piece; }
static void W3GrassIndex(void)
{   int k, i = 0;
    free(g_w3grStart); g_w3grStart = NULL;
    if (!g_w3ngr || !(g_w3grStart = (int *)malloc(sizeof(int) * (g_w3c.n + 2)))) return;
    {   W3GrTri *o = (W3GrTri *)malloc(sizeof(W3GrTri) * g_w3ngr); int *at = (int *)calloc(g_w3c.n + 2, sizeof(int)), N = g_w3c.n, j;   /* (counted into place, their order within a piece kept: qsort took 0.3 s) */
#define W3GRP(p) ((p) < 0 ? 0 : (p) > N ? N : (p))
        if (o && at) { for (j = 0; j < g_w3ngr; j++) at[W3GRP(g_w3gr[j].piece) + 1]++; for (j = 1; j <= N + 1; j++) at[j] += at[j - 1];
            for (j = 0; j < g_w3ngr; j++) o[at[W3GRP(g_w3gr[j].piece)]++] = g_w3gr[j]; free(g_w3gr); g_w3gr = o; }
        else { free(o); qsort(g_w3gr, g_w3ngr, sizeof(W3GrTri), W3GrCmp); }
#undef W3GRP
        free(at); }
    for (k = 0; k <= g_w3c.n + 1; k++) { while (i < g_w3ngr && g_w3gr[i].piece < k) i++; g_w3grStart[k] = i; } }
/* each grass triangle's tufts, worked out once as it comes into reach (user, 2026-11-21: "fix the grass please" - the spots of every grid cell under
   every triangle in reach had been hashed, tested and coloured again every frame, ~9 ms of CPU, 200 -> 70 fps on any grassy course): a tuft's place,
   threshold, density by the road, base size, shape and colour do not change - only what depends on the camera (distance, view, thinning, the
   2-pixel least size) is done per frame.  Per set (0 the file's triangles, 1 the live stretch's), per triangle: its spots (n -1 = not made yet);
   the file's freed once their pieces are out of reach, the live set's when the live stretch is built again, all when a grass setting changes */
#define W3_GRK 5   /* (spots per grid cell: W3GrSide gives at most 4 tufts a cell) */
typedef struct W3GrSp { float x, y, z, th, dens, sz, htf; unsigned rgba; int flip; } W3GrSp;
static W3GrSp **g_grSp[2]; static int *g_grSpN[2], g_grSpCap[2], g_grSpLo = 0, g_grSpHi = 0; static float g_grSpKey = -1;
/* the course's tufts, all worked out once (W3GrBake: at load, and again when a grass setting changes) - by road piece and side, a chunk each (W3GrChunk: its tufts'
   bounding sphere): each frame only the chunks in reach and in view are looked at (user, 2026-12-01: "hardcode the amount of tuffs and their position per tile") */
typedef struct W3GrChunk { float x, y, z, r; int first, n, nA; } W3GrChunk;   /* (nA: of a split piece, the first nA lie nearer road A, the rest nearer B) */
static int g_grBkVer;   /* (+1 each bake: W3GrassGpu's copy on the graphics card) */
static W3GrSp *g_grBk; static W3GrChunk *g_grCk; static int g_grBkN, g_grCkN; static float g_grBkKey = -1e30f; static void W3GrBake(void);   /* (below) */
static void W3GrSpFree(int set, int i) { if (i < g_grSpCap[set] && g_grSpN[set][i] >= 0) { free(g_grSp[set][i]); g_grSp[set][i] = NULL; g_grSpN[set][i] = -1; } }
static void W3GrSpFlush(int set) { int i; for (i = 0; i < g_grSpCap[set]; i++) W3GrSpFree(set, i); if (!set) g_grSpLo = g_grSpHi = 0; }
static int W3GrSpRoom(int set, int n)   /* room for n triangles' entries */
{   W3GrSp **a; int *c, i;
    if (n <= g_grSpCap[set]) return 1;
    if (!(a = (W3GrSp **)realloc(g_grSp[set], sizeof(W3GrSp *) * n))) return 0; g_grSp[set] = a;
    if (!(c = (int *)realloc(g_grSpN[set], sizeof(int) * n))) return 0; g_grSpN[set] = c;
    for (i = g_grSpCap[set]; i < n; i++) { a[i] = NULL; c[i] = -1; }
    g_grSpCap[set] = n; return 1; }
static float W3GrSide(float lat);   /* below */
/* how far (x, z) of piece k lies outside the road's edges (< 0: on it) - the road's bend and its edges' change over the piece followed */
static float W3GrOff(const C3Frame *fr, int k, int h, float x, float z)
{   const C3Frame *A = &fr[k], *B; const RoadSection *a = h ? &g_w3c.piece[k].halfB : &g_w3c.piece[k].halfA, *b = a; float ca = (float)cos(A->heading), sa = (float)sin(A->heading), dx = x - (float)A->x, dz = z - (float)A->z, t = (dx * sa + dz * ca) / W3_L, l0 = dx * ca - dz * sa, l1 = l0, eL, eR;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    if (k + 1 < g_w3c.n && (g_w3c.piece[k].layout == 2) == (g_w3c.piece[k + 1].layout == 2)) { B = &fr[k + 1]; b = h ? &g_w3c.piece[k + 1].halfB : &g_w3c.piece[k + 1].halfA; l1 = (x - (float)B->x) * (float)cos(B->heading) - (z - (float)B->z) * (float)sin(B->heading); }
    l0 += (l1 - l0) * t; eL = a->edgeL + (b->edgeL - a->edgeL) * t; eR = a->edgeR + (b->edgeR - a->edgeR) * t; return l0 < (eL + eR) / 2 ? eL - l0 : l0 - eR; }
static unsigned W3GrKey(const W3GrTri *T)   /* a triangle by its corners and texture (W3GrassLive: the same ground in the live stretch built again) */
{   const unsigned *w = (const unsigned *)T->a; unsigned h = 2166136261u; int i; for (i = 0; i < 9; i++) { h ^= w[i]; h *= 16777619u; } h ^= (unsigned)T->tex; h *= 16777619u; return h; }
static unsigned W3Rgba(float r, float g, float b, float a);   /* below */
static int W3GrSpots(int set, int i, const W3GrTri *T, float lowF, float share, const W3GrSp **out)   /* triangle i's tufts (made now if not yet); returns how many */
{   W3GrSp *sp = NULL; int n = 0, cap = 0, ix, iz, ix0, ix1, iz0, iz1, kk;
    float e1x = T->b[0] - T->a[0], e1z = T->b[2] - T->a[2], e2x = T->c[0] - T->a[0], e2z = T->c[2] - T->a[2], det = e1x * e2z - e2x * e1z, idet, dryF, densMax, latMin;
    *out = NULL;
    if (!W3GrSpRoom(set, i + 1)) return 0;
    if (g_grSpN[set][i] >= 0) { *out = g_grSp[set][i]; return g_grSpN[set][i]; }
    g_grSpN[set][i] = 0;
    if (fabsf(det) < 1e-3f) return 0; idet = 1 / det;
    latMin = W3GrLatMin(T);   /* (its corner nearest the road: the most it holds) */
    dryF = T->dry == 5 ? 2.2f : T->dry == 3 ? 0.55f : T->dry == 2 ? (T->lat < 520 ? 0 : 0.42f) : T->dry ? (T->lat < 1100 || !g_vid.ground ? 0 : 0.15f) : T->tex >= 0 && !_stricmp(g_w3a.tex[T->tex].name, "SANDG") ? 0.5f : 1;   /* (SANDG, dying grass: half the tufts - user 2026-12-13 "should be half of what it is normally") */   /* (dirt: sparse dry scrub, none on the verge; Ground detail off: none) */
    densMax = W3GrSide(latMin) * dryF * lowF * share;
    if (!T->dry && latMin < fmaxf(fabsf(T->eL), fabsf(T->eR)) + g_grStripW && densMax < dryF * g_grStrip * lowF) densMax = dryF * g_grStrip * lowF;   /* (it reaches the strip by the road) */
    if (densMax <= 0) return 0;
    ix0 = (int)floorf(fminf(T->a[0], fminf(T->b[0], T->c[0])) / W3_GRCELL); ix1 = (int)floorf(fmaxf(T->a[0], fmaxf(T->b[0], T->c[0])) / W3_GRCELL);
    iz0 = (int)floorf(fminf(T->a[2], fminf(T->b[2], T->c[2])) / W3_GRCELL); iz1 = (int)floorf(fmaxf(T->a[2], fmaxf(T->b[2], T->c[2])) / W3_GRCELL);
    for (iz = iz0; iz <= iz1; iz++) for (ix = ix0; ix <= ix1; ix++) {
        unsigned hc = (unsigned)ix * 73856093u ^ (unsigned)iz * 19349663u;
        for (kk = 0; kk < W3_GRK; kk++) {
            unsigned h = hc ^ (unsigned)(kk + 1) * 2246822519u, col; float s1, s2, b1, b2, qx, qz, p[3], r, g, b, th, dens, sh;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
            th = kk + ((h >> 22) & 1023) / 1024.0f;   /* (its threshold: drawn while the cell's tufts at its place are above it; rising with kk) */
            if (th >= densMax) break;   /* (this cell's other spots are higher still) */
            s1 = (h & 0x7ff) / 2048.0f; s2 = ((h >> 11) & 0x7ff) / 2048.0f;
            p[0] = (ix + s1) * W3_GRCELL; p[2] = (iz + s2) * W3_GRCELL;
            qx = p[0] - T->a[0]; qz = p[2] - T->a[2]; b1 = (qx * e2z - e2x * qz) * idet; b2 = (e1x * qz - qx * e1z) * idet;
            if (b1 < 0 || b2 < 0 || b1 + b2 > 1) continue;   /* (another triangle's spot) */
            p[1] = T->a[1] + (T->b[1] - T->a[1]) * b1 + (T->c[1] - T->a[1]) * b2;
            if (T->fork) { float m = (20.0f + (h >> 7) % 16) * g_grSize, la = (p[0] - T->fx) * T->fc - (p[2] - T->fz) * T->fs, lb = (p[0] - T->bx) * T->bc - (p[2] - T->bz) * T->bs;   /* (a fork's ground
                                                         between the roads, user 2026-11-23: no tuft reaching over either road - near the fork the wedge is a few units wide) */
                if ((la > T->eL - m && la < T->eR + m) || (lb > T->bL - m && lb < T->bR + m)) continue; }
            {   float ls = (p[0] - T->fx) * T->fc - (p[2] - T->fz) * T->fs, lat = fabsf(ls), de = fminf(fabsf(ls - T->eL), fabsf(ls - T->eR)), eL = T->eL, eR = T->eR;
                if (T->fork && !W3OldForkTuft()) { float lsb = (p[0] - T->bx) * T->bc - (p[2] - T->bz) * T->bs, deb = fminf(fabsf(lsb - T->bL), fabsf(lsb - T->bR));   /* (a fork: from the
                                                         nearer road - from A's alone B's ground, up to 14000 off, had none: user note 2026-12-16 Napa Valley 697 "on fork b there is no
                                                         tuffs at all"; RR_OLDFORKTUFT=1 as before) */
                    if (deb < de) { ls = lsb; lat = fabsf(lsb); de = deb; eL = T->bL; eR = T->bR; } }
                dens = W3GrSide(lat) * dryF * lowF * share;   /* (thinner the further it is from the road) */
                if (!T->dry && de < g_grStripW && lat > fminf(fabsf(eL), fabsf(eR))) {   /* (the strip: thickest at the road's edge, fading out across its width -
                                                                                                  user, "keep the strip width but make it fall off alot earlier so it doesnt look so abrupt") */
                    float sd = dryF * g_grStrip * lowF * (de < 0.1f * g_grStripW ? 1.0f : expf(-(de - 0.1f * g_grStripW) / (0.18f * g_grStripW))); if (sd > dens) dens = sd; } }   /* (the strip just outside the road's edges: thick) */
            if (th >= dens) continue;   /* (never drawn: the per-frame thinning only lowers it) */
            sh = 0.85f + ((h >> 3) % 30) / 100.0f;
            if (T->tex >= 0) {   /* the (blurred: W3GrBlur) ground texel under the tuft, times the ground's shade - one look-up, the same at every distance */
                const RxTex *x = &g_w3a.tex[T->tex]; float uu = T->ua + (T->ub - T->ua) * b1 + (T->uc - T->ua) * b2, vv = T->va + (T->vb - T->va) * b1 + (T->vc - T->va) * b2; int tx, ty;
                uu -= floorf(uu); vv -= floorf(vv); tx = (int)(uu * x->w); ty = (int)(vv * x->h); if (tx >= x->w) tx = x->w - 1; if (ty >= x->h) ty = x->h - 1; if (tx < 0) tx = 0; if (ty < 0) ty = 0;
                col = g_w3grPx[T->tex][ty * x->w + tx]; if (!(col >> 24)) col = 0xff468c3cu;   /* (a see-through patch: a plain green) */
                if (g_c3Verge && (T->tex == g_c3Verge - 1 || T->tex == g_c3Verge) && (int)((col >> 8) & 255) < (int)(col & 255) && (h >> 9) % 100 < 96) continue;   /* (the roadside's dirt and gravel: hardly a tuft) */
                if (g_c3Verge && (T->tex == g_c3Verge - 1 || T->tex == g_c3Verge)) col = (h >> 6) % 100 < 28 ? 0xff5c9ab4u : 0xff3a7a62u;   /* (green, straw among it) */
                r = (col & 255) / 255.0f * (T->rgba & 255) / 255.0f; g = ((col >> 8) & 255) / 255.0f * ((T->rgba >> 8) & 255) / 255.0f; b = ((col >> 16) & 255) / 255.0f * ((T->rgba >> 16) & 255) / 255.0f; }
            else { r = (T->rgba & 255) / 255.0f; g = ((T->rgba >> 8) & 255) / 255.0f; b = ((T->rgba >> 16) & 255) / 255.0f; }
            if (T->dry == 3) {   /* (the Sierra's forest floor: its own rust colour a little brighter, two in five a green one) */
                if ((h >> 5) % 100 < 40) { float gv = ((h >> 12) % 40) / 100.0f;
                    if (getenv("RR_OLDDUFFGREEN")) { r = 0.22f + gv * 0.25f; g = 0.40f + gv * 0.35f; b = 0.14f + gv * 0.15f; }
                    else { r = 0.12f + gv * 0.10f; g = 0.22f + gv * 0.14f; b = 0.16f + gv * 0.10f; } }   /* (the firs' dark green tops - user note 2026-12-15 at 212) */
                else if (getenv("RR_OLDDUFFRUST")) { r = fminf(1, r * 1.25f); g = fminf(1, g * 1.12f); b = fminf(1, b * 1.0f); }
                else { r *= 0.62f; g *= 0.60f; b *= 0.62f; } }   /* (the rust ones darker than the ground, not brighter - user 2026-12-15 "darken the orange tuffs please they look abit off") */
            if (T->dry == 5) { float v = 0.78f + ((h >> 13) % 40) / 100.0f; r *= v; g *= v * (0.95f + ((h >> 17) % 10) / 100.0f); b *= v; }   /* (marsh tufts: lighter and darker greens) */
            if (W3SierraTufts() && W3SnowPiece(T->piece) && (h >> 9) % 100 < 70) {   /* (the snowy pieces: frosted tufts - user note 2026-12-15 at 4026) */
                float f = 0.45f + ((h >> 14) % 30) / 100.0f; r += (0.90f - r) * f; g += (0.93f - g) * f; b += (0.97f - b) * f; }
            if (n == cap) { W3GrSp *ns = (W3GrSp *)realloc(sp, sizeof(W3GrSp) * (cap = cap ? cap * 2 : 16)); if (!ns) { cap = n; continue; } sp = ns; }
            {   W3GrSp *o = &sp[n++]; o->x = p[0]; o->y = p[1]; o->z = p[2]; o->th = th; o->dens = dens;
                o->sz = (20.0f + (h >> 7) % 16) * g_grSize; o->htf = 0.55f + ((h >> 11) % 30) / 100.0f; o->flip = h & 1;
                if (g_w3c.frame && T->piece >= 0 && T->piece < g_w3c.n) { float rm = W3GrOff(g_w3c.frame, T->piece, 0, p[0], p[2]) - 14; if (T->fork) rm = fminf(rm, W3GrOff(g_w3c.frameB, T->piece, 1, p[0], p[2]) - 14);
                    if (rm < 26) { n--; continue; } if (o->sz > rm) o->sz = rm; }   /* (never over the road: smaller beside it - user 2026-12-28 "make sure no tuffs are over the road please") */
                if (T->dry == 5) { o->sz *= 0.75f; o->htf *= 1.6f; }   /* (marsh: slim reedy clumps) */
                if (W3SierraTufts() && !T->dry && T->tex >= 0 && C3_TexMowed(&g_w3a, T->tex) && !getenv("RR_OLDLAWNTUFT")) { o->sz *= 0.72f; o->htf *= 0.62f; }   /* (the Sierra's lawns: lower,
                                                                                     slimmer tufts - user note 2026-12-15 at 543 "way too big ... slightly slimmer") */
                o->rgba = W3Rgba(r * 1.12f * sh, g * 1.12f * sh, b * 1.12f * sh, 237.0f / 255.0f); } } }   /* (the blade picture's mid grey brought back to the ground's brightness; vertex alpha 237: render3d.h - drawn behind the rails in front of them) */
    g_grSp[set][i] = sp; g_grSpN[set][i] = n; *out = sp; return n; }
static void W3GrassInit(void)
{   int i, cap = 0;
    free(g_w3gr); g_w3gr = NULL; g_w3ngr = 0; g_w3ngrL = 0;
    for (i = 0; i < g_w3grNpx; i++) free(g_w3grPx[i]); free(g_w3grPx); g_w3grPx = NULL; g_w3grNpx = 0; free(g_w3texGreen); g_w3texGreen = NULL;
    g_w3nso = 0; free(g_w3soStart); g_w3soStart = NULL; free(g_w3texAvg); g_w3texAvg = NULL;
    if (getenv("RR_W3NOGRASS")) return;
    if (g_w3a.ntex > 0 && (g_w3texGreen = (unsigned char *)calloc(g_w3a.ntex, 1)) != NULL) { memset(g_w3texGreen, 2, g_w3a.ntex); if ((g_w3grPx = (unsigned **)calloc(g_w3a.ntex, sizeof(unsigned *))) != NULL) g_w3grNpx = g_w3a.ntex; }
    if (g_w3a.ntex > 0) g_w3texAvg = (unsigned *)calloc(g_w3a.ntex, sizeof(unsigned));
    W3GrSpFlush(0); W3GrSpFlush(1);   /* (the tufts worked out: another course's) */
    W3GrassCollect(&g_w3c, &g_w3gr, &g_w3ngr, &cap);
    W3GrassIndex();   /* (by road piece: each frame only the pieces in view are looked at) */
    W3SoilIndex();
    LOG("world3d: grass on %d ground triangles, sand / earth on %d", g_w3ngr, g_w3nso);
    W3GrBake(); }   /* (this course's tufts, all of them now - while loading) */
static void W3GrassLive(void)   /* the live stretch was built again (W3Live): nothing for the grass now - its tufts are the course's, baked (W3GrBake; the live stretch's
                                   ground gives the same tufts at the same heights - its triangles had been collected again every step, ~75000, 2.5 ms, and their far tufts
                                   worked out a few a frame after: the far grass came in late, 2026-12-01) */
{   }
/* this frame's tufts (returns the vertices written): on a fixed world grid (W3_GRCELL cells, W3_GRK spots each, hashed places and thresholds; the
   triangles only say which spots are on grass and how high the ground is there - the same tufts whichever triangles cover it).  A cell holds W3GrSide
   tufts by the road (thick on its sides, falling off steeply further out - user, "only on the sides of the roads"), dirt 0.15 of that and none on the
   verge, Grass Low 40 %, all times the share drawn - the same at every distance, adapted to the cap; a spot is drawn while that is above its threshold,
   full size (no growing in: user, "the grow effect is very distracting"), fewer towards the reach's end; one size near and far.  Triangles in bands
   of distance, nearest first (0, 600, 1300, 2400, 4000, the rest), so the cap never cuts the tufts at the camera's feet; the live stretch's triangles
   stand in for the file's there.  Only what the camera can see: a triangle wholly outside the view is skipped, and so is a tuft outside it (W3InView)
   - neither counts towards the cap (user, 2026-11-15: "exclude tuffs that the player cant see") */
/* (the strip along the road's edges on green ground - user, "a thin strip of tuff along sides of the road": g_grStrip tufts a cell, 3 then "3 times less
   dense"; g_grStripW wide outside each edge, 300 then "by double"; g_grShare: the part of the spots drawn elsewhere, where the cap had settled it) */
static float W3GrSide(float lat)   /* how thick the grass is by its distance from the road's centre line: on the sides of the road, falling off steeply further out
                                      - none past ~4000 (user, 2026-11-15: "only on the sides of the roads ... drop them off the further horizontally they are") */
{   float fa = g_grFall > 1 ? g_grFall : 1, f;
    if (lat - g_grFull > 4.893f * fa) return 0;   /* (4 e^-x < 0.03 past x = ln(133.3) = 4.8929: no expf for the far ground) */
    f = lat < g_grFull ? 4.0f : 4.0f * expf(-(lat - g_grFull) / fa); return f < 0.03f ? 0 : f; }   /* (g_grFull, g_grFall: 1400, 550) */
static int W3OldForkTuft(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDFORKTUFT") != NULL; return old; }   /* (test switch RR_OLDFORKTUFT=1: a split piece's tufts from A alone) */
static float W3GrDensMax(W3GrTri *T, float lowF, float share)   /* the most tufts a cell of triangle T holds (its corner nearest the road) - kept in it until a
                                                                   grass setting changes (g_grSpKey): ground that holds none skipped at once, in view or not (2026-12-01) */
{   float latMin, dryF, dm;
    if (T->dkey == g_grSpKey) return T->dmax;
    latMin = W3GrLatMin(T);
    dryF = T->dry == 5 ? 2.2f : T->dry == 3 ? 0.55f : T->dry == 2 ? (T->lat < 520 ? 0 : 0.42f) : T->dry ? (T->lat < 1100 || !g_vid.ground ? 0 : 0.15f) : T->tex >= 0 && !_stricmp(g_w3a.tex[T->tex].name, "SANDG") ? 0.5f : 1;   /* (2: dying grass, SANDG) */   /* (dirt: sparse dry scrub, none on the verge; Ground detail off: none) */
    dm = W3GrSide(latMin) * dryF * lowF * share;
    if (!T->dry && latMin < fmaxf(fabsf(T->eL), fabsf(T->eR)) + g_grStripW && dm < dryF * g_grStrip * lowF) dm = dryF * g_grStrip * lowF;   /* (it reaches the strip by the road) */
    T->dmax = dm; T->dkey = g_grSpKey; return dm; }
static float W3GrKeyNow(void)   /* the grass settings in one number: a change makes the tufts again (W3GrBake) */
{   return W3GrLevel() * 1.7f + g_grShare * 3.1f + g_grStrip * 7.3f + g_grStripW * 0.0011f + g_grSize * 13.1f + g_grFull * 0.0017f + g_grFall * 0.0019f + (float)g_vid.ground * 17.3f; }
/* the tufts of W3_GRJOB triangles (a core's bit of W3GrBake: each triangle's own, looked up by W3GrBake after) */
#define W3_GRJOB 4096
static void W3GrBakeOne(int j, void *ctx)
{   const float *q = (const float *)ctx; int i, e = (j + 1) * W3_GRJOB; const W3GrSp *S; if (e > g_w3ngr) e = g_w3ngr;
    for (i = j * W3_GRJOB; i < e; i++) if (W3GrDensMax(&g_w3gr[i], q[0], q[1]) > 0) W3GrSpots(0, i, &g_w3gr[i], q[0], q[1], &S); }
static void W3GrBake(void)   /* every tuft of the course worked out (W3GrSpots, triangle by triangle) and kept by road piece and side: g_grCk[2k + side] */
{   float lowF = W3GrLevel(), share = g_grShare; int i, k, nt = 0, cap = 0, *cid = NULL; W3GrSp *tmp = NULL; LARGE_INTEGER t0, t1, f;
    QueryPerformanceCounter(&t0);
    W3GrSpFlush(0); W3GrSpFlush(1); g_grSpKey = W3GrKeyNow(); g_grBkKey = g_grSpKey;
    free(g_grBk); g_grBk = NULL; g_grBkN = 0; free(g_grCk); g_grCk = NULL; g_grCkN = 0;
    g_grBkVer++;
    if (!g_w3ngr || g_w3c.n <= 0 || lowF <= 0) return;
    if (W3GrSpRoom(0, g_w3ngr)) { float q[2]; const W3GrSp *S; q[0] = lowF; q[1] = share; (void)W3OldForkTuft(); (void)W3SierraTufts();   /* (their switches read here once) */
        if (W3GrDensMax(&g_w3gr[0], lowF, share) > 0) W3GrSpots(0, 0, &g_w3gr[0], lowF, share, &S);
        C3_ParFor(W3GrBakeOne, (g_w3ngr + W3_GRJOB - 1) / W3_GRJOB, q); }
    for (i = 0; i < g_w3ngr; i++) { W3GrTri *T = &g_w3gr[i]; const W3GrSp *S; int ns, q;
        if (W3GrDensMax(T, lowF, share) <= 0) continue;
        ns = W3GrSpots(0, i, T, lowF, share, &S);
        if (nt + ns > cap) { int nc = (nt + ns) * 2 + 4096; W3GrSp *x = (W3GrSp *)realloc(tmp, sizeof(W3GrSp) * nc); int *y = (int *)realloc(cid, sizeof(int) * nc);
            if (x) tmp = x; if (y) cid = y; if (!x || !y) { W3GrSpFree(0, i); break; } cap = nc; }
        for (q = 0; q < ns; q++) { W3GrSp P = S[q]; int pc = T->piece < 0 ? 0 : T->piece >= g_w3c.n ? g_w3c.n - 1 : T->piece;
            if (T->dry && T->dry != 3 && T->dry != 5) P.flip |= 2;   /* (dry scrub: drawn lower, W3Grass; the Sierra floor's mix full size) */
            tmp[nt] = P; cid[nt] = 2 * pc + ((P.x - T->fx) * T->fc - (P.z - T->fz) * T->fs > 0); nt++; }
        W3GrSpFree(0, i); }
    g_grCkN = 2 * g_w3c.n;
    if (nt && (g_grCk = (W3GrChunk *)calloc(g_grCkN + 1, sizeof(W3GrChunk))) != NULL && (g_grBk = (W3GrSp *)malloc(sizeof(W3GrSp) * nt)) != NULL) {
        for (i = 0; i < nt; i++) g_grCk[cid[i]].n++;   /* (by chunk, in the order made within one) */
        for (k = 0, i = 0; k < g_grCkN; k++) { g_grCk[k].first = i; i += g_grCk[k].n; g_grCk[k].n = 0; }
        {   int side, q; for (side = 0; side < 2; side++) { for (i = 0; i < nt; i++) { W3GrChunk *C = &g_grCk[cid[i]]; int nearB = 0; q = cid[i] >> 1;   /* (a split piece's tufts: road A's first, then B's) */
                if (g_w3c.frameB && q < g_w3c.n && g_w3c.piece[q].layout == 2) { const C3Frame *Fa = &g_w3c.frame[q], *Fb = &g_w3c.frameB[q];
                    double la = fabs((tmp[i].x - Fa->x) * cos(Fa->heading) - (tmp[i].z - Fa->z) * sin(Fa->heading)), lb = fabs((tmp[i].x - Fb->x) * cos(Fb->heading) - (tmp[i].z - Fb->z) * sin(Fb->heading)); nearB = !(la < lb); }
                if (nearB == side) g_grBk[C->first + C->n++] = tmp[i]; }
              if (!side) for (k = 0; k < g_grCkN; k++) g_grCk[k].nA = g_grCk[k].n; } }
        g_grBkN = nt;
        for (k = 0; k < g_grCkN; k++) { W3GrChunk *C = &g_grCk[k]; float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f }, r2 = 0;
            if (!C->n) continue;
            for (i = C->first; i < C->first + C->n; i++) { const W3GrSp *P = &g_grBk[i];
                lo[0] = fminf(lo[0], P->x); lo[1] = fminf(lo[1], P->y); lo[2] = fminf(lo[2], P->z); hi[0] = fmaxf(hi[0], P->x); hi[1] = fmaxf(hi[1], P->y); hi[2] = fmaxf(hi[2], P->z); }
            C->x = (lo[0] + hi[0]) / 2; C->y = (lo[1] + hi[1]) / 2; C->z = (lo[2] + hi[2]) / 2;
            for (i = C->first; i < C->first + C->n; i++) { const W3GrSp *P = &g_grBk[i]; float dx = P->x - C->x, dy = P->y - C->y, dz = P->z - C->z; r2 = fmaxf(r2, dx * dx + dy * dy + dz * dz); }
            C->r = sqrtf(r2); } }
    else { free(g_grCk); g_grCk = NULL; g_grCkN = 0; }
    free(tmp); free(cid);
    QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&f);
    LOG("world3d: grass baked - %d tufts on %d ground triangles, %.0f ms", g_grBkN, g_w3ngr, (t1.QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart); }
static int W3Grass(R3Vert *o, int cap, const float *eye)
#define W3_GRNB 9   /* (distance bands, nearest first: what the cap leaves out is always the furthest) */
{   static const int o6[6] = { 0, 3, 1, 1, 3, 2 }; const float share = g_grShare; static float rThin = 1e9f;
    /* rThin: past it the tufts thin out as rThin / distance - only while the cap is reached (user, 2026-11-15: "it should reduce the tuffs from a
       distance if it goes beyond the cap"): it comes in a little each frame that fills the cap and goes out again once well under it (a dead band
       between, so nothing shifts while the count is comfortable); never nearer than 3000 */ int i, n = 0, tufts = 0, pass, nCull = 0; float maxD = 0, lowF = W3GrLevel();   /* (lowF: True 3D detail > Grass density - High 1, Medium, Low less) */
    /* share: the part of the grid's spots drawn - fixed (g_grShare), the same near and far and from frame to frame: a spot is drawn or not by where it
       is alone, so nothing fills in as the camera nears it (user, "disable that dense step") and nothing fades in or out as the view changes - it had
       been adapted to the cap every frame, and as the roadside in view changed with bends and hills the whole view thinned and thickened (user,
       2026-11-15: "why are they changing as im driving").  The cap (grMax) is a safety net only: the bands nearest first, the furthest cut */
    float D = (float)(W3FxDist() * g_grReach * (0.5f + 0.5f * lowF)); static const float band[W3_GRNB + 1] = { -1e9f, 600, 1300, 2400, 4000, 7000, 12000, 20000, 35000, 1e9f };   /* (filled nearest first: the cap never starves the ground at the camera's feet) */
    int grMax = (int)(g_grCap * lowF); if (grMax > W3_GRMAX) grMax = W3_GRMAX; if (!g_vid.grass) return 0;   /* (True 3D detail > Grass: off) */
    int bandN[W3_GRNB], nCand = 0, nTri = 0; memset(bandN, 0, sizeof bandN);
    static int gp = -1; LARGE_INTEGER gq0 = { 0 }, gq1 = { 0 }; int gpNc = 0; if (gp < 0) gp = getenv("RR_GRPROF") != NULL;
    if (W3GrKeyNow() != g_grBkKey) W3GrBake();   /* (a grass setting changed: the tufts worked out again - the F10 panel, the options) */
    if (gp) QueryPerformanceCounter(&gq0);
    {   /* the chunks (a road piece's side) in reach and in view, once a frame, put in their distance band (where their nearest part is), nearest band first: so
           the cap leaves out the furthest */
        static int *cIdx, *cBand, *cOrd, cCap; int nc = 0, cnt[W3_GRNB + 1], k, b, c0, c1;
        {   int kc = (g_w3cam.viewPos - g_w3Piece0) >> 8, lo = kc - 8, hi = kc + (int)(D / W3_L) + 4;   /* (the pieces in reach only) */
            if (lo < 0) lo = 0; if (hi > g_w3c.n) hi = g_w3c.n; if (hi < lo) hi = lo; c0 = 2 * lo; c1 = 2 * hi; if (c1 > g_grCkN) c1 = g_grCkN; if (c0 > c1) c0 = c1; }
        if (cCap < c1 - c0) { int nn = (c1 - c0) * 2 + 64; int *x1 = (int *)realloc(cIdx, sizeof(int) * nn), *x2, *x3; if (x1) cIdx = x1; x2 = (int *)realloc(cBand, sizeof(int) * nn); if (x2) cBand = x2; x3 = (int *)realloc(cOrd, sizeof(int) * nn); if (x3) cOrd = x3; if (!x1 || !x2 || !x3) return 0; cCap = nn; }
        for (k = c0; k < c1; k++) { const W3GrChunk *C = &g_grCk[k]; float cx, cz, d2, dc;
            if (!C->n) continue;
            cx = C->x - eye[0]; cz = C->z - eye[2]; d2 = cx * cx + cz * cz;
            if (d2 > (D + C->r) * (D + C->r)) continue;
            if (!W3InView(C->x, C->y + 40, C->z, C->r + 110)) continue;   /* (wholly out of view: its tufts' bounding sphere, + a tuft's size) */
            dc = sqrtf(d2) - C->r;
            for (b = 0; b < W3_GRNB - 1 && dc >= band[b + 1]; b++) ;
            cIdx[nc] = k; cBand[nc] = b; nc++; }
        memset(cnt, 0, sizeof cnt); for (k = 0; k < nc; k++) cnt[cBand[k] + 1]++;
        for (b = 0; b < W3_GRNB; b++) cnt[b + 1] += cnt[b];
        for (k = 0; k < nc; k++) cOrd[cnt[cBand[k]]++] = k;   /* (nearest band first, in the order found within a band) */
        if (gp) { QueryPerformanceCounter(&gq1); gpNc = nc; }
    for (k = 0; k < nc && tufts < grMax && n + 6 <= cap; k++) { int t0 = tufts, ci = cOrd[k]; const W3GrChunk *C = &g_grCk[cIdx[ci]]; pass = cBand[ci];
        nTri++;
        {   /* the tufts: spots on a fixed world grid - W3_GRCELL square cells, W3_GRK spots each at hashed places with hashed thresholds - those on green
               ground, at its height there (W3GrSpots, all worked out at load: W3GrBake) */
            const W3GrSp *S = g_grBk + C->first; int ns = C->n, q, pc = cIdx[ci] >> 1, hid = -1; double ax = 0, az = 0, ac = 0, as = 0, bx = 0, bz = 0, bc = 0, bs = 0;
            if (g_w3l.piece && g_w3c.frameB && pc < g_w3l.n && pc < g_w3c.n && g_w3c.piece[pc].layout == 2) {   /* (a split piece whose one road the live stretch leaves out
                (course3d.h C3_HideHalf: far from the other, the camera on the other): that road's ground is not drawn, so neither are its tufts - they are baked from the
                whole course, both roads (W3GrBake), and stood in the air over the backdrop where A's ground was left out on fork 2's B, Pacific Highway 2972 / 2978 -
                user notes 2026-12-11 / 12).  A tuft is that road's when it lies nearer its centre line than the other's */
                if (C3_HideHalf(&g_w3l, pc, 0)) hid = 0; else if (C3_HideHalf(&g_w3l, pc, 1) && !(g_w3c.bdead && g_w3c.bdead[pc])) hid = 1;
                if (hid >= 0) { const C3Frame *Fa = &g_w3c.frame[pc], *Fb = &g_w3c.frameB[pc]; ax = Fa->x; az = Fa->z; ac = cos(Fa->heading); as = sin(Fa->heading); bx = Fb->x; bz = Fb->z; bc = cos(Fb->heading); bs = sin(Fb->heading); } }
            for (q = 0; q < ns && tufts < grMax && n + 6 <= cap; q++) { const W3GrSp *P = &S[q]; float d, dens, sz, ht; int j;
                d = sqrtf((P->x - eye[0]) * (P->x - eye[0]) + (P->z - eye[2]) * (P->z - eye[2]));
                if (d > D) continue;
                if (hid >= 0) { double la = fabs((P->x - ax) * ac - (P->z - az) * as), lb = fabs((P->x - bx) * bc - (P->z - bz) * bs); if ((la < lb) == (hid == 0)) continue; }
                nCand++;
                if (!W3InView(P->x, P->y + 40, P->z, 110)) { nCull++; continue; }   /* (a tuft is up to ~105 wide, ~90 high) */
                dens = P->dens;
                if (d > rThin) dens *= rThin / d;   /* (over the cap: the far ones thinner) */
                if (d > D * 0.7f) dens *= (D - d) / (D * 0.3f);   /* (towards the reach's end fewer and fewer - the density drops off, the tufts keep their size) */
                if (P->th >= dens) continue;
                /* (every tuft full size: no growing in or out - user, 2026-11-15: "the grow effect is very distracting ... the density should drop off only") */
                sz = P->sz; if (sz < d / g_w3fpxT * g_grMinPx) sz = d / g_w3fpxT * g_grMinPx;   /* (one size at every distance - user, "just make them stay size" - but never under ~2 pixels across: a smaller cut-out flickers in and out of the pixels) */
                ht = sz * P->htf;
                {   static int old = -1; float g; if (old < 0) old = getenv("RR_OLDTUFTPOP") != NULL;   /* a tuft coming in where the density drops off (the reach's last 30 %, past rThin) grows up out of the
                                                                     ground to its full size as the density there climbs past its own threshold - over the next 30 % of its base density - instead of popping in
                                                                     whole (user 2026-12-17 "can you fade the tuffs in instead of pop them in ... or grow them up to full size"; each tuft on its own, the near ones
                                                                     full size always - not the old all-at-once grow; RR_OLDTUFTPOP=1 as before) */
                    if (!old && dens < P->dens && (g = (dens - P->th) / (0.3f * P->dens)) < 1.0f) { g = g * g * (3 - 2 * g); ht *= g; sz *= 0.5f + 0.5f * g; } }
                if (sz < 0.5f) continue;
                if (P->flip & 2) { sz *= 0.65f; ht *= 0.8f; }   /* (dry scrub on the dirt: low, sparse) */
                for (j = 0; j < 6; j++) { int c4 = o6[j]; R3Vert *v = &o[n++];
                    v->x = P->x; v->y = P->y - 1; v->z = P->z; v->rgba = P->rgba; v->tex = 0;
                    v->ox = (c4 == 0 || c4 == 3) ? -sz : sz; v->oy = c4 < 2 ? 0.01f : ht;
                    v->u = (c4 == 0 || c4 == 3) ? ((P->flip & 1) ? 1.0f : 0.0f) : ((P->flip & 1) ? 0.0f : 1.0f); v->v = c4 < 2 ? 1.0f : 0.0f; }
                if (d > maxD) maxD = d;
                tufts++; } } bandN[pass] += tufts - t0; } }
    {   static int nfd, fd = -2; if (fd == -2) fd = getenv("RR_GRDUMP") ? atoi(getenv("RR_GRDUMP")) : -1;   /* (test switch RR_GRDUMP=<frame>: that frame's tufts to grdump.txt) */
        if (fd >= 0 && ++nfd == fd) { FILE *df = fopen(getenv("RR_GRDUMPF") ? getenv("RR_GRDUMPF") : "grdump.txt", "w"); int v; if (df) { fprintf(df, "eye %.1f %.1f %.1f\n", eye[0], eye[1], eye[2]); for (v = 0; v < n; v += 6) fprintf(df, "%.1f %.1f %.1f\n", o[v].x, o[v].y, o[v].z); fclose(df); } } }
    if (tufts >= grMax) { rThin = (rThin > D ? D : rThin) * 0.95f; if (rThin < 3000) rThin = 3000; }
    else if (tufts < grMax * 0.8f && rThin < 1e9f) { rThin *= 1.03f; if (rThin > D * 1.5f) rThin = 1e9f; }
    if (gp) {   /* (test switch RR_GRPROF=1: the parts' mean ms over 300 frames) */
        static double aC, aE, mx; static int nf2, aNc, aT, aCand; LARGE_INTEGER g2, f; double ms; QueryPerformanceCounter(&g2); QueryPerformanceFrequency(&f);
        aC += (gq1.QuadPart - gq0.QuadPart) * 1000.0 / f.QuadPart; aE += (g2.QuadPart - gq1.QuadPart) * 1000.0 / f.QuadPart;
        aNc += gpNc; aT += tufts; aCand += nCand; ms = (g2.QuadPart - gq0.QuadPart) * 1000.0 / f.QuadPart; if (ms > mx) mx = ms;
        if (++nf2 == 300) { LOG("grprof: chunks %.3f emit %.3f ms (slowest frame %.3f); %d chunks in view, %d tried, %d tufts", aC / 300, aE / 300, mx, aNc / 300, aCand / 300, aT / 300);
            aC = aE = mx = 0; nf2 = aNc = aT = aCand = 0; } }
    if (getenv("RR_W3LOGGR")) { static int nf; if (++nf % 200 == 0) LOG("w3grass frame: %d tufts (%d chunks in view, %d tried, %d out of view), furthest %.0f of %.0f, share drawn %.3f; bands %d %d %d %d %d", tufts, nTri, nCand, nCull, maxD, D, share, bandN[0], bandN[1], bandN[2], bandN[3], bandN[4]); }
    return n; }
/* the tufts drawn by the GPU (render3d.h vsgrass; user 2026-12-25 "I want to do more tuffs drawing distance to remove the popin on both steam deck and pc"): all the course's are on the card, each
   frame only the runs of chunks in reach and in view are named - no limit on their number, next to no work here.  They reach to where a tuft is a pixel or so high (by the picture's own
   pixels: ~44000 at 1440p, ~16000 on a Steam Deck; it was 23000 and 1900, by the effects distance), and come in from there over more than half of the way.  g_grReach (F10) = times that.
   0 = not possible: W3Grass's (test switch RR_OLDTUFTS=1: that one, its old reach) */
#define W3_GRRUNS 1024
static float W3GrReach(void) { float d = 45.0f * g_w3fpxT / 1.3f, m = (float)(W3Far() * 0.9); if (d < 12000) d = 12000; d *= g_grReach / 0.42f; return d > m ? m : d; }
static int W3GrassGpu(R3Frame *f, const float *eye)
{   static int old = -1, ver = -1, gp = -1, run[W3_GRRUNS][2]; int nr = 0, k, lo, hi, kc, nT = 0; float D; LARGE_INTEGER q0, q1, fr;
    if (old < 0) { old = getenv("RR_OLDTUFTS") != NULL; gp = getenv("RR_GRPROF") != NULL; }
    if (old || !g_w3r.psGrass || !g_w3r.ilGrass || !g_w3r.cbGrass) return 0;
    if (!g_vid.grass) return 1;
    QueryPerformanceCounter(&q0);
    if (W3GrKeyNow() != g_grBkKey) W3GrBake();
    if (ver != g_grBkVer) { R3Tuft *t = g_grBkN ? (R3Tuft *)malloc(sizeof(R3Tuft) * g_grBkN) : NULL; if (g_grBkN && !t) return 0;
        for (k = 0; k < g_grBkN; k++) { const W3GrSp *P = &g_grBk[k]; R3Tuft *o = &t[k]; int dry = P->flip & 2;   /* (dry scrub on the dirt: low, slim) */
            o->x = P->x; o->y = P->y; o->z = P->z; o->rgba = P->rgba; o->th = P->th; o->dens = P->dens; o->sz = P->sz * (dry ? 0.65f : 1) * (P->flip & 1 ? -1 : 1); o->htf = P->htf * (dry ? 0.8f / 0.65f : 1); }
        k = R3_SetGrass(&g_w3r, t, g_grBkN); free(t); ver = g_grBkVer; if (g_grBkN && !k) { LOG("world3d: the tufts are not on the graphics card"); return 0; } }
    if (!g_grBkN || !g_w3r.vbGrass) return g_grBkN ? 0 : 1;
    D = W3GrReach(); kc = (g_w3cam.viewPos - g_w3Piece0) >> 8; lo = kc - 8; hi = kc + (int)(D / W3_L) + 4; if (lo < 0) lo = 0; if (hi > g_w3c.n) hi = g_w3c.n;
    for (k = 2 * lo; k < 2 * hi && k < g_grCkN; k++) { const W3GrChunk *C = &g_grCk[k]; float cx, cz; int a, n, pc = k >> 1;
        if (!C->n) continue;
        cx = C->x - eye[0]; cz = C->z - eye[2]; if (cx * cx + cz * cz > (D + C->r) * (D + C->r)) continue;
        if (!W3InView(C->x, C->y + 40, C->z, C->r + 110)) continue;
        a = C->first; n = C->n;
        if (g_w3l.piece && g_w3c.frameB && pc < g_w3l.n && pc < g_w3c.n && g_w3c.piece[pc].layout == 2) {   /* (the road the live stretch leaves out: not its tufts either - W3Grass) */
            if (C3_HideHalf(&g_w3l, pc, 0)) { a += C->nA; n -= C->nA; } else if (C3_HideHalf(&g_w3l, pc, 1) && !(g_w3c.bdead && g_w3c.bdead[pc])) n = C->nA; }
        if (n <= 0) continue;
        nT += n;
        if (nr && run[nr - 1][0] + run[nr - 1][1] == a) run[nr - 1][1] += n;
        else if (nr < W3_GRRUNS) { run[nr][0] = a; run[nr][1] = n; nr++; } }
    f->grass = run; f->nGrass = nr; f->grassTex = W3GrassTex(); f->grassP[0] = D; f->grassP[1] = D * 0.42f; f->grassP[2] = g_grMinPx / g_w3fpxT; f->grassP[3] = 0;
    QueryPerformanceCounter(&q1); QueryPerformanceFrequency(&fr); g_grLast = nT; g_grLastMs = (float)((q1.QuadPart - q0.QuadPart) * 1000.0 / fr.QuadPart);
    if (gp) { static double a, mx; static int n, t, rs; a += g_grLastMs; if (g_grLastMs > mx) mx = g_grLastMs; t += nT; rs += nr;
        if (++n == 300) { LOG("grprof: gpu tufts %.3f ms (slowest %.3f), %d tufts in %d runs, reach %.0f, %.0f px", a / 300, mx, t / 300, rs / 300, D, g_w3fpxT); a = mx = 0; n = t = rs = 0; } }
    return 1; }
static unsigned W3Rgba(float r, float g, float b, float a)
{   int R = (int)(r * 255), G = (int)(g * 255), B = (int)(b * 255), A = (int)(a * 255);
    if (R > 255) R = 255; if (G > 255) G = 255; if (B > 255) B = 255; if (A > 255) A = 255; if (R < 0) R = 0; if (G < 0) G = 0; if (B < 0) B = 0; if (A < 0) A = 0;
    return (unsigned)R | ((unsigned)G << 8) | ((unsigned)B << 16) | ((unsigned)A << 24); }
static R3Vert *W3Halo(R3Vert *o, const W3Lamp *L, float dx, float hs, unsigned rgba)   /* a halo billboard round the lamp's lens (dx: along the camera's right) */
{   static const int o6[6] = { 0, 3, 1, 1, 3, 2 }; int j;
    for (j = 0; j < 6; j++) { int q = o6[j];
        o->x = L->x; o->y = L->y; o->z = L->z; o->rgba = rgba; o->tex = 0;
        o->ox = L->gox + dx + ((q == 0 || q == 3) ? -hs : hs); o->oy = L->goy + (q < 2 ? -hs : hs);
        if (o->ox == 0 && o->oy == 0) o->ox = 0.01f;
        o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 1.0f : 0.0f; o++; }
    return o; }
static R3Vert g_fkV[12 * 24]; static int g_fkN;   /* the wide amber glow of the fork signs' lamps: laid over the picture (batch alpha 5), not added - added light does not show on white snow (user 2026-12-26) */
static R3Vert *W3HaloFar(R3Vert *o, const W3Lamp *L, float hs, unsigned rgba)   /* a halo that carries through the fog (render3d.h psglow / pslens: u + 8) */
{   R3Vert *e = W3Halo(o, L, 0, hs, rgba); for (; o < e; o++) o->u += 8; return e; }
/* the sprites pass (clip-space vertices): the world point at frame pixel (px, py) and view distance d - the shader lights / fogs the sprites per pixel
   from it (render3d.h: R3Vert tex, ox, oy hold it).  wf = the world pass's frame (eye, right) */
static void W3Unproj(const R3Frame *wf, float px, float py, double d, float *o)
{   double F = W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1), a = (px - g_w3cam.centreX) / F * d, b = (g_w3cam.horizonY - py) / F * d;
    o[0] = (float)(wf->eye[0] - wf->right[2] * d + wf->right[0] * a); o[1] = (float)(wf->eye[1] + b); o[2] = (float)(wf->eye[2] + wf->right[0] * d + wf->right[2] * a); }   /* forward = (-right.z, 0, right.x) */
static int g_w3rect = -1, g_w3rectGen = -1;
static int W3RectTex(void)   /* a lamp lens picture: a soft-edged rectangle, bright across its middle (the bikes' tail / brake lights) */
{   if (g_w3rectGen != g_w3texGen) { unsigned px[64 * 32]; int x, y;
        for (y = 0; y < 32; y++) for (x = 0; x < 64; x++) { float dx = fabsf((x + 0.5f) / 32 - 1), dy = fabsf((y + 0.5f) / 16 - 1),
                ex = dx < 0.72f ? 1 : (1 - dx) / 0.28f, ey = dy < 0.55f ? 1 : (1 - dy) / 0.45f, a = ex * ey;
            a = a * a * (3 - 2 * a); px[y * 64 + x] = ((unsigned)(a * 255) << 24) | 0xFFFFFFu; }
        g_w3rect = R3_Texture(&g_w3r, px, 64, 32); g_w3rectGen = g_w3texGen; }
    return g_w3rect; }
static R3Vert *W3ClipRect(R3Vert *o, float cx, float cy, float rx, float ry, int w, int h, double d, unsigned rgba, const R3Frame *wf)   /* a halo rx x ry (half sizes) in the sprites pass */
{   static const int o6[6] = { 0, 1, 2, 0, 2, 3 }; float z = (float)R3_Depth(d, W3_ZN, W3Far()), wp[3]; int j;
    W3Unproj(wf, cx, cy, d, wp);
    for (j = 0; j < 6; j++) { int q = o6[j]; float x = (q == 0 || q == 3) ? cx - rx : cx + rx, y = q < 2 ? cy - ry : cy + ry;
        o->x = x / w * 2.0f - 1.0f; o->y = 1.0f - y / h * 2.0f; o->z = z; o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 0.0f : 1.0f;
        o->rgba = rgba; o->tex = wp[0]; o->ox = wp[1]; o->oy = wp[2]; o++; }
    return o; }
/* the sprite whose tail lamp (riderlamps.inc) a picture has: HD Rider's guard poses 326 / 327 (hdrider.inc HR_GUARD_L / _R) are pose 85 redrawn, its size, the lamp
   in the middle of the tail; the weapon guard and its reaction 336..345 (HR_BLK) pose 176's */
static int W3LampSpr(int spr) { return spr == 326 || spr == 327 ? 85 : spr >= 336 && spr <= 345 ? 176 : spr; }
static int W3LampTex(int spr)   /* a rider sprite's tail lamp as a picture: its lamp pixels (riderlamps.inc) white, in its box + a clear 1-pixel rim (soft edges) */
{   static int tex[RL_SPRITES], gen[RL_SPRITES]; const RlLamp *L;
    spr = W3LampSpr(spr);
    if (spr < 0 || spr >= RL_SPRITES || !(L = &g_rlLamp[spr])->w) return -1;
    if (gen[spr] != g_w3texGen + 1) { unsigned px[18 * 64]; int x, y, w = L->w + 2, h = L->h + 2;
        if (h > 64) return -1;
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int on = x > 0 && y > 0 && x <= L->w && y <= L->h && (g_rlRows[L->row + y - 1] >> (x - 1) & 1);
            px[y * w + x] = on ? 0xFFFFFFFFu : 0x00FFFFFFu; }
        tex[spr] = R3_Texture(&g_w3r, px, w, h); gen[spr] = g_w3texGen + 1; }   /* (+1: 0 = never made) */
    return tex[spr]; }
static void W3BoxBlur(float *p, int w, int h, int r)   /* separable box blur of radius r, in place */
{   float *t=(float*)malloc(sizeof(float)*(w>h?w:h)); int x, y, k; if(!t) return;
    for(y=0;y<h;y++){ for(x=0;x<w;x++){ float s=0; int n=0; for(k=-r;k<=r;k++) if(x+k>=0 && x+k<w){ s+=p[y*w+x+k]; n++; } t[x]=s/(2*r+1); (void)n; } for(x=0;x<w;x++) p[y*w+x]=t[x]; }
    for(x=0;x<w;x++){ for(y=0;y<h;y++){ float s=0; for(k=-r;k<=r;k++) if(y+k>=0 && y+k<h) s+=p[(y+k)*w+x]; t[y]=s/(2*r+1); } for(y=0;y<h;y++) p[y*w+x]=t[y]; }
    free(t); }
static void W3TexDump(const char *what, int spr, const unsigned *px, int w, int h)   /* (RR_W3LENSDUMP: a lens picture once, as <dir>\lenstex_<sprite>_<what>.bmp, on black) */
{   const char *dir = getenv("RR_W3LENSDUMP"); char fn[MAX_PATH]; FILE *o; BITMAPFILEHEADER bh; BITMAPINFOHEADER ih; int i;
    if (!dir) return; _snprintf(fn, sizeof fn, "%s\\lenstex_%03d_%s.bmp", dir, spr, what); fn[sizeof fn - 1] = 0;
    if ((o = fopen(fn, "wb")) == NULL) return;
    memset(&bh, 0, sizeof bh); memset(&ih, 0, sizeof ih); bh.bfType = 0x4d42; bh.bfOffBits = sizeof bh + sizeof ih; bh.bfSize = bh.bfOffBits + w * h * 4;
    ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = -h; ih.biPlanes = 1; ih.biBitCount = 32; fwrite(&bh, sizeof bh, 1, o); fwrite(&ih, sizeof ih, 1, o);
    for (i = 0; i < w * h; i++) { unsigned c = px[i], al = c >> 24, r = (c & 255) * al / 255, g = (c >> 8 & 255) * al / 255, bl = (c >> 16 & 255) * al / 255, q = (bl) | (g << 8) | (r << 16); fwrite(&q, 4, 1, o); }   /* (as added over black) */
    fclose(o); }
static int W3LampTex3D(int spr, int *core)   /* the lamp as a lens (8x its pixels): red, its rim bevelled - lit along the top with a glint, unlit along the bottom -; *core = its
                                               white-hot middle while braking (soft, the rim left out, so the bevel still shows) */
{   static int tex[RL_SPRITES], texc[RL_SPRITES], gen[RL_SPRITES]; const RlLamp *L;
    *core = -1; spr = W3LampSpr(spr);
    if (spr < 0 || spr >= RL_SPRITES || !(L = &g_rlLamp[spr])->w) return -1;
    if (gen[spr] != g_w3texGen + 1) { const int S = 8; int w = (L->w + 2) * S, h = (L->h + 2) * S, x, y; float *cov = (float*)malloc(sizeof(float) * w * h), *ht = (float*)malloc(sizeof(float) * w * h), *cd = (float*)malloc(sizeof(float) * w * h), gmax = 1e-6f, hmax = 1e-6f;
        unsigned *px = (unsigned*)malloc(sizeof(unsigned) * w * h), *pc = (unsigned*)malloc(sizeof(unsigned) * w * h);
        if (!cov || !ht || !cd || !px || !pc) { free(cov); free(ht); free(cd); free(px); free(pc); return -1; }
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int lx = x / S - 1, ly = y / S - 1; cov[y * w + x] = (lx >= 0 && ly >= 0 && lx < L->w && ly < L->h && (g_rlRows[L->row + ly] >> lx & 1)) ? 1.0f : 0.0f; }
        memcpy(ht, cov, sizeof(float) * w * h); W3BoxBlur(cov, w, h, S / 3); W3BoxBlur(ht, w, h, S); W3BoxBlur(ht, w, h, S / 2);   /* (edges smoothed; the "height": a soft dome rim) */
        memcpy(cd, ht, sizeof(float) * w * h); W3BoxBlur(cd, w, h, S * 3 / 2); W3BoxBlur(cd, w, h, S * 3 / 2);   /* (the core: deeper inside, a soft hot middle) */
        for (y = 1; y < h - 1; y++) for (x = 0; x < w; x++) { float gy = ht[(y + 1) * w + x] - ht[(y - 1) * w + x]; if (fabsf(gy) > gmax) gmax = fabsf(gy); if (cd[y * w + x] > hmax) hmax = cd[y * w + x]; }
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int xa = x > 0 ? x - 1 : x, xb = x < w - 1 ? x + 1 : x, ya = y > 0 ? y - 1 : y, yb = y < h - 1 ? y + 1 : y;
            float gy = (ht[yb * w + x] - ht[ya * w + x]) / gmax, gx = (ht[y * w + xb] - ht[y * w + xa]) / gmax, sh = 0.80f + 0.30f * gy + 0.06f * gx + 0.16f * (0.5f - (float)y / h), sp = gy > 0.30f ? (gy - 0.30f) / 0.70f : 0, a = cov[y * w + x], hc;
            int R, G, B; sp = sp * sp * 0.55f; if (sh > 1) sh = 1; if (sh < 0.05f) sh = 0.05f;
            R = (int)(255 * (sh * 0.95f + sp)); G = (int)(255 * (sh * 0.09f + sp * 0.85f)); B = (int)(255 * (sh * 0.05f + sp * 0.75f)); if (R > 255) R = 255; if (G > 255) G = 255; if (B > 255) B = 255;
            px[y * w + x] = ((unsigned)(a * 255) << 24) | ((unsigned)B << 16) | ((unsigned)G << 8) | (unsigned)R;
            hc = cd[y * w + x] / hmax; hc = hc < 0.5f ? 0 : (hc - 0.5f) / 0.5f; hc = hc * hc * (3 - 2 * hc) * a;   /* (the core: the lens's middle, fading out before the rim) */
            pc[y * w + x] = ((unsigned)(hc * 255) << 24) | 0xFFFFFFu; }
        tex[spr] = R3_Texture(&g_w3r, px, w, h); texc[spr] = R3_Texture(&g_w3r, pc, w, h); gen[spr] = g_w3texGen + 1;
        W3TexDump("lens", spr, px, w, h); W3TexDump("core", spr, pc, w, h);
        free(cov); free(ht); free(cd); free(px); free(pc); }
    *core = texc[spr]; return tex[spr]; }
static R3Vert *W3ClipQuad(R3Vert *o, const float *qx, const float *qy, int w, int h, double d, unsigned rgba, const R3Frame *wf)   /* a picture on the screen corners qx / qy (its left/top, right/top, right/bottom, left/bottom) in the sprites pass */
{   static const int o6[6] = { 0, 1, 2, 0, 2, 3 }; float z = (float)R3_Depth(d, W3_ZN, W3Far()), wp[3]; int j;
    W3Unproj(wf, (qx[0] + qx[2]) * 0.5f, (qy[0] + qy[2]) * 0.5f, d, wp);
    for (j = 0; j < 6; j++) { int q = o6[j];
        o->x = qx[q] / w * 2.0f - 1.0f; o->y = 1.0f - qy[q] / h * 2.0f; o->z = z; o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 0.0f : 1.0f;
        o->rgba = rgba; o->tex = wp[0]; o->ox = wp[1]; o->oy = wp[2]; o++; }
    return o; }
static R3Vert *W3ClipHalo(R3Vert *o, float cx, float cy, float r, int w, int h, double d, unsigned rgba, const R3Frame *wf)   /* a halo in the sprites pass (frame pixels, distance d) */
{   static const int o6[6] = { 0, 1, 2, 0, 2, 3 }; float z = (float)R3_Depth(d, W3_ZN, W3Far()), wp[3]; int j;
    W3Unproj(wf, cx, cy, d, wp);
    for (j = 0; j < 6; j++) { int q = o6[j]; float x = (q == 0 || q == 3) ? cx - r : cx + r, y = q < 2 ? cy - r : cy + r;
        o->x = x / w * 2.0f - 1.0f; o->y = 1.0f - y / h * 2.0f; o->z = z; o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 0.0f : 1.0f;
        o->rgba = rgba; o->tex = wp[0]; o->ox = wp[1]; o->oy = wp[2]; o++; }
    return o; }
/* a bike sprite's lamps: the red tail-light square(s) in its bitmap (strong red texels in the band under the seat - not a red jacket or fairing above -, small, grouped into up to 2 clusters side by side), in texture fractions;
   cached by the bitmap's hash.  The headlights are straight ahead of them (the bike is seen from behind): one cone, or two for a bike with two lamps */
typedef struct W3Red { DWORD hash; int n; float u[2], v[2]; } W3Red;
static int W3IsLampRed(const PALETTEENTRY *c) { return c->peRed > 105 && c->peRed > c->peGreen * 3 && c->peRed > c->peBlue * 3; }   /* a tail lamp's red: also the darker ones, but pure (orange - green half the red - is a jacket, not a lamp) */
static const W3Red *W3RedSpots(const GpuTex *tx)
{   static W3Red cache[512], rl[RL_SPRITES]; static int nc; W3Red *e; int i, x, y, cols[512], c0, k; const PALETTEENTRY *pe;
    if (tx && W3LampSpr(tx->rspr) >= 0 && W3LampSpr(tx->rspr) < RL_SPRITES) {   /* a rider sprite (HiBob): its lamp hardcoded (riderlamps.inc), the middle of its box - no looking */
        const RlLamp *L = &g_rlLamp[W3LampSpr(tx->rspr)]; e = &rl[W3LampSpr(tx->rspr)];
        e->n = L->w && tx->lox + L->x + L->w <= tx->w && tx->loy + L->y + L->h <= tx->h; e->u[0] = (tx->lox + L->x + L->w * 0.5f) / tx->w; e->v[0] = (tx->loy + L->y + L->h * 0.5f) / tx->h;   /* (lox, loy: an HD Rider in-between, hdrider.inc) */
        return e; }
    if (!tx || !tx->bits || tx->w > 512 || tx->h > 512 || tx->w * 2 >= tx->h * 3 || !g_primary || !g_primary->pal) return NULL;   /* (the rest - a police rider, raw tiles - by colour: wide low pictures - the shadows under the bikes, a fallen rider - are left out; a bike from behind is taller than wide) */
    for (i = 0; i < nc; i++) if (cache[i].hash == tx->hash) return &cache[i];
    e = &cache[nc < 512 ? nc++ : (int)(tx->hash & 511)]; memset(e, 0, sizeof *e); e->hash = tx->hash;
    pe = g_cdPal ? g_cdPal : g_primary->pal->e;
    {   /* the race palette as stored in the game's files (ridercol.inc RcRacePal), not the live one: that fades in and out, and a picture first seen dimmed
           would keep "no lamp" in the cache for the rest of the race */
        static PALETTEENTRY rp[256]; static int rpOk; const DWORD *rc;
        if (!rpOk && (rc = RcRacePal()) != NULL) { for (i = 0; i < 256; i++) { rp[i].peRed = (BYTE)(rc[i] >> 16); rp[i].peGreen = (BYTE)(rc[i] >> 8); rp[i].peBlue = (BYTE)rc[i]; rp[i].peFlags = 0; } rpOk = 1; }
        if (rpOk) pe = rp; }
    if (tx->key & 2) {   /* the player in custom colours (ridercol.inc): the bytes are colour-template indices, not palette indices - read in the player's
                            original colours (RcOrigLut: as without the custom parts; the lamp is never recoloured, a red helmet / orange jacket is) */
        static PALETTEENTRY tp[256]; const DWORD *lut = RcOrigLut();
        if (lut) { for (i = 0; i < 256; i++) { tp[i].peRed = (BYTE)(lut[i] >> 16); tp[i].peGreen = (BYTE)(lut[i] >> 8); tp[i].peBlue = (BYTE)lut[i]; tp[i].peFlags = 0; } pe = tp; } }
    {   /* the lamp texels in the band rows 40..85 % / columns 20..80 %, then their 4-connected patches (flood fill); the lamps are the best compact patches -
           not the first red columns from the left: a red helmet / jacket / stripe left of the lamp was taken before (user screenshots, 2026-11-13) */
        static BYTE m[512 * 512]; static int st[512 * 512]; int W = tx->w, H = tx->h, pitch = tx->pitch ? tx->pitch : tx->w, ya = H * 2 / 5, yb = H * 17 / 20, xa = W / 5, xb = W * 4 / 5;        int nb = 0; struct { double sx, sy, n, sat; int x0, x1, y0, y1; } bl[32]; (void)cols; (void)c0;
        memset(m, 0, (size_t)W * H);
        for (y = ya; y < yb; y++) for (x = xa; x < xb; x++) { int p = tx->bits[y * pitch + x];   /* (by its colour in the race palette) */
            if (!p) continue;
            if (W3IsLampRed(&pe[p])) m[y * W + x] = 1; }
        for (y = ya; y < yb; y++) for (x = xa; x < xb; x++) if (m[y * W + x] == 1 && nb < 32) {
            int sp = 0; bl[nb].sx = bl[nb].sy = bl[nb].n = bl[nb].sat = 0; bl[nb].x0 = bl[nb].x1 = x; bl[nb].y0 = bl[nb].y1 = y;
            m[y * W + x] = 2; st[sp++] = y * 512 + x;
            while (sp > 0) { int q = st[--sp], qy = q / 512, qx = q % 512, d; const PALETTEENTRY *c = &pe[tx->bits[qy * pitch + qx]]; int mx2 = c->peGreen > c->peBlue ? c->peGreen : c->peBlue;
                bl[nb].sx += qx; bl[nb].sy += qy; bl[nb].n++; bl[nb].sat += (double)(c->peRed - mx2) / c->peRed;
                if (qx < bl[nb].x0) bl[nb].x0 = qx; if (qx > bl[nb].x1) bl[nb].x1 = qx; if (qy < bl[nb].y0) bl[nb].y0 = qy; if (qy > bl[nb].y1) bl[nb].y1 = qy;
                for (d = 0; d < 4; d++) { int nx = qx + (d == 0) - (d == 1), ny = qy + (d == 2) - (d == 3);
                    if (nx >= xa && nx < xb && ny >= ya && ny < yb && m[ny * W + nx] == 1 && sp < 512 * 512) { m[ny * W + nx] = 2; st[sp++] = ny * 512 + nx; } } }
            nb++; }
        {   int b0 = -1, b1 = -1; double s0 = 0, s1 = 0;
            for (k = 0; k < nb; k++) { double n = bl[k].n, bw2 = bl[k].x1 - bl[k].x0 + 1, bh2 = bl[k].y1 - bl[k].y0 + 1, sc;
                if (n < 2 || n > W * H / 30 || bh2 > H / 6 + 2) continue;   /* (a lamp is a small patch, not tall) */
                sc = n * (bl[k].sat / n) * (n / (bw2 * bh2));   /* (size x purity x solidity) */
                if (sc > s0) { b1 = b0; s1 = s0; b0 = k; s0 = sc; } else if (sc > s1) { b1 = k; s1 = sc; } }
            if (b0 >= 0) { e->u[0] = (float)((bl[b0].sx / bl[b0].n + 0.5) / W); e->v[0] = (float)((bl[b0].sy / bl[b0].n + 0.5) / H); e->n = 1;
                if (b1 >= 0 && s1 > s0 * 0.5 && fabs(bl[b1].sy / bl[b1].n - bl[b0].sy / bl[b0].n) < H * 0.04 + 1 && fabs(bl[b1].sx / bl[b1].n - bl[b0].sx / bl[b0].n) > W * 0.12) {   /* twin lamps: a matching patch level with it, apart */
                    e->u[1] = (float)((bl[b1].sx / bl[b1].n + 0.5) / W); e->v[1] = (float)((bl[b1].sy / bl[b1].n + 0.5) / H); e->n = 2;
                    if (e->u[1] < e->u[0]) { float t = e->u[0]; e->u[0] = e->u[1]; e->u[1] = t; t = e->v[0]; e->v[0] = e->v[1]; e->v[1] = t; } } } } }
    return e; }
/* the screen point of texture fraction (tu, tv) on a sprite polygon (corners px / py with texture fractions u / v): the affine map of corners 0, 1, 3 */
static int W3TexToScreen(const float *u, const float *v, const float *px, const float *py, float tu, float tv, float *ox, float *oy)
{   double a1 = u[1] - u[0], b1 = u[3] - u[0], a2 = v[1] - v[0], b2 = v[3] - v[0], det = a1 * b2 - b1 * a2, du = tu - u[0], dv = tv - v[0], s, t;
    if (fabs(det) < 1e-9) return 0;
    s = (du * b2 - b1 * dv) / det; t = (a1 * dv - du * a2) / det;
    *ox = (float)(px[0] + (px[1] - px[0]) * s + (px[3] - px[0]) * t); *oy = (float)(py[0] + (py[1] - py[0]) * s + (py[3] - py[0]) * t);
    return 1; }
/* a rider's brake light: on while he slows down (his road position from frame to frame, smoothed), off a moment after */
typedef struct W3Rv { unsigned id; double q, v, a, t; float brake; } W3Rv;
static W3Rv g_w3rv[64];
/* A car changing lanes shows its amber indicator on the side it moves to (user, 2026-12-31 "can you make them use yellow indicator lights while they are
   changing lanes"): -1 left / +1 right across the road while its lateral place moves, kept 0.45 s after it stops; 0 = none. Once a frame for each car. */
static int W3CarBlink(unsigned id, float lat, double now)
{   static struct { unsigned id; float lat; double t, tm; int dir; } cb[64]; int i, sl = -1; static int tst = -1;
    if (tst < 0) { const char *e = getenv("RR_BLINKTEST"); tst = e ? atoi(e) : 0; }   /* (test switch: 1 = every car indicates right, 2 = left) */
    if (tst) return tst == 2 ? -1 : 1;
    for (i = 0; i < 64; i++) if (cb[i].id == id) { sl = i; break; }
    if (sl < 0) { sl = id % 64; for (i = 0; i < 64; i++) if (now - cb[i].t > 2.0 || cb[i].t > now) { sl = i; break; } cb[sl].id = id; cb[sl].lat = lat; cb[sl].t = now; cb[sl].tm = -9; cb[sl].dir = 0; return 0; }
    {   double dt = now - cb[sl].t; float dl = lat - cb[sl].lat;
        if (dt <= 0) return now - cb[sl].tm < 0.45 ? cb[sl].dir : 0;   /* (the same frame again) */
        if (dt < 0.5 && fabsf(dl) < 80 && fabsf(dl) > 12.0 * dt) { cb[sl].dir = dl > 0 ? 1 : -1; cb[sl].tm = now; }   /* (over 12 a second across: no lane keeping does that) */
        cb[sl].lat = lat; cb[sl].t = now; }
    return now - cb[sl].tm < 0.45 ? cb[sl].dir : 0;
}
static float W3Brake(unsigned id, double q, double now)
{   W3Rv *e = NULL; int i, old = 0; double dt, v;
    for (i = 0; i < 64; i++) { if (g_w3rv[i].id == id) { e = &g_w3rv[i]; break; } if (g_w3rv[i].t < g_w3rv[old].t) old = i; }
    if (!e) { e = &g_w3rv[old]; memset(e, 0, sizeof *e); e->id = id; e->q = q; e->t = now; return 0; }
    dt = now - e->t; if (dt < 0.004) return e->brake;
    v = (q - e->q) / dt;   /* pieces a second */
    if (fabs(v - e->v) > 60) { e->v = v; e->a = 0; }   /* (a jump: a crash, a re-found road offset) */
    else { double nv = e->v + (v - e->v) * (dt * 6 < 1 ? dt * 6 : 1); e->a += ((nv - e->v) / dt - e->a) * (dt * 5 < 1 ? dt * 5 : 1); e->v = nv; }
    e->q = q; e->t = now;
    if (e->a < -1.6 && e->v > 0.5) e->brake = 1; else { e->brake -= (float)dt * 2.5f; if (e->brake < 0) e->brake = 0; }
    return e->brake; }
/* a rider's heading against the road: his sideways speed over his forward speed (lateral units per piece), from his lateral and road position frame to
   frame, smoothed only a little (~50 ms) so the headlight turns with the bike */
typedef struct W3Hd { unsigned id; double q, u, t, r; } W3Hd;
static W3Hd g_w3hd[64];
static double W3Steer(unsigned id, double q, double u, double now)
{   W3Hd *e = NULL; int i, old = 0; double dt, dq, r, k;
    for (i = 0; i < 64; i++) { if (g_w3hd[i].id == id) { e = &g_w3hd[i]; break; } if (g_w3hd[i].t < g_w3hd[old].t) old = i; }
    if (!e || now - e->t > 0.5) { if (!e) e = &g_w3hd[old]; memset(e, 0, sizeof *e); e->id = id; e->q = q; e->u = u; e->t = now; return 0; }
    dt = now - e->t; if (dt < 0.004) return e->r;
    dq = q - e->q;
    if (fabs(dq) > 2 || fabs(u - e->u) > 400) r = e->r;   /* (a jump: a crash, a re-found road offset) */
    else if (dq < 0.004) r = 0;   /* (standing) */
    else { r = (u - e->u) / dq; if (r > 420) r = 420; if (r < -420) r = -420; }   /* (at most ~32 deg) */
    k = dt / 0.05; if (k > 1) k = 1;
    e->r += (r - e->r) * k; e->q = q; e->u = u; e->t = now;
    return e->r; }
static int W3CopFlash(double sec) { return (int)(sec * 6.0) & 1; }   /* police lights: red / blue, 3 times a second each */
/* ---- the compiled race (user, 2026-11-15: "i dont want it to calculate/rebuild on the fly, can you record it / compile the race please so then it can
   be streamed for next time"): forks off, the whole course is built once at race start - skirts included - and each frame only picks the stretch in
   view out of it (W3StaticCut): nothing is built while racing.  It is compiled ahead for a release only (user: "the compile should only be used for
   release"): analysis\compile_races.ps1 runs every track / level with RR_W3COMPILE=1, which saves it beside its course file as
   <file>.g<ground detail>.mesh (the vertices in batch order, their pieces, the batches, the buildings).  A race finding a matching one loads it;
   without one it is built on the fly as before - the static mesh at race start + the live stretch round the camera (W3Live) (user: "fallback to
   calculating on the fly ... if the race course compiled files are there it should use those").  Nothing else writes it; tests never load one
   (rrtest.ps1: RR_W3MESH=0 - user: "during your testing you need to disregard the compiled files"), and a rebuilt shim never matches an old file.
   The key: this build of the shim, the course file (size, time), its textures (names, sizes, facade data), the settings the mesh depends on ---- */
#define W3_MESHMAGIC 0x544d3352u   /* "R3MT" (2026-12-30: C3Bldg grew - older files are made again) */
static unsigned long long W3MeshKey(const char *path)
{   unsigned long long h = 1469598103934665603ull; WIN32_FILE_ATTRIBUTE_DATA fa; int i; const char *v = __DATE__ " " __TIME__;
#define W3K(p, n) { const unsigned char *b_ = (const unsigned char *)(p); size_t i_; for (i_ = 0; i_ < (size_t)(n); i_++) { h ^= b_[i_]; h *= 1099511628211ull; } }
    W3K(v, strlen(v));
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &fa)) { W3K(&fa.nFileSizeLow, 4); W3K(&fa.ftLastWriteTime, 8); }
    W3K(&g_w3a.ntex, 4);
    for (i = 0; i < g_w3a.ntex; i++) { const RxTex *x = &g_w3a.tex[i]; W3K(x->name, 8); W3K(&x->w, 4); W3K(&x->h, 4); W3K(&x->facade, 4); W3K(&x->shopV, 4); W3K(&x->storyV, 4); W3K(&x->key, 4); W3K(&x->alpha, 4); }
    W3K(&g_w3c.n, 4); W3K(&g_w3c.noGround, 4);
#undef W3K
    return h; }
static void W3MeshName(const char *path, char *out, int n) { _snprintf(out, n - 1, "%s.g%d.mesh", path, !g_w3c.noGround); out[n - 1] = 0; }   /* (Ground detail on / off: rocks, fallen leaves are in the mesh) */
static void W3MeshSave(const char *path, unsigned long long key)
{   char fn[MAX_PATH], tmp[MAX_PATH + 8]; FILE *o; unsigned hd[8]; int ok;
    W3MeshName(path, fn, sizeof fn); _snprintf(tmp, sizeof tmp - 1, "%s.tmp", fn); tmp[sizeof tmp - 1] = 0;
    if (!(o = fopen(tmp, "wb"))) { LOG("world3d: cannot write %s", tmp); return; }
    hd[0] = W3_MESHMAGIC; hd[1] = (unsigned)key; hd[2] = (unsigned)(key >> 32); hd[3] = (unsigned)g_w3c.n; hd[4] = (unsigned)g_w3c.nv; hd[5] = (unsigned)g_w3nb; hd[6] = (unsigned)g_w3c.nbldg; hd[7] = sizeof(C3Vert);
    ok = fwrite(hd, sizeof hd, 1, o) == 1 && fwrite(g_w3cb, sizeof(C3Batch), g_w3nb, o) == (size_t)g_w3nb && fwrite(g_w3c.v, sizeof(C3Vert), g_w3c.nv, o) == (size_t)g_w3c.nv
        && fwrite(g_w3c.vpiece, sizeof(int), g_w3c.nv, o) == (size_t)g_w3c.nv && (!g_w3c.nbldg || fwrite(g_w3c.bldg, sizeof(C3Bldg), g_w3c.nbldg, o) == (size_t)g_w3c.nbldg);
    ok = fclose(o) == 0 && ok;
    if (!ok || !MoveFileExA(tmp, fn, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp); LOG("world3d: could not save %s", fn); return; }
    LOG("world3d: compiled %s (%d vertices, %d batches, %d buildings)", fn, g_w3c.nv, g_w3nb, g_w3c.nbldg); }
static const char *W3MeshTag(void)   /* the end of the segment tracker line in a True 3D race (rrddraw.c ShowRoadPos); test switch RR_MESHTAG=0: none */
{   const char *e = getenv("RR_MESHTAG"); return (g_w3On && g_w3meshTag[0] && !(e && *e == '0')) ? g_w3meshTag : NULL; }
/* ---- the F10 grass panel (True 3D races): F10 opens / closes it, Page Up / Page Down pick a row, [ / ] change it (held: repeats), Backspace puts the
   row back; the race goes on underneath (those keys are not the game's).  Closing it logs the values (RR_LOG) to bake in ---- */
typedef struct GrRow { const char *name; float *v; float step, lo, hi, def; const char *fmt; } GrRow;
static GrRow g_grRows[] = {
    { "Density (share of spots)", &g_grShare, 0.01f, 0, 1, 0.08f, "%.2f" }, { "Strip density (a cell)", &g_grStrip, 0.1f, 0, 5, 0.3f, "%.1f" },
    { "Strip width", &g_grStripW, 50, 0, 3000, 2250, "%.0f" }, { "Thick out to (from centre)", &g_grFull, 100, 0, 8000, 0, "%.0f" },
    { "Fall-off beyond it", &g_grFall, 50, 50, 4000, 600, "%.0f" }, { "Reach (0.42 = normal)", &g_grReach, 0.05f, 0.05f, 1.8f, 0.42f, "%.2f" },
    { "Tuft size", &g_grSize, 0.1f, 0.2f, 4, 3.0f, "%.1f" }, { "Smallest (pixels)", &g_grMinPx, 0.25f, 0, 4, 1.0f, "%.2f" },
    { "Far alpha boost", &g_grMip, 0.1f, 0, 3, 0.6f, "%.1f" }, { "Cap (tufts)", &g_grCap, 1000, 0, W3_GRMAX, 8000, "%.0f" } };
#define GR_NROW ((int)(sizeof g_grRows / sizeof g_grRows[0]))
static int g_grOpen, g_grSel;
static void W3GrPanel(int w, int h)   /* (gpuscene.inc GpuDrawExtras, each frame of a race) */
{   static const int keys[6] = { VK_F10, VK_PRIOR, VK_NEXT, VK_OEM_4, VK_OEM_6, VK_BACK }; static int down[6]; static DWORD rep[6]; int k, i; DWORD now = GetTickCount(); (void)h;
    if (!g_w3On) { g_grOpen = 0; return; }
    for (k = 0; k < (g_grOpen ? 6 : 1); k++) {   /* (closed: F10 only) */
        int d = (GetAsyncKeyState(keys[k]) & 0x8000) && RrOurFocus(), fire = 0;
        if (d && !down[k]) { fire = 1; rep[k] = now + 350; } else if (d && k >= 3 && k <= 4 && now >= rep[k]) { fire = 1; rep[k] = now + 60; }
        down[k] = d;
        if (!fire) continue;
        if (k == 0) { g_grOpen ^= 1; if (!g_grOpen) { char t[600]; int n = 0; for (i = 0; i < GR_NROW; i++) n += _snprintf(t + n, sizeof t - n, "%s%s %g", i ? ", " : "", g_grRows[i].name, *g_grRows[i].v); LOG("grass panel: %s", t); } continue; }
        if (!g_grOpen) continue;
        if (k == 1) g_grSel = (g_grSel + GR_NROW - 1) % GR_NROW;
        else if (k == 2) g_grSel = (g_grSel + 1) % GR_NROW;
        else { GrRow *R = &g_grRows[g_grSel]; float v = k == 5 ? R->def : *R->v + (k == 4 ? R->step : -R->step); *R->v = v < R->lo ? R->lo : v > R->hi ? R->hi : v; } }
    if (!g_grOpen) return;
    {   SDL_FRect bg; char t[96]; float x = 4, y = 22, rw = 340;
        bg.x = x; bg.y = y; bg.w = rw; bg.h = 14 * (GR_NROW + 3) + 8; SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 170); SDL_RenderFillRect(g_ren, &bg);
        SDL_SetRenderDrawColor(g_ren, 255, 255, 120, 255); SDL_RenderDebugText(g_ren, x + 6, y + 5, "GRASS (F10, High's values)  PgUp/PgDn row  [ ] change  Bksp reset");
        for (i = 0; i < GR_NROW; i++) { char val[24]; GrRow *R = &g_grRows[i]; _snprintf(val, sizeof val - 1, R->fmt, *R->v); val[sizeof val - 1] = 0;
            _snprintf(t, sizeof t - 1, "%c %-27s %s", i == g_grSel ? '>' : ' ', R->name, val); t[sizeof t - 1] = 0;
            if (i == g_grSel) SDL_SetRenderDrawColor(g_ren, 255, 235, 80, 255); else SDL_SetRenderDrawColor(g_ren, 225, 225, 235, 255);
            SDL_RenderDebugText(g_ren, x + 6, y + 21 + 14 * i, t); }
        _snprintf(t, sizeof t - 1, "  %s: %d tufts, %.2f ms CPU, reach %.0f", g_vid.grass ? "On" : "Off", g_grLast, g_grLastMs, W3GrReach()); t[sizeof t - 1] = 0;
        SDL_SetRenderDrawColor(g_ren, 140, 230, 160, 255); SDL_RenderDebugText(g_ren, x + 6, y + 21 + 14 * GR_NROW + 6, t); (void)w; } }
static int W3GrPanelOpen(void) { return g_grOpen && g_w3On; }   /* (the jukebox leaves F10 to it in True 3D races) */
static int W3MeshLoad(const char *path, unsigned long long key)   /* 1 = g_w3c's mesh, g_w3cb / g_w3nb from the compiled file */
{   char fn[MAX_PATH]; FILE *f; unsigned hd[8]; int ok = 0;
    W3MeshName(path, fn, sizeof fn);
    if (getenv("RR_W3MESH") && *getenv("RR_W3MESH") == '0') return 0;
    if (!(f = fopen(fn, "rb"))) return 0;
    if (fread(hd, sizeof hd, 1, f) == 1 && hd[0] == W3_MESHMAGIC && hd[1] == (unsigned)key && hd[2] == (unsigned)(key >> 32) && hd[3] == (unsigned)g_w3c.n
        && hd[7] == sizeof(C3Vert) && hd[5] <= 4096 && hd[4] > 0) {
        int nv = (int)hd[4], nb = (int)hd[5], nbl = (int)hd[6];
        C3Vert *v = (C3Vert *)malloc(sizeof(C3Vert) * nv); int *vp = (int *)malloc(sizeof(int) * nv); C3Bldg *bl = nbl ? (C3Bldg *)malloc(sizeof(C3Bldg) * nbl) : NULL;
        if (v && vp && (!nbl || bl) && fread(g_w3cb, sizeof(C3Batch), nb, f) == (size_t)nb && fread(v, sizeof(C3Vert), nv, f) == (size_t)nv && fread(vp, sizeof(int), nv, f) == (size_t)nv
            && (!nbl || fread(bl, sizeof(C3Bldg), nbl, f) == (size_t)nbl)) {
            C3_VFree(&g_w3c); free(g_w3c.bldg);
            g_w3c.v = v; g_w3c.vpiece = vp; g_w3c.nv = g_w3c.cap = nv; g_w3c.bldg = bl; g_w3c.nbldg = g_w3c.capBldg = nbl; g_w3nb = nb; ok = 1; }
        else { free(v); free(vp); free(bl); } }
    fclose(f);
    if (ok) LOG("world3d: %s: the compiled race (%d vertices) - not built", fn, g_w3c.nv);
    return ok; }
/* this frame's static batches: the stretch from the ring's back to the draw distance (nothing behind the ring - like the original's view - and no far
   part of the course that a bend brings near the camera); the skirts only round the camera, as far as the game's ring reaches (far off, a skirt above
   the camera is a sheet over the sky: course3d.h C3_Skirt).  A lookup in the compiled mesh (pieces in order within each batch), nothing built */
static void W3StaticCut(void)
{   int lo = (g_w3cam.ringBack - g_w3Piece0) >> 8, kEnd = ((g_w3cam.viewPos - g_w3Piece0) >> 8) + (int)(W3Far() / W3_L) + 2, kSk = lo + RRW_LIVE, i;
    if (lo < 0) lo = 0;
    g_w3snb = 0;
    for (i = 0; i < g_w3nb && g_w3snb < (int)(sizeof g_w3sb / sizeof g_w3sb[0]); i++) {
        int b = C3_BatchCut(&g_w3c, &g_w3cb[i], lo), e = C3_BatchCut(&g_w3c, &g_w3cb[i], g_w3cb[i].tex >= C3_BG - 1 ? (kSk < g_w3c.n ? kSk : g_w3c.n) : (kEnd < g_w3c.n ? kEnd : g_w3c.n));
        if (e > b) { g_w3sb[g_w3snb] = g_w3b[i]; g_w3sb[g_w3snb].first = b; g_w3sb[g_w3snb].count = e - b; g_w3sbi[g_w3snb] = i; g_w3snb++; } } }
static float g_w3cullW[4], g_w3cullD;   /* the depth along the view (clip w) and where the world has faded away whole (R3Frame.fadeEnd: every pixel from there on is written empty, whatever is drawn) */
static int W3SegSees(const W3Seg *s, float cy)
{   int i; if (g_w3cullD > 0 && g_w3cullW[0] * s->c[0] + g_w3cullW[1] * cy + g_w3cullW[2] * s->c[2] + g_w3cullW[3] > g_w3cullD + fabsf(g_w3cullW[0]) * s->h[0] + fabsf(g_w3cullW[1]) * s->h[1] + fabsf(g_w3cullW[2]) * s->h[2]) return 0;
    for (i = 0; i < 5; i++) { const float *p = g_w3pl[i]; if (p[0] * s->c[0] + p[1] * cy + p[2] * s->c[2] + p[3] < -(fabsf(p[0]) * s->h[0] + fabsf(p[1]) * s->h[1] + fabsf(p[2]) * s->h[2])) return 0; }
    return 1; }
/* the batches b (bi[i]: which batch of the segment set each is, NULL = i) -> only what the view holds; mir: the puddles' mirror picture is drawn too, in the plane y = my - what shows in either */
/* near things first (user 2027-01-02 "Yes, speed it up", Sierra on the Steam Deck): the runs of the opaque batches in four bands of road pieces from the camera on, every texture's near ones before any
   texture's far ones - what stands behind a near tree or hill is then hidden before its pixels are worked out (by texture alone the whole stretch of one was drawn before the next).  Within a band
   the order is as it was, so what lies in one plane (marks on the road) still covers the same way.  Test switch RR_NOBANDS=1: by texture, as before */
static int W3Band(int piece) { static int off = -1; int d = piece - ((g_w3cam.viewPos - g_w3Piece0) >> 8); if (off < 0) off = getenv("RR_NOBANDS") != NULL; return off ? 0 : d < 8 ? 0 : d < 20 ? 1 : d < 45 ? 2 : 3; }
static const R3Batch *W3Cull(const W3SegSet *t, const R3Batch *b, const int *bi, int *nb, int mir, float my)
{   static R3Batch out[24576], srt[24576]; static unsigned char bnd[24576]; int i, n = 0, k, m, cap = (int)(sizeof out / sizeof out[0]); static int off = -1; if (off < 0) off = getenv("RR_NOCULL") != NULL;
    for (i = 0; i < *nb; i++) g_cullN[0] += b[i].count;
    if (off || !g_w3plOk || !t->nb) { g_cullN[1] = g_cullN[0]; return b; }
    for (i = 0; i < *nb; i++) { int q = bi ? bi[i] : i, s, e, open = 0, b1 = b[i].first + b[i].count;
        if (q >= t->nb || n + 2 >= cap) { if (n >= cap) return b; bnd[n] = 0; out[n++] = b[i]; continue; }
        s = t->b0[q]; e = t->b0[q + 1];
        if (bi) { int l = s, h = e; while (l < h) { int m = (l + h) / 2; if (t->s[m].first < b[i].first) l = m + 1; else h = m; } s = l; }   /* (the compiled race: from the cut's first segment) */
        for (; s < e && t->s[s].first < b1; s++) { const W3Seg *g = &t->s[s]; int bd = b[i].alpha == 0 ? W3Band(g->piece) : 0;
            if (!W3SegSees(g, g->c[1]) && !(mir && W3SegSees(g, 2 * my - g->c[1]))) continue;
            if (open && bnd[n - 1] == bd && g->first - (out[n - 1].first + out[n - 1].count) <= 96) out[n - 1].count = g->first + g->count - out[n - 1].first;   /* (a small gap: drawn along rather than one more draw) */
            else { if (n >= cap) return b; out[n] = b[i]; out[n].first = g->first; out[n].count = g->count; bnd[n] = (unsigned char)bd; n++; open = 1; } } }
    for (i = 0; i < n; i++) g_cullN[1] += out[i].count; g_cullN[2] += n; g_cullN[3]++;
    for (k = m = 0; k < 4; k++) for (i = 0; i < n; i++) if (bnd[i] == k) srt[m++] = out[i];
    *nb = n; return srt; }

/* race start: the course file + the game's own road (pieces 0 .. 127 must agree with the file) */
static void LtMark(const char *what)   /* test switch RR_LOADLOG=1: how long each part of a race's load took */
{   static int on = -1; static LARGE_INTEGER l; LARGE_INTEGER n, f; if (on < 0) on = getenv("RR_LOADLOG") != NULL; if (!on) return;
    QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); if (what && l.QuadPart) LOG("load: %-22s %6.0f ms", what, (n.QuadPart - l.QuadPart) * 1000.0 / f.QuadPart); l = n; }
static void W3BuildProgress(int done, int all) { LsStep(500 + (int)(400.0 * done / (all > 0 ? all : 1)), NULL); }   /* (the loading screen: the course's mesh 50-90 %) */
__declspec(dllexport) int __stdcall RR_World3DLoad(const char *path, const RrWorld3DLive *live)
{   unsigned hdr[16]; FILE *f; int i, bad = 0;
    g_w3On = 0; g_w3HaveCam = 0; g_w3off = g_w3offB = g_w3camB = 0; g_w3FadeIn = 0;
    if (!path || !live) return 0;
    LtMark(NULL); r3_texSumOn = getenv("RR_W3SUM") != NULL; r3_texSum = 2166136261u; LsStep(450, "Reading the course");   /* (the loading screen, loadscreen.inc) */
    W3Free();
    if (!(f = fopen(path, "rb"))) { LOG("world3d: no %s", path); return 0; }
    if (fread(hdr, 4, 16, f) != 16) { fclose(f); return 0; } fclose(f);
    if (!C3_LoadRrx(&g_w3c, path) || !RX_Load(&g_w3a, path)) { LOG("world3d: %s unreadable", path); W3Free(); return 0; }
    g_w3Piece0 = (int)hdr[5];
    if (ViewerOn()) lstrcpynA(g_vw->course, path, sizeof g_vw->course);   /* (the editor's viewer: the course file it shows) */
    if (g_w3Piece0 != live->piece0) bad = 1;
    for (i = 0; !bad && i < live->n && i < g_w3c.n; i++) {
        const RoadSection *a = &g_w3c.piece[i].halfA;
        if (a->curve != live->curve[i] || a->hill != live->hill[i] || a->edgeL != live->edgeL[i] || a->edgeR != live->edgeR[i]) bad = 1 + i;
    }
    if (bad) { LOG("world3d: %s does not match this race's road (%d: piece 0 at %d, the race's at %d; %d / %d pieces) - not used", path, bad, g_w3Piece0, live->piece0, g_w3c.n, live->n); W3Free(); return 0; }
    if (!g_w3Init) {
        ID3D11Device *dev = (ID3D11Device *)SDL_GetPointerProperty(SDL_GetRendererProperties(g_ren), SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, NULL);
        if (!R3_Init(&g_w3r, dev)) { LOG("world3d: renderer: %s", g_w3r.err); W3Free(); return 0; }
        g_w3Init = 1;
    } else { for (i = 0; i < g_w3r.ntex; i++) if (g_w3r.tex[i]) ID3D11ShaderResourceView_Release(g_w3r.tex[i]); g_w3r.ntex = 0; }
    g_w3texGen++; LtMark("read + shaders");
    if (VidOnDeck() || getenv("RR_PREWARM")) { int sp, core; unsigned t0 = GetTickCount();   /* (2026-12-21, "keep the Steam Deck at 60 fps, see what's causing the dips": every rider lamp's lens picture - 8x its pixels, five box blurs - was made the first time that rider pose showed, in the middle of the race, ~5 ms on the Deck; made here, in the loading screen, instead) */
        for (sp = 0; sp < RL_SPRITES; sp++) if (g_rlLamp[sp].w) W3LampTex3D(sp, &core);
        CdPrewarm(); LOG("world3d: %d rider lamp pictures and the countdown made at the load in %u ms", RL_SPRITES, (unsigned)(GetTickCount() - t0)); }
    if (getenv("RR_W3LOGROW")) for (i = 0; i < g_w3c.n; i++) {   /* RR_W3LOGROW=1: every piece's object row / roadside sprites (texture, lateral x) with its kind flags (0x20 = cross street) */
        const RoadSection *s = &g_w3c.piece[i].halfA; int ax, ay, t, j; char xs[96]; xs[0] = 0;
        for (j = 0; j < s->rowN && j < 8; j++) _snprintf(xs + strlen(xs), sizeof xs - strlen(xs) - 1, " %d", s->rowX[j]);
        if (s->rowN && (s->rowCode & 0x3f) != 0x3f && (t = RX_NarrTex(&g_w3a, i, 0, s->rowCode, 0, 0, &ax, &ay)) >= 0)
            LOG("w3row %d kind %d flags %x row %s code %x n %d x%s", i, s->kind, s->kindFlags, g_w3a.tex[t].name, s->rowCode, s->rowN, xs);
        for (j = 0; j < s->spriteN && j < 2; j++) if ((t = RX_NarrTex(&g_w3a, i, 0, s->sprite[j].code, 4, 1, &ax, &ay)) >= 0)
            LOG("w3spr %d kind %d flags %x spr %s x %d", i, s->kind, s->kindFlags, g_w3a.tex[t].name, s->sprite[j].x);
    }
    {   /* forks always on, every course (user, 2026-12-07 "all forks should be on all the time, remove the ability to switch them off"): both roads of every split */
        g_w3c.soft = 1; g_w3c.noGround = !g_vid.ground;   /* (True 3D detail > Ground detail: rocks, fallen leaves) */
        {   const char *bt = getenv("RR_W3BTRUE"); if (bt && *bt ? *bt == '1' : g_w3forkWant) g_w3c.soft = 0; }   /* (a course with the Course Editor's forks: B on its
                                                                                                                  own path as the editor draws it - course3d.h C3_FramesB - not built round the camera like
                                                                                                                  the original's view; test switch RR_W3BTRUE=1 / 0: so for any course / not) */
        if (ViewerOn()) g_w3c.soft = 0;   /* (the Course Editor's viewer: the forks always seen - both carriageways, B on its own path: course3d.h C3_FramesB) */
        LOG(g_w3c.soft ? "world3d: forks on - the other carriageway as the original's view places it" : "world3d: forks on - B on its own path"); }
    {   const char *b = strrchr(path, 0x5C), *b2 = strrchr(path, 0x2F); if (b2 > b) b = b2; b = b ? b + 1 : path;   /* t<track>_...: City (1) and Peninsula (3) are the towns */
        { static void HsCourse(int t); HsCourse(g_w3a.opt[3]); }   /* (the course's own horizon: hdsky.inc) */
        g_c3GroundTrack = b[0] == 0x74 && b[1] >= 0x31 && b[1] <= 0x35 ? b[1] - 0x30 : 0;   /* (its own ground pictures first: ground_art.h) */
        {   int pre = VidOnDeck() || getenv("RR_PREWARM") != NULL; g_hdTrackHint = g_c3GroundTrack;
            if (pre) HdPreload();
            SlLoad(g_c3GroundTrack, pre);   /* (the course's sprite list: read - for RR_SPRITELIST to add to - and on a Deck its textures made now, mip chains and all: gpuscene.inc) */
            g_hdTrackHint = 0; }   /* (the track's 4x pictures decoded now, in the loading screen, on four threads: the game's own track number is not set yet - hdtex.inc HdPreload) */
        W3GenFacades(b[0] == 0x74 && (b[1] == 0x31 || b[1] == 0x33)); LtMark("horizon, sprite list"); W3RockTex(); LtMark("facades, rock"); W3GroundArt(); LtMark("ground art");
        g_w3hdTrack = b[0] == 0x74 && b[1] >= 0x31 && b[1] <= 0x35 ? b[1] - 0x30 : 0; }
    if (g_w3hdTrack == 1) for (i = 0; i < g_w3c.n; i++) {   /* the City's footpaths lower (C3_CityKerb) (user, 2026-11-15: "slightly too high"): the course's own copy, so the
                                                             mesh, the kerbs, the tree pits, the ground under the objects and the live stretch all agree */
        int h2, s;
        for (h2 = 0; h2 < 2; h2++) { RoadSection *sc = h2 ? &g_w3c.piece[i].halfB : &g_w3c.piece[i].halfA;
            if (sc->kind == SEC_OPEN) for (s = 0; s < 2; s++) sc->shoulderH[s] = C3_CityKerb(sc->shoulderH[s]); } }    g_w3compiled = 0;
    if (!g_w3forkWant) {   /* the compiled race when there is one (or it is being compiled: RR_W3COMPILE=1), else built on the fly as ever - not on a course with the Course Editor's forks
                              (their B offsets come from the game at the race start) */
        unsigned long long key = W3MeshKey(path);
        LsStep(500, "Loading the course's 3D mesh");
        if (W3MeshLoad(path, key)) { g_w3c.L = W3_L; C3_Frames(&g_w3c); C3_FramesB(&g_w3c); g_w3c.fr = g_w3c.frame; C3_SmoothLaterals(&g_w3c, &g_w3a); g_w3compiled = 1; }   /* (what C3_Build does besides the mesh) */
        else if (getenv("RR_W3COMPILE")) {
            g_w3c.skirts = 1; C3_progress = W3BuildProgress; C3_Arena(&g_w3c); C3_Build(&g_w3c, W3_L, &g_w3a); C3_progress = NULL; g_w3c.skirts = 0;
            g_w3nb = C3_Batches(&g_w3c, g_w3cb, 4096); W3MeshSave(path, key); g_w3compiled = 1; } }
    if (!g_w3compiled) { LsStep(500, "Building the 3D course"); C3_progress = W3BuildProgress; C3_Arena(&g_w3c); C3_Build(&g_w3c, W3_L, &g_w3a); C3_progress = NULL; LtMark("course mesh"); g_w3nb = C3_Batches(&g_w3c, g_w3cb, 4096); LtMark("sorted"); }
    if (getenv("RR_W3FRAMES") && g_w3c.frame) { FILE *ff = fopen(getenv("RR_W3FRAMES"), "w"); int k; if (ff) { for (k = 0; k <= g_w3c.n; k++) fprintf(ff, "%d %.0f %.0f %.0f %.4f\n", k, g_w3c.frame[k].x, g_w3c.frame[k].y, g_w3c.frame[k].z, g_w3c.frame[k].heading); fclose(ff); } }   /* (test switch RR_W3FRAMES=<file>: the course's frames - its plan) */
    if (getenv("RR_HILLDUMP")) { int k0 = atoi(getenv("RR_HILLDUMP")), k1 = k0 + 40, k; const char *cm = strchr(getenv("RR_HILLDUMP"), ',');   /* (test switch RR_HILLDUMP=<k0>[,<k1>]: each piece's hill (height change) and height) */
        if (cm) k1 = atoi(cm + 1);
        for (k = k0 < 0 ? 0 : k0; k <= k1 && k < g_w3c.n; k++) LOG("hilldump %d: hill %d y %.0f", k, g_w3c.piece[k].halfA.hill, g_w3c.frame ? g_w3c.frame[k].y : 0.0); }
    if (getenv("RR_OBSTDUMP") && g_w3c.nob && g_w3c.obN >= g_w3c.n) { int k0 = atoi(getenv("RR_OBSTDUMP")), k1 = k0 + 120, k, i; const char *cm = strchr(getenv("RR_OBSTDUMP"), ',');   /* (test switch RR_OBSTDUMP=<k0>[,<k1>]:
                                                                                                         the whole course's solid things on those pieces, with A's road edges) */
        if (cm) k1 = atoi(cm + 1);
        for (k = k0 < 0 ? 0 : k0; k <= k1 && k < g_w3c.n; k++) for (i = 0; i < g_w3c.nob[k]; i++) LOG("obstdump: piece %d (layout %d, A %d..%d) at %.2f x %.0f r %.0f", k, g_w3c.piece[k].layout,
            g_w3c.piece[k].halfA.edgeL, g_w3c.piece[k].halfA.edgeR, g_w3c.ob[k][i][0], g_w3c.ob[k][i][1], g_w3c.ob[k][i][2]); }
    if (getenv("RR_W3LOGFIT") && g_w3c.bfit) { int k, s = -1; for (k = 0; k <= g_w3c.n; k++) { int on = k < g_w3c.n && g_w3c.piece[k].layout == 2; if (on && s < 0) s = k; if (!on && s >= 0) { int j, nf = 0; for (j = s; j <= k; j++) nf += g_w3c.bfit[j]; LOG("w3fit split %d..%d: bfit %d of %d", s, k - 1, nf, k - s + 1); s = -1; } } }   /* (test switch RR_W3LOGFIT=1: which splits B was fitted on its own path - C3_FramesB) */
    strcpy(g_w3meshTag, g_w3compiled ? "FIXED MESH" : "DYNAMIC MESH");   /* (user, 2026-11-15: on the segment tracker line, "dynamic mesh" vs "fixed mesh"; dynamic = built on the fly: the live stretch round the camera, W3Live) */
    W3TexAhead(g_w3cb, g_w3nb); W3GpuBatches(g_w3cb, g_w3nb, g_w3b); LtMark("textures");   /* (same order as g_w3cb: W3Live cuts them; the renderer draws the opaque ones first) */
    /* only the compiled race draws this mesh: built on the fly, the live stretch is drawn and this one is data (grass, lamps, casters are found in it) - it went to the graphics card all the
       same (2026-12-25: 240 .. 500 MB, which on the Steam Deck is the game's own memory; and again whole each time a hydrant broke).  Drawn before there is a stretch: sent then (W3Draw) */
    R3_SetStatic(&g_w3r, (const R3Vert *)g_w3c.v, g_w3compiled ? g_w3c.nv : 0);
    if (g_w3compiled) W3SegScan(&g_w3sgS, g_w3c.v, g_w3c.vpiece, g_w3cb, g_w3nb); else g_w3sgS.nb = 0;   /* (W3Cull) */
    {   const char *e = getenv("RR_SECDUMP"); int a0, a1, k, h;   /* (test switch RR_SECDUMP="<from> <to>": both halves' sections of those pieces) */
        if (e && sscanf(e, "%d %d", &a0, &a1) == 2) for (k = a0 < 0 ? 0 : a0; k <= a1 && k < g_w3c.n; k++) for (h = 0; h < 2; h++) { const RoadSection *s = h ? &g_w3c.piece[k].halfB : &g_w3c.piece[k].halfA;
            if (h && g_w3c.piece[k].layout != 2) continue;
            LOG("secdump %d %c layout %d kind %d half %x edge %d %d lane %d %d outer %d %d lanes %d/%d laneLR %x %x shW %d %d shH %d %d prof %d %d pairB %d fitD %.0f", k, h ? 'B' : 'A', g_w3c.piece[k].layout, s->kind, s->half,
                s->edgeL, s->edgeR, s->laneEdgeL, s->laneEdgeR, s->outerL, s->outerR, s->lanesL, s->lanesR, s->laneL, s->laneR, s->shoulderW[0], s->shoulderW[1], s->shoulderH[0], s->shoulderH[1],
                s->profile[1], s->profile[3], g_w3c.pairB ? g_w3c.pairB[k] : -9, g_w3c.frameB ? C3_FitD(&g_w3c, k) : 0.0);
            if (g_w3a.ext && k < g_w3a.next) { const RrcExtra *x = &g_w3a.ext[k];
                LOG("secdump %d %c ext sideKind %d %d walk %d %d gutter %d %d lift %d %d / %d %d road %x %x lane0 %x cell %x %x edge %x %x bld %d %d", k, h ? 'B' : 'A', x->sideKind[h][0], x->sideKind[h][1], x->walk[h][0], x->walk[h][1],
                    x->gutter[h][0], x->gutter[h][1], x->lift[h][0][0], x->lift[h][0][1], x->lift[h][1][0], x->lift[h][1][1], x->road[h][0], x->road[h][1], x->lane[h][0], x->cell[h][0][0], x->cell[h][1][0], x->edge[h][0], x->edge[h][1], x->bld[h][0], x->bld[h][1]); } } }
    memset(&g_w3l, 0, sizeof g_w3l);   /* the live copy: the file's pieces, g_w3c's frames */
    g_w3l.skirts = 1;   /* (the skirts round the camera only: course3d.h C3_Skirt) */
    g_w3l.noGround = g_w3c.noGround;
    g_w3l.bdead = g_w3c.bdead; g_w3l.bfit = g_w3c.bfit; g_w3l.pairA = g_w3c.pairA; g_w3l.pairB = g_w3c.pairB;   /* (shared, g_w3c's) */
    { int k; for (k = 0; k < g_w3pmN; k++) { free(g_w3pm[k].v); free(g_w3pm[k].rt); free(g_w3pm[k].rn); free(g_w3pm[k].rb); } free(g_w3pm); g_w3pm = NULL; g_w3pmN = 0; }   /* (a course loaded: no piece kept from the last - W3LiveBuild) */
    g_w3l.n = g_w3c.n; g_w3l.start = g_w3c.start; g_w3l.finish = g_w3c.finish; g_w3l.L = g_w3c.L; g_w3l.frame = g_w3c.frame; g_w3l.frameB = g_w3c.frameB; g_w3l.fr = g_w3l.frame;
    if ((g_w3l.piece = (RoadPiece *)malloc(sizeof(RoadPiece) * g_w3c.n)) != NULL) memcpy(g_w3l.piece, g_w3c.piece, sizeof(RoadPiece) * g_w3c.n);
    if (g_w3c.frameB && g_w3c.soft) {   /* forks on: the live copy's own frames (C3_SoftFrames), side by side pairing, the game's ring per piece - not on a course
                                                          with the Course Editor's forks (g_w3c.soft 0: B on its own path, C3_FramesB): round the camera B missed the join (its fitted
                                                          path turns and stretches B to meet it), was left out there and its cars stood on the grass - user, 2026-11-23 */
        int n1 = g_w3c.n + 1;
        g_w3l.frame = (C3Frame *)malloc(sizeof(C3Frame) * n1); g_w3l.frameB = (C3Frame *)malloc(sizeof(C3Frame) * n1);
        g_w3l.other = (unsigned char *)calloc(n1, 1); g_w3ring = (unsigned char *)calloc(n1, 1);
        g_w3l.pairA = (int *)malloc(sizeof(int) * n1); g_w3l.pairB = (int *)malloc(sizeof(int) * n1);
        if (g_w3l.frame && g_w3l.frameB && g_w3l.other && g_w3ring && g_w3l.pairA && g_w3l.pairB) {
            memcpy(g_w3l.frame, g_w3c.frame, sizeof(C3Frame) * n1); memcpy(g_w3l.frameB, g_w3c.frameB, sizeof(C3Frame) * n1);
            for (i = 0; i < n1; i++) g_w3l.pairA[i] = g_w3l.pairB[i] = i;
            g_w3l.fr = g_w3l.frame; g_w3l.soft = 1; }
        else { W3FreeSoft(); g_w3l.frame = g_w3c.frame; g_w3l.frameB = g_w3c.frameB; g_w3l.pairA = g_w3c.pairA; g_w3l.pairB = g_w3c.pairB; } }
    g_w3lo = g_w3hi = -1; g_w3lnb = 0; g_w3snb = 0; g_w3livePend = 0; R3_SetLive(&g_w3r, NULL, 0);
    LsStep(900, "Lights, grass and shadows");
    LtMark("live copy"); W3Names(); W3Lamps(); LtMark("lamps"); W3Casters(); LtMark("casters"); W3GrassInit(); LtMark("grass"); W3Hydrants(); LtMark("hydrants");
    LsStep(970, NULL);
    LOG("world3d: %s: %d pieces, %d vertices, %d batches, %d textures", path, g_w3c.n, g_w3c.nv, g_w3nb, g_w3a.ntex);
    if (getenv("RR_W3VHIST")) { static int hv[8200], hf[8200]; int q, z; for (q = 0; q < g_w3c.nv; q++) { int tx = (int)g_w3c.v[q].tex + 1; if (tx < 0 || tx > 8199) tx = 8199; hv[tx]++; }   /* (test: what fills the course's vertices, by picture) */
        for (z = 0; z < 30; z++) { int b = -1; for (q = 0; q < 8200; q++) if (!hf[q] && hv[q] && (b < 0 || hv[q] > hv[b])) b = q; if (b < 0) break; hf[b] = 1; LOG("world3d vhist: %8d %s", hv[b], b == 0 ? "(flat)" : b - 1 < g_w3a.ntex ? g_w3a.tex[b - 1].name : "?"); } }
    if (getenv("RR_W3SUM")) { unsigned long long h = 14695981039346656037ull; const unsigned *q = (const unsigned *)g_w3c.v; size_t j, n = sizeof(C3Vert) / 4 * (size_t)g_w3c.nv; for (j = 0; j < n; j++) h = (h ^ q[j]) * 1099511628211ull;
        for (j = 0; j < (size_t)g_w3c.nv; j++) h = (h ^ (unsigned)g_w3c.vpiece[j]) * 1099511628211ull; unsigned gs = 0; int k; for (k = 0; k < g_grCkN; k++) { int z; for (z = g_grCk[k].first; z < g_grCk[k].first + g_grCk[k].n; z++) { const unsigned *p = (const unsigned *)&g_grBk[z]; unsigned o = 2166136261u + (unsigned)k; int y; for (y = 0; y < (int)(sizeof(W3GrSp) / 4); y++) o = (o ^ p[y]) * 16777619u; gs += o; } }   /* (a piece's tufts in any order) */
        LOG("w3sum %08x%08x lamps %d grass %d tufts %d %08x textures %d %08x", (unsigned)(h >> 32), (unsigned)h, g_w3nlamp, g_w3ngr, g_grBkN, gs, g_w3r.ntex, r3_texSum); }   /* (test switch RR_W3SUM=1: the built course's checksum) */
    if (!g_w3compiled) C3_VFree(&g_w3c);   /* the whole course's mesh: only the lists just made from it are used from here on (the race draws
                                                                    the live stretch) - 240 .. 550 MB of a 32-bit game's 4 GB given back */
    g_w3On = 1; g_w3FadeIn = !getenv("RR_W3FADEIN");   /* (test switch RR_W3FADEIN=1: the game's own fade-in from black, as before) */
    return 1; }

/* the race's fade-in from black: the game brightens its palette over its first frames (from black, after the loading screen), and the 3D ground
   followed it (its textures rebuilt at every step: long frames) while the HD sky did not - black ground under a lit sky (user 2026-12-01 "possible to
   show everything up front").  From the load until the game first sets the course's full palette (or 1000 calls), the course file's full palette is
   shown whatever the game has set (p->e); the game itself still reads back its own (p->g).  The fade-out at the race's end is left alone.
   Called from rrddraw.c P_SetEntries (the primary's palette) and at every scene (GpuSceneBegin). */
static int W3StartHold(void)   /* rrddraw.c Present: the race is up but the game's palette is still all black - it shows nothing yet (its own first frames are
                                   unfinished: no HUD, the clouds' holes black), so the loading screen stays up until its fade-in starts */
{   int i; Pal *p = g_primary ? g_primary->pal : NULL; static int lit;   /* (lit: presents since the palette left black - the first one still has the HD clouds' holes black) */
    if (!p || !g_w3On || !g_w3FadeIn) { lit = 0; return 0; }
    for (i = 0; i < 256; i++) if (p->g[i].peRed | p->g[i].peGreen | p->g[i].peBlue) return ++lit <= 1;
    lit = 0; return 1; }
static void W3StartPal(Pal *p)
{   int i, full = 1; static int calls;
    if (!p || !g_w3On || !g_w3FadeIn || !g_w3a.ntex) { calls = 0; return; }
    for (i = 0; i < 256 && full; i++) { int r = g_w3a.pal[i] & 0xff, g = (g_w3a.pal[i] >> 8) & 0xff, b = (g_w3a.pal[i] >> 16) & 0xff;
        full = abs(p->g[i].peRed - r) <= 2 && abs(p->g[i].peGreen - g) <= 2 && abs(p->g[i].peBlue - b) <= 2; }
    if (getenv("RR_PALLOG")) LOG("W3StartPal: game's entry 100 %d,%d,%d%s", p->g[100].peRed, p->g[100].peGreen, p->g[100].peBlue, full ? " - full, done" : "");
    if (full || ++calls > 1000) { g_w3FadeIn = 0; calls = 0; memcpy(p->e, p->g, sizeof p->e); return; }   /* the fade is over: the game's own from now */
    for (i = 0; i < 256; i++) { p->e[i].peRed = (BYTE)(g_w3a.pal[i] & 0xff); p->e[i].peGreen = (BYTE)((g_w3a.pal[i] >> 8) & 0xff); p->e[i].peBlue = (BYTE)((g_w3a.pal[i] >> 16) & 0xff); } }

/* where the game really is in the course file.  The file numbers the pieces along A; a rider who takes B travels B's own length (Sierra 20 pieces
   shorter, Peninsula 16, Pacific Highway 20 longer), so after the join (Highway: already on B) the game's road positions are off from the file's
   piece numbers by the difference, for the rest of the race.  Each frame the game's ring pieces from the camera on are matched against the file's
   (curve + hill; on B the game builds B as single pieces = the file's half B) and g_w3off (pieces) is kept / re-found; the camera's view position
   and the ring's back are moved by it, so everything that maps road positions to file pieces follows */
static int W3Eq(const RoadSection *a, const RoadSection *b) { return a->curve == b->curve && a->hill == b->hill; }
static int W3LiveMatch(const RoadPiece *lp, const RoadPiece *p, int k, int b)   /* b = 0: A's road (A is numbered as in the file), 1: B's road; -1 = not comparable */
{   if (!b) return lp->layout == 2 ? p->layout == 2 && W3Eq(&lp->halfA, &p->halfA) : W3Eq(&lp->halfA, &p->halfA);
    if (p->layout != 2 || (g_w3c.bdead && g_w3c.bdead[k])) return -1;   /* (past B's end) */
    return W3Eq(lp->layout == 2 ? &lp->halfB : &lp->halfA, &p->halfB); }   /* (on B the game builds B as single pieces) */
static int W3OffScore(int o, int kr, int i0, int cnt, int b)   /* pieces matched with offset o (-1 = a mismatch) */
{   int i, m = 0;
    for (i = i0; i < i0 + cnt && i < RRW_LIVE; i++) { const RoadPiece *lp = (const RoadPiece *)g_w3cam.ring[i]; int k = kr + i + o, r;
        if (!lp || k < 0 || k >= g_w3c.n) continue;
        if ((r = W3LiveMatch(lp, &g_w3c.piece[k], k, b)) < 0) continue;
        if (!r) return -1;
        m++; }
    return m; }
static int W3Refind(int *off, int kr, int i0, int b)   /* keep (no mismatch, a few pieces agree) or re-find (12 agree) the offset of road b; 0 = no match */
{   int d, o;
    if (W3OffScore(*off, kr, i0, 24, b) >= 2) return 1;
    if (b) { int i, c = 0; for (i = i0; i < i0 + 24 && i < RRW_LIVE; i++) { const RoadPiece *lp = (const RoadPiece *)g_w3cam.ring[i]; int k = kr + i + *off;   /* (B's last pieces in view:
            fewer than 12 to compare - kept, not looked for; looked for, the only 12 that matched lay back in B (an editor's fork: B straight, as A, near its ends), the camera
            thrown back there over and over, the rider never past the join) */
            if (lp && k >= 0 && k < g_w3c.n && W3LiveMatch(lp, &g_w3c.piece[k], k, b) >= 0) c++; }
        if (c < 12) return 1; }
    for (d = 1; d <= 64; d++) for (o = *off - d; o <= *off + d; o += 2 * d)
        if (W3OffScore(o, kr, i0, 24, b) >= 12) { LOG("world3d: road %c of the game is %d pieces off the file at piece %d (was %d)", 'A' + b, o, kr + i0 + o, *off); *off = o; return 1; }
    return 0; }
static void W3Track(void)
{   int kr = (g_w3cam.ringBack - g_w3Piece0) >> 8, kc = (g_w3cam.viewPos - g_w3Piece0) >> 8, i0 = kc - kr, useB = 0, k;
    if (i0 < 0) i0 = 0;
    if (i0 > RRW_LIVE - 24) i0 = RRW_LIVE - 24;
    W3Refind(&g_w3off, kr, i0, 0);
    if (g_w3cam.half) {   /* the camera on B: B's own numbering while B lasts (it differs from A's near the join when B is shorter / longer) */
        if (W3Refind(&g_w3offB, kr, i0, 1)) { k = kc + g_w3offB; useB = k >= 0 && k < g_w3c.n && g_w3c.piece[k].layout == 2 && !(g_w3c.bdead && g_w3c.bdead[k]); } }
    else g_w3offB = g_w3off;
    g_w3camB = useB; g_w3cam.viewPos += (useB ? g_w3offB : g_w3off) << 8; g_w3cam.ringBack += g_w3off << 8;
    if (getenv("RR_W3LOGT")) { static int nt; if ((++nt % atoi(getenv("RR_W3LOGT"))) == 0) LOG("w3track %d: view piece %d (game %d) offA %d offB %d camB %d half %d", nt, (g_w3cam.viewPos - g_w3Piece0) >> 8, kc, g_w3off, g_w3offB, g_w3camB, g_w3cam.half); } }   /* test switch RR_W3LOGT=<k> */

__declspec(dllexport) void __stdcall RR_World3DFrame(const RrWorld3DCam *c)
{   static unsigned n;
    if (!c || !g_w3On) return;
    g_w3cam = *c; g_w3HaveCam = 1;
    g_pfPiece = (int)(c->viewPos - g_w3Piece0) >> 8;   /* (RR_FRAMELOG: each frame's piece) */
    W3Track();
    ++n;
    if (getenv("RR_W3LOG") && (n % 150 == 0 || (getenv("RR_W3LOGN") && n % atoi(getenv("RR_W3LOGN")) == 0))) {   /* test switch: the game's camera every 150 frames (RR_W3LOGN=<k>: every k) */
        int k = (c->viewPos - g_w3Piece0) >> 8; const RoadSection *a = (k >= 0 && k < g_w3c.n) ? &g_w3c.piece[k].halfA : NULL;
        LOG("world3d cam %u: view %x (piece %d + %d/256) camX %d camY %d half %d centre %d horizon %d frame %dx%d; piece curve %d hill %d edges %d %d",
            n, c->viewPos, k, c->viewPos & 0xff, c->camX, c->camY, c->half, c->centreX, c->horizonY, c->frameW, c->frameH,
            a ? a->curve : 0, a ? a->hill : 0, a ? a->edgeL : 0, a ? a->edgeR : 0); } }

static void WxSound(int kind, float v);   /* weather.inc */
static void W3BloodClear(void);   /* below */
static void LwRoll(void);   /* weather.inc: weather by level rolled again after every race */
static void W3RaceEnd(void) { LwRoll(); g_w3On = 0; g_w3HaveCam = 0; WxSound(0, 0); W3BloodClear(); }
static int g_w3ns;   /* sprites this scene (below) */
static int g_w3InTunnel;   /* the camera is under a roof (a tunnel piece): no rain / snow falls there (weather.inc WxParticles) */
static void W3SceneBegin(void) { g_w3ns = 0; }

/* ---- the polygons the game still draws (riders, traffic, pedestrians, shadows) go into the 3D pass at the depth of the view segment they were queued
   in (RrGpuQuad.depth; the segment's near edge, so a sprite never sinks into the road under it), in the game's order, depth-tested against the world:
   whatever stands in front of them in 3D (a building on a curve) hides them ---- */
typedef struct W3Spr { float x[4], y[4], u[4], v[4]; SDL_Texture *t; unsigned rgba; float depth, objDepth; double dObj;
                       int kind; float yaw, lat; unsigned id; const GpuTex *tx; char name[8]; unsigned oflags; float xdrop, tyu, tyv, whu, whv; SDL_Texture *mk; char kat; } W3Spr;   /* kind .. oflags: RrGpuQuad.objKind .. objFlags;
                                                                    mk: a masked overlay's mask (hdrider.inc HrOccluder: drawn only where its alpha is set - vertex alpha 226, render3d.h) */
static W3Spr *g_w3s; static int g_w3scap;
static int g_w3NoShadow;   /* test switch RR_W3NOSHADOW=1: the game's own rider shadows (W3Sprites) */
static int W3IsGameShadow(const W3Spr *s)   /* a polygon of the game's own shadow under a bike: queued by its shadow pass (RrGpuQuad.objFlags RRQ_SHADOW, rider_sprites.c) -
                                              all of them left out, the 3D world casts the riders' shadows itself (user, 2026-11-15: no more guessing them by shape) */
{   return (s->oflags & RRQ_SHADOW) != 0; }
/* the player's brake light: on only while the brake is held (RrGpuQuad.objFlags RRQ_BRAKE) - not from the bike slowing down, which a bump or a punch
   from another rider does too (user, 2026-11-15) */
static float W3PlayerBrake(unsigned id)
{   int j; for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == id && (g_w3s[j].oflags & RRQ_BRAKE)) return 1.0f;
    return 0.0f; }
/* test switch RR_W3LENSDUMP=<dir>: every distinct picture of the player's rider once, as lens_<n>_<hash>_<w>x<h>_<what>.bmp - the picture in the colours it is
   drawn in, with the brake light lens where the sprites pass puts it (pick: the red spot used, -1 = both, -2 = none in this picture; lens size as a share of
   the picture's width, as of the bike's), red spots not used outlined yellow.  what: lamp / nolamp / shadow */
static void W3LensDump(const W3Spr *t, const W3Red *rd, int pick, int shadow)
{   static DWORD seen[4096]; static int ns, nf; const char *dir = getenv("RR_W3LENSDUMP"); const GpuTex *tx = t->tx; PALETTEENTRY tp[256]; const PALETTEENTRY *pe;
    char fn[MAX_PATH]; FILE *o; BITMAPFILEHEADER bh; BITMAPINFOHEADER ih; DWORD *px; int i, x, y, w, h, e;
    if (!dir || !tx || !tx->bits || !g_primary || !g_primary->pal) return;
    for (i = 0; i < ns; i++) if (seen[i] == tx->hash) return;
    if (ns < 4096) seen[ns++] = tx->hash;
    w = tx->w; h = tx->h; pe = g_cdPal ? g_cdPal : g_primary->pal->e;
    if (tx->key & 2) { const DWORD *lut = RcTrueLut(); if (lut) { for (i = 0; i < 256; i++) { tp[i].peRed = (BYTE)(lut[i] >> 16); tp[i].peGreen = (BYTE)(lut[i] >> 8); tp[i].peBlue = (BYTE)lut[i]; } pe = tp; } }
    if (!(px = (DWORD *)malloc((size_t)w * h * 4))) return;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int p = tx->bits[y * (tx->pitch ? tx->pitch : tx->w) + x];
        px[y * w + x] = !p ? 0x404850u : ((DWORD)pe[p].peRed << 16) | ((DWORD)pe[p].peGreen << 8) | pe[p].peBlue; }
    if (tx->rspr >= 0 && tx->rspr < RL_SPRITES) { const RlLamp *L = &g_rlLamp[tx->rspr];   /* a rider sprite: its hardcoded lamp pixels, as drawn */
        if (pick != -2) for (y = 0; y < L->h; y++) for (x = 0; x < L->w; x++) if (g_rlRows[L->row + y] >> x & 1 && L->x + x < w && L->y + y < h) px[(L->y + y) * w + L->x + x] = 0xff2010u;
        rd = NULL; }
    for (e = 0; rd && e < rd->n; e++) {   /* the lens: a filled red rectangle (as drawn: 0.17 x 0.075 of the width, 0.6 of that for twin lamps), the others an outline */
        int on = pick == -1 || pick == e, cx = (int)(rd->u[e] * w), cy = (int)(rd->v[e] * h); float sc = pick == -1 ? 0.6f : 1.0f;
        int rx = (int)(w * 0.17f * sc + 0.5f), ry = (int)(w * 0.075f + 0.5f); if (rx < 1) rx = 1; if (ry < 1) ry = 1;
        for (y = cy - ry; y <= cy + ry; y++) for (x = cx - rx; x <= cx + rx; x++) { int edge = y == cy - ry || y == cy + ry || x == cx - rx || x == cx + rx;
            if (x < 0 || y < 0 || x >= w || y >= h) continue;
            if (on) px[y * w + x] = edge ? 0xffffffu : (y == cy ? 0xffd0c0u : 0xff2010u); else if (edge) px[y * w + x] = 0xffff00u; } }
    _snprintf(fn, sizeof fn, "%s\\lens_%04d_%08lx_%dx%d_%s.bmp", dir, nf++, (unsigned long)tx->hash, w, h, shadow ? "shadow" : pick == -2 ? "nolamp" : "lamp"); fn[sizeof fn - 1] = 0;
    if ((o = fopen(fn, "wb")) != NULL) {
        memset(&bh, 0, sizeof bh); memset(&ih, 0, sizeof ih); bh.bfType = 0x4d42; bh.bfOffBits = sizeof bh + sizeof ih; bh.bfSize = bh.bfOffBits + w * h * 4;
        ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = -h; ih.biPlanes = 1; ih.biBitCount = 32;
        fwrite(&bh, sizeof bh, 1, o); fwrite(&ih, sizeof ih, 1, o); fwrite(px, 4, (size_t)w * h, o); fclose(o); }
    free(px); }
static void WpSeePlayer(const GpuTex *tx);   /* weapons.inc */
static int W3Sprite(const RrGpuQuad *q, const GpuTex *tx)
{   W3Spr *s; int k;
    if (!g_w3On || q->depth < 0) return 0;
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *n = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!n) return 0; g_w3s = n; g_w3scap = nc; }
    s = &g_w3s[g_w3ns++];
    for (k = 0; k < 4; k++) { s->x[k] = q->x[k]; s->y[k] = q->y[k]; s->u[k] = tx ? q->u[k] / tx->w : 0; s->v[k] = tx ? q->v[k] / tx->h : 0; }
    s->t = tx ? tx->lv[0] : NULL; s->depth = q->depth; s->objDepth = q->objDepth; s->rgba = 0xffffffffu; s->mk = NULL;
    s->kat = q->objKind == RRO_RIDER && q->riderRow == 15 && WpClubSprite(q->riderSprite);   /* (an assassin swinging his katana: W3KatFront) */
    s->kind = q->objDepth >= 0 ? q->objKind : RRO_NONE; s->yaw = q->objYaw; s->lat = q->objLat; s->id = q->objId; s->tx = tx; memcpy(s->name, q->name, sizeof s->name); s->oflags = q->objFlags; s->xdrop = g_hrXDrop; g_hrXDrop = 0; s->tyu = g_hrTyU; s->tyv = g_hrTyV; g_hrTyU = -1; s->whu = g_hrWhU; s->whv = g_hrWhV; g_hrWhU = -1;
    if (s->kind == RRO_PLAYER) WpSeePlayer(tx);   /* (weapons.inc: test log) */    if (!tx) { PALETTEENTRY c; memset(&c, 0, sizeof c); if (g_primary && g_primary->pal) c = g_primary->pal->e[q->colour & 255];
        s->rgba = 0xff000000u | ((unsigned)c.peBlue << 16) | ((unsigned)c.peGreen << 8) | c.peRed; }
    return 1; }
/* the road ahead on screen this frame (W3Draw): every 1/8 segment from the eye, the frame row of the road's middle and its distance.  The game places
   its sprites with its own projection, which squeezes the distance (things further out are drawn lower / larger than true 3D would place them at that
   depth), so a sprite at its segment's depth would sink into the 3D road under it: it is put no further than the road at its lowest screen row */
enum { W3_ROWS = 33 * 8 };
static float g_w3rowY[W3_ROWS], g_w3rowD[W3_ROWS]; static int g_w3nrow;
static double W3RoadDistAt(double ybottom)
{   int j;
    for (j = 0; j < g_w3nrow; j++) if (g_w3rowD[j] > 0 && g_w3rowY[j] <= ybottom) return g_w3rowD[j];
    return 1e30; }
/* the frames of the carriageway the view follows (RrWorld3DCam.half: B has its own, C3_FramesB) - the game's camera and projection are relative to it */
static const C3Frame *W3Fr(void) { return g_w3camB && g_w3c.frameB ? g_w3c.frameB : g_w3c.frame; }
/* the path of the road an object is on (its lateral is that road's): on a split piece its own carriageway's (RrGpuQuad.objFlags RRQ_SPLIT / RRQ_ONB), else the camera's.
   The lights, tracks, blood, spray of an object on the other road than the camera were placed on the camera's road by the object's lateral - beside it, by the gap between
   the roads (user 2026-12-18 "can you double check all lateral handling please for all forks"); RR_OLDSPRFR=1 the camera's as before */
static const C3Frame *W3SprFr(unsigned oflags)
{   static int old = -1; if (old < 0) old = getenv("RR_OLDSPRFR") != NULL;
    if (old || !(oflags & RRQ_SPLIT) || !g_w3c.frameB) return W3Fr();
    return (oflags & RRQ_ONB) ? g_w3c.frameB : g_w3c.frame; }   /* (on B: the precomputed B path, course3d.h C3_FramesB) */
/* a point of the road as C3_PointF, on a smooth curve through the pieces' ends (Catmull-Rom; *hd its heading there) - C3_PointF's straight pieces kink at every end,
   up to 8 degrees on a sharp bend, and the camera and the player's bike, on the road at two places, kinked at different times: the bike jolted across the picture
   (user, 2026-11-19: "on extreme turns the shakes are pretty bad, why are we shaking at all?").  Off the drawn road by a few units at most */
static void W3SmoothPt(const C3Frame *F, double p, double u, double h, float *out, double *hd)
{   int n = g_w3c.n, k = (int)floor(p), i, kk[4]; double f, x[4], y[4], z[4], f2, f3, a, b, c, d, da, db, dc, dd, X, Y, Z, DX, DZ, th;
    if (k < 0) k = 0; if (k >= n) k = n - 1; f = p - k;
    for (i = 0; i < 4; i++) { kk[i] = k - 1 + i; if (kk[i] < 0) kk[i] = 0; if (kk[i] > n) kk[i] = n; x[i] = F[kk[i]].x; y[i] = F[kk[i]].y; z[i] = F[kk[i]].z; }
    f2 = f * f; f3 = f2 * f;
    a = -0.5 * f3 + f2 - 0.5 * f; b = 1.5 * f3 - 2.5 * f2 + 1; c = -1.5 * f3 + 2 * f2 + 0.5 * f; d = 0.5 * f3 - 0.5 * f2;
    da = -1.5 * f2 + 2 * f - 0.5; db = 4.5 * f2 - 5 * f; dc = -4.5 * f2 + 4 * f + 0.5; dd = 1.5 * f2 - f;
    X = a * x[0] + b * x[1] + c * x[2] + d * x[3]; Y = a * y[0] + b * y[1] + c * y[2] + d * y[3]; Z = a * z[0] + b * z[1] + c * z[2] + d * z[3];
    DX = da * x[0] + db * x[1] + dc * x[2] + dd * x[3]; DZ = da * z[0] + db * z[1] + dc * z[2] + dd * z[3];
    th = (DX * DX + DZ * DZ > 1e-6) ? atan2(DX, DZ) : F[k].heading;
    out[0] = (float)(X + u * cos(th)); out[1] = (float)(Y + h); out[2] = (float)(Z - u * sin(th)); if (hd) *hd = th; }
static double W3MidB(double q)   /* the middle of carriageway B's surface, in its own lateral coordinates */
{   int k = (int)floor(q); const RoadSection *b;
    if (k < 0) k = 0; if (k >= g_w3c.n) k = g_w3c.n - 1;
    b = g_w3c.piece[k].layout == 2 ? &g_w3c.piece[k].halfB : &g_w3c.piece[k].halfA;
    return (b->edgeL + b->edgeR) * 0.5; }

/* the original's projection at depth D (segments) from the view segments' lane records (RrWorld3DCam.seg): screen x of lateral 0, road surface y and
   pixels per lateral unit, in frame pixels; 1 / scale (~ distance) and the screen positions interpolated linearly between segments */
static int W3OrigAt(double D, double *cx, double *ry, double *s)
{   int i, n = g_w3cam.nSeg; double ppu = (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1) / 65536.0, d0, d1, t, i0, i1;
    if (n < 2) return 0;
    for (i = 0; i + 2 < n && g_w3cam.seg[i + 1].depth / 256.0 < D; i++) {}
    d0 = g_w3cam.seg[i].depth / 256.0; d1 = g_w3cam.seg[i + 1].depth / 256.0;
    if (d1 <= d0 || g_w3cam.seg[i].s <= 0 || g_w3cam.seg[i + 1].s <= 0) return 0;
    t = (D - d0) / (d1 - d0);
    i0 = 1.0 / g_w3cam.seg[i].s; i1 = 1.0 / g_w3cam.seg[i + 1].s;
    if (i0 + (i1 - i0) * t <= 0) return 0;
    *s = ppu / (i0 + (i1 - i0) * t);
    /* the road's centre and height between the rows: interpolated in road units (screen offset / scale), not on the screen - a straight screen line
       between two rows is no line on the road; near the eye, on a bend, that put a rider up to ~90 units beside where the game has him, a sway
       growing over each segment and snapping back at the next (user: "the bike is swaying left and right ... on certain stretches") */
    { static int old = -1; if (old < 0) old = getenv("RR_W3OLDMAP") != NULL;   /* (test switch RR_W3OLDMAP=1: the old on-screen interpolation, for comparison) */
      if (old) { *cx = ppu * (g_w3cam.seg[i].cx + (g_w3cam.seg[i + 1].cx - g_w3cam.seg[i].cx) * t); *ry = ppu * (g_w3cam.seg[i].ry + (g_w3cam.seg[i + 1].ry - g_w3cam.seg[i].ry) * t); return *s > 0; } }
    *cx = (g_w3cam.seg[i].cx * i0 + (g_w3cam.seg[i + 1].cx * i1 - g_w3cam.seg[i].cx * i0) * t) * *s;
    *ry = (g_w3cam.seg[i].ry * i0 + (g_w3cam.seg[i + 1].ry * i1 - g_w3cam.seg[i].ry * i0) * t) * *s;
    return *s > 0; }

/* the player's bike across the road: as far from the game's as the smoothed camera is from the game's camera (the camera code below) - the camera smoothed alone,
   the bike drawn where the game has it, the bike ran ahead of the camera as it slid out in a bend and swung back on the screen as the camera caught up
   (user, 2026-11-19: "why is the bike zig zagging so dramatically while the camera is following a turn") */
static double g_w3bikeOff, g_w3bikeDx, g_w3shadowDx;   /* (g_w3bikeDx, g_w3shadowDx: W3Place) */
static double g_w3capDy;   /* how far the camera's height band (W3Draw) moved the eye up this frame, in world units - the objects the game places itself (near the
                              camera, W3Place) down the screen with it */
/* the view this frame (the camera code): eye x, z, heading, its lateral and piece position - the player's bike is placed straight ahead of it, across by its lateral
   only, not round the road's bend (user, 2026-11-20: "the bike is definitely not drifting smoothly can you try disable this first just so i can see whats going on") -
   test switch RR_W3BIKECURVE=1: on the road's curve one piece ahead */
static double g_w3view[5];
/* the player's lateral (W3Spr.lat) usable as its place on the road followed: on a fork's B (the view on B) the game's own projection of the bike is from A's centre line -
   up to ~18000 off - but its lateral is B's, as its camera's (camX ~ 0.75 x lat).  The old test (the projection within 60 of the lateral) failed there all along B, and the
   bike was drawn where the game's 2D picture had it: whole-pixel steps through every bend, 10..30 pixels a frame - user, 2026-12-09 "Fork B: The bike kept moving about
   strafing randomly left and right" (and note 1678 "seems the player is strafing on the road here?") */
static int W3BikeLatOk(double lat) { return g_w3camB && fabs(g_w3cam.camX - lat) < 1500; }
/* the game on a Course Editor fork's B builds B alone (its view has no A pieces there), so it never queues the cars and riders on A's split pieces - near the join, where
   the 3D view shows A beside B, an oncoming car vanished as it drove off the joined road into A's split (user note 2026-12-14 City 3262 "car just vanished here").
   RR_OtherHalfShown(rel) = 1: the game queues an object on A at road position camera + rel (24.8) anyway (system\object_list.c) - it is placed on A by W3MapObj.
   Test switch RR_NOOTHERHALF=1: never */
__declspec(dllexport) int __stdcall RR_OtherHalfShown(int rel)
{   static int off = -1; int k;
    if (off < 0) off = getenv("RR_NOOTHERHALF") != NULL;
    if (off || !g_w3On || !g_w3camB || !g_w3c.frameB || !g_w3l.piece || g_vwHold) return 0;
    k = (int)floor((g_w3cam.viewPos - g_w3Piece0) / 256.0 + rel / 256.0);
    if (k < 0 || k >= g_w3c.n - 1 || k < g_w3lo || k >= g_w3hi || k >= g_w3l.n || g_w3c.piece[k].layout != 2 || !W3EdFork(k)) return 0;
    return !C3_HideHalf(&g_w3l, k, 0); }
/* an object's polygons (RrGpuQuad.objDepth): every vertex from the game's projection at the object's depth (lateral U, height H over the road there)
   to the same point of the true-3D course, so riders and cars stand on the 3D road, hidden by a crest or a building like the world */
static double g_w3plQ = -1, g_w3plU; static unsigned long g_w3plFr;   /* (where the player's bike was drawn: its piece and lateral, and the frame - the hitboxes' bike column, W3ObstShow) */
static int g_w3mapOther;   /* (W3MapObj: the object it placed is on the other fork road than the camera's) */
/* a bike off the road's edge (the player, the riders, the cops): how far the 3D ground there stands over the road the game rides on - a raised footpath, a boardwalk, a verge - 0 .. 80
   units (more: W3MapObj lifts it itself); up the kerb over the 36 units about it (user 2026-12-27 "this is a raised surface but the bike doesnt seem to get raised when on it").  All of an
   object's polygons alike: from its lateral.  Test switch RR_NOWALKLIFT=1: as before */
static double W3WalkLift(const W3Spr *s, double vp)
{   static int off = -1; double q = vp + s->objDepth - 1.0, f, g = 0; int k = (int)floor(q), h, i; C3Course *c; const RoadSection *sc; C3Row r0, r1;
    if (off < 0) off = getenv("RR_NOWALKLIFT") != NULL;
    if (off || (s->kind != RRO_PLAYER && s->kind != RRO_RIDER && s->kind != RRO_COP) || s->objDepth < 0 || k < 0 || k >= g_w3c.n - 1) return 0;
    c = (g_w3l.piece && k >= g_w3lo && k < g_w3hi && k < g_w3l.n - 1) ? &g_w3l : &g_w3c;
    h = c->piece[k].layout == 2 && ((s->oflags & RRQ_SPLIT) ? (s->oflags & RRQ_ONB) != 0 : g_w3camB != 0); sc = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    if (sc->kind != SEC_OPEN && sc->kind != SEC_PROFILE) return 0;
    if (s->lat > (sc->laneEdgeL > sc->edgeL ? sc->laneEdgeL : sc->edgeL) + 20 && s->lat < (sc->laneEdgeR < sc->edgeR ? sc->laneEdgeR : sc->edgeR) - 20) return 0;   /* (on the road) */
    f = q - k; C3_GroundRows(c, k, h, &r0, &r1);
    for (i = -3; i <= 3; i++) { double x = s->lat + i * 6.0, y = C3_RowHeight(&r0, x) * (1 - f) + C3_RowHeight(&r1, x) * f; g += y < 0 ? 0 : y > 80 ? 80 : y; }
    return g / 7; }
static int W3MapObj(const W3Spr *s, int w, int h, const float *m, double vp, float *ox, float *oy, double *dist)
{   double cx, ry, sc, q = vp + s->objDepth - 1.0, dmin = 1e30, U[4], H[4], lift = 0; int k; unsigned of = s->oflags;   /* (of: its road - kept on its fork road below) */
    g_w3mapOther = 0;
    if (!W3OrigAt(s->objDepth, &cx, &ry, &sc)) return 0;
    for (k = 0; k < 4; k++) { U[k] = (s->x[k] - cx) / sc; H[k] = (ry - s->y[k]) / sc; }
    if ((s->kind == RRO_CAR || s->kind == RRO_RIDER || s->kind == RRO_COP) && s->id) {   /* an object kept on its fork road while the 3D course is still split there: the game's split
        ends a piece or so before the course's (and starts after it) - on the one road the game had it on the camera's road: A's riders at fork 2's join pulled across onto B
        through the rail between them (user, 2026-12-13 "when the bikes start to leave the 2nd fork A in the joiner they dont care about the safety barrier there (From the Fork B
        perspective)"), B's cars onto A where the fork starts ("i can see cars get pulled from fork b at the start of it") - its last road (within 4 pieces of where it was seen
        on it).  Test switches: RR_OLDSPLIT=1 as before; RR_W3FLIPLOG=1 an object's road changed (0 one road, 1 A, 2 B) */
        static int fl = -1, old = -1; static struct { unsigned id; int rd; double q, lat; } wf[64]; int i, fr = -1, kp = (int)floor(q), rd = !(of & RRQ_SPLIT) ? 0 : (of & RRQ_ONB) ? 2 : 1;
        if (fl < 0) { fl = getenv("RR_W3FLIPLOG") != NULL; old = getenv("RR_OLDSPLIT") != NULL; }
        for (i = 0; i < 64; i++) { if (wf[i].id == s->id) break; if (!wf[i].id && fr < 0) fr = i; }
        if (i < 64) {
            if (!rd && !old && wf[i].rd && fabs(q - wf[i].q) < 4 && kp >= 0 && kp < g_w3c.n - 1 && g_w3c.frameB && W3EdFork(kp)) {
                of |= RRQ_SPLIT | (wf[i].rd == 2 ? RRQ_ONB : 0); wf[i].q = q; wf[i].lat = s->lat; i = -1; }   /* (kept: its record as it was) */
            else if (fl && wf[i].rd != rd) LOG("w3flip id %08x kind %d q %.2f -> %.2f lat %.0f -> %.0f road %d -> %d vp %.2f camB %d", s->id, s->kind, wf[i].q, q, wf[i].lat, s->lat, wf[i].rd, rd, vp, g_w3camB); }
        else if (fr >= 0) i = fr; else i = (int)(s->id % 64);
        if (i >= 0) { wf[i].id = s->id; wf[i].rd = rd; wf[i].q = q; wf[i].lat = s->lat; }
        if (!rd && !old && !(of & RRQ_SPLIT) && kp >= 0 && kp < g_w3c.n - 1 && g_w3c.frameB && W3EdFork(kp))   /* the course split here, the game not yet (where a fork starts): on
            the road of its side of the split at once - it was drawn along the camera's road, then jumped across onto B's (user 2026-12-13 "i saw a car transport from left to right
            at the start of the fork") */
            of |= RRQ_SPLIT | (s->lat > g_w3c.piece[kp].halfA.edgeR ? RRQ_ONB : 0); }
    if ((of & RRQ_SPLIT) && s->kind == RRO_CAR) {   /* a car flagged for one road but out of its lanes and in the other's (one lateral reference for both, B's edges
           in A's terms): on the road its lateral is in - one of A's, in its lane at 125, stood in B's wall beside B's road (user note 2026-12-19 City 2998 "i saw this car
           on fork A but then all of a sudden appeared in Fork B in the wall"); RR_OLDCARROAD=1 as flagged */
        static int old = -1; int kp = (int)floor(q); if (old < 0) old = getenv("RR_OLDCARROAD") != NULL;
        if (!old && kp >= 0 && kp < g_w3c.n && g_w3c.piece[kp].layout == 2) { const RoadSection *A = &g_w3c.piece[kp].halfA, *B = &g_w3c.piece[kp].halfB; unsigned o0 = of;
            if ((of & RRQ_ONB) && (s->lat < B->edgeL - 40 || s->lat > B->edgeR + 40) && s->lat > A->edgeL && s->lat < A->edgeR) of &= ~RRQ_ONB;
            else if (!(of & RRQ_ONB) && (s->lat < A->edgeL - 40 || s->lat > A->edgeR + 40) && s->lat > B->edgeL && s->lat < B->edgeR) of |= RRQ_ONB;
            if (of != o0) { static int n; if (n++ < 40) LOG("w3carroad id %08x q %.2f lat %.0f: road %d -> %d (A %d..%d, B %d..%d)", s->id, q, s->lat, (o0 & RRQ_ONB) ? 2 : 1, (of & RRQ_ONB) ? 2 : 1, A->edgeL, A->edgeR, B->edgeL, B->edgeR); } } }
    {   static int ol = -2; static struct { unsigned id; unsigned long fr; } wo[64];   /* (test switch RR_W3OBJLOG="<from> <to>": every car / rider / cop drawn there, every 6th frame - its road, lateral, U) */
        static double o0, o1;
        if (ol == -2) { const char *e = getenv("RR_W3OBJLOG"); ol = e && sscanf(e, "%lf %lf", &o0, &o1) == 2; }
        if (ol > 0 && s->id && q >= o0 && q < o1 && !(g_frame % 6) && (s->kind == RRO_CAR || s->kind == RRO_RIDER || s->kind == RRO_COP || s->kind == RRO_PLAYER || (s->kind == RRO_NONE && (s->oflags & RRQ_SPLIT)))) { int i = (int)(s->id % 64);
            if (wo[i].id != s->id || wo[i].fr != g_frame) { wo[i].id = s->id; wo[i].fr = g_frame;
            {   int kp2 = (int)floor(q); double e0 = 0, e1 = 0; if (kp2 >= 0 && kp2 < g_w3c.n) { const RoadSection *sc = (of & RRQ_ONB) && g_w3c.piece[kp2].layout == 2 ? &g_w3c.piece[kp2].halfB : &g_w3c.piece[kp2].halfA; e0 = sc->edgeL; e1 = sc->edgeR; }
                LOG("w3obj f %lu id %08x kind %d q %.2f lat %.0f U %.0f road %d (game %d) vp %.2f camB %d camX %d edges %.0f %.0f '%.8s'", (unsigned long)g_frame, s->id, s->kind, q, s->lat, (U[0] + U[1] + U[2] + U[3]) / 4,
                    !(of & RRQ_SPLIT) ? 0 : (of & RRQ_ONB) ? 2 : 1, !(s->oflags & RRQ_SPLIT) ? 0 : (s->oflags & RRQ_ONB) ? 2 : 1, vp, g_w3camB, g_w3cam.camX, e0, e1, s->name); } } } }
    if (s->kind == RRO_PLAYER) { double mu = (U[0] + U[1] + U[2] + U[3]) / 4; if (fabs(s->lat - mu) < 60 || W3BikeLatOk(s->lat)) for (k = 0; k < 4; k++) U[k] += s->lat - mu; for (k = 0; k < 4; k++) U[k] += g_w3bikeOff; }   /* (W3BikeLatOk:
                                                       on a fork's B the game's projection is from A's centre - up to ~18000 off - but its lateral is B's own, as its camera's) */   /* (near it only: on a split road's B
                                                       the game's lateral can be from A's centre) */   /* (the player: across the road where the game has it
                                                       (its lateral) - from the game's whole-pixel projection, its scale rising and falling with each piece, the bike shook a unit or two
                                                       every frame: user, 2026-11-19 "the player bike is abit awkward it wobbles around") */
    if ((of & RRQ_SPLIT) && (s->kind == RRO_CAR || s->kind == RRO_RIDER || s->kind == RRO_COP || s->kind == RRO_NONE)) {   /* on either road of a
           Course Editor fork: on ITS path, at its own place across it (the game's picture of it is placed by the game's offsets - wrong there, course3d.h C3_EdForkFix -
           on B even the camera's own road's objects: user, 2026-11-23 "the bikes ... some major artificial magnet pulling them too far right";
           cars on the other road stood on the grass beside this one - user, 2026-11-23 "cars materialising ... from the right to the left") - its shape kept */
        int kp = (int)floor(q), ob = (of & RRQ_ONB) != 0, kf = 0; double mu = 0, g;
        g_w3mapOther = ob != (g_w3camB != 0);
        {   static int lc = -1, nlc; if (lc < 0) lc = getenv("RR_W3LOGCAR") ? atoi(getenv("RR_W3LOGCAR")) : 0;   /* (test switch RR_W3LOGCAR=<piece>: split-road objects mapped within 40 pieces on) */
            if (lc && kp >= lc && kp < lc + 40 && nlc < 400 && s->kind == RRO_CAR) { float pa[3] = { 0 }, pb[3] = { 0 }; nlc++;
                if (g_w3c.frameB && W3EdFork(kp)) { C3_PointF(&g_w3c, g_w3c.frame, q, s->lat, 0, pa); C3_PointF(&g_w3c, g_w3c.frameB, q, s->lat, 0, pb); }   /* (where it is on A's / B's frame, and the eye) */
                LOG("w3car q %.2f kind %d onB %d edfork %d lat %.0f vp %.2f camB %d '%.8s' | onA %.0f %.0f onB %.0f %.0f eye %.0f %.0f | A x %.0f z %.0f B x %.0f z %.0f", q, s->kind, ob, W3EdFork(kp), s->lat, vp, g_w3camB, s->name,
                    pa[0], pa[2], pb[0], pb[2], g_w3view[0], g_w3view[1],
                g_w3c.frame[kp].x, g_w3c.frame[kp].z, g_w3c.frameB ? g_w3c.frameB[kp].x : 0.0, g_w3c.frameB ? g_w3c.frameB[kp].z : 0.0); } }
        if (kp >= 0 && kp < g_w3c.n - 1 && W3EdFork(kp) && g_w3c.frameB && !g_vwHold && g_w3l.piece && kp >= g_w3lo && kp < g_w3hi && kp < g_w3l.n
            && C3_HideHalf(&g_w3l, kp, ob) && !(ob && g_w3c.bdead && g_w3c.bdead[kp])) {   /* (its road left out of the live stretch - far from the camera's, course3d.h
                C3_HideHalf: not drawn - it rode on nothing over the backdrop, Pacific Highway fork 2's B looking at A, user note 2026-12-11 2972) */
            for (k = 0; k < 4; k++) { ox[k] = -100000.0f; oy[k] = -100000.0f; }
            *dist = 1e9; return 1; }
        if (kp >= 0 && kp < g_w3c.n - 1 && W3EdFork(kp) && g_w3c.frameB) {
            for (k = 0; k < 4; k++) mu += U[k]; mu /= 4;
            for (k = 1; k < 4; k++) if (H[k] < H[kf]) kf = k;
            g = C3_GroundAt(&g_w3c, kp, ob, s->lat);
            for (k = 0; k < 4; k++) { float pt[3]; double X, Y, W;
                C3_PointF(&g_w3c, ob ? g_w3c.frameB : g_w3c.frame, q, s->lat + (U[k] - mu), H[k] - H[kf] + g, pt);
                X = pt[0] * m[0] + pt[1] * m[4] + pt[2] * m[8] + m[12]; Y = pt[0] * m[1] + pt[1] * m[5] + pt[2] * m[9] + m[13]; W = pt[0] * m[3] + pt[1] * m[7] + pt[2] * m[11] + m[15];
                if (W < 1) {   /* (level with the eye or behind it.  One on the other road: not drawn - the game's own place, taken here, is on the CAMERA's road: A's oncoming car stood on B's left
                                  pavement as it passed level with him, City 3009 B, user 2026-12-24 "i saw cars appearing on the wrong direction"; RR_OLDOTHERNEAR=1 as before) */
                    static int old = -1; if (old < 0) old = getenv("RR_OLDOTHERNEAR") != NULL;
                    if (old || !g_w3mapOther) return 0;
                    for (k = 0; k < 4; k++) ox[k] = oy[k] = -100000.0f; *dist = 1e9; return 1; }
                ox[k] = (float)((X / W + 1.0) * 0.5 * w); oy[k] = (float)((1.0 - Y / W) * 0.5 * h); if (W < dmin) dmin = W; }
            *dist = dmin; return 1; } }
    if (s->kind == RRO_CAR) {   /* a crossing car out past the kerb (waiting at a cross street, or driving into it): in the middle of the 3D cross street's mouth - the game has it half a piece
           off the cross street's pieces (q x.5), in the shop front beside the mouth (user note 2026-12-14, City 270 "why is there a car in the wall here?"); RR_OLDCROSS=1 as before */
        static int old = -1; int kp = (int)floor(q), j, a = -1, b = -1; double fu = (U[0] + U[1] + U[2] + U[3]) / 4;
        if (old < 0) old = getenv("RR_OLDCROSS") != NULL;
        double out = kp >= 0 && kp < g_w3c.n ? (fu - g_w3c.piece[kp].halfA.edgeR > g_w3c.piece[kp].halfA.edgeL - fu ? fu - g_w3c.piece[kp].halfA.edgeR : g_w3c.piece[kp].halfA.edgeL - fu) : 0;   /* (how far past the kerb) */
        if (!old && out > 0 && g_w3c.piece[kp].layout != 2) {
            for (j = 0; j <= 4 && a < 0; j++) { if (C3_IsCross(&g_w3c, kp + j, 0)) a = kp + j; else if (C3_IsCross(&g_w3c, kp - j, 0)) a = kp - j; }
            if (a >= 0) { b = a; while (a > 0 && kp - a < 8 && C3_IsCross(&g_w3c, a - 1, 0)) a--; while (b + 1 < g_w3c.n && b - kp < 8 && C3_IsCross(&g_w3c, b + 1, 0)) b++;
                q += ((a + b + 1) * 0.5 - q) * (out > 250 ? 1.0 : out / 250.0); } } }   /* (eased in over 250 units past the kerb: no jump as it drives off the road) */
    {   /* on top of the 3D terrain: the game's height is over ITS road (flat across); beside the road the 3D hillside can rise above that (pedestrians,
           signs, riders off the road sank into it).  The foot = the lowest corner; where the 3D ground under it (C3_GroundAt: the live copy inside the
           live stretch) is higher than the foot plus a tolerance (the game sinks car pictures 40..80 units into the road), the object is lifted onto it */
        int kf = 0, kp = (int)floor(q), half = g_w3camB ? 1 : 0; double fu, g; C3Course *cc;
        for (k = 1; k < 4; k++) if (H[k] < H[kf]) kf = k;
        fu = 0; for (k = 0; k < 4; k++) fu += U[k]; fu /= 4;   /* (its middle across) */
        cc = (g_w3l.piece && kp >= g_w3lo && kp < g_w3hi) ? &g_w3l : &g_w3c;
        if (kp >= 0 && kp < g_w3c.n - 1 && (!half || cc->piece[kp].layout == 2)) {
            g = C3_GroundAt(cc, kp, half && cc->piece[kp].layout == 2, fu);
            if (g > H[kf] + (s->kind == RRO_CAR ? 10 : 80)) lift = g - H[kf]; }
        if (lift == 0) lift = W3WalkLift(s, vp); }   /* (a car: onto the road whenever it is under it - sunk its 40 .. 80 units, an uphill cut a third of it off
                                                                     until it came near: user, 2026-11-30 "the cars get incorrectly clipped in the city the 1/3 of their bottoms are cut off") */
    {   static double lastVp = -1; static int lb = -1; int logb; if (lb < 0) { const char *e = getenv("RR_W3LOGBIKE"); lb = e ? atoi(e) : 0; } logb = s->kind == RRO_PLAYER && lb && (vp != lastVp || lb > 1);   /* (2: every polygon of the player, not the first alone) */   /* (test switch RR_W3LOGBIKE=1: the player's lateral as mapped (U) against the game's own (lat), and where it lands on the screen, each frame) */
    for (k = 0; k < 4; k++) { float pt[3]; double X, Y, W;
        static int curve = -1; if (curve < 0) curve = getenv("RR_W3BIKECURVE") != NULL;
        if (s->kind == RRO_PLAYER && !curve) { double c = cos(g_w3view[2]), sn = sin(g_w3view[2]), a = (q - g_w3view[4]) * W3_L, x = U[k] - g_w3view[3];
            W3SmoothPt(W3Fr(), q, U[k], H[k] + lift, pt, NULL);   /* (its height: the road's there) */
            pt[0] = (float)(g_w3view[0] + sn * a + c * x); pt[2] = (float)(g_w3view[1] + c * a - sn * x); }
        else if (s->kind == RRO_PLAYER) W3SmoothPt(W3Fr(), q, U[k], H[k] + lift, pt, NULL); else C3_PointF(&g_w3c, W3Fr(), q, U[k], H[k] + lift, pt);   /* (the player: on the smooth curve,
                                                                                                                                                      as the camera - W3SmoothPt) */
        X = pt[0] * m[0] + pt[1] * m[4] + pt[2] * m[8] + m[12];
        Y = pt[0] * m[1] + pt[1] * m[5] + pt[2] * m[9] + m[13];
        W = pt[0] * m[3] + pt[1] * m[7] + pt[2] * m[11] + m[15];
        if (W < 1) return 0;   /* behind the eye: leave it to the game's placement */
        ox[k] = (float)((X / W + 1.0) * 0.5 * w); oy[k] = (float)((1.0 - Y / W) * 0.5 * h);
        if (W < dmin) dmin = W; }
    if (s->kind == RRO_PLAYER) { g_w3plQ = q; g_w3plU = s->lat; g_w3plFr = g_frame; }
    if (logb) { double mx = (s->x[0] + s->x[1] + s->x[2] + s->x[3]) / 4, fu2 = (U[0] + U[1] + U[2] + U[3]) / 4; lastVp = vp;
        LOG("w3bike walk %.1f vp %.3f D %.3f U %.1f lat %.1f diff %.1f mx %.1f cx %.1f sc %.4f camX %d sx %.1f H %.1f %.1f %.1f %.1f lift %.1f fl %x '%.8s'", W3WalkLift(s, vp), vp, s->objDepth, fu2, s->lat, fu2 - s->lat, mx, cx, sc, g_w3cam.camX, (ox[0] + ox[1] + ox[2] + ox[3]) / 4, H[0], H[1], H[2], H[3], lift, s->oflags, s->name); } }   /* (H: the corners' heights over the road, in the game's units) */
    if (s->kind == RRO_CAR && s->id && getenv("RR_CARLANELOG")) {   /* (test switch RR_CARLANELOG=1: where each car is drawn across its road's lanes - analysis\carlanes.py) */
        int kq = (int)floor(q); if (kq >= 0 && kq < g_w3c.n) { const RoadPiece *pc = &g_w3c.piece[kq]; int hb = (of & RRQ_SPLIT) && pc->layout == 2; const RoadSection *sc2 = hb ? &pc->halfB : &pc->halfA;
            float lx[3] = { 0, 0, 0 }; { double l0 = -250.0 * sc2->lanesL + sc2->laneEdgeL + sc2->laneL * (250.0 / 256), jl = floor((s->lat - l0) / 250), e[3]; int z; e[0] = l0 + jl * 250; e[1] = e[0] + 250; e[2] = l0 + 250.0 * sc2->lanesL;   /* (its lane's two edges and the centre line, on the screen at its place) */
                for (z = 0; z < 3; z++) { float pt[3]; double X, W; C3_PointF(&g_w3c, W3Fr(), q, e[z], 0, pt); X = pt[0] * m[0] + pt[1] * m[4] + pt[2] * m[8] + m[12]; W = pt[0] * m[3] + pt[1] * m[7] + pt[2] * m[11] + m[15]; lx[z] = W > 1 ? (float)((X / W + 1.0) * 0.5 * w) : -9999; } }
            LOG("carlane k %d id %08x half %d layout %d kind %d U %.1f lat %.1f yaw %.3f lanesL %d lanesR %d laneEdgeL %d laneEdgeR %d laneL %d edge %d %d dist %.0f other %d scr %.0f %.0f %.0f %.0f of %d %d lane %.0f %.0f mid %.0f", kq, s->id, hb, pc->layout, sc2->kind, (U[0] + U[1] + U[2] + U[3]) / 4, s->lat, s->yaw,
                (int)sc2->lanesL, (int)sc2->lanesR, (int)sc2->laneEdgeL, (int)sc2->laneEdgeR, (int)sc2->laneL, (int)sc2->edgeL, (int)sc2->edgeR, dmin, g_w3mapOther, (ox[0] < ox[1] ? ox[0] : ox[1]) < (ox[2] < ox[3] ? ox[2] : ox[3]) ? (ox[0] < ox[1] ? ox[0] : ox[1]) : (ox[2] < ox[3] ? ox[2] : ox[3]), (oy[0] < oy[1] ? oy[0] : oy[1]) < (oy[2] < oy[3] ? oy[2] : oy[3]) ? (oy[0] < oy[1] ? oy[0] : oy[1]) : (oy[2] < oy[3] ? oy[2] : oy[3]), (ox[0] > ox[1] ? ox[0] : ox[1]) > (ox[2] > ox[3] ? ox[2] : ox[3]) ? (ox[0] > ox[1] ? ox[0] : ox[1]) : (ox[2] > ox[3] ? ox[2] : ox[3]), (oy[0] > oy[1] ? oy[0] : oy[1]) > (oy[2] > oy[3] ? oy[2] : oy[3]) ? (oy[0] > oy[1] ? oy[0] : oy[1]) : (oy[2] > oy[3] ? oy[2] : oy[3]), w, h, lx[0], lx[1], lx[2]); } }
    *dist = dmin;
    return 1; }

#include "../world3d/mesh3d.h"
/* local model coordinates -> world: turned by the heading, then bent along the road from the model's road position (q, lateral u0) - the trams */
typedef struct W3RoadPose { double q, u0, c, s, L; } W3RoadPose;
static void W3RoadXf(void *ctx, const float *l, float *out)
{   const W3RoadPose *p = (const W3RoadPose *)ctx;
    double u = l[0] * p->c + l[2] * p->s, a = -l[0] * p->s + l[2] * p->c;   /* x right, z forward; yaw 0 = along the road, 0.5 = oncoming */
    C3_PointF(&g_w3c, W3Fr(), p->q + a / p->L, p->u0 + u, l[1], out); }

/* ---- trams (user, 2026-11-20: "for the road, can we add tram tracks please, which a tram can spawn on. the tram probably should be 3d because it will be long.
   also when its near the player it should make a ding ding noise") ----
   A lane painted TRAM in the Course Editor (ground_art.h k_c3Road; RrcExtra.road / lane) is a tram line: each run of pieces with it, lane by lane, has a tram every
   W3_TRAMGAP pieces going the lane's way (left of the centre line oncoming), W3_TRAMV pieces a game frame, stopping at its end - the ones behind it queued nose to tail (user, 2026-12-01 "if a tram reaches the end of the line just make it stop. dont make it disspear"; it went back to the start).  The tram: a box
   W3_TRAML long bent along the road (W3RoadXf), its sides / ends from <mod>\hd\tram\SIDE.png (1024 x 256) / FRONT.png (256 x 256) - drawn ones
   without them.  No bell (gone 2026-12-23, user "get rid of the tram ding ding").  Not solid: the riders go through */
#define W3_TRAML 2600.0
#define W3_TRAMW 230.0
#define W3_TRAMH 330.0
#define W3_TRAMV 0.015   /* (~80 % of the traffic's speed - a car behind catches it up and waits, one ahead keeps clear: it had been faster, through the cars ahead; pieces a tick of the race clock - RrWorld3DCam.raceTime: it had been a frame drawn, the trams as fast as the frame rate - at 150 fps through the cars ahead of them) */
#define W3_TRAMGAP 30   /* (the service - W3Trams; W3_TRAMGAP0 RR_OLDTRAMS=1) */
#define W3_TRAMGAP0 120
#define W3_TRAMWAIT 20.0   /* (at the end of the line: so long (pieces of its travel) before it leaves) */
#define W3_TRAMR 85.0   /* (the roof's curve: its radius) */
#define W3_TRAMN 170.0   /* (each end's nose: this long, drawn in to its front face) */
#define W3_TRAMNA 4   /* (the roof's curve: in this many steps) */
#define W3_TRAMRP (2 * W3_TRAMNA + 4)   /* (the section's points) */
#define W3_TRAMVX 60000   /* (room for the trams in sight: 16 x 10 slices x 12 quads x 6 vertices, x 2) */
typedef struct W3TramRun { int k0, k1, j, dir; } W3TramRun;
static W3TramRun g_w3tr[64]; static int g_w3ntr = -1; static const void *g_w3trExt; static int g_w3trN, g_w3trLd;
static struct { double mid, u; int dir; } g_w3tm[256]; static int g_w3ntm;   /* (every tram this frame: its middle (piece position) and lateral - RR_TramAt) */
#include "../world3d/tram_mesh.h"
static int W3Tram2Tex(void)   /* the tram made in Blender (user 2026-12-27, their photo "can you use blender to draw a replacement tram"): <mod>\hd\tram\TRAM2.png 2048 x 1024, its mesh tram_mesh.h (analysis\tram3d); -1: none, or RR_OLDTRAM=1 - the box as before */
{   static int tex = -1, gen = -1, no = -1; int d; unsigned *a = NULL;
    if (no < 0) no = getenv("RR_OLDTRAM") != NULL;
    if (no) return -1;
    if (gen == g_w3texGen) return tex;
    if (g_mwNDir < 0) MwDirs();
    for (d = 0; d < g_mwNDir && !a; d++) { char p[MAX_PATH]; _snprintf(p, sizeof p - 1, "%s\\hd\\tram\\TRAM2.png", g_mwDir[d]); p[sizeof p - 1] = 0; a = C3G_LoadPng(p, 2048, 1024); }
    tex = a ? R3_Texture(&g_w3r, a, 2048, 1024) : -1; gen = g_w3texGen; free(a); return tex; }
static void W3Tram2(Mesh3DOut *o)   /* one, at o's pose: each point put on the road once, shaded by its own normal turned as the road there (9 places along it) */
{   static float P[W3_NTRAMV][3]; static unsigned col[W3_NTRAMV]; float ax[9][3][3]; int i, j, k; static const float sun[3] = { -0.35f, 0.85f, 0.4f };
    if (o->n + W3_NTRAMQ * 6 > o->cap) return;
    for (i = 0; i < 9; i++) { float a[3] = { 0, 0, (float)((i - 4) * 300) }, w0[3]; o->xf(o->ctx, a, w0);
        for (j = 0; j < 3; j++) { float b[3], l = 0; b[0] = a[0]; b[1] = a[1]; b[2] = a[2]; b[j] += 10; o->xf(o->ctx, b, ax[i][j]); for (k = 0; k < 3; k++) { ax[i][j][k] -= w0[k]; l += ax[i][j][k] * ax[i][j][k]; }
            l = sqrtf(l); for (k = 0; k < 3; k++) ax[i][j][k] = l > 0 ? ax[i][j][k] / l : 0; } }
    for (i = 0; i < W3_NTRAMV; i++) { const W3TramV *q = &k_w3TramV[i]; float p[3], s = 0; int st = (q->z + 1350) / 300; unsigned g;
        p[0] = q->x; p[1] = q->y; p[2] = q->z; o->xf(o->ctx, p, P[i]); if (st < 0) st = 0; if (st > 8) st = 8;
        for (j = 0; j < 3; j++) for (k = 0; k < 3; k++) s += q->n[j] / 127.0f * ax[st][j][k] * sun[k];
        s = 0.78f + 0.3f * (s > 0 ? s : 0); g = (unsigned)((s > 1 ? 1 : s) * 255); col[i] = 0xfe000000u | g << 16 | g << 8 | g; }   /* (alpha 254: the shader lights its glass, lamps and sign at night) */
    for (i = 0; i < W3_NTRAMQ; i++) { static const int e[6] = { 0, 1, 2, 0, 2, 3 }; for (j = 0; j < 6; j++) { int m = k_w3TramQ[i][e[j]]; R3Vert *v = &o->v[o->n++];
        v->x = P[m][0]; v->y = P[m][1]; v->z = P[m][2]; v->u = 16 + k_w3TramV[m].u / 2048.0f; v->v = k_w3TramV[m].v / 1024.0f; v->rgba = col[m]; v->tex = 0; v->ox = v->oy = 0; } } }   /* (u from 16: lit warm - course3d.h C3_HsLit's code) */
static int W3TramTex(void)   /* the atlas: side (v 0 .. 0.5), front (u 0 .. 0.25, v 0.5 .. 1), roof grey (u 0.25 .. 1, v 0.5 .. 1) */
{   static int tex = -1, gen = -1; unsigned *a, *sd = NULL, *fr = NULL, *rf = NULL; int x, y, d; if (W3Tram2Tex() >= 0) return W3Tram2Tex();   /* (rf: <mod>\hd\tram\ROOF.png, 768 x 256 - the roof's steel, vents, pole base: analysis\tram\tram.py) */
    if (tex >= 0 && gen == g_w3texGen) return tex;
    if (!(a = (unsigned *)malloc(1024 * 512 * 4))) return -1;
    if (g_mwNDir < 0) MwDirs();
    for (d = 0; d < g_mwNDir && !sd; d++) { char p[MAX_PATH]; _snprintf(p, sizeof p - 1, "%s\\hd\\tram\\SIDE.png", g_mwDir[d]); p[sizeof p - 1] = 0; if ((sd = C3G_LoadPng(p, 1024, 256)) != NULL) {
        _snprintf(p, sizeof p - 1, "%s\\hd\\tram\\FRONT.png", g_mwDir[d]); p[sizeof p - 1] = 0; fr = C3G_LoadPng(p, 256, 256);
        _snprintf(p, sizeof p - 1, "%s\\hd\\tram\\ROOF.png", g_mwDir[d]); p[sizeof p - 1] = 0; rf = C3G_LoadPng(p, 768, 256); } }
    for (y = 0; y < 512; y++) for (x = 0; x < 1024; x++) { unsigned c;
        if (y < 256) c = sd ? sd[y * 1024 + x] : (y < 40 ? 0xff3a3a3eu : y < 130 ? ((x % 92) < 70 && y > 60 ? 0xff3a2c24u : 0xffc4dee8u) : y > 226 ? 0xff202022u : 0xff2428c8u);   /* (drawn: cream band, windows, red body - ABGR) */
        else if (x < 256) c = fr ? fr[(y - 256) * 256 + x] : (y < 400 && y > 290 && x > 30 && x < 226 ? 0xff3a2c24u : 0xff2428c8u);
        else c = rf ? rf[(y - 256) * 768 + (x - 256)] : 0xff6a6a6eu;
        a[y * 1024 + x] = c; }
    free(sd); free(fr); free(rf);
    tex = R3_Texture(&g_w3r, a, 1024, 512); gen = g_w3texGen; free(a); return tex; }
#define W3_TRAMCR 102   /* (W3TramRun.j: the second lane right of the centre line - CE_TRAM3) */
#define W3_TRAMCL 103   /* (... left of it, oncoming) */
#define W3_TRAMC0R 104   /* (the lane next to the centre line on the right - CE_TRAM3 where the second is a side's outermost) */
#define W3_TRAMC0L 105   /* (... on the left, oncoming) */
#define W3_TRAMSECOND 101   /* (W3TramRun.j: the second lane from the right, whatever its number - CE_TRAM2's right-hand turns) */
#define W3_TRAMOUTER 100   /* (W3TramRun.j: the road's outermost right lane, whatever its number - CE_TRAMLANE's line, the left's lanes changing under it) */
static int W3TramOn(int k, int j, int tram)   /* 1 = lane j of piece k is painted TRAM */
{   const RoadSection *s = &g_w3c.piece[k].halfA; unsigned rv;
    if (j < 0 || j >= 8 || j >= (int)s->lanesL + (int)s->lanesR) return 0;
    rv = g_w3a.ext[k].lane[0][j] ? g_w3a.ext[k].lane[0][j] : g_w3a.ext[k].road[0][j < (int)s->lanesL ? 0 : 1];
    return (rv & (RRC_BAND | RRC_GEN | RRC_TEXG)) == (RRC_BAND | RRC_GEN) && (int)(rv & 0xff) == tram; }
static int W3TramOuter(int k) { const RoadSection *s = &g_w3c.piece[k].halfA; return (int)s->lanesL + (int)s->lanesR - 1; }
/* a tram line's lane at piece k: a fixed lane number, or one of the named places - W3_TRAMOUTER the outermost right lane, W3_TRAMSECOND the one inside it,
   W3_TRAMCR the second lane right of the centre line, W3_TRAMCL the second left of it (CE_TRAM3: the same place across the road however many lanes the outer
   sides have - user, 2026-12-02 "make it the same lane please"); -1 = none there */
static int W3TramLane(int k, int j)
{   const RoadSection *s = &g_w3c.piece[k < 0 ? 0 : k >= g_w3c.n ? g_w3c.n - 1 : k].halfA; int L = s->lanesL, R = s->lanesR;
    if (j == W3_TRAMOUTER) return R >= 1 ? L + R - 1 : -1;
    if (j == W3_TRAMSECOND) return R >= 2 ? L + R - 2 : -1;
    if (j == W3_TRAMCR) return R >= 2 ? L + 1 : -1;
    if (j == W3_TRAMCL) return L >= 2 ? L - 2 : -1;
    if (j == W3_TRAMC0R) j = R >= 2 ? L : -1;
    else if (j == W3_TRAMC0L) j = L >= 2 ? L - 1 : -1;
    return j; }
static int W3TramLaneIn(int k, int j)   /* W3TramLane, never the outermost lane either side (user, 2026-12-02 "it can never be on the far right lane", "also it can never be on the far left lane") */
{   const RoadSection *s = &g_w3c.piece[k < 0 ? 0 : k >= g_w3c.n ? g_w3c.n - 1 : k].halfA; int r = W3TramLane(k, j);
    return r >= 1 && r < (int)s->lanesL + (int)s->lanesR - 1 ? r : -1; }
static void W3TramScan(void)   /* the course's tram lines (again when the course or its edits change): first the runs of the named places (W3TramLane) - one line however the
                                  lanes change beside it (a gap of up to three pieces bridged) - then any other lane's */
{   static const int named[4] = { W3_TRAMCR, W3_TRAMCL, W3_TRAMC0R, W3_TRAMC0L };   /* (never the outermost lanes: W3TramLaneIn) */
    int k, j, tram = -1, i, run = -1, lim = g_w3c.n < g_w3a.next ? g_w3c.n : g_w3a.next, b;
    g_w3ntr = 0; g_w3trLd = g_rxLoad; g_w3trExt = g_w3a.ext; g_w3trN = g_w3c.n;
    for (i = 0; i < g_w3a.nroad; i++) if (!strcmp(g_w3a.tex[g_w3a.road0 + i].name, "TRAM")) tram = i;
    if (tram < 0 || !g_w3a.ext) return;
#define W3_NAMEDON(q, n) ((q) < lim && W3TramLaneIn((q), (n)) >= 0 && W3TramOn((q), W3TramLaneIn((q), (n)), tram))
    for (b = 0; b < 4; b++) { run = -1;
        for (k = 0; k <= lim; k++) { int on = W3_NAMEDON(k, named[b]);
            if (!on && run >= 0) { int g; for (g = 1; g <= 3 && !on; g++) on = W3_NAMEDON(k + g, named[b]); }
            if (on && run < 0) run = k;
            if (!on && run >= 0) { if (k - run >= 8 && g_w3ntr < 64) { W3TramRun *r = &g_w3tr[g_w3ntr++]; r->k0 = run; r->k1 = k - 1; r->j = named[b]; r->dir = named[b] == W3_TRAMCL || named[b] == W3_TRAMC0L ? -1 : 1; } run = -1; } } }
#undef W3_NAMEDON
    for (j = 0; j < 8; j++) { run = -1;
        for (k = 0; k <= lim; k++) { int on = k < lim && W3TramOn(k, j, tram);
            if (on && W3TramLaneIn(k, j) < 0) on = 0;   /* (an outermost lane: never) */
            for (b = 0; b < 4 && on; b++) if (W3TramLaneIn(k, named[b]) == j) on = 0;   /* (a named place's: above) */
            if (on && run < 0) run = k;
            if (!on && run >= 0) { if (k - run >= 8 && g_w3ntr < 64) { W3TramRun *r = &g_w3tr[g_w3ntr++]; r->k0 = run; r->k1 = k - 1; r->j = j; r->dir = j < (int)g_w3c.piece[run].halfA.lanesL ? -1 : 1; } run = -1; } } }
    LOG("world3d: %d tram line(s)", g_w3ntr); { int q; for (q = 0; q < g_w3ntr; q++) LOG("world3d: tram line %d: pieces %d .. %d, lane %d, going %+d", q, g_w3tr[q].k0, g_w3tr[q].k1, g_w3tr[q].j, g_w3tr[q].dir); } }
static double W3LaneMid(int k, int j)   /* lane j's middle across piece k (C3_Lanes' grid; W3_TRAMOUTER: the outermost right lane there) */
{   const RoadSection *s = &g_w3c.piece[k < 0 ? 0 : k >= g_w3c.n ? g_w3c.n - 1 : k].halfA;
    if (j >= W3_TRAMOUTER) { j = W3TramLaneIn(k, j); if (j < 0) j = (int)s->lanesL; }   /* (a named place: W3TramLane) */
    return -250.0 * s->lanesL + s->laneEdgeL + s->laneL * (250.0 / 256) + (j + 0.5) * 250; }
/* traffic lights that change (user, 2026-11-24 "can we make cars just automatically obey traffic lights" - "yes do the light cycles"): every Course Editor junction
   (a run of pieces whose road is the Junction block's - course3d.h C3_JctAt) has one light cycle, on the game's race clock (g_w3cam.raceTime: the same in the
   game, physics.c - no frames drawn in it): green W3_SIGG ticks, amber W3_SIGA, red W3_SIGR, each junction a little out of step with the others.  W3Signals draws
   the lit lamp of each post (course3d.h C3_JunctionPost records them: g_w3c.lp); RR_SignalAhead tells a traffic car whether to stop at the line */
#define W3_SIGG 600
#define W3_SIGA 90
#define W3_SIGR 450
static int g_w3nj = -1, g_w3jk[256][2]; static const RrcExtra *g_w3jExt; static int g_w3jN;
static void W3SigScan(void)
{   int k; g_w3nj = 0; g_w3jExt = g_w3a.ext; g_w3jN = g_w3c.n;
    for (k = 0; k < g_w3c.n && g_w3nj < 256; k++) if (C3_JctAt(&g_w3a, k) && !C3_JctAt(&g_w3a, k - 1)) { int e = k; while (C3_JctAt(&g_w3a, e)) e++; g_w3jk[g_w3nj][0] = k; g_w3jk[g_w3nj][1] = e; g_w3nj++; } }
static int W3SigState(int j, int t)   /* 2 green, 1 amber, 0 red */
{   int cyc = W3_SIGG + W3_SIGA + W3_SIGR, ph = ((t + g_w3jk[j][0] * 37) % cyc + cyc) % cyc; return ph < W3_SIGG ? 2 : ph < W3_SIGG + W3_SIGA ? 1 : 0; }
static int W3SigFor(int k, int fd)   /* the junction a post at piece k facing fd holds the traffic for (-1 none) */
{   int j; if (g_w3nj < 0 || g_w3jExt != g_w3a.ext || g_w3jN != g_w3c.n) W3SigScan();
    for (j = 0; j < g_w3nj; j++) { if (fd > 0 && g_w3jk[j][0] > k && g_w3jk[j][0] - k <= 8) return j; if (fd < 0 && k >= g_w3jk[j][1] && k - g_w3jk[j][1] < 8) return j; } return -1; }
static int W3SolidTex(void);
static float g_w3eye[3];   /* (this frame's camera position: W3Signals pulls a sprite post's lamps toward it as render3d.h does the billboards - f.bias) */
static int W3Signals(R3Vert *v, int cap, double vp)   /* this frame's lit lamps into v (W3SolidTex); returns the vertices */
{   int k, sd, n = 0, k0 = (int)vp - 4, k1 = (int)vp + 160;
    {   static int lg = -1, m2; if (lg < 0) lg = getenv("RR_SIGDRAWLOG") != NULL; if (lg && m2++ < 2000 && !(m2 % 200)) LOG("sigdraw: lp %p obN %d n %d vp %.1f nj %d", (void *)g_w3c.lp, g_w3c.obN, g_w3c.n, vp, g_w3nj); }
    if (!g_w3c.lp || g_w3c.obN < g_w3c.n) return 0;
    if (k0 < 0) k0 = 0; if (k1 > g_w3c.n) k1 = g_w3c.n;
    for (k = k0; k < k1; k++) for (sd = 0; sd < 2; sd++) { const float *e = g_w3c.lp[k][sd]; int j, st, q, i; float pt[9][3]; double y, p; unsigned col;
        if ((e[0] != 1 && e[0] != -1) || n + 48 > cap || (j = W3SigFor(k, e[0] > 0 ? 1 : -1)) < 0) continue;
        st = W3SigState(j, g_w3cam.raceTime); y = e[3] + 86 - (st == 0 ? 0 : st == 1 ? 1 : 2) * 34; p = e[1] - e[0] * 0.8 / g_w3c.L;   /* (a hair in front of the dim lamp) */
        col = st == 0 ? 0xff2828ffu : st == 1 ? 0xff1ab4ffu : 0xff58ff50u;   /* (ABGR: red, amber, green - bright) */
        C3_PointF(&g_w3c, g_w3c.frame, p, e[2], y, pt[8]);   /* a round lamp, 11 across its middle: eight triangles round the centre (user, 2026-12-04: the City's STOP3 picture's round lamps) */
        {   static double R = -1; if (R < 0) { const char *s = getenv("RR_SIGR"); R = s ? atof(s) : 10; }   /* (test switch RR_SIGR=<radius>) */
            for (i = 0; i < 8; i++) C3_PointF(&g_w3c, g_w3c.frame, p, e[2] + R * cos(i * 0.78539816), y + R * sin(i * 0.78539816), pt[i]); }
        if (g_w3a.nground > C3_GTLIGHTS && g_w3a.groundTree[C3_GTLIGHTS]) for (i = 0; i < 9; i++) {   /* the post a picture (course3d.h C3_JunctionPost): a billboard drawn 400 nearer the
                                                                    camera along its line of sight (render3d.h, f.bias) - the lamp the same, 6 more, so on the same spot of the screen but over it */
            float d[3] = { pt[i][0] - g_w3eye[0], pt[i][1] - g_w3eye[1], pt[i][2] - g_w3eye[2] }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), s, m;
            if (l < 1) continue; s = l - 406.0f; m = l * 0.5f - 6.0f; s = (s > m ? s : m) / l;
            pt[i][0] = g_w3eye[0] + d[0] * s; pt[i][1] = g_w3eye[1] + d[1] * s; pt[i][2] = g_w3eye[2] + d[2] * s; }
        for (q = 0; q < 2; q++) for (i = 0; i < 8; i++) { int tri[3] = { 8, q ? (i + 1) & 7 : i, q ? i : (i + 1) & 7 }, m;   /* (both faces) */
            for (m = 0; m < 3; m++) { R3Vert *w = &v[n++]; const float *P = pt[tri[m]]; memset(w, 0, sizeof *w); w->x = P[0]; w->y = P[1]; w->z = P[2]; w->u = 0.5f; w->v = 0.5f; w->rgba = col; } }
        {   static int lg = -1, m2; if (lg < 0) lg = getenv("RR_SIGDRAWLOG") != NULL; if (lg && m2++ < 400 && !(m2 % 20)) LOG("sigdraw piece %d side %d state %d at %.1f %.1f %.1f", k, sd, st, e[1], e[2], y); } }   /* (test switch RR_SIGDRAWLOG=1) */
    return n; }
__declspec(dllexport) int __stdcall RR_SignalAhead(unsigned pos, int lat, int dir, int t, int *stop)   /* a car at road position pos (24.8) going dir (+1 up the road): 1 = a red (or
                                                                    amber, not yet at it) light ahead within 7 pieces - *stop its line; 0 = go on */
{   int j; double kp = pos / 256.0; (void)lat;
    if (!g_w3c.lp || g_w3c.obN < g_w3c.n) return 0;
    if (g_w3nj < 0 || g_w3jExt != g_w3a.ext || g_w3jN != g_w3c.n) W3SigScan();
    for (j = 0; j < g_w3nj; j++) { int k, has = 0, st; double d;
        if (dir > 0) { d = g_w3jk[j][0] - kp; if (d <= 0 || d > 7) continue; for (k = g_w3jk[j][0] - 8; k < g_w3jk[j][0]; k++) if (k >= 0 && (g_w3c.lp[k][0][0] == 1 || g_w3c.lp[k][1][0] == 1)) has = 1; }
        else { d = kp - g_w3jk[j][1]; if (d <= 0 || d > 7) continue; for (k = g_w3jk[j][1]; k < g_w3jk[j][1] + 8 && k < g_w3c.n; k++) if (g_w3c.lp[k][0][0] == -1 || g_w3c.lp[k][1][0] == -1) has = 1; }
        if (!has) continue;
        st = W3SigState(j, t);
        if (st == 2 || (st == 1 && d < 1.5)) continue;   /* (green; amber with the line too near to stop: on through) */
        *stop = dir > 0 ? g_w3jk[j][0] * 256 - 0x50 : g_w3jk[j][1] * 256 + 0x50;
        { static int lg = -1, m; if (lg < 0) lg = getenv("RR_SIGLOG") != NULL; if (lg && m++ < 60) LOG("signal: a car at %.2f going %+d held at junction %d (%s), its line %.2f", kp, dir, g_w3jk[j][0], st ? "amber" : "red", *stop / 256.0); }   /* (test switch RR_SIGLOG=1) */
        return 1; }
    return 0; }
/* stop signs (the Junction collection's STOP SIGN - course3d.h C3_JunctionPost records them, lp = +-2): RR_StopAhead(pos, dir, &line) = 1 when a car at pos going dir has a
   stop sign's junction ahead within 7 pieces - *line its stop line (24.8); physics.c holds the car there a moment, then lets it on */
__declspec(dllexport) int __stdcall RR_StopAhead(unsigned pos, int dir, int *line)
{   int j; double kp = pos / 256.0;
    if (!g_w3c.lp || g_w3c.obN < g_w3c.n) return 0;
    if (g_w3nj < 0 || g_w3jExt != g_w3a.ext || g_w3jN != g_w3c.n) W3SigScan();
    for (j = 0; j < g_w3nj; j++) { int k, has = 0; double d;
        if (dir > 0) { d = g_w3jk[j][0] - kp; if (d <= -0.3 || d > 7) continue; for (k = g_w3jk[j][0] - 8; k < g_w3jk[j][0]; k++) if (k >= 0 && (g_w3c.lp[k][0][0] == 2 || g_w3c.lp[k][1][0] == 2)) has = 1; }
        else { d = kp - g_w3jk[j][1]; if (d <= -0.3 || d > 7) continue; for (k = g_w3jk[j][1]; k < g_w3jk[j][1] + 8 && k < g_w3c.n; k++) if (g_w3c.lp[k][0][0] == -2 || g_w3c.lp[k][1][0] == -2) has = 1; }
        if (!has) continue;
        *line = dir > 0 ? g_w3jk[j][0] * 256 - 0x50 : g_w3jk[j][1] * 256 + 0x50; return 1; }
    return 0; }
/* the cliffs (user note 2026-12-03 Sierra 4999: "the player cant clip through the cliffs. the cliffs should block them and also act like obstacles.the player should bounce
   off the cliff face if they hit it"): RR_CliffLimits - the lateral range of carriageway A's ground at pos the player may ride on: out from the road on each side to the foot of
   the first steep rise of the True 3D ground (a cliff face: up more than 1.2 for each unit across, at least 80 up - a kerb is 20); 0 = no True 3D course (no limits).
   race\physics.c rr_RiderOffRoad pushes the player back from there and bounces it off.  Test switch RR_CLIFFLOG=1: the limits every 60 calls */
__declspec(dllexport) int __stdcall RR_CliffLimits(unsigned pos, int lat, int *lo, int *hi)
{   int k = (int)(pos >> 8), sd, i, m = C3_NP / 2; double f = (pos & 0xff) / 256.0; C3Row r0, r1;
    *lo = -1000000; *hi = 1000000;
    {   static int lg = -1, n; if (lg < 0) lg = getenv("RR_CLIFFLOG") != NULL; if (lg && !(n++ % 600)) LOG("cliffs: asked at %.2f (course %d pieces, ext %d)", pos / 256.0, g_w3c.n, g_w3a.ext != NULL); }
    if (g_w3c.n <= 0 || k < 0 || k >= g_w3c.n || !g_w3a.ext) return 0;
    {   int k1 = k + 1 < g_w3c.n ? k + 1 : k; C3_SectionAt(&g_w3a, &g_w3c.piece[k].halfA, k, 0, 0, &r0); C3_SectionAt(&g_w3a, &g_w3c.piece[k1].halfA, k1, 0, 0, &r1); }   /* (carriageway A's ground) */
    for (sd = 0; sd < 2; sd++) for (i = m; sd ? i < C3_NP - 1 : i > 0; i += sd ? 1 : -1) { int j = sd ? i + 1 : i - 1;
        double ua = r0.u[i] + (r1.u[i] - r0.u[i]) * f, ub = r0.u[j] + (r1.u[j] - r0.u[j]) * f, ha = r0.h[i] + (r1.h[i] - r0.h[i]) * f, hb = r0.h[j] + (r1.h[j] - r0.h[j]) * f;
        if (sd ? ua < g_w3c.piece[k].halfA.edgeR : ua > g_w3c.piece[k].halfA.edgeL) continue;   /* (only past the road edge: a rise inside the road - a bridge deck, a ramp - is no cliff) */
        if (hb - ha > 80 && hb - ha > 1.2 * fabs(ub - ua)) { if (sd) *hi = (int)ua; else *lo = (int)ua; break; } }
    {   int w; for (w = 0; w < 2; w++) { const C3Course *c = w ? &g_w3l : &g_w3c;   /* the beach walls: barriers (course3d.h C3_BeachWall, c->sw) - the whole course's or the live stretch's */
            if (w && g_w3lo < 0) continue;
            if (!c->sw || c->obN < c->n || k >= c->n) continue;
            for (sd = 0; sd < 2; sd++) { const float *e = c->sw[k][sd]; double u;
                if (e[0] == 0 && e[1] == 0) continue;
                u = e[0] + (e[1] - e[0]) * f;
                if (sd && u < *hi && u > lat - 40) *hi = (int)u; else if (!sd && u > *lo && u < lat + 40) *lo = (int)u; } }
        {   static int lg = -1, n; if (lg < 0) lg = getenv("RR_CLIFFLOG") != NULL; if (lg && !(n++ % 60)) LOG("walls: piece %d - whole course %p (obN %d n %d) %.0f/%.0f, live %d: %p (obN %d n %d) %.0f/%.0f", k,
            (void *)g_w3c.sw, g_w3c.obN, g_w3c.n, g_w3c.sw && k < g_w3c.obN ? g_w3c.sw[k][0][0] : 0.0, g_w3c.sw && k < g_w3c.obN ? g_w3c.sw[k][1][0] : 0.0, g_w3lo, (void *)g_w3l.sw, g_w3l.obN, g_w3l.n,
            g_w3l.sw && k < g_w3l.obN ? g_w3l.sw[k][0][0] : 0.0, g_w3l.sw && k < g_w3l.obN ? g_w3l.sw[k][1][0] : 0.0); } }   /* (only a wall on the player's side of it: one it is
                                                                    already past - landed beyond by a jump - is not pulled back across) */
    {   static int lg = -1, n; if (lg < 0) lg = getenv("RR_CLIFFLOG") != NULL; if (lg && !(n++ % 60)) { char rb[400], *w = rb; int q; for (q = 0; q < C3_NP; q++) w += sprintf(w, " %.0f/%.0f", r0.u[q], r0.h[q]); LOG("cliffs: piece %.2f - ride between %d and %d (bike %d; row%s)", pos / 256.0, *lo, *hi, lat, rb); }
        if (lat > *hi - 60 || lat < *lo + 60) { static int nh; if (lg && !(nh++ % 10)) LOG("cliffs: the player at %.2f x %d against the cliff face at %d", pos / 256.0, lat, lat > *hi - 60 ? *hi : *lo); } }
    {   static int off = -1; if (off < 0) off = getenv("RR_NOCLIFF") != NULL; if (off) { *lo = -1000000; *hi = 1000000; return 0; } }   /* (test switch RR_NOCLIFF=1: limits logged, none kept) */
    return 1; }
/* the Sierra's slim-shoulder rails (course3d.h C3_SierraRails, c->sw) for a rider at pos / lat on carriageway A: 1 = he is at one (*lim its line, *sd 0 left / 1 right): held on the road's side;
   2 = one begins within W3_RAILLEAD pieces ahead and he is out past its line: eased in towards *lim before it does.  He ran wide on the open ground before the rail, came back to the road and went
   through it from behind (user 2026-12-29 Sierra 875 "how did this person clip into the safety guard?").  RR_OLDRAILLEAD=1: none */
#define W3_RAILLEAD 14
__declspec(dllexport) int __stdcall RR_RailLimit(unsigned pos, int lat, int *lim, int *sd)
{   int k = (int)(pos >> 8), s, j; double f = (pos & 0xff) / 256.0; const C3Course *c = &g_w3c; static int old = -1; if (old < 0) old = getenv("RR_OLDRAILLEAD") != NULL;
    if (old || g_c3GroundTrack != 2 || !g_w3a.ext || !c->sw || c->obN < c->n || k < 0 || k + 1 >= c->n) return 0;
    s = lat > (c->piece[k].halfA.edgeL + c->piece[k].halfA.edgeR) / 2; *sd = s;
    {   const float *e = c->sw[k][s]; if (e[0] != 0 || e[1] != 0) { double u = e[0] + (e[1] - e[0]) * f; *lim = (int)u; return s ? lat > u - 60 && lat < u + 40 : lat < u + 60 && lat > u - 40; } }
    for (j = 1; j <= W3_RAILLEAD && k + j < c->n; j++) { const float *e = c->sw[k + j][s]; double u;
        if (c->piece[k + j].layout == 2) return 0;
        if (e[0] == 0 && e[1] == 0) continue;
        u = e[0]; *lim = (int)u; return (s ? lat > u - 30 : lat < u + 30) && fabs(lat - u) < 500 ? 2 : 0; }
    return 0; }
/* solid things (user, 2026-11-24 "if i ride into obstacles defined in the redwood sprites i should get smacked off the bike as per like a normal obstacle"): REDWOOD's
   trunks, boulders and stumps, a RAIL FENCE's posts and rails (course3d.h C3_Obst, carriageway A) - RR_ObstacleAt: 1 = the bike at pos / lat is in one */
static struct { double q, u, r; } g_w3bo[96 * 4]; static int g_w3nbo;   /* (this frame's fallen boulders, solid - W3Boulders below, RR_ObstacleAt) */
static volatile int g_w3snowPuff;   /* (the player rode into snow: W3Splash throws it up at the bike, next frame) */
static int g_w3obRoad;   /* the carriageway of the rider being checked: 0 A (or the one road), 1 a fork's B (RR_ObstacleAtB) - a split piece's solid things of the other road are not his */
static int WxBeachOut(void);   /* (weather.inc) */
static int W3ObstIn(const C3Course *c, unsigned pos, int lat)   /* (one course's tables: the whole course's - the fences, posts - or the live stretch's - the trees, boulders) */
{   int k = (int)(pos >> 8), q, i; double kp = pos / 256.0; static int old = -1;
    if (old < 0) old = getenv("RR_OLDBIKEREACH") != NULL;   /* (the bike's reach: 45 along the road, 25 across - it was 45 every way, so a lamp post (6) knocked the bike off
                                                               passing 50 units beside it, clear of it on the screen: user note 2026-12-17 City 59 "its clearly hit into this tree but like 5
                                                               segments before it hit" - the street lamp at 55.5, the bike 42 beside its pole; RR_OLDBIKEREACH=1 as before) */
    if (!c->nob || c->obN < c->n) return 0;
    {   /* the other road's solid things where they stand (user note 2026-12-19 City 3240: a rider on B's left paving, between the roads, rode through A's sign post and
           newspaper boxes standing there - A's, so never his): on a split piece each one of the other road taken to the world and measured along / across the rider's
           own road there (frames of both roads: course3d.h C3_PointF; the other road's pieces beside his: pairA / pairB).  RR_OLDOBSTX=1 his own road's only */
        static int oldX = -1; if (oldX < 0) oldX = getenv("RR_OLDOBSTX") != NULL;
        if (!oldX && !C3_OldObstB() && k >= 0 && k < c->n && c->piece[k].layout == 2 && c->frame && c->frameB) {
            const C3Frame *Fm = g_w3obRoad ? c->frameB : c->frame, *Fo = g_w3obRoad ? c->frame : c->frameB; float P[3], E[3];
            int ko = g_w3obRoad ? (c->pairA ? c->pairA[k] : k) : (c->pairB ? c->pairB[k] : k), kk = k + 1 < c->n ? k + 1 : k;
            double th = Fm[k].heading + (Fm[kk].heading - Fm[k].heading) * (kp - k), cs = cos(th), sn = sin(th);
            C3_PointF(c, Fm, kp, lat, 0, P);
            for (q = ko - 2; q <= ko + 2; q++) if (q >= 0 && q < c->n && c->piece[q].layout == 2) for (i = 0; i < c->nob[q]; i++) { const float *e = c->ob[q][i]; int snow = e[2] >= C3_OBSNOW;
                double dx, dz, da, dl, r0 = e[2] - (snow ? C3_OBSNOW : 0), r = r0 + 45, ra = r0 + (old ? 45 : 25);
                if (e[3] < 0 && WxBeachOut()) continue;   /* (people's things, the beach empty) */
                if ((int)e[4] == g_w3obRoad) continue;   /* (his own road's: below) */
                C3_PointF(c, Fo, e[0], e[1], 0, E); dx = E[0] - P[0]; dz = E[2] - P[2];
                dl = dx * cs - dz * sn; da = dx * sn + dz * cs;   /* (across: the road's right (cos, -sin); along: square to it) */
                {   double l0, l1; int on = C3_ObstClear(c, kp, g_w3obRoad, &l0, &l1);   /* (none in his own lanes - where the roads still touch at a split, the
                                                                     other's verge things stood in them, Sierra 390: C3_Obst keeps every road's own lanes clear the same way) */
                    if (on && lat + dl > l0 + 10 && lat + dl < l1 - 10) continue; }
                if ((da * da) / (r * r) + (dl * dl) / (ra * ra) < 1) { static int lg = -1; if (lg < 0) lg = getenv("RR_OBSTLOG") != NULL;
                    if (lg) LOG("obstacle: the bike at %.2f x %d (road %d) hit the other road's at %.2f x %.0f r %.0f", kp, lat, g_w3obRoad, e[0], e[1], r0);
                    if (snow) g_w3snowPuff = 1;
                    return 1; } } } }
    for (q = k - 1; q <= k + 1; q++) if (q >= 0 && q < c->n) for (i = 0; i < c->nob[q]; i++) { const float *e = c->ob[q][i]; int snow = e[2] >= C3_OBSNOW; double da = (e[0] - kp) * c->L, dl = e[1] - lat, r0 = e[2] - (snow ? C3_OBSNOW : 0), r = r0 + 45, ra = r0 + (old ? 45 : 25);
        if (c->piece[q].layout == 2 ? (int)e[4] != g_w3obRoad : g_w3obRoad && e[4] != 0) continue;   /* (a split piece: his own road's only - the other's above; past the split, the one road's) */
        if ((da * da) / (r * r) + (dl * dl) / (ra * ra) < 1 && !(e[3] < 0 && WxBeachOut())) { static int lg = -1; if (lg < 0) lg = getenv("RR_OBSTLOG") != NULL; if (lg) LOG("obstacle: the bike at %.2f x %d hit piece %.2f x %.0f r %.0f%s road %d", kp, lat, e[0], e[1], r - 45, snow ? " (snow)" : "", g_w3obRoad);
            if (snow) g_w3snowPuff = 1;   /* (a snowman, a drift: a burst of snow - W3Splash; user note 2026-12-15 Sierra 3577 "if someone rides into a snowman or a mound snow mist occurs") */
            return 1; } }   /* (test switch RR_OBSTLOG=1) */
    return 0; }
/* the solid things shown (user 2026-12-16 "a new mode from the editor for player drive that shows the obstacles and their hitbox with a transparency" - the Course Editor's
   "Hitboxes" tick, RR_SHOWOBST=1): each one RR_ObstacleAt would knock the bike off at, from the eye to W3_OBSTSHOW pieces ahead, as a see-through column standing on
   the ground - its radius the hit's (the thing's own; the bike's 45 on top is not drawn), red; snow (a snowman, a drift: a burst, not a crash) light blue; a fallen boulder
   orange.  Carriageway A's only, as the hits */
#define W3_OBSTSHOW 60
#define W3_OBSTVX (72 * 2400)
static int W3ObstShowOn(void) { static int on = -1; if (on < 0) { const char *e = getenv("RR_SHOWOBST"); on = e && *e == '1'; } return on; }
static int W3ObstColumnE(R3Vert *v, int cap, double q, double u, double r, double ra, double ht, unsigned col, unsigned top)   /* an 8-sided column at piece position q, lateral u, r across, ra along: 72 vertices */
{   float b[8][3], t[8][3], c[3]; int i, nv = 0; double g = 0; int k = (int)floor(q);
    if (cap < 72 || k < 0 || k >= g_w3c.n) return 0;
    g = C3_GroundAt(&g_w3c, k, 0, u) - 4;
    for (i = 0; i < 8; i++) { double a = i * 3.14159265 / 4, du = cos(a) * r, dq = sin(a) * ra / g_w3c.L;
        C3_PointF(&g_w3c, W3Fr(), q + dq, u + du, g, b[i]); C3_PointF(&g_w3c, W3Fr(), q + dq, u + du, g + ht, t[i]); }
    C3_PointF(&g_w3c, W3Fr(), q, u, g + ht, c);
    for (i = 0; i < 8; i++) { int j = (i + 1) & 7, m; const float *P[6] = { b[i], b[j], t[j], b[i], t[j], t[i] };
        for (m = 0; m < 6; m++) { R3Vert *o = &v[nv++]; o->x = P[m][0]; o->y = P[m][1]; o->z = P[m][2]; o->u = o->v = 0.5f; o->rgba = col; o->tex = 0; o->ox = o->oy = 0; }
        { const float *Q[3] = { t[i], t[j], c }; for (m = 0; m < 3; m++) { R3Vert *o = &v[nv++]; o->x = Q[m][0]; o->y = Q[m][1]; o->z = Q[m][2]; o->u = o->v = 0.5f; o->rgba = top; o->tex = 0; o->ox = o->oy = 0; } } }
    return nv; }
static int W3ObstColumn(R3Vert *v, int cap, double q, double u, double r, double ht, unsigned col, unsigned top) { return W3ObstColumnE(v, cap, q, u, r, r, ht, col, top); }
static int W3ObstShowOldB(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDOBSTSHOWB") != NULL; return old; }   /* (the solid things are carriageway A's only (C3_Obst c->obH)
                                                and riders on B are never checked against them (race\player_control.c PlayerOnB, physics.c); with the camera on B a split piece's columns
                                                were drawn at A's laterals in B's lanes - user note 2026-12-17 Napa 865 "seems to be a hitbox on the road with no sprite?" (A's dirt
                                                boulders, C3_DirtRocks, beside A ~18000 away); RR_OLDOBSTSHOWB=1 as before) */
static int W3ObstShow(R3Vert *v, int cap, double vp)   /* this frame's solid things' columns into v (W3SolidTex, batch alpha 6); returns the vertices */
{   int nv = 0, k, i, pass; unsigned red = W3Rgba(1.0f, 0.12f, 0.08f, 0.18f), redT = W3Rgba(1.0f, 0.3f, 0.2f, 0.4f), snow = W3Rgba(0.45f, 0.75f, 1.0f, 0.18f), snowT = W3Rgba(0.6f, 0.85f, 1.0f, 0.4f);
    int k0 = (int)vp - 2, k1 = (int)vp + W3_OBSTSHOW;
    if (!W3ObstShowOn()) return 0;
    for (pass = 0; pass < 2; pass++) { const C3Course *c = pass ? &g_w3c : &g_w3l;   /* (the live stretch's - the trees, rocks - and the whole course's - the fences, posts) */
        if (!c->nob || c->obN < c->n || (!pass && g_w3lo < 0)) continue;
        for (k = k0; k <= k1; k++) if (k >= 0 && k < c->n && !(g_w3camB && c->piece[k].layout == 2 && !W3ObstShowOldB() && C3_OldObstB())) for (i = 0; i < c->nob[k]; i++) { const float *e = c->ob[k][i]; int sn = e[2] >= C3_OBSNOW; double r = e[2] - (sn ? C3_OBSNOW : 0);
            if (e[3] < 0 && WxBeachOut()) continue;
            if (c->piece[k].layout == 2 && (int)e[4] != (g_w3camB ? 1 : 0)) continue;   /* (a split piece: the camera's road's - its frames draw them) */
            nv += W3ObstColumn(v + nv, cap - nv, e[0], e[1], r < 4 ? 4 : r, e[3] > 0 ? e[3] : r > 150 ? 300 : 220, sn ? snow : red, sn ? snowT : redT); } }   /* (a picture's: its own height) */
    for (i = 0; i < g_w3nbo; i++) { double q = g_w3bo[i].q;   /* (fallen boulders) */
        if (q >= k0 && q <= k1) nv += W3ObstColumn(v + nv, cap - nv, q, g_w3bo[i].u, g_w3bo[i].r, 260, W3Rgba(1.0f, 0.6f, 0.1f, 0.18f), W3Rgba(1.0f, 0.7f, 0.2f, 0.4f)); }
    if (g_w3plQ >= 0 && g_frame - g_w3plFr < 3) {   /* the player's bike (user 2026-12-17 "can you also show the hitbox on the player too"): its reach in W3ObstIn - 45 along the road, 25 across
                                                       (RR_OLDBIKEREACH: 45) - green, where the bike is drawn; a red column's edge inside it is a crash */
        static int old = -1; if (old < 0) old = getenv("RR_OLDBIKEREACH") != NULL;
        nv += W3ObstColumnE(v + nv, cap - nv, g_w3plQ, g_w3plU, old ? 45 : 25, 45, 110, W3Rgba(0.15f, 1.0f, 0.25f, 0.18f), W3Rgba(0.3f, 1.0f, 0.4f, 0.4f)); }
    return nv; }
static void W3ObstDumpLive(void)   /* (test switch RR_OBSTDUMP=<k0>[,<k1>]: the live stretch's solid things on those pieces, each piece once) */
{   static int k0 = -2, k1, done; const char *e; int k, i;
    if (k0 == -2) { e = getenv("RR_OBSTDUMP"); k0 = e ? atoi(e) : -1; k1 = k0 + 120; if (e && strchr(e, ',')) k1 = atoi(strchr(e, ',') + 1); done = k0; }
    if (k0 < 0 || g_w3lo < 0 || !g_w3l.nob || g_w3l.obN < g_w3l.n) return;
    for (k = done; k <= k1 && k < g_w3hi - 20 && k < g_w3l.n; k = ++done) if (k >= g_w3lo) for (i = 0; i < g_w3l.nob[k]; i++)
        LOG("obstlive: piece %d (A %d..%d) at %.2f x %.0f r %.0f", k, g_w3l.piece[k].halfA.edgeL, g_w3l.piece[k].halfA.edgeR, g_w3l.ob[k][i][0], g_w3l.ob[k][i][1], g_w3l.ob[k][i][2]); }
/* RR_WoodBridgeAt: 1 = road position pos is on a wooden bridge's deck (course3d.h C3_OnWoodBridge - Napa's streams) - the planks' rumble (race\player_control.c, rrdsound.dll RR_Planks) */
__declspec(dllexport) int __stdcall RR_WoodBridgeAt(unsigned pos, int lat)
{   int on; static int last = -1; (void)lat; if (!g_w3c.piece || g_w3c.n <= 0) return 0;
    on = C3_OnWoodBridge(&g_w3c, &g_w3a, pos / 256.0);
    if (on && (int)(pos >> 8) / 8 != last) { last = (int)(pos >> 8) / 8; LOG("world3d: the player on a wooden bridge at %.2f", pos / 256.0); }
    return on; }
static int W3ObstacleAtT(unsigned pos, int lat); static int g_w3oldObstPos = -1;
/* the game's road position P is the 3D world's piece (P - piece0) / 256 (+ W3Track's offset: W3Place q = vp + depth - 1) - where the bike is drawn, and the pieces
   the solid things' tables count in; the check took P / 256 as that piece, 2 pieces ahead of the bike (piece0 is 2 pieces), so every lamp post, tree
   and fence knocked riders off 2 pieces before they reached it (user 2026-12-17 City 55.5 / 60: "i crashed before the post then i crashed before the
   tree"; found with cdb on RiderApplyHit; RR_OLDOBSTPOS=1 as before) */
__declspec(dllexport) int __stdcall RR_ObstacleAt(unsigned pos, int lat)
{   g_w3obRoad = 0;
    if (g_w3oldObstPos < 0) g_w3oldObstPos = getenv("RR_OLDOBSTPOS") != NULL;
    if (!g_w3oldObstPos) pos = pos - (unsigned)g_w3Piece0 + ((unsigned)g_w3off << 8);
    return W3ObstacleAtT(pos, lat); }
static int W3ObstacleAtT(unsigned pos, int lat)
{   {   static int lg = -1, m; char e[8] = ""; if (lg < 0) { const char *v = getenv("RR_OBSTLOG"); lg = v && v[0] == '2'; } (void)e;   /* (RR_OBSTLOG=2: the bike every 30 calls) */
        if (lg && !(m++ % 30)) { int k = (int)(pos >> 8); LOG("obstacle trace: bike %.2f x %d, live %d..%d (%d here), whole course %d here", pos / 256.0, lat, g_w3lo, g_w3hi,
            g_w3lo >= 0 && g_w3l.nob && k < g_w3l.obN ? g_w3l.nob[k] : -1, g_w3c.nob && k < g_w3c.obN ? g_w3c.nob[k] : -1); } }
    if (g_w3lo >= 0 && W3ObstIn(&g_w3l, pos, lat)) return 1;
    {   int i; double kp = g_w3oldObstPos ? ((double)pos - g_w3Piece0) / 256.0 : pos / 256.0;   /* (a fallen boulder: W3Boulders; pos is already the 3D world's piece) */
        if (!g_w3obRoad) for (i = 0; i < g_w3nbo; i++) { double da = (g_w3bo[i].q - kp) * g_w3c.L, dl = g_w3bo[i].u - lat, r = g_w3bo[i].r + 45; if (da * da + dl * dl < r * r) { LOG("world3d: the player rode into a boulder at %.2f", kp); return 1; } } }
    if (!g_w3c.nob || g_w3c.obN < g_w3c.n) return 0;
    {   static int once; if (!once && g_w3lo >= 0 && getenv("RR_OBSTLOG")) { int a, tot = 0, first = -1, fi = 0; once = 1;   /* (test switch RR_OBSTLOG=1: how many, and one found again) */
            for (a = 0; a < g_w3c.n; a++) { tot += g_w3c.nob[a]; if (first < 0 && g_w3c.nob[a]) first = a; }
            if (first >= 0) { const float *e = g_w3c.ob[first][0]; once = 2; fi = W3ObstacleAtT((unsigned)(e[0] * 256), (int)e[1]); }
            LOG("obstacle: %d in all, the first on piece %d - found again: %d", tot, first, fi);
            {   int lt = 0, lf = -1, lfi = 0; if (g_w3l.nob) for (a = 0; a < g_w3l.obN; a++) { lt += g_w3l.nob[a]; if (lf < 0 && g_w3l.nob[a]) lf = a; }
                if (lf >= 0) { const float *e = g_w3l.ob[lf][0]; lfi = W3ObstIn(&g_w3l, (unsigned)(e[0] * 256), (int)e[1]); }
                LOG("obstacle: the live stretch %d..%d: %d, the first on piece %d (radius %.0f) - found again: %d", g_w3lo, g_w3hi, lt, lf, lf >= 0 ? g_w3l.ob[lf][0][2] : 0.0, lfi); }
            {   int pass, a, j; for (pass = 0; pass < 2; pass++) { const C3Course *c = pass ? &g_w3l : &g_w3c; int nb = 0, fb = -1, fj = 0, onB = 0, onA = 0, sv = g_w3obRoad;   /* (a fork's B's: how many, the first found from B, not from A) */
                    if (!c->nob) continue;
                    for (a = 0; a < c->obN; a++) for (j = 0; j < c->nob[a]; j++) if (c->ob[a][j][4] != 0) { int t, twin = 0; nb++;   /* (the first B has alone - A's own often stand at the same place) */
                        for (t = 0; t < c->nob[a]; t++) if (c->ob[a][t][4] == 0 && fabs(c->ob[a][t][1] - c->ob[a][j][1]) < 200) twin = 1;
                        if (fb < 0 && !twin) { fb = a; fj = j; } }
                    if (fb >= 0) { const float *e = c->ob[fb][fj]; g_w3obRoad = 1; onB = W3ObstIn(c, (unsigned)(e[0] * 256), (int)e[1]); g_w3obRoad = 0; onA = W3ObstIn(c, (unsigned)(e[0] * 256), (int)e[1]); g_w3obRoad = sv; }
                    LOG("obstacle: %s - %d of B's, the first on piece %d x %.0f: from B %d, from A %d (layout %d, %d A things there)", pass ? "the live stretch" : "whole course", nb, fb, fb >= 0 ? c->ob[fb][fj][1] : 0.0, onB, onA,
                        fb >= 0 ? c->piece[fb].layout : -1, fb >= 0 ? c->nob[fb] : 0);
                    if (c->frame && c->frameB) { int inB = 0, inA = 0, tot2 = 0, firstBad = -1;   /* (each road's solid things on a split piece in the OTHER road's lanes - none, or
                                                                                                  RR_OBSTX's cross check would knock riders off in the open road) */
                        for (a = 0; a + 1 < c->obN && a + 1 < c->n; a++) if (c->piece[a].layout == 2) for (j = 0; j < c->nob[a]; j++) { const float *e = c->ob[a][j]; int ob = e[4] != 0, t;
                            const C3Frame *Fs = ob ? c->frameB : c->frame, *Fo = ob ? c->frame : c->frameB; float E[3], P[3]; double best = 1e18, bu = 0;
                            int kc = ob ? (c->pairA ? c->pairA[a] : a) : (c->pairB ? c->pairB[a] : a); const RoadSection *so;
                            tot2++; C3_PointF(c, Fs, e[0], e[1], 0, E);
                            for (t = -16; t <= 16; t++) { double qq = kc + 0.5 + t / 8.0, d2; if (qq < 0 || qq >= c->n - 1) continue; C3_PointF(c, Fo, qq, 0, 0, P);
                                d2 = (E[0] - P[0]) * (E[0] - P[0]) + (E[2] - P[2]) * (E[2] - P[2]); if (d2 < best) { int kq = (int)qq; double th = Fo[kq].heading; best = d2; bu = (E[0] - P[0]) * cos(th) - (E[2] - P[2]) * sin(th); } }
                            so = ob ? &c->piece[kc].halfA : &c->piece[kc].halfB;
                            if (bu > so->edgeL + 10 && bu < so->edgeR - 10) { if (ob) inA++; else inB++; if (firstBad < 0) { firstBad = a; LOG("obstacle:   in the other road: piece %.2f x %.0f road %d -> %.0f across (%d..%d)", e[0], e[1], ob, bu, so->edgeL, so->edgeR); } } }
                        LOG("obstacle: %s - %d solid things on split pieces: %d of A's in B's lanes, %d of B's in A's lanes", pass ? "the live stretch" : "whole course", tot2, inB, inA); }
                    if (fb >= 0) for (a = fb; a < fb + 3; a++) { for (j = 0; j < c->nob[a]; j++) LOG("obstacle:   piece %d: %.2f x %.0f r %.0f road %.0f (A %d..%d, B %d..%d)", a, c->ob[a][j][0], c->ob[a][j][1], c->ob[a][j][2], c->ob[a][j][4],
                        c->piece[a].halfA.edgeL, c->piece[a].halfA.edgeR, c->piece[a].halfB.edgeL, c->piece[a].halfB.edgeR); } } } } }
    return W3ObstIn(&g_w3c, pos, lat); }
/* the same for another rider (user, 2026-12-15 "Yes, AI too": the scenery knocks the AI riders off as well - race\physics.c): RR_ObstacleAt without the snow burst at the
   player's bike (W3Splash throws it up there) */
__declspec(dllexport) int __stdcall RR_ObstacleAtRider(unsigned pos, int lat)
{   int puff = g_w3snowPuff, hit = RR_ObstacleAt(pos, lat); g_w3snowPuff = puff; return hit; }
/* the same for a rider on a fork's B (lat: B's own, as the game has it): B's solid things (course3d.h C3_Obst tags them; user 2026-12-18 "Props on road A or B should
   knock the rider off") - rider 0 the player (the snow burst at his bike), 1 another rider */
__declspec(dllexport) int __stdcall RR_ObstacleAtB(unsigned pos, int lat, int rider)
{   int puff = g_w3snowPuff, hit;
    if (g_w3oldObstPos < 0) g_w3oldObstPos = getenv("RR_OLDOBSTPOS") != NULL;
    if (!g_w3oldObstPos) pos = pos - (unsigned)g_w3Piece0 + ((unsigned)g_w3off << 8);
    g_w3obRoad = 1; hit = W3ObstacleAtT(pos, lat); g_w3obRoad = 0;
    if (rider) g_w3snowPuff = puff;
    return hit; }
/* the bend of a fork's road B as it is drawn at road position pos, in the road data's own units x 256 (a piece's turn x its length); 0x7fffffff where there is no drawn B.  B's path is fitted
   between A's two ends (course3d.h C3_FramesB) - its own curves in the data can be several times that, or the other way: race\physics.c ForkBPush */
__declspec(dllexport) int __stdcall RR_ForkBCurve(unsigned pos)
{   int k, j, n = 0; double sum = 0; if (!g_w3On || !g_w3c.frameB || !g_w3c.piece || g_w3c.L <= 0) return 0x7fffffff;
    k = (int)(pos - (unsigned)g_w3Piece0 + ((unsigned)g_w3off << 8)) >> 8;
    if (k < 1 || k >= g_w3c.n - 1 || g_w3c.piece[k].layout != 2 || (g_w3c.bdead && g_w3c.bdead[k])) return 0x7fffffff;
    for (j = k - 1; j <= k + 1; j++) if (g_w3c.piece[j].layout == 2 && g_w3c.piece[j + 1].layout == 2 && !(g_w3c.bdead && g_w3c.bdead[j + 1])) { double d = g_w3c.frameB[j + 1].heading - g_w3c.frameB[j].heading;   /* (three pieces: no steps) */
        d -= floor(d / (2 * C3_PI) + 0.5) * 2 * C3_PI; sum += d; n++; }
    return n ? (int)floor(sum / n * g_w3c.L * 256 + 0.5) : 0x7fffffff; }
static int W3Trams(R3Vert *v, int cap, double vp)   /* this frame's trams into v (W3TramTex's texture); returns the vertices */
{   Mesh3DOut o; int r, t, tex; double pl = vp + 1.0, L = g_w3c.L, TL = W3_TRAML / L;
    if (g_w3ntr < 0 || g_w3trLd != g_rxLoad || g_w3trExt != g_w3a.ext || g_w3trN != g_w3c.n) W3TramScan();
    if (!g_w3ntr || (tex = W3TramTex()) < 0) return 0;
    o.v = v; o.n = 0; o.cap = cap; o.xf = W3RoadXf; g_w3ntm = 0;
    static int oldSvc = -1; if (oldSvc < 0) oldSvc = getenv("RR_OLDTRAMS") != NULL;
    for (r = 0; r < g_w3ntr; r++) { const W3TramRun *R = &g_w3tr[r]; int len = R->k1 - R->k0 + 1, nt = len / (oldSvc ? W3_TRAMGAP0 : W3_TRAMGAP) + 1;
        double sph[16]; static double prevRaw[64][16]; static unsigned char held[64][16], depot[64][16];
        if (len < TL + 2) continue;   /* (a run shorter than a tram: none) */
        if (nt > 16) nt = 16;
        if (!oldSvc && r < 64) {   /* a service (user note 2026-12-19 City 4110 "can you make the tram appear more often please on the tram tracks"): one every W3_TRAMGAP pieces, each
                                      to the end of the line, waiting there W3_TRAMWAIT, then in again at the start (its depot); one due to leave while the end is in sight waits on there
                                      (and the ones behind it queue) until it is out of sight - none vanishes in view (2026-12-01 "if a tram reaches the end of the line just make it stop.
                                      dont make it disspear").  The old way (RR_OLDTRAMS=1): one every W3_TRAMGAP0, once to the end and parked there - at a line's start none after the
                                      first minutes */
            double span = len - TL, cyc = span + W3_TRAMWAIT, e = R->dir > 0 ? R->k1 + 1 : R->k0, raw[16], lim = span; int ord[16], i, j, seen = e > vp - 4 - TL && e < vp + 140 + TL;
            for (t = 0; t < nt; t++) { double qr; raw[t] = fmod(cyc * (t + 0.5) / nt + g_w3cam.raceTime * W3_TRAMV, cyc);
                if (raw[t] + 1e-9 < prevRaw[r][t]) { if (prevRaw[r][t] > span && seen) held[r][t] = 1; else depot[r][t] = 1; }   /* (due to leave with the end in sight: on at the end;
                                                                     else in again at the start - but not in sight, below) */
                if (!seen && held[r][t]) { held[r][t] = 0; depot[r][t] = 1; }
                qr = R->dir > 0 ? R->k0 + TL + raw[t] : R->k1 + 1 - TL - raw[t];   /* (one back from the depot appears only where nobody looks: out of sight, then on its way) */
                if (depot[r][t] && (qr < vp - 4 - TL || qr > vp + 140 + TL)) depot[r][t] = 0;
                prevRaw[r][t] = raw[t]; ord[t] = t; }
            for (i = 1; i < nt; i++) for (j = i; j > 0; j--) {   /* (along the line from the end back: the ones held there first, then the furthest on) */
                int a = ord[j - 1], b = ord[j]; double ka = held[r][a] ? 1e9 + raw[a] : raw[a], kb = held[r][b] ? 1e9 + raw[b] : raw[b];
                if (kb > ka) { ord[j - 1] = b; ord[j] = a; } else break; }
            for (i = 0; i < nt; i++) { t = ord[i]; if (depot[r][t]) { sph[t] = -1e9; continue; } sph[t] = held[r][t] || raw[t] > lim ? lim : raw[t]; lim = sph[t] - TL * 1.12; if (sph[t] < 0) sph[t] = -1e9; } }   /* (-1e9: no room on the line - in the depot) */
        for (t = 0; t < nt && t < 16; t++) {   /* (each tram wholly on its run - from it entering at the start to it leaving at the end; at the race start half a gap in:
                                                  not on the start line - user's test, 2026-11-20: one crashed the player on the grid) */
            double span = len - TL, ph = !oldSvc && r < 64 ? sph[t] : t * span / nt + span / nt * 0.5 + g_w3cam.raceTime * W3_TRAMV, stop = !oldSvc && r < 64 ? span : span - (nt - 1 - t) * TL * 1.12, q, mid;
            if (ph < -1e8) continue;
            q = (ph = ph < (stop > 0 ? stop : 0) ? ph : (stop > 0 ? stop : 0), R->dir > 0) ? R->k0 + TL + ph : R->k1 + 1 - TL - ph; mid = q - R->dir * TL * 0.5;
            W3RoadPose pose; int s, NS = 8; static const float uvr[3][4] = { { 0, 0, 1, 0.5f }, { 0, 0.5f, 0.25f, 1 }, { 0.25f, 0.5f, 1, 1 } };
            if (g_w3ntm < 256) { g_w3tm[g_w3ntm].mid = mid; g_w3tm[g_w3ntm].u = W3LaneMid((int)mid, R->j); g_w3tm[g_w3ntm].dir = R->dir; g_w3ntm++; }   /* (for RR_TramAt) */
            if (mid < vp - 4 || mid > vp + 140) continue;   /* (out of sight) */
            {   double um = W3LaneMid((int)mid, R->j), lat = 0, cp = vp + W3_EYE - 1.0; int i;   /* (not solid - the riders go through: while the camera or the player's bike is
                                                                                                    inside it, not drawn, rather than the screen filled with it) */
                for (i = 0; i < g_w3ns; i++) if (g_w3s[i].kind == RRO_PLAYER) { lat = g_w3s[i].lat; break; }
                if ((fabs(mid - cp) < TL * 0.5 + 0.4 && fabs(um - g_w3cam.camX) < W3_TRAMW * 0.5 + 80) || (fabs(mid - pl) < TL * 0.5 + 0.2 && fabs(um - lat) < W3_TRAMW * 0.5 + 60)) continue; }
            pose.q = mid; pose.u0 = W3LaneMid((int)mid, R->j); pose.L = L; pose.c = R->dir > 0 ? 1 : -1; pose.s = 0; o.ctx = &pose;
            if (W3Tram2Tex() >= 0) { W3Tram2(&o); continue; }
            {   /* a modern tram (user, 2026-11-21: "the trams need to be abit more rounded or modern looking"): a rounded section - the sides curving into the roof
                   (W3_TRAMR) - in slices along it (bent with the road), and at each end a short nose (W3_TRAMN) drawn in narrower and lower to its front face */
                float ring[2][W3_TRAMRP][2], rv[W3_TRAMRP]; int np = 0, k, e, sl; const float hw = (float)(W3_TRAMW * 0.5), y0 = 25, y1 = (float)W3_TRAMH, Rr = (float)W3_TRAMR;
                const float zb0 = (float)(-W3_TRAML * 0.5 + W3_TRAMN), zb1 = (float)(W3_TRAML * 0.5 - W3_TRAMN);
#define W3_RP(x, y) { ring[0][np][0] = (x); ring[0][np][1] = (y); np++; }
                W3_RP(hw, y0); W3_RP(hw, y1 - Rr); for (k = 1; k <= W3_TRAMNA; k++) { double an = k * 1.5707963 / W3_TRAMNA; W3_RP((float)(hw - Rr + Rr * cos(an)), (float)(y1 - Rr + Rr * sin(an))); }
                for (k = W3_TRAMNA; k >= 1; k--) { double an = k * 1.5707963 / W3_TRAMNA; W3_RP((float)(-(hw - Rr) - Rr * cos(an)), (float)(y1 - Rr + Rr * sin(an))); }
                W3_RP(-hw, y1 - Rr); W3_RP(-hw, y0);
#undef W3_RP
                for (k = 0; k < np; k++) { ring[1][k][0] = ring[0][k][0] * 0.84f; ring[1][k][1] = y0 + (ring[0][k][1] - y0) * 0.94f; rv[k] = 0.5f * (1 - (ring[0][k][1] - y0) / (y1 - y0)); }   /* (the nose's front: narrower, lower) */
                for (sl = -1; sl <= NS; sl++) {   /* -1: the front nose, NS: the back one, 0 .. NS - 1 the body */
                    float za, zb, ua, ub; const float (*ra_)[2] = ring[0], (*rb_)[2] = ring[0];
                    if (sl < 0) { za = (float)(-W3_TRAML * 0.5); zb = zb0; ra_ = ring[1]; ua = uvr[0][0]; ub = uvr[0][0] + 0.02f; }
                    else if (sl == NS) { za = zb1; zb = (float)(W3_TRAML * 0.5); rb_ = ring[1]; ua = uvr[0][2] - 0.02f; ub = uvr[0][2]; }
                    else { za = zb0 + (zb1 - zb0) * sl / NS; zb = zb0 + (zb1 - zb0) * (sl + 1) / NS; ua = uvr[0][0] + 0.02f + (uvr[0][2] - uvr[0][0] - 0.04f) * sl / NS; ub = uvr[0][0] + 0.02f + (uvr[0][2] - uvr[0][0] - 0.04f) * (sl + 1) / NS; }
                    for (k = 0; k + 1 < np; k++) { float A[3], B[3], C[3], D[3], ta[2], tb[2], tc[2], td[2], nn[3], dx = ring[0][k + 1][0] - ring[0][k][0], dy = ring[0][k + 1][1] - ring[0][k][1], ln = sqrtf(dx * dx + dy * dy);
                        int roof = k == W3_TRAMNA + 1;   /* (the flat of the roof, between the two curves) */
                        A[0] = ra_[k][0]; A[1] = ra_[k][1]; A[2] = za; B[0] = rb_[k][0]; B[1] = rb_[k][1]; B[2] = zb; C[0] = rb_[k + 1][0]; C[1] = rb_[k + 1][1]; C[2] = zb; D[0] = ra_[k + 1][0]; D[1] = ra_[k + 1][1]; D[2] = za;
                        nn[0] = ln > 0 ? dy / ln : 0; nn[1] = ln > 0 ? -dx / ln : 1; nn[2] = 0;
                        if (roof) { ta[0] = 0.3f; ta[1] = 0.6f; tb[0] = 0.9f; tb[1] = 0.6f; tc[0] = 0.9f; tc[1] = 0.95f; td[0] = 0.3f; td[1] = 0.95f; }
                        else if (k <= W3_TRAMNA) { ta[0] = ua; ta[1] = rv[k]; tb[0] = ub; tb[1] = rv[k]; tc[0] = ub; tc[1] = rv[k + 1]; td[0] = ua; td[1] = rv[k + 1]; }   /* (the right side: front -> back) */
                        else { ta[0] = ub; ta[1] = rv[k]; tb[0] = ua; tb[1] = rv[k]; tc[0] = ua; tc[1] = rv[k + 1]; td[0] = ub; td[1] = rv[k + 1]; }   /* (the left: the picture mirrored, as before) */
                        Mesh3D_Quad(&o, A, B, C, D, ta, tb, tc, td, nn); } }
                for (e = 0; e < 2; e++) {   /* the front faces: the nose's outline filled, the front picture across it */
                    float z = e ? (float)(W3_TRAML * 0.5) : (float)(-W3_TRAML * 0.5), nz[3] = { 0, 0, e ? 1.0f : -1.0f }, hx = hw * 0.84f, yt = y0 + (y1 - y0) * 0.94f;
                    for (k = 0; k + 1 < np / 2; k++) { int l0 = np - 1 - k, l1 = np - 2 - k; float P0[3], P1[3], P2[3], P3[3], f0[2], f1[2], f2[2], f3[2];   /* (right k, k + 1 and their mirrors on the left: a band of the face) */
                        P0[0] = ring[1][l0][0]; P0[1] = ring[1][l0][1]; P1[0] = ring[1][k][0]; P1[1] = ring[1][k][1]; P2[0] = ring[1][k + 1][0]; P2[1] = ring[1][k + 1][1]; P3[0] = ring[1][l1][0]; P3[1] = ring[1][l1][1];
                        P0[2] = P1[2] = P2[2] = P3[2] = z;
#define W3_FUV(t, P) { t[0] = uvr[1][0] + (uvr[1][2] - uvr[1][0]) * (e ? (hx - P[0]) / (2 * hx) : (P[0] + hx) / (2 * hx)); t[1] = uvr[1][3] + (uvr[1][1] - uvr[1][3]) * (P[1] - y0) / (yt - y0); }   /* (u reversed: the ends read the right way round seen from outside - the destination sign was mirrored, 2026-12-01) */
                        W3_FUV(f0, P0); W3_FUV(f1, P1); W3_FUV(f2, P2); W3_FUV(f3, P3);
#undef W3_FUV
                        Mesh3D_Quad(&o, P0, P1, P2, P3, f0, f1, f2, f3, nz); } } } } }
    return o.n; }
/* ---- falling boulders (user note 2026-11-27, Sierra piece 1609: "in the later mountain areas can you put falling boulders or stones (between L3 and L5) that can crash the
   player if they get hit by them or they run into them") ----
   A course with level markers (the Course Editor's, kindArg 7): past level 2's finish, here and there on a side whose P1 .. P3 is CLIFF (course3d.h C3_GCLIFF), a site - one every
   W3_BGAP pieces at least.  When the camera comes W3_BWAKE pieces before it the boulder breaks off the cliff W3_BUP above its foot, falls to the road's edge (W3_BFALL ticks of
   the race clock), bounces and rolls across, slowing, to a stop on the road - stones with it - and lies there.  Solid from its landing on (RR_ObstacleAt: the player knocked off) */
#define W3_BMAX 96
#define W3_BGAP 160      /* (fewer: user, 2026-11-30 "do less boulders seems like quite abit" - was 70, one site in 4.5 cliff sides, now one in 8) */
#define W3_BWAKE 45.0    /* (it falls this many pieces before the rider - user, 2026-11-30 "the boulders should crash down alot earlier so the player has time to see it and react"; was 24) */
#define W3_BLATE 14.0    /* (not woken nearer than this) */
#define W3_BUP 2200.0
#define W3_BFALL 40.0    /* (ticks: the race clock's - ~30 a second) */
#define W3_BROLL 1500.0  /* (units a second across the road at landing, ~10 m/s) */
#define W3_BTPS 30.0
#define W3_BVX 40000     /* (the vertices a frame: the boulders in sight, their snow) */
#define W3_BDUST 132     /* (the snow a boulder throws: W3Boulders) */
static struct { int k, side, t0, snow; double u0, h0, ul, us, r; unsigned s; } g_w3bs[W3_BMAX]; static int g_w3nbs = -1, g_w3bsN, g_w3bsLastT; static const RrcExtra *g_w3bsExt;
static void W3BoulderScan(void)
{   int k, sd, k2 = -1, last = -100000; g_w3nbs = 0; g_w3bsExt = g_w3a.ext; g_w3bsN = g_w3c.n;
    if (!g_w3a.ext || g_w3a.nground <= C3_GCLIFF) return;
    for (k = 0; k < g_w3c.n && k2 < 0; k++) { const RoadSection *q = &g_w3c.piece[k].halfA; if (q->kindArg[0] == 7 && q->kindArg[1] == 2) k2 = k; }
    if (k2 < 0) return;
    for (k = k2 + 12; k + 12 < g_w3c.n && g_w3nbs < W3_BMAX; k++) for (sd = 0; sd < 2; sd++) {
        const RoadSection *s = &g_w3c.piece[k].halfA; int m; unsigned h = (unsigned)k * 2654435761u ^ (unsigned)sd * 40503u ^ 0x1b873593u; C3Row row; int c, ip;
        if (k - last < W3_BGAP || g_w3c.piece[k].layout == 2 || g_w3c.piece[k + 1].layout == 2) continue;
        if (!getenv("RR_OLDFINOBST") && C3_NearFinish(&g_w3c, k, 110)) continue;   /* (none on the final sprint, as the logs: spot check 2026-12-29 at 4917) */
        if (!((m = C3_SideCells(&g_w3a, s, k, 0, sd, C3_GCLIFF)) & 0x1c)) continue;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; if (h % 100 >= 12) continue;
        for (c = 1; c <= 4 && !(m & (1 << c)); c++) ;
        C3_SectionAt(&g_w3a, s, k, 0, 0, &row); ip = sd ? 8 + c + 1 : 6 - (c + 1);
        g_w3bs[g_w3nbs].k = k; g_w3bs[g_w3nbs].side = sd; g_w3bs[g_w3nbs].t0 = -1; g_w3bs[g_w3nbs].s = h;
        g_w3bs[g_w3nbs].u0 = row.u[ip]; g_w3bs[g_w3nbs].h0 = row.h[ip] + W3_BUP;
        g_w3bs[g_w3nbs].ul = sd ? s->laneEdgeR + 60 : s->laneEdgeL - 60;
        g_w3bs[g_w3nbs].us = s->laneEdgeL + 220 + (s->laneEdgeR - s->laneEdgeL - 440) * ((h >> 8) % 1000) / 1000.0;
        g_w3bs[g_w3nbs].r = g_w3nbs == 0 ? 120 : 46 + (h >> 18) % 22;   /* (one large boulder, the first site; the rest about half the size - user, 2026-12-01 "only do one large boulder please, and reduce the size of them please": all were 95 .. 165) */
        g_w3bs[g_w3nbs].snow = C3_ExtSideHas(&g_w3a, k, 0, sd, 28) || C3_ExtSideHas(&g_w3a, k, 0, !sd, 28);   /* (SNOW painted there: a snow cap on it) */
        g_w3nbs++; last = k; }
    LOG("world3d: %d falling boulder sites past level 2's finish (piece %d)", g_w3nbs, k2); }
static void W3RockMesh(Mesh3DOut *o, double r, double spin, unsigned s)   /* a lumpy rock round the local origin (y up), turned spin about the x axis (rolling); the rock texture
                                                                             (W3BoulderTex) twice round it - its first 2 x NA quads the top (a snow cap: W3Boulders) */
{   enum { NA = 8, NB = 5 }; float P[NB + 1][NA][3]; int i, j; const float rep = (float)(r / 60.0);
    for (i = 0; i <= NB; i++) for (j = 0; j < NA; j++) { double th = 3.14159265 * i / NB, ph = 6.2831853 * j / NA, rr = r * (0.78 + 0.22 * (((s >> ((i * 3 + j) % 24)) & 7) / 7.0)), y, z, x;
        x = rr * sin(th) * cos(ph); y = rr * cos(th); z = rr * sin(th) * sin(ph) * 1.15;
        P[i][j][0] = (float)x; P[i][j][1] = (float)(y * cos(spin) - z * sin(spin)); P[i][j][2] = (float)(y * sin(spin) + z * cos(spin)); }
    for (i = 0; i < NB; i++) for (j = 0; j < NA; j++) { int n = (j + 1) % NA; float nn[3], *a = P[i][j], *b = P[i][n], *c = P[i + 1][n], *d = P[i + 1][j];
        nn[0] = (a[0] + b[0] + c[0] + d[0]) * 0.25f; nn[1] = (a[1] + b[1] + c[1] + d[1]) * 0.25f; nn[2] = (a[2] + b[2] + c[2] + d[2]) * 0.25f;
        { float l = sqrtf(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]); if (l > 0) { nn[0] /= l; nn[1] /= l; nn[2] /= l; } }
        {   float ta[2] = { j * 2.0f / NA * rep, i * 1.0f / NB * rep }, tb[2] = { (j + 1) * 2.0f / NA * rep, ta[1] }, tc[2] = { tb[0], (i + 1) * 1.0f / NB * rep }, td[2] = { ta[0], tc[1] };
            Mesh3D_Quad(o, a, d, c, b, ta, td, tc, tb, nn); } } }
#include "../world3d/fall_rocks.h"
static int W3FRockOn(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDBOULDERS") != NULL; return !old && g_w3a.cliffNTex; }
static void W3FRockMesh(Mesh3DOut *o, R3Vert *v, double r, double spin, unsigned s, unsigned col, int snow)   /* the same modelled in Blender (user 2026-12-27 "the falling boulders can you use blender please"): 4 shapes, tumbling a
                                                                             little sideways too, in the cliffs' rock with its relief (vertex alpha 252, u + 64); snow: on what was its top.  RR_OLDBOULDERS=1 as before */
{   unsigned h = s * 2654435761u; int kd, a, q, e; double cs = cos(spin), sn = sin(spin), y0, tw, ct, st, us = r < 50 ? 170.0 : 340.0;
    h ^= h >> 15; kd = (int)(h % W3_NFROCK); y0 = ((h >> 4) & 255) / 256.0 * 6.2831853; tw = y0 + spin * 0.23; ct = cos(tw); st = sin(tw);
    for (a = 0; a < k_w3FRockN[kd]; a++) { const short (*T)[4] = k_w3FRock[kd][a]; float P[3][3], tc[3][2], nn[3], l; double L0[3]; int ax, n0 = o->n;
        for (q = 0; q < 3; q++) { double x = T[q][0] * 0.001 * r, y = T[q][1] * 0.001 * r, z = T[q][2] * 0.001 * r, x1 = x * ct - z * st, z1 = x * st + z * ct; P[q][0] = (float)x1; P[q][1] = (float)(y * cs - z1 * sn); P[q][2] = (float)(y * sn + z1 * cs); }
        {   double e1[3], e2[3]; for (q = 0; q < 3; q++) { e1[q] = T[1][q] - T[0][q]; e2[q] = T[2][q] - T[0][q]; }
            L0[0] = fabs(e1[1] * e2[2] - e1[2] * e2[1]); L0[1] = fabs(e1[2] * e2[0] - e1[0] * e2[2]); L0[2] = fabs(e1[0] * e2[1] - e1[1] * e2[0]); ax = L0[1] > L0[0] && L0[1] > L0[2] ? 1 : L0[0] > L0[2] ? 0 : 2; }
        for (q = 0; q < 3; q++) { tc[q][0] = (float)(64 + kd * 0.3 + T[q][ax == 0 ? 2 : 0] * 0.001 * r / us); tc[q][1] = (float)(kd * 0.7 - T[q][ax == 1 ? 2 : 1] * 0.001 * r / us); }
        for (q = 0; q < 3; q++) { int i = (q + 1) % 3, j = (q + 2) % 3; nn[q] = (P[1][i] - P[0][i]) * (P[2][j] - P[0][j]) - (P[1][j] - P[0][j]) * (P[2][i] - P[0][i]); }
        l = sqrtf(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]); if (l <= 0) continue;
        if (nn[0] * P[0][0] + nn[1] * P[0][1] + nn[2] * P[0][2] < 0) l = -l;   /* (outwards) */
        for (q = 0; q < 3; q++) nn[q] /= l;
        Mesh3D_Quad(o, P[0], P[1], P[2], P[2], tc[0], tc[1], tc[2], tc[2], nn);
        {   int sw = snow && T[0][1] + T[1][1] + T[2][1] > 1500; unsigned cj = sw ? 0xfff8f6f4u : col; double b = (T[0][3] + T[1][3] + T[2][3]) / 765.0 * (sw ? 1.35 : 1.0);
            for (e = n0; e < o->n; e++) { double g = (v[e].rgba & 0xff) * b / 255.0; unsigned c3 = 0xfc000000u; for (q = 0; q < 3; q++) { double z = ((cj >> (q * 8)) & 255) * g; c3 |= (unsigned)(z > 255 ? 255 : z) << (q * 8); } v[e].rgba = c3; } } } }
static unsigned W3FRockCol(int k, double br)   /* (the colour of the cliff it breaks off: course3d.h C3_CkColour) */
{   double cl[3]; const float *m; int lt, q; unsigned c = 0xff000000u; C3_CkColour(&g_w3c, k, &g_w3a, g_w3a.ground0 + C3_GCLIFF, cl, &lt);
    m = lt == g_w3a.cliffTex - 1 ? C3_TexMean(&g_w3a, lt) : NULL;
    for (q = 0; q < 3; q++) { double z = 255 * br * cl[q] * (m ? m[q] / C3_CKMEAN : 1); c |= (unsigned)(z > 255 ? 255 : z) << (q * 8); }
    return c; }
static int g_w3btex = -1, g_w3btexGen = -1;
static int W3BoulderTex(void)   /* the rocks' texture (W3RockTex) for the falling boulders (made again after the race start drops the renderer's textures) */
{   if (g_w3btexGen != g_w3texGen) { g_w3btex = W3FRockOn() ? R3_Texture(&g_w3r, g_w3a.tex[g_w3a.cliffNTex - 1].gen, 1024, 1024) : g_w3a.rockTex >= 0 ? R3_Texture(&g_w3r, g_rockPx, 128, 128) : -1; g_w3btexGen = g_w3texGen; }
    return g_w3btex >= 0 ? g_w3btex : W3SolidTex(); }
#define W3_BDV 30000
static R3Vert g_w3bdv[W3_BDV]; static int g_w3nbdv;   /* (this frame's snow off the boulders: drawn plain - W3SolidTex) */
static int W3Boulders(R3Vert *v, int cap, double vp)   /* this frame's falling boulders into v (W3BoulderTex), their snow into g_w3bdv; returns the vertices */
{   Mesh3DOut o, od; int i, j, T = g_w3cam.raceTime; double L = g_w3c.L;
    if (g_w3nbs < 0 || g_w3bsExt != g_w3a.ext || g_w3bsN != g_w3c.n) W3BoulderScan();
    g_w3nbo = 0; g_w3nbdv = 0;
    if (!g_w3nbs) return 0;
    if (T < g_w3bsLastT - 5) for (i = 0; i < g_w3nbs; i++) g_w3bs[i].t0 = -1;   /* (a new race: all on their cliffs again) */
    g_w3bsLastT = T;
    o.v = v; o.n = 0; o.cap = cap; o.xf = W3RoadXf; od.v = g_w3bdv; od.n = 0; od.cap = W3_BDV; od.xf = W3RoadXf; g_w3nbdv = 0;
    for (i = 0; i < g_w3nbs; i++) { double dt, u, y, spin, q; int m;
        static double wk = -1, wl; if (wk < 0) { wk = getenv("RR_BWAKE") ? atof(getenv("RR_BWAKE")) : W3_BWAKE; wl = getenv("RR_BWAKE") ? 2 : W3_BLATE; }   /* (test switch RR_BWAKE=<pieces>: woken that near) */
        if (g_w3bs[i].t0 < 0) { if (vp > g_w3bs[i].k - wk && vp < g_w3bs[i].k - wl) { g_w3bs[i].t0 = T; LOG("world3d: a boulder falls at piece %d (%s side)", g_w3bs[i].k, g_w3bs[i].side ? "right" : "left"); } else continue; }
        dt = (T - g_w3bs[i].t0);
        for (m = 0; m < 4; m++) {   /* the boulder, three stones after it */
            double r = m ? g_w3bs[i].r * (0.28 + 0.1 * m) : g_w3bs[i].r, lag = m * 3.0, td = dt - lag, us = g_w3bs[i].us + (m ? ((int)((g_w3bs[i].s >> (m * 5)) % 600) - 300) : 0), D, vr, a, tr, ds;
            unsigned col = m ? 0xffa8b0b8u : 0xff98a0a8u; W3RoadPose pose; int n0;   /* (tints of the rock texture) */
            if (td < 0) continue;
            q = g_w3bs[i].k + 0.5 + (m ? ((int)((g_w3bs[i].s >> (m * 7)) % 100) - 50) / 100.0 : 0);
            if (td < W3_BFALL) { double f = td / W3_BFALL; u = g_w3bs[i].u0 + (g_w3bs[i].ul - g_w3bs[i].u0) * f; y = g_w3bs[i].h0 * (1 - f * f) + r * f * f; spin = f * 3; }   /* (falling) */
            else { tr = (td - W3_BFALL) / W3_BTPS; D = fabs(us - g_w3bs[i].ul); vr = W3_BROLL; a = vr * vr / (2 * (D > 50 ? D : 50));   /* (rolling to a stop at us) */
                ds = tr < vr / a ? vr * tr - 0.5 * a * tr * tr : D; if (ds > D) ds = D;
                u = g_w3bs[i].ul + (us > g_w3bs[i].ul ? ds : -ds); y = r * 0.82 + fabs(sin(tr * 7.0)) * 160 * exp(-tr * 2.2); spin = 3 + ds / r;
                if (g_w3nbo < 96 * 4) { g_w3bo[g_w3nbo].q = q; g_w3bo[g_w3nbo].u = u; g_w3bo[g_w3nbo].r = r * 0.85; g_w3nbo++; } }
            if (q < vp - 3 || q > vp + 150) continue;
            pose.q = q; pose.u0 = u; pose.L = L; pose.c = 1; pose.s = 0; o.ctx = &pose;
            n0 = o.n;
            if (W3FRockOn()) { W3FRockMesh(&o, v, r, g_w3bs[i].side ? -spin : spin, g_w3bs[i].s + m * 977u, W3FRockCol(g_w3bs[i].k, m ? 1.2 : 1.1), g_w3bs[i].snow); for (j = n0; j < o.n; j++) v[j].y += (float)y; continue; }
            W3RockMesh(&o, r, g_w3bs[i].side ? -spin : spin, g_w3bs[i].s + m * 977u);
            for (j = n0; j < o.n; j++) { unsigned g = v[j].rgba & 0xff, cj = g_w3bs[i].snow && j - n0 < 8 * 6 * (m ? 1 : 2) ? 0xfff4f2f0u : col;   /* (the cap: the top ring - two on the boulder itself) */
                v[j].rgba = 0xff000000u | ((((cj >> 16) & 255) * g / 255) << 16) | ((((cj >> 8) & 255) * g / 255) << 8) | ((cj & 255) * g / 255);
                v[j].y += (float)y; } }
        {   /* the landslide's snow (user, 2026-11-30: "add snow particle effects to the boulders to show its a landslide effect when they drop"): a powder trail off the boulder as it
               falls, a burst where it lands, spray behind it as it rolls - small tumbling lumps, snow where SNOW is painted, grey-brown dust elsewhere; nothing solid */
            int pn; W3RoadPose dpose; unsigned pc = g_w3bs[i].snow ? 0xfff4f4f4u : 0xff7c8c9cu; double td0 = dt - W3_BFALL, ql = g_w3bs[i].k + 0.5;
            if (ql > vp - 3 && ql < vp + 150) for (pn = 0; pn < W3_BDUST; pn++) {
                unsigned hn = g_w3bs[i].s * 2654435761u ^ (unsigned)pn * 2246822519u; double t, life, pu, pq, py, sz, vu, vq, vy; int fall = pn < W3_BDUST / 3, n0, j2;
                hn ^= hn >> 15; hn *= 2246822519u; hn ^= hn >> 13;
                vu = (double)((int)(hn % 1400) - 700); vq = ((int)((hn >> 11) % 900) - 450) / L; vy = 250 + (hn >> 20) % 800;
                if (fall) {   /* (the trail: born along the fall, drifting down and out) */
                    double fb = (double)(pn % (W3_BDUST / 3)) / (W3_BDUST / 3), tb = fb * W3_BFALL, f = fb; if (dt < tb) continue;
                    t = (dt - tb) / W3_BTPS; life = 0.9; if (t > life) continue;
                    pu = g_w3bs[i].u0 + (g_w3bs[i].ul - g_w3bs[i].u0) * f + vu * 0.25 * t; pq = ql + vq * 0.3 * t; py = g_w3bs[i].h0 * (1 - f * f) + g_w3bs[i].r * f * f - 120 * t; }
                else if (pn < W3_BDUST * 5 / 6) {   /* (the burst where it lands) */
                    t = td0 / W3_BTPS - ((hn >> 5) % 30) / 100.0; life = 1.7; if (t < 0 || t > life) continue;
                    pu = g_w3bs[i].ul + vu * 0.7 * t * (1 - 0.25 * t); pq = ql + vq * t; py = 20 + vy * t - 0.5 * 1500 * t * t; if (py < 0) continue; }
                else {   /* (the spray as it rolls: thrown up behind it) */
                    double tr2 = td0 / W3_BTPS - ((hn >> 5) % 120) / 100.0, D = fabs(g_w3bs[i].us - g_w3bs[i].ul), ds; if (tr2 < 0) continue;
                    t = td0 / W3_BTPS - tr2; life = 0.7; if (t > life) continue;
                    ds = W3_BROLL * tr2; if (ds > D) continue;
                    pu = g_w3bs[i].ul + (g_w3bs[i].us > g_w3bs[i].ul ? ds : -ds) + vu * 0.2 * t; pq = ql + vq * 0.4 * t; py = 10 + vy * 0.6 * t - 0.5 * 1500 * t * t; if (py < 0) continue; }
                sz = (11 + (hn >> 26) % 24) * (1.0 - 0.6 * t / life);
                dpose.q = pq; dpose.u0 = pu; dpose.L = L; dpose.c = 1; dpose.s = 0; od.ctx = &dpose; n0 = od.n;
                {   float P[8][3]; int q2; static const int fc[6][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 5, 7, 3 } }; static const float t0[2] = { 0, 0 };
                    static const float shd[6] = { 0.80f, 0.86f, 0.62f, 1.0f, 0.74f, 0.92f };   /* (each face its own shade: lumps, not flat white cards) */
                    double sa = t * 5 + pn, ca = cos(sa), sna = sin(sa), sb = t * 3.7 + pn * 0.7, cb = cos(sb), snb = sin(sb), br = 0.84 + 0.16 * ((hn >> 3) % 100) / 100.0;
                    for (q2 = 0; q2 < 8; q2++) { double x0 = (q2 & 1 ? sz : -sz), y0 = (q2 & 2 ? sz * 0.8 : -sz * 0.8), z0 = (q2 & 4 ? sz : -sz), x1 = x0 * ca - z0 * sna, z1 = x0 * sna + z0 * ca;
                        P[q2][0] = (float)x1; P[q2][1] = (float)(y0 * cb - z1 * snb); P[q2][2] = (float)(y0 * snb + z1 * cb); }
                    for (q2 = 0; q2 < 6; q2++) { float nn[3] = { 0, 1, 0 }; int e0 = od.n, e;
                        Mesh3D_Quad(&od, P[fc[q2][0]], P[fc[q2][1]], P[fc[q2][2]], P[fc[q2][3]], t0, t0, t0, t0, nn);
                        for (e = e0; e < od.n; e++) { double f = shd[q2] * br; g_w3bdv[e].rgba = 0xff000000u | (unsigned)(((pc >> 16) & 255) * f) << 16 | (unsigned)(((pc >> 8) & 255) * f) << 8 | (unsigned)((pc & 255) * f); } } }
                for (j2 = n0; j2 < od.n; j2++) g_w3bdv[j2].y += (float)py; } } }
    g_w3nbdv = od.n;
    return o.n; }
/* ---- seagulls (user, 2026-11-29: "can you do seagulls and birds where the beach / sand / ocean tiles are flying around and perching on fences and posts") ----
   Flocks: every W3_GGAP pieces or so where a side has BEACH or SURF painted (course3d.h C3_GBEACH / C3_GSURF), a few gulls circling and gliding over the sand and the sea there,
   wings beating now and then.  Perched: on the posts, the lifeguard towers' roofs and the beach walls' capstones the course recorded (C3_Perch), one in two - each flies up and
   away as the rider comes within W3_GFLEE pieces.  Drawn each frame round the camera (solid colours, lit as the boulders); nothing solid, nothing in the race changes */
#define W3_GMAX 160
#define W3_GGAP 22
#define W3_GFLEE 2.5
#define W3_GVX 24000
static struct { int k; double u, h, r; unsigned s; int n; } g_w3gs[W3_GMAX]; static int g_w3ngs = -1, g_w3gsN; static const RrcExtra *g_w3gsExt;
static void W3GullScan(void)
{   int k, sd, last = -1000; g_w3ngs = 0; g_w3gsExt = g_w3a.ext; g_w3gsN = g_w3c.n;
    if (!g_w3a.ext || g_w3a.nground <= C3_GSURF) return;
    for (k = 0; k + 2 < g_w3c.n && g_w3ngs < W3_GMAX; k++) for (sd = 0; sd < 2 && g_w3ngs < W3_GMAX; sd++) {
        unsigned h = (unsigned)k * 2654435761u ^ (unsigned)sd * 0x27d4eb2du ^ 0x5bd1e995u; C3Row row;
        if (k - last < W3_GGAP || !(C3_ExtSideHas(&g_w3a, k, 0, sd, C3_GBEACH) || C3_ExtSideHas(&g_w3a, k, 0, sd, C3_GSURF))) continue;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; if (h % 100 >= 70) continue;
        C3_SectionAt(&g_w3a, &g_w3c.piece[k].halfA, k, 0, 0, &row);
        g_w3gs[g_w3ngs].k = k; g_w3gs[g_w3ngs].u = row.u[sd ? 12 : 2]; g_w3gs[g_w3ngs].h = row.h[sd ? 12 : 2] > 0 ? row.h[sd ? 12 : 2] : 0;
        g_w3gs[g_w3ngs].r = 700 + (h >> 8) % 1100; g_w3gs[g_w3ngs].s = h; g_w3gs[g_w3ngs].n = 3 + (int)((h >> 20) % 5); g_w3ngs++; last = k; }
    LOG("world3d: %d seagull flocks over the beaches", g_w3ngs); }
/* a gull at local (x, y, z) (x right, z forward along the road, y up), heading yaw (0 = along the road), wings flap (radians, + up; folded: perched), body pitch */
static void W3GullMesh(Mesh3DOut *o, double x, double y, double z, double yaw, double flap, int perched, double pitch, unsigned s)
{   static const float t0[2] = { 0, 0 }; double cy = cos(yaw), sy = sin(yaw), cp = cos(pitch), sp = sin(pitch); int i, n0 = o->n;
    float P[12][3], nn[3] = { 0, 1, 0 };
    /* (local gull points: f forward, r right, up) */
    static const float B[8][3] = { { 0, 0, 30 }, { -7, 0, 6 }, { 0, 7, 6 }, { 7, 0, 6 }, { 0, -6, 6 }, { 0, 0, -28 }, { 0, 12, 40 }, { 0, 10, 46 } };   /* nose, sides, top, bottom, tail, head top, beak */
    double ws = perched ? 0.15 : 1.0, span = 62 * ws, ch = 20;
    #define W3G_P(dst, f, r, u) { double ff = (f), rr = (r), uu = (u), u2 = uu * cp + ff * sp, f2 = ff * cp - uu * sp; (dst)[0] = (float)(x + rr * cy + f2 * sy); (dst)[1] = (float)(y + u2); (dst)[2] = (float)(z - rr * sy + f2 * cy); }
    for (i = 0; i < 8; i++) W3G_P(P[i], B[i][2] * (perched ? 0.85 : 1.0), B[i][0], B[i][1] + (perched ? 6 : 0));
    W3G_P(P[8], perched ? 34 : 38, 0, perched ? 22 : 8); W3G_P(P[9], perched ? 26 : 30, 0, perched ? 14 : 2);   /* (the head, a little up when perched) */
    Mesh3D_Quad(o, P[0], P[3], P[5], P[2], t0, t0, t0, t0, nn); Mesh3D_Quad(o, P[0], P[2], P[5], P[1], t0, t0, t0, t0, nn);   /* the body: top halves */
    Mesh3D_Quad(o, P[0], P[1], P[5], P[4], t0, t0, t0, t0, nn); Mesh3D_Quad(o, P[0], P[4], P[5], P[3], t0, t0, t0, t0, nn);   /* bottom halves */
    Mesh3D_Tri(o, P[0], P[8], P[2], t0, t0, t0, nn); Mesh3D_Tri(o, P[2], P[8], P[0], t0, t0, t0, nn);   /* the head */
    { int nb = o->n; float bk[3]; W3G_P(bk, (perched ? 34 : 38) + 14, 0, perched ? 18 : 5); Mesh3D_Tri(o, P[8], bk, P[0], t0, t0, t0, nn); Mesh3D_Tri(o, P[0], bk, P[8], t0, t0, t0, nn);
      for (i = nb; i < o->n; i++) { unsigned g = o->v[i].rgba & 0xff; o->v[i].rgba = 0xff000000u | ((40u * g / 255) << 16) | ((170u * g / 255) << 8) | (230u * g / 255); } }   /* (the beak: yellow) */
    for (i = n0; i < o->n; i++) { unsigned g = o->v[i].rgba & 0xff; if ((o->v[i].rgba & 0x00ffffffu) == (g | (g << 8) | (g << 16))) o->v[i].rgba = 0xff000000u | ((246u * g / 255) << 16) | ((246u * g / 255) << 8) | (246u * g / 255); }   /* (white) */
    {   int side; for (side = -1; side <= 1; side += 2) {   /* the wings: the inner half grey, the outer half beating further, black-tipped */
            double a1 = flap, a2 = flap * 1.6, e1 = span * 0.5, w0[3], w1[3]; float A[3], Bq[3], C[3], D[3], E[3], F[3]; int m0;
            w0[0] = side * (6 + e1 * cos(a1)); w0[1] = 4 + e1 * sin(a1);
            w1[0] = w0[0] + side * e1 * cos(a2); w1[1] = w0[1] + e1 * sin(a2);
            W3G_P(A, 12, side * 6, 4); W3G_P(Bq, -6, side * 6, 4); W3G_P(C, -4 - ch * 0.2, w0[0], w0[1]); W3G_P(D, 12 + ch * 0.1, w0[0], w0[1]);
            W3G_P(E, -2 - ch * 0.3, w1[0], w1[1]); W3G_P(F, 6, w1[0], w1[1]);
            m0 = o->n; Mesh3D_Quad(o, A, Bq, C, D, t0, t0, t0, t0, nn); Mesh3D_Quad(o, D, C, Bq, A, t0, t0, t0, t0, nn);
            for (i = m0; i < o->n; i++) { unsigned g = o->v[i].rgba & 0xff; o->v[i].rgba = 0xff000000u | ((200u * g / 255) << 16) | ((196u * g / 255) << 8) | (190u * g / 255); }
            m0 = o->n; Mesh3D_Quad(o, D, C, E, F, t0, t0, t0, t0, nn); Mesh3D_Quad(o, F, E, C, D, t0, t0, t0, t0, nn);
            for (i = m0; i < o->n; i++) { unsigned g = o->v[i].rgba & 0xff, k2 = (i - m0) % 6 < 3 ? 60u : 150u; o->v[i].rgba = 0xff000000u | ((k2 * g / 255) << 16) | ((k2 * g / 255) << 8) | (k2 * g / 255); } } }
    #undef W3G_P
    (void)s; }
/* the gulls as sprites (user, 2026-12-03: "the seagulls should be sprites too please"): a drawn picture atlas, four 64 x 64 frames - 0 perched (side on, facing right),
   1 wings up, 2 gliding, 3 wings down (seen from the front, a little below) - camera-facing billboards; RR_GULL3D=1: the old modelled gulls (W3GullMesh) */
static unsigned *g_w3gullPx; static int W3GullHd(void);
static int W3GullTex(void)
{   static int tex = -1, gen = -1; static unsigned px[256 * 64]; int f, x, y;
    if (tex >= 0 && gen == g_w3texGen) return tex;
    if (W3GullHd()) { tex = R3_Texture(&g_w3r, g_w3gullPx, 640, 512); gen = g_w3texGen; return tex; }
    memset(px, 0, sizeof px);
    #define W3G_SET(X, Y, C) { int xx_ = (X), yy_ = (Y); if (xx_ >= 0 && xx_ < 64 && yy_ >= 0 && yy_ < 64) px[yy_ * 256 + f * 64 + xx_] = (C); }
    #define W3G_RGB(R, G, B) (0xff000000u | ((unsigned)(B) << 16) | ((unsigned)(G) << 8) | (unsigned)(R))
    for (f = 0; f < 4; f++) {
        if (f == 0) {   /* perched: legs, the body (white below, grey back and folded wing, black tip at the tail), the head, the beak */
            for (y = 46; y < 58; y++) { W3G_SET(27, y, W3G_RGB(222, 150, 120)); W3G_SET(33, y, W3G_RGB(222, 150, 120)); }
            for (x = 24; x < 38; x++) W3G_SET(x, 58, W3G_RGB(210, 140, 110));
            for (y = 24; y < 50; y++) for (x = 6; x < 60; x++) { double bx = (x - 30) / 17.0, by = (y - 39) / 9.5, hx = (x - 45) / 7.5, hy = (y - 28) / 7.5, wx = (x - 25) / 16.0, wy = (y - 35) / 6.0;
                double shade = 0.86 + 0.14 * (1 - (y - 24) / 26.0);
                if (bx * bx + by * by < 1 || hx * hx + hy * hy < 1) W3G_SET(x, y, W3G_RGB((int)(246 * shade), (int)(246 * shade), (int)(248 * shade)));
                if (wx * wx + wy * wy < 1 && y < 40) W3G_SET(x, y, x < 15 ? W3G_RGB(34, 34, 38) : W3G_RGB(168, 174, 182)); }
            for (x = 6; x < 15; x++) for (y = 36; y < 41; y++) if ((x - 6) * 5 > (40 - y) * 9 - 18) W3G_SET(x, y, W3G_RGB(40, 40, 44));   /* (the black tail tip) */
            W3G_SET(47, 26, W3G_RGB(20, 20, 20)); W3G_SET(48, 26, W3G_RGB(20, 20, 20));   /* the eye */
            for (x = 51; x < 61; x++) { int hw = (61 - x) / 4; for (y = 29 - hw; y <= 29 + hw; y++) W3G_SET(x, y, x == 55 && y >= 29 ? W3G_RGB(210, 40, 30) : W3G_RGB(244, 200, 40)); } }
        else {   /* flying, from the front: two wings out from the shoulders - elbow and tip up (1), level with a little droop (2), down (3) - grey, black tips; the body, the head */
            static const double el[4] = { 0, 18, 29, 40 }, tp[4] = { 0, 8, 33, 52 }; int s;
            for (s = -1; s <= 1; s += 2) { double t;
                for (t = 0; t <= 1; t += 0.004) { double px_ = t < 0.45 ? 32 + s * (4 + 14 * t / 0.45) : 32 + s * (18 + 13 * (t - 0.45) / 0.55), py_ = t < 0.45 ? 32 + (el[f] - 32) * t / 0.45 : el[f] + (tp[f] - el[f]) * (t - 0.45) / 0.55;
                    int th = (int)(5.5 - 4.0 * t), k; unsigned col = t > 0.72 ? W3G_RGB(36, 36, 40) : W3G_RGB(190 + (int)(30 * t), 196 + (int)(30 * t), 204 + (int)(28 * t));
                    for (k = -th / 2; k <= th - th / 2; k++) W3G_SET((int)px_, (int)py_ + k, col); } }
            for (y = 22; y < 46; y++) for (x = 24; x < 41; x++) { double bx = (x - 32) / 5.5, by = (y - 35) / 9.0, hx = (x - 32) / 4.5, hy = (y - 25) / 4.5;
                if (bx * bx + by * by < 1 || hx * hx + hy * hy < 1) W3G_SET(x, y, W3G_RGB(244, 244, 246)); }
            W3G_SET(32, 28, W3G_RGB(244, 200, 40)); W3G_SET(32, 29, W3G_RGB(244, 200, 40)); W3G_SET(31, 24, W3G_RGB(20, 20, 20)); W3G_SET(33, 24, W3G_RGB(20, 20, 20)); } }
    #undef W3G_SET
    #undef W3G_RGB
    tex = R3_Texture(&g_w3r, px, 256, 64); gen = g_w3texGen; return tex; }
/* the gulls as pictures (Blender, hd\\beach\\GULL.png: 5 x 4 of 128 - across: seen from the front, front quarter, side (facing right), back quarter, back; down: wings up, gliding, wings down, standing) - the drawn ones
   were flat white shapes with two dots (spot check 2026-12-29 at Pacific 4046); no picture or RR_OLDGULL=1: as before */

static int W3GullHd(void)
{   static int tried; int d; if (!tried) { tried = 1; if (!getenv("RR_OLDGULL")) for (d = 0; d < g_mwNDir && !g_w3gullPx; d++) { char p[MAX_PATH]; _snprintf(p, sizeof p - 1, "%s\\hd\\beach\\GULL.png", g_mwDir[d]); p[sizeof p - 1] = 0; g_w3gullPx = C3G_LoadPng(p, 640, 512); } }
    return g_w3gullPx != NULL; }
static int W3GullSprite(R3Vert *o, int n, int cap, const float *w, int frame, int mirror, float hw, float y0, float y1)   /* one gull billboard at world w: offsets -hw .. hw across, y0 .. y1 up */
{   static const int o6[6] = { 0, 3, 1, 1, 3, 2 }; int j; float u0 = frame * 0.25f + 0.002f, u1 = u0 + 0.246f;
    if (n + 6 > cap) return n;
    for (j = 0; j < 6; j++) { int q = o6[j]; R3Vert *v = &o[n++]; int lf = q == 0 || q == 3;
        v->x = w[0]; v->y = w[1]; v->z = w[2]; v->rgba = 0xffffffffu; v->tex = 0;
        v->ox = lf ? -hw : hw; v->oy = q < 2 ? y0 : y1; if (v->ox == 0 && v->oy == 0) v->oy = 0.01f;
        v->u = (lf != !mirror) ? u1 : u0; v->v = q < 2 ? 1.0f : 0.0f; }
    return n; }
static int g_w3gull3d = -1;   /* (RR_GULL3D=1: the modelled gulls, W3SolidTex; else sprites, W3GullTex) */
static const double g_w3gullEye = 0;   /* (the camera's lateral: near enough the road's middle) */
static void W3GullAt(Mesh3DOut *o, W3RoadPose *pose, double x, double y, double z, double yaw, double flap, int perched, double pitch, unsigned s)   /* a gull: the model or its sprite */
{   float l[3], w[3]; int fr;
    if (g_w3gull3d) { W3GullMesh(o, x, y, z, yaw, flap, perched, pitch, s); return; }
    l[0] = (float)x; l[1] = (float)y; l[2] = (float)z; W3RoadXf(pose, l, w);
    if (W3GullHd()) {   /* (yaw 0: along the road, away from the rider: its back) */
        double a = yaw - atan2(x + pose->u0 - g_w3gullEye, 1500), m = a - 6.283185307 * floor(a / 6.283185307 + 0.5); int mir = m < 0, col = 4 - (int)(fabs(m) / 0.785398163 + 0.5), row = perched ? 3 : flap > 0.25 ? 0 : flap < -0.2 ? 2 : 1, n = o->n, i; float hw = perched ? 40.0f : 78.0f, y0 = perched ? -14.0f : -74.0f, y1 = y0 + 2 * hw;
        if (col < 0) col = 0; if (perched && pitch > -0.2) y1 -= 5;
        o->n = W3GullSprite(o->v, o->n, o->cap, w, 0, 0, hw, y0, y1);
        for (i = n; i < o->n; i++) { R3Vert *v = &o->v[i]; float uu = v->ox > 0 ? 0.992f : 0.008f; if (mir) uu = 1 - uu; v->u = (col + uu) / 5; v->v = (row + (v->v > 0.5f ? 0.992f : 0.008f)) / 4; }
        return; }
    if (perched) { o->n = W3GullSprite(o->v, o->n, o->cap, w, 0, sin(yaw) < 0, 34, -2, 66 - (pitch > -0.2 ? 6 : 0)); return; }   /* (pecking: a little lower) */
    fr = flap > 0.25 ? 1 : flap < -0.2 ? 3 : 2;
    o->n = W3GullSprite(o->v, o->n, o->cap, w, fr, sin(yaw) < 0, 62, -58, 66); }
static int WxWeather(void);
static int W3Birds(R3Vert *v, int cap, double vp)   /* this frame's seagulls into v (none at night, in rain or snow - user 2026-12-28 "seagulls are not out at night or when its raining"; W3GullTex - RR_GULL3D=1: W3SolidTex); returns the vertices */
{   Mesh3DOut o; int i, j, k; double T = g_w3cam.raceTime / 30.0, L = g_w3c.L; W3RoadPose pose; const C3Course *pc = g_w3lo >= 0 && g_w3l.npc ? &g_w3l : &g_w3c;
    static int off = -1; if (off < 0) off = getenv("RR_NOGULLS") != NULL; if (off) return 0;   /* (test switch RR_NOGULLS=1: none) */
    float dk = WxDark(); if (dk > 0.5f || WxWeather() != 0) return 0;
    if (g_w3gull3d < 0) g_w3gull3d = getenv("RR_GULL3D") != NULL;
    if (g_w3ngs < 0 || g_w3gsExt != g_w3a.ext || g_w3gsN != g_w3c.n) W3GullScan();
    o.v = v; o.n = 0; o.cap = cap; o.xf = W3RoadXf; pose.L = L; pose.c = 1; pose.s = 0; o.ctx = &pose;
    for (i = 0; i < g_w3ngs; i++) { if (dk > 0.1f + 0.08f * (i % 5)) continue;   /* (off home at dusk, flock by flock) */   /* the flocks: each gull on its own circle round the flock's middle, gliding, flapping in bursts */
        if (g_w3gs[i].k < vp - 6 || g_w3gs[i].k > vp + 130) continue;
        for (j = 0; j < g_w3gs[i].n; j++) { unsigned h = g_w3gs[i].s ^ (unsigned)(j + 1) * 0x9e3779b9u; double r, w, ph, th, alt, x, z, yaw, beat, fl;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
            r = g_w3gs[i].r * (0.45 + 0.55 * ((h >> 4) % 1000) / 1000.0); w = (0.18 + 0.12 * ((h >> 14) % 100) / 100.0) * ((h & 1) ? 1 : -1); ph = ((h >> 20) % 628) / 100.0;
            th = ph + w * T; alt = g_w3gs[i].h + 650 + (h >> 9) % 900 + 120 * sin(T * 0.7 + ph);
            x = r * sin(th); z = r * cos(th) * 1.6; yaw = atan2(w * cos(th), -w * 1.6 * sin(th));   /* (an oval, longer along the road; heading its tangent) */
            beat = sin(T * 0.9 + ph * 3); fl = beat > 0.3 ? 0.55 * sin(T * 11.0 + ph) : 0.12 + 0.05 * sin(T * 2 + ph);   /* (beating now and then, else gliding, wings a little up) */
            pose.q = g_w3gs[i].k; pose.u0 = g_w3gs[i].u;
            W3GullAt(&o, &pose, x, alt, z, yaw, fl, 0, -0.08 * sin(th * 2), h); } }
    {   static const C3Course *lg; if (pc->npc && pc->obN >= g_w3c.n && lg != pc) { int t = 0; lg = pc; for (k = 0; k < g_w3c.n; k++) t += pc->npc[k]; LOG("world3d: %d places for gulls to sit", t);
        if (getenv("RR_GULLLOG")) for (k = 0, t = 0; k < g_w3c.n && t < 40; k++) { int m; for (m = 0; m < pc->npc[k]; m++, t++) LOG("gull perch %.2f %.0f %.0f", pc->pc[k][m][0], pc->pc[k][m][1], pc->pc[k][m][2]); } } }
    if (pc->npc && pc->obN >= g_w3c.n) for (k = (int)vp - 3; k < (int)vp + 70; k++) { int m;   /* the perched ones */
        if (k < 0 || k >= g_w3c.n) continue;
        for (m = 0; m < pc->npc[k]; m++) { const float *e = pc->pc[k][m]; unsigned h = (unsigned)(e[0] * 977.0f) * 2654435761u ^ (unsigned)(int)e[1] * 40503u; double d, yaw, up;
            static int all = -1; if (all < 0) all = getenv("RR_GULLTEST") != NULL;   /* (test switch RR_GULLTEST=1: a gull on every perch, none flying off) */
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
            if (!all && (g_c3GroundTrack == 5 ? (h % 6) != 0 : (h % 2) != 0)) continue;   /* (a gull on one perch in two; Pacific Highway one in six - user, 2026-12-03 "less seaguls sitting on poles please on pacific highway") */
            yaw = ((h >> 8) % 628) / 100.0; d = all ? -1 : vp - (e[0] - W3_GFLEE);   /* (pieces since the rider came near: flying off) */
            pose.q = e[0]; pose.u0 = e[1];
            if (d <= 0) { double bob = sin(T * 3.0 + yaw * 5) > 0.8 ? 0.25 : 0; W3GullAt(&o, &pose, 0, e[2] + 9, 0, yaw, 0, 1, -0.35 + bob, h); }   /* (sitting, now and then pecking) */
            else { double t = d * 0.9; if (t > 9) continue; up = 260 * t + 60 * t * t; yaw = (e[1] < 0 ? -1.2 : 1.2) + ((h >> 12) % 60) / 100.0 - 0.3;
                W3GullAt(&o, &pose, sin(yaw) * 380 * t, e[2] + 9 + up, cos(yaw) * 380 * t, yaw, 0.6 * sin(T * 13.0 + yaw * 7), 0, -0.35, h); } } }
    return o.n; }
/* ---- the towns' pedestrians (user, 2026-11-30: "in pacific coast highway; in the beach town can you put some pedestrians around the houses ... and roads", "use the sprites. the
   ones found from city", "can you also put those same sprites in the suburbs / city in pensiula map"): the game's own pedestrians (road\debris.c DebrisSpawn - their sprites, their
   walk, crossing the road, knocked over when hit), the game asking for each piece it lays (render\anim_cursor.c rr_ScriptRowEmit): RR_PedSpot(piece, side, &lateral) = 1 where that
   side is a town - the beach houses and the suburbs' houses (any course but the City, which has its own), the city's buildings on the Peninsula - with *lateral the pavement
   between the road's edge and the buildings' front line */
#define W3_CITYPED0 3863   /* (The City: level 3's finish - its levels 4 and 5 beyond: user 2026-12-14 "for level L4 and L5 of city can you increase random pedestrians 30%") */
static int W3PedTown(int k, int sd)   /* piece k's side sd is a town */
{   int cc; const RoadSection *s0;
    if (k < 0 || k + 1 >= g_w3c.n || g_w3c.piece[k].layout == 2 || g_w3c.piece[k + 1].layout == 2 || !g_w3a.ext) return 0;
    s0 = &g_w3c.piece[k].halfA;
    if (g_c3GroundTrack == 1) return k > W3_CITYPED0 && C3_SideKind(&g_w3a, s0, k, 0, sd) == SEC_OPEN && !(s0->kindFlags & 0x20);   /* (The City past level 3's finish - levels 4 and 5:
                                                                     more pedestrians on its footpaths, on top of its own; not across a cross street's mouth - anim_cursor.c TownPeds' City rate) */
    if (g_c3GroundTrack == 4) return C3_TownPiece(&g_w3c, &g_w3a, k, 0, sd);   /* (the Napa Valley's old-time town: user 2026-12-27 "in those old timey towns can you put some pedestrians in them please dont make them too dense") */
    if (!C3_SideBld(&g_w3a, s0, k, 0, sd)) return 0;
    cc = g_w3a.ncab >= C3_NCABCODE ? C3_CabCode(&g_w3a, k, 0, sd) : -1;
    if (cc >= 0 && g_c3GroundTrack == 2 && (cc == C3_CAB_LOG || cc == C3_CAB_AFRAME || cc == C3_CAB_LODGE || cc == C3_CAB_RANGER || cc == C3_CAB_MIX || cc == C3_CAB_CAMP)) return 1;   /* (Sierra Nevada's cabins, lodges, camps - not its sheds, log piles, sawmills: user 2026-12-26 "make sure theres pedestrians around the houses in sierra nevada across the map but dont over do it") */
    if (cc >= 0) return cc == C3_CAB_BEACHMIX || cc == C3_CAB_BEACH || cc == C3_CAB_SHACK || cc == C3_CAB_SUBURB || cc == C3_CAB_HOUSE || cc == C3_CAB_HOUSE2;
    return g_c3GroundTrack == 3; }   /* (the Peninsula's city: its facades) */
static double W3PedLane(int k, int sd)   /* the pavement's lateral on piece k's side sd: between the road's edge and the buildings' front line; 1e9 = no room */
{   C3Row row; const RoadSection *s0 = &g_w3c.piece[k].halfA; double sg = sd ? 1 : -1, ue, uf, w; int fb, pt;
    if (g_c3GroundTrack == 1 || g_c3GroundTrack == 4) {   /* (The City, Napa's town: on its footpath - between the curb and the building fronts, C3_Roadside) */
        ue = sd ? (s0->laneEdgeR < s0->edgeR ? s0->laneEdgeR : s0->edgeR) : (s0->laneEdgeL > s0->edgeL ? s0->laneEdgeL : s0->edgeL); uf = sd ? s0->outerR : s0->outerL; w = (uf - ue) * sg;
        return w < 120 ? 1e9 : ue + sg * w * 0.5; }
    C3_SectionAt(&g_w3a, s0, k, 0, 0, &row); ue = row.u[sd ? 8 : 6];
    fb = C3_SideBld(&g_w3a, s0, k, 0, sd); if (!fb) return 1e9;
    pt = fb == 4 ? 2 : 2 + fb; uf = row.u[sd ? 8 + pt : 6 - pt]; w = (uf - ue) * sg;
    if (w < 90) return 1e9;
    return ue + sg * (w * 0.55 > 70 ? w * 0.55 : 70); }
__declspec(dllexport) int __stdcall RR_PedSpot(int pos, int sd, int *lat)   /* (pos: the piece's road position, 24.8) */
{   double u; static int lg = -1, nlog; int k;
    if (lg < 0) lg = getenv("RR_PEDLOG") != NULL;
    if (!g_w3On || !lat || g_w3c.n < 2) return 0;
    k = (int)floor(((double)pos - g_w3Piece0) / 256.0 + 0.01);
    if (lg && g_c3GroundTrack == 1 && k > W3_CITYPED0 && nlog++ % 20 == 0 && nlog < 4000) LOG("ped spot ask piece %d side %d: ext %d bld %d town %d lane %.0f", k, sd & 1, g_w3a.ext != NULL,
        k >= 0 && k < g_w3c.n ? C3_SideBld(&g_w3a, &g_w3c.piece[k].halfA, k, 0, sd & 1) : -1, W3PedTown(k, sd & 1), k >= 0 && k + 1 < g_w3c.n ? W3PedLane(k, sd & 1) : -1.0);
    {   static int oj = -1; if (oj < 0) oj = getenv("RR_OLDPCHJOG") != NULL;   /* Pacific Highway 1100 .. 1200 (the town and promenade round 1148): a spot on both sides, buildings or not -
                                                       on the verge's middle (60 .. 250 out from the road's edge) - all joggers, either way (anim_cursor.c TownPeds, kind 6; user note 2026-12-17
                                                       1148 "can you put some joggers on either side around this section").  Test switch RR_OLDPCHJOG=1: as before */
        if (!oj && g_c3GroundTrack == 5 && k >= 1100 && k <= 1200 && k + 1 < g_w3c.n && g_w3c.piece[k].layout != 2) { C3Row row; double sg = sd & 1 ? 1 : -1, ue, uo, w;
            if (W3PedTown(k, sd & 1) && (u = W3PedLane(k, sd & 1)) < 1e8) { *lat = (int)u; return 6; }   /* (a pavement before buildings: on it) */
            C3_SectionAt(&g_w3a, &g_w3c.piece[k].halfA, k, 0, 0, &row); ue = row.u[sd & 1 ? 8 : 6]; uo = row.u[sd & 1 ? 10 : 4]; w = (uo - ue) * sg;   /* (else the verge and P1) */
            if (lg && nlog++ % 10 == 0 && nlog < 4000) LOG("ped jog spot piece %d side %d: edge %.0f out %.0f", k, sd & 1, ue, uo);
            if (w >= 120) { w *= 0.4; if (w < 70) w = 70; if (w > 300) w = 300; *lat = (int)(ue + sg * w); return 6; } } }
    if (lg && g_c3GroundTrack == 2 && k >= 0 && k + 1 < g_w3c.n && g_w3a.ext && C3_SideBld(&g_w3a, &g_w3c.piece[k].halfA, k, 0, sd & 1)) LOG("sierra house piece %d side %d code %d town %d lane %.0f", k, sd & 1, g_w3a.ncab >= C3_NCABCODE ? C3_CabCode(&g_w3a, k, 0, sd & 1) : -1, W3PedTown(k, sd & 1), W3PedLane(k, sd & 1));
    if (!W3PedTown(k, sd & 1)) return 0;
    u = W3PedLane(k, sd & 1); if (u > 1e8) return 0;
    *lat = (int)u;
    if (lg && nlog++ % 10 == 0 && nlog < 4000) LOG("ped spot piece %d side %d lateral %d (1 in 10)", k, sd & 1, *lat);
    if (g_c3GroundTrack == 2 && !W3PedTown(k - 12, sd & 1) && !W3PedTown(k + 12, sd & 1)) return 7;   /* (Sierra: a house or a camp on its own - somebody there for sure) */
    return g_c3GroundTrack > 0 ? g_c3GroundTrack : 1; }   /* (the course's track: which of its pedestrians - anim_cursor.c TownPeds) */
/* nobody here: RR_PedNone(pos, lat) = 1 in a tunnel of the Pacific Highway and just outside it (user 2026-12-26 "in pch remove the pedestrians from all tunnels"), and on a beach's sand in the
   dark or the rain (WxBeachOut): both sides of the road all along a beach, the sand before the beach houses too.  render\anim_cursor.c: the course's own pedestrians and the towns' */
#define W3_PEDTUN 8   /* (pieces outside a tunnel's mouth) */
#define W3_PEDBRG 4   /* (pieces outside a bridge's ends: they walk) */
static int W3PedBridge(int k)   /* piece k is on one of the City's long bridges, or just off it (user 2026-12-28 "get the pedestrians off the bridge please": no footpath there) */
{   int j, a, b; for (j = k - W3_PEDBRG; j <= k + W3_PEDBRG; j += W3_PEDBRG) { if (j < 0 || j >= g_w3c.n || !C3_SBPiece(&g_w3a, &g_w3c, j)) continue;
        for (a = j; a > 0 && j - a < C3_SBMIN && C3_SBPiece(&g_w3a, &g_w3c, a - 1); a--) ; for (b = j + 1; b < g_w3c.n && b - j < C3_SBMIN && C3_SBPiece(&g_w3a, &g_w3c, b); b++) ;
        if (b - a >= C3_SBMIN) return 1; }
    return 0; }
__declspec(dllexport) int __stdcall RR_PedNone(int pos, int lat)
{   int k, j;
    if (!g_w3On || g_w3c.n < 2 || (g_c3GroundTrack != 5 && g_c3GroundTrack != 3 && g_c3GroundTrack != 1)) return 0;
    k = (int)floor(((double)pos - g_w3Piece0) / 256.0 + 0.01) + g_w3off;
    if (k < 0 || k + 1 >= g_w3c.n) return 0;
    if (g_c3GroundTrack == 1) { if (!W3PedBridge(k)) return 0; if (getenv("RR_PEDLOG")) LOG("ped none: piece %d, a bridge", k); return 1; }
    if (g_c3GroundTrack == 5) for (j = k - W3_PEDTUN; j <= k + W3_PEDTUN; j++) if (j >= 0 && j < g_w3c.n)
        if (g_w3c.piece[j].halfA.kind == SEC_WALL_SPLIT || (g_w3c.piece[j].layout == 2 && g_w3c.piece[j].halfB.kind == SEC_WALL_SPLIT)) {
            if (getenv("RR_PEDLOG")) LOG("ped none: piece %d, a tunnel at %d", k, j); return 1; }
    if (!g_w3a.ext || !WxBeachOut()) return 0;
    for (j = 0; j < 4 && !(C3_ExtSideHas(&g_w3a, k, j >> 1, j & 1, C3_GBEACH) || C3_ExtSideHas(&g_w3a, k, j >> 1, j & 1, C3_GSURF)); j++) ;
    if (j == 4) return 0;
    if (getenv("RR_PEDLOG")) LOG("ped none: piece %d lateral %d, an empty beach", k, lat);
    return 1; }
/* the course data's own pedestrians kept out of the buildings (user note 2026-12-17 Peninsula 57 "dont spawn pedestrians into buildings": the original's laterals, ~650 out, stood
   in the True 3D shop fronts): RR_PedFront(pos, lat) = lat, or where that side has buildings and lat is within 50 of their front line or past it, 60 in front of it (no nearer the
   road than the pavement's middle, W3PedLane).  render\anim_cursor.c rr_ScriptRowEmit; RR_OLDPEDFRONT=1 as before */
__declspec(dllexport) int __stdcall RR_PedFront(int pos, int lat)
{   static int old = -1; C3Row row; const RoadSection *s0; double sg, uf, mid; int k, sd, fb, pt;
    if (old < 0) old = getenv("RR_OLDPEDFRONT") != NULL;
    if (old || !g_w3On || g_w3c.n < 2 || !g_w3a.ext) return lat;
    k = (int)floor(((double)pos - g_w3Piece0) / 256.0 + 0.01) + g_w3off; sd = lat > 0; sg = sd ? 1 : -1;
    if (k < 0 || k + 1 >= g_w3c.n || g_w3c.piece[k].layout == 2) return lat;
    s0 = &g_w3c.piece[k].halfA;
    if (g_c3GroundTrack == 1) { uf = sd ? s0->outerR : s0->outerL; }   /* (The City: its building fronts at the footpath's outer edge - W3PedLane) */
    else { fb = C3_SideBld(&g_w3a, s0, k, 0, sd); if (!fb) return lat;
        C3_SectionAt(&g_w3a, s0, k, 0, 0, &row); pt = fb == 4 ? 2 : 2 + fb; uf = row.u[sd ? 8 + pt : 6 - pt]; }
    if ((uf - lat) * sg > 50) return lat;
    mid = W3PedLane(k, sd); if (mid > 1e8) mid = uf - sg * 60;
    {   double nx = uf - sg * 60; if ((nx - mid) * sg < 0) nx = mid;
        if (getenv("RR_PEDLOG")) LOG("ped front: piece %d side %d lateral %d -> %.0f (front %.0f)", k, sd, lat, nx, uf);
        return (int)nx; } }
/* a speed bump crossed (race\player_control.c, rr_CourseEditBump): RR_Bump(strength 0..1) - the camera jolted up and down, dying away in ~14 game frames */
static float g_w3bumpS; static unsigned long g_w3bumpF;
__declspec(dllexport) void __stdcall RR_Bump(float s) { g_w3bumpS = 0.3f + 0.7f * (s < 0 ? 0 : s > 1 ? 1 : s); g_w3bumpF = (unsigned long)g_frame; LOG("world3d: a speed bump crossed (%.2f)", s); }
/* the trams are solid (user, 2026-11-20): RR_TramAt(road position, lateral) = 1 when that point is inside a tram as last drawn - the game's player control
   (race\player_control.c) crashes the player there */
__declspec(dllexport) int __stdcall RR_TramAt(unsigned pos, int lat)
{   double q = ((double)pos - g_w3Piece0) / 256.0; int i;
    if (!g_w3On) return 0;
    for (i = 0; i < g_w3ntm; i++) if (fabs(q - g_w3tm[i].mid) < W3_TRAML / g_w3c.L * 0.5 && fabs(lat - g_w3tm[i].u) < W3_TRAMW * 0.5 + 30) { LOG("world3d: the player rode into a tram at %.2f", q); return 1; }
    return 0; }
/* where a rider knocked off by a tram lands (user, 2026-12-02 "they cant fall inside it they should fall by the side of it"): the lateral just outside the tram that point is in or
   against (its nearer side, 90 clear of its wall); lat itself when it is in none - race\player_control.c */
__declspec(dllexport) int __stdcall RR_TramSide(unsigned pos, int lat)
{   double q = ((double)pos - g_w3Piece0) / 256.0; int i;
    if (!g_w3On) return lat;
    for (i = 0; i < g_w3ntm; i++) if (fabs(q - g_w3tm[i].mid) < W3_TRAML / g_w3c.L * 0.5 + 0.3 && fabs(lat - g_w3tm[i].u) < W3_TRAMW * 0.5 + 90) {
        double e = W3_TRAMW * 0.5 + 90; return (int)(lat < g_w3tm[i].u ? g_w3tm[i].u - e : g_w3tm[i].u + e); }
    return lat; }
/* the traffic behind a tram (user, 2026-11-21: "cars need to follow the tram not intercept with it ... when a car is in the same lane as a tram it has to wait behind it while
   it moves"): RR_TramAhead(road position, lateral, &rear, &dir) = 1 when a tram in that lane is ahead (the way its lane goes, *dir +1 / -1) within 40 pieces - *rear its rear's
   road position (24.8, as the game's): race\physics.c keeps a traffic car's move short of it */
static double g_w3tramU;   /* (the lateral of the tram RR_TramAhead last found - RR_TramPassLat) */
__declspec(dllexport) int __stdcall RR_TramAhead(unsigned pos, int lat, int *rear, int *dirOut)   /* (*dirOut: the way the tram - its lane, the car in it - goes) */
{   double q = ((double)pos - g_w3Piece0) / 256.0, TL = W3_TRAML / g_w3c.L, best = 1e9; int i, dir;
    if (!g_w3On || !g_w3ntm || !rear || !dirOut) return 0;
    for (i = 0; i < g_w3ntm; i++) { double rq, d; dir = g_w3tm[i].dir; rq = g_w3tm[i].mid - dir * TL * 0.5; d = (rq - q) * dir;
        if (fabs(lat - g_w3tm[i].u) > W3_TRAMW * 0.5 + 90 || d < -0.4 || d > 40 || d >= best) continue;   /* (a car the tram has come up on - inside its length: not held there) */
        best = d; *rear = (int)(g_w3Piece0 + rq * 256.0); *dirOut = dir; g_w3tramU = g_w3tm[i].u; }
    return best < 1e9; }
/* the lane a car held behind a tram moves out to (user, 2026-12-02 "cars should be able to pass on the side of the tram"): the lateral of the lane beside the tram
   RR_TramAhead last found, on its outer side (the outermost lane on the right for a tram going the riders' way, on the left for an oncoming one) - race\physics.c */
__declspec(dllexport) int __stdcall RR_TramPassLat(int dir) { return (int)(g_w3tramU + (dir > 0 ? 250.0 : -250.0)); }
#define W3_HALOV (6 * 4 * 256)   /* the sprites pass: room for the road users' light halos after the sprites' own vertices */
#define W3_SHBRIDGE 5            /* the player's shadow: copies between the sun's and the contact one (W3Sprites) */
#define W3_SHXTRA 96             /* room for them: batches (x 6 vertices) beyond the 2 a sprite */
/* where each sprite polygon is drawn this frame (P: x[4], y[4] frame pixels) and how far away (D; W3Spr.dObj per object) - made before the world pass,
   so the lights (W3Lights: the headlights' cones) start where the bikes are drawn */
static float *g_w3P; static double *g_w3D; static int g_w3Pcap;
/* the police in pairs (user, 2026-12-02 "can you increase cops to work in pairs please after L4 in the city. put two at the same time or something"): the game has one police
   rider (its chase, bust and rankings are all about that one, and at level 5 every rider slot is taken), so in the City past level 4's finish its partner rides beside it -
   a copy of its polygons one lane over (towards the middle of the road) and a little behind, an object of its own (placed, shaded and casting its shadow as one).
   Test switch RR_W3COPPAIR=0: none; =1: everywhere.
   Off since 2026-12-19 (user notes City 4565 "the two cops should act independently ... they kinda look duplicates of eachother just offset", 4782 "the dual cops should
   definitely be separate"): the game has a real second police rider now (race\rider_slots.c rr_cop2, levels 4 and 5 on every course); RR_OLDCOPPAIR=1 brings the copy back */
#define W3_COPPAIR0 4508   /* (the City's level 4 finish) */
static void W3CopPair(void)
{   static int sw = -2; int i, n = g_w3ns, kc = (int)((g_w3cam.viewPos - g_w3Piece0) >> 8);
    if (sw == -2) { const char *e = getenv("RR_W3COPPAIR"); sw = e && *e ? atoi(e) : getenv("RR_OLDCOPPAIR") ? -1 : 0; }
    if (sw == 0 || (sw < 0 && (g_c3GroundTrack != 1 || kc < W3_COPPAIR0))) return;
    for (i = 0; i < n; i++) if (g_w3s[i].kind == RRO_COP && g_w3s[i].objDepth >= 0) {
        W3Spr c = g_w3s[i]; double cx, ry, sc, du = c.lat > 0 ? -320 : 320; int k;
        if (g_w3ns == g_w3scap) { int nc = g_w3scap * 2; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return; g_w3s = nw; g_w3scap = nc; }
        if (W3OrigAt(c.objDepth, &cx, &ry, &sc)) for (k = 0; k < 4; k++) c.x[k] += (float)(du * sc);   /* (near the camera the game's own place is used: moved across there too) */
        c.lat += (float)du; c.objDepth += 0.4f; c.depth += 0.4f; c.id ^= 0x2c0b5a11u;
        g_w3s[g_w3ns++] = c; } }
/* an assassin striking at the player beside him: his polygons after the player's, so the blade is seen across the player - riding a little ahead he was drawn first, and the
   katana went in behind the player's back, only its tip out on the other side (user 2026-12-24 "the sword should be visible in both properly"); W3Place gives them the player's
   depth.  Returns the player's first polygon, -1 = nobody strikes at him */
static int W3KatFront(void)
{   static W3Spr *tmp; static int cap; int i, n = 0, pl = -1, end = -1, at = 0;
    for (i = 0; i < g_w3ns; i++) if (g_w3s[i].kind == RRO_PLAYER && g_w3s[i].objDepth >= 0) { if (pl < 0) pl = i; end = i; }
    if (pl < 0) return -1;
    for (i = 0; i < g_w3ns; i++) if (g_w3s[i].kat) { if (fabsf(g_w3s[i].objDepth - g_w3s[pl].objDepth) > 0.35f) g_w3s[i].kat = 0; else if (i < end) n++; else at++; }
    if (!n) return at ? pl : -1;
    if (cap < n) { W3Spr *t = (W3Spr *)realloc(tmp, sizeof(W3Spr) * n * 2); if (!t) return -1; tmp = t; cap = n * 2; }
    for (i = 0, n = 0, at = 0; i <= end; i++) { if (g_w3s[i].kat) tmp[n++] = g_w3s[i]; else { if (i == pl) pl = at; g_w3s[at++] = g_w3s[i]; } }
    memcpy(g_w3s + at, tmp, sizeof(W3Spr) * n);
    return pl; }
static void W3Place(int w, int h, const float *m, double vp)
{   float *P; double *D; int i, k, kat = W3KatFront(); static int mapOff = -1;
    if (mapOff < 0) mapOff = getenv("RR_W3NOMAP") != NULL;   /* test switch: objects where the game put them */
    if (g_w3Pcap < g_w3ns) { int nc = g_w3ns * 2; float *np = (float *)realloc(g_w3P, sizeof(float) * 8 * nc); double *nd;
        if (!np) return; g_w3P = np; if (!(nd = (double *)realloc(g_w3D, sizeof(double) * nc))) return; g_w3D = nd; g_w3Pcap = nc; }
    P = g_w3P; D = g_w3D;
    {   /* the player's bike: across the screen where it is on the 3D road (W3MapObj), at the game's size - the game's own place is relative to ITS road picture,
           shifted across in whole pixels as it bends: against the 3D road the bike zig-zagged through every bend, up to 22 pixels a frame (user, 2026-11-20:
           "make it so the bike doesnt get impacted by the camera following the road") - test switch RR_W3BIKEGAME=1: where the game has it */
        static int game = -1; float mx[4], my[4]; double md;
        if (game < 0) game = getenv("RR_W3BIKEGAME") != NULL;
        g_w3bikeDx = 0; g_w3shadowDx = 0;
        int ref = -1, j;   /* measured on the bike's shadow (its middle is the bike's, whatever the rider does): from a picture's own middle, a punch or a kick
                              (the picture wider on one side) moved the whole bike across by it (user, 2026-11-20: "while punching and kicking the bike should not move with it") */
        for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_PLAYER && g_w3s[j].objDepth >= 0) { if (W3IsGameShadow(&g_w3s[j])) { ref = j; break; } if (ref < 0) ref = j; }
        if (!game && !mapOff && ref >= 0) { const W3Spr *s = &g_w3s[ref]; static double lastDx; double gx = (s->x[0] + s->x[1] + s->x[2] + s->x[3]) / 4, wx = 0, wy = 0; int nw = 0, rs = -1;
            /* the bike's back wheel: its tail lamp's middle (riderlamps.inc, each picture's own - straight above the wheel) where the game draws it - the shadow is
               the picture's own outline, wider with an arm or a leg out, and the game's picture itself is placed by its box: through a punch or a kick the
               bike still slid across (user, 2026-11-20: "your point of reference should be the wheel of the bike. it simply cannot move during the animation") */
            for (j = 0; j < g_w3ns; j++) { const W3Spr *t = &g_w3s[j]; const W3Red *rd; float hx, hy, ux = 0; int e;
                if (t->kind != RRO_PLAYER || t->objDepth < 0 || W3IsGameShadow(t) || !t->tx || t->tx->rspr < 0 || !(rd = W3RedSpots(t->tx)) || !rd->n) continue;
                for (e = 0; e < rd->n && e < 2; e++) ux += rd->u[e]; ux /= e;
                if (W3TexToScreen(t->u, t->v, t->x, t->y, ux, rd->v[0], &hx, &hy)) { wx += hx; wy = hy; nw++; } rs = t->tx->rspr; break; }
            for (j = 0; j < g_w3ns; j++) { const W3Spr *t = &g_w3s[j]; float hx, hy;   /* (a riding pose: its back tyre itself, where HrQuad found it - the lamp is over the tyre only upright) */
                if (t->kind == RRO_PLAYER && t->tyu >= 0 && t->objDepth >= 0 && W3TexToScreen(t->u, t->v, t->x, t->y, t->tyu, t->tyv, &hx, &hy)) { wx = hx; wy = hy; nw = 1; break; } }
            if (W3MapObj(s, w, h, m, vp, mx, my, &md)) {   /* (the shadow mapped: its middle = the bike's lateral on the 3D road, W3MapObj) */
                double tx = (mx[0] + mx[1] + mx[2] + mx[3]) / 4;
                g_w3bikeDx = nw ? tx - wx / nw : lastDx; lastDx = g_w3bikeDx;   /* (no lamp in this picture: as the frame before) */
                g_w3shadowDx = nw ? wx / nw - gx : 0;   /* the shadow's middle under the wheel: a leaning picture's outline (its shadow) is wider on the inside of the
                                                          turn, so the wheel stood 5..7 pixels beside its own shadow and the bike looked to float (user, 2026-12-03 "check if it
                                                          looks a bit floaty") */
                {   double cx, ry, sc; if (W3OrigAt(s->objDepth, &cx, &ry, &sc) && fabs(s->lat - (gx - cx) / sc) >= 60 && !W3BikeLatOk(s->lat)) g_w3bikeDx = lastDx = 0; } }   /* (on a split road's B the game's
                                                         projection is from A's centre, not where its picture is: unless its lateral is the view's own (W3BikeLatOk) - there the game's own place) */
            if (getenv("RR_W3LOGBIKE")) { float sy0 = s->y[0], sy1 = s->y[0]; for (j = 1; j < 4; j++) { if (s->y[j] < sy0) sy0 = s->y[j]; if (s->y[j] > sy1) sy1 = s->y[j]; }
                LOG("w3bikedraw vp %.3f x %.2f dx %.2f wheel %d %.2f shadowx %.2f wy %.2f frame %lu rspr %d shadowy %.1f..%.1f%s", vp, nw ? wx / nw + g_w3bikeDx : gx + g_w3bikeDx, g_w3bikeDx, nw, nw ? wx / nw : 0, gx, wy, (unsigned long)g_frame, rs,
                    sy0, sy1, W3IsGameShadow(s) ? "" : " (no shadow: a picture)"); } } }
    for (i = 0; i < g_w3ns; i++) {   /* where each polygon goes (P: x[4], y[4]) and how far away it is (D) */
        const W3Spr *s = &g_w3s[i];
        double d = (s->depth - W3_EYE) * W3_L, yb = -1e30, road, md; float *px = P + 8 * i, *py = px + 4, mx[4], my[4]; int capped = 1;
        for (k = 0; k < 4; k++) { px[k] = s->x[k]; py[k] = s->y[k]; }
        if (s->kind == RRO_PLAYER) for (k = 0; k < 4; k++) px[k] += (float)(g_w3bikeDx + (W3IsGameShadow(s) ? g_w3shadowDx : 0));   /* (all its polygons: bike, rider, shadow - above) */
        if (g_w3capDy != 0 && s->objDepth >= 0) { double cx, ry, sc; if (W3OrigAt(s->objDepth, &cx, &ry, &sc)) for (k = 0; k < 4; k++) py[k] += (float)(g_w3capDy * sc); }   /* (the
            camera's height band moved the eye off the game's camera height: the game's own place of an object near the camera (blended into the 3D one by depth 6, below)
            down the screen as far as the road there moved - else the bikes hung over the road on a hill, City 850..859 up to 76 units: user, 2026-12-03 screenshot,
            "the bike is floating in the air at certain points for no reason") */
        {   double wl = W3WalkLift(s, vp), cx, ry, sc; if (wl > 0 && W3OrigAt(s->objDepth, &cx, &ry, &sc)) for (k = 0; k < 4; k++) py[k] -= (float)(wl * sc); }   /* (up on the footpath: the game's own place too) */
        if (!mapOff && s->objDepth >= 0 && W3MapObj(s, w, h, m, vp, mx, my, &md)) {
            /* near the camera the game's own placement already agrees with the 3D road (its scale is clamped there, so the map would shrink the
               objects): the game's place up to 3 segments, the true-3D one from 6 */
            double t = (s->objDepth - 3.0) / 3.0;
            if (t < 0) t = 0; if (t > 1) t = 1;
            if (W3CamFollow()) t = 1;   /* (Camera = Follow bike: the game's own place is for its camera, square to the road - true 3D everywhere) */
            {   static int old = -1; if (old < 0) old = getenv("RR_OLDOTHERNEAR") != NULL;   /* an object on the other fork road than the camera's: the game's own place is on the
                    CAMERA's road (its lateral on the camera's frame - the other road's lane 125 = this road's left paving), so near the camera it slid off its own road, a block away
                    behind the buildings, onto this one's paving and was drawn in front of the shop fronts (user notes 2026-12-19 City 2998 "i saw this car on fork A but then all of
                    a sudden appeared in Fork B in the wall", 3204 / 3246 cars and bikes "popped in from the left", 3240 a bike riding on B's pavement): true 3D at every depth.
                    RR_OLDOTHERNEAR=1 as before */
                if (!old && g_w3mapOther) t = 1; }
            for (k = 0; k < 4; k++) { px[k] = (float)(px[k] + (mx[k] - px[k]) * t); py[k] = (float)(py[k] + (my[k] - py[k]) * t); }
            d = md - 150;   /* the foot stands on the road: just in front of it */
            capped = t < 1;   /* placed in true 3D: its foot is on the 3D road already, and behind a crest the road at its screen row is the crest, which must hide it */
        }
        for (k = 0; k < 4; k++) if (py[k] > yb) yb = py[k];
        road = W3RoadDistAt(yb) * 0.95;   /* a little in front of the road at its foot (the game's own placement) */
        if (capped && road < d) d = road;
        D[i] = d;
    }
    for (i = 0; i < g_w3ns; i++) if (g_w3s[i].objDepth >= 0) {   /* one depth for all the polygons of an object (bike, rider, shadow): the game's order decides between them */
        int j; double dm = D[i];
        for (j = 0; j < g_w3ns; j++) if (g_w3s[j].objDepth == g_w3s[i].objDepth && D[j] < dm) dm = D[j];
        g_w3s[i].dObj = dm; }
    if (kat >= 0) for (i = 0; i < g_w3ns; i++) if (g_w3s[i].kat && g_w3s[i].dObj > g_w3s[kat].dObj) g_w3s[i].dObj = g_w3s[kat].dObj; }
static float W3BldgShade(float x, float z);   /* (below) */
static int g_w3ShMapOn;   /* (below) */
#define W3_CARDS 256   /* trees, poles, lamps near the road users at most, for their shadows on them */
static int W3Cards(R3Frame *f, const R3Frame *wf, double p, R3Vert *v, int start, R3Batch *cb, int nbcap, float *sun);   /* (with the trees' ground shadows, below) */
static int W3InTunnelAt(double q)   /* piece q is in a tunnel: no sun, no shadow (user 2026-12-31 "there should be no shadows in any tunnel") */
{   int kt = (int)floor(q); const RoadPiece *pc; if (kt < 0 || kt >= g_w3c.n || getenv("RR_TUNNELSHADOW")) return 0;
    pc = &g_w3c.piece[kt]; return pc->halfA.kind == SEC_WALL_SPLIT || (pc->layout == 2 && pc->halfB.kind == SEC_WALL_SPLIT); }
static int W3ShadeOld(void) { static int o = -1; if (o < 0) o = getenv("RR_OLDRIDERSHADE") != NULL; return o; }   /* (test switch RR_OLDRIDERSHADE=1: only the buildings' shadows, each rider dimmed as a whole) */
static void W3Sprites(ID3D11Texture2D *target, int w, int h, int tw, int th, const float *m, double vp, const R3Frame *wf)
{   static R3Vert *v; static R3Batch *b; static int *bm, bmCap; static int cap; float *P = g_w3P; double *D = g_w3D; R3Frame f; int i, k, nb = 0, nv = 0, last = -2, lastMk = -1;
    const double zn = W3_ZN, zf = W3Far();
    if (!g_w3ns || g_w3Pcap < g_w3ns) return;
    if (getenv("RR_W3LOGS")) { static int n; if ((++n % 500) == 0) { int j, c = 0;   /* test switch: the objects' depths */
        LOG("w3 objs %d: view %x seg depth %d %d %d (n %d) s %d %d", n, g_w3cam.viewPos, g_w3cam.seg[0].depth, g_w3cam.seg[1].depth, g_w3cam.seg[2].depth, g_w3cam.nSeg, g_w3cam.seg[0].s, g_w3cam.seg[1].s);
        for (j = 0; j < g_w3ns && c < 8; j++) if (g_w3s[j].objDepth >= 0) { c++; { double a, r0 = 0, r1 = 0, sc, yb = g_w3s[j].y[0]; int q; for (q = 1; q < 4; q++) if (g_w3s[j].y[q] > yb) yb = g_w3s[j].y[q];
            W3OrigAt(g_w3s[j].objDepth, &a, &r0, &sc); W3OrigAt(g_w3s[j].objDepth - 1, &a, &r1, &sc);
            LOG("  obj seg %.3f obj %.3f foot %.1f road at obj %.1f at obj-1 %.1f (w %d)", g_w3s[j].depth, g_w3s[j].objDepth, yb, r0, r1, w); } } } }
    if (getenv("RR_W3LOGC")) { static int n; if ((++n % 200) == 0) { int j;   /* test switch: the cars' numbers (car models) */
        for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_CAR) { const W3Spr *s = &g_w3s[j]; double cx, ry, sc, x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; int q;
            for (q = 0; q < 4; q++) { if (s->x[q] < x0) x0 = s->x[q]; if (s->x[q] > x1) x1 = s->x[q]; if (s->y[q] < y0) y0 = s->y[q]; if (s->y[q] > y1) y1 = s->y[q]; }
            if (!W3OrigAt(s->objDepth, &cx, &ry, &sc)) continue;
            LOG("w3 car %d id %08x '%.8s' tex %dx%d depth %.2f yaw %.3f lat %.0f footU %.0f footH %.0f size %.0f x %.0f (px %.0f x %.0f)", n, s->id, s->name,
                s->tx ? s->tx->w : 0, s->tx ? s->tx->h : 0, s->objDepth, s->yaw, s->lat, ((x0 + x1) / 2 - cx) / sc, (ry - y1) / sc, (x1 - x0) / sc, (y1 - y0) / sc, x1 - x0, y1 - y0); } } }
    if (getenv("RR_W3LOGO")) { static int no; if (++no == atoi(getenv("RR_W3LOGO"))) { int j;   /* test switch RR_W3LOGO=<n>: every object polygon of the 3D pass at its n-th frame */
        for (j = 0; j < g_w3ns; j++) { const W3Spr *s = &g_w3s[j];
            LOG("w3obj %d '%.8s' kind %d objDepth %.2f depth %.2f id %08x tex %dx%d rgba %08x xy %.0f,%.0f %.0f,%.0f %.0f,%.0f %.0f,%.0f", j, s->name, s->kind, s->objDepth, s->depth, s->id,
                s->tx ? s->tx->w : 0, s->tx ? s->tx->h : 0, s->rgba, s->x[0], s->y[0], s->x[1], s->y[1], s->x[2], s->y[2], s->x[3], s->y[3]); } } }
    if (cap < g_w3ns) { cap = g_w3ns * 2; v = (R3Vert *)realloc(v, sizeof(R3Vert) * (18 * cap + W3_HALOV + 6 * W3_SHXTRA + 6 * W3_CARDS)); b = (R3Batch *)realloc(b, sizeof(R3Batch) * (2 * cap + 4 + W3_SHXTRA));   /* (W3_SHXTRA: the player's shadow bridges) */
        if (!v || !b) { cap = 0; return; } }
    if (bmCap < 2 * cap + 4 + W3_SHXTRA) { bmCap = 2 * cap + 4 + W3_SHXTRA; free(bm); bm = (int *)malloc(sizeof(int) * bmCap); if (!bm) bmCap = 0; }   /* (per batch: a masked overlay's mask, -1 none) */
    if (bm) memset(bm, 0xff, sizeof(int) * bmCap);
    if (!g_w3NoShadow) {   /* the riders' shadows (batch alpha 4, first: the bikes are drawn over them) - each of a bike's polygons laid on the road away
                              from the sun (weather.inc WxSunShadow: its bearing, length per unit of height, darkness): every point of the picture moved
                              along the ground by its height over the bike's foot x the length */
        float bear, len, op = WxSunShadow(&bear, &len), fw[3], sd[3];
        fw[0] = -wf->right[2]; fw[1] = 0; fw[2] = wf->right[0];
        sd[0] = -(fw[0] * cosf(bear) + wf->right[0] * sinf(bear)); sd[2] = -(fw[2] * cosf(bear) + wf->right[2] * sinf(bear));   /* (away from the sun) */
        for (i = 0; i < g_w3ns && op > 0.01f; i++) {
            const W3Spr *s = &g_w3s[i]; static const int o6[6] = { 0, 1, 2, 0, 2, 3 }; int tex, j; double d; float foot = 1e30f, wp[4][3], fx = 0, fz = 0;
            if (!(s->kind == RRO_RIDER || s->kind == RRO_PLAYER || s->kind == RRO_COP) || !s->t || !s->tx || W3IsGameShadow(s)) continue;   /* (!tx: weapons.inc's stop sign over him - no picture of the game's, id 0) */
            {   int kt = (int)floor(vp + s->objDepth - 1.0);   /* (in a tunnel: no sun, no shadow - user 2026-12-31 "there should be no shadows in any tunnel") */
                if (kt >= 0 && kt < g_w3c.n && !getenv("RR_TUNNELSHADOW")) { const RoadPiece *pc = &g_w3c.piece[kt]; if (pc->halfA.kind == SEC_WALL_SPLIT || (pc->layout == 2 && pc->halfB.kind == SEC_WALL_SPLIT)) continue; } }
            d = s->dObj > 30 ? s->dObj : 30;
            int air = 0, pass, npass;
            for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == s->id && !W3IsGameShadow(&g_w3s[j])) for (k = 0; k < 4; k++) {   /* the foot: the object's lowest point */
                float q[3]; W3Unproj(wf, P[8 * j + k], P[8 * j + 4 + k] - g_w3s[j].xdrop, d, q);   /* (xdrop: the bike lowered by hand - not the shadow's foot) */ if (q[1] < foot) foot = q[1]; if (q[1] <= foot) { fx = q[0]; fz = q[2]; } }
            for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == s->id && g_w3s[j].tyu >= 0) { float hx, hy, q[3];   /* (the player's riding pose: its back tyre's own point - the shadow starts there) */
                if (W3TexToScreen(g_w3s[j].u, g_w3s[j].v, P + 8 * j, P + 8 * j + 4, g_w3s[j].tyu, g_w3s[j].tyv, &hx, &hy)) { W3Unproj(wf, hx, hy, d, q); foot = q[1]; fx = q[0]; fz = q[2]; }
                break; }
            {   /* the ground under the foot: a bike in the air (a jump off a crest) casts its shadow on the road below, not at its wheels' height (user, 2026-12-01 "when
                   the bike is in the air the shadow follows it") - its height over the ground also stretches the shadow away from the sun */
                float gy; int kc = (int)((g_w3cam.viewPos - g_w3Piece0) >> 8) + (int)(d / g_w3c.L);
                int gok = foot < 1e29f && W3GroundY(fx, fz, kc, (unsigned)g_gpuFrame, &gy);
                if (s->kind == RRO_PLAYER && getenv("RR_W3LOGBIKE")) LOG("w3bikeshadow frame %lu foot %.1f ground %.1f (%s) over %.1f", (unsigned long)g_frame, foot, gok ? gy : 0.0f, gok ? "known" : "not known", gok ? foot - gy : 0.0f);
                if (gok && foot - gy > 60) { foot = gy + 16; air = 1; } }   /* (only a bike off the ground - its wheels more than 60 up:
                                                     the cross-section's height is ~15 under the road as drawn, so on the road the shadow stays at the wheels, as it was - laid on the
                                                     ground it sank under the road and the bikes looked to float, user 2026-12-02 "the bike is floating really high"; in the air it lies
                                                     16 over the ground) */
            /* the player's bike: a second, short shadow laid almost flat under it towards the eye (as under a high sun) - a leaning bike's sun shadow is its tyre's alone (the
               leaning body's is thrown far off), the road under the body stayed bright and the bike looked to float, more the more it leaned (user, 2026-12-03 "the more it
               leans the more it floats off the ground", frames 716..735 checked).  The batches darken a pixel once (the stencil), so where both lie it is not darker.
               Test switch RR_W3SHCONTACT=<hundredths of the height> (default 0 = none since 2026-12-17: one shadow, the sun's alone - the copies showed as 7 silhouettes,
               an arm each, user "can you fix the shadow to just be one shadow please"; 30 as before).
               The two are one shadow (user, 2026-12-04 "why does the bike have two shadows now?" ... "can you combine the contact shadow with the existing shadow?"): between
               the sun's (pass 0) and the contact one (the last) W3_SHBRIDGE copies part way from one to the other fill the gap - one smear from under the tyre out to
               the body's, darkened once (the stencil) */
            {   static int ct = -1; if (ct < 0) { const char *e = getenv("RR_W3SHCONTACT"); ct = e && *e ? atoi(e) : 0; }
                npass = (s->kind == RRO_PLAYER && !air && ct > 0) ? 2 + W3_SHBRIDGE : 1;
            for (pass = 0; pass < npass; pass++) {
            float hmax = 1, hk[4], tb = npass > 1 ? (float)pass / (npass - 1) : 0;   /* (tb: 0 the sun's, 1 the contact one) */
            for (k = 0; k < 4; k++) { W3Unproj(wf, P[8 * i + k], P[8 * i + 4 + k] - s->xdrop, d, wp[k]); hk[k] = wp[k][1] - foot; if (hk[k] < 0) hk[k] = 0; if (hk[k] > hmax) hmax = hk[k]; }
            for (k = 0; k < 4; k++) { float hh = hk[k], r = ct * 0.01f * hmax * 0.5f * (1 - 2 * hh / hmax);   /* (r: the bottom edge as far beyond the tyre as the top comes
                                                       before it: the contact shadow's middle - the darkest - right at the tyre, its width the picture's: under the leaning body too) */
                wp[k][0] += (sd[0] * hh * len) * (1 - tb) + fw[0] * r * tb; wp[k][2] += (sd[2] * hh * len) * (1 - tb) + fw[2] * r * tb;
                wp[k][1] = foot + 3; }
            tex = R3_External(&g_w3r, (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(s->t), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL));
            if (tex < 0 || nb >= 2 * cap + W3_SHXTRA) continue;
            b[nb].first = nv; b[nb].count = 0; b[nb].tex = tex; b[nb].alpha = 4;
            for (k = 0; k < 6; k++) { R3Vert *o = &v[nv]; int c = o6[k]; const float *q = wp[c];
                double X = q[0] * m[0] + q[1] * m[4] + q[2] * m[8] + m[12], Y = q[0] * m[1] + q[1] * m[5] + q[2] * m[9] + m[13], Z = q[0] * m[2] + q[1] * m[6] + q[2] * m[10] + m[14], W = q[0] * m[3] + q[1] * m[7] + q[2] * m[11] + m[15];
                if (W < 1) break;
                o->x = (float)(X / W); o->y = (float)(Y / W); o->z = (float)(Z / W); o->u = s->u[c]; o->v = s->v[c];
                {   static int dbg = -1; if (dbg < 0) dbg = getenv("RR_W3SHDBG") != NULL;   /* (test switch: the player's shadow at full strength - where it lies) */
                    static int cs = -1; if (cs < 0) { const char *e = getenv("RR_W3SHCONTACTOP"); cs = e && *e ? atoi(e) : 50; }   /* (the contact shadow's darkness: at least cs %) */
                    o->rgba = W3Rgba(dbg && s->kind == RRO_PLAYER ? 1.0f : op < cs * 0.01f ? op + (cs * 0.01f - op) * tb : op, 0, 0, 251.5f / 255.0f); }   /* (the bridge: from the sun's darkness to the contact one's) */ o->tex = q[0]; o->ox = q[1]; o->oy = q[2]; nv++; }
            if (k < 6) { nv = b[nb].first; continue; }   /* (behind the eye) */
            b[nb].count = 6; nb++; } } }
        if (getenv("RR_W3LOGL")) { static int nl; if (++nl % atoi(getenv("RR_W3LOGL")) == 0) { int c2 = 0, j2; for (j2 = 0; j2 < nb; j2++) c2 += b[j2].alpha == 4; LOG("w3shadow op %.2f bear %.2f len %.2f batches %d (sprites %d)", op, bear, len, c2, g_w3ns); } }
        last = -2; }
    for (i = 0; i < g_w3ns; i++) {
        const W3Spr *s = &g_w3s[i]; static const int o6[6] = { 0, 1, 2, 0, 2, 3 }; int tex = -1; unsigned shd;
        double d = s->objDepth >= 0 ? s->dObj : D[i], z; const float *px = P + 8 * i, *py = px + 4; float mark = 0;
        if (!g_w3NoShadow && W3IsGameShadow(s) && (s->kind == RRO_RIDER || s->kind == RRO_PLAYER || s->kind == RRO_COP)) continue;   /* (the game's own shadow: replaced above) */
        if (d < 30) d = 30;
        z = R3_Depth(d, zn, zf);   /* the depth buffer's value at distance d (reversed depth, render3d.h R3_Persp) */
        if (s->t) tex = R3_External(&g_w3r, (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(s->t), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL));
        if (s->t && tex < 0) continue;
        {   int mk = s->mk ? R3_External(&g_w3r, (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(s->mk), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL)) : -1;
            if (s->mk && mk < 0) continue;   /* (a masked overlay without its mask: not drawn - it would cover the weapon everywhere) */
            if (tex != last || mk != lastMk || !nb) { b[nb].first = nv; b[nb].count = 0; b[nb].tex = tex; b[nb].alpha = 0; if (bm && nb < bmCap) bm[nb] = mk; nb++; last = tex; lastMk = mk; } }
        shd = s->rgba;
        if (s->kind >= RRO_CAR && s->kind <= RRO_PLAYER && !W3IsGameShadow(s) && !W3ShadeOld() && !W3InTunnelAt(vp + s->objDepth - 1.0)) mark = 16;   /* (the shadows fall on it pixel by pixel: render3d.h, u + 16) */
        if (s->kind >= RRO_CAR && s->kind <= RRO_PLAYER && !W3IsGameShadow(s) && !(mark && g_w3ShMapOn) && !getenv("RR_NOSHADEDIM")) {   /* (no shadow map: in a building's shadow: dimmed as the ground there, a little less - W3BldgShade) */
            float wc[3], sa; W3Unproj(wf, (px[0] + px[1] + px[2] + px[3]) * 0.25f, (py[0] + py[1] + py[2] + py[3]) * 0.25f, d, wc); sa = W3BldgShade(wc[0], wc[2]) * 0.8f;
            if (sa > 0.005f && getenv("RR_SHADEDIMLOG")) { static int nl; if (nl++ % 10 == 0) LOG("shadedim frame %lu kind %d id %08x at %.0f %.0f dim %.2f", (unsigned long)g_frame, s->kind, s->id, wc[0], wc[2], sa); }   /* (test switch) */
            if (sa > 0.005f) { unsigned r = (unsigned)((shd & 0xff) * (1 - sa)), gq = (unsigned)(((shd >> 8) & 0xff) * (1 - sa)), bq = (unsigned)(((shd >> 16) & 0xff) * (1 - sa)); shd = (shd & 0xff000000u) | bq << 16 | gq << 8 | r; } }
        for (k = 0; k < 6; k++) { R3Vert *o = &v[nv++]; int c = o6[k];
            o->x = (float)(px[c] / w * 2.0 - 1.0); o->y = (float)(1.0 - py[c] / h * 2.0); o->z = (float)z;
            o->u = s->u[c] + mark; o->v = s->v[c]; o->rgba = shd;
            {   float wp[3]; W3Unproj(wf, px[c], py[c], d, wp); o->tex = wp[0]; o->ox = wp[1]; o->oy = wp[2]; } }   /* (its point in the world: lit per pixel, fogged) */
        b[nb - 1].count += 6;
    }
    {   /* lights on the road users (halos, batch alpha 3): traffic head / tail lights after dark, the riders' tail lights after dark and brake lights
           always, a police rider's red / blue lights always */
        typedef struct W3Lens { float x, y, rx, ry; double d; unsigned rgba, core, rgba3; int tex, tex3, texc; float qx[4], qy[4]; } W3Lens;   /* tex >= 0: the lamp's own pixels (W3LampTex) on the corners qx / qy, drawn as the lens tex3 (W3LampTex3D) */
        W3Lens lens[64]; int nr = 0;
        float dark = WxDark(); double now = WxSeconds(); int flash = W3CopFlash(now), first = nv, gt = W3GlowTex();
        for (i = 0; i < g_w3ns && gt >= 0 && nv + 24 <= 6 * cap + W3_HALOV; i++) {   /* (an object adds up to 4 halos) */
            const W3Spr *s = &g_w3s[i]; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, bw, bh; double d; int j;
            if (s->kind != RRO_COP && s->kind != RRO_RIDER && s->kind != RRO_PLAYER && s->kind != RRO_CAR) continue;
            for (j = 0; j < i; j++) if (g_w3s[j].kind == s->kind && g_w3s[j].id == s->id) break;
            if (j < i) continue;   /* (this object's lights are made already) */
            for (j = i; j < g_w3ns; j++) if (g_w3s[j].kind == s->kind && g_w3s[j].id == s->id && g_w3s[j].tx) { const float *px = P + 8 * j, *py = px + 4;
                for (k = 0; k < 4; k++) { if (px[k] < x0) x0 = px[k]; if (px[k] > x1) x1 = px[k]; if (py[k] < y0) y0 = py[k]; if (py[k] > y1) y1 = py[k]; } }
            if (x1 <= x0 || y1 <= y0) continue;
            bw = x1 - x0; bh = y1 - y0; d = s->dObj - 120; if (d < 30) d = 30;
            if (s->kind == RRO_COP) { float a = (dark > 0.6f ? dark : 0.6f) * 0.8f;   /* (20 % softer: user, 2026-11-15) */
                nv = (int)(W3ClipHalo(v + nv, x0 + bw * 0.3f, y0 + bh * 0.12f, bw * (flash ? 0.75f : 0.4f), w, h, d, W3Rgba(1.0f, 0.12f, 0.08f, a * (flash ? 1.0f : 0.3f)), wf) - v);
                nv = (int)(W3ClipHalo(v + nv, x1 - bw * 0.3f, y0 + bh * 0.12f, bw * (flash ? 0.4f : 0.75f), w, h, d, W3Rgba(0.15f, 0.35f, 1.0f, a * (flash ? 0.3f : 1.0f)), wf) - v); }
            else if (s->kind == RRO_RIDER || s->kind == RRO_PLAYER) {   /* a bike seen from behind: its tail light under the seat, bright and bigger while braking */
                float br = s->kind == RRO_PLAYER ? W3PlayerBrake(s->id) : W3Brake(s->id, vp + s->objDepth - 1.0, now), a = dark * 0.8f + br * (1 - dark * 0.8f), lx = (x0 + x1) * 0.5f, ly = y0 + bh * 0.62f, mx[2], my[2]; int nl = 0, e2, lj = -1, pick;
                for (j = i; j < g_w3ns; j++) { const W3Spr *t = &g_w3s[j]; const W3Red *rd;   /* on the sprite's own red square(s): one lamp, or two side by side */
                    if (t->id == s->id && t->tx && !W3IsGameShadow(t) && (rd = W3RedSpots(t->tx)) && rd->n) {
                        for (e2 = 0; e2 < rd->n && e2 < 2; e2++) if (W3TexToScreen(t->u, t->v, P + 8 * j, P + 8 * j + 4, rd->u[e2], rd->v[e2], &mx[nl], &my[nl])) nl++;
                        if (nl) { lj = j; break; } } }
                pick = nl == 2 ? -1 : nl ? 0 : -2;
                if (nl == 2 && s->yaw < 9.5f) { float cxm = (x0 + x1) * 0.5f; pick = 0; if (fabsf(mx[1] - cxm) < fabsf(mx[0] - cxm)) { mx[0] = mx[1]; my[0] = my[1]; pick = 1; } nl = 1; }   /* (two lamps only on a super bike, as its headlights: else the one in the middle) */
                if (s->kind == RRO_PLAYER && getenv("RR_W3LENSDUMP"))   /* (test switch: the player's pictures with their lens, W3LensDump) */
                    for (j = i; j < g_w3ns; j++) { const W3Spr *t = &g_w3s[j]; if (t->id == s->id && t->kind == s->kind && t->tx) { int sh = W3IsGameShadow(t);
                        W3LensDump(t, sh ? NULL : W3RedSpots(t->tx), j == lj ? pick : -2, sh); } }
                if (nl) { lx = nl == 2 ? (mx[0] + mx[1]) * 0.5f : mx[0]; ly = nl == 2 ? (my[0] + my[1]) * 0.5f : my[0]; }   /* (no lamp found in this picture: no lens - better none than a guessed one) */
                for (e2 = 0; e2 < nl && a > 0.03f && nr < 64; e2++) {   /* the lens itself: a rectangle (W3RectTex, drawn after the round glows), larger while braking */
                    W3Lens *L = &lens[nr++]; float sc2 = nl == 2 ? 0.6f : 1.0f; L->x = mx[e2]; L->y = my[e2]; L->rx = bw * (0.17f + 0.05f * br) * sc2; L->ry = bw * (0.075f + 0.025f * br); L->d = d;
                    L->rgba = W3Rgba(1.0f, 0.10f + 0.12f * br, 0.05f + 0.05f * br, a); L->core = br > 0.05f ? W3Rgba(1.0f, 0.6f, 0.5f, br) : 0; L->tex = -1;
                    if (lj >= 0 && g_w3s[lj].tx->rspr >= 0 && (L->tex = W3LampTex(g_w3s[lj].tx->rspr)) >= 0) {   /* a rider sprite: exactly its lamp's pixels, where the sprite is drawn */
                        L->tex3 = W3LampTex3D(g_w3s[lj].tx->rspr, &L->texc); L->rgba3 = W3Rgba(1.0f, 1.0f, 1.0f, a);
                        const W3Spr *t = &g_w3s[lj]; const RlLamp *rl = &g_rlLamp[W3LampSpr(t->tx->rspr)]; float u0 = (t->tx->lox + rl->x - 1.0f) / t->tx->w, u1 = (t->tx->lox + rl->x + rl->w + 1.0f) / t->tx->w, v0 = (t->tx->loy + rl->y - 1.0f) / t->tx->h, v1 = (t->tx->loy + rl->y + rl->h + 1.0f) / t->tx->h; int c;
                        for (c = 0; c < 4; c++) if (!W3TexToScreen(t->u, t->v, P + 8 * lj, P + 8 * lj + 4, c == 0 || c == 3 ? u0 : u1, c < 2 ? v0 : v1, &L->qx[c], &L->qy[c])) L->tex = -1; } }
                if (nl && br > 0.05f && dark > 0.05f && nv + 18 <= 6 * cap + W3_HALOV) {   /* braking after dark: a strong red glow round it */
                    nv = (int)(W3ClipHalo(v + nv, lx, ly, bw * 1.15f, w, h, d, W3Rgba(1.0f, 0.06f, 0.03f, 1.0f * br * dark), wf) - v);
                    nv = (int)(W3ClipHalo(v + nv, lx, ly, bw * 0.45f, w, h, d, W3Rgba(1.0f, 0.12f, 0.06f, br), wf) - v); } }
            else { double c = cos(s->yaw * 2 * 3.14159265358979); int bl = W3CarBlink(s->id, s->lat, now);
                if (bl && fabs(c) > 0.5) {   /* changing lanes: its amber indicator on that side, by day too (on 0.38 s of every 0.7) */
                    float bx = bl > 0 ? x1 - bw * 0.15f : x0 + bw * 0.15f, by = y1 - bh * (c > 0 ? 0.40f : 0.32f); static int lg = -1; if (lg < 0) lg = getenv("RR_CARLANELOG") != NULL;
                    if (lg) LOG("carblink id %08x dir %d lat %.1f yaw %.3f on %d at %.0f %.0f wide %.0f dist %.0f", s->id, bl, s->lat, s->yaw, fmod(now, 0.7) < 0.38, bx, by, bw, d);
                    if (fmod(now, 0.7) < 0.38 || getenv("RR_BLINKTEST")) {
                        if (dark > 0.05f && nv + 18 <= 6 * cap + W3_HALOV) nv = (int)(W3ClipHalo(v + nv, bx, by, bw * 0.85f, w, h, d, W3Rgba(1.0f, 0.50f, 0.03f, 0.9f * dark), wf) - v);   /* after dark: a wide amber glow round it, as a brake light's (user, 2026-12-31) */
                        nv = (int)(W3ClipHalo(v + nv, bx, by, bw * 0.30f, w, h, d, W3Rgba(1.0f, 0.62f, 0.05f, 0.85f), wf) - v);
                        nv = (int)(W3ClipHalo(v + nv, bx, by, bw * 0.13f, w, h, d, W3Rgba(1.0f, 0.80f, 0.30f, 1.0f), wf) - v); } }
                if (dark < 0.05f) continue;
                if (c > 0.5) {   /* seen from behind: red tail lights */
                    nv = (int)(W3ClipHalo(v + nv, x0 + bw * 0.2f, y1 - bh * 0.38f, bw * 0.18f, w, h, d, W3Rgba(1.0f, 0.10f, 0.05f, dark), wf) - v);
                    nv = (int)(W3ClipHalo(v + nv, x1 - bw * 0.2f, y1 - bh * 0.38f, bw * 0.18f, w, h, d, W3Rgba(1.0f, 0.10f, 0.05f, dark), wf) - v); }
                else if (c < -0.5) {   /* oncoming: headlights */
                    nv = (int)(W3ClipHalo(v + nv, x0 + bw * 0.2f, y1 - bh * 0.3f, bw * 0.34f, w, h, d, W3Rgba(1.0f, 0.95f, 0.80f, dark), wf) - v);
                    nv = (int)(W3ClipHalo(v + nv, x1 - bw * 0.2f, y1 - bh * 0.3f, bw * 0.34f, w, h, d, W3Rgba(1.0f, 0.95f, 0.80f, dark), wf) - v); } }
        }
        if (nv > first && nb < cap) { b[nb].first = first; b[nb].count = nv - first; b[nb].tex = gt; b[nb].alpha = 3; nb++; }
        {   int rt = W3RectTex(), k2; first = nv;   /* the bikes' rectangular tail / brake light lenses, with a white-hot middle while braking */
            for (k2 = 0; k2 < nr && nv + 12 <= 6 * cap + W3_HALOV && nb + 3 < cap; k2++) { const W3Lens *L = &lens[k2];
                if (L->tex >= 0) {   /* the lamp's own pixels: a batch of its own (its own picture) */
                    if (nv > first) { b[nb].first = first; b[nb].count = nv - first; b[nb].tex = rt; b[nb].alpha = 3; nb++; }
                    first = nv; nv = (int)(W3ClipQuad(v + nv, L->qx, L->qy, w, h, L->d, L->tex3 >= 0 ? L->rgba3 : L->rgba, wf) - v);   /* the lens (bevelled, its colour in the picture) */
                    if (L->tex3 >= 0) { b[nb].first = first; b[nb].count = nv - first; b[nb].tex = L->tex3; b[nb].alpha = 5; nb++; first = nv; }   /* (laid over: its shading shows) */
                    if (L->core) nv = (int)(W3ClipQuad(v + nv, L->qx, L->qy, w, h, L->d, L->core, wf) - v);   /* braking: white-hot over the same pixels */
                    if (nv > first) { b[nb].first = first; b[nb].count = nv - first; b[nb].tex = L->tex3 >= 0 && L->texc >= 0 ? L->texc : L->tex; b[nb].alpha = 3; nb++; } first = nv; continue; }
                if (rt < 0) continue;
                nv = (int)(W3ClipRect(v + nv, L->x, L->y, L->rx, L->ry, w, h, L->d, L->rgba, wf) - v);
                if (L->core) nv = (int)(W3ClipRect(v + nv, L->x, L->y, L->rx * 0.7f, L->ry * 0.55f, w, h, L->d, L->core, wf) - v); }
            if (nv > first && nb < cap) { b[nb].first = first; b[nb].count = nv - first; b[nb].tex = rt; b[nb].alpha = 3; nb++; } }
    }
    memset(&f, 0, sizeof f);
    f.vp[0] = f.vp[5] = f.vp[10] = f.vp[15] = 1;   /* the vertices are in clip space already */
    WxWorld(&f); f.clipSpace = 1;   /* the light of the hour, the world's lights and the fog, per pixel at the sprites' world points */
    memcpy(f.eye, wf->eye, sizeof f.eye); memcpy(f.right, wf->right, sizeof f.right);
    f.nLights = wf->nLights; memcpy(f.light, wf->light, sizeof f.light); memcpy(f.lightCol, wf->lightCol, sizeof f.lightCol); memcpy(f.spot, wf->spot, sizeof f.spot); f.nSpots = wf->nSpots;
    f.target = target; f.w = tw; f.h = th; f.keepDepth = 1;
    f.dynBatches = b; f.nDynBatches = nb; f.dynMasks = bm;
    if (!W3ShadeOld()) {   /* what the sun throws on the sprites: the world's shadow map, and the cards' - trees, poles, lamps (W3Cards), then the riders themselves, each pushed away from the sun by its own
                              size so that it does not shade itself, only what stands beyond it */
        static R3Batch *cb; static int cbCap; float sun[3]; int nc, j;
        f.shadow = wf->shadow; memcpy(f.shadowVP, wf->shadowVP, sizeof f.shadowVP);
        if (cbCap < W3_CARDS + cap) { free(cb); cbCap = W3_CARDS + cap; cb = (R3Batch *)malloc(sizeof(R3Batch) * cbCap); if (!cb) cbCap = 0; }
        if (cb && (nc = W3Cards(&f, wf, vp, v, nv, cb, W3_CARDS, sun)) >= 0) {
            for (i = 0; i < nc; i++) nv += cb[i].count;
            for (i = 0; i < g_w3ns && nc < cbCap; i++) { const W3Spr *s = &g_w3s[i]; static const int o6[6] = { 0, 1, 2, 0, 2, 3 }; float q[4][3], x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, a[3], c[3], push; double d = s->dObj > 30 ? s->dObj : 30; int tex;
                if (!(s->kind == RRO_RIDER || s->kind == RRO_PLAYER || s->kind == RRO_COP) || !s->t || !s->tx || s->mk || s->objDepth < 0 || W3IsGameShadow(s) || d > f.cardFar || W3InTunnelAt(vp + s->objDepth - 1.0)) continue;
                for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == s->id && g_w3s[j].tx && !W3IsGameShadow(&g_w3s[j])) for (k = 0; k < 4; k++) { float X = P[8 * j + k], Y = P[8 * j + 4 + k]; if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; }
                W3Unproj(wf, x0, y0, d, a); W3Unproj(wf, x1, y1, d, c); push = sqrtf((a[0] - c[0]) * (a[0] - c[0]) + (a[1] - c[1]) * (a[1] - c[1]) + (a[2] - c[2]) * (a[2] - c[2])); if (push > 260) push = 260;
                tex = R3_External(&g_w3r, (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(s->t), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL)); if (tex < 0) continue;
                for (k = 0; k < 4; k++) { W3Unproj(wf, P[8 * i + k], P[8 * i + 4 + k], d, q[k]); for (j = 0; j < 3; j++) q[k][j] -= sun[j] * push; }
                cb[nc].first = nv; cb[nc].count = 6; cb[nc].tex = tex; cb[nc].alpha = 0; nc++;
                for (k = 0; k < 6; k++) { R3Vert *o = &v[nv++]; int c6 = o6[k]; o->x = q[c6][0]; o->y = q[c6][1]; o->z = q[c6][2]; o->u = s->u[c6]; o->v = s->v[c6]; o->ox = o->oy = 0; o->tex = 0; o->rgba = 0xffffffffu; } }
            f.cardBatches = cb; f.nCardBatches = nc; }
        if (getenv("RR_SHADEDIMLOG")) { static int nl; if (nl++ % 60 == 0) LOG("ridershade frame %lu map %.2f cards %.2f (%d batches)", (unsigned long)g_frame, f.shadow, f.card, f.nCardBatches); } }   /* (test switch) */
    f.dyn = v; f.nDyn = nv;
    R3_Render(&g_w3r, &f);
    R3_ExternalClear(&g_w3r); }

static void W3AddLight(R3Frame *f, const float *p, float radius, float r, float g, float b)
{   if (f->nLights >= 16) return;
    f->light[f->nLights][0] = p[0]; f->light[f->nLights][1] = p[1]; f->light[f->nLights][2] = p[2]; f->light[f->nLights][3] = radius;
    f->lightCol[f->nLights][0] = r; f->lightCol[f->nLights][1] = g; f->lightCol[f->nLights][2] = b; f->lightCol[f->nLights][3] = 0; f->nLights++; }
/* the frame's lights and halos: point lights into f, halo vertices into v (capacity cap); returns the halo vertices */
static int W3OnScreen(int i, int w, int h)   /* sprite polygon i (as drawn, W3Place) is inside the frame: its middle across in it, its foot not under it */
{   const float *P = g_w3P + 8 * i; float mx = (P[0] + P[1] + P[2] + P[3]) * 0.25f, top = P[4], bot = P[4]; int k;
    if (g_w3Pcap < g_w3ns) return 1;
    for (k = 1; k < 4; k++) { if (P[4 + k] < top) top = P[4 + k]; if (P[4 + k] > bot) bot = P[4 + k]; }
    return mx >= 0 && mx <= w && top < h && bot > 0; }
static int WpTorch(void);   /* weapons.inc */
static float W3FlareLight(const R3Frame *f, float *pt);   /* below */
static int W3Lights(R3Frame *f, R3Vert *v, int cap, double p, const float *eye, int w, int h)
{   float dark = WxDark(); double sec = WxSeconds(); int kc = (int)floor(p), lo = 0, hi = g_w3nlamp, i, nv = 0, best[15], nb = 0; float bd[15];
    int kEnd = kc + (int)(W3Far() / W3_L); int flash = W3CopFlash(sec);
    f->nLights = 0;
    while (lo < hi) { int m = (lo + hi) / 2; if (g_w3lamp[m].piece < kc - 1) lo = m + 1; else hi = m; }
    for (i = lo; i < g_w3nlamp && g_w3lamp[i].piece <= kEnd; i++) {
        const W3Lamp *L = &g_w3lamp[i]; float lx = L->x + f->right[0] * L->gox, ly = L->y + L->goy, lz = L->z + f->right[2] * L->gox, d2, a;
        if (L->fork) {   /* the sign before a fork: its two amber lamps flash by turns, day and night; in the dark, the rain and the snow they glow wide, light the road under them and carry far
                            through the fog (user 2026-12-26) */
            float b = 0.5f + 0.5f * sinf((float)fmod(sec * 1.1, 1.0) * 6.2831853f + (L->fork == 2 ? 3.14159265f : 0)), s = dark > 0.35f || WxWeather() ? 1.0f : 0.35f + 1.8f * dark, dh; b = 0.12f + 0.88f * b * b * (3 - 2 * b);
            dh = sqrtf((lx - eye[0]) * (lx - eye[0]) + (lz - eye[2]) * (lz - eye[2])); if (s > 1) s = 1;
            if (s > 0.6f && b > 0.4f) { float d3 = dh * dh; int fresh = nb < 15, k = fresh ? nb++ : 14; if (fresh || d3 < bd[14]) { while (k > 0 && bd[k - 1] > d3) { bd[k] = bd[k - 1]; best[k] = best[k - 1]; k--; } bd[k] = d3; best[k] = i; } }
            if (nv + 18 > cap || !W3InView(lx, ly, lz, 400)) continue;
            {   float core = 40, far1 = dh * 0.009f; if (core < far1) core = far1;   /* (far off: still a point of light) */
                if (g_fkN + 12 <= (int)(sizeof g_fkV / sizeof g_fkV[0])) {
                    if (s > 0.6f) g_fkN = (int)(W3HaloFar(g_fkV + g_fkN, L, core * 6.5f, W3Rgba(1.0f, 0.50f, 0.05f, s * b)) - g_fkV);
                    g_fkN = (int)(W3HaloFar(g_fkV + g_fkN, L, core * 3.0f, W3Rgba(1.0f, 0.56f, 0.06f, s * b)) - g_fkV); }
                nv = (int)(W3HaloFar(v + nv, L, core * 1.3f, W3Rgba(1.0f, 0.90f, 0.62f, b)) - v); }
            continue; }
        if (!L->cop && dark < 0.02f) continue;
        if (L->refl) {   /* a reflector post's circle (user 2026-12-16 "at night can you make the reflector .. reflect the headlights from a distance please they should just shine
                            abit where the circles are"): it shines back when it is in the bike's headlight - ahead, within ~20 degrees of the view's heading - brighter near the beam's
                            middle and nearer, out to ~45 pieces; a small orange glint, a point far off; no light of its own */
            float fx = -f->right[2], fz = f->right[0], dx = lx - eye[0], dz = lz - eye[2], dh = sqrtf(dx * dx + dz * dz), cs, beam, fall, hs;
            if (dh < 150 || nv + 12 > cap) continue;
            cs = (dx * fx + dz * fz) / dh; if (cs < 0.94f) continue;
            beam = (cs - 0.94f) / 0.045f; if (beam > 1) beam = 1; beam = beam * beam * (3 - 2 * beam);
            fall = dh < 6000 ? 1.0f : dh > 30000 ? 0.0f : 1.0f - (dh - 6000) / 24000.0f; if (fall <= 0 || !W3InView(lx, ly, lz, 60)) continue;
            hs = L->w * 1.6f; if (hs < dh * 0.0022f) hs = dh * 0.0022f;
            nv = (int)(W3Halo(v + nv, L, 0, hs * 2.2f, W3Rgba(1.0f, 0.55f, 0.12f, 0.35f * dark * beam * fall)) - v);
            nv = (int)(W3Halo(v + nv, L, 0, hs, W3Rgba(1.0f, 0.80f, 0.45f, 0.9f * dark * beam * fall)) - v); continue; }
        if (L->glow) {   /* a railing light: a small warm halo, no light of its own */
            if (nv + 12 > cap || !W3InView(lx, ly, lz, 120)) continue;
            nv = (int)(W3Halo(v + nv, L, 0, 46, W3Rgba(1.0f, 0.72f, 0.38f, 0.45f * dark)) - v);
            nv = (int)(W3Halo(v + nv, L, 0, 14, W3Rgba(1.0f, 0.92f, 0.75f, 0.95f * dark)) - v); continue; }
        d2 = (lx - eye[0]) * (lx - eye[0]) + (ly - eye[1]) * (ly - eye[1]) + (lz - eye[2]) * (lz - eye[2]);
        {   int fresh = nb < 15, k = fresh ? nb++ : 14;   /* the 15 nearest light the world (+ a police rider) */
            if (fresh || d2 < bd[14]) { while (k > 0 && bd[k - 1] > d2) { bd[k] = bd[k - 1]; best[k] = best[k - 1]; k--; } bd[k] = d2; best[k] = i; } }
        if (nv + 18 > cap || !W3InView(lx, ly, lz, L->cop ? L->w * 0.8f : (L->w * 0.72f < 168 ? 168 : L->w * 0.72f > 624 ? 624 : L->w * 0.72f))) continue;   /* (its halo out of view: the light still lights the road) */
        if (L->cop) {   /* the roof bar: red one side, blue the other, taking turns */
            float hs = L->w * 0.16f; a = dark > 0.5f ? dark : 0.5f;
            nv = (int)(W3Halo(v + nv, L, -L->w * 0.18f, hs * (flash ? 1.6f : 0.8f), W3Rgba(1.0f, 0.12f, 0.08f, a * (flash ? 1.0f : 0.35f))) - v);
            nv = (int)(W3Halo(v + nv, L, L->w * 0.18f, hs * (flash ? 0.8f : 1.6f), W3Rgba(0.15f, 0.35f, 1.0f, a * (flash ? 0.35f : 1.0f))) - v); }
        else {   /* a sodium lamp: wide soft halo + bright core */
            float hs = L->w * 0.30f; if (hs < 70) hs = 70; if (hs > 260) hs = 260;
            nv = (int)(W3Halo(v + nv, L, 0, hs * 2.4f, W3Rgba(1.0f, 0.70f, 0.36f, 0.32f * dark)) - v);
            nv = (int)(W3Halo(v + nv, L, 0, hs * 0.6f, W3Rgba(1.0f, 0.90f, 0.70f, 0.9f * dark)) - v); }
    }
    {   float pt[3], a = W3FlareLight(f, pt), m = 0.7f + 0.2f * dark;   /* the flare gun's flare: red light on the road, the riders, the houses (user 2026-12-23 "the flare needs to light up dramatically like a real flare") */
        if (a > 0) { W3AddLight(f, pt, 320 + 40 * dark, 1.9f * m * a, 0.34f * m * a, 0.20f * m * a); if (nb > 14) nb = 14; } }
    for (i = 0; i < nb; i++) { const W3Lamp *L = &g_w3lamp[best[i]]; float pt[3]; pt[0] = L->x + f->right[0] * L->gox; pt[1] = L->y + L->goy * 0.9f; pt[2] = L->z + f->right[2] * L->gox;
        if (L->cop) { float a = (dark > 0.4f ? dark : 0.4f) * 1.2f; W3AddLight(f, pt, 1400, flash ? a : 0.1f * a, 0.05f * a, flash ? 0.05f * a : a * 1.1f); }
        else if (L->fork) { float b = 0.5f + 0.5f * sinf((float)fmod(sec * 1.1, 1.0) * 6.2831853f + (L->fork == 2 ? 3.14159265f : 0)), a = (dark > 0.5f ? dark : 0.5f) * b; W3AddLight(f, pt, 1100, 1.0f * a, 0.55f * a, 0.10f * a); }
        else { float rad = L->goy * 1.7f; if (rad < 1000) rad = 1000; W3AddLight(f, pt, rad, 0.80f * dark, 0.56f * dark, 0.28f * dark); } }   /* sodium: warm, a pool under each lamp */
    memset(f->spot, 0, sizeof f->spot); f->nSpots = 0;
    if (dark > 0.02f) {   /* headlights: a cone from each bike's front down the road ahead of it - the player's first, then the nearest others (6 at most) */
        int used[64], nu = 0, pass;
        for (pass = 0; pass < (getenv("RR_W3SPOT1") ? 1 : 2); pass++) for (;;) {
            int best = -1, j, k; double bdep = 1e9;
            for (i = 0; i < g_w3ns; i++) { const W3Spr *s = &g_w3s[i];
                if (!(pass ? (s->kind == RRO_RIDER || s->kind == RRO_COP || s->kind == RRO_CAR) : s->kind == RRO_PLAYER) || s->objDepth < 0 || !W3OnScreen(i, w, h)) continue;   /* (a bike off the screen: no cone - its light would come from nowhere) */
                for (j = 0; j < nu && used[j] != (int)s->id; j++) {} if (j < nu) continue;
                if (s->objDepth < bdep) { bdep = s->objDepth; best = i; } }
            if (best < 0 || f->nSpots >= 6 || nu >= 64) break;
            used[nu++] = (int)g_w3s[best].id;
            if (g_w3s[best].kind == RRO_CAR) {   /* a car: one wide cone from its front along the road, the way it drives (oncoming: towards the camera) */
                const W3Spr *s = &g_w3s[best]; double q = p + (s->objDepth - W3_EYE), dir = cos(s->yaw * 2 * 3.14159265358979) < 0 ? -1.0 : 1.0; float a[3], b[3], d[3], l, (*sp)[4] = f->spot[f->nSpots++];
                C3_PointF(&g_w3c, W3SprFr(s->oflags), q + 0.35 * dir, s->lat, 70, a); C3_PointF(&g_w3c, W3SprFr(s->oflags), q + 3.2 * dir, s->lat, 0, b);
                for (k = 0; k < 3; k++) d[k] = b[k] - a[k]; l = (float)sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (l < 1) l = 1;
                sp[0][0] = a[0]; sp[0][1] = a[1]; sp[0][2] = a[2]; sp[0][3] = 4600;
                sp[1][0] = d[0] / l; sp[1][1] = d[1] / l; sp[1][2] = d[2] / l; sp[1][3] = 0.9f;   /* cos 26 deg: wider than a bike's */
                sp[2][0] = 0.85f * dark; sp[2][1] = 0.82f * dark; sp[2][2] = 0.70f * dark; sp[2][3] = 0.975f;
                continue; }
            {   const W3Spr *s = &g_w3s[best]; double q = p + (s->objDepth - W3_EYE), U = s->lat, H = 110, cx, ry, sc, r; float g = s->kind == RRO_PLAYER ? (WpTorch() ? 1.6f : 1.0f) : 0.75f, tl[3];   /* (the Miner's Lamp charm: a brighter headlight) */ int twin = s->yaw >= 9.5f, lamp, drawn = 0;
                if (W3OrigAt(s->objDepth, &cx, &ry, &sc)) for (j = 0; j < g_w3ns; j++) {   /* the lamp: straight ahead of the sprite's red tail-light square */
                    const W3Spr *t = &g_w3s[j]; const W3Red *rd; float hx, hy;
                    if (t->id != s->id || !t->tx || W3IsGameShadow(t) || !(rd = W3RedSpots(t->tx)) || !rd->n) continue;
                    if (W3TexToScreen(t->u, t->v, t->x, t->y, rd->u[0], rd->v[0], &hx, &hy)) { U = (hx - cx) / sc; H = (ry - hy) / sc; if (H < 40) H = 40; if (H > 260) H = 260; }
                    if (g_w3Pcap >= g_w3ns && W3TexToScreen(t->u, t->v, g_w3P + 8 * j, g_w3P + 8 * j + 4, rd->u[0], rd->v[0], &hx, &hy)) {   /* where it is drawn (W3Place): */
                        W3Unproj(f, hx, hy, t->dObj > 30 ? t->dObj : 30, tl); drawn = 1; }   /* the tail light's world point as the sprites pass lights it (its depth) */
                    break; }
                if (s->kind == RRO_PLAYER) U += g_w3bikeOff;   /* (where the bike is drawn: W3MapObj) */
                r = W3Steer(s->id, q, s->lat, sec);   /* the bike's heading: the cone turns with it */
                if (getenv("RR_W3LOGL") && s->kind == RRO_PLAYER) { static int nh; if (++nh % atoi(getenv("RR_W3LOGL")) == 0) LOG("w3head q %.3f lat %.1f U %.1f H %.1f r %.1f drawn %d", q, s->lat, U, H, r, drawn); }
                for (lamp = 0; lamp < (twin ? 2 : 1) && f->nSpots < 6; lamp++) {   /* a super bike: two lamps side by side, their cones overlapping */
                    float a[3], b[3], d[3], l, (*sp)[4] = f->spot[f->nSpots++]; double du = twin ? (lamp ? 40 : -40) : 0, gg = twin ? g * 0.7 : g;
                    {   /* the lamp just ahead of the tail light where the bike is drawn, aimed along his heading (the road's direction where he is, turned
                           by his steering - not round the bend ahead): straight out and down to the road ~3.4 pieces on */
                        float t0[3], t1[3], hx, hz, hl, g0[3], gr[3], base[3]; double fw = 0.22 * W3_L, qv = q;
                        const C3Frame *Fs = W3SprFr(s->oflags); double Ul = Fs != W3Fr() ? s->lat : U;   /* (a bike on the other road than the camera: its own road, its own lateral) */
                        if (drawn) qv = p + ((tl[0] - eye[0]) * -f->right[2] + (tl[2] - eye[2]) * f->right[0]) / W3_L;   /* (the piece the drawn bike is at: its distance along the view) */
                        C3_PointF(&g_w3c, Fs, qv + 0.4, Ul + du, 0, t0); C3_PointF(&g_w3c, Fs, qv + 0.9, Ul + du + r * 0.5, 0, t1);   /* (a little into the bend, as a leaning bike's lamp) */
                        hx = t1[0] - t0[0]; hz = t1[2] - t0[2]; hl = (float)sqrt(hx * hx + hz * hz); if (hl < 1) hl = 1; hx /= hl; hz /= hl;
                        if (drawn) { base[0] = tl[0] + (float)(-hz * du); base[1] = tl[1]; base[2] = tl[2] + (float)(hx * du); }   /* (twin lamps: side by side across the heading) */
                        else C3_PointF(&g_w3c, Fs, q, Ul + du, H, base);
                        a[0] = base[0] + hx * (float)fw; a[1] = base[1]; a[2] = base[2] + hz * (float)fw;
                        C3_PointF(&g_w3c, Fs, qv, Ul, 0, g0); C3_PointF(&g_w3c, Fs, qv + 3.4, Ul + r * 3.4, 0, gr);
                        b[0] = a[0] + hx * (float)(3.4 * W3_L); b[2] = a[2] + hz * (float)(3.4 * W3_L); b[1] = base[1] - (float)H + (gr[1] - g0[1]); }
                    if (getenv("RR_W3LOGL") && s->kind == RRO_PLAYER && lamp == 0) { static int ns; if (++ns % atoi(getenv("RR_W3LOGL")) == 0) { float sa[2], sb[2]; int e;
                        for (e = 0; e < 2; e++) { const float *P = e ? b : a; double X = P[0] * f->vp[0] + P[1] * f->vp[4] + P[2] * f->vp[8] + f->vp[12], Y = P[0] * f->vp[1] + P[1] * f->vp[5] + P[2] * f->vp[9] + f->vp[13], W = P[0] * f->vp[3] + P[1] * f->vp[7] + P[2] * f->vp[11] + f->vp[15];
                            (e ? sb : sa)[0] = (float)(W > 1 ? (X / W + 1) * 0.5 : -1); (e ? sb : sa)[1] = (float)(W > 1 ? (1 - Y / W) * 0.5 : -1); }
                        LOG("w3cone screen fractions: apex %.3f,%.3f  aim %.3f,%.3f  (sprite x %.0f..%.0f of %d)", sa[0], sa[1], sb[0], sb[1], s->x[0], s->x[1], g_w3cam.centreX * 2); } }
                    for (k = 0; k < 3; k++) d[k] = b[k] - a[k]; l = (float)sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (l < 1) l = 1;
                    sp[0][0] = a[0]; sp[0][1] = a[1]; sp[0][2] = a[2]; sp[0][3] = 4200;
                    sp[1][0] = d[0] / l; sp[1][1] = d[1] / l; sp[1][2] = d[2] / l; sp[1][3] = 0.95f;   /* cos 18 deg: the cone's edge */
                    sp[2][0] = (float)(0.80 * dark * gg); sp[2][1] = (float)(0.77 * dark * gg); sp[2][2] = (float)(0.66 * dark * gg); sp[2][3] = 0.99f; } }   /* cos 8 deg: full inside */
            if (!pass) break; }
        }   /* test switch RR_W3SPOT1=1: the player's headlight only (the pass loop above) */
    for (i = 0; i < g_w3ns; i++) if (g_w3s[i].kind == RRO_COP) {   /* a police rider: the road round him flashes red / blue */
        double cx, ry, sc, mx = 0; int k; float pt[3]; const W3Spr *s = &g_w3s[i];
        if (!W3OrigAt(s->objDepth, &cx, &ry, &sc)) continue;
        for (k = 0; k < 4; k++) mx += s->x[k]; mx /= 4;
        if (W3SprFr(s->oflags) != W3Fr()) C3_PointF(&g_w3c, W3SprFr(s->oflags), p + (s->objDepth - W3_EYE), s->lat, 260, pt);   /* (on the other road: its own lateral there) */
        else C3_PointF(&g_w3c, W3Fr(), p + (s->objDepth - W3_EYE), (mx - cx) / sc, 260, pt);
        {   float a = (dark > 0.4f ? dark : 0.4f) * 1.8f * 0.8f; W3AddLight(f, pt, 1800, flash ? a : 0.08f * a, 0.05f * a, flash ? 0.05f * a : a * 1.2f); }   /* (police lights 20 % softer: user, 2026-11-15) */
        break; }
    if (getenv("RR_W3LOGL")) { static int nl; if (++nl % atoi(getenv("RR_W3LOGL")) == 0) { int kn[5] = { 0, 0, 0, 0, 0 }, j; for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind >= 0 && g_w3s[j].kind < 5) kn[g_w3s[j].kind]++;
        for (j = 0; j < g_w3ns; j++) if ((g_w3s[j].kind == RRO_PLAYER || g_w3s[j].kind == RRO_RIDER) && g_w3s[j].tx) { const W3Red *r = W3RedSpots(g_w3s[j].tx); if (r && r->n) LOG("w3red %.8s %dx%d kind %d: %d lamps %.2f,%.2f %.2f,%.2f", g_w3s[j].name, g_w3s[j].tx->w, g_w3s[j].tx->h, g_w3s[j].kind, r->n, r->u[0], r->v[0], r->u[1], r->v[1]); }
        LOG("w3lights %d: piece %d dark %.2f lamps %d..%d (first %d at piece %d) lit %d halo verts %d; sprites none %d car %d cop %d rider %d player %d spots %d", nl, kc, dark, lo, i, g_w3nlamp, lo < g_w3nlamp ? g_w3lamp[lo].piece : -1, f->nLights, nv, kn[0], kn[1], kn[2], kn[3], kn[4], f->nSpots); } }   /* test switch RR_W3LOGL=<k> */
    return nv; }

/* ---- fire hydrants (user, 2026-11-14: "when a rider rides over a fire hydrant and breaks it can you spray water up into the air"): the hydrant
   billboards (HYDRNT*) found once (W3Hydrants); a rider (any: the game's sprites RRO_RIDER / PLAYER / COP, where the 3D world puts them) within
   W3_HYDHIT of one breaks it (W3HydCheck): its billboard is taken out of the course mesh (collapsed: W3HideHyd, static and live; the live stretch
   again whenever it is rebuilt) and from then on a stump is drawn there - the mod's picture <NAME>_broken.png beside the hydrant's own (hdtex.inc
   HdTrackDir; made by analysis\trees_hd\scripts\trees.py broken) - with a jet of water: droplets thrown up, falling back, a mist round the foot.
   Drawing only: the game's own collisions are untouched.  Test switch RR_W3HYDTEST=1: every hydrant broken from the start ---- */
#define W3_HYDHIT 46.0f
typedef struct W3Hyd { float x, y, z, oxa, oxb, oya, oyb; int tex, broken; double t0; } W3Hyd;
static W3Hyd *g_w3hyd; static int g_w3nhyd;
static int g_w3hydTex[8], g_w3hydSrc[8], g_w3hydGen = -1, g_w3nhydTex;   /* the stumps' renderer textures, by the hydrant's course texture */
static const char *HdTrackDir(void);   /* hdtex.inc: the mod's picture folder of this track ("" = none) */
static void W3Hydrants(void)
{   int i = 0, j, t, cap = 0;
    free(g_w3hyd); g_w3hyd = NULL; g_w3nhyd = 0;
    while (i < g_w3c.nv) {
        const C3Vert *v = &g_w3c.v[i]; W3Hyd *H; float oxa = 1e9f, oxb = -1e9f, oya = 1e9f, oyb = -1e9f;
        t = (int)v->tex;
        if ((v->ox == 0 && v->oy == 0) || t < 0 || t >= g_w3a.ntex || strncmp(g_w3a.tex[t].name, "HYDRNT", 6)) { i++; continue; }
        for (j = i; j < g_w3c.nv && j < i + 6 && g_w3c.v[j].x == v->x && g_w3c.v[j].y == v->y && g_w3c.v[j].z == v->z && (int)g_w3c.v[j].tex == t; j++) {
            const C3Vert *q = &g_w3c.v[j]; if (q->ox < oxa) oxa = q->ox; if (q->ox > oxb) oxb = q->ox; if (q->oy < oya) oya = q->oy; if (q->oy > oyb) oyb = q->oy; }
        if (g_w3nhyd == cap) { W3Hyd *n = (W3Hyd *)realloc(g_w3hyd, sizeof(W3Hyd) * (cap = cap ? cap * 2 : 256)); if (!n) break; g_w3hyd = n; }
        H = &g_w3hyd[g_w3nhyd++]; memset(H, 0, sizeof *H);
        H->x = v->x; H->y = v->y; H->z = v->z; H->oxa = oxa; H->oxb = oxb; H->oya = oya; H->oyb = oyb; H->tex = t;
        H->broken = getenv("RR_W3HYDTEST") != NULL; H->t0 = GetTickCount() / 1000.0 - (g_w3nhyd % 7) * 0.31;
        i = j; }
    g_w3nhydTex = 0; g_w3hydGen = -1;
    LOG("world3d: %d fire hydrants", g_w3nhyd); }
static int W3HideHyd(C3Course *c, const W3Hyd *H)   /* collapse the hydrant's billboard in course c: 1 = found */
{   int j, n = 0;
    for (j = 0; j < c->nv; j++) { C3Vert *q = &c->v[j];
        if ((q->ox != 0 || q->oy != 0) && (int)q->tex == H->tex && fabsf(q->x - H->x) < 2 && fabsf(q->z - H->z) < 2 && fabsf(q->y - H->y) < 40) { q->ox = q->oy = 0; n++; } }   /* (one point, no size: nothing drawn) */
    return n > 0; }
static void W3HydHideLive(void) { int i; for (i = 0; i < g_w3nhyd; i++) if (g_w3hyd[i].broken) W3HideHyd(&g_w3l, &g_w3hyd[i]); }   /* (the live stretch, built again) */
static void W3HydBreak(W3Hyd *H)
{   H->broken = 1; H->t0 = GetTickCount() / 1000.0;
    if (g_w3r.vbStatic && W3HideHyd(&g_w3c, H)) R3_SetStatic(&g_w3r, (const R3Vert *)g_w3c.v, g_w3c.nv);
    if (g_w3lo >= 0 && W3HideHyd(&g_w3l, H) && g_w3livePend != 1) R3_SetLive(&g_w3r, (const R3Vert *)g_w3l.v, g_w3l.nv);   /* (mid-step: the step's upload has it) */
    LOG("world3d: hydrant at %.0f %.0f %.0f broken", H->x, H->y, H->z); }
static void W3HydCheck(double p)   /* the riders where the 3D world puts them: one on a hydrant breaks it */
{   int i, k;
    if (!g_w3nhyd) return;
    if (getenv("RR_W3HYDTEST")) { static int once; if (!once) { once = 1; for (k = 0; k < g_w3nhyd; k++) if (g_w3hyd[k].broken) { g_w3hyd[k].broken = 0; W3HydBreak(&g_w3hyd[k]); } } }
    for (i = 0; i < g_w3ns; i++) { const W3Spr *s = &g_w3s[i]; float pt[3];
        if ((s->kind != RRO_RIDER && s->kind != RRO_PLAYER && s->kind != RRO_COP) || s->objDepth < 0 || s->objDepth > 6) continue;
        C3_PointF(&g_w3c, W3SprFr(s->oflags), p + (s->objDepth - W3_EYE), s->lat, 0, pt);
        for (k = 0; k < g_w3nhyd; k++) { W3Hyd *H = &g_w3hyd[k]; float dx = pt[0] - H->x, dz = pt[2] - H->z;
            if (!H->broken && dx * dx + dz * dz < W3_HYDHIT * W3_HYDHIT && fabsf(pt[1] - H->y) < 120) W3HydBreak(H); } } }
static int W3HydStumpTex(int tex)   /* the stump picture of hydrant texture tex (-1 = none) */
{   int i; char path[MAX_PATH]; const char *dir; SDL_Surface *s, *c;
    if (g_w3hydGen != g_w3texGen) { g_w3nhydTex = 0; g_w3hydGen = g_w3texGen; }
    for (i = 0; i < g_w3nhydTex; i++) if (g_w3hydSrc[i] == tex) return g_w3hydTex[i];
    if (g_w3nhydTex >= 8) return -1;
    g_w3hydSrc[g_w3nhydTex] = tex; g_w3hydTex[g_w3nhydTex] = -1;
    dir = HdTrackDir();
    if (dir && dir[0]) { char nm[9]; memcpy(nm, g_w3a.tex[tex].name, 8); nm[8] = 0; for (i = 0; i < 8 && nm[i] && nm[i] != ' '; i++) {} nm[i] = 0;
        _snprintf(path, sizeof path, "%s\\%s_broken.png", dir, nm); path[sizeof path - 1] = 0;
        if ((s = SDL_LoadPNG(path)) != NULL) {
            if ((c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888)) != NULL) { unsigned *px = (unsigned *)malloc((size_t)c->w * c->h * 4); int y, x;
                if (px) { for (y = 0; y < c->h; y++) for (x = 0; x < c->w; x++) { unsigned q = ((const unsigned *)((const BYTE *)c->pixels + (size_t)y * c->pitch))[x];
                        px[y * c->w + x] = (q & 0xFF00FF00u) | ((q >> 16) & 255) | ((q & 255) << 16); }   /* (ARGB -> ABGR, as the course's pictures) */
                    g_w3hydTex[g_w3nhydTex] = R3_Texture(&g_w3r, px, c->w, c->h); free(px); }
                SDL_DestroySurface(c); }
            SDL_DestroySurface(s); } }
    return g_w3hydTex[g_w3nhydTex++]; }
/* this frame's broken hydrants near the eye: stumps (batch alpha 0, by texture) and water (the glow picture, added: batch alpha 3) */
static int W3HydDraw(R3Vert *v, int start, int cap, R3Batch *cb, int *nb, int nbcap, const float *eye)
{   static const int o6[6] = { 0, 3, 1, 1, 3, 2 }; int i, k, j, nv = start, first; double now = GetTickCount() / 1000.0;
    for (i = 0; i < g_w3nhyd && *nb < nbcap - 1; i++) {   /* the stumps */
        const W3Hyd *H = &g_w3hyd[i]; int t; float dx = H->x - eye[0], dz = H->z - eye[2];
        if (!H->broken || dx * dx + dz * dz > 9000.0f * 9000.0f || nv + 6 > cap || !W3InView(H->x, H->y + H->oyb * 0.5f, H->z, H->oyb + 40) || (t = W3HydStumpTex(H->tex)) < 0) continue;
        first = nv;
        for (j = 0; j < 6; j++) { int q = o6[j]; R3Vert *o = &v[nv++];
            o->x = H->x; o->y = H->y; o->z = H->z; o->rgba = 0xffffffffu; o->tex = 0;
            o->ox = (q == 0 || q == 3) ? H->oxa : H->oxb; o->oy = q < 2 ? H->oya : H->oyb; if (o->ox == 0 && o->oy == 0) o->ox = 0.01f;
            o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 1.0f : 0.0f; }
        cb[*nb].first = first; cb[*nb].count = 6; cb[*nb].tex = t; cb[*nb].alpha = 0; (*nb)++; }
    if (W3GlowTex() < 0 || !g_vid.spray) return nv - start;   /* (True 3D detail > Spray and splashes off: no water jets) */
    first = nv;
    for (i = 0; i < g_w3nhyd; i++) {   /* the water: droplets in a jet (~1.3 s up and down, each its own phase; 180 of them), a mist at the foot */
        const W3Hyd *H = &g_w3hyd[i]; float dx = H->x - eye[0], dz = H->z - eye[2], top = H->oyb * 0.42f; double age;
        if (!H->broken || dx * dx + dz * dz > 6000.0f * 6000.0f || !W3InView(H->x, H->y + 160, H->z, 260)) continue;   /* (the jet: ~270 high, ~100 across) */
        age = now - H->t0;
        for (k = 0; k < 210 && nv + 6 <= cap; k++) {
            unsigned hh = (unsigned)k * 2654435761u ^ (unsigned)i * 40503u; float r1, r2, r3, ph, T = 1.3f, t, vx, vz, vy, s, a, px, py, pz; unsigned col;
            hh ^= hh >> 13; hh *= 2246822519u; hh ^= hh >> 16; r1 = (hh & 1023) / 1023.0f; r2 = ((hh >> 10) & 1023) / 1023.0f; r3 = ((hh >> 20) & 1023) / 1023.0f;
            ph = (float)fmod(age / T + r1, 1.0); t = ph * T;
            if (k < 180) {   /* the jet: thrown up 170..260 units (a lane ~250: 2.5..3.5 m), spreading a little, falling back */
                vy = 580 + 140 * r2; vx = (r3 - 0.5f) * 70; vz = (r1 - 0.5f) * 70;
                px = H->x + vx * t; pz = H->z + vz * t; py = H->y + top + vy * t - 0.5f * 1000 * t * t;
                if (py < H->y) continue;
                s = 6 + 14 * ph + 5 * r3; a = 0.42f * (1 - ph * 0.55f); }
            else {   /* the mist round the foot */
                float an = r2 * 6.2832f, rr = 10 + 70 * ph; px = H->x + cosf(an) * rr; pz = H->z + sinf(an) * rr; py = H->y + 6 + 18 * ph; s = 10 + 26 * ph; a = 0.30f * (1 - ph); }
            col = W3Rgba(0.80f, 0.86f, 0.96f, a);   /* (added to the picture: the glow pass multiplies by alpha) */
            for (j = 0; j < 6; j++) { int q = o6[j]; R3Vert *o = &v[nv++];
                o->x = px; o->y = py; o->z = pz; o->rgba = col; o->tex = 0;
                o->ox = (q == 0 || q == 3) ? -s : s; o->oy = q < 2 ? -s : s;
                o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 1.0f : 0.0f; } } }
    if (nv > first && *nb < nbcap) { cb[*nb].first = first; cb[*nb].count = nv - first; cb[*nb].tex = W3GlowTex(); cb[*nb].alpha = 3; (*nb)++; }
    return nv - start; }

/* the casters (trees, bushes, lamp posts, poles: W3IsCaster) - found once among the built billboards (W3Casters) - and their shadows each frame
   (W3CasterShadows): the picture laid on the ground from its foot away from the sun (weather.inc WxSunShadow), as a card turned square to the sun,
   batch alpha 4 (render3d.h: darkens once per pixel, the riders' shadows share the stencil) */
typedef struct W3Cst { float x, y, z, oxa, oxb, oya, oyb, uL, uR, vB, vT; int piece, tex; } W3Cst;
static W3Cst *g_w3cst; static int g_w3ncst;
static int W3CstCmp(const void *a, const void *b) { return ((const W3Cst *)a)->piece - ((const W3Cst *)b)->piece; }
static int W3BldgCmp(const void *a, const void *b) { return ((const C3Bldg *)a)->piece - ((const C3Bldg *)b)->piece; }
static void W3Casters(void)
{   int i = 0, j, t, cap = 0;
    free(g_w3cst); g_w3cst = NULL; g_w3ncst = 0;
    while (i < g_w3c.nv) {
        const C3Vert *v = &g_w3c.v[i]; W3Cst *C; float oxa = 1e9f, oxb = -1e9f, oya = 1e9f, oyb = -1e9f, uL = 0, uR = 1, vB = 1, vT = 0;
        t = (int)v->tex;
        if ((v->ox == 0 && v->oy == 0) || t < 0 || t >= g_w3a.ntex || !W3IsCaster(g_w3a.tex[t].name)) { i++; continue; }
        for (j = i; j < g_w3c.nv && j < i + 6 && g_w3c.v[j].x == v->x && g_w3c.v[j].y == v->y && g_w3c.v[j].z == v->z && (int)g_w3c.v[j].tex == t; j++) {
            const C3Vert *q = &g_w3c.v[j];
            if (q->ox < oxa) { oxa = q->ox; uL = q->u; } if (q->ox > oxb) { oxb = q->ox; uR = q->u; } if (q->oy < oya) { oya = q->oy; vB = q->v; } if (q->oy > oyb) { oyb = q->oy; vT = q->v; } }
        if (g_w3ncst == cap) { W3Cst *n = (W3Cst *)realloc(g_w3cst, sizeof(W3Cst) * (cap = cap ? cap * 2 : 1024)); if (!n) break; g_w3cst = n; }
        C = &g_w3cst[g_w3ncst++];
        C->x = v->x; C->y = v->y; C->z = v->z; C->oxa = oxa; C->oxb = oxb; C->oya = oya; C->oyb = oyb; C->uL = uL; C->uR = uR; C->vB = vB; C->vT = vT; C->tex = t;
        C->piece = g_w3c.vpiece ? g_w3c.vpiece[i] : 0;
        i = j; }
    if (g_w3ncst) qsort(g_w3cst, g_w3ncst, sizeof(W3Cst), W3CstCmp);
    if (g_w3c.nbldg) qsort(g_w3c.bldg, g_w3c.nbldg, sizeof(C3Bldg), W3BldgCmp);   /* (the buildings' shadows: W3BldgShadows) */
    LOG("world3d: %d shadow casters (trees, lamps, poles), %d buildings", g_w3ncst, g_w3c.nbldg); }
static int W3CstTexCmp(const void *a, const void *b) { return g_w3cst[*(const int *)a].tex - g_w3cst[*(const int *)b].tex; }
/* the height of the 3D ground at world (x, z), from piece k0 on (the casters' shadows lie on it - user, 2026-11-15: "they should project a shadow onto
   the surface ... i can see floating shadows": a flat card at the foot's height hung in the air past a kerb, sank into a rising verge): the piece the
   point is along, its lateral off that piece's centre line, the cross-section height there (C3_GroundAt's rows: the live copy inside the live stretch),
   between the piece's two ends.  Each piece's row is made once a frame (stamp).  0 = not known there (a split road, past the cross-section's ends) */
static int W3GroundY(float x, float z, int k0, unsigned stamp, float *y)
{   static C3Row row[64]; static int rk[64], init; static const C3Course *rc[64]; static unsigned rs[64];
    const C3Frame *fr = g_w3c.frame; int k = k0, it, e; double f = 0, th, cx, cz, u, h[2];
    if (!fr || g_w3c.n < 3) return 0;
    if (!init) { for (e = 0; e < 64; e++) rk[e] = -1; init = 1; }
    for (it = 0; it < 8; it++) {   /* (the piece the point is along) */
        if (k < 0) k = 0; if (k > g_w3c.n - 2) k = g_w3c.n - 2;
        th = fr[k].heading; f = ((x - fr[k].x) * sin(th) + (z - fr[k].z) * cos(th)) / g_w3c.L;
        if (f < 0 && k > 0) k--; else if (f >= 1 && k < g_w3c.n - 2) k++; else break; }
    if (f < 0) f = 0; if (f > 1) f = 1;
    th = fr[k].heading + (fr[k + 1].heading - fr[k].heading) * f; cx = fr[k].x + (fr[k + 1].x - fr[k].x) * f; cz = fr[k].z + (fr[k + 1].z - fr[k].z) * f;
    u = (x - cx) * cos(th) - (z - cz) * sin(th);
    for (e = 0; e < 2; e++) {
        int kk = k + e, s = kk & 63, i; double best = -1e30; C3Course *cc = (g_w3l.piece && kk >= g_w3lo && kk < g_w3hi) ? &g_w3l : &g_w3c; const C3Row *r = &row[s];
        if (cc->piece[kk].layout == 2) return 0;   /* (a split road: two carriageways - the shadow stays flat) */
        if (rk[s] != kk || rc[s] != cc || rs[s] != stamp) { C3_Section(&cc->piece[kk].halfA, 0, &row[s]); rk[s] = kk; rc[s] = cc; rs[s] = stamp; }
        for (i = 0; i < C3_NP - 1; i++) {   /* (C3_RowHeight, but "not here" past the ends) */
            double a = r->u[i], b = r->u[i + 1], lo = a < b ? a : b, hi = a < b ? b : a, yy;
            if (u < lo || u > hi) continue;
            yy = hi > lo ? r->h[i] + (r->h[i + 1] - r->h[i]) * (u - a) / (b - a) : (r->h[i] > r->h[i + 1] ? r->h[i] : r->h[i + 1]);
            if (yy > best) best = yy; }
        if (best < -1e29) return 0;
        h[e] = best; }
    *y = (float)(fr[k].y + (fr[k + 1].y - fr[k].y) * f + h[0] + (h[1] - h[0]) * f);
    return 1; }
static int W3InTunnelAt(double q);   /* (above, W3Sprites) */
static int W3PieceOf(float x, float z, int k)   /* the piece the world point (x, z) is along, looked for from piece k on */
{   const C3Frame *fr = g_w3c.frame; int it; if (!fr || g_w3c.n < 3) return -1;
    for (it = 0; it < 12; it++) { double th, f; if (k < 0) k = 0; if (k > g_w3c.n - 2) k = g_w3c.n - 2; th = fr[k].heading; f = ((x - fr[k].x) * sin(th) + (z - fr[k].z) * cos(th)) / g_w3c.L;
        if (f < 0 && k > 0) k--; else if (f >= 1 && k < g_w3c.n - 2) k++; else break; }
    return k; }
#define W3_SHL 10   /* a caster's shadow: at most W3_SHL x W3_SHW cells, draped over the ground (W3GroundY) */
#define W3_SHW 3
#define W3_SHFAR 30    /* the trees', lamps', poles' shadows: pieces ahead, faded in over the last W3_SHIN (they came at full darkness 24 pieces off - user 2027-01-01 "the shadow pop in is distracting"; RR_OLDSHPOP=1 as before) */
#define W3_SHIN 16
static int W3CasterShadows(const R3Frame *f, R3Vert *v, int start, int cap, double p, R3Batch *cb, int *nb, int nbcap)   /* vertices v[start .. cap); returns how many */
{   static int sel[512]; static unsigned stamp; float bear, len, op = WxSunShadow(&bear, &len), fw[3], sd[3], ax[3]; int kc = (int)floor(p), lo = 0, hi = g_w3ncst, n = 0, i, k, nv = start, last = -1;
    if (!g_vid.oshadow) return 0;   /* (True 3D detail > Object shadows off) */
    if (op < 0.01f || g_w3NoShadow || !g_w3ncst) return 0;
    { float d3[3], fw3[3]; fw3[0] = -f->right[2]; fw3[1] = 0; fw3[2] = f->right[0]; if (WxSunDir(fw3, f->right, d3) <= 0) return 0; }   /* (only a real sun: no sun, no tree / lamp shadows) */
    fw[0] = -f->right[2]; fw[2] = f->right[0];
    sd[0] = -(fw[0] * cosf(bear) + f->right[0] * sinf(bear)); sd[2] = -(fw[2] * cosf(bear) + f->right[2] * sinf(bear));   /* away from the sun */
    ax[0] = sd[2]; ax[2] = -sd[0];   /* (square to it) */
    while (lo < hi) { int m = (lo + hi) / 2; if (g_w3cst[m].piece < kc - (g_r3ShFade ? 3 : 1)) lo = m + 1; else hi = m; }
    for (i = lo; i < g_w3ncst && g_w3cst[i].piece <= kc + (g_r3ShFade ? W3_SHFAR : 24) && n < 512; i++) sel[n++] = i;   /* (the next W3_SHFAR pieces) */
    qsort(sel, n, sizeof(int), W3CstTexCmp);
    stamp++;
    for (i = 0; i < n && nv + 6 * W3_SHL * W3_SHW <= cap; i++) {
        const W3Cst *C = &g_w3cst[sel[i]]; static const int o6[6] = { 0, 1, 2, 0, 2, 3 }; float in = g_r3ShFade ? (float)(W3_SHFAR - (C->piece - p)) / W3_SHIN : 1, half = (C->oxb - C->oxa) * 0.5f, mid = (C->oxa + C->oxb) * 0.5f, H = C->oyb - C->oya, bx, bz, by, c0[2], g[W3_SHW + 1][W3_SHL + 1][3];
        int gt = W3GpuTex(C->tex), nl, nw, a, b; unsigned rgba;
        if (in > 1) in = 1; if (gt < 0 || H <= 0 || in < 0.02f) continue;
        bx = C->x + f->right[0] * mid; bz = C->z + f->right[2] * mid; by = C->y + 6.0f;
        if (!W3InView(bx + sd[0] * H * len * 0.5f, by, bz + sd[2] * H * len * 0.5f, half + H * len * 0.5f + 20)) continue;   /* (the shadow out of view) */   /* (test switch RR_W3SHTEST=1: lifted, black) the foot on the ground (the pictures are sunk a little into it: oya < 0), just above it */
        /* draped over the ground: a grid of cells along the shadow (one every ~60 units) and across it (~120), each corner 6 units above the 3D ground
           under it - over a kerb, down onto the road, up a verge (where the ground is not known: the foot's height, as before) */
        int tun0 = 0; for (a = -4; a <= 4; a += 2) if (W3InTunnelAt(C->piece + a)) tun0 = 1;
        nl = (int)(H * len / 60); if (nl < 1) nl = 1; if (nl > W3_SHL) nl = W3_SHL;
        nw = (int)(2 * half / 120); if (nw < 1) nw = 1; if (nw > W3_SHW) nw = W3_SHW;
        c0[0] = bx - ax[0] * half; c0[1] = bz - ax[2] * half;
        for (a = 0; a <= nw; a++) for (b = 0; b <= nl; b++) { float *q = g[a][b], s = 2 * half * a / nw, t = H * len * b / nl, gy;
            q[0] = c0[0] + ax[0] * s + sd[0] * t; q[2] = c0[1] + ax[2] * s + sd[2] * t;
            q[1] = W3GroundY(q[0], q[2], C->piece, stamp, &gy) ? gy + 6.0f : by; }
        rgba = W3Rgba(getenv("RR_W3SHTEST") ? 1.0f : (op * 1.8f > 0.5f ? 0.5f : op * 1.8f) * in * in * (3 - 2 * in), 0, 0, 251.5f / 255.0f);   /* (darker than the bikes' halved ones; RR_W3SHTEST=1: black) */
        if (gt != last) { if (*nb >= nbcap) break; cb[*nb].first = nv; cb[*nb].count = 0; cb[*nb].tex = gt; cb[*nb].alpha = 4; (*nb)++; last = gt; }
        for (a = 0; a < nw; a++) for (b = 0; b < nl; b++) {
            {   float y0 = g[a][b][1], y1 = g[a + 1][b][1], y2 = g[a + 1][b + 1][1], y3 = g[a][b + 1][1], lo2 = y0, hi2 = y0;   /* (a cell on a steep face - a cliff, the rock cut beside the road: none.
                    The shadow draped over the ground ran down the face from the trees on top, dark bands across the rock - user notes 2026-12-14 Pacific Highway 2398 / 2444 "can you
                    hide these shadows on the right hand side on this cliff face") */
                if (y1 < lo2) lo2 = y1; if (y1 > hi2) hi2 = y1; if (y2 < lo2) lo2 = y2; if (y2 > hi2) hi2 = y2; if (y3 < lo2) lo2 = y3; if (y3 > hi2) hi2 = y3;
                if (hi2 - lo2 > 0.8f * H * len / nl + 20) continue; }
            if (tun0 && W3InTunnelAt(W3PieceOf((g[a][b][0] + g[a + 1][b + 1][0]) * 0.5f, (g[a][b][2] + g[a + 1][b + 1][2]) * 0.5f, C->piece))) continue;   /* (none on the road in a tunnel, from the trees on the hill over it: spot check 2027-01-02, Pacific 2020) */
            for (k = 0; k < 6; k++) { R3Vert *o = &v[nv++]; int q = o6[k], ia = a + (q == 1 || q == 2), ib = b + (q >= 2);   /* (corners 0 foot-left, 1 foot-right, 2 tip-right, 3 tip-left) */
            o->x = g[ia][ib][0]; o->y = g[ia][ib][1]; o->z = g[ia][ib][2];
            o->u = C->uL + (C->uR - C->uL) * ia / nw; o->v = C->vB + (C->vT - C->vB) * ib / nl; o->ox = 0; o->oy = 0; o->tex = 0; o->rgba = rgba; }
            cb[*nb - 1].count += 6; } }
    if (getenv("RR_W3LOGL")) { static int nl; if (++nl % atoi(getenv("RR_W3LOGL")) == 0) LOG("w3casters %d near, %d vertices, op %.2f len %.2f; first oya %.0f oyb %.0f y %.0f", n, nv - start, op, len, n ? g_w3cst[sel[0]].oya : 0, n ? g_w3cst[sel[0]].oyb : 0, n ? g_w3cst[sel[0]].y : 0); }
    return nv - start; }
/* the same casters for the road users (render3d.h R3Frame.cardVP; user 2027-01-02): each a card standing square to the sun on the level of the road beside it - as its shadow is laid on the road above, whose
   length and bearing the sun of this map has too - drawn into a small depth map round the riders, looked up pixel by pixel.  vertices from v[start]; returns the batches, -1 = no shadows now; sun = the way to it */
#define W3_CARDR 2600.0f
static int W3Cards(R3Frame *f, const R3Frame *wf, double p, R3Vert *v, int start, R3Batch *cb, int nbcap, float *sun)
{   float bear, len, op = WxSunShadow(&bear, &len), fw[3], sd[3], ax[3], L[3], dn[3], up[3] = { 0, 1, 0 }, view[16], proj[16], l, ts; const float Z = 20000.0f; int kc = (int)floor(p), lo = 0, hi = g_w3ncst, i, k, n = 0, nb = 0, nv = start;
    fw[0] = -wf->right[2]; fw[1] = 0; fw[2] = wf->right[0];
    if (!g_vid.oshadow || op < 0.01f || g_w3NoShadow || g_w3InTunnel || WxSunDir(fw, wf->right, dn) <= 0) return -1;
    if (len < 0.05f) len = 0.05f;
    sd[0] = -(fw[0] * cosf(bear) + wf->right[0] * sinf(bear)); sd[2] = -(fw[2] * cosf(bear) + wf->right[2] * sinf(bear)); ax[0] = sd[2]; ax[2] = -sd[0];
    l = sqrtf(len * len + 1); sun[0] = -sd[0] * len / l; sun[1] = 1 / l; sun[2] = -sd[2] * len / l;
    for (i = 0; i < 3; i++) { L[i] = wf->eye[i] + fw[i] * 2200.0f + sun[i] * Z * 0.5f; dn[i] = -sun[i]; }
    if (sun[1] > 0.995f) { up[0] = 1; up[1] = 0; }
    R3_LookTo(view, L, dn, up); ts = 2 * W3_CARDR / R3_SQMAP; view[12] = floorf(view[12] / ts) * ts; view[13] = floorf(view[13] / ts) * ts;   /* (whole texels: no crawling edges) */
    memset(proj, 0, sizeof proj); proj[0] = proj[5] = 1.0f / W3_CARDR; proj[10] = -1.0f / Z; proj[14] = proj[15] = 1.0f;
    R3_Mul(f->cardVP, view, proj); f->card = op * 1.8f > 0.5f ? 0.5f : op * 1.8f; f->cardFar = 4200;
    while (lo < hi) { int m = (lo + hi) / 2; if (g_w3cst[m].piece < kc - 3) lo = m + 1; else hi = m; }
    for (i = lo; i < g_w3ncst && g_w3cst[i].piece <= kc + 9 && n < W3_CARDS && nb < nbcap; i++) { const W3Cst *C = &g_w3cst[i]; static const int o6[6] = { 0, 1, 2, 0, 2, 3 };
        float half = (C->oxb - C->oxa) * 0.5f, mid = (C->oxa + C->oxb) * 0.5f, H = C->oyb - C->oya, a[3], bx, bz; double q = C->piece + 0.5; int gt = W3GpuTex(C->tex);
        if (gt < 0 || H <= 0) continue;
        C3_PointF(&g_w3c, W3Fr(), q, g_w3camB ? W3MidB(q) : C3_RoadMid(&g_w3c, q), 0, a); bx = C->x + wf->right[0] * mid; bz = C->z + wf->right[2] * mid;
        if (nb && cb[nb - 1].tex == gt) cb[nb - 1].count += 6; else { cb[nb].first = nv; cb[nb].count = 6; cb[nb].tex = gt; cb[nb].alpha = 0; nb++; }
        for (k = 0; k < 6; k++) { R3Vert *o = &v[nv++]; int c = o6[k], r = c == 1 || c == 2, t = c >= 2; float s = half * (r ? 1 : -1);
            o->x = bx + ax[0] * s; o->y = a[1] + (t ? H : 0); o->z = bz + ax[2] * s; o->u = r ? C->uR : C->uL; o->v = t ? C->vT : C->vB; o->ox = o->oy = 0; o->tex = 0; o->rgba = 0xffffffffu; }
        n++; }
    return nb; }
/* the buildings' shadows (course3d.h C3_Building records each one's footprint and height): the footprint swept away from the sun by height x the
   shadow's length, on the ground at its foot - the footprint, the footprint moved, and each of its four edges swept (their union; the stencil darkens
   every pixel once).  Only with a real sun, as the trees' */
#define W3_BLDGSH 256   /* (buildings at most per frame) */
#define W3_BSCOL 6      /* (a building shadow: columns across at most, cells along; its longest; the tip's share of the wall's darkness) */
#define W3_BSL 6
#define W3_BSMAX 3200.0f
#define W3_BSTIP 0.12f
#define W3_BSLONG 2.6f   /* (a building's shadow that much longer than the sun's height gives: at midday it was 215 units from a 500 high wall and lay behind the building, out of sight - user 2026-12-30 "show me the building shadows working") */
#define W3_BLDGVX (W3_BLDGSH * 6 * W3_BSCOL * W3_BSL)
static int g_w3solid = -1, g_w3solidGen = -1;
static int W3SolidTex(void)   /* plain white, opaque (made again after the race start drops the renderer's textures) */
{   if (g_w3solidGen != g_w3texGen) { unsigned px[16]; int i; for (i = 0; i < 16; i++) px[i] = 0xffffffffu; g_w3solid = R3_Texture(&g_w3r, px, 4, 4); g_w3solidGen = g_w3texGen; }
    return g_w3solid; }
/* the buildings' shadow cells of this frame, on the map (x / z of the four corners, the darkness at the wall's end and the tip's): a rider, police rider or car standing in one is
   dimmed as the ground under it is (W3BldgShade; user 2026-12-31 "the rider isnt affected by any shadow?") */
static int g_w3ShMapOn;   /* (the last frame had the sun's shadow map: W3Draw) */
typedef struct W3BsCell { float x[4], z[4], a0, a1; } W3BsCell;
static W3BsCell g_bsCell[W3_BLDGSH * W3_BSCOL * W3_BSL]; static int g_bsCellN;
static float W3BldgShade(float x, float z)   /* 0 = in the sun .. the shadow's darkness there */
{   int i, k; float best = 0;
    for (i = 0; i < g_bsCellN; i++) { const W3BsCell *c = &g_bsCell[i]; int pos = 0, neg = 0; float u0, u1, a;
        for (k = 0; k < 4; k++) { int k1 = (k + 1) & 3; float cr = (c->x[k1] - c->x[k]) * (z - c->z[k]) - (c->z[k1] - c->z[k]) * (x - c->x[k]); if (cr > 0) pos++; else if (cr < 0) neg++; }
        if (pos && neg) continue;
        u0 = (float)hypot(x - (c->x[0] + c->x[1]) * 0.5f, z - (c->z[0] + c->z[1]) * 0.5f); u1 = (float)hypot(x - (c->x[2] + c->x[3]) * 0.5f, z - (c->z[2] + c->z[3]) * 0.5f);   /* (along the cell, wall's end to tip's) */
        a = u0 + u1 > 0.01f ? c->a0 + (c->a1 - c->a0) * u0 / (u0 + u1) : c->a0; if (a > best) best = a; }
    return best; }
static int W3BldgShadows(const R3Frame *f, R3Vert *v, int start, int cap, double p, R3Batch *cb, int *nb, int nbcap)   /* vertices v[start .. cap); returns how many */
{   /* (user 2026-12-30 "apply shadows to all buildings and structures ... the shadows should subtle fade too please the further away from the source"): every recorded building, cabin and house
       (C3Bldg) - its footprint's far side swept away from the sun by height x the shadow's length (W3_BSMAX at most), in columns across the sun's way (a corner each, split to W3_BSCOL at most),
       W3_BSL cells long, every corner draped on the ground as the trees' (W3GroundY), full at the wall and fading to W3_BSTIP of it at the tip.  True 3D detail > Building shadows
       (g_vid.bldgShadow; test switch RR_BLDGSHADOW=0 / 1); only with a real sun */
    static unsigned stamp; float bear, len, op = WxSunShadow(&bear, &len), fw[3], sd[3], ax[3], a; int kc = (int)floor(p), lo = 0, hi = g_w3c.nbldg, i, k, n = 0, nv = start, gt;
    g_bsCellN = 0;
    if (op < 0.01f || g_w3NoShadow || !WxEnv("RR_BLDGSHADOW", g_vid.oshadow, 0, 1) || !g_w3c.nbldg || *nb >= nbcap || (gt = W3SolidTex()) < 0) return 0;
    { float d3[3], fw3[3]; fw3[0] = -f->right[2]; fw3[1] = 0; fw3[2] = f->right[0]; if (WxSunDir(fw3, f->right, d3) <= 0) return 0; }   /* (no sun, no shadows) */
    fw[0] = -f->right[2]; fw[2] = f->right[0];
    sd[0] = -(fw[0] * cosf(bear) + f->right[0] * sinf(bear)); sd[2] = -(fw[2] * cosf(bear) + f->right[2] * sinf(bear));   /* away from the sun (as W3CasterShadows) */
    ax[0] = sd[2]; ax[2] = -sd[0];
    a = getenv("RR_W3SHTEST") ? 1.0f : (op * 2.0f > 0.52f ? 0.52f : op * 2.0f);   /* (a little lighter than the trees': big flat areas) */
    while (lo < hi) { int m = (lo + hi) / 2; if (g_w3c.bldg[m].piece < kc - 8) lo = m + 1; else hi = m; }   /* (a few behind too: long shadows reach forward) */
    cb[*nb].first = nv; cb[*nb].count = 0; cb[*nb].tex = gt; cb[*nb].alpha = 4; stamp++;
    for (i = lo; i < g_w3c.nbldg && g_w3c.bldg[i].piece <= kc + 40 && n < W3_BLDGSH && nv + 6 * W3_BSCOL * W3_BSL <= cap; i++) {
        const C3Bldg *B = &g_w3c.bldg[i]; float cs[4], ct[4], ss[W3_BSCOL + 1], L = B->h * len * W3_BSLONG, cx = 0, cz = 0, g[W3_BSCOL + 1][W3_BSL + 1][3], pn[4]; unsigned char gk[W3_BSCOL + 1][W3_BSL + 1]; int ns = 0, c, b, pl = 0, o4[4] = { 0, 1, 2, 3 };
        if (B->h <= 0) continue; if (L > W3_BSMAX) L = W3_BSMAX;
        {   /* (the lot's ground plane: y = pn[3] - pn[0] x - pn[2] z) */ float e1[3], e2[3], nx, ny, nz; pl = 0; if (B->hasGp) { for (k = 0; k < 3; k++) { e1[k] = B->gp[1][k] - B->gp[0][k]; e2[k] = B->gp[2][k] - B->gp[0][k]; }
            nx = e1[1] * e2[2] - e1[2] * e2[1]; ny = e1[2] * e2[0] - e1[0] * e2[2]; nz = e1[0] * e2[1] - e1[1] * e2[0];
            if (fabsf(ny) > 1e-3f) { pn[0] = nx / ny; pn[2] = nz / ny; pn[3] = B->gp[0][1] + pn[0] * B->gp[0][0] + pn[2] * B->gp[0][2]; pl = fabsf(pn[0]) < 0.6f && fabsf(pn[2]) < 0.6f; } } }
        for (k = 0; k < 4; k++) { cs[k] = B->f[k][0] * ax[0] + B->f[k][2] * ax[2]; ct[k] = B->f[k][0] * sd[0] + B->f[k][2] * sd[2]; cx += B->f[k][0] * 0.25f; cz += B->f[k][2] * 0.25f; }
        if (!W3InView(cx + sd[0] * L * 0.5f, B->f[0][1], cz + sd[2] * L * 0.5f, L * 0.5f + 1500)) continue;
        for (k = 1; k < 4; k++) { int q = k; while (q > 0 && cs[o4[q]] < cs[o4[q - 1]]) { int t = o4[q]; o4[q] = o4[q - 1]; o4[q - 1] = t; q--; } }   /* (the corners across the sun's way) */
        {   float w = cs[o4[3]] - cs[o4[0]]; int per; if (w < 20) continue;
            for (k = 0; k < 3; k++) { float s0 = cs[o4[k]], s1 = cs[o4[k + 1]]; int q; if (s1 - s0 < 12) continue;
                per = (int)((s1 - s0) / w * (W3_BSCOL - 2) + 0.999f); if (per < 1) per = 1; if (ns + per > W3_BSCOL) per = W3_BSCOL - ns; if (per < 1) break;
                for (q = 0; q < per; q++) ss[ns++] = s0 + (s1 - s0) * q / per; ss[ns] = s1; } }
        if (ns < 1) continue;
        for (c = 0; c <= ns; c++) { float sv = ss[c], tout = -1e30f; int e;   /* (the footprint's far side at this column) */
            for (e = 0; e < 4; e++) { int e1 = (e + 1) & 3; float sa = cs[e], sb = cs[e1], t; if ((sv < sa - 0.5f && sv < sb - 0.5f) || (sv > sa + 0.5f && sv > sb + 0.5f)) continue;
                t = fabsf(sb - sa) < 0.01f ? (ct[e] > ct[e1] ? ct[e] : ct[e1]) : ct[e] + (ct[e1] - ct[e]) * ((sv - sa) / (sb - sa)); if (t > tout) tout = t; }
            if (tout < -1e29f) tout = ct[o4[0]];
            for (b = 0; b <= W3_BSL; b++) { float *q = g[c][b], t = tout - 20 + (L + 20) * b / W3_BSL, gy;
                q[0] = ax[0] * sv + sd[0] * t; q[2] = ax[2] * sv + sd[2] * t;
                {   float fy = B->f[0][1] - 0.22f * (L + 20) * b / W3_BSL;   /* (a building stands on its own levelled yard, above the hillside the ground rows know: at the wall the yard's height, falling away from it - the shadow lay buried under the yard) */
                    {   /* (a street's building - no lot plane: on the ground the rows know and nowhere else.  At its own foot's height it rose over a sloping pavement and cut up the next wall in wedges - user 2026-12-31 "spikey shadows?") */
                        int kn = W3GroundY(q[0], q[2], B->piece, stamp, &gy); gk[c][b] = pl || kn;
                        q[1] = (pl ? (kn ? (gy > fy ? gy : fy) : pn[3] - (pn[0] * q[0] + pn[2] * q[2])) : kn ? gy : fy) + 6.0f; }
                    if (0) q[1] = 0   /* (no ground known there - beyond the ground rows, the lodges of Sierra: the yard's own level, the shadow dived under it) */; } } }
        for (c = 0; c < ns; c++) for (b = 0; b < W3_BSL; b++) { static const int o6[6] = { 0, 1, 2, 0, 2, 3 };
            {   float y0 = g[c][b][1], y1 = g[c + 1][b][1], y2 = g[c + 1][b + 1][1], y3 = g[c][b + 1][1], lo2 = y0, hi2 = y0;   /* (none down a cliff face: as the trees') */
                if (y1 < lo2) lo2 = y1; if (y1 > hi2) hi2 = y1; if (y2 < lo2) lo2 = y2; if (y2 > hi2) hi2 = y2; if (y3 < lo2) lo2 = y3; if (y3 > hi2) hi2 = y3;
                if (hi2 - lo2 > 0.8f * L / W3_BSL + 20 || !gk[c][b] || !gk[c + 1][b] || !gk[c + 1][b + 1] || !gk[c][b + 1]) continue; }
            if (g_bsCellN < (int)(sizeof g_bsCell / sizeof g_bsCell[0])) { W3BsCell *C = &g_bsCell[g_bsCellN++]; const float *q0 = g[c][b], *q1 = g[c + 1][b], *q2 = g[c + 1][b + 1], *q3 = g[c][b + 1];
                C->x[0] = q0[0]; C->z[0] = q0[2]; C->x[1] = q1[0]; C->z[1] = q1[2]; C->x[2] = q2[0]; C->z[2] = q2[2]; C->x[3] = q3[0]; C->z[3] = q3[2];
                C->a0 = a * (1 - (1 - W3_BSTIP) * (float)b / W3_BSL); C->a1 = a * (1 - (1 - W3_BSTIP) * (float)(b + 1) / W3_BSL); }
            for (k = 0; k < 6; k++) { R3Vert *o = &v[nv++]; int q = o6[k], ic = c + (q == 1 || q == 2), ib = b + (q >= 2); float u = (float)ib / W3_BSL;
                o->x = g[ic][ib][0]; o->y = g[ic][ib][1]; o->z = g[ic][ib][2]; o->u = 0.5f; o->v = 0.5f; o->ox = 0; o->oy = 0; o->tex = 0;
                o->rgba = W3Rgba(a * (1 - (1 - W3_BSTIP) * u), 0, 0, 251.5f / 255.0f); } }
        if (!n && getenv("RR_W3LOGL")) { static int dl; if (dl++ % 40 == 0) LOG("w3bldgsh first: piece %d f0 %.0f %.0f %.0f f1 %.0f %.0f %.0f f2 %.0f %.0f %.0f f3 %.0f %.0f %.0f L %.0f ns %d g00 %.0f %.0f %.0f gNL %.0f %.0f %.0f sd %.2f %.2f", B->piece, B->f[0][0], B->f[0][1], B->f[0][2], B->f[1][0], B->f[1][1], B->f[1][2], B->f[2][0], B->f[2][1], B->f[2][2], B->f[3][0], B->f[3][1], B->f[3][2], L, ns, g[0][0][0], g[0][0][1], g[0][0][2], g[ns][W3_BSL][0], g[ns][W3_BSL][1], g[ns][W3_BSL][2], sd[0], sd[2]); }
        n++; }
    if (getenv("RR_W3LOGL")) { static int nl2; if (++nl2 % atoi(getenv("RR_W3LOGL")) == 0) LOG("w3bldgsh %d near (piece %d .. %d), %d vertices, op %.2f len %.2f; v0 %.0f %.0f %.0f v5 %.0f %.0f %.0f rgba %08x foot %.0f %.0f %.0f h %.0f eye %.0f %.0f %.0f", n, kc - 8, kc + 40, nv - start, op, len, v[start].x, v[start].y, v[start].z, v[start+5].x, v[start+5].y, v[start+5].z, v[start].rgba, g_w3c.bldg[lo].f[0][0], g_w3c.bldg[lo].f[0][1], g_w3c.bldg[lo].f[0][2], g_w3c.bldg[lo].h, f->eye[0], f->eye[1], f->eye[2]); }
    if (nv == start) return 0;
    if (g_w3ShMapOn && !getenv("RR_BSFLAT")) return 0;   /* (the sun's shadow map draws them now - W3SunShadowMap: these flat ones only tell where a rider is in the shade, W3BldgShade; test switch RR_BSFLAT=1: drawn too) */
    cb[*nb].count = nv - start; (*nb)++;
    return nv - start; }
/* the buildings' shadows, reworked (user, 2026-11-14: "the shadows from the buildings are dreadful. the shadows should apply to the road and footpath"):
   a real shadow map.  The walls' depth is drawn from the sun (orthographic, R3_SHMAP square over a 2 W3_SHR wide box centred W3_SHAHEAD ahead of the
   eye, its texel grid fixed in the world so the edges do not crawl as the camera moves) and every lit surface that faces the sun - road, footpath,
   kerbs, the other buildings, the ground - is darkened where a wall stands between it and the sun (render3d.h).  The Esc row BUILDING SHADOWS /
   test switch RR_BLDGSHADOW=0 / 1 as before; only with a real sun */
#define W3_SHR (g_r3ShFade ? 7000.0f : 5200.0f)   /* (wider and further ahead, so the shadows fade in by distance - render3d.h - inside the map, not at its edge; RR_OLDSHPOP=1 as before) */
#define W3_SHLONG 2.6f
#define W3_SHAHEAD (g_r3ShFade ? 4800.0f : 3000.0f)
static void W3SunShadowMap(R3Frame *f, const float *eye, const float *fwd)
{   float bear, len, op = WxSunShadow(&bear, &len), d[3], c[3], L[3], dn[3], up[3] = { 0, 1, 0 }, view[16], proj[16], l, ts, cx, cy; const float Z = 40000.0f;
    { static int old = -1; if (old < 0) { old = getenv("RR_OLDSHPOP") != NULL; g_r3ShFade = !old; } }
    f->shadow = 0;
    if (getenv("RR_W3LOGSH")) { static int m; if (m++ % 300 == 0) LOG("w3sunshadow in: op %.2f sun.w %.2f noshadow %d option %d", op, f->sun[3], g_w3NoShadow, WxEnv("RR_BLDGSHADOW", g_vid.bldgShadow, 0, 1)); }
    if (op < 0.01f || f->sun[3] <= 0 || g_w3NoShadow || !WxEnv("RR_BLDGSHADOW", g_vid.oshadow, 0, 1)) return;
    d[0] = f->sun[0]; d[1] = f->sun[1]; d[2] = f->sun[2]; l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (l < 1e-4f || d[1] <= 0.03f * l) return;
    d[0] /= l; d[1] /= l; d[2] /= l;
    {   float k = getenv("RR_SHLONG") ? (float)atof(getenv("RR_SHLONG")) : W3_SHLONG; d[0] *= k; d[2] *= k; l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); d[0] /= l; d[1] /= l; d[2] /= l; }   /* (the shadows that much longer than the sun's height
                                 gives, as the flat ones were - W3_BSLONG: at midday they lay behind their buildings, out of sight) */
    { float fl = sqrtf(fwd[0] * fwd[0] + fwd[2] * fwd[2]); if (fl < 1e-4f) fl = 1; c[0] = eye[0] + fwd[0] / fl * W3_SHAHEAD; c[1] = eye[1]; c[2] = eye[2] + fwd[2] / fl * W3_SHAHEAD; }
    g_r3ShCNow[0] = c[0]; g_r3ShCNow[1] = c[1]; g_r3ShCNow[2] = c[2];
    L[0] = c[0] + d[0] * Z * 0.5f; L[1] = c[1] + d[1] * Z * 0.5f; L[2] = c[2] + d[2] * Z * 0.5f; dn[0] = -d[0]; dn[1] = -d[1]; dn[2] = -d[2];
    if (d[1] > 0.995f) { up[0] = 1; up[1] = 0; }
    R3_LookTo(view, L, dn, up);
    ts = 2 * W3_SHR / R3_SHMAP;   /* (the texel grid fixed in the world: the box's centre snapped to whole texels in the sun's view) */
    cx = view[12]; cy = view[13]; view[12] = floorf(cx / ts) * ts; view[13] = floorf(cy / ts) * ts;
    memset(proj, 0, sizeof proj); proj[0] = 1.0f / W3_SHR; proj[5] = 1.0f / W3_SHR; proj[10] = -1.0f / Z; proj[14] = 1.0f; proj[15] = 1.0f;   /* (reversed depth: 1 at the sun's end) */
    R3_Mul(f->shadowVP, view, proj);
    f->shadow = op * 1.6f > 0.55f ? 0.55f : op * 1.6f;
    if (getenv("RR_W3LOGSH")) { static int n; if (n++ % 300 == 0) LOG("w3sunshadow op %.2f sun %.2f %.2f %.2f strength %.2f map %d", op, d[0], d[1], d[2], f->shadow, g_w3r.shSrv != NULL); } }   /* (test switch RR_W3LOGSH=1) */
/* ---- snow tracks (weather Snow): a map of the ground round the camera, TK_N x TK_N cells of TK_CELL units in world x / z, wrapping (render3d.h samples
   it at world x / z / (TK_N TK_CELL)).  Every rider / police rider / car marks the path of its wheels into it each frame and the shader clears the snow
   there.  The window follows the camera (centred ahead of it); cells scrolling in are cleared.  Drawing only - nothing the game reads ---- */
#define TK_N 2048
#define TK_CELL 4.0f   /* (a bike tyre ~ 3 cells across, soft - TkStamp; the map 8192 units square round the view) */
static unsigned char g_tk[TK_N * TK_N]; static int g_tkOx, g_tkOz, g_tkInit;
/* which parts of a tracks map changed, in 32 x 32 tiles (2026-12-25, profile: the map scrolls with the camera every frame, and all 4 MB of it went to the GPU each time - half of what snow cost):
   used = something is marked in the tile (an empty one need not be cleared), dirty = to be uploaded */
#define TT 32
typedef struct TkTiles { unsigned char used[TT][TT], dirty[TT][TT]; int any; } TkTiles;
static TkTiles g_tkT, g_tbT;
static void TtAll(TkTiles *t) { memset(t->used, 1, sizeof t->used); memset(t->dirty, 1, sizeof t->dirty); t->any = 1; }
static void TtCol(TkTiles *t, unsigned char *m, int n, int i) { int b, r, s = n / TT; for (b = 0; b < TT; b++) if (t->used[b][i / s]) { for (r = b * s; r < (b + 1) * s; r++) m[r * n + i] = 0; t->dirty[b][i / s] = 1; t->any = 1; } }
static void TtRow(TkTiles *t, unsigned char *m, int n, int j) { int b, s = n / TT; for (b = 0; b < TT; b++) if (t->used[j / s][b]) { memset(m + (size_t)j * n + b * s, 0, s); t->dirty[j / s][b] = 1; t->any = 1; } }
static void TtMark(TkTiles *t, int n, int i, int j) { int s = n / TT; t->used[j / s][i / s] = t->dirty[j / s][i / s] = 1; t->any = 1; }
static void TtUpload(TkTiles *t, const unsigned char *m, int n, ID3D11Texture2D *tex)
{   int a, b, e, s = n / TT, r, k; if (!t->any || !tex) return; t->any = 0;
    for (a = 0; a < TT; a++) for (b = 0; b < TT; b = e) { D3D11_BOX bx; e = b + 1; if (!t->dirty[a][b]) continue;
        while (e < TT && t->dirty[a][e]) e++;
        bx.left = b * s; bx.right = e * s; bx.top = a * s; bx.bottom = (a + 1) * s; bx.front = 0; bx.back = 1;
        ID3D11DeviceContext_UpdateSubresource(g_w3r.imm, (ID3D11Resource *)tex, 0, &bx, m + (size_t)a * s * n + b * s, n, 0);
        for (k = b; k < e; k++) { static const unsigned char zero[128]; t->dirty[a][k] = t->used[a][k] = 0; for (r = a * s; r < (a + 1) * s; r++) if (memcmp(m + (size_t)r * n + k * s, zero, s)) { t->used[a][k] = 1; break; } } } }
static ID3D11Texture2D *g_tkTex; static ID3D11ShaderResourceView *g_tkSrv;
typedef struct TkPrev { unsigned id; int wheel; float x, z; double t; } TkPrev;
static TkPrev g_tkp[128];
static int TkIdx(int c) { return ((c % TK_N) + TK_N) % TK_N; }
static void TkFollow(float x, float z)
{   int nx = (int)floor(x / TK_CELL) - TK_N / 2, nz = (int)floor(z / TK_CELL) - TK_N / 2, c;
    if (!g_tkInit || abs(nx - g_tkOx) >= TK_N || abs(nz - g_tkOz) >= TK_N) { memset(g_tk, 0, sizeof g_tk); memset(g_tkp, 0, sizeof g_tkp); g_tkOx = nx; g_tkOz = nz; g_tkInit = 1; TtAll(&g_tkT); return; }
    if (nx == g_tkOx && nz == g_tkOz) return;
    for (c = g_tkOx + TK_N; c < nx + TK_N; c++) TtCol(&g_tkT, g_tk, TK_N, TkIdx(c));   /* columns / rows that scroll in */
    for (c = nx; c < g_tkOx; c++) TtCol(&g_tkT, g_tk, TK_N, TkIdx(c));
    for (c = g_tkOz + TK_N; c < nz + TK_N; c++) TtRow(&g_tkT, g_tk, TK_N, TkIdx(c));
    for (c = nz; c < g_tkOz; c++) TtRow(&g_tkT, g_tk, TK_N, TkIdx(c));
    g_tkOx = nx; g_tkOz = nz; }
static void TkStamp(float x, float z, int wide)   /* a round soft brush where the tyre is - not a block of whole cells: the track's edge smooth along it (user, 2026-12-03 "the tyre marks
                                                       should be more granular, they look like they are stepped in segments") - a bike ~13 units across, a car's wheel ~21 */
{   float fx = x / TK_CELL - 0.5f, fz = z / TK_CELL - 0.5f, R = wide ? 3.9f : 3.2f; int cx = (int)floor(fx), cz = (int)floor(fz), i, j, rr = wide ? 4 : 4;   /* (texel X's middle: (X + 0.5) cells) */
    /* (the map holds how far a cell is from the tyre's way, falling evenly - 1 on it, 0 at 3.2 cells; the shader cuts it at the tyre's width (render3d.h Tk): an even slope reads back exactly between
       the cells, so an edge at any angle is a straight line - the old rounded brush went in and out cell by cell, user 2026-12-26 "sometimes they squiggle") */
    for (j = 1 - rr; j <= rr; j++) for (i = 1 - rr; i <= rr; i++) { int X = cx + i, Z = cz + j, v; float dx = X - fx, dz = Z - fz, d = (dx * dx + dz * dz) / (R * R); unsigned char *p;
        if (d >= 1 || X < g_tkOx || X >= g_tkOx + TK_N || Z < g_tkOz || Z >= g_tkOz + TK_N) continue;
        v = (int)(255 * (1 - sqrtf(d)) * (wide ? 3.9f / 3.2f : 1) + 0.5f); if (v > 255) v = 255;
        p = &g_tk[TkIdx(Z) * TK_N + TkIdx(X)]; if (*p < v) { *p = (unsigned char)v; TtMark(&g_tkT, TK_N, TkIdx(X), TkIdx(Z)); } } }
/* the same way, wide and soft, on a coarser map (TB_N x TB_N cells of TB_CELL, the same square of ground): how flat the snow banks are ridden (render3d.h Fl - their
   vertices stand ~40 apart, a tyre's own track would slip between them) */
#define TB_N 512
#define TB_CELL 16.0f
static unsigned char g_tb[TB_N * TB_N]; static int g_tbOx, g_tbOz, g_tbInit; static ID3D11Texture2D *g_tbTex; static ID3D11ShaderResourceView *g_tbSrv;
static int TbIdx(int c) { return ((c % TB_N) + TB_N) % TB_N; }
static void TbFollow(float x, float z)
{   int nx = (int)floor(x / TB_CELL) - TB_N / 2, nz = (int)floor(z / TB_CELL) - TB_N / 2, c;
    if (!g_tbInit || abs(nx - g_tbOx) >= TB_N || abs(nz - g_tbOz) >= TB_N) { memset(g_tb, 0, sizeof g_tb); g_tbInit = 1; TtAll(&g_tbT); g_tbOx = nx; g_tbOz = nz; return; }
    if (nx == g_tbOx && nz == g_tbOz) return;
    for (c = g_tbOx + TB_N; c < nx + TB_N; c++) TtCol(&g_tbT, g_tb, TB_N, TbIdx(c));
    for (c = nx; c < g_tbOx; c++) TtCol(&g_tbT, g_tb, TB_N, TbIdx(c));
    for (c = g_tbOz + TB_N; c < nz + TB_N; c++) TtRow(&g_tbT, g_tb, TB_N, TbIdx(c));
    for (c = nz; c < g_tbOz; c++) TtRow(&g_tbT, g_tb, TB_N, TbIdx(c));
    g_tbOx = nx; g_tbOz = nz; }
static void TbStamp(float x, float z)
{   float fx = x / TB_CELL - 0.5f, fz = z / TB_CELL - 0.5f; int cx = (int)floor(fx), cz = (int)floor(fz), i, j;
    for (j = -4; j <= 5; j++) for (i = -4; i <= 5; i++) { int X = cx + i, Z = cz + j, v; float dx = X - fx, dz = Z - fz, d = sqrtf(dx * dx + dz * dz) * TB_CELL; unsigned char *p;
        if (d >= 66 || X < g_tbOx || X >= g_tbOx + TB_N || Z < g_tbOz || Z >= g_tbOz + TB_N) continue;
        d = d <= 26 ? 1 : (66 - d) / 40; v = (int)(255 * d * d * (3 - 2 * d) + 0.5f);   /* (flat 26 either side of the wheel, eased out to 66) */
        p = &g_tb[TbIdx(Z) * TB_N + TbIdx(X)]; if (*p < v) { *p = (unsigned char)v; TtMark(&g_tbT, TB_N, TbIdx(X), TbIdx(Z)); } } }
static void TkWheel(unsigned id, int wheel, const float *pt, double now, int wide)
{   TkPrev *e = NULL; int i, old = 0;
    for (i = 0; i < 128; i++) { if (g_tkp[i].id == id && g_tkp[i].wheel == wheel) { e = &g_tkp[i]; break; } if (g_tkp[i].t < g_tkp[old].t) old = i; }
    if (e) { float dx = pt[0] - e->x, dz = pt[2] - e->z, l = sqrtf(dx * dx + dz * dz); int n, k;
        if (l < 1500) { n = (int)(l / 14) + 1; for (k = 1; k <= n; k++) TbStamp(e->x + dx * k / n, e->z + dz * k / n); }
        if (l < 1500) { n = (int)(l / (TK_CELL * 0.35f)) + 1; for (k = 1; k <= n; k++) TkStamp(e->x + dx * k / n, e->z + dz * k / n, wide); }   /* the path since the last frame */
        else TkStamp(pt[0], pt[2], wide); }
    else { e = &g_tkp[old]; e->id = id; e->wheel = wheel; TkStamp(pt[0], pt[2], wide); }
    e->x = pt[0]; e->z = pt[2]; e->t = now; }
static double W3EdgeOf(const RoadSection *a, int r); static int g_tkHow, g_tkW, g_tkH; static float g_tkOld;   /* (RR_TKLOG: how the tyre was found - 1 itself, 2 the lamp, 0 neither; where the picture's middle is) */
static void TkUpdate(const R3Frame *wf, double vp, const float *eye, const float *fwd)
{   static int gen = -1; int i, j, k; double now = WxSeconds();
    if (gen != g_w3texGen) { gen = g_w3texGen; g_tkInit = g_tbInit = 0; }   /* (a new race) */
    TkFollow(eye[0] + fwd[0] * 3500, eye[2] + fwd[2] * 3500); TbFollow(eye[0] + fwd[0] * 3500, eye[2] + fwd[2] * 3500);
    {   static int bt = -1; double q; if (bt < 0) bt = getenv("RR_BANKTEST") != NULL;   /* (test switch RR_BANKTEST=1: two riders' ways along the right bank ahead, as if ridden) */
        if (bt && g_w3c.piece) for (k = 0; k < 2; k++) for (q = floor(vp); q < vp + 14 && q + 2 < g_w3c.n; q += 0.004) { int pk = (int)q; float P[3];
            C3_Point(&g_w3c, q, W3EdgeOf(&g_w3c.piece[pk].halfA, 1) + (k ? 34 : -14) + 22 * sin(q * (k ? 0.55 : 0.8) + k), 0, P); TbStamp(P[0], P[2]); TkStamp(P[0], P[2], 0); } }
    for (i = 0; i < g_w3ns; i++) {
        const W3Spr *s = &g_w3s[i]; double cx, ry, sc, x0 = 1e9, x1 = -1e9; int car = s->kind == RRO_CAR;
        if (s->kind != RRO_RIDER && s->kind != RRO_PLAYER && s->kind != RRO_CAR && s->kind != RRO_COP) continue;
        for (j = 0; j < i; j++) if (g_w3s[j].id == s->id && g_w3s[j].kind == s->kind) break;
        if (j < i || !W3OrigAt(s->objDepth, &cx, &ry, &sc)) continue;
        for (j = i; j < g_w3ns; j++) if (g_w3s[j].id == s->id && g_w3s[j].kind == s->kind && g_w3s[j].tx) for (k = 0; k < 4; k++) { if (g_w3s[j].x[k] < x0) x0 = g_w3s[j].x[k]; if (g_w3s[j].x[k] > x1) x1 = g_w3s[j].x[k]; }
        if (x1 <= x0) continue;
        if (!car && wf && g_w3Pcap >= g_w3ns) {   /* a bike: its track under the tyre as drawn - the bottom middle of its picture (as W3Splash's spray), not the game's lateral place,
                                                     which sat off to one side of the tyre (user, 2026-12-01 "the snow trail can you align it exactly to the tyre please") */
            float fx = 0, fy = -1e9f, pt[3];
            for (j = i; j < g_w3ns; j++) if (g_w3s[j].id == s->id && g_w3s[j].kind == s->kind && !W3IsGameShadow(&g_w3s[j])) for (k = 0; k < 4; k++) if (g_w3P[8 * j + 4 + k] > fy) { fy = g_w3P[8 * j + 4 + k]; fx = (g_w3P[8 * j] + g_w3P[8 * j + 1] + g_w3P[8 * j + 2] + g_w3P[8 * j + 3]) / 4; }
            {   /* across: the back tyre itself, not the picture's middle - that went from side to side with every lean, arm and leg, and the track squiggled (user 2026-12-26 "align them exactly to where
                   the tyre is on the sprite"): a riding picture's own tyre (whu), else the tail lamp, straight above the wheel (W3Place keeps the bike by it), else as far off the middle as last */
                static struct { unsigned id; float off; } was[32]; int sl = s->id % 32, got = 0; float hx, hy, ox = fx, wd = 1;
                for (j = 0; j < 32; j++) if (was[j].id == s->id) { sl = j; break; }
                for (j = i; j < g_w3ns; j++) if (g_w3s[j].id == s->id && g_w3s[j].kind == s->kind && g_w3s[j].whu >= 0) {
                    if (W3TexToScreen(g_w3s[j].u, g_w3s[j].v, g_w3P + 8 * j, g_w3P + 8 * j + 4, g_w3s[j].whu, g_w3s[j].whv, &hx, &hy)) { fx = hx; fy = hy; got = 1; } break; }
                for (j = i; j < g_w3ns && !got; j++) { const W3Spr *t = &g_w3s[j]; const W3Red *rd; float ux = 0; int e;
                    if (t->id != s->id || t->kind != s->kind || W3IsGameShadow(t) || !t->tx || t->tx->rspr < 0 || !(rd = W3RedSpots(t->tx)) || !rd->n) continue;
                    for (e = 0; e < rd->n && e < 2; e++) ux += rd->u[e];
                    if (W3TexToScreen(t->u, t->v, g_w3P + 8 * j, g_w3P + 8 * j + 4, ux / e, rd->v[0], &hx, &hy)) { fx = hx; got = 2; } break; }
                wd = (float)(300.0 / (s->dObj > 30 ? s->dObj : 30));
                if (got) { was[sl].id = s->id; was[sl].off = (fx - ox) / wd; } else if (was[sl].id == s->id) fx = ox + was[sl].off * wd;
                g_tkHow = got; g_tkOld = ox; }
            if (fy > -1e8f) { double d = s->dObj > 30 ? s->dObj : 30, F = W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1), dy = g_w3cam.horizonY - fy; float g[3];
                /* (where the line of sight through the tyre's foot meets the road there - at the bike's middle distance it ran on under the ground, the track started a way off the
                   tyre and the bike looked to float over it: user, 2026-12-03 "with the snow trails can you make them closer to the bike tyre, it looks like the bike is floating on top of it") */
                C3_PointF(&g_w3c, W3SprFr(s->oflags), vp + s->objDepth - 1.0, s->lat, 0, g);
                if (dy < -0.5) { double dg = (g[1] - wf->eye[1]) * F / dy; if (dg > d * 0.5 && dg < d * 2) d = dg; }
                W3Unproj(wf, fx, fy, d, pt);
                /* that point on the ground, by the camera the road is drawn with: where the picture's tyre stands on it (twice: the road's height at that very place) */
                if (g_tkW > 0 && g_tkH > 0) { const float *m = wf->vp; float X = fx / g_tkW * 2 - 1, Y = 1 - fy / g_tkH * 2, Gy = g[1]; int it;
                    for (it = 0; it < 2; it++) { double a = m[0] - X * m[3], b = m[8] - X * m[11], c = X * (Gy * m[7] + m[15]) - Gy * m[4] - m[12], a2 = m[1] - Y * m[3], b2 = m[9] - Y * m[11], c2 = Y * (Gy * m[7] + m[15]) - Gy * m[5] - m[13],
                            D = a * b2 - a2 * b, px, pz, al; float g2[3];
                        if (fabs(D) < 1e-9) break; px = (c * b2 - c2 * b) / D; pz = (a * c2 - a2 * c) / D;
                        if (fabs(px - pt[0]) + fabs(pz - pt[2]) > 400) break;
                        if (it) { pt[0] = (float)px; pt[1] = Gy; pt[2] = (float)pz; break; }
                        al = (px - g[0]) * -wf->right[2] + (pz - g[2]) * wf->right[0];   /* (how far on from the bike's middle) */
                        C3_PointF(&g_w3c, W3SprFr(s->oflags), vp + s->objDepth - 1.0 + al / g_w3c.L, s->lat, 0, g2); Gy = g2[1]; } }
                {   static int lg = -1, n; if (lg < 0) lg = getenv("RR_TKLOG") != NULL;   /* (test switch RR_TKLOG=1: the player's track against its road place, every 60 frames) */
                    if (lg && s->kind == RRO_PLAYER) LOG("tktyre %d how %d mid %.1f tyre %.1f,%.1f d %.0f at %.1f,%.1f", n, g_tkHow, g_tkOld, fx, fy, d, pt[0], pt[2]);
                    if (lg && s->kind == RRO_PLAYER && !(n++ % 60)) LOG("tracks: player foot px %.0f,%.0f dObj %.0f -> d %.0f; stamp %.0f,%.0f,%.0f, road at the bike %.0f,%.0f,%.0f", fx, fy, s->dObj, d, pt[0], pt[1], pt[2], g[0], g[1], g[2]); }
                TkWheel(s->id, 0, pt, now, 0); continue; } }
        {   double U = s->lat, q = vp + s->objDepth - 1.0, half = car ? (x1 - x0) / sc * 0.3 : 0; float pt[3];   /* (the game's own lateral place) a bike: one track; a car: two */
            for (k = 0; k < (car ? 2 : 1); k++) { C3_PointF(&g_w3c, W3SprFr(s->oflags), q, U + (k ? half : -half), 0, pt); TkWheel(s->id, k, pt, now, car); } } }
    if (!g_tbTex && g_w3r.dev) { D3D11_TEXTURE2D_DESC td; memset(&td, 0, sizeof td);
        td.Width = td.Height = TB_N; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8_UNORM; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (SUCCEEDED(ID3D11Device_CreateTexture2D(g_w3r.dev, &td, NULL, &g_tbTex))) ID3D11Device_CreateShaderResourceView(g_w3r.dev, (ID3D11Resource *)g_tbTex, NULL, &g_tbSrv);
        TtAll(&g_tbT); }
    TtUpload(&g_tbT, g_tb, TB_N, g_tbTex);
    if (!g_tkTex && g_w3r.dev) { D3D11_TEXTURE2D_DESC td; memset(&td, 0, sizeof td);
        td.Width = td.Height = TK_N; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8_UNORM; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (SUCCEEDED(ID3D11Device_CreateTexture2D(g_w3r.dev, &td, NULL, &g_tkTex))) ID3D11Device_CreateShaderResourceView(g_w3r.dev, (ID3D11Resource *)g_tkTex, NULL, &g_tkSrv);
        TtAll(&g_tkT); }
    TtUpload(&g_tkT, g_tk, TK_N, g_tkTex); }

/* ---- blood: when a rider is hit (race\rider.c rr_RiderApplyHit -> RR_HitFx with the hit rider's object) a burst of droplets flies from him in the
   3D world (gravity, fading), drawn over the world (W3Blood, GpuCompose).  Drawing only ---- */
#define BL_N 6000   /* (was 1500, 4000: the finish flares, the waterfalls' thick mist share it) */
static SDL_Texture *g_wxGlow; static void WxGlowMake(void);   /* weather.inc: the soft round spot */
typedef struct W3Drop { float p[3], v[3], life, max, size; int water; float col[3]; } W3Drop;   /* (water: 1 a puddle splash, 2 a clod of dirt, 3 bits of grass - W3Splash; 0 blood; col: dirt / grass colour) */
static W3Drop g_bl[BL_N]; static int g_blN; static volatile unsigned g_blHit[8], g_blBy[8]; static volatile LONG g_blHitN;   /* (g_blBy: who struck - 0 = knocked off the bike) */
static float g_w3eye[3], g_w3fw[3], g_w3rt[3];   /* this frame's camera (W3Draw), for W3Blood */
static volatile LONG g_pfN; static int g_spkN;   /* (the parry sparks' requests, the sparks on the screen: below) */
static void W3BloodClear(void) { g_blN = 0; g_blHitN = 0; g_pfN = 0; g_spkN = 0; }
__declspec(dllexport) void __stdcall RR_HitFx(unsigned obj) { LONG i = InterlockedIncrement(&g_blHitN) - 1; if (i < 8) { g_blHit[i] = obj; g_blBy[i] = 0; } }
/* a blow that lands (race\ai.c rr_AiAttackResolve -> arsenal.c rr_ArsenalBlood): rider record obj struck by rider record by - blood out of the far side (W3BloodSpawn) */
__declspec(dllexport) void __stdcall RR_HitBlow(unsigned obj, unsigned by) { LONG i = InterlockedIncrement(&g_blHitN) - 1; if (i < 8) { g_blHit[i] = obj; g_blBy[i] = by ? by : 1; } }
/* blood on the camera: a hit close in front of it throws splats onto the screen round the rider (frame pixels), each running down a little, gone in
   about a second (W3Blood draws them) */
typedef struct W3Splat { float x, y, r, life, max, drip; } W3Splat;
static W3Splat g_bs[24]; static int g_bsN;
static void W3ScreenSplats(int i, unsigned *s)
{   float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, cx, cy; int j, k, n; double d = g_w3s[i].dObj;
    if (g_w3Pcap < g_w3ns || d > 1800) return;
    for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == g_w3s[i].id) for (k = 0; k < 4; k++) {
        float X = g_w3P[8 * j + k], Y = g_w3P[8 * j + 4 + k]; if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; }
    if (x1 <= x0) return;
    cx = (x0 + x1) * 0.5f; cy = y0 + (y1 - y0) * 0.4f;
    n = 3 + (int)((1800 - d) / 300);   /* (the nearer, the more) */
    for (k = 0; k < n; k++) { W3Splat *b = g_bsN < 24 ? &g_bs[g_bsN++] : &g_bs[(int)(GfRnd(s) * 23.99f)]; float sp = (float)(g_gpuClip[2] - g_gpuClip[0]) * 0.22f;
        b->x = cx + (GfRnd(s) * 2 - 1) * sp; b->y = cy + (GfRnd(s) * 2 - 1) * sp * 0.6f;
        b->r = (float)(g_gpuClip[2] - g_gpuClip[0]) * (0.012f + 0.035f * GfRnd(s)) * (float)(1.6 - d / 1800); b->max = b->life = 0.6f + 0.5f * GfRnd(s); b->drip = 0; } }
static void W3ScreenBlood(float dt)
{   SDL_Vertex v[24 * 8]; int ix[24 * 12], n = 0, i, q; float dk = 1 - 0.5f * WxDark();
    if (!g_wxGlow) WxGlowMake();
    for (i = 0; i < g_bsN; i++) { W3Splat *b = &g_bs[i]; float a, rr[2], hh[2];
        b->life -= dt; if (b->life <= 0) { g_bs[i--] = g_bs[--g_bsN]; continue; }
        b->drip += dt * b->r * 1.4f;
        a = b->life / b->max; a = a > 0.6f ? 0.9f : 0.9f * a / 0.6f;   /* (held, then fades quickly) */
        rr[0] = b->r; hh[0] = b->r; rr[1] = b->r * 0.3f; hh[1] = b->r * 0.4f + b->drip;   /* the splat, its run */
        for (q = 0; q < 2; q++) { int c; float yc = q ? b->y + hh[1] * 0.5f : b->y;
            for (c = 0; c < 4; c++) { SDL_Vertex *o = &v[n * 4 + c]; o->position.x = b->x + ((c & 1) ? rr[q] : -rr[q]); o->position.y = yc + ((c & 2) ? hh[q] : -hh[q]) * (q ? 0.5f : 1.0f);
                o->color.r = 0.42f * dk; o->color.g = 0.0f; o->color.b = 0.01f; o->color.a = a * (q ? 0.8f : 1.0f); o->tex_coord.x = (c & 1) ? 1.0f : 0.0f; o->tex_coord.y = (c & 2) ? 1.0f : 0.0f; }
            ix[n * 6] = n * 4; ix[n * 6 + 1] = n * 4 + 1; ix[n * 6 + 2] = n * 4 + 2; ix[n * 6 + 3] = n * 4 + 1; ix[n * 6 + 4] = n * 4 + 3; ix[n * 6 + 5] = n * 4 + 2; n++; } }
    if (n && g_wxGlow) { SDL_Rect vr; vr.x = g_gpuClip[0]; vr.y = g_gpuClip[1]; vr.w = g_gpuClip[2] - g_gpuClip[0]; vr.h = g_gpuClip[3] - g_gpuClip[1] + 1; SDL_SetRenderClipRect(g_ren, &vr);
        SDL_SetTextureBlendMode(g_wxGlow, SDL_BLENDMODE_BLEND); SDL_SetTextureColorModFloat(g_wxGlow, 1, 1, 1); SDL_SetTextureAlphaModFloat(g_wxGlow, 1);
        SDL_RenderGeometry(g_ren, g_wxGlow, v, n * 4, ix, n * 6); SDL_SetRenderClipRect(g_ren, NULL); } }
/* (user, 2026-12-04 "when a biker gets hit they should spray blood out from the impact from the opposite side they got hit and the blood should also go with the
   wind abit opposite of the bike direction"): a blow that lands (g_blBy: the striker) - the blood starts where he was struck (his side towards the striker,
   high on the body, as his picture is drawn: the screen point taken back into the world at his distance, W3Unproj - the game places the riders' pictures by
   its own projection, near the camera a point beside his road place was off him) and bursts out of his FAR side, fanning; knocked off the bike (no striker):
   the old spray back from him.  Every drop is then carried back by the wind of the ride (col: its push, W3Blood) */
static int W3SprBox(unsigned id, float *x0, float *y0, float *x1, float *y1);   /* below */
static void W3BloodSpawn(double vp, const R3Frame *wf)
{   static unsigned s = 4711; int h, n = g_blHitN > 8 ? 8 : (int)g_blHitN, i, k;
    for (h = 0; h < n; h++) for (i = 0; i < g_w3ns; i++) if (g_w3s[i].id == g_blHit[h] && g_w3s[i].objDepth >= 0 && !W3IsGameShadow(&g_w3s[i])) {
        float c[3], ah[3], bk[3], sd[3], ex[3] = { 0, 0, 0 }, l, x0, y0, x1, y1, side = 0; double q = vp + g_w3s[i].objDepth - 1.0; int blow = g_blBy[h] != 0, nd = blow ? 180 : 220;   /* (a fine spray: many small drops - user, 2026-12-04 "the blood is too large it should be fine pixels or spray") */
        C3_PointF(&g_w3c, W3SprFr(g_w3s[i].oflags), q, g_w3s[i].lat, 280, c);   /* about the rider's chest */
        C3_PointF(&g_w3c, W3SprFr(g_w3s[i].oflags), q + 0.5, g_w3s[i].lat, 280, ah);   /* the way he rides (along the road): the wind blows the blood back, the way he came */
        bk[0] = c[0] - ah[0]; bk[2] = c[2] - ah[2]; l = (float)sqrt(bk[0] * bk[0] + bk[2] * bk[2]); if (l < 1) l = 1; bk[0] /= l; bk[2] /= l;
        sd[0] = -bk[2]; sd[2] = bk[0];   /* (sideways) */
        if (W3SprBox(g_blHit[h], &x0, &y0, &x1, &y1) && g_w3s[i].dObj > 30) { float a0, b0, a1, b1, sx;   /* where he is drawn */
            if (blow && g_blBy[h] != 1 && W3SprBox(g_blBy[h], &a0, &b0, &a1, &b1)) side = (a0 + a1) < (x0 + x1) ? 1.0f : -1.0f;   /* (the striker on his left on the screen: out to the right) */
            else if (blow) side = GfRnd(&s) < 0.5f ? 1.0f : -1.0f;
            sx = (x0 + x1) * 0.5f - side * 0.16f * (x1 - x0);   /* (struck on the striker's side) */
            W3Unproj(wf, sx, y0 + (y1 - y0) * 0.30f, g_w3s[i].dObj, c);
            ex[0] = side * wf->right[0]; ex[2] = side * wf->right[2]; }
        for (k = 0; k < nd && g_blN < BL_N; k++) { W3Drop *d = &g_bl[g_blN++]; float sp, sw = (GfRnd(&s) - 0.5f) * 0.7f, j = blow ? 30.0f : 60.0f;
            d->p[0] = c[0] + (GfRnd(&s) - 0.5f) * j; d->p[1] = c[1] + (GfRnd(&s) - 0.5f) * j * 1.3f; d->p[2] = c[2] + (GfRnd(&s) - 0.5f) * j;
            if (blow) { float out = 450 + 1000 * GfRnd(&s), back = 150 + 350 * GfRnd(&s), fan = (GfRnd(&s) - 0.5f) * 500;   /* out of the far side, a fan, a little back already */
                d->v[0] = ex[0] * out + bk[0] * (back + fan); d->v[2] = ex[2] * out + bk[2] * (back + fan); d->v[1] = -50 + 450 * GfRnd(&s); }
            else { sp = 500 + 1100 * GfRnd(&s);   /* (knocked off: back from him, a narrow fan) */
                d->v[0] = (bk[0] + sd[0] * sw) * sp; d->v[2] = (bk[2] + sd[2] * sw) * sp; d->v[1] = -100 + 350 * GfRnd(&s); }
            d->col[0] = bk[0] * 1400; d->col[1] = 1; d->col[2] = bk[2] * 1400;   /* (the wind's push, units / s^2; col[1] 1: a drop of the spray, drawn as a streak - W3Blood) */
            d->max = d->life = 0.35f + 0.6f * GfRnd(&s);
            d->size = GfRnd(&s) < 0.85f ? 1.2f + 2.0f * GfRnd(&s) : 3.5f + 2.5f * GfRnd(&s);   /* (mostly mist, a few bigger droplets; was 5..17 - blobs) */
            d->water = 0; }
        if (!blow) W3ScreenSplats(i, &s);   /* (knocked off close in front: on the screen too) */
        break; }
    g_blHitN = 0; }
/* ---- a blow blocked or parried (race\arsenal.c rr_ArsenalDefend -> RR_ParryFx: the player's rider record, the attacker's, kind 1 blocked / 2 parried - user,
   2026-12-04 "should have a richochet effect"): where the blow met the guard - the player's shoulder on the attacker's side, as his picture is drawn - a white
   flash and sparks on the screen, like the blood on the camera (the game places the riders' pictures by its own projection: a point of the 3D world beside him
   was drawn far off him), a parry's many more, faster, some streaking far off (the ricochet), falling; drawn added as short streaks (W3ScreenSparks, from
   W3Blood).  Drawing only ---- */
static volatile unsigned g_pfObj[4], g_pfBy[4]; static volatile int g_pfKind[4];
/* the block reaction (user, 2026-12-20 "when the block actually blocks something or parries occurs maybe you can animate it", "make it so the bike angles abit too to
   react, when a block occurs it should angle both source and target attacked bike"): the last few blows turned - who was hit (obj), by whom, 1 blocked / 2 parried, the
   attacker's side (-1 left, 1 right, 0 not known), when (W3Ms) - read by hdrider.inc HrReactOf */
typedef struct W3React { unsigned obj, by; int kind, side; double t0; } W3React;
static W3React g_rcReact[4]; static LONG g_rcN;
static double W3Ms(void) { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); FilmQpc(&c); return c.QuadPart * 1000.0 / f.QuadPart; }
__declspec(dllexport) void __stdcall RR_ParryFx(unsigned obj, unsigned by, int kind)   /* (kind + 0x10 the attacker on the left, 0x20 on the right: race\arsenal.c GuardFx) */
{   LONG i = InterlockedIncrement(&g_pfN) - 1; W3React *r = &g_rcReact[(g_rcN++) & 3];
    if (i < 4) { g_pfObj[i] = obj; g_pfBy[i] = by; g_pfKind[i] = kind & 0x73; }
    r->obj = obj; r->by = by; r->kind = (kind & 3) == 2 && (kind & 0x40) ? 3 : kind & 3; r->side = (kind & 0x10) ? -1 : (kind & 0x20) ? 1 : 0; r->t0 = W3Ms(); }   /* (kind 3: a parry
                                                                    made with an attack - + 0x40: arsenal.c GuardFx; the parrier keeps his swing, hdrider.inc HrGuardPose) */
typedef struct W3Spark { float x, y, vx, vy, life, max, size, r, g, b; int flash; } W3Spark;
#define W3_SPKN 600
static W3Spark g_spk[W3_SPKN];
static int W3SprBox(unsigned id, float *x0, float *y0, float *x1, float *y1)   /* the screen box of object id's pictures as placed this frame (g_w3P), its shadow left out */
{   int j, k, f = 0; *x0 = *y0 = 1e9f; *x1 = *y1 = -1e9f;
    if (!id || g_w3Pcap < g_w3ns) return 0;
    for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == id && g_w3s[j].tx && !W3IsGameShadow(&g_w3s[j])) for (k = 0; k < 4; k++) { float X = g_w3P[8 * j + k], Y = g_w3P[8 * j + 4 + k]; f = 1;
        if (X < *x0) *x0 = X; if (X > *x1) *x1 = X; if (Y < *y0) *y0 = Y; if (Y > *y1) *y1 = Y; }
    return f && *x1 > *x0 && *y1 > *y0; }
static void W3ParrySpawn(double vp)
{   static unsigned s = 0x9a77; int h, n = g_pfN > 4 ? 4 : (int)g_pfN, k; (void)vp;
    static unsigned swId; static float swKeep; static double swT;   /* (the player's shadow width at its narrowest of late: a swing's shadow is drawn twice as wide - every frame) */
    {   int j; double now = W3Ms();
        for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_PLAYER && W3IsGameShadow(&g_w3s[j])) { float a = 1e9f, b = -1e9f; int k2;
            for (k2 = 0; k2 < 4; k2++) { float X = g_w3P[8 * j + k2]; if (X < a) a = X; if (X > b) b = X; }
            if (b - a > 4 && (g_w3s[j].id != swId || b - a < swKeep || now - swT > 1500)) { swId = g_w3s[j].id; swKeep = b - a; swT = now; }
            break; } }
    for (h = 0; h < n; h++) { float x0, y0, x1, y1, a0, b0, a1, b1, bw, cx, cy, side = 1; int par = (g_pfKind[h] & 3) == 2, ns = par ? 110 : 45, j; W3Spark *e;
        if (!W3SprBox(g_pfObj[h], &x0, &y0, &x1, &y1)) continue;
        for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == g_pfObj[h] && W3IsGameShadow(&g_w3s[j])) {   /* (placed by the bike's shadow: the rider's tile carries much empty
                                                                    canvas in some poses - a swing's is ~2.5x the riding one - while the shadow is the bike's width under him in all of them; the
                                                                    rider ~2.6 shadow widths tall above its middle) */
            float sx0 = 1e9f, sx1 = -1e9f, sy = 0; int k2;
            for (k2 = 0; k2 < 4; k2++) { float X = g_w3P[8 * j + k2]; if (X < sx0) sx0 = X; if (X > sx1) sx1 = X; sy += g_w3P[8 * j + 4 + k2] * 0.25f; }
            if (sx1 - sx0 > 4) { float sw = sx1 - sx0, mx = (sx0 + sx1) * 0.5f;
                if (g_pfObj[h] == swId && swKeep > 4 && sw > swKeep * 1.15f) sw = swKeep;   /* (a swing: the riding shadow's width, about the same middle) */
                x0 = mx - sw * 0.5f; x1 = mx + sw * 0.5f; y1 = sy + 0.18f * sw; y0 = sy - 2.6f * sw; }
            break; }
        if (g_pfKind[h] & 0x30) side = (g_pfKind[h] & 0x10) ? -1.0f : 1.0f;   /* (towards the attacker: the game's side - the riders' lateral places - as the guard pose and tilt take
                                                                                 it; an attacker off the screen left the screen box's guess on the wrong side) */
        else if (W3SprBox(g_pfBy[h], &a0, &b0, &a1, &b1)) side = (a0 + a1) < (x0 + x1) ? -1.0f : 1.0f;
        /* (user 2026-12-21: "when a block occurs can you make the spark fly towards the blocker. when a successful parry occurs make the sparks bigger and fly opposite of the rider
           doing the parry ... move the effect abit higher up mid where the weapon is"): where the weapons meet - up by the helmet, mid-blade, on the attacker's side; a block's
           sparks fly back over the blocker (the blow driven into him), a parry's - bigger - away from him, at the attacker (the blow turned back) */
        bw = x1 - x0; if (bw > (y1 - y0) * 0.62f) bw = (y1 - y0) * 0.62f;   /* (a swing's picture is wide - the arm and weapon out: sized and placed by the rider, not the reach) */
        cx = (x0 + x1) * 0.5f + side * 0.24f * bw; cy = y0 + (y1 - y0) * 0.09f;   /* (up a little more, twice: user 2026-12-21 "by 5 units or so", "move the sparks up abit more") */
        if (g_pfKind[h] & 0x40) { cx = (x0 + x1) * 0.5f + side * 1.05f * bw; cy = y0 + (y1 - y0) * 0.30f; }   /* (a parry made with an attack: on the swing's point of impact - the arm
                                                                    and blade out level at shoulder height, the clash out along the blade towards the attacker) */
        { static int lg = -1; if (lg < 0) lg = getenv("RR_GUARDLOG") != NULL; if (lg) LOG("parryfx kind %x box %.0f,%.0f-%.0f,%.0f bw %.0f at %.0f,%.0f side %.0f kept %.0f", g_pfKind[h], x0, y0, x1, y1, bw, cx, cy, side, swKeep); }
        {   float dir = par ? side : -side;
        if (g_spkN < W3_SPKN) { e = &g_spk[g_spkN++]; memset(e, 0, sizeof *e);   /* the flash */
            e->x = cx; e->y = cy; e->max = e->life = par ? 0.20f : 0.09f; e->size = bw * (par ? 0.95f : 0.40f); e->flash = 1; e->r = 1.0f; e->g = 0.95f; e->b = 0.80f; }
        for (k = 0; k < ns && g_spkN < W3_SPKN; k++) { float u = GfRnd(&s), w = GfRnd(&s), t = par ? -0.7f + 1.6f * GfRnd(&s) : -0.9f + 2.0f * GfRnd(&s), sp;   /* (a fan from where they met, level-ish and up) */
            e = &g_spk[g_spkN++]; memset(e, 0, sizeof *e);
            sp = bw * (par ? (u < 0.25f ? 9.0f + 6.0f * GfRnd(&s) : 3.0f + 4.5f * GfRnd(&s)) : 1.6f + 2.4f * GfRnd(&s));   /* (screen widths of the bike a second; a parry: some ricochet off far) */
            e->x = cx + (GfRnd(&s) - 0.5f) * bw * 0.06f; e->y = cy + (GfRnd(&s) - 0.5f) * bw * 0.06f;
            e->vx = dir * cosf(t) * sp; e->vy = -sinf(t) * sp;
            e->max = e->life = (par ? 0.32f : 0.16f) + 0.30f * GfRnd(&s); e->size = bw * (par ? (u < 0.25f ? 0.052f : 0.036f) : 0.025f) * (0.8f + 0.5f * GfRnd(&s));
            e->r = 1.0f; e->g = 0.78f + 0.22f * w; e->b = 0.30f + 0.65f * w * w; } } }   /* (white-hot to orange) */
    g_pfN = 0; }
static void W3ScreenSparks(float dt)
{   static SDL_Vertex v[W3_SPKN * 4]; static int ix[W3_SPKN * 6]; int i, n = 0; float gh = (float)(g_gpuClip[3] - g_gpuClip[1]), grav = gh * 2.4f;
    if (!g_wxGlow) WxGlowMake();
    for (i = 0; i < g_spkN; i++) { W3Spark *e = &g_spk[i]; float a, x2, y2, dx, dy, l, nx, ny; int c;
        e->life -= dt; if (e->life <= 0) { g_spk[i--] = g_spk[--g_spkN]; continue; }
        if (!e->flash) { e->vy += grav * dt; e->vx *= 1 - 1.5f * dt; e->x += e->vx * dt; e->y += e->vy * dt; }
        a = e->life / e->max;
        if (e->flash) { for (c = 0; c < 4; c++) { SDL_Vertex *o = &v[n * 4 + c]; o->position.x = e->x + ((c & 1) ? e->size : -e->size); o->position.y = e->y + ((c & 2) ? e->size : -e->size);
                o->color.r = e->r; o->color.g = e->g; o->color.b = e->b; o->color.a = a; o->tex_coord.x = (c & 1) ? 1.0f : 0.0f; o->tex_coord.y = (c & 2) ? 1.0f : 0.0f; } }
        else { x2 = e->x - e->vx * 0.035f; y2 = e->y - e->vy * 0.035f; dx = e->x - x2; dy = e->y - y2; l = sqrtf(dx * dx + dy * dy);   /* a streak: where it was ~35 ms ago -> now */
            if (l < 0.5f) { dx = 0; dy = 0.5f; l = 0.5f; }
            nx = -dy / l * e->size * 0.5f; ny = dx / l * e->size * 0.5f;
            for (c = 0; c < 4; c++) { SDL_Vertex *o = &v[n * 4 + c]; float px = (c & 2) ? e->x : x2, py = (c & 2) ? e->y : y2;
                o->position.x = px + ((c & 1) ? nx : -nx); o->position.y = py + ((c & 1) ? ny : -ny);
                o->color.r = e->r; o->color.g = e->g; o->color.b = e->b; o->color.a = a < 0.4f ? a / 0.4f : 1.0f; o->tex_coord.x = (c & 1) ? 1.0f : 0.0f; o->tex_coord.y = (c & 2) ? 0.75f : 0.25f; } }
        ix[n * 6] = n * 4; ix[n * 6 + 1] = n * 4 + 1; ix[n * 6 + 2] = n * 4 + 2; ix[n * 6 + 3] = n * 4 + 1; ix[n * 6 + 4] = n * 4 + 3; ix[n * 6 + 5] = n * 4 + 2; n++; }
    if (n && g_wxGlow) { SDL_Rect vr; vr.x = g_gpuClip[0]; vr.y = g_gpuClip[1]; vr.w = g_gpuClip[2] - g_gpuClip[0]; vr.h = g_gpuClip[3] - g_gpuClip[1] + 1; SDL_SetRenderClipRect(g_ren, &vr);
        SDL_SetTextureBlendMode(g_wxGlow, SDL_BLENDMODE_ADD); SDL_SetTextureColorModFloat(g_wxGlow, 1, 1, 1); SDL_SetTextureAlphaModFloat(g_wxGlow, 1);
        SDL_RenderGeometry(g_ren, g_wxGlow, v, n * 4, ix, n * 6); SDL_SetTextureBlendMode(g_wxGlow, SDL_BLENDMODE_BLEND); SDL_SetRenderClipRect(g_ren, NULL); } }
/* ---- puddle splashes (rain): where a bike's tyres are in a puddle (W3PuddleAt: the shader's own puddle pattern, render3d.h Nu - an integer hash, the
   same here), water sprays back from them (the opposite of the way he rides) and out to the sides, in the blood's particles (water = 1); the player's
   bike (and a near rider, quieter) makes a splash sound on the way in (dsound.dll RR_Splash, synthesised there).  Drawing / sound only ---- */
static float W3Hu(float x, float y) { unsigned h = (unsigned)(int)x * 374761393u + (unsigned)(int)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h & 65535u) / 65535.0f; }
static float W3Nu(float x, float y)
{   float qx = floorf(x), qy = floorf(y), fx = x - qx, fy = y - qy, a, b;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    a = W3Hu(qx, qy) + (W3Hu(qx + 1, qy) - W3Hu(qx, qy)) * fx; b = W3Hu(qx, qy + 1) + (W3Hu(qx + 1, qy + 1) - W3Hu(qx, qy + 1)) * fx;
    return a + (b - a) * fy; }
static float W3PuddleAt(float x, float z, float puddles)   /* 0..1: how much puddle at world x / z (render3d.h psmain, fad.z = puddles) */
{   float nn = W3Nu(x / 300 + 17.3f, z / 300 + 17.3f) * 0.72f + W3Nu(x / 85 + 3.3f, z / 85 + 3.3f) * 0.28f, th = 0.59f - (puddles > 2 ? 1 : puddles > 1 ? puddles - 1 : 0) * 0.06f, t;
    if (puddles <= 0) return 0;
    t = (nn - th) / 0.025f; if (t < 0) t = 0; if (t > 1) t = 1; return t * t * (3 - 2 * t); }
static double W3Speed(unsigned id) { int i; for (i = 0; i < 64; i++) if (g_w3rv[i].id == id) return g_w3rv[i].v; return 0; }   /* pieces a second (W3Brake) */
/* what a tyre at world (x, z) rides on, off the tarmac (user, 2026-11-14: "when riding over dirt and grass show the dirt fly up from the rear tyre"):
   the ground triangle under it among the grass's (W3GrassCollect: the live stretch's, else the file's) - 2 = dirt (vertex alpha 239), 3 = grass, 0 = none;
   col = its colour (the dirt's, a little darker; the grass's texture there) */
static int W3GroundAt(float x, float z, float *col)
{   int i, i0 = 0, na = g_w3ngr; const char *ts = getenv("RR_W3SOILALL");   /* (test switch RR_W3SOILALL=2 / 3: every tyre on dirt / grass) */
    if (ts && (*ts == 0x32 || *ts == 0x33)) { if (*ts == 0x32) { col[0] = 0.40f; col[1] = 0.30f; col[2] = 0.20f; return 2; } col[0] = 0.22f; col[1] = 0.40f; col[2] = 0.14f; return 3; }
    if (g_w3grStart) { int kc = (g_w3cam.viewPos - g_w3Piece0) >> 8, lo = kc - 40, hi = kc + 80;   /* (the course's ground near the camera only - the tyres asked about are within 6000 of it) */
        if (lo < 0) lo = 0; if (hi > g_w3c.n) hi = g_w3c.n; if (hi < lo) hi = lo; i0 = g_w3grStart[lo]; na = g_w3grStart[hi]; }
    {   const W3GrTri *arr = g_w3gr;
        for (i = i0; i < na; i++) { const W3GrTri *T = &arr[i]; float d1, d2, d3; int neg, pos;
            if ((x < T->a[0] && x < T->b[0] && x < T->c[0]) || (x > T->a[0] && x > T->b[0] && x > T->c[0]) || (z < T->a[2] && z < T->b[2] && z < T->c[2]) || (z > T->a[2] && z > T->b[2] && z > T->c[2])) continue;
            d1 = (x - T->b[0]) * (T->a[2] - T->b[2]) - (T->a[0] - T->b[0]) * (z - T->b[2]); d2 = (x - T->c[0]) * (T->b[2] - T->c[2]) - (T->b[0] - T->c[0]) * (z - T->c[2]);
            d3 = (x - T->a[0]) * (T->c[2] - T->a[2]) - (T->c[0] - T->a[0]) * (z - T->a[2]); neg = d1 < 0 || d2 < 0 || d3 < 0; pos = d1 > 0 || d2 > 0 || d3 > 0;
            if (neg && pos) continue;
            if (T->dry) { col[0] = 0.40f; col[1] = 0.30f; col[2] = 0.20f; return 2; }
            if (T->tex >= 0 && g_w3grPx && g_w3grPx[T->tex]) { const RxTex *t = &g_w3a.tex[T->tex]; unsigned c = g_w3grPx[T->tex][(t->h / 2) * t->w + t->w / 2];
                col[0] = (c & 255) / 255.0f * 0.9f; col[1] = ((c >> 8) & 255) / 255.0f * 0.9f; col[2] = ((c >> 16) & 255) / 255.0f * 0.9f; }
            else { col[0] = 0.22f; col[1] = 0.40f; col[2] = 0.14f; }
            return 3; } }
    if (W3SoilAt(x, z, (g_w3cam.viewPos - g_w3Piece0) >> 8, col)) return 2;   /* (sand / earth: thrown up as dirt) */
    return 0; }
/* the snow bank by the road (course3d.h C3_SnowBank) under the tyres at piece place q, lateral lat (half h: a fork's B): 0 none .. 1 deep in it - user 2026-12-23 "when you ride past
   the snow bank can you put snow effects there and slow the player down abit": the spray (W3Splash), the drag (RR_SnowBankAt).  Not where the banks are not drawn; less while the snow comes on */
static float g_w3snowNow;   /* (this frame's snow cover: W3Draw) */
static double W3EdgeOf(const RoadSection *a, int r) { return r ? (a->laneEdgeR < a->edgeR ? a->laneEdgeR : a->edgeR) : (a->laneEdgeL > a->edgeL ? a->laneEdgeL : a->edgeL); }   /* (as course3d.h C3_Side) */
static float W3SnowBankAt(double q, double lat, int h)
{   int k = (int)floor(q); const RoadSection *a, *b; double t = q - k, el, er, d; float r, sn = g_w3snowNow; const C3Course *c = &g_w3c;
    if (!g_w3On || sn <= 0.05f || !c->piece || k < 0 || k + 1 >= c->n) return 0;
    h = h && c->piece[k].layout == 2; a = h ? &c->piece[k].halfB : &c->piece[k].halfA; b = h && c->piece[k + 1].layout == 2 ? &c->piece[k + 1].halfB : h ? a : &c->piece[k + 1].halfA;
    if (a->kind == SEC_WALL_SPLIT || (a->kind == SEC_OPEN && (a->kindFlags & 0x20))) return 0;   /* (a tunnel, a cross street) */
    el = W3EdgeOf(a, 0) + (W3EdgeOf(b, 0) - W3EdgeOf(a, 0)) * t; er = W3EdgeOf(a, 1) + (W3EdgeOf(b, 1) - W3EdgeOf(a, 1)) * t;
    d = lat - er; { int side = 1, in = c->piece[k].layout == 2 ? C3_InnerSide(c, k, h) : -1; if (el - lat > d) { d = el - lat; side = 0; } if (side == in) return 0;
        if (g_w3a.ext && k < g_w3a.next && g_w3a.ext[k].cell[h][side][0] == (RRC_BAND | RRC_GEN | 23u)) return 0; }   /* (d: how far past the road's edge) */
    if (d < -60 || d > 110) return 0;
    r = d < 10 ? (float)((d + 60) / 70) : d > 70 ? (float)((110 - d) / 40) : 1.0f;
    return r * (sn > 0.6f ? 1.0f : sn / 0.6f); }
/* the player's tyres in the snow bank, 0 .. 256 (race\\player_control.c: the drag) */
__declspec(dllexport) int __stdcall RR_SnowBankAt(unsigned pos, int lat, int onB)
{   return (int)(256 * W3SnowBankAt((pos - (unsigned)g_w3Piece0 + ((unsigned)g_w3off << 8)) / 256.0, lat, onB)); }
static struct { float a[4], b[4]; } g_sy[12]; static int g_syN;   /* the tyres throwing up water this frame (weather.inc WxSprayDraw): the tyre on the road + how much; the way back x / z, speed 0..1, puddle 0..1 */
static void W3Splash(const R3Frame *f, double vp, int w)
{   static unsigned s = 9917; static double last = -1; static struct { unsigned id; float in; } was[32]; static void (__stdcall *snd)(float, float); static int init;
    static float wet[32], pud[32]; double now = WxSeconds(), dt = last < 0 ? 0 : now - last; int i, j, k;
    last = now; if (f->puddles <= 0 && f->snow <= 0) g_syN = 0; if (dt <= 0 || dt > 0.1) return;   /* (paused: the spray stays) */
    g_syN = 0;
    if (!init) { HMODULE m = GetModuleHandleA("rrdsound.dll"); init = 1; snd = m ? (void (__stdcall *)(float, float))GetProcAddress(m, "RR_Splash") : NULL; }
    if (g_w3Pcap < g_w3ns) return;   /* (puddles in the rain; dirt / grass off the tarmac any time) */
    for (i = 0; i < g_w3ns; i++) {
        const W3Spr *sp = &g_w3s[i]; float foot[3], fx = 0, fy = -1e9f, pd, t0[3], t1[3], bk[2], sd[2], l; double v, q; int n, slot = -1;
        if (!(sp->kind == RRO_RIDER || sp->kind == RRO_PLAYER || sp->kind == RRO_COP) || sp->objDepth < 0) continue;
        for (j = 0; j < i; j++) if (g_w3s[j].id == sp->id) break;
        if (j < i) continue;   /* (one per bike) */
        for (j = i; j < g_w3ns; j++) if (g_w3s[j].id == sp->id && !W3IsGameShadow(&g_w3s[j])) for (k = 0; k < 4; k++) if (g_w3P[8 * j + 4 + k] > fy) { fy = g_w3P[8 * j + 4 + k]; fx = (g_w3P[8 * j] + g_w3P[8 * j + 1] + g_w3P[8 * j + 2] + g_w3P[8 * j + 3]) / 4; }
        if (fy < -1e8f) continue;
        for (j = i; j < g_w3ns; j++) if (g_w3s[j].id == sp->id && g_w3s[j].whu >= 0) { float hx, hy;   /* the back tyre itself: laid over it is well beside the picture's middle (user 2026-12-25 "make the spray actually come from the tyre when leaning") */
            if (W3TexToScreen(g_w3s[j].u, g_w3s[j].v, g_w3P + 8 * j, g_w3P + 8 * j + 4, g_w3s[j].whu, g_w3s[j].whv, &hx, &hy)) { fx = hx; fy = hy; } break; }
        W3Unproj(f, fx, fy, sp->dObj > 30 ? sp->dObj : 30, foot);   /* the tyres on the ground */
        if (sp->kind == RRO_PLAYER) W3Brake(sp->id, vp + sp->objDepth - 1.0, WxSeconds());   /* (the player's speed: tracked here - its brake light is the game's own, W3PlayerBrake, so W3Brake never saw
                                                                       it and the player's tyres threw nothing up; user, 2026-12-05 "when riding on sand or dirt terrain make sure that particles spit up") */
        if (sp->kind == RRO_PLAYER && g_w3snowPuff) { int z; g_w3snowPuff = 0;   /* a burst of snow off a snowman / drift the player rode into: a white cloud, hanging, and lumps thrown up */
            for (z = 0; z < 60 && g_blN < BL_N; z++) { W3Drop *d = &g_bl[g_blN++]; float a = GfRnd(&s) * 6.2832f, sp2 = 60 + 260 * GfRnd(&s), big = z < 26;
                d->p[0] = foot[0] + cosf(a) * 20; d->p[1] = foot[1] + 20 + 60 * GfRnd(&s); d->p[2] = foot[2] + sinf(a) * 20;
                d->v[0] = cosf(a) * sp2 * (big ? 0.4f : 1); d->v[2] = sinf(a) * sp2 * (big ? 0.4f : 1); d->v[1] = big ? 60 + 140 * GfRnd(&s) : 220 + 380 * GfRnd(&s);
                d->water = big ? 4 : 2; d->size = big ? 26 + 30 * GfRnd(&s) : 3 + 5 * GfRnd(&s); d->max = d->life = big ? 1.0f + 0.8f * GfRnd(&s) : 0.5f + 0.4f * GfRnd(&s);
                d->col[0] = d->col[1] = 0.93f + 0.05f * GfRnd(&s); d->col[2] = 0.98f; } }
        v = W3Speed(sp->id); pd = getenv("RR_W3SPLASHALL") ? 1.0f : f->puddles > 0 ? W3PuddleAt(foot[0], foot[2], f->puddles) : 0;   /* (test switch RR_W3SPLASHALL=1: every tyre in a puddle) */
if (getenv("RR_W3LOGL") && sp->kind == RRO_PLAYER) { static int nl; if (++nl % atoi(getenv("RR_W3LOGL")) == 0) { float cc[3]; int g2 = W3GroundAt(foot[0], foot[2], cc); LOG("w3splash v %.1f puddle %.2f at %.0f,%.0f drops %d ground %d spray %d dObj %d", v, pd, foot[0], foot[2], g_blN, g2, g_vid.spray, (int)sp->dObj); } }
        for (j = 0; j < 32; j++) if (was[j].id == sp->id) { slot = j; break; }
        if (slot < 0) { for (j = 0; j < 32 && was[j].id; j++) {} slot = j < 32 ? j : (int)(sp->id % 32); was[slot].id = sp->id; was[slot].in = 0; wet[slot] = pud[slot] = 0; }
        if (snd && pd > 0.5f && was[slot].in <= 0.5f && v > 1.5) {   /* into a puddle: the sound (the player full, a rider nearby quieter) */
            float st = (float)(v / 25.0); if (st > 1) st = 1; if (st < 0.35f) st = 0.35f;
            if (sp->kind != RRO_PLAYER) { double dd = sp->dObj; st *= dd < 3000 ? (float)(0.5 * (1 - dd / 3000)) : 0; }
            if (st > 0.02f) snd(st, w > 0 ? fx / w : 0.5f); }
        was[slot].in = pd;
        int snowy = f->snow > 0.05f && !g_w3InTunnel;   /* snow: powder and lumps off the tyre, the same way (user 2026-12-26 "can you add snow coming up from the tyres please kinda like how rain works"); g_sy's puddle -1 = snow */
        if ((snowy || (f->puddles > 0 && f->snow <= 0)) && g_vid.spray && sp->dObj < 7000) {   /* the spray off the rear tyre: on wet tarmac more with speed and the rain, in a puddle most (render3d.h vsspray) */
            float col[3], k6 = (float)((v - 2) / 24), a = 0; if (k6 < 0) k6 = 0; if (k6 > 1) k6 = 1;
            if (v >= 2 && (pd > 0.3f || !W3GroundAt(foot[0], foot[2], col))) { a = (0.25f + 0.55f * k6) * (f->puddles > 1.8f ? 1.2f : f->puddles > 1.3f ? 1.0f : 0.8f); a += (1 - a) * pd; }
            if (snowy) a = v < 0.4 ? 0 : (v < 3 ? (float)(v / 3) : 1) * (0.50f + 0.50f * k6) * (0.35f + 0.65f * (f->snow > 1 ? 1 : f->snow)) * (0.80f + 0.20f * sinf(foot[0] / 310 + foot[2] / 270) * sinf(foot[2] / 610 - foot[0] / 530));   /* (in puffs: more here, less there) */
            wet[slot] += (a - wet[slot]) * (float)(dt * 10 > 1 ? 1 : dt * 10); pud[slot] += (pd * (v >= 2) - pud[slot]) * (float)(dt * (pd > pud[slot] ? 25 : 7) > 1 ? 1 : dt * (pd > pud[slot] ? 25 : 7));
            if (wet[slot] > 0.02f && g_syN < 12) {
                q = vp + sp->objDepth - 1.0; C3_PointF(&g_w3c, W3SprFr(sp->oflags), q, sp->lat, 0, t0); C3_PointF(&g_w3c, W3SprFr(sp->oflags), q + 0.5, sp->lat, 0, t1);
                bk[0] = t0[0] - t1[0]; bk[1] = t0[2] - t1[2]; l = (float)sqrt(bk[0] * bk[0] + bk[1] * bk[1]);
                if (l >= 1) { float *A = g_sy[g_syN].a, *B = g_sy[g_syN].b; g_syN++; A[0] = foot[0]; A[1] = foot[1]; A[2] = foot[2]; A[3] = wet[slot] > 1 ? 1 : wet[slot]; B[0] = bk[0] / l; B[1] = bk[1] / l; B[2] = snowy ? 0.25f + 0.75f * k6 : k6; B[3] = snowy ? -1 : pud[slot]; } } }
        if (f->snow > 0 && v >= 1.5 && g_vid.spray && g_blN < BL_N - 40 && sp->dObj < 6000) {   /* in the snow bank: powder blown up in a cloud, lumps thrown out behind */
            float sb; q = vp + sp->objDepth - 1.0; sb = W3SnowBankAt(q, sp->lat, W3SprFr(sp->oflags));
            if (sb > 0.08f) {
                C3_PointF(&g_w3c, W3SprFr(sp->oflags), q, sp->lat, 0, t0); C3_PointF(&g_w3c, W3SprFr(sp->oflags), q + 0.5, sp->lat, 0, t1);
                bk[0] = t0[0] - t1[0]; bk[1] = t0[2] - t1[2]; l = (float)sqrt(bk[0] * bk[0] + bk[1] * bk[1]); if (l < 1) continue; bk[0] /= l; bk[1] /= l; sd[0] = -bk[1]; sd[1] = bk[0];
                {   static float acc[64]; int sl = (int)(sp->id % 64); acc[sl] += (float)((v > 25 ? 25 : v) * 60 * (0.35f + 0.65f * sb) * dt); if (acc[sl] > 40) acc[sl] = 40;
                    for (; acc[sl] >= 1 && g_blN < BL_N - 8; acc[sl] -= 1) { W3Drop *d = &g_bl[g_blN++]; int big = GfRnd(&s) < 0.45f; float side = GfRnd(&s) * 2 - 1, sh = 0.93f + 0.07f * GfRnd(&s);
                        float fwd = (float)(v * g_w3c.L) * (0.72f + 0.24f * GfRnd(&s));   /* (thrown along with the bike, falling back from it: left standing it was behind the camera within a tenth of a second) */
                        d->p[0] = foot[0] + sd[0] * side * 16; d->p[1] = foot[1] + 8; d->p[2] = foot[2] + sd[1] * side * 16;
                        d->v[0] = -bk[0] * fwd + sd[0] * side * (90 + 300 * GfRnd(&s)); d->v[2] = -bk[1] * fwd + sd[1] * side * (90 + 300 * GfRnd(&s)); d->v[1] = (big ? 120 + 300 * GfRnd(&s) : 300 + 520 * GfRnd(&s)) * (0.5f + 0.5f * sb);
                        d->water = big ? 10 : 2; d->size = big ? 20 + 30 * GfRnd(&s) : 2.5f + 4.5f * GfRnd(&s); d->max = d->life = big ? 0.5f + 0.5f * GfRnd(&s) : 0.35f + 0.35f * GfRnd(&s);
                        d->col[0] = sh * 0.98f; d->col[1] = sh * 0.99f; d->col[2] = sh; } }
                continue; } }
        if (snowy && f->snow > 0.3f) continue;   /* (the ground under the snow: no dirt or grass off it) */
        if (pd < 0.3f && v >= 1.5 && g_vid.spray && g_blN < BL_N - 8 && sp->dObj < 6000) {   /* off the tarmac: dirt / grass thrown up from the rear tyre */
            float col[3]; int gk = W3GroundAt(foot[0], foot[2], col);
            if (gk && !getenv("RR_OLDROADDUST")) {   /* on the road itself nothing is thrown up: the shoulder's gravel and the beach's sand lie a way over the asphalt's edge (their
                                                        ground reaches under it), and riding there was a rooster tail of dirt - user 2026-12-31 "not make it kick up dust/dirt on the road";
                                                        20 inside either edge counts as the road */
                int kq = (int)floor(vp + sp->objDepth - 1.0);
                if (kq >= 0 && kq < g_w3c.n) { const RoadPiece *pc = &g_w3c.piece[kq]; const RoadSection *sc = &pc->halfA, *sb = &pc->halfB;   /* (a split road: either carriageway's) */
                    if ((sp->lat > sc->edgeL + 20 && sp->lat < sc->edgeR - 20) || (pc->layout == 2 && sp->lat > sb->edgeL + 20 && sp->lat < sb->edgeR - 20)) { if (getenv("RR_ROADDUSTLOG")) { static int nl; if (nl++ % 30 == 0) LOG("roaddust: none on the road, piece %d lat %.0f road %d..%d kind %d ground %d", kq, sp->lat, (int)sc->edgeL, (int)sc->edgeR, sp->kind, gk); } gk = 0; }
                    else if (getenv("RR_ROADDUSTLOG")) { static int nl2; if (nl2++ % 30 == 0) LOG("roaddust: thrown off the road, piece %d lat %.0f road %d..%d kind %d ground %d", kq, sp->lat, (int)sc->edgeL, (int)sc->edgeR, sp->kind, gk); } } }
            if (gk) {
                q = vp + sp->objDepth - 1.0;
                C3_PointF(&g_w3c, W3SprFr(sp->oflags), q, sp->lat, 0, t0); C3_PointF(&g_w3c, W3SprFr(sp->oflags), q + 0.5, sp->lat, 0, t1);
                bk[0] = t0[0] - t1[0]; bk[1] = t0[2] - t1[2]; l = (float)sqrt(bk[0] * bk[0] + bk[1] * bk[1]); if (l < 1) continue; bk[0] /= l; bk[1] /= l;
                sd[0] = -bk[1]; sd[1] = bk[0];
                n = (int)(v * (gk == 2 ? 14 : 11) * dt * 30); if (n < 2) n = 2; if (n > 22) n = 22;
                for (k = 0; k < n && g_blN < BL_N; k++) { W3Drop *d = &g_bl[g_blN++]; float sp2 = (float)(v * 4) * (0.3f + 0.7f * GfRnd(&s)), side = (GfRnd(&s) * 2 - 1), sh = 0.75f + 0.5f * GfRnd(&s);
                    if (sp2 > 380) sp2 = 380;
                    d->p[0] = foot[0] + sd[0] * side * 10; d->p[1] = foot[1] + 4; d->p[2] = foot[2] + sd[1] * side * 10;   /* (the rear tyre's contact patch) */
                    d->v[0] = bk[0] * sp2 + sd[0] * side * (40 + 100 * GfRnd(&s)); d->v[2] = bk[1] * sp2 + sd[1] * side * (40 + 100 * GfRnd(&s)); d->v[1] = 200 + 420 * GfRnd(&s);   /* (up and back, a rooster tail) */
                    d->max = d->life = 0.30f + 0.35f * GfRnd(&s); d->size = gk == 2 ? 3.0f + 6.0f * GfRnd(&s) : 2.5f + 3.5f * GfRnd(&s); d->water = gk;
                    d->col[0] = col[0] * sh; d->col[1] = col[1] * sh; d->col[2] = col[2] * sh;
                    if (gk == 2 && (k & 3) == 0 && g_blN < BL_N) { W3Drop *u = &g_bl[g_blN++]; *u = *d; u->water = 4; u->size = 14 + 16 * GfRnd(&s); u->v[0] *= 0.35f; u->v[2] *= 0.35f; u->v[1] = 120 + 160 * GfRnd(&s); u->max = u->life = 0.7f + 0.5f * GfRnd(&s);   /* (a dust cloud: big, soft, faint, hanging) */
                        u->col[0] = col[0] * 1.25f; u->col[1] = col[1] * 1.2f; u->col[2] = col[2] * 1.15f; } } }
            else if (v >= 4 && sp->dObj < 4000 && f->snow <= 0 && f->puddles <= 0 && sp->kind == RRO_PLAYER) {   /* on the tarmac: a thin haze of road dust off the rear tyre (user, 2026-12-01 "show dust coming from the tyre") -
                                                                    the player's bike only (user, 2026-12-03: "get rid of the tyre smoke puff haze please from the computer bikes") -
                                                                    small soft puffs (kind 5) at the contact patch, rising a little, drifting back, gone in ~0.6 s; more with speed */
                static float acc5[64]; int sl5 = (int)(sp->id % 64); float rate = (float)((v - 4) * 0.6 + 1.5); if (rate > 10) rate = 10;
                acc5[sl5] += rate * (float)dt * 30 * 0.5f;
                q = vp + sp->objDepth - 1.0;
                C3_PointF(&g_w3c, W3SprFr(sp->oflags), q, sp->lat, 0, t0); C3_PointF(&g_w3c, W3SprFr(sp->oflags), q + 0.5, sp->lat, 0, t1);
                bk[0] = t0[0] - t1[0]; bk[1] = t0[2] - t1[2]; l = (float)sqrt(bk[0] * bk[0] + bk[1] * bk[1]);
                if (l >= 1) { bk[0] /= l; bk[1] /= l; sd[0] = -bk[1]; sd[1] = bk[0];
                    for (; acc5[sl5] >= 1 && g_blN < BL_N - 8; acc5[sl5] -= 1) { W3Drop *d = &g_bl[g_blN++]; float sp2 = (float)(v * 1.6) * (0.4f + 0.6f * GfRnd(&s)), side = (GfRnd(&s) * 2 - 1), sh = 0.9f + 0.2f * GfRnd(&s);
                        if (sp2 > 160) sp2 = 160;
                        d->p[0] = foot[0] + sd[0] * side * 8; d->p[1] = foot[1] + 3; d->p[2] = foot[2] + sd[1] * side * 8;
                        d->v[0] = bk[0] * sp2 + sd[0] * side * (20 + 40 * GfRnd(&s)); d->v[2] = bk[1] * sp2 + sd[1] * side * (20 + 40 * GfRnd(&s)); d->v[1] = 40 + 70 * GfRnd(&s);
                        d->max = d->life = 0.5f + 0.4f * GfRnd(&s); d->size = 9 + 8 * GfRnd(&s); d->water = 5;
                        d->col[0] = 0.62f * sh; d->col[1] = 0.60f * sh; d->col[2] = 0.57f * sh; } }
                if (acc5[sl5] > 1) acc5[sl5] = 1; } } } }
/* ---- the finish's flares (user, 2026-12-01: "as your approaching the end finish line can you give me flares and firework sparklers on the sides of the road?"): over the
   last W3_FLAREK pieces before this race's finish (the game's g_courseLength - road_build.c rr_levelFinPos[0], RR_SetFinishPtr), every third piece a post on each verge
   just off the road's edge, by turns a red road flare (a flickering red glow, sparks and a wisp of smoke off it) and a sparkler fountain (gold sparks thrown up and falling,
   drawn as short streaks).  The posts within W3_FLARENEAR pieces ahead of the camera burn; in the blood's particles (W3Drop kinds 6 spark, 7 glow, 8 smoke).  Drawing only;
   RR_NOFLARES=1 off, RR_FLARETEST=1 every piece from the start on is a finish's ---- */
/* ---- a tunnel's darkness (user, 2026-12-06: "make the view out of the exit bright ... it should be not impacted by the tunnel brightness and also it should give some brightness
   to the tunnel end"): the tunnel the camera is in, or the next one within 60 pieces ahead (6 behind) - its entrance (its first piece's start) and exit (its last piece's end)
   with the road's way there; the world's shader darkens what lies between the two to a fifth, the daylight reaching 1100 in from either opening; what is seen through
   them is lit as ever.  RR_TUNNELDARK=0 none ---- */
static float WxDark(void);
static void W3TunnelPlanes(R3Frame *f, double vp)
{   int kp = (int)floor(vp + W3_EYE - 1.0), k, s = -1, e, j; float a[3], b[3];
    {   const char *t = getenv("RR_TUNNELDARK"); if (t && atof(t) <= 0) return; }
    if (!g_w3c.piece || g_w3c.n < 4) return;
    for (j = 0; j <= 66 && s < 0; j++) { k = j <= 6 ? kp - j : kp + (j - 6); if (k >= 0 && k < g_w3c.n && g_w3c.piece[k].halfA.kind == SEC_WALL_SPLIT && g_w3c.piece[k].layout != 2) s = k; }
    if (s < 0) return;
    for (e = s; e + 1 < g_w3c.n && g_w3c.piece[e + 1].halfA.kind == SEC_WALL_SPLIT; e++) {}
    for (; s - 1 >= 0 && g_w3c.piece[s - 1].halfA.kind == SEC_WALL_SPLIT; s--) {}
    if (e - s < 2 || e + 2 >= g_w3c.n) return;
    C3_PointF(&g_w3c, W3Fr(), s, 0, 0, a); C3_PointF(&g_w3c, W3Fr(), s + 1, 0, 0, b);
    for (j = 0; j < 3; j++) { f->tunnel[0][j] = a[j]; f->tunnel[1][j] = b[j] - a[j]; }
    C3_PointF(&g_w3c, W3Fr(), e + 1, 0, 0, a); C3_PointF(&g_w3c, W3Fr(), e, 0, 0, b);
    for (j = 0; j < 3; j++) { f->tunnel[2][j] = a[j]; f->tunnel[3][j] = a[j] - b[j]; }
    for (k = 1; k <= 3; k += 2) { float l = (float)sqrt(f->tunnel[k][0] * f->tunnel[k][0] + f->tunnel[k][1] * f->tunnel[k][1] + f->tunnel[k][2] * f->tunnel[k][2]); if (l < 1) return; for (j = 0; j < 3; j++) f->tunnel[k][j] /= l; }
    {   /* only the tube itself (user note 2026-12-06 piece 456: "The water on the right should not be dark"): the slab between the openings ran out sideways over the sea -
           now a capsule round the entrance-exit line, wide enough for every piece's cross-section (outer edges, roof C3_TUNNEL_ROOF) + 150, and nothing below the road's lowest edge - 60 */
        float ab[3], l2 = 0, r = 0, ylo = 1e30f, q[3]; int sd;
        for (j = 0; j < 3; j++) { ab[j] = f->tunnel[2][j] - f->tunnel[0][j]; l2 += ab[j] * ab[j]; }
        if (l2 < 1) return;
        for (k = s; k <= e + 1; k++) for (sd = 0; sd < 2; sd++) {
            const RoadSection *rs = &g_w3c.piece[k <= e ? k : e].halfA; float t = 0, d2 = 0, hgt;
            C3_PointF(&g_w3c, W3Fr(), k, sd ? rs->outerR : rs->outerL, 0, q);
            if (q[1] < ylo) ylo = q[1];
            for (hgt = 0; hgt <= (float)C3_TUNNEL_ROOF; hgt += (float)C3_TUNNEL_ROOF) {
                float pt[3] = { q[0], q[1] + hgt, q[2] }; t = 0; d2 = 0;
                for (j = 0; j < 3; j++) t += (pt[j] - f->tunnel[0][j]) * ab[j];
                t /= l2; if (t < 0) t = 0; if (t > 1) t = 1;
                for (j = 0; j < 3; j++) { float dd = pt[j] - (f->tunnel[0][j] + t * ab[j]); d2 += dd * dd; }
                if (d2 > r * r) r = (float)sqrt(d2); } }
        f->tunnel[1][3] = r + 150; f->tunnel[3][3] = ylo - 60;
        /* the tube along the tunnel's bends (user note 2026-12-06 piece 2008 "the outside of the tunnel should not be dark"): one capsule from the entrance to the exit had to be
           as wide as the bend's sweep - the cliff and the shore beside the portal fell in it.  Now 8 points along the road's middle, each stretch a capsule wide enough for its
           own pieces' cross-sections (outer edges, at the road and the roof) + 150 */
        {   int q, n1 = e + 1 - s; float P[8][3], q3_[3];
            for (q = 0; q < 8; q++) { int kq = s + (n1 * q + 3) / 7; const RoadSection *rs; if (kq > e + 1) kq = e + 1; rs = &g_w3c.piece[kq <= e ? kq : e].halfA;
                C3_PointF(&g_w3c, W3Fr(), kq, (rs->outerL + rs->outerR) * 0.5, 0, P[q]); for (j = 0; j < 3; j++) f->tunnelPath[q][j] = P[q][j]; f->tunnelPath[q][3] = 0; }
            for (q = 0; q < 7; q++) { int k0 = s + (n1 * q + 3) / 7, k1 = s + (n1 * (q + 1) + 3) / 7; float sab[3], sl2 = 0, rq = 0;
                for (j = 0; j < 3; j++) { sab[j] = P[q + 1][j] - P[q][j]; sl2 += sab[j] * sab[j]; }
                if (k1 > e + 1) k1 = e + 1;
                for (k = k0; k <= k1; k++) for (sd = 0; sd < 2; sd++) { const RoadSection *rs = &g_w3c.piece[k <= e ? k : e].halfA; float hgt;
                    C3_PointF(&g_w3c, W3Fr(), k, sd ? rs->outerR : rs->outerL, 0, q3_);
                    for (hgt = 0; hgt < 1; hgt += (float)C3_TUNNEL_ROOF) { float pt[3] = { q3_[0], q3_[1] + hgt, q3_[2] }, t = 0, d2 = 0;   /* (the sideways reach: the outer edges at the road) */
                        for (j = 0; j < 3; j++) t += (pt[j] - P[q][j]) * sab[j];
                        t = sl2 > 1 ? t / sl2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
                        for (j = 0; j < 3; j++) { if (j == 1) continue; { float dd = pt[j] - (P[q][j] + t * sab[j]); d2 += dd * dd; } }
                        if (d2 > rq * rq) rq = (float)sqrt(d2); } }
                f->tunnelPath[q][3] = rq + 100; } } }
    /* (a box, not a ball, round that line - render3d.h: sideways no further than the road's outer edges + 100, up no higher than the roof + 150.  The ball had to reach the roof
       straight up, so sideways it reached as far: the cliff and the sea-side rock beside the portals fell in it - user notes 2026-12-07 pieces 612 "Shading is wrong on the outside
       here", 2012 "tunnels should not be shaded on the outside") */
    f->tunnel[1][3] = (float)C3_TUNNEL_ROOF + 150;
    f->tunnel[0][3] = getenv("RR_OLDTUNNEL") ? 0.8f : 0.55f + 0.25f * fminf(fmaxf(WxDark(), 0), 1); f->tunnel[2][3] = 1100;   /* (lighter by day: user 2026-12-28 "tunnel walls also very dark by day") */
    {   /* its windows (course3d.h C3_TunnelWin - user note 2026-12-13 Pacific Highway 2252 "big windows every so often that lets the outside light in"): the 8 nearest the
           camera, each the daylight's reach W3_TWINLIT round the middle of its opening at the road's right edge */
        int n = 0, best[8], q; double dist[8];
        for (k = s; k <= e; k++) { int r0; double d;
            if (!C3_TunnelWin(&g_w3c, k) || C3_TunnelWin(&g_w3c, k - 1)) continue;
            for (r0 = k; C3_TunnelWin(&g_w3c, r0 + 1); r0++) {}
            d = fabs((k + r0 + 1) * 0.5 - vp);
            if (n < 8) { best[n] = k * 1000 + (r0 - k + 1); dist[n++] = d; }
            else { int w = 0; for (q = 1; q < 8; q++) if (dist[q] > dist[w]) w = q; if (d < dist[w]) { best[w] = k * 1000 + (r0 - k + 1); dist[w] = d; } } }
        for (q = 0; q < n; q++) { int k0 = best[q] / 1000, len = best[q] % 1000; double m = k0 + len * 0.5; int km = (int)m; const RoadSection *rs = &g_w3c.piece[km].halfA; float pt[3];
            C3_PointF(&g_w3c, W3Fr(), m, rs->outerR, 0, pt);
            f->tunnelWin[q][0] = pt[0]; f->tunnelWin[q][1] = pt[1]; f->tunnelWin[q][2] = pt[2]; f->tunnelWin[q][3] = 1300; } } }
/* ---- the waterfalls' mist (user note 2026-12-06 piece 3481: "some water spray or cluods where the water crashes down"): at each Pacific Coast Highway fall (course3d.h
   C3_Waterfalls) from 80 pieces ahead to 5 behind the camera, soft white puffs (W3Drop kind 8: rising slowly, spreading, faint) at the cliff's foot in the basin and, where the
   water goes on over the drop, at the sea below; RR_NOFALLMIST=1 off ---- */
static void W3FallMist(double vp)
{   static double last = -1; static unsigned s = 0x6a11u; static float acc[2 * C3_FALLLV][2]; double now = WxSeconds(), dt = last < 0 ? 0 : now - last; int i, e;
    static int off = -1; if (off < 0) off = getenv("RR_NOFALLMIST") != NULL;
    last = now; if (dt > 0.1) dt = 0.1;   /* (the editor's viewer draws less often: no burst, but no gap either) */
    if (off || dt <= 0 || !g_c3FallTex || g_c3GroundTrack != 5 || !g_w3c.n || !g_w3c.piece || g_c3fallN <= 0) return;
    for (i = 0; i < g_c3fallN && i < 2 * C3_FALLLV; i++) { int f = g_c3fall[i]; const float *m = g_c3fallMist[i];
        if (f < vp - 5 || f > vp + 80 || f + 2 >= g_w3c.n) continue;
        for (e = 0; e < 2; e++) { double u, y;
            if (e == 0) { u = m[0]; y = m[1]; }
            else { if (m[3] >= 0) continue; u = m[2]; y = m[3]; }
            {   int thick = e == 0 && !g_c3OldFall && m[1] < 0;   /* (a wall site's foot: a thick local cloud of spray hiding where the water lands - user 2026-12-13 "it should be localised enough
                                                                     so you cant see the bottom of the waterfall easily") */
            acc[i][e] += (float)(dt * (thick ? 520 : e ? 16 : 22));   /* (thick: more, smaller puffs - the cloud 80 % lower, user note 2026-12-14 piece 3427 "reduce the height of the mist
                                                                         by 80% and 20% more transparent": spawned 2 .. 36 up, rising 8 .. 26 a second, 50 .. 90 across, growing 5 a second; alpha 0.16) */
            for (; acc[i][e] >= 1 && g_blN < BL_N - 16; acc[i][e] -= 1) { W3Drop *d = &g_bl[g_blN++]; float P[3], sh = 0.92f + 0.08f * GfRnd(&s);
                if (thick) C3_PointF(&g_w3c, W3Fr(), f + 0.1 + 1.8 * GfRnd(&s), u + (GfRnd(&s) - 0.12f) * 820, y + 2 + 34 * GfRnd(&s), P);   /* (out to the bridge: user 2026-12-13 "expand it towards the bridge") */
                else C3_PointF(&g_w3c, W3Fr(), f + 0.15 + 1.7 * GfRnd(&s), u + (GfRnd(&s) - 0.3) * 160, y + 10 + 40 * GfRnd(&s), P);
                d->p[0] = P[0]; d->p[1] = P[1]; d->p[2] = P[2];
                d->v[0] = (GfRnd(&s) - 0.5f) * 90; d->v[2] = (GfRnd(&s) - 0.5f) * 90; d->v[1] = thick ? 8 + 18 * GfRnd(&s) : 50 + 110 * GfRnd(&s);
                d->max = d->life = thick ? 1.8f + 1.4f * GfRnd(&s) : 1.4f + 1.2f * GfRnd(&s); d->size = thick ? 50 + 40 * GfRnd(&s) : 70 + 70 * GfRnd(&s); d->water = thick ? 9 : 8;   /* (9: the thick spray - less see-through, W3FlareGeo; user 2026-12-13 "make the mist abit more less diluted") */
                d->col[0] = 0.93f * sh; d->col[1] = 0.96f * sh; d->col[2] = 1.0f * sh; }
            if (acc[i][e] > 2) acc[i][e] = 2; } } } }
/* ---- the spray as a wave lands on the coast's rocks (course3d.h C3_SurfBand - user 2026-12-28 "possible to do waves crashing on the rocks at the bottom?"): from 75 pieces ahead to 3 behind, at each piece whose
   side drops to the sea, when its wave reaches the rock (C3_SurfPh, the shader's own clock): white puffs (W3Drop kind 11) thrown up and falling back, no two bursts as big ---- */
static void W3SeaSpray(double vp)
{   static double last = -1; static unsigned s = 0x3b71u; double now = WxSeconds(), dt = last < 0 ? 0 : now - last, was = last; int k, sd, j;
    last = now; if (dt <= 0 || dt > 0.5 || C3_SurfOff() || !g_vid.spray || !g_w3c.n || !g_w3c.piece) return;
    for (k = (int)vp - 3; k <= (int)vp + 75; k++) { const RoadSection *rs; double ph; float big; int walled; C3Row row; unsigned hh;
        if (k < 0 || k + 1 >= g_w3c.n) continue;
        rs = &g_w3c.piece[k].halfA; walled = rs->kind >= SEC_WALL1 && rs->kind <= SEC_WALL_SPLIT; if (!walled && g_c3GroundTrack != 3) continue;   /* (the Peninsula: painted sea cliffs) */
        ph = C3_SurfPh(k + 0.5); if (floor(now / C3_SURFT + ph) == floor(was / C3_SURFT + ph)) continue;
        hh = ((unsigned)k * 2654435761u) ^ ((unsigned)(int)floor(now / C3_SURFT + ph) * 40503u); hh ^= hh >> 15; hh *= 2246822519u; hh ^= hh >> 13; big = 0.35f + 0.65f * ((hh >> 8) % 1000) / 1000.0f;
        if (!walled) C3_SectionAt(&g_w3a, rs, k, 0, 0, &row);
        for (sd = 0; sd < 2; sd++) { double u[7], h[7]; float hi = 1; int m[6];
            if (walled) { if (rs->wall[sd * 3 + 2] >= 0) continue; C3_Side(rs, sd ? 1 : -1, rs->kind, 0, u, h, m); }
            else { int q = 0; if (!row.sm[sd]) continue; while (!(row.sm[sd] >> q & 1)) q++; u[6] = row.u[sd ? 9 + q : 5 - q]; h[6] = row.wl[sd]; u[6] += (sd ? 1 : -1) * C3_SurfOut(h[6]); hi = (float)sqrt(fabs(h[6]) / 1800); if (hi > 1) hi = 1; if (hi < 0.35f) hi = 0.35f; }   /* (a low cliff: lower bursts) */
            for (j = 0; j < 10 + (int)(38 * big) && g_blN < BL_N - 400; j++) { W3Drop *d = &g_bl[g_blN++]; float P[3], Q[3], a = GfRnd(&s), up = GfRnd(&s), ox, oz, ol; double pp = k + GfRnd(&s);
                C3_PointF(&g_w3c, W3Fr(), pp, u[6] + (sd ? 1 : -1) * (20 + 130 * GfRnd(&s)), h[6] + 20, P); C3_PointF(&g_w3c, W3Fr(), pp, u[6] + (sd ? 1 : -1) * 1000, h[6] + 20, Q);
                ox = Q[0] - P[0]; oz = Q[2] - P[2]; ol = sqrtf(ox * ox + oz * oz) + 1;
                d->p[0] = P[0]; d->p[1] = P[1]; d->p[2] = P[2]; d->v[1] = (300 + 1500 * up) * (0.45f + 0.55f * big) * hi; d->v[0] = ox / ol * (40 + 190 * a); d->v[2] = oz / ol * (40 + 190 * a);
                /* (every third a wide, faint mist, the rest small and dense) */
                d->max = d->life = 1.0f + 1.4f * up * big; d->size = j % 3 == 0 ? 120 + 60 * GfRnd(&s) : 28 + 58 * GfRnd(&s) * big; if (j % 3 == 0) d->v[1] *= 0.6f; d->water = 11; d->col[0] = 0.95f; d->col[1] = 0.98f; d->col[2] = 1.0f; } } } }
static volatile int *g_posFin;   /* (rrddraw.c: the game's rr_levelFinPos) */
#define W3_FLAREK 15    /* (pieces before the finish: at the line itself - user, 2026-12-02 "the flares and fireworks are way too far out from the finish line they should be at the finish line and much larger and higher"; it had been 160) */
#define W3_FLARENEAR 70.0   /* (seen burning from this far: the line is seen coming) */
static void W3Flares(double vp)
{   static double last = -1; static unsigned s = 0x51a2e; static float acc[64]; double now = WxSeconds(), dt = last < 0 ? 0 : now - last; int kf, k, sd, test;
    static int off = -1; if (off < 0) off = getenv("RR_NOFLARES") != NULL;
    last = now; if (off || dt <= 0 || dt > 0.1 || !g_w3c.n || !g_w3c.piece) return;
    test = getenv("RR_FLARETEST") != NULL;
    kf = test ? (int)vp + W3_FLAREK / 2 : g_posFin && g_posFin[0] > 0 ? g_posFin[0] >> 8 : g_posFin && g_posFin[5] > 0 ? g_posFin[5] >> 8 : -1;   /* (no race finish of its own: a level 5 race, whose finish is the course's last - its level 5 marker, once laid) */
    {   static int said = -2; if (kf != said && !test) { said = kf; LOG("world3d: finish flares before piece %d", kf); } }
    if (kf < 0 || kf >= g_w3c.n || vp < kf - W3_FLAREK - W3_FLARENEAR || vp > kf + 1) return;
    {   /* fireworks over the finish line (user, 2026-12-02 "... much larger and higher"): a burst every 0.3 .. 0.7 s, 3500 .. 5500 over the line, somewhere across the road -
           a sphere of sparks in one colour (of six), a flash at its heart */
        static double next = 0; static const float fc[6][3] = { { 1, 0.3f, 0.3f }, { 0.4f, 1, 0.4f }, { 0.4f, 0.6f, 1 }, { 1, 0.85f, 0.3f }, { 1, 0.4f, 1 }, { 0.9f, 0.95f, 1 } };
        if (now >= next && kf - vp < W3_FLARENEAR && g_blN < BL_N - 400) { float P[3]; int i, c = (int)(GfRnd(&s) * 6) % 6; W3Drop *d;
            next = now + 0.3 + 0.4 * GfRnd(&s);
            C3_PointF(&g_w3c, W3Fr(), kf + 0.5 + (GfRnd(&s) - 0.5) * 4, (GfRnd(&s) - 0.5) * 2400, 3500 + 2000 * GfRnd(&s), P);
            d = &g_bl[g_blN++]; d->p[0] = P[0]; d->p[1] = P[1]; d->p[2] = P[2]; d->v[0] = d->v[1] = d->v[2] = 0; d->max = d->life = 0.12f; d->size = 700; d->water = 7;
            d->col[0] = fc[c][0]; d->col[1] = fc[c][1]; d->col[2] = fc[c][2];
            for (i = 0; i < 130 && g_blN < BL_N; i++) { W3Drop *e = &g_bl[g_blN++]; float z = GfRnd(&s) * 2 - 1, a = GfRnd(&s) * 6.2832f, r = sqrtf(1 - z * z), sp = 700 + 250 * GfRnd(&s);
                e->p[0] = P[0]; e->p[1] = P[1]; e->p[2] = P[2]; e->v[0] = r * cosf(a) * sp; e->v[1] = z * sp; e->v[2] = r * sinf(a) * sp;
                e->max = e->life = 1.1f + 0.6f * GfRnd(&s); e->size = 16 + 8 * GfRnd(&s); e->water = 6;
                e->col[0] = fc[c][0]; e->col[1] = fc[c][1]; e->col[2] = fc[c][2]; } } }
    for (k = (int)floor(vp); k <= kf && k < vp + W3_FLARENEAR; k++) {
        const RoadSection *s0; if (k < 0 || k < kf - W3_FLAREK || (kf - k) % 2) continue;   /* (a post every other piece) */
        s0 = &g_w3c.piece[k].halfA;
        for (sd = 0; sd < 2; sd++) { float P[3]; int kind = ((kf - k) / 3 + sd) & 1, slot = ((k / 3) * 2 + sd) & 63, n, i; double u = sd ? s0->laneEdgeR + 170 : s0->laneEdgeL - 170, near1 = 1 - (k - vp) / W3_FLARENEAR;
            if (g_blN >= BL_N - 200) return;   /* (room for blood / spray first) */
            C3_PointF(&g_w3c, W3Fr(), k + 0.5, u, kind ? 30 : 110, P);
            if (!kind) {   /* a road flare: its glow each frame (flickering), sparks, smoke */
                W3Drop *d = &g_bl[g_blN++]; float fl = 0.75f + 0.25f * GfRnd(&s);
                d->p[0] = P[0]; d->p[1] = P[1]; d->p[2] = P[2]; d->v[0] = d->v[1] = d->v[2] = 0; d->max = d->life = 0.03f; d->size = 170 * fl; d->water = 7;
                d->col[0] = 1.0f; d->col[1] = 0.20f + 0.12f * fl; d->col[2] = 0.08f;
                acc[slot] += (float)(dt * 160); n = (int)acc[slot]; acc[slot] -= n;
                for (i = 0; i < n && g_blN < BL_N; i++) { W3Drop *e = &g_bl[g_blN++]; float a = GfRnd(&s) * 6.2832f, sp = 60 + 140 * GfRnd(&s);
                    e->p[0] = P[0]; e->p[1] = P[1] - 8; e->p[2] = P[2]; e->v[0] = cosf(a) * sp * 1.8f; e->v[2] = sinf(a) * sp * 1.8f; e->v[1] = 300 + 700 * GfRnd(&s);
                    e->max = e->life = 0.45f + 0.5f * GfRnd(&s); e->size = 9.0f + 6.0f * GfRnd(&s); e->water = 6; e->col[0] = 1.0f; e->col[1] = 0.45f + 0.3f * GfRnd(&s); e->col[2] = 0.25f; }
                if (GfRnd(&s) < dt * 6 && g_blN < BL_N) { W3Drop *e = &g_bl[g_blN++];   /* (a wisp of red-lit smoke) */
                    e->p[0] = P[0]; e->p[1] = P[1] + 20; e->p[2] = P[2]; e->v[0] = (GfRnd(&s) - 0.5f) * 30; e->v[2] = (GfRnd(&s) - 0.5f) * 30; e->v[1] = 90 + 60 * GfRnd(&s);
                    e->max = e->life = 1.6f + 0.8f * GfRnd(&s); e->size = 45 + 25 * GfRnd(&s); e->water = 8; e->col[0] = 0.75f; e->col[1] = 0.55f; e->col[2] = 0.52f; } }
            else {   /* a sparkler fountain: gold sparks up in a cone, falling; a little white glow at its foot */
                W3Drop *d = &g_bl[g_blN++];
                d->p[0] = P[0]; d->p[1] = P[1]; d->p[2] = P[2]; d->v[0] = d->v[1] = d->v[2] = 0; d->max = d->life = 0.03f; d->size = 120 + 30 * GfRnd(&s); d->water = 7;
                d->col[0] = 1.0f; d->col[1] = 0.85f; d->col[2] = 0.55f;
                acc[slot] += (float)(dt * (140 + 260 * near1 * near1)); n = (int)acc[slot]; acc[slot] -= n;
                for (i = 0; i < n && g_blN < BL_N; i++) { W3Drop *e = &g_bl[g_blN++]; float a = GfRnd(&s) * 6.2832f, sp = 80 + 260 * GfRnd(&s), w = GfRnd(&s);
                    e->p[0] = P[0]; e->p[1] = P[1]; e->p[2] = P[2]; e->v[0] = cosf(a) * sp; e->v[2] = sinf(a) * sp; e->v[1] = 1500 + 1100 * GfRnd(&s);
                    e->max = e->life = 1.0f + 0.7f * GfRnd(&s); e->size = 10.0f + 7.0f * GfRnd(&s); e->water = 6;
                    e->col[0] = 1.0f; e->col[1] = 0.72f + 0.25f * w; e->col[2] = 0.30f + 0.5f * w * w; } } } } }
/* chimney smoke (user, 2026-12-02 "can you do smoke out of the chimney please in the industrial area"): every factory stack (C3_Smoke, W3SmokeAdd) within 90 pieces of the
   eye puffs 5 times a second - grey puffs rising, slowing, swelling, carried off by one breeze, gone in 6 .. 8 s.  Drawn in the world pass (W3Draw's extras): billboards
   of a soft cloudy picture, blended, tested against the world's depth (a building in front hides them), lit as the world is (dark at night).  Test switch RR_NOSMOKE=1: none */
#define W3_PUFFN 1500
typedef struct W3Puff { float p[3], v[3], life, max, size, g; } W3Puff;
static W3Puff g_w3puff[W3_PUFFN]; static int g_w3npuff;
static int g_w3puffTex = -1, g_w3puffGen = -1;
static int W3PuffTex(void)   /* the puff: white, a soft round edge, cloudy inside (value noise, 3 octaves) */
{   if (g_w3puffGen != g_w3texGen) { static unsigned px[64 * 64]; int x, y, o;
        for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) { float dx = (x + 0.5f) / 32 - 1, dy = (y + 0.5f) / 32 - 1, d = dx * dx + dy * dy, n = 0, amp = 0.5f, a;
            for (o = 0; o < 3; o++) { int c = 4 << o, gx = x * c / 64, gy = y * c / 64; float fx = (float)(x * c % 64) / 64, fy = (float)(y * c % 64) / 64, v00, v10, v01, v11;
#define W3_PH(i, j) ((float)((((unsigned)((i) * 73856093) ^ (unsigned)((j) * 19349663) ^ (unsigned)(o * 83492791)) * 2654435761u) >> 24) / 255.0f)
                v00 = W3_PH(gx, gy); v10 = W3_PH(gx + 1, gy); v01 = W3_PH(gx, gy + 1); v11 = W3_PH(gx + 1, gy + 1);
#undef W3_PH
                fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
                n += amp * ((v00 * (1 - fx) + v10 * fx) * (1 - fy) + (v01 * (1 - fx) + v11 * fx) * fy); amp *= 0.5f; }
            a = d < 1 ? (float)sqrt(1 - d) * (1 - d) * (0.7f + 0.9f * n) : 0; if (a > 1) a = 1;
            px[y * 64 + x] = ((unsigned)(a * 255) << 24) | 0xFFFFFFu; }
        g_w3puffTex = R3_Texture(&g_w3r, px, 64, 64); g_w3puffGen = g_w3texGen; }
    return g_w3puffTex; }
static int W3Smoke(R3Vert *v, int cap, const float *eye)   /* this frame's puffs: new ones out of the stacks near the eye, all moved on; their billboards into v (returns the vertices) */
{   static double last = -1; static unsigned s = 0x5e0c3; static const int o6[6] = { 0, 3, 1, 1, 3, 2 }; double now = WxSeconds(); float dt = last < 0 ? 0 : (float)(now - last), R = (float)(90 * W3_L); int i, j, nv = 0;
    static int off = -1; if (off < 0) off = getenv("RR_NOSMOKE") != NULL;
    last = now; if (off) return 0;
    if (dt > 0.1f) dt = 0.1f;
    if (dt > 0) for (i = 0; i < g_w3nsmk; i++) { W3Smk *m = &g_w3smk[i]; int n;
        float dx = m->p[0] - eye[0], dz = m->p[2] - eye[2]; if (dx * dx + dz * dz > R * R) continue;   /* (within 90 pieces of the eye, any way) */
        m->acc += dt * 7; n = (int)m->acc; m->acc -= n;
        for (j = 0; j < n && g_w3npuff < W3_PUFFN; j++) { W3Puff *e = &g_w3puff[g_w3npuff++];
            e->p[0] = m->p[0] + (GfRnd(&s) - 0.5f) * 40; e->p[1] = m->p[1]; e->p[2] = m->p[2] + (GfRnd(&s) - 0.5f) * 40;
            e->v[0] = 110 + 40 * GfRnd(&s); e->v[1] = 240 + 80 * GfRnd(&s); e->v[2] = 45 + 30 * GfRnd(&s);
            e->max = e->life = 6.0f + 2.0f * GfRnd(&s); e->size = 110 + 30 * GfRnd(&s); e->g = 0.66f + 0.12f * GfRnd(&s); } }   /* (light grey) */
    for (i = 0; i < g_w3npuff; i++) { W3Puff *e = &g_w3puff[i]; float a, t, hs; unsigned col;
        e->life -= dt; if (e->life <= 0) { g_w3puff[i--] = g_w3puff[--g_w3npuff]; continue; }
        e->v[1] *= 1 - 0.3f * dt; e->size += 170 * dt;   /* (the rise slows, the breeze keeps it moving, it swells) */
        e->p[0] += e->v[0] * dt; e->p[1] += e->v[1] * dt; e->p[2] += e->v[2] * dt;
        if (nv + 6 > cap) continue;
        a = e->life / e->max; t = 1 - a; a = 0.95f * (t < 0.06f ? t / 0.06f : a * a * (3 - 2 * a));   /* (in quickly, thinning out as it goes) */
        { float l = 1 - 0.75f * WxDark(); col = W3Rgba(e->g * l, e->g * l, e->g * 1.03f * l, a); } hs = e->size;   /* (the lens pass: not lit by the world - darkened at night here) */
        for (j = 0; j < 6; j++) { int q = o6[j]; R3Vert *o = &v[nv++];
            o->x = e->p[0]; o->y = e->p[1]; o->z = e->p[2]; o->rgba = col; o->tex = 0;
            o->ox = (q == 0 || q == 3) ? -hs : hs; o->oy = q < 2 ? -hs : hs;
            o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 1.0f : 0.0f; } }
    return nv; }
/* the finish's flares, sparklers and fireworks in the world (user, 2026-12-03 "the flares and fireworks are appearing in front of the cliffs which it shouldnt. its not respect the
   z-index"): their particles (W3Drop kinds 6 spark, 7 glow - drawn added, W3GlowTex - and 8 smoke, the puff) billboards in the world pass, tested against its depth: a cliff or a
   building in front hides them.  W3Blood moves them and no longer draws them over the picture.  smoke: 0 the sparks and glows, 1 the smoke; never under ~1.5 pixels across */
static int W3FlareGeo(R3Vert *v, int cap, const float *eye, const float *fwd, int smoke)
{   static const int o6[6] = { 0, 3, 1, 1, 3, 2 }; double F = W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1); int i, j, nv = 0;
    for (i = 0; i < g_blN; i++) { const W3Drop *d = &g_bl[i]; float z, hs, a, r, g, b, al; unsigned col;
        if (smoke ? (d->water != 8 && d->water != 9 && d->water != 11) : (d->water != 6 && d->water != 7)) continue;
        if (nv + 6 > cap) break;
        z = (d->p[0] - eye[0]) * fwd[0] + (d->p[2] - eye[2]) * fwd[2]; if (z < 40) continue;
        a = d->life / d->max; hs = d->size * (d->water == 6 ? 0.9f : d->water == 7 ? 1.4f : 1.0f);
        if (hs < z * 1.5f / (float)F) hs = z * 1.5f / (float)F;   /* (a far spark still a dot) */
        if (d->water == 6) { r = d->col[0]; g = d->col[1]; b = d->col[2]; al = 0.95f * (a < 0.4f ? a / 0.4f : 1); }
        else if (d->water == 7) { r = d->col[0]; g = d->col[1]; b = d->col[2]; al = 0.85f; }
        else { float l = 1 - (d->water == 11 ? 0.80f : 0.5f) * WxDark(); r = d->col[0] * l; g = d->col[1] * l; b = d->col[2] * l; if (d->water == 11) b *= 1 + 0.35f * WxDark(); al = (d->water == 9 ? 0.16f : d->water == 11 ? (d->size > 118 ? 0.34f : 0.62f) : 0.22f) * a * (a > 0.8f ? (1 - a) / 0.2f : 1); }
        col = W3Rgba(r, g, b, al);
        for (j = 0; j < 6; j++) { int q = o6[j]; R3Vert *o = &v[nv++];
            o->x = d->p[0]; o->y = d->p[1]; o->z = d->p[2]; o->rgba = col; o->tex = 0;
            o->ox = (q == 0 || q == 3) ? -hs : hs; o->oy = q < 2 ? -hs : hs;
            o->u = (q == 0 || q == 3) ? 0.0f : 1.0f; o->v = q < 2 ? 1.0f : 0.0f; } }
    return nv; }
static void W3Blood(int fw, int fh)
{   static double last = -1; static SDL_Vertex v[BL_N * 4]; static int ix[BL_N * 6]; double now = WxSeconds(); float dt = last < 0 ? 0 : (float)(now - last), F, cx, hy; int i, n = 0;
    (void)fw; (void)fh; last = now;
    if (!g_w3On) return;
    if (g_spkN) W3ScreenSparks(dt > 0.1f ? 0.1f : dt);   /* (a blow blocked / parried: sparks on the screen, above) */
    if (!g_blN) { if (g_bsN) W3ScreenBlood(dt > 0.1f ? 0.1f : dt); return; }   /* (blood on the screen: below) */
    if (dt > 0.1f) dt = 0.1f;
    F = (float)(W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1)); cx = (float)g_w3cam.centreX; hy = (float)g_w3cam.horizonY;
    for (i = 0; i < g_blN; i++) {
        W3Drop *d = &g_bl[i]; float r[3], z, x, y, a, s; int q;
        d->life -= dt; if (d->life <= 0) { g_bl[i--] = g_bl[--g_blN]; continue; }
        d->v[1] -= (d->water == 6 ? 1500 : d->water == 7 ? 0 : d->water == 8 ? -20 : d->water == 9 ? -4 : d->water == 11 ? 1100 : d->water >= 4 ? (d->water == 5 ? 40 : 260) : 2600) * dt;   /* (sparks fall slower than drops; a glow stays; smoke rises) */
        if (d->water == 4 || d->water == 10 || d->water == 5 || d->water == 8 || d->water == 9) { float dg = d->water == 10 ? 1 - 0.9f * dt : 1 - 2.5f * dt; d->v[0] *= dg; d->v[2] *= dg; d->size += (d->water == 5 ? 30 : d->water == 9 ? 5 : d->water == 8 ? 26 : 18) * dt; }   /* (dust, smoke: hangs, slows, spreads) */
        if (d->water == 6) { d->v[0] *= 1 - 1.2f * dt; d->v[2] *= 1 - 1.2f * dt; }
        if (d->water == 0) { d->v[0] += d->col[0] * dt; d->v[2] += d->col[2] * dt; }   /* (blood: the wind of the ride carries it back, W3BloodSpawn) */
        d->p[0] += d->v[0] * dt; d->p[1] += d->v[1] * dt; d->p[2] += d->v[2] * dt;
        if (d->water == 11) d->size += 62 * dt;   /* (spray: spreads) */
        if ((d->water >= 6 && d->water <= 9) || d->water == 11) continue;   /* (the finish's flares, sparklers, fireworks: drawn in the world - W3FlareGeo) */
        r[0] = d->p[0] - g_w3eye[0]; r[1] = d->p[1] - g_w3eye[1]; r[2] = d->p[2] - g_w3eye[2];
        z = r[0] * g_w3fw[0] + r[2] * g_w3fw[2]; if (z < 40) continue;
        x = cx + F * (r[0] * g_w3rt[0] + r[2] * g_w3rt[2]) / z; y = hy - F * r[1] / z; s = F * d->size / z; if (s < 0.6f) s = 0.6f; if (s > (d->water >= 4 && d->water != 6 ? 70 : 9)) s = d->water >= 4 && d->water != 6 ? 70.0f : 9.0f;
        if (x < g_gpuClip[0] - 80 || x > g_gpuClip[2] + 80 || y < g_gpuClip[1] - 80 || y > g_gpuClip[3] + 80) continue;   /* (off the 3D view: not drawn, still moving) */
        a = d->life / d->max;
        if (d->water == 1 || d->water == 6 || (d->water == 0 && d->col[1] > 0)) {   /* a water drop (a spark: gold; blood's spray: red) - a short streak along its flight (where it was ~35 ms ago -> now): spray, not blobs */
            float t2[3], z2, x2, y2, dx, dy, l, nx, ny; int c2;
            if (d->water == 0 && s > 1.6f) s = 1.6f;   /* (blood's spray: specks, never blobs) */
            { float sl = d->water == 6 ? 0.06f : d->water == 0 ? 0.006f : 0.035f; t2[0] = r[0] - d->v[0] * sl; t2[1] = r[1] - d->v[1] * sl; t2[2] = r[2] - d->v[2] * sl; }
            z2 = t2[0] * g_w3fw[0] + t2[2] * g_w3fw[2]; if (z2 < 40) z2 = 40;
            x2 = cx + F * (t2[0] * g_w3rt[0] + t2[2] * g_w3rt[2]) / z2; y2 = hy - F * t2[1] / z2;
            dx = x - x2; dy = y - y2; l = sqrtf(dx * dx + dy * dy); if (l < 0.5f) { dx = 0; dy = 0.5f; l = 0.5f; }
            if (d->water == 0 && l > 2.5f + 2 * s) { float k = (2.5f + 2 * s) / l; dx *= k; dy *= k; l *= k; x2 = x - dx; y2 = y - dy; }   /* (near the camera a drop's flight is long on the screen: a short fleck, not a needle) */
            nx = -dy / l * s * 0.5f; ny = dx / l * s * 0.5f;
            for (c2 = 0; c2 < 4; c2++) { SDL_Vertex *o = &v[n * 4 + c2]; float px2 = (c2 & 2) ? x : x2, py2 = (c2 & 2) ? y : y2, lw = 0.85f * (1 - 0.7f * WxDark());
                o->position.x = px2 + ((c2 & 1) ? nx : -nx); o->position.y = py2 + ((c2 & 1) ? ny : -ny);
                if (d->water == 6) { o->color.r = d->col[0]; o->color.g = d->col[1]; o->color.b = d->col[2]; o->color.a = 0.95f * (a < 0.4f ? a / 0.4f : 1); }
                else if (d->water == 0) { o->color.r = 0.66f * (1 - 0.55f * WxDark()); o->color.g = 0.02f; o->color.b = 0.03f; o->color.a = 0.95f * (a < 0.4f ? a / 0.4f : 1); } else { o->color.r = lw * 0.88f; o->color.g = lw * 0.93f; o->color.b = lw; o->color.a = 0.45f * a; } o->tex_coord.x = (c2 & 1) ? 1.0f : 0.0f; o->tex_coord.y = (c2 & 2) ? 0.75f : 0.25f; } }
        else
        for (q = 0; q < 4; q++) { SDL_Vertex *o = &v[n * 4 + q]; o->position.x = x + ((q & 1) ? s : -s); o->position.y = y + ((q & 2) ? s * 1.3f : -s * 0.7f);
            if (d->water == 7) { o->color.r = d->col[0]; o->color.g = d->col[1]; o->color.b = d->col[2]; o->color.a = 0.85f; }   /* (a flare's glow: as bright at night) */
            else if (d->water == 8) { float l = 1 - 0.5f * WxDark(); o->color.r = d->col[0] * l; o->color.g = d->col[1] * l; o->color.b = d->col[2] * l; o->color.a = 0.22f * a * (a > 0.8f ? (1 - a) / 0.2f : 1); }   /* (smoke) */
            else if (d->water >= 2) { float l = 1 - 0.6f * WxDark(); o->color.r = d->col[0] * l; o->color.g = d->col[1] * l; o->color.b = d->col[2] * l; o->color.a = d->water == 5 ? 0.34f * a * (a > 0.85f ? (1 - a) / 0.15f : 1) : d->water == 4 ? 0.30f * a : d->water == 10 ? 0.50f * a : (d->water == 2 ? 0.95f : 0.85f) * (a < 0.3f ? a / 0.3f : 1); }   /* (dirt / grass: solid till the end) */
            else if (d->water) { float l = 0.85f * (1 - 0.7f * WxDark()); o->color.r = l * 0.88f; o->color.g = l * 0.93f; o->color.b = l; o->color.a = 0.5f * a; } else { o->color.r = 0.62f * (1 - 0.55f * WxDark()); o->color.g = 0.02f; o->color.b = 0.02f; o->color.a = 0.9f * a; } o->tex_coord.x = (q & 1) ? 1.0f : 0.0f; o->tex_coord.y = (q & 2) ? 1.0f : 0.0f; }
        ix[n * 6] = n * 4; ix[n * 6 + 1] = n * 4 + 1; ix[n * 6 + 2] = n * 4 + 2; ix[n * 6 + 3] = n * 4 + 1; ix[n * 6 + 4] = n * 4 + 3; ix[n * 6 + 5] = n * 4 + 2; n++; }
    if (n) { SDL_Rect vr; vr.x = g_gpuClip[0]; vr.y = g_gpuClip[1]; vr.w = g_gpuClip[2] - g_gpuClip[0]; vr.h = g_gpuClip[3] - g_gpuClip[1] + 1; SDL_SetRenderClipRect(g_ren, &vr);
        if (!g_wxGlow) WxGlowMake();
        if (g_wxGlow) { SDL_SetTextureBlendMode(g_wxGlow, SDL_BLENDMODE_BLEND); SDL_SetTextureColorModFloat(g_wxGlow, 1, 1, 1); SDL_SetTextureAlphaModFloat(g_wxGlow, 1); }
        SDL_RenderGeometry(g_ren, g_wxGlow, v, n * 4, ix, n * 6); SDL_SetRenderClipRect(g_ren, NULL); }
    if (g_bsN) W3ScreenBlood(dt); }   /* the splats on the screen, over the droplets */

/* the road's heading at piece position vp of the road the view follows (W3Fr) - a smooth turn through the pieces' headings (Catmull-Rom): straight from one
   to the next, the turn's rate stepped at every piece and the player's bike, standing on the road ahead, slid against it (user, 2026-11-19 "the player bike ...
   wobbles around abit, or looks like its stepping").  The view (W3Draw) and the sky's panorama (hdsky.inc HsSkyX) */
static double W3RoadHeading(double vp)
{   int kk = (int)floor(vp); double fr = vp - kk, th0, th1, hm, hp, m0, m1, f2, f3; const C3Frame *F = W3Fr();
    if (kk < 0) kk = 0; if (kk >= g_w3c.n) kk = g_w3c.n - 1;
    f2 = fr * fr; f3 = f2 * fr;
    th0 = F[kk].heading; th1 = F[kk + 1].heading; hm = kk > 0 ? F[kk - 1].heading : th0; hp = kk + 2 <= g_w3c.n ? F[kk + 2].heading : th1;
    while (th1 - th0 > 3.14159265358979) th1 -= 6.28318530717959; while (th1 - th0 < -3.14159265358979) th1 += 6.28318530717959;
    while (hm - th0 > 3.14159265358979) hm -= 6.28318530717959; while (hm - th0 < -3.14159265358979) hm += 6.28318530717959;
    while (hp - th1 > 3.14159265358979) hp -= 6.28318530717959; while (hp - th1 < -3.14159265358979) hp += 6.28318530717959;
    m0 = (th1 - hm) * 0.5; m1 = (hp - th0) * 0.5;
    return (2 * f3 - 3 * f2 + 1) * th0 + (f3 - 2 * f2 + fr) * m0 + (-2 * f3 + 3 * f2) * th1 + (f3 - f2) * m1; }

/* draw the world for frame size w x h into the window rect r (GpuCompose, after the background) */
/* the taser's lightning (user 2026-12-22): for a second and a half after a hit it crackles over the rider hit (RrCourseProgress.taserHitId), and while the player's arm
   is still out two bolts run to him from the taser's prongs.  W3TaserFind: where both are on the picture this frame; W3TaserBolt: drawn over the world */
static float g_wpTzDir = -1;   /* the arm that fires is out to the left (-1) or the right (1) */
static int g_wpTzSpr = -1;   /* the taser's prong among this frame's pictures (g_w3s; weapons.inc WpTaserOverlay): the lightning starts there; -1 not out */
static struct { int on, hand; float hx, hy, x0, y0, x1, y1; } g_tzB;
/* a ninja star in the air (RrCourseProgress.starAge ..., user 2026-12-22): from the hand that threw it straight out to the side, level, until it hits somebody or its reach ends - spinning, drawn over the world as the
   shop's picture (data\mod\shop\ninja_star.png); a burst of sparks where it lands.  The race's ticks are 33 ms: between them the clock carries it on */
static float g_wpMzUp;   /* how far up the gun points now (radians: its kick - weapons.inc) */
static int g_wpMzFwd;    /* the gun points ahead, away from us */
static struct { int on, box, lost; float hx, hy, tx, ty, bh, dir, ph, mx, my; } g_stB;   /* (ph: the player's own height on the picture, bh the target's - how much farther away he is) */   /* (mx, my: the muzzle now, the arm driven back - hx, hy where the shot left) */   /* px: the picture's pixels for 0x1000 across the road at the player's bike (measured: 15.6 of a height of 480) */
static int W3ShotEnd(void) { return g_cmProg.ranged == RRA_FLARE ? 32 : 8; }   /* how long its burst shows (race ticks; the flare burns on him for a second) */
static void W3SoftDisk(float x, float y, float rad, SDL_FColor c)   /* bright in the middle, gone at the rim */
{   SDL_Vertex v[25]; int ix[72], i; SDL_FColor o = c; o.a = 0; memset(v, 0, sizeof v); v[0].position.x = x; v[0].position.y = y; v[0].color = c;
    for (i = 0; i < 24; i++) { v[i + 1].position.x = x + cosf(i * 0.261799f) * rad; v[i + 1].position.y = y + sinf(i * 0.261799f) * rad; v[i + 1].color = o; ix[i * 3] = 0; ix[i * 3 + 1] = i + 1; ix[i * 3 + 2] = (i + 1) % 24 + 1; }
    SDL_RenderGeometry(g_ren, NULL, v, 25, ix, 72); }
static void W3StarFind(int w, int h, int hand, float hx, float hy)
{   static int last = -1; float x0, y0, x1, y1; int a = g_cmHaveProg ? g_cmProg.starAge : -1;
    if (a < 0 || a > g_cmProg.starFly + W3ShotEnd()) { g_stB.on = 0; last = -1; return; }
    if (last < 0 || a < last) { g_stB.hx = hand ? hx : w * 0.5f; g_stB.hy = hand ? hy : h * 0.55f; g_stB.box = 0; g_stB.dir = g_wpTzDir; g_stB.ph = g_stB.bh = h * 0.22f; g_stB.tx = g_stB.hx + g_stB.dir * w * 0.4f; g_stB.ty = g_stB.hy; { int j; for (j = 0; j < g_w3ns; j++) if (g_w3s[j].tx && g_w3s[j].kind == RRO_PLAYER && !W3IsGameShadow(&g_w3s[j]) && W3SprBox(g_w3s[j].id, &x0, &y0, &x1, &y1)) { if (y1 - y0 > 4) g_stB.ph = g_stB.bh = y1 - y0; break; } } g_stB.mx = g_stB.hx; g_stB.my = g_stB.hy; }
    if (g_cmProg.ranged == RRA_UZI && !g_stB.box && g_wpMzFwd) { g_stB.tx = g_stB.hx; g_stB.ty = g_stB.hy - h * 0.06f; g_stB.bh = g_stB.ph * 0.15f; }   /* (at nobody, the arm ahead: away down the road) */
    if (hand) { g_stB.mx = hx; g_stB.my = hy; }
    last = a; g_stB.on = 1; g_stB.lost++;
    if (g_cmProg.starId && W3SprBox(g_cmProg.starId, &x0, &y0, &x1, &y1)) {   /* (aimed at him: it bursts on his back) */
        g_stB.box = 1; g_stB.lost = 0; g_stB.tx = (x0 + x1) / 2; g_stB.ty = y0 + (y1 - y0) * 0.30f; g_stB.bh = y1 - y0; } }
/* where on the picture the shot is p race ticks after it left (user 2026-12-24: it goes to the one it was aimed at, beside him or ahead): evenly along its way in the world, so by the
   target's distance slower and smaller on the picture the farther ahead he is; the size against the player's own, 1 = as near */
static float W3ShotAt(float p, float *x, float *y)
{   float u = p / (g_cmProg.starFly > 0 ? g_cmProg.starFly : 1), R = g_stB.bh > 1 ? g_stB.ph / g_stB.bh : 1, den, q; if (u < 0) u = 0; if (u > 1) u = 1; if (R < 0.5f) R = 0.5f; if (R > 12) R = 12;
    den = 1 - u + u * R; q = u * R / den; *x = g_stB.hx + (g_stB.tx - g_stB.hx) * q; *y = g_stB.hy + (g_stB.ty - g_stB.hy) * q; return 1 / den; }
static float W3ShotP(void)   /* race ticks since the shot, a tick behind the race and smooth between its ticks (from where it was to where it is); -1 none */
{   static int la = -1; static DWORD lt; DWORD now = GetTickCount(); float fa;
    if (!g_stB.on) { la = -1; return -1; }
    if (g_cmProg.starAge != la) { la = g_cmProg.starAge; lt = now; }
    fa = (now - lt) / 33.0f; if (fa > 1) fa = 1; return la + fa - 1; }
/* the flare gun's flare burns like a real one (user 2026-12-23): how bright it is p race ticks after the shot (0 out, 1 burning, over 1 as it bursts on somebody; flickering), and where on the picture.
   It hits: it burns on him for a second; it hits nobody: at the end of its reach it sinks and dies */
static float W3FlareAt(float p, float *x, float *y)
{   float q = p - g_cmProg.starFly, a = 1, fl; unsigned s = (unsigned)g_gpuFrame * 2654435761u + 91;
    W3ShotAt(q > 0 ? (float)g_cmProg.starFly : p, x, y);
    if (p < 0) return 0;
    if (q > 0 && g_stB.box) { *x = g_stB.tx; *y = g_stB.ty; a = 1 + 0.7f * expf(-q / 3); if (q > 20) a *= 1 - (q - 20) / 11; if (g_stB.lost > 6) a *= 1 - (g_stB.lost - 6) / 10.0f; }
    else if (q > 0) { a = 1 - q / 14; *y += g_stB.bh * 0.004f * q * q; }
    fl = 0.86f + 0.14f * GfRnd(&s) + 0.08f * sinf(p * 2.3f); return a > 0 ? a * fl : 0; }
static float W3FlareLight(const R3Frame *f, float *pt)   /* the light it throws on the world: how bright, pt where (0: none) */
{   float p, x, y, a, u; double d = 0, d1 = 0; int j; if (!g_cmHaveProg || g_cmProg.ranged != RRA_FLARE || (p = W3ShotP()) < 0 || (a = W3FlareAt(p, &x, &y)) <= 0) return 0;
    for (j = 0; j < g_w3ns; j++) if (g_w3s[j].tx && !W3IsGameShadow(&g_w3s[j]) && (p > g_cmProg.starFly && g_stB.box ? g_w3s[j].id == g_cmProg.starId : g_w3s[j].kind == RRO_PLAYER)) { d = g_w3s[j].dObj; break; }
    if (d < 30) return 0;
    if (p <= g_cmProg.starFly && g_stB.box) { for (j = 0; j < g_w3ns; j++) if (g_w3s[j].tx && g_w3s[j].id == g_cmProg.starId && !W3IsGameShadow(&g_w3s[j])) { d1 = g_w3s[j].dObj; break; }   /* (on its way: as far as it has come) */
        u = p / (g_cmProg.starFly > 0 ? g_cmProg.starFly : 1); if (d1 > 30) d += (d1 - d) * u; }
    W3Unproj(f, x, y, d, pt); return a; }
static void WxSpot(float x, float y, float r, float cr, float cg, float cb, float a, SDL_BlendMode m); static void WxGlowMake(void);   /* weather.inc */
static void W3Ray(float x, float y, float an, float len, float wd, SDL_FColor c)   /* a spike of light: bright at (x, y), gone at its tip */
{   SDL_Vertex v[3]; static const int ix[3] = { 0, 1, 2 }; float cx = cosf(an), sy = sinf(an); memset(v, 0, sizeof v);
    v[0].position.x = x - sy * wd; v[0].position.y = y + cx * wd; v[1].position.x = x + sy * wd; v[1].position.y = y - cx * wd; v[2].position.x = x + cx * len; v[2].position.y = y + sy * len;
    v[0].color = v[1].color = v[2].color = c; v[2].color.a = 0; SDL_RenderGeometry(g_ren, NULL, v, 3, ix, 3); }
/* a gun's muzzle flash (user 2026-12-23 "also make a muzzle flash"): a tongue of flame out of the barrel, shorter ones round it, a white-hot heart, then a wisp of smoke;
   p race ticks after the shot, sz its size */
static int g_mzSil;   /* (an assassin's Uzi: W3AssUzi) */
static void W3Muzzle(const SDL_FRect *r, float k, float p, float sz)
{   float x = r->x + g_stB.mx * k, y = r->y + g_stB.my * k, H = r->h * sz, m, fw = g_wpMzFwd ? -1.5708f : g_stB.dir > 0 ? -g_wpMzUp : 3.14159f + g_wpMzUp;   /* (at the muzzle wherever the kick has it, along the barrel) */ int i; unsigned s = (unsigned)g_gpuFrame * 2654435761u + 17;
   static const float an[6] = { 0, 0.38f, -0.38f, 0.95f, -0.95f, 3.14159f }, ln[6] = { 0.150f, 0.085f, 0.085f, 0.055f, 0.055f, 0.025f };
    if (p < 0 || p > 11) return; if (!g_wxGlow) WxGlowMake();
    if (p > 0.5f) { float a = 1 - p / 11; SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        for (i = 0; i < 4; i++) W3SoftDisk(x + g_stB.dir * H * (0.012f + 0.016f * i) * (1 + p * 0.12f), y - H * (0.004f * p + 0.006f * i), H * (0.010f + 0.003f * p), (SDL_FColor){ 0.78f, 0.77f, 0.75f, 0.20f * a }); }
    int sil = g_cmProg.ranged == RRA_UZI || g_mzSil; if (p >= (sil ? 1.6f : 3)) return;   /* (the Uzi's silencer: a flicker - user 2026-12-26 "much smaller muzzle flash") */
    m = sil ? 0.7f * (1 - p / 1.6f) : p < 1 ? 1 : 1 - (p - 1) / 2;
    WxSpot(x, y, H * 0.24f, 1, 0.45f, 0.12f, 0.75f * m, SDL_BLENDMODE_ADD); WxSpot(x + g_stB.dir * H * 0.03f, y, H * 0.11f, 1, 0.70f, 0.30f, m, SDL_BLENDMODE_ADD);
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_ADD);
    for (i = 0; i < 6; i++) { float l = H * (g_wpMzFwd ? 0.065f : ln[i]) * (0.8f + 0.4f * GfRnd(&s)) * (0.4f + 0.6f * m), a2 = fw + (g_wpMzFwd ? i * 1.0472f : an[i]) + 0.12f * (GfRnd(&s) - 0.5f);
        W3Ray(x, y, a2, l, H * (i ? 0.009f : 0.015f), (SDL_FColor){ 1, 0.58f, 0.16f, 0.95f * m }); W3Ray(x, y, a2, l * 0.6f, H * (i ? 0.004f : 0.008f), (SDL_FColor){ 1, 0.95f, 0.70f, m }); }
    WxSpot(x + g_stB.dir * H * 0.01f, y, H * 0.045f, 1, 1, 0.9f, m, SDL_BLENDMODE_ADD); }
static void W3FlareDraw(const SDL_FRect *r, float k, float p)
{   float x, y, a = W3FlareAt(p, &x, &y), H = r->h, q = p - g_cmProg.starFly, bx, by, bl, ba, sc, big = q > 0 && g_stB.box ? 0.75f : 0.6f;   /* (its size: 1.25 / 1 before - user 2026-12-23 "reduce the overall radius of the flare") */ int i; unsigned s = (unsigned)g_gpuFrame * 2654435761u + 5; SDL_FRect clip; SDL_Rect old, cr; int had;
    if (!g_wxGlow) WxGlowMake();
    sc = W3ShotAt(p, &bx, &by); W3ShotAt(p - 3, &bx, &by); x = r->x + x * k; y = r->y + y * k; bx = r->x + bx * k - x; by = r->y + by * k - y; bl = sqrtf(bx * bx + by * by); ba = atan2f(by, bx);   /* (the way it came: 3 ticks back) */
    big *= 0.35f + 0.65f * sqrtf(sc); clip = *r; cr.x = (int)clip.x; cr.y = (int)clip.y; cr.w = (int)clip.w; cr.h = (int)clip.h;
    had = SDL_RenderClipEnabled(g_ren); if (had) SDL_GetRenderClipRect(g_ren, &old); SDL_SetRenderClipRect(g_ren, &cr);
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    {   int n = q > 0 ? 9 : 7; for (i = n; i >= 1; i--) {   /* its smoke, lit red from inside: behind it in the air, up from where it burns */
            float g = i / (float)n, sx, sy, sr; if (q > 0) { if (q < i * 1.2f) continue; sx = x + sinf(i * 1.7f + p * 0.2f) * H * 0.012f * i; sy = y - H * 0.030f * i; sr = H * (0.022f + 0.008f * i); }
            else { sx = x + bx * g; sy = y + by * g - H * 0.003f * i; sr = H * (0.008f + 0.003f * i) * (0.4f + 0.6f * sc); }
            W3SoftDisk(sx, sy, sr, (SDL_FColor){ 0.85f, 0.42f - 0.1f * g, 0.38f - 0.05f * g, 0.34f * (1 - g * 0.8f) * (a > 1 ? 1 : a) }); } }
    W3Muzzle(r, k, p, 0.85f);
    if (a > 0) {
        float c = a > 1 ? 1 : a;
        SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_ADD); SDL_SetRenderDrawColorFloat(g_ren, 1, 0.10f, 0.05f, 0.02f * a + (a > 1 ? 0.08f * (a - 1) : 0)); SDL_RenderFillRect(g_ren, r);   /* the whole picture reddens */
        if (q <= 0) { float len = bl > r->w * 0.17f ? r->w * 0.17f : bl;   /* the streak behind it */
            W3Ray(x, y, ba, len, H * 0.006f, (SDL_FColor){ 1, 0.25f, 0.15f, 0.9f }); W3Ray(x, y, ba, len * 0.6f, H * 0.0025f, (SDL_FColor){ 1, 0.9f, 0.8f, 1 }); }
        WxSpot(x, y, H * 0.55f * big, 1, 0.08f, 0.04f, 0.50f * c, SDL_BLENDMODE_ADD); WxSpot(x, y, H * 0.26f * big, 1, 0.16f, 0.09f, 0.95f * c, SDL_BLENDMODE_ADD);   /* its glare: a wide red one, a white-hot heart */
        WxSpot(x, y, H * 0.10f * big, 1, 0.50f, 0.34f, c, SDL_BLENDMODE_ADD); WxSpot(x, y, H * 0.045f * big, 1, 1, 0.95f, c, SDL_BLENDMODE_ADD); WxSpot(x, y, H * 0.03f * big, 1, 1, 1, c, SDL_BLENDMODE_ADD);
        for (i = 0; i < 12; i++) { float an = i * 0.5236f + 0.3f * GfRnd(&s), l = H * (0.05f + 0.11f * GfRnd(&s)) * a * big; W3Ray(x, y, an, l, H * 0.0022f, (SDL_FColor){ 1, 0.55f, 0.40f, 0.55f * c }); }   /* flickering spikes */
        W3Ray(x, y, 0, H * 0.34f * a * big, H * 0.0024f, (SDL_FColor){ 1, 0.35f, 0.25f, 0.7f * c }); W3Ray(x, y, 3.14159f, H * 0.34f * a * big, H * 0.0024f, (SDL_FColor){ 1, 0.35f, 0.25f, 0.7f * c });
        for (i = 0; i < 14; i++) {   /* burning drops thrown off it, falling */
            float g = GfRnd(&s), an = GfRnd(&s) * 6.2832f, d = H * 0.10f * g * big, ex = x + cosf(an) * d - (q <= 0 ? g_stB.dir * H * 0.06f * g : 0), ey = y + sinf(an) * d * 0.6f + H * 0.07f * g * g;
            ExQuad(ex, ey, ex + cosf(an) * H * 0.008f, ey + H * 0.010f, H * 0.0028f, (SDL_FColor){ 1, 0.75f, 0.45f, (1 - g) * c }); } }
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); SDL_SetRenderClipRect(g_ren, had ? &old : NULL); }
static void W3StarDraw0(const SDL_FRect *r, int w)
{   DWORD now = GetTickCount(); float k = r->w / (float)w, f, p, fd, x, y, sz, s0; int i, pw, ph; SDL_Texture *t; SDL_FRect q;
    if ((p = W3ShotP(), !g_stB.on)) return;
    f = p / (g_cmProg.starFly > 0 ? g_cmProg.starFly : 1);   /* (a tick behind the race: from where it was to where it is) */
    if (!RraRanged(g_cmProg.ranged)) return;
    fd = g_stB.box ? 1 : (1 - f) * 4; if (fd > 1) fd = 1; if (fd < 0) fd = 0;   /* (its reach ends in the air: it fades) */
    {   static int n = -1; if (n < 0) { const char *e = getenv("RR_TASERDUMP"); n = e ? atoi(e) * 2 : 0; }   /* (RR_TASERDUMP also: the star half way, and landing) */
        { static int st; int s = f > 0.4f && f < 0.8f ? 1 : f >= 1 && g_stB.box ? 2 : 0; if (s && s != st && n > 0) { g_gpuReq = 820 + n; n--; } st = s; } }
    if (g_cmProg.ranged == RRA_FLARE) { if (p >= 0) W3FlareDraw(r, k, p); return; }
    s0 = r->h * 0.085f;
    if (g_cmProg.ranged == RRA_SHOTGUN) {   /* a shell's load of balls, spreading; where they land each a spark */
        static const float sp = 0.13f; float q = f > 1 ? 1 : f, a = f >= 1 ? 1 - (p - g_cmProg.starFly) / (W3ShotEnd() - 1) : 1; if (p < 0 || a <= 0) return;
        SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        for (i = 0; i < 14; i++) { float rd = sqrtf((i + 0.5f) / 14), an = i * 2.39996f + g_stB.hx, dx = cosf(an) * rd, dy = sinf(an) * rd, x2, y2, z, sc, h2 = (f >= 1 ? g_stB.bh : g_stB.ph) * k;
            sc = W3ShotAt(p, &x, &y); if (sc > 1) sc = 1; if (f < 1) h2 *= sc;
            x = r->x + x * k + dx * h2 * sp * (0.25f + 0.75f * q); y = r->y + y * k + dy * h2 * sp * (0.25f + 0.75f * q);
            if (f >= 1) { unsigned s = i * 2654435761u + (unsigned)g_gpuFrame; float l = g_stB.bh * k * 0.05f * (0.5f + GfRnd(&s)); if (!g_stB.box) return; ExQuad(x, y, x + dx * l * (1 + 2 * (1 - a)), y + dy * l * (1 + 2 * (1 - a)), 1.6f, (SDL_FColor){ 1, 0.85f, 0.45f, a }); continue; }
            W3ShotAt(p - 0.7f, &x2, &y2); z = p < 0.7f ? p / 0.7f : 1; { float bx = r->x + x2 * k + dx * h2 * sp * (0.25f + 0.75f * q) * 0.8f, by = r->y + y2 * k + dy * h2 * sp * (0.25f + 0.75f * q) * 0.8f; ExQuad(bx, by, x, y, r->h * 0.0022f, (SDL_FColor){ 0.85f, 0.9f, 1, 0.35f * z * fd }); }
            ExQuad(x - r->h * 0.0018f, y, x + r->h * 0.0018f, y, r->h * 0.0036f, (SDL_FColor){ 0.16f, 0.17f, 0.20f, fd }); ExQuad(x - r->h * 0.0012f, y - r->h * 0.0006f, x + r->h * 0.0006f, y - r->h * 0.0006f, r->h * 0.0014f, (SDL_FColor){ 0.92f, 0.95f, 1, fd }); }
        return; }
    if (f >= 1) {   /* landed: sparks off him for a moment */
        unsigned s = (unsigned)g_gpuFrame * 2654435761u + 5; float a = 1 - (p - g_cmProg.starFly) / (W3ShotEnd() - 1), l = g_stB.bh * k * 0.34f;
        if (!g_stB.box || a <= 0) return;
        SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); x = r->x + g_stB.tx * k; y = r->y + g_stB.ty * k;
        for (i = 0; i < 9; i++) { float an = GfRnd(&s) * 6.2832f, d = l * (0.4f + GfRnd(&s)), c = cosf(an), sn = sinf(an); ExQuad(x + c * d * 0.3f, y + sn * d * 0.3f, x + c * d, y + sn * d, 1.0f, (SDL_FColor){ 1, 0.85f, 0.45f, a }); }
        return; }
    if (g_cmProg.ranged != RRA_STARS) {   /* the others: a spike point first, a steel ball */
        int wp = g_cmProg.ranged, n = 4, tw, two = wp == RRA_UZI; float px = 0, py = 0, fd0 = fd, ox2, oy2;   /* (two: the Uzi's two pellets a shot, one a little over the other and drawing apart) */
        sz = g_stB.ph * k * 0.22f; if (sz < r->h * 0.03f) sz = r->h * 0.03f; if (sz > s0) sz = s0; s0 = sz;
        SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        for (tw = 0; tw <= two; tw++, fd = fd0, px = py = 0) for (i = n; i >= 0; i--) {
            float g = p - i * 0.25f, z = s0, x2, y2, sc2; if (g < 0) continue;
            oy2 = two ? (tw ? 1 : -1) * r->h * (0.004f + 0.002f * g) : 0; ox2 = oy2 * 0.7f;
            sc2 = W3ShotAt(g, &x, &y); W3ShotAt(g + 0.5f, &x2, &y2); if (sc2 > 1) sc2 = 1; z *= 0.25f + 0.75f * sc2; x2 = (x2 - x) * g_stB.dir; y2 = (y2 - y) * g_stB.dir; x = r->x + x * k + ox2; y = r->y + y * k + oy2;
            if (wp == RRA_BEARING || wp == RRA_RIFLE || wp == RRA_UZI) { if (px) ExQuad(px, py, x, y, z * 0.07f, (SDL_FColor){ 0.85f, 0.9f, 1, (0.20f + 0.10f * (n - i)) * fd });
                if (!i && p < 3) { float ox = x - (r->x + g_stB.mx * k), oy = y - (r->y + g_stB.my * k), o = (sqrtf(ox * ox + oy * oy) / (r->h * 0.05f) - 1) / 0.6f; fd *= o < 0 ? 0 : o > 1 ? 1 : o; }   /* (not in the muzzle
                    flash: it is out of the glare before it is seen - user 2026-12-24 "why can i see the ball bearing behind the muzzle flash") */
                if (!i && (t = HudPic("bearing_ball", &pw, &ph)) != NULL) { q.w = q.h = z * 0.12f; if (q.w < r->h * 0.0055f) q.w = q.h = r->h * 0.0055f;   /* (0.30, 0.011 before: user 2026-12-24 "the ball bearing is way too big") */ q.x = x - q.w / 2; q.y = y - q.h / 2; SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, (Uint8)(255 * fd)); SDL_RenderTexture(g_ren, t, NULL, &q); SDL_SetTextureAlphaMod(t, 255); } }
            else if ((t = HudPic("bo_spike", &pw, &ph)) != NULL) {   /* its picture lies point to the left: turned the way it flies */
                q.w = z * 1.2f; if (q.w < r->h * 0.03f) q.w = r->h * 0.03f; q.h = q.w * ph / pw; q.x = x - q.w / 2; q.y = y - q.h / 2;
                SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, (Uint8)((i ? 70 - i * 15 : 255) * fd)); SDL_RenderTextureRotated(g_ren, t, NULL, &q, fabsf(x2) + fabsf(y2) > 0.01f ? atan2f(y2, x2) * 57.29578f : 0, NULL, g_stB.dir > 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE); SDL_SetTextureAlphaMod(t, 255); }
            px = x; py = y; }
        return; }
    if (!(t = HudPic("ninja_star", &pw, &ph))) return;
    sz = g_stB.ph * k * 0.20f; if (sz < r->h * 0.03f) sz = r->h * 0.03f; s0 = sz;   /* (bigger than life: it has to be seen) */ if (sz > s0) sz = s0;
    for (i = 3; i >= 0; i--) {   /* (three fading ghosts behind it) */
        float g = p - i * 0.3f, z = s0; if (g < 0) continue;
        { float sc2 = W3ShotAt(g, &x, &y); if (sc2 > 1) sc2 = 1; z *= 0.25f + 0.75f * sc2; }
        q.w = q.h = z; q.x = r->x + x * k - z / 2; q.y = r->y + y * k - z / 2;
        SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, (Uint8)((i ? 90 - i * 22 : 255) * fd));
        SDL_RenderTextureRotated(g_ren, t, NULL, &q, (now % 240) * 1.5f - i * 25.0f, NULL, SDL_FLIP_NONE); }
    SDL_SetTextureAlphaMod(t, 255); }
/* the long guns' empty shell (user 2026-12-26): red, its brass end, out of the breech as the pump goes back, turning over and falling behind */
static double G3Ms(void);   /* (weapons.inc) */
static struct { float x, y, h, dir; double t; } g_shell; static int g_sgEjSpr = -1, g_sgEjNew; static float g_sgEjDir;   /* (it starts at a speck at the breech among g_w3s: weapons.inc WpGun3D) */
static void W3ShellDraw(const SDL_FRect *r, float k)
{   float a = (float)((G3Ms() - g_shell.t) / 1000), H = g_shell.h * k, x, y, l, wd, an, c, s; if (!g_shell.t || a < 0 || a > 0.6f) return;
    x = r->x + g_shell.x * k + g_shell.dir * H * 0.75f * a; y = r->y + g_shell.y * k - H * 0.95f * a + H * 4.4f * a * a; l = H * 0.034f * (1 + 0.8f * a); wd = l * 0.52f; an = a * 17 * g_shell.dir + 0.6f; c = cosf(an) * l / 2; s = sinf(an) * l / 2;
    { static int n = -1; static double last; if (n < 0) { const char *e = getenv("RR_EJECTDUMP"); n = e ? atoi(e) : 0; } if (n > 0 && G3Ms() - last > 70) { last = G3Ms(); g_gpuReq = 700 + n--; } }   /* (test switch RR_EJECTDUMP=<pictures>: a shell or magazine in the air) */
    if (g_cmProg.ranged == RRA_UZI) { int pw, ph; SDL_Texture *t = HudPic("bb_uzi_mag", &pw, &ph); SDL_FRect q;   /* the empty magazine: down out of the grip and clear of him, turning over slowly */
        if (!t || pw <= 1) return; q.h = H * 0.09f; q.w = q.h * pw / ph; q.x = r->x + g_shell.x * k + g_shell.dir * H * (0.05f + 0.60f * a) - q.w / 2; q.y = r->y + g_shell.y * k + H * (0.05f + 0.25f * a + 2.4f * a * a) - q.h / 2;
        if (q.y > r->y + r->h) return; SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, (Uint8)(a > 0.5f ? 255 * (0.6f - a) * 10 : 255)); SDL_RenderTextureRotated(g_ren, t, NULL, &q, -g_shell.dir * a * 200, NULL, g_shell.dir > 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE); return; }
    if (y > r->y + r->h) return;
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    ExQuad(x - c * 1.08f, y - s * 1.08f, x + c * 1.08f, y + s * 1.08f, wd * 1.25f, (SDL_FColor){ 0.12f, 0.02f, 0.02f, 0.8f }); ExQuad(x - c, y - s, x + c * 0.45f, y + s * 0.45f, wd, g_cmProg.ranged == RRA_RIFLE ? (SDL_FColor){ 0.88f, 0.66f, 0.24f, 1 } : (SDL_FColor){ 0.80f, 0.07f, 0.05f, 1 });   /* (the rifle's: brass, all of it) */
    ExQuad(x + c * 0.45f, y + s * 0.45f, x + c, y + s, wd, (SDL_FColor){ 0.88f, 0.66f, 0.24f, 1 }); }
static void W3StarDraw(const SDL_FRect *r, int w)   /* the shot, then a gun's muzzle flash over it */
{   float k = r->w / (float)w, p; W3StarDraw0(r, w); W3ShellDraw(r, k); p = W3ShotP(); if (!g_stB.on) return;
    if ((g_cmProg.ranged == RRA_BEARING || RraPellet(g_cmProg.ranged)) && p >= 0) { SDL_Rect old, cr; bool had = SDL_RenderClipEnabled(g_ren); cr.x = (int)r->x; cr.y = (int)r->y; cr.w = (int)r->w; cr.h = (int)r->h;
        if (had) SDL_GetRenderClipRect(g_ren, &old); SDL_SetRenderClipRect(g_ren, &cr); W3Muzzle(r, k, p, g_cmProg.ranged == RRA_SHOTGUN ? 1.15f : g_cmProg.ranged == RRA_RIFLE ? 0.80f : g_cmProg.ranged == RRA_UZI ? 0.17f : 0.65f); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); SDL_SetRenderClipRect(g_ren, had ? &old : NULL); } }
static struct { float x0, y0, x1, y1, a; unsigned id; } g_zpB[4]; static int g_zpN;   /* the stunned riders on the picture (RrCourseProgress.zapId) */
static struct { float hx, hy, ex, ey, h, x0, y0, x1, y1; int on, hit; } g_ctB[2];   /* (hx, hy .. ex, ey: his baton, tip to grip; on 2 = he strikes with it) */   /* the police's tasers (RrCourseProgress.copTz*): the hand that holds it, the rider hit */
static struct { float hx, hy, h, tx, ty, ppu; int on; } g_asB[2];   /* the assassins' bo-shurikens (RrCourseProgress.asTh*): the hand, where it goes, pixels per x 0x1000 across */
static int W3TexToScreen(const float *u, const float *v, const float *x, const float *y, float U, float V, float *ox, float *oy);
static int WpTaserPose(int spr, float *fx, float *fy);   /* (weapons.inc) */
static int W3ThrowFist(unsigned id, float *hx, float *hy)   /* where rider id's fist is on the screen in a punch pose (the throw's), 0 = not one: the spike sat at a share of his box - across the
                                                                    helmet, the fist below it (seen 2026-12-24 with the katana's missing poses) */
{   static const struct { int spr; float x, y; } more[] = { { 194, 0.09f, 0.205f }, { 198, 0.87f, 0.135f }, { 179, 0.92f, 0.200f }, { 213, 0.09f, 0.158f }, { 214, 0.25f, 0.040f }, { 215, 0.035f, 0.210f },
        { 216, 0.83f, 0.128f }, { 217, 0.765f, 0.165f }, { 218, 0.59f, 0.083f }, { 219, 0.957f, 0.238f }, { 220, 0.15f, 0.180f } };   /* (178 / 193's kind seen from the side: fists by eye on the HD pictures) */
    int j, k, n; for (j = g_w3ns - 1; j >= 0; j--) if (g_w3s[j].id == id && g_w3s[j].tx && !W3IsGameShadow(&g_w3s[j])) {
        const float *U = g_w3s[j].u, *V = g_w3s[j].v; float fx = -1, fy = 0, a = U[0], b = U[0], c = V[0], d = V[0]; int spr = g_w3s[j].tx->rspr;
        for (n = 0; n < (int)(sizeof more / sizeof more[0]); n++) if (more[n].spr == spr) { fx = more[n].x; fy = more[n].y; }
        if (fx < 0 && (spr < 176 || spr > 197 || !WpTaserPose(spr, &fx, &fy) || fx < 0)) continue;
        for (k = 1; k < 4; k++) { if (U[k] < a) a = U[k]; if (U[k] > b) b = U[k]; if (V[k] < c) c = V[k]; if (V[k] > d) d = V[k]; }
        return W3TexToScreen(U, V, g_w3P + 8 * j, g_w3P + 8 * j + 4, a + (b - a) * fx, c + (d - c) * fy, hx, hy); }
    return 0; }
static void W3AssThrowFind(int w, int h)
{   int k; for (k = 0; k < 2; k++) { float x0, y0, x1, y1, u0, v0, u1, v1, c; int gun = 0; int d = g_cmProg.asThDir[k]; g_asB[k].on = 0;
        if (!g_cmHaveProg || !g_cmProg.asThId[k] || !W3SprBox(g_cmProg.asThId[k], &x0, &y0, &x1, &y1) || !W3SprBox(g_cmProg.asThTgt[k], &u0, &v0, &u1, &v1) || x1 < 0 || x0 > w || y1 < 0 || y0 > h) continue;
        c = (x0 + x1) * 0.5f; g_asB[k].h = y1 - y0; { int in = g_cmProg.asThAge[k] < 0; g_asB[k].hx = c + d * (x1 - x0) * (in ? 0.30f : 0.42f); g_asB[k].hy = y0 + (y1 - y0) * (in ? 0.13f : 0.28f); }   /* (drawn back: the fist up at his shoulder) */
        {   static struct { unsigned id; float x, y; } was[2]; float fx, fy, bh = g_asB[k].h;   /* (in the fist, its point out; thrown: from where the fist last was on his box - it fell to his hip for a picture) */
            if (g_cmProg.asThAge[k] < 0) { was[k].id = 0; if (W3ThrowFist(g_cmProg.asThId[k], &fx, &fy)) { g_asB[k].hx = fx + d * bh * 0.04f; g_asB[k].hy = fy; was[k].id = g_cmProg.asThId[k]; was[k].x = (g_asB[k].hx - c) / bh; was[k].y = (fy - y0) / bh; } }
            else if (g_cmProg.asThGun[k] && W3ThrowFist(g_cmProg.asThId[k], &fx, &fy)) { g_asB[k].hx = fx; g_asB[k].hy = fy; was[k].id = g_cmProg.asThId[k]; was[k].x = (fx - c) / bh; was[k].y = (fy - y0) / bh; }   /* (the arm stays out) */
            else if (was[k].id == g_cmProg.asThId[k]) { g_asB[k].hx = c + was[k].x * bh; g_asB[k].hy = y0 + was[k].y * bh; } 
            gun = was[k].id == g_cmProg.asThId[k]; }
        g_asB[k].tx = (u0 + u1) * 0.5f - d * (u1 - u0) * 0.15f; g_asB[k].ty = v0 + (v1 - v0) * 0.32f;
        g_asB[k].ppu = fabsf((u0 + u1) * 0.5f - c) / (g_cmProg.asThLat[k] > 1 ? g_cmProg.asThLat[k] : 1); g_asB[k].on = !g_cmProg.asThGun[k] || gun; } }   /* (the Uzi: not before his arm is seen out - it hung by his head) */
/* assassin z's Uzi (level 5: race\arsenal.c AssThrowTick): the gun in his fist, kicking back at every shot, its flash, the two pellets across to the player and where they land */
static void W3AssUzi(const SDL_FRect *r, float k, int z, float p)
{   int d = g_cmProg.asThDir[z], pw, ph, i; float x = r->x + g_asB[z].hx * k, y = r->y + g_asB[z].hy * k, H = g_asB[z].h * k, L, back, mx, my, tx, ty; SDL_Texture *t = HudPic("bb_uzi_hand", &pw, &ph); SDL_FRect q;
    if (!t || pw <= 1) return;
    L = H * 0.25f; back = p >= 0 && p < 4 ? L * 0.07f * (1 - p / 4) : 0; q.w = L; q.h = L * ph / pw; q.x = x - (d > 0 ? 1 - 0.55f : 0.55f) * q.w - d * back; q.y = y - 0.50f * q.h;
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, 255); SDL_RenderTextureRotated(g_ren, t, NULL, &q, 0, NULL, d > 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    if (p < 0) return;
    mx = d > 0 ? q.x + q.w : q.x; my = q.y + q.h * 0.19f; tx = r->x + g_asB[z].tx * k; ty = r->y + g_asB[z].ty * k;
    {   float omx = g_stB.mx, omy = g_stB.my, od = g_stB.dir, ou = g_wpMzUp; int of = g_wpMzFwd; g_stB.mx = (mx - r->x) / k; g_stB.my = (my - r->y) / k; g_stB.dir = (float)d; g_wpMzUp = 0; g_wpMzFwd = 0; g_mzSil = 1;
        W3Muzzle(r, k, p, 0.17f); g_mzSil = 0; g_stB.mx = omx; g_stB.my = omy; g_stB.dir = od; g_wpMzUp = ou; g_wpMzFwd = of; }
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    for (i = 0; i < 2 && p < 2; i++) { float f = p / 2, f0 = f - 0.35f, o = (i ? 1 : -1) * r->h * 0.003f; if (f0 < 0) f0 = 0; ExQuad(mx + (tx - mx) * f0, my + (ty - my) * f0 + o, mx + (tx - mx) * f, my + (ty - my) * f + o, r->h * 0.0022f < 1 ? 1 : r->h * 0.0022f, (SDL_FColor){ 0.95f, 0.92f, 0.80f, 0.8f }); }
    if (p >= 2 && p < 6) { unsigned s = (unsigned)g_gpuFrame * 31u + z; float a = 1 - (p - 2) / 4; for (i = 0; i < 7; i++) { float an = GfRnd(&s) * 6.2832f, l = H * 0.035f * (0.5f + GfRnd(&s)), c = cosf(an), sn = sinf(an); ExQuad(tx + c * l * 0.3f, ty + sn * l * 0.3f, tx + c * l, ty + sn * l, 1.0f, (SDL_FColor){ 1, 0.85f, 0.45f, a }); } } }
static void W3AssThrow(const SDL_FRect *r, float k)   /* the spike in his hand as he draws back, its flight across to the player, sparks where it lands */
{   int z, i, pw, ph; DWORD now = GetTickCount(); static int la[2]; static DWORD lt[2]; SDL_Texture *t;
    for (z = 0; z < 2; z++) { int age = g_cmProg.asThAge[z], fly = g_cmProg.asThFly[z] > 0 ? g_cmProg.asThFly[z] : 1, d = g_cmProg.asThDir[z]; float p, q0, x, y; SDL_FRect q;
        if (age != la[z]) { la[z] = age; lt[z] = now; } if (!g_asB[z].on) continue;
        q0 = g_asB[z].h * k * 0.18f; if (q0 < r->h * 0.028f) q0 = r->h * 0.028f;   /* (0.34, 0.045 before: as long as a club in his hand, the katana still on his back - user 2026-12-24
            "while the assassin was attacking the weapon was still on his back and i think it was a bat") */ SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        p = (now - lt[z]) / 33.0f; if (p > 1) p = 1; p += age - 1; if (age < 0) p = 0;   /* (a tick behind the race, smooth between) */
        if (g_cmProg.asThGun[z]) { W3AssUzi(r, k, z, age < 0 ? -1 : p < 0 ? 0 : p); continue; }
        if (p >= fly) {   /* landed */
            unsigned s = 77u + z; float el = (p - fly) / 8.0f; if (!g_cmProg.asThHit[z] || el >= 1) continue; x = r->x + g_asB[z].tx * k; y = r->y + g_asB[z].ty * k;
            for (i = 0; i < 12; i++) { float an = GfRnd(&s) * 6.2832f, l = q0 * (0.5f + 1.2f * GfRnd(&s)), c = cosf(an), sn = sinf(an); ExQuad(x + c * l * el * 0.6f, y + sn * l * el * 0.6f, x + c * l * (el + 0.25f), y + sn * l * (el + 0.25f), 1.2f, (SDL_FColor){ 1, 0.85f, 0.45f, 1 - el }); }
            continue; }
        if (!(t = HudPic("bo_spike", &pw, &ph))) continue;
        for (i = age < 0 ? 0 : 3; i >= 0; i--) { float g = p - i * 0.25f, f; if (g < 0) { if (i) continue; g = 0; }
            x = r->x + g_asB[z].hx * k; y = r->y + g_asB[z].hy * k; f = g / fly;
            if (age >= 0) { if (g_cmProg.asThHit[z]) { x += (g_asB[z].tx - g_asB[z].hx) * k * f; y += (g_asB[z].ty - g_asB[z].hy) * k * f; } else x += d * g_asB[z].ppu * RraRng(RRA_BO)->speed * g * k; }
            q.w = q0; q.h = q.w * ph / pw; q.x = x - q.w / 2; q.y = y - q.h / 2; SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, (Uint8)(i ? 80 - i * 18 : 255));
            SDL_RenderTextureRotated(g_ren, t, NULL, &q, 0, NULL, d > 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE); }
        SDL_SetTextureAlphaMod(t, 255); } }
/* the reticle on the rider the secondary weapon is aimed at (user 2026-12-24 "it should show the target its aiming for with a reticle"; RrCourseProgress.aimId): a small cross hair, one size
   however near he is (user 2026-12-26 "instead of the huge target reticle could you just put a target cross hair"), closing on him as he is picked; nobody aimed at, no cross hair - and no shot */
static struct { float x, y, h; int on; } g_amB;
static void WpG3Aim(float tx, float ty);   /* (weapons.inc) */
static void W3AimFind(int w, int h)
{   float x0, y0, x1, y1; g_amB.on = 0;
    if (!g_cmHaveProg || !g_cmProg.aimId || !W3SprBox(g_cmProg.aimId, &x0, &y0, &x1, &y1) || x1 < 0 || x0 > w || y1 < 0 || y0 > h) return;
    g_amB.on = 1; g_amB.x = (x0 + x1) * 0.5f; g_amB.y = y0 + (y1 - y0) * 0.32f; g_amB.h = y1 - y0; WpG3Aim(g_amB.x, g_amB.y); }
static void W3AimDraw(const SDL_FRect *r, float k)
{   static unsigned id; static DWORD t0; DWORD now = GetTickCount(); float el, s, a, x, y, g, th, l; int i, pass; SDL_FColor c, bk = { 0, 0, 0, 0.55f };
    if (!g_amB.on) { id = 0; return; }
    if (id != g_cmProg.aimId) { id = g_cmProg.aimId; t0 = now; }
    el = (now - t0) / 1000.0f; g = el < 0.18f ? 1 - el / 0.18f : 0; a = 1 - 0.7f * g;
    s = r->h * 0.024f * (1 + 1.2f * g * g); l = s * 0.36f;   /* (from the middle to an arm's end; the gap round the dot) */
    th = r->h / 480.0f; if (th < 1) th = 1; th *= 1.4f; x = r->x + g_amB.x * k; y = r->y + g_amB.y * k;
    c = g > 0 ? (SDL_FColor){ 1, 0.85f, 0.25f, a } : (SDL_FColor){ 1, 0.22f, 0.12f, 1 }; bk.a *= a;
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    for (pass = 0; pass < 2; pass++) { float w = pass ? th : th + 2, e = pass ? 0 : 1.0f; SDL_FColor q = pass ? c : bk;   /* (a dark edge under it) */
        for (i = 0; i < 4; i++) { float dx = i == 0 ? -1.0f : i == 1 ? 1.0f : 0, dy = i == 2 ? -1.0f : i == 3 ? 1.0f : 0; ExQuad(x + dx * (l - e), y + dy * (l - e), x + dx * (s + e), y + dy * (s + e), w, q); }
        ExQuad(x - w / 2, y, x + w / 2, y, w, q); } }
static void W3TaserFind(int w, int h)
{   W3AimFind(w, h); {   int j = g_wpTzSpr, k, hand = 0; float hx = 0, hy = 0; g_wpTzSpr = -1; g_tzB.on = g_tzB.hand = 0;
    if (j >= 0 && j < g_w3ns && g_w3Pcap >= g_w3ns) { hand = 1; for (k = 0; k < 4; k++) { hx += g_w3P[8 * j + k] / 4; hy += g_w3P[8 * j + 4 + k] / 4; } }
    W3StarFind(w, h, hand, hx, hy);
    if (g_sgEjNew) { int e = g_sgEjSpr, q; g_sgEjNew = 0; if (e >= 0 && e < g_w3ns && g_w3Pcap >= g_w3ns) { float x0, y0, x1, y1; g_shell.x = g_shell.y = 0; for (q = 0; q < 4; q++) { g_shell.x += g_w3P[8 * e + q] / 4; g_shell.y += g_w3P[8 * e + 4 + q] / 4; }
        g_shell.h = h * 0.3f; for (q = 0; q < g_w3ns; q++) if (g_w3s[q].tx && g_w3s[q].kind == RRO_PLAYER && !W3IsGameShadow(&g_w3s[q]) && W3SprBox(g_w3s[q].id, &x0, &y0, &x1, &y1)) { if (y1 - y0 > 4) g_shell.h = y1 - y0; break; } g_shell.dir = g_sgEjDir; g_shell.t = G3Ms(); } }   /* (the shotgun's shell) */
    g_zpN = 0; if (g_cmHaveProg) for (k = 0; k < g_cmProg.zapN && k < 4; k++) { float x0, y0, x1, y1;
        if (!W3SprBox(g_cmProg.zapId[k], &x0, &y0, &x1, &y1) || x1 < 0 || x0 > w || y1 < 0 || y0 > h) continue;
        g_zpB[g_zpN].x0 = x0; g_zpB[g_zpN].y0 = y0; g_zpB[g_zpN].x1 = x1; g_zpB[g_zpN].y1 = y1; g_zpB[g_zpN].id = g_cmProg.zapId[k]; g_zpB[g_zpN++].a = g_cmProg.zapLeft[k] < 15 ? g_cmProg.zapLeft[k] / 15.0f : 1; }
    W3AssThrowFind(w, h);
    for (k = 0; k < 2; k++) { float x0, y0, x1, y1; g_ctB[k].on = g_ctB[k].hit = 0; if (!g_cmHaveProg) continue;
        if (g_cmProg.copTzArm[k] && W3SprBox(g_cmProg.copTzArm[k], &x0, &y0, &x1, &y1) && x1 > 0 && x0 < w && y1 > 0 && y0 < h) {   /* his baton, where each picture has it (hd\\police 14: struck out,
                5: raised, 4: drawn back, its end over the edge) - user 2026-12-24 "cops with tazer weapons show the baton glowing with electricity" */
            static const struct { int w, h; float x0, y0, x1, y1; } bt[5] = { { 65, 63, 0.984f, 0.200f, 0.860f, 0.395f }, { 38, 73, 0.380f, 0.030f, 0.800f, 0.062f }, { 61, 63, 0.016f, 0.200f, 0.140f, 0.395f }, { 39, 74, 0.620f, 0.030f, 0.200f, 0.062f }, { 39, 63, 0.93f, 0.005f, 0.84f, 0.03f } };
            int j, b; for (j = 0; j < g_w3ns; j++) if (g_w3s[j].id == g_cmProg.copTzArm[k] && g_w3s[j].tx && !W3IsGameShadow(&g_w3s[j])) { const GpuTex *t = g_w3s[j].tx;
                static int lg = -1, lw; if (lg < 0) lg = getenv("RR_COPTZLOG") != NULL; if (lg && lw != t->w * 1000 + t->h) { lw = t->w * 1000 + t->h; LOG("copbaton frame %lu tile %d x %d aim %d", (unsigned long)g_gpuFrame, t->w, t->h, g_cmProg.copTzId[k] != 0); }
                for (b = 0; b < 5; b++) if (t->w == bt[b].w && t->h == bt[b].h
                    && W3TexToScreen(g_w3s[j].u, g_w3s[j].v, g_w3P + 8 * j, g_w3P + 8 * j + 4, bt[b].x0, bt[b].y0, &g_ctB[k].hx, &g_ctB[k].hy) && W3TexToScreen(g_w3s[j].u, g_w3s[j].v, g_w3P + 8 * j, g_w3P + 8 * j + 4, bt[b].x1, bt[b].y1, &g_ctB[k].ex, &g_ctB[k].ey)) {
                    g_ctB[k].on = g_cmProg.copTzId[k] ? 2 : 1; g_ctB[k].h = y1 - y0; }
                break; } }
        if (g_cmProg.copTzAge[k] >= 0 && W3SprBox(g_cmProg.copTzHit[k], &x0, &y0, &x1, &y1) && x1 > 0 && x0 < w && y1 > 0 && y0 < h) { g_ctB[k].hit = 1; g_ctB[k].x0 = x0; g_ctB[k].y0 = y0; g_ctB[k].x1 = x1; g_ctB[k].y1 = y1; } }
    if (!g_cmHaveProg || g_cmProg.taserAge < 0 || g_cmProg.taserAge >= 45 || !g_cmProg.taserHitId) return;
    if (!W3SprBox(g_cmProg.taserHitId, &g_tzB.x0, &g_tzB.y0, &g_tzB.x1, &g_tzB.y1) || g_tzB.x1 < 0 || g_tzB.x0 > w || g_tzB.y1 < 0 || g_tzB.y0 > h) return;
    g_tzB.on = 1;
    g_tzB.hand = hand; g_tzB.hx = hx; g_tzB.hy = hy; } }
static void W3TaserArc(float x0, float y0, float x1, float y1, float th, float a, unsigned *s)   /* one jagged arc: a blue glow, a white core */
{   float px = x0, py = y0, dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy); int i, n = (int)(l / 14) + 3; if (l < 1) return; if (n > 16) n = 16;
    for (i = 1; i <= n; i++) { float f = i / (float)n, j = i < n ? (GfRnd(s) - 0.5f) * l * 0.22f : 0, x = x0 + dx * f - dy / l * j, y = y0 + dy * f + dx / l * j;
        ExQuad(px, py, x, y, th * 4.5f, (SDL_FColor){ 0.25f, 0.45f, 1, 0.22f * a }); ExQuad(px, py, x, y, th * 2.0f, (SDL_FColor){ 0.45f, 0.75f, 1, 0.65f * a }); ExQuad(px, py, x, y, th * 0.8f, (SDL_FColor){ 1, 1, 1, a }); px = x; py = y; } }
/* where the taser strikes (user 2026-12-23 "can you do a spark when it hits"): sparks thrown off the side of him the taser is on, blue-white and a few orange, falling; one soft glow
   that fades - el seconds after the hit */
static void W3TaserSpark(float x, float y, float bh, float dir, float el)
{   int i; unsigned s = 4242u; float g = 1 - el / 0.35f; if (el > 0.8f) return; if (!g_wxGlow) WxGlowMake();
    if (g > 0) { WxSpot(x, y, bh * 0.42f, 0.35f, 0.60f, 1, 0.8f * g, SDL_BLENDMODE_ADD); WxSpot(x, y, bh * 0.14f, 1, 1, 1, g, SDL_BLENDMODE_ADD); }
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_ADD);
    for (i = 0; i < 46; i++) { float an = (GfRnd(&s) - 0.5f) * 2.9f, v = bh * (1.0f + 2.4f * GfRnd(&s)), life = 0.15f + 0.35f * GfRnd(&s), back = 0.7f - 0.3f * GfRnd(&s), vx, vy, t0 = el - 0.055f, a, hot = GfRnd(&s);
        if (el >= life) continue; if (t0 < 0) t0 = 0; a = 1 - el / life; a *= a; vx = (i % 4 ? -dir * back : dir * 0.5f) * cosf(an) * v; vy = sinf(an) * v - bh * 0.5f;   /* (most fly back at the shooter) */
        ExQuad(x + vx * t0, y + vy * t0 + bh * 2.2f * t0 * t0, x + vx * el, y + vy * el + bh * 2.2f * el * el, bh * 0.007f * (0.4f + 0.6f * a) + 0.5f, hot < 0.3f ? (SDL_FColor){ 1, 0.70f, 0.30f, a } : (SDL_FColor){ 0.65f, 0.85f, 1, a }); }
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); }
static void W3CopTaser(const SDL_FRect *r, float k)   /* the police's tasers: a spark in the hand while he aims, the two bolts to the rider he hits, sparks off him */
{   int i, q, z; DWORD now = GetTickCount(); if (!g_wxGlow) WxGlowMake(); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    for (z = 0; z < 2; z++) { float hx = r->x + g_ctB[z].hx * k, hy = r->y + g_ctB[z].hy * k, ex = r->x + g_ctB[z].ex * k, ey = r->y + g_ctB[z].ey * k, st = g_ctB[z].on == 2 ? 1 : 0.75f, h = g_ctB[z].h * k, th = h * 0.010f; unsigned s; if (th < 1) th = 1; if (th > 3) th = 3;
        if (g_ctB[z].on) { float fl; s = (unsigned)(now / 45) * 2654435761u + 7 + z; fl = st * (0.75f + 0.25f * GfRnd(&s));   /* the live baton: a blue glow along it, a bright core, flickering */
            for (i = 0; i < 4; i++) WxSpot(hx + (ex - hx) * i / 3, hy + (ey - hy) * i / 3, h * (i ? 0.075f : 0.11f), 0.25f, 0.55f, 1, 0.42f * fl, SDL_BLENDMODE_ADD);
            SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_ADD); ExQuad(hx, hy, ex, ey, h * 0.030f, (SDL_FColor){ 0.20f, 0.50f, 1, 0.55f * fl }); ExQuad(hx, hy, ex, ey, h * 0.011f, (SDL_FColor){ 0.75f, 0.92f, 1, 0.80f * fl });
            SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); }
        for (q = 0; q < 2; q++) { float ph = now % 4000000u / 400.0f + z * 0.37f, fr = ph - (int)ph, aq = 0.7f * (q ? fr : 1 - fr); s = ((unsigned)(int)ph + q + 1 + z * 31) * 2654435761u + 99;
            if (g_ctB[z].on) { W3TaserArc(hx, hy, ex, ey, th * 0.8f, aq * st, &s); W3TaserArc(hx, hy, ex, ey, th * 0.6f, aq * st, &s);   /* (crawling along it, jumping off it) */
                for (i = 0; i < (g_ctB[z].on == 2 ? 5 : 3); i++) { float g = GfRnd(&s) * 6.2832f, l = h * (0.03f + 0.05f * GfRnd(&s)), u = GfRnd(&s) * 0.8f, bx = hx + (ex - hx) * u, by = hy + (ey - hy) * u; W3TaserArc(bx, by, bx + cosf(g) * l, by + sinf(g) * l, th * 0.6f, aq * st, &s); } }
            if (g_ctB[z].on && g_ctB[z].hit) for (i = 0; i < 2; i++) W3TaserArc(hx, hy, r->x + (g_ctB[z].x0 + g_ctB[z].x1) * 0.5f * k, r->y + (g_ctB[z].y0 + (g_ctB[z].y1 - g_ctB[z].y0) * (i ? 0.36f : 0.26f)) * k, th * 1.2f, aq, &s); }
        if (g_ctB[z].hit) { float bw = (g_ctB[z].x1 - g_ctB[z].x0) * k, bh = (g_ctB[z].y1 - g_ctB[z].y0) * k; int d = g_cmProg.copTzDir[z];
            W3TaserSpark(r->x + g_ctB[z].x0 * k + bw * (d > 0 ? 0.30f : 0.70f), r->y + g_ctB[z].y0 * k + bh * 0.30f, bh, (float)d, g_cmProg.copTzAge[z] / 30.0f); } } }
static void W3TaserBolt(const SDL_FRect *r, int w)
{   float k = r->w / (float)w, bx, by, bw, bh, th; unsigned s; int i, q, z; static DWORD t0; static unsigned id; DWORD now = GetTickCount();
    if (g_ctB[0].on || g_ctB[1].on || g_ctB[0].hit || g_ctB[1].hit) W3CopTaser(r, k);
    if (g_asB[0].on || g_asB[1].on) W3AssThrow(r, k);
    if (!g_tzB.on && !g_zpN) return;
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    /* the arcs keep their shape and melt into the next one, a new one every 0.4 s - they jumped every frame, a flicker (user 2026-12-23 "tone down the flash of the lightning ... epilepsy") */
    for (z = 0; z < g_zpN; z++) { bw = (g_zpB[z].x1 - g_zpB[z].x0) * k; bh = (g_zpB[z].y1 - g_zpB[z].y0) * k; bx = r->x + g_zpB[z].x0 * k; by = r->y + g_zpB[z].y0 * k;   /* over each stunned rider, as long as he is */
        th = bh * 0.010f; if (th < 1) th = 1; if (th > 3) th = 3;
        for (q = 0; q < 2; q++) { float ph = now % 4000000u / 400.0f + z * 0.37f, fr = ph - (int)ph, aq = 0.7f * g_zpB[z].a * (q ? fr : 1 - fr); s = ((unsigned)(int)ph + q + 1 + z * 57) * 2654435761u + 77;
            for (i = 0; i < 7; i++) { float x = bx + bw * (0.15f + 0.7f * GfRnd(&s)), y = by + bh * (0.08f + 0.75f * GfRnd(&s)), g = GfRnd(&s) * 6.2832f, l = bh * (0.14f + 0.20f * GfRnd(&s));
                W3TaserArc(x, y, x + cosf(g) * l, y + sinf(g) * l, th, aq, &s); } } }
    if (!g_tzB.on) return;
    if (id != g_cmProg.taserHitId || g_cmProg.taserAge < 2) { if (id != g_cmProg.taserHitId || now - t0 > 500) t0 = now; id = g_cmProg.taserHitId; }
    bw = (g_tzB.x1 - g_tzB.x0) * k; bh = (g_tzB.y1 - g_tzB.y0) * k; bx = r->x + g_tzB.x0 * k; by = r->y + g_tzB.y0 * k; th = bh * 0.010f; if (th < 1) th = 1; if (th > 3) th = 3;
    if (g_tzB.hand) {   /* the two bolts from the prongs: straight out to the side, level with the hand */
        float ly = r->y + g_tzB.hy * k; if (ly < by + bh * 0.1f) ly = by + bh * 0.1f; if (ly > by + bh * 0.8f) ly = by + bh * 0.8f;
        for (q = 0; q < 2; q++) { float ph = (now - t0) / 400.0f, fr = ph - (int)ph, aq = 0.6f * (q ? fr : 1 - fr); s = ((unsigned)(int)ph + q + 1) * 2654435761u + 77;
            for (i = 0; i < 2; i++) W3TaserArc(r->x + g_tzB.hx * k, r->y + g_tzB.hy * k, bx + bw * 0.5f, ly + bh * (i ? 0.05f : -0.05f), th * 1.2f, aq, &s); } }
    W3TaserSpark(bx + bw * (g_wpTzDir > 0 ? 0.30f : 0.70f), by + bh * 0.30f, bh, g_wpTzDir, (now - t0) / 1000.0f); }
static struct { float x, y, sz; int hp, gang; } g_vrLab[RRV_MAX]; static int g_vrN;   /* the VR Goggles' labels of this frame (W3Draw) */
static int g_hrGameRow;   /* hdrider.inc: the player's colour row */
static SDL_Texture *RcLogoTex(int *w, int *h);   /* ridercol.inc: the player's logo in his colour */
/* rows y0..y1 of a w-wide picture into an SDL texture, straight to its memory (1 = done).  Only for textures that no waiting SDL draw uses: the race frame's own, once a frame */
static int TxUpRows(SDL_Texture *t, const DWORD *px, int w, int y0, int y1)
{   ID3D11Texture2D *d = (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(t), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL); D3D11_TEXTURE2D_DESC de; D3D11_BOX bx; ID3D11Device *dev; ID3D11DeviceContext *c;
    if (!d) return 0;
    ID3D11Texture2D_GetDesc(d, &de); if (de.Usage != D3D11_USAGE_DEFAULT || (int)de.Width != w || y1 >= (int)de.Height) return 0;
    ID3D11Texture2D_GetDevice(d, &dev); ID3D11Device_GetImmediateContext(dev, &c);
    bx.left = 0; bx.right = (UINT)w; bx.top = (UINT)y0; bx.bottom = (UINT)y1 + 1; bx.front = 0; bx.back = 1;
    ID3D11DeviceContext_UpdateSubresource(c, (ID3D11Resource *)d, 0, &bx, px + (size_t)y0 * w, (UINT)w * 4, 0);
    ID3D11DeviceContext_Release(c); ID3D11Device_Release(dev); return 1; }
__declspec(dllexport) int __stdcall RR_FrameStep(void) { return g_vid.halfRate && g_w3On && !g_vwHold ? 2 : 1; }   /* game frames per picture drawn (system\mainloop.c): 2 = 30 pictures a second in races, half the work of the processor and the graphics card (user 2026-12-25 "cut the battery usage as much as possible") */
static void W3Draw(int w, int h, const SDL_FRect *r)
{   R3Frame f; float eye[3], fwd[3], up[3] = { 0, 1, 0 }, view[16], proj[16], sx, sy;
    double vp, p, u, roadY, fbU = 0; int tw, th, follow = W3CamFollow() && !g_vwHold, fbOk = 0;
    ID3D11Texture2D *t;
    if (!g_w3On || !g_w3HaveCam || !r) return;
    if (getenv("RR_W3LOG")) { static int n; if (++n == 300 && g_primary && g_primary->pal) { int i; double a = 0, b = 0;   /* RR_W3LOG: live vs course-file palette */
        for (i = 0; i < 256; i++) { a += g_primary->pal->e[i].peRed + g_primary->pal->e[i].peGreen + g_primary->pal->e[i].peBlue; b += (g_w3a.pal[i] & 0xff) + ((g_w3a.pal[i] >> 8) & 0xff) + ((g_w3a.pal[i] >> 16) & 0xff); }
        LOG("world3d palettes: live %.1f file %.1f; entry 100 live %d,%d,%d file %d,%d,%d", a / 768, b / 768, g_primary->pal->e[100].peRed, g_primary->pal->e[100].peGreen, g_primary->pal->e[100].peBlue, g_w3a.pal[100] & 0xff, (g_w3a.pal[100] >> 8) & 0xff, (g_w3a.pal[100] >> 16) & 0xff); } }
    {   float rs = VidUpScale(); R3_LodUp(&g_w3r, 0);   /* (True 3D detail > Upscaling: the 3D picture smaller, brought up to the window by AMD FSR below) */
        tw = (int)(w * g_gpuOutScale * rs + 0.5f); th = (int)(h * g_gpuOutScale * rs + 0.5f); }
    if (tw < 16 || th < 16 || tw > 8192 || th > 8192) return;
    if (!g_w3tex || g_w3tw != tw || g_w3th != th) {
        if (g_w3tex) SDL_DestroyTexture(g_w3tex);
        g_w3tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, tw, th);
        if (!g_w3tex) return;
        SDL_SetTextureBlendMode(g_w3tex, SDL_BLENDMODE_BLEND_PREMULTIPLIED); g_w3tw = tw; g_w3th = th;   /* (what is drawn is opaque, alpha 1; the light halos add colour without alpha) */
    }
    t = (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(g_w3tex), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL);
    if (!t) return;
    vp = (g_w3cam.viewPos - g_w3Piece0) / 256.0;            /* piece position of the view's start */
    if (g_vwHold) vp = ViewerPiece();   /* (the Course Editor's viewer: the live stretch round the piece it looks at, viewer.inc) */
    {   int kp = (int)floor(vp + W3_EYE - 1.0), j2, in = 0; for (j2 = 0; j2 < 2; j2++) { int kk = kp + j2; const RoadPiece *pc; const RoadSection *sc2;   /* (W3InTunnel) */
            if (kk < 0 || kk >= g_w3c.n) continue; pc = &g_w3c.piece[kk]; sc2 = (g_w3camB && pc->layout == 2) ? &pc->halfB : &pc->halfA; if (sc2->kind == SEC_WALL_SPLIT) in++; }
        g_w3InTunnel = in == 2; }
    p = vp + W3_EYE - 1.0;   /* the view builder draws piece floor(vp)'s start at depth 1 - frac (= piece k at depth k - vp + 1), so depth W3_EYE (distance 0) is piece position vp + W3_EYE - 1 */
    u = g_w3cam.camX;   /* (lateral to the carriageway the view follows: W3Fr) */
    {   /* the game's camera across the road (75 % of the rider's, whole units, at once) followed smoothly - two filters in a row, once a game frame: in the 2D picture
           its steps only slid the road, in 3D they moved the near world against the far, the view wobbled through every bend as the rider slid out and was steered back
           (user, 2026-11-19: "when turning is it possible to remove the wobble please") - test switch RR_W3CAMRAW=1: as the game has it.  The player's bike is drawn
           through the same filters (g_w3bikeOff): they are linear, so the bike against the camera is the game's own (the bike moves on the screen as in the game, a
           quarter of its slide, less at the road's edge where the game's camera stops) - only smoothly */
        static double f1, f2, g1, g2, lastVp = -1e9; static unsigned long lastF = (unsigned long)-1; static int raw = -1, gOk; double L = 0; int j, hasL = 0;
        if (raw < 0) raw = getenv("RR_W3CAMRAW") != NULL;
        for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_PLAYER) { L = g_w3s[j].lat; hasL = 1; break; }
        g_w3bikeOff = 0;
        if (!raw && !g_vwHold) {
            if (fabs(vp - lastVp) > 4 || fabs(u - f2) > 1500 || (hasL && fabs(L - g2) > 1500)) { f1 = f2 = u; g1 = g2 = L; }   /* (a new race, a reset, the camera on another road: from there) */
            else if (g_frame != lastF) { f1 += (u - f1) * 0.45; f2 += (f1 - f2) * 0.45;
                if (hasL && !gOk) g1 = g2 = L; else if (hasL) { g1 += (L - g1) * 0.45; g2 += (g1 - g2) * 0.45; } }   /* (the bike not drawn for a while: from where it is) */
            lastF = g_frame; lastVp = vp; u = f2; gOk = hasL;
            if (hasL) g_w3bikeOff = g2 - L; }
        if (follow && hasL) { fbU = raw ? L : g2; u = fbU; fbOk = 1; } }   /* (Camera = Follow bike: straight behind the bike, not 75 % of its slide) */
    { float a[3]; W3SmoothPt(W3Fr(), vp, 0, 0, a, NULL); roadY = a[1]; }
    W3SmoothPt(W3Fr(), p, u, 0, eye, NULL); eye[1] = (float)(roadY + g_w3cam.camY);
    g_w3capDy = 0;
    if (!g_vwHold) {   /* the camera's height kept to a band over the road under the player's bike (user, 2026-12-03 "the vertical camera can actually hide the player sometimes on hills ...
                          it should just cap at a certain point"): the eye at the view start's road + the game's camera height, and the bike a little way ahead on a hill - the road between
                          rose over the line to it, or the bike dropped out of the picture; here from 0.8 to 1.5 times the camera's height over the bike's road, whatever the slope.
                          Test switch RR_W3CAMFREE=1: as it was */
        static int fr = -1; int j; if (fr < 0) fr = getenv("RR_W3CAMFREE") != NULL;
        if (!fr) for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_PLAYER && g_w3s[j].objDepth >= 0) { float b[3]; double cy = g_w3cam.camY > 50 ? g_w3cam.camY : 50, lo, hi;
            W3SmoothPt(W3Fr(), vp + g_w3s[j].objDepth - 1.0, u, 0, b, NULL); lo = b[1] + cy * 0.8; hi = b[1] + cy * 1.5;
            { float e0 = eye[1]; if (eye[1] < lo) eye[1] = (float)lo; else if (eye[1] > hi) eye[1] = (float)hi; g_w3capDy = eye[1] - e0;
              { static int lc = -1; if (lc < 0) lc = getenv("RR_W3LOGCAP") != NULL; if (lc && eye[1] != e0) LOG("w3cap frame %lu piece %.2f eye %.0f -> %.0f (band %.0f..%.0f)", (unsigned long)g_frame, vp, e0, eye[1], lo, hi); } }   /* (test switch RR_W3LOGCAP=1) */
            break; } }
    if (g_w3bumpS > 0) { double t = (double)((unsigned long)g_frame - g_w3bumpF); if (t < 14) eye[1] += (float)(34 * g_w3bumpS * sin(t / 14 * 6.2831853 * 1.5) * exp(-t / 6)); else g_w3bumpS = 0; }   /* (a speed bump: RR_Bump) */   /* (on the smooth curve: no kink at the pieces' ends) */
    {   double hd = W3RoadHeading(vp);   /* looking along the road's heading at the view's start, level */
        fwd[0] = (float)sin(hd); fwd[1] = 0; fwd[2] = (float)cos(hd); WxView(hd);   /* (the sun's bearing from it: weather.inc) */
        g_w3view[0] = eye[0]; g_w3view[1] = eye[2]; g_w3view[2] = hd; g_w3view[3] = u; g_w3view[4] = p;   /* (the player's bike straight ahead of it: W3MapObj) */
        {   static int up = -1; static float cu, cb, cp, cw, cs; const char *e;   /* (test switch RR_W3CAMUP="<up> <back> <pitch degrees> [<yaw degrees, right> <sideways>]": the camera lifted, pulled back and looking down - pictures of the road from above) */
            if (up < 0) { up = 0; if ((e = getenv("RR_W3CAMUP")) != NULL && sscanf(e, "%f %f %f %f %f", &cu, &cb, &cp, &cw, &cs) >= 3) up = 1; }
            if (up) { double pr = cp * 3.14159265358979 / 180; eye[0] -= (float)(sin(hd) * cb); eye[2] -= (float)(cos(hd) * cb); eye[1] += cu; eye[0] += (float)(cos(hd) * cs); eye[2] -= (float)(sin(hd) * cs); hd += cw * 3.14159265358979 / 180;
                fwd[0] = (float)(sin(hd) * cos(pr)); fwd[1] = (float)-sin(pr); fwd[2] = (float)(cos(hd) * cos(pr)); } }
        if (follow) {   /* Game Options > Camera = Follow bike (user, 2026-12-10 "decouple the camera from the track ... follow the biker where they move"): the eye swung round the
                           player's bike to look the way the bike travels - the road's heading + the bike's own angle to it (its slide across against its run along, smoothed) -
                           at the same distance behind it.  The bike itself is placed from the road-aligned view above (g_w3view), so it stays where the game has it */
            static double yawS, lastU, lastVpY = -1e9; static unsigned long lastFY = (unsigned long)-1; double a = -1; int j;
            for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_PLAYER && g_w3s[j].objDepth >= 0) { a = (g_w3s[j].objDepth - W3_EYE) * W3_L; break; }
            if (!fbOk || fabs(vp - lastVpY) > 4) yawS = 0;   /* (a new race, a reset, the bike not drawn: square to the road) */
            else if (g_frame != lastFY) { double dA = (vp - lastVpY) * W3_L, tg = 0;
                if (dA > 2) { tg = atan2(fbU - lastU, dA); if (tg > 0.6) tg = 0.6; else if (tg < -0.6) tg = -0.6; }   /* (stopped or rolling back: square to the road) */
                yawS += (tg - yawS) * 0.12; }
            if (fbOk && g_frame != lastFY) { lastU = fbU; lastVpY = vp; lastFY = g_frame; }
            if (a > 0) { double ps = hd + yawS, bx = eye[0] + sin(hd) * a, bz = eye[2] + cos(hd) * a;   /* (the bike: straight ahead of the road-aligned eye, at its lateral) */
                eye[0] = (float)(bx - sin(ps) * a); eye[2] = (float)(bz - cos(ps) * a);
                fwd[0] = (float)sin(ps); fwd[1] = 0; fwd[2] = (float)cos(ps); WxView(ps); } }
        if (getenv("RR_W3LOGCAM")) LOG("w3cam vp %.4f camX %d camY %d hd %.5f eye %.1f %.1f %.1f u %.2f half %d B %d", vp, g_w3cam.camX, g_w3cam.camY, hd, eye[0], eye[1], eye[2], u, g_w3cam.half, g_w3camB); }   /* (test switch RR_W3LOGCAM=1: the camera each frame) */
    R3_LookTo(view, eye, fwd, up);
    sx = (float)tw / w; sy = (float)th / h;
    {   double fpx = W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1);   /* focal length in frame pixels */
        g_w3fpxT = (float)(fpx * sx);   /* (in the 3D picture's pixels: W3Grass) */
        R3_Persp(proj, (float)(fpx * sx), (float)(fpx * sy), g_w3cam.centreX * sx, g_w3cam.horizonY * sy, tw, th, (float)W3_ZN, (float)W3Far()); }
    if (g_vwHold) { ViewerCamera(eye, fwd, proj, tw, th); R3_LookTo(view, eye, fwd, up); g_w3fpxT = tw * 0.5f / 0.62f; }   /* the editor's orbit camera (viewer.inc) */
    memset(&f, 0, sizeof f);
    R3_Mul(f.vp, view, proj); W3ViewPlanes(f.vp);
    f.right[0] = fwd[2]; f.right[1] = 0; f.right[2] = -fwd[0];
    if (g_vwHold) { float l = sqrtf(f.right[0] * f.right[0] + f.right[2] * f.right[2]); if (l > 0) { f.right[0] /= l; f.right[2] /= l; }   /* (the viewer's camera looks down: right kept unit length) */
        memcpy(g_vwVp, f.vp, sizeof g_vwVp); g_vwRect = *r; g_vwHaveVp = 1; }
    f.eye[0] = eye[0]; f.eye[1] = eye[1]; f.eye[2] = eye[2]; f.bias = g_c3GroundTrack == 1 && !getenv("RR_OLDCITYBIAS") ? 140.0f : 400.0f;   /* (the City's ground is flat: 400 drew a bench over a taxi standing nearer, 2026-12-29 at 3625) */ g_w3eye[0] = eye[0]; g_w3eye[1] = eye[1]; g_w3eye[2] = eye[2];   /* billboards drawn over the ground just in front of them */
    if (getenv("RR_W3LOGY")) { static int ny; if ((++ny % atoi(getenv("RR_W3LOGY"))) == 0) {   /* test switch RR_W3LOGY=<k>: every k frames, the game's road centre x (its projection, lateral 0) against the 3D one at depths 3..24 -> yaw (rad); on half B the game's lateral 0 is A's centre (huge values) */
        static const double Ds[4] = { 3, 6, 12, 24 }; char t[300]; int j; double fpx = W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1) * sx; t[0] = 0;
        for (j = 0; j < 4; j++) { double gx, ry, sc; float pt[3]; double q = vp + Ds[j] - 1, cx, cw;
            if (!W3OrigAt(Ds[j], &gx, &ry, &sc)) continue;
            C3_PointF(&g_w3c, W3Fr(), q, 0, 0, pt);
            cx = pt[0] * f.vp[0] + pt[1] * f.vp[4] + pt[2] * f.vp[8] + f.vp[12]; cw = pt[0] * f.vp[3] + pt[1] * f.vp[7] + pt[2] * f.vp[11] + f.vp[15];
            if (cw <= 1) continue;
            cx = (cx / cw + 1) * 0.5 * tw;
            _snprintf(t + strlen(t), sizeof t - strlen(t) - 1, "  D%.0f game %.0f 3d %.0f yaw %.3f", Ds[j], gx * sx, cx, atan((gx * sx - cx) / fpx)); }
        LOG("w3yaw %d piece %.2f half %d camX %d:%s", ny, vp, g_w3cam.half, g_w3cam.camX, t); } }
    for (g_w3nrow = 0; g_w3nrow < W3_ROWS; g_w3nrow++) {   /* the road ahead on screen (W3Sprites) */
        double q = p + g_w3nrow / 8.0, cw, cy; float pt[3];
        C3_PointF(&g_w3c, W3Fr(), q, g_w3camB ? W3MidB(q) : C3_RoadMid(&g_w3c, q), 0, pt);
        cw = pt[0] * f.vp[3] + pt[1] * f.vp[7] + pt[2] * f.vp[11] + f.vp[15];
        cy = pt[0] * f.vp[1] + pt[1] * f.vp[5] + pt[2] * f.vp[9] + f.vp[13];
        g_w3rowD[g_w3nrow] = (float)cw;   /* clip w = distance along the view direction */
        g_w3rowY[g_w3nrow] = cw > 1 ? (float)((1.0 - cy / cw) * 0.5 * h) : 1e9f;
    }
    if (g_w3ns) W3CopPair();
    if (g_w3ns) W3Place(w, h, f.vp, vp);   /* where the game's sprites are drawn (the lights below start at them; W3Sprites draws them) */
    /* the game's fades (race start / end) darken its palette: the 3D world follows (its textures are made with the course file's full palette) */
    f.bright = 1.0f; f.useBright = 1;
    if (g_primary && g_primary->pal) { int i; double a = 0, b = 0;
        for (i = 0; i < 256; i++) { a += g_primary->pal->e[i].peRed + g_primary->pal->e[i].peGreen + g_primary->pal->e[i].peBlue; b += (g_w3a.pal[i] & 0xff) + ((g_w3a.pal[i] >> 8) & 0xff) + ((g_w3a.pal[i] >> 16) & 0xff); }
        if (b > 0) { f.bright = (float)(a / b); if (f.bright > 1.0f) f.bright = 1.0f; if (f.bright < 0.0f) f.bright = 0.0f; } }
    if (g_cdPal || g_vwHold) f.bright = 1.0f;   /* (the start countdown, the editor's viewer: undimmed) */    f.target = t; f.w = tw; f.h = th; f.doClear = 1;   /* transparent: the background (sky) shows through */
    f.crisp = getenv("RR_W3SOFT") == NULL;   /* the ground's grain as the game's (unfiltered near texels); test switch RR_W3SOFT=1: filtered */
    { PF_T0(pfL); W3Live(); PF_ADD(PF_LIVE, pfL); }
    if (g_w3lo >= 0) { f.staticBatches = g_w3sb; f.nStatic = g_w3snb; f.liveBatches = g_w3lb; f.nLive = g_w3lnb; }
    else if (g_w3compiled) { W3StaticCut(); f.staticBatches = g_w3sb; f.nStatic = g_w3snb; }   /* (the compiled race: the stretch in view) */
    else { f.staticBatches = g_w3b; f.nStatic = g_w3nb; }   /* (no stretch yet: nothing - the renderer has no static mesh then) */
    WxWorld(&f);   /* time of day / weather: tint, fog, snow (weather.inc) */
    f.sun[3] = WxSunDir(fwd, f.right, f.sun);   /* the sun on the buildings' walls (render3d.h) */
    f.shadow = 0;   /* (the buildings' shadows - the sun's shadow map, W3SunShadowMap - are off: removed for now, user 2026-11-15) */
    if (!getenv("RR_NOSHMAP") && !g_w3InTunnel) W3SunShadowMap(&f, eye, fwd);   /* (none in a tunnel: user 2026-12-31 "there should be no shadows in any tunnel") */ g_w3ShMapOn = f.shadow > 0;   /* (on again, user 2026-12-31 "apply the shadows in more places and walls" / "safety guards, walls? go for it": the flat ground shadows - W3BldgShadows - could not fall on a wall; test switch RR_NOSHMAP=1) */
    if (f.puddles > 0 && g_vid.refl && !getenv("RR_W3NOREFL")) {   /* rain: the puddles mirror the world, in the plane of the road a little ahead (test switch RR_W3NOREFL=1: the sky only) */
        float a[3]; C3_PointF(&g_w3c, W3Fr(), p + 2.0, g_w3camB ? W3MidB(p + 2.0) : C3_RoadMid(&g_w3c, p + 2.0), 0, a); f.reflect = 1; f.reflectY = a[1]; }
    {   /* per-frame geometry of the world pass: trams, then the light halos (their point lights into f) */
        static R3Vert *cv; static int ccap; static R3Batch cb[68 + 256]; int i, nb = 0, nv = 0, need, nh;
        static int grRoom = 24000; int grN = g_w3ngr && g_vid.grass && !W3GrassGpu(&f, eye) ? grRoom : 0;   /* (room for the grass, doubled when a frame fills it - the furthest tufts wait for the next: it was W3_GRMAX always, 130 MB in one block - on Pacific Highway,
                                                                    whose course nearly fills a 32-bit game's memory, sometimes not to be had: no gulls, shadows, halos that race; 2026-12-25) */
        need = W3_TRAMVX + W3_BVX + W3_BDV + W3_GVX + 12 * 128 + 18 * 400 + 12 * 24 + 512 * 6 * W3_SHL * W3_SHW + W3_BLDGVX + grN * 6 + 6 * (16 + 210 * 12) + 6 * W3_PUFFN + 6 * 4000 + (W3ObstShowOn() ? W3_OBSTVX : 0);   /* (trams, halos, the casters' and the buildings' shadows, grass, broken hydrants, chimney smoke; the hitboxes) */
        W3HydCheck(p);   /* (a rider on a fire hydrant breaks it) */
        if (ccap < need) { free(cv); ccap = need; cv = (R3Vert *)malloc(sizeof(R3Vert) * ccap); if (!cv) { static int said; ccap = 0; if (!said++) LOG("world3d: no memory for the frame's extras (%d vertices)", need); } }
        if (cv) {
            PF_T0(pfX);   /* (RR_PROFILE: extras - grass included) */
            {   int nt = W3Trams(cv + nv, W3_TRAMVX, vp); if (nt > 0) { cb[nb].first = nv; cb[nb].count = nt; cb[nb].tex = W3TramTex(); cb[nb].alpha = 0; nb++; nv += nt; } }   /* (trams) */
            if (W3SolidTex() >= 0) { int nr = W3Boulders(cv + nv, W3_BVX, vp); if (nr > 0) { cb[nb].first = nv; cb[nb].count = nr; cb[nb].tex = W3BoulderTex(); cb[nb].alpha = 0; nb++; nv += nr; }
                if (g_w3nbdv > 0 && nv + g_w3nbdv <= ccap) { memcpy(cv + nv, g_w3bdv, sizeof(R3Vert) * g_w3nbdv); cb[nb].first = nv; cb[nb].count = g_w3nbdv; cb[nb].tex = W3SolidTex(); cb[nb].alpha = 0; nb++; nv += g_w3nbdv; } }   /* (falling boulders, their snow) */
            if (W3SolidTex() >= 0) { int ng = W3Birds(cv + nv, W3_GVX, vp); if (ng > 0) { cb[nb].first = nv; cb[nb].count = ng; cb[nb].tex = g_w3gull3d ? W3SolidTex() : W3GullTex(); cb[nb].alpha = 0; nb++; nv += ng; } }   /* (seagulls) */
            if (W3SolidTex() >= 0) { int ns = W3Signals(cv + nv, 12 * 128, vp); if (ns > 0) { cb[nb].first = nv; cb[nb].count = ns; cb[nb].tex = W3SolidTex(); cb[nb].alpha = 3; nb++; nv += ns; } }   /* (the traffic lights' lit lamps: added as the halos - batch alpha 3 - so they shine at night) */
            if (grN && W3GrassTex() >= 0) { PF_T0(pfG); LARGE_INTEGER g0, g1, gf; int ng; QueryPerformanceCounter(&g0); ng = W3Grass(cv + nv, grN * 6, eye); if (ng + 12 > grN * 6 && grRoom < W3_GRMAX) { grRoom *= 2; if (grRoom > W3_GRMAX) grRoom = W3_GRMAX; } QueryPerformanceCounter(&g1); QueryPerformanceFrequency(&gf);
                g_grLast = ng / 6; g_grLastMs = (float)((g1.QuadPart - g0.QuadPart) * 1000.0 / gf.QuadPart); PF_ADD(PF_GRASS, pfG); if (ng > 0) { cb[nb].first = nv; cb[nb].count = ng; cb[nb].tex = W3GrassTex(); cb[nb].alpha = 0; nb++; nv += ng; } }   /* grass tufts on the green ground */
            nv += W3HydDraw(cv, nv, nv + 6 * (16 + 210 * 12), cb, &nb, 64 + 180, eye);   /* broken hydrants: the stumps, the water */
            if (g_blN && W3PuffTex() >= 0) { int nk = W3FlareGeo(cv + nv, 6 * 1000, eye, fwd, 1); if (nk > 0) { cb[nb].first = nv; cb[nb].count = nk; cb[nb].tex = W3PuffTex(); cb[nb].alpha = 6; nb++; nv += nk; } }   /* (the finish's flare smoke) */
            if (g_blN && W3GlowTex() >= 0) { int nk = W3FlareGeo(cv + nv, 6 * 3000, eye, fwd, 0); if (nk > 0) { cb[nb].first = nv; cb[nb].count = nk; cb[nb].tex = W3GlowTex(); cb[nb].alpha = 3; nb++; nv += nk; } }   /* (its sparks, glows, fireworks: added) */
            if (W3PuffTex() >= 0) { int nk = W3Smoke(cv + nv, 6 * W3_PUFFN, eye); if (nk > 0) { cb[nb].first = nv; cb[nb].count = nk; cb[nb].tex = W3PuffTex(); cb[nb].alpha = 6; nb++; nv += nk; } }   /* (the factories' chimney smoke: render3d.h batch alpha 6 - blended over, depth tested, no colour key) */
            nv += W3BldgShadows(&f, cv, nv, nv + W3_BLDGVX < ccap - 18 * 400 ? nv + W3_BLDGVX : ccap - 18 * 400, p, cb, &nb, 64 + 200);   /* (the buildings' first: the stencil darkens a pixel once, the trees' fall into them) */
            nv += W3CasterShadows(&f, cv, nv, ccap - 18 * 400, p, cb, &nb, 64 + 200);   /* trees, lamps, poles: shadows on the ground (before the halos) */
            if (W3ObstShowOn() && W3SolidTex() >= 0 && nb < 64 + 250) { int no = W3ObstShow(cv + nv, ccap - nv - 18 * 400 > W3_OBSTVX ? W3_OBSTVX : ccap - nv - 18 * 400, vp); if (no > 0) { cb[nb].first = nv; cb[nb].count = no; cb[nb].tex = W3SolidTex(); cb[nb].alpha = 6; nb++; nv += no; } }   /* (the hitboxes: RR_SHOWOBST, W3ObstShow) */

            g_fkN = 0; nh = W3Lights(&f, cv + nv, ccap - nv - (int)(sizeof g_fkV / sizeof g_fkV[0]), p, eye, w, h);
            if (g_fkN > 0 && W3GlowTex() >= 0 && nv + (nh > 0 ? nh : 0) + g_fkN <= ccap) { int at = nv + (nh > 0 ? nh : 0); memcpy(cv + at, g_fkV, sizeof(R3Vert) * g_fkN); cb[nb].first = at; cb[nb].count = g_fkN; cb[nb].tex = W3GlowTex(); cb[nb].alpha = 5; nb++; } else g_fkN = 0;   /* (the fork signs' glow, under the added lights) */
            if (nh > 0 && g_vid.halos && W3GlowTex() >= 0) { cb[nb].first = nv; cb[nb].count = nh; cb[nb].tex = W3GlowTex(); cb[nb].alpha = 3; nb++; }
            nv += (nh > 0 ? nh : 0) + g_fkN;
            PF_ADD(PF_EXTRAS, pfX);
            if (nb) { f.dyn = cv; f.nDyn = nv; f.dynBatches = cb; f.nDynBatches = nb; } }
    }
    SDL_FlushRenderer(g_ren);
    memcpy(g_w3eye, eye, sizeof g_w3eye); memcpy(g_w3fw, fwd, sizeof g_w3fw); g_w3rt[0] = f.right[0]; g_w3rt[1] = 0; g_w3rt[2] = f.right[2];
    if (getenv("RR_W3HITTEST")) { static int fc; int j; if (++fc % 60 == 0) for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_PLAYER) { RR_HitFx(g_w3s[j].id); break; } }   /* test switch RR_W3HITTEST=1: the player hit every 60 frames */
    if (getenv("RR_W3PARRYTEST")) { static int fc; int j, o = -1; if (++fc % 45 == 0) { for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_PLAYER) o = j;   /* test switch RR_W3PARRYTEST=1: a parry at the player every 45 frames (blocked every other) */
            if (o >= 0) { for (j = 0; j < g_w3ns; j++) if (g_w3s[j].kind == RRO_RIDER && g_w3s[j].id != g_w3s[o].id) break; RR_ParryFx(g_w3s[o].id, j < g_w3ns ? g_w3s[j].id : 0, (fc / 45) & 1 ? 2 : 1); } } }
    if (g_blHitN) W3BloodSpawn(vp, &f);   /* blood from riders hit this frame */
    W3ParrySpawn(vp);   /* sparks off a blocked / parried blow (every frame: it keeps the player's riding box) */
    W3Splash(&f, vp, w);   /* rain: water from the tyres in puddles; dirt / grass off the tarmac */
    W3Flares(vp);   /* the finish's flares and sparklers (above) */
    W3SeaSpray(vp); W3FallMist(vp);   /* mist where the waterfalls crash down (above) */
    W3TunnelPlanes(&f, vp);   /* a tunnel's darkness, between its openings (above) */
    g_w3snowNow = f.snow;
    if (f.snow > 0) { g_tkW = w; g_tkH = h; TkUpdate(&f, vp, eye, fwd); f.tracks = g_tkSrv; f.flat = g_tbSrv; f.trackScale = 1.0f / (TK_N * TK_CELL); f.trackAmt = 0.85f; }   /* snow tracks (above) */
    else g_tkInit = 0;
    { int q; for (q = 0; q < 4; q++) g_w3cullW[q] = f.vp[q * 4 + 3]; g_w3cullD = f.fadeEnd > f.fadeStart ? f.fadeEnd : 0; }
    if (g_w3lo >= 0) f.liveBatches = W3Cull(&g_w3sgL[g_w3sgCur], f.liveBatches, NULL, &f.nLive, f.reflect, f.reflectY);
    else if (g_w3compiled) f.staticBatches = W3Cull(&g_w3sgS, f.staticBatches, g_w3sbi, &f.nStatic, f.reflect, f.reflectY);
    { PF_T0(pfR); R3_Render(&g_w3r, &f); PF_ADD(PF_RENDER, pfR); }
    { static int ns = -1; if (ns < 0) ns = getenv("RR_W3NOSHADOW") != NULL; g_w3NoShadow = ns; }
    if (!g_vwHold) { PF_T0(pfS); W3Sprites(t, w, h, tw, th, f.vp, vp, &f); PF_ADD(PF_SPRITES, pfS); WxSprayDraw(&f); WxRainDraw(&f, fwd); }   /* the game's remaining polygons, depth-tested against the world */
    {   /* the VR Goggles charm (user 2026-12-20): where each listed rider is drawn this frame (picture space w x h) - labelled over his head after the world is on the screen */
        int i; g_vrN = 0;
        if (g_cmHaveProg && g_cmProg.vrN > 0) for (i = 0; i < g_cmProg.vrN && i < RRV_MAX && g_vrN < RRV_SHOWN; i++) { float x0, y0, x1, y1;
            if (W3SprBox(g_cmProg.vrId[i], &x0, &y0, &x1, &y1) && x1 > 0 && x0 < w && y1 > 0 && y0 < h) { g_vrLab[g_vrN].x = (x0 + x1) * 0.5f; g_vrLab[g_vrN].y = y0; g_vrLab[g_vrN].sz = x1 - x0; g_vrLab[g_vrN].hp = g_cmProg.vrHp[i]; g_vrLab[g_vrN].gang = g_cmProg.vrGang[i]; g_vrN++; } } }
    {   /* the bounties' targets in the picture (gpuscene.inc BtLabels) */
        int i; float x0, y0, x1, y1; g_btLabN = 0;
        if (g_cmHaveProg) for (i = 0; i < g_cmProg.btN && i < RRB_MAX && g_btLabN < BT_SHOWN; i++) if (W3SprBox(g_cmProg.btId[i], &x0, &y0, &x1, &y1) && x1 > 0 && x0 < w && y1 > 0 && y0 < h) {
            g_btLab[g_btLabN].x = (x0 + x1) * 0.5f / w; g_btLab[g_btLabN].y = y0 / h; g_btLab[g_btLabN].sz = (x1 - x0) / w; g_btLab[g_btLabN].kind = g_cmProg.btKind[i]; g_btLab[g_btLabN].gang = g_cmProg.btGang[i]; g_btLabN++; } }
    {   /* the scanner's chasers: who of them is in the picture, and where the player's bike is (gpuscene.inc GpuChaserHud) */
        int i; float x0, y0, x1, y1; g_chMeX = 0.5f; g_chMeY = 0.68f;
        if (g_cmHaveProg) {
            if (W3SprBox(g_cmProg.meId, &x0, &y0, &x1, &y1)) { g_chMeX = (x0 + x1) * 0.5f / w; g_chMeY = (y0 + y1) * 0.5f / h; }
            for (i = 0; i < g_cmProg.chN && i < 4; i++) g_chSeen[i] = W3SprBox(g_cmProg.chId[i], &x0, &y0, &x1, &y1) && x1 > w * 0.01f && x0 < w * 0.99f && y1 > 0 && y0 < h * 0.88f; }
        if (g_cmHaveProg) for (i = 0; i < 3; i++) g_wgSeen[i] = g_cmProg.wingHp[i] >= 0 && W3SprBox(g_cmProg.wingId[i], &x0, &y0, &x1, &y1) && x1 > w * 0.01f && x0 < w * 0.99f && y1 > 0 && y0 < h * 0.88f; }
    W3TaserFind(w, h);
    g_w3ns = 0;
    {   SDL_Texture *shown = g_w3tex; int uw = (int)(w * g_gpuOutScale + 0.5f), uh = (int)(h * g_gpuOutScale + 0.5f); static int off = -1;
        if (off < 0) off = getenv("RR_NOFSR") != NULL;   /* (test switch RR_NOFSR=1: stretched, as before 2026-12-25) */
        SDL_FlushRenderer(g_ren); R3_GpuMark(&g_w3r, 4);
        if (!off && (tw < uw || th < uh) && uw <= 8192 && uh <= 8192) {
            if (!g_w3up || g_w3uw != uw || g_w3uh != uh) { if (g_w3up) SDL_DestroyTexture(g_w3up); g_w3uw = uw; g_w3uh = uh;
                if ((g_w3up = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, uw, uh)) != NULL) SDL_SetTextureBlendMode(g_w3up, SDL_BLENDMODE_BLEND_PREMULTIPLIED); }
            if (g_w3up) { if (R3_Upscale(&g_w3r, t, (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(g_w3up), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL), 0.9f)) shown = g_w3up; } }
        R3_GpuMark(&g_w3r, 5);
        SDL_RenderTexture(g_ren, shown, NULL, r); }
    W3TaserBolt(r, w); W3StarDraw(r, w); W3AimDraw(r, r->w / (float)w);
    if (g_vrN > 0) {   /* (the labels: a symbol, a bar, the percent - sized by the rider's size on the screen) */
        float k = r->w / (float)w; int i;
        for (i = 0; i < g_vrN; i++) { float cx = r->x + g_vrLab[i].x * k, top = r->y + g_vrLab[i].y * k, bw = g_vrLab[i].sz * k * 0.6f, hp = g_vrLab[i].hp / 100.0f; SDL_FColor c; int gw, gh; SDL_Texture *gt = NULL;
            if (bw < 16) bw = 16; if (bw > 56) bw = 56;   /* (and a third smaller again - user 2026-12-23 "reduce the size of the symbol and health bar"; before that: all of it a third smaller - user 2026-12-22 "with the vr headset can you reduce the icons abit") */
            c = g_vrLab[i].hp > 50 ? (SDL_FColor){ 0.3f, 0.9f, 0.35f, 1 } : g_vrLab[i].hp > 20 ? (SDL_FColor){ 1, 0.8f, 0.2f, 1 } : (SDL_FColor){ 1, 0.25f, 0.2f, 1 };
            ExQuad(cx - bw / 2 - 1, top - 6, cx + bw / 2 + 1, top - 6, 5, (SDL_FColor){ 0, 0, 0, 0.75f });
            if (hp > 0) ExQuad(cx - bw / 2, top - 6, cx - bw / 2 + bw * hp, top - 6, 3, c);
            if (g_vrLab[i].gang >= 1 && g_vrLab[i].gang <= 8) { char gk[16]; _snprintf(gk, sizeof gk, "gang_%d", g_vrLab[i].gang); gt = HudPic(gk, &gw, &gh); }
            else if (g_vrLab[i].gang == RRV_COP) gt = HudPic("vr_police", &gw, &gh); else if (g_vrLab[i].gang == RRV_ASS) gt = HudPic("vr_assassin", &gw, &gh); else if (g_vrLab[i].gang == RRV_OWN) { gt = RcLogoTex(&gw, &gh); if (!gt) { char gk[16]; _snprintf(gk, sizeof gk, "gang_%d", g_hrGameRow >= 1 && g_hrGameRow <= 8 ? g_hrGameRow : 1); gt = HudPic(gk, &gw, &gh); } }   /* (no logo of his own chosen: his character's symbol) */
            if (gt) { float sz = bw * 0.34f < 11 ? 11 : bw * 0.34f > 19 ? 19 : bw * 0.34f, f = sz / (float)(gw > gh ? gw : gh); SDL_FRect d; d.w = gw * f; d.h = gh * f; d.x = cx - d.w / 2; d.y = top - 10 - d.h;
                SDL_SetTextureColorMod(gt, 255, 255, 255); SDL_SetTextureAlphaMod(gt, 255); SDL_RenderTexture(g_ren, gt, NULL, &d); } } } }
