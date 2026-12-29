/* "Slightly upscaled" sprites and textures (included by rrddraw.c after RR_SetRoadPosPtrs).  Always on with the widescreen mod
 * (no option; test switch RR_HDTEX=0/1 overrides).  Pictures made with Stable Diffusion (Fooocus img2img, denoise 0.46, all views of a
 * family on one canvas: analysis\cars_hd\README.md) at exactly 4 x the original size, alpha = the original's colour key:
 *   <dir>\hd\t<track>\<NAME>.png          every texture / sprite of the track (track 1..5 = g_raceTrack)
 *   <dir>\hd\cars\<CARFILE>\<NAME>.png    traffic cars (the track's Data\Cars\<CARFILE>.CAR: tbl_trackCarFiles[track - 1])
 *   <dir>\hd\horizons\<NAME>.png          sky panoramas (hdsky.inc)
 * <dir> as for the menu strips (menuwide.inc MwDirs: RR_WIDE_DIR, <exe folder>\mod\widescreen, mod\widescreen).  The rider / bike sprites are never replaced
 * (they are recoloured per rider through a palette remap: analysis\RIDER_COLOURS.md).  A picture whose size is not 4 x the texture's is ignored. ---- */
static int g_hdPolice;   /* HdTexFind: looking up a police rider tile (gpuscene.inc GpuTexFor) */
static int g_hdGen = 1;   /* +1 when the setting changes: GpuTexFor rebuilds its textures */
static int HdTexOn(void)
{   static int env = -2; if (env == -2) { const char *e = getenv("RR_HDTEX"); env = (e && *e) ? (*e != '0') : -1; }
    return (env >= 0 ? env : VidHdArt()) && GpuWanted(); }   /* (always with a widescreen art folder: the pictures live there) */
static int HdTrack(void) { int t = g_hdTrackHint ? g_hdTrackHint : g_posTrack ? *g_posTrack : 0; return t >= 1 && t <= 5 ? t : 0; }

typedef struct HdEntry { int track; char name[9]; int w, h; DWORD hash; DWORD *px; } HdEntry;   /* px = 4w x 4h ARGB, NULL = no picture; hash = of the original's indices (HdTexFind) */
#define HD_CACHE 4096
static HdEntry g_hdCache[HD_CACHE]; static int g_hdN;

/* a picture file decoded: ARGB, transparent texels given their neighbours' colour (below); *ow x *oh its size.  No game state, no LOG: the preload's worker threads run it */
static DWORD *HdDecode(const char *path, int *ow, int *oh)
{   SDL_Surface *s = SDL_LoadPNG(path), *c; DWORD *px = NULL; int y;
    if (!s) return NULL;
    c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s);
    if (!c) return NULL;
    *ow = c->w; *oh = c->h;
    if ((px = (DWORD *)malloc((size_t)c->w * c->h * 4)) != NULL) {
        int x, pass, W = c->w, H = c->h;
        for (y = 0; y < H; y++) memcpy(px + (size_t)y * W, (const BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)W * 4);
        for (pass = 0; pass < 3; pass++) {   /* transparent texels take their opaque neighbours' colour (no dark fringe when filtered) */
            int changed = 0;
            for (y = 0; y < H; y++) for (x = 0; x < W; x++) { DWORD *p = &px[(size_t)y * W + x]; int n = 0, r = 0, g = 0, b = 0, k; static const int dx[4] = { -1, 1, 0, 0 }, dy[4] = { 0, 0, -1, 1 };
                if (*p & 0xFF000000u || (*p & 0x00FFFFFFu)) continue;
                for (k = 0; k < 4; k++) { int xx = x + dx[k], yy = y + dy[k]; DWORD q; if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue; q = px[(size_t)yy * W + xx]; if (!(q & 0xFF000000u) && !(q & 0x00FFFFFFu)) continue; r += (q >> 16) & 255; g += (q >> 8) & 255; b += q & 255; n++; }
                if (n) { r /= n; g /= n; b /= n; if (!(r | g | b)) b = 1; *p = ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b; changed = 1; } }
            if (!changed) break; }
    }
    SDL_DestroySurface(c);
    return px; }

