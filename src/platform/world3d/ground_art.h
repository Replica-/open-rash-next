/* ground_art.h - extra ground pictures for painted cells (user, 2026-11-18: "another ground texture please, called REDWOOD ... massive redwood
 * trees spawning up ... really higher and spaced out on the tile ... the texture abit dirt / bark mix ... 2d redwood sprites"; made with Fooocus:
 * analysis\redwood\redwood.py).  <mod>\hd\ground\<NAME>.png (512 x 512, tiling) and, if there, <NAME>_TREE.png (256 x 1024 RGBA, the foot at the
 * bottom middle, alpha < 0.5 cut out): the trees course3d.h C3_GroundTrees stands on every cell painted with it; <NAME>_HEDGE.png (512 x 256 RGBA,
 * tiling across, its foot the bottom row: analysis\redwood\hedge.py): a tall hedge along the inner edge of a "beyond" cell painted with it (C3_GroundHedge).  Painted as RRC_BAND | RRC_GEN | n
 * (n = its place in k_c3Ground; course3d.h C3_PaintTex).  Used by the game (world3d.inc) and the Course Editor; needs SDL3 (SDL_LoadPNG). */
#ifndef C3_GROUND_ART_H
#define C3_GROUND_ART_H
#include "rail_art.h"
#define C3_NGROUND 35
static const char *const k_c3Ground[C3_NGROUND] = { "REDWOOD", "WATER", "HOLE", "BRIDGE", "DUNES", "CLIFF", "SANDW", "SANDG", "SANDR", "SANDPATH", "SLABS", "TILES", "SHRUB", "FOREST", "DHOLE", "SEACLIFF", "SIDEST", "TLIGHTS", "STOPSIGN", "SHRUBG", "CONCRETE", "DUFF", "FENCE", "TRAIL", "BOARDWALK", "GRAVEL", "WOODCHIP", "LOGYARD", "SNOW", "SCREE", "BEACH", "SURF", "PALMS", "LAWN", "SANDGRASS" };   /* (SANDGRASS: sand going over to grass, tufts and patches - user, 2026-12-05 "a texture that naturally goes from sand to grass") */   /* (BEACH, SURF, PALMS, LAWN: the coast and the suburbs - user, 2026-11-28 "beach assets like umbrellas, sand, sand + water with waves, Beach houses"; Peninsula's suburbs) */   /* (SNOW, SCREE: the high Sierra - user, 2026-11-27 "more snow like terrain the further we go up the mountain"; SNOW.png / SCREE.png, Fooocus) */   /* (only ever added to: a painted cell keeps its number - RRC_GEN | place) */
static const unsigned k_c3GroundCol[C3_NGROUND] = { 0, 0, 0, 0, 0xd6c4a0u, 0x6e645au, 0xe1d7c3u, 0xcdaa69u, 0xb96944u, 0xd4b68au, 0, 0, 0x3c5a2eu, 0x2a4428u, 0, 0, 0, 0, 0, 0x26402au, 0, 0, 0, 0, 0, 0, 0, 0, 0xe8eef4u, 0x86837eu, 0xd8c8a0u, 0x9c9682u, 0xc8b884u, 0x4c8a3cu, 0x9a9a62u };   /* (no picture: a mottled ground of this colour, RGB) */   /* (HOLE: course3d.h C3_GHOLE - sunk in the game, C3_HoleRow) */   /* (WATER: course3d.h C3_GWATER - the cells painted with it are water, C3_WaterRow) */
/* collections (user, 2026-11-23: "put a tag on them that makes them a collection so we can identify them later, even give them all a little symbol"): the
   blocks made to be used together - C3_GroundColl(n) for a ground, the Course Editor's BlockColl for its own blocks; each shows its collection's badge (editor ThumbColl) */
enum { C3_COLL_NONE = 0, C3_COLL_JUNCTION = 1, C3_NCOLL };
static const char *const k_c3CollName[C3_NCOLL] = { "", "Junction" };
static int C3_GroundColl(int n) { return n >= 0 && n < C3_NGROUND && (!strcmp(k_c3Ground[n], "SIDEST") || !strcmp(k_c3Ground[n], "TLIGHTS") || !strcmp(k_c3Ground[n], "STOPSIGN")) ? C3_COLL_JUNCTION : C3_COLL_NONE; }
static int C3_GroundSharp(int n) { return C3_GroundColl(n) || (n >= 0 && n < C3_NGROUND && (!strcmp(k_c3Ground[n], "CONCRETE") || !strcmp(k_c3Ground[n], "FENCE") || !strcmp(k_c3Ground[n], "BOARDWALK"))); }   /* (laid / built: its edges never torn into the ground beside - course3d.h C3_IsJunctionTex) */
static int C3_GroundVergeOnly(int n) { return n >= 0 && n < C3_NGROUND && (!strcmp(k_c3Ground[n], "TLIGHTS") || !strcmp(k_c3Ground[n], "STOPSIGN")); }   /* (a post at the kerb: the verge only) */
static int C3_GroundIsPath(int n) { return n >= 0 && n < C3_NGROUND && (!strcmp(k_c3Ground[n], "SANDPATH") || !strcmp(k_c3Ground[n], "SLABS") || !strcmp(k_c3Ground[n], "TILES")
    || !strcmp(k_c3Ground[n], "TRAIL") || !strcmp(k_c3Ground[n], "BOARDWALK") || !strcmp(k_c3Ground[n], "GRAVEL") || !strcmp(k_c3Ground[n], "WOODCHIP")); }   /* (the forest footpaths - user, 2026-11-26 "footpaths that are suitable for ... sierra nevada red wood / forest") */   /* (a footpath's picture: the Course Editor's Footpaths list - SANDPATH the sand footpath, DUNES its ground: user, 2026-11-19 "two version of sand") */
static const char *C3_GroundLabel(int n) { return n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "SIDEST") ? "SIDE STREET" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "TLIGHTS") ? "TRAFFIC LIGHTS" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "STOPSIGN") ? "STOP SIGN" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "SHRUBG") ? "GREEN SHRUB" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "DUFF") ? "REDWOOD DUFF" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "FENCE") ? "RAIL FENCE" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "HOLE") ? "CLIFF HOLE" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "DHOLE") ? "DIRT HOLE" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "SEACLIFF") ? "SEA CLIFF" : n >= 0 && n < C3_NGROUND && !strcmp(k_c3Ground[n], "LOGYARD") ? "LOG YARD" : n >= 0 && n < C3_NGROUND ? k_c3Ground[n] : "?"; }   /* (the Course Editor's name for it - user,
                                                                 2026-11-19 "rename hole as CLIFF HOLE": k_c3Ground keeps HOLE, its picture's file name) */
#define C3_NROAD 4
static const char *const k_c3Road[C3_NROAD] = { "COBBLE", "RAINBOW", "TRAM", "SPDBUMP" };   /* (TRAM: a lane with tram rails - a tram runs on it, world3d.inc W3Trams; SPDBUMP: a speed bump across it - a hump in the game, course3d.h C3_Lanes: user, 2026-11-20) */   /* (RAINBOW: user, 2026-11-19 - an animated road of coloured squares in waves: render3d.h vertex alpha 235) */   /* extra road surfaces (user, 2026-11-18: "for road can you add cobblestone texture"): <hd>\road\<NAME>.png
                                                                 512 x 512, tiling (analysis\redwood\cobble.py) - COBBLE: the shader's cobbles (vertex alpha 240, render3d.h),
                                                                 its rattle (road\course_edit.c rr_CourseEditCobble) */
static unsigned *g_c3RoadPx[C3_NROAD];
static unsigned C3G_Px(int r, int g, int b) { return 0xff000000u | (unsigned)(b < 0 ? 0 : b > 255 ? 255 : b) << 16 | (unsigned)(g < 0 ? 0 : g > 255 ? 255 : g) << 8 | (unsigned)(r < 0 ? 0 : r > 255 ? 255 : r); }
static unsigned *C3G_Road(int S, int kind)   /* (no TRAM.png / SPDBUMP.png: asphalt with two steel rails at 30 / 70 % across, along v / a yellow and black striped band across the middle) */
{   unsigned *p = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!p) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned g = (unsigned)(x * 73 + y * 151) * 2654435761u; int v = 74 + (int)((g >> 26) % 12), c = v, r = v, b = v + 2; double u = (double)x / S, w = (double)y / S;
        if (kind == 0) { double d0 = fabs(u - 0.30), d1 = fabs(u - 0.70), d = d0 < d1 ? d0 : d1;
            if (d < 0.022) r = c = b = 182 + (int)((g >> 27) % 16); else if (d < 0.034) r = c = b = 34; else if (d < 0.08) { r = c = 106; b = 102; } }
        else if (w > 0.42 && w < 0.58) { int st = ((int)((u + w) * 12)) & 1; if (st) { r = 226; c = 186; b = 30; } else { r = c = b = 28; } }
        p[y * S + x] = C3G_Px(r, c, b); }
    return p; }
static unsigned *C3G_Cobble(int S)   /* (no COBBLE.png: rows of grey setts, dark joints) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) {
        int row = y * 8 / S, xs = (x + row * S / 13) % S, col = xs * 10 / S; double fy = (y * 8.0 / S) - row, fx = (xs * 10.0 / S) - col,
            e = fy < fx ? (fy < 1 - fy ? fy : 1 - fy) : (fx < 1 - fx ? fx : 1 - fx), d = e < 0.12 ? e / 0.12 : 1;
        unsigned h = (unsigned)(row * 31 + col) * 2654435761u; int g = (int)((70 + (h >> 24) % 50) * (0.35 + 0.65 * d));
        px[y * S + x] = 0xff000000u | (unsigned)(g - 4) << 16 | (unsigned)g << 8 | (unsigned)(g + 3); }
    return px; }
static unsigned *C3G_Hole(int S)   /* (no HOLE.png: yellow and black hazard stripes - the editor's P3D view; the game draws the hole's floor black: course3d.h C3_Strip) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) px[y * S + x] = (((x + y) / (S / 4)) & 1) ? 0xff10d8f0u : 0xff141414u;
    return px; }
static unsigned *C3G_Bridge(int S)   /* (no BRIDGE.png: a bridge deck - weathered concrete, a joint across every quarter, a darker edge) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned h = ((unsigned)x * 374761393u + (unsigned)y * 668265263u); int g; h = (h ^ (h >> 13)) * 1274126177u;
        g = 150 + (int)((h >> 24) % 24) - 12 - ((y % (S / 4)) < 2 ? 50 : 0) - (x < 3 || x > S - 4 ? 30 : 0);
        px[y * S + x] = 0xff000000u | (unsigned)(g + 2) << 16 | (unsigned)g << 8 | (unsigned)(g - 2); }
    return px; }
static int g_c3GroundSymbols;   /* 1 = the Course Editor: TRAFFIC LIGHTS / STOP SIGN pictures carry their symbol (its flat view); the game: plain concrete under the post */
static unsigned *C3G_Junction(int S, int kind)   /* (the Junction collection, no PNG: 0 SIDEST a side street's asphalt; 1 TLIGHTS / 2 STOPSIGN the kerb's concrete with the
                                                    post's symbol on it - the editor's flat P3D view shows where they stand; the game stands the post there: course3d.h C3_JunctionPost) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned h = ((unsigned)x * 374761393u + (unsigned)y * 668265263u); int g, r, b; double u = (x + 0.5) / S - 0.5, v = (y + 0.5) / S - 0.5;
        h = (h ^ (h >> 13)) * 1274126177u;
        if (kind == 0) { g = 72 + (int)((h >> 26) % 12); r = g; b = g + 3; }   /* asphalt, as the road's own */
        else { g = 150 + (int)((h >> 24) % 20) - 10 - ((x % (S / 2)) < 2 || (y % (S / 2)) < 2 ? 35 : 0); r = g + 2; b = g - 2;   /* concrete slabs */
            if (kind == 1 && fabs(u) < 0.13 && fabs(v) < 0.34) { r = g = b = 30;   /* the traffic light's head: red, amber, green */
                if (u * u + (v + 0.21) * (v + 0.21) < 0.0081) { r = 230; g = 40; b = 30; } else if (u * u + v * v < 0.0081) { r = 240; g = 170; b = 20; } else if (u * u + (v - 0.21) * (v - 0.21) < 0.0081) { r = 40; g = 200; b = 70; } }
            if (kind == 2) { double a = fabs(u) > fabs(v) ? fabs(u) : fabs(v), d = fabs(u) + fabs(v), oc = a > d * 0.7071 ? a : d * 0.7071;   /* an octagon: red, a white rim */
                if (oc < 0.40) { if (oc > 0.34) { r = g = b = 235; } else { r = 200; g = 28; b = 30; } } } }
        px[y * S + x] = C3G_Px(r, g, b); }
    return px; }
static unsigned C3G_H(unsigned x, unsigned y, unsigned z) { unsigned h = x * 374761393u + y * 668265263u + z * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static unsigned *C3G_Concrete(int S)   /* (no CONCRETE.png: poured pavement - pale grey slabs, a sawn joint across every half, a broomed grain across, soft stains; user, 2026-11-24 photo) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned h = C3G_H((unsigned)x, (unsigned)y, 7); int g = 182, slab = (y / (S / 2)) * 3 + (x / (S / 2)), jy = y % (S / 2), jx = x % (S / 2);
        g += (int)(h % 9) - 4;                                                    /* grain */
        g += (int)((C3G_H((unsigned)(x / 2), (unsigned)y, 3) % 5)) - 2;            /* broomed across (x) */
        g += (int)(C3G_H((unsigned)slab, 1, 9) % 12) - 6;                          /* each slab its own shade */
        g -= (int)(10 * (0.5 + 0.5 * sin(x * 0.045 + y * 0.03 + slab)) * (0.5 + 0.5 * sin(y * 0.07)));   /* soft stains */
        if (jy < 2 || jx < 1) g -= 58 - (jy == 1 || jx == 0 ? 20 : 0);              /* the joints: dark, a lighter edge */
        else if (jy < 4 || jx < 3) g += 8;                                         /* (the slab's tooled edge, a little brighter) */
        px[y * S + x] = C3G_Px(g + 2, g + 1, g - 3); }
    return px; }
static double C3G_FrostN(double x, double y)   /* smooth noise, 0 .. 1 */
{   int i = (int)floor(x), j = (int)floor(y), q; double u = x - i, v = y - j, c[4]; for (q = 0; q < 4; q++) { unsigned h = (unsigned)(i + (q & 1)) * 73856093u ^ (unsigned)(j + (q >> 1)) * 19349663u; h ^= h >> 13; h *= 2654435761u; h ^= h >> 16; c[q] = (h & 1023) / 1023.0; }
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); return (c[0] + (c[1] - c[0]) * u) * (1 - v) + (c[2] + (c[3] - c[2]) * u) * v; }
static unsigned *C3G_Frost(const unsigned *src, int w, int h, int trunks)   /* a tree picture (on alpha) with snow on it: thick along the tops of its outline, caught on the
                                                                    upper faces of the branches (a pixel lighter than the ones under it), the rest a little paler - user note 2026-12-15
                                                                    Sierra 3053 "the trees here should start to show snow on the tops of them" */
{   unsigned *px = src && w > 0 && h > 0 ? (unsigned *)malloc((size_t)w * h * 4) : NULL; int x, y, d = h / 90 + 3, oldf = getenv("RR_OLDFROST") != NULL;
    if (!px) return NULL;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { unsigned o = src[y * w + x], hs = (unsigned)(x * 73856093u) ^ (unsigned)(y * 19349663u); int r = o & 255, g = (o >> 8) & 255, b = (o >> 16) & 255, j, top = 0;
        double f, l, lb;
        if ((o >> 24) < 128) { px[y * w + x] = o; continue; }
        for (j = 1; j <= d; j++) if (y - j < 0 || (src[(y - j) * w + x] >> 24) < 128) { top = j; break; }
        if (top && trunks && !oldf) { int q, open = h / 24; if (y > h * 0.55) top = 0; for (q = top; top && q < top + open; q++) if (y - q >= 0 && (src[(y - q) * w + x] >> 24) >= 128) { top = 0; break; } }   /* (the redwoods: only
                                                                     where the sky is open above, in their crowns - every ragged pixel down a trunk's side took it, white scraps all over the wood: user 2026-12-28 "Fix all nine" 5; RR_OLDFROST=1 as before) */
        l = r * 0.3 + g * 0.59 + b * 0.11; lb = 0;
        if (y + d < h && (src[(y + d) * w + x] >> 24) >= 128) { unsigned u = src[(y + d) * w + x]; lb = (u & 255) * 0.3 + ((u >> 8) & 255) * 0.59 + ((u >> 16) & 255) * 0.11; }
        hs ^= hs >> 13; hs *= 2654435761u; hs ^= hs >> 16;
        f = top ? 0.92 - 0.25 * (top - 1) / d : (l > lb + 18 && (hs & 255) < 40 && y < h * 0.7) ? 0.45 + 0.25 * ((hs >> 8) & 255) / 255.0 : 0;   /* (the tops thick; now and then an upper branch;
                                                                    the rest as it was - all over it read as grey noise, 2026-12-15) */
        if (trunks == 3) {   /* (the firs since 2026-12-29: smooth cones of fine needles - snow on all that is open above drew a white stripe down both sides; now in soft clumps along the boughs, more towards the tip.  RR_OLDFIRFROST=1 as before) */
            double n = C3G_FrostN(x / 26.0, y / 15.0) * 0.6 + C3G_FrostN(x / 9.0 + 7, y / 6.0 + 3) * 0.4, k = (n - 0.50 - 0.10 * y / h) * 5; k = k < 0 ? 0 : k > 1 ? 1 : k; { double e = (l - 58) / 62; e = e < 0 ? 0 : e > 1 ? 1 : e; f = k * 0.85 * e; } if (y < h * 0.05 && f < 0.6) f = 0.6; }
        px[y * w + x] = (o & 0xff000000u) | C3G_Px((int)(r + (236 - r) * f), (int)(g + (240 - g) * f), (int)(b + (246 - b) * f)) & 0x00ffffffu; }
    if (trunks == 2 && !oldf) for (x = 0; x < w; x++) {   /* (the wall of redwoods: no holes through it below its crowns' outline - the snow behind it showed as white scraps; dark wood there) */
        int in = 0; for (y = 0; y < h; y++) { unsigned o = src[y * w + x]; if ((o >> 24) >= 128) { if (y > h * 0.12) in++; } else if (in > h / 40 || y > h * 0.5) { unsigned n = (unsigned)(x * 7 + y * 13) % 7; px[y * w + x] = 0xff000000u | (C3G_Px(22 + n, 21 + n, 13 + n / 2) & 0xffffffu); } } }
    return px; }
static unsigned *C3G_FirWall(const unsigned *a, const unsigned *b, int w, int h, int N)   /* N x N on alpha, tiling sideways: a wood of the firs a / b (w x h each) in three rows, the back ones darker, dark
                                                                    between them low down - the backdrop of the Sierra's slope below the road up in the snow (spot check 2026-12-29 at 3146) */
{   unsigned *px = (unsigned *)calloc((size_t)N * N, 4), s = 77731u; int row, i, x, y;
    if (!px) return NULL;
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) if (y > N * 0.42) px[y * N + x] = 0xff000000u | (C3G_Px(9 + (x * 7 + y * 13) % 5, 20 + (x * 5 + y * 11) % 6, 19 + (x * 3 + y * 7) % 5) & 0xffffffu);
    for (row = 0; row < 3; row++) { int n = row == 2 ? 7 : 9; double lv = 0.42 + 0.20 * row;
        for (i = 0; i < n; i++) { const unsigned *sp; double ht, wd, cx, q; int X;
            s = s * 1664525u + 1013904223u; q = (s >> 8) / 16777216.0; ht = N * (row == 0 ? 0.80 + 0.19 * q : row == 1 ? 0.66 + 0.22 * q : 0.50 + 0.26 * q); wd = ht * w / h * 1.15;
            s = s * 1664525u + 1013904223u; cx = (i + 0.2 + 0.6 * ((s >> 8) / 16777216.0)) * N / n; sp = (s >> 5) % 3 == 0 && b ? b : a;
            for (y = (int)(N - ht); y < N; y++) for (X = (int)(cx - wd / 2); X < cx + wd / 2; X++) { int sx = (int)((X - cx + wd / 2) / wd * w), sy = (int)((y - (N - ht)) / ht * h); unsigned o;
                if (sx < 0 || sx >= w || sy < 0 || sy >= h || y < 0) continue; o = sp[sy * w + sx]; if ((o >> 24) < 128) continue;
                px[y * N + ((X % N) + N) % N] = 0xff000000u | (C3G_Px((int)((o & 255) * lv), (int)((o >> 8 & 255) * lv), (int)((o >> 16 & 255) * lv)) & 0xffffffu); } } }
    return px; }
