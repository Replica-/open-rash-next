/* hdrider.inc - Game Options > HD Rider (included by rrddraw.c after hdtex.inc; True 3D races only, drawing only - nothing here changes the game state).
 * Every rider tile (RrGpuQuad.riderSprite = its HiBob sprite) is drawn from a 4x picture instead of the game's 8-bit tile:
 *   - the pictures: the sprites redrawn with Fooocus (analysis\rider_hd: rider.py prep / post), all in one colour scheme (row 0), true colour;
 *   - colours: not the palette's.  Each picture comes with a part map (helmet, jacket, stripes, trousers, bike - from the template's slots, ridercol.inc
 *     g_rcLo / g_rcHi; the tail lamp and the fixed slots keep the picture's own colours) and every part is repainted in the rider's own bright colour,
 *     shaded by the picture's brightness (relative to the part's mean brightness in the pictures, hdrider.txt "yref").  Computer riders: a bright scheme
 *     per colour row (RrGpuQuad.riderRow), so riders are told apart at a glance; the player: Change clothes (ridercol.inc RcPartPick) - a custom colour
 *     as it is, a scheme or "own" as that row's bright scheme;
 *   - moves: when a rider's sprite changes from A to B, the next frames show in-between pictures (RIFE, analysis\rider_hd: rife.py) before B itself -
 *     one (the half-way picture) for steering and fights, up to three spread over the frames B is usually held for slower moves (tumbling, running back,
 *     lifting the bike); pairs whose pictures do not overlap well (unrelated poses) cut as before.  An in-between picture is drawn in B's frame on a
 *     larger canvas (B's origin at ox, oy): the quad is extended over it, symmetrically across (W3MapObj centres the player on its lateral) and never
 *     below B's foot, so the rider does not move; GpuTex lox / loy tell the lamp code where B's own pixels are.
 * Files (mod\hdrider: RR_HDRIDER_DIR, <exe folder>\mod\hdrider, <cwd>\mod\hdrider): hdrider.txt (index), s<NNN>.png / l<NNN>.png (picture / part map
 * of sprite NNN, exactly 4x), m<A>_<B>_<k>.png / n<A>_<B>_<k>.png (in-between k of A -> B and its part map, 4x the canvas).
 * Part maps: grey value = part * 40 (0 = keep the picture's colour, 1 helmet, 2 jacket, 3 stripes, 4 trousers, 5 bike).
 * Test switch RR_HDRIDER=0 / 1 instead of the setting; RR_HRLOG=1 logs the pictures as they are made. */
#define HR_SPR 736                  /* (the HiBob sprites 0..325, then the guard poses HR_GUARD_L / _R: HrGuardPose, then the katana canvases 328..335: weapons.inc WP_KATSLOT,
                                       then the weapon guard and its block reaction 336..345: HR_BLK) */
#define HR_BLK 336                  /* the guard with a weapon (pose 176, the arm lowered 40 degrees) and the reaction to a blow turned, the left arm: 336 the guard, 337 hit (the arm
                                       level, the body leant 6 degrees away), 338 (raised, leant 12), 339 (raised, leant 6), 340 (level, upright); 341..345 the same mirrored -
                                       analysis\rider_hd\block\install_block.py */
#define HR_BLK_N 5
#define HR_KICK 346                 /* a gun's kick: the stretched arm of 178, 197, 193 (three each) driven back - the elbow down, the forearm up by 11, 21, 30 degrees, the hand back by a sixth of his reach -, the body as it was, on the same canvas -
                                       analysis\rider_hd\gunkick\bend.py */
#define HR_GUN 388                  /* a gun in hand, the rider sitting as he rides (user 2026-12-24 "remove the pose leaning when they have a gun"): picture 3 with one arm out, a 3D arm
                                       rendered in Blender ("would a 3d blender version of the arm make more sense"), G3_N pictures for the left arm, then the right: 0..18 aimed, 0 (to the side) .. 93 degrees round
                                       (gun3d.inc g_g3Az); 19.. the kick, 3 strengths at every second of them; 49.. on its way up, 4 heights at every third - analysis\rider_hd\gun3d; RR_OLDGUNPOSE=1: the punch's leaning body */
#define HR_AIM 355                  /* the arm that aims the secondary weapon (178, 197, 193: 11 each) swung from the side to straight ahead, 10 degrees a picture, the last two higher (a kick) -
                                       analysis\rider_hd\aim\aim.py (user 2026-12-24 "dynamically raise the arm and move the arm to target whats in front") */
#define HR_GUARD_L 326              /* the block / parry pose, the left arm up (pose 85 without its chain: analysis\rider_hd\block\block.py) */
#define HR_GUARD_R 327              /* the same mirrored, the right arm up */
#define HR_PARTS 6
#define HR_MIDS 2048
#define HR_TEX 4096                 /* textures (one per picture and colours; ~0.7 MB each with its mip levels), reused after 120 scenes unused (the player's:
                                       HrKeep) - room for the player's whole set with every weapon (HrPreload, ~2500) and the field's */
#define HR_PROBE 64                 /* (slots looked at from a key's own) */
static int g_hrNWork;               /* worker threads (HrWorker): the CPU's threads less one, 2 .. 6 - HrPreload's pictures at ~12 ms each */
#define HR_LOADED 96                /* pictures held decoded, ~0.6 MB each (a 32-bit process: the least recently used is dropped, read again when needed) */
#define HR_RIDERS 128
#define HR_FOOTREF (-26.9)          /* (HrQuad: the upright pose's tyre this many road units from the road line W3OrigAt gives) */
typedef struct HrPic { int w, h, ox, oy; DWORD *px; BYTE *lab; int bad; unsigned used; int foot; float tyx, tyy; float lean; float wpa[8]; int busy, loading;
    BYTE *mkb; float bka[9]; SDL_Texture *mkt; } HrPic;   /* (mkb: the pose's mask, 2w x 2h bytes, and mkt its texture; bka: the back's place - HrMaskBuild, weapons.inc WpBackAnchor / WpHandMask) */   /* (lean: how far the lowest row of the picture lies from the tile's middle, in sprite pixels - the leaning poses' tyre is out to one side: HrFootFind) */   /* (wpa: where the stop sign hangs on the back - weapons.inc WpBackDraw / WpBackSign) */   /* (foot: 1 + the lowest opaque row of px under its middle - the tyre; 0 not known) */   /* w, h, ox, oy in sprite pixels; px / lab: 4w x 4h */
static int RcPartPick(int part, unsigned *rgb); static int g_rcChar, g_rcPaint;   /* ridercol.inc */
typedef struct HrMid { short a, b, n; HrPic pic[3]; } HrMid;
typedef struct HrTex { GpuTex t; DWORD key; unsigned keep; } HrTex;   /* (keep: 1 + the race (g_w3texGen) it is the player's in - HrKeep) */
typedef struct HrRider { unsigned id; int cur, prev; unsigned start, seen; int ok; } HrRider;   /* (ok: + 1 the last pose drawn from a picture - HrQuad's fallback for a computer rider) */
static char g_hrDir[MAX_PATH]; static int g_hrState;   /* 0 = not looked yet, 1 = installed, -1 = not */
static HrPic g_hrBkp[HR_SPR];   /* the swings' and the weapon guard's back: only the place and the mask of it (bka, mkt) - the long gun stays on his back while his hand is busy (weapons.inc WpBackGun) */
static HrPic g_hrSpr[HR_SPR]; static float g_hrYref[HR_PARTS];
static HrMid g_hrMid[HR_MIDS]; static int g_hrNMid;
static HrTex g_hrTex[HR_TEX]; static HrRider g_hrRider[HR_RIDERS];

static void HrIndex(void)
{   FILE *f; char p[MAX_PATH + 16], l[160]; int i;
    for (i = 1; i < HR_PARTS; i++) g_hrYref[i] = 0.5f;
    _snprintf(p, sizeof p - 1, "%s\\hdrider.txt", g_hrDir); p[sizeof p - 1] = 0;
    if (!(f = fopen(p, "r"))) return;
    while (fgets(l, sizeof l, f)) { int a, b, n, ox, oy, w, h; float y;
        ox = oy = 0;   /* (a picture on a canvas larger than the game's tile, the tile at ox, oy: the foot on the ground, 47 / 54 / 60 - analysis\rider_hd\boot\boot.py) */
        if (sscanf(l, "sprite %d %d %d %d %d", &a, &w, &h, &ox, &oy) >= 3 && a >= 0 && a < HR_SPR) { g_hrSpr[a].w = w; g_hrSpr[a].h = h; g_hrSpr[a].ox = ox; g_hrSpr[a].oy = oy; }
        else if (sscanf(l, "yref %d %f", &a, &y) == 2 && a > 0 && a < HR_PARTS && y > 0.02f) g_hrYref[a] = y;
        else if (sscanf(l, "mid %d %d %d %d %d %d %d", &a, &b, &n, &ox, &oy, &w, &h) == 7 && g_hrNMid < HR_MIDS && n >= 1 && n <= 3) {
            HrMid *m = &g_hrMid[g_hrNMid++]; m->a = (short)a; m->b = (short)b; m->n = (short)n;
            for (i = 0; i < n; i++) { m->pic[i].w = w; m->pic[i].h = h; m->pic[i].ox = ox; m->pic[i].oy = oy; } } }
    fclose(f);
    LOG("hdrider: %s, %d in-between sets", g_hrDir, g_hrNMid); }
static int HrInstalled(void)
{   if (!g_hrState) { const char *e = getenv("RR_HDRIDER_DIR"); char c[3][MAX_PATH]; int i, n = 0;
        if (e && *e) { strncpy(c[n], e, MAX_PATH - 1); c[n++][MAX_PATH - 1] = 0; }
        { char ex[MAX_PATH], *s; GetModuleFileNameA(NULL, ex, sizeof ex); if ((s = strrchr(ex, '\\')) != NULL) { *s = 0; _snprintf(c[n], MAX_PATH - 1, "%s\\mod\\hdrider", ex); c[n++][MAX_PATH - 1] = 0; } }
        strcpy(c[n++], "mod\\hdrider");
        g_hrState = -1;
        for (i = 0; i < n; i++) { char p[MAX_PATH + 16]; _snprintf(p, sizeof p - 1, "%s\\hdrider.txt", c[i]); p[sizeof p - 1] = 0;
            if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) { strcpy(g_hrDir, c[i]); g_hrState = 1; HrIndex(); break; } } }
    return g_hrState > 0; }
static int HrWanted(void)   /* the pictures are there (ridercol.inc: the Change clothes preview) - HD Rider is always on (user, 2026-12-20: "NO low res rendering
                               versions for any sprite"; the Game Options row and g_vid.hdRider are gone from use); test switch RR_HDRIDER=0: off */
{   static int env = -2;
    if (env == -2) { const char *e = getenv("RR_HDRIDER"); env = (e && *e) ? (*e != '0') : -1; }
    return env != 0 && HrInstalled(); }
static int HrOn(void) { return g_w3On && HrWanted(); }

/* ---- the worker thread (HrWorker): it reads the pictures, repaints them in a rider's colours and makes the mip levels - ~12 ms a picture, too long for
   the game's frame; the game's thread only uploads the finished levels (HrTex).  Jobs: a lock-free ring (state 0 free, 1 queued, 2 working, 3 done,
   4 failed), written by the game's thread before it is queued, by the worker before it is done.  The decoded pictures and their LRU are the worker's only */
static HrPic *g_hrLoaded[HR_LOADED]; static int g_hrNLoaded; static unsigned g_hrClock;
static CRITICAL_SECTION g_hrCs;   /* (HR_WORKERS workers: the decoded pictures, their LRU and busy counts - HrLoad - under it; a job claimed with InterlockedCompareExchange) */
/* (worker, HrLoad) each picture's tyre row - the lowest opaque row under its middle (HrQuad sets the pose on the road by it): worked out here, where the
   picture's pixels are the worker's own; HrQuad read them on the game's thread while the worker could free them (its LRU, HrLoad) - a rare crash, read
   past a freed px (test_3d highway_win, 2026-12-06) */
static void HrFootFind(HrPic *p)
{   int W = 4 * p->w, H = 4 * p->h, x, y, f = 0, xa = W * 3 / 10, xb = W * 7 / 10;
    static int wide = -1; if (wide < 0) { const char *e = getenv("RR_HRFOOTWIDE"); wide = e && *e == '1'; }
    if (p->lab) { double sx = 0; int nb = 0, bc;   /* the swings (140..142, 155..161: an arm and a weapon out to one side) have the bike well off the tile's middle - the middle's
    lowest row was the arm's, the pose taken for floating and the whole bike pushed 10..20 pixels down into the road (user, 2026-12-04 "the animation is offsetting the
    entire bike"): the window then round the bike's own middle (part map 5), as wide */
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) if (p->lab[y * W + x] == 5 && (p->px[y * W + x] >> 24) > 128) { sx += x; nb++; }
    if (nb > 200 && ((bc = (int)(sx / nb)) < W * 42 / 100 || bc > W * 58 / 100)) { xa = bc - W / 5; xb = bc + W / 5; if (xa < 0) xa = 0; if (xb > W) xb = W; } }
    for (y = H - 1; y >= 0 && !f; y--) for (x = wide ? 0 : xa; x < (wide ? W : xb); x++) if ((p->px[y * W + x] >> 24) > 128) { f = y + 1; break; }   /* (test switch RR_HRFOOTWIDE=1: the lowest row across the
    whole width - a leaning pose's tyre reaches lower left or right of the middle (9 / 14 / 15 / 20: 41..52 rows), but placed by that the leaning bike stood ~9 pixels
    higher on the road than the game draws it and looked to float over its shadow; the middle's row puts it where the game has it, and its shadow is slid onto the
    road instead: world3d.inc W3Sprites, the riders' shadows, user 2026-12-03 "the more it leans the more it floats off the ground") */
    p->foot = f ? f : -1;
    {   int wr = 0, yy, xx, nc = 0; double sx2 = 0;   /* the lean: the middle of the lowest 3 opaque rows across the whole width, its distance from the tile's middle (sprite pixels) */
        for (yy = H - 1; yy >= 0 && !wr; yy--) for (xx = 0; xx < W; xx++) if ((p->px[yy * W + xx] >> 24) > 128) { wr = yy + 1; break; }
        if (wr >= 3) for (yy = wr - 3; yy < wr; yy++) for (xx = 0; xx < W; xx++) if ((p->px[yy * W + xx] >> 24) > 128) { sx2 += xx; nc++; }
        p->lean = nc ? (float)(fabs(sx2 / nc - W / 2.0) / 4.0) : 0;
        {   int x0 = W, x1 = -1, c0 = nc ? (int)(sx2 / nc) : W / 2;   /* the back tyre on the road: the middle of the lowest 12 rows (3 sprite pixels) within 40 of the lowest row's own middle (not a kicking boot
                                                                         beside it), 0..1 of the canvas - HrQuad's pivot.  The lowest thing in every on-bike picture, the attacks' too (all 119 looked at) */
            for (yy = wr > 12 ? wr - 12 : 0; yy < wr; yy++) for (xx = c0 > 40 ? c0 - 40 : 0; xx < W && xx <= c0 + 40; xx++) if ((p->px[yy * W + xx] >> 24) > 128) { if (xx < x0) x0 = xx; if (xx > x1) x1 = xx; }
            p->tyx = x1 >= x0 ? (x0 + x1 + 1) / (2.0f * W) : 0.5f; p->tyy = wr / (float)H; } } }
static int HrRiding(int spr) { return (spr >= 0 && spr <= 240) || (spr >= 252 && spr <= 255); }   /* (on the bike: the riding poses, upright to laid over, and the attacks - punches, kicks, grabs, weapons, the guard, user
                                                       2026-12-22 "do the rest of the frames - all the attacking frames"; not the falls, 241.., nor the climb back on, 309..) */
/* the screen place of point (X, Y) (0..1) of a w x h picture on quad q */
static void HrPoint(const RrGpuQuad *q, int w, int h, float X, float Y, float *px, float *py)
{   float x[4] = { 0 }, y[4] = { 0 }, uL = q->u[0], uR = q->u[0], vT = q->v[0], vB = q->v[0], S, V; int k;   /* (corners: (s, t) at s + 2t) */
    for (k = 1; k < 4; k++) { if (q->u[k] < uL) uL = q->u[k]; if (q->u[k] > uR) uR = q->u[k]; if (q->v[k] < vT) vT = q->v[k]; if (q->v[k] > vB) vB = q->v[k]; }
    for (k = 0; k < 4; k++) { int c = (q->u[k] > (uL + uR) * 0.5f) + 2 * (q->v[k] > (vT + vB) * 0.5f); x[c] = q->x[k]; y[c] = q->y[k]; }
    S = uR - uL > 0.5f ? (X * w - uL) / (uR - uL) : 0.5f; V = vB - vT > 0.5f ? (Y * h - vT) / (vB - vT) : 1;
    *px = (1 - S) * (1 - V) * x[0] + S * (1 - V) * x[1] + (1 - S) * V * x[2] + S * V * x[3];
    *py = (1 - S) * (1 - V) * y[0] + S * (1 - V) * y[1] + (1 - S) * V * y[2] + S * V * y[3]; }
/* the part map's rim (user note 2026-12-22 track 1 piece 59 "theres some random bits of pink on the riders uniform"): along the silhouette the maps leave a pixel or two
   as 0 (keep) where the art is still its own red suit / blue helmet - repainted white, those showed as pink edging at the shoulders and knees.  A coloured keep pixel (its
   channels > 50 apart) goes to the part 4 around it whose mean colour is nearest its own (the bike, 5, one of them: a red speck by the green fairing is suit, a green one
   bike), if that is helmet / jacket / stripes / trousers and within 90 and those parts are 40 % of the opaque pixels around; two passes, so a patch fills in from its edge.  analysis\shop\lab_strays2.py: 91,000 such pixels
   near the suit after the first try (a 60 % share of the parts around - the bike beside a knee kept it under), 36,000 left with this, mostly the bike's own edge */
static void HrLabRim(const DWORD *px, BYTE *lab, int W, int H)
{   int x, y, i, j, pass; BYTE *o;
    if (getenv("RR_NOLABRIM")) return;   /* (test switch RR_NOLABRIM=1: the maps as they are - before / after pictures) */
    if (!(o = (BYTE *)malloc((size_t)W * H))) return;
    for (pass = 0; pass < 2; pass++) { memcpy(o, lab, (size_t)W * H);
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) { DWORD s = px[y * W + x]; int r = (s >> 16) & 255, g = (s >> 8) & 255, b = s & 255, mx, mn, cnt[6] = { 0 }, sr[6] = { 0 }, sg[6] = { 0 }, sb[6] = { 0 }, best = 0; float bd = 90.0f * 90.0f;
        if (o[y * W + x] || !(s >> 24)) continue;
        mx = r > g ? (r > b ? r : b) : (g > b ? g : b); mn = r < g ? (r < b ? r : b) : (g < b ? g : b); if (mx - mn <= 50) continue;
        int op = 0;
        for (j = -4; j <= 4; j++) for (i = -4; i <= 4; i++) { int xx = x + i, yy = y + j, k; DWORD t;
            if (xx < 0 || yy < 0 || xx >= W || yy >= H || !((t = px[yy * W + xx]) >> 24)) continue;
            op++; k = o[yy * W + xx]; if (k < 1 || k > 5) continue;
            cnt[k]++; sr[k] += (t >> 16) & 255; sg[k] += (t >> 8) & 255; sb[k] += t & 255; }
        for (i = 1; i <= 5; i++) if (cnt[i] >= 3) { float dr = r - (float)sr[i] / cnt[i], dg = g - (float)sg[i] / cnt[i], db = b - (float)sb[i] / cnt[i], d = dr * dr + dg * dg + db * db;
            if (d < bd) { bd = d; best = i; } }
        if (best >= 1 && best <= 4 && 10 * (cnt[1] + cnt[2] + cnt[3] + cnt[4]) >= 4 * op) lab[y * W + x] = (BYTE)best; } }   /* (and mostly among the rider's parts: the bike's
                                                                    amber indicators by the knees, as near in colour to the art's orange suit, went white with it - user 2026-12-22 "you broke the
                                                                    yellow indicator light"; analysis\shop\rim_changes.py RIMSHARE=0.4 shows what changes) */
    free(o); }