/* (2026-12-21, "keep the Steam Deck at 60 fps ... can you just preload during loading?": decoding a picture's PNG the first time the race showed it was a ~5 ms hitch on the game thread.
   The race load decodes the track's own pictures - hd\t<track> and hd\cars\<car file> - on four worker threads (HdPreload, with the lamps); HdLoad then takes the decoded picture
   from there, by its path, the first time it is asked for it) */
typedef struct HdPre { char path[MAX_PATH]; DWORD *px; int W, H; } HdPre;
static HdPre *g_hdPre; static int g_hdPreN; static volatile LONG g_hdPreNext;
static DWORD WINAPI HdPreThread(LPVOID p) { int i; (void)p; while ((i = (int)InterlockedIncrement(&g_hdPreNext) - 1) < g_hdPreN) g_hdPre[i].px = HdDecode(g_hdPre[i].path, &g_hdPre[i].W, &g_hdPre[i].H); return 0; }
static void HdPreAdd(const char *dir, int *cap)
{   WIN32_FIND_DATAA fd; char pat[MAX_PATH]; HANDLE h;
    if (!dir || !dir[0]) return;
    _snprintf(pat, sizeof pat - 1, "%s\\*.png", dir); pat[sizeof pat - 1] = 0;
    if ((h = FindFirstFileA(pat, &fd)) == INVALID_HANDLE_VALUE) return;
    do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (g_hdPreN >= *cap) { HdPre *q; *cap = *cap ? *cap * 2 : 512; if (!(q = (HdPre *)realloc(g_hdPre, sizeof(HdPre) * (size_t)*cap))) break; g_hdPre = q; }
        _snprintf(g_hdPre[g_hdPreN].path, MAX_PATH - 1, "%s\\%s", dir, fd.cFileName); g_hdPre[g_hdPreN].path[MAX_PATH - 1] = 0; g_hdPre[g_hdPreN].px = NULL; g_hdPreN++;
    } while (FindNextFileA(h, &fd));
    FindClose(h); }
static const char *HdTrackDir(void); static const char *HdCarDir(int t);   /* (below) */
static void HdPreload(void)
{   int i, cap = 0, t = HdTrack(); HANDLE th[4]; DWORD t0 = GetTickCount(); unsigned long bytes = 0; int ok = 0;
    for (i = 0; i < g_hdPreN; i++) free(g_hdPre[i].px);   /* (the last race's leftovers) */
    g_hdPreN = 0; g_hdPreNext = 0; free(g_hdPre); g_hdPre = NULL;
    if (!t || !HdTexOn()) { LOG("hd textures: no preload (track %d, HD textures %s)", t, HdTexOn() ? "on" : "off"); return; }
    HdPreAdd(HdTrackDir(), &cap); HdPreAdd(HdCarDir(t), &cap);
    if (!g_hdPreN) { LOG("hd textures: no preload, no pictures found for track %d (%s)", t, HdTrackDir()); return; }
    for (i = 0; i < 4; i++) th[i] = CreateThread(NULL, 0, HdPreThread, NULL, 0, NULL);
    for (i = 0; i < 4; i++) if (th[i]) { WaitForSingleObject(th[i], INFINITE); CloseHandle(th[i]); }
    for (i = 0; i < g_hdPreN; i++) if (g_hdPre[i].px) { ok++; bytes += (unsigned long)g_hdPre[i].W * g_hdPre[i].H * 4; }
    LOG("hd textures: %d of %d pictures of track %d decoded at the load (%lu MB) in %lu ms", ok, g_hdPreN, t, bytes >> 20, (unsigned long)(GetTickCount() - t0)); }