static unsigned *C3G_Bollard(void)   /* 64 x 128 on alpha: a round concrete post with a domed top, lit from the left, grainy, two reflective bands, darker at its foot */
{   unsigned *px = (unsigned *)calloc(64 * 128, sizeof(unsigned)), s = 99991u; int x, y; const double cx = 31.5, R = 19.5, top = 22;
    if (!px) return NULL;
    for (y = 0; y < 128; y++) for (x = 0; x < 64; x++) { double nx = (x - cx) / R, hw, l, nz, gr; int in, r, g, b;
        s = s * 1664525u + 1013904223u; gr = ((s >> 24) % 40 - 20) / 255.0;
        if (y < top) { double dy = (top - y) / (R * 0.9); hw = dy < 1 ? sqrt(1 - dy * dy) : 0; in = fabs(nx) < hw; nz = in ? sqrt(1 - (nx * nx) / (hw * hw + 1e-9)) * hw : 0;
            l = 0.55 + 0.35 * (-nx * 0.55 + nz * 0.6) + 0.18 * (1 - dy); }   /* (the dome) */
        else { in = fabs(nx) < 1 && y < 126; nz = in ? sqrt(1 - nx * nx) : 0; l = 0.50 + 0.42 * (-nx * 0.55 + nz * 0.75); }
        if (!in) continue;
        if (l < 0.18) l = 0.18;
        r = (int)((0.70 + gr) * 255 * l); g = (int)((0.69 + gr) * 255 * l); b = (int)((0.66 + gr) * 255 * l);
        if ((y >= 34 && y < 41) || (y >= 47 && y < 52)) { r = (int)(250 * l + 30); g = (int)(205 * l + 20); b = (int)(40 * l); }   /* (the reflective bands, amber) */
        if (y > 112) { double d = (y - 112) / 14.0; r = (int)(r * (1 - 0.45 * d)); g = (int)(g * (1 - 0.48 * d)); b = (int)(b * (1 - 0.5 * d)); }   /* (dirt at its foot) */
        px[y * 64 + x] = C3G_Px(r, g, b); }
    return px; }
static unsigned *C3G_Duff(int S, int fence)   /* (no DUFF.png: a redwood forest floor - rust-brown needle litter, needles in every direction, dark gaps, a few twigs; fence: the editor's
                                                 symbol on it - a split-rail fence) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y, n;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned h = C3G_H((unsigned)x, (unsigned)y, 11); int v = (int)(h % 30);
        px[y * S + x] = C3G_Px(84 + v, 52 + v / 2, 36 + v / 3); }
    for (n = 0; n < S * S / 10; n++) {   /* needles: short strokes, rust to tan, wrapping */
        unsigned h = C3G_H((unsigned)n, 5, 13); double a = (h % 628) / 100.0, len = 4 + (h >> 10) % 8; int x0 = (int)((h >> 3) % (unsigned)S), y0 = (int)((h >> 17) % (unsigned)S), t, tone = (int)((h >> 23) % 60);
        for (t = 0; t < (int)len; t++) { int xx = ((x0 + (int)(t * cos(a))) % S + S) % S, yy = ((y0 + (int)(t * sin(a))) % S + S) % S;
            px[yy * S + xx] = C3G_Px(128 + tone * 7 / 10, 80 + tone / 3, 52 + tone / 5); } }
    for (n = 0; n < 6; n++) {   /* twigs */
        unsigned h = C3G_H((unsigned)n, 9, 17); double a = (h % 628) / 100.0; int x0 = (int)(h % (unsigned)S), y0 = (int)((h >> 12) % (unsigned)S), t;
        for (t = 0; t < S / 6; t++) { int xx = ((x0 + (int)(t * cos(a))) % S + S) % S, yy = ((y0 + (int)(t * sin(a))) % S + S) % S; px[yy * S + xx] = C3G_Px(70, 46, 30); } }
    if (fence) for (y = 0; y < S; y++) for (x = 0; x < S; x++) { int r1 = abs(y - S / 3) < 2, r2 = abs(y - 2 * S / 3) < 2, p = (x % (S / 2)) < 4 && y > S / 5 && y < 4 * S / 5;
        if (r1 || r2 || p) px[y * S + x] = C3G_Px(120, 108, 92); }
    return px; }
/* the forest footpaths (user, 2026-11-26: "footpaths that are suitable for that" - a Sierra Nevada redwood forest; no PNG: drawn here, x across the path, y along it):
   0 TRAIL a packed-earth trail - worn paler down the middle, needle litter thick at its sides, pebbles, a root across now and then; 1 BOARDWALK weathered redwood planks
   laid across, dark gaps, two nail heads at each end of a plank; 2 GRAVEL decomposed granite - tan and grey grit, a few bigger stones; 3 WOODCHIP bark chips, rust to tan */
static unsigned *C3G_Path(int S, int kind)
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y, n;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned h = C3G_H((unsigned)x, (unsigned)y, 31u + (unsigned)kind); int v = (int)(h % 21) - 10, r, g, b;
        if (kind == 0) { double m = fabs(x - S * 0.5) / (S * 0.5), wear = 1 - m * m; int lo = (int)(C3G_H((unsigned)(x / 6), (unsigned)(y / 6), 5) % 14);
            r = 112 + (int)(34 * wear) + v + lo; g = 86 + (int)(26 * wear) + v + lo; b = 60 + (int)(16 * wear) + v / 2 + lo / 2; }
        else if (kind == 1) { int pl = y / (S / 8), py = y % (S / 8), tone = (int)(C3G_H((unsigned)pl, 3, 41) % 34) - 17, grain = (int)(C3G_H((unsigned)(x / 9 + pl * 7), (unsigned)y, 43) % 13) - 6;
            r = 138 + tone + grain + v / 3; g = 104 + tone * 3 / 4 + grain + v / 3; b = 82 + tone / 2 + grain / 2 + v / 4;
            if (py < 2) { r = r * 30 / 100; g = g * 30 / 100; b = b * 30 / 100; }                            /* the gap between two planks */
            else if (py == 2 || py == S / 8 - 1) { r = r * 80 / 100; g = g * 80 / 100; b = b * 80 / 100; }   /* (its rounded edges) */
            if ((abs(x - S / 12) <= 1 || abs(x - S + S / 12) <= 1) && (py == S / 32 + 3 || py == S / 8 - S / 32 - 2)) { r = 62; g = 60; b = 58; } }   /* (nail heads) */
        else if (kind == 2) { int gr = (int)(C3G_H((unsigned)(x / 2), (unsigned)(y / 2), 47) % 60), grey = (h >> 9) % 3 == 0;
            r = grey ? 118 + gr / 2 : 146 + gr / 2; g = grey ? 118 + gr / 2 : 144 + gr / 2; b = grey ? 120 + gr / 2 : 140 + gr / 2; r += v; g += v; b += v; }   /* (grey granite grit, not sand: user, 2026-11-26) */
        else { r = 70 + v; g = 42 + v / 2; b = 28 + v / 3; }
        px[y * S + x] = C3G_Px(r, g, b); }
    if (kind == 0) {   /* needles along the trail's sides, pebbles, roots across */
        for (n = 0; n < S * S / 14; n++) { unsigned h = C3G_H((unsigned)n, 7, 53); double a = (h % 628) / 100.0; int side = (h >> 9) & 1, x0 = side ? S - 1 - (int)(((h >> 10) % (unsigned)(S / 4)) * ((h >> 20) % 100) / 100) : (int)(((h >> 10) % (unsigned)(S / 4)) * ((h >> 20) % 100) / 100), y0 = (int)((h >> 15) % (unsigned)S), t, tone = (int)((h >> 23) % 50);
            for (t = 0; t < 6; t++) { int xx = x0 + (int)(t * cos(a)), yy = ((y0 + (int)(t * sin(a))) % S + S) % S; if (xx >= 0 && xx < S) px[yy * S + xx] = C3G_Px(122 + tone, 74 + tone / 3, 48 + tone / 5); } }
        for (n = 0; n < 50; n++) { unsigned h = C3G_H((unsigned)n, 11, 57); int cx = (int)(h % (unsigned)S), cy = (int)((h >> 8) % (unsigned)S), r = 1 + (int)((h >> 16) % 3), g = 120 + (int)((h >> 20) % 60), dx, dy;
            for (dy = -r; dy <= r; dy++) for (dx = -r; dx <= r; dx++) if (dx * dx + dy * dy <= r * r) { int xx = (cx + dx + S) % S, yy = (cy + dy + S) % S, l = g + (dy < 0 ? 18 : -10); px[yy * S + xx] = C3G_Px(l, l - 4, l - 12); } }
        {   unsigned h = C3G_H(1, 13, 59); int y0 = (int)(h % (unsigned)S), t;   /* a root: a faint winding band from one side, gone by the middle */
            for (t = 0; t < S * 2 / 5; t++) { int yy = ((y0 + (int)(4 * sin(t * 0.11) + 2 * sin(t * 0.37))) % S + S) % S, d; unsigned o = px[yy * S + t];
                for (d = 0; d <= (t < S / 5); d++) { int y2 = (yy + d) % S, j; unsigned q = 0xff000000u; o = px[y2 * S + t];
                    for (j = 0; j < 3; j++) q |= (unsigned)(((o >> (8 * j)) & 255) * 78 / 100) << (8 * j);
                    px[y2 * S + t] = q; } } } }
    if (kind == 2) for (n = 0; n < 70; n++) { unsigned h = C3G_H((unsigned)n, 17, 61); int cx = (int)(h % (unsigned)S), cy = (int)((h >> 8) % (unsigned)S), r = 1 + (int)((h >> 16) % 2), g = 110 + (int)((h >> 20) % 90), dx, dy;
        for (dy = -r; dy <= r; dy++) for (dx = -r; dx <= r; dx++) if (dx * dx + dy * dy <= r * r) { int l = g + (dy < 0 ? 22 : -16); px[((cy + dy + S) % S) * S + (cx + dx + S) % S] = C3G_Px(l, l - 3, l - 8); } }
    if (kind == 3) for (n = 0; n < S * S / 9; n++) {   /* chips: little slivers lying every way, each its own tone */
        unsigned h = C3G_H((unsigned)n, 19, 67); double a = (h % 314) / 100.0; int x0 = (int)((h >> 3) % (unsigned)S), y0 = (int)((h >> 13) % (unsigned)S), len = 3 + (int)((h >> 22) % 6), t, w, tone = (int)((h >> 25) % 70);
        for (t = 0; t < len; t++) for (w = 0; w < 2; w++) { int xx = ((x0 + (int)(t * cos(a)) + w) % S + S) % S, yy = ((y0 + (int)(t * sin(a))) % S + S) % S;
            px[yy * S + xx] = C3G_Px(116 + tone, 66 + tone * 2 / 3 - (w ? 12 : 0), 40 + tone / 3 - (w ? 10 : 0)); } }
    return px; }
static double C3G_Noise(int x, int y, int S, unsigned seed)   /* (soft value noise 0..1, wrapping on S: two octaves) */
{   double v = 0; int o; for (o = 0; o < 2; o++) { int P = o ? 16 : 6, cs = S / P, xi = x / cs, yi = y / cs; double fx = (double)(x % cs) / cs, fy = (double)(y % cs) / cs, a[4]; int j;
        for (j = 0; j < 4; j++) a[j] = (C3G_H((unsigned)((xi + (j & 1)) % P), (unsigned)((yi + (j >> 1)) % P), seed + (unsigned)o) % 1000) / 1000.0;
        fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy); v += (o ? 0.35 : 0.65) * ((a[0] + (a[1] - a[0]) * fx) * (1 - fy) + (a[2] + (a[3] - a[2]) * fx) * fy); }
    return v; }
/* GRAVEL (user note 2026-11-27: "the gravel should be abit more bump mapped and less pixelated please. it should fit in more with the road"): S x S (256 - a texel a unit, course3d.h
   maps it 256 units a tile) - a soft grey grit of road dust (two octaves of noise, a fine grain), on it stones of 1 .. 4 texels each its own grey (now and then warm or dark),
   shaded as domes lit from the upper left with a shadow at the lower right; its mean near the asphalt's.  Its light / dark is the height the world shader bumps it with
   (vertex alpha 239: render3d.h, the dirt) */
static unsigned *C3G_Gravel(int S)
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y, n, N = S * S / 24;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { double m = C3G_Noise(x, y, S, 401u), f = C3G_Noise(x * 4 % S, y * 4 % S, S, 409u); int v = (int)(C3G_H((unsigned)x, (unsigned)y, 413u) % 13) - 6, l = 82 + (int)(18 * m + 8 * f) + v;
        px[y * S + x] = C3G_Px(l + 2, l + 1, l - 1); }
    for (n = 0; n < N; n++) { unsigned h = C3G_H((unsigned)n, 23u, 419u), h2 = C3G_H((unsigned)n, 29u, 421u); double cx = (h % (unsigned)(S * 16)) / 16.0, cy = ((h >> 12) % (unsigned)(S * 16)) / 16.0;
        double rx = 1.0 + (h2 % 100) / 100.0 * ((h2 >> 7) % 5 == 0 ? 3.0 : 1.6), ry = rx * (0.65 + ((h2 >> 10) % 35) / 100.0), a = ((h2 >> 16) % 314) / 100.0, ca = cos(a), sa = sin(a);
        int tone = (int)((h2 >> 20) % 100), r0, g0, b0, dx, dy, R = (int)(rx + 2);
        if (tone < 8) { r0 = 70; g0 = 68; b0 = 66; } else if (tone < 18) { r0 = 128; g0 = 116; b0 = 102; } else if (tone < 24) { r0 = 118; g0 = 98; b0 = 84; } else { int g = 92 + (int)((h >> 24) % 40); r0 = g; g0 = g; b0 = g + 3; }
        for (dy = -R; dy <= R + 1; dy++) for (dx = -R; dx <= R + 1; dx++) { double ox = (int)cx + dx + 0.5 - cx, oy = (int)cy + dy + 0.5 - cy, u = (ox * ca + oy * sa) / rx, w = (-ox * sa + oy * ca) / ry, d = u * u + w * w;
            int xx = (((int)cx + dx) % S + S) % S, yy = (((int)cy + dy) % S + S) % S; unsigned o = px[yy * S + xx];
            if (d < 1) { double nz = sqrt(1 - d), nx = u * ca - w * sa, ny = u * sa + w * ca, lt = (-0.55 * nx - 0.60 * ny + 0.58 * nz) / 1.0; double k = 0.72 + 0.40 * (lt < 0 ? 0 : lt), e = d > 0.75 ? (d - 0.75) * 4 : 0;
                int r = (int)(r0 * k), g = (int)(g0 * k), b = (int)(b0 * k); r = (int)(r + ((int)(o & 255) - r) * e * 0.5); g = (int)(g + ((int)(o >> 8 & 255) - g) * e * 0.5); b = (int)(b + ((int)(o >> 16 & 255) - b) * e * 0.5);
                px[yy * S + xx] = C3G_Px(r, g, b); }
            else { double sx = ox - 1.1, sy = oy - 1.1, su = (sx * ca + sy * sa) / rx, sw = (-sx * sa + sy * ca) / ry;   /* (its shadow, down right) */
                if (su * su + sw * sw < 1) px[yy * S + xx] = C3G_Px((int)(o & 255) * 80 / 100, (int)(o >> 8 & 255) * 80 / 100, (int)(o >> 16 & 255) * 80 / 100); } } }
    return px; }
static unsigned *C3G_LogYard(int S)   /* (no LOGYARD.png: a logging camp's yard - churned dark earth, two tyre ruts along it, sawdust in pale drifts, bark chips; y along the road) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y, n;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned h = C3G_H((unsigned)x, (unsigned)y, 131); int v = (int)(h % 24) - 12, lo = (int)(C3G_H((unsigned)(x / 8), (unsigned)(y / 8), 137) % 26) - 13;
        double rut = 0.5 + 0.5 * cos((x - S * 0.3) * 6.2831853 / (S * 0.12)), rut2 = 0.5 + 0.5 * cos((x - S * 0.7) * 6.2831853 / (S * 0.12)), dust = C3G_Noise(x, y, S, 141);
        int r = 86 + v + lo, g = 66 + v + lo, b = 48 + v / 2 + lo / 2;
        if ((abs(x - (int)(S * 0.3)) < S / 16 && rut > 0.6) || (abs(x - (int)(S * 0.7)) < S / 16 && rut2 > 0.6)) { r -= 26; g -= 22; b -= 16; if ((y / 6 + x / 3) % 4 == 0) { r -= 10; g -= 8; b -= 6; } }   /* (the ruts, tread marks) */
        if (dust > 0.66) { double k = (dust - 0.66) / 0.34; r += (int)(110 * k); g += (int)(90 * k); b += (int)(60 * k); }   /* (sawdust) */
        px[y * S + x] = C3G_Px(r, g, b); }
    for (n = 0; n < S * S / 40; n++) { unsigned h = C3G_H((unsigned)n, 23, 139); int x0 = (int)(h % (unsigned)S), y0 = (int)((h >> 9) % (unsigned)S), l = 2 + (int)((h >> 18) % 5), t, tone = (int)((h >> 24) % 40);
        for (t = 0; t < l; t++) { int xx = (x0 + t) % S, yy = (y0 + t / 2) % S; px[yy * S + xx] = C3G_Px(110 + tone, 56 + tone / 2, 34); } }   /* (bark chips) */
    return px; }
static unsigned *C3G_Flat(int S, unsigned rgb)   /* (a ground of colour rgb with a soft mottle and grain) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned h = ((unsigned)x * 374761393u + (unsigned)y * 668265263u); double m; int r, g, b; h = (h ^ (h >> 13)) * 1274126177u;
        m = 0.9 + 0.08 * sin(x * 6.2831853 / S * 2 + 1.1) * sin(y * 6.2831853 / S * 3) + ((int)((h >> 24) % 20) - 10) / 255.0;
        r = (int)(((rgb >> 16) & 255) * m); g = (int)(((rgb >> 8) & 255) * m); b = (int)((rgb & 255) * m);
        px[y * S + x] = 0xff000000u | (unsigned)(b < 255 ? b : 255) << 16 | (unsigned)(g < 255 ? g : 255) << 8 | (unsigned)(r < 255 ? r : 255); }
    return px; }
static unsigned *C3G_Rainbow(int S)   /* (RAINBOW's picture - the editor's thumbnail, P3D: squares in rainbow bands, dark gaps; the game animates it) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { int cx = x * 4 / S, cy = y * 4 / S, fx = x % (S / 4), fy = y % (S / 4), e = fx < 2 || fy < 2 || fx > S / 4 - 3 || fy > S / 4 - 3;
        double hh = fmod(cy * 0.25 + cx * 0.06, 1.0) * 6; int sx = (int)hh; double f = hh - sx, r, g, b;
        switch (sx) { case 0: r = 1; g = f; b = 0; break; case 1: r = 1 - f; g = 1; b = 0; break; case 2: r = 0; g = 1; b = f; break; case 3: r = 0; g = 1 - f; b = 1; break; case 4: r = f; g = 0; b = 1; break; default: r = 1; g = 0; b = 1 - f; }
        if (e) r = g = b = 0.08;
        px[y * S + x] = 0xff000000u | (unsigned)(b * 255) << 16 | (unsigned)(g * 255) << 8 | (unsigned)(r * 255); }
    return px; }
static unsigned *C3G_Water(int S)   /* (no WATER.png: a picture of water for its block - teal ripples, darker in the troughs) */
{   unsigned *px = (unsigned *)malloc((size_t)S * S * 4); int x, y;
    if (!px) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) {
        double a = 6.2831853 / S, w = 0.5 + 0.25 * sin(a * (2 * x + 3 * y)) + 0.15 * sin(a * (5 * x - 2 * y) + 1.3) + 0.1 * sin(a * (-3 * x + 7 * y) + 0.4);
        int r = (int)(14 + 40 * w), g = (int)(70 + 70 * w), b = (int)(92 + 70 * w);
        px[y * S + x] = 0xff000000u | (unsigned)b << 16 | (unsigned)g << 8 | (unsigned)r; }
    return px; }
/* (SLABS / TILES: the City's two footpaths, which the game draws itself - render3d.h, vertex alpha 246 concrete slabs / 242 glossy tiles; user, 2026-11-20 "theres
   actually two types of side walk that isnt here".  These pictures are what the Course Editor shows: light concrete slabs with joints / small tiles in three stones) */