/* the suit's edges the maps missed (user 2026-12-22 "on the rider theres alot of white now on it and the jacket has lost abit of detail"): the maps stop in blocks short of the arms' and
   thighs' outline, and what they leave keeps the art's own white leather - white patches down the arms of every rider.  Grown out from the jacket over pale keep pixels (brightest
   channel 115 up, channels within 60 - not the bars, gloves, tyres), at most 18 pixels, then from the trousers / yoke (4) over washed-out red ones - not amber: the indicators.
   RR_NOLABPALE=1: as before */
static void HrLabPale(const DWORD *px, BYTE *lab, int W, int H)
{   int x, y, i, j, part, n, m, k, pass; int *q;
    if (getenv("RR_NOLABPALE") || !(q = (int *)malloc((size_t)W * H * sizeof *q))) return;
    for (part = 2; part <= 4; part += 2) { n = 0;
        for (y = 1; y < H - 1; y++) for (x = 1; x < W - 1; x++) { DWORD s = px[y * W + x]; int r = (s >> 16) & 255, g = (s >> 8) & 255, b = s & 255, mx, mn;
            if (lab[y * W + x] || !(s >> 24)) continue;
            mx = r > g ? (r > b ? r : b) : (g > b ? g : b); mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            if (part == 2 ? mx >= 115 && mx - mn <= 60 : mx >= 70 && r - b > 20 && r - g > 20 && g - b < 35) q[n++] = y * W + x; }
        for (pass = 0; pass < (part == 2 ? 18 : 24) && n; pass++) {   /* (a ring a pass: marked 0x80 first, so a pass goes one pixel only) */
            for (k = m = 0, i = n; k < i; k++) { int c = 0, a, o = q[k]; for (j = -W; j <= W; j += W) for (a = -1; a <= 1; a++) c += lab[o + j + a] == part;
                if (c >= (part == 2 ? 3 : 2)) { lab[o] = (BYTE)(part | 0x80); m++; } }
            if (!m) break;
            for (k = 0, n = 0; k < i; k++) if (lab[q[k]] & 0x80) lab[q[k]] = (BYTE)part; else q[n++] = q[k]; } }
    free(q); }
static int HrDecode(HrPic *q, const char *pic, const char *lab)   /* q's picture and part map read (q: the worker's own copy, no lock) */
{   char a[MAX_PATH + 32], b[MAX_PATH + 32]; DWORD *l = NULL; int i, n = 16 * q->w * q->h, W = 0, H = 0;
    _snprintf(a, sizeof a - 1, "%s\\%s.png", g_hrDir, pic); a[sizeof a - 1] = 0; _snprintf(b, sizeof b - 1, "%s\\%s.png", g_hrDir, lab); b[sizeof b - 1] = 0;
    q->lab = NULL;
    if (!(q->px = HdDecode(a, &W, &H)) || W != 4 * q->w || H != 4 * q->h || !(l = HdDecode(b, &W, &H)) || W != 4 * q->w || H != 4 * q->h || !(q->lab = (BYTE *)malloc((size_t)n))) {
        if (q->px) LOG("hdrider: %s / %s: %dx%d, expected %dx%d - not used", pic, lab, W, H, 4 * q->w, 4 * q->h);
        free(l); free(q->px); q->px = NULL; return 0; }
    for (i = 0; i < n; i++) { int v = ((l[i] & 255) + 20) / 40; q->lab[i] = (BYTE)(v < HR_PARTS ? v : 0); }
    HrLabRim(q->px, q->lab, W, H); HrLabPale(q->px, q->lab, W, H); free(l); return 1; }
/* (worker) p's picture decoded, held for this worker (busy): 1.  The reading is done outside the lock (2026-12-25, user: "10 seconds is along time": it was inside - six workers, one
   picture at a time, 8 .. 10 s for the player's 767); another worker wanting the same picture waits for it.  0: a missing / wrong file, not tried again */
static int HrLoad(HrPic *p, const char *pic, const char *lab)
{   HrPic q; int i, ok;
    for (;;) { EnterCriticalSection(&g_hrCs);
        if (p->px) { p->used = ++g_hrClock; p->busy++; LeaveCriticalSection(&g_hrCs); return 1; }
        if (p->bad || p->w <= 0 || p->h <= 0) { LeaveCriticalSection(&g_hrCs); return 0; }
        if (!p->loading) { p->loading = 1; q = *p; LeaveCriticalSection(&g_hrCs); break; }
        LeaveCriticalSection(&g_hrCs); Sleep(1); }
    ok = HrDecode(&q, pic, lab); if (ok && !q.foot) HrFootFind(&q);
    EnterCriticalSection(&g_hrCs);
    if (ok && g_hrNLoaded == HR_LOADED) { int o = -1; for (i = 0; i < HR_LOADED; i++) if (!g_hrLoaded[i]->busy && (o < 0 || g_hrLoaded[i]->used < g_hrLoaded[o]->used)) o = i;   /* (busy: another worker paints it) */
        if (o < 0) { free(q.px); free(q.lab); p->loading = 0; LeaveCriticalSection(&g_hrCs); return 0; }
        free(g_hrLoaded[o]->px); free(g_hrLoaded[o]->lab); g_hrLoaded[o]->px = NULL; g_hrLoaded[o]->lab = NULL; g_hrLoaded[o] = g_hrLoaded[--g_hrNLoaded]; }
    if (ok) { if (!p->foot) { p->tyx = q.tyx; p->tyy = q.tyy; p->lean = q.lean; p->foot = q.foot; }
        p->px = q.px; p->lab = q.lab; p->used = ++g_hrClock; p->busy++; g_hrLoaded[g_hrNLoaded++] = p; }
    else p->bad = 1;
    p->loading = 0; LeaveCriticalSection(&g_hrCs); return ok; }
static HrMid *HrMidFor(int a, int b)
{   int i;
    if (a == 21 && b == 20) {   /* (laid over -> the steepest lean: the two pictures do not overlap well, the blend is a patchwork of the rider's and the bike's colours - a cut instead, user 2026-12-22
                                   "can you fix the glitch please".  Its slot in the table stays: the ids of the cached pictures count on it.  RR_OLDMID2120=1 as before) */
        static int old = -1; if (old < 0) old = getenv("RR_OLDMID2120") != NULL; if (!old) return NULL; }
    for (i = 0; i < g_hrNMid; i++) if (g_hrMid[i].a == a && g_hrMid[i].b == b) return &g_hrMid[i]; return NULL; }

/* ---- colours */
static unsigned HrHsv(float h, float s, float v)
{   float r, g, b, f, p, q, t; int i; h = fmodf(h, 1.0f); if (h < 0) h += 1; i = (int)(h * 6); f = h * 6 - i; p = v * (1 - s); q = v * (1 - s * f); t = v * (1 - s * (1 - f));
    switch (i % 6) { case 0: r = v; g = t; b = p; break; case 1: r = q; g = v; b = p; break; case 2: r = p; g = v; b = t; break; case 3: r = p; g = q; b = v; break; case 4: r = t; g = p; b = v; break; default: r = v; g = p; b = q; }
    return ((unsigned)(r * 255 + 0.5f) << 16) | ((unsigned)(g * 255 + 0.5f) << 8) | (unsigned)(b * 255 + 0.5f); }
/* the bright scheme of colour row r: parts 1 helmet, 2 jacket, 3 stripes, 4 trousers, 5 bike */
static unsigned HrScheme(int r, int part)
{   if (r == 15) return part == 1 ? 0x0c0c0eu : part == 3 ? 0x2a2a2eu : 0x141416u;   /* (row 15: an assassin - the whole bike and rider black, src\race\rules.c) */
    if (r == 8) return part == 1 || part == 3 ? 0xf4f4f4u : part == 4 ? HrHsv(0.0f, 0.9f, 0.42f) : part == 5 ? HrHsv(0.99f, 0.92f, 0.92f) : HrHsv(0.0f, 0.95f, 1.0f);   /* (row 8: the Gonzo Canucks,
        Mike's gang, in Canada's red and white - user, 2026-12-20 "Canucks and giants look way too similiar ... change the uniform to red"; was lime, next to the Giants' green) */
    static const float jh[15] = { 0.0f, 0.60f, 0.33f, 0.15f, 0.08f, 0.83f, 0.50f, 0.75f, 0.25f, 0.92f, 0.46f, 0.12f, 0.55f, 0.97f, 0.70f };   /* red, blue, green, yellow, orange, magenta, cyan, purple, lime, pink, teal, gold, sky, crimson, violet */
    float h = jh[(r % 15 + 15) % 15]; int light = h > 0.1f && h < 0.56f;   /* (yellow .. cyan: light jackets get dark stripes) */
    if (r == 4 && part == 1) return HrHsv(0.0f, 0.88f, 0.95f);   /* (row 4: the Brew Devils' helmet red, not the opposite hue's blue - user, 2026-12-20) */
    if (r == 1 && part == 1) return HrHsv(0.63f, 0.9f, 0.42f);   /* (row 1: the Villains' helmet dark blue - user, 2026-12-20) */
    if (r == 5 && (part == 1 || part == 5)) return 0xff1493u;   /* (row 5: the Rebel Punks' helmet and bike hot pink - user, 2026-12-20) */
    if (r == 2 && part == 1) return 0xc3b091u;   /* (row 2: the Giants' helmet khaki - user, 2026-12-20) */
    if (r == 6 && part == 1) return 0x1ee8c8u;   /* (row 6: the Wolves MC's helmet aqua, a little greener than the cyan jacket - user, 2026-12-20) */
    if (r == 7 && part == 3) return 0xc58cffu;   /* (row 7: the Gypsy Jokers' stripes purple - a light one, to show on the violet jacket - user, 2026-12-20) */
    switch (part) {
    case 1: return HrHsv(h + 0.5f, 0.85f, 1.0f);   /* helmet: the opposite hue */
    case 2: return HrHsv(h, 0.95f, 1.0f);
    case 3: return light ? 0x181818u : 0xf4f4f4u;
    case 4: return light ? 0x222226u : HrHsv(h, 0.9f, 0.45f);   /* trousers: the jacket's hue, dark (light jackets: black - a dark yellow is olive) */
    default: return HrHsv(h + 0.04f, 0.9f, 0.95f); } }
/* the game's Schmooze page (ui\menu_widgets.c): a gang's colours, part 1..5 (helmet, jacket, stripes, trousers, bike) as 0xRRGGBB in rgb[0..4] - the gang's colour row is its leader's */
__declspec(dllexport) int __stdcall RR_GangColours(int row, unsigned *rgb){ int p; if(!rgb) return 0; for(p=1;p<HR_PARTS;p++) rgb[p-1]=HrScheme(row,p); return 1; }
static unsigned HrPlayerColour(int row, int p)   /* the player's part p (1..5): Change clothes - a custom colour as it is, a scheme / own as that row's bright scheme */
{   unsigned rgb = 0; int k = RcPartPick(p - 1, &rgb); return k == 15 ? rgb : HrScheme(k >= 0 && k < 15 ? k : row, p); }
static int g_hrGameRow;   /* (below) */
static void HrColours(const RrGpuQuad *q, unsigned *c)   /* c[1..5] */
{   int p, row = q->riderRow >= 0 ? q->riderRow : 0;
    int pl = q->objKind == RRO_PLAYER || (q->objFlags & RRQ_MYBIKE) || (q->riderRow > 0 && q->riderRow == g_hrGameRow);   /* (or a wingman: only they share his colour row - user 2026-12-23 "your wingmen should match your colours") */   /* (the player's: him, or his bike left lying when he is thrown off - an object of its own, which came in the
                                                                    scheme's colours: user note 2026-12-13 Pacific Highway 2924 "the bike is the wrong colour here") */
    for (p = 1; p < HR_PARTS; p++) c[p] = pl ? HrPlayerColour(row, p) : HrScheme(row, p); }
/* the picture in the rider's colours: a part's pixel = its colour shaded by the picture's brightness there (brighter than the part's mean: towards white);
   the parts blend over 3 x 3 pixels (a quarter of an original pixel each way) - computed once where the 3 x 3 is all one part (most pixels) */
static void HrShade(DWORD s, int k, const unsigned *c, float Y, float *r, float *g, float *b)
{   unsigned cc; float f;
    if (!k) { *r += (s >> 16) & 255; *g += (s >> 8) & 255; *b += s & 255; return; }
    cc = c[k]; f = Y / g_hrYref[k];
    if (k == 2 && f < 1 && f > 0) f = powf(f, 2.4f);   /* (the jacket: the art's is white leather, its creases and seams only a few shades under it - lost in a bright colour; deepened) */
    if (f <= 1) { *r += ((cc >> 16) & 255) * f; *g += ((cc >> 8) & 255) * f; *b += (cc & 255) * f; }
    else { float t = (f - 1) * 0.6f; if (t > 1) t = 1;
        *r += ((cc >> 16) & 255) + (255 - ((cc >> 16) & 255)) * t; *g += ((cc >> 8) & 255) + (255 - ((cc >> 8) & 255)) * t; *b += (cc & 255) + (255 - (cc & 255)) * t; } }
/* the colours with more shape (user 2027-01-02 "can you make the colours look less flat", the softer of two previews; analysis\shop\rider_depth.py): a bright colour hardly changed over the white
   leather's few shades.  Each part is shaded towards the rider's edges and underneath, its creases are brought out against their own surroundings (HrDepth: a factor for every pixel), and a colour
   keeps some room under white for its highlights, its shadows a little richer (HrTab).  RR_OLDRIDERPAINT=1: as before */
#define HR_TN 1024
typedef struct HrTab { float tone[HR_PARTS][256], out[HR_PARTS][3][HR_TN]; } HrTab;   /* tone: the picture's brightness -> f; out: f (0 .. 2) -> the colour's channel 0 .. 255 */
static const float g_hrK[HR_PARTS][3] = { { 0, 0, 1 }, { 0.18f, 1.0f, 1.06f }, { 0.5f, 2.4f, 1.06f }, { 0.3f, 1.2f, 1.03f }, { 0.4f, 1.2f, 1.03f }, { 0.3f, 1.4f, 1.02f } };   /* edge shading, creases, level */
static void HrTabMake(HrTab *t, const unsigned *c)
{   int k, i, h;
    for (k = 1; k < HR_PARTS; k++) {
        for (i = 0; i < 256; i++) { float f = i / 255.0f / g_hrYref[k]; t->tone[k][i] = 0.86f * (f > 1 ? 1 + (f - 1) * 0.55f : powf(f, k == 2 ? 1.4f : 1.1f)); }
        for (h = 0; h < 3; h++) { float col = ((c[k] >> (16 - 8 * h)) & 255) / 255.0f;
            for (i = 0; i < HR_TN; i++) { float f = i * 2.0f / (HR_TN - 1), w = (f - 0.92f) * 0.85f, b = col * powf(f < 1 ? f : 1, 1 + 0.25f * (1 - col)); if (w < 0) w = 0; if (w > 0.8f) w = 0.8f;
                t->out[k][h][i] = 255 * (b + (1 - b) * w); } } } }
static void HrBox(const float *a, float *o, float *tmp, int w, int h, int r)   /* a box of 2r + 1 each way, twice (near enough a Gaussian); 0 outside */
{   int pass, x, y; const float n = 1.0f / (2 * r + 1);
    for (pass = 0; pass < 2; pass++) { const float *in = pass ? o : a;
        for (y = 0; y < h; y++) { const float *q = in + y * w; float s = 0; for (x = 0; x < r && x < w; x++) s += q[x];
            for (x = 0; x < w; x++) { if (x + r < w) s += q[x + r]; if (x - r - 1 >= 0) s -= q[x - r - 1]; tmp[y * w + x] = s * n; } }
        {   float *col = tmp + w * h; for (x = 0; x < w; x++) col[x] = 0;   /* (the columns, a row at a time) */
            for (y = 0; y < r && y < h; y++) for (x = 0; x < w; x++) col[x] += tmp[y * w + x];
            for (y = 0; y < h; y++) { if (y + r < h) for (x = 0; x < w; x++) col[x] += tmp[(y + r) * w + x]; if (y - r - 1 >= 0) for (x = 0; x < w; x++) col[x] -= tmp[(y - r - 1) * w + x];
                for (x = 0; x < w; x++) o[y * w + x] = col[x] * n; } } } }
static float *HrDepth(const HrPic *p, const float *Y)   /* W x H factors, or NULL (no memory) */
{   static const unsigned char group[HR_PARTS] = { 0, 1, 2, 2, 2, 3 };   /* (shaded as one body each: the helmet; jacket, stripes, trousers; the bike) */
    int W = 4 * p->w, H = 4 * p->h, N = W * H, i, k, g, pass; float *G = (float *)malloc((size_t)N * 4), *B = (float *)malloc(((size_t)N * 5 + W) * 4), *a, *m, *u, *v, *tmp;
    if (!G || !B) { free(G); free(B); return NULL; }
    a = B; m = B + N; u = B + 2 * N; v = B + 3 * N; tmp = B + 4 * N;
    for (i = 0; i < N; i++) G[i] = 1;
    for (pass = 0; pass < 2; pass++) for (k = 1; k < (pass ? HR_PARTS : 4); k++) {   /* pass 0: the groups' shape; 1: the parts' creases */
        const int mar = pass ? 10 : 24; int x0 = W, x1 = -1, y0 = H, y1 = -1, x, y, w, h;
        for (y = 0; y < H; y++) for (x = 0; x < W; x++) { int l = p->lab[y * W + x]; if (l >= HR_PARTS || (pass ? l : group[l]) != k) continue; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        if (x1 < 0) continue;
        x0 = x0 > mar ? x0 - mar : 0; y0 = y0 > mar ? y0 - mar : 0; x1 = x1 + mar < W ? x1 + mar : W - 1; y1 = y1 + mar < H ? y1 + mar : H - 1; w = x1 - x0 + 1; h = y1 - y0 + 1;   /* (only where the part is) */
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int q = (y + y0) * W + x + x0, l = p->lab[q], on = l < HR_PARTS && (pass ? l : group[l]) == k; m[y * w + x] = on ? 1.0f : 0; a[y * w + x] = on ? Y[q] : 0; }
        HrBox(m, u, tmp, w, h, pass ? 4 : 11); if (pass) HrBox(a, v, tmp, w, h, 4);
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int q = (y + y0) * W + x + x0, j = y * w + x; if (m[j] == 0) continue;
            if (pass) { float ref = g_hrYref[k] > 0.4f ? g_hrYref[k] : 0.4f, d = (Y[q] - v[j] / (u[j] + 1e-4f)) / ref; if (d < -0.3f) d = -0.3f; if (d > 0.3f) d = 0.3f; G[q] *= g_hrK[k][2] * (1 + g_hrK[k][1] * d); }
            else { float s = (u[j] - 0.5f) * 2, up = (y >= 6 ? u[j - 6 * w] : 0) - (y + 6 < h ? u[j + 6 * w] : 0); if (s < 0) s = 0; if (s > 1) s = 1; s = 1 - s; g = p->lab[q];
                G[q] *= (1 - g_hrK[g][0] * s * (0.7f + 0.3f * s)) * (1 - 0.22f * up); } } }
    free(B); return G; }
static DWORD *HrPaintDeep(const HrPic *p, const unsigned *c)
{   int W = 4 * p->w, H = 4 * p->h, N = W * H, x, y, i, j; DWORD *o = (DWORD *)malloc((size_t)N * 4); HrTab *t = (HrTab *)malloc(sizeof *t); float *Y = (float *)malloc((size_t)N * 4), *G = NULL;
    if (o && t && Y) { for (i = 0; i < N; i++) { DWORD s = p->px[i]; Y[i] = (0.299f * ((s >> 16) & 255) + 0.587f * ((s >> 8) & 255) + 0.114f * (s & 255)) / 255.0f; } G = HrDepth(p, Y); }
    if (!G) { free(o); free(t); free(Y); return NULL; }
    HrTabMake(t, c);
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) { int q = y * W + x, n = 0, cnt[HR_PARTS] = { 0 }, k; DWORD s = p->px[q]; float r[3] = { 0, 0, 0 };
        if (!(s >> 24)) { o[q] = s; continue; }
        for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) if (x + i >= 0 && y + j >= 0 && x + i < W && y + j < H) { k = p->lab[q + j * W + i]; cnt[k < HR_PARTS ? k : 0]++; n++; }   /* (the parts blend over 3 x 3, as in HrPaint) */
        for (k = 0; k < HR_PARTS; k++) if (cnt[k]) { float w = (float)cnt[k] / n; int f;
            if (!k) { r[0] += w * ((s >> 16) & 255); r[1] += w * ((s >> 8) & 255); r[2] += w * (s & 255); continue; }
            f = (int)(t->tone[k][(int)(Y[q] * 255 + 0.5f)] * G[q] * ((HR_TN - 1) / 2.0f) + 0.5f); if (f < 0) f = 0; if (f >= HR_TN) f = HR_TN - 1;
            r[0] += w * t->out[k][0][f]; r[1] += w * t->out[k][1][f]; r[2] += w * t->out[k][2][f]; }
        o[q] = (s & 0xff000000u) | ((DWORD)(r[0] + 0.5f) << 16) | ((DWORD)(r[1] + 0.5f) << 8) | (DWORD)(r[2] + 0.5f); }
    free(t); free(Y); free(G); return o; }