/* the pictures a batch of course textures wants, decoded together on all cores (world3d.inc W3TexAhead): HdTexFind with g_hdPlan set only notes the file; HdPlanRun; HdTexFind again */
static HdPre g_hdPl[64]; static int g_hdPlN, g_hdPlan;
static void HdPlanOne(int i, void *ctx) { HdPre *p = (HdPre *)ctx + i; p->px = HdDecode(p->path, &p->W, &p->H); }
static void HdPlanAdd(const char *path)
{   int i; for (i = 0; i < g_hdPreN; i++) if (g_hdPre[i].px && !_stricmp(g_hdPre[i].path, path)) return;
    for (i = 0; i < g_hdPlN; i++) if (!_stricmp(g_hdPl[i].path, path)) return;
    if (g_hdPlN < 64) { memset(&g_hdPl[g_hdPlN], 0, sizeof g_hdPl[0]); strcpy(g_hdPl[g_hdPlN++].path, path); } }
static void HdPlanRun(void) { C3_ParFor(HdPlanOne, g_hdPlN, g_hdPl); }
static void HdPlanDone(void) { int i; for (i = 0; i < g_hdPlN; i++) free(g_hdPl[i].px); g_hdPlN = 0; }
/* the asphalt pictures' lavender (the original's palette: ~85 80 93) taken out as render3d.h does on the road itself - verges, side streets, a fork's gap and kerb faces wear the same pictures and lay
   purple beside the grey road (user 2026-12-28, the sweep's 2, 3, 4 and 11).  Painted lines (saturated or bright) kept.  RR_PURPLEROAD=1 as before */
static void HdGreyRoad(const char *path, DWORD *px, int n)
{   static const char *const k[] = { "PLAIN", "WHITE", "YELLOW", "START16", "RRSCURB", "SECTCURB", "SIDCRSS", "SIDLANE", "RRSSTA" }; static int off = -1; const char *b = strrchr(path, '\\'); int i;
    if (off < 0) off = getenv("RR_PURPLEROAD") != NULL;
    if (off || !b) return;
    for (i = 0; i < 9; i++) if (!_strnicmp(b + 1, k[i], strlen(k[i]))) break;
    if (i == 9) return;
    for (i = 0; i < n; i++) { int R = px[i] >> 16 & 255, G = px[i] >> 8 & 255, B = px[i] & 255, mx = R > G ? R : G, mn = R < G ? R : G; float w, y;
        if (B > mx) mx = B; if (B < mn) mn = B;
        w = (0.13f - (mx - mn) / 255.0f) / 0.08f; if (w <= 0) continue; if (w > 1) w = 1; w = w * w * (3 - 2 * w) * 0.9f; y = R * 0.30f + G * 0.59f + B * 0.11f;
        R = (int)(R + (y * 0.96f - R) * w + 0.5f); G = (int)(G + (y - G) * w + 0.5f); B = (int)(B + (y * 1.09f - B) * w + 0.5f); px[i] = (px[i] & 0xff000000u) | (DWORD)R << 16 | (DWORD)G << 8 | (DWORD)B; } }
static DWORD *HdLoad(const char *path, int w, int h)
{   DWORD *px = NULL; int i, W = 0, H = 0;
    for (i = 0; i < g_hdPlN; i++) if (g_hdPl[i].px && !_stricmp(g_hdPl[i].path, path)) { px = g_hdPl[i].px; W = g_hdPl[i].W; H = g_hdPl[i].H; g_hdPl[i].px = NULL; break; }
    if (!px)
    for (i = 0; i < g_hdPreN; i++) if (g_hdPre[i].px && !_stricmp(g_hdPre[i].path, path)) { px = g_hdPre[i].px; W = g_hdPre[i].W; H = g_hdPre[i].H; g_hdPre[i].px = NULL; break; }   /* (decoded at the load) */
    if (!px) px = HdDecode(path, &W, &H);
    if (!px) return NULL;
    if (W != 4 * w || H != 4 * h) { LOG("hd texture: %s is %dx%d, expected %dx%d - not used", path, W, H, 4 * w, 4 * h); free(px); return NULL; }
    HdGreyRoad(path, px, W * H); return px; }