static unsigned *C3G_Paving(int S, int tiles)
{   unsigned *p = (unsigned *)malloc((size_t)S * S * 4); int x, y, n = tiles ? 8 : 4;
    if (!p) return NULL;
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { int cx = x * n / S, cy = y * n / S, jx = (x * n) % S, jy = (y * n) % S, j = jx < S / 32 + 1 || jy < S / 32 + 1;
        unsigned h = (unsigned)(cx * 73 + cy * 151) * 2654435761u, g = (unsigned)(x * 31 + y * 17) * 2246822519u; int r, gg, b, sh = (int)((h >> 24) % 14) - 7, gr = (int)((g >> 27) % 7) - 3;
        if (tiles) { int st = (int)((h >> 20) % 3); r = st == 0 ? 104 : st == 1 ? 156 : 200; gg = st == 0 ? 104 : st == 1 ? 96 : 190; b = st == 0 ? 112 : st == 1 ? 70 : 170; }
        else { r = 162; gg = 160; b = 152; }
        r += sh + gr; gg += sh + gr; b += sh + gr; if (j) { r = r * 6 / 10; gg = gg * 6 / 10; b = b * 6 / 10; }
        p[y * S + x] = 0xff000000u | (unsigned)(b < 0 ? 0 : b > 255 ? 255 : b) << 16 | (unsigned)(gg < 0 ? 0 : gg > 255 ? 255 : gg) << 8 | (unsigned)(r < 0 ? 0 : r > 255 ? 255 : r); }
    return p; }
static unsigned *g_c3GroundPx[C3_NGROUND * 5];   /* (kinds: 0 the ground, 1 _TREE, 2 _HEDGE, 3 _TREE2, 4 _TREE3) */
/* the forest buildings' materials (user, 2026-11-26: "more types of houses/buildings ... suitable for sierra nevada red wood / forest type scenario. maybe cabins?" - course3d.h
   C3_Cabin builds them): drawn here, no PNG.  C3C_LOGS round logs with pale chinking, 4 a repeat; C3C_BOARD board and batten (grey-brown: tinted per building);
   C3C_SHINGLE cedar shakes in rows; C3C_METAL a standing-seam roof (pale: tinted); C3C_STONE river stones in mortar; C3C_WINDOW a four-pane window in a cream frame, its
   glass texel alpha 0xBF (render3d.h: lit at night on a wall of vertex alpha 254); C3C_DOOR a plank door, a Z brace, an iron latch.  Then a thumbnail of each kind of
   building (the Course Editor's Buildings list) */
static const char *const k_c3CabName[C3_NCABCODE] = { "LOG CABIN", "A-FRAME", "LODGE", "RANGER STATION", "WOODSHED", "CABINS", "LOG PILE", "SAWMILL", "LOGGING CAMP", "BEACH HOUSE", "SURF SHACK", "BEACH HOUSES", "HOUSE", "TWO STOREY", "SUBURB" };
static const int k_c3CabTexW[C3C_NTEX] = { 128, 128, 128, 64, 128, 64, 64, 128, 128, 128, 128, 128, 64, 64, 64, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128 , 256, 128, 512, 512, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 512, 512, 512, 1024, 512, 512, 256, 512, 512 }, k_c3CabTexH[C3C_NTEX] = { 128, 128, 128, 64, 128, 64, 128, 128, 128, 128, 128, 128, 64, 128, 64, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128 , 96, 192, 512, 512, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 512, 512, 512, 512, 512, 128, 512, 256, 256 };
static unsigned *g_c3CabPx[C3C_NTEX + C3_NCABCODE + 2];   /* (+ 1: the GUARD RAIL block's thumbnail - the Course Editor's Curbs list) */
static unsigned C3G_Pa(int r, int g, int b, int a) { return (C3G_Px(r, g, b) & 0xffffffu) | (unsigned)a << 24; }
/* a road sign's face (user note 2026-11-27: "When a road fork is coming up we need to warn with signs that there si a road split coming up. In fact we need to put road
   signs for all large turns and the type of turn"; "massive dips of hills up and down with signs that mention it"): a yellow diamond, its black border, the symbol in black -
   alpha 0 outside the diamond (cut out).  C3_SG_* (course3d.h) */
static void C3G_SgLineC(unsigned *px, double x0, double y0, double x1, double y1, double w, unsigned col);
static void C3G_SgLine(unsigned *px, double x0, double y0, double x1, double y1, double w) { C3G_SgLineC(px, x0, y0, x1, y1, w, C3G_Pa(16, 16, 16, 255)); }   /* a thick black line on the 128 square */
static void C3G_SgLineC(unsigned *px, double x0, double y0, double x1, double y1, double w, unsigned col)   /* (in col) */
{   int x, y; double dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    for (y = (int)(fmin(y0, y1) - w); y <= (int)(fmax(y0, y1) + w); y++) for (x = (int)(fmin(x0, x1) - w); x <= (int)(fmax(x0, x1) + w); x++) { double t, ex, ey;
        if (x < 0 || x >= 128 || y < 0 || y >= 128) continue;
        t = l2 > 0 ? ((x + 0.5 - x0) * dx + (y + 0.5 - y0) * dy) / l2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
        ex = x + 0.5 - (x0 + dx * t); ey = y + 0.5 - (y0 + dy * t); if (ex * ex + ey * ey <= w * w * 0.25) px[y * 128 + x] = col; } }
static void C3G_SgArrowLW(unsigned *px, double x, double y, double dx, double dy, double L, double W)   /* an arrowhead L long, 2 W wide at its base, its tip at x, y pointing along dx, dy */
{   double l = sqrt(dx * dx + dy * dy), ux = dx / l, uy = dy / l, bx = x - ux * L, by = y - uy * L; int X, Y;
    for (Y = 0; Y < 128; Y++) for (X = 0; X < 128; X++) { double px_ = X + 0.5 - bx, py_ = Y + 0.5 - by, a = px_ * ux + py_ * uy, b = -px_ * uy + py_ * ux;
        if (a >= 0 && a <= L && fabs(b) <= W * (1 - a / L)) px[Y * 128 + X] = C3G_Pa(16, 16, 16, 255); } }
static void C3G_SgArrow(unsigned *px, double x, double y, double dx, double dy) { C3G_SgArrowLW(px, x, y, dx, dy, 20, 14); }
static void C3G_SgHead(unsigned *px, double x, double y, double dx, double dy)   /* an arrowhead whose base sits on a line's end x, y (the line stops there: no stub past the head) */
{   double l = sqrt(dx * dx + dy * dy); C3G_SgArrow(px, x + dx / l * 20, y + dy / l * 20, dx, dy); }
static void C3G_SgCurve(unsigned *px, const double *P, int n, int arrow)   /* a Bezier (n = 3 quadratic, 4 cubic) of thick line, an arrowhead on its end along its end tangent */
{   int i; double lx = P[0], ly = P[1], x, y;
    for (i = 1; i <= 60; i++) { double t = i / 60.0, u = 1 - t;
        if (n == 3) { x = u * u * P[0] + 2 * u * t * P[2] + t * t * P[4]; y = u * u * P[1] + 2 * u * t * P[3] + t * t * P[5]; }
        else { x = u * u * u * P[0] + 3 * u * u * t * P[2] + 3 * u * t * t * P[4] + t * t * t * P[6]; y = u * u * u * P[1] + 3 * u * u * t * P[3] + 3 * u * t * t * P[5] + t * t * t * P[7]; }
        C3G_SgLine(px, lx, ly, x, y, 11); lx = x; ly = y; }
    if (arrow) C3G_SgHead(px, lx, ly, P[2 * n - 2] - P[2 * n - 4], P[2 * n - 1] - P[2 * n - 3]); }
static void C3G_SignFace(unsigned *px, int kind)
{   int x, y, m = kind == C3_SG_CURVEL || kind == C3_SG_SHARPL || kind == C3_SG_SLR;   /* (m: the right-hand symbol mirrored) */
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) { int d = abs(x - 64) + abs(y - 64); unsigned h = C3G_H((unsigned)x, (unsigned)y, 163) % 9;
        px[y * 128 + x] = d > 62 ? 0 : d > 57 ? C3G_Pa(236 + (int)h, 190 + (int)h, 20, 255) : d > 52 ? C3G_Pa(16, 16, 16, 255) : C3G_Pa(244 + (int)h / 2, 196 + (int)h, 24, 255); }
    if (kind == C3_SG_CHEVL || kind == C3_SG_CHEVR) {   /* a chevron board: yellow, a black rim, two black arrows pointing the turn's way (CHEVR right; CHEVL mirrored below) */
        int j; for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) { unsigned h = C3G_H((unsigned)x, (unsigned)y, 167) % 9; int e = x < 6 || x > 121 || y < 6 || y > 121;
            px[y * 128 + x] = e ? C3G_Pa(16, 16, 16, 255) : C3G_Pa(244 + (int)h / 2, 196 + (int)h, 24, 255); }
        for (j = 0; j < 2; j++) { double x0 = 30 + j * 40; C3G_SgLine(px, x0, 22, x0 + 30, 64, 16); C3G_SgLine(px, x0 + 30, 64, x0, 106, 16); }
        if (kind == C3_SG_CHEVL) for (y = 0; y < 128; y++) for (x = 0; x < 64; x++) { unsigned q = px[y * 128 + x]; px[y * 128 + x] = px[y * 128 + 127 - x]; px[y * 128 + 127 - x] = q; }
        return; }
    if (kind == C3_SG_SLOW) {   /* SLOW DOWN: a red board, a white rim, the words in white (stroked letters on a 4 x 6 grid) */
        static const signed char L[6][14] = { { 4,1, 3,0, 1,0, 0,1, 0,2, 1,3, 3,3 }, { 0,0, 0,6, 4,6, -1 }, { 1,0, 3,0, 4,1, 4,5, 3,6, 1,6, 0,5 }, { 0,0, 1,6, 2,3, 3,6, 4,0, -1 },
                                              { 0,0, 0,6, 2,6, 4,4, 4,2, 2,0, 0,0 }, { 0,6, 0,0, 4,6, 4,0, -1 } };   /* S (top half; its bottom below), L, O (closed below), W, D, N */
        static const char *const wd[2] = { "SLOW", "DOWN" }; int w2, ch, q;
        for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) { unsigned h = C3G_H((unsigned)x, (unsigned)y, 169) % 9; int e = x < 9 || x > 118 || y < 9 || y > 118, e2 = x < 4 || x > 123 || y < 4 || y > 123;
            px[y * 128 + x] = e2 ? C3G_Pa(150, 16, 16, 255) : e ? C3G_Pa(244, 244, 244, 255) : C3G_Pa(196 + (int)h, 24, 24, 255); }
        for (w2 = 0; w2 < 2; w2++) for (ch = 0; ch < 4; ch++) { int c2 = wd[w2][ch], li = c2 == 'S' ? 0 : c2 == 'L' ? 1 : c2 == 'O' ? 2 : c2 == 'W' ? 3 : c2 == 'D' ? 4 : 5; double ox = 16 + ch * 25.5, oy = w2 ? 70 : 22, sx = 5, sy = 5.6;
            unsigned wc = C3G_Pa(248, 248, 248, 255);
            for (q = 0; q + 3 < 14 && L[li][q + 2] >= 0; q += 2) C3G_SgLineC(px, ox + L[li][q] * sx, oy + L[li][q + 1] * sy, ox + L[li][q + 2] * sx, oy + L[li][q + 3] * sy, 6.5, wc);
            if (li == 0) { C3G_SgLineC(px, ox + 3 * sx, oy + 3 * sy, ox + 4 * sx, oy + 4 * sy, 6.5, wc); C3G_SgLineC(px, ox + 4 * sx, oy + 4 * sy, ox + 4 * sx, oy + 5 * sy, 6.5, wc);
                C3G_SgLineC(px, ox + 4 * sx, oy + 5 * sy, ox + 3 * sx, oy + 6 * sy, 6.5, wc); C3G_SgLineC(px, ox + 3 * sx, oy + 6 * sy, ox + 1 * sx, oy + 6 * sy, 6.5, wc); C3G_SgLineC(px, ox + 1 * sx, oy + 6 * sy, ox, oy + 5 * sy, 6.5, wc); }
            if (li == 2) { C3G_SgLineC(px, ox, oy + 5 * sy, ox, oy + 1 * sy, 6.5, wc); C3G_SgLineC(px, ox, oy + 1 * sy, ox + 1 * sx, oy, 6.5, wc); } }
        return; }
    /* (the symbols redrawn, user 2026-12-01 "This sign makes no sense": the S-bend was a cramped squiggle with its head pointing sideways and the line running on
       past it, the curves' lines poked out beyond their heads.  Now as real warning signs: each line ends at its head's base, the head along the line's end) */
    if (kind == C3_SG_CURVER || kind == C3_SG_CURVEL) { double P[6] = { 53, 100, 53, 62, 68, 48 }; C3G_SgCurve(px, P, 3, 1); }   /* (up, bending right) */
    else if (kind == C3_SG_SHARPR || kind == C3_SG_SHARPL) { C3G_SgLine(px, 54, 100, 54, 50, 11); C3G_SgLine(px, 54, 50, 70, 50, 11); C3G_SgHead(px, 70, 50, 1, 0); }   /* (up, a right angle right) */
    else if (kind == C3_SG_SRL || kind == C3_SG_SLR) { double A[8] = { 56, 102, 56, 88, 72, 86, 72, 70 }, B[8] = { 72, 70, 72, 56, 56, 54, 56, 42 };   /* (a reverse curve: right, then left, on up) */
        C3G_SgCurve(px, A, 4, 0); C3G_SgCurve(px, B, 4, 1); }
    else if (kind == C3_SG_FORK) { C3G_SgLine(px, 64, 100, 64, 74, 12); C3G_SgLine(px, 64, 76, 50, 62, 11); C3G_SgLine(px, 64, 76, 78, 62, 11);   /* (a Y: two heads clear of each other) */
        C3G_SgArrowLW(px, 37.3, 49.3, -1, -1, 18, 12); C3G_SgArrowLW(px, 90.7, 49.3, 1, -1, 18, 12); }
    else if (kind == C3_SG_HILL) { for (y = 40; y < 94; y++) for (x = 30; x < 98; x++) if (y >= 94 - (x - 30) * 54 / 68 && abs(x - 64) + abs(y - 64) < 50) px[y * 128 + x] = C3G_Pa(16, 16, 16, 255); }   /* (a steep grade: a wedge) */
    else if (kind == C3_SG_DIP) { C3G_SgLine(px, 26, 60, 48, 60, 10); C3G_SgLine(px, 48, 60, 64, 86, 10); C3G_SgLine(px, 64, 86, 80, 60, 10); C3G_SgLine(px, 80, 60, 102, 60, 10); }
    else { C3G_SgLine(px, 32, 80, 48, 80, 10); C3G_SgLine(px, 48, 80, 64, 52, 10); C3G_SgLine(px, 64, 52, 80, 80, 10); C3G_SgLine(px, 80, 80, 96, 80, 10); }   /* (a crest - inside the rim) */
    if (m) for (y = 0; y < 128; y++) for (x = 0; x < 64; x++) { unsigned q = px[y * 128 + x]; px[y * 128 + x] = px[y * 128 + 127 - x]; px[y * 128 + 127 - x] = q; } }
static double C3G_VN(double x, double y, int P, unsigned sd)   /* value noise wrapping every P cells */
{   int xi = (int)floor(x), yi = (int)floor(y), k; double fx = x - xi, fy = y - yi, v[4];
    for (k = 0; k < 4; k++) v[k] = (C3G_H((unsigned)(((xi + (k & 1)) % P + P) % P), (unsigned)(((yi + (k >> 1)) % P + P) % P), sd) & 65535u) / 65535.0;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return (v[0] + (v[1] - v[0]) * fx) * (1 - fy) + (v[2] + (v[3] - v[2]) * fx) * fy; }
static void C3G_Cloud(unsigned *px)   /* a bank of cloud seen from above (C3C_CLOUD, 128 square, wrapping): billows where fractal noise is high, cut out between (ragged edges); lit on top */
{   int x, y; for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) { double n = C3G_VN(x / 32.0, y / 32.0, 4, 601) * 0.5 + C3G_VN(x / 16.0, y / 16.0, 8, 602) * 0.27 + C3G_VN(x / 8.0, y / 8.0, 16, 603) * 0.15 + C3G_VN(x / 4.0, y / 4.0, 32, 604) * 0.08;
        double th = 0.47 + 0.06 * ((C3G_H((unsigned)x, (unsigned)y, 605) % 100) / 100.0); int v = (int)(196 + 70 * (n - 0.45) * 2.2);
        if (v > 255) v = 255; if (v < 150) v = 150;
        if (!getenv("RR_OLDCLOUD")) {   /* (softer, see-through: user note 2026-12-15 Sierra 4203 "can you make the fog texture abit less harsh. maybe abit alpha?" - no ragged threshold, the
                                           edges fade in, at most ~70 % opaque, a narrower grey range; blended (RxTex.alpha: ground_art.h C3_CabinArt); RR_OLDCLOUD=1 as before) */
            double e = (n - 0.42) / 0.16; int A; if (e < 0) e = 0; if (e > 1) e = 1; e = e * e * (3 - 2 * e);
            A = e > 0 ? 128 + (int)(52 * e) : 0; v = (int)(222 + 30 * (n - 0.45) * 2.2); if (v > 252) v = 252; if (v < 205) v = 205;
            px[y * 128 + x] = A ? C3G_Pa(v, v, v + 3, A) : 0; continue; }
        px[y * 128 + x] = n > th ? C3G_Pa(v, v, v + (v < 250 ? 4 : 0), 255) : 0; } }
static void C3G_Snowman(unsigned *px, int S, int H)   /* a snowman (128 x 192, cut out): three snowballs lit from the upper left, coal eyes and buttons, a carrot nose, a red scarf, stick arms, a top hat */
{   static const double ball[3][3] = { { 64, 150, 40 }, { 64, 96, 29 }, { 64, 53, 21 } }; int x, y, b, i;
    double lx = -0.48, ly = -0.55, lz = 0.68;
    for (i = 0; i < S * H; i++) px[i] = 0;
    for (b = 0; b < 3; b++) for (y = 0; y < H; y++) for (x = 0; x < S; x++) {
        double dx = (x + 0.5 - ball[b][0]) / ball[b][2], dy = (y + 0.5 - ball[b][1]) / ball[b][2], d = dx * dx + dy * dy, nz, l; unsigned n;
        if (d >= 1) continue;
        nz = sqrt(1 - d); l = dx * lx + dy * ly + nz * lz; if (l < 0) l = 0; l = 0.62 + 0.38 * l;
        n = C3G_H((unsigned)x, (unsigned)y, 517 + b) % 9;
        px[y * S + x] = C3G_Pa((int)(238 * l) - (int)n, (int)(242 * l) - (int)n, (int)(252 * l) - (int)n / 2, d > 0.92 ? 200 : 255); }
    for (y = 70; y < 77; y++) for (x = 36; x < 92; x++) if (px[y * S + x] >> 24) px[y * S + x] = C3G_Px(196 - (y - 70) * 6, 32, 36);   /* the scarf, its tail */
    for (y = 76; y < 100; y++) for (x = 72 + (y - 76) / 6; x < 81 + (y - 76) / 6; x++) px[y * S + x] = C3G_Px(186 - (x & 3) * 8, 30, 34);
    for (i = 0; i < 3; i++) { int cy = 88 + i * 12, yy, xx; for (yy = -3; yy <= 3; yy++) for (xx = -3; xx <= 3; xx++) if (xx * xx + yy * yy <= 9) px[(cy + yy) * S + 64 + xx] = C3G_Px(30, 30, 34); }   /* buttons */
    for (b = 0; b < 2; b++) { double x0 = b ? 92 : 36, y0 = 94, x1 = b ? 122 : 6, y1 = 66, t;   /* the arms: sticks, a twig each */
        for (t = 0; t <= 1; t += 0.005) { int ax = (int)(x0 + (x1 - x0) * t), ay = (int)(y0 + (y1 - y0) * t), k;
            for (k = -1; k <= 1; k++) if (ay + k >= 0 && ay + k < H && ax >= 0 && ax < S) px[(ay + k) * S + ax] = C3G_Px(96, 64, 38); }
        for (t = 0; t <= 1; t += 0.01) { int ax = (int)(x0 + (x1 - x0) * 0.7 + (b ? 1 : -1) * 2 + (b ? 6 : -6) * t), ay = (int)(y0 + (y1 - y0) * 0.7 - 12 * t);
            if (ay >= 0 && ay < H && ax >= 0 && ax < S) px[ay * S + ax] = C3G_Px(90, 60, 36); } }
    for (y = 8; y < 36; y++) for (x = 50; x < 79; x++) px[y * S + x] = y >= 27 && y < 31 ? C3G_Px(150, 26, 30) : C3G_Px(26 + (x - 50) / 3, 26 + (x - 50) / 3, 30 + (x - 50) / 3);   /* the hat, a red band */
    for (y = 34; y < 38; y++) for (x = 40; x < 89; x++) px[y * S + x] = C3G_Px(22, 22, 26);
    for (i = 0; i < 2; i++) { int cx = i ? 71 : 57, yy, xx; for (yy = -3; yy <= 3; yy++) for (xx = -3; xx <= 3; xx++) if (xx * xx + yy * yy <= 7) px[(48 + yy) * S + cx + xx] = C3G_Px(20, 20, 24); }   /* eyes */
    for (x = 64; x < 84; x++) { int hw = (84 - x) / 7, yy; for (yy = -hw; yy <= hw; yy++) px[(55 + yy) * S + x] = C3G_Px(236, 120 - (x - 64) * 2, 30); }   /* the carrot */
    for (i = 0; i < 5; i++) { int cx = 55 + i * 4 + (i > 2 ? 1 : 0), cy = 62 + (i == 0 || i == 4 ? 0 : 2), yy, xx; for (yy = -1; yy <= 1; yy++) for (xx = -1; xx <= 1; xx++) px[(cy + yy) * S + cx + xx] = C3G_Px(30, 30, 34); } }   /* the coal smile */