static DWORD *HrPaint(const HrPic *p, const unsigned *c)
{   int W = 4 * p->w, H = 4 * p->h, x, y; DWORD *o = (DWORD *)malloc((size_t)W * H * 4);
    {   static int old = -1; if (old < 0) { char e[4]; old = GetEnvironmentVariableA("RR_OLDRIDERPAINT", e, sizeof e) > 0 && e[0] == '1'; }
        if (!old) { DWORD *d = HrPaintDeep(p, c); if (d) { free(o); return d; } } }
    if (!o) return NULL;
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) { DWORD s = p->px[y * W + x]; int i, j, n = 0, k0 = p->lab[y * W + x], same = 1; float r = 0, g = 0, b = 0, Y;
        if (!(s >> 24)) { o[y * W + x] = s; continue; }
        Y = (0.299f * ((s >> 16) & 255) + 0.587f * ((s >> 8) & 255) + 0.114f * (s & 255)) / 255.0f;
        if (x > 0 && y > 0 && x < W - 1 && y < H - 1) for (j = -1; j <= 1 && same; j++) for (i = -1; i <= 1; i++) if (p->lab[(y + j) * W + x + i] != k0) { same = 0; break; }
        if (same) { HrShade(s, k0, c, Y, &r, &g, &b); n = 1; }
        else for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) { int xx = x + i, yy = y + j;
            if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
            HrShade(s, p->lab[yy * W + xx], c, Y, &r, &g, &b); n++; }
        o[y * W + x] = (s & 0xff000000u) | ((DWORD)(r / n + 0.5f) << 16) | ((DWORD)(g / n + 0.5f) << 8) | (DWORD)(b / n + 0.5f); }
    return o; }

#define HR_JOBS 128
#define HR_LV (RRG_MAXMIP + 4)
typedef struct HrJob { volatile LONG state; int prio, spr, wpn, w, h; HrPic *p; DWORD key; unsigned c[HR_PARTS]; char pic[24], lab[24], cname[48];
    DWORD *lv[HR_LV]; int lw[HR_LV], lh[HR_LV], nl; float ms; unsigned asked; } HrJob;
static HrJob g_hrJob[HR_JOBS]; static HANDLE g_hrWake;
static void HrJobFree(HrJob *j) { int l; for (l = 0; l < j->nl; l++) free(j->lv[l]); j->nl = 0; }
/* the disk cache of the player's pictures (user, 2026-12-19: "Can you do a cache too because poses dont change between races"): each picture HrPreload
   asks for, as painted (its full-size level - the smaller ones are halved again), in <cache>\<colours>\<name>.hrc - <cache> = cache\hdrider in the game's
   folder (test switch RR_HRCACHE_DIR=<dir>; RR_HRCACHE=0: none), <colours> = HrKey of the player's colours (the newest 2 sets kept: HrCacheInit; ~0.5 GB each).  File: 6
   DWORDs (HRC_MAGIC, the stamp, the key, w, h, n) then n DWORDs, runs: c > 0 = c pixels as they are, c < 0 = the next pixel -c times.  The stamp
   (g_hrPicStamp, HrPicStampMake) is the picture files' and the painting's own: new pictures or another way of painting = painted again, not just any new build.
   (The masks and tyres keep g_hrStamp: this rrddraw.dll's and hdrider.txt's size and time.)  Written in place, its magic last (a .tmp renamed
   failed here, access denied - something held the new file open); two games writing one file write the same bytes */
#define HRC_MAGIC 0x31435248u   /* "HRC1" */
static char g_hrCacheRoot[MAX_PATH], g_hrCacheDir[MAX_PATH]; static DWORD g_hrStamp, g_hrPicStamp; static volatile LONG g_hrCacheHits, g_hrCacheWrites, g_hrCacheKb;
static DWORD *HrCacheRead(const char *name, DWORD key, int w, int h)   /* (worker) the picture, or NULL */
{   char path[2 * MAX_PATH]; FILE *f; DWORD hd[6], *buf, *px, v; int N = w * h, n, i = 0, o = 0, c;
    if (!g_hrCacheDir[0] || w <= 0 || h <= 0) return NULL;
    _snprintf(path, sizeof path - 1, "%s\\%s", g_hrCacheDir, name); path[sizeof path - 1] = 0;
    if (!(f = fopen(path, "rb"))) return NULL;
    if (fread(hd, 4, 6, f) != 6 || hd[0] != HRC_MAGIC || hd[1] != g_hrPicStamp || hd[2] != key || hd[3] != (DWORD)w || hd[4] != (DWORD)h || hd[5] > (DWORD)(2 * N + 16)) { fclose(f); return NULL; }
    n = (int)hd[5]; buf = (DWORD *)malloc((size_t)(n > 0 ? n : 1) * 4); px = (DWORD *)malloc((size_t)N * 4);
    if (!buf || !px || (int)fread(buf, 4, n, f) != n) { fclose(f); free(buf); free(px); return NULL; }
    fclose(f);
    while (i < n && o < N) { c = (int)buf[i++];
        if (c > 0) { if (i + c > n || o + c > N) break; memcpy(px + o, buf + i, (size_t)c * 4); i += c; o += c; }
        else if (c < 0) { c = -c; if (i >= n || o + c > N) break; v = buf[i++]; while (c--) px[o++] = v; }
        else break; }
    free(buf);
    if (o != N) { free(px); return NULL; }
    InterlockedIncrement(&g_hrCacheHits); return px; }
static void HrCacheWrite(const char *name, DWORD key, const DWORD *px, int w, int h)   /* (worker) */
{   char path[2 * MAX_PATH]; FILE *f; DWORD hd[6], *out; int N = w * h, i = 0, n = 0, ok;
    if (!g_hrCacheDir[0] || N <= 0 || !(out = (DWORD *)malloc((size_t)(2 * N + 16) * 4))) return;
    while (i < N) { int r = 1;
        while (i + r < N && px[i + r] == px[i]) r++;
        if (r >= 3) { out[n++] = (DWORD)(-r); out[n++] = px[i]; i += r; }
        else { int st = i, l = 0; while (i < N && !(i + 2 < N && px[i] == px[i + 1] && px[i] == px[i + 2])) { i++; l++; }
            out[n++] = (DWORD)l; memcpy(out + n, px + st, (size_t)l * 4); n += l; } }
    _snprintf(path, sizeof path - 1, "%s\\%s", g_hrCacheDir, name); path[sizeof path - 1] = 0;
    hd[0] = 0; hd[1] = g_hrPicStamp; hd[2] = key; hd[3] = (DWORD)w; hd[4] = (DWORD)h; hd[5] = (DWORD)n;   /* (the magic written last: a file cut short is never read) */
    if ((f = fopen(path, "wb")) != NULL) { DWORD mg = HRC_MAGIC; ok = fwrite(hd, 4, 6, f) == 6 && (int)fwrite(out, 4, n, f) == n && fflush(f) == 0 && fseek(f, 0, SEEK_SET) == 0 && fwrite(&mg, 4, 1, f) == 1;
        ok = (fclose(f) == 0) && ok;
        if (ok) { InterlockedIncrement(&g_hrCacheWrites); InterlockedExchangeAdd(&g_hrCacheKb, (n * 4 + 24) / 1024); }
        else { static volatile LONG told; if (!InterlockedExchange(&told, 1)) LOG("hdrider: cache: cannot write %s", path); DeleteFileA(path); } }
    free(out); }
static DWORD HrFileStamp(const char *path)
{   WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExA(path, GetFileExInfoStandard, &a)) return 0x9e3779b9u;
    return (a.nFileSizeLow * 2654435761u) ^ a.ftLastWriteTime.dwLowDateTime ^ (a.ftLastWriteTime.dwHighDateTime * 40503u); }
/* what the painted pictures depend on, in one number (2026-12-25, user: "10 seconds is along time": every new build had thrown the player's 767 away): every picture file's name, size and
   time; the club and whip tables; and some pictures painted now, all steps of the worker's, by this build - the code that paints changed = other pixels.  HRC_PAINT: one more for a change to a few
   pictures only that these may not show */
#define HRC_PAINT 1u
#define HRC_PROBES 20
typedef struct HrProbe { int spr; DWORD h; } HrProbe;
static void HrProbeOne(int i, void *ctx)
{   static const unsigned c[HR_PARTS] = { 0, 0xd02038u, 0x3080e0u, 0xf0c020u, 0x209050u, 0x9030c0u }; HrProbe *o = (HrProbe *)ctx + i; HrPic q = g_hrSpr[o->spr]; DWORD *px; char a[16], b[16]; int k, n = 16 * q.w * q.h;
    sprintf(a, "s%03d", o->spr); sprintf(b, "l%03d", o->spr); o->h = 1; if (q.w <= 0 || !HrDecode(&q, a, b)) return;
    if ((px = HrPaint(&q, c)) != NULL) { if (WpClubSprite(o->spr)) WpClubCut(px, 4 * q.w, 4 * q.h, o->spr); if (WpChainPose(o->spr)) WpWhipCut(px, q.lab, 4 * q.w, 4 * q.h, o->spr);
        for (o->h = 2166136261u, k = 0; k < n; k++) o->h = (o->h ^ px[k]) * 16777619u; free(px); }
    free(q.px); free(q.lab); }
static DWORD HrBytes(DWORD h, const void *p, size_t n) { const BYTE *b = (const BYTE *)p; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static DWORD HrPicStampMake(void)
{   HrProbe P[HRC_PROBES]; DWORD h = HRC_PAINT, all = 0; char pat[MAX_PATH + 16]; WIN32_FIND_DATAA fd; HANDLE f; int i, n = 0, nc = 0, nw = 0, nf = 0; LARGE_INTEGER t0, t1, fq; QueryPerformanceCounter(&t0);
    _snprintf(pat, sizeof pat - 1, "%s\\*.*", g_hrDir); pat[sizeof pat - 1] = 0;
    if ((f = FindFirstFileA(pat, &fd)) != INVALID_HANDLE_VALUE) { do if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { DWORD k = HrBytes(2166136261u, fd.cFileName, strlen(fd.cFileName));
            k = HrBytes(k, &fd.nFileSizeLow, 4); all += HrBytes(k, &fd.ftLastWriteTime, 8); nf++; } while (FindNextFileA(f, &fd)); FindClose(f); }   /* (summed: in any order) */
    h = HrBytes(h, &all, 4); h = HrBytes(h, g_wpClub, sizeof g_wpClub); h = HrBytes(h, g_whipPath, sizeof g_whipPath); h = HrBytes(h, g_hrYref, sizeof g_hrYref);
    for (i = 0; i < HR_SPR && n < HRC_PROBES; i++) if (g_hrSpr[i].w > 0 && ((WpClubSprite(i) && nc++ < 4) || (WpChainPose(i) && nw++ < 4))) P[n++].spr = i;
    for (i = 0; i < HR_SPR && n < HRC_PROBES; i += HR_SPR / 14) if (g_hrSpr[i].w > 0) P[n++].spr = i;
    C3_ParFor(HrProbeOne, n, P); for (i = 0; i < n; i++) h = HrBytes(h, &P[i].h, 4);
    QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq);
    LOG("hdrider: the pictures' stamp %08lx (%d files, %d painted) in %.0f ms", (unsigned long)h, nf, n, (t1.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart); return h; }
static int HrCacheRow(int set)   /* the player's colour row as the last race saw it (HrPlayerColour - a scheme of his own uses it): <cache>\player_row.txt; set >= 0: saved */
{   char path[MAX_PATH + 32]; FILE *f; int r = 0; if (!g_hrCacheRoot[0]) return set >= 0 ? set : 0;
    _snprintf(path, sizeof path - 1, "%s\\player_row.txt", g_hrCacheRoot); path[sizeof path - 1] = 0;
    if (set >= 0) { if ((f = fopen(path, "w")) != NULL) { fprintf(f, "%d\n", set); fclose(f); } return set; }
    if ((f = fopen(path, "r")) != NULL) { if (fscanf(f, "%d", &r) != 1 || r < 0 || r > 14) r = 0; fclose(f); }
    return r; }
static void HrCacheRootInit(void)
{   static int done; const char *e; if (done) return; done = 1;
    if ((e = getenv("RR_HRCACHE")) != NULL && *e == '0') return;
    if ((e = getenv("RR_HRCACHE_DIR")) != NULL && *e) lstrcpynA(g_hrCacheRoot, e, MAX_PATH - 16);
    else { CreateDirectoryA("cache", NULL); strcpy(g_hrCacheRoot, "cache\\hdrider"); }
    CreateDirectoryA(g_hrCacheRoot, NULL);
    if (GetFileAttributesA(g_hrCacheRoot) == INVALID_FILE_ATTRIBUTES) { g_hrCacheRoot[0] = 0; return; }
    {   char dll[MAX_PATH], txt[MAX_PATH + 16]; HMODULE me = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)HrCacheRootInit, &me);
        GetModuleFileNameA(me, dll, sizeof dll); _snprintf(txt, sizeof txt - 1, "%s\\hdrider.txt", g_hrDir); txt[sizeof txt - 1] = 0;
        g_hrStamp = 1u ^ HrFileStamp(dll) ^ (HrFileStamp(txt) * 31u); g_hrPicStamp = HrPicStampMake(); } }   /* (the weapon pictures are no longer in them: drawn live, weapons.inc) */
static void HrCacheDrop(const char *set)   /* <cache>\<set>: its files this cache wrote, and the folder */
{   char dir[MAX_PATH + 64], path[MAX_PATH + 80], fp[2 * MAX_PATH + 64]; WIN32_FIND_DATAA fd; HANDLE h;
    if (!g_hrCacheRoot[0] || strlen(set) != 8) return;
    _snprintf(dir, sizeof dir - 1, "%s\\%s", g_hrCacheRoot, set); dir[sizeof dir - 1] = 0; _snprintf(path, sizeof path - 1, "%s\\*", dir); path[sizeof path - 1] = 0;
    if ((h = FindFirstFileA(path, &fd)) != INVALID_HANDLE_VALUE) { do if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { const char *x = strrchr(fd.cFileName, '.');
            if ((x && (!_stricmp(x, ".hrc") || !_stricmp(x, ".tmp"))) || !_stricmp(fd.cFileName, "used")) { _snprintf(fp, sizeof fp - 1, "%s\\%s", dir, fd.cFileName); fp[sizeof fp - 1] = 0; DeleteFileA(fp); } }
        while (FindNextFileA(h, &fd)); FindClose(h); }
    RemoveDirectoryA(dir); LOG("hdrider: cache: removed the colour set %s", set); }
static void HrCacheInit(DWORD colours)   /* (game thread, before the workers are given the set) the folder of these colours; the older sets past the newest 2 removed */
{   char path[MAX_PATH + 64]; WIN32_FIND_DATAA fd; HANDLE h; struct { char n[64]; FILETIME t; } d[32]; int nd = 0, i, k; FILE *f;
    g_hrCacheDir[0] = 0; HrCacheRootInit(); if (!g_hrCacheRoot[0]) return;
    _snprintf(g_hrCacheDir, MAX_PATH - 1, "%s\\%08lx", g_hrCacheRoot, (unsigned long)colours); g_hrCacheDir[MAX_PATH - 1] = 0;
    CreateDirectoryA(g_hrCacheDir, NULL);
    _snprintf(path, sizeof path - 1, "%s\\used", g_hrCacheDir); path[sizeof path - 1] = 0; if ((f = fopen(path, "w")) != NULL) { fprintf(f, "%08lx\n", (unsigned long)g_hrStamp); fclose(f); }   /* (the folder's time: used now) */
    _snprintf(path, sizeof path - 1, "%s\\*", g_hrCacheRoot); path[sizeof path - 1] = 0;
    if ((h = FindFirstFileA(path, &fd)) != INVALID_HANDLE_VALUE) { do if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && strlen(fd.cFileName) == 8 && nd < 32) {
            WIN32_FILE_ATTRIBUTE_DATA u; char up[MAX_PATH + 80]; lstrcpynA(d[nd].n, fd.cFileName, sizeof d[nd].n); d[nd].t = fd.ftLastWriteTime;
            _snprintf(up, sizeof up - 1, "%s\\%s\\used", g_hrCacheRoot, fd.cFileName); up[sizeof up - 1] = 0; if (GetFileAttributesExA(up, GetFileExInfoStandard, &u)) d[nd].t = u.ftLastWriteTime;   /* (when it was last used) */
            nd++; } while (FindNextFileA(h, &fd)); FindClose(h); }
    for (; nd > 2; nd--) {   /* the oldest set (~0.5 GB each): only this one and the one before kept */
        for (k = 0, i = 1; i < nd; i++) if (CompareFileTime(&d[i].t, &d[k].t) < 0) k = i;
        if (_stricmp(g_hrCacheDir + strlen(g_hrCacheRoot) + 1, d[k].n)) HrCacheDrop(d[k].n);
        d[k] = d[nd - 1]; } }
static DWORD WINAPI HrWorker(void *arg)
{   (void)arg;
    for (;;) { HrJob *j = NULL; int i, best = -1; LARGE_INTEGER t0, t1, fq; DWORD *px; int w, h;
        for (i = 0; i < HR_JOBS; i++) if (g_hrJob[i].state == 1 && g_hrJob[i].prio > best) { best = g_hrJob[i].prio; j = &g_hrJob[i]; }   /* (the ones shown now before the prefetches) */
        if (!j) { WaitForSingleObject(g_hrWake, 50); continue; }
        if (InterlockedCompareExchange(&j->state, 2, 1) != 1) continue;
        QueryPerformanceCounter(&t0);
        w = 4 * j->p->w; h = 4 * j->p->h;
        px = j->cname[0] ? HrCacheRead(j->cname, j->key, w, h) : NULL;   /* (the disk cache: painted before) */
        if (!px) {
        if (!HrLoad(j->p, j->pic, j->lab)) { InterlockedExchange(&j->state, 4); continue; }
        px = HrPaint(j->p, j->c);
        if (!px) { EnterCriticalSection(&g_hrCs); j->p->busy--; LeaveCriticalSection(&g_hrCs); InterlockedExchange(&j->state, 4); continue; }
        if (j->wpn) WpClubCut(px, w, h, j->spr);   /* (a swing with a weapon of its own: the game's club taken out - the weapon is drawn live, weapons.inc WpSwingLive) */
        if (j->spr >= 0 && WpChainPose(j->spr)) WpWhipCut(px, j->p->lab, w, h, j->spr);   /* (a chain pose: the painted whip out - drawn live, WpWhipLive) */
        EnterCriticalSection(&g_hrCs); j->p->busy--; LeaveCriticalSection(&g_hrCs);   /* (its pixels no longer read) */
        if (j->cname[0]) HrCacheWrite(j->cname, j->key, px, w, h); }
        for (j->nl = 0; j->nl < HR_LV; ) { DWORD *nx; int nw, nh; j->lv[j->nl] = px; j->lw[j->nl] = w; j->lh[j->nl] = h; j->nl++;
            if (w == 1 && h == 1) break; if (!(nx = GpuHalve(px, w, h, &nw, &nh))) break; px = nx; w = nw; h = nh; }
        QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq); j->ms = (float)((t1.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart);
        InterlockedExchange(&j->state, 3); } }