/* hashes.txt of a picture folder: "<file> <hash>" per picture, hash = FNV-1a 32 of the ORIGINAL texture's w*h palette indices.  A track can hold
   two different textures with the same name (files <NAME>@<set>...): the one whose hash matches the texture being drawn is used */
typedef struct HdHash { char file[40]; char name[9]; DWORD hash; } HdHash;
typedef struct HdDir { char path[MAX_PATH]; HdHash *h; int n, loaded; } HdDir;
static HdDir g_hdDirs[13];   /* [0..5] hd\t<track>, [6..11] hd\cars\<file of track>, [12] hd\police (every track) */
static void HdDirLoad(HdDir *dd, const char *sub)
{   int d; FILE *f = NULL; char line[128];
    dd->loaded = 1; dd->path[0] = 0;
    if (g_mwNDir < 0) MwDirs();
    for (d = 0; d < g_mwNDir && !dd->path[0]; d++) { char p[MAX_PATH]; DWORD at; _snprintf(p, sizeof p - 1, "%s\\hd\\%s", g_mwDir[d], sub); p[sizeof p - 1] = 0;
        at = GetFileAttributesA(p); if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) strcpy(dd->path, p); }
    if (!dd->path[0]) return;
    { char p[MAX_PATH]; _snprintf(p, sizeof p - 1, "%s\\hashes.txt", dd->path); p[sizeof p - 1] = 0; f = fopen(p, "r"); }
    if (!f) return;
    while (fgets(line, sizeof line, f)) { HdHash x; unsigned hv; char *at; memset(&x, 0, sizeof x);
        if (sscanf(line, "%39s %x", x.file, &hv) != 2) continue;
        x.hash = hv; strncpy(x.name, x.file, 8); if ((at = strchr(x.name, '@')) != NULL) *at = 0;
        if (!(dd->n & 255)) { HdHash *q = (HdHash *)realloc(dd->h, sizeof(HdHash) * (dd->n + 256)); if (!q) break; dd->h = q; }
        dd->h[dd->n++] = x; }
    fclose(f); LOG("hd textures: %s (%d pictures)", dd->path, dd->n); }
/* the file in folder dd for name nm / original hash hs: 1 = found (out), 0 = none (with hashes.txt: the name is listed but no picture matches) */
static int HdDirPick(HdDir *dd, const char *nm, DWORD hs, char *out)
{   int i, named = 0; DWORD at;
    if (!dd->path[0]) return 0;
    for (i = 0; i < dd->n; i++) if (!strcmp(dd->h[i].name, nm)) { named = 1; if (dd->h[i].hash == hs) { _snprintf(out, MAX_PATH - 1, "%s\\%s.png", dd->path, dd->h[i].file); out[MAX_PATH - 1] = 0; return 1; } }
    if (named) return 0;   /* (another texture of that name: not this one) */
    _snprintf(out, MAX_PATH - 1, "%s\\%s.png", dd->path, nm); out[MAX_PATH - 1] = 0;   /* (no hashes.txt / not listed: by name) */
    at = GetFileAttributesA(out); return at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY); }

/* a picture this track's folder lacks: another track's of the very same original (name and hash) - the Pacific's bushy trees, dirt heaps and boulders stayed the original's blocks (2026-12-29); not the
   ground's (each track's own colours).  RR_OLDHDPICK=1 as before */
static int HdDirOther(int t, const char *nm, DWORD hs, char *out)
{   static int old = -1; int o, i; char sub[16]; if (old < 0) old = getenv("RR_OLDHDPICK") != NULL;
    if (old || t < 1 || t > 5 || !strncmp(nm, "HILL", 4) || !strncmp(nm, "SAND", 4) || !strncmp(nm, "CLIFF", 5)) return 0;
    for (i = 0; i < g_hdDirs[t].n; i++) if (g_hdDirs[t].h[i].hash == hs) return 0;   /* (listed here: left out on purpose) */
    for (o = 1; o <= 5; o++) { if (o == t) continue; if (!g_hdDirs[o].loaded) { _snprintf(sub, sizeof sub - 1, "t%d", o); sub[sizeof sub - 1] = 0; HdDirLoad(&g_hdDirs[o], sub); }
        for (i = 0; i < g_hdDirs[o].n; i++) if (g_hdDirs[o].h[i].hash == hs && !strcmp(g_hdDirs[o].h[i].name, nm)) return HdDirPick(&g_hdDirs[o], nm, hs, out) && GetFileAttributesA(out) != INVALID_FILE_ATTRIBUTES; }
    return 0; }