static void C3G_LogPile(unsigned *px, int S, int H)   /* (no LOGS2.png: a pile of logs seen end on - three, two and one sawn ends in a pyramid, rings and bark; cut out round them) */
{   int x, y, i; for (i = 0; i < S * H; i++) px[i] = 0;
    for (i = 0; i < 6; i++) { int row = i < 3 ? 0 : i < 5 ? 1 : 2, col = i < 3 ? i : i < 5 ? i - 3 : 0; double R = H * 0.19, cx = S * 0.5 + (col - (row == 0 ? 1 : row == 1 ? 0.5 : 0)) * R * 2.05, cy = H - R - 1 - row * R * 1.75;
        for (y = (int)(cy - R) - 1; y <= (int)(cy + R) + 1; y++) for (x = (int)(cx - R * 1.15) - 1; x <= (int)(cx + R * 1.15) + 1; x++) { double dx = (x + 0.5 - cx) / 1.15, dy = y + 0.5 - cy, d = sqrt(dx * dx + dy * dy) / R; unsigned h; int v, r, g, b;
            if (x < 0 || x >= S || y < 0 || y >= H || d > 1) continue;
            h = C3G_H((unsigned)x, (unsigned)y, 131u + (unsigned)i); v = (int)(h % 13) - 6;
            if (d > 0.84) { r = 70 + v; g = 48 + v; b = 32 + v / 2; }   /* (the bark) */
            else { double ring = 0.5 + 0.5 * sin(d * 34.0 + i); r = (int)(196 - 30 * ring - 40 * d) + v; g = (int)(150 - 26 * ring - 34 * d) + v; b = (int)(98 - 18 * ring - 24 * d) + v / 2; }   /* (the sawn end: rings) */
            px[y * S + x] = C3G_Pa(r, g, b, 255); } } }
static unsigned *C3G_CabTex(int t)
{   int S = k_c3CabTexW[t], H = k_c3CabTexH[t], x, y, n; unsigned *px = (unsigned *)malloc((size_t)S * H * 4);
    if (!px) return NULL;
    for (y = 0; y < H; y++) for (x = 0; x < S; x++) { unsigned h = C3G_H((unsigned)x, (unsigned)y, 71u + (unsigned)t); int v = (int)(h % 15) - 7, r = 0, g = 0, b = 0, a = 255;
        if (t == C3C_LOGS) { int lg = y / (H / 4), ly = y % (H / 4), L = H / 4; double f = (ly + 0.5) / L, rnd = sin(f * 3.14159265);
            int grain = (int)(C3G_H((unsigned)(x / 11 + lg * 5), (unsigned)(y / 2), 73) % 17) - 8, tone = (int)(C3G_H((unsigned)lg, (unsigned)(x / 64), 79) % 24) - 12;
            double l = 0.45 + 0.6 * rnd; r = (int)((170 + tone + grain) * l) + v; g = (int)((116 + tone * 3 / 4 + grain) * l) + v; b = (int)((70 + tone / 2 + grain / 2) * l) + v / 2;
            if (ly < 3 || ly > L - 3) { int cc = 196 + v; r = cc; g = cc - 6; b = cc - 20; if (ly == 0 || ly == L - 1) { r -= 40; g -= 40; b -= 40; } }   /* the chinking */
            if (C3G_H((unsigned)(x / 7), (unsigned)lg, 83) % 97 == 0 && ly > L / 3 && ly < 2 * L / 3) { r = r * 55 / 100; g = g * 55 / 100; b = b * 55 / 100; } }   /* (a knot) */
        else if (t == C3C_BOARD) { int bx = x % (S / 4), grain = (int)(C3G_H((unsigned)x, (unsigned)(y / 9 + x / (S / 4) * 3), 89) % 15) - 7, tone = (int)(C3G_H((unsigned)(x / (S / 4)), 1, 97) % 20) - 10;
            r = 156 + tone + grain + v / 2; g = 140 + tone + grain + v / 2; b = 124 + tone + grain + v / 2;
            if (bx < 7) { r += bx < 2 ? 26 : 12; g += bx < 2 ? 26 : 12; b += bx < 2 ? 26 : 12; }   /* the batten over the joint, lit on its left */
            else if (bx < 10) { r -= 46; g -= 46; b -= 46; } }                                    /* (its shadow) */
        else if (t == C3C_SHINGLE) { int row = y / 16, ry = y % 16, off = (int)(C3G_H((unsigned)row, 5, 101) % 16), xs = (x + off) % S, cell = 0, cx = 0, w, tone;
            while (cx + (w = 10 + (int)(C3G_H((unsigned)cell, (unsigned)row, 103) % 14)) <= xs) { cx += w; cell++; }
            tone = (int)(C3G_H((unsigned)cell, (unsigned)row, 107) % 40) - 20;
            r = 128 + tone + v; g = 98 + tone * 4 / 5 + v; b = 76 + tone * 3 / 5 + v;
            r = r * (60 + ry * 40 / 16) / 100; g = g * (60 + ry * 40 / 16) / 100; b = b * (60 + ry * 40 / 16) / 100;   /* (each row's top in the shade of the one above) */
            if (xs - cx < 1 || ry > 14) { r = r * 45 / 100; g = g * 45 / 100; b = b * 45 / 100; } }
        else if (t == C3C_CLAP) { int by = y % 16; r = g = b = 226 + v / 2; if (by > 12) { r -= 34; g -= 34; b -= 32; } else if (by < 2) { r += 14; g += 14; b += 14; } }   /* (painted weatherboards, a shadow under each: tinted per house) */
        else if (t == C3C_TILE) { int row = y / 16, ry = y % 16, xs = (x + (row & 1) * 8) % 16; double cv = sin(3.14159265 * xs / 16.0); int tone = (int)(C3G_H((unsigned)((x + (row & 1) * 8) / 16), (unsigned)row, 131) % 30) - 15;
            r = (int)((168 + tone) * (0.62 + 0.38 * cv)) + v; g = (int)((92 + tone / 2) * (0.62 + 0.38 * cv)) + v; b = (int)((64 + tone / 3) * (0.62 + 0.38 * cv)) + v;   /* (terracotta tiles, curved: tinted grey for concrete ones) */
            if (ry > 13) { r = r * 50 / 100; g = g * 50 / 100; b = b * 50 / 100; } }
        else if (t == C3C_BRICK) { int row = y / 10, ry = y % 10, xs = (x + (row & 1) * 12) % 24; int tone = (int)(C3G_H((unsigned)((x + (row & 1) * 12) / 24), (unsigned)row, 137) % 36) - 18;
            r = 168 + tone + v; g = 82 + tone / 2 + v; b = 58 + tone / 3 + v; if (ry < 2 || xs < 2) { r = 196 + v / 2; g = 188 + v / 2; b = 172 + v / 2; } }   /* (red brick, pale mortar) */
        else if (t == C3C_GARAGE) { int ry = y % 12; r = g = b = 214 + v / 2; if (ry > 9) { r -= 40; g -= 40; b -= 38; } if (x < 5 || x >= S - 5 || y < 5) { r = g = b = 160; } }   /* (a roller door: ribs, its frame) */
        else if (t == C3C_METAL) { int sx = x % 16; r = g = b = 206 + v / 2 - (sx == 0 ? 60 : sx == 1 ? -26 : sx == 15 ? 20 : 0); }
        else if (t == C3C_STONE) { int gx, gy, NX = S / 16, NY = H / 16; double d1 = 1e9, d2 = 1e9; unsigned best = 0;   /* (a jittered point a 16 square, wrapping: mortar where the two nearest are near alike) */
            for (gy = -1; gy <= 1; gy++) for (gx = -1; gx <= 1; gx++) { int cx = x / 16 + gx, cy = y / 16 + gy, wx = (cx + NX) % NX, wy = (cy + NY) % NY;
                unsigned q = C3G_H((unsigned)wx, (unsigned)wy, 109); double qx = cx * 16 + 3 + (q % 10), qy = cy * 16 + 3 + ((q >> 8) % 10), d = (x - qx) * (x - qx) * 0.6 + (y - qy) * (y - qy) * 1.4;
                if (d < d1) { d2 = d1; d1 = d; best = q; } else if (d < d2) d2 = d; }
            {   int tone = (int)((best >> 16) % 60), warm = (best >> 24) % 3; r = 112 + tone + (warm == 0 ? 14 : 0) + v; g = 108 + tone + v; b = 100 + tone - (warm == 0 ? 8 : 0) + v;
                if (sqrt(d2) - sqrt(d1) < 1.6) { r = 84 + v; g = 80 + v; b = 74 + v; } } }
        else if (t == C3C_WINDOW || t == C3C_HWIN) { int fr = x < 6 || x >= S - 6 || y < 6 || y >= H - 6, mu = abs(x - S / 2) < 2 || abs(y - H / 2) < 2;
            if (fr || mu) { int e = (x < 2 || y < 2) ? 18 : (x >= S - 2 || y >= H - 2) ? -30 : 0; r = 222 + e + v / 2; g = 214 + e + v / 2; b = 192 + e + v / 2; }
            else { double sky = 1.0 - (double)y / H; r = (int)(62 + 56 * sky) + v / 2; g = (int)(78 + 62 * sky) + v / 2; b = (int)(88 + 78 * sky) + v / 2; a = 0xBF;   /* (the sky in it, darker below) */
                if (((x + y) % 23) < 3 && x % (S / 2) > 8) { r += 40; g += 40; b += 40; } } }   /* (a glint) */
        else { int pl = x / (S / 4), grain = (int)(C3G_H((unsigned)x, (unsigned)(y / 7 + pl * 3), 113) % 13) - 6, e = x % (S / 4) == 0 ? -40 : 0;
            r = 96 + grain + e + v / 2; g = 60 + grain + e + v / 2; b = 38 + grain / 2 + e + v / 3;
            if (x < 3 || x >= S - 3 || y < 3) { r = 70; g = 44; b = 28; } }
        px[y * S + x] = C3G_Pa(r, g, b, a); }
    if (t == C3C_FERN) {   /* a sword fern (the redwoods' undergrowth): fronds from the foot at the bottom middle, arching out, leaflets along them; alpha 0 between (cut out) */
        int f; for (n = 0; n < S * H; n++) px[n] = 0;
        for (f = 0; f < 11; f++) { unsigned hf = C3G_H((unsigned)f, 3, 127); double ang = -1.35 + 2.7 * (f + 0.5) / 11 + ((hf % 100) - 50) / 400.0, len = H * (0.62 + (hf >> 8) % 30 / 100.0), bend = 0.9 + (hf >> 16) % 40 / 100.0, tt;
            int sh = (int)((hf >> 20) % 40);
            for (tt = 0; tt < 1; tt += 0.004) { double a = ang * (1 + bend * tt * tt), x0 = S * 0.5 + sin(a) * len * tt, y0 = H - 1 - cos(a) * len * tt * (1 - 0.35 * tt * fabs(ang)), lf = (1 - tt) * 12 + 2, k;
                int xi = (int)x0, yi = (int)y0; if (xi >= 0 && xi < S && yi >= 0 && yi < H) px[yi * S + xi] = C3G_Pa(48 + sh / 2, 92 + sh, 30, 255);   /* (the stem) */
                if (fmod(tt * 60, 1.0) < 0.5) for (k = 1; k < lf; k += 0.7) { int s2; for (s2 = -1; s2 <= 1; s2 += 2) {   /* (a pair of leaflets, slanting forward) */
                    int xx = (int)(x0 + s2 * cos(a) * k + sin(a) * k * 0.35), yy = (int)(y0 + s2 * sin(a) * k - cos(a) * k * 0.35); int l = (int)(k * 4);
                    if (xx >= 0 && xx < S && yy >= 0 && yy < H) px[yy * S + xx] = C3G_Pa(46 + sh + l / 2, 104 + sh + l, 36 + sh / 2, 255); } } } } }
    if (t == C3C_PICKET) {   /* a picket fence (cut out): four pickets a copy, pointed, two rails behind */
        for (y = 0; y < H; y++) for (x = 0; x < S; x++) { int px_ = x % 16, top = y < 6 ? (abs(px_ - 5) <= y) : 1, pk = px_ < 11 && top, rail = (y >= 18 && y < 23) || (y >= 44 && y < 49);
            unsigned h = C3G_H((unsigned)x, (unsigned)y, 173) % 12; px[y * S + x] = pk || rail ? C3G_Pa(238 - (int)h - (rail && !pk ? 26 : 0) - (px_ == 0 || px_ == 10 ? 30 : 0), 236 - (int)h - (rail && !pk ? 26 : 0), 230 - (int)h - (rail && !pk ? 26 : 0), 255) : 0; } }
    if (t == C3C_DOOR) {   /* the Z brace and the latch */
        for (n = 0; n < 3; n++) { int y0 = n == 0 ? H / 5 : n == 1 ? 4 * H / 5 : 0, yy, xx;
            if (n < 2) { for (yy = y0 - 4; yy < y0 + 4; yy++) for (xx = 5; xx < S - 5; xx++) px[yy * S + xx] = C3G_Px(112, 72, 46); }
            else for (xx = 5; xx < S - 5; xx++) { int yc = 4 * H / 5 - (xx - 5) * (3 * H / 5) / (S - 10); for (yy = yc - 4; yy < yc + 4; yy++) if (yy >= 0 && yy < H) px[yy * S + xx] = C3G_Px(108, 70, 44); } }
        for (y = H / 2 - 3; y < H / 2 + 3; y++) for (x = S - 16; x < S - 8; x++) px[y * S + x] = C3G_Px(40, 40, 42); }
    if (t >= C3C_SGN0 && t < C3C_SGNEND) C3G_SignFace(px, t - C3C_SGN0);
    if (t == C3C_CLOUD) C3G_Cloud(px);
    if (t == C3C_RLOG) C3G_LogPile(px, S, H);
    if (t == C3C_SNOWMAN) C3G_Snowman(px, S, H);
    if (t >= C3C_VINE0 && t < C3C_NTEX) for (n = 0; n < S * H; n++) px[n] = 0;   /* (the field sprites: no picture without hd\fields - clear) */
    return px; }
/* a thumbnail: the building seen from the front against the sky (pictures from the materials, tinted) - a rectangle or (tri) a triangle of the 128 square, placed at ox, oy and scaled sc */
static void C3G_TFill(unsigned *c, double ox, double oy, double sc, int x0, int y0, int x1, int y1, int t, unsigned tint, int tri, int x2, int y2)
{   const unsigned *tp = g_c3CabPx[t]; int tw = k_c3CabTexW[t], th = k_c3CabTexH[t], X, Y, X0, X1, Y0, Y1, whole = t == C3C_WINDOW || t == C3C_DOOR;
    double ax = ox + x0 * sc, ay = oy + y0 * sc, bx = ox + x1 * sc, by = oy + y1 * sc, cx = ox + x2 * sc, cy = oy + y2 * sc;
    if (!tp) return;
    X0 = (int)floor(tri ? fmin(ax, fmin(bx, cx)) : fmin(ax, bx)); X1 = (int)ceil(tri ? fmax(ax, fmax(bx, cx)) : fmax(ax, bx));
    Y0 = (int)floor(tri ? fmin(ay, fmin(by, cy)) : fmin(ay, by)); Y1 = (int)ceil(tri ? fmax(ay, fmax(by, cy)) : fmax(ay, by));
    for (Y = Y0 < 0 ? 0 : Y0; Y < Y1 && Y < 128; Y++) for (X = X0 < 0 ? 0 : X0; X < X1 && X < 128; X++) { unsigned q; int j; unsigned o = 0xff000000u;
        if (tri) { double px = X + 0.5, py = Y + 0.5, d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by), d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy), d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
            if (((d1 < 0) || (d2 < 0) || (d3 < 0)) && ((d1 > 0) || (d2 > 0) || (d3 > 0))) continue; }
        if (whole) q = tp[((Y - Y0) * th / (Y1 - Y0 > 0 ? Y1 - Y0 : 1)) % th * tw + ((X - X0) * tw / (X1 - X0 > 0 ? X1 - X0 : 1)) % tw];   /* (a window, a door: its whole picture) */
        else q = tp[((int)((Y - Y0) / sc * 0.5) % th) * tw + (int)((X - X0) / sc * 0.5) % tw];
        for (j = 0; j < 3; j++) o |= (unsigned)(((q >> (8 * j)) & 255) * ((tint >> (8 * j)) & 255) / 255) << (8 * j);
        c[Y * 128 + X] = o; } }
#define C3G_R(x0, y0, x1, y1, t, tint) C3G_TFill(c, ox, oy, sc, x0, y0, x1, y1, t, tint, 0, 0, 0)
#define C3G_T(x0, y0, x1, y1, x2, y2, t, tint) C3G_TFill(c, ox, oy, sc, x0, y0, x1, y1, t, tint, 1, x2, y2)
static void C3G_Disc(unsigned *c, double cx, double cy, double r)   /* (a thumbnail's log end: bark ring, pale wood, a darker heart) */
{   int x, y; for (y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) for (x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) { double d = sqrt((x + 0.5 - cx) * (x + 0.5 - cx) + (y + 0.5 - cy) * (y + 0.5 - cy));
        if (x < 0 || x >= 128 || y < 0 || y >= 128 || d > r) continue; c[y * 128 + x] = d > r * 0.82 ? C3G_Px(70, 46, 32) : d < r * 0.3 ? C3G_Px(150, 110, 70) : C3G_Px(200, 160, 110); } }
static void C3G_CabShape(unsigned *c, int kind, double ox, double oy, double sc)   /* kind's front on the 128 square, its ground line at y 112 (then moved / scaled) */
{   const unsigned W = 0xffffffffu;
    if (kind == C3_CAB_LOG) { C3G_R(18, 70, 110, 112, C3C_LOGS, W); C3G_R(86, 30, 98, 60, C3C_STONE, W);
        C3G_T(8, 72, 120, 72, 98, 42, C3C_SHINGLE, W); C3G_T(8, 72, 98, 42, 30, 42, C3C_SHINGLE, W);
        C3G_R(57, 84, 71, 112, C3C_DOOR, W); C3G_R(28, 80, 46, 98, C3C_WINDOW, W); C3G_R(82, 80, 100, 98, C3C_WINDOW, W); C3G_R(16, 108, 112, 113, C3C_STONE, W); }
    else if (kind == C3_CAB_AFRAME) { C3G_T(12, 112, 116, 112, 64, 18, C3C_METAL, 0xff3c5a3cu); C3G_T(30, 112, 98, 112, 64, 50, C3C_WINDOW, W); C3G_R(58, 92, 70, 112, C3C_DOOR, W); C3G_R(26, 108, 102, 113, C3C_BOARD, 0xff4a6a8cu); }
    else if (kind == C3_CAB_LODGE) { int i; C3G_R(8, 52, 120, 112, C3C_BOARD, 0xff4a6a8cu); C3G_T(2, 54, 126, 54, 104, 24, C3C_SHINGLE, W); C3G_T(2, 54, 104, 24, 24, 24, C3C_SHINGLE, W);
        for (i = 0; i < 4; i++) { C3G_R(16 + i * 27, 60, 32 + i * 27, 76, C3C_WINDOW, W); if (i != 1) C3G_R(16 + i * 27, 86, 32 + i * 27, 102, C3C_WINDOW, W); }
        C3G_R(44, 86, 58, 112, C3C_DOOR, W); C3G_R(4, 80, 124, 84, C3C_LOGS, W); C3G_R(98, 18, 110, 40, C3C_STONE, W); }
    else if (kind == C3_CAB_RANGER) { C3G_R(16, 66, 108, 112, C3C_BOARD, 0xff587c9cu); C3G_T(8, 68, 116, 68, 96, 44, C3C_METAL, 0xff3c6a46u); C3G_T(8, 68, 96, 44, 28, 44, C3C_METAL, 0xff3c6a46u);
        C3G_R(26, 78, 44, 96, C3C_WINDOW, 0xff90c8a0u); C3G_R(80, 78, 98, 96, C3C_WINDOW, 0xff90c8a0u); C3G_R(56, 84, 69, 112, C3C_DOOR, W); C3G_R(118, 18, 120, 112, C3C_METAL, W); C3G_R(120, 20, 127, 28, C3C_METAL, 0xff3c6a46u); }
    else if (kind == C3_CAB_SHED) { int i, j; C3G_R(30, 78, 98, 112, C3C_BOARD, 0xff5a7090u); C3G_R(36, 84, 92, 112, C3C_BOARD, 0xff303030u); C3G_T(24, 80, 104, 80, 104, 70, C3C_SHINGLE, W); C3G_T(24, 80, 104, 70, 24, 74, C3C_SHINGLE, W);
        for (j = 0; j < 4; j++) for (i = 0; i < 7; i++) C3G_R(38 + i * 8, 86 + j * 6, 44 + i * 8, 91 + j * 6, C3C_LOGS, 0xffa0d0f0u); }
    else if (kind == C3_CAB_LOGPILE) { int row, i, R = 9;   /* (log ends in a pyramid, an orange strap) */
        for (row = 0; row < 5; row++) for (i = 0; i < 5 - row; i++) C3G_Disc(c, ox + (20 + R + row * R + i * 2 * R) * sc, oy + (112 - R - row * R * 1.72) * sc, R * sc);
        C3G_R(60, 30, 64, 112, C3C_BOARD, 0xff1c7ae0u); }
    else if (kind == C3_CAB_SAWMILL) { C3G_T(6, 54, 122, 54, 64, 26, C3C_METAL, 0xff2e4a8au); C3G_R(14, 54, 114, 112, C3C_BOARD, 0xff303030u);
        C3G_R(14, 54, 22, 112, C3C_BOARD, 0xff4a5a6au); C3G_R(60, 54, 68, 112, C3C_BOARD, 0xff4a5a6au); C3G_R(106, 54, 114, 112, C3C_BOARD, 0xff4a5a6au);
        C3G_R(24, 92, 80, 104, C3C_LOGS, 0xffa0c0e0u); C3G_Disc(c, ox + 92 * sc, oy + 90 * sc, 12 * sc); } }