static int g_hrUploads;   /* this scene's uploads (~1 ms each): prefetched pictures only while there were fewer than 2 */
static unsigned g_hrUpScene;
/* the texture of picture p in colours c (key): made by now, or asked of the worker (prio 1: shown now, 0: prefetch) - NULL until it is ready */
static const char *g_hrAskName;   /* (HrPreload, game thread: the disk cache name of the picture it asks for) */
static GpuTex *HrTexGet(HrPic *p, const char *pic, const char *lab, int spr, DWORD key, const unsigned *c, int wpn, int prio)
{   unsigned k = key % HR_TEX, i; HrTex *e, *fr = NULL; HrJob *j, *jf = NULL; int l;
    if (p->bad || p->w <= 0) return NULL;
    for (i = 0; i < HR_PROBE; i++) { e = &g_hrTex[(k + i) % HR_TEX];
        if (!e->t.nl) { if (!fr) fr = e; break; }
        if (e->key == key && e->t.rspr == spr && e->t.w == p->w && e->t.h == p->h) { e->t.used = g_gpuFrame; return &e->t; }
        if (!fr && g_gpuFrame - e->t.used > 120 && e->keep != (unsigned)g_w3texGen + 1) fr = e; }
    if (g_hrUpScene != g_gpuFrame) { g_hrUpScene = g_gpuFrame; g_hrUploads = 0; }
    {   int nfree = 0;
        for (i = 0; i < HR_JOBS; i++) { LONG s; j = &g_hrJob[i]; s = j->state;   /* (one read: the worker can take a queued job between two - it was freed while being made,
                                                                    its slot given out again, its levels freed twice: the game's objects written over with picture rows, a crash in
                                                                    TileCopy256; user, 2026-11-23 "i think the game crashed") */
            if ((s == 3 || s == 4 || (s == 1 && !j->prio)) && g_gpuFrame - j->asked > 300) {   /* (nobody asked for 300 scenes: a rider out of sight) */
                if (s == 1) InterlockedCompareExchange(&j->state, 0, 1);   /* (the worker may be taking it this moment: then it stays) */
                else { HrJobFree(j); InterlockedExchange(&j->state, 0); } }   /* (3 / 4: only this thread changes them) */
            if (j->state && j->key == key && j->p == p && j->spr == spr) break;
            if (!j->state) { nfree++; if (!jf) jf = j; } }
        if (i == HR_JOBS && (!jf || (!prio && nfree <= HR_JOBS / 4))) return NULL; }   /* (prefetches leave a quarter of the ring to the pictures shown now) */
    if (i == HR_JOBS) {   /* not asked yet */
        if (!g_hrWake) { int t; SYSTEM_INFO si; GetSystemInfo(&si); g_hrNWork = (int)si.dwNumberOfProcessors - 1; if (g_hrNWork < 2) g_hrNWork = 2; if (g_hrNWork > 6) g_hrNWork = 6;
            InitializeCriticalSection(&g_hrCs); g_hrWake = CreateEventA(NULL, FALSE, FALSE, NULL); for (t = 0; t < g_hrNWork; t++) { HANDLE th = CreateThread(NULL, 0, HrWorker, NULL, 0, NULL);
                if (th) { SetThreadPriority(th, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(th); } } }   /* (below the game's thread - its own, and other games' in tests: a race's first frames
                                                                    starved by 5 x 6 painting threads took > 600 ms, the test's "race over" - the old "brown screen at the start") */
        if (wpn > 0) WpList();   /* (the weapon pictures: read here, the worker only looks at them) */
        jf->p = p; jf->spr = spr; jf->wpn = wpn; jf->key = key; jf->prio = prio; memcpy(jf->c, c, sizeof jf->c); strcpy(jf->pic, pic); strcpy(jf->lab, lab);
        if (g_hrAskName && g_hrCacheDir[0]) lstrcpynA(jf->cname, g_hrAskName, sizeof jf->cname); else jf->cname[0] = 0;   /* (HrPreload's: cached on disk) */ jf->nl = 0; jf->asked = g_gpuFrame;
        InterlockedExchange(&jf->state, 1); SetEvent(g_hrWake); return NULL; }
    j->asked = g_gpuFrame;
    if (j->state == 1 || j->state == 2) { if (prio > j->prio) j->prio = prio; return NULL; }
    if (j->state == 4) { InterlockedExchange(&j->state, 0); return NULL; }   /* (p->bad: not asked again) */
    if (!fr || (g_hrUploads >= 2 && !prio)) return NULL;   /* (done: uploaded now - prefetches only while this scene's budget lasts) */
    g_hrUploads++;
    { LARGE_INTEGER u0, u1, fq; QueryPerformanceCounter(&u0);
    for (l = 0; l < fr->t.nl; l++) if (fr->t.lv[l]) SDL_DestroyTexture(fr->t.lv[l]);
    memset(fr, 0, sizeof *fr);
    fr->key = key; fr->t.rspr = spr; fr->t.w = p->w; fr->t.h = p->h; fr->t.lox = p->ox; fr->t.loy = p->oy; fr->t.hd = 2; fr->t.used = g_gpuFrame; fr->t.hdg = g_hdGen;
    for (l = 0; l < j->nl; l++) { if (!(fr->t.lv[l] = GpuUpload(j->lv[l], j->lw[l], j->lh[l]))) break; fr->t.nl = l + 1; }
    QueryPerformanceCounter(&u1); QueryPerformanceFrequency(&fq);
    if (getenv("RR_HRLOG")) LOG("hdrider scene %u: %s %dx%d at %d,%d key %08lx made in %.2f ms, uploaded in %.2f ms%s", g_gpuFrame, pic, p->w, p->h, p->ox, p->oy, (unsigned long)key, j->ms,
        (u1.QuadPart - u0.QuadPart) * 1000.0 / fq.QuadPart, prio ? "" : " (prefetch)"); }
    HrJobFree(j); InterlockedExchange(&j->state, 0);
    return fr->t.nl ? &fr->t : NULL; }
/* the player's picture kept (user, 2026-12-19, the Steam Deck: "tends to dip in some instances"): a texture unused for 120 scenes went to any rider's picture, the
   player's rarer poses (crashes, hard leans) with it - shown again, made again while the game waited (HrQuad: 10 .. 94 ms, ~100 times a City race on a Ryzen 5800X).
   Now the player's are kept for the whole race (HrPreload makes them all at its start) */
static void HrKeep(GpuTex *t)
{   HrTex *e = (HrTex *)t; if (e >= g_hrTex && e < g_hrTex + HR_TEX) e->keep = (unsigned)g_w3texGen + 1; }
static GpuTex *HrTexPeek(HrPic *p, int spr, DWORD key)   /* picture p's texture in key if it is made and uploaded (nothing asked) */
{   unsigned k = key % HR_TEX, i; for (i = 0; i < HR_PROBE; i++) { HrTex *e = &g_hrTex[(k + i) % HR_TEX]; if (!e->t.nl) break;
        if (e->key == key && e->t.rspr == spr && e->t.w == p->w && e->t.h == p->h) { e->t.used = g_gpuFrame; return &e->t; } }
    return NULL; }
static GpuTex *HrSpriteTex(int spr, DWORD key, const unsigned *c, int wpn, int prio)
{   char a[16], b[16]; if (spr < 0 || spr >= HR_SPR) return NULL; sprintf(a, "s%03d", spr); sprintf(b, "l%03d", spr);
    return HrTexGet(&g_hrSpr[spr], a, b, spr, key, c, wpn, prio); }
static GpuTex *HrMidTex(HrMid *m, int k, DWORD key, const unsigned *c, int prio)
{   char a[32], b[32]; sprintf(a, "m%03d_%03d_%d", m->a, m->b, k); sprintf(b, "n%03d_%03d_%d", m->a, m->b, k);
    return HrTexGet(&m->pic[k], a, b, m->b, key, c, 0, prio); }
static DWORD HrKey(const unsigned *c, int pid, int wpn)
{   DWORD key = 2166136261u; int k; for (k = 1; k < HR_PARTS; k++) key = (key ^ c[k]) * 16777619u; key = (key ^ (DWORD)pid) * 16777619u; return (key ^ (DWORD)(wpn > 0 ? wpn : 0)) * 16777619u; }

static void HrStats(void)   /* RR_SCENELOG (gpuscene.inc): the textures made, the jobs by state, the pictures held decoded */
{   int i, nt = 0, js[5] = { 0 }; for (i = 0; i < HR_TEX; i++) nt += g_hrTex[i].t.nl > 0; for (i = 0; i < HR_JOBS; i++) { LONG st = g_hrJob[i].state; js[st >= 0 && st < 5 ? st : 0]++; }
    LOG("scenelog %u: HD textures %d, jobs free %d queued %d working %d done %d failed %d, decoded %d", g_gpuFrame, nt, js[0], js[1], js[2], js[3], js[4], g_hrNLoaded); }
/* the Change clothes preview (ridercol.inc): sprite spr's picture in the player's colours, 4w x 4h ARGB (free it), NULL = none.  Read into a picture of
   its own - the worker's decoded pictures are the worker's - and the last few are kept (the preview is drawn again at every key) */
static const DWORD *HrPreview(int spr, int row, int *w, int *h)
{   static struct { int spr; DWORD key; DWORD *px; } kept[8]; static int next; unsigned c[HR_PARTS]; HrPic p; char a[MAX_PATH + 32], b[MAX_PATH + 32]; DWORD key, *l; int i, n;
    if (spr < 0 || spr >= HR_SPR || !HrWanted() || g_hrSpr[spr].w <= 0) return NULL;
    for (i = 1; i < HR_PARTS; i++) c[i] = HrPlayerColour(row, i);
    key = HrKey(c, spr, 0); *w = 4 * g_hrSpr[spr].w; *h = 4 * g_hrSpr[spr].h;
    for (i = 0; i < 8; i++) if (kept[i].px && kept[i].spr == spr && kept[i].key == key) return kept[i].px;
    memset(&p, 0, sizeof p); p.w = g_hrSpr[spr].w; p.h = g_hrSpr[spr].h;
    _snprintf(a, sizeof a - 1, "%s\\s%03d.png", g_hrDir, spr); a[sizeof a - 1] = 0; _snprintf(b, sizeof b - 1, "%s\\l%03d.png", g_hrDir, spr); b[sizeof b - 1] = 0;
    if (!(p.px = HdLoad(a, p.w, p.h))) return NULL;
    if (!(l = HdLoad(b, p.w, p.h)) || !(p.lab = (BYTE *)malloc((size_t)16 * p.w * p.h))) { free(l); free(p.px); return NULL; }
    for (i = 0, n = 16 * p.w * p.h; i < n; i++) { int v = ((l[i] & 255) + 20) / 40; p.lab[i] = (BYTE)(v < HR_PARTS ? v : 0); }
    HrLabRim(p.px, p.lab, 4 * p.w, 4 * p.h); HrLabPale(p.px, p.lab, 4 * p.w, 4 * p.h);
    free(l);
    i = next; next = (next + 1) % 8; free(kept[i].px);
    kept[i].spr = spr; kept[i].key = key; kept[i].px = HrPaint(&p, c);
    free(p.px); free(p.lab);
    return kept[i].px; }

/* the rider's sprite history (by its record): the previous sprite and when the current one began */
static HrRider *HrRiderOf(const RrGpuQuad *q, int *changed)
{   HrRider *r = NULL, *fr = NULL; int i;
    for (i = 0; i < HR_RIDERS; i++) { HrRider *e = &g_hrRider[i]; if (e->id == q->objId) { r = e; break; } if (!fr || g_gpuFrame - e->seen > g_gpuFrame - fr->seen) fr = e; }
    *changed = 0;
    if (!r) { r = fr; r->id = q->objId; r->cur = r->prev = q->riderSprite; r->start = r->seen = g_gpuFrame; *changed = 1; }
    if (g_gpuFrame - r->seen > 2) { r->prev = r->cur = q->riderSprite; r->start = g_gpuFrame; *changed = 1; }   /* (out of sight for a while: no in-between) */
    if (r->cur != q->riderSprite) { r->prev = r->cur; r->cur = q->riderSprite; r->start = g_gpuFrame; *changed = 1; }
    r->seen = g_gpuFrame;
    return r; }
/* while a pose is held, the worker gets the poses that usually follow it ready (the in-between sets from it: their pictures and B's) */
static void HrPrefetch(int cur, const unsigned *c)
{   int i, k; for (i = 0; i < g_hrNMid; i++) { HrMid *m = &g_hrMid[i]; if (m->a != cur) continue;
        for (k = 0; k < m->n; k++) HrMidTex(m, k, HrKey(c, 1000 + i * 4 + k, 0), c, 0);
        HrSpriteTex(m->b, HrKey(c, m->b, 0), c, 0, 0); } }

/* the player's whole set made while the race loads (user, 2026-12-19: "Prefetch everything during loading you should easily have enough ram and gpu ram for
   steamdeck", "Try not to throw away any pose ... everything should be pre fetched and done during loading"): every pose and in-between picture in the player's
   colours, and the swing poses once more with the game's club cut out (a weapon of his own in the hand: drawn live, weapons.inc WpSwingLive) - the weapons are no
   longer painted in (user, 2026-12-22 "they should all be live drawn overlays"), one picture a pose whatever he carries.  Painted by the g_hrNWork workers (or read
   from the disk cache: HrCacheRead) and uploaded here while the game waits, kept for the race (HrKeep).  Called when the game gives the player's colour row (ridercol.inc
   RR_RiderRow, race\rider.c RaceSpawnRiders - after the course's load: the loading screen's last stage "Rider pictures"); again at the race's first picture of the player
   if his colours there are not the ones made.  The time is the race clock's pause (g_pausedQpc).  Test switches RR_HRNOPRELOAD=1: off; RR_HRPRELOADMS=<ms>: the longest
   wait (default 120000) */
static int g_hrGameRow = -1;   /* the player's colour row as the game gave it at this race's start (ridercol.inc RR_RiderRow, race\rider.c RaceSpawnRiders) */
static int g_hrPreGen = -1; static DWORD g_hrPreCol; static int g_hrPreFresh;   /* (fresh: that set was all painted now, none read from the disk) */
typedef struct HrPre { short spr, mid; int wpn; DWORD key; } HrPre;
/* an assassin's swing pictures with the club cut out (his katana is drawn live over them): made at the load too, right after the player's, and kept for the race - asked for only when
   he came into sight, his first swings could be there before them (his last pose stands in for one, never the game's club) */
static void HrPreloadAssassin(void)
{   unsigned c[HR_PARTS]; int p, k, left = WP_KATN, made = 0; char done[WP_KATN] = { 0 }; DWORD t0 = GetTickCount();
    if (getenv("RR_OLDKAT")) return;
    memset(c, 0, sizeof c); for (p = 1; p < HR_PARTS; p++) c[p] = HrScheme(15, p);   /* (HrColours: his colour row, 15) */
    while (left && GetTickCount() - t0 < 5000) {
        for (k = 0; k < WP_KATN; k++) if (!done[k]) { int ks = g_wpKatBase[k]; GpuTex *t = HrSpriteTex(ks, HrKey(c, ks, 1), c, 1, 1);
            if (t) { HrKeep(t); done[k] = 1; left--; made++; } else if (g_hrSpr[ks].bad || g_hrSpr[ks].w <= 0) { done[k] = 1; left--; } }
        if (left) Sleep(1); }
    while (g_hrSpr[3].w > 0 && !g_hrSpr[3].bad && GetTickCount() - t0 < 5000) { GpuTex *t = HrSpriteTex(3, HrKey(c, 3, 0), c, 0, 1); if (t) { HrKeep(t); break; } Sleep(1); }   /* (and upright: what a pose not made yet falls back
                                                                    to - his first picture in sight was the game's own tile, a rider in white, red and blue) */
    LOG("hdrider: preloaded %d of %d assassin swings in %lu ms", made, WP_KATN, (unsigned long)(GetTickCount() - t0)); }
/* the player's pictures painted behind the menus, into the disk cache only (user 2026-12-25 "When changing the player gang colours from the default colour. The calculation could be done
   then"): after Gang Colours, a new game's character, a save loaded (ridercol.inc g_rcPaint) - the race's load then reads them (HrPreload, which stops this and paints what is left).  Threads of
   their own below the game's, each with its own copy of the picture (HrDecode: no lock).  Test switch RR_NOMENUPAINT=1: at the race's load only, as before */
typedef struct HrBg { short pic, mid, spr; int wpn; DWORD key; } HrBg;
static HrBg *g_hrBg; static int g_hrBgN, g_hrBgT; static HANDLE g_hrBgTh[4]; static volatile LONG g_hrBgNext, g_hrBgStop, g_hrBgMade, g_hrBgLeft; static unsigned g_hrBgC[HR_PARTS]; static DWORD g_hrBgT0;
static void HrCacheName(char *nm, int n, int pic, int mid, DWORD key)
{   if (mid < 0) _snprintf(nm, n - 1, "s%03d_%08lx.hrc", pic, (unsigned long)key); else _snprintf(nm, n - 1, "m%03d_%d_%08lx.hrc", pic, mid, (unsigned long)key); nm[n - 1] = 0; }
static DWORD WINAPI HrBgThread(LPVOID a)
{   int i; (void)a;
    while (!g_hrBgStop && (i = (int)InterlockedIncrement(&g_hrBgNext) - 1) < g_hrBgN) { const HrBg *b = &g_hrBg[i]; HrPic q = b->mid < 0 ? g_hrSpr[b->pic] : g_hrMid[b->pic].pic[b->mid];
        char nm[48], path[2 * MAX_PATH], pa[32], pb[32]; FILE *f; DWORD hd[4] = { 0 }, *px; int w = 4 * q.w, h = 4 * q.h;
        HrCacheName(nm, sizeof nm, b->pic, b->mid, b->key); _snprintf(path, sizeof path - 1, "%s\\%s", g_hrCacheDir, nm); path[sizeof path - 1] = 0;
        if ((f = fopen(path, "rb")) != NULL) { if (fread(hd, 4, 4, f) != 4) hd[0] = 0; fclose(f); if (hd[0] == HRC_MAGIC && hd[1] == g_hrPicStamp && hd[2] == b->key && hd[3] == (DWORD)w) continue; }   /* (there already) */
        if (b->mid < 0) { sprintf(pa, "s%03d", b->pic); sprintf(pb, "l%03d", b->pic); }
        else { const HrMid *m = &g_hrMid[b->pic]; sprintf(pa, "m%03d_%03d_%d", m->a, m->b, b->mid); sprintf(pb, "n%03d_%03d_%d", m->a, m->b, b->mid); }
        if (!HrDecode(&q, pa, pb)) continue;
        if ((px = HrPaint(&q, g_hrBgC)) != NULL) { if (b->wpn) WpClubCut(px, w, h, b->spr); if (WpChainPose(b->spr)) WpWhipCut(px, q.lab, w, h, b->spr);   /* (as HrWorker) */
            HrCacheWrite(nm, b->key, px, w, h); free(px); InterlockedIncrement(&g_hrBgMade); }
        free(q.px); free(q.lab); }
    if (InterlockedDecrement(&g_hrBgLeft) == 0) LOG("hdrider: behind the menus: %ld pictures painted, %d there already, %lu ms%s", (long)g_hrBgMade, g_hrBgStop ? 0 : g_hrBgN - (int)g_hrBgMade, (unsigned long)(GetTickCount() - g_hrBgT0), g_hrBgStop ? " (stopped)" : "");
    return 0; }
static void HrMenuPaintStop(void)
{   int i; if (!g_hrBgT) return;
    InterlockedExchange(&g_hrBgStop, 1); for (i = 0; i < g_hrBgT; i++) { WaitForSingleObject(g_hrBgTh[i], INFINITE); CloseHandle(g_hrBgTh[i]); }
    g_hrBgT = 0; free(g_hrBg); g_hrBg = NULL; g_hrBgN = 0; }
static void HrMenuPaint(void)   /* each menu frame (rrddraw.c S_Flip): started when asked */
{   int i, k, p, n = 0, want; SYSTEM_INFO si; if (!g_rcPaint || g_w3On) return;
    g_rcPaint = 0; if (g_rcChar < 1 || g_rcChar > 8 || !HrWanted() || getenv("RR_HRNOPRELOAD") || getenv("RR_NOMENUPAINT")) return;
    HrMenuPaintStop();
    memset(g_hrBgC, 0, sizeof g_hrBgC); for (p = 1; p < HR_PARTS; p++) g_hrBgC[p] = HrPlayerColour(g_rcChar, p);
    HrCacheInit(HrKey(g_hrBgC, 0, 0)); if (!g_hrCacheDir[0] || !(g_hrBg = (HrBg *)malloc(sizeof(HrBg) * (2 * HR_SPR + 4 * g_hrNMid)))) return;
    for (i = 0; i < HR_SPR; i++) if (g_hrSpr[i].w > 0 && !g_hrSpr[i].bad) for (k = 0; k < 1 + (WpClubSprite(i) != 0); k++) { HrBg *b = &g_hrBg[n++]; b->pic = b->spr = (short)i; b->mid = -1; b->wpn = k; b->key = HrKey(g_hrBgC, i, k); }
    for (i = 0; i < g_hrNMid; i++) for (k = 0; k < g_hrMid[i].n; k++) if (g_hrMid[i].pic[k].w > 0 && !g_hrMid[i].pic[k].bad) { HrBg *b = &g_hrBg[n++]; b->pic = (short)i; b->mid = (short)k; b->spr = g_hrMid[i].b; b->wpn = 0; b->key = HrKey(g_hrBgC, 1000 + i * 4 + k, 0); }
    g_hrBgN = n; g_hrBgNext = g_hrBgStop = g_hrBgMade = 0; g_hrBgT0 = GetTickCount();
    GetSystemInfo(&si); want = (int)si.dwNumberOfProcessors - 2; if (want < 1) want = 1; if (want > 4) want = 4; g_hrBgLeft = want;
    for (i = 0; i < want; i++) if ((g_hrBgTh[g_hrBgT] = CreateThread(NULL, 0, HrBgThread, NULL, 0, NULL)) != NULL) SetThreadPriority(g_hrBgTh[g_hrBgT++], THREAD_PRIORITY_BELOW_NORMAL); else InterlockedDecrement(&g_hrBgLeft); }
static void HrPreload(const unsigned *c, int screen)
{   HrPre *L; char *done; int n = 0, cap, i, k, left, made = 0, lim, ncut = 0; LARGE_INTEGER q0, q1, fq; MSG msg; const char *e; char nm[48];
    HrMenuPaintStop();   /* (what it did not get to is made here) */
    g_hrPreGen = g_w3texGen; g_hrPreCol = HrKey(c, 0, 0);
    if (getenv("RR_HRNOPRELOAD") || !HrWanted()) return;
    lim = (e = getenv("RR_HRPRELOADMS")) != NULL ? atoi(e) : 120000;
    cap = 2 * HR_SPR + 4 * g_hrNMid;
    if (!(L = (HrPre *)malloc(sizeof(HrPre) * cap)) || !(done = (char *)calloc(cap, 1))) { free(L); return; }
    for (i = 0; i < HR_SPR; i++) if (g_hrSpr[i].w > 0 && !g_hrSpr[i].bad) {
        L[n].spr = (short)i; L[n].mid = -1; L[n].wpn = 0; L[n].key = HrKey(c, i, 0); n++;
        if (WpClubSprite(i)) { L[n].spr = (short)i; L[n].mid = -1; L[n].wpn = 1; L[n].key = HrKey(c, i, 1); n++; ncut++; } }   /* (the club cut out) */
    for (i = 0; i < g_hrNMid; i++) for (k = 0; k < g_hrMid[i].n; k++) if (g_hrMid[i].pic[k].w > 0 && !g_hrMid[i].pic[k].bad) {
        L[n].spr = (short)i; L[n].mid = (short)k; L[n].wpn = 0; L[n].key = HrKey(c, 1000 + i * 4 + k, 0); n++; }
    HrCacheInit(g_hrPreCol); g_hrCacheHits = g_hrCacheWrites = g_hrCacheKb = 0;
    QueryPerformanceCounter(&q0); QueryPerformanceFrequency(&fq);
    if (screen) LsStep(970, "Rider pictures");
    for (left = n;;) { int got = 0; double ms;
        for (i = 0; i < n; i++) if (!done[i]) { GpuTex *t; const HrPre *x = &L[i];
            HrCacheName(nm, sizeof nm, x->spr, x->mid, x->key); g_hrAskName = nm;
            t = x->mid < 0 ? HrSpriteTex(x->spr, x->key, c, x->wpn, 1) : HrMidTex(&g_hrMid[x->spr], x->mid, x->key, c, 1);
            g_hrAskName = NULL;
            if (t) { HrKeep(t); done[i] = 1; left--; made++; got = 1; }
            else if (x->mid < 0 ? g_hrSpr[x->spr].bad : g_hrMid[x->spr].pic[x->mid].bad) { done[i] = 1; left--; } }
        QueryPerformanceCounter(&q1); ms = (q1.QuadPart - q0.QuadPart) * 1000.0 / fq.QuadPart;
        if (!left || ms > lim) break;
        if (screen) LsStep(970 + 29 * (n - left) / (n > 0 ? n : 1), NULL);   /* (the loading screen's bar: 97 .. 99 %) */
        PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE);   /* (the window answers: no "not responding") */
        if (!got) Sleep(1); }
    HrPreloadAssassin();
    QueryPerformanceCounter(&q1); if (!screen) g_pausedQpc += q1.QuadPart - q0.QuadPart;
    LOG("hdrider: preloaded %d of %d player pictures (%d swings with the club cut out) in %.0f ms, %d workers; disk cache %s: %ld read, %ld written (%ld MB)",
        made, n, ncut, (q1.QuadPart - q0.QuadPart) * 1000.0 / fq.QuadPart, g_hrNWork, g_hrCacheDir[0] ? g_hrCacheDir : "off", (long)g_hrCacheHits, (long)g_hrCacheWrites, (long)(g_hrCacheKb / 1024));
    g_hrPreFresh = g_hrCacheDir[0] && !g_hrCacheHits && g_hrCacheWrites > 0;
    free(L); free(done); }