/* the mod's picture folder of this track ("" = none: no mod, not in a race) - world3d.inc loads the broken hydrants' stumps from it */
static const char *HdTrackDir(void)
{   int t = HdTrack(); char sub[16];
    if (!t || !HdTexOn()) return "";
    if (!g_hdDirs[t].loaded) { _snprintf(sub, sizeof sub - 1, "t%d", t); sub[sizeof sub - 1] = 0; HdDirLoad(&g_hdDirs[t], sub); }
    return g_hdDirs[t].path; }
/* the 4x picture of texture name8 (8 chars, may lack the NUL) of size w x h with these palette indices (pitch bytes per row) on this track, NULL = none */
static const DWORD *HdTexFind(const char *name8, int w, int h, const BYTE *bits, int pitch)
{   static const char *const car[6] = { "", "CITY", "HIWAY", "MEDLY", "NAPA", "CANYN" };
    char nm[9], path[MAX_PATH], sub[32]; int i, x, y, t = HdTrack(); unsigned k; HdEntry *e; DWORD hs = 2166136261u;
    if (!t || !name8 || !name8[0] || w <= 0 || h <= 0 || !bits) return NULL;
    if (g_hdPolice) t = 9;   /* (the police rider's raw tiles: one set for every track, hd\police - its own cache entries) */
    for (i = 0; i < 8 && name8[i] && name8[i] != ' '; i++) nm[i] = (char)toupper((unsigned char)name8[i]);
    nm[i] = 0; if (!i) return NULL;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) hs = (hs ^ bits[(size_t)y * pitch + x]) * 16777619u;
    for (k = (unsigned)t * 31u, i = 0; nm[i]; i++) k = k * 131u + (unsigned char)nm[i];
    k ^= (unsigned)(w * 7 + h * 13) ^ hs;
    for (i = 0; i < 64; i++) { e = &g_hdCache[(k + i) % HD_CACHE];
        if (!e->name[0]) break;
        if (e->track == t && e->w == w && e->h == h && e->hash == hs && !strcmp(e->name, nm)) return e->px; }
    if (i == 64 || g_hdN >= HD_CACHE * 3 / 4) return NULL;   /* (cache full: originals) */
    if (g_hdPlan) {   /* (only which file: HdPlanAdd) */
        if (t == 9) return NULL;
        if (!g_hdDirs[t].loaded) { _snprintf(sub, sizeof sub - 1, "t%d", t); sub[sizeof sub - 1] = 0; HdDirLoad(&g_hdDirs[t], sub); }
        if (!g_hdDirs[6 + t].loaded) { _snprintf(sub, sizeof sub - 1, "cars\\%s", car[t]); sub[sizeof sub - 1] = 0; HdDirLoad(&g_hdDirs[6 + t], sub); }
        if (HdDirPick(&g_hdDirs[t], nm, hs, path) || HdDirPick(&g_hdDirs[6 + t], nm, hs, path) || HdDirOther(t, nm, hs, path)) HdPlanAdd(path);
        return NULL; }
    e->track = t; strcpy(e->name, nm); e->w = w; e->h = h; e->hash = hs; e->px = NULL; g_hdN++;
    if (t == 9) { if (!g_hdDirs[12].loaded) HdDirLoad(&g_hdDirs[12], "police");
        if (HdDirPick(&g_hdDirs[12], nm, hs, path)) e->px = HdLoad(path, w, h); }
    else {
        if (!g_hdDirs[t].loaded) { _snprintf(sub, sizeof sub - 1, "t%d", t); sub[sizeof sub - 1] = 0; HdDirLoad(&g_hdDirs[t], sub); }
        if (!g_hdDirs[6 + t].loaded) { _snprintf(sub, sizeof sub - 1, "cars\\%s", car[t]); sub[sizeof sub - 1] = 0; HdDirLoad(&g_hdDirs[6 + t], sub); }
        if (HdDirPick(&g_hdDirs[t], nm, hs, path) || HdDirPick(&g_hdDirs[6 + t], nm, hs, path) || HdDirOther(t, nm, hs, path)) e->px = HdLoad(path, w, h); }
    if (!e->px && getenv("RR_HDLOG")) LOG("hd texture: no picture for %s %dx%d hash %08x (track %d)", nm, w, h, (unsigned)hs, t);   /* RR_HDLOG=1: which textures stay original */
    return e->px; }