static void C3G_CabShape2(unsigned *c, int kind, double ox, double oy, double sc)   /* (the beach / suburb houses' fronts) */
{   const unsigned W = 0xffffffffu;
    if (kind == C3_CAB_BEACH) { int i; for (i = 0; i < 4; i++) C3G_R(14 + i * 30, 86, 18 + i * 30, 112, C3C_BOARD, 0xffe8e8e8u);   /* (stilts, the deck, the house, a low roof) */
        C3G_R(8, 82, 120, 88, C3C_BOARD, 0xff90b0c8u); C3G_R(16, 50, 112, 82, C3C_CLAP, 0xffe0c090u); C3G_T(6, 52, 122, 52, 64, 34, C3C_METAL, W);
        C3G_R(26, 58, 46, 74, C3C_WINDOW, W); C3G_R(82, 58, 102, 74, C3C_WINDOW, W); C3G_R(57, 60, 71, 82, C3C_DOOR, W); C3G_R(8, 76, 120, 78, C3C_BOARD, W); }
    else if (kind == C3_CAB_SHACK) { C3G_R(30, 70, 98, 112, C3C_CLAP, 0xff40c8f0u); C3G_R(22, 64, 106, 70, C3C_METAL, W); C3G_R(40, 80, 88, 96, C3C_WINDOW, W);
        C3G_R(100, 54, 106, 112, C3C_BOARD, 0xff3a3ae0u); C3G_R(108, 60, 114, 112, C3C_BOARD, 0xffe0a040u); }   /* (surfboards against it) */
    else if (kind == C3_CAB_HOUSE || kind == C3_CAB_HOUSE2) { int y0 = kind == C3_CAB_HOUSE2 ? 46 : 74;
        C3G_R(10, y0, 86, 112, kind == C3_CAB_HOUSE2 ? C3C_CLAP : C3C_BRICK, kind == C3_CAB_HOUSE2 ? 0xffd8e8f0u : W); C3G_T(2, y0 + 2, 94, y0 + 2, 48, y0 - 24, C3C_TILE, W);
        C3G_R(20, y0 + 8, 36, y0 + 22, C3C_WINDOW, W); C3G_R(60, y0 + 8, 76, y0 + 22, C3C_WINDOW, W); C3G_R(42, 90, 54, 112, C3C_DOOR, W);
        if (kind == C3_CAB_HOUSE2) { C3G_R(20, 84, 36, 98, C3C_WINDOW, W); C3G_R(60, 84, 76, 98, C3C_WINDOW, W); }
        else { C3G_R(86, 84, 124, 112, C3C_BRICK, W); C3G_R(90, 90, 120, 112, C3C_GARAGE, W); C3G_R(84, 80, 126, 85, C3C_TILE, W); } } }
static unsigned *C3G_CabThumb(int kind)
{   unsigned *c = (unsigned *)malloc(128 * 128 * 4); int x, y;
    if (!c) return NULL;
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) c[y * 128 + x] = y < 112 ? C3G_Px(150 + y / 3, 182 + y / 4, 206 + y / 6) : C3G_Px(84, 60, 40);   /* (sky, the duff) */
    for (y = 0; y < 112; y++) for (x = 0; x < 128; x++) if (abs(x - 4) < 5 || abs(x - 124) < 4) c[y * 128 + x] = C3G_Px(110 + (x & 3) * 6, 52, 34);   /* (two redwood trunks) */
    if (kind >= C3_CAB_BEACH) for (y = 0; y < 112; y++) for (x = 0; x < 128; x++) if (abs(x - 4) < 5 || abs(x - 124) < 4) c[y * 128 + x] = C3G_Px(150 + y / 3, 182 + y / 4, 206 + y / 6);   /* (no redwoods by the sea / in town) */
    if (kind >= C3_CAB_BEACH) for (y = 112; y < 128; y++) for (x = 0; x < 128; x++) c[y * 128 + x] = kind <= C3_CAB_BEACHMIX ? C3G_Px(216, 200, 160) : C3G_Px(76, 138, 60);   /* (sand / a lawn) */
    if (kind == C3_CAB_BEACH || kind == C3_CAB_SHACK || kind == C3_CAB_HOUSE || kind == C3_CAB_HOUSE2) C3G_CabShape2(c, kind, 0, 0, 1);
    else if (kind == C3_CAB_BEACHMIX) { C3G_CabShape2(c, C3_CAB_BEACH, 44, 45, 0.62); C3G_CabShape2(c, C3_CAB_SHACK, -10, 45, 0.6); }
    else if (kind == C3_CAB_SUBURB) { C3G_CabShape2(c, C3_CAB_HOUSE, 50, 45, 0.6); C3G_CabShape2(c, C3_CAB_HOUSE2, -4, 45, 0.6); }
    else if (kind < C3_CAB_MIX || kind == C3_CAB_LOGPILE || kind == C3_CAB_SAWMILL) C3G_CabShape(c, kind, 0, 0, 1);
    else if (kind == C3_CAB_CAMP) { C3G_CabShape(c, C3_CAB_SAWMILL, 44, 45, 0.62); C3G_CabShape(c, C3_CAB_LOGPILE, -4, 45, 0.6); }   /* (the camp: a mill, a log deck) */
    else { C3G_CabShape(c, C3_CAB_AFRAME, 50, 45, 0.6); C3G_CabShape(c, C3_CAB_LOG, -2, 45, 0.6); }   /* (the mix: two of them) */
    return c; }
#undef C3G_R
#undef C3G_T
static unsigned *C3G_SnowThumb(void)   /* (SNOW STARTS / FULL SNOW's thumbnail: a snowy slope under a grey sky, flakes) */
{   unsigned *c = (unsigned *)malloc(128 * 128 * 4); int x, y, n;
    if (!c) return NULL;
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) { int g = 150 + y / 3, sl = 70 + (int)(18 * sin(x * 0.05)); c[y * 128 + x] = y > sl ? C3G_Px(232 - (y - sl) / 4, 238 - (y - sl) / 5, 248) : C3G_Px(g, g + 4, g + 12); }
    for (n = 0; n < 90; n++) { unsigned h = C3G_H((unsigned)n, 5, 157); int cx = (int)(h % 128), cy = (int)((h >> 8) % 128), r = 1 + (int)((h >> 16) % 2), dx, dy;
        for (dy = -r; dy <= r; dy++) for (dx = -r; dx <= r; dx++) if (dx * dx + dy * dy <= r * r && cx + dx >= 0 && cx + dx < 128 && cy + dy >= 0 && cy + dy < 128) c[(cy + dy) * 128 + cx + dx] = C3G_Px(255, 255, 255); }
    return c; }
static unsigned *C3G_RailThumb(void)   /* (GUARD RAIL's thumbnail: a W-beam on posts beside the road, sky behind) */
{   unsigned *c = (unsigned *)malloc(128 * 128 * 4); int x, y;
    if (!c) return NULL;
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) { unsigned v = C3G_H((unsigned)x, (unsigned)y, 151) % 10;
        c[y * 128 + x] = y < 70 ? C3G_Px(150 + y / 2, 182 + y / 3, 210) : y < 96 ? C3G_Px(110 + v, 100 + v, 80 + v) : C3G_Px(70 + v, 72 + v, 76 + v); }   /* (sky, the verge, the road) */
    for (y = 96; y < 99; y++) for (x = 0; x < 128; x++) c[y * 128 + x] = C3G_Px(220, 220, 214);   /* (the edge line) */
    for (x = 10; x < 128; x += 36) for (y = 58; y < 96; y++) { int k; for (k = 0; k < 6; k++) if (x + k < 128) c[y * 128 + x + k] = C3G_Px(96, 100, 106); }   /* (posts) */
    for (y = 60; y < 80; y++) for (x = 0; x < 128; x++) { int b = y - 60, g = b < 6 ? 205 - b * 4 : b < 13 ? 140 + (b - 6) * 3 : 200 - (b - 13) * 5; c[y * 128 + x] = C3G_Px(g, g + 3, g + 7); }   /* (the beam: lip, groove, lip) */
    return c; }
/* the materials and the thumbnails into ra's textures: tex[cab0 + C3C_*], thumbnails tex[cab0 + C3C_NTEX + kind] (C3_NCAB: the mix); drawn once, shared */
static unsigned *C3G_LoadPng(const char *path, int w, int h);
static unsigned *g_c3TownPx[14];
static void C3_TownArt(RxAssets *ra, const char *hdDir)   /* the pictures of town_mesh.h's models (user 2026-12-27: Napa's "old timey" town, the beach huts, the surfboards; analysis\oop3d), in its materials' order; loaded once */
{   static const char *const f[14] = { "house\\P_CLAP", "house\\P_BOARD", "town\\PBRICK", "house\\P_METAL", "house\\P_TILE", "house\\S_STONE", "house\\P_WINDOW", "house\\P_DOOR", "town\\BRICK", "town\\SIGN", "town\\LACE", "town\\SHOP", "town\\SURF", "town\\CONC" }; int i;
    ra->tw0 = 0;
    if (g_c3GroundTrack < 3 || g_c3GroundTrack > 5 || !hdDir || !hdDir[0] || getenv("RR_OLDTOWNART") || ra->ntex + 14 > 8192) return;
    for (i = 0; i < 14; i++) { char p[600]; int n = i == 9 ? 1024 : 512; if (g_c3TownPx[i]) continue; _snprintf(p, sizeof p - 1, "%s\\%s.png", hdDir, f[i]); p[sizeof p - 1] = 0; if (!(g_c3TownPx[i] = C3G_LoadPng(p, n, n))) return; }
    ra->tw0 = ra->ntex + 1;
    for (i = 0; i < 14; i++) { RxTex *x = &ra->tex[ra->ntex++]; memset(x, 0, sizeof *x); _snprintf(x->name, sizeof x->name, "TOWN%d", i); x->w = x->h = i == 9 ? 1024 : 512; x->gen = g_c3TownPx[i]; x->gpu = -1; x->facade = i == 6; x->key = i == 10; } }
static unsigned *g_c3RailPxN[6];
static void C3_RailArt(RxAssets *ra, const char *hdDir)   /* the guard rail's pictures rendered in Blender (user 2026-12-28 "remake the side rails please a little bit more realistic looking in blender"; analysis\rail3d\rail.py); loaded once */
{   static const char *const f[6] = { "RAILA", "RAILB", "RPOST", "RIVBEAM", "RIVPOST", "BARREL" }; static const int w[6] = { 2048, 2048, 512, 2048, 512, 1024 }, h[6] = { 128, 128, 512, 256, 512, 1024 };   /* (the last two: the river's timber fence, analysis\rail3d\rivfence.py) */ int i;
    ra->gr0 = 0;
    if (!hdDir || !hdDir[0] || getenv("RR_OLDRAIL") || ra->ntex + 6 > 8192) return;
    for (i = 0; i < 6; i++) { char p[600]; if (g_c3RailPxN[i]) continue; _snprintf(p, sizeof p - 1, "%s\\rail\\%s.png", hdDir, f[i]); p[sizeof p - 1] = 0; if (!(g_c3RailPxN[i] = C3G_LoadPng(p, w[i], h[i])) && i < 5) return; }
    ra->gr0 = ra->ntex + 1;
    for (i = 0; i < 6 && g_c3RailPxN[i]; i++) { RxTex *x = &ra->tex[ra->ntex++]; memset(x, 0, sizeof *x); _snprintf(x->name, sizeof x->name, "%s", f[i]); x->w = w[i]; x->h = h[i]; x->gen = g_c3RailPxN[i]; x->gpu = -1; } }
static unsigned *g_c3ScrubPx[4];
static void C3_ScrubArt(RxAssets *ra, const char *hdDir)   /* the Peninsula's wild coastal shrubs modelled in Blender (user 2026-12-29 "these bushes dont really fit in here can you replace it with something else"; analysis\scrub3d): coyote
                                                              brush, sagebrush, toyon, buckwheat; course3d.h C3_Scrub.  RR_OLDSCRUB=1 the clipped hedges as before */
{   int i; ra->sc0 = 0; if ((g_c3GroundTrack != 3 && g_c3GroundTrack != 5) || !hdDir || !hdDir[0] || getenv("RR_OLDSCRUB") || ra->ntex + 4 > 8192) return;
    for (i = 0; i < 4; i++) { char p[600]; if (g_c3ScrubPx[i]) continue; _snprintf(p, sizeof p - 1, "%s\\scrub\\SCRUB%d.png", hdDir, i); p[sizeof p - 1] = 0; if (!(g_c3ScrubPx[i] = C3G_LoadPng(p, 512, 512))) return; }
    ra->sc0 = ra->ntex + 1;
    for (i = 0; i < 4; i++) { RxTex *x = &ra->tex[ra->ntex++]; memset(x, 0, sizeof *x); _snprintf(x->name, sizeof x->name, "SCRUB%d", i); x->w = x->h = 512; x->gen = g_c3ScrubPx[i]; x->gpu = -1; x->key = 1; } }
static unsigned *g_c3PropPx[21];
static void C3_PropArt(RxAssets *ra, const char *hdDir)   /* the pictures of prop_mesh.h's models (user 2026-12-28: the City's industrial things, the Peninsula swamp's; analysis\ind3d), in its materials' order; loaded once */
{   static const char *const f[21] = { "props\\BARK", "props\\MOSS", "props\\MUD", "props\\RUST", "house\\P_METAL", "house\\P_BOARD", "town\\CONC", "props\\LILY",
        "props\\SWT0", "props\\SWT1", "props\\SWT2", "props\\SWT3", "props\\SWT4", "props\\SWT5", "props\\SWT6", "props\\SWT7",
        "props\\HGRASS", "props\\HBANK", "props\\HFRINGE", "props\\HTUFT", "props\\SCUM" }; int i, n = g_c3GroundTrack == 3 ? 21 : 8;   /* (8 ..: the swamp's trees; 16 ..: its mounds' grass, bank, rim and sedge, the water's duckweed - analysis\\swamp3d) */
    ra->px0 = 0;
    if ((g_c3GroundTrack != 1 && g_c3GroundTrack != 3) || !hdDir || !hdDir[0] || getenv("RR_OLDPROPS") || ra->ntex + 21 > 8192) return;
    for (i = 0; i < n; i++) { char p[600]; if (g_c3PropPx[i]) continue; _snprintf(p, sizeof p - 1, "%s\\%s.png", hdDir, f[i]); p[sizeof p - 1] = 0; if (!(g_c3PropPx[i] = C3G_LoadPng(p, 512, 512))) return; }
    ra->px0 = ra->ntex + 1;
    for (i = 0; i < n; i++) { RxTex *x = &ra->tex[ra->ntex++]; memset(x, 0, sizeof *x); _snprintf(x->name, sizeof x->name, "PROP%d", i); x->w = x->h = 512; x->gen = g_c3PropPx[i]; x->gpu = -1; x->key = (i >= 7 && i < 16) || i == 18 || i == 19; } }
static unsigned *g_c3RLogPx;   /* (<hdDir>\t4\LOGS2.png, 512 x 192: the Napa Valley's log pile from the HD pack - the Sierra's logs on the road, user 2026-12-01 "the logs on the road, can you convert them into sprites please or use sprites existing if they exist") */
static unsigned *g_c3FernPx;   /* (<hdDir>\props\FERN.png, 512 x 256: a sword fern modelled in Blender, analysis\fern3d - the drawn one, its fronds near as thick as its leaflets, was a flat bright
                                        green mat close by: Sierra 3806, course scan 2027-01-01; RR_OLDFERN=1 as before) */