/* ---- the poses' masks (user, 2026-12-22: the weapons "should all be live drawn overlays"): a weapon is a quad over the rider each frame and his picture is drawn again
   over it where he is in front of it (weapons.inc WpOccluder) - the swings: his fist and arm (WpHandMask, from the grip alone); the riding poses and their in-betweens:
   his helmet, his bike, below the jacket anything but clothes (WpBackMask, from the part map; with WpBackAnchor: where the weapon on the back hangs, and the stop sign).
   A pose's mask is the same in every rider's colours: one set for the whole field, 2x the sprite's size (half the picture's), ~90 MB of textures.  Made once from the
   pictures (both PNGs of a riding pose: ~1 s on 6 threads) and kept in <cache>\masks.hrm (stamped as the pictures' cache: new pictures or a new build = made again),
   read and uploaded at every race load (HrMasksLoad, before the player's pictures).  File: HRM_MAGIC, the stamp, the count; per picture its id (sprite, or 1000 +
   in-between set x 4 + k), kind, mask w, h, has-mask, bka[9], wpa[8], then the mask's bits (row by row, (w x h + 7) / 8 bytes) */
#define HRM_MAGIC 0x384d5248u   /* "HRM8" (8: of the bike only its tail, lamp and all, in the back's mask; 6: bka[5] .. [8] = WpLeanOf; 3: the visor in the back's mask) */
typedef struct HrMaskJob { HrPic *p; int kind, spr, id; char pic[24], lab[24]; } HrMaskJob;
static HrMaskJob *g_hmJ; static int g_hmN, g_hrMasksDone; static volatile LONG g_hmNext;
static int HrMaskKind(int spr) { return WpClubSprite(spr) ? 1 : (spr >= HR_GUN || (WpRidingPose(spr) && !WpChainPose(spr))) ? 2 : 0; }   /* 1 a swing (the fist), 2 a riding pose (the back; and the gun's kick, HrQuad's armMid), 0 none */
static void HrMaskOne(HrMaskJob *j)   /* (a mask thread) */
{   HrPic *p = j->p; int mw = 2 * p->w, mh = 2 * p->h; BYTE *mk;
    p->bka[2] = 0; p->wpa[7] = 0;
    if (mw <= 0 || mh <= 0 || !(mk = (BYTE *)calloc((size_t)mw * mh, 1))) return;
    if (j->kind == 1) { if (!WpHandMask(j->spr, mw, mh, mk)) { free(mk); mk = NULL; } }
    else { char a[MAX_PATH + 32], b[MAX_PATH + 32]; DWORD *px, *l; int W = 0, H = 0, Wl = 0, Hl = 0, i, n; BYTE *lab = NULL;
        _snprintf(a, sizeof a - 1, "%s\\%s.png", g_hrDir, j->pic); a[sizeof a - 1] = 0; _snprintf(b, sizeof b - 1, "%s\\%s.png", g_hrDir, j->lab); b[sizeof b - 1] = 0;
        px = HdDecode(a, &W, &H); l = HdDecode(b, &Wl, &Hl);
        if (!px || !l || W != 4 * p->w || H != 4 * p->h || Wl != W || Hl != H || !(lab = (BYTE *)malloc((size_t)W * H))) { free(px); free(l); free(mk); return; }
        for (i = 0, n = W * H; i < n; i++) { int v = ((l[i] & 255) + 20) / 40; lab[i] = (BYTE)(v < HR_PARTS ? v : 0); }
        free(l);
        if (WpBackAnchor(px, lab, W, H, p->bka, p->wpa)) { WpBackMask(px, lab, W, H, (int)p->bka[5], mw, mh, mk); WpLeanOf(px, lab, W, H, p->bka); } else { p->bka[2] = 0; free(mk); mk = NULL; }
        free(px); free(lab); }
    p->mkb = mk; }
static DWORD WINAPI HrMaskThread(void *arg) { LONG i; (void)arg; while ((i = InterlockedIncrement(&g_hmNext) - 1) < g_hmN) HrMaskOne(&g_hmJ[i]); return 0; }
static int HrMaskFile(char *path, size_t n) { if (!g_hrCacheRoot[0]) return 0; _snprintf(path, n - 1, "%s\\masks.hrm", g_hrCacheRoot); path[n - 1] = 0; return 1; }
static int HrMaskRead(void)
{   char path[MAX_PATH + 32]; FILE *f; DWORD hd[3]; int i, ok = 1;
    if (!HrMaskFile(path, sizeof path) || !(f = fopen(path, "rb"))) return 0;
    if (fread(hd, 4, 3, f) != 3 || hd[0] != HRM_MAGIC || hd[1] != g_hrStamp || hd[2] != (DWORD)g_hmN) { fclose(f); return 0; }
    for (i = 0; i < g_hmN && ok; i++) { HrMaskJob *j = &g_hmJ[i]; int e[5]; float a[17]; int mw = 2 * j->p->w, mh = 2 * j->p->h, nb = (mw * mh + 7) / 8, x; BYTE *bits;
        if (fread(e, 4, 5, f) != 5 || e[0] != j->id || e[1] != j->kind || e[2] != mw || e[3] != mh || fread(a, 4, 17, f) != 17) { ok = 0; break; }
        memcpy(j->p->bka, a, sizeof j->p->bka); memcpy(j->p->wpa, a + 9, sizeof j->p->wpa);
        if (!e[4]) continue;
        if (!(bits = (BYTE *)malloc(nb)) || (int)fread(bits, 1, nb, f) != nb || !(j->p->mkb = (BYTE *)malloc((size_t)mw * mh))) { free(bits); ok = 0; break; }
        for (x = 0; x < mw * mh; x++) j->p->mkb[x] = (BYTE)((bits[x >> 3] >> (x & 7)) & 1);
        free(bits); }
    fclose(f);
    if (!ok) for (i = 0; i < g_hmN; i++) { free(g_hmJ[i].p->mkb); g_hmJ[i].p->mkb = NULL; }
    return ok; }
static void HrMaskWrite(void)
{   char path[MAX_PATH + 32]; FILE *f; DWORD hd[3] = { 0, 0, 0 }, mg = HRM_MAGIC; int i, ok;
    if (!HrMaskFile(path, sizeof path) || !(f = fopen(path, "wb"))) return;
    hd[1] = g_hrStamp; hd[2] = (DWORD)g_hmN; ok = fwrite(hd, 4, 3, f) == 3;   /* (the magic written last: a file cut short is never read) */
    for (i = 0; i < g_hmN && ok; i++) { HrMaskJob *j = &g_hmJ[i]; int mw = 2 * j->p->w, mh = 2 * j->p->h, nb = (mw * mh + 7) / 8, e[5], x; float a[17]; BYTE *bits = NULL;
        e[0] = j->id; e[1] = j->kind; e[2] = mw; e[3] = mh; e[4] = j->p->mkb != NULL; memcpy(a, j->p->bka, sizeof j->p->bka); memcpy(a + 9, j->p->wpa, sizeof j->p->wpa);
        ok = fwrite(e, 4, 5, f) == 5 && fwrite(a, 4, 17, f) == 17;
        if (ok && e[4]) { if (!(bits = (BYTE *)calloc(nb, 1))) { ok = 0; break; }
            for (x = 0; x < mw * mh; x++) if (j->p->mkb[x]) bits[x >> 3] |= (BYTE)(1 << (x & 7));
            ok = (int)fwrite(bits, 1, nb, f) == nb; free(bits); } }
    ok = ok && fflush(f) == 0 && fseek(f, 0, SEEK_SET) == 0 && fwrite(&mg, 4, 1, f) == 1;
    ok = (fclose(f) == 0) && ok;
    if (!ok) { LOG("hdrider: masks: cannot write %s", path); DeleteFileA(path); } }
/* every picture's tyre (HrFootFind: foot, tyx / tyy, lean), known before the race: it came with the decoded picture only - with the player's textures read from the disk cache (every race
   but the first in his colours) no picture is decoded, the tyre was not known and HrQuad left the pose where the game has it (2026-12-22, a kick).  Worked out once (~1 s, 6 threads),
   kept in tyres.hrm beside the masks, same stamp.  HRT_MAGIC: bump when HrFootFind changes */
#define HRT_MAGIC 0x32545248
static volatile LONG g_htNext;
static HrPic *HrTyrePic(int i, char *pic, char *lab)   /* the i-th picture: the sprites, then the in-betweens (3 a set); NULL none */
{   if (i < HR_SPR) { sprintf(pic, "s%03d", i); sprintf(lab, "l%03d", i); return g_hrSpr[i].w > 0 ? &g_hrSpr[i] : NULL; }
    { HrMid *m = &g_hrMid[(i - HR_SPR) / 3]; int k = (i - HR_SPR) % 3; sprintf(pic, "m%03d_%03d_%d", m->a, m->b, k); sprintf(lab, "n%03d_%03d_%d", m->a, m->b, k); return k < m->n && m->pic[k].w > 0 ? &m->pic[k] : NULL; } }
static DWORD WINAPI HrTyreThread(void *arg)
{   int i, n = HR_SPR + 3 * g_hrNMid; (void)arg;
    while ((i = (int)InterlockedIncrement(&g_htNext) - 1) < n) { char s[24], l[24], a[MAX_PATH + 32], b[MAX_PATH + 32]; HrPic *p = HrTyrePic(i, s, l), q; DWORD *lp; int W = 0, H = 0, Wl = 0, Hl = 0, j;
        if (!p || p->foot) continue;
        _snprintf(a, sizeof a - 1, "%s\\%s.png", g_hrDir, s); a[sizeof a - 1] = 0; _snprintf(b, sizeof b - 1, "%s\\%s.png", g_hrDir, l); b[sizeof b - 1] = 0;
        memset(&q, 0, sizeof q); q.w = p->w; q.h = p->h; q.px = HdDecode(a, &W, &H); lp = HdDecode(b, &Wl, &Hl);
        if (q.px && W == 4 * q.w && H == 4 * q.h) {
            if (lp && Wl == W && Hl == H && (q.lab = (BYTE *)malloc((size_t)W * H)) != NULL) for (j = 0; j < W * H; j++) { int v = ((lp[j] & 255) + 20) / 40; q.lab[j] = (BYTE)(v < HR_PARTS ? v : 0); }
            HrFootFind(&q); p->tyx = q.tyx; p->tyy = q.tyy; p->lean = q.lean; p->foot = q.foot; }
        free(q.px); free(q.lab); free(lp); }
    return 0; }
static void HrTyresLoad(void)
{   char path[MAX_PATH + 32], s[24], l[24]; FILE *f; DWORD hd[3]; int i, n = HR_SPR + 3 * g_hrNMid, got = 0, known = 0; DWORD t0 = GetTickCount(); struct { int foot; float v[3]; } e;
    if (g_hrCacheRoot[0]) { _snprintf(path, sizeof path - 1, "%s\\tyres.hrm", g_hrCacheRoot); path[sizeof path - 1] = 0; } else path[0] = 0;
    if (path[0] && (f = fopen(path, "rb")) != NULL) {
        if (fread(hd, 4, 3, f) == 3 && hd[0] == HRT_MAGIC && hd[1] == g_hrStamp && hd[2] == (DWORD)n) for (got = 1, i = 0; i < n; i++) { HrPic *p = HrTyrePic(i, s, l);
            if (fread(&e, sizeof e, 1, f) != 1) { got = 0; break; }
            if (p && e.foot) { p->tyx = e.v[0]; p->tyy = e.v[1]; p->lean = e.v[2]; p->foot = e.foot; } }
        fclose(f); }
    if (!got) { HANDLE th[6]; SYSTEM_INFO si; int nt; GetSystemInfo(&si); nt = (int)si.dwNumberOfProcessors - 1; if (nt < 1) nt = 1; if (nt > 6) nt = 6;
        g_htNext = 0; for (i = 0; i < nt; i++) th[i] = CreateThread(NULL, 0, HrTyreThread, NULL, 0, NULL);
        for (i = 0; i < nt; i++) if (th[i]) { WaitForSingleObject(th[i], INFINITE); CloseHandle(th[i]); } else HrTyreThread(NULL);
        if (path[0] && (f = fopen(path, "wb")) != NULL) { DWORD mg = HRT_MAGIC; int ok; hd[0] = 0; hd[1] = g_hrStamp; hd[2] = (DWORD)n; ok = fwrite(hd, 4, 3, f) == 3;   /* (the magic last, as the masks') */
            for (i = 0; i < n && ok; i++) { HrPic *p = HrTyrePic(i, s, l); memset(&e, 0, sizeof e); if (p) { e.foot = p->foot; e.v[0] = p->tyx; e.v[1] = p->tyy; e.v[2] = p->lean; } ok = fwrite(&e, sizeof e, 1, f) == 1; }
            ok = ok && fflush(f) == 0 && fseek(f, 0, SEEK_SET) == 0 && fwrite(&mg, 4, 1, f) == 1; ok = fclose(f) == 0 && ok; if (!ok) DeleteFileA(path); } }
    for (i = 0; i < n; i++) { HrPic *p = HrTyrePic(i, s, l); known += p && p->foot > 0; }
    LOG("hdrider: %d pictures' tyres (%s) in %lu ms", known, got ? "from the cache" : "made now", (unsigned long)(GetTickCount() - t0)); }