/* more traffic cars (user, 2026-11-15: "make more 6-7 variety of cars with fooocus"; analysis\cars_hd\variants\variants.py): a car family's views
   repainted - another colour, another model of the same shape - as <dir>\hd\cars\<CARFILE>\v<k>\<NAME>.png, k = 1, 2 ...  Each car on the road
   is shown as its family's original or one of these (gpuscene.inc GpuCarVariant) */
#define HD_NVAR 8
static void HdNameOf(const char *name8, char *nm) { int i; for (i = 0; i < 8 && name8[i] && name8[i] != ' '; i++) nm[i] = (char)toupper((unsigned char)name8[i]); nm[i] = 0; }
static const char *HdCarDir(int t)   /* the track's car folder ("" = none) */
{   static const char *const car[6] = { "", "CITY", "HIWAY", "MEDLY", "NAPA", "CANYN" }; char sub[32];
    if (t < 1 || t > 5) return "";
    if (!g_hdDirs[6 + t].loaded) { _snprintf(sub, sizeof sub - 1, "cars\\%s", car[t]); sub[sizeof sub - 1] = 0; HdDirLoad(&g_hdDirs[6 + t], sub); }
    return g_hdDirs[6 + t].path; }
static int HdCarVariants(const char *name8)   /* how many variants the texture of this name has on this track (0 = none) */
{   static struct { int track; char name[9]; int n; } c[128]; static int nc; char nm[9], p[MAX_PATH]; int t = HdTrack(), i, k;
    HdNameOf(name8, nm); if (!t || !nm[0] || !HdCarDir(t)[0]) return 0;
    for (i = 0; i < nc; i++) if (c[i].track == t && !strcmp(c[i].name, nm)) return c[i].n;
    for (k = 1; k <= HD_NVAR; k++) { _snprintf(p, sizeof p - 1, "%s\\v%d\\%s.png", g_hdDirs[6 + t].path, k, nm); p[sizeof p - 1] = 0; if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) break; }
    if (nc < 128) { c[nc].track = t; strcpy(c[nc].name, nm); c[nc].n = k - 1; nc++; }
    return k - 1; }
static const DWORD *HdCarVariantPx(const char *name8, int w, int h, int var)   /* variant var's 4x picture (cached), NULL = none */
{   static struct { int track, var, w, h; char name[9]; DWORD *px; } c[256]; static int nc; char nm[9], p[MAX_PATH]; int t = HdTrack(), i;
    HdNameOf(name8, nm); if (!t || !nm[0] || var < 1 || !HdCarDir(t)[0]) return NULL;
    for (i = 0; i < nc; i++) if (c[i].track == t && c[i].var == var && c[i].w == w && c[i].h == h && !strcmp(c[i].name, nm)) return c[i].px;
    if (nc >= 256) return NULL;
    _snprintf(p, sizeof p - 1, "%s\\v%d\\%s.png", g_hdDirs[6 + t].path, var, nm); p[sizeof p - 1] = 0;
    c[nc].track = t; c[nc].var = var; c[nc].w = w; c[nc].h = h; strcpy(c[nc].name, nm); c[nc].px = HdLoad(p, w, h);
    return c[nc++].px; }