static unsigned *g_c3FieldPx[C3C_NTEX - C3C_VINE0];   /* (<hdDir>\fields\VINE0 / 1, FLW0 .. 5.png, 256 x 256: Napa Valley's vines and flowers - user, 2026-12-05 "can you use sprites for vines please" / "and use sprites for flowers please") */
static unsigned *g_c3HousePx[C3C_NTEX];   /* (<hdDir>\house\CLAP / TILE / BRICK / GARAGE / HWIN / HDOOR.png, 256 x 256: the houses' materials photographed - user, 2026-11-29 "texture the houses properly please"; none: drawn here) */
static unsigned *g_c3HsPx[C3C_DOOR + 1];   /* (<hdDir>\house\S_*.png, 512 x 512: the Sierra's houses modelled in Blender - user 2026-12-27 "can you do the houses too please"; RR_OLDHOUSES=1 as before) */
static unsigned *g_c3PcPx[C3C_NTEX];   /* (<hdDir>\house\P_*.png, 512 x 512: the Pacific coast's, from Blender too - user 2026-12-27 "can you replace the houses in pch please"; analysis\beach3d) */
static void C3_CabinArt(RxAssets *ra, const char *hdDir)
{   {   static const int ht[11] = { C3C_CLAP, C3C_TILE, C3C_BRICK, C3C_GARAGE, C3C_HWIN, C3C_HDOOR, C3C_LOGS, C3C_BOARD, C3C_SHINGLE, C3C_METAL, C3C_STONE }; static const char *const hn[11] = { "CLAP", "TILE", "BRICK", "GARAGE", "HWIN", "HDOOR", "LOGS", "BOARD", "SHINGLE", "METAL", "STONE" };   /* (LOGS .. STONE: the Sierra cabins' materials, user 2026-11-30 "texture the houses ... and their roofs") */ static char at[520] = "?"; int i;
        if (hdDir && strcmp(at, hdDir)) { strncpy(at, hdDir, sizeof at - 1);
            for (i = 0; i < 11; i++) { char p[600]; free(g_c3HousePx[ht[i]]); g_c3HousePx[ht[i]] = NULL; if (!hdDir[0]) continue;
                _snprintf(p, sizeof p - 1, "%s\\house\\%s.png", hdDir, hn[i]); p[sizeof p - 1] = 0; g_c3HousePx[ht[i]] = C3G_LoadPng(p, 256, 256); }
            free(g_c3RLogPx); g_c3RLogPx = NULL; if (hdDir[0]) { char p[600]; _snprintf(p, sizeof p - 1, "%s\\t4\\LOGS2.png", hdDir); p[sizeof p - 1] = 0; g_c3RLogPx = C3G_LoadPng(p, 512, 192); }
            free(g_c3FernPx); g_c3FernPx = NULL; if (hdDir[0] && !getenv("RR_OLDFERN")) { char p[600]; _snprintf(p, sizeof p - 1, "%s\\props\\FERN.png", hdDir); p[sizeof p - 1] = 0; g_c3FernPx = C3G_LoadPng(p, 512, 256); }
            for (i = C3C_VINE0; i < C3C_NTEX; i++) { char p[600]; free(g_c3FieldPx[i - C3C_VINE0]); g_c3FieldPx[i - C3C_VINE0] = NULL; if (!hdDir[0]) continue;   /* (Napa's field sprites, 256 square, bottom middle) */
                if (i < C3C_FLW0) _snprintf(p, sizeof p - 1, "%s\\fields\\VINE%d.png", hdDir, i - C3C_VINE0); else if (i == C3C_SWWALL) _snprintf(p, sizeof p - 1, "%s\\fields\\SWWALL.png", hdDir); else if (i == C3C_SWGRASS) _snprintf(p, sizeof p - 1, "%s\\fields\\SWGRASS.png", hdDir); else if (i >= C3C_PROP0) _snprintf(p, sizeof p - 1, "%s\\fields\\SWPROP%d.png", hdDir, i - C3C_PROP0); else if (i >= C3C_TRE0) _snprintf(p, sizeof p - 1, "%s\\fields\\SWTREE%d.png", hdDir, i - C3C_TRE0); else if (i >= C3C_MRS0) _snprintf(p, sizeof p - 1, "%s\\fields\\MARSH%d.png", hdDir, i - C3C_MRS0); else _snprintf(p, sizeof p - 1, "%s\\fields\\FLW%d.png", hdDir, i - C3C_FLW0);
                p[sizeof p - 1] = 0; g_c3FieldPx[i - C3C_VINE0] = C3G_LoadPng(p, k_c3CabTexW[i], k_c3CabTexH[i]); } } }   static const char *const nm[C3C_NTEX] = { "CABLOGS", "CABBOARD", "CABSHING", "CABMETAL", "CABSTONE", "CABWIN", "CABDOOR", "CABFERN", "CABCLAP", "CABTILE", "CABBRICK", "CABGARAG", "HSEWIN", "HSEDOOR", "PICKET", "SGNCL", "SGNCR", "SGNSL", "SGNSR", "SGNSLR", "SGNSRL", "SGNFORK", "SGNHILL", "SGNDIP", "SGNCREST", "SGNCHVL", "SGNCHVR", "SGNSLOW", "CABCLOUD", "RDLOGS", "SNOWMAN", "VINE0", "VINE1", "FLW0", "FLW1", "FLW2", "FLW3", "FLW4", "FLW5", "MARSH0", "MARSH1", "MARSH2", "MARSH3", "SWTREE0", "SWTREE1", "SWTREE2", "SWWALL", "SWGRASS", "SWPROP0", "SWPROP1", "SWPROP2", "SWPROP3" }; int t;
    {   static const char *const sn[C3C_DOOR + 1] = { "LOGS", "BOARD", "SHINGLE", "METAL", "STONE", "WINDOW", "DOOR" }; int q; ra->houseHD = 0;
        if (g_c3GroundTrack == 2 && hdDir && hdDir[0] && !getenv("RR_OLDHOUSES")) { ra->houseHD = 1;
            for (q = 0; q <= C3C_DOOR; q++) { char p[600]; if (!g_c3HsPx[q]) { _snprintf(p, sizeof p - 1, "%s\\house\\S_%s.png", hdDir, sn[q]); p[sizeof p - 1] = 0; g_c3HsPx[q] = C3G_LoadPng(p, 512, 512); } if (!g_c3HsPx[q]) ra->houseHD = 0; } }
        if ((g_c3GroundTrack == 5 || (g_c3GroundTrack == 3 && !getenv("RR_OLDPENBEACH"))) && hdDir && hdDir[0] && !getenv("RR_OLDHOUSES")) { static const int pt[9] = { C3C_BOARD, C3C_METAL, C3C_WINDOW, C3C_DOOR, C3C_CLAP, C3C_TILE, C3C_LOGS, C3C_SHINGLE, C3C_STONE }; static const char *const pn[9] = { "P_BOARD", "P_METAL", "P_WINDOW", "P_DOOR", "P_CLAP", "P_TILE", "S_LOGS", "S_SHINGLE", "S_STONE" }; ra->houseHD = 1;
            for (q = 0; q < 9; q++) { char p[600]; if (!g_c3PcPx[pt[q]]) { _snprintf(p, sizeof p - 1, "%s\\house\\%s.png", hdDir, pn[q]); p[sizeof p - 1] = 0; g_c3PcPx[pt[q]] = C3G_LoadPng(p, 512, 512); } if (!g_c3PcPx[pt[q]]) ra->houseHD = 0; } } }
    ra->railTex = 0;
    if (ra->ntex < 8192) { RxTex *x = &ra->tex[ra->ntex];   /* (the original guard rail picture: rail_art.h) */
        memset(x, 0, sizeof *x); _snprintf(x->name, sizeof x->name, "RRRAIL1"); x->name[8] = 0; x->w = 64; x->h = 16; x->gen = k_c3RailPx; x->gpu = -1; x->key = 1; ra->railTex = ++ra->ntex; }
    ra->cab0 = ra->ntex; ra->ncab = 0;
    for (t = 0; t < C3C_NTEX; t++) if (!g_c3CabPx[t]) g_c3CabPx[t] = C3G_CabTex(t);
    if (!g_c3CabPx[C3C_NTEX + C3_NCABCODE]) g_c3CabPx[C3C_NTEX + C3_NCABCODE] = C3G_RailThumb();
    if (!g_c3CabPx[C3C_NTEX + C3_NCABCODE + 1]) g_c3CabPx[C3C_NTEX + C3_NCABCODE + 1] = C3G_SnowThumb();
    for (t = 0; t < C3_NCABCODE; t++) if (!g_c3CabPx[C3C_NTEX + t]) g_c3CabPx[C3C_NTEX + t] = C3G_CabThumb(t);
    for (t = 0; t < C3C_NTEX + C3_NCABCODE + 2; t++) if (!g_c3CabPx[t]) return;
    if (ra->ntex + C3C_NTEX + C3_NCABCODE + 2 > 8192) return;
    for (t = 0; t < C3C_NTEX + C3_NCABCODE + 2; t++) { RxTex *x = &ra->tex[ra->ntex++];
        memset(x, 0, sizeof *x);
        if (t < C3C_NTEX) _snprintf(x->name, sizeof x->name, "%s", nm[t]); else _snprintf(x->name, sizeof x->name, "CABTHM%d", t - C3C_NTEX);
        x->name[8] = 0; x->w = t < C3C_NTEX ? k_c3CabTexW[t] : 128; x->h = t < C3C_NTEX ? k_c3CabTexH[t] : 128; x->gen = g_c3CabPx[t]; x->gpu = -1; x->facade = t == C3C_WINDOW || t == C3C_HWIN; x->key = t == C3C_FERN || t == C3C_PICKET || (t >= C3C_SGN0 && t < C3C_SGNEND) || t == C3C_CLOUD || t == C3C_SNOWMAN; if (t == C3C_CLOUD && !getenv("RR_OLDCLOUD")) x->alpha = 180;   /* (the cloud blended: C3G_Cloud) */
        if (t == C3C_FERN && g_c3FernPx) { x->gen = g_c3FernPx; x->w = 512; x->h = 256; }
        if (t == C3C_RLOG) { x->key = 1; if (g_c3RLogPx) { x->gen = g_c3RLogPx; x->w = 512; x->h = 192; } }   /* (the game's own log pile, hd\t4\LOGS2.png - cut out) */
        if (t >= C3C_VINE0 && t < C3C_NTEX) { x->key = 1; if (g_c3FieldPx[t - C3C_VINE0]) x->gen = g_c3FieldPx[t - C3C_VINE0]; }   /* (the field sprites - cut out) */
        if (t < C3C_NTEX && g_c3HousePx[t]) { x->gen = g_c3HousePx[t]; x->w = x->h = 256; }
        if (t < C3C_NTEX && (g_c3GroundTrack == 5 || g_c3GroundTrack == 3) && ra->houseHD && g_c3PcPx[t]) { x->gen = g_c3PcPx[t]; x->w = x->h = 512; }
        else if (t <= C3C_DOOR && ra->houseHD) { x->gen = g_c3HsPx[t]; x->w = x->h = 512; }   /* (the photographed house materials, hd\house\*.png) */ }
    ra->ncab = C3_NCABCODE; }
/* falling water (the Pacific Coast Highway's waterfalls, user 2026-12-03 - course3d.h C3_Waterfalls): W x H, white-blue streaks down it (v), repeating in v; its sides (u near 0
   and 1) ragged and cut out.  The world shader scrolls it down (render3d.h: vertex alpha 233) */
static unsigned *C3G_Waterfall(int W, int H)
{   unsigned *px = (unsigned *)malloc((size_t)W * H * 4); int x, y;
    if (!px) return NULL;
    if (W >= 128) {   /* (the fine one, 256 x 1024 - user 2026-12-13 "the waterfall maybe a little bit more hi-res it should be abit more nicer looking": streaks smooth across (sums of sines
                         of the column's place, not of its number), several widths of them, foam blended in, the ragged sides soft) */
        for (x = 0; x < W; x++) { double cx = (x + 0.5) / W, ed = cx < 0.5 ? cx : 1 - cx, T = 6.2831853, ph = T * (0.37 * sin(T * cx * 3.0 + 0.7) + cx * 4.0),
                b0 = 0.62 + 0.14 * sin(T * cx * 7 + 1.3) * sin(T * cx * 3.1 + 0.4) + 0.09 * sin(T * cx * 23 + 2.0) + 0.06 * sin(T * cx * 53 + 0.3) + 0.04 * sin(T * cx * 97);
            for (y = 0; y < H; y++) { double v = (double)y / H * T, s = b0 + 0.16 * sin(v * 2 + ph) + 0.10 * sin(v * 5 - ph * 1.7) + 0.06 * sin(v * 11 + T * cx * 9) + 0.04 * sin(v * 23 + T * cx * 31),
                    a = ed * 10 - 0.25 + 0.25 * sin(v * 3 + ph) + 0.1 * sin(v * 7 - ph), fo = (s - 0.78) / 0.14, A; int l;
                A = (int)((a - 0.25) / 0.35 * 255); if (A < 0) A = 0; if (A > 255) A = 255; A = A * 200 / 255;   /* (see-through: blended, RxTex.alpha) */
                if (fo < 0) fo = 0; if (fo > 1) fo = 1; if (s < 0) s = 0; if (s > 1) s = 1; l = (int)(s * 255);
                {   double r = l * 0.62 + 46, g = l * 0.80 + 42, bl = l * 0.72 + 78; r += (250 - r) * fo; g += (252 - g) * fo; bl += (255 - bl) * fo;
                    px[y * W + x] = (unsigned)A << 24 | (C3G_Px((int)r, (int)g, (int)bl) & 0xffffffu); } } }
        return px; }
    for (x = 0; x < W; x++) { double cx = (x + 0.5) / W, ed = cx < 0.5 ? cx : 1 - cx, ph = ((x * 7919) % 97) / 97.0 * 6.2832, f1 = 1 + (x * 31) % 4, b0 = 0.70 + 0.22 * sin(x * 1.7) * sin(x * 0.37 + 1.1);
        for (y = 0; y < H; y++) { double v = (double)y / H * 6.2832, s = b0 + 0.22 * sin(v * f1 + ph) + 0.12 * sin(v * (f1 + 3) - ph * 2) + 0.07 * sin(v * 9 + x), a = ed * 10 - 0.2 + 0.3 * sin(v * 2 + ph);
            int l = (int)(s * 255), A = a >= 0.6 ? 255 : a > 0.3 ? 175 : 0;   /* (white foam on the bright streaks, a clear blue-green between them) */
            if (l > 235) px[y * W + x] = (unsigned)A << 24 | (C3G_Px(250, 252, 255) & 0xffffffu);
            else px[y * W + x] = (unsigned)A << 24 | (C3G_Px(l * 70 / 100 + 40, l * 85 / 100 + 38, l * 80 / 100 + 70) & 0xffffffu); } }
    return px; }
/* a race's load on all the processor's cores (2026-12-25, user: "Is it possible to speed up loading of the course?"): fn(i, ctx) for i = 0 .. n - 1, each once, in any order, on up to
   8 threads; back when all are done.  fn: nothing of the game's changing state, no LOG.  Test switch RR_ONETHREAD=1: on this thread, in order */
typedef struct C3Par { void (*fn)(int i, void *ctx); void *ctx; int n; volatile LONG next; } C3Par;
static DWORD WINAPI C3ParThread(LPVOID p) { C3Par *a = (C3Par *)p; int i; while ((i = (int)InterlockedIncrement(&a->next) - 1) < a->n) a->fn(i, a->ctx); return 0; }
static void C3_ParFor(void (*fn)(int i, void *ctx), int n, void *ctx)
{   C3Par a; HANDLE th[7]; int k, nt = 0, want; SYSTEM_INFO si; static int one = -1; if (one < 0) one = getenv("RR_ONETHREAD") != NULL;
    a.fn = fn; a.ctx = ctx; a.n = n; a.next = 0; GetSystemInfo(&si); want = (int)si.dwNumberOfProcessors - 1; if (want > 7) want = 7; if (want > n - 1) want = n - 1; if (one) want = 0;
    for (k = 0; k < want; k++) if ((th[nt] = CreateThread(NULL, 0, C3ParThread, &a, 0, NULL)) != NULL) nt++;
    C3ParThread(&a);   /* (this thread too: done whether or not a thread could be made) */
    for (k = 0; k < nt; k++) { WaitForSingleObject(th[k], INFINITE); CloseHandle(th[k]); } }
/* a folder's PNGs read ahead on all cores; C3G_LoadPng then takes them from here - until C3G_AheadDone */
typedef struct C3Ahead { char path[MAX_PATH]; SDL_Surface *s; } C3Ahead;
static C3Ahead *g_c3Ahead; static int g_c3AheadN;
static void C3G_AheadOne(int i, void *ctx) { SDL_Surface *s = SDL_LoadPNG(((C3Ahead *)ctx)[i].path); if (s) { ((C3Ahead *)ctx)[i].s = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); } }
static void C3G_AheadDone(void) { int i; for (i = 0; i < g_c3AheadN; i++) if (g_c3Ahead[i].s) SDL_DestroySurface(g_c3Ahead[i].s); free(g_c3Ahead); g_c3Ahead = NULL; g_c3AheadN = 0; }
static void C3G_AheadDir(const char *dir)
{   WIN32_FIND_DATAA fd; char pat[MAX_PATH]; HANDLE h; int from = g_c3AheadN;
    _snprintf(pat, sizeof pat - 1, "%s\\*.png", dir); pat[sizeof pat - 1] = 0;
    if ((h = FindFirstFileA(pat, &fd)) == INVALID_HANDLE_VALUE) return;
    do { C3Ahead *q = (C3Ahead *)realloc(g_c3Ahead, sizeof(C3Ahead) * (g_c3AheadN + 1)); if (!q) break; g_c3Ahead = q; q += g_c3AheadN++;
        q->s = NULL; _snprintf(q->path, MAX_PATH - 1, "%s\\%s", dir, fd.cFileName); q->path[MAX_PATH - 1] = 0; } while (FindNextFileA(h, &fd));
    FindClose(h); C3_ParFor(C3G_AheadOne, g_c3AheadN - from, g_c3Ahead + from); }
static unsigned *C3G_LoadPng(const char *path, int w, int h)   /* ABGR texels of a w x h PNG, NULL = none / another size */
{   SDL_Surface *s, *c = NULL; unsigned *px = NULL; int x, y, i;
    for (i = 0; i < g_c3AheadN; i++) if (g_c3Ahead[i].s && !_stricmp(g_c3Ahead[i].path, path)) { c = g_c3Ahead[i].s;   /* (read ahead: kept there - it can be asked for again) */
        if (c->w != w || c->h != h || !(px = (unsigned *)malloc((size_t)w * h * 4))) return NULL;
        for (y = 0; y < h; y++) { const unsigned *r = (const unsigned *)((const unsigned char *)c->pixels + (size_t)y * c->pitch);
            for (x = 0; x < w; x++) { unsigned q = r[x]; px[y * w + x] = (q & 0xff00ff00u) | ((q >> 16) & 0xffu) | ((q & 0xffu) << 16); } }
        return px; }
    s = SDL_LoadPNG(path);
    if (!s) return NULL;
    c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s);
    if (!c) return NULL;
    if (c->w == w && c->h == h && (px = (unsigned *)malloc((size_t)w * h * 4)) != NULL)
        for (y = 0; y < h; y++) { const unsigned *r = (const unsigned *)((const unsigned char *)c->pixels + (size_t)y * c->pitch);
            for (x = 0; x < w; x++) { unsigned q = r[x]; px[y * w + x] = (q & 0xff00ff00u) | ((q >> 16) & 0xffu) | ((q & 0xffu) << 16); } }
    SDL_DestroySurface(c); return px; }
/* the pictures from <hdDir>\ground into ra's textures (after RX_Load and the generated sets; again on every course load) - 0 = none there.  An
   absent picture still takes its place (a flat colour: course3d.h draws the cell as before) so the codes stay the same */
/* static int g_c3GroundTrack: course3d.h */   /* the track (1..5) whose own ground pictures come first: hd\t<track>\ground\ before hd\ground\ (user, 2026-11-27: The City's course a Sierra - its CLIFF
                                 granite, not the shared sandstone); 0 none.  Set before C3_GroundArt (world3d.inc W3GroundArt, courseedit.c) */
