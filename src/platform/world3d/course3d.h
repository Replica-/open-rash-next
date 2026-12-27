/* world3d\course3d.h - true-3D course model (analysis\TRUE3D_PROJECT.md M3 / M4): turns the game's road pieces (src\road\road_types.h) into a 3D
 * course - a frame (position, heading) per piece and a triangle mesh of road, shoulders, walls and terrain.  Header-only (static functions); used by
 * the viewer (analysis\rrx\viewer3d.c) and the ddraw shim.
 *
 * The original draws the road pseudo-3D: per segment the lateral slope grows by the curve and the lateral position by the slope (a shear), the height by
 * the hill value.  Here the slope becomes a heading: heading(k) = slope(k) / L radians with a constant segment length L (in the game's lateral units;
 * L / focal length is what the original's near-field perspective fixes, see the tracker), height(k) = sum of hill.  Cross-sections stay as the game has
 * them: lateral / height offsets from the carriageway's centre line in the piece's frame (x right, y up, z forward; left-handed like Direct3D).
 */
#ifndef RR_COURSE3D_H
#define RR_COURSE3D_H
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../../road/road_types.h"
#include "rrx_assets.h"

#define C3_PI 3.14159265358979323846
typedef struct C3Vert { float x, y, z; float u, v; unsigned rgba; float tex; float ox, oy; } C3Vert;   /* tex < 0 = flat colour; rgba = ABGR (little-endian RGBA); ox, oy = billboard offset (0 = fixed geometry) */

typedef struct C3Frame { double x, y, z, heading; } C3Frame;   /* centre line of carriageway A at the start of a piece */

typedef struct C3Bldg { float f[4][3]; float h; int piece; } C3Bldg;   /* a building (C3_Building): its foot corners - front / back at pa, back / front at pb - and height (world3d.inc W3BldgShadows) */

#define C3_NOB 96   /* (was 48: the Sierra's firs solid too filled it, the props after them lost - user note 2026-12-15 at 3221 "all props here are obstacles") */
#define C3_NPERCH 4
typedef struct C3Course {
    int n;                     /* pieces */
    int start, finish;          /* piece index of the start line / finish line (-1) */
    double L;                   /* segment length */
    RoadPiece *piece;           /* n copies (their pointers are not valid: use halfA / halfB) */
    C3Frame *frame;             /* n + 1 frames */
    C3Frame *frameB;            /* n + 1 frames of carriageway B's centre line (= frame outside split stretches; C3_FramesB) */
    const C3Frame *fr;          /* the frames C3_Point uses (frame, or frameB for half B) */
    C3Vert *v; int nv, cap;     /* triangle list */
    int *vpiece, cur;           /* piece of every vertex (C3_Push: cur); C3_Batches keeps the pieces in order within a batch */
    int hide;                   /* C3_BuildRange: 1 + the split-road half left out where it is far from the other one (0 = both; C3_HideHalf) */
    int darkStrip;              /* C3_Strip: this cross-section span is drawn darker (-1 none): the median wedge under the rails at a fork */
    int mergeMask;              /* C3_Strip: these spans (bit i) are road surface drawn as the lanes are (C3_MERGEGAP's inner side) */
    float roll[2][2];           /* how far this piece's road edge (left / right) dips into the gravel beside it, at its near / far end (C3_RoadRoll) */
    int wcap[2];                /* C3_Strip: a P3 wall's open ends on side 0 / 1 (1 at piece k, 2 at k + 1): closed by a wall out across P3 (C3_Shrub, C3_GroundHedge) */
    int skOn, skind[2];         /* C3_BuildRange: skOn = the piece's sides' own kinds (C3_SideKind) in skind[left / right] for C3_Strip / C3_Skirt */
    int skSink;                 /* C3_Skirt: this side's skirt sunk C3_CUTSINK (bit 0 left, 1 right) - an original fork's cut side: under the other road's ground,
                                   filling in where the two cuts don't meet (the roads far apart) */
    int skNo;                   /* C3_Skirt: no skirt on this side (bit 0 left, 1 right) - the inner side of a bfit fork's half (C3_FitInner) */
    RxAssets *skRa;             /* C3_BuildRange: the assets (their CEXT: the sides' kinds) for C3_GroundAt */
    int bldKind;                /* the buildings C3_Building is putting up: 0 a street's (C3_Roadside), 1 / 2 on a terrain side from that band (C3_BandBuildings) */
    int skirts;                 /* C3_BuildRange: build the skirts (C3_Skirt) - only the live stretch round the camera, never the whole course */
    int camOn; double camX, camY, camZ;   /* (the live stretch: where the camera is - C3_Skirt leaves out a far skirt overhead) */
    int skirtCapFrom; double skirtTop;   /* (> 0: from piece skirtCapFrom on, a skirt only where it lies below skirtTop - the live stretch's far part: user, 2026-11-30 Napa "greenish hill terrains have huge holes") */
    int skirtEnd;               /* C3_BuildRange: > 0 = skirts only on the pieces before it (the game's ring: the far part of the one mesh has none, as the course file's had not) */
    int detailEnd;              /* C3_BuildRange: > 0 = small rocks (C3_Rock under 40: pebbles, stones) only on the pieces before it - the live stretch's far part has none (world3d.inc W3Live: the frame rate) */
    int noGround;               /* 1 = no rocks, fallen leaves (Video Options > True 3D detail > Ground detail off: C3_Leaves, C3_DirtRocks) */
    int snapN; double snapP[2], snapU[2]; float snapW[2][3];   /* while a fitted fork's half is built: its inner side's end (row at piece snapP, lateral snapU) put on the
                                                                 point both halves share there (C3_ForkMid) */
    unsigned char *bdead;       /* per piece: 1 = carriageway B has already rejoined A (its real end is earlier than A's: C3_BTail); not built */
    unsigned char *bfit;        /* per piece: 1 = a fork whose B was made to come back beside A (the Course Editor's: C3_FramesB fit) - not pushed apart (C3_PushB): the
                                   two halves share the ground, each ending at the line half way between them (C3_InnerClamp) */
    int *pairA, *pairB;         /* per piece: the A piece beside B piece k / the B piece beside A piece k (they drift apart when B is shorter: C3_FramesB) */
    int soft;                   /* forks on, the original's way (C3_SoftFrames): hide = 1 + the carriageway the camera is not on, built round the camera each frame */
    unsigned char *other;       /* soft: per piece, 1 = that other carriageway is built (the game's view has the split there and it is near) */
    const C3Frame *tintFr;      /* test: geometry built in these frames is tinted red (C3_Push) */
    int obH;                    /* C3_BuildRange: the carriageway being built is B (no obstacles recorded) */
    int camK;                   /* soft: the camera's piece (C3_SoftFrames) */
    C3Bldg *bldg; int nbldg, capBldg, recBldg;   /* the buildings in piece order (recorded by C3_Build only: recBldg) */
    float (*lw)[8][4];          /* per piece: up to eight lights lit at night - world x, y, z of the ground under it, its height above that (> 0 a lamp: a light and a halo; < 0 a
                                   railing light: a small halo only; 0 none) (C3_Lamp; world3d.inc W3Lamps) */
    float (*sw)[2][2];          /* per piece / side (0 left, 1 right): a beach wall's road face, lateral at k and at k + 1 (0 0 none) - a barrier the player is held off, gaps and all
                                   (C3_BeachWall; world3d.inc RR_CliffLimits; user note 2026-12-14 Pacific Highway 3212 "these walls should act like fences or safety barriers and
                                   keep the player out of the beach. that should apply for the entire map") */
    float (*pc)[C3_NPERCH][3]; unsigned char *npc;   /* per piece: where a gull may sit on the beach - piece position, lateral, height (C3_Perch; world3d.inc W3Birds) */
    float (*ob)[C3_NOB][5]; unsigned char *nob;   /* (ob [4]: its carriageway - 0 A (or the one road), 1 a fork's B: C3_Obst) */ int obN; float (*lp)[2][4]; unsigned char *ntr;   /* ntr: per piece, its REDWOOD trees (weather.inc WxLeaves: the leaves falling round the camera); lp: per piece / side, a traffic light post: [0] 0 none / +1 facing traffic going up the road / -1 coming down it, piece position, lateral, the head's foot (C3_JunctionPost; world3d.inc W3Signals) */   /* per piece of carriageway A: the solid things the game knocks the player off at (REDWOOD's trunks, boulders, stumps,
                                                                 a RAIL FENCE's posts) - piece position, lateral, radius; refilled whenever the piece is built (C3_Obst; world3d.inc RR_ObstacleAt) */
} C3Course;

/* ---- frames ---- */
static void C3_Frames(C3Course *c)
{
    int k; double slope = 0, x = 0, y = 0, z = 0;
    c->frame = (C3Frame *)realloc(c->frame, sizeof(C3Frame) * (c->n + 1));
    for (k = 0; k <= c->n; k++) {
        const RoadSection *a = &c->piece[k < c->n ? k : c->n - 1].halfA;
        double th;
        slope += a->curve;                      /* slope(k) = sum of curve up to and including piece k (rr_RoadProjectSegments order) */
        th = slope / c->L;
        c->frame[k].x = x; c->frame[k].y = y; c->frame[k].z = z; c->frame[k].heading = th;
        x += c->L * sin(th); z += c->L * cos(th);
        y += k < c->n ? a->hill : 0;
    }
}

/* point (lateral u, height h) in frames fr at piece position p (fractional piece index) */
/* a heading's sine and cosine, the last ones kept (2026-12-25: a piece's thousands of corners lie at a few places along it, its ends mostly - the same sines again and again were a tenth of a race's
   load); the very numbers sin / cos give.  The game's thread only.  Test switch RR_NOTRIGKEEP=1 */
typedef struct C3Trig { double th, s, c; int ok; } C3Trig;
static const C3Trig *C3_TrigOf(double th)
{
    static C3Trig T[64]; static int no = -1; union { double d; unsigned u[2]; } b; C3Trig *t; if (no < 0) no = getenv("RR_NOTRIGKEEP") != NULL;
    b.d = th; b.u[0] ^= b.u[1]; b.u[0] ^= b.u[0] >> 16; t = &T[(b.u[0] ^ (b.u[0] >> 7)) & 63];
    if (!t->ok || t->th != th || no) { t->th = th; t->s = sin(th); t->c = cos(th); t->ok = 1; }
    return t;
}
static void C3_PointF(const C3Course *c, const C3Frame *fr, double p, double u, double h, float *out)
{
    int k = (int)floor(p); double f, th, x, y, z; const C3Trig *t;
    if (k < 0) k = 0;
    if (k >= c->n) k = c->n - 1;
    f = p - k;
    th = fr[k].heading + (fr[k + 1].heading - fr[k].heading) * f;
    x = fr[k].x + (fr[k + 1].x - fr[k].x) * f;
    y = fr[k].y + (fr[k + 1].y - fr[k].y) * f;
    z = fr[k].z + (fr[k + 1].z - fr[k].z) * f;
    t = C3_TrigOf(th); out[0] = (float)(x + u * t->c); out[1] = (float)(y + h); out[2] = (float)(z - u * t->s);
}
static void C3_Point(const C3Course *c, double p, double u, double h, float *out)
{
    int j; for (j = 0; j < c->snapN; j++) if (p == c->snapP[j] && u == c->snapU[j]) { out[0] = c->snapW[j][0]; out[1] = c->snapW[j][1]; out[2] = c->snapW[j][2]; return; }   /* (C3_ForkMid) */
    C3_PointF(c, c->fr ? c->fr : c->frame, p, u, h, out);
}

/* carriageway B of the split stretches as a road of its own.  The original's view builder (rr_RoadProjectSegments) starts B from A's projection state +
   splitX (lateral) / splitSlope (slope) and then advances each half with its own curve; the data keeps splitSlope(k) = slope_B(k) - slope_A(k) and splitX
   its running sum - in the original's shear space, where B is splitX units beside A (up to 1.6 million on Sierra: B turns a whole loop more than A).
   Here B's heading is (slope_A + splitSlope) / L, its path integrated from that, its height from its own hills.  At the join (the first single piece
   after the stretch, where the original simply puts B back on A) B has to meet A, but B's own curves end it far away (Sierra: 300 000 units over a
   417 000-unit stretch) - so the correction is a bend, not a shift (a shift would skew every cross-section against the path): the end heading error is
   spread linearly, then c1 sin(pi t) + c2 sin(2 pi t) (zero at both ends) is added to the heading, c1 / c2 solved (Gauss-Newton) so that the path ends
   on A; of the whole-turn choices (B keeps its extra loop or not) the one that needs the smaller bend.  The height error is spread linearly */
enum { C3_NB = 6 };   /* bend terms sin(j pi t), j = 1 .. C3_NB */
static double C3_Bend(const double *cb, double t) { int j; double s = 0; for (j = 0; j < C3_NB; j++) s += cb[j] * sin((j + 1) * C3_PI * t); return s; }
/* hardware mode only (user decision 2026-11-08): B is ONE precomputed path that joins A naturally - it differs from the game's view of B (software
   follows B's own curves and simply puts B back on A at the join).  Every correction (heading spread, bend, residual position) is weighted by the smooth
   step S(t) = t^2 (3 - 2t) of the whole stretch: zero turn added at the fork (B leaves on its own curves - Sierra: to the right), none at the join
   (B arrives along A), the most in the middle where A is out of view.  W = the bend's argument (also S: the bend adds no curvature step at the ends) */
static double C3_S(double t, int n) { (void)n; if (t < 0) t = 0; if (t > 1) t = 1; return t * t * (3 - 2 * t); }
static double C3_W(double t, int n) { return C3_S(t, n); }
static void C3_PathB(const C3Course *c, int ks, int kj, const double *h0, const double *cb, double x0, double z0, double *ox, double *oz)
{
    int k; double x = x0, z = z0, n = kj - ks;
    for (k = ks; k < kj; k++) { double h = h0[k - ks] + C3_Bend(cb, C3_W((k - ks + 0.5) / n, kj - ks)); x += c->L * sin(h); z += c->L * cos(h); }
    *ox = x; *oz = z;
}
/* the bend cb that ends the path at (tx, tz): minimum-norm Gauss-Newton steps (2 equations, C3_NB unknowns) with a backtracking line search; returns the miss */
static double C3_SolveB(const C3Course *c, int ks, int kj, const double *h0, double x0, double z0, double tx, double tz, double *cb)
{
    int it, j; double x, z, e;
    for (j = 0; j < C3_NB; j++) cb[j] = 0;
    C3_PathB(c, ks, kj, h0, cb, x0, z0, &x, &z); e = sqrt((tx - x) * (tx - x) + (tz - z) * (tz - z));
    for (it = 0; it < 300 && e > 0.5; it++) {
        double J[2][C3_NB], rx = tx - x, rz = tz - z, A[3] = { 0, 0, 0 }, det, y0, y1, d[C3_NB], step = 1, eps = 1e-5, t[C3_NB];
        for (j = 0; j < C3_NB; j++) { double x1, z1; memcpy(t, cb, sizeof t); t[j] += eps; C3_PathB(c, ks, kj, h0, t, x0, z0, &x1, &z1); J[0][j] = (x1 - x) / eps; J[1][j] = (z1 - z) / eps; }
        for (j = 0; j < C3_NB; j++) { A[0] += J[0][j] * J[0][j]; A[1] += J[0][j] * J[1][j]; A[2] += J[1][j] * J[1][j]; }   /* J J^T */
        det = A[0] * A[2] - A[1] * A[1];
        if (fabs(det) < 1e-12) break;
        y0 = (A[2] * rx - A[1] * rz) / det; y1 = (-A[1] * rx + A[0] * rz) / det;
        for (j = 0; j < C3_NB; j++) d[j] = J[0][j] * y0 + J[1][j] * y1;   /* J^T (J J^T)^-1 r */
        for (; step > 1e-4; step *= 0.5) {   /* the map is far from linear: take the step only as far as it helps */
            double x1, z1, e1;
            for (j = 0; j < C3_NB; j++) t[j] = cb[j] + d[j] * step;
            C3_PathB(c, ks, kj, h0, t, x0, z0, &x1, &z1); e1 = sqrt((tx - x1) * (tx - x1) + (tz - z1) * (tz - z1));
            if (e1 < e) { memcpy(cb, t, sizeof t); x = x1; z = z1; e = e1; break; }
        }
        if (step <= 1e-4) break;
    }
    return e;
}
/* B's real length.  The course file pairs B with A piece by piece over A's split stretch, but in the game B is a road of its own and can be shorter
   (Sierra: 20 pieces, Peninsula: 16) or longer (Pacific Highway: 20 - not in the file at all).  Where B is shorter, the file's last B entries just repeat
   B's last values (the extractor's B cursor had run out): a run of identical curve / hill ending at the join.  Returns the pieces of that tail beyond
   B's real end (run - 1: its first piece is still a real one; 0 when there is no run) */
static int C3_BTail(const C3Course *c, int ks, int kj)
{
    int j = kj - 1, run;
    const RoadSection *e = &c->piece[kj - 1].halfB;
    while (j > ks && c->piece[j - 1].halfB.curve == e->curve && c->piece[j - 1].halfB.hill == e->hill) j--;
    run = kj - j;
    if (run < 3 || run > (kj - ks) / 4) return 0;
    return run - 1;
}
/* near the fork and the join B leaves / meets A so gradually that B's inner rail (at its left outer edge) stands on A's (at A's right outer edge) - one
   rail instead of software's two, side by side with the dark wedge between.  B is pushed outwards along A's right vector there: by what it needs to keep
   its outer edge C3_RAILGAP right of A's (the gap ramping up from 0 over C3_RAILRAMP pieces from the fork, and down to the join), the push faded out over
   C3_PUSHFADE pieces beyond (A is out of view there, C3_HideHalf) */
static int g_c3ObstBeach;   /* (1 while people's things on a beach are laid: C3_Obst, C3_BeachFloor) */
static int g_c3GroundTrack;   /* (the course's track, 1..5 - set by world3d.inc / the editor; ground_art.h's pictures, the City's forks and skyscrapers) */
static int g_c3OldFall = -1;   /* (RR_OLDFALL=1: the fall as before 2026-12-13 - a flat sheet down the sloping face, a straight curtain into the sea) */
static int g_c3FallTex;   /* falling water (ground_art.h C3G_Waterfall; tex index + 1; 0 none) - the Pacific Coast Highway's waterfalls (C3_Waterfalls) */
static int g_c3CliffLvTall[6];   /* the same rock, 256 x 512: in place of the course's own cliff walls (CLIFF3A / 3B, CLIFF6A / 6B, CLIFFMA / MB) in level n's stretch */
static int g_c3CliffLvTex[6];   /* the CLIFF face of level n's stretch (tex index + 1; 0: CLIFF's own) - the Pacific Coast Highway's levels 3 .. 5 (ground_art.h C3_GroundArt, C3_BuildRange) */
#define C3_FORKCITY 4880.0   /* (and The Peninsula / Napa: 9000 - user notes 2026-11-30 "separate these completely please the two forks") */
#define C3_FORKFAR 9000.0   /* (the City: its forks' roads this much further apart in the middle - user note 2026-11-29 "Separate these fork paths mroe please they are way too close") */
#define C3_SEPK 24   /* pieces after the fork / before the join where both carriageways are shown (C3_NearForkJoin) */
#define C3_RAILGAP 120.0
#define C3_RAILRAMP 4
#define C3_PUSHFADE 40
#define C3_PUSHEASE 80   /* (the Pacific Coast Highway: C3_PushB's room between the forks grown over this many pieces from each end) */
static void C3_PushB(C3Course *c, int ks, int kb, int tail, int midOnly)   /* (midOnly: a fork fitted in its own bends - its ends left as they are) */
{
    int n = kb - ks, i, j; double *need, *push;
    if (n < 4 || !(need = (double *)calloc(n + 1, sizeof(double)))) return;
    if (!(push = (double *)calloc(n + 1, sizeof(double)))) { free(need); return; }
    for (i = 0; i <= n; i++) {
        int k = ks + i, ka = k + (i > n / 2 ? tail : 0);   /* (the A piece beside it: C3_FramesB's pairing) */
        double th, d, gap, ramp;
        if (ka > c->n || k >= c->n) continue;   /* (all along: B's made-up path swung back across A before the join - Pacific Highway 1540 .. 1640, user note 2026-11-29 "change the
                                                   overlapping fork here please, make it so its not overlapping. fix all overlapping forks please throughout the game"; it was only within C3_SEPK of the ends) */
        th = c->frame[ka].heading;
        d = (c->frameB[k].x - c->frame[ka].x) * cos(th) - (c->frameB[k].z - c->frame[ka].z) * sin(th);   /* B's centre right of A's */
        ramp = i < n / 2 ? (double)i / C3_RAILRAMP : (double)(n - i) / C3_RAILRAMP; if (ramp > 1) ramp = 1;
        gap = C3_RAILGAP * ramp;
        if (midOnly && !(i > C3_SEPK && i < n - C3_SEPK)) continue;
        if (g_c3GroundTrack == 5) {   /* (the Pacific Coast Highway: the middle's room grown over C3_PUSHEASE pieces from the fork and shrunk to the join, not put in at once at
                                        C3_SEPK - a B with A's own bends (the second fork) swung 6000 out and back within ~40 pieces, the camera with it while the game
                                        pushed the bike for a straight road - user, 2026-12-11 "on the second fork ... the camera doesnt move in an expected way") */
            double t = (i < n - i ? i : n - i) / (double)C3_PUSHEASE; if (t > 1) t = 1;
            gap += (500 + C3_FORKCITY) * t * t * (3 - 2 * t);
        } else
        if (i > C3_SEPK && i < n - C3_SEPK) gap = C3_RAILGAP + 500 + (g_c3GroundTrack == 1 ? C3_FORKCITY : g_c3GroundTrack == 3 || g_c3GroundTrack == 4 ? C3_FORKFAR : 0);   /* (the middle: well clear - two verges and a little ground between;
                                                                     the Pacific Coast Highway too - user note 2026-12-03 piece 1564 "can you seperate the forks here please distance them apart") */
        need[i] = (c->piece[ka].halfA.outerR + gap) - (d + c->piece[k].halfB.outerL);
        if (need[i] < 0) need[i] = 0;
        if (need[i] > 12000) need[i] = 0;   /* (B far off on A's other side: a road of its own there, not pushed back across) */
    }
    for (i = 0; i <= n; i++) {   /* push(i) = max over j of need(j) faded by the distance |i - j| (smooth step) */
        double best = 0;
        for (j = i - C3_PUSHFADE; j <= i + C3_PUSHFADE; j++) { double f, t; if (j < 0 || j > n || need[j] <= 0) continue; t = 1.0 - fabs((double)(i - j)) / C3_PUSHFADE; f = t * t * (3 - 2 * t); if (need[j] * f > best) best = need[j] * f; }
        if (midOnly) { double e = (i < n - i ? i : n - i) / (double)(2 * C3_SEPK); if (e > 1) e = 1; best *= e * e * (3 - 2 * e); }   /* (a fitted fork: nothing at its ends - they meet A) */
        else if (g_c3GroundTrack == 5) { double e = (i < n - i ? i : n - i) / (double)(C3_SEPK * 2);if (e > 1) e = 1; best *= e * e * (3 - 2 * e); }   /* (the Pacific Coast Highway: eased in from the fork
                                                                     and out to the join - the middle's push faded back to the first piece put a kink there, user note 2026-12-03 piece 3056 "can you
                                                                     make this fork split more smoother please") */
        push[i] = best;
    }
    for (i = 1; i < n; i++) {   /* (B's first / last frame stay A's / the join) */
        int k = ks + i, ka = k + (i > n / 2 ? tail : 0); double th;
        if (ka > c->n) continue;
        th = g_c3GroundTrack == 5 ? c->frameB[k].heading : c->frame[ka].heading;   /* (the Pacific Coast Highway: pushed square to B itself - square to A, A's S-bend at 3030..3070
                                                                      was drawn into B, swinging it the other way from its own curves) */
        c->frameB[k].x += push[i] * cos(th); c->frameB[k].z -= push[i] * sin(th);
    }
    free(need); free(push);
}

static int C3_FitAll(const C3Course *c, int ks, int kj)   /* B over all of ks .. kj - 1 comes back beside A at the join, in its own bends (the fit test of C3_FramesB) */
{
    int k; double vx = 0, vz = 0, x0, z0, tx, tz, r0, rot, sl; float p0[3];
    if (kj - ks <= 50) return 0;
    C3_PointF(c, c->frame, ks, c->piece[ks].splitX, 0, p0); x0 = p0[0]; z0 = p0[2]; tx = c->frame[kj].x - x0; tz = c->frame[kj].z - z0;
    for (k = ks; k < kj; k++) { double h = c->frame[k].heading + c->piece[k].splitSlope / c->L; vx += c->L * sin(h); vz += c->L * cos(h); }
    r0 = c->frame[kj].heading - (c->frame[kj - 1].heading + c->piece[kj - 1].splitSlope / c->L); r0 -= floor(r0 / (2 * C3_PI) + 0.5) * 2 * C3_PI;
    rot = atan2(tx, tz) - atan2(vx, vz); rot -= floor(rot / (2 * C3_PI) + 0.5) * 2 * C3_PI;
    sl = vx * vx + vz * vz > 1 ? sqrt((tx * tx + tz * tz) / (vx * vx + vz * vz)) : 0;
    return fabs(r0) < 0.05 && fabs(rot) < 0.05 && sl > 0.995 && sl < 1.06;
}
/* a fork's join approached gently (user note 2026-12-08, Pacific Highway 1691: "its meant to be a smooth gradual join back in to the road. this seems like to be a huge
   angle"): B's last pieces (up to half of it, at most 320) measured against A - along A (the nearest point of its centre line) and across it.  Where B closes on A
   steeply over its last 40 pieces (more than 90 units a piece, ~8 degrees; Pacific Highway 1700: ~200, Sierra's fitted joins: not touched), its distance from A from
   the latest piece that leaves it 55 units a piece on average is a cubic ease - its slope there, level beside A at the join - B's points moved across A only (their
   progress along A and their heights kept), its headings from the new points.  Test switch RR_NOJOINEASE=1 */
static void C3_ProjA(const C3Course *c, double x, double z, int hint, double *s, double *d)   /* (x, z) against A's centre line near piece hint: along (fractional piece), across */
{   int j, jb = hint; double bd = 1e30, dx, dz, sn, cs, l;
    for (j = hint - 150; j <= hint + 150; j++) { int q = j < 0 ? 0 : j > c->n ? c->n : j; dx = x - c->frame[q].x; dz = z - c->frame[q].z; if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; jb = q; } }
    if (jb >= c->n) jb = c->n - 1;
    sn = sin(c->frame[jb].heading); cs = cos(c->frame[jb].heading); dx = x - c->frame[jb].x; dz = z - c->frame[jb].z; l = dx * sn + dz * cs;
    if (l < 0 && jb > 0) { jb--; sn = sin(c->frame[jb].heading); cs = cos(c->frame[jb].heading); dx = x - c->frame[jb].x; dz = z - c->frame[jb].z; l = dx * sn + dz * cs; }
    if (l < 0) l = 0; if (l > c->L) l = c->L;
    *s = jb + l / c->L; *d = dx * cs - dz * sn; }
#define C3_JOINREF 20.0   /* (C3_JoinEase: A's centre line smoothed over this many pieces (Gaussian sigma) - the directions B's distance from A is taken along */
#define C3_JOINNEAR 1500.0
#define C3_JOINFAR 5000.0
static void C3_JoinEase(C3Course *c, int ks, int kb, int kj)
{
    enum { MAXW = 320, RW = 3 * (int)C3_JOINREF }; static double s_[MAXW + 1], d_[MAXW + 1], ox[MAXW + 1], oz[MAXW + 1], rx[MAXW + 2 * 150 + 2], rz[MAXW + 2 * 150 + 2];
    C3Frame *b = c->frameB; int i, j, w, i0, k0, N, q0, q1, nq, bad = 0; double steep = 0, d0, sl, r, gw[RW + 1];
    {   static int off = -1; if (off < 0) off = getenv("RR_NOJOINEASE") != NULL; if (off) return; }
    w = (kb - ks) / 2; if (w > MAXW) w = MAXW;
    if (w < 60 || kb > c->n) return;
    k0 = kb - w;
    for (i = 0; i <= w; i++) C3_ProjA(c, b[k0 + i].x, b[k0 + i].z, k0 + i + (kj - kb), &s_[i], &d_[i]);
    for (i = w - 40; i < w; i++) if (fabs(d_[i + 1] - d_[i]) > steep) steep = fabs(d_[i + 1] - d_[i]);
    if (steep <= 90) return;
    /* the reference: A's centre line from piece q0 to the join, smoothed (its bends spread - B is laid across it up to ~20000 out: across A's own centre line,
       whose bends are as tight as ~8800, its points folded over: Pacific Highway fork 2 at 3241..3300, pieces 117 .. 11300 long, turns of 1.4 rad - user, 2026-12-09
       "do the same for the 2nd join").  B's distance from A: from A's own point at B's place along the reference, across the reference's direction - A's bends are in
       A's points, the folding is gone with the reference's straighter normals, and at the join B is on A's point, level with it */
    q0 = k0 + (kj - kb) - 150; if (q0 < 0) q0 = 0; q1 = kj; nq = q1 - q0;
    if (nq < 10 || nq > MAXW + 2 * 150) return;
    for (j = 0; j <= RW; j++) gw[j] = exp(-0.5 * j * j / (C3_JOINREF * C3_JOINREF));
    for (i = 0; i <= nq; i++) { int q = q0 + i; double sx = 0, sz = 0, sw = 0;
        for (j = -RW; j <= RW; j++) { int qq = q + j; if (qq < 0) qq = 0; if (qq > c->n) qq = c->n; sx += gw[j < 0 ? -j : j] * c->frame[qq].x; sz += gw[j < 0 ? -j : j] * c->frame[qq].z; sw += gw[j < 0 ? -j : j]; }
        rx[i] = sx / sw; rz[i] = sz / sw; }
    for (i = 0; i <= w; i++) {   /* B against the reference: along (fractional reference point), across (right +) */
        double px = b[k0 + i].x, pz = b[k0 + i].z, bd = 1e30, fx, fz, l, ln; int jb = 0;
        for (j = 0; j <= nq; j++) { double dx = px - rx[j], dz = pz - rz[j]; if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; jb = j; } }
        if (jb >= nq) jb = nq - 1;
        fx = rx[jb + 1] - rx[jb]; fz = rz[jb + 1] - rz[jb]; ln = sqrt(fx * fx + fz * fz); if (ln < 1) ln = 1; fx /= ln; fz /= ln;
        l = (px - rx[jb]) * fx + (pz - rz[jb]) * fz;
        if (l < 0 && jb > 0) { jb--; fx = rx[jb + 1] - rx[jb]; fz = rz[jb + 1] - rz[jb]; ln = sqrt(fx * fx + fz * fz); if (ln < 1) ln = 1; fx /= ln; fz /= ln; l = (px - rx[jb]) * fx + (pz - rz[jb]) * fz; }
        if (l < 0) l = 0; if (l > ln) l = ln;
        {   const C3Frame *a0 = &c->frame[q0 + jb], *a1 = &c->frame[q0 + jb + 1]; double ax = a0->x + (a1->x - a0->x) * l / ln, az = a0->z + (a1->z - a0->z) * l / ln;   /* (A's point there) */
            s_[i] = jb + l / ln; d_[i] = (px - ax) * fz - (pz - az) * fx; } }
    for (i0 = w - 10; i0 > 0; i0--) if (fabs(d_[i0]) / (w - i0) > 55) break;   /* (back from the join into the steep stretch ...) */
    for (; i0 > 0; i0--) if (fabs(d_[i0]) / (w - i0) <= 55) break;              /* (... and on back to where 55 a piece would do) */
    for (j = i0; j < w && s_[j + 1] > s_[j]; j++) {}                             /* (B going on along the reference all the way: else its points are not sound) */
    N = w - i0; d0 = d_[i0]; sl = d_[i0 + 1] - d_[i0];
    r = fabs(d0) > 1 ? sl * N / d0 : 0; if (r < -2.5) r = -2.5; if (r > 0.5) r = 0.5;   /* (no overshoot past A, no swing out first) */
    if (getenv("RR_JOINLOG")) LOG("joinease %d..%d (join %d): steep %.0f, from %d: %.0f across, slope %.0f (r %.2f), over %d pieces%s", ks, kb, kj, steep, k0 + i0, d0, sl, r, N, j < w ? " - not along: left" : "");   /* (test switch RR_JOINLOG=1) */
    if (N < 4 || j < w) return;
    for (i = 0; i <= w; i++) { ox[i] = b[k0 + i].x; oz[i] = b[k0 + i].z; }
    {   /* (far out B follows the reference - A's own bends, as tight as ~8800, folded B on their inside: fork 2 at 3253 - and A's points only as it closes in: at a
           distance under C3_JOINNEAR fully, over C3_JOINFAR not at all; on the reference, A's own distance from it smoothed over ~8 of B's pieces) */
        static double aa[MAXW + 1], as[MAXW + 1];
        for (i = i0; i <= w; i++) { int q = (int)floor(s_[i]); double f, fx, fz, ln; const C3Frame *a0, *a1;
            if (q >= nq) q = nq - 1; f = s_[i] - q; a0 = &c->frame[q0 + q]; a1 = &c->frame[q0 + q + 1];
            fx = rx[q + 1] - rx[q]; fz = rz[q + 1] - rz[q]; ln = sqrt(fx * fx + fz * fz); if (ln < 1) ln = 1; fx /= ln; fz /= ln;
            aa[i] = (a0->x + (a1->x - a0->x) * f - (rx[q] + (rx[q + 1] - rx[q]) * f)) * fz - (a0->z + (a1->z - a0->z) * f - (rz[q] + (rz[q + 1] - rz[q]) * f)) * fx; }
        for (i = i0; i <= w; i++) { double sx = 0, sw = 0; for (j = -24; j <= 24; j++) { int ii = i + j < i0 ? i0 : i + j > w ? w : i + j; double g = exp(-0.5 * j * j / 64.0); sx += g * aa[ii]; sw += g; } as[i] = sx / sw; }
        for (i = i0 + 1; i < w; i++) { double t = (double)(i - i0) / N, h00 = 2 * t * t * t - 3 * t * t + 1, h10 = t * t * t - 2 * t * t + t, want = d0 * (h00 + r * h10), f, fx, fz, ln, g, ax, az, px, pz;
            int q = (int)floor(s_[i]); const C3Frame *a0, *a1;
            if (q >= nq) q = nq - 1; f = s_[i] - q; a0 = &c->frame[q0 + q]; a1 = &c->frame[q0 + q + 1];
            fx = rx[q + 1] - rx[q]; fz = rz[q + 1] - rz[q]; ln = sqrt(fx * fx + fz * fz); if (ln < 1) ln = 1; fx /= ln; fz /= ln;
            ax = a0->x + (a1->x - a0->x) * f + want * fz; az = a0->z + (a1->z - a0->z) * f - want * fx;   /* (on A's point) */
            {   double e = 1 - (i - i0) / 20.0, wr; if (e < 0) e = 0; e = e * e * (3 - 2 * e);   /* (A's own distance at the start, faded into the smoothed one: no step there) */
                wr = want + as[i] + (aa[i0] - as[i0]) * e;
                px = rx[q] + (rx[q + 1] - rx[q]) * f + wr * fz; pz = rz[q] + (rz[q + 1] - rz[q]) * f - wr * fx; }   /* (on the reference) */
            g = (C3_JOINFAR - fabs(want)) / (C3_JOINFAR - C3_JOINNEAR); if (g < 0) g = 0; if (g > 1) g = 1; g = g * g * (3 - 2 * g);
            b[k0 + i].x = px + (ax - px) * g; b[k0 + i].z = pz + (az - pz) * g; } }
    for (i = i0; i < w && !bad; i++) {   /* (the result checked: pieces 0.6 .. 1.5 long, turns under 0.12 - else B as it was) */
        double l1 = sqrt((b[k0 + i + 1].x - b[k0 + i].x) * (b[k0 + i + 1].x - b[k0 + i].x) + (b[k0 + i + 1].z - b[k0 + i].z) * (b[k0 + i + 1].z - b[k0 + i].z)), t;
        if (l1 < 0.6 * c->L || l1 > 1.5 * c->L) bad = 1;
        if (i > i0) { t = atan2(b[k0 + i + 1].x - b[k0 + i].x, b[k0 + i + 1].z - b[k0 + i].z) - atan2(b[k0 + i].x - b[k0 + i - 1].x, b[k0 + i].z - b[k0 + i - 1].z); t -= floor(t / (2 * C3_PI) + 0.5) * 2 * C3_PI; if (fabs(t) > 0.12) bad = 2; }
        if (bad && getenv("RR_JOINLOG")) LOG("joinease: piece %d len %.0f", k0 + i, l1); }
    if (bad) { if (getenv("RR_JOINLOG")) LOG("joinease %d..%d: result %s - left", ks, kb, bad == 1 ? "stretched" : "kinked"); for (i = 0; i <= w; i++) { b[k0 + i].x = ox[i]; b[k0 + i].z = oz[i]; } return; }
    for (i = i0; i < w; i++) { C3Frame *f = &b[k0 + i]; double th = atan2(b[k0 + i + 1].x - f->x, b[k0 + i + 1].z - f->z);
        th += floor((f->heading - th) / (2 * C3_PI) + 0.5) * 2 * C3_PI; f->heading = th; }
}
/* B's path made smooth, last of C3_FramesB (user, 2026-12-08, Pacific Highway fork B: "smoothen out the angles for each piece ... until you arrive at the join",
   1455 / 1456, 1560 .. 1562, 1593 .. 1595): C3_PushB, the end spread and C3_JoinEase move B's points but not its headings - its rows stood up to 0.35 rad
   across its real way (pieces drawn as skewed wedges) and its pieces were 540 .. 1250 long.  B's points get a light Gaussian smoothing (C3_BSMOOTH pieces,
   none at either end - each eased in over C3_BSMOOTHEND), then each heading is its point's own direction (the chord through its neighbours).  RR_NOSMOOTHB=1 off */
#define C3_BSMOOTH 3.0
#define C3_BSMOOTHEND 10
static void C3_SmoothB(C3Course *c, int ks, int kb)
{
    enum { R = 10 }; C3Frame *b = c->frameB; int n = kb - ks, i, j; double *px, *pz, w[R + 1];
    {   static int off = -1; if (off < 0) off = getenv("RR_NOSMOOTHB") != NULL; if (off) return; }
    if (n < 2 * C3_BSMOOTHEND + 4 || !(px = (double *)malloc(sizeof(double) * 2 * (n + 1)))) return;
    pz = px + n + 1;
    for (j = 0; j <= R; j++) w[j] = exp(-0.5 * j * j / (C3_BSMOOTH * C3_BSMOOTH));
    for (i = 0; i <= n; i++) { px[i] = b[ks + i].x; pz[i] = b[ks + i].z; }
    for (i = 1; i < n; i++) { double sx = 0, sz = 0, sw = 0, e = (i < n - i ? i : n - i) / (double)C3_BSMOOTHEND; int r = i < n - i ? i : n - i;   /* (r: the window kept inside B) */
        if (r > R) r = R; if (e > 1) e = 1; e = e * e * (3 - 2 * e);
        for (j = -r; j <= r; j++) { sx += w[j < 0 ? -j : j] * px[i + j]; sz += w[j < 0 ? -j : j] * pz[i + j]; sw += w[j < 0 ? -j : j]; }
        b[ks + i].x = px[i] + (sx / sw - px[i]) * e; b[ks + i].z = pz[i] + (sz / sw - pz[i]) * e; }
    for (i = 1; i < n; i++) { C3Frame *f = &b[ks + i]; double th = atan2(b[ks + i + 1].x - b[ks + i - 1].x, b[ks + i + 1].z - b[ks + i - 1].z), e = (i < n - i ? i : n - i) / 4.0;
        th += floor((f->heading - th) / (2 * C3_PI) + 0.5) * 2 * C3_PI;
        if (e > 1) e = 1;   /* (the first / last few: eased from the ends' own headings, which stay A's) */
        f->heading += (th - f->heading) * e; }
    free(px);
}
/* B's turn off A made one smooth curve (user note 2026-12-17 City 2987 B "smoothen this road turn please"): C3_SmoothB leaves B's first C3_BSMOOTHEND pieces nearly as
   they were, and there B swung out and back - its distance from A grew 36, 114, 186, 202, 171, 135, 122 a piece (right 0.18 rad, then left 0.16, an S at the split).
   Where its distance from A over the first C3_SPLITEASE pieces bends both ways, it is replaced by one Hermite curve from the split (B along A) to piece C3_SPLITEASE
   (its distance and slope there); along A as it was, headings each point's chord.  A B that bends one way only is left as it is.  RR_OLDSPLITEASE=1 as before */
#define C3_SPLITEASE 16
static void C3_SplitEase(C3Course *c, int ks, int kb)
{
    enum { M = C3_SPLITEASE }; C3Frame *b = c->frameB; double off[M + 2], al[M + 2], nw[M + 1], sM; int i, sg = 0, flip = 0;
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDSPLITEASE") != NULL; if (old) return; }
    if (kb - ks < 3 * M) return;
    for (i = 0; i <= M + 1; i++) { const C3Frame *a = &c->frame[ks + i]; double dx = b[ks + i].x - a->x, dz = b[ks + i].z - a->z, th = a->heading;
        off[i] = dx * cos(th) - dz * sin(th); al[i] = dx * sin(th) + dz * cos(th); }
    for (i = 1; i <= M; i++) { double d2 = off[i + 1] - 2 * off[i] + off[i - 1]; int s; if (fabs(d2) < 8) continue; s = d2 > 0 ? 1 : -1; if (sg && s != sg) flip = 1; sg = s; }
    if (!flip) return;   /* (one way already) */
    sM = (off[M + 1] - off[M - 1]) * 0.5;
    for (i = 0; i <= M; i++) { double t = (double)i / M, t2 = t * t, t3 = t2 * t; nw[i] = off[0] * (2 * t3 - 3 * t2 + 1) + off[M] * (3 * t2 - 2 * t3) + M * sM * (t3 - t2); }
    for (i = 1, sg = 0; i < M; i++) { double d2 = nw[i + 1] - 2 * nw[i] + nw[i - 1]; int s = d2 > 0.5 ? 1 : d2 < -0.5 ? -1 : 0; if (s && sg && s != sg) { if (getenv("RR_JOINLOG")) LOG("splitease %d: curve bends both ways - left", ks); return; } if (s) sg = s; }
    for (i = 1; i < M; i++) { const C3Frame *a = &c->frame[ks + i]; double th = a->heading;
        b[ks + i].x = a->x + nw[i] * cos(th) + al[i] * sin(th); b[ks + i].z = a->z - nw[i] * sin(th) + al[i] * cos(th); }
    for (i = 1; i <= M; i++) { C3Frame *f = &b[ks + i]; double th = atan2(b[ks + i + 1].x - b[ks + i - 1].x, b[ks + i + 1].z - b[ks + i - 1].z);
        th += floor((f->heading - th) / (2 * C3_PI) + 0.5) * 2 * C3_PI; f->heading = th; }
    if (getenv("RR_JOINLOG")) LOG("splitease %d: B's first %d pieces one curve (distance %.0f at %d, slope %.0f)", ks, M, off[M], ks + M, sM);
}
static void C3_FramesB(C3Course *c)
{
    int k, ks, kj, kb, j;
    c->frameB = (C3Frame *)realloc(c->frameB, sizeof(C3Frame) * (c->n + 1));
    memcpy(c->frameB, c->frame, sizeof(C3Frame) * (c->n + 1));
    c->bdead = (unsigned char *)realloc(c->bdead, c->n + 1); c->bfit = (unsigned char *)realloc(c->bfit, c->n + 1); c->pairA = (int *)realloc(c->pairA, sizeof(int) * (c->n + 1)); c->pairB = (int *)realloc(c->pairB, sizeof(int) * (c->n + 1));
    if (!c->bdead || !c->bfit || !c->pairA || !c->pairB) return;
    for (k = 0; k <= c->n; k++) { c->bdead[k] = c->bfit[k] = 0; c->pairA[k] = c->pairB[k] = k; }
    for (ks = 0; ks < c->n; ks = kj) {
        double dth, raw, turn = 0, best = 1e30, cbest[C3_NB] = { 0 }, ex, ey, ez, *h0, lb = c->L; float p0[3]; C3Frame *b = c->frameB; int m, n, tail, fit = 0;
        if (c->piece[ks].layout != 2) { kj = ks + 1; continue; }
        for (kj = ks; kj < c->n && c->piece[kj].layout == 2; kj++) {}
        if (kj >= c->n) break;   /* (no join: B as far as A goes) */
        tail = C3_FitAll(c, ks, kj) ? 0 : C3_BTail(c, ks, kj); kb = kj - tail;   /* B's pieces ks .. kb - 1; B piece kb's start = A's join (piece kj) - all of them on a fork
                                                                                  made to come back beside A (its last pieces A's bends: no early end - the join's ground was cut) */
        for (k = kb; k < kj; k++) c->bdead[k] = 1;
        for (k = ks + (kb - ks) / 2; k < kb; k++) { c->pairA[k] = k + tail; c->pairB[k + tail] = k; }   /* (second half: B beside A + tail; first half beside the same index) */
        n = kb - ks;
        if (!(h0 = (double *)malloc(sizeof(double) * n))) break;
        for (k = ks; k < kb; k++) b[k].heading += c->piece[k].splitSlope / c->L;   /* (b = A's frames, headings shifted by the earlier stretches' whole turns) */
        C3_PointF(c, c->frame, ks, c->piece[ks].splitX, 0, p0);
        b[ks].x = p0[0]; b[ks].y = p0[1]; b[ks].z = p0[2];
        {   /* B made to come back beside A in its own bends (the Course Editor's forks: courseedit.c PlanForkShape - user, 2026-11-21, a fork as the originals'):
               it ends at A's direction and nearly at the join, only a little short of it (a road out and back is longer than A beside it, and B has A's pieces) -
               turned and stretched as a whole to meet it (its pieces up to 6 % longer), not bent straight by the solver (that took its swing out away) */
            double vx = 0, vz = 0, tx = c->frame[kj].x - b[ks].x, tz = c->frame[kj].z - b[ks].z, r0 = b[kj].heading - b[kb - 1].heading, sl, rot;
            for (k = ks; k < kb; k++) { vx += c->L * sin(b[k].heading); vz += c->L * cos(b[k].heading); }
            r0 -= floor(r0 / (2 * C3_PI) + 0.5) * 2 * C3_PI;
            rot = atan2(tx, tz) - atan2(vx, vz); rot -= floor(rot / (2 * C3_PI) + 0.5) * 2 * C3_PI;
            sl = vx * vx + vz * vz > 1 ? sqrt((tx * tx + tz * tz) / (vx * vx + vz * vz)) : 0;
            if (n > 50 && fabs(r0) < 0.05 && fabs(rot) < 0.05 && sl > 0.995 && sl < 1.06) { fit = 1; lb = c->L * sl; for (k = ks; k < kb; k++) b[k].heading += rot; for (k = ks; k <= kj; k++) c->bfit[k] = 1; }
        }
        raw = b[kj].heading - b[kb - 1].heading;
        if (fit) turn = floor(raw / (2 * C3_PI) + 0.5) * 2 * C3_PI;   /* (no bend: cbest stays 0) */
        else for (m = -1; m <= 1; m++) {   /* the whole-turn choices around the nearest: the one with the smaller bend (residual first, then |c1| + |c2|) */
            double tn = (floor(raw / (2 * C3_PI) + 0.5) + m) * 2 * C3_PI, cb[C3_NB], e, cost = 0; int j2;
            for (k = ks; k < kb; k++) h0[k - ks] = b[k].heading + (raw - tn) * C3_S((double)(k - ks + 1) / n, n);
            e = C3_SolveB(c, ks, kb, h0, b[ks].x, b[ks].z, c->frame[kj].x, c->frame[kj].z, cb);
            for (j2 = 0; j2 < C3_NB; j2++) cost += fabs(cb[j2]) * (j2 + 1);   /* ~ the largest added curvature */
            if (e > 10) cost += 1e6 + e;
#ifdef C3_DEBUGB
            printf("  split %d..%d turn %+.0f: bend %.3f %.3f %.3f %.3f %.3f %.3f residual %.1f\n", ks, kj, tn / (2 * C3_PI), cb[0], cb[1], cb[2], cb[3], cb[4], cb[5], e);
#endif
            if (cost < best) { best = cost; turn = tn; memcpy(cbest, cb, sizeof cb); }
        }
        dth = raw - turn;
        for (k = ks; k < kb; k++) b[k].heading += dth * C3_S((double)(k - ks + 1) / n, n) + C3_Bend(cbest, C3_W((k - ks + 0.5) / n, n));
        for (j = kj; j <= c->n; j++) b[j].heading -= turn;   /* from the join on: the same directions, continuous with B's (interpolation) */
        for (k = ks; k < kb; k++) {
            b[k + 1].x = b[k].x + lb * sin(b[k].heading); b[k + 1].z = b[k].z + lb * cos(b[k].heading);
            b[k + 1].y = b[k].y + c->piece[k].halfB.hill;
        }
        ex = c->frame[kj].x - b[kb].x; ey = c->frame[kj].y - b[kb].y; ez = c->frame[kj].z - b[kb].z;   /* (x / z: what the solver left - up to ~20000 units on Peninsula) */
        for (j = ks + 1; j <= kb; j++) { double t = (double)(j - ks) / n, s = C3_S(t, n); b[j].x += ex * s; b[j].y += ey * t; b[j].z += ez * s; }   /* (x / z: smooth, none added at either end) */
        if (kb < kj) b[kb].heading = b[kj].heading;   /* B's end = A's join (position from the spread above, heading A's) */
        if (!c->soft) C3_PushB(c, ks, kb, kj - kb, fit);   /* (fit: B leaves A gradually in its own bends - user, 2026-11-21 "this angle ... is way too
                                                                                  extreme ... it should be a gradual fork": pushed, B's first piece crossed a road's width) */   /* (the original's way: B is the camera's path, on its own curves) */
        if (!c->soft) C3_JoinEase(c, ks, kb, kj);
        if (!c->soft) C3_SmoothB(c, ks, kb);
        if (!c->soft) C3_SplitEase(c, ks, kb);
        if (getenv("RR_BHEADLOG")) for (k = ks; k <= kb; k++) { double da = c->frame[k + 1].heading - c->frame[k].heading, db = b[k + 1].heading - b[k].heading, th = c->frame[k].heading;   /* (test switch RR_BHEADLOG=1: B's turn a piece against A's) */
            da -= floor(da / (2 * C3_PI) + 0.5) * 2 * C3_PI; db -= floor(db / (2 * C3_PI) + 0.5) * 2 * C3_PI;
            double c0 = k > ks ? atan2(b[k].x - b[k - 1].x, b[k].z - b[k - 1].z) : b[k].heading, c1 = atan2(b[k + 1].x - b[k].x, b[k + 1].z - b[k].z), dc = c1 - c0, sk = c1 - b[k].heading;
            dc -= floor(dc / (2 * C3_PI) + 0.5) * 2 * C3_PI; sk -= floor(sk / (2 * C3_PI) + 0.5) * 2 * C3_PI;
            double ps, pd; C3_ProjA(c, b[k].x, b[k].z, k + (kj - kb), &ps, &pd);
            LOG("bhead %d: A %+.4f B %+.4f off %.0f chordturn %+.4f skew %+.4f len %.0f near %.0f at %.1f", k, da, db, (b[k].x - c->frame[k].x) * cos(th) - (b[k].z - c->frame[k].z) * sin(th), dc, sk,
                sqrt((b[k + 1].x - b[k].x) * (b[k + 1].x - b[k].x) + (b[k + 1].z - b[k].z) * (b[k + 1].z - b[k].z)), pd, ps); }
        for (j = kb + 1; j < kj; j++) b[j] = b[kb];   /* (B's phantom tail: not built) */
        free(h0);
    }
}

/* lateral position of the middle of carriageway A's road surface at piece position p (the edges are not always symmetric: -250 / 750 ...) */
static double C3_RoadMid(const C3Course *c, double p)
{
    int k = (int)floor(p); double f = p - k;
    const RoadSection *a, *b;
    if (k < 0) k = 0;
    if (k >= c->n - 1) k = c->n - 2;
    a = &c->piece[k].halfA; b = &c->piece[k + 1].halfA;
    return (a->edgeL + a->edgeR) * 0.5 * (1 - f) + (b->edgeL + b->edgeR) * 0.5 * f;
}

/* ---- cross-sections ---- */
enum { C3_NP = 15 };            /* points per carriageway cross-section, left to right */
enum { M_FAR, M_TERRAIN, M_SLOPE, M_VERGE, M_WALK, M_CURB, M_ROAD, M_WALL };
typedef struct C3Row { double u[C3_NP], h[C3_NP]; int mat[C3_NP - 1]; unsigned char wm[2]; double wl[2]; unsigned char hm[2]; double hl[2]; unsigned char sm[2]; } C3Row;   /* (hm / hl: each side's hole cells, their water level - C3_HoleRow) */   /* (wm / wl: each side's water - C3_WaterRow) */

#define C3_TOP 1000.0    /* a cliff's top: rr_NearWallDraw steps it outwards from the face's top edge in tiles of 4 x lane record +0x24 = 1000 units (row 1, TOP1A) */
#define C3_PLAT 16000.0   /* ... to the screen edge; here a flat plateau at the face's height this far (it was 4000: from up high its end was a cut edge with the sky / black beyond -
                            user notes 2026-11-29 "This cliff wall here looks really weird, it should just keep going left", "this is completely blank, it needs a cliff here") */
#define C3_FAR 2000.0   /* P3: the flat extension beyond the last profile point (P2's), as the Course Editor's grid has it (longer ones stick out through other parts of a winding course) */
/* the kind of piece k's half h on side 0 left / 1 right: the piece's - or, edited (course_edit.h RrcExtra.sideKind 2), terrain on that side of an open-road
   piece (on a terrain piece the mark stays: its ground found further off where the sets loaded have none, C3_FarGround) */
static int C3_SideKind(const RxAssets *ra, const RoadSection *s, int k, int h, int side)
{
    if (s->kind == SEC_OPEN && ra && ra->ext && k >= 0 && k < ra->next && ra->ext[k].sideKind[h & 1][side & 1] == 2) return SEC_PROFILE;
    return s->kind;
}
/* buildings on piece k's terrain side (RrcExtra.bld): from band 1 / 2 outwards (3: past P2, 4: from P0 - the verge's edge), 0 none */
static int C3_SideBld(const RxAssets *ra, const RoadSection *s, int k, int h, int side)
{
    int b;
    if (!ra || !ra->ext || k < 0 || k >= ra->next || C3_SideKind(ra, s, k, h, side) != SEC_PROFILE) return 0;
    b = ra->ext[k].bld[h & 1][side & 1];
    return b >= 1 && b <= 4 ? b : 0;
}
/* a footpath on piece k's terrain side (RrcExtra.walk): 1 + its set code, 0 none */
static int C3_SideWalk(const RxAssets *ra, const RoadSection *s, int k, int h, int side)
{
    if (!ra || !ra->ext || k < 0 || k >= ra->next || C3_SideKind(ra, s, k, h, side) != SEC_PROFILE) return 0;
    return ra->ext[k].walk[h & 1][side & 1];
}
/* the City's footpaths (their section's height h, 20): 14 (user 2026-12-22 "make the gutter height slightly shorter for the city"; 18 before - "slightly too high") */
static int C3_CityKerb(int h) { static int old = -1; if (old < 0) old = getenv("RR_OLDGUTTER") != NULL; return h > 0 ? (h * (old ? 9 : 7) + 5) / 10 : h; }
static double C3_KerbH(void)   /* a footpath's kerb (the City's): 20 - the Peninsula's 12 (user 2026-12-17 "can you raise the concrete sidewalks here abit please", its city at 153;
                                  the game's ground there unchanged - the original's own; RR_OLDPENWALKH=1 20 as before) */
{   static int old = -1; static double t = -1; if (old < 0) { const char *e = getenv("RR_KERBH"); old = getenv("RR_OLDPENWALKH") != NULL; if (e) t = atof(e); }   /* (test switch RR_KERBH=<h>: every footpath kerb h) */
    return t >= 0 ? t : g_c3GroundTrack == 3 && !old ? 12.0 : 20.0; }   /* (28 at first: "reduce the height please it looks weird") */
#define C3_KERB C3_KerbH()
static int C3_PenWalk(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDPENWALKH") != NULL; return g_c3GroundTrack == 3 && !old; }   /* (the Peninsula's raised pavements: C3_Side) */
/* the edits that shape a side: its buildings (C3_SideBld, & 7) | 8 = a footpath (C3_SideWalk) | 16 = its road edge painted (RrcExtra.edge: user, 2026-11-18 "i still cant
   paint curbs" - a terrain side has none, its edge at road level: a kerb then, C3_KERB high) */
static int C3_SideCells(const RxAssets *ra, const RoadSection *s, int k, int h, int side, int g);
#define C3_PCHCLOSE 368    /* the Pacific Coast Highway's first stretch of beach huts (pieces 8..367): the low cliff behind them close in, a rock face - not the gentle
                              slope it once had - user note 2026-12-06 piece 48 "change this into what it was before", "bring the cliff in closer ... all the way in that first part" */
#define C3_EDCLOSE 0x1000  /* (C3_SideEd: such a side - C3_Side draws its P1 / P2 close behind the huts) */
#define C3_EDFLUSH 0x2000  /* (C3_SideEd: the Pacific Coast Highway's sand path (verge SANDPATH) - flush with the road, no kerb: its 20-unit face showed as a dark green band
                              along the beach, user note 2026-12-08 piece 1548 "This curb looks abit green? maybe just flatten it to the street") */
static int C3_SideEd(const RxAssets *ra, const RoadSection *s, int k, int h, int side)
{
    int e = C3_SideBld(ra, s, k, h, side) | (C3_SideWalk(ra, s, k, h, side) ? 8 : 0);
    if (ra && ra->ext && k >= 0 && k < ra->next && (ra->ext[k].lift[h & 1][side & 1][0] | ra->ext[k].lift[h & 1][side & 1][1])) e |= 32;   /* (heights lifted: RrcExtra.lift) */
    if (ra && ra->ext && k >= 0 && k < ra->next && C3_SideKind(ra, s, k, h, side) == SEC_PROFILE && (ra->ext[k].edge[h & 1][side & 1] & RRC_BAND)) e |= 16;   /* (an original course: no extras) */
    e |= (C3_SideCells(ra, s, k, h, side, 2) | C3_SideCells(ra, s, k, h, side, 14)) << 6;   /* (the game: its holes - a hole ends square at its piece's end, a wall closing it: user, 2026-11-19
                                                                              "should just go all the way down on 52"; bits 6.. read by nothing else) */
    if (g_c3GroundTrack == 5 && k < C3_PCHCLOSE && (e & 7) && C3_SideCells(ra, s, k, h, side, 5) == 16) e |= C3_EDCLOSE;   /* (5: C3_GCLIFF) */
    if (g_c3GroundTrack == 5 && (e & 24) && (C3_SideCells(ra, s, k, h, side, 9) & 1)) e |= C3_EDFLUSH;   /* (9: SANDPATH on the verge) */
    return e;
}
/* a side that ends square at piece k1 (user, 2026-11-17: "these should just be straight ... really they should just be rectangles"): an edited side (terrain painted
   on, buildings, a footpath) next to a side of another kind / shape keeps its own cross-section to the end of its piece, not drawn out to the other's */
static int C3_SideSig(const RxAssets *ra, const RoadSection *s, int k, int h, int side, int *ed)
{
    int m = ra && ra->ext && k >= 0 && k < ra->next && ra->ext[k].sideKind[h & 1][side & 1] == 2, e = C3_SideEd(ra, s, k, h, side);
    *ed = m || e;
    return C3_SideKind(ra, s, k, h, side) | e << 4 | m << 20;
}
static int C3_SideBreak(const RxAssets *ra, const RoadSection *s0, int k0, int h0, const RoadSection *s1, int k1, int h1, int side)
{
    int e0, e1, a = C3_SideSig(ra, s0, k0, h0, side, &e0), b = C3_SideSig(ra, s1, k1, h1, side, &e1);
    return (e0 || e1) && a != b;
}
/* one side (s = -1 left, +1 right) of a section, from the road edge outwards: 7 points (edge at road level, edge top, outer, 3 terrain, far); kind: that side's;
   ed: its edits (C3_SideEd) - & 7 buildings from that band on (C3_SideBld; 4 from P0): the terrain beyond its inner point flat, a building's depth (C3_BLDG) a band;
   & 4 a footpath: road edge -> outer edge at kerb height */
#define C3_DROPSKIP 0.25  /* (C3_Strip: the Pacific Coast Highway drop's gentle top shows only the middle of the verge's picture, from this far across a copy ... */
#define C3_DROPEND 0.6    /* ... to this far - and the verge itself ends there: the picture's road-edge stripe and dark shoulder take 0..0.17 of a copy, and on the right the
                             picture is drawn mirrored (the stripe at 0.83..1), so the old 0..1 verge had a stripe along its outer edge and a top past 0.7 the dark band - the
                             line along the drop, user notes 2026-12-06 / 07 piece 2228 "weird line markings here on the verge?", "remove the incorrect line on the verge") */
static void C3_Side(const RoadSection *sec, int s, int kind, int ed, double *u, double *h, int *mat)
{
    int bld = ed & 7;
    int r = s > 0, i;
    double edge = r ? (sec->laneEdgeR < sec->edgeR ? sec->laneEdgeR : sec->edgeR) : (sec->laneEdgeL > sec->edgeL ? sec->laneEdgeL : sec->edgeL), outer = r ? sec->outerR : sec->outerL, top = 0, t[3], th[3];
    /* (the road surface ends at the lane edge when that lies inside the road edge - a lane being added / dropped: Sierra 876..887, Napa 114..128 - the
       verge (outer = lane edge + shoulder) follows it, as the original draws it; the road edge jumps in one piece there, so using it left the verge
       collapsed and a sliver of terrain across the road) */
    if (kind >= SEC_WALL1 && kind <= SEC_WALL_SPLIT) outer = edge;   /* walls: one shoulder strip from the road edge to the wall foot (SideStripDraw), no separate verge */
    if (kind == SEC_OPEN) {
        top = sec->shoulderH[r];
        for (i = 0; i < 3; i++) { t[i] = outer + s * (500.0 + 1500.0 * i); th[i] = top; }
        mat[2] = M_VERGE; mat[3] = M_TERRAIN; mat[4] = M_TERRAIN;
    } else if (kind == SEC_PROFILE) {
        for (i = 0; i < 3; i++) { t[i] = sec->profile[(i * 2 + r) * 2]; th[i] = sec->profile[(i * 2 + r) * 2 + 1];
            if ((t[i] - outer) * s < 0) { t[i] = outer; th[i] = 0; } }   /* (a terrain point inside the verge - the verge widens with a lane being added, Sierra 880..887: on its
                                                                           outer edge at verge level, not a step standing in the verge) */
        if ((ed & 24) && !(ed & C3_EDFLUSH)) top = C3_KERB;   /* (a footpath: the verge; a kerb painted - not the coast's sand path) */
        if (!top && bld > 0 && !(ed & C3_EDFLUSH) && C3_PenWalk()) top = C3_KERB;   /* (the Peninsula's streets: the pavement in front of its buildings raised too - it lay flat at road
                                                                     height, only its kerb painted (user 2026-12-17 "what happen to the side walks? they are flat now?", "can you raise the concrete
                                                                     sidewalks here abit please", its city at 153); RR_OLDPENWALKH=1 flat as before) */
        if (bld == 4) for (i = 0; i < 3; i++) { t[i] = outer + s * 1500.0 * (i + 1); th[i] = top; }   /* (from P0: flat from the verge's edge) */
        else if (bld > 0 && C3_PenWalk()) for (i = 0; i < bld; i++) if (th[i] < top) th[i] = top;   /* (the Peninsula: no step down past the kerb before its buildings) */
        if (bld > 0 && bld < 4) for (i = bld; i < 3; i++) { double run = 1500.0; th[i] = th[bld - 1];
            if (ed & C3_EDCLOSE) run = i > bld ? 800.0 : 1500.0;   /* (the first stretch: sand behind the huts - they stand C3_BLDG deep from the verge, so P1 1500 past P0 leaves
                                                                         about 500 clear (user note 2026-12-06 piece 48 "the beach is intersecting the houses ... give a bit of space") - a short bank, the
                                                                         cliff) */
            t[i] = t[i - 1] + s * run; }   /* (no Pacific Highway rule here any more - its raised P2 behind the huts pushed out C3_HILLRUN x its height: user 2026-12-09 "remove any
                                              hardcoding you've done in PCH", the gap it closed was P3 missing past P2: u[6] below) */
        mat[2] = M_TERRAIN; mat[3] = M_SLOPE; mat[4] = M_SLOPE;
    } else {   /* walls (rr_NearWallDraw): the face from (x0, road level) to (x1, height) */
        const int *w = sec->wall + r * 3;
        if (w[2] > 0) { t[0] = w[0]; th[0] = 0; t[1] = w[1]; th[1] = w[2]; t[2] = w[1] + s * C3_TOP * 1.4; th[2] = w[2] * 1.22 + 120; }   /* a cliff: the face, then its top (row 1) going on
                                                                     up - a mountainside, not a table (user note 2026-11-29 "make it look nicer and more realistic mountain please") */
        else { double dx = w[1] - w[0]; t[0] = w[0]; th[0] = 0; t[1] = w[0] + 0.4 * dx; th[1] = 0.25 * w[2]; t[2] = w[0] + 0.8 * dx; th[2] = 0.85 * w[2]; }   /* a drop (the coast): the face slopes down to (x1, depth) - here an S curve: */
        mat[2] = M_VERGE; mat[3] = M_WALL; mat[4] = M_TERRAIN;                                                                                                       /* rounded at the road, flattening into the sea (C3_Sea) */
    }
    u[0] = edge; h[0] = 0;
    u[1] = edge; h[1] = top;            /* curb face */
    u[2] = outer; h[2] = top;           /* sidewalk / verge */
    for (i = 0; i < 3; i++) { u[3 + i] = t[i]; h[3 + i] = th[i]; }
    u[6] = u[5] + s * C3_FAR; h[6] = h[5];   /* (P3: C3_FAR on out from P2's point - it was C3_FAR from the centre line, so wherever P2 reached further than that P3 was
                                                 squashed onto P2's edge and what was beneath showed under it: Pacific Highway 654 on, user 2026-12-09 "P3 terrain should connect to P2") */
    if (kind != SEC_OPEN && kind != SEC_PROFILE) {
        const int *w = sec->wall + r * 3;
        if (w[2] > 0) { u[6] = u[5] + s * C3_PLAT; h[6] = h[5] + 1800; }   /* the plateau: rising on away from the road */
        else { u[6] = w[0] + 1.1 * (w[1] - w[0]); h[6] = w[2]; }           /* the drop's foot at sea level */
    }
    mat[0] = M_CURB; mat[1] = M_WALK; mat[5] = M_FAR;
    if (kind != SEC_OPEN) mat[1] = M_VERGE;
    if (ed & 56) mat[0] = mat[1] = M_VERGE;   /* (a footpath, a kerb, a lift: drawn by the strip - C3_Roadside draws a street's own) */   /* (a footpath: textured by the build - not C3_Roadside's kerb / path, skipped on open-road pieces) */
    for (i = 1; i < 7; i++) if ((u[i] - u[i - 1]) * s < 0) u[i] = u[i - 1];   /* keep the section going outwards */
}

/* the whole cross-section of a carriageway: 7 left points (outside in), 1 centre point, 7 right points; kl / kr: the sides' kinds (C3_SideKind), bl / br their
   edits (C3_SideEd) */
static void C3_SectionK(const RoadSection *sec, double ofs, C3Row *row, int kl, int kr, int bl, int br)
{
    double u[7], h[7]; int m[6], i;
    C3_Side(sec, -1, kl, bl, u, h, m);
    for (i = 0; i < 7; i++) { row->u[6 - i] = u[i] + ofs; row->h[6 - i] = h[i]; }
    for (i = 0; i < 6; i++) row->mat[5 - i] = m[i];
    row->u[7] = (sec->edgeL + sec->edgeR) * 0.5 + ofs; row->h[7] = 0;
    row->mat[6] = M_ROAD; row->mat[7] = M_ROAD; row->wm[0] = row->wm[1] = 0; row->hm[0] = row->hm[1] = 0; row->sm[0] = row->sm[1] = 0; row->wl[0] = row->wl[1] = 0;
    C3_Side(sec, 1, kr, br, u, h, m);
    for (i = 0; i < 7; i++) { row->u[8 + i] = u[i] + ofs; row->h[8 + i] = h[i]; }
    for (i = 0; i < 6; i++) row->mat[8 + i] = m[i];
}
static void C3_Section(const RoadSection *sec, double ofs, C3Row *row) { C3_SectionK(sec, ofs, row, sec->kind, sec->kind, 0, 0); }
/* water (user, 2026-11-18: "how do i use water, like how pacific highway has it?" - "can we make water a block on the ground list"; 2026-11-19: "the water should
   act more like a texture with no depth ... just baked in"): the ground picture WATER (ground_art.h, k_c3Ground[C3_GWATER]) painted on a terrain side's cells
   P0, P1, P2 or past P2 (1..4) - the cell drawn as water where it lies (C3_Strip: the sea's water shading, vertex alpha 253, render3d.h), nothing to set; past P2
   painted: on out to the horizon from its far end, as Pacific Highway's sea (C3_Water, C3_SEA) */
#define C3_GWATER 1
static int C3_IsWaterTex(const RxAssets *ra, int t) { return ra && ra->nground > C3_GWATER && t == ra->ground0 + C3_GWATER; }
static int C3_IsBridgeTex(const RxAssets *ra, int t) { return ra && ra->nground > 3 && t == ra->ground0 + 3; }
#define C3_GSIDEST 16   /* the Junction collection (ground_art.h C3_COLL_JUNCTION): SIDE STREET - a side street's asphalt on the cells at road level; */
#define C3_GTLIGHTS 17  /* TRAFFIC LIGHTS / STOP SIGN - on the verge: the post the game stands there (C3_JunctionPost) */
#define C3_GSTOP 18
#define C3_GSHRUBG 19     /* GREEN SHRUB: SHRUB's blocks, its hedge dark green (RxAssets.shrubGTex) */
#define C3_GCONCRETE 20   /* CONCRETE: poured pavement slabs - footpath, verge, P0 .. P3 */
#define C3_GDUFF 21       /* REDWOOD DUFF: the forest floor's needle litter (the verge of a redwood road) */
#define C3_GGRAVEL 25     /* GRAVEL: grey grit (ground_art.h C3G_Gravel) - the City sample's verges (user, 2026-11-27) */
#define C3_GFENCE 22      /* RAIL FENCE: duff with a split-rail fence along its road side (C3_Fence) - on the verge or P0 */
#define C3_GBOARD 24      /* BOARDWALK: a forest footpath of planks (23 TRAIL, 25 GRAVEL, 26 WOODCHIP: ground_art.h C3G_Path) - laid: never blended */
#define C3_GSCREE 29      /* SCREE: broken rock - raised boulders on it (C3_RockFloor; black by the sea) */
#define C3_GBEACH 30      /* BEACH: dry sand - umbrellas, towels, a lifeguard tower now and then (C3_BeachFloor) */
#define C3_GSURF 31       /* SURF: the wet sand where the waves wash in - foam lines (C3_Surf); on P3 the sea on out from it */
#define C3_GPALMS 32      /* PALMS: sandy grass under palm trees (PALMS_TREE.png) */
#define C3_GLAWN 33       /* LAWN: a mowed front lawn (the suburbs) */
#define C3_GLOGYARD 27    /* LOG YARD: a logging camp's mud, bark and sawdust (C3_YardFloor: rounds, log ends, bark heaps) */
static int C3_IsJunctionTex(const RxAssets *ra, int t) { int g = ra ? t - ra->ground0 : -1; return ra && g >= 0 && g < ra->nground && (g == C3_GSIDEST || g == C3_GTLIGHTS || g == C3_GSTOP || g == C3_GCONCRETE || g == C3_GFENCE || g == C3_GBOARD); }   /* (laid / built ground: never blended)   /* (never blended: their edges sharp, as a street's) */
static int C3_IsPitTex(const RxAssets *ra, int t);
static int C3_NotPitTex(const RxAssets *ra, const int *tex, int i)   /* (a hole's sides / its end wall: the picture of the nearest strip on its side that is no pit - towards the
                                                                       road first, then outwards; -1 none) */
{
    int left = i < C3_NP / 2, d, j;
    for (d = 1; d < C3_NP; d++) { j = left ? i + d : i - d; if (j < 0 || j >= C3_NP - 1 || (j < C3_NP / 2) != left) break; if (tex[j] >= 0 && !C3_IsPitTex(ra, tex[j])) return tex[j]; }
    for (d = 1; d < C3_NP; d++) { j = left ? i - d : i + d; if (j < 0 || j >= C3_NP - 1 || (j < C3_NP / 2) != left) break; if (tex[j] >= 0 && !C3_IsPitTex(ra, tex[j])) return tex[j]; }
    return -1;
}
static int C3_IsHoleTex(const RxAssets *ra, int t) { return ra && ((ra->nground > 2 && t == ra->ground0 + 2) || (ra->nground > 14 && t == ra->ground0 + 14)); }   /* (CLIFF HOLE / DIRT HOLE: C3_GHOLE, C3_GDHOLE) */
/* does a rock face stand C3_SKIRT out where the outer picture changes from t (a piece) to tn (the next)?  Only at a hole's end.  Open water was counted too
   (C3_IsPitTex): a striped wall out to the horizon beyond the sea (user, 2026-12-09, Pacific Highway 3205).  The Course Editor's Errors box asks this too */
static int C3_FarFace(const RxAssets *ra, int t, int tn) { return !(t >= 0 && C3_IsHoleTex(ra, t)) != !(tn >= 0 && C3_IsHoleTex(ra, tn)); }
static int C3_IsPitTex(const RxAssets *ra, int t) { return C3_IsWaterTex(ra, t) || C3_IsHoleTex(ra, t); }   /* (water or a hole - C3_GHOLE: the ground round it torn over its edge, never it over the ground) */
static int C3_SideCells(const RxAssets *ra, const RoadSection *s, int k, int h, int side, int g)   /* bits 0..4: the cells (verge, P0..P2, past P2) of piece k's side painted
                                                                                                  extra ground picture g (ground_art.h) */
{
    const RrcExtra *x; unsigned w = RRC_BAND | RRC_GEN | (unsigned)g; int c, m = 0;
    if (!ra || !ra->ext || k < 0 || k >= ra->next || ra->nground <= g || C3_SideKind(ra, s, k, h, side) != SEC_PROFILE) return 0;
    x = &ra->ext[k];
    if (x->cell[h & 1][side & 1][0] == w) m |= 1;
    for (c = 1; c <= 3; c++) if (x->band[h & 1][side & 1][c - 1] == w) m |= 1 << c;
    if (x->cell[h & 1][side & 1][1] == w) m |= 16;
    return m;
}
static int C3_SideWater(const RxAssets *ra, const RoadSection *s, int k, int h, int side) { return C3_SideCells(ra, s, k, h, side, C3_GWATER) & ~1; }   /* bits 1..4: water */
/* a hole (user, 2026-11-19: "a hole texture which ... just in 3d mode will just reduce the height of the cell to -1000 ... in editing mode ... just another texture"): the
   ground picture HOLE (k_c3Ground[C3_GHOLE]) painted on a terrain side's cell - in the game the cell's corners sunk to
   C3_HOLEH (the cells beside it slope down into it); the player in it loses (road\course_edit.c rr_CourseEditWater) */
#define C3_GHOLE 2
#define C3_GDHOLE 14   /* (DIRT HOLE: a hole as C3_GHOLE, its walls dirt - RxAssets.dholeTex) */
#define C3_GBRIDGE 3
#define C3_GDUNES 4    /* (DUNES: sand cells rolled into dunes in the game - C3_Dunes) */
#define C3_GCLIFF 5    /* (CLIFF: cells raised into a cliff in the game - C3_CliffRow) */
#define C3_GSEACLIFF 15   /* (SEA CLIFF: a drop into the sea in the game - C3_SeaCliffRow) */   /* (BRIDGE: a deck painted on the verge - concrete, its railing on the outer edge: C3_Railing) */
#define C3_HOLEH (-2000.0)
static int C3_HoleWall(const RxAssets *ra, int hole)   /* a hole's wall picture: DIRT HOLE's dirt (if there), else CLIFF's rock */
{   if (ra && ra->dholeTex && ra->nground > C3_GDHOLE && hole == ra->ground0 + C3_GDHOLE) return ra->dholeTex - 1;
    return ra->ground0 + C3_GCLIFF; }
#define C3_ROCKPER 900.0   /* (a hole's rock wall: units per copy of the CLIFF picture, both ways - its sides and ends alike) */
#define C3_HLIP 220.0   /* (a hole's wall: this far across at most - steep, not sheer: a lip) */
#define C3_HOLEWD 1500.0   /* (the water in a hole: this far below the ground - 500 above its floor - unless set: RrcExtra.holeWater) */   /* (doubled: user, 2026-11-19) */
static void C3_HoleRow(const RxAssets *ra, const RoadSection *sec, int k, int h, int side, C3Row *row)
{
    int m, c, i;
    if (!(m = C3_SideCells(ra, sec, k, h, side, C3_GHOLE) | C3_SideCells(ra, sec, k, h, side, C3_GDHOLE))) return;
    {   int fc = 0, wv = ra->ext[k].holeWater[h & 1][side & 1]; while (fc < 4 && !(m & (1 << fc))) fc++;   /* (the water: below the ground inside the first hole cell) */
        row->hm[side] = (unsigned char)(wv < 0 ? 0 : m); row->hl[side] = row->h[side ? 8 + fc + 1 : 6 - (fc + 1)] - (wv > 0 ? wv : C3_HOLEWD); }
    /* each run of hole cells c0 .. c1: its points sunk; its walls where it meets ground (user, 2026-11-19: "a sheer edge" for a BRIDGE, then "it naturally drops down not
       just drops down on a sudden incline", "the terrain is missing in beyond p2"): the boundary point on the ground's side stays up, the first point inside drawn in
       towards it - a steep wall with a lip (C3_HLIP), the ground's ragged edge torn over it (C3_Blend); a single cell: its inner wall only, the cell outside sloping up */
    {   double base[7], sg = side ? 1 : -1; int c0, c1;
        for (i = 0; i < 7; i++) base[i] = row->h[side ? 8 + i : 6 - i];
#define C3_HP(i) (side ? 8 + (i) : 6 - (i))
        for (c0 = 0; c0 <= 4; c0++) if (m & (1 << c0)) {
            int inUp, outUp, n;
            c1 = c0; while (c1 < 4 && (m & (1 << (c1 + 1)))) c1++;
            for (i = c0 + 1; i <= c1 + 2; i++) row->h[C3_HP(i)] = C3_HOLEH;
            inUp = c0 >= 1; outUp = c1 < 4 && c1 > c0; n = c1 - c0;   /* (n: points inside the run) */
            if (inUp) row->h[C3_HP(c0 + 1)] = base[c0 + 1];
            if (outUp) row->h[C3_HP(c1 + 2)] = base[c1 + 2];
            if (inUp && (n >= 2 || n == 0 || !outUp)) { double w = fabs(row->u[C3_HP(c0 + 2)] - row->u[C3_HP(c0 + 1)]), l = w * 0.3 < C3_HLIP ? w * 0.3 : C3_HLIP;
                row->u[C3_HP(c0 + 2)] = row->u[C3_HP(c0 + 1)] + sg * l; }
            if (outUp && (n >= 2 || !inUp)) { double w = fabs(row->u[C3_HP(c1 + 2)] - row->u[C3_HP(c1 + 1)]), l = w * 0.3 < C3_HLIP ? w * 0.3 : C3_HLIP;
                row->u[C3_HP(c1 + 1)] = row->u[C3_HP(c1 + 2)] - sg * l; }
            c0 = c1; }
#undef C3_HP
    }
}
/* cliffs (user, 2026-11-19: "cliff textures that are flat in P3D but actually form full cliffs ... the cliff textures should dynamically join together"): the cells painted
   CLIFF - in the game their points raised C3_CliffH (varying slowly along the road, a little more for each cliff cell further out: the cells next to each other one rock
   mass, rising away from the road); where a cliff starts outside a cell that is not one, its face steep - the raised point drawn in towards the foot (C3_Strip: rock) */
#define C3_CLIFFEASE 7   /* a cliff's ends: over this many pieces it rises out of the ground (user note 2026-11-27 "the cliff terrain here has way too many gaps": each run of
                            cliff cells stood at its full height to its last piece - a slab with a blank end, sky between it and the next) */
static double C3_CliffH(int k, int n) { return 4300.0 + 900.0 * (0.5 + 0.5 * sin(k * 0.23 + 0.7 * sin(k * 0.071))) + 400.0 * n; }   /* (as high as the walls of trees round them, C3_FORESTH /
                                                                     C3_REDWOODH: user notes 2026-11-27 "This cliff should be like a cliff that goes to the height of the wall of the trees ... apply it to any instance",
                                                                     "the wall here should be much larger/taller" - it was 1500 .. 2100) */
static int g_c3TallFrom = -1;   /* the Sierra past level 2's finish (C3_BuildRange sets it from the level markers): its cliffs a mountain's - C3_CliffTall */
#define C3_TALLEASE 40   /* (over this many pieces past the finish they grow to their full height) */
static double C3_CliffTall(int k)   /* how much higher a cliff stands at piece k (user, 2026-12-01 "around the L3 on wards that cliff face should go really high up please out of view
                                       of the player to simulate its a mountain cliff"): 1, from level 3 on rising to 5.2 - some 22000 .. 28000, its top out of sight from the road */
{   double t; if (g_c3TallFrom < 0 || k <= g_c3TallFrom || g_c3GroundTrack != 2) return 1;
    t = (k - g_c3TallFrom) / (double)C3_TALLEASE; if (t > 1) t = 1; t = t * t * (3 - 2 * t);
    return 1 + 4.2 * t; }
static void C3_CliffRow(const RxAssets *ra, const RoadSection *sec, int k, int h, int side, C3Row *row)
{
    int m, c, i, n = 0; double sg = side ? 1 : -1, base[7], ease = 1;
    if (!(m = C3_SideCells(ra, sec, k, h, side, C3_GCLIFF))) return;
    for (i = 0; i < 7; i++) base[i] = row->h[side ? 8 + i : 6 - i];
    {   int j, d = C3_CLIFFEASE + 1;   /* (the pieces to where this side's cliff ends, either way) */
        for (j = 1; j <= C3_CLIFFEASE && d > C3_CLIFFEASE; j++) if (!C3_SideCells(ra, sec, k - j, h, side, C3_GCLIFF) || !C3_SideCells(ra, sec, k + j, h, side, C3_GCLIFF)) d = j;
        if (d <= C3_CLIFFEASE) { double t = (d - 0.6) / C3_CLIFFEASE; ease = 0.08 + 0.92 * t * t * (3 - 2 * t); } }
    for (c = 0; c <= 4; c++) if (m & (1 << c)) { int first = c == 0 || !(m & (1 << (c - 1)));
        double H = (first && c == 4 ? 1000.0 + 450.0 * (0.5 + 0.5 * sin(k * 0.11 + 0.8 * sin(k * 0.037))) : C3_CliffH(k, n)) * ease * C3_CliffTall(k); n++;   /* (a cliff only past P2: a low one, green on
                                                                     top - C3_Strip; user, 2026-11-29 "i shouldnt be able to see empty space so maybe make a smallish cliff that has green terrain on it") */
        for (i = first ? c + 2 : c + 1; i <= c + 2; i++) { double t = base[i] + H; if (row->h[side ? 8 + i : 6 - i] < t) row->h[side ? 8 + i : 6 - i] = t; }
        if (first) {   /* (the face: steep - its top drawn in towards its foot) */
            double u0 = row->u[side ? 8 + c + 1 : 6 - (c + 1)], u1 = row->u[side ? 8 + c + 2 : 6 - (c + 2)], w = fabs(u1 - u0), in = w * 0.75;
            if (w - in > 220) in = w - 220;
            row->u[side ? 8 + c + 2 : 6 - (c + 2)] = u1 - sg * in; } }
    if ((m & 24) == 24) { double ue = row->u[side ? 14 : 0], ui = row->u[side ? 13 : 1]; if ((ue - ui) * sg < C3_PLAT) row->u[side ? 14 : 0] = ui + sg * C3_PLAT; }   /* (cliff on P2 and past P2: the top past P2 on out as a
                                                                     walls' plateau - not a cut end with the sky beyond, user notes 2026-11-29 "it needs a cliff here", "sand cliffs ... behind the houses") */
}
/* a sea cliff (user, 2026-11-22 note: "add the cliff ones like in penisula course, tehres hould be two walls or cliffs one that goes into the ocean and the other one that goes
   off into p2. They should be placeable between p0-p3" - CLIFF the one rising, this the one dropping): the first cell of a side painted SEA CLIFF a steep rock face down
   C3_SeaDrop below its inner edge (varying slowly along the road, as C3_CliffH), its top drawn in towards the foot; every cell past it the sea - row->sm, drawn as water at
   row->wl (C3_Strip), and on out C3_SEA (C3_Water, as painted water past P2) - the ground under it a little lower */
static int C3_ExtSideHas(const RxAssets *ra, int k, int h, int side, int g);   /* (below) */
/* the Peninsula's marsh (user, 2026-12-15 "for L3 it should be marsh land swamp left and right ... tuffs coming out of dark swampy water"): its level 3 (pieces C3_MARSH0 ..
   C3_MARSH1), painted water there dark and still, with grassy islands scattered over it - SANDGRASS, a little above the water, the tufts growing thick on them (world3d.inc
   W3GrassCollect: marsh islands); RR_OLDMARSH=1 plain water */
#define C3_MARSH0 2717
#define C3_MARSH1 3640
#define C3_GSANDGRASS 34
#define C3_C3MARSHLAND(ra) (getenv("RR_OLDMARSHLAND") ? C3_GSANDGRASS : C3_GLAWN)   /* the marsh's land (the grass out past its water, a step in the water drawn as ground): LAWN's even grass, not
                                                                           SANDGRASS's sand with grass blotches (note 2026-12-15 Peninsula 2746 "this texture is awful") */
#define C3_MARSHW 0xfd30502au   /* (the sea's water shader - it reflects the sky, as in the user's marsh photo - a little darker) */
#define C3_MARSHEND 3500   /* (the marsh's last stretch: its water ends at 3560, the land on to the level's end) */
#define C3_MARSHCOVER 0.42  /* (the share of the marsh's water under islands - user, 2026-12-15 "make it 20% just water please, now it looks super dense": 80 % open water) */
#define C3_MARSHT 0xfd50a048u   /* (green over red and blue: the water shader makes it the marsh - render3d.h, user 2026-12-15 "much darker than normal water") */
static int C3_Marsh(int k) { static int old = -1; if (old < 0) old = getenv("RR_OLDMARSH") != NULL; return !old && g_c3GroundTrack == 3 && k >= C3_MARSH0 && k < C3_MARSH1; }
static void C3_QuadT(C3Course *c, const float *a, const float *b, const float *cc, const float *d, unsigned rgba, int tex, const float *uv);
static void C3_QuadTint(C3Course *c, const float *a, const float *b, const float *cc, const float *d, unsigned rgba, int tex, const float *uv, unsigned tint);
static void C3_MarshSprite(C3Course *c, double pp, double x, double y, int kind, unsigned h, const RxAssets *ra);   /* (below, past C3_FieldPic) */
#define C3_MARSHWALLD 300.0   /* (the swamp's wall of trees: how far out past P3, how high - C3_MarshWall) */
#define C3_MARSHWALLH 2600.0
static void C3_MarshWall(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int side, double b0, double b1, const RxAssets *ra);   /* (below) */
static void C3_MarshProps(C3Course *c, int k, const C3Row *r0, int side, const RxAssets *ra);   /* (below) */
static void C3_MarshTrees(C3Course *c, int k, double ua, double ub, double wa, double wb, double sg, double reach, const RxAssets *ra);   /* (below it) */
static void C3_MarshIslands(C3Course *c, int k, double u0, double u1, double w0, double v0, double v1, double w1, const RxAssets *ra)   /* row k: u0 .. u1 at water height w0; k + 1: v0 .. v1, w1 */
{   double w = fabs(u1 - u0) > fabs(v1 - v0) ? fabs(u1 - u0) : fabs(v1 - v0), at[40][3]; unsigned s = (unsigned)k * 2654435761u ^ (unsigned)(int)(u0 * 3.0) * 40503u; int n, j, t, na = 0, m;
    if (!ra || ra->nground <= C3_GSANDGRASS || w < 80) return;
    t = ra->ground0 + C3_GSANDGRASS;
    s ^= s >> 15; s *= 2246822519u;
    n = (int)(w * c->L * C3_MARSHCOVER / 610000.0 + ((s >> 8) % 1000) / 1000.0); if (n > 40) n = 40;   /* (islands over C3_MARSHCOVER of the water - an island ~610000 square: radius 180..660; user, 2026-12-15
                                                                     "seperate the islands abit": fewer, and apart - below) */
    for (j = 0; j < n; j++) { double f, pp, x, y, r, tt, a0, a1, y0, y1; int q;
        s = s * 1664525u + 1013904223u; f = 0.04 + 0.92 * ((s >> 8) / 16777216.0);
        s = s * 1664525u + 1013904223u; pp = k + 0.04 + 0.92 * ((s >> 8) / 16777216.0);
        s = s * 1664525u + 1013904223u; r = 180 + (s >> 8) % 480;   /* (low wide grassy mounds - 2026-12-15 v2: the tall ones read as little trees) */
        tt = pp - k; a0 = u0 + (v0 - u0) * tt; a1 = u1 + (v1 - u1) * tt; y0 = w0 + (w1 - w0) * tt; y1 = y0;
        x = a0 + (a1 - a0) * f; y = (y0 < y1 ? y0 : y1) + 14;
        if (x - r < (a0 < a1 ? a0 : a1) || x + r > (a0 > a1 ? a0 : a1)) continue;   /* (inside the strip) */
        if (fabs(x) - r < 750) continue;   /* (none by the road) */
        for (m = 0; m < na; m++) { double dx = x - at[m][1], dz = (pp - at[m][0]) * c->L, gap = (r + at[m][2]) * 1.5 + 120; if (dx * dx + dz * dz < gap * gap) break; }   /* (open water between them) */
        if (m < na) continue;
        if (na < 40) { at[na][0] = pp; at[na][1] = x; at[na][2] = r; na++; }
        {   /* a tussock: an eight-sided mound standing out of the water (flat ones only showed as slivers from a rider's eye - user's photo: clumps standing up) */
            float P8[8][3], I8[8][3], T[3], uv[8]; double top = 28 + 30 * ((s >> 4) % 100) / 100.0, rep = r / 220.0;   /* (a low mound: a bank out of the water, a flat crown) */
            for (q = 0; q < 7; q++) { double an = q * 0.8975979 + (s % 7) * 0.1, rq = r * (0.75 + 0.25 * (((s >> (q * 3)) & 7) / 7.0));
                C3_Point(c, pp + rq * cos(an) / c->L, x + rq * sin(an), y - 12, P8[q]); C3_Point(c, pp + rq * 0.62 * cos(an) / c->L, x + rq * 0.62 * sin(an), y + top * 0.85, I8[q]); }
            C3_Point(c, pp, x, y + top, T);
            uv[0] = 0; uv[1] = 0; uv[2] = (float)rep; uv[3] = 0; uv[4] = (float)rep; uv[5] = (float)(rep * 0.4); uv[6] = 0; uv[7] = (float)(rep * 0.4);
            for (q = 0; q < 7; q++) C3_QuadTint(c, P8[(q + 1) % 7], P8[q], I8[q], I8[(q + 1) % 7], 0xff5ab04au, t, uv, 0xff4a9a3cu);   /* (the bank, a little darker) */
            uv[4] = (float)(rep * 0.5); uv[5] = (float)rep; uv[6] = (float)(rep * 0.5); uv[7] = (float)rep;
            for (q = 0; q < 7; q++) C3_QuadTint(c, I8[(q + 1) % 7], I8[q], T, T, 0xff5ab04au, t, uv, 0xff58b040u);   /* (the crown) */
            {   int e, ne = (s >> 20) % 3 ? 1 + (int)(r / 450) : 0; for (e = 0; e < ne; e++) { unsigned h = s * (e + 3) * 2654435761u; double an = (h >> 8) % 628 / 100.0, rr = r * 0.45 * ((h >> 16) % 100) / 100.0;   /* (sedge and reeds on it) */
                C3_MarshSprite(c, pp + rr * cos(an) / c->L, x + rr * sin(an), y + top * (1 - rr / r) * 0.8 - 6, (h >> 4) % 5 ? 3 : 1, h, ra); } } } }
    {   int nb = (int)(w * c->L / (fabs(u0) > 6000 && fabs(u1) > 6000 ? 3000000.0 : 900000.0) + ((s >> 12) % 1000) / 1000.0); if (nb > 6) nb = 6;   /* (cattails and reeds standing in the open water, now and then a dead snag) */
        for (j = 0; j < nb; j++) { double f, pp, x, a0, a1, tt, y; unsigned h;
            s = s * 1664525u + 1013904223u; f = 0.03 + 0.94 * ((s >> 8) / 16777216.0); s = s * 1664525u + 1013904223u; pp = k + 0.02 + 0.96 * ((s >> 8) / 16777216.0); h = s * 2246822519u;
            tt = pp - k; a0 = u0 + (v0 - u0) * tt; a1 = u1 + (v1 - u1) * tt; y = w0 + (w1 - w0) * tt; x = a0 + (a1 - a0) * f;
            if (fabs(x) < 900) continue;
            for (m = 0; m < na; m++) { double dx = x - at[m][1], dz = (pp - at[m][0]) * c->L; if (dx * dx + dz * dz < at[m][2] * at[m][2]) break; } if (m < na) continue;
            C3_MarshSprite(c, pp, x, y - 8, (h >> 6) % 23 == 0 && fabs(x) > 1400 ? 2 : (h >> 6) % 3 ? 0 : 3, h, ra); } } }   /* (six sides, facing out and up - one face each: the
                                                                                     mesh's budget; tinted bright green: grass, not sand) */
static double C3_SeaDrop(int k) { return 1700.0 + 500.0 * (0.5 + 0.5 * sin(k * 0.19 + 0.6 * sin(k * 0.053))); }
static void C3_SeaCliffRow(const RxAssets *ra, const RoadSection *sec, int k, int h, int side, C3Row *row)
{
    int m, c = 0, i; double sg = side ? 1 : -1, L;
    if (!(m = C3_SideCells(ra, sec, k, h, side, C3_GSEACLIFF))) return;
    while (c < 4 && !(m & (1 << c))) c++;
#define C3_HP(i) (side ? 8 + (i) : 6 - (i))
    L = row->h[C3_HP(c + 1)] - C3_SeaDrop(k);
    if (!getenv("RR_OLDSEAEASE")) {   /* (near a beach's water - painted WATER / SURF, no sea cliff - the drop eases to the beach's own level over C3_SEAEASE pieces: the sea there a step lower
                                         than the beach's, user notes 2026-12-15 Peninsula 4070 "raise the water here to match its neighbour beach water level", 4479 "raise this water to match") */
        int j, d = 0;
#define C3_SEAEASE 40
#define C3_BEACHW(q) ((q) >= 0 && !C3_ExtSideHas(ra, (q), h, side, C3_GSEACLIFF) && (C3_ExtSideHas(ra, (q), h, side, C3_GWATER) || C3_ExtSideHas(ra, (q), h, side, C3_GSURF)))
        for (j = 1; j <= C3_SEAEASE && !d; j++) if (C3_BEACHW(k - j) || C3_BEACHW(k + j)) d = j;
#undef C3_BEACHW
        if (d) { double t = (double)d / C3_SEAEASE, s = t * t * (3 - 2 * t), dr = C3_SeaDrop(k); L = row->h[C3_HP(c + 1)] - (110 + (dr - 110) * s); } }
    for (i = c + 2; i <= 6; i++) row->h[C3_HP(i)] = L - 120;
    {   double u0 = row->u[C3_HP(c + 1)], u1 = row->u[C3_HP(c + 2)], w = fabs(u1 - u0), in = w * 0.7;   /* (the face: steep, not sheer) */
        if (w - in > 320) in = w - 320;
        row->u[C3_HP(c + 2)] = u1 - sg * in; }
#undef C3_HP
    row->sm[side] = (unsigned char)(0x1f & ~((2u << c) - 1)); row->wm[side] |= 16; row->wl[side] = L;
}
static void C3_WaterRow(const RxAssets *ra, const RoadSection *sec, int k, int h, int side, C3Row *row)   /* the side's water cells: row->wm (bits 1..4), wl the far end's height
                                                                                                         (flat, where it lies: user, 2026-11-19 - 500 deeper "looks odd") */
{
    row->wm[side] = (unsigned char)C3_SideWater(ra, sec, k, h, side); row->wl[side] = row->h[side ? 14 : 0];
}
static double C3_GutDip(void);
static void C3_EdgeStyle(const RxAssets *ra, int k, int h, int side, double *kmul, double *roll, double *gw, double *gd);
/* the houses' back row (user, 2026-12-15 "where there are suburb houses can you do another set of houses behind the p1 houses to give the neighbour depth. feel free to push the
   walls out abit"): on a side with houses (the Buildings list's suburbs or houses - C3_CabCode) the ground past P2 (row points 0..2 / 12..14: P3's hedges, the walls) is pushed
   C3_HOUSEPUSH further out, eased in and out over C3_HOUSEEASE pieces either side.  RR_OLDHOUSEPUSH=1 off */
#define C3_HOUSEPUSH 1700.0
#define C3_HOUSEEASE 12
static int C3_CabCode(const RxAssets *ra, int k, int h, int side);   /* (below) */
static int C3_HouseCode(int code);   /* (below) */
static double C3_HousePush(const RxAssets *ra, int k, int h, int side)
{   static const RxAssets *cra; static const void *cext; static int cn, old = -1; static float *w;
    if (old < 0) old = getenv("RR_OLDHOUSEPUSH") != NULL;
    if (old || !ra || !ra->ext || k < 0 || k >= ra->next) return 0;
    if (cra != ra || cext != (const void *)ra->ext || cn != ra->next) { int n = ra->next, q, j, d; unsigned char *raw;
        free(w); w = (float *)calloc((size_t)n * 4, sizeof(float)); raw = (unsigned char *)calloc((size_t)n * 4, 1); cra = ra; cext = ra->ext; cn = n;
        if (!w || !raw) { free(w); free(raw); w = NULL; return 0; }
        for (q = 0; q < 4; q++) for (j = 0; j < n; j++) raw[q * n + j] = (unsigned char)C3_HouseCode(C3_CabCode(ra, j, q >> 1, q & 1));
        for (q = 0; q < 4; q++) for (j = 0; j < n; j++) { float m = 0; for (d = -C3_HOUSEEASE; d <= C3_HOUSEEASE; d++) if (j + d >= 0 && j + d < n && raw[q * n + j + d]) { float v = 1.0f - (float)abs(d) / (C3_HOUSEEASE + 1); if (v > m) m = v; } w[q * n + j] = m; }
        free(raw); }
    return w ? C3_HOUSEPUSH * w[((h & 1) * 2 + (side & 1)) * cn + k] : 0; }
#define C3_SWSLIM 0.45
static double C3_SierraSlim(const RxAssets *ra, const RoadSection *sec, int k, int h, int side)   /* the Sierra's old concrete footpaths, now gravel (C3_CellOverride): how much of the way in the shoulder's outer edge comes, 0 .. C3_SWSLIM,
                                                                     eased over 4 pieces at the ends of a stretch (user 2026-12-27 "can you make it slimmer and put some safety rails"); RR_OLDSIERRAWALK=1 none */
{   static int old = -1; int j, d = 4; double f; if (old < 0) old = getenv("RR_OLDSIERRAWALK") != NULL;
    if (old || g_c3GroundTrack != 2 || !ra || !ra->ext || ra->nground <= C3_GGRAVEL || !(C3_SideCells(ra, sec, k, h, side, C3_GCONCRETE) & 1)) return 0;
    for (j = 1; j <= 4 && d == 4; j++) if (k - j < 0 || k + j >= ra->next || !(C3_SideCells(ra, sec, k - j, h, side, C3_GCONCRETE) & 1) || !(C3_SideCells(ra, sec, k + j, h, side, C3_GCONCRETE) & 1)) d = j - 1;
    f = d / 4.0; return C3_SWSLIM * f * f * (3 - 2 * f); }
static void C3_SectionAt(const RxAssets *ra, const RoadSection *sec, int k, int h, double ofs, C3Row *row)   /* (piece k's: its sides' own kinds; the editor's heights -
                                                                                                         RrcExtra.lift: the curb's top, the verge's outer edge - an open-road
                                                                                                         side's flat ground beyond with it) */
{
    int side, i;
    C3_SectionK(sec, ofs, row, C3_SideKind(ra, sec, k, h, 0), C3_SideKind(ra, sec, k, h, 1), C3_SideEd(ra, sec, k, h, 0), C3_SideEd(ra, sec, k, h, 1));
    for (side = 0; side < 2; side++) { int sk = C3_SideKind(ra, sec, k, h, side); double km, rl, gw, gd, sg = side ? 1 : -1;   /* (the curb's style: C3_EdgeStyle) */
        if (sk != SEC_OPEN && sk != SEC_PROFILE) continue;
        C3_EdgeStyle(ra, k, h, side, &km, &rl, &gw, &gd);
        if (km != 1) for (i = 1; i <= (sk == SEC_OPEN ? 6 : 2); i++) row->h[side ? 8 + i : 6 - i] *= km;
        if (rl > 0) { row->u[side ? 9 : 5] += sg * rl; if ((row->u[side ? 10 : 4] - row->u[side ? 9 : 5]) * sg < 0) row->u[side ? 10 : 4] = row->u[side ? 9 : 5]; } }
    if (!ra || !ra->ext || k < 0 || k >= ra->next) return;
    for (side = 0; side < 2; side++) { const short *L = ra->ext[k].lift[h & 1][side]; int sk = C3_SideKind(ra, sec, k, h, side);
        if (!(L[0] | L[1]) || (sk != SEC_OPEN && sk != SEC_PROFILE)) continue;
        row->h[side ? 9 : 5] += L[0]; row->h[side ? 10 : 4] += L[1];
        if (sk == SEC_OPEN) for (i = 3; i <= 6; i++) row->h[side ? 8 + i : 6 - i] += L[1]; }
    for (side = 0; side < 2; side++) { double f = C3_SierraSlim(ra, sec, k, h, side); if (f > 0) { int e = side ? 9 : 5, o = side ? 10 : 4; row->u[o] += (row->u[e] - row->u[o]) * f; } }
    for (side = 0; side < 2; side++) { double pu = C3_HousePush(ra, k, h, side); if (pu > 0) for (i = 0; i <= 2; i++) row->u[side ? C3_NP - 1 - i : i] += (side ? 1 : -1) * pu; }   /* (room for the
                                                                     houses' back row: the ground past P2 - the hedges, the walls - further out) */
    for (side = 0; side < 2; side++) { C3_WaterRow(ra, sec, k, h, side, row); C3_HoleRow(ra, sec, k, h, side, row); C3_CliffRow(ra, sec, k, h, side, row); C3_SeaCliffRow(ra, sec, k, h, side, row); }
    {   static int r0 = -2, r1 = -1; if (r0 == -2) { r0 = -1; if (getenv("RR_ROWLOG")) sscanf(getenv("RR_ROWLOG"), "%d %d", &r0, &r1); }   /* (test switch RR_ROWLOG="<from> <to>": those pieces' cross-sections) */
        if (r0 >= 0 && k >= r0 && k <= r1) { char b[600], *w = b; w += sprintf(w, "rowlog %d%c ed %x/%x |", k, h ? 'B' : 'A', C3_SideEd(ra, sec, k, h, 0), C3_SideEd(ra, sec, k, h, 1));
            for (i = 0; i < C3_NP; i++) w += sprintf(w, " %.0f/%.0f", row->u[i], row->h[i]); LOG("%s", b); } }
}
/* the road edge's style (user, 2026-11-19: "more variations of side gutters and curbs. they should come out flat on P3D but done properly in T3D"; RrcExtra.gutter
   bits 2..4 the curb, 5..6 the gutter): the curb's height times kmul (standard 1, low 0.5, high 2, rolled 1 - its top roll units out from the road: a sloped face -
   flush 0), the gutter gw wide, gd deep (standard 45 / 6, wide 90 / 6, a deep channel 60 / 18) */
static void C3_EdgeStyle(const RxAssets *ra, int k, int h, int side, double *kmul, double *roll, double *gw, double *gd)
{
    int g = ra && ra->ext && k >= 0 && k < ra->next ? ra->ext[k].gutter[h & 1][side & 1] : 0, ks = (g >> 2) & 7, gs = (g >> 5) & 3;
    if (ks == 5) ks = 4;   /* (ASPHALT EDGE: flush, as FOREST EDGE - C3_AsphaltEdge) */
    static const double km[5] = { 1, 0.5, 2, 1, 0 }, gws[3] = { 45, 90, 60 }, gds[3] = { 6, 6, 18 };
    *kmul = ks < 5 ? km[ks] : 1; *roll = ks == 3 ? 45 : 0; *gw = gws[gs < 3 ? gs : 0]; *gd = gs == 2 ? gds[2] : C3_GutDip();
}
static double C3_Lift(const RxAssets *ra, int k, int h, int side, int i) { return ra && ra->ext && k >= 0 && k < ra->next ? ra->ext[k].lift[h & 1][side & 1][i] : 0; }   /* (RrcExtra.lift) */

/* ---- mesh ---- */
static unsigned C3_Colour(int mat, int kind, int k)
{
    static const unsigned base[] = { 0x3d6b3a, 0x4a7f3f, 0x5f7a3c, 0x6f8f52, 0xa8a8a0, 0xc8c8c0, 0x5a5a5e, 0x8a7a68 };
    unsigned c = base[mat];
    if (kind == SEC_OPEN && (mat == M_TERRAIN || mat == M_FAR)) c = 0x80807a;          /* town: paved ground */
    if (mat == M_ROAD && (k & 1)) c = 0x56565a;                                        /* alternate segments a little (shows the motion) */
    return 0xff000000u | ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);       /* RGB -> ABGR */
}

static void C3_Push(C3Course *c, const float *p, unsigned rgba)
{
    C3Vert *v;
    if (c->nv == c->cap) {   /* (grown only when both blocks could be: in the 32-bit address space a big doubling - 80 MB and more for a whole course -
                                can fail after a few races; the old code wrote on through the NULL it got back and crashed: user, 2026-11-15) */
        int nc = c->cap ? c->cap * 2 : 65536; C3Vert *nv2 = (C3Vert *)realloc(c->v, sizeof(C3Vert) * nc); int *np;
        if (nv2) c->v = nv2;
        np = nv2 ? (int *)realloc(c->vpiece, sizeof(int) * nc) : NULL;
        if (!np) { static int told; if (!told++) LOG("world3d: out of memory at %d vertices - the rest of this mesh is left out", c->nv); return; }   /* (the vertex dropped; the mesh so far stays) */
        c->vpiece = np; c->cap = nc; }
    c->vpiece[c->nv] = c->cur;
    v = &c->v[c->nv++];
    v->x = p[0]; v->y = p[1]; v->z = p[2]; v->u = 0; v->v = 0; v->rgba = rgba; v->tex = -1; v->ox = 0; v->oy = 0;
    if (c->tintFr && c->fr == c->tintFr) v->rgba = (rgba & 0xff0000ffu) | 0x00202000u;   /* (test: these frames' geometry drawn red) */
}

static unsigned C3_Shade(unsigned rgba, const float *a, const float *b, const float *d)
{
    /* Lambert with a fixed sun from the upper left front, ambient 0.55 */
    float e1[3], e2[3], n[3], l, sh; static const float sun[3] = { -0.35f, 0.85f, 0.4f };
    int i; unsigned out = rgba & 0xff000000u;
    for (i = 0; i < 3; i++) { e1[i] = b[i] - a[i]; e2[i] = d[i] - a[i]; }
    n[0] = e1[1] * e2[2] - e1[2] * e2[1]; n[1] = e1[2] * e2[0] - e1[0] * e2[2]; n[2] = e1[0] * e2[1] - e1[1] * e2[0];
    l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l <= 0) return rgba;
    if (n[1] < 0) l = -l;               /* face up */
    sh = (n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]) / l;
    sh = ((rgba | 0x01000000u) == 0xffffffffu) ? 0.85f + 0.15f * (sh > 0 ? sh : 0)   /* textured (alpha 254: a facade, below): the original is unlit, only a hint of shape */
                               : 0.55f + 0.45f * (sh > 0 ? sh : 0);
    for (i = 0; i < 3; i++) { float ch = (float)((rgba >> (i * 8)) & 0xff) * sh; out |= (unsigned)(ch > 255 ? 255 : ch) << (i * 8); }
    return out;
}

/* one quad: corners a, b (near row, left / right), cc, d (far row, right / left); tex = RxTex index (-1 flat); uv per corner in texture repeats */
static void C3_QuadTint(C3Course *c, const float *a, const float *b, const float *cc, const float *d, unsigned rgba, int tex, const float *uv, unsigned tint)   /* tint: textured faces (white = the texture as is) */
{
    const float *p[4]; int i, o[6] = { 0, 3, 1, 1, 3, 2 };
    unsigned s = C3_Shade(tex >= 0 ? tint : rgba, a, b, d);
    {   static int qp = -2; if (qp == -2) qp = getenv("RR_QUADLOG") ? atoi(getenv("RR_QUADLOG")) : -1;   /* (test switch RR_QUADLOG=<piece>: that piece's textured quads, corners) */
        if (qp >= 0 && c->cur == qp && tex >= 0 && c->skRa && tex < c->skRa->ntex) LOG("quadlog %d %s h %d | %.0f %.0f %.0f | %.0f %.0f %.0f | %.0f %.0f %.0f | %.0f %.0f %.0f", qp, c->skRa->tex[tex].name, c->fr == c->frameB,
            a[0], a[1], a[2], b[0], b[1], b[2], cc[0], cc[1], cc[2], d[0], d[1], d[2]); }
    p[0] = a; p[1] = b; p[2] = cc; p[3] = d;
    for (i = 0; i < 6; i++) {
        C3Vert *v;
        C3_Push(c, p[o[i]], s);
        v = &c->v[c->nv - 1];
        v->tex = (float)tex;
        if (uv) { v->u = uv[o[i] * 2]; v->v = uv[o[i] * 2 + 1]; }
    }
}
static void C3_QuadT(C3Course *c, const float *a, const float *b, const float *cc, const float *d, unsigned rgba, int tex, const float *uv) { C3_QuadTint(c, a, b, cc, d, rgba, tex, uv, 0xffffffffu); }
static void C3_Quad(C3Course *c, const float *a, const float *b, const float *cc, const float *d, unsigned rgba) { C3_QuadT(c, a, b, cc, d, rgba, -1, NULL); }
#define C3_GROUNDA 0xec000000u   /* vertex alpha 236: a ground strip's own textured quad (C3_Strip) - the world shader breaks up its picture's repeats (user, 2026-11-26 "less
                                    monotonous"); grass grows on it as on 255 (world3d.inc W3GrassCollect).  Sprites, props and the rest keep 255 */
static void C3_Mark(C3Course *c, int from, unsigned a)   /* vertices from .. now: vertex alpha a (a surface the shader knows), where it is still 255 */
{   int j; for (j = from; j < c->nv; j++) if ((c->v[j].rgba >> 24) == 0xff) c->v[j].rgba = (c->v[j].rgba & 0xffffffu) | (a << 24); }

/* a strip between two cross-section points (u, h) of piece k and the same two points of piece k + 1, textured with u across (0..1) and v along
   (0..1 per segment), or, vertical = 1, u along and v down the face */
static void C3_Span(C3Course *c, int k, double u0, double h0, double u1, double h1, double w0, double g0, double w1, double g1, unsigned rgba, int tex, int vertical)
{
    float a[3], b[3], cc[3], d[3], uv[8];
    C3_Point(c, k, u0, h0, a); C3_Point(c, k, u1, h1, b); C3_Point(c, k + 1, w1, g1, cc); C3_Point(c, k + 1, w0, g0, d);
    if (vertical) { uv[0] = 0; uv[1] = 1; uv[2] = 0; uv[3] = 0; uv[4] = 1; uv[5] = 0; uv[6] = 1; uv[7] = 1; }   /* a = foot, b = top (h1 > h0) */
    else { uv[0] = 0; uv[1] = 1; uv[2] = 1; uv[3] = 1; uv[4] = 1; uv[5] = 0; uv[6] = 0; uv[7] = 0; }
    C3_QuadT(c, a, b, cc, d, rgba, tex, uv);
}

/* the road surface of a carriageway: one quad per lane (rr_RoadsideStripDraw), textured with the track's lane strips (PieceTablePick: tbl_roadTexLanes[0..2] =
   PLAIN / WHITE / YELLOW; TEXG indexes 17..19): the white line is on a lane's left edge, the yellow line on the centre line (first lane right of it).
   The lane grid is anchored on the centre line: it starts lanesL whole lanes left of it (rr_RoadsideStripDraw / PieceTablePick count from there and give lane
   lanesL the yellow), so the centre line stays at lateral 0 - where the traffic keeps to - while a lane is being added on one side or the road narrows
   (fractional laneL / laneR).  Each lane is clipped to the lane edges of its end of the piece, u with it, so the lines keep their places. */
/* the gutter along a town street's curbs (C3_Roadside draws its concrete pan): C3_GUTW units of road beside the curb slope down to C3_GUTD below the road
   at the curb's foot (user, 2026-11-15: "make the city gutters dip a little bit") - the outermost lanes end in that slope (C3_Lanes, gut) */
#define C3_GUTW 45.0
#define C3_GUTD 6.0        /* (C3_Lanes: the road has gutters; how deep: C3_EdgeStyle) */
static double C3_GutDip(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDGUTTER") != NULL; return old ? C3_GUTD : 0; }   /* flat with the road (user 2026-12-22 "can you
                                                                     remove teh dip in the gutter please"); RR_OLDGUTTER=1: 6 below it at the curb, the City's kerbs 18 high */
#define C3_BUMPH 22.0   /* (a speed bump: its height, and its length along the road - SPDBUMP, C3_Lanes) */
#define C3_BUMPW 90.0
static double C3_FitMid(const C3Course *c, int k, int h); static int C3_FitInner(const C3Course *c, int k, int h);   /* (below) */
static double C3_Gap(const C3Course *c, int k, int h);   /* (below) */
static int C3_ForkTouch(const C3Course *c, int k);   /* (below, by C3_ForkGore) */
#define C3_JOINLINE 2500.0   /* (C3_JoinMerge: the centre lines this close) */
#define C3_YLINEW 40.0   /* (C3_Lanes: the yellow line drawn along a City fork's centre where its streets touch - the YELLOW lane picture's first C3_YLINEW / 250 across) */
static int C3_JoinMerge(const C3Course *c, int k)   /* split piece k is B running into its join with A, the centre lines closer than C3_JOINLINE: B's centre line is not yellow -
                                                         two yellow lines side by side ran into each other (user note 2026-12-14 City 3262 "there shouldnt be two yellow lanes");
                                                         test switch RR_OLDJOINLINE=1 as before */
{   static int old = -1; int j; double g;
    if (old < 0) old = getenv("RR_OLDJOINLINE") != NULL;
    if (old || !c->frameB || k < 0 || k >= c->n || c->piece[k].layout != 2) return 0;
    if (c->piece[k].halfA.lanesL == 0 && !getenv("RR_OLDJOINLINE2")) return 0;   /* (A one-way, no yellow line of its own: B's stays - the Sierra's fork 1 had none left at its join, user note
                                                                                   2026-12-15 at 763 "the yellow lane should be the middle one but for some reason its not"; RR_OLDJOINLINE2=1 as before) */
    for (j = 1; j <= C3_SEPK && k + j < c->n && c->piece[k + j].layout == 2; j++) ;
    if (j > C3_SEPK || k + j >= c->n) return 0;   /* (not within C3_SEPK of the join) */
    g = C3_Gap(c, k, 1); return g < C3_JOINLINE; }
#define C3_ROLLH 13.0     /* the road's edge rolled down into the gravel beside it (user 2026-12-27 "make the road curve down to meet the gravel"): so deep at the edge, */
static const double k_c3RollW[3] = { 0, 40, 105 }, k_c3RollF[3] = { 1, 0.32, 0 };   /* ... this far in, this much of it */
static double C3_RollZ(double x) { return x >= k_c3RollW[2] ? 0 : x >= k_c3RollW[1] ? k_c3RollF[1] * (k_c3RollW[2] - x) / (k_c3RollW[2] - k_c3RollW[1]) : 1 - (1 - k_c3RollF[1]) * x / k_c3RollW[1]; }
static void C3_Lanes(C3Course *c, int k, const RoadSection *s0, double o0, const RoadSection *s1, double o1, const RxAssets *ra, double gut)
{
    int nl = (int)s0->lanesL + (int)s0->lanesR, j, fh = s0 == &c->piece[k].halfB, fs = c->piece[k].layout == 2 ? C3_FitInner(c, k, fh) : -1;   /* (split pieces only: the join's row is the
                                                                     first single piece's start - its lanes whole) */
    double fm0 = 0, fm1 = 0;   /* (a bfit fork: the lanes end at the line half way to the other half too - user, 2026-11-21 "these are overlapping awkwardsly and clipping ...
                                  the original does not do this": both roads' lanes lay over each other where they part, each with all its lines) */
    if (fs >= 0) { fm0 = C3_FitMid(c, k, fh) - o0; fm1 = C3_FitMid(c, k + 1 <= c->n ? k + 1 : k, fh) - o1; }
    double l0 = -250.0 * s0->lanesL, w0 = 250;   /* rr_RoadsideStripDraw: lanes of a fixed 250 units (lane record +0x24 = scale * 0xfa); one grid for the whole piece */
    l0 += s0->laneEdgeL + s0->laneL * (250.0 / 256);   /* the centre line = left lane edge + laneL (8.8 lanes): 0 on carriageway A, but a split road's B lies off its own
                                                        centre (Sierra: lanes 250..750, laneL 0; Peninsula: 0..750, laneL 1) - its centre line is 250 */
    /* a lane being added counts from the next piece on (lanesR rounds up its laneR) while this piece's far end already reaches into it - Sierra 882: 3
       whole lanes (to 500), far lane edge 541: the wedge between had no road (a hole along the new lane).  The grid covers the lanes of both ends
       (each lane is clipped to the lane edges of each end, so the extra ones only fill what the edges reach) */
    double l1 = l0;   /* (the far end's grid: the next piece's centre line - the lines slant across a piece whose centre line moves, instead of a step at each piece: the Sierra's
                         4 lanes narrowing to 3 at 818 .. 826, user note 2026-12-15 "The road here is all messed up"; RR_OLDLANESLANT=1 as before) */
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDLANESLANT") != NULL;
        if (!old && (g_c3GroundTrack == 2 || g_c3GroundTrack == 1)) l1 = -250.0 * s0->lanesL + s1->laneEdgeL + s1->laneL * (250.0 / 256); }   /* (The City too: its centre line eased
                                                                     sideways where the road widens to the fork, 2944 .. 2953 - each piece's lines slanted, then stepped back at the next: user note
                                                                     2026-12-20 City 2948 "Why are these on an angled. the line should be a smooth line?") */
    {   int exL = (int)s1->lanesL - (int)s0->lanesL, exR = (int)s1->lanesR - (int)s0->lanesR;
        if (exL < 0) exL = 0;
        if (exR < 0) exR = 0;
        j = -exL; nl += exR;
        if (l1 != l0) { double er = s0->laneEdgeR > s1->laneEdgeR ? s0->laneEdgeR : s1->laneEdgeR; while (nl < 16 && (l0 + nl * w0 < er - 0.5 || l1 + nl * w0 < er - 0.5)) nl++; } }
    {   /* (the grid reaches the left road edge of either end: a split road's B can be widened left of its own centre line with no whole lane counted there - Pacific
           Highway's fork 1 B at 1694 .. 1696, laneL 1.0 but lanesL 0, edge 0, centre 250: the strip 0 .. 250 had no road, a hole one piece long before the join, user
           note 2026-12-13 "Can you fix this hole here?") */
        double el0 = s0->laneEdgeL > s0->edgeL ? s0->laneEdgeL : s0->edgeL, el1 = s1->laneEdgeL > s1->edgeL ? s1->laneEdgeL : s1->edgeL, elm = el0 < el1 ? el0 : el1;
        while (j > -16 && (l0 + j * w0 > elm + 0.5 || l1 + j * w0 > elm + 0.5)) j--; }
    for (; j < nl; j++) {
        double x0 = l0 + j * w0, x1 = x0 + w0, xf0 = l1 + j * w0, xf1 = xf0 + w0;
        double el0 = s0->laneEdgeL > s0->edgeL ? s0->laneEdgeL : s0->edgeL, er0 = s0->laneEdgeR < s0->edgeR ? s0->laneEdgeR : s0->edgeR;   /* (lanes end at the road edge too: */
        double el1 = s1->laneEdgeL > s1->edgeL ? s1->laneEdgeL : s1->edgeL, er1 = s1->laneEdgeR < s1->edgeR ? s1->laneEdgeR : s1->edgeR;   /*  (the road narrows the road only) */
        double n0 = x0 > el0 ? x0 : el0, n1 = x1 < er0 ? x1 : er0;   /* near end (piece k), clipped */
        double f0 = xf0 > el1 ? xf0 : el1, f1 = xf1 < er1 ? xf1 : er1;   /* far end (piece k + 1) */
        int tex = -1, cob = 0, m0 = c->nv, midU = 0;
        if (fs >= 0) {   /* (the gutter tests below keep the road's own edges: no gutter at the cut) */
            if (fs) { if (n1 > fm0) n1 = fm0; if (f1 > fm1) f1 = fm1; } else { if (n0 < fm0) n0 = fm0; if (f0 < fm1) f0 = fm1; } }
        if (ra) {   /* PieceTablePick: finish line (half flag 0x20) -> g_roadTexFinish; start grid (kind flags 8 / 0x10) -> tbl_roadTexStart[v]; cross street
                       (0x20) -> tbl_roadTexPlain (plain); else tbl_roadTexLanes[v] (TEXG index = (address - 0x4c3c9c) / 4).  v: lane 0 plain, lane lanesL
                       yellow; while the left side is fractional lanes 0..1 plain (the line of the lane being added is not drawn yet); the lanes past
                       a fractional right side plain; else white */
            int v = 0;
            if (j > 0) {
                if (j == (int)s0->lanesL) v = fh && c->piece[k].layout == 2 && C3_JoinMerge(c, k) ? 1 : 2;   /* (B about to join A: its centre line white - one yellow line, A's) */
                else if ((s0->laneL & 0xff) != 0 && j <= 1) v = 0;
                else if ((s0->laneR & 0xff) == 0) v = 1;
                else v = (s0->laneR >> 8) + (int)s0->lanesL > j;
            }
            if (s0->half & 0x20) tex = ra->global[9];
            else if (s0->kindFlags & 0x18) tex = ra->global[13 + v];
            else if (s0->kindFlags & 0x20) tex = ra->global[5];
            else tex = ra->global[17 + v];
            if (tex < 0) tex = ra->global[17 + v];
            if (ra->ext && k >= 0 && k < ra->next) {   /* the editor's road surface (RrcExtra.road: the lanes left / right of the centre line) */
                unsigned rv = ra->ext[k].road[s0 == &c->piece[k].halfB][j < (int)s0->lanesL ? 0 : 1];
                if (j >= 0 && j < 8 && ra->ext[k].lane[s0 == &c->piece[k].halfB][j]) rv = ra->ext[k].lane[s0 == &c->piece[k].halfB][j];   /* (this lane's own: RrcExtra.lane) */
                if ((rv & (RRC_BAND | RRC_TEXG)) == (RRC_BAND | RRC_TEXG) && ra->global[(rv >> 2) & 63] >= 0) tex = ra->global[(rv >> 2) & 63];
                else if ((rv & (RRC_BAND | RRC_GEN | RRC_TEXG)) == (RRC_BAND | RRC_GEN) && (int)(rv & 0xff) < ra->nroad) { tex = ra->road0 + (int)(rv & 0xff); cob = 1 + (int)(rv & 0xff); } }   /* (an extra surface: ground_art.h k_c3Road - COBBLE) */
        }
        {   static int old = -1; if (old < 0) old = getenv("RR_OLDPLAINLANE") != NULL;
            midU = !old && g_c3GroundTrack == 1 && ra && c->piece[k].layout == 2 && tex == ra->global[17] && ra->global[18] >= 0 && (fh ? j <= 0 : j > 0);
            if (midU) tex = ra->global[18]; }
        if (getenv("RR_TESTNOLANEB") && fh && c->piece[k].layout == 2 && j == atoi(getenv("RR_TESTNOLANEB"))) continue;   /* (test: B's lane j left out) */
        if (g_c3GroundTrack == 1 && !getenv("RR_OLDPLAINLANE") && ra && fh && fs == 0 && n1 - n0 > 0.5 && n0 <= el0 + 0.01 && f0 <= el1 + 0.01 && s0->kind == SEC_OPEN && C3_Gap(c, k, 1) < 1800.0 /* (C3_MERGEGAP) */) {   /* (B's lane at its edge facing A where the streets
                                                                     meet: on out to the line half way to A - the road surface there, C3_Strip's merge cells, came tinted as footpath, a purple-brown
                                                                     band down the join: user note 2026-12-14 City 3262; RR_OLDPLAINLANE=1 as before) */
            static int oe = -1; int xn = 1, xf = 1; if (oe < 0) oe = getenv("RR_OLDMERGEEND") != NULL;
            if (!oe) {   /* (only the end shared with a piece that runs on to the line as well: where the streets part again its next piece's lane starts at the kerb, the
                            gutter dipping there - this piece's far row flat out to the line stood over it, a black wedge across B's lane: user note 2026-12-20 City 2997 "seems
                            angled can you fix the heights here and smooth them out"; RR_OLDMERGEEND=1 as before) */
                if (k > 0 && c->piece[k - 1].layout == 2 && C3_Gap(c, k - 1, 1) >= 1800.0) xn = 0;
                if (k + 1 < c->n && c->piece[k + 1].layout == 2 && C3_Gap(c, k + 1, 1) >= 1800.0) xf = 0; }
            if (xn && fm0 < n0) n0 = fm0; if (xf && fm1 < f0) f0 = fm1;
            if (tex == ra->global[17] || tex == ra->global[18]) { tex = ra->global[18]; midU = 1; } }   /* (its picture's middle: no edge line stretched across) */   /* (The City's split street: a PLAIN lane on its side facing the other road - fork B's left lane, mid-street once the roads
                                                   meet - in the WHITE lane's picture, its middle clear of the line: the PLAIN picture is purpler, a dark band down the join,
                                                   user note 2026-12-14 City 3262 "that shape in the road doesnt make sense"; RR_OLDPLAINLANE=1 as before) */
        {   static int lg = -2, a0, a1; if (lg == -2) { const char *e = getenv("RR_LANELOG"); lg = e && sscanf(e, "%d %d", &a0, &a1) == 2; }   /* (test switch RR_LANELOG="<from> <to>": each lane drawn) */
            if (lg > 0 && k >= a0 && k <= a1) LOG("lanelog k %d h %d j %d tex %d n %.0f..%.0f f %.0f..%.0f o %.0f %.0f lanesL %d lanesR %d laneL %d laneR %d fs %d g17 %d g18 %d", k, fh, j, tex, n0, n1, f0, f1, o0, o1,
                (int)s0->lanesL, (int)s0->lanesR, (int)s0->laneL, (int)s0->laneR, fs, ra ? ra->global[17] : -1, ra ? ra->global[18] : -1); }
        if (n1 - n0 < 0.5 && f1 - f0 < 0.5) continue;   /* the lane is off the road at both ends */
        if (n1 < n0) n1 = n0;
        if (f1 < f0) f1 = f0;
        {   float a[3], b[3], cc[3], d[3], uv[8], e = (ra && tex >= 0 && tex < ra->ntex && ra->tex[tex].w > 0) ? 0.5f / ra->tex[tex].w : 0.0f;   /* u half a texel inside: the wrap must not bleed the line of the far edge into a lane that ends in the road */
            /* across the lane in up to 3 parts: the gutter's slope where the lane ends at a curb (gut > 0), the flat road between */
            double nx[8], fx[8], hy[8], hf[8]; int np = 0, q;
            int gl = gut > 0 && n0 <= el0 + 0.01 && f0 <= el1 + 0.01, gr = gut > 0 && n1 >= er0 - 0.01 && f1 >= er1 - 0.01; double gwl = C3_GUTW, gwr = C3_GUTW, gdl = gut, gdr = gut;
            if (gut > 0) { double km, rl; int hh = s0 == &c->piece[k].halfB; C3_EdgeStyle(ra, k, hh, 0, &km, &rl, &gwl, &gdl); C3_EdgeStyle(ra, k, hh, 1, &km, &rl, &gwr, &gdr);   /* (each side's gutter style) */
                if (ra && ra->ext && k < ra->next) { if ((ra->ext[k].gutter[hh][0] & 3) == 2) gl = 0; if ((ra->ext[k].gutter[hh][1] & 3) == 2) gr = 0; } }   /* ("gutter: none": the lane flat to the curb) */
            if (gl * gwl + gr * gwr >= (n1 - n0 < f1 - f0 ? n1 - n0 : f1 - f0)) gl = gr = 0;   /* (a lane narrower than its gutter: flat) */
            if (!gl && !gr && (c->roll[0][0] > 0 || c->roll[0][1] > 0 || c->roll[1][0] > 0 || c->roll[1][1] > 0)) {   /* (the road's edge beside gravel, rolled down - C3_RoadRoll: by how far each point is from the road's edges, whichever lanes that takes in) */
#define C3_CL(v, lo, hi) ((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))
                double bn[6], bf[6]; int nb = 0; nx[np] = n0; fx[np++] = f0;
                if (c->roll[0][0] > 0 || c->roll[0][1] > 0) for (q = 1; q < 3; q++) { bn[nb] = el0 + k_c3RollW[q]; bf[nb++] = el1 + k_c3RollW[q]; }
                if (c->roll[1][0] > 0 || c->roll[1][1] > 0) for (q = 2; q > 0; q--) { bn[nb] = er0 - k_c3RollW[q]; bf[nb++] = er1 - k_c3RollW[q]; }
                for (q = 0; q < nb; q++) { double vn = C3_CL(bn[q], nx[np - 1], n1), vf = C3_CL(bf[q], fx[np - 1], f1); if (vn - nx[np - 1] < 0.5 && vf - fx[np - 1] < 0.5) continue; if (n1 - vn < 0.5 && f1 - vf < 0.5) continue; nx[np] = vn; fx[np++] = vf; }
                nx[np] = n1; fx[np++] = f1;
#undef C3_CL
                for (q = 0; q < np; q++) { hy[q] = -c->roll[0][0] * C3_RollZ(nx[q] - el0) - c->roll[1][0] * C3_RollZ(er0 - nx[q]); hf[q] = -c->roll[0][1] * C3_RollZ(fx[q] - el1) - c->roll[1][1] * C3_RollZ(er1 - fx[q]); }
            } else {
            nx[np] = n0; fx[np] = f0; hy[np++] = gl ? -gdl : 0;
            if (gl) { nx[np] = n0 + gwl; fx[np] = f0 + gwl; hy[np++] = 0; }
            if (gr) { nx[np] = n1 - gwr; fx[np] = f1 - gwr; hy[np++] = 0; }
            nx[np] = n1; fx[np] = f1; hy[np++] = gr ? -gdr : 0; for (q = 0; q < np; q++) hf[q] = hy[q]; }
#define C3_LU(x) (float)((x) - x0 <= 0 ? e : ((x) - x0 >= w0 ? 1 - e : ((x) - x0) / w0))   /* u of lateral x in this lane */
#define C3_LUF(x) (float)((x) - xf0 <= 0 ? e : ((x) - xf0 >= w0 ? 1 - e : ((x) - xf0) / w0))   /* (at the far end) */
            for (q = 0; q + 1 < np; q++) {
                C3_Point(c, k, nx[q] + o0, hy[q], a); C3_Point(c, k, nx[q + 1] + o0, hy[q + 1], b); C3_Point(c, k + 1, fx[q + 1] + o1, hf[q + 1], cc); C3_Point(c, k + 1, fx[q] + o1, hf[q], d);
                uv[0] = C3_LU(nx[q]); uv[1] = 1; uv[2] = C3_LU(nx[q + 1]); uv[3] = 1; uv[4] = C3_LUF(fx[q + 1]); uv[5] = 0; uv[6] = C3_LUF(fx[q]); uv[7] = 0;
                if (midU) { int z; for (z = 0; z < 8; z += 2) uv[z] = 0.3f + 0.4f * uv[z]; }   /* (the WHITE picture's middle: no line) */
                if (s0->kindFlags & 0x10) { uv[1] = uv[3] = 0; uv[5] = uv[7] = 1; }   /* rr_RoadsideStripDraw swaps the near and far edges of a 0x10 piece: the crossing
                                                                                       after a junction is the one before it turned round (zebra at the junction, the lane lines after it) */
                if (cob == 4) { uv[5] = uv[7] = 0; uv[1] = uv[3] = 1; }   /* (a speed bump: its band once a piece, across its middle) */
                else if (cob) { double rep = c->L / (w0 > 1 ? w0 : 1), b0 = -fmod((k + 1) * rep, 64.0); uv[5] = uv[7] = (float)b0; uv[1] = uv[3] = (float)(b0 + rep); }   /* (cobbles: square, on from piece to piece) */
                C3_QuadT(c, a, b, cc, d, C3_Colour(M_ROAD, 0, k), tex, uv); }
#undef C3_LU
#undef C3_LUF
            {   /* which of the lane's two wheel ruts (70 and 180 units across it: render3d.h, the snow) lie by the road's edge, under the snow bank: none there - the low two bits of the vertex
                   green, set = a rut as ever, clear = none (user 2026-12-25 "remove the tyre path under the snowbank please, its partially visible") */
                int z, m = 3; if (x0 + 70 - el0 < 115 || er0 - x0 - 70 < 115) m &= ~1; if (x0 + 180 - el0 < 115 || er0 - x0 - 180 < 115) m &= ~2;
                for (z = m0; z < c->nv; z++) c->v[z].rgba = (c->v[z].rgba & ~0x300u) | ((unsigned)m << 8); }
            if (cob == 1 || cob == 2) C3_Mark(c, m0, cob == 2 ? 0xeb : 0xf0);
            if (cob == 4) {   /* a speed bump in the game: a hump C3_BUMPH high over the band, C3_BUMPW long, across the lane */
                double dp = C3_BUMPW * 0.5 / c->L, pm = k + 0.5, ua = (n0 + f0) * 0.5, ub = (n1 + f1) * 0.5, om = (o0 + o1) * 0.5; float q[3][2][3]; int r;
                for (r = 0; r < 3; r++) { double pp = pm + (r - 1) * dp, hh = r == 1 ? C3_BUMPH : 0; C3_Point(c, pp, ua + om, hh, q[r][0]); C3_Point(c, pp, ub + om, hh, q[r][1]); }
                uv[0] = 0; uv[1] = 0.42f; uv[2] = 1; uv[3] = 0.42f; uv[4] = 1; uv[5] = 0.58f; uv[6] = 0; uv[7] = 0.58f;
                C3_QuadT(c, q[0][0], q[0][1], q[1][1], q[1][0], C3_Colour(M_ROAD, 0, k), tex, uv); C3_QuadT(c, q[1][0], q[1][1], q[2][1], q[2][0], C3_Colour(M_ROAD, 0, k), tex, uv); }   /* (cobbles: vertex alpha 240 - render3d.h, each stone bumped and glossy; the rainbow road: 235, animated) */
        }
    }
    {   /* The City's fork where its streets touch (C3_MERGEGAP: B's lane facing A already runs on to the line half way between them): A all oncoming, B all ours (FORKS.md row 30)
           - that line is the street's centre line (user note 2026-12-20 City 3262 "this terrain looks messed up. the yellow should go to the middle of the join. 3 lanes left, 2 lanes
           right"): A's side up to it was the merge strip (C3_Strip's merge cells, 4 under the road), a darker wedge as the roads closed, and the yellow line only began on the one road
           after the join.  Now A's lane surface runs on to the line (the WHITE picture's middle, as B's), and the YELLOW picture's line lies along it on B's side.  RR_OLDJOINYELLOW=1 as before */
        static int old = -1; if (old < 0) old = getenv("RR_OLDJOINYELLOW") != NULL;
        if (!old && g_c3GroundTrack == 1 && ra && fs >= 0 && s0->kind == SEC_OPEN && (c->piece[k].halfA.laneR >> 8) == 0 && (c->piece[k].halfB.laneL >> 8) == 0 && C3_Gap(c, k, 1) < 1800.0 && (C3_ForkTouch(c, k) || (k + 1 < c->n && c->piece[k + 1].layout != 2))) {   /* (B's last piece too: its far end the join's row, no gore edges there; only
                                                                     whole lanes counted: B's last piece has 1 / 256 of one either side, its lanesL / lanesR rounded up; only
                                                                     where the streets touch - no gore rail between them, C3_ForkGore: beside the rails a yellow line on a one-way road's edge) */
            float a[3], b[3], cc[3], d[3], uv[8];
            if (!fh) {   /* (A: its road surface on from where its lanes end - its right lane edge, or the line half way to B where that is nearer - to where B's begin, the
                            line as B has it: on B's last piece A cut its lanes at 126 and B began at 250, the wedge between the merge strip's) */
                double e0 = s0->laneEdgeR < s0->edgeR ? s0->laneEdgeR : s0->edgeR, e1 = s1->laneEdgeR < s1->edgeR ? s1->laneEdgeR : s1->edgeR; int tw = ra->global[18] >= 0 ? ra->global[18] : ra->global[17];
                double t0 = C3_FitMid(c, k, 1), t1 = C3_FitMid(c, k + 1 <= c->n ? k + 1 : k, 1);   /* (B's line; the roads' frames as one where they touch) */
                if (fm0 < e0) e0 = fm0; if (fm1 < e1) e1 = fm1;
                if (t0 < fm0) t0 = fm0; if (t1 < fm1) t1 = fm1;
                if (k + 1 < c->n && c->piece[k + 1].layout != 2 && t0 < c->piece[k].halfB.laneEdgeL) t0 = c->piece[k].halfB.laneEdgeL;   /* (B's last piece: B's lanes start at its lane
                                                                     edge, 250, at its near end - not at the line, 124) */
                if (t0 < e0) t0 = e0; if (t1 < e1) t1 = e1;
                if (tw >= 0 && (t0 > e0 + 0.5 || t1 > e1 + 0.5)) {
                    C3_Point(c, k, e0 + o0, 0, a); C3_Point(c, k, t0 + o0, 0, b); C3_Point(c, k + 1, t1 + o1, 0, cc); C3_Point(c, k + 1, e1 + o1, 0, d);
                    uv[0] = 0.3f; uv[1] = 1; uv[2] = 0.7f; uv[3] = 1; uv[4] = 0.7f; uv[5] = 0; uv[6] = 0.3f; uv[7] = 0;
                    C3_QuadT(c, a, b, cc, d, C3_Colour(M_ROAD, 0, k), tw, uv); } }
            else if (ra->global[19] >= 0) {   /* (B: the yellow line, its lane picture's left edge, on B's left lane edge - at the join the one road's centre line, 250 - a hair
                                                 over B's lane there) */
                int ty = ra->global[19]; float e = ra->tex[ty].w > 0 ? 0.5f / ra->tex[ty].w : 0.0f, u1 = (float)(C3_YLINEW / 250.0); double y0 = s0->laneEdgeL, y1 = s1->laneEdgeL;
                if (k + 1 < c->n && c->piece[k + 1].layout != 2 && !getenv("RR_OLDJOINYEND")) y1 = s1->laneEdgeL + s1->laneL * (250.0 / 256);   /* (B's last piece: its far row is the one road's
                                                                     (halfA) - its centre line, not its left lane edge: the line ran off across A's lanes to A's left kerb, user notes 2026-12-20
                                                                     City 3262 "the yellow is going on an angle here"; RR_OLDJOINYEND=1 as before) */
                C3_Point(c, k, y0 + o0, 1, a); C3_Point(c, k, y0 + C3_YLINEW + o0, 1, b); C3_Point(c, k + 1, y1 + C3_YLINEW + o1, 1, cc); C3_Point(c, k + 1, y1 + o1, 1, d);
                uv[0] = e; uv[1] = 1; uv[2] = u1; uv[3] = 1; uv[4] = u1; uv[5] = 0; uv[6] = e; uv[7] = 0;
                C3_QuadT(c, a, b, cc, d, C3_Colour(M_ROAD, 0, k), ty, uv); } } }
    if (fs == 1 && !fh && !getenv("RR_NOSEAMSTRIP")) {   /* (a bfit fork's A: a strip of road just under the edge it shares with B - two meshes side by side, B's pieces a little along A's: sky showed
                               through the seam between them) */
        double e0 = s0->laneEdgeR < s0->edgeR ? s0->laneEdgeR : s0->edgeR, e1 = s1->laneEdgeR < s1->edgeR ? s1->laneEdgeR : s1->edgeR; float a[3], b[3], cc[3], d[3];
        C3_Point(c, k, e0 - 60 + o0, -3, a); C3_Point(c, k, e0 + 60 + o0, -3, b); C3_Point(c, k + 1, e1 + 60 + o1, -3, cc); C3_Point(c, k + 1, e1 - 60 + o1, -3, d);
        C3_Quad(c, a, b, cc, d, C3_Colour(M_ROAD, 0, k));
    }
}

static double C3_Dist(const float *a, const float *b) { double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrt(x * x + y * y + z * z); }

/* cross-section strips, skipping the spans drawn elsewhere (road; for SEC_OPEN with textures the curb / sidewalk spans); tex[span] >= 0 = textured
   (u across the span, v along the road, one repeat per segment), else flat colour */
#define C3_ALONG 4.0f
/* dirt ground (user, 2026-11-14: "render dirt terrain make it look more like dirt terrain and put rocks and stuff maybe in it"): a ground texture
   whose average colour is brown - red over green over blue, not too pale (sand) nor green (grass) - once per texture (RxTex.gkind) */
/* ground pictures whose HD picture was redone without the band of road painted in at its side (user, 2026-11-19: "remove the baked in street blend" -
   analysis\redwood\retex.py): dirt (C3_TexDirt), no band (C3_TexBaked) whatever the original's pixels say */
static int C3_TexRedone(const char *n) { return !strcmp(n, "SAND") || !strcmp(n, "DARK1L"); }
/* a green ground kept neat - mowed, no grass tufts on it (world3d.inc W3GrassCollect; the editor's Ground marks): HILL14B (user, 2026-11-22: "remove the tuffs. this
   grass is neat and mowed") */
static int C3_TexMowed(const RxAssets *ra, int t)
{
    static const char *const mowed[] = { "HILL14B" }; int i;
    if (!ra || t < 0 || t >= ra->ntex) return 0;
    if (ra->nground > C3_GLAWN && t == ra->ground0 + C3_GLAWN) return 1;   /* (LAWN: a mowed front lawn - no long tufts over the driveways: user, 2026-11-29) */
    for (i = 0; i < (int)(sizeof mowed / sizeof mowed[0]); i++) if (!_stricmp(ra->tex[t].name, mowed[i])) return 1;
    return 0;
}
static int C3_TexDirt(const RxAssets *ra, int t)
{
    RxTex *x; unsigned *px; double r = 0, g = 0, b = 0; int i, n = 0;
    if (!ra || t < 0 || t >= ra->ntex) return 0;
    x = (RxTex *)&ra->tex[t];
    if (x->gkind) return x->gkind == 1;
    x->gkind = 2;
    if (C3_TexRedone(x->name)) { x->gkind = 1; return 1; }   /* (redone as plain dirt / sand: the shader's bumps - user, 2026-11-19 "give it a bump mapping finish") */
    if (x->gen || !(px = RX_Rgba(ra, x))) return 0;
    for (i = 0; i < x->w * x->h; i += 2) if (px[i] >> 24) { r += px[i] & 255; g += (px[i] >> 8) & 255; b += (px[i] >> 16) & 255; n++; }
    free(px);
    if (n) { r /= n; g /= n; b /= n; if (r > g * 1.03 && g > b * 1.08 && r - b > 22 && r + g + b < 3 * 175 && r + g + b > 3 * 45) x->gkind = 1; }
    return x->gkind == 1;
}
/* a rock lying on the dirt: a low dome of NS sides, jittered, half sunk (vertex alpha 238: render3d.h shades it by its facets), at piece position p,
   lateral x, ground height y; size r (lateral units), seed s */
static int C3_ObRoom(C3Course *c);
static int C3_OldObstB(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDOBSTB") != NULL; return old; }   /* (RR_OLDOBSTB=1: a fork's B has no solid things, as before) */
static void C3_Obst(C3Course *c, double p, double x, double r);
static int C3_RailCrash(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDRAILCRASH") != NULL; return old; }   /* (guard / sand rails: a crash line only with RR_OLDRAILCRASH=1) */
static void C3_ObstLine(C3Course *c, int k, double x0, double x1, double r)   /* a rail, a wall: solid along it, piece k (x0) .. k + 1 (x1), every sixth of a piece (user 2026-12-13
                                                                     "all props, 3d or normal should act like obstacles") */
{   int q; for (q = 0; q < 6; q++) { double t = (q + 0.5) / 6.0; C3_Obst(c, k + t, x0 + (x1 - x0) * t, r); } }
#define C3_OBSNOW 5000.0   /* (a radius this much over: snow - a snowman, a drift; ridden into, a burst of snow: world3d.inc RR_ObstacleAt) */
static void C3_ObstSnow(C3Course *c, double p, double x, double r) { C3_Obst(c, p, x, r + C3_OBSNOW); }
static struct { double p, x, off, hw, ht; int on; } g_c3Pic;   /* (the picture C3_BillboardEx just stood at (p, x): its foot's middle's offset from x, the foot's half width, the picture's
                                                                     height above the ground - the hitbox C3_Obst gives the thing there; user notes 2026-12-16 Pacific Highway 52 "the rock hit box
                                                                     should cover the actual sprite width and height", "can you check all sprites and align their hitboxes"; RR_OLDPICHIT=1 as before) */
static int C3_PicFoot(const RxTex *tx, int ay, int *c0, int *c1)   /* a picture's foot: the columns c0..c1 with something in them in its bottom band (the lowest 6 % of what stands above
                                                                     its ground line ay - a tree's trunk, a post, all of a rock or a bin); 0 = see-through there */
{   int w = tx->w, h = tx->h, gy = ay > 0 && ay < h ? ay : h, band = gy * 6 / 100, y, cc, lo = w, hi = -1;
    if (w <= 0 || h <= 0) return 0;
    if (band < 2) band = 2; if (band > gy) band = gy;
    if (!tx->key || (!tx->bits && !tx->gen)) { *c0 = 0; *c1 = w - 1; return 1; }
    for (cc = 0; cc < w; cc++) { int n = 0;   /* (a column solid through at least half the band: a trunk, a post, a rock - not leaves or grass strewn at its foot) */
        for (y = gy - band; y < gy; y++) n += tx->bits ? tx->bits[y * w + cc] != 0 : (tx->gen[y * w + cc] >> 24) >= 128;
        if (n * 2 >= band) { if (cc < lo) lo = cc; if (cc > hi) hi = cc; } }
    if (hi < lo) return 0;
    *c0 = lo; *c1 = hi; return 1; }
static int g_c3ObstOnRoad;   /* (1 around C3_RoadObstacles' things: meant to stand in the lanes - solid there.  The "never on A's road" rule below had made the Sierra's log piles, rocks, road
                                works and drifts pictures you rode through: user note 2026-12-17 Sierra 242 "is this an obstacle? cant see a hitbox"; RR_OLDROADOBSTSOLID=1 as that) */
/* where a road is kept clear of solid things at piece position p: its lanes, not the whole section - a City section's edge runs on over the footpath where the lanes narrow, so 186 bins,
   lamp posts, hydrants, benches on the pavement (level 5) were pictures you rode through: user 2026-12-22 "alot of the obstacles on the verge arent working as obstacles properly ...
   especially on city map".  RR_OLDOBSTEDGE=1: the section's edges, as before.  0 = no road there */
static int C3_ObstClear(const C3Course *c, double p, int h, double *lo, double *hi)
{   static int old = -1; int k = (int)floor(p), j; double e[2][2], t = p - k;
    if (old < 0) old = getenv("RR_OLDOBSTEDGE") != NULL;
    for (j = 0; j < 2; j++) { int q = j && k + 1 < c->n && c->piece[k + 1].layout == c->piece[k].layout ? k + 1 : k; const RoadSection *s = h ? &c->piece[q].halfB : &c->piece[q].halfA;
        e[j][0] = s->edgeL; e[j][1] = s->edgeR;
        if (!old && s->laneEdgeR > s->laneEdgeL) { if (s->laneEdgeL > e[j][0]) e[j][0] = s->laneEdgeL; if (s->laneEdgeR < e[j][1]) e[j][1] = s->laneEdgeR; } }
    if (old) t = 0;
    *lo = e[0][0] + (e[1][0] - e[0][0]) * t; *hi = e[0][1] + (e[1][1] - e[0][1]) * t; return *hi > *lo; }
static void C3_Obst(C3Course *c, double p, double x, double r)   /* something solid at piece position p, lateral x, radius r (carriageway A only: c->obH) */
{   int k = (int)floor(p); double ht = 0;
    if (g_c3Pic.on && g_c3Pic.p == p && g_c3Pic.x == x) { static int old = -1; if (old < 0) old = getenv("RR_OLDPICHIT") != NULL;   /* (the thing just drawn as a picture there) */
        g_c3Pic.on = 0;
        if (!old) { int sn = r >= C3_OBSNOW; ht = g_c3Pic.ht; x += g_c3Pic.off; r = (g_c3Pic.hw < 6 ? 6 : g_c3Pic.hw) + (sn ? C3_OBSNOW : 0); } }   /* (the picture's foot: where it stands; snow stays snow) */
    if ((c->obH && C3_OldObstB()) || k < 0 || k >= c->n) return;   /* (a fork's B too, tagged B - its props knocked nobody off: user 2026-12-18 "Props on road A or B should
                                                                     knock the rider off"; RR_OLDOBSTB=1 A only as before) */
    {   static int old = -1; double l0, l1; int on = C3_ObstClear(c, p, c->obH && c->piece[k].layout == 2, &l0, &l1); if (old < 0) old = getenv("RR_OLDOBSTONROAD") != NULL;   /* (never on carriageway A's road: ground drawn over it near
                                                                     a fork - the Sierra's 192..210 - put trunks across the lanes, the riders knocked off in the middle of the road: user
                                                                     2026-12-15 "Yes, AI too") */
        static int oldRo = -1; if (oldRo < 0) oldRo = getenv("RR_OLDROADOBSTSOLID") != NULL;
        if (!old && (!g_c3ObstOnRoad || oldRo) && on && x > l0 + 10 && x < l1 - 10 && r < 200) { static int lg = -1; if (lg < 0) lg = getenv("RR_OBSTDROPLOG") != NULL; if (lg) LOG("obstdrop: %.2f x %.0f r %.0f lanes %.0f..%.0f", p, x, r, l0, l1); return; } }   /* (test switch RR_OBSTDROPLOG=1) */
    if (!C3_ObRoom(c)) return;
    if (c->nob[k] >= C3_NOB && getenv("RR_OBSTDROPLOG")) LOG("obstfull: %.2f x %.0f", p, x);
    if (c->nob[k] < C3_NOB) { float *e = c->ob[k][c->nob[k]++]; e[0] = (float)p; e[1] = (float)x; e[2] = (float)r; e[3] = g_c3ObstBeach ? -1.0f : (float)ht; e[4] = c->obH ? 1.0f : 0.0f; } }   /* (e[3]: its height, 0 not known - the Hitboxes view) */
static int C3_ObRoom(C3Course *c)   /* (the per-piece tables: as long as the course) */
{   if (c->obN < c->n) { void *a = realloc(c->ob, sizeof *c->ob * c->n), *b = realloc(c->nob, c->n), *l = realloc(c->lp, sizeof *c->lp * c->n), *t = realloc(c->ntr, c->n), *pc = realloc(c->pc, sizeof *c->pc * c->n), *np = realloc(c->npc, c->n), *lw = realloc(c->lw, sizeof *c->lw * c->n), *sw = realloc(c->sw, sizeof *c->sw * c->n);
        if (!a || !b || !l || !t || !pc || !np || !lw || !sw) { free(a); free(b); free(l); free(t); free(pc); free(np); free(lw); free(sw); c->ob = NULL; c->nob = NULL; c->lp = NULL; c->ntr = NULL; c->pc = NULL; c->npc = NULL; c->lw = NULL; c->sw = NULL; c->obN = 0; return 0; }
        c->ob = a; c->nob = b; c->lp = l; c->ntr = t; c->pc = pc; c->npc = np; c->lw = lw; c->sw = sw; memset(c->lw + c->obN, 0, sizeof *c->lw * (c->n - c->obN)); memset(c->sw + c->obN, 0, sizeof *c->sw * (c->n - c->obN)); memset(c->nob + c->obN, 0, c->n - c->obN); memset(c->ntr + c->obN, 0, c->n - c->obN); memset(c->npc + c->obN, 0, c->n - c->obN);
        memset(c->lp + c->obN, 0, sizeof *c->lp * (c->n - c->obN)); c->obN = c->n; }
    return 1; }
static void C3_Perch(C3Course *c, double p, double x, double y)   /* a gull may sit here (a post's top, a wall's capstone): piece position p, lateral x, height y (carriageway A only) */
{   int k = (int)floor(p);
    if (c->obH || k < 0 || k >= c->n || !C3_ObRoom(c)) return;
    if (c->npc[k] < C3_NPERCH) { float *e = c->pc[k][c->npc[k]++]; e[0] = (float)p; e[1] = (float)x; e[2] = (float)y; } }
static int C3_PbSnow(unsigned col);   /* (below, with C3_PBox) */
static const RxAssets *g_c3PbRa; static int g_c3PbLogs;   /* (the props' materials, C3_PbMat - g_c3PbLogs: the wood is a log's - bark, LOGS) */
#include "stone_rocks.h"
static void C3_CkColour(const C3Course *c, int k, const RxAssets *ra, int t, double col[3], int *tex);   /* (below) */
static const float *C3_TexMean(const RxAssets *ra, int t);
static int C3_Stone(C3Course *c, double p, double x, double y, double r, unsigned s, unsigned rgba, int tex)   /* a stone modelled in Blender (user 2026-12-27 "THese little rocks can you also do these in blender too please and
                                                                     replace them": they were pale domes of 7 sides) in the cliffs' rock (cliffNTex, its relief: vertex alpha 252, u + 64) - on the Pacific Coast Highway most of the local
                                                                     cliffs' colour in it; by the sea its basalt.  0: not a stone's picture, the dome.  RR_OLDSTONES=1 as before */
{   static int old = -1; const RxAssets *ra = c->skRa; int kd, a, v, q, bas, k = (int)floor(p); double cs, sn, an, hy, col[3], ofs; unsigned h;
    if (old < 0) old = getenv("RR_OLDSTONES") != NULL;
    if (old || !ra || tex < 0 || !ra->cliffNTex) return 0;
    bas = ra->basaltTex > 0 && tex == ra->basaltTex - 1; if (!bas && tex != ra->rockTex) return 0;
    h = s * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    kd = r < 40 ? (int)(h % 6) : 6 + (int)(h % (C3_NSTONE - 6)); an = ((h >> 4) & 1023) * 6.2831853 / 1024; cs = cos(an); sn = sin(an); hy = 0.8 + 0.35 * (((h >> 14) & 63) / 63.0); ofs = ((h >> 20) & 255) / 256.0;
    for (q = 0; q < 3; q++) col[q] = ((rgba >> (q * 8)) & 255) / 255.0;
    if (!bas && g_c3GroundTrack == 5) { double lc[3]; int lt; const float *m; C3_CkColour(c, k < 0 ? 0 : k, ra, ra->ground0 + 5, lc, &lt);   /* (5: C3_GCLIFF) */
        if (lt == ra->cliffTex - 1 && (m = C3_TexMean(ra, lt)) != NULL) for (q = 0; q < 3; q++) lc[q] *= m[q] / C3_CKMEAN;
        for (q = 0; q < 3; q++) col[q] = col[q] * 0.35 + lc[q] * 0.72; }
    for (a = 0; a < k_c3StoneN[kd]; a++) { const short (*T)[4] = k_c3Stone[kd][a]; float P[3][3]; double e1[3], e2[3], nn[3], l, us = bas ? 160.0 : r < 40 ? 150.0 : 320.0; int ax;
        for (q = 0; q < 3; q++) { e1[q] = T[1][q] - T[0][q]; e2[q] = T[2][q] - T[0][q]; }
        nn[0] = e1[1] * e2[2] - e1[2] * e2[1]; nn[1] = e1[2] * e2[0] - e1[0] * e2[2]; nn[2] = e1[0] * e2[1] - e1[1] * e2[0]; l = sqrt(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]); if (l < 1) continue;
        for (q = 0; q < 3; q++) nn[q] = fabs(nn[q] / l);
        ax = nn[1] > 0.6 ? 1 : nn[0] > nn[2] ? 0 : 2;
        for (v = 0; v < 3; v++) { double lx = T[v][0] * 0.001 * r, lz = T[v][2] * 0.001 * r; C3_Point(c, p + (lx * sn + lz * cs) / c->L, x + lx * cs - lz * sn, y + T[v][1] * 0.001 * r * hy, P[v]); }
        for (v = 0; v < 3; v++) { double b = bas ? 1 : T[v][3] / 255.0 * (0.76 + 0.30 * nn[1]) * 1.12; unsigned o = bas ? 0xee000000u : 0xfc000000u; C3Vert *V; int m0 = c->nv;
            for (q = 0; q < 3; q++) { double z = 255 * b * col[q]; o |= (unsigned)(z > 255 ? 255 : z) << (q * 8); }
            C3_Push(c, P[v], o); if (c->nv == m0) return 1;
            V = &c->v[c->nv - 1]; V->tex = (float)(bas ? tex : ra->cliffNTex - 1); V->u = (float)((bas ? 0 : 64) + ofs + T[v][ax == 0 ? 2 : 0] * 0.001 * r / us); V->v = (float)(ofs * 3 - T[v][ax == 1 ? 2 : 1] * 0.001 * r / us); } }
    return 1; }
static void C3_Rock(C3Course *c, double p, double x, double y, double r, unsigned s, unsigned rgba, int tex)   /* (tex: the rock texture, -1 = flat colour) */
{
    if (tex < 0) tex = C3_PbSnow(rgba);   /* (a snowman, a drift: the snow picture - Sierra) */
    enum { NS = 7 }; float ring[NS][3], mid[NS][3], top[3]; double h = r * (0.45 + ((s >> 9) % 40) / 100.0), sq = 0.75 + ((s >> 3) % 50) / 100.0; int i, m0 = c->nv;
    if (r < 40 && c->detailEnd > 0 && c->cur >= c->detailEnd) return;   /* (far out in the live stretch: no pebbles - nobody sees them, and they were most of its vertices) */
    if (g_c3GroundTrack == 2 && r < 20 && fabs(x) > 1500) return;   /* (the Sierra: no pebbles where nobody sees them - it is close to the 16.7 M vertices a course can hold) */
    if (C3_Stone(c, p, x, y, r, s, rgba, tex)) return;
    for (i = 0; i < NS; i++) {
        double a = 6.2831853 * i / NS + ((s >> (i % 8)) & 7) * 0.05, j = 0.8 + (((s * (i + 3)) >> 11) % 40) / 100.0;
        C3_Point(c, p + sin(a) * r * j * sq / c->L, x + cos(a) * r * j, y - r * 0.08, ring[i]);
        C3_Point(c, p + sin(a) * r * j * sq * 0.62 / c->L, x + cos(a) * r * j * 0.62, y + h * (0.62 + (((s * (i + 7)) >> 13) % 20) / 100.0), mid[i]); }
    C3_Point(c, p, x + r * 0.08, y + h, top);
    for (i = 0; i < NS; i++) { int q = (i + 1) % NS;
        float u0 = (float)(i * 2.0 / NS + (s & 15) / 16.0), u1 = (float)((i + 1) * 2.0 / NS + (s & 15) / 16.0), w = (float)(r / (c->skRa && c->skRa->basaltTex > 0 && tex == c->skRa->basaltTex - 1 ? 160.0 : 40.0)), uv[8], ut[8];   /* (BASALT: a big picture, ~160 a repeat) */   /* (the texture round it: 2 turns, ~40 units a repeat) */
        uv[0] = u0 * w; uv[1] = w; uv[2] = u1 * w; uv[3] = w; uv[4] = u1 * w; uv[5] = w * 0.45f; uv[6] = u0 * w; uv[7] = w * 0.45f;
        ut[0] = u0 * w; ut[1] = w * 0.45f; ut[2] = u1 * w; ut[3] = w * 0.45f; ut[4] = (u0 + u1) * 0.5f * w; ut[5] = 0; ut[6] = ut[4]; ut[7] = 0;
        C3_QuadT(c, ring[i], ring[q], mid[q], mid[i], rgba, tex, tex >= 0 ? uv : NULL); C3_QuadT(c, mid[i], mid[q], top, top, rgba, tex, tex >= 0 ? ut : NULL); }
    C3_Mark(c, m0, 0xee);
}
/* the rocks of one dirt quad (piece k .. k + 1, across u0 .. u1 at heights h0 .. h1): pebbles to small rocks, now and then a boulder - the same
   wherever this piece is built (the live stretch too) */
/* the Pacific Coast Highway's red mountains (user note 2026-12-06 piece 3466: "replace these textures please here past this segment here - maybe the red mountains and cliffs, also
   make it more cliffy on both sides. use sprites for props to add more boulders and other things"): its walled stretch from the coast's end (3464) to level 3's finish (3683) - the
   game only - the cliff faces red sandstone (C3_Strip's rock facets tinted) and boulders and stones along the verges at the cliffs' feet (C3_Boulders) */
static int C3_RedRock(const C3Course *c, int k) { (void)c; return g_c3GroundTrack == 5 && k >= 3464 && k < 3683; }
static void C3_Rock(C3Course *c, double p, double x, double y, double r, unsigned s, unsigned col, int tex);   /* (below) */
static void C3_Boulders(C3Course *c, int k, double u0, double u1, double h0, double v0, double v1, double g0, int tex)   /* on a verge strip u0 .. u1 (row k) / v0 .. v1 (row k + 1): its outer
                                                                                                                       half, a boulder or two and some stones, red-brown */
{   unsigned s = (unsigned)k * 2246822519u ^ 0x5eed1234u; int i, n;
    if (c->noGround || fabs(u1 - u0) < 80) return;
    s ^= s >> 15; s *= 2654435761u; n = 2 + (int)((s >> 10) % 4);
    for (i = 0; i < n; i++) { double t, f, x, y, r, a0, a1; unsigned col; int g;
        s = s * 1664525u + 1013904223u; t = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u; f = 0.45 + 0.5 * ((s >> 8) / 16777216.0);
        a0 = u0 + (v0 - u0) * t; a1 = u1 + (v1 - u1) * t; x = a0 + (a1 - a0) * f; y = h0 + (g0 - h0) * t;
        s = s * 1664525u + 1013904223u; r = i == 0 && (s >> 24) < 150 ? 45 + (s >> 8) % 55 : 10 + (s >> 8) % 22;
        if (fabs(x - a1) < r) x = a1 - (a1 > a0 ? r : -r);
        g = 150 + (int)((s >> 16) % 70); col = 0xff000000u | (unsigned)(g * 0.50) << 16 | (unsigned)(g * 0.66) << 8 | (unsigned)g;   /* (ABGR: red-brown sandstone) */
        C3_Rock(c, k + t, x, y, r, s, col, tex); if (r >= 40) C3_Obst(c, k + t, x, r * 0.8); } }   /* (the boulders solid: user 2026-12-13 "all props ... should act like obstacles") */
static int C3_BrownRocks(void)   /* the Sierra's dirt / forest-floor rocks brown, not pale grey (user note 2026-12-15 at 1759 "can you make these rocks textured brown or rock colour");
                                    game only; RR_OLDROCKCOL=1 as before */
{   static int old = -1; if (old < 0) old = getenv("RR_OLDROCKCOL") != NULL;
    return !old && g_c3GroundTrack == 2; }
static int C3_ScreeFace(const RxAssets *ra, int t, const C3Row *r0, const C3Row *r1, int i)   /* the Sierra: a SCREE strip steeper than 40 degrees is a rock cliff face (CLIFF's picture, strata), no
                                                         boulders on it - the lake shore's drop at 2470 .. 2598 was sand with black rocks sliding into the water (user note 2026-12-15 at 2542 "make this
                                                         cliff face please not sand with rocks on it"); RR_OLDSCREE=1 as before */
{   static int old = -1; if (old < 0) old = getenv("RR_OLDSCREE") != NULL;
    if (old || g_c3GroundTrack != 2 || !ra || ra->nground <= C3_GSCREE || t != ra->ground0 + C3_GSCREE) return 0;
    if (getenv("RR_SCREELOG") && fabs(r0->h[i + 1] - r0->h[i]) > 300) { static int n; if (n++ < 400) LOG("screeface: i %d h %.0f..%.0f u %.0f..%.0f | %.0f..%.0f u %.0f..%.0f", i, r0->h[i], r0->h[i + 1], r0->u[i], r0->u[i + 1], r1->h[i], r1->h[i + 1], r1->u[i], r1->u[i + 1]); }
    return fabs(r0->h[i + 1] - r0->h[i]) > fabs(r0->u[i + 1] - r0->u[i]) * 0.25 || fabs(r1->h[i + 1] - r1->h[i]) > fabs(r1->u[i + 1] - r1->u[i]) * 0.25; }   /* (any real slope: at 0.84 the
                                                         lake shore at 2542 stayed sand with rocks - its drop is about 1 in 2.5) */
static void C3_DirtRocks(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, int stones, int tex)   /* (row k: u, h; row k + 1: v, g; stones: stones only - a verge) */
{
    double w = fabs(u1 - u0); unsigned s = (unsigned)k * 2654435761u ^ (unsigned)(int)(u0 * 7.0) * 40503u; int i, n;
    if (c->noGround) return;
    if (w < 60) return;
    n = (int)(w / (stones ? 120.0 : 260.0) + ((s >> 12) % 100) / 100.0); if (n > 10) n = 10;
    for (i = 0; i < n; i++) {
        double f, pp, r, x; unsigned col; int g;
        s = s * 1664525u + 1013904223u; f = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u; pp = k + (s >> 8) / 16777216.0;
        s = s * 1664525u + 1013904223u; r = stones ? 5 + (s >> 8) % 9 : (s >> 24) < 10 ? 70 + (s >> 8) % 60 : 9 + (s >> 8) % 26;   /* (1 in 25: a boulder) */
        { double t = pp - k, a0 = u0 + (v0 - u0) * t, a1 = u1 + (v1 - u1) * t, y0 = h0 + (g0 - h0) * t, y1 = h1 + (g1 - h1) * t; x = a0 + (a1 - a0) * f; if (fabs(x - a0) < r || fabs(x - a1) < r) continue; f = y0 + (y1 - y0) * f; }
        g = 175 + (int)((s >> 16) % 60); col = 0xff000000u | (unsigned)(g * 0.86) << 16 | (unsigned)(g * 0.93) << 8 | (unsigned)g;   /* (ABGR: grey with a warm cast) */
        if (C3_BrownRocks()) { g = 135 + (int)((s >> 16) % 50); col = 0xff000000u | (unsigned)(g * 0.62) << 16 | (unsigned)(g * 0.80) << 8 | (unsigned)g; }   /* (the Sierra: brown) */
        C3_Rock(c, pp, x, f, r, s, col, tex);   /* (f: the ground height there) */
        if (r >= 60) C3_Obst(c, pp, x, r * 0.8);   /* (a boulder solid - user 2026-12-13) */
    }
}
/* the forest floor of a REDWOOD cell (user, 2026-11-24 "put random like forest stuff like stones and boulders etc in the redwood"): on each piece of it a mossy
   boulder or two (60 .. 170), stumps (sawn, 40 .. 70 across), a scatter of stones; the boulders and stumps solid (C3_Obst) */
#include "boulder_mesh.h"
static double g_c3BoWet = 1;   /* (a boulder's brightness: < 1 wet) */
static int C3_ForestBoulder(C3Course *c, double p, double x, double y, double r, unsigned s)   /* a mossy boulder modelled in Blender, its cracks, moss and the light of the sky baked in its picture (user 2026-12-27; analysis\boulder3d):
                                                                     the finer mesh for a big one near the road, a third of its triangles else (the Sierra is close to the 16.7 M vertices a course can hold).  0: no picture, the old one */
{   const RxAssets *ra = c->skRa; unsigned h = s * 2654435761u; int kd, lod, a, v, q; double an, cs, sn, hy, mx, br, tu, tv;
    if (!ra || !ra->boulderTex || r < 45) return 0;   /* (a small one: C3_Stone's) */
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; kd = (int)(h & 3); an = ((h >> 4) & 1023) * 6.2831853 / 1024; cs = cos(an); sn = sin(an); hy = 0.62 + 0.26 * (((h >> 14) & 63) / 63.0); mx = (h >> 20) & 1 ? -1 : 1; br = (0.84 + 0.22 * (((h >> 21) & 63) / 63.0)) * g_c3BoWet;
    lod = !(r >= 80 && fabs(x) < 1500); tu = (kd & 1) * 0.5; tv = (kd >> 1) * 0.5; y -= r * 0.10;
    for (a = 0; a < k_c3BoulderN[kd][lod]; a++) for (v = 0; v < 3; v++) { const short *T = k_c3Boulder[kd][lod][a][mx < 0 ? 2 - v : v]; double lx = T[0] * 0.001 * r * mx, lz = T[2] * 0.001 * r; float P[3]; unsigned o = 0xff000000u; C3Vert *V; int m0 = c->nv;
        C3_Point(c, p + (lx * sn + lz * cs) / c->L, x + lx * cs - lz * sn, y + T[1] * 0.001 * r * hy, P);
        for (q = 0; q < 3; q++) o |= (unsigned)(235 * br) << (q * 8);
        C3_Push(c, P, o); if (c->nv == m0) return 1;
        V = &c->v[c->nv - 1]; V->tex = (float)(ra->boulderTex - 1); V->u = (float)(tu + T[3] * 0.0005); V->v = (float)(tv + T[4] * 0.0005); }
    return 1; }
static void C3_RedwoodFloor(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, int tex)
{
    double w = fabs(u1 - u0); unsigned s = (unsigned)k * 3266489917u ^ (unsigned)(int)(u0 * 5.0) * 668265263u; int i, n;
    if (c->noGround || w < 200) return;
    s = (s ^ (s >> 15)) * 2246822519u; n = 3 + (int)(w / 260.0); if (n > 12) n = 12;
    for (i = 0; i < n; i++) {
        double f, pp, r, x, y; unsigned col; int g, kind;
        s = s * 1664525u + 1013904223u; f = 0.08 + 0.84 * ((s >> 8) / 16777216.0); s = s * 1664525u + 1013904223u; pp = k + 0.05 + 0.9 * ((s >> 8) / 16777216.0);
        s = s * 1664525u + 1013904223u; kind = (s >> 24) < 40 ? 0 : (s >> 24) < 62 ? 1 : 2;   /* (a boulder, a stump, stones) */
        { double t = pp - k, a0 = u0 + (v0 - u0) * t, a1 = u1 + (v1 - u1) * t, y0 = h0 + (g0 - h0) * t, y1 = h1 + (g1 - h1) * t; x = a0 + (a1 - a0) * f; y = y0 + (y1 - y0) * f; }
        if (kind == 0) { r = 60 + (s >> 8) % 110; g = 120 + (int)((s >> 16) % 50);
            col = 0xff000000u | (unsigned)(g * 0.70) << 16 | (unsigned)(g * 0.92) << 8 | (unsigned)(g * 0.78);   /* (ABGR: grey with moss) */
            if (C3_BrownRocks()) { g = 105 + (int)((s >> 16) % 45); col = 0xff000000u | (unsigned)(g * 0.60) << 16 | (unsigned)(g * 0.78) << 8 | (unsigned)g; }   /* (the Sierra: brown) */
            if (!C3_ForestBoulder(c, pp, x, y, r, s)) C3_Rock(c, pp, x, y - r * 0.25, r, s, col, tex); C3_Obst(c, pp, x, r * 0.85); }
        else if (kind == 1) { double sr = 20 + (s >> 8) % 16, sh = 30 + (s >> 12) % 50, dp = sr / c->L; float q[8][3]; int j, f2; static const int fc[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } };
            for (j = 0; j < 8; j++) C3_Point(c, pp + (j & 1 ? dp : -dp), x + (j & 2 ? sr : -sr), y - 10 + (j & 4 ? sh + 10 : 0), q[j]);
            for (f2 = 0; f2 < 5; f2++) { unsigned cc = f2 == 4 ? 0xff5c88b4u : 0xff28405au; C3_Quad(c, q[fc[f2][0]], q[fc[f2][1]], q[fc[f2][2]], q[fc[f2][3]], cc); C3_Quad(c, q[fc[f2][3]], q[fc[f2][2]], q[fc[f2][1]], q[fc[f2][0]], cc); }   /* (bark, the sawn top pale) */
            C3_Obst(c, pp, x, sr + 6); }
        else { int m; for (m = 0; m < 4; m++) { s = s * 1664525u + 1013904223u; r = 6 + (s >> 8) % 14; g = 110 + (int)((s >> 16) % 60);
                col = 0xff000000u | (unsigned)(g * 0.80) << 16 | (unsigned)(g * 0.88) << 8 | (unsigned)g;
                C3_Rock(c, pp + ((s >> 4) % 100 - 50) / 100.0 * 0.08, x + (double)((s >> 12) % 120) - 60, y - 2, r, s, col, tex); } }
    }
}
/* the trees of an extra ground picture (ground_art.h: REDWOOD - user, 2026-11-18 "massive redwood trees ... really higher and spaced out on the tile")
   on one quad of it (piece k .. k + 1, across u0 .. u1 at heights h0 .. h1; row k + 1: v, g): about two a 1100 x 1100 square, 4200 .. 7000 high,
   kept off the quad's sides; each two crossed upright quads of the tree picture (its foot at the bottom middle), both faces, 40 sunk into the
   ground - the same wherever this piece is built */
#define C3_GSHRUB 12
#define C3_GFOREST 13   /* (FOREST: the same, a wall of trees C3_FORESTH high - its picture square, no top: the treetops against the sky) */
/* each ground's trees (user, 2026-11-22 note: FOREST and SHRUB "trees littered throughout ... between p0-p2 ... like how redwood is"): their heights (from, more by
   up to) and the room each one takes (units) - REDWOOD's giants, FOREST's firs, SHRUB's bushes; the width from the picture (a bush's square).  REDWOOD 20 .. 33 m (a
   lane ~512 units, ~3.5 m), closer together (user, 2026-11-22: "slightly smaller or more proportional to real life size" - were 28 .. 47 m, 1100 apart) */
static void C3_TreeSize(int g, double *ht0, double *htv, double *sp) { if (g == 32) { *ht0 = 2100; *htv = 1100; *sp = 1500; } else if (g == C3_GFOREST) { *ht0 = 1900; *htv = 1500; *sp = 650; } else if (g == C3_GSHRUB || g == 19) { *ht0 = 460; *htv = 360; *sp = 1000; } else { *ht0 = 3000; *htv = 2000; *sp = 850; } }
#define C3_CUTV 0xe8ffffffu   /* tint of a cut-out picture standing up (trees, hedges, shrub sides, walls of trees): vertex alpha 232 - render3d.h keeps its v off the
                                 picture's top / bottom edge (the sampler wraps: the top row took the bottom's dark foliage, a thin black line over every far hedge -
                                 user, 2026-11-24 "theres a black line here") */
/* the forest buildings' kinds and materials (C3_Cabin, ground_art.h C3_CabinArt) */
enum { C3C_LOGS, C3C_BOARD, C3C_SHINGLE, C3C_METAL, C3C_STONE, C3C_WINDOW, C3C_DOOR, C3C_FERN, C3C_CLAP, C3C_TILE, C3C_BRICK, C3C_GARAGE, C3C_HWIN, C3C_HDOOR, C3C_PICKET, C3C_SGN0, C3C_SGNEND = C3C_SGN0 + 13, C3C_CLOUD = C3C_SGNEND, C3C_RLOG, C3C_SNOWMAN, C3C_VINE0, C3C_VINE1, C3C_FLW0, C3C_MRS0 = C3C_FLW0 + 6, C3C_TRE0 = C3C_MRS0 + 4, C3C_SWWALL = C3C_TRE0 + 3, C3C_SWGRASS = C3C_SWWALL + 1, C3C_PROP0 = C3C_SWGRASS + 1, C3C_NTEX = C3C_PROP0 + 4 };   /* (C3C_TRE0 + 0 .. 2: the marsh's swamp trees, 512 square - hd\fields\SWTREE0 .. 2.png: a bald cypress, a dead one, a tupelo) */   /* (C3C_MRS0 + 0 .. 3: the Peninsula marsh's sprites - hd\fields\MARSH0 .. 3.png: cattails, reeds, a dead snag, sedge - C3_MarshIslands) */   /* (C3C_VINE0 / 1, C3C_FLW0 + 0 .. 5: Napa Valley's field sprites - hd\fields\VINE0 / 1, FLW0 .. 5.png, C3_NapaFields) */   /* (C3C_SNOWMAN: a snowman, drawn - the Sierra's snowy roadside, C3G_Snowman) */   /* (C3C_RLOG: a pile of logs - the game's own LOGS picture, hd\t4\LOGS2.png; the Sierra's road obstacles, C3_RoadObstacles) */   /* (C3C_CLOUD: a cut-out bank of cloud - C3_DropFill) */   /* (C3C_SGN0 + C3_SG_*: the road signs' faces - C3_RoadSigns) */
enum { C3_SG_CURVEL, C3_SG_CURVER, C3_SG_SHARPL, C3_SG_SHARPR, C3_SG_SLR, C3_SG_SRL, C3_SG_FORK, C3_SG_HILL, C3_SG_DIP, C3_SG_CREST, C3_SG_CHEVL, C3_SG_CHEVR, C3_SG_SLOW };   /* (CHEVL / CHEVR: the chevron boards through a turn; SLOW: SLOW DOWN, red - C3_RoadSigns) */   /* (C3C_CLAP painted weatherboard, C3C_TILE roof tiles, C3C_BRICK, C3C_GARAGE a roller door: the beach / suburb houses) */   /* (C3C_FERN: the forest floor's ferns - C3_DuffFloor) */
enum { C3_CAB_LOG, C3_CAB_AFRAME, C3_CAB_LODGE, C3_CAB_RANGER, C3_CAB_SHED, C3_CAB_MIX, C3_CAB_LOGPILE, C3_CAB_SAWMILL, C3_CAB_CAMP, C3_CAB_BEACH, C3_CAB_SHACK, C3_CAB_BEACHMIX, C3_CAB_HOUSE, C3_CAB_HOUSE2, C3_CAB_SUBURB, C3_NCABCODE };   /* (BEACH a beach house on stilts, SHACK a surf shack, BEACHMIX the BEACH HOUSES mix; HOUSE a bungalow, HOUSE2 two storeys, SUBURB the SUBURB mix - user, 2026-11-28) */   /* (codes as saved: C3_CABGEN + code - only ever added to;
   C3_CAB_MIX the CABINS mix, C3_CAB_CAMP the LOGGING CAMP mix - user, 2026-11-26 "a logging camp ... logs tied up in piles") */
#define C3_NCAB C3_CAB_MIX
/* a log (user 2026-12-27 "sierra nevada can you blender the timber logs please"): one of timber_logs.h's five shapes from a to b ({ piece position, lateral, height } of its two ends' middles), r its radius, in real bark, its
   ends sawn (RxAssets.timberTex / timberEndTex; analysis\timber3d\timber.py).  ns sides, nr rings (2 .. 4) along it; lit from above in its vertex colours, so its sides look round.  fl: 1 moss on top, 2 weathered
   ends, 4 no end at a (it stands on it), 8 the heights are the world's, not over the road (the buildings' own: C3_CabPt) */
#include "timber_logs.h"
static int C3_TimberOn(const RxAssets *ra) { return ra && ra->timberTex && ra->timberEndTex; }
static void C3_TmPush(C3Course *c, const double *P, int ab, double l, double moss, int tex, double u, double v)
{   float f[3]; int n0 = c->nv; double q[3]; unsigned o = 0xff000000u; int j; C3Vert *V;
    q[0] = l * (1 - 0.42 * moss); q[1] = l * (1 + 0.10 * moss); q[2] = l * (1 - 0.40 * moss);
    for (j = 0; j < 3; j++) { double z = 255 * q[j]; o |= (unsigned)(z > 255 ? 255 : z < 0 ? 0 : z) << (j * 8); }
    C3_Point(c, P[0], P[1], ab ? 0 : P[2], f); if (ab) f[1] = (float)P[2]; C3_Push(c, f, o); if (c->nv == n0) return;
    V = &c->v[c->nv - 1]; V->tex = (float)tex; V->u = (float)u; V->v = (float)v; }
static void C3_TimberLog(C3Course *c, const RxAssets *ra, const double a[3], const double b[3], double r, unsigned s, int ns, int nr, int fl)
{   double d[3], e[3], f[3], l, L = c->L, P[C3_TMRING][12][3], sh[12], ms[12], rep, us, u0, v0, br; int i, j, q, kd, spin;
    s = (s ^ (s >> 13)) * 2654435761u; s ^= s >> 15; kd = (int)(s % C3_NTIMBER); spin = (int)((s >> 4) % C3_TMSIDE); u0 = ((s >> 8) & 255) / 256.0; v0 = ((s >> 16) & 255) / 256.0; br = 0.90 + 0.22 * ((s >> 24) / 255.0);
    if (ns > 12) ns = 12; if (nr > C3_TMRING) nr = C3_TMRING;
    d[0] = (b[0] - a[0]) * L; d[1] = b[1] - a[1]; d[2] = b[2] - a[2]; l = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (l < 1) return;
    for (q = 0; q < 3; q++) d[q] /= l;
    {   double h = sqrt(d[0] * d[0] + d[1] * d[1]); if (h < 0.05) { e[0] = 1; e[1] = 0; } else { e[0] = -d[1] / h; e[1] = d[0] / h; } e[2] = 0; }   /* (across it, level) */
    f[0] = d[1] * e[2] - d[2] * e[1]; f[1] = d[2] * e[0] - d[0] * e[2]; f[2] = d[0] * e[1] - d[1] * e[0]; if (f[2] < 0) for (q = 0; q < 3; q++) f[q] = -f[q];
    for (j = 0; j < ns; j++) { double t = j * 6.2831853 / ns, up = cos(t) * e[2] + sin(t) * f[2]; sh[j] = br * (fabs(d[2]) > 0.8 ? 0.70 + 0.22 * cos(t + 0.8) : 0.70 + 0.38 * up); ms[j] = (fl & 1) && up > 0.3 ? (up - 0.3) * 1.35 : 0; }
    for (i = 0; i < nr; i++) { int ri = nr < 2 ? 0 : i * (C3_TMRING - 1) / (nr - 1); double t = (double)i / (nr - 1);
        for (j = 0; j < ns; j++) { double w = (double)j * C3_TMSIDE / ns + spin, z = w - floor(w), g[2], sa = spin * 6.2831853 / C3_TMSIDE, x, y; int k0 = (int)floor(w) % C3_TMSIDE, k1 = (k0 + 1) % C3_TMSIDE;
            for (q = 0; q < 2; q++) g[q] = (k_c3Timber[kd][ri][k0][q] * (1 - z) + k_c3Timber[kd][ri][k1][q] * z) * 0.001 * r;
            x = g[0] * cos(sa) + g[1] * sin(sa); y = g[1] * cos(sa) - g[0] * sin(sa);
            P[i][j][0] = a[0] + (b[0] - a[0]) * t + (e[0] * x + f[0] * y) / L; P[i][j][1] = a[1] + (b[1] - a[1]) * t + e[1] * x + f[1] * y; P[i][j][2] = a[2] + (b[2] - a[2]) * t + e[2] * x + f[2] * y; } }
    rep = floor(6.2831853 * r / 150 + 0.5); if (rep < 1) rep = 1; us = l / (300 * (6.2831853 * r / rep / 150)) / (nr - 1);   /* (the bark a whole number of times round) */
    for (i = 0; i + 1 < nr; i++) for (j = 0; j < ns; j++) { static const int qi[6] = { 0, 0, 1, 0, 1, 1 }, qj[6] = { 0, 1, 1, 0, 1, 0 };
        for (q = 0; q < 6; q++) { int jj = (j + qj[q]) % ns; C3_TmPush(c, P[i + qi[q]][jj], fl & 8, sh[jj], ms[jj], ra->timberTex - 1, u0 + (i + qi[q]) * us, v0 + (double)(j + qj[q]) / ns * rep); } }
    for (i = (fl & 4) ? 1 : 0; i < 2; i++) { int cl = (int)((s >> (i ? 11 : 6)) & 3); double cu = 0.25 + 0.5 * (cl & 1), cv = 0.25 + 0.5 * (cl >> 1), le = ((fl & 2) ? 0.62 : 0.97) * (d[2] * (i ? 1 : -1) > 0.5 ? 1.03 : 0.94);
        for (j = 1; j + 1 < ns; j++) for (q = 0; q < 3; q++) { int jj = q == 0 ? 0 : j + q - 1; double t = jj * 6.2831853 / ns; C3_TmPush(c, P[i ? nr - 1 : 0][jj], fl & 8, le, 0, ra->timberEndTex - 1, cu + 0.226 * cos(t), cv + 0.226 * sin(t)); } } }
static void C3_TimberUp(C3Course *c, const RxAssets *ra, double p, double x, double y, double r, double ht, unsigned s, int ns)   /* a stump, a sawn round: standing at (p, x, y) */
{   double a[3], b[3]; a[0] = b[0] = p; a[1] = b[1] = x; a[2] = y - 8; b[2] = y + ht; C3_TimberLog(c, ra, a, b, r, s, ns, 2, 4); }

/* the forest floor of a REDWOOD DUFF cell (user note 2026-11-26: "this is too bland, the dirt here cant just be dirt maybe fill it up with random stuff suitable?"): on each
   quad of it clumps of sword ferns (the C3C_FERN picture, crossed), a fallen log now and then (bark, its sawn / broken ends pale, moss on top), mossy rocks, a stump, a low bush
   (SHRUB's picture), and a litter of cones and twigs; the logs, rocks over 50 and stumps solid (C3_Obst).  Not on the verge, not where
   buildings stand (C3_StripUnderBld) - the same wherever this piece is built */
static void C3_Upright(C3Course *c, double p, double x, double y, double w, double ht, double ang, int tex, unsigned tint)   /* two crossed upright quads of a cut-out picture, foot at (p, x, y) */
{   static const float uv[8] = { 0, 1, 1, 1, 1, 0, 0, 0 }; int j;
    for (j = 0; j < 2; j++) { double a = ang + j * 1.5707963, dx = cos(a) * w * 0.5, dp = sin(a) * w * 0.5 / c->L; float A[3], B[3], CC[3], D[3];
        C3_Point(c, p - dp, x - dx, y - 6, A); C3_Point(c, p + dp, x + dx, y - 6, B); C3_Point(c, p + dp, x + dx, y + ht, CC); C3_Point(c, p - dp, x - dx, y + ht, D);
        C3_QuadTint(c, A, B, CC, D, 0xffffffffu, tex, uv, tint); } }
static int C3_CabAt(const C3Course *c, const RxAssets *ra, int k, int h, int side);   /* (below) */
static int C3_DuffYard(const C3Course *c, const RxAssets *ra, int k, int i)   /* the Sierra: a forest building on that side within 2 pieces - its yard (C3_DuffFloor: no fallen logs; RR_OLDDUFF=1
                                                                             as before) */
{   static int old = -1; int j; if (old < 0) old = getenv("RR_OLDDUFF") != NULL;
    if (old || g_c3GroundTrack != 2) return 0;
    for (j = k - 2; j <= k + 2; j++) if (C3_CabAt(c, ra, j, c->obH, i >= C3_NP / 2) >= 0) return 1;
    return 0; }
static void C3_DuffFloor(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, const RxAssets *ra, int yard)   /* (yard: by a house) */
{
    double w = fabs(u1 - u0); unsigned s = (unsigned)k * 2246822519u ^ (unsigned)(int)(u0 * 3.0) * 374761393u ^ 0x5bd1e995u; int i, n, fern = ra->ncab >= C3_NCABCODE ? ra->cab0 + C3C_FERN : -1;
    int bush = ra->nground > C3_GSHRUB && ra->groundTree[C3_GSHRUB] ? ra->groundTree[C3_GSHRUB] - 1 : -1;
    if (c->noGround || w < 200) return;
    s = (s ^ (s >> 15)) * 2654435761u; n = 3 + (int)(w / 400.0); if (n > 8) n = 8;   /* (the live stretch holds ~200 pieces of it: few vertices each) */
    if (g_c3GroundTrack == 2 && !getenv("RR_OLDDUFF")) { n = n * 3 / 2 + 1; if (n > 12) n = 12; }   /* (the Sierra: more of it - user note 2026-12-15 at 1651 "put more sprite p1 in the dirt textured
                                                                                                rocks, random tuffs of grass some bushes etc all throughout the trees") */
    for (i = 0; i < n; i++) {
        double f, pp, x, y, r; unsigned col; int g, kind;
        s = s * 1664525u + 1013904223u; f = 0.08 + 0.84 * ((s >> 8) / 16777216.0); s = s * 1664525u + 1013904223u; pp = k + 0.05 + 0.9 * ((s >> 8) / 16777216.0);
        { double t = pp - k, a0 = u0 + (v0 - u0) * t, a1 = u1 + (v1 - u1) * t, y0 = h0 + (g0 - h0) * t, y1 = h1 + (g1 - h1) * t; x = a0 + (a1 - a0) * f; y = y0 + (y1 - y0) * f; }
        s = s * 1664525u + 1013904223u; kind = (int)((s >> 24) % 100);
        if (kind < 38 && fern >= 0) { int m, nm = 2 + (int)((s >> 4) % 3);   /* a clump of ferns */
            for (m = 0; m < nm; m++) { double ht, dx, dp; unsigned tint; s = s * 1664525u + 1013904223u; ht = 70 + (s >> 8) % 90; dx = (double)((s >> 12) % 160) - 80; dp = ((double)((s >> 20) % 160) - 80) / c->L;
                tint = 0xe8000000u | (unsigned)(200 + (s >> 3) % 56) << 8 | (unsigned)(170 + (s >> 9) % 60) | (unsigned)(150 + (s >> 15) % 60) << 16;   /* (ABGR: a little yellower or bluer) */
                C3_Upright(c, pp + dp, x + dx, y, ht * 1.7, ht, ((s >> 5) % 314) / 100.0, fern, tint); } }
        else if (kind < 50 && yard) { if (bush >= 0) { double ht = 90 + (s >> 8) % 90; const RxTex *bt = &ra->tex[bush];   /* (a house's yard: a low bush, no log - user note 2026-12-15 at 514
                                                                                         "not just random logs in front of the houses") */
                C3_Upright(c, pp, x, y, ht * (bt->h > 0 ? (double)bt->w / bt->h : 1.0), ht, ((s >> 5) % 314) / 100.0, bush, 0xe8c8f0d0u); C3_Obst(c, pp, x, 30); } }
        else if (kind < 50 && C3_TimberOn(ra)) {   /* a fallen log: real bark, moss on it, half sunk in the litter */
            double ln = 240 + (s >> 8) % 320, rr = 15 + (s >> 13) % 16, th = ((s >> 3) % 628) / 100.0, ca = cos(th), sa = sin(th), A[3], B[3]; int j;
            A[0] = pp - 0.46 * ln * ca / c->L; A[1] = x - 0.46 * ln * sa; B[0] = pp + 0.5 * ln * ca / c->L; B[1] = x + 0.5 * ln * sa; A[2] = B[2] = y + rr * 0.45;
            C3_TimberLog(c, ra, A, B, rr, s, 7, 3, 1 | 2);
            for (j = -1; j <= 1; j++) { double pj = pp + j * 0.33 * ln * ca / c->L, xj = x + j * 0.33 * ln * sa; if ((int)floor(pj) == k) C3_Obst(c, pj, xj, rr + 14); } }
        else if (kind < 50) {   /* a fallen log: an six-sided trunk lying half sunk in the litter */
            double ln = 240 + (s >> 8) % 320, rr = 15 + (s >> 13) % 16, th = ((s >> 3) % 628) / 100.0, ca = cos(th), sa = sin(th); float P[2][6][3]; int e, j;
            int bv = (int)((s >> 17) % 18); unsigned bark = 0xff000000u | (unsigned)(34 + bv) << 16 | (unsigned)(46 + bv) << 8 | (unsigned)(64 + bv * 2);
            for (e = 0; e < 2; e++) for (j = 0; j < 6; j++) { double a = j * 1.0471976, along = (e ? 0.5 : -0.5) * ln * (e ? 1 : 0.92), side = cos(a) * rr, up = sin(a) * rr + rr * 0.45;
                C3_Point(c, pp + (along * ca - side * sa) / c->L, x + along * sa + side * ca, y + up, P[e][j]); }
            for (j = 0; j < 6; j++) { int j2 = (j + 1) % 6; unsigned cl = j == 1 ? 0xff38584au : bark;   /* (moss along its top) */
                C3_Quad(c, P[0][j], P[0][j2], P[1][j2], P[1][j], cl); }
            for (e = 0; e < 2; e++) for (j = 1; j < 5; j++) C3_Quad(c, P[e][0], P[e][j], P[e][j + 1], P[e][j + 1], e ? 0xff5a86aeu : 0xff3c5a7au);   /* (the ends: one sawn pale, one broken dark) */
            for (j = -1; j <= 1; j++) { double pj = pp + j * 0.33 * ln * ca / c->L, xj = x + j * 0.33 * ln * sa; if ((int)floor(pj) == k) C3_Obst(c, pj, xj, rr + 14); } }
        else if (kind < 66) { r = 24 + (s >> 8) % 70; g = 110 + (int)((s >> 16) % 50);   /* a mossy rock */
            col = 0xff000000u | (unsigned)(g * 0.66) << 16 | (unsigned)(g * 0.95) << 8 | (unsigned)(g * 0.76);
            if (!C3_ForestBoulder(c, pp, x, y, r, s)) C3_Rock(c, pp, x, y - r * 0.2, r, s, col, ra->rockTex); if (r > 30) C3_Obst(c, pp, x, r * 0.8); }   /* (every rock you could hit solid: user 2026-12-15 "all courses respect obstacles ... the same way") */
        else if (kind < 74 && C3_TimberOn(ra)) { double sr = 16 + (s >> 8) % 14, sh = 24 + (s >> 12) % 40; C3_TimberUp(c, ra, pp, x, y, sr * 1.2, sh, s, 8); C3_Obst(c, pp, x, sr + 6); }   /* a stump */
        else if (kind < 74) { double sr = 16 + (s >> 8) % 14, sh = 24 + (s >> 12) % 40, dp = sr / c->L; float q[8][3]; int j, f2; static const int fc[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } };
            for (j = 0; j < 8; j++) C3_Point(c, pp + (j & 1 ? dp : -dp), x + (j & 2 ? sr : -sr), y - 10 + (j & 4 ? sh + 10 : 0), q[j]);   /* a stump */
            for (f2 = 0; f2 < 5; f2++) C3_Quad(c, q[fc[f2][0]], q[fc[f2][1]], q[fc[f2][2]], q[fc[f2][3]], f2 == 4 ? 0xff5c88b4u : 0xff28405au);
            C3_Obst(c, pp, x, sr + 6); }
        else if (kind < 86 && bush >= 0) { double ht = 110 + (s >> 8) % 120; const RxTex *bt = &ra->tex[bush];   /* a low bush (huckleberry, salal) */
            C3_Upright(c, pp, x, y, ht * (bt->h > 0 ? (double)bt->w / bt->h : 1.0), ht, ((s >> 5) % 314) / 100.0, bush, 0xe8c8f0d0u); C3_Obst(c, pp, x, 30); }
        /* (else nothing: the duff's own cones and twigs - its picture) */
    }
}
/* the beach (user, 2026-11-28: "You will have to make beach assets like umbrellas, sand, sand + water with waves, Beach houses"): on each quad of a BEACH cell striped
   umbrellas on their poles (a cone of eight panels, two colours, a little tilted), towels under some of them and on their own, a cool box, a sandcastle now and then; every
   ~14 pieces on P1 a lifeguard tower (legs, a deck, a hut, a red cross on its side).  The umbrellas' poles and the tower solid (C3_Obst); the game only */
static void C3_PBox(C3Course *c, double kp, double u, double h0, double ha, double wa, double hh, unsigned col); static void C3_PFace(C3Course *c, double kp, double u, double h, const double (*xy)[2], int n, unsigned col);   /* (below) */
/* what people bring to the beach (umbrellas, towels, cool boxes, the people, their balls): marked with vertex alpha 224 and texture place C3_BEACHUV, so the shader can clear the beach in the dark and
   the rain (user 2026-12-26 "when its dark or raining in pch or peninsula no one should be on the beaches. remove the umbrellas in those instances and beach towels" - weather.inc WxBeachOut); their
   solid places carry height -1 (C3_Obst) and stop nobody then */
#define C3_BEACHA 0xe0u
#define C3_BEACHUV 9.5f

static void C3_BeachMark(C3Course *c, int from)
{   int j; for (j = from; j < c->nv; j++) { C3Vert *v = &c->v[j]; if ((v->rgba >> 24) == 0xff && v->tex < 0) { v->rgba = (v->rgba & 0xffffffu) | (C3_BEACHA << 24); v->u = v->v = C3_BEACHUV; } } }
#include "beach_mesh.h"
static int C3_BhOn(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDBEACH") != NULL; return !old && (g_c3GroundTrack == 5 || (g_c3GroundTrack == 3 && !getenv("RR_OLDPENBEACH"))); }   /* (the Peninsula's too: user 2026-12-27 "replace all the new assets you've made for pch also in peninsula where they should go"; RR_OLDPENBEACH=1 without) the Pacific coast's things modelled in Blender (user 2026-12-27 "can you replace the houses in pch please and beach umbreelas using blender"); test switch RR_OLDBEACH=1 as before */
static void C3_BhShade(C3Course *c, int n0, const unsigned char *ao, int tri)   /* the quad just made (C3_Quad's six points): each corner by how open to the sky it is; a triangle's empty half dropped */
{   static const int o[6] = { 0, 3, 1, 1, 3, 2 }; int i, q; if (c->nv != n0 + 6) return;
    for (i = 0; i < 6; i++) { unsigned v = c->v[n0 + i].rgba, w = v & 0xff000000u; double g = 0.42 + 0.58 * ao[o[i]] / 255.0; for (q = 0; q < 24; q += 8) w |= (unsigned)(((v >> q) & 255) * g) << q; c->v[n0 + i].rgba = w; }
    if (tri) c->nv -= 3; }
static void C3_Umbrella(C3Course *c, double pp, double x, double y, unsigned s);
static void C3_UmbrellaOld(C3Course *c, double pp, double x, double y, unsigned s)
{   static const unsigned cl[8] = { 0xff2a2ad8u, 0xff20a8f0u, 0xffd06a1cu, 0xff3cb43cu, 0xffb83cc8u, 0xff1cc8e8u, 0xff6a3cd0u, 0xff3c9cf8u };   /* (ABGR: red, orange, blue, green, purple, yellow, pink, amber) */
    enum { NS = 8 }; float rim[NS][3], top[3], b0[3], b1[3], b2[3], b3[3]; double R = 120 + (s >> 4) % 50, H = 210 + (s >> 9) % 40, tl = ((int)((s >> 13) % 100) - 50) / 400.0, ta = ((s >> 17) % 628) / 100.0;
    unsigned c0 = cl[(s >> 20) % 8], c1 = (s >> 23) & 1 ? 0xfff0f0f0u : cl[(s >> 24) % 8]; int j; double tx = sin(ta) * tl * H, tp = cos(ta) * tl * H / c->L;
    C3_Point(c, pp - 2.5 / c->L, x - 2.5, y - 20, b0); C3_Point(c, pp + 2.5 / c->L, x + 2.5, y - 20, b1); C3_Point(c, pp + 2.5 / c->L + tp, x + 2.5 + tx, y + H, b2); C3_Point(c, pp - 2.5 / c->L + tp, x - 2.5 + tx, y + H, b3);
    C3_Quad(c, b0, b1, b2, b3, 0xffd8d8d8u); C3_Quad(c, b3, b2, b1, b0, 0xffd8d8d8u);   /* (the pole) */
    C3_Point(c, pp + tp, x + tx, y + H + 34, top);
    for (j = 0; j < NS; j++) { double a = j * 6.2831853 / NS; C3_Point(c, pp + tp + R * sin(a) / c->L, x + tx + R * cos(a), y + H - 10, rim[j]); }
    for (j = 0; j < NS; j++) { int n = (j + 1) % NS; unsigned col = j & 1 ? c1 : c0; C3_Quad(c, rim[j], rim[n], top, top, col); C3_Quad(c, top, top, rim[n], rim[j], col); }
    C3_Obst(c, pp, x, 14); }
static void C3_Umbrella(C3Course *c, double pp, double x, double y, unsigned s)   /* the one from Blender: eight sagging gores with their flaps, in stripes, halves or one colour with white, leaning a little on its pole */
{   static const unsigned cl[8] = { 0xff2a2ad8u, 0xff20a8f0u, 0xffd06a1cu, 0xff3cb43cu, 0xffa8a02cu, 0xff1cc8e8u, 0xff6a3cd0u, 0xff5a2c1cu };   /* (ABGR: red, orange, blue, green, teal, yellow, pink, navy) */
    double R = (125 + (s >> 4) % 45) / 100.0, H = 214 + (s >> 9) % 40, tl = ((int)((s >> 13) % 100) - 50) / 260.0, ta = ((s >> 17) % 628) / 100.0, tw = ((s >> 7) % 78) / 100.0, ct = cos(tw), st = sin(tw), ca = cos(ta), sa = sin(ta), cl_ = cos(tl), sl = sin(tl); int i, j, pt = (s >> 20) % 5, k1 = (s >> 23) % 8, k2 = (s >> 26) % 8;
    if (!C3_BhOn()) { C3_UmbrellaOld(c, pp, x, y, s); return; }
    if (k2 == k1) k2 = (k1 + 3) % 8;
    for (i = 0; i < (int)(sizeof k_c3Bh_umbrella / sizeof k_c3Bh_umbrella[0]); i++) { const C3BhQ *q = &k_c3Bh_umbrella[i]; float P[4][3]; int n0 = c->nv; unsigned col;
        col = q->t == 8 ? 0xffe4e4e4u : q->t == 9 ? 0xfff4f4f4u : pt == 3 ? (q->t & 1 ? cl[k2] : cl[k1]) : pt == 4 ? ((q->t >> 1) & 1 ? 0xfff6f6f6u : cl[k1]) : q->t & 1 ? 0xfff6f6f6u : cl[k1];
        for (j = 0; j < 4; j++) { double sc = q->t == 8 ? 1 : R, px = q->p[j][0] * sc, pz = q->p[j][1] * sc, py = q->p[j][2] * (q->t < 8 ? R : 1), rx = px * ct - pz * st, rz = px * st + pz * ct, al = rx * ca + rz * sa, ac = -rx * sa + rz * ca, a2, y2;
            if (q->t == 8 && q->p[j][2] < 0) { C3_Point(c, pp + rx / c->L, x + rz, y - 20, P[j]); continue; }   /* (the pole's foot) */
            a2 = al * cl_ + (py + H * 0.45) * sl; y2 = (py + H * 0.45) * cl_ - al * sl + H * 0.55; rx = a2 * ca - ac * sa; rz = a2 * sa + ac * ca; C3_Point(c, pp + rx / c->L, x + rz, y + y2, P[j]); }
        C3_Quad(c, P[0], P[1], P[2], P[3], col); C3_BhShade(c, n0, q->ao, q->p[2][0] == q->p[3][0] && q->p[2][1] == q->p[3][1] && q->p[2][2] == q->p[3][2]); }
    C3_Obst(c, pp, x, 14); }
/* people on the beach (user, 2026-11-29: "there should be people on the beach, laying down on the towels and people playing on the beach"): boxes - a sunbather lying along the
   towel (legs, swimsuit, back or front, head, hair, arms by the sides), and standing players (a pair throwing a beach ball between them, now and then a volleyball net with two
   on each side).  Skin tones and swimsuit colours by the dice; standing people solid */
static const unsigned k_c3Skin[5] = { 0xff9cc4ecu, 0xff84b0dcu, 0xff6a96c8u, 0xff4c74a4u, 0xff36547cu };   /* (ABGR) */
static const unsigned k_c3Suit[8] = { 0xff2a2ad8u, 0xffe0a040u, 0xff20c8f8u, 0xff3cb43cu, 0xffb83cc8u, 0xff202020u, 0xfff0f0f0u, 0xff6a3cd0u };
static const unsigned k_c3Hair[4] = { 0xff1a2430u, 0xff284868u, 0xff60a8d8u, 0xff101010u };
static void C3_Billboard(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra);   /* (below) */
/* the beach goers as sprites (user 2026-12-27 "replace the beach goers as just sprites please"): photographs cut out, hd\beach\*.png, 512 square with the ground at the bottom; kind 0 lying (their towel
   with them) or sitting, 1 standing, 2 throwing, 3 catching.  u + 40: sunk under the sand in the dark and the rain like the umbrellas (render3d.h).  0: no picture (or RR_OLDBEACH) - the boxes */
static int C3_BeachPerson(C3Course *c, double pp, double x, double y, unsigned s, int kind)
{   static const unsigned char f0[4] = { 0, 7, 11, 12 }, fn[4] = { 7, 4, 1, 1 }; const RxAssets *ra = c->skRa; int i, q, t, n0 = c->nv; double sz;
    if (!C3_BhOn() || !ra) return 0;
    s ^= (unsigned)(int)(pp * 97.0) * 374761393u + (unsigned)(int)x * 668265263u; s = (s ^ (s >> 13)) * 1274126177u; s ^= s >> 16;   /* (mixed: the dice as they came gave the same person half the time) */
    q = f0[kind] + (int)((s >> 5) % fn[kind]); if (kind > 1 && !ra->beachP[q]) q = 7 + (int)((s >> 5) % 4);   /* (no player's picture: someone standing) */ t = ra->beachP[q]; if (!t) return 0;
    sz = (q < 3 ? 190 : q < 5 ? 140 : 150) * (0.95 + 0.1 * ((s >> 14) % 100) / 100.0);   /* (the picture's side in units) */
    C3_Billboard(c, pp, x, y - 3, t - 1, 256, 512, (float)(sz / 512), (s >> 21) & 1, ra);
    for (i = n0; i < c->nv; i++) c->v[i].u += 40;
    C3_Obst(c, pp, x, q < 3 ? 30 : q < 7 ? 24 : 14); return 1; }
static void C3_Sunbather(C3Course *c, double pp, double x, double y, unsigned s)   /* lying along the road's way, on the towel at (pp, x) */
{   C3_Obst(c, pp, x, 30);   /* (ridden over: a crash) */
    double L = c->L, d = (s & 1) ? 1 : -1; unsigned sk = k_c3Skin[(s >> 3) % 5], su = k_c3Suit[(s >> 6) % 8], hr = k_c3Hair[(s >> 9) % 4]; int top = (s >> 12) % 3 == 0;
    C3_PBox(c, pp - d * 38 / L, x, y + 3, 26, 11, 9, sk);   /* legs */
    C3_PBox(c, pp - d * 6 / L, x, y + 3, 11, 13, 12, su);   /* swimsuit */
    C3_PBox(c, pp + d * 20 / L, x, y + 3, 17, 14, 11, top ? su : sk);   /* back */
    C3_PBox(c, pp + d * 22 / L, x - 18, y + 3, 15, 4, 7, sk); C3_PBox(c, pp + d * 22 / L, x + 18, y + 3, 15, 4, 7, sk);   /* arms */
    C3_PBox(c, pp + d * 46 / L, x, y + 3, 8, 8, 14, sk); C3_PBox(c, pp + d * 47 / L, x, y + 15, 8, 8, 4, hr); }   /* head, hair */
static void C3_Stander(C3Course *c, double pp, double x, double y, unsigned s, int armUp)   /* standing, facing across the road's way */
{   if (C3_BeachPerson(c, pp, x, y, s, armUp == 1 ? 2 : armUp == 2 ? 3 : 1)) return;
    unsigned sk = k_c3Skin[(s >> 3) % 5], su = k_c3Suit[(s >> 6) % 8], hr = k_c3Hair[(s >> 9) % 4]; double L = c->L, sc = 0.9 + 0.2 * ((s >> 14) % 100) / 100.0;
    C3_PBox(c, pp - 6 / L, x, y - 4, 4, 4, 62 * sc, sk); C3_PBox(c, pp + 6 / L, x, y - 4, 4, 4, 62 * sc, sk);   /* legs */
    C3_PBox(c, pp, x, y + 56 * sc, 11, 7, 16 * sc, su);   /* swimsuit */
    C3_PBox(c, pp, x, y + 72 * sc, 11, 7, 34 * sc, (s >> 12) % 3 == 0 ? su : sk);   /* body */
    C3_PBox(c, pp - 15 / L, x, y + (armUp ? 104 : 72) * sc, 3, 3, 32 * sc, sk); C3_PBox(c, pp + 15 / L, x, y + 72 * sc, 3, 3, 32 * sc, sk);   /* arms - one up, throwing */
    C3_PBox(c, pp, x, y + 108 * sc, 7, 7, 16 * sc, sk); C3_PBox(c, pp, x, y + 122 * sc, 7.5, 7.5, 4, hr);   /* head, hair */
    C3_Obst(c, pp, x, 14); }
static void C3_BeachBall(C3Course *c, double pp, double x, double y, unsigned s)   /* a striped ball in the air */
{   if (C3_BhOn() && c->skRa && c->skRa->beachP[11]) return;   /* (in the thrower's hands: the sprite) */
    C3_PBox(c, pp, x, y, 10, 10, 20, 0xfff0f0f0u); C3_PBox(c, pp, x, y + 3, 10.5, 4, 14, k_c3Suit[(s >> 4) % 5]); C3_PBox(c, pp, x, y + 3, 4, 10.5, 14, k_c3Suit[(s >> 7) % 5 + 1]); }
/* bathing boxes (user, 2026-12-13: "put 3d beach houses on the beach please, they should be small and colourful" - the Australian beach boxes, Brighton Beach style): a little
   timber hut, its door and gable to the road, brightly painted walls, a door and a gable trim in other colours, white corner boards, a corrugated grey roof ridged
   front to back, on a low timber base.  fs: +1 / -1 the side its front faces (towards the road) */
static int C3_BoxRun(int k)   /* piece k in a run of bathing boxes: blocks of 8 pieces, one in four by the dice, a run of 2 .. 5 pieces from a random start in it */
{   unsigned h = (unsigned)(k / 8) * 2654435761u ^ 0x5bd1e995u; int st, len; h ^= h >> 13; h *= 0x85ebca6bu; h ^= h >> 16;
    if (h % 4) return 0; len = 2 + (int)((h >> 4) % 4); st = (int)((h >> 8) % (unsigned)(9 - len)); return k % 8 >= st && k % 8 < st + len; }
/* each run its own look (user 2026-12-13 "alternate their patterns and colours too please try to make each stretch unique"): a palette of four (bright, pastel, primary, sunset,
   tropical, sea), a colour scheme (a rainbow along the row, two colours alternating, one colour with the doors changing, every box its own) and a pattern (plain, horizontal
   stripes, two-tone, vertical boards - or alternating along the row) - C3_BoxLook */
static const unsigned k_c3BoxPal[6][6] = {   /* (ABGR) */
    { 0xff3030e0u, 0xff20d0f8u, 0xffd08a20u, 0xff40b848u, 0xffa040e8u, 0xff2080f0u },     /* bright: red, yellow, blue, green, pink, orange */
    { 0xffc8b4f4u, 0xffb0f0f8u, 0xfff0d0a8u, 0xffb8e8b8u, 0xffe0c0e8u, 0xffa8d4f8u },     /* pastel */
    { 0xff2828d8u, 0xff18c8f0u, 0xffc04018u, 0xfff4f4f4u, 0xff202020u, 0xff2828d8u },     /* primary: red, yellow, blue, white, black */
    { 0xff2048e8u, 0xff1890f8u, 0xff3060c8u, 0xff6040a0u, 0xff20b8f0u, 0xff4030b0u },     /* sunset: orange, amber, rust, plum, gold, crimson */
    { 0xff70d040u, 0xffd0c020u, 0xff9040e0u, 0xff30e0f0u, 0xffb0b030u, 0xff6060f0u },     /* tropical: lime, cyan, magenta, lemon, teal, coral */
    { 0xffb08030u, 0xffe0c890u, 0xfff4f4f4u, 0xff905018u, 0xffd8b060u, 0xff3070d0u } };   /* sea: blues, white, one orange */
static void C3_BoxLook(unsigned run, int i, unsigned *wall, unsigned *door, unsigned *trim, int *pat)   /* box i of run `run` */
{   unsigned h = run * 2654435761u ^ 0x27d4eb2du, r; const unsigned *P; int mode, pb, w, dd, tt;
    h ^= h >> 15; h *= 0x85ebca6bu; h ^= h >> 13; P = k_c3BoxPal[h % 6]; mode = (int)((h >> 3) % 4); pb = (int)((h >> 6) % 5); r = (h >> 9) ^ (unsigned)i * 0x9e3779b9u; r ^= r >> 16; r *= 0x7feb352du; r ^= r >> 15;
    w = mode == 0 ? (int)((h >> 12) + i) % 6 : mode == 1 ? (int)((h >> 12) + (i & 1) * 3) % 6 : mode == 2 ? (int)(h >> 12) % 6 : (int)(r % 6);
    dd = mode == 2 ? (int)((h >> 15) + i) % 6 : (w + 2 + (int)((h >> 18) % 3)) % 6; tt = (w + 4 + (int)((h >> 20) % 2)) % 6;
    *wall = P[w]; *door = P[dd]; *trim = (h >> 22) & 1 ? 0xfff4f4f4u : P[tt];
    if (*door == *wall) *door = 0xfff4f4f4u; if (*trim == *wall) *trim = 0xfff4f4f4u;
    *pat = pb == 4 ? (int)(i % 2 ? 1 + (h >> 24) % 3 : 0) : pb; }
static void C3_BathBoxNew(C3Course *c, double pp, double x, double y, unsigned wall, unsigned door, unsigned trim, int pat, double fs);   /* (below: C3_Bh) */
static int C3_SurfRack(C3Course *c, double pp, double x, double y, double sg, unsigned s);
static void C3_BathBox(C3Course *c, double pp, double x, double y, unsigned wall, unsigned door, unsigned trim, int pat, double fs)
{   if (c->skRa && ((C3_BhOn() && c->skRa->houseHD) || (c->skRa->tw0 && !getenv("RR_OLDHUT")))) { C3_BathBoxNew(c, pp, x, y, wall, door, trim, pat, fs); return; }
   /* (ABGR: red, yellow, blue, green, pink,
                                                                     orange, teal, purple, white) */
    double L = c->L, HA = 150, WA = 270, H = 330;   /* (wider, longer, set into the sand - user 2026-12-13 "kinda looks like they are floating") */
    double da = HA / L, eo = (HA + 22) / L, xf = x + fs * WA, xb = x - fs * WA;
    float a[3], b[3], cc[3], d[3], e[3], f[3]; int q;
    y -= 30;   /* (sunk into the sand: its base half buried, no gap under it on a slope) */
    C3_PBox(c, pp, x, y - 20, HA + 10, WA + 12, 26, 0xff3a5a7au);   /* (the base: timber) */
    C3_PBox(c, pp, x, y + 6, HA, WA, H, wall);   /* (the walls) */
    if (pat == 1) for (q = 0; q < 3; q++) C3_PBox(c, pp, x, y + 6 + H * (0.2 + 0.28 * q), HA + 1.5, WA + 1.5, H * 0.12, trim);   /* (horizontal stripes) */
    else if (pat == 2) C3_PBox(c, pp, x, y + 6, HA + 1.5, WA + 1.5, H * 0.45, door == 0xfff4f4f4u ? trim : 0xfff4f4f4u);   /* (two-tone: the lower part white / the trim) */
    else if (pat == 3) for (q = -2; q <= 2; q++) if (q) C3_PBox(c, pp + q * (HA / 3.0) / L, xf + fs * 1.5, y + 6, HA / 10.0, 1.5, H, trim);   /* (vertical boards down the front) */
    C3_PBox(c, pp, xf + fs * 5, y + 14, 42, 3, 220, door);   /* (the door, a knob) */
    C3_PBox(c, pp + 26 / L, xf + fs * 9, y + 115, 3, 3, 6, 0xff30c0e0u);
    C3_PBox(c, pp - (HA - 6) / L, xf + fs * 1, y + 6, 7, 4, H, 0xfff4f4f4u); C3_PBox(c, pp + (HA - 6) / L, xf + fs * 1, y + 6, 7, 4, H, 0xfff4f4f4u);   /* (corner boards) */
    C3_Point(c, pp - eo, xf + fs * 4, y + H, a); C3_Point(c, pp + eo, xf + fs * 4, y + H, b); C3_Point(c, pp, xf + fs * 4, y + H + 140, cc);   /* (the front gable, in the trim colour) */
    C3_Quad(c, a, b, cc, cc, trim); C3_Quad(c, cc, cc, b, a, trim);
    C3_Point(c, pp - da, xf + fs * 6, y + H + 14, a); C3_Point(c, pp + da, xf + fs * 6, y + H + 14, b); C3_Point(c, pp, xf + fs * 6, y + H + 118, cc);   /* (inside it the wall colour: a trim band left round it) */
    C3_Quad(c, a, b, cc, cc, wall); C3_Quad(c, cc, cc, b, a, wall);
    C3_Point(c, pp - eo, xb, y + H, a); C3_Point(c, pp + eo, xb, y + H, b); C3_Point(c, pp, xb, y + H + 140, cc); C3_Quad(c, a, b, cc, cc, wall); C3_Quad(c, cc, cc, b, a, wall);   /* (the back gable) */
    C3_Point(c, pp, xf + fs * 18, y + H + 144, a); C3_Point(c, pp, xb - fs * 18, y + H + 144, b);   /* (the roof: two slopes from the ridge, front to back, overhanging) */
    C3_Point(c, pp - eo, xb - fs * 18, y + H - 6, cc); C3_Point(c, pp - eo, xf + fs * 18, y + H - 6, d); C3_Point(c, pp + eo, xb - fs * 18, y + H - 6, e); C3_Point(c, pp + eo, xf + fs * 18, y + H - 6, f);
    C3_Quad(c, a, b, cc, d, 0xffc4c8ccu); C3_Quad(c, d, cc, b, a, 0xffc4c8ccu); C3_Quad(c, b, a, f, e, 0xffb4b8bcu); C3_Quad(c, e, f, a, b, 0xffb4b8bcu);
    C3_Obst(c, pp, x, 120); }
static void C3_Billboard(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra);   /* (below) */
/* rocks on scree (user note 2026-12-13 at Pacific Highway 4174: "this sand here can you put black boulders or rock surfaces on it please, raised ones"): a cell painted SCREE grows
   boulders and low rock shelves standing out of it - black basalt on a side that runs down to the sea (SURF / WATER on it), grey granite elsewhere; the game only */
static void C3_RockFloor(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, int sea, int tex)
{   double w = fabs(u1 - u0); unsigned s = (unsigned)k * 2654435761u ^ (unsigned)(int)(u0 * 3.0) * 2246822519u ^ 0x3c6ef372u; int i, n;
    if (c->noGround || w < 200 || getenv("RR_NOSCREEROCKS")) return;
    n = 2 + (int)(w / 260.0); if (n > 14) n = 14;
    for (i = 0; i < n; i++) { double f, pp, t, a0, a1, y0, y1, x, y, r; unsigned col, rs;
        s = s * 1664525u + 1013904223u; f = 0.06 + 0.88 * ((s >> 8) / 16777216.0); s = s * 1664525u + 1013904223u; pp = k + 0.05 + 0.9 * ((s >> 8) / 16777216.0);
        t = pp - k; a0 = u0 + (v0 - u0) * t; a1 = u1 + (v1 - u1) * t; y0 = h0 + (g0 - h0) * t; y1 = h1 + (g1 - h1) * t; x = a0 + (a1 - a0) * f; y = y0 + (y1 - y0) * f;
        s = s * 1664525u + 1013904223u; rs = s;
        r = (s >> 28) < 3 ? 260 + (s >> 8) % 200 : (s >> 28) < 9 ? 120 + (s >> 8) % 120 : 50 + (s >> 8) % 60;   /* (a few big ones, most middling, some small) */
        {   double e0 = fabs(x - a0), e1 = fabs(x - a1), m = (e0 < e1 ? e0 : e1) / 1.5; if (r > m) r = m; if (r < 40) continue; }   /* (inside its own strip: the big ones kept off the verge and the road) */
        col = sea ? ((s >> 4) % 3 == 0 ? 0xff2c2e32u : (s >> 4) % 3 == 1 ? 0xff24262au : 0xff363a3eu) : ((s >> 4) % 2 ? 0xff8c9094u : 0xff7a7e84u);
        {   int bt = sea && c->skRa && c->skRa->basaltTex > 0 ? c->skRa->basaltTex - 1 : -1, rt = sea ? bt : tex;   /* (by the sea black basalt: its picture, BASALT.png - else flat black; the rock
                                                                                                                       picture is a pale sandstone) */
            if (bt >= 0) col = (s >> 4) % 3 == 0 ? 0xffd8d8d8u : (s >> 4) % 3 == 1 ? 0xffc4c4c4u : 0xffeaeaeau;   /* (the picture's own dark: a light tint) */
            C3_Rock(c, pp, x, y - r * 0.15, r, rs, col, rt); { static int old = -1; if (old < 0) old = getenv("RR_OLDSCREESOLID") != NULL; if (!old) C3_Obst(c, pp, x, r * 0.8); }   /* (solid - user 2026-12-16 "the ... rocks arent treated as obstacles?") */
            if (r > 250) C3_Rock(c, pp + r * 0.5 / c->L, x + r * 0.45, y - r * 0.2, r * 0.55, rs * 2654435761u, col, rt); }   /* (a big one: a second lump beside it, a shelf) */
        C3_Obst(c, pp, x, r * 0.7); } }
static int C3_SeaSideNear(const C3Course *c, const RxAssets *ra, int k, int side)   /* 1: the side has the sea by it - WATER / SURF / a sea cliff painted within C3_SEANEAR pieces (note 2026-12-15
                                                                                       Peninsula 3708 "remove the umbrellas from the right hand side of the road and the people. they should only be near
                                                                                       the water": a beach's things only on the sea's side).  RR_OLDBEACHSIDE=1 every beach */
{   static int old = -1; int j;
#define C3_SEANEAR 16
    if (old < 0) old = getenv("RR_OLDBEACHSIDE") != NULL;
    if (old) return 1;
    for (j = k - C3_SEANEAR; j <= k + C3_SEANEAR; j++) if (j >= 0 && j < c->n && (C3_ExtSideHas(ra, j, c->obH, side, C3_GWATER) || C3_ExtSideHas(ra, j, c->obH, side, C3_GSURF) || C3_ExtSideHas(ra, j, c->obH, side, C3_GSEACLIFF))) return 1;
    return 0; }
static void C3_BeachFloor(C3Course *c, int k, int cell, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1)
{   double w = fabs(u1 - u0); unsigned s = (unsigned)k * 2654435761u ^ (unsigned)(int)(u0 * 3.0) * 2246822519u ^ 0x68e31da4u; int i, n, bare;
    static const unsigned tw[6] = { 0xff3a3ae0u, 0xffe0a040u, 0xff40c8f0u, 0xfff0f0f0u, 0xff6ad86au, 0xffc060e8u };
    {   static int off = -1; if (off < 0) off = getenv("RR_NOBEACHP") != NULL; if (off) return; }   /* (test switch RR_NOBEACHP=1: no beach things) */
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDPENBEACH") != NULL; bare = g_c3GroundTrack == 3 && !old; }   /* (the Peninsula: no umbrellas, no people on the sand - user
                                                                     2026-12-16 "remove the beach goers and umbrellas please in this map only peninsula"; towels, cool boxes, sandcastles
                                                                     kept.  RR_OLDPENBEACH=1 as before) */
    if (c->noGround || w < 300) return;
    s = (s ^ (s >> 15)) * 2246822519u; n = 1 + (int)(w / 700.0); if (n > 5) n = 5;
    if (cell == 2 && k % 14 == 7) {   /* a lifeguard tower: four legs, a deck, a hut with a roof, a ladder */
        double t = 0.5, a0 = u0 + (v0 - u0) * t, a1 = u1 + (v1 - u1) * t, y0 = h0 + (g0 - h0) * t, y1 = h1 + (g1 - h1) * t, x = (a0 + a1) * 0.5, y = (y0 + y1) * 0.5, pp = k + t; int lx, lz;
        for (lx = -1; lx <= 1; lx += 2) for (lz = -1; lz <= 1; lz += 2) C3_PBox(c, pp + lz * 70 / c->L, x + lx * 70, y - 20, 6, 6, 300, 0xffe8e8e8u);
        C3_PBox(c, pp, x, y + 280, 100, 100, 14, 0xff8cb4d2u); C3_PBox(c, pp, x, y + 294, 80, 80, 150, 0xff3c3cd2u); C3_PBox(c, pp, x, y + 444, 96, 96, 14, 0xffe8e8e8u);
        {   double fx[4][2] = { { -12, -40 }, { 12, -40 }, { 12, 40 }, { -12, 40 } }, fy[4][2] = { { -40, -12 }, { 40, -12 }, { 40, 12 }, { -40, 12 } }; double ox = x + (x < 0 ? 81 : -81);   /* (the red cross, on its road side, white behind) */
            C3_PFace(c, pp, ox, y + 370, fx, 4, 0xfff4f4f4u); C3_PFace(c, pp, ox, y + 370, fy, 4, 0xfff4f4f4u); }
        C3_Perch(c, pp - 60 / c->L, x, y + 460); C3_Perch(c, pp + 60 / c->L, x, y + 460);   /* (gulls on its roof - world3d.inc W3Birds) */
        C3_Obst(c, pp, x, 110); return; }
    if (cell == 2 && w > 520 && C3_BoxRun(k) && !getenv("RR_NOBATHBOX")) {   /* a row of bathing boxes out on the sand (random stretches: C3_BoxRun; test switch RR_NOBATHBOX=1) */
        int inA = fabs(u0) < fabs(u1), j, nb = (int)(c->L / 360); double fs;   /* (inA: u0 the inner point - nearer the road's centre line) */
        if (nb < 1) nb = 1; if (nb > 4) nb = 4;
        fs = inA ? (u0 > u1 ? -1 : 1) : (u1 > u0 ? -1 : 1);   /* (the front - door and gable - faces out over the beach to the sea, user 2026-12-13 "should all face the beach") */
        for (j = 0; j < nb; j++) { double t = (j + 0.5) / nb, a0 = u0 + (v0 - u0) * t, a1 = u1 + (v1 - u1) * t, y0 = h0 + (g0 - h0) * t, y1 = h1 + (g1 - h1) * t,
                ia = inA ? a0 : a1, oa = inA ? a1 : a0, yi = inA ? y0 : y1, yo = inA ? y1 : y0, dw = fabs(oa - ia), x = ia + (oa > ia ? 1 : -1) * (dw * 0.17 > 330 ? (dw * 0.17 < dw - 300 ? dw * 0.17 : dw - 300) : 330), fr = (x - ia) / (oa - ia);   /* (out towards the water - user "a little bit closer to the water") */
            {   unsigned bw, bd, bt; int pt; C3_BoxLook((unsigned)(k / 8), (k % 8) * nb + j, &bw, &bd, &bt, &pt); C3_BathBox(c, k + t, x, yi + (yo - yi) * fr, bw, bd, bt, pt, fs); } }
        return; }
    int bv = c->nv; g_c3ObstBeach = 1;   /* (from here on what people brought, but for the sandcastles) */
    if (w > 900 && (s >> 5) % 3 == 0 && !bare) {   /* people playing: a pair with a ball, or (one in four) a volleyball net with two each side */
        double t = 0.5, a0 = u0 + (v0 - u0) * t, a1 = u1 + (v1 - u1) * t, y0 = h0 + (g0 - h0) * t, y1 = h1 + (g1 - h1) * t, xm = (a0 + a1) * 0.5, ym = (y0 + y1) * 0.5, pp = k + 0.3 + 0.4 * ((s >> 11) % 100) / 100.0;
        unsigned r = s * 2246822519u;
        if ((s >> 9) % 4 == 0 && w > 1300) { int j; double sp = 260;   /* the net: two posts, a band; two players each side */
            C3_PBox(c, pp - 130 / c->L, xm, ym - 10, 3, 3, 175, 0xffd8d8d8u); C3_PBox(c, pp + 130 / c->L, xm, ym - 10, 3, 3, 175, 0xffd8d8d8u); C3_PBox(c, pp, xm, ym + 120, 130, 1, 45, 0xff303030u); C3_PBox(c, pp, xm, ym + 162, 130, 1.5, 4, 0xfff0f0f0u);
            for (j = 0; j < 4; j++) C3_Stander(c, pp + ((j & 1) ? 60 : -60) / c->L, xm + ((j & 2) ? sp : -sp) * (0.6 + 0.3 * ((r >> (j * 4)) % 10) / 10.0), ym, r ^ (unsigned)j * 0x9e3779b9u, j == 1 ? 1 : j == 2 && C3_BhOn() ? 2 : 0);
            C3_BeachBall(c, pp + 40 / c->L, xm - 90, ym + 230, r); C3_Obst(c, pp, xm, 40); }
        else { double sp = 170 + (r >> 5) % 120;   /* two throwing a ball */
            C3_Stander(c, pp, xm - sp, ym, r, 1); C3_Stander(c, pp, xm + sp, ym, r ^ 0x5bd1e995u, C3_BhOn() ? 2 : 0); C3_BeachBall(c, pp, xm - sp * 0.2, ym + 180 + (r >> 9) % 60, r); } }
    for (i = 0; i < n; i++) {
        double f, pp, x, y, t, a0, a1, y0, y1; int kind;
        s = s * 1664525u + 1013904223u; f = 0.10 + 0.80 * ((s >> 8) / 16777216.0); s = s * 1664525u + 1013904223u; pp = k + 0.08 + 0.84 * ((s >> 8) / 16777216.0);
        t = pp - k; a0 = u0 + (v0 - u0) * t; a1 = u1 + (v1 - u1) * t; y0 = h0 + (g0 - h0) * t; y1 = h1 + (g1 - h1) * t; x = a0 + (a1 - a0) * f; y = y0 + (y1 - y0) * f;
        s = s * 1664525u + 1013904223u; kind = (int)((s >> 24) % 100);
        if (kind < 55 && bare) kind = 100;   /* (no umbrella here, nothing in its place) */
        if (kind < 55) { C3_Umbrella(c, pp, x, y, s); kind = (s >> 3) % 3 ? 90 : 100; }   /* (an umbrella - most with a towel under it) */
        if (kind >= 55 && kind < 92) {   /* a towel, flat on the sand (two colours: stripes) */
            int sb = (s >> 27) % 5 < 3; double ang = sb ? 1.5707963 : ((s >> 6) % 628) / 100.0, ca = cos(ang), sa = sin(ang), hl = 85, hw = 38; if (sb && !bare && C3_BeachPerson(c, pp, x + 60, y, s * 2654435761u, 0)) continue; unsigned t0 = tw[(s >> 11) % 6], t1 = tw[(s >> 14) % 6]; int st;
            for (st = 0; st < 3; st++) { double l0 = -hl + 2 * hl * st / 3, l1 = -hl + 2 * hl * (st + 1) / 3; float q[4][3]; int m;
                double cx[4] = { l0, l1, l1, l0 }, cz[4] = { -hw, -hw, hw, hw };
                for (m = 0; m < 4; m++) C3_Point(c, pp + (cx[m] * ca - cz[m] * sa) / c->L + 0.0, x + 60 + cx[m] * sa + cz[m] * ca, y + 2, q[m]);
                C3_Quad(c, q[0], q[1], q[2], q[3], st == 1 ? t1 : t0); C3_Quad(c, q[3], q[2], q[1], q[0], st == 1 ? t1 : t0); }
            if (sb && !bare) C3_Sunbather(c, pp, x + 60, y, s * 2654435761u); }   /* (someone lying on it - user, 2026-11-29) */
        else if (kind < 96) { C3_PBox(c, pp, x, y - 2, 18, 28, 30, 0xff2a6ae8u); C3_PBox(c, pp, x, y + 28, 19, 29, 5, 0xfff0f0f0u); C3_Obst(c, pp, x, 28); }   /* a cool box */
        else if (kind < 100) { C3_BeachMark(c, bv); g_c3ObstBeach = 0;
          if (c->skRa && c->skRa->castleTex) { const RxTex *ct = &c->skRa->tex[c->skRa->castleTex - 1];   /* a sandcastle: its picture, about 110 high */
            C3_Billboard(c, pp, x, y - 6, c->skRa->castleTex - 1, ct->w / 2, ct->h, (float)(110.0 / ct->h), (s >> 29) & 1, c->skRa); C3_Obst(c, pp, x, 40); }
          else { int m; for (m = 0; m < 3; m++) C3_PBox(c, pp, x, y - 4 + m * 18, 36 - m * 10, 36 - m * 10, 20, 0xff7aaed2u); }   /* a sandcastle */
          bv = c->nv; g_c3ObstBeach = 1; }
    }
    C3_BeachMark(c, bv); g_c3ObstBeach = 0;
}
/* things along a footpath (user, 2026-11-28: "For sierra Nevada can you put props throughout the side foot paths please"): on a verge painted a path (SANDPATH, TRAIL, BOARDWALK,
   GRAVEL, WOODCHIP), every few pieces by the dice, at its outer edge - a park bench facing the road, a litter bin, a trail marker post, a picnic table, a lamp post; the bench,
   table and posts solid.  The game only */
static int C3_ExtSideHas(const RxAssets *ra, int k, int h, int side, int g)   /* piece k's side (half h) has ground g painted on its verge .. P3 */
{   const RrcExtra *x; unsigned w = RRC_BAND | RRC_GEN | (unsigned)g; int c;
    if (!ra || !ra->ext || k < 0 || k >= ra->next) return 0; x = &ra->ext[k];
    if (x->cell[h & 1][side & 1][0] == w || x->cell[h & 1][side & 1][1] == w) return 1;
    for (c = 0; c < 3; c++) if (x->band[h & 1][side & 1][c] == w) return 1;
    return 0; }
/* a beach path's safety barrier (user, 2026-11-28: "the beach sidewalks ... look strange, like half sand and half ashaplt. make a new safety barrier for them which has sand variety on
   it"): along the road's edge of a SANDPATH verge beside a beach a low concrete barrier, sloped faces, in the beach's sand (BEACH's picture, tinted warm); solid */
static void C3_SandBarrier(C3Course *c, int k, int left, double e0, double e1, double y0, double y1, int tex)
{   static const double pr[5][2] = { { 0, 0 }, { 6, 18 }, { 16, 60 }, { 21, 78 }, { 30, 82 } }; double sg = left ? -1 : 1; int i, j; float A[3], B[3], CC[3], D[3], uv[8];
    for (j = 0; j < 2; j++) for (i = 0; i < 4; i++) {   /* (the road face, then the far one - mirrored about the top's middle, 30 out) */
        double a0 = j ? 60 - pr[i][0] : pr[i][0], a1 = j ? 60 - pr[i + 1][0] : pr[i + 1][0], b0 = pr[i][1], b1 = pr[i + 1][1];
        C3_Point(c, k, e0 + sg * a0, y0 + b0, A); C3_Point(c, k, e0 + sg * a1, y0 + b1, B); C3_Point(c, k + 1, e1 + sg * a1, y1 + b1, CC); C3_Point(c, k + 1, e1 + sg * a0, y1 + b0, D);
        uv[0] = 0; uv[1] = (float)(b0 / 128); uv[2] = 0; uv[3] = (float)(b1 / 128); uv[4] = (float)(c->L / 128); uv[5] = uv[3]; uv[6] = uv[4]; uv[7] = uv[1];
        if (tex >= 0) { C3_QuadTint(c, A, B, CC, D, 0xffffffffu, tex, uv, 0xffc8dcecu); C3_QuadTint(c, D, CC, B, A, 0xffffffffu, tex, uv, 0xffc8dcecu); }
        else { C3_Quad(c, A, B, CC, D, 0xff9cc0d8u); C3_Quad(c, D, CC, B, A, 0xff9cc0d8u); } }
    for (i = 0; i < 4; i++) C3_Obst(c, k + i / 4.0, e0 + (e1 - e0) * i / 4.0 + sg * 30, 30); }
/* a beach path's wall (user note 2026-11-29, Pacific Highway: "the wall here should be further to the right please where the safety barrier is placed normally. dont put them close
   to the road ... they should be like cobble stone walls. and it shouldnt be instant kill. and put gaps in the walls please"): a low wall of sandy cobbles (the cabins' stone, tinted
   warm) along the verge's outer edge - its line e0 (at k) .. e1 (at k + 1), heights y0 / y1 - in quarter-piece lengths, a gap now and then (a way down to the sand), a capstone on
   top, a pier at each gap's sides.  Not solid (C3_SandBarrier was: the rider crashed) */
static void C3_BeachWall(C3Course *c, int k, int left, double e0, double e1, double y0, double y1, int tex)
{   if (!c->obH && k >= 0 && k < c->n && C3_ObRoom(c)) { double f = left ? 1 : -1;   /* (a barrier, not an obstacle: the player held off its road face - the capstone's,
                                                                 2 x 22 wide - gaps and all; it knocked the player off before, onto the sand = the race lost) */
        c->sw[k][left ? 0 : 1][0] = (float)(e0 + f * 40); c->sw[k][left ? 0 : 1][1] = (float)(e1 + f * 40); }
    double sg = left ? -1 : 1, T = 18, H = 64; int q; unsigned s = (unsigned)k * 2654435761u ^ (left ? 0x6b1du : 0x2f33u);
    for (q = 0; q < 4; q++) { unsigned r = (s ^ (unsigned)q * 0x9e3779b9u) * 2246822519u; int gap = ((r >> 13) % 9) == 0, f, gl, gr;
        double t0 = q / 4.0, t1 = (q + 1) / 4.0, x0 = e0 + (e1 - e0) * t0 - sg * T, x1 = e0 + (e1 - e0) * t1 - sg * T, z0 = y0 + (y1 - y0) * t0, z1 = y0 + (y1 - y0) * t1;
        if (gap) continue;
        if ((r >> 20) % 3 == 0) C3_Perch(c, k + (t0 + t1) * 0.5, (x0 + x1) * 0.5, (z0 + z1) * 0.5 + H + 8);   /* (a gull on the capstone - world3d.inc W3Birds) */
        {   unsigned r2 = ((s ^ (unsigned)((q + 3) & 3) * 0x9e3779b9u) * 2246822519u), r3 = ((s ^ (unsigned)((q + 1) & 3) * 0x9e3779b9u) * 2246822519u);
            gl = q > 0 && ((r2 >> 13) % 9) == 0; gr = q < 3 && ((r3 >> 13) % 9) == 0; }   /* (a gap before / after: a pier on that end) */
        for (f = 0; f < 2; f++) {   /* the wall: its road face, its sea face, its top - then the capstone, a little wider */
            double w = f ? T + 4 : T, b = f ? H : -30, tp = f ? H + 8 : H; unsigned tn = f ? 0xffd8ecf8u : 0xffa8c8e0u; float A[3], B[3], CC[3], D[3], uv[8];
            C3_Point(c, k + t0, x0 - w, z0 + b, A); C3_Point(c, k + t1, x1 - w, z1 + b, B); C3_Point(c, k + t1, x1 - w, z1 + tp, CC); C3_Point(c, k + t0, x0 - w, z0 + tp, D);
            uv[0] = (float)(t0 * c->L / 96); uv[1] = (float)((tp - b) / 96); uv[2] = (float)(t1 * c->L / 96); uv[3] = uv[1]; uv[4] = uv[2]; uv[5] = 0; uv[6] = uv[0]; uv[7] = 0;
            if (tex >= 0) { C3_QuadTint(c, A, B, CC, D, 0xffffffffu, tex, uv, tn); C3_QuadTint(c, D, CC, B, A, 0xffffffffu, tex, uv, tn); } else { C3_Quad(c, A, B, CC, D, tn); C3_Quad(c, D, CC, B, A, tn); }
            C3_Point(c, k + t0, x0 + w, z0 + b, A); C3_Point(c, k + t1, x1 + w, z1 + b, B); C3_Point(c, k + t1, x1 + w, z1 + tp, CC); C3_Point(c, k + t0, x0 + w, z0 + tp, D);
            if (tex >= 0) { C3_QuadTint(c, A, B, CC, D, 0xffffffffu, tex, uv, tn); C3_QuadTint(c, D, CC, B, A, 0xffffffffu, tex, uv, tn); } else { C3_Quad(c, A, B, CC, D, tn); C3_Quad(c, D, CC, B, A, tn); }
            C3_Point(c, k + t0, x0 - w, z0 + tp, A); C3_Point(c, k + t1, x1 - w, z1 + tp, B); C3_Point(c, k + t1, x1 + w, z1 + tp, CC); C3_Point(c, k + t0, x0 + w, z0 + tp, D);
            uv[1] = (float)(2 * w / 96); uv[3] = uv[1];
            if (tex >= 0) { C3_QuadTint(c, A, B, CC, D, 0xffffffffu, tex, uv, tn); C3_QuadTint(c, D, CC, B, A, 0xffffffffu, tex, uv, tn); } else { C3_Quad(c, A, B, CC, D, tn); C3_Quad(c, D, CC, B, A, tn); }
            if (!f) { int e; for (e = 0; e < 2; e++) { double t = e ? t1 : t0, x = e ? x1 : x0, z = e ? z1 : z0;   /* (the ends: closed) */
                C3_Point(c, k + t, x - w, z + b, A); C3_Point(c, k + t, x + w, z + b, B); C3_Point(c, k + t, x + w, z + tp, CC); C3_Point(c, k + t, x - w, z + tp, D);
                if (tex >= 0) { C3_QuadTint(c, A, B, CC, D, 0xffffffffu, tex, uv, tn); C3_QuadTint(c, D, CC, B, A, 0xffffffffu, tex, uv, tn); } else { C3_Quad(c, A, B, CC, D, tn); C3_Quad(c, D, CC, B, A, tn); } } } }
        if (gl) C3_PBox(c, k + t0 + 16.0 / c->L, x0, z0 - 20, 16, 26, H + 34, 0xffc4dcf0u);   /* (the piers by a gap) */
        if (gr) C3_PBox(c, k + t1 - 16.0 / c->L, x1, z1 - 20, 16, 26, H + 34, 0xffc4dcf0u); } }
static int C3_BeachRailSide(const RxAssets *ra, const RoadSection *s, int k, int h, int side);   /* (below: a SANDPATH verge beside a beach - its wall, no guard rail) */
/* things along a verge (user, 2026-11-28: "For sierra Nevada can you put props throughout the side foot paths please"; 2026-11-29 "sierra nevada needs more prop population overall on
   side curbs etc like how the other maps have. also more snow themed ones where the snow starts"): on a course of the Course Editor's, the game only -
   - a beach path (SANDPATH beside a beach): its sand barrier at the road's edge, nothing else;
   - every country verge: a reflector post every second piece at its outer edge (white, a black band, an amber reflector), not solid;
   - on a path verge about every other piece, elsewhere one in four: a park bench, a litter bin, a trail marker post, a picnic table, a lamp post, a log seat, a rock cairn, a
     wooden direction sign; where the side is snow (SNOW painted on it) instead: snow poles, a snowman, a snow-covered bench, a ski rack with skis, a sled, a CHAINS sign */
static void C3_GroundTrees(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, int tex, int g, double aspect);   /* (below) */
static int C3_SnowTop(int k)   /* the Sierra past piece 3040: the trees with snow on their tops (ground_art.h C3G_Frost - user note 2026-12-15 at 3053); RR_OLDTREESNOW=1 none */
{   static int old = -1; if (old < 0) old = getenv("RR_OLDTREESNOW") != NULL;
    return !old && g_c3GroundTrack == 2 && k >= 3040; }
static int C3_CabCode(const RxAssets *ra, int k, int h, int side);   /* (below) */
/* a city pavement's things (user note 2026-11-29, the Peninsula: "put more props on the concrete side walks just take it from the original map"): on a CONCRETE verge with
   buildings behind (a street), the game only, about every other piece by the dice, near the kerb as in The City - a fire hydrant, a parking meter, a newspaper box, a street
   lamp, a litter bin, a bench, a post box, a bus stop sign; solid.  u0 / u1: the verge's inner (kerb) and outer edges at k, v0 / v1 at k + 1; h0 / g0 the kerb's heights */
static void C3_StreetProp1(C3Course *c, int k, int left, double u0, double u1, double h0, double v0, double v1, double g0, int houses, int slot, int nslot);
static int C3_SpriteNamed(const C3Course *c, RxAssets *ra, const char *name, int *t, int *ax, int *ay, float *unit);   /* (below: a sprite of the course's own sets by name) */
static void C3_Billboard(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra);
static void C3_BillboardEx(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra, int cut);
static void C3_TreePit(C3Course *c, double p, double x, double half, double g);   /* (below: the City's tree pit, its leaves) */
static void C3_Leaves(C3Course *c, double p, double x, double half, double g, double curb, unsigned col);
static unsigned C3_LeafColour(const RxAssets *ra, int t);
#define C3_RIM 6.0
static int C3_PropSprite(C3Course *c, double pp, double x, double y, const char *name, int mirror)   /* the course's own sprite `name` standing at (pp, x), ground y: 1, else 0 (none: the
                                                                    caller builds its own) - the Peninsula's street and yard props (user, 2026-12-01 "convert the props more into sprites
                                                                    if they are not already") */
{   int tt, ax, ay; float un; RxAssets *ra = c->skRa;
    if (!ra || !C3_SpriteNamed(c, ra, name, &tt, &ax, &ay, &un)) return 0;
    C3_Billboard(c, pp, x, y, tt, ax, ay, un, mirror, ra); return 1; }
static int C3_PropSpriteAny(C3Course *c, double pp, double x, double y, const char *const *names, int mirror)   /* the first of names (NULL-ended) this course has a picture of (C3_PropSprite) */
{   for (; *names; names++) if (C3_PropSprite(c, pp, x, y, *names, mirror)) return 1; return 0; }
/* the litter bins and rock cairns as the game's own pictures on every course (user, 2026-12-03: "can you replace the bin props with sprites please", "replcae these with sprites
   please ... Whatever it is supposed to be" - the beach path's cairns of four drawn rocks): a bin, else the course's rocks; the drawn ones only where no picture is found */
/* the greenery on the cliff tops of the Pacific Coast Highway (user, 2026-12-03: "Can you put shrubbery or trees or tuffs on all the cliff tops in pacific coast highway
   please", "different ... shrubbery varieties for each level 3,4,5 segments"): on the flat top past a cliff (C3_Skirt), the course's own pictures standing - a few a piece and
   side, more from level to level, back from the edge; levels 1 - 2 round bushes and broad trees, level 3 coastal cypress and pines in light scrub, level 4 dark conifers and
   thick bushes, level 5 the dry autumn colours.  u0 / h0: the top's inner edge and height at piece k, u1 / h1 at k + 1.  0: none of the pictures (the caller's own bushes) */
static int C3_LevelOf(const C3Course *c, int k);   /* (below) */
static double C3_RowHAt(const C3Row *r, int side, int i0, double u)   /* the ground's height on row r at lateral u, out on side from its point i0 (0 .. 6; flat past the last) */
{   int i; double sg = side ? 1 : -1;
    for (i = i0; i < 6; i++) { int a = side ? 8 + i : 6 - i, b = side ? 9 + i : 5 - i; double ua = r->u[a] * sg, ub = r->u[b] * sg, x = u * sg;
        if (x <= ub || i == 5) { double t = ub - ua > 1 ? (x - ua) / (ub - ua) : 1; if (t < 0) t = 0; if (t > 1) t = 1; return r->h[a] + (r->h[b] - r->h[a]) * t; } }
    return r->h[side ? 14 : 0]; }
static int C3_CliffTopGreen(C3Course *c, int k, int side, const C3Row *r0, const C3Row *r1, int i0);
static void C3_HutHill(C3Course *c, int k, const RoadSection *s0, const C3Row *r0, const C3Row *r1, RxAssets *ra)   /* the Pacific Coast Highway's grass hill behind the beach huts
                         (user note 2026-12-08 piece 1092 "more foilage shrubbery on this hill please trees etc dont make it too dense"): on a side with huts whose ground rises
                         past them (its last point 250 up), from the foot of its first rise (a point 150 up) out 3500 - two of the level's bushes a piece by the dice, now and then a tree */
{   static const char *const bush[4][4] = { { "BUSHC", "BUSHE", "BSHCMB", "BUSHF" }, { "BUSHG", "BUSHJ", "BSHCMC", "BUSHE" }, { "BUSHF", "BSHCMC", "BUSHC", "BUSHJ" }, { "BSHCMD", "BUSHE", "BUSHG", "BSHCMB" } };
    static const char *const tree[4][3] = { { "TREEN2", "TREEQ", "TREEJ3" }, { "TREER", "TREES", "TREEZB" }, { "TREEW", "TREEX1", "TREE2" }, { "TREEU1", "TREEUCA", "TREEZ" } };
    int side, lv, set;
    if (g_c3GroundTrack != 5 || c->noGround || !ra) return;
    lv = C3_LevelOf(c, k); set = lv >= 5 ? 3 : lv == 4 ? 2 : lv == 3 ? 1 : 0;
    for (side = 0; side < 2; side++) { int i0 = 0, i, j; double sg = side ? 1 : -1, ua, ub; unsigned s = (unsigned)k * 2246822519u ^ (side ? 0x7f4a7c15u : 0x2545f491u);
        if (C3_SideBld(ra, s0, k, 0, side) <= 0 || r0->h[side ? 14 : 0] < 250 || r1->h[side ? 14 : 0] < 250) continue;
        for (i = 1; i <= 6 && !i0; i++) { int a = side ? 8 + i : 6 - i; if (r0->h[a] >= 150 && r1->h[a] >= 150) i0 = i; }
        if (!i0) continue;
        if (i0 > 1) i0--;   /* (from the hill's foot: the slope up from behind the huts is what shows) */
        ua = r0->u[side ? 8 + i0 : 6 - i0]; ub = r1->u[side ? 8 + i0 : 6 - i0];
        for (j = 0; j < 2; j++) { int isTree, tt, ax, ay; float un; double pp, t, out, x, y, ht; const char *nm;
            s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; s += 0x9e3779b9u;
            pp = k + (j + 0.1 + 0.8 * ((s >> 8) % 1000) / 1000.0) / 2; t = pp - k; out = 100 + 3400 * ((s >> 3) % 1000) / 1000.0;
            x = ua + (ub - ua) * t + sg * out;
            {   double ya = C3_RowHAt(r0, side, i0, x), yb = C3_RowHAt(r1, side, i0, x); y = ya + (yb - ya) * t; }
            isTree = (s >> 24) % 100 >= 75; nm = isTree ? tree[set][((s >> 26) & 63) % 3] : bush[set][(s >> 20) & 3];
            if (!C3_SpriteNamed(c, ra, nm, &tt, &ax, &ay, &un)) continue;
            ht = isTree ? 700 + 500 * (((s >> 5) % 100) / 100.0) : 200 + 180 * (((s >> 5) % 100) / 100.0);
            un = (float)(ht / (ra->tex[tt].h > 0 ? ra->tex[tt].h : 64));
            C3_Billboard(c, pp, x, y - 15, tt, ax, ay, un, (s >> 30) & 1, ra); C3_Obst(c, pp, x, 35); } } }
static void C3_CliffTops(C3Course *c, int k, const C3Row *r0, const C3Row *r1)   /* the Pacific Coast Highway's cliff tops by the road: each side's first raised point (over 600) whose span
                                                                                  on out is no cliff face (it rises less than 0.8 across) - the greenery from there (C3_CliffTopGreen) */
{   int side, i;
    if (g_c3GroundTrack != 5 || c->noGround) return;
    for (side = 0; side < 2; side++) for (i = 1; i <= 6; i++) { int a = side ? 8 + i : 6 - i, b = side ? 9 + i : 5 - i;
        {   double lo = i >= 4 ? 300 : 600; if (r0->h[a] < lo || r1->h[a] < lo) continue; }   /* (from P2 out a lower hill too - the green hill behind the huts, user note 2026-12-08
                                                                                             piece 1092 "more foliage shrubbery on this hill ... not too dense") */
        if (i < 6 && (r0->h[b] - r0->h[a] > 0.8 * fabs(r0->u[b] - r0->u[a]) + 150 || r1->h[b] - r1->h[a] > 0.8 * fabs(r1->u[b] - r1->u[a]) + 150)) continue;   /* (still the face: on up) */
        C3_CliffTopGreen(c, k, side, r0, r1, i); break; } }
static int C3_CliffTopGreen(C3Course *c, int k, int side, const C3Row *r0, const C3Row *r1, int i0)
{   int ia = side ? 8 + i0 : 6 - i0; double u0 = r0->u[ia], u1 = r1->u[ia];   static const char *const bush[4][4] = { { "BUSHC", "BUSHE", "BSHCMB", "BUSHF" }, { "BUSHG", "BUSHJ", "BSHCMC", "BUSHE" }, { "BUSHF", "BSHCMC", "BUSHC", "BUSHJ" }, { "BSHCMD", "BUSHE", "BUSHG", "BSHCMB" } };
    static const char *const tree[4][3] = { { "TREEN2", "TREEQ", "TREEJ3" }, { "TREER", "TREES", "TREEZB" }, { "TREEW", "TREEX1", "TREE2" }, { "TREEU1", "TREEUCA", "TREEZ" } };
    static const int per[4] = { 3, 4, 4, 5 };
    int lv = C3_LevelOf(c, k), set = lv >= 5 ? 3 : lv == 4 ? 2 : lv == 3 ? 1 : 0, i, any = 0; double sg = side ? 1 : -1;
    unsigned s = (unsigned)k * 2654435761u ^ (side ? 0x68e31da4u : 0x1b56c4e9u);
    {   static int off = -1; if (off < 0) off = getenv("RR_NOCLIFFGREEN") != NULL; if (off) return 0; }   /* (test switch RR_NOCLIFFGREEN=1) */
    for (i = 0; i < per[set]; i++) { double pp, t, x, y, out; const char *nm;
        s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; s += 0x9e3779b9u;
        pp = k + (i + 0.1 + 0.8 * ((s >> 8) % 1000) / 1000.0) / per[set]; t = pp - k;
        out = 90 + 1500 * (((s >> 3) % 1000) / 1000.0) * (((s >> 13) % 1000) / 1000.0 * 0.5 + 0.5);   /* (thicker near the edge) */
        x = u0 + (u1 - u0) * t + sg * out;
        {   double ya = C3_RowHAt(r0, side, i0, u0 + sg * out), yb = C3_RowHAt(r1, side, i0, u1 + sg * out); y = ya + (yb - ya) * t; }
        {   int isTree = (s >> 24) % 100 >= 62, tt, ax, ay; float un; RxAssets *ra = c->skRa;
            nm = isTree ? tree[set][((s >> 26) & 63) % 3] : bush[set][(s >> 20) & 3];
            if (!isTree && k < C3_PCHCLOSE) continue;   /* (the first stretch's cliff behind the huts: no bushes on its stepped face - they stood in the rock, user note 2026-12-07 piece 97
                                                           "these small shrubs are clipping through the mountain can you just remove them for this section?") */
            {   static int lg = -1, nl; if (lg < 0) lg = getenv("RR_FALLLOG") != NULL; if (lg && nl < 30) { nl++; LOG("cliff top green at %d side %d: %s %s (top %.0f at %.0f)", k, side, nm, ra && C3_SpriteNamed(c, ra, nm, &tt, &ax, &ay, &un) ? "found" : "NOT found", y, x); } }
            if (!ra || !C3_SpriteNamed(c, ra, nm, &tt, &ax, &ay, &un)) continue;
            {   double ht = isTree ? 1000 + 700 * (((s >> 5) % 100) / 100.0) : 320 + 260 * (((s >> 5) % 100) / 100.0);   /* (their own size up there: a bush 320 .. 580 high, a tree 1000 .. 1700 - the
                                                                                                                                 roadside scale left them specks on a 4300 cliff) */
                un = (float)(ht / (ra->tex[tt].h > 0 ? ra->tex[tt].h : 64));
                C3_Billboard(c, pp, x, y - 20, tt, ax, ay, un, (s >> 30) & 1, ra); any = 1; } } }
    return any; }
/* bushes at the foot of the Pacific Coast Highway's roadside cliffs (user note 2026-12-06 piece 1946 "make the cliff face abit more upright and put more bushes"): a walled side
   rising (wall height over 300) - at most one of the level's bushes (C3_CliffTopGreen's sets, 110 .. 240 high) a piece by the dice, low on the face out from its foot - not in tunnels;
   none in the editor (test switch RR_NOCLIFFFOOT=1) */
static int C3_InnerSide(const C3Course *c, int k, int h);   /* (below) */
static void C3_CliffFoot(C3Course *c, int k, int h, const RoadSection *s0, const C3Row *r0, const C3Row *r1, const RxAssets *ra0)
{   static const char *const bush[4][4] = { { "BUSHC", "BUSHE", "BSHCMB", "BUSHF" }, { "BUSHG", "BUSHJ", "BSHCMC", "BUSHE" }, { "BUSHF", "BSHCMC", "BUSHC", "BUSHJ" }, { "BSHCMD", "BUSHE", "BUSHG", "BSHCMB" } };
    int side, lv, set; RxAssets *ra = c->skRa;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOCLIFFFOOT") != NULL; if (off) return; }
    if (g_c3GroundTrack != 5 || c->noGround || !ra || !ra0) return;
    lv = C3_LevelOf(c, k); set = lv >= 5 ? 3 : lv == 4 ? 2 : lv == 3 ? 1 : 0;
    for (side = 0; side < 2; side++) { int sk = C3_SideKind(ra0, s0, k, h, side), i; unsigned s = (unsigned)k * 2246822519u ^ (side ? 0x3c6ef372u : 0x7f4a7c15u); double sg = side ? 1 : -1;
        if (sk < SEC_WALL1 || sk > SEC_WALL_SPLIT || s0->wall[side * 3 + 2] <= 300 || side == C3_InnerSide(c, k, h)) continue;
        if (s0->kind == SEC_WALL_SPLIT) continue;   /* (none in a tunnel - user note 2026-12-07 piece 406 "shrubbery should not be in the tunnel please at all") */
        for (i = 0; i < 1; i++) { double pp, t, u0, u1, x, y, ht; int tt, ax, ay; float un; const char *nm;
            s ^= s >> 15; s *= 2654435761u; s ^= s >> 13; s += 0x9e3779b9u;
            if ((s >> 4) % 100 >= 35) continue;   /* (one a piece at most, 35 % - user note 2026-12-07 piece 587 "reduce the shrubbery on the left side overall please") */
            pp = k + 0.1 + 0.8 * ((s >> 8) % 1000) / 1000.0; t = pp - k;
            u0 = r0->u[side ? 10 : 4]; u1 = r1->u[side ? 10 : 4];   /* (the foot: the wall's first point) */
            x = u0 + (u1 - u0) * t + sg * (120 + 180 * (((s >> 18) % 1000) / 1000.0));   /* (on the face's foot, clear of the verge - further out than at first: user note 2026-12-07
                                                                                     piece 446 "move the shrubbery over a bit to the left please") */
            y = C3_RowHAt(r0, side, 0, x) + (C3_RowHAt(r1, side, 0, x) - C3_RowHAt(r0, side, 0, x)) * t;
            nm = bush[set][(s >> 26) & 3];
            if (!C3_SpriteNamed(c, ra, nm, &tt, &ax, &ay, &un)) continue;
            ht = 110 + 130 * (((s >> 5) % 100) / 100.0);
            un = (float)(ht / (ra->tex[tt].h > 0 ? ra->tex[tt].h : 64));
            C3_Billboard(c, pp, x, y - 15, tt, ax, ay, un, (s >> 30) & 1, ra); C3_Obst(c, pp, x, 35); } } }
static const char *const k_c3BinSpr[] = { "TRSHBNA", "TRSHBNB", "TRASHA", "TRASHB", NULL }, *const k_c3CairnSpr[] = { "ROCKS", "TRSHBNA", "TRASHA", NULL };
static void C3_StreetProps(C3Course *c, int k, int left, double u0, double u1, double h0, double v0, double v1, double g0, int houses)   /* (houses: the suburbs - hydrants, lamps, post boxes, bus stops) */
{   int i, n = houses || g_c3GroundTrack == 3 ? 1 : 3;   /* (a city pavement: up to three a piece - user note 2026-11-29 "put props on the concrete please more props like whats in city";
                                                           the Peninsula one - user, 2026-12-05 "too many repeated props please and way too dense with props at the start") */
    for (i = 0; i < n; i++) C3_StreetProp1(c, k, left, u0, u1, h0, v0, v1, g0, houses, i, n);
    if (g_c3GroundTrack == 3 && !houses && !c->noGround && !getenv("RR_NOPATHP")) {   /* the Peninsula city's planters (user, 2026-12-05 "these sides look abit empty feels like they need planters"): the game's
                                                                                       flower box by the kerb about every other piece, half a piece from the piece's other prop */
        unsigned r = (unsigned)k * 2246822519u ^ (left ? 0x7f4a7c15u : 0x3c6ef372u), q = (unsigned)k * 0x27d4eb2du ^ (left ? 0x165667b1u : 0x85ebca77u); double tp, pp, ui, uo, y, xs, sg = left ? -1 : 1;
        r ^= r >> 15; r *= 2654435761u; r ^= r >> 13; q ^= q >> 15; q *= 0x9e3779b1u; q ^= q >> 13;
        if (((k + left) & 1) || q % 100 >= 85) return;   /* (every other piece, the two sides staggered; now and then one missing) */
        tp = 0.15 + 0.7 * ((r >> 8) % 1000) / 1000.0; tp = tp < 0.5 ? tp + 0.42 : tp - 0.42; pp = k + tp;   /* (the other prop's place, as C3_StreetProp1 picks it: half a piece away) */
        ui = u0 + (v0 - u0) * tp; uo = u1 + (v1 - u1) * tp; y = h0 + (g0 - h0) * tp;
        if (fabs(uo - ui) < 140) return;
        {   int tt, ax, ay; float un; RxAssets *ra = c->skRa; double w = fabs(uo - ui), half = w * 0.184 < 52 ? w * 0.184 : 52;   /* (a tree pit as the City's: C3_PitAtCurb's size and place) */
            if (!ra || half < 15 || !C3_SpriteNamed(c, ra, "TREE", &tt, &ax, &ay, &un)) return;
            xs = ui + sg * (10 + C3_RIM + half);
            C3_TreePit(c, pp, xs, half, y); C3_Leaves(c, pp, xs, half, y, ui, C3_LeafColour(ra, tt));
            C3_BillboardEx(c, pp, xs, y, tt, ax, ay, un, !left, ra, 1); C3_Obst(c, pp, xs, half + C3_RIM); } } }
static void C3_StreetProp1(C3Course *c, int k, int left, double u0, double u1, double h0, double v0, double v1, double g0, int houses, int slot, int nslot)
{   unsigned r = (unsigned)k * 2246822519u ^ (left ? 0x7f4a7c15u : 0x3c6ef372u) ^ (unsigned)slot * 0x9e3779b9u; double sg = left ? -1 : 1, pp, t, ui, uo, x, y; int kd;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOPATHP") != NULL; if (off) return; }
    if (c->noGround) return;
    r ^= r >> 15; r *= 2654435761u; r ^= r >> 13;
    if (r % 100 >= (unsigned)(g_c3GroundTrack == 3 ? (houses ? 35 : 40) : houses ? 50 : 62)) return;   /* (the Peninsula: fewer - user, 2026-12-05) */
    pp = k + (slot + 0.15 + 0.7 * ((r >> 8) % 1000) / 1000.0) / nslot; t = pp - k; ui = u0 + (v0 - u0) * t; uo = u1 + (v1 - u1) * t; y = h0 + (g0 - h0) * t;
    if (fabs(uo - ui) < 140) return;
    x = ui + sg * 55; kd = (int)((r >> 20) % 8); if (houses) { static const int hk[4] = { 0, 3, 6, 7 }; kd = hk[kd & 3]; }
    if (g_c3GroundTrack == 3) {   /* the Peninsula: never the same kind on two pieces running (a piece's kind steps 3 .. 5 on from the last one's: "too many repeated props") */
        unsigned q = (unsigned)k * 0x45d9f3bu ^ (left ? 0x2545f491u : 0x6a09e667u); int base = (int)((unsigned)(k / 8) * 2654435761u >> 27) % 8;
        q ^= q >> 16; kd = (base + 3 * (k % 8) + (int)(q % 3)) % 8;   /* (k % 8 three apart, plus 0..2: two pieces running differ by 1..5, never 0 mod 8) */
        if (houses) { static const int hk[4] = { 0, 3, 6, 7 }; kd = hk[(base + k) % 4]; } }   /* (the suburbs' four: in turn - hydrant, lamp, post box, bus stop) */
    if (g_c3GroundTrack == 3) {   /* the Peninsula: the game's own pictures (its sets: HYDRNT, NWSRCK, LAMPPST, TRSHBN, BENCH, MAIL, BNCHMUN; PHONE / FLOWRBX for the meter) */
        static const char *const nm[8][2] = { { "HYDRNTA", "HYDRNTB" }, { "PHONE", "FLOWRBX" }, { "NWSRCKA", "NWSRCKB" }, { "LAMPPST", "PRKGLMP" }, { "TRSHBNA", "TRSHBNB" }, { "BENCH", "BENCH" }, { "MAIL", "MAIL" }, { "BNCHMUN", "BNCHMUN" } };
        static const double xo[8] = { 55, 60, 90, 55, 75, 100, 80, 95 }, ob[8] = { 14, 20, 24, 10, 18, 50, 20, 40 };
        const char *n1 = nm[kd][(r >> 5) & 1]; double xs = ui + sg * (fabs(uo - ui) - 40 > xo[kd] ? xo[kd] : fabs(uo - ui) - 40);
        if (C3_PropSprite(c, pp, xs, y, n1, !left)) { C3_Obst(c, pp, xs, ob[kd]); return; } }
    if (kd == 0) { C3_PBox(c, pp, x, y - 4, 13, 13, 44, 0xff2828c8u); C3_PBox(c, pp, x, y + 40, 9, 9, 14, 0xff2828c8u); C3_PBox(c, pp, x, y + 22, 4, 19, 6, 0xff2020a8u); C3_Obst(c, pp, x, 14); }   /* a fire hydrant */
    else if (kd == 1) { C3_PBox(c, pp, x, y - 10, 3, 3, 110, 0xff505458u); C3_PBox(c, pp, x, y + 100, 8, 6, 26, 0xff606468u); C3_PBox(c, pp - 6.5 / c->L, x, y + 108, 1, 4, 8, 0xffd0e0e8u); C3_Obst(c, pp, x, 8); }   /* a parking meter */
    else if (kd == 2) { x = ui + sg * (fabs(uo - ui) - 40 > 90 ? 90 : fabs(uo - ui) - 40); C3_PBox(c, pp, x, y, 22, 18, 90, (r >> 3) & 1 ? 0xff2a8ae0u : 0xff3a8a3au); C3_PBox(c, pp - 23 / c->L, x, y + 50, 1, 14, 28, 0xffd8e4ecu); C3_Obst(c, pp, x, 24); }   /* a newspaper box */
    else if (kd == 3 && (C3_PropSprite(c, pp, x, y, "LAMPPST", !left) || C3_PropSprite(c, pp, x, y, "PRKGLMP", !left))) C3_Obst(c, pp, x, 10);   /* a street lamp: the course's own picture
                                                                    on every course (user note 2026-12-06 Pacific Highway 986 "Light posts should be sprites") */
    else if (kd == 3) { C3_PBox(c, pp, x, y - 20, 5, 5, 460, 0xff383c40u); C3_PBox(c, pp, x - sg * 40, y + 430, 44, 5, 5, 0xff383c40u); C3_PBox(c, pp, x - sg * 78, y + 414, 14, 12, 16, 0xffd0f0ffu); C3_Obst(c, pp, x, 10); }   /* a street lamp, over the road */
    else if (kd == 4 && C3_PropSpriteAny(c, pp, ui + sg * 75, y, k_c3BinSpr + ((r >> 5) & 1), !left)) C3_Obst(c, pp, ui + sg * 75, 18);   /* (a litter bin: the game's picture) */
    else if (kd == 4) { x = ui + sg * 75; C3_PBox(c, pp, x, y - 6, 17, 17, 74, 0xff303438u); C3_PBox(c, pp, x, y + 68, 19, 19, 6, 0xff222426u); C3_Obst(c, pp, x, 18); }   /* a litter bin */
    else if (kd == 5) { int j; x = ui + sg * (fabs(uo - ui) - 50 > 100 ? 100 : fabs(uo - ui) - 50);   /* a bench, its back to the shops */
        for (j = -1; j <= 1; j += 2) C3_PBox(c, pp + j * 70 / c->L, x, y - 10, 5, 22, 52, 0xff303438u);
        for (j = 0; j < 3; j++) C3_PBox(c, pp, x - sg * (14 - j * 10), y + 42, 80, 4, 4, 0xff3c6890u);
        for (j = 0; j < 2; j++) C3_PBox(c, pp, x + sg * 20, y + 58 + j * 18, 80, 3, 6, 0xff3c6890u); C3_Obst(c, pp, x, 60); }
    else if (kd == 6) { x = ui + sg * 80; C3_PBox(c, pp, x, y - 4, 20, 18, 100, 0xff2020b8u); C3_PBox(c, pp, x, y + 96, 21, 19, 10, 0xff1a1a9au); C3_PBox(c, pp - 20.5 / c->L, x, y + 70, 1, 10, 4, 0xff101010u); C3_Obst(c, pp, x, 20); }   /* a post box */
    else { C3_PBox(c, pp, x, y - 20, 4, 4, 300, 0xff909498u); C3_PBox(c, pp - 6 / c->L, x, y + 230, 2, 36, 50, 0xff2a6ad0u); C3_PBox(c, pp - 7 / c->L, x, y + 248, 2, 26, 14, 0xfff0f0f0u); C3_Obst(c, pp, x, 10); } }   /* a bus stop sign */
static int C3_BeachRailSide(const RxAssets *ra, const RoadSection *s, int k, int h, int side)   /* piece k's side a SANDPATH verge beside a beach (BEACH / SURF) - C3_VergeProps' beach */
{   if (!ra || !ra->ext || k < 0 || k >= ra->next || !(C3_SideCells(ra, s, k, h, side, 9) & 1)) return 0;
    return C3_ExtSideHas(ra, k, h, side, C3_GBEACH) || C3_ExtSideHas(ra, k, h, side, C3_GSURF); }
static void C3_Billboard(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra);   /* (below) */
static void C3_SignBoard(C3Course *c, double kp, double u, double g, int kind, const RxAssets *ra, double hw, double y0, double y1);
static int C3_LampSprite(const C3Course *c, RxAssets *ra, int *t, int *ax, int *ay, float *unit);
static int C3_BeachSignKind(const C3Course *c, int k, int left); static int C3_PathSignKind(const C3Course *c, int k);   /* (below C3_RoadSigns) */
static int C3_LevelOf(const C3Course *c, int k);   /* (below) */
static int C3_CabAt(const C3Course *c, const RxAssets *ra, int k, int h, int side);   /* (below) */
static double C3_GroundAt(C3Course *c, int k, int h, double x);   /* (below) */
/* the Sierra's power lines (user notes 2026-12-17 Sierra 529 "i dont see power lines on these", 565 "both sides"): its verge props dealt a TELE pole now and then, alone -
   C3_PoleWires strings only the course's own object-row poles, so these stood unwired.  Now the poles come in lines: on each side, a stretch of C3_PLBLOCK pieces has
   one about three times in five (both sides 480 .. 639, the notes'), a pole every C3_PLEVERY pieces C3_PLIN in from the verge's outer edge, solid as before, wired to the one C3_PLEVERY back where that piece
   takes a pole too (C3_PowerLineAt: not within 30 pieces of a fork's ends, no finish, bridge, beach or paving on that side - by the cabins too); TELE out of the random props.  RR_OLDSIERRAPOLES=1 as before */
#define C3_PLBLOCK 160
#define C3_PLEVERY 8
#define C3_PLIN 70.0
static int C3_NearFinish(const C3Course *c, int k, int d);   /* (below) */
static void C3_GroundRows(C3Course *c, int k, int h, C3Row *r0, C3Row *r1);   /* (below) */
static void C3_PoleTop(const RxAssets *ra, int t, int ax, int ay, int mirror, float unit, double *top, double off[4]);   /* (below) */
static void C3_WireSpanP(C3Course *c, int h, double pa, double gx2, double gh2, double top2, const double off2[4], double pb, double gx, double gh, double top, const double off[4]);   /* (below) */
static int C3_OldSierraPoles(void) { static int o = -1; if (o < 0) o = getenv("RR_OLDSIERRAPOLES") != NULL; return o; }
/* (user notes 2026-12-18 Sierra 169 "remove the power lines from the redwood segments", 612 "on the fork B left side", 842 / 1022 "pick one side and stick with it":
   the right side only, none where REDWOOD / DUFF / FENCE is painted either side or a cabin stands on that side within C3_PLEVERY pieces.  RR_OLDPLSIDES=1 both sides as before) */
static int C3_OldPLSides(void) { static int o = -1; if (o < 0) o = getenv("RR_OLDPLSIDES") != NULL; return o; }
static int C3_PowerLineAt(C3Course *c, const RxAssets *ra, int k, int left, double *x, double *y)   /* a line's pole on piece k, that side: 1 and where it stands */
{   int sd = left ? 0 : 1, h = c->obH, o = left ? 4 : 10, n = left ? 5 : 9; unsigned b; C3Row r0, r1; const RoadSection *s; double t = 0.7, sg = left ? -1 : 1;
    if (g_c3GroundTrack != 2 || C3_OldSierraPoles() || !ra || k < 1 || k + 1 >= c->n || ((k + (left ? 2 : 6)) % C3_PLEVERY)) return 0;
    b = (unsigned)(k / C3_PLBLOCK) * 2654435761u ^ (left ? 0x9e3779b9u : 0x7f4a7c15u); b ^= b >> 15; b *= 2246822519u; b ^= b >> 13;
    if (b % 5 >= 3 || C3_NearFinish(c, k, 8)) return 0;
    if (c->piece[k].layout == 2 && (k < 30 || k + 30 >= c->n || c->piece[k - 30].layout != 2 || c->piece[k + 30].layout != 2)) return 0;   /* (on a fork: not by its ends, the roads close) */
    if (h && c->piece[k].layout != 2) return 0;
    if (!C3_OldPLSides()) {   /* (one side, the right, all along; on a fork road B's right - A's right faces B; none in the redwoods or past cabins) */
        int j, q;
        if (left || (c->piece[k].layout == 2 && !h)) return 0;
        for (j = k - C3_PLEVERY; j <= k + C3_PLEVERY; j++) { if (j < 0 || j >= c->n) continue;
            if (C3_CabAt(c, ra, j, h, sd) >= 0) return 0;
            for (q = 0; q < 2; q++) if (C3_ExtSideHas(ra, j, h, q, 0) || C3_ExtSideHas(ra, j, h, q, C3_GDUFF) || C3_ExtSideHas(ra, j, h, q, C3_GFENCE)) return 0; } }
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    (void)s; if (C3_ExtSideHas(ra, k, h, sd, C3_GBEACH) || C3_ExtSideHas(ra, k, h, sd, C3_GSURF) || C3_ExtSideHas(ra, k, h, sd, C3_GBRIDGE) || C3_ExtSideHas(ra, k, h, sd, C3_GCONCRETE)) return 0;
    C3_GroundRows(c, k, h, &r0, &r1);
    if (fabs(r0.u[o] - r0.u[n]) < 60) return 0;
    *x = r0.u[o] + (r1.u[o] - r0.u[o]) * t - sg * C3_PLIN; *y = r0.h[o] + (r1.h[o] - r0.h[o]) * t; return 1; }
static int C3_PowerLine(C3Course *c, int k, int left, const RxAssets *ra)   /* piece k's pole of a line on that side, and its wires back: 1 = there (no other prop) */
{   int tt, ax, ay; float un; double x, y, x2, y2, top, off[4], top2, off2[4]; RxAssets *rw = c->skRa;
    if (!rw || !C3_PowerLineAt(c, ra, k, left, &x, &y) || !C3_SpriteNamed(c, rw, "TELE", &tt, &ax, &ay, &un)) return 0;
    C3_Billboard(c, k + 0.7, x, y, tt, ax, ay, un, left, rw); C3_Obst(c, k + 0.7, x, 16);
    if (!getenv("RR_NOWIRES") && C3_PowerLineAt(c, ra, k - C3_PLEVERY, left, &x2, &y2)) {
        C3_PoleTop(rw, tt, ax, ay, left, un, &top, off); memcpy(off2, off, sizeof off); top2 = top;
        C3_WireSpanP(c, c->obH, k - C3_PLEVERY + 0.7, x2, y2, top2, off2, k + 0.7, x, y, top, off); }
    return 1; }
static void C3_VergeProps(C3Course *c, int k, int left, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, int path, int snowy, int beach, const RxAssets *ra)
{   unsigned s = (unsigned)k * 2246822519u ^ (unsigned)(left ? 0x51ed27u : 0x2c1b3cu); int kind; double pp, t, x, y, sg = left ? -1 : 1, ue;
    int spr = g_c3GroundTrack == 2 && C3_LevelOf(c, k) >= 5;   /* (Sierra past level 4's finish: the course's own pictures, not boxes - user, 2026-12-03 "can you replace the props past L4 on the
                                                                            side of the road in sierra nevada to sprites please"; C3_PropSprite: none found, the box as before) */
    {   static int off = -1; if (off < 0) off = getenv("RR_NOPATHP") != NULL; if (off) return; }   /* (test switch RR_NOPATHP=1) */
    if (c->noGround || fabs(u1 - u0) < 60) return;
    if (!beach && C3_PowerLine(c, k, left, ra)) return;   /* (the Sierra's power lines: their pole here) */
    if (beach) {   /* (the wall at the verge's outer edge, not the barrier at the road's) */
        const RoadSection *bs = k < c->n ? (c->obH && c->piece[k].layout == 2 ? &c->piece[k].halfB : &c->piece[k].halfA) : NULL;
        if (!(bs && bs->kindArg[0] == 5 && (bs->kindArg[3] & (1 << (left ? 0 : 1)))))   /* (where the course has its rail - the sand rail, C3_SandRail - no wall too) */
        (void)C3_SandBarrier, C3_BeachWall(c, k, left, u1, v1, h1 + 1, g1 + 1, ra && ra->ncab ? ra->cab0 + C3C_STONE : -1);
        {   /* the beach path's things (user note 2026-11-29 "on Sandpath can you place random PROPS please it looks very empty, and also palms"): a palm just behind the wall about
               one piece in three; on the path itself, about every other piece, a bench facing the road, a litter bin, a lamp post, a beach shower, a surfboard rack or a
               lifebuoy on its post - by the wall, solid */
            unsigned r = (unsigned)k * 2654435761u ^ (left ? 0x5bd1e995u : 0x1b873593u); double ppb, tb, xb, yb, ueb; int kb, lt_, lax_, lay_; float lun_;
            r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
            if (r % 3 == 0 && ra && ra->nground > C3_GPALMS && ra->groundTree[C3_GPALMS]) { int tt = ra->groundTree[C3_GPALMS] - 1; const RxTex *tx = &ra->tex[tt];
                C3_GroundTrees(c, k, u1 + sg * 60, u1 + sg * 420, h1, h1, v1 + sg * 60, v1 + sg * 420, g1, g1, tt, C3_GPALMS, tx->h > 0 ? (double)tx->w / tx->h : 0.5); }
            if ((r >> 8) % 100 >= 55) return;
            ppb = k + 0.15 + 0.7 * ((r >> 12) % 1000) / 1000.0; tb = ppb - k; ueb = u1 + (v1 - u1) * tb; xb = ueb - sg * 70; yb = h1 + (g1 - h1) * tb; kb = (int)((r >> 22) % 6);
            if (fabs(ueb - (u0 + (v0 - u0) * tb)) < 170) return;   /* (a narrow path: nothing in the riders' way) */
            if (kb == 0) { int j; for (j = -1; j <= 1; j += 2) C3_PBox(c, ppb + j * 70 / c->L, xb, yb - 10, 5, 22, 52, 0xff404448u);   /* a bench, its back to the wall */
                for (j = 0; j < 3; j++) C3_PBox(c, ppb, xb - sg * (14 - j * 10), yb + 42, 80, 4, 4, 0xff7aaed8u);
                for (j = 0; j < 2; j++) C3_PBox(c, ppb, xb + sg * 20, yb + 58 + j * 18, 80, 3, 6, 0xff7aaed8u); C3_Obst(c, ppb, xb, 60); }
            else if (kb == 1 && C3_PropSpriteAny(c, ppb, xb, yb, k_c3BinSpr + ((r >> 5) & 1), !left)) C3_Obst(c, ppb, xb, 18);   /* a litter bin: the game's picture */
            else if (kb == 1) { C3_PBox(c, ppb, xb, yb - 6, 16, 16, 70, 0xff2a8ad0u); C3_PBox(c, ppb, xb, yb + 64, 18, 18, 6, 0xff1c5a9au); C3_Obst(c, ppb, xb, 16); }   /* a litter bin (sand yellow) */
            else if (kb == 2 && ra && (C3_LampSprite(c, (RxAssets *)ra, &lt_, &lax_, &lay_, &lun_))) { C3_Billboard(c, ppb, xb, yb, lt_, lax_, lay_, lun_, left, ra); C3_Obst(c, ppb, xb, 10); }   /* a lamp post: the game's own
                                                                    (user note 2026-12-03 Pacific Highway 1082 "Light posts make these sprites plesae instead") */
            else if (kb == 5 && ra && ra->ncab >= C3_NCABCODE) {   /* a sign on its post (the sign pictures - user note 2026-12-03 Pacific Highway 1091 "these signs make them sprites please"):
                                                                    the way the road goes on (it was a curve either way by the dice - a left beside a right: user notes 2026-12-06 1183 / 1784
                                                                    "signs are contradicting", "conflicting signs too close"), none within 12 pieces of another sign */
                int sgk = C3_BeachSignKind(c, k, left); if (sgk >= 0) C3_SignBoard(c, ppb, xb, yb, sgk, ra, 75, 160, 370); }
            else if (kb == 2) { C3_PBox(c, ppb, xb, yb - 20, 4, 4, 380, 0xffe8e8e8u); C3_PBox(c, ppb, xb - sg * 30, yb + 352, 34, 6, 4, 0xffe8e8e8u); C3_PBox(c, ppb, xb - sg * 58, yb + 340, 10, 10, 14, 0xffd0f0ffu); C3_Obst(c, ppb, xb, 10); C3_Perch(c, ppb, xb, yb + 360); }   /* a lamp post */
            else if (kb == 3 && ra && C3_LampSprite(c, (RxAssets *)ra, &lt_, &lax_, &lay_, &lun_)) { C3_Billboard(c, ppb, xb, yb, lt_, lax_, lay_, lun_, left, ra); C3_Obst(c, ppb, xb, 10); }   /* (no beach
                                                                    shower of boxes - a pole with a head, taken for a lamp post: the lamp post's sprite - user note 2026-12-08 at 1703 "These light posts are
                                                                    still here, they need to be sprites") */
            else if (kb == 3) { C3_PBox(c, ppb, xb, yb - 4, 40, 40, 8, 0xffb0b8c0u); C3_PBox(c, ppb, xb, yb, 4, 4, 260, 0xffd0d4d8u); C3_Perch(c, ppb, xb, yb + 260); C3_PBox(c, ppb, xb - sg * 22, yb + 248, 26, 4, 4, 0xffd0d4d8u);
                C3_PBox(c, ppb, xb - sg * 44, yb + 236, 10, 10, 12, 0xffa0a8b0u); C3_Obst(c, ppb, xb, 12); }   /* a beach shower: a tray, a pole, a head */
            else if (kb == 4 && C3_SurfRack(c, ppb, xb, yb, sg, r)) C3_Obst(c, ppb, xb, 60);   /* (user 2026-12-27 "fix 7 use blender") */
            else if (kb == 4) { static const unsigned bd[6] = { 0xff3a3ae0u, 0xffe0a040u, 0xff40c8f0u, 0xfff0f0f0u, 0xff6ad86au, 0xffc060e8u }; int j;   /* a surfboard rack, boards upright in it */
                C3_PBox(c, ppb, xb, yb - 10, 90, 8, 8, 0xff38587au); C3_PBox(c, ppb, xb, yb + 110, 90, 8, 8, 0xff38587au);
                for (j = 0; j < 4; j++) C3_PBox(c, ppb + (j * 44 - 66) / c->L, xb - sg * 6, yb - 5, 14, 2, 200 + (r >> (j * 3)) % 40, bd[(r >> (j * 4 + 1)) % 6]); C3_Obst(c, ppb, xb, 50); }
            else { C3_PBox(c, ppb, xb, yb - 20, 5, 5, 190, 0xffe8e8e8u); C3_Perch(c, ppb, xb, yb + 170); C3_PBox(c, ppb - 6 / c->L, xb, yb + 110, 2, 34, 8, 0xff1c64f0u); C3_PBox(c, ppb - 6 / c->L, xb, yb + 162, 2, 34, 8, 0xff1c64f0u);
                C3_PBox(c, ppb - 6 / c->L, xb - sg * 26, yb + 110, 2, 8, 60, 0xff1c64f0u); C3_PBox(c, ppb - 6 / c->L, xb + sg * 26, yb + 110, 2, 8, 60, 0xff1c64f0u); C3_Obst(c, ppb, xb, 10); } }   /* a lifebuoy on its post */
        return; }
    double pu = u1, ph = h1;   /* (the reflector post's: below) */
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDPOSTS") != NULL;   /* (a narrow strip: the post 50 out from its road side at least, on the ground there - user note
                                                                     2026-12-16 Napa 4600 "can you check the posts here and move them on the side of the road": 25 in from a 31-wide strip's
                                                                     outer edge stood them on the road's edge line; RR_OLDPOSTS=1 as before) */
        if (!old && !(k & 1) && sg * (u1 - sg * 25 - u0) < 50 && fabs(u1 - u0) < 400) { pu = u0 + sg * 75; ph = C3_GroundAt(c, k, c->obH, pu - sg * 25); } }
    if (!(k & 1) && !(spr && C3_PropSprite(c, k + 0.5, pu - sg * 25, ph, "MARKERA", !left) && (C3_Obst(c, k + 0.5, pu - sg * 25, 6), 1))) {   /* the reflector post (past L4: MARKERA) */
        double xr = pu - sg * 25, yr = ph; C3_PBox(c, k + 0.5, xr, yr - 20, 3, 3, 120, 0xffeeeeeeu);
        if (path && ra && (C3_ExtSideHas(ra, k, c->obH, left ? 0 : 1, C3_GBEACH) || C3_ExtSideHas(ra, k, c->obH, left ? 0 : 1, C3_GSURF))) C3_Perch(c, k + 0.5, xr, yr + 102);   /* (by the beach: a gull on it) */ C3_PBox(c, k + 0.5, xr, yr + 72, 3.2, 3.2, 14, 0xff202020u);
        C3_PBox(c, k + 0.5 - 3.4 / c->L, xr, yr + 88, 0.4, 2.2, 10, 0xff10a0f8u); C3_Obst(c, k + 0.5, xr, 6); }   /* (every prop solid: user, 2026-11-30 "all new props when hit should cause the accident like the original game props") */
    s ^= s >> 15; s *= 2654435761u; s ^= s >> 13;
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDSIERRAPROPS") != NULL;   /* (the Sierra's verge things from its own sets, more of them - user note 2026-12-15 at 1047 "can you do
                                                      some variety on the side of the road prop wise. seems you only have buckets. Use the many props found throughout the various levels";
                                                      RR_OLDSIERRAPROPS=1 as before; snow as before) */
        if (!old && g_c3GroundTrack == 2 && !snowy) {
            static const struct { const char *nm; double ob; int w; } V[] = { { "TRASHA", 18, 5 }, { "TRASHB", 18, 3 }, { "MARKERB", 6, 8 }, { "CLBXRED", 20, 2 }, { "CLLBXBL", 20, 1 },
                { "PILEGRV", 40, 6 }, { "BRRICDB", 40, 5 }, { "CONE", 14, 5 }, { "MAIL", 14, 0 }, { "PHONEC", 20, 1 }, { "TELE", 16, 8 }, { "DEER", 10, 4 }, { "COWS", 10, 3 },
                { "CARSLIP", 10, 3 }, { "SPEED55", 10, 3 }, { "FLGSAHD", 14, 3 }, { "ROCKS", 34, 7 }, { "LAMPPST", 10, 4 } };
            /* (call / phone boxes 2 + 1 + 1 in 75, were 16 in 90 - user note 2026-12-15 at 496 "these phone boxes are appearing too often"; mailboxes only by houses - note at 233 "the
               postboxes should only appear near houses please": one by each forest building's lot on this side; RR_OLDSIERRAPROPS=1 as before) */
            int nv = (int)(sizeof V / sizeof V[0]), tw = 0, i, pick, j; unsigned r = s * 2246822519u ^ 0x165667b1u;
            static int oldBol = -1; if (oldBol < 0) oldBol = getenv("RR_OLDBOLLARD") != NULL;
            if (left && ra && ra->bollardTex && (s >> 4) % (oldBol ? 11 : 33) == 0) {   /* (now and then a row of concrete bollards on the left - user note 2026-12-15 at 1458 "can you put cemental bollars on the
                                                                          left side occassionally for decoration make it a sprite"; ground_art.h C3G_Bollard) */
                /* (a third as often, 2 or 3 of them unevenly spaced - user note 2026-12-18 Sierra 345 "reduce the amount of concrete poles ... always in patterns of 4 which is randomly odd";
                   RR_OLDBOLLARD=1 four in one in 11 as before) */
                static const double at4[4] = { 0.14, 0.32, 0.68, 0.86 }; double at[4]; int nb = 4; const RxTex *bt = &ra->tex[ra->bollardTex - 1];
                if (oldBol) memcpy(at, at4, sizeof at);
                else { unsigned q = s * 2654435761u ^ 0x5bd1e995u; double a = 0.1 + (q >> 8 & 63) / 63.0 * 0.25; nb = 2 + (int)(q >> 16 & 1);
                    for (j = 0; j < nb; j++) { if (a > 0.95) { nb = j; break; } at[j] = a; a += 0.16 + (q >> (20 + 3 * j) & 7) / 7.0 * 0.18; } }
                for (j = 0; j < nb; j++) { pp = k + at[j]; t = at[j]; ue = u1 + (v1 - u1) * t; y = h1 + (g1 - h1) * t; x = ue - sg * 45;
                    C3_Billboard(c, pp, x, y - 3, ra->bollardTex - 1, bt->w / 2, bt->h, (float)(92.0 / bt->h), 0, ra); C3_Obst(c, pp, x, 16); }
                return; }
            if (ra && k % 4 == 1 && C3_CabAt(c, ra, k, c->obH, left ? 0 : 1) >= 0) {   /* (one at each house lot's second piece - its lots are C3_CABLOT 4 pieces) */
                pp = k + 0.2 + 0.6 * ((s >> 8) % 1000) / 1000.0; t = pp - k;
                if ((k & 1) || fabs(pp - (k + 0.5)) >= 0.25) { ue = u1 + (v1 - u1) * t; y = h1 + (g1 - h1) * t; x = ue - sg * 60;
                    if (C3_PropSprite(c, pp, x, y, "MAIL", (int)((r >> 3) & 1))) { C3_Obst(c, pp, x, 14); return; } } }
            if (s % 100 >= (unsigned)(path ? 60 : 46)) return;
            for (i = 0; i < nv; i++) tw += V[i].w;
            pick = (int)((r >> 9) % (unsigned)tw); for (i = 0; i < nv - 1 && pick >= V[i].w; i++) pick -= V[i].w;
            pp = k + 0.2 + 0.6 * ((s >> 8) % 1000) / 1000.0; t = pp - k;
            if (!(k & 1) && fabs(pp - (k + 0.5)) < 0.25) return;   /* (not on the reflector post) */
            ue = u1 + (v1 - u1) * t; y = h1 + (g1 - h1) * t;
            x = ue - sg * 60;
            if (!C3_OldSierraPoles() && !strcmp(V[i].nm, "TELE")) return;   /* (poles only in lines now: C3_PowerLine) */
            if (C3_PropSprite(c, pp, x, y, V[i].nm, (int)((r >> 3) & 1))) C3_Obst(c, pp, x, V[i].ob);
            return; } }
    if (s % 100 >= (unsigned)(path ? 55 : 26)) return;
    pp = k + 0.2 + 0.6 * ((s >> 8) % 1000) / 1000.0; t = pp - k;
    ue = (u1 + (v1 - u1) * t); x = ue - sg * 60; y = (h1 + (g1 - h1) * t);   /* (u1: the verge's outer edge) */
    (void)h0; (void)g0;
    kind = (int)((s >> 20) % 100);
    if (snowy) {
        if ((spr || !getenv("RR_OLDSNOWPROPS2")) && !getenv("RR_OLDSNOWPROPS")) {   /* (past L4, more kinds - user note 2026-12-15 at 4422 "need more variety of props here on the hill its way too repeated, make some props if you
                                                     need to": the course's own pictures dealt by weight (the Caltrans arrow trailer 3 in 86, was 12 in 70), small frosted firs, snow drifts, snowmen;
                                                     RR_OLDSNOWPROPS=1 as before) */
            static const struct { const char *nm; double ob; int w; } V[] = { { "MARKERC", 6, 2 }, { "CLBXRED", 20, 2 }, { "CONE", 14, 2 }, { "CALTRAN", 10, 2 }, { "ROCKS", 34, 8 },
                { "TELE", 16, 4 }, { "DEER", 10, 4 }, { "SPEED55", 10, 2 }, { "BRRICDB", 40, 3 }, { "PILEGRV", 40, 4 }, { "LAMPPST", 10, 2 }, { "TRASHA", 18, 2 }, { "FLGSAHD", 14, 2 },
                { NULL, 50, 3 }, { "", 60, 12 }, { "~", 42, 12 }, { "^", 70, 9 }, { "@", 60, 11 }, { "*", 40, 6 } };   /* (NULL: a snowman; "": a frosted fir; "~": a drift; "^": a snow mound;
                    "@": a boulder capped with snow; "*": a few rocks through the snow - user notes 2026-12-15 at 3577 "do less snow men do more variations of different type of snow related objects.
                    even snow mounds would be better", 3774 "do less of these poles ... mountain props, like boulders snow mounds, texture rocks") */
            int nv = (int)(sizeof V / sizeof V[0]), tw = 0, i, pick; unsigned r = s * 2654435761u ^ 0x2f6b3c1du;
            if (!(k & 1) && fabs(pp - (k + 0.5)) < 0.25) return;   /* (not on the reflector post) */
            for (i = 0; i < nv; i++) tw += V[i].w;
            pick = (int)((r >> 9) % (unsigned)tw); for (i = 0; i < nv - 1 && pick >= V[i].w; i++) pick -= V[i].w;
            if (!V[i].nm) { if (ra && ra->ncab) C3_Billboard(c, pp, x, y, ra->cab0 + C3C_SNOWMAN, 64, 192, 1.15f, (int)((s >> 7) & 1), ra); C3_ObstSnow(c, pp, x, 50); return; }
            if (V[i].nm[0] == '^') { int j; for (j = 0; j < 4; j++) C3_Rock(c, pp + (j - 1.5) * 34 / c->L, x - sg * (40 + 14 * (j & 1)), y - 30, 52 + (r >> (6 + j)) % 30 - j * 4, r >> j, 0xfff6f4f2u, -1);
                C3_ObstSnow(c, pp, x - sg * 40, 70); return; }   /* (a long low mound of snow) */
            if (V[i].nm[0] == '@') { double rr = 46 + (r >> 13) % 40; C3_Rock(c, pp, x - sg * 50, y - rr * 0.25, rr, r, 0xff8a96a2u, ra ? ra->rockTex : -1);
                C3_Rock(c, pp, x - sg * 50, y + rr * 0.42, rr * 0.72, r >> 5, 0xfff4f4f2u, -1); C3_Obst(c, pp, x - sg * 50, rr * 0.85); return; }   /* (a boulder, its top under snow) */
            if (V[i].nm[0] == '*') { int j; for (j = 0; j < 3; j++) { double rr = 18 + (r >> (4 + 3 * j)) % 18; C3_Rock(c, pp + (j - 1) * 40 / c->L, x - sg * (20 + 30 * j), y - rr * 0.3, rr, r >> (2 * j), 0xff8a929cu, ra ? ra->rockTex : -1); }
                C3_Obst(c, pp, x - sg * 50, 40); return; }   /* (rocks showing through the snow) */
            if (!V[i].nm[0]) { int ft = ra && ra->nground > C3_GFOREST && ra->groundTree[C3_GFOREST] ? ra->groundTree[C3_GFOREST] - 1 : -1;   /* a young fir, frosted */
                if (ft >= 0) { const RxTex *tt = &ra->tex[ft]; double ht = 380 + (r >> 4) % 260; C3_Upright(c, pp, x - sg * 40, y, ht * (tt->h > 0 ? (double)tt->w / tt->h : 0.4), ht, ((r >> 5) % 314) / 100.0, ft, 0xf0f4f0ecu); C3_Obst(c, pp, x - sg * 40, 40); }
                return; }
            if (V[i].nm[0] == '~') { C3_Rock(c, pp, x - sg * 30, y - 22, 40 + (r >> 15) % 26, r, 0xfff4f2f0u, -1); C3_Rock(c, pp + 60 / c->L, x - sg * 10, y - 14, 22 + (r >> 11) % 12, r >> 3, 0xfff8f6f4u, -1); C3_ObstSnow(c, pp, x, 40); return; }
            if (!C3_OldSierraPoles() && !strcmp(V[i].nm, "TELE")) return;   /* (poles only in lines now: C3_PowerLine) */
            if (C3_PropSprite(c, pp, x, y, V[i].nm, !left)) C3_Obst(c, pp, x, V[i].ob);
            return; }
        if (spr) { const char *nm = NULL; double ob = 10;   /* (past L4: snow poles a marker post, the ski rack the red call box, the sled a cone, the CHAINS sign the Caltrans sign; the snowman is one) */
            if (kind < 30) { nm = "MARKERC"; ob = 6; } else if (kind >= 48 && kind < 64) return; else if (kind >= 64 && kind < 78) { nm = "CLBXRED"; ob = 20; } else if (kind >= 78 && kind < 88) { nm = "CONE"; ob = 14; } else if (kind >= 88) nm = "CALTRAN";
            if (nm && C3_PropSprite(c, pp, x, y, nm, !left)) { C3_Obst(c, pp, x, ob); return; } }
        if (kind < 30) { int j; for (j = 0; j < 3; j++) { double q = pp + (j - 1) * 0.3; C3_PBox(c, q, x, y - 20, 3, 3, 260, 0xff1c6ce8u); C3_PBox(c, q, x, y + 200, 3.3, 3.3, 40, 0xff202020u); C3_Obst(c, q, x, 6); } }   /* snow poles, orange, black tips */
        else if (kind < 48) {   /* a snowman: a sprite (user note 2026-12-03 Sierra 4968 "Snowmen are 3d. just make them sprites please" - C3C_SNOWMAN, 128 x 192, ~220 units tall) */
            if (ra && ra->ncab) C3_Billboard(c, pp, x, y, ra->cab0 + C3C_SNOWMAN, 64, 192, 1.15f, (int)((s >> 7) & 1), ra);
            C3_Obst(c, pp, x, 50); }
        else if (kind < 64) return;   /* (no snowy bench: user note 2026-11-30 "remove all those wooden tables benches") */
        else if (kind < 78) { int j; C3_PBox(c, pp, x, y - 10, 70, 6, 8, 0xff38587au); C3_PBox(c, pp, x, y + 90, 70, 6, 8, 0xff38587au);   /* a ski rack, skis in it */
            for (j = 0; j < 4; j++) C3_PBox(c, pp + (j * 40 - 60) / c->L, x - sg * 6, y - 5, 3, 1.5, 170, (j & 1) ? 0xff2a2ad8u : 0xffd89a2au); C3_Obst(c, pp, x, 40); }
        else if (kind < 88) { C3_PBox(c, pp, x, y, 55, 20, 8, 0xff2020c0u); C3_PBox(c, pp, x, y + 8, 4, 22, 12, 0xff2020c0u); C3_Obst(c, pp, x, 40); }   /* a sled */
        else { C3_PBox(c, pp, x, y - 20, 4, 4, 230, 0xff909090u); C3_PBox(c, pp - 6 / c->L, x, y + 160, 1.5, 60, 60, 0xff20c8f0u); C3_PBox(c, pp - 7 / c->L, x, y + 182, 1.5, 34, 14, 0xff202020u); C3_Obst(c, pp, x, 10); }   /* a CHAINS sign */
        return; }
    if (!(k & 1) && fabs(pp - (k + 0.5)) < 0.25) return;   /* (not on the reflector post: user note 2026-11-30 "dont overlap them with other props") */
    if (spr && !(kind < 22 || (kind >= 50 && kind < 60) || (kind >= 70 && kind < 80))) { const char *nm = NULL; double ob = 12;   /* (past L4: a litter bin TRASHA / B, a trail marker MARKERC, a cairn ROCKS) */
        if (kind < 36) { nm = (s >> 9) & 1 ? "TRASHA" : "TRASHB"; ob = 18; } else if (kind < 50) nm = "MARKERC"; else if (kind >= 80 && kind < 90) { nm = "ROCKS"; ob = 34; }
        if (nm && C3_PropSprite(c, pp, x, y, nm, !left)) { C3_Obst(c, pp, x, ob); return; } }
    if (kind >= 22 && kind < 36 && C3_PropSpriteAny(c, pp, x, y, k_c3BinSpr + ((s >> 9) & 1), !left)) { C3_Obst(c, pp, x, 18); return; }   /* (a litter bin: the game's picture) */
    if (kind >= 80 && kind < 90 && C3_PropSpriteAny(c, pp, x, y, k_c3CairnSpr, !left)) { C3_Obst(c, pp, x, 34); return; }   /* (a rock cairn: the game's rocks, else a bin) */
    if (kind < 22 || (kind >= 50 && kind < 60)) return;   /* (no benches, no picnic tables: user note 2026-11-30 "remove all those wooden tables benches please") */
    else if (kind < 36) { C3_PBox(c, pp, x, y - 6, 16, 16, 70, 0xff2e5a2eu); C3_PBox(c, pp, x, y + 64, 18, 18, 6, 0xff222222u); C3_Obst(c, pp, x, 18); }   /* a litter bin */
    else if (kind < 50) { C3_PBox(c, pp, x, y - 20, 7, 7, 120, 0xff38587au); C3_PBox(c, pp, x, y + 98, 7.5, 7.5, 12, 0xff1cb4e8u); C3_Obst(c, pp, x, 12); }   /* a trail marker post */
    else if (kind < 70) {   /* a lamp post: the game's own (the Sierra's LAMPPST2 sprite - user note 2026-11-30 "Replace all these lights with sprites please"); none found: none */
        int t, ax, ay; float un; if (ra && C3_LampSprite(c, (RxAssets *)ra, &t, &ax, &ay, &un)) { C3_Billboard(c, pp, x, y, t, ax, ay, un, left, ra); C3_Obst(c, pp, x, 10); } }
    else if (kind < 80) return;   /* (no log seat: a wooden bench too - user note 2026-11-30 "remove all those wooden tables benches please") */
    else if (kind < 90) { int j; for (j = 0; j < 4; j++) C3_Rock(c, pp, x, y + j * 26, 34 - j * 7, s >> j, 0xff8a9098u, ra ? ra->rockTex : -1); C3_Obst(c, pp, x, 34); }   /* a rock cairn */
    else if (ra && ra->ncab >= C3_NCABCODE) {   /* a road sign (the sign pictures, not a wooden direction sign: user note 2026-11-30 "replace this with a sprite sign ... Get riid of these wooden signs") */
        /* (the way the road turns, not a random one - curve left, right, hill, dip, crest, slow were dealt at random and contradicted each other: user notes 2026-12-06 1183 "signs
           are contradicting", 1784 "conflicting signs too close. find all signs that conflict across the track that are too close together"; only on the left, at most one in 40
           pieces, none within 40 of another sign - C3_PathSignKind) */
        int sgk = left && k % 40 == 20 ? C3_PathSignKind(c, k) : -1;
        if (sgk >= 0) C3_SignBoard(c, pp, x, y, sgk, ra, 75, 160, 370); }
}
/* strip i of the piece being built lies where buildings stand on its side (C3_SideBld: from their first cell out) */
static int C3_StripUnderBld(const C3Course *c, const RxAssets *ra, int k, int i)
{   int side = i >= C3_NP / 2, h = c->obH, b, cell; const RoadSection *s;
    if (k < 0 || k >= c->n || (h && c->piece[k].layout != 2)) return 0;
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    if (!(b = C3_SideBld(ra, s, k, h, side))) return 0;
    cell = side ? i - 9 : 4 - i;
    return cell >= (b == 4 ? 1 : b + 1); }
static void C3_GroundTrees(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, int tex, int g, double aspect)
{
    double w = fabs(u1 - u0), ht0, htv, sp; unsigned s = (unsigned)k * 2246822519u ^ (unsigned)(int)(u0 * 3.0) * 3266489917u; int i, n;
    static const float uv[8] = { 0, 1, 1, 1, 1, 0, 0, 0 };
    C3_TreeSize(g, &ht0, &htv, &sp);
    if (w < (sp < 300 ? sp : 300)) return;
    s = (s ^ (s >> 15)) * 2654435761u;
    n = (int)(w * c->L / (sp * sp / 2) + ((s >> 8) % 1000) / 1000.0); if (n > 40) n = 40;   /* (twice as dense - user, 2026-11-20: "double the density of the red wood") */
    for (i = 0; i < n; i++) {
        double f, pp, x, y, ht, hw, t, a0, a1, y0, y1; float a[3], b[3], cc[3], d[3]; int pl;
        s = s * 1664525u + 1013904223u; f = 0.12 + 0.76 * ((s >> 8) / 16777216.0);
        s = s * 1664525u + 1013904223u; pp = k + 0.1 + 0.8 * ((s >> 8) / 16777216.0);
        s = s * 1664525u + 1013904223u; ht = ht0 + (s >> 8) % (unsigned)htv;
        {   unsigned sv = s * 2246822519u ^ 0x27d4eb2fu, vt; int tv = tex, nv = 0, alt[2], j; const RxAssets *ra = c->skRa; static const float uvm[8] = { 1, 1, 0, 1, 0, 0, 1, 0 };
            /* the tree's variety (user note 2026-11-27: "different varieties of the tree and maybe randomise the height of the trees by 20%"): one of the ground's pictures
               (<NAME>_TREE2 / _TREE3 when there), else its own a little lighter / darker, yellower / bluer, now and then mirrored; its height 0.8 .. 1.2 of the dice's */
            sv ^= sv >> 15; sv *= 2654435761u; sv ^= sv >> 13;
            ht *= 0.8 + 0.4 * ((sv >> 8) % 1000) / 1000.0;
            if (ra && g >= 0 && g < 48) for (j = 0; j < 2; j++) if (ra->groundTreeAlt[g][j]) alt[nv++] = ra->groundTreeAlt[g][j] - 1;
            vt = (sv >> 20) % (unsigned)(nv + 1);
            if (g == C3_GPALMS && nv == 2) vt = (sv >> 20) % 10 == 0 ? 2 : (sv >> 21) & 1;   /* (palms: PALMS_TREE3 the leaning one, one in ten - user note 2026-12-08 piece 1258 "a rare variety
                                                                                                    leaning toward the beach"; drawn as one picture leaning outwards, below) */
            if (vt > 0) tv = alt[vt - 1];
            if (ra && g == C3_GFOREST && ra->firSnowTex && C3_SnowTop(k) && (vt == 0 || C3_SnowTop(k - 200))) tv = ra->firSnowTex - 1;
            else if (ra && g >= 0 && g < 4 && vt == 0 && ra->treeSnowTex[g] && C3_SnowTop(k)) tv = ra->treeSnowTex[g] - 1;   /* (snow on the firs' tops up high - their varieties too, further on) */
            {   const RxTex *tt = ra && tv >= 0 && tv < ra->ntex ? &ra->tex[tv] : NULL; double asp = tt && tt->h > 0 ? (double)tt->w / tt->h : aspect;
                int lv = (int)((sv >> 4) % 48) - 24, by = (int)((sv >> 26) % 32) - 16; unsigned tint = 0xe8000000u | (unsigned)(232 + lv / 2 - by / 2 > 255 ? 255 : 232 + lv / 2 - by / 2) << 16
                    | (unsigned)(232 + lv > 255 ? 255 : 232 + lv) << 8 | (unsigned)(232 + lv / 2 + by / 2 > 255 ? 255 : 232 + lv / 2 + by / 2);   /* (ABGR, alpha 232: C3_CUTV's) */
                const float *uq = ((sv >> 30) & 1) ? uvm : uv; int lean = g == C3_GPALMS && nv == 2 && vt == 2;
                hw = ht * asp * 0.5;
                t = pp - k; a0 = u0 + (v0 - u0) * t; a1 = u1 + (v1 - u1) * t; y0 = h0 + (g0 - h0) * t; y1 = h1 + (g1 - h1) * t;
                x = a0 + (a1 - a0) * f; y = y0 + (y1 - y0) * f - 40;
                if (g == 0) { C3_Obst(c, pp, x, hw * 0.2); if (c->ntr && (int)pp < c->obN && c->ntr[(int)pp] < 255) c->ntr[(int)pp]++; }
                else if (g != C3_GPALMS && fabs(x) < 2600 && !getenv("RR_OLDTREEOBST") && (g_c3GroundTrack == 2 || !getenv("RR_OLDTREEOBSTALL"))) C3_Obst(c, pp, x, hw * 0.14 < 70 ? hw * 0.14 : 70);   /* (the Sierra's firs and other trees: their trunks
                                                                                     solid too - user note 2026-12-15 at 2785 "trees here should act as obstacles that can hurt the bikers") */   /* (REDWOOD: its trunk is solid - user, 2026-11-24 "if i ride into obstacles defined in the redwood sprites i should get smacked off") */
                if (g == C3_GPALMS) C3_Obst(c, pp, x, 40);   /* (a palm's trunk: solid) */
                if (lean) uq = x < 0 ? uvm : uv;   /* (the leaning palm: its top away from the road - the picture leans right; one picture across the road, not two crossed - its crown stands off its foot) */
                for (pl = 0; pl < 2 - lean; pl++) {   /* across the road, then along it */
                    if (pl == 0) { C3_Point(c, pp, x - hw, y, a); C3_Point(c, pp, x + hw, y, b); C3_Point(c, pp, x + hw, y + ht, cc); C3_Point(c, pp, x - hw, y + ht, d); }
                    else { double dp = hw / c->L; C3_Point(c, pp - dp, x, y, a); C3_Point(c, pp + dp, x, y, b); C3_Point(c, pp + dp, x, y + ht, cc); C3_Point(c, pp - dp, x, y + ht, d); }
                    C3_QuadTint(c, a, b, cc, d, 0xffffffffu, tv, uq, tint); C3_QuadTint(c, b, a, d, cc, 0xffffffffu, tv, uq, tint); } } } }
}
/* the hedge of an extra ground picture (ground_art.h: REDWOOD_HEDGE - user, 2026-11-18 "for redwood for the beyond piece ... a hedge of bushes ... like a wall
   of shrubbery ... it should be tall"): on a "beyond" cell (strip i: 0 left, C3_NP - 2 right) painted with it, an upright wall C3_HEDGEH high along its inner
   edge (P2), C3_HEDGEIN out into it; the picture across C3_HEDGEH * 2 a copy, running on from piece to piece; both faces */
#define C3_HEDGEH 1300.0
#define C3_HEDGEIN 80.0
#define C3_SHRUBOUT 1500.0   /* (C3_Shrub: SHRUB's reach past P2) */
#define C3_FORESTOUT 40000.0   /* (40000: on out of the player's view - user note 2026-11-27 "the wall here should go all the way to the left until its out of view ... all the ground that have walls should do that") */   /* (FOREST past P2: far further than a hedge - user, 2026-11-21 note: "make the forest wall texture extend beyond p2"; any P3 wall's open end out this far) */
static int C3_InnerSide(const C3Course *c, int k, int h);   /* (below) */
/* a wall on a split piece's inner side (the side facing the other carriageway: C3_InnerSide) ends on the line half way between the roads - its row's last point there
   (C3_InnerClamp) - never on out (user notes 2026-11-27: "fork A right hand wall should stop in the middle between the roads, and vise versa ... either way should not
   interefere between forks"; a wall's open end 40000 out ran across the other road).  Where its foot is on that line too (the roads close), no wall */
static int C3_WallInner(const C3Course *c, int k, int left) { return C3_InnerSide(c, k, c->obH) == (left ? 0 : 1); }
static void C3_GroundHedge(C3Course *c, int k, int i, const C3Row *r0, const C3Row *r1, int tex)
{
    int in = i == 0 ? 1 : i, out = i == 0 ? 0 : i + 1, rr, inner = C3_WallInner(c, k, i == 0); float p[2][2][3], uv[8]; double rep = c->L / (2 * C3_HEDGEH);
    if (inner && fabs(r0->u[out] - r0->u[in]) < 150 && fabs(r1->u[out] - r1->u[in]) < 150) return;
    for (rr = 0; rr < 2; rr++) {
        const C3Row *R = rr ? r1 : r0; double w = fabs(R->u[out] - R->u[in]), f = w > 1 ? (C3_HEDGEIN < 0.4 * w ? C3_HEDGEIN : 0.4 * w) / w : 0,
            u = R->u[in] + (R->u[out] - R->u[in]) * f, h = R->h[in] + (R->h[out] - R->h[in]) * f - 20;
        C3_Point(c, k + rr, u, h, p[rr][0]); C3_Point(c, k + rr, u, h + C3_HEDGEH, p[rr][1]); }
    uv[0] = (float)fmod(k * rep, 64.0); uv[1] = 1; uv[2] = uv[0] + (float)rep; uv[3] = 1; uv[4] = uv[2]; uv[5] = 0; uv[6] = uv[0]; uv[7] = 0;
    C3_QuadTint(c, p[0][0], p[1][0], p[1][1], p[0][1], 0xffffffffu, tex, uv, C3_CUTV);
    {   float ub[8]; ub[0] = uv[2]; ub[1] = 1; ub[2] = uv[0]; ub[3] = 1; ub[4] = uv[0]; ub[5] = 0; ub[6] = uv[2]; ub[7] = 0;   /* (the other face) */
        C3_QuadTint(c, p[1][0], p[0][0], p[0][1], p[1][1], 0xffffffffu, tex, ub, C3_CUTV); }
    for (rr = 0; rr < 2; rr++) if (c->wcap[i != 0] >> rr & 1) {   /* an open end (no hedge on in the piece before / after): a wall out across the cell to its far edge
                                                                     (user, 2026-11-22 note: "where a ground texture has a wall and has no connecting wall ... draw a wall in that direction") */
        const C3Row *R = rr ? r1 : r0; float q[2][3]; double w = fabs(R->u[out] - R->u[in]), ro = w > C3_FORESTOUT || inner ? w : C3_FORESTOUT, wr = ro / (2 * C3_HEDGEH),   /* (a P3 cell
                                                                     of no width: C3_FORESTOUT out all the same - "further in": user, 2026-11-22 note) */
            uq = R->u[in] + (i ? ro : -ro);
        C3_Point(c, k + rr, uq, R->h[out] - 20, q[0]); C3_Point(c, k + rr, uq, R->h[out] - 20 + C3_HEDGEH, q[1]);
        uv[0] = 0; uv[1] = 1; uv[2] = (float)wr; uv[3] = 1; uv[4] = (float)wr; uv[5] = 0; uv[6] = 0; uv[7] = 0;
        C3_QuadTint(c, p[rr][0], q[0], q[1], p[rr][1], 0xffffffffu, tex, uv, C3_CUTV); C3_QuadTint(c, q[0], p[rr][0], p[rr][1], q[1], 0xffffffffu, tex, uv, C3_CUTV); }
}
/* a SHRUB cell in the game (ground_art.h): a block of shrubbery C3_HEDGEH high over the cell, the hedge picture
   (RxAssets.shrubTex) on its four sides (both faces) and a leafy green top a little below the hedge's ragged top; on P2 it runs on C3_SHRUBOUT past it, on a "beyond"
   cell C3_SHRUBOUT out from P2 (user, 2026-11-20: "it has 4 sides and it should also extend past p2") */
#define C3_FORESTH 4500.0
#define C3_REDWOODH 5500.0   /* (REDWOOD's wall of giants on P3: its front trees ~37 m, the trees on P0 .. P2 20 .. 33 m) */
#define C3_HEDGEEASE 9
static double C3_HedgeEase(const C3Course *c, int k, int side, int j)   /* the Peninsula's green hedge wall's height at piece k's start (j 0) / end (1), 0 .. 1: down to the ground at its ends over
                                                                     C3_HEDGEEASE pieces and uneven along it - it ended in a sheer cut (user 2026-12-28 "Fix all nine" 3); RR_OLDHEDGEEND=1 as before */
{   static int old = -1; const RxAssets *ra = c->skRa; int e, m, n = C3_HEDGEEASE; double f, x = k + j; if (old < 0) old = getenv("RR_OLDHEDGEEND") != NULL;
    if (old || !ra || g_c3GroundTrack != 3) return 1;
    for (e = 0; e < 2; e++) for (m = 0; m < C3_HEDGEEASE && m < n; m++) { int q = e ? k + j + m : k + j - 1 - m;
        if (q < 0 || q >= c->n) break;
        if (c->piece[q].layout == 2) break;
        if (!(C3_SideCells(ra, &c->piece[q].halfA, q, 0, side, C3_GSHRUBG) >> 4 & 1)) { n = m; break; } }
    f = (double)n / C3_HEDGEEASE; f = f * f * (3 - 2 * f);
    return (0.03 + 0.97 * f) * (0.56 + 0.06 * sin(x * 0.21 + side * 2.1) + 0.05 * sin(x * 0.83) + 0.05 * sin(x * 2.1 + side * 2)); }
static void C3_Shrub(C3Course *c, int k, int i, const C3Row *r0, const C3Row *r1, int tex, double HT, double aspect, unsigned top, double reach)   /* reach: how far past P2; top: its colour (0 none) */
{
    int left = i < C3_NP / 2, in = left ? i + 1 : i, out = left ? i : i + 1, beyond = i == 0 || i == C3_NP - 2, p2 = i == 1 || i == C3_NP - 3, rr, e, inner = C3_WallInner(c, k, left);
    float P[2][2][2][3], uv[8]; double rep = c->L / (aspect * HT), ui[2], uo[2], hi[2], ho[2], hf[2] = { 1, 1 };
    if (beyond && c->skRa && tex == c->skRa->shrubGTex - 1) { hf[0] = C3_HedgeEase(c, k, !left, 0); hf[1] = C3_HedgeEase(c, k, !left, 1); }
    if (inner && beyond && fabs(r0->u[out] - r0->u[in]) < 150 && fabs(r1->u[out] - r1->u[in]) < 150) return;   /* (the inner side, the roads close: no wall - C3_WallInner) */
    for (rr = 0; rr < 2; rr++) { const C3Row *R = rr ? r1 : r0; double w = R->u[out] - R->u[in], sg = left ? -1 : 1;   /* (out = away from the road: by the side, not the cell - a
                                                                     cell of no width, or its points crossed, sent a left FOREST 8000 over the road: user, 2026-11-22 note) */
        ui[rr] = R->u[in]; hi[rr] = R->h[in] - 20; ho[rr] = R->h[out] - 20;
        uo[rr] = beyond ? R->u[in] + sg * (fabs(w) > C3_FORESTOUT || inner ? fabs(w) : C3_FORESTOUT) : p2 ? R->u[out] + sg * reach : R->u[out];   /* (beyond P2: its whole reach, past the strip too - a
                                                                     P3 cell is often of no width: its open ends' walls (c->wcap) out that far; the inner side to the line between the roads) */
        if (p2 && inner) { double lim = R->u[left ? 0 : C3_NP - 1]; if (left ? uo[rr] < lim : uo[rr] > lim) uo[rr] = lim; }
        if (beyond && fabs(w) > 1) ho[rr] = fabs(uo[rr] - R->u[in]) <= fabs(w) ? R->h[in] + (R->h[out] - R->h[in]) * (uo[rr] - R->u[in]) / w - 20 : R->h[out] - 20;
        for (e = 0; e < 2; e++) { double u = e ? uo[rr] : ui[rr], h = e ? ho[rr] : hi[rr];
            C3_Point(c, k + rr, u, h, P[rr][e][0]); C3_Point(c, k + rr, u, h + HT * hf[rr], P[rr][e][1]); } }
    for (e = 0; e < (beyond ? 1 : 2); e++) {   /* the long sides: the road's (e 0) and the far one - on P3 the road's alone: a single wall, hollow like a
                                                  building, joined piece to piece; no far side, ends or top (a block, rows of trees across its lid: user, 2026-11-22 note) */
        uv[0] = (float)fmod(k * rep, 64.0); uv[1] = (float)hf[0]; uv[2] = uv[0] + (float)rep; uv[3] = (float)hf[1]; uv[4] = uv[2]; uv[5] = 0; uv[6] = uv[0]; uv[7] = 0;
        C3_QuadTint(c, P[0][e][0], P[1][e][0], P[1][e][1], P[0][e][1], 0xffffffffu, tex, uv, C3_CUTV);
        C3_QuadTint(c, P[1][e][0], P[0][e][0], P[0][e][1], P[1][e][1], 0xffffffffu, tex, uv, C3_CUTV); }
    for (rr = 0; rr < 2; rr++) { double wr = fabs(uo[rr] - ui[rr]) / (aspect * HT);   /* the ends, across (at piece k and k + 1) - on P3 only an open one (no wall on in the
                                                                                           piece before / after: c->wcap), out across it (user, 2026-11-22 note) */
        if (beyond && !(c->wcap[!left] >> rr & 1)) continue;
        uv[0] = 0; uv[1] = (float)hf[rr]; uv[2] = (float)wr; uv[3] = (float)hf[rr]; uv[4] = (float)wr; uv[5] = 0; uv[6] = 0; uv[7] = 0;
        if (beyond) { double lo = hi[rr] < ho[rr] ? hi[rr] : ho[rr], tp = (hi[rr] > ho[rr] ? hi[rr] : ho[rr]) + HT * hf[rr]; float q[4][3];   /* (P3's end: an upright wall from the lower ground to
                                                                     above the higher - it slanted with the ground going away: user note 2026-11-27 "This is angled ... it should just be solid wall") */
            C3_Point(c, k + rr, ui[rr], lo, q[0]); C3_Point(c, k + rr, uo[rr], lo, q[1]); C3_Point(c, k + rr, uo[rr], tp, q[2]); C3_Point(c, k + rr, ui[rr], tp, q[3]);
            C3_QuadTint(c, q[0], q[1], q[2], q[3], 0xffffffffu, tex, uv, C3_CUTV); C3_QuadTint(c, q[1], q[0], q[3], q[2], 0xffffffffu, tex, uv, C3_CUTV); continue; }
        C3_QuadTint(c, P[rr][0][0], P[rr][1][0], P[rr][1][1], P[rr][0][1], 0xffffffffu, tex, uv, C3_CUTV);
        C3_QuadTint(c, P[rr][1][0], P[rr][0][0], P[rr][0][1], P[rr][1][1], 0xffffffffu, tex, uv, C3_CUTV); }
    if (top && !beyond) {   float t[4][3]; int q; const float drop = (float)(HT * 0.12);   /* the top: leafy green, a little below the ragged top of the picture */
        memcpy(t[0], P[0][0][1], sizeof t[0]); memcpy(t[1], P[1][0][1], sizeof t[1]); memcpy(t[2], P[1][1][1], sizeof t[2]); memcpy(t[3], P[0][1][1], sizeof t[3]);
        for (q = 0; q < 4; q++) t[q][1] -= drop;
        if (left) C3_Quad(c, t[0], t[1], t[2], t[3], top); else C3_Quad(c, t[3], t[2], t[1], t[0], top); }   /* (its upper face only: its underside, seen from the road through
                                                                     the picture's open top between the domes, was a thin dark line over each far block - user, 2026-11-24 "theres a black line here") */
}
/* a bridge's railing (user, 2026-11-19: "side railings like a bridge would have using the verge maybe to form side walls"): on a verge painted BRIDGE, along its outer
   edge (row point 2): a concrete parapet C3_PARH high, steel posts every quarter piece and a rail on top C3_RAILH high; both faces */
#define C3_PARH 45.0
#define C3_RAILH 110.0
static void C3_Railing(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int side)
{
    int j = side ? 10 : 4, q; double sg = side ? 1 : -1; float a[3], b[3], cc[3], d[3];
    const unsigned con = 0xff9aa0a4u, stl = 0xff5a5e64u;   /* (ABGR: concrete grey, steel) */
#define C3_RQ(u0, u1, ha, hb, col) { C3_Point(c, k, u0, r0->h[j] + (ha), a); C3_Point(c, k + 1, u1, r1->h[j] + (ha), b); C3_Point(c, k + 1, u1, r1->h[j] + (hb), cc); C3_Point(c, k, u0, r0->h[j] + (hb), d); \
        C3_Quad(c, a, b, cc, d, col); C3_Quad(c, d, cc, b, a, col); }
    if (g_c3GroundTrack == 2 && c->skRa && c->skRa->houseHD && c->skRa->ncab && !getenv("RR_OLDSTONERAIL")) { int t = c->skRa->cab0 + C3C_STONE, f; const double W0 = 34, HP = 78;   /* (the Sierra's: a wall of field stone with a cap -
                                                                     it was a plain brown strip, user 2026-12-28 "Fix all nine" 8; RR_OLDSTONERAIL=1 as before) */
        for (f = 0; f < 6; f++) { double ua = f == 0 || f == 3 ? W0 : f == 1 || f == 2 ? 0 : W0 + 5, ub = f == 0 ? W0 : f == 1 ? 0 : f == 2 ? W0 : -5, ha = f < 2 ? -30 : HP + (f == 3 ? 0 : 12), hb = f < 2 ? HP : HP + 12; float uv[8]; unsigned col = f < 2 ? 0xffffffffu : 0xffd8dce0u;
            if (f == 2 || f == 3) continue;
            if (f == 5) { ua = W0 + 5; ub = W0 + 5; ha = HP - 2; hb = HP + 12; }
            C3_Point(c, k, r0->u[j] - sg * ua, r0->h[j] + ha, a); C3_Point(c, k + 1, r1->u[j] - sg * ua, r1->h[j] + ha, b); C3_Point(c, k + 1, r1->u[j] - sg * ub, r1->h[j] + hb, cc); C3_Point(c, k, r0->u[j] - sg * ub, r0->h[j] + hb, d);
            uv[0] = uv[6] = (float)(fmod((double)k, 150.0) * c->L / 150); uv[2] = uv[4] = uv[0] + (float)(c->L / 150); uv[1] = uv[3] = f < 2 ? (float)((HP + 30) / 150) : 0.3f; uv[5] = uv[7] = f < 2 ? 0.0f : f == 5 ? 0.22f : 0.0f;
            C3_QuadTint(c, a, b, cc, d, col, t, uv, 0xffffffffu); { float w2[8]; w2[0] = uv[6]; w2[1] = uv[7]; w2[2] = uv[4]; w2[3] = uv[5]; w2[4] = uv[2]; w2[5] = uv[3]; w2[6] = uv[0]; w2[7] = uv[1]; C3_QuadTint(c, d, cc, b, a, col, t, w2, 0xffffffffu); } }
        return; }
    C3_RQ(r0->u[j] - sg * 12, r1->u[j] - sg * 12, 0, C3_PARH, con);   /* the parapet's inner face, */
    C3_RQ(r0->u[j], r1->u[j], 0, C3_PARH, con);                       /* its outer face, */
    {   C3_Point(c, k, r0->u[j] - sg * 12, r0->h[j] + C3_PARH, a); C3_Point(c, k + 1, r1->u[j] - sg * 12, r1->h[j] + C3_PARH, b); C3_Point(c, k + 1, r1->u[j], r1->h[j] + C3_PARH, cc); C3_Point(c, k, r0->u[j], r0->h[j] + C3_PARH, d);
        C3_Quad(c, a, b, cc, d, con); C3_Quad(c, d, cc, b, a, con); }   /* its top */
    C3_RQ(r0->u[j] - sg * 6, r1->u[j] - sg * 6, C3_RAILH - 14, C3_RAILH, stl);   /* the rail */
    for (q = 0; q < 4; q++) { double t = (q + 0.5) / 4, u = r0->u[j] + (r1->u[j] - r0->u[j]) * t - sg * 6, hh = r0->h[j] + (r1->h[j] - r0->h[j]) * t, dp = 4.0 / c->L;
        C3_Point(c, k + t - dp, u, hh + C3_PARH, a); C3_Point(c, k + t + dp, u, hh + C3_PARH, b); C3_Point(c, k + t + dp, u, hh + C3_RAILH, cc); C3_Point(c, k + t - dp, u, hh + C3_RAILH, d);
        C3_Quad(c, a, b, cc, d, stl); C3_Quad(c, d, cc, b, a, stl); }   /* the posts */
#undef C3_RQ
}
/* a light that shows at night (world3d.inc W3Lamps): piece position p, lateral u, its lens at height h over the ground at g; glow: a railing light (a small halo only), else a
   lamp (a light pooling under it and a halo, as the course's lamp posts) (carriageway A only) */
static void C3_Lamp(C3Course *c, double p, double u, double g, double h, int glow)
{   int k = (int)floor(p), i; float w[3];
    if (c->obH || k < 0 || k >= c->n || !C3_ObRoom(c) || !c->lw || h <= g) return;
    for (i = 0; i < 8 && c->lw[k][i][3] != 0; i++) ;
    if (i == 8) return;
    C3_Point(c, p, u, g, w); c->lw[k][i][0] = w[0]; c->lw[k][i][1] = w[1]; c->lw[k][i][2] = w[2]; c->lw[k][i][3] = (float)(glow ? -(h - g) : h - g); }
/* a chimney's mouth that smokes (world3d.inc W3Smoke; user, 2026-12-02 "can you do smoke out of the chimney please in the industrial area"): handed to the renderer as it is
   built (g_c3SmokeCb: the course c and the world x, y, z of the mouth) */
static void (*g_c3SmokeCb)(const C3Course *c, const float *w);
static void C3_Smoke(C3Course *c, double p, double u, double y)
{   float w[3];
    if (!g_c3SmokeCb) return;
    C3_Point(c, p, u, y, w); g_c3SmokeCb(c, w); }
/* a suspension bridge (user, 2026-11-29: "in the city map can you actually put in a part where you have to go over a large bridge and has water on both sides of the bridge and at
   night its lit up on the railings ... like san francisco bridge with lightp posts and suspension beams etc"): a run of at least C3_SBMIN pieces whose verges are both BRIDGE
   (C3_Railing) over HOLE water on both sides (P0 painted HOLE: C3_HoleRow / C3_HoleWater) gets two towers at a quarter and three quarters of it (International Orange: a leg
   outside each railing, down into the water, three portal beams over the road), a main cable each side hanging from the towers' tops to anchors at the run's ends, a
   suspender every piece, a girder under each deck edge, the deck's underside, and lamp posts on the railings every C3_SBLAMP pieces a side (C3_Lamp: lit at night) */
#define C3_SBMIN 40
#define C3_SBTOP 14000.0   /* (the towers' tops above the deck) */
#define C3_SBLOW 500.0     /* (the main cable's lowest, mid span, above the deck) */
#define C3_SBLAMP 4
static int C3_SBPiece(const RxAssets *ra, const C3Course *c, int k)
{   const RoadSection *s; if (k < 0 || k >= c->n || c->piece[k].layout == 2) return 0; s = &c->piece[k].halfA;
    return (C3_SideCells(ra, s, k, 0, 0, C3_GBRIDGE) & 1) && (C3_SideCells(ra, s, k, 0, 1, C3_GBRIDGE) & 1) && (C3_SideCells(ra, s, k, 0, 0, C3_GHOLE) & 2) && (C3_SideCells(ra, s, k, 0, 1, C3_GHOLE) & 2); }
static int C3_HoleWallAt(const RxAssets *ra, const C3Course *c, int k, int hole)   /* a hole's wall at piece k: under a bridge's bay (C3_SBPiece here or beside) concrete -
                                                                                  a sea wall into the water (user, 2026-11-30: "where the bridge ends it looks like cliff face wall
                                                                                  can you replace it with a concrete wall please that goes into the water"); else C3_HoleWall */
{   if (ra && ra->nground > C3_GCONCRETE && (C3_SBPiece(ra, c, k) || C3_SBPiece(ra, c, k - 1) || C3_SBPiece(ra, c, k + 1))) return ra->ground0 + C3_GCONCRETE;
    return C3_HoleWall(ra, hole); }
static double C3_SBCable(double p, double a, double b)   /* the main cable's height above the deck at piece position p of the run a .. b (towers at a quarter, three quarters) */
{   double N = b - a, t1 = a + 0.25 * N, t2 = a + 0.75 * N, top = C3_SBTOP - 250, x;
    if (p <= t1) { x = (p - a) / (t1 - a); return 300 + (top - 300) * x * x; }   /* (the side spans: from the anchor up to the tower's saddle) */
    if (p >= t2) { x = (b - p) / (b - t2); return 300 + (top - 300) * x * x; }
    x = (p - (t1 + t2) * 0.5) / ((t2 - t1) * 0.5); return C3_SBLOW + (top - C3_SBLOW) * x * x; }
static void C3_SBBeam(C3Course *c, double p0, double u0, double h0, double p1, double u1, double h1, double r, unsigned col)   /* a square tube from (p0, u0, h0) to (p1, ...): along the road */
{   static const double ou[4] = { -1, 1, 1, -1 }, oh[4] = { -1, -1, 1, 1 }; float a[3], b[3], cc[3], d[3]; int f;
    for (f = 0; f < 4; f++) { int g = (f + 1) & 3;
        C3_Point(c, p0, u0 + ou[f] * r, h0 + oh[f] * r, a); C3_Point(c, p1, u1 + ou[f] * r, h1 + oh[f] * r, b); C3_Point(c, p1, u1 + ou[g] * r, h1 + oh[g] * r, cc); C3_Point(c, p0, u0 + ou[g] * r, h0 + oh[g] * r, d);
        C3_Quad(c, a, b, cc, d, col); C3_Quad(c, d, cc, b, a, col); } }
/* the far shore of a bridge's bay (user, 2026-11-29: "at the base of the city skin line can you draw like docks or something so it doesnt look weird when the city skyline just
   meets up with water"): C3_SBSHORE out from the deck's edge on to the sea's end, a concrete quay at the water's level + 350 - warehouses, now and then a pier, a container
   crane, a ship moored with its containers, dock lights along the edge (halos only).  Side sd of bridge piece k, its deck at h0 / h1 (the water C3_HOLEWD below the ground) */
#define C3_SBSHORE 22000.0
#define C3_SBQUAY 22000.0   /* (the quay this far on out: past the sea's end - C3_SEA 40000 from the deck) */
static void C3_SBDocks(C3Course *c, int k, int sd, double e0, double e1, double h0, double h1)
{   double sg = sd ? 1 : -1, w0 = h0 - C3_HOLEWD, w1 = h1 - C3_HOLEWD, q0 = w0 + 350, q1 = w1 + 350, u0 = e0 + sg * C3_SBSHORE, u1 = e1 + sg * C3_SBSHORE, um = (u0 + u1) * 0.5, qm = (q0 + q1) * 0.5;
    unsigned hs = ((unsigned)k * 2654435761u) ^ ((unsigned)sd * 40503u + 977u), hs2 = hs * 2246822519u + 3266489917u; float A[3], B[3], C[3], D[3];
    static const unsigned shed[6] = { 0xff5a6a7cu, 0xff8a9098u, 0xff3c4a8cu, 0xff9c8c6cu, 0xff6c5a48u, 0xffb4b8bcu };   /* (ABGR: rust, grey, brick red, steel blue, brown, white) */
    static const unsigned box[5] = { 0xff2a48b8u, 0xff3c7c2cu, 0xffa05a1eu, 0xff1e8cd8u, 0xff707070u };   /* (containers: red, green, blue, orange, grey) */
    C3_Point(c, k, u0, q0, A); C3_Point(c, k + 1, u1, q1, B); C3_Point(c, k + 1, u1 + sg * C3_SBQUAY, q1, C); C3_Point(c, k, u0 + sg * C3_SBQUAY, q0, D);
    C3_Quad(c, A, B, C, D, 0xff7c8288u); C3_Quad(c, D, C, B, A, 0xff7c8288u);   /* the quay's top, on past the sea's end */
    C3_Point(c, k, u0, w0 - 300, A); C3_Point(c, k + 1, u1, w1 - 300, B); C3_Point(c, k + 1, u1, q1, C); C3_Point(c, k, u0, q0, D);
    C3_Quad(c, A, B, C, D, 0xff4a5056u); C3_Quad(c, D, C, B, A, 0xff4a5056u);   /* its face to the water */
    if (k % 3 == 0) { double dep = 1600 + (hs % 2600), ht = 900 + ((hs >> 8) % 1700), ha = 420 + ((hs >> 16) % 520);   /* a warehouse (one piece in three; some far back, some tall) */
        C3_PBox(c, k + 1.5, um + sg * (900 + dep * 0.5 + ((hs >> 20) % 3) * 2600), qm, ha, dep * 0.5, ht, shed[(hs >> 4) % 6]);
        C3_PBox(c, k + 1.5, um + sg * (900 + dep * 0.5 + ((hs >> 20) % 3) * 2600), qm + ht, ha + 20, dep * 0.5 + 20, 60, 0xff3a3e44u); }   /* (its roof's edge) */
    if (k % 3 == 1 && (hs2 % 3) == 0) { double ht = 2600 + (hs2 >> 8) % 3400;   /* now and then an office block or a tower behind the sheds */
        C3_PBox(c, k + 0.5, um + sg * (9000 + (hs2 >> 4) % 6000), qm, 500, 700, ht, (hs2 >> 12) % 2 ? 0xffa89880u : 0xff786a5cu); }
    if (k % 7 == 3) {   /* a pier out into the bay, on piles */
        C3_PBox(c, k + 0.5, um - sg * 1500, q0 - 60, 160, 1500, 60, 0xff6a7480u);
        C3_PBox(c, k + 0.5, um - sg * 2900, w0 - 200, 30, 30, 500, 0xff303438u); C3_PBox(c, k + 0.5, um - sg * 1600, w0 - 200, 30, 30, 500, 0xff303438u); }
    if (k % 19 == 7) {   /* a container crane at the quay's edge: two legs, its boom out over the water, red and white */
        double x = um + sg * 450, top = qm + 3400;
        C3_PBox(c, k + 0.15, x, qm, 50, 50, 3400, 0xff2c3cc8u); C3_PBox(c, k + 0.85, x, qm, 50, 50, 3400, 0xff2c3cc8u);
        C3_PBox(c, k + 0.15, x + sg * 900, qm, 50, 50, 3400, 0xff2c3cc8u); C3_PBox(c, k + 0.85, x + sg * 900, qm, 50, 50, 3400, 0xff2c3cc8u);
        C3_PBox(c, k + 0.5, x + sg * 450, top, 300, 520, 160, 0xffe8e8e8u);   /* (its top frame) */
        C3_PBox(c, k + 0.5, x - sg * 1600, top + 40, 60, 2100, 120, 0xffe8e8e8u);   /* (the boom) */
        C3_Lamp(c, k + 0.5, x - sg * 3600, qm, top + 260, 1); }   /* (a red lamp at its tip: a halo) */
    if (k % 41 == 20) {   /* a ship moored along the quay: a dark hull, its containers, a white bridge at the stern */
        double x = um - sg * 650; int i;
        C3_PBox(c, k + 1.5, x, w0 - 100, 1500, 520, 700, 0xff28241eu);
        for (i = 0; i < 8; i++) C3_PBox(c, k + 0.4 + i * 0.32, x, w0 + 600, 95, 420, 260 + ((hs >> i) & 1) * 230, box[(hs >> (i * 3)) % 5]);
        C3_PBox(c, k + 3.4, x, w0 + 600, 160, 400, 700, 0xffe0e0e0u); }
    if (!(k & 1)) C3_Lamp(c, k + 0.5, um - sg * 60, qm, qm + 650, 1);   /* the dock lights along the edge */
}
/* the City's red suspension bridge from Blender's parts (user 2026-12-28 "the red bridge looks abit odd the suspension bridge doesnt go all the way down to the sides of the bridge, should we also blender the
   bridge?"): the hangers - they ended in the air, 160 outside the railing and at its height - run down to the top of a steel truss along the deck, a plate from it to the deck's edge; a round cable with
   clamps, stepped towers on concrete piers, portal beams, anchorages.  analysis\oop3d\susp.py; RR_OLDSUSP=1 as before */
#include "susp_mesh.h"
#define C3_SBOUT 205.0   /* (the cable's and the truss's line: out from the deck's edge) */
#define C3_SBPARTS(m) m, (int)(sizeof m / sizeof m[0])
static int C3_SuspNew(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDSUSP") != NULL; return !old && g_c3GroundTrack == 1; }
static void C3_SbM(C3Course *c, double p, double x, double y, double sa, double sd, double sy, double x1, double y1, const C3SbQ *Q, int n, const RxAssets *ra)   /* a part at piece position p, its a along the road * sa, d across * sd, y * sy; x1, y1: over 1000 of a it drifts so far */
{   static const unsigned char K[8][3] = { { 214, 74, 50 }, { 176, 56, 40 }, { 196, 192, 182 }, { 104, 108, 98 }, { 255, 60, 40 }, { 240, 240, 236 }, { 178, 184, 190 }, { 255, 226, 160 } };   /* (5 .. 7: the white bridge's) */ int i, j, v, e, flip = sa * sd > 0;
    int con = ra && ra->nground > C3_GCONCRETE ? ra->ground0 + C3_GCONCRETE : -1;
    for (i = 0; i < n; i++) { const C3SbQ *z = &Q[i]; float P[4][3], uv[8]; int m0 = c->nv, t = z->m == 2 || z->m == 3 ? con : -1; unsigned col[4]; double du = 0, dv = 0;
        for (j = 0; j < 4; j++) { const short *s = z->p[flip ? 3 - j : j], *s0 = z->p[flip ? 3 : 0]; double q = s[0] * 0.001; unsigned o = 0xff000000u;
            C3_Point(c, p + s[0] * sa / c->L, x + s[1] * sd + x1 * q, y + s[2] * sy + y1 * q, P[j]);
            du = fabs((double)s[0] - s0[0]) + fabs((double)s[1] - s0[1]); dv = s[2] - s0[2]; if (z->p[0][2] == z->p[2][2]) dv = fabs((double)s[1] - s0[1]), du = fabs((double)s[0] - s0[0]);
            uv[j * 2] = (float)(du / 700); uv[j * 2 + 1] = (float)(-dv / 700);
            for (e = 0; e < 3; e++) { unsigned g = (unsigned)(K[z->m][e] * z->sh[flip ? 3 - j : j] / 255); o |= g << (e * 8); } col[j] = o; }
        if (t >= 0) C3_QuadTint(c, P[0], P[1], P[2], P[3], 0xffffffffu, t, uv, 0xffffffffu); else C3_Quad(c, P[0], P[1], P[2], P[3], 0xffffffffu);
        for (v = m0; v < c->nv; v++) for (j = 0; j < 4; j++) if (c->v[v].x == P[j][0] && c->v[v].y == P[j][1] && c->v[v].z == P[j][2]) { c->v[v].rgba = col[j]; break; } } }
static void C3_SbCable(C3Course *c, double p0, double u0, double h0, double p1, double u1, double h1)   /* the main cable: round, lit from above */
{   int f, v, j; for (f = 0; f < 8; f++) { double t0 = f * 0.78539816, t1 = t0 + 0.78539816, r = 66; float P[4][3]; int m0 = c->nv; double s[2];
        C3_Point(c, p0, u0 + r * cos(t0), h0 + r * sin(t0), P[0]); C3_Point(c, p1, u1 + r * cos(t0), h1 + r * sin(t0), P[1]); C3_Point(c, p1, u1 + r * cos(t1), h1 + r * sin(t1), P[2]); C3_Point(c, p0, u0 + r * cos(t1), h0 + r * sin(t1), P[3]);
        s[0] = 0.76 + 0.24 * sin(t0); s[1] = 0.76 + 0.24 * sin(t1); C3_Quad(c, P[3], P[2], P[1], P[0], 0xffffffffu);
        for (v = m0; v < c->nv; v++) for (j = 0; j < 4; j++) if (c->v[v].x == P[j][0] && c->v[v].y == P[j][1] && c->v[v].z == P[j][2]) { double q = s[j >= 2]; c->v[v].rgba = 0xff000000u | (unsigned)(214 * q) | (unsigned)(74 * q) << 8 | (unsigned)(50 * q) << 16; break; } } }
/* the City's white cable-stayed bridge from Blender's parts (user 2026-12-28 "can you fix this bridge maybe use blender too"): its stays ended in the air beside the deck - now slim round ones from anchorages on a
   streamlined white edge up to one pylon whose legs lean in over the road to a single mast.  analysis\oop3d\stay.py (-- 884: its legs' distance from the road's middle); RR_OLDSTAY=1 as before */
#include "stay_mesh.h"
#define C3_STLEGY 2900.0
#define C3_STJOIN 8300.0
#define C3_STMAST 12000.0   /* (the topmost stay) */
static int C3_StayNew(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDSTAY") != NULL; return !old; }
static void C3_StTube(C3Course *c, const float *A, const float *B, double r, int grey)   /* a round stay from A to B (world points) */
{   double d[3], e[3], f[3], l; float P[6][2][3], sh[6]; int i, j, v; for (i = 0; i < 3; i++) d[i] = B[i] - A[i];
    l = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (l < 1) return; for (i = 0; i < 3; i++) d[i] /= l;
    e[0] = d[2]; e[1] = 0; e[2] = -d[0]; l = sqrt(e[0] * e[0] + e[2] * e[2]); if (l < 1e-6) { e[0] = 1; l = 1; } e[0] /= l; e[2] /= l;
    f[0] = d[1] * e[2] - d[2] * e[1]; f[1] = d[2] * e[0] - d[0] * e[2]; f[2] = d[0] * e[1] - d[1] * e[0]; if (f[1] < 0) for (i = 0; i < 3; i++) f[i] = -f[i];
    for (i = 0; i < 6; i++) { double t = i * 1.04719755, co = cos(t) * r, si = sin(t) * r; sh[i] = (float)(0.78 + 0.22 * sin(t)); for (j = 0; j < 3; j++) { P[i][0][j] = (float)(A[j] + e[j] * co + f[j] * si); P[i][1][j] = (float)(B[j] + e[j] * co + f[j] * si); } }
    for (i = 0; i < 6; i++) { int g = (i + 1) % 6, q; int n0 = c->nv; float *W[4] = { P[i][0], P[i][1], P[g][1], P[g][0] }; double s[4] = { sh[i], sh[i], sh[g], sh[g] }, nx[3], u1[3], u2[3], o = 0;
        for (j = 0; j < 3; j++) { u1[j] = W[1][j] - W[0][j]; u2[j] = W[3][j] - W[0][j]; } nx[0] = u1[1] * u2[2] - u1[2] * u2[1]; nx[1] = u1[2] * u2[0] - u1[0] * u2[2]; nx[2] = u1[0] * u2[1] - u1[1] * u2[0];
        for (j = 0; j < 3; j++) o += nx[j] * ((W[0][j] + W[3][j]) * 0.5 - A[j]);
        if (o > 0) C3_Quad(c, W[0], W[1], W[2], W[3], 0xffffffffu); else C3_Quad(c, W[3], W[2], W[1], W[0], 0xffffffffu);
        for (v = n0; v < c->nv; v++) for (q = 0; q < 4; q++) if (c->v[v].x == W[q][0] && c->v[v].y == W[q][1] && c->v[v].z == W[q][2]) { unsigned b = (unsigned)((grey ? 176 : 238) * s[q]); c->v[v].rgba = 0xff000000u | b | b << 8 | (b - 3) << 16; break; } } }
static void C3_StayParts(C3Course *c, int k, double t, double half, double cu[2][2], double dh[2][2], const RxAssets *ra)   /* piece k's: the deck's sides, its two stays, the pylon */
{   int sd, i, ti = (int)floor(t); double tf = t - ti, W0 = 0, W1 = 0, f = fabs(k + 0.5 - t) / half; static const C3Course *wc; static double wl, wr, wh;
    if (k == ti || wc != c) { C3Row q0, q1; C3_SectionAt((RxAssets *)ra, &c->piece[ti].halfA, ti, 0, 0, &q0); C3_SectionAt((RxAssets *)ra, &c->piece[ti + 1].halfA, ti + 1, 0, 0, &q1);
        wl = q0.u[4] + (q1.u[4] - q0.u[4]) * tf - 160; wr = q0.u[10] + (q1.u[10] - q0.u[10]) * tf + 160; wh = (q0.h[4] + (q1.h[4] - q0.h[4]) * tf + q0.h[10] + (q1.h[10] - q0.h[10]) * tf) * 0.5; wc = c; }   /* (the deck at the pylon) */
    W0 = (wl + wr) * 0.5; W1 = (wr - wl) * 0.5; if (f > 1) f = 1;
    for (sd = 0; sd < 2; sd++) { double sg = sd ? 1 : -1, x0 = cu[sd][0], x1 = cu[sd][1] - x0, um = (cu[sd][0] + cu[sd][1]) * 0.5, hp = (dh[sd][0] + dh[sd][1]) * 0.5;
        C3_SbM(c, k, x0, dh[sd][0], c->L / 1000, sg, 1, x1, dh[sd][1] - dh[sd][0], C3_SBPARTS(k_c3St_edge), ra);
        if (fabs(k + 0.5 - t) > 2.5) { double y = 6400 + (C3_STMAST - 6400) * pow(f, 0.8), d = y >= C3_STJOIN ? 150 : 150 + (W1 - 150) * (C3_STJOIN - y) / (C3_STJOIN - C3_STLEGY); float A[3], B[3], M[3];
            C3_Point(c, k + 0.5, um, hp + 30, A); C3_Point(c, t, W0 + sg * d, wh + y, B); { double l = 0; for (i = 0; i < 3; i++) l += (double)(B[i] - A[i]) * (B[i] - A[i]); l = 330 / sqrt(l); for (i = 0; i < 3; i++) M[i] = (float)(A[i] + (B[i] - A[i]) * l); { float R[3]; C3_Point(c, k + 0.5 + (t - k - 0.5) * 0.1, um + (W0 + sg * d - um) * 0.1, 0, R); M[0] = (float)(A[0] + (R[0] - A[0]) * l * 10); M[2] = (float)(A[2] + (R[2] - A[2]) * l * 10); if (l > 0.1) { M[0] = (float)(A[0] + (B[0] - A[0]) * l); M[2] = (float)(A[2] + (B[2] - A[2]) * l); } } }
            C3_StTube(c, A, M, 27, 1);
            {   float L[3], N[3]; int s; double u0 = um, u1 = W0 + sg * d, p0 = k + 0.5;   /* (the bridge bends: a straight stay cut in over the road's edge, low, through the signs there - its low part keeps to the deck's bend, easing into the straight line up to the pylon) */
                memcpy(L, A, sizeof L);
                for (s = 1; s <= 10; s++) { double q = s / 10.0, w = (1 - q * q) * (1 - q * q); float R[3];
                    C3_Point(c, p0 + (t - p0) * q, u0 + (u1 - u0) * q, 0, R);
                    N[0] = (float)((A[0] + (B[0] - A[0]) * q) * (1 - w) + R[0] * w); N[1] = (float)(A[1] + (B[1] - A[1]) * q); N[2] = (float)((A[2] + (B[2] - A[2]) * q) * (1 - w) + R[2] * w);
                    C3_StTube(c, L, N, 13, 0); memcpy(L, N, sizeof L); } } } }   /* (its sleeve at the deck, the stay) */
    if (k == ti) { C3_SbM(c, t, W0, wh, 1, W1 / 884, 1, 0, 0, C3_SBPARTS(k_c3St_pylon), ra); C3_Lamp(c, t, W0, wh, wh + 13220, 1); for (sd = 0; sd < 2; sd++) C3_Obst(c, t, sd ? wr : wl, 280); } }
/* the City's second bridge (user, 2026-12-02 "in L4 can you put another bridge please but make it a fancy nice city bridge"): a bridge run (as C3_SuspBridge's) past level 3's
   finish is cable-stayed - one white H pylon at mid span (two tapering legs outside the railings from the water, two cross beams, its top lit), a fan of stay cables each side
   from the deck's edge every piece up to the pylon, a white girder under each deck edge, ornate lamp posts (a dark green column, two arms, two globes - C3_Lamp) every
   C3_SBLAMP pieces, the railing lights, the water under the deck and the bay's far shore as the other bridge's */
#define C3_STAYFROM 3800   /* (the City: runs from here on - level 3's finish 3863) */
#define C3_STAYTOP 11500.0  /* (the pylon's top above the deck) */
static void C3_StayBridge(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const RxAssets *ra, int a, int b)
{   int sd; double N = b - a, t = a + 0.5 * N, half = N * 0.5, cu[2][2], dh[2][2];
    const unsigned wht = 0xffeef0f2u, whtD = 0xffc4c8ccu, green = 0xff2c4a24u, globe = 0xffd8f4ffu, under = 0xff50565cu, lens = 0xff8ce0ffu;   /* (ABGR) */
    int nw = C3_StayNew() && ra;
    for (sd = 0; sd < 2; sd++) { double sg = sd ? 1 : -1; int j = sd ? 10 : 4;
        cu[sd][0] = r0->u[j] + sg * 160; cu[sd][1] = r1->u[j] + sg * 160; dh[sd][0] = r0->h[j]; dh[sd][1] = r1->h[j];
        if (!nw) {   float A[3], B[3], C[3], D[3];   /* the girder along the deck's edge, under it */
            C3_Point(c, k, r0->u[j] + sg * 30, r0->h[j] - 620, A); C3_Point(c, k + 1, r1->u[j] + sg * 30, r1->h[j] - 620, B); C3_Point(c, k + 1, r1->u[j] + sg * 30, r1->h[j] - 10, C); C3_Point(c, k, r0->u[j] + sg * 30, r0->h[j] - 10, D);
            C3_Quad(c, A, B, C, D, whtD); C3_Quad(c, D, C, B, A, whtD); }
        C3_SBDocks(c, k, sd, r0->u[j], r1->u[j], r0->h[j], r1->h[j]);
        if (!nw && fabs(k + 0.5 - t) > 1.5) {   /* a stay cable: the deck's edge here up to the pylon - the farther out, the higher it meets it (a fan) */
            double f = fabs(k + 0.5 - t) / half, hp = (dh[sd][0] + dh[sd][1]) * 0.5; if (f > 1) f = 1;
            C3_SBBeam(c, k + 0.5, (cu[sd][0] + cu[sd][1]) * 0.5, hp + C3_RAILH, t, (cu[sd][0] + cu[sd][1]) * 0.5, hp + 4200 + (C3_STAYTOP - 4800) * f, 16, wht); }
        if ((k - a + sd * (C3_SBLAMP / 2)) % C3_SBLAMP == 0 && fabs(k + 0.5 - t) > 2.0) {   /* an ornate lamp post on the railing: a column, a crossbar, a globe each way */
            double u = (r0->u[j] + r1->u[j]) * 0.5 - sg * 40, h = (dh[sd][0] + dh[sd][1]) * 0.5; int lt, lax, lay; float lun;
            if (ra && C3_SpriteNamed(c, (RxAssets *)ra, "LAMPPST", &lt, &lax, &lay, &lun)) {   /* the course's own ornate lamp post picture, made tall (user note 2026-12-14:
                                                                    the bridge lamp posts as sprites) - a globe on top */
                float un = (float)(1000.0 / ra->tex[lt].h);
                C3_Billboard(c, k + 0.5, u, h, lt, lax, lay, un, 0, ra);
                C3_Obst(c, k + 0.5, u, 24); C3_Lamp(c, k + 0.5, u, h, h + 1000 * 0.9, 0); }
            else { C3_PBox(c, k + 0.5, u, h, 22, 22, 90, green); C3_PBox(c, k + 0.5, u, h + 90, 11, 11, 860, green); C3_PBox(c, k + 0.5, u, h + 950, 16, 16, 40, green);
            C3_PBox(c, k + 0.5, u, h + 900, 9, 120, 12, green);
            C3_PBox(c, k + 0.5, u - 110, h + 912, 26, 26, 52, globe); C3_PBox(c, k + 0.5, u + 110, h + 912, 26, 26, 52, globe); C3_PBox(c, k + 0.5, u, h + 990, 18, 18, 40, globe);
            C3_Obst(c, k + 0.5, u, 24); C3_Lamp(c, k + 0.5, u - 110, h, h + 930, 0); C3_Lamp(c, k + 0.5, u + 110, h, h + 930, 1); } }
        if (fabs(k + 0.5 - t) > 1.0) {   /* a railing light */
            double u = (r0->u[j] + r1->u[j]) * 0.5 - sg * 14, h = (dh[sd][0] + dh[sd][1]) * 0.5;
            C3_PBox(c, k + 0.5, u, h + C3_RAILH - 4, 10, 6, 16, lens); C3_Lamp(c, k + 0.5, u - sg * 6, h, h + C3_RAILH + 4, 1); } }
    if (r0->hm[0] && r0->hm[1]) {   /* the water under the deck */
        float A[3], B[3], C[3], D[3], uv[8] = { 0, 1, 8, 1, 8, 0, 0, 0 }; const C3Row *R1 = r1->hm[0] && r1->hm[1] ? r1 : r0;
        C3_Point(c, k, r0->u[3], r0->hl[0], A); C3_Point(c, k, r0->u[C3_NP - 4], r0->hl[1], B); C3_Point(c, k + 1, r1->u[C3_NP - 4], R1->hl[1], C); C3_Point(c, k + 1, r1->u[3], R1->hl[0], D);
        C3_QuadTint(c, A, B, C, D, 0xfd8a5a2au, ra ? ra->ground0 + C3_GWATER : -1, uv, 0xfdffffffu); }
    {   float A[3], B[3], C[3], D[3];   /* the deck's underside */
        C3_Point(c, k, r0->u[4] - 30, r0->h[4] - (nw ? 555 : 620), A); C3_Point(c, k, r0->u[10] + 30, r0->h[10] - (nw ? 555 : 620), B); C3_Point(c, k + 1, r1->u[10] + 30, r1->h[10] - (nw ? 555 : 620), C); C3_Point(c, k + 1, r1->u[4] - 30, r1->h[4] - (nw ? 555 : 620), D);
        C3_Quad(c, A, B, C, D, under); C3_Quad(c, D, C, B, A, under); }
    if (nw) C3_StayParts(c, k, t, half, cu, dh, ra);
    else if (t >= k && t < k + 1) {   /* the pylon */
        double f = t - k, uL = cu[0][0] + (cu[0][1] - cu[0][0]) * f, uR = cu[1][0] + (cu[1][1] - cu[1][0]) * f, hd = (dh[0][0] + dh[1][0]) * 0.5 + ((dh[0][1] + dh[1][1]) - (dh[0][0] + dh[1][0])) * 0.5 * f;
        int s2, q;
        for (sd = 0; sd < 2; sd++) { double u = sd ? uR : uL;
            for (s2 = 0; s2 < 6; s2++) {   /* the leg in six tapering storeys, from the water to the top */
                double z0 = -3000 + (C3_STAYTOP + 3400) * s2 / 6.0, z1 = -3000 + (C3_STAYTOP + 3400) * (s2 + 1) / 6.0, w = 300 - 28 * s2;
                C3_PBox(c, t, u, hd + z0, w, w * 0.8, z1 - z0, s2 & 1 ? wht : 0xffe4e8ecu); }
            C3_PBox(c, t, u, hd + C3_STAYTOP + 380, 90, 90, 500, wht);   /* its spire */
            C3_Lamp(c, t, u, hd, hd + C3_STAYTOP + 900, 1);              /* (a light on top) */
            C3_Obst(c, t, u, 330); }
        for (q = 0; q < 2; q++) C3_PBox(c, t, (uL + uR) * 0.5, hd + (q ? C3_STAYTOP - 700 : 6400), 230, (uR - uL) * 0.5, q ? 600 : 420, q ? wht : whtD); }   /* the cross beams over the road */
}
/* the City's long bridges have no footpath: the paving between the lanes and the railing is a shoulder of the road's asphalt inside a white edge line (user 2026-12-28 "Bridges dont have foot paths btw not these
   ones anyway in city"); RR_OLDBRIDGEWALK=1 the paving as before */
static void C3_BridgeShoulder(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const RxAssets *ra)
{   static int off = -1; int sd, m, n0, t = ra ? ra->global[17] : -1; if (off < 0) off = getenv("RR_OLDBRIDGEWALK") != NULL;
    if (off || g_c3GroundTrack != 1 || t < 0 || !C3_SBPiece(ra, c, k)) return;
    for (sd = 0; sd < 2; sd++) { int a = sd ? 9 : 5, b = sd ? 10 : 4; double sg = sd ? 1 : -1, w = 512, v0 = (k & 1023) * c->L / w, v1 = v0 + c->L / w; float A[3], B[3], C[3], D[3], uv[8];
        C3_Point(c, k, r0->u[a], r0->h[a] + 1.5, A); C3_Point(c, k, r0->u[b], r0->h[b] + 1.5, B); C3_Point(c, k + 1, r1->u[b], r1->h[b] + 1.5, C); C3_Point(c, k + 1, r1->u[a], r1->h[a] + 1.5, D);
        uv[0] = (float)(r0->u[a] / w); uv[2] = (float)(r0->u[b] / w); uv[4] = (float)(r1->u[b] / w); uv[6] = (float)(r1->u[a] / w); uv[1] = uv[3] = (float)v0; uv[5] = uv[7] = (float)v1; n0 = c->nv;
        if (sd) C3_QuadTint(c, A, B, C, D, 0xffffffffu, t, uv, 0xffffffffu);
        else { float u2[8]; u2[0] = uv[2]; u2[1] = uv[3]; u2[2] = uv[0]; u2[3] = uv[1]; u2[4] = uv[6]; u2[5] = uv[7]; u2[6] = uv[4]; u2[7] = uv[5]; C3_QuadTint(c, B, A, D, C, 0xffffffffu, t, u2, 0xffffffffu); }
        for (m = n0; m < c->nv; m++) c->v[m].rgba = (c->v[m].rgba & 0xffffffu) | 0xf8000000u;   /* (the road's surface: wet, snow as the lanes) */
        C3_Point(c, k, r0->u[a] - sg * 8, r0->h[a] + 2.6, A); C3_Point(c, k, r0->u[a] + sg * 12, r0->h[a] + 2.6, B); C3_Point(c, k + 1, r1->u[a] + sg * 12, r1->h[a] + 2.6, C); C3_Point(c, k + 1, r1->u[a] - sg * 8, r1->h[a] + 2.6, D);
        if (sd) C3_Quad(c, A, B, C, D, 0xffd0d4d6u); else C3_Quad(c, B, A, D, C, 0xffd0d4d6u); } }
static void C3_SuspBridge(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const RxAssets *ra)
{   int nw = C3_SuspNew();   int a = k, b = k + 1, sd, q, i; double N, t[2], cu[2][2], dh[2][2];
    const unsigned org = 0xff2c40c8u, orgD = 0xff1e2c8cu, pole = 0xff2a3038u, lens = 0xff8ce0ffu, under = 0xff3a4048u;   /* (ABGR: International Orange, its shade, the lamp posts, the sodium lens, the deck's underside) */
    if (!C3_SBPiece(ra, c, k)) return;
    while (a > 0 && k - a < 800 && C3_SBPiece(ra, c, a - 1)) a--;
    while (b < c->n && b - k < 800 && C3_SBPiece(ra, c, b)) b++;   /* (the run: pieces a .. b - 1) */
    if (b - a < C3_SBMIN) return;
    if (g_c3GroundTrack == 1 && a >= C3_STAYFROM) { C3_StayBridge(c, k, r0, r1, ra, a, b); return; }
    N = b - a; t[0] = a + 0.25 * N; t[1] = a + 0.75 * N;
    for (sd = 0; sd < 2; sd++) { double sg = sd ? 1 : -1; int j = sd ? 10 : 4;
        cu[sd][0] = r0->u[j] + sg * (nw ? C3_SBOUT : 160); cu[sd][1] = r1->u[j] + sg * (nw ? C3_SBOUT : 160); dh[sd][0] = r0->h[j]; dh[sd][1] = r1->h[j];   /* (the cable's line: just outside the railing; the deck's height) */
        {   float A[3], B[3], C[3], D[3];   /* the girder along the deck's edge, under it */
            C3_Point(c, k, r0->u[j] + sg * 30, r0->h[j] - 760, A); C3_Point(c, k + 1, r1->u[j] + sg * 30, r1->h[j] - 760, B); C3_Point(c, k + 1, r1->u[j] + sg * 30, r1->h[j] - 10, C); C3_Point(c, k, r0->u[j] + sg * 30, r0->h[j] - 10, D);
            C3_Quad(c, A, B, C, D, orgD); C3_Quad(c, D, C, B, A, orgD); }
        C3_SBDocks(c, k, sd, r0->u[j], r1->u[j], r0->h[j], r1->h[j]);   /* (the bay's far shore) */
        for (q = 0; q < 2; q++) { double p0 = k + q * 0.5, p1 = p0 + 0.5, u0 = cu[sd][0] + (cu[sd][1] - cu[sd][0]) * q * 0.5, u1 = cu[sd][0] + (cu[sd][1] - cu[sd][0]) * (q + 1) * 0.5,
                h0 = dh[sd][0] + (dh[sd][1] - dh[sd][0]) * q * 0.5, h1 = dh[sd][0] + (dh[sd][1] - dh[sd][0]) * (q + 1) * 0.5;
            if (nw) C3_SbCable(c, p0, u0, h0 + C3_SBCable(p0, a, b), p1, u1, h1 + C3_SBCable(p1, a, b)); else
            C3_SBBeam(c, p0, u0, h0 + C3_SBCable(p0, a, b), p1, u1, h1 + C3_SBCable(p1, a, b), 70, org); }   /* the main cable */
        if (nw) { double x0 = cu[sd][0], x1 = cu[sd][1] - x0, y1 = dh[sd][1] - dh[sd][0], sa = c->L / 1000, cb = C3_SBCable(k, a, b);
            if ((k - a) & 1) C3_SbM(c, k + 1, x0 + x1, dh[sd][1], -sa, sg, 1, -x1, -y1, C3_SBPARTS(k_c3Sb_truss), ra); else C3_SbM(c, k, x0, dh[sd][0], sa, sg, 1, x1, y1, C3_SBPARTS(k_c3Sb_truss), ra);   /* (its braces a zigzag: every other panel turned) */
            if (fabs(k - t[0]) > 0.6 && fabs(k - t[1]) > 0.6 && k > a + 1 && k < b - 1) { for (q = -1; q < 2; q += 2) C3_PBox(c, k + q * 24 / c->L, x0, dh[sd][0] + 60, 7, 7, cb - 150, orgD);   /* (a pair of ropes, clamp to truss) */
                C3_SbM(c, k, x0, dh[sd][0] + cb, 1, sg, 1, 0, 0, C3_SBPARTS(k_c3Sb_clamp), ra); }
            if (k == a) C3_SbM(c, k, x0, dh[sd][0], 1, sg, 1, 0, 0, C3_SBPARTS(k_c3Sb_anchor), ra); if (k == b - 1) C3_SbM(c, k + 1, x0 + x1, dh[sd][1], -1, sg, 1, 0, 0, C3_SBPARTS(k_c3Sb_anchor), ra); }
        if (!nw && fabs(k - t[0]) > 0.6 && fabs(k - t[1]) > 0.6 && k > a && k < b - 1) C3_PBox(c, k, cu[sd][0], dh[sd][0] + C3_RAILH, 9, 9, C3_SBCable(k, a, b) - C3_RAILH, org);   /* a suspender */
        if ((k - a + sd * (C3_SBLAMP / 2)) % C3_SBLAMP == 0 && fabs(k + 0.5 - t[0]) > 1.5 && fabs(k + 0.5 - t[1]) > 1.5) {   /* a lamp post on the railing, its arm over the road */
            double u = (r0->u[j] + r1->u[j]) * 0.5 - sg * 40, h = (dh[sd][0] + dh[sd][1]) * 0.5; int lt, lax, lay; float lun;
            if (ra && C3_SpriteNamed(c, (RxAssets *)ra, "PRKGLMP", &lt, &lax, &lay, &lun)) {   /* the course's own lamp post picture, made tall (user note 2026-12-14 at 1914 "the light
                                                                    posts should be sprites plesae even if they are large sprites"): its arm (the picture's left) over the road */
                const RxTex *tx = &ra->tex[lt]; float un = (float)(1150.0 / tx->h); double head = (tx->w * 0.21 - lax) * un;
                C3_Billboard(c, k + 0.5, u, h, lt, lax, lay, un, !sd, ra);
                C3_Obst(c, k + 0.5, u, 14); C3_Lamp(c, k + 0.5, u + (sd ? head : -head), h, h + 1150 * 0.9, 0); }
            else { C3_PBox(c, k + 0.5, u, h, 9, 9, 1150, pole); C3_PBox(c, k + 0.5, u - sg * 80, h + 1130, 7, 85, 14, pole); C3_PBox(c, k + 0.5, u - sg * 165, h + 1100, 22, 34, 30, lens);
                C3_Obst(c, k + 0.5, u, 14); C3_Lamp(c, k + 0.5, u - sg * 165, h, h + 1095, 0); } }
        if (fabs(k + 0.5 - t[0]) > 1.0 && fabs(k + 0.5 - t[1]) > 1.0) {   /* a railing light: a small lens on the rail, facing the road (user: "at night its lit up on the railings") */
            double u = (r0->u[j] + r1->u[j]) * 0.5 - sg * 14, h = (dh[sd][0] + dh[sd][1]) * 0.5;
            C3_PBox(c, k + 0.5, u, h + C3_RAILH - 4, 10, 6, 16, lens); C3_Lamp(c, k + 0.5, u - sg * 6, h, h + C3_RAILH + 4, 1); } }
    if (r0->hm[0] && r0->hm[1]) {   /* the water under the deck, from one side's hole to the other's (C3_Strip leaves the holes' rims out here: open below) */
        float A[3], B[3], C[3], D[3], uv[8] = { 0, 1, 8, 1, 8, 0, 0, 0 }; const C3Row *R1 = r1->hm[0] && r1->hm[1] ? r1 : r0;
        C3_Point(c, k, r0->u[3], r0->hl[0], A); C3_Point(c, k, r0->u[C3_NP - 4], r0->hl[1], B); C3_Point(c, k + 1, r1->u[C3_NP - 4], R1->hl[1], C); C3_Point(c, k + 1, r1->u[3], R1->hl[0], D);
        C3_QuadTint(c, A, B, C, D, 0xfd8a5a2au, ra ? ra->ground0 + C3_GWATER : -1, uv, 0xfdffffffu); }   /* (vertex alpha 253: the world renderer's water) */
    {   float A[3], B[3], C[3], D[3];   /* the deck's underside, girder to girder */
        C3_Point(c, k, r0->u[4] - 30, r0->h[4] - 760, A); C3_Point(c, k, r0->u[10] + 30, r0->h[10] - 760, B); C3_Point(c, k + 1, r1->u[10] + 30, r1->h[10] - 760, C); C3_Point(c, k + 1, r1->u[4] - 30, r1->h[4] - 760, D);
        C3_Quad(c, A, B, C, D, under); C3_Quad(c, D, C, B, A, under); }
    for (i = 0; i < 2; i++) if (t[i] >= k && t[i] < k + 1) {   /* a tower */
        double f = t[i] - k, uL = cu[0][0] + (cu[0][1] - cu[0][0]) * f, uR = cu[1][0] + (cu[1][1] - cu[1][0]) * f, hd = (dh[0][0] + dh[1][0]) * 0.5 + ((dh[0][1] + dh[1][1]) - (dh[0][0] + dh[1][0])) * 0.5 * f;
        static const double bh[3] = { 6200, 9600, 13000 };
        if (nw) { static const double bn[3] = { 3560, 7660, 11060 }; double half = (uR - uL) * 0.5;
            for (sd = 0; sd < 2; sd++) { double u = sd ? uR : uL; C3_SbM(c, t[i], u + (sd ? 25 : -25), hd, 1, sd ? 1 : -1, 1, 0, 0, C3_SBPARTS(k_c3Sb_tower), ra); C3_Obst(c, t[i], u, 320); }
            for (q = 0; q < 3; q++) C3_SbM(c, t[i], (uL + uR) * 0.5, hd + bn[q], 1.25 - q * 0.12, half / 1000, 1, 0, 0, C3_SBPARTS(k_c3Sb_strut), ra);
            C3_SbM(c, t[i], (uL + uR) * 0.5, hd + 13200, 0.9, half / 1000, 1, 0, 0, C3_SBPARTS(k_c3Sb_strut), ra); continue; }
        for (sd = 0; sd < 2; sd++) { double u = sd ? uR : uL, sg = sd ? 1 : -1;
            C3_PBox(c, t[i], u, hd - 3200, 330, 300, C3_SBTOP + 3200, org);                    /* the leg, from the water up */
            C3_PBox(c, t[i], u - sg * 300, hd + 200, 250, 30, C3_SBTOP - 600, orgD);            /* its face to the road: a recess */
            C3_PBox(c, t[i], u, hd + C3_SBTOP - 40, 380, 340, 300, orgD);                       /* the saddle on top */
            C3_Obst(c, t[i], u, 360); }
        for (q = 0; q < 3; q++) C3_PBox(c, t[i], (uL + uR) * 0.5, hd + bh[q], 260, (uR - uL) * 0.5, q == 2 ? 900 : 650, org); }   /* the portal beams over the road */
}
/* the Junction collection's posts (user, 2026-11-23): on a verge painted TRAFFIC LIGHTS or STOP SIGN, half way along the piece, C3_POSTIN out from the
   kerb: a grey pole and, facing the traffic coming along the road, a light's head (red / amber dark, green lit) or an octagonal stop sign.  Scenery only -
   the game's traffic does not stop for them */
#define C3_POSTIN 35.0
/* the Sierra's props textured (user, 2026-11-30 "can you texture all the untextured objects please", "the wooden sign should be textured"): on track 2 (g_c3PbRa set by C3_BuildRange)
   a box or a flat-coloured rock takes a material from its colour - wood (browns: the cabins' BOARD planks, a log's LOGS bark), snow (near-white: the SNOW ground picture),
   metal (greys, black, painted colours: the cabins' METAL, tinted) - its colour kept as the tint.  Elsewhere flat as before */
#define C3_CT(rgb) (0xfe000000u | (rgb))   /* (as below, with C3_CabQ) */
static int C3_PbMat(unsigned col, unsigned *tint, double *rep)   /* the texture (RxTex index) for colour col (ABGR), -1 = flat */
{   const RxAssets *ra = g_c3PbRa; int R = col & 0xff, G = (col >> 8) & 0xff, B = (col >> 16) & 0xff, mx = R > G ? (R > B ? R : B) : (G > B ? G : B), mn = R < G ? (R < B ? R : B) : (G < B ? G : B);
    double lum = 0.3 * R + 0.59 * G + 0.11 * B, k; int t = -1;
    if (!ra || g_c3GroundTrack != 2 || ((col >> 24) & 0xff) != 0xff) return -1;   /* (alpha 255 only: the snow banks' 250, the glows keep theirs) */
    if (mn > 200 && mx - mn < 30) { if (ra->nground > 28) { t = ra->ground0 + 28; *rep = 260; *tint = C3_CT(0xffffffu); } return t; }   /* (white: snow) */
    if (!ra->ncab) return -1;
    if (R > B + 20 && R >= G && G >= B - 6 && mx < 200) {   /* (brown / tan: wood - its brightness as a grey tint, the planks' own colour) */
        k = lum / 70.0; if (k > 1.25) k = 1.25; if (k < 0.45) k = 0.45; { int g = (int)(220 * k); if (g > 255) g = 255; *tint = C3_CT((unsigned)(g | g << 8 | g << 16)); }
        *rep = 140; return ra->cab0 + C3C_BOARD; }
    k = 1.7; *rep = 90;   /* (the rest: metal, painted) */
    {   int r2 = (int)(R * k), g2 = (int)(G * k), b2 = (int)(B * k); if (r2 > 255) r2 = 255; if (g2 > 255) g2 = 255; if (b2 > 255) b2 = 255; *tint = C3_CT((unsigned)(r2 | g2 << 8 | b2 << 16)); }
    return ra->cab0 + C3C_METAL; }
static int C3_PbSnow(unsigned col) { unsigned t; double r; int m = C3_PbMat(col, &t, &r); return m >= 0 && g_c3PbRa && m == g_c3PbRa->ground0 + 28 ? m : -1; }   /* (the snow picture for a white rock, -1 none) */
static void C3_PBox(C3Course *c, double kp, double u, double h0, double ha, double wa, double hh, unsigned col)   /* a box: along +-ha, across +-wa (units), h0 .. h0 + hh */
{   float p[8][3]; int i, f; double da = ha / c->L, rep = 100; static const int q[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } };
    unsigned tint = 0; int tex = C3_PbMat(col, &tint, &rep);
    if (tex >= 0 && tex == g_c3PbRa->ground0 + 28 && (ha < 12 || wa < 12 || hh < 12)) { tex = g_c3PbRa->ncab ? g_c3PbRa->cab0 + C3C_METAL : -1; tint = C3_CT(0xffffffu); rep = 90; }   /* (a thin white post: painted metal, not snow) */
    if (tex >= 0 && g_c3PbLogs && g_c3PbRa->ncab && tex == g_c3PbRa->cab0 + C3C_BOARD) { tex = g_c3PbRa->cab0 + C3C_LOGS; rep = 110; }   /* (a log: bark) */
    for (i = 0; i < 8; i++) C3_Point(c, kp + (i & 1 ? da : -da), u + (i & 2 ? wa : -wa), h0 + (i & 4 ? hh : 0), p[i]);
    for (f = 0; f < 5; f++) {
        if (tex >= 0) {   /* (the face's own size in repeats: sides along / across by height, the top along by across) */
            float w = (float)(((f & 1) || f == 4 ? 2 * wa : 2 * ha) / rep), hgt = (float)((f == 4 ? 2 * wa : hh) / rep), uv[8], ub[8]; int j;
            if (f == 4) w = (float)(2 * ha / rep);
            uv[0] = 0; uv[1] = hgt; uv[2] = w; uv[3] = hgt; uv[4] = w; uv[5] = 0; uv[6] = 0; uv[7] = 0;
            for (j = 0; j < 4; j++) { ub[j * 2] = uv[(3 - j) * 2]; ub[j * 2 + 1] = uv[(3 - j) * 2 + 1]; }
            C3_QuadTint(c, p[q[f][0]], p[q[f][1]], p[q[f][2]], p[q[f][3]], 0xffffffffu, tex, uv, tint); C3_QuadTint(c, p[q[f][3]], p[q[f][2]], p[q[f][1]], p[q[f][0]], 0xffffffffu, tex, ub, tint); }
        else { C3_Quad(c, p[q[f][0]], p[q[f][1]], p[q[f][2]], p[q[f][3]], col); C3_Quad(c, p[q[f][3]], p[q[f][2]], p[q[f][1]], p[q[f][0]], col); } } }
static void C3_PFace(C3Course *c, double kp, double u, double h, const double (*xy)[2], int n, unsigned col)   /* a flat shape facing back along the road (n = 4: one quad) */
{   float a[3], b[3], cc[3], d[3];
    (void)n; C3_Point(c, kp, u + xy[0][0], h + xy[0][1], a); C3_Point(c, kp, u + xy[1][0], h + xy[1][1], b); C3_Point(c, kp, u + xy[2][0], h + xy[2][1], cc); C3_Point(c, kp, u + xy[3][0], h + xy[3][1], d);
    C3_Quad(c, a, b, cc, d, col); C3_Quad(c, d, cc, b, a, col); }
#define C3_JCTROAD 0x8814u   /* (RrcExtra.road of a Junction piece: RRC_BAND | RRC_TEXG | 5 << 2 - the editor's JCT_ROAD) */
static int C3_JctAt(const RxAssets *ra, int k) { return ra && ra->ext && k >= 0 && k < ra->next && ra->ext[k].road[0][0] == C3_JCTROAD && ra->ext[k].road[0][1] == C3_JCTROAD; }
static int C3_JctFace(const RxAssets *ra, int k)   /* a post at piece k: +1 a junction ahead (it faces the traffic coming up to it), -1 one behind (the traffic coming down), 0 none near */
{   int d; for (d = 1; d <= 8; d++) { if (C3_JctAt(ra, k + d)) return 1; if (C3_JctAt(ra, k - d)) return -1; } return 0; }
static void C3_JunctionPost(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int side, int stop, const RxAssets *ra)
{   int j = side ? 9 : 5, fd = C3_JctFace(ra, k); double sg = side ? 1 : -1, u = (r0->u[j] + r1->u[j]) * 0.5 + sg * C3_POSTIN, h = (r0->h[j] + r1->h[j]) * 0.5, kp = k + 0.5;
    const unsigned pole = 0xff6a6e72u, dark = 0xff1e1e1eu;   /* (ABGR) */
    if (!fd) fd = 1;
    {   static int lg = -1, nl; if (lg < 0) lg = getenv("RR_JCTLOG") != NULL; if (lg && nl < 80) { nl++; LOG("junction post piece %d side %d %s", k, side, stop ? "stop" : "lights"); } }   /* (test switch RR_JCTLOG=1) */
    if (!stop) {   /* traffic lights: a 380 high pole, the head (34 x 104) on top facing the traffic it holds (fd: up the road, before the junction / down it, after) - its lamps
                      dim here; the lit one drawn each frame from the light's cycle (world3d.inc W3Signals: the game's race clock, the cars stop at red - physics.c) */
        double f = kp - fd * (13.0 + 0.5) / c->L; int i;
        if (ra && ra->nground > C3_GTLIGHTS && ra->groundTree[C3_GTLIGHTS]) {   /* the picture (user, 2026-12-04 "use that sprite and replace the other traffic lights"):
                   The City's own STOP3E, 4x (<mod>\hd\ground\TLIGHTS_TREE.png, analysis\tlight\make.py) - 2.43 units a pixel of the original so its lamps sit 34 apart as W3Signals
                   draws them; the pole's foot at texel (166, 1016), the lamps 4 px right of it, the red one 146.5 px up; its heads over the road (the right side's mirrored) */
            int t = ra->groundTree[C3_GTLIGHTS] - 1; double dx = (side ? -1 : 1) * 5.5 * 2.43;   /* (5.5, not the picture's 4: the lamp faces along the road, the picture the camera) */
            C3_Billboard(c, kp, u, h, t, 166, 1016, (float)(2.43 / 4), side, ra); C3_Obst(c, kp, u, 10);
            if (!c->obH && C3_ObRoom(c)) { float *e = c->lp[k][side]; e[0] = (float)fd; e[1] = (float)(kp - fd * 1.2 / c->L); e[2] = (float)(u + dx); e[3] = (float)(h + 146.5 * 2.43 - 86); }
            return; }
        C3_PBox(c, kp, u, h, 5, 5, 300, pole); C3_PBox(c, kp, u, h + 300, 12, 17, 104, dark); C3_Obst(c, kp, u, 10);   /* (solid: user, 2026-11-30 "all new props when hit should cause the accident") */
        for (i = 0; i < 3; i++) { double y = h + 300 + 86 - i * 34, xy[4][2] = { { -11, -11 }, { 11, -11 }, { 11, 11 }, { -11, 11 } };
            C3_PFace(c, f, u, y, xy, 4, i == 0 ? 0xff102060u : i == 1 ? 0xff10586eu : 0xff28503au); }   /* (red, amber, green: dim) */
        if (!c->obH && C3_ObRoom(c)) { float *e = c->lp[k][side]; e[0] = (float)fd; e[1] = (float)f; e[2] = (float)u; e[3] = (float)(h + 300); } }
    else {   /* a stop sign: a 230 high pole, an octagon 76 across (white rim) facing the oncoming traffic */
        double R, a, fr = kp - fd * 3.0 / c->L, fw = kp - fd * 2.5 / c->L, hc = h + 255; int w;
        C3_PBox(c, kp, u, h, 4, 4, 230, pole); C3_Obst(c, kp, u, 10);
        if (!c->obH && C3_ObRoom(c) && !c->lp[k][side][0]) { float *e = c->lp[k][side]; e[0] = (float)(2 * fd); e[1] = (float)kp; e[2] = (float)u; e[3] = (float)h; }   /* (a stop sign: +-2 - the cars stop at its line a moment: world3d.inc RR_StopAhead) */
        for (w = 0; w < 2; w++) { double kk = w ? fr : fw; unsigned col = w ? 0xff2020c8u : 0xffeaeaeau; R = w ? 34 : 38; a = R * 0.4142;
            { double m[4][2] = { { -R, -a }, { R, -a }, { R, a }, { -R, a } }, t[4][2] = { { -R, a }, { R, a }, { a, R }, { -a, R } }, b[4][2] = { { -a, -R }, { a, -R }, { R, -a }, { -R, -a } };
              C3_PFace(c, kk, u, hc, m, 4, col); C3_PFace(c, kk, u, hc, t, 4, col); C3_PFace(c, kk, u, hc, b, 4, col); } } } }
/* RAIL FENCE (user, 2026-11-24, the redwood road photo): a split-rail fence along the road side of the verge (onVerge) or of P0 - weathered posts every third of a piece,
   two rails between them sagging a little, the upper one at a slant now and then; solid (C3_Obst) */
static void C3_RailSeg(C3Course *c, double p0, double p1, double u0, double u1, double h0, double h1, double t, unsigned col)   /* a square beam from (p0, u0, h0) to (p1, u1, h1), t thick */
{   float q[8][3]; int j, f; static const int fc[4][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 } };
    for (j = 0; j < 8; j++) C3_Point(c, j & 1 ? p1 : p0, (j & 1 ? u1 : u0) + (j & 2 ? t : -t) * 0.5, (j & 1 ? h1 : h0) + (j & 4 ? t : 0), q[j]);
    for (f = 0; f < 4; f++) { C3_Quad(c, q[fc[f][0]], q[fc[f][1]], q[fc[f][2]], q[fc[f][3]], col); C3_Quad(c, q[fc[f][3]], q[fc[f][2]], q[fc[f][1]], q[fc[f][0]], col); } }
/* paving beside the road (user, 2026-11-26): the track's plain lane asphalt (TEXG 17, vertex alpha 248 - the road's surface) from just inside the lane edge out to lateral
   b0 / b1 (at k / k + 1, measured outwards from the road), then torn raggedly 50 .. 150 further (hashed on the course's quarter piece: it runs on from piece to piece) - six
   slices across, each at the ground's own height there (C3_RowH: the row's points), so the verge / P0 never show through.  ASPHALT EDGE (Curbs: kerb style 5) paves the
   verge; a guard rail (the game's own: kindArg[0] 5) paves to just past the rail, where it stands - curb, footpath or P0 (the editor's three GUARD RAIL blocks) */
static double C3_RowH(const C3Row *r, int sd, double u)   /* the ground's height at lateral u on that side (its row points: edge .. far) */
{   int a, b; for (a = sd ? 8 : 6; sd ? a < C3_NP - 1 : a > 0; a += sd ? 1 : -1) { double ua, ub; b = a + (sd ? 1 : -1); ua = r->u[a]; ub = r->u[b];
        if ((u - ua) * (sd ? 1 : -1) <= (ub - ua) * (sd ? 1 : -1)) { double f = fabs(ub - ua) > 1e-6 ? (u - ua) / (ub - ua) : 0; if (f < 0) f = 0; return r->h[a] + (r->h[b] - r->h[a]) * f; } }
    return r->h[sd ? C3_NP - 1 : 0]; }
static void C3_PaveTo(C3Course *c, int k, int h, const RoadSection *s0, const RoadSection *s1, const C3Row *r0, const C3Row *r1, int sd, double b0, double b1, const RxAssets *ra, int gravel)
{   double sg = sd ? 1 : -1, ea = sd ? s0->laneEdgeR : s0->laneEdgeL, eb = sd ? s1->laneEdgeR : s1->laneEdgeL; int j, q, z, t = gravel == 2 ? (ra->nground > 9 ? ra->ground0 + 9 : -1) : gravel ? (ra->nground > 25 ? ra->ground0 + 25 : -1) : ra->global[17];   /* (2: a beach's - SANDPATH sand under its sand rail,
                                                                     user 2026-11-29 "the safety rails have asphalt underneath they need sand please") */   /* (gravel: under a guard rail - user note 2026-11-27) */
    enum { NS = 6 };
    if (t < 0) return;
    for (j = 0; j < 4; j++) { double u[2][NS + 1], hh[2][NS + 1];
        for (q = 0; q < 2; q++) { double f = (j + q) / 4.0, in = ea + (eb - ea) * f - sg * 22, out, w; const C3Row *rr = q ? r1 : r0; C3Row mix; int m;
            unsigned hs = (unsigned)(k * 4 + j + q) * 2246822519u ^ (unsigned)(sd * 6151 + h * 99991 + 17); hs ^= hs >> 15; hs *= 2654435761u; hs ^= hs >> 13;
            w = getenv("RR_OLDPAVEEDGE") ? 50 + hs % 100 : 40 + hs % 13; out = (b0 + (b1 - b0) * f) + sg * w;
            for (m = 0; m < C3_NP; m++) { mix.u[m] = r0->u[m] + (r1->u[m] - r0->u[m]) * f; mix.h[m] = r0->h[m] + (r1->h[m] - r0->h[m]) * f; } (void)rr;
            for (z = 0; z <= NS; z++) { double uu = in + (out - in) * z / NS; u[q][z] = uu; hh[q][z] = z == 0 ? 1.4 : C3_RowH(&mix, sd, uu) + 1.6; } }
        for (z = 0; z < NS; z++) { float P[4][3], uv[8]; int n0 = c->nv, m; double f0 = j / 4.0, f1 = (j + 1) / 4.0;
            C3_Point(c, k + f0, u[0][z], hh[0][z], P[0]); C3_Point(c, k + f0, u[0][z + 1], hh[0][z + 1], P[1]); C3_Point(c, k + f1, u[1][z + 1], hh[1][z + 1], P[2]); C3_Point(c, k + f1, u[1][z], hh[1][z], P[3]);
            {   double ts = gravel ? 256 : 512;   /* (a tile: GRAVEL a texel a unit) */
                uv[0] = (float)(u[0][z] / ts); uv[1] = (float)((k + f0) * c->L / ts); uv[2] = (float)(u[0][z + 1] / ts); uv[3] = uv[1];
                uv[4] = (float)(u[1][z + 1] / ts); uv[5] = (float)((k + f1) * c->L / ts); uv[6] = (float)(u[1][z] / ts); uv[7] = uv[5]; }
            C3_QuadTint(c, P[0], P[1], P[2], P[3], 0xffffffffu, t, uv, 0xffffffffu);
            for (m = n0; m < c->nv; m++) c->v[m].rgba = (c->v[m].rgba & 0xffffffu) | (gravel ? 0xef000000u : 0xf8000000u); } }   /* (gravel: alpha 239 - bumped as the dirt, render3d.h) */   /* (asphalt: the road's surface, alpha 248; gravel: ground, 236) */
}
/* a side's paving: to the verge's outer edge (ASPHALT EDGE); 0 = none.  A guard rail no longer paves: it stands on the ground painted there (user note 2026-12-06
   Pacific Highway 2145 "make the safety rail not automatically have asphalt please, it should be placeable on top of whatever terrain you had there ... decouple the
   safety rail texture" - it was gravel to 40 past the rail; test switch RR_RAILPAVE=1 = the old) */
static int C3_PaveOut(const RxAssets *ra, const RoadSection *s, int k, int h, int sd, double ofs, double *b)
{   static int rp = -1; int asph = ra && ra->ext && k >= 0 && k < ra->next && ((ra->ext[k].gutter[h & 1][sd] >> 2) & 7) == 5, rail;
    if (rp < 0) rp = getenv("RR_RAILPAVE") != NULL;
    rail = rp && s->kindArg[0] == 5 && (s->kindArg[3] >> sd & 1) && (!C3_BeachRailSide(ra, s, k, h, sd));   /* (no rail by a beach: C3_SideStructs) */
    double sg = sd ? 1 : -1, outer = (sd ? s->outerR : s->outerL) + ofs, r;
    if (!asph && !rail) return 0;
    *b = outer;
    if (rail) { r = outer + sg * (signed char)s->kindArg[2] + sg * 40; if (!asph || (r - *b) * sg > 0) *b = r; }
    return 1; }
static void C3_AsphaltEdge(C3Course *c, int k, int h, const RoadSection *s0, const RoadSection *s1, const C3Row *r0, const C3Row *r1, int sd, const RxAssets *ra)
{   double b0, b1;
    if (!C3_PaveOut(ra, s0, k, h, sd, 0, &b0)) return;
    if (!C3_PaveOut(ra, s1, k + 1, h, sd, 0, &b1)) b1 = b0 + ((sd ? s1->outerR - s0->outerR : s1->outerL - s0->outerL));
    C3_PaveTo(c, k, h, s0, s1, r0, r1, sd, b0, b1, ra, (C3_ExtSideHas(ra, k, h, sd, C3_GBEACH) || C3_ExtSideHas(ra, k, h, sd, C3_GSURF)) ? 2
        : getenv("RR_RAILPAVE") && s0->kindArg[0] == 5 && (s0->kindArg[3] >> sd & 1) && (!C3_BeachRailSide(ra, s0, k, h, sd))); }   /* (under a guard rail: gravel - RR_RAILPAVE only) */
static void C3_Fence(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int side, int onVerge)
{   int j = onVerge ? (side ? 9 : 5) : (side ? 10 : 4), q; double sg = side ? 1 : -1, in = onVerge ? 60 : 40;
    const unsigned post = 0xff30486au, rail = 0xff3c5a80u;   /* (ABGR: stained cedar - the posts darker) */
    for (q = 0; q < 3; q++) { double t0 = q / 3.0, t1 = (q + 1) / 3.0, ua = r0->u[j] + (r1->u[j] - r0->u[j]) * t0 + sg * in, ub = r0->u[j] + (r1->u[j] - r0->u[j]) * t1 + sg * in,
            ha = r0->h[j] + (r1->h[j] - r0->h[j]) * t0, hb = r0->h[j] + (r1->h[j] - r0->h[j]) * t1, dp = 5.0 / c->L; unsigned hs = (unsigned)(k * 3 + q) * 2654435761u; float a[3], b[3], cc[3], d[3];
        int f; static const int fc[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } }; float pq[8][3]; int i2;
        for (i2 = 0; i2 < 8; i2++) C3_Point(c, k + t0 + (i2 & 1 ? dp : -dp), ua + (i2 & 2 ? 5 : -5), ha - 10 + (i2 & 4 ? 128 : 0), pq[i2]);   /* the post */
        for (f = 0; f < 5; f++) { C3_Quad(c, pq[fc[f][0]], pq[fc[f][1]], pq[fc[f][2]], pq[fc[f][3]], post); C3_Quad(c, pq[fc[f][3]], pq[fc[f][2]], pq[fc[f][1]], pq[fc[f][0]], post); }
        (void)a; (void)b; (void)cc; (void)d;
        (void)hs;   /* the rails: straight and level, one at the posts' middle, one under their tops (user, 2026-11-27 "the fences ... look abit shabby can you make them abit more
                       uniform and nice to look at" - no sag, no slanted rail) */
        C3_RailSeg(c, k + t0, k + t1, ua, ub, ha + 46, hb + 46, 9, rail); C3_RailSeg(c, k + t0, k + t1, ua, ub, ha + 94, hb + 94, 9, rail);
        {   float cq[8][3]; int i3, f3; for (i3 = 0; i3 < 8; i3++) C3_Point(c, k + t0 + (i3 & 1 ? dp * 1.3 : -dp * 1.3), ua + (i3 & 2 ? 6.5 : -6.5), ha + 118 + (i3 & 4 ? 5 : 0), cq[i3]);   /* (a cap on the post) */
            for (f3 = 0; f3 < 5; f3++) { C3_Quad(c, cq[fc[f3][0]], cq[fc[f3][1]], cq[fc[f3][2]], cq[fc[f3][3]], post); C3_Quad(c, cq[fc[f3][3]], cq[fc[f3][2]], cq[fc[f3][1]], cq[fc[f3][0]], post); } }
        C3_Obst(c, k + t0, ua, 14); C3_Obst(c, k + (t0 + t1) * 0.5, (ua + ub) * 0.5, 12); }
}
/* a lake's railing (user, 2026-11-26: "any lake really should have a railing"): wherever WATER painted on a side's cells (C3_GWATER, P0 .. beyond) starts beside land, a
   wooden post-and-rail fence along the land's edge, 30 in from the water; posts every third of a piece, solid.  The game only */
static void C3_LakeRail(C3Course *c, int k, int h, const RoadSection *s0, const C3Row *r0, const C3Row *r1, int side, const RxAssets *ra)
{   int m = C3_Marsh(k) && !getenv("RR_OLDMARSHRAIL") ? 0 : C3_SideCells(ra, s0, k, h, side, C3_GWATER), cell, j, q;   /* (none in the marsh: its safety rail only - user 2026-12-15 "dont have both fence and safety rail") */ double sg = side ? 1 : -1; const unsigned post = 0xff2e4a66u, rail = 0xff3a5a7au;
    for (cell = 1; cell <= 4 && !((m >> cell & 1) && !(m >> (cell - 1) & 1)); cell++) ;
    if (cell >= 4) return;   /* (none, or the sea past P2: the ground runs down into it, no fence - user note 2026-12-07 Pacific Highway "no need to put a fence between the water and the terrain") */
    if ((C3_SideCells(ra, s0, k, h, side, C3_GSURF) | C3_SideCells(ra, s0, k, h, side, C3_GBEACH)) >> (cell - 1) & 1) return;   /* (a beach's shore: no fence - user note 2026-11-29
                                                                     "this tile should not have a fence on the beach shore") */
    j = side ? 9 + cell : 5 - cell;
    for (q = 0; q < 3; q++) { double t0 = q / 3.0, t1 = (q + 1) / 3.0, ua = r0->u[j] + (r1->u[j] - r0->u[j]) * t0 - sg * 30, ub = r0->u[j] + (r1->u[j] - r0->u[j]) * t1 - sg * 30;
        double ha = r0->h[j] + (r1->h[j] - r0->h[j]) * t0, hb = r0->h[j] + (r1->h[j] - r0->h[j]) * t1, dp = 5.0 / c->L; float pq[8][3]; int i2, f;
        static const int fc[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } };
        for (i2 = 0; i2 < 8; i2++) C3_Point(c, k + t0 + (i2 & 1 ? dp : -dp), ua + (i2 & 2 ? 6 : -6), ha - 10 + (i2 & 4 ? 118 : 0), pq[i2]);
        for (f = 0; f < 5; f++) { C3_Quad(c, pq[fc[f][0]], pq[fc[f][1]], pq[fc[f][2]], pq[fc[f][3]], post); C3_Quad(c, pq[fc[f][3]], pq[fc[f][2]], pq[fc[f][1]], pq[fc[f][0]], post); }
        C3_RailSeg(c, k + t0, k + t1, ua, ub, ha + 48, hb + 48, 7, rail); C3_RailSeg(c, k + t0, k + t1, ua, ub, ha + 98, hb + 98, 8, rail);
        C3_Obst(c, k + t0, ua, 12); C3_Obst(c, k + (t0 + t1) * 0.5, (ua + ub) * 0.5, 10); }
}
/* the ground of a logging camp's yard (LOG YARD, ground_art.h): on each quad sawn rounds standing (pale tops), log ends lying about, heaps of bark, a stump; the rounds, logs and
   stumps solid.  Not on the verge, not under buildings (C3_StripUnderBld) */
static void C3_YardFloor(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1)
{   double w = fabs(u1 - u0); unsigned s = (unsigned)k * 668265263u ^ (unsigned)(int)(u0 * 3.0) * 2246822519u ^ 0x27d4eb2fu; int i, n;
    if (c->noGround || w < 200) return;
    s = (s ^ (s >> 15)) * 2654435761u; n = 2 + (int)(w / 450.0); if (n > 6) n = 6;
    for (i = 0; i < n; i++) { double f, pp, x, y; int kind;
        s = s * 1664525u + 1013904223u; f = 0.1 + 0.8 * ((s >> 8) / 16777216.0); s = s * 1664525u + 1013904223u; pp = k + 0.06 + 0.88 * ((s >> 8) / 16777216.0);
        { double t = pp - k, a0 = u0 + (v0 - u0) * t, a1 = u1 + (v1 - u1) * t, y0 = h0 + (g0 - h0) * t, y1 = h1 + (g1 - h1) * t; x = a0 + (a1 - a0) * f; y = y0 + (y1 - y0) * f; }
        s = s * 1664525u + 1013904223u; kind = (int)((s >> 24) % 100);
        if (kind < 40) {   /* sawn rounds standing, two or three together */
            int m, nm = 1 + (int)((s >> 4) % 3);
            for (m = 0; m < nm; m++) { double rr = 24 + (s >> 9) % 16, hh = 30 + (s >> 13) % 26, cx = x + m * 70 - 40, cp = pp + ((double)((s >> 17) % 60) - 30) / c->L; float ring[8][3], top[8][3], ctr[3]; int j;
                s = s * 1664525u + 1013904223u;
                if (C3_TimberOn(g_c3PbRa)) { C3_TimberUp(c, g_c3PbRa, cp, cx, y, rr, hh, s, 10); C3_Obst(c, cp, cx, rr + 6); continue; }
                for (j = 0; j < 8; j++) { double t = j * 0.7853982; C3_Point(c, cp + sin(t) * rr / c->L, cx + cos(t) * rr, y - 4, ring[j]); C3_Point(c, cp + sin(t) * rr / c->L, cx + cos(t) * rr, y + hh, top[j]); }
                C3_Point(c, cp, cx, y + hh, ctr);
                for (j = 0; j < 8; j++) { int j2 = (j + 1) % 8; C3_Quad(c, ring[j], ring[j2], top[j2], top[j], 0xff34485eu); C3_Quad(c, ctr, top[j], top[j2], top[j2], 0xff70a2ccu); }
                C3_Obst(c, cp, cx, rr + 6); } }
        else if (kind < 62) {   /* a log end lying about */
            double ln = 160 + (s >> 8) % 200, rr = 18 + (s >> 13) % 12, th = ((s >> 3) % 628) / 100.0, ca = cos(th), sa = sin(th); float P[2][6][3]; int e, j;
            if (C3_TimberOn(g_c3PbRa)) { double A[3], B[3]; A[0] = pp - 0.5 * ln * ca / c->L; A[1] = x - 0.5 * ln * sa; B[0] = pp + 0.5 * ln * ca / c->L; B[1] = x + 0.5 * ln * sa; A[2] = B[2] = y + rr * 0.8;
                C3_TimberLog(c, g_c3PbRa, A, B, rr, s, 8, 3, 0); C3_Obst(c, pp, x, rr + 20); continue; }
            for (e = 0; e < 2; e++) for (j = 0; j < 6; j++) { double a = j * 1.0471976, along = (e ? 0.5 : -0.5) * ln, sd2 = cos(a) * rr, up = sin(a) * rr + rr * 0.7;
                C3_Point(c, pp + (along * ca - sd2 * sa) / c->L, x + along * sa + sd2 * ca, y + up, P[e][j]); }
            for (j = 0; j < 6; j++) C3_Quad(c, P[0][j], P[0][(j + 1) % 6], P[1][(j + 1) % 6], P[1][j], 0xff30445au);
            for (e = 0; e < 2; e++) for (j = 1; j < 5; j++) C3_Quad(c, P[e][0], P[e][j], P[e][j + 1], P[e][j + 1], 0xff6c9ec8u);
            C3_Obst(c, pp, x, rr + 20); }
        else if (kind < 84) { C3_Rock(c, pp, x, y - 8, 40 + (s >> 8) % 40, s, 0xff28405eu, -1); C3_Obst(c, pp, x, 40); }   /* (a heap of bark) */
        else if (C3_TimberOn(g_c3PbRa)) { double sr = 22 + (s >> 8) % 16, sh = 26 + (s >> 12) % 40; C3_TimberUp(c, g_c3PbRa, pp, x, y, sr * 1.15, sh, s, 9); C3_Obst(c, pp, x, sr + 6); }   /* (a stump) */
        else { double sr = 22 + (s >> 8) % 16, sh = 26 + (s >> 12) % 40, dp = sr / c->L; float q2[8][3]; int j, f2; static const int fc[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } };
            for (j = 0; j < 8; j++) C3_Point(c, pp + (j & 1 ? dp : -dp), x + (j & 2 ? sr : -sr), y - 10 + (j & 4 ? sh + 10 : 0), q2[j]);   /* (a stump) */
            for (f2 = 0; f2 < 5; f2++) C3_Quad(c, q2[fc[f2][0]], q2[fc[f2][1]], q2[fc[f2][2]], q2[fc[f2][3]], f2 == 4 ? 0xff5c88b4u : 0xff28405au);
            C3_Obst(c, pp, x, sr + 6); } }
}
/* grounds meeting each other (user, 2026-11-18: "any terrain that touches up against another terrain should dynamically just mesh in what that terrain"):
   where two ground strips with different pictures meet - side by side across the road, or one piece after another along it - the inner / earlier one's
   picture runs on over the other's edge, torn raggedly (RX_EdgeCut: as DARK4's tarmac is painted into its dirt), on a quad C3_BLIFT over the ground.
   The tear is the picture's own texels past its edge (it repeats on), so it joins without a seam; across C3_BDEEP deep (a quarter of a wide copy, or
   up to 4 copies of a small one) but less than half the strip it lies on; along one copy (C3_ALONG a piece).  Test switch RR_W3NOBLEND=1: none */
#define C3_BDEEP 160.0   /* (softer: user, 2026-11-19 "the blending looks abit aggressive ... not protrude so much" - was 300) */
#define C3_BLIFT 3.0
/* a torn edge's point at u, h on a face running du, dh across: lifted out of that face, not straight up (user, 2026-11-19: a hole's wall "wobbling ... while i move
   the camera" - lifted up, the edge lay in the steep wall's own plane and fought it for the depth); steeper: further, 4x on a wall */
static void C3_BPoint(C3Course *c, double k, double u, double h, double du, double dh, float *out)
{   double l = sqrt(du * du + dh * dh), nu = 0, nh = 1, st;
    if (l > 1e-6) { nu = -dh / l; nh = du / l; if (nh < 0) { nu = -nu; nh = -nh; } }
    st = C3_BLIFT * (1 + 3 * (1 - nh));
    C3_Point(c, k, u + nu * st, h + nh * st, out); }
#define C3_WBDEEP 130.0   /* (land onto water across: at most this far; at the water's ends 3/4 of a picture along - a little more: user, 2026-11-19 "abit more dramatic on the sides but not too much") */
static void C3_ProfileTex(RxAssets *ra, const RoadSection *s, int k, int h, int *tex);
static int C3_WalkTex(RxAssets *ra, const RoadSection *s, int k, int h, int side, int row);
static void C3_CellOverride(RxAssets *ra, const RoadSection *s, int k, int h, int *tex);
static void C3_PieceTex(RxAssets *ra, const RoadSection *s0, int k, int h, int *tex)   /* piece k's strip pictures (C3_NP - 1): the profile's, its footpath, the editor's cells */
{
    int sd;
    C3_ProfileTex(ra, s0, k, h, tex);
    for (sd = 0; sd < 2; sd++) if (C3_SideWalk(ra, s0, k, h, sd)) {   /* a footpath (C3_SideWalk): the kerb face, road edge -> outer edge */
        int w = C3_WalkTex(ra, s0, k, h, sd, 0), cb = C3_WalkTex(ra, s0, k, h, sd, 1); if (cb < 0) cb = w;
        if (sd) { tex[8] = cb; tex[9] = w; } else { tex[5] = cb; tex[4] = w; } }
    C3_CellOverride(ra, s0, k, h, tex);   /* (the editor's cells painted) */
    if (ra->bankTex) { int i; for (i = 0; i < C3_NP - 1; i++) if (tex[i] == ra->bankOf - 1) tex[i] = ra->bankTex - 1; }   /* (Napa's banks) */
    {   static const char *e; static int got, a, b; if (!got) { got = 1; e = getenv("RR_CELLLOG"); if (e) sscanf(e, "%d,%d", &a, &b); }   /* (test: RR_CELLLOG=a,b names the strips' pictures of pieces a .. b) */
        if (e && k >= a && k <= b && !(k & 3)) { char L[400]; int i, n = 0; for (i = 0; i < C3_NP - 1; i++) n += _snprintf(L + n, sizeof L - 1 - n, " %d:%s", i, tex[i] >= 0 && tex[i] < ra->ntex ? ra->tex[tex[i]].name : "-"); L[sizeof L - 1] = 0; LOG("cells %d/%d:%s", k, h, L); } }
}
static int C3_IsGround(int m) { return m == M_FAR || m == M_TERRAIN || m == M_SLOPE || m == M_VERGE; }
static int C3_P3Wall(const RxAssets *ra, int t)   /* picture t stands up as a wall on P3 (C3_Strip: REDWOOD's hedge, SHRUB, FOREST) */
{
    int g = ra && t >= ra->ground0 && t < ra->ground0 + ra->nground ? t - ra->ground0 : -1;
    return g >= 0 && ((g < 4 && ra->groundHedge[g]) || (((g == C3_GSHRUB && ra->shrubTex) || (g == C3_GSHRUBG && ra->shrubGTex) || (g == C3_GFOREST && ra->forestTex))));
}
static int C3_EdgeTex(const RxAssets *cra, int t, int dir)   /* (dir: RxTex.edgeDir) texture t's ragged edge (made once: its pixels when drawn - RX_EdgeCut); -1 none */
{
    RxAssets *ra = (RxAssets *)cra; RxTex *x, *b;
    if (!ra || t < 0 || t >= ra->ntex) return -1;
    b = &ra->tex[t];
    if (b->edgeOf || b->key || b->holes) return -1;   /* (not of an edge, nor of a cut-out) */
    if (b->edge[dir]) return b->edge[dir] - 1;
    if (ra->ntex >= 8192) return -1;
    x = &ra->tex[ra->ntex]; memset(x, 0, sizeof *x);
    _snprintf(x->name, sizeof x->name, "%c%.7s", "~|2345"[dir], b->name); x->name[8] = 0;
    x->w = dir == 1 ? b->w : dir >= 2 ? b->w * (dir - 1) : (b->w / 4 > 1 ? b->w / 4 : 1); x->h = dir == 1 ? b->h : 4 * b->h;   /* (RX_EdgeCut's size) */ x->edgeOf = t + 1; x->edgeDir = dir; x->key = 1; x->gpu = -1;
    b->edge[dir] = ra->ntex + 1;
    if (getenv("RR_W3LOGBLEND")) LOG("c3 blend: edge %d of %s (%dx%d) dir %d", ra->ntex, b->name, b->w, b->h, dir);   /* (test switch) */
    return ra->ntex++;
}
static int C3_TexBaked(const RxAssets *ra, int t)   /* ground texture t has a band painted in at its road side (DARK4: tarmac then dirt) - its first fifth's
                                                    colour far from the rest's; once per texture */
{
    RxTex *x; unsigned *px; double a[3] = { 0, 0, 0 }, b[3] = { 0, 0, 0 }, na = 0, nb = 0, d; int X, Y, j;
    if (!ra || t < 0 || t >= ra->ntex) return 0;
    x = (RxTex *)&ra->tex[t];
    if (x->baked) return x->baked == 1;
    x->baked = 2;
    if (C3_TexRedone(x->name)) return 0;
    if (x->w < 10 || !(px = RX_Rgba(ra, x))) return 0;
    for (Y = 0; Y < x->h; Y++) for (X = 0; X < x->w; X++) { unsigned c = px[Y * x->w + X]; double *s = X < x->w / 5 ? a : X >= x->w / 2 ? b : NULL;
        if (!s || !(c >> 24)) continue; for (j = 0; j < 3; j++) s[j] += (c >> (8 * j)) & 255; if (s == a) na++; else nb++; }
    free(px);
    if (na && nb) { d = 0; for (j = 0; j < 3; j++) d += fabs(a[j] / na - b[j] / nb); if (d > 70) x->baked = 1; }
    return x->baked == 1;
}
static double C3_TexPer(const C3Course *c, const RxAssets *ra, int t)   /* units across one copy of ground texture t (as C3_Strip lays it) */
{
    return ra->tex[t].w * (c->L / C3_ALONG / ra->tex[t].h);
}
#define C3_RDEEP C3_GUTW   /* (the verge over the road's edge: no further than a gutter is wide - user, 2026-11-18 "it shouldnt cross the gutter width") */
static int C3_BlendNot(int i, int sf)   /* strip i never blends: the road edge's kerb face (5 / 8), a footpath (4 / 9 - user, 2026-11-18: the footpath's grey was torn into the grass) */
{
    return i == 5 || i == 8 || (i == 4 && (sf & 1)) || (i == 9 && (sf & 2));
}
/* sf: & 1 / 2 the left / right side has a footpath, & 4 / 8 its verge (or footpath) may run onto the road (a terrain side, no gutter, no kerb painted - user, 2026-11-18: "the blending
   should only happen if the gutters are off and the face matches the road face": the verge's road-side edge at the road edge's height, checked here) */
static int C3_NoBlendTex(const RxAssets *ra, int t)   /* a ground never blended with its neighbours: laid ground (C3_IsJunctionTex) and the cliffs - CLIFF / SEA CLIFF (user, 2026-11-29:
                                                          "cliffs should not blend to their neighbour texture. it looks odd") */
{   int g = ra ? t - ra->ground0 : -1; return C3_IsJunctionTex(ra, t) || (ra && g >= 0 && g < ra->nground && (g == C3_GCLIFF || g == C3_GSEACLIFF)); }
static int C3_IsTrail(const RxAssets *ra, int t) { static int old = -1; if (old < 0) old = getenv("RR_OLDTRAILEDGE") != NULL; return !old && ra && ra->nground > 23 && t == ra->ground0 + 23; }   /* TRAIL: a footpath of bare earth - it does run on into the
                                                                     ground beside it, unlike a paved one (user 2026-12-27 "blend these two ... the sand and the dirt"); RR_OLDTRAILEDGE=1 as before */
static void C3_Blend(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const int *tex, const int *prev, const RxAssets *ra, int sf)
{
    static int off = -1, only = -1; int i, sd;   /* (test switch RR_W3BLENDONLY=1 across / 2 along) */
    if (off < 0) { off = getenv("RR_W3NOBLEND") != NULL; only = getenv("RR_W3BLENDONLY") ? atoi(getenv("RR_W3BLENDONLY")) : 0; }
    if (off || !ra) return;
    /* the verge onto the road: its picture torn over the road's edge (as across below, mirrored: the verge the inner strip, the road the outer) */
    for (sd = 0; sd < 2 && only != 2; sd++) {
        int vs = sd ? 9 : 4, ep = sd ? 8 : 6, tp = sd ? 9 : 5, ip = sd ? 10 : 4, e = -1, rr, ok = 1, dir = 0;   /* (the verge strip; the road edge, the edge's top, the verge's far point) */
        const C3Row *R[2]; float P[2][2][3], s[2]; R[0] = r0; R[1] = r1;
        if (!(sf & (4 << sd))) continue;
        if (g_c3GroundTrack == 1 && C3_IsBridgeTex(ra, tex[vs]) && !getenv("RR_OLDBRIDGEWALK")) continue;   /* (the City's bridges: asphalt to the railing - C3_BridgeShoulder) */
        if (vs == c->darkStrip || (c->mergeMask >> vs & 1) || tex[vs] < 0 || !C3_IsGround(r0->mat[vs]) || C3_TexBaked(ra, tex[vs]) || C3_IsPitTex(ra, tex[vs])) continue;
        for (rr = 0; rr < 2 && ok; rr++) {
            double wIn = fabs(R[rr]->u[ip] - R[rr]->u[tp]), wRd = fabs(R[rr]->u[7] - R[rr]->u[ep]), per = C3_TexPer(c, ra, tex[vs]), copy = wIn / per <= 1.5 ? wIn : per, w = C3_RDEEP, in, fi, span;
            if (fabs(R[rr]->h[tp] - R[rr]->h[ep]) > 1 || fabs(R[rr]->u[tp] - R[rr]->u[ep]) > 1) { ok = 0; break; }   /* (a step or a kerb between them: a hard edge) */
            if (w > 0.2 * wRd) w = 0.2 * wRd;
            if (g_c3GroundTrack == 5 && w > 34 && !getenv("RR_OLDPAVEEDGE")) w = 34;   /* (the Pacific's narrow dirt shoulders: the tear a hand wide, not great bites out of the road - user 2026-12-28 "Fix all nine" 9) */
            if (wIn < 1 || copy < 1) { ok = 0; break; }
            in = copy / 10.0; fi = in / wIn; if (fi > 0.3) fi = 0.3, in = 0.3 * wIn;
            if (rr == 0) { dir = w + in <= 0.25 * copy ? 0 : 2; if ((e = C3_EdgeTex(ra, tex[vs], dir)) < 0) { ok = 0; break; } }   /* (a quarter of a copy, or one whole copy) */
            span = dir ? copy : 0.25 * copy;
            if (w + in > 0.98 * span) w = 0.98 * span - in;   /* (never past its edge picture's end: it would repeat - a second, opaque band out on the road) */
            if (w < 8) { ok = 0; break; }
            s[rr] = (float)((w + in) / span);
            C3_Point(c, k + rr, R[rr]->u[tp] + (R[rr]->u[ip] - R[rr]->u[tp]) * fi, R[rr]->h[tp] + (R[rr]->h[ip] - R[rr]->h[tp]) * fi + C3_BLIFT, P[rr][0]);
            C3_Point(c, k + rr, R[rr]->u[ep] + (R[rr]->u[7] > R[rr]->u[ep] ? w : -w), R[rr]->h[ep] + C3_BLIFT, P[rr][1]); }
        if (ok) { float uv[8];
            if (sd) { uv[0] = s[0]; uv[1] = C3_ALONG / 4; uv[2] = 0.01f; uv[3] = C3_ALONG / 4; uv[4] = 0.01f; uv[5] = 0; uv[6] = s[1]; uv[7] = 0;   /* (the tear towards the left: as a left side's across) */
                C3_QuadTint(c, P[0][1], P[0][0], P[1][0], P[1][1], 0xffffffffu, e, uv, 0xffffffffu); }
            else { uv[0] = 0.01f; uv[1] = C3_ALONG / 4; uv[2] = s[0]; uv[3] = C3_ALONG / 4; uv[4] = s[1]; uv[5] = 0; uv[6] = 0.01f; uv[7] = 0;
                C3_QuadTint(c, P[0][0], P[0][1], P[1][1], P[1][0], 0xffffffffu, e, uv, 0xffffffffu); } } }
    for (i = 0; i < C3_NP - 1; i++) {
        int left = i < C3_NP / 2, kind = c->skOn ? c->skind[left ? 0 : 1] : SEC_PROFILE;
        if (kind >= SEC_WALL1 && kind <= SEC_WALL_SPLIT) continue;
        if (i == c->darkStrip || (c->mergeMask >> i & 1) || tex[i] < 0 || !C3_IsGround(r0->mat[i]) || (C3_BlendNot(i, sf) && !((i == 4 || i == 9) && C3_IsTrail(ra, tex[i]))) || C3_IsBridgeTex(ra, tex[i]) || C3_NoBlendTex(ra, tex[i])) continue;   /* (a bridge deck: its edge sharp) */
        /* across: strip i the inner one, the next one out the outer (left: i - 1, right: i + 1) - the inner picture over the outer strip's edge; painted water (user,
           2026-11-19: "the neighbouring texture should just blend right into the water"): never torn itself - the land's picture over the water's edge, whichever
           side of it the water is (mir: the outer strip's picture inwards over water inside it) */
        {   int o = left ? i - 1 : i + 1, bp = left ? i : i + 1, fpN = left ? i - 1 : i + 2, ipN = left ? i + 1 : i, mir;
            if (only != 2 && o >= 0 && o < C3_NP - 1 && (o < C3_NP / 2) == left && o != c->darkStrip && !(c->mergeMask >> o & 1) && tex[o] >= 0 && tex[o] != tex[i] && C3_IsGround(r0->mat[o]) && !C3_BlendNot(o, sf) && !C3_NoBlendTex(ra, tex[o]))
            for (mir = 0; mir < 2; mir++) {
                int src = mir ? o : i, ip = mir ? fpN : ipN, fp = mir ? ipN : fpN, lw = mir ? !left : left, t = tex[src], e = -1;
                const C3Row *R[2]; float P[2][2][3], Pm[2][3], s[2], sm[2]; int rr, ok = 1, dir = 0; R[0] = r0; R[1] = r1;
                if (mir ? !(C3_IsPitTex(ra, tex[i]) && !C3_IsPitTex(ra, tex[o])) : C3_IsPitTex(ra, tex[i])) continue;
                if (C3_EdgeTex(ra, t, 0) < 0) continue;
                for (rr = 0; rr < 2; rr++) {
                    double wIn = fabs(R[rr]->u[bp] - R[rr]->u[ip]), wOut = fabs(R[rr]->u[fp] - R[rr]->u[bp]), per = C3_TexPer(c, ra, t), copy = wIn / per <= 1.5 ? wIn : per, w = C3_BDEEP, f;
                    if (w > 0.3 * wOut) w = 0.3 * wOut;
                    if (C3_IsPitTex(ra, tex[i]) || C3_IsPitTex(ra, tex[o])) { if (w > C3_WBDEEP) w = C3_WBDEEP; if (w > 0.22 * wOut) w = 0.22 * wOut; }   /* (onto water, along the road: gentler - user, 2026-11-19 "too dramatic make it match the other side") */
                    if (C3_TexBaked(ra, t) && w > 0.6 * copy) w = 0.6 * copy;   /* (DARK4 ...: never as far as its road-side band - the reflection would bring it back) */
                    if (w < 8 || wOut < 1 || copy < 1) { ok = 0; break; }
                    if (rr == 0) { int n = (int)ceil(w / copy - 1e-6); dir = w <= 0.25 * copy ? 0 : 1 + (n < 1 ? 1 : n > 4 ? 4 : n); if (dir >= 2 && w > copy * (dir - 1)) w = copy * (dir - 1);
                        if ((e = C3_EdgeTex(ra, t, dir)) < 0) { ok = 0; break; } }
                    else if (w > (dir ? copy * (dir - 1) : 0.25 * copy)) w = dir ? copy * (dir - 1) : 0.25 * copy;
                    {   double in = copy / 10.0, fi = wIn > 1 ? in / wIn : 0;   /* (RX_EDGEIN: the reflection's start, inside the inner strip) */
                        double span = dir ? copy * (dir - 1) : 0.25 * copy;
                        if (fi > 0.3) fi = 0.3, in = 0.3 * wIn;
                        if (w + in > 0.98 * span) { w = 0.98 * span - in; if (w < 4) w = 4; }   /* (never past the edge picture's end: it would repeat, opaque again) */
                        f = w / wOut; s[rr] = (float)((w + in) / span); sm[rr] = 0.01f + (s[rr] - 0.01f) * (float)(in / (w + in));
                        C3_BPoint(c, k + rr, R[rr]->u[bp] + (R[rr]->u[ip] - R[rr]->u[bp]) * fi, R[rr]->h[bp] + (R[rr]->h[ip] - R[rr]->h[bp]) * fi, R[rr]->u[ip] - R[rr]->u[bp], R[rr]->h[ip] - R[rr]->h[bp], P[rr][0]); }
                    C3_BPoint(c, k + rr, R[rr]->u[bp] + (R[rr]->u[fp] - R[rr]->u[bp]) * f, R[rr]->h[bp] + (R[rr]->h[fp] - R[rr]->h[bp]) * f, R[rr]->u[fp] - R[rr]->u[bp], R[rr]->h[fp] - R[rr]->h[bp], P[rr][1]);
                    {   float q0[3], q1[3]; int j;   /* (the strips' meeting line: lifted off both faces - the two halves bend with the ground there; one flat quad across a bank going
                                                        down to the water cut under its crease and the water showed through as a dark line: user, 2026-11-19 "it has a line in the middle") */
                        C3_BPoint(c, k + rr, R[rr]->u[bp], R[rr]->h[bp], R[rr]->u[ip] - R[rr]->u[bp], R[rr]->h[ip] - R[rr]->h[bp], q0);
                        C3_BPoint(c, k + rr, R[rr]->u[bp], R[rr]->h[bp], R[rr]->u[fp] - R[rr]->u[bp], R[rr]->h[fp] - R[rr]->h[bp], q1);
                        for (j = 0; j < 3; j++) Pm[rr][j] = (q0[j] + q1[j]) / 2; Pm[rr][1] += (float)C3_BLIFT; } }
                if (ok) { float uv[8];
                    if (lw) { uv[0] = sm[0]; uv[1] = C3_ALONG / 4; uv[2] = 0.01f; uv[3] = C3_ALONG / 4; uv[4] = 0.01f; uv[5] = 0; uv[6] = sm[1]; uv[7] = 0;   /* (its 4 copies down: one piece) */
                        C3_QuadTint(c, Pm[0], P[0][0], P[1][0], Pm[1], 0xffffffffu, e, uv, 0xffffffffu);
                        uv[0] = s[0]; uv[2] = sm[0]; uv[4] = sm[1]; uv[6] = s[1]; C3_QuadTint(c, P[0][1], Pm[0], Pm[1], P[1][1], 0xffffffffu, e, uv, 0xffffffffu); }
                    else { uv[0] = 0.01f; uv[1] = C3_ALONG / 4; uv[2] = sm[0]; uv[3] = C3_ALONG / 4; uv[4] = sm[1]; uv[5] = 0; uv[6] = 0.01f; uv[7] = 0;
                        C3_QuadTint(c, P[0][0], Pm[0], Pm[1], P[1][0], 0xffffffffu, e, uv, 0xffffffffu);
                        uv[0] = sm[0]; uv[2] = s[0]; uv[4] = s[1]; uv[6] = sm[1]; C3_QuadTint(c, Pm[0], P[0][1], P[1][1], Pm[1], 0xffffffffu, e, uv, 0xffffffffu); } } } }
        /* along: the piece before had another picture in this strip - its picture on over this piece's start, one copy long */
        if (only != 1 && prev && prev[i] >= 0 && prev[i] != tex[i] && !C3_BlendNot(i, sf >> 4) && !C3_IsPitTex(ra, prev[i]) && !C3_NoBlendTex(ra, prev[i]) && !C3_NoBlendTex(ra, tex[i]) && !C3_TexBaked(ra, prev[i]) && !C3_TexBaked(ra, tex[i])) { int e = C3_EdgeTex(ra, prev[i], 1);   /* (DARK4 ...: its band would run on) */
            if (e >= 0) { double g = (C3_IsPitTex(ra, tex[i]) ? 0.75 : 0.5) / C3_ALONG, per = C3_TexPer(c, ra, prev[i]), wa = fabs(r0->u[i + 1] - r0->u[i]), q = wa / per <= 1.5 ? 1 : wa / per;
                float a[3], b[3], cc[3], d[3], uv[8];
                C3_Point(c, k, r0->u[i], r0->h[i] + C3_BLIFT, a); C3_Point(c, k, r0->u[i + 1], r0->h[i + 1] + C3_BLIFT, b);
                C3_Point(c, k + g, r0->u[i + 1] + (r1->u[i + 1] - r0->u[i + 1]) * g, r0->h[i + 1] + (r1->h[i + 1] - r0->h[i + 1]) * g + C3_BLIFT, cc);
                C3_Point(c, k + g, r0->u[i] + (r1->u[i] - r0->u[i]) * g, r0->h[i] + (r1->h[i] - r0->h[i]) * g + C3_BLIFT, d);
                if (left) { uv[0] = (float)q; uv[2] = 0; uv[4] = 0; uv[6] = (float)q; } else { uv[0] = 0; uv[2] = (float)q; uv[4] = (float)q; uv[6] = 0; }
                uv[1] = uv[3] = 0.99f; uv[5] = uv[7] = 0;
                C3_QuadTint(c, a, b, cc, d, 0xffffffffu, e, uv, 0xffffffffu); } }
        /* along, onto water ending (user, 2026-11-19: "it didnt work here" - water in the piece before, land in this one): this piece's picture back over the water's
           end, one copy long (the piece before's rows: this one's start, a straight run back) */
        if (only != 1 && prev && prev[i] >= 0 && C3_IsPitTex(ra, prev[i]) && !C3_IsPitTex(ra, tex[i]) && !C3_TexBaked(ra, tex[i])) { int e = C3_EdgeTex(ra, tex[i], 1);
            if (e >= 0) { double g = 0.75 / C3_ALONG, per = C3_TexPer(c, ra, tex[i]), wa = fabs(r0->u[i + 1] - r0->u[i]), q = wa / per <= 1.5 ? 1 : wa / per;
                float a[3], b[3], cc[3], d[3], uv[8];
                C3_Point(c, k, r0->u[i + 1], r0->h[i + 1] + C3_BLIFT, a); C3_Point(c, k, r0->u[i], r0->h[i] + C3_BLIFT, b);
                C3_Point(c, k - g, r0->u[i], r0->h[i] + C3_BLIFT, cc); C3_Point(c, k - g, r0->u[i + 1], r0->h[i + 1] + C3_BLIFT, d);
                if (left) { uv[0] = 0; uv[2] = (float)q; uv[4] = (float)q; uv[6] = 0; } else { uv[0] = (float)q; uv[2] = 0; uv[4] = 0; uv[6] = (float)q; }
                uv[1] = uv[3] = 0.99f; uv[5] = uv[7] = 0;
                C3_QuadTint(c, a, b, cc, d, 0xffffffffu, e, uv, 0xffffffffu); } }
    }
}
/* dunes (user, 2026-11-19: "sand dunes in T3D but just do flat textures in P3D"): a cell painted DUNES drawn as a grid of 6 x 6 quads, rolled into dunes - long ridges
   across the wind, the same function of the place on every piece (they run on from piece to piece), none at the cell's sides (it joins its neighbours) nor at its ends where
   the piece before / after has no dunes there; sand (vertex alpha 239: the dirt bumps) */
#define C3_DUNEH 650.0   /* (larger: user, 2026-11-19) */
static double C3_DuneAt(double p, double u) { double d = 0.5 + 0.5 * sin(u / 950.0 + p * 0.3 + 1.7 * sin(p * 0.07 + u / 3800.0)); return C3_DUNEH * d * d; }
static void C3_Dunes(C3Course *c, int k, int i, const C3Row *r0, const C3Row *r1, int tex, const float *uv, const RxAssets *ra)
{
    enum { NA = 6, NC = 6 }; int left = i < C3_NP / 2, cell = left ? 4 - i : i - 9, side = !left, ea, ec, m0 = c->nv, pv = 0, nx = 0;
    if (cell >= 0 && cell <= 4) {
        if (k > 0) pv = (C3_SideCells(ra, &c->piece[k - 1].halfA, k - 1, 0, side, C3_GDUNES) >> cell) & 1;
        if (k + 1 < c->n) nx = (C3_SideCells(ra, &c->piece[k + 1].halfA, k + 1, 0, side, C3_GDUNES) >> cell) & 1; }
    for (ea = 0; ea < NA; ea++) for (ec = 0; ec < NC; ec++) { float P[4][3], q[8]; int v;
        for (v = 0; v < 4; v++) { double ta = (double)(ea + (v >= 2)) / NA, tc = (double)(ec + (v == 1 || v == 2)) / NC,
                u = (r0->u[i] + (r0->u[i + 1] - r0->u[i]) * tc) * (1 - ta) + (r1->u[i] + (r1->u[i + 1] - r1->u[i]) * tc) * ta,
                hh = (r0->h[i] + (r0->h[i + 1] - r0->h[i]) * tc) * (1 - ta) + (r1->h[i] + (r1->h[i + 1] - r1->h[i]) * tc) * ta,
                fa = (pv || ta >= 0.5 ? 1 : sin(3.14159265 * ta)) * (nx || ta <= 0.5 ? 1 : sin(3.14159265 * ta)), fc = sin(3.14159265 * tc);
            C3_Point(c, k + ta, u, hh + C3_DuneAt(k + ta, u) * fa * fc, P[v]);
            {   double ua = uv[0] + (uv[2] - uv[0]) * tc, va = uv[1] + (uv[3] - uv[1]) * tc, ub = uv[6] + (uv[4] - uv[6]) * tc, vb = uv[7] + (uv[5] - uv[7]) * tc;   /* (the cell's uv, across then along) */
                q[v * 2] = (float)(ua + (ub - ua) * ta); q[v * 2 + 1] = (float)(va + (vb - va) * ta); } }
        C3_QuadTint(c, P[0], P[1], P[2], P[3], 0xffffffffu, tex, q, 0xffffffffu); }
    C3_Mark(c, m0, 0xea);   /* (sand: vertex alpha 234 - render3d.h, bumped; not 239: that grows dry scrub, world3d.inc W3GrassCollect) */
}
/* a cliff face of real rock (user 2026-12-27 "can you do a proper cliff face", "lets try use blender for a proper cliff face"): the shape modelled in Blender (analysis\cliff3d: broken blocks, ledges,
   gullies, a seamless panel C3_CKPANEL wide and high) pushed back into the hill (never towards the road, nothing at the foot and the top: the strips beside it meet it there), lit corner by corner;
   the surface RxAssets.cliffTex, its relief render3d.h (vertex alpha 252, u + 64).  Every course's cliffs (user "can you do the rest of teh cliffs like that too"), each in its own colour (C3_CkColour); test switch RR_OLDCLIFFFACE=1 as before */
#define C3_CKPANEL 4600.0
#define C3_CKTILE 1750.0
#define C3_CKDEEP 640.0
#define C3_CKGAIN 0.95   /* (the old faces' mean shade against the new ones') */
static double C3_CkSample(const unsigned *px, double x, double y, int ch)   /* 0 .. 1, round and round (up and down there and back) */
{   double fx = x / C3_CKPANEL, fy = y / C3_CKPANEL, a, b; int x0, y0, x1, y1;
    fx -= floor(fx); fy -= 2 * floor(fy / 2); if (fy < 0) fy = 0; if (fy > 1) fy = 2 - fy; fy = 1 - fy; fx *= 256; fy *= 255; x0 = (int)fx; y0 = (int)fy; a = fx - x0; b = fy - y0; x0 &= 255; x1 = (x0 + 1) & 255; if (y0 > 255) y0 = 255; y1 = y0 < 255 ? y0 + 1 : 255;
#define C3_CKP(X, Y) ((px[(Y) * 256 + (X)] >> (ch * 8)) & 255)
    return ((C3_CKP(x0, y0) * (1 - a) + C3_CKP(x1, y0) * a) * (1 - b) + (C3_CKP(x0, y1) * (1 - a) + C3_CKP(x1, y1) * a) * b) / 255.0; }
#undef C3_CKP
#define C3_CBW 32000.0
#define C3_CBH 29112.0
#define C3_CBDEEP 4200.0
#define C3_CBTALL 12000.0   /* (faces higher than this) */
static double C3_CbSample(const unsigned *px, double x, double y, int ch)   /* the tall cliffs' shape, 0 .. 1: round and round along, once up */
{   double fx = x / C3_CBW, fy = 1 - y / C3_CBH, a, b; int x0, y0, x1, y1;
    fx = (fx - floor(fx)) * 512; if (fy < 0) fy = 0; if (fy > 1) fy = 1; fy *= 511; x0 = (int)fx; y0 = (int)fy; a = fx - x0; b = fy - y0; x0 &= 511; x1 = (x0 + 1) & 511; y1 = y0 < 511 ? y0 + 1 : 511;
#define C3_CBP(X, Y) ((px[(Y) * 512 + (X)] >> (ch * 8)) & 255)
    return ((C3_CBP(x0, y0) * (1 - a) + C3_CBP(x1, y0) * a) * (1 - b) + (C3_CBP(x0, y1) * (1 - a) + C3_CBP(x1, y1) * a) * b) / 255.0; }
#undef C3_CBP
static const float *C3_TexMean(const RxAssets *ra, int t)   /* a picture's mean colour (r, g, b: 0 .. 255), looked at once */
{   static float m[8192][3]; static unsigned char have[8192]; static const void *kRa; static int kN, kTr; const RxTex *x; int j, q, n; double s[3] = { 0, 0, 0 }, w = 0;
    if (kRa != (const void *)ra || kN != ra->ntex || kTr != g_c3GroundTrack) { memset(have, 0, sizeof have); kRa = ra; kN = ra->ntex; kTr = g_c3GroundTrack; }
    if (t < 0 || t >= 8192 || t >= ra->ntex) return NULL;
    if (have[t]) return m[t];
    x = &ra->tex[t]; n = x->w * x->h; if (n <= 0 || (!x->gen && !x->bits)) return NULL;
    for (j = 0; j < n; j += 3) { unsigned p = x->gen ? x->gen[j] : ra->pal[x->bits[j]]; for (q = 0; q < 3; q++) s[q] += (p >> (q * 8)) & 255; w++; }
    for (q = 0; q < 3; q++) m[t][q] = (float)(s[q] / w);
    have[t] = 1; return m[t]; }
static void C3_CkColour(const C3Course *c, int k, const RxAssets *ra, int t, double col[3], int *tex)   /* the rock's picture and tint in place of picture t: the colour that cliff had (user 2026-12-27 "make sure you
                                                                     match the existing colour") - the Pacific Coast Highway's own orange sandstone is the picture as it is, its levels 3 .. 5 their rock's (g_c3CliffLvTex) */
{   int red = C3_RedRock(c, k), q; const float *m;
    col[0] = 1; col[1] = 0.98; col[2] = 0.95; *tex = ra->cliffTex - 1;
    if (g_c3GroundTrack == 5) { int lv = C3_LevelOf(c, k); if (lv >= 3 && lv <= 5 && g_c3CliffLvTex[lv]) t = g_c3CliffLvTex[lv] - 1; else if (t == ra->ground0 + C3_GCLIFF) t = -1; }
    if (t >= 0 && ra->cliffNTex && (m = C3_TexMean(ra, t)) != NULL) { *tex = ra->cliffNTex - 1; for (q = 0; q < 3; q++) { col[q] = m[q] / C3_CKMEAN * C3_CKGAIN; if (col[q] > 1.25) col[q] = 1.25; } }
    if (g_c3GroundTrack == 5 && C3_LevelOf(c, k) == 5) for (q = 0; q < 3; q++) col[q] *= 0.83;   /* (measured in pictures against the old face) */
    if (red) { col[1] *= 0.71; col[2] *= 0.58; } }
#include "cliff_rocks.h"
static double C3_FallNear(C3Course *c, double p, const RxAssets *ra);   /* (below) */
static void C3_CkRocks(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int ft, int tp, const RxAssets *ra, const double col[3], int tex)   /* broken rock along the foot of a cliff face, where it
                                                                     meets the ground (user 2026-12-27 "also put rocks at the bottom where it meets the terrain", "use blender there too"): the blocks of cliff_rocks.h */
{   int in = ft + (ft > tp ? 1 : -1), n, j, a, v, q; unsigned s = (unsigned)k * 3266489917u ^ (unsigned)ft * 668265263u; double sg = r0->u[ft] >= 0 ? 1 : -1, w0, w1, room;
    static int off = -1; if (off < 0) off = getenv("RR_NOCKROCKS") != NULL;
    if (off || c->noGround || in < 0 || in >= C3_NP || sg * (r0->u[tp] - r0->u[ft]) <= 0 || fabs(r0->u[ft]) > 6000) return;   /* (a drop's foot, or far out: none) */
    w0 = sg * (r0->u[ft] - r0->u[in]); w1 = sg * (r1->u[ft] - r1->u[in]); room = (w0 < w1 ? w0 : w1) * 0.45; if (room < 40) return;   /* (never far out over the verge) */
    if (r0->u[ft] < 0 && C3_FallNear(c, k + 0.5, ra) >= 1) { if (fabs(r0->h[ft] - r1->h[ft]) > 30 || r0->h[ft] < -30) return; if (room > 48) room = 48; }   /* (by a waterfall's basin small ones only, none on its
                                                                     slope: a big one hung out over the water) */
    s ^= s >> 15; s *= 2654435761u; s ^= s >> 13; n = 2 + (int)((s >> 9) % 3);
    for (j = 0; j < n; j++) { double t, r, x, y, an, ca, sa, hy, d, ofs; int kd;
#define C3_CKR (s = s * 1664525u + 1013904223u, (s >> 8) / 16777216.0)
        t = C3_CKR; r = C3_CKR; r = j == 0 && r < 0.6 ? 90 + 270 * r : 32 + 70 * r * r; an = C3_CKR * 6.2831853; hy = 0.75 + 0.5 * C3_CKR; d = C3_CKR; ofs = C3_CKR; kd = (int)(C3_CKR * C3_NCKROCK) % C3_NCKROCK; if (r < 45) kd = 4 + (kd & 3);
        if (r > room) r = room;
        ca = cos(an); sa = sin(an); x = r0->u[ft] + (r1->u[ft] - r0->u[ft]) * t + sg * r * (0.35 - 0.6 * d); y = r0->h[ft] + (r1->h[ft] - r0->h[ft]) * t;
        {   double hi = r0->h[in] + (r1->h[in] - r0->h[in]) * t, e = sg * ((r0->u[ft] + (r1->u[ft] - r0->u[ft]) * t) - x), wt = w0 + (w1 - w0) * t; if (e > 0 && wt > 1) y += (hi - y) * e / wt; }   /* (on the verge's ground there) */
        for (a = 0; a < k_c3CkRockN[kd]; a++) { const short (*T)[4] = k_c3CkRock[kd][a]; float P[3][3]; double e1[3], e2[3], nn[3], l; int ax;
            for (q = 0; q < 3; q++) { e1[q] = T[1][q] - T[0][q]; e2[q] = T[2][q] - T[0][q]; }
            nn[0] = e1[1] * e2[2] - e1[2] * e2[1]; nn[1] = e1[2] * e2[0] - e1[0] * e2[2]; nn[2] = e1[0] * e2[1] - e1[1] * e2[0]; l = sqrt(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]); if (l < 1) continue;
            for (q = 0; q < 3; q++) nn[q] = fabs(nn[q] / l); ax = nn[1] > 0.6 ? 1 : nn[0] > nn[2] ? 0 : 2;
            for (v = 0; v < 3; v++) { double lx = T[v][0] * 0.001 * r, lz = T[v][2] * 0.001 * r; C3_Point(c, k + t + (lx * sa + lz * ca) / c->L, x + lx * ca - lz * sa, y + T[v][1] * 0.001 * r * hy, P[v]); }
            for (v = 0; v < 3; v++) { double b = T[v][3] / 255.0 * (0.74 + 0.30 * nn[1]) * 1.05; unsigned o = 0xfc000000u; C3Vert *V; int m0 = c->nv;
                for (q = 0; q < 3; q++) { double z = 255 * b * col[q]; o |= (unsigned)(z > 255 ? 255 : z) << (q * 8); }
                C3_Push(c, P[v], o); if (c->nv == m0) return;
                V = &c->v[c->nv - 1]; V->tex = (float)tex; V->u = (float)(64 + ofs + T[v][ax == 0 ? 2 : 0] * 0.001 * r / 520); V->v = (float)(ofs * 3 - T[v][ax == 1 ? 2 : 1] * 0.001 * r / 520); } }
        if (r >= 60) C3_Obst(c, k + t, x, r * 0.7); }   /* (the big ones solid, as every boulder) */
#undef C3_CKR
}
static double C3_FallNear(C3Course *c, double p, const RxAssets *ra);   /* (below: 1 at a waterfall .. 0 far from any) */
static void C3_CliffRock(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int i, const RxAssets *ra, int src, int rocks)   /* src: the picture the face had (its colour); rocks: some at its foot */
{   double col[3]; int tex, nc = 2, tall; enum { NC = 3, NM = 44 };   /* (sparing: about 8000 of these pieces on the Pacific Highway, whose world must stay well under 16.7 million vertices) */ float g[NC + 1][NM + 1][3]; double sh[NC + 1][NM + 1], vl[NC + 1][NM + 1], hx = fabs(r0->h[i + 1] - r0->h[i]), h2 = fabs(r1->h[i + 1] - r1->h[i]); int a, b, v, q, ns, ft = r0->h[i] <= r0->h[i + 1] ? i : i + 1, tp = ft == i ? i + 1 : i, m0 = c->nv;
    tall = ra->cliffBig && (hx > h2 ? hx : h2) > C3_CBTALL;   /* (the upper Sierra's wall, 29000 high - user 2026-12-27 "can you fix this cliff face like how you did with the other map using blender?": a small panel over and
                                                                     over on a flat wall; now a mountainside of its own, its rows close together by the road) */
    ns = tall ? NM : 11; if (tall) nc = NC; C3_CkColour(c, k, ra, src, col, &tex);   /* (the same on every piece: no cracks between them) */
    for (a = 0; a <= nc; a++) { double t = (double)a / nc, kk = k + t, uf = r0->u[ft] + (r1->u[ft] - r0->u[ft]) * t, ut = r0->u[tp] + (r1->u[tp] - r0->u[tp]) * t, hf = r0->h[ft] + (r1->h[ft] - r0->h[ft]) * t, ht = r0->h[tp] + (r1->h[tp] - r0->h[tp]) * t - hf, along = kk * c->L, fn = uf < 0 ? C3_FallNear(c, kk, ra) : 0, deep = ht < 2200 ? C3_CKDEEP * ht / 2200 : C3_CKDEEP, pm = 0, pH = 0;
        for (b = 0; b <= ns; b++) { double f = tall ? pow((double)b / ns, 1.6) : (double)b / ns, bw = 0, bd = 0, H = ht * f, e0 = f / 0.12, e1 = (1 - f) / 0.30, w, r, dl, dg, ex = 2.4 - 1.4 * (fabs(ut - uf) / (ht + 1) - 1.3), bk, sm;   /* (bk: steep from the foot, lying back towards the top) */
            if (e0 > 1) e0 = 1; if (e1 > 1) e1 = 1; w = e0 * e0 * (3 - 2 * e0) * e1 * e1 * (3 - 2 * e1);
            r = 1 - C3_CkSample(ra->cliffH, along, H, 0);
            if (ex > 2.4) ex = 2.4; if (ex < 1) ex = 1; ex += (0.55 - ex) * fn;   /* (by a waterfall lying back from the foot: the rock opens out round it, else it hid the water) */ bk = (ut - uf) * pow(f, ex);   /* (a gentle one: an even slope) */
            if (b == ns && (ut - uf) * uf > 0) H += (ht < 4000 ? ht : 4000) * 0.12 * C3_CkSample(ra->cliffH, along * 0.45, 1300, 0) * (0.5 + C3_CkSample(ra->cliffH, along * 1.3, 2900, 0));   /* (a ragged top edge - not a drop's: it stood up along the verge, in front of the sea) */
            if (tall) { double z = ht * f / 2600; if (z > 1) z = 1; bw = z * z * (3 - 2 * z); z = (ht - 8000) / 6000; bw *= z < 0 ? 0 : z > 1 ? 1 : z; bd = bw * (1 - C3_CbSample(ra->cliffBig, along, ht * f, 0)) * C3_CBDEEP; w *= 1 - 0.6 * f;
                if (b == ns) H += 2600 * C3_CbSample(ra->cliffBig, along * 2, 9000, 0) * (0.4 + C3_CkSample(ra->cliffH, along, 2900, 0)); }
            sm = fabs(bk) + w * 0.5 * deep + bw * 0.55 * C3_CBDEEP;   /* (the same for every column: by its own depth the picture was skewed, streaks up the slope) */
            vl[a][b] = b ? vl[a][b - 1] + sqrt((sm - pm) * (sm - pm) + (ht * f - pH) * (ht * f - pH)) : 0; pm = sm; pH = ht * f;   /* (how far up the surface: the picture unstretched) */
            C3_Point(c, kk, uf + bk + (uf >= 0 ? 1 : -1) * (w * (20 + r * deep) + bd), hf + H, g[a][b]);
            dl = C3_CkSample(ra->cliffH, along + 55, H, 0) - C3_CkSample(ra->cliffH, along - 55, H, 0); dg = C3_CkSample(ra->cliffH, along, H + 55, 0) - C3_CkSample(ra->cliffH, along, H - 55, 0);   /* (the slope: light from above, a little from the side) */
            sh[a][b] = (0.42 + 0.62 * C3_CkSample(ra->cliffH, along, H, 1)) * (1 - 1.5 * dg - 0.9 * dl) * (0.86 + 0.14 * (e0 < 1 ? e0 : 1)); if (sh[a][b] > 1) sh[a][b] = 1; if (sh[a][b] < 0.25) sh[a][b] = 0.25;
            if (bw > 0) { double y = ht * f, st = 120 + 260 * f, G = (C3_CbSample(ra->cliffBig, along, y, 1) * 2 + C3_CbSample(ra->cliffBig, along, y + st, 1) + C3_CbSample(ra->cliffBig, along, y - st, 1)) / 4, v2;
                dl = C3_CbSample(ra->cliffBig, along + 260, y, 0) - C3_CbSample(ra->cliffBig, along - 260, y, 0); dg = C3_CbSample(ra->cliffBig, along, y + st, 0) - C3_CbSample(ra->cliffBig, along, y - st, 0);
                v2 = (0.24 + 0.92 * G) * (1 - 1.1 * dg - 0.9 * dl); v2 *= 1 + (sh[a][b] / 0.78 - 1) * 0.5 * (1 - f); if (v2 > 1) v2 = 1; if (v2 < 0.22) v2 = 0.22; sh[a][b] += (v2 - sh[a][b]) * bw; } } }
    for (a = 0; a < nc; a++) for (b = 0; b < ns; b++) { float uv[8]; int ca[4] = { 0, 0, 1, 1 }, cb[4] = { 0, 1, 1, 0 }, m = c->nv, y;
        for (v = 0; v < 4; v++) { double al = (k + (double)(a + ca[v]) / nc) * c->L / C3_CKTILE;  uv[v * 2] = (float)(tall ? al - 64 * floor((double)k * c->L / C3_CKTILE / 64) + 256 : al - floor((double)k * c->L / C3_CKTILE) + 64);   /* (tall: over 200 tells the shader, whole along 64 copies) */ uv[v * 2 + 1] = (float)(-vl[a + ca[v]][b + cb[v]] / C3_CKTILE); }
        C3_QuadTint(c, g[a][b], g[a][b + 1], g[a + 1][b + 1], g[a + 1][b], 0xffffffffu, tex, uv, 0xffffffffu);
        for (y = m; y < c->nv; y++) for (v = 0; v < 4; v++) { const float *p = g[a + ca[v]][b + cb[v]]; if (c->v[y].x == p[0] && c->v[y].y == p[1] && c->v[y].z == p[2]) { q = (int)(255 * sh[a + ca[v]][b + cb[v]]); if (i == c->darkStrip) q = q * 138 / 255;
            { unsigned o = 0xff000000u; int e; for (e = 0; e < 3; e++) { double z = q * col[e]; o |= (unsigned)(z > 255 ? 255 : z) << (e * 8); } c->v[y].rgba = o; } break; } } }
    C3_Mark(c, m0, 0xfc); if (rocks) C3_CkRocks(c, k, r0, r1, ft, tp, ra, col, tex); }
static void C3_RockFloor(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, int sea, int tex);
static void C3_RockLedge(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, const RxAssets *ra);
#define C3_SPILLW 190.0
static void C3_GravelSpill(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const int *tex, const int *pv, const int *nx, const RxAssets *ra)   /* loose gravel thrown onto the road's edge, over its white line (user 2026-12-27
                                                                     "make the gravel go onto the road a little bit ... its too clean at the moment"): a strip laid over the lanes, u = 3072 + how far in, its stones and grit in render3d.h gvl; none on beyond the last piece of gravel; RR_NOSPILL=1 none */
{   static int off = -1; int sd, g; if (off < 0) off = getenv("RR_NOSPILL") != NULL;
    if (off || c->noGround || !ra || !ra->gravelTex || ra->nground <= C3_GGRAVEL) return;
    g = ra->ground0 + C3_GGRAVEL;
    for (sd = 0; sd < 2; sd++) { int st = sd ? 9 : 4, e = sd ? 9 : 5, m0 = c->nv; double in = sd ? -C3_SPILLW : C3_SPILLW, s0 = pv && pv[st] == g ? 0 : 1, s1 = nx && nx[st] == g ? 0 : 1; float a[3], b[3], cc[3], d[3], uv[8];
        if (tex[st] != g || (c->mergeMask >> st & 1) || r0->mat[st] == M_ROAD || fabs(r0->u[9] - r0->u[5]) < 400 || fabs(r1->u[9] - r1->u[5]) < 400 || fabs(r0->h[e]) > 20 || fabs(r1->h[e]) > 20) { static int lg = -1; if (lg < 0) lg = getenv("RR_SPILLLOG") != NULL; if (lg && k % 10 == 0) LOG("nospill k %d sd %d tex %d g %d mm %x mat %d %d w %.0f h %.0f", k, sd, tex[st], g, c->mergeMask, r0->mat[st], r0->mat[sd ? 8 : 5], r0->u[9] - r0->u[5], r0->h[e]); continue; }
        {   static const double w[4] = { 0, 40, 105, C3_SPILLW }, z[4] = { 1, 0.32, 0, 0 }; int q; double sg = sd ? -1 : 1; (void)in;   /* (k_c3RollW's curve) */
            for (q = 0; q < 3; q++) { double q0 = w[q] / C3_SPILLW, q1 = w[q + 1] / C3_SPILLW;
                C3_Point(c, k, r0->u[e] + sg * w[q], -c->roll[sd][0] * z[q] + C3_BLIFT, a); C3_Point(c, k, r0->u[e] + sg * w[q + 1], -c->roll[sd][0] * z[q + 1] + C3_BLIFT, b);
                C3_Point(c, k + 1, r1->u[e] + sg * w[q + 1], -c->roll[sd][1] * z[q + 1] + C3_BLIFT, cc); C3_Point(c, k + 1, r1->u[e] + sg * w[q], -c->roll[sd][1] * z[q] + C3_BLIFT, d);
                uv[0] = (float)(3072 + q0 + s0); uv[2] = (float)(3072 + q1 + s0); uv[4] = (float)(3072 + q1 + s1); uv[6] = (float)(3072 + q0 + s1); uv[1] = uv[3] = 0; uv[5] = uv[7] = 1;
                if (sd) { float u2[8]; u2[0] = uv[2]; u2[2] = uv[0]; u2[4] = uv[6]; u2[6] = uv[4]; u2[1] = u2[3] = 0; u2[5] = u2[7] = 1; C3_QuadTint(c, b, a, d, cc, 0xffffffffu, ra->gravelTex - 1, u2, 0xffffffffu); }
                else C3_QuadTint(c, a, b, cc, d, 0xffffffffu, ra->gravelTex - 1, uv, 0xffffffffu); } }
        C3_Mark(c, m0, 0xef); } }
#define C3_SPILLG 170.0
static void C3_GravelSides(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const int *tex, const int *tex0, const int *pv, const int *nx, const RxAssets *ra)   /* the same loose gravel over whatever ground lies beside it
                                                                     (user 2026-12-27 "make the gravel spill over to touching textures"): from 80 in on the gravel - over the other's torn edge - to C3_SPILLG out; not onto water, a bridge, a footpath or a steep face */
{   static int off = -1; int b, g; if (off < 0) off = getenv("RR_NOSPILL") != NULL;
    if (off || c->noGround || !ra || !ra->gravelTex || ra->nground <= C3_GGRAVEL) return;
    g = ra->ground0 + C3_GGRAVEL;
    for (b = 1; b < C3_NP - 1; b++) { int gi, o, pg, po, e, up, ok = 1, m0 = c->nv; float P[2][3][3], u[2][3]; const C3Row *R[2]; R[0] = r0; R[1] = r1;   /* (b: the row point between strips b - 1 and b) */
        if (tex[b] == g && tex[b - 1] != g) gi = b, o = b - 1; else if (tex[b - 1] == g && tex[b] != g) gi = b - 1, o = b; else continue;
        if (tex[o] < 0 || !C3_IsGround(r0->mat[gi]) || !C3_IsGround(r0->mat[o]) || ((c->mergeMask >> gi | c->mergeMask >> o) & 1) || o == c->darkStrip || gi == c->darkStrip || C3_IsPitTex(ra, tex[o]) || C3_IsBridgeTex(ra, tex[o]) || C3_NoBlendTex(ra, tex[o])) continue;
        up = gi == b; pg = up ? b + 1 : b - 1; po = up ? b - 1 : b + 1;
        for (e = 0; e < 2 && ok; e++) { double ug = R[e]->u[pg] - R[e]->u[b], hg = R[e]->h[pg] - R[e]->h[b], uo = R[e]->u[po] - R[e]->u[b], ho = R[e]->h[po] - R[e]->h[b], wg = 80, wo = C3_SPILLG, ag = fabs(ug), ao = fabs(uo), s = 0; int j;
            if (ag < 20 || ao < 20 || fabs(ho) > 0.6 * ao || fabs(hg) > 0.6 * ag) { ok = 0; break; }
            if (wg > 0.5 * ag) wg = 0.5 * ag; if (wo > 0.85 * ao) wo = 0.85 * ao;
            if (tex[gi] == tex0[gi]) { const int *q = e ? nx : pv; if (q && q[gi] != g) s = 1; }   /* (thinning out to where the gravel ends) */
            C3_BPoint(c, k + e, R[e]->u[b] + ug * wg / ag, R[e]->h[b] + hg * wg / ag, ug, hg, P[e][0]); C3_BPoint(c, k + e, R[e]->u[b], R[e]->h[b], uo, ho, P[e][1]); C3_BPoint(c, k + e, R[e]->u[b] + uo * wo / ao, R[e]->h[b] + ho * wo / ao, uo, ho, P[e][2]);
            for (j = 0; j < 3; j++) P[e][j][1] += (float)C3_BLIFT;
            u[e][0] = (float)(3072 - wg / C3_SPILLG + s); u[e][1] = (float)(3072 + s); u[e][2] = (float)(3072 + wo / ao * ao / C3_SPILLG + s); if (wo < C3_SPILLG) u[e][2] = (float)(3073 + s); }
        if (!ok) continue;
        for (e = 0; e < 2; e++) { float uv[8]; int l = up ? e + 1 : e, r = up ? e : e + 1;   /* (left point first, as a row runs) */
            uv[0] = u[0][l]; uv[2] = u[0][r]; uv[4] = u[1][r]; uv[6] = u[1][l]; uv[1] = uv[3] = 0; uv[5] = uv[7] = 1; C3_QuadTint(c, P[0][l], P[0][r], P[1][r], P[1][l], 0xffffffffu, ra->gravelTex - 1, uv, 0xffffffffu); }
        C3_Mark(c, m0, 0xef); } }
static void C3_RoadRoll(C3Course *c, int k, int h, const RoadSection *s0, double o0, const RoadSection *s1, double o1, C3Row *r0, C3Row *r1, const int *tex, const RxAssets *ra)   /* c->roll, and the rows' road edges down
                                                                     with it: where the piece on both sides of an end has GRAVEL by the road - none at a fork's inner side, nor where the road splits or joins (FORKS.md: both roads); RR_NOROLL=1 none */
{   static int off = -1; int sd, e, v, g; memset(c->roll, 0, sizeof c->roll); if (off < 0) off = getenv("RR_NOROLL") != NULL;
    if (off || !ra || !ra->gravelTex || ra->nground <= C3_GGRAVEL || s0->kind == SEC_OPEN || k < 1 || k + 1 >= c->n) return;
    g = ra->ground0 + C3_GGRAVEL;
    for (sd = 0; sd < 2; sd++) { int st = sd ? 9 : 4, p = sd ? 9 : 5; if (tex[st] != g || (c->piece[k].layout == 2 && C3_InnerSide(c, k, h) == sd)) continue;
        for (e = 0; e < 2; e++) { int k2 = e ? k + 1 : k - 1, h2 = h && c->piece[k2].layout == 2, tq[C3_NP - 1]; const RoadSection *s2 = h2 ? &c->piece[k2].halfB : &c->piece[k2].halfA, *se = e ? s1 : s0; C3Row *r = e ? r1 : r0; double oe = e ? o1 : o0, el;
            if ((c->piece[k2].layout == 2) != (c->piece[k].layout == 2) || s2->kind == SEC_OPEN || s2->kind == SEC_WALL_SPLIT || s0->kind == SEC_WALL_SPLIT) continue;
            C3_PieceTex(ra, s2, k2, h2, tq); if (tq[st] != g) continue;
            el = sd ? (se->laneEdgeR < se->edgeR ? se->laneEdgeR : se->edgeR) : (se->laneEdgeL > se->edgeL ? se->laneEdgeL : se->edgeL);
            if (fabs(el + oe - r->u[p]) > 1 || fabs(r->h[p]) > 1) continue;   /* (the lanes end at the row's road edge, level) */
            v = 1; c->roll[sd][e] = (float)(v * C3_ROLLH); { int p2 = sd ? 8 : 6; if (fabs(r->u[p2] - r->u[p]) < 2 && fabs(r->h[p2] - r->h[p]) < 1) r->h[p2] -= (float)C3_ROLLH; r->h[p] -= (float)C3_ROLLH; } } } }
static void C3_LakeBank(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int *tex, const RxAssets *ra)   /* the Sierra's lake (user 2026-12-27, the bank across the water at 2540: a brown wall - the
                                                                     forest floor's picture on a drop of 2500 - with a cut-out strip of beach sand at its foot): the steep bank a rock face (CLIFF: C3_CliffRock, no torn edges), the shore below it
                                                                     GRAVEL, its stones; RR_OLDBANK=1 as before */
{   static int old = -1; int i, j; if (old < 0) old = getenv("RR_OLDBANK") != NULL;
    if (old || g_c3GroundTrack != 2 || !ra || !ra->cliffTex || ra->nground <= C3_GBEACH) return;
    for (i = 0; i < C3_NP - 1; i++) { int g = tex[i] - ra->ground0; double d0 = fabs(r0->h[i + 1] - r0->h[i]), d1 = fabs(r1->h[i + 1] - r1->h[i]), w0 = fabs(r0->u[i + 1] - r0->u[i]), w1 = fabs(r1->u[i + 1] - r1->u[i]);
        if (i == 4 || i == 9 || (g != C3_GDUFF && g != C3_GBEACH && g != C3_GSCREE)) continue;
        if (d0 > 600 && d1 > 600 && d0 > 1.2 * w0 && d1 > 1.2 * w1) { tex[i] = ra->ground0 + C3_GCLIFF; continue; }
        if (g == C3_GDUFF || d0 > 0.3 * w0 || d1 > 0.3 * w1 || r0->h[i] > -600 || r1->h[i] > -600) continue;
        j = i < C3_NP / 2 ? i - 1 : i + 1; if (g == C3_GSCREE && (j < 0 || j >= C3_NP - 1 || tex[j] != ra->ground0 + C3_GWATER)) continue;
        tex[i] = ra->ground0 + C3_GGRAVEL; C3_RockFloor(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1], 0, ra->rockTex); }
    if (!getenv("RR_OLDLEDGE")) for (j = 0; j < 2; j++) { int b, e = j ? 10 : 3, st = j ? 1 : -1;   /* the ledge over it: from the shoulder out to the bank */
        for (b = e; b > 0 && b < C3_NP - 2 && tex[b] == ra->ground0 + C3_GDUFF; b += st) ;
        if (b == e || b < 0 || b >= C3_NP - 1 || tex[b] != ra->ground0 + C3_GCLIFF || r0->h[j ? b + 1 : b] > r0->h[j ? b : b + 1] - 600) continue;
        for (i = e; i != b; i += st) { int in = j ? i : i + 1, out = j ? i + 1 : i; tex[i] = ra->ground0 + C3_GGRAVEL; C3_RockLedge(c, k, r0->u[in], r0->u[out], r0->h[in], r0->h[out], r1->u[in], r1->u[out], r1->h[in], r1->h[out], ra); } } }
static void C3_CkBlock(C3Course *c, double p, double x, double y, double r, double hy, double an, int kd, double ofs, const double col[3], int tex)   /* one of cliff_rocks.h's blocks, its foot at (p, x, y), r its half width, hy its height's scale */
{   int a, v, q; double ca = cos(an), sa = sin(an);
    for (a = 0; a < k_c3CkRockN[kd]; a++) { const short (*T)[4] = k_c3CkRock[kd][a]; float P[3][3]; double e1[3], e2[3], nn[3], l; int ax;
        for (q = 0; q < 3; q++) { e1[q] = T[1][q] - T[0][q]; e2[q] = T[2][q] - T[0][q]; }
        nn[0] = e1[1] * e2[2] - e1[2] * e2[1]; nn[1] = e1[2] * e2[0] - e1[0] * e2[2]; nn[2] = e1[0] * e2[1] - e1[1] * e2[0]; l = sqrt(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]); if (l < 1) continue;
        for (q = 0; q < 3; q++) nn[q] = fabs(nn[q] / l); ax = nn[1] > 0.6 ? 1 : nn[0] > nn[2] ? 0 : 2;
        for (v = 0; v < 3; v++) { double lx = T[v][0] * 0.001 * r, lz = T[v][2] * 0.001 * r; C3_Point(c, p + (lx * sa + lz * ca) / c->L, x + lx * ca - lz * sa, y + T[v][1] * 0.001 * r * hy, P[v]); }
        for (v = 0; v < 3; v++) { double b = T[v][3] / 255.0 * (0.74 + 0.30 * nn[1]) * 1.05; unsigned o = 0xfc000000u; C3Vert *V; int m0 = c->nv;
            for (q = 0; q < 3; q++) { double z = 255 * b * col[q]; o |= (unsigned)(z > 255 ? 255 : z) << (q * 8); }
            C3_Push(c, P[v], o); if (c->nv == m0) return;
            V = &c->v[c->nv - 1]; V->tex = (float)tex; V->u = (float)(64 + ofs + T[v][ax == 0 ? 2 : 0] * 0.001 * r / 520); V->v = (float)(ofs * 3 - T[v][ax == 1 ? 2 : 1] * 0.001 * r / 520); } } }
static void C3_RockTuft(C3Course *c, double p, double x, double y, double ht, unsigned s, int dry)   /* a tuft of mountain grass out of a crack: thin blades leaning out of one foot */
{   int j, n = 8 + (int)((s >> 5) % 3);
    for (j = 0; j < n; j++) { double an, ln, w, h, cx, cz; float a[3], b[3], m0[3], m1[3], e[3]; unsigned lo, hi; int g;
        s = s * 1664525u + 1013904223u; an = (s >> 8) / 16777216.0 * 6.2831853; s = s * 1664525u + 1013904223u; h = ht * (0.55 + 0.45 * ((s >> 8) / 16777216.0)); ln = h * (0.18 + 0.55 * ((s >> 14) % 256) / 256.0); w = 3.4 + ht * 0.028;
        cx = cos(an); cz = sin(an); g = (int)((s >> 22) % 40);
        lo = dry ? 0xff000000u | (unsigned)(34 + g / 3) << 16 | (unsigned)(52 + g / 2) << 8 | (unsigned)(56 + g / 2) : 0xff000000u | (unsigned)(22 + g / 4) << 16 | (unsigned)(42 + g / 2) << 8 | (unsigned)(34 + g / 2);
        hi = dry ? 0xff000000u | (unsigned)(70 + g) << 16 | (unsigned)(102 + g) << 8 | (unsigned)(112 + g) : 0xff000000u | (unsigned)(38 + g / 2) << 16 | (unsigned)(76 + g) << 8 | (unsigned)(64 + g);
#define C3_TP(ln_, up_, wd_, out) C3_Point(c, p + ((ln_) * cz + (wd_) * cx) / c->L, x + (ln_) * cx - (wd_) * cz, y + (up_), out)
        C3_TP(2, -6, -w, a); C3_TP(2, -6, w, b); C3_TP(ln * 0.38, h * 0.62, -w * 0.7, m0); C3_TP(ln * 0.38, h * 0.62, w * 0.7, m1); C3_TP(ln, h, 0, e);
#undef C3_TP
        C3_Push(c, a, lo); C3_Push(c, b, lo); C3_Push(c, m1, hi); C3_Push(c, a, lo); C3_Push(c, m1, hi); C3_Push(c, m0, hi); C3_Push(c, m0, hi); C3_Push(c, m1, hi); C3_Push(c, e, hi); } }
static void C3_RockLedge(C3Course *c, int k, double u0, double u1, double h0, double h1, double v0, double v1, double g0, double g1, const RxAssets *ra)   /* the ledge between a Sierra road and its rock bank down to
                                                                     the lake (user 2026-12-27 "where the grass and dirt is maybe we can do the blender rocks / boulders to match the cliff face but have some random tuffs etc coming out of it"): u0 .. u1 out to the bank */
{   double w = fabs(u1 - u0), col[3]; int i, n, tex, fern = ra->ncab >= C3_NCABCODE ? ra->cab0 + C3C_FERN : -1; unsigned s = (unsigned)k * 3266489917u ^ (unsigned)(int)(u0 * 3.0) * 668265263u ^ 0x7f4a7c15u;
    if (c->noGround || w < 60) return;
    C3_CkColour(c, k, ra, ra->ground0 + C3_GCLIFF, col, &tex); s ^= s >> 15; s *= 2654435761u; s ^= s >> 13;
#define C3_LR (s = s * 1664525u + 1013904223u, (s >> 8) / 16777216.0)
    n = 2 + (int)(w / 90); if (n > 8) n = 8;   /* (sparing: the Sierra must stay under 16.7 million vertices) */
    for (i = 0; i < n; i++) { double f, pt, r = C3_LR, z = C3_LR, a0, a1, y0, y1, x, y, e, hy, an, room; int kd, m, nt;
        pt = C3_LR; f = C3_LR; f = i < 2 ? 0.55 + 0.4 * f : f;   /* (the big ones out along the bank's edge, smaller towards the road) */
        r = i == 0 ? 90 + 100 * r : i < 4 ? 50 + 60 * r : 22 + 34 * r; a0 = u0 + (v0 - u0) * pt; a1 = u1 + (v1 - u1) * pt; y0 = h0 + (g0 - h0) * pt; y1 = h1 + (g1 - h1) * pt; x = a0 + (a1 - a0) * f;
        room = fabs(x - a0) + 25; if (r > room) r = room;   /* (never over the shoulder) */
        if (r < 18) continue;
        y = y0 + (y1 - y0) * f - r * 0.14; hy = 0.7 + 0.55 * z; an = C3_LR * 6.2831853; e = C3_LR; kd = (int)(e * C3_NCKROCK) % C3_NCKROCK; if (r < 50) kd = 4 + (kd & 3);
        C3_CkBlock(c, k + pt, x, y, r, hy, an, kd, C3_LR, col, tex); if (r >= 60) C3_Obst(c, k + pt, x, r * 0.7);
        nt = r > 45 ? 1 + (C3_LR < 0.35) : C3_LR < 0.45;   /* tufts and a fern now and then by its foot */
        for (m = 0; m < nt; m++) { double t = C3_LR * 6.2831853, d = r * (0.72 + 0.25 * C3_LR), tx = x + d * cos(t), tp = k + pt + d * sin(t) / c->L, q = C3_LR; if ((int)floor(tp) != k || (tx - a0) * (a1 - a0) < 0 || (tx - a1) * (a0 - a1) < 0) continue;
            if (q < 0.22 && fern >= 0) { double ht = 45 + 45 * C3_LR; C3_Upright(c, tp, tx, y0 + (y1 - y0) * f, ht * 1.7, ht, t, fern, 0xe8000000u | 0x7c9c8cu); }
            else C3_RockTuft(c, tp, tx, y0 + (y1 - y0) * f, 38 + 50 * C3_LR, s, q > 0.62); } }
#undef C3_LR
}
static void C3_CkLog(const C3Course *c, int k, int i, const C3Row *r0, const C3Row *r1, const RxAssets *ra, int t, const char *what)   /* (test switch RR_CKLOG=1: the cliff faces built) */
{   static int on = -1; if (on < 0) on = getenv("RR_CKLOG") != NULL; if (on) { const float *m = C3_TexMean(ra, t); (void)r1; LOG("ck %s k %d i %d h %.0f..%.0f u %.0f..%.0f %.8s lv %d mean %.0f %.0f %.0f", what, k, i, r0->h[i], r0->h[i + 1], r0->u[i], r0->u[i + 1], ra->tex[t].name, C3_LevelOf(c, k), m ? m[0] : 0, m ? m[1] : 0, m ? m[2] : 0); } }
static void C3_Strip(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int kind, int skipWalk, const int *tex, unsigned ground, const RxAssets *ra)
{
    int i, kind0 = kind, tl[C3_NP - 1], rk[C3_NP - 1] = { 0 }, rocky[C3_NP - 1] = { 0 };
    memcpy(tl, tex, sizeof tl);
    if (ra && ra->nground > C3_GBEACH) for (i = 0; i < C3_NP - 1; i++) if (tex[i] == ra->ground0 + C3_GSCREE && i != 4 && i != 9) { int sd = i < C3_NP / 2 ? 0 : 1;   /* (scree by the sea: the
                                                                     beach's sand under its black boulders - user 2026-12-13 "change the colour of the sand back to the sand colour youve used for the beach") */
        if (C3_ExtSideHas(ra, k, c->obH, sd, C3_GSURF) || C3_ExtSideHas(ra, k, c->obH, sd, C3_GWATER)) { tl[i] = ra->ground0 + C3_GBEACH; rocky[i] = 1; } }
    if (ra && ra->nground > C3_GSCREE) for (i = 1; i < C3_NP - 2; i++) if (i != 4 && i != 9 && tex[i] >= 0 && tex[i] < ra->ntex   /* (bare sand by the sea - SAND, SANDW: no beach things
                                                                     on it - black basalt rocks across it: user, 2026-12-14 "any empty stretch of beach just put the textured black rocks there and
                                                                     fill it up"; its own sand under them) */
            && (!_stricmp(ra->tex[tex[i]].name, "SANDW") || !_stricmp(ra->tex[tex[i]].name, "SAND"))) { int sd = i < C3_NP / 2 ? 0 : 1;
        if (C3_ExtSideHas(ra, k, c->obH, sd, C3_GSURF) || C3_ExtSideHas(ra, k, c->obH, sd, C3_GWATER)) rocky[i] = 1; }   /* a hole's sides (user, 2026-11-19: "this texture here should be inherited from the neighbour"): a HOLE strip not lying wholly at the
                                     bottom - its end climbing out, the ground beside it - its neighbour's picture across (outwards, else inwards); only the floor black */
    for (i = 0; i < C3_NP - 1; i++) if (C3_IsHoleTex(ra, tex[i])
            && (r0->h[i] > C3_HOLEH + 1 || r0->h[i + 1] > C3_HOLEH + 1 || r1->h[i] > C3_HOLEH + 1 || r1->h[i + 1] > C3_HOLEH + 1)) {
        int o = i < C3_NP / 2 ? i - 1 : i + 1;
        if (o >= 0 && o < C3_NP - 1 && tex[o] >= 0 && !C3_IsPitTex(ra, tex[o])) tl[i] = tex[o]; else { int t = C3_NotPitTex(ra, tex, i); if (t >= 0) tl[i] = t; }   /* (between holes: the nearest ground) */
        if (tl[i] >= 0 && !C3_IsBridgeTex(ra, tl[i]) && !C3_TexBaked(ra, tl[i]) && ra->nground > C3_GCLIFF) { tl[i] = C3_HoleWallAt(ra, c, k, tex[i]); rk[i] = 1; } }   /* (user, 2026-11-19: rock - "replace this
                                                        texture is a suitable cliff texture ... only replace the texture where the texture can be blended": a bridge's face keeps its deck) */
    {   const int *texIn = tex; int sbOpen = ra && C3_SBPiece(ra, c, k);   /* (under a long bridge: open - no hole rim down from the deck's edges, the water under it: C3_SuspBridge -
                                                                     user, 2026-11-30 "make it so theres water under the bridge? so it doesnt just have a solid wall down below it") */
    tex = tl;
    for (i = 0; i < C3_NP - 1; i++) {
        float a[3], b[3], cc[3], d[3];
        if (sbOpen && texIn && C3_IsHoleTex(ra, texIn[i]) && (i == 3 || i == C3_NP - 5)) continue;
        kind = c->skOn ? c->skind[i < C3_NP / 2 ? 0 : 1] : kind0;   /* (each side its own kind) */
        if (r0->mat[i] == M_ROAD) continue;
        if (skipWalk && (r0->mat[i] == M_CURB || r0->mat[i] == M_WALK) && !(c->mergeMask >> i & 1)) continue;   /* (merge cells: road here, C3_Roadside draws no footpath there) */
        if (tex && tex[i] == -2) continue;   /* (nothing there) */
        C3_Point(c, k, r0->u[i], r0->h[i], a); C3_Point(c, k, r0->u[i + 1], r0->h[i + 1], b);
        C3_Point(c, k + 1, r1->u[i + 1], r1->h[i + 1], cc); C3_Point(c, k + 1, r1->u[i], r1->h[i], d);
        if (tex && C3_IsHoleTex(ra, tex[i])) { C3_Quad(c, a, b, cc, d, 0xff050505u); continue; }   /* (a hole's floor in the game: black - its sides took
                                                                                                                         their neighbour's picture above; any branch: the slopes' too) */
        if (tex && tex[i] >= 0) {
            /* u runs from the road outwards on both sides (the game mirrors the left side's strips: SANDL's white line lies on the road edge) */
            /* along the road C3_ALONG copies per segment (the game's terrain grain: one copy per segment looked stretched beside it); across
               one copy, or on a wide span (the hillside above a cliff, a far verge) as many as square texels give */
            int wall = kind >= SEC_WALL1 && kind <= SEC_WALL_SPLIT;
            double q0 = 1, q1 = 1; float uv[8], V = wall ? 1.0f : C3_ALONG;   /* walls: the face keeps one copy per segment (its strata) */
            if (wall && g_c3GroundTrack == 5 && fabs(r0->h[i + 1] - r0->h[i]) < 0.3 * fabs(r0->u[i + 1] - r0->u[i]) && !(r0->h[i] > 0 && r0->h[i] == r0->h[i + 1])) V = C3_ALONG;   /* (a flat strip
                                                                     by the road in a walled section - the Pacific Coast Highway's pebbled verge: the ground's grain, not the face's one copy a piece
                                                                     that drew its pebbles 10 times as long as wide; user note 2026-12-03 piece 3648) */
            if (ra && tex[i] < ra->ntex && ra->tex[tex[i]].w > 0 && ra->tex[tex[i]].h > 0) {
                double per = ra->tex[tex[i]].w * (c->L / V / ra->tex[tex[i]].h);
                if (wall && r0->h[i] > 0 && r0->h[i] == r0->h[i + 1]) per = C3_TOP;   /* a cliff's top: tiles of 1000 units across, one per segment along (rr_NearWallDraw) */
                q0 = C3_Dist(a, b) / per; q1 = C3_Dist(d, cc) / per;
                if (q0 <= 1.5 && q1 <= 1.5 && !(g_c3GroundTrack == 5 && !wall && q0 < 0.75 && q1 < 0.75 && !C3_TexBaked(ra, tex[i]))) q0 = q1 = 1; }   /* (the Pacific Coast Highway: a narrow strip
                                                                     of an even picture - its pebbled verges, DARK1L - keeps its scale, part of a copy across, not one copy squeezed in: user note 2026-12-03
                                                                     piece 3648 "this texture is painful it looks stretched and terrible") */
            if (wall && ra && ra->nground > C3_GCLIFF && tex[i] == ra->ground0 + C3_GCLIFF && !(r0->h[i] > 0 && r0->h[i] == r0->h[i + 1])) rk[i] = 1;   /* (a wall's HD rock face: at the
                                                                     world's scale as the tunnel's - one copy a piece stretched it into squiggles up the face: user note 2026-11-30) */
            if (rk[i]) { q0 = C3_Dist(a, b) / C3_ROCKPER; q1 = C3_Dist(d, cc) / C3_ROCKPER; V = (float)(C3_Dist(a, d) / C3_ROCKPER); }   /* (a hole's side: rock as big as on its ends - user, 2026-11-19) */
            if (i < C3_NP / 2) { uv[0] = (float)q0; uv[1] = V; uv[2] = 0; uv[3] = V; uv[4] = 0; uv[5] = 0; uv[6] = (float)q1; uv[7] = 0; }
            else { uv[0] = 0; uv[1] = V; uv[2] = (float)q0; uv[3] = V; uv[4] = (float)q1; uv[5] = 0; uv[6] = 0; uv[7] = 0; }
            if (wall && g_c3GroundTrack == 5 && (i == C3_NP - 4 || i == 2) && tex[i] >= 0 && tex[i] == tex[i == 2 ? 3 : C3_NP - 5] && r0->h[i == 2 ? 2 : C3_NP - 3] < r0->h[i == 2 ? 3 : C3_NP - 4] - 1
                && !getenv("RR_DROPLINE")) {   /* (the Pacific Coast Highway's drop to the sea, its gentle top in the verge's picture (C3_Build): that picture begins with the road's edge
                                                  stripe - a second stripe out on the ground, user note 2026-12-06 piece 2228 "weird line markings here on the verge?".  The copy starts
                                                  C3_DROPSKIP of a copy in; test switch RR_DROPLINE=1: as before) */
                float i0 = (float)C3_DROPSKIP, o0 = (float)(C3_DROPSKIP + (q0 < 1 ? q0 : 1) * (C3_DROPEND - C3_DROPSKIP)), o1 = (float)(C3_DROPSKIP + (q1 < 1 ? q1 : 1) * (C3_DROPEND - C3_DROPSKIP));
                                                                  /* (within one copy: past the stripe, and short of the copy's far edge - filtered across it, the next copy's stripe showed as a
                                                                     seam; a top wider than a copy (q > 1) ran past it into the next copy's stripe - a pale line out on the dirt, 2228 user 2026-12-07) */
                if (i < C3_NP / 2) { uv[2] = i0; uv[4] = i0; uv[0] = o0; uv[6] = o1; }
                else { uv[0] = i0; uv[6] = i0; uv[2] = o0; uv[4] = o1; } }
            if (wall && g_c3GroundTrack == 5 && (i == C3_NP - 5 || i == 3) && tex[i] >= 0 && tex[i] == tex[i == 3 ? 2 : C3_NP - 4] && !getenv("RR_DROPLINE")) {   /* (the verge
                                                                     before such a top: one copy across, short of its far edge - tiled, the next copy's stripe ran along it) */
                if (i < C3_NP / 2) { uv[0] = uv[6] = (float)C3_DROPEND; uv[2] = uv[4] = 0.035f; } else { uv[2] = uv[4] = (float)C3_DROPEND; uv[0] = uv[6] = 0.035f; } }   /* (its road edge 0.035 of
                                                                     a copy in: the white stripe (0 .. 0.0625 of SANDL) about half as wide - one copy stretched over the verge made it ~3 times the
                                                                     road's own edge lines, user note 2026-12-08 piece 619 "slim this white right line abit... seems unusually wide") */
            int pcl = ra && ra->nground > C3_GCLIFF && (tex[i] == ra->ground0 + C3_GCLIFF || (ra->cliffTex && ra->nground > C3_GSEACLIFF && tex[i] == ra->ground0 + C3_GSEACLIFF)) && fabs(r0->h[i + 1] - r0->h[i]) > 300 && fabs(r1->h[i + 1] - r1->h[i]) > 300
                && fabs(r0->h[i + 1] - r0->h[i]) > fabs(r0->u[i + 1] - r0->u[i]) * 0.8;   /* (a painted CLIFF's face: jagged rock as the original's walls - user, 2026-11-29 "more jagged") */
            if (pcl || (wall && (r0->h[i] == 0) != (r0->h[i + 1] == 0) && r0->h[i] >= 0 && r0->h[i + 1] >= 0 && (r0->h[i] > 300 || r0->h[i + 1] > 300))) {
                /* a cliff face: bands up the face, ledges and recesses pushed back into the rock (never towards the road), the same per piece edge on both
                   sides of it (a function of the piece and the height) - the fixed sun (C3_Shade) shades each facet; vertex alpha 252: rock (render3d.h) */
                if (ra && ra->cliffTex) { C3_CkLog(c, k, i, r0, r1, ra, tex[i], pcl ? "painted" : "wall"); C3_CliffRock(c, k, r0, r1, i, ra, tex[i], kind != SEC_WALL_SPLIT); continue; }
                int j, NS = 6, cl, NC = 1; float p0[2][3], p1[2][3], u2[8];   /* (broad facets: the fine ones - 4 columns, 9 bands, small jags - looked squiggly and opened gaps: user notes 2026-11-30) */   /* (NC columns along the piece, NS bands up: more jagged - user, 2026-11-29 "those cliffs look very plain,
                                                                     they should be better textured and also more jagged") */
                for (cl = 0; cl < NC; cl++) for (j = 0; j < NS; j++) {
                    int e; double ta = (double)cl / NC, tb = (double)(cl + 1) / NC; unsigned hs, tn; float g;
                    for (e = 0; e < 2; e++) {   /* band edge j + e on the column's two ends (piece positions k + ta, k + tb) */
                        int rr; for (rr = 0; rr < 2; rr++) {
                            double t = rr ? tb : ta, kk = k + t; int ft = r0->h[i] <= r0->h[i + 1] ? i : i + 1, tp = ft == i ? i + 1 : i;
                            double uf = r0->u[ft] + (r1->u[ft] - r0->u[ft]) * t, ut = r0->u[tp] + (r1->u[tp] - r0->u[tp]) * t, hf = r0->h[ft] + (r1->h[ft] - r0->h[ft]) * t, ht = r0->h[tp] + (r1->h[tp] - r0->h[tp]) * t - hf;
                            double f = (double)(j + e) / NS, H = hf + ht * f, sgn = uf >= 0 ? 1.0 : -1.0, n, dsp, jt;
                            n = 0.5 * sin(kk * 0.83 + f * 5.3 + sgn) + 0.3 * sin(kk * 2.11 + f * 13.7 + 0.7) + 0.2 * sin(kk * 0.29 + f * 2.3 + 2.1);
                            jt = 0;   /* (fine jags: buttresses, cracks, overhangs - along the road and up) */
                            dsp = sgn * sin(3.14159265 * f) * (0.12 + 0.28 * (0.5 + 0.5 * n) + 0.10 * jt) * ht;   /* (outwards, ~5 .. 50 % of the face's height) */
                            if (e && j == NS - 1) H += ht * 0.08 * (0.5 + 0.5 * sin(kk * 5.7 + 0.4));   /* (a ragged top edge) */
                            C3_Point(c, kk, uf + (ut - uf) * f + dsp, H, rr ? p1[e] : p0[e]); } }
                    {   /* texture across: from the foot's end to the top's end of this strip's uv; along: the column's share */
                        int footA = r0->h[i] <= r0->h[i + 1]; float fa = (float)j / NS, fb = (float)(j + 1) / NS, ua0, ub0, ua1, ub1, va = (float)(V * (1 - ta)), vb = (float)(V * (1 - tb));
                        float uFootRow0 = footA ? uv[0] : uv[2], uTopRow0 = footA ? uv[2] : uv[0], uFootRow1 = footA ? uv[6] : uv[4], uTopRow1 = footA ? uv[4] : uv[6];
                        float uF0 = uFootRow0 + (uFootRow1 - uFootRow0) * (float)ta, uT0 = uTopRow0 + (uTopRow1 - uTopRow0) * (float)ta, uF1 = uFootRow0 + (uFootRow1 - uFootRow0) * (float)tb, uT1 = uTopRow0 + (uTopRow1 - uTopRow0) * (float)tb;
                        ua0 = uF0 + (uT0 - uF0) * fa; ub0 = uF0 + (uT0 - uF0) * fb; ua1 = uF1 + (uT1 - uF1) * fa; ub1 = uF1 + (uT1 - uF1) * fb;
                        u2[0] = ua0; u2[1] = va; u2[2] = ub0; u2[3] = va; u2[4] = ub1; u2[5] = vb; u2[6] = ua1; u2[7] = vb; }
                    hs = (unsigned)(k * NC + cl) * 2654435761u ^ (unsigned)j * 0x9e3779b9u ^ (unsigned)i * 40503u; hs ^= hs >> 15; hs *= 2246822519u; hs ^= hs >> 13;
                    g = 0.72f + 0.30f * ((hs >> 8) % 1000) / 1000.0f; if (j == NS - 1) g *= 0.9f;   /* (each facet its own shade - weathered, streaked rock, not one flat picture) */
                    tn = (unsigned)(g * (i == c->darkStrip ? 138 : 255)); if (tn > 255) tn = 255;
                    if (C3_RedRock(c, k)) C3_QuadTint(c, p0[0], p0[1], p1[1], p1[0], 0xffffffffu, tex[i], u2, 0xfc000000u | (unsigned)(tn * 0.50f) << 16 | (unsigned)(tn * 0.66f) << 8 | tn);   /* (red rock: C3_RedRock) */
                    else C3_QuadTint(c, p0[0], p0[1], p1[1], p1[0], 0xffffffffu, tex[i], u2, 0xfc000000u | tn << 16 | (unsigned)(tn * 0.97f) << 8 | (unsigned)(tn * 0.93f)); }
                continue; }
            {   static int at = -2; if (at == -2) at = getenv("RR_STRIPAT") ? atoi(getenv("RR_STRIPAT")) : -1;   /* (test switch RR_STRIPAT=<piece>: what each strip across it wears) */
                if (at >= 0 && k >= at && k < at + 2 && ra) LOG("strip k %d i %d kind %d mat %d u %.0f..%.0f h %.0f tex %d %.8s %d x %d dirt %d dark %d", k, i, kind, r0->mat[i], r0->u[i], r0->u[i + 1], r0->h[i], tex[i], tex[i] >= 0 ? ra->tex[tex[i]].name : "-", tex[i] >= 0 ? ra->tex[tex[i]].w : 0, tex[i] >= 0 ? ra->tex[tex[i]].h : 0, C3_TexDirt(ra, tex[i]), c->darkStrip); }
            {   int m0 = c->nv, gq = -1, m = r0->mat[i], dirt =(m == M_TERRAIN || m == M_FAR || m == M_SLOPE || m == M_VERGE) && kind != SEC_OPEN && C3_TexDirt(ra, tex[i]);
                {   int sd = i < C3_NP / 2, sc = sd ? 4 - i : i - 9;   /* (past a sea cliff: the sea, flat at its level - C3_SeaCliffRow) */
                    if (sc >= 0 && sc <= 4 && ((r0->sm[!sd] | r1->sm[!sd]) >> sc & 1) && ra && ra->nground > C3_GWATER) { float wa[3], wb[3], wc[3], wd[3]; double l0 = r0->sm[!sd] ? r0->wl[!sd] : r1->wl[!sd], l1 = r1->sm[!sd] ? r1->wl[!sd] : l0;
                        C3_Point(c, k, r0->u[i], l0, wa); C3_Point(c, k, r0->u[i + 1], l0, wb); C3_Point(c, k + 1, r1->u[i + 1], l1, wc); C3_Point(c, k + 1, r1->u[i], l1, wd);
                        C3_QuadTint(c, wa, wb, wc, wd, 0xfd8a5a2au, ra->ground0 + C3_GWATER, uv, 0xfdffffffu); continue; } }
                if (C3_IsWaterTex(ra, tex[i]) && ra->nground > C3_GCLIFF && !getenv("RR_OLDWATERRAMP")) {   /* (the next row - or the last - is land up a hill: the water's sheet
                                                                     tilted up to it along the piece, a slab of water standing on the hill - note 2026-12-15 Peninsula 3548 "this is terrible transition change it to
                                                                     grass please and you cnat have water on the cliff edge or wall": the cell as ground as it lies - the marsh's grass, elsewhere rock) */
                    double w0 = r0->h[i] < r0->h[i + 1] ? r0->h[i] : r0->h[i + 1], w1 = r1->h[i] < r1->h[i + 1] ? r1->h[i] : r1->h[i + 1];
                    if (fabs(w1 - w0) > 150) { float ur[8]; int m1 = c->nv;
                        if (C3_Marsh(k) && ra->nground > C3_GSANDGRASS) { ur[0] = 0; ur[1] = 1; ur[2] = (float)(C3_Dist(a, b) / 700); ur[3] = 1; ur[4] = ur[2]; ur[5] = 0; ur[6] = 0; ur[7] = 0;
                            C3_QuadTint(c, a, b, cc, d, 0xff5ab04au, ra->ground0 + C3_C3MARSHLAND(ra), ur, 0xff4a9a3cu); continue; }
                        ur[0] = 0; ur[1] = (float)(C3_Dist(a, d) / C3_ROCKPER); ur[2] = (float)(C3_Dist(a, b) / C3_ROCKPER); ur[3] = ur[1]; ur[4] = (float)(C3_Dist(d, cc) / C3_ROCKPER); ur[5] = 0; ur[6] = 0; ur[7] = 0;
                        C3_QuadTint(c, a, b, cc, d, 0xffffffffu, ra->ground0 + C3_GCLIFF, ur, 0xffffffffu); C3_Mark(c, m1, 0xfc); continue; } }
                if (C3_IsWaterTex(ra, tex[i]) && ra->nground > C3_GCLIFF && (fabs(r0->h[i + 1] - r0->h[i]) > fabs(r0->u[i + 1] - r0->u[i]) * 0.8 || fabs(r1->h[i + 1] - r1->h[i]) > fabs(r1->u[i + 1] - r1->u[i]) * 0.8)) {
                    float ur[8]; int m1 = c->nv;   /* (painted water standing steep - the bank of a lake rising to the ground beyond: rock, not water - user note 2026-11-27 "it kinda looks like a weird
                                                      water effect the side wall should be a cliff") */
                    ur[0] = 0; ur[1] = (float)(C3_Dist(a, d) / C3_ROCKPER); ur[2] = (float)(C3_Dist(a, b) / C3_ROCKPER); ur[3] = ur[1]; ur[4] = (float)(C3_Dist(d, cc) / C3_ROCKPER); ur[5] = 0; ur[6] = 0; ur[7] = 0;
                    C3_QuadTint(c, a, b, cc, d, 0xffffffffu, ra->ground0 + C3_GCLIFF, ur, 0xffffffffu); C3_Mark(c, m1, 0xfc); continue; }
                if (C3_IsWaterTex(ra, tex[i]) && !getenv("RR_WATERSLOPE") && (fabs(r0->h[i + 1] - r0->h[i]) > 30 || fabs(r1->h[i + 1] - r1->h[i]) > 30)) {
                    /* (painted water on a sloping cell - flat at the cell's lower edge, not tilted up: user note 2026-12-06 piece 1690 "this water is too high it needs to go down water
                       cant be a hill"; the higher edge, unless it is the side's last point - C3_Skirt lowers the water's skirt the same way - gets a bank of rock down to it;
                       test switch RR_WATERSLOPE=1: as it lies) */
                    double w0 = r0->h[i] < r0->h[i + 1] ? r0->h[i] : r0->h[i + 1], w1 = r1->h[i] < r1->h[i + 1] ? r1->h[i] : r1->h[i + 1]; float wa[3], wb[3], wc[3], wd[3]; int ed;
                    C3_Point(c, k, r0->u[i], w0, wa); C3_Point(c, k, r0->u[i + 1], w0, wb); C3_Point(c, k + 1, r1->u[i + 1], w1, wc); C3_Point(c, k + 1, r1->u[i], w1, wd);
                    if (C3_Marsh(k)) { C3_QuadTint(c, wa, wb, wc, wd, C3_MARSHW, tex[i], uv, C3_MARSHT); C3_MarshIslands(c, k, r0->u[i], r0->u[i + 1], w0, r1->u[i], r1->u[i + 1], w1, ra); }
                    else
                    C3_QuadTint(c, wa, wb, wc, wd, 0xfd8a5a2au, tex[i], uv, 0xfdffffffu);
                    for (ed = i; ed <= i + 1; ed++) if (ed > 0 && ed < C3_NP - 1 && (r0->h[ed] > w0 + 5 || r1->h[ed] > w1 + 5) && ra->nground > C3_GCLIFF) { float ba[3], bb[3], bc[3], bd[3], ur[8]; int m1 = c->nv;
                        C3_Point(c, k, r0->u[ed], w0, ba); C3_Point(c, k + 1, r1->u[ed], w1, bb); C3_Point(c, k + 1, r1->u[ed], r1->h[ed], bc); C3_Point(c, k, r0->u[ed], r0->h[ed], bd);
                        ur[0] = 0; ur[1] = 0; ur[2] = (float)(C3_Dist(ba, bb) / C3_ROCKPER); ur[3] = 0; ur[4] = ur[2]; ur[5] = (float)(C3_Dist(bb, bc) / C3_ROCKPER); ur[6] = 0; ur[7] = (float)(C3_Dist(ba, bd) / C3_ROCKPER);
                        C3_QuadTint(c, ba, bb, bc, bd, 0xffffffffu, ra->ground0 + C3_GCLIFF, ur, 0xffffffffu); C3_QuadTint(c, bb, ba, bd, bc, 0xffffffffu, ra->ground0 + C3_GCLIFF, ur, 0xffffffffu); C3_Mark(c, m1, 0xfc); }
                    continue; }
                if (C3_IsWaterTex(ra, tex[i]) && C3_Marsh(k)) { C3_QuadTint(c, a, b, cc, d, C3_MARSHW, tex[i], uv, C3_MARSHT);   /* (flat marsh water too - the road widened, 2026-12-15: its cells lie level) */
                    C3_MarshIslands(c, k, r0->u[i], r0->u[i + 1], (r0->h[i] + r0->h[i + 1]) * 0.5, r1->u[i], r1->u[i + 1], (r1->h[i] + r1->h[i + 1]) * 0.5, ra); continue; }
                if (C3_IsWaterTex(ra, tex[i])) { C3_QuadTint(c, a, b, cc, d, 0xfd8a5a2au, tex[i], uv, 0xfdffffffu); continue; }
                if (C3_IsHoleTex(ra, tex[i])) { C3_QuadTint(c, a, b, cc, d, 0xff000000u, tex[i], uv, 0xff000000u); continue; }
                if (ra && ra->nground > C3_GDUNES && tex[i] == ra->ground0 + C3_GDUNES) { C3_Dunes(c, k, i, r0, r1, tex[i], uv, ra); continue; }   /* (dunes in the game) */   /* (a hole's floor in the game: black, not its stripes) */   /* (painted water: the sea's shading, as it lies) */
                if (c->mergeMask >> i & 1) {   /* (road surface beside a split street's lanes where the roads meet: as a lane - its picture 250 across, one along the piece, the road's
                                                     colour; as ground it came stretched and shaded, a dark wedge beside the lanes - user note 2026-12-14 City 3262) */
                    float ul[8]; int tw = ra && ra->global[18] >= 0 ? ra->global[18] : tex[i];   /* (the lanes' own WHITE picture - the PLAIN one is purpler - its middle, clear of its line) */
                    ul[0] = 0.3f; ul[1] = 1; ul[2] = 0.7f; ul[3] = 1; ul[4] = 0.7f; ul[5] = 0; ul[6] = 0.3f; ul[7] = 0;
                    if (getenv("RR_TESTMERGERED")) { if (*getenv("RR_TESTMERGERED") != '2') C3_Quad(c, a, b, cc, d, 0xff0000ffu); continue; }   /* (test: red; 2 = not drawn) */
                    C3_QuadT(c, a, b, cc, d, C3_Colour(M_ROAD, 0, k), tw, ul); continue; }
                if (ra && ra->cliffTex && fabs(r0->h[i + 1] - r0->h[i]) > 300 && fabs(r1->h[i + 1] - r1->h[i]) > 300 && C3_ScreeFace(ra, tex[i], r0, r1, i)) { C3_CkLog(c, k, i, r0, r1, ra, ra->ground0 + C3_GCLIFF, "scree"); C3_CliffRock(c, k, r0, r1, i, ra, ra->ground0 + C3_GCLIFF, 0); continue; }
                if (C3_ScreeFace(ra, tex[i], r0, r1, i)) { C3_QuadTint(c, a, b, cc, d, 0xffffffffu, ra->ground0 + C3_GCLIFF, uv, 0xffffffffu); C3_Mark(c, m0, 0xfc); continue; }   /* (the Sierra's steep
                                                                     SCREE: a rock face - C3_ScreeFace) */
                C3_QuadTint(c, a, b, cc, d, 0xffffffffu, tex[i], uv, i == c->darkStrip ? 0xff8a8a8au : 0xffffffffu); gq = c->nv - 6;
                if (ra && ra->nground > C3_GCLIFF && (tex[i] == ra->ground0 + C3_GCLIFF || (ra->nground > C3_GSEACLIFF && tex[i] == ra->ground0 + C3_GSEACLIFF)) && (fabs(r0->h[i + 1] - r0->h[i]) > fabs(r0->u[i + 1] - r0->u[i]) * 0.8 || fabs(r1->h[i + 1] - r1->h[i]) > fabs(r1->u[i + 1] - r1->u[i]) * 0.8))
                    C3_Mark(c, m0, 0xfc);   /* (a cliff's face: rock - render3d.h vertex alpha 252, strata) */
                if (ra && tex[i] >= ra->ground0 && tex[i] < ra->ground0 + ra->nground && tex[i] - ra->ground0 < 48 && ra->groundTree[tex[i] - ra->ground0] && tex[i] - ra->ground0 != C3_GTLIGHTS   /* (REDWOOD, FOREST, SHRUB: their trees - TLIGHTS's picture is the post's: C3_JunctionPost) */
                    && (tex[i] - ra->ground0 < 4 || tex[i] - ra->ground0 == C3_GPALMS || (i != 0 && i != C3_NP - 2))) { const RxTex *tt = &ra->tex[ra->groundTree[tex[i] - ra->ground0] - 1];   /*  FOREST's, SHRUB's not on P3: their wall there) */
                    C3_GroundTrees(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1], ra->groundTree[tex[i] - ra->ground0] - 1, tex[i] - ra->ground0, tt->h > 0 ? (double)tt->w / tt->h : 0.25);
                    if (tex[i] == ra->ground0 && i != 0 && i != C3_NP - 2) C3_RedwoodFloor(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1], ra->rockTex); }   /* (REDWOOD: boulders, stumps, stones) */
                if (ra && (i == 0 || i == C3_NP - 2) && tex[i] >= ra->ground0 && tex[i] < ra->ground0 + ra->nground && tex[i] - ra->ground0 < 4 && ra->groundHedge[tex[i] - ra->ground0])   /* (REDWOOD beyond P2: its hedge) */
                {   int ht = ra->groundHedge[tex[i] - ra->ground0] - 1;
                    if (C3_SnowTop(k) && ra->hedgeSnowTex[tex[i] - ra->ground0]) ht = ra->hedgeSnowTex[tex[i] - ra->ground0] - 1;   /* (snow on the giants' tops up high - user note 2026-12-15 at 3053) */
                    /* (a square picture - REDWOOD's wall of giants: tall, like FOREST's wall - user, 2026-11-22 note: "the redwood wall
                                                                             has to be tall redwood trees ... the backdrop is just redwood trees"; a hedge strip: the hedge) */
                    if (ra->tex[ht].w == ra->tex[ht].h) C3_Shrub(c, k, i, r0, r1, ht, C3_REDWOODH, 1.0, 0, C3_FORESTOUT); else C3_GroundHedge(c, k, i, r0, r1, ht); }
                if (ra && ra->nground > C3_GDUFF && tex[i] == ra->ground0 + C3_GDUFF && i != 0 && i != C3_NP - 2 && i != 4 && i != 9 && !C3_StripUnderBld(c, ra, k, i))
                    C3_DuffFloor(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1], ra, C3_DuffYard(c, ra, k, i));   /* (REDWOOD DUFF: ferns, logs, rocks - not on the verge, not under buildings) */
                if (ra && (i == 4 || i == 9) && tex[i] >= ra->ground0 && tex[i] < ra->ground0 + ra->nground && !C3_StripUnderBld(c, ra, k, i)) { int gp = tex[i] - ra->ground0;   /* (a footpath's things) */
                    if (ra->ext && gp != C3_GCONCRETE && gp != C3_GBRIDGE && gp != C3_GSIDEST && gp != C3_GTLIGHTS && gp != C3_GSTOP && !C3_IsPitTex(ra, tex[i]) && r0->mat[i] != M_WALK && r0->mat[i] != M_CURB) {
                        int o = i == 4 ? 4 : 10, n = i == 4 ? 5 : 9, sd2 = i == 4 ? 0 : 1, path = gp == 9 || gp == 23 || gp == 24 || gp == 25 || gp == 26;
                        C3_VergeProps(c, k, i == 4, r0->u[n], r0->u[o], r0->h[n], r0->h[o], r1->u[n], r1->u[o], r1->h[n], r1->h[o], path, C3_ExtSideHas(ra, k, c->obH, sd2, 28), gp == 9 && (C3_ExtSideHas(ra, k, c->obH, sd2, C3_GBEACH) || C3_ExtSideHas(ra, k, c->obH, sd2, C3_GSURF)), ra); }
                    else if (ra->ext && gp == C3_GCONCRETE && k < c->n) { int o = i == 4 ? 4 : 10, n = i == 4 ? 5 : 9, sd2 = i == 4 ? 0 : 1; const RoadSection *sb = c->obH && c->piece[k].layout == 2 ? &c->piece[k].halfB : &c->piece[k].halfA;
                        if (C3_SideBld(ra, sb, k, c->obH, sd2)) C3_StreetProps(c, k, i == 4, r0->u[n], r0->u[o], r0->h[n], r1->u[n], r1->u[o], r1->h[n], C3_CabCode(ra, k, c->obH, sd2) >= 0); } }
                if (ra && ra->nground > C3_GBEACH && tex[i] == ra->ground0 + C3_GBEACH && !rocky[i] && i != 4 && i != 9 && !C3_StripUnderBld(c, ra, k, i) && C3_SeaSideNear(c, ra, k, i < C3_NP / 2 ? 0 : 1))
                    C3_BeachFloor(c, k, i < C3_NP / 2 ? 4 - i : i - 9, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1]);   /* (BEACH: umbrellas, towels, a lifeguard tower) */
                if (ra && ra->nground > C3_GSCREE && (tex[i] == ra->ground0 + C3_GSCREE || rocky[i]) && i != 0 && i != C3_NP - 2 && i != 4 && i != 9 && !C3_StripUnderBld(c, ra, k, i) && !C3_ScreeFace(ra, tex[i], r0, r1, i)) {
                    int sd3 = i < C3_NP / 2 ? 0 : 1, sea = C3_ExtSideHas(ra, k, c->obH, sd3, C3_GSURF) || C3_ExtSideHas(ra, k, c->obH, sd3, C3_GWATER);
                    C3_RockFloor(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1], sea, ra->rockTex); }   /* (SCREE: raised boulders, black by the sea) */
                if (ra && ra->nground > C3_GLOGYARD && tex[i] == ra->ground0 + C3_GLOGYARD && i != 0 && i != C3_NP - 2 && i != 4 && i != 9 && !C3_StripUnderBld(c, ra, k, i))
                    C3_YardFloor(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1]);   /* (LOG YARD: rounds, log ends, bark) */
                if (ra && ra->shrubTex && ra->nground > C3_GSHRUB && tex[i] == ra->ground0 + C3_GSHRUB && (i == 0 || i == C3_NP - 2 || !ra->groundTree[C3_GSHRUB])) C3_Shrub(c, k, i, r0, r1, ra->shrubTex - 1, C3_HEDGEH, 2.0, 0xff2a4a2eu, C3_SHRUBOUT);   /* (SHRUB: its block) */
                if (ra && ra->shrubGTex && ra->nground > C3_GSHRUBG && tex[i] == ra->ground0 + C3_GSHRUBG && (i == 0 || i == C3_NP - 2 || !ra->groundTree[C3_GSHRUBG])) C3_Shrub(c, k, i, r0, r1, ra->shrubGTex - 1, C3_HEDGEH, 2.0, 0xff22381fu, C3_SHRUBOUT);   /* (GREEN SHRUB: its block, dark green) */
                if (ra && ra->forestTex && ra->nground > C3_GFOREST && tex[i] == ra->ground0 + C3_GFOREST && (i == 0 || i == C3_NP - 2 || !ra->groundTree[C3_GFOREST])) {   /* (the wall on P3 only - P0 .. P2 its trees: user, 2026-11-22) */ const RxTex *ft = &ra->tex[ra->forestTex - 1];
                    C3_Shrub(c, k, i, r0, r1, (C3_SnowTop(k) && ra->forestSnowTex ? ra->forestSnowTex : ra->forestTex) - 1, C3_FORESTH, ft->h > 0 ? (double)ft->w / ft->h : 1.0, 0xff1f3a24u, C3_FORESTOUT);
                    if (g_c3GroundTrack == 2 && ra->groundTree[C3_GFOREST] && !getenv("RR_OLDFORESTFRONT")) {   /* (the Sierra: firs of their own standing out in front of the wall, now and then a
                                                                                    clump - user note 2026-12-15 at 2889 "these trees here need abit more varity ... or place more trees in front of them") */
                        int tt = ra->groundTree[C3_GFOREST] - 1, ii = i == 0 ? 1 : i, jn = i == 0 ? 2 : i - 1; const RxTex *tx = &ra->tex[tt];   /* (on the strip inside the wall's: its outer 55 %) */
                        double a0 = r0->u[ii], b0 = r0->u[ii] + (r0->u[jn] - r0->u[ii]) * 0.55, a1 = r1->u[ii], b1 = r1->u[ii] + (r1->u[jn] - r1->u[ii]) * 0.55;
                        double ha0 = r0->h[ii], hb0 = r0->h[ii] + (r0->h[jn] - r0->h[ii]) * 0.55, ha1 = r1->h[ii], hb1 = r1->h[ii] + (r1->h[jn] - r1->h[ii]) * 0.55;
                        if (((unsigned)k * 2654435761u >> 27) % 3 != 0 && fabs(b0 - a0) > 300)
                            C3_GroundTrees(c, k, a0, b0, ha0, hb0, a1, b1, ha1, hb1, tt, C3_GFOREST, tx->h > 0 ? (double)tx->w / tx->h : 0.5); } }   /* (FOREST: its wall of trees, and a
                    canopy over it - seen from above it was only that wall, open to the ground, leaning over the road from the left: user, 2026-11-22 note) */
                if (!dirt && gq >= 0) { int j; unsigned ga = ra && ra->nground > C3_GGRAVEL && tex[i] == ra->ground0 + C3_GGRAVEL ? 0xef000000u : C3_GROUNDA;   /* (GRAVEL: bumped as the dirt, alpha 239 - as under a rail) */
                    for (j = gq; j < gq + 6 && j < c->nv; j++) if ((c->v[j].rgba >> 24) == 0xff) c->v[j].rgba = (c->v[j].rgba & 0xffffffu) | ga; }   /* (the ground's own quad: render3d.h breaks up its repeats) */
                if (dirt) { C3_Mark(c, m0, 0xef);   /* dirt ground (vertex alpha 239: render3d.h - mottled, pebbles, bumps) and rocks on the flatter of it */
                    if (fabs(r0->h[i + 1] - r0->h[i]) < fabs(r0->u[i + 1] - r0->u[i]) * 0.6) C3_DirtRocks(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r0->h[i + 1], r1->u[i], r1->u[i + 1], r1->h[i], r1->h[i + 1], m == M_VERGE, ra ? ra->rockTex : -1); }
                if (wall && C3_RedRock(c, k) && (i == 3 || i == C3_NP - 5) && ra) C3_Boulders(c, k, r0->u[i], r0->u[i + 1], r0->h[i], r1->u[i], r1->u[i + 1], r1->h[i], ra->rockTex); }
        } else if (ground && ra && ra->nground > C3_GCONCRETE && r0->mat[i] != M_CURB && r0->mat[i] != M_WALK && !getenv("RR_OLDLOTS")) {   /* (a street's lots between its buildings: worn paving - they were bare black,
                                                                     user 2026-12-28 "Fix all nine" 2; RR_OLDLOTS=1 as before) */
            const C3Row *R[4]; float uv[8]; int v; R[0] = R[1] = r0; R[2] = R[3] = r1;
            for (v = 0; v < 4; v++) { uv[v * 2] = (float)(R[v]->u[i + (v == 1 || v == 2)] / 420); uv[v * 2 + 1] = (float)((fmod((double)k, 420.0) + (v >= 2)) * c->L / 420); }
            C3_QuadTint(c, a, b, cc, d, 0xff8c9094u, ra->ground0 + C3_GCONCRETE, uv, 0xffffffffu); }
        else C3_Quad(c, a, b, cc, d, (ground && r0->mat[i] != M_CURB && r0->mat[i] != M_WALK) ? ground : C3_Colour(r0->mat[i], kind, k));
    } }
}

/* snow banks along both road edges (piece k .. k + 1, rows r0 / r1): a bumpy ridge from the gutter over the curb onto the sidewalk / verge, 4 bumps a
   piece.  Always in the mesh, vertex alpha 250: the world shader shows them only while it snows (render3d.h) */
static int C3_InnerSide(const C3Course *c, int k, int h);
static int C3_BankOn(const C3Course *c, int kk, int from, int side)   /* does piece kk carry on the snow bank of piece from (its half c->obH) on this side: not a cross street, a tunnel, a dirt verge, a split road's inner side */
{   int h = c->obH & 1; const RoadSection *s;
    if (kk < 0 || kk >= c->n) return 1;   /* (the course's ends: as they are) */
    if (c->piece[kk].layout != 2) h = 0;
    else if (c->piece[from].layout != 2) h = C3_InnerSide(c, kk, 0) == side ? 1 : 0;   /* (a fork begins: the road with this outer side) */
    if (c->piece[kk].layout == 2 && C3_InnerSide(c, kk, h) == side) return 0;
    s = h ? &c->piece[kk].halfB : &c->piece[kk].halfA;
    if (s->kind == SEC_WALL_SPLIT || (s->kind == SEC_OPEN && (s->kindFlags & 0x20))) return 0;
    return !(g_c3PbRa && g_c3PbRa->ext && kk < g_c3PbRa->next && g_c3PbRa->ext[kk].cell[h][side][0] == (RRC_BAND | RRC_GEN | 23u)); }
static void C3_SnowBank(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int skip)   /* (skip: a side without one - a split road's inner side, -1 none) */
{
    enum { NB = 4, NP = 7 }; int side, j, i, sn = -1;
    if (g_c3PbRa && g_c3GroundTrack == 2 && g_c3PbRa->nground > 28) sn = g_c3PbRa->ground0 + 28;
    for (side = 0; side < 2; side++) {
        int ie = side ? 8 : 6, it = side ? 9 : 5;
        if (side == skip) continue;   /* (the split road's inner side: the road between the carriageways - the bank lay across it, user note 2026-11-30 "holes in the road") */
        {   static int od = -1; if (od < 0) od = getenv("RR_OLDDIRTBANK") != NULL;   /* a verge painted dirt (TRAIL) in the course file: no bank on it - the dirt shows (user note 2026-12-17
                                                       Sierra 2704 "can you put the side of the roads dirt on both sides please": B's right was a snow bank).  Test switch RR_OLDDIRTBANK=1: as before */
            if (!od && g_c3PbRa && g_c3PbRa->ext && k < g_c3PbRa->next && g_c3PbRa->ext[k].cell[c->obH & 1][side][0] == (RRC_BAND | RRC_GEN | 23u)) continue; }
        double s = side ? 1.0 : -1.0; float pa[NP][3], pb[NP][3], ha[NP], hb[NP];   /* (ha / hb: how high the snow stands over what is under it) */
        int en = !C3_BankOn(c, k - 1, k, side), ef = !C3_BankOn(c, k + 1, k, side); double tp = 1, tq = 1;   /* (the bank stops at that end: it runs out to nothing over the piece - user 2026-12-25, a bank cut off
                                                     square at a side street, City: "is there a gap ... on the snow bend") */
        for (j = 0; j <= NB; j++) {
            double t = (double)j / NB, p = k + t, e = r0->u[ie] + (r1->u[ie] - r0->u[ie]) * t, top = r0->h[it] + (r1->h[it] - r0->h[it]) * t, x = p * 1.7 + side * 31.0, bump, wid;
            static const double fu[NP] = { -110, -78, -44, -8, 36, 80, 115 }, fh[NP] = { 0, 0.14, 0.46, 0.84, 1.0, 0.42, 0 }, ft[NP] = { 0, 0.10, 0.45, 1, 1, 1, 1 };   /* across: out on the road, a long easy slope
                                                     (user 2026-12-23 "smoothen out the banks ... blend more nicer with the road"), crest, back, foot; ft: how much of the curb's height is under it */
            bump = 16 + 32 * (0.5 + 0.26 * sin(x * 1.3) + 0.08 * sin(x * 2.9 + 1.3));   /* (longer swells: four steps a piece could not draw the short ones round) */
            wid = 0.90 + 0.16 * (0.5 + 0.5 * sin(x * 1.1 + 2.0));   /* (0.8 + 0.35 before: the outline stepped in and out) */
            if (top < 0) top = 0;
            tq = tp; tp = 1; if (en) tp = t; if (ef && 1 - t < tp) tp = 1 - t; tp = tp * tp * (3 - 2 * tp); if (en && ef) tp *= 1.4; bump *= tp; wid *= 0.70 + 0.30 * tp;
            for (i = 0; i < NP; i++) {
                double u = e + s * fu[i] * wid, fc = i < 3 ? ft[i] * (tp > 1 ? 1 : tp) : ft[i] /* (run out: flat on the road up to the curb) */, hh = i == 0 ? 1 : (i == NP - 1 ? top + 1 : 1 + top * fc + bump * fh[i] * (1 + 0.04 * sin(x * 1.9 + i * 0.5)));   /* (lumps, each row its own) */
                hb[i] = i == 0 || i == NP - 1 ? 0 : (float)(hh - 1 - top * fc);
                C3_Point(c, p, u, hh, pb[i]); }
            if (j) for (i = 0; i < NP - 1; i++) {
                {   float uv[8]; /* u = how far across (the shader's slush), v = the snow's height there: the world shader presses it down where a wheel has gone
                                          (user 2026-12-23 "flatten the banks where the riders have gone"; its own snow drawn over any picture, so v is free) */
                    uv[0] = (float)(fu[i] / 260.0); uv[1] = ha[i]; uv[2] = (float)(fu[i + 1] / 260.0); uv[3] = ha[i + 1]; uv[4] = uv[2]; uv[5] = hb[i + 1]; uv[6] = uv[0]; uv[7] = hb[i];
                    C3_QuadTint(c, pa[i], pa[i + 1], pb[i + 1], pb[i], sn >= 0 ? 0xffffffffu : 0xfaf2f4f8u, sn, uv, 0xfaffffffu);
                    {   static const char far_[6] = { 0, 1, 0, 0, 1, 1 }; int z; for (z = 0; z < 6; z++) { double w = far_[z] ? tp : tq; C3Vert *v = &c->v[c->nv - 6 + z];   /* (how much of the ridge is left, 0 .. 1, in the vertex blue's
                                                     upper half: the shader's round light on it flattens with it) */
                            v->rgba = (v->rgba & 0xff00ffffu) | ((unsigned)(128 + 127 * (w > 1 ? 1 : w)) << 16); } } } }   /* (u = how far across: the world shader dirties the road side) */
            memcpy(pa, pb, sizeof pa); memcpy(ha, hb, sizeof ha); } }
}

/* skirts: the terrain does not end C3_FAR beyond the last profile point in the original - it paints the ground / hillside to the screen edges, so a
   wide view or the median of a split road shows terrain where the 3D strip ends and the backdrop shows through.  Each side gets a flat skirt from its
   last point C3_SKIRT units outwards at that point's height, in that span's texture.  A long flat strip would cut through other parts of a winding
   course - and a skirt higher than the camera (a hill above it, the other carriageway passing over) is a sheet over the sky - so skirts exist only
   in the live stretch round the camera (c->skirts; there the far carriageway is left out, C3_HideHalf) and go into background batches (vertex tex + C3_BG): the renderer draws them after the world with their depth squeezed into the far end
   of the range (render3d.h alpha 2) - they show only where nothing else is, and still sort among themselves.  (Sea sides: the sea covers it.) */
#define C3_BG (1 << 14)   /* > any texture count (R3_MAXTEX 4096); C3_Batches' counting sort spans 0 .. C3_BG + ntex */
#define C3_SKIRT 60000.0
#define C3_SKIRTEASE 8000.0   /* (a skirt's fall / rise to the land's height round there: C3_SkirtY) */
enum { C3_SKIRTSEE = 160, C3_SKIRTSMOOTH = 40 };   /* (C3_SkirtY: the pieces either side a skirt can be seen from - the draw distance and a little; the smoothing) */
/* where the skirts round piece k settle: never above the lowest road (frames c->fr) within C3_SKIRTSEE pieces, so a skirt's flat part is under the eye wherever
   it can be seen from - settled to the road's average height it lay above a dip and roofed the sky (user, 2026-12-09, Pacific Highway 3160 "the brown mass").
   The lows are averaged over C3_SKIRTSMOOTH either side, each taken that much wider, so the level is smooth and still no higher than that lowest road.
   Kept for both frame sets (road A's and B's: the build changes between them piece by piece) */
static double C3_SkirtY(const C3Course *c, int k)
{   static struct { const C3Frame *fp; int n; double sig, *y; } m[2]; static int nx; int i, j, q, a, b; double sg, t, *ny, *lo;
    sg = c->n > 0 ? c->fr[c->n].y + c->fr[c->n / 2].x * 1e-3 + c->fr[c->n / 3].y * 7 : 0;
    if (k < 0) k = 0; if (k > c->n) k = c->n;
    for (i = 0; i < 2; i++) if (m[i].y && m[i].fp == c->fr && m[i].n == c->n && m[i].sig == sg) return m[i].y[k];
    i = nx; nx ^= 1;
    ny = (double *)realloc(m[i].y, sizeof(double) * (c->n + 1)); lo = (double *)malloc(sizeof(double) * (c->n + 1));
    if (ny) m[i].y = ny;
    if (!ny || !lo) { free(lo); m[i].fp = NULL; return c->fr[k].y; }
    for (j = 0; j <= c->n; j++) { a = j - C3_SKIRTSEE - C3_SKIRTSMOOTH; b = j + C3_SKIRTSEE + C3_SKIRTSMOOTH; if (a < 0) a = 0; if (b > c->n) b = c->n;
        t = c->fr[a].y; for (q = a + 1; q <= b; q++) if (c->fr[q].y < t) t = c->fr[q].y; lo[j] = t; }
    for (j = 0; j <= c->n; j++) { a = j - C3_SKIRTSMOOTH; b = j + C3_SKIRTSMOOTH; if (a < 0) a = 0; if (b > c->n) b = c->n;
        for (t = 0, q = a; q <= b; q++) t += lo[q]; ny[j] = t / (b - a + 1); }
    free(lo); m[i].fp = c->fr; m[i].n = c->n; m[i].sig = sg;
    return ny[k]; }
#define C3_SKIRTHOLD 16000.0
static double C3_SkirtHold(void)   /* the Sierra: a skirt keeps its ground's height this far out before it falls to the land's (C3_SkirtY) - on its long climb the lowest road in sight is thousands
                                      under the fields beside the road, and every field fell away from P3's end, a slope down into a gap (user notes 2026-12-15 at 1397 "make p2,p3 match the height going
                                      straight right please dont let it dip down", 1059 "theres a gap on the far right"); RR_SKIRTNOHOLD=1 as before */
{   static int no = -1; if (no < 0) no = getenv("RR_SKIRTNOHOLD") != NULL;
    return !no && g_c3GroundTrack == 2 ? C3_SKIRTHOLD : 0; }
#define C3_CUTSINK 600.0
static void C3_Skirt(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int kind, const int *tex, unsigned ground, const RoadSection *s0, const RxAssets *ra)
{
    int side, kind0 = kind;
    {   static int no = -1; if (no < 0) no = getenv("RR_NOSKIRT") != NULL; if (no) return; }   /* (test switch RR_NOSKIRT=1: no skirts) */
    for (side = 0; side < 2; side++) {
        int i = side ? C3_NP - 1 : 0, sp = side ? C3_NP - 2 : 0, t = tex ? tex[sp] : -1, j; float a[3], b[3], cc[3], d[3], uv[8]; unsigned col; double h0w, h1w;   /* (the skirt's near edge's heights) */
        double per = C3_TOP, q; int ease;
        static int flat = -1; if (flat < 0) flat = getenv("RR_SKIRTFLAT") != NULL;   /* (test switch RR_SKIRTFLAT=1: every skirt flat at its last point's height, as before 2026-12-06) */
        static int nocap = -1; if (nocap < 0) nocap = getenv("RR_SKIRTNOCAP") != NULL;   /* (test switch RR_SKIRTNOCAP=1: no skirt left out for its height) */
        if (c->skNo & (1 << side)) continue;   /* (the inner side of a fork's half: the other half's ground is there) */
        ease = !flat && c->fr && !C3_IsWaterTex(ra, t) && !C3_IsHoleTex(ra, t);   /* (the skirt settles to the land's height: below) */
        if (!nocap && c->skirtCapFrom > 0 && k >= c->skirtCapFrom && c->fr && (ease ? C3_SkirtY(c, k) > c->skirtTop || C3_SkirtY(c, k + 1) > c->skirtTop
                                                                          : c->fr[k].y + r0->h[i] > c->skirtTop || c->fr[k + 1].y + r1->h[i] > c->skirtTop)) continue;   /* (far out and up high: a sheet over the sky - a settling skirt: where it settles) */        kind = c->skOn ? c->skind[side] : kind0;
        if (kind >= SEC_WALL1 && kind <= SEC_WALL_SPLIT && s0->wall[side * 3 + 2] < 0) continue;   /* (drop to the sea) */
        if (g_c3GroundTrack == 3 && ((r0->wm[side] | r1->wm[side]) & 16) && !getenv("RR_OLDSKIRTSEA")) continue;   /* (the Peninsula: no skirt over its sea - C3_Water lays the water
                                                                     out there; far off the skirt showed as a flat orange band of land along the horizon over the sea - note 2026-12-15 at 4225 "that haze should just be water") */
        h0w = r0->h[i]; h1w = r1->h[i];
        {   double h0 = r0->h[i], h1 = r1->h[i]; int in = side ? i - 1 : i + 1;
            if (c->skSink & (1 << side)) { h0 -= C3_CUTSINK; h1 -= C3_CUTSINK; }
            if (C3_IsWaterTex(ra, t) && !getenv("RR_WATERSLOPE")) { if (r0->h[in] < h0) h0 = r0->h[in]; if (r1->h[in] < h1) h1 = r1->h[in]; }   /* (water's skirt at the water's level, as its last cell: C3_Section) */
            h0w = h0; h1w = h1;
        if (side) { C3_Point(c, k, r0->u[i], h0, a); C3_Point(c, k, r0->u[i] + C3_SKIRT, h0, b); C3_Point(c, k + 1, r1->u[i] + C3_SKIRT, h1, cc); C3_Point(c, k + 1, r1->u[i], h1, d); }
        else { C3_Point(c, k, r0->u[i] - C3_SKIRT, h0, a); C3_Point(c, k, r0->u[i], h0, b); C3_Point(c, k + 1, r1->u[i], h1, cc); C3_Point(c, k + 1, r1->u[i] - C3_SKIRT, h1, d); } }
        if (!nocap && c->skirtCapFrom > 0 && k >= c->skirtCapFrom && c->camOn) {   /* (the far part, a skirt above the camera reaching back over it - seen from below, a flat sheet across the sky:
                                                                       a climbing road that bends, its far field at that height out over the lower road behind - Sierra 1871, user 2026-12-01
                                                                       "a large brown texture in the sky".  Left out where it rises above the eye more than a tenth of its distance) */
            const float *Q[4] = { a, b, cc, d }; double lo = Q[0][1], dist = 1e30; int e, in = 1, sg = 0;
            for (e = 0; e < 4; e++) { const float *P = Q[e], *N = Q[(e + 1) & 3]; double ex = N[0] - P[0], ez = N[2] - P[2], px = c->camX - P[0], pz = c->camZ - P[2], l2 = ex * ex + ez * ez, tt, cr, dx, dz;
                if (P[1] < lo) lo = P[1];
                cr = ex * pz - ez * px; if (cr != 0) { int s1 = cr > 0 ? 1 : -1; if (!sg) sg = s1; else if (s1 != sg) in = 0; }
                tt = l2 > 0 ? (px * ex + pz * ez) / l2 : 0; if (tt < 0) tt = 0; if (tt > 1) tt = 1; dx = px - ex * tt; dz = pz - ez * tt; if (dx * dx + dz * dz < dist) dist = dx * dx + dz * dz; }
            dist = in ? 0 : sqrt(dist);
            if (ease) { double f0 = C3_SkirtY(c, k), f1 = C3_SkirtY(c, k + 1); if (f0 < lo) lo = f0; if (f1 < lo) lo = f1; }   /* (a settling skirt's far part: at the land's height) */
            if (lo - c->camY > 200 && lo - c->camY > 0.1 * dist) continue; }
        if (t >= 0 && ra && t < ra->ntex && ra->tex[t].w > 0 && ra->tex[t].h > 0) per = ra->tex[t].w * (c->L / C3_ALONG / ra->tex[t].h);
        q = C3_SKIRT / per;
        if (side) { uv[0] = 0; uv[1] = C3_ALONG; uv[2] = (float)q; uv[3] = C3_ALONG; uv[4] = (float)q; uv[5] = 0; uv[6] = 0; uv[7] = 0; }
        else { uv[0] = (float)q; uv[1] = C3_ALONG; uv[2] = 0; uv[3] = C3_ALONG; uv[4] = 0; uv[5] = 0; uv[6] = (float)q; uv[7] = 0; }
        col = t >= 0 ? 0xffffffffu : (ground ? ground : C3_Colour(r0->mat[side ? C3_NP - 2 : 0], kind, k));
        if (C3_IsHoleTex(ra, t)) { t = -1; col = 0xff050505u; }   /* (beyond a hole: the abyss, black - not its stripes) */
        if (ra && ra->nground > C3_GLAWN && t == ra->ground0 + C3_GCLIFF && r0->h[i] > 300 && g_c3GroundTrack != 2) {   /* (the Sierra: the rock on out - user, 2026-11-30 "give these cliffs a top please, like rocky textured tops") */ t = ra->ground0 + C3_GLAWN; col = 0xffffffffu; per = ra->tex[t].w * (c->L / C3_ALONG / (ra->tex[t].h > 0 ? ra->tex[t].h : 1)); q = C3_SKIRT / per;
            if (side) { uv[2] = uv[4] = (float)q; } else { uv[0] = uv[6] = (float)q; }
            if (g_c3GroundTrack == 5) ;   /* (the Pacific Coast Highway: its cliff tops' greenery by the road - C3_CliffTops) */
            else if (ra->nground > C3_GSHRUB && ra->groundTree[C3_GSHRUB]) { int tt = ra->groundTree[C3_GSHRUB] - 1; const RxTex *tx = &ra->tex[tt]; double sg2 = side ? 1 : -1;   /* (bushes and grass along the top, back from its edge) */
                C3_GroundTrees(c, k, r0->u[i] + sg2 * 120, r0->u[i] + sg2 * 1600, r0->h[i], r0->h[i], r1->u[i] + sg2 * 120, r1->u[i] + sg2 * 1600, r1->h[i], r1->h[i], tt, C3_GSHRUB, tx->h > 0 ? (double)tx->w / tx->h : 1.0); } }   /* (beyond a cliff's top: green - user, 2026-11-29 "a smallish cliff that has green terrain on it") */
        { static char once[2][8192]; const char *e = getenv("RR_SKIRTLOG"); int a0 = e ? atoi(e) : -1;
          if (e && k >= a0 && k < a0 + 60 && k < 8192 && !once[side][k]) { once[side][k] = 1; LOG("skirt k %d side %d h %.0f %.0f u %.0f tex %d %.8s kind %d", k, side, r0->h[i], r1->h[i], r0->u[i], t, t >= 0 && ra ? ra->tex[t].name : "-", kind); } }
        {   int nq = 1;
            if (ease) {   /* (user, 2026-12-06 Pacific Highway "gap here" x 6 - "there should be none": the
                     skirts of a bend's inside cross each other, each flat at its own hillside's height - shelves, pits, creases between them.  Now each falls / rises over
                     C3_SKIRTEASE to the land's height round there (C3_SkirtY: below the lowest road in sight) and stays there: beyond that the skirts of one
                     area all lie at much the same height, a hill by the road a hill, not a shelf out to the horizon) */
                double f0 = C3_SkirtY(c, k) - c->fr[k].y, f1 = C3_SkirtY(c, k + 1) - c->fr[k + 1].y, u0 = r0->u[i], u1 = r1->u[i], sg = side ? 1 : -1, q1 = q * C3_SKIRTEASE / C3_SKIRT;
                float m0[3], m1[3], e0[3], e1[3], uv1[8], uv2[8];
                double hold = C3_SkirtHold();
                if (hold > 0 && c->camOn && !getenv("RR_SKIRTHOLDHIGH")) {   /* (not where the held ground stands over the eye: far up the climb it was a flat shelf across the
                                                                                  mountains - the 1458 view, 2026-12-15; there it falls away as before) */
                    double dx = c->fr[k].x - c->camX, dz = c->fr[k].z - c->camZ, top = c->fr[k].y + (h0w > h1w ? h0w : h1w);
                    if (top - c->camY > 100 + 0.02 * sqrt(dx * dx + dz * dz)) hold = 0; }
                if (hold > 0) {   /* (the Sierra: the ground's own height held flat C3_SKIRTHOLD on out first, then the fall - see C3_SkirtHold) */
                    float g0[3], g1[3], n0[3], n1[3], uv0[8]; double qh = q * hold / C3_SKIRT, qe = q * (hold + C3_SKIRTEASE) / C3_SKIRT;
                    memcpy(n0, side ? a : b, sizeof n0); memcpy(n1, side ? d : cc, sizeof n1);
                    C3_Point(c, k, u0 + sg * hold, h0w, g0); C3_Point(c, k + 1, u1 + sg * hold, h1w, g1);
                    C3_Point(c, k, u0 + sg * (hold + C3_SKIRTEASE), f0, m0); C3_Point(c, k + 1, u1 + sg * (hold + C3_SKIRTEASE), f1, m1);
                    C3_Point(c, k, u0 + sg * (C3_SKIRT + hold), f0, e0); C3_Point(c, k + 1, u1 + sg * (C3_SKIRT + hold), f1, e1);
                    if (side) { uv0[0] = 0; uv0[1] = C3_ALONG; uv0[2] = (float)qh; uv0[3] = C3_ALONG; uv0[4] = (float)qh; uv0[5] = 0; uv0[6] = 0; uv0[7] = 0;
                        uv1[0] = (float)qh; uv1[1] = C3_ALONG; uv1[2] = (float)qe; uv1[3] = C3_ALONG; uv1[4] = (float)qe; uv1[5] = 0; uv1[6] = (float)qh; uv1[7] = 0;
                        uv2[0] = (float)qe; uv2[1] = C3_ALONG; uv2[2] = (float)q; uv2[3] = C3_ALONG; uv2[4] = (float)q; uv2[5] = 0; uv2[6] = (float)qe; uv2[7] = 0;
                        C3_QuadT(c, n0, g0, g1, n1, col, t, uv0); C3_QuadT(c, g0, m0, m1, g1, col, t, uv1); C3_QuadT(c, m0, e0, e1, m1, col, t, uv2); }
                    else { uv0[0] = (float)qh; uv0[1] = C3_ALONG; uv0[2] = 0; uv0[3] = C3_ALONG; uv0[4] = 0; uv0[5] = 0; uv0[6] = (float)qh; uv0[7] = 0;
                        uv1[0] = (float)qe; uv1[1] = C3_ALONG; uv1[2] = (float)qh; uv1[3] = C3_ALONG; uv1[4] = (float)qh; uv1[5] = 0; uv1[6] = (float)qe; uv1[7] = 0;
                        uv2[0] = (float)q; uv2[1] = C3_ALONG; uv2[2] = (float)qe; uv2[3] = C3_ALONG; uv2[4] = (float)qe; uv2[5] = 0; uv2[6] = (float)q; uv2[7] = 0;
                        C3_QuadT(c, g0, n0, n1, g1, col, t, uv0); C3_QuadT(c, m0, g0, g1, m1, col, t, uv1); C3_QuadT(c, e0, m0, m1, e1, col, t, uv2); }
                    nq = 3; }
                else {
                C3_Point(c, k, u0 + sg * C3_SKIRTEASE, f0, m0); C3_Point(c, k + 1, u1 + sg * C3_SKIRTEASE, f1, m1);
                C3_Point(c, k, u0 + sg * C3_SKIRT, f0, e0); C3_Point(c, k + 1, u1 + sg * C3_SKIRT, f1, e1);
                if (side) { float n0[3], n1[3]; memcpy(n0, a, sizeof n0); memcpy(n1, d, sizeof n1);
                    uv1[0] = 0; uv1[1] = C3_ALONG; uv1[2] = (float)q1; uv1[3] = C3_ALONG; uv1[4] = (float)q1; uv1[5] = 0; uv1[6] = 0; uv1[7] = 0;
                    uv2[0] = (float)q1; uv2[1] = C3_ALONG; uv2[2] = (float)q; uv2[3] = C3_ALONG; uv2[4] = (float)q; uv2[5] = 0; uv2[6] = (float)q1; uv2[7] = 0;
                    C3_QuadT(c, n0, m0, m1, n1, col, t, uv1); C3_QuadT(c, m0, e0, e1, m1, col, t, uv2); }
                else { float n0[3], n1[3]; memcpy(n0, b, sizeof n0); memcpy(n1, cc, sizeof n1);
                    uv1[0] = (float)q1; uv1[1] = C3_ALONG; uv1[2] = 0; uv1[3] = C3_ALONG; uv1[4] = 0; uv1[5] = 0; uv1[6] = (float)q1; uv1[7] = 0;
                    uv2[0] = (float)q; uv2[1] = C3_ALONG; uv2[2] = (float)q1; uv2[3] = C3_ALONG; uv2[4] = (float)q1; uv2[5] = 0; uv2[6] = (float)q; uv2[7] = 0;
                    C3_QuadT(c, m0, n0, n1, m1, col, t, uv1); C3_QuadT(c, e0, m0, m1, e1, col, t, uv2); }
                nq = 2; } }
            else C3_QuadT(c, a, b, cc, d, col, t, uv);
            for (j = c->nv - 6 * nq; j < c->nv; j++) c->v[j].tex += (float)C3_BG; }   /* (also flat colour: -1 + C3_BG) */
    }
}


/* roadside textures of walls (kinds 1..3, see below) and SEC_PROFILE terrain (rr_StripTableDraw -> LaneLookupMax / LaneLookupFloor: BankEntry2(sideTex[side], 1, span)): span 0 = outer edge -> P0,
   1 = P0 -> P1, 2 = P1 -> P2 (the far extension repeats span 2); in row terms (C3_Section) left spans 3 / 2 / 1 (+ 0), right 10 / 11 / 12 (+ 13).
   A span painted in the Course Editor (ra->ext: course_edit.h RrcExtra.band) takes that row of that group instead - terrain only */
/* the piece nearest k (k itself when self) whose sprite sets have picture code / row of category cat (aToo: carriageway B looks in A's sets too); -1 none.  Nearer
   first, the one before on a tie - what a search outwards over the whole course found.  That search ran for every piece of every rebuild where a picture is missing
   (a terrain side's far ground, a footpath's kerb face): most of the live stretch's time.  Now once for each (cat, code, row, half): for every piece the nearest one
   with it on each side */
static int C3_NearSet(RxAssets *ra, int k, int h, int cat, unsigned code, int row, int self, int aToo)
{   static struct { const RxAssets *ra; const void *bind; int n, h, cat, row, a; unsigned code; int *L, *R; } wc[48]; static int nwc;
    int e, j, l, r;
    if (!ra || k < 0 || k >= ra->next) return -1;
    for (e = 0; e < nwc; e++) if (wc[e].ra == ra && wc[e].bind == (const void *)ra->bind && wc[e].n == ra->next && wc[e].h == h && wc[e].cat == cat && wc[e].row == row && wc[e].a == aToo && wc[e].code == code) break;
    if (e == nwc) { int *L, *R, last;
        e = nwc < 48 ? nwc++ : (int)(code * 7u + (unsigned)row * 3u + (unsigned)h + (unsigned)cat * 11u) % 48;
        free(wc[e].L); free(wc[e].R); wc[e].L = L = (int *)malloc(sizeof(int) * (ra->next + 1)); wc[e].R = R = (int *)malloc(sizeof(int) * (ra->next + 1));
        wc[e].ra = ra; wc[e].bind = (const void *)ra->bind; wc[e].n = ra->next; wc[e].h = h; wc[e].cat = cat; wc[e].row = row; wc[e].a = aToo; wc[e].code = code;
        if (!L || !R) { free(L); free(R); wc[e].L = wc[e].R = NULL; wc[e].n = -1; return -2; }
        for (j = 0; j < ra->next; j++) { int rw = row; RxSet *st = RX_SetFor(ra, j, h, (int)(code >> 6) & 3); unsigned t = st ? RX_Lookup(st, cat, code, &rw, 1) : 0;
            if (!t && h && aToo) { rw = row; st = RX_SetFor(ra, j, 0, (int)(code >> 6) & 3); t = st ? RX_Lookup(st, cat, code, &rw, 1) : 0; }
            L[j] = t ? j : -1; }
        for (j = 0, last = -1; j < ra->next; j++) { if (L[j] == j) last = j; R[j] = L[j]; L[j] = last; }
        for (j = ra->next - 1, last = -1; j >= 0; j--) { if (R[j] == j) last = j; R[j] = last; } }
    if (!wc[e].L) return -2;
    if (self && wc[e].L[k] == k) return k;
    l = k > 0 ? wc[e].L[k - 1] : -1; r = k + 1 < ra->next ? wc[e].R[k + 1] : -1;
    return l < 0 ? r : r < 0 ? l : (k - l <= r - k ? l : r); }
static int C3_FarGround(RxAssets *ra, int k, int h, unsigned code, int row)   /* ground picture code / row from the sprite sets loaded nearest piece k that
                                                                                have it (-1 none): an edited terrain side (RrcExtra.sideKind) where the sets
                                                                                loaded have no ground (downtown) */
{
    int r, d, jn = C3_NearSet(ra, k, h, 1, code, row, 0, 1);
    if (jn == -1) return -1;
    if (jn >= 0) { int rw = row; RxSet *st = RX_SetFor(ra, jn, h, (int)(code >> 6) & 3); unsigned t = st ? RX_Lookup(st, 1, code, &rw, 1) : 0;   /* (C3_NearSet: the piece the search below finds) */
        if (!t && h) { rw = row; st = RX_SetFor(ra, jn, 0, (int)(code >> 6) & 3); t = st ? RX_Lookup(st, 1, code, &rw, 1) : 0; }
        if (t) return RX_TexIn(ra, st, t); }
    for (r = 1; r < ra->next; r++) for (d = -1; d <= 1; d += 2) {
        int j = k + d * r, rw = row; RxSet *st; unsigned t;
        if (j < 0 || j >= ra->next) continue;
        st = RX_SetFor(ra, j, h, (int)(code >> 6) & 3); t = st ? RX_Lookup(st, 1, code, &rw, 1) : 0;
        if (!t && h) { rw = row; st = RX_SetFor(ra, j, 0, (int)(code >> 6) & 3); t = st ? RX_Lookup(st, 1, code, &rw, 1) : 0; }   /* (carriageway B: A's sets too - past a fork made
                                                                                       in the Course Editor there is no B, nothing was found and nothing could be painted on it) */
        if (t) return RX_TexIn(ra, st, t);
    }
    return -1;
}
/* a painted picture (course_edit.h RRC_BAND value: RRC_CAT5 | code << 2 | row) from set sid (RxSet.id; 0: the code's slot at piece k) -> texture, -1 none */
static int C3_PaintTex(RxAssets *ra, int k, int h, unsigned v, unsigned sid)
{
    unsigned cd = (v >> 2) & 0xff, t; int row = (int)(v & 3); RxSet *st;
    if (!(v & RRC_BAND)) return -1;
    if ((v & (RRC_GEN | RRC_TEXG | RRC_CAT5)) == RRC_GEN) return (int)(v & 0xff) < ra->nground ? ra->ground0 + (int)(v & 0xff) : -1;   /* (an extra ground picture: ground_art.h) */
    st = sid ? RX_SetById(ra, sid) : RX_SetFor(ra, k, h, (int)(cd >> 6) & 3);
    t = st ? RX_Lookup(st, (v & RRC_CAT5) ? 5 : 1, cd, &row, 1) : 0;
    return t ? RX_TexIn(ra, st, t) : -1;
}
/* the picture painted on a cell of piece k's side (the editor's grid: 0 road side, 1..3 the bands P0..P2, 4 past P2, 5 the road edge - RrcExtra.band / cell / edge);
   -1 none */
static int C3_CellTex(RxAssets *ra, int k, int h, int side, int cell)
{
    const RrcExtra *x;
    if (!ra || !ra->ext || k < 0 || k >= ra->next) return -1;
    x = &ra->ext[k];
    if (cell >= 1 && cell <= 3) return C3_PaintTex(ra, k, h, x->band[h & 1][side & 1][cell - 1], x->bandSet[h & 1][side & 1][cell - 1]);
    if (cell == 5) return C3_PaintTex(ra, k, h, x->edge[h & 1][side & 1], x->edgeSet[h & 1][side & 1]);
    return C3_PaintTex(ra, k, h, x->cell[h & 1][side & 1][cell ? 1 : 0], x->cellSet[h & 1][side & 1][cell ? 1 : 0]);
}
static void C3_ProfileTex(RxAssets *ra, const RoadSection *s, int k, int h, int *tex)
{
    int side, span, i;
    for (i = 0; i < C3_NP - 1; i++) tex[i] = -1;
    if (!ra || s->kind > SEC_PROFILE) return;
    for (side = 0; side < 2; side++) {
        unsigned code = s->sideTex[side]; RxSet *set; int sk = C3_SideKind(ra, s, k, h, side);
        const unsigned short *bd = sk == SEC_PROFILE && ra->ext && k >= 0 && k < ra->next ? ra->ext[k].band[h & 1][side] : NULL;
        if (bd && !((bd[0] | bd[1] | bd[2]) & RRC_BAND)) bd = NULL;
        if (code == 0xff && !bd) continue;
        if (sk == SEC_OPEN) continue;   /* (an open-road side: its facade, C3_Roadside) */
        set = code != 0xff ? RX_SetFor(ra, k, h, (int)(code >> 6) & 3) : NULL;
        if (sk != SEC_PROFILE) {   /* walls (OwnerTableFill / OctagonalDistance): row 0 = the face, row 1 = the rest (top + beyond) */
            int r0 = 0, r1 = 1; unsigned t0 = RX_Lookup(set, 1, code, &r0, 1), t1 = RX_Lookup(set, 1, code, &r1, 1);
            int x0 = t0 ? RX_TexIn(ra, set, t0) : -1, x1 = t1 ? RX_TexIn(ra, set, t1) : -1;
            {   int pl = RX_SideTex(ra, s, k, h, side, 1);   /* the shoulder road edge -> wall foot: SideStripDraw, set category 5 sideArg row 0 (SANDL: sand with the white edge line) */
                if (pl < 0) pl = ra->global[17];
                int up = s->wall[side * 3 + 2] > 0;   /* cliff: the face, then its top (row 1, TOP1A: green); drop: the slope down to the sea in the face texture */
                int a = x0, b = up && x1 >= 0 ? x1 : x0, f = b;
                if (up && ra->nground > C3_GCLIFF && ra->tex[ra->ground0 + C3_GCLIFF].gen) a = ra->ground0 + C3_GCLIFF;   /* (the face: the HD sandstone - the original's rock picture
                                                                     blurred and blotchy up close: user note 2026-11-29 "can you redo this clfi f texture please ... try to match the colours") */
                if (side == 0) { tex[2] = a; tex[1] = b; tex[0] = f; tex[3] = tex[4] = pl; } else { tex[11] = a; tex[12] = b; tex[13] = f; tex[10] = tex[9] = pl; } }
            continue;
        }
        for (span = 0; span < 3; span++) {
            unsigned cd = code, t; int row = span, x; RxSet *st = set;
            if (bd && (bd[span] & RRC_BAND)) { unsigned sid = ra->ext[k].bandSet[h & 1][side][span]; cd = (bd[span] >> 2) & 0xff; row = bd[span] & 3;   /* (painted: from its own set, */
                st = sid ? RX_SetById(ra, sid) : RX_SetFor(ra, k, h, (int)(cd >> 6) & 3); }                                                         /* or the slot's here) */
            {   int row0 = row; t = st && cd != 0xff ? RX_Lookup(st, bd && (bd[span] & RRC_BAND) && (bd[span] & RRC_CAT5) ? 5 : 1, cd, &row, 1) : 0;
                x = t ? RX_TexIn(ra, st, t) : -1;
                if (x < 0 && cd != 0xff && ra->ext && k >= 0 && k < ra->next && ra->ext[k].sideKind[h & 1][side] == 2) x = C3_FarGround(ra, k, h, cd, row0); }   /* (edited: see C3_FarGround) */
            if (side == 0) tex[3 - span] = x; else tex[10 + span] = x;
        }
        {   int vg = RX_SideTex(ra, s, k, h, side, 1);   /* the verge road edge -> outer edge: SideStripDraw, set category 5 sideArg row 0 (else like span 0 - its own
                                                            picture, not one painted on P0: user, 2026-11-18 "when setting p0 it shouldn't automatically apply to the verge") */
            if (vg < 0 && bd && (bd[0] & RRC_BAND)) { int row = 0; unsigned t = set && code != 0xff ? RX_Lookup(set, 1, code, &row, 1) : 0; vg = t ? RX_TexIn(ra, set, t) : -1;
                if (vg < 0 && code != 0xff && ra->ext && k >= 0 && k < ra->next && ra->ext[k].sideKind[h & 1][side] == 2) vg = C3_FarGround(ra, k, h, code, 0); }
            {   static int vl = -2; if (vl == -2) vl = getenv("RR_VERGELOG") ? atoi(getenv("RR_VERGELOG")) : -1;   /* (test switch RR_VERGELOG=<piece>: that piece's verge pictures) */
                if (vl == k) LOG("vergelog k %d h %d side %d tex %d %.8s %dx%d", k, h, side, vg, vg >= 0 ? ra->tex[vg].name : "-", vg >= 0 ? ra->tex[vg].w : 0, vg >= 0 ? ra->tex[vg].h : 0); }
            int fr = side ? tex[12] : tex[1];   /* (past P2: P2's own picture too, not one painted there) */
            if (bd && (bd[2] & RRC_BAND)) { int row = 2; unsigned t = set && code != 0xff ? RX_Lookup(set, 1, code, &row, 1) : 0; int x = t ? RX_TexIn(ra, set, t) : -1;
                if (x < 0 && code != 0xff && ra->ext && k >= 0 && k < ra->next && ra->ext[k].sideKind[h & 1][side] == 2) x = C3_FarGround(ra, k, h, code, 2);
                if (x >= 0) fr = x; }
            if (side == 0) { tex[0] = fr; tex[4] = vg >= 0 ? vg : tex[3]; } else { tex[13] = fr; tex[9] = vg >= 0 ? vg : tex[10]; } }
    }
}

/* the cells painted (C3_CellTex) onto the strip's textures tex (C3_ProfileTex): open-road and terrain sides - a street's road side is C3_Roadside's */
static void C3_CellOverride(RxAssets *ra, const RoadSection *s, int k, int h, int *tex)
{
    int side, c, t, sk;
    for (side = 0; side < 2; side++) {
        if ((sk = C3_SideKind(ra, s, k, h, side)) != SEC_OPEN && sk != SEC_PROFILE) continue;
        for (c = sk == SEC_OPEN ? 1 : 0; c < (sk == SEC_OPEN ? 5 : 6); c++) if ((t = C3_CellTex(ra, k, h, side, c)) >= 0) {
            int i = c == 5 ? (side ? 8 : 5) : c == 4 ? (side ? 13 : 0) : c == 0 ? (side ? 9 : 4) : (side ? 9 + c : 4 - c);   /* (the strip's segment: C3_ProfileTex) */
            if (ra->ncab && C3_Marsh(k) && ra->nground > C3_GLAWN && t == ra->ground0 + C3_GLAWN && !getenv("RR_OLDMARSHGRASS")) t = ra->cab0 + C3C_SWGRASS;   /* (the marsh's grass: fields\SWGRASS.png, dry brown and
                                                                     sage green - note 2026-12-15 at 2755 "maybe just do some grass that is both abit brown and abit swamp green colour") */
            tex[i] = t; }
        {   static int old = -1, lg = -1; int a = side ? 9 : 4, e = side ? 8 : 5; if (old < 0) { old = getenv("RR_OLDSIERRAWALK") != NULL; lg = getenv("RR_WALKLOG") != NULL; }   /* (the Sierra's roads out in the forest: no concrete footpath, the
                                                                     gravel shoulder it has elsewhere - user 2026-12-27 "can you change the sidewalk here to something more appropiate", 1400; RR_OLDSIERRAWALK=1 as before) */
            if (g_c3GroundTrack == 2 && ra->nground > C3_GGRAVEL && tex[a] == ra->ground0 + C3_GCONCRETE) {
                if (lg) LOG("walk k %d h %d side %d kind %d edge tex %d next %d ground0 %d cab %d", k, h, side, sk, tex[e], tex[side ? 10 : 3], ra->ground0, ra->ncab ? (int)C3_CabCode(ra, k, h, side) : -9);
                if (!old) { int b = side ? 10 : 3; if (tex[e] == tex[a]) tex[e] = ra->ground0 + C3_GGRAVEL; if (tex[b] == tex[a]) tex[b] = C3_SideCells(ra, s, k, h, side, C3_GWATER) ? ra->ground0 + C3_GGRAVEL : tex[side ? 11 : 2] >= ra->ground0 && tex[side ? 11 : 2] != tex[a] ? tex[side ? 11 : 2] : ra->ground0 + C3_GLAWN; tex[a] = ra->ground0 + C3_GGRAVEL; } } }   /* (the slabs' second band: what grows beyond it - the green grass and bushes - by the lake gravel up to its railing) */
        if (g_c3GroundTrack == 2 && !getenv("RR_OLDLAKESLABS")) { int a = side ? 9 : 4;   /* (the Sierra's lake road: a gravel shoulder inside its railing, not a bridge's concrete drawn out along the road - user 2026-12-27 "Fix ... 3") */
            if (ra->nground > C3_GGRAVEL && C3_IsBridgeTex(ra, tex[a])) tex[a] = ra->ground0 + C3_GGRAVEL; }
        if (g_c3GroundTrack == 2 && !getenv("RR_OLDREDHEDGE")) { int f = side ? 13 : 0;   /* (the Sierra: a wall of firs behind the bushes, not a clipped red hedge - user 2026-12-27 "Fix ... 4") */
            if (ra->forestTex && ra->nground > C3_GFOREST && tex[f] == ra->ground0 + C3_GSHRUB) tex[f] = ra->ground0 + C3_GFOREST; }
        {   static int old = -1; int a = side ? 9 : 4; if (old < 0) old = getenv("RR_OLDWALKSIDE") != NULL;   /* (a boardwalk's side to the road: its own planks, not a grey kerb - user 2026-12-27 "Do the side of it too i think its grey atm"; RR_OLDWALKSIDE=1 as before) */
            if (!old && ra->nground > C3_GBOARD && tex[a] == ra->ground0 + C3_GBOARD) tex[side ? 8 : 5] = tex[a]; }
    }
}

/* piece k's half h is a cross street (SEC_OPEN, kind flags 0x20: at road level, no sidewalk) */
static int C3_IsCross(const C3Course *c, int k, int h)
{
    const RoadSection *s;
    if (k < 0 || k >= c->n || (h && c->piece[k].layout != 2)) return 0;
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    return s->kind == SEC_OPEN && (s->kindFlags & 0x20);
}

/* facade height of piece k's half h on one side (0 = none: no piece, not SEC_OPEN, a cross street, no facade texture) */
/* more variety in a row of buildings (ra->ngen generated facades, world3d.inc W3GenFacades - urban tracks only): per block of 8 pieces on each side, every
   building gets one of the generated facades in place of the course's (shop fronts, offices, houses) and a height 1 .. 1.6 times the course's.  The same for every caller
   (C3_FacadeH compares neighbours with it: end walls where the heights differ) */
/* render3d.h's Hu (an integer hash of a float2's whole parts, 0..1): the gutter's drains are placed with it there, their kerb inlets here */
static float C3_Hu(double x, double y)
{   unsigned u = (unsigned)(int)x * 374761393u + (unsigned)(int)y * 668265263u; u = (u ^ (u >> 13)) * 1274126177u; u ^= u >> 16; return (u & 65535u) / 65535.0f; }
/* (the City set, ra->sign0 / nsign > 0 or its facades: CITY_SCENERY.md) buildings of 1 .. 6 pieces, not blocks of 8 - a new building starts at
   piece k where C3_Hu(k, side) < 0.36; its facade and its height (0.85 .. 1.9 times) from its first piece; no two neighbours alike */
static int C3_BldgStart(int k, int h, int side)
{   int j; for (j = k; j > k - 5; j--) if (C3_Hu(j, side * 7 + h * 3 + 0.5) < 0.36) return j; return j; }
#define C3_CITYSKY0 3863   /* (the City: level 3's finish - the skyscrapers rise from here ...) */
#define C3_CITYIND0 2010   /* (the City's level 2 - from past the suspension bridge (1868 .. 2003; user 2026-12-02 "make the industrial area start after the suspension bridge not before it") to level 2's finish: the docks and warehouses, C3_FacadeVary - user, 2026-12-01 "level 2 put more warehouse / industrial */
#define C3_CITYIND1 2840   /*  type buildings please. texture them too") */
static int C3_FacIndustrial(const RxAssets *ra, int fac)   /* 1 = facade texture fac is one of the City set's industrial fronts (hd\city\FAC40 .. FAC63: corrugated sheds, brick factories, depots) */
{   const char *nm; if (!ra || fac < ra->gen0 || fac >= ra->gen0 + ra->ngen) return 0;
    nm = ra->tex[fac].name; return !strncmp(nm, "CITYFC", 6) && ((atoi(nm + 6) >= 40 && atoi(nm + 6) < 52) || atoi(nm + 6) >= 64); }   /* (64 .. 71 more factories, 72 .. 79 fast food - user 2026-12-02) */
static int C3_FacNum(const RxAssets *ra, int fac)   /* the City set's facade number (hd\city\FAC<nn>), -1 for any other texture */
{   const char *nm; if (!ra || fac < ra->gen0 || fac >= ra->gen0 + ra->ngen) return -1; nm = ra->tex[fac].name; return strncmp(nm, "CITYFC", 6) ? -1 : atoi(nm + 6); }
static int C3_FacTower(const RxAssets *ra, int fac)   /* 1 = a skyscraper's front (hd\city\FAC52 .. FAC63: glass curtain walls, steel, concrete grids, art deco) */
{   const char *nm; if (!ra || fac < ra->gen0 || fac >= ra->gen0 + ra->ngen) return 0;
    nm = ra->tex[fac].name; return !strncmp(nm, "CITYFC", 6) && atoi(nm + 6) >= 52 && atoi(nm + 6) < 64; }
#define C3_CITYTOW0 4508   /* (the City's level 5 - level 4's finish .. level 5's: skyscrapers only, C3_FacadeVary - user, 2026-12-02 "In L5 there should be skyscrapers as buildings
                              instead of just buildings") */
#define C3_CITYSKY1 5417   /* (... to level 5's) */
static double g_c3ShopH;   /* (C3_SHOPH below: a shop floor's height) */
static double C3_ShopHInit(void) { g_c3ShopH = getenv("RR_OLDSHOPH") ? 520.0 : 380.0; return g_c3ShopH; }
#define C3_SHOPMIN 1.35   /* (the City set: a building at least this many shop floors tall - a low one had no shop floor of its own, the whole picture of 8 storeys squeezed into
                              its height: storeys and shop front half a man's height, user notes 2026-12-19 City 48 "some of the buildings ground level look too small";
                              RR_OLDSHOPH=1 as before) */
static void C3_FacadeVary0(const RxAssets *ra, int k, int h, int side, int *fac, double *fh);
static void C3_FacadeVary(const RxAssets *ra, int k, int h, int side, int *fac, double *fh)
{   C3_FacadeVary0(ra, k, h, side, fac, fh);
    if (ra->ngen > 0 && *fac >= 0 && ra->tex[ra->gen0].shopV > 0 && *fh > 0 && !getenv("RR_OLDSHOPH")) {
        double mn = C3_SHOPMIN * (g_c3ShopH > 0 ? g_c3ShopH : C3_ShopHInit()); if (*fh < mn) *fh = mn; } }
static void C3_FacadeVary0(const RxAssets *ra, int k, int h, int side, int *fac, double *fh)
{   unsigned u = (unsigned)((k + side * 3) / 8) * 2654435761u ^ (unsigned)(side * 40503 + h * 977 + 12345);
    if (ra->ngen <= 0 || *fac < 0) return;
    if (ra->tex[ra->gen0].shopV > 0) {   /* the City set */
        int b = C3_BldgStart(k, h, side), pb = C3_BldgStart(b - 1, h, side); unsigned v = (unsigned)b * 2654435761u ^ (unsigned)(side * 40503 + h * 977 + 777), w;
        v ^= v >> 15; v *= 2246822519u; v ^= v >> 13;
        w = (unsigned)pb * 2654435761u ^ (unsigned)(side * 40503 + h * 977 + 777); w ^= w >> 15; w *= 2246822519u; w ^= w >> 13;
        {   static const RxAssets *at; static int g0 = -1, ng = -1, ind[96], nind, oth[96], noth, tow[96], ntow;   /* (the industrial fronts, the skyscrapers and the others: once per set) */
            int f, ia, want;
            if (at != ra || g0 != ra->gen0 || ng != ra->ngen) { int i; at = ra; g0 = ra->gen0; ng = ra->ngen; nind = noth = ntow = 0;
                for (i = 0; i < ra->ngen && i < 96; i++) { if (C3_FacIndustrial(ra, ra->gen0 + i)) ind[nind++] = i; else if (C3_FacTower(ra, ra->gen0 + i)) tow[ntow++] = i; else oth[noth++] = i; } }
            if (g_c3GroundTrack == 1 && k >= C3_CITYTOW0 && k <= C3_CITYSKY1 + 40 && ntow > 0) {   /* level 5: a skyscraper - 3 .. 5.2 times the course's height, the farther in the taller */
                double t = (k - C3_CITYTOW0) / (double)(C3_CITYSKY1 - C3_CITYTOW0); if (t > 1) t = 1; if (t < 0) t = 0;
                f = tow[(v >> 8) % (unsigned)ntow]; if (ntow > 1 && f == tow[(w >> 8) % (unsigned)ntow]) f = tow[((v >> 8) + 1) % (unsigned)ntow];
                *fac = ra->gen0 + f; *fh *= 3.0 + 1.2 * t + ((v >> 20) % 100) / 100.0; return; }
            ia = g_c3GroundTrack == 1 && k >= C3_CITYIND0 && k <= C3_CITYIND1 && nind > 0;   /* (level 2: every building industrial - user, 2026-12-02 "for L2 i was expecting
                                                                                                industrial type buildings only until L3"; elsewhere none) */
            want = ia;
            if (want || !noth) { f = ind[(v >> 8) % (unsigned)nind];
                {   int tries = 0, ffok = ((v >> 5) % 32u) == 0 && ((w >> 5) % 32u) != 0;   /* (a fast food place one building in 32, never two side by side - user, 2026-12-02 "why is there so
                                                                                               many fast food places", then "can you do less fast food chains please"; the rest a factory, a warehouse) */
                    while (tries++ < 40 && ((C3_FacNum(ra, ra->gen0 + f) >= 72) != ffok || (nind > 1 && f == ind[(w >> 8) % (unsigned)nind]))) f = ind[((v >> 8) + tries * 7) % (unsigned)nind]; } }
            else { f = oth[(v >> 8) % (unsigned)noth]; if (noth > 1 && f == oth[(w >> 8) % (unsigned)noth]) f = oth[((v >> 8) + 1) % (unsigned)noth]; }   /* (not the one before) */
            *fac = ra->gen0 + f;
            if (C3_FacIndustrial(ra, *fac)) { *fh *= 0.55 + ((v >> 20) % 41) / 100.0; return; } }   /* (a warehouse: low - 0.55 .. 0.95 of the course's height) */
        *fh *= 0.85 + ((v >> 20) % 106) / 100.0;
        if (g_c3GroundTrack == 1 && k > C3_CITYSKY0) {   /* downtown: the buildings taller and taller from level 3's finish on to level 5's - one in four a skyscraper (user note
                                                            2026-11-29: "Between L3 and L5 can you maek the building skycrapers larger please") */
            double t = (k - C3_CITYSKY0) / (double)(C3_CITYSKY1 - C3_CITYSKY0); if (t > 1) t = 1; t = t * t * (3 - 2 * t);
            *fh *= 1.0 + 1.6 * t + (((v >> 4) & 3) == 0 ? 2.2 * t * (0.7 + ((v >> 6) % 60) / 100.0) : 0); }
        return; }
    u ^= u >> 15; u *= 2246822519u; u ^= u >> 13;
    *fac = ra->gen0 + (int)((u >> 8) % (unsigned)ra->ngen); *fh *= 1.0 + ((u >> 20) % 61) / 100.0; }
/* a footpath's texture (C3_SideWalk): row 0 the path, 1 the kerb face - from the sprite sets loaded nearest piece k that have it; -1 none */
static int C3_WalkTex(RxAssets *ra, const RoadSection *s, int k, int h, int side, int row)
{
    int w = C3_SideWalk(ra, s, k, h, side), r, d; unsigned code;
    if (!w) return -1;
    code = (unsigned)(w - 1);
    {   int jn = C3_NearSet(ra, k, h, 5, code, row, 1, 0); RxSet *st; unsigned t; int rw = row, x;
        if (jn == -1) return -1;
        if (jn >= 0 && (st = RX_SetFor(ra, jn, h, (int)(code >> 6) & 3)) && (t = RX_Lookup(st, 5, code, &rw, 1)) && (x = RX_TexIn(ra, st, t)) >= 0) return x; }   /* (else: the search) */
    for (r = 0; r < ra->next; r++) for (d = -1; d <= 1; d += 2) {
        int j = k + d * r, rw = row, x; RxSet *st; unsigned t;
        if ((r == 0 && d > 0) || j < 0 || j >= ra->next || !(st = RX_SetFor(ra, j, h, (int)(code >> 6) & 3))) continue;
        if ((t = RX_Lookup(st, 5, code, &rw, 1)) && (x = RX_TexIn(ra, st, t)) >= 0) return x;
    }
    return -1;
}
/* the facade chosen for piece k's side in the editor (RrcExtra.fac) into *fac: 1, else 0 (the course's own mix) */
static int C3_FacPick(RxAssets *ra, int k, int h, int side, int *fac)
{
    unsigned v; int x;
    if (!ra || !ra->ext || k < 0 || k >= ra->next || !((v = ra->ext[k].fac[h & 1][side & 1]) & RRC_BAND)) return 0;
    if (v & RRC_GEN) { if ((int)(v & 0xff) >= ra->ngen) return 0; *fac = ra->gen0 + (int)(v & 0xff); return 1; }
    {   RxSet *st = ra->ext[k].facSet[h & 1][side & 1] ? RX_SetById(ra, ra->ext[k].facSet[h & 1][side & 1]) : RX_SetFor(ra, k, h, (int)(v >> 8) & 3); unsigned t;
        if (!st || !(t = RX_Lookup(st, 1, (v >> 2) & 0xff, NULL, 0)) || (x = RX_TexIn(ra, st, t)) < 0) return 0;
        *fac = x; return 1; }
}
/* the forest buildings (user, 2026-11-26: "more types of houses/buildings ... suitable for sierra nevada red wood / forest type scenario. maybe cabins?"): painted from the
   Course Editor's Buildings list as RrcExtra.fac = RRC_BAND | RRC_GEN | (C3_CABGEN + kind) on a terrain side with buildings (C3_SideBld) - not a row of facades but houses
   standing apart, each on a lot of C3_CABLOT pieces (lot n = pieces n * C3_CABLOT ..): set back from the buildings' front line, a gable roof, a porch, windows that light up at
   night, snow on the roof when it snows.  kind C3_NCAB = the mix (each lot one of them by a hash, now and then none).  The materials: ground_art.h C3_CabinArt (tex[cab0 + C3C_*]) */
#define C3_CABGEN 0xC0   /* (RrcExtra.fac & 0xff: past any generated facade - C3_FacPick ignores it) */
#define C3_CABLOT 4   /* (~2650 units, 18 m - user, 2026-11-29 "fill up the large empty spaces between the cottages and houses", "bring the houses closer together": it was 5) */
static int C3_CabCode(const RxAssets *ra, int k, int h, int side)   /* piece k's forest building kind on that side (C3_NCAB the mix), -1 none */
{   unsigned v;
    if (!ra || !ra->ext || ra->ncab < C3_NCABCODE || k < 0 || k >= ra->next) return -1;
    v = ra->ext[k].fac[h & 1][side & 1];
    if ((v & (RRC_BAND | RRC_GEN)) != (RRC_BAND | RRC_GEN) || (int)(v & 0xff) < C3_CABGEN || (int)(v & 0xff) >= C3_CABGEN + C3_NCABCODE) return -1;
    return (int)(v & 0xff) - C3_CABGEN; }
static int C3_HouseCode(int code) { return code == C3_CAB_SUBURB || code == C3_CAB_HOUSE || code == C3_CAB_HOUSE2; }   /* (a lot painted as houses: C3_HousePush, the back row) */
static int C3_CabAt(const C3Course *c, const RxAssets *ra, int k, int h, int side)   /* the same where buildings stand there (C3_SideBld) */
{   const RoadSection *s;
    if (k < 0 || k >= c->n || (h && c->piece[k].layout != 2)) return -1;
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    return C3_SideBld(ra, s, k, h, side) ? C3_CabCode(ra, k, h, side) : -1; }
typedef struct C3CabPlan { int kind, start; double a0, W, D, sb, eave, rise, lot; unsigned s; } C3CabPlan;   /* (lot: the lot's length along the road, from a = -a0) */   /* a lot's building: from piece start + a0 along, W long, D deep, sb behind the front line */
static unsigned C3_CabRnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static void C3_GroundRows(C3Course *c, int k, int h, C3Row *r0, C3Row *r1);   /* below */
static double C3_RowHeight(const C3Row *r, double x);
static int C3_CabPlanAt(const C3Course *c, const RxAssets *ra, int k, int h, int side, C3CabPlan *P)   /* the building of the lot holding piece k (the same whichever piece asks); 0 none */
{   static const double dW[C3_NCABCODE] = { 1100, 860, 2000, 1400, 560, 0, 1700, 1800, 0, 1500, 720, 0, 2100, 2100, 0 }, dD[C3_NCABCODE] = { 850, 1150, 1250, 950, 380, 0, 760, 1100, 0, 1000, 560, 0, 1150, 1000, 0 },
                        dE[C3_NCABCODE] = { 360, 0, 720, 400, 330, 0, 0, 540, 0, 330, 300, 0, 330, 640, 0 }, dR[C3_NCABCODE] = { 300, 1000, 420, 260, 250, 0, 0, 220, 0, 240, 110, 0, 360, 340, 0 };
    int k0 = k - k % C3_CABLOT, j, code = -1, len = 0, kind; unsigned s; double room, f, slack;
    if (k < 0) return 0;
    P->start = -1;
    for (j = k0; j < k0 + C3_CABLOT; j++) { int cc = C3_CabAt(c, ra, j, h, side);
        if (P->start < 0) { if (cc >= 0) { P->start = j; code = cc; len = 1; } }
        else if (cc == code && j == P->start + len) len++; else break; }
    if (P->start < 0 || k < P->start || k >= P->start + len) return 0;
    s = (unsigned)k0 * 2654435761u ^ (unsigned)(side * 40503 + h * 977 + 4242); s ^= s >> 15; s *= 2246822519u; s ^= s >> 13;
    if (code != C3_CAB_MIX && code != C3_CAB_CAMP && code != C3_CAB_BEACHMIX && code != C3_CAB_SUBURB) kind = code;
    else if (code == C3_CAB_BEACHMIX) { unsigned r = C3_CabRnd(&s) % 100; kind = r < 62 ? C3_CAB_BEACH : r < 84 ? C3_CAB_SHACK : -1; }   /* (the beach: houses on stilts, a surf shack, an empty lot now and then) */
    else if (code == C3_CAB_SUBURB) { unsigned r = C3_CabRnd(&s) % 100; kind = r < 55 ? C3_CAB_HOUSE : r < 92 ? C3_CAB_HOUSE2 : -1; }   /* (the suburbs: bungalows, two-storey houses, hardly a gap) */
    else if (code == C3_CAB_CAMP) { unsigned r = C3_CabRnd(&s) % 100;   /* (the logging camp: log decks mostly, a sawmill, bunkhouses, woodsheds) */
        kind = r < 42 ? C3_CAB_LOGPILE : r < 56 ? C3_CAB_SAWMILL : r < 66 ? C3_CAB_LOG : r < 72 ? C3_CAB_LODGE : r < 82 ? C3_CAB_SHED : -1; }
    else { unsigned r = C3_CabRnd(&s) % 100; kind = r < 36 ? C3_CAB_LOG : r < 62 ? C3_CAB_AFRAME : r < 74 ? C3_CAB_LODGE : r < 82 ? C3_CAB_RANGER : r < 95 ? C3_CAB_SHED : -1; }   /* (hardly a lot empty now: user, 2026-11-29) */
    room = len * c->L - 180; P->lot = len * c->L;
    f = 0.92 + (C3_CabRnd(&s) % 1000) / 6250.0;
    if (kind == C3_CAB_LOGPILE && dW[kind] * f > room) f = room / dW[kind];   /* (a log deck: as long as the lot allows) */
    if (kind == C3_CAB_LOGPILE && room < 500) kind = -1;
    while (kind >= 0 && dW[kind] * f > room) kind = kind == C3_CAB_BEACH || kind == C3_CAB_HOUSE || kind == C3_CAB_HOUSE2 ? (dW[C3_CAB_SHACK] * f <= room ? C3_CAB_SHACK : -1) : kind == C3_CAB_SHACK ? -1 : kind == C3_CAB_SAWMILL ? C3_CAB_LOGPILE : kind == C3_CAB_LODGE || kind == C3_CAB_RANGER ? C3_CAB_LOG : kind == C3_CAB_LOG ? C3_CAB_AFRAME : kind == C3_CAB_AFRAME ? C3_CAB_SHED : -1;   /* (a short lot: a smaller one) */
    if (kind < 0) { P->kind = code == C3_CAB_BEACHMIX ? -2 : -1; P->s = s; return 0; }   /* (-2: an empty lot on the beach - its sand, C3_BeachYard) */
    P->kind = kind; P->W = dW[kind] * f; P->D = dD[kind] * (0.94 + (C3_CabRnd(&s) % 1000) / 8333.0); P->eave = dE[kind]; P->rise = dR[kind] * f;
    slack = room - P->W; P->a0 = 90 + slack * ((C3_CabRnd(&s) % 1000) / 1000.0);
    {   int hs = kind == C3_CAB_HOUSE || kind == C3_CAB_HOUSE2 || kind == C3_CAB_BEACH || kind == C3_CAB_SHACK; double mn = kind == C3_CAB_LOGPILE || kind == C3_CAB_SAWMILL ? 120 : hs ? 230 : 280, mx = hs ? 560 : 700;   /* (near the road - user, 2026-11-29 "bring them closer to the road": it was 340 .. 1460 - D) */
        if (mx > 1460 - P->D) mx = 1460 - P->D; P->sb = mn + (mx > mn ? (mx - mn) * ((C3_CabRnd(&s) % 1000) / 1000.0) : 0); }
    if (kind == C3_CAB_LOGPILE) {   /* (no log deck on a steep hillside: it stood level at the slope's middle, half of it in the air - user note 2026-12-15 Sierra 1284
                                                      "remove the logs on extreme hills they look like they are floating"; the ground under its footprint over 150 high: none; RR_OLDLOGHILL=1 as before) */
        static int old = -1; if (old < 0) old = getenv("RR_OLDLOGHILL") != NULL;
        if (!old) { double lo = 1e30, hi = -1e30, sg = side ? 1 : -1; int q;
            for (q = 0; q < len; q++) { int j = P->start + q, fb, pt, e; const RoadSection *ss = h ? &c->piece[j].halfB : &c->piece[j].halfA; C3Row g0, g1;
                if (j >= c->n || !(fb = C3_SideBld(ra, ss, j, h, side))) continue;
                pt = fb == 4 ? 2 : 2 + fb; C3_GroundRows((C3Course *)c, j, h, &g0, &g1);
                for (e = 0; e <= 3; e++) { const C3Frame *F = h ? c->frameB : c->frame; int m;   /* (the world's height: the road's own climb along the lot too - a level deck on a steep road hung in the air) */
                    double x = g0.u[side ? 8 + pt : 6 - pt] + sg * (P->sb + (e == 0 ? -340 : e == 3 ? P->D + 40 : P->D * (e - 1)));
                    for (m = 0; m < 2; m++) { double y = (m ? C3_RowHeight(&g1, x) : C3_RowHeight(&g0, x)) + (F && j + m < c->n ? F[j + m].y : 0); if (y < lo) lo = y; if (y > hi) hi = y; } } }
            if (getenv("RR_LOGHILLLOG") && lo < 1e29) LOG("world3d: log deck piece %d side %d ground %.0f..%.0f", P->start, side, lo, hi);
            if (hi - lo > 150) return 0; } }
    P->s = C3_CabRnd(&s);
    return 1; }
typedef struct C3Cab { C3Course *c; double p0, uf, sg; int t0, h, gk; C3Row gr[2]; double ys, yb; } C3Cab;   /* a building's frame: a along the road from p0, d away from the road from uf, y the world's height
                                                                     (h: the carriageway; gk / gr: the ground's rows last asked for - C3_CabGY; ys > 0: heights over yb times ys - a suburb house) */
static int g_c3CabRoad; static double g_c3CabU, g_c3CabY0, g_c3CabY1;   /* (a town building: it follows the road - its front g_c3CabU further out per unit along, its floor the footpath's height, from g_c3CabY0 by g_c3CabY1 a unit) */
static void C3_CabPt(const C3Cab *b, double a, double d, double y, float *o) {
    if (g_c3CabRoad) { C3_Point(b->c, b->p0 + a / b->c->L, b->uf + b->sg * d + g_c3CabU * a, 0, o); o[1] += (float)(g_c3CabY0 + g_c3CabY1 * a + y); return; }
    C3_Point(b->c, b->p0 + a / b->c->L, b->uf + b->sg * d, 0, o); o[1] = (float)(b->ys > 0 && y > b->yb ? b->yb + (y - b->yb) * b->ys : y); }
static int C3_PropSprite(C3Course *c, double pp, double x, double y, const char *name, int mirror);
/* a lot's yard solid (user note 2026-12-15 Peninsula 1177 "everything on the side is an obstacle that can harm bikers. also fences should stop the player like how safety rails are
   done"): its props, trees and the fence between lots C3_Obst; its front fence a barrier as the beach walls (c->sw: world3d.inc RR_CliffLimits holds the player off it, as a
   guard rail).  Not for the back row (g_c3CabBack: out of reach).  RR_OLDYARDSOLID=1 as before */
static int g_c3CabBack;
static int C3_YardSolid(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDYARDSOLID") != NULL; return !old && !g_c3CabBack; }
static void C3_CabObstAt(const C3Cab *b, double a, double d, double r) { if (C3_YardSolid()) C3_Obst(b->c, b->p0 + a / b->c->L, b->uf + b->sg * d, r); }
static void C3_CabFenceWall(const C3Cab *b, double a0, double a1, double d)   /* the front fence from a0 to a1 along the lot at depth d: a barrier on every piece it covers */
{   C3Course *c = b->c; int k, sd = b->sg > 0 ? 1 : 0; double u = b->uf + b->sg * d;
    if (!C3_YardSolid() || c->obH || !C3_ObRoom(c)) return;
    for (k = (int)floor(b->p0 + a0 / c->L); k <= (int)floor(b->p0 + a1 / c->L); k++) { double mid = (k + 0.5 - b->p0) * c->L; float *e;
        if (k < 0 || k >= c->n || mid < a0 || mid > a1) continue;   /* (a piece whose middle is in the run: the driveway's gap stays open) */
        e = c->sw[k][sd];
        if ((e[0] == 0 && e[1] == 0) || fabs(u) < fabs(e[0])) { e[0] = (float)u; e[1] = (float)u; } } }
static int C3_CabSprite(const C3Cab *b, double a, double d, double y, const char *name, int mirror)   /* the course's sprite `name` standing at (a, d) of a lot, its foot at world height y (C3_PropSprite) */
{   double pp = b->p0 + a / b->c->L, u = b->uf + b->sg * d; float o[3]; C3_Point(b->c, pp, u, 0, o);
    if (g_c3GroundTrack != 3) return 0;
    return C3_PropSprite(b->c, pp, u, y - o[1], name, mirror); }
static void C3_GroundRows(C3Course *c, int k, int h, C3Row *r0, C3Row *r1);   /* below (C3_GroundAt) */
static void C3_CabQ(const C3Cab *b, const double q[4][3], int tex, const float *uv, unsigned tint);
static double C3_RowHeight(const C3Row *r, double x);
static double C3_CabGY(C3Cab *b, double a, double d)   /* the ground's world height at (a, d) - the rows of its piece and the next, between them by how far along (a yard's fences, its props:
                                                          user, 2026-11-29 "the fences for the houses ... dont angle with the hills") */
{   double p = b->p0 + a / b->c->L, u = b->uf + b->sg * d, t; int k = (int)floor(p); float o[3];
    if (k < 0) k = 0; if (k > b->c->n - 1) k = b->c->n - 1; t = p - k; if (t < 0) t = 0; if (t > 1) t = 1;
    if (k != b->gk) { C3_GroundRows(b->c, k, b->h, &b->gr[0], &b->gr[1]); b->gk = k; }
    C3_Point(b->c, p, u, C3_RowHeight(&b->gr[0], u) * (1 - t) + C3_RowHeight(&b->gr[1], u) * t, o); return o[1]; }
static void C3_CabWall(const C3Cab *b, double a0, double d0, double yb0, double yt0, double a1, double d1, double yb1, double yt1, int tex, double rep, double u0, unsigned tint)   /* upright, (a0, d0) -> (a1, d1),
                                                                    its foot and top at each end their own (on a slope); the picture every rep units from the top down (u from u0 along), rep 0 = once */
{   double q[4][3] = { { a0, d0, yb0 }, { a1, d1, yb1 }, { a1, d1, yt1 }, { a0, d0, yt0 } }, len = sqrt((a1 - a0) * (a1 - a0) + (d1 - d0) * (d1 - d0)); float uv[8];
    if (rep > 0) { uv[0] = (float)(u0 / rep); uv[1] = (float)((yt0 - yb0) / rep); uv[2] = (float)((u0 + len) / rep); uv[3] = (float)((yt1 - yb1) / rep); uv[4] = uv[2]; uv[5] = 0; uv[6] = uv[0]; uv[7] = 0; }
    else { uv[0] = 0; uv[1] = 1; uv[2] = 1; uv[3] = 1; uv[4] = 1; uv[5] = 0; uv[6] = 0; uv[7] = 0; }
    C3_CabQ(b, q, tex, uv, tint); }
static void C3_CabBeam(const C3Cab *b, double a0, double d0, double a1, double d1, double w, double yb0, double yb1, double ht, int tex, double rep, unsigned tint)   /* a box w either side of
                                                                    (a0, d0) -> (a1, d1), its foot yb0 .. yb1 along it, ht high - a rail, a wall run on a slope */
{   double la = a1 - a0, ld = d1 - d0, l = sqrt(la * la + ld * ld), na, nd, P[4][2], q[4][3]; float uv[8];
    if (l < 1) return;
    na = -ld / l * w; nd = la / l * w;
    P[0][0] = a0 - na; P[0][1] = d0 - nd; P[1][0] = a1 - na; P[1][1] = d1 - nd; P[2][0] = a1 + na; P[2][1] = d1 + nd; P[3][0] = a0 + na; P[3][1] = d0 + nd;
    if (rep <= 0) rep = 1;
    C3_CabWall(b, P[0][0], P[0][1], yb0, yb0 + ht, P[1][0], P[1][1], yb1, yb1 + ht, tex, rep, 0, tint); C3_CabWall(b, P[1][0], P[1][1], yb1, yb1 + ht, P[2][0], P[2][1], yb1, yb1 + ht, tex, rep, 0, tint);
    C3_CabWall(b, P[2][0], P[2][1], yb1, yb1 + ht, P[3][0], P[3][1], yb0, yb0 + ht, tex, rep, 0, tint); C3_CabWall(b, P[3][0], P[3][1], yb0, yb0 + ht, P[0][0], P[0][1], yb0, yb0 + ht, tex, rep, 0, tint);
    q[0][0] = P[0][0]; q[0][1] = P[0][1]; q[0][2] = yb0 + ht; q[1][0] = P[1][0]; q[1][1] = P[1][1]; q[1][2] = yb1 + ht; q[2][0] = P[2][0]; q[2][1] = P[2][1]; q[2][2] = yb1 + ht; q[3][0] = P[3][0]; q[3][1] = P[3][1]; q[3][2] = yb0 + ht;
    uv[0] = 0; uv[1] = 0; uv[2] = (float)(l / rep); uv[3] = 0; uv[4] = uv[2]; uv[5] = (float)(2 * w / rep); uv[6] = 0; uv[7] = uv[5];
    C3_CabQ(b, q, tex, uv, tint); }
#define C3_CT(rgb) (0xfe000000u | (rgb))   /* (a textured face's tint: vertex alpha 254 - lit by the sun as a building's wall, its windows lit at night: render3d.h) */
static void C3_CabQ(const C3Cab *b, const double q[4][3], int tex, const float *uv, unsigned tint)
{   float P[4][3]; int i;
    for (i = 0; i < 4; i++) C3_CabPt(b, q[i][0], q[i][1], q[i][2], P[i]);
    if (tex < 0) { unsigned t2; double rp = 100; int m = C3_PbMat(tint, &t2, &rp);   /* (a flat-coloured part - log piles, posts, bins, crates: a material from its colour, C3_PbMat) */
        if (m >= 0) { double la = 0, lb = 0; float u2[8]; for (i = 0; i < 3; i++) { la += (q[1][i] - q[0][i]) * (q[1][i] - q[0][i]); lb += (q[3][i] - q[0][i]) * (q[3][i] - q[0][i]); }
            if (g_c3PbLogs && g_c3PbRa->ncab && m == g_c3PbRa->cab0 + C3C_BOARD) { m = g_c3PbRa->cab0 + C3C_LOGS; rp = 110; }
            la = sqrt(la) / rp; lb = sqrt(lb) / rp; u2[0] = 0; u2[1] = (float)lb; u2[2] = (float)la; u2[3] = (float)lb; u2[4] = (float)la; u2[5] = 0; u2[6] = 0; u2[7] = 0;
            C3_QuadTint(b->c, P[0], P[1], P[2], P[3], 0xffffffffu, m, u2, t2); }
        else C3_Quad(b->c, P[0], P[1], P[2], P[3], tint); }
    else C3_QuadTint(b->c, P[0], P[1], P[2], P[3], 0xffffffffu, b->t0 + tex, uv, tint); }
static void C3_CabRect(const C3Cab *b, double a0, double d0, double a1, double d1, double y0, double y1, int tex, double rep, double vref, unsigned tint)   /* upright, (a0, d0) -> (a1, d1),
                                                                    y0 .. y1; the picture every rep units (v from vref down), rep 0 = once */
{   double q[4][3] = { { a0, d0, y0 }, { a1, d1, y0 }, { a1, d1, y1 }, { a0, d0, y1 } }, len = sqrt((a1 - a0) * (a1 - a0) + (d1 - d0) * (d1 - d0)); float uv[8];
    if (rep > 0) { float u1 = (float)(len / rep), vb = (float)((vref - y0) / rep), vt = (float)((vref - y1) / rep); uv[0] = 0; uv[1] = vb; uv[2] = u1; uv[3] = vb; uv[4] = u1; uv[5] = vt; uv[6] = 0; uv[7] = vt; }
    else { uv[0] = 0; uv[1] = 1; uv[2] = 1; uv[3] = 1; uv[4] = 1; uv[5] = 0; uv[6] = 0; uv[7] = 0; }
    C3_CabQ(b, q, tex, uv, tint); }
static void C3_CabGable(const C3Cab *b, double a0, double d0, double a1, double d1, double y0, double y1, int tex, double rep, unsigned tint)   /* a triangle on (a0, d0) -> (a1, d1) at y0, its top at y1 */
{   double q[4][3] = { { a0, d0, y0 }, { a1, d1, y0 }, { (a0 + a1) * 0.5, (d0 + d1) * 0.5, y1 }, { (a0 + a1) * 0.5, (d0 + d1) * 0.5, y1 } }, len = sqrt((a1 - a0) * (a1 - a0) + (d1 - d0) * (d1 - d0));
    float uv[8]; uv[0] = 0; uv[1] = (float)((y1 - y0) / rep); uv[2] = (float)(len / rep); uv[3] = uv[1]; uv[4] = uv[2] * 0.5f; uv[5] = 0; uv[6] = uv[4]; uv[7] = 0;
    C3_CabQ(b, q, tex, uv, tint); }
static void C3_CabBox(const C3Cab *b, double a0, double a1, double d0, double d1, double y0, double y1, int tex, double rep, unsigned tint)   /* four sides and a top */
{   double q[4][3] = { { a0, d0, y1 }, { a1, d0, y1 }, { a1, d1, y1 }, { a0, d1, y1 } }; float uv[8];
    C3_CabRect(b, a0, d0, a1, d0, y0, y1, tex, rep, y1, tint); C3_CabRect(b, a1, d0, a1, d1, y0, y1, tex, rep, y1, tint);
    C3_CabRect(b, a1, d1, a0, d1, y0, y1, tex, rep, y1, tint); C3_CabRect(b, a0, d1, a0, d0, y0, y1, tex, rep, y1, tint);
    uv[0] = 0; uv[1] = 0; uv[2] = (float)((a1 - a0) / rep); uv[3] = 0; uv[4] = uv[2]; uv[5] = (float)((d1 - d0) / rep); uv[6] = 0; uv[7] = uv[5];
    C3_CabQ(b, q, tex, uv, tint); }
static void C3_CabRoof(const C3Cab *b, const double q[4][3], int tex, double rep, unsigned tint)   /* a roof plane: q eave, eave, ridge, ridge; snow on it (vertex alpha 250: only while it snows) */
{   double l = sqrt((q[1][0] - q[0][0]) * (q[1][0] - q[0][0]) + (q[1][1] - q[0][1]) * (q[1][1] - q[0][1])), sl = sqrt((q[3][0] - q[0][0]) * (q[3][0] - q[0][0]) + (q[3][1] - q[0][1]) * (q[3][1] - q[0][1]) + (q[3][2] - q[0][2]) * (q[3][2] - q[0][2]));
    double sn[4][3]; float uv[8]; int i;
    uv[0] = 0; uv[1] = (float)(sl / rep); uv[2] = (float)(l / rep); uv[3] = uv[1]; uv[4] = uv[2]; uv[5] = 0; uv[6] = 0; uv[7] = 0;
    C3_CabQ(b, q, tex, uv, tint);
    for (i = 0; i < 4; i++) { sn[i][0] = q[i][0]; sn[i][1] = q[i][1]; sn[i][2] = q[i][2] + (i < 2 ? 4 : 9); }
    C3_CabQ(b, sn, -1, NULL, 0xfaf2f4f8u); }
/* the Sierra's windows at night (user 2026-12-27 "at night can you light up random windows of the houses"): each one by its own dice, in its picture's u (8 x code more, half a unit in: the picture repeats) -
   1 dark, 2 lit, 3 a dim lamp, 4 a television; the shader (render3d.h) lights it */
static float C3_HsLit(const C3Cab *b, double x, double y)
{   unsigned h; if (!g_c3PbRa || !g_c3PbRa->houseHD) return 0; h = (unsigned)(int)(b->p0 * 256) * 2654435761u ^ (unsigned)(int)(x + 5000) * 2246822519u ^ (unsigned)(int)(y - b->p0 * 7) * 3266489917u ^ (unsigned)(b->sg > 0 ? 77 : 0); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h %= 100;
    return h < 46 ? 8.0f : h < 78 ? 16.0f : h < 93 ? 24.0f : 32.0f; }
static void C3_CabWin(const C3Cab *b, int alongA, double at, double on, double w, double y0, double y1, unsigned tint)   /* a window w wide centred at `at` on a wall: alongA - the wall runs along a at d = on, else along d at a = on (stood 3 out) */
{   float lt = C3_HsLit(b, at * 3 + on, y0);
    if (lt > 0) { double x0 = at - w * 0.5, x1 = at + w * 0.5, q[4][3] = { { alongA ? x0 : on, alongA ? on : x0, y0 }, { alongA ? x1 : on, alongA ? on : x1, y0 }, { alongA ? x1 : on, alongA ? on : x1, y1 }, { alongA ? x0 : on, alongA ? on : x0, y1 } }; float uv[8] = { 1, 1, 2, 1, 2, 0, 1, 0 }; int i;
        for (i = 0; i < 4; i++) uv[i * 2] += lt; C3_CabQ(b, q, C3C_WINDOW, uv, tint); return; }
    if (alongA) C3_CabRect(b, at - w * 0.5, on, at + w * 0.5, on, y0, y1, C3C_WINDOW, 0, 0, tint); else C3_CabRect(b, on, at - w * 0.5, on, at + w * 0.5, y0, y1, C3C_WINDOW, 0, 0, tint); }
static void C3_CabWinH(const C3Cab *b, int alongA, double at, double on, double w, double y0, double y1, unsigned tint)   /* (a house's window: C3C_HWIN) */
{   (void)tint; if (alongA) C3_CabRect(b, at - w * 0.5, on, at + w * 0.5, on, y0, y1, C3C_HWIN, 0, 0, C3_CT(0xffffffu)); else C3_CabRect(b, on, at - w * 0.5, on, at + w * 0.5, y0, y1, C3C_HWIN, 0, 0, C3_CT(0xffffffu)); }
static void C3_CabLog(const C3Cab *b, double a0, double a1, double d0, double d1, double y, double r, unsigned bark, int dark)   /* a log from (a0, d0) to (a1, d1), its middle at y: eight
                                                                    sides of bark, its sawn ends pale with a darker heart (dark: weathered ends) */
{   double la = a1 - a0, ld = d1 - d0, l = sqrt(la * la + ld * ld), pa, pd; double q[2][8][3]; int e, j;
    if (l < 1) return;
    if (C3_TimberOn(g_c3PbRa)) { double A[3], B[3]; A[0] = b->p0 + a0 / b->c->L; A[1] = b->uf + b->sg * d0; B[0] = b->p0 + a1 / b->c->L; B[1] = b->uf + b->sg * d1; A[2] = B[2] = b->ys > 0 && y > b->yb ? b->yb + (y - b->yb) * b->ys : y;
        C3_TimberLog(b->c, g_c3PbRa, A, B, r, (unsigned)(int)(a0 * 7 + d0 * 131 + y * 17 + b->p0 * 977), 10, 4, 8 | (dark ? 2 : 0)); return; }
    pa = -ld / l; pd = la / l;   /* (across the log, level) */
    for (e = 0; e < 2; e++) for (j = 0; j < 8; j++) { double t = j * 0.7853982, ca = cos(t) * r, sa = sin(t) * r;
        q[e][j][0] = (e ? a1 : a0) + pa * ca; q[e][j][1] = (e ? d1 : d0) + pd * ca; q[e][j][2] = y + sa; }
    for (j = 0; j < 8; j++) { int j2 = (j + 1) % 8; double f[4][3]; memcpy(f[0], q[0][j], sizeof f[0]); memcpy(f[1], q[1][j], sizeof f[0]); memcpy(f[2], q[1][j2], sizeof f[0]); memcpy(f[3], q[0][j2], sizeof f[0]);
        g_c3PbLogs = 1; C3_CabQ(b, f, -1, NULL, bark); g_c3PbLogs = 0; }
    for (e = 0; e < 2; e++) { double ea = e ? a1 : a0, ed = e ? d1 : d0, out = (e ? 1.5 : -1.5) / l;   /* (each end: the cut face, then the heart a little proud of it) */
        for (j = 0; j < 8; j++) { int j2 = (j + 1) % 8; double f[4][3] = { { ea, ed, y }, { q[e][j][0], q[e][j][1], q[e][j][2] }, { q[e][j2][0], q[e][j2][1], q[e][j2][2] }, { q[e][j2][0], q[e][j2][1], q[e][j2][2] } };
            C3_CabQ(b, f, -1, NULL, dark ? 0xff4a6680u : 0xff6c9ec8u);
            {   double g[4][3] = { { ea + la * out, ed + ld * out, y }, { ea + la * out + (q[e][j][0] - ea) * 0.45, ed + ld * out + (q[e][j][1] - ed) * 0.45, y + (q[e][j][2] - y) * 0.45 },
                                   { ea + la * out + (q[e][j2][0] - ea) * 0.45, ed + ld * out + (q[e][j2][1] - ed) * 0.45, y + (q[e][j2][2] - y) * 0.45 }, { 0, 0, 0 } };
                memcpy(g[3], g[2], sizeof g[3]); C3_CabQ(b, g, -1, NULL, dark ? 0xff3a526au : 0xff4e7ea8u); } } } }
/* the trees on a suburb house's front lawn (user, 2026-12-04 "in peninsula, in the suburbs can you make tree sprites to litter on the front lawns please, just do random
   ones"): the Peninsula's own tree and bush pictures, one to three a lot by the dice (now and then none), standing on the lawn between the front fence and the house - clear of the driveway
   (am, as C3_Cabin's yard) and the path to the door (dm).  Tree i of lot P: 1 and where (a along the lot, d from the house's front, the picture's name), else 0.
   Solid (C3_CabObst).  Test switch RR_NOLAWNTREES=1 */
static const char *const k_c3LawnTree[] = { "TREEJ3", "TREEL3", "TREEQ3", "TREEJ3", "TREEV", "TREEF3", "TREEL", "TREEV1", "TREEL3", "TREEF2", NULL };   /* (big, thick ones -
    user, 2026-12-04 "in the suburbs can you put some bigger trees sprites please like proper thick trees": no saplings or bushes; drawn C3_LAWNTREE_H0 .. + _HV high) */
#define C3_LAWNTREE_H0 1300.0
#define C3_LAWNTREE_HV 800.0
static int C3_LawnTree(const C3CabPlan *P, int i, double *a, double *d, unsigned *pick)
{   double W = P->W, la = -P->a0 + 40, lb = P->lot - P->a0 - 40, am, dm, hb0, hb1; unsigned s = P->s, q = P->s * 2654435761u ^ 0x7a3c91e5u; int gl = W > 1700, ge = (s >> 6) & 1, n, j;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOLAWNTREES") != NULL; if (off) return 0; }
    if (g_c3GroundTrack != 3 || !(P->kind == C3_CAB_HOUSE || P->kind == C3_CAB_HOUSE2) || P->sb < 280) return 0;   /* (a lawn deep enough for one) */
    hb0 = gl && !ge ? 620 : 0; hb1 = gl && ge ? W - 620 : W;
    am = gl ? (ge ? W - 300 : 300) : W * 0.5; dm = (hb0 + hb1) * 0.5 + (gl ? (ge ? -120 : 120) : 0);
    q ^= q >> 15; q *= 2246822519u; q ^= q >> 13; n = (int)(q % 100) < 8 ? 0 : (int)(q % 100) < 35 ? 1 : (int)(q % 100) < 75 ? 2 : 3;
    if (i >= n) return 0;
    for (j = 0; j < 16; j++) {   /* (a few throws for a clear spot) */
        q ^= q >> 15; q *= 2654435761u; q ^= q >> 13; q += 0x9e3779b9u * (unsigned)(i + 1);
        *a = la + 60 + (lb - la - 120) * ((q >> 4) % 1000) / 1000.0;
        *d = -P->sb + 150 + (P->sb - 260) * ((q >> 14) % 1000) / 1000.0;   /* (back from the front fence, short of the house) */
        if (fabs(*a - am) < 230 || fabs(*a - dm) < 120) continue;
        {   int e, clash = 0; for (e = 0; e < i && !clash; e++) { double a0, d0; unsigned p0; clash = C3_LawnTree(P, e, &a0, &d0, &p0) && fabs(a0 - *a) < 260; } if (clash) continue; }   /* (not on top of the ones before) */
        *pick = q >> 22; return 1; }
    return 0; }
/* the Sierra's houses' real parts (user 2026-12-27 "can you do the houses too please"; the materials: analysis\house3d\house.py): roofs with thickness, barge boards, ridge caps and rafter
   ends, frames and sills round the windows and doors, shutters, log ends crossing at a log cabin's corners, porch rails, chimney caps, skylights on the A-frames.  Not on the back rows (g_c3CabBack) */
static int C3_HsOn(void) { return g_c3PbRa && g_c3PbRa->houseHD && !g_c3CabBack; }
#define C3_HSTRIM C3_CT(0x5a84a8u)
static void C3_HsBar(const C3Cab *b, const double p[3], const double q[3], double wa, double wd, double wy, unsigned tint)   /* a beam from p to q, its section wa / wd / wy to each side (one of them 0: along it): four long faces */
{   double e[4][3]; int i, j;
    for (i = 0; i < 4; i++) { double s1 = i == 0 || i == 3 ? -1 : 1, s2 = i < 2 ? -1 : 1; if (wa == 0) { e[i][0] = 0; e[i][1] = s1 * wd; e[i][2] = s2 * wy; } else if (wd == 0) { e[i][0] = s1 * wa; e[i][1] = 0; e[i][2] = s2 * wy; } else { e[i][0] = s1 * wa; e[i][1] = s2 * wd; e[i][2] = 0; } }
    for (i = 0; i < 4; i++) { double f[4][3], l = 0; float uv[8]; int k = (i + 1) % 4; for (j = 0; j < 3; j++) { f[0][j] = p[j] + e[i][j]; f[1][j] = p[j] + e[k][j]; f[2][j] = q[j] + e[k][j]; f[3][j] = q[j] + e[i][j]; l += (q[j] - p[j]) * (q[j] - p[j]); }
        l = sqrt(l) / 240; uv[0] = 0.05f; uv[1] = (float)l; uv[2] = 0.2f; uv[3] = (float)l; uv[4] = 0.2f; uv[5] = 0; uv[6] = 0.05f; uv[7] = 0; C3_CabQ(b, f, C3C_BOARD, uv, tint); } }
static void C3_HsRoof(const C3Cab *b, const double q[4][3], unsigned trim, int rafters)   /* round a roof plane (C3_CabRoof's q: eave, eave, ridge, ridge): its underside 16 lower, boards along the eave and both slopes, rafter ends under the eave */
{   double u[4][3]; int i, j; float uv[8] = { 0, 1, 4, 1, 4, 0, 0, 0 };
    for (i = 0; i < 4; i++) { memcpy(u[i], q[i], sizeof u[i]); u[i][2] -= 16; }
    C3_CabQ(b, u, C3C_BOARD, uv, C3_CT(0x48606cu));
    for (i = 0; i < 3; i++) { static const int f[3] = { 0, 1, 3 }, t[3] = { 1, 2, 0 }; double p0[3], p1[3]; int al = fabs(q[f[i]][0] - q[t[i]][0]) > 1, ad = fabs(q[f[i]][1] - q[t[i]][1]) > 1; memcpy(p0, q[f[i]], sizeof p0); memcpy(p1, q[t[i]], sizeof p1); p0[2] -= 9; p1[2] -= 9;
        C3_HsBar(b, p0, p1, al ? 0 : 6, ad && !al ? 0 : 6, 15, trim); }
    for (i = 0; i < rafters; i++) { double t = (i + 0.5) / rafters, p0[3], p1[3]; int al = fabs(q[0][0] - q[1][0]) > 1; for (j = 0; j < 3; j++) { double ev = q[0][j] + (q[1][j] - q[0][j]) * t, ri = q[3][j] + (q[2][j] - q[3][j]) * t; p0[j] = ev + (ri - ev) * 0.01; p1[j] = ev + (ri - ev) * 0.16; } p0[2] -= 28; p1[2] -= 28;
        C3_HsBar(b, p0, p1, al ? 7 : 0, al ? 0 : 7, 11, C3_CT(0x486480u)); } }
static void C3_HsFrame(const C3Cab *b, int alongA, double at, double on, double out, double w, double y0, double y1, int door, unsigned trim, unsigned shut)   /* round an opening w wide at `at` on a wall at `on`, facing out (+-1): posts, head, sill; shutters (0: none) */
{   int i; double p[3], q[3], o = on + out * 7;
#define C3_HP(v, x, y) (v[alongA ? 0 : 1] = (x), v[alongA ? 1 : 0] = o, v[2] = (y))
    for (i = 0; i < 2; i++) { double x = at + (i ? 0.5 : -0.5) * (w + 14); C3_HP(p, x, y0 - 8); C3_HP(q, x, y1 + 8); C3_HsBar(b, p, q, alongA ? 9 : 10, alongA ? 10 : 9, 0, trim); }
    o = on + out * 10; C3_HP(p, at - w * 0.5 - 28, y1 + 12); C3_HP(q, at + w * 0.5 + 28, y1 + 12); C3_HsBar(b, p, q, alongA ? 0 : 14, alongA ? 14 : 0, 12, trim);
    if (!door) { o = on + out * 14; C3_HP(p, at - w * 0.5 - 24, y0 - 8); C3_HP(q, at + w * 0.5 + 24, y0 - 8); C3_HsBar(b, p, q, alongA ? 0 : 18, alongA ? 18 : 0, 8, trim); }
#undef C3_HP
    if (shut) for (i = 0; i < 2; i++) { double x0 = at + (i ? w * 0.5 + 20 : -w * 0.5 - 20 - w * 0.36), x1 = x0 + w * 0.36, oo = on + out * 6;
        if (alongA) C3_CabRect(b, x0, oo, x1, oo, y0 - 6, y1 + 6, C3C_BOARD, 130, y1, shut); else C3_CabRect(b, oo, x0, oo, x1, y0 - 6, y1 + 6, C3C_BOARD, 130, y1, shut); } }
static void C3_HsStub(const C3Cab *b, double a0, double d0, double a1, double d1, double y, double r, unsigned tint)   /* a peeled log's end sticking out of a corner, from (a0, d0) on the wall to (a1, d1): six sides, sawn (timberEndTex) */
{   double la = a1 - a0, ld = d1 - d0, l = sqrt(la * la + ld * ld), pa = -ld / l, pd = la / l; int j, et = g_c3PbRa->timberEndTex - 1; float o[6][3], uv[8];
    for (j = 0; j < 6; j++) { double t0 = j * 1.0471976, t1 = t0 + 1.0471976, q[4][3] = { { a0 + pa * cos(t0) * r, d0 + pd * cos(t0) * r, y + sin(t0) * r }, { a1 + pa * cos(t0) * r, d1 + pd * cos(t0) * r, y + sin(t0) * r }, { a1 + pa * cos(t1) * r, d1 + pd * cos(t1) * r, y + sin(t1) * r }, { a0 + pa * cos(t1) * r, d0 + pd * cos(t1) * r, y + sin(t1) * r } };
        double v0 = 0.125 - 0.10 * sin(t0), v1 = 0.125 - 0.10 * sin(t1); uv[0] = 0.1f; uv[1] = (float)v0; uv[2] = 0.35f; uv[3] = (float)v0; uv[4] = 0.35f; uv[5] = (float)v1; uv[6] = 0.1f; uv[7] = (float)v1; C3_CabQ(b, q, C3C_LOGS, uv, tint); C3_CabPt(b, q[1][0], q[1][1], q[1][2], o[j]); }
    if (et < 0) return;
    for (j = 0; j < 2; j++) { int k = j * 3, m; for (m = 0; m < 4; m++) { double t = (k + m) * 1.0471976; uv[m * 2] = (float)(0.25 + 0.21 * cos(t)); uv[m * 2 + 1] = (float)(0.25 + 0.21 * sin(t)); } C3_QuadTint(b->c, o[k], o[k + 1], o[(k + 2) % 6], o[(k + 3) % 6], 0xffffffffu, et, uv, C3_CT(0xe0f0ffu)); } }
static void C3_HsRail(const C3Cab *b, double a0, double a1, double d, double y, double ht, unsigned tint)   /* a porch rail along a at d: two rails, balusters every 46 */
{   int n = (int)((a1 - a0) / 46), i; double p[3], q[3]; if (a1 - a0 < 60) return;
    p[1] = q[1] = d; p[0] = a0; q[0] = a1; p[2] = q[2] = y + ht; C3_HsBar(b, p, q, 0, 9, 6, tint); p[2] = q[2] = y + 14; C3_HsBar(b, p, q, 0, 6, 5, tint);
    for (i = 1; i < n; i++) { double a = a0 + (a1 - a0) * i / n; C3_CabRect(b, a - 5, d - 3, a + 5, d - 3, y + 14, y + ht, C3C_BOARD, 240, y + ht, tint); } }
static void C3_HsCap(const C3Cab *b, double a0, double a1, double d0, double d1, double y)   /* a chimney's cap: a stone slab, two flues */
{   int i; C3_CabBox(b, a0 - 14, a1 + 14, d0 - 14, d1 + 14, y, y + 18, C3C_STONE, 160, C3_CT(0xc8d0d8u)); for (i = 0; i < 2; i++) { double a = a0 + (a1 - a0) * (i ? 0.72 : 0.28), d = (d0 + d1) * 0.5; C3_CabBox(b, a - 17, a + 17, d - 17, d + 17, y + 18, y + 62, C3C_STONE, 60, C3_CT(0x5878b0u)); } }
static unsigned C3_HsShut(unsigned s) { static const unsigned t[5] = { 0x5a7a4au, 0x3a48a0u, 0x8a6a48u, 0x4a6a98u, 0x68887au }; return C3_CT(t[(s >> 13) % 5]); }

/* a building of beach_mesh.h at b: its front's left corner at (0, 0, y0), sa / sd its scale along / back, mir > 0: mirrored in a width of mir; tn: walls, trim, roof, accent (0xRRGGBB as BGR); band: the bathing box's wall bands (NULL: walls) */
static void C3_Bh(const C3Cab *b, const C3BhQ *Q, int n, double y0, double sa, double sd, double mir, const unsigned *tn, const unsigned *band)
{   int i, j;
    for (i = 0; i < n; i++) { const C3BhQ *z = &Q[i]; double q[4][3]; float uv[8]; unsigned char ao[4]; int n0 = b->c->nv, m = k_c3BhMat[z->m & 7], tr = z->p[2][0] == z->p[3][0] && z->p[2][1] == z->p[3][1] && z->p[2][2] == z->p[3][2]; unsigned t = z->t < 4 ? tn[z->t] : z->t < 16 ? k_c3BhTint[z->t - 4] : band ? band[(z->t - 16) % 6] : tn[0]; float lt = 0;
        for (j = 0; j < 4; j++) { q[j][0] = z->p[j][0] * sa; if (mir > 0) q[j][0] = mir - q[j][0]; q[j][1] = z->p[j][1] * (z->p[j][1] > 0 ? sd : 1); q[j][2] = y0 + z->p[j][2]; uv[j * 2] = z->uv[j][0] / 100.0f; uv[j * 2 + 1] = z->uv[j][1] / 100.0f; ao[j] = z->ao[j]; }
        if (m == C3C_WINDOW) { lt = C3_HsLit(b, q[0][0] + q[1][0] + q[0][1] * 3, z->p[0][2]); for (j = 0; j < 4; j++) uv[j * 2] += lt; }   /* (each window lit by its own dice at night) */
        C3_CabQ(b, q, m, uv, C3_CT(t & 0xffffffu)); C3_BhShade(b->c, n0, ao, tr); } }
#define C3_BHN(a) a, (int)(sizeof a / sizeof a[0])
#include "town_mesh.h"
/* a model of town_mesh.h (as C3_Bh): its materials the tw0 pictures; row: which of SIGN.png's eight names (row2: the one right of the middle); du: SURF.png's column shift */
static void C3_Tw(const C3Cab *b, const C3BhQ *Q, int n, double y0, double sa, double sd, const unsigned *tn, const unsigned *band, int row, int row2, float du)
{   int i, j; const RxAssets *ra = b->c->skRa; C3Cab B = *b; B.t0 = ra->tw0 - 1;
    for (i = 0; i < n; i++) { const C3BhQ *z = &Q[i]; double q[4][3]; float uv[8]; int n0 = b->c->nv, m = z->m, tr = z->p[2][0] == z->p[3][0] && z->p[2][1] == z->p[3][1] && z->p[2][2] == z->p[3][2];
        unsigned t = z->t < 4 ? tn[z->t] : z->t < 16 ? k_c3BhTint[z->t - 4] : band ? band[(z->t - 16) % 6] : tn[0];
        for (j = 0; j < 4; j++) { q[j][0] = z->p[j][0] * sa; q[j][1] = z->p[j][1] * (z->p[j][1] > 0 ? sd : 1); q[j][2] = y0 + z->p[j][2]; uv[j * 2] = z->uv[j][0] / 100.0f; uv[j * 2 + 1] = z->uv[j][1] / 100.0f; }
        if (m == 9) for (j = 0; j < 4; j++) { if (b->sg > 0) uv[j * 2] = 1 - uv[j * 2]; uv[j * 2 + 1] += 0.125f * (z->p[0][0] > 700 ? row2 : row); }   /* (a sign: read from the road on either side) */
        else if (m == 12) for (j = 0; j < 4; j++) uv[j * 2] += du;
        else if (m == 6) { unsigned h = (unsigned)(int)(b->p0 * 256) * 2654435761u ^ (unsigned)(z->p[0][0] + 5000 + z->p[0][1] * 3) * 2246822519u ^ (unsigned)z->p[0][2] * 3266489917u ^ (unsigned)(b->sg > 0 ? 77 : 0); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h %= 100;
            for (j = 0; j < 4; j++) uv[j * 2] += h < 46 ? 8.0f : h < 78 ? 16.0f : h < 93 ? 24.0f : 32.0f; }   /* (each window lit by its own dice at night: C3_HsLit) */
        C3_CabQ(&B, q, m, uv, C3_CT(t & 0xffffffu)); C3_BhShade(b->c, n0, z->ao, tr); if (g_c3CabRoad) for (j = n0; j < b->c->nv; j++) { unsigned v = b->c->v[j].rgba, w = v & 0xff000000u; int s; for (s = 0; s < 24; s += 8) { unsigned g = ((v >> s) & 255) * (g_c3CabRoad == 1 ? 16 : 13) / 10; w |= (g > 255 ? 255 : g) << s; } b->c->v[j].rgba = w; }   /* (the town's fronts mostly face away from the sun) */
        if (m == 10) for (j = n0; j < b->c->nv; j++) b->c->v[j].rgba = (b->c->v[j].rgba & 0xffffffu) | C3_CUTV; } }   /* (the iron lace: not a wall - its edges took a window's lights at night) */
static int C3_SurfRack(C3Course *c, double pp, double x, double y, double sg, unsigned s)   /* four surfboards in a timber rack, their noses leaning away from the road; 0: no pictures */
{   C3Cab b; float o[3]; static const unsigned tn[4] = { 0xffffffu, 0xf8f8f8u, 0xffffffu, 0xffffffu };
    if (!c->skRa || !c->skRa->tw0 || getenv("RR_OLDSURFRACK")) return 0;
    memset(&b, 0, sizeof b); b.c = c; b.sg = sg; b.p0 = pp; b.uf = x; b.gk = -1; C3_Point(c, pp, x, y, o);
    C3_Tw(&b, C3_BHN(k_c3Tw_rack), o[1], 1, 1, tn, NULL, 0, 0, (float)((s >> 5) % 4) * 0.25f); return 1; }
/* the Napa Valley's town: old-time buildings of a country main street, modelled in Blender (user 2026-12-27 "make a new buildings there. they are old timey sorts of buildings" with two photographs; analysis\oop3d\town.py) - lots of
   about 1400 along each unbroken stretch of street; the building with its lot's first piece.  RR_OLDTOWN=1 the course's flat fronts as before */
static int C3_InnerSide(const C3Course *c, int k, int h); static int C3_IsCross(const C3Course *c, int k, int h);
static int C3_TownPiece(C3Course *c, RxAssets *ra, int k, int h, int side)
{   static int old = -1; const RoadSection *s; if (old < 0) old = getenv("RR_OLDTOWN") != NULL;
    if (old || g_c3GroundTrack != 4 || !ra || !ra->tw0 || k < 0 || k >= c->n - 1 || (h && c->piece[k].layout != 2)) return 0;
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    if (C3_SideKind(ra, s, k, h, side) != SEC_OPEN || (s->kindFlags & 0x20) || (c->piece[k].layout == 2 && C3_InnerSide(c, k, h) == side)) return 0;
    return RX_SideTex(ra, s, k, h, side, 0) >= 0 && RX_FacadeHeight(ra, s, k, h, side) > 0; }
static int C3_TownLot(C3Course *c, RxAssets *ra, int k, int h, int side, int *a, int *b)   /* piece k's lot *a .. *b - 1; its number along the street */
{   int s = k, e = k + 1, n0 = (int)(1400 / c->L + 0.5), i, n, q = 0; if (n0 < 1) n0 = 1;
    while (k - s < 400 && C3_TownPiece(c, ra, s - 1, h, side)) s--; while (e - k < 60 && C3_TownPiece(c, ra, e, h, side)) e++;
    for (i = s; i < e; i += n, q++) { unsigned r = ((unsigned)i * 2654435761u ^ (unsigned)(side * 40503 + h * 977)) * 2246822519u; n = n0 + (n0 > 2 ? (int)((r >> 20) % 3) - 1 : 0); if (e - i - n < (n0 + 1) / 2) n = e - i; if (k < i + n) { *a = i; *b = i + n; return q + (int)(s % 6); } }
    *a = k; *b = k + 1; return q; }
static void C3_Town(C3Course *c, RxAssets *ra, int k, int h, int side, double o0, double pa, double x0, double y0)   /* the lot's building, on its first piece (pa: where it starts - a corner cut off; x0, y0: the footpath's outer edge there) */
{   static const struct { const C3BhQ *q; int n; double top; unsigned char post[8]; } M[7] = {
        { C3_BHN(k_c3Tw_store), 540, { 1, 29, 56, 84, 112, 139 } }, { C3_BHN(k_c3Tw_pub), 700, { 0, 28, 56, 84, 112, 140 } }, { C3_BHN(k_c3Tw_works), 540, { 0 } }, { C3_BHN(k_c3Tw_shops), 500, { 1, 23, 47, 70, 93, 117, 139 } },
        { C3_BHN(k_c3Tw_bank), 780, { 0 } }, { C3_BHN(k_c3Tw_hall), 620, { 0 } }, { C3_BHN(k_c3Tw_back), 1060, { 0 } } };
    static const unsigned wl[6][4] = { { 0xb4deecu, 0xc0d8e0u, 0xa8c8b8u, 0x9cc0e4u }, { 0xffffffu, 0xffffffu, 0xffffffu, 0xffffffu }, { 0xba965au, 0x9ab4c8u, 0x7a9c80u, 0x9ccce0u }, { 0xbed6ceu, 0xa8d8f0u, 0xd8d0b8u, 0xc0ccdcu }, { 0xa4cee2u, 0xc8d8dcu, 0xb8c8d8u, 0xb0d0c8u }, { 0xffffffu, 0xffffffu, 0xffffffu, 0xffffffu } },
        tr[6][4] = { { 0x2a309cu, 0x44603au, 0xe4f0f4u, 0x26288cu }, { 0xd0e6eeu, 0xdcecf0u, 0x4a6a44u, 0xd0e6eeu }, { 0xdcf0f4u, 0xdcf0f4u, 0xdcf0f4u, 0x303a90u }, { 0xe4f0f4u, 0x2a309cu, 0x5a4430u, 0xe4f0f4u }, { 0xdcecf4u, 0xe4f0f4u, 0xdcecf4u, 0xe4f0f4u }, { 0xc4e0ecu, 0xc4e0ecu, 0xc4e0ecu, 0xc4e0ecu } },
        ac[4] = { 0x202480u, 0x345038u, 0x684832u, 0x2c3c68u }, rf[4] = { 0x546ea8u, 0x4c5c8cu, 0xa0a8acu, 0x6888b4u };   /* (0xBBGGRR; the tin roofs rusty) */
    static const unsigned char sr[6][4] = { { 0, 4, 0, 6 }, { 1, 1, 1, 1 }, { 4, 2, 4, 2 }, { 3, 5, 6, 2 }, { 5, 6, 5, 6 }, { 7, 7, 7, 7 } }, sr2[4] = { 6, 2, 3, 5 };
    int a, b, q = C3_TownLot(c, ra, k, h, side, &a, &b), kd, i, e, kf; C3Cab B; unsigned tn[4], r; const RoadSection *s, *s1; double W, pb, xe, ye, sa, dep;
    if (a != k) return;
    e = b - 1; s = h ? &c->piece[e].halfB : &c->piece[e].halfA; s1 = h && c->piece[b].layout == 2 ? &c->piece[b].halfB : &c->piece[b].halfA; pb = b;
    kf = (s->kindFlags & 0x18) != 0; if (kf && C3_IsCross(c, b, h)) { double f = fabs(s->shoulderW[side] / 256.0); pb = b - (f > 1 ? 1 : f); }
    xe = (side ? s1->outerR : s1->outerL) + o0; if (c->piece[b].layout != c->piece[k].layout || C3_IsCross(c, b, h)) xe = (side ? s->outerR : s->outerL) + o0;
    ye = C3_IsCross(c, b, h) ? s->shoulderH[side] : s1->shoulderH[side]; if (ye <= 0) ye = y0;
    W = (pb - pa) * c->L; if (W < 200) return;
    sa = W / 1400; r = (unsigned)(k * 7 + side) * 2654435761u; r ^= r >> 15; r *= 2246822519u; r ^= r >> 13; kd = (q + side * 3 + (q / 6) * 2) % 6;
    if (sa < 0.6 && (kd == 1 || kd == 4 || kd == 5)) kd = kd == 1 ? 0 : kd == 4 ? 2 : 3;   /* (a narrow lot: a shop) */
    tn[0] = wl[kd][(r >> 3) & 3]; tn[1] = tr[kd][(r >> 3) & 3]; tn[2] = rf[(r >> 6) & 3]; tn[3] = ac[(r >> 9) & 3]; if (tn[3] == tn[1]) tn[3] = 0x345038u;
    memset(&B, 0, sizeof B); B.c = c; B.sg = side ? 1 : -1; B.p0 = pa; B.uf = x0; B.h = h; B.gk = -1; g_c3CabRoad = 1; g_c3CabU = (xe - x0) / W; g_c3CabY0 = y0; g_c3CabY1 = (ye - y0) / W;
    C3_Tw(&B, M[kd].q, M[kd].n, 0, sa, 1, tn, NULL, sr[kd][(r >> 12) & 3], kd == 3 ? sr2[(r >> 14) & 3] : sr[kd][(r >> 12) & 3], 0);
    if ((r >> 17) % 100 < 62) { C3Cab K = B; K.uf += K.sg * (1620.0 + (r >> 20) % 300); K.p0 += ((int)((r >> 24) % 60) - 30) * 5 / c->L; tn[2] = 0x505458u; C3_Tw(&K, M[6].q, M[6].n, -20, sa * 0.9, 1, tn, NULL, 0, 0, 0); }   /* (more of the town behind it) */
    {   int g = 0; double q[4][3], D = 1640, L0; float uv[8]; C3Cab F = B; F.t0 = ra->tw0 - 1;   /* the ground between and behind the buildings: a paved yard (the course has none there: black); an alley before this lot with it */
        while (g < 8 && a - g - 1 >= 0 && !C3_TownPiece(c, ra, a - g - 1, h, side) && !C3_IsCross(c, a - g - 1, h) && C3_SideKind(ra, h ? &c->piece[a - g - 1].halfB : &c->piece[a - g - 1].halfA, a - g - 1, h, side) == SEC_OPEN) g++;
        if (g >= 8) g = 0; L0 = -g * c->L;
        q[0][0] = L0; q[0][1] = 0; q[1][0] = W; q[1][1] = 0; q[2][0] = W; q[2][1] = D; q[3][0] = L0; q[3][1] = D; for (i = 0; i < 4; i++) { q[i][2] = 3; uv[i * 2] = (float)((q[i][0] - L0) / 300); uv[i * 2 + 1] = (float)(q[i][1] / 300); }
        C3_CabQ(&F, q, 8, uv, C3_CT(0x808a90u)); }
    for (i = 0; i < 8 && M[kd].post[0] + M[kd].post[1] > 0; i++) if (i == 0 || M[kd].post[i]) C3_Obst(c, pa + M[kd].post[i] * 10 * sa / c->L, x0 - B.sg * 184, 8);   /* (the verandah's posts) */
    dep = 1000;
    if (c->recBldg) {   /* (its footprint: its shadow) */
        if (c->nbldg == c->capBldg) { int nc = c->capBldg ? c->capBldg * 2 : 1024; C3Bldg *nb = (C3Bldg *)realloc(c->bldg, sizeof(C3Bldg) * nc); if (nb) { c->bldg = nb; c->capBldg = nc; } }
        if (c->nbldg < c->capBldg) { C3Bldg *Bd = &c->bldg[c->nbldg++]; C3_CabPt(&B, 0, 0, 0, Bd->f[0]); C3_CabPt(&B, 0, dep, 0, Bd->f[1]); C3_CabPt(&B, W, dep, 0, Bd->f[2]); C3_CabPt(&B, W, 0, 0, Bd->f[3]); Bd->h = (float)M[kd].top; Bd->piece = k; } }
    g_c3CabRoad = 0; }
static void C3_BathBoxNew(C3Course *c, double pp, double x, double y, unsigned wall, unsigned door, unsigned trim, int pat, double fs)
{   C3Cab b; float o[3]; unsigned tn[4], bd[6]; int i;
    memset(&b, 0, sizeof b); b.c = c; b.sg = -fs; b.p0 = pp - 150 / c->L; b.uf = x + fs * 270; b.t0 = c->skRa->cab0; b.gk = -1; C3_Point(c, pp, x, y, o);
    tn[0] = wall; tn[1] = 0xf8f8f8u; tn[2] = 0xe8ecf0u; tn[3] = door;
    for (i = 0; i < 6; i++) bd[i] = pat == 1 ? (i & 1 ? trim : wall) : pat == 2 ? (i < 3 ? (door == 0xfff4f4f4u ? trim : 0xf4f4f4u) : wall) : pat == 3 ? (i == 0 || i == 5 ? trim : wall) : wall;   /* (stripes, two-tone, a band at the foot and the head, plain) */
    if (c->skRa->tw0 && !getenv("RR_OLDHUT")) C3_Tw(&b, C3_BHN(k_c3Tw_hut), o[1] + 6, 1, 1, tn, bd, 0, 0, 0);   /* (user 2026-12-27 "fix 6 blender the huts") */
    else C3_Bh(&b, C3_BHN(k_c3Bh_bath), o[1] + 6, 1, 1, 0, tn, bd); C3_Obst(c, pp, x, 120); }

static void C3_Cabin(C3Course *c, RxAssets *ra, const C3CabPlan *P, int h, int side, double uf, double hr)   /* the lot's building (built with its first piece) - uf, hr: the front line's lateral and height there */
{   C3Cab B; double W = P->W, D = P->D, fl, foot, ymin = 1e30, ymax = -1e30, E, R; unsigned s = P->s; int i; const unsigned WH = C3_CT(0xffffffu);
    B.c = c; B.sg = side ? 1 : -1; B.p0 = P->start + P->a0 / c->L; B.uf = uf + B.sg * P->sb; B.t0 = ra->cab0; B.h = h; B.gk = -1; B.ys = 0; B.yb = 0;
    if (!g_c3CabBack) {   int ia, id; double rr = (W > D ? W : D) / 5.0 + 20; for (ia = 0; ia < 3; ia++) for (id = 0; id < 3; id++) C3_Obst(c, B.p0 + (ia + 0.5) * W / 3.0 / c->L, B.uf + B.sg * (id + 0.5) * D / 3.0, rr); }   /* (the cabin solid - user 2026-12-13 "all props ... should act like obstacles") */
    for (i = 0; i < 6; i++) { float o[3]; double a = i & 1 ? W + 40 : -40, d = i < 2 ? -340 : i < 4 ? 0 : D + 40; C3_Point(c, B.p0 + a / c->L, B.uf + B.sg * d, hr, o); if (o[1] < ymin) ymin = o[1]; if (o[1] > ymax) ymax = o[1]; }
    fl = ymax + 30; foot = ymin - 60; E = fl + P->eave; R = E + P->rise;
    if (P->kind == C3_CAB_LOG || P->kind == C3_CAB_LODGE || P->kind == C3_CAB_RANGER) {
        static const unsigned logT[3] = { 0xffffffu, 0xd0dce8u, 0xa4b8ccu }, lodT[3] = { 0x4a6a8cu, 0x50708cu, 0x5a7890u };   /* (ABGR: honey logs, darker, weathered; the lodge's redwood boards) */
        int kd = P->kind, wallT = kd == C3_CAB_LOG ? C3C_LOGS : C3C_BOARD; double rep = kd == C3_CAB_LOG ? 176 : 240, oh = 70, sl = P->rise / (D * 0.5);
        unsigned wt = C3_CT(kd == C3_CAB_LOG ? logT[s % 3] : kd == C3_CAB_LODGE ? lodT[s % 3] : 0x587c9cu), roofT, winT = kd == C3_CAB_RANGER ? C3_CT(0x90c8a0u) : WH; int roofX;
        roofX = kd == C3_CAB_RANGER ? C3C_METAL : kd == C3_CAB_LOG && (s >> 7) % 3 == 0 ? C3C_METAL : C3C_SHINGLE;
        roofT = kd == C3_CAB_RANGER ? C3_CT(0x3c6a46u) : roofX == C3C_METAL ? C3_CT((s >> 9) & 1 ? 0x46704au : 0x2a347au) : WH;
        C3_CabBox(&B, -20, W + 20, -20, D + 20, foot, fl, C3C_STONE, 160, WH);   /* the foundation, down to the lowest ground */
        C3_CabRect(&B, 0, 0, W, 0, fl, E, wallT, rep, E, wt); C3_CabRect(&B, W, 0, W, D, fl, E, wallT, rep, E, wt);
        C3_CabRect(&B, W, D, 0, D, fl, E, wallT, rep, E, wt); C3_CabRect(&B, 0, D, 0, 0, fl, E, wallT, rep, E, wt);
        C3_CabGable(&B, W, 0, W, D, E, R, wallT, rep, wt); C3_CabGable(&B, 0, D, 0, 0, E, R, wallT, rep, wt);
        {   double qf[4][3] = { { -oh, -oh, E - oh * sl }, { W + oh, -oh, E - oh * sl }, { W + oh, D * 0.5, R + 6 }, { -oh, D * 0.5, R + 6 } };
            double qb[4][3] = { { W + oh, D + oh, E - oh * sl }, { -oh, D + oh, E - oh * sl }, { -oh, D * 0.5, R + 6 }, { W + oh, D * 0.5, R + 6 } };
            C3_CabRoof(&B, qf, roofX, roofX == C3C_METAL ? 128 : 200, roofT); C3_CabRoof(&B, qb, roofX, roofX == C3C_METAL ? 128 : 200, roofT);
            C3_CabRect(&B, -oh, -oh, W + oh, -oh, E - oh * sl - 18, E - oh * sl, C3C_BOARD, 240, E, C3_CT(0x6a8098u)); C3_CabRect(&B, W + oh, D + oh, -oh, D + oh, E - oh * sl - 18, E - oh * sl, C3C_BOARD, 240, E, C3_CT(0x6a8098u)); }   /* (the fascia boards) */
        if (kd == C3_CAB_LODGE) C3_CabBox(&B, -170, -10, D * 0.5 - 120, D * 0.5 + 120, foot, R + 170, C3C_STONE, 160, WH);   /* the chimney: outside the end wall */
        else if (kd == C3_CAB_LOG) C3_CabBox(&B, W - 270, W - 140, D * 0.62, D * 0.62 + 130, E - 60, R + 140, C3C_STONE, 160, WH);   /* (through the back slope) */
        else C3_CabBox(&B, W * 0.3, W * 0.3 + 40, D * 0.7, D * 0.7 + 40, E, R + 90, C3C_METAL, 64, C3_CT(0x383838u));   /* (a stovepipe) */
        {   double pa = kd == C3_CAB_LODGE ? -40 : kd == C3_CAB_RANGER ? W * 0.3 : W * 0.12, pb = kd == C3_CAB_LODGE ? W + 40 : kd == C3_CAB_RANGER ? W * 0.7 : W * 0.88, pd = kd == C3_CAB_LODGE ? 320 : 240;
            int np = kd == C3_CAB_LODGE ? 6 : 3, j; double py = kd == C3_CAB_LODGE ? fl + 330 : E - 70;   /* (under the main roof's eave, not through it) */   /* the porch: a deck, posts, its own roof under the eaves */
            C3_CabBox(&B, pa, pb, -pd, 0, fl - 34, fl, C3C_BOARD, 240, C3_CT(0x7090a8u));
            C3_CabBox(&B, (pa + pb) * 0.5 - 130, (pa + pb) * 0.5 + 130, -pd - 90, -pd, foot, fl - 60, C3C_STONE, 160, WH);   /* (a step) */
            for (j = 0; j < np; j++) { double a = pa + 24 + (pb - pa - 48) * j / (np - 1); C3_CabBox(&B, a - 12, a + 12, -pd + 6, -pd + 30, fl, py - 80.0 * (pd - 6) / (pd + 40) - 6, C3C_BOARD, 240, C3_CT(0x5a7088u)); }   /* (each post up to the porch roof where it stands - it slopes down outwards: user note 2026-11-26 "the wood is sticking through the roof") */
            {   double q[4][3] = { { pa - 30, -pd - 40, py - 80 }, { pb + 30, -pd - 40, py - 80 }, { pb + 30, 0, py }, { pa - 30, 0, py } }; C3_CabRoof(&B, q, roofX, roofX == C3C_METAL ? 128 : 200, roofT); } }
        C3_CabRect(&B, W * 0.5 - 75, -3, W * 0.5 + 75, -3, fl, fl + 272, C3C_DOOR, 0, 0, WH);   /* the door, the windows */
        if (C3_HsOn()) { unsigned tr = kd == C3_CAB_LODGE ? C3_CT(0x486c94u) : kd == C3_CAB_RANGER ? C3_CT(0xb8d4dcu) : C3_CT(0x4a749cu), sh = kd == C3_CAB_RANGER ? 0 : C3_HsShut(s), pt = kd == C3_CAB_LODGE ? C3_CT(0x5c84a8u) : C3_CT(0x6890b0u); int j, rf = (int)(W / 130);
            double qf[4][3] = { { -oh, -oh, E - oh * sl }, { W + oh, -oh, E - oh * sl }, { W + oh, D * 0.5, R + 6 }, { -oh, D * 0.5, R + 6 } }, qb[4][3] = { { W + oh, D + oh, E - oh * sl }, { -oh, D + oh, E - oh * sl }, { -oh, D * 0.5, R + 6 }, { W + oh, D * 0.5, R + 6 } };
            C3_HsRoof(&B, qf, tr, rf); C3_HsRoof(&B, qb, tr, 0);
            {   double p[3], q[3]; p[0] = -oh - 6; q[0] = W + oh + 6; p[1] = q[1] = D * 0.5; p[2] = q[2] = R + 10; C3_HsBar(&B, p, q, 0, 16, 8, roofX == C3C_METAL ? roofT : C3_CT(0x486078u)); }   /* (the ridge) */
            C3_HsFrame(&B, 1, W * 0.5, -3, -1, 150, fl, fl + 272, 1, tr, 0);
            if (kd == C3_CAB_LODGE) { for (i = 0; i < 4; i++) { double a = W * (0.14 + 0.24 * i); if (fabs(a - W * 0.5) > 150) C3_HsFrame(&B, 1, a, -3, -1, 190, fl + 110, fl + 280, 0, tr, sh); C3_HsFrame(&B, 1, a, -3, -1, 190, fl + 420, fl + 600, 0, tr, sh); }
                C3_HsFrame(&B, 0, D * 0.25, W + 3, 1, 170, fl + 420, fl + 600, 0, tr, sh); C3_HsFrame(&B, 0, D * 0.75, W + 3, 1, 170, fl + 110, fl + 280, 0, tr, sh);
                C3_CabRect(&B, 0, -9, W, -9, fl, fl + 84, C3C_STONE, 160, fl + 84, WH); C3_CabRect(&B, W + 9, 0, W + 9, D, fl, fl + 84, C3C_STONE, 160, fl + 84, WH);   /* (stone to the window sills) */
                {   double p[3] = { -8, -12, fl + 366 }, q[3] = { W + 8, -12, fl + 366 }; C3_HsBar(&B, p, q, 0, 12, 16, tr); }   /* (the floor beam) */
                C3_HsCap(&B, -170, -10, D * 0.5 - 120, D * 0.5 + 120, R + 170); }
            else { C3_HsFrame(&B, 1, W * 0.25, -3, -1, 170, fl + 110, fl + 265, 0, tr, sh); C3_HsFrame(&B, 1, W * 0.75, -3, -1, 170, fl + 110, fl + 265, 0, tr, sh);
                C3_HsFrame(&B, 0, D * 0.5, -3, -1, 150, fl + 110, fl + 255, 0, tr, sh); C3_HsFrame(&B, 0, D * 0.5, W + 3, 1, 150, fl + 110, fl + 255, 0, tr, sh);
                if (kd == C3_CAB_LOG) C3_HsCap(&B, W - 270, W - 140, D * 0.62, D * 0.62 + 130, R + 140); }
            if (kd == C3_CAB_LOG) for (j = 0; j * 44.0 + 22 < E - fl; j++) { double y = E - 22 - j * 44.0; if (y < fl + 8) break;   /* (the walls' logs crossing at the corners, every other one the other way) */
                if (j & 1) { C3_HsStub(&B, 0, 16, -44, 16, y, 21, wt); C3_HsStub(&B, W, 16, W + 44, 16, y, 21, wt); C3_HsStub(&B, 0, D - 16, -44, D - 16, y, 21, wt); C3_HsStub(&B, W, D - 16, W + 44, D - 16, y, 21, wt); }
                else { C3_HsStub(&B, 16, 0, 16, -44, y, 21, wt); C3_HsStub(&B, W - 16, 0, W - 16, -44, y, 21, wt); } }
            {   double pa = kd == C3_CAB_LODGE ? -40 : kd == C3_CAB_RANGER ? W * 0.3 : W * 0.12, pb = kd == C3_CAB_LODGE ? W + 40 : kd == C3_CAB_RANGER ? W * 0.7 : W * 0.88, pd = kd == C3_CAB_LODGE ? 320 : 240, md = (pa + pb) * 0.5, py = kd == C3_CAB_LODGE ? fl + 330 : E - 70;
                double q[4][3] = { { pa - 30, -pd - 40, py - 80 }, { pb + 30, -pd - 40, py - 80 }, { pb + 30, 0, py }, { pa - 30, 0, py } }, p0[3] = { pa, -pd + 18, py - 104 }, p1[3] = { pb, -pd + 18, py - 104 };
                C3_HsRoof(&B, q, tr, (int)((pb - pa) / 130)); C3_HsBar(&B, p0, p1, 0, 11, 14, pt); C3_HsRail(&B, pa + 24, md - 130, -pd + 18, fl, 92, pt); C3_HsRail(&B, md + 130, pb - 24, -pd + 18, fl, 92, pt); } }
        if (kd == C3_CAB_LODGE) { for (i = 0; i < 4; i++) { double a = W * (0.14 + 0.24 * i); if (fabs(a - W * 0.5) > 150) C3_CabWin(&B, 1, a, -3, 190, fl + 110, fl + 280, winT); C3_CabWin(&B, 1, a, -3, 190, fl + 420, fl + 600, winT); C3_CabWin(&B, 1, a, D + 3, 190, fl + 420, fl + 600, winT); }
            C3_CabWin(&B, 0, D * 0.25, W + 3, 170, fl + 420, fl + 600, winT); C3_CabWin(&B, 0, D * 0.75, W + 3, 170, fl + 110, fl + 280, winT); }
        else { C3_CabWin(&B, 1, W * 0.25, -3, 170, fl + 110, fl + 265, winT); C3_CabWin(&B, 1, W * 0.75, -3, 170, fl + 110, fl + 265, winT); C3_CabWin(&B, 1, W * 0.5, D + 3, 170, fl + 110, fl + 265, winT);
            C3_CabWin(&B, 0, D * 0.5, -3, 150, fl + 110, fl + 255, winT); C3_CabWin(&B, 0, D * 0.5, W + 3, 150, fl + 110, fl + 255, winT); }
        if (kd == C3_CAB_RANGER) {   /* a flagpole in front, its flag; a sign by the path */
            double fa = -160, fd = -520, top = fl + 1350; C3_CabBox(&B, fa - 7, fa + 7, fd - 7, fd + 7, foot, top, C3C_METAL, 64, WH);
            C3_CabRect(&B, fa + 7, fd, fa + 230, fd, top - 170, top - 30, -1, 0, 0, 0xff3c6a46u); C3_CabRect(&B, fa + 7, fd + 1, fa + 230, fd + 1, top - 120, top - 80, -1, 0, 0, 0xff48c0d8u);
            C3_CabBox(&B, W * 0.5 - 220, W * 0.5 + 220, -640, -624, fl + 110, fl + 290, C3C_BOARD, 240, C3_CT(0x3a5a7au));
            for (i = 0; i < 2; i++) C3_CabBox(&B, W * 0.5 + (i ? 180 : -200), W * 0.5 + (i ? 200 : -180), -636, -628, foot, fl + 110, C3C_BOARD, 240, C3_CT(0x5a7088u)); } }
    else if (P->kind == C3_CAB_AFRAME) {   /* the roof down to the ground on both sides, its gable to the road - glass, a deck before it */
        static const unsigned rT[4] = { 0x5a8a5au, 0x3c4cb0u, 0x9a9a9au, 0xffffffu }; double oh = 60, y0 = fl + 20, ya = y0 + (R - y0) * oh / (W * 0.5 + oh); unsigned rt = C3_CT(rT[(s >> 11) % 4]), bt = C3_CT(0x6a8cb0u);   /* (lighter: the roof's
                                                                     texture shows - user, 2026-11-30 "texture the houses ... and their roofs"; one in four cedar shingles) */
        double ql[4][3] = { { -oh, -oh, y0 }, { -oh, D + oh, y0 }, { W * 0.5, D + oh, R }, { W * 0.5, -oh, R } }, qr[4][3] = { { W + oh, D + oh, y0 }, { W + oh, -oh, y0 }, { W * 0.5, -oh, R }, { W * 0.5, D + oh, R } };
        int rx = (s >> 11) % 4 == 3 ? C3C_SHINGLE : C3C_METAL;   /* (s >> 11: its low bits the same on every lot - every roof was green) */
        C3_CabBox(&B, -oh - 10, W + oh + 10, -20, D + 20, foot, fl, C3C_STONE, 160, WH);
        C3_CabRoof(&B, ql, rx, rx == C3C_METAL ? 128 : 200, rt); C3_CabRoof(&B, qr, rx, rx == C3C_METAL ? 128 : 200, rt);
        for (i = 0; i < 2; i++) { double d = i ? D : 0;   /* the gable ends: boards, the front one glazed */
            C3_CabRect(&B, 0, d, W, d, fl, ya, C3C_BOARD, 240, ya, bt); C3_CabGable(&B, 0, d, W, d, ya, R - 20, C3C_BOARD, 240, bt); }
        {   double q[4][3] = { { W * 0.16, -3, fl + 330 }, { W * 0.84, -3, fl + 330 }, { W * 0.5, -3, R - 150 }, { W * 0.5, -3, R - 150 } }; float uv[8];
            double gw = W * 0.68 / 230, gh = (R - 150 - fl - 330) / 230; uv[0] = 0; uv[1] = (float)gh; uv[2] = (float)gw; uv[3] = (float)gh; uv[4] = (float)(gw * 0.5); uv[5] = 0; uv[6] = uv[4]; uv[7] = 0;
            {   float lt = C3_HsLit(&B, 9999, fl); if (lt > 0) for (i = 0; i < 4; i++) uv[i * 2] += lt + 1; }
            C3_CabQ(&B, q, C3C_WINDOW, uv, WH); }   /* (the glass: panes every 230) */
        C3_CabWin(&B, 1, W * 0.25, -3, 150, fl + 60, fl + 290, WH); C3_CabWin(&B, 1, W * 0.75, -3, 150, fl + 60, fl + 290, WH); C3_CabWin(&B, 1, W * 0.5, D + 3, 140, fl + 380, fl + 520, WH);
        C3_CabRect(&B, W * 0.5 - 70, -3, W * 0.5 + 70, -3, fl, fl + 290, C3C_DOOR, 0, 0, WH);
        C3_CabBox(&B, -oh, W + oh, -300, 0, fl - 34, fl, C3C_BOARD, 240, C3_CT(0x7090a8u));   /* the deck, its rail */
        C3_CabBox(&B, -oh, W + oh, -300, -288, fl + 88, fl + 104, C3C_BOARD, 240, C3_CT(0x5a7088u));
        for (i = 0; i < 4; i++) { double a = -oh + 8 + (W + 2 * oh - 16) * i / 3; C3_CabBox(&B, a - 8, a + 8, -300, -284, fl, fl + 104, C3C_BOARD, 240, C3_CT(0x5a7088u)); }
        C3_CabBox(&B, W * 0.5 - 140, W * 0.5 - 106, D * 0.7, D * 0.7 + 34, R - 320, R + 110, C3C_METAL, 64, C3_CT(0x383838u));   /* (a stovepipe) */
        if (C3_HsOn()) { unsigned tr = C3_CT(0x4a749cu), pt = C3_CT(0x6890b0u); double yb = fl + 322, hw = (W * 0.5) * (R - yb) / (R - y0); int j;   /* the A-frame's: the roof's edges, the ridge, a balcony over the door, skylights, frames */
            C3_HsRoof(&B, ql, tr, 0); C3_HsRoof(&B, qr, tr, 0);
            {   double p[3] = { W * 0.5, -oh - 34, R - 2 }, q[3] = { W * 0.5, D + oh + 10, R - 2 }; C3_HsBar(&B, p, q, 15, 0, 15, tr); }
            C3_HsFrame(&B, 1, W * 0.5, -3, -1, 140, fl, fl + 286, 1, tr, 0); C3_HsFrame(&B, 1, W * 0.25, -3, -1, 150, fl + 60, fl + 290, 0, tr, 0); C3_HsFrame(&B, 1, W * 0.75, -3, -1, 150, fl + 60, fl + 290, 0, tr, 0);
            hw -= 26; C3_CabBox(&B, W * 0.5 - hw, W * 0.5 + hw, -110, 0, yb - 14, yb, C3C_BOARD, 240, C3_CT(0x7090a8u)); C3_HsRail(&B, W * 0.5 - hw, W * 0.5 + hw, -104, yb, 80, pt);
            for (j = 0; j < 2; j++) { double x = W * 0.5 + (j ? 1 : -1) * W * 0.17, p[3] = { x, -9, yb }, q[3] = { x, -9, R - (R - y0) * 0.17 / 0.5 - 40 }; C3_HsBar(&B, p, q, 7, 7, 0, tr); }   /* (the glass's posts) */
            {   double p[3] = { W * 0.5, -9, yb }, q[3] = { W * 0.5, -9, R - 150 }; C3_HsBar(&B, p, q, 7, 7, 0, tr); }
            C3_HsRail(&B, -oh + 8, W * 0.5 - 90, -294, fl, 92, pt); C3_HsRail(&B, W * 0.5 + 90, W + oh - 8, -294, fl, 92, pt);
            for (i = 0; i < 2; i++) for (j = 0; j < 2; j++) { double sgn = i ? 1 : -1, d0 = D * (j ? 0.58 : 0.20), d1 = d0 + 170, t0 = 0.42, t1 = 0.60, q[4][3], xo = W * 0.5 + sgn * (W * 0.5 + oh), hy = R - y0; float uv[8] = { 0, 1, 1, 1, 1, 0, 0, 0 }; int e;   /* skylights: two a side, their frames */
                for (e = 0; e < 4; e++) { double t = e < 2 ? t0 : t1; q[e][0] = xo + (W * 0.5 - xo) * t + sgn * 12; q[e][1] = e == 0 || e == 3 ? d0 : d1; q[e][2] = y0 + hy * t + 7; }
                for (e = 0; e < 4; e++) uv[e * 2] += 1 + C3_HsLit(&B, sgn * 700 + d0, fl);
                C3_CabQ(&B, q, C3C_WINDOW, uv, WH); C3_HsBar(&B, q[0], q[1], 9, 0, 9, tr); C3_HsBar(&B, q[3], q[2], 9, 0, 9, tr); C3_HsBar(&B, q[0], q[3], 0, 9, 9, tr); C3_HsBar(&B, q[1], q[2], 0, 9, 9, tr); } } }
    else if (P->kind == C3_CAB_LOGPILE) {   /* a log deck: logs lying along the road in a pyramid on two bunks, strapped down (user, 2026-11-26 "logs tied up in piles") */
        double r = 34 + s % 16, yb = (ymin + ymax) * 0.5 + 30; if (getenv("RR_TIMBERLOG")) LOG("log deck: piece %.2f side %.0f x %.0f", B.p0, B.sg, B.uf); int nb = (int)(D / (2 * r)), row, i, q;
        if (nb > 6) nb = 6; if (nb < 2) nb = 2;
        for (q = 0; q < 2; q++) { double a = W * (q ? 0.82 : 0.18); C3_CabLog(&B, a - 0, a + 0, -30, D + 30, yb - 12, 20, 0xff2a3a4eu, 1); }   /* (the bunks, across) */
        for (row = 0; row < nb; row++) for (i = 0; i < nb - row; i++) { unsigned hs = s * 2654435761u + (unsigned)(row * 17 + i * 5) * 40503u; int bv = (int)(hs >> 27);
            double d = r + row * r + i * 2 * r, y = yb + 8 + r + row * r * 1.72, a0 = ((hs >> 8) % 90) - 45.0, a1 = W + ((hs >> 16) % 90) - 45.0, rr = r * (0.9 + ((hs >> 4) % 20) / 100.0);
            C3_CabLog(&B, a0, a1, d, d, y, rr, 0xff000000u | (unsigned)(38 + bv) << 16 | (unsigned)(52 + bv) << 8 | (unsigned)(72 + bv * 2), 0); }
        {   double top = yb + 8 + 2 * r + (nb - 1) * r * 1.72, dt0 = (nb - 1) * r, dt1 = dt0 + 2 * r;   /* the straps: over the pile's outline at a quarter and three quarters */
            double od[4] = { -6, dt0 - 4, dt1 + 4, nb * 2 * r + 6 }, oy[4] = { yb, top + 4, top + 4, yb };
            for (q = 0; q < 2; q++) { double a = W * (q ? 0.72 : 0.28); for (i = 0; i < 3; i++) {
                    double qd[4][3] = { { a - 8, od[i], oy[i] }, { a + 8, od[i], oy[i] }, { a + 8, od[i + 1], oy[i + 1] }, { a - 8, od[i + 1], oy[i + 1] } };
                    C3_CabQ(&B, qd, -1, NULL, 0xff1c7ae0u); } } } }   /* (orange ratchet straps) */
    else if (P->kind == C3_CAB_SAWMILL) {   /* an open-sided mill shed: posts, a rusty tin roof, boards behind; a log on the carriage, the saw, a lumber stack, a heap of sawdust */
        double oh = 80, sl = P->rise / (D * 0.5), a; unsigned rt = C3_CT(0x2e4a8au), bt = C3_CT(0x6a7c8cu), pt = C3_CT(0x4a5a6au); int i;
        C3_CabBox(&B, -20, W + 20, -20, D + 20, foot, fl, C3C_STONE, 160, WH);
        C3_CabBox(&B, 0, W, 0, D, fl - 6, fl, C3C_BOARD, 240, C3_CT(0x5a6a78u));   /* (the floor) */
        for (a = 12; a <= W - 12 + 1; a += (W - 24) / 4) { C3_CabBox(&B, a - 14, a + 14, 2, 30, fl, E, C3C_BOARD, 240, pt); C3_CabBox(&B, a - 14, a + 14, D - 30, D - 2, fl, E, C3C_BOARD, 240, pt); }
        C3_CabRect(&B, W, D, 0, D, fl, E, C3C_BOARD, 240, E, bt); C3_CabRect(&B, W, 0, W, D, fl, E, C3C_BOARD, 240, E, bt);
        C3_CabGable(&B, W, 0, W, D, E, R, C3C_BOARD, 240, bt); C3_CabGable(&B, 0, D, 0, 0, E, R, C3C_BOARD, 240, bt);
        {   double qf[4][3] = { { -oh, -oh, E - oh * sl }, { W + oh, -oh, E - oh * sl }, { W + oh, D * 0.5, R + 6 }, { -oh, D * 0.5, R + 6 } };
            double qb[4][3] = { { W + oh, D + oh, E - oh * sl }, { -oh, D + oh, E - oh * sl }, { -oh, D * 0.5, R + 6 }, { W + oh, D * 0.5, R + 6 } };
            C3_CabRoof(&B, qf, C3C_METAL, 128, rt); C3_CabRoof(&B, qb, C3C_METAL, 128, rt); }
        for (i = 0; i < 2; i++) C3_CabBox(&B, W * 0.05, W * 0.95, D * (i ? 0.47 : 0.33) - 6, D * (i ? 0.47 : 0.33) + 6, fl, fl + 18, C3C_METAL, 64, C3_CT(0x404448u));   /* (the carriage's rails) */
        C3_CabLog(&B, W * 0.08, W * 0.58, D * 0.4, D * 0.4, fl + 18 + 52, 52, 0xff34485eu, 0);
        {   double ca = W * 0.7, cy = fl + 130, rb = 110; int j;   /* (the saw: a big disc on the log's line) */
            for (j = 0; j < 12; j++) { double t0 = j * 0.5235988, t1 = (j + 1) * 0.5235988;
                double q[4][3] = { { ca, D * 0.4, cy }, { ca + cos(t0) * rb, D * 0.4, cy + sin(t0) * rb }, { ca + cos(t1) * rb, D * 0.4, cy + sin(t1) * rb }, { ca + cos(t1) * rb, D * 0.4, cy + sin(t1) * rb } };
                C3_CabQ(&B, q, -1, NULL, 0xffd0ccc8u); }
            C3_CabBox(&B, ca - 30, ca + 30, D * 0.4 + 6, D * 0.4 + 70, fl, cy - 20, C3C_METAL, 64, C3_CT(0x2a5a9au)); }   /* (its frame, painted) */
        C3_CabBox(&B, W * 0.08, W * 0.36, D * 0.62, D * 0.9, fl, fl + 170, C3C_BOARD, 120, C3_CT(0x8cb8dcu));   /* (fresh-sawn lumber) */
        {   float o[3]; (void)o; C3_Rock(c, B.p0 + (W * 0.86) / c->L, B.uf + B.sg * (D * 0.72), fl - 20, 120, s, 0xff7ab0d8u, -1); C3_CabObstAt(&B, W * 0.86, D * 0.72, 100); } }   /* (sawdust) */
    else if (P->kind == C3_CAB_BEACH) {   /* a beach house: on stilts, painted weatherboards, a low roof, a deck along its front with a rail, steps down to the sand */
        static const unsigned pT[6] = { 0xf4f4f4u, 0xe0c090u, 0xc8e8b0u, 0x90e0f0u, 0xc8b8f0u, 0xd8d8a0u };   /* (ABGR: white, sky blue, mint, butter yellow, pink, duck egg) */
        double st = getenv("RR_OLDSTILTS") ? 240 : 60, f2 = fl + st,   /* (a quarter as high: user 2026-12-27 "Can you shorten the stilts more please", it was 120 - note 2026-12-27 Pacific Highway 54 "maybe reduce the height of the stilts? for all of these house types by half?") */
               E2 = f2 + P->eave, R2 = E2 + P->rise, oh = 90, sl = P->rise / (D * 0.5), a; unsigned wt = C3_CT(pT[s % 6]), rt = (s >> 5) % 3 ? C3_CT(0xe8e8e8u) : C3_CT(0x6a8ab4u), trim = C3_CT(0xf8f8f8u); int roofX = (s >> 5) % 3 ? C3C_METAL : C3C_TILE;
        for (a = 0; a <= W + 1; a += W / 6) { int q; for (q = 0; q < 5; q++) { double d = q == 0 ? -270 : q == 1 ? -10 : D * (q - 1) / 3.0; C3_CabBox(&B, a - 14, a + 14, d - 14, d + 14, foot, f2, C3C_BOARD, 240, C3_CT(0xd8d8d8u)); } }   /* (the stilts: 7 x 5, were 4 x 3 - user 2026-12-27 "also add more stilts please") */
        C3_CabBox(&B, -40, W + 40, -290, D + 10, f2 - 30, f2, C3C_BOARD, 240, C3_CT(0x90b0c8u));   /* (the floor, its deck) */
        if (C3_BhOn() && ra->houseHD && !g_c3CabBack) {   /* one of three houses from Blender: a gabled cottage, a flat-roofed glass one, a shingled one under a gambrel roof - their colours by the dice */
            static const unsigned wT[7] = { 0xf6f6f4u, 0xf0dcb8u, 0xd4ecc8u, 0xb8ecf8u, 0xd8ccf4u, 0xe4e4c8u, 0xc8dcf0u }, aT[6] = { 0x966e28u, 0x3c46c8u, 0x788c28u, 0x5a321eu, 0x28a0f0u, 0x5a9646u }, sT[4] = { 0xffffffu, 0xf0f0d8u, 0xe0e8f8u, 0xd8c8b0u };   /* (ABGR) */
            unsigned dd = s * 2654435761u, tn[4]; int md = (int)((dd >> 8) % 3);
            tn[0] = md == 2 ? sT[(dd >> 13) % 4] : wT[(dd >> 13) % 7]; tn[1] = 0xf8f8f8u; tn[2] = md == 1 ? 0xb8b8b8u : md == 2 && (dd >> 17) & 1 ? 0xf0d8c8u : 0xffffffu; tn[3] = aT[(dd >> 19) % 6];
            if (md == 0) C3_Bh(&B, C3_BHN(k_c3Bh_cottage), f2, W / 1500, D / 1000, 0, tn, NULL); else if (md == 1) C3_Bh(&B, C3_BHN(k_c3Bh_modern), f2, W / 1500, D / 1000, 0, tn, NULL); else C3_Bh(&B, C3_BHN(k_c3Bh_cape), f2, W / 1500, D / 1000, 0, tn, NULL);
            R2 = f2 + (md == 1 ? 664 : 700); }
        else {
        C3_CabRect(&B, 0, 0, W, 0, f2, E2, C3C_CLAP, 200, E2, wt); C3_CabRect(&B, W, 0, W, D, f2, E2, C3C_CLAP, 200, E2, wt);
        C3_CabRect(&B, W, D, 0, D, f2, E2, C3C_CLAP, 200, E2, wt); C3_CabRect(&B, 0, D, 0, 0, f2, E2, C3C_CLAP, 200, E2, wt);
        C3_CabGable(&B, W, 0, W, D, E2, R2, C3C_CLAP, 200, wt); C3_CabGable(&B, 0, D, 0, 0, E2, R2, C3C_CLAP, 200, wt);
        {   double qf[4][3] = { { -oh, -oh, E2 - oh * sl }, { W + oh, -oh, E2 - oh * sl }, { W + oh, D * 0.5, R2 + 6 }, { -oh, D * 0.5, R2 + 6 } };
            double qb[4][3] = { { W + oh, D + oh, E2 - oh * sl }, { -oh, D + oh, E2 - oh * sl }, { -oh, D * 0.5, R2 + 6 }, { W + oh, D * 0.5, R2 + 6 } };
            C3_CabRoof(&B, qf, roofX, roofX == C3C_METAL ? 128 : 160, rt); C3_CabRoof(&B, qb, roofX, roofX == C3C_METAL ? 128 : 160, rt); }
        C3_CabBox(&B, -40, W + 40, -290, -278, f2 + 90, f2 + 104, C3C_BOARD, 240, trim);   /* (the deck's rail, its posts) */
        for (i = 0; i < 6; i++) { double pa = -30 + (W + 60) * i / 5; C3_CabBox(&B, pa - 6, pa + 6, -290, -278, f2, f2 + 104, C3C_BOARD, 240, trim); } }
        {   /* the stairs down, at its end (user note 2026-11-29 "These stairs are weird and not granular enough"): open treads of a rise each from the deck to the sand, two
               stringers along their sides, a handrail on posts either side */
            int ns; double run = 34, a0 = -40, gb = C3_CabGY(&B, -40 - 12 * run, -210), tot = f2 - gb, rs, aB; unsigned bt = C3_CT(0x90b0c8u), rl = C3_CT(0xf0f0f0u); int e;
            ns = (int)ceil(tot / 26); if (ns < 2) ns = 2; if (ns > 16) ns = 16; rs = tot / ns; aB = a0 - ns * run;
            for (i = 0; i < ns; i++) { double ty = f2 - (i + 1) * rs; C3_CabBox(&B, a0 - (i + 1) * run - 4, a0 - i * run, -268, -152, ty - 8, ty, C3C_BOARD, 240, bt); }
            for (e = 0; e < 2; e++) { double d = e ? -148 : -272;
                C3_CabBeam(&B, a0, d, aB, d, 4, f2 - 44, gb - 14, 34, C3C_BOARD, 240, bt);   /* (the stringer) */
                C3_CabBox(&B, aB - 4, aB + 4, d - 4, d + 4, gb - 20, gb + 100, C3C_BOARD, 240, rl);   /* (the newel post at the foot, the rail to the deck's) */
                C3_CabBeam(&B, aB, d, a0, d, 3, gb + 92, f2 + 92, 8, C3C_BOARD, 240, rl);
                for (i = 1; i < 4; i++) { double a = a0 + (aB - a0) * i / 4.0, y = f2 + (gb - f2) * i / 4.0; C3_CabBox(&B, a - 3, a + 3, d - 3, d + 3, y - 10, y + 92, C3C_BOARD, 240, rl); } } }
        if (!(C3_BhOn() && ra->houseHD && !g_c3CabBack)) {
        C3_CabRect(&B, W * 0.5 - 75, -3, W * 0.5 + 75, -3, f2, f2 + 272, C3C_DOOR, 0, 0, trim);
        C3_CabWin(&B, 1, W * 0.2, -3, 260, f2 + 90, f2 + 270, trim); C3_CabWin(&B, 1, W * 0.8, -3, 260, f2 + 90, f2 + 270, trim); C3_CabWin(&B, 1, W * 0.5, D + 3, 260, f2 + 90, f2 + 270, trim);
        C3_CabWin(&B, 0, D * 0.5, -3, 200, f2 + 100, f2 + 260, trim); C3_CabWin(&B, 0, D * 0.5, W + 3, 200, f2 + 100, f2 + 260, trim); }
        fl = f2; E = E2; R = R2; }
    else if (P->kind == C3_CAB_SHACK) {   /* a surf shack: a bright little hut, a flat roof out over its counter, surfboards against it */
        static const unsigned pT[4] = { 0x40c8f0u, 0xd0b040u, 0x4a4ae0u, 0x80e080u }, bd[6] = { 0xff3a3ae0u, 0xffe0a040u, 0xff40c8f0u, 0xfff0f0f0u, 0xff6ad86au, 0xffc060e8u };
        unsigned wt = C3_CT(pT[s % 4]); double Ef = fl + P->eave, Eb = Ef - 40;
        C3_CabBox(&B, -10, W + 10, -10, D + 10, foot, fl, C3C_BOARD, 240, C3_CT(0x90b0c8u));
        if (!C3_BhOn() && ra->tw0 && !g_c3CabBack && !getenv("RR_OLDSURFRACK")) { static const unsigned aS[4] = { 0x966e28u, 0x3c46c8u, 0x3cb43cu, 0x2878f0u }; unsigned dd = s * 2654435761u, tn[4]; tn[0] = pT[s % 4]; tn[1] = 0xf8f8f8u; tn[2] = 0xf0f0f0u; tn[3] = aS[(dd >> 9) % 4]; C3_Tw(&B, C3_BHN(k_c3Bh_shack), fl, W / 720, D / 560, tn, NULL, 0, 0, 0); }   /* (the Peninsula's: the same shack, its shaped boards - user 2026-12-27 "fix 7") */
        else if (C3_BhOn() && ra->houseHD && !g_c3CabBack) { static const unsigned aS[4] = { 0x966e28u, 0x3c46c8u, 0x3cb43cu, 0x2878f0u }; unsigned dd = s * 2654435761u, tn[4]; tn[0] = pT[s % 4]; tn[1] = 0xf8f8f8u; tn[2] = 0xf0f0f0u; tn[3] = aS[(dd >> 9) % 4]; C3_Bh(&B, C3_BHN(k_c3Bh_shack), fl, W / 720, D / 560, (dd >> 12) & 1 ? W : 0, tn, NULL); }   /* (the one from Blender) */
        else {
        C3_CabRect(&B, 0, 0, W, 0, fl, Ef, C3C_CLAP, 200, Ef, wt); C3_CabRect(&B, W, 0, W, D, fl, Ef, C3C_CLAP, 200, Ef, wt); C3_CabRect(&B, W, D, 0, D, fl, Eb, C3C_CLAP, 200, Eb, wt); C3_CabRect(&B, 0, D, 0, 0, fl, Ef, C3C_CLAP, 200, Ef, wt);
        {   double q[4][3] = { { -60, -260, Ef + 20 }, { W + 60, -260, Ef + 20 }, { W + 60, D + 40, Eb + 10 }, { -60, D + 40, Eb + 10 } }; C3_CabRoof(&B, q, C3C_METAL, 128, C3_CT(0xe8e8e8u)); }
        C3_CabBox(&B, 40, W - 40, -60, 0, fl + 90, fl + 110, C3C_BOARD, 240, C3_CT(0xf0f0f0u));   /* (the counter, its window) */
        C3_CabWin(&B, 1, W * 0.5, -3, W - 120, fl + 112, Ef - 30, C3_CT(0xffffffu));
        for (i = 0; i < 3; i++) { double a = W * (0.15 + 0.32 * i); C3_CabBox(&B, a - 26, a + 26, -24, -12, fl - 10, fl + 250 + (s >> (i * 3)) % 40, -1, 0, bd[(s >> (i * 4 + 2)) % 6]); } }   /* (surfboards) */
        E = Ef; R = Ef; }
    else if (P->kind == C3_CAB_HOUSE || P->kind == C3_CAB_HOUSE2) {   /* a suburb house (Peninsula): brick or weatherboard, a tiled hip roof, a garage at one end (the bungalow), a porch over the door, a chimney */
        static const unsigned cT[8] = { 0xf0f0f0u, 0xa8d0f0u, 0x9cc4a8u, 0xe0b090u, 0xb8b8b0u, 0x88a8c8u, 0xc8e0e8u, 0x98b8d8u }, rTt[4] = { 0xffffffu, 0xd0d8e8u, 0x9a9a9au, 0x70889cu };   /* (ABGR: white, butter,
                                                                    sage, sky blue, grey, terracotta, cream, peach - user, 2026-12-01 "texture the suburb houses please": they were all near white) */
        int two = P->kind == C3_CAB_HOUSE2, brick = (s >> 3) % 2 && !two, gl = W > 1700, ge = (s >> 6) & 1; double hb0 = gl && !ge ? 620 : 0, hb1 = gl && ge ? W - 620 : W, oh = 70, Eh = fl + P->eave;
        double rx, Rh = Eh + P->rise; unsigned wt = brick ? WH : C3_CT(cT[s % 8]), rt = C3_CT(rTt[(s >> 9) % 4]), trim = C3_CT(0xf8f8f8u); int wallT = brick ? C3C_BRICK : C3C_CLAP;
        int roofT = (s >> 21) % 3 == 0 ? C3C_SHINGLE : C3C_TILE; double roofR = roofT == C3C_SHINGLE ? 200 : 260;   /* (one roof in three shingles; the tiles larger - 160 read as a flat colour from the road) */
        if (roofT == C3C_SHINGLE) rt = C3_CT(0xffffffu);
        if (!getenv("RR_OLDHOUSEH")) { B.ys = 0.8; B.yb = fl; }   /* the house 0.8 as tall over its floor - walls, roof, doors (272 -> 218), garage (its door 250 -> 200), windows, chimney; not its yard
                                                                 (user, 2026-12-19 late: "the houses in the suburb areas are probably 20% too high and need slight reduction").  RR_OLDHOUSEH=1 as before */
        C3_CabBox(&B, hb0 - 20, hb1 + 20, -20, D + 20, foot, fl, C3C_BRICK, 200, C3_CT(0x8890a0u));   /* (the footing) */
        C3_CabRect(&B, hb0, 0, hb1, 0, fl, Eh, wallT, brick ? 140 : 200, Eh, wt); C3_CabRect(&B, hb1, 0, hb1, D, fl, Eh, wallT, 200, Eh, wt);
        C3_CabRect(&B, hb1, D, hb0, D, fl, Eh, wallT, 200, Eh, wt); C3_CabRect(&B, hb0, D, hb0, 0, fl, Eh, wallT, 200, Eh, wt);
        rx = (D * 0.5 < (hb1 - hb0) * 0.5 ? D * 0.5 : (hb1 - hb0) * 0.5 - 1);   /* the hip roof: front and back planes up to a ridge along the road, the ends' triangles */
        {   double a0 = hb0 - oh, a1 = hb1 + oh, d0 = -oh, d1 = D + oh, ye = Eh - 20;
            double qf[4][3] = { { a0, d0, ye }, { a1, d0, ye }, { hb1 - rx, D * 0.5, Rh }, { hb0 + rx, D * 0.5, Rh } }, qb[4][3] = { { a1, d1, ye }, { a0, d1, ye }, { hb0 + rx, D * 0.5, Rh }, { hb1 - rx, D * 0.5, Rh } };
            double ql[4][3] = { { a0, d1, ye }, { a0, d0, ye }, { hb0 + rx, D * 0.5, Rh }, { hb0 + rx, D * 0.5, Rh } }, qr[4][3] = { { a1, d0, ye }, { a1, d1, ye }, { hb1 - rx, D * 0.5, Rh }, { hb1 - rx, D * 0.5, Rh } };
            C3_CabRoof(&B, qf, roofT, roofR, rt); C3_CabRoof(&B, qb, roofT, roofR, rt); C3_CabRoof(&B, ql, roofT, roofR, rt); C3_CabRoof(&B, qr, roofT, roofR, rt);
            C3_CabRect(&B, a0, d0, a1, d0, ye - 22, ye, C3C_BOARD, 240, ye, trim); C3_CabRect(&B, a1, d1, a0, d1, ye - 22, ye, C3C_BOARD, 240, ye, trim); }   /* (the fascia, white) */
        if (gl) {   /* the garage: lower, its roller door to the road */
            double g0 = ge ? W - 600 : 0, g1 = ge ? W : 600, Eg = fl + 300, Rg = Eg + 160;
            C3_CabBox(&B, g0, g1, 0, D * 0.8, foot, fl, C3C_BRICK, 200, C3_CT(0x8890a0u));
            C3_CabRect(&B, g0, 0, g1, 0, fl, Eg, wallT, 200, Eg, wt); C3_CabRect(&B, ge ? g1 : g0, 0, ge ? g1 : g0, D * 0.8, fl, Eg, wallT, 200, Eg, wt); C3_CabRect(&B, g1, D * 0.8, g0, D * 0.8, fl, Eg, wallT, 200, Eg, wt);
            {   double q[4][3] = { { g0 - 40, -60, Eg }, { g1 + 40, -60, Eg }, { g1 + 40, D * 0.4, Rg }, { g0 - 40, D * 0.4, Rg } }, qb[4][3] = { { g1 + 40, D * 0.8 + 40, Eg }, { g0 - 40, D * 0.8 + 40, Eg }, { g0 - 40, D * 0.4, Rg }, { g1 + 40, D * 0.4, Rg } };
                C3_CabRoof(&B, q, roofT, roofR, rt); C3_CabRoof(&B, qb, roofT, roofR, rt); }
            C3_CabRect(&B, g0 + 60, -3, g1 - 60, -3, fl, fl + 250, C3C_GARAGE, 0, 0, WH); }
        {   double dm = (hb0 + hb1) * 0.5 + (gl ? (ge ? -120 : 120) : 0);   /* the door over a brick step; windows either side (two rows: two storeys) */
            C3_CabRect(&B, dm - 75, -3, dm + 75, -3, fl, fl + 272, C3C_HDOOR, 0, 0, WH);
            C3_CabBox(&B, dm - 170, dm + 170, -200, 0, fl - 20, fl, C3C_BRICK, 200, C3_CT(0xa0a8b0u));
            /* (no porch roof on posts over the step any more: user, 2026-12-04 "get rid of the covers and the poles" - edge-on from the road they read as signs on poles) */
            for (i = 0; i < 2; i++) { double a = i ? (dm + hb1) * 0.5 + 40 : (hb0 + dm) * 0.5 - 40; C3_CabWinH(&B, 1, a, -3, 300, fl + 100, fl + 270, trim); if (two) C3_CabWinH(&B, 1, a, -3, 300, fl + 400, fl + 570, trim); }
            if (two) C3_CabWinH(&B, 1, dm, -3, 200, fl + 400, fl + 570, trim);
            C3_CabWinH(&B, 1, (hb0 + hb1) * 0.5, D + 3, 260, fl + 100, fl + 270, trim); C3_CabWinH(&B, 0, D * 0.5, hb0 - 3, 200, fl + 100, fl + 270, trim); C3_CabWinH(&B, 0, D * 0.5, hb1 + 3, 200, fl + 100, fl + 270, trim); 
            {   /* the front's details (user, 2026-12-01 "texture the suburb houses please"): a sill under each front window, shutters either side of them on two houses in three
                   (one of five colours), corner boards on a weatherboard house, a downpipe at a front corner - painted wood (BOARD), metal */
                static const unsigned shc[5] = { 0x3a5a2au, 0x2a2a6au, 0x5a3a20u, 0x30302au, 0x6a5a3au };   /* (ABGR: forest green, maroon, navy, charcoal, slate blue) */
                int shut = (s >> 23) % 3 != 0, fl2; unsigned sc = C3_CT(shc[(s >> 25) % 5]);
                for (fl2 = 0; fl2 < (two ? 2 : 1); fl2++) for (i = 0; i < 2; i++) { double a = i ? (dm + hb1) * 0.5 + 40 : (hb0 + dm) * 0.5 - 40, y0 = fl + 100 + fl2 * 300, y1 = fl + 270 + fl2 * 300;
                    C3_CabBox(&B, a - 165, a + 165, -16, -2, y0 - 16, y0, C3C_BOARD, 240, trim);   /* (the sill) */
                    if (shut) { C3_CabBox(&B, a - 230, a - 158, -10, -3, y0, y1, C3C_BOARD, 120, sc); C3_CabBox(&B, a + 158, a + 230, -10, -3, y0, y1, C3C_BOARD, 120, sc); } }
                if (!brick) { double ca[2] = { hb0, hb1 }; int e; for (e = 0; e < 2; e++) { C3_CabBox(&B, ca[e] - 14, ca[e] + 14, -14, 14, fl, Eh - 20, C3C_BOARD, 240, trim); C3_CabBox(&B, ca[e] - 14, ca[e] + 14, D - 14, D + 14, fl, Eh - 20, C3C_BOARD, 240, trim); } }
                C3_CabBox(&B, (ge ? hb0 + 30 : hb1 - 46), (ge ? hb0 + 46 : hb1 - 30), -40, -24, fl - 10, Eh - 24, C3C_METAL, 90, C3_CT(0xd0d4d8u)); } }
        C3_CabBox(&B, hb1 - 300, hb1 - 180, D * 0.66, D * 0.66 + 110, Eh, Rh + 120, C3C_BRICK, 200, WH);   /* (the chimney) */
        B.ys = 0;   /* (the yard at full size) */
        {   /* the yard (user, 2026-11-29: "all houses must have drive ways, and props like mailboxes, bins, some houses have fences ... give them matching fenches"): a mailbox by the
               driveway at the front line, two wheelie bins by the garage, and on two lots in three a fence along the front line - white pickets in the house's trim or wall colour
               (weatherboard), a low brick wall with piers (brick) - its gaps for the driveway and the path to the door */
            static const unsigned mb[4] = { 0xff2a4a2au, 0xff202020u, 0xff2a2ab8u, 0xffe8e8e8u }, lid[3] = { 0xff2a2ab8u, 0xff20b8e8u, 0xff3a8a3au };
            int gar = W > 1700; double am = gar ? (ge ? W - 300 : 300) : W * 0.5, dm = (hb0 + hb1) * 0.5 + (gl ? (ge ? -120 : 120) : 0), yg = fl - 30, df = -P->sb + 40, la = -P->a0 + 40, lb = P->lot - P->a0 - 40;
            double ma = am + (am < W * 0.5 ? 240 : -240), ba = gar ? (ge ? W - 660 : 660) : (W + 120 < lb ? W + 90 : -90);
            yg = C3_CabGY(&B, ma, df + 26);   /* (each prop on the ground under it, the fences along it: user, 2026-11-29 "the fences ... dont angle with the hills") */
            C3_CabObstAt(&B, ma, df + 26, 18); C3_CabObstAt(&B, ba - 52, 55, 26); C3_CabObstAt(&B, ba + 52, 55, 26);   /* (the mailbox, the bins: solid) */
            if (!C3_CabSprite(&B, ma, df + 26, yg, "MAILBXS", (s >> 13) & 1)) {   /* the mailbox: the game's own (MAILBXS - two on posts), else its post and box */
                C3_CabBox(&B, ma - 6, ma + 6, df + 20, df + 32, yg - 20, yg + 105, C3C_BOARD, 240, trim);
                C3_CabBox(&B, ma - 16, ma + 16, df + 2, df + 50, yg + 105, yg + 140, -1, 0, mb[(s >> 13) % 4]); }
            for (i = 0; i < 2; i++) { double a = ba + (i ? 52 : -52);   /* the bins: the game's own (TRSHBNA / TRSHBNB), else drawn wheelie bins */
                yg = C3_CabGY(&B, a, 55);
                if (C3_CabSprite(&B, a, 55, yg, (s >> (15 + i)) & 1 ? "TRSHBNA" : "TRSHBNB", i)) continue;
                C3_CabBox(&B, a - 22, a + 22, 30, 80, yg - 5, yg + 100, -1, 0, 0xff2a4a2au); C3_CabBox(&B, a - 24, a + 24, 26, 84, yg + 100, yg + 108, -1, 0, lid[(s >> (15 + i)) % 3]); }
            for (i = 0; i < 3; i++) { double ta, td; unsigned pk; int nn = 0, j;   /* the lawn's trees (C3_LawnTree): the first of the pictures from its pick on that this course has */
                if (!C3_LawnTree(P, i, &ta, &td, &pk)) continue;
                while (k_c3LawnTree[nn]) nn++;
                for (j = 0; j < nn; j++) { int tt, ax, ay; float un; const char *nm = k_c3LawnTree[(pk + j) % nn];   /* (its own size: C3_LAWNTREE_H0 ..) */
                    if (!c->skRa || !C3_SpriteNamed(c, c->skRa, nm, &tt, &ax, &ay, &un)) continue;
                    {   double pp = B.p0 + ta / c->L, u = B.uf + B.sg * td, ht = C3_LAWNTREE_H0 + C3_LAWNTREE_HV * ((pk >> 8) % 100) / 100.0; float o[3]; C3_Point(c, pp, u, 0, o);
                        un = (float)(ht / (c->skRa->tex[tt].h > 0 ? c->skRa->tex[tt].h : 64));
                        C3_Billboard(c, pp, u, C3_CabGY(&B, ta, td) - o[1], tt, ax, ay, un, (pk >> 5) & 1, c->skRa); C3_CabObstAt(&B, ta, td, 45); }   /* (its trunk solid) */
                    break; }
                {   static int lg = -1, nl; if (lg < 0) lg = getenv("RR_LAWNLOG") != NULL; if (lg && nl < 60) { nl++; LOG("lawn tree piece %d side %d: %s", P->start, side, j < nn ? k_c3LawnTree[(pk + j) % nn] : "NONE of the pictures"); } } }   /* (test switch RR_LAWNLOG=1) */
            {   /* a wooden fence between this lot and the one before it (user, 2026-12-04 "and fences wooden fences between the properties"): grey-brown boards 150 high on posts,
                   from the front fence's line back past the house - each lot its own start side only, so two neighbours share one */
                double fa = -P->a0 + 12, d0 = df, d1 = D + 220; int ns = (int)ceil((d1 - d0) / 240), j; double ga = C3_CabGY(&B, fa, d0), gb;
                unsigned wd = C3_CT((s >> 19) & 1 ? 0x58708cu : 0x4a6078u), ps = C3_CT(0x3a4a5cu);   /* (ABGR: weathered timber, two shades) */
                for (j = 0; j < ns; j++, ga = gb) { double e0 = d0 + (d1 - d0) * j / ns, e1 = d0 + (d1 - d0) * (j + 1) / ns; gb = C3_CabGY(&B, fa, e1);
                    C3_CabWall(&B, fa, e0, ga - 10, ga + 150, fa, e1, gb - 10, gb + 150, C3C_BOARD, 150, e0 - d0, wd);
                    C3_CabWall(&B, fa + 1, e1, gb - 10, gb + 150, fa + 1, e0, ga - 10, ga + 150, C3C_BOARD, 150, d0 - e1, wd);
                    C3_CabBox(&B, fa - 8, fa + 9, e0 - 8, e0 + 8, ga - 20, ga + 162, C3C_BOARD, 240, ps);
                    { double e; for (e = e0; e < e1; e += 90) C3_CabObstAt(&B, fa, e, 40); } }   /* (the fence between the lots solid along its length) */
                C3_CabBox(&B, fa - 8, fa + 9, d1 - 8, d1 + 8, gb - 20, gb + 162, C3C_BOARD, 240, ps); }
            if ((s >> 11) % 3) { double cut[2][2]; int q, e; unsigned ft = brick ? WH : (0xe8000000u | (((s >> 17) & 1 ? wt : trim) & 0xffffffu));
                cut[0][0] = am - 190; cut[0][1] = am + 190; cut[1][0] = dm - 80; cut[1][1] = dm + 80;
                if (cut[0][0] > cut[1][0]) { double t0 = cut[0][0], t1 = cut[0][1]; cut[0][0] = cut[1][0]; cut[0][1] = cut[1][1]; cut[1][0] = t0; cut[1][1] = t1; }
                for (q = 0; q <= 2; q++) { double a0 = q == 0 ? la : cut[q - 1][1], a1 = q == 2 ? lb : cut[q][0];
                    if (q == 1 && cut[0][1] > cut[1][0]) continue;
                    if (a1 - a0 < 60) continue;
                    C3_CabFenceWall(&B, a0, a1, df - 30);   /* (a barrier: the player held off it like a guard rail) */
                    {   int ns = (int)ceil((a1 - a0) / 240), j; double ga = C3_CabGY(&B, a0, df), gb;   /* (the run in lengths of 240 at most, each one's ends on the ground) */
                        for (j = 0; j < ns; j++, ga = gb) { double x0 = a0 + (a1 - a0) * j / ns, x1 = a0 + (a1 - a0) * (j + 1) / ns; gb = C3_CabGY(&B, x1, df);
                            if (brick) { C3_CabBeam(&B, x0, df, x1, df, 12, ga - 20, gb - 20, 82, C3C_BRICK, 140, WH); C3_CabBeam(&B, x0, df, x1, df, 16, ga + 62, gb + 62, 8, -1, 1, 0xffc8ccd0u); }
                            else { C3_CabWall(&B, x0, df, ga - 10, ga + 95, x1, df, gb - 10, gb + 95, C3C_PICKET, 105, x0 - a0, ft); C3_CabWall(&B, x1, df + 1, gb - 10, gb + 95, x0, df + 1, ga - 10, ga + 95, C3C_PICKET, 105, a0 - x1, ft); } } }
                    for (e = 0; e < 2; e++) { double a = e ? a1 : a0, g = C3_CabGY(&B, a, df);
                        if (brick) C3_CabBox(&B, a - 22, a + 22, df - 22, df + 22, g - 20, g + 90, C3C_BRICK, 140, WH); else C3_CabBox(&B, a - 7, a + 7, df - 7, df + 7, g - 20, g + 105, -1, 0, 0xff000000u | (ft & 0xffffffu)); } } } }
        E = Eh; R = Rh; }
    else {   /* the woodshed: a lean-to open at the front, a stack of firewood in it */
        double Ef = fl + P->eave, Eb = fl + P->rise; unsigned bt = C3_CT(0x5a7090u);
        double qe0[4][3] = { { 0, D, fl }, { 0, 0, fl }, { 0, 0, Ef }, { 0, D, Eb } }, qe1[4][3] = { { W, 0, fl }, { W, D, fl }, { W, D, Eb }, { W, 0, Ef } }, qr[4][3] = { { -40, -70, Ef + 8 }, { W + 40, -70, Ef + 8 }, { W + 40, D + 50, Eb - 4 }, { -40, D + 50, Eb - 4 } };
        float ue[8]; ue[0] = 0; ue[1] = (float)((Ef - fl) / 240); ue[2] = (float)(D / 240); ue[3] = ue[1]; ue[4] = ue[2]; ue[5] = 0; ue[6] = 0; ue[7] = 0;
        C3_CabBox(&B, -10, W + 10, -10, D + 10, foot, fl, C3C_STONE, 160, WH);
        C3_CabRect(&B, W, D, 0, D, fl, Eb, C3C_BOARD, 240, Eb, bt); C3_CabQ(&B, qe0, C3C_BOARD, ue, bt); C3_CabQ(&B, qe1, C3C_BOARD, ue, bt);
        C3_CabRoof(&B, qr, C3C_SHINGLE, 200, WH);
        for (i = 0; i < 2; i++) { double a = i ? W - 14 : 14; C3_CabBox(&B, a - 10, a + 10, -10, 10, fl, Ef, C3C_BOARD, 240, bt); }
        C3_CabBox(&B, 30, W - 30, D * 0.25, D - 20, fl, fl + 210, C3C_LOGS, 60, C3_CT(0xa0d0f0u)); }
    if (P->kind == C3_CAB_LOG || P->kind == C3_CAB_AFRAME || P->kind == C3_CAB_LODGE || P->kind == C3_CAB_RANGER) {   /* a cabin's yard (user, 2026-11-29 "give them more wooden post fences",
                                                                     "fill up the large empty spaces"): on most lots a split-rail fence along the front line and down both ends (a gap for the
                                                                     driveway), a woodpile at one end, a chopping block */
        double yg = fl - 30, df = -P->sb + 50, la = -P->a0 + 40, lb = P->lot - P->a0 - 40, am = W * 0.5; unsigned rail = C3_CT(0x46607cu), post = C3_CT(0x3a506au); int e;
        if ((s >> 19) % 10 < 8) {
            for (e = 0; e < 3; e++) {   /* (the front: two runs either side of the driveway; then the two ends) */
                double x0 = e == 0 ? la : e == 1 ? am + 180 : 0, x1 = e == 0 ? am - 180 : e == 1 ? lb : 0;
                int q;   /* (each post on the ground under it, the rails from post to post along the slope: user, 2026-11-29 "the fences ... dont angle with the hills") */
                for (q = 0; q < (e < 2 ? 1 : 2); q++) {
                    double ax = q ? lb : la, d1 = D * 0.6, len = e < 2 ? x1 - x0 : d1 - df, st, pa = 0, pd = 0, pg = 0; int j, np;
                    if (e < 2 && len < 120) continue;
                    np = (int)ceil(len / 280); st = len / np;
                    for (j = 0; j <= np; j++) { double pa1 = e < 2 ? x0 + st * j : ax, pd1 = e < 2 ? df : df + st * j, g = C3_CabGY(&B, pa1, pd1);
                        C3_CabBox(&B, pa1 - 7, pa1 + 7, pd1 - 7, pd1 + 7, g - 20, g + 115, C3C_BOARD, 240, post);
                        if (j) { C3_CabBeam(&B, pa, pd, pa1, pd1, 4, pg + 44, g + 44, 12, C3C_BOARD, 240, rail); C3_CabBeam(&B, pa, pd, pa1, pd1, 4, pg + 88, g + 88, 12, C3C_BOARD, 240, rail); }
                        pa = pa1; pd = pd1; pg = g; } } } }
        {   double wa = (s >> 21) & 1 ? W + 70 : -330; yg = C3_CabGY(&B, wa + 130, D * 0.3 + 45) - 5;
            if (wa > -P->a0 + 40 && wa + 260 < lb + 40) C3_CabBox(&B, wa, wa + 260, D * 0.3, D * 0.3 + 90, yg - 15, yg + 145, C3C_LOGS, 60, C3_CT(0xa0d0f0u));   /* (the woodpile) */
            C3_CabLog(&B, wa + 130, wa + 130, D * 0.3 - 120, D * 0.3 - 60, yg + 30, 30, 0xff34485eu, 0); } }   /* (a chopping block, on its end) */
    if (c->recBldg) {   /* (its footprint: its shadow - world3d.inc W3BldgShadows) */
        if (c->nbldg == c->capBldg) { int nc = c->capBldg ? c->capBldg * 2 : 1024; C3Bldg *nb = (C3Bldg *)realloc(c->bldg, sizeof(C3Bldg) * nc); if (nb) { c->bldg = nb; c->capBldg = nc; } }
        if (c->nbldg < c->capBldg) { C3Bldg *Bd = &c->bldg[c->nbldg++];
            C3_CabPt(&B, 0, 0, fl, Bd->f[0]); C3_CabPt(&B, 0, D, fl, Bd->f[1]); C3_CabPt(&B, W, D, fl, Bd->f[2]); C3_CabPt(&B, W, 0, fl, Bd->f[3]);
            Bd->h = (float)(P->kind == C3_CAB_AFRAME ? (R - fl) * 0.6 : P->kind == C3_CAB_SHED ? P->eave : P->kind == C3_CAB_LOGPILE ? 200 : E - fl + P->rise * 0.5); Bd->piece = P->start; } }
}
static void C3_CabObst(C3Course *c, const C3CabPlan *P, int k, int side, double uf)   /* the building's solid footprint on piece k (each piece its own: C3_BuildRange clears a piece's as it builds it) */
{   double sg = side ? 1 : -1, p0 = P->start + P->a0 / c->L, r = (P->W < P->D ? P->W : P->D) * 0.5, n, t;
    int along = P->W >= P->D, j;
    n = floor((along ? P->W : P->D) / r);
    for (j = 0; j <= (int)n; j++) { t = n > 0 ? r * 0.5 + ((along ? P->W : P->D) - r) * j / n : 0;
        {   double a = along ? t : P->W * 0.5, d = along ? P->D * 0.5 : t, p = p0 + a / c->L;
            if ((int)floor(p) == k) C3_Obst(c, p, uf + sg * (P->sb + d), r * 0.9); } }
    for (j = 0; j < 3; j++) { double a, d, p; unsigned pk; if (!C3_LawnTree(P, j, &a, &d, &pk)) continue;   /* (the lawn's trees: their trunks) */
        p = p0 + a / c->L; if ((int)floor(p) == k) C3_Obst(c, p, uf + sg * (P->sb + d), 40); } }
/* the facade of the buildings on piece k's terrain side (C3_SideBld): RrcExtra.bldCode from the sprite sets loaded nearest k that have it as a facade; 0 none */
static int C3_BandFacade(RxAssets *ra, const RoadSection *s, int k, int h, int side, int *fac, double *fh)
{
    unsigned code; int r, d;
    if (!C3_SideBld(ra, s, k, h, side) || C3_CabCode(ra, k, h, side) >= 0) return 0;   /* (a forest building's lot: no row of facades - C3_Cabin) */
    code = ra->ext[k].bldCode[h & 1][side & 1];
    for (r = 0; r < ra->next; r++) for (d = -1; d <= 1; d += 2) {
        int j = k + d * r; RxSet *st; unsigned t; const unsigned char *g;
        if ((r == 0 && d > 0) || j < 0 || j >= ra->next || !(st = RX_SetFor(ra, j, h, (int)(code >> 6) & 3))) continue;
        t = RX_Lookup(st, 1, code, NULL, 0); g = (const unsigned char *)RX_W(st, RX_Entry(st, 1, code, NULL, 0), 0x20);
        if (!t || !g || *(const unsigned *)g != 0x434c4750 || g[0x16] * 16 <= 0x10 || (*fac = RX_TexIn(ra, st, t)) < 0) continue;
        *fh = g[0x16] * 16; C3_FacadeVary(ra, k, h, side, fac, fh); C3_FacPick(ra, k, h, side, fac); return 1;
    }
    return 0;
}
static double C3_FacadeH(C3Course *c, RxAssets *ra, int k, int h, int side)
{
    const RoadSection *s;
    if (k < 0 || k >= c->n || (h && c->piece[k].layout != 2)) return 0;
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    if (C3_SideKind(ra, s, k, h, side) != SEC_OPEN || (s->kindFlags & 0x20) || RX_SideTex(ra, s, k, h, side, 0) < 0) return 0;
    {   int fac = RX_SideTex(ra, s, k, h, side, 0); double fh = RX_FacadeHeight(ra, s, k, h, side); C3_FacadeVary(ra, k, h, side, &fac, &fh); return fh; }
}
/* the height of piece k's buildings on that side when they stand on the same line as those being put up (kind: c->bldKind - a street's, or a terrain side's
   from the same band); 0 otherwise: the row ends there, its end wall drawn (user, 2026-11-17: "the buildings should always just have closed faces") */
static double C3_FacadeLike(C3Course *c, RxAssets *ra, int k, int h, int side, int kind)
{
    const RoadSection *s; int fac; double fh = 0;
    if (k < 0 || k >= c->n || (h && c->piece[k].layout != 2)) return 0;
    if (!kind) return C3_FacadeH(c, ra, k, h, side);
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    return C3_SideBld(ra, s, k, h, side) == kind && C3_BandFacade(ra, s, k, h, side, &fac, &fh) ? fh : 0;
}

/* a building behind a facade (the game only draws the front, rr_SkidMarkDraw): the facade, a roof and a back wall C3_BLDG deep, and an end wall
   where the piece before / after has no facade or another height (rows of buildings end at cross streets).  It runs from piece position pa to pb
   (k .. k + 1, shorter beside a cross street: C3_Corner); corner[end] = an end wall there whatever the neighbour */
#define C3_BLDG 1500.0
#define C3_SHOPH (g_c3ShopH > 0 ? g_c3ShopH : C3_ShopHInit())   /* a shop floor's height, the same on every building (a lane ~250 wide; the door ~0.45 of it under the sign band - user, 2026-11-29: "the doors should be
                            same height so people could potentially enter them"; it was 400, or the picture's own shop line's height from 320 up; then 520 - a pedestrian by the
                            shop front reached the top of the shop windows, user notes 2026-12-19 City 48 "some of the buildings ground level look too small ... make sure they are
                            people height": 760, the upper storeys at the same scale; then halved to 380 (user, 2026-12-19 late: "all the first floors height for the buildings need to be
                            halved ... they look like giants live there"). Test switch RR_OLDSHOPH=1: 520; g_c3ShopH / C3_ShopHInit above C3_FacadeVary) */
/* a City facade's own shop floor height (user, 2026-12-19 late: "some of them look abit too big or too small still can you look at all the textures and make sure they are a nice
   height roughly abit higher 20%~ than the height of a standard pedestrian"): its door made C3_DOORH tall - the game's pedestrians are 132..146 units (jogger, bus stop, skater:
   their quads over the road, W3MapObj), 1.2 times that.  k_c3ShopDoor = FAC<nn>'s door height in hundredths of its shop floor (the picture below shopV), read off each picture;
   a front of glass with no door (offices) its glass made 1.6 pedestrians tall (entered as glass x 168 / 225); FAC00 / 07 / 12 / 16 (their shop line high - only the openings' tops
   in the band, no door) 44 = C3_SHOPH as before.  Clamped to 200 .. 560.  Test switch RR_SHOPFLAT=1: C3_SHOPH on every facade, as before */
#define C3_DOORH 168.0
static const unsigned char k_c3ShopDoor[80] = {
    44, 73, 73, 74, 68, 57, 47, 44, 74, 70,  64, 72, 44, 55, 48, 74, 44, 47, 55, 72,   /* FAC00 .. 19 */
    70, 72, 73, 74, 70, 70, 58, 74, 53, 53,  58, 62, 72, 55, 58, 73,  0,  0,  0,  0,   /* FAC20 .. 39 (36 .. 39: none) */
    56, 56, 54, 54, 56, 64, 62, 68, 62, 55,  52, 55, 54, 54, 54, 47, 54, 54, 54, 54,   /* FAC40 .. 59 */
    54, 54, 54, 42, 45, 45, 48, 58, 58, 45,  48, 45, 68, 68, 68, 60, 68, 68, 68, 68 }; /* FAC60 .. 79 */
static double C3_TexShopH(const RxTex *tx)
{   static int fl = -1; int i; double h;
    if (fl < 0) fl = getenv("RR_SHOPFLAT") != NULL || getenv("RR_OLDSHOPH") != NULL;
    if (fl || strncmp(tx->name, "CITYFC", 6) || (i = atoi(tx->name + 6)) < 0 || i >= 80 || !k_c3ShopDoor[i]) return C3_SHOPH;
    h = C3_DOORH * 100.0 / k_c3ShopDoor[i]; return h < 200 ? 200 : h > 560 ? 560 : h; }
/* a canvas awning over a shop front of the City set (user, 2026-11-29: "can you do actual awnings please on different variety buildigns?"): on about 2 buildings in 5 that have no
   awning painted on (FAC00 / 06 / 26 / 28 / 30 have), striped, the whole building long; sloping out from under the sign band over the footpath, a valance at its front, closed ends */
static unsigned C3_Dim(unsigned rgba, double f)   /* rgba's colour times f */
{   unsigned o = rgba & 0xff000000u; int j; for (j = 0; j < 3; j++) o |= (unsigned)(((rgba >> (8 * j)) & 255) * f) << (8 * j); return o; }
static void C3_Awning(C3Course *c, int k, int h, int side, double pa, double pb, double x0, double x1, double t0, double t1, double sl, int fi)
{
    static const unsigned col[6][2] = { { 0xff2a2ab8u, 0xffe8ecf0u }, { 0xff2e7a2eu, 0xffe0e8e8u }, { 0xff8a4a1eu, 0xffd8e4ecu }, { 0xff303030u, 0xff2a8ae0u },
                                        { 0xff1c5ab4u, 0xffe8f0f0u }, { 0xff6a2a7au, 0xffd8d8e0u } };
    int b = C3_BldgStart(k, h, side), e = C3_BldgStart(k + 1, h, side) != b, s0 = b == k, n, j; unsigned ca, cb;
    double sg = side ? 1 : -1, out = -sg, top = sl * 0.70, low = sl * 0.56, val = 34, dep = 125, p0 = pa, p1 = pb;
    if (!getenv("RR_SHOPFLAT") && !getenv("RR_OLDSHOPH")) {   /* (its low edge over the door - C3_DOORH - not a share of a shop floor that is now the facade's own, C3_TexShopH: on a short one
                                                                 it hung across the doors, user 2026-12-19 late "the covers are at the wrong height now ... go up abit") */
        if (low < C3_DOORH + 22) low = C3_DOORH + 22;
        if (top < low + 40) top = low + 40; }
    if (fi == 0 || fi == 6 || fi == 26 || fi == 28 || fi == 30 || C3_Hu(b * 7 + 3, side * 5 + h * 3 + 1.5) >= 0.42 || (c->skRa && C3_FacIndustrial(c->skRa, c->skRa->gen0 + fi))) return;   /* (no awning on a warehouse) */
    { int ci = (int)(C3_Hu(b * 3 + 11, side + h * 2 + 4.5) * 6) % 6; ca = col[ci][0]; cb = col[ci][1]; }
    if (s0) p0 = pa + 40.0 / c->L; if (e) p1 = pb - 40.0 / c->L;
    if (p1 - p0 < 1e-3) return;
    n = (int)((p1 - p0) * c->L / 70.0); if (n < 1) n = 1;
    for (j = 0; j < n; j++) {
        double qa = p0 + (p1 - p0) * j / n, qb = p0 + (p1 - p0) * (j + 1) / n, fa = (qa - pa) / (pb - pa), fb = (qb - pa) / (pb - pa);
        double xa = x0 + (x1 - x0) * fa, xb = x0 + (x1 - x0) * fb, ta = t0 + (t1 - t0) * fa, tb = t0 + (t1 - t0) * fb;
        unsigned cl = ((int)floor(qa * c->L / 70.0 + 0.5) & 1) ? ca : cb; float A[3], B[3], C[3], D[3];
        C3_Point(c, qa, xa - out * 2, ta + top, A); C3_Point(c, qa, xa + out * dep, ta + low, B); C3_Point(c, qb, xb + out * dep, tb + low, C); C3_Point(c, qb, xb - out * 2, tb + top, D);
        C3_Quad(c, A, B, C, D, cl); C3_Quad(c, D, C, B, A, C3_Dim(cl, 0.62));   /* (the canvas: its underside darker) */
        C3_Point(c, qa, xa + out * dep, ta + low, A); C3_Point(c, qa, xa + out * dep, ta + low - val, B); C3_Point(c, qb, xb + out * dep, tb + low - val, C); C3_Point(c, qb, xb + out * dep, tb + low, D);
        C3_Quad(c, A, B, C, D, cl); C3_Quad(c, D, C, B, A, cl);   /* (the valance) */
    }
    for (j = 0; j < 2; j++) {   /* (its ends: a triangle of canvas and the valance's end) */
        double q = j ? p1 : p0, f = (q - pa) / (pb - pa), x = x0 + (x1 - x0) * f, t = t0 + (t1 - t0) * f; float A[3], B[3], C[3], D[3];
        if (!(j ? e : s0)) continue;
        C3_Point(c, q, x, t + top, A); C3_Point(c, q, x + out * dep, t + low, B); C3_Point(c, q, x + out * dep, t + low - val, C); C3_Point(c, q, x, t + low - val, D);
        C3_Quad(c, A, B, C, D, C3_Dim(ca, 0.8)); C3_Quad(c, D, C, B, A, C3_Dim(ca, 0.8));
    }
}
static int g_c3BldgBackOn; static double g_c3BldgBack[2]; static double g_c3BldgDepth;   /* (C3_Building: > 0 = this depth instead of C3_BLDG - C3_ForkBlocks' small buildings) */
static int g_c3BackRow, g_c3BackStart;   /* (C3_Building: a building of the City's back row, C3_BackRow - no signs, awnings or street furniture, end walls only at its corners; its first piece) */
static void C3_Building(C3Course *c, int k, int h, int side, double pa, double pb, double x0, double x1, double t0, double t1, double fh, int fac,
                        RxAssets *ra, const int *corner)
{
    double sg = side ? 1 : -1, bd = g_c3BldgDepth > 0 ? g_c3BldgDepth : C3_BLDG, b0 = g_c3BldgBackOn ? g_c3BldgBack[0] : x0 + sg * bd, b1 = g_c3BldgBackOn ? g_c3BldgBack[1] : x1 + sg * bd;   /* (g_c3BldgBackOn: its back at these laterals - the fork's flatiron, its back along road B) */   /* (bd: its depth - g_c3BldgDepth, a fork's small buildings) */
    RxTex *tx = &ra->tex[fac];
    {   static int lg = -2, a0, a1; if (lg == -2) { const char *e = getenv("RR_BLDLOG"); lg = e && sscanf(e, "%d %d", &a0, &a1) == 2; }   /* (test switch RR_BLDLOG="<from> <to>": every building there) */
        if (lg > 0 && k >= a0 && k <= a1) LOG("bldlog k %d h %d side %d p %.2f..%.2f x %.0f %.0f back %d fh %.0f bk %d backrow %d '%.8s' corner %d %d", k, h, side, pa, pb, x0, x1, g_c3BldgBackOn, fh, c->bldKind, g_c3BackRow, tx->name, corner ? corner[0] : -1, corner ? corner[1] : -1); }
    /* the game puts the whole texture on each segment's facade (one sprite per view segment): stretched near the camera, narrow far out where its
       depth is squeezed.  Here half the copies of square texels: 0.5 or 1 per segment (compared side by side with the original) */
    double texel = fh / (tx->h > 0 ? tx->h : 1), sq = c->L / ((tx->w > 0 ? tx->w : 64) * texel), n = sq < 1.5 ? 0.5 : 1, per = c->L / n;
    float uk0 = (float)(pa * n), uk1 = (float)(pb * n), ud = (float)(bd / per);
    tx->key = 1; tx->facade = 1;   /* drawn as sprites by the game: index 0 is see-through (roof outlines ...); facade: lit windows at night (world3d.inc W3GpuTex) */
    unsigned roof = 0xff3c3a38u; int end; double sl = tx->shopV > 0 && tx->shopV < 1 ? C3_TexShopH(tx) : 0;
    /* a skyscraper's own look (user, 2026-12-02 "can you do more variety for the sky scrapers"): each tower (once per building: C3_BldgStart) its glass tinted one of six ways -
       clear, blue, green, bronze, teal, steel - and its top one of seven: flat with plant on the roof, a set-back tier (the same front, inset, a fifth as tall again), a tier and a spire,
       a spire, antenna masts, a tier and masts, a water tank on a frame (C3_TowerTop below) */
    int tw = C3_FacTower(ra, fac); unsigned hv = 0, ft = 0xfeffffffu, fe = 0xfec8c8c8u;
    if (tw) { static const unsigned pal[6] = { 0xfeffffffu, 0xfff4dcc8u, 0xfedcf0ccu, 0xfeb8d4f4u, 0xfeece4c0u, 0xfed0ccc8u };
        hv = (unsigned)(g_c3BackRow ? g_c3BackStart + 99991 : C3_BldgStart(k, h, side)) * 2654435761u ^ (unsigned)(side * 40503 + h * 977 + 4242); hv ^= hv >> 15; hv *= 2246822519u; hv ^= hv >> 13;
        ft = pal[(hv >> 3) % 6] | 0xfe000000u; ft &= 0xfeffffffu;
        fe = 0xfe000000u | (((ft & 0xff) * 200 / 255) | (((ft >> 8) & 0xff) * 200 / 255) << 8 | (((ft >> 16) & 0xff) * 200 / 255) << 16); }   /* (the shop line's height: one for all - C3_SHOPH) */
    if (sl > fh * 0.6 && (getenv("RR_OLDSHOPH") || sl > fh * 0.8)) sl = 0;   /* (a low building: as the picture is - the City set's are C3_SHOPMIN shop floors tall at least, C3_FacadeVary) */
    {   float a[3], b[3], cc[3], d[3], uv[8];
        uv[0] = uk0; uv[1] = 1; uv[2] = uk0; uv[3] = 0; uv[4] = uk1; uv[5] = 0; uv[6] = uk1; uv[7] = 1;   /* a / b = foot / top at pa, cc / d = top / foot at pb */
        if (sl > 0) {   /* facade: its shop floor (the picture below its shop line) a man's size whatever the building's height, the floors above it fitted to the rest (user, 2026-11-29:
                           "the shop fronts look abit odd, like sometimes they look squished like their doors are too short") */
            float v = (float)tx->shopV; uv[1] = 1; uv[3] = v; uv[5] = v; uv[7] = 1;
            C3_Point(c, pa, x0, t0, a); C3_Point(c, pa, x0, t0 + sl, b); C3_Point(c, pb, x1, t1 + sl, cc); C3_Point(c, pb, x1, t1, d);
            C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft);
            {   /* the floors above, at the shop floor's scale (user, 2026-11-30: "the first level windows on this textures dont make any sense on this building ... they should be
                   tall enough for people to enter them" - a tall building's upper floors were stretched over its whole height, each storey far taller than its shop floor): on a
                   building taller than the picture at that scale, its band of whole storeys (storyV .. shopV, ground_art.h C3_StoryBand) stacked as often as fits, its top
                   (0 .. storyV) once above, all fitted to the height exactly; else the picture's upper floors fitted as before */
                double U = sl / (1 - v), r0 = tx->storyV, A = fh - sl, cap = U * r0, bnd = U * (v - r0), y = sl, f; int m = 1, j;
                if (r0 > 0.02 && r0 < v - 0.05 && A > U * v * 1.15) {
                    m = (int)floor((A - cap) / bnd + 0.5); if (m < 1) m = 1; if (m > 40) m = 40;
                    f = A / (cap + m * bnd);
                    uv[1] = v; uv[3] = (float)r0; uv[5] = (float)r0; uv[7] = v;
                    for (j = 0; j < m; j++, y += bnd * f) {
                        C3_Point(c, pa, x0, t0 + y, a); C3_Point(c, pa, x0, t0 + y + bnd * f, b); C3_Point(c, pb, x1, t1 + y + bnd * f, cc); C3_Point(c, pb, x1, t1 + y, d);
                        C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft); }
                    uv[1] = (float)r0; uv[3] = 0; uv[5] = 0; uv[7] = (float)r0; }
                else if (A < U * v * 0.85 && !getenv("RR_OLDSHOPH")) {   /* a low building (the picture's upper floors at the shop floor's scale taller than it): the storeys right
                    above the shop at that scale, its top (cornice, storyV) on them - not all of the picture's storeys squeezed into the height, each half a man's height (user notes
                    2026-12-19 City 48 "the height is too short for the ground level") */
                    double cp = r0 > 0.02 && r0 < v - 0.05 && cap < A * 0.5 ? cap : 0, lo = A - cp;
                    uv[1] = v; uv[3] = (float)(v - lo / U); uv[5] = uv[3]; uv[7] = v;
                    C3_Point(c, pa, x0, t0 + y, a); C3_Point(c, pa, x0, t0 + y + lo, b); C3_Point(c, pb, x1, t1 + y + lo, cc); C3_Point(c, pb, x1, t1 + y, d);
                    C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft); y += lo;
                    uv[1] = (float)r0; uv[3] = 0; uv[5] = 0; uv[7] = (float)r0; }
                else { uv[1] = v; uv[3] = 0; uv[5] = 0; uv[7] = v; }
                if (fh - y > 0.5) {
                C3_Point(c, pa, x0, t0 + y, a); C3_Point(c, pa, x0, t0 + fh, b); C3_Point(c, pb, x1, t1 + fh, cc); C3_Point(c, pb, x1, t1 + y, d);
                C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft); } }
            uv[1] = 1; uv[3] = 0; uv[5] = 0; uv[7] = 1;
            if (fac >= ra->gen0 && fac < ra->gen0 + ra->ngen && !g_c3BackRow) C3_Awning(c, k, h, side, pa, pb, x0, x1, t0, t1, sl, fac - ra->gen0); }
        else {
        C3_Point(c, pa, x0, t0, a); C3_Point(c, pa, x0, t0 + fh, b); C3_Point(c, pb, x1, t1 + fh, cc); C3_Point(c, pb, x1, t1, d);
        C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft); }   /* facade (vertex alpha 254: its windows may light up at night, render3d.h) */
        C3_Point(c, pa, b0, t0, a); C3_Point(c, pa, b0, t0 + fh, b); C3_Point(c, pb, b1, t1 + fh, cc); C3_Point(c, pb, b1, t1, d);
        C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft);   /* back wall */
        if (!tx->holes) {   /* a facade with see-through texels (gables, ornate tops) has no roof: the game shows the sky there, not a slab seen from below */
            C3_Point(c, pa, x0, t0 + fh, a); C3_Point(c, pa, b0, t0 + fh, b); C3_Point(c, pb, b1, t1 + fh, cc); C3_Point(c, pb, x1, t1 + fh, d);
            C3_Quad(c, a, b, cc, d, roof);
            {   /* snow lying on the roof, bumpy (drifts), thin at the edges - vertex alpha 250: seen only while it snows (render3d.h, as C3_SnowBank) */
                enum { NA = 4, NC = 6 }; float g[NA + 1][NC + 1][3]; int ia, ic;
                for (ia = 0; ia <= NA; ia++) for (ic = 0; ic <= NC; ic++) {
                    double ta = (double)ia / NA, tc = (double)ic / NC, p = pa + (pb - pa) * ta, xf = x0 + (x1 - x0) * ta, xb = b0 + (b1 - b0) * ta, top = t0 + (t1 - t0) * ta + fh;
                    double edge = (ic == 0 || ic == NC) ? 0.15 : 1.0, x = p * 2.9 + tc * 4.1 + side * 7.0;
                    double bump = 4 + edge * (18 + 48 * (0.5 + 0.3 * sin(x * 1.7) + 0.2 * sin(x * 4.3 + tc * 9.0)));
                    C3_Point(c, p, xf + (xb - xf) * tc, top + bump, g[ia][ic]); }
                for (ia = 0; ia < NA; ia++) for (ic = 0; ic < NC; ic++) C3_Quad(c, g[ia][ic], g[ia][ic + 1], g[ia + 1][ic + 1], g[ia + 1][ic], 0xfaf2f4f8u); } }
    }
    if (!g_c3BackRow && ra->nsign > 0 && tx->shopV > 0 && !C3_FacIndustrial(ra, fac) && !C3_FacTower(ra, fac) && pb - pa > 0.4 && C3_Hu(k * 3 + 1, side * 11 + h * 5 + 2) < 0.30) {
        /* a projecting (blade) sign on about every third piece of a City-set building (CITY_SCENERY.md): upright, square to the facade, from 14 to
           134 units out over the footpath, its foot 30 over the shop line; a dark bracket to the wall at its top.  Both faces (the back one mirrored so the
           lettering reads from either way); vertex alpha 254 like the walls (the shader: its neon tubes / lettering glow at night) */
        int sg2 = ra->sign0 + (int)(C3_Hu(k * 5 + 3, side + h * 2 + 9) * ra->nsign) % ra->nsign; double f = 0.3 + 0.4 * C3_Hu(k + 7, side + 3.5), p = pa + (pb - pa) * f;
        double xw = x0 + (x1 - x0) * f, tg = t0 + (t1 - t0) * f, out = -sg, xa = xw + out * 14, xb = xw + out * 134, y0 = tg + (sl > 0 ? sl : fh * (1 - tx->shopV)) + 30, y1 = y0 + 360;
        float sv1 = 1;   /* (a shaped sign - round, oval, square, a wide board - its size in its texture's last texel, alpha 0xFE: R its width / 2, G its height / 2 (units);
                             its picture the texture's top 256 x 256 h / w - it hangs from the bracket at the blade's top (user 2026-12-19 "some should be circles, ovals,
                             rectangles, squares appropiate to the content"; analysis\city_hd\scripts\signs2.py).  RR_OLDSIGNSHAPE=1 every one the tall blade) */
        {   static int old = -1; const unsigned *gp = ra->tex[sg2].gen; if (old < 0) old = getenv("RR_OLDSIGNSHAPE") != NULL;
            if (!old && gp && ra->tex[sg2].w == 256 && ra->tex[sg2].h == 768) { unsigned m = gp[767 * 256 + 255]; double w = (m & 0xff) * 2.0, hh = ((m >> 8) & 0xff) * 2.0;
                if ((m >> 24) == 0xFE && w >= 60 && hh >= 60) { xb = xa + out * w; y0 = y1 - hh; sv1 = (float)(256.0 * hh / w / 768.0); if (sv1 > 1) sv1 = 1; } } }
        if (y1 < tg + fh - 20) {
            float a[3], b[3], cc[3], d[3], uv[8] = { 0, 1, 0, 0, 1, 0, 1, 1 };
            uv[1] = uv[7] = sv1;
            C3_Point(c, p, xa, y0, a); C3_Point(c, p, xa, y1, b); C3_Point(c, p, xb, y1, cc); C3_Point(c, p, xb, y0, d);
            {   /* (the two faces apart, 1 unit each way along the sign's normal: in one plane the front face won from both sides - its lettering read backwards
                   from behind (user 2026-12-19 shots: PAWN, POOL, PIZZA, MOTEL); RR_OLDSIGNBACK=1 as before) */
                static int old = -1; const double sside = 1.0; float n[3], e1[3], e2[3], L2, fa[3], fb[3], fc[3], fd[3], ba[3], bb[3], bc[3], bd[3]; int q;
                if (old < 0) old = getenv("RR_OLDSIGNBACK") != NULL;
                for (q = 0; q < 3; q++) { e1[q] = b[q] - a[q]; e2[q] = d[q] - a[q]; }
                n[0] = e1[1] * e2[2] - e1[2] * e2[1]; n[1] = e1[2] * e2[0] - e1[0] * e2[2]; n[2] = e1[0] * e2[1] - e1[1] * e2[0];
                L2 = (float)sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (L2 < 1e-6f || old) L2 = 1e30f;
                for (q = 0; q < 3; q++) { float o = (float)sside * n[q] / L2; fa[q] = a[q] + o; fb[q] = b[q] + o; fc[q] = cc[q] + o; fd[q] = d[q] + o; ba[q] = a[q] - o; bb[q] = b[q] - o; bc[q] = cc[q] - o; bd[q] = d[q] - o; }
                C3_QuadTint(c, fa, fb, fc, fd, 0xffffffffu, sg2, uv, 0xfeffffffu); C3_QuadTint(c, bd, bc, bb, ba, 0xffffffffu, sg2, uv, 0xfeffffffu); }
            {   double dp = 4.0 / c->L; unsigned br = 0xff303234u;   /* the bracket: a bar from the wall over the sign's top, a stay down to its middle */
                C3_Point(c, p - dp, xw, y1 + 10, a); C3_Point(c, p - dp, xb, y1 + 10, b); C3_Point(c, p + dp, xb, y1 + 10, cc); C3_Point(c, p + dp, xw, y1 + 10, d); C3_Quad(c, a, b, cc, d, br); C3_Quad(c, d, cc, b, a, br);
                C3_Point(c, p, xw, y1 + 2, a); C3_Point(c, p, xw, y1 + 12, b); C3_Point(c, p, xb, y1 + 12, cc); C3_Point(c, p, xb, y1 + 2, d); C3_Quad(c, a, b, cc, d, br); C3_Quad(c, d, cc, b, a, br); } } }
    if (!g_c3BackRow && k == C3_BldgStart(k, h, side)) {   /* once a building, on its first piece (user, 2026-12-02 "can you do like factories please and fast food chains, and different
                                                             types of factories ... the fast food chains need proper logos or signs. the signs need to be fast foody like") */
        int fn = C3_FacNum(ra, fac); double p = pa + (pb - pa) * 0.5, xw = (x0 + x1) * 0.5, tg = (t0 + t1) * 0.5, out = -sg;
        if (fn == 41 || fn == 45 || fn == 49 || (fn >= 64 && fn <= 71)) {   /* a factory: a smokestack behind its front - brick, tapering, banded, a dark rim */
            double u = xw + sg * C3_BLDG * 0.55, y = tg + fh * 0.6, top = tg + fh * (fn >= 64 && (fn & 3) == 1 ? 2.6 : 2.1), r = 95; int s2;
            unsigned brick = (fn & 3) == 1 && fn >= 64 ? 0xff38383au : 0xff3c4a8au, band = 0xffd8d8d8u, rim = 0xff202022u;   /* (ABGR; a foundry's: soot black) */
            for (s2 = 0; s2 < 6; s2++) { double z0 = y + (top - y) * s2 / 6.0, z1 = y + (top - y) * (s2 + 1) / 6.0, rr = r * (1 - 0.06 * s2);
                C3_PBox(c, p, u, z0, rr, rr, z1 - z0, brick); if (s2 == 3) C3_PBox(c, p, u, z1 - 20, rr + 6, rr + 6, 40, band); }
            C3_PBox(c, p, u, top - 10, r * 0.7 + 14, r * 0.7 + 14, 50, rim); C3_Smoke(c, p, u, top + 40); }
        if (fn >= 72 && fn <= 79 && tx->shopV > 0.2f) {   /* a fast food place: a pole sign on the footpath by its door - one grey pole, high on it a round board with the chain's
                                                             badge (its front's logo badge: facades.py ff_layout), square to the road - over the footpath, never the road (user,
                                                             2026-12-02 "the fast food signs are on the road. they should not be on the road") */
            double xp = xw + out * 150, yb = tg + 900, yt = yb + 320; float a[3], b[3], cc[3], d[3], uv[8], ub[8];
            float lv0 = 0.075f, lv1 = tx->shopV - 0.105f, hv = (lv1 - lv0) * 0.5f * 0.92f, vc = (lv0 + lv1) * 0.5f, u0 = 0.04f, u1 = 0.04f + 4.0f * hv;   /* (the badge: a circle of the layout, its u twice its v - the texture is 1 : 2) */
            unsigned post = 0xff8c8a86u;
            uv[0] = u0; uv[1] = vc + hv; uv[2] = u0; uv[3] = vc - hv; uv[4] = u1; uv[5] = vc - hv; uv[6] = u1; uv[7] = vc + hv;
            ub[0] = u1; ub[1] = vc + hv; ub[2] = u1; ub[3] = vc - hv; ub[4] = u0; ub[5] = vc - hv; ub[6] = u0; ub[7] = vc + hv;   /* (the back mirrored: it reads from either way) */
            C3_PBox(c, p, xp, tg, 9, 9, yb - tg + 10, post);
            C3_Point(c, p, xp - out * 160, yb, a); C3_Point(c, p, xp - out * 160, yt, b); C3_Point(c, p, xp + out * 160, yt, cc); C3_Point(c, p, xp + out * 160, yb, d);
            C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, 0xfeffffffu); C3_QuadTint(c, d, cc, b, a, 0xffffffffu, fac, ub, 0xfeffffffu);
            C3_Obst(c, p, xp, 20); } }
    if (tw) {   /* a tower's top (see above): kinds 1, 2, 5 a set-back tier along every piece of it, inset front and back, its ends where the building ends; the crown once, on its first piece */
        int kind = (int)((hv >> 9) % 7), tier = kind == 1 || kind == 2 || kind == 5; double ins = bd * 0.22, th = fh * 0.2, top0 = t0 + fh, top1 = t1 + fh;
        if (tier) { float a[3], b[3], cc[3], d[3], uv[8]; double fx0 = x0 + sg * ins, fx1 = x1 + sg * ins, bx0 = b0 - sg * ins, bx1 = b1 - sg * ins; int e2;
            uv[0] = uk0; uv[1] = 0.3f; uv[2] = uk0; uv[3] = 0; uv[4] = uk1; uv[5] = 0; uv[6] = uk1; uv[7] = 0.3f;   /* (the picture's top floors) */
            C3_Point(c, pa, fx0, top0, a); C3_Point(c, pa, fx0, top0 + th, b); C3_Point(c, pb, fx1, top1 + th, cc); C3_Point(c, pb, fx1, top1, d); C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft);
            C3_Point(c, pa, bx0, top0, a); C3_Point(c, pa, bx0, top0 + th, b); C3_Point(c, pb, bx1, top1 + th, cc); C3_Point(c, pb, bx1, top1, d); C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, ft);
            C3_Point(c, pa, fx0, top0 + th, a); C3_Point(c, pa, bx0, top0 + th, b); C3_Point(c, pb, bx1, top1 + th, cc); C3_Point(c, pb, fx1, top1 + th, d); C3_Quad(c, a, b, cc, d, roof);
            for (e2 = 0; e2 < 2; e2++) { int kk = e2 ? k + 1 : k; double pp = e2 ? pb : pa, fx = e2 ? fx1 : fx0, bx = e2 ? bx1 : bx0, tt = e2 ? top1 : top0; float uw[8];
                if (g_c3BackRow ? !corner[e2] : C3_BldgStart(kk, h, side) == C3_BldgStart(e2 ? k : k - 1, h, side) && (e2 || k != C3_BldgStart(k, h, side))) continue;   /* (inside the building: no end) */
                uw[0] = 0; uw[1] = 0.3f; uw[2] = ud * 0.56f; uw[3] = 0.3f; uw[4] = ud * 0.56f; uw[5] = 0; uw[6] = 0; uw[7] = 0;
                C3_Point(c, pp, fx, tt, a); C3_Point(c, pp, bx, tt, b); C3_Point(c, pp, bx, tt + th, cc); C3_Point(c, pp, fx, tt + th, d); C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uw, fe); } }
        if (k == (g_c3BackRow ? g_c3BackStart : C3_BldgStart(k, h, side))) { double p = pa + (pb - pa) * 0.5, u = (x0 + x1) * 0.5 + sg * bd * 0.5, y = (top0 + top1) * 0.5 + (tier ? th : 0), al = c->L * (pb - pa) * 0.3;
            unsigned steel = 0xff9c9a98u, dark = 0xff4a4a4cu, plant = 0xff6e6e70u;
            if (al > 260) al = 260; if (al < 60) al = 60;
            if (kind == 2 || kind == 3) {   /* a spire: a plinth, a drum, a needle */
                C3_PBox(c, p, u, y, al, al, 160, dark); C3_PBox(c, p, u, y + 160, al * 0.55, al * 0.55, 260, steel); C3_PBox(c, p, u, y + 420, 16, 16, fh * 0.28, steel); }
            else if (kind == 4 || kind == 5) {   /* antenna masts: a tall one, a shorter one, a hut at their feet */
                C3_PBox(c, p, u, y, al * 0.5, al * 0.4, 120, dark); C3_PBox(c, p, u - sg * 40, y + 120, 10, 10, fh * 0.22, steel); C3_PBox(c, p, u + sg * 70, y + 120, 8, 8, fh * 0.13, steel); }
            else if (kind == 6) {   /* a water tank on its frame */
                C3_PBox(c, p, u, y, al * 0.45, al * 0.45, 140, dark); C3_PBox(c, p, u, y + 140, al * 0.4, al * 0.4, 260, 0xff4a5c78u); C3_PBox(c, p, u, y + 400, al * 0.2, al * 0.2, 60, dark); }
            else {   /* plant on the roof: a machine house, a smaller one */
                C3_PBox(c, p, u, y, al * 0.8, bd * 0.2, 220, plant); C3_PBox(c, p, u + sg * bd * 0.22, y, al * 0.35, bd * 0.1, 150, plant); } } }
    if (c->recBldg) {   /* (its footprint: its shadow) */
        if (c->nbldg == c->capBldg) { int nc = c->capBldg ? c->capBldg * 2 : 1024; C3Bldg *nb = (C3Bldg *)realloc(c->bldg, sizeof(C3Bldg) * nc); if (nb) { c->bldg = nb; c->capBldg = nc; } }
        if (c->nbldg < c->capBldg) { C3Bldg *B = &c->bldg[c->nbldg++];
            C3_Point(c, pa, x0, t0, B->f[0]); C3_Point(c, pa, b0, t0, B->f[1]); C3_Point(c, pb, b1, t1, B->f[2]); C3_Point(c, pb, x1, t1, B->f[3]); B->h = (float)fh; B->piece = k; } }
    for (end = 0; end < 2; end++) {   /* end walls at pa (before) / pb (after) */
        int nb = end ? k + 1 : k - 1; double p = end ? pb : pa, xa = end ? x1 : x0, xb = end ? b1 : b0, t = end ? t1 : t0;
        float a[3], b[3], cc[3], d[3], uv[8];
        uv[0] = 0; uv[1] = 1; uv[2] = ud; uv[3] = 1; uv[4] = ud; uv[5] = 0; uv[6] = 0; uv[7] = 0;   /* square texels across the building's depth too */
        if (!corner[end] && (g_c3BackRow || C3_FacadeLike(c, ra, nb, h, side, c->bldKind) == fh)) continue;
        C3_Point(c, p, xa, t, a); C3_Point(c, p, xb, t, b); C3_Point(c, p, xb, t + fh, cc); C3_Point(c, p, xa, t + fh, d);
        C3_QuadTint(c, a, b, cc, d, 0xffffffffu, fac, uv, fe);   /* the side wall a little in shade (the sun shades it more, or less: render3d.h) */
    }
}

/* the sidewalk corner beside a cross street (kind flags 8 = the piece before it, 0x10 = the piece after; rr_WallStripesDraw with the corner point the
   projection puts at section +0xa0 / +0xa8, road_view.c): the sidewalk turns into the cross street - 16 tiles of 256 units outwards from its outer
   edge (set category 5, sideArg row 2), shoulderW / 256 of the piece deep at the cross street's end, with their face down to the cross street (row 3).
   The facade only starts behind the corner.  The sidewalk's own end face (lane edge -> outer edge, rr_EdgeStripDraw flag 0x10: row 1) closes the
   step too - without these faces the step was a slot through the world (the background showed through as noise at the foot of the buildings).
   Returns the depth of the corner in pieces (0 = no corner) and its piece position pc (the cross street's end) */
static double C3_Gap(const C3Course *c, int k, int h);   /* (below) */
static double C3_Corner(C3Course *c, int k, int h, int side, const RoadSection *s0, double e0, double x0, double t0, double e1, double x1, double t1,
                        RxAssets *ra, double *pc)
{
    int corner = (s0->kindFlags & 0x18) != 0, after = corner ? (s0->kindFlags & 0x10) != 0 : C3_IsCross(c, k - 1, h), n, top, face, curb;
    double sg = side ? 1 : -1, f = corner ? s0->shoulderW[side] / 256.0 : 0, pe, pi, e, x, t, xi, ti;
    float a[3], b[3], cc[3], d[3], uv[8];
    if (!C3_IsCross(c, after ? k - 1 : k + 1, h)) return 0;   /* (no corner flags: only the end face) */
    if (f < 0) f = -f;
    if (f > 1) f = 1;
    pe = after ? k : k + 1; pi = after ? k + f : k + 1 - f; *pc = pe;
    e = after ? e0 : e1; x = after ? x0 : x1; t = after ? t0 : t1;
    xi = x0 + (x1 - x0) * (pi - k); ti = t0 + (t1 - t0) * (pi - k);
    top = RX_SideTex(ra, s0, k, h, side, 3); face = RX_SideTex(ra, s0, k, h, side, 4); curb = RX_SideTex(ra, s0, k, h, side, 2);
    if (top < 0) top = RX_SideTex(ra, s0, k, h, side, 1);
    if (face < 0) face = curb;
    if (t > 0) {   /* the sidewalk's end face */
        float w = (float)(fabs(x - e) / 256.0);
        C3_Point(c, pe, e, 0, a); C3_Point(c, pe, e, t, b); C3_Point(c, pe, x, t, cc); C3_Point(c, pe, x, 0, d);
        uv[0] = 0; uv[1] = 1; uv[2] = 0; uv[3] = 0; uv[4] = w; uv[5] = 0; uv[6] = w; uv[7] = 1;   /* as the curb face: v down the face */
        { int m0 = c->nv; C3_QuadT(c, a, b, cc, d, C3_Colour(M_CURB, 0, k), curb, uv); C3_Mark(c, m0, 0xf7); }
    }
    if (f <= 0) return 0;
    {   double lim = 1e30;   /* (a split road's inner side: the tiles stop half way to the other road, as the cross street's own strips (C3_Roadside) - out 4096 they lay across it,
                               a pavement slab floating over the City's fork A at 3229..3233 from B's corner at its cross street: user note 2026-12-14 "floating foot path terrain here
                               needs to be removed"; test switch RR_OLDCORNER=1 as before) */
        static int old = -1; if (old < 0) old = getenv("RR_OLDCORNER") != NULL;
        if (!old && C3_InnerSide(c, k, h) == side) { double gp = C3_Gap(c, k, h); if (gp < 1e29) lim = gp * 0.5; }
    for (n = 0; n < 16; n++) {   /* (1 unit above the sidewalk height: the town ground beyond the sidewalk lies at it - the same plane flickered) */
        double u0 = sg * 256 * n, u1 = sg * 256 * (n + 1);
        if (fabs(x) + 256.0 * (n + 1) > lim || fabs(xi) + 256.0 * (n + 1) > lim) break;
        C3_Point(c, pe, x + u0, t + 1, a); C3_Point(c, pe, x + u1, t + 1, b); C3_Point(c, pi, xi + u1, ti + 1, cc); C3_Point(c, pi, xi + u0, ti + 1, d);
        uv[0] = 0; uv[1] = 1; uv[2] = 1; uv[3] = 1; uv[4] = 1; uv[5] = 0; uv[6] = 0; uv[7] = 0;
        { int m0 = c->nv; C3_QuadT(c, a, b, cc, d, C3_Colour(M_WALK, 0, k), top, uv); C3_Mark(c, m0, 0xf6); }   /* tile */
        if (t > 0) {
            C3_Point(c, pe, x + u0, 0, a); C3_Point(c, pe, x + u0, t + 1, b); C3_Point(c, pe, x + u1, t + 1, cc); C3_Point(c, pe, x + u1, 0, d);
            uv[0] = 0; uv[1] = 1; uv[2] = 0; uv[3] = 0; uv[4] = 1; uv[5] = 0; uv[6] = 1; uv[7] = 1;
            { int m0 = c->nv; C3_QuadT(c, a, b, cc, d, C3_Colour(M_CURB, 0, k), face, uv); C3_Mark(c, m0, 0xf7); }   /* its face */
        }
    } }
    return f;
}


/* a house's driveway (user note 2026-11-27 "for the houses can you do driveways here please"): GRAVEL from the road's edge (ue) to the front of the porch, 220 wide, in the
   middle of the house, on the ground (C3_GroundAt at each point); vertex alpha 239 (bumped as the dirt).  Not for log decks, a sawmill or a woodshed */
static double C3_GroundAt(C3Course *c, int k, int h, double x);
static double C3_DriveWide(void)   /* the Sierra's driveways wider and a little higher (user note 2026-12-15 at 1260 "make the driveways a little bit more pronouced"); RR_OLDDRIVE=1 as before */
{   static int old = -1; if (old < 0) old = getenv("RR_OLDDRIVE") != NULL; return !old && g_c3GroundTrack == 2 ? 1.45 : 1.0; }
static void C3_Driveway(C3Course *c, int h, const C3CabPlan *P, int side, double ue, double uf, const RxAssets *ra)
{   int house = P->kind == C3_CAB_HOUSE || P->kind == C3_CAB_HOUSE2, gar = (P->kind == C3_CAB_HOUSE || P->kind == C3_CAB_HOUSE2) && P->W > 1700, ge = (P->s >> 6) & 1;   /* (every house its driveway - user, 2026-11-29 "all houses must have drive ways"; a beach house's to its steps) */   /* (a house's: concrete, to its garage - C3_Cabin's) */
    double sg = side ? 1 : -1, am = gar ? (ge ? P->W - 300 : 300) : P->kind == C3_CAB_BEACH ? -160 : P->W * 0.5, pm = P->start + (P->a0 + am) / c->L, dp = (house ? 170.0 : 150.0) * C3_DriveWide() / c->L, lift = C3_DriveWide() > 1 ? 9.0 : 5.0, u1 = uf + sg * (P->sb - (gar ? 0 : house ? 200 : 300)), u[7];
    int j, q, t = ra && ra->nground > 25 ? ra->ground0 + (house ? C3_GCONCRETE : 25) : -1;
    if (getenv("RR_DRIVELOG")) LOG("world3d: driveway lot %d side %d kind %d t %d ue %.0f u1 %.0f", P->start, side, P->kind, t, ue, u1);   /* (test switch: each driveway built) */
    if (t < 0 || (u1 - ue) * sg < 60 || P->kind == C3_CAB_BEACH || P->kind == C3_CAB_LOGPILE || P->kind == C3_CAB_SAWMILL || P->kind == C3_CAB_SHED || P->kind == C3_CAB_SHACK) return;
    for (j = 0; j <= 6; j++) u[j] = ue + (u1 - ue) * j / 6.0;
    for (j = 0; j < 6; j++) { float Pq[4][3], uv[8]; int n0 = c->nv; double pa = pm - dp, pb = pm + dp, ua = u[j], ub = u[j + 1];
        C3_Point(c, pa, ua, C3_GroundAt(c, (int)floor(pa), h, ua) + lift, Pq[0]); C3_Point(c, pa, ub, C3_GroundAt(c, (int)floor(pa), h, ub) + lift, Pq[1]);   /* (5 up: over the ground's own
                                                                     torn edges and its blended seams - at 2 it did not show in the game: user note 2026-11-27 "for the houses can you do driveways here") */
        C3_Point(c, pb, ub, C3_GroundAt(c, (int)floor(pb), h, ub) + lift, Pq[2]); C3_Point(c, pb, ua, C3_GroundAt(c, (int)floor(pb), h, ua) + lift, Pq[3]);
        uv[0] = (float)(ua / 256); uv[1] = (float)(pa * c->L / 256); uv[2] = (float)(ub / 256); uv[3] = uv[1]; uv[4] = uv[2]; uv[5] = (float)(pb * c->L / 256); uv[6] = uv[0]; uv[7] = uv[5];
        if (side) C3_QuadTint(c, Pq[0], Pq[1], Pq[2], Pq[3], 0xffffffffu, t, uv, 0xffffffffu); else C3_QuadTint(c, Pq[1], Pq[0], Pq[3], Pq[2], 0xffffffffu, t, uv, 0xffffffffu);
        for (q = n0; q < c->nv; q++) c->v[q].rgba = (c->v[q].rgba & 0xffffffu) | C3_GROUNDA; } }   /* (the ground's own mode: as dirt, alpha 239, a cabin's gravel did not show on the duff) */
/* a beach house's sand (note 2026-12-27 Pacific Highway 54 "this is very flat can you add anything to make it less flat?"): low dunes from the boardwalk's edge back past the houses, one function of
   the place (piece, distance w past the boardwalk) so that they run on from lot to lot, the empty ones too - never on the boardwalk ("it shouldnt spill onto the board walk"), low under the decks
   and round the steps - with beach grass on them, and by the dice a leaning slat fence, driftwood, a few rocks.  The grid is the same on every lot: no cracks between them */
#define C3_YDN 20
#define C3_YDEPTH 1950.0
static int C3_BeachLot(const C3Course *c, const RxAssets *ra, int k, int h, int side, C3CabPlan *P)   /* the lot at piece k: 1 with sand (house, shack or empty), 0 not */
{   int cc; if (k < 0 || k >= c->n) return 0; P->kind = -1; cc = C3_CabAt(c, ra, k, h, side);
    if (cc != C3_CAB_BEACHMIX && cc != C3_CAB_BEACH && cc != C3_CAB_SHACK) return 0;   /* (not a suburb's short lot, which takes the shack too - on a lawn: Peninsula 401) */
    if (C3_CabPlanAt(c, ra, k, h, side, P)) return P->kind == C3_CAB_BEACH || P->kind == C3_CAB_SHACK;
    if (P->kind != -2) return 0;
    P->a0 = 0; P->W = 0; P->D = 0; P->sb = 0; return 1; }
static int g_c3YardDrv[96], g_c3YardND;   /* the pieces by the lot whose ground is laid tarmac or concrete - a driveway, a side street (C3_YardDrives) */
static void C3_YardDrives(const C3Course *c, const RxAssets *ra, int p0, int p1, int h, int side)
{   int j; static int old = -1; if (old < 0) old = getenv("RR_OLDYARDDRIVE") != NULL; g_c3YardND = 0; if (old) return;   /* (test switch RR_OLDYARDDRIVE=1: the sand over them, as before) */
    for (j = p0 < 0 ? 0 : p0; j < p1 && j < c->n && g_c3YardND < 96; j++) { const RoadSection *q = h ? &c->piece[j].halfB : &c->piece[j].halfA;
        if (C3_SideCells(ra, q, j, h, side, C3_GSIDEST) || C3_SideCells(ra, q, j, h, side, C3_GTLIGHTS) || C3_SideCells(ra, q, j, h, side, C3_GSTOP) || C3_SideCells(ra, q, j, h, side, C3_GCONCRETE)) g_c3YardDrv[g_c3YardND++] = j; } }
static double C3_YardDrvDist(const C3Course *c, double p)   /* units along the road from p to the nearest of them, 0 on one */
{   double d = 1e9, e; int i; for (i = 0; i < g_c3YardND; i++) { e = p < g_c3YardDrv[i] ? g_c3YardDrv[i] - p : p > g_c3YardDrv[i] + 1 ? p - g_c3YardDrv[i] - 1 : 0; if (e < d) d = e; } return d >= 1e9 ? d : d * c->L; }
static double C3_YardLift(const C3Course *c, const C3CabPlan *PP, int np, int lo, int hi, double p, double w, double dep, double w0)   /* w0: the boardwalk's edge from the lots' front line; PP: the lot and its neighbours; lo, hi: the pieces where the sand ends */
{   double n = 0.5 + 0.34 * sin(p * 0.95 + w / 330.0 + 0.9 * sin(p * 0.41)) + 0.16 * sin(p * 1.7 - w / 260.0), f = 1, e, m = 44;   /* (lower, rounder: user 2026-12-27 "can you smoothen and reduce the sand height please") */
     int i;
    e = (p - lo) * c->L / 260; if (e < f) f = e; e = (hi - p) * c->L / 260; if (e < f) f = e; e = (w - 8) / 170; if (e < f) f = e; e = (dep - w) / 260; if (e < f) f = e;
    e = C3_YardDrvDist(c, p) / 170; if (e < f) f = e;   /* (no sand on a driveway: user 2026-12-27 "I think the sand is covering the drive ways?") */
    if (f <= 0) return 0;
    f = f * f * (3 - 2 * f);
    for (i = 0; i < np; i++) { const C3CabPlan *P = &PP[i]; double a = (p - P->start) * c->L - P->a0, d = w + w0 - P->sb;
        if (P->kind < 0) continue;
        if (a > -90 && a < P->W + 90 && d > -400) { double ia = a < 0 ? 1 + a / 90 : a > P->W ? 1 - (a - P->W) / 90 : 1, id = d < -270 ? (d + 400) / 130 : 1, top = P->kind == C3_CAB_BEACH ? 28 : 14; m += (top - m) * ia * id; }   /* (under the deck, by the hut) */
        if (P->kind == C3_CAB_BEACH) { double da = a > -100 ? a + 100 : a < -420 ? -420 - a : 0, dd = fabs(d + 210) - 60, q; if (dd < 0) dd = 0; q = (sqrt(da * da + dd * dd) - 20) / 130; f *= q <= 0 ? 0 : q >= 1 ? 1 : q * q * (3 - 2 * q); } }   /* (the steps) */
    return m * f * (n < 0 ? 0 : n); }
static void C3_GrassClump(const C3Cab *b, double a, double d, double y, unsigned s)   /* beach grass: thin blades leaning out from one foot, seen from both sides */
{   static const unsigned col[4] = { 0xff4f9a86u, 0xff5aa89au, 0xff6fb8b4u, 0xff468a72u }; int i, n = 11 + (int)(s % 6);
    for (i = 0; i < n; i++) { unsigned r = C3_CabRnd(&s); double an = i * 2.4 + (r % 100) * 0.01, ln = 13 + (r >> 7) % 20, ht = 32 + (r >> 12) % 30, ca = cos(an), sa = sin(an), fa = a + ca * 6, fd = d + sa * 6; float p0[3], p1[3], m0[3], m1[3], tp[3];
        C3_CabPt(b, fa - sa * 2.6, fd + ca * 2.6, y - 8, p0); C3_CabPt(b, fa + sa * 2.6, fd - ca * 2.6, y - 8, p1);
        C3_CabPt(b, fa + ca * ln * 0.35 - sa * 2, fd + sa * ln * 0.35 + ca * 2, y + ht * 0.6, m0); C3_CabPt(b, fa + ca * ln * 0.35 + sa * 2, fd + sa * ln * 0.35 - ca * 2, y + ht * 0.6, m1); C3_CabPt(b, fa + ca * ln, fd + sa * ln, y + ht, tp);
        C3_Quad(b->c, p0, p1, m1, m0, col[(r >> 18) & 3]); C3_Quad(b->c, m0, m1, p1, p0, col[(r >> 18) & 3]); C3_Quad(b->c, m0, m1, tp, tp, col[(r >> 18) & 3]); C3_Quad(b->c, tp, tp, m1, m0, col[(r >> 18) & 3]); } }
static void C3_BeachYard(C3Course *c, const RxAssets *ra, const C3CabPlan *P, int h, int side, double uf, int iu)   /* iu: the front line's point in the rows */
{   C3Cab B; C3CabPlan PP[3]; double sg = side ? 1 : -1, len = P->lot; int np = 1, na, i, j, v, n0 = c->nv, t, lo, hi, e, io = side ? iu + 1 : iu - 1, iw = side ? (iu > 10 ? 10 : iu) : (iu < 4 ? 4 : iu);   /* (iw: the boardwalk's outer edge) */ unsigned s = P->s ^ 0x5bd1e995u; static float g[41][C3_YDN + 1][3];
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDSTILTS") != NULL; if (old) return; }   /* (test switch RR_OLDSTILTS=1: the flat sand, the high stilts) */
    if (!ra || ra->nground <= C3_GBEACH || io < 0 || io >= C3_NP) return;
    t = ra->ground0 + C3_GBEACH; B.c = c; B.sg = sg; B.p0 = P->start; B.uf = uf; B.t0 = ra->cab0; B.h = h; B.gk = -1; B.ys = 0; B.yb = 0;   /* (here a from the lot's start, d from the front line) */
    PP[0] = *P; e = P->start + (int)(P->lot / c->L + 0.5); lo = P->start; hi = e;
    if (C3_BeachLot(c, ra, P->start - 1, h, side, &PP[np])) { np++; lo -= 100; }
    if (C3_BeachLot(c, ra, e, h, side, &PP[np])) { np++; hi += 100; }
    na = (e - P->start) * 2; if (na < 2) return; if (na > 40) na = 40;
    C3_YardDrives(c, ra, P->start - 6, e + 6, h, side);
#define C3_YEDGE(a) (C3_CabGY(&B, a, 0), v = (int)floor(B.p0 + (a) / c->L), tt = B.p0 + (a) / c->L - B.gk, w0 = ((B.gr[0].u[iw] * (1 - tt) + B.gr[1].u[iw] * tt) - uf) * sg, dep = ((B.gr[0].u[io] * (1 - tt) + B.gr[1].u[io] * tt) - uf) * sg - w0 - 10, dep = dep > C3_YDEPTH ? C3_YDEPTH : dep)
#define C3_YY(a, w) (C3_YEDGE(a), C3_CabGY(&B, a, w0 + (w)) + C3_YardLift(c, PP, np, lo, hi, B.p0 + (a) / c->L, w, dep, w0))
    {   double tt, w0, dep, a, w;
        for (i = 0; i <= na; i++) { a = len * i / na; C3_YEDGE(a); for (j = 0; j <= C3_YDN; j++) { double l, y; w = dep * j / C3_YDN; if (j == 0) w = 6; l = C3_YardLift(c, PP, np, lo, hi, B.p0 + a / c->L, w, dep, w0); y = C3_CabGY(&B, a, w0 + w); C3_CabPt(&B, a, w0 + w, y + (l > 2 ? l : -12), g[i][j]); } }   /* (no lift: under the ground, the edge hidden) */
        for (i = 0; i < na; i++) for (j = 0; j < C3_YDN; j++) { float uv[8], *q[4]; int o;
            for (v = 0; v < 4; v++) { o = side ? v : v ^ 1; q[v] = g[i + (o >= 2)][j + (o == 1 || o == 2)]; uv[v * 2] = (float)(C3_YDEPTH * (j + (o == 1 || o == 2)) / C3_YDN / 512); uv[v * 2 + 1] = (float)((B.p0 * c->L + len * (i + (o >= 2)) / na) / 512); }
            {   int m = c->nv, y; C3_QuadTint(c, q[0], q[1], q[2], q[3], 0xffffffffu, t, uv, 0xffffffffu);
                for (y = m; y < c->nv; y++) for (v = 0; v < 4; v++) if (c->v[y].x == q[v][0] && c->v[y].y == q[v][1] && c->v[y].z == q[v][2]) {   /* (shaded corner by corner - C3_Shade of the slope round it - not quad by quad: round, no facets) */
                    int gi, gj, i0, i1, j0, j1; o = side ? v : v ^ 1; gi = i + (o >= 2); gj = j + (o == 1 || o == 2); i0 = gi > 0 ? gi - 1 : 0; i1 = gi < na ? gi + 1 : na; j0 = gj > 1 ? gj - 1 : gj; j1 = gj < C3_YDN ? gj + 1 : gj;
                    {   float O[3] = { 0, 0, 0 }, ea[3], ed[3]; int z; for (z = 0; z < 3; z++) { ea[z] = g[i1][gj][z] - g[i0][gj][z]; ed[z] = g[gi][j1][z] - g[gi][j0][z]; }
                        c->v[y].rgba = side ? C3_Shade(0xffffffffu, O, ed, ea) : C3_Shade(0xffffffffu, O, ea, ed); }
                    break; } } }
        C3_Mark(c, n0, 0xe7);   /* (beach sand, vertex alpha 231: render3d.h - soft ripples in relief, the shells shine) */
        {   unsigned r = C3_CabRnd(&s); double l;   /* (the grass: a single clump on about one lot in three - user 2026-12-27 "make the grass really sparingly done") */
            a = 80 + (len - 160) * ((r >> 7) % 1000) / 1000.0; w = 140 + 520.0 * ((r >> 12) % 1000) / 1000.0; C3_YEDGE(a); l = C3_YardLift(c, PP, np, lo, hi, B.p0 + a / c->L, w, dep, w0);
            if (r % 100 < 34 && l > 6) C3_GrassClump(&B, a, w0 + w, C3_YY(a, w), C3_CabRnd(&s)); }
        {   double f0 = P->kind < 0 ? 150 : P->a0 + P->W + 130, f1 = len - 90, xs[16], ws[16], ys[16]; unsigned r = C3_CabRnd(&s); int n = (int)((f1 - f0) / 58), gapd = 0;   /* (the dressing: in the gap beside the house) */
            if (n > 13) n = 13;
            if (n >= 4 && r % 100 < 60) for (i = 0; i < n; i++) { double top = 66 + (double)(C3_CabRnd(&s) % 24); a = f0 + i * 58; w = 170 + 26 * sin(i * 0.8 + (r >> 8) % 7); xs[i] = a; ys[i] = C3_YY(a, w); ws[i] = w0 + w;   /* (the slat fence: weathered, uneven) */
                if (C3_YardDrvDist(c, B.p0 + a / c->L) < 60) { gapd = 1; continue; }   /* (open at a driveway) */
                C3_CabBox(&B, a - 5, a + 5, ws[i] - 4, ws[i] + 4, ys[i] - 30, ys[i] + top, C3C_BOARD, 240, C3_CT(0x98b0c0u));
                for (j = 0; i && !gapd && j < 2; j++) C3_CabBeam(&B, xs[i - 1], ws[i - 1], a, ws[i], 2, ys[i - 1] + 22 + 28 * j, ys[i] + 22 + 28 * j, 9, C3C_BOARD, 240, C3_CT(0x90a8b8u));
                gapd = 0; C3_CabObstAt(&B, a, ws[i], 26); }
            r = C3_CabRnd(&s);
            if (n >= 4 && r % 100 < 65 && C3_YardDrvDist(c, B.p0 + (f0 + 85 + (r >> 8) % 80) / c->L) > 110) { double b2, w2, y0, y1; a = f0 + 40 + (r >> 8) % 80; w = 300 + (r >> 16) % 120; b2 = a + 90; w2 = w + 40; y0 = C3_YY(a, w); y1 = C3_YY(b2, w2); C3_CabBeam(&B, a, w0 + w, b2, w0 + w2, 9, y0 - 6, y1 - 6, 20, C3C_LOGS, 176, C3_CT(0xd0dce4u));   /* (driftwood) */
                y1 = C3_YY(a + 60, w - 50); C3_CabBeam(&B, a + 30, w0 + w + 12, a + 60, w0 + w - 50, 6, y0 - 4, y1 + 10, 13, C3C_LOGS, 176, C3_CT(0xd0dce4u)); C3_CabObstAt(&B, a + 45, w0 + w + 20, 40); }
            r = C3_CabRnd(&s);
            for (i = 0; n >= 3 && i < (int)(r % 4); i++) { unsigned q = C3_CabRnd(&s); double rr = 18 + (q >> 18) % 20; a = f0 + (q % 1000) / 1000.0 * (f1 - f0); w = 90 + (q >> 9) % 300; if (C3_YardDrvDist(c, B.p0 + a / c->L) < 60) continue; { double yy = C3_YY(a, w), pp = B.p0 + a / c->L, u = uf + sg * (w0 + w); float o[3]; C3_Point(c, pp, u, 0, o); C3_Rock(c, pp, u, yy - o[1] - rr * 0.3, rr, q, 0xff98a4b0u, ra->rockTex); C3_CabObstAt(&B, a, w0 + w, rr); } } } }
#undef C3_YY
#undef C3_YEDGE
}
/* the buildings on a terrain side (C3_SideBld): their front on the band's inner profile point, rows r0 / r1 (C3_SectionAt) */
static void C3_BandBuildings(C3Course *c, int k, int h, const RoadSection *s0, const C3Row *r0, const C3Row *r1, RxAssets *ra)
{
    int side;
    for (side = 0; side < 2; side++) {
        int fb = C3_SideBld(ra, s0, k, h, side), fac, i, corner[2] = { 0, 0 }; double fh;
        if (!fb) continue;
        {   int pt = fb == 4 ? 2 : 2 + fb; i = side ? 8 + pt : 6 - pt; }   /* (their front's point in the row: the verge's edge / profile point fb - 1 - C3_SectionK) */
        if (C3_CabCode(ra, k, h, side) >= 0) { C3CabPlan P;   /* forest buildings: one a lot, built with its first piece; each piece its part of the footprint */
            if (C3_BeachLot(c, ra, k, h, side, &P) && P.kind == -2 && k == P.start) C3_BeachYard(c, ra, &P, h, side, r0->u[i], i);   /* (an empty lot on the beach) */
            if (C3_CabPlanAt(c, ra, k, h, side, &P)) { if (k == P.start) { C3_Cabin(c, ra, &P, h, side, r0->u[i], r0->h[i] < r1->h[i] ? r0->h[i] : r1->h[i]); C3_Driveway(c, h, &P, side, r0->u[side ? 8 : 6], r0->u[i], ra); { C3CabPlan Pb; if (C3_BeachLot(c, ra, k, h, side, &Pb)) C3_BeachYard(c, ra, &P, h, side, r0->u[i], i); }
                    if ((P.kind == C3_CAB_HOUSE || P.kind == C3_CAB_HOUSE2) && C3_HouseCode(C3_CabCode(ra, k, h, side)) && !getenv("RR_OLDSUBURBROW")) {   /* (the next street's houses
                                                                                     behind - a neighbourhood in depth, user note 2026-12-15 Peninsula 463 "put houses behind the p1 houses please to give the houses
                                                                                     some depth"; then every course's houses - "where there are suburb houses ... another set of houses behind": C3_HousePush makes room) */
                        C3CabPlan Q = P; unsigned q = P.s * 2654435761u ^ 0x5bd1e995u; q ^= q >> 15;
                        Q.s = q; Q.kind = (q >> 4) % 100 < 50 ? C3_CAB_HOUSE : C3_CAB_HOUSE2; Q.sb = P.sb + P.D + 650 + (q >> 8) % 500; Q.a0 = P.a0 + ((double)((q >> 12) % 400) - 200);
                        if (Q.a0 < 60) Q.a0 = 60; if (Q.a0 + Q.W > P.lot - 60) Q.a0 = P.lot - 60 - Q.W;
                        if (Q.a0 >= 60) { g_c3CabBack = 1; C3_Cabin(c, ra, &Q, h, side, r0->u[i], r0->h[i] < r1->h[i] ? r0->h[i] : r1->h[i]); g_c3CabBack = 0; } } }
                C3_CabObst(c, &P, k, side, r0->u[i]); }
            continue; }
        if (!C3_BandFacade(ra, s0, k, h, side, &fac, &fh) || fh <= 0) continue;
        c->bldKind = fb; C3_Building(c, k, h, side, k, k + 1, r0->u[i], r1->u[i], r0->h[i], r1->h[i], fh, fac, ra, corner); c->bldKind = 0;
    }
}

/* the gutter along a road edge (vertex alpha 241: render3d.h draws the concrete pan and the drains): a strip ~45 units wide on the road at the curb's foot,
   u = 0 at the curb .. 1 out, v = the piece number (the drains' places); e0 / e1 the edge at k / k + 1, t0 / t1 the kerb's height there; lift: the road not
   sunk at its edges (C3_Lanes: a terrain side's gutter, RrcExtra.gutter 1) - the strip that much higher */
static void C3_Gutter(C3Course *c, int k, int side, double e0, double e1, double t0, double t1, double lift, double gw, double gdp)
{
    float a[3], b[3], cc[3], d[3], uv[8]; double ga, gb, gc, gd, ya, yb; int m0 = c->nv;   /* (sunk: C3_GUTD at the curb, the road's level at its outer edge) */
    if (side == 0) { ga = e0; gb = e0 + gw; gc = e1 + gw; gd = e1; uv[0] = 0; uv[2] = 1; uv[4] = 1; uv[6] = 0; ya = 0.6 - gdp + lift; yb = 0.6 + lift; }
    else { ga = e0 - gw; gb = e0; gc = e1; gd = e1 - gw; uv[0] = 1; uv[2] = 0; uv[4] = 0; uv[6] = 1; ya = 0.6 + lift; yb = 0.6 - gdp + lift; }
    uv[1] = (float)k; uv[3] = (float)k; uv[5] = (float)(k + 1); uv[7] = (float)(k + 1);
    C3_Point(c, k, ga, ya, a); C3_Point(c, k, gb, yb, b); C3_Point(c, k + 1, gc, yb, cc); C3_Point(c, k + 1, gd, ya, d);
    C3_QuadT(c, a, b, cc, d, 0xff8a8a86u, -1, uv); C3_Mark(c, m0, 0xf1);
    if (C3_Hu(k, 3.7) > 0.55f && C3_Hu(k / 6, 9.1) >= 0.25f && C3_Hu(k, 5.3) > 0.4f) {   /* a drain (render3d.h: Hu(pc, 3.7) > 0.55, not a grate run) with a
                                                                            kerb inlet (Hu(pc, 5.3) > 0.4, its grate then reaching the curb): the dark mouth in the curb face behind it */
        double f0 = 0.39, f1 = 0.61, xa = e0 + (e1 - e0) * f0 + (side ? -1 : 1), xb = e0 + (e1 - e0) * f1 + (side ? -1 : 1), y1 = (t0 + (t1 - t0) * 0.5) * 0.42;
        if (y1 > 1.5) { C3_Point(c, k + f0, xa, 0.6 - gdp + lift, a); C3_Point(c, k + f0, xa, y1, b); C3_Point(c, k + f1, xb, y1, cc); C3_Point(c, k + f1, xb, 0.6 - gdp + lift, d);
            C3_Quad(c, a, b, cc, d, 0xff0c0d0eu); C3_Quad(c, d, cc, b, a, 0xff0c0d0eu); } }
}

/* the City's back row (user, 2026-12-14: "for the city if p2 is empty can you put more buildings behind p1 to give the city some depth? so buildings behind buildings?
   they dont have to be complete buildings just give the facade that its a city"): behind a street's buildings (the facade on P1, C3_BLDG deep), where nothing is
   painted on P2 or past it, a second row a little further back - taller than the street's, so their upper floors show over it.  Its own buildings (C3_BackStart: 2 .. 7
   pieces, not the street's), facades from the City set (warehouses in the docks, towers downtown, now and then a tower elsewhere), no signs or street furniture.
   Not beside a cross street (its own rows fill that, C3_Roadside) nor on a split road's side facing the other road. */
#define C3_BACKGAP 120.0   /* (between the street's buildings' backs and the back row) */
#define C3_BACKD 1400.0    /* (the back row's depth) */
static int C3_BackStart(int k, int h, int side, int row)
{   int j; for (j = k; j > k - 6; j--) if (C3_Hu(j, side * 7 + h * 3 + 50.5 + row * 23) < 0.3) return j; return j; }
static int C3_TownBack(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDTOWNBACK") != NULL; return !old; }   /* (a town street on any course - its buildings one row deep with
                                                                     the sky behind them - gets the City's back rows too, of its own fronts: user note 2026-12-17 Napa 3033 "can you put
                                                                     additional buildings behind these buildings to make it look like theres some depth to this town"; RR_OLDTOWNBACK=1 as before) */
static int C3_BackRowAt(C3Course *c, RxAssets *ra, int k, int h, int side)   /* 1 = piece k's side gets a back row */
{
    const RoadSection *s;
    if (g_c3GroundTrack != 1 && !(g_c3GroundTrack == 4 && C3_TownBack())) return 0;   /* (Napa Valley's town street: back rows too - C3_TownBack; the other courses' streets not looked at) */
    if (!ra || (g_c3GroundTrack == 1 && (ra->ngen <= 0 || ra->tex[ra->gen0].shopV <= 0)) || k < 0 || k >= c->n || (h && c->piece[k].layout != 2)) return 0;
    s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    if (C3_SideKind(ra, s, k, h, side) != SEC_OPEN || (s->kindFlags & 0x20) || C3_IsCross(c, k - 1, h) || C3_IsCross(c, k + 1, h)) return 0;
    if (c->piece[k].layout == 2 && C3_InnerSide(c, k, h) == side) return 0;
    if (C3_CellTex(ra, k, h, side, 3) >= 0 || C3_CellTex(ra, k, h, side, 4) >= 0) return 0;   /* (P2 / past P2 painted: not empty) */
    return RX_SideTex(ra, s, k, h, side, 0) >= 0 && RX_FacadeHeight(ra, s, k, h, side) > 0; }
/* row 1: just behind the street's buildings, 2 .. 3.2 times the course's facade height; row 2 behind that, 3 .. 4.8 times and more often a tower - each row over the one in front */
static void C3_BackRow(C3Course *c, RxAssets *ra, int k, int h, int side, double pa, double pb, double xa, double xb, double ta, double tb, double base, int row)
{
    static const RxAssets *at; static int g0 = -1, ng = -1, ind[96], nind, oth[96], noth, tow[96], ntow;
    double sg = side ? 1 : -1, off = sg * (C3_BLDG + C3_BACKGAP + (row - 1) * (C3_BACKD + C3_BACKGAP)), fh, t = k > C3_CITYSKY0 ? (k - C3_CITYSKY0) / (double)(C3_CITYSKY1 - C3_CITYSKY0) : 0;
    int bs = C3_BackStart(k, h, side, row), f, cn[2]; unsigned v;
    if (t > 1) t = 1;
    if (at != ra || g0 != ra->gen0 || ng != ra->ngen) { int i; at = ra; g0 = ra->gen0; ng = ra->ngen; nind = noth = ntow = 0;
        for (i = 0; i < ra->ngen && i < 96; i++) { if (C3_FacIndustrial(ra, ra->gen0 + i)) { if (C3_FacNum(ra, ra->gen0 + i) < 72) ind[nind++] = i; } else if (C3_FacTower(ra, ra->gen0 + i)) tow[ntow++] = i; else oth[noth++] = i; } }
    v = (unsigned)bs * 2654435761u ^ (unsigned)(side * 40503 + h * 977 + 31337 + row * 7919); v ^= v >> 15; v *= 2246822519u; v ^= v >> 13;
    if (g_c3GroundTrack != 1) {   /* (another course's town: its own fronts behind - one of the course's made fronts, else the street's own - row 1 1.3 .. 1.8 times the street's height
                                     so it shows over it, row 2 1.8 .. 2.5) */
        const RoadSection *s = h ? &c->piece[k].halfB : &c->piece[k].halfA; double fq = base;
        f = RX_SideTex(ra, s, k, h, side, 0); if (f < 0) return;
        if (ra->ngen > 0) f = ra->gen0 + (int)((v >> 8) % (unsigned)ra->ngen);
        fh = fq * ((row == 1 ? 1.3 : 1.8) + ((v >> 20) % (row == 1 ? 50u : 70u)) / 100.0);
        cn[0] = k == bs || pa != k || !C3_BackRowAt(c, ra, k - 1, h, side); cn[1] = C3_BackStart(k + 1, h, side, row) != bs || pb != k + 1 || !C3_BackRowAt(c, ra, k + 1, h, side);
        g_c3BackRow = 1; g_c3BackStart = bs; g_c3BldgDepth = C3_BACKD;
        C3_Building(c, k, h, side, pa, pb, xa + off, xb + off, ta, tb, fh, f, ra, cn);
        g_c3BackRow = 0; g_c3BldgDepth = 0; return; }
    if (k >= C3_CITYIND0 && k <= C3_CITYIND1 && nind > 0) { f = ind[(v >> 8) % (unsigned)nind]; fh = base * (row == 1 ? 1.3 : 1.8) * (1 + ((v >> 20) % 60) / 100.0); }   /* (the docks: sheds and factories behind) */
    else if (ntow > 0 && (k >= C3_CITYTOW0 || ((v >> 4) % (row == 1 ? 5u : 3u)) == 0)) {   /* (a tower: downtown always, else one in five / three) */
        f = tow[(v >> 8) % (unsigned)ntow]; fh = base * ((row == 1 ? 3.4 : 4.6) + 3.6 * t + ((v >> 20) % 140) / 100.0); }
    else if (noth > 0) { f = oth[(v >> 8) % (unsigned)noth]; fh = base * ((row == 1 ? 2.0 : 3.0) + 2.0 * t + ((v >> 20) % (row == 1 ? 120u : 180u)) / 100.0); }
    else return;
    cn[0] = k == bs || pa != k || !C3_BackRowAt(c, ra, k - 1, h, side); cn[1] = C3_BackStart(k + 1, h, side, row) != bs || pb != k + 1 || !C3_BackRowAt(c, ra, k + 1, h, side);
    g_c3BackRow = 1; g_c3BackStart = bs; g_c3BldgDepth = C3_BACKD;
    C3_Building(c, k, h, side, pa, pb, xa + off, xb + off, ta, tb, fh, ra->gen0 + f, ra, cn);
    g_c3BackRow = 0; g_c3BldgDepth = 0; }

/* SEC_OPEN roadside with the track's textures: curb face and sidewalk (rr_EdgeStripDraw: set category 5, sideArg rows 1 / 0) and the facade on the
   sidewalk's outer edge (rr_SkidMarkDraw: category 1, sideTex; height from the group, WheelLaneEntriesFill) */
static double C3_Gap(const C3Course *c, int k, int h);   /* (below) */
#define C3_MERGEGAP 1800.0   /* a split street's centre lines closer than this: its inner side is road surface (C3_Roadside) */
static void C3_Roadside(C3Course *c, int k, int h, const RoadSection *s0, double o0, const RoadSection *s1, double o1, RxAssets *ra)
{
    int side;
    if (s0->kindFlags & 0x20) {   /* a cross street (rr_WheelEdgeDraw): from the lane edge outwards 16 strips of 512 units at road level - the
                                     crosswalk (g_roadTexCrosswalk = TEXG 10), then side lanes (tbl_roadTexSideLanes[(flags & 7) - 1] = TEXG 7 / 8) */
        int tab = (s0->kindFlags & 7) ? (s0->kindFlags & 7) - 1 : 0, n;
        for (side = 0; side < 2; side++) {
            double sg = side ? 1 : -1, e0 = (side ? s0->laneEdgeR : s0->laneEdgeL) + o0, e1 = (side ? s1->laneEdgeR : s1->laneEdgeL) + o1, lim = 1e30;
            if (C3_InnerSide(c, k, h) == side) { double gp = C3_Gap(c, k, h); if (gp < 1e29) lim = gp * 0.5; }   /* (a split road's inner side: its strips stop half way to the other
                                                         road - out 8192 they lay across it, a slab over the City's fork A at 3224..3226 from B's 3230: user notes 2026-12-05 "floaty road here") */
            for (n = 0; n < 16; n++) {
                if (fabs(e0) + 512.0 * (n + 1) > lim || fabs(e1) + 512.0 * (n + 1) > lim) break;
                int t = ra->global[n == 0 ? 10 : 7 + (tab & 1)];
                double a0 = e0 + sg * 512 * n, a1 = e0 + sg * 512 * (n + 1), b0 = e1 + sg * 512 * n, b1 = e1 + sg * 512 * (n + 1);
                if (side) C3_Span(c, k, a0, 0, a1, 0, b0, 0, b1, 0, C3_Colour(M_ROAD, 0, k), t, 0);
                else C3_Span(c, k, a1, 0, a0, 0, b1, 0, b0, 0, C3_Colour(M_ROAD, 0, k), t, 0);
            }
        }
        return;
    }
    for (side = 0; side < 2; side++) {   /* (the curb where C3_Side ends the road: the inner of lane edge and road edge - the road edge pulled in
                                            road edge in beside a split and leaves the lane edge, City 3263..3302 after the join: a hole down to the backdrop) */
        if (C3_SideKind(ra, s0, k, h, side) != SEC_OPEN) continue;   /* (a terrain side of an open-road piece: C3_Strip's hillside) */
        if (!getenv("RR_OLDMERGETEX") && c->piece[k].layout == 2 && s0->kind == SEC_OPEN && ra->global[17] >= 0 && C3_InnerSide(c, k, h) == side && C3_Gap(c, k, h) < C3_MERGEGAP) continue;   /* (a split
                                                                     street where the roads meet: its side facing the other road is road surface - C3_Strip's merge cells; its footpath lay flat
                                                                     there at road height, a purple-brown band down the join - user note 2026-12-14 City 3262 "that shape in the road doesnt make sense") */
        {
        double e0 = (side ? (s0->laneEdgeR < s0->edgeR ? s0->laneEdgeR : s0->edgeR) : (s0->laneEdgeL > s0->edgeL ? s0->laneEdgeL : s0->edgeL)) + o0;
        double e1 = (side ? (s1->laneEdgeR < s1->edgeR ? s1->laneEdgeR : s1->edgeR) : (s1->laneEdgeL > s1->edgeL ? s1->laneEdgeL : s1->edgeL)) + o1;
        double x0 = (side ? s0->outerR : s0->outerL) + o0, x1 = (side ? s1->outerR : s1->outerL) + o1;
        double t0 = s0->shoulderH[side], t1 = s1->shoulderH[side];
        double km, rl, gw, gdp, sgn = side ? 1 : -1;
        C3_EdgeStyle(ra, k, h, side, &km, &rl, &gw, &gdp); t0 *= km;   /* (the curb's style: C3_EdgeStyle) */
        { double k1, r1, g1, d1; C3_EdgeStyle(ra, k + 1, h, side, &k1, &r1, &g1, &d1); t1 *= k1; }   /* (its end: the next piece's - a flush footpath meeting a raised one ramps
                                                                                                    up along the piece, no step with the sky through it: user, 2026-11-19) */
        double t0e = t0 + C3_Lift(ra, k, h, side, 0), t1e = t1 + C3_Lift(ra, k + 1, h, side, 0), t0x = t0 + C3_Lift(ra, k, h, side, 1), t1x = t1 + C3_Lift(ra, k + 1, h, side, 1);   /* (the editor's heights: the curb's top, the footpath's outer edge) */
        if (C3_SideBreak(ra, s0, k, h, s1, k + 1, h, side)) { C3Row rn; C3_SectionAt(ra, s1, k + 1, h, o1, &rn); t1e = rn.h[side ? 9 : 5]; t1x = rn.h[side ? 10 : 4]; }   /* (the next piece's side another kind
                                                                          - terrain: the footpath down / up to its edge's heights, no step between them; user's note 2026-11-18) */
        int curb = RX_SideTex(ra, s0, k, h, side, 2), walk = RX_SideTex(ra, s0, k, h, side, 1), fac = RX_SideTex(ra, s0, k, h, side, 0);
        {   static int lg = -2, a0, a1; if (lg == -2) { const char *e = getenv("RR_SIDELOG"); lg = e && sscanf(e, "%d %d", &a0, &a1) == 2; }   /* (test switch RR_SIDELOG="<from> <to>": each street side's edges) */
            if (lg > 0 && k >= a0 && k <= a1) LOG("sidelog k %d h %d side %d inner %d e %.0f %.0f x %.0f %.0f o %.0f %.0f outer %.0f edge %.0f lane %.0f gap %.0f top %.0f (shoulder %d x %.2f) %.0f", k, h, side, C3_InnerSide(c, k, h), e0, e1, x0, x1, o0, o1,
                side ? s0->outerR : s0->outerL, side ? s0->edgeR : s0->edgeL, side ? s0->laneEdgeR : s0->laneEdgeL, c->piece[k].layout == 2 ? C3_Gap(c, k, h) : -1.0, t0e, (int)s0->shoulderH[side], km, t0x); }
        { int o = C3_CellTex(ra, k, h, side, 0); if (o >= 0) walk = o; if ((o = C3_CellTex(ra, k, h, side, 5)) >= 0) curb = o; }   /* (its road side / road edge painted:
                                                                                                                                   the editor's cells 0 / 5) */
        double fh = fac >= 0 ? RX_FacadeHeight(ra, s0, k, h, side) : 0;
        C3_FacadeVary(ra, k, h, side, &fac, &fh); if (fac >= 0) C3_FacPick(ra, k, h, side, &fac);   /* (the editor's facade) */
        { int m0 = c->nv; C3_Span(c, k, e0, -gdp, e0 + sgn * rl, t0e, e1, -gdp, e1 + sgn * rl, t1e, C3_Colour(M_CURB, 0, k), curb, 1); C3_Mark(c, m0, 0xf7); }   /* (rolled: its top rl out) */   /* (vertex alpha 247: the curb, 246: the sidewalk - render3d.h, the improved street textures) */
        {   /* the footpath: concrete slabs (vertex alpha 246) or, a block of ~24 pieces at a time, glossy tiles (242) - render3d.h; painted SLABS / TILES (the Course
               Editor's Footpaths list, ground_art.h): that one */
            unsigned bh = ((unsigned)(k / 24) * 2654435761u + (unsigned)side * 40503u) >> 16; int tiles = (bh & 3) == 1 || (bh & 3) == 2;
            if (walk >= 0 && walk < ra->ntex && ra->tex[walk].gen) { if (!strcmp(ra->tex[walk].name, "TILES")) tiles = 1; else if (!strcmp(ra->tex[walk].name, "SLABS")) tiles = 0; }
            int m0 = c->nv; C3_Span(c, k, e0 + sgn * rl, t0e, x0, t0x, e1 + sgn * rl, t1e, x1, t1x, C3_Colour(M_WALK, 0, k), walk, 0); C3_Mark(c, m0, tiles ? 0xf2 : 0xf6); }
        if (k > 0 && c->piece[k].layout == 2 && c->piece[k - 1].layout == 2 && s0->kind == SEC_OPEN && C3_InnerSide(c, k, h) == side && C3_Gap(c, k - 1, h) < C3_MERGEGAP
            && !getenv("RR_OLDMERGEEND")) {   /* (the footpath's first piece after the streets met - the piece before road surface out to the line: its front end stood open over
                                                 the merge cells, a black sliver under it; user note 2026-12-20 City 2997.  Its end face, kerb top and footpath down to the
                                                 road's.  RR_OLDMERGEEND=1 as before) */
            float a[3], b[3], cc[3], d[3]; double lo = -(gdp > 4 ? gdp : 4) - 2;
            C3_Point(c, k, e0, lo, a); C3_Point(c, k, x0, lo, b); C3_Point(c, k, x0, t0x, cc); C3_Point(c, k, e0 + sgn * rl, t0e, d);
            C3_Quad(c, a, b, cc, d, C3_Colour(M_WALK, 0, k)); C3_Quad(c, d, cc, b, a, C3_Colour(M_WALK, 0, k)); }
        {   int g = ra->ext && k < ra->next ? ra->ext[k].gutter[h & 1][side] & 3 : 0; if (g != 2) C3_Gutter(c, k, side, e0, e1, t0e, t1e, 0, gw, gdp); }   /* (RrcExtra.gutter 2: none) */
        {   double pc = 0, f = C3_Corner(c, k, h, side, s0, e0, x0, t0x, e1, x1, t1x, ra, &pc), pa = k, pb = k + 1, xa = x0, xb = x1, ta = t0x, tb = t1x;
            int corner[2] = { 0, 0 };
            if (f > 0) {   /* the building stops short of the cross street by the corner's depth */
                if (pc == k) { pa = k + f; corner[0] = 1; xa = x0 + (x1 - x0) * f; ta = t0x + (t1x - t0x) * f; }
                else { pb = k + 1 - f; corner[1] = 1; xb = x0 + (x1 - x0) * (1 - f); tb = t0x + (t1x - t0x) * (1 - f); }
            }
            if (fac >= 0 && fh > 0 && pb - pa > 1e-3 && c->piece[k].layout == 2 && C3_InnerSide(c, k, h) == side && !getenv("RR_OLDINNERBLD")) {   /* (a split street's side facing
                the other road: the building no deeper than the line half way to it, none where that leaves less than 300 - A's own row at 3234..3236 stood its whole depth out on
                fork B's footpath as the roads closed, user note 2026-12-14 City 3236 "This building is protruding too far out on fork path B"; RR_OLDINNERBLD=1 as before) */
                double gp = C3_Gap(c, k, h), gq = C3_Gap(c, k + 1 < c->n ? k + 1 : k, h), room = (gp < gq ? gp : gq) * 0.5 - (fabs(xa) > fabs(xb) ? fabs(xa) : fabs(xb)) - 60;
                if (gp < 1e29 && gq < 1e29 && room < C3_BLDG) { fh = room < 300 ? 0 : fh; g_c3BldgDepth = room; } }
            if (C3_TownPiece(c, ra, k, h, side)) { C3_Town(c, ra, k, h, side, o0, pa, xa, ta); fh = 0; }
            if (fac >= 0 && fh > 0 && pb - pa > 1e-3) C3_Building(c, k, h, side, pa, pb, xa, xb, ta, tb, fh, fac, ra, corner);
            if (g_c3BldgDepth > 0) { g_c3BldgDepth = 0; fh = 0; }   /* (cut short: no back rows behind it either) */
            if (fac >= 0 && fh > 0 && pb - pa > 1e-3 && C3_BackRowAt(c, ra, k, h, side)) { double bh = RX_FacadeHeight(ra, s0, k, h, side); C3_BackRow(c, ra, k, h, side, pa, pb, xa, xb, ta, tb, bh, 1); C3_BackRow(c, ra, k, h, side, pa, pb, xa, xb, ta, tb, bh, 2); }   /* (the City's back rows) */
            if (fac >= 0 && fh > 0 && pb - pa > 1e-3 && ra->ngen > 0 && ra->tex[ra->gen0].shopV > 0 && (C3_IsCross(c, k - 1, h) || C3_IsCross(c, k + 1, h))
                && !(c->piece[k].layout == 2 && C3_InnerSide(c, k, h) == side)) {   /* (not on a split road's side facing the other road: the row ran out 8800 across it -
                                                         City's fork B rode into two of A's side street rows at 3229..3236, user 2026-12-03 "the fork end has a massive building
                                                         blocking it"; there the fork's own blocks fill in, C3_ForkBlocks) */
                /* along a cross street (user note 2026-12-03 City 85: "when theres an intersection the buildings after the intersection should go far left and far right as far as
                   possible so you cant see the black"): beside the street's own corner building, more of them in a row out to where the cross street's road ends (16 x 512), each
                   its end wall to the cross street - the street lined, no dark gap down it */
                int cn[2], n; cn[0] = C3_IsCross(c, k - 1, h); cn[1] = C3_IsCross(c, k + 1, h);
                for (n = 1; n * C3_BLDG < 16 * 512 + 600; n++) { unsigned v = (unsigned)(k * 131 + n * 977 + side * 40503 + h * 7) * 2654435761u; int f = -1, t; double hh;
                    v ^= v >> 15; v *= 2246822519u; v ^= v >> 13;
                    for (t = 0; t < 20 && f < 0; t++) { int q = ra->gen0 + (int)((v >> 8) % (unsigned)ra->ngen); if (!C3_FacIndustrial(ra, q) && !C3_FacTower(ra, q)) f = q; v = v * 1664525u + 1013904223u; }
                    if (f < 0) break;
                    hh = fh * (0.75 + ((v >> 20) % 80) / 100.0);
                    C3_Building(c, k, h, side, pa, pb, xa + sgn * n * C3_BLDG, xb + sgn * n * C3_BLDG, ta, tb, hh, f, ra, cn); } }
        }
        }
    }
}

/* the section's roadside sprites (RoadSection.sprite[], rr_ScenerySpriteDraw) as upright camera-facing billboards: 2 world units per texel (the original
   draws texel steps of 8 * scale / 4), the anchor (foot point, in texels) on the ground at the sprite's lateral position, halfway along the segment */
/* (cut = 1: only the part above the anchor row - a tree in a pit: what the picture has under its ground line, the foot of the trunk and the painted
   shadow, would show over the pit, billboards being drawn over the ground in front of them) */
static void C3_BillboardEx(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra, int cut);
static void C3_Billboard(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra) { C3_BillboardEx(c, p, x, ground, t, ax, ay, unit, mirror, ra, 0); }
static void C3_BillboardEx(C3Course *c, double p, double x, double ground, int t, int ax, int ay, float unit, int mirror, const RxAssets *ra, int cut)
{
    float pt[3], x0, x1, u0, u1, top, bot, vb = 1.0f; const RxTex *tx = &ra->tex[t]; int j;
    if (!strncmp(tx->name, "ROCK", 4) && c->skRa && c->skRa->boulderTex) {   /* (a rocks sprite - a small, fuzzy picture: boulders modelled in Blender instead, as wide - user 2026-12-27 "fix 8 with blender") */
        double w = tx->w * unit, m = x + (mirror ? -1 : 1) * (tx->w * 0.5 - ax) * unit, r = w * 0.27 < 46 ? 46 : w * 0.27 > 200 ? 200 : w * 0.27; unsigned s = (unsigned)(int)(p * 16) * 2654435761u ^ (unsigned)(int)x * 668265263u;
        if (C3_ForestBoulder(c, p, m + r * 0.35, ground, r, s)) { C3_ForestBoulder(c, p - 14 / c->L, m - r * 0.95, ground, r * 0.72 < 46 ? 46 : r * 0.72, s ^ 0x5bd1e995u); C3_ForestBoulder(c, p - r * 0.8 / c->L, m + r * 1.15, ground, 46, s ^ 0x2545f491u); return; } }
    {   static int k0 = -2, k1; if (k0 == -2) { const char *e = getenv("RR_BBLOG"); k0 = e ? atoi(e) : -1; k1 = e && strchr(e, ',') ? atoi(strchr(e, ',') + 1) : k0 + 10; }   /* (test switch RR_BBLOG=k0,k1: the sprites on those pieces) */
        if (k0 >= 0 && p >= k0 && p < k1 + 1) LOG("billboard %.2f x %.0f ground %.0f %.8s h %.0f", p, x, ground, tx->name, tx->h * unit); }
    static const int o6[6] = { 0, 3, 1, 1, 3, 2 };
    C3_Point(c, p, x, ground, pt);
    if (mirror) { x0 = -unit * (tx->w - ax); x1 = unit * ax; u0 = 1; u1 = 0; }   /* mirrored: drawn leftwards from the anchor */
    else { x0 = -unit * ax; x1 = unit * (tx->w - ax); u0 = 0; u1 = 1; }
    top = unit * ay; bot = unit * (ay - tx->h);
    if (cut && ay > 0 && ay < tx->h) { bot = 0.01f; vb = (float)ay / tx->h; }
    {   int f0, f1; g_c3Pic.on = 0;   /* (C3_Obst: the hitbox of the thing at (p, x) where its picture stands) */
        if (C3_PicFoot(tx, ay, &f0, &f1)) { double m = (f0 + f1 + 1) * 0.5;
            g_c3Pic.p = p; g_c3Pic.x = x; g_c3Pic.off = unit * (mirror ? ax - m : m - ax); g_c3Pic.hw = unit * (f1 - f0 + 1) * 0.5; g_c3Pic.ht = top > 0 ? top : top - bot; g_c3Pic.on = 1; } }
    for (j = 0; j < 6; j++) {   /* corners 0 = bottom left, 1 = bottom right, 2 = top right, 3 = top left */
        int q = o6[j]; C3Vert *v;
        C3_Push(c, pt, 0xffffffffu);
        v = &c->v[c->nv - 1];
        v->tex = (float)t;
        v->ox = (q == 0 || q == 3) ? x0 : x1; v->oy = (q < 2) ? bot : top;
        v->u = (q == 0 || q == 3) ? u0 : u1; v->v = (q < 2) ? vb : 0.0f;
    }
}
/* height of the 3D ground (the cross-section mesh) at lateral x halfway along piece k, half h: the sprites stand on it (the game's own ground height
   +0x8c / +0x4c is taken under its squeezed view and the mesh interpolates between profile points, so a bush could sink into the hillside) */
static double C3_RowHeight(const C3Row *r, double x)
{
    int i; double best = -1e30;
    for (i = 0; i < C3_NP - 1; i++) {
        double a = r->u[i], b = r->u[i + 1], lo = a < b ? a : b, hi = a < b ? b : a, y;
        if (x < lo || x > hi) continue;
        y = hi > lo ? r->h[i] + (r->h[i + 1] - r->h[i]) * (x - a) / (b - a) : (r->h[i] > r->h[i + 1] ? r->h[i] : r->h[i + 1]);
        if (y > best) best = y;
    }
    return best > -1e29 ? best : 0;
}
static void C3_InnerClamp(const C3Course *c, int k, int h, C3Row *r);   /* below */
static int C3_MidCut(const C3Course *c, int k, int h);   /* below */
static void C3_GroundRows(C3Course *c, int k, int h, C3Row *r0, C3Row *r1)   /* piece k's ground rows: its own and the next's */
{
    int k1 = k + 1 < c->n ? k + 1 : k;
    const RoadPiece *p0 = &c->piece[k], *p1 = &c->piece[k1];
    const RoadSection *s0 = h ? &p0->halfB : &p0->halfA, *s1 = h ? (p1->layout == 2 ? &p1->halfB : &p1->halfA) : &p1->halfA;
    C3_SectionAt(c->skRa, s0, k, h, 0, r0); C3_SectionAt(c->skRa, s1, k1, h, 0, r1);   /* (half B: in its own frames; each side its own kind) */
    if (p0->layout == 2) { C3_InnerClamp(c, k, h, r0); if (p1->layout == 2 || (c->bfit && c->bfit[k1])) C3_InnerClamp(c, k1, h, r1); }   /* (as the mesh: beside a fork / join the inner side is
                                                                                                         the flat median, not the hillside - objects there stood in it) */
}
static double C3_GroundAt(C3Course *c, int k, int h, double x)
{
    C3Row r0, r1; C3_GroundRows(c, k, h, &r0, &r1);
    return (C3_RowHeight(&r0, x) + C3_RowHeight(&r1, x)) * 0.5;
}

/* a sprite's lateral position: on wall pieces (kinds 1..3) not beyond the wall foot - the game draws its sprites over the cliff, in 3D the rock
   would cover one standing inside its slope */
static double C3_SpriteX(const RoadSection *s, double x)
{
    if (s->kind >= SEC_WALL1 && s->kind <= SEC_WALL_SPLIT) {
        if (s->wall[2] > 0 && x < s->wall[0]) x = s->wall[0];
        if (s->wall[5] > 0 && x > s->wall[3]) x = s->wall[3];
    }
    return x;
}
/* a tree or bush standing on a city sidewalk (user: "like a normal city would have"): a small tree pit at the curb, the tree moved into it - a square
   of dark soil a little below a raised concrete rim, the rest of the footpath free for the pedestrians.  p = piece position, x = lateral (the pit's
   middle), half = half its side, g = the sidewalk's height there.  Lateral units; along the road p +- size / L */
/* (C3_RIM 6.0, above:) the rim's width (a footpath is ~250 units wide, 20 high) */
static void C3_PitTop(C3Course *c, double p0, double p1, double x0, double x1, double y, unsigned rgba)   /* a level quad, facing up */
{   float a[3], b[3], cc[3], d[3];
    C3_Point(c, p0, x0, y, a); C3_Point(c, p0, x1, y, b); C3_Point(c, p1, x1, y, cc); C3_Point(c, p1, x0, y, d);
    C3_Quad(c, a, b, cc, d, rgba); }
static void C3_PitFace(C3Course *c, double pa, double xa, double pb, double xb, double y0, double y1, unsigned rgba)   /* an upright face, both ways round */
{   float a[3], b[3], cc[3], d[3];
    C3_Point(c, pa, xa, y0, a); C3_Point(c, pa, xa, y1, b); C3_Point(c, pb, xb, y1, cc); C3_Point(c, pb, xb, y0, d);
    C3_Quad(c, a, b, cc, d, rgba); C3_Quad(c, d, cc, b, a, rgba); }
static void C3_TreePit(C3Course *c, double p, double x, double half, double g)
{
    double dp = half / c->L, rp = C3_RIM / c->L, h = 3, pa = p - dp - rp, pb = p + dp + rp, xa = x - half - C3_RIM, xb = x + half + C3_RIM;
    unsigned rim = 0xff8c9496u, soil = 0xff1a2836u, mulch = 0xff1e3448u;   /* (ABGR: pale concrete, dark soil, bark mulch) */
    C3_PitTop(c, pa, pb, xa, x - half, g + h, rim); C3_PitTop(c, pa, pb, x + half, xb, g + h, rim);   /* the rim: left and right bars, then front and back */
    C3_PitTop(c, pa, p - dp, x - half, x + half, g + h, rim); C3_PitTop(c, p + dp, pb, x - half, x + half, g + h, rim);
    C3_PitFace(c, pa, xa, pb, xa, g, g + h, rim); C3_PitFace(c, pa, xb, pb, xb, g, g + h, rim);   /* its outer sides down to the paving */
    C3_PitFace(c, pa, xa, pa, xb, g, g + h, rim); C3_PitFace(c, pb, xa, pb, xb, g, g + h, rim);
    C3_PitTop(c, p - dp, p + dp, x - half, x + half, g + 1.2, soil);   /* the soil, sunk below the rim, a patch of mulch round the trunk */
    C3_PitTop(c, p - dp * 0.45, p + dp * 0.45, x - half * 0.45, x + half * 0.45, g + 1.5, mulch);
}
/* the colour of a tree picture's foliage (ABGR): the mean of its leafy texels - opaque, not dark (trunk, painted shadow), not grey */
static unsigned C3_LeafColour(const RxAssets *ra, int t)
{
    const RxTex *tx = &ra->tex[t]; unsigned *px = RX_Rgba(ra, tx); double r = 0, g = 0, b = 0, n = 0; int i;
    if (px) for (i = 0; i < tx->w * tx->h; i++) {
        unsigned q = px[i]; int cr = q & 0xff, cg = (q >> 8) & 0xff, cb = (q >> 16) & 0xff, mx = cr > cg ? (cr > cb ? cr : cb) : (cg > cb ? cg : cb), mn = cr < cg ? (cr < cb ? cr : cb) : (cg < cb ? cg : cb);
        if ((q >> 24) < 128 || cr + cg + cb < 90 || mx - mn < 18) continue;
        r += cr; g += cg; b += cb; n++; }
    free(px);
    if (n < 8) return 0xff2c6a3au;   /* (none: a leaf green) */
    return 0xff000000u | (unsigned)(b / n) << 16 | (unsigned)(g / n) << 8 | (unsigned)(r / n);
}
/* fallen leaves round a tree pit (user: "randomly strewed around like how they were dropped ... a bit into the gutter, the tree's colour"): small flat
   leaf-shaped diamonds, most on the paving and the pit round the tree, thinning out with distance, some blown over the curb into the gutter's line.
   p, x, half, g as C3_TreePit; curb = the curb's lateral position (the road beyond it), col = the foliage colour (C3_LeafColour) */
static void C3_Leaves(C3Course *c, double p, double x, double half, double g, double curb, unsigned col)
{
    unsigned s = (unsigned)(int)(p * 977.0) * 2654435761u ^ (unsigned)(int)(x * 13.0) * 40503u; int i, n = 70;
    double dir = curb > x ? 1 : -1, rimO = half + C3_RIM;
    if (c->noGround) return;   /* (True 3D detail > Ground detail off) */
    if (getenv("RR_W3LOGPIT")) { static int m; if (m++ < 40) LOG("w3leaves piece %.1f x %.0f curb %.0f colour %08x", p, x, curb, col); }   /* (RR_W3LOGPIT=1: where the pit trees are) */
#define C3_RND() ((s = s * 1664525u + 1013904223u) >> 8) / 16777216.0
    for (i = 0; i < n; i++) {
        double lx, lz, y, ang = C3_RND() * 6.2832, len = 18 + C3_RND() * 12, wid = len * (0.45 + C3_RND() * 0.15), ca, sa, k = 0.72 + C3_RND() * 0.42, dry = C3_RND() < 0.22 ? 0.45 : 0;
        float pt[4][3]; double ox[4], oz[4]; int j; unsigned r, gg, b;
        if (i < 20) {   /* in the gutter: along the curb's foot, spread further along the road, a drift close in */
            double d = C3_RND(); lx = curb + dir * (2 + d * d * 34); lz = (C3_RND() - 0.5) * 2 * (half * 3.2); y = 1.0 - C3_GutDip() * (1 - (2 + d * d * 34) / C3_GUTW);   /* (down in the gutter's slope) */
        } else {   /* on the paving / the pit: round the trunk, denser near it */
            double rr = (0.25 + C3_RND() * C3_RND() * 2.2) * rimO, a = C3_RND() * 6.2832;
            lx = x + cos(a) * rr; lz = sin(a) * rr;
            if ((lx - curb) * dir > -2) lx = curb - dir * 2;   /* (not over the curb's edge) */
            y = (fabs(lx - x) < half && fabs(lz) < half) ? g + 1.7 : (fabs(lx - x) < rimO && fabs(lz) < rimO) ? g + 3.3 : g + 0.4;
        }
        ca = cos(ang); sa = sin(ang);   /* the diamond: tip, side, tip, side; wound like C3_PitTop's quads (facing up) */
        ox[0] = -ca * len * 0.5; oz[0] = -sa * len * 0.5; ox[2] = -ox[0]; oz[2] = -oz[0];
        ox[1] = sa * wid * 0.5; oz[1] = -ca * wid * 0.5; ox[3] = -ox[1]; oz[3] = -oz[1];
        if ((ox[1] - ox[0]) * (oz[3] - oz[0]) - (oz[1] - oz[0]) * (ox[3] - ox[0]) < 0) { double tx = ox[1], tz = oz[1]; ox[1] = ox[3]; oz[1] = oz[3]; ox[3] = tx; oz[3] = tz; }
        { double curl = 3 + C3_RND() * 7, ly[4]; ly[0] = curl; ly[1] = curl * 0.45; ly[2] = curl * 0.15; ly[3] = curl * 0.45;   /* (curled, as a dry leaf lies: one tip up - flat, at the camera's low angle, a leaf is a sliver under a pixel high) */
          for (j = 0; j < 4; j++) C3_Point(c, p + (lz + oz[j]) / c->L, lx + ox[j], y + ly[j], pt[j]); }
        r = col & 0xff; gg = (col >> 8) & 0xff; b = (col >> 16) & 0xff;   /* the tree's colour, lighter or darker, some leaves dried towards brown */
        r = (unsigned)((r * (1 - dry) + 0x8a * dry) * k); gg = (unsigned)((gg * (1 - dry) + 0x62 * dry) * k); b = (unsigned)((b * (1 - dry) + 0x30 * dry) * k);
        if (r > 255) r = 255; if (gg > 255) gg = 255; if (b > 255) b = 255;
        C3_Quad(c, pt[0], pt[1], pt[2], pt[3], 0xff000000u | b << 16 | gg << 8 | r);
    }
#undef C3_RND
}
/* a tree at lateral x (the section's own frame) beyond the curb of a town piece with the track's textures (not a cross street): 1 = it goes in a pit at
   the curb, *px = the pit's middle (the tree moved there), *half = half the pit's side (small: ~92 units on a 250-unit footpath, at most 104), *gy = the
   sidewalk's height (the pit and the tree stand on it) */
static int C3_PitAtCurb(const RoadSection *s, const RxAssets *ra, double x, double *px, double *half, double *gy, double *curb)
{
    double el = s->laneEdgeL > s->edgeL ? s->laneEdgeL : s->edgeL, er = s->laneEdgeR < s->edgeR ? s->laneEdgeR : s->edgeR, wl = el - s->outerL, wr = s->outerR - er, w;
    if (getenv("RR_W3LOGPIT")) { static int n; if (n++ < 16) LOG("w3pit x %.0f el %.0f er %.0f outer %.0f..%.0f kind %d flags %x shoulder %d %d L-side %d", x, el, er, (double)s->outerL, (double)s->outerR, s->kind, s->kindFlags, (int)s->shoulderH[0], (int)s->shoulderH[1], x < el); }   /* (test switch RR_W3LOGPIT=1: the first street trees' numbers) */
    if (!ra || s->kind != SEC_OPEN || (s->kindFlags & 0x20)) return 0;
    if (x <= el - 5) { w = wl; *gy = s->shoulderH[0]; } else if (x >= er + 5) { w = wr; *gy = s->shoulderH[1]; } else return 0;   /* (beyond the curb - on the sidewalk or further out in the building line: to the curb; the pit on the paving, at the sidewalk's own height) */
    *half = w * 0.184 < 52 ? w * 0.184 : 52; if (*half < 15) return 0;   /* (a pit ~92 units square on a 250-unit footpath) */
    *curb = x < el ? el : er; *px = x < el ? el - 10 - C3_RIM - *half : er + 10 + C3_RIM + *half;   /* (10 units of kerb left free in front of it) */
    return 1;
}
/* the road patches the game draws as standing pictures (user: "water should just be a puddle, oil an oil effect"): 1 = oil (OILP*), 2 = water (WATP*,
   WTRP*), 3 = ice (ICEPD*), 4 = gravel / sand (GRVP*, GRAVPL*, SNDP*); 0 = something else */
static int C3_PatchKind(const RxAssets *ra, int t)
{   const char *n = ra->tex[t].name;
    if (!strncmp(n, "OILP", 4)) return 1;
    if (!strncmp(n, "WATP", 4) || !strncmp(n, "WTRP", 4)) return 2;
    if (!strncmp(n, "ICEPD", 5)) return 3;
    if (!strncmp(n, "GRVP", 4) || !strncmp(n, "GRAVPL", 6) || !strncmp(n, "SNDP", 4)) return 4;
    return 0; }
/* such a patch laid flat on the ground instead: the picture's outline (its alpha) as the shape, as wide as the picture, 0.8 of that along the road,
   centred where the picture stood; oil / water / ice marked for the shader (vertex alpha 245 / 244 / 243, render3d.h: an oil film, a puddle, ice) */
static void C3_Patch(C3Course *c, double p, double x, double g, int t, int ax, float unit, int kind, const RxAssets *ra)
{
    const RxTex *tx = &ra->tex[t]; double w = unit * tx->w, cx = x + unit * (tx->w * 0.5 - ax), dp = w * 0.4 / c->L, y = g + 3;
    float a[3], b[3], cc[3], d[3], uv[8] = { 0, 0, 1, 0, 1, 1, 0, 1 }; int m0 = c->nv;
    C3_Point(c, p - dp, cx - w * 0.5, y, a); C3_Point(c, p - dp, cx + w * 0.5, y, b); C3_Point(c, p + dp, cx + w * 0.5, y, cc); C3_Point(c, p + dp, cx - w * 0.5, y, d);
    C3_QuadT(c, a, b, cc, d, 0xffffffffu, t, uv);
    if (kind <= 3) C3_Mark(c, m0, 0xf6 - kind);
}
static int C3_IsTree(const RxAssets *ra, int t) { const char *n = ra->tex[t].name; return !strncmp(n, "TREE", 4) || !strncmp(n, "BUSH", 4) || !strncmp(n, "BSH", 3); }
/* the course's own lamp post sprite (LAMPPST*, PRKGLMP*, LMPPST*: an object row's or a section's sprite somewhere on the course), found once: its picture, anchor and scale - 0 none */
static int C3_SpriteNamed(const C3Course *c, RxAssets *ra, const char *name, int *t, int *ax, int *ay, float *unit)   /* the course's sprite whose picture is called name... (its
                                                                    first placed one, the size it is placed at; else any loaded set's entry, at 2 units a texel): 1, else 0 - found once a course */
{   static struct { const void *at; int n; char nm[12]; int t, ax, ay; float u; } C[64]; static int nc; int i, k, j, L = (int)strlen(name);
    for (i = 0; i < nc; i++) if (!strcmp(C[i].nm, name)) break;
    if (i == nc) { if (nc >= 64) return 0; nc++; memset(&C[i], 0, sizeof C[i]); strncpy(C[i].nm, name, sizeof C[i].nm - 1); C[i].at = NULL; }
    if (C[i].at != (const void *)ra || C[i].n != c->n) { int ft = -1, fax = 0, fay = 0; float fu = 2;
        C[i].at = ra; C[i].n = c->n;
        for (k = 0; k < c->n && ft < 0; k++) { const RoadSection *s = &c->piece[k].halfA; int tt, a1, a2;
            for (j = -1; j < s->spriteN && j < 2 && ft < 0; j++) {
                if (j < 0) { if (!s->rowN || (s->rowCode & 0x3f) == 0x3f || (tt = RX_NarrTex(ra, k, 0, s->rowCode, 0, 0, &a1, &a2)) < 0) continue; }
                else if ((tt = RX_NarrTex(ra, k, 0, s->sprite[j].code, 4, 1, &a1, &a2)) < 0) continue;
                if (!strncmp(ra->tex[tt].name, name, (size_t)L)) { ft = tt; fax = a1; fay = a2; fu = j < 0 ? s->rowScale * 0.25f : 2.0f; } } }
        for (k = 0; k < c->n && ft < 0; k += 40) { int sl, e, cat;
            for (sl = 0; sl < 4 && ft < 0; sl++) for (e = 0; e < 64 && ft < 0; e++) for (cat = 0; cat <= 4 && ft < 0; cat += 4) { int tt, a1, a2;
                if ((tt = RX_NarrTex(ra, k, 0, (unsigned)(sl << 6 | e), cat, cat ? 1 : 0, &a1, &a2)) < 0) continue;
                if (!strncmp(ra->tex[tt].name, name, (size_t)L)) { ft = tt; fax = a1; fay = a2; fu = 2.0f; } } }
        C[i].t = ft; C[i].ax = fax; C[i].ay = fay; C[i].u = fu;
        if (getenv("RR_SIGLOG")) LOG("sprite %s: %d (%s)", name, ft, ft >= 0 ? ra->tex[ft].name : "none"); }
    if (C[i].t < 0) return 0;
    *t = C[i].t; *ax = C[i].ax; *ay = C[i].ay; *unit = C[i].u; return 1; }
static int C3_LampSprite(const C3Course *c, RxAssets *ra, int *t, int *ax, int *ay, float *unit)
{   static const void *at; static int n = -1, ft = -1, fax, fay; static float fu; int k, i;
    if (at != (const void *)ra || n != c->n) { at = ra; n = c->n; ft = -1;
        for (k = 0; k < c->n && ft < 0; k++) { const RoadSection *s = &c->piece[k].halfA; int tt, a1, a2;
            for (i = -1; i < s->spriteN && i < 2 && ft < 0; i++) {
                if (i < 0) { if (!s->rowN || (s->rowCode & 0x3f) == 0x3f || (tt = RX_NarrTex(ra, k, 0, s->rowCode, 0, 0, &a1, &a2)) < 0) continue; }
                else if ((tt = RX_NarrTex(ra, k, 0, s->sprite[i].code, 4, 1, &a1, &a2)) < 0) continue;
                if (!strncmp(ra->tex[tt].name, "LAMPPST", 7) || !strncmp(ra->tex[tt].name, "LMPPST", 6) || !strncmp(ra->tex[tt].name, "PRKGLMP", 7)) {
                    ft = tt; fax = a1; fay = a2; fu = i < 0 ? s->rowScale * 0.25f : 2.0f; } } }
        for (k = 0; k < c->n && ft < 0; k += 40) { int sl, e, cat;   /* (none placed: any loaded set's entry - every slot, entry, as a row object / a sprite) */
            for (sl = 0; sl < 4 && ft < 0; sl++) for (e = 0; e < 64 && ft < 0; e++) for (cat = 0; cat <= 4 && ft < 0; cat += 4) { int tt, a1, a2;
                if ((tt = RX_NarrTex(ra, k, 0, (unsigned)(sl << 6 | e), cat, cat ? 1 : 0, &a1, &a2)) < 0) continue;
                if (!strncmp(ra->tex[tt].name, "LAMPPST", 7) || !strncmp(ra->tex[tt].name, "LMPPST", 6) || !strncmp(ra->tex[tt].name, "PRKGLMP", 7)) { ft = tt; fax = a1; fay = a2; fu = 2.0f; } } }
        if (getenv("RR_SIGLOG")) LOG("lamp sprite: %d (%s)", ft, ft >= 0 ? ra->tex[ft].name : "none"); }
    if (ft < 0) return 0;
    *t = ft; *ax = fax; *ay = fay; *unit = fu; return 1; }
static double C3_OffFacade(C3Course *c, int k, int h, const RoadSection *s, double o, RxAssets *ra, int t, int ax, float unit, double gx, double *gh, double g0)
{   /* a City street's sign or post not into the building behind it (user, 2026-12-03 "the street signs in the city need to go towarsd the street abit more because they are being
       overlapped with the buildings"): its picture's far half clear of the facade (the footpath's outer edge) by 30, never past the kerb; the ground under it again */
    int sd = gx > o + (s->edgeL + s->edgeR) * 0.5; double hw, fac, kerb, nx;
    if (g_c3GroundTrack != 1 || t < 0 || ra->ngen <= 0 || ra->tex[ra->gen0].shopV <= 0 || C3_SideKind(ra, s, k, h, sd) != SEC_OPEN || RX_SideTex(ra, s, k, h, sd, 0) < 0) return gx;
    hw = (ax > ra->tex[t].w - ax ? ax : ra->tex[t].w - ax) * unit; fac = (sd ? s->outerR : s->outerL) + o; kerb = (sd ? s->edgeR + 25 : s->edgeL - 25) + o;
    nx = sd ? (gx + hw + 30 > fac ? fac - hw - 30 : gx) : (gx - hw - 30 < fac ? fac + hw + 30 : gx);
    if (sd ? nx < kerb : nx > kerb) nx = kerb;
    if (nx != gx) { *gh = C3_GroundAt(c, k, h, nx); if (*gh < g0) *gh = g0; }
    return nx; }
static int C3_FallSite(C3Course *c, int k, RxAssets *ra);   /* (below) */
static int C3_IsTree(const RxAssets *ra, int t);
static int C3_HighTree(const RxAssets *ra, int t, double ground, double orig)   /* a tree / bush whose original height is far over the ground here (the original's hill, not True 3D's): it stands on the ground instead -
                                                                              it floated in the sky (user 2026-12-13, Pacific Highway 2831 "a bush up in the sky"); RR_OLDFACE=1 as before */
{   static int old = -1, oldp = -1; const char *n; if (old < 0) old = getenv("RR_OLDFACE") != NULL; if (oldp < 0) oldp = getenv("RR_OLDPOSTH") != NULL;
    if (old || orig - ground <= 250 || t < 0 || t >= ra->ntex) return 0; n = ra->tex[t].name;
    return C3_IsTree(ra, t) || !_strnicmp(n, "BUSH", 4) || !_strnicmp(n, "BSH", 3)
        || (!oldp && (!_strnicmp(n, "POST", 4) || !_strnicmp(n, "FENC", 4) || !_strnicmp(n, "ROCK", 4))); }   /* (a fence post, a fence, a rock too - user note 2026-12-16 Napa 893 "Why is this
                                                                              post floating"; RR_OLDPOSTH=1 as before) */
static int C3_OffRoadOld(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDOFFROAD") != NULL; return old; }
static double C3_OffRoad(const RoadSection *s, double o, double gx, const RxTex *tx, int ax, int ay, float unit, int mirror)   /* a big picture (a barn, a tower, a house: its foot over 160
                                                                              wide) whose foot reaches within 80 of the road's edge: moved out to 80 off it (user note 2026-12-16 Napa 2917 "the fork was
                                                                              removed but the game has still got obstacles and props put in the wrong places" - the barn standing on the verge by a road
                                                                              left wide where the fork was); RR_OLDOFFROAD=1 as before */
{   int f0, f1; double a, b, eL = s->edgeL + o, eR = s->edgeR + o, m;
    if (C3_OffRoadOld() || s->edgeR <= s->edgeL || !C3_PicFoot(tx, ay, &f0, &f1)) return gx;
    a = unit * (mirror ? ax - (f1 + 1) : f0 - ax); b = unit * (mirror ? ax - f0 : f1 + 1 - ax);   /* (the foot's left and right, from gx) */
    if (b - a >= 160) m = 80;
    else if (!_strnicmp(tx->name, "MARKER", 6) || !_strnicmp(tx->name, "POST", 4)) m = 50;   /* (a reflector / marker post on the road's edge line: 50 off it - user note 2026-12-16
                                                                              Napa 4600 "can you check the posts here and move them on the side of the road", the original's MARKERA at 6 off the edge) */
    else return gx;
    if (gx > eR && gx + a < eR + m) gx += eR + m - (gx + a);
    else if (gx < eL && gx + b > eL - m) gx -= gx + b - (eL - m);
    return gx; }
static double C3_OutOfRoad(const C3Course *c, int k, int h, const RoadSection *s, double o, double gx, const RxTex *tx, int ax, int ay, float unit, int mirror)   /* a standing picture
                                                                              whose foot is on the road itself (a single road's piece, not a split one): out past the nearer edge, 50 off it (80 for a
                                                                              big one) - the road left wide where a fork was taken out (user notes 2026-12-17 Napa 2895 "this sign should be moved to the
                                                                              right", 2956 "all signs on the old fork should be moved to the right", 3056 "there are obstacles that should be on the side of
                                                                              the road, on the road"); RR_OLDONROAD=1 as before, RR_ONROADLOG=1 logs each */
{   static int old = -1, lg = -1; int f0, f1; double a, b, eL = s->edgeL + o, eR = s->edgeR + o, m, nx = gx;
    if (old < 0) { old = getenv("RR_OLDONROAD") != NULL; lg = getenv("RR_ONROADLOG") != NULL; }
    if (old || s->edgeR <= s->edgeL || c->piece[k].layout == 2 || !C3_PicFoot(tx, ay, &f0, &f1)) return gx;
    if (g_c3GroundTrack == 1) return gx;   /* (not the City: its kerbside lamps, signs and street trees stand at its own kerbs and pits - C3_PitAtCurb, C3_OffFacade) */
    {   static const char *const keep[] = { "CONE", "FNSHCON", "TIRE", "CRIT", "PILE", "BRRIC", "SLOWARW" }; int q;   /* (the original's own obstacles on the road: cones, the finish cones, tyres,
                                                                              roadkill, heaps, road-works barricades and arrows - left where they are) */
        for (q = 0; q < (int)(sizeof keep / sizeof *keep); q++) if (!_strnicmp(tx->name, keep[q], strlen(keep[q]))) return gx; }
    a = unit * (mirror ? ax - (f1 + 1) : f0 - ax); b = unit * (mirror ? ax - f0 : f1 + 1 - ax);   /* (the foot's left and right, from gx) */
    if (gx + (a + b) * 0.5 <= eL + 10 || gx + (a + b) * 0.5 >= eR - 10) return gx;   /* (its foot's middle off the road: as it is - a bench at the kerb whose foot reaches over it too) */
    m = b - a >= 160 ? 80 : 50;
    if ((gx + (a + b) * 0.5) - eL < eR - (gx + (a + b) * 0.5)) nx = eL - m - b; else nx = eR + m - a;
    if (lg) LOG("world3d: %s piece %d%c on the road at %.0f (road %.0f..%.0f): moved to %.0f", tx->name, k, h ? 'B' : 'A', gx, eL, eR, nx);
    return nx; }
static int C3_StaleForkSign(const C3Course *c, const RxAssets *ra, int k, int t)   /* a junction sign (HWYJN*) with no fork within 150 pieces: not shown - the fork it stood
                                                                              for was taken out of the course (the same note); RR_OLDOFFROAD=1 as before */
{   int q;
    if (C3_OffRoadOld() || t < 0 || t >= ra->ntex || _strnicmp(ra->tex[t].name, "HWYJN", 5)) return 0;
    for (q = k - 150; q <= k + 150; q++) if (q >= 0 && q < c->n && c->piece[q].layout == 2) return 0;
    return 1; }
static double C3_OffFace(C3Course *c, int k, int h, double gx, double *gh)   /* a course sprite whose spot is up a steep face (a cutting's wall): stepped back towards the road to its foot -
                                                                             it floated in the sky at the face's height (user 2026-12-13, Pacific Highway 2831 "a bush up in the sky"); RR_OLDFACE=1 as before */
{   int n; double sg = gx > 0 ? 1 : -1; static int old = -1; if (old < 0) old = getenv("RR_OLDFACE") != NULL; if (old) return gx;
    {   double best = *gh, bx = gx, d; (void)n;   /* (the lowest ground between it and the road - its outermost point: the foot) */
        for (d = 30; d <= 900 && fabs(gx) - d > 100; d += 30) { double g2 = C3_GroundAt(c, k, h, gx - sg * d); if (g2 < best - 1) { best = g2; bx = gx - sg * d; } }
        if (*gh - best > 250) { *gh = best; return bx; } }
    return gx; }
/* power lines (user note 2026-12-16, Napa Valley 697 "can you connect the power lines please with a powerline, do it for all power lines"): a telephone / power pole (the
   course's TELE pictures: object rows mostly, 6 .. 25 pieces apart on Napa Valley) strung to the one before it on its side of the road - the nearest TELE within C3_WIREBACK pieces back, no further than C3_WIREGAP across - by four
   sagging wires from its cross-arm's insulators (the HD picture's: 4 % of its height down, at -29 / -18 / +14 / +25 % of its width from the pole, mirrored with it) to the
   other's.  Thin dark tubes, C3_WIRESEG segments each, sagging C3_WIRESAG at mid span.  Not solid.  RR_NOWIRES=1 none */
#define C3_WIREBACK 30
#define C3_WIREGAP 1500.0
#define C3_WIRESEG 6
#define C3_WIRESAG 70.0
static int C3_IsPole(const RxAssets *ra, int t) { return t >= 0 && t < ra->ntex && !_strnicmp(ra->tex[t].name, "TELE", 4); }
/* a street tree's (or bush's) kerb pit solid over the whole pit, not the trunk only (user note 2026-12-19 City 767 "can you increase the hitbox width on the bush please they
   seem to be too slim" - the picture's foot made a street tree a ~6-unit post, bushes nothing); RR_OLDPITHIT=1 as before */
static void C3_PitSolid(C3Course *c, double pp, double gx, double half)
{   static int old = -1; if (old < 0) old = getenv("RR_OLDPITHIT") != NULL;
    if (old) return;
    g_c3Pic.on = 0; C3_Obst(c, pp, gx, half + C3_RIM); }
/* the original's pedestrian-crossing signs (XWALK*) one in C3_XWALKGAP pieces: The City has runs of them a dozen pieces apart (3422, 3434, 3441, 3473, 3500, 3516) - user note
   2026-12-19 City 3434 "can you reduce the amount of pawn signs in this area please": one is left out when the course data has another on any of the pieces before it (either
   road, from the data alone - the live stretch builds pieces in any order).  RR_OLDXWALK=1 all as before */
#define C3_XWALKGAP 40
static int C3_IsXwalk(const RxAssets *ra, int t) { return t >= 0 && t < ra->ntex && !_strnicmp(ra->tex[t].name, "XWALK", 5); }
static int C3_XwalkDrop(const C3Course *c, const RxAssets *ra, int k, int t)
{   static int old = -1; int j, h, i, ax, ay;
    if (old < 0) old = getenv("RR_OLDXWALK") != NULL;
    if (old || !C3_IsXwalk(ra, t)) return 0;
    for (j = k - 1; j >= 0 && j >= k - C3_XWALKGAP; j--) for (h = 0; h < (c->piece[j].layout == 2 ? 2 : 1); h++) { const RoadSection *s = h ? &c->piece[j].halfB : &c->piece[j].halfA;
        for (i = 0; i < s->spriteN && i < 2; i++) if (C3_IsXwalk(ra, RX_NarrTex((RxAssets *)ra, j, h, s->sprite[i].code, 4, 1, &ax, &ay))) return 1;
        if (s->rowN && (s->rowCode & 0x3f) != 0x3f && C3_IsXwalk(ra, RX_NarrTex((RxAssets *)ra, j, h, s->rowCode, 0, 0, &ax, &ay))) return 1; }
    return 0; }
/* a tree's picture (TREE*, BUSH*, BSH*, TRE*, TR<digit>*) whose foot stands in a City section's lanes: an error of the course data - the City keeps its standing pictures where the
   original put them (C3_OutOfRoad: not the City), and a tree with no kerb pit (a cross street's piece, a lane widened over the old kerb) stood in the road (user notes 2026-12-19
   City 4407 "why is there a tree in middle of the road", 4551 "can you check for all trees on the road and put them as errors"): to a pit at the nearer kerb (C3_TreeX), else (a cross street, no footpath) not drawn; logged "world3d: tree on the road" (the Course Editor's Errors box lists each:
   courseedit.c "tree on the road").  RR_OLDTREEONROAD=1 drawn as before */
static int C3_TreeName(const char *n) { return !_strnicmp(n, "TRE", 3) || !_strnicmp(n, "BUSH", 4) || !_strnicmp(n, "BSH", 3) || ((n[0] == 'T' || n[0] == 't') && (n[1] == 'R' || n[1] == 'r') && n[2] >= '0' && n[2] <= '9'); }
static int C3_TreeInLanes(const RoadSection *s, const RxAssets *ra, int t, double x)   /* (x: the section's own frame) */
{   static int old = -1; double l0, l1;
    if (old < 0) old = getenv("RR_OLDTREEONROAD") != NULL;
    if (old || g_c3GroundTrack != 1 || t < 0 || t >= ra->ntex || !C3_TreeName(ra->tex[t].name)) return 0;
    l0 = s->laneEdgeL > s->edgeL ? s->laneEdgeL : s->edgeL; l1 = s->laneEdgeR < s->edgeR ? s->laneEdgeR : s->edgeR;   /* (the kerbs as C3_PitAtCurb has them: past them, a pit) */
    return l1 > l0 && x > l0 - 5 && x < l1 + 5; }
static double C3_TreeX(const RoadSection *s, const RxAssets *ra, int t, double x)   /* where its kerb pit is looked for: in the lanes, just past the nearer kerb */
{   double l0, l1;
    if (!C3_TreeInLanes(s, ra, t, x)) return x;
    l0 = s->laneEdgeL > s->edgeL ? s->laneEdgeL : s->edgeL; l1 = s->laneEdgeR < s->edgeR ? s->laneEdgeR : s->edgeR;
    return x - l0 < l1 - x ? l0 - 10 : l1 + 10; }
static int C3_PitAtCurb(const RoadSection *s, const RxAssets *ra, double x, double *px, double *half, double *gy, double *curb);
static int C3_TreeOnRoad(const RoadSection *s, const RxAssets *ra, int t, int k, int h, double x)   /* 1 = left out: in the lanes with no kerb pit to go to */
{   double px, hp, gy, cx; int pit;
    if (!C3_TreeInLanes(s, ra, t, x)) return 0;
    pit = C3_IsTree(ra, t) && C3_PitAtCurb(s, ra, C3_TreeX(s, ra, t, x), &px, &hp, &gy, &cx);
    {   static int n; if (n++ < 200) LOG("world3d: tree on the road %s piece %d%c x %.0f (lanes %d..%d) - %s", ra->tex[t].name, k, h ? 'B' : 'A', x, s->laneEdgeL, s->laneEdgeR, pit ? "to the kerb" : "left out"); }
    return !pit; }
static void C3_SolidSprite(C3Course *c, double pp, double gx, int t, float unit, const RxAssets *ra)   /* a course sprite you could ride into, solid (user 2026-12-16 "the palm trees and rocks
                                                                            arent treated as obstacles?"): a tree's picture (TREE*, palms among them) its trunk, a rock's (ROCK*) most of its width; bushes
                                                                            not; RR_OLDSPRITESOLID=1 as before */
{   static int old = -1; const char *n; double hw;
    if (old < 0) old = getenv("RR_OLDSPRITESOLID") != NULL;
    if (old || t < 0 || t >= ra->ntex) return;
    n = ra->tex[t].name; hw = ra->tex[t].w * unit * 0.5;
    if (!strncmp(n, "TREE", 4) || !strncmp(n, "TREO", 4)) C3_Obst(c, pp, gx, hw * 0.14 < 25 ? 25 : hw * 0.14 > 70 ? 70 : hw * 0.14);
    else if (!strncmp(n, "ROCK", 4)) C3_Obst(c, pp, gx, hw * 0.8 < 20 ? 20 : hw * 0.8 > 200 ? 200 : hw * 0.8);
    else {   /* (a building's picture - a barn, a tower, a house: anything standing on a foot over 160 wide and 120 tall, not a tree, a bush, grass or a road sign - solid over its
                foot (C3_Obst takes the foot from g_c3Pic); user 2026-12-16 "The blue building hitbox looks abit off" - Napa 2914's tower had none; RR_OLDBLDGSOLID=1 as before) */
        static int oldb = -1, olda = -1; if (oldb < 0) oldb = getenv("RR_OLDBLDGSOLID") != NULL; if (olda < 0) olda = getenv("RR_OLDSOLIDSET") != NULL;
        if (!olda) {   /* (every standing picture solid over its foot - a picnic table, a bench, a sign's post, a hydrant, a mailbox, a bin, a lamp post, a barricade, a cow: the original's own
                          boxes for them are gone (race\collision.c rr_RiderFindHitBox, RR_OLDSPRITEHIT), so they are hit where they stand - user 2026-12-17 "can you make the true 3d
                          objects like picnic table solid please and give them all a hitbox".  Soft ones stay passable: bushes, grass, vines, heaps of dirt or gravel; flat ones (puddles,
                          patches) never come here; nothing on carriageway A's road (C3_Obst); RR_OLDSOLIDSET=1 as before) */
            if (g_c3Pic.on && g_c3Pic.p == pp && g_c3Pic.x == gx && !C3_IsTree(ra, t) && _strnicmp(n, "BUSH", 4) && _strnicmp(n, "BSH", 3) && _strnicmp(n, "GRAS", 4)
                && _strnicmp(n, "VINE", 4) && _strnicmp(n, "PILE", 4) && _strnicmp(n, "TUFT", 4)) C3_Obst(c, pp, gx, g_c3Pic.hw);
            return; }
        if (!oldb && g_c3Pic.on && g_c3Pic.p == pp && g_c3Pic.x == gx && g_c3Pic.hw >= 80 && g_c3Pic.ht >= 120 && !C3_IsTree(ra, t) && _strnicmp(n, "BUSH", 4) && _strnicmp(n, "BSH", 3)
            && _strnicmp(n, "TRE", 3) && _strnicmp(n, "GRAS", 4) && _strnicmp(n, "HWY", 3) && _strnicmp(n, "SIGN", 4) && _strnicmp(n, "WTR", 3)) C3_Obst(c, pp, gx, g_c3Pic.hw); } }
static int C3_PoleOffBeach(C3Course *c, RxAssets *ra, int k, int h, const RoadSection *s, double o, int t, double *gx)   /* a power pole on a beach side (sand or surf): to the
                                                                            other side of the road, as far out (user 2026-12-16 "if there are any power lines over beaches can you move them to the
                                                                            opposite side of the road"): 1 moved (mirror its picture), else 0 - not where both sides are beach; RR_OLDBEACHPOLES=1 as before */
{   static int old = -1; double mid; int sd; (void)c;
    if (old < 0) old = getenv("RR_OLDBEACHPOLES") != NULL;
    if (old || !C3_IsPole(ra, t)) return 0;
    mid = o + (s->edgeL + s->edgeR) * 0.5; sd = *gx > mid;
    if (!(C3_ExtSideHas(ra, k, h, sd, C3_GBEACH) || C3_ExtSideHas(ra, k, h, sd, C3_GSURF)) || C3_ExtSideHas(ra, k, h, !sd, C3_GBEACH) || C3_ExtSideHas(ra, k, h, !sd, C3_GSURF)) return 0;
    *gx = 2 * mid - *gx; return 1; }
static void C3_PoleTop(const RxAssets *ra, int t, int ax, int ay, int mirror, float unit, double *top, double off[4])
{   static const double f[4] = { -0.29, -0.18, 0.14, 0.25 }; const RxTex *tx = &ra->tex[t]; int i; double pole = tx->w * 0.605 - ax;   /* (the pole's line: 60.5 % across the picture) */
    *top = unit * (ay - 0.045 * tx->h);
    for (i = 0; i < 4; i++) off[i] = (mirror ? -1 : 1) * unit * (pole + f[i] * tx->w); }
static void C3_Wire(C3Course *c, double p0, double u0, double h0, double p1, double u1, double h1, double sag)   /* one wire, sagging `sag` at mid span */
{   static int old = -1; unsigned col; int q; if (old < 0) old = getenv("RR_OLDWIRECOL") != NULL;
    col = old ? 0xff1c1c20u : 0xff7c7e80u;   /* (mid grey, not black - user 2026-12-17 "can you lighten the colour of the wires - i feel like it shouldnt be black"; RR_OLDWIRECOL=1 as before) */
    for (q = 0; q < C3_WIRESEG; q++) { double t0 = (double)q / C3_WIRESEG, t1 = (double)(q + 1) / C3_WIRESEG;
        C3_SBBeam(c, p0 + (p1 - p0) * t0, u0 + (u1 - u0) * t0, h0 + (h1 - h0) * t0 - sag * 4 * t0 * (1 - t0), p0 + (p1 - p0) * t1, u0 + (u1 - u0) * t1, h0 + (h1 - h0) * t1 - sag * 4 * t1 * (1 - t1), 1.1, col); } }
static void C3_WireSpanP(C3Course *c, int h, double pa, double gx2, double gh2, double top2, const double off2[4], double pb, double gx, double gh, double top, const double off[4]);
static void C3_WireSpan(C3Course *c, int h, int j, double gx2, double gh2, double top2, const double off2[4], int k, double gx, double gh, double top, const double off[4])
{ C3_WireSpanP(c, h, j + 0.5, gx2, gh2, top2, off2, k + 0.5, gx, gh, top, off); }
#define C3_WIRELONG 12   /* a span longer than this many pieces gets poles of its own along it, C3_WIREEVERY apart at most (C3_PoleWires) */
#define C3_WIREEVERY 10.0
static void C3_WireSpanP(C3Course *c, int h, double pa, double gx2, double gh2, double top2, const double off2[4], double pb, double gx, double gh, double top, const double off[4])
{   /* the four wires of one span - none where they would hang low (user 2026-12-16 "if they sag more than 30% dont render it seems some almost touch the ground"): the sag more
       than 30 % of the poles' height, or the middle of the span under 70 % of it above the ground there (a rise between the poles).  The sag itself is a share of the poles'
       height now, 12 % plus a little more for a long span (22 % at 25 pieces) - it was C3_WIRESAG growing with the span, 40 .. 75 % of the poles' height, which the 30 % rule
       would have cut nearly every span for; RR_OLDWIRESAG=1 every span with the old sag as before */
    static int old = -1; int w; double hp = (top + top2) * 0.5, sag;
    if (old < 0) old = getenv("RR_OLDWIRESAG") != NULL;
    sag = old || hp <= 0 ? C3_WIRESAG * (1 + (pb - pa) / 8.0) : hp * 0.12 * (1 + (pb - pa) / 30.0);
    if (!old && hp > 0) { double mid = (gh + top + gh2 + top2) * 0.5 - sag, gm = C3_GroundAt(c, (int)((pa + pb) * 0.5), h, (gx + gx2) * 0.5);
        if (getenv("RR_WIRELOG")) LOG("world3d: wire span %.1f..%.1f%c pole %.0f sag %.0f (%.0f%%) clear %.0f%s", pa, pb, h ? 'B' : 'A', hp, sag, 100 * sag / hp, mid - gm, sag > 0.3 * hp || mid - gm < 0.7 * hp ? " cut" : "");   /* (test switch) */
        if (sag > 0.3 * hp || mid - gm < 0.7 * hp) return; }
    for (w = 0; w < 4; w++) C3_Wire(c, pa, gx2 + off2[w], gh2 + top2, pb, gx + off[w], gh + top, sag); }
static void C3_LongSpan(C3Course *c, int h, int j, double gx2, double gh2, double top2, const double off2[4], int k, double gx, double gh, double top, const double off[4],
                        int t, int ax, int ay, int mirror, float unit, RxAssets *ra)   /* a span from pole j to pole k: longer than C3_WIRELONG pieces, poles of its own along it - the same
                                                                     picture as pole k, evenly between, standing on the ground at the line between the two - and the wires pole to pole (user 2026-12-17
                                                                     "for really long powerlines can you insert additional power poles please to break it up"; RR_OLDLONGSPAN=1 one span as before) */
{   static int old = -1; int n, q; double pa = j + 0.5, ga = gx2, ha = gh2, ta = top2; const double *oa = off2;
    if (old < 0) old = getenv("RR_OLDLONGSPAN") != NULL;
    if (old || k - j <= C3_WIRELONG) { C3_WireSpan(c, h, j, gx2, gh2, top2, off2, k, gx, gh, top, off); return; }
    n = (int)ceil((k - j) / C3_WIREEVERY);
    for (q = 1; q < n; q++) { double f = (double)q / n, p = j + 0.5 + (k - j) * f, x = gx2 + (gx - gx2) * f, g = C3_GroundAt(c, (int)p, h, x);
        C3_BillboardEx(c, p, x, g, t, ax, ay, unit, mirror, ra, 0); C3_SolidSprite(c, p, x, t, unit, ra);   /* (solid as the others) */
        C3_WireSpanP(c, h, pa, ga, ha, ta, oa, p, x, g, top, off);
        pa = p; ga = x; ha = g; ta = top; oa = off; }
    C3_WireSpanP(c, h, pa, ga, ha, ta, oa, k + 0.5, gx, gh, top, off); }
static int g_c3PoleCross;   /* (C3_PoleWires: stop at a cross street) */
static void C3_PoleWires(C3Course *c, int k, int h, double gx, double gh, int t, int ax, int ay, int mirror, float unit, RxAssets *ra)
{   int j, i, mv2; double top, off[4];
    {   static int off0 = -1; if (off0 < 0) off0 = getenv("RR_NOWIRES") != NULL; if (off0) return; }
    C3_PoleTop(ra, t, ax, ay, mirror, unit, &top, off);
    {   static int oldx = -1; if (oldx < 0) oldx = getenv("RR_OLDPOLECROSS") != NULL;   /* (no span over a cross street - user 2026-12-22 "on the city the power poles should not cross
                                                                                         intersections": the wires hung across it and a long span's own poles stood in it - the search
                                                                                         back stops at one, a pole on one is strung to nothing; RR_OLDPOLECROSS=1 as before) */
        if (!oldx && C3_IsCross(c, k, h)) return; g_c3PoleCross = !oldx; }
    for (j = k - 1; j >= 0 && j >= k - C3_WIREBACK; j--) {
        const RoadPiece *pj = &c->piece[j]; const RoadSection *sj; int a1, a2, tq; if (h && pj->layout != 2) return; if (g_c3PoleCross && C3_IsCross(c, j, h)) { if (getenv("RR_WIRELOG")) LOG("world3d: wire from pole %d%c stopped at cross street %d", k, h ? 'B' : 'A', j); return; } sj = h ? &pj->halfB : &pj->halfA;
        for (i = 0; i < sj->spriteN && i < 2; i++) { double gx2, gh2, top2, off2[4];   /* (a section sprite) */
            tq = RX_NarrTex(ra, j, h, sj->sprite[i].code, 4, 1, &a1, &a2); if (!C3_IsPole(ra, tq)) continue;
            gx2 = C3_SpriteX(sj, sj->sprite[i].x); mv2 = C3_PoleOffBeach(c, ra, j, h, sj, 0, tq, &gx2);   /* (where it stands: off a beach as C3_Sprites puts it) */
            if ((gx2 > 0) != (gx > 0) || fabs(gx2 - gx) > C3_WIREGAP) continue;
            gh2 = C3_GroundAt(c, j, h, gx2); if (mv2) gx2 = C3_OffFace(c, j, h, gx2, &gh2); else if (gh2 < sj->sprite[i].h) gh2 = sj->sprite[i].h;
            C3_PoleTop(ra, tq, a1, a2, (sj->sprite[i].flags & 1) ^ mv2, 2.0f, &top2, off2);
            C3_LongSpan(c, h, j, gx2, gh2, top2, off2, k, gx, gh, top, off, t, ax, ay, mirror, unit, ra);
            return; }
        if (sj->rowN && (sj->rowCode & 0x3f) != 0x3f && C3_IsPole(ra, tq = RX_NarrTex(ra, j, h, sj->rowCode, 0, 0, &a1, &a2)))   /* (an object row: its nearest on this side) */
            for (i = 0; i < sj->rowN && i < 8; i++) { double gx2 = C3_SpriteX(sj, sj->rowX[i]), gh2, top2, off2[4], g0 = sj->rowH[i] > 0x3e6 ? 0 : sj->rowH[i];
                mv2 = C3_PoleOffBeach(c, ra, j, h, sj, 0, tq, &gx2);
                if ((gx2 > 0) != (gx > 0) || fabs(gx2 - gx) > C3_WIREGAP) continue;
                gh2 = C3_GroundAt(c, j, h, gx2); if (mv2) gx2 = C3_OffFace(c, j, h, gx2, &gh2); else if (gh2 < g0) gh2 = g0;
                C3_PoleTop(ra, tq, a1, a2, (sj->rowFlags & 1) ^ mv2, sj->rowScale * 0.25f, &top2, off2);
                C3_LongSpan(c, h, j, gx2, gh2, top2, off2, k, gx, gh, top, off, t, ax, ay, mirror, unit, ra);
                return; } } }
static void C3_Sprites(C3Course *c, int k, int h, const RoadSection *s, double o, RxAssets *ra)
{
    if (!h && C3_FallSite(c, k, ra) >= 0) return;   /* (a waterfall's basin and bridge: nothing of the original's standing in the water - user note 2026-12-06 piece 3481 "Trees should not be here") */
    int fi = c->piece[k].layout == 2 ? C3_FitInner(c, k, h) : -1; double fm = fi >= 0 ? C3_FitMid(c, k, h) : 0;   /* (a fitted fork's inner side: nothing past the line half way to the
                                                                                                    other road - B's scenery is a copy of A's, its left side's traffic lights / posts stood on A's road
                                                                                                    as the roads came together: user, 2026-11-23 "phantom elements ... traffic lights appearing from nowhere") */
    int i, ax, ay, t, fb[2]; unsigned col = 0;   /* (the row's tree colour, C3_LeafColour: once) */
    double fx[2];   /* (buildings on a terrain side: their front - nothing stands behind it, C3_SideBld) */
    for (i = 0; i < 2; i++) { fb[i] = C3_SideBld(ra, s, k, h, i); fx[i] = fb[i] ? (fb[i] == 4 ? (i ? s->outerR : s->outerL) : s->profile[((fb[i] - 1) * 2 + i) * 2]) + o + (i ? -100 : 100) : 0; }
    if (g_c3GroundTrack == 4 && k > 640 && k < 760) { int q; for (q = 0; q < s->spriteN && q < 2; q++) { int a1, a2, tq = RX_NarrTex(ra, k, h, s->sprite[q].code, 4, 1, &a1, &a2); if (tq >= 0 && !_strnicmp(ra->tex[tq].name, "CONTNBY", 7)) return; } }   /* (as the object row's, below) */
    int hw[2]; for (i = 0; i < 2; i++) hw[i] = (C3_SideCells(ra, s, k, h, i, C3_GHOLE) & 2);   /* (a side whose P0 is water below a bridge: nothing of the original's stands out there) */
    int bt[2]; for (i = 0; i < 2; i++) bt[i] = C3_ExtSideHas(ra, k, h, i, C3_GBEACH) || C3_ExtSideHas(ra, k, h, i, C3_GSURF);   /* (a beach side: none of the original's trees out on the sand - user note
                                                                                                                                   2026-12-06 "no trees on the beach texture please that goes for any beach") */
#define C3_BEACHTREE(gx, t) ((C3_IsTree(ra, t) || !strncmp(ra->tex[t].name, "TRE", 3) || (ra->tex[t].name[0] == 'T' && ra->tex[t].name[1] == 'R' && ra->tex[t].name[2] >= '0' && ra->tex[t].name[2] <= '9')) && (s->kind == SEC_WALL_SPLIT || (bt[0] && (gx) < s->edgeL + o) || (bt[1] && (gx) > s->edgeR + o)))   /* (and no tree in a tunnel - Pacific Highway's made longer, 2026-12-06) */
#define C3_INBLDG(gx) ((fb[0] && (gx) < fx[0]) || (fb[1] && (gx) > fx[1]) || (hw[0] && (gx) < s->edgeL + o) || (hw[1] && (gx) > s->edgeR + o) || (fi == 1 && (gx) > fm) || (fi == 0 && (gx) < fm))
    for (i = 0; i < s->spriteN && i < 2; i++)   /* the section's own sprites (rr_MixChannelRefresh, kind 1): texel = 8 / 4 units */
        if ((t = RX_NarrTex(ra, k, h, s->sprite[i].code, 4, 1, &ax, &ay)) >= 0 && !C3_INBLDG(C3_SpriteX(s, s->sprite[i].x) + o) && !C3_BEACHTREE(C3_SpriteX(s, s->sprite[i].x) + o, t) && !C3_StaleForkSign(c, ra, k, t) && !C3_TreeOnRoad(s, ra, t, k, h, C3_SpriteX(s, s->sprite[i].x)) && !C3_XwalkDrop(c, ra, k, t))
            { double gx = C3_SpriteX(s, s->sprite[i].x) + o, gh, px, hp; int mv = C3_PoleOffBeach(c, ra, k, h, s, o, t, &gx);   /* (a power pole off a beach) */
              gx = C3_OffRoad(s, o, gx, &ra->tex[t], ax, ay, 2.0f, (s->sprite[i].flags & 1) ^ mv);   /* (a big one off the road's edge) */
              if (!C3_PatchKind(ra, t)) gx = C3_OutOfRoad(c, k, h, s, o, gx, &ra->tex[t], ax, ay, 2.0f, (s->sprite[i].flags & 1) ^ mv);   /* (one on the road: off it) */
              gh = C3_GroundAt(c, k, h, gx); gx = C3_OffFace(c, k, h, gx, &gh); if (!mv && gh < s->sprite[i].h && !C3_HighTree(ra, t, gh, s->sprite[i].h)) gh = s->sprite[i].h;
              { const char *e = getenv("RR_SPRLOG"); if (e && t < ra->ntex && (*e == '*' || !_strnicmp(ra->tex[t].name, e, strlen(e)))) LOG("world3d: sprite %s piece %d%c x %d code %02x", ra->tex[t].name, k, h ? 'B' : 'A', s->sprite[i].x, s->sprite[i].code); }   /* (test switch RR_SPRLOG=<name prefix>) */
              double cx; int pit = C3_IsTree(ra, t) && C3_PitAtCurb(s, ra, C3_TreeX(s, ra, t, s->sprite[i].x), &px, &hp, &gh, &cx); if (pit) { gx = px + o; C3_TreePit(c, k + 0.5, gx, hp, gh); C3_Leaves(c, k + 0.5, gx, hp, gh, cx + o, C3_LeafColour(ra, t)); }
              if (!pit && !C3_IsTree(ra, t) && !C3_PatchKind(ra, t)) gx = C3_OffFacade(c, k, h, s, o, ra, t, ax, 2.0f, gx, &gh, s->sprite[i].h);   /* (off the building front) */
              if (C3_PatchKind(ra, t)) C3_Patch(c, k + 0.5, gx, gh, t, ax, 2.0f, C3_PatchKind(ra, t), ra);   /* (a road patch: flat) */
              else { C3_BillboardEx(c, k + 0.5, gx, gh, t, ax, ay, 2.0f, (s->sprite[i].flags & 1) ^ mv, ra, pit); C3_SolidSprite(c, k + 0.5, gx, t, 2.0f, ra); if (pit) C3_PitSolid(c, k + 0.5, gx, hp); if (C3_IsPole(ra, t) && o == 0) C3_PoleWires(c, k, h, gx, gh, t, ax, ay, (s->sprite[i].flags & 1) ^ mv, 2.0f, ra); } }   /* (in a pit: cut at
                                                                     its ground line; a power pole: wired to the one before - C3_PoleWires) */
    { const char *e = getenv("RR_SPRLOG"); int tr; if (e && s->rowN && (s->rowCode & 0x3f) != 0x3f && (tr = RX_NarrTex(ra, k, h, s->rowCode, 0, 0, &ax, &ay)) >= 0 && (*e == '*' || !_strnicmp(ra->tex[tr].name, e, strlen(e))))
        LOG("world3d: row %s piece %d%c n %d code %02x", ra->tex[tr].name, k, h ? 'B' : 'A', s->rowN, s->rowCode); }   /* (test switch RR_SPRLOG) */
    if (s->rowN && (s->rowCode & 0x3f) != 0x3f && (t = RX_NarrTex(ra, k, h, s->rowCode, 0, 0, &ax, &ay)) >= 0)   /* the object row (rr_OwnerEntriesInRange, kind 0) */
        if (!(g_c3GroundTrack == 4 && k > 640 && k < 760 && !_strnicmp(ra->tex[t].name, "CONTNBY", 7)) &&   /* (Napa Valley's first fork: the original's crash barrels standing on the road - user note 2026-12-10 piece 697 "Remove these barrels please") */
            !(C3_IsCross(c, k, h) && (strstr(ra->tex[t].name, "LMP") || strstr(ra->tex[t].name, "LAMP"))))   /* no lamp posts standing in a cross street (City piece 84: PRKGLMP2) */
        for (i = 0; i < s->rowN && i < 8; i++)
            { double gx = C3_SpriteX(s, s->rowX[i]) + o, gh, g0 = s->rowH[i] > 0x3e6 ? 0 : s->rowH[i], px, hp; int mv = C3_PoleOffBeach(c, ra, k, h, s, o, t, &gx);   /* (a power pole off a beach) */
              if (C3_StaleForkSign(c, ra, k, t) || C3_TreeOnRoad(s, ra, t, k, h, C3_SpriteX(s, s->rowX[i])) || C3_XwalkDrop(c, ra, k, t)) continue;
              gx = C3_OffRoad(s, o, gx, &ra->tex[t], ax, ay, s->rowScale * 0.25f, (s->rowFlags & 1) ^ mv);   /* (a big one off the road's edge) */
              if (!C3_PatchKind(ra, t)) gx = C3_OutOfRoad(c, k, h, s, o, gx, &ra->tex[t], ax, ay, s->rowScale * 0.25f, (s->rowFlags & 1) ^ mv);   /* (one on the road: off it) */
              gh = C3_GroundAt(c, k, h, gx); gx = C3_OffFace(c, k, h, gx, &gh); if (!mv && gh < g0 && !C3_HighTree(ra, t, gh, g0)) gh = g0;
              double pp = k + 0.5, cx; int pit = 0;
              if (C3_INBLDG(gx) || C3_BEACHTREE(gx, t)) continue;
              if (C3_IsTree(ra, t) && C3_PitAtCurb(s, ra, C3_TreeX(s, ra, t, s->rowX[i]), &px, &hp, &gh, &cx)) { pit = 1; gx = px + o; pp = k + 0.5 + (i % 3 - 1) * 0.3; C3_TreePit(c, pp, gx, hp, gh); C3_Leaves(c, pp, gx, hp, gh, cx + o, col ? col : (col = C3_LeafColour(ra, t))); }   /* (several in a row: spread along the kerb, not stacked) */
              if (C3_PatchKind(ra, t)) { C3_Patch(c, k + 0.5, gx, gh, t, ax, s->rowScale * 0.25f, C3_PatchKind(ra, t), ra); continue; }   /* (a road patch: flat) */
              if (!pit && !C3_IsTree(ra, t)) gx = C3_OffFacade(c, k, h, s, o, ra, t, ax, s->rowScale * 0.25f, gx, &gh, g0);   /* (off the building front) */
              C3_BillboardEx(c, pp, gx, gh, t, ax, ay, s->rowScale * 0.25f, (s->rowFlags & 1) ^ mv, ra, pit); C3_SolidSprite(c, pp, gx, t, s->rowScale * 0.25f, ra); if (pit) C3_PitSolid(c, pp, gx, hp);   /* (in a pit: cut at its ground line) */
              if (C3_IsPole(ra, t) && o == 0 && !pit && pp == k + 0.5) C3_PoleWires(c, k, h, gx, gh, t, ax, ay, (s->rowFlags & 1) ^ mv, s->rowScale * 0.25f, ra); }   /* (a power pole: wired) */
#undef C3_INBLDG
#undef C3_BEACHTREE
}

/* side structures of kindArg[0] == 5 pieces (rr_AiZoneActions -> GroundMarkQueue, per side when bit 1 / 2 of kindArg[3]): a vertical wall parallel to the
   road at (signed) kindArg[2] beyond the outer edge, from road level up to the group's height, textured from set category 6 entry kindArg[1] */
/* a guard rail modelled (user, 2026-11-27 "redo the guard rail texture it looks bad", with photos of a galvanised W-beam): along lateral x0 (at k) .. x1 (at k + 1) - the line the
   game's physics pushes the riders back at - steel posts every quarter piece just behind it, spacer blocks, and in front of them the beam: a W profile (two ridges, a
   groove) 36 high, its top at 84, each face its own shade of galvanised steel (the lit upper faces bright, the under faces dark).  Solid only as the game has it (physics) */
static void C3_GuardRail(C3Course *c, int k, double x0, double x1, int side)
{   if (c->piece[k].layout != 2 && C3_RailCrash()) C3_ObstLine(c, k, x0, x1, 28);   /* (not a crash any more: the game's own wall at its line pushes the rider back - user note
                                                                     2026-12-16 Napa Valley 697 "guard rails should not knock the player off the bike on contact it should form a wall first, can you
                                                                     use default behaviour for safety rails"; RR_OLDRAILCRASH=1 a crash as before) */
    static const double pd[7] = { 0, 6, 6, 1.5, 6, 6, 0 }, ph[7] = { 84, 79, 73, 66, 59, 53, 48 };   /* (the profile: depth towards the road, height) */
    static const unsigned col[6] = { 0xffd8d2ccu, 0xffc4beb8u, 0xff86807cu, 0xffccc6c0u, 0xffaaa49fu, 0xff726e6au };   /* (ABGR) */
    static const int fc[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } };
    double sg = side ? 1 : -1, fr = 9; int i, q, j, f;
    for (i = 0; i < 6; i++) { float a[3], b[3], cc[3], d[3];   /* the beam (both faces) */
        C3_Point(c, k, x0 - sg * (fr + pd[i]), ph[i], a); C3_Point(c, k, x0 - sg * (fr + pd[i + 1]), ph[i + 1], b);
        C3_Point(c, k + 1, x1 - sg * (fr + pd[i + 1]), ph[i + 1], cc); C3_Point(c, k + 1, x1 - sg * (fr + pd[i]), ph[i], d);
        C3_Quad(c, a, b, cc, d, col[i]);
        C3_Point(c, k, x0 - sg * (fr + pd[i] - 1.5), ph[i], a); C3_Point(c, k, x0 - sg * (fr + pd[i + 1] - 1.5), ph[i + 1], b);   /* its back face 1.5 behind (the same place: it flickered - user note 2026-11-27) */
        C3_Point(c, k + 1, x1 - sg * (fr + pd[i + 1] - 1.5), ph[i + 1], cc); C3_Point(c, k + 1, x1 - sg * (fr + pd[i] - 1.5), ph[i], d);
        C3_Quad(c, d, cc, b, a, col[i]); }   /* (its colours too: no dark face to show through far off) */
    for (q = 0; q < 4; q++) { double t = q / 4.0, x = x0 + (x1 - x0) * t, dp = 3.0 / c->L; float pq[8][3];
        for (j = 0; j < 8; j++) C3_Point(c, k + t + (j & 1 ? dp : -dp), x + sg * (j & 2 ? 7 : 1), j & 4 ? 80 : -40, pq[j]);   /* the post */
        for (f = 0; f < 5; f++) { C3_Quad(c, pq[fc[f][0]], pq[fc[f][1]], pq[fc[f][2]], pq[fc[f][3]], 0xffa29c96u); C3_Quad(c, pq[fc[f][3]], pq[fc[f][2]], pq[fc[f][1]], pq[fc[f][0]], 0xffa29c96u); }
        for (j = 0; j < 8; j++) C3_Point(c, k + t + (j & 1 ? dp : -dp) * 0.8, x + sg * (j & 2 ? 1 : -fr), j & 4 ? 77 : 55, pq[j]);   /* its spacer block */
        for (f = 0; f < 5; f++) { C3_Quad(c, pq[fc[f][0]], pq[fc[f][1]], pq[fc[f][2]], pq[fc[f][3]], 0xff7c7672u); C3_Quad(c, pq[fc[f][3]], pq[fc[f][2]], pq[fc[f][1]], pq[fc[f][0]], 0xff7c7672u); } }
}
/* the gore of a fitted fork (user note 2026-11-27: "The curb texture shouldnt apply at the fork. i would just put safety barriers here like the original game to split the
   road and put water barrels in front of the split - yellow barrels at the tip before the fork starts"): on carriageway A's split pieces near the fork / the join
   (C3_NearForkJoin), two guard rails back to back on the line between the roads (C3_FitMid), solid; at the fork's first split piece six yellow crash barrels in a
   wedge before the rails' nose, solid (C3_Obst: carriageway A's) */
static int C3_NearForkJoin(const C3Course *c, int k, int h);   /* (below) */
static void C3_Barrel(C3Course *c, double p, double x, double y)   /* a crash barrel: yellow, a black band near the top, 22 across, 64 high */
{   enum { NB = 10 }; float rg[4][NB][3], top[3]; int j, q; double hh[4] = { -6, 46, 52, 64 }, r = 22;
    for (q = 0; q < 4; q++) for (j = 0; j < NB; j++) { double a = j * 6.2832 / NB; C3_Point(c, p + r * sin(a) / c->L, x + r * cos(a), y + hh[q], rg[q][j]); }
    C3_Point(c, p, x, y + 66, top);
    for (q = 0; q < 3; q++) for (j = 0; j < NB; j++) { int n = (j + 1) % NB; double a = (j + 0.5) * 6.2832 / NB, l = 0.78 + 0.22 * cos(a - 2.4); unsigned col;
        col = q == 1 ? 0xff202020u : 0xff000000u | (unsigned)(28 * l) << 16 | (unsigned)(204 * l) << 8 | (unsigned)(250 * l);
        C3_Quad(c, rg[q][j], rg[q][n], rg[q + 1][n], rg[q + 1][j], col); C3_Quad(c, rg[q + 1][j], rg[q + 1][n], rg[q][n], rg[q][j], col); }
    for (j = 0; j < NB; j++) { int n = (j + 1) % NB; C3_Quad(c, rg[3][j], rg[3][n], top, top, 0xff1cb0dcu); C3_Quad(c, top, top, rg[3][n], rg[3][j], 0xff1cb0dcu); }
    C3_Obst(c, p, x, r); }
/* (user note 2026-11-27, piece 403: "this can be shorten and it should be a split with two safety guards ... they meet at the point of the fork where it started"): the
   rails follow each road's inner edge (C3_GoreEdges: A's and B's, across A's frame) a little into the gore, a V from its nose - the first piece where the two edges are
   C3_GORENOSE apart; before it (the roads still touching) no rail, the lane line on; the barrels in front of the nose.  At the join the same, closing */
static double C3_FitD(const C3Course *c, int k);   /* (below) */
#define C3_GORENOSE 90.0
#define C3_GOREIN 34.0
#define C3_CITYGORE 2500.0   /* (The City's gore rails: only while C3_Gap is under this - C3_ForkGore) */
static int C3_GoreSide(const C3Course *c, int k)   /* the side of A facing B at split piece k (0 left, 1 right), -1 none: a fitted fork's (C3_FitInner), or an original fork
                                                      drawn with B on its own path (the Course Editor's viewer: user note 2026-12-03, Pacific Coast 3056 "make this fork split more
                                                      smoother please and safety barriers") - the side B parts to, a few pieces on */
{   int fi = C3_FitInner(c, k, 0), j; double d;
    if (fi >= 0) return fi;
    if (c->soft || !c->frameB || k < 0 || k >= c->n || c->piece[k].layout != 2) return -1;
    for (j = k, d = C3_FitD(c, k); fabs(d) < 50 && j + 1 < c->n && c->piece[j + 1].layout == 2 && j < k + 200; j++) d = C3_FitD(c, j + 1);
    if (fabs(d) < 50) for (j = k, d = C3_FitD(c, k); fabs(d) < 50 && j > 0 && c->piece[j - 1].layout == 2 && j > k - 200; j--) d = C3_FitD(c, j - 1);
    return d >= 0; }
static int C3_GoreEdges(const C3Course *c, int k, int fi, double *ea, double *eb)   /* piece k's inner road edges of A and B across A's frame (A's side fi facing B); 0 = none */
{   const RoadPiece *p = &c->piece[k < c->n ? k : c->n - 1]; const RoadSection *a = &p->halfA, *b = p->layout == 2 ? &p->halfB : &p->halfA; double D, mA;
    if (fi < 0) return 0;
    D = C3_FitD(c, k); mA = (a->edgeL + a->edgeR) * 0.5;
    if (fi) { *ea = a->edgeR; *eb = mA + D - (b->edgeR - b->edgeL) * 0.5; } else { *ea = a->edgeL; *eb = mA + D + (b->edgeR - b->edgeL) * 0.5; }
    return fi ? 1 : -1; }
static int C3_ForkTouch(const C3Course *c, int k)   /* split piece k's roads touching at both its ends - inner edges under C3_GORENOSE apart, where C3_ForkGore draws no rail */
{   int fi; double a0, b0, a1, b1, s;
    if (k < 0 || k + 1 >= c->n || c->piece[k].layout != 2 || (fi = C3_GoreSide(c, k)) < 0) return 0;
    if (!C3_GoreEdges(c, k, fi, &a0, &b0) || !C3_GoreEdges(c, k + 1, fi, &a1, &b1)) return 0;
    s = fi ? 1 : -1; return (b0 - a0) * s < C3_GORENOSE && (b1 - a1) * s < C3_GORENOSE; }
static void C3_ForkGore(C3Course *c, int k)
{   int fi, q, s0, s1; double a0, b0, a1, b1, x[2][2], g0, g1, s;
    if (getenv("RR_NOGORE")) return;   /* (test switch RR_NOGORE=1: no gore - rails, barrels, ground) */
    if (k < 1 || k + 1 >= c->n || c->piece[k].layout != 2 || !C3_NearForkJoin(c, k, 0) || (fi = C3_GoreSide(c, k)) < 0) return;
    if (!(s0 = C3_GoreEdges(c, k, fi, &a0, &b0)) || !(s1 = C3_GoreEdges(c, k + 1, fi, &a1, &b1))) return;
    s = fi ? 1 : -1; g0 = (b0 - a0) * s; g1 = (b1 - a1) * s;
    if (g0 < C3_GORENOSE && g1 < C3_GORENOSE) return;   /* (the roads still touching: the lane line, no rail) */
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDCITYGORE") != NULL;   /* The City: the rails only by the nose, while the roads are under C3_CITYGORE apart - on to C3_SEPK they ran
                                                                     on across the paving into A's inner-side building, drawn in A's frame with B 5000 off (user note 2026-12-17 City 3008 B "why is
                                                                     safety rail going into buildings?"); RR_OLDCITYGORE=1 as before */
        if (!old && g_c3GroundTrack == 1 && C3_Gap(c, k + 1, 0) >= C3_CITYGORE) return; }
    {   int e; for (e = 0; e < 2; e++) { double A = e ? a1 : a0, B = e ? b1 : b0, g = e ? g1 : g0, ra = A + s * C3_GOREIN, rb = B - s * C3_GOREIN, mid = (A + B) * 0.5;
            if (g < C3_GORENOSE) ra = rb = mid;   /* (the nose: both rails meet) */
            else if ((rb - ra) * s < 8) ra = rb = mid;
            x[e][0] = ra; x[e][1] = rb; } }
    {   static int dbg = -2, oldDbl = -1; const RoadSection *sa = &c->piece[k].halfA; int own;
        if (dbg == -2) dbg = getenv("RR_GORERAILDBG") ? atoi(getenv("RR_GORERAILDBG")) : 0;   /* (test switch: 1 no rail A, 2 no rail B) */
        if (oldDbl < 0) oldDbl = getenv("RR_OLDGOREDOUBLE") != NULL;
        own = !oldDbl && sa->kindArg[0] == 5 && (sa->kindArg[3] & (1 << fi));   /* (A's own side rail there already: the gore's beam on A's side doubled it, a smaller one in front - user note 2026-12-18
                                                                     Napa 981 "two safety barriers overlapping can you get rid of the smaller one"; RR_OLDGOREDOUBLE=1 both as before) */
        if (dbg != 1 && !own) C3_GuardRail(c, k, x[0][0], x[1][0], fi); if (dbg != 2) C3_GuardRail(c, k, x[0][1], x[1][1], !fi); }   /* (each beam facing its own road) */
    if (C3_RailCrash()) for (q = 0; q < 4; q++) { double t = q / 4.0; C3_Obst(c, k + t, x[0][0] + (x[1][0] - x[0][0]) * t, 12); C3_Obst(c, k + t, x[0][1] + (x[1][1] - x[0][1]) * t, 12); }   /* (the gore's
                                                                     rails: not solid - they are A's lateral, and a rider bound for B is still on the game's A there: posts in its lanes, knocked
                                                                     off by nothing it could see - user note 2026-12-16 Napa Valley 697 "Theres an invisible obstacle here on fork 1 Path b") */
    if (g0 < C3_GORENOSE && k + C3_SEPK < c->n && c->piece[k + C3_SEPK].layout == 2) {   /* the fork's nose (not the join's - its roads closing): the barrels, 3 / 2 / 1 in front of it */
        static const double bp[6] = { 0.10, 0.10, 0.10, 0.22, 0.22, 0.34 }, bu[6] = { -48, 0, 48, -24, 24, 0 }; int b; double m = (a0 + b0) * 0.5;
        /* the game's own crash-barrel picture CONTNBY (three yellow chevron barrels in one sprite; user note 2026-12-10 track 4 piece 680 "replace these with the sprites please"):
           two of them in front of the nose in place of the six modelled barrels; the modelled ones only where the course has no picture */
        if (C3_PropSprite(c, k - 0.16, m - 30, 0, "CONTNBY", 0)) { C3_PropSprite(c, k - 0.32, m + 34, 0, "CONTNBY", 1); if (C3_RailCrash()) { C3_Obst(c, k - 0.16, m - 30, 34); C3_Obst(c, k - 0.32, m + 34, 34); } }   /* (the nose's barrels: not solid either - the same note) */
        else for (b = 0; b < 6; b++) C3_Barrel(c, k - bp[b], m + bu[b], 0); }
}
static int C3_LevelOf(const C3Course *c, int k);
static void C3_GoreGreen(C3Course *c, int k)   /* the grass between the Pacific Highway's forks, all along (not only by the ends, as C3_ForkGore) */
{   int fi, q; double a0, b0, a1, b1, x[2][2], g0, g1, s;
    if (k < 1 || k + 1 >= c->n || c->piece[k].layout != 2 || (fi = C3_GoreSide(c, k)) < 0) return;
    if (!C3_GoreEdges(c, k, fi, &a0, &b0) || !C3_GoreEdges(c, k + 1, fi, &a1, &b1)) return;
    s = fi ? 1 : -1; g0 = (b0 - a0) * s; g1 = (b1 - a1) * s;
    for (q = 0; q < 2; q++) { x[q][0] = (q ? a1 : a0) + s * C3_GOREIN; x[q][1] = (q ? b1 : b0) - s * C3_GOREIN; }
    if (g_c3GroundTrack == 5 && c->skRa && g0 > 700 && g1 > 700) {   /* the grass between the Pacific Highway's forks: a bush or two now and then, the level's own (C3_CliffTopGreen's
                                                                       sets), close inside either rail where the ground is the road's - user note 2026-12-08 piece 1408 "themed tuffs and props
                                                                       ... maybe abit more than what we have but not too much" */
        static const char *const bush[4][4] = { { "BUSHC", "BUSHE", "BSHCMB", "BUSHF" }, { "BUSHG", "BUSHJ", "BSHCMC", "BUSHE" }, { "BUSHF", "BSHCMC", "BUSHC", "BUSHJ" }, { "BSHCMD", "BUSHE", "BUSHG", "BSHCMB" } };
        RxAssets *ra = c->skRa; unsigned r = (unsigned)k * 2654435761u ^ 0x3c6ef372u; int lv = C3_LevelOf(c, k), set = lv >= 5 ? 3 : lv == 4 ? 2 : lv == 3 ? 1 : 0, j;
        for (j = 0; j < 2; j++) { int tt, ax, ay, e; float un; double t, xa, xb, bx;
            r ^= r >> 15; r *= 2246822519u; r ^= r >> 13; r += 0x9e3779b9u;
            if ((r >> 4) % 100 >= 45) continue;
            t = 0.1 + 0.8 * ((r >> 8) % 1000) / 1000.0; e = (r >> 20) & 1;   /* (inside rail A's or rail B's) */
            xa = x[0][e] + (x[1][e] - x[0][e]) * t; xb = (e ? -s : s) * (160 + 220 * ((r >> 22) % 100) / 100.0); bx = xa + xb;
            if (!C3_SpriteNamed(c, ra, bush[set][(r >> 28) & 3], &tt, &ax, &ay, &un)) continue;
            un = (float)((150 + 110 * ((r >> 12) % 100) / 100.0) / (ra->tex[tt].h > 0 ? ra->tex[tt].h : 64));
            if (e && c->frameB) {   /* (inside B's rail: on B's own ground, in B's frames - game note 2026-12-08 at 1491 "floating trees?": the roads 15000 apart there, B ~400 under
                                       A, the bushes at A's height hung over B's side) */
                const RoadSection *b = &c->piece[k].halfB; const C3Frame *f0 = c->fr; double ub = (fi ? b->edgeL : b->edgeR) - s * (C3_GOREIN + fabs(xb));
                c->fr = c->frameB; C3_Billboard(c, k + t, ub, -12, tt, ax, ay, un, (r >> 31) & 1, ra); c->fr = f0; }
            else { C3_Billboard(c, k + t, bx, -12, tt, ax, ay, un, (r >> 31) & 1, ra); C3_Obst(c, k + t, bx, 35); } } }
}
/* the side of half h's split piece k facing the other half (a fitted fork: C3_FitInner; else A's right, B's left), -1 not split */
static int C3_InnerSide(const C3Course *c, int k, int h)
{   int fi; if (k < 0 || k >= c->n || c->piece[k].layout != 2) return -1; fi = C3_FitInner(c, k, h); return fi >= 0 ? fi : (h ? 0 : 1); }
/* a beach's safety rail (user, 2026-11-29: "use a sand safety rail variety"): a weathered timber beam, sun-bleached, on square timber posts sunk in the sand - the guard rail's line and height */
static void C3_SandRail(C3Course *c, int k, double x0, double x1, int side)
{   if (C3_RailCrash()) C3_ObstLine(c, k, x0, x1, 28);   /* (the game's wall only, as the guard rail: C3_RailCrash) */
    static const int fc[5][4] = { { 0, 1, 5, 4 }, { 1, 3, 7, 5 }, { 3, 2, 6, 7 }, { 2, 0, 4, 6 }, { 4, 5, 7, 6 } };
    double sg = side ? 1 : -1; int q, j, f, b;
    for (b = 0; b < 2; b++) { double y0 = b ? 40 : 64, y1 = b ? 50 : 80; float pq[8][3]; unsigned col = b ? 0xff7a9cb4u : 0xff8cb0c8u;   /* (two beams; ABGR: weathered pale wood) */
        for (j = 0; j < 8; j++) C3_Point(c, (j & 1) ? k + 1 : k, ((j & 1) ? x1 : x0) - sg * (j & 2 ? 4 : 13), j & 4 ? y1 : y0, pq[j]);
        for (f = 0; f < 5; f++) { C3_Quad(c, pq[fc[f][0]], pq[fc[f][1]], pq[fc[f][2]], pq[fc[f][3]], col); C3_Quad(c, pq[fc[f][3]], pq[fc[f][2]], pq[fc[f][1]], pq[fc[f][0]], col); } }
    for (q = 0; q < 2; q++) { double t = q / 2.0, x = x0 + (x1 - x0) * t, dp = 5.0 / c->L; float pq[8][3];
        for (j = 0; j < 8; j++) C3_Point(c, k + t + (j & 1 ? dp : -dp), x + sg * (j & 2 ? 6 : -4), j & 4 ? 86 : -30, pq[j]);   /* the post */
        for (f = 0; f < 5; f++) { C3_Quad(c, pq[fc[f][0]], pq[fc[f][1]], pq[fc[f][2]], pq[fc[f][3]], 0xff5a7c96u); C3_Quad(c, pq[fc[f][3]], pq[fc[f][2]], pq[fc[f][1]], pq[fc[f][0]], 0xff5a7c96u); } }
}
static int C3_FallSite(C3Course *c, int k, RxAssets *ra);   /* (below) */
static int C3_RailByHouses(const C3Course *c, const RxAssets *ra, int k, int h, int side)   /* the Sierra: forest buildings on that side within 4 pieces - no guard rail in front of them (user
                                                      note 2026-12-15 at 1260 "remove safety guards in front of houses"; RR_OLDHOUSERAIL=1 as before) */
{   static int old = -1; int j;
    if (old < 0) old = getenv("RR_OLDHOUSERAIL") != NULL;
    if (old || g_c3GroundTrack != 2) return 0;
    for (j = k - 4; j <= k + 4; j++) if (C3_CabAt(c, ra, j, h, side) >= 0) return 1;
    return 0; }
static void C3_SideStructs(C3Course *c, int k, int h, const RoadSection *s0, double o0, const RoadSection *s1, double o1, RxAssets *ra)
{
    int side, height, t, model = 0;
    if (s0->kindArg[0] != 5 || !(s0->kindArg[3] & 3)) return;
    if (!h && (C3_FallSite(c, k - 1, ra) >= 0 || C3_FallSite(c, k, ra) >= 0 || C3_FallSite(c, k + 1, ra) >= 0) && !g_c3OldFall) return;   /* (none at a waterfall's bridge - it has its parapets; a rail
                                                                     stood out over the falling water: user note 2026-12-13 at 3429 "Get rid of this railing here please") */
    if ((t = RX_SideStructTex(ra, s0, k, h, &height)) < 0 || height <= 0) model = 1;   /* (no side structure in this track's sets - The City has none - or the set's is the
                                                                                         original guard rail picture RRRAIL1 (Sierra): the modelled guard rail, C3_GuardRail) */
    else if (!_strnicmp(ra->tex[t].name, "RRRAIL", 6)) model = 1;
    if (model && g_c3GroundTrack == 1) return;   /* (no guard rail in The City - user note 2026-12-14 at 596) */
    if (C3_Marsh(k) && !getenv("RR_OLDMARSHRAIL")) model = 1;   /* (the Peninsula's marsh: the safety rail only, not the track's fence too - user 2026-12-15 "dont have both fence and safety rail both") */
    if (g_c3GroundTrack == 5 && c->piece[k].layout == 2) model = 1;   /* (Pacific Highway's forks: a guard rail, not the track's split-rail fence - user, 2026-12-07 "the fence should be a
                                                                     safety rail not a fence") */
    for (side = 0; side < 2; side++) {
        double off = (signed char)s0->kindArg[2], x0, x1;
        if (!(s0->kindArg[3] & (1 << side))) continue;
        if (side == 0) off = -off;
        x0 = (side ? s0->outerR : s0->outerL) + off + o0; x1 = (side ? s1->outerR : s1->outerL) + off + o1;
        if (ra && (C3_ExtSideHas(ra, k, h, side, C3_GBEACH) || C3_ExtSideHas(ra, k, h, side, C3_GSURF))) { C3_SandRail(c, k, x0, x1, side); continue; }   /* (by the beach: the sand rail -
                                                                             user, 2026-11-29 "the safety rails have asphalt underneath they need sand please. use a sand safety rail variety please") */
        if (model && C3_RailByHouses(c, ra, k, h, side)) continue;
        if (model) { C3_GuardRail(c, k, x0, x1, side); continue; }
        C3_Span(c, k, x0, 0, x0, height, x1, 0, x1, height, 0xffffffffu, t, 1);
    }
}

/* the sea beyond a drop (walls with a negative height: Pacific Highway's coast).  The game fills the screen between the coast and the horizon with its
   sea texture (RoadEdgeWalk, g_seaObject = TEXG 32); here the sea surface runs C3_SEA units out from the foot of the drop's slope (C3_Side), the
   texture tiled every 1024 units */
#define C3_SEA 40000.0
static void C3_Sea(C3Course *c, int k, const RoadSection *s0, double o0, const RoadSection *s1, double o1, RxAssets *ra)
{
    int side;
    for (side = 0; side < 2; side++) {
        const int *w1 = s1->wall + side * 3;
        int drop1 = s1->kind >= SEC_WALL1 && s1->kind <= SEC_WALL_SPLIT && w1[2] < 0;   /* the next piece a drop too (else: this piece's values) */
        double sg = side ? 1 : -1, u0[7], h0[7], u1[7], h1[7], d0, d1, e0, e1, f0, f1; int m[6];
        int sea = ra->global[32];
        float a[3], b[3], cc[3], d[3], uv[8]; float rep = (float)(C3_SEA / 1024.0);
        if (s0->wall[side * 3 + 2] >= 0) continue;
        C3_Side(s0, side ? 1 : -1, s0->kind, 0, u0, h0, m); C3_Side(drop1 ? s1 : s0, side ? 1 : -1, (drop1 ? s1 : s0)->kind, 0, u1, h1, m);
        d0 = h0[6]; d1 = h1[6]; e0 = u0[6] + o0; e1 = u1[6] + o1; f0 = e0 + sg * C3_SEA; f1 = e1 + sg * C3_SEA;
        if (fabs(d1 - d0) > 150 && !getenv("RR_OLDWATERLEVEL")) { if (d1 > d0) d1 = d0; else d0 = d1; }   /* (level: the next piece's wall up a hill tilted the sea up to it, a slab of water standing
                                                                     on the land - note 2026-12-15 Peninsula 3548 "you cnat have water on the cliff edge or wall") */
        C3_Point(c, k, side ? e0 : f0, d0, a); C3_Point(c, k, side ? f0 : e0, d0, b); C3_Point(c, k + 1, side ? f1 : e1, d1, cc); C3_Point(c, k + 1, side ? e1 : f1, d1, d);
        uv[0] = 0; uv[1] = 1; uv[2] = rep; uv[3] = 1; uv[4] = rep; uv[5] = 0; uv[6] = 0; uv[7] = 0;
        C3_QuadTint(c, a, b, cc, d, 0xfd8a5a2au, sea, uv, 0xfdffffffu);   /* (vertex alpha 253: water - the world renderer draws a water surface there, render3d.h) */
        { int j; for (j = c->nv - 6; j < c->nv; j++) c->v[j].tex += (float)C3_BG; }   /* (a background batch, as the skirts: the sea of a bend fans out C3_SEA over the land
                                                                                      beyond the next pieces' rising coast - their skirts, also background, now cover it where they are higher.
                                                                                      Pacific Highway 2398..2440, user 2026-12-03 "put cliff wall on the right here") */
    }
}
/* where a coast's drop to the sea (wall height < 0) meets a cliff side (or any raised side) from one piece to the next, the raised side's land - its
   cross-section out to the plateau, then its skirt - ended in mid air over the sea: from the road a slab floating over the water (Pacific Highway 2395,
   user 2026-12-03 "seems to be flying terrain here?").  That row's cross-section gets a rock face down to the sea's level (the drop's foot) */
static void C3_CoastCap(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const RoadSection *s0, const RoadSection *s1, const RxAssets *ra)
{
    int side;
    if (!ra || ra->nground <= C3_GCLIFF) return;
    for (side = 0; side < 2; side++) {
        int d0 = s0->kind >= SEC_WALL1 && s0->kind <= SEC_WALL_SPLIT && s0->wall[side * 3 + 2] < 0, d1 = s1->kind >= SEC_WALL1 && s1->kind <= SEC_WALL_SPLIT && s1->wall[side * 3 + 2] < 0;
        const C3Row *R, *D; int kr, i, e = side ? 14 : 0, f = side ? 11 : 3, st = side ? 1 : -1, t = ra->ground0 + C3_GCLIFF; double sea, run = 0; float a[3], b[3], cc[3], d[3], uv[8];
        if (d0 == d1) continue;
        R = d0 ? r1 : r0; D = d0 ? r0 : r1; kr = d0 ? k + 1 : k; sea = D->h[e] - 40;
        for (i = f; i != e; i += st) { double ua = R->u[i], ub = R->u[i + st], ha = R->h[i], hb = R->h[i + st], l = fabs(ub - ua);
            if (ha <= sea && hb <= sea) { run += l; continue; }
            C3_Point(c, kr, ua, ha, a); C3_Point(c, kr, ub, hb, b); C3_Point(c, kr, ub, sea, cc); C3_Point(c, kr, ua, sea, d);
            uv[0] = (float)(run / 1024); uv[1] = 0; uv[2] = (float)((run + l) / 1024); uv[3] = 0; uv[4] = uv[2]; uv[5] = (float)((hb - sea) / 1024); uv[6] = uv[0]; uv[7] = (float)((ha - sea) / 1024);
            C3_QuadT(c, a, b, cc, d, 0xffffffffu, t, uv); run += l; }
        if (c->skirts && R->h[e] > sea) { int j; double u = R->u[e], hh = R->h[e];   /* (the skirt's front too - a background face, as the skirt) */
            C3_Point(c, kr, u, hh, a); C3_Point(c, kr, u + st * C3_SKIRT, hh, b); C3_Point(c, kr, u + st * C3_SKIRT, sea, cc); C3_Point(c, kr, u, sea, d);
            uv[0] = (float)(run / 1024); uv[1] = 0; uv[2] = (float)((run + C3_SKIRT) / 1024); uv[3] = 0; uv[4] = uv[2]; uv[5] = (float)((hh - sea) / 1024); uv[6] = uv[0]; uv[7] = uv[5];
            C3_QuadT(c, a, b, cc, d, 0xffffffffu, t, uv);
            for (j = c->nv - 6; j < c->nv; j++) c->v[j].tex += (float)C3_BG; }
    }
}
/* painted water past P2 (C3_WaterRow): from its far end on out C3_SEA at that height - the sea of Pacific Highway (C3_Sea) */
/* how far out the marsh's water reaches from piece k's outer edge: all the way out (3 C3_SEA) in its middle, less towards its ends - grass past it (note 2026-12-15 Peninsula 3548
   "this is terrible transition change it to grass please and you cnat have water on the cliff edge or wall. do on both sides of the road": the last pieces' water ran out sideways
   across the land after the marsh, a dark slab standing over its hills).  RR_OLDMARSHREACH=1 all the way */
static double C3_MarshReach(const C3Course *c, const RxAssets *ra, int k, int side)   /* (the side's water ends where its cells stop being WATER - at 3561 its land rises into a hill) */
{   static int old = -1; int de, j; double w;
    if (old < 0) old = getenv("RR_OLDMARSHREACH") != NULL;
    if (old || !ra) return 3 * C3_SEA;
    for (de = 1; de < 160; de++) { int q = 0;
        for (j = -1; j <= 1; j += 2) { int p = k + j * de; if (p < C3_MARSH0 || p >= C3_MARSH1 || p < 0 || p >= c->n || !C3_ExtSideHas(ra, p, c->obH, side, C3_GWATER)) q = 1; }
        if (q) break; }
    w = 1500 + (de - 1) * c->L * 0.35; return w < 3 * C3_SEA ? w : 3 * C3_SEA; }
static void C3_WaterBand(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int side, double o0, double o1, unsigned rgba, int tex, unsigned tint)   /* a flat band at the water level, o0 .. o1 out
                                                                                                                                            past the side's last point */
{   float P[2][2][3], uv[8], a0[3], b0[3], a1[3], b1[3]; int rr; double sg = side ? 1 : -1, rep = (o1 - o0) / ((rgba >> 24) == 0xfd ? 5000.0 : 700.0);   /* (water as C3_Water's; ground a picture ~ a piece across) */
    if (o1 <= o0 + 1) return;
    for (rr = 0; rr < 2; rr++) { const C3Row *R = rr ? r1 : r0; double u = R->u[side ? 14 : 0];
        C3_Point(c, k + rr, u + sg * o0, R->wl[side], P[rr][0]); C3_Point(c, k + rr, u + sg * o1, R->wl[side], P[rr][1]); }
    uv[0] = 0; uv[1] = 1; uv[2] = (float)rep; uv[3] = 1; uv[4] = (float)rep; uv[5] = 0; uv[6] = 0; uv[7] = 0;
    if (side) { memcpy(a0, P[0][0], 12); memcpy(b0, P[0][1], 12); memcpy(b1, P[1][1], 12); memcpy(a1, P[1][0], 12); }
    else { memcpy(a0, P[0][1], 12); memcpy(b0, P[0][0], 12); memcpy(b1, P[1][0], 12); memcpy(a1, P[1][1], 12); }
    C3_QuadTint(c, a0, b0, b1, a1, rgba, tex, uv, tint); }
static void C3_Water(C3Course *c, int k, const C3Row *R0, const C3Row *R1, const RxAssets *ra, int skip)   /* skip: a side not to (-1 none) */
{
    int side;
    for (side = 0; side < 2; side++) if (side != skip && ((R0->wm[side] | R1->wm[side]) & 16)) {
        C3Row q0 = *R0, q1 = *R1; const C3Row *r0 = &q0, *r1 = &q1;   /* (a row without the water out there - land: its "level" is its far ground's height, up a hill - takes the other row's: else
                                                                         the last water piece's sheet tilted up the hill, a dark slab standing on it - note 2026-12-15 Peninsula 3548 "you cnat have water on the cliff
                                                                         edge or wall".  RR_OLDWATERLEVEL=1 as it was) */
        if (!getenv("RR_OLDWATERLEVEL")) { if (!(q0.wm[side] & 16)) q0.wl[side] = q1.wl[side]; if (!(q1.wm[side] & 16)) q1.wl[side] = q0.wl[side];
            if (fabs(q1.wl[side] - q0.wl[side]) > 150) { if (q1.wl[side] > q0.wl[side]) q1.wl[side] = q0.wl[side]; else q0.wl[side] = q1.wl[side]; } }   /* (and never a step of more than 150 in one piece: the lower) */
        float P[2][2][3], uv[8], a0[3], b0[3], a1[3], b1[3]; int rr;
        for (rr = 0; rr < 2; rr++) { const C3Row *R = rr ? r1 : r0; double u = R->u[side ? 14 : 0];
            C3_Point(c, k + rr, u, R->wl[side], P[rr][0]); C3_Point(c, k + rr, u + (side ? C3_SEA : -C3_SEA), R->wl[side], P[rr][1]); }
        uv[0] = 0; uv[1] = 1; uv[2] = 8; uv[3] = 1; uv[4] = 8; uv[5] = 0; uv[6] = 0; uv[7] = 0;
        if (side) { memcpy(a0, P[0][0], 12); memcpy(b0, P[0][1], 12); memcpy(b1, P[1][1], 12); memcpy(a1, P[1][0], 12); }   /* (as C3_Sea: the smaller u first) */
        else { memcpy(a0, P[0][1], 12); memcpy(b0, P[0][0], 12); memcpy(b1, P[1][0], 12); memcpy(a1, P[1][1], 12); }
        if (C3_Marsh(k)) {   /* (the marsh: dark, and its islands over the first stretch out) */
            double ua = r0->u[side ? 14 : 0], ub = r1->u[side ? 14 : 0], ww = C3_MarshReach(c, ra, k, side), fw = side ? (ww < 20000 ? ww : 20000) : -(ww < 20000 ? ww : 20000);
            if (!getenv("RR_OLDMARSHWALL") && !getenv("RR_OLDMARSHBAND")) C3_WaterBand(c, k, r0, r1, side, 0, C3_MARSHWALLD + 400, C3_MARSHW, ra ? ra->ground0 + C3_GWATER : -1, C3_MARSHT);   /* (the wall on: the water out to
                                                                     just behind it, no more - out to C3_SEA and the far band past it folded over on a bend's inside, a sheet over the sky: note 2026-12-15 at 3283) */
            else if (ww >= C3_SEA) C3_QuadTint(c, a0, b0, b1, a1, C3_MARSHW, ra ? ra->ground0 + C3_GWATER : -1, uv, C3_MARSHT);
            else { C3_WaterBand(c, k, r0, r1, side, 0, ww, C3_MARSHW, ra ? ra->ground0 + C3_GWATER : -1, C3_MARSHT); C3_WaterBand(c, k, r0, r1, side, ww, C3_SEA, 0xff5ab04au, ra && ra->nground > C3_GLAWN ? (ra->ncab && !getenv("RR_OLDMARSHGRASS") ? ra->cab0 + C3C_SWGRASS : ra->ground0 + C3_C3MARSHLAND(ra)) : -1, 0xff4a9a3cu); }
            if (!getenv("RR_OLDMARSHWALL") && ww > C3_MARSHWALLD - 200) { ww = C3_MARSHWALLD - 200; fw = side ? ww : -ww; }   /* (inside the wall) */
            C3_MarshIslands(c, k, side ? ua : ua + fw, side ? ua + fw : ua, r0->wl[side], side ? ub : ub + fw, side ? ub + fw : ub, r1->wl[side], ra);
            C3_MarshTrees(c, k, ua, ub, r0->wl[side], r1->wl[side], side ? 1 : -1, ww, ra);
            C3_MarshWall(c, k, r0, r1, side, r0->wl[side], r1->wl[side], ra);
            C3_MarshProps(c, k, r0, side, ra); }   /* (and the swamp trees out there) */
        else
        C3_QuadTint(c, a0, b0, b1, a1, 0xfd8a5a2au, ra ? ra->ground0 + C3_GWATER : -1, uv, 0xfdffffffu);
        if ((g_c3GroundTrack == 3 || g_c3GroundTrack == 2) && !getenv("RR_OLDSEAFAR")) {   /* (the Peninsula: the sea on out to the horizon, darker - past C3_SEA the skirt was flat teal ground, user note
                                                                                 2026-12-15 at 4518 "extend the water effect please but make it darker water please") */
            for (rr = 0; rr < 2; rr++) { const C3Row *R = rr ? r1 : r0; double u = R->u[side ? 14 : 0] + (side ? C3_SEA : -C3_SEA);
                C3_Point(c, k + rr, u, R->wl[side], P[rr][0]); C3_Point(c, k + rr, u + (side ? 2 * C3_SEA : -2 * C3_SEA), R->wl[side], P[rr][1]); }
            uv[2] = uv[4] = 16;
            if (side) { memcpy(a0, P[0][0], 12); memcpy(b0, P[0][1], 12); memcpy(b1, P[1][1], 12); memcpy(a1, P[1][0], 12); }
            else { memcpy(a0, P[0][1], 12); memcpy(b0, P[0][0], 12); memcpy(b1, P[1][0], 12); memcpy(a1, P[1][1], 12); }
            if (C3_Marsh(k) && !getenv("RR_OLDMARSHWALL") && !getenv("RR_OLDMARSHBAND")) ;   /* (behind the wall: nothing) */
            else if (C3_Marsh(k)) { double ww = C3_MarshReach(c, ra, k, side);   /* (the marsh on out: still and dark too - near its ends grass past its reach) */
                if (ww >= 3 * C3_SEA) C3_QuadTint(c, a0, b0, b1, a1, C3_MARSHW, ra ? ra->ground0 + C3_GWATER : -1, uv, C3_MARSHT);
                else { if (ww > C3_SEA) C3_WaterBand(c, k, r0, r1, side, C3_SEA, ww, C3_MARSHW, ra ? ra->ground0 + C3_GWATER : -1, C3_MARSHT);
                    C3_WaterBand(c, k, r0, r1, side, ww > C3_SEA ? ww : C3_SEA, 3 * C3_SEA, 0xff5ab04au, ra && ra->nground > C3_GLAWN ? (ra->ncab && !getenv("RR_OLDMARSHGRASS") ? ra->cab0 + C3C_SWGRASS : ra->ground0 + C3_C3MARSHLAND(ra)) : -1, 0xff4a9a3cu); } }
            else C3_QuadTint(c, a0, b0, b1, a1, 0xfd5a3a1cu, ra ? ra->ground0 + C3_GWATER : -1, uv, 0xfd9aa0a8u); } }
}

/* the water in a hole (user, 2026-11-19): over each side's hole cells, at the row's water level (C3_HoleRow: hl), from the hole's inner edge to its outer - the sea's
   water (vertex alpha 253); a row without the hole: the other row's */
static void C3_HoleWater(C3Course *c, int k, const C3Row *r0, const C3Row *r1, const RxAssets *ra)
{
    int side;
    for (side = 0; side < 2; side++) { unsigned m = (unsigned)(r0->hm[side] | r1->hm[side]); int c0 = 0, c1 = 4, rr; float P[2][2][3], uv[8], a0[3], b0[3], a1[3], b1[3];
        if (!m) continue;
        while (c0 < 4 && !(m & (1u << c0))) c0++;
        while (c1 > 0 && !(m & (1u << c1))) c1--;
        for (rr = 0; rr < 2; rr++) { const C3Row *R = rr ? r1 : r0, *O = rr ? r0 : r1; double lv = R->hm[side] ? R->hl[side] : O->hl[side], ui = R->u[side ? 8 + c0 + 1 : 6 - (c0 + 1)], uo = R->u[side ? 8 + c1 + 2 : 6 - (c1 + 2)];
            if (c1 == 4) uo += side ? C3_SEA : -C3_SEA;   /* (the hole on to the horizon: the water too) */
            C3_Point(c, k + rr, ui, lv, P[rr][0]); C3_Point(c, k + rr, uo, lv, P[rr][1]); }
        uv[0] = 0; uv[1] = 1; uv[2] = 8; uv[3] = 1; uv[4] = 8; uv[5] = 0; uv[6] = 0; uv[7] = 0;
        if (side) { memcpy(a0, P[0][0], 12); memcpy(b0, P[0][1], 12); memcpy(b1, P[1][1], 12); memcpy(a1, P[1][0], 12); }
        else { memcpy(a0, P[0][1], 12); memcpy(b0, P[0][0], 12); memcpy(b1, P[1][0], 12); memcpy(a1, P[1][1], 12); }
        C3_QuadTint(c, a0, b0, b1, a1, 0xfd8a5a2au, ra ? ra->ground0 + C3_GWATER : -1, uv, 0xfdffffffu); }
}
/* split roads: the two carriageways have their own paths and hills (C3_FramesB), which can cross over or under each other far from the fork (Sierra
   ~1450: A overhead; Pacific Highway ~1500: A's terrain as a ceiling).  The original only shows the other carriageway while it is near (its view is
   one carriageway wide plus the shear offset).  B's closed path weaves around A (Pacific Highway 1560..1680: centre lines 350..5600 apart, heights
   +-500), so no distance test separates them.  With c->hide = 1 + h, half h of piece k is left out except within C3_SEPK pieces of the split's
   start or end, where the carriageways run side by side */
#define C3_EDGELINE 24.0   /* width of the solid white edge line beside the fork's dark shoulders (C3_BuildRange) */
#define C3_BRIDGE 6000.0   /* centre lines closer than this: one median surface between the carriageways (C3_Median) */
#define C3_MIDREACH 40000.0   /* an original fork's roads this far apart or less (middles): their ground meets half way (C3_MidCut); both roads shown (C3_NearForkJoin).
                                 Was 24000: Pacific Highway's fork 2 parts to ~35000 (3059..3125), A was left out there and from B at 2972 / 2978 the land past the left
                                 crest was sky (user note 2026-12-12) */
#define C3_DARKGAP 2500.0  /* forks on: the dark shoulders under the inner rails only where the centre lines are closer than this (C3_BuildRange) */
#define C3_JOINFILL 600.0 /* forks on (C3_SoftFrames): outer edges closer than this - the median is road surface (C3_Median) */
static double C3_Gap(const C3Course *c, int k, int h)   /* distance of the two centre lines beside split piece k of half h (1e30 = unknown) */
{
    int ka = h && c->pairA ? c->pairA[k] : k, kb = !h && c->pairB ? c->pairB[k] : k; double dx, dz;
    if (!c->frameB || ka > c->n || kb > c->n || (c->bdead && c->bdead[kb])) return 1e30;
    dx = c->frame[ka].x - c->frameB[kb].x; dz = c->frame[ka].z - c->frameB[kb].z;
    return sqrt(dx * dx + dz * dz);
}
static int C3_NearForkJoin(const C3Course *c, int k, int h)   /* split piece near the fork or the join (B: of its own, earlier end, C3_BTail) or with the roads close: both carriageways shown */
{
    if (k < 0 || k >= c->n || c->piece[k].layout != 2 || (h && c->bdead && c->bdead[k])) return 0;
    if (c->soft) return c->other && c->other[k] && C3_Gap(c, k, h) < C3_BRIDGE;   /* (the original's way: wherever both are built and close) */
    if (!(k - C3_SEPK < 0 || c->piece[k - C3_SEPK].layout != 2 || k + C3_SEPK >= c->n || c->piece[k + C3_SEPK].layout != 2 || (h && c->bdead && c->bdead[k + C3_SEPK]))) return 0;
    return C3_Gap(c, k, h) < C3_BRIDGE;   /* (and still close: never where the made-up B path passes A far from the fork - user: once the fork is gone, cull the other road) */
}
/* the other road shown though not near the fork / join (C3_HideHalf): within C3_MIDREACH of the camera's, anywhere on the fork - where the two roads' ground meets half
   way (C3_MidCut).  It had been left out past C3_SEPK pieces from the fork: on Pacific Highway's fork 2 from 2965 on, and from B past its crest on the left the view
   showed only sky, A's tufts / riders standing in it (user note 2026-12-12 2978 "What happen to the terrain here on the left?").  Test switch RR_HIDEGAP=<units>
   (0 = as it was) */
static int C3_OtherClose(const C3Course *c, int k, int h)
{   static double g = -1; if (g < 0) g = getenv("RR_HIDEGAP") ? atof(getenv("RR_HIDEGAP")) : C3_MIDREACH;
    return g > 0 && !c->soft && k >= 0 && k < c->n && c->piece[k].layout == 2 && !(c->bdead && (c->bdead[k])) && C3_Gap(c, k, h) < g; }
static int C3_HideHalf(const C3Course *c, int k, int h)
{
    {   static int hd = -1; if (hd < 0) hd = getenv("RR_HIDEHALF") ? atoi(getenv("RR_HIDEHALF")) : 0; if (hd == 1 + h && c->piece[k].layout == 2) return 1; }   /* (test switch RR_HIDEHALF=1 / 2: a split's half A / B never built - which road a thing belongs to) */
    if (c->soft && c->piece[k].layout == 2 && k < c->camK - 1) return 1;   /* (like the original's view, nothing of a split behind the camera: after the join
                                                                                the other road's last pieces put their hillside across the view) */
    if (c->soft && c->piece[k].layout == 2 && c->hide == 1 + h) return !(c->other && c->other[k]) || (h && c->bdead && c->bdead[k]);   /* (C3_SoftFrames) */
    return (h && c->bdead && c->bdead[k]) || (c->hide == 1 + h && c->piece[k].layout == 2 && !C3_NearForkJoin(c, k, h) && !C3_OtherClose(c, k, h)
        && !(c->bfit && c->bfit[k]));   /* (B's phantom tail: never; a fitted B - a Course Editor fork, C3_FramesB - is a real road: both always, else the other road's cars stood on
                                           the grass where it was left out - user, 2026-11-23) */
}

/* where both carriageways are shown, each one's inner side (A's right, B's left: B always lies right of A, its lanes 250..750 of its own centre)
   would run across the other road (Sierra 900..905: A's verge and hillside over B's lanes and B's over A's - driving through them on A).  The inner
   side ends at the road's own outer edge (verge kept, terrain collapsed onto it); the ground between the two carriageways is one surface, C3_Median */
static double C3_FitD(const C3Course *c, int k)   /* B's road right of A's at piece k (a bfit fork): between the middles of their road surfaces - a road need not lie
                                                     round its centre line (City: 4 lanes, all right of it) */
{
    double th = c->frame[k].heading; const RoadPiece *p = &c->piece[k < c->n ? k : c->n - 1]; const RoadSection *b = p->layout == 2 ? &p->halfB : &p->halfA;   /* (the join's row: one road) */
    return (c->frameB[k].x - c->frame[k].x) * cos(th) - (c->frameB[k].z - c->frame[k].z) * sin(th) + (b->edgeL + b->edgeR) * 0.5 - (p->halfA.edgeL + p->halfA.edgeR) * 0.5;
}
#define C3_FITLAP 0.0    /* each half reaching past the line between them (it was 40, while both roads had all the lanes: sky showed between them just past the fork) -
                            0 since the lanes are divided (courseedit.c PlanForkLanes; the seam underlaid, C3_Lanes): 40 put each one's grass on the other's lanes */
static double C3_FitMid(const C3Course *c, int k, int h)   /* where half h ends: the line half way between the two roads (C3_FITLAP past it), across half h's own frame */
{
    const RoadPiece *p = &c->piece[k < c->n ? k : c->n - 1]; const RoadSection *b = p->layout == 2 ? &p->halfB : &p->halfA;
    double D = C3_FitD(c, k), lap = C3_FitInner(c, k, h) == 1 ? C3_FITLAP : -C3_FITLAP;   /* (the side: C3_FitInner - at the fork the two lie on one line) */
    return (h ? (b->edgeL + b->edgeR) * 0.5 - D * 0.5 : (p->halfA.edgeL + p->halfA.edgeR) * 0.5 + D * 0.5) + lap;
}
static int C3_FitInner(const C3Course *c, int k, int h)   /* the side of half h facing the other half on a bfit fork (0 left, 1 right), -1 none */
{
    int j; double d;
    if (k < 0 || k > c->n || !c->bfit || !c->bfit[k] || !c->frameB || (c->piece[k < c->n ? k : c->n - 1].layout != 2 && (k < 1 || c->piece[k - 1].layout != 2))) return -1;   /* (the join's
                                                                                     row too: the last split piece's end) */
    for (j = k, d = C3_FitD(c, k); fabs(d) < 50 && j < c->n && c->bfit[j + 1] && j < k + 200; j++) d = C3_FitD(c, j + 1);   /* (at the fork the two lie on one line:
                                                                                     the side B parts to, a few pieces on - not the rounding's sign there) */
    if (fabs(d) < 50) for (j = k, d = C3_FitD(c, k); fabs(d) < 50 && j > 0 && c->bfit[j - 1] && j > k - 200; j--) d = C3_FitD(c, j - 1);   /* (at the join: a few pieces back) */
    return (d >= 0) != (h != 0);
}
/* the point the two halves' inner sides share at piece k of a fitted fork (user, 2026-11-23: "its a y Shape ... a single P0 at the fork between both roads ...
   the triangles between the roads should get larger and larger as the roads deviate ... a shared p0 between two roads"): each half's inner side ends on the
   line half way between them (C3_FitMid), but across its own frame - A's and B's cross-sections there are not the same line (B turned off A), so their ends
   missed each other and sky showed along the middle.  Both now end at the mean of the two ends, at the mean of their ground heights there */
static void C3_ForkMid(const C3Course *c, int k, float *out)
{
    const RoadPiece *p = &c->piece[k < c->n ? k : c->n - 1]; C3Row ra_, rb_; double ma = C3_FitMid(c, k, 0), mb = C3_FitMid(c, k, 1); float a[3], b[3];
    C3_SectionAt(c->skRa, &p->halfA, k, 0, 0, &ra_); C3_SectionAt(c->skRa, p->layout == 2 ? &p->halfB : &p->halfA, k, 1, 0, &rb_);
    C3_PointF(c, c->frame, k, ma, C3_RowHeight(&ra_, ma), a); C3_PointF(c, c->frameB, k, mb, C3_RowHeight(&rb_, mb), b);
    out[0] = (a[0] + b[0]) * 0.5f; out[1] = (a[1] + b[1]) * 0.5f; out[2] = (a[2] + b[2]) * 0.5f;
}
/* the side of half h's split piece k whose ground stops for the other road (0 left, 1 right, -1 none): a fitted fork's (C3_FitInner), or an original fork's with both roads
   drawn - A's right, B's left (user, 2026-12-11 Pacific Highway 2958: "Road A's terrain is showing up over road B ... its meant to intersect in the middle and stop": the
   original forks had no cut at all past the near-fork clamp, and A's skirt ran on out across B) */
static int C3_MidCut(const C3Course *c, int k, int h)
{   double D; int fi = C3_FitInner(c, k, h);
    if (fi >= 0) return fi;
    if (c->soft || !c->frameB || k < 0 || k >= c->n || c->piece[k].layout != 2 || (c->bdead && c->bdead[k]) || C3_HideHalf(c, k, !h)) return -1;
    D = C3_FitD(c, k);
    return D > -50 && D < C3_MIDREACH ? (h ? 0 : 1) : -1; }
/* the height the two roads' ground meets at, at half h's cut end of row k (lateral m, own height hm above its frame): the mean of its own and the other road's cut
   end at the same spot - each had its own road's height there, a step up to 540 along the line (user, 2026-12-11 "have the heights been matched between the two?").
   The other's end is looked for beside it (its pieces are not A's one for one); fading out where the two cuts don't come within 300 .. 2000 of each other */
static double C3_CutHeight(const C3Course *c, int k, int h, double m, double hm);
/* the seam between the two roads' ground on a fork's middle (C3_InnerClamp, not a fitted fork), worked out in the world, not piece for piece: half h's row k ends
   half way between its own inner edge (row point e: A's 10, B's 4) and the other road's inner edge where it is nearest (searched round c->pairA / pairB), at the
   mean of the two roads' ground heights there - the other side, doing the same from its edge, ends at nearly the same point and the same height.  The line had
   been half way across the two pieces of the same number (C3_FitMid): where B runs behind A (Pacific Highway's fork 2, B's 3054 beside A's 3034) the two cut
   lines missed each other - sky between them, a step up or down along the middle (user note 2026-12-13 3014: "the middle here should be connected and same
   height connected in the middle all the way through the fork A and B").  0 = no other edge found (the old way then).  Test switch RR_OLDSEAM=1: the old way */
static int C3_SeamCut(const C3Course *c, int k, int h, const C3Row *r, int e, double *mOut, double *hmOut)
{   const C3Frame *F = h ? c->frameB : c->frame, *G = h ? c->frame : c->frameB; static int old = -1; float P[3], q0[3], q1[3]; int j, j0, bj = -1, oe = h ? 10 : 4;
    double best = 1e30, bt = 0, th = F[k].heading, Mx, Mz, m, yo[2], yown; C3Row o[2];
    if (old < 0) old = getenv("RR_OLDSEAM") != NULL;
    if (old || !G || k < 0 || k >= c->n) return 0;
    C3_PointF(c, F, k, r->u[e], r->h[e], P);
    j0 = h ? (c->pairA ? c->pairA[k] : k) : (c->pairB ? c->pairB[k] : k);
    for (j = j0 - 40; j < j0 + 40; j++) { C3Row a, b; double dx, dz, l, t, ex, ez;   /* (the other's inner edge, raw rows: where it is nearest) */
        if (j < 0 || j + 1 >= c->n || c->piece[j].layout != 2 || c->piece[j + 1].layout != 2 || (!h && c->bdead && (c->bdead[j] || c->bdead[j + 1]))) continue;
        C3_Section(h ? &c->piece[j].halfA : &c->piece[j].halfB, 0, &a); C3_Section(h ? &c->piece[j + 1].halfA : &c->piece[j + 1].halfB, 0, &b);
        C3_PointF(c, G, j, a.u[oe], 0, q0); C3_PointF(c, G, j + 1, b.u[oe], 0, q1);
        dx = q1[0] - q0[0]; dz = q1[2] - q0[2]; l = dx * dx + dz * dz; if (l < 1) continue;
        t = ((P[0] - q0[0]) * dx + (P[2] - q0[2]) * dz) / l; if (t < 0) t = 0; if (t > 1) t = 1;
        ex = P[0] - q0[0] - dx * t; ez = P[2] - q0[2] - dz * t; if (ex * ex + ez * ez < best) { best = ex * ex + ez * ez; bj = j; bt = t; } }
    if (bj < 0) return 0;
    for (j = 0; j < 2; j++) C3_SectionAt(c->skRa, h ? &c->piece[bj + j].halfA : &c->piece[bj + j].halfB, bj + j, !h, 0, &o[j]);
    C3_PointF(c, G, bj, o[0].u[oe], 0, q0); C3_PointF(c, G, bj + 1, o[1].u[oe], 0, q1);
    Mx = (P[0] + q0[0] + (q1[0] - q0[0]) * bt) * 0.5; Mz = (P[2] + q0[2] + (q1[2] - q0[2]) * bt) * 0.5;   /* (half way, in the world) */
    m = (Mx - F[k].x) * cos(th) - (Mz - F[k].z) * sin(th);   /* (across this row) */
    for (j = 0; j < 2; j++) { const C3Frame *g = &G[bj + j]; double mo = (Mx - g->x) * cos(g->heading) - (Mz - g->z) * sin(g->heading); yo[j] = g->y + C3_RowHeight(&o[j], mo); }
    yown = F[k].y + C3_RowHeight(r, m);
    *mOut = m; *hmOut = (yown + yo[0] + (yo[1] - yo[0]) * bt) * 0.5 - F[k].y;
    return 1; }
static double C3_CutHeight(const C3Course *c, int k, int h, double m, double hm)
{
    const C3Frame *F = h ? c->frameB : c->frame, *G = h ? c->frame : c->frameB; float p[3], q0[3], q1[3]; int j, bj = -1; double best = 1e30, bt = 0, y[2], w, d; int e;
    C3_PointF(c, F, k, m, hm, p);
    for (j = k - 60; j < k + 60; j++) { double dx, dz, l, t, ex, ez;
        if (j < 0 || j + 1 >= c->n || c->piece[j].layout != 2 || c->piece[j + 1].layout != 2) continue;
        C3_PointF(c, G, j, C3_FitMid(c, j, !h), 0, q0); C3_PointF(c, G, j + 1, C3_FitMid(c, j + 1, !h), 0, q1);
        dx = q1[0] - q0[0]; dz = q1[2] - q0[2]; l = dx * dx + dz * dz; if (l < 1) continue;
        t = ((p[0] - q0[0]) * dx + (p[2] - q0[2]) * dz) / l; if (t < 0) t = 0; if (t > 1) t = 1;
        ex = p[0] - q0[0] - dx * t; ez = p[2] - q0[2] - dz * t; if (ex * ex + ez * ez < best) { best = ex * ex + ez * ez; bj = j; bt = t; } }
    if (bj < 0) return hm;
    d = sqrt(best); w = d < 300 ? 1 : d > 2000 ? 0 : (2000 - d) / 1700; if (w <= 0) return hm;
    for (e = 0; e < 2; e++) { C3Row o; double mo = C3_FitMid(c, bj + e, !h); const RoadPiece *pc = &c->piece[bj + e];
        C3_SectionAt(c->skRa, h ? &pc->halfA : &pc->halfB, bj + e, !h, 0, &o); y[e] = G[bj + e].y + C3_RowHeight(&o, mo); }
    return hm + w * 0.5 * (y[0] + (y[1] - y[0]) * bt - p[1]);
}
static void C3_InnerClamp(const C3Course *c, int k, int h, C3Row *r)
{
    int i;
    {   static int a0 = -2, a1; if (a0 == -2) { const char *e = getenv("RR_CLAMPAT"); a0 = -1; if (e && sscanf(e, "%d %d", &a0, &a1) != 2) a0 = -1; }   /* (test switch RR_CLAMPAT="<from> <to>": each row there) */
        if (a0 >= 0 && k >= a0 && k <= a1 && c->frameB) LOG("clampat k %d h %d near %d gap %.0f bfit %d A %.0f %.0f hd %.3f B %.0f %.0f hd %.3f u %.0f %.0f %.0f %.0f %.0f", k, h, C3_NearForkJoin(c, k, h), C3_Gap(c, k, h), c->bfit ? c->bfit[k] : -1,
            c->frame[k].x, c->frame[k].z, c->frame[k].heading, c->frameB[k].x, c->frameB[k].z, c->frameB[k].heading, r->u[0], r->u[4], r->u[7], r->u[10], r->u[C3_NP - 1]); }
    if (getenv("RR_CLAMPLOG") && !(k % 20)) LOG("innerclamp k %d h %d bfit %d near %d frameB %d row u0 %.0f u4 %.0f h0 %.0f h4 %.0f", k, h, c->bfit ? c->bfit[k] : -1, C3_NearForkJoin(c, k, h), c->frameB != NULL, r->u[0], r->u[4], r->h[0], r->h[4]);   /* (test switch RR_CLAMPLOG=1) */
    if (c->bfit && c->bfit[k] && c->frameB && k <= c->n) {   /* (B's lanes beside A's - courseedit.c PlanForkLanes: the roads touch at the fork, each one's inner side opening
                                                               out to the line between them as they part - no median: a filler strip near the ends only left a wedge where it began) */   /* (a fork made to come back beside A: the halves meet half way - user, 2026-11-21 "the forks need to be able to work
                                                               together so they dont produce this type of artifacting".  At the fork both lie on one line: A keeps the road's left
                                                               half, B its right; as they part, each one's inner side opens out to the line between them, at its height there) */
        double m = C3_FitMid(c, k, h), hm;
        int right = C3_FitInner(c, k, h) == 1;   /* (the inner side: A's right when B is right of it, B's left) */
        hm = C3_RowHeight(r, m);
        if (g_c3GroundTrack == 2) {   /* the Sierra: the ground between the carriageways rolling - from this road's verge (point 4 / 10) out to the line, a mound that is 0 at
                                                        both ends (the other half meets it at hm), higher where the roads lie further apart, rising and falling along the road (user note 2026-11-30
                                                        232843: "can you make this less flat please maybe this whole section") */
            int iv = right ? 10 : 4; double uv0 = r->u[iv], span = m - uv0, A = fabs(span) * 0.4;
            if (A > 1100) A = 1100; A *= 0.6 + 0.4 * sin(k * 0.13);
            if (right ? span > 200 : span < -200) for (i = 0; i < C3_NP; i++) {   /* (only where the line lies out past the verge: where the roads still touch it is inside it - the kerb
                                                                                      and verge points were raised into a ridge along the seam) */ double tt = (r->u[i] - uv0) / span;
                if (tt > 0.02 && tt < 0.98) r->h[i] += A * sin(3.14159265 * tt) * (1 + 0.2 * sin(tt * 8.0 + k * 0.37)); } }
        for (i = 0; i < C3_NP; i++) if (right ? r->u[i] > m : r->u[i] < m) { r->u[i] = m; r->h[i] = hm; }
        if (right ? r->u[C3_NP - 1] < m : r->u[0] > m) { if (right) r->u[C3_NP - 1] = m; else r->u[0] = m; }   /* (the halves far apart: the inner side's last
                                                                 edge stretched out to the line - user, 2026-11-21 "Can these not be joined up just vertex to vertex?": sky showed between) */
        {   static int a0 = -2, a1; if (a0 == -2) { const char *e = getenv("RR_CLAMPAT"); a0 = -1; if (e && sscanf(e, "%d %d", &a0, &a1) != 2) a0 = -1; }
            if (a0 >= 0 && k >= a0 && k <= a1) LOG("clampat k %d h %d fitmid %.0f right %d -> u %.0f %.0f %.0f %.0f %.0f", k, h, m, right, r->u[0], r->u[4], r->u[7], r->u[10], r->u[C3_NP - 1]); }
        return;
    }
    if (!c->frameB) return;
    if (!C3_NearForkJoin(c, k, h)) {   /* (further on: each road's ground up to the line half way, never inside its own road) */
        int in = C3_MidCut(c, k, h), right = in == 1, e = right ? 10 : 4; double m, edge, hm;
        if (in < 0) return;
        edge = r->u[e];
        if (C3_SeamCut(c, k, h, r, e, &m, &hm)) {   /* (the seam in the world: C3_SeamCut) - cut there only where the row reaches it, never stretched out to it: rows across
                                                       two roads' own frames fanned and crossed where A bends away (Pacific Highway 3014..3060, sheets on edge, sky between) -
                                                       the room between the two inner ends is one strip of ground, C3_SeamFill */
            if (right ? m < edge : m > edge) { m = edge; hm = C3_RowHeight(r, m); }
            for (i = right ? e + 1 : 0; i < (right ? C3_NP : e); i++) if (right ? r->u[i] > m : r->u[i] < m) { r->u[i] = m; r->h[i] = hm; }
            return; }
        else {
            m = C3_FitMid(c, k, h); if (right ? m < edge : m > edge) m = edge;
            hm = C3_RowHeight(r, m);
            if (m != edge) hm = C3_CutHeight(c, k, h, m, hm); }   /* (the roads apart there: the two sides at one height) */
        for (i = right ? e + 1 : 0; i < (right ? C3_NP : e); i++) if (right ? r->u[i] > m : r->u[i] < m) { r->u[i] = m; r->h[i] = hm; }
        if (right ? r->u[C3_NP - 1] <= m : r->u[0] >= m) { r->u[right ? C3_NP - 1 : 0] = m; r->h[right ? C3_NP - 1 : 0] = hm; }
        return; }
    if (!h) { for (i = 11; i < C3_NP; i++) { r->u[i] = r->u[10]; r->h[i] = r->h[10]; } }   /* (row 10 = A's right outer edge) */
    else { for (i = 0; i < 4; i++) { r->u[i] = r->u[4]; r->h[i] = r->h[4]; } }             /* (row 4 = B's left outer edge) */
}
/* the ground between a fork's two roads on its middle (user note 2026-12-13 Pacific Highway 3014: "the middle here should be connected and same height connected in the
   middle all the way through the fork A and B"): each road's inner side keeps its own ground, cut at the seam where the two meet (C3_InnerClamp / C3_SeamCut), and
   the room left between A's inner end and B's is one strip, built with A's piece k: from A's end at k and k + 1 across to B's ends at the B pieces nearest them (all
   of B's in between - B runs behind or ahead of A), its height going straight from one end to the other, in A's inner ground texture laid in world size.  Not near
   the fork / join (C3_Median there), not on a fitted fork (they meet half way), not where one road is left out.  Test switch RR_OLDSEAM=1: as before */
static int C3_SeamFillOn(const C3Course *c, int k)
{   static int old = -1; if (old < 0) old = getenv("RR_OLDSEAM") != NULL;
    if (old || c->soft || !c->frameB || k < 0 || k + 1 >= c->n || c->piece[k].layout != 2 || c->piece[k + 1].layout != 2 || (c->bfit && (c->bfit[k] || c->bfit[k + 1]))) return 0;
    if (C3_NearForkJoin(c, k, 0) || C3_NearForkJoin(c, k + 1, 0)) return 0;
    return C3_MidCut(c, k, 0) >= 0 && C3_MidCut(c, k, 1) >= 0; }
static void C3_InnerEnd(const C3Course *c, int k, int h, float *out)   /* half h's inner end at piece k's start, as built (A's right / B's left, cut: C3_InnerClamp) */
{   C3Row r; const RoadPiece *p = &c->piece[k];
    C3_SectionAt(c->skRa, h ? &p->halfB : &p->halfA, k, h, 0, &r); C3_InnerClamp(c, k, h, &r);
    C3_PointF(c, h ? c->frameB : c->frame, k, r.u[h ? 0 : C3_NP - 1], r.h[h ? 0 : C3_NP - 1], out); }
static int C3_SeamMatch(const C3Course *c, int k, const float *P)   /* B's piece whose inner end lies nearest A's at piece k (P) */
{   int j, j0 = c->pairB ? c->pairB[k] : k, bj = -1; double best = 1e30;
    for (j = j0 - 40; j <= j0 + 40; j++) { C3Row b; float q[3]; double dx, dz;
        if (j < 0 || j + 1 >= c->n || c->piece[j].layout != 2 || (c->bdead && c->bdead[j])) continue;
        C3_Section(&c->piece[j].halfB, 0, &b); C3_PointF(c, c->frameB, j, b.u[4], 0, q);
        dx = q[0] - P[0]; dz = q[2] - P[2]; if (dx * dx + dz * dz < best) { best = dx * dx + dz * dz; bj = j; } }
    return bj; }
static void C3_SeamFill(C3Course *c, int k, RxAssets *ra)
{   float a0[3], a1[3], b[10][3], uv[8]; int tex[C3_NP - 1], t, j, b0, b1, n; double su, sv;
    C3_InnerEnd(c, k, 0, a0); C3_InnerEnd(c, k + 1, 0, a1);
    b0 = C3_SeamMatch(c, k, a0); b1 = C3_SeamMatch(c, k + 1, a1);
    if (b0 < 0 || b1 < 0) return;
    if (b1 < b0) b1 = b0;
    if (b1 - b0 > 8) b1 = b0 + 8;
    for (n = 0, j = b0; j <= b1; j++, n++) C3_InnerEnd(c, j, 1, b[n]);
    C3_ProfileTex(ra, &c->piece[k].halfA, k, 0, tex);
    t = tex[11] >= 0 ? tex[11] : tex[10];
    if (c->piece[k].halfA.kind == SEC_OPEN && ra->ext && ra->nground > C3_GCONCRETE) t = ra->ground0 + C3_GCONCRETE;   /* (a street fork: paved, as C3_Median) */
    if (t < 0 || t >= ra->ntex || ra->tex[t].w <= 0 || ra->tex[t].h <= 0) t = -1;
    sv = C3_ALONG / c->L; su = t >= 0 ? sv * ra->tex[t].h / ra->tex[t].w : sv;   /* (world size: as the rows' own ground) */
#define C3_SFUV(i, p) { uv[(i) * 2] = (float)((p)[0] * su); uv[(i) * 2 + 1] = (float)((p)[2] * sv); }
#define C3_SFQ(p, q, r, s) { C3_SFUV(0, p) C3_SFUV(1, q) C3_SFUV(2, r) C3_SFUV(3, s) if (t >= 0) C3_QuadT(c, p, q, r, s, 0xffffffffu, t, uv); else C3_Quad(c, p, q, r, s, C3_Colour(M_TERRAIN, c->piece[k].halfA.kind, k)); }
    for (j = 0; j + 1 < n; j++) C3_SFQ(a0, b[j], b[j + 1], a0)   /* (a fan from A's end at k over B's ends: one live triangle each, the other degenerate) */
    C3_SFQ(a0, b[n - 1], b[n - 1], a1)
#undef C3_SFQ
#undef C3_SFUV
}
/* a street fork's city blocks (user, 2026-12-02 "The fork in the road in the city should not be grass ... replace all that grass near the fork with city or city like buildings"):
   on every split piece of a City-set course, rows of the City's buildings in A's frame between the roads - from behind A's own row out to short of B's road, a back street
   (1900) between rows, the mixed City's fronts (not the industrial set, not the towers) */
static double C3_ForkBAcross(const C3Course *c, int k, int fi)   /* how far out from A's inner edge B's inner edge is at piece k, across A's frame (B's nearest piece to it); 1e9 = none */
{   C3Row ra_, rb_; float fa[3], pb[3]; double th = c->frame[k].heading, best = 1e9, ea; int j, b0 = c->pairB[k];
    C3_Section(&c->piece[k].halfA, 0, &ra_); ea = fi ? ra_.u[10] : ra_.u[4];
    C3_PointF(c, c->frame, k, 0, 0, fa);
    {   double bestAl = 1e30;   /* (B's piece straight across from this one - the least |along| - not the nearest of all: by the nose B is close to A behind and ahead) */
        for (j = b0 - 12; j <= b0 + 12; j++) { double u, along; if (j < 0 || j >= c->n || c->piece[j].layout != 2) continue;
            C3_Section(&c->piece[j].halfB, 0, &rb_); C3_PointF(c, c->frameB, j, fi ? rb_.u[4] : rb_.u[10], 0, pb);
            u = (pb[0] - fa[0]) * cos(th) - (pb[2] - fa[2]) * sin(th); along = (pb[0] - fa[0]) * sin(th) + (pb[2] - fa[2]) * cos(th);
            if (fabs(along) > c->L * 1.2 || fabs(along) >= bestAl) continue;
            bestAl = fabs(along); best = fi ? u - ea : ea - u; } }
    return best; }
static void C3_ForkBlocks(C3Course *c, int k, RxAssets *ra)   /* (user, 2026-12-02 "The fork in the road in the city should not be grass ... city or city like buildings" / "alot of
                                                                 empty space between the forks when they open can you put small buildings to fill up the space"): between a City street
                                                                 fork's roads, measured across A's frame to where B really is (C3_ForkBAcross, at both ends of the piece): rows of the
                                                                 City's buildings with a back street between, then the room left - near the split, where it opens - small buildings
                                                                 (shallow, 1 .. 2 storeys), each kept 400 clear of either road */
{   int k1 = k + 1, fi, j = 0, corner[2] = { 1, 1 }; C3Row a0, a1; double room, x, sg, e0, e1, r0, r1;
    if (getenv("RR_W3NOFORKBLK")) return;   /* (test switch RR_W3NOFORKBLK=1: none) */
    if (!ra || ra->ngen <= 0 || ra->tex[ra->gen0].shopV <= 0 || !c->pairB || !c->frameB || k1 >= c->n || c->piece[k].halfA.kind != SEC_OPEN || c->piece[k].layout != 2 || c->piece[k1].layout != 2) return;
    if ((fi = C3_InnerSide(c, k, 0)) < 0) return;
    r0 = C3_ForkBAcross(c, k, fi); r1 = C3_ForkBAcross(c, k1, fi); room = r0 < r1 ? r0 : r1;
    C3_Section(&c->piece[k].halfA, 0, &a0); C3_Section(&c->piece[k1].halfA, 0, &a1);
    if (room > 1e8) {   /* (B not found beside: the distance from A's inner edge to B's beside piece (pairB), less 1500 for the curve) */
        C3Row rb; float pa[3], pb[3]; int b0 = c->pairB[k]; if (b0 < 0 || b0 > c->n) return;
        C3_Section(&c->piece[b0].halfB, 0, &rb); C3_PointF(c, c->frame, k, fi ? a0.u[10] : a0.u[4], 0, pa); C3_PointF(c, c->frameB, b0, fi ? rb.u[4] : rb.u[10], 0, pb);
        pa[1] = pb[1] = 0; room = C3_Dist(pa, pb) - 1500; }
    sg = fi ? 1 : -1; e0 = fi ? a0.u[10] : a0.u[4]; e1 = fi ? a1.u[10] : a1.u[4];
#define C3_FB_FAC(seed) { unsigned v_ = (unsigned)(seed) * 2654435761u; int t_; for (t_ = 0; t_ < 20; t_++) { f = ra->gen0 + (int)((v_ >> 8) % (unsigned)ra->ngen); if (!C3_FacIndustrial(ra, f) && !C3_FacTower(ra, f)) break; v_ = v_ * 1664525u + 1013904223u; } hv = v_; }
    x = 300;
    for (; x + C3_BLDG + 300 <= room - 1800; x += C3_BLDG + 900, j++) { int f = 0; unsigned hv; C3_FB_FAC(k / 3 * 7 + j * 131 + 17)   /* (the rows: 3000 short of B, its own row there) */
        C3_Building(c, k, 0, fi, k, k + 1, e0 + sg * x, e1 + sg * x, a0.h[10], a1.h[10], 1800 + (hv >> 20) % 2400, f, ra, corner); }
    if (x < 300) x = 300;
    if (!j && room >= 200) {   /* by the split, too narrow for a row: one triangular building filling the wedge between the roads (user, 2026-12-02 "remove all that and just do a
                                  triangle building please to fill the space"), a flatiron - each piece its slice, 250 clear of either road, the same front and height the whole wedge
                                  (from the fork's first piece), its nose a wall across */
        int f = 0, ks = k; unsigned hv; double depth = room - 120, fh;   /* (room: verge edge to verge edge - the verges either side are its footpaths) */
        while (ks > 0 && c->piece[ks - 1].layout == 2) ks--;
        C3_FB_FAC(ks * 31 + 11) fh = 2200 + (hv >> 20) % 900;
        g_c3BldgDepth = depth; g_c3BldgBackOn = 1; g_c3BldgBack[0] = e0 + sg * (r0 > 1e8 ? room : r0) - sg * 60; g_c3BldgBack[1] = e1 + sg * (r1 > 1e8 ? room : r1) - sg * 60;   /* (its back along B: the room at each end of the piece - one straight angle, no steps; user 2026-12-02 "the stepping looks weird") */
        { int cn[2]; cn[0] = C3_ForkBAcross(c, k - 1, fi) < 200; cn[1] = 0;
            C3_Building(c, k, 0, fi, k, k + 1, e0 + sg * 60, e1 + sg * 60, a0.h[10], a1.h[10], fh, f, ra, cn); }
        g_c3BldgDepth = 0; g_c3BldgBackOn = 0; }
#undef C3_FB_FAC
}
/* the median between the carriageways where both are shown (built with half A, piece k): one strip from A's right outer edge to B's left outer edge
   (the piece beside it, c->pairB), its height going linearly from one to the other, in A's inner terrain texture tiled in world size - instead of two
   hillsides meeting in a ridge or a step */
static void C3_Median(C3Course *c, int k, RxAssets *ra)
{
    int k1 = k + 1, b0, b1, tex[C3_NP - 1], t; C3Row a0, a1, r0, r1; float p[4][3], uv[8]; double per = 1024, wa, wb;
    if (getenv("RR_NOMEDIAN")) return;   /* (test switch RR_NOMEDIAN=1: none) */
    if (!c->pairB || k1 >= c->n || c->piece[k1].layout != 2 || (c->bfit && c->bfit[k])) return;   /* (bfit: the halves meet half way, C3_InnerClamp) */
    b0 = c->pairB[k]; b1 = c->pairB[k1];
    if (b0 > c->n || b1 > c->n || (c->bdead && (c->bdead[b0] || c->bdead[b1]))) return;
    C3_Section(&c->piece[k].halfA, 0, &a0); C3_Section(&c->piece[k1].halfA, 0, &a1);
    C3_Section(&c->piece[b0].halfB, 0, &r0); C3_Section(&c->piece[b1].halfB, 0, &r1);
    C3_PointF(c, c->frame, k, a0.u[10], a0.h[10], p[0]); C3_PointF(c, c->frameB, b0, r0.u[4], r0.h[4], p[1]);
    C3_PointF(c, c->frameB, b1, r1.u[4], r1.h[4], p[2]); C3_PointF(c, c->frame, k1, a1.u[10], a1.h[10], p[3]);
    {   double th0 = c->frame[k].heading, th1 = c->frame[k1].heading;   /* the carriageways overlap (at the join, forks on: C3_SoftFrames): no ground between them */
        int o0 = (p[1][0] - p[0][0]) * cos(th0) - (p[1][2] - p[0][2]) * sin(th0) <= 0, o1 = (p[2][0] - p[3][0]) * cos(th1) - (p[2][2] - p[3][2]) * sin(th1) <= 0;
        if (c->bfit && c->bfit[k] ? o0 && o1 : o0 || o1) return; }   /* (bfit: only where they meet at both ends - at the join they touch at one end: the strip left out, sky showed) */
    C3_ProfileTex(ra, &c->piece[k].halfA, k, 0, tex);
    t = tex[11] >= 0 ? tex[11] : tex[10];
    if (c->piece[k].halfA.kind == SEC_OPEN && ra && ra->ext && ra->nground > C3_GCONCRETE) t = ra->ground0 + C3_GCONCRETE;   /* (a street fork - the City's: paved between the roads,
                                                                     not a green field - user, 2026-12-02 "The fork in the road in the city should not be grass") */
    {   const RoadSection *sa = &c->piece[k].halfA, *sb = &c->piece[b0].halfB;   /* a rail on either inner side (GroundMarkQueue, kindArg[0] 5): the dark grey wedge between the
                                                                                   two rails of software (Sierra's fork), road surface darkened like c->darkStrip */
        (void)sa; if (g_c3GroundTrack == 2 && sb->kindArg[0] == 5 && (sb->kindArg[3] & 1) && ra->global[17] >= 0) t = -2 - ra->global[17]; }   /* (Sierra's only: elsewhere the
                                                                                   ground - Pacific Highway's fenced fork, user 2026-12-07 "the fork has like some weird asphalt texture it shoudl be grass") */
    if (getenv("RR_NOJOINFILL") && C3_Dist(p[0], p[1]) < C3_JOINFILL) return;   /* (test switch) */
    if (c->soft && g_c3GroundTrack == 1 && !getenv("RR_OLDJOINFILL") && C3_Dist(p[0], p[1]) < C3_JOINFILL && C3_Dist(p[3], p[2]) < C3_JOINFILL) return;   /* (The City: none - its strip of
                                                                     darker road lay across A's lanes as the roads met, a dark wedge, user note 2026-12-14 City 3262 "that shape in the road
                                                                     doesnt make sense"; its inner sides are road surface already, C3_MERGEGAP) */
    if (c->soft && g_c3GroundTrack != 5 && ra->global[17] >= 0 && C3_Dist(p[0], p[1]) < C3_JOINFILL && C3_Dist(p[3], p[2]) < C3_JOINFILL) {   /* (forks on: the roads about to meet - the original
                                                                                                    paints the narrow gap as road, its merge wedge: plain road surface) */
        int td = ra->global[17]; uv[0] = 0; uv[1] = 1; uv[2] = (float)(C3_Dist(p[0], p[1]) / 250.0); uv[3] = 1; uv[4] = (float)(C3_Dist(p[3], p[2]) / 250.0); uv[5] = 0; uv[6] = 0; uv[7] = 0;
        C3_QuadTint(c, p[0], p[1], p[2], p[3], 0xffffffffu, td, uv, 0xffd0d0d0u); return; }   /* (B's inner rail: Sierra 898..903 - the wedge ends with it; A's runs on) */
    if (t <= -2) { int td = -2 - t; float q = 1.0f;
        if (td < ra->ntex && ra->tex[td].w > 0) q = (float)(C3_Dist(p[0], p[1]) / 250.0);
        uv[0] = 0; uv[1] = 1; uv[2] = q; uv[3] = 1; uv[4] = (float)(C3_Dist(p[3], p[2]) / 250.0); uv[5] = 0; uv[6] = 0; uv[7] = 0;
        C3_QuadTint(c, p[0], p[1], p[2], p[3], 0xffffffffu, td, uv, 0xff8a8a8au); return; }
    if (t >= 0 && t < ra->ntex && ra->tex[t].w > 0 && ra->tex[t].h > 0) per = ra->tex[t].w * (c->L / C3_ALONG / ra->tex[t].h);
    wa = C3_Dist(p[0], p[1]) / per; wb = C3_Dist(p[3], p[2]) / per;
    uv[0] = 0; uv[1] = C3_ALONG; uv[2] = (float)wa; uv[3] = C3_ALONG; uv[4] = (float)wb; uv[5] = 0; uv[6] = 0; uv[7] = 0;
    if (t >= 0) C3_QuadT(c, p[0], p[1], p[2], p[3], 0xffffffffu, t, uv);
    else C3_Quad(c, p[0], p[1], p[2], p[3], C3_Colour(M_TERRAIN, c->piece[k].halfA.kind, k));
}

/* forks on, the original's way (hardware mode, Draw distance = Original; the user: "match the software version look").  The original's view builder
   (rr_RoadProjectSegments) starts from the camera's piece: the camera's carriageway as it is, the other one splitX (lateral, shear space) / splitSlope (slope)
   beside it - B = A + splitX, or A = B - splitX on B - and then advances each with its own curves and hills, from the camera's height; at the join the
   road goes on from the camera's carriageway and the other one's last segment is pulled onto it (link 1).  So the other carriageway is not a fixed
   path: it is built again each frame round the camera from frames g (the camera's own: A = g->frame, B = g->frameB, C3_FramesB), anchored at the camera's
   piece kc and kc + 1 and blended by the fraction f (no jump from piece to piece).  At the join it bends onto the joined road over the last C3_SEPK
   pieces when it ends within C3_BRIDGE of it; else its last piece is left out (software's sliver across the road).  It is built only where the game's
   own ring has the split (ring[k], 1 = split there; on B the game builds B alone once past the fork) and within maxGap units of the camera's carriageway */
static void C3_SoftDerive(const C3Course *c, const C3Course *g, int camB, int ks, int ke, int a, C3Frame *d)   /* d[k - ks], k = ks .. ke; anchor piece a */
{
    const C3Frame *cf = camB ? g->frameB : g->frame; int k; double s = camB ? -1 : 1, L = c->L;
    const RoadPiece *pa = &c->piece[a];
    d[a - ks].heading = cf[a].heading + s * pa->splitSlope / L;
    d[a - ks].x = cf[a].x + s * pa->splitX * cos(cf[a].heading); d[a - ks].z = cf[a].z - s * pa->splitX * sin(cf[a].heading); d[a - ks].y = cf[a].y;
    for (k = a + 1; k <= ke; k++) {   /* (frame k's heading includes piece k's curve, C3_Frames) */
        const RoadSection *o = camB ? &c->piece[k - 1].halfA : &c->piece[k - 1].halfB; C3Frame *p = &d[k - 1 - ks], *q = &d[k - ks];
        q->x = p->x + L * sin(p->heading); q->z = p->z + L * cos(p->heading); q->y = p->y + o->hill;
        q->heading = p->heading + (k < c->n ? (camB ? c->piece[k].halfA.curve : c->piece[k].halfB.curve) : 0) / L;
    }
    for (k = a - 1; k >= ks; k--) {
        const RoadSection *o = camB ? &c->piece[k].halfA : &c->piece[k].halfB; C3Frame *p = &d[k + 1 - ks], *q = &d[k - ks];
        q->heading = p->heading - (camB ? c->piece[k + 1].halfA.curve : c->piece[k + 1].halfB.curve) / L;
        q->x = p->x - L * sin(q->heading); q->z = p->z - L * cos(q->heading); q->y = p->y - o->hill;
    }
}
static void C3_SoftFrames(C3Course *c, const C3Course *g, int camB, int kc, double f, const unsigned char *ring, double maxGap)
{
    int ks, kj, k;
    memcpy(c->frame, g->frame, sizeof(C3Frame) * (c->n + 1)); memcpy(c->frameB, g->frameB, sizeof(C3Frame) * (c->n + 1));
    memset(c->other, 0, c->n);
    c->hide = camB ? 1 : 2; c->camK = kc;
    for (ks = 0; ks < c->n; ks = kj) {
        int kb, ke, a, m; C3Frame *d0, *d1, J; double dh, mx, my, mz, miss;
        if (c->piece[ks].layout != 2) { kj = ks + 1; continue; }
        for (kj = ks; kj < c->n && c->piece[kj].layout == 2; kj++) {}
        if (kj >= c->n) break;
        for (kb = ks; kb < kj && !(c->bdead && c->bdead[kb]); kb++) {}   /* B's real end (C3_BTail) */
        ke = kb;   /* the other carriageway's pieces ks .. ke - 1, its frames ks .. ke (on B the pieces are numbered as B's: the game's ring there has A's
                      end counted back from the join, W3Live) */
        if (ke - ks < 2 || kc > ke + 64 || kc < ks - 400) continue;   /* (far from the camera: never built) */
        if (!(d0 = (C3Frame *)malloc(sizeof(C3Frame) * 2 * (ke - ks + 1)))) return;
        d1 = d0 + (ke - ks + 1);
        a = kc < ks ? ks : (kc > ke - 1 ? ke - 1 : kc);
        if (ring && !ring[a]) { for (k = a; k < ke && !ring[k]; k++) {} if (k < ke) a = k; }   /* (the camera's piece not split in the game's view: the view builder
                                                                                                   starts the other carriageway at the first split piece ahead, from its splitX) */
        C3_SoftDerive(c, g, camB, ks, ke, a, d0);
        if (a == kc && a + 1 <= ke - 1 && f > 0 && (!ring || ring[a + 1])) {   /* (between pieces: the anchors at kc and kc + 1 blended) */
            C3_SoftDerive(c, g, camB, ks, ke, a + 1, d1);
            for (k = 0; k <= ke - ks; k++) { d0[k].x += (d1[k].x - d0[k].x) * f; d0[k].y += (d1[k].y - d0[k].y) * f; d0[k].z += (d1[k].z - d0[k].z) * f; d0[k].heading += (d1[k].heading - d0[k].heading) * f; } }
        J = g->frame[kj];   /* the join: where the road goes on (the camera's carriageway ends there: g->frameB[kb] = g->frame[kj]) */
        m = (int)floor((J.heading - d0[ke - ks].heading) / (2 * C3_PI) + 0.5);   /* (B can turn whole loops more than A: the same directions as the join's) */
        for (k = 0; k <= ke - ks; k++) d0[k].heading += m * 2 * C3_PI;
        mx = J.x - d0[ke - ks].x; my = J.y - d0[ke - ks].y; mz = J.z - d0[ke - ks].z; dh = J.heading - d0[ke - ks].heading;
        miss = sqrt(mx * mx + mz * mz);
        if (miss < C3_BRIDGE) for (k = ke - C3_SEPK < ks ? ks : ke - C3_SEPK; k <= ke; k++) {   /* onto the join (link 1), smoothly */
            double t = (double)(k - (ke - C3_SEPK)) / C3_SEPK, w = C3_S(t, 0);
            d0[k - ks].x += mx * w; d0[k - ks].y += my * w; d0[k - ks].z += mz * w; d0[k - ks].heading += dh * w; }
        else d0[ke - ks] = J;   /* (its last piece is left out below) */
        for (k = ks; k <= ke; k++) {
            if (camB && (k == ks || k == kj)) continue;   /* (A's frames at the fork / the join are also the single road's ends) */
            if (camB) c->frame[k] = d0[k - ks]; else c->frameB[k] = d0[k - ks]; }
        for (k = ks; k < ke; k++) {
            double dx = c->frame[k].x - c->frameB[k].x, dz = c->frame[k].z - c->frameB[k].z, ex = c->frame[k + 1].x - c->frameB[k + 1].x, ez = c->frame[k + 1].z - c->frameB[k + 1].z;
            c->other[k] = (!ring || ring[k]) && dx * dx + dz * dz < maxGap * maxGap && ex * ex + ez * ez < maxGap * maxGap && !(k == ke - 1 && miss >= C3_BRIDGE); }
        free(d0);
    }
}

/* the piece before a fork ends on both carriageways' full width (the fork piece's A left side, B right side; at the fork B's frame is A's): else its
   lanes and right side narrow to A alone and leave a wedge open before B's road starts (Sierra 897) */
static void C3_ForkMerge(const RoadPiece *p, RoadSection *out)
{
    const RoadSection *b = &p->halfB;
    *out = p->halfA;
    out->edgeR = b->edgeR; out->laneEdgeR = b->laneEdgeR; out->outerR = b->outerR; out->extR = b->extR;
    out->shoulderW[1] = b->shoulderW[1]; out->shoulderH[1] = b->shoulderH[1]; out->sideTex[1] = b->sideTex[1]; out->sideArg[1] = b->sideArg[1];
    out->profile[2] = b->profile[2]; out->profile[3] = b->profile[3]; out->profile[6] = b->profile[6]; out->profile[7] = b->profile[7]; out->profile[10] = b->profile[10]; out->profile[11] = b->profile[11];
    out->wall[3] = b->wall[3]; out->wall[4] = b->wall[4]; out->wall[5] = b->wall[5];
}

/* the mesh of pieces k0 .. k1 - 1 (each piece reaches to the next one's start), appended; with ra (track textures) the road and roadside are textured */
/* a tunnel: between two SEC_WALL_SPLIT pieces the game draws an arch over the road (rr_GateDraw, from wheel_marks.c's wall pass) - six quads through
   the cross-section the projector builds for kind 3 (road_view.c rr_SectionProject): the outer edges at the section's base heights (shoulderH), straight up to
   256, sloping in to 1/4 and 3/4 of the lane width at 512, the ceiling between them (two halves).  The heights / fractions are the game's table at
   g_shoulderW0 .. tbl_viewInitEnd (256, 64, 512, 192, 512, 256, 256, 256 at run time).  Textures: set category 3, entry kindArg[1], row 0, column 2 =
   the walls, 1 = the slopes, 0 = the ceiling (BikeHandleTable -> BankEntry3) */
static int C3_ArchTex(RxAssets *ra, const RoadSection *s, int k, int h, int col)
{
    unsigned code = s->kindArg[1], t; RxSet *set; int rows[2]; rows[0] = 0; rows[1] = col;
    if (!ra) return -1;
    set = RX_SetFor(ra, k, h, (int)(code >> 6) & 3);
    t = RX_Lookup(set, 3, code, rows, 2);
    return t ? RX_TexIn(ra, set, t) : -1;
}
/* The mountain over a tunnel: the original draws no such thing - its projection swings the far tunnel segments' left cliff (walls kind 3: a cliff left,
   a drop to the sea right) across the picture, so the entrance looks cut into a mountain; in true 3D that cliff stays beside the road and the tube lay
   bare along the shore.  Outline per piece, left to right (lateral, height): the cliff's foot and top (wall[0..2]), over the tube at least C3_TUNNEL_ROOF
   high, down to the drop's edge (right wall[3]) at road level.  The rock cover joins it piece to piece; at the first / last tunnel piece a portal face
   (the outline against the tube's cross-section, in the cliff texture) closes the gap round the opening */
#define C3_TUNNEL_ROOF 750.0
#define C3_TUNNEL_FRAME 70.0   /* the frame round a portal's opening (lit; the rock face beyond it in shade, as the original's portal looks) */
static void C3_TunnelOutline(const RoadSection *s, double o, double *u, double *hh)
{
    double xl = s->wall[1] + o, hl = s->wall[2] > 0 ? s->wall[2] : C3_TUNNEL_ROOF, xr = (s->wall[5] < 0 ? s->wall[3] : s->wall[4]) + o, top = hl * 0.92;   /* (the cliff's own height over the tube, not
                                                                     0.6 of it: the portal's rock face one with the cliff beside it - user note 2026-11-29 "the cliff face isnt fully connected to the tunnel") */
    if (top < C3_TUNNEL_ROOF) top = C3_TUNNEL_ROOF;
    if (xr < s->outerR + o + 50) xr = s->outerR + o + 50;
    u[0] = s->wall[0] + o;               hh[0] = 0;              /* (the cliff face: the wall strip has it already) */
    u[1] = xl;                           hh[1] = hl;
    u[2] = (xl + s->outerL + o) * 0.5;   hh[2] = (hl + top) * 0.5;
    u[3] = (s->laneEdgeL + s->laneEdgeR) * 0.5 + o; hh[3] = top;
    u[4] = (s->outerR + o + xr) * 0.5;   hh[4] = top * 0.9;
    u[5] = xr;                           hh[5] = top * 0.55;
    u[6] = xr;                           hh[6] = 0;
}
/* a tunnel's footpath texture (rr_EdgeStripDraw with style 0 -> SlotLookupNear kind 2 / 3 -> BankEntry2(kindArg[1], 3, kind)): set category 3, entry kindArg[1],
   row 2 = the path's top (SHLDRTOP), row 3 = its curb face; rows 0 / 1 are the arch's (C3_ArchTex) */
static int C3_Shoulder(RxAssets *ra, const RoadSection *s, int k, int h, int what)
{
    unsigned code = s->kindArg[1], t; RxSet *set; int row = what == 1 ? 2 : 3;
    if (!ra) return -1;
    set = RX_SetFor(ra, k, h, (int)(code >> 6) & 3);
    t = RX_Lookup(set, 3, code, &row, 1);
    return t ? RX_TexIn(ra, set, t) : -1;
}
/* windows in a long tunnel's right wall (user note 2026-12-13 Pacific Highway 2252: "can you give me big openings where ive put cyan like big windows every so often
   that lets the outside light in"): in a tunnel of C3_TWINMIN pieces or more, C3_TWINLEN pieces open in every C3_TWINEVERY, none within C3_TWINEND of either portal.
   Open: the right slope and the wall above a sill C3_TWINSILL high, and the rock cover outside them - the sea seen through it; the soffit, the sill and the jambs close
   the hollow between the tube and the cover.  The world's shader lets the daylight in at each (world3d.inc W3TunnelPlanes, render3d.h tnW).  RR_NOTUNNELWIN=1 none */
#define C3_TWINMIN 100
#define C3_TWINEVERY 12
#define C3_TWINLEN 4
#define C3_TWINEND 10
#define C3_TWINH 0.8     /* (its height: 0.8 of the sill to the ceiling's edge - user 2026-12-13 "can you reduce the height of the window by 20%") */
#define C3_TWINSILL 245.0   /* (130, then 30 % of the opening higher - user 2026-12-13 "can you make the windows start 30% higher please") */
static int C3_TunnelRun(const C3Course *c, int k, int *s, int *e)   /* the tunnel piece k is in: its first and last piece (carriageway A); 0 none */
{   int a = k, b = k;
    if (k < 0 || k >= c->n || c->piece[k].halfA.kind != SEC_WALL_SPLIT || c->piece[k].layout == 2) return 0;
    while (a > 0 && c->piece[a - 1].halfA.kind == SEC_WALL_SPLIT && c->piece[a - 1].layout != 2) a--;
    while (b + 1 < c->n && c->piece[b + 1].halfA.kind == SEC_WALL_SPLIT && c->piece[b + 1].layout != 2) b++;
    *s = a; *e = b; return 1; }
static int C3_TunnelWin(const C3Course *c, int k)   /* piece k .. k + 1 of a tunnel has a window on its right */
{   static int off = -1; int s, e;
    if (off < 0) off = getenv("RR_NOTUNNELWIN") && atoi(getenv("RR_NOTUNNELWIN")) == 1;
    if (off || !C3_TunnelRun(c, k, &s, &e) || e - s + 1 < C3_TWINMIN || k < s + C3_TWINEND || k + 1 > e - C3_TWINEND) return 0;
    return (k - s - C3_TWINEND) % C3_TWINEVERY < C3_TWINLEN; }
static void C3_RockQuad2(C3Course *c, const float *pa, const float *pb, const float *pc, const float *pd, unsigned col, int t, const float *uv)   /* both faces */
{   float ub[8]; C3_QuadT(c, pa, pb, pc, pd, col, t, uv);
    ub[0] = uv[0]; ub[1] = uv[1]; ub[2] = uv[6]; ub[3] = uv[7]; ub[4] = uv[4]; ub[5] = uv[5]; ub[6] = uv[2]; ub[7] = uv[3];
    C3_QuadT(c, pa, pd, pc, pb, col, t, ub); }
/* a tunnel's mountain of real rock (user 2026-12-27 "i think you will need to do the tunnel entrance in blender too to make it look more natural"): the face round each opening modelled in Blender
   (tunnel_rocks.h, analysis\cliff3d\portal.py) standing out towards the rider and running on into the cliff at the left, the cover over the tube rugged too (the cliffs' shape, C3_CkSample; as it was
   where it meets a window), both in the cliff's rock and colour (C3_CkColour).  RR_OLDPORTAL=1 as before */
#include "tunnel_rocks.h"
#define C3_PTSEG (C3_PTA / 6)
static int C3_PortalOn(const RxAssets *ra) { static int old = -1; if (old < 0) old = getenv("RR_OLDPORTAL") != NULL; return !old && ra && ra->cliffTex && ra->cliffH; }
static void C3_PtPush(C3Course *c, const float *p, double u, double v, double l, const double *col, int tex)
{   unsigned o = 0xfc000000u; int q, m = c->nv; for (q = 0; q < 3; q++) { double z = 255 * l * col[q]; o |= (unsigned)(z > 255 ? 255 : z < 0 ? 0 : z) << (q * 8); }
    C3_Push(c, p, o); if (c->nv == m) return; c->v[m].tex = (float)tex; c->v[m].u = (float)u; c->v[m].v = (float)v; }
static void C3_CoverPt(const C3Course *c, const RxAssets *ra, double p, double s, const double *u, const double *hh, double win, double mouth, double *x, double *y, double *l, double *arc)   /* the cover at
                                                                     s (1 .. 6: its corners u, hh); win 0 .. 1: free of windows, mouth: 1 at an opening */
{   int i = (int)s, q; double t, dx = 0, dy = 0, w, ln, d; if (i > 5) i = 5; t = s - i; *arc = 0;
    for (q = 1; q < i; q++) *arc += sqrt((u[q + 1] - u[q]) * (u[q + 1] - u[q]) + (hh[q + 1] - hh[q]) * (hh[q + 1] - hh[q]));
    *arc += t * sqrt((u[i + 1] - u[i]) * (u[i + 1] - u[i]) + (hh[i + 1] - hh[i]) * (hh[i + 1] - hh[i]));
    *x = u[i] + (u[i + 1] - u[i]) * t; *y = hh[i] + (hh[i + 1] - hh[i]) * t;
    for (q = 0; q < 2; q++) { int e = q ? (t < 0.5 ? i - 1 : i + 1) : i; double wq = q ? fabs(t - 0.5) : 1 - fabs(t - 0.5), ex, ey; if (e < 1) e = 1; if (e > 5) e = 5;   /* (outwards: from stretch to stretch turning evenly) */
        ex = u[e + 1] - u[e]; ey = hh[e + 1] - hh[e]; ln = sqrt(ex * ex + ey * ey); if (ln < 1) continue; dx += -ey / ln * wq; dy += ex / ln * wq; }
    ln = sqrt(dx * dx + dy * dy); if (ln > 0) { dx /= ln; dy /= ln; }
    w = s < 2 ? s - 1 : s > 5 ? 1 - 0.65 * (s - 5) : 1; if (s > 3) w *= s < 4 ? 1 + (win - 1) * (s - 3) : win;
    d = C3_CkSample(ra->cliffH, p * c->L * 0.8, *arc + 700, 0) * 260 + C3_CkSample(ra->cliffH, p * c->L * 0.33 + 900, *arc * 0.45, 0) * 240; d *= w * (1 - 0.45 * mouth);
    *x += dx * d; *y += dy * d; if (s >= 5.999) *y = -200; *l = (0.40 + 0.60 * C3_CkSample(ra->cliffH, p * c->L * 0.8, *arc + 700, 1)) * (0.80 + 0.22 * dy); }
static double C3_CoverWin(const C3Course *c, int kk) { return C3_TunnelWin(c, kk) || C3_TunnelWin(c, kk - 1) ? 0 : 1; }
static void C3_Cover(C3Course *c, int k, int win, const double *a0, const double *b0, const double *a1, const double *b1, const RxAssets *ra, const double *col, int tex, int m0, int m1)
{   enum { NC = 2 }; int a, j, v, n = 5 * C3_PTSEG; double w0 = C3_CoverWin(c, k), w1 = C3_CoverWin(c, k + 1); static float g[NC + 1][5 * C3_PTSEG + 1][3]; static double l[NC + 1][5 * C3_PTSEG + 1], ar[NC + 1][5 * C3_PTSEG + 1];
    for (a = 0; a <= NC; a++) { double t = (double)a / NC, u[7], hh[7], mo = m0 && a < NC ? 1 - t : m1 && a ? t : 0; for (j = 0; j < 7; j++) { u[j] = a0[j] + (a1[j] - a0[j]) * t; hh[j] = b0[j] + (b1[j] - b0[j]) * t; }
        for (j = 0; j <= n; j++) { double x, y; C3_CoverPt(c, ra, k + t, 1 + (double)j / C3_PTSEG, u, hh, w0 + (w1 - w0) * t, mo, &x, &y, &l[a][j], &ar[a][j]); C3_Point(c, k + t, x, y, g[a][j]); } }
    for (a = 0; a < NC; a++) for (j = 0; j < (win ? 3 * C3_PTSEG : n); j++) { static const int A[6] = { 0, 0, 1, 0, 1, 1 }, J[6] = { 0, 1, 1, 0, 1, 0 };
        for (v = 0; v < 6; v++) { int aa = a + A[v], jj = j + J[v]; C3_PtPush(c, g[aa][jj], 64 + ((k + (double)aa / NC) * c->L - floor(k * c->L / C3_CKTILE) * C3_CKTILE) / C3_CKTILE, -ar[aa][jj] / C3_CKTILE, l[aa][jj], col, tex); } } }
static void C3_PortalRock(C3Course *c, int kk, int end, const double *fu, const double *fh, const double *ou, const double *oh, const RxAssets *ra, const double *col, int tex)
{   static float g[C3_PTA + 1][C3_PTB + 1][3]; static double tu[C3_PTA + 1][C3_PTB + 1][3]; int a, b, v, n = (int)(((unsigned)kk * 2654435761u >> 12) % C3_NPORTAL); double cu = (fu[0] + fu[6]) * 0.5;
    for (a = 0; a <= C3_PTA; a++) { int i = a / C3_PTSEG; double t, fx, fy, ox, oy, dx, dy, ln; if (i > 5) i = 5; t = (double)(a - i * C3_PTSEG) / C3_PTSEG; fx = fu[i] + (fu[i + 1] - fu[i]) * t; fy = fh[i] + (fh[i + 1] - fh[i]) * t;
        if (i == 0) { if (t < 0.7) { ox = ou[0] - 800 + (ou[1] - ou[0]) * t / 0.7; oy = oh[1] * t / 0.7; } else { ox = ou[1] - 800 + 800 * (t - 0.7) / 0.3; oy = oh[1]; } }   /* (into the cliff at the left) */
        else { double lq, aq; C3_CoverPt(c, ra, kk, i + t, ou, oh, C3_CoverWin(c, kk), 1, &ox, &oy, &lq, &aq); }
        dx = fx - cu; dy = fy - 150; ln = sqrt(dx * dx + dy * dy); if (ln > 0) { dx /= ln; dy /= ln; }
        for (b = 0; b <= C3_PTB; b++) { const short *T = k_c3Portal[n][a][b]; double w = pow((double)b / C3_PTB, 1.3), x = fx + (ox - fx) * w + dx * T[1], y = fy + (oy - fy) * w + dy * T[1], z = b == C3_PTB && i > 0 ? 0 : T[0];
            if ((a == 0 || a == C3_PTA) && y > -60) y = -60;
            C3_Point(c, kk + (end ? z : -z) / c->L, x, y, g[a][b]); tu[a][b][0] = 64 + (x + 0.6 * z) / C3_CKTILE; tu[a][b][1] = -(y + 0.3 * z) / C3_CKTILE; tu[a][b][2] = T[2] / 255.0; } }
    for (a = 0; a < C3_PTA; a++) for (b = 0; b < C3_PTB; b++) { static const int A[6] = { 0, 0, 1, 0, 1, 1 }, J[6] = { 0, 1, 1, 0, 1, 0 };
        for (v = 0; v < 6; v++) { int aa = a + A[v], bb = b + J[v]; C3_PtPush(c, g[aa][bb], tu[aa][bb][0], tu[aa][bb][1], tu[aa][bb][2], col, tex); } } }
static void C3_Tunnel(C3Course *c, int k, int h, const RoadSection *s0, double o0, const RoadSection *s1, double o1, RxAssets *ra, int rock, const C3Row *r0, const C3Row *r1)
{   int win = !h && C3_TunnelWin(c, k);
    static const int col[6] = { 2, 1, 0, 0, 1, 2 };
    double u0[7], h0[7], u1[7], h1[7], a0[7], b0[7], a1[7], b1[7]; int i, t, end;
    unsigned col0 = rock >= 0 ? 0xffffffffu : C3_Colour(M_WALL, s0->kind, k);
    const RoadSection *s[2]; double o[2], *u[2], *hh[2];
    int nat = C3_PortalOn(ra), ntex = -1; double ncol[3]; if (nat) C3_CkColour(c, k, ra, rock, ncol, &ntex);
    C3_TunnelOutline(s0, o0, a0, b0); C3_TunnelOutline(s1, o1, a1, b1);
#define C3_TUNP(K) ((K) >= 0 && (K) < c->n && (h && c->piece[K].layout == 2 ? c->piece[K].halfB.kind : c->piece[K].halfA.kind) == SEC_WALL_SPLIT)
    if (nat) C3_Cover(c, k, win, a0, b0, a1, b1, ra, ncol, ntex, !C3_TUNP(k - 1), !C3_TUNP(k + 2));
    else {   float pa[3], pb[3], pc[3], pd[3], uv[8];
        for (i = 1; i < 6; i++) {   /* the cover: one copy per segment along, per C3_TOP across */
            if (win && i >= 4) continue;   /* (a window: none outside it) */
            double q = sqrt((a0[i + 1] - a0[i]) * (a0[i + 1] - a0[i]) + (b0[i + 1] - b0[i]) * (b0[i + 1] - b0[i])) / C3_TOP;
            C3_Point(c, k, a0[i], b0[i], pa); C3_Point(c, k, a0[i + 1], b0[i + 1], pb); C3_Point(c, k + 1, a1[i + 1], b1[i + 1], pc); C3_Point(c, k + 1, a1[i], b1[i], pd);
            uv[0] = 0; uv[1] = 0; uv[2] = 0; uv[3] = (float)q; uv[4] = 1; uv[5] = (float)q; uv[6] = 1; uv[7] = 0;
            C3_QuadT(c, pa, pb, pc, pd, col0, rock, uv);
        }
    }
    s[0] = s0; s[1] = s1; o[0] = o0; o[1] = o1; u[0] = u0; u[1] = u1; hh[0] = h0; hh[1] = h1;
    for (i = 0; i < 2; i++) {
        double w = s[i]->laneEdgeR - s[i]->laneEdgeL, l = s[i]->laneEdgeL + o[i];
        u[i][0] = s[i]->outerL + o[i]; hh[i][0] = s[i]->shoulderH[0];
        u[i][1] = s[i]->outerL + o[i]; hh[i][1] = 256;
        u[i][2] = l + w * 64 / 256;    hh[i][2] = 512;
        u[i][3] = l + w * 128 / 256;   hh[i][3] = 512;   /* (the middle: the game draws the ceiling in two halves) */
        u[i][4] = l + w * 192 / 256;   hh[i][4] = 512;
        u[i][5] = s[i]->outerR + o[i]; hh[i][5] = 256;
        u[i][6] = s[i]->outerR + o[i]; hh[i][6] = s[i]->shoulderH[1];
    }
    const RoadSection *sa = s0; int ka = k;   /* (the lining's pictures: a tunnel piece without them - its code none the sets have - takes the nearest earlier tunnel piece's; the end of
                                                 Pacific Highway's tunnel 4810 .. 4860 was a plain box, no rock: user note 2026-12-14 4854 "theres no terrain in this tunnel") */
    if (C3_ArchTex(ra, s0, k, h, 1) < 0) { int d; for (d = 1; d <= 200 && k - d >= 0; d++) { const RoadPiece *pq = &c->piece[k - d]; const RoadSection *sq = h && pq->layout == 2 ? &pq->halfB : &pq->halfA;
        if (sq->kind != SEC_WALL_SPLIT) break; if (C3_ArchTex(ra, sq, k - d, h, 1) >= 0) { sa = sq; ka = k - d; break; } } }
    double lu[2] = { 0, 0 }, lh[2] = { 0, 0 }; int wt = C3_ArchTex(ra, sa, ka, h, 1); if (wt < 0) wt = rock;   /* a window's top (lu, lh: on the right slope) and its frame's picture (the tube's dark rock) */
    if (win) for (i = 0; i < 2; i++) { double top = C3_TWINSILL + (hh[i][4] - C3_TWINSILL) * C3_TWINH, f = (hh[i][4] - top) / (hh[i][4] - hh[i][5]);
        lu[i] = u[i][4] + f * (u[i][5] - u[i][4]); lh[i] = top; }
    for (i = 0; i < 6; i++) {   /* u along the road (one copy per segment); v from texture row 0 at a span's lower / inner end to the last row at its upper /
                                   outer end, as the game maps them (METL21RW: row 64 at the top of the wall) - the right side's spans taken from their lower end */
        int a = i < 4 ? i : i + 1, b = i < 4 ? i + 1 : i; float pa[3], pb[3], pc[3], pd[3], uv[8];
        t = C3_ArchTex(ra, sa, ka, h, col[i]);
        if (win && i == 4) C3_Point(c, k, lu[0], lh[0], pa); else   /* (a window: the right slope down to its top only) */
        C3_Point(c, k, u0[a], h0[a], pa); C3_Point(c, k, u0[b], win && i == 5 ? C3_TWINSILL : h0[b], pb); C3_Point(c, k + 1, u1[b], win && i == 5 ? C3_TWINSILL : h1[b], pc); C3_Point(c, k + 1, u1[a], h1[a], pd);   /* (a window: the wall up to its sill) */
        if (win && i == 4) C3_Point(c, k + 1, lu[1], lh[1], pd);
        if ((i == 2 || i == 3) && (t = C3_ArchTex(ra, sa, ka, h, 1)) >= 0) {   /* the ceiling: the slopes' dark rock (user, 2026-12-06: "remove the light looking texture" - the
                                                     game's METL21CC has a lamp painted where its two halves meet, a row of lights down the roof; "it should be the same black rock texture"):
                                                     mapped as the slopes are - one copy across each half, one per segment along */
            uv[0] = 0; uv[1] = 0; uv[2] = 0; uv[3] = 1; uv[4] = 1; uv[5] = 1; uv[6] = 1; uv[7] = 0;
        } else if (i == 2 || i == 3) {
            float ua = i == 2 ? 0.0f : 1.0f, ub = 1.0f - ua;   /* the ceiling (METL21CC, 64 x 32): u across each half, mirrored in the right one (the halves meet in the light), v along: one copy per segment */
            t = C3_ArchTex(ra, sa, ka, h, col[i]);
            uv[0] = ua; uv[1] = 0; uv[2] = ub; uv[3] = 0; uv[4] = ub; uv[5] = 1; uv[6] = ua; uv[7] = 1;
        } else { uv[0] = 0; uv[1] = 0; uv[2] = 0; uv[3] = 1; uv[4] = 1; uv[5] = 1; uv[6] = 1; uv[7] = 0; }
        if ((i == 0 || i == 5) && !getenv("RR_TUNNELRAILWALL")) { int ts = C3_ArchTex(ra, sa, ka, h, 1); if (ts >= 0) t = ts; }   /* (the walls: the slopes' dark rock too - the game's METL21RW has a
                                                                    walkway railing painted along it; user note 2026-12-13 Pacific Highway 2252 "remove safety rail inside the tunnel"; RR_TUNNELRAILWALL=1 keeps it) */
        C3_QuadT(c, pa, pb, pc, pd, t >= 0 ? 0xffffffffu : C3_Colour(M_WALL, s0->kind, k), t, uv);
    }
    if (win) {   /* a window's frame: the soffit (the ceiling's edge out to the cover), the sill (its top out to the cover's foot, and that face down to the ground), and a jamb
                    where the window starts / ends (the tube's outline against the cover's - the hollow between them closed) - the cover's rock, both faces */
        float pa[3], pb[3], pc[3], pd[3], uv[8]; int e;
        double x0 = a0[5], x1 = a1[5], q;
        C3_Point(c, k, lu[0], lh[0], pa); C3_Point(c, k, a0[4], b0[4], pb); C3_Point(c, k + 1, a1[4], b1[4], pc); C3_Point(c, k + 1, lu[1], lh[1], pd);
        q = sqrt((a0[4] - lu[0]) * (a0[4] - lu[0]) + (b0[4] - lh[0]) * (b0[4] - lh[0])) / C3_TOP;
        uv[0] = 0; uv[1] = 0; uv[2] = (float)q; uv[3] = 0; uv[4] = (float)q; uv[5] = 1; uv[6] = 0; uv[7] = 1;
        C3_RockQuad2(c, pa, pb, pc, pd, 0xffffffffu, wt, uv);
        C3_Point(c, k, u0[5], C3_TWINSILL, pa); C3_Point(c, k, x0, C3_TWINSILL, pb); C3_Point(c, k + 1, x1, C3_TWINSILL, pc); C3_Point(c, k + 1, u1[5], C3_TWINSILL, pd);
        q = (x0 - u0[5]) / C3_TOP; uv[2] = (float)q; uv[4] = (float)q;
        C3_RockQuad2(c, pa, pb, pc, pd, 0xffffffffu, wt, uv);
        C3_Point(c, k, x0, C3_TWINSILL, pa); C3_Point(c, k, x0, 0, pb); C3_Point(c, k + 1, x1, 0, pc); C3_Point(c, k + 1, x1, C3_TWINSILL, pd);
        q = C3_TWINSILL / C3_TOP; uv[2] = (float)q; uv[4] = (float)q;
        C3_RockQuad2(c, pa, pb, pc, pd, col0, rock, uv);
        for (e = 0; e < 2; e++) {   /* the jambs */
            int kk = k + e; const double *tu = e ? u1 : u0, *th = e ? h1 : h0, *cu = e ? a1 : a0, *ch = e ? b1 : b0;
            if (C3_TunnelWin(c, e ? k + 1 : k - 1)) continue;
            C3_Point(c, kk, lu[e], lh[e], pa); C3_Point(c, kk, cu[4], ch[4], pb); C3_Point(c, kk, cu[5], ch[5], pc); C3_Point(c, kk, tu[5], th[5], pd);
            uv[0] = (float)(lu[e] / C3_TOP); uv[1] = (float)(-lh[e] / C3_TOP); uv[2] = (float)(cu[4] / C3_TOP); uv[3] = (float)(-ch[4] / C3_TOP);
            uv[4] = (float)(cu[5] / C3_TOP); uv[5] = (float)(-ch[5] / C3_TOP); uv[6] = (float)(tu[5] / C3_TOP); uv[7] = (float)(-th[5] / C3_TOP);
            C3_RockQuad2(c, pa, pb, pc, pd, 0xffffffffu, wt, uv);
            C3_Point(c, kk, tu[5], th[5], pa); C3_Point(c, kk, cu[5], ch[5], pb); C3_Point(c, kk, cu[5], C3_TWINSILL, pc); C3_Point(c, kk, tu[5], C3_TWINSILL, pd);
            uv[0] = (float)(tu[5] / C3_TOP); uv[1] = (float)(-th[5] / C3_TOP); uv[2] = (float)(cu[5] / C3_TOP); uv[3] = (float)(-ch[5] / C3_TOP);
            uv[4] = (float)(cu[5] / C3_TOP); uv[5] = (float)(-C3_TWINSILL / C3_TOP); uv[6] = (float)(tu[5] / C3_TOP); uv[7] = (float)(-C3_TWINSILL / C3_TOP);
            C3_RockQuad2(c, pa, pb, pc, pd, 0xffffffffu, wt, uv); } }
    for (i = 0; i < 2; i++) {   /* the footpaths (rr_EdgeStripDraw): from the road edge to the tube wall at the shoulder height, its curb face at the road edge */
        double e0 = (i ? s0->edgeR : s0->edgeL) + o0, e1 = (i ? s1->edgeR : s1->edgeL) + o1, w0 = (i ? s0->outerR : s0->outerL) + o0, w1 = (i ? s1->outerR : s1->outerL) + o1;
        double g0 = s0->shoulderH[i], g1 = s1->shoulderH[i];
        int tp = C3_Shoulder(ra, s0, k, h, 1), tc = C3_Shoulder(ra, s0, k, h, 2); float pa[3], pb[3], pc[3], pd[3], uv[8];
        if (g0 <= 0 && g1 <= 0) continue;
        C3_Point(c, k, e0, g0, pa); C3_Point(c, k, w0, g0, pb); C3_Point(c, k + 1, w1, g1, pc); C3_Point(c, k + 1, e1, g1, pd);
        uv[0] = 0; uv[1] = 0; uv[2] = 1; uv[3] = 0; uv[4] = 1; uv[5] = 1; uv[6] = 0; uv[7] = 1;
        C3_QuadT(c, pa, pb, pc, pd, tp >= 0 ? 0xffffffffu : C3_Colour(M_WALK, 0, k), tp, uv);
        C3_Point(c, k, e0, 0, pa); C3_Point(c, k, e0, g0, pb); C3_Point(c, k + 1, e1, g1, pc); C3_Point(c, k + 1, e1, 0, pd);
        uv[0] = 1; uv[1] = 0; uv[2] = 0; uv[3] = 0; uv[4] = 0; uv[5] = 1; uv[6] = 1; uv[7] = 1;   /* (LIP, 64 x 16: u across the curb's height, top 0; v along, one copy per segment) */
        C3_QuadT(c, pa, pb, pc, pd, tc >= 0 ? 0xffffffffu : C3_Colour(M_CURB, 0, k), tc, uv);
    }
    for (end = 0; end < 2; end++) {   /* the portals: at the first piece (the one before is no tunnel) and at the last (the one after the next is none) */
        int kk = k + end, nb = end ? k + 2 : k - 1; const RoadSection *sn; const double *ou = end ? a1 : a0, *oh = end ? b1 : b0, *iu = end ? u1 : u0, *ih = end ? h1 : h0;
        if (nb < 0 || nb >= c->n) continue;
        sn = h && c->piece[nb].layout == 2 ? &c->piece[nb].halfB : &c->piece[nb].halfA;
        if (sn->kind == SEC_WALL_SPLIT) continue;
        double fu[7], fh[7], cu = (iu[0] + iu[6]) * 0.5;
        for (i = 0; i < 7; i++) {   /* the frame round the opening: the tube's outline pushed C3_TUNNEL_FRAME outwards from its middle (the feet only sideways) */
            double dx = iu[i] - cu, dy = ih[i] - 256, l = sqrt(dx * dx + dy * dy);
            if (i == 0 || i == 6) { fu[i] = iu[i] + (dx < 0 ? -C3_TUNNEL_FRAME : C3_TUNNEL_FRAME); fh[i] = 0; }
            else { fu[i] = iu[i] + (l > 0 ? dx / l : 0) * C3_TUNNEL_FRAME; fh[i] = ih[i] + (l > 0 ? dy / l : 1) * C3_TUNNEL_FRAME; }
        }
        {   int lip = C3_Shoulder(ra, s0, k, h, 2); unsigned lc = lip >= 0 ? 0xffffffffu : C3_Colour(M_CURB, 0, k);
            for (i = 0; i < 6; i++) {   /* point i .. i + 1 of the tube against the frame's: the frame (LIP: u across the band from the outside in, v along each side once -
                                           the ceiling's two halves share one copy); of the frame against the outline's: the rock face (the cliff texture as the cover) */
                float pa[3], pb[3], pc[3], pd[3], uv[8], v0 = i == 3 ? 0.5f : 0.0f, v1 = i == 2 ? 0.5f : 1.0f;
                C3_Point(c, kk, iu[i], ih[i], pa); C3_Point(c, kk, iu[i + 1], ih[i + 1], pb); C3_Point(c, kk, fu[i + 1], fh[i + 1], pc); C3_Point(c, kk, fu[i], fh[i], pd);
                uv[0] = 1; uv[1] = v0; uv[2] = 1; uv[3] = v1; uv[4] = 0; uv[5] = v1; uv[6] = 0; uv[7] = v0;
                C3_QuadT(c, pa, pb, pc, pd, lc, lip, uv);
                if (nat) continue;
                C3_Point(c, kk, fu[i], fh[i], pa); C3_Point(c, kk, fu[i + 1], fh[i + 1], pb); C3_Point(c, kk, ou[i + 1], oh[i + 1], pc); C3_Point(c, kk, ou[i], oh[i], pd);
                uv[0] = (float)(fu[i] / C3_TOP); uv[1] = (float)(-fh[i] / C3_TOP); uv[2] = (float)(fu[i + 1] / C3_TOP); uv[3] = (float)(-fh[i + 1] / C3_TOP);
                uv[4] = (float)(ou[i + 1] / C3_TOP); uv[5] = (float)(-oh[i + 1] / C3_TOP); uv[6] = (float)(ou[i] / C3_TOP); uv[7] = (float)(-oh[i] / C3_TOP);
                C3_QuadT(c, pa, pb, pc, pd, col0, rock, uv);
            }
            if (nat) C3_PortalRock(c, kk, end, fu, fh, ou, oh, ra, ncol, ntex);
            {   /* a wall across the cliff at the opening (user, 2026-12-04, Pacific Highway 383: "just put a wall from the tunnel entrance all the way to p4 ... from the verge
                   to p4"): in the portal's plane, from the frame's foot on the verge out to the row's outermost point (P4), from road level up to the cliff's height over the
                   tube (or the ground, where that is higher) - it closes the gap between the cliff beside the road and the tunnel's mountain, seen from either side */
                const C3Row *rw = end ? r1 : r0; double wu[6], wt[6], topW = oh[1] > oh[3] ? oh[1] : oh[3]; int n = 0, j;
                wu[n] = fu[0]; wt[n] = topW; n++;
                for (j = 3; j >= 0; j--) if (rw->u[j] < wu[n - 1] - 1) { wu[n] = rw->u[j]; wt[n] = rw->h[j] > topW ? rw->h[j] : topW; n++; }
                for (j = 0; j + 1 < n; j++) {
                    float pa[3], pb[3], pc[3], pd[3], uv[8], ub[8];
                    C3_Point(c, kk, wu[j], 0, pa); C3_Point(c, kk, wu[j + 1], 0, pb); C3_Point(c, kk, wu[j + 1], wt[j + 1], pc); C3_Point(c, kk, wu[j], wt[j], pd);
                    uv[0] = (float)(wu[j] / C3_TOP); uv[1] = 0; uv[2] = (float)(wu[j + 1] / C3_TOP); uv[3] = 0;
                    uv[4] = (float)(wu[j + 1] / C3_TOP); uv[5] = (float)(-wt[j + 1] / C3_TOP); uv[6] = (float)(wu[j] / C3_TOP); uv[7] = (float)(-wt[j] / C3_TOP);
                    ub[0] = uv[6]; ub[1] = uv[7]; ub[2] = uv[4]; ub[3] = uv[5]; ub[4] = uv[2]; ub[5] = uv[3]; ub[6] = uv[0]; ub[7] = uv[1];
                    if (nat) { const float *P[6]; int v, x; static const int O[6] = { 0, 1, 2, 0, 2, 3 }; for (v = 0; v < 6; v++) { x = O[v]; P[v] = x == 0 ? pa : x == 1 ? pb : x == 2 ? pc : pd; C3_PtPush(c, P[v], 64 + uv[x * 2] * C3_TOP / C3_CKTILE, uv[x * 2 + 1] * C3_TOP / C3_CKTILE, 0.6, ncol, ntex); } }
                    else { C3_QuadT(c, pa, pb, pc, pd, col0, rock, uv); C3_QuadT(c, pd, pc, pb, pa, col0, rock, ub); }   /* (both faces) */
                }
            }
            {   const RoadSection *se = end ? s1 : s0; double oe = end ? o1 : o0;   /* the footpaths' ends: a step at the opening (LIP, u across the path, v down) */
                for (i = 0; i < 2; i++) {
                    double e = (i ? se->edgeR : se->edgeL) + oe, w = (i ? se->outerR : se->outerL) + oe, g = se->shoulderH[i];
                    float pa[3], pb[3], pc[3], pd[3], uv[8];
                    if (g <= 0) continue;
                    C3_Point(c, kk, e, g, pa); C3_Point(c, kk, w, g, pb); C3_Point(c, kk, w, 0, pc); C3_Point(c, kk, e, 0, pd);
                    uv[0] = 0; uv[1] = 0; uv[2] = 1; uv[3] = 0; uv[4] = 1; uv[5] = 1; uv[6] = 0; uv[7] = 1;
                    C3_QuadT(c, pa, pb, pc, pd, lc, lip, uv);
                }
            }
        }
    }
}

static void (*C3_progress)(int done, int all);   /* while the whole course is built (C3_Build): every 32 pieces, how far (the loading screen; NULL = none) */
/* road signs (user notes 2026-11-27: "When a road fork is coming up we need to warn with signs ... put road signs for all large turns and the type of turn"; "massive dips of
   hills up and down with signs that mention it"): on a course of the Course Editor's (its extras) in the game, worked out from the road itself - C3_SIGND pieces before a fork,
   a turn of 30 degrees or more (sharp: 75 or more, or tight), an S-bend (a turn and its opposite one after the other), a crest or a dip of C3_SIGNHY or more, a steep climb.  On
   the right verge facing the traffic: a yellow diamond (ground_art.h C3G_SignFace) on a post; the post solid */
#define C3_SIGND 34
#define C3_SIGNHY 1100.0
static double C3_SgTurn(const C3Course *c, const C3Frame *F, int j) { double d = F[j + 1].heading - F[j].heading; while (d > 3.14159265) d -= 6.2831853; while (d < -3.14159265) d += 6.2831853; return d; }
static int C3_SgRun(const C3Course *c, const C3Frame *F, int j, int lim, double *tot, double *mx)   /* the turn starting at j: its pieces, *tot its heading change (signed), *mx its tightest */
{   double T = 0.6 * 0.01745, d0 = C3_SgTurn(c, F, j); int e = j; *tot = 0; *mx = 0;
    if (fabs(d0) < T) return 0;
    while (e < lim) { double d = C3_SgTurn(c, F, e); if (fabs(d) < T * 0.5 || (d > 0) != (d0 > 0)) break; *tot += d; if (fabs(d) > *mx) *mx = fabs(d); e++; }
    return e - j; }
static int C3_SgBetween(const C3Course *c, const C3Frame *F, int k, int j, int right)   /* a turn the other way (10 degrees or more) between the sign at k and its turn at j: 1 - the sign would
                                                                                      contradict the road (user note 2026-12-14 Pacific Highway 4748 "why is there a left turn here shouldnt this be
                                                                                      a right turn?": the early sign of the left at 4812 stood before the right-hander 4752 .. 4808) */
{   int q; double run = 0;
    for (q = k; q < j && q + 1 < c->n; q++) { double d = C3_SgTurn(c, F, q);
        if ((d > 0) != (right != 0) && fabs(d) >= 0.3 * 0.01745) { run += fabs(d); if (run >= 10 * 0.01745) return 1; }   /* (10: 3274's curve left stood in a right-hander of 15) */ else if (fabs(d) >= 0.3 * 0.01745) run = 0; }
    return 0; }
static int C3_SignAt(const C3Course *c, int k, int h)   /* the sign piece k of half h stands for (C3_SG_*), -1 none */
{   const C3Frame *F = h ? c->frameB : c->frame; int j = k + C3_SIGND, n, i, lim = c->n - 1; double tot, mx;
    if (!F || j + 60 >= c->n || k < 8 || c->piece[k].layout != (h ? 2 : c->piece[k].layout)) return -1;
    if (!h && c->piece[j].layout == 2 && c->piece[j - 1].layout != 2 && c->piece[k].layout != 2) return C3_SG_FORK;
    for (i = 0; i <= C3_SIGND + 8; i++) if (h != (c->piece[k + i].layout == 2) && (h || c->piece[k + i].layout == 2)) return -1;   /* (half B: only where its own road runs; A: not over a split) */
    if ((n = C3_SgRun(c, F, j, lim, &tot, &mx)) > 0 && (fabs(C3_SgTurn(c, F, j - 1)) < 0.6 * 0.01745 || (C3_SgTurn(c, F, j - 1) > 0) != (tot > 0))) {   /* (a turn starts at j) */
        double pt, pm; int back = 0, b;   /* (the second half of an S-bend: its sign was the first's) */
        (void)pt; (void)pm; for (b = j - 1; b >= j - 3 && b > 1; b--) { double db = C3_SgTurn(c, F, b); if (fabs(db) >= 0.6 * 0.01745 * 0.5 && (db > 0) != (tot > 0)) { back = 1; break; } }   /* (an opposite turn running straight into this one: an S-bend's second half - its sign was the first's; S-bends 5 .. 10 pieces apart each their own) */
        if (!back && fabs(tot) >= 15 * 0.01745 && !C3_SgBetween(c, F, k, j, tot > 0)) {   /* (every turn of 15 degrees or more: user, 2026-11-30 "all turns need a street sign" - was 30;
                                                                                       none past a turn the other way: C3_SgBetween) */
            double t2, m2; int e = j + n, q, s2 = 0;
            for (q = e; q < e + 14 && q + 1 < lim; q++) { int n2 = C3_SgRun(c, F, q, lim, &t2, &m2); if (n2 > 0) { if ((t2 > 0) != (tot > 0) && fabs(t2) >= 15 * 0.01745) s2 = 1; break; } }
            if (s2) return tot > 0 ? C3_SG_SRL : C3_SG_SLR;
            if (fabs(tot) >= 75 * 0.01745 || mx >= 3.0 * 0.01745) return tot > 0 ? C3_SG_SHARPR : C3_SG_SHARPL;
            return tot > 0 ? C3_SG_CURVER : C3_SG_CURVEL; } }
    {   int jc = k + 26, a;   /* a crest / a dip: piece jc the highest (lowest) for 30 either way, C3_SIGNHY above (below) both ends */
        double y = F[jc].y, ymin = 1e30, ymax = -1e30, ya = F[jc - 30].y, yb = F[jc + 30].y;
        for (a = jc - 30; a <= jc + 30; a++) { if (F[a].y < ymin) ymin = F[a].y; if (F[a].y > ymax) ymax = F[a].y; }
        if (y >= ymax && F[jc + 1].y < y && y - ya >= C3_SIGNHY && y - yb >= C3_SIGNHY) return C3_SG_CREST;
        if (y <= ymin && F[jc + 1].y > y && ya - y >= C3_SIGNHY && yb - y >= C3_SIGNHY) return C3_SG_DIP; }
    if (F[j + 20].y - F[j].y > 0.12 * 20 * c->L && F[j].y - F[j - 10].y < 0.06 * 10 * c->L) return C3_SG_HILL;   /* (a climb of 12 % or more ahead) */
    return -1; }
/* the valley below a mountain road's drop (user, 2026-11-30: "massive large open spaces on the left ... they should fill with water at the start of the mountain but then move onto
   tall trees and then start to put heavy fog and clouds on the cliff so you cant see down it the cliff face put something there"): on the Sierra (track 2), the game only, on a
   side whose far point lies C3_DROPMIN or more below the road, by what is painted past its P2 - WATER: a lake on out at that level; REDWOOD / FOREST: the forest floor on out,
   giant redwoods rising from it near the face; SNOW / SCREE: the floor, and three banks of cloud between it and the road (C3C_CLOUD, cut out), the top one just under the edge.
   Each reaches C3_DROPOUT out - less where another stretch of the road passes there (it stops C3_DROPGAP short of it) */
#define C3_DROPMIN 700.0
#define C3_DROPOUT 30000.0
#define C3_DROPGAP 2500.0
static float *g_c3fpx; static int g_c3fpn; static const void *g_c3fpf;
static double C3_DropExtent(C3Course *c, int k, int side, double uf)   /* how far out from lateral uf the fill may reach on that side */
{   int j; double E = C3_DROPOUT, rx, rz, fx, fz, l; float p0[3], pr[3], pf[3];
    if (!c->frame || !c->fr) return 0;
    if (g_c3fpf != (const void *)c->frame || g_c3fpn != c->n) { float *q = (float *)realloc(g_c3fpx, sizeof(float) * 2 * (c->n + 1)); if (!q) return 0; g_c3fpx = q;
        for (j = 0; j < c->n; j++) { float o[3]; C3_PointF(c, c->frame, j, 0, 0, o); g_c3fpx[2 * j] = o[0]; g_c3fpx[2 * j + 1] = o[2]; } g_c3fpf = c->frame; g_c3fpn = c->n; }
    C3_PointF(c, c->fr, k, 0, 0, p0); C3_PointF(c, c->fr, k, side ? 1000 : -1000, 0, pr); C3_PointF(c, c->fr, k + 1, 0, 0, pf);
    rx = pr[0] - p0[0]; rz = pr[2] - p0[2]; l = sqrt(rx * rx + rz * rz); if (l <= 0) return 0; rx /= l; rz /= l;
    fx = pf[0] - p0[0]; fz = pf[2] - p0[2]; l = sqrt(fx * fx + fz * fz); if (l <= 0) return 0; fx /= l; fz /= l;
    uf = fabs(uf);
    for (j = 0; j < c->n; j += 2) { double dx, dz, lat, al; if (abs(j - k) < 60) continue;
        dx = g_c3fpx[2 * j] - p0[0]; dz = g_c3fpx[2 * j + 1] - p0[2]; lat = dx * rx + dz * rz; al = dx * fx + dz * fz;
        if (fabs(al) < 3000 && lat > 0 && lat < uf + E + C3_DROPGAP) { double e = lat - uf - C3_DROPGAP; if (e < E) E = e; } }
    return E > 0 ? E : 0; }
static void C3_DropQuad(C3Course *c, int k, int side, double ua0, double ub0, double ua1, double ub1, double y0, double y1, int tex, unsigned rgba, unsigned tint, double per, double ou)   /* a flat band ua .. ub
                                                                    (ub further out) at y0 / y1 (pieces k / k + 1), the picture every per units (shifted ou) */
{   float a[3], b[3], cc[3], d[3], uv[8]; double q0 = (fabs(ua0) + ou) / per, q1 = (fabs(ub0) + ou) / per, al = (double)k * c->L / per, al1 = al + c->L / per;
    if (side) { C3_Point(c, k, ua0, y0, a); C3_Point(c, k, ub0, y0, b); C3_Point(c, k + 1, ub1, y1, cc); C3_Point(c, k + 1, ua1, y1, d);
        uv[0] = (float)q0; uv[1] = (float)al; uv[2] = (float)q1; uv[3] = (float)al; uv[4] = (float)q1; uv[5] = (float)al1; uv[6] = (float)q0; uv[7] = (float)al1; }
    else { C3_Point(c, k, ub0, y0, a); C3_Point(c, k, ua0, y0, b); C3_Point(c, k + 1, ua1, y1, cc); C3_Point(c, k + 1, ub1, y1, d);
        uv[0] = (float)q1; uv[1] = (float)al; uv[2] = (float)q0; uv[3] = (float)al; uv[4] = (float)q0; uv[5] = (float)al1; uv[6] = (float)q1; uv[7] = (float)al1; }
    {   double fa = fmod(al, 64.0) - al; int i; for (i = 1; i < 8; i += 2) uv[i] += (float)fa; }   /* (v kept small) */
    C3_QuadTint(c, a, b, cc, d, rgba, tex, uv, tint); }
static void C3_DropFill(C3Course *c, int k, int h, const C3Row *r0, const C3Row *r1, const int *tex, const RxAssets *ra)
{   int side;
    {   static int off = -1; if (off < 0) off = getenv("RR_NODROPFILL") != NULL; if (off) return; }   /* (test switch RR_NODROPFILL=1) */
    if (g_c3GroundTrack != 2 || !ra || c->noGround || ra->nground <= 29) return;
    for (side = 0; side < 2; side++) {
        int i = side ? C3_NP - 1 : 0, t = tex[side ? C3_NP - 2 : 0], g = t >= ra->ground0 && t < ra->ground0 + ra->nground ? t - ra->ground0 : -1, kind;
        double sg = side ? 1 : -1, rd0 = r0->h[side ? 8 : 6], rd1 = r1->h[side ? 8 : 6], f0 = r0->h[i], f1 = r1->h[i], E;
        if (rd0 - f0 < C3_DROPMIN || rd1 - f1 < C3_DROPMIN || C3_InnerSide(c, k, h) == side) continue;
        kind = g == C3_GWATER ? 0 : g == 0 || g == C3_GFOREST ? 1 : g == 28 || g == 29 ? 2 : -1;
        if (kind < 0 || (E = C3_DropExtent(c, k, side, r0->u[i])) < 500) continue;
        if (kind == 0) { C3_DropQuad(c, k, side, r0->u[i], r0->u[i] + sg * E, r1->u[i], r1->u[i] + sg * E, f0, f1, ra->ground0 + C3_GWATER, 0xfd8a5a2au, 0xfdffffffu, 1600, 0); continue; }   /* (the lake: as painted water) */
        C3_DropQuad(c, k, side, r0->u[i], r0->u[i] + sg * E, r1->u[i], r1->u[i] + sg * E, f0, f1, t, 0xffffffffu, kind == 1 ? 0xffb0b0b0u : 0xffffffffu, 1600, 0);   /* (the floor) */
        if (kind == 1) { int tg = ra->groundTree[0] ? ra->groundTree[0] - 1 : -1; double w = E < 7000 ? E : 7000;   /* the redwoods: their tops above the road */
            if (tg >= 0) { const RxTex *tt = &ra->tex[tg]; C3_GroundTrees(c, k, r0->u[i] + sg * 150, r0->u[i] + sg * w, f0, f0, r1->u[i] + sg * 150, r1->u[i] + sg * w, f1, f1, tg, 0, tt->h > 0 ? (double)tt->w / tt->h : 0.25); } }
        else if (ra->ncab >= C3_NCABCODE) { int l; double ue0 = r0->u[side ? 10 : 4], ue1 = r1->u[side ? 10 : 4];   /* the cloud: from under the edge (P1's outer point) on out */
            for (l = 0; l < 3; l++) { double fr = l == 0 ? 0.35 : l == 1 ? 0.62 : 0.86, y0 = f0 + (rd0 - f0) * fr - 60, y1 = f1 + (rd1 - f1) * fr - 60;
                unsigned tn = l == 2 ? 0xfff4f4f4u : l == 1 ? 0xffdcdcdcu : 0xffc4c4c8u;
                C3_DropQuad(c, k, side, ue0, r0->u[i] + sg * E, ue1, r1->u[i] + sg * E, y0, y1, ra->cab0 + C3C_CLOUD, 0xffffffffu, tn, 2600 + 900 * l, 700.0 * l); } } } }
static void C3_SignBoard(C3Course *c, double kp, double u, double g, int kind, const RxAssets *ra, double hw, double y0, double y1)   /* a sign on its post at (kp, u), ground g: its face
                                                                    (C3C_SGN0 + kind) hw either side, y0 .. y1 above the ground, to the traffic coming up; its back grey; the post solid */
{   float A[3], B[3], CC[3], D[3]; static const float uv[8] = { 0, 1, 1, 1, 1, 0, 0, 0 };
    C3_PBox(c, kp + 6 / c->L, u, g - 20, 5, 5, y1 - 110, 0xff9a9a9au);   /* (the post: behind the face) */
    C3_Point(c, kp, u - hw, g + y0, A); C3_Point(c, kp, u + hw, g + y0, B); C3_Point(c, kp, u + hw, g + y1, CC); C3_Point(c, kp, u - hw, g + y1, D);
    C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ra->cab0 + C3C_SGN0 + kind, uv, C3_CUTV);
    C3_Point(c, kp + 3 / c->L, u - hw + 10, g + y0 + 10, A); C3_Point(c, kp + 3 / c->L, u + hw - 10, g + y0 + 10, B); C3_Point(c, kp + 3 / c->L, u + hw - 10, g + y1 - 10, CC); C3_Point(c, kp + 3 / c->L, u - hw + 10, g + y1 - 10, D);
    if (kind < C3_SG_CHEVL) { float m[4][3]; int i; for (i = 0; i < 3; i++) { m[0][i] = (A[i] + B[i]) * 0.5f; m[1][i] = (B[i] + CC[i]) * 0.5f; m[2][i] = (CC[i] + D[i]) * 0.5f; m[3][i] = (D[i] + A[i]) * 0.5f; }
        C3_Quad(c, m[3], m[2], m[1], m[0], 0xff8a8a8au); C3_Quad(c, m[0], m[1], m[2], m[3], 0xff8a8a8au); }   /* (its back: a grey diamond) */
    else { C3_Quad(c, D, CC, B, A, 0xff8a8a8au); C3_Quad(c, A, B, CC, D, 0xff8a8a8au); }   /* (a board's back: grey) */
    C3_Obst(c, kp + 6 / c->L, u, 16); }
/* things on the Sierra's road (user, 2026-11-30: "on the sierra nevada track can you put a few more obstacles and props on the track which are suitable for the theme. as the level
   increases they appear abit more"): the game only, carriageway A, single road, by the dice - in level 1's stretch about one piece in 70, level 2's 1 in 52, level 3's 1 in 40,
   level 4's 1 in 30, level 5's 1 in 22 (C3_LevelOf: the Course Editor's finish markers); not near the start, a finish, a fork, a junction or a bridge.  Each in a lane, short of
   the centre line: in the forest a fallen branch or a log section across the lane, a rock fall (a few rocks), road works (cones, a sawhorse); up in the rock and snow a rock fall,
   a snow drift, a fallen fir.  Solid (C3_Obst) - ridden into, the rider comes off */
static int g_c3lvN = -1, g_c3lvFin[6]; static const void *g_c3lvP;
static int C3_LevelOf(const C3Course *c, int k)   /* the level whose stretch piece k is in (1 .. 5; 0: no markers) */
{   int i;
    if (g_c3lvP != (const void *)c->piece || g_c3lvN != c->n) { int j; g_c3lvP = c->piece; g_c3lvN = c->n; for (i = 0; i < 6; i++) g_c3lvFin[i] = -1;
        for (j = 0; j < c->n; j++) { const RoadSection *q = &c->piece[j].halfA; if (q->kindArg[0] == 7 && q->kindArg[1] >= 1 && q->kindArg[1] <= 5 && g_c3lvFin[q->kindArg[1]] < 0) g_c3lvFin[q->kindArg[1]] = j; } }
    if (g_c3lvFin[1] < 0) return 0;
    for (i = 1; i <= 5; i++) if (g_c3lvFin[i] >= 0 && k <= g_c3lvFin[i]) return i;
    return 5; }
static int C3_NearFinish(const C3Course *c, int k, int d) { int i; (void)C3_LevelOf(c, k); for (i = 1; i <= 5; i++) if (g_c3lvFin[i] >= 0 && abs(k - g_c3lvFin[i]) < d) return 1; return abs(k - c->start) < d + 30; }
static unsigned C3_ObstRoll(int k) { unsigned r = (unsigned)k * 2654435761u ^ 0x7f4a7c15u; r ^= r >> 15; r *= 2246822519u; r ^= r >> 13; return r; }
static int C3_ObstDue(const C3Course *c, int k)   /* the dice say piece k (no two within 12 pieces: the dice alone bunched them) */
{   static const int every[6] = { 0, 70, 52, 40, 30, 22 }; int lv = C3_LevelOf(c, k), j;
    if (lv <= 0 || C3_ObstRoll(k) % (unsigned)every[lv]) return 0;
    for (j = k - 12; j < k; j++) { int l2 = C3_LevelOf(c, j); if (l2 > 0 && !(C3_ObstRoll(j) % (unsigned)every[l2])) return 0; }
    return 1; }
static void C3_RoadObstacles(C3Course *c, int k, int h, const RoadSection *s0, const RxAssets *ra)
{   unsigned r = C3_ObstRoll(k); int lv, kind, j, sd; double pp, x, lane, e0, e1;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOROADOBST") != NULL; if (off) return; }   /* (test switch RR_NOROADOBST=1) */
    if (g_c3GroundTrack != 2 || h || !ra || !ra->ext || k < 14 || k + 14 >= c->n || (lv = C3_LevelOf(c, k)) <= 0) return;
    {   static int tk = -2; if (tk == -2) { const char *e = getenv("RR_OBSTTEST"); tk = e ? atoi(e) : -1; }   /* (test switch RR_OBSTTEST=<kind 1..4>: one of that kind every 8 pieces; with RR_OBSTPOLE=1 a tall red pole marks each) */
        if (tk >= 0 ? (k % 8) != 0 : !C3_ObstDue(c, k)) return; }
    for (j = k - 12; j <= k + 12; j++) if (c->piece[j].layout == 2) return;
    if (C3_NearFinish(c, k, 25) || s0->kind != SEC_PROFILE) return;
    for (sd = 0; sd < 2; sd++) if ((C3_SideCells(ra, s0, k, 0, sd, C3_GBRIDGE) & 1) || C3_SideCells(ra, s0, k, 0, sd, C3_GSIDEST) || C3_SideCells(ra, s0, k, 0, sd, C3_GTLIGHTS) || C3_SideCells(ra, s0, k, 0, sd, C3_GSTOP)) return;
    sd = (r >> 9) & 1;   /* its side of the road - and in the outer part of that side's outer lane, by the edge (user, 2026-12-01 "why is there tree stumps on the middle of the road
                            seems unfair": they stood anywhere across the lane, the middle of the road too) - most of the road stays clear */
    e0 = sd ? s0->laneEdgeR - 300.0 : s0->laneEdgeL + 120.0; e1 = sd ? s0->laneEdgeR - 120.0 : s0->laneEdgeL + 300.0;
    {   double cm = (s0->laneEdgeL + s0->laneEdgeR) * 0.5;   /* (the centre line: half way between the lane edges - on the Sierra's pieces they run 0 .. 1000, not about 0, so the
                                                                 old "right of 0" spread them from 140 to 890, over the centre line, and never on the left) */
        if ((sd ? e0 < cm + 140 : e1 > cm - 140) || e1 - e0 < 100) return; }
    lane = e0 + (e1 - e0) * ((r >> 11) % 1000) / 1000.0; x = lane; pp = k + 0.25 + 0.5 * ((r >> 21) % 100) / 100.0;
    kind = (int)((r >> 4) % 100);
    if (lv <= 2) kind = kind < 60 ? 1 : kind < 82 ? 2 : 3;   /* (the forest: logs, a rock, road works) */
    else if (lv == 3) kind = kind < 40 ? 1 : kind < 72 ? 2 : 4;   /* (the treeline: logs, a rock, a drift) */
    else kind = kind < 30 ? 1 : kind < 62 ? 2 : 4;   /* (rock and snow: logs, a rock, drifts) */
    {   const char *e = getenv("RR_OBSTTEST"); if (e) { kind = atoi(e); if (getenv("RR_OBSTPOLE")) C3_PBox(c, pp, x, 0, 20, 20, 3000, 0xff0000ffu); } }
    if (getenv("RR_ROADOBSTLOG")) LOG("road obstacle %d at piece %.2f x %.0f (level %d, lanes %.0f .. %.0f, course %p n %d nv %d)", kind, pp, x, lv, (double)s0->laneEdgeL, (double)s0->laneEdgeR, (void *)c, c->n, c->nv);   /* (test switch RR_ROADOBSTLOG=1) */
    g_c3ObstOnRoad = 1;   /* (solid in the lanes: C3_Obst) */
    if (kind == 1 && ra->ncab < C3_NCABCODE) { g_c3ObstOnRoad = 0; return; }
    if (kind == 1 && C3_TimberOn(ra)) {   /* logs: a load come off a truck - nine of them, 4 + 3 + 2, lying askew to the road; as big as the picture below was, solid in the same places */
        double W = 170 + (r >> 15) % 40, rr = W * 0.078, an = ((r >> 19) & 1 ? 0.60 : -0.60), ln = W * 0.72, ca = cos(an), sa = sin(an); int row, i, m = 0;
        for (row = 0; row < 3; row++) for (i = 0; i < 4 - row; i++, m++) { unsigned tq = (r + (unsigned)m * 977u) * 2246822519u; double A[3], B[3], of = (i - (3 - row) * 0.5) * 2.08 * rr, j1 = ((int)((tq >> 8) % 100) - 50) / 100.0, tw = ((int)((tq >> 16) % 100) - 50) / 100.0 * 0.10, c2 = cos(an + tw), s2 = sin(an + tw), sl = j1 * ln * 0.22;
            double cx = x + of * ca + sl * sa, cp = pp + (sl * ca - of * sa) / c->L, h = rr * (0.96 + row * 1.76), l2 = ln * (0.42 + 0.10 * ((tq >> 24) & 255) / 255.0);
            A[0] = cp - l2 * c2 / c->L; A[1] = cx - l2 * s2; B[0] = cp + l2 * c2 / c->L; B[1] = cx + l2 * s2; A[2] = B[2] = h; C3_TimberLog(c, ra, A, B, rr, tq, 9, 3, 0); }
        C3_Obst(c, pp, x - W * 0.25, 42); C3_Obst(c, pp, x + W * 0.25, 42); }
    else if (kind == 1) {   /* logs: the game's own log pile picture (C3C_RLOG - the Napa Valley's LOGS, user 2026-12-01 "the logs on the road, can you convert them into sprites please or
                          use sprites existing if they exist"; it was a box of bark - a branch, a log section, a fallen fir), about 190 wide, 70 high */
        const RxTex *tx; double W = 170 + (r >> 15) % 40; float un;
        if (ra->ncab < C3_NCABCODE) return;
        tx = &ra->tex[ra->cab0 + C3C_RLOG]; un = (float)(W / (tx->w > 0 ? tx->w : 1));
        C3_Billboard(c, pp, x, -2, ra->cab0 + C3C_RLOG, tx->w / 2, tx->h, un, (int)((r >> 19) & 1), ra);
        C3_Obst(c, pp, x - W * 0.25, 42); C3_Obst(c, pp, x + W * 0.25, 42); }
    else if (kind == 2) {   /* a fallen rock: one, 26 .. 36 round, a few pebbles by it (user, 2026-12-01 "only do one large boulder please, and reduce the size of them please they are
                               taking up way too much space on the road" - there were 3 .. 5, the first 45 .. 65) */
        int q, nq = 2 + (int)((r >> 17) % 3); double rr = 26 + (r >> 9) % 11;
        C3_Rock(c, pp, x, -6, rr, r, 0xff9098a0u, ra->rockTex); C3_Obst(c, pp, x, rr * 0.9);
        for (q = 0; q < nq; q++) { unsigned tq = r * (unsigned)(q + 7) * 2246822519u; double rp = 7 + (tq >> 9) % 7, dx = ((int)((tq >> 14) % 120) - 60), dp = ((int)((tq >> 22) % 100) - 50) / c->L;
            C3_Rock(c, pp + dp, x + dx, -3, rp, tq, 0xff9098a0u, ra->rockTex); } }
    else if (kind == 3) {   /* road works: three cones in a row, a sawhorse */
        int q; for (q = 0; q < 3; q++) { double cp = pp + (q - 1) * 120 / c->L; C3_PBox(c, cp, x, -2, 14, 14, 6, 0xff1e1e1eu); C3_PBox(c, cp, x, 4, 9, 9, 22, 0xff1a6cf0u); C3_PBox(c, cp, x, 26, 6.5, 6.5, 10, 0xfff0f0f0u); C3_PBox(c, cp, x, 36, 4, 4, 14, 0xff1a6cf0u); C3_Obst(c, cp, x, 16); }
        C3_PBox(c, pp + 200 / c->L, x - 32, -2, 3, 3, 70, 0xff4a6a8au); C3_PBox(c, pp + 200 / c->L, x + 32, -2, 3, 3, 70, 0xff4a6a8au); C3_PBox(c, pp + 200 / c->L, x, 58, 4, 42, 14, 0xff1a8cf0u);
        C3_Obst(c, pp + 200 / c->L, x, 40); }
    else {   /* a snow drift: a low white heap by the edge, a lump (smaller: was 70 .. 100 round) */
        C3_Rock(c, pp, x, -24, 44 + (r >> 15) % 16, r, 0xfff4f2f0u, -1); C3_Rock(c, pp + 50 / c->L, x + (sd ? 36 : -36), -16, 24, r >> 3, 0xfff8f6f4u, -1); C3_Obst(c, pp, x, 42); }
    g_c3ObstOnRoad = 0; }
static int C3_SignByBld(const C3Course *c, const RxAssets *ra, int k, int h, int side)   /* buildings on that verge within 3 pieces: no sign there - in town they stood in front of the
                                                                                     shops (note 2026-12-15 Peninsula 305 "maybe just remove the signs in this section please they are clearly in the way of the buildings") */
{   int j; if (!ra || getenv("RR_OLDSIGNBLD")) return 0;
    for (j = k - 3; j <= k + 3; j++) if (j >= 0 && j < c->n && C3_SideBld(ra, h && c->piece[j].layout == 2 ? &c->piece[j].halfB : &c->piece[j].halfA, j, h, side)) return 1;
    return 0; }
static int C3_SignShown(const C3Course *c, int k, int h)   /* the warning sign that stands at piece k (C3_RoadSigns below), else -1: one a feature, no two within 12 pieces
                                                    (user, 2026-12-01 "theres too many signs and they seem to overlap eachother. please space them away from eachother" - was 6) */
{   int kind, d; if (k < 0 || k >= c->n || (kind = C3_SignAt(c, k, h)) < 0) return -1;
    for (d = 1; d <= 12; d++) { int o = C3_SignAt(c, k - d, h); if (o >= 0) return -1; }
    return kind; }
/* where a sign of half-width *hw stands on verge side of piece k: 230 out from the lane edge - but beside a street's footpath (SEC_OPEN: the shop fronts at its outer
   edge, 250 out in the City) its board stays 15 short of the fronts, narrowed to fit the footpath (down to 4/5), any more hanging over the kerb (user, 2026-12-05 "in the
   city make sure none of the signs are obscured by buildings": at 230 out the City's boards stood 100 into the buildings) */
static double C3_SignU(const RxAssets *ra, const RoadSection *s0, int k, int h, int side, double *hw)
{   double e = side ? s0->laneEdgeR : s0->laneEdgeL, sg = side ? 1 : -1, u = e + sg * 230, o, room, w;
    if (C3_SideKind(ra, s0, k, h, side) != SEC_OPEN) return u;
    o = side ? s0->outerR : s0->outerL; room = (o - e) * sg - 25;
    w = room * 0.5 < *hw ? (room * 0.5 > *hw * 0.8 ? room * 0.5 : *hw * 0.8) : *hw; *hw = w;
    if ((o - sg * (15 + w) - u) * sg < 0) u = o - sg * (15 + w);
    return u; }
/* extreme turns (user 2026-12-13 "make sure all really extreme turns have safety guard rails and turn signs please warning the riders before they hit"): a turn of 75 degrees
   or more, or tighter than 3 degrees a piece - C3_EXTREME */
#define C3_SIGNEARLY 62   /* (the extra warning: this far before such a turn, on top of the one C3_SIGND before) */
static int C3_Extreme(const C3Course *c, const C3Frame *F, int j, int *right)   /* a turn starting at j extreme: 1 (*right its way), else 0 */
{   double tot, mx; int n;
    if (!F || j < 2 || j + 2 >= c->n - 1) return 0;
    if (fabs(C3_SgTurn(c, F, j - 1)) >= 0.6 * 0.01745 && (C3_SgTurn(c, F, j - 1) > 0) == (C3_SgTurn(c, F, j) > 0)) return 0;   /* (not where it starts) */
    if ((n = C3_SgRun(c, F, j, c->n - 1, &tot, &mx)) <= 0) return 0;
    *right = tot > 0; return fabs(tot) >= 75 * 0.01745 || mx >= 3.0 * 0.01745; }
static int C3_SignEarly(const C3Course *c, int k, int h)   /* an early sign at k: an extreme turn starts C3_SIGNEARLY on, and no other sign within 12 pieces - its kind, else -1 */
{   const C3Frame *F = h ? c->frameB : c->frame; int j = k + C3_SIGNEARLY, i, rt;
    if (!F || k < 8 || j + 60 >= c->n || getenv("RR_NOEARLYSIGN")) return -1;
    for (i = 0; i <= C3_SIGNEARLY; i++) if ((c->piece[k + i].layout == 2) != (h != 0)) return -1;
    if (!C3_Extreme(c, F, j, &rt) || C3_SgBetween(c, F, k, j, rt)) return -1;   /* (not past a turn the other way: C3_SgBetween) */
    for (i = k - 12; i <= k + 12; i++) if (i != k && i >= 0 && i + 1 < c->n && C3_SignAt(c, i, h) >= 0) return -1;
    return rt ? C3_SG_SHARPR : C3_SG_SHARPL; }
/* guard rails round the outside of extreme turns (as above): from 3 pieces before the turn to 3 after it, on the outside verge's edge, where the side is open ground or a drop -
   not a rising cliff, buildings, a rail of the track's own, a fork, a waterfall's bridge; the game only (test switch RR_NOTURNRAILS=1) */
static int C3_RailTurn(const C3Course *c, const C3Frame *F, int j, int *right)   /* a turn starting at j that gets guard rails: an extreme one, or 40 degrees or more with a step of
                                                                                   2 or more a piece (user 2026-12-13: fork 2's road A, its bends eased, still railed) */
{   double tot, mx;
    if (C3_Extreme(c, F, j, right)) return 1;
    if (!F || j < 2 || j + 2 >= c->n - 1) return 0;
    if (fabs(C3_SgTurn(c, F, j - 1)) >= 0.6 * 0.01745 && (C3_SgTurn(c, F, j - 1) > 0) == (C3_SgTurn(c, F, j) > 0)) return 0;
    if (C3_SgRun(c, F, j, c->n - 1, &tot, &mx) <= 0) return 0;
    *right = tot > 0; return fabs(tot) >= 40 * 0.01745 && mx >= 2.0 * 0.01745; }
static int C3_TurnSide(const C3Course *c, const C3Frame *F, int k)   /* piece k in or near a railed turn (C3_RailTurn): 0 / 1 its outside (left / right), -1 none */
{   int j, rt;
    for (j = k + 3; j >= k - 60 && j > 1; j--) if (C3_RailTurn(c, F, j, &rt)) { double tot, mx; int n = C3_SgRun(c, F, j, c->n - 1, &tot, &mx); if (k <= j + n + 3) return rt ? 0 : 1; break; }
    return -1; }
static int C3_SierraRailOn(const C3Course *c, const RxAssets *ra, int k, int h, int side)   /* a rail along the Sierra's slim shoulder: not by the lake (its wooden railing), nor in front of houses, nor on a fork's inner side */
{   const RoadSection *s = h ? &c->piece[k].halfB : &c->piece[k].halfA;
    return k > 0 && k + 1 < c->n && C3_SierraSlim(ra, s, k, h, side) >= C3_SWSLIM * 0.99 && !C3_SideCells(ra, s, k, h, side, C3_GWATER) && !C3_RailByHouses(c, ra, k, h, side) && c->piece[k].layout != 2
        && !(s->kindArg[0] == 5 && (s->kindArg[3] & (1 << side))); }
static void C3_SierraRails(C3Course *c, int k, int h, const RoadSection *s0, double o0, const RoadSection *s1, double o1, RxAssets *ra)   /* a galvanised rail at the slim shoulder's outer edge; it holds the
                                                                     player as every guard rail (c->sw: RR_CliffLimits) */
{   int side; C3Row r0, r1; if (g_c3GroundTrack != 2 || !ra || h || k + 1 >= c->n) return;
    for (side = 0; side < 2; side++) { int o = side ? 10 : 4; double sg = side ? 1 : -1, x0, x1; float *e;
        if (!C3_SierraRailOn(c, ra, k, h, side)) continue;
        C3_SectionAt(ra, s0, k, h, o0, &r0); C3_SectionAt(ra, s1, k + 1, h, o1, &r1); x0 = r0.u[o] - sg * 22; x1 = r1.u[o] - sg * 22;
        C3_GuardRail(c, k, x0, x1, side);
        e = c->sw[k][side]; if (!c->obH && C3_ObRoom(c) && ((e[0] == 0 && e[1] == 0) || fabs(x0) < fabs(e[0]))) { e[0] = (float)(x0 - sg * 28); e[1] = (float)(x1 - sg * 28); } } }
static void C3_TurnRails(C3Course *c, int k, int h, const RoadSection *s0, double o0, const RoadSection *s1, double o1, RxAssets *ra)
{   const C3Frame *F = h ? c->frameB : c->frame; int side, sk;
    if (!F || !ra || (c->piece[k].layout == 2 && h) || k + 1 >= c->n || getenv("RR_NOTURNRAILS")) return;
    if (g_c3GroundTrack == 1) return;   /* (none in The City - user note 2026-12-14 at 596 "there isnt supposed to be at all in the city map") */
    if ((side = C3_TurnSide(c, F, k)) < 0) return;
    if (c->piece[k].layout == 2 && C3_InnerSide(c, k, h) == side && c->frameB) {   /* (the side facing B: only where B is far off - not between the two roads) */
        int q; double best = 1e30; for (q = k - 60; q <= k + 60; q++) if (q >= 0 && q < c->n) { double dx = c->frameB[q].x - F[k].x, dz = c->frameB[q].z - F[k].z, d = dx * dx + dz * dz; if (d < best) best = d; }
        if (best < 2500.0 * 2500.0) return; }   /* (a fork: road A's outside verge only, never between A and B - user 2026-12-13 "no safety rails for the extreme turns on the fork 2 path a") */
    if (C3_FallSite(c, k - 1, ra) >= 0 || C3_FallSite(c, k, ra) >= 0 || C3_FallSite(c, k + 1, ra) >= 0) return;
    if (s0->kindArg[0] == 5 && (s0->kindArg[3] & (1 << side))) return;   /* (its own rail there) */
    sk = C3_SideKind(ra, s0, k, h, side);
    if (sk >= SEC_WALL1 && sk <= SEC_WALL_SPLIT && s0->wall[side * 3 + 2] > 0) return;   /* (a cliff rising on the outside) */
    if (C3_SideBld(ra, s0, k, h, side) || C3_RailByHouses(c, ra, k, h, side) || C3_SierraRailOn(c, ra, k, h, side)) return;
    {   double x0 = (side ? s0->outerR : s0->outerL) + (side ? 30 : -30) + o0, x1 = (side ? s1->outerR : s1->outerL) + (side ? 30 : -30) + o1;
        if (C3_ExtSideHas(ra, k, h, side, C3_GBEACH) || C3_ExtSideHas(ra, k, h, side, C3_GSURF)) C3_SandRail(c, k, x0, x1, side); else C3_GuardRail(c, k, x0, x1, side); } }
/* lit signs before every fork (user 2026-12-26 "near the forks in the road for all forks can you put some lights on both sides of the road. It should also glow in dark and rain and snow conditions to
   indicate a fork. It should be before the fork and maybe a few times. [Use] sprites with sign with lights"): C3_FKN pairs, one sign on either verge, 100 / 64 / 28 pieces before the road splits - a
   yellow diamond with two amber lamps over it that flash by turns (world3d.inc W3Lights) - on the one road up to the split, so whoever takes A or B has passed them.  A side with no room at its place (a
   tunnel, a side street's mouth, a junction) has it up to C3_FKMOVE pieces nearer or further.  Test switches RR_NOFORKLIGHTS=1, RR_FORKLIGHTLOG=1 */
#define C3_FKN 3
#define C3_FKMOVE 9
#define C3_FKUNIT 0.56   /* (units a pixel: 573 high) */
#define C3_FKFOOT 1010   /* (the picture: the pole's foot, the lamps' middles) */
#define C3_FKLAMPY 112
#define C3_FKLAMPX 180
#define C3_FKCODE 10000.0   /* (C3Course.lw's height: -(10000 the left lamp / 20000 the right one + the height)) */
static int C3_ForkSpot(const C3Course *c, const RxAssets *ra, int k, int side)   /* a lit sign can stand there */
{   int j; const RoadSection *s;
    if (k < 4 || k + 1 >= c->n || c->piece[k].layout == 2 || c->piece[k + 1].layout == 2) return 0;
    s = &c->piece[k].halfA; if (s->kind == SEC_WALL_SPLIT || c->piece[k + 1].halfA.kind == SEC_WALL_SPLIT) return 0;
    for (j = k - 1; j <= k + 1; j++) { const RoadSection *q = &c->piece[j].halfA; if (C3_SideCells(ra, q, j, 0, side, C3_GSIDEST) || C3_SideCells(ra, q, j, 0, side, C3_GTLIGHTS) || C3_SideCells(ra, q, j, 0, side, C3_GSTOP)) return 0; }
    return 1; }
static int C3_ForkLightAt(const C3Course *c, const RxAssets *ra, int k, int side)   /* piece k's side has a lit sign: which pair (1 the furthest from the fork .. C3_FKN), 0 none */
{   static const int before[C3_FKN] = { 100, 64, 28 }; int ks, pe, i, m;
    if (!ra || !ra->forkTex || k < 4 || k + 1 >= c->n || c->piece[k].layout == 2) return 0;
    for (ks = k + 1; ks < c->n && ks <= k + before[0] + C3_FKMOVE && c->piece[ks].layout != 2; ks++) ;
    if (ks >= c->n || c->piece[ks].layout != 2) return 0;
    for (pe = k; pe > 0 && c->piece[pe - 1].layout != 2; pe--) ;   /* (this single stretch's first piece: a fork before it joins there) */
    for (i = 0; i < C3_FKN; i++) { int at = ks - before[i];
        if (at < pe + 6) { if (i < C3_FKN - 1) continue; at = (pe + ks) / 2; }   /* (two forks close together: the last pair at least) */
        if (abs(at - k) > C3_FKMOVE) continue;
        for (m = 0; m <= 2 * C3_FKMOVE; m++) { int q = at + (m & 1 ? -(m + 1) / 2 : m / 2); if (q >= pe && q < ks && C3_ForkSpot(c, ra, q, side)) { if (q == k) return i + 1; break; } } }
    return 0; }
static int C3_ForkLightNear(const C3Course *c, const RxAssets *ra, int k, int side, int d) { int j; for (j = k - d; j <= k + d; j++) if (C3_ForkLightAt(c, ra, j, side)) return 1; return 0; }
static void C3_ForkLights(C3Course *c, int k, const RoadSection *s0, const RxAssets *ra)
{   int sd, i, n; static int off = -1;
    if (off < 0) off = getenv("RR_NOFORKLIGHTS") != NULL; if (off) return;
    for (sd = 0; sd < 2; sd++) if ((n = C3_ForkLightAt(c, ra, k, sd)) != 0) { static const double nearer[3] = { 0, 80, 150 };
        double hw = 100, kp = k + 0.5, e = sd ? s0->laneEdgeR : s0->laneEdgeL, sg = sd ? 1 : -1, u0 = C3_SignU(ra, s0, k, 0, sd, &hw), ge = C3_GroundAt(c, k, 0, e + sg * 20), u = u0, g = ge;
        for (i = 0; i < 3; i++) { u = u0 - sg * nearer[i]; if ((u - e) * sg < 70) u = e + sg * 70; g = C3_GroundAt(c, k, 0, u); if (fabs(g - ge) < 130) break; }   /* (a drop, a bank there: nearer the road) */
        if (fabs(g - ge) >= 130) g = ge;
        C3_Billboard(c, kp, u, g - 6, ra->forkTex - 1, 256, C3_FKFOOT, (float)C3_FKUNIT, 0, ra); C3_Obst(c, kp, u, 14);
        if (!c->obH && C3_ObRoom(c) && c->lw) for (i = 0; i < 2; i++) { int q; float w[3];
            for (q = 0; q < 8 && c->lw[k][q][3] != 0; q++) ;
            if (q == 8) break;
            C3_Point(c, kp, u, g - 6, w); c->lw[k][q][0] = w[0]; c->lw[k][q][1] = w[1]; c->lw[k][q][2] = w[2]; c->lw[k][q][3] = (float)-(C3_FKCODE * (i + 1) + (C3_FKFOOT - C3_FKLAMPY) * C3_FKUNIT); }
        if (getenv("RR_FORKLIGHTLOG")) LOG("fork light %d side %d at piece %d: u %.0f (lane edge %.0f), ground %.0f (road %.0f)", n, sd, k, u, e, g, ge); } }
/* a sign on one of the City's long bridges: just inside the railing - 160 outside it the cables, which went through it (user 2026-12-28 "looks like some of those signs are clippped by the bridge") */
static void C3_SignOffCables(const C3Course *c, const RxAssets *ra, const RoadSection *s0, int k, int h, int side, double *kp, double *u, double *hw)
{   C3Row row; int a = k, b = k + 1; if (g_c3GroundTrack != 1 || h || !C3_SBPiece(ra, c, k)) return;
    while (a > 0 && k - a < C3_SBMIN && C3_SBPiece(ra, c, a - 1)) a--; while (b < c->n && b - k < C3_SBMIN && C3_SBPiece(ra, c, b)) b++; if (b - a < C3_SBMIN) return;
    C3_SectionAt((RxAssets *)ra, s0, k, 0, 0, &row); *u = row.u[side ? 10 : 4] + (side ? -35 : 35); if (*hw > 85) *hw = 85; *kp = k + 0.15; }   /* (.15: a lamp post stands at .5) */
static void C3_RoadSigns(C3Course *c, int k, int h, const RoadSection *s0, const RxAssets *ra)
{   int kind; double u, g, kp = k + 0.5; const C3Frame *F = h ? c->frameB : c->frame;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOSIGNS") != NULL; if (off) return; }   /* (test switch RR_NOSIGNS=1) */
    if (!ra || !ra->ext || ra->ncab < C3_NCABCODE) return;
    if (F && k >= 8 && k + 8 < c->n && !(k % 8) && (h ? c->piece[k].layout == 2 : c->piece[k].layout != 2)) {
        /* chevrons through the turns (user, 2026-11-30 "Put more street signs please showing curves"): every eighth piece (was every third: user, 2026-12-01 "too many signs") of a turn tighter than 1.4 degrees a piece that turns
           20 degrees or more over 13 pieces, on its outside verge - a yellow board, black arrows pointing the way it turns */
        double d = C3_SgTurn(c, F, k), sum = 0; int a, side;
        for (a = k - 6; a <= k + 6; a++) { double e = C3_SgTurn(c, F, a); if ((e > 0) == (d > 0)) sum += e; }
        if (fabs(d) >= 1.4 * 0.01745 && fabs(sum) >= 20 * 0.01745) { side = d > 0 ? 0 : 1;   /* (turning right: the outside the left) */
            int nsg = 0; for (a = k - 6; a <= k + 6 && !nsg; a++) nsg = C3_SignShown(c, a, h) >= 0;   /* (no chevron within 6 pieces of a warning sign, either verge) */
            if (C3_InnerSide(c, k, h) != side && !nsg && !C3_SignByBld(c, ra, k, h, side) && (h || !C3_ForkLightNear(c, ra, k, side, 5))) {
                double hw = 85; u = C3_SignU(ra, s0, k, h, side, &hw); C3_SignOffCables(c, ra, s0, k, h, side, &kp, &u, &hw); g = C3_GroundAt(c, k, h, u);
                if (getenv("RR_SIGNLOG")) LOG("chevron %d at piece %d half %d (u %.0f hw %.0f)", side, k, h, u, hw);   /* (test switch RR_SIGNLOG=1) */
                C3_SignBoard(c, kp, u, g, d > 0 ? C3_SG_CHEVR : C3_SG_CHEVL, ra, hw, 170, 400); } } }
    if ((kind = C3_SignAt(c, k, h)) < 0) { if ((kind = C3_SignEarly(c, k, h)) < 0) return; }   /* (an extreme turn: warned twice - C3_SignEarly) */
    else if (C3_SignShown(c, k, h) < 0) return;   /* (one sign a feature, none within 12 pieces of another: C3_SignShown) */
    if (kind == C3_SG_FORK && ra->forkTex) return;   /* (the lit signs say it: C3_ForkLights) */
    if (!h && C3_ForkLightNear(c, ra, k, 1, 5)) return;   /* (none in front of a lit fork sign) */
    if (C3_InnerSide(c, k, h) == 1 || C3_SignByBld(c, ra, k, h, 1)) return;   /* (the right verge; not on a split's inner side, nor before buildings) */
    {   double hw = 120; u = C3_SignU(ra, s0, k, h, 1, &hw); C3_SignOffCables(c, ra, s0, k, h, 1, &kp, &u, &hw);
        if (getenv("RR_SIGNLOG")) LOG("sign %d at piece %d half %d (lane edge %.0f, outer %.0f, side kind %d; u %.0f hw %.0f)", kind, k, h, (double)s0->laneEdgeR, (double)s0->outerR, C3_SideKind(ra, s0, k, h, 1), u, hw);   /* (test switch RR_SIGNLOG=1) */
        g = C3_GroundAt(c, k, h, u);
        C3_SignBoard(c, kp, u, g, kind, ra, hw, 230, 470); }
    if (g_c3GroundTrack == 2 && kind >= C3_SG_SHARPL && kind <= C3_SG_SRL && C3_InnerSide(c, k, h) != 0) {   /* the Sierra's extreme turns: a red SLOW DOWN on the left verge too (user,
                                                                    2026-11-30 "in the sierra nevada hills can you put red signs please saying Slow down on the side of the road") */
        double ul = s0->laneEdgeL - 230; C3_SignBoard(c, kp, ul, C3_GroundAt(c, k, h, ul), C3_SG_SLOW, ra, 150, 200, 440); } }
static int C3_BeachSignDice(int k, int left)   /* the beach path's dice (C3_BeachPath's things) put a sign on piece k, that side */
{   unsigned r = (unsigned)k * 2654435761u ^ (left ? 0x5bd1e995u : 0x1b873593u); r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
    return (r >> 8) % 100 < 55 && (int)((r >> 22) % 6) == 5; }
static int C3_BeachSignKind(const C3Course *c, int k, int left)   /* the beach path's sign at piece k: the way the road turns over the next 30 pieces (a curve sign that
                                                                    way - none if it runs on straight), -1 within 12 pieces of a road sign or another such sign */
{   const C3Frame *F = c->frame; int j, sd; double sum = 0;
    if (!F || k < 13 || k + 32 >= c->n) return -1;
    if (k < 41) return -1;
    if (c->piece[k].layout == 2) return -1;   /* (none on a fork's split pieces - the turn read off A's frames, B's path its own: game note 2026-12-08 at 1548, a right-curve sign where B
                                                 bends left, "Remove the street sign") */
    /* (40 pieces apart, not 12: 1784 still had a right curve then a left one in sight together - user note 2026-12-06 "conflicting signs too close") */
    for (j = k - 40; j <= k + 40; j++) if (C3_SignShown(c, j, 0) >= 0) return -1;
    for (j = k - 40; j < k; j++) for (sd = 0; sd < 2; sd++) if (C3_BeachSignDice(j, sd)) return -1;
    if (!left && C3_BeachSignDice(k, 1)) return -1;   /* (one a piece: the left's) */
    for (j = k; j < k + 30; j++) sum += C3_SgTurn(c, F, j);
    if (fabs(sum) < 15 * 0.01745) return -1;
    return sum > 0 ? C3_SG_CURVER : C3_SG_CURVEL; }
static int C3_PathSignKind(const C3Course *c, int k)   /* a footpath's sign (C3_StreetProps) at piece k: as C3_BeachSignKind - the road's turn over the next 30 pieces, none
                                                         within 40 pieces of a road sign or a beach path's sign */
{   const C3Frame *F = c->frame; int j, sd; double sum = 0;
    if (!F || k < 41 || k + 41 >= c->n) return -1;
    for (j = k - 40; j <= k + 40; j++) { if (C3_SignShown(c, j, 0) >= 0) return -1; for (sd = 0; sd < 2; sd++) if (C3_BeachSignDice(j, sd)) return -1; }
    for (j = k; j < k + 30; j++) sum += C3_SgTurn(c, F, j);
    if (fabs(sum) < 15 * 0.01745) return -1;
    return sum > 0 ? C3_SG_CURVER : C3_SG_CURVEL; }
/* where the Pacific Coast Highway's open ground meets the start or the end of a cliffed stretch: fallen rock at the cliff's foot, over the straight line the two grounds met on and the slit
   between the hill's end and the rock (user 2026-12-28 "Fix all nine" 6); off the road and its shoulder.  RR_NOCLIFFFOOT=1 none */
static void C3_CliffRubble(C3Course *c, int k, int h, const C3Row *r0, const C3Row *r1, const RxAssets *ra)
{   int e, sd, i; static int off = -1; if (off < 0) off = getenv("RR_NOCLIFFFOOT") != NULL;
    if (off || g_c3GroundTrack != 5 || h || k < 1 || k + 1 >= c->n || c->piece[k].layout == 2) return;
    for (e = 0; e < 2; e++) { int o = e ? k + 1 : k - 1; double pp = e ? k + 1 : k;   /* (k the cliff's first / last piece) */ const C3Row *R = e ? r1 : r0;
        if (c->piece[o].layout == 2) continue;
        for (sd = 0; sd < 2; sd++) { double sg = sd ? 1 : -1, e0 = fabs(R->u[sd ? 9 : 5]) + 130; unsigned s = (unsigned)(k * 2 + sd) * 2654435761u; int up;
            if (!(C3_SideKind(ra, &c->piece[k].halfA, k, 0, sd) == SEC_WALL1 && C3_SideKind(ra, &c->piece[o].halfA, o, 0, sd) == SEC_PROFILE)) continue;
            up = R->h[sd ? 12 : 2] > 300;
            if (up) for (i = 0; i < 16; i++) { double t = (i + 0.5) / 16 * 2, f, x, y, r; int a = (int)t, j = sd ? 10 + a : 4 - a, jn = sd ? j + 1 : j - 1; f = t - a;   /* (up the seam: great blocks half in the rock - the slit there showed the sky) */
                s = s * 1664525u + 1013904223u; r = 120 + (s >> 8) % 90; x = R->u[j] + (R->u[jn] - R->u[j]) * f + sg * (r * 0.45 + 30); y = R->h[j] + (R->h[jn] - R->h[j]) * f;
                if (fabs(x) - r < e0 - 70) x = sg * (e0 - 70 + r);
                C3_Rock(c, pp + (e ? -1 : 1) * 0.06, x, y - r * 0.5, r, s ^ 0x9e3779b9u, 0xffffffffu, ra->rockTex); }
            for (i = 0; i < (up ? 26 : 9); i++) { double f, x, y, r, q; s = s * 1664525u + 1013904223u; f = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u; q = (s >> 8) / 16777216.0;
                if (up) { x = e0 + f * f * 900; r = 34 + 130 * f * (0.4 + 0.6 * q); } else { x = e0 + f * 170; r = 22 + 34 * q; }
                s = s * 1664525u + 1013904223u; y = C3_RowH(R, sd, sg * x) ; if (up && y > 420) y = 420; if (!up && y < -60) continue;
                C3_Rock(c, pp + ((s >> 8) / 16777216.0 - 0.5) * (up ? 0.9 : 0.6), sg * x, y - r * 0.35, r, s, 0xffffffffu, ra->rockTex); } } } }
/* the ends of the Sierra's lower lake (2469 .. 2593; user 2026-12-28 "can you find any other waterlines that did the same thing and fix them"): the piece at each end sloped the water up to the land's height (or
   the wood down to the water) - now each keeps its own and C3_GorgeEnd stands between; g_c3LkO / I: the land's height there, outer and at the shore */
static double g_c3LkO[2], g_c3LkI[2];
static void C3_LakeEnds(C3Course *c, int k, int h, const C3Row *r0, C3Row *r1, const int *tex, RxAssets *ra)
{   static int off = -1; int tn[C3_NP - 1], w0, w1; if (off < 0) off = getenv("RR_OLDGORGEEND") != NULL;
    if (off || g_c3GroundTrack != 2 || h || !ra || k + 1 >= c->n || c->piece[k].layout == 2) return;   /* (its far end is where the fork begins: the left side there is road A's) */
    w0 = C3_IsWaterTex(ra, tex[0]); C3_PieceTex(ra, &c->piece[k + 1].halfA, k + 1, 0, tn); w1 = C3_IsWaterTex(ra, tn[0]);
    if (w0 && !w1) { g_c3LkO[1] = r1->h[0]; g_c3LkI[1] = r1->h[2]; r1->h[0] = r0->h[0]; r1->h[1] = r0->h[1]; r1->wl[0] = r0->wl[0]; }
    else if (!w0 && w1) { r1->h[0] = r0->h[0]; r1->h[1] = r0->h[1]; g_c3LkO[0] = r1->h[0]; g_c3LkI[0] = r1->h[2]; } }
/* the end wall of a gorge with water in it (the Sierra's, 895 .. 933, beside its stone bridge): it was one flat sheet of rock with a ruler's edge at its top and along the water (user 2026-12-28 "can you fix this its
   a cliff face at the end of a water body").  Now a face of the same modelled rock as its long sides (C3_CliffRock), standing in front of the sheet: its foot out in the water, a broken rim, fallen rocks at the
   waterline and along the edge; RR_OLDGORGEEND=1 as before */
#define C3_GEN 74
static void C3_GorgeEnd(C3Course *c, int k, int h, const C3Row *r0, const C3Row *r1, const int *tex, RxAssets *ra)
{   static int off = -1; enum { NR = 12 }; int e, sd; if (off < 0) off = getenv("RR_OLDGORGEEND") != NULL;
    if (off || g_c3GroundTrack != 2 || h || k < 1 || k + 1 >= c->n || c->piece[k].layout == 2 || ra->nground <= C3_GCLIFF || !ra->cliffTex || !ra->cliffH) return;
    for (e = 0; e < 2; e++) { int o = e ? k + 1 : k - 1, tn[C3_NP - 1]; const C3Row *Q = e ? r1 : r0;
        for (sd = 0; sd < 2; sd++) { int ob = sd ? C3_NP - 2 : 0, in = sd ? C3_NP - 5 : 3, a, b, v, m0 = c->nv, ct, i; double sg = sd ? 1 : -1, lv, u0, col[3]; unsigned s = (unsigned)(k * 4 + e * 2 + sd) * 2654435761u + 77;
            static float g[C3_GEN + 1][NR + 1][3]; static double sh[C3_GEN + 1][NR + 1], vl[C3_GEN + 1][NR + 1], us[C3_GEN + 1], tp[C3_GEN + 1], dt[C3_GEN + 1], tb[C3_GEN + 1]; int lake = !sd && C3_IsWaterTex(ra, tex[ob]) && Q->h[0] < -300; if (c->piece[o].layout == 2 && !lake) continue;
            if (!C3_IsHoleTex(ra, tex[ob]) && !lake) continue;
            C3_PieceTex(ra, &c->piece[o].halfA, o, 0, tn); if (C3_IsHoleTex(ra, tn[ob]) || C3_IsWaterTex(ra, tn[ob])) continue;
            while (in != ob && !C3_IsHoleTex(ra, tex[in]) && !lake) in += sd ? 1 : -1;   /* (the hole's cell nearest the road) */
            u0 = Q->u[sd ? in : in + 1]; lv = lake ? Q->h[0] : Q->hm[sd] ? Q->hl[sd] : (e ? r0 : r1)->hl[sd]; if (lake) u0 = Q->u[2]; if (lv > -300) continue;
            C3_CkColour(c, k, ra, ra->ground0 + C3_GCLIFF, col, &ct);
            for (a = 0, us[0] = fabs(u0) - 40; a < C3_GEN; a++) us[a + 1] = us[a] + (a < 46 ? 125 : lake ? 125 + (a - 45) * (a - 45) * 6.0 : 125 + (a - 45) * 34);   /* (the lake's: on out as far as the land) */
            for (a = 0; a <= C3_GEN; a++) { double x = us[a], H0 = lv - 420, far_ = (double)(C3_GEN - a) / 10, nr = (x - us[0]) / 420, pd = 0, pH = 0, z, rise; if (far_ > 1) far_ = 1; if (nr > 1) nr = 1;
                tb[a] = 0; if (lake) { double q = (x - fabs(Q->u[2])) / (fabs(Q->u[1]) - fabs(Q->u[2]) + 1); q = q < 0 ? 0 : q > 1 ? 1 : q; tb[a] = g_c3LkI[e] + (g_c3LkO[e] - g_c3LkI[e]) * q; }   /* (the land's height behind it) */
                z = C3_CkSample(ra->cliffH, x * 0.45 + k * 977, 1300, 0); rise = tb[a] + nr * far_ * (30 + 330 * z * (0.35 + 0.9 * C3_CkSample(ra->cliffH, x * 1.3, 2900, 0)));   /* (the broken rim) */
                for (b = 0; b <= NR; b++) { double f = (double)b / NR, y = H0 + (rise - H0) * f, big = C3_CkSample(ra->cliffH, x * 0.31 + k * 531, y * 0.3 + 700, 0), r = C3_CkSample(ra->cliffH, x, y, 0), dl, dg, d, w = f < 0.8 ? 1 : (1 - f) / 0.2;
                    d = 25 + far_ * ((1 - f) * 330 + (0.35 + 0.65 * w) * (r * 300 + big * 420));   /* (out over the water, most at the foot) */
                    C3_Point(c, (e ? k + 1 : k) + (e ? -1 : 1) * d / c->L, sg * x, y, g[a][b]);
                    vl[a][b] = b ? vl[a][b - 1] + sqrt((d - pd) * (d - pd) + (y - pH) * (y - pH)) : 0; pd = d; pH = y;
                    dl = C3_CkSample(ra->cliffH, x + 55, y, 0) - C3_CkSample(ra->cliffH, x - 55, y, 0); dg = C3_CkSample(ra->cliffH, x, y + 55, 0) - C3_CkSample(ra->cliffH, x, y - 55, 0);
                    z = (0.42 + 0.62 * C3_CkSample(ra->cliffH, x, y, 1)) * (1 - 1.5 * dg - 0.9 * dl) * (0.72 + 0.28 * big + 0.12 * f);
                    if (y < lv + 130) z *= 0.62 + 0.38 * (y < lv ? 0 : (y - lv) / 130);   /* (wet at the waterline) */
                    sh[a][b] = z > 1 ? 1 : z < 0.22 ? 0.22 : z; }
                tp[a] = rise; dt[a] = pd; }
            for (a = 0; a < C3_GEN; a++) for (b = 0; b <= NR; b++) { float uv[8], P[4][3], T[4][3]; double S[4]; int m = c->nv, y, fl = (e != 0) == (sd != 0);
                for (v = 0; v < 4; v++) { int A = a + (v >= 2), B = b + (v == 1 || v == 2); double V;
                    if (B <= NR) { memcpy(P[v], g[A][B], 12); S[v] = sh[A][B]; V = vl[A][B]; }
                    else { double bk = 260 + 240 * C3_CkSample(ra->cliffH, us[A] * 0.7, 500, 0); C3_Point(c, (e ? k + 1 : k) + (e ? 1 : -1) * bk / c->L, sg * us[A], tb[A] - 25, P[v]); S[v] = sh[A][NR]; V = vl[A][NR] + dt[A] + bk; }   /* (the rim's back: down into the wood's floor) */
                    uv[v * 2] = (float)(us[A] / C3_CKTILE + 64); uv[v * 2 + 1] = (float)(-V / C3_CKTILE); }
                memcpy(T, P, sizeof T);
                if (fl) { float u2[8]; double t = S[1]; memcpy(P[1], T[3], 12); memcpy(P[3], T[1], 12); S[1] = S[3]; S[3] = t; memcpy(u2, uv, sizeof u2); uv[2] = u2[6]; uv[3] = u2[7]; uv[6] = u2[2]; uv[7] = u2[3]; }
                C3_QuadTint(c, P[0], P[1], P[2], P[3], 0xffffffffu, ct, uv, 0xffffffffu);
                for (y = m; y < c->nv; y++) for (v = 0; v < 4; v++) if (c->v[y].x == P[v][0] && c->v[y].y == P[v][1] && c->v[y].z == P[v][2]) { unsigned O = 0xff000000u; int j;
                    for (j = 0; j < 3; j++) { double q = 255 * S[v] * col[j]; O |= (unsigned)(q > 255 ? 255 : q) << (j * 8); } c->v[y].rgba = O; break; } }
            C3_Mark(c, m0, 0xfc);
            for (i = 0; i < 46; i++) { double f, q, x, r, d, y; int ai; s = s * 1664525u + 1013904223u; f = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u; q = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u;
                if (i < 30) { x = us[0] + 160 + 6200 * f; r = 70 + 190 * q * q; d = 560 + 620 * ((s >> 8) / 16777216.0); y = lv - r * 0.25; }   /* (in the water at its foot) */
                else { x = us[0] + 420 + 5200 * f; r = 45 + 95 * q; d = -40 - 330 * ((s >> 8) / 16777216.0); for (ai = 0; ai < C3_GEN && us[ai + 1] < x; ai++) ; y = tb[ai] + (tp[ai] - tb[ai]) * (1 + d / 400) - r * 0.2; }   /* (along the rim) */
                C3_Rock(c, (e ? k + 1 : k) + (e ? -1 : 1) * d / c->L, sg * x, y, r, s, 0xff989ca0u, ra->rockTex); } } } }
/* the City's sea walls at its bridges' ends (bare slabs of concrete; user 2026-12-28 "can you find any other waterlines ..."): piers, a coping, a dark tide line and broken stone at the foot; RR_OLDGORGEEND=1 none */
typedef struct { C3Course *c; double p, dr, sg; int fl, tex; } C3EndW;
static void C3_EndQ(const C3EndW *w, unsigned tint, double x0, double d0, double y0, double x1, double d1, double y1, double x2, double d2, double y2, double x3, double d3, double y3)   /* near bottom, near top, far top, far bottom: x out from the road, d out over the water */
{   float P[4][3], uv[8]; double X[4], D[4], Y[4]; int v, i; X[0] = x0; X[1] = x1; X[2] = x2; X[3] = x3; D[0] = d0; D[1] = d1; D[2] = d2; D[3] = d3; Y[0] = y0; Y[1] = y1; Y[2] = y2; Y[3] = y3;
    for (i = 0; i < 4; i++) { v = w->fl ? (4 - i) & 3 : i; C3_Point(w->c, w->p + w->dr * D[v] / w->c->L, w->sg * X[v], Y[v], P[i]); uv[i * 2] = (float)((X[v] + (x0 == x3 ? D[v] : 0)) / C3_ROCKPER); uv[i * 2 + 1] = (float)(-(Y[v] - (y0 == y1 ? D[v] : 0)) / C3_ROCKPER); }
    C3_QuadTint(w->c, P[0], P[1], P[2], P[3], tint, w->tex, uv, tint); }
static void C3_EndBox(const C3EndW *w, unsigned tint, unsigned top, double x0, double x1, double y0, double y1, double d)
{   C3_EndQ(w, tint, x0, d, y0, x0, d, y1, x1, d, y1, x1, d, y0); C3_EndQ(w, top, x0, d, y1, x0, -20, y1, x1, -20, y1, x1, d, y1);
    C3_EndQ(w, top, x0, -20, y0, x0, -20, y1, x0, d, y1, x0, d, y0); C3_EndQ(w, tint, x1, d, y0, x1, d, y1, x1, -20, y1, x1, -20, y0); }
static void C3_SeaWallEnd(C3Course *c, int k, int h, const C3Row *r0, const C3Row *r1, const int *tex, RxAssets *ra)
{   static int off = -1; int e, sd, i; if (off < 0) off = getenv("RR_OLDGORGEEND") != NULL;
    if (off || g_c3GroundTrack != 1 || h || k < 1 || k + 1 >= c->n || c->piece[k].layout == 2 || ra->nground <= C3_GCONCRETE) return;
    for (e = 0; e < 2; e++) { int o = e ? k + 1 : k - 1, tn[C3_NP - 1]; const C3Row *Q = e ? r1 : r0;
        if (c->piece[o].layout == 2) continue;
        for (sd = 0; sd < 2; sd++) { int ob = sd ? C3_NP - 2 : 0, in = sd ? C3_NP - 5 : 3; double lv, u0; C3EndW w; unsigned s = (unsigned)(k * 4 + e * 2 + sd) * 2654435761u + 19;
            if (!C3_IsHoleTex(ra, tex[ob])) continue;
            C3_PieceTex(ra, &c->piece[o].halfA, o, 0, tn); if (C3_IsHoleTex(ra, tn[ob])) continue;
            while (in != ob && !C3_IsHoleTex(ra, tex[in])) in += sd ? 1 : -1;
            u0 = fabs(Q->u[sd ? in : in + 1]) + 20; lv = Q->hm[sd] ? Q->hl[sd] : (e ? r0 : r1)->hl[sd]; if (lv > -300) continue;
            w.c = c; w.p = e ? k + 1 : k; w.dr = e ? -1 : 1; w.sg = sd ? 1 : -1; w.fl = (e != 0) == (sd != 0); w.tex = ra->ground0 + C3_GCONCRETE;
            for (i = 0; i < 16; i++) { double x = u0 + i * 900.0;
                C3_EndBox(&w, 0xff5c6a62u, 0xff6c7a70u, x, x + 900, lv - 150, lv + 150, 24);   /* (the tide line) */
                C3_EndBox(&w, 0xffb8bcc0u, 0xffe8ecf0u, x + 620, x + 800, lv - 150, -130, 110);   /* (a pier) */
                C3_EndBox(&w, 0xffc8ccd0u, 0xfff4f6f8u, x, x + 900, -130, 34, 160); }   /* (the coping) */
            for (i = 0; i < 90; i++) { double f, q, r, d; s = s * 1664525u + 1013904223u; f = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u; q = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u; d = (s >> 8) / 16777216.0;
                r = 60 + 130 * q * q; C3_Rock(c, w.p + w.dr * (90 + 420 * d) / c->L, w.sg * (u0 + 140 + 11000 * f * f), lv + 90 * (1 - d) - r * 0.2, r, s, 0xff8c9094u, ra->rockTex); } } } }
/* the Sierra's green hills: firs along the ridge of a high one, its top rolling - it was a flat, cut-off slab against the mountains (user 2026-12-28 "Fix all nine" 7); RR_NORIDGEFIRS=1 none */
static void C3_RidgeFirs(C3Course *c, int k, int h, const C3Row *r0, const C3Row *r1, const int *tex, const RxAssets *ra)
{   static int off = -1; int sd; if (off < 0) off = getenv("RR_NORIDGEFIRS") != NULL;
    if (off || g_c3GroundTrack != 2 || h || ra->nground <= C3_GFOREST || !ra->groundTree[C3_GFOREST] || c->noGround || C3_SnowTop(k)) return;
    for (sd = 0; sd < 2; sd++) { int i = sd ? 13 : 0, a = sd ? 13 : 1, b = sd ? 14 : 0, a1 = sd ? 12 : 2, t = tex[i]; const RxTex *tx = &ra->tex[ra->groundTree[C3_GFOREST] - 1]; double q = 0.55;
        if (t < 0 || t >= ra->ntex || strncmp(ra->tex[t].name, "HILL22", 6) || r0->h[a] < 200 || r1->h[a] < 200) continue;
        C3_GroundTrees(c, k, r0->u[a], r0->u[b], r0->h[a], r0->h[b], r1->u[a], r1->u[b], r1->h[a], r1->h[b], ra->groundTree[C3_GFOREST] - 1, C3_GFOREST, tx->h > 0 ? (double)tx->w / tx->h : 0.5);
        if (k % 2 == 0) C3_GroundTrees(c, k, r0->u[a1] + (r0->u[a] - r0->u[a1]) * q, r0->u[a], r0->h[a1] + (r0->h[a] - r0->h[a1]) * q, r0->h[a], r1->u[a1] + (r1->u[a] - r1->u[a1]) * q, r1->u[a], r1->h[a1] + (r1->h[a] - r1->h[a1]) * q, r1->h[a], ra->groundTree[C3_GFOREST] - 1, C3_GFOREST, tx->h > 0 ? (double)tx->w / tx->h : 0.5); } }
/* the top of a low cliff - one painted on P3 only (C3_CliffRow: a face C3_CliffH's 1000 .. 1450 high, beside the Sierra's lake): its top was the row's last point, nothing past
   it - a cut edge against the sky (user, 2026-12-01 "the attached cliff face needs to have a top to it, of some sort it cant just end abruptly like that").  Now a forest floor
   from the face's top on out, a rim 1500 out rising a little, then rising on C3_PLAT out to a ridge; firs along the rim.  Its rise follows the face's height (none where the
   cliff eases into the ground) */
static void C3_CliffCap(C3Course *c, int k, int h, const RoadSection *s0, const C3Row *r0, const C3Row *r1, const RxAssets *ra)
{   int sd;
    if (!ra->ext || ra->nground <= C3_GDUFF) return;
    for (sd = 0; sd < 2; sd++) { int m = C3_SideCells(ra, s0, k, h, sd, C3_GCLIFF), j = sd ? 14 : 0, jf = sd ? 13 : 1, q; double sg = sd ? 1 : -1, ua[2], ha[2], rise[2], uo[3][2], ho[3][2];
        if (!(m & 16) || (m & 8) || sd == C3_InnerSide(c, k, h)) continue;   /* (cliff on P3, not on P2: the low one) */
        for (q = 0; q < 2; q++) { const C3Row *r = q ? r1 : r0; double hh = r->h[j] - r->h[jf]; if (hh < 0) hh = 0;
            ua[q] = r->u[j]; ha[q] = r->h[j]; rise[q] = hh * 1.3 > 1800 ? 1800 : hh * 1.3;            uo[0][q] = ua[q]; ho[0][q] = ha[q] - 30;   /* (the edge: a little below the face's top - no slit of sky) */
            uo[1][q] = ua[q] + sg * 1500; ho[1][q] = ha[q] + rise[q] * 0.18;
            uo[2][q] = ua[q] + sg * C3_PLAT; ho[2][q] = ha[q] + rise[q]; }
        for (q = 0; q < 2; q++) { float P[4][3], uv[8]; double a0 = uo[q][0], a1 = uo[q][1], b0 = uo[q + 1][0], b1 = uo[q + 1][1], ga0 = ho[q][0], ga1 = ho[q][1], gb0 = ho[q + 1][0], gb1 = ho[q + 1][1];
            if (sd == 0) { double tt; tt = a0; a0 = b0; b0 = tt; tt = a1; a1 = b1; b1 = tt; tt = ga0; ga0 = gb0; gb0 = tt; tt = ga1; ga1 = gb1; gb1 = tt; }   /* (the lower lateral first: facing up) */
            C3_Point(c, k, a0, ga0, P[0]); C3_Point(c, k, b0, gb0, P[1]); C3_Point(c, k + 1, b1, gb1, P[2]); C3_Point(c, k + 1, a1, ga1, P[3]);
            {   double per = q ? C3_ROCKPER : 512;   /* (the rise beyond the rim: the cliff's rock, as the mountain going on - it had been the forest floor too, a flat brown
                                                     wall against the sky from the road: user, 2026-12-01 "an incorrect texture in the sky it was brown") */
                uv[0] = (float)(a0 / per); uv[1] = (float)(k * c->L / per); uv[2] = (float)(b0 / per); uv[3] = uv[1];
                uv[4] = (float)(b1 / per); uv[5] = (float)((k + 1) * c->L / per); uv[6] = (float)(a1 / per); uv[7] = uv[5];
                C3_QuadTint(c, P[0], P[1], P[2], P[3], 0xffffffffu, ra->ground0 + (q && ra->nground > C3_GCLIFF ? C3_GCLIFF : C3_GDUFF), uv, 0xffffffffu); } }
        if (ra->nground > C3_GFOREST && ra->groundTree[C3_GFOREST] && rise[0] > 300) { int tt = ra->groundTree[C3_GFOREST] - 1; const RxTex *tx = &ra->tex[tt];   /* (firs on the rim) */
            C3_GroundTrees(c, k, ua[0] + sg * 120, ua[0] + sg * 1400, ho[0][0] + 20, ho[1][0], ua[1] + sg * 120, ua[1] + sg * 1400, ho[0][1] + 20, ho[1][1], tt, C3_GFOREST, tx->h > 0 ? (double)tx->w / tx->h : 0.5); } } }
/* waterfalls (user, 2026-12-03: "can you place waterfalls from the left and bridges over the waterfalls around L3,L4 please and replace some of the ugly cliffs"): the Pacific
   Coast Highway, the game only - in level 3's and level 4's stretches (C3_LevelOf) up to C3_FALLLV sites each, no two within C3_FALLGAP pieces, by the dice, where the left side
   is CLIFF a few pieces either way (the same cells) and the right side is not, on a single road away from a finish.  At site f: a sheet of falling water (C3G_Waterfall,
   vertex alpha 233 - the world shader runs its streaks down) over the left cliff's face on piece f, a pool at its foot, the stream on out across the right side's ground
   (running outwards) - the road crossing it on a bridge: concrete parapets with end piers along both road edges from f - 0.5 to f + 1.5 */
#define C3_FALLLV 4
#define C3_FALLGAP 60
static int g_c3fallN = -1, g_c3fall[2 * C3_FALLLV], g_c3fallCn, g_c3fallWant = -1; static const void *g_c3fallP;
static int C3_OldInBrk(void) { static int v = -1; if (v < 0) v = getenv("RR_OLDINBRK") != NULL; return v; }   /* (RR_OLDINBRK=1: square breaks on a fork's inner side too, as before 2026-12-13) */
static float g_c3fallMist[2 * C3_FALLLV][4];   /* (each fall's mist: the cliff's foot (lateral, height), the sea curtain's foot (lateral, height; height 0 none) - world3d.inc W3FallMist) */
#define C3_FALLB 120.0   /* the basin either side of the road at a fall (wall sites): the ground from the road's edge out to the cliff's foot / the drop's lip this far down - the road a bridge
                            deck over the water (user note 2026-12-06 piece 3481 "it should be under the bridge with some water spray or clouds where the water crashes down") */
/* where a waterfall may come down on the left of piece k: 1 + c - its left side's first CLIFF cell c (P0 .. P2; terrain - C3_CliffRow) and none on the right, 10 a wall
   section (the original's cliffs, kinds 1 / 2) whose left wall rises over 900 and whose right one does not rise (the drop to the sea, or flat); 0 neither */
static int C3_FallLeft(const RxAssets *ra, const RoadSection *s, int k)
{   int m, c0;
    if (s->kind == SEC_WALL1 || s->kind == SEC_WALL2) return s->wall[2] > 900 && s->wall[5] < 300 && s->wall[0] < s->edgeL - 20 ? 10 : 0;
    if (!(m = C3_SideCells(ra, s, k, 0, 0, C3_GCLIFF)) || C3_SideCells(ra, s, k, 0, 1, C3_GCLIFF)) return 0;
    for (c0 = 0; c0 < 5 && !(m & (1 << c0)); c0++) ;
    return c0 <= 3 ? 1 + c0 : 0; }
/* the fall's shape at one end of piece k (row: its row there, s its section): the left cliff's foot and top (fu, fh / tu, th), the pool's inner edge (pu, ph), the stream on the
   right - its points outwards from the road's edge (ru, rh: n of them).  0: no fall here */
typedef struct { double fu, fh, tu, th, pu, ph, ru[6], rh[6]; int n; } C3Fall;
static int C3_FallAt(const RxAssets *ra, const RoadSection *s, int k, const C3Row *row, C3Fall *F)
{   int kd = C3_FallLeft(ra, s, k), j;
    if (!kd) return 0;
    if (kd == 10) { F->fu = s->wall[0]; F->fh = 0; F->tu = s->wall[1]; F->th = s->wall[2]; F->pu = s->edgeL; F->ph = 0;
        F->n = 0; F->ru[F->n] = s->edgeR; F->rh[F->n++] = 0;
        if (s->wall[3] > s->edgeR + 20) { F->ru[F->n] = s->wall[3]; F->rh[F->n++] = 0; }
        if (s->wall[5] < -200 && s->wall[4] > s->wall[3]) { F->ru[F->n] = s->wall[4]; F->rh[F->n++] = s->wall[5]; }   /* (down the drop: a second fall, into the sea) */
        return 1; }
    {   int iF = 6 - kd, iT = 5 - kd; F->fu = row->u[iF]; F->fh = row->h[iF]; F->tu = row->u[iT]; F->th = row->h[iT]; F->pu = row->u[5]; F->ph = row->h[5]; }
    for (F->n = 0, j = 8; j <= 12; j++) { F->ru[F->n] = row->u[j]; F->rh[F->n++] = row->h[j]; }
    return 1; }
static void C3_FallScan(const C3Course *c, const RxAssets *ra)
{   int k, last = -100000, per[6] = { 0 };
    if (g_c3OldFall < 0) g_c3OldFall = getenv("RR_OLDFALL") != NULL;
    if (g_c3fallP ==(const void *)c->piece && g_c3fallCn == c->n && g_c3fallN >= 0) return;
    g_c3fallP = c->piece; g_c3fallCn = c->n; g_c3fallN = 0;
    if (g_c3GroundTrack != 5 || !g_c3FallTex || !ra || !ra->ext || ra->nground <= C3_GCLIFF) return;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOFALLS") != NULL; if (off) return; }   /* (test switch RR_NOFALLS=1) */
    (void)C3_LevelOf(c, 0); if (g_c3lvFin[2] < 0) return;
    {   static const int want[] = { 3530 }; int w, best = -1;   /* (sites asked for: the nearest good piece within 10 - user note 2026-12-06 piece 3530 "put another waterfall + bridge here") */
        for (w = 0; w < (int)(sizeof want / sizeof want[0]); w++) { int d;
            for (d = 0; d <= 10 && best < 0; d++) { int s2; for (s2 = -1; s2 <= 1 && best < 0; s2 += 2) { int kk = want[w] + d * s2, j, ok = 1, kd;
                    if (kk < 25 || kk + 25 >= c->n || C3_NearFinish(c, kk, 25) || !(kd = C3_FallLeft(ra, &c->piece[kk].halfA, kk))) continue;
                    for (j = -4; j <= 4 && ok; j++) { const RoadPiece *q = &c->piece[kk + j]; if (q->layout == 2 || C3_FallLeft(ra, &q->halfA, kk + j) != kd) ok = 0; }
                    if (ok) best = kk; } }
            g_c3fallWant = best; } }
    for (k = g_c3lvFin[2] + 20; k + 20 < c->n && g_c3fallN < 2 * C3_FALLLV; k++) { int lv = C3_LevelOf(c, k), j, ok = 1, kd;
        if (lv > 4) break;
        if (k == g_c3fallWant) { g_c3fall[g_c3fallN++] = k; last = k; continue; }
        if (g_c3fallWant >= 0 && k < g_c3fallWant && g_c3fallWant - k < 30) continue;   /* (none just before it - the one before stays clear by 30) */
        if (lv < 3 || k - last < C3_FALLGAP || per[lv] >= C3_FALLLV || C3_NearFinish(c, k, 25) || C3_ObstRoll(k * 3 + 1) % 100 >= 30) continue;
        if (!(kd = C3_FallLeft(ra, &c->piece[k].halfA, k))) continue;
        for (j = -4; j <= 4 && ok; j++) { const RoadPiece *q = &c->piece[k + j]; if (q->layout == 2 || C3_FallLeft(ra, &q->halfA, k + j) != kd) ok = 0; }
        if (!ok) continue;
        g_c3fall[g_c3fallN++] = k; per[lv]++; last = k; }
    for (k = 0; k < g_c3fallN; k++) { const RoadSection *s = &c->piece[g_c3fall[k]].halfA; int wall = C3_FallLeft(ra, s, g_c3fall[k]) == 10; float *m = g_c3fallMist[k];
        m[0] = (float)((wall ? (g_c3OldFall ? s->wall[0] : s->wall[1] + 60) : s->edgeL - 400) + 90);   /* (the foot of the upright face: C3_FallBasinRow) */ m[1] = wall ? (float)-C3_FALLB : 0;
        if (wall && s->wall[5] < -200) { m[2] = (float)(g_c3OldFall || s->wall[4] - s->wall[3] <= 50 ? s->wall[4] + 0.6 * fabs((double)s->wall[5]) + 60 : s->wall[3] + 1.1 * (s->wall[4] - s->wall[3]) + 120); m[3] = (float)s->wall[5]; } else m[2] = m[3] = 0; }
    LOG("world3d: %d waterfalls in levels 3 - 4 (the finishes %d %d %d %d %d; %d pieces): %d %d %d %d %d %d %d %d", g_c3fallN, g_c3lvFin[1], g_c3lvFin[2], g_c3lvFin[3], g_c3lvFin[4], g_c3lvFin[5], c->n,
        g_c3fall[0], g_c3fall[1], g_c3fall[2], g_c3fall[3], g_c3fall[4], g_c3fall[5], g_c3fall[6], g_c3fall[7]); }
static double C3_FallNear(C3Course *c, double p, const RxAssets *ra)
{   int i; double b = 0; if (!g_c3FallTex || g_c3GroundTrack != 5 || !c->piece) return 0;
    C3_FallScan(c, (RxAssets *)ra);
    for (i = 0; i < g_c3fallN; i++) { double d = p < g_c3fall[i] ? g_c3fall[i] - p : p - (g_c3fall[i] + 2), t; if (d < 0) d = 0; t = 1 - (d - 4) / 12; if (t > 1) t = 1; if (t > b) b = t; }
    return b * b * (3 - 2 * b); }
static int C3_FallSite(C3Course *c, int k, RxAssets *ra)   /* the wall-site fall whose basin / bridge piece k is in (f - 1 .. f + 2), else -1 - the game only */
{   int i; if (!g_c3FallTex || g_c3GroundTrack != 5 || !c->piece || k < 0 || k >= c->n) return -1;
    C3_FallScan(c, ra);
    for (i = 0; i < g_c3fallN; i++) if (k >= g_c3fall[i] - 1 && k <= g_c3fall[i] + 2 && C3_FallLeft(ra, &c->piece[g_c3fall[i]].halfA, g_c3fall[i]) == 10) return g_c3fall[i];
    return -1; }
static void C3_FallBasinRow(C3Row *r, double e)   /* a row's ground from the road's edge out to the cliff's foot (left) / the drop's lip (right) e * C3_FALLB down */
{   double B = C3_FALLB * e; if (B <= 0) return;
    r->u[4] = r->u[6] - 8; r->h[4] = -B; r->h[3] = -B;
    if (!g_c3OldFall && r->u[2] + 14 < r->u[4]) r->u[3] = r->u[2] + 14;   /* (the face under the fall upright, its foot under the top - a notch in the cliff, the pieces either side its
                                                                     angled ends; the water falls clear of it: user 2026-12-13 "you're going to have to change the cliff face") */
    r->u[10] = r->u[8] + 8; r->h[10] = -B; r->h[11] = -B; }
static void C3_FallBasin(C3Course *c, int k, int h, C3Row *r0, C3Row *r1, RxAssets *ra)   /* (rows f .. f + 2 of a fall's: down - the pieces either side slope to it) */
{   int f, kk;
    if (h || c->piece[k].layout == 2) return;
    for (kk = k; kk <= k + 1; kk++) { f = C3_FallSite(c, kk, ra); if (f >= 0 && kk >= f && kk <= f + 2) C3_FallBasinRow(kk == k ? r0 : r1, 1.0); } }
static double C3_FallArch(C3Course *c, int k, RxAssets *ra, int f, double pp)   /* the bridge's arch at pp: 0 at its ends (f - 0.5, f + 2.5) .. 1 in the middle; -1 not a wall site's */
{   double t = (pp - (f - 0.5)) / 3.0; (void)k; if (g_c3OldFall || C3_FallSite(c, f, ra) != f) return -1; if (t < 0) t = 0; if (t > 1) t = 1; return sin(3.14159265 * t); }
static double C3_ArchY(double a) { return a < 0 ? -52 : -C3_FALLB + 14 + (C3_FALLB - 14 - 40) * a; }   /* (the arch's underside: at the water at its ends, 40 under the road in the middle) */
#include "fall_mesh.h"
/* the falling water of piece k (f: the fall's first) over its rocks (fall_mesh.h): two skins of it, the front one thin strands; rocks it breaks on, wet, and a heap of them at its foot.  X, T, B: the wall's lateral, the water's top and
   foot at the piece's two ends; from: where its curve over the edge ends */
static int g_c3FallRk0, g_c3FallRk1;   /* (the rocks' vertices: not water) */
static void C3_FallRocks(C3Course *c, int k, int f, const double *X, const double *T, const double *B, int ft, double v0)
{   enum { NC = (C3_FALLNX - 1) / 2 }; int i, j, l, q, half = k - f; int wf = c->nv, rf; double sc = c->L * 0.55; float P[4][3], uv[8];
    for (l = 0; l < 2; l++) for (i = 0; i < NC; i++) for (j = 0; j + 1 < C3_FALLNY; j++) {
        for (q = 0; q < 4; q++) { int ci = i + (q == 1 || q == 2), rj = j + (q < 2); double t = (double)ci / NC, w = (half * NC + ci) / (double)(C3_FALLNX - 1), y = rj / (double)(C3_FALLNY - 1), x0 = X[0] + (X[1] - X[0]) * t, yt = T[0] + (T[1] - T[0]) * t, yb = B[0] + (B[1] - B[0]) * t,
                off = k_c3FallOut[half * NC + ci][rj] * 0.001 * sc * (rj == 0 ? 0 : 1) + (l ? 18 + 26 * y : 0), v = v0 + (yt - yb) * y / 1700.0;
            C3_Point(c, k + t, x0 + off, yt + (yb - yt) * y, P[q]); uv[q * 2] = (float)(l ? 3.0 - w : w); uv[q * 2 + 1] = (float)(l ? v * 0.8 + 0.37 : v); }
        C3_QuadTint(c, P[0], P[1], P[2], P[3], 0xffffffffu, ft, uv, 0xffffffffu); }
    C3_Mark(c, wf, 0xe9);   /* (falling water - before the rocks) */
    g_c3BoWet = 0.62; rf = c->nv;
    for (i = 0; i < (int)(sizeof k_c3FallRock / sizeof k_c3FallRock[0]); i++) { double w = k_c3FallRock[i][0] * 0.001 - half, y = k_c3FallRock[i][1] / 3200.0, r = k_c3FallRock[i][2] * 0.001 * c->L * 0.8, x0, W = (half + w) * 0.5;
        if (w < 0 || w >= 1 || W < 0.2 || W > 0.8 || y < 0.3) continue; x0 = X[0] + (X[1] - X[0]) * w; if (r < 46) r = 46;   /* (behind the water only: down its sides they stood in a column) */
        C3_ForestBoulder(c, k + w, x0 - r * 0.45, T[0] + (B[0] - T[0]) * y - r * 0.7, r, (unsigned)(k * 31 + i) * 2654435761u); }
    for (i = 0; i < 11; i++) { unsigned h = (unsigned)(k * 97 + i) * 2654435761u; double w, r, x0, out; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;   /* (a tumble of them at its foot: most small, a big one or two, thinning out into the pool) */
        w = (h & 255) / 255.0; r = (h >> 8) % 100 < 18 ? 95 + (h >> 16) % 60 : 26 + (h >> 16) % 46; out = ((h >> 24) & 255) / 255.0; x0 = X[0] + (X[1] - X[0]) * w; C3_ForestBoulder(c, k + w, x0 + sc * 0.35 + out * out * 420, B[0] + 14 - r * 0.45, r, h); }
    g_c3BoWet = 1; g_c3FallRk0 = rf; g_c3FallRk1 = c->nv; }
#include "bridge_mesh.h"
static int C3_BridgeNew(const RxAssets *ra) { static int old = -1; if (old < 0) old = getenv("RR_OLDBRIDGE") != NULL; return !old && ra->tw0; }   /* (the concrete bridges from Blender - user 2026-12-27 "can you blender replace these bridges please?"; RR_OLDBRIDGE=1 as before) */
static void C3_Waterfalls(C3Course *c, int k, const RoadSection *s0, const RoadSection *s1, const C3Row *r0, const C3Row *r1, RxAssets *ra)
{   int i, f = -1, ft = g_c3FallTex - 1;
    if (c->piece[k].layout == 2) return;
    C3_FallScan(c, ra);
    for (i = 0; i < g_c3fallN && f < 0; i++) if (k >= g_c3fall[i] - 1 && k <= g_c3fall[i] + 2) f = g_c3fall[i];
    if (f < 0) return;
    if (k == f || k == f + 1) {   /* the fall (two pieces wide: f, f + 1), its pool, the spray at its foot, the stream */
        C3Fall F0, F1; int from; float A[3], B[3], CC[3], D[3], uv[8], ub[8]; double vB, ua = (k - f) * 0.5, ub2 = ua + 0.5;
        if (!C3_FallAt(ra, s0, k, r0, &F0) || !C3_FallAt(ra, s1, k + 1, r1, &F1)) return;
        if (C3_FallSite(c, k, ra) == f) {   /* (a wall site: the basin - the fall down into it, one sheet of water from the cliff's foot under the road to the drop's lip, then a curtain falling
                                               clear of the rock into the sea: user notes 2026-12-06 "under the bridge", "make the water fall more visible please") */
            C3Fall *FF[2] = { &F0, &F1 }; const RoadSection *SS[2] = { s0, s1 }; int q, lip;
            for (q = 0; q < 2; q++) { C3Fall *F = FF[q]; const RoadSection *s = SS[q];
                F->fh = -C3_FALLB; F->ph = -C3_FALLB;
                for (lip = 0; lip < F->n; lip++) if (F->rh[lip] >= -1) F->rh[lip] = -C3_FALLB + 22;
                if (s->wall[5] < -200 && F->n >= 2) { F->ru[F->n - 1] = s->wall[4] + 0.6 * fabs((double)s->wall[5]); F->rh[F->n - 1] = s->wall[5]; }
                if (!g_c3OldFall) F->fu = F->tu + 14; }   /* (the upright face's foot: C3_FallBasinRow) */
            {   int pf = c->nv; double xr0 = F0.n > 1 ? F0.ru[F0.n - 2] : s0->edgeR + 300, xr1 = F1.n > 1 ? F1.ru[F1.n - 2] : s1->edgeR + 300;   /* (the water: cliff foot -> the lip) */
                C3_Point(c, k, F0.fu + 20, -C3_FALLB + 22, A); C3_Point(c, k, xr0, -C3_FALLB + 22, B); C3_Point(c, k + 1, xr1, -C3_FALLB + 22, CC); C3_Point(c, k + 1, F1.fu + 20, -C3_FALLB + 22, D);
                if (g_c3OldFall) { uv[0] = 0; uv[1] = 0; uv[2] = 1; uv[3] = 0; uv[4] = 1; uv[5] = 1; uv[6] = 0; uv[7] = 1;
                    C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ra->ground0 + C3_GWATER, uv, 0xffffffffu); C3_QuadTint(c, B, A, D, CC, 0xffffffffu, ra->ground0 + C3_GWATER, uv, 0xffffffffu); C3_Mark(c, pf, 0xfd); }
                else {   /* (the falling water's own picture, running out from the cliff's foot to the lip - user 2026-12-13 "the water ... under the bridge should try to match it"; the
                            picture's solid middle across the two pieces, so no ragged edge between them) */
                    double wa = k == f ? 8.0 : 8.5, wb = k == f ? 8.5 : 9.0, vl = fabs(xr0 - F0.fu) / 1700.0; float ux[8];
                    ux[0] = (float)wa; ux[1] = 0; ux[2] = (float)wa; ux[3] = (float)vl; ux[4] = (float)wb; ux[5] = (float)vl; ux[6] = (float)wb; ux[7] = 0;
                    uv[0] = (float)wa; uv[1] = (float)vl; uv[2] = (float)wa; uv[3] = 0; uv[4] = (float)wb; uv[5] = 0; uv[6] = (float)wb; uv[7] = (float)vl;
                    C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ft, ux, 0xffffffffu); C3_Mark(c, pf, 0xe9); } }   /* (one skin each: drawn blended, both sides show) */
            F0.pu = F0.fu; F1.pu = F1.fu;   /* (no pool of its own: the sheet above) */
            if (F0.n >= 2) { F0.ru[0] = F0.ru[F0.n - 2]; F0.rh[0] = F0.rh[F0.n - 2]; F0.ru[1] = F0.ru[F0.n - 1]; F0.rh[1] = F0.rh[F0.n - 1]; F0.n = 2; }   /* (the stream: only the curtain) */
            if (F1.n >= 2) { F1.ru[0] = F1.ru[F1.n - 2]; F1.rh[0] = F1.rh[F1.n - 2]; F1.ru[1] = F1.ru[F1.n - 1]; F1.rh[1] = F1.rh[F1.n - 1]; F1.n = 2; }
            if (!g_c3OldFall) for (q = 0; q < 2; q++) { C3Fall *F = FF[q]; double x0, y0, dx, dy; int j;   /* (over the lip it curves away and down - leaving it level, falling ever
                                                                     steeper: a free fall's parabola to the sea, user 2026-12-13 "once the water naturally goes right off the cliff, it should also curve off") */
                if (F->n != 2 || F->rh[1] > F->rh[0] - 200) continue;
                x0 = F->ru[0]; y0 = F->rh[0]; dx = F->ru[1] - x0; dy = F->rh[1] - y0;
                if (SS[q]->wall[4] - x0 > 50) dx = 1.1 * (SS[q]->wall[4] - x0) + 60;   /* (tight to the rock: down to the sea just past the drop's foot, clear of its face all the way - user 2026-12-13 "tighten up that curve more ... or make it follow the cliff face") */
                for (j = 1; j <= 5; j++) { double t = j / 5.0; F->ru[j] = x0 + dx * t; F->rh[j] = y0 + dy * t * t; }
                F->n = 6; } }
        {   static int lg = -1, nl; if (lg < 0) lg = getenv("RR_FALLLOG") != NULL; if (lg && nl++ < 40) LOG("waterfall at %d: foot %.0f/%.0f top %.0f/%.0f pool %.0f/%.0f, stream %d points (%.0f/%.0f .. %.0f/%.0f), tex %d", k, F0.fu, F0.fh, F0.tu, F0.th, F0.pu, F0.ph, F0.n,
                F0.ru[0], F0.rh[0], F0.ru[F0.n - 1], F0.rh[F0.n - 1], ft); }   /* (test switch RR_FALLLOG=1) */
        from = c->nv;
        if (!g_c3OldFall && C3_FallSite(c, k, ra) == f) {   /* (a wall site, user 2026-12-13 drawing: the water comes over the top curving down, then falls straight - in front of the upright
                                                               face (C3_FallBasinRow) - into the basin, its foot hidden in the mist (world3d.inc W3FallMist)) */
            enum { NP = 9 }; double pu[2][NP], ph[2][NP], v0 = 0; C3Fall *FF[2] = { &F0, &F1 }; int q, j;
            for (q = 0; q < 2; q++) { const C3Fall *F = FF[q]; double R = 240, X = F->tu + 30, T = F->th + 70;
                pu[q][0] = X - R - 320; ph[q][0] = T + 50;
                for (j = 0; j <= 6; j++) { double a = 1.5708 * (1 - j / 6.0); pu[q][1 + j] = X - R + R * cos(a); ph[q][1 + j] = T - R + R * sin(a); }
                pu[q][NP - 1] = X; ph[q][NP - 1] = F->fh - 12; }
            for (j = 0; j + 1 < NP; j++) { if (j == NP - 2 && ra->boulderTex && !getenv("RR_FLATFALL")) { double XX[2], TT[2], BB[2]; for (q = 0; q < 2; q++) { XX[q] = pu[q][j]; TT[q] = ph[q][j]; BB[q] = ph[q][NP - 1]; } C3_FallRocks(c, k, f, XX, TT, BB, ft, v0); break; }   /* (over the rocks: user 2026-12-27 "fix 9 with blender maybe?"; RR_FLATFALL=1 as before) */
                double w = fabs(pu[0][j + 1] - pu[0][j]) + fabs(ph[0][j + 1] - ph[0][j]), v1 = v0 + w / 1700.0;   /* (one copy of the picture over 1700 down: drawn squashed the GPU took its small, blocky mips) */
                C3_Point(c, k, pu[0][j], ph[0][j], D); C3_Point(c, k + 1, pu[1][j], ph[1][j], CC); C3_Point(c, k + 1, pu[1][j + 1], ph[1][j + 1], B); C3_Point(c, k, pu[0][j + 1], ph[0][j + 1], A);
                uv[0] = (float)ua; uv[1] = (float)v1; uv[2] = (float)ub2; uv[3] = (float)v1; uv[4] = (float)ub2; uv[5] = (float)v0; uv[6] = (float)ua; uv[7] = (float)v0;
                ub[0] = (float)ub2; ub[1] = (float)v1; ub[2] = (float)ua; ub[3] = (float)v1; ub[4] = (float)ua; ub[5] = (float)v0; ub[6] = (float)ub2; ub[7] = (float)v0;
                C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ft, uv, 0xffffffffu);
                v0 = v1; } }
        else {
        C3_Point(c, k, F0.fu + 30, F0.fh - 12, A); C3_Point(c, k + 1, F1.fu + 30, F1.fh - 12, B);
        C3_Point(c, k + 1, F1.tu + 30, F1.th + 40, CC); C3_Point(c, k, F0.tu + 30, F0.th + 40, D);
        vB = (F0.th - F0.fh) / 420.0; if (vB < 1) vB = 1;
        uv[0] = (float)ua; uv[1] = (float)vB; uv[2] = (float)ub2; uv[3] = (float)vB; uv[4] = (float)ub2; uv[5] = 0; uv[6] = (float)ua; uv[7] = 0;
        ub[0] = (float)ub2; ub[1] = (float)vB; ub[2] = (float)ua; ub[3] = (float)vB; ub[4] = (float)ua; ub[5] = 0; ub[6] = (float)ub2; ub[7] = 0;
        C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ft, uv, 0xffffffffu); C3_QuadTint(c, B, A, D, CC, 0xffffffffu, ft, ub, 0xffffffffu); }
        if (g_c3FallRk1 > g_c3FallRk0 && g_c3FallRk0 >= from) { int q, e = c->nv; c->nv = g_c3FallRk0; C3_Mark(c, from, 0xe9); c->nv = e; for (q = g_c3FallRk1; q < e; q++) if ((c->v[q].rgba >> 24) == 0xff) c->v[q].rgba = (c->v[q].rgba & 0xffffffu) | 0xe9000000u; }
        else C3_Mark(c, from, 0xe9);
        g_c3FallRk0 = g_c3FallRk1 = 0;
        if (0 && ra->ncab) {   /* (the spray at its foot: the cloud picture, crossed - off: grey pixel blobs, the cloud's cut-out at this size) */
            int q, sf = c->nv; for (q = 0; q < 3; q++) { double pp = k + 0.2 + 0.3 * q, t = pp - k, x = F0.fu + (F1.fu - F0.fu) * t + 60, y = F0.fh + (F1.fh - F0.fh) * t - 30, hw = 260 + 60 * ((k + q) % 3), ht = 340 + 50 * (q & 1), dp = hw / c->L;
                static const float uc[8] = { 0, 1, 1, 1, 1, 0, 0, 0 };
                C3_Point(c, pp, x - hw, y, A); C3_Point(c, pp, x + hw, y, B); C3_Point(c, pp, x + hw, y + ht, CC); C3_Point(c, pp, x - hw, y + ht, D);
                C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ra->cab0 + C3C_CLOUD, uc, 0xfff4f4f4u); C3_QuadTint(c, B, A, D, CC, 0xffffffffu, ra->cab0 + C3C_CLOUD, uc, 0xfff4f4f4u);
                C3_Point(c, pp - dp, x, y, A); C3_Point(c, pp + dp, x, y, B); C3_Point(c, pp + dp, x, y + ht, CC); C3_Point(c, pp - dp, x, y + ht, D);
                C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ra->cab0 + C3C_CLOUD, uc, 0xfff4f4f4u); C3_QuadTint(c, B, A, D, CC, 0xffffffffu, ra->cab0 + C3C_CLOUD, uc, 0xfff4f4f4u); }
            C3_Mark(c, sf, C3_CUTV >> 24); }
        if (F0.pu - F0.fu > 60) {   /* (the pool: between the road side's edge and the cliff's foot - the sea's water) */
            int pf = c->nv; C3_Point(c, k, F0.fu + 30, F0.fh + 22, A); C3_Point(c, k, F0.pu - 20, F0.ph + 22, B); C3_Point(c, k + 1, F1.pu - 20, F1.ph + 22, CC); C3_Point(c, k + 1, F1.fu + 30, F1.fh + 22, D);
            uv[0] = 0; uv[1] = 0; uv[2] = 1; uv[3] = 0; uv[4] = 1; uv[5] = 1; uv[6] = 0; uv[7] = 1;
            C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ra->ground0 + C3_GWATER, uv, 0xffffffffu); C3_QuadTint(c, B, A, D, CC, 0xffffffffu, ra->ground0 + C3_GWATER, uv, 0xffffffffu); C3_Mark(c, pf, 0xfd); }
        from = c->nv;
        {   double v0 = 0; int j, nn = F0.n < F1.n ? F0.n : F1.n;   /* (the stream on past the road's right edge, over its side's ground and down a drop - the falling water, running out) */
            for (j = 0; j + 1 < nn; j++) { double w = fabs(F0.ru[j + 1] - F0.ru[j]) + fabs(F0.rh[j + 1] - F0.rh[j]), v1 = v0 + w / (g_c3OldFall ? 520.0 : 1700.0);
                if (w < 1) continue;
                int full = !g_c3OldFall && C3_FallSite(c, k, ra) == f;   /* (a wall site: the curtain as wide as the water under the bridge, f .. f + 2 - user 2026-12-13 "the exit waterfall needs to be wider") */
                double sa = full ? k : k == f ? k + 0.3 : k, sb = full ? k + 1 : k == f ? k + 1 : k + 0.7, za = k == f ? 0 : 0.5, zb = k == f ? 0.5 : 1, t0 = sa - k, t1 = sb - k;   /* (f + 0.3 .. f + 1.7: the two pieces' halves meet) */
                C3_Point(c, sa, F0.ru[j] + (F1.ru[j] - F0.ru[j]) * t0, F0.rh[j] + (F1.rh[j] - F0.rh[j]) * t0 + 5, A); C3_Point(c, sa, F0.ru[j + 1] + (F1.ru[j + 1] - F0.ru[j + 1]) * t0, F0.rh[j + 1] + (F1.rh[j + 1] - F0.rh[j + 1]) * t0 + 5, D);
                C3_Point(c, sb, F0.ru[j + 1] + (F1.ru[j + 1] - F0.ru[j + 1]) * t1, F0.rh[j + 1] + (F1.rh[j + 1] - F0.rh[j + 1]) * t1 + 5, CC); C3_Point(c, sb, F0.ru[j] + (F1.ru[j] - F0.ru[j]) * t1, F0.rh[j] + (F1.rh[j] - F0.rh[j]) * t1 + 5, B);
                uv[0] = (float)za; uv[1] = (float)v0; uv[2] = (float)zb; uv[3] = (float)v0; uv[4] = (float)zb; uv[5] = (float)v1; uv[6] = (float)za; uv[7] = (float)v1;
                ub[0] = (float)zb; ub[1] = (float)v0; ub[2] = (float)za; ub[3] = (float)v0; ub[4] = (float)za; ub[5] = (float)v1; ub[6] = (float)zb; ub[7] = (float)v1;
                C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ft, uv, 0xffffffffu);
                v0 = v1; } }
        C3_Mark(c, from, 0xe9); }
    {   /* the bridge's parapets: f - 0.5 .. f + 2.5, both road edges - posts and a wall, piers at the ends */
        double p0 = f - 0.5 > k ? f - 0.5 : k, p1 = f + 2.5 < k + 1 ? f + 2.5 : k + 1, pp; int sd, nb = C3_BridgeNew(ra);
        if (nb && k == f) for (sd = 0; sd < 2; sd++) { C3Cab B; static const unsigned tn[4] = { 0xffffffu, 0xffffffu, 0xffffffu, 0xffffffu }; double W = 3 * c->L; float o0[3], o1[3];   /* (its three pieces with its first whole one) */
            memset(&B, 0, sizeof B); B.c = c; B.sg = sd ? 1 : -1; B.p0 = f - 0.5; B.uf = sd ? s0->edgeR : s0->edgeL; B.gk = -1; g_c3CabRoad = 2; g_c3CabU = 0; g_c3CabY0 = 0; g_c3CabY1 = 0; (void)o0; (void)o1;
            C3_Tw(&B, C3_BHN(k_c3Tw_railing), 0, W / 1440, 1, tn, NULL, 0, 0, 0); if (C3_FallSite(c, k, ra) == f) C3_Tw(&B, C3_BHN(k_c3Tw_arch), 0, W / 1440, 1, tn, NULL, 0, 0, 0);
            g_c3CabRoad = 0; }
        for (sd = 0; sd < 2; sd++) { double u = sd ? s0->edgeR + 16 : s0->edgeL - 16;
            for (pp = p0; pp + 0.01 < p1; pp += 0.125) { double hl = (p1 - pp < 0.125 ? p1 - pp : 0.125) * 0.5;
                double ar = C3_FallArch(c, k, ra, f, pp + hl), rs = ar > 0 ? 30 * ar : 0;   /* (a wall site: an arch - user 2026-12-13 "make the bridge arc a little bit ... like water is going under it") */
                C3_Obst(c, pp + hl, u, 26); if (nb && C3_FallSite(c, k, ra) == f) continue; if (nb) { C3_PBox(c, pp + hl, u, -52, hl * c->L, 9, 50, 0xff9a9ea2u); continue; } C3_PBox(c, pp + hl, u, -2, hl * c->L, 11, 64 + rs, 0xffb0b4b8u);   /* (the parapet solid) */ C3_PBox(c, pp + hl, u, 62 + rs, hl * c->L, 15, 10, 0xffc8ccd0u);
                if (C3_FallSite(c, k, ra) == f) { double yb = ar >= 0 && !g_c3OldFall ? C3_ArchY(ar) : -52; C3_PBox(c, pp + hl, u, yb, hl * c->L, 9, -yb, 0xff9a9ea2u); } }   /* (a wall site: the deck's edge beam / the arch's
                                                                     spandrel, the water below it) */
            if (!nb && p0 == f - 0.5) C3_PBox(c, p0 + 0.03, u, -2, 0.03 * c->L, 22, 96, 0xff9ca0a4u);
            if (!nb && p1 == f + 2.5) C3_PBox(c, p1 - 0.03, u, -2, 0.03 * c->L, 22, 96, 0xff9ca0a4u); }
        if (C3_FallSite(c, k, ra) == f && p1 > p0) {   /* (the deck's underside: in shadow over the water) */
            float A[3], B[3], CC[3], D[3]; double q0, q1;
            for (q0 = p0; q0 + 0.01 < p1; q0 = q1) { double y0, y1; q1 = q0 + 0.125 < p1 ? q0 + 0.125 : p1;   /* (along the arch: its curve) */
                y0 = g_c3OldFall ? -52 : C3_ArchY(C3_FallArch(c, k, ra, f, q0)); y1 = g_c3OldFall ? -52 : C3_ArchY(C3_FallArch(c, k, ra, f, q1));
                C3_Point(c, q0, s0->edgeL - 10, y0, A); C3_Point(c, q0, s0->edgeR + 10, y0, B); C3_Point(c, q1, s1->edgeR + 10, y1, CC); C3_Point(c, q1, s1->edgeL - 10, y1, D);
                C3_Quad(c, A, B, CC, D, 0xff2a2c30u); C3_Quad(c, B, A, D, CC, 0xff2a2c30u); } } }
}
/* a stream under a little wooden bridge (user, 2026-12-05 "in level 3 can you put a section with a stream please that goes from the right side to the left side divided by a small
   wooden bridge"): Napa Valley (track 4), the game only, once in level 3's stretch (C3_LevelOf; no markers: 45 .. 60 % of the course) - the first piece past its middle on a single
   road with terrain both sides, nearly straight and flat out to P2 (|h| < 260).  The water a ribbon on the ground both sides (the sea's water picture, vertex alpha 253), from the
   far right out to the far left across the road at about f + 0.5, meandering a little, muddy banks and a few stones; the road over it a plank deck between timber railings on posts.
   Test switches RR_STREAMAT=<piece> (put it there), RR_NOSTREAM=1 (none) */
#define C3_STREAMW 500.0   /* the water's width (units, along the road) */
#define C3_BRIDGEH 0.75    /* the bridge: the stream's middle (f + 0.5) +- this many pieces */
static int g_c3strN = -1, g_c3str[2], g_c3strCn = -1, g_c3strTk = -1;   /* (kept per course length and track: the whole course and the live stretch share it) */
static int C3_StreamOK(const C3Course *c, const RxAssets *ra, int k, int lax)   /* piece k can take a stream: single road +-15, terrain both sides, flat to P2 (lax: fairly), nearly straight */
{   int j; double turn = 0;
    if (k < 20 || k + 20 >= c->n || !c->frame || C3_NearFinish(c, k, 30)) return 0;
    for (j = -15; j <= 15; j++) if (c->piece[k + j].layout == 2) return 0;
    for (j = k - 2; j <= k + 3; j++) { const RoadSection *s = &c->piece[j].halfA; C3Row r; int i;
        if (s->kind != SEC_PROFILE || C3_SideKind(ra, s, j, 0, 0) != SEC_PROFILE || C3_SideKind(ra, s, j, 0, 1) != SEC_PROFILE) return 0;
        C3_SectionAt(ra, s, j, 0, 0, &r); for (i = 2; i <= C3_NP - 3; i++) if (fabs(r.h[i]) > (lax ? 700 : 260)) return 0; }
    for (j = k - 4; j <= k + 4; j++) turn += fabs(C3_SgTurn(c, c->frame, j));
    return turn <= (lax ? 16 : 6) * 0.01745; }
static int C3_StreamNear1(const C3Course *c, const RxAssets *ra, int want, int lo, int hi, int avoid, int lax)   /* the suitable piece nearest want in lo .. hi, 60 or more from avoid; -1 none */
{   int d; for (d = 0; d <= hi - lo; d++) { int s; for (s = 0; s < 2; s++) { int k = want + (s ? -d : d); if (k >= lo && k <= hi && (avoid < 0 || abs(k - avoid) >= 60) && C3_StreamOK(c, ra, k, lax)) return k; } } return -1; }
static int C3_StreamNear(const C3Course *c, const RxAssets *ra, int want, int lo, int hi, int avoid)   /* strict first, then fairly flat / straight */
{   int k = C3_StreamNear1(c, ra, want, lo, hi, avoid, 0); return k >= 0 ? k : C3_StreamNear1(c, ra, want, lo, hi, avoid, 1); }
static int C3_StreamSites(const C3Course *c, const RxAssets *ra, const int **site)   /* the streams' pieces (f: the water across f + 0.5): in level 3's stretch nearest its middle, and
                                                                     one between levels 3 and 4 - nearest 30 pieces past level 3's finish (user, 2026-12-05 "can you put another stream/river and
                                                                     bridge between Level 3 and 4") */
{   *site = g_c3str;
    if (g_c3strCn == c->n && g_c3strTk == g_c3GroundTrack && g_c3strN >= 0) return g_c3strN;
    g_c3strCn = c->n; g_c3strTk = g_c3GroundTrack; g_c3strN = 0;
    if (getenv("RR_NOSTREAM") || g_c3GroundTrack != 4 || !ra || ra->nground <= C3_GWATER) return 0;
    if (getenv("RR_STREAMAT")) { g_c3str[0] = atoi(getenv("RR_STREAMAT")); return g_c3strN = 1; }
    (void)C3_LevelOf(c, 0);
    {   int l3 = g_c3lvFin[2], f3 = g_c3lvFin[3], f4 = g_c3lvFin[4], a, b;
        if (l3 < 0 || f3 <= l3) { l3 = c->n * 45 / 100; f3 = c->n * 60 / 100; }
        if (f4 <= f3) f4 = -1;   /* (a level 3 race: no level 4 - no second stream past its finish) */
        if (getenv("RR_STREAMLOG")) { int k, n = 0, fst = -1, lst = -1; for (k = l3; k < f4; k++) if (C3_StreamOK(c, ra, k, 0)) { n++; if (fst < 0) fst = k; lst = k; }
            LOG("world3d: stream sites possible %d (%d .. %d) - course %p n %d frame %p", n, fst, lst, (const void *)c, c->n, (const void *)c->frame); }   /* (test switch RR_STREAMLOG=1) */
        a = C3_StreamNear(c, ra, (l3 + f3) / 2, l3 + 40, f3 - 120, -1);   /* (120 short of the finish: a level 3 race's course ends there, laid out its own way) */
        b = f4 > 0 ? C3_StreamNear(c, ra, f3 + 30, f3 + 10, f4 - 120, a) : -1;
        if (a >= 0) g_c3str[g_c3strN++] = a; if (b >= 0) g_c3str[g_c3strN++] = b;
        LOG("world3d: %d stream(s) under wooden bridges: pieces %d %d (level 3: %d .. %d, level 4 to %d)", g_c3strN, a, b, l3, f3, f4); }
    return g_c3strN; }
static int C3_StreamSite(const C3Course *c, const RxAssets *ra, int k)   /* the stream whose site is nearest k, -1 none */
{   const int *s; int n = C3_StreamSites(c, ra, &s), i, best = -1; for (i = 0; i < n; i++) if (best < 0 || abs(s[i] - k) < abs(best - k)) best = s[i]; return best; }
static int C3_OnWoodBridge(const C3Course *c, const RxAssets *ra, double kp)   /* 1: piece position kp is on a wooden bridge's deck */
{   int f = C3_StreamSite(c, ra, (int)kp); return f >= 0 && fabs(kp - (f + 0.5)) <= C3_BRIDGEH; }
static void C3_Stream(C3Course *c, int k, const RoadSection *s0, const C3Row *r0, const C3Row *r1, RxAssets *ra)
{   int f = C3_StreamSite(c, ra, k), sd, i, from; double sa, sb, mid, w2 = C3_STREAMW * 0.5 / c->L;
    if (f < 0 || k < f - 1 || k > f + 1 || c->piece[k].layout == 2) return;
    if (k == f) {   /* the water and its banks, each side from the road's edge out (row points 5 .. 0 / 9 .. 14), along f + 0.5 give or take a meander */
        for (sd = 0; sd < 2; sd++) for (i = 0; i < 5; i++) {
            int a = sd ? 9 + i : 5 - i, b = sd ? 10 + i : 4 - i, lay; float A[3], B[3], CC[3], D[3], uv[8];
            for (lay = 0; lay < 2; lay++) {   /* (0: the muddy bank, wider and lower; 1: the water) */
                double ua0 = r0->u[a], ub0 = r0->u[b], ua1 = r1->u[a], ub1 = r1->u[b], m0, m1, ha, hb, ex = lay ? 0 : 70.0 / c->L, y = lay ? 6 : 3;
                m0 = 0.5 + 0.05 * sin(ua0 / 2600.0 + 0.7); m1 = 0.5 + 0.05 * sin(ub0 / 2600.0 + 0.7);   /* (the meander: where the water's middle is along the piece) */
                sa = m0 - w2 - ex; sb = m0 + w2 + ex; mid = m1;
#define C3_SLERP(r0v, r1v, t) ((r0v) + ((r1v) - (r0v)) * (t))
                ha = C3_SLERP(r0->h[a], r1->h[a], m0); hb = C3_SLERP(r0->h[b], r1->h[b], m1);
                C3_Point(c, k + sa, C3_SLERP(ua0, ua1, sa), ha + y, A); C3_Point(c, k + m1 - w2 - ex, C3_SLERP(ub0, ub1, mid), hb + y, B);
                C3_Point(c, k + m1 + w2 + ex, C3_SLERP(ub0, ub1, mid), hb + y, CC); C3_Point(c, k + sb, C3_SLERP(ua0, ua1, sb), ha + y, D);
#undef C3_SLERP
                if (lay) { from = c->nv; uv[0] = (float)(ua0 / 900.0); uv[1] = 0; uv[2] = (float)(ub0 / 900.0); uv[3] = 0; uv[4] = uv[2]; uv[5] = 0.3f; uv[6] = uv[0]; uv[7] = 0.3f;
                    C3_QuadTint(c, A, B, CC, D, 0xffffffffu, ra->ground0 + C3_GWATER, uv, 0xffffffffu); C3_QuadTint(c, B, A, D, CC, 0xffffffffu, ra->ground0 + C3_GWATER, uv, 0xffffffffu); C3_Mark(c, from, 0xfd); }
                else { C3_Quad(c, A, B, CC, D, 0xff2c4a5eu); C3_Quad(c, B, A, D, CC, 0xff2c4a5eu); } } }
        for (i = 0; i < 10; i++) {   /* stones along the banks */
            unsigned rr = (unsigned)(f * 31 + i) * 2654435761u; int side = i & 1, pt = side ? 10 + (int)((rr >> 8) % 4) : 4 - (int)((rr >> 8) % 4);
            double u = r0->u[pt] + ((int)((rr >> 12) % 400) - 200), y = r0->h[pt], pp = k + 0.5 + ((rr >> 20) & 1 ? 1 : -1) * (w2 + 40.0 / c->L);
            C3_Rock(c, pp, u, y - 4, 14 + (rr >> 24) % 16, rr, 0xff8a9298u, ra->rockTex); } }
    {   /* the bridge: f + 0.5 +- C3_BRIDGEH (cut to this piece) - a plank deck over the road, timber railings on posts along both edges, a stout post at each end */
        double p0 = f + 0.5 - C3_BRIDGEH, p1 = f + 0.5 + C3_BRIDGEH, a = p0 > k ? p0 : k, b = p1 < k + 1 ? p1 : k + 1, pp, el = s0->edgeL - 30, er = s0->edgeR + 30, lw = 34.0 / c->L; int n = 0;
        if (b <= a) return;
        for (pp = a; pp + 1e-6 < b; pp += lw, n++) { double e = pp + lw < b ? pp + lw : b; float A[3], B[3], CC[3], D[3]; unsigned col = (n % 3) == 0 ? 0xff2e4a66u : (n % 3) == 1 ? 0xff38587au : 0xff33506eu;
            C3_Point(c, pp, el, 3, A); C3_Point(c, pp, er, 3, B); C3_Point(c, e - 2.0 / c->L, er, 3, CC); C3_Point(c, e - 2.0 / c->L, el, 3, D);
            C3_Quad(c, A, B, CC, D, col); C3_Quad(c, D, CC, B, A, col); }   /* (the planks, across: three browns, a dark seam between) */
        for (sd = 0; sd < 2; sd++) { double u = sd ? er + 8 : el - 8;
            for (pp = a; pp + 1e-6 < b; pp += 0.2) C3_PBox(c, pp, u, -10, 7, 7, 88, 0xff2a425au);   /* (posts) */
            C3_PBox(c, (a + b) * 0.5, u, 70, (b - a) * c->L * 0.5, 6, 9, 0xff3a5c80u); C3_PBox(c, (a + b) * 0.5, u, 38, (b - a) * c->L * 0.5, 5, 7, 0xff34526eu);   /* (top rail, mid rail) */
            C3_PBox(c, (a + b) * 0.5, u, -4, (b - a) * c->L * 0.5, 9, 10, 0xff28405au);   /* (the edge beam) */
            if (a == p0) C3_PBox(c, p0 + 6.0 / c->L, u, -10, 11, 11, 110, 0xff243a52u);
            if (b == p1) C3_PBox(c, p1 - 6.0 / c->L, u, -10, 11, 11, 110, 0xff243a52u); } }
}
/* Napa Valley's fields (user, 2026-12-05 "level 2 can you do like fields of vine branches randomly please / level 4 can you do flower fields please randomly"): the game only, on
   terrain sides (no buildings, single road), by the dice in blocks of C3_FIELDBLK pieces a side - level 2's stretch (C3_LevelOf) vineyards: hedge rows of vines on posts every
   C3_VINEROW; level 4's flower fields: low rows of one colour a field.  From the verge's end (P0) out to P2's, following the ground; not near a finish or the stream.
   Test switch RR_NOFIELDS=1 (none) */
#define C3_FIELDBLK 26
#define C3_VINEROW 260.0
#define C3_FLOWROW 200.0
static unsigned C3_FieldRoll(int blk, int sd) { unsigned r = (unsigned)blk * 2246822519u ^ (sd ? 0x9e3779b9u : 0x85ebca6bu); r ^= r >> 15; r *= 2654435761u; r ^= r >> 13; return r; }
static int C3_FieldAt(C3Course *c, const RxAssets *ra, int k, int sd)   /* 0 none, 1 vines, 2 + n flowers of colour n */
{   int lv, blk, s; unsigned r; const RoadSection *q;
    if (k < 0 || k >= c->n || c->piece[k].layout == 2 || (lv = C3_LevelOf(c, k)) != 2 && lv != 4) return 0;
    q = &c->piece[k].halfA;
    if (q->kind != SEC_PROFILE || C3_SideKind(ra, q, k, 0, sd) != SEC_PROFILE || C3_SideBld(ra, q, k, 0, sd) || C3_NearFinish(c, k, 12)) return 0;
    if ((s = C3_StreamSite(c, ra, k)) >= 0 && abs(k - s) < 4) return 0;
    blk = k / C3_FIELDBLK; r = C3_FieldRoll(blk, sd);
    if (r % 100 >= 55 || k % C3_FIELDBLK == C3_FIELDBLK - 1) return 0;   /* (about half the blocks; a piece's gap between fields) */
    return lv == 2 ? 1 : 2 + (int)((r >> 9) % 6); }
static double C3_RowGround(const C3Row *r, double x)   /* the row's ground height at lateral x (between its points) */
{   int i; for (i = 0; i + 1 < C3_NP; i++) { double a = r->u[i], b = r->u[i + 1]; if ((x >= a && x <= b) || (x <= a && x >= b)) return fabs(b - a) < 1 ? r->h[i] : r->h[i] + (r->h[i + 1] - r->h[i]) * (x - a) / (b - a); }
    return x < r->u[0] ? r->h[0] : r->h[C3_NP - 1]; }
static int C3_FieldPic(const RxAssets *ra, int t)   /* 1: field sprite texture t has a picture (hd\fields loaded - not the clear stand-in) */
{   static const void *seen[C3C_NTEX - C3C_VINE0]; static int has[C3C_NTEX - C3C_VINE0]; int i = t - ra->cab0 - C3C_VINE0;
    if (ra->ncab < C3_NCABCODE || i < 0 || i >= C3C_NTEX - C3C_VINE0 || t >= ra->ntex || !ra->tex[t].gen) return 0;
    if (seen[i] != (const void *)ra->tex[t].gen) { const unsigned *px = (const unsigned *)ra->tex[t].gen; int n, w = ra->tex[t].w * ra->tex[t].h; seen[i] = px; has[i] = 0; for (n = 0; n < w && !has[i]; n++) if (px[n] >> 24) has[i] = 1; }
    return has[i]; }
/* a marsh sprite (hd\fields\MARSH0 .. 3.png, Fooocus: user 2026-12-15 "tuffs and other sprites of your choosing you might need ot make some"): kind 0 cattails, 1 reeds, 2 a dead
   snag, 3 sedge - standing at (pp, x) on y, its size and side by the dice h; none without the picture */
static void C3_MarshSprite(C3Course *c, double pp, double x, double y, int kind, unsigned h, const RxAssets *ra)
{   static const double ht[11] = { 150, 170, 420, 85, 1750, 1450, 1500, 230, 105, 230, 170 }; int tt; float un;   /* (4 .. 6: the swamp trees - C3_MarshTrees; 7 .. 10: an alligator, a heron,
                                                                     an old rowboat, a mossy log - C3_MarshProps) */
    {   static int off = -1; if (off < 0) off = getenv("RR_NOMARSHSPR") != NULL; if (off) return; }
    if (!ra || kind < 0 || kind > 10) return;
    tt = ra->cab0 + (kind < 4 ? C3C_MRS0 + kind : kind < 7 ? C3C_TRE0 + kind - 4 : C3C_PROP0 + kind - 7);
    {   static int said; if (!said) { said = 1; LOG("world3d: marsh sprite kind %d tex %d of %d, ncab %d, gen %p, pic %d", kind, tt, ra->ntex, ra->ncab, tt < ra->ntex ? (const void *)ra->tex[tt].gen : NULL, C3_FieldPic(ra, tt)); } }
    if (!C3_FieldPic(ra, tt)) return;
    un = (float)(ht[kind] * (0.75 + ((h >> 20) % 50) / 100.0) / 256.0); if (kind >= 7 && getenv("RR_MARSHPROPLOG")) { static int q; if (q++ < 4) LOG("marshsprite: kind %d tt %d at %.2f x %.0f y %.0f unit %.3f tex %dx%d", kind, tt, pp, x, y, un, ra->tex[tt].w, ra->tex[tt].h); }
    C3_Billboard(c, pp, x, y, tt, ra->tex[tt].w / 2, ra->tex[tt].h - 1, un, (int)((h >> 3) & 1), ra); }
/* the marsh's swamp trees (user, 2026-12-15 "can we put trees on the surrounding edges p3 etc? like swamp trees?"): beyond the side's outer edge (u, the row's last point; sg the
   side), standing in the water at wl - a few scattered near, a treeline further out; cypress mostly, some dead, some tupelo.  RR_NOMARSHSPR=1 none */
static void C3_MarshTrees(C3Course *c, int k, double ua, double ub, double wa, double wb, double sg, double reach, const RxAssets *ra)
{   unsigned s = (unsigned)k * 2654435761u ^ (sg > 0 ? 0x7f4a7c15u : 0x1b873593u); int j, n;
    s ^= s >> 15; s *= 2246822519u;
    n = getenv("RR_OLDMARSHWALL") ? (int)((s >> 8) % 4) : 2 + (int)((s >> 8) % 4);   /* (inside the wall 2 .. 5 - user 2026-12-15 "can you put more trees please"; before it 0 .. 3 a piece a side, 1.5 - note 2972 "50% more ... and bring them abit closer to the road"; 2 .. 4 stood as a wall of forest hiding the marsh) */
    for (j = 0; j < n; j++) { double f, pp, d, x, y; unsigned h; int kind;
        s = s * 1664525u + 1013904223u; f = (s >> 8) / 16777216.0; s = s * 1664525u + 1013904223u; pp = k + 0.02 + 0.96 * ((s >> 8) / 16777216.0); h = s * 2246822519u;
        d = (h >> 24) < 70 ? 1100 + 2400 * f : 3500 + 8000 * f;   /* (a few near - standing in the water only, never an avenue along the road on the land - the rest a loose treeline) */
        if (!getenv("RR_OLDMARSHWALL")) d = -1800 + (reach + 1350 > 300 ? reach + 1350 : 300) * f;   /* (2026-12-15 "bring the walls/ trees in closer to the road": the wall just past P3, the trees in the water inside it, from 1800 inside P3) */   /* (all between P3 and the wall, the wall 30 % nearer the road: "close the gap between the walls and the road by 30%") */
        else if (d < 3500 && d > reach - 300) continue;
        x = ua + (ub - ua) * (pp - k) + sg * d; y = wa + (wb - wa) * (pp - k) - 20;
        kind = (h >> 5) % 10; kind = kind < 6 ? 4 : kind < 8 ? 6 : 5;
        C3_MarshSprite(c, pp, x, y, kind, h, ra); } }
/* the marsh's props (user, 2026-12-15 at 3056 "can you make some crocodile sprites and put them on the sides of the road please just rarely in the marsh. put more props on the
   sides of the roads too please. make up some suitable props"): fields\SWPROP0 .. 3.png - on the grass strip outside the rail (P0: row points 3 .. 4 left, 10 .. 11 right) an
   alligator now and then (1 piece side in 40) and a mossy log (1 in 14); out in the water (P1 .. P3) a heron (1 in 9) and an old rowboat (1 in 45).  RR_NOMARSHPROPS=1 none */
static void C3_MarshProps(C3Course *c, int k, const C3Row *r0, int side, const RxAssets *ra)
{   unsigned s = (unsigned)k * 2654435761u ^ (side ? 0x9e3779b9u : 0x85ebca6bu); int a = side ? 10 : 4, b = side ? 11 : 3, e = side ? 14 : 0; double sg = side ? 1 : -1;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOMARSHPROPS") != NULL; if (off) return; }
    if (getenv("RR_MARSHPROPLOG")) { static int n; if (n++ < 3) { int t = ra ? ra->cab0 + C3C_PROP0 : -1; LOG("marshprops: k %d side %d tex %d of %d, ncab %d, pic %d, strip %.0f", k, side, t, ra ? ra->ntex : 0, ra ? ra->ncab : 0, ra ? C3_FieldPic(ra, t) : -1, fabs(r0->u[side ? 11 : 3] - r0->u[side ? 10 : 4])); } }
    s ^= s >> 15; s *= 2246822519u; s ^= s >> 13;
    {   static int all = -1; if (all < 0) all = getenv("RR_MARSHPROPALL") != NULL; if (all) s = (k & 1) ? 0 : 7u << 7;   /* (test switch: a croc / a log on every strip, a heron in the water) */ }
    if (fabs(r0->u[b] - r0->u[a]) > 200) {   /* (the strip: a croc, a log - lying across it, its middle) */
        double x = r0->u[a] + (r0->u[b] - r0->u[a]) * (0.35 + 0.3 * ((s >> 4) % 100) / 100.0), y = (r0->h[a] + r0->h[b]) * 0.5;
        if (s % 40 == 0) C3_MarshSprite(c, k + 0.3 + 0.4 * ((s >> 12) % 100) / 100.0, x, y - 4, 7, s * 2654435761u, ra);
        else if ((s >> 7) % 14 == 0) C3_MarshSprite(c, k + 0.3 + 0.4 * ((s >> 12) % 100) / 100.0, x, y - 6, 10, s * 2246822519u, ra); }
    if ((s >> 17) % 9 == 0 || (s >> 21) % 45 == 0 || getenv("RR_MARSHPROPALL")) { int boat = (s >> 21) % 45 == 0, i0 = side ? 11 : 3, i1 = side ? 13 : 1; double x = r0->u[i0] + (r0->u[i1] - r0->u[i0]) * (0.1 + 0.8 * ((s >> 3) % 100) / 100.0), y = r0->wl[side];   /* (out in the
                                                                     water: P1 .. P2, near enough to be seen) */
        if (fabs(x) > 1200 && (r0->wm[side] & 0x0e)) C3_MarshSprite(c, k + 0.2 + 0.6 * ((s >> 9) % 100) / 100.0, x, y - (boat ? 30 : 6), boat ? 9 : 8, s * 374761393u, ra); } }
/* the swamp's wall of trees (user, 2026-12-15 "can you surround the swamp with a wall of trees please p3 on both sides to give it more depth"; at 3520 "put the swamp wall there please
   and obscure the space with trees and swamp trees on both sides"): an upright strip of fields\SWWALL.png (bald cypress with moss, its top ragged against the sky) C3_MARSHWALLD out from
   the row's outer edge (P3), from b0 / b1 (the water's level, or the land's) C3_MARSHWALLH up, both faces.  RR_OLDMARSHWALL=1: none */
static void C3_MarshWall(C3Course *c, int k, const C3Row *r0, const C3Row *r1, int side, double b0, double b1, const RxAssets *ra)
{   float P[2][2][3], uv[8]; int rr; double rep, sg = side ? 1 : -1;
    {   static int off = -1; if (off < 0) off = getenv("RR_OLDMARSHWALL") != NULL; if (off) return; }
    if (!ra || !ra->ncab) return;
    for (rr = 0; rr < 2; rr++) { const C3Row *R = rr ? r1 : r0; double u = R->u[side ? 14 : 0] + sg * C3_MARSHWALLD, b = (rr ? b1 : b0) - 40, tp = R->h[7] + C3_MARSHWALLH - 100;   /* (its top level: the road's
                                                                     height + C3_MARSHWALLH, not the ground's - on a hill it stood up in steps, sky under it: user 2026-12-15 "level the wall here and close the gap") */
        if (!getenv("RR_OLDWALLLEVEL")) { if (R->h[side ? 14 : 0] < b + 40) b = R->h[side ? 14 : 0] - 40; b -= 400; if (b > tp - 600) b = tp - 600; } else tp = b + C3_MARSHWALLH;   /* (its foot well into the ground) */
        C3_Point(c, k + rr, u, b, P[rr][0]); C3_Point(c, k + rr, u, tp, P[rr][1]); }
    rep = c->L / (2.0 * C3_MARSHWALLH);   /* (the picture 2 : 1) */
    uv[0] = (float)fmod(k * rep, 64.0); uv[1] = 1; uv[2] = uv[0] + (float)rep; uv[3] = 1; uv[4] = uv[2]; uv[5] = 0; uv[6] = uv[0]; uv[7] = 0;
    C3_QuadTint(c, P[0][0], P[1][0], P[1][1], P[0][1], 0xffffffffu, ra->cab0 + C3C_SWWALL, uv, C3_CUTV);
    C3_QuadTint(c, P[1][0], P[0][0], P[0][1], P[1][1], 0xffffffffu, ra->cab0 + C3C_SWWALL, uv, C3_CUTV); }
/* the marsh's land sides (no water on its cells - row wm bits 0 .. 3): swamp trees on P1 .. P3 (note 2026-12-15 Peninsula 3610 "put trees on the right hand side of the road p1-p3 please") - row points
   11 .. 14 on the right, 0 .. 3 on the left, on the ground as it lies */
/* a dirt mound on the marsh's land (user, 2026-12-15 at 3520 "alternate brown tuffs too and dirty mounds here"): seven-sided, r wide, low - LOG YARD's mud, dark */
static void C3_DirtMound(C3Course *c, double pp, double x, double y, double r, unsigned s, const RxAssets *ra)
{   float P8[7][3], I8[7][3], T[3], uv[8]; double top = 45 + 70 * ((s >> 4) % 100) / 100.0, rep = r / 260.0; int q, t;
    if (!ra || ra->nground <= C3_GLOGYARD) return;
    t = ra->ground0 + C3_GLOGYARD;
    for (q = 0; q < 7; q++) { double an = q * 0.8975979 + (s % 7) * 0.1, rq = r * (0.7 + 0.3 * (((s >> (q * 3)) & 7) / 7.0));
        C3_Point(c, pp + rq * cos(an) / c->L, x + rq * sin(an), y - 15, P8[q]); C3_Point(c, pp + rq * 0.55 * cos(an) / c->L, x + rq * 0.55 * sin(an), y + top * 0.8, I8[q]); }
    C3_Point(c, pp, x, y + top, T);
    uv[0] = 0; uv[1] = 0; uv[2] = (float)rep; uv[3] = 0; uv[4] = (float)rep; uv[5] = (float)(rep * 0.4); uv[6] = 0; uv[7] = (float)(rep * 0.4);
    for (q = 0; q < 7; q++) C3_QuadTint(c, P8[(q + 1) % 7], P8[q], I8[q], I8[(q + 1) % 7], 0xff6a7a86u, t, uv, 0xff4a5a6au);
    uv[4] = (float)(rep * 0.5); uv[5] = (float)rep; uv[6] = (float)(rep * 0.5); uv[7] = (float)rep;
    for (q = 0; q < 7; q++) C3_QuadTint(c, I8[(q + 1) % 7], I8[q], T, T, 0xff6a7a86u, t, uv, 0xff52626eu); }
static void C3_MarshLandTrees(C3Course *c, int k, const C3Row *r0, int side, const RxAssets *ra)
{   unsigned s = (unsigned)k * 2246822519u ^ (side ? 0x6a09e667u : 0x3c6ef372u); int j, n, lo = side ? 11 : 0, hi = side ? 14 : 3;
    double w = fabs(r0->u[hi] - r0->u[lo]);
    if (w < 300) return;
    s ^= s >> 15; s *= 2654435761u;
    n = (s >> 8) % 8 == 0 ? 1 : 0;   /* (one in eight pieces: the pieces are short - 0.43 a piece stood as an avenue along the road) */
    if (k >= C3_MARSHEND && !getenv("RR_OLDMARSHEND")) n = 2 + (int)((s >> 12) % 2);
    if (k >= C3_MARSH1 - 30 && !getenv("RR_OLDMARSHEND")) n = (int)((s >> 12) % 100) < (C3_MARSH1 - k) * 3 ? 1 : 0;   /* (thinning out over the last 30 pieces: a break before the beach - note 3623 "its a really harsh transition") */   /* (past the water, to the level's end: the space filled - user, 3520 "it looks too bare naked") */
    for (j = 0; j < n; j++) { double f, x, y, t; unsigned h; int i, kind;
        s = s * 1664525u + 1013904223u; f = (k >= C3_MARSHEND ? 0.2 : 0.6) + (k >= C3_MARSHEND ? 0.78 : 0.38) * ((s >> 8) / 16777216.0); h = s * 2246822519u;   /* (towards P3, back from the road) */
        x = r0->u[lo] + (r0->u[hi] - r0->u[lo]) * f; y = r0->h[lo];
        for (i = lo; i < hi; i++) if ((x - r0->u[i]) * (x - r0->u[i + 1]) <= 0) { t = fabs(r0->u[i + 1] - r0->u[i]) > 1 ? (x - r0->u[i]) / (r0->u[i + 1] - r0->u[i]) : 0; y = r0->h[i] + (r0->h[i + 1] - r0->h[i]) * t; break; }
        kind = (h >> 5) % 10; kind = kind < 5 ? 4 : kind < 8 ? 6 : 5;
        C3_MarshSprite(c, k + 0.05 + 0.9 * ((h >> 12) % 1000) / 1000.0, x, y - 10, kind, h, ra); }
    if (!getenv("RR_OLDMARSHMOUND") && (k >= C3_MARSHEND || (s >> 20) % 4 == 0)) { double f, x, y = r0->h[lo], t, r; int i;   /* (a dirt mound now and then on the land, one a piece past the water) */
        s = s * 1664525u + 1013904223u; f = 0.25 + 0.7 * ((s >> 8) / 16777216.0); r = 160 + (s >> 4) % 220;
        x = r0->u[lo] + (r0->u[hi] - r0->u[lo]) * f;
        for (i = lo; i < hi; i++) if ((x - r0->u[i]) * (x - r0->u[i + 1]) <= 0) { t = fabs(r0->u[i + 1] - r0->u[i]) > 1 ? (x - r0->u[i]) / (r0->u[i + 1] - r0->u[i]) : 0; y = r0->h[i] + (r0->h[i + 1] - r0->h[i]) * t; break; }
        if (fabs(x) - r > 900) C3_DirtMound(c, k + 0.1 + 0.8 * ((s >> 12) % 1000) / 1000.0, x, y, r, s * 2246822519u, ra); } }
static void C3_NapaFields(C3Course *c, int k, const C3Row *r0, const C3Row *r1, RxAssets *ra)
{   int sd;
    {   static int off = -1; if (off < 0) off = getenv("RR_NOFIELDS") != NULL; if (off) return; }
    if (g_c3GroundTrack != 4 || !ra) return;
    for (sd = 0; sd < 2; sd++) { int ty = C3_FieldAt(c, ra, k, sd), capA, capB, j, nr, tex, spr; double sg = sd ? 1 : -1, x0, x1, step, hw, hh, lift;
        static const unsigned fl[6] = { 0xff2a2ad8u, 0xff20c8f0u, 0xffa04a8au, 0xff1e80f0u, 0xffb070f0u, 0xffd06a3au };   /* (red, yellow, purple, orange, pink, blue - ABGR; hd\fields\FLW0 .. 5) */
        if (!ty) continue;
        capA = C3_FieldAt(c, ra, k - 1, sd) != ty; capB = C3_FieldAt(c, ra, k + 1, sd) != ty;
        x0 = (sd ? r0->u[10] : r0->u[4]) + sg * 220; x1 = sd ? r0->u[13] : r0->u[1];
        if ((x1 - x0) * sg < 600) continue;
        step = ty == 1 ? C3_VINEROW : C3_FLOWROW; hw = ty == 1 ? 26 : 55; hh = ty == 1 ? 70 : 22; lift = ty == 1 ? 22 : 2;
        tex = ra->cab0 + (ty == 1 ? C3C_VINE0 : C3C_FLW0 + ty - 2); spr = C3_FieldPic(ra, tex);
        if (getenv("RR_FIELDLOG")) LOG("world3d: field piece %d type %d tex %d ncab %d ntex %d gen %p key %d w %d pic %d", k, ty, tex, ra->ncab, ra->ntex, tex < ra->ntex ? (const void *)ra->tex[tex].gen : NULL, tex < ra->ntex ? ra->tex[tex].key : -1, tex < ra->ntex ? ra->tex[tex].w : -1, spr);   /* (test switch RR_FIELDLOG=1) */
        nr = (int)(fabs(x1 - x0) / step);
        for (j = 0; j < nr; j++) { double x = x0 + sg * (j * step + step * 0.5), g0 = C3_RowGround(r0, x), g1 = C3_RowGround(r1, x); float P[8][3]; int q;
            unsigned top = ty == 1 ? ((j + k / 3) & 1 ? 0xff2c7a3cu : 0xff2a6e36u) : fl[ty - 2], side = ty == 1 ? 0xff1f5a2cu : 0xff2a6a30u;
            if (ty >= 2) { float L[4][3]; unsigned lf = 0xff2a6a30u;   /* (leaves along the flower rows and between them: a green strip on the ground) */
                C3_Point(c, k, x - sg * hw, g0 + 1.5, L[0]); C3_Point(c, k, x + sg * (step - hw), g0 + 1.5, L[1]); C3_Point(c, k + 1, x + sg * (step - hw), g1 + 1.5, L[2]); C3_Point(c, k + 1, x - sg * hw, g1 + 1.5, L[3]);
                if (j + 1 < nr) { C3_Quad(c, L[0], L[1], L[2], L[3], lf); C3_Quad(c, L[3], L[2], L[1], L[0], lf); } }
            if (spr) {   /* the sprites along the row: a vine every ~150 (a knee-high plant on its post, ~150 tall), a clump of flowers every ~90 (~80 tall) - jittered, mirrored by the dice */
                double gap = ty == 1 ? 150.0 : 90.0, ht = ty == 1 ? 150.0 : 80.0, pp; int n = 0; float un = (float)(ht / 256.0);
                for (pp = k + gap * 0.5 / c->L; pp < k + 1; pp += gap / c->L, n++) { unsigned h = (unsigned)(k * 131 + j * 977 + n * 37 + sd * 7919) * 2654435761u; double t = pp - k, jx = ((int)((h >> 8) % 41) - 20), jp = ((int)((h >> 16) % 21) - 10) / c->L;
                    int tt = ty == 1 ? tex + (int)((h >> 4) & 1) : tex; float u2 = un * (float)(0.85 + ((h >> 24) % 30) / 100.0);
                    if (ty == 1 && !C3_FieldPic(ra, tt)) tt = tex;
                    C3_Billboard(c, pp + jp, x + jx, g0 + (g1 - g0) * t - 2, tt, 128, 255, u2, (int)((h >> 12) & 1), ra); }
                continue; }
            C3_Point(c, k, x - hw, g0 + lift, P[0]); C3_Point(c, k, x + hw, g0 + lift, P[1]); C3_Point(c, k + 1, x + hw, g1 + lift, P[2]); C3_Point(c, k + 1, x - hw, g1 + lift, P[3]);   /* (no picture: rows of boxes) */
            for (q = 0; q < 4; q++) { P[4 + q][0] = P[q][0]; P[4 + q][1] = P[q][1] + (float)hh; P[4 + q][2] = P[q][2]; }
            C3_Quad(c, P[4], P[5], P[6], P[7], top); C3_Quad(c, P[7], P[6], P[5], P[4], top);   /* (the top) */
            C3_Quad(c, P[0], P[3], P[7], P[4], side); C3_Quad(c, P[4], P[7], P[3], P[0], side);   /* (the sides) */
            C3_Quad(c, P[1], P[2], P[6], P[5], side); C3_Quad(c, P[5], P[6], P[2], P[1], side);
            if (capA) { C3_Quad(c, P[0], P[1], P[5], P[4], side); C3_Quad(c, P[4], P[5], P[1], P[0], side); }
            if (capB) { C3_Quad(c, P[3], P[2], P[6], P[7], side); C3_Quad(c, P[7], P[6], P[2], P[3], side); }
            if (ty == 1) { double pp; for (pp = k + 0.25; pp < k + 1; pp += 0.5) C3_PBox(c, pp, x, g0 + (g1 - g0) * (pp - k) - 4, 3, 3, lift + hh + 10, 0xff2a3e52u); } } } }static void C3_BuildRange(C3Course *c, int k0, int k1, RxAssets *ra)
{
    int k, nvFrom = c->nv;
    g_c3PbRa = ra;   /* (the props' materials: C3_PbMat) */
    (void)C3_LevelOf(c, 0); g_c3TallFrom = g_c3GroundTrack == 2 && g_c3lvFin[1] >= 0 ? g_c3lvFin[2] : -1;   /* (the tall cliffs: C3_CliffTall) */
    {   static int done; if (!done && ra && k0 >= 300 && getenv("RR_TEXNAMES")) { int i; done = 1; for (i = 0; i < ra->ntex; i++) LOG("world3d: tex %d %s %dx%d", i, ra->tex[i].name, ra->tex[i].w, ra->tex[i].h); } }   /* (test switch: every picture's name) */
    if (k0 < 0) k0 = 0;
    if (k1 > c->n - 1) k1 = c->n - 1;
    for (k = k0; k < k1; k++) {
        const RoadPiece *p0 = &c->piece[k], *p1 = &c->piece[k + 1];
        if (C3_progress && !((k - k0) & 31)) C3_progress(k - k0, k1 - k0);
        C3Row r0, r1; int h, brk[2], nbrk; double bu[2][7], bh[2][7];
        c->cur = k; if (c->nob && k < c->obN) { c->nob[k] = 0; c->ntr[k] = 0; c->npc[k] = 0; c->lp[k][0][0] = c->lp[k][1][0] = 0; if (c->lw) { int q; for (q = 0; q < 8; q++) c->lw[k][q][3] = 0; } if (c->sw) memset(c->sw[k], 0, sizeof c->sw[k]); }   /* (its obstacles: found again as it is built) */
        for (h = 0; h < (p0->layout == 2 ? 2 : 1); h++) {   /* split road: half B in its own frames (C3_FramesB; at the join they are A's) */
            const RoadSection *s0 = h ? &p0->halfB : &p0->halfA, *s1 = h ? (p1->layout == 2 ? &p1->halfB : &p1->halfA) : &p1->halfA;
            double o0 = 0, o1 = 0; RoadSection merged; c->obH = h;
            int walk = ra && s0->kind == SEC_OPEN, tex[C3_NP - 1], tex0[C3_NP - 1];
            int nv0;
            c->snapN = 0;
            if (C3_HideHalf(c, k, h)) continue;
            nv0 = c->nv;
            if (p0->layout != 2 && p1->layout == 2) { C3_ForkMerge(p1, &merged); s1 = &merged; }
            c->fr = h ? c->frameB : c->frame;
            C3_SectionAt(ra, s0, k, h, o0, &r0); C3_SectionAt(ra, s1, k + 1, h, o1, &r1);
            if (ra && g_c3FallTex) C3_FallBasin(c, k, h, &r0, &r1, ra);   /* (a waterfall's basin either side of the road: C3_Waterfalls) */
            {   int sd, i; nbrk = 0;   /* (an edited side next to another: square to the end of the piece - its shape moved to the road edge there) */
                for (sd = 0; sd < 2; sd++) if (!(p0->layout == 2 && p1->layout != 2 && (h || C3_FitInner(c, k, h) == sd))
                                               && !(!C3_OldInBrk() && p0->layout == 2 && p1->layout == 2 && C3_InnerSide(c, k, h) == sd)   /* (not on a fork's inner side - cut under the middle
                                                   anyway; its square end stood out of the sand beside B: Pacific Highway 3205, user note 2026-12-13 "weird green wall here") */
                                               && C3_SideBreak(ra, s0, k, h, s1, k + 1, p1->layout == 2 ? h : 0, sd)) { C3Row t; double dx; int e = sd ? 8 : 6;
                    /* (the next piece's cells: at the join, the road on's - half B's own there are none, a break every time: its step stood 56 high C3_SKIRT out over the sea) */
                    /* (not at a fork's last piece on its inner side: it ends on the line between the roads (C3_InnerClamp) - the step closed from there to the road on's own
                        side (a beach) stood a rock face out across the sand and C3_SKIRT on over the sea: Pacific Highway 1699, user note 2026-12-08 "why is this cliff here";
                        nor on half B's there at all: its next row is the road on's own, it runs on into it - squared off, its sea began short of A's, a seam out over the water) */
                    C3_SectionAt(ra, s0, k, h, o1, &t); dx = r1.u[e] - t.u[e];
                    r1.hm[sd] = t.hm[sd]; r1.hl[sd] = t.hl[sd];   /* (a square end: its hole's water too) */
                brk[nbrk] = sd; for (i = 0; i < 7; i++) { int j = sd ? 8 + i : i; bu[nbrk][i] = r1.u[j]; bh[nbrk][i] = r1.h[j]; r1.u[j] = t.u[j] + dx; r1.h[j] = t.h[j]; }
                    for (i = 0; i < 6; i++) r1.mat[sd ? 8 + i : i] = t.mat[sd ? 8 + i : i];
                    nbrk++; } }
            c->skRa = ra; c->skOn = 1; c->skind[0] = C3_SideKind(ra, s0, k, h, 0); c->skind[1] = C3_SideKind(ra, s0, k, h, 1);
            if (p0->layout == 2 && c->bfit && c->bfit[k] && c->frameB && C3_FitInner(c, k, h) >= 0) {   /* (a fitted fork: both halves' inner ends on the points they share -
                                                                                                         the end row clamped as the clamp below does it) */
                c->snapP[0] = k; c->snapU[0] = C3_FitMid(c, k, h); C3_ForkMid(c, k, c->snapW[0]); c->snapN = 1;
                if (p1->layout == 2 || c->bfit[k + 1]) { c->snapP[1] = k + 1; c->snapU[1] = C3_FitMid(c, c->soft ? k : k + 1, h); C3_ForkMid(c, k + 1, c->snapW[1]); c->snapN = 2; } }
            if (p0->layout == 2 && p1->layout != 2 && !c->soft && !(c->bfit && c->bfit[k + 1]) && C3_FitInner(c, k, h) < 0 && !getenv("RR_OLDJOIN")) { int i;   /* a join's last piece (not fitted):
                the inner side's end row is the road on's own side (A's right: the beach past B; B's left: A's hillside) - from the cut start it fanned out across the other road's lanes,
                16 over the asphalt (user note 2026-12-13 Pacific Highway 3237 "why is there sand on the road. can you fix the join of this fork"): ended on the road edge.  Test switch
                RR_OLDJOIN=1: as before */
                for (i = 1; i < 7; i++) { int j = h ? 6 - i : 8 + i, e = h ? 6 : 8; r1.u[j] = r1.u[e]; r1.h[j] = r1.h[e]; } }
            if (p0->layout == 2) { C3_InnerClamp(c, k, h, &r0); if (p1->layout == 2 || (c->bfit && c->bfit[k + 1])) C3_InnerClamp(c, c->soft ? k : k + 1, h, &r1); }   /* (bfit: the join's row
                                                                                     cut too - its inner side fanned out across the other half in the last piece) */   /* (forks on: the piece's end as its start -
                                                                                     the other road's last piece clamped at one end only fanned its hillside across the road) */
            C3_PieceTex(ra, s0, k, h, tex);
            {   static int ra0 = -2; if (ra0 == -2) ra0 = getenv("RR_ROWAT") ? atoi(getenv("RR_ROWAT")) : -1;   /* (test switch RR_ROWAT=<piece>: its cross-section and textures, 12 pieces on) */
                if (ra0 >= 0 && k >= ra0 && k < ra0 + (getenv("RR_ROWATN") ? atoi(getenv("RR_ROWATN")) : 12) && h == (getenv("RR_ROWATB") != NULL)) {   /* (RR_ROWATB=1: half B's) */ static unsigned char sn[8192]; if (k < 8192 && !sn[k]) { char m[2400], *w = m; int i; sn[k] = 1;
                    w += sprintf(w, "rowat %d kind %d prof L %d/%d %d/%d %d/%d:", k, s0->kind, s0->profile[0], s0->profile[1], s0->profile[4], s0->profile[5], s0->profile[8], s0->profile[9]);
                    for (i = 0; i < C3_NP; i++) w += sprintf(w, " %.0f/%.0f%s", r0.u[i], r0.h[i], i < C3_NP - 1 && tex[i] >= 0 && tex[i] < ra->ntex ? "" : "");
                    w += sprintf(w, " | tex"); for (i = 0; i < C3_NP - 1; i++) w += sprintf(w, " %.6s", tex[i] >= 0 && ra && tex[i] < ra->ntex ? ra->tex[tex[i]].name : "-");
                    w += sprintf(w, " | lay %d lanes %x/%x laneEdge %d %d edge %d %d outer %d %d off %d", c->piece[k].layout, s0->laneL, s0->laneR, s0->laneEdgeL, s0->laneEdgeR, s0->edgeL, s0->edgeR, s0->outerL, s0->outerR, s0->offset);
                    w += sprintf(w, " | end"); for (i = 0; i < C3_NP; i++) w += sprintf(w, " %.0f/%.0f", r1.u[i], r1.h[i]);   /* (the strip's end row, as built: clamped / snapped) */
                    { float a[3], b[3]; C3_PointF(c, c->fr, k, 0, 0, a); C3_PointF(c, c->fr, k + 1, 0, 0, b); w += sprintf(w, " | frame %.0f %.0f %.0f -> %.0f %.0f %.0f hd %.3f -> %.3f", a[0], a[1], a[2], b[0], b[1], b[2], c->fr[k].heading, c->fr[k + 1].heading); }
                    LOG("%s", m); } } }
            if (ra && ra->nground > C3_GCLIFF && s0->kind == SEC_PROFILE && s1->kind >= SEC_WALL1 && s1->kind <= SEC_WALL_SPLIT) {   /* (terrain running into a cliff: the strip up to
                                                                     the wall's top took the terrain's picture - a sand face 2000 high where a beach meets Pacific Highway's cliffs (368): rock, user
                                                                     note 2026-12-03 "remove the sand off the wall texture please it makes no sense") */
                int sd, i; for (sd = 0; sd < 2; sd++) if (s1->wall[sd * 3 + 2] > 300) for (i = sd ? C3_NP - 5 : 0; i < (sd ? C3_NP - 1 : 4); i++)
                    if (fabs(r1.h[i] - r0.h[i]) > 500 || fabs(r1.h[i + 1] - r0.h[i + 1]) > 500) tex[i] = ra->ground0 + C3_GCLIFF; }
            if (g_c3GroundTrack == 5 && ra && ra->nground > C3_GCLIFF && s0->kind >= SEC_WALL1 && s0->kind <= SEC_WALL_SPLIT) {   /* (the Pacific Coast Highway's drops to the
                                                                     sea: rock down to the water - the original's CLIFFU looked like asphalt beyond the guard rail: user notes 2026-12-06 pieces 3474,
                                                                     3561, 4559 "remove all the asphalt texture on these cliff faces", 5051 "make it look more like a cliff face going into the water") */
                int sd, i; for (sd = 0; sd < 2; sd++) if (s0->wall[sd * 3 + 2] < 0) for (i = sd ? C3_NP - 4 : 0; i < (sd ? C3_NP - 1 : 3); i++)
                    tex[i] = i == (sd ? C3_NP - 4 : 2) && tex[sd ? C3_NP - 5 : 3] >= 0 ? tex[sd ? C3_NP - 5 : 3] : ra->ground0 + C3_GCLIFF; }   /* (the gentle top of the drop: the verge's
                                                                     pebbles on out - C3_Strip starts that copy past the picture's road-edge stripe, C3_DROPSKIP; the face rock) */
            {   int in = C3_InnerSide(c, k, h), bi = in == 1 ? C3_NP - 2 : 0;   /* (a split piece's inner side: no P3 wall - a fitted fork's stood on the line between the roads, its end out across the other one: user, 2026-11-27 "the trees are all out of whack here") */
                if (ra && in >= 0 && C3_P3Wall(ra, tex[bi]) && !(c->bfit && c->bfit[k])) tex[bi] = tex[in == 1 ? C3_NP - 3 : 1]; }   /* (a fitted fork's: kept - it ends on the line
                                                                     between the roads, C3_WallInner: user note 2026-11-27 "in true 3d the wall here dissapears, but ive got redwood on the p3") */
            c->darkStrip = -1; c->mergeMask = 0;
            if (ra && C3_NearForkJoin(c, k, h) && ra->global[18] >= 0 && (!c->soft || C3_Gap(c, k, h) < C3_DARKGAP)) {   /* (forks on: only where the roads are close -
                                                                                                                          Peninsula's join has its plain verge further out) */   /* where B's inner rail stands (Sierra 898..903) the inner shoulders are asphalt with the white edge line at
                                                                            the road (TEXG lane texture WHITE: the line on its u = 0 edge = the road side) - software's fork; the dark
                                                                            wedge beyond is the median (C3_Median) */
                const RoadSection *sb = &c->piece[h ? k : (c->pairB ? c->pairB[k] : k)].halfB;
                if (sb->kindArg[0] == 5 && (sb->kindArg[3] & 1) && ra->global[17] >= 0 && !getenv("RR_NODARKSTRIP") && (g_c3GroundTrack != 1 || getenv("RR_OLDDARKSTRIP"))) { c->darkStrip   /* (not in
                                                                     The City: its dark shoulder ran on past the fork's rails to the join, a purple-brown band across the street - user note
                                                                     2026-12-14 City 3262 "that shape in the road doesnt make sense"; RR_OLDDARKSTRIP=1 as before) */ = h ? 4 : 9; tex[c->darkStrip] = ra->global[17]; } }
                /* near a fork / join, where the inner side (A's right, B's left) has its rail (GroundMarkQueue side structure on the shoulder's outer edge), the shoulder
                   is dark road surface: the wedge the rails stand on in software (Sierra 898..903 on B) */
            {   int in; static int nm = -1; if (nm < 0) nm = getenv("RR_NOMERGESTRIP") != NULL;   /* (test switch) */
                if (!nm && ra && ra->global[17] >= 0 && p0->layout == 2 && s0->kind == SEC_OPEN && (in = C3_InnerSide(c, k, h)) >= 0 && C3_Gap(c, k, h) < C3_MERGEGAP) {
                    /* a split street where the roads are about to meet: its inner side (to the line half way, C3_InnerClamp) flat road surface - painted ground there (the City's
                       fork: CONCRETE, -4 .. 66 high) lay as a pale wedge between the two roads at the join (user note 2026-12-05, City 3260..3263 "this looks weird why is it here?") */
                    int i, tr = ra->global[17];
                    if (ra->ext && k < ra->next && !getenv("RR_OLDMERGETEX")) {   /* (the editor's road surface of that side's lanes, as C3_Lanes: the original's PLAIN lane picture is the City's purple-grey
                                                                     asphalt - a dark wedge beside the street's own grey, user note 2026-12-14 City 3262 "that shape in the road doesnt make sense";
                                                                     test switch RR_OLDMERGETEX=1 as before) */
                        unsigned rv = ra->ext[k].road[h & 1][in ? 1 : 0];
                        if ((rv & (RRC_BAND | RRC_TEXG)) == (RRC_BAND | RRC_TEXG) && ra->global[(rv >> 2) & 63] >= 0) tr = ra->global[(rv >> 2) & 63];
                        else if ((rv & (RRC_BAND | RRC_GEN | RRC_TEXG)) == (RRC_BAND | RRC_GEN) && (int)(rv & 0xff) < ra->nroad) tr = ra->road0 + (int)(rv & 0xff); }
                    {   static int lg = -1; if (lg < 0) lg = getenv("RR_SIDELOG") != NULL; if (lg && k % 4 == 0) LOG("mergestrip k %d h %d in %d tex %d (plain %d)", k, h, in, tr, ra->global[17]); }
                    for (i = 0; i < 5; i++) { int t = in ? C3_NP - 2 - i : i, pt = in ? C3_NP - 1 - i : i; tex[t] = tr; if (getenv("RR_OLDMERGETEX")) { r0.h[pt] = 0; r1.h[pt] = 0; } else { r0.h[pt] = -4; r1.h[pt] = -4; c->mergeMask |= 1 << t; } } } }   /* (4 under the road: the
                                                                     lanes reaching the line half way over it - C3_Lanes, The City - it fills only what they leave) */   /* (4 under the road:
                                                                     where the other road's lanes lie over it they show, it fills only the gaps - on top it was a purple-brown band down the join) */
            {   static FILE *lf; static int on = -1; if (on < 0) { const char *v = getenv("RR_LATLOG"); on = v && *v && (lf = fopen(v, "w")) != NULL; }   /* (test switch RR_LATLOG=<file>: every piece's cross-section, start and end rows, for analysis\\latscan.py) */
                if (on && ra) { int i; float a[3], b[3]; C3_PointF(c, c->fr, k, 0, 0, a); C3_PointF(c, c->fr, k + 1, 0, 0, b);
                    fprintf(lf, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %.1f %.1f %.1f %.4f", k, h, p0->layout, s0->kind, c->skind[0], c->skind[1], s0->edgeL, s0->edgeR, s0->laneEdgeL, s0->laneEdgeR, s0->laneL, s0->laneR, s0->offset, nbrk, a[0], a[1], a[2], c->fr[k].heading);
                    for (i = 0; i < C3_NP; i++) fprintf(lf, " %.0f %.0f %.0f %.0f", r0.u[i], r0.h[i], r1.u[i], r1.h[i]);
                    for (i = 0; i < C3_NP - 1; i++) fprintf(lf, " %d", tex[i]);
                    fprintf(lf, "\n");
                    for (i = 0; i < C3_NP - 1; i++) { static unsigned char seen[8192]; if (tex[i] >= 0 && tex[i] < 8192 && !seen[tex[i]]) { seen[tex[i]] = 1; fprintf(lf, "#tex %d %s %dx%d\n", tex[i], ra->tex[tex[i]].name, ra->tex[tex[i]].w, ra->tex[tex[i]].h); } }
                    if (k > c->n - 4) fflush(lf); } }
            C3_RoadRoll(c, k, h, s0, o0, s1, o1, &r0, &r1, tex, ra); memcpy(tex0, tex, sizeof tex0); C3_LakeBank(c, k, &r0, &r1, tex, ra); C3_LakeEnds(c, k, h, &r0, &r1, tex, ra);
            c->wcap[0] = c->wcap[1] = 0;
            if (ra && (C3_P3Wall(ra, tex[0]) || C3_P3Wall(ra, tex[C3_NP - 2]))) {   /* (a P3 wall: where the piece before / after has not the same, its end closed - C3_Strip) */
                int tp[C3_NP - 1], tn[C3_NP - 1], hp = h && k > 0 && c->piece[k - 1].layout == 2, sd; const RoadSection *sp = k > 0 ? (hp ? &c->piece[k - 1].halfB : &c->piece[k - 1].halfA) : NULL;
                if (sp) C3_PieceTex(ra, sp, k - 1, hp, tp);
                C3_PieceTex(ra, s1, k + 1, h, tn);
                for (sd = 0; sd < 2; sd++) { int bi = sd ? C3_NP - 2 : 0; if (!C3_P3Wall(ra, tex[bi])) continue;
                    c->wcap[sd] = ((!sp || !C3_P3Wall(ra, tp[bi])) && !(sp && (c->piece[k - 1].layout == 2) != (p0->layout == 2)) ? 1 : 0) | (!C3_P3Wall(ra, tn[bi]) && (p1->layout == 2) == (p0->layout == 2) ? 2 : 0); } }   /* (no end where the road splits / joins: the side goes on, on the other half) */   /* (another wall on there - REDWOOD's hedge into FOREST:
                                                                     no end between them - two of them there fought: user, 2026-11-22 notes) */            if (!(walk && (s0->kindFlags & 0x20))) C3_Strip(c, k, &r0, &r1, s0->kind, walk, tex, walk ? 0xff000000u | (ra->pal[0xfd] & 0xffffffu) : 0, ra);
            if (ra) C3_CliffCap(c, k, h, s0, &r0, &r1, ra);   /* (a low cliff's top: C3_CliffCap) */
            if (ra) { C3_CliffRubble(c, k, h, &r0, &r1, ra); C3_RidgeFirs(c, k, h, &r0, &r1, tex, ra); C3_GorgeEnd(c, k, h, &r0, &r1, tex, ra); C3_SeaWallEnd(c, k, h, &r0, &r1, tex, ra); }
            if (ra && !(walk && (s0->kindFlags & 0x20))) {   /* (grounds meeting: torn into each other - C3_Blend; the piece before's pictures for the seam along) */
                int pv[C3_NP - 1], hp = h && k > 0 && c->piece[k - 1].layout == 2, sd, sf = 0; const RoadSection *sp = k > 0 ? (hp ? &c->piece[k - 1].halfB : &c->piece[k - 1].halfA) : NULL;
                if (sp && !(sp->kind == SEC_OPEN && (sp->kindFlags & 0x20))) C3_PieceTex(ra, sp, k - 1, hp, pv);
                for (sd = 0; sd < 2; sd++) {
                    if (sp && C3_SideWalk(ra, sp, k - 1, hp, sd)) sf |= 16 << sd;   /* (the piece before's footpath: not torn on along) */
                    if (C3_SideWalk(ra, s0, k, h, sd)) sf |= 1 << sd;   /* (a footpath lowered to the road - its curb's height 0 - runs on too) */
                    if (C3_SideKind(ra, s0, k, h, sd) == SEC_PROFILE && !(C3_SideEd(ra, s0, k, h, sd) & 16) && !(ra->ext && k < ra->next && (ra->ext[k].gutter[h & 1][sd] & 3) == 1)) sf |= 4 << sd; }
                if (ra) for (sd = 0; sd < C3_NP - 1; sd++) if (sp && tex[sd] != tex0[sd] && pv[sd] == tex0[sd]) pv[sd] = tex[sd];   /* (the bank's new pictures run on: C3_LakeBank) */
                C3_Blend(c, k, &r0, &r1, tex, sp && !(sp->kind == SEC_OPEN && (sp->kindFlags & 0x20)) ? pv : NULL, ra, sf);
                {   int nx[C3_NP - 1]; C3_PieceTex(ra, s1, k + 1, h, nx); C3_GravelSpill(c, k, &r0, &r1, tex, sp ? pv : NULL, nx, ra); C3_GravelSides(c, k, &r0, &r1, tex, tex0, sp ? pv : NULL, nx, ra); }
                if (r0.wm[0] | r0.wm[1] | r1.wm[0] | r1.wm[1]) C3_Water(c, k, &r0, &r1, ra, C3_InnerSide(c, k, h));   /* (not out across the other carriageway of a split road - user note 2026-11-27 "its bleeding from the fork A") */
                if (C3_Marsh(k)) for (sd = 0; sd < 2; sd++) if (!((r0.wm[sd] | r1.wm[sd]) & 0x0f) && sd != C3_InnerSide(c, k, h)) { C3_MarshLandTrees(c, k, &r0, sd, ra); if (k >= C3_MARSHEND && (k < C3_MARSH1 - 25 || getenv("RR_OLDMARSHEND"))) C3_MarshWall(c, k, &r0, &r1, sd, r0.h[sd ? 14 : 0], r1.h[sd ? 14 : 0], ra); }   /* (the marsh's land sides: trees; past the water the wall too) */
                for (sd = 0; sd < 2; sd++) if (C3_SideCells(ra, s0, k, h, sd, C3_GBRIDGE) & 1) C3_Railing(c, k, &r0, &r1, sd);
                if (h == 0 && p0->layout != 2) { C3_BridgeShoulder(c, k, &r0, &r1, ra); C3_SuspBridge(c, k, &r0, &r1, ra); }   /* (a long bridge over the water: towers, cables, lamps) */
                if (getenv("RR_W3LOGPOST") && k >= 60 && k <= 80) { static int m; if (m++ < 60) LOG("w3post piece %d h %d cells L %x/%x/%x R %x/%x/%x verge %x %x nground %d", k, h, C3_SideCells(ra, s0, k, h, 0, C3_GTLIGHTS), C3_SideCells(ra, s0, k, h, 0, C3_GSTOP), C3_SideCells(ra, s0, k, h, 0, C3_GSIDEST),
                    C3_SideCells(ra, s0, k, h, 1, C3_GTLIGHTS), C3_SideCells(ra, s0, k, h, 1, C3_GSTOP), C3_SideCells(ra, s0, k, h, 1, C3_GSIDEST), ra->ext && k < ra->next ? ra->ext[k].cell[h & 1][0][0] : 0, ra->ext && k < ra->next ? ra->ext[k].cell[h & 1][1][0] : 0, ra->nground); }   /* (test switch RR_W3LOGPOST=1) */
                for (sd = 0; sd < 2; sd++) { if (C3_SideCells(ra, s0, k, h, sd, C3_GTLIGHTS) & 1) C3_JunctionPost(c, k, &r0, &r1, sd, 0, ra); if (C3_SideCells(ra, s0, k, h, sd, C3_GSTOP) & 1) C3_JunctionPost(c, k, &r0, &r1, sd, 1, ra); }
                for (sd = 0; sd < 2; sd++) if (C3_SideCells(ra, s0, k, h, sd, C3_GFENCE) & 3) C3_Fence(c, k, &r0, &r1, sd, C3_SideCells(ra, s0, k, h, sd, C3_GFENCE) & 1);
                for (sd = 0; sd < 2; sd++) C3_LakeRail(c, k, h, s0, &r0, &r1, sd, ra);   /* (a lake's railing) */
                if (ra->ext && k < ra->next && p0->layout != 2) for (sd = 0; sd < 2; sd++) if (ra->ext[k].gutter[0][sd] & 0x80) {   /* FOREST EDGE (the editor's Curbs block): a white line
                                                                     painted along the road's edge, as a country road's (user, 2026-11-24 photo) */
                    double e0 = sd ? s0->laneEdgeR - 30 : s0->laneEdgeL + 30, e1 = sd ? s1->laneEdgeR - 30 : s1->laneEdgeL + 30, w = sd ? -30 : 30; float a[3]   /* (30 wide: user note 2026-11-27 "abit thicker") */, b[3], cc[3], d[3];
                    {   int q, nq = c->roll[sd][0] > 0 || c->roll[sd][1] > 0 ? 2 : 1; for (q = 0; q < nq; q++) { double f0 = q ? 10.0 / 30 : 0, f1 = nq == 2 && !q ? 10.0 / 30 : 1, x0 = e0 + w * f0, x1 = e0 + w * f1, y0 = e1 + w * f0, y1 = e1 + w * f1;   /* (down with the road's rolled edge, bent where it is: C3_RoadRoll) */
                        double h00 = 1.2 - c->roll[sd][0] * C3_RollZ(30 + 30 * f0), h01 = 1.2 - c->roll[sd][0] * C3_RollZ(30 + 30 * f1), h10 = 1.2 - c->roll[sd][1] * C3_RollZ(30 + 30 * f0), h11 = 1.2 - c->roll[sd][1] * C3_RollZ(30 + 30 * f1);
                        if (sd) { C3_Point(c, k, x1, h01, a); C3_Point(c, k, x0, h00, b); C3_Point(c, k + 1, y0, h10, cc); C3_Point(c, k + 1, y1, h11, d); }
                        else { C3_Point(c, k, x0, h00, a); C3_Point(c, k, x1, h01, b); C3_Point(c, k + 1, y1, h11, cc); C3_Point(c, k + 1, y0, h10, d); }
                        C3_Quad(c, a, b, cc, d, 0xffe6eaeeu); } } } }
                if (ra && ra->ext && k < ra->next) { int sd; for (sd = 0; sd < 2; sd++) { double bq; if (sd == C3_InnerSide(c, k, h)) continue; if (C3_PaveOut(ra, s0, k, h, sd, 0, &bq)) C3_AsphaltEdge(c, k, h, s0, s1, &r0, &r1, sd, ra); } }   /* (ASPHALT EDGE, a guard rail: paved) */
                if (ra && ra->ext && k < ra->next && ra->nground > 25) { int sd; for (sd = 0; sd < 2; sd++) if (sd != C3_InnerSide(c, k, h) && (ra->ext[k].gutter[h & 1][sd] & 0x60) == 0x60 && !(s0->kindArg[0] == 5 && (s0->kindArg[3] >> sd & 1))
                    && !(C3_SideCells(ra, s0, k, h, sd, C3_GBOARD) & 1)) {   /* (no gravel strip under a guard rail's paving, nor onto a boardwalk - laid, never blended: user note 2026-11-29
                                                                     "The asphalt is showing up here ... remove it please from the board walk. board walk shoudlnt have any blending") */   /* GRAVEL EDGE (the editor's Curbs
                                                                     block; gutter style 3): the road's edge crumbling into gravel onto the verge - a ragged strip of GRAVEL from just inside the lane
                                                                     edge out 110 .. 200 (user note 2026-11-26: "where the trail meets the road ... more gravel / road texture") */
                    double sg = sd ? 1 : -1, ea = sd ? s0->laneEdgeR : s0->laneEdgeL, eb = sd ? s1->laneEdgeR : s1->laneEdgeL; int ie = sd ? 8 : 6, io = sd ? 10 : 4, j;
                    static int nsp = -1; int sp3, ends = 0; double gl = 1.5; float SR[2][3], su[2][4], sr[2]; if (nsp < 0) nsp = getenv("RR_NOSPILL") != NULL;   /* (the real stones: over the verge's own torn edge - it hid the gravel next to the road - and thrown on over the lane and the
                                                                     verge, as C3_GravelSpill's: user 2026-12-27 "make the gravel spill over to touching textures") */
                    sp3 = !nsp && ra->gravelTex; if (sp3) { gl = C3_BLIFT + 1.5; for (j = 0; j < 2; j++) { int k2 = j ? k + 1 : k - 1; if (k2 < 0 || k2 >= ra->next || (c->piece[k2 < c->n ? k2 : k].layout == 2) != (p0->layout == 2) || (ra->ext[k2].gutter[h & 1][sd] & 0x60) != 0x60) ends |= 1 << j; } }
                    for (j = 0; j < 4; j++) { double t[2], wv[2], uin[2], uout[2], hi[2], ho[2]; float P[4][3], uv[8], SP[2][4][3]; int q;
                        for (q = 0; q < 2; q++) { double tq = (j + q) / 4.0, ue = r0.u[ie] + (r1.u[ie] - r0.u[ie]) * tq, uo = r0.u[io] + (r1.u[io] - r0.u[io]) * tq, he = r0.h[ie] + (r1.h[ie] - r0.h[ie]) * tq, ho2 = r0.h[io] + (r1.h[io] - r0.h[io]) * tq, f;
                            unsigned hs = (unsigned)(k * 4 + j + q) * 2654435761u ^ (unsigned)(sd * 7919 + h * 104729); hs ^= hs >> 13; hs *= 1274126177u; hs ^= hs >> 16;
                            t[q] = tq; wv[q] = 110 + hs % 90; uin[q] = ea + (eb - ea) * tq - sg * 22; uout[q] = ea + (eb - ea) * tq + sg * wv[q];
                            f = fabs(uo - ue) > 1 ? (uout[q] - ue) / (uo - ue) : 0; if (f < 0) f = 0; if (f > 1) f = 1;
                            hi[q] = gl; ho[q] = he + (ho2 - he) * f + gl;
                            if (sp3) { double s = (q + j) == 0 && (ends & 1) ? 1 : (q + j) == 4 && (ends & 2) ? 1 : 0, uf = uout[q] + sg * 170, uc = ea + (eb - ea) * tq, y; int z; if ((uf - uo) * sg > 0) uf = uo; if ((uf - uout[q]) * sg < 10) uf = uout[q] + sg * 10;
                                for (z = 0; z < 4; z++) { double u = z == 0 ? uc - sg * C3_SPILLW : z == 1 ? uc + sg * 20 : z == 2 ? uout[q] - sg * 60 : uf, w = z == 0 ? 1 : z == 1 ? -0.10 : z == 2 ? -0.35 : 1; f = fabs(uo - ue) > 1 ? (u - ue) / (uo - ue) : 0; if (f < 0) f = 0; if (f > 1) f = 1; y = he + (ho2 - he) * f;
                                    C3_Point(c, k + t[q], u, y + gl + 1.5, SP[q][z]); su[q][z] = (float)(3072 + w + s); } } }
                        C3_Point(c, k + t[0], uin[0], hi[0], P[0]); C3_Point(c, k + t[0], uout[0], ho[0], P[1]); C3_Point(c, k + t[1], uout[1], ho[1], P[2]); C3_Point(c, k + t[1], uin[1], hi[1], P[3]);
                        uv[0] = (float)(uin[0] / 256); uv[1] = (float)((k + t[0]) * c->L / 256); uv[2] = (float)(uout[0] / 256); uv[3] = uv[1];
                        uv[4] = (float)(uout[1] / 256); uv[5] = (float)((k + t[1]) * c->L / 256); uv[6] = (float)(uin[1] / 256); uv[7] = uv[5];
                        { int n0 = c->nv; C3_QuadTint(c, P[0], P[1], P[2], P[3], 0xffffffffu, ra->ground0 + 25, uv, 0xffffffffu); C3_Mark(c, n0, 0xef);
                            if (sp3) { n0 = c->nv; if (!j) { memcpy(SR, SP[0], sizeof SR); memcpy(sr, su[0], sizeof sr); } if (j == 3) { memcpy(SP[0], SR, sizeof SR); memcpy(su[0], sr, sizeof sr); }   /* (the road's side of it: one for the piece) */ for (q = j == 3 ? 0 : 2; q < 4; q += 2) { uv[0] = su[0][q]; uv[2] = su[0][q + 1]; uv[4] = su[1][q + 1]; uv[6] = su[1][q]; uv[1] = uv[3] = 0; uv[5] = uv[7] = 1; C3_QuadTint(c, SP[0][q], SP[0][q + 1], SP[1][q + 1], SP[1][q], 0xffffffffu, ra->gravelTex - 1, uv, 0xffffffffu); } C3_Mark(c, n0, 0xef); } } } } }   /* (GRAVEL a texel a unit, bumped as the dirt: alpha 239) */
                if (r0.hm[0] | r0.hm[1] | r1.hm[0] | r1.hm[1]) C3_HoleWater(c, k, &r0, &r1, ra);   /* (the water in the holes) */   /* (a bridge's railing) */   /* (painted water's surface) */
            {   int b, i, texN[C3_NP - 1], hasTn = 0; if (ra && nbrk) { C3_PieceTex(ra, s1, k + 1, p1->layout == 2 ? h : 0, texN); hasTn = 1; }   /* (the next piece's pictures: a hole's end wall -
                                                                                                 at the join the road on's, as C3_SideBreak) */
                for (b = 0; b < nbrk; b++) for (i = 0; i < 6; i++) {   /* the step where a square end meets the next piece's side: closed (both faces) */
                    int j = brk[b] ? 8 + i : 6 - i, jn = brk[b] ? j + 1 : j - 1; float a[3], bb[3], cc[3], d[3]; unsigned col = C3_Colour(M_TERRAIN, SEC_PROFILE, k);
                    C3_Point(c, k + 1, r1.u[j], r1.h[j], a); C3_Point(c, k + 1, r1.u[jn], r1.h[jn], bb);
                    C3_Point(c, k + 1, bu[b][brk[b] ? jn - 8 : jn], bh[b][brk[b] ? jn - 8 : jn], cc); C3_Point(c, k + 1, bu[b][brk[b] ? j - 8 : j], bh[b][brk[b] ? j - 8 : j], d);
                    {   int sg = brk[b] ? j : jn, t = sg >= 0 && sg < C3_NP - 1 ? tex[sg] : -1, tn = sg >= 0 && sg < C3_NP - 1 && hasTn ? texN[sg] : -1;   /* (the ground of the band it closes: no flat-coloured seam) */
                        int hw = C3_IsHoleTex(ra, t) ? t : C3_IsHoleTex(ra, tn) ? tn : -1;   /* (the hole it closes: its wall's picture) */
                        if ((t >= 0 && C3_IsPitTex(ra, t)) || (tn >= 0 && C3_IsPitTex(ra, tn))) {   /* a hole's end wall (user, 2026-11-19: "between 53, 52 ... a better cliff face texture ...
                                                                    on both sides of the hole"): the ground beyond the hole's end (this piece or the next one), rock if that can blend */
                            if (t < 0 || C3_IsPitTex(ra, t)) t = tn >= 0 && !C3_IsPitTex(ra, tn) ? tn : C3_NotPitTex(ra, tex, sg);
                            if ((t >= 0 || (hw >= 0 && !getenv("RR_OLDGORGEEND"))) && !C3_IsBridgeTex(ra, t) && !(t >= 0 && C3_TexBaked(ra, t)) && ra->nground > C3_GCLIFF) t = C3_HoleWallAt(ra, c, k, hw); }   /* (no ground of its own - a City street before its bridge: it was flat green) */
                        else if (t >= 0 && ra->nground > C3_GCLIFF && !C3_IsBridgeTex(ra, t) && !C3_P3Wall(ra, t)
                                 && (fabs(bh[b][brk[b] ? j - 8 : j] - r1.h[j]) > 400 || fabs(bh[b][brk[b] ? jn - 8 : jn] - r1.h[jn]) > 400)) t = ra->ground0 + C3_GCLIFF;   /* (a tall step - a painted side
                                                                    meeting the next piece's cliff: rock, not the band's sand / grass stood on end; user note 2026-12-03 Pacific Highway 368 "remove the
                                                                    sand off the wall texture please it makes no sense") */
                        if (t >= 0) { float uv[8] = { 0, 1, 1, 1, 1, 0, 0, 0 }, ub[8];
                            if ((ra->nground > C3_GCLIFF && t == ra->ground0 + C3_GCLIFF) || (ra->dholeTex && t == ra->dholeTex - 1) || (C3_SBPiece(ra, c, k) || C3_SBPiece(ra, c, k + 1))) { uv[1] = (float)(C3_Dist(a, d) / C3_ROCKPER); uv[2] = (float)(C3_Dist(a, bb) / C3_ROCKPER);
                                uv[3] = (float)(C3_Dist(bb, cc) / C3_ROCKPER); uv[4] = (float)(C3_Dist(d, cc) / C3_ROCKPER); }   /* (rock: the world's scale) */
                            ub[0] = uv[0]; ub[1] = uv[1]; ub[2] = uv[6]; ub[3] = uv[7]; ub[4] = uv[4]; ub[5] = uv[5]; ub[6] = uv[2]; ub[7] = uv[3];
                            C3_QuadTint(c, a, bb, cc, d, 0xffffffffu, t, uv, 0xffffffffu); C3_QuadTint(c, a, d, cc, bb, 0xffffffffu, t, ub, 0xffffffffu); }   /* (the back face: the same
                                                                    diagonal, the same mapping - before, mirrored and split the other way, the two fought for the depth) */
                        else { if (g_c3GroundTrack == 1) col = 0xff8c9296u;   /* (a street's kerb where a bridge begins: it was a green line) */ C3_Quad(c, a, bb, cc, d, col); C3_Quad(c, d, cc, bb, a, col); } } }
                for (b = 0; b < nbrk; b++) {   /* beyond P2 (user, 2026-11-19: "beyond p2 using hole the cliff face should be filled here too"): the skirts' step, where the
                                                  outer cell is a hole on one side of the break - rock from the ground's skirt down to the abyss's */
                    int o = brk[b] ? C3_NP - 2 : 0, j = brk[b] ? C3_NP - 1 : 0, bi = brk[b] ? 6 : 0, tn = hasTn ? texN[o] : -1; double sg = brk[b] ? C3_SKIRT : -C3_SKIRT;
                    float a[3], bb[3], cc[3], d[3], uv[8], ub[8];
                    if (!C3_FarFace(ra, tex[o], tn)) continue;
                    if (fabs(r1.h[j] - bh[b][bi]) < 1 || ra->nground <= C3_GCLIFF) continue;
                    C3_Point(c, k + 1, r1.u[j], r1.h[j], a); C3_Point(c, k + 1, r1.u[j] + sg, r1.h[j], bb);
                    C3_Point(c, k + 1, bu[b][bi] + sg, bh[b][bi], cc); C3_Point(c, k + 1, bu[b][bi], bh[b][bi], d);
                    uv[0] = 0; uv[1] = (float)(C3_Dist(a, d) / C3_ROCKPER); uv[2] = (float)(C3_SKIRT / C3_ROCKPER); uv[3] = uv[1]; uv[4] = uv[2]; uv[5] = 0; uv[6] = 0; uv[7] = 0;
                    ub[0] = uv[0]; ub[1] = uv[1]; ub[2] = uv[6]; ub[3] = uv[7]; ub[4] = uv[4]; ub[5] = uv[5]; ub[6] = uv[2]; ub[7] = uv[3];
                    {   int wt = C3_HoleWallAt(ra, c, k, ra->ground0 + C3_GHOLE);   /* (rock - under a bridge's bay: its concrete sea wall) */
                        C3_QuadTint(c, a, bb, cc, d, 0xffffffffu, wt, uv, 0xffffffffu); C3_QuadTint(c, a, d, cc, bb, 0xffffffffu, wt, ub, 0xffffffffu); } } }
            if (!(walk && (s0->kindFlags & 0x20)) && s0->kind != SEC_WALL_SPLIT) C3_SnowBank(c, k, &r0, &r1, c->piece[k].layout == 2 ? C3_InnerSide(c, k, h) : -1);   /* (seen only in snow; not in tunnels / across cross streets; no drifts on the road itself) */
            if (c->darkStrip >= 0) {   /* the solid white edge line at the road side of that dark shoulder (no TEXG texture has one: drawn as a strip) */
                double e0 = h ? s0->edgeL : s0->edgeR, e1 = h ? s1->edgeL : s1->edgeR, w = h ? -C3_EDGELINE : C3_EDGELINE; float a[3], b[3], cc[3], d[3];
                C3_Point(c, k, e0, 1, a); C3_Point(c, k, e0 + w, 1, b); C3_Point(c, k + 1, e1 + w, 1, cc); C3_Point(c, k + 1, e1, 1, d);
                C3_Quad(c, a, b, cc, d, 0xffe8e8e8u); }
            if (ra && !h && p0->layout == 2 && C3_NearForkJoin(c, k, 0)) C3_Median(c, k, ra);
            else if (ra && !h && C3_SeamFillOn(c, k)) C3_SeamFill(c, k, ra);   /* (further on: the ground between the two inner ends) */
            if (ra && !h && p0->layout == 2) C3_ForkBlocks(c, k, ra);   /* (a street fork: city blocks between its roads) */
            if (ra) C3_DropFill(c, k, h, &r0, &r1, tex, ra);   /* (the Sierra: the valley under the drop) */   /* the ground between the carriageways (built once, with A) */
            if (ra && c->skirts && (c->skirtEnd <= 0 || k < c->skirtEnd) && !(p0->layout == 2 && c->hide == 1 + h)) { int fi = p0->layout == 2 ? C3_MidCut(c, k, h) : -1; c->skNo = c->skSink = 0; if (fi >= 0) { if (C3_FitInner(c, k, h) >= 0 || C3_SeamFillOn(c, k)) c->skNo = 1 << fi; else c->skSink = 1 << fi; } C3_Skirt(   /* (split roads: only the camera's carriageway - the other one's, at its own height, roofed the join) */c, k, &r0, &r1, s0->kind, tex, walk ? 0xff000000u | (ra->pal[0xfd] & 0xffffffu) : 0, s0, ra); c->skNo = c->skSink = 0; }   /* town ground beyond the sidewalk: the flat colour 0xfd of WheelTrackPolyDraw */   /* (cross street: C3_Roadside covers both sides) */
            c->skOn = 0;
            if (ra && s0->kind >= SEC_WALL1 && s0->kind <= SEC_WALL_SPLIT) C3_Sea(c, k, s0, o0, s1, o1, ra);
            if (ra) C3_CoastCap(c, k, &r0, &r1, s0, s1, ra);
            if (s0->kind == SEC_WALL_SPLIT && s1->kind == SEC_WALL_SPLIT) C3_Tunnel(c, k, h, s0, o0, s1, o1, ra, tex[2], &r0, &r1);   /* (Peninsula 385..413, 475..499; the rock: the left cliff face's texture) */
            {   int nr0 = c->nv, j; C3_Lanes(c, k, s0, o0, s1, o1, ra, walk && !(s0->kindFlags & 0x20) ? C3_GUTD : 0);   /* the road surface: vertex alpha 248 (render3d.h: Video / Esc "Road" = new asphalt, a sheen in the sun) */
                for (j = nr0; j < c->nv; j++) if ((c->v[j].rgba >> 24) == 0xff) c->v[j].rgba = (c->v[j].rgba & 0xffffffu) | 0xf8000000u; }
            if (walk) C3_Roadside(c, k, h, s0, o0, s1, o1, ra);
            if (ra) C3_BandBuildings(c, k, h, s0, &r0, &r1, ra);
            if (ra && ra->ext && k < ra->next) { int sd; for (sd = 0; sd < 2; sd++) if ((ra->ext[k].gutter[h & 1][sd] & 3) == 1 && C3_SideKind(ra, s0, k, h, sd) == SEC_PROFILE) {   /* (a terrain side's gutter) */
                double km, rl, gw, gdp; C3_EdgeStyle(ra, k, h, sd, &km, &rl, &gw, &gdp);
                double kb = C3_SideWalk(ra, s0, k, h, sd) ? C3_KERB * km : 0, e0 = (sd ? (s0->laneEdgeR < s0->edgeR ? s0->laneEdgeR : s0->edgeR) : (s0->laneEdgeL > s0->edgeL ? s0->laneEdgeL : s0->edgeL)) + o0;
                double e1 = (sd ? (s1->laneEdgeR < s1->edgeR ? s1->laneEdgeR : s1->edgeR) : (s1->laneEdgeL > s1->edgeL ? s1->laneEdgeL : s1->edgeL)) + o1;
                double k1, r1, g1, d1, kb1; C3_EdgeStyle(ra, k + 1, h, sd, &k1, &r1, &g1, &d1); kb1 = C3_SideWalk(ra, s1, k + 1, h, sd) ? C3_KERB * k1 : 0;   /* (its end: the next piece's curb) */
                C3_Gutter(c, k, sd, e0, e1, kb, kb1, gdp, gw, gdp); } }
            int inTun; {   static int tp = -1; if (tp < 0) tp = getenv("RR_TUNNELPROPS") && atoi(getenv("RR_TUNNELPROPS")) == 1;   /* inside a tunnel no lights, rails or props (the course's sprites, the verge's
                                                                    structures, the turn rails, the lane obstacles - user note 2026-12-13 Pacific Highway 2252 "In the tunnel can you remove these lights please.
                                                                    Also remove safety rail inside the tunnel and props"); RR_TUNNELPROPS=1 keeps them */
                inTun = !tp && s0->kind == SEC_WALL_SPLIT && s1->kind == SEC_WALL_SPLIT; }
            if (ra) { if (!inTun) { C3_Sprites(c, k, h, s0, o0, ra); C3_SideStructs(c, k, h, s0, o0, s1, o1, ra); C3_TurnRails(c, k, h, s0, o0, s1, o1, ra); C3_SierraRails(c, k, h, s0, o0, s1, o1, ra); } if (!h) { C3_ForkGore(c, k); C3_GoreGreen(c, k); } if (!h) C3_ForkLights(c, k, s0, ra); if (!inTun && s0->kind != SEC_WALL_SPLIT) C3_RoadSigns(c, k, h, s0, ra);   /* (no sign in a tunnel: it stood in the wall - user note 2026-12-14
                                                                                        Pacific Highway 4854 "theres a sign in the side of the tunnel") */ if (!inTun) C3_RoadObstacles(c, k, h, s0, ra); if (!h && g_c3FallTex) C3_Waterfalls(c, k, s0, s1, &r0, &r1, ra); if (!h && g_c3GroundTrack == 4) { C3_Stream(c, k, s0, &r0, &r1, ra); C3_NapaFields(c, k, &r0, &r1, ra); } if (!h) { C3_CliffTops(c, k, &r0, &r1); C3_HutHill(c, k, s0, &r0, &r1, ra); } C3_CliffFoot(c, k, h, s0, &r0, &r1, ra); }   /* (+ the road signs) */   /* (a fitted fork's gore: rails, barrels) */
            if (s0->kind == SEC_WALL_SPLIT && s1->kind == SEC_WALL_SPLIT) { int j; for (j = nv0; j < c->nv; j++) if ((c->v[j].rgba >> 24) == 0xff || (c->v[j].rgba >> 24) == 0xf8 || (c->v[j].rgba >> 24) == (C3_GROUNDA >> 24)) c->v[j].rgba = (c->v[j].rgba & 0xffffffu) | 0xf9000000u; }   /* under a roof (a tunnel: vertex alpha 249) - no rain, puddles or snow there (render3d.h) */
        }
    }
    c->fr = c->frame; c->snapN = 0;
    if (ra && getenv("RR_STRIPAT") && ra->nground > C3_GGRAVEL) { int at = atoi(getenv("RR_STRIPAT")), j, tt; for (j = nvFrom; j + 5 < c->nv; j += 3) if (c->vpiece[j] == at && (tt = (int)c->v[j].tex) >= 0 && tt < ra->ntex && (tt == ra->ground0 + C3_GGRAVEL || ra->tex[tt].edgeOf == ra->ground0 + C3_GGRAVEL + 1))
        LOG("gravel k %d tex %d %.8s a %02x rgb %06x uv %.2f %.2f / %.2f %.2f / %.2f %.2f at %.0f %.0f / %.0f %.0f / %.0f %.0f", at, tt, ra->tex[tt].name, c->v[j].rgba >> 24, c->v[j].rgba & 0xffffff, c->v[j].u, c->v[j].v, c->v[j + 1].u, c->v[j + 1].v, c->v[j + 2].u, c->v[j + 2].v, c->v[j].x, c->v[j].z, c->v[j + 1].x, c->v[j + 1].z, c->v[j + 2].x, c->v[j + 2].z); }
    if (ra && ra->gravelTex && ra->nground > C3_GGRAVEL) { int j, g = ra->ground0 + C3_GGRAVEL;   /* (all GRAVEL: the modelled stones, laid by the shader over the world - u + 1024 tells it; vertex alpha 239) */
        for (j = nvFrom; j < c->nv; j++) { int t = (int)c->v[j].tex;   /* (its ragged edges over a neighbour / the road - C3_EdgeTex: u = 2048 + how far across, v along; the shader tears them stone by stone) */
            if (t >= 0 && t < ra->ntex && t != g && ra->tex[t].edgeOf == g + 1) { double s = c->v[j].u, w = c->v[j].v; if (ra->tex[t].edgeDir == 1) { double q = s; s = 1 - w; w = q; }
                c->v[j].tex = (float)(ra->gravelTex - 1); c->v[j].u = (float)(2048 + s); c->v[j].v = (float)w; c->v[j].rgba = (c->v[j].rgba & 0xffffffu) | 0xef000000u; } }
        for (j = nvFrom; j < c->nv; j++) if ((int)c->v[j].tex == g && c->v[j].tex == (float)g) { unsigned al = c->v[j].rgba >> 24; c->v[j].tex = (float)(ra->gravelTex - 1); c->v[j].u += 1024;
            if (al == 0xff || al == (C3_GROUNDA >> 24)) c->v[j].rgba = (c->v[j].rgba & 0xffffffu) | 0xef000000u; } }
    if (ra && ra->nground > C3_GCLIFF && ra->cliffTex && ra->cliffH && !getenv("RR_OLDCLIFFREST")) {   /* what still has the old CLIFF picture - a face C3_CliffRock did not take (low or gentle at one end), a step
                                                                     between two sections, a skirt: the same modelled rock laid over the world, in the cliff's own colour (user 2026-12-27 "i can still see the old rock texture"); RR_OLDCLIFFREST=1 as before */
        int j, v, q, old = ra->ground0 + C3_GCLIFF, lk = -1, tex = 0, n = 0, lg = getenv("RR_CKLOG") != NULL, ll = -9; double col[3] = { 1, 1, 1 };
        for (j = nvFrom; j + 2 < c->nv; j += 3) { int t = (int)c->v[j].tex, bg = t >= C3_BG - 1, k; const C3Frame *fr; double dx, dz, base; float nx, ny, nz; int steep;
            if ((bg ? t - C3_BG : t) != old) continue;
            k = c->vpiece[j]; if (k < 0) k = 0; if (k > c->n - 1) k = c->n - 1;
            if (k != lk) { lk = k; C3_CkColour(c, k, ra, old, col, &tex); }
            fr = (c->fr ? c->fr : c->frame) + k; dx = fr[1].x - fr[0].x; dz = fr[1].z - fr[0].z; { double l = sqrt(dx * dx + dz * dz); if (l < 1) continue; dx /= l; dz /= l; }
            base = floor((double)k * c->L / C3_CKTILE);
            {   float ax = c->v[j + 1].x - c->v[j].x, ay = c->v[j + 1].y - c->v[j].y, az = c->v[j + 1].z - c->v[j].z, bx = c->v[j + 2].x - c->v[j].x, by = c->v[j + 2].y - c->v[j].y, bz = c->v[j + 2].z - c->v[j].z, l;
                nx = ay * bz - az * by; ny = az * bx - ax * bz; nz = ax * by - ay * bx; l = (float)sqrt(nx * nx + ny * ny + nz * nz); if (l > 0) { nx /= l; ny /= l; nz /= l; } }
            steep = fabs(ny) < 0.8; if (lg && k != ll) { ll = k; LOG("ck rest k %d steep %d bg %d y %.0f..%.0f", k, steep, bg, c->v[j].y - fr->y, c->v[j + 2].y - fr->y); }
            for (v = 0; v < 3; v++) { C3Vert *V = &c->v[j + v]; double px = V->x - fr->x, pz = V->z - fr->z, al = k * c->L + px * dx + pz * dz, la = px * dz - pz * dx, H = V->y - fr->y, up, s, across = fabs(nx * dx + nz * dz); unsigned o = V->rgba & 0xff000000u;
                if (steep && across > 0.7) al = k * c->L + la;   /* (a face across the road's way: along itself) */
                up = steep ? H : la; s = 0.42 + 0.62 * C3_CkSample(ra->cliffH, al, H, 1); if (s > 1) s = 1;
                V->u = (float)(al / C3_CKTILE - base + 64); V->v = (float)(-up / C3_CKTILE); V->tex = (float)(tex + (bg ? C3_BG : 0));
                if (!bg) o = 0xfc000000u; for (q = 0; q < 3; q++) { double z = 235 * s * col[q]; o |= (unsigned)(z > 255 ? 255 : z) << (q * 8); } V->rgba = o; }
            n += 3; }
        if (lg) LOG("ck rest: %d vertices (pieces %d .. %d)", n, k0, k1); }
    if (ra && ra->nground > C3_GCLIFF && (g_c3CliffLvTex[3] | g_c3CliffLvTex[4] | g_c3CliffLvTex[5])) {   /* (the cliff faces of levels 3 .. 5's stretches: their own rock - g_c3CliffLvTex,
                                                                                  the course's own cliff walls g_c3CliffLvTall) */
        static unsigned char kindOf[8192]; static const void *kRa; static int kN; int j, lk = -1, lv = 0, nRe[3] = { 0, 0, 0 };
        if (kRa != (const void *)ra || kN != ra->ntex) { int t; kRa = ra; kN = ra->ntex;   /* (each texture: 1 CLIFF on the ground, 2 a cliff wall of the course's own, 0 neither) */
            for (t = 0; t < ra->ntex && t < 8192; t++) { const char *n = ra->tex[t].name; int wall = t < ra->ground0 && (!strcmp(n, "CLIFF") || !strncmp(n, "CLIFFU", 6) || !strncmp(n, "CLIFF3", 6) || !strncmp(n, "CLIFF6", 6) || !strncmp(n, "CLIFFM", 6));
                kindOf[t] = (unsigned char)(t == ra->ground0 + C3_GCLIFF ? 1 : wall ? (ra->tex[t].w >= ra->tex[t].h ? 1 : 2) : 0);   /* (the course's own: a square picture's place the square rock, a tall one's the tall) */
                if (wall) LOG("world3d: cliff wall picture %d %.8s %d x %d -> levels 3 - 5's", t, n, ra->tex[t].w, ra->tex[t].h); } }
        {   static int at = -2; if (at == -2) at = getenv("RR_TEXAT") ? atoi(getenv("RR_TEXAT")) : -1;   /* (test switch RR_TEXAT=<piece>: the textures of that piece's mesh) */
            if (at >= k0 && at < k1) { int seen[48], ns = 0, q; char m[600], *w = m; w += sprintf(w, "texat %d:", at);
                for (j = nvFrom; j < c->nv && ns < 48; j++) if (c->vpiece[j] == at) { int t = (int)c->v[j].tex; if (t >= C3_BG - 1) t -= C3_BG; for (q = 0; q < ns && seen[q] != t; q++) ; if (q == ns) { seen[ns++] = t; if (w - m < 540 && t >= 0 && t < ra->ntex) w += sprintf(w, " %d=%.8s(%dx%d)", t, ra->tex[t].name, ra->tex[t].w, ra->tex[t].h); } }
                LOG("%s", m); } }
        for (j = nvFrom; j < c->nv; j++) { int t = (int)c->v[j].tex, bg = t >= C3_BG - 1, tt = bg ? t - C3_BG : t, kd, nt;
            if (tt < 0 || tt >= kN || tt >= 8192 || !(kd = kindOf[tt])) continue;
            if (c->vpiece[j] != lk) { lk = c->vpiece[j]; lv = C3_LevelOf(c, lk); }
            if (lv < 3 || lv > 5 || !(nt = kd == 1 ? g_c3CliffLvTex[lv] : g_c3CliffLvTall[lv])) continue;
            c->v[j].tex = (float)(nt - 1 + (bg ? C3_BG : 0)); nRe[kd]++; }
        {   static int nl; if (nl < 3 && (nRe[1] | nRe[2])) { nl++; LOG("world3d: the cliffs of levels 3 - 5: %d CLIFF vertices, %d of the course's cliff walls (pieces %d .. %d)", nRe[1], nRe[2], k0, k1); } } }
}

/* build frames + the whole mesh for segment length L */
/* the bad laterals smoothed (user 2026-12-28 "Can you also smoothen out any laterals that are bad"), on the drawn copy of the course only - the heights and the game's own road stay:
   a terrain side's P0 .. P2 (measured from the verge's outer edge) hopping in and out from piece to piece - Napa 1..700, Pacific Highway 367..1460 - or stepping 240 .. 1200 in one piece
   (Sierra 1264): averaged over C3_LATW pieces either side, by how bad it is there (a step under C3_LATLO a piece not at all, over C3_LATHI fully); a run's ends, buildings, cliffs and
   streets as they are.  Forks: each side's outer road (A's or B's), so it runs on through the split and the join; the inner sides are cut on the middle line anyway.
   And the road's own edge: a notch (Sierra 2560: 500 -> 274 and back over 9 pieces) filled, a lane there all at once (Peninsula 4841, Napa 3468) eased in over C3_LATLANE pieces.
   RR_OLDLAT=1: as before; analysis\latscan.py measures */
enum { C3_LATW = 7, C3_LATLO = 80, C3_LATHI = 220, C3_LATLANE = 7 };
static int C3_LatHalf(const C3Course *c, int k, int sd) { return c->piece[k].layout == 2 && C3_InnerSide(c, k, 0) == sd ? 1 : 0; }
static void C3_SmoothLaterals(C3Course *c, const RxAssets *ra)
{   int sd, k, i, j, a, b, nT = 0, nR = 0; double *v, *w, *o; static int off = -1; if (off < 0) off = getenv("RR_OLDLAT") != NULL;
    if (off || !ra || c->n < 20 || !(v = (double *)malloc(sizeof(double) * c->n * 8))) return;
    o = v + 3 * c->n; w = v + 6 * c->n;
    for (sd = 0; sd < 2; sd++) { int sg = sd ? 1 : -1;
        for (k = 8; k < c->n - 16; k++) { RoadPiece *q = c->piece; int *le = &(sd ? &q[k].halfA.laneEdgeR : &q[k].halfA.laneEdgeL)[0], prev, now, back, ok = 1;   /* the road's edge */
            #define LE_(x) (sd ? q[x].halfA.laneEdgeR : q[x].halfA.laneEdgeL)
            #define OE_(x) (sd ? q[x].halfA.outerR : q[x].halfA.outerL)
            (void)le; for (j = k - 8; j < k + 15; j++) if (q[j].layout == 2 || q[j].halfA.kind != SEC_PROFILE) { ok = 0; break; }
            if (!ok) continue;
            prev = LE_(k - 1); now = LE_(k);
            if ((prev - now) * sg > 150) {   /* in: a notch where it comes back - filled */
                for (back = k + 1; back < k + 14 && LE_(back) != prev; back++) ;
                if (back < k + 14) { int ow = OE_(k - 1); for (j = k; j < back; j++) { int d = ow - OE_(j); if (sd) { q[j].halfA.laneEdgeR = prev; q[j].halfA.outerR = ow; } else { q[j].halfA.laneEdgeL = prev; q[j].halfA.outerL = ow; }
                        for (i = 0; i < 3; i++) q[j].halfA.profile[(i * 2 + sd) * 2] += d; }
                    LOG("world3d: laterals: the road's %s edge filled at %d..%d", sd ? "right" : "left", k, back - 1); nR++; } }
            else if ((now - prev) * sg > 150) { int ow = OE_(k), op = OE_(k - 1);   /* out: a whole lane at once - eased in over the pieces before */
                for (j = k - C3_LATLANE; j < k; j++) if (LE_(j) != prev) ok = 0;
                if (ok) { for (j = k - C3_LATLANE; j < k; j++) { double t = (double)(j - (k - C3_LATLANE)) / C3_LATLANE; int e = (int)(prev + (now - prev) * t), u = (int)(op + (ow - op) * t), d = u - OE_(j), n1 = sd ? q[k].halfA.laneR : q[k].halfA.laneL; RoadSection *s = &q[j].halfA;
                        if (sd) { s->laneEdgeR = e; if (s->edgeR < e) s->edgeR = e; s->outerR = u; s->laneR = (int)((s->laneR & ~0xff) + (n1 - (s->laneR & ~0xff)) * t); s->lanesR = (unsigned char)((s->laneR + 255) >> 8); } else { s->laneEdgeL = e; if (s->edgeL > e) s->edgeL = e; s->outerL = u; s->laneL = (int)((s->laneL & ~0xff) + (n1 - (s->laneL & ~0xff)) * t); s->lanesL = (unsigned char)((s->laneL + 255) >> 8); }
                        for (i = 0; i < 3; i++) s->profile[(i * 2 + sd) * 2] += d; }
                    LOG("world3d: laterals: a lane eased in on the %s, %d..%d", sd ? "right" : "left", k - C3_LATLANE, k); nR++; } } }
        #undef LE_
        #undef OE_
        for (k = 0; k < c->n; k++) { int h = C3_LatHalf(c, k, sd); const RoadSection *s = h ? &c->piece[k].halfB : &c->piece[k].halfA; double lo = 0;
            w[k] = s->kind == SEC_PROFILE && !C3_SideBld(ra, s, k, h, sd) ? 0 : -1;
            for (i = 0; i < 3; i++) { double x = sg * (double)(s->profile[(i * 2 + sd) * 2] - (sd ? s->outerR : s->outerL)); if (x < lo) x = lo; v[i * c->n + k] = o[i * c->n + k] = lo = x; } }
        for (a = 0; a < c->n; a = b + 1) { b = a; if (w[a] < 0) continue;
            while (b + 1 < c->n && w[b + 1] >= 0) b++;
            for (k = a; k < b; k++) { double m = 0, e; for (i = 0; i < 3; i++) { double d = fabs(v[i * c->n + k + 1] - v[i * c->n + k]); if (d > m) m = d; }   /* (the step k .. k + 1, felt C3_LATW pieces about) */
                e = (m - C3_LATLO) / (C3_LATHI - C3_LATLO); if (e <= 0) continue; if (e > 1) e = 1;
                for (j = k - C3_LATW < a ? a : k - C3_LATW; j <= b && j <= k + 1 + C3_LATW; j++) { double dj = j <= k ? k - j : j - k - 1, f = e * (1 - dj / (C3_LATW + 1)) * 1.6; if (f > e) f = e; if (f > w[j]) w[j] = f; } }
            for (k = a; k <= b; k++) if (w[k] > 0) { int r = k - a < b - k ? k - a : b - k, h = C3_LatHalf(c, k, sd); RoadSection *s = h ? &c->piece[k].halfB : &c->piece[k].halfA; if (r > C3_LATW) r = C3_LATW;
                for (i = 0; i < 3; i++) { double sm = 0, sw = 0, x; for (j = -r; j <= r; j++) { double g = exp(-j * j / 12.5); sm += g * v[i * c->n + k + j]; sw += g; }   /* (sigma 2.5 pieces) */
                    x = v[i * c->n + k] + (sm / sw - v[i * c->n + k]) * w[k];
                    if ((s->profile[(i * 2 + sd) * 2] - (sd ? s->outerR : s->outerL)) * sg < 0) s->profile[(i * 2 + sd) * 2 + 1] = i ? s->profile[((i - 1) * 2 + sd) * 2 + 1] : 0;   /* (a point inside the verge: C3_Side lays it on the edge at road level and never reads its height - anything, -11068 at Napa 3459) */
                    s->profile[(i * 2 + sd) * 2] = (sd ? s->outerR : s->outerL) + (int)(sg * x); }
                nT++; } } }
    free(v); LOG("world3d: laterals: %d sides smoothed, %d road edges", nT, nR);
}
static void C3_Build(C3Course *c, double L, RxAssets *ra)
{
    c->L = L; c->nv = 0;
    if (getenv("RR_CKLOG")) { int k, s = -1; for (k = 0; k <= c->n; k++) { int in = k < c->n && c->piece[k].halfA.kind == SEC_WALL_SPLIT; if (in && s < 0) s = k; if (!in && s >= 0) { LOG("ck tunnel %d .. %d", s, k - 1); s = -1; } } }   /* (test switch: where the tunnels are) */
    C3_Frames(c); C3_FramesB(c); c->fr = c->frame; C3_SmoothLaterals(c, ra);
    c->nbldg = 0; c->recBldg = 1;
    C3_BuildRange(c, 0, c->n - 1, ra);
    c->recBldg = 0;
}

/* sort the triangle list by texture into batches (the renderer draws one texture per batch), stable: within a batch the triangles stay in piece order
   (vpiece ascending, as built), so a range of pieces is one run of every batch */
typedef struct C3Batch { int first, count, tex; } C3Batch;   /* tex >= C3_BG - 1: a background batch (skirts, C3_Skirt) of texture tex - C3_BG */
static int C3_Batches(C3Course *c, C3Batch *out, int max)
{
    int i, n = 0, t, lo = 0x7fffffff, hi = -1, nt, *start; C3Vert *sorted; int *sp;
    if (c->nv <= 0) return 0;
    for (i = 0; i < c->nv; i += 3) { t = (int)c->v[i].tex; if (t < lo) lo = t; if (t > hi) hi = t; }
    nt = hi - lo + 1;
    if (c->nv > 2000000) {   /* (a whole course: sorted into blocks of its own, put in place of the unsorted ones - the kept buffers below stayed for good, 250 .. 690 MB) */
        sorted = (C3Vert *)malloc(sizeof(C3Vert) * c->nv); sp = sorted ? (int *)malloc(sizeof(int) * c->nv) : NULL; if (!sp) { free(sorted); return 0; } }
    else {   static C3Vert *sv; static int *spv, cap;   /* (kept from call to call: the live stretch is batched every q pieces - its 24 MB allocated each time was part of the hitch) */
        if (cap < c->nv) { C3Vert *a2 = (C3Vert *)realloc(sv, sizeof(C3Vert) * (c->nv + c->nv / 4)); int *b2 = a2 ? (int *)realloc(spv, sizeof(int) * (c->nv + c->nv / 4)) : NULL;
            if (a2) sv = a2; if (b2) spv = b2; if (!a2 || !b2) return 0; cap = c->nv + c->nv / 4; }
        sorted = sv; sp = spv; }
    start = (int *)calloc(nt + 1, sizeof(int));
    if (!start) { if (c->nv > 2000000) { free(sorted); free(sp); } return 0; }
    for (i = 0; i < c->nv; i += 3) start[(int)c->v[i].tex - lo + 1] += 3;
    for (t = 0; t < nt; t++) start[t + 1] += start[t];
    for (t = 0; t < nt && n < max; t++) if (start[t + 1] > start[t]) { out[n].first = start[t]; out[n].count = start[t + 1] - start[t]; out[n].tex = t + lo; n++; }
    for (i = 0; i < c->nv; i += 3) {
        int o = start[(int)c->v[i].tex - lo]; start[(int)c->v[i].tex - lo] += 3;
        sorted[o] = c->v[i]; sorted[o + 1] = c->v[i + 1]; sorted[o + 2] = c->v[i + 2]; sp[o] = sp[o + 1] = sp[o + 2] = c->vpiece[i];
    }
    if (c->nv > 2000000) { free(c->v); free(c->vpiece); c->v = sorted; c->vpiece = sp; c->cap = c->nv; }
    else { memcpy(c->v, sorted, sizeof(C3Vert) * c->nv); memcpy(c->vpiece, sp, sizeof(int) * c->nv); }
    free(start);
    for (t = 0; t < n; t++) if (out[t].tex >= C3_BG - 1) for (i = out[t].first; i < out[t].first + out[t].count; i++) c->v[i].tex -= (float)C3_BG;   /* (the shader sees the texture / -1) */
    return n;
}

/* the first vertex of batch b whose piece is >= k (the batch is in piece order) */
static int C3_BatchCut(const C3Course *c, const C3Batch *b, int k)
{
    int lo = b->first / 3, hi = (b->first + b->count) / 3;   /* in triangles */
    while (lo < hi) { int m = (lo + hi) / 2; if (c->vpiece[m * 3] < k) lo = m + 1; else hi = m; }
    return lo * 3;
}

/* ---- loading an RR_EXTRACT file (RRX1, format in the tracker) ---- */
static int C3_LoadRrx(C3Course *c, const char *path)
{
    unsigned hdr[16]; FILE *f = fopen(path, "rb");
    memset(c, 0, sizeof *c);
    if (!f) return 0;
    if (fread(hdr, 4, 16, f) != 16 || hdr[0] != 0x31585252 || hdr[2] != sizeof(RoadPiece)) { fclose(f); return 0; }
    c->n = (int)hdr[3]; c->start = (int)(hdr[4] - hdr[5]) >> 8; c->finish = (int)hdr[6];
    c->piece = (RoadPiece *)malloc(sizeof(RoadPiece) * c->n);
    if (fread(c->piece, sizeof(RoadPiece), c->n, f) != (size_t)c->n) { fclose(f); return 0; }
    fclose(f);
    return 1;
}
#endif