static void HrMasksLoad(void)   /* (game thread, the race load: before the player's pictures) */
{   int i, k, n = 0, made = 0, up = 0; DWORD t0 = GetTickCount();
    if (g_hrMasksDone || !HrWanted()) return;
    g_hrMasksDone = 1;
    if (!(g_hmJ = (HrMaskJob *)calloc(2 * HR_SPR + 3 * (size_t)g_hrNMid, sizeof(HrMaskJob)))) return;
    for (i = 0; i < HR_SPR; i++) { int kd = g_hrSpr[i].w > 0 ? HrMaskKind(i) : 0; HrMaskJob *j = &g_hmJ[n];
        if (!kd) continue;
        j->p = &g_hrSpr[i]; j->kind = kd; j->spr = i; j->id = i; sprintf(j->pic, "s%03d", i); sprintf(j->lab, "l%03d", i); n++; }
    for (i = 0; i < HR_SPR; i++) if (g_hrSpr[i].w > 0 && (WpClubSprite(i) || WpChainPose(i) || (i >= HR_BLK && i < HR_BLK + 2 * HR_BLK_N))) { HrMaskJob *j = &g_hmJ[n];
        g_hrBkp[i].w = g_hrSpr[i].w; g_hrBkp[i].h = g_hrSpr[i].h; j->p = &g_hrBkp[i]; j->kind = 2; j->spr = i; j->id = 100000 + i; sprintf(j->pic, "s%03d", i); sprintf(j->lab, "l%03d", i); n++; }
    for (i = 0; i < g_hrNMid; i++) if (HrMaskKind(g_hrMid[i].b) == 2) for (k = 0; k < g_hrMid[i].n; k++) { HrMaskJob *j = &g_hmJ[n];   /* (the in-betweens: riding ones only - none into a swing with a weapon of his own) */
        if (g_hrMid[i].pic[k].w <= 0) continue;
        j->p = &g_hrMid[i].pic[k]; j->kind = 2; j->spr = g_hrMid[i].b; j->id = 1000 + i * 4 + k;
        sprintf(j->pic, "m%03d_%03d_%d", g_hrMid[i].a, g_hrMid[i].b, k); sprintf(j->lab, "n%03d_%03d_%d", g_hrMid[i].a, g_hrMid[i].b, k); n++; }
    g_hmN = n; HrCacheRootInit(); HrTyresLoad();
    if (!HrMaskRead()) { HANDLE th[6]; int nt = 0; SYSTEM_INFO si; GetSystemInfo(&si); nt = (int)si.dwNumberOfProcessors - 1; if (nt < 1) nt = 1; if (nt > 6) nt = 6;
        g_hmNext = 0; for (i = 0; i < nt; i++) th[i] = CreateThread(NULL, 0, HrMaskThread, NULL, 0, NULL);
        for (i = 0; i < nt; i++) if (th[i]) { WaitForSingleObject(th[i], INFINITE); CloseHandle(th[i]); } else HrMaskThread(NULL);
        made = 1; HrMaskWrite(); }
    for (i = 0; i < g_hmN; i++) { HrPic *p = g_hmJ[i].p; int mw = 2 * p->w, mh = 2 * p->h, x; DWORD *px;   /* the textures (white, the mask in alpha) */
        if (!p->mkb || p->mkt) continue;
        if ((px = (DWORD *)malloc((size_t)mw * mh * 4)) != NULL) { for (x = 0; x < mw * mh; x++) px[x] = p->mkb[x] ? 0xffffffffu : 0x00ffffffu; p->mkt = GpuUpload(px, mw, mh); free(px); up += p->mkt != NULL; }
        free(p->mkb); p->mkb = NULL; }
    LOG("hdrider: %d pose masks (%s), %d textures, in %lu ms", g_hmN, made ? "made now" : "from the cache", up, (unsigned long)(GetTickCount() - t0));
    free(g_hmJ); g_hmJ = NULL; }
static void HrLoadPreload(void)   /* ridercol.inc RR_RiderRow: the race set up (its course loaded, the riders being placed - the player's colour row known) - his
                                      pictures next, behind the loading screen */
{   unsigned c[HR_PARTS]; int p, row;
    HrMasksLoad();   /* (the weapons' masks: every rider's, whatever the preload) */
    if (!HrWanted() || getenv("RR_HRNOPRELOAD")) return;
    HrCacheRootInit(); row = g_hrGameRow >= 0 ? g_hrGameRow : HrCacheRow(-1); HrCacheRow(row);
    memset(c, 0, sizeof c); for (p = 1; p < HR_PARTS; p++) c[p] = HrPlayerColour(row, p);
    HrPreload(c, 1); }

static volatile LONG g_hrAloneShot;   /* (test switch RR_SHOT_BIKEALONE: the player's bike seen lying - rrddraw.c saves the frame) */
static int HrMirrored(const RrGpuQuad *q)   /* the tile drawn mirrored (a lean the other way): its texture's u runs against the screen's x */
{   int a, b; for (a = 0; a < 4; a++) for (b = a + 1; b < 4; b++) if (fabsf(q->v[a] - q->v[b]) < 0.5f && fabsf(q->u[a] - q->u[b]) > 0.5f) return (q->u[b] - q->u[a]) * (q->x[b] - q->x[a]) < 0;
    return 0; }
/* the guard pose (user, 2026-12-20: "change it to parry / block ... do you have any sprite frames that can simulate a block ... you should probably only need two
   frames as you cant turn too dramatically while blocking", "this is the perfect pose", "there is no low-res drawing paths anymore everything is HD by default. it
   should be forced on"): while the player holds Parry / Block (race\arsenal.c: RrCourseProgress.guarding - not while his guard is broken) every riding pose of his
   but a swing is drawn as the guard picture of the side his nearest rival is on (RrCourseProgress.guardSide) - HR_GUARD_L the left arm over the helmet,
   HR_GUARD_R the right; a tile the game draws mirrored gets the other picture, so that on the screen the raised arm is always the rival's side.  Forced on: drawn
   whenever the pictures are installed, Game Options > HD Rider or not.  Test switch RR_GUARDPOSE=-1 / 1: the left / right guard all the time.  Returns the
   picture (HR_GUARD_L / _R), -1 = none; with a weapon HrQuad draws the weapon guard of that side instead (HR_BLK).  The helpers for the block reaction first:
   the block reaction (world3d.inc RR_ParryFx: g_rcReact): rider id's latest blow turned within the last 700 ms - role 0 he was hit, 1 he struck; kind 1 blocked /
   2 parried; side: where the attacker was (-1 left, 1 right, 0 not known); ms since.  0 = none */
static int HrReactOf(unsigned id, int *role, int *kind, int *side, double *ms)
{   int i, best = -1; double now = W3Ms(), bt = 1e18;
    if (!id) return 0;
    for (i = 0; i < 4; i++) { const W3React *r = &g_rcReact[i]; double d = now - r->t0;
        if ((r->obj == id || r->by == id) && r->t0 > 0 && d >= 0 && d < (r->by == id && r->kind >= 2 ? 1200 : 700) && d < bt) { bt = d; best = i; } }
    if (best < 0) return 0;
    *role = g_rcReact[best].obj == id ? 0 : 1; *kind = g_rcReact[best].kind; *side = g_rcReact[best].side; *ms = bt; return 1; }
/* the weapon guard's picture (HR_BLK + 0..4) at ms into the reaction: hit - the arm knocked level, up beside the visor (held: a parry longer), back down level, the guard */
static int HrBlockFrame(int kind, double ms)
{   double hold = 180;
    if (kind >= 2) return ms < 230 ? 4 : 0;   /* (a parry: no blow taken - the arm straight out level at the attacker, upright, and back to the guard: user 2026-12-21 "the parry
                                                  animation should probably not be exactly same as a block ... deflecting the impact back to the opponent", "remove ... that first initial
                                                  reaction frame. it should look like the player held their ground not pushed back") */
    return ms < 50 ? 1 : ms < hold ? 2 : ms < hold + 70 ? 3 : ms < hold + 140 ? 4 : 0; }
/* a rider stunned by the taser leans to the side he veers to: a little at once, more and more the longer it lasts, and back up when he has control again (degrees, + to the right; user 2026-12-23
   "the rider should already start leaning abit (not pose wise) and the longer they are stunned the more lean they are doing").  Eased by the clock, once a frame */
static float HrZapTilt(unsigned id)
{   static struct { unsigned id; float t; DWORD ms; } z[4]; int i, k = -1; float want = 0, f; DWORD now = GetTickCount();
    if (g_cmHaveProg) for (i = 0; i < g_cmProg.zapN && i < 4; i++) if (g_cmProg.zapId[i] == id) { f = g_cmProg.zapAge[i] / (float)(g_cmProg.zapAge[i] + g_cmProg.zapLeft[i]); want = g_cmProg.zapDir[i] * (6 + 20 * f); }
    for (i = 0; i < 4; i++) if (z[i].id == id) k = i;
    if (k < 0) { if (want == 0) return 0; for (k = 0, i = 1; i < 4; i++) if (z[i].ms < z[k].ms) k = i; z[k].id = id; z[k].t = 0; z[k].ms = now; }
    if (now - z[k].ms > 1000) z[k].t = want; else if (now != z[k].ms) z[k].t += (want - z[k].t) * (1 - expf(-(float)(now - z[k].ms) / 130.0f));
    z[k].ms = now; if (want == 0 && fabsf(z[k].t) < 0.3f) { z[k].id = 0; z[k].t = 0; return 0; }
    return z[k].t; }
/* the bike's tilt (degrees, + clockwise on the screen - the top to the right) at ms into the reaction: both riders thrown apart - the one hit leans away from the blow (a
   block 7 degrees; a parry: 3 INTO it, he deflects), the attacker away from him (a block 5, a parry - thrown off - 13, held longer); up in 70 ms, held, gone by ~0.5 s */
static float HrReactTilt(int role, int kind, int side, double ms)
{   double amp = role == 0 ? (kind >= 2 ? 3 : 7) : 5, hold = 160, f;   /* (kind 3: a parry made with an attack - as a parry; the parried attacker 5 degrees held 160 ms as a
                                                                    block's - 13 held 300 was too much with the shove's own lean: user 2026-12-21 "the parry is too extreme ... the bike angle") */
    if (!side) return 0;
    if (role == 1 && kind >= 2) {   /* (the parried attacker reels: rocked away from the parrier, back past upright and out again, dying away over 1.2 s - user 2026-12-24 "the parry effect should stagger the enemy") */
        double s = ms / 1000, on = ms < 70 ? ms / 70 : 1, end = ms > 1000 ? (1200 - ms) / 200 : 1;
        return end <= 0 ? 0 : (float)(8.5 * side * on * end * exp(-1.9 * s) * cos(6.283185307 * 1.35 * s)); }
    f = ms < 70 ? ms / 70 : ms < hold ? 1 : ms < hold + 300 ? 1 - (ms - hold) / 300 : 0; f = f * f * (3 - 2 * f);
    if (role == 0 && kind >= 2) return (float)(amp * f * side);   /* (a parry: the parrier leans into it, towards the attacker - he pushes, he is not pushed) */
    return (float)(amp * f * (role == 0 ? -side : side)); }
static int HrGuardPose(const RrGpuQuad *q)
{   static int test = -2; int side, s = q->riderSprite, role = 1, kind = 0, rs = 0, re; double ms = 1e9;
    if (test == -2) { const char *e = getenv("RR_GUARDPOSE"); test = e && *e ? atoi(e) : 0; }
    if (q->objKind != RRO_PLAYER || !g_w3On || !HrInstalled() || g_hrSpr[HR_GUARD_L].w <= 0 || g_hrSpr[HR_GUARD_R].w <= 0) return -1;
    re = HrReactOf(q->objId, &role, &kind, &rs, &ms) && role == 0 && ms < 500;
    if (re && kind == 3 && !(g_cmHaveProg && g_cmProg.guarding)) return -1;   /* (a parry made with an attack: his own swing frames play on - user 2026-12-21 "the weapon parry should
                                                                                  just be like a normal attack frames") */
    if (!test && (!g_cmHaveProg || (!g_cmProg.guarding && !re))) return -1;   /* (the key let go during the reaction: it plays out) */
    if (s < 0 || s >= HR_GUARD_L || !WpRidingPose(s) || WpClubSprite(s) || WpChainPose(s)) return -1;
    side = test ? test : re && rs ? rs : g_cmProg.guardSide;   /* (a blow turned: the guard on the attacker's side - the sparks' side, world3d.inc W3ParrySpawn) */
    return (side < 0) != (HrMirrored(q) != 0) ? HR_GUARD_L : HR_GUARD_R; }

static volatile int g_hrReactShot;   /* (test switch RR_REACTSHOT: this frame saved - rrddraw.c) */
/* the 3D arm's picture (HR_GUN) for the game's aim: tm = RrCourseProgress.taserMid (1 lowered, 2..4 the kick), step its aimStep (10 degrees each).  The arm eases to where the game has it, on the
   clock - up through its four heights in 0.1 s, round a picture every 14 ms -, so it moves on every frame drawn, not on the race's 30 ticks a second */
#define UZ_AHEAD 9   /* the Uzi's arm at most this picture round (g_g3Az: 70 degrees) */
#define UZ_ARMIN 7   /* ... and brought in to reload: this picture round, low */
static int HrGunFrame(int tm, int step, int right)
{   static double el, az, last; static int out, was = -1; static int held = -1; double now = G3Ms(), dt = now - last, to, d; int a, w = 0; last = now;
    while (w < 18 && g_g3Az[w] < 10 * step - 3) w++;   /* the game's own angle: somebody beside him, or not on the screen */
    if (dt > 150 || was != right) { el = 0; out = 0; held = -1; az = w; dt = 0; was = right; g_g3WantT = 0; }   /* (just drawn, or the other arm) */
    if (g_cmProg.aimId) { if (step > 2 && now - g_g3WantT < 100) { if (held < 0 && el < 2) az = g_g3Want; held = g_g3Want; } else if (step <= 2) held = w; }   /* (at the reticle - weapons.inc WpG3Aim) */
    if (g_cmProg.aimId && step > 2 && held < 0) { w = 18; az = 18; }   /* (ahead of him, not yet known where on the screen - the first picture of the arm: raised straight ahead, never out to the side first; user 2026-12-26 "we dont need it to go outwards") */
    if (held >= 0) w = held;   /* (nobody aimed at any more, the shot fired: it stays where it was) */
    if (g_cmProg.ranged == RRA_UZI) {   /* the Uzi never out of sight behind him (user 2026-12-28 "it vanishes occasionally"): straight ahead his own back and head hid it - the arm stops short of that, the wrist turns
                                           the barrel the rest of the way (weapons.inc); reloading, the gun is down beside him whichever way it pointed */
        static int cap = -1; if (cap < 0) { const char *e = getenv("RR_UZCAP"); cap = e ? atoi(e) : UZ_AHEAD; }   /* (test switch) */
        if (w > cap) w = cap; if (az > cap) az = cap; if (g_cmProg.reload >= 0 && (tm == 1 || g_cmProg.reload < RRA_UZI_ARMIN)) { static int in = -1; if (in < 0) { const char *e = getenv("RR_UZIN"); in = e ? atoi(e) : UZ_ARMIN; }   /* (test switch) */
            w = g_cmProg.reload < RRA_UZI_ARMIN ? 0 : in; held = -1; } }
    d = w - az; az += d > dt / 14 ? dt / 14 : d < -dt / 14 ? -dt / 14 : d;
    if (tm != 1) out = 1; to = tm != 1 ? 4 : out ? 0 : 3;
    if (g_cmProg.ranged == RRA_UZI && g_cmProg.reload >= 0) to = g_cmProg.reload < RRA_UZI_ARMIN ? 4 : 0;   /* (the reload: straight out while the old magazine drops, then in and low) */
    d = to - el; el += d > dt / 25 ? dt / 25 : d < -dt / 25 ? -dt / 25 : d;
    a = (int)(az + 0.5); if (a < 0) a = 0; if (a > 18) a = 18;
    if (tm >= 6) {   /* the long guns worked with one hand (gun3d_sg.inc).  The shotgun, 21 pictures of 42 ms: held up beside him by the pump, the arm jerked down - the pump dragged open -, and back up - the gun lags, it shuts -, up again (user 2026-12-26 "shotgun cock needs to go down and then back up again"; 0..10
                        HR_BR's, 102 / 103 the muzzle coming down onto the target, the kick's pictures).  The rifle, 14 of 66 ms (as long a reload as the shotgun's): spun round the lever, muzzle down first, the arm
                        swinging it (HR_RF's 12 for each of 4 ways he aims: thrown down, scooped in, up and over), up again */
        static const unsigned char pump[21] = { 0, 0, 1, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 9, 9, 10, 0, 102, 103 };
        static double t0; static int lt; int k, sg = g_cmProg.ranged == RRA_SHOTGUN, n = sg ? 21 : RF_RL + 2; if (tm < lt || now - t0 > 1000) t0 = now - 33.0 * (tm - 6); lt = tm; { double e = now - t0, f = 33.4 * (tm - 6); if (e < f) e = f; if (e > f + 34) e = f + 34; k = (int)(e / (sg ? 42 : 66)); }   /* (never apart from the race's own ticks: all of it is seen) */
         if (k > n - 1) k = n - 1; if (k < 0) k = 0;
        el = 4; if (sg) return pump[k] >= 100 ? 19 + 3 * ((a + 1) / 2) + 103 - pump[k] + (right ? G3_N : 0) : HR_BR - HR_GUN + pump[k] + (right ? HR_BRN : 0);
        return k >= RF_RL ? a + (right ? G3_N : 0)   /* (round once, straight onto the target: the arm's pictures on its way up dipped the muzzle again - it looked like the spin turning back, user 2026-12-26) */
            : HR_RF - HR_GUN + RF_RL * (g_g3Az[a] < 27 ? 0 : g_g3Az[a] < 57 ? 1 : g_g3Az[a] < 78 ? 2 : 3) + k + (right ? HR_RFN : 0); }
    if (g_cmProg.ranged == RRA_UZI) {   /* the Uzi: no kick up - every shot drives the arm and the gun straight back and lets them forward again (user 2026-12-26 "it should recoil backwards"): half way, all the way, half way */
        static int la = -1; static double t0; int s = g_cmProg.starAge; double ms; if (s >= 0 && (la < 0 || s < la)) t0 = now; la = s; ms = now - t0;
        if (s >= 0 && ms < 80) { el = 4; return HR_UZ - HR_GUN + 2 * a + (ms >= 14 && ms < 50) + (right ? HR_UZN : 0); } }
    if (tm >= 2 && tm <= 4) { el = 4; a = 19 + 3 * ((a + 1) / 2) + tm - 2; }
    else if (el < 3.99) a = 49 + 4 * ((a + 1) / 3) + (int)el;
    return a + (right ? G3_N : 0); }