static int C3_GroundArt(RxAssets *ra, const char *hdDir)
{   char p[520]; int n, kind, found = 0;
    ra->ground0 = ra->ntex; ra->nground = 0; memset(ra->groundTree, 0, sizeof ra->groundTree); memset(ra->groundHedge, 0, sizeof ra->groundHedge); memset(ra->groundTreeAlt, 0, sizeof ra->groundTreeAlt); ra->road0 = ra->ntex; ra->nroad = 0;
    for (n = 0; n < C3_NGROUND * 5; n++) { free(g_c3GroundPx[n]); g_c3GroundPx[n] = NULL; }
    if (!hdDir) hdDir = "";   /* (no mod folder: the built-in pictures - WATER, HOLE, COBBLE - still; user's courses must look the same without the mod) */
    for (kind = 0; kind < 5; kind++) for (n = 0; n < C3_NGROUND && ra->ntex < 8192; n++) { RxTex *x; unsigned *px; int tr = kind == 1 || kind >= 3, W = tr ? 256 : 512, H = tr ? 1024 : kind ? 256 : 512;
        const char *sfx = kind == 1 ? "_TREE" : kind == 2 ? "_HEDGE" : kind == 3 ? "_TREE2" : kind == 4 ? "_TREE3" : "";   /* (_TREE2 / _TREE3: the other trees - user note 2026-11-27 "different varieties of the tree") */
        px = NULL;
        if (hdDir[0] && g_c3GroundTrack > 0) { _snprintf(p, sizeof p - 1, "%s\\t%d\\ground\\%s%s.png", hdDir, g_c3GroundTrack, k_c3Ground[n], sfx); p[sizeof p - 1] = 0;
            px = C3G_LoadPng(p, W, H);   /* (the track's own first) */
            if (!px && !kind && !strcmp(k_c3Ground[n], "BOARDWALK") && !getenv("RR_OLDBOARDWALK") && (px = C3G_LoadPng(p, 1024, 1024)) != NULL) W = H = 1024; }   /* (the planks from Blender, 12 to a copy: C3_BoardStrip) */
        _snprintf(p, sizeof p - 1, "%s\\ground\\%s%s.png", hdDir, k_c3Ground[n], sfx); p[sizeof p - 1] = 0;
        if (!px) px = hdDir[0] ? C3G_LoadPng(p, W, H) : NULL;
        if (!px && kind == 2 && hdDir[0] && (px = C3G_LoadPng(p, 512, 512)) != NULL) H = 512;   /* (a square hedge: FOREST's tall wall of trees) */
        if (!px && tr && hdDir[0] && (px = C3G_LoadPng(p, 512, 512)) != NULL) W = H = 512;   /* (a square tree: SHRUB_TREE, a bush) */
        if (!kind && px && !strcmp(k_c3Ground[n], "SANDG") && !getenv("RR_OLDSANDG")) { int q; for (q = 0; q < W * H; q++) { unsigned v = px[q]; double L = ((v & 255) * 0.3 + ((v >> 8) & 255) * 0.59 + ((v >> 16) & 255) * 0.11) / 255.0; int r = (int)(L * 1.28 * 255), g = (int)(L * 1.16 * 255), b = (int)(L * 0.62 * 255);
                if (r > 255) r = 255; if (g > 255) g = 255; px[q] = (v & 0xff000000u) | (unsigned)r | (unsigned)g << 8 | (unsigned)b << 16; } }   /* (SANDG: straw yellow - the dying grass strip, user 2026-12-13 "make it like yellow"; RR_OLDSANDG=1 its own gold) */
        if (kind && !px) continue;   /* (no tree / hedge) */
        if (!kind && !px && hdDir[0] && !strcmp(k_c3Ground[n], "SEACLIFF")) { _snprintf(p, sizeof p - 1, "%s\\ground\\CLIFF.png", hdDir); p[sizeof p - 1] = 0; px = C3G_LoadPng(p, W, H); }   /* (no SEACLIFF.png: CLIFF's rock) */
        if (!kind && !px && !strcmp(k_c3Ground[n], "WATER") && (px = C3G_Water(64)) != NULL) W = H = 64;
        if (!kind && !px && (!strcmp(k_c3Ground[n], "HOLE") || !strcmp(k_c3Ground[n], "DHOLE")) && (px = C3G_Hole(64)) != NULL) W = H = 64;
        if (!kind && !px && !strcmp(k_c3Ground[n], "BRIDGE") && (px = C3G_Bridge(128)) != NULL) W = H = 128;
        if (!kind && !px && (!strcmp(k_c3Ground[n], "SLABS") || !strcmp(k_c3Ground[n], "TILES")) && (px = C3G_Paving(128, n && !strcmp(k_c3Ground[n], "TILES"))) != NULL) W = H = 128;
        if (!kind && !px && C3_GroundColl(n) == C3_COLL_JUNCTION && (px = C3G_Junction(64, !strcmp(k_c3Ground[n], "SIDEST") ? 0 : !g_c3GroundSymbols ? 3 : !strcmp(k_c3Ground[n], "TLIGHTS") ? 1 : 2)) != NULL) W = H = 64;
        if (!kind && !px && !strcmp(k_c3Ground[n], "CONCRETE") && (px = C3G_Concrete(256)) != NULL) W = H = 256;
        if (!kind && !px && (!strcmp(k_c3Ground[n], "DUFF") || !strcmp(k_c3Ground[n], "FENCE")) && (px = C3G_Duff(256, !strcmp(k_c3Ground[n], "FENCE") && g_c3GroundSymbols)) != NULL) W = H = 256;
        if (!kind && !px && hdDir[0] && !strcmp(k_c3Ground[n], "GRAVEL") && !getenv("RR_OLDGRAVEL")) { _snprintf(p, sizeof p - 1, "%s\\ground\\GRAVEL_S.png", hdDir); p[sizeof p - 1] = 0; if ((px = C3G_LoadPng(p, 256, 256)) != NULL) W = H = 256; }   /* (modelled stones: its ragged edges - the ground itself GRAVELHD below) */
        if (!kind && !px && (!strcmp(k_c3Ground[n], "TRAIL") || !strcmp(k_c3Ground[n], "BOARDWALK") || !strcmp(k_c3Ground[n], "GRAVEL") || !strcmp(k_c3Ground[n], "WOODCHIP"))
            && (px = !strcmp(k_c3Ground[n], "GRAVEL") ? C3G_Gravel(256) : C3G_Path(128, !strcmp(k_c3Ground[n], "TRAIL") ? 0 : !strcmp(k_c3Ground[n], "BOARDWALK") ? 1 : 3)) != NULL) W = H = !strcmp(k_c3Ground[n], "GRAVEL") ? 256 : 128;   /* (GRAVEL: C3G_Gravel) */
        if (!kind && !px && !strcmp(k_c3Ground[n], "LOGYARD") && (px = C3G_LogYard(256)) != NULL) W = H = 256;
        if (!kind && !px && k_c3GroundCol[n] && (px = C3G_Flat(64, k_c3GroundCol[n])) != NULL) W = H = 64;
        if (!kind && !px && (px = (unsigned *)malloc(4)) != NULL) { *px = 0xff2a3a5au; W = H = 1; }   /* (no picture: a dark bark brown) */
        if (!px) continue;
        g_c3GroundPx[kind * C3_NGROUND + n] = px;
        x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x);
        _snprintf(x->name, sizeof x->name, "%.6s%s", k_c3Ground[n], kind == 1 ? "TR" : kind == 2 ? "HG" : kind == 3 ? "T2" : kind == 4 ? "T3" : ""); x->name[8] = 0; x->w = W; x->h = H; x->gen = px; x->gpu = -1;
        if (kind) { x->key = 1; if (n < 48) { if (kind == 1) ra->groundTree[n] = ra->ntex + 1; else if (kind == 2) ra->groundHedge[n] = ra->ntex + 1; else ra->groundTreeAlt[n][kind - 3] = ra->ntex + 1; } } else { ra->nground++; found += W > 1; }        ra->ntex++; }
    ra->road0 = ra->ntex; ra->nroad = 0;
    {   int ns; ra->shrubTex = 0;   /* SHRUB (user, 2026-11-20: "make it a terrain please shubbery and in P3D it stays flat but in T3D it turns into that shubbery and it has 4 sides"):
                                       its blocks' sides are SHRUB_HEDGE.png if there, else REDWOOD's hedge */
        for (ns = 0; ns < C3_NGROUND && strcmp(k_c3Ground[ns], "SHRUB"); ns++) ;
        for (n = 0; n < ra->ntex && ns < C3_NGROUND; n++) if (ra->tex[n].gen && ra->tex[n].gen == g_c3GroundPx[2 * C3_NGROUND + ns]) ra->shrubTex = n + 1;
        if (!ra->shrubTex) ra->shrubTex = ra->groundHedge[0];
        ra->shrubGTex = 0;   /* GREEN SHRUB (user, 2026-11-24 "a green variation of it? a dark green shubbery wall"): SHRUB's hedge recoloured dark green (its light and shade kept), SHRUB's bushes */
        if (ra->shrubTex && ra->ntex < 8192) { const RxTex *sh = &ra->tex[ra->shrubTex - 1]; unsigned *gp = sh->gen ? (unsigned *)malloc((size_t)sh->w * sh->h * 4) : NULL; int ng, q;
            for (ng = 0; ng < C3_NGROUND && strcmp(k_c3Ground[ng], "SHRUBG"); ng++) ;
            if (gp && ng < C3_NGROUND) { RxTex *x = &ra->tex[ra->ntex];
                for (q = 0; q < sh->w * sh->h; q++) { unsigned o = sh->gen[q]; int r = o & 255, g = (o >> 8) & 255, b = (o >> 16) & 255, l = (r * 3 + g * 5 + b * 2) / 10;
                    if (g_c3GroundTrack == 3 && !getenv("RR_OLDHEDGEEND")) { double px = (q % sh->w) * 6.2831853 / sh->w, py = (double)(q / sh->w) / sh->h, k1 = 1.0 + 0.16 * sin(px * 3 + 5 * py) + 0.12 * sin(px * 7 - 9 * py + 1), y1 = 0.5 + 0.5 * sin(px * 5 + 11 * py + 2); int R1 = (int)(l * (0.42 + 0.16 * y1) * k1), G1 = (int)((l * 0.78 + 8) * k1), B1 = (int)(l * 0.30 * k1);   /* (the Peninsula's:
                                                                     sunlit bushes in clumps of green, not one near black sheet - user 2026-12-28 "Fix all nine" 3) */
                        gp[q] = (o & 0xff000000u) | C3G_Px(R1 > 255 ? 255 : R1, G1 > 255 ? 255 : G1, B1) & 0x00ffffffu; continue; }
                    gp[q] = (o & 0xff000000u) | C3G_Px(l * 30 / 100, l * 62 / 100 + 6, l * 32 / 100) & 0x00ffffffu; }
                free(g_c3GroundPx[2 * C3_NGROUND + ng]); g_c3GroundPx[2 * C3_NGROUND + ng] = gp;
                memset(x, 0, sizeof *x); _snprintf(x->name, sizeof x->name, "SHRUBGHG"); x->name[8] = 0; x->w = sh->w; x->h = sh->h; x->gen = gp; x->gpu = -1; x->key = 1; ra->shrubGTex = ++ra->ntex;
                ra->groundTree[ng] = ra->groundTree[ns < C3_NGROUND ? ns : 0]; } else free(gp); }
        ra->forestTex = 0; for (ns = 0; ns < C3_NGROUND && strcmp(k_c3Ground[ns], "FOREST"); ns++) ;   /* (FOREST: FOREST_HEDGE.png only - user, 2026-11-20 "the wall of tree effects ... quite tall") */
        for (n = 0; n < ra->ntex && ns < C3_NGROUND; n++) if (ra->tex[n].gen && ra->tex[n].gen == g_c3GroundPx[2 * C3_NGROUND + ns]) ra->forestTex = n + 1;
        ra->dholeTex = 0; for (ns = 0; ns < C3_NGROUND && strcmp(k_c3Ground[ns], "DHOLE"); ns++) ;   /* (DIRT HOLE: its walls - DHOLE_HEDGE.png, a dirt cliff face; none: CLIFF's rock) */
        for (n = 0; n < ra->ntex && ns < C3_NGROUND; n++) if (ra->tex[n].gen && ra->tex[n].gen == g_c3GroundPx[2 * C3_NGROUND + ns]) ra->dholeTex = n + 1; }
    {   int nh, nc; for (nh = 0; nh < C3_NGROUND && strcmp(k_c3Ground[nh], "HOLE"); nh++) ; for (nc = 0; nc < C3_NGROUND && strcmp(k_c3Ground[nc], "CLIFF"); nc++) ;
        if (nh < ra->nground && nc < ra->nground && ra->tex[ra->ground0 + nh].w == 64 && g_c3GroundPx[nh] && g_c3GroundPx[nc]) {   /* (the built-in HOLE: its stripes on CLIFF's rock - user, 2026-11-19
                                                                 "CLIFF HOLE with STRIPS and that cliff texture": the yellow stripes stay, the black ones are the cliff, darker; the game draws a hole's floor black) */
            const RxTex *c = &ra->tex[ra->ground0 + nc]; unsigned *px = g_c3GroundPx[nh]; int x, y, S = 64;
            for (y = 0; y < S; y++) for (x = 0; x < S; x++) if (!(((x + y) / (S / 4)) & 1)) { unsigned q = g_c3GroundPx[nc][(y * c->h / S) * c->w + x * c->w / S]; int j; unsigned o = 0xff000000u;
                for (j = 0; j < 3; j++) o |= (unsigned)(((q >> (8 * j)) & 255) * 7 / 10) << (8 * j);
                px[y * S + x] = o; } }
        for (nh = 0; nh < C3_NGROUND && strcmp(k_c3Ground[nh], "DHOLE"); nh++) ;   /* (DIRT HOLE, user 2026-11-21 "another hole texture but with dirt cliff": the stripes on its dirt
                                                                                       wall's picture - else a plain earth brown - darker, as CLIFF HOLE's on rock) */
        if (nh < ra->nground && ra->tex[ra->ground0 + nh].w == 64 && g_c3GroundPx[nh]) {
            const unsigned *dp = g_c3GroundPx[2 * C3_NGROUND + nh]; unsigned *px = g_c3GroundPx[nh]; int x, y, S = 64, dw = 512, dh = 512;
            for (n = 0; n < ra->ntex; n++) if (dp && ra->tex[n].gen == dp) { dw = ra->tex[n].w; dh = ra->tex[n].h; }
            for (y = 0; y < S; y++) for (x = 0; x < S; x++) if (!(((x + y) / (S / 4)) & 1)) { unsigned q = dp ? dp[(y * dh / S) * dw + x * dw / S] : 0xff304a6eu; int j; unsigned o = 0xff000000u;
                for (j = 0; j < 3; j++) o |= (unsigned)(((q >> (8 * j)) & 255) * 7 / 10) << (8 * j);
                px[y * S + x] = o; } } }
    {   static unsigned *grPx; ra->gravelTex = 0; free(grPx); grPx = NULL;   /* real gravel (user 2026-12-27 "i was thinking real gravel? can you do something in blender?"): RR_OLDGRAVEL=1 as before */
        if (hdDir[0] && ra->ntex < 8192 && !getenv("RR_OLDGRAVEL")) { _snprintf(p, sizeof p - 1, "%s\\ground\\GRAVELHD.png", hdDir); p[sizeof p - 1] = 0; grPx = C3G_LoadPng(p, 1024, 1024);
            if (grPx) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); strcpy(x->name, "GRAVLHD"); x->w = 1024; x->h = 1024; x->gen = grPx; x->gpu = -1; ra->gravelTex = ++ra->ntex; } } }
    {   static unsigned *boPx; ra->boulderTex = 0; free(boPx); boPx = NULL;   /* the redwood forest's boulders (user 2026-12-27 "maybe use blender to redo the boulders in the redwood"): RR_OLDFORESTROCKS=1 as before */
        if (hdDir[0] && ra->ntex < 8192 && !getenv("RR_OLDFORESTROCKS")) { _snprintf(p, sizeof p - 1, "%s\\ground\\BOULDER.png", hdDir); p[sizeof p - 1] = 0; boPx = C3G_LoadPng(p, 1024, 1024);
            if (boPx) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); strcpy(x->name, "BOULDER"); x->w = 1024; x->h = 1024; x->gen = boPx; x->gpu = -1; ra->boulderTex = ++ra->ntex; } } }
    {   static unsigned *tmPx[2]; static const char *const tn[2] = { "TIMBERBARK", "TIMBEREND" }; int j; ra->timberTex = ra->timberEndTex = 0;   /* the logs (user 2026-12-27 "can you blender the timber logs please"): RR_OLDTIMBER=1 as before */
        for (j = 0; j < 2; j++) { free(tmPx[j]); tmPx[j] = NULL; }
        if (hdDir[0] && ra->ntex + 1 < 8192 && !getenv("RR_OLDTIMBER")) { for (j = 0; j < 2; j++) { _snprintf(p, sizeof p - 1, "%s\\ground\\%s.png", hdDir, tn[j]); p[sizeof p - 1] = 0; tmPx[j] = C3G_LoadPng(p, 1024, j ? 1024 : 512); }
            if (tmPx[0] && tmPx[1]) for (j = 0; j < 2; j++) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); strcpy(x->name, j ? "TIMBERE" : "TIMBERB"); x->w = 1024; x->h = j ? 1024 : 512; x->gen = tmPx[j]; x->gpu = -1; ra->ntex++; if (j) ra->timberEndTex = ra->ntex; else ra->timberTex = ra->ntex; } } }
    {   static unsigned *dcPx, *dcH; ra->dirtTex = 0; ra->dirtH = NULL; free(dcPx); free(dcH); dcPx = dcH = NULL;   /* the Sierra's earth cliff (course3d.h C3_DirtCliff) */
        if (hdDir[0] && ra->ntex < 8192 && (g_c3GroundTrack == 2 || g_c3GroundTrack == 5)) { _snprintf(p, sizeof p - 1, "%s\\ground\\DIRTCLIFF_H.png", hdDir); p[sizeof p - 1] = 0; dcH = C3G_LoadPng(p, 512, 96);
            _snprintf(p, sizeof p - 1, "%s\\ground\\DIRTCLIFF.png", hdDir); p[sizeof p - 1] = 0; if (dcH) dcPx = C3G_LoadPng(p, 4096, 768);
            if (dcPx) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); strcpy(x->name, "DIRTCLF"); x->w = 4096; x->h = 768; x->gen = dcPx; x->gpu = -1; ra->dirtTex = ++ra->ntex; ra->dirtH = dcH; } } }
    {   static unsigned *bankPx; ra->penBankTex = 0; free(bankPx); bankPx = NULL;   /* the Peninsula's earth bank (course3d.h C3_PenBank) */
        /* (Pacific's: C3_HillCliff) */ if (hdDir[0] && ra->ntex < 8192 && (g_c3GroundTrack == 2 || g_c3GroundTrack == 3 || g_c3GroundTrack == 5)) { _snprintf(p, sizeof p - 1, "%s\\ground\\BANK.png", hdDir); p[sizeof p - 1] = 0; bankPx = C3G_LoadPng(p, 2048, 640);
            if (bankPx) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); strcpy(x->name, "BANK"); x->w = 2048; x->h = 640; x->gen = bankPx; x->gpu = -1; ra->penBankTex = ++ra->ntex; } } }
    {   static unsigned *rockPx, *rockH, *rockN; ra->cliffTex = ra->cliffNTex = 0; ra->cliffH = NULL; free(rockPx); free(rockH); rockPx = rockH = NULL;   /* the cliffs' rock (user 2026-12-27 "lets try use blender for a proper cliff face") */
        if (hdDir[0] && ra->ntex < 8192 && !getenv("RR_OLDCLIFFFACE")) { _snprintf(p, sizeof p - 1, "%s\\ground\\CLIFFROCK_H.png", hdDir); p[sizeof p - 1] = 0; rockH = C3G_LoadPng(p, 256, 256);
            _snprintf(p, sizeof p - 1, "%s\\ground\\CLIFFROCK.png", hdDir); p[sizeof p - 1] = 0; if (rockH) rockPx = C3G_LoadPng(p, 1024, 1024);
            if (rockPx) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); strcpy(x->name, "CLIFFRK"); x->w = 1024; x->h = 1024; x->gen = rockPx; x->gpu = -1; ra->cliffTex = ++ra->ntex; ra->cliffH = rockH; } }
        {   static unsigned *bigH; ra->cliffBig = NULL; free(bigH); bigH = NULL;   /* (the very tall ones, a whole mountainside: RR_OLDTALL=1 as before) */
            if (ra->cliffTex && !getenv("RR_OLDTALL")) { _snprintf(p, sizeof p - 1, "%s\\ground\\CLIFFBIG_H.png", hdDir); p[sizeof p - 1] = 0; ra->cliffBig = bigH = C3G_LoadPng(p, 512, 512); } }
        if (ra->cliffTex && ra->ntex < 8192 && (rockN || (rockN = (unsigned *)malloc(1024 * 1024 * 4)) != NULL)) { double m[3] = { 0, 0, 0 }; int j, q; RxTex *x = &ra->tex[ra->ntex];   /* (in neutral grey, some of its colours left) */
            for (j = 0; j < 1024 * 1024; j++) for (q = 0; q < 3; q++) m[q] += (rockPx[j] >> (q * 8)) & 255;
            for (q = 0; q < 3; q++) m[q] = m[q] / (1024 * 1024) + 1;
            for (j = 0; j < 1024 * 1024; j++) { double v[3], g; unsigned o = 0xff000000u; for (q = 0; q < 3; q++) v[q] = ((rockPx[j] >> (q * 8)) & 255) / m[q]; g = (v[0] + v[1] + v[2]) / 3;
                for (q = 0; q < 3; q++) { double w = (g + (v[q] - g) * 0.7) * C3_CKMEAN; o |= (unsigned)(w > 255 ? 255 : w < 0 ? 0 : w) << (q * 8); } rockN[j] = o; }
            memset(x, 0, sizeof *x); strcpy(x->name, "CLIFFRN"); x->w = 1024; x->h = 1024; x->gen = rockN; x->gpu = -1; ra->cliffNTex = ++ra->ntex; } }
    {   static unsigned *forkPx; ra->forkTex = 0; free(forkPx); forkPx = NULL;   /* the lit sign before a fork (user 2026-12-26) */
        _snprintf(p, sizeof p - 1, "%s\\ground\\FORKLIGHT.png", hdDir); p[sizeof p - 1] = 0;
        if (hdDir[0] && ra->ntex < 8192 && (forkPx = C3G_LoadPng(p, 512, 1024)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x);
            strcpy(x->name, "FORKLT"); x->w = 512; x->h = 1024; x->gen = forkPx; x->gpu = -1; x->key = 1; ra->forkTex = ++ra->ntex; } }
    {   static unsigned *px[13]; static const char *const nm[13] = { "LIE1", "LIE2", "LIE3", "SIT1", "SIT2", "CHAIR1", "CHAIR2", "STAND1", "STAND2", "STAND3", "WALK1", "BALL1", "BALL2" }; int q;   /* the beach goers (user 2026-12-27 "replace the beach goers as just sprites please") */
        for (q = 0; q < 13; q++) { ra->beachP[q] = 0; if (!hdDir[0] || (g_c3GroundTrack != 5 && (g_c3GroundTrack != 3 || getenv("RR_OLDPENBEACH"))) || ra->ntex >= 8192) continue;
            if (!px[q]) { _snprintf(p, sizeof p - 1, "%s\\beach\\%s.png", hdDir, nm[q]); p[sizeof p - 1] = 0; px[q] = C3G_LoadPng(p, 512, 512); }
            if (px[q]) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); _snprintf(x->name, sizeof x->name - 1, "BP%s", nm[q]); x->w = x->h = 512; x->gen = px[q]; x->gpu = -1; x->key = 1; ra->beachP[q] = ++ra->ntex; } } }
    {   static unsigned *castlePx; ra->castleTex = 0; free(castlePx); castlePx = NULL;   /* the sandcastle (user note 2026-12-08 "make the stepped box a sandcastle sprite") */
        _snprintf(p, sizeof p - 1, "%s\\ground\\SANDCASTLE.png", hdDir); p[sizeof p - 1] = 0;
        if (hdDir[0] && ra->ntex < 8192 && (castlePx = C3G_LoadPng(p, 512, 512)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x);
            strcpy(x->name, "SCASTLE"); x->w = x->h = 512; x->gen = castlePx; x->gpu = -1; x->key = 1; ra->castleTex = ++ra->ntex; } }
    {   static unsigned *basaltPx; ra->basaltTex = 0; free(basaltPx); basaltPx = NULL;   /* the sea's black rocks (user note 2026-12-14 Pacific Highway 4190 "can you make the black rock textured please
                                                                                       with fooocus"): course3d.h C3_RockFloor */
        _snprintf(p, sizeof p - 1, "%s\\ground\\BASALT.png", hdDir); p[sizeof p - 1] = 0;
        if (hdDir[0] && ra->ntex < 8192 && (basaltPx = C3G_LoadPng(p, 512, 512)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x);
            strcpy(x->name, "BASALT"); x->w = x->h = 512; x->gen = basaltPx; x->gpu = -1; ra->basaltTex = ++ra->ntex; } }
    {   static unsigned *bolPx; ra->bollardTex = 0; free(bolPx); bolPx = NULL;   /* a concrete bollard (user note 2026-12-15 Sierra 1458 "can you put cemental bollars on the left side
                                                                                   occassionally for decoration make it a sprite") - drawn, no picture file */
        int bw = 64, bh = 128;
        _snprintf(p, sizeof p - 1, "%s\\ground\\BOLLARD.png", hdDir); p[sizeof p - 1] = 0;   /* (Fooocus's plain concrete bollard, on alpha - user note 2026-12-15 Sierra 126 "the bollars look weird.
                                                                                               can you redo them polease use foocus just do a plain concrete bollard"; RR_OLDBOLLARD=1: the drawn one) */
        if (hdDir[0] && !getenv("RR_OLDBOLLARD") && (bolPx = C3G_LoadPng(p, 128, 256)) != NULL) { bw = 128; bh = 256; }
        if (ra->ntex < 8192 && (bolPx || (bolPx = C3G_Bollard()) != NULL)) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x);
            strcpy(x->name, "BOLLARD"); x->w = bw; x->h = bh; x->gen = bolPx; x->gpu = -1; x->key = 1; ra->bollardTex = ++ra->ntex; } }
    {   static unsigned *hsPx[4], *trPx[4]; int g;   /* grounds 0 .. 3's walls and trees, snow on their tops (C3G_Frost) */
        for (g = 0; g < 4; g++) { ra->hedgeSnowTex[g] = ra->treeSnowTex[g] = 0; free(hsPx[g]); free(trPx[g]); hsPx[g] = trPx[g] = NULL;
            if (g < ra->nground && ra->groundHedge[g] && ra->ntex < 8191) { const RxTex *f = &ra->tex[ra->groundHedge[g] - 1];
                if (f->gen && (hsPx[g] = C3G_Frost(f->gen, f->w, f->h, g == 0 ? 2 : 0)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; *x = *f; _snprintf(x->name, sizeof x->name, "HEDGSN%d", g); x->name[8] = 0; x->gen = hsPx[g]; x->gpu = -1; ra->hedgeSnowTex[g] = ++ra->ntex; } }
            if (g < ra->nground && ra->groundTree[g] && ra->ntex < 8191) { const RxTex *f = &ra->tex[ra->groundTree[g] - 1];
                if (f->gen && (trPx[g] = C3G_Frost(f->gen, f->w, f->h, g == 0)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; *x = *f; _snprintf(x->name, sizeof x->name, "TREESN%d", g); x->name[8] = 0; x->gen = trPx[g]; x->gpu = -1; ra->treeSnowTex[g] = ++ra->ntex; } } } }
    {   static unsigned *fsPx, *tsPx; ra->forestSnowTex = ra->firSnowTex = 0; free(fsPx); free(tsPx); fsPx = tsPx = NULL;   /* FOREST's wall and firs, snow on their tops (C3G_Frost) */
        if (ra->forestTex && ra->ntex < 8191) { const RxTex *f = &ra->tex[ra->forestTex - 1];
            if (f->gen && (fsPx = C3G_Frost(f->gen, f->w, f->h, 0)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; *x = *f; strcpy(x->name, "FORESTSN"); x->gen = fsPx; x->gpu = -1; ra->forestSnowTex = ++ra->ntex; } }
        {   int ng; for (ng = 0; ng < C3_NGROUND && strcmp(k_c3Ground[ng], "FOREST"); ng++) ;
            if (ng < C3_NGROUND && ng < ra->nground && ra->groundTree[ng] && ra->ntex < 8191) { const RxTex *f = &ra->tex[ra->groundTree[ng] - 1];
                if (f->gen && (tsPx = C3G_Frost(f->gen, f->w, f->h, getenv("RR_OLDFIRFROST") ? 0 : 3)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; *x = *f; strcpy(x->name, "FIRSNOW"); x->gen = tsPx; x->gpu = -1; ra->firSnowTex = ++ra->ntex; } 
                {   static unsigned *tfPx; free(tfPx); tfPx = NULL; ra->firFullTex = 0;
                    int fw = 512, fh = 1024; _snprintf(p, sizeof p - 1, "%s\\ground\\FIRFULL.png", hdDir); p[sizeof p - 1] = 0;   /* (a photographic one, Fooocus: analysis\snowfir) */
                    if (hdDir[0] && g_c3GroundTrack == 2) tfPx = C3G_LoadPng(p, fw, fh); if (!tfPx && f->gen) { fw = f->w; fh = f->h; tfPx = C3G_Frost(f->gen, fw, fh, 3); }
                    if (ra->ntex < 8191 && tfPx) { RxTex *x = &ra->tex[ra->ntex]; *x = *f; x->w = fw; x->h = fh; strcpy(x->name, "FIRFULL"); x->gen = tfPx; x->gpu = -1; ra->firFullTex = ++ra->ntex; } }
                {   static unsigned *twPx; free(twPx); twPx = NULL; ra->firWallTex = 0;
                    if (tsPx && ra->forestTex && ra->ntex < 8191 && (twPx = C3G_FirWall(tsPx, NULL, f->w, f->h, 1024)) != NULL) { RxTex *x = &ra->tex[ra->ntex]; *x = ra->tex[ra->forestTex - 1]; strcpy(x->name, "FIRWALL"); x->w = x->h = 1024; x->gen = twPx; x->gpu = -1; ra->firWallTex = ++ra->ntex; } } } } }
    ra->road0 = ra->ntex; ra->nroad = 0;   /* (after GREEN SHRUB's hedge) */
    for (n = 0; n < C3_NROAD && ra->ntex < 8192; n++) { RxTex *x; unsigned *px; int W = 512, H = 512;   /* (the road surfaces: in order - their codes are their places) */
        free(g_c3RoadPx[n]); g_c3RoadPx[n] = NULL;
        _snprintf(p, sizeof p - 1, "%s\\road\\%s.png", hdDir, k_c3Road[n]); p[sizeof p - 1] = 0;
        if (!(px = hdDir[0] ? C3G_LoadPng(p, W, H) : NULL) && (px = !strcmp(k_c3Road[n], "RAINBOW") ? C3G_Rainbow(256) : !strcmp(k_c3Road[n], "TRAM") ? C3G_Road(256, 0) : !strcmp(k_c3Road[n], "SPDBUMP") ? C3G_Road(256, 1) : C3G_Cobble(256)) != NULL) W = H = 256;
        if (!px) break;
        g_c3RoadPx[n] = px; x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x);
        _snprintf(x->name, sizeof x->name, "%.8s", k_c3Road[n]); x->name[8] = 0; x->w = W; x->h = H; x->gen = px; x->gpu = -1;
        ra->nroad++; ra->ntex++; }
    C3_TownArt(ra, hdDir); C3_PropArt(ra, hdDir); C3_RailArt(ra, hdDir); C3_ScrubArt(ra, hdDir);
    {   static unsigned *bkPx; int i; ra->bankTex = ra->bankOf = 0;   /* (user 2026-12-27 "fix 11", a stretched dirt bank: RR_OLDBANK=1 as before) */
        if (g_c3GroundTrack == 4 && hdDir[0] && ra->ntex < 8192 && !getenv("RR_OLDBANK")) {
            if (!bkPx) { _snprintf(p, sizeof p - 1, "%s\\t4\\ground\\BANK.png", hdDir); p[sizeof p - 1] = 0; bkPx = C3G_LoadPng(p, 1024, 1024); }
            for (i = 0; bkPx && i < ra->ntex; i++) if (!strcmp(ra->tex[i].name, "HILL20D")) { ra->bankOf = i + 1; break; }
            if (ra->bankOf) { RxTex *x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x); strcpy(x->name, "BANK"); x->w = x->h = 1024; x->gen = bkPx; x->gpu = -1; ra->bankTex = ++ra->ntex; } } }
    C3_CabinArt(ra, hdDir);   /* (the forest buildings' materials: course3d.h C3_Cabin) */
    {   /* the Pacific Coast Highway's cliffs by level (user, 2026-12-03: "Can you do different Cliff faces ... for each level 3,4,5"): the game's own cliff pictures,
           hd\t5\<name>.png (256 x 512) - level 3 layered sandstone, level 4 streaked rock, level 5 dark weathered rock - two side by side, the second mirrored
           (no seam), as one 512 x 512 picture; course3d.h C3_BuildRange puts them on the CLIFF faces of that level's stretch */
        static const char *const nm[3] = { "t5\\CLIFF6A", "t5\\CLIFFMA", "t2\\ground\\CLIFF" }; static unsigned *lvPx[3], *tallPx[3]; int lv;
        for (lv = 0; lv < 6; lv++) g_c3CliffLvTex[lv] = g_c3CliffLvTall[lv] = 0;
        g_c3FallTex = 0; g_c3SurfTex = 0; g_c3BoardEdge = 0; g_c3Verge = 0;
        if (g_c3GroundTrack == 5 && hdDir[0] && ra->ntex + 2 < 8192 && !getenv("RR_OLDVERGE")) { static unsigned *vgPx[2]; static const char *const vn[2] = { "VERGE", "VERGEF" }; int q; RxTex *t;   /* (the coast's roadside: course3d.h C3_VergeArt) */
            for (q = 0; q < 2; q++) if (!vgPx[q]) { _snprintf(p, sizeof p - 1, "%s\\t5\\ground\\%s.png", hdDir, vn[q]); p[sizeof p - 1] = 0; vgPx[q] = C3G_LoadPng(p, 1024, 2048); }
            if (vgPx[0] && vgPx[1]) { g_c3Verge = ra->ntex + 1; for (q = 0; q < 2; q++) { t = &ra->tex[ra->ntex++]; memset(t, 0, sizeof *t); strcpy(t->name, vn[q]); t->w = 1024; t->h = 2048; t->gen = vgPx[q]; t->gpu = -1; } } }
        if (g_c3GroundTrack == 5 && hdDir[0] && ra->ntex < 8192 && ra->nground > C3_GBOARD && ra->tex[ra->ground0 + C3_GBOARD].w == 1024) { static unsigned *bePx; RxTex *t;   /* (a boardwalk's edge timber: course3d.h C3_BoardStrip) */
            if (!bePx) { _snprintf(p, sizeof p - 1, "%s\\t5\\ground\\BOARDEDGE.png", hdDir); p[sizeof p - 1] = 0; bePx = C3G_LoadPng(p, 2048, 256); }
            if (bePx) { t = &ra->tex[ra->ntex]; memset(t, 0, sizeof *t); strcpy(t->name, "BRDEDGE"); t->w = 2048; t->h = 256; t->gen = bePx; t->gpu = -1; g_c3BoardEdge = ++ra->ntex; } }
        if ((g_c3GroundTrack == 5 || g_c3GroundTrack == 3) && ra->ntex < 8192) { static unsigned *fallPx; int fw = getenv("RR_OLDFALL") ? 64 : 256, fh = fw * 4; unsigned *px = NULL; RxTex *t;
            if (hdDir[0] && fw > 64 && !getenv("RR_FLATFALL")) { _snprintf(p, sizeof p - 1, "%s\\ground\\WFALL.png", hdDir); p[sizeof p - 1] = 0; if ((px = C3G_LoadPng(p, 512, 1024)) != NULL) { fw = 512; fh = 1024; } }   /* (photographed water - user 2026-12-27 "fix 9") */
            if (!px) px = C3G_Waterfall(fw, fh);   /* (the waterfalls' water: course3d.h C3_Waterfalls) */
            if (px) { free(fallPx); fallPx = px; t = &ra->tex[ra->ntex]; memset(t, 0, sizeof *t); _snprintf(t->name, sizeof t->name, "WFALL"); t->w = fw; t->h = fh; t->gen = px; t->gpu = -1; t->key = 1; if (fw > 64) t->alpha = 200;   /* (a little see-through, blended: user 2026-12-13 "make the waterfall abit transparent") */ g_c3SurfTex = ++ra->ntex; if (g_c3GroundTrack == 5) g_c3FallTex = g_c3SurfTex; } }   /* (the Peninsula: its waves alone - course3d.h C3_SurfOff) */
        for (lv = 0; lv < 3 && hdDir[0] && g_c3GroundTrack == 5 && ra->ntex + 2 < 8192; lv++) { unsigned *src, *px, *tp; int x, y, sw = 256; RxTex *t;
            _snprintf(p, sizeof p - 1, "%s\\%s.png", hdDir, nm[lv]); p[sizeof p - 1] = 0;
            if (!(src = C3G_LoadPng(p, 256, 512)) && (src = C3G_LoadPng(p, 512, 512)) != NULL) sw = 512;   /* (level 5: the Sierra's granite, square) */
            if (!src) continue;
            px = (unsigned *)malloc(512 * 512 * 4); tp = (unsigned *)malloc(256 * 512 * 4);
            if (!px || !tp) { free(src); free(px); free(tp); continue; }
            for (y = 0; y < 512; y++) for (x = 0; x < 512; x++) px[y * 512 + x] = sw == 512 ? src[y * 512 + x] : src[y * 256 + (x < 256 ? x : 511 - x)];   /* (square: CLIFF painted on the ground) */
            for (y = 0; y < 512; y++) for (x = 0; x < 256; x++) tp[y * 256 + x] = src[y * sw + x];   /* (tall: in place of the course's own cliff walls, CLIFF3A ... - their shape) */
            free(src); free(lvPx[lv]); lvPx[lv] = px; free(tallPx[lv]); tallPx[lv] = tp;
            t = &ra->tex[ra->ntex]; memset(t, 0, sizeof *t); _snprintf(t->name, sizeof t->name, "CLIFFL%d", lv + 3); t->name[8] = 0; t->w = t->h = 512; t->gen = px; t->gpu = -1;
            g_c3CliffLvTex[lv + 3] = ++ra->ntex;
            t = &ra->tex[ra->ntex]; memset(t, 0, sizeof *t); _snprintf(t->name, sizeof t->name, "CLIFFT%d", lv + 3); t->name[8] = 0; t->w = 256; t->h = 512; t->gen = tp; t->gpu = -1;
            g_c3CliffLvTall[lv + 3] = ++ra->ntex; } }
    return found; }
/* the City set (CITY_SCENERY.md): <cityDir>\FAC<nn>.png (512 x 1024 facades) and SGN<nn>.png (256 x 768 projecting signs) into ra's textures as its generated
   facades (gen0 / ngen) and signs (sign0 / nsign) - the game's urban tracks (world3d.inc W3GenFacades) and the Course Editor (user, 2026-11-20: "for the building
   textures can you show the HD texture instead of the low res one ... i dont need both versions").  The pictures are read once per folder and shared.  Returns ngen */
/* a City facade's storeys (user, 2026-11-30: "the first level windows on this textures dont make any sense on this building ... they should be tall enough for people
   to enter them"): the period of its rows of windows between 0.2 of its height and its shop line - the autocorrelation of two row profiles (mean brightness, and the
   share of texels in the darkest third: windows), the shortest lag nearly as good as the best, the profile that correlates better.  Returns the top of the band of whole
   periods ending at the shop line and starting below its top tenth (v), 0 when no clear period */
static float C3_StoryBand(const unsigned *px, int w, int h, float shopV)
{   int y, x, P, pr, ys = (int)(shopV * h), y0 = (int)(0.20 * h), n = ys - y0, bestP = 0, P0 = (int)(h * 0.035), P1 = (int)(h * 0.28); double bestS = -2;
    double *prof; static int hist[2551];
    if (n < 2 * P0 + 2 || !(prof = (double *)malloc(sizeof(double) * 2 * h))) return 0;
    {   int tot = 0, cut, thr = 0; memset(hist, 0, sizeof hist);
        for (y = y0; y < ys; y++) for (x = 0; x < w; x += 2) { unsigned q = px[y * w + x]; hist[(q & 255) * 3 + ((q >> 8) & 255) * 6 + ((q >> 16) & 255)]++; tot++; }
        for (cut = 0; thr < 2550 && cut + hist[thr] < tot / 3; thr++) cut += hist[thr];
        for (y = 0; y < h; y++) { double s = 0, dk = 0; int c = 0;
            for (x = 0; x < w; x += 2) { unsigned q = px[y * w + x]; int l = (q & 255) * 3 + ((q >> 8) & 255) * 6 + ((q >> 16) & 255); s += l; dk += l < thr; c++; }
            prof[y] = s / c; prof[h + y] = dk / c; } }
    for (pr = 0; pr < 2; pr++) { const double *sg = prof + pr * h + y0; double m = 0, cs[1024], best = -2; int i, bp = 0;
        for (i = 0; i < n; i++) m += sg[i]; m /= n;
        for (P = P0; P <= P1 && P < n - 8 && P < 1024; P++) { double nu = 0, d1 = 0, d2 = 0;
            for (i = 0; i + P < n; i++) { double a = sg[i] - m, b = sg[i + P] - m; nu += a * b; d1 += a * a; d2 += b * b; }
            cs[P] = nu / (sqrt(d1 * d2) + 1e-9); if (cs[P] > best) best = cs[P]; }
        for (P = P0; P <= P1 && P < n - 8 && P < 1024; P++) if (cs[P] >= best - 0.06) { bp = P; break; }
        if (bp && cs[bp] > bestS) { bestS = cs[bp]; bestP = bp; } }
    free(prof);
    if (bestS < 0.45 || !bestP) return 0;
    {   int k = (ys - (int)(0.10 * h)) / bestP; if (k < 1) return 0; return (float)(ys - k * bestP) / h; } }
static int C3_CityArt(RxAssets *ra, const char *cityDir)
{   static unsigned *px[128]; static int pk[128], n = -1; static float sv[128]; static char at[520]; char p[520]; int k, i;
    ra->gen0 = ra->sign0 = ra->ntex; ra->ngen = ra->nsign = 0;
    if (!cityDir || !cityDir[0]) return 0;
    if (n < 0 || strcmp(at, cityDir)) {
        for (i = 0; i < n; i++) free(px[i]); n = 0; strncpy(at, cityDir, sizeof at - 1);
        for (k = 0; k < 128 && n < 128; k++) { int kind = k >= 80, j = kind ? k - 80 : k; unsigned *q;   /* (the facades FAC00 .. 79, then the signs SGN00 .. 47: 32 on the organic shapes, analysis\city3d\signs.py) */
            if (kind && j >= 48) break;
            _snprintf(p, sizeof p - 1, "%s\\%s%02d.png", cityDir, kind ? "SGN" : "FAC", j); p[sizeof p - 1] = 0;
            if (!(q = C3G_LoadPng(p, kind ? 256 : 512, kind ? 768 : 1024))) continue;
            px[n] = q; sv[n] = kind || (q[1] >> 24) != 0xFE ? 0 : C3_StoryBand(q, 512, 1024, (q[1] & 0xff) / 255.0f); pk[n++] = k; } }
    for (i = 0; i < n && ra->ntex < 8192; i++) { int kind = pk[i] >= 80; RxTex *x;
        if (kind && !ra->nsign) ra->sign0 = ra->ntex;
        x = &ra->tex[ra->ntex++]; memset(x, 0, sizeof *x);
        _snprintf(x->name, sizeof x->name, "%s%02d", kind ? "CITYSG" : "CITYFC", kind ? pk[i] - 80 : pk[i]); x->name[8] = 0; x->w = kind ? 256 : 512; x->h = kind ? 768 : 1024; x->gen = px[i]; x->gpu = -1;
        if (kind) { x->key = 1; ra->nsign++; }
        else { x->facade = 1; x->shopV = (px[i][1] >> 24) == 0xFE ? (px[i][1] & 0xff) / 255.0f : 0.8f; x->storyV = sv[i]; ra->ngen++; } }
    if (!ra->nsign) ra->sign0 = ra->ntex;
    return ra->ngen; }
#endif