/* how big riding picture spr is against the near ones: the game has two small ones for riders far off, 22 half the size, 23 a quarter */
static float HrFar(int spr) { return spr == 22 ? 65.0f / 128 : spr == 23 ? 0.25f : 1; }
/* RR_GpuQuad: a rider tile in an HD Rider race - drawn here (1), else the normal way (0) */
static int g_gunDrawn, g_gunPs;   /* (this rider picture's gun: 1 = drawn, the arm's picture) */
static int HrQuad(const RrGpuQuad *q)
{   g_gunDrawn = 0; g_gunPs = -1; const HrPic *p; GpuTex *tx = NULL; RrGpuQuad q2; unsigned c[HR_PARTS]; int k, wpn, lw, cut, dspr, pi, ch, j, bk, gs, ps, guardW = 0, gr, blk = -1, role, rkind, rside, armMid = 0; HrRider *r; HrMid *m; HrPic gp; double rms; float psc = 1;
    if (q->riderSprite < 0 || q->riderSprite >= HR_SPR || q->objDepth < 0) return 0;
    if (!g_hrMasksDone && HrOn()) HrMasksLoad();   /* (made at the race load - HrLoadPreload; here only if that did not run) */
    gs = HrGuardPose(q);   /* (the guard pose: drawn here even with HD Rider off) */
    gr = gs == HR_GUARD_R;   /* (the mirrored picture) */
    if (gs < 0 && !HrOn()) return 0;
    ps = gs >= 0 ? gs : q->riderSprite;   /* the picture drawn */
    if (gs < 0 && q->objKind == RRO_PLAYER && g_cmHaveProg && (g_cmProg.taserMid || (g_cmProg.taserOut && g_cmProg.aimStep))) {   /* the ranged weapon's arm half way out or back: the backhand's lowered arm, the club cut out (race\arsenal.c RANGED_OUT) */
        armMid = q->riderSprite == 178 || q->riderSprite == 197 ? 142 : q->riderSprite == 193 ? 161 : 0;
        if (armMid && g_cmProg.taserMid > 1) armMid = g_cmProg.taserMid <= 4 ? HR_KICK + 3 * (q->riderSprite == 178 ? 0 : q->riderSprite == 197 ? 1 : 2) + g_cmProg.taserMid - 2 : 0;   /* (the gun's kick: the arm bent a little; 5: out again) */
        if (g_cmProg.aimStep > 0 && g_cmProg.taserMid != 1) { int set = q->riderSprite == 178 ? 0 : q->riderSprite == 197 ? 1 : q->riderSprite == 193 ? 2 : -1, k = g_cmProg.aimStep - 1 + (g_cmProg.taserMid == 3 ? 1 : g_cmProg.taserMid == 4 ? 2 : 0);   /* (aimed further ahead) */
            armMid = set < 0 ? 0 : HR_AIM + 11 * set + (k > 10 ? 10 : k); }
        if (armMid && g_hrSpr[armMid].w > 0 && !g_hrSpr[armMid].bad) ps = armMid; else armMid = 0; }
    {   static int old = -1; int s = q->riderSprite, tm = g_cmProg.taserMid, n; if (old < 0) old = getenv("RR_OLDGUNPOSE") != NULL;   /* (a gun: upright) */
        if (!old && gs < 0 && q->objKind == RRO_PLAYER && g_cmHaveProg && g_cmProg.taserOut && g_cmProg.ranged != RRA_STARS && g_cmProg.ranged != RRA_BO && (s == 178 || s == 197 || s == 193)) {
            n = HR_GUN + HrGunFrame(tm, g_cmProg.aimStep, s == 193); g_gunPs = n; if (g_hrSpr[n].w > 0 && !g_hrSpr[n].bad) ps = armMid = n; } }
    { const HrPic *hp = &g_hrSpr[q->riderSprite]; if (q->w != hp->w - 2 * hp->ox || q->h != hp->h - hp->oy) return 0; }   /* (another sprite set than the pictures': LoBob) */
    if (q->objKind == RRO_PLAYER) { static int lg = -1, last = -1, m; if (lg < 0) lg = getenv("RR_WPPOSELOG") != NULL; if (lg && q->riderSprite != last && m++ < 400) { last = q->riderSprite; LOG("hrpose frame %lu spr %d", (unsigned long)g_gpuFrame, q->riderSprite); } }   /* (test switch RR_WPPOSELOG=1) */
    if (q->riderSprite >= 319 && q->riderSprite <= 322) { static int lg = -1, m; int pl = q->objKind == RRO_PLAYER || (q->objFlags & RRQ_MYBIKE);   /* (test switch RR_SHOT_BIKEALONE=1: a bike left lying -
                                                                    whose colours, and the frame saved: rrddraw.c) */
        if (lg < 0) lg = getenv("RR_SHOT_BIKEALONE") != NULL;
        if (lg) { if (m++ < 40) LOG("bikealone frame %lu spr %d kind %d row %d player %d", (unsigned long)g_gpuFrame, q->riderSprite, q->objKind, q->riderRow, pl); if (pl) g_hrAloneShot = 1; } }
    lw = (gs < 0 && q->objKind == RRO_PLAYER && WpClubSprite(q->riderSprite)) ? WpPlayerPic(q->riderSprite) : WpRiderPic(q);   /* the weapon in his hand on a swing (weapons.inc; a computer
                                                                    rider: an assassin's katana) - drawn live over his picture (WpSwingLive; the nunchucks and the stop sign: their own, below) */
    if (lw < 0) lw = 0;
    wpn = lw > 0 || armMid == 142 || armMid == 161;   /* the picture: with the game's club cut out (WpClubCut) - one picture whatever the weapon (user, 2026-12-22 "they should all be live drawn overlays") */
    bk = WpBackOf(q) << 16;   /* the weapon on the back (weapons.inc: drawn live, WpBackLive) - not in the picture */
    if (bk) { int a, b2, mir = 0;   /* the tile drawn mirrored (a lean the other way): the weapon turned so that on the screen it is the same way round (+ 0x80) - user, 2026-12-04 "the
                                       weapon on the back is inverse when turning. it should not be mirrored with the biker sprite" */
        for (a = 0; a < 4 && !mir; a++) for (b2 = a + 1; b2 < 4; b2++) if (fabsf(q->v[a] - q->v[b2]) < 0.5f && fabsf(q->u[a] - q->u[b2]) > 0.5f) { mir = (q->u[b2] - q->u[a]) * (q->x[b2] - q->x[a]) < 0; break; }
        if (mir) bk |= 0x80 << 16;
        { static int lg = -1; static unsigned char seen[HR_SPR][2]; if (lg < 0) lg = getenv("RR_BACKLOG") != NULL; if (lg && !seen[q->riderSprite][mir]) { seen[q->riderSprite][mir] = 1; LOG("backwpn frame %lu kind %d spr %d wpn %d mirrored %d x %.0f", (unsigned long)g_gpuFrame, q->objKind, q->riderSprite, (bk >> 16) & 0x7f, mir, q->x[0]); } } }   /* (test switch RR_BACKLOG=1) */
    { static int old = -1; if (old < 0) old = getenv("RR_OLDGUARDWPN") != NULL;   /* (test switch RR_OLDGUARDWPN=1: the weapon stays on his back in the guard, as before) */
        if (gs >= 0 && bk && !old) { guardW = (bk >> 16) & 0x7f; bk = 0; }
        { static int lg = -1, n; if (lg < 0) lg = getenv("RR_GUARDLOG") != NULL; if (lg && gs >= 0 && n++ < 20) LOG("guardpose frame %lu gs %d spr %d back %d", (unsigned long)g_gpuFrame, gs, q->riderSprite, guardW); } }   /* the guard: the weapon off his back, into his raised fist (weapons.inc WpGuardWeapon) */
    if (gs >= 0 && guardW) {   /* with a weapon: the weapon guard - pose 176, the arm lowered, the weapon up through the fist (user, 2026-12-20 "it should be a lowered arm 40 degrees
                                  lower") - and on a blow turned its reaction (HrBlockFrame); test switch RR_OLDBLOCK=1: the old guard */
        static int old = -1; int i, ok = 1; if (old < 0) old = getenv("RR_OLDBLOCK") != NULL;
        for (i = 0; i < 2 * HR_BLK_N; i++) ok &= g_hrSpr[HR_BLK + i].w > 0;
        if (ok && !old) { blk = HrReactOf(q->objId, &role, &rkind, &rside, &rms) && role == 0 ? HrBlockFrame(rkind, rms) : 0;
            gs = ps = HR_BLK + blk + (gr ? HR_BLK_N : 0);
            { static int lg = -1, last = -1; if (lg < 0) lg = getenv("RR_GUARDLOG") != NULL; if (lg && blk != last) { last = blk; LOG("blockframe frame %lu pic %d (%d)", (unsigned long)g_gpuFrame, gs, blk); } } } }
    HrColours(q, c); r = HrRiderOf(q, &ch);
    if (q->objKind == RRO_PLAYER && (g_hrPreGen != g_w3texGen || g_hrPreCol != HrKey(c, 0, 0))) { int t, l;
        for (t = 0; t < HR_TEX; t++) if (g_hrTex[t].keep == (unsigned)g_w3texGen + 1) {   /* (the set made at the load in other colours: freed - the textures and their slots) */
            for (l = 0; l < g_hrTex[t].t.nl; l++) if (g_hrTex[t].t.lv[l]) SDL_DestroyTexture(g_hrTex[t].t.lv[l]); memset(&g_hrTex[t], 0, sizeof g_hrTex[t]); }
        HrCacheRootInit(); if (g_hrPreFresh && g_hrPreGen == g_w3texGen) { char set[16]; _snprintf(set, sizeof set - 1, "%08lx", (unsigned long)g_hrPreCol); set[sizeof set - 1] = 0; HrCacheDrop(set); }   /* (the load's guess, just written: no use) */ HrCacheRow(q->riderRow >= 0 ? q->riderRow : 0); HrPreload(c, 0); }   /* (not made at the load,
                                                                    or in other colours - his row: remembered for the next load) */
    j = (int)(g_gpuFrame - r->start); cut = wpn; dspr = ps;   /* (cut, dspr: whether the picture drawn has the club cut out, and which pose it is - the live weapon's) */
    if (gs < 0 && !wpn && r->prev != r->cur && (m = HrMidFor(r->prev, r->cur)) != NULL && j < m->n) {   /* an in-between (not ready: B itself; none into the guard) */
        tx = HrMidTex(m, j, HrKey(c, 1000 + (int)(m - g_hrMid) * 4 + j, 0), c, 1); p = &m->pic[j]; if (tx) dspr = -1; }
    if (!tx) { tx = HrSpriteTex(ps, HrKey(c, ps, wpn), c, wpn, 1); p = &g_hrSpr[ps]; }
    static unsigned waited[HR_SPR];   /* (when it last waited for that pose: never twice within 60 scenes - a texture table with no slot free would wait every frame) */
    if (!tx && (q->objKind == RRO_PLAYER || (wpn && q->objKind == RRO_RIDER && q->riderRow == 15)) && !g_hrSpr[ps].bad && (!waited[ps] || g_gpuFrame - waited[ps] > 60) && (waited[ps] = g_gpuFrame | 1)) {   /* the player's pose not made yet: waited for (~12 ms, once a pose a race) - the game's tile is in the
                                                                              original's colours, not the player's: a pink and yellow rider for the first 2..3 frames of every new
                                                                              lean and of a crash (user, 2026-12-03 "check if it looks a bit floaty", each frame checked) */
        DWORD t0 = GetTickCount(); DWORD key = HrKey(c, ps, wpn);
        while (!tx && GetTickCount() - t0 < 80) { Sleep(1); tx = HrSpriteTex(ps, key, c, wpn, 1); if (g_hrSpr[ps].bad) break; }
        if (g_pfOn > 0) LOG("hdrider: waited %lu ms for the player's pose %d (%s)", (unsigned long)(GetTickCount() - t0), ps, tx ? "made" : "not ready"); }   /* (RR_PROFILE / RR_FRAMELOG: frame pacing) */
    {   static int sy = -1; if (sy < 0) sy = getenv("RR_HRSYNC") != NULL;   /* (test switch RR_HRSYNC=1: every rider's picture waited for - else which frame shows a new pose depends on how fast the frames go by, and
                                                                    pictures of two builds cannot be compared) */
        if (sy && !tx && !g_hrSpr[ps].bad) { DWORD t0 = GetTickCount(), key = HrKey(c, ps, wpn); while (!tx && !g_hrSpr[ps].bad && GetTickCount() - t0 < 500) { Sleep(1); tx = HrSpriteTex(ps, key, c, wpn, 1); } p = &g_hrSpr[ps]; } }
    {   /* the field at the start line: the race's first scenes wait for the other riders' pictures (behind the first frame, the countdown not begun) - they stood there as the game's own
           tiles, blurry, thicker, in other colours, until the workers had them (user 2026-12-22 "weird popin first time load where the biker image looks bigger than what it is then
           fixes itself").  And each one's upright pose kept for the race: what a pose not made yet falls back to (below).  RR_OLDSTARTPOP=1: as before */
        static int old = -1, gen = -1; static unsigned f0; static double spent; static struct { unsigned id; DWORD key; } up[24]; static int nup;
        if (old < 0) old = getenv("RR_OLDSTARTPOP") != NULL;
        if (gen != g_w3texGen) { gen = g_w3texGen; f0 = g_gpuFrame; spent = 0; nup = 0; }
        if (!old && gs < 0 && q->objKind == RRO_RIDER) { DWORD k3 = HrKey(c, 3, 0); int u; GpuTex *t3;
            if (!tx && g_gpuFrame - f0 < 12 && spent < 3000) { LARGE_INTEGER a, z, fq; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&fq); z = a;
                while (!tx && !g_hrSpr[ps].bad && (z.QuadPart - a.QuadPart) * 1000.0 / fq.QuadPart < 400) { Sleep(1); tx = HrSpriteTex(ps, HrKey(c, ps, wpn), c, wpn, 1); QueryPerformanceCounter(&z); }
                spent += (z.QuadPart - a.QuadPart) * 1000.0 / fq.QuadPart; g_pausedQpc += z.QuadPart - a.QuadPart; }
            for (u = 0; u < nup && !(up[u].id == q->objId && up[u].key == k3); u++) ;
            if (u == nup && nup < 24 && g_hrSpr[3].w > 0 && !g_hrSpr[3].bad && (t3 = HrSpriteTex(3, k3, c, 0, 0)) != NULL) { HrKeep(t3); up[nup].id = q->objId; up[nup++].key = k3; } } }
    if (gs < 0 && (ch || (g_gpuFrame & 15) == 0)) HrPrefetch(q->riderSprite, c);
    static int oldKat = -1; if (oldKat < 0) oldKat = getenv("RR_OLDKAT") != NULL;   /* (test switch RR_OLDKAT=1: as before - not asked for ahead, not kept) */
    if (q->objKind == RRO_RIDER && q->riderRow == 15 && !oldKat) { int k2;   /* an assassin: his 8 swing pictures with the club cut out asked for / kept, every scene he is drawn - a swing is a few
                                                                     frames and comes seconds apart: the picture was not made in time, or had gone to another rider after 120 scenes unused, and the
                                                                     game's club tile was drawn instead (user, 2026-12-20 "after awhile it reverts back to a club") */
        for (k2 = 0; k2 < WP_KATN; k2++) { int ks = g_wpKatBase[k2]; if (g_hrSpr[ks].w > 0) { GpuTex *kt = HrSpriteTex(ks, HrKey(c, ks, 1), c, 1, 0); if (kt) HrKeep(kt); } } }
    if (!tx && q->objKind == RRO_RIDER && q->riderRow == 15 && WpClubSprite(q->riderSprite)) { static int lg = -1; if (lg < 0) lg = getenv("RR_KATLOG") != NULL;
        if (lg) LOG("katana: scene %lu an assassin's swing %d drawn as the game's club (picture not ready)", (unsigned long)g_gpuFrame, q->riderSprite); }   /* (test switch RR_KATLOG=1) */
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDHRFALLBACK") != NULL;   /* a computer rider's pose not made yet (or its texture gone to another rider): his last pose that is,
                                                                    in his own colours - the game's tile is in the original palette's, his colours flashed to another scheme (user 2026-12-21 "the rider
                                                                    opponent sometimes colours are not correct they go back to another palette"); RR_OLDHRFALLBACK=1: the game's tile, as before */
        static unsigned nMiss, nSaved, nSame, nSize, nPeek; static int lg = -1; if (lg < 0) lg = getenv("RR_HRMISSLOG") != NULL;
        if (tx && r && q->objKind == RRO_RIDER && gs < 0) r->ok = ps + 1;
        /* off his bike (user 2026-12-23 "the first two frames of the rider coming off the bike looks like the pose of them being on the bike"): the fall's first picture was not made yet, so his
           last pose - on the bike - flew through the air for ~7 frames, his bike already lying on the road.  Now a near rider's first fall pictures (241 a knock-off, 261 / 270 the other
           falls) are made while he rides, the next ones at the first; one not ready is waited for, as the player's; and a riding pose never stands in for a fall */
        if (q->objKind == RRO_RIDER && gs < 0 && !old) { int fall = !HrRiding(ps), i3;
            if (!fall && q->objDepth < 8 && ((g_gpuFrame + q->objId / 64) & 15) == 0) { HrSpriteTex(241, HrKey(c, 241, 0), c, 0, 0); HrSpriteTex(261, HrKey(c, 261, 0), c, 0, 0); HrSpriteTex(270, HrKey(c, 270, 0), c, 0, 0); }
            if (fall && ch) for (i3 = 1; i3 <= 3 && ps + i3 < HR_GUARD_L; i3++) HrSpriteTex(ps + i3, HrKey(c, ps + i3, 0), c, 0, 0);
            if (!tx && fall && !g_hrSpr[ps].bad && r && r->ok > 0 && HrRiding(r->ok - 1)) { DWORD t0 = GetTickCount(), key = HrKey(c, ps, wpn);
                while (!tx && GetTickCount() - t0 < 60) { Sleep(1); tx = HrSpriteTex(ps, key, c, wpn, 1); if (g_hrSpr[ps].bad) break; }
                if (tx) p = &g_hrSpr[ps];
                if (lg) LOG("hrfall: waited %lu ms for a rider's fall pose %d (%s)", (unsigned long)(GetTickCount() - t0), ps, tx ? "made" : "not ready"); }
            if (tx && r) r->ok = ps + 1; }
        if (!tx && q->objKind == RRO_RIDER && gs < 0 && !old) { int cand[3], n = 0, i2; nMiss++;   /* (his last pose drawn from a picture, the one before, the upright riding pose 3) */
            int rs = q->riderSprite; if (r && r->ok > 0) cand[n++] = r->ok - 1; if (r) cand[n++] = r->prev; cand[n++] = 3;
            if (wpn && q->riderRow != 15 && g_hrSpr[rs].w > 0 && (tx = HrTexPeek(&g_hrSpr[rs], rs, HrKey(c, rs, 0))) != NULL) { p = &g_hrSpr[rs]; cut = 0; dspr = rs; nSaved++; }   /* (first his own pose with the game's
                                                                    club - the cut one is the one most often not made yet: no weapon of his own over it then) */
            for (i2 = 0; i2 < n && !tx; i2++) { int pv = cand[i2], kk;
                if (pv < 0 || pv >= HR_SPR || pv == ps || g_hrSpr[pv].w <= 0 || (HrRiding(pv) && !HrRiding(ps))) continue;   /* (never the riding pose for a fall) */
                for (kk = 0; kk < 2 && !tx; kk++) if ((tx = HrTexPeek(&g_hrSpr[pv], pv, HrKey(c, pv, kk ? 0 : wpn))) != NULL) { cut = kk ? 0 : wpn; dspr = pv; }
                if (tx) {   /* (on its own canvas size: centred across the tile, its tyre on the tile's bottom - as the guard
                                                                    picture; most poses' tiles differ in size) */
                    gp = g_hrSpr[pv]; gp.ox = (gp.w - q->w) / 2; gp.oy = gp.h - q->h; p = &gp; nSaved++; if (i2) nSize++;
                    psc = HrFar(ps) / HrFar(pv);   /* (a near pose for a far one, or the other way: at this one's size - he was drawn twice, four times as big for a frame; user 2026-12-26 "why does the bike in front of the player grow in size randomly") */
                    if (lg && psc != 1 && atoi(getenv("RR_HRMISSLOG")) == 2) g_hrReactShot = 1;   /* (RR_HRMISSLOG=2: that frame saved) */
                    if (lg && psc != 1) LOG("hrsize: frame %lu rider %08x pose %d drawn with %d, scaled %.2f", (unsigned long)g_gpuFrame, q->objId, ps, pv, psc); } }
            if (!tx) nPeek++; nSame = 0;
            if (lg && (nMiss & 63) == 1) LOG("hrmiss: %u computer-rider tiles not ready, %u drawn with another pose of his (%u of them not his last drawn one), %u still the game's tile%s", nMiss, nSaved, nSize, nPeek, nSame ? "" : ""); } }
    if (!tx) return 0;   /* (not ready yet: the game's tile this frame) */
    if (q->objKind == RRO_PLAYER) HrKeep(tx);
    if (gs >= 0 && p == &g_hrSpr[gs]) {   /* the guard picture on a canvas over the game's tile: centred across it, its bottom (the tyre) on the tile's */
        gp = *p; gp.ox = (gp.w - q->w) / 2; gp.oy = gp.h - q->h; p = &gp; }
    if (armMid >= HR_GUN && p == &g_hrSpr[armMid]) {   /* (its tyre where the stretched pose's is; the weapon on his back where the riding pose has it) */
        int rt = G3_RT(armMid); gp = *p; gp.ox = (rt ? 30 : 70) - (q->riderSprite == 178 ? 82 : q->riderSprite == 197 ? 72 : 24); gp.oy = gp.h - q->h;
        if (g_hrSpr[3].bka[2] > 0) { memcpy(gp.bka, g_hrSpr[3].bka, sizeof gp.bka); if (!rt) gp.bka[0] += 160; gp.bka[1] += 64; }   /* (the canvas: 160 more on the left arm's side, 64 on top) */
        p = &gp; }
    else if (armMid >= HR_KICK && p == &g_hrSpr[armMid]) {   /* (the same body on the same canvas: the back's place is the stretched pose's) */
        gp = *p; memcpy(gp.bka, g_hrSpr[q->riderSprite].bka, sizeof gp.bka); gp.mkb = g_hrSpr[q->riderSprite].mkb; gp.mkt = g_hrSpr[q->riderSprite].mkt; p = &gp; }
    else if (armMid && p == &g_hrSpr[armMid]) {   /* (the lowered arm: its tyre where the stretched one's is - the tyres' middles in sprite pixels) */
        gp = *p; gp.ox = (armMid == 142 ? 102 : 22) - (q->riderSprite == 178 ? 82 : q->riderSprite == 197 ? 72 : 24); gp.oy = gp.h - q->h;
        if (g_hrSpr[q->riderSprite].bka[2] > 0) { memcpy(gp.bka, g_hrSpr[q->riderSprite].bka, sizeof gp.bka); gp.bka[0] += 4 * gp.ox; gp.bka[1] += 4 * gp.oy; gp.mkt = NULL; }   /* (the weapon on his back stays; this pose's mask is the club swing's, not the back's) */
        p = &gp; }
    q2 = *q;
    float pw2 = p->w * psc, ph2 = p->h * psc, pox = psc == 1 ? (float)p->ox : (pw2 - q->w) / 2, poy = psc == 1 ? (float)p->oy : ph2 - q->h;   /* (the canvas in the tile's pixels) */
    if (psc != 1 || p->ox || p->oy || p->w != q->w || p->h != q->h) {   /* an in-between on its canvas: the quad extended over it (bilinear in the tile's texel coordinates) */
        float uL = q->u[0], uR = q->u[0], vT = q->v[0], vB = q->v[0], du, dv;
        for (k = 1; k < 4; k++) { if (q->u[k] < uL) uL = q->u[k]; if (q->u[k] > uR) uR = q->u[k]; if (q->v[k] < vT) vT = q->v[k]; if (q->v[k] > vB) vB = q->v[k]; }
        du = uR - uL; dv = vB - vT; if (du < 0.5f || dv < 0.5f) return 0;
        {   int c00 = 0, c10 = 0, c11 = 0, c01 = 0;   /* the corners at (s, t) = (0, 0), (1, 0), (1, 1), (0, 1) */
            for (k = 0; k < 4; k++) { int s = q->u[k] > (uL + uR) * 0.5f, t = q->v[k] > (vT + vB) * 0.5f; if (!s && !t) c00 = k; else if (s && !t) c10 = k; else if (s && t) c11 = k; else c01 = k; }
            for (k = 0; k < 4; k++) { int s = q->u[k] > (uL + uR) * 0.5f, t = q->v[k] > (vT + vB) * 0.5f;
                float U = s ? uR + (pw2 - pox - q->w) : uL - pox, V = t ? vB + (ph2 - poy - q->h) : vT - poy, S = (U - uL) / du, T = (V - vT) / dv;
                q2.x[k] = (1 - S) * (1 - T) * q->x[c00] + S * (1 - T) * q->x[c10] + S * T * q->x[c11] + (1 - S) * T * q->x[c01];
                q2.y[k] = (1 - S) * (1 - T) * q->y[c00] + S * (1 - T) * q->y[c10] + S * T * q->y[c11] + (1 - S) * T * q->y[c01];
                q2.u[k] = (U + pox) / psc; q2.v[k] = (V + poy) / psc; } } }
    {   /* the tyre on the road (user, 2026-11-27: "the bike is abit floating off the floor when turning"): the game puts each pose's tile by its own anchor - the tuck and leaning
           poses a few units higher than the upright one (RR_W3LOGBIKE=2: 3's bottom -26, 252's -22), unseen on the original's small picture, a gap under the 4x one.  Every
           pose that floats now has its tyre - the lowest opaque row of the picture under its middle - as far under the road line the game projects at the rider's depth
           (W3OrigAt) as the upright pose's (HR_FOOTREF: 3's, measured with RR_HRFOOTLOG=1 on City - 252 floated 3 units, the leaning 14 / 19 12); it was 252 / 253 lowered by 4 alone.  Test switch RR_HRDROP=0: as the game has them */
        static int on = -1; double ocx, ory, osc;
        if (on < 0) { const char *e = getenv("RR_HRDROP"); on = !(e && *e == '0'); }
        /* (the tyre row: HrFootFind, on the worker) */
        /* the riding poses turn about the back tyre (user 2026-12-22 "these all need to be aligned from the tyre"): its contact point - HrPic.tyx / tyy, the picture's own - stands at one
           height under the road line in every pose (the upright one's, HR_FOOTREF), at the bike's lateral (W3Place: it was the tail lamp, level with the tyre only upright) and the
           shadow starts there (W3Sprites).  Before: the row under the picture's middle + lean x 0.4 - the tyre went 28 (upright) .. 58 units (20) down the road with the lean, up to 50 pixels
           across it.  Each pose's own offset is its mean, the frame to frame bounce kept.  RR_OLDTYREPIVOT=1 as before */
        static int oldP = -1; int spB = q->riderSprite, own;
        if (oldP < 0) oldP = getenv("RR_OLDTYREPIVOT") != NULL;
        own = dspr >= 0;   /* (a pose's own picture, or the guard's / a long weapon's on its canvas; else an in-between) */
        if (on && !oldP && q->objKind == RRO_PLAYER && !(q->objFlags & RRQ_SHADOW) && HrRiding(spB) && p->foot > 0 && (own || (m && HrRiding(m->a)))
            && W3OrigAt(q->objDepth, &ocx, &ory, &osc) && osc > 0) {
            /* (the mean is one for all the poses, each pose by a small offset of its own (ofs), learned from the step at each change of pose - a jump's own movement is no offset, kept: with a mean each, the riding pose's followed a hill and the swings' stayed at
               the last one's - the bike jumped up to 23 units at each picture of a swing held on the Sierra's fork B (user 2027-01-02 "when i hold down attack the bike bounces around
               alot").  RR_OLDPOSEMEAN=1 as before) */
            static float mn[HR_SPR], ofs[HR_SPR], base, bp0, ease, fin0; static int nm[HR_SPR], sp0 = -1, oldM = -1; static unsigned long f0; float bx, by, tx2, ty2, b, dy, bn, fin;
            if (oldM < 0) oldM = getenv("RR_OLDPOSEMEAN") != NULL;
            HrPoint(q, q->w, q->h, 0.5f, 1, &bx, &by);   /* (the game's own tile: its bottom is the tyre in every pose) */ HrPoint(&q2, p->w, p->h, p->tyx, p->tyy, &tx2, &ty2);
            b = (by - (float)ory) / (float)osc;   /* (units under the road line) */
            if (b > -20 && b < 70) { mn[spB] = nm[spB] ? mn[spB] + (b - mn[spB]) * (nm[spB] < 20 ? 1.0f / (nm[spB] + 1) : 0.05f) : b; if (nm[spB] < 1000) nm[spB]++; }
            dy = nm[spB] ? (float)-HR_FOOTREF + (b - mn[spB]) - (ty2 - (float)ory) / (float)osc : 0; if (dy > 30) dy = 30; if (dy < -30) dy = -30;
            bn = b - mn[spB];
            if (!oldM) {
                int ch = sp0 >= 0 && spB != sp0;
                if (sp0 < 0 || (unsigned long)g_gpuFrame - f0 > 30) { base = b - ofs[spB]; ch = 0; ease = 0; } else if (spB != sp0) { float d = b - ofs[spB] - bp0; if (d > -8 && d < 8) ofs[spB] += d * 0.3f; if (ofs[spB] > 12) ofs[spB] = 12; if (ofs[spB] < -12) ofs[spB] = -12; }   /* (a new race, or back on the bike: afresh) */
                b -= ofs[spB]; bp0 = b;
                if (b > -20 && b < 70) base += (b - base) * 0.05f;
                bn = b - base; sp0 = spB; f0 = (unsigned long)g_gpuFrame;
                dy = (float)-HR_FOOTREF + bn - b; if (dy > 30) dy = 30; if (dy < -30) dy = -30;   /* (held near the game's own place on a steep hill, as ever: from the tile's bottom, the same in every pose) */
                dy += b;   /* (where the tyre stands) */
                ease *= 0.85f; if (ch && dy - fin0 > -12 && dy - fin0 < 12) ease = fin0 - dy;   /* (the step left at a change of pose - a bump of the road on that very frame - eased in over some frames; a jump's bigger ones not) */
                dy += ease; fin0 = dy; dy -= (ty2 - (float)ory) / (float)osc; }
            fin = (ty2 - (float)ory) / (float)osc + dy;
            for (k = 0; k < 4; k++) q2.y[k] += dy * (float)osc;
            g_hrTyU = p->tyx; g_hrTyV = p->tyy;
            { static int lg = -1; if (lg < 0) lg = getenv("RR_HRFOOTLOG") != NULL; if (lg) LOG("hrtyre spr %d%s at %.3f,%.3f under %.1f mean %.1f moved %+.1f stands %.2f", spB, own ? gs >= 0 ? " (guard)" : "" : " (in-between)", p->tyx, p->tyy, b, oldM ? mn[spB] : base, dy, fin); }
            { static int init = 0, left[HR_SPR]; static unsigned long lastf[HR_SPR];   /* (test switch RR_POSESHOT, as below) */
              if (!init) { const char *e = getenv("RR_POSESHOT"); init = 1; while (e && *e) { int v2 = atoi(e); if (v2 >= 0 && v2 < HR_SPR) left[v2] = 4; e = strchr(e, ','); if (e) e++; } }
              if (left[spB] > 0 && (lastf[spB] == 0 || (unsigned long)g_gpuFrame - lastf[spB] > 8)) { lastf[spB] = (unsigned long)g_gpuFrame; left[spB]--; g_hrReactShot = 1; } } }
        else if (on && p->foot > 0 && q->objKind == RRO_PLAYER && W3OrigAt(q->objDepth, &ocx, &ory, &osc)) {
            float y0 = q2.y[0], y1 = q2.y[0], ty, d; for (k = 1; k < 4; k++) { if (q2.y[k] < y0) y0 = q2.y[k]; if (q2.y[k] > y1) y1 = q2.y[k]; }
            ty = y0 + (y1 - y0) * (float)p->foot / (4.0f * p->h); d = (float)ory - ty;
            { static int lg = -1; if (lg < 0) lg = getenv("RR_HRFOOTLOG") != NULL; if (lg) LOG("hrfoot spr %d foot %d/%d tile %.1f..%.1f tyre %.1f road %.1f sc %.4f -> %+.1f u %+.2f", q->riderSprite, p->foot, 4 * p->h, y0, y1, ty, ory, osc, d, d / osc); }
            if (osc > 0 && ps >= 0 && ps < HR_SPR) {   /* (each pose's mean over the frames it is drawn - its anchor's offset; the frame to frame bounce kept) */
                static float av[HR_SPR]; static int na[HR_SPR]; int sp = gs >= 0 ? ps : q->riderSprite; float u = d / (float)osc, up;
                if (u > -60 && u < 20) { av[sp] = na[sp] ? av[sp] + (u - av[sp]) * (na[sp] < 20 ? 1.0f / (na[sp] + 1) : 0.05f) : u; if (na[sp] < 1000) na[sp]++; }
                up = na[sp] ? av[sp] - (float)HR_FOOTREF : 0;   /* (units over where the upright pose has its tyre) */
                if (sp >= 0 && sp <= 21 && p->lean > 0) { static float kl = -999; float x8;   /* the riding poses 0..21: the more a pose leans, the further its tyre floats over its shadow (the shadow lies under the picture's
                                                                     lowest point, the leaning bike's tyre is out to one side: user 2026-12-21 "the more the pose is angled the more the gap occurs") - the bike alone goes lower by
                                                                     lean x K units (lean: p->lean, the lowest row's distance from the tile's middle in sprite pixels; 0.4: poses 8 / 9 come to ~5 / 9.5 as hand-tuned before),
                                                                     the shadow stays where it was (W3Spr.xdrop).  Test switch RR_HRLEAN=<K>, 0 = off */
                    if (kl == -999) { const char *e = getenv("RR_HRLEAN"); kl = e && *e ? (float)atof(e) : 0.4f; }
                    x8 = kl * p->lean; if (x8 > 20) x8 = 20;
                    for (k = 0; k < 4; k++) q2.y[k] += x8 * (float)osc; g_hrXDrop = x8 * (float)osc; }
                { static int init = 0, left[HR_SPR]; static unsigned long lastf[HR_SPR];
                  if (!init) { const char *e = getenv("RR_POSESHOT"); init = 1; while (e && *e) { int v = atoi(e); if (v >= 0 && v < HR_SPR) left[v] = 4; e = strchr(e, ','); if (e) e++; } }   /* (test switch RR_POSESHOT=<sprite>[,<sprite>...] + RR_DUMP_GPU: the frames of the first 4 times the player is drawn in each of those poses, 8 frames apart) */
                  if (sp >= 0 && sp < HR_SPR && left[sp] > 0 && (lastf[sp] == 0 || (unsigned long)g_gpuFrame - lastf[sp] > 8)) { lastf[sp] = (unsigned long)g_gpuFrame; left[sp]--; g_hrReactShot = 1; } }
                if (up > 0.5f) { if (up > 20) up = 20; for (k = 0; k < 4; k++) q2.y[k] += up * (float)osc; }
                { static int lg2 = -1; if (lg2 < 0) lg2 = getenv("RR_HRFOOTLOG") != NULL; if (lg2) LOG("hrfoot spr %d lowered %.1f px (mean %.2f over %d frames)", sp, up > 0.5f ? up * osc : 0, av[sp], na[sp]); } } } }
    if (!(q->objFlags & RRQ_SHADOW) && HrReactOf(q->objId, &role, &rkind, &rside, &rms)) {   /* a blow turned: his bike tilted with it (HrReactTilt), about where its tyre meets the road */
        { static int n = -1; static double last0 = -1; if (n < 0) { const char *e = getenv("RR_REACTSHOT"); n = e ? atoi(e) : 0; }   /* (test switch RR_REACTSHOT=<n> + RR_DUMP_GPU: the frames
                                                                     of the first n reactions saved - rrddraw.c) */
            if (n > 0 && role == 0 && rms < 600) { double t0 = W3Ms() - rms; if (last0 < 0 || fabs(t0 - last0) > 1) { if (last0 >= 0) n--; last0 = t0; } if (n > 0) g_hrReactShot = 1; } }
        float a = HrReactTilt(role, rkind, rside ? rside : (g_cmHaveProg ? g_cmProg.guardSide : 0), rms) * 0.0174533f, cx = 0, by = q2.y[0], cs = cosf(a), sn = sinf(a);
        for (k = 0; k < 4; k++) { cx += q2.x[k] * 0.25f; if (q2.y[k] > by) by = q2.y[k]; }
        if (a != 0) for (k = 0; k < 4; k++) { float dx = q2.x[k] - cx, dy = q2.y[k] - by; q2.x[k] = cx + dx * cs - dy * sn; q2.y[k] = by + dx * sn + dy * cs; }
        { static int lg = -1, n; if (lg < 0) lg = getenv("RR_GUARDLOG") != NULL; if (lg && n++ < 200) LOG("blocktilt frame %lu id %08x role %d kind %d side %d ms %.0f tilt %.1f", (unsigned long)g_gpuFrame, q->objId, role, rkind, rside, rms, a / 0.0174533f); } }
    if (!(q->objFlags & RRQ_SHADOW)) { float a = HrZapTilt(q->objId) * 0.0174533f, cx = 0, by = q2.y[0], cs = cosf(a), sn = sinf(a);   /* stunned by the taser: bike and rider heeled over */
        for (k = 0; k < 4; k++) { cx += q2.x[k] * 0.25f; if (q2.y[k] > by) by = q2.y[k]; }
        if (a != 0) for (k = 0; k < 4; k++) { float dx = q2.x[k] - cx, dy = q2.y[k] - by; q2.x[k] = cx + dx * cs - dy * sn; q2.y[k] = by + dx * sn + dy * cs; } }
    if (!(q->objFlags & RRQ_SHADOW) && p->foot > 0 && HrRiding(q->riderSprite)) { g_hrWhU = p->tyx; g_hrWhV = p->tyy; }
    if (!W3Sprite(&q2, tx)) return 0;
    pi = g_w3ns - 1;
    if (!(q->objFlags & RRQ_SHADOW)) {   /* the weapons, live over his picture (weapons.inc): in his hand on a swing (the picture has the club cut out), on his back - each with the pose's mask */
        if (cut && dspr >= 0 && (lw & 0xff) > 0 && !(lw & 0xff00)) WpSwingLive(pi, dspr, p->w, p->h, lw, p->mkt);   /* (the nunchucks / the stop sign: their own, below) */
        {   int gb = WpGunBackOf(q, armMid != 0 || q->riderSprite == 178 || q->riderSprite == 197 || q->riderSprite == 193);   /* (between two shots, his hand on the bars: on his back) */ const HrPic *bp = p;   /* (a swing, the weapon guard: the back's place and mask are their own) */
            if (gb) { int s = gs >= 0 && p->w == g_hrSpr[ps].w ? ps : dspr; if (p->bka[2] <= 0 && s >= 0 && s < HR_SPR && g_hrBkp[s].w == p->w && g_hrBkp[s].h == p->h) bp = &g_hrBkp[s]; WpBackGun(pi, p->w, p->h, gb, q->riderSprite, HrMirrored(q), bp->bka, bp->mkt); } }
        if (bk) WpBackLive(pi, p->w, p->h, (bk >> 16) & 0xff, armMid != 0 || gs >= 0 || (q->riderSprite >= 140 && q->riderSprite <= 232), p->bka, p->mkt);
        if (WpBackShield(q)) WpBackLive(pi, p->w, p->h, RRA_SHIELD, armMid != 0 || gs >= 0 || (q->riderSprite >= 140 && q->riderSprite <= 232), p->bka, p->mkt);   /* (the shield put away: weapons.inc) */
        if (dspr >= 0 && WpChainPose(dspr)) WpWhipLive(pi, (unsigned)(size_t)q->objId ^ 0x5a17u, dspr); }   /* (the chain's whip, live: weapons.inc) */
    if (guardW && p && !(q->objFlags & RRQ_SHADOW)) {   /* (the weapon in the guard's fist - the weapon guard's: where each picture has the fist, the weapon's angle in it) */
        static const float fist[HR_BLK_N][4] = {   /* fist x, y (sprite pixels, the left-hand picture), the weapon's angle, the body's lean (analysis\rider_hd\block: the pictures' gloves; the angles
                                                      the user's - 120, 80, 40: WpGuardWeapon's, turned with the lean) */
            { 11.25f, 35.85f, 120, 0 }, { 10.95f, 21.70f, 74, 6 }, { 21.28f, 10.03f, 28, 12 }, { 17.30f, 11.33f, 34, 6 }, { 8.25f, 24.0f, 80, 0 } };
        int sh = guardW == RRA_SHIELD;   /* (the stop sign: upright, turned with the body only; over his glove - user, 2026-12-20 "dont show the glove in front of the stop sign") */
        if (blk >= 0) WpGuardWeapon(gr, guardW, p->w, p->h, fist[blk][0], fist[blk][1], sh ? 90 - fist[blk][3] : fist[blk][2], sh);
        else { static float tilt = -999; if (tilt == -999) { const char *e = getenv("RR_GUARDTILT"); tilt = e && *e ? (float)atof(e) : WPG_TILT * 57.29578f; }   /* (test switch RR_GUARDTILT=<degrees>:
                                                                     the old guard's weapon, up from across - 0 level, 90 straight up) */
            WpGuardWeapon(gr, guardW, p->w, p->h, g_wpgFist[0], g_wpgFist[1], sh ? 90 : tilt, sh); } }
    if ((lw & 0xff00) && !(q->objFlags & RRQ_SHADOW)) WpNunOverlay(q->riderSprite, q->w, q->h);   /* (the nunchucks: drawn live over him, weapons.inc) */
    if (q->objKind == RRO_PLAYER && !(q->objFlags & RRQ_SHADOW)) { WpTaserOverlay(armMid ? armMid : q->riderSprite, pi); WpBrassOverlay(q->riderSprite, pi); }   /* (the taser in the arm-out punch frames, and its bolt - weapons.inc) */
    return 1; }
/* test switch RR_GUNMISS=1: every picture of the player with his gun out - which pose, which arm, was the gun drawn; the ones without it saved (RR_DUMP_GPU: gpu9001.bmp ...) */
static void GunMissLog(const RrGpuQuad *q, int hr)
{   static int on = -1, n; if (on < 0) on = getenv("RR_GUNMISS") != NULL;
    if (!on || q->objKind != RRO_PLAYER || (q->objFlags & RRQ_SHADOW) || q->riderSprite < 0 || !g_cmHaveProg || g_cmProg.ranged <= 0) return;
    LOG("gunpic frame %lu hd %d spr %d arm %d gun %d out %d mid %d step %d left %d age %d reload %d at %.0f,%.0f%s", (unsigned long)g_gpuFrame, hr, q->riderSprite, g_gunPs, g_gunDrawn, g_cmProg.taserOut, g_cmProg.taserMid, g_cmProg.aimStep, g_cmProg.taser, g_cmProg.starAge, g_cmProg.reload, q->x[0], q->y[0], g_gunDrawn ? "" : " NOGUN");
    if (!g_gunDrawn && g_cmProg.taserOut && n < 60) g_gpuReq = 9001 + n++; }
