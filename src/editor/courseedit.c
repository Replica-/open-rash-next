/* editor\courseedit.c - the Course Editor (user, 2026-11-16: "make a new application please that lets me open the course tracks and edit them ... every
 * feature editable").  A Windows program of its own (scripts\build_editor.ps1 -> analysis\build\editor\CourseEdit.exe), not part of the game.
 *
 * What it edits: a course = one track's road, as the game's road generator builds it - one record per road segment (road\road_types.h RoadPiece,
 * both carriageways' RoadSection).  As in the original, every level races the same road, finishing further along it (each level's finish marker is
 * shown; user, 2026-11-16: "revert the behaviour back to the original design. just do one road per track").  It opens the track's level 5 extract
 * (world3d\t<track>_l5.rrx: the whole road with its forks, as a race has it; made with the game's own extractor, the original
 * course, when it is not there yet), lays an edited course over it (mods\courses\t<track>.rrc, road\course_edit.h) and saves edits there: the
 * game puts them into the road as it generates it (road\course_edit.c), so riders and traffic race the edited course.
 * The course keeps the original's length and its split roads where they are; every field of every piece is editable.
 *
 * Window: the pieces (left; several can be chosen), their fields (right: value, original, what it shows), the plan and the height profile (bottom:
 * click to choose a piece), the course in 3D as True 3D draws it (middle: drag to look round, wheel = distance, click = choose).  A field: double-click
 * it for a picker (thumbnails, the kinds, the flag bits, a slider), Enter to type a value, "+=n" to add n, or "a..b" to ramp from a to b over the chosen
 * pieces.  The 3D panel is True 3D only (the editor's own flat view is gone - user, 2026-12-17): the game itself draws the course there - the race
 * started with the edits, saved or not (RR_COURSEEDITFILE), held still, with the editor's camera, the editor's grid / labels / vertices drawn over it
 * (src\platform\viewer_api.h); Reload game (F6) starts it again with the edits as they are now.  Ctrl+Z / Ctrl+Y undo / redo, Ctrl+S save, Ctrl+C / Ctrl+V a piece's
 * sections onto the chosen pieces, F5 test drive (the game straight into a race on the saved course).
 *
 *   CourseEdit.exe [-data <the game's data folder>] [-game <OpenRash.exe>] [-track 1..5] [-level 1..5] [-piece <n>]   (tests: [-pick <field>] [-gamerenderer 0: no game - the automation hooks' default] [-testclick x y])
 */
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <commctrl.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <SDL3/SDL.h>

static FILE *g_log;
#define LOG(...) do { if (g_log) { fprintf(g_log, __VA_ARGS__); fputc(10, g_log); fflush(g_log); } } while (0)
static int g_pfOn = -1; static double g_pfGpu[3]; static int g_pfGpuN;   /* (render3d.h's GPU timer: off) */
#include "../platform/viewer_api.h"
/* the overlay over the game's picture (viewer_api.h RrvOverlay): while g_ovRec is on, the 3D view's drawing calls below (and course_marks.h's) are kept
   as 2D primitives in g_ovP instead of drawn - the game draws them over its True 3D picture.  Off: SDL as usual (the panel before the game is up) */
static RrvPrim *g_ovP; static int g_ovN, g_ovRec; static unsigned g_ovCol = 0xffffffffu;
static RrvPrim *OvAdd(int type) { RrvPrim *p; if (!g_ovP || g_ovN >= RRV_OVMAX) return NULL; p = &g_ovP[g_ovN++]; memset(p, 0, sizeof *p); p->type = type; p->col[0] = g_ovCol; return p; }
static bool OvColor(SDL_Renderer *r, Uint8 R, Uint8 G, Uint8 B, Uint8 A) { g_ovCol = (unsigned)R | (unsigned)G << 8 | (unsigned)B << 16 | (unsigned)A << 24; return (SDL_SetRenderDrawColor)(r, R, G, B, A); }
static bool OvLine(SDL_Renderer *r, float x0, float y0, float x1, float y1)
{   RrvPrim *p; if (!g_ovRec) return (SDL_RenderLine)(r, x0, y0, x1, y1); if ((p = OvAdd(RRVP_LINE)) != NULL) { p->x[0] = x0; p->y[0] = y0; p->x[1] = x1; p->y[1] = y1; } return true; }
static bool OvBox(SDL_Renderer *r, const SDL_FRect *q, int fill)
{   RrvPrim *p; if (!g_ovRec) return fill ? (SDL_RenderFillRect)(r, q) : (SDL_RenderRect)(r, q); if (q && (p = OvAdd(fill ? RRVP_FILL : RRVP_RECT)) != NULL) { p->x[0] = q->x; p->y[0] = q->y; p->x[1] = q->w; p->y[1] = q->h; } return true; }
static bool OvText(SDL_Renderer *r, float x, float y, const char *s)
{   RrvPrim *p; if (!g_ovRec) return (SDL_RenderDebugText)(r, x, y, s); if ((p = OvAdd(RRVP_TEXT)) != NULL) { p->x[0] = x; p->y[0] = y; strncpy(p->text, s, sizeof p->text); } return true; }
static bool OvGeom(SDL_Renderer *r, SDL_Texture *t, const SDL_Vertex *v, int nv, const int *idx, int ni)
{   int i, j; if (!g_ovRec) return (SDL_RenderGeometry)(r, t, v, nv, idx, ni);
    for (i = 0; i + 2 < (idx ? ni : nv); i += 3) { RrvPrim *p = OvAdd(RRVP_TRI); if (!p) break;
        for (j = 0; j < 3; j++) { const SDL_Vertex *q = &v[idx ? idx[i + j] : i + j]; p->x[j] = q->position.x; p->y[j] = q->position.y;
            p->col[j] = (unsigned)(q->color.r * 255.0f + 0.5f) | (unsigned)(q->color.g * 255.0f + 0.5f) << 8 | (unsigned)(q->color.b * 255.0f + 0.5f) << 16 | (unsigned)(q->color.a * 255.0f + 0.5f) << 24; } }
    return true; }
#define SDL_SetRenderDrawColor(r, R, G, B, A) OvColor(r, R, G, B, A)
#define SDL_RenderLine(r, x0, y0, x1, y1) OvLine(r, x0, y0, x1, y1)
#define SDL_RenderFillRect(r, q) OvBox(r, q, 1)
#define SDL_RenderRect(r, q) OvBox(r, q, 0)
#define SDL_RenderDebugText(r, x, y, s) OvText(r, x, y, s)
#define SDL_RenderGeometry(r, t, v, nv, idx, ni) OvGeom(r, t, v, nv, idx, ni)
#include "../platform/world3d/course3d.h"
#include "../platform/world3d/ground_art.h"
#include "../platform/world3d/render3d.h"
#include "../platform/world3d/course_marks.h"
#include "../road/course_edit.h"

#define CE_MAXCURVE 51   /* the plan's sharpest turn a piece (RoadSection.curve): the original tracks' sharpest (Pacific Highway 51 = 4.4 degrees; the game takes +-90 - user, 2026-11-19
                            "the corners are too tight" ... "cap it at 4.4 please") */
#define CE_STEEP 20      /* the plan marks a piece turning more than this (RoadSection.curve) in red - well inside CE_MAXCURVE, but the game pushes a bike out on a bend by its curve: the originals' forks
                            mostly 8 .. 10, a tenth of their pieces past 22 (user, 2026-11-23: an alert above 20) */
#define CE_L   (2.07 * 320.0)   /* segment length in lateral units (as True 3D: world3d.inc W3_L) */
#define CE_RANGE 200            /* pieces built round the 3D view's piece */

/* ---------------------------------------------------------------- the course */
static C3Course g_c; static RxAssets g_ra; static RoadPiece *g_orig; static int g_piece0, g_track = 1, g_level = 5, g_open, g_dirty;
/* pieces put in / taken out (the plan: a dragged point's stretches given the pieces their length needs): each piece is made from an original one (g_src;
   the same twice = one put in, one missed = one taken out); g_orig[i] = original piece g_src[i], so "changed" stays per piece (road\course_edit.h) */
static int g_pEnd = -1;   /* (the plan: a course being built - the road drawn to this piece (New track: the start; Shift+click lays it on: PlanExtend); -1 the whole course) */
static int g_lock[2] = { -1, -1 };   /* locked plan points (user, 2026-11-21: "lock vertex points by right clicking on them ... only two vertex points can be locked and
                                        you can only right click drag on the ones between the lock points ... if there is no 2nd lock then anything past the first lock point can be
                                        moved but nothing before it"): -1 none; a right-drag bends only the road between them (PlanConformDrag) */
static int g_forkFrom = -1;   /* (a fork begun - "Fork from here": its first piece, -1 none; drawn magenta on the plan) */
static int g_lvFin0[5], g_lvFin[5];   /* each level's finish (its marker: a section with kindArg 7, level; road\road_build.c rr_RoadSectionFill): in the extract / the course now (-1 none) */
static RoadPiece *g_ext; static int g_n0, *g_src, g_start0, g_finish0, g_pcurOwn; static unsigned (*g_pcur0)[6]; static unsigned short (*g_bind0)[2][4];
static void CourseSet(int n, RoadPiece *pc, int *src);
static char g_dataDir[MAX_PATH], g_gameExe[MAX_PATH], g_status[256];
static int *g_sel, g_nsel, g_focus;   /* the chosen pieces (ascending), the piece the views show */
static int g_half;                    /* the carriageway edited: 0 = A, 1 = B (split roads) */
static int g_pvSel = -1, g_pvSelH;    /* the plan's chosen point (its piece; -1 none), on A / B (g_pvSelH) */
typedef struct PlanMove { int k, half, kp, kn; double tx, tz; } PlanMove;   /* a point dragged, not applied yet: point k (on A / B) to tx, tz, between the points kp, kn */
static PlanMove *g_mv; static int g_nmv, g_mvN;   /* the moves waiting (Enter applies them all), made on a course of g_mvN pieces */
static C3Course g_gc; static RxAssets g_gra; static int g_haveGame;   /* the course the game built from the edits (the game's renderer shows it; G marks) */
static unsigned char *g_gameDiff;   /* per piece: 1 = the game generated it differently from the editor's values (marked "G" in the list) */
static C3Course *g_vc = &g_c; static RxAssets *g_vra = &g_ra; static int g_vslot;  /* the course the 3D view shows: 0 = the edited pieces, 1 = the game's */
static void TexReset(int slot);   /* (below) */

static const unsigned char g_atan[264] = { 0,0,1,2,2,3,4,4,5,6,6,7,7,8,9,9,10,11,11,12,13,13,14,14,15,16,16,17,18,18,19,19,20,21,21,22,23,23,24,24,
    25,26,26,27,28,28,29,29,30,31,31,32,32,33,34,34,35,36,36,37,37,38,39,39,40,40,41,42,42,43,43,44,44,45,46,46,47,47,48,49,
    49,50,50,51,51,52,53,53,54,54,55,55,56,57,57,58,58,59,59,60,60,61,62,62,63,63,64,64,65,65,66,66,67,68,68,69,69,70,70,71,
    71,72,72,73,73,74,74,75,75,76,76,77,77,78,78,79,79,80,80,81,81,82,82,83,83,84,84,85,85,86,86,87,87,88,88,88,89,89,90,90,
    91,91,92,92,93,93,93,94,94,95,95,96,96,97,97,97,98,98,99,99,100,100,100,101,101,102,102,103,103,103,104,104,105,105,105,106,106,107,107,107,
    108,108,109,109,109,110,110,111,111,111,112,112,112,113,113,114,114,114,115,115,115,116,116,116,117,117,118,118,118,119,119,119,120,120,120,121,121,121,122,122,
    122,123,123,123,124,124,124,125,125,125,126,126,126,127,127,127,128 };
static int R88(int x) { if (x < 0) return -R88(-x); if (x < 0x101) return g_atan[x]; if (x < 0x10000) return 0x100 - R88((int)(0x10000 / (long long)x)); return 0x100; }   /* (game: system\fixmath.c rr_Reciprocal88) */

static RoadSection *Sec(int k, int half) { RoadPiece *p = &g_c.piece[k]; return (half && p->layout == 2) ? &p->halfB : &p->halfA; }
static RoadSection *OSec(int k, int half) { RoadPiece *p = &g_orig[k]; return (half && p->layout == 2) ? &p->halfB : &p->halfA; }

/* ---------------------------------------------------------------- the fields */
typedef struct Fld { const char *name; int off; char type; const char *help; } Fld;   /* type: 'i' int, 'b' unsigned byte */
static const Fld g_fld[] = {
    { "kind", 0x3c, 'b', "0 open road (verges, kerbs), 1 / 2 walls or cliffs, 3 walls + tunnel arch, 4 terrain profile, 5 side structures" },
    { "kind flags", 0x37, 'b', "8 / 0x10 banked verge left / right, 0x40 forces a tunnel, 0x80 a pit / line object" },
    { "kind arg 0", 0x38, 'b', "kind stream argument 0 (7 = a marker)" }, { "kind arg 1", 0x39, 'b', "kind stream argument 1 (tunnel lane-line style)" },
    { "kind arg 2", 0x3a, 'b', "kind stream argument 2 (side structure offset)" }, { "kind arg 3", 0x3b, 'b', "kind stream argument 3 (side structure sides)" },
    { "curve", 0xb8, 'i', "change of direction per segment (+ right, - left)" },
    { "hill", 0xbc, 'i', "change of height per segment (+ up, - down)" },
    { "lanes right", 0x2c, 'i', "lanes right of the centre line, 256 = one lane (edges follow)" },
    { "lanes left", 0x30, 'i', "lanes left of the centre line, 256 = one lane (edges follow)" },
    { "lane offset", 0xcc, 'i', "lateral offset of the lane grid (edges follow)" },
    { "road width", 0xc4, 'i', "lane edge right - lane edge left (follows the lanes)" },
    { "lane edge left", 0xe0, 'i', "lane-line edge left" }, { "lane edge right", 0xe4, 'i', "lane-line edge right" },
    { "road edge left", 0xd8, 'i', "edge of the road surface left" }, { "road edge right", 0xdc, 'i', "edge of the road surface right" },
    { "extent left", 0xd0, 'i', "outer lane extent left" }, { "extent right", 0xd4, 'i', "outer lane extent right" },
    { "verge width left", 0x138, 'i', "verge / sidewalk width left (outer edge follows)" }, { "verge width right", 0x13c, 'i', "verge / sidewalk width right" },
    { "verge outer left", 0xe8, 'i', "outer edge of the verge left" }, { "verge outer right", 0xec, 'i', "outer edge of the verge right" },
    { "kerb height left", 0x140, 'i', "verge / sidewalk height left" }, { "kerb height right", 0x144, 'i', "verge / sidewalk height right" },
    { "side texture left", 0x148, 'b', "roadside sprite group left (255 = none)" }, { "side texture right", 0x149, 'b', "roadside sprite group right" },
    { "side arg left", 0x14a, 'b', "roadside group argument left" }, { "side arg right", 0x14b, 'b', "roadside group argument right" },
    { "wall left x0", 0x14c, 'i', "wall / cliff left: foot (lateral)" }, { "wall left x1", 0x150, 'i', "wall left: top (lateral)" }, { "wall left height", 0x154, 'i', "wall left height (- = a drop: the coast)" },
    { "wall right x0", 0x158, 'i', "wall right: foot" }, { "wall right x1", 0x15c, 'i', "wall right: top" }, { "wall right height", 0x160, 'i', "wall right height (- = a drop)" },
    { "profile L0 x", 0xf0, 'i', "terrain point 1 left: lateral (kind 4)" }, { "profile L0 h", 0xf4, 'i', "terrain point 1 left: height" },
    { "profile R0 x", 0xf8, 'i', "terrain point 1 right: lateral" }, { "profile R0 h", 0xfc, 'i', "terrain point 1 right: height" },
    { "profile L1 x", 0x100, 'i', "terrain point 2 left" }, { "profile L1 h", 0x104, 'i', "" }, { "profile R1 x", 0x108, 'i', "terrain point 2 right" }, { "profile R1 h", 0x10c, 'i', "" },
    { "profile L2 x", 0x110, 'i', "terrain point 3 left" }, { "profile L2 h", 0x114, 'i', "" }, { "profile R2 x", 0x118, 'i', "terrain point 3 right" }, { "profile R2 h", 0x11c, 'i', "" },
    { "sprites", 0x3d, 'b', "roadside sprites on this piece (0..2)" },
    { "sprite 1 set code", 0x40, 'b', "sprite 1: set code (slot * 64 + entry)" }, { "sprite 1 flags", 0x41, 'b', "1 mirrored, 2 right of the centre" }, { "sprite 1 type", 0x42, 'b', "draw pass" },
    { "sprite 1 x", 0x48, 'i', "sprite 1 lateral position" }, { "sprite 1 ground", 0x4c, 'i', "sprite 1 ground height" },
    { "sprite 2 set code", 0x50, 'b', "sprite 2: set code" }, { "sprite 2 flags", 0x51, 'b', "" }, { "sprite 2 type", 0x52, 'b', "" },
    { "sprite 2 x", 0x58, 'i', "sprite 2 lateral position" }, { "sprite 2 ground", 0x5c, 'i', "" },
    { "object row count", 0x60, 'b', "roadside objects in the row (0..8: lamp posts, trees, ...)" }, { "object row scale", 0x62, 'b', "world units per texel x 4" },
    { "object row code", 0x63, 'b', "the objects' set code" }, { "object row flags", 0x64, 'b', "1 mirrored, 2 right side" },
    { "object 1 x", 0x6c, 'i', "lateral position (between the lane edges: an obstacle on the road)" }, { "object 2 x", 0x70, 'i', "" }, { "object 3 x", 0x74, 'i', "" }, { "object 4 x", 0x78, 'i', "" },
    { "object 5 x", 0x7c, 'i', "" }, { "object 6 x", 0x80, 'i', "" }, { "object 7 x", 0x84, 'i', "" }, { "object 8 x", 0x88, 'i', "" },
    { "object 1 ground", 0x8c, 'i', "ground height under it" }, { "object 2 ground", 0x90, 'i', "" }, { "object 3 ground", 0x94, 'i', "" }, { "object 4 ground", 0x98, 'i', "" },
    { "object 5 ground", 0x9c, 'i', "" }, { "object 6 ground", 0xa0, 'i', "" }, { "object 7 ground", 0xa4, 'i', "" }, { "object 8 ground", 0xa8, 'i', "" },
    { "depth term", 0xc0, 'i', "wall projection term" },
};
#define NFLD ((int)(sizeof g_fld / sizeof g_fld[0]))
static int FGet(const RoadSection *s, const Fld *f) { const unsigned char *b = (const unsigned char *)s + f->off; return f->type == 'b' ? *b : *(const int *)b; }
static void FSet(RoadSection *s, const Fld *f, int v) { unsigned char *b = (unsigned char *)s + f->off; if (f->type == 'b') *b = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); else *(int *)b = v; }
static const char *KindName(int k) { static const char *const n[6] = { "open", "walls", "walls 2", "tunnel", "terrain", "side" }; return k >= 0 && k < 6 ? n[k] : "?"; }

/* the values the generator works out from others (road\road_build.c rr_RoadSectionFill), after field off changed */
static int D256(int x) { return x / 256; }
static void Derive(RoadSection *s, int off)
{
    if (off == 0xb8) s->curveRaw = (int)((unsigned)R88(s->curve) << 14);
    if (off == 0xbc) s->hillRaw = (int)((unsigned)R88(s->hill) << 14);
    if (off == 0x2c || off == 0x30 || off == 0xcc) {
        s->lanesR = (unsigned char)((unsigned)(s->laneR + 0xff) >> 8); s->lanesL = (unsigned char)((unsigned)(s->laneL + 0xff) >> 8);
        s->extL = s->offset + D256(-0xff - s->laneL) * 0xfa; s->extR = s->offset + D256(s->laneR + 0xff) * 0xfa;
        s->edgeL = s->extL; s->edgeR = s->extR;
        s->laneEdgeL = s->offset + D256(s->laneL * -0xfa); s->laneEdgeR = s->offset + D256(s->laneR * 0xfa);
        s->width = s->laneEdgeR - s->laneEdgeL; off = 0x138; }
    if (off == 0x138 || off == 0x13c || off == 0xe0 || off == 0xe4) { s->outerL = s->laneEdgeL - s->shoulderW[0]; s->outerR = s->laneEdgeR + s->shoulderW[1]; s->width = s->laneEdgeR - s->laneEdgeL; }
}

/* ---------------------------------------------------------------- undo */
typedef struct Undo { int n; int *idx; RoadPiece *before, *after; RrcExtra *xb, *xa; int whole, wn0, wn1, *ws0, *ws1, pe0, pe1; RrcExtra *wx0, *wx1; } Undo;   /* whole: the course before /
                                                                     after (wn0 / wn1 pieces, ws0 / ws1 their originals, wx0 / wx1 their extras) - a step that put pieces in / took them out;
                                                                     xb / xa: the pieces' extras (g_ra.ext: painted terrain bands, the forest) before / after */
static Undo g_undo[100]; static int g_nundo, g_nredo;
static Undo *g_pkUndo;   /* a picker's slider being dragged: one undo step for the whole drag (ended by PickLiveEnd or any other change) */
static void UndoEnd(Undo *u);
static RrcExtra *ExtDup(int n) { RrcExtra *x = (RrcExtra *)malloc(sizeof(RrcExtra) * (n ? n : 1)); if (x && g_ra.ext) memcpy(x, g_ra.ext, sizeof(RrcExtra) * n); return x; }
static void PickLiveEnd0(void) { if (g_pkUndo) { Undo *u = g_pkUndo; g_pkUndo = NULL; UndoEnd(u); } }
static void UndoFree(Undo *u) { free(u->idx); free(u->before); free(u->after); free(u->xb); free(u->xa); free(u->ws0); free(u->ws1); free(u->wx0); free(u->wx1); memset(u, 0, sizeof *u); }
static Undo *UndoBegin(const int *idx, int n)
{   Undo *u; int i;
    PickLiveEnd0();
    for (i = g_nundo; i < g_nundo + g_nredo && i < 100; i++) UndoFree(&g_undo[i]); g_nredo = 0;
    if (g_nundo == 100) { UndoFree(&g_undo[0]); memmove(g_undo, g_undo + 1, sizeof(Undo) * 99); g_nundo--; }
    u = &g_undo[g_nundo++]; memset(u, 0, sizeof *u); u->n = n; u->idx = (int *)malloc(sizeof(int) * (n ? n : 1)); u->before = (RoadPiece *)malloc(sizeof(RoadPiece) * (n ? n : 1)); u->after = (RoadPiece *)malloc(sizeof(RoadPiece) * (n ? n : 1));
    u->xb = (RrcExtra *)calloc(n ? n : 1, sizeof(RrcExtra)); u->xa = (RrcExtra *)calloc(n ? n : 1, sizeof(RrcExtra));
    for (i = 0; i < n; i++) { u->idx[i] = idx[i]; u->before[i] = g_c.piece[idx[i]]; if (g_ra.ext && u->xb) u->xb[i] = g_ra.ext[idx[i]]; }
    return u; }
static Undo *UndoBeginWhole(void)   /* (the whole course: pieces will be put in / taken out) */
{   Undo *u = UndoBegin(NULL, 0);
    u->whole = 1; u->wn0 = g_c.n; u->pe0 = g_pEnd; u->before = (RoadPiece *)malloc(sizeof(RoadPiece) * g_c.n); u->ws0 = (int *)malloc(sizeof(int) * g_c.n); u->wx0 = ExtDup(g_c.n);
    if (u->before) memcpy(u->before, g_c.piece, sizeof(RoadPiece) * g_c.n); if (u->ws0) memcpy(u->ws0, g_src, sizeof(int) * g_c.n);
    return u; }
static void UndoEnd(Undo *u) { int i;
    if (u->whole) { free(u->after); free(u->ws1); free(u->wx1); u->wn1 = g_c.n; u->pe1 = g_pEnd; u->after = (RoadPiece *)malloc(sizeof(RoadPiece) * g_c.n); u->ws1 = (int *)malloc(sizeof(int) * g_c.n); u->wx1 = ExtDup(g_c.n);
        if (u->after) memcpy(u->after, g_c.piece, sizeof(RoadPiece) * g_c.n); if (u->ws1) memcpy(u->ws1, g_src, sizeof(int) * g_c.n); g_dirty = 1; return; }
    for (i = 0; i < u->n; i++) { u->after[i] = g_c.piece[u->idx[i]]; if (g_ra.ext && u->xa) u->xa[i] = g_ra.ext[u->idx[i]]; } g_dirty = 1; }
static void UndoStep(int redo)
{   Undo *u; int i;
    PickLiveEnd0();
    if (redo ? !g_nredo : !g_nundo) return;
    if (redo) { u = &g_undo[g_nundo]; g_nundo++; g_nredo--; } else { u = &g_undo[--g_nundo]; g_nredo++; }
    if (u->whole) { int n = redo ? u->wn1 : u->wn0; RoadPiece *pc = (RoadPiece *)malloc(sizeof(RoadPiece) * n); int *sr = (int *)malloc(sizeof(int) * n);
        const RoadPiece *fp = redo ? u->after : u->before; const int *fs = redo ? u->ws1 : u->ws0; const RrcExtra *fx = redo ? u->wx1 : u->wx0;
        if (pc && sr && fp && fs) { memcpy(pc, fp, sizeof(RoadPiece) * n); memcpy(sr, fs, sizeof(int) * n); CourseSet(n, pc, sr); if (fx && g_ra.ext && g_ra.next == n) memcpy(g_ra.ext, fx, sizeof(RrcExtra) * n); g_pEnd = redo ? u->pe1 : u->pe0; }
        else { free(pc); free(sr); }
        g_dirty = 1; return; }
    for (i = 0; i < u->n; i++) { g_c.piece[u->idx[i]] = redo ? u->after[i] : u->before[i]; if (g_ra.ext && u->xb && u->xa) g_ra.ext[u->idx[i]] = redo ? u->xa[i] : u->xb[i]; }
    g_dirty = 1; }

/* ---------------------------------------------------------------- files */
static void Status(const char *fmt, ...);
static HANDLE g_runKeep;   /* RunAndWait with wait 2: the started process (not waited for, kept) */
static HANDLE g_driveProc;   /* the Test drive's game (wait 3; its end: the editor to the front, in the main loop) */
static int RunAndWait(const char *exe, const char *envAdd, int wait)   /* the game with these RR_ settings ("A=1\0B=2\0"), working folder the data folder; wait 2 = keep it in g_runKeep */
{   char *src = GetEnvironmentStringsA(), *p, *env, *o; size_t n = 0; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD code = 1; const char *q;
    for (p = src; *p; p += strlen(p) + 1) n += strlen(p) + 1;
    env = (char *)malloc(n + 4096); o = env;
    for (p = src; *p; p += strlen(p) + 1) if (!((p[0] == 'R' || p[0] == 'r') && (p[1] == 'R' || p[1] == 'r') && p[2] == '_')) { strcpy(o, p); o += strlen(p) + 1; }
    FreeEnvironmentStringsA(src);
    for (q = envAdd; *q; q += strlen(q) + 1) { strcpy(o, q); o += strlen(q) + 1; }
    *o = 0;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(exe, NULL, NULL, NULL, FALSE, wait == 1 ? CREATE_NO_WINDOW : 0, env, g_dataDir, &si, &pi)) { free(env); return -1; }
    free(env);
    if (wait == 1) { WaitForSingleObject(pi.hProcess, 180000); GetExitCodeProcess(pi.hProcess, &code); }
    CloseHandle(pi.hThread); if (wait == 2) g_runKeep = pi.hProcess; else if (wait == 3) { if (g_driveProc) CloseHandle(g_driveProc); g_driveProc = pi.hProcess; } else CloseHandle(pi.hProcess);
    return wait == 1 ? (int)code : 0; }
static void RrcPath(char *out) { _snprintf(out, MAX_PATH - 1, "%s\\mods\\courses\\t%d.rrc", g_dataDir, g_track); out[MAX_PATH - 1] = 0; }   /* (one road per track, every level: as the original) */
static int g_optNoTrackForks;   /* (RrcHeader.spare[7] bit 0: the track's own forks taken out - single road A; road\course_edit.c CeUnsplitTrack - a course ported from another track) */
static int g_optSnow0, g_optSnow1, g_optTraffic, g_optHorizon, g_optCars;   /* (g_optCars: RrcHeader.spare[6] - the traffic variants left out, bit n = variant n: Map settings) */   /* (g_optHorizon: RrcHeader.spare[5] - the horizon of track 1..5, 0 the course's own: hdsky.inc HsCourse) */   /* the course's own settings (RrcHeader.spare[3], [4], [2]): snow starts / is full at piece + 1 (0 none) - the Road list's SNOW STARTS / FULL SNOW;
                                                        its traffic, percent (0 = as the game has it) - user, 2026-11-26 */
static int LoadRrc(void)   /* the saved edits over the original pieces: how many pieces */
{   char path[MAX_PATH]; FILE *f; RrcHeader h; RrcPiece *r; int i, n = 0;
    g_optSnow0 = g_optSnow1 = g_optTraffic = g_optHorizon = g_optCars = 0; g_optNoTrackForks = 0;
    RrcPath(path); if (!(f = fopen(path, "rb"))) return 0;
    if (fread(&h, sizeof h, 1, f) == 1 && h.magic == RRC_MAGIC && (h.version >= 1 && h.version <= RRC_VERSION) && h.secSize == RRC_SECSIZE && h.n > 0 && h.n < 65536 && (r = (RrcPiece *)malloc(sizeof(RrcPiece) * h.n)) != NULL) {
        int rd = fread(r, sizeof(RrcPiece), h.n, f) == (size_t)h.n; RrcExtra *x = NULL;
        if (rd && h.version >= 2 && (x = (RrcExtra *)calloc(h.n, sizeof(RrcExtra))) != NULL) { unsigned xs = RrcExtraSize(h.version);   /* (older files: RrcExtraWiden) */
            if (fread(x, xs, h.n, f) != (size_t)h.n) { free(x); x = NULL; } else RrcExtraWiden(x, h.n, xs); }
        if (rd && h.spare[0] == 1 && h.piece0 == g_piece0) {   /* pieces put in / taken out: the course made from its originals first */
            RoadPiece *pc = (RoadPiece *)malloc(sizeof(RoadPiece) * h.n); int *sr = (int *)malloc(sizeof(int) * h.n), ok = pc && sr;
            for (i = 0; i < h.n && ok; i++) { sr[i] = r[i].spare[0] - 1; ok = sr[i] >= 0 && sr[i] < g_n0 && (!i || sr[i] >= sr[i - 1]); if (ok) pc[i] = g_ext[sr[i]]; }
            if (ok) CourseSet(h.n, pc, sr); else { free(pc); free(sr); free(r); free(x); fclose(f); return 0; } }
        if (rd && (h.spare[0] != 1 || h.piece0 == g_piece0))
            for (i = 0; i < h.n; i++) { int k = (h.piece0 + i * 0x100 - g_piece0) >> 8; if (k < 0 || k >= g_c.n) continue;
                if (r[i].used & 1) memcpy((unsigned char *)&g_c.piece[k].halfA + RRC_FROM, r[i].a + RRC_FROM, RRC_SECSIZE - RRC_FROM);
                if (r[i].spare[1] & 1) g_c.piece[k].layout = 2;   /* (a fork made here: PlanForkAt) */
                if ((r[i].used & 2) || (r[i].spare[1] & 1)) memcpy((unsigned char *)&g_c.piece[k].halfB + RRC_FROM, r[i].b + RRC_FROM, RRC_SECSIZE - RRC_FROM);
                if (x && g_ra.ext && k < g_ra.next) g_ra.ext[k] = x[i];
                n++; }
        if (rd && h.spare[1] > 0 && h.spare[1] <= g_c.n + 1) { g_pEnd = h.spare[1] - 1; }   /* (a course being built: its end) */
        if (rd) { g_optTraffic = h.spare[2]; g_optSnow0 = h.spare[3]; g_optSnow1 = h.spare[4]; g_optHorizon = h.spare[5]; g_optCars = h.spare[6]; g_optNoTrackForks = h.spare[7] & 1; }   /* (its own settings) */
        if (rd && g_optNoTrackForks) { int k; for (k = 0; k < g_c.n; k++) if (g_c.piece[k].layout == 2 && !(k < h.n && (r[k].spare[1] & 1))) g_c.piece[k].layout = 0;   /* (the track's own forks: single road A) */
            C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame; }
        free(r); free(x); }
    fclose(f); return n; }
static int SaveRrcTo(const char *path)
{   FILE *f; RrcHeader h; RrcPiece *r; int i;
    if (!(r = (RrcPiece *)calloc(g_c.n, sizeof(RrcPiece)))) return 0;
    int mapped = g_c.n != g_n0;
    for (i = 0; i < g_c.n && !mapped; i++) mapped = g_src[i] != i;
    for (i = 0; i < g_c.n; i++) {   /* only the changed halves: the game adjusts some fields after the copy, so an unchanged piece is left to the game */
        r[i].spare[0] = mapped ? g_src[i] + 1 : 0;
        r[i].used = (mapped && ((i > 0 && g_src[i] == g_src[i - 1]) || g_c.piece[i].halfA.kindArg[0] == 7) ? 1 : 0) | (memcmp(   /* (pieces put in / taken out: the finish markers
                                                         given too - the course data's kind stream misses one in a block with a piece put in) */(unsigned char *)&g_c.piece[i].halfA + RRC_FROM, (unsigned char *)&g_orig[i].halfA + RRC_FROM, RRC_SECSIZE - RRC_FROM) ? 1 : 0)
                  | (g_c.piece[i].layout == 2 && memcmp((unsigned char *)&g_c.piece[i].halfB + RRC_FROM, (unsigned char *)&g_orig[i].halfB + RRC_FROM, RRC_SECSIZE - RRC_FROM) ? 2 : 0);
        if (g_optNoTrackForks && i > 0 && g_c.piece[i].layout != 2 && (g_c.piece[i - 1].halfA.half & 0x0f) != 7 && (g_c.piece[i].halfA.half & 0x0f) == 7) r[i].used |= 1;   /* (the first piece after one of the track's
                                                         splits, taken out: given to the game - left to its generator it came with a stop line across it, Napa 5118) */
        if (PlanNewFork(i) || (g_optNoTrackForks && g_c.piece[i].layout == 2)) { r[i].spare[1] = 1; r[i].used |= 2; }   /* (with the track's own forks out every split is the editor's - the City's, made again where the original had one: 2026-12-02) */   /* (a fork made here: the game makes its block a split road - road\course_edit.c CeForkEdited - B as painted
                                                                   here, the fields the game works out for a carriageway of its own kept: rr_CourseEditApply) */
        memcpy(r[i].a, &g_c.piece[i].halfA, RRC_SECSIZE); memcpy(r[i].b, &g_c.piece[i].halfB, RRC_SECSIZE); }
    memset(&h, 0, sizeof h); h.magic = RRC_MAGIC; h.version = RRC_VERSION; h.track = g_track; h.level = 0; h.n = g_c.n; h.piece0 = g_piece0; h.secSize = RRC_SECSIZE; h.spare[0] = mapped; h.spare[7] = g_optNoTrackForks; h.spare[1] = g_pEnd + 1;   /* (spare[1]: a course being built - its end + 1, the plan's points kept in spare[2..]) */
    h.spare[2] = g_optTraffic; h.spare[3] = g_optSnow0; h.spare[4] = g_optSnow1; h.spare[5] = g_optHorizon; h.spare[6] = g_optCars;   /* (the course's own settings: the game reads them - road\course_edit.c rr_CourseEditOpt) */
    {   RrcExtra *x = (RrcExtra *)calloc(g_c.n, sizeof(RrcExtra));   /* (version 2: the extras after the records - painted terrain bands, the forest) */
        if (!x) { free(r); return 0; } if (g_ra.ext && g_ra.next == g_c.n) memcpy(x, g_ra.ext, sizeof(RrcExtra) * g_c.n);
        h.checksum = RrcHashMore(RrcHash(r, (unsigned)(sizeof(RrcPiece) * g_c.n)), x, (unsigned)(sizeof(RrcExtra) * g_c.n));
        if (!(f = fopen(path, "wb"))) { free(r); free(x); return 0; }
        fwrite(&h, sizeof h, 1, f); fwrite(r, sizeof(RrcPiece), g_c.n, f); fwrite(x, sizeof(RrcExtra), g_c.n, f); fclose(f); free(x); }
    free(r);
    return 1; }
static int SaveRrc(void)
{   char path[MAX_PATH], dir[MAX_PATH];
    _snprintf(dir, sizeof dir - 1, "%s\\mods", g_dataDir); CreateDirectoryA(dir, NULL); strcat(dir, "\\courses"); CreateDirectoryA(dir, NULL);
    RrcPath(path); if (!SaveRrcTo(path)) return 0;
    g_dirty = 0; return 1; }

/* the game's extractor (the course as the game generates it) into rrx: edits = an edited course file for it (RR_COURSEEDITFILE), NULL = the original */
static void Extract(const char *rrx, const char *edits)
{   char env[2048], cfg[MAX_PATH], *o = env; int i;
    _snprintf(cfg, sizeof cfg - 1, "%s\\world3d\\extract.editor.cfg", g_dataDir);
    { char d[MAX_PATH]; _snprintf(d, sizeof d - 1, "%s\\world3d", g_dataDir); CreateDirectoryA(d, NULL); }
    DeleteFileA(rrx);
    o += sprintf(o, "RR_EXTRACT=%s", rrx) + 1; o += sprintf(o, "RR_AUTORACE=%d", g_track) + 1; o += sprintf(o, "RR_LEVEL=5") + 1;   /* (level 5: the whole road - the others finish on it earlier) */
    o += sprintf(o, "RR_CONFIG=%s", cfg) + 1;
    if (edits) o += sprintf(o, "RR_COURSEEDITFILE=%s", edits) + 1; else o += sprintf(o, "RR_COURSEEDIT=0") + 1;
    { static const char *const fixed[] = { "RR_HEADLESS=1", "RR_AUDIO=off", "RR_DETERMINISTIC=1", "RR_NOREGIMPORT=1", "RR_SEED=1" };   /* (the whole course, its forks) */
      for (i = 0; i < 5; i++) o += sprintf(o, "%s", fixed[i]) + 1; }
    *o = 0;
    RunAndWait(g_gameExe, env, 1); DeleteFileA(cfg);
    { char live[MAX_PATH + 8]; sprintf(live, "%s.live", rrx); DeleteFileA(live); } }
static int g_meshLo = -1, g_meshHi = -1, g_meshDirty = 1, g_texReady;
static void FreeGame(void)
{   free(g_gameDiff); g_gameDiff = NULL; free(g_gc.piece); free(g_gc.frame); free(g_gc.frameB); free(g_gc.v); free(g_gc.vpiece); free(g_gc.bdead); free(g_gc.bfit); free(g_gc.pairA); free(g_gc.pairB); free(g_gc.bldg); memset(&g_gc, 0, sizeof g_gc);
    free(g_gra.file); free(g_gra.bind); free(g_gra.ext); memset(&g_gra, 0, sizeof g_gra); g_haveGame = 0; }   /* (pcur points into file: rrx_assets.h RX_Load) */
static void FreeCourse(void)
{   FreeGame(); free(g_c.piece); free(g_c.frame); free(g_c.frameB); free(g_c.v); free(g_c.vpiece); free(g_c.bdead); free(g_c.bfit); free(g_c.pairA); free(g_c.pairB); free(g_c.bldg); memset(&g_c, 0, sizeof g_c);
    if (g_pcurOwn) free(g_ra.pcur); if (g_bind0 != g_ra.bind) free(g_bind0); g_pcurOwn = 0; g_pcur0 = NULL; g_bind0 = NULL;
    free(g_ra.file); free(g_ra.bind); free(g_ra.ext); memset(&g_ra, 0, sizeof g_ra);   /* (pcur points into file) */ free(g_orig); g_orig = NULL; free(g_ext); g_ext = NULL; free(g_src); g_src = NULL; g_n0 = 0; g_open = 0; g_pvSel = -1; g_nmv = 0; g_pEnd = -1; g_forkFrom = -1; g_lock[0] = g_lock[1] = -1; }
static void CourseSet(int n, RoadPiece *pc, int *src)   /* the course now: n pieces pc, piece i made from original piece src[i] (both taken over) */
{   int i;
    {   RrcExtra *nx = (RrcExtra *)calloc(n + 1, sizeof(RrcExtra)); int *at = (int *)malloc(sizeof(int) * (g_n0 + 1));   /* (the extras: each piece keeps its original's) */
        if (nx && at && g_ra.ext && g_src) { for (i = 0; i < g_n0; i++) at[i] = -1;
            for (i = g_c.n - 1; i >= 0; i--) if (i < g_ra.next && g_src[i] >= 0 && g_src[i] < g_n0) at[g_src[i]] = i;
            for (i = 0; i < n; i++) if (src[i] >= 0 && src[i] < g_n0 && at[src[i]] >= 0) nx[i] = g_ra.ext[at[src[i]]]; }
        free(at); free(g_ra.ext); g_ra.ext = nx; g_ra.next = nx ? n : 0; }
    free(g_c.piece); g_c.piece = pc; free(g_src); g_src = src; g_c.n = n;
    free(g_orig); g_orig = (RoadPiece *)malloc(sizeof(RoadPiece) * n); for (i = 0; i < n; i++) g_orig[i] = g_ext[src[i]];
    if (g_pcur0 && g_bind0) {   unsigned (*pq)[6] = (unsigned (*)[6])malloc(sizeof *pq * (n + 1)); unsigned short (*bq)[2][4] = (unsigned short (*)[2][4])malloc(sizeof *bq * (n + 1));   /* (the sprite sets: the original's) */
        for (i = 0; i < n; i++) { memcpy(pq[i], g_pcur0[src[i]], sizeof *pq); memcpy(bq[i], g_bind0[src[i]], sizeof *bq); }
        memcpy(bq[n], g_bind0[g_n0], sizeof *bq);
        if (g_pcurOwn) free(g_ra.pcur); if (g_ra.bind != g_bind0) free(g_ra.bind); g_ra.pcur = pq; g_ra.bind = bq; g_pcurOwn = 1; g_ra.npiece = n; }
    for (g_c.start = 0; g_c.start < n && src[g_c.start] < g_start0; g_c.start++) ;
    if (g_finish0 < 0) g_c.finish = -1; else for (g_c.finish = 0; g_c.finish < n && src[g_c.finish] < g_finish0; g_c.finish++) ;
    for (i = 0; i < 5; i++) { int k; if (g_lvFin0[i] < 0) { g_lvFin[i] = -1; continue; } for (k = 0; k < n && src[k] < g_lvFin0[i]; k++) ; g_lvFin[i] = k < n ? k : -1; }
    C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame;
    for (i = 0; i < g_nsel; i++) if (g_sel[i] >= n) g_sel[i] = n - 1; if (g_focus >= n) g_focus = n - 1;
    FreeGame(); g_meshDirty = 1; }
static void CityArt(RxAssets *ra);
static int OpenCourse(int track, int level)
{   char rrx[MAX_PATH], env[1024], cfg[MAX_PATH]; unsigned hdr[16]; FILE *f; int i, edits;
    FreeCourse(); g_track = track; g_level = level;   /* (level: only the one Test drive / the game renderer race - the course is the track's one road) */
    _snprintf(rrx, sizeof rrx - 1, "%s\\world3d\\t%d_l5.rrx", g_dataDir, track);
    (void)env; (void)cfg;
    {   WIN32_FILE_ATTRIBUTE_DATA fx, fg;   /* (an extract older than the game: made again - the game's generator may have changed since) */
        if (GetFileAttributesExA(rrx, GetFileExInfoStandard, &fx) && GetFileAttributesExA(g_gameExe, GetFileExInfoStandard, &fg) && CompareFileTime(&fx.ftLastWriteTime, &fg.ftLastWriteTime) < 0) DeleteFileA(rrx); }
    if (GetFileAttributesA(rrx) == INVALID_FILE_ATTRIBUTES) {   /* the original course: the game's extractor (as render\world3d_feed.c CourseFile, but never an edited one) */
        Status("Extracting track %d (its whole road) with the game (the first time with this game build) ...", track);
        Extract(rrx, NULL); }
    if (!(f = fopen(rrx, "rb"))) { Status("No course file %s (is -game the OpenRash.exe next to its DLLs?)", rrx); return 0; }
    if (fread(hdr, 4, 16, f) != 16) { fclose(f); return 0; } fclose(f);
    g_piece0 = (int)hdr[5];
    if (!C3_LoadRrx(&g_c, rrx) || !RX_Load(&g_ra, rrx)) { Status("Cannot read %s", rrx); FreeCourse(); return 0; }
    g_ra.rockTex = -1;
    {   char hd[MAX_PATH]; _snprintf(hd, sizeof hd - 1, "%s\\mod\\widescreen\\hd", g_dataDir); hd[sizeof hd - 1] = 0; g_c3GroundTrack = g_track; C3_GroundArt(&g_ra, hd); }   /* (REDWOOD ...: ground_art.h; the track's own pictures first) */
    CityArt(&g_ra);
    free(g_ra.ext); g_ra.ext = (RrcExtra *)calloc(g_c.n + 1, sizeof(RrcExtra)); g_ra.next = g_ra.ext ? g_c.n : 0;   /* (the extras: none painted yet - LoadRrc) */
    g_c.L = CE_L; C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame;
    g_orig = (RoadPiece *)malloc(sizeof(RoadPiece) * g_c.n); memcpy(g_orig, g_c.piece, sizeof(RoadPiece) * g_c.n);
    g_n0 = g_c.n; g_ext = (RoadPiece *)malloc(sizeof(RoadPiece) * g_c.n); memcpy(g_ext, g_c.piece, sizeof(RoadPiece) * g_c.n);
    g_src = (int *)malloc(sizeof(int) * g_c.n); for (i = 0; i < g_c.n; i++) g_src[i] = i;
    g_start0 = g_c.start; g_finish0 = g_c.finish; g_pcur0 = g_ra.pcur; g_bind0 = g_ra.bind; g_pcurOwn = 0;
    for (i = 0; i < 5; i++) g_lvFin0[i] = g_lvFin[i] = -1;
    for (i = 0; i < g_c.n; i++) { const RoadSection *s = &g_c.piece[i].halfA; int l = s->kindArg[1];   /* (the first marker of each level: the one the game finishes at) */
        if (s->kindArg[0] == 7 && l >= 1 && l <= 5 && g_lvFin0[l - 1] < 0) g_lvFin0[l - 1] = g_lvFin[l - 1] = i; }
    edits = LoadRrc();
    for (i = 0; i < 100; i++) UndoFree(&g_undo[i]); g_nundo = g_nredo = 0;
    g_open = 1; g_dirty = 0; g_meshDirty = 1; g_texReady = 0;
    free(g_sel); g_sel = (int *)malloc(sizeof(int)); g_sel[0] = g_c.start > 0 ? g_c.start : 0; g_nsel = 1; g_focus = g_sel[0];
    Status("Track %d (every level: one road): %d pieces, start %d, finishes L1 %d  L2 %d  L3 %d  L4 %d  L5 %d%s", track, g_c.n, g_c.start, g_lvFin[0], g_lvFin[1], g_lvFin[2], g_lvFin[3], g_lvFin[4],
        edits ? " - the saved edits loaded" : " - the original course");
    return 1; }

/* ---------------------------------------------------------------- windows */
enum { ID_TRACK = 100, ID_LEVEL, ID_OPEN, ID_SAVE, ID_UNDO, ID_REDO, ID_REVSEL, ID_REVALL, ID_COPY, ID_PASTE, ID_DRIVE, ID_HALF, ID_LIST, ID_PROPS, ID_EDIT, ID_STATUS, ID_REGEN, ID_TPL, ID_TSAVE, ID_TPASTE, ID_TDEL, ID_PART, ID_PAINT, ID_BRUSH, ID_BVAL, ID_BPICK, ID_MARKS, ID_BIGPLAN, ID_TPICS, ID_TERRAIN, ID_EDITPART, ID_BLOCKS, ID_GRID, ID_STOPPAINT, ID_BFILTER, ID_HRAISE, ID_HLOWER, ID_HLEVEL, ID_HNOTE, ID_HBAR, ID_HSTEP, ID_HFLAT, ID_CLEAR, ID_VTXCHK, ID_TEXTCHK, ID_FPRAISE, ID_WDRAG, ID_NEWTRACK, ID_AIDRIVE, ID_HITBOX, ID_PLANSTART, ID_MAPSET, ID_WSIDE, ID_WAPPLY, ID_WF0 };
static HWND g_partWin, g_blocks, g_blkHint, g_partBtn, g_gridChk, g_stopBtn; static int g_grid = 1, g_hx = -1, g_hy = -1;   /* g_grid: the blocks' grid shown (Show grid); g_hx, g_hy: the mouse over the 3D view (window points, -1 away) */   /* the Edit Part window (the fields list), the blocks (right panel) */
enum { ID_SEGGO = 4001 };
enum { ID_ERRORS = 4000 };   /* (the Errors box: CourseErrors) */
static HWND g_main, g_list, g_props, g_plan, g_prof, g_view, g_statusw, g_edit, g_cbTrack, g_cbLevel, g_half2, g_hitChk; static HFONT g_font; static int g_editRow = -1;
static SDL_Window *g_sw; static SDL_Renderer *g_ren; static R3 g_r; static int g_r3ok;
static int *g_gtexs[2]; static RoadPiece g_clip; static int g_haveClip;
static float g_yaw, g_pitch = 0.18f, g_dist = 2600; static int g_drag, g_dx, g_dy, g_rx, g_ry;
static double g_camS = -1, g_camU;   /* the point the 3D camera orbits: road position in pieces (fractions too), lateral offset from the road's middle - WASD
                                       moves it, choosing a piece puts it on that piece again */
static int g_camFor = -1;           /* (the focus g_camS was put on) */
static int g_noFocus;   /* CE_NOFOCUS=1 (tests): the windows shown without taking the focus */
static int g_testSave;   /* -testsave: the test's edit saved (tests) */
static int g_testBend[3] = { -1, 0, 0 };   /* -testbend <piece> <dx> <dz>: the plan's point there moved (tests) */
static int g_testTerr[2] = { -1, 0 };   /* -testterrain <piece> <n>: the Terrain toolbar on n pieces from there - a forest (the first tree, both sides, P0..P2), then band P1 the first picture (tests) */
static int g_testSel[2] = { -1, -1 };   /* -select <a> <b>: pieces a..b chosen at the start (tests) */
static int g_startPiece = -1, g_testPaint[4] = { -1, 0, 0, 0 };   /* -testpaint <piece> <side 1|2> <value> <brush 0: side texture>: the brush painted there once the game's renderer shows (tests) */   /* -piece <n>: start on that piece */
static const char *g_pickArg; static int g_startViewer = -1, g_testClick[2] = { -1, -1 };   /* -testclick x y: a click in the 3D panel once the game's renderer shows (tests) */   /* -gamerenderer 0: no game in the 3D panel (default on, off with CE_NOFOCUS) */   /* -pick "<field name>": open that field's picker at the start */
/* ---------------------------------------------------------------- parts of a piece
   What Paste and the templates carry: the whole piece (everything from the lanes on), or a roadside - the left side, the right side, both sides -
   without the road itself (lanes, curve, hill, kind).  A side: its verge (width, outer edge, kerb height, the banked-verge flag), its roadside textures
   (side texture / side arg), its wall or cliff, its terrain profile points, the roadside sprites on it and the object row if it is on that side.  In the
   3D view a click on the road chooses the whole piece, left or right of the road that side (the frame shows the part). */
static int g_part;   /* 0 the whole piece, 1 the left side, 2 the right side, 3 both sides */
static HWND g_cbPart;
static const char *const g_partName[4] = { "the whole piece", "the left side", "the right side", "both sides" };
static const short g_sideI[2][12] = { { 0x138, 0xe8, 0x140, 0x14c, 0x150, 0x154, 0xf0, 0xf4, 0x100, 0x104, 0x110, 0x114 },     /* (int fields: verge, kerb, wall, profile) */
                                      { 0x13c, 0xec, 0x144, 0x158, 0x15c, 0x160, 0xf8, 0xfc, 0x108, 0x10c, 0x118, 0x11c } };
static const short g_sideB[2][2] = { { 0x148, 0x14a }, { 0x149, 0x14b } };   /* (byte fields: side texture, side arg) */
static void SideCopy(unsigned char *d, const unsigned char *s, int side)   /* one roadside of section s onto section d (0 left, 1 right) */
{   int i, n = 0; unsigned char spr[2][16]; int bit = side ? 0x10 : 0x08;
    for (i = 0; i < 12; i++) memcpy(d + g_sideI[side][i], s + g_sideI[side][i], 4);
    for (i = 0; i < 2; i++) d[g_sideB[side][i]] = s[g_sideB[side][i]];
    d[0x37] = (unsigned char)((d[0x37] & ~bit) | (s[0x37] & bit));   /* (kind flags: the banked verge on that side) */
    for (i = 0; i < d[0x3d] && i < 2; i++) if (((d[0x40 + i * 16 + 1] & 2) != 0) != side) memcpy(spr[n++], d + 0x40 + i * 16, 16);   /* sprites: d's on the other side + s's on this one */
    for (i = 0; i < s[0x3d] && i < 2 && n < 2; i++) if (((s[0x40 + i * 16 + 1] & 2) != 0) == side) memcpy(spr[n++], s + 0x40 + i * 16, 16);
    for (i = 0; i < n; i++) memcpy(d + 0x40 + i * 16, spr[i], 16);
    d[0x3d] = (unsigned char)n;
    if (s[0x60] && ((s[0x64] & 2) != 0) == side) memcpy(d + 0x60, s + 0x60, 0xac - 0x60);   /* the object row: s's when it is on this side, */
    else if (d[0x60] && ((d[0x64] & 2) != 0) == side) d[0x60] = 0; }                          /* else d's on this side goes */
static void PartCopy(RoadPiece *dst, const RoadSection *srcA, const RoadSection *srcB, int srcLayout, int part)   /* part of a piece (its sections) onto piece dst (the half being edited) */
{   if (part == 0) {
        memcpy((unsigned char *)&dst->halfA + RRC_FROM, (const unsigned char *)srcA + RRC_FROM, RRC_SECSIZE - RRC_FROM);
        if (dst->layout == 2 && srcLayout == 2) memcpy((unsigned char *)&dst->halfB + RRC_FROM, (const unsigned char *)srcB + RRC_FROM, RRC_SECSIZE - RRC_FROM);
        else if (dst->layout != 2) dst->halfB = dst->halfA;
        return; }
    {   RoadSection *d = g_half && dst->layout == 2 ? &dst->halfB : &dst->halfA; const RoadSection *s = g_half && srcLayout == 2 ? srcB : srcA;
        if (part & 1) SideCopy((unsigned char *)d, (const unsigned char *)s, 0);
        if (part & 2) SideCopy((unsigned char *)d, (const unsigned char *)s, 1);
        if (dst->layout != 2) dst->halfB = dst->halfA; } }
static void PartSet(int part) { g_part = part & 3; if (g_cbPart) SendMessageA(g_cbPart, CB_SETCURSEL, g_part, 0); }
static int g_bulk; static int g_anchor = -1;   /* the piece a choice started at (a range runs from it; the focus) */ static int g_cx, g_cy;   /* (g_cx / g_cy: where a click in the 3D view started) */   /* 1 while SelectPiece sets many list items: their change notices are not each a new choice (SelFromList once at the end) */

static void Status(const char *fmt, ...)
{   va_list a; va_start(a, fmt); _vsnprintf(g_status, sizeof g_status - 1, fmt, a); va_end(a); g_status[sizeof g_status - 1] = 0;
    if (g_statusw) { SendMessageA(g_statusw, SB_SETTEXTA, 0, (LPARAM)g_status); UpdateWindow(g_statusw); } LOG("%s", g_status); }
static void Title(void) { char t[200]; sprintf(t, "Open Rash Course Editor - track %d (every level)%s", g_track, g_dirty ? " *" : ""); SetWindowTextA(g_main, t); }

static void PlanInv(void);   /* (the plan, small and big: drawn again) */
static int PlanNewFork(int k); static void PlanForkFields(void);   /* (the forks made in the editor: below) */
static void ForestFill(int k);   /* (the Terrain toolbar, below: a forest piece's object row from its terrain points) */
static int g_noRedraw;   /* (the sample course being built: one Redraw at the end) */
/* the Errors box (user, 2026-12-09: "scan the map for any zig zag offset problems where the offsets are beyond thresholds and this join offset problems in the editor please
   in future it should have a box at the top saying "Errors" and it should show them and where they are when you click on them") - redone on every Redraw:
   (1) zig-zag curves: a piece whose curve jumps one way and back the next, both by CE_ZZJUMP or more (on A; on a fork's B its turn off A, B - A) - the game's bend push
       takes each jump (physics.c rr_RiderSectionRatesBlend), a road that looks straight shoves the bike about (fork 1's B, 2026-12-09); neighbouring ones one entry;
   (2) a fork that does not close: B's place / turn off A at the join as the game adds them up (road\course_edit.c CeForkEdited) beyond CE_JOINX / CE_JOINT - the game's
       picture of the player jumps that far across at the join (gone for ~13 frames at fork 1, 2026-12-09).  CE_FORKSMOOTH mends both;
   (3) ground over the sky: a piece's skirt (the ground on out from its side: course3d.h C3_Skirt) in the sky of a stretch it can be seen from - its levelled-off part
       above the rider's eye and in the view ahead (a brown mass for a sky: Pacific Highway 3160, 2026-12-09), or any of it CE_ROOF or more above the eye right over the road;
   (4) a wall out to the horizon: a rock face C3_SKIRT long built where a side's outer ground meets open water on the next piece (course3d.h C3_FarFace) - a striped
       wall beyond the sea (Pacific Highway 3205, 2026-12-09) */
#define CE_ROOF 200
#define CE_SHEET 50
#define CE_EYE 150
#define CE_ZZJUMP 18
#define CE_BUMP 40
#define CE_JOINX 250
#define CE_JOINT 2
#define CE_MAXERR 200
typedef struct { int k, half; char t[140]; } CeErr;
static CeErr g_err[CE_MAXERR]; static int g_nErr; static HWND g_errBox, g_errLbl; static unsigned g_errSig = 1;
static int CeErrAdd(int k, int half, const char *fmt, ...)
{   va_list ap; CeErr *e; if (g_nErr >= CE_MAXERR) return 0; e = &g_err[g_nErr++]; e->k = k; e->half = half; va_start(ap, fmt); _vsnprintf(e->t, sizeof e->t, fmt, ap); va_end(ap); e->t[sizeof e->t - 1] = 0; return 1; }
static int CeCurveAt(int k, int road) { const RoadPiece *p = &g_c.piece[k]; return road ? p->halfB.curve - p->halfA.curve : p->halfA.curve; }   /* (road 1: B's turn off A) */
static void CeZigZags(int a, int b, int road)   /* pieces a..b - 1 of road A (0) or a fork's B (1) */
{   int k, run0 = -1, last = -1, n = 0, top = 0;
    for (k = a + 1; k < b - 1; k++) { int d0 = CeCurveAt(k, road) - CeCurveAt(k - 1, road), d1 = CeCurveAt(k + 1, road) - CeCurveAt(k, road), m;
        if (!((d0 >= CE_ZZJUMP && d1 <= -CE_ZZJUMP) || (d0 <= -CE_ZZJUMP && d1 >= CE_ZZJUMP))) continue;
        m = abs(d0) > abs(d1) ? abs(d0) : abs(d1);
        if (run0 >= 0 && k - last <= 6) { last = k; n++; if (m > top) top = m; continue; }
        if (run0 >= 0) CeErrAdd(run0, road, "%5d  zig-zag curve%s, %d..%d: %d jump%s up to %d", run0, road ? " on road B (its turn off A)" : "", run0, last, n, n > 1 ? "s" : "", top);
        run0 = last = k; n = 1; top = m; }
    if (run0 >= 0) CeErrAdd(run0, road, "%5d  zig-zag curve%s, %d..%d: %d jump%s up to %d", run0, road ? " on road B (its turn off A)" : "", run0, last, n, n > 1 ? "s" : "", top); }
/* (5b) road B pushing the bike sideways (user, 2026-12-20: "show errors please if the fork is not smoothed laterally. the lateral directions should follow the road and not
   zig zag or strafe left and right, these would be errors"): B's own curve (the game's bend push, physics.c, from the section's +0xb8) changing by more than CE_STRAFE in one
   piece - a rider going straight is shoved across the lane though True 3D draws B smooth (City 2984..2992 +15 +56 +60 +24 -27 -58 and 3255..3262 -25 -64 -65 -29 +24 +61:
   not zig-zags, each step one way for a few pieces).  Mend with CE_BSMOOTH="<a> <b> <path>" (a stretch from B's first piece or to its last smooths into the road outside) */
#define CE_STRAFE 20
static void CeStrafe(int a, int b)   /* fork pieces a..b - 1 */
{   int k, run0 = -1, last = -1, n = 0, top = 0;
    for (k = a + 1; k < b; k++) { int m = abs(g_c.piece[k].halfB.curve - g_c.piece[k - 1].halfB.curve);
        if (m <= CE_STRAFE) continue;
        if (run0 >= 0 && k - last <= 6) { last = k; n++; if (m > top) top = m; continue; }
        if (run0 >= 0) CeErrAdd(run0, 1, "%5d  road B pushes the bike sideways, %d..%d: its curve jumps %d time%s, up to %d a piece", run0, run0, last, n, n > 1 ? "s" : "", top);
        run0 = last = k; n = 1; top = m; }
    if (run0 >= 0) CeErrAdd(run0, 1, "%5d  road B pushes the bike sideways, %d..%d: its curve jumps %d time%s, up to %d a piece", run0, run0, last, n, n > 1 ? "s" : "", top); }
/* (5) bumpy heights: the slope (RoadSection.hill, the height change a piece) kicks one way and straight back, both by CE_BUMP or more - one step doubled or left
   out in an even climb (Pacific Highway 2600: -67 -67 -134 -67; the course's 95 % of pieces change slope by 13 at most).  A single change of slope (a hill's
   foot or top) is not listed; neighbouring kicks one entry (user, 2026-12-10) */
static void CeBumps(int a, int b, int road)   /* pieces a..b - 1 of road A (0) or a fork's B (1) */
{   int k, run0 = -1, last = -1, n = 0, top = 0;
#define CE_HILL(i) (road ? g_c.piece[i].halfB.hill : g_c.piece[i].halfA.hill)
    for (k = a + 1; k < b - 1; k++) { int d0 = CE_HILL(k) - CE_HILL(k - 1), d1 = CE_HILL(k + 1) - CE_HILL(k), m;
        if (!((d0 >= CE_BUMP && d1 <= -CE_BUMP) || (d0 <= -CE_BUMP && d1 >= CE_BUMP))) continue;
        m = abs(d0) > abs(d1) ? abs(d0) : abs(d1);
        if (run0 >= 0 && k - last <= 12) { last = k; n++; if (m > top) top = m; continue; }
        if (run0 >= 0) CeErrAdd(run0, road, "%5d  bumpy%s, %d..%d: %d kick%s in the slope up to %d", run0, road ? " on road B" : "", run0, last, n, n > 1 ? "s" : "", top);
        run0 = last = k; n = 1; top = m; }
    if (run0 >= 0) CeErrAdd(run0, road, "%5d  bumpy%s, %d..%d: %d kick%s in the slope up to %d", run0, road ? " on road B" : "", run0, last, n, n > 1 ? "s" : "", top);
#undef CE_HILL
}
/* (6) camera jolts (user, 2026-12-11, Pacific Highway's second fork: "can you detect other anomalies with the camera jolting as an error in the error list please"):
   the road as True 3D draws it (the camera follows it), its turn a piece in curve units: (a) it changes by CE_JOLT or more from one piece to the next - the view
   snaps round; (b) on a fork's B it differs from B's own curve, which pushes the bike, by CE_PUSHOFF or more - the view turns one way while the bike is pushed for
   another (B moved apart / smoothed by course3d.h C3_FramesB).  Neighbouring ones one entry */
#define CE_JOLT 30
#define CE_PUSHOFF 18
static double CeDrawnTurn(const C3Frame *f, int k) { double d = f[k + 1].heading - f[k].heading; d -= floor(d / (2 * C3_PI) + 0.5) * 2 * C3_PI; return d * g_c.L; }
static void CeJoltRun(int *run0, int *last, double *top, int road, int what)
{   if (*run0 >= 0) CeErrAdd(*run0, road, what ? "%5d  camera against the bike's push on road B, %d..%d: the drawn turn up to %.0f off B's curve" : road ? "%5d  camera jolt on road B, %d..%d: the turn changes by up to %.0f in a piece"
        : "%5d  camera jolt, %d..%d: the turn changes by up to %.0f in a piece", *run0, *run0, *last, *top);
    *run0 = -1; }
static void CeJolts(int a, int b, const C3Frame *f, int road)   /* pieces a..b - 1 of road A (0) or a fork's B (1) */
{   int k, j0 = -1, jl = 0, p0 = -1, pl = 0; double jt = 0, pt = 0, t, prev;
    if (!f || b - a < 3) return;
    prev = CeDrawnTurn(f, a);
    for (k = a + 1; k < b; k++, prev = t) { double d, off;
        t = CeDrawnTurn(f, k); d = fabs(t - prev);
        if (road && g_c.bdead && g_c.bdead[k]) continue;
        if (d >= CE_JOLT) { if (j0 >= 0 && k - jl > 12) CeJoltRun(&j0, &jl, &jt, road, 0); if (j0 < 0) { j0 = k; jt = 0; } jl = k; if (d > jt) jt = d; }
        off = road ? fabs(t - g_c.piece[k].halfB.curve) : 0;
        if (off >= CE_PUSHOFF) { if (p0 >= 0 && k - pl > 12) CeJoltRun(&p0, &pl, &pt, road, 1); if (p0 < 0) { p0 = k; pt = 0; } pl = k; if (off > pt) pt = off; } }
    CeJoltRun(&j0, &jl, &jt, road, 0); CeJoltRun(&p0, &pl, &pt, road, 1); }
/* (7) panorama off the view (user, 2026-12-12 "can you add panorama errors to the error list please", after "the background picture while on the 2nd fork path B
   is moving too much"): the game turns the sky's panorama by the curves it drives (road_view.c HorizonPass: 0.5744 x its 720 columns a radian, the curve's
   units / L radians a piece), True 3D's view by the road as drawn.  On a fork's B the drawn road is moved apart / smoothed (course3d.h C3_FramesB), so the two
   headings part: from the fork on, the game's turn (B's own curves) against the drawn B's, in panorama columns, CE_PANO or more (Pacific Highway's second fork:
   up to ~95).  True 3D draws the HD / upscaled sky at the drawn heading (hdsky.inc HsSkyX), so there it shows only with the plain panorama; an entry says where
   B's path and its curves disagree.  Neighbouring pieces one entry */
#define CE_PANO 24
#define CE_PANOCOL 413.6
static void CePanorama(int a, int b)   /* a fork's pieces a..b - 1 */
{   int k, r0 = -1, rl = 0; double g = 0, v = 0, top = 0;
    /* (2026-12-13, user "can you correct the panorama view errors please": every race is True 3D and the game now draws its panorama at the drawn road's
       heading too - rider.c rr_FrameBorderDraw, hdsky.inc RR_SkyX - so this gap no longer shows anywhere; the check runs only with CE_PANOCHECK=1) */
    if (!getenv("CE_PANOCHECK") || atoi(getenv("CE_PANOCHECK")) != 1) return;
    if (!g_c.frameB || b - a < 3) return;
    for (k = a; k < b; k++) { double d = g_c.frameB[k + 1].heading - g_c.frameB[k].heading, off;
        if (g_c.bdead && g_c.bdead[k]) break;
        d -= floor(d / (2 * C3_PI) + 0.5) * 2 * C3_PI; v += d; g += g_c.piece[k].halfB.curve / g_c.L;
        if (k == a) { double d0 = g_c.frameB[a].heading - g_c.frame[a].heading; d0 -= floor(d0 / (2 * C3_PI) + 0.5) * 2 * C3_PI; v += d0; }   /* (B's first heading off A's) */
        off = (v - g) * CE_PANOCOL;
        if (fabs(off) < CE_PANO) continue;
        if (r0 >= 0 && k - rl > 12) { CeErrAdd(r0, 1, "%5d  panorama off the view on road B, %d..%d: the game's sky up to %.0f columns off the drawn road", r0, r0, rl, top); r0 = -1; }
        if (r0 < 0) { r0 = k; top = 0; } rl = k; if (fabs(off) > top) top = fabs(off); }
    if (r0 >= 0) CeErrAdd(r0, 1, "%5d  panorama off the view on road B, %d..%d: the game's sky up to %.0f columns off the drawn road", r0, r0, rl, top); }
static int CeInTri(double px, double pz, const float *a, const float *b, const float *c)
{   double d1 = (px - b[0]) * (a[2] - b[2]) - (a[0] - b[0]) * (pz - b[2]), d2 = (px - c[0]) * (b[2] - c[2]) - (b[0] - c[0]) * (pz - c[2]), d3 = (px - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (pz - a[2]);
    return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0)); }
static void CeSkyRoofs(void)
{   int j, k, side, *from; double *over; C3Row *row; unsigned char *rside;
    if (!g_c.frame || g_c.n < 2) return;
    row = (C3Row *)malloc(sizeof(C3Row) * g_c.n); from = (int *)malloc(sizeof(int) * g_c.n); over = (double *)calloc(g_c.n, sizeof(double)); rside = (unsigned char *)calloc(g_c.n, 1);
    if (!row || !from || !over || !rside) { free(row); free(from); free(over); free(rside); return; }
    g_c.fr = g_c.frame;
    for (j = 0; j < g_c.n; j++) C3_SectionAt(&g_ra, &g_c.piece[j].halfA, j, 0, 0, &row[j]);
    for (j = 0; j + 1 < g_c.n; j++) for (side = 0; side < 2; side++) {
        const RoadSection *s = &g_c.piece[j].halfA; int i = side ? C3_NP - 1 : 0, a = j - C3_SKIRTSEE, b = j + C3_SKIRTSEE; float e0[3], e1[3], f0[3], f1[3]; double u0 = row[j].u[i], sg = side ? 1 : -1, y0, x0, x1, z0, z1, lv, cs, sn;
        if (s->kind >= SEC_WALL1 && s->kind <= SEC_WALL_SPLIT && s->wall[side * 3 + 2] < 0) continue;   /* (a drop to the sea: no skirt) */
        if (g_c.piece[j].layout == 2 && C3_FitInner(&g_c, j, 0) == side) continue;   /* (a fork's inner side: none) */
        y0 = g_c.frame[j].y + row[j].h[i]; lv = C3_SkirtY(&g_c, j);
        C3_Point(&g_c, j, u0, row[j].h[i], e0); C3_Point(&g_c, j + 1, row[j + 1].u[i], row[j + 1].h[i], e1);
        C3_Point(&g_c, j, u0 + sg * C3_SKIRT, 0, f0); C3_Point(&g_c, j + 1, row[j + 1].u[i] + sg * C3_SKIRT, 0, f1);
        x0 = x1 = e0[0]; z0 = z1 = e0[2];
        { const float *q[3] = { e1, f0, f1 }; int m; for (m = 0; m < 3; m++) { if (q[m][0] < x0) x0 = q[m][0]; if (q[m][0] > x1) x1 = q[m][0]; if (q[m][2] < z0) z0 = q[m][2]; if (q[m][2] > z1) z1 = q[m][2]; } }
        cs = cos(g_c.frame[j].heading); sn = sin(g_c.frame[j].heading);
        if (a < 0) a = 0; if (b > g_c.n - 1) b = g_c.n - 1;
        {   float far_[12][3]; int m;   /* (points of its levelled-off part, from C3_SKIRTEASE out) */
            for (m = 0; m < 12; m++) C3_Point(&g_c, j, u0 + sg * (C3_SKIRTEASE + (C3_SKIRT - C3_SKIRTEASE) * m * m / 121.0), 0, far_[m]);
            for (k = a; k <= b; k++) { const C3Frame *F = &g_c.frame[k]; double y = lv - (F->y + CE_EYE), kc, ks;
                if (y < CE_SHEET || y <= over[k] || g_c.piece[k].halfA.kind == SEC_WALL_SPLIT) continue;
                kc = cos(F->heading); ks = sin(F->heading);
                for (m = 0; m < 12; m++) { double dx = far_[m][0] - F->x, dz = far_[m][2] - F->z, fw = dx * ks + dz * kc;
                    if (fw > 500 && fw < C3_SKIRT && fabs(dx * kc - dz * ks) < 0.8 * fw) { over[k] = y; from[k] = j; rside[k] = (unsigned char)side; break; } } } }
        for (k = a; k <= b; k++) { const C3Frame *F = &g_c.frame[k]; double d, y;
            if (abs(k - j) <= 2 || F->x < x0 || F->x > x1 || F->z < z0 || F->z > z1 || g_c.piece[k].halfA.kind == SEC_WALL_SPLIT) continue;   /* (its own ground; a tunnel has its roof) */
            if (!CeInTri(F->x, F->z, e0, e1, f1) && !CeInTri(F->x, F->z, e0, f1, f0)) continue;
            d = fabs((F->x - g_c.frame[j].x) * cs - (F->z - g_c.frame[j].z) * sn - u0); if (d > C3_SKIRTEASE) d = C3_SKIRTEASE;
            y = y0 + (lv - y0) * d / C3_SKIRTEASE - (F->y + CE_EYE);
            if (y >= CE_ROOF && y > over[k]) { over[k] = y; from[k] = j; rside[k] = (unsigned char)side; } } }
    for (k = 0; k < g_c.n; ) { int k1, worst;
        if (over[k] <= 0) { k++; continue; }
        for (worst = k1 = k, j = k + 1; j < g_c.n && j - k1 <= 6; j++) if (over[j] > 0) { k1 = j; if (over[j] > over[worst]) worst = j; }
        CeErrAdd(k, 0, "%5d  ground over the sky, %d..%d: %.0f above the eye, the skirt of piece %d's %s side", k, k, k1, over[worst], from[worst], rside[worst] ? "right" : "left");
        k = k1 + 1; }
    free(row); free(from); free(over); free(rside); }
static void CeSeaWalls(void)
{   int k, sd, first[2] = { -1, -1 }, last[2] = { -1, -1 }, n[2] = { 0, 0 }; double top[2] = { 0, 0 };
    if (!g_c.frame || g_ra.nground <= C3_GCLIFF) return;
    for (k = 0; k + 1 < g_c.n; k++) for (sd = 0; sd < 2; sd++) {
        const RoadPiece *p0 = &g_c.piece[k], *p1 = &g_c.piece[k + 1]; int t[C3_NP - 1], tn[C3_NP - 1], o = sd ? C3_NP - 2 : 0, j = sd ? C3_NP - 1 : 0; C3Row a, b; double hh;
        if (p0->layout == 2 && p1->layout != 2 && C3_FitInner(&g_c, k, 0) == sd) continue;
        if (!C3_SideBreak(&g_ra, &p0->halfA, k, 0, &p1->halfA, k + 1, 0, sd)) continue;
        C3_PieceTex(&g_ra, &p0->halfA, k, 0, t); C3_PieceTex(&g_ra, &p1->halfA, k + 1, 0, tn);
        if (!C3_FarFace(&g_ra, t[o], tn[o]) || !((t[o] >= 0 && C3_IsWaterTex(&g_ra, t[o])) || (tn[o] >= 0 && C3_IsWaterTex(&g_ra, tn[o])))) continue;
        C3_SectionAt(&g_ra, &p0->halfA, k, 0, 0, &a); C3_SectionAt(&g_ra, &p1->halfA, k + 1, 0, 0, &b);
        if ((hh = fabs(a.h[j] - b.h[j])) < 100) continue;   /* (a lip lower than that is not a wall) */
        if (first[sd] >= 0 && k - last[sd] > 6) { CeErrAdd(first[sd], 0, "%5d  wall to the horizon, %s side, %d..%d: %d rock face%s over the water, up to %.0f high", first[sd], sd ? "right" : "left", first[sd], last[sd], n[sd], n[sd] > 1 ? "s" : "", top[sd]); first[sd] = -1; n[sd] = 0; top[sd] = 0; }
        if (first[sd] < 0) first[sd] = k; last[sd] = k; n[sd]++; if (hh > top[sd]) top[sd] = hh; }
    for (sd = 0; sd < 2; sd++) if (first[sd] >= 0) CeErrAdd(first[sd], 0, "%5d  wall to the horizon, %s side, %d..%d: %d rock face%s over the water, up to %.0f high", first[sd], sd ? "right" : "left", first[sd], last[sd], n[sd], n[sd] > 1 ? "s" : "", top[sd]);
    }
/* trees standing in the road (user note 2026-12-19 City 4551 "can you check for all trees on the road and put them as errors"): each section sprite / object-row picture of a tree
   whose foot is in the lanes (course3d.h C3_TreeOnRoad - the game leaves them out) */
static void CeTreesOnRoad(void)
{   int k, h, i, ax, ay, t;
    for (k = 0; k < g_c.n; k++) for (h = 0; h < (g_c.piece[k].layout == 2 ? 2 : 1); h++) { const RoadSection *s = h ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
        for (i = 0; i < s->spriteN && i < 2; i++)
            if ((t = RX_NarrTex(&g_ra, k, h, s->sprite[i].code, 4, 1, &ax, &ay)) >= 0 && C3_TreeInLanes(s, &g_ra, t, C3_SpriteX(s, s->sprite[i].x)))
                CeErrAdd(k, h, "%5d  tree on the road%s: %s at %d (lanes %d..%d)", k, h ? " B" : "", g_ra.tex[t].name, (int)C3_SpriteX(s, s->sprite[i].x), s->laneEdgeL, s->laneEdgeR);
        if (s->rowN && (s->rowCode & 0x3f) != 0x3f && (t = RX_NarrTex(&g_ra, k, h, s->rowCode, 0, 0, &ax, &ay)) >= 0)
            for (i = 0; i < s->rowN && i < 8; i++) if (C3_TreeInLanes(s, &g_ra, t, C3_SpriteX(s, s->rowX[i]))) {
                CeErrAdd(k, h, "%5d  tree on the road%s: %s (row) at %d (lanes %d..%d)", k, h ? " B" : "", g_ra.tex[t].name, (int)C3_SpriteX(s, s->rowX[i]), s->laneEdgeL, s->laneEdgeR); break; } } }
static void CourseErrors(void)
{   int ks, ke, f = 0, i; unsigned sig = 2166136261u; char t[64];
    g_nErr = 0;
    if (g_open) {
        for (ks = 0; ks < g_c.n; ks = ke) {   /* road A outside / inside the forks alike; each fork's B, then its join */
            if (g_c.piece[ks].layout != 2) { ke = ks + 1; continue; }
            for (ke = ks; ke < g_c.n && g_c.piece[ke].layout == 2; ke++) ;
            f++; CeZigZags(ks, ke, 1); CeStrafe(ks, ke); CeBumps(ks, ke, 1); CeJolts(ks, ke, g_c.frameB, 1); CePanorama(ks, ke);
            {   int j, T = 0; long X = 0, s = 0;
                for (j = ks; j < ke; j++) { s += CeCurveAt(j, 1); X += s; } T = (int)s;
                if (labs(X) > CE_JOINX || abs(T) > CE_JOINT) CeErrAdd(ke < g_c.n ? ke : ke - 1, 1, "%5d  fork %d (%d..%d) does not close: road B ends %ld beside road A at the join, turned %d off it", ke, f, ks, ke - 1, X, T); } }
        CeZigZags(0, g_c.n, 0); CeBumps(0, g_c.n, 0); CeJolts(0, g_c.n, g_c.frame, 0); CeTreesOnRoad();
        {   DWORD t0 = GetTickCount(); static int once; CeSkyRoofs(); CeSeaWalls(); if (!once++) LOG("errors: the sky check took %lu ms", GetTickCount() - t0); } }
    for (i = 0; i < g_nErr; i++) { const char *p; for (p = g_err[i].t; *p; p++) sig = (sig ^ (unsigned char)*p) * 16777619u; }
    if (!g_errBox || sig == g_errSig) return;
    g_errSig = sig;
    SendMessageA(g_errBox, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < g_nErr; i++) SendMessageA(g_errBox, CB_ADDSTRING, 0, (LPARAM)g_err[i].t);
    if (!g_nErr) SendMessageA(g_errBox, CB_ADDSTRING, 0, (LPARAM)"none found");
    SendMessageA(g_errBox, CB_SETCURSEL, g_nErr ? (WPARAM)-1 : 0, 0);   /* (clean: "none found" shown) */
    sprintf(t, g_nErr ? "Errors (%d%s)" : "Errors", g_nErr, g_nErr >= CE_MAXERR ? "+" : ""); SetWindowTextA(g_errLbl, t);
    LOG("errors: %d", g_nErr); for (i = 0; i < g_nErr; i++) LOG("error: %s", g_err[i].t); }
static void Redraw(void)   /* everything that shows the course */
{   if (g_noRedraw) return;
    if (g_list) { ListView_SetItemCountEx(g_list, g_open ? g_c.n : 0, LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL); InvalidateRect(g_list, NULL, FALSE); }
    if (g_open) { int k; for (k = 0; g_ra.ext && k < g_c.n && k < g_ra.next; k++) if (g_ra.ext[k].forest[0] | g_ra.ext[k].forest[1]) ForestFill(k);   /* (the trees follow the terrain points) */
        PlanForkFields(); C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame; }
    CourseErrors();
    PlanInv(); InvalidateRect(g_prof, NULL, FALSE); g_meshDirty = 1; Title(); }

static void PickFill(void);   /* (below: the open picker follows the choice) */
static void PaintBarFill(void); static void PaintBarToggle(void); static void TerrBarFill(void);
static void PlanBigToggle(void); static int IsSelK(int k); static void BlocksFill(void); static void HBarToggle(void);
static void WidthsFill(void);   /* (below: the Widths toolbar's numbers) */
static void PropsFill(void)
{   int i, j; char t[64]; LVITEMA it;
    WidthsFill();
    ListView_DeleteAllItems(g_props);
    if (!g_open || !g_nsel) return;
    for (i = 0; i < NFLD; i++) {
        const Fld *f = &g_fld[i]; int v = FGet(Sec(g_sel[0], g_half), f), mixed = 0, o = FGet(OSec(g_sel[0], g_half), f);
        for (j = 1; j < g_nsel && !mixed; j++) if (FGet(Sec(g_sel[j], g_half), f) != v) mixed = 1;
        memset(&it, 0, sizeof it); it.mask = LVIF_TEXT; it.iItem = i; it.pszText = (char *)f->name; ListView_InsertItem(g_props, &it);
        if (mixed) strcpy(t, "(several)"); else sprintf(t, f->off == 0x3c ? "%d  %s" : "%d", v, KindName(v));
        ListView_SetItemText(g_props, i, 1, t);
        sprintf(t, "%d", o); ListView_SetItemText(g_props, i, 2, v != o || mixed ? t : "");
        t[0] = 0;
        {   RoadSection *s = Sec(g_sel[0], g_half); int ax, ay, tx = -1, h = g_half && g_c.piece[g_sel[0]].layout == 2;
            if (f->off == 0x40 || f->off == 0x50) tx = RX_NarrTex(&g_ra, g_sel[0], h, s->sprite[f->off == 0x50].code, 4, 1, &ax, &ay);
            if (f->off == 0x63) tx = RX_NarrTex(&g_ra, g_sel[0], h, s->rowCode, 0, 0, &ax, &ay);
            if (tx >= 0) sprintf(t, "%.8s", g_ra.tex[tx].name); else if (f->help) _snprintf(t, sizeof t - 1, "%s", f->help); t[sizeof t - 1] = 0; }
        ListView_SetItemText(g_props, i, 3, t); }
    PickFill(); PaintBarFill(); TerrBarFill(); }

static int g_keepCam;   /* (a choice made in the 3D view: SelFromList leaves the camera where it is) */
static void SelFromList(void)
{   int i, n = ListView_GetSelectedCount(g_list), k = -1, m = 0;
    if (!g_open) return;
    free(g_sel); g_sel = (int *)malloc(sizeof(int) * (n > 0 ? n : 1)); g_nsel = 0;
    while ((k = ListView_GetNextItem(g_list, k, LVNI_SELECTED)) >= 0 && m < n) g_sel[m++] = k;
    g_nsel = m; if (!m) { g_sel[0] = g_focus; g_nsel = 1; }
    for (i = 0; i < m && g_sel[i] != g_anchor; i++) ;
    if (i == m) g_anchor = g_sel[0];   /* (a choice made in the list: its first piece) */
    g_focus = g_anchor;   /* (the focus: where the choice started - the camera stays there while a range is dragged out) */
    if (g_focus != g_camFor) { g_camFor = g_focus; if (!g_keepCam) { g_camS = g_focus + 0.5; g_camU = 0; } }   /* (a piece chosen in the plan / profile / list: the camera on it - in the
                                                                                                    3D view the camera stays: user, 2026-11-19 "selecting a piece shouldnt change the camera") */
    PropsFill(); PlanInv(); InvalidateRect(g_prof, NULL, FALSE); BlocksFill(); }
static HWND g_segEdit;   /* ("Start race from this segment": its number box) */
/* the race options (user, 2026-12-20 "in the editor allow me to toggle on certain options for the race eg. player weapons, assassins, cop levels"): the second row's Weapon /
   Assassins / Police, passed to every drive (TestDriveFrom) - the game's RR_WEAPON (the player's weapon picture, the club's class), RR_TD_ASSASSINS (race\rules.c: a pair from
   10 s in, lethal), RR_POLICE (the police as at level 1..5) / RR_NOCOPS (none) */
enum { ID_RWEAPON = 4010, ID_RASS, ID_RPOLICE };
static HWND g_rWeapon, g_rAss, g_rPolice;   /* (the Race options window's, while it is open) */
static int g_roWeapon, g_roAss, g_roPolice, g_roDone;   /* the choices - kept from one drive to the next */
static const char *const g_rWeaponNames[] = { "Game setting", "Fists", "Claw hammer", "Tire iron", "Pool cue", "Baseball bat", "Mace", "Stop sign", "Sledgehammer", "Wrench", "Katana" };   /* (item k >= 1:
                                                                     RR_WEAPON k - 1 - the shim's weapons.inc WpList numbers) */
static const char *const g_rPoliceNames[] = { "As the race level (Drive L)", "None", "Level 1", "Level 2", "Level 3", "Level 4", "Level 5" };
static void SelectPiece(int k, int extend)   /* extend: the range from the anchor (the piece a choice started at) to k */
{   if (!g_open) return; if (k < 0) k = 0; if (k >= g_c.n) k = g_c.n - 1;
    g_bulk = 1;
    if (!extend || g_anchor < 0) { ListView_SetItemState(g_list, -1, 0, LVIS_SELECTED); g_anchor = k; }
    else { int a = g_anchor < k ? g_anchor : k, b = g_anchor < k ? k : g_anchor, i; ListView_SetItemState(g_list, -1, 0, LVIS_SELECTED); for (i = a; i <= b; i++) ListView_SetItemState(g_list, i, LVIS_SELECTED, LVIS_SELECTED); }
    ListView_SetItemState(g_list, k, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); ListView_EnsureVisible(g_list, k, FALSE);
    g_bulk = 0; SelFromList();
    if (g_segEdit) { char t[16]; sprintf(t, "%d", k); SetWindowTextA(g_segEdit, t); } }

/* a field of the chosen pieces: "v", "+=d", "a..b" (ramp over the choice) */
static void ApplyField(int fi, const char *txt)
{   const Fld *f = &g_fld[fi]; int i, a, b, add = 0, ramp = 0; const char *dd; Undo *u;
    if (!g_open || !g_nsel || fi < 0 || fi >= NFLD) return;
    while (*txt == ' ') txt++;
    if (txt[0] == '+' && txt[1] == '=') { add = 1; a = atoi(txt + 2); b = a; }
    else if ((dd = strstr(txt, "..")) != NULL) { ramp = 1; a = atoi(txt); b = atoi(dd + 2); }
    else { if (!txt[0] || (txt[0] != '-' && (txt[0] < '0' || txt[0] > '9'))) return; a = b = (int)strtol(txt, NULL, 0); }
    u = UndoBegin(g_sel, g_nsel);
    for (i = 0; i < g_nsel; i++) { RoadSection *s = Sec(g_sel[i], g_half); int v = ramp ? (g_nsel > 1 ? a + (int)((long long)(b - a) * i / (g_nsel - 1)) : a) : add ? FGet(s, f) + a : a;
        FSet(s, f, v); Derive(s, f->off);
        if (g_c.piece[g_sel[i]].layout != 2 && g_half == 0) g_c.piece[g_sel[i]].halfB = g_c.piece[g_sel[i]].halfA; }
    UndoEnd(u); Status("%s set on %d piece%s", f->name, g_nsel, g_nsel == 1 ? "" : "s"); PropsFill(); Redraw(); }
static void RevertSel(void)
{   Undo *u; int i; if (!g_open || !g_nsel) return;
    u = UndoBegin(g_sel, g_nsel); for (i = 0; i < g_nsel; i++) g_c.piece[g_sel[i]] = g_orig[g_sel[i]]; UndoEnd(u);
    Status("%d piece%s back to the original", g_nsel, g_nsel == 1 ? "" : "s"); PropsFill(); Redraw(); }
static void Paste(void)
{   Undo *u; int i; if (!g_open || !g_nsel || !g_haveClip) return;
    u = UndoBegin(g_sel, g_nsel);
    for (i = 0; i < g_nsel; i++) PartCopy(&g_c.piece[g_sel[i]], &g_clip.halfA, &g_clip.halfB, g_clip.layout, g_part);
    UndoEnd(u); Status("%s of the copied piece pasted onto %d piece%s", g_partName[g_part], g_nsel, g_nsel == 1 ? "" : "s"); PropsFill(); Redraw(); }

/* the City set on the urban tracks (t1, t3) as the game has it (world3d.inc W3GenFacades): its facades in place of the course's own buildings, in the 3D view
   and the Buildings list (user, 2026-11-20: "show the HD texture instead of the low res one ... i dont need both versions") */
static void CityArt(RxAssets *ra)
{   char d[MAX_PATH]; _snprintf(d, sizeof d - 1, "%s\\mod\\widescreen\\hd\\city", g_dataDir); d[sizeof d - 1] = 0;
    C3_CityArt(ra, g_track == 1 || g_track == 3 ? d : NULL); LOG("City set: %d facades, %d signs (track %d, %s)", ra->ngen, ra->nsign, g_track, d); }
static void GameCourseLoad(const char *rrx)   /* the course file the game built from the edits (the game's renderer shows it): where it differs from the editor's values -> G */
{   FreeGame();
    if (!C3_LoadRrx(&g_gc, rrx) || !RX_Load(&g_gra, rrx)) { FreeGame(); return; }
    g_gra.rockTex = -1; CityArt(&g_gra); g_gc.L = CE_L; C3_Frames(&g_gc); C3_FramesB(&g_gc); g_gc.fr = g_gc.frame;
    g_haveGame = 1;
    {   int k, i, npc = 0, first = -1; char fl[200] = ""; unsigned char fd[sizeof g_fld / sizeof g_fld[0]];   /* where the game's course differs from the editor's */
        memset(fd, 0, sizeof fd); free(g_gameDiff); g_gameDiff = (unsigned char *)calloc(g_c.n + 1, 1);
        for (k = 0; k < g_c.n && k < g_gc.n; k++) { int h, d = 0;
            for (h = 0; h < (g_c.piece[k].layout == 2 ? 2 : 1); h++) { RoadSection *a = h ? &g_c.piece[k].halfB : &g_c.piece[k].halfA, *b = h ? &g_gc.piece[k].halfB : &g_gc.piece[k].halfA;
                for (i = 0; i < NFLD; i++) if (FGet(a, &g_fld[i]) != FGet(b, &g_fld[i])) { fd[i] = 1; d = 1; } }
            if (d) { g_gameDiff[k] = 1; npc++; if (first < 0) first = k; } }
        for (i = 0; i < NFLD && strlen(fl) < 150; i++) if (fd[i]) { if (fl[0]) strcat(fl, ", "); strcat(fl, g_fld[i].name); }
        if (npc) Status("Game renderer: the game's own True 3D.  It worked out %d piece%s itself (first: %d: %s) - marked G.  F6 = again after more edits", npc, npc == 1 ? "" : "s", first, fl);
        else Status("Game renderer: the game's own True 3D (HD textures, sprites, facades, grass, lights).  Click: choose (hold: several), right-drag: look round, wheel: distance, WASD: move.  F6 = again after more edits"); }
    ListView_SetItemCountEx(g_list, g_c.n, LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL); InvalidateRect(g_list, NULL, FALSE); }
/* ---------------------------------------------------------------- painting
   Paint (the toolbar's second row): the brush - a field of the roadside and its value (Pick...: thumbnails / slider) - painted onto the sides of the
   pieces: in the 3D view a grid, a square per piece and side; click / drag over the squares (the road itself is left alone).  A stroke is one undo
   step.  With the game renderer the game takes each change at once. */
typedef struct Brush { const char *name; int off, size, step, derive; } Brush;   /* off: the left side's field, + step = the right side's */
static const Brush g_brush[] = { { "Side texture", 0x148, 1, 1, 0 } };   /* (only the side texture - no side arg, kerb height, verge width, wall height: user,
                                                                            2026-11-16; the props / picker still edit them) */
#define NBRUSH ((int)(sizeof g_brush / sizeof g_brush[0]))
static int g_bpaint, g_bdrag;   /* a block chosen (1 City side, 2 Terrain side, 3 Footpath, 4 a picture - g_bpVal; g_tpaint on with it): clicks / drags in the 3D view paint it
                                   (BlockPaintAt / PicPaintAt); g_bdrag: one dragged from the list */
static unsigned g_bpVal;   /* the block chosen (g_bpaint 4): a picture (RRC_BAND value | set id << 16, as GroundFill) or one of BLK_ */
#define BLK_FPUP 0x2000u    /* (on a picture's RRC_BAND value, Footpaths list only: painted with its footpath raised / flush - the editor's, never saved: PicPaintAt) */
#define BLK_FPFLAT 0x4000u
enum { BLK_ORIG = 1, BLK_BUILD, BLK_GUTON, BLK_GUTOFF, BLK_GUTORIG, BLK_ROADORIG, BLK_KERB0, BLK_GSTY0 = BLK_KERB0 + 5, BLK_JUNCTION = BLK_GSTY0 + 3, BLK_KRET, BLK_FEDGE, BLK_GEDGE, BLK_GRAIL, BLK_NORAIL, BLK_AEDGE, BLK_GRAILF, BLK_GRAILP, BLK_SNOW0, BLK_SNOW1, BLK_SNOWOFF, BLK_FAC0 = 0x1000 };   /* (BLK_FEDGE: FOREST EDGE - flush, no gutter, a white edge line: RrcExtra.gutter bit 7) */   /* (BLK_JUNCTION, BLK_KRET:
                                                                     the Junction collection's road and curb blocks - BlockColl) */   /* (BLK_KERB0 + n: curb style n, BLK_GSTY0 + n: gutter style n - course3d.h C3_EdgeStyle) */   /* (BLK_FAC0 + i: buildings with facade i of FacList) */
static int FacIsCabin(unsigned v); static unsigned g_facVal[512]; static unsigned short g_facSet[512]; static int g_facTex[512], g_nFac;   /* the course's facades (FacList: RrcExtra.fac / facSet values, textures) */
/* Raise / Lower / Level (user, 2026-11-18: "can you give me 3 buttons, raise, level and lower - when i use level the first part is the start of the leveller and i drag it to
   other parts to level them too"): g_bpaint 5 / 6 / 7 - a ground cell's height is its outer terrain point's (P0, P1, P2; beyond: P2's), on terrain sides */
static HWND g_hBtn[4], g_hBar, g_hStepCb; static double g_lvlH;   /* (g_hBtn: Raise / Lower / Level on the Heights toolbar g_hBar, Heights... on the panel; g_noteBtn: Note) */
static HWND g_noteBtn, g_hFlat, g_vtxChk, g_textChk; static int g_showVtx = 1, g_showText = 1;   /* (Show vertex points; Show labels - user, 2026-11-21 "allow the grid and overlay
                                                                                                  text to be turned off using a checkbox": the piece numbers, finishes and the line along the top) */
static HWND g_fpRaiseChk; static int g_fpFlat;   /* (the Footpaths list's "Raised" switch - user, 2026-11-19 "under footpaths can you put a switch at the top": its pictures listed once, raised or flush as it says) */
static int g_lvK0, g_lvK1, g_lvV0, g_lvV1, g_lvSide;   /* (Level: the vertex pressed, the one the drag is over - piece, vertex; their side) */
static int VtxOk(int k, int side, int v); static void ClearCourse(int fresh); static int EnsureTerrain(int k, int side); static void FlattenAt(int k, int side, int cell); static int g_lcMode, g_lcHas; static double g_lcH; static void LevelCell(int k, int side, int cell);   /* (Level a stroke: 0 not yet, 1 cell by cell, 2 a vertex join; the cells' height) */
static int g_lvlOn, *g_hVis, g_hVisN, g_hVisCap;   /* (Level: the stroke's height, once taken; the cells done this stroke) */   /* (blocks that are no picture: the original picture, buildings, the gutter's switches) */
static int g_bCat = 2; static HWND g_blkFilter, g_blk[6], g_blkLab[6];   /* (g_blk: the lists Ground, Road, Buildings, Footpaths, Curbs, Walls - g_blocks is g_blk[0]) */   /* the blocks' category (user, 2026-11-18: "road, curbs and <make up a name here>"): 0 Road (the lanes), 1 Curbs (the road
                                                    edge: kerb face, gutter), 2 Ground (verge, P0, P1, P2, beyond - any of its blocks onto any of its cells) */
static int g_tsOn; static void TerrBegin(void); static void TerrEnd(void);   /* (the Terrain toolbar's stroke, below) */
static int g_tpaint;   /* the Terrain toolbar is open: clicks / drags in the 3D view paint terrain bands / the forest (TerrPaintAt, below) */
static HWND g_terrBar;   /* (the Terrain toolbar) */
static void TerrPaintAt(int k, int part, int band); static void TerrBegin(void); static void TerrEnd(void);
static void NoteAt(int x, int y); static void NoteDraw(void); static void HBarToggle(void); static void BlockSet(int b); static LRESULT CALLBACK HBarProc(HWND w, UINT m, WPARAM wp, LPARAM lp); static void LevelApply(void); static void HeightV(int k, int side, int v); static int VtxPickAt(int x, int y, int *side, int *v); static void VtxDraw(const C3Frame *F); static int RailCode(int k)   /* the side structure code a new guard rail on piece k takes: the nearest kind-5 piece's (the track's own rail picture), else 0 (none in the sets: RRRAIL1) */
{   int d; for (d = 1; d < g_c.n; d++) { int j; for (j = k - d; j <= k + d; j += 2 * d) if (j >= 0 && j < g_c.n && g_c.piece[j].halfA.kindArg[0] == 5) return g_c.piece[j].halfA.kindArg[1]; } return 0; }
static int g_railRaised;   /* (the Footpaths list's GUARD RAIL painted with "Raised" on: its side on a kerb - user note 2026-11-27 "raised vs not raised as an indicator"; 0 = flush) */
static void RailSide(int k, int hh, int side, int on, int where)   /* piece k's guard rail on that side on / off (kindArg: the game's own); on: a RAIL FENCE on its verge / P0 goes - one or the other
                                                         (user, 2026-11-26: "dont put both fence and safety guards next to eachother ... the brush should only allow one or the other") */
{   RoadSection *rs = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
    if (rs->kindArg[0] != 0 && rs->kindArg[0] != 5) return;
    if (on) { RrcExtra *x = g_ra.ext && k < g_ra.next ? &g_ra.ext[k] : NULL; unsigned short f = (unsigned short)(RRC_BAND | RRC_GEN | C3_GFENCE), d = (unsigned short)(RRC_BAND | RRC_GEN | C3_GDUFF);
        if (rs->kindArg[0] != 5) { rs->kindArg[0] = 5; rs->kindArg[1] = (unsigned char)RailCode(k); rs->kindArg[3] &= ~3; }
        {   int vw = side ? rs->outerR - rs->edgeR : rs->edgeL - rs->outerL, off;   /* where it stands (kindArg[2]: from the verge's outer edge, + outwards, -127 .. 127 - the game's physics
                                                                                       push the riders back there: physics.c rr_RiderOffRoad): 0 the curb - as far in as it goes, 1 the
                                                                                       footpath - the verge's middle, 2 P0 (user, 2026-11-27 "the safety rail with the p0, footpath OR the curb") */
            off = where == 0 ? -(vw - 45) : where == 1 ? -vw / 2 : 100; if (off < -127) off = -127; if (off > 127) off = 127; rs->kindArg[2] = (unsigned char)(signed char)off; }
        rs->kindArg[3] |= (unsigned char)(1 << side);
        if (x) { unsigned char *g = &x->gutter[hh][side]; int ks = (*g >> 2) & 7;   /* (the side flush - no kerb, no gutter: user note 2026-11-27 "not raised") */
            if (g_railRaised) *g = (unsigned char)(*g & ~(7 << 2)); else if (ks != 4 && ks != 5) *g = (unsigned char)((*g & ~(7 << 2) & ~3) | 4 << 2 | 2); x->lift[hh][side][0] = 0; }
        if (x) { if (x->cell[hh][side][0] == f) x->cell[hh][side][0] = d; if (x->band[hh][side][0] == f) x->band[hh][side][0] = d; } }   /* (the fence's duff stays) */
    else if (rs->kindArg[0] == 5) { rs->kindArg[3] &= (unsigned char)~(1 << side); if (!(rs->kindArg[3] & 3)) rs->kindArg[0] = 0; } }
static void PicPaintAt(int k, int part, int cell); static unsigned short *CellVal(RrcExtra *x, int hh, int side, int c, unsigned short **set); static void HeightAt(int k, int part, int cell);
static const char *const g_cellName[7];
static int g_paint, g_brushI, g_showMarks = 1; static HWND g_paintBar, g_brushBtn[NBRUSH], g_brushVal, g_brushPick, g_palList, g_palHint, g_marksChk; static HIMAGELIST g_palImg;
static int g_palFor[3] = { -1, -1, -1 };   /* the palette's brush / piece / half */
static int *g_stIdx; static RoadPiece *g_stBefore; static int g_stN, g_stCap, g_stroke;   /* the stroke being painted: its pieces as they were */
static int BrushValue(int *v) { char t[32]; GetWindowTextA(g_brushVal, t, sizeof t); if (!t[0]) return 0; *v = (int)strtol(t, NULL, 0); return 1; }
static int g_palSync;   /* (the palette being set: its change notices are not a choice) */
static void PaintBegin(void) { g_stN = 0; g_stroke = 1; }
static void PaintAt(int k, int part)   /* the brush onto piece k's side (part 1 left, 2 right) */
{   const Brush *b = &g_brush[g_brushI]; int v, i, side = part - 1; RoadPiece *pc; RoadSection *s; unsigned char *q;
    if (!g_open || !g_stroke || part < 1 || part > 2 || k < 0 || k >= g_c.n) return;
    if (!BrushValue(&v)) { Status("Paint: give the brush a value first (type it, or Pick...)"); return; }
    for (i = 0; i < g_stN && g_stIdx[i] != k; i++) ;
    if (i == g_stN) { if (g_stN == g_stCap) { int nc = g_stCap ? g_stCap * 2 : 64; int *ni = (int *)realloc(g_stIdx, sizeof(int) * nc); RoadPiece *nb = (RoadPiece *)realloc(g_stBefore, sizeof(RoadPiece) * nc);
            if (ni) g_stIdx = ni; if (nb) g_stBefore = nb; if (!ni || !nb) return; g_stCap = nc; }
        g_stIdx[g_stN] = k; g_stBefore[g_stN] = g_c.piece[k]; g_stN++; }
    pc = &g_c.piece[k]; s = g_half && pc->layout == 2 ? &pc->halfB : &pc->halfA; q = (unsigned char *)s + b->off + side * b->step;
    if (b->size == 1) *q = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); else *(int *)q = v;
    if (b->derive) Derive(s, 0x138);
    if (pc->layout != 2) pc->halfB = pc->halfA;
    g_dirty = 1; Redraw(); }
static void PaintEnd(void)   /* the stroke: one undo step */
{   Undo *u; int i;
    if (!g_stroke) return; g_stroke = 0;
    if (!g_stN) return;
    u = UndoBegin(g_stIdx, g_stN);
    for (i = 0; i < g_stN; i++) u->before[i] = g_stBefore[i];
    UndoEnd(u); PropsFill(); Status("Painted %s on %d piece%s (Ctrl+Z: undo the stroke)", g_brush[g_brushI].name, g_stN, g_stN == 1 ? "" : "s"); g_stN = 0; }
/* ---------------------------------------------------------------- the game's renderer (src\platform\viewer_api.h; the game: the ddraw shim's viewer.inc)
   "Game renderer": the game itself draws the course in the 3D panel - the race started off-screen with the edits, held still, its window put in the
   panel.  This side writes the camera (the focus piece, the orbit) and the choice, and draws over the picture (the overlay memory: Render3D); it
   works out the same camera (ViewCamera), so a click is picked here - the piece, its cell, the vertex.  The only 3D view (the editor's own flat one is
   gone: user, 2026-12-17).  F6 starts it again with the edits as they are now. */
static RrViewer *g_vw; static HANDLE g_vwMap, g_vwOvMap, g_vwProc; static int g_vwShown; static DWORD g_vwT0; static RrvOverlay *g_ov;   /* (g_ov: the overlay memory) */
static void Pick3D(int x, int y, int extend);
static int g_lastW;   /* (the last 3D frame's width: below) */
static int busy3D;   /* Render3D drew something that moves (the game renderer's progress bar): the main loop draws again at once */
static void ViewPick(int x, int y, int extend)   /* a choice by the mouse in the 3D view (window points) */
{   int ww = 0, wh = 0; float sc; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f; Pick3D((int)(x * sc), (int)(y * sc), extend); }
static void ViewerStop(void)
{   if (g_vwProc) { if (g_vw) g_vw->quit = 1; if (WaitForSingleObject(g_vwProc, 1500) != WAIT_OBJECT_0) TerminateProcess(g_vwProc, 0); CloseHandle(g_vwProc); g_vwProc = NULL; }
    g_vwShown = 0; if (g_vw) { g_vw->state = 0; g_vw->quit = 0; } }
static void ViewerSync(void)   /* the camera and the choice for the game (every frame) */
{   int i, lo = -1, hi = -1;
    if (!g_vw) return;
    g_vw->focus = g_focus; g_vw->camS = (float)g_camS; g_vw->camU = (float)g_camU; g_vw->half = g_half; g_vw->yaw = g_yaw; g_vw->pitch = g_pitch; g_vw->dist = g_dist;
    for (i = 0; i < g_nsel; i++) { if (lo < 0 || g_sel[i] < lo) lo = g_sel[i]; if (g_sel[i] > hi) hi = g_sel[i]; }
    g_vw->selLo = lo; g_vw->selHi = hi; g_vw->part = g_part; g_vw->marks = g_showMarks;
    {   int v = 0, has = g_paint && BrushValue(&v); const Brush *b = &g_brush[g_brushI];
        g_vw->paint = g_paint; g_vw->paintOff = has ? b->off : 0; g_vw->paintSize = b->size; g_vw->paintStep = b->step; g_vw->paintValue = v; } }
static RrvPiece *g_vwPieces; static HANDLE g_vwPMap; static RoadPiece *g_vwSent; static unsigned char (*g_vwSentB)[RRV_EXT]; static int g_vwPN; static DWORD g_vwEditT;
typedef char RrvExtFits[sizeof(RrcExtra) <= RRV_EXT ? 1 : -1];
static const void *BandOf(int k) { static const RrcExtra none; return g_ra.ext && k >= 0 && k < g_ra.next ? (const void *)&g_ra.ext[k] : (const void *)&none; }   /* (all of piece k's editor settings: RrvPiece.ext) */
static void ViewerEditsSend(void)   /* the pieces changed since the game loaded / last heard: into the pieces memory, the game takes them (viewer.inc ViewerEdits) */
{   int k, any = 0;
    if (!g_vwPieces || !g_vwSent || !g_vwSentB || GetTickCount() - g_vwEditT < 80) return;
    g_vwEditT = GetTickCount();
    for (k = 0; k < g_vwPN && k < g_c.n; k++) { RoadPiece *p = &g_c.piece[k], *o = &g_vwSent[k];
        if (!memcmp((unsigned char *)&p->halfA + RRC_FROM, (unsigned char *)&o->halfA + RRC_FROM, RRC_SECSIZE - RRC_FROM) && !memcmp((unsigned char *)&p->halfB + RRC_FROM, (unsigned char *)&o->halfB + RRC_FROM, RRC_SECSIZE - RRC_FROM)
            && !memcmp(g_vwSentB[k], BandOf(k), sizeof(RrcExtra))) continue;
        *o = *p; memcpy(g_vwSentB[k], BandOf(k), sizeof(RrcExtra));
        g_vwPieces[k].layout = p->layout; memcpy(g_vwPieces[k].a, &p->halfA, RRV_SEC); memcpy(g_vwPieces[k].b, &p->halfB, RRV_SEC); memcpy(g_vwPieces[k].ext, BandOf(k), sizeof(RrcExtra)); g_vwPieces[k].ver++; any = 1; }
    if (any) g_vw->editSeq++; }
static void ViewerStart(void)
{   char name[64], rrc[MAX_PATH], cfg[MAX_PATH], env[2048], *o = env; RECT r; int i, edited = 0;
    if (!g_open) return;
    ViewerStop();
    if (!g_vwMap) { sprintf(name, "OpenRashViewer%lu", GetCurrentProcessId()); g_vwMap = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(RrViewer), name);
        if (g_vwMap) g_vw = (RrViewer *)MapViewOfFile(g_vwMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(RrViewer)); }
    if (!g_vw) { Status("Game renderer: no shared memory"); return; }
    memset(g_vw, 0, sizeof *g_vw); g_vw->magic = RRV_MAGIC; g_vw->parent = (unsigned)(UINT_PTR)g_view; ViewerSync();
    if (!g_vwOvMap) { sprintf(name, "OpenRashViewer%luO", GetCurrentProcessId()); g_vwOvMap = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(RrvOverlay), name);   /* (the overlay memory: */
        if (g_vwOvMap) g_ov = (RrvOverlay *)MapViewOfFile(g_vwOvMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(RrvOverlay)); }                                                                      /*  Render3D writes it) */
    if (g_ov) { g_ov->seq = 0; g_ov->cur = 0; g_ov->buf[0].n = g_ov->buf[1].n = 0; }
    for (i = 0; i < g_c.n && !edited; i++) { static const RrcExtra zx; edited = memcmp((unsigned char *)&g_c.piece[i].halfA + RRC_FROM, (unsigned char *)&g_orig[i].halfA + RRC_FROM, RRC_SECSIZE - RRC_FROM) || memcmp((unsigned char *)&g_c.piece[i].halfB + RRC_FROM, (unsigned char *)&g_orig[i].halfB + RRC_FROM, RRC_SECSIZE - RRC_FROM)
        || (g_ra.ext && i < g_ra.next && memcmp(&g_ra.ext[i], &zx, sizeof zx)); }   /* (painted bands only: an edit too) */
    _snprintf(rrc, sizeof rrc - 1, "%s\\world3d\\editor_preview.rrc", g_dataDir); rrc[sizeof rrc - 1] = 0;
    _snprintf(cfg, sizeof cfg - 1, "%s\\world3d\\viewer.editor.cfg", g_dataDir); cfg[sizeof cfg - 1] = 0;
    if (edited && !SaveRrcTo(rrc)) { Status("Could not write %s", rrc); return; }
    {   char pn[80]; sprintf(pn, "OpenRashViewer%luP", GetCurrentProcessId());   /* the pieces memory: the course as the game loads it now; later changes go there */
        if (g_vwPieces) { UnmapViewOfFile(g_vwPieces); g_vwPieces = NULL; } if (g_vwPMap) { CloseHandle(g_vwPMap); g_vwPMap = NULL; }
        g_vwPN = g_c.n; g_vwPMap = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, (DWORD)(sizeof(RrvPiece) * g_vwPN), pn);
        if (g_vwPMap) g_vwPieces = (RrvPiece *)MapViewOfFile(g_vwPMap, FILE_MAP_ALL_ACCESS, 0, 0, 0);
        free(g_vwSent); g_vwSent = (RoadPiece *)malloc(sizeof(RoadPiece) * g_vwPN); if (g_vwSent) memcpy(g_vwSent, g_c.piece, sizeof(RoadPiece) * g_vwPN);
        free(g_vwSentB); g_vwSentB = (unsigned char (*)[RRV_EXT])calloc(g_vwPN + 1, sizeof *g_vwSentB); if (g_vwSentB) for (i = 0; i < g_vwPN; i++) memcpy(g_vwSentB[i], BandOf(i), sizeof(RrcExtra));
        if (g_vwPieces) for (i = 0; i < g_vwPN; i++) { g_vwPieces[i].ver = 0; g_vwPieces[i].layout = g_c.piece[i].layout; memcpy(g_vwPieces[i].a, &g_c.piece[i].halfA, RRV_SEC); memcpy(g_vwPieces[i].b, &g_c.piece[i].halfB, RRV_SEC);
            memcpy(g_vwPieces[i].ext, BandOf(i), sizeof(RrcExtra)); } }   /* (every piece: the game's grid reads the editor's values) */
    GetClientRect(g_view, &r); if (r.right < 320) r.right = 320; if (r.bottom < 240) r.bottom = 240;
    sprintf(name, "OpenRashViewer%lu", GetCurrentProcessId());
    o += sprintf(o, "RR_VIEWER=%s", name) + 1; o += sprintf(o, "RR_AUTORACE=%d", g_track) + 1; o += sprintf(o, "RR_LEVEL=%d", g_level) + 1; o += sprintf(o, "RR_CONFIG=%s", cfg) + 1;
    if (edited) o += sprintf(o, "RR_COURSEEDITFILE=%s", rrc) + 1; else o += sprintf(o, "RR_COURSEEDIT=0") + 1;
    o += sprintf(o, "RR_QUIET_SIZE=%dx%d", (int)r.right, (int)r.bottom) + 1;
    o += sprintf(o, "RR_SPRITELIST=1") + 1;   /* (the game keeps the course's sprite list, mods\courses\t<n>.sprites: every texture its races draw, made at the race load on a Steam Deck - gpuscene.inc) */
    if (getenv("RR_LOG")) o += sprintf(o, "RR_LOG=%.400s", getenv("RR_LOG")) + 1;   /* (the editor started with RR_LOG: the game renderer logs there too - finding its problems) */
    if (getenv("CE_GAMEENV")) { const char *p = getenv("CE_GAMEENV");   /* (tests: "A=1;B=2" - more switches for the game renderer, e.g. debug colours: cam_shots -GameEnv) */
        while (*p) { const char *e = strchr(p, ';'); int n = e ? (int)(e - p) : (int)strlen(p); if (n > 0 && n < 400) o += sprintf(o, "%.*s", n, p) + 1; p += n; if (*p == ';') p++; } }
    { static const char *const fixed[] = { "RR_HEADLESS=2", "RR_AUDIO=off", "RR_NOREGIMPORT=1", "RR_SEED=1", "RR_NOCOPS=1", "RR_W3MESH=0",   /* (no compiled mesh: the live stretch takes the edits) */
                                           "RR_WEATHER=0", "RR_TOD=2", "RR_FOG=1" };   /* (always sunny - clear, midday, no fog - whatever the game's settings: user, 2026-11-19; weather.inc WxEnv) */
      for (i = 0; i < (int)(sizeof fixed / sizeof fixed[0]); i++) o += sprintf(o, "%s", fixed[i]) + 1; }
    *o = 0;
    g_runKeep = NULL;
    if (RunAndWait(g_gameExe, env, 2) < 0 || !g_runKeep) { Status("Game renderer: could not start %s", g_gameExe); return; }
    g_vwProc = g_runKeep; g_vwT0 = GetTickCount();
    Status("Game renderer: the game is loading track %d level %d%s ...", g_track, g_level, edited ? " with the edits (an edited course: the game makes its course file first)" : ""); }
static void ViewerPoll(void)   /* (the main loop) */
{   if (!g_vwProc || !g_vw) return;
    ViewerSync();
    if (WaitForSingleObject(g_vwProc, 0) == WAIT_OBJECT_0) { ViewerStop(); g_meshDirty = 1; Status("True 3D: the game stopped (see data\\rr_log if RR_LOG is set) - Reload game (F6) starts it again"); return; }
    if (g_vw->state == 2) { ViewerStop(); g_meshDirty = 1; Status("True 3D: the game drew no 3D world (Direct3D 11 needed)"); return; }
    if (g_vw->state == 1 && !g_vwShown) { char rrx[MAX_PATH]; g_vwShown = 1;
        _snprintf(rrx, sizeof rrx - 1, "%s\\%s", g_dataDir, g_vw->course); rrx[sizeof rrx - 1] = 0;
        LOG("game renderer up after %lu ms: %s", GetTickCount() - g_vwT0, rrx);
        GameCourseLoad(g_vw->course[0] && g_vw->course[1] == ':' ? g_vw->course : rrx); }
    if (g_vwShown && g_testClick[0] >= 0 && GetTickCount() - g_vwT0 > 9000) { ViewPick(g_testClick[0], g_testClick[1], 0); g_testClick[0] = -1;   /* (picked here, as a click) */
        LOG("test click: piece %d (%s)", g_focus, g_partName[g_part & 3]); }
    if (g_vwShown && g_testPaint[0] >= 0 && GetTickCount() - g_vwT0 > 9000) { char t[16]; int k;
        g_brushI = g_testPaint[3] & 7; if (g_brushI >= NBRUSH) g_brushI = 0;
        sprintf(t, "%d", g_testPaint[2]); SetWindowTextA(g_brushVal, t); PaintBegin(); for (k = g_testPaint[0]; k < g_testPaint[0] + 6; k++) PaintAt(k, g_testPaint[1]); PaintEnd();
        if (!IsWindowVisible(g_paintBar)) PaintBarToggle();   /* (paint mode on: the grid seen) */
        LOG("test paint: pieces %d..%d side %d = %d", g_testPaint[0], g_testPaint[0] + 5, g_testPaint[1], g_testPaint[2]); g_testPaint[0] = -1; }
    if (g_vwShown) ViewerEditsSend();
}
/* ---------------------------------------------------------------- templates
   A run of pieces kept under a name (<data>\mods\templates\<name>.rrt) and laid onto a course again: Save chosen as template (the chosen pieces in
   order, the name typed in the Templates box), Paste template (Ctrl+T) - from the first chosen piece on, for the template's length, or repeated over
   all the chosen pieces when more are chosen.  Everything from the lanes on (as Paste); the texture / sprite codes are the track's own (set slots), so
   on another track they name that track's pictures. */
#define RRT_MAGIC 0x31545252u   /* "RRT1" */
typedef struct RrtHeader { unsigned magic, version; int n, track, level, secSize, part, spare[5]; } RrtHeader;   /* part: as g_part (version 1 files: 0, the whole piece) */
typedef struct RrtPiece { int layout, spare[3]; unsigned char a[RRC_SECSIZE], b[RRC_SECSIZE]; } RrtPiece;
static HWND g_cbTpl;
static void TplPath(const char *name, char *out) { _snprintf(out, MAX_PATH - 1, "%s\\mods\\templates\\%s.rrt", g_dataDir, name); out[MAX_PATH - 1] = 0; }
static void TplList(const char *keep)   /* the Templates box: every file, the typed / given name kept */
{   char pat[MAX_PATH], t[128]; WIN32_FIND_DATAA fd; HANDLE h;
    if (keep) strncpy(t, keep, sizeof t - 1), t[sizeof t - 1] = 0; else GetWindowTextA(g_cbTpl, t, sizeof t);
    SendMessageA(g_cbTpl, CB_RESETCONTENT, 0, 0);
    _snprintf(pat, sizeof pat - 1, "%s\\mods\\templates\\*.rrt", g_dataDir); pat[sizeof pat - 1] = 0;
    if ((h = FindFirstFileA(pat, &fd)) != INVALID_HANDLE_VALUE) { do { char *dot = strrchr(fd.cFileName, '.'); if (dot) *dot = 0; SendMessageA(g_cbTpl, CB_ADDSTRING, 0, (LPARAM)fd.cFileName); } while (FindNextFileA(h, &fd)); FindClose(h); }
    SetWindowTextA(g_cbTpl, t); }
static int TplName(char *name)   /* the name in the Templates box, made a file name: 0 = none */
{   char t[128]; int i, n = 0; GetWindowTextA(g_cbTpl, t, sizeof t);
    for (i = 0; t[i] && n < 60; i++) { char c = t[i]; if (strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32) c = '_'; name[n++] = c; }
    while (n && name[n - 1] == ' ') n--; name[n] = 0; return n > 0; }
static void TplShot(const char *name); static void TplBarFill(void);   /* (below: the templates' pictures) */
static void TplSave(void)
{   char name[64], path[MAX_PATH], dir[MAX_PATH]; FILE *f; RrtHeader h; RrtPiece *r; int i;
    if (!g_open || !g_nsel) return;
    if (!TplName(name)) { Status("Templates: type a name in the Templates box first, then Save chosen as template"); SetFocus(g_cbTpl); return; }
    TplPath(name, path);
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) { char q[200]; sprintf(q, "A template \"%s\" is there already. Replace it with the %d chosen piece%s?", name, g_nsel, g_nsel == 1 ? "" : "s");
        if (MessageBoxA(g_main, q, "Course Editor", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return; }
    _snprintf(dir, sizeof dir - 1, "%s\\mods", g_dataDir); dir[sizeof dir - 1] = 0; CreateDirectoryA(dir, NULL); strcat(dir, "\\templates"); CreateDirectoryA(dir, NULL);
    if (!(r = (RrtPiece *)calloc(g_nsel, sizeof(RrtPiece)))) return;
    for (i = 0; i < g_nsel; i++) { RoadPiece *pc = &g_c.piece[g_sel[i]]; r[i].layout = pc->layout; memcpy(r[i].a, &pc->halfA, RRC_SECSIZE); memcpy(r[i].b, &pc->halfB, RRC_SECSIZE); }
    memset(&h, 0, sizeof h); h.magic = RRT_MAGIC; h.version = 1; h.n = g_nsel; h.track = g_track; h.level = g_level; h.secSize = RRC_SECSIZE; h.part = g_part;
    if (!(f = fopen(path, "wb"))) { free(r); Status("Could not write %s", path); return; }
    fwrite(&h, sizeof h, 1, f); fwrite(r, sizeof(RrtPiece), g_nsel, f); fclose(f); free(r);
    TplShot(name); TplList(name); TplBarFill(); Status("Template \"%s\" saved (with a picture of it, Templates...): %s of %d piece%s from track %d level %d (%s).  Paste it with Paste template / Ctrl+T", name, g_partName[g_part], g_nsel, g_nsel == 1 ? "" : "s", g_track, g_level, path); }
static void TplPaste(void)
{   char name[64], path[MAX_PATH]; FILE *f; RrtHeader h; RrtPiece *r; int i, n, k0, *idx; Undo *u;
    if (!g_open || !g_nsel) return;
    if (!TplName(name)) { Status("Templates: choose one in the Templates box first"); return; }
    TplPath(name, path);
    if (!(f = fopen(path, "rb"))) { Status("Templates: no template \"%s\"", name); return; }
    if (fread(&h, sizeof h, 1, f) != 1 || h.magic != RRT_MAGIC || h.secSize != RRC_SECSIZE || h.n <= 0 || h.n > 20000) { fclose(f); Status("Templates: %s is not a template", path); return; }
    r = (RrtPiece *)malloc(sizeof(RrtPiece) * h.n);
    if (!r || fread(r, sizeof(RrtPiece), h.n, f) != (size_t)h.n) { fclose(f); free(r); Status("Templates: %s is cut short", path); return; }
    fclose(f);
    k0 = g_sel[0]; n = g_nsel > 1 ? g_nsel : h.n;   /* (one piece chosen: the template's length from it; several: those, the template repeated) */
    if (g_nsel <= 1 && k0 + n > g_c.n) n = g_c.n - k0;
    idx = (int *)malloc(sizeof(int) * n);
    for (i = 0; i < n; i++) idx[i] = g_nsel > 1 ? g_sel[i] : k0 + i;
    u = UndoBegin(idx, n);
    if (h.part < 0 || h.part > 3) h.part = 0;
    for (i = 0; i < n; i++) { const RrtPiece *t = &r[i % h.n]; PartCopy(&g_c.piece[idx[i]], (const RoadSection *)t->a, (const RoadSection *)t->b, t->layout, h.part); }
    UndoEnd(u); free(idx); free(r);
    Status("Template \"%s\" (%s, %d piece%s, from track %d) pasted onto pieces %d..%d%s", name, g_partName[h.part], h.n, h.n == 1 ? "" : "s", h.track, k0, k0 + n - 1, h.track != g_track ? "  - another track: its texture / sprite codes name this track's pictures" : "");
    PropsFill(); Redraw(); }
/* the templates' pictures: Save chosen as template also draws the copied pieces alone as a strip - the road across the middle, the left side looked at
   from across the road above it, the right side below it (unfolded) - <name>.bmp beside <name>.rrt;
   the Templates window (Pictures...) shows them all - click one: it is the template chosen, double-click: pasted */
#define TPL_PW 320   /* (the Templates window: the strips at this size) */
#define TPL_PH 80
#define TPL_SW 448   /* (a template's strip as saved) */
#define TPL_SH 112
static HWND g_tplBar, g_tplList; static HIMAGELIST g_tplImg; static int g_tplSync;
static void TplShot(const char *name)   /* the copied pieces alone, as a strip (<name>.bmp, TPL_SW x TPL_SH): the road across the middle, the left side above, the right side below (unfolded) */
{   int k0, k1, lo, hi, i, nb, nr = 0, W = TPL_SW, H = TPL_SH; static C3Batch cb[4096]; static R3Batch rb[4096]; SDL_Texture *tt; ID3D11Texture2D *t; R3Frame f;
    float view[16], proj[16], eye[3], fwd[3] = { 0, -1, 0 }, up[3], at[3]; double hd, mid, len, vcov, fy; char path[MAX_PATH]; SDL_Surface *sf; const C3Frame *F;
    if (!g_ren || !g_r3ok || !g_open || !g_nsel) return;
    k0 = g_sel[0]; k1 = g_sel[g_nsel - 1]; lo = k0; hi = k1 + 1 < g_vc->n - 1 ? k1 + 1 : g_vc->n - 1;
    g_vc->nv = 0; g_vc->skirts = 0; g_vc->skirtEnd = 0; g_vc->fr = g_vc->frame;   /* (just these pieces) */
    C3_BuildRange(g_vc, lo, hi, g_vra);
    nb = C3_Batches(g_vc, cb, 4096);
    for (i = 0; i < nb; i++) { int tx = cb[i].tex, bg = tx >= C3_BG - 1; if (bg) tx -= C3_BG;
        rb[nr].first = cb[i].first; rb[nr].count = cb[i].count; rb[nr].tex = GpuTex(tx); rb[nr].alpha = bg ? 2 : ((tx >= 0 && tx < g_vra->ntex && g_vra->tex[tx].alpha) ? 1 : 0); nr++; }
    R3_SetLive(&g_r, (const R3Vert *)g_vc->v, g_vc->nv);
    F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame;
    mid = (k0 + k1 + 1) * 0.5; C3_PointF(g_vc, F, mid, C3_RoadMid(g_vc, mid), 0, at);
    { int km = (int)mid; hd = F[km].heading + (F[km + 1].heading - F[km].heading) * (mid - km); }
    len = (k1 - k0 + 1) * CE_L;
    if (!(tt = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H))) { g_meshDirty = 1; return; }
    t = (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(tt), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL);
    if (t) { int side; SDL_FlushRenderer(g_ren);
        for (side = 0; side < 2; side++) {   /* unfolded: the top half looks across at the left side, the bottom half (upside down) at the right side - they meet at the road */
            const RoadSection *sm = &g_vc->piece[(int)mid].halfA; double sg = side ? 1 : -1, D = 7000, el = 0.62, edge = side ? sm->edgeR : sm->edgeL; float T[3], dir[3], ln;
            up[0] = 0; up[1] = side ? -1.0f : 1.0f; up[2] = 0;
            C3_PointF(g_vc, F, mid, edge + sg * 500, 260, T);   /* (what the half looks at: the roadside just beyond the road's edge) */
            dir[0] = (float)(sg * cos(hd)); dir[1] = 0; dir[2] = (float)(-sg * sin(hd));   /* (towards that side: the road's right for the right side) */
            eye[0] = T[0] - dir[0] * (float)(D * cos(el)); eye[1] = T[1] + (float)(D * sin(el)); eye[2] = T[2] - dir[2] * (float)(D * cos(el));
            fwd[0] = T[0] - eye[0]; fwd[1] = T[1] - eye[1]; fwd[2] = T[2] - eye[2]; ln = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]); fwd[0] /= ln; fwd[1] /= ln; fwd[2] /= ln;
            R3_LookTo(view, eye, fwd, up);
            vcov = 2600; fy = (H * 0.25) * D / (vcov * 0.5);   /* (along: the copied pieces fill the width - a short template drawn stretched) */
            R3_Persp(proj, (float)((W * 0.5) * D / (len * 0.5)), (float)fy, W * 0.5f, H * 0.25f, W, H / 2, (float)(D - 1100), (float)(D * 3));   /* (near: just before the road - the other side's buildings between the eye and this side are not drawn) */
            memset(&f, 0, sizeof f); f.target = t; f.x = 0; f.y = side ? H / 2 : 0; f.w = W; f.h = H / 2; R3_Mul(f.vp, view, proj);
            f.clear[0] = 0.55f; f.clear[1] = 0.70f; f.clear[2] = 0.92f; f.clear[3] = 1; f.doClear = 1;
            f.fogColour[3] = 1; f.fogStart = 1e9f; f.fogScale = 0; f.fogMax = 0;
            f.right[0] = (float)sin(hd) * (side ? -1.0f : 1.0f); f.right[2] = (float)cos(hd) * (side ? -1.0f : 1.0f);
            f.eye[0] = eye[0]; f.eye[1] = eye[1]; f.eye[2] = eye[2]; f.bias = 400; f.bright = 1; f.useBright = 1; f.crisp = 1;
            f.sun[0] = -0.4f; f.sun[1] = 0.8f; f.sun[2] = 0.45f; f.sun[3] = 0.6f;
            f.liveBatches = rb; f.nLive = nr;
            R3_Render(&g_r, &f); }
        SDL_SetRenderTarget(g_ren, tt); sf = SDL_RenderReadPixels(g_ren, NULL); SDL_SetRenderTarget(g_ren, NULL);
        if (sf) { TplPath(name, path); strcpy(strrchr(path, '.'), ".bmp"); SDL_SaveBMP(sf, path); SDL_DestroySurface(sf); } }
    SDL_DestroyTexture(tt);
    g_meshDirty = 1; }   /* (the view builds its own stretch again) */
static void TplBarFill(void)   /* the Templates window: every template, its picture (none: grey), its name and part */
{   char pat[MAX_PATH], cur[128]; WIN32_FIND_DATAA fd; HANDLE fh; int n = 0;
    if (!g_tplBar || !IsWindowVisible(g_tplBar)) return;
    g_tplSync = 1; ListView_DeleteAllItems(g_tplList); if (g_tplImg) ImageList_Destroy(g_tplImg);
    g_tplImg = ImageList_Create(TPL_PW, TPL_PH, ILC_COLOR24, 16, 16); ListView_SetImageList(g_tplList, g_tplImg, LVSIL_NORMAL);
    GetWindowTextA(g_cbTpl, cur, sizeof cur);
    _snprintf(pat, sizeof pat - 1, "%s\\mods\\templates\\*.rrt", g_dataDir); pat[sizeof pat - 1] = 0;
    if ((fh = FindFirstFileA(pat, &fd)) != INVALID_HANDLE_VALUE) { do {
        char nm[MAX_PATH], path[MAX_PATH], lb[200]; HBITMAP bm; LVITEMA it; RrtHeader hd; FILE *f; int part = 0, np = 0, idx;
        strcpy(nm, fd.cFileName); *strrchr(nm, '.') = 0;
        TplPath(nm, path); if ((f = fopen(path, "rb")) != NULL) { if (fread(&hd, sizeof hd, 1, f) == 1 && hd.magic == RRT_MAGIC) { part = hd.part & 3; np = hd.n; } fclose(f); }
        strcpy(strrchr(path, '.'), ".bmp");
        bm = (HBITMAP)LoadImageA(NULL, path, IMAGE_BITMAP, TPL_PW, TPL_PH, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
        if (!bm) { HDC d = GetDC(NULL), m = CreateCompatibleDC(d); RECT rr = { 0, 0, TPL_PW, TPL_PH }; bm = CreateCompatibleBitmap(d, TPL_PW, TPL_PH); SelectObject(m, bm);   /* (no picture: grey) */
            FillRect(m, &rr, (HBRUSH)GetStockObject(GRAY_BRUSH)); DeleteDC(m); ReleaseDC(NULL, d); }
        idx = ImageList_Add(g_tplImg, bm, NULL); DeleteObject(bm);
        _snprintf(lb, sizeof lb - 1, "%s  (%s, %d piece%s)", nm, g_partName[part], np, np == 1 ? "" : "s"); lb[sizeof lb - 1] = 0;
        memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE; it.iItem = n++; it.pszText = lb; it.iImage = idx; idx = ListView_InsertItem(g_tplList, &it);
        if (!_stricmp(nm, cur)) ListView_SetItemState(g_tplList, idx, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    } while (FindNextFileA(fh, &fd)); FindClose(fh); }
    g_tplSync = 0; }
static void TplItemName(int i, char *nm, int size)   /* (the name: the item's text before its "  (part ...)") */
{   char *q; ListView_GetItemText(g_tplList, i, 0, nm, size); if ((q = strstr(nm, "  (")) != NULL) *q = 0; }
static LRESULT CALLBACK TplBarProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_SIZE: { RECT rc; GetClientRect(w, &rc); MoveWindow(g_tplList, 0, 0, rc.right, rc.bottom, TRUE); return 0; }
    case WM_CLOSE: ShowWindow(w, SW_HIDE); return 0;
    case WM_NOTIFY: { NMHDR *n = (NMHDR *)lp;
        if (n->hwndFrom == g_tplList && n->code == LVN_ITEMCHANGED && !g_tplSync) { NMLISTVIEW *l = (NMLISTVIEW *)lp; char nm[200];
            if ((l->uNewState & LVIS_SELECTED) && !(l->uOldState & LVIS_SELECTED)) { TplItemName(l->iItem, nm, sizeof nm); SetWindowTextA(g_cbTpl, nm); Status("Template \"%s\" chosen - Paste template / Ctrl+T (or double-click it) lays it onto the chosen pieces", nm); } }
        if (n->hwndFrom == g_tplList && n->code == NM_DBLCLK) { int i = ListView_GetNextItem(g_tplList, -1, LVNI_SELECTED); char nm[200]; if (i >= 0) { TplItemName(i, nm, sizeof nm); SetWindowTextA(g_cbTpl, nm); TplPaste(); } }
        break; } }
    return DefWindowProcA(w, m, wp, lp); }
static void TplBarToggle(void)
{   if (!g_tplBar) { HINSTANCE inst = GetModuleHandleA(NULL); WNDCLASSA wc; RECT r;
        memset(&wc, 0, sizeof wc); wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = TplBarProc; wc.lpszClassName = "CETplBar"; RegisterClassA(&wc);
        GetWindowRect(g_main, &r);
        g_tplBar = CreateWindowExA(WS_EX_TOOLWINDOW, "CETplBar", "Templates  (click: choose, double-click: paste onto the chosen pieces)", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, r.left + 340, r.top + 150, 760, 520, g_main, NULL, inst, NULL);
        g_tplList = CreateWindowA(WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS | LVS_AUTOARRANGE, 0, 0, 10, 10, g_tplBar, NULL, inst, NULL);
        ListView_SetExtendedListViewStyle(g_tplList, LVS_EX_DOUBLEBUFFER); ListView_SetIconSpacing(g_tplList, TPL_PW + 24, TPL_PH + 44); SendMessageA(g_tplList, WM_SETFONT, (WPARAM)g_font, 0);
        { RECT rc; GetClientRect(g_tplBar, &rc); MoveWindow(g_tplList, 0, 0, rc.right, rc.bottom, TRUE); } }
    if (IsWindowVisible(g_tplBar)) ShowWindow(g_tplBar, SW_HIDE); else { ShowWindow(g_tplBar, SW_SHOWNOACTIVATE); TplBarFill(); } }
static void TplDelete(void)
{   char name[64], path[MAX_PATH], q[200];
    if (!TplName(name)) return; TplPath(name, path);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) { Status("Templates: no template \"%s\"", name); return; }
    sprintf(q, "Delete the template \"%s\"?", name); if (MessageBoxA(g_main, q, "Course Editor", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    DeleteFileA(path); strcpy(strrchr(path, '.'), ".bmp"); DeleteFileA(path); TplList(""); TplBarFill(); Status("Template \"%s\" deleted", name); }
static void Save(void) { if (!g_open) return; if (SaveRrc()) { char p[MAX_PATH]; RrcPath(p); Status("Saved %s - the game races it from the next race on track %d, every level", p, g_track); } else Status("Could not save"); Title(); }
static void RevertAll(void)
{   char p[MAX_PATH]; if (!g_open) return;
    if (MessageBoxA(g_main, "Put the whole course back to the original and delete its saved edits?", "Course Editor", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    RrcPath(p); DeleteFileA(p); OpenCourse(g_track, g_level); PropsFill(); Redraw(); }
/* the Race options window (user, 2026-12-20 "consolidate those options in start race from this segment, test drive and ai drive. when i push those buttons a prompt should come up
   with the race/assassins/police levels"): every drive asks first - weapon, assassins, police - with the last choices; Enter / Race starts it, Esc / Cancel does not */
static LRESULT CALLBACK RaceOptProc(HWND h, UINT m, WPARAM w, LPARAM l)
{   if (m == WM_COMMAND && (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL)) {
        if (LOWORD(w) == IDOK) { g_roWeapon = (int)SendMessageA(g_rWeapon, CB_GETCURSEL, 0, 0); g_roAss = SendMessageA(g_rAss, BM_GETCHECK, 0, 0) == BST_CHECKED; g_roPolice = (int)SendMessageA(g_rPolice, CB_GETCURSEL, 0, 0); }
        g_roDone = LOWORD(w) == IDOK ? 1 : 2; DestroyWindow(h); return 0; }
    if (m == WM_CLOSE) { g_roDone = 2; DestroyWindow(h); return 0; }
    return DefWindowProcA(h, m, w, l); }
static int RaceOptAsk(const char *what)   /* 1 = go */
{   static int reg; HWND d, c; MSG msg; RECT mr; int i, W = 340, H = 214; HINSTANCE inst = GetModuleHandleA(NULL); char t[80];
    if (!reg) { WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = RaceOptProc; wc.lpszClassName = "CERaceOpt"; RegisterClassA(&wc); reg = 1; }
    GetWindowRect(g_main, &mr); sprintf(t, "%s - race options", what);
    d = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, "CERaceOpt", t, WS_POPUP | WS_CAPTION | WS_SYSMENU, (mr.left + mr.right - W) / 2, (mr.top + mr.bottom - H) / 2, W, H, g_main, NULL, inst, NULL);
    if (!d) return 1;
#define RO_CTL(cls, txt, st, x, y, w, h, id) (c = CreateWindowA(cls, txt, WS_CHILD | WS_VISIBLE | (st), x, y, w, h, d, (HMENU)(INT_PTR)(id), inst, NULL), SendMessageA(c, WM_SETFONT, (WPARAM)g_font, 0), c)
    RO_CTL("STATIC", "Your weapon:", SS_RIGHT, 10, 18, 96, 20, 0);
    g_rWeapon = RO_CTL("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 114, 14, 200, 400, ID_RWEAPON);
    for (i = 0; i < (int)(sizeof g_rWeaponNames / sizeof g_rWeaponNames[0]); i++) SendMessageA(g_rWeapon, CB_ADDSTRING, 0, (LPARAM)g_rWeaponNames[i]);
    SendMessageA(g_rWeapon, CB_SETCURSEL, g_roWeapon, 0);
    g_rAss = RO_CTL("BUTTON", "Assassins (two, from 10 s in - lethal)", BS_AUTOCHECKBOX | WS_TABSTOP, 114, 50, 216, 24, ID_RASS);
    SendMessageA(g_rAss, BM_SETCHECK, g_roAss ? BST_CHECKED : BST_UNCHECKED, 0);
    RO_CTL("STATIC", "Police:", SS_RIGHT, 10, 90, 96, 20, 0);
    g_rPolice = RO_CTL("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP, 114, 86, 200, 300, ID_RPOLICE);
    for (i = 0; i < (int)(sizeof g_rPoliceNames / sizeof g_rPoliceNames[0]); i++) SendMessageA(g_rPolice, CB_ADDSTRING, 0, (LPARAM)g_rPoliceNames[i]);
    SendMessageA(g_rPolice, CB_SETCURSEL, g_roPolice, 0);
    RO_CTL("BUTTON", "Race", BS_DEFPUSHBUTTON | WS_TABSTOP, W - 190, H - 76, 80, 28, IDOK);
    RO_CTL("BUTTON", "Cancel", BS_PUSHBUTTON | WS_TABSTOP, W - 102, H - 76, 80, 28, IDCANCEL);
#undef RO_CTL
    EnableWindow(g_main, FALSE); ShowWindow(d, SW_SHOW); SetFocus(g_rWeapon); g_roDone = 0;
    while (!g_roDone && GetMessageA(&msg, NULL, 0, 0) > 0) { if (!IsDialogMessageA(d, &msg)) { TranslateMessage(&msg); DispatchMessageA(&msg); } }
    EnableWindow(g_main, TRUE); SetForegroundWindow(g_main); g_rWeapon = g_rAss = g_rPolice = NULL;
    return g_roDone == 1; }
static void TestDriveFrom(int ai, int seg)   /* Test drive (F5: you ride) / AI drive (Shift+F5: the game's demo rider rides the player's bike) - the race on the saved course; the game
                                  closes when the race ends or is quit (shutdown.c RR_TESTDRIVE): back here */
{   char env[512], *o = env; if (!g_open) return;
    if (!RaceOptAsk(seg > 0 ? "Start race from this segment" : ai ? "AI drive" : "Test drive")) { Status("Drive cancelled"); return; }
    if (g_dirty) Save();
    if (seg > 0) { o += sprintf(o, "RR_SKIP_TO=%d", seg) + 1; if (g_half) o += sprintf(o, "RR_FORK=B") + 1; }
    o += sprintf(o, "RR_AUTORACE=%d", g_track) + 1; o += sprintf(o, "RR_LEVEL=%d", g_level) + 1; o += sprintf(o, "RR_TESTDRIVE=%s", ai ? "ai" : "player") + 1;
    if (ai) o += sprintf(o, "RR_BIKE=12") + 1;
    else o += sprintf(o, "RR_BIKE=7") + 1;   /* (Test drive: the fastest bike with nitro - user, 2026-12-03; analysis\bike_race.ps1 -Bikes 6,7,8,9, City level 1: 7 finished at frame 10334, 8 at
                                               11143, 6 at 11811, 9 at 13225 - the nitro bikes are 6 .. 9, arsenal.c BikeHasNitro) */
    if (g_hitChk && SendMessageA(g_hitChk, BM_GETCHECK, 0, 0) == BST_CHECKED) o += sprintf(o, "RR_SHOWOBST=1") + 1;   /* ("Hitboxes" ticked: every solid thing's hitbox shown, see-through - world3d.inc W3ObstShow) */
    {   /* the race options (the second row) */
        int w = g_roWeapon, p = g_roPolice;   /* (RaceOptAsk) */
        if (w >= 1) o += sprintf(o, "RR_WEAPON=%d", w - 1) + 1;
        if (g_roAss) o += sprintf(o, "RR_TD_ASSASSINS=1") + 1;
        if (p == 1) o += sprintf(o, "RR_NOCOPS=1") + 1; else if (p >= 2) o += sprintf(o, "RR_POLICE=%d", p - 1) + 1; }
    if (ai) o += sprintf(o, "RR_TESTGHOST=1") + 1;   /* (the AI drive: the player through everything, immune - shutdown.c rr_PlayerGhost; user, 2026-11-29) */   /* (AI drive on the fastest bike - analysis\bike_race.ps1: 12 finished City level 1 at frame 14252, the default 15348; user, 2026-11-27 "give them a faster bike") */
    *o = 0;
    if (RunAndWait(g_gameExe, env, 3) < 0) Status("Could not start %s", g_gameExe);
    else Status("%s: track %d level %d started - quit the race (or finish it) to come back here", ai ? "AI drive" : "Test drive", g_track, g_level); }

static void TestDrive(int ai) { TestDriveFrom(ai, 0); }
/* "Start race from this segment" (user, 2026-12-11): you race from the segment in the box beside it (it follows the chosen piece; any number may be typed).  The game
   fast-forwards there with the computer riding your bike, nothing touching it, then hands it to you (mainloop.c RR_SKIP_TO); "Edit split road B" ticked: road B at forks */
static void RaceFromSegment(void)
{   char t[16]; int seg; if (!g_open) return;
    GetWindowTextA(g_segEdit, t, sizeof t); seg = atoi(t);
    if (seg < 1 || seg >= g_c.n) { Status("Start from segment: type a number from 1 to %d", g_c.n - 1); return; }
    if (g_lvFin[g_level - 1] > 0 && seg >= g_lvFin[g_level - 1]) { Status("Segment %d is past level %d's finish (%d) - choose a higher Drive level", seg, g_level, g_lvFin[g_level - 1]); return; }
    TestDriveFrom(0, seg); }

/* the plan (top-down) and the height profile */
/* ---------------------------------------------------------------- the plan: a vertex editor - the road's points spread evenly along it (about 40
   pixels apart at any zoom: zoomed in, more points), wheel: zoom at the mouse, drag the ground: move the view, Home: the whole course;
   click a point = choose it (the 3D view goes there), drag it = move it; Esc / a click on the ground: none chosen.
   Moves wait: the points stay where they are dropped and the road they make is drawn - green where the game's road can follow it, red where it turns
   sharper than a piece can (curve +-90) - until Enter applies them all (Del: the chosen point's move dropped).  Applying a move: the road between the
   points either side becomes a smooth curve through the moved one (Hermite), leaving its ends' directions as they were, each piece's curve set to follow
   it; on road A the stretches either side get the pieces their new length needs (pieces put in / taken out), the rest of the course keeps its shape.
   One move = one undo step. */
static HWND g_planBig;                 /* the big plan (F7 / double-click): a window of its own, the same drawing */
static double g_pZoom = 1, g_pCx, g_pCz; static int g_pFit = 1;   /* the view: zoom (1 = the whole course), centre (world x, z); g_pFit: centred on the course */
static int *g_pv, g_npv;               /* the points added (piece numbers, sorted) */
typedef struct PlanXf { double sc, cx, cz; int W, H; } PlanXf;
static int PlanLast(void);
static void PlanView(RECT rc, PlanXf *t)   /* (fitted to the road the plan shows: PlanLast) */
{   double minx = 1e30, maxx = -1e30, minz = 1e30, maxz = -1e30, sc0; int i;
    int last = PlanLast(); for (i = 0; i <= last; i++) { const C3Frame *F = &g_c.frame[i]; if (F->x < minx) minx = F->x; if (F->x > maxx) maxx = F->x; if (F->z < minz) minz = F->z; if (F->z > maxz) maxz = F->z; }
    sc0 = (rc.right - 30) / (maxx - minx + 1); if ((rc.bottom - 40) / (maxz - minz + 1) < sc0) sc0 = (rc.bottom - 40) / (maxz - minz + 1);
    if (g_pFit) { g_pCx = (minx + maxx) * 0.5; g_pCz = (minz + maxz) * 0.5; }
    t->sc = sc0 * g_pZoom; t->cx = g_pCx; t->cz = g_pCz; t->W = rc.right; t->H = rc.bottom; }
static double PX2(const PlanXf *t, double x) { return t->W * 0.5 + (x - t->cx) * t->sc; }
static double PZ2(const PlanXf *t, double z) { return t->H * 0.5 + 8 - (z - t->cz) * t->sc; }
#define PLAN_MINSTEP 8   /* (zoomed far in the points were a piece or two apart: a point bends only the road between its neighbours - the course's pieces fixed - so a move
                            went nowhere, its green dots on the point itself: user, 2026-11-19 "i can no longer manipulate the points") */
static int PlanLast(void)   /* (the last piece the plan shows: g_pEnd - or on to the end of a fork made past it (user, 2026-11-21 "the plan stops here yet i can see a fork
                               further up at 700": made before New track; the road on to it drawn dim)) */
{   int k, e; if (g_pEnd < 0 || g_pEnd >= g_c.n) return g_c.n;
    for (e = k = g_pEnd; k < g_c.n; k++) if (PlanNewFork(k)) e = k + 1;
    return e; }
static int PlanIsAdded(int k);
static int PlanStep(const PlanXf *t)   /* pieces between the points: about 40 pixels apart, PLAN_MINSTEP at least */
{   int st = (int)floor(40 / (CE_L * t->sc) + 0.5); return st < PLAN_MINSTEP ? PLAN_MINSTEP : st; }
static int PlanVerts(const PlanXf *t, int *out, int max)   /* the points: every PlanStep pieces, the ends, the chosen one - sorted */
{   int st = PlanStep(t), n = 0, k, last = PlanLast();
    for (k = 0; k <= last && n < max; k++) { int i, mv = 0; for (i = 0; i < g_nmv && !mv; i++) mv = g_mv[i].k == k;
        if (k == 0 || k == last || k % st == 0 || k == g_pvSel || mv || (g_pEnd >= 0 && (k == g_c.start || k == g_pEnd))) out[n++] = k; }   /* (evenly along all of it - a course
                                                                     being built too: only the points added after its start left the road between without any - user, 2026-11-20 "The vertex points have
                                                                     to be spaced out uniformally across the track") */
    return n; }
static int PlanOnB(int k) { return g_c.frameB && k > 0 && k < g_c.n && g_c.piece[k].layout == 2 && g_c.piece[k - 1].layout == 2 && !(g_c.bdead && g_c.bdead[k]); }   /* (a point on carriageway B: inside a split) */
static void PlanRunB(int k, int *ks, int *kb)   /* the split k is in: B's pieces ks .. kb - 1 (kb: where B ends, its join) */
{   *ks = k; while (*ks > 0 && g_c.piece[*ks - 1].layout == 2) (*ks)--;
    *kb = k; while (*kb < g_c.n && g_c.piece[*kb].layout == 2 && !(g_c.bdead && g_c.bdead[*kb])) (*kb)++; }
static int PlanIsAdded(int k) { int i; for (i = 0; i < g_npv; i++) if (g_pv[i] == k) return 1; return 0; }
static void PlanAdd(int k) { int i, *q; if (PlanIsAdded(k) || k <= 0 || k >= g_c.n) return; q = (int *)realloc(g_pv, sizeof(int) * (g_npv + 1)); if (!q) return; g_pv = q;
    for (i = g_npv; i > 0 && g_pv[i - 1] > k; i--) g_pv[i] = g_pv[i - 1]; g_pv[i] = k; g_npv++; }
static void PlanRemove(int k) { int i, j; for (i = j = 0; i < g_npv; i++) if (g_pv[i] != k) g_pv[j++] = g_pv[i]; g_npv = j; }
static void PlanInv(void) { InvalidateRect(g_plan, 0, FALSE); if (g_planBig) InvalidateRect(g_planBig, 0, FALSE); }
static void PlanMoves(HDC dc, const PlanXf *t); static int PlanMoveAt(int k, int half);   /* (the moves waiting) */
static void PlanConformPaint(HDC dc, const PlanXf *t);   /* (a right-drag: PlanConformDrag) */

static void PaintPlan(HWND w, HDC dc, RECT rc)
{   PlanXf t; int i, nv, *vs, last; HPEN pens[8], pv; HBRUSH bv, ba; POINT pt;
    FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH)); (void)w;
    if (!g_open || !g_c.frame) return;
    PlanView(rc, &t);
    { static const COLORREF kc[7] = { RGB(150, 150, 150), RGB(190, 140, 90), RGB(190, 140, 90), RGB(220, 110, 60), RGB(110, 180, 90), RGB(120, 140, 210), RGB(255, 230, 60) };
      for (i = 0; i < 7; i++) pens[i] = CreatePen(PS_SOLID, i == 6 ? 4 : 2, kc[i]); pens[7] = CreatePen(PS_SOLID, 1, RGB(80, 80, 80)); }   /* (7: past a course being built's end) */
    last = PlanLast();
    {   HPEN ph = CreatePen(PS_SOLID, 9, RGB(220, 40, 40)); int hb, ns = 0;   /* the steep pieces: a red band under the road (user, 2026-11-23 "by default can you just highlight all roads that
                                                                       have too steeper angle please like an alert") - sharper than CE_STEEP, either road */
        SelectObject(dc, ph);
        for (hb = 0; hb < 2; hb++) for (i = 0; i < last; i++) { const C3Frame *a, *b; const RoadSection *sc = hb ? &g_c.piece[i].halfB : &g_c.piece[i].halfA;
            if (hb && (!g_c.frameB || g_c.piece[i].layout != 2 || (g_c.bdead && g_c.bdead[i]))) continue;
            if (sc->curve <= CE_STEEP && sc->curve >= -CE_STEEP) continue;
            ns++; a = hb ? &g_c.frameB[i] : &g_c.frame[i]; b = hb ? &g_c.frameB[i + 1] : &g_c.frame[i + 1];
            MoveToEx(dc, (int)PX2(&t, a->x), (int)PZ2(&t, a->z), &pt); LineTo(dc, (int)PX2(&t, b->x), (int)PZ2(&t, b->z)); }
        DeleteObject(ph);
        if (ns) { char m[96]; int l = sprintf(m, "%d piece%s sharper than %d a piece (red): bikes pushed hard", ns, ns == 1 ? "" : "s", CE_STEEP);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 90, 90)); TextOutA(dc, 6, 4, m, l); } }
    for (i = 0; i < last; i++) { const C3Frame *a = &g_c.frame[i], *b = &g_c.frame[i + 1]; int kd = g_c.piece[i].halfA.kind;
        double x0 = PX2(&t, a->x), y0 = PZ2(&t, a->z), x1 = PX2(&t, b->x), y1 = PZ2(&t, b->z);
        if ((x0 < -50 && x1 < -50) || (x0 > t.W + 50 && x1 > t.W + 50) || (y0 < -50 && y1 < -50) || (y0 > t.H + 50 && y1 > t.H + 50)) continue;
        SelectObject(dc, pens[IsSelK(i) ? 6 : g_pEnd >= 0 && i >= g_pEnd ? 7 : (kd >= 0 && kd < 6 ? kd : 0)]); MoveToEx(dc, (int)x0, (int)y0, &pt); LineTo(dc, (int)x1, (int)y1); }
    if (g_c.frameB) { HPEN pb = CreatePen(PS_SOLID, 2, RGB(90, 200, 230)), ps2 = CreatePen(PS_SOLID, 4, RGB(255, 230, 60));   /* the forks: carriageway B */
        for (i = 0; i < last; i++) { const C3Frame *a, *b; double x0, y0, x1, y1;
            if (g_c.piece[i].layout != 2 || (g_c.bdead && g_c.bdead[i])) continue;
            a = &g_c.frameB[i]; b = &g_c.frameB[i + 1]; x0 = PX2(&t, a->x); y0 = PZ2(&t, a->z); x1 = PX2(&t, b->x); y1 = PZ2(&t, b->z);
            if ((x0 < -50 && x1 < -50) || (x0 > t.W + 50 && x1 > t.W + 50) || (y0 < -50 && y1 < -50) || (y0 > t.H + 50 && y1 > t.H + 50)) continue;
            SelectObject(dc, IsSelK(i) && g_half ? ps2 : pb); MoveToEx(dc, (int)x0, (int)y0, &pt); LineTo(dc, (int)x1, (int)y1); }
        DeleteObject(pb); DeleteObject(ps2); }
    vs = (int *)malloc(sizeof(int) * (g_c.n + 2)); nv = vs ? PlanVerts(&t, vs, g_c.n + 2) : 0;   /* the points */
    pv = CreatePen(PS_SOLID, 1, RGB(20, 20, 20)); bv = CreateSolidBrush(RGB(235, 235, 235)); ba = CreateSolidBrush(RGB(90, 200, 230)); SelectObject(dc, pv);
    for (i = 0; i < nv; i++) { const C3Frame *F = &g_c.frame[vs[i]]; int x = (int)PX2(&t, F->x), y = (int)PZ2(&t, F->z);
        if (x < -10 || y < -10 || x > t.W + 10 || y > t.H + 10) continue;
        if (PlanMoveAt(vs[i], 0) >= 0) continue;   /* (moved: drawn where it was dropped) */
        SelectObject(dc, bv); Rectangle(dc, x - 4, y - 4, x + 5, y + 5);
        if (PlanOnB(vs[i]) && PlanMoveAt(vs[i], 1) < 0) { const C3Frame *B = &g_c.frameB[vs[i]]; int bx = (int)PX2(&t, B->x), by = (int)PZ2(&t, B->z);   /* (and on B) */
            SelectObject(dc, ba); Rectangle(dc, bx - 4, by - 4, bx + 5, by + 5); } }
    if (g_pvSel >= g_c.n || (g_pvSelH && !PlanOnB(g_pvSel))) g_pvSel = -1;   /* (the course changed under it: undo, another course) */
    PlanMoves(dc, &t); PlanConformPaint(dc, &t);
    if (g_pvSel >= 0) { const C3Frame *F = g_pvSelH ? &g_c.frameB[g_pvSel] : &g_c.frame[g_pvSel]; int m = PlanMoveAt(g_pvSel, g_pvSelH);   /* the chosen point */
        int x = (int)PX2(&t, m >= 0 ? g_mv[m].tx : F->x), y = (int)PZ2(&t, m >= 0 ? g_mv[m].tz : F->z);
        HPEN ps = CreatePen(PS_SOLID, 2, RGB(255, 225, 60)); HBRUSH bs = CreateSolidBrush(RGB(255, 255, 255));   /* (yellow: red is a move that does not fit - a moved one hollow, its own colour seen) */
        SelectObject(dc, ps); SelectObject(dc, m >= 0 ? (HBRUSH)GetStockObject(NULL_BRUSH) : bs); Rectangle(dc, x - 8, y - 8, x + 9, y + 9); SelectObject(dc, pv); SelectObject(dc, bv); DeleteObject(ps); DeleteObject(bs); }
    {   int li; for (li = 0; li < 2; li++) if (g_lock[li] >= 0 && g_lock[li] <= g_c.n) { const C3Frame *F = &g_c.frame[g_lock[li]]; int x = (int)PX2(&t, F->x), y = (int)PZ2(&t, F->z);   /* (locked points: red, a padlock bar) */
            HPEN pl = CreatePen(PS_SOLID, 3, RGB(230, 40, 40)); HBRUSH bl = CreateSolidBrush(RGB(120, 0, 0)); SelectObject(dc, pl); SelectObject(dc, bl); Rectangle(dc, x - 7, y - 4, x + 8, y + 8);
            SelectObject(dc, GetStockObject(NULL_BRUSH)); Arc(dc, x - 5, y - 11, x + 6, y + 2, x + 6, y - 4, x - 5, y - 4);
            SelectObject(dc, pv); SelectObject(dc, bv); DeleteObject(pl); DeleteObject(bl); } }
    if (g_forkFrom >= 0 && g_forkFrom <= g_c.n) { const C3Frame *F = &g_c.frame[g_forkFrom]; int x = (int)PX2(&t, F->x), y = (int)PZ2(&t, F->z);   /* (a fork begun: its first point) */
        HPEN pm = CreatePen(PS_SOLID, 3, RGB(255, 60, 220)); HBRUSH bm2 = CreateSolidBrush(RGB(255, 120, 235)); SelectObject(dc, pm); SelectObject(dc, bm2); Rectangle(dc, x - 7, y - 7, x + 8, y + 8);
        SelectObject(dc, pv); SelectObject(dc, bv); DeleteObject(pm); DeleteObject(bm2); }
    free(vs); DeleteObject(pv); DeleteObject(bv); DeleteObject(ba);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(120, 255, 120));
    if (g_c.start >= 0 && g_c.start <= g_c.n) TextOutA(dc, (int)PX2(&t, g_c.frame[g_c.start].x) + 6, (int)PZ2(&t, g_c.frame[g_c.start].z) - 8, "START", 5);
    {   HPEN pf = CreatePen(PS_SOLID, 1, RGB(255, 120, 120)); HBRUSH bf = CreateSolidBrush(RGB(255, 80, 80)); char lb[24];   /* each level's finish (one road: every level races it, the higher ones further) */
        SelectObject(dc, pf); SelectObject(dc, bf);
        for (i = 0; i < 5; i++) { int f = g_lvFin[i], x, y; if (f < 0 || f > PlanLast()) continue;
            x = (int)PX2(&t, g_c.frame[f].x); y = (int)PZ2(&t, g_c.frame[f].z); Ellipse(dc, x - 5, y - 5, x + 6, y + 6);
            SetTextColor(dc, i + 1 == g_level ? RGB(255, 230, 60) : RGB(255, 120, 120)); sprintf(lb, "L%d FINISH", i + 1); TextOutA(dc, x + 8, y - 8, lb, (int)strlen(lb)); }
        DeleteObject(pf); DeleteObject(bf); }
    {   RECT hb = { 0, 0, rc.right, 20 }; char h[260]; FillRect(dc, &hb, (HBRUSH)GetStockObject(BLACK_BRUSH)); SetTextColor(dc, RGB(200, 200, 220));
        if (g_nmv) sprintf(h, "Plan x%.1f   %d move%s waiting: Enter applies (red: too sharp for the game's road)  |  Del: drop the chosen point's move  |  drag a point: move it%s", g_pZoom, g_nmv, g_nmv == 1 ? "" : "s", w == g_plan ? "  |  F7: big" : "");
        else if (g_pEnd >= 0) sprintf(h, "Plan x%.1f   building: Shift+click lays the road on to there  |  drag a point: move it (Enter applies)  |  right-drag a point: bend the road before it to meet it  |  right-click a point: start / finishes  |  wheel: zoom%s", g_pZoom, w == g_plan ? "  |  F7: big" : "");
        else sprintf(h, "Plan x%.1f   click a point: choose (the 3D view goes there)  |  drag a point: move it (Enter applies)  |  right-drag: bend the road before it to meet it  |  wheel: zoom (more points), drag the ground: move, Home: all, Esc: none%s", g_pZoom, w == g_plan ? "  |  F7: big" : "");
        TextOutA(dc, 6, 3, h, (int)strlen(h)); }
    for (i = 0; i < 8; i++) DeleteObject(pens[i]); }
static int PlanVertAt(const PlanXf *t, int mx, int my, int *half)   /* the point under the pixel (its piece; -1 none), on A or B (*half) */
{   int i, nv, *vs = (int *)malloc(sizeof(int) * (g_c.n + 2)), k = -1; double best = 8 * 8; *half = 0;
    nv = vs ? PlanVerts(t, vs, g_c.n + 2) : 0;
    for (i = 0; i < nv; i++) { int h; for (h = 0; h < 2; h++) { const C3Frame *F; double dx, dz, d; if (h && !PlanOnB(vs[i])) continue; F = h ? g_c.frameB : g_c.frame;
        {   int m = PlanMoveAt(vs[i], h); dx = PX2(t, m >= 0 ? g_mv[m].tx : F[vs[i]].x) - mx; dz = PZ2(t, m >= 0 ? g_mv[m].tz : F[vs[i]].z) - my; }
        d = dx * dx + dz * dz; if (d <= best) { best = d; k = vs[i]; *half = h; } } }
    free(vs); return k; }
static void PlanNeighbours(const PlanXf *t, int a, int b, int *kp, int *kn, int half)   /* the points before a and after b (on B: inside its split - the fork / B's end at most) */
{   int i, nv, *vs = (int *)malloc(sizeof(int) * (g_c.n + 2)); *kp = 0; *kn = g_c.n;
    nv = vs ? PlanVerts(t, vs, g_c.n + 2) : 0;
    for (i = 0; i < nv; i++) { if (vs[i] < a) *kp = vs[i]; if (vs[i] > b) { *kn = vs[i]; break; } }
    if (half) { int ks, kb; PlanRunB(a, &ks, &kb); if (*kp < ks) *kp = ks; if (*kn > kb) *kn = kb; }
    free(vs); }

/* a bend: control points (piece, x, z) from kp (as it was) through the moved ones to kn (as it was): the pieces kp..kn get curves that follow them */
typedef struct PlanEdit { int on, kp, kn, nc, ck[4], half, ke, v0; double cx[4], cz[4], ox[4], oz[4], fx[4], fz[4]; Undo *u; int *c0, *ss0, *sx0; C3Frame *f0; int moved, reach;
                        int st, bn, bkn, *bs, *bpv, nbpv, dirOn, pe0; RoadPiece *bp; double hEnd, *th, dirX, dirZ; } PlanEdit;   /* st 1: one point on road A, its stretches given the pieces their
                                                                                                       length needs (pieces put in / taken out): the course as it was
                                                                                                       (bn pieces bp, originals bs, added points bpv), the next point bkn;
                                                                                                       hEnd: the heading at the next point (kept: the rest stays) */   /* half 1: carriageway B (its curves; the split's splitSlope / splitX to ke follow) */
static PlanEdit g_pe;
static int PlanStretchRange(int v, int *kp, int *kn)   /* the stretches round point v narrowed to where pieces can be put in / taken out (not in a split or next to
                                                          one, not before the start, not the course's last piece): 1 = two pieces at least either side of v left */
{   int a = *kp, b = *kn, k;
    if (a < g_c.start) a = g_c.start; if (a < 1) a = 1; if (b > g_c.n - 2) b = g_c.n - 2;
    for (k = v; k >= a - 1 && k >= 0; k--) if (g_c.piece[k].layout == 2) { a = k + 2; break; }
    for (k = v; k <= b + 1 && k < g_c.n; k++) if (g_c.piece[k].layout == 2) { b = k - 2; break; }
    if (v - a < 2 || b - v < 2) return 0;
    *kp = a; *kn = b; return 1; }
static void PlanEditBegin(int kp, int kn, const int *ks, int n, int half)   /* (the moved points ks[0..n-1], kp < ks < kn; half 1: on carriageway B) */
{   int i, m, *idx, ke = kn, j;
    memset(&g_pe, 0, sizeof g_pe); if (kn - kp < 2 || n < 1 || n > 2 || (half && !g_c.frameB)) return;
    if (n == 1 && !half && PlanStretchRange(ks[0], &kp, &kn)) {   /* one point on road A: its stretches stretch (pieces put in / taken out), the rest of the course as it was */
        g_pe.bp = (RoadPiece *)malloc(sizeof(RoadPiece) * g_c.n); g_pe.bs = (int *)malloc(sizeof(int) * g_c.n); g_pe.f0 = (C3Frame *)malloc(sizeof(C3Frame) * (g_c.n + 1));
        g_pe.bpv = (int *)malloc(sizeof(int) * (g_npv + 1));
        if (!g_pe.bp || !g_pe.bs || !g_pe.f0 || !g_pe.bpv) { free(g_pe.bp); free(g_pe.bs); free(g_pe.f0); free(g_pe.bpv); memset(&g_pe, 0, sizeof g_pe); return; }
        memcpy(g_pe.bp, g_c.piece, sizeof(RoadPiece) * g_c.n); memcpy(g_pe.bs, g_src, sizeof(int) * g_c.n); memcpy(g_pe.f0, g_c.frame, sizeof(C3Frame) * (g_c.n + 1));
        memcpy(g_pe.bpv, g_pv, sizeof(int) * g_npv); g_pe.nbpv = g_npv; g_pe.pe0 = g_pEnd;
        g_pe.st = 1; g_pe.bn = g_c.n; g_pe.bkn = kn; g_pe.hEnd = g_c.frame[kn].heading; g_pe.u = UndoBeginWhole();
        g_pe.kp = kp; g_pe.kn = kn; g_pe.nc = 3; g_pe.ck[0] = kp; g_pe.ck[1] = g_pe.v0 = ks[0]; g_pe.ck[2] = kn;
        for (i = 0; i < 3; i++) { g_pe.ox[i] = g_pe.cx[i] = g_pe.f0[g_pe.ck[i]].x; g_pe.oz[i] = g_pe.cz[i] = g_pe.f0[g_pe.ck[i]].z; }
        g_pe.on = 1; return; }
    if (half) { int a, b; PlanRunB(kp, &a, &b); ke = b; while (ke < g_c.n && g_c.piece[ke].layout == 2) ke++; }   /* (B: its split's offsets to the join follow) */
    m = (ke > kn ? ke : kn) - kp + 1;
    idx = (int *)malloc(sizeof(int) * m); g_pe.c0 = (int *)malloc(sizeof(int) * m); g_pe.ss0 = (int *)malloc(sizeof(int) * m); g_pe.sx0 = (int *)malloc(sizeof(int) * m); g_pe.f0 = (C3Frame *)malloc(sizeof(C3Frame) * (g_c.n + 1));
    if (!idx || !g_pe.c0 || !g_pe.ss0 || !g_pe.sx0 || !g_pe.f0) { free(idx); free(g_pe.c0); free(g_pe.ss0); free(g_pe.sx0); free(g_pe.f0); memset(&g_pe, 0, sizeof g_pe); return; }
    for (i = 0; i < m; i++) { const RoadPiece *pc = &g_c.piece[kp + i < g_c.n ? kp + i : g_c.n - 1]; idx[i] = kp + i; g_pe.c0[i] = half ? pc->halfB.curve : pc->halfA.curve; g_pe.ss0[i] = pc->splitSlope; g_pe.sx0[i] = pc->splitX; }
    memcpy(g_pe.f0, half ? g_c.frameB : g_c.frame, sizeof(C3Frame) * (g_c.n + 1));
    for (j = m; j > 0 && kp + j - 1 >= g_c.n; j--) ;
    g_pe.u = UndoBegin(idx, j); free(idx); g_pe.half = half; g_pe.ke = ke;
    g_pe.kp = kp; g_pe.kn = kn; g_pe.nc = n + 2; g_pe.ck[0] = kp; g_pe.ck[n + 1] = kn;
    for (i = 0; i < n; i++) g_pe.ck[i + 1] = ks[i];
    g_pe.v0 = ks[0];   /* (one point dragged: it may slide along the road - more pieces before it - to land where it is dropped) */
    g_pe.hEnd = g_pe.f0[kn].heading;
    for (i = 0; i < g_pe.nc; i++) { g_pe.ox[i] = g_pe.cx[i] = g_pe.f0[g_pe.ck[i]].x; g_pe.oz[i] = g_pe.cz[i] = g_pe.f0[g_pe.ck[i]].z; }
    g_pe.on = 1; }
static double HermLen(double p0x, double p0z, double p1x, double p1z, double t0x, double t0z, double t1x, double t1z)   /* a Hermite span's length */
{   int q; double l = 0, px = p0x, pz = p0z;
    for (q = 1; q <= 64; q++) { double u = q / 64.0, u2 = u * u, u3 = u2 * u, h00 = 2 * u3 - 3 * u2 + 1, h10 = u3 - 2 * u2 + u, h01 = -2 * u3 + 3 * u2, h11 = u3 - u2;
        double x = h00 * p0x + h10 * t0x + h01 * p1x + h11 * t1x, z = h00 * p0z + h10 * t0z + h01 * p1z + h11 * t1z; l += sqrt((x - px) * (x - px) + (z - pz) * (z - pz)); px = x; pz = z; }
    return l; }
static void FitSpan(double *th, int np, double x0, double z0, double tx, double tz)   /* the pieces' headings th[0..np-1] (from x0, z0, each CE_L long) nudged to end
                                                                                        on tx, tz: two smooth bumps (0 at both ends: the directions there kept), Newton */
{   double a = 0, b = 0, *t0 = (double *)malloc(sizeof(double) * np); int it, k;
    if (!t0 || np < 2) { free(t0); return; }
    memcpy(t0, th, sizeof(double) * np);
    for (it = 0; it < 12; it++) {
        double ex[3], ez[3], J[2][2], det, da, db; int v;
        for (v = 0; v < 3; v++) { double aa = a + (v == 1 ? 1e-4 : 0), bb = b + (v == 2 ? 1e-4 : 0), x = x0, z = z0;   /* (the end: as laid now, and with each bump a little more) */
            for (k = 0; k < np; k++) { double u = (k + 0.5) / np, h = t0[k] + aa * sin(3.14159265358979 * u) + bb * sin(6.28318530717959 * u); x += CE_L * sin(h); z += CE_L * cos(h); }
            ex[v] = x - tx; ez[v] = z - tz; }
        if (fabs(ex[0]) + fabs(ez[0]) < 0.5) break;
        J[0][0] = (ex[1] - ex[0]) / 1e-4; J[0][1] = (ex[2] - ex[0]) / 1e-4; J[1][0] = (ez[1] - ez[0]) / 1e-4; J[1][1] = (ez[2] - ez[0]) / 1e-4;
        det = J[0][0] * J[1][1] - J[0][1] * J[1][0]; if (fabs(det) < 1e-6) break;
        da = -(J[1][1] * ex[0] - J[0][1] * ez[0]) / det; db = -(-J[1][0] * ex[0] + J[0][0] * ez[0]) / det;
        if (da > 0.4) da = 0.4; if (da < -0.4) da = -0.4; if (db > 0.4) db = 0.4; if (db < -0.4) db = -0.4;   /* (out of reach: as near as it gets) */
        a += da; b += db; if (fabs(a) > 1.5 || fabs(b) > 1.5) { a = a > 1.5 ? 1.5 : a < -1.5 ? -1.5 : a; b = b > 1.5 ? 1.5 : b < -1.5 ? -1.5 : b; } }
    for (k = 0; k < np; k++) { double u = (k + 0.5) / np; th[k] = t0[k] + a * sin(3.14159265358979 * u) + b * sin(6.28318530717959 * u); }
    free(t0); }
static void PlanCurves(const double *th)   /* the pieces kp..kn's curves from their headings th */
{   int i, k, kp = g_pe.kp, kn = g_pe.kn; double S, prev;
    /* the headings -> curves: the running sum S = heading * L (the game's), unwrapped next to the one before; a curve over the game's +-90 passes the rest
       on to the pieces either side within the stretch (its whole turn kept: the heading at the next point, so the rest of the course, stays) */
    {   int nk = kn - kp + 1, *cv = (int *)malloc(sizeof(int) * nk), pass, over = 1;
        if (!cv) return;
        S = kp > 0 ? g_pe.f0[kp - 1].heading * CE_L : 0; prev = kp > 0 ? g_pe.f0[kp - 1].heading : g_pe.f0[kp].heading;
        for (k = kp; k <= kn; k++) { double h = th[k - kp], want;
            while (h - prev > 3.14159265358979) h -= 6.28318530717959; while (h - prev < -3.14159265358979) h += 6.28318530717959; prev = h;
            want = (k == kn ? g_pe.hEnd : h) * CE_L;
            cv[k - kp] = (int)floor(want - S + 0.5); S += cv[k - kp]; }
        for (pass = 0; pass < 400 && over; pass++) { over = 0;
            for (i = 0; i < nk; i++) { int e = cv[i] > CE_MAXCURVE ? cv[i] - CE_MAXCURVE : cv[i] < -CE_MAXCURVE ? cv[i] + CE_MAXCURVE : 0, l = i > 0, r = i + 1 < nk;
                if (!e) continue; over = 1; cv[i] -= e;
                if (l && r) { cv[i - 1] += e / 2; cv[i + 1] += e - e / 2; } else if (l) cv[i - 1] += e; else if (r) cv[i + 1] += e; } }
        if (over && getenv("CE_BENDLOG")) LOG("curves over the limit after spreading: pieces %d..%d", kp, kn);
        for (k = kp; k <= kn && k < g_c.n; k++) { int c = cv[k - kp]; RoadPiece *pc = &g_c.piece[k];
            if (c > CE_MAXCURVE) c = CE_MAXCURVE; if (c < -CE_MAXCURVE) c = -CE_MAXCURVE;
            if (g_pe.half) { pc->halfB.curve = c; Derive(&pc->halfB, 0xb8); }
            else { pc->halfA.curve = c; Derive(&pc->halfA, 0xb8); if (pc->layout != 2) pc->halfB = pc->halfA; } }
        free(cv); }
}
static void PlanSolve(double dx, double dz, int slide)   /* (slide: where the point is on the road worked out again) the moved points by dx, dz (world) from where they were: the curves of kp..kn - each stretch a curve of
                                                     exactly its pieces' length, so the moved point lands where it is dropped (the road cannot get longer:
                                                     the course's pieces are the course data's - a point too far for the pieces before it slides on along the
                                                     road, taking pieces from the stretch after it); the stretch after aims at the next point (the rest of the
                                                     course stays where it was when it can reach it, else it moves on, its shape kept) */
{   int i, j, k, kp = g_pe.kp, kn = g_pe.kn; double *th, S, prev; int nsamp;
    if (!g_pe.on) return;
    for (i = 1; i < g_pe.nc; i++) { int mv = i < g_pe.nc - 1; g_pe.cx[i] = g_pe.ox[i] + (mv ? dx : 0) + g_pe.fx[i]; g_pe.cz[i] = g_pe.oz[i] + (mv ? dz : 0) + g_pe.fz[i]; }   /* (fx, fz: aimed past by what the road missed by) */
    if (!g_pe.st) for (k = kp; k <= kn && k < g_c.n; k++) { RoadPiece *pc = &g_c.piece[k]; if (g_pe.half) pc->halfB.curve = g_pe.c0[k - kp]; else { pc->halfA.curve = g_pe.c0[k - kp]; if (pc->layout != 2) pc->halfB.curve = pc->halfA.curve; } }
    if (g_pe.nc == 3 && slide && !g_pe.st) {   /* one point: the pieces between the points shared out as natural curves through the drop would share them (it slides along the road -
                                      the road between the points cannot get longer or shorter: the course's pieces are the course data's) */
        double c1x = g_pe.cx[1] - g_pe.cx[0], c1z = g_pe.cz[1] - g_pe.cz[0], c2x = g_pe.cx[2] - g_pe.cx[1], c2z = g_pe.cz[2] - g_pe.cz[1], ch1 = sqrt(c1x * c1x + c1z * c1z), ch2 = sqrt(c2x * c2x + c2z * c2z);
        double h0 = g_pe.f0[kp].heading, h2 = g_pe.hEnd, d1x = g_pe.cx[2] - g_pe.cx[0], d1z = g_pe.cz[2] - g_pe.cz[0], l = sqrt(d1x * d1x + d1z * d1z), n1, n2; int lo, hi;
        if (l > 0) { d1x /= l; d1z /= l; } if (g_pe.dirOn) { d1x = g_pe.dirX; d1z = g_pe.dirZ; }
        n1 = HermLen(g_pe.cx[0], g_pe.cz[0], g_pe.cx[1], g_pe.cz[1], sin(h0) * ch1, cos(h0) * ch1, d1x * ch1, d1z * ch1);
        n2 = HermLen(g_pe.cx[1], g_pe.cz[1], g_pe.cx[2], g_pe.cz[2], d1x * ch2, d1z * ch2, sin(h2) * ch2, cos(h2) * ch2);
        g_pe.ck[1] = kp + (int)floor((kn - kp) * n1 / (n1 + n2 > 1 ? n1 + n2 : 1) + 0.5);
        lo = kp + (int)ceil(ch1 * 1.002 / CE_L); hi = kn - (int)ceil(ch2 * 1.002 / CE_L);   /* (each stretch at least as long as its straight line) */
        if (lo <= hi) { if (g_pe.ck[1] < lo) g_pe.ck[1] = lo; if (g_pe.ck[1] > hi) g_pe.ck[1] = hi; } else g_pe.ck[1] = (lo + hi) / 2;
        if (g_pe.ck[1] < kp + 2) g_pe.ck[1] = kp + 2; if (g_pe.ck[1] > kn - 2) g_pe.ck[1] = kn - 2; }
    th = (double *)malloc(sizeof(double) * (kn - kp + 1)); if (!th) return;
    for (j = 0; j + 1 < g_pe.nc; j++) {   /* each span: Hermite from control j to j+1; the pieces in it evenly along its length */
        double p0x = g_pe.cx[j], p0z = g_pe.cz[j], p1x = g_pe.cx[j + 1], p1z = g_pe.cz[j + 1], ch = sqrt((p1x - p0x) * (p1x - p0x) + (p1z - p0z) * (p1z - p0z)), t0x, t0z, t1x, t1z;
        double *ax, *az, *al, d0x, d0z, d1x, d1z, l, want, m; int fit, a0 = g_pe.ck[j], a1 = g_pe.ck[j + 1], np = a1 - a0, q;
        if (j == 0) { double h = g_pe.f0[kp].heading; d0x = sin(h); d0z = cos(h); }   /* (the ends: their directions as they were; between: Catmull-Rom's) */
        else if (g_pe.dirOn && j == 1) { d0x = g_pe.dirX; d0z = g_pe.dirZ; }   /* (the moved point's direction given: PlanMovesApply) */
        else { d0x = g_pe.cx[j + 1] - g_pe.cx[j - 1]; d0z = g_pe.cz[j + 1] - g_pe.cz[j - 1]; l = sqrt(d0x * d0x + d0z * d0z); if (l > 0) { d0x /= l; d0z /= l; } }
        if (j + 2 == g_pe.nc) { double h = g_pe.hEnd; d1x = sin(h); d1z = cos(h); }
        else if (g_pe.dirOn && j == 0) { d1x = g_pe.dirX; d1z = g_pe.dirZ; }
        else { d1x = g_pe.cx[j + 2] - g_pe.cx[j]; d1z = g_pe.cz[j + 2] - g_pe.cz[j]; l = sqrt(d1x * d1x + d1z * d1z); if (l > 0) { d1x /= l; d1z /= l; } }
        want = np * CE_L; m = g_pe.st ? 1 : 0.35;   /* (stretch mode: the pieces are the natural curve's length to within half a piece - FitSpan takes the rest) */   /* the tangents' size: the curve exactly as long as the span's pieces (bisection; too far: as straight as it gets) */
        fit = 1;   /* (the last stretch too: it ends on the next point, as it was - the rest of the course stays where it is) */
        if (g_pe.st) m = 0.35;   /* (stretch mode too: the curve its pieces' length - FitSpan could not take up half a piece on a short stretch: user, 2026-11-19 "it reverts") */
        if (fit && ch < want * 0.999 && ch > 1) { double lo = 0.2, hi = 6;
            if (HermLen(p0x, p0z, p1x, p1z, d0x * hi * ch, d0z * hi * ch, d1x * hi * ch, d1z * hi * ch) < want) m = hi;
            else { int it; for (it = 0; it < 40; it++) { double md = (lo + hi) * 0.5; if (HermLen(p0x, p0z, p1x, p1z, d0x * md * ch, d0z * md * ch, d1x * md * ch, d1z * md * ch) < want) lo = md; else hi = md; } m = (lo + hi) * 0.5; } }
        t0x = d0x * m * ch; t0z = d0z * m * ch; t1x = d1x * m * ch; t1z = d1z * m * ch;
        nsamp = np * 8; ax = (double *)malloc(sizeof(double) * (nsamp + 1) * 3); if (!ax) { free(th); return; } az = ax + nsamp + 1; al = az + nsamp + 1;
        for (q = 0; q <= nsamp; q++) { double u = (double)q / nsamp, u2 = u * u, u3 = u2 * u, h00 = 2 * u3 - 3 * u2 + 1, h10 = u3 - 2 * u2 + u, h01 = -2 * u3 + 3 * u2, h11 = u3 - u2;
            ax[q] = h00 * p0x + h10 * t0x + h01 * p1x + h11 * t1x; az[q] = h00 * p0z + h10 * t0z + h01 * p1z + h11 * t1z;
            al[q] = q ? al[q - 1] + sqrt((ax[q] - ax[q - 1]) * (ax[q] - ax[q - 1]) + (az[q] - az[q - 1]) * (az[q] - az[q - 1])) : 0; }
        for (k = 0; k < np; k++) {   /* piece a0 + k: from its point to the next, at equal lengths along the span */
            double s0 = al[nsamp] * k / np, s1 = al[nsamp] * (k + 1) / np, x0, z0, x1, z1; int q0 = 0, q1 = 0;
            while (q0 < nsamp && al[q0 + 1] < s0) q0++; while (q1 < nsamp && al[q1 + 1] < s1) q1++;
            { double f = al[q0 + 1] > al[q0] ? (s0 - al[q0]) / (al[q0 + 1] - al[q0]) : 0; if (q0 >= nsamp) { q0 = nsamp - 1; f = 1; } x0 = ax[q0] + (ax[q0 + 1] - ax[q0]) * f; z0 = az[q0] + (az[q0 + 1] - az[q0]) * f; }
            { double f = al[q1 + 1] > al[q1] ? (s1 - al[q1]) / (al[q1 + 1] - al[q1]) : 0; if (q1 >= nsamp) { q1 = nsamp - 1; f = 1; } x1 = ax[q1] + (ax[q1 + 1] - ax[q1]) * f; z1 = az[q1] + (az[q1 + 1] - az[q1]) * f; }
            th[a0 - kp + k] = atan2(x1 - x0, z1 - z0); }
        free(ax);
        {   double sx = g_pe.f0[kp].x, sz = g_pe.f0[kp].z; int q2;   /* the span laid as the game lays it (from where the span before ended): nudged to end on its point */
            for (q2 = kp; q2 < a0; q2++) { double h = th[q2 - kp]; sx += CE_L * sin(h); sz += CE_L * cos(h); }
            if (fit) FitSpan(th + (a0 - kp), np, sx, sz, p1x, p1z);
            if (getenv("CE_BENDLOG")) { double ex = sx, ez = sz; for (q2 = a0; q2 < a1; q2++) { ex += CE_L * sin(th[q2 - kp]); ez += CE_L * cos(th[q2 - kp]); } LOG("span %d..%d: model ends %.0f,%.0f target %.0f,%.0f", a0, a1, ex, ez, p1x, p1z); } } }
    th[kn - kp] = g_pe.hEnd;
    PlanCurves(th);
    if (g_pe.half) {   /* B: the split's offsets follow its curves (splitSlope(k) = splitSlope(k - 1) + B.curve - A.curve, splitX(k + 1) = splitX(k) + splitSlope(k)) */
        int dss = 0, dsx = 0; for (k = kp; k <= g_pe.ke && k < g_c.n; k++) { RoadPiece *pc = &g_c.piece[k]; int i0 = k - kp;
            if (k <= kn) dss += pc->halfB.curve - g_pe.c0[i0];
            pc->splitX = g_pe.sx0[i0] + dsx; pc->splitSlope = g_pe.ss0[i0] + dss; dsx += dss; } }
    free(g_pe.th); g_pe.th = th; }   /* (kept: PlanClose) */
static void PlanResample(RoadPiece *pc, int *sr, int b0, int a, int n)   /* the course as it was, pieces b0 .. b0 + a - 1, as n pieces into pc / sr: spread evenly (a piece
                                                                          twice = one put in, missed = one taken out); the heights kept (a piece put in: no hill,
                                                                          one taken out: its hill on the piece before) */
{   int j, *o = (int *)malloc(sizeof(int) * (n + 1));
    if (!o) return;
    for (j = 0; j < n; j++) o[j] = (int)((__int64)j * a / n);
    o[n] = a;
    for (j = 0; j < n; j++) { int i, hill = 0; RoadSection *h;
        pc[j] = g_pe.bp[b0 + o[j]]; sr[j] = g_pe.bs[b0 + o[j]]; h = &pc[j].halfA;
        if (!j || o[j] != o[j - 1]) { int e = o[j] + 1; { int jj = j + 1; while (jj < n && o[jj] == o[j]) jj++; e = o[jj]; } for (i = o[j]; i < e; i++) hill += g_pe.bp[b0 + i].halfA.hill; }
        if (h->hill != hill) { h->hill = hill; Derive(h, 0xbc); }
        if (pc[j].layout != 2) pc[j].halfB = pc[j].halfA; }
    free(o); }
static int g_psN1, g_psN2;   /* (PlanStretchCounts: > 0 - these counts, PlanEditApply's whole pieces) */
static void PlanStretchCounts(double dx, double dz, int alt, int *n1, int *n2)   /* the dragged point to dx, dz: the pieces the stretch before it (n1) and after it (n2)
                                                                                     need - natural curves through the drop (alt: as PlanStretch) */
{   double tx = g_pe.ox[1] + dx, tz = g_pe.oz[1] + dz, p0x = g_pe.ox[0], p0z = g_pe.oz[0], p2x = g_pe.ox[2], p2z = g_pe.oz[2], h0 = g_pe.f0[g_pe.kp].heading;
    double ch1 = sqrt((tx - p0x) * (tx - p0x) + (tz - p0z) * (tz - p0z)), ch2 = sqrt((p2x - tx) * (p2x - tx) + (p2z - tz) * (p2z - tz)), d1x = p2x - p0x, d1z = p2z - p0z, l = sqrt(d1x * d1x + d1z * d1z);
    if (l > 0) { d1x /= l; d1z /= l; } if (g_pe.dirOn) { d1x = g_pe.dirX; d1z = g_pe.dirZ; }
    {   double f1 = HermLen(p0x, p0z, tx, tz, sin(h0) * ch1, cos(h0) * ch1, d1x * ch1, d1z * ch1) / CE_L, f2 = HermLen(tx, tz, p2x, p2z, d1x * ch2, d1z * ch2, sin(g_pe.hEnd) * ch2, cos(g_pe.hEnd) * ch2) / CE_L;
        *n1 = (int)floor(f1 + 0.5); *n2 = (int)floor(f2 + 0.5);
        if (alt & 1) *n1 = *n1 > f1 ? (int)floor(f1) : (int)ceil(f1); if (alt & 2) *n2 = *n2 > f2 ? (int)floor(f2) : (int)ceil(f2); }
    if (*n1 < (int)ceil(ch1 * 1.003 / CE_L)) *n1 = (int)ceil(ch1 * 1.003 / CE_L); if (*n2 < (int)ceil(ch2 * 1.003 / CE_L)) *n2 = (int)ceil(ch2 * 1.003 / CE_L);
    if (g_psN1 > 0) *n1 = g_psN1; if (g_psN2 > 0) *n2 = g_psN2;
    if (*n1 < 2) *n1 = 2; if (*n2 < 2) *n2 = 2; if (*n1 > 3000) *n1 = 3000; if (*n2 > 3000) *n2 = 3000; }
static double PlanNatLen(double ax, double az, double adx, double adz, double bx, double bz, double bdx, double bdz)   /* a stretch's natural curve from a (direction ad) to b (bd): its
                                                                                                                     length, tangents half the chord (PlanSolve sizes them to its pieces) */
{   double ch = sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az)); return HermLen(ax, az, bx, bz, adx * 0.5 * ch, adz * 0.5 * ch, bdx * 0.5 * ch, bdz * 0.5 * ch); }
static void PlanStretch(double dx, double dz, int alt)   /* (alt bit 0 / 1: the stretch before / after the point rounded to its pieces the other way) */
                                                /* the dragged point to dx, dz: from the course as it was, the stretch before it and the one after it as many pieces as
                                                   natural curves through the drop are long; the next point and everything after it where they were (moved along) */
{   int kp = g_pe.kp, a1 = g_pe.v0 - kp, a2 = g_pe.bkn - g_pe.v0, n1, n2, N, i, *sr; RoadPiece *pc;
    PlanStretchCounts(dx, dz, alt, &n1, &n2);
    N = g_pe.bn - a1 - a2 + n1 + n2;
    pc = (RoadPiece *)malloc(sizeof(RoadPiece) * N); sr = (int *)malloc(sizeof(int) * N);
    if (!pc || !sr) { free(pc); free(sr); return; }
    memcpy(pc, g_pe.bp, sizeof(RoadPiece) * kp); memcpy(sr, g_pe.bs, sizeof(int) * kp);
    PlanResample(pc + kp, sr + kp, kp, a1, n1); PlanResample(pc + kp + n1, sr + kp + n1, g_pe.v0, a2, n2);
    memcpy(pc + kp + n1 + n2, g_pe.bp + g_pe.bkn, sizeof(RoadPiece) * (g_pe.bn - g_pe.bkn)); memcpy(sr + kp + n1 + n2, g_pe.bs + g_pe.bkn, sizeof(int) * (g_pe.bn - g_pe.bkn));
    CourseSet(N, pc, sr);
    g_pe.ck[1] = kp + n1; g_pe.kn = g_pe.ck[2] = kp + n1 + n2;
    g_npv = 0; for (i = 0; i < g_pe.nbpv; i++) { int k = g_pe.bpv[i]; if (k == g_pe.v0) k = g_pe.ck[1]; else if (k >= g_pe.bkn) k += N - g_pe.bn; g_pv[g_npv++] = k; }
    if (g_pe.pe0 >= 0) g_pEnd = g_pe.pe0 == g_pe.v0 ? g_pe.ck[1] : g_pe.pe0 >= g_pe.bkn ? g_pe.pe0 + N - g_pe.bn : g_pe.pe0; }   /* (a course being built: its end with it) */
static int PlanReach(double dx, double dz)   /* 1 = the moved point(s) by dx, dz can be reached by the pieces between the points (each stretch a little longer than its straight line) */
{   int j; double cx[4], cz[4];
    for (j = 0; j < g_pe.nc; j++) { int mv = j > 0 && j < g_pe.nc - 1; cx[j] = g_pe.ox[j] + (mv ? dx : 0); cz[j] = g_pe.oz[j] + (mv ? dz : 0); }
    if (g_pe.nc == 3) return sqrt((cx[1] - cx[0]) * (cx[1] - cx[0]) + (cz[1] - cz[0]) * (cz[1] - cz[0])) + sqrt((cx[2] - cx[1]) * (cx[2] - cx[1]) + (cz[2] - cz[1]) * (cz[2] - cz[1])) <= (g_pe.kn - g_pe.kp) * CE_L * 0.997;
    for (j = 0; j + 1 < g_pe.nc; j++) if (sqrt((cx[j + 1] - cx[j]) * (cx[j + 1] - cx[j]) + (cz[j + 1] - cz[j]) * (cz[j + 1] - cz[j])) > (g_pe.ck[j + 1] - g_pe.ck[j]) * CE_L * 0.997) return 0;
    return 1; }
static void PlanAt(int c, double *x, double *z)   /* road A as laid now (C3_Frames' way): where control point c is */
{   double S = g_pe.kp > 0 ? g_pe.f0[g_pe.kp - 1].heading * CE_L : 0; int k;
    *x = g_pe.f0[g_pe.kp].x; *z = g_pe.f0[g_pe.kp].z;
    for (k = g_pe.kp; k < g_pe.ck[c]; k++) { S += g_c.piece[k].halfA.curve; *x += CE_L * sin(S / CE_L); *z += CE_L * cos(S / CE_L); } }
static void PlanClose(double dx, double dz)   /* the last few units, on the game's own whole-number curves (as limited): each stretch's headings nudged by two smooth
                                                 bumps (the headings at both its ends kept) until it ends on its point */
{   int j, it, k, nk = g_pe.kn - g_pe.kp + 1; double *t;
    if (!g_pe.th || g_pe.half || !(t = (double *)malloc(sizeof(double) * nk))) return;
    for (j = 0; j + 1 < g_pe.nc - (g_pe.st ? 1 : 0); j++) {   /* (stretch mode: the last stretch not chased onto the next point - it and the course after it move along, PlanEditApply) */
        int a0 = g_pe.ck[j] - g_pe.kp, np = g_pe.ck[j + 1] - g_pe.ck[j], mv = j + 2 < g_pe.nc; double a = 0, b = 0, tx = g_pe.ox[j + 1] + (mv ? dx : 0), tz = g_pe.oz[j + 1] + (mv ? dz : 0);
        for (it = 0; it < 12; it++) { double e[3][2], J[2][2], det, da, db; int v;
            for (v = 0; v < 3; v++) { double aa = a + (v == 1 ? 0.02 : 0), bb = b + (v == 2 ? 0.02 : 0), x, z;
                memcpy(t, g_pe.th, sizeof(double) * nk);
                for (k = 0; k < np; k++) { double u = (k + 0.5) / np; t[a0 + k] += aa * sin(3.14159265358979 * u) + bb * sin(6.28318530717959 * u); }
                PlanCurves(t); PlanAt(j + 1, &x, &z); e[v][0] = x - tx; e[v][1] = z - tz;
                if (!v && e[0][0] * e[0][0] + e[0][1] * e[0][1] < 1.5 * 1.5) break; }
            if (v < 3) break;
            J[0][0] = (e[1][0] - e[0][0]) / 0.02; J[0][1] = (e[2][0] - e[0][0]) / 0.02; J[1][0] = (e[1][1] - e[0][1]) / 0.02; J[1][1] = (e[2][1] - e[0][1]) / 0.02;
            det = J[0][0] * J[1][1] - J[0][1] * J[1][0]; if (fabs(det) < 1e-9) break;
            da = -(J[1][1] * e[0][0] - J[0][1] * e[0][1]) / det; db = -(-J[1][0] * e[0][0] + J[0][0] * e[0][1]) / det;
            if (da > 0.3) da = 0.3; if (da < -0.3) da = -0.3; if (db > 0.3) db = 0.3; if (db < -0.3) db = -0.3;
            a += da; b += db; if (a > 0.5) a = 0.5; if (a < -0.5) a = -0.5; if (b > 0.5) b = 0.5; if (b < -0.5) b = -0.5; }   /* (a few units' nudge: out of reach it bent the
                                                                                     stretch sharper than the game's road turns, and the move was lost - user, 2026-11-19 "this says green but ... nothing happens") */
        for (k = 0; k < np; k++) { double u = (k + 0.5) / np; g_pe.th[a0 + k] += a * sin(3.14159265358979 * u) + b * sin(6.28318530717959 * u); }
        PlanCurves(g_pe.th);
        if (getenv("CE_BENDLOG")) { double x, z; PlanAt(j + 1, &x, &z); LOG("close span %d (%d pieces): bumps %.3f %.3f, off %.0f,%.0f after %d", j, np, a, b, x - tx, z - tz, it); } }
    free(t); }
static double PlanFit(double dx, double dz)   /* PlanSolve, then solved again aimed past by what the road missed by (the game's whole-number curves, its limit on a
                                                 piece's bend) until it lands; returns how far the next point is from where it was (1e9: its heading not kept) */
{   int it; double endErr = 0;
    memset(g_pe.fx, 0, sizeof g_pe.fx); memset(g_pe.fz, 0, sizeof g_pe.fz);
    for (it = 0; it < 1; it++) {   /* (once: PlanClose lands it - aiming past by the miss drifted where the game's limit spread the curves) */
        double S, x, z, worst = 0; int k, c = 1;
        PlanSolve(dx, dz, it == 0);
        if (g_pe.half) break;
        S = g_pe.kp > 0 ? g_pe.f0[g_pe.kp - 1].heading * CE_L : 0; x = g_pe.f0[g_pe.kp].x; z = g_pe.f0[g_pe.kp].z;   /* (where the road now has the points: laid as C3_Frames lays it) */
        for (k = g_pe.kp; k < g_pe.kn && c < g_pe.nc; k++) { S += g_c.piece[k].halfA.curve; x += CE_L * sin(S / CE_L); z += CE_L * cos(S / CE_L);
            if (k + 1 == g_pe.ck[c]) { int mv = c < g_pe.nc - 1; double ex = x - (g_pe.ox[c] + (mv ? dx : 0)), ez = z - (g_pe.oz[c] + (mv ? dz : 0));
                g_pe.fx[c] -= ex; g_pe.fz[c] -= ez; if (ex * ex + ez * ez > worst) worst = ex * ex + ez * ez; if (c == g_pe.nc - 1) endErr = sqrt(ex * ex + ez * ez); c++; } }
        if (fabs(S + g_c.piece[g_pe.kn].halfA.curve - g_pe.hEnd * CE_L) > 0.6) endErr = 1e9;
        if (0) LOG("fit %d: worst %.0f end %.0f (heading %.1f)", it, sqrt(worst), endErr, S + g_c.piece[g_pe.kn].halfA.curve - g_pe.hEnd * CE_L);
        if (worst < 3 * 3) break; }
    if (!g_pe.half) { double x, z; PlanClose(dx, dz); PlanAt(g_pe.nc - 1, &x, &z); endErr = sqrt((x - g_pe.ox[g_pe.nc - 1]) * (x - g_pe.ox[g_pe.nc - 1]) + (z - g_pe.oz[g_pe.nc - 1]) * (z - g_pe.oz[g_pe.nc - 1]));
        {   double S = g_pe.kp > 0 ? g_pe.f0[g_pe.kp - 1].heading * CE_L : 0; int k; for (k = g_pe.kp; k <= g_pe.kn; k++) S += g_c.piece[k].halfA.curve;
            if (fabs(S - g_pe.hEnd * CE_L) > 0.6) endErr = 1e9; } }
    return endErr; }
static void PlanEditApply(double dx, double dz)   /* the drag: the moved point(s) where they are dropped, the points either side where they were (only the stretches
                                                     between them bend: the rest of the course stays as it is); out of reach (the pieces' length, or the game's limit
                                                     on a piece's bend - a hairpin): as far towards it as the road gets with the next point kept */
{   int it;
    if (!g_pe.on) return;
    if (g_pe.st) { int alt, best = -1; double bs = 1e30, bux = dx, buz = dz;   /* (each stretch's pieces rounded either way: the one that lands) */
        /* (whole pieces each side: the moved point slides a little along the road (its direction d) and the next point - the rest of the course after it, its shape and
           direction kept - along its own, so each stretch's natural curve is exactly its pieces long.  With the next point held where it was a straight course took no move
           at all: the stretches' pieces fill the straight line between the points exactly, any bend makes it longer - a whole piece more to lose, sharper than the game's
           road turns - user, 2026-11-19 "when i push enter nothing happens and it reverts") */
        double p0x = g_pe.ox[0], p0z = g_pe.oz[0], p2x = g_pe.ox[2], p2z = g_pe.oz[2], tx = g_pe.ox[1] + dx, tz = g_pe.oz[1] + dz, h0 = g_pe.f0[g_pe.kp].heading;
        double a0x = sin(h0), a0z = cos(h0), ux2 = sin(g_pe.hEnd), uz2 = cos(g_pe.hEnd), ddx = g_pe.dirOn ? g_pe.dirX : p2x - p0x, ddz = g_pe.dirOn ? g_pe.dirZ : p2z - p0z, l, btx = tx, btz = tz, bpx = p2x, bpz = p2z;
        int bn1 = 0, bn2 = 0;
        l = sqrt(ddx * ddx + ddz * ddz); if (l > 0) { ddx /= l; ddz /= l; } else { ddx = a0x; ddz = a0z; }
        for (alt = 0; alt < 9; alt++) { double x, z, e, pe, qx, qz, rx, rz, lo, hi, f1, f2; int n1, n2, it2;
            f1 = PlanNatLen(p0x, p0z, a0x, a0z, tx, tz, ddx, ddz) / CE_L; n1 = (int)floor(f1 + 0.5) + (alt % 3 == 1 ? 1 : alt % 3 == 2 ? -1 : 0); if (n1 < 2) continue;
            lo = -0.7 * CE_L; hi = 0.7 * CE_L;   /* (the point along d: its stretch n1 pieces long) */
            for (it2 = 0; it2 < 40; it2++) { double md = (lo + hi) * 0.5; if (PlanNatLen(p0x, p0z, a0x, a0z, tx + ddx * md, tz + ddz * md, ddx, ddz) < n1 * CE_L) lo = md; else hi = md; }
            qx = tx + ddx * (lo + hi) * 0.5; qz = tz + ddz * (lo + hi) * 0.5;
            f2 = PlanNatLen(qx, qz, ddx, ddz, p2x, p2z, ux2, uz2) / CE_L; n2 = (int)floor(f2 + 0.5) + (alt / 3 == 1 ? 1 : alt / 3 == 2 ? -1 : 0); if (n2 < 2) continue;
            lo = -0.7 * CE_L; hi = 0.7 * CE_L;   /* (the next point along its direction: the stretch after n2 pieces long) */
            for (it2 = 0; it2 < 40; it2++) { double md = (lo + hi) * 0.5; if (PlanNatLen(qx, qz, ddx, ddz, p2x + ux2 * md, p2z + uz2 * md, ux2, uz2) < n2 * CE_L) lo = md; else hi = md; }
            rx = p2x + ux2 * (lo + hi) * 0.5; rz = p2z + uz2 * (lo + hi) * 0.5;
            g_pe.ox[2] = rx; g_pe.oz[2] = rz; g_psN1 = n1; g_psN2 = n2;
            PlanStretch(qx - g_pe.ox[1], qz - g_pe.oz[1], 0); e = PlanFit(qx - g_pe.ox[1], qz - g_pe.oz[1]); g_psN1 = g_psN2 = 0;
            PlanAt(1, &x, &z); pe = sqrt((x - tx) * (x - tx) + (z - tz) * (z - tz));
            if (getenv("CE_BENDLOG")) LOG("alt %d: pieces %d + %d: next point off %.0f (slid %.0f), the point off %.0f (slid %.0f)", alt, n1, n2, e, sqrt((rx - p2x) * (rx - p2x) + (rz - p2z) * (rz - p2z)), pe, sqrt((qx - tx) * (qx - tx) + (qz - tz) * (qz - tz)));
            if (e < 1e8 && pe + 0.25 * e < bs) { bs = pe + 0.25 * e; best = alt; btx = qx; btz = qz; bpx = rx; bpz = rz; bn1 = n1; bn2 = n2; }   /* (its heading kept: the next point and the
                                                    course after it may move along - nearest the drop, the least moved) */
            if (e <= 6 && pe <= 3) break; }
        g_pe.reach = 1;
        if (best >= 0) { if (alt != best) { g_pe.ox[2] = bpx; g_pe.oz[2] = bpz; g_psN1 = bn1; g_psN2 = bn2; PlanStretch(btx - g_pe.ox[1], btz - g_pe.oz[1], 0); PlanFit(btx - g_pe.ox[1], btz - g_pe.oz[1]); g_psN1 = g_psN2 = 0; }
            if (bs > 0.6 * CE_L) g_pe.reach = 0; g_pe.ox[2] = p2x; g_pe.oz[2] = p2z; }
        else { g_pe.ox[2] = p2x; g_pe.oz[2] = p2z; double lo = 0, hi = 1;
            for (it = 0; it < 7; it++) { double md = (lo + hi) * 0.5; PlanStretch(dx * md, dz * md, 0); if (PlanFit(dx * md, dz * md) <= 6) lo = md; else hi = md; }
            PlanStretch(dx * lo, dz * lo, 0); g_pe.reach = 0;
            if (PlanFit(dx * lo, dz * lo) > 6) {   /* (not even a little: the course as it was) */
                RoadPiece *pc = (RoadPiece *)malloc(sizeof(RoadPiece) * g_pe.bn); int *sr = (int *)malloc(sizeof(int) * g_pe.bn);
                if (pc && sr) { memcpy(pc, g_pe.bp, sizeof(RoadPiece) * g_pe.bn); memcpy(sr, g_pe.bs, sizeof(int) * g_pe.bn); CourseSet(g_pe.bn, pc, sr);
                    g_pe.kn = g_pe.ck[2] = g_pe.bkn; g_pe.ck[1] = g_pe.v0; memcpy(g_pv, g_pe.bpv, sizeof(int) * g_pe.nbpv); g_npv = g_pe.nbpv; } else { free(pc); free(sr); } } } }
    else { if (!PlanReach(dx, dz)) { double lo = 0, hi = 1; for (it = 0; it < 30; it++) { double md = (lo + hi) * 0.5; if (PlanReach(dx * md, dz * md)) lo = md; else hi = md; }
            dx *= lo; dz *= lo; g_pe.reach = 0; } else g_pe.reach = 1;
        PlanFit(dx, dz); }
    g_pe.moved = 1; g_dirty = 1; Redraw(); }
static void ViewerStart(void);
static int g_peBatch;   /* 1: moves being applied (the game renderer loaded again once, after them - 2) */
static void PlanEditEnd(void)
{   if (!g_pe.on) return;
    if (g_pe.u) UndoEnd(g_pe.u);
    free(g_pe.c0); free(g_pe.f0); free(g_pe.ss0); free(g_pe.sx0); free(g_pe.bp); free(g_pe.bs); free(g_pe.bpv); free(g_pe.th);
    if (g_pe.st) { int d = g_c.n - g_pe.bn;
        if (g_pe.moved) { PropsFill(); Status("Plan: point moved%s - the stretches either side %d piece%s %s (now %d and %d), the rest of the course as it was (Ctrl+Z: undo)",
            g_pe.reach ? "" : " as far as it goes (a sharper turn than the game's roads can take)", d < 0 ? -d : d, d == 1 || d == -1 ? "" : "s", d >= 0 ? "longer" : "shorter", g_pe.ck[1] - g_pe.kp, g_pe.kn - g_pe.ck[1]); }
        if (g_pe.moved && d && g_vwProc) { if (g_peBatch) g_peBatch = 2; else ViewerStart(); }   /* (the game's renderer: its course has other pieces now - loaded again) */
        memset(&g_pe, 0, sizeof g_pe); return; }
    if (g_pe.nc == 3 && g_pe.ck[1] != g_pe.v0) { PlanRemove(g_pe.v0); PlanAdd(g_pe.ck[1]); }   /* (the point slid along the road: it is the piece it landed on now) */
    if (g_pe.moved) { PropsFill(); Status("Plan: pieces %d..%d bent, the rest of the course as it was (Ctrl+Z: undo)%s", g_pe.kp, g_pe.kn, !g_pe.reach ? " - as far as the road between the points reaches: "
        "the course has a fixed number of pieces, so the road between two points cannot get longer (to go further: zoom out, the points are further apart)" : ""); }
    memset(&g_pe, 0, sizeof g_pe); }

/* the moves waiting: each between its points kp, kn - narrowed by its neighbouring moves (two next to each other: the one's kn is the other's point) */
static int PlanMoveAt(int k, int half) { int i; for (i = 0; i < g_nmv; i++) if (g_mv[i].k == k && g_mv[i].half == half) return i; return -1; }
static void PlanMovesCheck(void) { if (g_nmv && g_mvN != g_c.n) { g_nmv = 0; Status("Plan: the moves waiting were dropped (the course changed)"); } }
static void PlanMovesSort(void) { int i, j; for (i = 1; i < g_nmv; i++) for (j = i; j > 0 && g_mv[j - 1].k > g_mv[j].k; j--) { PlanMove x = g_mv[j]; g_mv[j] = g_mv[j - 1]; g_mv[j - 1] = x; } }
static void PlanMoveRanges(int *kp, int *kn)   /* (sorted) each move's points either side as they will be applied (first to last) */
{   int i, j;
    for (i = 0; i < g_nmv; i++) { kp[i] = g_mv[i].kp; kn[i] = g_mv[i].kn; }
    for (i = 0; i < g_nmv; i++) { for (j = i + 1; j < g_nmv && g_mv[j].half != g_mv[i].half; j++) ;
        if (j < g_nmv) { if (kn[i] > g_mv[j].k) kn[i] = g_mv[j].k; if (kp[j] < g_mv[i].k) kp[j] = g_mv[i].k; if (kp[j] < kn[i]) { kn[i] = g_mv[j].k; kp[j] = g_mv[i].k; } } }
    for (i = 0; i < g_nmv; i++) if (!g_mv[i].half) PlanStretchRange(g_mv[i].k, &kp[i], &kn[i]); }
static int PlanSpan(HDC dc, const PlanXf *t, double p0x, double p0z, double a0x, double a0z, double p1x, double p1z, double a1x, double a1z, int bad, HPEN ok, HPEN red, double *len)
{   /* a Hermite span (directions a0, a1) drawn: red where it turns sharper than a piece can (bad: all of it); the red samples - its tangents half the chord, the curve
       Enter builds (PlanNatLen: drawn with whole-chord tangents, rounder, a move shown green went red when applied - user, 2026-11-19 "when i make more drastic changes ... it reverts") */
    double ch = sqrt((p1x - p0x) * (p1x - p0x) + (p1z - p0z) * (p1z - p0z)), kmax = CE_MAXCURVE / (CE_L * CE_L), px = p0x, pz = p0z, ph = 0, pl = 0; int q, nr = 0; POINT pt;
    if (dc) MoveToEx(dc, (int)PX2(t, p0x), (int)PZ2(t, p0z), &pt);   /* (dc NULL: only counted - PlanCanGo) */
    for (q = 1; q <= 96; q++) { double u = q / 96.0, u2 = u * u, u3 = u2 * u, h00 = 2 * u3 - 3 * u2 + 1, h10 = u3 - 2 * u2 + u, h01 = -2 * u3 + 3 * u2, h11 = u3 - u2;
        double x = h00 * p0x + h10 * a0x * 0.5 * ch + h01 * p1x + h11 * a1x * 0.5 * ch, z = h00 * p0z + h10 * a0z * 0.5 * ch + h01 * p1z + h11 * a1z * 0.5 * ch, l = sqrt((x - px) * (x - px) + (z - pz) * (z - pz)), h = atan2(x - px, z - pz), dh = 0;
        if (q > 1) { dh = h - ph; while (dh > 3.14159265358979) dh -= 6.28318530717959; while (dh < -3.14159265358979) dh += 6.28318530717959; }
        if (len) *len += l;
        {   int r = bad > 0 || (!bad && q > 1 && fabs(dh) > kmax * 1.02 * (l + pl) * 0.5);   /* (bad < 0: none red) */ nr += r; if (dc) { SelectObject(dc, r ? red : ok); LineTo(dc, (int)PX2(t, x), (int)PZ2(t, z)); } }
        px = x; pz = z; ph = h; pl = l; }
    return nr; }
typedef struct PlanSeg { double p0x, p0z, a0x, a0z, p2x, p2z, a2x, a2z, dx, dz; int nextMv; } PlanSeg;   /* a move's road: from its point before (p0, direction a0)
                                                                                                       through the drop (direction d) to its point after (p2, a2) */
static void PlanMoveSegs(const int *kp, const int *kn, PlanSeg *sg)   /* (sorted) every move's road through the points as they are now - the moved ones where they
                                                                         were dropped: a moved point's direction from its neighbours' (Catmull-Rom), the other
                                                                         points' as the road has them; nextMv: the move after it is its point after */
{   int i, j;
    for (i = 0; i < g_nmv; i++) { const PlanMove *m = &g_mv[i]; const C3Frame *F = m->half ? g_c.frameB : g_c.frame; PlanSeg *g = &sg[i]; int pj = -1, nj = -1; double l;
        for (j = i - 1; j >= 0 && pj < 0; j--) if (g_mv[j].half == m->half) pj = j;
        for (j = i + 1; j < g_nmv && nj < 0; j++) if (g_mv[j].half == m->half) nj = j;
        if (pj >= 0 && kp[i] == g_mv[pj].k) { g->p0x = g_mv[pj].tx; g->p0z = g_mv[pj].tz; } else { g->p0x = F[kp[i]].x; g->p0z = F[kp[i]].z; }
        g->nextMv = nj >= 0 && kn[i] == g_mv[nj].k;
        if (g->nextMv) { g->p2x = g_mv[nj].tx; g->p2z = g_mv[nj].tz; } else { g->p2x = F[kn[i]].x; g->p2z = F[kn[i]].z; }
        g->a0x = sin(F[kp[i]].heading); g->a0z = cos(F[kp[i]].heading); g->a2x = sin(F[kn[i]].heading); g->a2z = cos(F[kn[i]].heading);
        g->dx = g->p2x - g->p0x; g->dz = g->p2z - g->p0z; l = sqrt(g->dx * g->dx + g->dz * g->dz); if (l > 0) { g->dx /= l; g->dz /= l; } else { g->dx = g->a0x; g->dz = g->a0z; } }
    for (i = 0; i < g_nmv; i++) { for (j = i + 1; j < g_nmv && g_mv[j].half != g_mv[i].half; j++) ;   /* (a moved neighbour: its direction) */
        if (sg[i].nextMv) { sg[i].a2x = sg[j].dx; sg[i].a2z = sg[j].dz; sg[j].a0x = sg[i].dx; sg[j].a0z = sg[i].dz; } } }
/* where the point being dragged can go (user, 2026-11-19: "every curve has red on it when im dragging ... can you show indicators where i can move a vertex"): a grid of
   dots round it, green where the road through it would be in the game's reach (no sharper than a piece can turn, not longer than its pieces) - the spans as PlanMoves */
static int g_pmMode;   /* (below: the plan's mouse) */
static void PlanHeads(double p0x, double p0z, double a0x, double a0z, double p1x, double p1z, double a1x, double a1z, int np, double *th)   /* a stretch's np pieces' headings: equal
                                                                                                                                           lengths along its curve (as PlanSolve lays them) */
{   double ch = sqrt((p1x - p0x) * (p1x - p0x) + (p1z - p0z) * (p1z - p0z)), al[257], ax[257], az[257]; int q, k, ns = 256;
    for (q = 0; q <= ns; q++) { double u = (double)q / ns, u2 = u * u, u3 = u2 * u, h00 = 2 * u3 - 3 * u2 + 1, h10 = u3 - 2 * u2 + u, h01 = -2 * u3 + 3 * u2, h11 = u3 - u2;
        ax[q] = h00 * p0x + h10 * a0x * 0.5 * ch + h01 * p1x + h11 * a1x * 0.5 * ch; az[q] = h00 * p0z + h10 * a0z * 0.5 * ch + h01 * p1z + h11 * a1z * 0.5 * ch;
        al[q] = q ? al[q - 1] + sqrt((ax[q] - ax[q - 1]) * (ax[q] - ax[q - 1]) + (az[q] - az[q - 1]) * (az[q] - az[q - 1])) : 0; }
    for (k = 0; k < np; k++) { double s0 = al[ns] * k / np, s1 = al[ns] * (k + 1) / np; int q0 = 0, q1 = 0;
        while (q0 < ns - 1 && al[q0 + 1] < s0) q0++; while (q1 < ns - 1 && al[q1 + 1] < s1) q1++;
        th[k] = atan2(ax[q1 + 1] - ax[q0], az[q1 + 1] - az[q0]); } }
/* a move's road as Enter builds it (user, 2026-11-19: "when i make more drastic changes all at once it reverts ... the points that are not correct should be highlighted in red"):
   whole pieces each side (its natural curves' lengths), each piece's turn the game's whole number, what is over its limit passed on to the pieces either side (PlanCurves) -
   1 = still over: the move does not go where it is dropped */
static int PlanBad(double p0x, double p0z, double a0x, double a0z, double tx, double tz, double dx, double dz, double p2x, double p2z, double a2x, double a2z)
{   int n1 = (int)floor(PlanNatLen(p0x, p0z, a0x, a0z, tx, tz, dx, dz) / CE_L + 0.5), n2 = (int)floor(PlanNatLen(tx, tz, dx, dz, p2x, p2z, a2x, a2z) / CE_L + 0.5), n, k, i, pass, over = 1, cv[402];
    double th[401], S, prev;
    if (n1 < 2) n1 = 2; if (n2 < 2) n2 = 2; if (n1 + n2 > 400) return 1; n = n1 + n2;
    PlanHeads(p0x, p0z, a0x, a0z, tx, tz, dx, dz, n1, th); PlanHeads(tx, tz, dx, dz, p2x, p2z, a2x, a2z, n2, th + n1); th[n] = atan2(a2x, a2z);
    prev = atan2(a0x, a0z); S = prev * CE_L;
    for (k = 0; k <= n; k++) { double h = th[k]; while (h - prev > 3.14159265358979) h -= 6.28318530717959; while (h - prev < -3.14159265358979) h += 6.28318530717959; prev = h;
        cv[k] = (int)floor(h * CE_L - S + 0.5); S += cv[k]; }
    for (pass = 0; pass < 400 && over; pass++) { over = 0;
        for (i = 0; i <= n; i++) { int e = cv[i] > CE_MAXCURVE ? cv[i] - CE_MAXCURVE : cv[i] < -CE_MAXCURVE ? cv[i] + CE_MAXCURVE : 0, l = i > 0, r = i < n;
            if (!e) continue; over = 1; cv[i] -= e;
            if (l && r) { cv[i - 1] += e / 2; cv[i + 1] += e - e / 2; } else if (l) cv[i - 1] += e; else cv[i + 1] += e; } }
    return over; }
static void PlanCanGo(HDC dc, const PlanXf *t, const PlanMove *m, const PlanSeg *g, int a, int b)
{   int st = !m->half && b - a >= 2 && m->k - a >= 2 && b - m->k >= 2 && a >= g_c.start, ix, iy; double stp = 10.0 / t->sc; HBRUSH gb = CreateSolidBrush(RGB(60, 255, 110)); HPEN np = (HPEN)GetStockObject(NULL_PEN);
    HGDIOBJ ob = SelectObject(dc, gb), op = SelectObject(dc, np);
    const C3Frame *Fm = m->half ? g_c.frameB : g_c.frame; double rxm = cos(Fm[m->k].heading), rzm = -sin(Fm[m->k].heading);
    for (iy = 0; iy <= 0; iy++) for (ix = -80; ix <= 80; ix++) { double x = Fm[m->k].x + rxm * ix * stp * 0.5, z = Fm[m->k].z + rzm * ix * stp * 0.5,   /* (across the road only: the drag's line) */ l1 = 0, l2 = 0, c1x = x - g->p0x, c1z = z - g->p0z, dx = g->p2x - g->p0x, dz = g->p2z - g->p0z, l = sqrt(dx * dx + dz * dz);
        if (l > 0) { dx /= l; dz /= l; } else { dx = g->a0x; dz = g->a0z; } (void)c1x; (void)c1z;
        PlanSpan(NULL, t, g->p0x, g->p0z, g->a0x, g->a0z, x, z, dx, dz, -1, NULL, NULL, &l1); PlanSpan(NULL, t, x, z, dx, dz, g->p2x, g->p2z, g->a2x, g->a2z, -1, NULL, NULL, &l2);
        if (PlanBad(g->p0x, g->p0z, g->a0x, g->a0z, x, z, dx, dz, g->p2x, g->p2z, g->a2x, g->a2z)) continue;   /* (as Enter builds it) */
        if (!st && l1 + l2 > (b - a) * CE_L) continue;
        {   int sx = (int)PX2(t, x), sy = (int)PZ2(t, z); Ellipse(dc, sx - 2, sy - 2, sx + 3, sy + 3); } }
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(gb); }
static int PlanMoveBadAt(int k, int half)   /* 1 = the move of point k (on A / B) makes a road sharper than the game's (PlanBad, its neighbours where they are dropped) */
{   int i, *kp, *kn, bad = 0; PlanSeg *sg;
    PlanMovesSort(); kp = (int *)malloc(sizeof(int) * g_nmv * 2); sg = (PlanSeg *)malloc(sizeof(PlanSeg) * g_nmv);
    if (!kp || !sg) { free(kp); free(sg); return 0; }
    kn = kp + g_nmv; PlanMoveRanges(kp, kn); PlanMoveSegs(kp, kn, sg);
    for (i = 0; i < g_nmv; i++) if (g_mv[i].k == k && g_mv[i].half == half) { const PlanSeg *g = &sg[i]; bad = PlanBad(g->p0x, g->p0z, g->a0x, g->a0z, g_mv[i].tx, g_mv[i].tz, g->dx, g->dz, g->p2x, g->p2z, g->a2x, g->a2z); }
    free(kp); free(sg); return bad; }
static void PlanMoves(HDC dc, const PlanXf *t)   /* the moves waiting: the road they make through the points where they were dropped */
{   int i, *kp, *kn; PlanSeg *sg; HPEN ok, red, old, pw; HBRUSH bm, bbad;
    PlanMovesCheck(); if (!g_nmv) return;
    PlanMovesSort(); kp = (int *)malloc(sizeof(int) * g_nmv * 2); sg = (PlanSeg *)malloc(sizeof(PlanSeg) * g_nmv);
    if (!kp || !sg) { free(kp); free(sg); return; }
    kn = kp + g_nmv; PlanMoveRanges(kp, kn); PlanMoveSegs(kp, kn, sg);
    ok = CreatePen(PS_SOLID, 3, RGB(80, 230, 120)); red = CreatePen(PS_SOLID, 4, RGB(255, 50, 50)); pw = CreatePen(PS_DOT, 1, RGB(160, 160, 160)); bm = CreateSolidBrush(RGB(255, 170, 40)); bbad = CreateSolidBrush(RGB(255, 40, 40));
    old = (HPEN)SelectObject(dc, ok);
    for (i = 0; i < g_nmv; i++) { const PlanMove *m = &g_mv[i]; const PlanSeg *g = &sg[i]; const C3Frame *F = m->half ? g_c.frameB : g_c.frame; int a = kp[i], b = kn[i], bad = 0; POINT pt;
        if (g_pmMode == 2 && m->k == g_pvSel && m->half == g_pvSelH) PlanCanGo(dc, t, m, g, a, b);   /* (being dragged: where it can go) */
        SelectObject(dc, pw); MoveToEx(dc, (int)PX2(t, F[m->k].x), (int)PZ2(t, F[m->k].z), &pt); LineTo(dc, (int)PX2(t, m->tx), (int)PZ2(t, m->tz));   /* (from where it was) */
        {   int st = !m->half && b - a >= 2 && m->k - a >= 2 && b - m->k >= 2 && a >= g_c.start;   /* (road A with room: pieces put in / taken out - else the stretch is as long as its pieces) */
            double l1 = 0, l2, c2 = sqrt((g->p2x - m->tx) * (g->p2x - m->tx) + (g->p2z - m->tz) * (g->p2z - m->tz));
            bad = PlanBad(g->p0x, g->p0z, g->a0x, g->a0z, m->tx, m->tz, g->dx, g->dz, g->p2x, g->p2z, g->a2x, g->a2z);   /* (its road red all along when Enter could not build it) */
            PlanSpan(dc, t, g->p0x, g->p0z, g->a0x, g->a0z, m->tx, m->tz, g->dx, g->dz, bad ? 1 : -1, ok, red, &l1);
            if (!g->nextMv) PlanSpan(dc, t, m->tx, m->tz, g->dx, g->dz, g->p2x, g->p2z, g->a2x, g->a2z, bad ? 1 : -1, ok, red, NULL);   /* (else the next move draws it) */
            l2 = HermLen(m->tx, m->tz, g->p2x, g->p2z, g->dx * 0.5 * c2, g->dz * 0.5 * c2, g->a2x * 0.5 * c2, g->a2z * 0.5 * c2);
            if (!st && l1 + l2 > (b - a) * CE_L) { PlanSpan(dc, t, g->p0x, g->p0z, g->a0x, g->a0z, m->tx, m->tz, g->dx, g->dz, 1, ok, red, NULL); bad = 1; } }   /* (too long for its pieces: red) */
        SelectObject(dc, GetStockObject(BLACK_PEN)); SelectObject(dc, bad ? bbad : bm);   /* (a point whose road turns sharper than the game's can: red - Enter would not take it all: user, 2026-11-19
                                                                                               "the points that are not correct should be highlighted in red") */
        {   int x = (int)PX2(t, m->tx), y = (int)PZ2(t, m->tz); Rectangle(dc, x - 5, y - 5, x + 6, y + 6); } }
    SelectObject(dc, old); DeleteObject(ok); DeleteObject(red); DeleteObject(pw); DeleteObject(bm); DeleteObject(bbad); free(kp); free(sg); }
static void PlanChoose(int v, int half);
static void PlanMovesApply(void)   /* Enter: the moves waiting applied, first to last (each one undo step), each through its drop in the direction the plan shows
                                     (PlanMoveSegs: from its neighbours where they were dropped) - so the next move starts from it as drawn */
{   int i, j, *kp, *kn, done = 0, shortN = 0, fail = 0, sel = g_pvSel, selH = g_pvSelH, selI; HCURSOR c; PlanSeg *sg;
    PlanMovesCheck(); if (!g_nmv) { Status("Plan: no moves waiting (drag a point, then Enter)"); return; }
    PlanMovesSort(); kp = (int *)malloc(sizeof(int) * g_nmv * 2); sg = (PlanSeg *)malloc(sizeof(PlanSeg) * g_nmv); if (!kp || !sg) { free(kp); free(sg); return; }
    kn = kp + g_nmv; PlanMoveRanges(kp, kn); PlanMoveSegs(kp, kn, sg); selI = PlanMoveAt(sel, selH);
    c = SetCursor(LoadCursor(NULL, IDC_WAIT)); g_peBatch = 1;
    for (i = 0; i < g_nmv; i++) { PlanMove m = g_mv[i]; const C3Frame *F = m.half ? g_c.frameB : g_c.frame; int n0 = g_c.n, nk, okn, nkn, d, st;
        if (m.k <= 0 || m.k >= g_c.n || (m.half && !g_c.frameB)) { fail++; continue; }
        PlanEditBegin(kp[i], kn[i], &m.k, 1, m.half); if (!g_pe.on) { fail++; continue; }
        g_pe.dirOn = 1; g_pe.dirX = sg[i].dx; g_pe.dirZ = sg[i].dz;
        PlanEditApply(m.tx - F[m.k].x, m.tz - F[m.k].z);
        nk = g_pe.nc >= 3 ? g_pe.ck[1] : m.k; okn = g_pe.st ? g_pe.bkn : g_pe.kn; nkn = g_pe.kn; shortN += !g_pe.reach; st = g_pe.st; PlanEditEnd(); done++; d = g_c.n - n0; F = m.half ? g_c.frameB : g_c.frame;
        LOG("plan move %d: point %d (%d..%d, st %d) -> piece %d, %+d pieces, off by %.0f", i, m.k, kp[i], kn[i], st, nk, d, sqrt((F[nk].x - m.tx) * (F[nk].x - m.tx) + (F[nk].z - m.tz) * (F[nk].z - m.tz)));
        if (i == selI) sel = nk; else if (sel >= 0 && selI < 0) sel = sel == m.k ? nk : sel >= okn ? sel + d : sel > m.k ? nk + (sel - m.k) * (nkn - nk) / (okn - m.k) : sel;   /* (the chosen point: where it is now) */
        for (j = i + 1; j < g_nmv; j++) { int *x[3] = { &g_mv[j].k, &kp[j], &kn[j] }, q;   /* (the moves after it: their pieces where they are now) */
            for (q = 0; q < 3; q++) { int v = *x[q]; *x[q] = v == m.k ? nk : v >= okn ? v + d : v > m.k ? nk + (v - m.k) * (nkn - nk) / (okn - m.k) : v; } } }
    if (g_peBatch == 2 && g_vwProc) ViewerStart();
    g_peBatch = 0; g_nmv = 0; free(kp); free(sg); SetCursor(c);
    PropsFill(); PlanChoose(sel < g_c.n ? sel : -1, selH);
    Status("Plan: %d move%s applied%s%s (Ctrl+Z: undo, one move at a time)", done, done == 1 ? "" : "s", shortN ? " - some as far as they go (red: sharper than the game's road can turn)" : "", fail ? " - some could not be applied" : ""); }

/* building a course point by point (user, 2026-11-19: "with a new course, just draw the start vertex point and whatever happens before it. i want to be able to add new
   vertex points and change them as i go along"): New track shows the road to the start only (g_pEnd); Shift+click on the plan lays the road on towards the click, a piece
   at a time (each the game's length, CE_L), each turning at most CE_MAXCURVE (4.4 degrees), and puts a point where it ends */
static int PlanBuildEnd(void)   /* where Shift+click lays the road on from: the end the plan shows - past a fork made beyond the road's end, from its join (user, 2026-11-23:
                                   "i cant seem to add any nodes past this point ... after the join") */
{   int e = PlanLast(); while (e < g_c.n && g_c.piece[e].layout == 2) e++; return e; }
static void PlanExtend(double tx, double tz)
{   int e = g_pEnd, k, m = 0, *cv; double x, z, S, d0 = 1e30, dist = 1e30, dist0; Undo *u;
    if (e >= 0 && e < g_c.n) e = PlanBuildEnd();
    if (e < 1 || e >= g_c.n - 4) { Status("Plan: no road left to lay on (the course's pieces are all used)"); return; }
    if (g_nmv) { Status("Plan: apply the moves waiting first (Enter), then Shift+click to lay the road on"); return; }
    if (!(cv = (int *)malloc(sizeof(int) * 3001))) return;
    S = g_c.frame[e - 1].heading * CE_L; x = g_c.frame[e].x; z = g_c.frame[e].z;   /* (laid as C3_Frames: each piece turns by its curve, then runs CE_L) */
    dist0 = sqrt((tx - x) * (tx - x) + (tz - z) * (tz - z));
    for (k = e; k < g_c.n - 3 && m < 3000; k++) { double dx = tx - x, dz = tz - z, want, dh; int c;   /* (worked out first, nothing changed yet) */
        dist = sqrt(dx * dx + dz * dz);
        if (dist < CE_L * 0.5 || dist > d0 + 1) break;   /* (there - or it has gone past: the turn too sharp to reach it, the road as near as it got) */
        if (g_c.piece[k].layout == 2) break;   /* (a split road: not laid over) */
        d0 = dist; want = atan2(dx, dz); dh = want - S / CE_L;
        while (dh > 3.14159265358979) dh -= 6.28318530717959; while (dh < -3.14159265358979) dh += 6.28318530717959;
        c = (int)floor(dh * CE_L + 0.5); if (c > CE_MAXCURVE) c = CE_MAXCURVE; if (c < -CE_MAXCURVE) c = -CE_MAXCURVE;
        cv[m++] = c; S += c; x += CE_L * sin(S / CE_L); z += CE_L * cos(S / CE_L); }
    dist = sqrt((tx - x) * (tx - x) + (tz - z) * (tz - z));
    if (!m || (dist > CE_L * 2 && dist > dist0 * 0.5)) {   /* (it could not get there - behind the road's end, or a turn too sharp: nothing laid, no point made - user, 2026-11-20 "When it cant
                                                               calculate the SHIFT Click point to extend the course it just makes another vertex point") */
        free(cv); Status("Plan: the road cannot get there from its end (behind it, or a sharper turn than 4.4 degrees a piece) - Shift+click further ahead"); return; }
    u = UndoBeginWhole();
    for (k = 0; k < m; k++) { RoadSection *s = &g_c.piece[e + k].halfA; s->curve = cv[k]; Derive(s, 0xb8); g_c.piece[e + k].halfB = *s; }
    for (k = e + m; k < g_c.n && k < e + m + 400; k++) if (g_c.piece[k].layout != 2 && g_c.piece[k].halfA.curve) { g_c.piece[k].halfA.curve = 0; Derive(&g_c.piece[k].halfA, 0xb8); g_c.piece[k].halfB = g_c.piece[k].halfA; }   /* (on from it: straight) */
    free(cv);
    g_pEnd = e + m; UndoEnd(u); g_dirty = 1; Redraw(); PropsFill(); PlanChoose(g_pEnd, 0);   /* (no point added: the plan's points are evenly spaced, its end one of them) */
    Status("Plan: the road laid on %d pieces to piece %d (each turning at most 4.4 degrees, as the original tracks' sharpest) - Shift+click: on again, drag a point: move it, right-click a point: start / finishes", m, g_pEnd); }
/* the course set again from pc / sr (n pieces) with the extras xs kept by index - one undo step (UndoBeginWhole before) */
static void PlanCourseSet(int n, RoadPiece *pc, int *sr, const RrcExtra *xs)
{   CourseSet(n, pc, sr); if (xs && g_ra.ext && g_ra.next == n) memcpy(g_ra.ext, xs, sizeof(RrcExtra) * n); }
static int PlanSrcOk(const int *sr, int n)   /* 1 = the originals sr[0..n-1] (in order) leave no block of the course data without a piece (PlanFillSrc) */
{   int i, q; if (!g_pcur0) return 1;
    for (i = 1; i < n; i++) { int nb = 0; if (sr[i] < sr[i - 1]) return 0; for (q = sr[i - 1] + 1; q <= sr[i] && q < g_n0; q++) if (g_pcur0[q][0] != g_pcur0[q - 1][0]) nb++; if (nb > 1) return 0; }
    return 1; }
/* pieces a..b given originals sa..sb (in order): every block of the course data (road\course_edit.c: a block left without a piece - the game races the course without the
   edits) has a piece, its first original; the rest spread evenly between.  0 = too few pieces for the blocks */
static int PlanFillSrc(int *sr, int a, int sa, int b, int sb)
{   int P = b - a, m = 0, j, q, *rv, *rp, ok = 1;
    if (P <= 0) { sr[a] = sa; return sa == sb || P == 0; }
    rv = (int *)malloc(sizeof(int) * (sb - sa + 2)); rp = (int *)malloc(sizeof(int) * (sb - sa + 2)); if (!rv || !rp) { free(rv); free(rp); return 0; }
    rv[m++] = sa; for (q = sa + 1; q < sb; q++) if (g_pcur0 && g_pcur0[q][0] != g_pcur0[q - 1][0]) rv[m++] = q; rv[m++] = sb;   /* (the blocks' first originals between) */
    if (m - 1 > P) ok = 0;
    for (j = 0; j < m && ok; j++) rp[j] = j == 0 ? a : j == m - 1 ? b : a + (int)floor((double)(rv[j] - sa) * P / (sb - sa > 0 ? sb - sa : 1) + 0.5);
    for (j = 1; j < m - 1 && ok; j++) if (rp[j] <= rp[j - 1]) rp[j] = rp[j - 1] + 1;
    for (j = m - 2; j > 0 && ok; j--) if (rp[j] >= rp[j + 1]) rp[j] = rp[j + 1] - 1;
    for (j = 1; j < m && ok; j++) ok = rp[j] > rp[j - 1] || (j == m - 1 && rp[j] == rp[j - 1] && rv[j] == rv[j - 1]);
    for (j = 0; j + 1 < m && ok; j++) for (q = rp[j]; q <= rp[j + 1]; q++) sr[q] = rv[j] + (int)((__int64)(q - rp[j]) * (rv[j + 1] - rv[j]) / (rp[j + 1] - rp[j] > 0 ? rp[j + 1] - rp[j] : 1));
    for (j = 0; j < m && ok; j++) sr[rp[j]] = rv[j];
    free(rv); free(rp); return ok; }
/* a level's finish at piece k (user, 2026-11-19: "in plan mode i need to be able to set level 1,2,3,4,5 & start"): the game finds a level's finish on the original piece it
   was on (road\course_edit.c MapFinishes), so the pieces are given other originals (g_src: still in order, the split roads' as they were - the game takes no change in them),
   that one at k; its finish marker (kindArg 7, the level) moved there */
#define CE_FORKBLK 16
static int g_finFreeForks;   /* (FinishesAtMarkers: a course from another track - its forks lie where that track's finishes let them) */
static int PlanFinishAt(int lv, int k)
{   int n = g_c.n, na = 0, i, j, *ai, *as, *sr, ok = 1; RoadPiece *pc; RrcExtra *xs; Undo *u; char *ff = NULL;
    if (lv < 1 || lv > 5 || g_lvFin0[lv - 1] < 0) { Status("Plan: this track has no level %d finish", lv); return 0; }
    if (k <= g_c.start) { Status("Plan: a finish has to come after the start"); return 0; }
    for (i = 0; i < 5; i++) { int f = i == lv - 1 ? k : g_lvFin[i]; if (f < 0 || g_lvFin0[i] < 0) continue;
        for (j = 0; j < 5; j++) { int g = j == lv - 1 ? k : g_lvFin[j]; if (j == i || g < 0 || g_lvFin0[j] < 0) continue;
            if ((g_lvFin0[i] < g_lvFin0[j]) != (f < g)) { Status("Plan: level %d's finish has to come %s level %d's", i + 1, g_lvFin0[i] < g_lvFin0[j] ? "before" : "after", j + 1); return 0; } } }
    ai = (int *)malloc(sizeof(int) * (n + 16)); as = (int *)malloc(sizeof(int) * (n + 16)); sr = (int *)malloc(sizeof(int) * n);
    if (!ai || !as || !sr) { free(ai); free(as); free(sr); return 0; }
    if (g_finFreeForks && (ff = (char *)calloc(n + 1, 1)) != NULL) { int a = -1, l, q;   /* (the forks made here whose originals a finish's place bars - on the wrong side of its original: freed) */
        for (i = 0; i <= n; i++) { int fk = i < n && PlanNewFork(i); if (fk && a < 0) a = i;
            if (!fk && a >= 0) { int bad = 0; for (q = a - 2 > 0 ? a - 2 : 0; q < i + 2 && q < n; q++) for (l = 0; l < 5; l++) { int f = l == lv - 1 ? k : g_lvFin[l];
                    if (f > g_c.start && g_lvFin0[l] >= 0 && q != f && (q < f) != (g_src[q] < g_lvFin0[l])) bad = 1; }
                if (bad) for (q = a; q < i; q++) ff[q] = 1; a = -1; } } }
    for (i = 0; i <= g_c.start && i < n; i++) { ai[na] = i; as[na++] = g_src[i]; }   /* (the start and the road before it: as they are) */
    for (i = 0; i < n; i++) if (g_c.piece[i].layout == 2 || (i > 0 && g_c.piece[i - 1].layout == 2) || (i + 1 < n && g_c.piece[i + 1].layout == 2)
                               || (i > 1 && g_c.piece[i - 2].layout == 2) || (i + 2 < n && g_c.piece[i + 2].layout == 2)) {   /* (the split roads and two pieces round them) */
        int own = 0, j2; if (k == i) { Status("Plan: a finish cannot go on a split road (or next to one)"); free(ai); free(as); free(sr); return 0; }
        for (j2 = i - 2; j2 <= i + 2; j2++) if (j2 >= 0 && j2 < n && g_c.piece[j2].layout == 2 && !(ff && ff[j2])) own = 1;   /* (ff: a fork made here that takes other originals - checked below) */
        if (own && i > g_c.start) { ai[na] = i; as[na++] = g_src[i]; } }
    for (i = 0; i < 5; i++) { int f = i == lv - 1 ? k : g_lvFin[i]; if (f > g_c.start && g_lvFin0[i] >= 0) { ai[na] = f; as[na++] = g_lvFin0[i]; } }
    ai[na] = n - 1; as[na++] = g_n0 - 1;
    for (i = 1; i < na; i++) for (j = i; j > 0 && ai[j - 1] > ai[j]; j--) { int t = ai[j]; ai[j] = ai[j - 1]; ai[j - 1] = t; t = as[j]; as[j] = as[j - 1]; as[j - 1] = t; }
    for (i = 1; i < na && ok; i++) ok = as[i] >= as[i - 1] && (ai[i] != ai[i - 1] || as[i] == as[i - 1]) && as[i] - as[i - 1] >= 0;
    if (!ok) { Status("Plan: the finish cannot go there - a split road's pieces between would have to change"); free(ai); free(as); free(sr); return 0; }
    for (i = 0; i + 1 < na && ok; i++) ok = PlanFillSrc(sr, ai[i], as[i], ai[i + 1], as[i + 1]);
    if (!ok) { Status("Plan: the finish cannot go there - too few pieces before it for the course data's blocks it passes (the game needs a piece of each)"); free(ai); free(as); free(sr); return 0; }
    for (i = 0; i < 5; i++) { int f = i == lv - 1 ? k : g_lvFin[i]; if (f > g_c.start && g_lvFin0[i] >= 0) { sr[f] = g_lvFin0[i]; if (f > 0 && sr[f - 1] >= sr[f]) sr[f - 1] = sr[f] - 1; } }   /* (exactly there) */
    for (i = 1; i < n && ok; i++) ok = sr[i] >= sr[i - 1] && sr[i] >= 0 && sr[i] < g_n0;
    if (ok) ok = PlanSrcOk(sr, n);
    if (!ok) { Status("Plan: the finish cannot go there (the pieces between are too few)"); free(ai); free(as); free(sr); return 0; }
    if (g_finFreeForks && g_pcur0) { int a = -1;   /* the forks made here on their new originals: as PlanForkRange asks - CE_FORKBLK course blocks at most, not leaving at a block's
                                                      first piece, on no split piece of the track's own (PlanNewFork tells them by it) */
        for (i = 0; i <= n && ok; i++) { int fk = i < n && PlanNewFork(i); if (fk && g_ext[sr[i]].layout == 2) ok = 0; if (fk && a < 0) a = i;
            if (!fk && a >= 0) { int nb = 1; for (j = a + 1; j < i; j++) if (g_pcur0[sr[j]][0] != g_pcur0[sr[j - 1]][0]) nb++;
                if (nb > CE_FORKBLK || a < 1 || g_pcur0[sr[a - 1]][0] != g_pcur0[sr[a]][0]) ok = 0; a = -1; } }
        if (!ok) { Status("Plan: the finish cannot go there - a fork between would not fit the course's blocks"); free(ai); free(as); free(sr); return 0; } }
    pc = (RoadPiece *)malloc(sizeof(RoadPiece) * n); xs = ExtDup(n);
    if (!pc) { free(ai); free(as); free(sr); free(xs); return 0; }
    memcpy(pc, g_c.piece, sizeof(RoadPiece) * n);
    {   int f0 = g_lvFin[lv - 1], d, first = -1;   /* (its marker(s): from where the finish was to k) */
        RoadSection mk[8]; int off[8], nm = 0;
        for (i = 0; i < n && nm < 8; i++) { RoadSection *s = &pc[i].halfA; if (s->kindArg[0] == 7 && s->kindArg[1] == lv) { if (first < 0) first = i; mk[nm] = *s; off[nm++] = i - first; s->kindArg[0] = 0; s->kindArg[1] = 0; if (pc[i].layout != 2) pc[i].halfB = *s; } }
        (void)f0; (void)d;
        for (i = 0; i < nm; i++) { int q = k + off[i]; if (q >= n) continue; pc[q].halfA.kindArg[0] = 7; pc[q].halfA.kindArg[1] = (char)lv; if (pc[q].layout != 2) pc[q].halfB = pc[q].halfA; } }
    u = UndoBeginWhole(); PlanCourseSet(n, pc, sr, xs); UndoEnd(u); free(xs); free(ai); free(as); free(ff);
    g_dirty = 1; Redraw(); PropsFill();
    Status("Plan: level %d finishes at piece %d now (L%d FINISH) - Ctrl+Z: undo", lv, g_lvFin[lv - 1], lv);
    return 1; }
/* the start at piece k: the game starts every race at the same place in its course (piece g_c.start here), so the road between the start and k is taken out (k after it)
   or road put in before it (k before it: straight pieces at the course's front) - the road from k on is the race */
static int PlanStartAt(int k)
{   int n = g_c.n, s0 = g_c.start, i, nn, d, *sr; RoadPiece *pc; RrcExtra *xs; Undo *u;
    if (k == s0) return 1;
    if (k < 1 || k >= n - 10) { Status("Plan: the start cannot go there"); return 0; }
    for (i = (k < s0 ? k : s0) - 2; i <= (k < s0 ? s0 : k) + 2; i++) if (i >= 0 && i < n && g_c.piece[i].layout == 2) { Status("Plan: the start cannot be moved over a split road"); return 0; }
    d = s0 - k; nn = n + d;   /* (d < 0: -d pieces taken out after the start; d > 0: d put in at the front) */
    pc = (RoadPiece *)malloc(sizeof(RoadPiece) * nn); sr = (int *)malloc(sizeof(int) * nn); xs = (RrcExtra *)calloc(nn, sizeof(RrcExtra));
    if (!pc || !sr || !xs) { free(pc); free(sr); free(xs); return 0; }
    if (d < 0) {   /* the pieces s0 .. k - 1 taken out */
        for (i = 0; i < nn; i++) { int o = i < s0 ? i : i - d; pc[i] = g_c.piece[o]; sr[i] = g_src[o]; if (g_ra.ext && o < g_ra.next) xs[i] = g_ra.ext[o]; }
        if (sr[s0] < g_start0) sr[s0] = g_start0; for (i = s0 + 1; i < nn; i++) if (sr[i] < sr[i - 1]) sr[i] = sr[i - 1]; }
    else {   /* d straight pieces in at the front (copies of the first), the road k .. s0 - 1 after the start now */
        for (i = 0; i < nn; i++) { int o = i < d ? 0 : i - d; pc[i] = g_c.piece[o]; sr[i] = g_src[o]; if (g_ra.ext && o < g_ra.next) xs[i] = g_ra.ext[o];
            if (i < d) { pc[i].halfA.curve = 0; Derive(&pc[i].halfA, 0xb8); if (pc[i].layout != 2) pc[i].halfB = pc[i].halfA; sr[i] = 0; } }
        for (i = s0; i < nn && sr[i] < g_start0; i++) sr[i] = g_start0; }   /* (from the start on: the original's start and after) */
    if (!PlanSrcOk(sr, nn)) { free(pc); free(sr); free(xs); Status("Plan: the start cannot go there - the road taken out would leave a block of the course data without a piece (the game needs one)"); return 0; }
    u = UndoBeginWhole(); PlanCourseSet(nn, pc, sr, xs); UndoEnd(u); free(xs);
    if (g_pEnd >= 0) { g_pEnd += d; if (g_pEnd <= g_c.start) g_pEnd = g_c.start; }
    for (i = 0; i < g_npv; i++) g_pv[i] += d; { int j = 0; for (i = 0; i < g_npv; i++) if (g_pv[i] > 0 && g_pv[i] < g_c.n) g_pv[j++] = g_pv[i]; g_npv = j; }
    g_dirty = 1; Redraw(); PropsFill(); PlanChoose(g_c.start, 0);
    Status("Plan: the race starts at piece %d now (the old piece %d) - %d piece%s %s%s (Ctrl+Z: undo)", g_c.start, k, d < 0 ? -d : d, d == 1 || d == -1 ? "" : "s", d < 0 ? "taken out after the start" : "put in before it",
        g_lvFin[0] >= 0 && g_lvFin[0] <= g_c.start ? " - a finish now lies at the start: set it again (right-click a point)" : "");
    return 1; }
/* a fork (user, 2026-11-20: "forking the road ... place an offshoot off the road and allows the player and ai take it ... the vertex will appear in a different colour so
   then i can start drawing off it. and i should be able to join it back up again later"): right-click a point - "Fork from here" (the point shown magenta: g_forkFrom), then
   on a point further on "Join here": pieces from .. join - 1 become a split road too (layout 2: carriageway B), B a copy of A swinging out to the side and back in its
   middle (PlanForkShape).  B's points (blue) are dragged as any other's.  Saved: RrcPiece.spare[1] bit 0 on its
   pieces, B in their b halves; the game cuts the course blocks it lies in at the race start (road\course_edit.c CeForkSpan: up to CE_FORKBLK of them - user,
   2026-11-20 "go for it": forks across course blocks) - so not from a course block's first piece, not over a split there already or the race's start */
#define CE_SAME 0x51
static int PlanNewFork(int k) { return k >= 0 && k < g_c.n && g_orig && g_c.piece[k].layout == 2 && (g_orig[k].layout != 2 || g_optNoTrackForks); }   /* (the track's own forks out: every split the editor's) */
static void PlanForkFields(void)   /* B's place beside A on the forks made here (splitX / splitSlope, as the game keeps them: course3d.h C3_FramesB) - from the curves; and B's
                                     sprite sets A's (RxAssets.bind: the course had no B there, none bound - nothing could be painted on it; the game's B reads A's tables) */
{   int k; for (k = 0; k < g_c.n; k++) if (PlanNewFork(k)) { RoadPiece *pc = &g_c.piece[k]; int first = !PlanNewFork(k - 1);
        if (g_ra.bind && k < g_ra.npiece) memcpy(g_ra.bind[k][1], g_ra.bind[k][0], sizeof g_ra.bind[k][0]);
        if (g_ra.pcur && k < g_ra.npiece) { g_ra.pcur[k][3] = g_ra.pcur[k][0]; g_ra.pcur[k][4] = g_ra.pcur[k][1]; g_ra.pcur[k][5] = g_ra.pcur[k][2]; }   /* (and its course data's place: A's) */
        pc->splitSlope = (first ? 0 : g_c.piece[k - 1].splitSlope) + pc->halfB.curve - pc->halfA.curve;
        pc->splitX = first ? 0 : g_c.piece[k - 1].splitX + g_c.piece[k - 1].splitSlope; } }
static int PlanBlockRange(int k, int *ks, int *ke)   /* the course block piece k is in: pieces ks .. ke - 1 (the game's own course data: g_pcur0's first word) */
{   unsigned id; if (!g_pcur0 || !g_src || k < 0 || k >= g_c.n || g_src[k] < 0 || g_src[k] >= g_n0) return 0;
    id = g_pcur0[g_src[k]][0]; *ks = k; *ke = k + 1;
    while (*ks > 0 && g_src[*ks - 1] >= 0 && g_pcur0[g_src[*ks - 1]][0] == id) (*ks)--;
    while (*ke < g_c.n && g_src[*ke] >= 0 && g_pcur0[g_src[*ke]][0] == id) (*ke)++;
    return 1; }
/* B's road, as an original fork's (user, 2026-11-21 "look at an existing fork on another map please and copy its characteristics and when it joins"): Pacific
   Highway's second split (pieces 3053..3353, 301 of B) as True 3D builds it - B's direction off A's every 1 % of the way (k_forkDh, tenths of a degree:
   CE_TESTFORKLOG on track 5, analysis\forkshape\orig_t5.csv).  It turns off at once (13 degrees a twentieth of the way on, 49 a tenth), stays on its side
   (7000 .. 27500 units off A beyond the first 15 %), wanders, and comes in at 30 degrees, lined up with A over the last few pieces - at the join.
   Stretched to the fork's length (so a longer fork goes further off, as the originals: Sierra's 630 pieces 54000 units), every piece turning at most
   CE_MAXCURVE with A's own bend, its angles scaled down to keep B's way near A's length (PlanForkShape); the rounding carried on.  Earlier (2026-11-21): B lay on A
   for CE_SAME pieces at each end ("you forked a road and overlapped them which is physically impossible?" - the game copies only the heights there,
   not the bends: road\course_edit.c CeForkSpan) */
static const short k_forkDh[101] = { 0, -1, 5, 42, 92, 135, 184, 261, 365, 452, 492, 491, 486, 453, 423, 409, 431, 448, 441, 415, 394, 397, 408, 402, 351, 226, 87, -44,
    -119, -142, -131, -116, -117, -150, -185, -198, -190, -188, -211, -245, -271, -283, -261, -214, -185, -198, -218, -193, -128, -52, 28, 83, 84, 93, 126, 163, 182, 189,
    199, 222, 269, 325, 378, 384, 307, 131, -69, -275, -459, -568, -607, -593, -574, -552, -519, -440, -337, -218, -99, 33, 115, 130, 109, 61, 5, -46, -96, -167, -249,
    -278, -302, -328, -346, -328, -248, -134, -57, -16, 0, 2, 0 };
#define CE_FORKLONG 0.02   /* B's way at most this much longer than A's (a fifth of a piece on each 10) */
#define CE_FORKOPEN 10     /* the opening (user, 2026-11-23 "with the split why 705 -> 709 there seems to be no difference and no split" / "forks dont need such a
                              large ramp up it should be a few segments before the actual split can occur"): B turns off up to k_forkDh 10 % (its widest angle) over
                              CE_FORKOPENN pieces whatever the fork's length, */
#define CE_FORKOPENN 24    /* only the rest stretched to the fork.  Eased (user, 2026-11-23 "the ai ... hard steer left in the right lane": B's angle 4 degrees at once and ~49 by
                              the 12th piece bent B at curve 25 .. 37 - the game threw everything on it to the inside): its angle eased from A's to k_forkDh 10 % over
                              these pieces (PlanForkDh), curve ~14 at most - it still parts from the first piece */
#define CE_FORKJOINN 24    /* the join: B's angle at k_forkDh 90 % eased to A's over these last pieces (user, 2026-11-23 "when the road joins again some the cars just dart into the right lane too quickly": the table's own last 10 % over 12 pieces turned B back 35 degrees in ~6 - curve 35, everything on B thrown aside; eased, at most ~10 as the fork's own bends - its sideways way all but the table's) */
static double PlanForkPct(int j, int n)   /* piece j of an n piece fork: how far through k_forkDh (percent) */
{   double p = j + 1;
    if (p <= CE_FORKOPENN) return CE_FORKOPEN * p / CE_FORKOPENN;
    if (p > n - CE_FORKJOINN) return 100 - CE_FORKOPEN + CE_FORKOPEN * (p - (n - CE_FORKJOINN)) / CE_FORKJOINN;   /* (the join the fork's mirror - user, 2026-11-23 "the join should be
                                                                                                                        basically the opposite of the fork": k_forkDh's last 10 % (B in at ~30 degrees, lined up) over the
                                                                                                                        last CE_FORKJOINN pieces (eased: PlanForkCurves) - it had been stretched over the last 10 % of the fork) */
    return CE_FORKOPEN + (p - CE_FORKOPENN) * (100 - 2 * CE_FORKOPEN) / (n - CE_FORKOPENN - CE_FORKJOINN); }
static int g_forkFlat; static double g_forkFlatQ = 1;   /* (Flatten B: PlanFlattenAt - the middle one sweep, its shape g_forkFlatQ) */
static double PlanForkDh(double t)   /* B's direction off A at t % through a fork (tenths of a degree, as k_forkDh) */
{   int a; double f, u;
    if (t > 100 - CE_FORKOPEN) { u = (t - (100 - CE_FORKOPEN)) / CE_FORKOPEN; return k_forkDh[100 - CE_FORKOPEN] * (1 - u * u * (3 - 2 * u)); }   /* (the join: eased in - CE_FORKJOINN) */
    if (t <= CE_FORKOPEN) { u = t / CE_FORKOPEN; return k_forkDh[CE_FORKOPEN] * u * u * (3 - 2 * u); }   /* (the turn-off: eased out - CE_FORKOPENN) */
    if (g_forkFlat) { u = pow((t - CE_FORKOPEN) / (100 - 2 * CE_FORKOPEN), g_forkFlatQ); u = u * u * (3 - 2 * u);   /* (flattened: from the turn-off's angle to the join's in one
                                                                   smooth sweep - user, 2026-11-23 "can you flatten b's points please": the original's wander made bends of 9 .. 13 that pushed the bike) */
        return k_forkDh[CE_FORKOPEN] + (k_forkDh[100 - CE_FORKOPEN] - k_forkDh[CE_FORKOPEN]) * u; }
    a = (int)t; if (a > 99) a = 99; f = t - a; return k_forkDh[a] * (1 - f) + k_forkDh[a + 1] * f; }
static void PlanForkFlatFit(int n)   /* g_forkFlatQ for an n piece fork: B's way off A over the fork adds up to nothing (it comes back onto A at the join) */
{   double lo = 0.05, hi = 20; int it, j;
    for (it = 0; it < 60; it++) { double sum = 0; g_forkFlatQ = sqrt(lo * hi); for (j = 0; j < n; j++) sum += PlanForkDh(PlanForkPct(j, n)); if (sum > 0) hi = g_forkFlatQ; else lo = g_forkFlatQ; } }
static double PlanForkCurves(int ks, int ke, double sc, int set)   /* B's curves off A as k_forkDh x sc (set: put them in); returns how much further B goes than A (units) */
{   int n = ke - ks, i, acc = 0; double along = 0;   /* (acc: B's slope off A so far - splitSlope, curve units) */
    for (i = ks; i < ke; i++) { RoadPiece *pc = &g_c.piece[i]; double t = PlanForkPct(i - ks, n), want; int dc, ca = pc->halfA.curve;
        want = sc * PlanForkDh(t) * 0.1 * 3.14159265358979 / 180 * CE_L;   /* (B's slope off A at this piece's end) */   /* (B's slope off A at this piece's end) */
        dc = (int)floor(want - acc + 0.5);
        if (ca + dc > CE_MAXCURVE) dc = CE_MAXCURVE - ca; if (ca + dc < -CE_MAXCURVE) dc = -CE_MAXCURVE - ca;
        acc += dc; along += CE_L * cos(acc / CE_L);
        if (set) { pc->layout = 2; pc->halfB = pc->halfA; if (dc) { pc->halfB.curve += dc; Derive(&pc->halfB, 0xb8); } } }
    return n * CE_L - along; }
/* the lanes divided at a fork, as the originals' (user, 2026-11-21 "if there is 2 lanes per fork ... the lead up to the fork is 4 ... dont try to overlap the roads ...
   put in a divider and triangle cell to handle where they split ... the original game ... dividers and side barriers"; every original split: A keeps the
   road's left lanes - Pacific Highway 1400: -500..250 - and B the right ones beside them, its lane grid from there, 250..750, its frame A's at the fork):
   the split line from the fork's first piece (A the left half of its lanes, the odd one too), the same over the whole fork; the shoulders between the two
   each half the room B has made beside A so far (its bends: splitX), CE_FORKGORE at most (the originals: A's outer edge 250 -> 474, B's 250 -> 26 - their B
   pushed out to make room, True 3D's C3_PushB; this B only parts by its bends: grown faster, the two shoulders lay over each other) - the filler between the
   roads, the ground past them one strip (True 3D: C3_Median) */
#define CE_FORKGORE 224
#define CE_FORKOUT 40   /* the pieces after the join given both roads' lanes (user, 2026-11-21 "This should definitely merge into 4 lanes please and then i can reduce it to 2
                           after the join is finished") */
#define CE_FORKEASE 16  /* then the pieces easing back to the road's own lanes */
/* a fork's road both ways (user, 2026-12-13 "shouldnt the cars direction be respected on the fork left vs right?"): its lanes were the road's divided - A the oncoming
   ones (all left of its lane grid's centre, none our way), B ours - so A's traffic all came at the rider, in both its lanes, and B's all went with him, and the AI on A
   aimed at a lane past A's right edge (none of its own: race\ai.c rr_AiLookaheadGoal - Pacific Highway fork 2's riders on A's verge, user note 2026-12-13 3010).  Now
   each road's lane grid centred on it: half its lanes each way (the odd one ours), the edges as they were.  0 when it was not one of the editor's divided halves */
static int ForkTwoWay(RoadSection *s)
{   RoadSection t = *s; int w = s->laneEdgeR - s->laneEdgeL, n = (int)floor(w / 250.0 + 0.5), nl = n / 2;
    if (n < 2 || (s->laneL && s->laneR)) return 0;
    t.offset = s->laneEdgeL + (int)floor((double)w * nl / n + 0.5); t.laneL = (int)floor((t.offset - s->laneEdgeL) * 256.0 / 250 + 0.5); t.laneR = (int)floor((s->laneEdgeR - t.offset) * 256.0 / 250 + 0.5);
    Derive(&t, 0x2c);
    if (t.laneEdgeL != s->laneEdgeL || t.laneEdgeR != s->laneEdgeR || t.edgeL != s->edgeL || t.edgeR != s->edgeR || t.outerL != s->outerL || t.outerR != s->outerR) return 0;   /* (only where the road stays as it is) */
    *s = t; return 1; }
static void PlanForkMerge(RoadPiece *pc)   /* a fork's piece: A's lanes and right shoulder as before it was divided (B's right lanes back on A) - PlanForkLanes undone */
{   RoadSection *a = &pc->halfA; const RoadSection *b = &pc->halfB; double re = b->offset + b->laneR * 250.0 / 256;
    if (g_orig && pc >= g_c.piece && pc < g_c.piece + g_c.n && pc->layout == 2 && a->laneL && a->laneR) { a->offset = g_orig[pc - g_c.piece].halfA.offset; a->laneL = (int)floor((a->offset - a->laneEdgeL) * 256.0 / 250 + 0.5); a->laneR = 0; Derive(a, 0x2c); }   /* (ForkTwoWay undone first) */
    if (pc->layout != 2 || re <= a->offset + a->laneR * 250.0 / 256 + 1) return;
    a->laneR = (int)floor((re - a->offset) * 256 / 250 + 0.5); a->shoulderW[1] = b->shoulderW[1];
    if (((a->laneR + 3) & 0xff) <= 6) a->laneR = (a->laneR + 3) & ~0xff;   /* (B's centre line is rounded: a 1/256 over made a sliver lane more - Napa 5117) */
    if (g_orig && pc >= g_c.piece && pc < g_c.piece + g_c.n) a->laneL = g_orig[pc - g_c.piece].halfA.laneL;   /* (its left lanes: the course's own - PlanForkLanes set them to A's share) */
    Derive(a, 0x2c); }
static void PlanForkExtB(RrcExtra *x, int nA)   /* a fork's piece: B's painting A's when B has none (user, 2026-11-21 "it looks like you've gone back to a plain green
                                                   texture": the course painted before the fork - B's half empty, its ground the flat colour); B's lanes A's from nA on */
{   int j; static const RrcExtra z;
    if (memcmp(x->band[1], z.band[1], sizeof x->band[1]) || memcmp(x->cell[1], z.cell[1], sizeof x->cell[1]) || x->forest[1] || memcmp(x->bld[1], z.bld[1], sizeof x->bld[1])) return;   /* (painted) */
#define CPB(f) memcpy(&x->f[1], &x->f[0], sizeof x->f[0])
    CPB(band); CPB(forest); CPB(forestCode); CPB(sideKind); CPB(bld); CPB(bldCode); CPB(walk); CPB(bandSet); CPB(cell); CPB(cellSet); CPB(edge); CPB(edgeSet); CPB(gutter); CPB(road); CPB(fac); CPB(facSet); CPB(lift); CPB(holeWater);
#undef CPB
    for (j = 0; j < 8; j++) x->lane[1][j] = j + nA < 8 ? x->lane[0][j + nA] : 0; }
static int PlanLanesEase(int ks, int n)   /* pieces ks .. ks + n - 1 (not split): from piece ks - 1's lanes eased to their own; the pieces done */
{   const RoadSection *m; int j, i = ks;
    if (ks < 1 || ks >= g_c.n || g_c.piece[ks - 1].layout == 2) return 0;
    m = &g_c.piece[ks - 1].halfA;
    for (j = 1; j <= n && i < g_c.n && g_c.piece[i].layout != 2; j++, i++) { RoadSection *a = &g_c.piece[i].halfA; double w = 0.5 + 0.5 * cos(3.14159265358979 * j / (n + 1));
        if (a->offset != m->offset) break;
        a->laneL = (int)floor(a->laneL + (m->laneL - a->laneL) * w + 0.5); a->laneR = (int)floor(a->laneR + (m->laneR - a->laneR) * w + 0.5); Derive(a, 0x2c); g_c.piece[i].halfB = *a; }
    return i - ks; }
static int PlanForkLanes(int ks, int ke)   /* pieces ks .. ke - 1 (split, B a copy of A): their lanes divided; 0 when the road has fewer than 2 lanes */
{   const RoadSection *s0 = &g_c.piece[ks].halfA; double le = s0->offset - s0->laneL * 250.0 / 256, re = s0->offset + s0->laneR * 250.0 / 256, S, x; int n = (int)floor((re - le) / 250 + 0.5), nA, nB, i, sl;
    if (n < 2) return 0;
    nB = n / 2; nA = n - nB; S = floor(le + 250.0 * nA + 0.5);
    for (i = ks, sl = 0, x = 0; i < ke; i++) { RoadSection *a = &g_c.piece[i].halfA, *b = &g_c.piece[i].halfB; int w;
        w = x / 2 > CE_FORKGORE ? CE_FORKGORE : x > 0 ? (int)(x / 2) : 0; sl += b->curve - a->curve; x += sl;   /* (x: B's room beside A at this piece's start) */
        a->laneL = (int)floor((a->offset - (S - 250.0 * nA)) * 256 / 250 + 0.5); a->laneR = (int)floor((S - a->offset) * 256 / 250 + 0.5); a->shoulderW[1] = w; Derive(a, 0x2c);   /* (A: its nA
                                                                     lanes left of the line, the whole fork long - at the join A and B are the lanes of the road on) */
        b->offset = (int)S; b->laneL = 0; b->laneR = 256 * nB; b->shoulderW[0] = w; Derive(b, 0xcc);
        ForkTwoWay(a); ForkTwoWay(b);   /* (each road both ways) */
        if (g_ra.ext && i < g_ra.next) { PlanForkExtB(&g_ra.ext[i], nA); g_ra.ext[i].gutter[0][1] = (unsigned char)((g_ra.ext[i].gutter[0][1] & ~3) | 2); g_ra.ext[i].gutter[1][0] = (unsigned char)((g_ra.ext[i].gutter[1][0] & ~3) | 2); } }   /* (no
                                                                     gutter between the two: the lanes' dip into it left a crack along the edge they share - the originals have none there) */
    for (i = ke; i < ke + CE_FORKOUT && i < g_c.n && g_c.piece[i].layout != 2; i++) { RoadSection *a = &g_c.piece[i].halfA;   /* (on from the join: both roads' lanes) */
        a->laneL = (int)floor((a->offset - (S - 250.0 * nA)) * 256 / 250 + 0.5); a->laneR = (int)floor((S + 250.0 * nB - a->offset) * 256 / 250 + 0.5); Derive(a, 0x2c); g_c.piece[i].halfB = *a; }
    if (i == ke + CE_FORKOUT) PlanLanesEase(i, CE_FORKEASE);   /* (then back to the road's own lanes - user, 2026-11-22 "why isnt the 4 lanes going down to two lanes
                                                                   naturally?": they dropped in one piece, the road's edges stepped in) */
    return 1; }
static void PlanForkShape(int ks, int ke)   /* pieces ks .. ke - 1 a split road, B a copy of A turning off as k_forkDh - its angles scaled down until its way is at most
                                              CE_FORKLONG longer than A's (B has A's pieces, as many: the original's own B was 301 pieces beside A's 300 - k_forkDh as it is
                                              would make it 70 pieces longer on a 600 piece fork, and the join (course3d.h C3_FramesB) would pull it back onto A) */
{   double sc = 1, ex, lim = (getenv("CE_TESTFORKLONG") ? atof(getenv("CE_TESTFORKLONG")) : CE_FORKLONG) * (ke - ks) * CE_L; int it;   /* (CE_TESTFORKLONG: tests, another allowance) */
    for (it = 0; it < 4; it++) { ex = PlanForkCurves(ks, ke, sc, 0); if (ex <= lim) break; sc *= sqrt(lim / ex); }
    PlanForkCurves(ks, ke, sc, 1); PlanForkLanes(ks, ke); }
static int PlanForkRange(int ks, int ke)   /* pieces ks .. ke - 1 forked */
{   int bs, be, i, n = ke - ks; Undo *u;
    if (ke < ks) { i = ks; ks = ke; ke = i; n = ke - ks; }
    if (!PlanBlockRange(ks, &bs, &be)) { Status("Plan: no course data here to fork"); return 0; }
    {   int nb = 1, b2 = be, e2; while (b2 < ke && PlanBlockRange(b2, &e2, &b2)) nb++;   /* (the course blocks it runs over) */
        if (b2 < ke || nb > CE_FORKBLK) { Status("Plan: a fork can run over %d course blocks of the game's at most - this one runs over more (or past the course data)", CE_FORKBLK); return 0; } }
    if (ks <= bs) { Status("Plan: a fork cannot leave at a course block's first piece (%d) - start it a piece or more after", bs); return 0; }
    if (n < 2 * CE_SAME + 20) { Status("Plan: a fork takes %d pieces or more - this one is %d", 2 * CE_SAME + 20, n); return 0; }
    for (i = ks - 1; i <= ke; i++) if (i >= 0 && i < g_c.n && g_c.piece[i].layout == 2) { Status("Plan: there is a split road there (or next to it) already"); return 0; }
    if (g_c.start >= ks - 2 && g_c.start <= ke + 2) { Status("Plan: the race starts there - a fork cannot cross the start"); return 0; }
    {   const RoadSection *s0 = &g_c.piece[ks].halfA; if (s0->laneL + s0->laneR < 2 * 256 - 128) { Status("Plan: a fork divides the road's lanes - it needs 2 lanes or more where it leaves (piece %d has %d)", ks, s0->lanesL + s0->lanesR); return 0; } }
    u = UndoBeginWhole(); PlanForkShape(ks, ke); UndoEnd(u); g_forkFrom = -1; g_dirty = 1; Redraw(); PropsFill(); PlanChoose(ks + n / 2, 1);
    Status("Plan: pieces %d..%d forked - B (blue points) turns off A at %d and joins it again at %d; drag B's points to shape it.  In True 3D every rider can take either road", ks, ke - 1, ks, ke);
    return 1; }
static void PlanForkFrom(int k)
{   int bs, be; g_forkFrom = k;
    if (PlanBlockRange(k, &bs, &be)) Status("Plan: a fork from piece %d (magenta) - now right-click the point where it joins the road again: Join here (%d pieces on at least)", k, 2 * CE_SAME + 20);
    PlanInv(); }
static int PlanUnforkAt(int k)
{   int ks, ke, i; Undo *u;
    if (!PlanNewFork(k)) { Status("Plan: no fork made here"); return 0; }
    for (ks = k; ks > 0 && PlanNewFork(ks - 1); ks--) ; for (ke = k; ke < g_c.n && PlanNewFork(ke); ke++) ;
    u = UndoBeginWhole();
    for (i = ks; i < ke; i++) { PlanForkMerge(&g_c.piece[i]); g_c.piece[i].layout = g_orig[i].layout; g_c.piece[i].halfB = g_orig[i].halfB; g_c.piece[i].splitX = g_orig[i].splitX; g_c.piece[i].splitSlope = g_orig[i].splitSlope; }
    UndoEnd(u); g_dirty = 1; Redraw(); PropsFill(); PlanChoose(k, 0);
    Status("Plan: the fork over pieces %d..%d removed (Ctrl+Z: back)", ks, ke - 1); return 1; }
static int PlanReshapeAt(int k)   /* a fork made here: B shaped again as a new fork's (PlanForkShape) - one undo step */
{   int ks, ke; Undo *u;
    if (!PlanNewFork(k)) { Status("Plan: no fork made here"); return 0; }
    for (ks = k; ks > 0 && PlanNewFork(ks - 1); ks--) ; for (ke = k; ke < g_c.n && PlanNewFork(ke); ke++) ;
    u = UndoBeginWhole(); { int i; for (i = ks; i < ke; i++) PlanForkMerge(&g_c.piece[i]); } PlanForkShape(ks, ke); UndoEnd(u); g_dirty = 1; Redraw(); PropsFill(); PlanChoose(ks + (ke - ks) / 2, 1);
    Status("Plan: the fork over pieces %d..%d shaped again - B turns off at %d and back in to A at %d (Ctrl+Z: back)", ks, ke - 1, ks, ke); return 1; }
static int PlanFlattenAt(int k)   /* a fork made here: B shaped again with its middle one gentle sweep (g_forkFlat) - one undo step */
{   int ks, ke, r;
    if (!PlanNewFork(k)) { Status("Plan: no fork made here"); return 0; }
    for (ks = k; ks > 0 && PlanNewFork(ks - 1); ks--) ; for (ke = k; ke < g_c.n && PlanNewFork(ke); ke++) ;
    g_forkFlat = 1; PlanForkFlatFit(ke - ks); r = PlanReshapeAt(k); g_forkFlat = 0;
    if (r) Status("Plan: the fork over pieces %d..%d flattened - B turns off at %d, sweeps across in one gentle bend and back in to A at %d (Ctrl+Z: back)", ks, ke - 1, ks, ke); return r; }
/* right-drag a point (user, 2026-11-20: "if i hold right click and drag a vertex i want you to conform the previous vertex points before it with minimal adjustments to
   make it smoothly meet the dragged vertex"): the curves of the pieces a .. k - 1 before point k changed as little as they can be (least squares) for piece k to come
   to the drop, leaving it the way it did (the road on from k keeps its shape, carried with the point); a the point before k, then further back while the bend that
   takes is sharper than the game's (CE_MAXCURVE) or cannot reach - not over a split road.  Whole-number curves (rounded as they add up: the turn at k exact) */
static int g_cfOn, g_cfK, g_cfA, g_cfOk, g_cfN; static double g_cfTx, g_cfTz, g_cfErr; static int *g_cfC; static double *g_cfX, *g_cfZ;   /* (the drag shown: pieces a .. k's curves, where they lie) */
static int PlanConformTry(int a, int k, double x0, double z0, double tx, double tz, int *ci, double *px, double *pz, double *err)   /* 1 = done within the limits (ci: a .. k - 1's curves) */
{   int n = k - a, i, it, pass, ok = 1; double L = g_c.L, S0 = a > 0 ? g_c.frame[a - 1].heading * L : 0, *o = (double *)malloc(sizeof(double) * n * 3), *c, *J, s, x, z, acc, prev;
    char *fx = (char *)calloc(n + 1, 1);   /* (pieces held at the game's limit: the bend that would take them past it left to the others - a course already turning at
                                              the limit had every bend refused, user's note 2026-11-20) */
    if (!o || !fx || n < 2) { free(o); free(fx); return 0; }
    c = o + n; J = c + n;
    for (i = 0; i < n; i++) c[i] = o[i] = g_c.piece[a + i].halfA.curve;
    for (pass = 0; pass < n && ok; pass++) { int nf = 0, more = 0;
        for (it = 0; it < 40; it++) { double r[3], M[3][3], b[3], lam[3], det, Jx, Jz; int p, q;   /* (Gauss-Newton over the free pieces: c = o + J'lam, J (c - c now) = -r) */
            s = S0; x = x0; z = z0;
            for (i = 0; i < n; i++) { px[i] = x; pz[i] = z; s += c[i]; x += L * sin(s / L); z += L * cos(s / L); } px[n] = x; pz[n] = z;
            r[0] = x - tx; r[1] = z - tz; r[2] = 0; for (i = 0; i < n; i++) r[2] += c[i] - o[i];
            if (fabs(r[0]) < 0.2 && fabs(r[1]) < 0.2 && fabs(r[2]) < 1e-6) break;
            memset(M, 0, sizeof M); b[0] = -r[0]; b[1] = -r[1]; b[2] = -r[2];
            for (i = 0; i < n; i++) { double Ji[3]; Jx = (pz[n] - pz[i]) / L; Jz = -(px[n] - px[i]) / L; Ji[0] = Jx; Ji[1] = Jz; Ji[2] = 1; J[i] = Jx;   /* (d end / d c[i]: the road from i turned) */
                if (fx[i]) continue;
                for (p = 0; p < 3; p++) { b[p] += Ji[p] * (c[i] - o[i]); for (q = 0; q < 3; q++) M[p][q] += Ji[p] * Ji[q]; } }
            det = M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
            if (fabs(det) < 1e-12) { ok = 0; break; }
            for (p = 0; p < 3; p++) { double Mp[3][3]; memcpy(Mp, M, sizeof M); for (q = 0; q < 3; q++) Mp[q][p] = b[q];   /* (Cramer) */
                lam[p] = (Mp[0][0] * (Mp[1][1] * Mp[2][2] - Mp[1][2] * Mp[2][1]) - Mp[0][1] * (Mp[1][0] * Mp[2][2] - Mp[1][2] * Mp[2][0]) + Mp[0][2] * (Mp[1][0] * Mp[2][1] - Mp[1][1] * Mp[2][0])) / det; }
            for (i = 0; i < n; i++) if (!fx[i]) { double Jz2 = -(px[n] - px[i]) / L; c[i] = o[i] + J[i] * lam[0] + Jz2 * lam[1] + lam[2]; } }
        for (i = 0; i < n; i++) if (!fx[i]) { if (c[i] > CE_MAXCURVE + 0.01 || c[i] < -CE_MAXCURVE - 0.01) { c[i] = c[i] > 0 ? CE_MAXCURVE : -CE_MAXCURVE; fx[i] = 1; more = 1; } else nf++; }   /* (past the limit: held there, solved again) */
        if (!more) break;
        if (nf < 3) ok = 0; }
    acc = prev = 0; s = S0; x = x0; z = z0;
    for (i = 0; i < n; i++) { double r1; acc += c[i]; r1 = floor(acc + 0.5); ci[i] = (int)(r1 - prev);   /* (rounded as they add up - a piece at the limit passing the rest on) */
        if (ci[i] > CE_MAXCURVE) ci[i] = CE_MAXCURVE; if (ci[i] < -CE_MAXCURVE) ci[i] = -CE_MAXCURVE; prev += ci[i];
        px[i] = x; pz[i] = z; s += ci[i]; x += L * sin(s / L); z += L * cos(s / L); } px[n] = x; pz[n] = z;
    if (fabs(prev - floor(acc + 0.5)) > 0.5) ok = 0;   /* (the turn at k not exact: the road after it would swing) */
    for (it = 0; it < 60 && ok; it++) {   /* the rounding's miss closed: one unit of curve moved from one piece to another (the turn at k as it is) while that brings the end nearer
                                             - a lock after the point (user, 2026-11-21) stays where it was, not ~30 units off */
        double ex = x - tx, ez = z - tz, best = ex * ex + ez * ez, ix, iz; int bi = -1, bj = -1, p2, q2;
        if (best < 4) break;
        for (p2 = 0; p2 < n; p2++) for (q2 = 0; q2 < n; q2++) { double dx, dz, e2;   /* (+1 at p2, -1 at q2: the end turned about each by 1 / L) */
            if (p2 == q2 || ci[p2] + 1 > CE_MAXCURVE || ci[q2] - 1 < -CE_MAXCURVE) continue;
            dx = ((pz[n] - pz[p2]) - (pz[n] - pz[q2])) / L; dz = (-(px[n] - px[p2]) + (px[n] - px[q2])) / L;
            e2 = (ex + dx) * (ex + dx) + (ez + dz) * (ez + dz); if (e2 < best - 0.01) { best = e2; bi = p2; bj = q2; } }
        if (bi < 0) break;
        ci[bi]++; ci[bj]--;
        s = S0; ix = x0; iz = z0; for (i = 0; i < n; i++) { px[i] = ix; pz[i] = iz; s += ci[i]; ix += L * sin(s / L); iz += L * cos(s / L); } px[n] = ix; pz[n] = iz;
        if ((ix - tx) * (ix - tx) + (iz - tz) * (iz - tz) >= ex * ex + ez * ez) { ci[bi]--; ci[bj]++; s = S0; ix = x0; iz = z0; for (i = 0; i < n; i++) { px[i] = ix; pz[i] = iz; s += ci[i]; ix += L * sin(s / L); iz += L * cos(s / L); } px[n] = ix; pz[n] = iz; break; }
        x = ix; z = iz; }
    *err = sqrt((x - tx) * (x - tx) + (z - tz) * (z - tz)); if (*err > 60) ok = 0;
    free(o); free(fx); return ok; }
static int PlanLockBefore(int k) { int a = -1, i; for (i = 0; i < 2; i++) if (g_lock[i] >= 0 && g_lock[i] < k && g_lock[i] > a) a = g_lock[i]; return a; }   /* (the lock before / after k, -1 none) */
static int PlanLockAfter(int k) { int b = -1, i; for (i = 0; i < 2; i++) if (g_lock[i] > k && (b < 0 || g_lock[i] < b)) b = g_lock[i]; return b; }
static int PlanIsLocked(int k) { return k >= 0 && (g_lock[0] == k || g_lock[1] == k); }
static const char *PlanLockWhy(int k)   /* NULL = point k may be right-dragged; else why not */
{   int nl = (g_lock[0] >= 0) + (g_lock[1] >= 0);
    if (PlanIsLocked(k)) return "Plan: this point is locked (right-click it to unlock)";
    if (nl && PlanLockBefore(k) < 0) return "Plan: only the points after the first lock can be moved";
    if (nl == 2 && PlanLockAfter(k) < 0) return "Plan: only the points between the two locks can be moved";
    return NULL; }
static int g_cf2N; static int *g_cf2C; static double *g_cf2X, *g_cf2Z;   /* (with a lock after the point: the road from it to the lock, bent so the lock stays where it is, as it was) */
static int PlanConformLow(int k)   /* the first piece the bend can reach back to: after a split road (two pieces clear), not the course's first */
{   int i; for (i = k - 1; i > 1; i--) if (g_c.piece[i].layout == 2 || g_c.piece[i - 1].layout == 2 || g_c.piece[i - 2].layout == 2) return i + 1; return 1; }
static void PlanConformDrag(const PlanXf *t, int k, double tx, double tz)   /* the drag to tx, tz: g_cf* (shown; PlanConformApply) */
{   int lo = PlanConformLow(k), a, kp, kn, st = PlanStep(t), tries = 0, la = PlanLockBefore(k), lb = PlanLockAfter(k); double err = 0;
    g_cfOn = 1; g_cfK = k; g_cfTx = tx; g_cfTz = tz; g_cfOk = 0; g_cf2N = 0;
    if (la > lo) lo = la;   /* (never back past the lock before it) */
    free(g_cfC); free(g_cfX); g_cfC = (int *)malloc(sizeof(int) * (k + 2)); g_cfX = (double *)malloc(sizeof(double) * (k + 2) * 2); g_cfZ = g_cfX ? g_cfX + k + 2 : NULL;
    if (!g_cfC || !g_cfX || k - lo < 2) { g_cfN = 0; return; }
    PlanNeighbours(t, k, k, &kp, &kn, 0); a = kp < k - 1 ? kp : k - st; if (a < lo) a = lo;
    for (;;) { g_cfA = a; g_cfN = k - a; g_cfOk = PlanConformTry(a, k, g_c.frame[a].x, g_c.frame[a].z, tx, tz, g_cfC, g_cfX, g_cfZ, &err); g_cfErr = err; tries++;
        if (getenv("CE_TESTPLANCONFORM")) { int i, mc = 0; for (i = 0; i < g_cfN; i++) if (abs(g_cfC[i]) > mc) mc = abs(g_cfC[i]); LOG("  conform try from %d: ok %d off %.1f sharpest %d", a, g_cfOk, err, mc); }
        if (g_cfOk || a <= lo) break;
        a -= (k - a) / 2 > 4 ? (k - a) / 2 : 4; if (a < lo) a = lo; }   /* (further back, half as far again each time: the bend spread over more road, no more than it needs) */
    if (lb > k && g_cfOk) {   /* a lock after it: the road on to it bent too - the lock where it was, facing as it did (nothing past it moves) */
        int i, ok2 = lb - k >= 2; double e2 = 0;
        for (i = k - 1; i <= lb && ok2; i++) if (i >= 0 && i < g_c.n && g_c.piece[i].layout == 2) ok2 = 0;   /* (not over a split road) */
        free(g_cf2C); free(g_cf2X); g_cf2C = (int *)malloc(sizeof(int) * (lb - k + 2)); g_cf2X = (double *)malloc(sizeof(double) * (lb - k + 2) * 2); g_cf2Z = g_cf2X ? g_cf2X + lb - k + 2 : NULL;
        if (ok2 && g_cf2C && g_cf2X) { g_cf2N = lb - k; ok2 = PlanConformTry(k, lb, g_cfX[g_cfN], g_cfZ[g_cfN], g_c.frame[lb].x, g_c.frame[lb].z, g_cf2C, g_cf2X, g_cf2Z, &e2); if (e2 > 3) ok2 = 0; g_cfErr = e2; }   /* (the lock where it was - within 3 units, else not done) */
        else { g_cf2N = 0; ok2 = 0; }
        g_cfOk = ok2; } }
static void PlanConformApply(void)
{   int i, *idx; Undo *u;
    if (!g_cfOn || !g_cfOk || g_cfN < 2) { Status("Plan: the road cannot come to there within the game's limits (4.4 degrees a piece) - it stays as it was"); g_cfOn = 0; PlanInv(); return; }
    idx = (int *)malloc(sizeof(int) * (g_cfN + g_cf2N)); if (!idx) return;
    for (i = 0; i < g_cfN + g_cf2N; i++) idx[i] = g_cfA + i;   /* (a .. k - 1, then k .. the lock after it - 1) */
    u = UndoBegin(idx, g_cfN + g_cf2N);
    for (i = 0; i < g_cfN + g_cf2N; i++) { RoadSection *s = &g_c.piece[g_cfA + i].halfA; s->curve = i < g_cfN ? g_cfC[i] : g_cf2C[i - g_cfN]; Derive(s, 0xb8); if (g_c.piece[g_cfA + i].layout != 2) g_c.piece[g_cfA + i].halfB = *s; }
    UndoEnd(u); free(idx); g_cfOn = 0; g_dirty = 1; Redraw(); PropsFill(); PlanChoose(g_cfK, 0);
    if (g_cf2N) Status("Plan: point %d moved - pieces %d..%d bent to meet it and on to the lock at %d (%.0f units off), nothing past the locks moved (Ctrl+Z: undo)", g_cfK, g_cfA, g_cfK + g_cf2N - 1, g_cfK + g_cf2N, g_cfErr);
    else Status("Plan: point %d moved - pieces %d..%d bent to meet it (%.0f units off), the road on from it carried along (Ctrl+Z: undo)", g_cfK, g_cfA, g_cfK - 1, g_cfErr); }
static void PlanConformPaint(HDC dc, const PlanXf *t)   /* the drag: the bend (cyan; red: not within the limits), the road on from the point carried (grey) */
{   HPEN pc, pr, pg, old; POINT pt; int i, n; double ex, ez;
    if (!g_cfOn || g_cfN < 2 || !g_cfX) return;
    pc = CreatePen(PS_SOLID, 3, RGB(80, 230, 255)); pr = CreatePen(PS_SOLID, 3, RGB(255, 70, 70)); pg = CreatePen(PS_DOT, 1, RGB(170, 170, 170));
    old = (HPEN)SelectObject(dc, g_cfOk ? pc : pr);
    for (i = 0; i <= g_cfN; i++) { int x = (int)PX2(t, g_cfX[i]), y = (int)PZ2(t, g_cfZ[i]); if (!i) MoveToEx(dc, x, y, &pt); else LineTo(dc, x, y); }
    if (g_cf2N && g_cf2X) for (i = 0; i <= g_cf2N; i++) { int x = (int)PX2(t, g_cf2X[i]), y = (int)PZ2(t, g_cf2Z[i]); if (!i) MoveToEx(dc, x, y, &pt); else LineTo(dc, x, y); }   /* (on to the lock) */
    ex = g_cfX[g_cfN] - g_c.frame[g_cfK].x; ez = g_cfZ[g_cfN] - g_c.frame[g_cfK].z; SelectObject(dc, pg);
    if (!g_cf2N) for (i = g_cfK, n = PlanLast(); i <= n; i++) { int x = (int)PX2(t, g_c.frame[i].x + ex), y = (int)PZ2(t, g_c.frame[i].z + ez); if (i == g_cfK) MoveToEx(dc, x, y, &pt); else LineTo(dc, x, y); }
    {   int x = (int)PX2(t, g_cfTx), y = (int)PZ2(t, g_cfTz); SelectObject(dc, g_cfOk ? pc : pr); SelectObject(dc, GetStockObject(NULL_BRUSH)); Rectangle(dc, x - 8, y - 8, x + 9, y + 9); }
    SelectObject(dc, old); DeleteObject(pc); DeleteObject(pr); DeleteObject(pg); }
static void PlanLockToggle(int v)   /* a right-click on point v: locked / unlocked (two at most) */
{   if (PlanIsLocked(v)) { if (g_lock[0] == v) g_lock[0] = -1; else g_lock[1] = -1; Status("Plan: point %d unlocked", v); }
    else if (g_lock[0] >= 0 && g_lock[1] >= 0) Status("Plan: two points are locked already - right-click one of them to unlock it first");
    else { if (g_lock[0] < 0) g_lock[0] = v; else g_lock[1] = v;
        if (g_lock[0] >= 0 && g_lock[1] >= 0) Status("Plan: points %d and %d locked - right-drag a point between them: only the road between them bends (Shift + right-click: the point's menu)", g_lock[0] < g_lock[1] ? g_lock[0] : g_lock[1], g_lock[0] > g_lock[1] ? g_lock[0] : g_lock[1]);
        else Status("Plan: point %d locked - right-drag a point after it: the road before the lock stays (right-click it again: unlock; Shift + right-click: the point's menu)", v); }
    PlanInv(); }
static void PlanPointMenu(HWND w, int v, int x, int y)   /* right-click on point v: start / each level's finish there */
{   HMENU m = CreatePopupMenu(); POINT p = { x, y }; int i, cmd; char lb[48];
    AppendMenuA(m, MF_STRING, 100, "Start here"); AppendMenuA(m, MF_SEPARATOR, 0, NULL);
    {   int ks, ke; if (PlanNewFork(v)) { AppendMenuA(m, MF_STRING, 110, "Remove the fork here"); AppendMenuA(m, MF_STRING, 114, "Shape the fork again (B as a new fork's)"); AppendMenuA(m, MF_STRING, 115, "Flatten B (one gentle sweep)"); }
        else if (g_forkFrom >= 0 && v != g_forkFrom) { sprintf(lb, "Join here (the fork: pieces %d..%d)", g_forkFrom < v ? g_forkFrom : v, (g_forkFrom < v ? v : g_forkFrom) - 1); AppendMenuA(m, MF_STRING, 112, lb);
            AppendMenuA(m, MF_STRING, 113, "Cancel the fork begun"); }
        else if (PlanBlockRange(v, &ks, &ke)) AppendMenuA(m, MF_STRING, 111, "Fork from here");
        AppendMenuA(m, MF_SEPARATOR, 0, NULL); }
    for (i = 0; i < 5; i++) { sprintf(lb, "Level %d finish here%s", i + 1, g_lvFin0[i] < 0 ? " (none on this track)" : ""); AppendMenuA(m, MF_STRING | (g_lvFin0[i] < 0 ? MF_GRAYED : 0), 101 + i, lb); }
    ClientToScreen(w, &p); cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, w, NULL); DestroyMenu(m);
    if (cmd == 100) PlanStartAt(v); else if (cmd >= 101 && cmd <= 105) PlanFinishAt(cmd - 100, v); else if (cmd == 110) PlanUnforkAt(v); else if (cmd == 111) PlanForkFrom(v); else if (cmd == 112) PlanForkRange(g_forkFrom, v); else if (cmd == 113) { g_forkFrom = -1; PlanInv(); } else if (cmd == 114) PlanReshapeAt(v); else if (cmd == 115) PlanFlattenAt(v); }

/* the plan's mouse: a press on a point chooses it (the 3D view goes there), dragging it moves it (a move waiting: Enter applies); a drag on the ground moves
   the view, a click there: none chosen */
static int g_pmBad0;   /* (the dragged point too sharp where it started: PlanMoveBadAt - not held back) */
static int g_pmMode, g_pmX, g_pmY; static double g_pmCx, g_pmCz, g_pmWx, g_pmWz;   /* 1 a point pressed (not moved yet), 2 a point dragged (from g_pmWx, g_pmWz), 3 the ground pressed, 4 the view dragged */
static void PlanChoose(int v, int half)   /* the point v chosen (-1: none), on A / B; the 3D view on its piece */
{   g_pvSel = v; g_pvSelH = v >= 0 ? half : 0;
    if (v >= 0) { if (half != g_half) { g_half = half; SendMessageA(g_half2, BM_SETCHECK, g_half ? BST_CHECKED : BST_UNCHECKED, 0); } SelectPiece(v < g_c.n ? v : g_c.n - 1, 0); }
    PlanInv(); }
static void PlanMouse(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   RECT rc; PlanXf t; int x = (short)LOWORD(lp), y = (short)HIWORD(lp), moved;
    if (!g_open || !g_c.frame) return;
    GetClientRect(w, &rc); PlanView(rc, &t); PlanMovesCheck();
    if (m == WM_LBUTTONDOWN && (wp & MK_SHIFT) && g_pEnd >= 0) { PlanExtend(t.cx + (x - t.W * 0.5) / t.sc, t.cz - (y - t.H * 0.5 - 8) / t.sc); return; }   /* (a course being built: on to the click) */
    if (m == WM_RBUTTONDOWN) { int vh, v = PlanVertAt(&t, x, y, &vh);   /* (a point: held - dragged it bends the road before it to meet it, PlanConformDrag; released where it was: its menu) */
        if (v >= 0 && !vh) { SetFocus(w); SetCapture(w); g_pmX = x; g_pmY = y; g_pmMode = 5; PlanChoose(v, 0); } return; }
    if (m == WM_RBUTTONUP) { int vh, v;
        if (GetCapture() == w && (g_pmMode == 5 || g_pmMode == 6)) { int md = g_pmMode; ReleaseCapture(); g_pmMode = 0;
            if (md == 6) { PlanConformApply(); return; } }
        v = PlanVertAt(&t, x, y, &vh); if (v >= 0 && !vh) { PlanChoose(v, 0);
            if (wp & MK_SHIFT) PlanPointMenu(w, v, x, y);   /* (Shift + right-click: the point's menu - start, finishes, forks) */
            else PlanLockToggle(v); } return; }
    if (m == WM_LBUTTONDOWN) { int vh, v = PlanVertAt(&t, x, y, &vh);
        SetFocus(w); SetCapture(w); g_pmX = x; g_pmY = y; g_pmCx = t.cx; g_pmCz = t.cz;
        if (v >= 0) { PlanChoose(v, vh); g_pmMode = 1; } else g_pmMode = 3;
        return; }
    if (m == WM_MOUSEMOVE && GetCapture() == w) {
        double dx = (x - g_pmX) / t.sc, dz = -(y - g_pmY) / t.sc; moved = abs(x - g_pmX) > 3 || abs(y - g_pmY) > 3;
        if (g_pmMode == 1 && moved) { int v = g_pvSel, h = g_pvSelH, mi = PlanMoveAt(v, h);   /* the chosen point dragged: a move waiting (made now, or the one it has) */
            g_pmMode = 0;
            if (v <= 0 || v >= g_c.n) Status("Plan: the course's ends cannot be moved");
            else if (mi >= 0) { g_pmWx = g_mv[mi].tx; g_pmWz = g_mv[mi].tz; g_pmMode = 2; g_pmBad0 = PlanMoveBadAt(v, h); }
            else { int kp, kn; PlanMove *q = (PlanMove *)realloc(g_mv, sizeof(PlanMove) * (g_nmv + 1)); const C3Frame *F = h ? g_c.frameB : g_c.frame;
                PlanNeighbours(&t, v, v, &kp, &kn, h);
                if (q && kn - kp >= 2) { g_mv = q; q[g_nmv].k = v; q[g_nmv].half = h; q[g_nmv].kp = kp; q[g_nmv].kn = kn; q[g_nmv].tx = g_pmWx = F[v].x; q[g_nmv].tz = g_pmWz = F[v].z;
                    if (!g_nmv) g_mvN = g_c.n; g_nmv++; g_pmMode = 2; g_pmBad0 = PlanMoveBadAt(v, h); }
                else { if (q) g_mv = q; Status("Plan: this point cannot be moved (no room between the points either side)"); } } }
        if (g_pmMode == 2) { int mi = PlanMoveAt(g_pvSel, g_pvSelH);   /* (left / right of the way the road faces there only - user, 2026-11-19 "only be able to move a vertex point
                                                                         left or right (relative to which direction it is facing)") */
            if (mi >= 0) { const C3Frame *F = g_mv[mi].half ? g_c.frameB : g_c.frame; int k = g_mv[mi].k, hf = g_mv[mi].half; double rx = cos(F[k].heading), rz = -sin(F[k].heading), sd = (g_pmWx + dx - F[k].x) * rx + (g_pmWz + dz - F[k].z) * rz;
                g_mv[mi].tx = F[k].x + rx * sd; g_mv[mi].tz = F[k].z + rz * sd;
                if (PlanMoveBadAt(k, hf) && !g_pmBad0) { double lo = 0, hi = 1; int it;   /* (where it was already too sharp by this measure - a bend at the limit: not held) */   /* (no further than CE_MAXCURVE a piece (4.4 degrees): user, 2026-11-19 "can we enforce 7.8 degrees here too") */
                    for (it = 0; it < 18; it++) { double md = (lo + hi) * 0.5; mi = PlanMoveAt(k, hf); g_mv[mi].tx = F[k].x + rx * sd * md; g_mv[mi].tz = F[k].z + rz * sd * md; if (PlanMoveBadAt(k, hf)) hi = md; else lo = md; }
                    mi = PlanMoveAt(k, hf); g_mv[mi].tx = F[k].x + rx * sd * lo; g_mv[mi].tz = F[k].z + rz * sd * lo; } }
            PlanInv(); return; }
        if (g_pmMode == 5 && moved) {   /* (the right-drag started) */
            if (g_nmv) { g_nmv = 0; Status("Plan: the moves waiting were dropped (a right-drag bends the road itself)"); }   /* (refused, nothing seemed to work: user, 2026-11-20) */
            if (PlanLockWhy(g_pvSel)) { Status("%s", PlanLockWhy(g_pvSel)); g_pmMode = 0; ReleaseCapture(); return; }
            if (g_pvSel < 3 || g_pvSel >= g_c.n || g_pvSel - PlanConformLow(g_pvSel) < 2) { Status("Plan: this point cannot be moved this way (no road before it to bend - a split road or the course's start)"); g_pmMode = 0; ReleaseCapture(); return; }
            g_pmMode = 6; }
        if (g_pmMode == 6) { PlanConformDrag(&t, g_pvSel, t.cx + (x - t.W * 0.5) / t.sc, t.cz - (y - t.H * 0.5 - 8) / t.sc);
            if (g_cf2N && !g_cfOk) Status("Plan: too sharp to meet there and keep the lock at %d where it is (the game turns 4.4 degrees a piece at most) - release: no change", g_cfK + g_cf2N);
            else Status(g_cfOk ? (g_cf2N ? "Plan: release to bend pieces %d..%d to meet the point and on to the lock (nothing past the locks moves)" : "Plan: release to bend pieces %d..%d to meet the point (%.0f units off; the road on from it carried along)") : "Plan: too sharp to meet there even from piece %d (the game turns 4.4 degrees a piece at most) - release: no change", g_cfA, g_cf2N ? g_cfK + g_cf2N - 1 : g_pvSel - 1, g_cfErr);
            PlanInv(); return; }
        if (g_pmMode == 3 && moved) g_pmMode = 4;
        if (g_pmMode == 4) { g_pFit = 0; g_pCx = g_pmCx - dx; g_pCz = g_pmCz - dz; PlanInv(); }
        return; }
    if (m == WM_LBUTTONUP && GetCapture() == w) { ReleaseCapture();
        if (g_pmMode == 2) Status("Plan: %d move%s waiting - Enter applies (red: sharper than the game's road can turn - green dots while dragging: where it can go; for a sharp turn zoom out: the points are further apart, the turn spread over more road), Del drops the chosen point's", g_nmv, g_nmv == 1 ? "" : "s");
        if (g_pmMode == 3) PlanChoose(-1, 0);   /* (a click on the ground) */
        g_pmMode = 0; PlanInv(); return; }
    if (m == WM_MOUSEWHEEL) { POINT p = { x, y }; double wx, wz, f = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1.25 : 0.8; ScreenToClient(w, &p);   /* (wheel: screen coordinates) zoom at the mouse */
        wx = t.cx + (p.x - t.W * 0.5) / t.sc; wz = t.cz - (p.y - t.H * 0.5 - 8) / t.sc;
        g_pZoom *= f; if (g_pZoom < 1) { g_pZoom = 1; g_pFit = 1; } else { if (g_pZoom > 400) g_pZoom = 400; g_pFit = 0;
            g_pCx = wx - (p.x - t.W * 0.5) / (t.sc * f); g_pCz = wz + (p.y - t.H * 0.5 - 8) / (t.sc * f); }
        PlanInv(); return; }
    if (m == WM_KEYDOWN && wp == VK_HOME) { g_pZoom = 1; g_pFit = 1; PlanInv(); return; }
    if (m == WM_KEYDOWN && wp == VK_RETURN && GetCapture() != w) { PlanMovesApply(); return; }
    if (m == WM_KEYDOWN && wp == VK_DELETE) { int mi = PlanMoveAt(g_pvSel, g_pvSelH); if (mi >= 0) { g_mv[mi] = g_mv[--g_nmv]; Status("Plan: the move dropped (%d waiting)", g_nmv); PlanInv(); } return; }
    if (m == WM_KEYDOWN && wp == VK_ESCAPE) { if (g_cfOn) { g_cfOn = 0; g_pmMode = 0; ReleaseCapture(); Status("Plan: the bend dropped"); PlanInv(); return; } PlanChoose(-1, 0); return; } }
static void PaintProf(HDC dc, RECT rc)
{   double miny = 1e30, maxy = -1e30; int i, W = rc.right, H = rc.bottom; POINT pt; HPEN pn, ps, pk;
    FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    if (!g_open || !g_c.frame) return;
    for (i = 0; i <= g_c.n; i++) { double y = g_c.frame[i].y; if (y < miny) miny = y; if (y > maxy) maxy = y; }
    if (maxy - miny < 1) maxy = miny + 1;
    pn = CreatePen(PS_SOLID, 2, RGB(120, 200, 255)); ps = CreatePen(PS_SOLID, 1, RGB(255, 230, 60)); pk = CreatePen(PS_SOLID, 1, RGB(80, 80, 90));
    SelectObject(dc, ps); for (i = 0; i < g_nsel; i++) { int x = (int)(10 + (double)g_sel[i] * (W - 20) / g_c.n); MoveToEx(dc, x, 0, &pt); LineTo(dc, x, H); }
    SelectObject(dc, pn);
    for (i = 0; i <= g_c.n; i++) { int x = (int)(10 + (double)i * (W - 20) / g_c.n), y = (int)(H - 10 - (g_c.frame[i].y - miny) * (H - 30) / (maxy - miny)); if (!i) MoveToEx(dc, x, y, &pt); else LineTo(dc, x, y); }
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(200, 200, 220));
    { char t[128]; sprintf(t, "Height profile  (%.0f .. %.0f)   click: choose a piece", miny, maxy); TextOutA(dc, 6, 4, t, (int)strlen(t)); }
    DeleteObject(pn); DeleteObject(ps); DeleteObject(pk); }

static LRESULT CALLBACK PanelProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   if (m == WM_PAINT) { PAINTSTRUCT ps; RECT rc; HDC dc = BeginPaint(w, &ps), mdc; HBITMAP bm; GetClientRect(w, &rc);
        mdc = CreateCompatibleDC(dc); bm = CreateCompatibleBitmap(dc, rc.right, rc.bottom); SelectObject(mdc, bm); SelectObject(mdc, g_font);
        if (w == g_plan || w == g_planBig) PaintPlan(w, mdc, rc); else PaintProf(mdc, rc);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, mdc, 0, 0, SRCCOPY); DeleteObject(bm); DeleteDC(mdc); EndPaint(w, &ps); return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (w == g_plan || w == g_planBig) {
        if (m == WM_LBUTTONDOWN || m == WM_MOUSEMOVE || m == WM_LBUTTONUP || m == WM_MOUSEWHEEL || m == WM_KEYDOWN || m == WM_RBUTTONUP || m == WM_RBUTTONDOWN) { PlanMouse(w, m, wp, lp); return 0; }
        if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
        if (m == WM_CLOSE && w == g_planBig) { ShowWindow(w, SW_HIDE); return 0; }
        if (m == WM_COMMAND && w == g_planBig && LOWORD(wp) == ID_PLANSTART) {   /* Start here (user, 2026-11-23: "a button in big plan mode to reassign the start point") */
            if (g_pvSel < 0 || g_pvSelH) Status("Plan: click a point on the road (not on a fork's road B) first, then Start here"); else PlanStartAt(g_pvSel);
            SetFocus(w); return 0; }
        if (m == WM_SIZE) { if (w == g_planBig) { HWND b = GetDlgItem(w, ID_PLANSTART); if (b) SetWindowPos(b, NULL, LOWORD(lp) - 136, 26, 0, 0, SWP_NOSIZE | SWP_NOZORDER); }
            InvalidateRect(w, NULL, FALSE); return 0; } }
    else if ((m == WM_LBUTTONDOWN || (m == WM_MOUSEMOVE && (wp & MK_LBUTTON))) && g_open) { RECT rc; int k, x = (short)LOWORD(lp); GetClientRect(w, &rc);
        k = (int)((double)(x - 10) * g_c.n / (rc.right - 20));
        SelectPiece(k, (wp & MK_SHIFT) != 0 || m == WM_MOUSEMOVE); return 0; }
    return DefWindowProcA(w, m, wp, lp); }
static void PlanBigToggle(void)   /* F7: the plan in a big window of its own (and back) */
{   if (!g_planBig) { RECT r; GetWindowRect(g_main, &r);
        g_planBig = CreateWindowExA(WS_EX_TOOLWINDOW, "CEPanel", "Plan - Course Editor", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, r.left + 120, r.top + 90, 1100, 800, g_main, NULL, GetModuleHandleA(NULL), NULL);
        if (g_planBig) { RECT c; HWND b; GetClientRect(g_planBig, &c);   /* (the race's start to the chosen point - as right-click > Start here) */
            b = CreateWindowA("BUTTON", "Start here", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, c.right - 136, 26, 126, 28, g_planBig, (HMENU)ID_PLANSTART, GetModuleHandleA(NULL), NULL);
            SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0); } }
    if (IsWindowVisible(g_planBig)) ShowWindow(g_planBig, SW_HIDE); else if (g_noFocus) { SetWindowPos(g_planBig, HWND_BOTTOM, -4000, -3000, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); } else { ShowWindow(g_planBig, SW_SHOW); SetFocus(g_planBig); } }

/* ---------------------------------------------------------------- the mod's HD pictures
   As the game draws them (src\platform\ddraw\hdtex.inc): <data>\mod\widescreen\hd\t<track>\<NAME>.png at 4 x the texture's size; hashes.txt lists
   "<file> <hash>" with the hash (FNV-1a) of the original texture's palette indices - a track can have two textures of one name.  None = the original. */
typedef struct HdHash { char file[40]; char name[9]; unsigned hash; } HdHash;
static HdHash *g_hd; static int g_nhd, g_hdTrack = -1; static char g_hdDir[MAX_PATH];
static void HdDirLoad(int track)
{   char p[MAX_PATH], line[128]; FILE *f;
    free(g_hd); g_hd = NULL; g_nhd = 0; g_hdTrack = track;
    _snprintf(g_hdDir, sizeof g_hdDir - 1, "%s\\mod\\widescreen\\hd\\t%d", g_dataDir, track); g_hdDir[sizeof g_hdDir - 1] = 0;
    _snprintf(p, sizeof p - 1, "%s\\hashes.txt", g_hdDir); p[sizeof p - 1] = 0;
    if (!(f = fopen(p, "r"))) return;
    while (fgets(line, sizeof line, f)) { HdHash x; unsigned hv; char *at; memset(&x, 0, sizeof x);
        if (sscanf(line, "%39s %x", x.file, &hv) != 2) continue;
        x.hash = hv; strncpy(x.name, x.file, 8); if ((at = strchr(x.name, '@')) != NULL) *at = 0;
        if (!(g_nhd & 255)) { HdHash *q = (HdHash *)realloc(g_hd, sizeof(HdHash) * (g_nhd + 256)); if (!q) break; g_hd = q; }
        g_hd[g_nhd++] = x; }
    fclose(f); LOG("HD pictures: %s (%d)", g_hdDir, g_nhd); }
static unsigned *HdPicture(const RxTex *t, int *ow, int *oh)   /* the 4x RGBA (in memory R, G, B, A) of texture t, NULL = none */
{   char nm[9], p[MAX_PATH]; unsigned hs = 2166136261u; int i, named = 0, found = 0; SDL_Surface *sf, *c; unsigned *o = NULL;
    if (!t->bits || t->gen || t->w <= 0 || t->h <= 0) return NULL;
    if (g_hdTrack != g_track) HdDirLoad(g_track);
    for (i = 0; i < 8 && t->name[i] && t->name[i] != ' '; i++) nm[i] = (char)toupper((unsigned char)t->name[i]); nm[i] = 0; if (!i) return NULL;
    for (i = 0; i < t->w * t->h; i++) hs = (hs ^ t->bits[i]) * 16777619u;
    for (i = 0; i < g_nhd; i++) if (!strcmp(g_hd[i].name, nm)) { named = 1; if (g_hd[i].hash == hs) { _snprintf(p, sizeof p - 1, "%s\\%s.png", g_hdDir, g_hd[i].file); found = 1; break; } }
    if (!found) { if (named) return NULL; _snprintf(p, sizeof p - 1, "%s\\%s.png", g_hdDir, nm); }
    p[sizeof p - 1] = 0;
    if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES || !(sf = SDL_LoadPNG(p))) return NULL;
    c = SDL_ConvertSurface(sf, SDL_PIXELFORMAT_ABGR8888); SDL_DestroySurface(sf);   /* (ABGR8888: R, G, B, A in memory - as RX_Rgba) */
    if (c && c->w == 4 * t->w && c->h == 4 * t->h && (o = (unsigned *)malloc((size_t)c->w * c->h * 4)) != NULL) {
        int y; for (y = 0; y < c->h; y++) memcpy(o + (size_t)y * c->w, (const unsigned char *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4);
        if (t->alpha) for (i = 0; i < c->w * c->h; i++) { unsigned a = o[i] >> 24; if (a > (unsigned)t->alpha) o[i] = (o[i] & 0xffffff) | ((unsigned)t->alpha << 24); }   /* (translucent: the sprite shadow) */
        *ow = c->w; *oh = c->h; }
    if (c) SDL_DestroySurface(c);
    return o; }

/* ---------------------------------------------------------------- 3D */
static int GpuTex(int t)   /* the renderer's texture of the view course's texture t (each course its own: the two extracts can number them differently) */
{   int *c;
    if (t < 0 || t >= g_vra->ntex) return -1;
    if (!g_gtexs[g_vslot]) { int i; g_gtexs[g_vslot] = (int *)malloc(sizeof(int) * 8192); for (i = 0; i < 8192; i++) g_gtexs[g_vslot][i] = -2; }
    c = g_gtexs[g_vslot];
    if (c[t] == -2 && g_vra->tex[t].edgeOf > 0 && g_vra->tex[t].edgeOf <= g_vra->ntex) {   /* (a ragged edge - course3d.h C3_Blend: cut from its picture, HD as the game) */
        const RxTex *b = &g_vra->tex[g_vra->tex[t].edgeOf - 1]; int w = 0, h = 0; unsigned *px = HdPicture(b, &w, &h), *e;
        if (!px) { px = RX_Rgba(g_vra, b); w = b->w; h = b->h; }
        e = px ? RX_EdgeCut(px, w, h, g_vra->tex[t].edgeDir, RX_EdgeGrain(&g_vra->tex[g_vra->tex[t].edgeOf - 1]), &w, &h) : NULL; free(px);
        c[t] = e ? R3_Texture(&g_r, e, w, h) : -1; free(e); }
    if (c[t] == -2) { int w = 0, h = 0; unsigned *px = HdPicture(&g_vra->tex[t], &w, &h);   /* (the mod's HD picture where there is one, as the game draws it) */
        if (!px) { px = RX_Rgba(g_vra, &g_vra->tex[t]); w = g_vra->tex[t].w; h = g_vra->tex[t].h; }
        c[t] = px ? R3_Texture(&g_r, px, w, h) : -1; free(px); }
    return c[t]; }
static void TexReset(int slot)   /* (a course opened / generated again: its textures made again; the renderer's old ones stay - few) */
{   int i; if (g_gtexs[slot]) for (i = 0; i < 8192; i++) g_gtexs[slot][i] = -2; }
static float g_lastVp[16], g_picX, g_picY, g_picW = 1, g_picH = 1; static int g_lastW, g_lastH, g_lastOk;   /* (g_pic*: the game's picture in the panel, its pixels - Render3D) */   /* the last 3D frame's view-projection (picking, labels) */
static int Project(const float *pt, float *sx, float *sy)   /* world -> 3D view pixels; 0 = behind the eye */
{   const float *m = g_lastVp; float X = pt[0] * m[0] + pt[1] * m[4] + pt[2] * m[8] + m[12], Y = pt[0] * m[1] + pt[1] * m[5] + pt[2] * m[9] + m[13], W = pt[0] * m[3] + pt[1] * m[7] + pt[2] * m[11] + m[15];
    if (W < 1) return 0; *sx = g_picX + (X / W + 1) * 0.5f * g_picW; *sy = g_picY + (1 - Y / W) * 0.5f * g_picH; return 1; }
static const RoadSection *ViewSec(int k) { const RoadPiece *p = &g_vc->piece[k]; return g_half && p->layout == 2 ? &p->halfB : &p->halfA; }   /* (the view course's section of the half being edited) */
static int IsSelK(int k) { int i; for (i = 0; i < g_nsel; i++) if (g_sel[i] == k) return 1; return 0; }
static int IsSel(int k) { int a = 0, b = g_nsel - 1; while (a <= b) { int m = (a + b) / 2; if (g_sel[m] == k) return 1; if (g_sel[m] < k) a = m + 1; else b = m - 1; } return 0; }
static void SelectPiece(int k, int extend);   /* (below) */
static int g_lsel;   /* the left button is held in the 3D view: moving chooses a range */
static int PickAt(int x, int y, int *part)   /* the piece whose ground is nearest the 3D view's pixel x, y (-1 none), and where on it: 0 the road, 1 left, 2 right */
{   int k, best = -1, bpart = 0; float bd = 90.0f * 90.0f;
    if (!g_lastOk || !g_open) return -1;
    for (k = g_meshLo; k <= g_meshHi && k < g_vc->n; k++) { float pt[3], sx, sy, d; int j;
        for (j = 0; j < 9; j++) { RoadSection *s = &g_vc->piece[k].halfA; static const double out[3] = { 1200, 700, 300 };   /* (3 points left of the road, 3 on it, 3 right of it) */
            double u = j < 3 ? s->edgeL - out[j] : j == 3 ? s->laneEdgeL : j == 4 ? (s->laneEdgeL + s->laneEdgeR) * 0.5 : j == 5 ? s->laneEdgeR : s->edgeR + out[8 - j];
            C3_PointF(g_vc, g_vc->frame, k + 0.5, u, 0, pt); if (!Project(pt, &sx, &sy)) continue;
            d = (sx - x) * (sx - x) + (sy - y) * (sy - y); if (d < bd) { bd = d; best = k; bpart = j < 3 ? 1 : j < 6 ? 0 : 2; } } }
    *part = bpart; return best; }
/* the terrain band under the 3D view's pixel x, y: piece (-1 none), side (part 1 left, 2 right) and band (0 edge -> P0, 1 P0 -> P1, 2 P1 -> P2; -1 = not on a
   terrain piece's band: then as PickAt) - sampled at a quarter, half and three quarters across each band, in the middle of the piece */
static int SideBand(const RoadSection *s, int k, int h, int side, double *u, double *hv)   /* piece k's side as its mesh has it (C3_SectionAt): u / hv[0..3] =
                                                                                         outer edge, P0, P1, P2 - the bands between; 0: none to paint (walls,
                                                                                         a cross street) */
{   C3Row r; int i;
    if (C3_SideKind(g_vra, s, k, h, side) != SEC_PROFILE && (s->kind != SEC_OPEN || (s->kindFlags & 0x20))) return 0;
    C3_SectionAt(g_vra, s, k, h, 0, &r);
    for (i = 0; i < 4; i++) { int j = side ? 10 + i : 4 - i; u[i] = r.u[j]; hv[i] = r.h[j]; }
    return 1; }
static int TerrPickAt(int x, int y, int *part, int *band)
{   int k, best = -1; float bd = 70.0f * 70.0f; const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame;
    *part = 0; *band = -1;
    if (!g_lastOk || !g_open) return -1;
    for (k = g_meshLo; k <= g_meshHi && k < g_vc->n; k++) { const RoadSection *s = ViewSec(k); int side, b, j;
        if (s->kind != SEC_PROFILE && s->kind != SEC_OPEN) continue;
        for (side = 0; side < 2; side++) { double u[4], hv[4]; int hk = g_half && g_vc->piece[k].layout == 2;
            if (!g_bpaint && C3_SideKind(g_vra, s, k, hk, side) != SEC_PROFILE) continue;   /* (the Terrain toolbar: terrain sides only; the blocks: open road too) */
            if (!SideBand(s, k, hk, side, u, hv)) continue;
            for (b = 0; b < 3; b++) for (j = 1; j <= 3; j++) { double f = j / 4.0; float pt[3], sx, sy, d;
                C3_PointF(g_vc, F, k + 0.5, u[b] + (u[b + 1] - u[b]) * f, hv[b] + (hv[b + 1] - hv[b]) * f, pt); if (!Project(pt, &sx, &sy)) continue;
                d = (sx - x) * (sx - x) + (sy - y) * (sy - y); if (d < bd) { bd = d; best = k; *part = side + 1; *band = b; } } } }
    if (best < 0) best = PickAt(x, y, part);
    return best; }
/* the grid (Show grid; user, 2026-11-17: "regardless of painting it should always show the grid ... retexture road side, p0, p1, p2 and past it individually
   just simply by right clicking on the cell. please highlight the cell as i mouse over it"): beside the road, per piece and side, the cells 0 road side
   (road edge -> outer edge: the footpath / verge, cyan), 5 the road edge (the kerb face, the gutter: pink), 6 the road (grey), 1..3 the bands P0..P2 (yellow, orange, red: what the blocks paint), 4 past P2 (purple) - on a street
   (its buildings) only its road side, on a terrain side with buildings the cells before them; the one under the mouse filled bright.  Right-click: BandMenu */
static int BldCell(int b);
static int CellCount(const RoadSection *s, int k, int h, int side)   /* the ground cells of piece k's side (0 none: walls, a cross street) - every one, under buildings too
                                                                       (user, 2026-11-18: "the game should be a grid and i should be able to set each grid cell") */
{   int sk = C3_SideKind(g_vra, s, k, h, side);
    return sk == SEC_PROFILE || (sk == SEC_OPEN && !(s->kindFlags & 0x20)) ? 5 : 0; }
static void CellPts(const RoadSection *s, int k, int h, int side, double *u, double *hv)   /* its cells' edges as the mesh has them (C3_SectionAt): the road edge's top,
                                                                                            the outer edge, P0, P1, P2, 2000 past P2 */
{   C3Row r; int i; C3_SectionAt(g_vra, s, k, h, 0, &r);
    for (i = 0; i < 5; i++) { int j = side ? 9 + i : 5 - i; u[i] = r.u[j]; hv[i] = r.h[j]; }
    u[5] = r.u[side ? 14 : 0]; hv[5] = r.h[side ? 14 : 0]; }   /* (P3: the mesh's own last point - C3_FAR past P2) */
static int CellQuad(int j, int side, int c, double *u, double *h)   /* cell c of piece j's side: u, h = piece j's inner, outer, j + 1's outer, inner (square where the
                                                                       side ends: C3_SideBreak); 0 none.  Cell 5, the road edge (the kerb face, the gutter): a strip
                                                                       of road along it; 6 the road (its lanes on this side of the centre line) */
{   const RoadSection *a, *n; int ha, hn, need = c >= 5 ? 0 : c; double ua[6], hA[6], un[6], hN[6];
    if (j < 0 || j + 1 >= g_vc->n) return 0;
    a = ViewSec(j); n = ViewSec(j + 1); ha = g_half && g_vc->piece[j].layout == 2; hn = g_half && g_vc->piece[j + 1].layout == 2;
    if (need >= CellCount(a, j, ha, side)) return 0;
    CellPts(a, j, ha, side, ua, hA);
    if (CellCount(n, j + 1, hn, side) > need && !C3_SideBreak(g_vra, a, j, ha, n, j + 1, hn, side)) CellPts(n, j + 1, hn, side, un, hN);
    else { memcpy(un, ua, sizeof un); memcpy(hN, hA, sizeof hN); }
    if (c == 5) { double sg = side ? 1 : -1; u[0] = ua[0] - sg * 50; u[1] = ua[0]; u[2] = un[0]; u[3] = un[0] - sg * 50; h[0] = h[1] = h[2] = h[3] = 0; return 1; }
    if (c == 6) { double sg = side ? 1 : -1, ma = a->laneEdgeL + a->laneL * (250.0 / 256), mn = n->laneEdgeL + n->laneL * (250.0 / 256);   /* (the road: the centre line - C3_Lanes - */
        u[0] = ma; u[1] = ua[0] - sg * 50; u[2] = un[0] - sg * 50; u[3] = mn; h[0] = h[1] = h[2] = h[3] = 0;                                      /*  out to the road edge's strip) */
        return (u[1] - u[0]) * sg > 60 || (u[2] - u[3]) * sg > 60; }
    u[0] = ua[c]; h[0] = hA[c]; u[1] = ua[c + 1]; h[1] = hA[c + 1]; u[2] = un[c + 1]; h[2] = hN[c + 1]; u[3] = un[c]; h[3] = hN[c];
    if (g_vc->piece[j].layout == 2 && C3_FitInner(g_vc, j, ha) == side) {   /* a fork's inner side ends half way to the other road (course3d.h C3_InnerClamp): the cells past it are
                                                                              never drawn - none there, the one across it cut at it (user, 2026-11-23: "disable the grid cells that cant be
                                                                              drawn on ... 700-B cant use left hand side P0,P1") */
        double m0 = C3_FitMid(g_vc, j, ha), m1 = g_vc->piece[j + 1].layout == 2 || (g_vc->bfit && g_vc->bfit[j + 1]) ? C3_FitMid(g_vc, j + 1, ha) : m0, sg = side ? 1 : -1;
        if ((u[0] - m0) * sg >= 0 && (u[3] - m1) * sg >= 0) return 0;
        if ((u[1] - m0) * sg > 0) u[1] = m0; if ((u[2] - m1) * sg > 0) u[2] = m1;
        if ((u[0] - m0) * sg > 0) u[0] = m0; if ((u[3] - m1) * sg > 0) u[3] = m1; }
    return 1; }
static int CellRange(int *lo, int *hi)   /* the pieces the grid shows (round the camera) */
{   int kc = (int)(g_camS >= 0 ? g_camS : g_focus), back = 2 + (int)(g_dist * cos(g_pitch) / CE_L);   /* (the camera stands g_dist back from its point) */
    *lo = kc - back > g_meshLo ? kc - back : g_meshLo; *hi = kc + 30 < g_meshHi ? kc + 30 : g_meshHi; return kc; }
static int CellPickAt(int x, int y, int *part, int *cell)   /* the cell under frame pixel x, y (its piece; -1 none): *part 1 left / 2 right, *cell 0..4 - the
                                                               nearest piece's where cells overlap on the screen */
{   const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame; int j, side, c, q, lo, hi, kc, best = -1, bd = 1 << 30;
    *part = 0; *cell = -1;
    if (!g_lastOk || !g_open) return -1;
    kc = CellRange(&lo, &hi);
    for (j = lo; j < hi && j + 1 < g_vc->n; j++) for (side = 0; side < 2; side++) for (c = 0; c < 7; c++) { double u[4], h[4]; float sx[4], sy[4], p[3]; int in = 1, sg = 0;
        if (!CellQuad(j, side, c, u, h)) continue;
        if (g_vc->piece[j].layout == 2 && C3_FitInner(g_vc, j, g_half) == side && (side ? u[0] > C3_FitMid(g_vc, j, g_half) : u[0] < C3_FitMid(g_vc, j, g_half))) continue;   /* (a fork's
                                                                     half: its inner cells past the line half way to the other half are the other's ground - course3d.h C3_InnerClamp) */
        for (q = 0; q < 4 && in; q++) { C3_PointF(g_vc, F, j + (q >= 2), u[q], h[q] + 4, p); if (!Project(p, &sx[q], &sy[q])) in = 0; }
        for (q = 0; q < 4 && in; q++) { float cr = (sx[(q + 1) & 3] - sx[q]) * (y - sy[q]) - (sy[(q + 1) & 3] - sy[q]) * (x - sx[q]); int t = cr > 0 ? 1 : cr < 0 ? -1 : 0;
            if (t && sg && t != sg) in = 0; if (t) sg = t; }
        if (in && abs(j - kc) < bd) { bd = abs(j - kc); best = j; *part = side + 1; *cell = c; } }
    return best; }
static int CellPickAny(int x, int y, int *part, int *cell)   /* CellPickAt - and on a fork, the other road's cell when the click is on its ground: the editing switched to that
                                                               road (Edit split road B, as a B point chosen on the plan) - user, 2026-11-21 "Why cant i assign to these cells? the
                                                               cells need to fork off too right?" */
{   int k = CellPickAt(x, y, part, cell), h0 = g_half, p2, c2, k2;
    if (k >= 0 || !g_vc->frameB) return k;
    g_half = !h0; k2 = CellPickAt(x, y, &p2, &c2);
    if (k2 < 0 || g_vc->piece[k2].layout != 2) { g_half = h0; return k; }
    SendMessageA(g_half2, BM_SETCHECK, g_half ? BST_CHECKED : BST_UNCHECKED, 0); PropsFill();
    *part = p2; *cell = c2; return k2; }
static float g_gridFade = 1; static int g_gridUnder;   /* (g_gridUnder: the cell lies under buildings - GridCell: its outline only, faint, unless hot) */   /* (GridCell: the further from the camera the fainter - the grid is drawn over the frame, not hidden by what stands in front) */
/* the vertices Raise / Lower / Level work on (user, 2026-11-18: "raise level and lower applies only to vertex points ... highlighted when mouse over ... shown
   regardless in this mode"): per piece and side the curb's top, the verge's outer edge, P0, P1, P2 - on each piece's start line, as the mesh has them */
static int VtxScreenDu(const C3Frame *F, int k, int side, int v, double du, float *sx, float *sy)   /* vertex v of piece k's side du across on the screen (0: none / behind) */
{   const RoadSection *a; int hh; C3Row r; float p[3];
    if (k < 0 || k >= g_vc->n || !VtxOk(k, side, v)) return 0;
    a = ViewSec(k); hh = g_half && g_vc->piece[k].layout == 2; C3_SectionAt(g_vra, a, k, hh, 0, &r);
    C3_PointF(g_vc, F, k, r.u[side ? 9 + v : 5 - v] + du, r.h[side ? 9 + v : 5 - v] + 2, p);
    return Project(p, sx, sy) && *sx > -50 && *sy > -50 && *sx < g_lastW + 50 && *sy < g_lastH + 50; }
static int VtxScreen(const C3Frame *F, int k, int side, int v, float *sx, float *sy) { return VtxScreenDu(F, k, side, v, 0, sx, sy); }
static int g_vpSeg = -1;
static int g_wdOn, g_wdK[2], g_wdN, g_wdSide, g_wdV, g_wdX0, g_wdY0; static double g_wdO0[2], g_wdDx, g_wdDy;   /* (Widths: the edge being dragged - its pieces, how far out
                                                                                                          they were, the screen's pixels per unit outward) */
static void WidthDrag(int x, int y);   /* (VtxPickAt: the edge line it found - piece k's vertex to piece k + 1's; -1 a lone vertex) */
static int VtxPickAt(int x, int y, int *side, int *v)   /* the vertex nearest frame pixel x, y: the edge line under the mouse (user, 2026-11-18: "highlights the edge if i
                                                           mouse over the edge" - a vertex row from piece to piece, within 12 px) and its nearer end, else the vertex within
                                                           16 px; its piece (-1 none) */
{   const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame; int k, sd, vv, lo, hi, best = -1, pk = -1, ps = 0, pv = 0; float bd = 12.0f * 12.0f, pd = 16.0f * 16.0f, sx, sy, tx, ty;
    g_vpSeg = -1;
    if (!g_lastOk || !g_open) return -1;
    CellRange(&lo, &hi);
    for (k = lo; k <= hi; k++) for (sd = 0; sd < 2; sd++) for (vv = -1; vv < 5; vv++) { float d, ex, ey, ll, t;
        if (!VtxScreen(F, k, sd, vv, &sx, &sy)) continue;
        if (k + 1 <= hi && VtxScreen(F, k + 1, sd, vv, &tx, &ty)) {   /* (the edge line to the next piece) */
            ex = tx - sx; ey = ty - sy; ll = ex * ex + ey * ey; t = ll > 0 ? ((x - sx) * ex + (y - sy) * ey) / ll : 0; if (t < 0) t = 0; if (t > 1) t = 1;
            d = (sx + ex * t - x) * (sx + ex * t - x) + (sy + ey * t - y) * (sy + ey * t - y);
            if (d < bd) { bd = d; best = k + (t > 0.5f); *side = sd; *v = vv; g_vpSeg = k; } }
        d = (sx - x) * (sx - x) + (sy - y) * (sy - y); if (d < pd) { pd = d; pk = k; ps = sd; pv = vv; } }
    if (pk >= 0 && (best < 0 || pd < 6.0f * 6.0f)) { best = pk; *side = ps; *v = pv; g_vpSeg = -1; }   /* (right on a square: that vertex alone) */
    return best; }
static void VtxDraw(const C3Frame *F)   /* the vertices (Raise / Lower / Level on): small squares, the one under the mouse big, Level's first one green; the edge line
                                          under the mouse bold red */
{   int k, sd, vv, lo, hi, hk = -1, hs = 0, hv = 0, seg = -1; float sx, sy, tx, ty;
    if (g_wdOn) { hk = g_wdK[0]; hs = g_wdSide; hv = g_wdV; seg = g_wdN == 2 ? g_wdK[0] : -1; }   /* (Widths: the edge being dragged) */
    else if (g_hx >= 0 && !g_drag && ((g_bpaint >= 5 && g_bpaint <= 7) || g_bpaint == 10)) { int ww = 0, wh = 0; float sc; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f; hk = VtxPickAt((int)(g_hx * sc), (int)(g_hy * sc), &hs, &hv); seg = g_vpSeg; }
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    if (seg >= 0 && VtxScreen(F, seg, hs, hv, &sx, &sy) && VtxScreen(F, seg + 1, hs, hv, &tx, &ty)) { int o;
        SDL_SetRenderDrawColor(g_ren, 255, 60, 60, 255); for (o = -1; o <= 1; o++) { SDL_RenderLine(g_ren, sx + o, sy, tx + o, ty); SDL_RenderLine(g_ren, sx, sy + o, tx, ty + o); } }
    CellRange(&lo, &hi);
    for (k = lo; k <= hi; k++) for (sd = 0; sd < 2; sd++) for (vv = -1; vv < 5; vv++) { SDL_FRect q; int hot = k == hk && sd == hs && vv == hv, first = g_lvlOn && k == g_lvK0 && sd == g_lvSide && vv == g_lvV0;
        float r = hot ? 7.0f : first ? 6.0f : 3.0f;
        if (!VtxScreen(F, k, sd, vv, &sx, &sy)) continue;
        q.x = sx - r; q.y = sy - r; q.w = q.h = r * 2;
        if (hot) SDL_SetRenderDrawColor(g_ren, 255, 60, 60, 255); else if (first) SDL_SetRenderDrawColor(g_ren, 60, 255, 90, 255);
        else if (vv < 0) SDL_SetRenderDrawColor(g_ren, 120, 170, 255, 230); else SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 220);   /* (the road's edge: blue) */
        SDL_RenderFillRect(g_ren, &q); SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255); SDL_RenderRect(g_ren, &q); } }
static void GridCell(const C3Frame *F, int k, const double *u, const double *h, const unsigned char *col, int hot)   /* (u, h: piece k's inner, outer, k + 1's outer, inner) */
{   float p[3], x[4], y[4]; int j; SDL_Vertex v[4]; static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
    for (j = 0; j < 4; j++) { C3_PointF(g_vc, F, k + (j == 2 || j == 3), u[j], h[j] + 4, p); if (!Project(p, &x[j], &y[j])) return;
        if (x[j] < -12.0f * g_lastW || x[j] > 13.0f * g_lastW || y[j] < -12.0f * g_lastH || y[j] > 13.0f * g_lastH) return; }   /* (right by the eye: a cell across the whole view) */
    for (j = 0; j < 4; j++) { SDL_FColor fc; fc.r = col[0] / 255.0f; fc.g = col[1] / 255.0f; fc.b = col[2] / 255.0f; fc.a = hot ? 0.6f : g_gridUnder ? 0.0f : 0.12f * g_gridFade;
        v[j].position.x = x[j]; v[j].position.y = y[j]; v[j].color = fc; v[j].tex_coord.x = v[j].tex_coord.y = 0; }
    SDL_RenderGeometry(g_ren, NULL, v, 4, idx, 6);
    if (hot) SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 255); else SDL_SetRenderDrawColor(g_ren, col[0], col[1], col[2], (Uint8)((g_gridUnder ? 50 : 190) * g_gridFade));
    for (j = 0; j < 4; j++) SDL_RenderLine(g_ren, x[j], y[j], x[(j + 1) & 3], y[(j + 1) & 3]);
    if (hot) for (j = 0; j < 4; j++) SDL_RenderLine(g_ren, x[j] + 1, y[j] + 1, x[(j + 1) & 3] + 1, y[(j + 1) & 3] + 1); }   /* (bold) */
static int g_gridHk = -1, g_gridHp, g_gridHc;   /* the cell under the mouse (CellPickAt), found once per frame */
static int LanePickAt(int k, int x, int y);   /* (below) */
static void BlockGrid(const C3Frame *F, int kc)
{   static const unsigned char bc[7][3] = { { 60, 235, 235 }, { 255, 230, 60 }, { 255, 150, 40 }, { 255, 70, 70 }, { 190, 120, 255 }, { 255, 110, 200 }, { 215, 215, 215 } };
    int j, side, c, lo, hi, nl = 0; static struct { float x, y; int d; char t[12]; } lab[400];   /* (the ground cells' texture names, drawn over the grid) */
    g_gridHk = -1;
    if (g_hx >= 0 && !g_lsel && !g_drag) { int ww = 0, wh = 0; float sc; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f;   /* (the cell under the mouse) */
        g_gridHk = CellPickAt((int)(g_hx * sc), (int)(g_hy * sc), &g_gridHp, &g_gridHc); }
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    kc = CellRange(&lo, &hi);
    for (j = lo; j < hi && j + 1 < g_vc->n; j++) for (side = 0; side < 2; side++) for (c = 0; c < 7; c++) { double u[4], h[4];
        if (!CellQuad(j, side, c, u, h)) continue;
        g_gridFade = j <= kc + 4 ? 1.0f : 1.0f - 0.85f * (j - kc - 4) / 26.0f; if (g_gridFade < 0.15f) g_gridFade = 0.15f;
        if (c >= 1 && c <= 4) { const RoadSection *a = ViewSec(j); int ha = g_half && g_vc->piece[j].layout == 2, fb = C3_SideBld(g_vra, a, j, ha, side);   /* (under buildings) */
            g_gridUnder = C3_SideKind(g_vra, a, j, ha, side) == SEC_PROFILE ? fb && c >= BldCell(fb) : C3_FacadeH(g_vc, g_vra, j, ha, side) > 0; }
        else g_gridUnder = 0;
        {   int hot = j == g_gridHk && side + 1 == g_gridHp && c == g_gridHc && !(g_tpaint && g_bpaint == 4 && g_bCat == 3 && c != 0), ln;   /* (a footpath block: only the footpath lit) */
            if (hot && c == 6 && g_tpaint && g_bpaint == 4 && g_bCat == 0 && GetKeyState(VK_CONTROL) >= 0 && g_hx >= 0) {   /* (a Road block: the lane under the mouse lit, not the whole side -
                                                                                                                      user, 2026-11-19; Ctrl: the side, as a Ctrl+click paints) */
                int ww = 0, wh = 0; float sc; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f;
                if ((ln = LanePickAt(j, (int)(g_hx * sc), (int)(g_hy * sc))) >= 0) { const RoadSection *a = ViewSec(j), *b2 = ViewSec(j + 1); double lu[4], lh[4] = { 0, 0, 0, 0 };
                    lu[0] = -250.0 * a->lanesL + 250.0 * ln; lu[1] = lu[0] + 250; lu[3] = -250.0 * b2->lanesL + 250.0 * ln; lu[2] = lu[3] + 250;
                    GridCell(F, j, u, h, bc[c], 0); GridCell(F, j, lu, lh, bc[c], 1); continue; } }
            GridCell(F, j, u, h, bc[c], hot); }
        if (c <= 4 && !g_gridUnder && j >= kc - 2 && j <= kc + 12 && nl < 400) {   /* a ground cell: the name of the texture on it, at its middle (user, 2026-11-21: "label each cell (center) with the
                                                                     name of the texture please if its ground") - painted, else the side's own (its strip: C3_ProfileTex) */
            const RoadSection *a = ViewSec(j); int ha = g_half && g_vc->piece[j].layout == 2, t = C3_CellTex(g_vra, j, ha, side, c);
            if (t < 0) { int tx[14]; C3_ProfileTex(g_vra, (RoadSection *)a, j, ha, tx); t = side ? tx[c == 4 ? 13 : 9 + c] : tx[c == 4 ? 0 : 4 - c]; }
            if (t >= 0 && t < g_vra->ntex) { float pt[3]; C3_PointF(g_vc, F, j + 0.5, (u[0] + u[1] + u[2] + u[3]) / 4, (h[0] + h[1] + h[2] + h[3]) / 4 + 8, pt);
                if (Project(pt, &lab[nl].x, &lab[nl].y) && lab[nl].x > 0 && lab[nl].y > 24 && lab[nl].x < g_lastW && lab[nl].y < g_lastH) {
                    snprintf(lab[nl].t, sizeof lab[nl].t, "%.8s", g_vra->tex[t].name); lab[nl].d = abs(j - kc); nl++; } } } }
    {   static SDL_FRect used[400]; int nu = 0, d, i, q;   /* (nearest pieces first; a label that would cover one already drawn left out) */
        for (d = 0; d <= 14; d++) for (i = 0; i < nl; i++) { SDL_FRect r; float tw; if (lab[i].d != d || !lab[i].t[0]) continue;
            tw = (float)strlen(lab[i].t) * 8; r.x = lab[i].x - tw / 2 - 2; r.y = lab[i].y - 6; r.w = tw + 4; r.h = 12;
            for (q = 0; q < nu; q++) if (r.x < used[q].x + used[q].w && used[q].x < r.x + r.w && r.y < used[q].y + used[q].h && used[q].y < r.y + r.h) break;
            if (q < nu || nu >= 400) continue; used[nu++] = r;
            SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 150); SDL_RenderFillRect(g_ren, &r); SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 255); SDL_RenderDebugText(g_ren, r.x + 2, r.y + 2, lab[i].t); } } }
/* the lane of piece k under frame pixel x, y (0 .. 7 from the road's left edge, as course3d.h C3_Lanes lays them: 250 wide from -250 x lanesL); -1 none (user, 2026-11-18:
   "how do i nominate where the yellow lane is and where white lanes are": a Road block onto one lane - RrcExtra.lane) */
static int g_pickLane = -1;
static int LanePickAt(int k, int x, int y)
{   const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame; const RoadSection *a, *b; int j, q, n;
    if (k < 0 || k + 1 >= g_vc->n || !g_lastOk) return -1;
    a = ViewSec(k); b = ViewSec(k + 1); n = (int)a->lanesL + (int)a->lanesR; if (n > 8) n = 8;
    for (j = 0; j < n; j++) { double u[4]; float sx[4], sy[4], p[3]; int in = 1, sg = 0;
        u[0] = -250.0 * a->lanesL + 250.0 * j; u[1] = u[0] + 250; u[3] = -250.0 * b->lanesL + 250.0 * j; u[2] = u[3] + 250;   /* (piece k: 0, 1; piece k + 1: 2, 3) */
        for (q = 0; q < 4 && in; q++) { C3_PointF(g_vc, F, k + (q >= 2), u[q], 4, p); if (!Project(p, &sx[q], &sy[q])) in = 0; }
        for (q = 0; q < 4 && in; q++) { float cr = (sx[(q + 1) & 3] - sx[q]) * (y - sy[q]) - (sy[(q + 1) & 3] - sy[q]) * (x - sx[q]); int t = cr > 0 ? 1 : cr < 0 ? -1 : 0;
            if (t && sg && t != sg) in = 0; if (t) sg = t; }
        if (in) return j; }
    return -1; }
/* a block painted by a box of cells (user, 2026-11-22: "when i select a block if i drag over a cell it should start drawing a box and apply the block to all cells that
   i covered with the box after the mouse click is released and apply at once" - then "instead of a drag box in 2d, can you do a drag box in 3d when i select a block and
   then drag click on one of the cells?"): pressed on a cell and dragged to another, the box is every piece from the one to the other and every cell across from the one
   to the other (the grid's columns: the road, curb, verge, P0 .. P3 each side) - lit while dragged, painted on letting go, one undo step (TerrBegin / TerrEnd round
   it); let go on the cell it was pressed on: that cell, as a click */
static int g_boxOn, g_boxK0, g_boxQ0, g_boxK1, g_boxQ1;   /* (the pressed cell and the one under the mouse: piece, column) */
static int BoxCol(int side, int c) { int a = c == 6 ? 1 : c == 5 ? 2 : c + 3; return side ? a : -a; }   /* (across: the road 1, curb 2, verge 3, P0 .. P3 4 .. 7; - left) */
static int BoxCell(int q, int *side) { int a = q < 0 ? -q : q; *side = q > 0; return a == 1 ? 6 : a == 2 ? 5 : a - 3; }
static int BoxEach(int paint)   /* the box's cells: painted with the block chosen (paint), or lit; how many */
{   const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame; int j, q, side, c, n = 0, c0 = 0, c1 = 4, k0 = g_boxK0 < g_boxK1 ? g_boxK0 : g_boxK1, k1 = g_boxK0 < g_boxK1 ? g_boxK1 : g_boxK0,
        q0 = g_boxQ0 < g_boxQ1 ? g_boxQ0 : g_boxQ1, q1 = g_boxQ0 < g_boxQ1 ? g_boxQ1 : g_boxQ0; static const unsigned char yel[3] = { 255, 230, 60 };
    if (g_bCat == 0) c0 = c1 = 6; else if (g_bCat == 1) c0 = c1 = 5; else if (g_bCat == 3) c0 = c1 = 0;   /* (the cells the block's category paints: PicPaintAt) */
    for (j = k0; j <= k1 && j + 1 < g_vc->n; j++) for (q = q0; q <= q1; q++) { double u[4], h[4];
        if (!q) continue; c = BoxCell(q, &side); if (c < c0 || c > c1 || !CellQuad(j, side, c, u, h)) continue;
        if (g_vc->piece[j].layout == 2 && C3_FitInner(g_vc, j, g_half) == side && (side ? u[0] > C3_FitMid(g_vc, j, g_half) : u[0] < C3_FitMid(g_vc, j, g_half))) continue;   /* (as CellPickAt) */
        if (paint) PicPaintAt(j, side + 1, c); else GridCell(F, j, u, h, yel, 1);
        n++; }
    return n; }
static void Pick3D(int x, int y, int extend)   /* a click in the 3D view: choose the piece there (and the part: the road, left / right of it) - or paint it */
{   int part, band, best;
    if (g_tpaint && g_bpaint == 4) { int cell; best = CellPickAny(x, y, &part, &cell);   /* (a block: the cell - a Road block: the lane under the mouse, Ctrl: the whole side) */
        if (best >= 0) { g_pickLane = g_bCat == 0 && GetKeyState(VK_CONTROL) >= 0 ? LanePickAt(best, x, y) : -1; PicPaintAt(best, part, cell); g_pickLane = -1; } return; }
    if (g_tpaint && g_bpaint == 8) { NoteAt(x, y); return; }   /* (Note) */
    if (g_tpaint && g_bpaint == 7 && g_lcMode != 2) { int side, v, cell; best = VtxPickAt(x, y, &side, &v);   /* (Level: cell by cell - unless pressed on a vertex's square) */
        if (g_lcMode == 1 || best < 0 || g_vpSeg >= 0) { best = CellPickAny(x, y, &part, &cell); if (best >= 0 && part && cell >= 0 && cell <= 4) { g_lcMode = 1; LevelCell(best, part - 1, cell); } return; }
        g_lcMode = 2; }
    if (g_tpaint && g_bpaint >= 5 && g_bpaint <= 7) { int side, v, seg; best = VtxPickAt(x, y, &side, &v); seg = g_vpSeg; if (best < 0) return;   /* (Raise / Lower / Level: the vertex - */
        if (seg >= 0 && g_bpaint != 7) { HeightV(seg, side, v); HeightV(seg + 1, side, v); } else HeightV(best, side, v); return; }                 /*  Raise / Lower on an edge: both its ends) */
    if (g_tpaint && g_bpaint == 10) { WidthDrag(x, y); return; }   /* (Widths: an edge dragged sideways) */
    if (g_tpaint && g_bpaint == 9) { int cell; best = CellPickAny(x, y, &part, &cell); if (best >= 0 && part) FlattenAt(best, part - 1, cell); return; }   /* (Flatten: the cell) */
    if (g_tpaint) { best = TerrPickAt(x, y, &part, &band); if (best >= 0) TerrPaintAt(best, part, band); return; }
    best = PickAt(x, y, &part);
    if (best < 0) return;
    if (g_paint) { PaintAt(best, part); return; }
    if (!extend) PartSet(part); g_keepCam = 1; SelectPiece(best, extend); g_keepCam = 0; }
/* the 3D view's camera: the game's viewer's own (viewer.inc ViewerCamera) worked out here too, nothing drawn - the picking (PickAt, CellPickAt, VtxPickAt ...)
   and the overlay (g_ovRec) are in the game's picture's pixels (user, 2026-12-17: the editor's own flat view gone - "i only care about true 3d") */
static double ViewMidB(double q) { int k = (int)floor(q); const RoadPiece *p; if (k < 0) k = 0; if (k >= g_vc->n) k = g_vc->n - 1; p = &g_vc->piece[k];
    return p->layout == 2 ? (p->halfB.edgeL + p->halfB.edgeR) * 0.5 : (p->halfA.edgeL + p->halfA.edgeR) * 0.5; }   /* (viewer.inc W3MidB) */
static void ViewCamera(int w, int h)   /* (w x h: the panel; the picture in it at g_pic*) */
{   float view[16], proj[16], eye[3], at[3], fwd[3], up[3] = { 0, 1, 0 }, len; double hd, s = g_camS; int k = (int)g_camS; const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame;
    if (k < 0) k = 0; if (k > g_vc->n - 2) k = g_vc->n - 2; if (s < k) s = k; if (s > k + 1) s = k + 1;
    C3_PointF(g_vc, F, s, (g_half ? ViewMidB(s) : C3_RoadMid(g_vc, s)) + g_camU, 0, at); at[1] += 150;
    hd = F[k].heading + (F[k + 1].heading - F[k].heading) * (s - k) + g_yaw;
    eye[0] = at[0] - (float)(sin(hd) * cos(g_pitch) * g_dist); eye[2] = at[2] - (float)(cos(hd) * cos(g_pitch) * g_dist); eye[1] = at[1] + (float)(sin(g_pitch) * g_dist);
    fwd[0] = at[0] - eye[0]; fwd[1] = at[1] - eye[1]; fwd[2] = at[2] - eye[2]; len = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]); if (len > 0) { fwd[0] /= len; fwd[1] /= len; fwd[2] /= len; }
    R3_LookTo(view, eye, fwd, up);
    R3_Persp(proj, g_picW * 0.5f / 0.62f, g_picW * 0.5f / 0.62f, g_picW * 0.5f, g_picH * 0.5f, (int)g_picW, (int)g_picH, 20.0f, 160000.0f);   /* (viewer.inc ViewerCamera: the picture's shape) */
    R3_Mul(g_lastVp, view, proj); g_lastW = w; g_lastH = h; g_lastOk = 1;
    g_meshLo = k - 40 < 0 ? 0 : k - 40; g_meshHi = k + CE_RANGE > g_vc->n - 1 ? g_vc->n - 1 : k + CE_RANGE; }   /* (the pieces picked from / labelled round the camera) */
static void Render3D(void)
{   int w = 0, h = 0, k, kc;
    if (!g_ren) return;
    SDL_GetCurrentRenderOutputSize(g_ren, &w, &h);
    if (!g_open || w < 16 || h < 16) { SDL_SetRenderDrawColor(g_ren, 30, 32, 40, 255); SDL_RenderClear(g_ren); SDL_RenderPresent(g_ren); return; }
    k = g_focus < g_vc->n ? g_focus : g_vc->n - 1;
    if (g_camS < 0) g_camS = k + 0.5; if (g_camS > g_vc->n - 2) g_camS = g_vc->n - 2; kc = (int)g_camS;   /* (kc: the piece the camera is at) */
    if (g_vwShown && g_vw && g_vw->picW > 0.05f && g_vw->picH > 0.05f) { g_picX = g_vw->picX * w; g_picY = g_vw->picY * h; g_picW = g_vw->picW * w; g_picH = g_vw->picH * h; }   /* (the game's picture: bars beside it) */
    else { g_picX = g_picY = 0; g_picW = (float)w; g_picH = (float)h; }
    ViewCamera(w, h);
    if (!g_vwShown || !g_ov) {   /* no picture yet: the game starting (a progress bar - its own loading stages), or not running */
        SDL_SetRenderDrawColor(g_ren, 30, 32, 40, 255); SDL_RenderClear(g_ren); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        if (g_vwProc && g_vw) { float bw = w * 0.6f, bx = (w - bw) * 0.5f, by = h * 0.5f - 10, pc = g_vw->progress / 1000.0f; DWORD el = (GetTickCount() - g_vwT0) / 1000; char t1[200], t2[64];
            SDL_FRect panel = { bx - 20, by - 46, bw + 40, 98 }, track = { bx, by, bw, 20 }, fill = { bx, by, bw * pc, 20 };
            if (pc <= 0) { float ph = (float)((GetTickCount() / 8) % (unsigned)(bw > 60 ? bw - 60 : 1)); fill.x = bx + ph; fill.w = 60; }   /* (no stage yet - the game starting: a moving block, so it is seen working) */
            SDL_SetRenderDrawColor(g_ren, 10, 12, 18, 215); SDL_RenderFillRect(g_ren, &panel);
            SDL_SetRenderDrawColor(g_ren, 60, 64, 76, 255); SDL_RenderFillRect(g_ren, &track);
            SDL_SetRenderDrawColor(g_ren, 120, 255, 140, 255); SDL_RenderFillRect(g_ren, &fill);
            SDL_SetRenderDrawColor(g_ren, 200, 205, 215, 255); SDL_RenderRect(g_ren, &track);
            _snprintf(t1, sizeof t1 - 1, "TRUE 3D  -  %s", g_vw->stage[0] ? g_vw->stage : "starting the game"); t1[sizeof t1 - 1] = 0;
            if (pc > 0) sprintf(t2, "%d %%   %lu s", (int)(pc * 100), el); else sprintf(t2, "%lu s", el);
            SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 255); SDL_RenderDebugText(g_ren, bx, by - 26, t1);
            SDL_RenderDebugText(g_ren, bx, by + 32, t2); busy3D = 1; }
        else { SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 255); SDL_RenderDebugText(g_ren, 20, h * 0.5f, "TRUE 3D: the game is not running - Reload game (F6) starts it"); }
        SDL_RenderPresent(g_ren); return; }
    {   static DWORD last; DWORD t = GetTickCount(); if (t - last < 12) return; last = t; }   /* (the game draws about 60 a second: no more lists than that - the main loop spins while busy) */
    g_ovRec = 1; g_ovN = 0; g_ovP = g_ov->buf[(g_ov->cur & 1) ^ 1].p;   /* (from here on everything drawn goes to the game: the overlay over its picture) */
    if (g_showText) {   static SDL_FRect used[1200]; int nu = 0, d; SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);  /* every piece's number on the road (small); out from the focus, a label that would cover a nearer one is left out */
        for (d = 0; d <= g_meshHi - g_meshLo + 1 && nu < 1200; d++) { int s2;
            for (s2 = 0; s2 < (d ? 2 : 1); s2++) { int j = s2 ? kc - d : kc + d, sel, u, hb, split; float pt[3], sx, sy, tw; char lb[24]; SDL_FRect r;
                if (j < g_meshLo || j > g_meshHi || j >= g_vc->n) continue;
                split = g_vc->piece[j].layout == 2 && g_vc->frameB && !(g_vc->bdead && g_vc->bdead[j]);   /* (a split road: each carriageway its own number, -A / -B - user, 2026-11-22
                                                                                                         "why arent the labels appearing for the fork? they should be label -B postfix maybe and -A?") */
                for (hb = 0; hb <= split; hb++) { const RoadPiece *p0 = &g_vc->piece[j], *p1 = j + 1 < g_vc->n && g_vc->piece[j + 1].layout == 2 ? &g_vc->piece[j + 1] : p0; int on = j == k && (!split || hb == (g_half != 0));
                    if (hb) C3_PointF(g_vc, g_vc->frameB, j + 0.5, (p0->halfB.edgeL + p1->halfB.edgeL) * 0.5, 40, pt);   /* (a split: A's number left of the line between the two roads, B's right of
                                                                     it - side by side, both shown where the roads still touch: user, 2026-11-22 "if i have 4 lanes i should be able to split off immediately ... A & B") */
                    else if (split) C3_PointF(g_vc, g_vc->frame, j + 0.5, (p0->halfA.edgeR + p1->halfA.edgeR) * 0.5, 40, pt);
                    else C3_PointF(g_vc, g_vc->frame, j + 0.5, C3_RoadMid(g_vc, j + 0.5), 40, pt);
                    if (!Project(pt, &sx, &sy) || sx < 0 || sy < 24 || sx > w || sy > h) continue;
                    if (split) sprintf(lb, "%d-%c", j, hb ? 'B' : 'A'); else sprintf(lb, "%d", j);
                    tw = (float)strlen(lb) * 8; r.x = split ? (hb ? sx + 2 : sx - tw - 4) : sx - tw / 2 - 1; r.y = sy - 5; r.w = tw + 2; r.h = 10;
                    for (u = 0; u < nu; u++) if (r.x < used[u].x + used[u].w && used[u].x < r.x + r.w && r.y < used[u].y + used[u].h && used[u].y < r.y + r.h) break;
                    if (u < nu || nu >= 1200) continue; used[nu++] = r; sel = IsSel(j);
                    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 140); SDL_RenderFillRect(g_ren, &r);
                    if (on) SDL_SetRenderDrawColor(g_ren, 255, 120, 40, 255); else if (sel) SDL_SetRenderDrawColor(g_ren, 255, 230, 60, 255); else if (hb) SDL_SetRenderDrawColor(g_ren, 150, 200, 255, 255); else SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 255);
                    SDL_RenderDebugText(g_ren, r.x + 1, r.y + 1, lb); } } }
        for (d = 0; d < 5; d++) { int j = g_lvFin[d]; float pt[3], sx, sy, tw; char lb[24]; SDL_FRect r;   /* each level's finish, over the numbers */
            if (j < 0 || j < g_meshLo || j > g_meshHi || j >= g_vc->n) continue;
            C3_PointF(g_vc, g_vc->frame, j + 0.5, C3_RoadMid(g_vc, j + 0.5), 160, pt); if (!Project(pt, &sx, &sy) || sx < 0 || sy < 24 || sx > w || sy > h) continue;
            sprintf(lb, "LEVEL %d FINISH", d + 1); tw = (float)strlen(lb) * 8; r.x = sx - tw / 2 - 3; r.y = sy - 7; r.w = tw + 6; r.h = 14;
            if (d + 1 == g_level) SDL_SetRenderDrawColor(g_ren, 200, 160, 0, 220); else SDL_SetRenderDrawColor(g_ren, 170, 20, 20, 220);
            SDL_RenderFillRect(g_ren, &r); SDL_SetRenderDrawColor(g_ren, 255, 255, 255, 255); SDL_RenderDebugText(g_ren, r.x + 3, r.y + 3, lb); } }
    {   const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame;   /* the paint grid, the focus piece's fields (course_marks.h - the game renderer draws the same) */
        if (g_paint) { int v = 0, has = BrushValue(&v); const Brush *b = &g_brush[g_brushI]; CM_Grid(g_ren, g_vc, F, kc - 60, kc + 160, Project, ViewSec, has ? b->off : 0, b->size, b->step, v); }
        if (g_showMarks && k + 1 < g_vc->n) CM_Marks(g_ren, g_vc, F, ViewSec(k), k, Project);
        if (g_showMarks) { int q; for (q = 0; q < 2; q++) { int kk = (q ? g_optSnow1 : g_optSnow0) - 1; if (kk >= kc - 60 && kk <= kc + 160 && kk + 1 < g_vc->n) {   /* (the course's snow markers) */
                SDL_SetRenderDrawColor(g_ren, 235, 245, 255, 255); CM_Label(g_ren, g_vc, F, Project, kk + 0.5, 0, 0, q ? "FULL SNOW" : "SNOW STARTS", -40); } } }
        if (g_grid) BlockGrid(F, kc);
        if ((g_showMarks || g_grid) && k + 1 < g_vc->n) { int sd; double u[4], h[4];   /* P3: the cell past P2, named as the points are (user, 2026-11-22 "anything beyond P2 can we name P3 and also give
                                                                                         them labels and show them in the grid") - its middle on the chosen piece */
            int pk[2] = { k, kc }, q; for (q = 0; q < (kc != k ? 2 : 1); q++) for (sd = 0; sd < 2; sd++) if (CellQuad(pk[q], sd, 4, u, h)) {   /* (and on the piece the camera is at: P0 .. P2's too) */
                SDL_SetRenderDrawColor(g_ren, 200, 120, 255, 255); CM_Label(g_ren, g_vc, F, Project, pk[q] + 0.5, (u[0] + u[1] + u[2] + u[3]) * 0.25, (h[0] + h[1] + h[2] + h[3]) * 0.25, "P3", -5); } }
        if (g_showVtx || (g_bpaint >= 5 && g_bpaint <= 7) || g_bpaint == 10) VtxDraw(F);   /* (Show vertex points, or Raise / Lower / Level on: the vertices, grid or not) */
        if (g_tpaint) { int j, side, i; static const unsigned char pc[3][3] = { { 255, 230, 60 }, { 255, 150, 40 }, { 255, 70, 70 } };   /* (the Terrain toolbar: the bands' edges -
                                                                                                         P0 yellow, P1 orange, P2 red - along the terrain pieces near the view) */
            for (j = kc - 40 > g_meshLo ? kc - 40 : g_meshLo; j < kc + 120 && j < g_meshHi && j + 1 < g_vc->n; j++) { const RoadSection *a = ViewSec(j), *b = ViewSec(j + 1);
                int hj = g_half && g_vc->piece[j].layout == 2, hj1 = g_half && g_vc->piece[j + 1].layout == 2;
                for (side = 0; side < 2; side++) for (i = 0; i < 3; i++) { float p0[3], p1[3], x0, y0, x1, y1; int o = (i * 2 + side) * 2;
                    if (C3_SideKind(g_vra, a, j, hj, side) != SEC_PROFILE || C3_SideKind(g_vra, b, j + 1, hj1, side) != SEC_PROFILE) break;   /* (terrain sides only) */
                    C3_PointF(g_vc, F, j, a->profile[o], a->profile[o + 1], p0); C3_PointF(g_vc, F, j + 1, b->profile[o], b->profile[o + 1], p1);
                    if (!Project(p0, &x0, &y0) || !Project(p1, &x1, &y1)) continue;
                    SDL_SetRenderDrawColor(g_ren, pc[i][0], pc[i][1], pc[i][2], 255); SDL_RenderLine(g_ren, x0, y0, x1, y1);
                    if (j == kc) { char lb[8]; sprintf(lb, "P%d", i); SDL_RenderDebugText(g_ren, x0 + 3, y0 - 10, lb); } } } } }
    if (g_showText) {   char tx[220]; RoadSection *s = Sec(k, g_half);
        sprintf(tx, "%s   piece %d (%s)  curve %d  hill %d  lanes %d+%d   |  click: choose a piece (hold and move / Shift: several)   right-drag: look round   wheel: distance   WASD: move",
            "TRUE 3D", k, KindName(s->kind), s->curve, s->hill, s->lanesL, s->lanesR);
        SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255); SDL_FRect bg = { g_picX, g_picY, g_picW, 22 }; SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 150); SDL_RenderFillRect(g_ren, &bg);
        SDL_SetRenderDrawColor(g_ren, 120, 255, 140, 255); SDL_RenderDebugText(g_ren, g_picX + 8, g_picY + 7, tx); }
    if (g_boxOn && (g_boxK1 != g_boxK0 || g_boxQ1 != g_boxQ0)) { SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); BoxEach(0); }   /* (a block's box being dragged: its cells lit) */
    g_ovRec = 0; { int bf = (g_ov->cur & 1) ^ 1; g_ov->buf[bf].w = w; g_ov->buf[bf].h = h; g_ov->buf[bf].px = g_picX; g_ov->buf[bf].py = g_picY; g_ov->buf[bf].pw = g_picW; g_ov->buf[bf].ph = g_picH; g_ov->buf[bf].n = g_ovN; g_ov->cur = bf; g_ov->seq++; } }   /* (the game draws it: viewer.inc ViewerOvDraw) */

/* ---------------------------------------------------------------- main window */
static void Layout(void)
{   RECT rc; int W, H, top = 68, sb = 22, lw = -4, pw = 500, bh = 230;   /* (lw: no piece list - the user's note 2026-11-18 "remove the piece side list") */ GetClientRect(g_main, &rc); W = rc.right; H = rc.bottom;
    SendMessageA(g_statusw, WM_SIZE, 0, 0);
    ShowWindow(g_list, SW_HIDE);
    top -= 34;   /* (no Edit Part button) */
    MoveWindow(g_gridChk, W - pw + 4, top + 34, pw / 3 - 8, 22, TRUE); MoveWindow(g_vtxChk, W - pw + pw / 3, top + 34, pw / 3 - 4, 22, TRUE); MoveWindow(g_textChk, W - pw + 2 * pw / 3, top + 34, pw / 3 - 4, 22, TRUE);
    MoveWindow(g_stopBtn, W - pw, top + 60, pw, 28, TRUE);
    ShowWindow(g_hBtn[3], SW_HIDE); MoveWindow(g_noteBtn, W - pw, top + 92, pw, 26, TRUE);   /* (Note; Heights... gone: its toolbar always shown) */
    {   static const int col[6] = { 3, 0, 4, 2, 1, 5 }; int i, cw = pw / 6;   /* (shown Road, Curbs, Footpaths, Ground, Buildings, Walls - user, 2026-11-19; Walls 2026-11-22) */
        for (i = 0; i < 6; i++) { MoveWindow(g_blkLab[i], W - pw + col[i] * cw + 2, top + 124, cw - 4, 18, TRUE); { int y = i == 3 ? 166 : 144; MoveWindow(g_blk[i], W - pw + col[i] * cw, top + y, cw - (col[i] < 5 ? 2 : 0), H - top - sb - y - 62, TRUE); } }
        MoveWindow(g_fpRaiseChk, W - pw + col[3] * cw + 8, top + 144, cw - 10, 20, TRUE); }
    MoveWindow(g_blkHint, W - pw + 2, H - sb - 60, pw - 4, 58, TRUE);
    MoveWindow(g_view, lw + 4, top + 34, W - lw - pw - 8, H - top - 34 - sb - bh - 4, TRUE);   /* (under row 2: Clear course, New track, Big plan, Show fields) */
    if (g_hBar && IsWindowVisible(g_hBar)) HBarToggle();   /* (the toolbars stay over the view's top left) */
    MoveWindow(g_plan, lw + 4, H - sb - bh, (W - lw - pw - 8) / 2 - 2, bh, TRUE);
    MoveWindow(g_prof, lw + 4 + (W - lw - pw - 8) / 2 + 2, H - sb - bh, (W - lw - pw - 8) / 2 - 2, bh, TRUE); }
static HWND Button(const char *t, int id, int x, int w) { HWND b = CreateWindowA("BUTTON", t, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, 5, w, 26, g_main, (HMENU)(INT_PTR)id, NULL, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0); return b; }
static void EditStart(int row)
{   RECT r; char t[64]; if (!g_open || row < 0 || row >= NFLD) return;
    ListView_GetSubItemRect(g_props, row, 1, LVIR_BOUNDS, &r);
    ListView_GetItemText(g_props, row, 1, t, sizeof t); if (!strcmp(t, "(several)")) t[0] = 0; else { char *sp = strchr(t, ' '); if (sp) *sp = 0; }
    g_editRow = row; SetWindowTextA(g_edit, t); MoveWindow(g_edit, r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE); ShowWindow(g_edit, SW_SHOW); SetFocus(g_edit); SendMessageA(g_edit, EM_SETSEL, 0, -1); }
static WNDPROC g_editOld;
static LRESULT CALLBACK EditProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   if (m == WM_KEYDOWN && (wp == VK_RETURN || wp == VK_ESCAPE)) { if (wp == VK_RETURN) { char t[64]; GetWindowTextA(w, t, sizeof t); ApplyField(g_editRow, t); } ShowWindow(w, SW_HIDE); SetFocus(g_props); return 0; }
    if (m == WM_KILLFOCUS) ShowWindow(w, SW_HIDE);
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    return CallWindowProcA(g_editOld, w, m, wp, lp); }
/* ---------------------------------------------------------------- the visual pickers
   Double-click a field: a picker for it - the textures / sprites / object rows it can name (thumbnails from the piece's own texture sets, the mod's HD
   pictures where there are some), the kinds, the flag bits, or a slider for a number (the 3D view follows while it moves).  Enter on a field: type the value */
enum { PK_THUMB = 1, PK_KIND, PK_FLAGS, PK_NUM };
enum { IDP_ICONS = 300, IDP_BOX, IDP_TRACK, IDP_EDIT, IDP_SET, IDP_CLOSE, IDP_INFO, IDP_BIT0 = 310 };
#define PK_TS 84   /* thumbnail size */
static HWND g_pick, g_pkIcons, g_pkBox, g_pkTrack, g_pkEdit, g_pkSet, g_pkInfo, g_pkClose, g_pkBits[8]; static HIMAGELIST g_pkImg;
static int g_pkBrush;   /* 1 = the picker chooses the paint brush's value (not the chosen pieces') */
static int g_pkRow = -1, g_pkKind, g_pkSync, g_pkFor[3] = { -1, -1, -1 };   /* g_pkFor: the row / piece / half the thumbnails are of */
static HBITMAP g_thumb[8192], g_thumbNone; static const void *g_thumbOf;
static int PickKindOf(int off)
{   if (off == 0x148 || off == 0x149 || off == 0x14a || off == 0x14b || off == 0x40 || off == 0x50 || off == 0x63) return PK_THUMB;
    if (off == 0x3c) return PK_KIND;
    if (off == 0x37 || off == 0x41 || off == 0x51 || off == 0x64) return PK_FLAGS;
    return PK_NUM; }
static const char *BitName(int off, int b)
{   static const char *const kf[8] = { "bit 0x01", "bit 0x02", "bit 0x04", "banked verge left", "banked verge right", "cross street (open road: at road level, no sidewalk)", "forces a tunnel", "a pit / line object" };
    static const char *const sf[8] = { "mirrored", "right of the centre line", "bit 0x04", "bit 0x08", "bit 0x10", "bit 0x20", "bit 0x40", "bit 0x80" };
    static const char *const rf[8] = { "mirrored", "right side", "bit 0x04", "bit 0x08", "bit 0x10", "bit 0x20", "bit 0x40", "bit 0x80" };
    return off == 0x37 ? kf[b] : off == 0x64 ? rf[b] : sf[b]; }
/* the picture of code (slot * 64 + entry) for field off at piece k / half h: a texture, -2 = an entry without a picture of its own, -1 = no such entry */
static int PickTex(int off, unsigned code, int k, int h)
{   RxSet *st = RX_SetFor(&g_ra, k, h, (int)(code >> 6) & 3); int r0 = 0, ax, ay; unsigned t = 0;
    if (!st) return -1;
    if (off == 0x40 || off == 0x50) { int x = RX_NarrTex(&g_ra, k, h, code, 4, 1, &ax, &ay); return x >= 0 ? x : RX_Entry(st, 4, code, &r0, 1) ? -2 : -1; }
    if (off == 0x63) { int x = RX_NarrTex(&g_ra, k, h, code, 0, 0, &ax, &ay); return x >= 0 ? x : RX_Entry(st, 0, code, NULL, 0) ? -2 : -1; }
    if (off == 0x14a || off == 0x14b) { if (!RX_Entry(st, 5, code, NULL, 0)) return -1; t = RX_Lookup(st, 5, code, &r0, 1); }
    else { if (!RX_Entry(st, 1, code, NULL, 0)) return -1; t = RX_Lookup(st, 1, code, NULL, 0); if (!t) t = RX_Lookup(st, 1, code, &r0, 1); }
    if (t) { int x = RX_TexIn(&g_ra, st, t); if (x >= 0) return x; }
    return -2; }
static HBITMAP ThumbMakeEx(int tx, int cover);
static HBITMAP ThumbMake(int tx) { return ThumbMakeEx(tx, 0); }
static HBITMAP ThumbMakeEx(int tx, int cover)   /* texture tx fitted into PK_TS x PK_TS on a chequer (the see-through parts); cover: filling it (the middle of a
                                                  wide ground strip: its look, not a thin line) */
{   BITMAPINFO bi; unsigned *d = NULL, *px = NULL; HBITMAP b; int w = 0, h = 0, x, y; HDC dc = GetDC(NULL);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); ReleaseDC(NULL, dc); if (!b || !d) return b;
    for (x = 0; x < PK_TS * PK_TS; x++) d[x] = (((x % PK_TS) / 7 + (x / PK_TS) / 7) & 1) ? 0xffd6d6d6 : 0xffbcbcbc;
    if (tx >= 0 && tx < g_ra.ntex) { const RxTex *t = &g_ra.tex[tx]; px = HdPicture(t, &w, &h); if (!px) { px = RX_Rgba(&g_ra, t); w = t->w; h = t->h; } }
    if (px && w > 0 && h > 0) { double sc = (double)(PK_TS - 4) / (w > h ? w : h); int ow = (int)(w * sc), oh = (int)(h * sc), ox = (PK_TS - ow) / 2, oy = (PK_TS - oh) / 2, cx = 0;
        if (cover) { sc = (double)PK_TS / (w < h ? w : h); ow = oh = PK_TS; ox = oy = 0; cx = (int)((w * sc - PK_TS) / 2); }   /* (cx: the middle across) */
        if (ow < 1) ow = 1; if (oh < 1) oh = 1;
        for (y = 0; y < oh; y++) for (x = 0; x < ow; x++) { int sx = (int)((x + cx) / sc), sy = (int)(y / sc); unsigned c; if (sx >= w) sx = w - 1; if (sy >= h) sy = h - 1;
            c = px[sy * w + sx]; if ((c >> 24) >= 128) d[(oy + y) * PK_TS + ox + x] = 0xff000000u | ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff); } }
    else { for (x = 0; x < PK_TS; x++) { d[x * PK_TS + x] = 0xff606060; d[x * PK_TS + PK_TS - 1 - x] = 0xff606060; } }   /* (no picture: a cross) */
    free(px); return b; }
static HBITMAP Thumb(int tx)
{   int i;
    if (g_thumbOf != g_ra.file) { for (i = 0; i < 8192; i++) if (g_thumb[i]) { DeleteObject(g_thumb[i]); g_thumb[i] = NULL; } g_thumbOf = g_ra.file; }
    if (tx < 0 || tx >= 8192) { if (!g_thumbNone) g_thumbNone = ThumbMake(-1); return g_thumbNone; }
    if (!g_thumb[tx]) g_thumb[tx] = ThumbMake(tx);
    return g_thumb[tx]; }
/* set field fi of the chosen pieces to v without an undo step of its own (the slider: one step per drag) */
static void PickLive(int v)
{   const Fld *f = &g_fld[g_pkRow]; int i;
    if (!g_pkUndo) { Undo *u = UndoBegin(g_sel, g_nsel); g_pkUndo = u; }
    for (i = 0; i < g_nsel; i++) { RoadSection *sc = Sec(g_sel[i], g_half); FSet(sc, f, v); Derive(sc, f->off); if (g_c.piece[g_sel[i]].layout != 2 && g_half == 0) g_c.piece[g_sel[i]].halfB = g_c.piece[g_sel[i]].halfA; }
    g_dirty = 1; Redraw(); }
static void PickLiveEnd(void) { if (g_pkUndo) { PickLiveEnd0(); PropsFill(); Redraw(); } }
static void FlagSet(int fi, int bit, int on)   /* one flag bit of field fi on / off on all the chosen pieces */
{   const Fld *f = &g_fld[fi]; int i; Undo *u; if (!g_open || !g_nsel) return;
    u = UndoBegin(g_sel, g_nsel);
    for (i = 0; i < g_nsel; i++) { RoadSection *sc = Sec(g_sel[i], g_half); int v = FGet(sc, f); FSet(sc, f, on ? v | bit : v & ~bit); Derive(sc, f->off);
        if (g_c.piece[g_sel[i]].layout != 2 && g_half == 0) g_c.piece[g_sel[i]].halfB = g_c.piece[g_sel[i]].halfA; }
    UndoEnd(u); Status("%s: %s %s on %d piece%s", f->name, BitName(f->off, 0) ? "" : "", on ? "set" : "cleared", g_nsel, g_nsel == 1 ? "" : "s"); PropsFill(); Redraw(); }
static void PickLayout(void)
{   RECT rc; int W, H, i; if (!g_pick) return; GetClientRect(g_pick, &rc); W = rc.right; H = rc.bottom;
    MoveWindow(g_pkInfo, 8, 6, W - 16, 72, TRUE);
    MoveWindow(g_pkIcons, 8, 82, W - 16, H - 82 - 40, TRUE); MoveWindow(g_pkBox, 8, 82, W - 16, H - 82 - 40, TRUE);
    for (i = 0; i < 8; i++) MoveWindow(g_pkBits[i], 12, 86 + i * 28, W - 24, 24, TRUE);
    MoveWindow(g_pkTrack, 8, 86, W - 16, 34, TRUE); MoveWindow(g_pkEdit, 8, 128, 160, 24, TRUE); MoveWindow(g_pkSet, 176, 127, 90, 26, TRUE);
    MoveWindow(g_pkClose, W - 98, H - 34, 90, 28, TRUE); }
static void PickFill(void)   /* the picker for the field g_pkRow of the choice (again after any change) */
{   const Fld *f; int k, h, v, mixed = 0, j, kind; char t[600];
    if (!g_pick || !IsWindowVisible(g_pick) || g_pkRow < 0 || g_pkRow >= NFLD || !g_open || !g_nsel) return;
    if (g_pkUndo) return;   /* (while the slider is dragged: as it is) */
    f = &g_fld[g_pkRow]; k = g_sel[0]; h = g_half && g_c.piece[k].layout == 2; v = FGet(Sec(k, g_half), f); kind = PickKindOf(f->off);
    for (j = 1; j < g_nsel; j++) if (FGet(Sec(g_sel[j], g_half), f) != v) mixed = 1;
    g_pkSync = 1;
    if (g_pkBrush) sprintf(t, "Paint brush: %s (the values piece %d's sets offer) - a choice sets the brush", g_brush[g_brushI].name, k); else
    sprintf(t, "%s - piece %d%s", f->name, k, g_nsel > 1 ? " and the other chosen pieces" : ""); SetWindowTextA(g_pick, t);
    if (mixed) sprintf(t, "%s\r\nNow: several values (the chosen pieces differ)", f->help); else sprintf(t, "%s\r\nNow: %d", f->help, v);
    if (kind == PK_THUMB) strcat(t, "   -   click a picture to use it");
    SetWindowTextA(g_pkInfo, t);
    ShowWindow(g_pkIcons, kind == PK_THUMB ? SW_SHOW : SW_HIDE); ShowWindow(g_pkBox, kind == PK_KIND ? SW_SHOW : SW_HIDE);
    for (j = 0; j < 8; j++) ShowWindow(g_pkBits[j], kind == PK_FLAGS && (f->type == 'b' || j < 8) ? SW_SHOW : SW_HIDE);
    ShowWindow(g_pkTrack, kind == PK_NUM ? SW_SHOW : SW_HIDE); ShowWindow(g_pkEdit, kind == PK_NUM ? SW_SHOW : SW_HIDE); ShowWindow(g_pkSet, kind == PK_NUM ? SW_SHOW : SW_HIDE);
    if (kind == PK_THUMB) {
        if (g_pkFor[0] != g_pkRow || g_pkFor[1] != k || g_pkFor[2] != h || g_thumbOf != g_ra.file) {   /* the pictures this piece's texture sets offer */
            unsigned code; LVITEMA it; int n = 0;
            SetCursor(LoadCursor(NULL, IDC_WAIT));
            ListView_DeleteAllItems(g_pkIcons); if (g_pkImg) ImageList_Destroy(g_pkImg);
            g_pkImg = ImageList_Create(PK_TS, PK_TS, ILC_COLOR32, 64, 32); ListView_SetImageList(g_pkIcons, g_pkImg, LVSIL_NORMAL);
            if (f->off >= 0x148 && f->off <= 0x14b) { memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; it.iItem = n++; it.pszText = "255  none"; it.lParam = 255; it.iImage = ImageList_Add(g_pkImg, Thumb(-1), NULL); ListView_InsertItem(g_pkIcons, &it); }
            for (code = 0; code < 255; code++) { int tx = PickTex(f->off, code, k, h); char lb[40];
                if (tx == -1) continue;
                sprintf(lb, "%u  %.8s", code, tx >= 0 ? g_ra.tex[tx].name : "(no picture)");
                memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; it.iItem = n++; it.pszText = lb; it.lParam = (LPARAM)code; it.iImage = ImageList_Add(g_pkImg, Thumb(tx), NULL);
                ListView_InsertItem(g_pkIcons, &it); }
            g_pkFor[0] = g_pkRow; g_pkFor[1] = k; g_pkFor[2] = h; SetCursor(LoadCursor(NULL, IDC_ARROW));
            if (!n) SetWindowTextA(g_pkInfo, "This piece's texture sets offer nothing for this field."); }
        {   int i, n = ListView_GetItemCount(g_pkIcons); ListView_SetItemState(g_pkIcons, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
            for (i = 0; i < n && !mixed; i++) { LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = i; ListView_GetItem(g_pkIcons, &it);
                if ((int)it.lParam == v) { ListView_SetItemState(g_pkIcons, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); ListView_EnsureVisible(g_pkIcons, i, FALSE); break; } } } }
    else g_pkFor[0] = -1;
    if (kind == PK_KIND) SendMessageA(g_pkBox, LB_SETCURSEL, mixed || v > 5 ? -1 : v, 0);
    if (kind == PK_FLAGS) for (j = 0; j < 8; j++) { int all = 1, any = 0, i; for (i = 0; i < g_nsel; i++) { int b = (FGet(Sec(g_sel[i], g_half), f) >> j) & 1; all &= b; any |= b; }
        SetWindowTextA(g_pkBits[j], BitName(f->off, j)); SendMessageA(g_pkBits[j], BM_SETCHECK, all ? BST_CHECKED : any ? BST_INDETERMINATE : BST_UNCHECKED, 0); }
    if (kind == PK_NUM) {   /* the slider: the values the course uses for this field, and a quarter more each way */
        int lo = v, hi = v, i, sp; char e[32];
        for (i = 0; i < g_c.n; i++) { int x = FGet(&g_c.piece[i].halfA, f), y = FGet(&g_orig[i].halfA, f); if (x < lo) lo = x; if (x > hi) hi = x; if (y < lo) lo = y; if (y > hi) hi = y; }
        sp = hi - lo; if (sp < 16) sp = 16; lo -= sp / 4; hi += sp / 4; if (f->type == 'b') { if (lo < 0) lo = 0; if (hi > 255) hi = 255; }
        SendMessageA(g_pkTrack, TBM_SETRANGEMIN, FALSE, lo); SendMessageA(g_pkTrack, TBM_SETRANGEMAX, FALSE, hi); SendMessageA(g_pkTrack, TBM_SETTICFREQ, (hi - lo) / 20 > 0 ? (hi - lo) / 20 : 1, 0);
        SendMessageA(g_pkTrack, TBM_SETPAGESIZE, 0, (hi - lo) / 20 > 0 ? (hi - lo) / 20 : 1); SendMessageA(g_pkTrack, TBM_SETPOS, TRUE, v);
        sprintf(e, "%d", v); SetWindowTextA(g_pkEdit, mixed ? "" : e);
        sprintf(t, "%s\r\nNow: %s   (the slider: %d .. %d; drag it and watch the 3D view.  Or type a value, \"+=n\" or \"a..b\" (a ramp over the chosen pieces) and Set)", f->help, mixed ? "several values" : e, lo, hi);
        SetWindowTextA(g_pkInfo, t); }
    g_pkSync = 0; }
static LRESULT CALLBACK PickProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_SIZE: PickLayout(); return 0;
    case WM_CLOSE: PickLiveEnd(); ShowWindow(w, SW_HIDE); return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == IDP_CLOSE) { PickLiveEnd(); ShowWindow(w, SW_HIDE); return 0; }
        if (LOWORD(wp) == IDP_SET || LOWORD(wp) == IDOK) { char t[64]; GetWindowTextA(g_pkEdit, t, sizeof t); if (g_pkBrush) { SetWindowTextA(g_brushVal, t); Status("Brush: %s = %s", g_brush[g_brushI].name, t); } else ApplyField(g_pkRow, t); return 0; }
        if (LOWORD(wp) == IDP_BOX && HIWORD(wp) == LBN_SELCHANGE && !g_pkSync) { int i = (int)SendMessageA(g_pkBox, LB_GETCURSEL, 0, 0); char t[16]; if (i >= 0) { sprintf(t, "%d", i); ApplyField(g_pkRow, t); } return 0; }
        if (LOWORD(wp) >= IDP_BIT0 && LOWORD(wp) < IDP_BIT0 + 8 && HIWORD(wp) == BN_CLICKED && !g_pkSync) { int b = LOWORD(wp) - IDP_BIT0;
            FlagSet(g_pkRow, 1 << b, SendMessageA(g_pkBits[b], BM_GETCHECK, 0, 0) != BST_CHECKED); return 0; }
        break;
    case WM_HSCROLL:
        if ((HWND)lp == g_pkTrack && !g_pkSync) { int pos = (int)SendMessageA(g_pkTrack, TBM_GETPOS, 0, 0); char t[32];
            if (LOWORD(wp) == TB_ENDTRACK) { PickLiveEnd(); return 0; }
            sprintf(t, "%d", pos); SetWindowTextA(g_pkEdit, t); if (g_pkBrush) { SetWindowTextA(g_brushVal, t); return 0; } PickLive(pos); Status("%s = %d on %d piece%s (release: done)", g_fld[g_pkRow].name, pos, g_nsel, g_nsel == 1 ? "" : "s"); }
        return 0;
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR *)lp;
        if (n->hwndFrom == g_pkIcons && n->code == LVN_ITEMCHANGED && !g_pkSync) { NMLISTVIEW *l = (NMLISTVIEW *)lp; char t[16];
            if ((l->uNewState & LVIS_SELECTED) && !(l->uOldState & LVIS_SELECTED)) { LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = l->iItem; ListView_GetItem(g_pkIcons, &it);
                sprintf(t, "%d", (int)it.lParam);
                if (g_pkBrush) { SetWindowTextA(g_brushVal, t); PaintBarFill(); Status("Brush: %s = %s - paint the sides in the 3D view", g_brush[g_brushI].name, t); }
                else if (FGet(Sec(g_sel[0], g_half), &g_fld[g_pkRow]) != (int)it.lParam || g_nsel > 1) ApplyField(g_pkRow, t); } }
        break; } }
    return DefWindowProcA(w, m, wp, lp); }
static void PickOpen(int row)
{   HINSTANCE inst = GetModuleHandleA(NULL); int i;
    if (!g_open || row < 0 || row >= NFLD) return;
    if (!g_pick) { RECT r; GetWindowRect(g_props, &r);
        g_pick = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_CONTROLPARENT, "CEPick", "", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, r.left - 640, r.top + 40, 630, 560, g_main, NULL, inst, NULL);
        g_pkInfo = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, g_pick, (HMENU)IDP_INFO, inst, NULL);
        g_pkIcons = CreateWindowA(WC_LISTVIEWA, "", WS_CHILD | WS_BORDER | WS_TABSTOP | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS | LVS_AUTOARRANGE, 0, 0, 10, 10, g_pick, (HMENU)IDP_ICONS, inst, NULL);
        ListView_SetExtendedListViewStyle(g_pkIcons, LVS_EX_DOUBLEBUFFER); ListView_SetIconSpacing(g_pkIcons, PK_TS + 26, PK_TS + 34);
        g_pkBox = CreateWindowA("LISTBOX", "", WS_CHILD | WS_BORDER | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 0, 0, 10, 10, g_pick, (HMENU)IDP_BOX, inst, NULL);
        {   static const char *const kn[6] = { "0   open road: verges and kerbs; in the city sidewalks and buildings", "1   walls or cliffs", "2   walls or cliffs (second style)", "3   walls and a tunnel arch", "4   terrain profile (the hills beside the road: profile points)", "5   side structures" };
            for (i = 0; i < 6; i++) SendMessageA(g_pkBox, LB_ADDSTRING, 0, (LPARAM)kn[i]); }
        for (i = 0; i < 8; i++) g_pkBits[i] = CreateWindowA("BUTTON", "", WS_CHILD | WS_TABSTOP | BS_3STATE, 0, 0, 10, 10, g_pick, (HMENU)(INT_PTR)(IDP_BIT0 + i), inst, NULL);
        g_pkTrack = CreateWindowA(TRACKBAR_CLASSA, "", WS_CHILD | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS, 0, 0, 10, 10, g_pick, (HMENU)IDP_TRACK, inst, NULL);
        g_pkEdit = CreateWindowA("EDIT", "", WS_CHILD | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 10, 10, g_pick, (HMENU)IDP_EDIT, inst, NULL);
        g_pkSet = CreateWindowA("BUTTON", "Set", WS_CHILD | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 10, 10, g_pick, (HMENU)IDP_SET, inst, NULL);
        g_pkClose = CreateWindowA("BUTTON", "Close", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 10, 10, g_pick, (HMENU)IDP_CLOSE, inst, NULL);
        {   HWND c[] = { g_pkInfo, g_pkIcons, g_pkBox, g_pkTrack, g_pkEdit, g_pkSet, g_pkClose }; for (i = 0; i < (int)(sizeof c / sizeof c[0]); i++) SendMessageA(c[i], WM_SETFONT, (WPARAM)g_font, 0);
            for (i = 0; i < 8; i++) SendMessageA(g_pkBits[i], WM_SETFONT, (WPARAM)g_font, 0); }
        PickLayout(); }
    PickLiveEnd(); g_pkBrush = 0;
    g_pkRow = row; g_pkFor[0] = -1;
    ShowWindow(g_pick, SW_SHOWNOACTIVATE); PickFill(); }
/* the Paint toolbar: a floating window (Paint... on the toolbar; painting is on while it is open) - the brush (a button each), its value (typed, Pick...,
   or for the textures a palette of the pictures the focus piece's sets offer: click one) */
enum { IDW_B0 = 400, IDW_VAL = 410, IDW_PICK, IDW_PAL, IDW_HINT };
#define PAL_TS 64
static void PaintBarFill(void)   /* the brush buttons and the palette as the brush / the focus piece have them */
{   int i, k, h, tex; char t[32]; const Brush *b = &g_brush[g_brushI];
    if (!g_paintBar || !IsWindowVisible(g_paintBar) || !g_open) return;
    for (i = 0; i < NBRUSH; i++) SendMessageA(g_brushBtn[i], BM_SETCHECK, i == g_brushI ? BST_CHECKED : BST_UNCHECKED, 0);
    tex = b->size == 1; k = g_focus; h = g_half && g_c.piece[k].layout == 2;
    ShowWindow(g_palList, tex ? SW_SHOW : SW_HIDE);
    SetWindowTextA(g_palHint, tex ? "Click a picture to paint with it; then click / drag over the squares beside the road in the 3D view." : "Type the value (or Pick... for a slider); then click / drag over the squares beside the road in the 3D view.");
    if (!tex) { g_palFor[0] = -1; return; }
    if (g_palFor[0] != g_brushI || g_palFor[1] != k || g_palFor[2] != h) {   /* (the pictures the focus piece's texture sets offer for this field) */
        unsigned code; LVITEMA it; int n = 0;
        ListView_DeleteAllItems(g_palList); if (g_palImg) ImageList_Destroy(g_palImg);
        g_palImg = ImageList_Create(PAL_TS, PAL_TS, ILC_COLOR32, 64, 32); ListView_SetImageList(g_palList, g_palImg, LVSIL_NORMAL);
        {   memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; it.iItem = n++; it.pszText = "255 none"; it.lParam = 255;
            { HBITMAP tb = Thumb(-1), sb; HDC d1 = CreateCompatibleDC(NULL), d2 = CreateCompatibleDC(NULL); sb = CreateCompatibleBitmap(GetDC(NULL), PAL_TS, PAL_TS);   /* (the picker's thumbnails, smaller) */
              SelectObject(d1, tb); SelectObject(d2, sb); SetStretchBltMode(d2, HALFTONE); StretchBlt(d2, 0, 0, PAL_TS, PAL_TS, d1, 0, 0, PK_TS, PK_TS, SRCCOPY); DeleteDC(d1); DeleteDC(d2);
              it.iImage = ImageList_Add(g_palImg, sb, NULL); DeleteObject(sb); }
            ListView_InsertItem(g_palList, &it); }
        for (code = 0; code < 255; code++) { int tx = PickTex(b->off, code, k, h); char lb[40]; HBITMAP tb, sb; HDC d1, d2;
            if (tx == -1) continue;
            sprintf(lb, "%u %.8s", code, tx >= 0 ? g_ra.tex[tx].name : "");
            tb = Thumb(tx); d1 = CreateCompatibleDC(NULL); d2 = CreateCompatibleDC(NULL); sb = CreateCompatibleBitmap(GetDC(NULL), PAL_TS, PAL_TS);
            SelectObject(d1, tb); SelectObject(d2, sb); SetStretchBltMode(d2, HALFTONE); StretchBlt(d2, 0, 0, PAL_TS, PAL_TS, d1, 0, 0, PK_TS, PK_TS, SRCCOPY); DeleteDC(d1); DeleteDC(d2);
            memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; it.iItem = n++; it.pszText = lb; it.lParam = (LPARAM)code; it.iImage = ImageList_Add(g_palImg, sb, NULL); DeleteObject(sb);
            ListView_InsertItem(g_palList, &it); }
        g_palFor[0] = g_brushI; g_palFor[1] = k; g_palFor[2] = h; }
    {   int v, n = ListView_GetItemCount(g_palList); if (BrushValue(&v)) for (i = 0; i < n; i++) { LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = i; ListView_GetItem(g_palList, &it);
            if ((int)it.lParam == v) { g_palSync = 1; ListView_SetItemState(g_palList, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); ListView_EnsureVisible(g_palList, i, FALSE); g_palSync = 0; break; } } }
    (void)t; }
static void PaintBarLayout(void)
{   RECT rc; int i; GetClientRect(g_paintBar, &rc);
    for (i = 0; i < NBRUSH; i++) MoveWindow(g_brushBtn[i], 6 + i * 98, 6, 94, 28, TRUE);
    MoveWindow(g_brushVal, 6, 42, 80, 24, TRUE); MoveWindow(g_brushPick, 92, 41, 70, 26, TRUE); MoveWindow(g_palHint, 170, 38, rc.right - 176, 36, TRUE);
    MoveWindow(g_palList, 6, 78, rc.right - 12, rc.bottom - 84, TRUE); }
static void BrushChoose(int i)
{   g_brushI = i < 0 || i >= NBRUSH ? 0 : i;
    if (g_open && g_nsel) { char t[16]; RoadSection *sc = Sec(g_focus, g_half); const Brush *b = &g_brush[g_brushI]; unsigned char *q = (unsigned char *)sc + b->off;   /* (its value on the focus piece's left side to start with) */
        sprintf(t, "%d", b->size == 1 ? *q : *(int *)q); SetWindowTextA(g_brushVal, t); }
    PaintBarFill(); Status("Brush: %s - choose its value, then paint the squares beside the road", g_brush[g_brushI].name); }
static LRESULT CALLBACK PaintBarProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_SIZE: PaintBarLayout(); return 0;
    case WM_CLOSE: ShowWindow(w, SW_HIDE); g_paint = 0; Status("Paint off: clicks choose pieces again"); return 0;
    case WM_COMMAND:
        if (LOWORD(wp) >= IDW_B0 && LOWORD(wp) < IDW_B0 + NBRUSH) { BrushChoose(LOWORD(wp) - IDW_B0); return 0; }
        if (LOWORD(wp) == IDW_PICK) { int fi; for (fi = 0; fi < NFLD && g_fld[fi].off != g_brush[g_brushI].off; fi++) ; if (fi < NFLD) { PickOpen(fi); g_pkBrush = 1; g_pkFor[0] = -1; PickFill(); } return 0; }
        if (LOWORD(wp) == IDW_VAL && HIWORD(wp) == EN_CHANGE) { g_palFor[0] = g_palFor[0]; return 0; }
        break;
    case WM_NOTIFY: { NMHDR *n = (NMHDR *)lp;
        if (n->hwndFrom == g_palList && n->code == LVN_ITEMCHANGED && !g_palSync) { NMLISTVIEW *l = (NMLISTVIEW *)lp;
            if ((l->uNewState & LVIS_SELECTED) && !(l->uOldState & LVIS_SELECTED)) { LVITEMA it; char t[16]; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = l->iItem; ListView_GetItem(g_palList, &it);
                sprintf(t, "%d", (int)it.lParam); SetWindowTextA(g_brushVal, t); Status("Brush: %s = %s - paint the squares beside the road in the 3D view", g_brush[g_brushI].name, t); } }
        break; } }
    return DefWindowProcA(w, m, wp, lp); }
static void PaintBarCreate(void)   /* (at the start, hidden: the brush's value lives in it) */
{   HINSTANCE inst = GetModuleHandleA(NULL); RECT r; int i; WNDCLASSA wc;
    memset(&wc, 0, sizeof wc); wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = PaintBarProc; wc.lpszClassName = "CEPaintBar"; RegisterClassA(&wc);
    GetWindowRect(g_main, &r);
    g_paintBar = CreateWindowExA(WS_EX_TOOLWINDOW, "CEPaintBar", "Paint", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, r.left + 360, r.top + 120, 510, 330, g_main, NULL, inst, NULL);
    for (i = 0; i < NBRUSH; i++) { g_brushBtn[i] = CreateWindowA("BUTTON", g_brush[i].name, WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i ? 0 : WS_GROUP), 0, 0, 10, 10, g_paintBar, (HMENU)(INT_PTR)(IDW_B0 + i), inst, NULL); SendMessageA(g_brushBtn[i], WM_SETFONT, (WPARAM)g_font, 0); }
    g_brushVal = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, g_paintBar, (HMENU)IDW_VAL, inst, NULL); SendMessageA(g_brushVal, WM_SETFONT, (WPARAM)g_font, 0);
    g_brushPick = CreateWindowA("BUTTON", "Pick...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 10, 10, g_paintBar, (HMENU)IDW_PICK, inst, NULL); SendMessageA(g_brushPick, WM_SETFONT, (WPARAM)g_font, 0);
    g_palHint = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, g_paintBar, (HMENU)IDW_HINT, inst, NULL); SendMessageA(g_palHint, WM_SETFONT, (WPARAM)g_font, 0);
    g_palList = CreateWindowA(WC_LISTVIEWA, "", WS_CHILD | WS_BORDER | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS | LVS_AUTOARRANGE, 0, 0, 10, 10, g_paintBar, (HMENU)IDW_PAL, inst, NULL);
    ListView_SetExtendedListViewStyle(g_palList, LVS_EX_DOUBLEBUFFER); ListView_SetIconSpacing(g_palList, PAL_TS + 30, PAL_TS + 30); SendMessageA(g_palList, WM_SETFONT, (WPARAM)g_font, 0);
    PaintBarLayout(); }
static void PaintBarToggle(void)
{   if (IsWindowVisible(g_paintBar)) { SendMessageA(g_paintBar, WM_CLOSE, 0, 0); return; }
    if (g_terrBar && IsWindowVisible(g_terrBar)) SendMessageA(g_terrBar, WM_CLOSE, 0, 0);   /* (one painting tool at a time) */
    if (g_bpaint) { int i; g_bpaint = g_tpaint = 0; for (i = 0; i < 6; i++) ListView_SetItemState(g_blk[i], -1, 0, LVIS_SELECTED); }
    ShowWindow(g_paintBar, SW_SHOWNOACTIVATE); g_paint = 1; g_palFor[0] = -1; BrushChoose(g_brushI);
    Status("Paint on: click / drag over the squares beside the road in the 3D view (the road itself is left alone).  Close the Paint toolbar to choose pieces again"); }
/* ---------------------------------------------------------------- the Terrain toolbar (user, 2026-11-16: "a floating toolbar which i can select then paint a
   p0,p1,p2 texture"; "fill massive tree sprites on p0, p1, and p2") - terrain pieces (kind 4) only.
   Texture: the band chosen (or the one clicked) takes the picture chosen: any row of any ground group the piece's sprite sets offer (course_edit.h
   RrcExtra.band - True 3D draws it, course3d.h C3_ProfileTex; Pseudo 3D keeps the side texture's group).  Forest: trees at the points ticked on the side
   chosen (or clicked): the piece's object row filled with them, one of the trees chosen per piece, as big as the size (ForestFill) - the game's own
   roadside objects, so every renderer has them; they follow the points when the terrain is edited.  A stroke = one undo step. */
enum { IDT_TEX = 520, IDT_FOREST, IDT_SIDE0, IDT_BAND0 = IDT_SIDE0 + 4, IDT_PT0 = IDT_BAND0 + 5, IDT_SIZE = IDT_PT0 + 3, IDT_SIZEV, IDT_PAL, IDT_TREES, IDT_HINT };
static HWND g_tMode[2], g_tSide[4], g_tBand[5], g_tPt[3], g_tSize, g_tSizeV, g_tPal, g_tTrees, g_tHint, g_tLab[3]; static HIMAGELIST g_tImg, g_tImgT;
static int g_tMd, g_tSd, g_tBd, g_tFor[3] = { -1, -1, -1 }, g_tForT[3] = { -1, -1, -1 };   /* mode 0 texture, 1 forest; side 0 clicked, 1 left, 2 right, 3 both; band 0 clicked,
                                                                                               1..3 P0..P2, 4 all three; the palettes' piece / half / sets */
static unsigned g_tVal;   /* the picture chosen (RRC_BAND | code << 2 | row, its set's id << 16 - RrcExtra.bandSet; 0 = the side texture's own) */
static int *g_tsIdx; static RoadPiece *g_tsBefore; static RrcExtra *g_tsXb; static int g_tsN, g_tsCap, g_tsOn;   /* the stroke being painted: its pieces as they were */
static void RowRestore(int k, int hh)   /* the object row as the original has it (the forest taken off) */
{   RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; const RoadSection *o = hh ? &g_orig[k].halfB : &g_orig[k].halfA;
    memcpy((unsigned char *)s + 0x60, (const unsigned char *)o + 0x60, 0xac - 0x60);
    if (g_c.piece[k].layout != 2) g_c.piece[k].halfB = g_c.piece[k].halfA; }
static void ForestFill(int k)   /* piece k's forest (RrcExtra.forest) into its object row: a tree at each point ticked, its ground height, a little off the point */
{   RoadPiece *pc = &g_c.piece[k]; int hh;
    if (!g_ra.ext || k >= g_ra.next) return;
    for (hh = 0; hh < (pc->layout == 2 ? 2 : 1); hh++) { RoadSection *s = hh ? &pc->halfB : &pc->halfA; const RrcExtra *x = &g_ra.ext[k]; unsigned f = x->forest[hh], seed; int side, i, n = 0, nc = 0, codes[4];
        if (!(f & 0x3f) || s->kind != SEC_PROFILE) continue;
        for (i = 0; i < 4; i++) if (x->forestCode[hh][i] != 0xff && (x->forestCode[hh][i] & 0x3f) != 0x3f) codes[nc++] = x->forestCode[hh][i];
        if (!nc) continue;
        seed = (unsigned)k * 2654435761u ^ ((f >> 16) & 0xff) * 40503u;
        for (side = 0; side < 2; side++) for (i = 0; i < 3; i++) if (f & (1u << (side * 3 + i))) { int px = s->profile[(i * 2 + side) * 2], ph = s->profile[(i * 2 + side) * 2 + 1];
            seed = seed * 1103515245u + 12345u; s->rowX[n] = px + (int)((seed >> 16) % 121) - 60; s->rowH[n] = ph >= 0 && ph <= 0x3e6 ? ph : 0x3e7; n++; }   /* (0x3e7: "the ground" - True 3D stands it on the terrain) */
        for (i = n; i < 8; i++) { s->rowX[i] = 0; s->rowH[i] = 0; }
        seed = seed * 1103515245u + 12345u;
        s->rowN = (unsigned char)n; s->rowCode = (unsigned char)codes[(seed >> 16) % nc]; s->rowScale = (unsigned char)(((f >> 8) & 0xff) ? (f >> 8) & 0xff : 24); s->rowFlags = (unsigned char)((seed >> 24) & 1); }
    if (pc->layout != 2) pc->halfB = pc->halfA; }
static int g_noteDone;   /* (Note: once a press) */
static void TerrBegin(void) { g_tsN = 0; g_tsOn = 1; g_lvlOn = 0; g_lcMode = 0; g_lcHas = 0; g_hVisN = 0; g_noteDone = 0; }
static int TerrRec(int k)   /* piece k as it was before this stroke (once) */
{   int i; for (i = 0; i < g_tsN && g_tsIdx[i] != k; i++) ;
    if (i < g_tsN) return 1;
    if (g_tsN == g_tsCap) { int nc = g_tsCap ? g_tsCap * 2 : 64; int *ni = (int *)realloc(g_tsIdx, sizeof(int) * nc); RoadPiece *nb = (RoadPiece *)realloc(g_tsBefore, sizeof(RoadPiece) * nc);
        RrcExtra *nx = (RrcExtra *)realloc(g_tsXb, sizeof(RrcExtra) * nc); if (ni) g_tsIdx = ni; if (nb) g_tsBefore = nb; if (nx) g_tsXb = nx; if (!ni || !nb || !nx) return 0; g_tsCap = nc; }
    g_tsIdx[g_tsN] = k; g_tsBefore[g_tsN] = g_c.piece[k]; g_tsXb[g_tsN] = g_ra.ext[k]; g_tsN++; return 1; }
/* ---------------------------------------------------------------- the blocks (user, 2026-11-17: the right panel "easy to drag blocks with thumbnails":
   City Side (buildings), Terrain Side (grass)) - click one (or drag it onto the 3D view), then click / drag beside the road in the 3D view (P0 / P1 / P2
   of the terrain shown); click it again to stop.  A piece's kind is both sides': City Side makes the piece open road with a building facade on the side
   clicked (any band; its other side keeps its texture, a terrain piece's hills go); Terrain Side makes it terrain (both sides: the terrain points and
   ground of the nearest terrain piece) and paints the band clicked with its own ground (grass) - not yet terrain: the whole side.  The look comes from the
   nearest piece that has it (the course's own buildings / terrain).  A stroke = one undo step (as the Terrain toolbar's). */
static int BlockTerrTex(int j, int h, int side)   /* the ground picture of terrain side `side` of piece j (-1 none: its code means nothing in the sets loaded there) */
{   int tex[C3_NP - 1]; C3_ProfileTex(&g_ra, h ? &g_c.piece[j].halfB : &g_c.piece[j].halfA, j, h, tex); return tex[side ? 10 : 3]; }
static int BlockWalkOk(int j, int sd)   /* piece j's side sd (half A) a street side with a footpath (a donor for Footpath) */
{   const RoadSection *s = &g_c.piece[j].halfA; return C3_SideKind(&g_ra, s, j, 0, sd) == SEC_OPEN && !(s->kindFlags & 0x20) && s->shoulderH[sd] > 0 && RX_SideTex(&g_ra, s, j, 0, sd, 1) >= 0; }
static int BlockDonor(int k, int type, int side, int *dside)   /* the piece nearest k (half A) with buildings (type 1: a facade, *dside the side - side's
                                                                  first) / terrain with a ground picture (type 2); -1 none */
{   int r, j, d, q;
    for (r = 1; r < g_c.n; r++) for (d = -1; d <= 1; d += 2) { j = k + d * r; if (j < 0 || j >= g_c.n) continue;
        for (q = 0; q < 2; q++) { int sd = q ? !side : side;
            if (type == 3 ? BlockWalkOk(j, sd) : type == 2 ? C3_SideKind(&g_ra, &g_c.piece[j].halfA, j, 0, sd) == SEC_PROFILE && BlockTerrTex(j, 0, sd) >= 0 : C3_FacadeH(&g_c, &g_ra, j, 0, sd) > 0) { *dside = sd; return j; } } }
    return -1; }
static void FCopy(RoadSection *d, int od, const RoadSection *s, int os)   /* field od of d = field os of s (the generator's values after it) */
{   int a, b; for (a = 0; a < NFLD && g_fld[a].off != od; a++) ; for (b = 0; b < NFLD && g_fld[b].off != os; b++) ; if (a == NFLD || b == NFLD) return;
    FSet(d, &g_fld[a], FGet(s, &g_fld[b])); Derive(d, od); }
static void BlockSync(int k) { if (g_c.piece[k].layout != 2) g_c.piece[k].halfB = g_c.piece[k].halfA; }
static void BlockSideOpen(RoadSection *s, RrcExtra *x, int hh, int side)   /* side `side` open road (its facade copied after): a terrain piece becomes open
                                                                              road, its other side kept terrain (RrcExtra.sideKind) */
{   if (s->kind == SEC_PROFILE) { s->kind = SEC_OPEN; Derive(s, 0x3c); x->sideKind[hh][!side] = 2; }
    x->sideKind[hh][side] = 0; x->bld[hh][side] = 0; x->walk[hh][side] = 0; }
static void BlockSideTerrain(RoadSection *s, RrcExtra *x, int hh, int side, const RoadSection *dn, int dside)   /* side `side` terrain: dn's points and ground
                                                                              on it; both sides terrain = a terrain piece */
{   int i;
    for (i = 0; i < 3; i++) { s->profile[(i * 2 + side) * 2] = dn->profile[(i * 2 + dside) * 2]; s->profile[(i * 2 + side) * 2 + 1] = dn->profile[(i * 2 + dside) * 2 + 1]; }
    s->sideTex[side] = dn->sideTex[dside]; s->sideArg[side] = dn->sideArg[dside];
    memset(x->band[hh][side], 0, sizeof x->band[hh][side]);
    x->sideKind[hh][side] = 2; x->bld[hh][side] = 0; x->walk[hh][side] = 0;
    if (s->kind != SEC_PROFILE && x->sideKind[hh][!side] == 2) { s->kind = SEC_PROFILE; Derive(s, 0x3c); } }   /* (the marks stay: C3_FarGround) */
/* by band (user, 2026-11-17: "i want to put terrain in p0, but in p1 i want to put buildings"): a building hides what is behind it, so a side is terrain
   from its edge out to the first band with buildings (RrcExtra.bld) - City Side on P0 makes the side a street (open road), on P1 / P2 of a terrain side
   buildings from there out; Terrain Side on a band with buildings moves them out past it (off the side beyond P2), and on a street side the buildings
   stay, from the next band out */
static int WalkMake(int k, int hh, int side)   /* a footpath on terrain side `side` of piece k (RrcExtra.walk): the path of the nearest street side whose picture the sets
                                                 here have, its width (the street's verge); 0 none (the side as it was) - TerrRec(k) done */
{   RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA, was = *s; RrcExtra *x = &g_ra.ext[k]; int r, dd, ok = 0;
    for (r = 1; r < g_c.n && !ok; r++) for (dd = -1; dd <= 1 && !ok; dd += 2) { int j = k + dd * r, q;
        if (j < 0 || j >= g_c.n) continue;
        for (q = 0; q < 2 && !ok; q++) { int jsd = q ? !side : side;
            if (!BlockWalkOk(j, jsd)) continue;
            *s = was; x->walk[hh][side] = (unsigned char)(g_c.piece[j].halfA.sideArg[jsd] + 1); FCopy(s, 0x138 + side * 4, &g_c.piece[j].halfA, 0x138 + jsd * 4);   /* (its width: the street's verge) */
            BlockSync(k); ok = C3_WalkTex(&g_ra, s, k, hh, side, 0) >= 0; } }
    for (r = 1; r < g_c.n && !ok; r++) for (dd = -1; dd <= 1 && !ok; dd += 2) { int j = k + dd * r, q;   /* (no street left in the course: the original course's - a course made all terrain) */
        if (j < 0 || j >= g_c.n || !g_orig) continue;
        for (q = 0; q < 2 && !ok; q++) { int jsd = q ? !side : side; const RoadSection *o = &g_orig[j].halfA;
            if (o->kind != SEC_OPEN || (o->kindFlags & 0x20) || o->shoulderH[jsd] <= 0) continue;
            *s = was; x->walk[hh][side] = (unsigned char)(o->sideArg[jsd] + 1); FCopy(s, 0x138 + side * 4, o, 0x138 + jsd * 4);
            BlockSync(k); ok = C3_WalkTex(&g_ra, s, k, hh, side, 0) >= 0; } }
    if (!ok) { *s = was; x->walk[hh][side] = 0; BlockSync(k); }
    return ok; }
static void BlockPaintAt(int k, int part, int band)   /* the block chosen onto side part - 1 of piece k (each side on its own), band 0..2 (-1 not known) */
{   int side, hh, b, r, dd, ok = 0, n0, tband, keep = -1, fac; double fh; RoadSection *s, was; RrcExtra *x, xw;
    if (!g_open || !g_tsOn || k < 0 || k >= g_c.n || !g_ra.ext || k >= g_ra.next) return;
    if (part != 1 && part != 2) { Status("Blocks: click beside the road (left or right of it), not on it"); return; }
    side = part - 1; hh = g_half && g_c.piece[k].layout == 2; s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; x = &g_ra.ext[k];
    if (g_bpaint == 3) {   /* Footpath: along the road edge of a terrain side (its verge, the street's width), the path of the nearest street side whose picture
                              the sets here have - the bands stay */
        if (C3_SideKind(&g_ra, s, k, hh, side) != SEC_PROFILE) { Status(C3_SideKind(&g_ra, s, k, hh, side) == SEC_OPEN ? "Verge: this side is a street - it has one" : "Verge: it goes on a terrain side"); return; }
        if (x->walk[hh][side]) return;
        n0 = g_tsN; if (!TerrRec(k)) return;
        if (!WalkMake(k, hh, side)) { g_tsN = n0; Status("Verge: no street of this track has a verge the sprite sets here have"); return; }
        g_dirty = 1; Redraw(); return; }
    if (g_bpaint == 2 && C3_SideKind(&g_ra, s, k, hh, side) == SEC_PROFILE) {   /* (already terrain: the band painted with its own ground) */
        if (!TerrRec(k)) return;
        if (band <= 0 && x->walk[hh][side]) { x->walk[hh][side] = 0; FCopy(s, 0x138 + side * 4, hh ? &g_orig[k].halfB : &g_orig[k].halfA, 0x138 + side * 4); BlockSync(k); }   /* (a footpath there: P0 takes it back - its verge as the original) */
        for (b = 0; b < 3; b++) if (band < 0 || b == band) x->band[hh][side][b] = 0;
        if (x->bld[hh][side] && (band < 0 || band >= x->bld[hh][side])) x->bld[hh][side] = band < 0 || band >= 2 ? 0 : (unsigned char)(band + 1);   /* (the buildings out past it) */
        g_dirty = 1; Redraw(); return; }
    tband = g_bpaint == 1 && band >= 1 && C3_SideKind(&g_ra, s, k, hh, side) == SEC_PROFILE;   /* (buildings from P1 / P2 of a terrain side) */
    if (tband ? x->bld[hh][side] == band : g_bpaint == 1 && C3_FacadeH(&g_c, &g_ra, k, hh, side) > 0) return;   /* (buildings there already) */
    if (g_bpaint == 2 && band >= 0 && band <= 2 && C3_FacadeH(&g_c, &g_ra, k, hh, side) > 0) keep = s->sideTex[side];   /* (a street side's buildings: kept, further out - past P2 too) */
    n0 = g_tsN; if (!TerrRec(k)) return;
    was = *s; xw = *x;
    /* from the nearest piece that has it whose picture the sprite sets here have too (a set code means another picture, or none, where other sets are
       loaded): tried outwards until one shows */
    for (r = 1; r < g_c.n && !ok; r++) for (dd = -1; dd <= 1 && !ok; dd += 2) { int j = k + dd * r, q;
        if (j < 0 || j >= g_c.n) continue;
        for (q = 0; q < 2 && !ok; q++) { int jsd = q ? !side : side; const RoadSection *dn = &g_c.piece[j].halfA;
            if (g_bpaint == 1 ? C3_FacadeH(&g_c, &g_ra, j, 0, jsd) <= 0 : C3_SideKind(&g_ra, dn, j, 0, jsd) != SEC_PROFILE || BlockTerrTex(j, 0, jsd) < 0) continue;
            *s = was; *x = xw;
            if (tband) { x->bld[hh][side] = (unsigned char)band; x->bldCode[hh][side] = dn->sideTex[jsd]; BlockSync(k); ok = C3_BandFacade(&g_ra, s, k, hh, side, &fac, &fh); }
            else if (g_bpaint == 1) {   /* City Side: open road, the facade (and its verge / kerb) on this side */
                static const int fo[4] = { 0x138, 0x140, 0x148, 0x14a };   /* (verge width, kerb height, side texture, side arg - left; right + 4 / + 1) */
                int i; BlockSideOpen(s, x, hh, side); s->kindFlags &= ~0x20;   /* (0x20: no facades - C3_FacadeH) */
                for (i = 0; i < 4; i++) { int st = i < 2 ? 4 : 1; FCopy(s, fo[i] + side * st, dn, fo[i] + jsd * st); }
                BlockSync(k); ok = C3_FacadeH(&g_c, &g_ra, k, hh, side) > 0; }
            else { BlockSideTerrain(s, x, hh, side, dn, jsd); BlockSync(k); ok = BlockTerrTex(k, hh, side) >= 0;
                if (ok && keep >= 0) { x->bld[hh][side] = (unsigned char)(band + 1); x->bldCode[hh][side] = (unsigned char)keep;
                    if (!C3_BandFacade(&g_ra, s, k, hh, side, &fac, &fh)) x->bld[hh][side] = 0; } } } }
    if (!ok) { *s = was; *x = xw; BlockSync(k); g_tsN = n0;   /* (not painted: out of the stroke) */
        Status(g_bpaint == 1 ? "City Side: no building of this track can stand here (the sprite sets loaded on this stretch have no facades)" : "Terrain Side: no terrain of this track has a ground picture the sprite sets here have"); return; }
    if (g_bpaint == 1 && !tband && x->forest[hh]) { x->forest[hh] = 0; RowRestore(k, hh); }
    g_dirty = 1; Redraw(); }
static void BlockRun(int b, int k, int side, int band)   /* BlockPaintAt as block b (1 City Side, 2 Terrain Side): the side made a street / terrain, buildings from a band */
{   int saved = g_bpaint; g_bpaint = b; BlockPaintAt(k, side + 1, band); g_bpaint = saved; }
static int BldCell(int b) { return b == 4 ? 1 : b ? b + 1 : 9; }   /* (RrcExtra.bld -> the first cell its buildings stand on - 9 none) */
static int CellBld(int c) { return c == 1 ? 4 : c - 1; }           /* (the first cell -> RrcExtra.bld) */
static int EnsureTerrain(int k, int side)   /* everything a terrain block (user, 2026-11-18: "can you make it everything is a terrain block"): piece k's open-road side made a
                                               terrain side that looks as it did - its footpath and curb (RrcExtra.walk), its gutter, its buildings from P0 with the same facade
                                               (bld 4), its ground flat at the curb's height out to P2 - so every tool works on every side; 1 terrain (now or already) */
{   int hh = g_half && g_c.piece[k].layout == 2, fac = -1, walk = -1, gut, i; RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; RrcExtra *x; double top;
    if (C3_SideKind(&g_ra, s, k, hh, side) == SEC_PROFILE) return 1;
    if (C3_SideKind(&g_ra, s, k, hh, side) != SEC_OPEN || (s->kindFlags & 0x20)) return 0;   /* (walls, a cross street: not) */
    if (!TerrRec(k)) return 0;
    if (C3_FacadeH(&g_c, &g_ra, k, hh, side) > 0) fac = s->sideTex[side];
    if (s->shoulderH[side] > 0 && RX_SideTex(&g_ra, s, k, hh, side, 1) >= 0) walk = s->sideArg[side];
    gut = walk >= 0; top = walk >= 0 ? C3_KERB : 0;
    BlockRun(2, k, side, 2);   /* (terrain: the nearest terrain's ground) */
    s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; x = &g_ra.ext[k];
    if (C3_SideKind(&g_ra, s, k, hh, side) != SEC_PROFILE) return 0;
    for (i = 0; i < 3; i++) { s->profile[(i * 2 + side) * 2] = (int)((side ? s->outerR : s->outerL) + (side ? 1 : -1) * (500 + 1500 * i)); s->profile[(i * 2 + side) * 2 + 1] = (int)top; }
    x->walk[hh][side] = (unsigned char)(walk >= 0 ? walk + 1 : 0);
    if (gut && !(x->gutter[hh][side] & 3)) x->gutter[hh][side] |= 1;
    if (fac >= 0) { x->bld[hh][side] = 4; x->bldCode[hh][side] = (unsigned char)fac; } else x->bld[hh][side] = 0;
    BlockSync(k); return 1; }
static int FacDonorCode(int k)   /* the facade code of the street side nearest piece k (-1 none) - a facade any building can take */
{   int r, d, sd; for (r = 0; r < g_c.n; r++) for (d = -1; d <= 1; d += 2) { int j = k + d * r; if (j < 0 || j >= g_c.n || (r == 0 && d > 0)) continue;
        for (sd = 0; sd < 2; sd++) if (C3_FacadeH(&g_c, &g_ra, j, 0, sd) > 0) return g_c.piece[j].halfA.sideTex[sd]; }
    {   /* no street side left (a course made all terrain - user, 2026-11-20: "i cant seem to place buildings to replace the terrain cells"): a facade of the
           track's sprite sets (C3_BandFacade finds the set loaded nearest the piece that has it) */
        int e, k2;
        for (e = 0; e < 63; e++) for (k2 = 0; k2 < g_ra.nset; k2++) { RxSet *st = &g_ra.set[k2]; const unsigned char *g = (const unsigned char *)RX_W(st, RX_Entry(st, 1, (unsigned)e, NULL, 0), 0x20);
            if (st->id <= 0xffff && g && *(const unsigned *)g == 0x434c4750 && g[0x16] * 16 > 0x10 && RX_Lookup(st, 1, (unsigned)e, NULL, 0)) return e; } }
    return -1; }
/* the Junction collection's road block (user, 2026-11-23): piece k's road a crossing - both sides' lanes the track's cross street surface (TEXG 5, no lane
   lines); the piece before gets kind flag 8, the one after 0x10 - True 3D lays the stop line and zebra there, facing the junction (course3d.h C3_Lanes) */
#define JCT_ROAD (RRC_BAND | RRC_TEXG | 5u << 2)
static int JunctionAt(int k) { return k >= 0 && k < g_c.n && g_ra.ext && k < g_ra.next && g_ra.ext[k].road[0][0] == JCT_ROAD && g_ra.ext[k].road[0][1] == JCT_ROAD; }
static void JunctionMarks(int j)   /* piece j's stop line / zebra flags as its neighbours want them (a crossing of the course's own, kind flag 0x20, kept as it was) */
{   RoadSection *s; unsigned char f;
    if (j < 0 || j >= g_c.n) return;
    s = &g_c.piece[j].halfA; f = s->kindFlags & ~0x18;
    if (!JunctionAt(j)) { if (JunctionAt(j + 1) || (j + 1 < g_c.n && (g_c.piece[j + 1].halfA.kindFlags & 0x20))) f |= 0x08; if (JunctionAt(j - 1) || (j > 0 && (g_c.piece[j - 1].halfA.kindFlags & 0x20))) f |= 0x10; }
    if (f != s->kindFlags) { s->kindFlags = f; if (g_c.piece[j].layout == 2) g_c.piece[j].halfB.kindFlags = (g_c.piece[j].halfB.kindFlags & ~0x18) | (f & 0x18); BlockSync(j); } }
static void JunctionSet(int k, int on)   /* piece k made a crossing (on) or its road as the course has it again */
{   int j, sd;
    for (j = k - 1; j <= k + 1; j++) if (j >= 0 && j < g_c.n && !TerrRec(j)) return;
    for (sd = 0; sd < 2; sd++) { g_ra.ext[k].road[0][sd] = (unsigned short)(on ? JCT_ROAD : 0); if (g_c.piece[k].layout == 2) g_ra.ext[k].road[1][sd] = g_ra.ext[k].road[0][sd]; }
    { int l; for (l = 0; l < 8; l++) g_ra.ext[k].lane[0][l] = g_ra.ext[k].lane[1][l] = 0; }   /* (its lanes' own surfaces go) */
    for (j = k - 1; j <= k + 1; j++) JunctionMarks(j);
    BlockSync(k); g_dirty = 1; Redraw();
    Status(on ? "Junction (Junction collection): piece %d a crossing - stop lines on %d and %d.  Paint SIDE STREET on its cells (one side: a T, both: a crossroads), KERB RETURN on the corners, TRAFFIC LIGHTS / STOP SIGN on the verges before it"
              : "Piece %d's road as the course has it again (its junction gone)", k, k - 1, k + 1); }
static void PicPaintAt(int k, int part, int cell)   /* the block chosen (g_bpVal) onto cell `cell` of piece k's side part - 1: its category's cell - Road the road, Curbs the
                                                       curb (and the gutter), Ground the cell clicked: a picture there (buildings in the way moved out past it: on a street the
                                                       side made terrain from there on), or Buildings from there out (the mix, or one facade: RrcExtra.fac) */
{   int hh, side, sk, street, fp = 0; unsigned short *v, *vs; RrcExtra *x; RoadSection *s; unsigned val = g_bpVal; (void)s;
    if (!g_open || !g_tsOn || k < 0 || k >= g_c.n || !g_ra.ext || k >= g_ra.next) return;
    if ((val & RRC_BAND) && (val & (BLK_FPUP | BLK_FPFLAT))) { fp = val & BLK_FPUP ? 1 : 2; val &= ~(BLK_FPUP | BLK_FPFLAT); }   /* (a footpath picture raised / flush: the picture, then the side's footpath height) */
    if (part != 1 && part != 2) { Status("Click a cell of the grid beside the road"); return; }
    if (g_bCat == 0) cell = 6; else if (g_bCat == 1) cell = 5; else if (cell < 0 || cell > 4) return;   /* (Ground: only its cells) */
    if (g_bCat == 3 && cell != 0) { Status("Verge pictures go on the verge - the strip beside the road - not P0 and beyond"); return; }   /* (user, 2026-11-19: "footpaths only exist for the footpaths") */
    if (val == BLK_JUNCTION) { JunctionSet(k, 1); return; }   /* (the Junction collection: its blocks - JunctionSet, below for KERB RETURN) */
    if (val == BLK_ORIG && g_bCat == 0 && JunctionAt(k)) { JunctionSet(k, 0); return; }   /* (a junction's road "original" again: the junction gone, both sides, its stop lines too) */
    if ((val & (RRC_BAND | RRC_GEN | RRC_TEXG | RRC_CAT5)) == (RRC_BAND | RRC_GEN) && (int)(val & 0xff) == C3_GFENCE && cell > 1) { Status("RAIL FENCE runs along the road: paint it on the verge or P0"); return; }
    if ((val & (RRC_BAND | RRC_GEN | RRC_TEXG | RRC_CAT5)) == (RRC_BAND | RRC_GEN) && C3_GroundVergeOnly((int)(val & 0xff)) && cell != 0) { Status("%s stands at the kerb: paint it on the verge (the strip next to the road)", C3_GroundLabel((int)(val & 0xff))); return; }
    side = part - 1; hh = g_half && g_c.piece[k].layout == 2; s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
    if (!TerrRec(k)) return;
    if ((val & (RRC_BAND | RRC_GEN | RRC_TEXG | RRC_CAT5)) == (RRC_BAND | RRC_GEN) && (int)(val & 0xff) == C3_GFENCE) RailSide(k, hh, side, 0, 0);   /* (a fence or a guard rail, never both: the rail goes) */
    if (val >= BLK_GUTON && val <= BLK_GUTORIG) { unsigned char *g = &g_ra.ext[k].gutter[hh][side]; *g = val == BLK_GUTORIG ? 0 : (unsigned char)((*g & ~3) | (val == BLK_GUTON ? 1 : 2)); g_dirty = 1; Redraw(); return; }   /* (original: the curb's height and the gutter as the course has them) */
    if (val == BLK_FEDGE) { unsigned char *g = &g_ra.ext[k].gutter[hh][side];   /* FOREST EDGE: the road's edge flush with the ground, no gutter, a white line along it (course3d.h) */
        *g = (unsigned char)((*g & ~(7 << 2) & ~3) | 4 << 2 | 2 | 0x80); g_ra.ext[k].lift[hh][side][0] = 0; g_dirty = 1; Redraw();
        Status("Forest edge: piece %d's %s road edge flush, no gutter, a white edge line (True 3D)", k, side ? "right" : "left"); return; }
    if (val == BLK_SNOW0 || val == BLK_SNOW1 || val == BLK_SNOWOFF) {   /* the course's snow (user, 2026-11-26: "start snow at marker so then the snow gradually builds up to the max level"):
                                                                       it starts falling at SNOW STARTS and builds up to heavy snow at FULL SNOW (weather.inc WxCourseSnow - on a clear day) */
        if (val == BLK_SNOW0) g_optSnow0 = k + 1; else if (val == BLK_SNOW1) g_optSnow1 = k + 1; else g_optSnow0 = g_optSnow1 = 0;
        g_dirty = 1; Redraw();
        if (val == BLK_SNOWOFF) Status("No snow on this course"); else Status("Snow starts at piece %d, full at %s (True 3D, a clear day)", g_optSnow0 - 1, g_optSnow1 ? "the FULL SNOW piece" : "once it starts - paint FULL SNOW further on");
        return; }
    if (val == BLK_GRAIL || val == BLK_NORAIL || val == BLK_GRAILF || val == BLK_GRAILP) {   /* GUARD RAIL (user, 2026-11-26: "use those rails as a brush"): the game's own guard rail - the piece's side structure (kindArg[0] 5,
                                                  kindArg[3] bit per side, kindArg[1] its picture, kindArg[2] its offset from the verge's edge): drawn by course3d.h C3_SideStructs (the picture
                                                  RRRAIL1 where the track's sets have none), and the game keeps the riders off it (physics.c rr_RiderOffRoad) */
        RoadSection *rs = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
        if (rs->kindArg[0] != 0 && rs->kindArg[0] != 5) { Status("Piece %d has another roadside kind (%d) - no guard rail there", k, rs->kindArg[0]); return; }
        g_railRaised = val == BLK_GRAILF && !g_fpFlat; RailSide(k, hh, side, val != BLK_NORAIL, val == BLK_GRAILF ? 1 : val == BLK_GRAILP ? 2 : 0); g_railRaised = 0;
        BlockSync(k); g_dirty = 1; g_meshDirty = 1; Redraw();
        Status("Piece %d's %s side: %s", k, side ? "right" : "left", val == BLK_NORAIL ? "no guard rail" : val == BLK_GRAILF ? (g_fpFlat ? "a guard rail on the verge, flush, gravel beneath" : "a guard rail on the verge, raised on a kerb") : val == BLK_GRAILP ? "a guard rail out on P0, paved to it" : "a guard rail by the curb, paved beneath"); return; }
    if (val == BLK_AEDGE) { unsigned char *g = &g_ra.ext[k].gutter[hh][side];   /* ASPHALT EDGE (user, 2026-11-26): flush, no gutter, the white edge line, the verge paved, torn into P0 (course3d.h C3_AsphaltEdge) */
        *g = (unsigned char)((*g & ~(7 << 2) & ~3 & ~(3 << 5)) | 5 << 2 | 2 | 0x80); g_ra.ext[k].lift[hh][side][0] = 0; g_dirty = 1; Redraw();
        Status("Asphalt edge: piece %d's %s road edge - a white line, the verge paved, its edge torn into P0 (True 3D)", k, side ? "right" : "left"); return; }
    if (val == BLK_GEDGE) { unsigned char *g = &g_ra.ext[k].gutter[hh][side];   /* GRAVEL EDGE: the road's edge flush, no gutter, crumbling into gravel onto the verge (gutter style 3: course3d.h) */
        *g = (unsigned char)((*g & ~(7 << 2) & ~3 & ~(3 << 5)) | 4 << 2 | 2 | 3 << 5 | 0x80);   /* (+ the white edge line: user, 2026-11-26 "a white stripe splitting the road from the gravel") */ g_ra.ext[k].lift[hh][side][0] = 0; g_dirty = 1; Redraw();
        Status("Gravel edge: piece %d's %s road edge flush, no gutter, a white edge line, gravel onto the verge (True 3D)", k, side ? "right" : "left"); return; }
    if (val == BLK_KRET) { unsigned char *g = &g_ra.ext[k].gutter[hh][side];   /* KERB RETURN (the Junction collection): the footpath flush, no gutter - it comes down to the road at a corner
                                                                     (a flush piece next to a raised one ramps: course3d.h C3_Roadside) */
        if (C3_SideKind(&g_ra, s, k, hh, side) != SEC_OPEN && !C3_SideWalk(&g_ra, s, k, hh, side)) { Status("Piece %d's %s side has no verge - paint one first (Verge)", k, side ? "right" : "left"); return; }
        *g = (unsigned char)((*g & ~(7 << 2) & ~3) | 4 << 2 | 2); g_ra.ext[k].lift[hh][side][0] = g_ra.ext[k].lift[hh][side][1] = 0; g_dirty = 1; Redraw();
        Status("Kerb return (Junction collection): piece %d's %s verge down to the road", k, side ? "right" : "left"); return; }
    if (val >= BLK_KERB0 && val < BLK_KERB0 + 5) { unsigned char *g = &g_ra.ext[k].gutter[hh][side];
        if (C3_SideKind(&g_ra, s, k, hh, side) != SEC_OPEN && !C3_SideWalk(&g_ra, s, k, hh, side)) { Status("Piece %d's %s side has no verge - paint one first (Verge)", k, side ? "right" : "left"); return; }
        *g =(unsigned char)((*g & ~(7 << 2)) | (val - BLK_KERB0) << 2); g_dirty = 1; Redraw(); return; }   /* (the curb's style: RrcExtra.gutter bits 2..4) */
    if (val >= BLK_GSTY0 && val < BLK_GSTY0 + 3) { unsigned char *g = &g_ra.ext[k].gutter[hh][side]; *g = (unsigned char)((*g & ~(3 << 5) & ~3) | (val - BLK_GSTY0) << 5 | 1); g_dirty = 1; Redraw(); return; }   /* (the gutter's: bits 5..6 - and a gutter there) */
    sk = C3_SideKind(&g_ra, s, k, hh, side); street = 0; (void)street; (void)sk;
    if (cell <= 4 && !EnsureTerrain(k, side)) { Status("Piece %d's %s side: walls or a cross street - no ground cells", k, side ? "right" : "left"); return; }   /* (every side terrain) */
    x = &g_ra.ext[k];
    if (cell == 6 && g_pickLane >= 0 && g_pickLane < 8) {   /* (a Road block on one lane: RrcExtra.lane - "original" = the side's / the game's again) */
        x->lane[hh][g_pickLane] = (unsigned short)(val == BLK_ORIG ? 0 : val);
        Status("Piece %d lane %d: %s (Ctrl+click: the whole side)", k, g_pickLane + 1, val == BLK_ORIG ? "as the side has it" : "painted"); BlockSync(k); g_dirty = 1; Redraw(); return; }
    if (cell == 6) { int j; for (j = 0; j < 8; j++) if ((j < (int)s->lanesL) == !side) x->lane[hh][j] = 0; }   /* (the whole side: its lanes' own surfaces go) */
    if (val == BLK_BUILD || (val >= BLK_FAC0 && val < BLK_FAC0 + (unsigned)g_nFac)) {   /* Buildings (the mix, or one facade): on the cell, its slope or not - from it out */
        if (cell == 0) { Status("Buildings stand from P0 out - not on the verge"); return; }
        int cab = val != BLK_BUILD && FacIsCabin(g_facVal[val - BLK_FAC0]) >= 0;   /* (a forest building: no facade needed - any track) */
        if (!x->bld[hh][side] || !(x->bldCode[hh][side] | 0) || x->bldCode[hh][side] == 0xff) { int c = FacDonorCode(k); if (c < 0 && !cab) { Status("Buildings: this course has no facades"); return; } x->bldCode[hh][side] = (unsigned char)(c < 0 ? 0xff : c); }
        x->bld[hh][side] = (unsigned char)CellBld(cell);
        x->fac[hh][side] = (unsigned short)(val == BLK_BUILD ? 0 : g_facVal[val - BLK_FAC0]); x->facSet[hh][side] = val == BLK_BUILD ? 0 : g_facSet[val - BLK_FAC0];
        BlockSync(k); g_dirty = 1; Redraw(); return; }
    if (cell >= 1 && cell <= 4 && x->bld[hh][side] && cell >= BldCell(x->bld[hh][side])) x->bld[hh][side] = (unsigned char)(cell <= 3 ? CellBld(cell + 1) : 0);   /* (buildings over the cell: out past it) */
    v = CellVal(x, hh, side, cell, &vs); *v = (unsigned short)(val == BLK_ORIG ? 0 : val); *vs = (unsigned short)(val == BLK_ORIG ? 0 : val >> 16);
    if (cell == 6) *vs = 0;
    if (fp) { s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;   /* (no footpath on that side yet: one made - user, 2026-11-19 "i cant seem to apply the raised footpaths on the footpath") */
        if (C3_SideKind(&g_ra, s, k, hh, side) == SEC_PROFILE && !C3_SideWalk(&g_ra, s, k, hh, side)) WalkMake(k, hh, side);
        if (C3_SideKind(&g_ra, s, k, hh, side) == SEC_OPEN || C3_SideWalk(&g_ra, s, k, hh, side)) { unsigned char *g = &x->gutter[hh][side]; *g = (unsigned char)((*g & ~(7 << 2)) | (fp == 1 ? 0 : 4) << 2);
            x->lift[hh][side][0] = x->lift[hh][side][1] = 0; }   /* (its Raise / Lower / Level gone: raised / flush is the footpath's height - user, 2026-11-19 "the bridge raised ... appears below" a verge lowered 28) */
        else Status("Piece %d's %s side: the picture painted - no street verge on this track to make a kerb from", k, side ? "right" : "left"); }
    BlockSync(k); g_dirty = 1; Redraw(); }
/* ---- Note (user, 2026-11-18: "give me an annotate tool which plugs into the existing annotate server which communicates to you inside the map editor tool" - "you will
   need to make one"): a click in the 3D view, a note typed - with the place (piece, side, cell), the camera and a screenshot of the 3D view it goes to the annotate
   server (scripts\annotate_server.ps1, http://127.0.0.1:8737, run_editor starts it), which keeps them in analysis\annotations\inbox.jsonl for Claude; the server
   not running: written there directly */
#define NOTE_PORT 8737
static char g_noteText[2048]; static int g_noteRes;   /* (the text box: its text, 1 OK / 2 cancelled) */
static LRESULT CALLBACK NoteProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_COMMAND: if (LOWORD(wp) == IDOK) { GetWindowTextA(GetDlgItem(w, 100), g_noteText, sizeof g_noteText); g_noteRes = 1; DestroyWindow(w); return 0; }
        if (LOWORD(wp) == IDCANCEL) { g_noteRes = 2; DestroyWindow(w); return 0; } break;
    case WM_CLOSE: g_noteRes = 2; DestroyWindow(w); return 0; }
    return DefWindowProcA(w, m, wp, lp); }
static int NoteAsk(const char *title)   /* the note's text (g_noteText); 0 cancelled */
{   static int reg; HWND w, ed; MSG msg; POINT p; HINSTANCE in = GetModuleHandleA(NULL);
    if (!reg) { WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.hInstance = in; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = NoteProc; wc.lpszClassName = "CENoteWin"; RegisterClassA(&wc); reg = 1; }
    if (getenv("CE_TESTNOTE")) { strncpy(g_noteText, getenv("CE_TESTNOTE"), sizeof g_noteText - 1); return 1; }   /* (tests: the text, no box) */
    GetCursorPos(&p); g_noteRes = 0; g_noteText[0] = 0;
    w = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "CENoteWin", title, WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, p.x + 10, p.y + 10, 420, 200, g_main, NULL, in, NULL);
    ed = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 8, 8, 396, 118, w, (HMENU)100, in, NULL);
    SendMessageA(ed, WM_SETFONT, (WPARAM)g_font, 0);
    SendMessageA(CreateWindowA("BUTTON", "Send note", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 220, 134, 90, 26, w, (HMENU)IDOK, in, NULL), WM_SETFONT, (WPARAM)g_font, 0);
    SendMessageA(CreateWindowA("BUTTON", "Cancel", WS_CHILD | WS_VISIBLE, 314, 134, 90, 26, w, (HMENU)IDCANCEL, in, NULL), WM_SETFONT, (WPARAM)g_font, 0);
    EnableWindow(g_main, FALSE); SetForegroundWindow(w); SetFocus(ed);
    while (!g_noteRes && GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) { g_noteRes = 2; DestroyWindow(w); break; }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && GetKeyState(VK_CONTROL) < 0) { SendMessageA(w, WM_COMMAND, IDOK, 0); break; }   /* (Ctrl+Enter: send) */
        TranslateMessage(&msg); DispatchMessageA(&msg); }
    EnableWindow(g_main, TRUE); SetForegroundWindow(g_main);
    return g_noteRes == 1 && g_noteText[0]; }
static int BmpSave(HDC dc, HBITMAP bm, int w, int h, const char *path)   /* bitmap bm (w x h, selected in dc) into a .bmp file */
{   BITMAPINFOHEADER bi; BITMAPFILEHEADER fh; unsigned char *px; FILE *f; int ok = 0;
    memset(&bi, 0, sizeof bi); bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 24; bi.biSizeImage = ((w * 3 + 3) & ~3) * h;
    if ((px = (unsigned char *)malloc(bi.biSizeImage)) != NULL && GetDIBits(dc, bm, 0, h, px, (BITMAPINFO *)&bi, DIB_RGB_COLORS) && (f = fopen(path, "wb")) != NULL) {
        memset(&fh, 0, sizeof fh); fh.bfType = 0x4d42; fh.bfOffBits = sizeof fh + sizeof bi; fh.bfSize = fh.bfOffBits + bi.biSizeImage;
        fwrite(&fh, sizeof fh, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px, 1, bi.biSizeImage, f); fclose(f); ok = 1; }
    free(px); return ok; }
static int NoteShot(const char *path)   /* the 3D view as it is into a .bmp (PrintWindow: what the GPU drew too) */
{   RECT r; HDC sc, dc; HBITMAP bm; BITMAPINFOHEADER bi; BITMAPFILEHEADER fh; unsigned char *px; FILE *f; int w, h, ok = 0;
    GetClientRect(g_view, &r); w = r.right; h = r.bottom; if (w <= 0 || h <= 0) return 0;
    sc = GetDC(g_view); dc = CreateCompatibleDC(sc); bm = CreateCompatibleBitmap(sc, w, h); SelectObject(dc, bm);
    if (!PrintWindow(g_view, dc, 2)) BitBlt(dc, 0, 0, w, h, sc, 0, 0, SRCCOPY);
    memset(&bi, 0, sizeof bi); bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 24; bi.biSizeImage = ((w * 3 + 3) & ~3) * h;
    if ((px = (unsigned char *)malloc(bi.biSizeImage)) != NULL && GetDIBits(dc, bm, 0, h, px, (BITMAPINFO *)&bi, DIB_RGB_COLORS) && (f = fopen(path, "wb")) != NULL) {
        memset(&fh, 0, sizeof fh); fh.bfType = 0x4d42; fh.bfOffBits = sizeof fh + sizeof bi; fh.bfSize = fh.bfOffBits + bi.biSizeImage;
        fwrite(&fh, sizeof fh, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px, 1, bi.biSizeImage, f); fclose(f); ok = 1; }
    free(px); DeleteObject(bm); DeleteDC(dc); ReleaseDC(g_view, sc); return ok; }
static void JsonStr(char *o, size_t n, const char *t)   /* t as a JSON string (quoted) */
{   size_t j = 0; if (n < 3) return; o[j++] = '"';
    for (; *t && j + 7 < n; t++) { unsigned char c = (unsigned char)*t;
        if (c == '"' || c == '\\') { o[j++] = '\\'; o[j++] = (char)c; } else if (c == '\n') { o[j++] = '\\'; o[j++] = 'n'; } else if (c == '\r') continue;
        else if (c < 0x20) j += sprintf(o + j, "\\u%04x", c); else if (c >= 0x80) j += sprintf(o + j, "\\u%04x", c); else o[j++] = (char)c; }   /* (the text box: ANSI - code page 1252 as \u) */
    o[j++] = '"'; o[j] = 0; }
static int NotePost(const char *json)   /* the note to the annotate server: 1 taken */
{   HINTERNET hs = WinHttpOpen(L"CourseEdit", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), hc = NULL, hr = NULL; DWORD st = 0, sz = sizeof st, n = (DWORD)strlen(json); int ok = 0;
    if (hs) { WinHttpSetTimeouts(hs, 800, 800, 1500, 1500); hc = WinHttpConnect(hs, L"127.0.0.1", NOTE_PORT, 0); }
    if (hc) hr = WinHttpOpenRequest(hc, L"POST", L"/note", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (hr && WinHttpSendRequest(hr, L"Content-Type: application/json\r\n", (DWORD)-1, (LPVOID)json, n, n, 0) && WinHttpReceiveResponse(hr, NULL)
        && WinHttpQueryHeaders(hr, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sz, WINHTTP_NO_HEADER_INDEX)) ok = st == 200;
    if (hr) WinHttpCloseHandle(hr); if (hc) WinHttpCloseHandle(hc); if (hs) WinHttpCloseHandle(hs);
    return ok; }
/* Note (user, 2026-11-18: "the annotation tool should allow me to draw over the UI for amending"): the editor's window as it is, shown over it - draw on it (red), type
   the note, Send: the picture drawn on and the note (the focus piece, the camera) to the annotate server, which Claude watches */
/* (user, 2026-11-19: "more drawing capabilities like box, also a history of annotations ive sent ... replace the note with a box with controls in it and a text
   area"): a floating Note box over the picture - the tools (Pen, Line, Arrow, Box, Circle), the colour, Undo / Clear, the text, Send / Cancel and the notes sent
   before (analysis\annotations\inbox.jsonl: time, new / done, the text; double-click: its picture) */
#include <shellapi.h>
static HWND g_ovl, g_ovlPanel, g_ovlEd, g_ovlHist, g_ovlHistTxt; static HDC g_ovlDC, g_ovlOrig, g_ovlPrevDC; static HBITMAP g_ovlBm, g_ovlOrigBm, g_ovlPrevBm;
static int g_ovlW, g_ovlH, g_ovlDraw, g_ovlX, g_ovlY, g_ovlX0, g_ovlY0, g_ovlRes, g_ovlTool, g_ovlCol;
#define OVL_UNDO 12
static HDC g_ovlUndo[OVL_UNDO]; static HBITMAP g_ovlUndoBm[OVL_UNDO]; static int g_ovlNU;
static char g_ovlHistShot[200][96]; static char *g_ovlHistText[200]; static int g_ovlNH;
static const COLORREF g_ovlCols[4] = { RGB(255, 30, 30), RGB(255, 220, 0), RGB(0, 220, 255), RGB(255, 255, 255) };
enum { OVL_PEN, OVL_LINE, OVL_ARROW, OVL_BOX, OVL_CIRCLE };
static void OvlShape(HDC d, int x0, int y0, int x1, int y1)   /* the tool's shape from (x0, y0) to (x1, y1) */
{   HPEN pn = CreatePen(PS_SOLID, 4, g_ovlCols[g_ovlCol]), op = (HPEN)SelectObject(d, pn); HBRUSH ob = (HBRUSH)SelectObject(d, GetStockObject(NULL_BRUSH));
    if (g_ovlTool == OVL_BOX) Rectangle(d, x0, y0, x1, y1);
    else if (g_ovlTool == OVL_CIRCLE) Ellipse(d, x0, y0, x1, y1);
    else { MoveToEx(d, x0, y0, NULL); LineTo(d, x1, y1);
        if (g_ovlTool == OVL_ARROW) { double dx = x1 - x0, dy = y1 - y0, l = sqrt(dx * dx + dy * dy); if (l > 1) { double ux = dx / l, uy = dy / l, hl = l < 60 ? l * 0.4 : 24;
            MoveToEx(d, x1, y1, NULL); LineTo(d, (int)(x1 - hl * (ux - 0.5 * uy)), (int)(y1 - hl * (uy + 0.5 * ux)));
            MoveToEx(d, x1, y1, NULL); LineTo(d, (int)(x1 - hl * (ux + 0.5 * uy)), (int)(y1 - hl * (uy - 0.5 * ux))); } } }
    SelectObject(d, ob); SelectObject(d, op); DeleteObject(pn); }
static void OvlPush(void)   /* the drawing as it is: an undo step */
{   int i; HDC t; HBITMAP tb;
    if (g_ovlNU == OVL_UNDO) { t = g_ovlUndo[0]; tb = g_ovlUndoBm[0]; for (i = 1; i < OVL_UNDO; i++) { g_ovlUndo[i - 1] = g_ovlUndo[i]; g_ovlUndoBm[i - 1] = g_ovlUndoBm[i]; } g_ovlUndo[OVL_UNDO - 1] = t; g_ovlUndoBm[OVL_UNDO - 1] = tb; g_ovlNU--; }
    if (!g_ovlUndo[g_ovlNU]) { HDC sc = GetDC(NULL); g_ovlUndo[g_ovlNU] = CreateCompatibleDC(sc); g_ovlUndoBm[g_ovlNU] = CreateCompatibleBitmap(sc, g_ovlW, g_ovlH); ReleaseDC(NULL, sc); SelectObject(g_ovlUndo[g_ovlNU], g_ovlUndoBm[g_ovlNU]); }
    BitBlt(g_ovlUndo[g_ovlNU++], 0, 0, g_ovlW, g_ovlH, g_ovlDC, 0, 0, SRCCOPY); }
static void JsonField(const char *line, const char *key, char *out, int n)   /* "key":"value" of a JSON line, unescaped (\n, \", \\, \uXXXX) */
{   char k[40]; const char *p; int j = 0; out[0] = 0; sprintf(k, "\"%s\":\"", key); if (!(p = strstr(line, k))) return; p += strlen(k);
    while (*p && *p != '"' && j < n - 1) { if (*p == '\\' && p[1]) { p++; if (*p == 'n') { if (j < n - 2) { out[j++] = '\r'; out[j++] = '\n'; } p++; continue; } if (*p == 'u') { unsigned v = 0; sscanf(p + 1, "%4x", &v); out[j++] = (char)(v < 256 ? v : '?'); p += 5; continue; } }
        out[j++] = *p++; } out[j] = 0; }
static void OvlHistFill(void)   /* the notes sent (inbox.jsonl), newest first */
{   char ib[MAX_PATH], line[16384], tm[32], st[16], tx[4096], it[160]; FILE *f; int i;
    for (i = 0; i < g_ovlNH; i++) free(g_ovlHistText[i]); g_ovlNH = 0; SendMessageA(g_ovlHist, LB_RESETCONTENT, 0, 0);
    sprintf(ib, "%s\\..\\analysis\\annotations\\inbox.jsonl", g_dataDir);
    if (!(f = fopen(ib, "rb"))) return;
    while (fgets(line, sizeof line, f) && g_ovlNH < 200) { char *c;
        JsonField(line, "time", tm, sizeof tm); JsonField(line, "state", st, sizeof st); JsonField(line, "text", tx, sizeof tx); if (!tm[0]) continue;
        JsonField(line, "shot", g_ovlHistShot[g_ovlNH], sizeof g_ovlHistShot[0]); g_ovlHistText[g_ovlNH] = _strdup(tx);
        sprintf(it, "%.5s  %-4s  %.100s", tm + 11, st, tx); for (c = it; *c; c++) if (*c == '\r' || *c == '\n') *c = ' ';
        SendMessageA(g_ovlHist, LB_INSERTSTRING, 0, (LPARAM)it); SendMessageA(g_ovlHist, LB_SETITEMDATA, 0, g_ovlNH); g_ovlNH++; }
    fclose(f); }
static LRESULT CALLBACK OvlProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; HDC d = BeginPaint(w, &ps); BitBlt(d, 0, 0, g_ovlW, g_ovlH, g_ovlDC, 0, 0, SRCCOPY); EndPaint(w, &ps); return 0; }
    case WM_LBUTTONDOWN: OvlPush(); g_ovlDraw = 1; g_ovlX = g_ovlX0 = (short)LOWORD(lp); g_ovlY = g_ovlY0 = (short)HIWORD(lp); BitBlt(g_ovlPrevDC, 0, 0, g_ovlW, g_ovlH, g_ovlDC, 0, 0, SRCCOPY); SetCapture(w); return 0;
    case WM_MOUSEMOVE: if (g_ovlDraw) { int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            if (g_ovlTool == OVL_PEN) { RECT r; HPEN pn = CreatePen(PS_SOLID, 4, g_ovlCols[g_ovlCol]), op = (HPEN)SelectObject(g_ovlDC, pn);
                MoveToEx(g_ovlDC, g_ovlX, g_ovlY, NULL); LineTo(g_ovlDC, x, y); SelectObject(g_ovlDC, op); DeleteObject(pn);
                r.left = (x < g_ovlX ? x : g_ovlX) - 4; r.right = (x > g_ovlX ? x : g_ovlX) + 4; r.top = (y < g_ovlY ? y : g_ovlY) - 4; r.bottom = (y > g_ovlY ? y : g_ovlY) + 4; InvalidateRect(w, &r, FALSE); }
            else { BitBlt(g_ovlDC, 0, 0, g_ovlW, g_ovlH, g_ovlPrevDC, 0, 0, SRCCOPY); OvlShape(g_ovlDC, g_ovlX0, g_ovlY0, x, y); InvalidateRect(w, NULL, FALSE); }   /* (the shape follows the mouse) */
            g_ovlX = x; g_ovlY = y; } return 0;
    case WM_LBUTTONUP: if (g_ovlDraw) { g_ovlDraw = 0; ReleaseCapture(); } return 0;
    case WM_COMMAND: { int id = LOWORD(wp);
        if (id == IDOK) { GetWindowTextA(g_ovlEd, g_noteText, sizeof g_noteText); g_ovlRes = 1; return 0; }
        if (id == IDCANCEL) { g_ovlRes = 2; return 0; }
        if (id == 102) { OvlPush(); BitBlt(g_ovlDC, 0, 0, g_ovlW, g_ovlH, g_ovlOrig, 0, 0, SRCCOPY); InvalidateRect(g_ovl, NULL, FALSE); return 0; }   /* (Clear: the drawing off) */
        if (id == 103) { if (g_ovlNU > 0) { BitBlt(g_ovlDC, 0, 0, g_ovlW, g_ovlH, g_ovlUndo[--g_ovlNU], 0, 0, SRCCOPY); InvalidateRect(g_ovl, NULL, FALSE); } return 0; }   /* (Undo) */
        if (id >= 110 && id <= 114) { g_ovlTool = id - 110; return 0; }
        if (id >= 120 && id <= 123) { g_ovlCol = id - 120; return 0; }
        if (id == 130 && (HIWORD(wp) == LBN_SELCHANGE || HIWORD(wp) == LBN_DBLCLK)) { int i = (int)SendMessageA(g_ovlHist, LB_GETCURSEL, 0, 0), q = i >= 0 ? (int)SendMessageA(g_ovlHist, LB_GETITEMDATA, i, 0) : -1;
            if (q >= 0 && q < g_ovlNH) { SetWindowTextA(g_ovlHistTxt, g_ovlHistText[q] ? g_ovlHistText[q] : "");
                if (HIWORD(wp) == LBN_DBLCLK && g_ovlHistShot[q][0]) { char sp[MAX_PATH]; char *c; sprintf(sp, "%s\\..\\analysis\\annotations\\%s", g_dataDir, g_ovlHistShot[q]); for (c = sp; *c; c++) if (*c == '/') *c = '\\'; ShellExecuteA(NULL, "open", sp, NULL, NULL, SW_SHOWNORMAL); } }
            return 0; }
        break; }
    case WM_CLOSE: g_ovlRes = 2; return 0; }
    return DefWindowProcA(w, m, wp, lp); }
static LRESULT CALLBACK OvlPanelProc(HWND w, UINT m, WPARAM wp, LPARAM lp)   /* the Note box: its controls go on to the overlay */
{   if (m == WM_COMMAND) return OvlProc(g_ovl, m, wp, lp);
    if (m == WM_CLOSE) { g_ovlRes = 2; return 0; }
    return DefWindowProcA(w, m, wp, lp); }
static HWND OvlCtl(const char *cls, const char *txt, DWORD st, int x, int y, int w, int h, int id)
{   HWND c = CreateWindowExA(!strcmp(cls, "EDIT") || !strcmp(cls, "LISTBOX") ? WS_EX_CLIENTEDGE : 0, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, w, h, g_ovlPanel, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)g_font, 0); return c; }
static void NoteDraw(void)   /* Note: the overlay, then the note sent */
{   static int reg; RECT wr; HDC sc; MSG msg; HINSTANCE in = GetModuleHandleA(NULL); char dir[MAX_PATH], shot[MAX_PATH], name[64], *js, txt[4300]; SYSTEMTIME t; FILE *f; int k = g_focus, hh, i;
    static const char *const tn[5] = { "Pen", "Line", "Arrow", "Box", "Circle" }, *const cn[4] = { "Red", "Yellow", "Cyan", "White" };
    if (!g_open || g_ovl) return;
    if (!reg) { WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.hInstance = in; wc.hCursor = LoadCursor(NULL, IDC_CROSS); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = OvlProc; wc.lpszClassName = "CENoteOverlay"; RegisterClassA(&wc);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpfnWndProc = OvlPanelProc; wc.lpszClassName = "CENotePanel"; RegisterClassA(&wc); reg = 1; }
    GetWindowRect(g_main, &wr); g_ovlW = wr.right - wr.left; g_ovlH = wr.bottom - wr.top;
    sc = GetDC(NULL); g_ovlDC = CreateCompatibleDC(sc); g_ovlOrig = CreateCompatibleDC(sc); g_ovlPrevDC = CreateCompatibleDC(sc); g_ovlBm = CreateCompatibleBitmap(sc, g_ovlW, g_ovlH);
    g_ovlOrigBm = CreateCompatibleBitmap(sc, g_ovlW, g_ovlH); g_ovlPrevBm = CreateCompatibleBitmap(sc, g_ovlW, g_ovlH); ReleaseDC(NULL, sc);
    SelectObject(g_ovlDC, g_ovlBm); SelectObject(g_ovlOrig, g_ovlOrigBm); SelectObject(g_ovlPrevDC, g_ovlPrevBm);
    if (!PrintWindow(g_main, g_ovlOrig, 2)) { HDC wd = GetWindowDC(g_main); BitBlt(g_ovlOrig, 0, 0, g_ovlW, g_ovlH, wd, 0, 0, SRCCOPY); ReleaseDC(g_main, wd); }   /* (the window as it is: the 3D view too) */
    BitBlt(g_ovlDC, 0, 0, g_ovlW, g_ovlH, g_ovlOrig, 0, 0, SRCCOPY);
    g_ovlRes = 0; g_ovlDraw = 0; g_noteText[0] = 0; g_ovlNU = 0;
    g_ovl = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "CENoteOverlay", "Note", WS_POPUP | WS_VISIBLE, wr.left, wr.top, g_ovlW, g_ovlH, g_main, NULL, in, NULL);
    g_ovlPanel = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "CENotePanel", "Note for Claude", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, wr.right - 400, wr.top + 120, 380, 560, g_ovl, NULL, in, NULL);
    for (i = 0; i < 5; i++) OvlCtl("BUTTON", tn[i], BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i == 0 ? WS_GROUP : 0), 8 + i * 72, 8, 68, 28, 110 + i);
    for (i = 0; i < 4; i++) OvlCtl("BUTTON", cn[i], BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i == 0 ? WS_GROUP : 0), 8 + i * 72, 40, 68, 26, 120 + i);
    g_ovlTool = OVL_BOX;   /* (every note starts with Box - user, 2026-11-20 "when setting an annotation it has to default to box") */
    CheckDlgButton(g_ovlPanel, 110 + g_ovlTool, BST_CHECKED); CheckDlgButton(g_ovlPanel, 120 + g_ovlCol, BST_CHECKED);
    OvlCtl("BUTTON", "Undo", 0, 8, 72, 80, 26, 103); OvlCtl("BUTTON", "Clear drawing", 0, 92, 72, 110, 26, 102);
    g_ovlEd = OvlCtl("EDIT", "", WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_TABSTOP, 8, 106, 356, 140, 100);
    SendMessageA(g_ovlEd, EM_SETCUEBANNER, TRUE, (LPARAM)L"Your note for Claude (Ctrl+Enter sends)");
    OvlCtl("BUTTON", "Send to Claude", BS_DEFPUSHBUTTON, 8, 252, 140, 30, IDOK); OvlCtl("BUTTON", "Cancel", 0, 284, 252, 80, 30, IDCANCEL);
    OvlCtl("STATIC", "Notes sent (click: read, double-click: its picture)", 0, 8, 292, 356, 18, -1);
    g_ovlHist = OvlCtl("LISTBOX", "", WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 8, 312, 356, 120, 130);
    g_ovlHistTxt = OvlCtl("EDIT", "", WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 8, 436, 356, 84, 131);
    OvlHistFill();
    if (getenv("CE_TESTNOTE")) { int tl; for (tl = 0; tl < 5; tl++) { g_ovlTool = tl; OvlShape(g_ovlDC, 80 + tl * 160, g_ovlH / 3, 200 + tl * 160, g_ovlH / 3 + 100); } g_ovlTool = OVL_BOX;   /* (tests: each tool, the text) */
        strncpy(g_noteText, getenv("CE_TESTNOTE"), sizeof g_noteText - 1); if (!getenv("CE_TESTNOTEHOLD")) g_ovlRes = 1; else SetWindowTextA(g_ovlEd, g_noteText); InvalidateRect(g_ovl, NULL, FALSE); }
    EnableWindow(g_main, FALSE); SetForegroundWindow(g_ovlPanel); SetFocus(g_ovlEd);
    while (!g_ovlRes && GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) { g_ovlRes = 2; break; }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && msg.hwnd == g_ovlEd && GetKeyState(VK_CONTROL) < 0) { GetWindowTextA(g_ovlEd, g_noteText, sizeof g_noteText); g_ovlRes = 1; break; }   /* (Ctrl+Enter: send) */
        TranslateMessage(&msg); DispatchMessageA(&msg); }
    EnableWindow(g_main, TRUE); DestroyWindow(g_ovlPanel); g_ovlPanel = NULL; DestroyWindow(g_ovl); g_ovl = NULL; SetForegroundWindow(g_main);
    for (i = 0; i < OVL_UNDO; i++) if (g_ovlUndo[i]) { DeleteDC(g_ovlUndo[i]); DeleteObject(g_ovlUndoBm[i]); g_ovlUndo[i] = NULL; g_ovlUndoBm[i] = NULL; }
    for (i = 0; i < g_ovlNH; i++) free(g_ovlHistText[i]); g_ovlNH = 0;
    DeleteDC(g_ovlPrevDC); DeleteObject(g_ovlPrevBm);
    if (g_ovlRes == 1 && !g_noteText[0]) g_ovlRes = 2;
    if (g_ovlRes == 1) {
        hh = g_half && k >= 0 && k < g_c.n && g_c.piece[k].layout == 2;
        GetLocalTime(&t); sprintf(name, "note_%04d%02d%02d_%02d%02d%02d_%03d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        sprintf(dir, "%s\\..\\analysis\\annotations", g_dataDir); CreateDirectoryA(dir, NULL); sprintf(shot, "%s\\shots", dir); CreateDirectoryA(shot, NULL);
        sprintf(shot, "%s\\shots\\%s.bmp", dir, name); if (!BmpSave(g_ovlDC, g_ovlBm, g_ovlW, g_ovlH, shot)) shot[0] = 0;
        JsonStr(txt, sizeof txt, g_noteText);
        if ((js = (char *)malloc(8192)) != NULL) {
            sprintf(js, "{\"id\":\"%s\",\"time\":\"%04d-%02d-%02d %02d:%02d:%02d\",\"kind\":\"drawing\",\"track\":%d,\"level\":%d,\"piece\":%d,\"half\":%d,\"side\":\"\",\"cell\":\"\","
                        "\"camera\":{\"s\":%.2f,\"u\":%.0f,\"yaw\":%.3f,\"pitch\":%.3f,\"dist\":%.0f},\"edited\":%d,\"shot\":\"%s%s%s\",\"text\":%s,\"state\":\"new\"}",
                    name, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, g_track, g_level, k, hh, g_camS, g_camU, g_yaw, g_pitch, g_dist, g_dirty,
                    shot[0] ? "shots/" : "", shot[0] ? name : "", shot[0] ? ".bmp" : "", txt);
            if (NotePost(js)) Status("Note sent to Claude (with your drawing)");
            else { char ib[MAX_PATH]; sprintf(ib, "%s\\inbox.jsonl", dir);
                if ((f = fopen(ib, "ab")) != NULL) { fprintf(f, "%s\n", js); fclose(f); Status("Note saved - the annotate server is not running: written to analysis\\annotations\\inbox.jsonl"); }
                else Status("Note: could not save it (analysis\\annotations)"); }
            free(js); } }
    else Status("Note: cancelled");
    DeleteDC(g_ovlDC); DeleteDC(g_ovlOrig); DeleteObject(g_ovlBm); DeleteObject(g_ovlOrigBm); }
static void NoteAt(int x, int y)   /* Note: the click at frame pixel x, y */
{   int k, part = 0, cell = -1, hh; char dir[MAX_PATH], shot[MAX_PATH], name[64], title[160], *js, txt[4300]; SYSTEMTIME t; FILE *f;
    if (g_noteDone || !g_open) return; g_noteDone = 1;
    k = CellPickAny(x, y, &part, &cell); if (k < 0) { k = PickAt(x, y, &part); cell = -1; }
    if (k < 0) k = g_focus;
    hh = g_half && k >= 0 && k < g_c.n && g_c.piece[k].layout == 2;
    GetLocalTime(&t); sprintf(name, "note_%04d%02d%02d_%02d%02d%02d_%03d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    sprintf(dir, "%s\\..\\analysis\\annotations", g_dataDir); CreateDirectoryA(dir, NULL); sprintf(shot, "%s\\shots", dir); CreateDirectoryA(shot, NULL);
    sprintf(shot, "%s\\shots\\%s.bmp", dir, name); if (!NoteShot(shot)) shot[0] = 0;   /* (before the text box covers it) */
    sprintf(title, "Note - piece %d%s%s%s", k, part == 1 ? ", left" : part == 2 ? ", right" : "", cell >= 0 ? " " : "", cell >= 0 ? g_cellName[cell] : "");
    if (!NoteAsk(title)) { if (shot[0]) DeleteFileA(shot); Status("Note: cancelled"); return; }
    JsonStr(txt, sizeof txt, g_noteText);
    if (!(js = (char *)malloc(8192))) return;
    sprintf(js, "{\"id\":\"%s\",\"time\":\"%04d-%02d-%02d %02d:%02d:%02d\",\"track\":%d,\"level\":%d,\"piece\":%d,\"half\":%d,\"side\":\"%s\",\"cell\":\"%s\","
                "\"camera\":{\"s\":%.2f,\"u\":%.0f,\"yaw\":%.3f,\"pitch\":%.3f,\"dist\":%.0f},\"edited\":%d,\"shot\":\"%s\",\"text\":%s,\"state\":\"new\"}",
            name, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, g_track, g_level, k, hh, part == 1 ? "left" : part == 2 ? "right" : "road", cell >= 0 ? g_cellName[cell] : "",
            g_camS, g_camU, g_yaw, g_pitch, g_dist, g_dirty, shot[0] ? "shots/" : "", txt);
    if (shot[0]) { char *q = strstr(js, "\"shots/\""); if (q) { char rest[6000]; strcpy(rest, q + 8); sprintf(q + 7, "%s.bmp\"%s", name, rest); } }   /* (the shot's file under annotations\\) */
    if (NotePost(js)) Status("Note sent to the annotate server (piece %d) - Claude reads it from analysis\\annotations", k);
    else { char ib[MAX_PATH]; sprintf(ib, "%s\\inbox.jsonl", dir);
        if ((f = fopen(ib, "ab")) != NULL) { fprintf(f, "%s\n", js); fclose(f); Status("Note saved (piece %d) - the annotate server is not running: written to analysis\\annotations\\inbox.jsonl", k); }
        else Status("Note: could not save it (analysis\\annotations)"); }
    free(js); }
static int g_hStep = 25;   /* (Raise / Lower: units a vertex - the Heights toolbar; Shift 4 x) */
static const char *const g_vtxNames[6] = { "road edge", "curb top", "verge edge", "P0", "P1", "P2" }, *const *const g_vtxName = g_vtxNames + 1;   /* (vertex -1: the road's edge) */
static int VtxOk(int k, int side, int v)   /* piece k's side has vertex v (0 curb top, 1 verge edge: streets and terrain; 2..4 P0..P2: terrain) */
{   int hh; const RoadSection *s; if (k < 0 || k >= g_c.n || !g_ra.ext || k >= g_ra.next) return 0;
    hh = g_half && g_c.piece[k].layout == 2; s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; (void)v;
    {   int sk = C3_SideKind(&g_ra, s, k, hh, side); return sk == SEC_PROFILE || (sk == SEC_OPEN && !(s->kindFlags & 0x20)); } }   /* (a street: terrain when its P0..P2 move) */
static double VtxGet(int k, int side, int v)   /* its height (the mesh's: C3_SectionAt) */
{   int hh = g_half && g_c.piece[k].layout == 2; C3Row r; C3_SectionAt(&g_ra, hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA, k, hh, 0, &r); return r.h[side ? 9 + v : 5 - v]; }
static void VtxAdd(int k, int side, int v, int d)   /* its height + d (RrcExtra.lift / the terrain point: a street made terrain first) - TerrRec(k) first; the road's
                                                      edge (v -1) stays: the road keeps its height */
{   int hh = g_half && g_c.piece[k].layout == 2; RoadSection *s;
    if (v < 0) return;
    if (v >= 2 && !EnsureTerrain(k, side)) return;
    s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
    if (v <= 1) g_ra.ext[k].lift[hh][side][v] = (short)(g_ra.ext[k].lift[hh][side][v] + d); else s->profile[((v - 2) * 2 + side) * 2 + 1] += d; }
static void FlattenAt(int k, int side, int cell)   /* Flatten (g_bpaint 9): ground cell `cell` of piece k's side level - its corners (its inner and outer vertex at piece k and
                                                     k + 1) at their mean height, so a building stands on it square */
{   int va, vb, kk, v, n = 0; double sum = 0; int cnt = 0;
    if (!g_open || !g_tsOn || k < 0 || k + 1 >= g_c.n || !g_ra.ext || k + 1 >= g_ra.next || cell < 0 || cell > 4) { if (cell == 5 || cell == 6) Status("Flatten: the ground cells (verge, P0, P1, P2, P3)"); return; }
    va = cell == 0 ? 0 : cell == 4 ? 4 : cell; vb = cell == 0 ? 1 : cell == 4 ? 4 : cell + 1;   /* (the cell's vertices: verge = curb top .. verge edge, P0 = verge edge .. P0, ...) */
    for (kk = k; kk <= k + 1; kk++) for (v = va; v <= vb; v++) if (VtxOk(kk, side, v)) { sum += VtxGet(kk, side, v); cnt++; }
    if (!cnt) return;
    sum /= cnt;
    for (kk = k; kk <= k + 1; kk++) for (v = va; v <= vb; v++) { int d;
        if (!VtxOk(kk, side, v) || !TerrRec(kk)) continue;
        d = (int)floor(sum - VtxGet(kk, side, v) + 0.5); if (!d) continue;
        VtxAdd(kk, side, v, d); BlockSync(kk); n++; }
    if (n) { g_dirty = 1; Redraw(); }
    Status("Flattened piece %d %s %s at %.0f (%d vertices moved) - a building stands on it square", k, side ? "right" : "left", g_cellName[cell], sum, n); }
static void ClearCourse(int fresh)   /* Clear course (user, 2026-11-18): a blank grid to build on - every side of every piece (cross streets kept) flat terrain with the
                                   grass of the course's nearest terrain, its points at road level, no buildings / walls / footpaths / trees / lamps / painted cells; one undo step.
                                   fresh (New track - user, 2026-11-18 "make a new track please with a button"): the road too - straight and level, no cross streets - to shape
                                   with the plan's points and the Heights / Widths toolbars */
{   int k, hh, side, ds, d, i, n = 0; RoadSection dn;
    if (!g_open || !g_ra.ext || g_ra.next < g_c.n) return;
    if ((d = BlockDonor(g_focus >= 0 ? g_focus : 0, 2, 0, &ds)) < 0) { Status("Clear course: this course has no terrain to take its grass from"); return; }
    dn = g_c.piece[d].halfA;   /* (a copy: the donor is cleared too) */
    TerrBegin();
    for (k = 0; k < g_c.n; k++) for (hh = 0; hh < (g_c.piece[k].layout == 2 ? 2 : 1); hh++) { RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; RrcExtra *x = &g_ra.ext[k];
        if (!fresh && s->kind == SEC_OPEN && (s->kindFlags & 0x20)) continue;   /* (a cross street) */
        if (!TerrRec(k)) { TerrEnd(); return; }
        if (fresh && !hh && PlanNewFork(k)) { RoadPiece *pc = &g_c.piece[k]; PlanForkMerge(pc); pc->layout = g_orig[k].layout; pc->halfB = g_orig[k].halfB; pc->splitX = g_orig[k].splitX; pc->splitSlope = g_orig[k].splitSlope; }   /* (New track: the forks made here gone too) */
        s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; x = &g_ra.ext[k];
        if (fresh) { s->curve = 0; s->hill = 0; Derive(s, 0xb8); Derive(s, 0xbc); s->kindFlags &= ~0x20; }   /* (New track: the road straight and level, no cross street) */
        for (side = 0; side < 2; side++) { BlockSideTerrain(s, x, hh, side, &dn, ds);
            for (i = 0; i < 3; i++) { s->profile[(i * 2 + side) * 2] = (int)((side ? s->outerR : s->outerL) + (side ? 1 : -1) * (500 + 1500 * i)); s->profile[(i * 2 + side) * 2 + 1] = 0; }
            x->bld[hh][side] = 0; x->walk[hh][side] = 0; x->gutter[hh][side] = 2; x->fac[hh][side] = 0; x->edge[hh][side] = 0; x->lift[hh][side][0] = x->lift[hh][side][1] = 0;
            x->cell[hh][side][0] = x->cell[hh][side][1] = 0; }
        if (s->kind != SEC_PROFILE) { s->kind = SEC_PROFILE; Derive(s, 0x3c); }   /* (walls, tunnels: terrain) */
        s->rowN = 0; s->spriteN = 0; x->forest[hh] = 0;
        BlockSync(k); n++; }
    g_dirty = 1; Redraw(); TerrEnd();
    if (fresh) Status("New track: %d pieces of straight, level road on flat grass - drag the plan's points to bend it, Heights / Widths to shape it (Ctrl+Z: undo; Save: this track's slot)", n);
    else Status("Course cleared: %d pieces flat grass (Ctrl+Z: undo)", n); }
/* Level cell by cell (user, 2026-11-19: "when i drag level from one cell it should level each cell at the same height in the grid"): the first cell pressed gives
   the height (its corners' mean - as FlattenAt), every ground cell the drag goes over has its corners (its inner and outer vertex at piece k and k + 1) put there */
static void LevelCell(int k, int side, int cell)
{   int va, vb, kk, v, n = 0;
    if (!g_open || !g_tsOn || k < 0 || k + 1 >= g_c.n || !g_ra.ext || k + 1 >= g_ra.next || cell < 0 || cell > 4) return;
    va = cell == 0 ? 0 : cell == 4 ? 4 : cell; vb = cell == 0 ? 1 : cell == 4 ? 4 : cell + 1;   /* (the cell's vertices: verge = curb top .. verge edge, P0 = verge edge .. P0, ...) */
    if (!g_lcHas) { double sum = 0; int cnt = 0;
        for (kk = k; kk <= k + 1; kk++) for (v = va; v <= vb; v++) if (VtxOk(kk, side, v)) { sum += VtxGet(kk, side, v); cnt++; }
        if (!cnt) return; g_lcH = sum / cnt; g_lcHas = 1; }
    for (kk = k; kk <= k + 1; kk++) for (v = va; v <= vb; v++) { int d;
        if (!VtxOk(kk, side, v)) continue;
        d = (int)floor(g_lcH - VtxGet(kk, side, v) + 0.5); if (!d || !TerrRec(kk)) continue;
        VtxAdd(kk, side, v, d); BlockSync(kk); n++; }
    if (n) { g_dirty = 1; Redraw(); }
    Status("Level: piece %d %s %s at %.0f - drag over more cells to bring them to it (Ctrl+Z: the stroke)", k, side ? "right" : "left", g_cellName[cell], g_lcH); }
static void LevelApply(void)   /* Level let go (user, 2026-11-18: "start on a grid cell and then drag to another grid cell and it should then level them both to join in the center
                                  smoothly"; "the road and the curb" too): the vertices from the one pressed to the one let go on (the pieces between, the vertices between across) to the two's mean
                                  height, LV_EASE pieces either side easing back to their own (a cosine) */
{   enum { LV_EASE = 4 }; int ka = g_lvK0 < g_lvK1 ? g_lvK0 : g_lvK1, kb = g_lvK0 < g_lvK1 ? g_lvK1 : g_lvK0, va = g_lvV0 < g_lvV1 ? g_lvV0 : g_lvV1, vb = g_lvV0 < g_lvV1 ? g_lvV1 : g_lvV0, k, v, n = 0;
    double tgt = g_lvV0 < 0 ? VtxGet(g_lvK0, g_lvSide, -1) : g_lvV1 < 0 ? VtxGet(g_lvK1, g_lvSide, -1) : (VtxGet(g_lvK0, g_lvSide, g_lvV0) + VtxGet(g_lvK1, g_lvSide, g_lvV1)) * 0.5;   /* (from / to the road's
                                                                                                         edge: down to the road - it stays; else the two meet at their middle) */
    for (k = ka - LV_EASE; k <= kb + LV_EASE; k++) { double d = k < ka ? ka - k : k > kb ? k - kb : 0, w = d > 0 ? 0.5 + 0.5 * cos(3.14159265 * d / (LV_EASE + 1)) : 1;
        for (v = va; v <= vb; v++) { double cur; int dd;
            if (!VtxOk(k, g_lvSide, v)) continue;
            cur = VtxGet(k, g_lvSide, v); dd = (int)floor((tgt - cur) * w + 0.5);
            if (!dd || !TerrRec(k)) continue;
            VtxAdd(k, g_lvSide, v, dd); BlockSync(k); n++; } }
    if (n) { g_dirty = 1; Redraw(); }
    Status("Levelled: piece %d %s to piece %d %s (%s) at %.0f - %d vertices, eased over %d pieces either side", g_lvK0, g_vtxName[g_lvV0], g_lvK1, g_vtxName[g_lvV1], g_lvSide ? "right" : "left", tgt, n, LV_EASE); }
static LRESULT CALLBACK HBarProc(HWND w, UINT m, WPARAM wp, LPARAM lp)   /* the Heights toolbar: its buttons go on to the main window; the step its own */
{   switch (m) {
    case WM_CLOSE: return 0;   /* (always shown: user, 2026-11-18) */
    case WM_COMMAND: if (LOWORD(wp) == ID_HSTEP) { if (HIWORD(wp) == CBN_SELCHANGE) { static const int st[5] = { 25, 50, 100, 200, 400 }; int i = (int)SendMessageA(g_hStepCb, CB_GETCURSEL, 0, 0); if (i >= 0 && i < 5) g_hStep = st[i]; } return 0; }
        return SendMessageA(g_main, m, wp, lp); }
    return DefWindowProcA(w, m, wp, lp); }
static HWND g_wBar, g_wBtn, g_wSideCb, g_wEd[5];   /* the Widths toolbar, its Drag edges; the numbers (user note 2026-11-27: "instead of dragging the road widths, can i set the road width
                                                         using the floating toolbar in numbers"): the side, its lanes, the verge's, P0's, P1's and P2's widths (units) */
static double VtxOut(int k, int side, int v); static void VtxOutSet(int k, int side, int v, double o); static void LaneSet(int k, int side, int lanes);   /* (below) */
static void WidthsFill(void)   /* the numbers as the focus piece has them (the side chosen; both: the right's) */
{   int k = g_focus, sd, v; char t[32]; const RoadSection *s;
    if (!g_wBar || !g_open || k < 0 || k >= g_c.n) return;
    sd = (int)SendMessageA(g_wSideCb, CB_GETCURSEL, 0, 0) == 0 ? 0 : 1;
    s = g_half && g_c.piece[k].layout == 2 ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
    sprintf(t, "%g", (sd ? s->laneR : s->laneL) / 256.0); SetWindowTextA(g_wEd[0], t);
    for (v = 1; v <= 4; v++) { sprintf(t, "%d", (int)floor(VtxOut(k, sd, v) - VtxOut(k, sd, v - 1) + 0.5)); SetWindowTextA(g_wEd[v], t); } }
static void WidthsApply(void)   /* the numbers onto every chosen piece's side(s): its lanes, then each cell's width out from the road's edge - one undo step; a box left empty: as it is */
{   char t[32]; double val[5]; int has[5], i, j, sd, sw = (int)SendMessageA(g_wSideCb, CB_GETCURSEL, 0, 0), n = 0;
    if (!g_open || !g_nsel) { Status("Widths: choose the pieces first"); return; }
    for (i = 0; i < 5; i++) { GetWindowTextA(g_wEd[i], t, sizeof t); has[i] = t[0] && sscanf(t, "%lf", &val[i]) == 1; if (has[i] && i && val[i] < 50) val[i] = 50; }
    if (has[0] && (val[0] < 1 || val[0] > 4)) { Status("Widths: lanes 1 .. 4"); return; }
    TerrBegin();
    for (i = 0; i < g_nsel; i++) { int k = g_sel[i]; if (!TerrRec(k)) continue;
        for (sd = 0; sd < 2; sd++) { double tg[5]; int pass;
            if (sw != 2 && sd != sw) continue;
            if (has[0]) LaneSet(k, sd, (int)floor(val[0] * 256 + 0.5));
            tg[0] = VtxOut(k, sd, 0); for (j = 1; j <= 4; j++) tg[j] = tg[j - 1] + (has[j] ? val[j] : VtxOut(k, sd, j) - VtxOut(k, sd, j - 1));
            for (pass = 0; pass < 3; pass++) { for (j = 4; j >= 1; j--) VtxOutSet(k, sd, j, tg[j]); for (j = 1; j <= 4; j++) VtxOutSet(k, sd, j, tg[j]); }   /* (each between its neighbours: outwards and inwards till all sit) */
            n++; }
        BlockSync(k); }
    TerrEnd(); g_dirty = 1; g_meshDirty = 1; Title(); Redraw(); WidthsFill();
    Status("Widths: %d side%s set (%s)", n, n == 1 ? "" : "s", sw == 0 ? "left" : sw == 1 ? "right" : "both sides"); }
static void HBarToggle(void)   /* the Heights and Widths toolbars shown, over the 3D view's top left (always: user, 2026-11-18 "always show the height floating toolbar") */
{   RECT vr, hr; GetWindowRect(g_view, &vr); SetWindowPos(g_hBar, HWND_TOP, vr.left + 8, vr.top + 30, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    GetWindowRect(g_hBar, &hr); if (g_wBar) SetWindowPos(g_wBar, HWND_TOP, vr.left + 8, hr.bottom + 4, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    Status("Heights: Raise / Lower / Level, then click / drag the grid - the curb sets its top, the verge its outer edge, P0 / P1 / P2 their points"); }
static void HeightAt(int k, int part, int cell)   /* Raise / Lower / Level (g_bpaint 5 / 6 / 7) at the vertex of the cell clicked (user, 2026-11-18: "use the raise level
                                                     lower to control the height of the side road, verge and onwards on the vertex points"): the curb -> its top, the verge
                                                     -> its outer edge (RrcExtra.lift: streets and terrain alike), P0 / P1 / P2 -> those terrain points (beyond: P2's) -
                                                     each vertex once a stroke; Level: the first vertex pressed gives the height */
{   int v;
    if (!g_open || !g_tsOn || k < 0 || k >= g_c.n || !g_ra.ext || k >= g_ra.next) return;
    if ((part != 1 && part != 2) || cell < 0 || cell > 6) return;
    v = cell == 6 ? -1 : cell == 5 ? 0 : cell == 0 ? 1 : cell >= 4 ? 4 : cell + 1;   /* (the vertex: -1 the road's edge, 0 curb top, 1 verge edge, 2..4 P0..P2) */
    HeightV(k, part - 1, v); }
static void HeightV(int k, int side, int v)   /* Raise / Lower / Level at vertex v (0 curb top, 1 verge edge, 2..4 P0..P2) of piece k's side (VtxPickAt: the one clicked) */
{   const char *const *vn = g_vtxName;
    int hh, i, key, sk, cur; RoadSection *s; C3Row r; double step = g_hStep * (GetKeyState(VK_SHIFT) < 0 ? 4 : 1);
    if (!g_open || !g_tsOn || k < 0 || k >= g_c.n || !g_ra.ext || k >= g_ra.next || side < 0 || side > 1 || v < -1 || v > 4) return;
    if (v < 0 && g_bpaint != 7) { Status("The road's edge stays at the road's height - Level from it brings the curb / verge / terrain down to the road"); return; } hh = g_half && g_c.piece[k].layout == 2; s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; sk = C3_SideKind(&g_ra, s, k, hh, side);
    if (!VtxOk(k, side, v)) { Status("Heights: piece %d's %s side has no %s (walls, a cross street)", k, side ? "right" : "left", vn[v]); return; }
    C3_SectionAt(&g_ra, s, k, hh, 0, &r);
    cur = (int)floor(r.h[side ? 9 + v : 5 - v] + 0.5);   /* (its height now: the row's points 1..5 - C3_SectionAt) */
    if (g_bpaint == 7) {   /* (Level: the one pressed, then the one the drag is over - LevelApply when let go) */
        if (!g_lvlOn) { g_lvlOn = 1; g_lvK0 = g_lvK1 = k; g_lvV0 = g_lvV1 = v; g_lvSide = side; }
        else if (side == g_lvSide) { g_lvK1 = k; g_lvV1 = v; }
        Status("Level: from piece %d %s to piece %d %s (%s) - let go to join them at %.0f", g_lvK0, vn[g_lvV0], g_lvK1, vn[g_lvV1], g_lvSide ? "right" : "left",
               g_lvV0 < 0 || g_lvV1 < 0 ? VtxGet(g_lvV0 < 0 ? g_lvK0 : g_lvK1, g_lvSide, -1) : (VtxGet(g_lvK0, g_lvSide, g_lvV0) + VtxGet(g_lvK1, g_lvSide, g_lvV1)) * 0.5);
        return; }
    key = (k * 2 + side) * 8 + v + 1;
    for (i = 0; i < g_hVisN && g_hVis[i] != key; i++) ; if (i < g_hVisN) return;   /* (done this stroke) */
    if (g_hVisN == g_hVisCap) { int nc = g_hVisCap ? g_hVisCap * 2 : 256, *nv = (int *)realloc(g_hVis, sizeof(int) * nc); if (!nv) return; g_hVis = nv; g_hVisCap = nc; }
    g_hVis[g_hVisN++] = key;
    {   int d = g_bpaint == 7 ? (int)g_lvlH - cur : (int)(g_bpaint == 5 ? step : -step);
        if (!d || !TerrRec(k)) return;
        VtxAdd(k, side, v, d);
        if (g_bpaint != 7) Status("%s: piece %d %s %s %d", g_bpaint == 5 ? "Raised" : "Lowered", k, side ? "right" : "left", vn[v], cur + d); }
    BlockSync(k); g_dirty = 1; Redraw(); }
static double VtxOut(int k, int side, int v)   /* vertex v's distance out from the road's middle line (the mesh's: C3_SectionAt) */
{   int hh = g_half && g_c.piece[k].layout == 2; C3Row r; C3_SectionAt(&g_ra, hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA, k, hh, 0, &r); return side ? r.u[9 + v] : -r.u[5 - v]; }
static void VtxOutSet(int k, int side, int v, double o)   /* vertex v (1 verge edge, 2..4 P0..P2) out to o - between its neighbours (50 apart); TerrRec(k) first */
{   int hh = g_half && g_c.piece[k].layout == 2, d; RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; double lo, hi = 1e9;
    if (v >= 2 && !EnsureTerrain(k, side)) return;
    lo = VtxOut(k, side, v - 1) + (v == 1 ? 0 : 50);
    if (v < 4 && C3_SideKind(&g_ra, s, k, hh, side) == SEC_PROFILE) hi = VtxOut(k, side, v + 1) - 50;   /* (a street's ground follows its verge) */
    if (o < lo) o = lo; if (o > hi) o = hi;
    d = (int)floor(o - VtxOut(k, side, v) + 0.5); if (!d) return;
    if (v == 1) { s->shoulderW[side] += d; if (s->shoulderW[side] < 0) s->shoulderW[side] = 0; Derive(s, side ? 0x13c : 0x138); }   /* (the verge: outer = lane edge -+ shoulder) */
    else s->profile[((v - 2) * 2 + side) * 2] += side ? d : -d;
    if (g_c.piece[k].layout != 2) g_c.piece[k].halfB = g_c.piece[k].halfA; }
/* lanes by the road's edge (user, 2026-11-18: "how do add more lanes to the road" - "yes lets do it"): Drag edges on the road's edge moves it in whole lanes
   (250 units, RoadSection.laneR / laneL 24.8); everything beyond it on that side - the curb, verge, terrain points, walls, the roadside objects - moves out
   with it; the run (the edge's pieces, or with Shift the chosen pieces) gets the new count, LN_TAPER pieces either side ease to it (a lane added / dropped
   as the City's own widening does it) */
enum { LN_TAPER = 4 };
static int g_lnA, g_lnB, g_lnN, g_lnDone, *g_lnOrig;   /* (the run a .. b, its lanes before - from a - LN_TAPER - and the lanes added so far) */
static void LaneSetMin(int k, int side, int lanes, int lo);
static void LaneSet(int k, int side, int lanes) { LaneSetMin(k, side, lanes, 0x100); }   /* piece k's lanes on that side (24.8, 1 .. 4 lanes), the things beyond its edge moved with it - TerrRec(k) first */
static void LaneSetMin(int k, int side, int lanes, int lo)   /* (lo: the fewest - 0: none on that side of the centre line, as the course's own road) */
{   int hh = g_half && g_c.piece[k].layout == 2, i, old, dE; RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; int *ln = side ? &s->laneR : &s->laneL;
    if (lanes < lo) lanes = lo; if (lanes > 0x400) lanes = 0x400;
    if (*ln == lanes) return;
    old = side ? s->laneEdgeR : s->laneEdgeL;
    *ln = lanes; Derive(s, side ? 0x2c : 0x30);
    dE = (side ? s->laneEdgeR : s->laneEdgeL) - old;
    if (dE) {
        if (s->kind == SEC_PROFILE) for (i = 0; i < 3; i++) s->profile[(i * 2 + side) * 2] += dE;   /* (the terrain points: lateral, from the middle line) */
        if (s->kind >= SEC_WALL1 && s->kind <= SEC_WALL_SPLIT) { s->wall[side * 3] += dE; s->wall[side * 3 + 1] += dE; }
        for (i = 0; i < s->spriteN && i < 2; i++) if ((s->sprite[i].x > 0) == (side != 0)) s->sprite[i].x += dE;
        for (i = 0; i < s->rowN && i < 8; i++) if ((s->rowX[i] > 0) == (side != 0)) s->rowX[i] += dE; }
    if (g_c.piece[k].layout != 2) g_c.piece[k].halfB = g_c.piece[k].halfA; }
static int LaneBegin(int lo, int hi, int side)   /* a lane drag on pieces lo .. hi: their lanes (and the tapers') as they are */
{   int kk, i, hh;
    g_lnA = lo; g_lnB = hi; g_lnN = hi - lo + 1 + 2 * LN_TAPER; g_lnDone = 0; free(g_lnOrig); g_lnOrig = (int *)malloc(sizeof(int) * g_lnN);
    if (!g_lnOrig) return 0;
    for (kk = lo - LN_TAPER, i = 0; kk <= hi + LN_TAPER; kk++, i++) { const RoadSection *s;
        if (kk < 0 || kk >= g_c.n) { g_lnOrig[i] = -1; continue; }
        hh = g_half && g_c.piece[kk].layout == 2; s = hh ? &g_c.piece[kk].halfB : &g_c.piece[kk].halfA; g_lnOrig[i] = side ? s->laneR : s->laneL; }
    g_wdSide = side; return 1; }
static void LaneDrag(int nl)   /* the run at its lanes before + nl lanes (the taper eased) */
{   int k, i;
    if (nl == g_lnDone || !g_lnOrig) return;
    for (k = g_lnA - LN_TAPER, i = 0; k <= g_lnB + LN_TAPER; k++, i++) { double d = k < g_lnA ? g_lnA - k : k > g_lnB ? k - g_lnB : 0, w = d > 0 ? 0.5 + 0.5 * cos(3.14159265 * d / (LN_TAPER + 1)) : 1;
        if (k < 0 || k >= g_c.n || g_lnOrig[i] < 0 || !TerrRec(k)) continue;
        LaneSet(k, g_wdSide, (int)floor(g_lnOrig[i] + nl * 256.0 * w + 0.5)); BlockSync(k); }
    g_lnDone = nl; g_dirty = 1; Redraw(); }
static void WidthDrag(int x, int y)   /* Widths (g_bpaint 10; user, 2026-11-18: "shorten or lengthen cells by edge dragging"): pressed on an edge (VtxPickAt: the line from piece to
                                         piece, or one vertex) - it follows the mouse sideways, the cells either side of it narrower / wider, in 25s */
{   static const char *const wn[5] = { "", "verge edge", "P0", "P1", "P2" }; int i;   /* (road's edge: lanes - LaneDrag) */
    if (!g_open) return;
    if (!g_wdOn) { const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame; int side, v, k = VtxPickAt(x, y, &side, &v); float ax, ay, bx, by;
        if (k < 0) return;
        if (v < 1) v = -1;   /* (the road's edge - the curb's top is on the same line: lanes) */
        if (!VtxScreenDu(F, k, side, v, 0, &ax, &ay) || !VtxScreenDu(F, k, side, v, side ? 100 : -100, &bx, &by)) return;
        if (g_vpSeg >= 0) { g_wdK[0] = g_vpSeg; g_wdK[1] = g_vpSeg + 1; g_wdN = 2; } else { g_wdK[0] = k; g_wdN = 1; }
        if (v < 0) { int hh = g_half && g_c.piece[k].layout == 2, kk, i, lo = g_wdK[0], hi = g_wdK[g_wdN - 1];
            if (GetKeyState(VK_SHIFT) < 0 && g_nsel > 0) { lo = hi = g_sel[0]; for (i = 1; i < g_nsel; i++) { if (g_sel[i] < lo) lo = g_sel[i]; if (g_sel[i] > hi) hi = g_sel[i]; } }   /* (Shift: the chosen pieces) */
            (void)hh; (void)kk; if (!LaneBegin(lo, hi, side)) return;
            g_wdSide = side; g_wdV = v; g_wdX0 = x; g_wdY0 = y; g_wdDx = (bx - ax) / 100.0; g_wdDy = (by - ay) / 100.0; g_wdOn = 1;
            Status("Lanes: pieces %d..%d %s - drag out to add lanes, in to take them away (250 a lane; %d pieces either side ease to it)", lo, hi, side ? "right" : "left", LN_TAPER); return; }
        for (i = 0; i < g_wdN; i++) g_wdO0[i] = VtxOut(g_wdK[i], side, v);
        g_wdSide = side; g_wdV = v; g_wdX0 = x; g_wdY0 = y; g_wdDx = (bx - ax) / 100.0; g_wdDy = (by - ay) / 100.0; g_wdOn = 1;
        Status("Widths: piece %d%s %s %s - drag sideways", g_wdK[0], g_wdN == 2 ? " + the next" : "", side ? "right" : "left", wn[v]); return; }
    {   double l2 = g_wdDx * g_wdDx + g_wdDy * g_wdDy, du = l2 > 1e-6 ? ((x - g_wdX0) * g_wdDx + (y - g_wdY0) * g_wdDy) / l2 : 0;   /* (units outward: the mouse along the edge's outward on the screen) */
        if (g_wdV < 0) { int nl = (int)floor(du / 250.0 + 0.5), o = g_lnOrig ? g_lnOrig[LN_TAPER] : 0x200;   /* (whole lanes) */
            if (o + nl * 256 > 0x400) nl = (0x400 - o) / 256; if (o + nl * 256 < 0x100) nl = -((o - 0x100) / 256);
            LaneDrag(nl);
            Status("Lanes: pieces %d..%d %s: %+d lane%s (now %.4g) - let go to keep it", g_lnA, g_lnB, g_wdSide ? "right" : "left", nl, nl == 1 || nl == -1 ? "" : "s", (o + nl * 256) / 256.0); return; }
        du = floor(du / 25.0 + 0.5) * 25.0;   /* (in 25s) */
        for (i = 0; i < g_wdN; i++) { if (!TerrRec(g_wdK[i])) return; VtxOutSet(g_wdK[i], g_wdSide, g_wdV, g_wdO0[i] + du); BlockSync(g_wdK[i]); }
        g_dirty = 1; Redraw();
        Status("Widths: piece %d %s %s at %.0f out (%+.0f) - let go to keep it", g_wdK[0], g_wdSide ? "right" : "left", wn[g_wdV], VtxOut(g_wdK[0], g_wdSide, g_wdV), VtxOut(g_wdK[0], g_wdSide, g_wdV) - g_wdO0[0]); } }
static void TerrPaintAt(int k, int part, int band)   /* the toolbar onto piece k: part 1 left / 2 right of the road (0 the road), band 0..2 (-1 not known) */
{   int hh, sides, s, b, i;
    if (g_bpaint >= 5) { HeightAt(k, part, band >= 0 ? band + 1 : -1); return; }   /* (the game renderer's click: its band) */
    if (g_bpaint == 4) { PicPaintAt(k, part, band >= 0 ? band + 1 : -1); return; }   /* (the game renderer's click: its band, if any) */
    if (g_bpaint) { BlockPaintAt(k, part, band); return; }
    if (!g_open || !g_tsOn || k < 0 || k >= g_c.n || !g_ra.ext || k >= g_ra.next) return;
    sides = g_tSd ? g_tSd : part == 1 ? 1 : part == 2 ? 2 : 0;
    if (!sides) { Status("Terrain: click beside the road (or choose Left / Right / Both)"); return; }
    if (C3_SideKind(&g_ra, Sec(k, g_half), k, g_half && g_c.piece[k].layout == 2, 0) != SEC_PROFILE && C3_SideKind(&g_ra, Sec(k, g_half), k, g_half && g_c.piece[k].layout == 2, 1) != SEC_PROFILE) { Status("Terrain: piece %d is %s, not terrain - set its kind to 4 (terrain) first", k, KindName(Sec(k, g_half)->kind)); return; }
    hh = g_half && g_c.piece[k].layout == 2;
    if (g_tMd == 0) { int lo, hi;
        if (g_tBd == 0) { if (band < 0) { Status("Terrain: click on a band (or choose P0 / P1 / P2 / All)"); return; } lo = hi = band; } else if (g_tBd == 4) { lo = 0; hi = 2; } else lo = hi = g_tBd - 1;
        if (!TerrRec(k)) return;
        for (s = 0; s < 2; s++) if (sides & (1 << s)) for (b = lo; b <= hi; b++) { g_ra.ext[k].band[hh][s][b] = (unsigned short)g_tVal; g_ra.ext[k].bandSet[hh][s][b] = (unsigned short)(g_tVal >> 16); } }
    else { RrcExtra *x = &g_ra.ext[k]; unsigned f = x->forest[hh] & 0x3f, pts = 0, sz = (unsigned)SendMessageA(g_tSize, TBM_GETPOS, 0, 0); int n = 0, cnt = ListView_GetItemCount(g_tTrees); unsigned char cd[4];
        for (i = 0; i < 3; i++) if (SendMessageA(g_tPt[i], BM_GETCHECK, 0, 0) == BST_CHECKED) pts |= 1u << i;
        for (s = 0; s < 2; s++) if (sides & (1 << s)) { f &= ~(7u << (s * 3)); f |= pts << (s * 3); }
        memset(cd, 0xff, 4);
        for (i = 0; i < cnt && n < 4; i++) if (ListView_GetItemState(g_tTrees, i, LVIS_SELECTED)) { LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = i; ListView_GetItem(g_tTrees, &it); cd[n++] = (unsigned char)it.lParam; }
        if (f && !n) { Status("Forest: choose the trees first (up to 4 in the list - Ctrl+click for several)"); return; }
        if (!TerrRec(k)) return;
        memcpy(x->forestCode[hh], cd, 4);
        x->forest[hh] = f ? f | (sz & 0xff) << 8 | ((unsigned)(k * 37) & 0xff) << 16 : 0;
        if (!f) RowRestore(k, hh); else ForestFill(k); }
    g_dirty = 1; Redraw(); }
static void TerrEnd(void)   /* the stroke: one undo step */
{   Undo *u; int i;
    if (!g_tsOn) return;
    if (g_bpaint == 7 && g_lvlOn) { g_lvlOn = 0; LevelApply(); }   /* (Level: let go) */
    g_wdOn = 0;   /* (Widths: let go) */
    g_tsOn = 0;
    if (!g_tsN) return;
    u = UndoBegin(g_tsIdx, g_tsN);
    for (i = 0; i < g_tsN; i++) { u->before[i] = g_tsBefore[i]; if (u->xb) u->xb[i] = g_tsXb[i]; }
    UndoEnd(u); PropsFill(); Status("%s on %d piece%s (Ctrl+Z: undo the stroke)", g_bpaint ? (g_bpaint == 1 ? "City Side painted" : g_bpaint == 2 ? "Terrain Side painted" : g_bpaint == 3 ? "Verge painted" : g_bpaint == 4 ? "Block painted" : g_bpaint == 5 ? "Raised" : g_bpaint == 6 ? "Lowered" : g_bpaint == 7 ? "Levelled" : g_bpaint == 9 ? "Flattened" : g_bpaint == 10 ? "Widths changed" : "Noted") : g_tMd ? "Terrain: forest" : "Terrain: bands painted", g_tsN, g_tsN == 1 ? "" : "s"); g_tsN = 0; }
/* a block that does not blend into the ground beside it (user, 2026-11-19: "some textures cant be blended so i think we need to show a flag on those. footpaths
   cannot be blended" - course3d.h C3_Blend leaves out footpaths, kerbs, a bridge's deck and the pictures with a band of road painted in, C3_TexBaked): its thumbnail
   with a red corner and a white bar across it (a no-entry mark) */
static HBITMAP ThumbNoBlend(HBITMAP src)
{   static HBITMAP from[512], to[512]; static int n; BITMAPINFO bi; unsigned *d = NULL; HDC dc, sd, dd; HBITMAP b; int i, x, y;
    for (i = 0; i < n; i++) if (from[i] == src) return to[i];
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = GetDC(NULL); b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); sd = CreateCompatibleDC(dc); dd = CreateCompatibleDC(dc); ReleaseDC(NULL, dc);
    if (!b || !d) { DeleteDC(sd); DeleteDC(dd); return src; }
    SelectObject(sd, src); SelectObject(dd, b); BitBlt(dd, 0, 0, PK_TS, PK_TS, sd, 0, 0, SRCCOPY); GdiFlush(); DeleteDC(sd); DeleteDC(dd);
    for (y = 0; y < PK_TS / 3; y++) for (x = PK_TS - PK_TS / 3 + y; x < PK_TS; x++) {   /* (the top right corner: a red triangle, a white bar across it) */
        int u = x - (PK_TS - PK_TS / 3 + y), bar = abs((x - PK_TS + PK_TS / 6) + (y - PK_TS / 6)) < 2 && u > 1; (void)u;
        d[y * PK_TS + x] = bar ? 0xffffffffu : 0xffe02424u; }
    if (n < 512) { from[n] = src; to[n] = b; n++; }
    return b; }
/* a collection's badge (user, 2026-11-23: "put a tag on them that makes them a collection so we can identify them later, even give them all a little symbol"): the
   top left corner - Junction (ground_art.h C3_COLL_JUNCTION): a yellow disc, a black crossroads in it */
static int BlockColl(unsigned v)   /* the collection block value v belongs to (0 none) */
{   if (v == BLK_JUNCTION || v == BLK_KRET) return C3_COLL_JUNCTION;
    if ((v & (RRC_BAND | RRC_GEN | RRC_TEXG | RRC_CAT5)) == (RRC_BAND | RRC_GEN)) return C3_GroundColl((int)(v & 0xff));
    return C3_COLL_NONE; }
static HBITMAP ThumbColl(HBITMAP src, int coll)
{   static HBITMAP from[256], to[256]; static int n; BITMAPINFO bi; unsigned *d = NULL; HDC dc, sd, dd; HBITMAP b; int i, x, y, R = PK_TS / 6, cx = R + 1, cy = R + 1;
    if (!coll) return src;
    for (i = 0; i < n; i++) if (from[i] == src) return to[i];
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = GetDC(NULL); b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); sd = CreateCompatibleDC(dc); dd = CreateCompatibleDC(dc); ReleaseDC(NULL, dc);
    if (!b || !d) { DeleteDC(sd); DeleteDC(dd); return src; }
    SelectObject(sd, src); SelectObject(dd, b); BitBlt(dd, 0, 0, PK_TS, PK_TS, sd, 0, 0, SRCCOPY); GdiFlush(); DeleteDC(sd); DeleteDC(dd);
    for (y = cy - R - 1; y <= cy + R + 1; y++) for (x = cx - R - 1; x <= cx + R + 1; x++) { int dx = x - cx, dy = y - cy, r2 = dx * dx + dy * dy, w = R / 3 > 1 ? R / 3 : 1;
        if (x < 0 || y < 0 || x >= PK_TS || y >= PK_TS || r2 > (R + 1) * (R + 1)) continue;
        d[y * PK_TS + x] = r2 > R * R ? 0xff000000u : (abs(dx) <= w / 2 + 0 && abs(dy) < R - 1) || (abs(dy) <= w / 2 && abs(dx) < R - 1) ? 0xff101010u : 0xfff2c81eu; }   /* (a black rim, the disc, the crossroads) */
    if (n < 256) { from[n] = src; to[n] = b; n++; }
    return b; }
/* a ground that stands up as a wall on P3 (user, 2026-11-22: "some ground textures have walls if they are placed beyond p2. can you put a symbol on those in the
   brushes ... Forest is one of them"; course3d.h: FOREST and SHRUB their blocks, REDWOOD its hedge - GroundWalls): a dark square in the bottom right corner, a brick
   wall in it */
static int GroundIsWall(int i) { return i == C3_GCLIFF || i == C3_GSEACLIFF; }   /* (the Walls list's: CLIFF rises, SEA CLIFF drops into the sea - course3d.h) */
static int GroundWalls(int i) { return i == C3_GFOREST || i == C3_GSHRUB || i == C3_GSHRUBG || (i >= 0 && i < 4 && g_ra.groundHedge[i]); }
static HBITMAP ThumbWall(HBITMAP src)
{   static HBITMAP from[64], to[64]; static int n; BITMAPINFO bi; unsigned *d = NULL; HDC dc, sd, dd; HBITMAP b; int i, x, y, S = PK_TS / 3, x0 = PK_TS - S - 3, y0 = PK_TS - S - 3;
    for (i = 0; i < n; i++) if (from[i] == src) return to[i];
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = GetDC(NULL); b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); sd = CreateCompatibleDC(dc); dd = CreateCompatibleDC(dc); ReleaseDC(NULL, dc);
    if (!b || !d) { DeleteDC(sd); DeleteDC(dd); return src; }
    SelectObject(sd, src); SelectObject(dd, b); BitBlt(dd, 0, 0, PK_TS, PK_TS, sd, 0, 0, SRCCOPY); GdiFlush(); DeleteDC(sd); DeleteDC(dd);
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { int in = x >= 3 && x < S - 3 && y >= 4 && y < S - 3, bh = (S - 7) / 3 > 2 ? (S - 7) / 3 : 2, row = (y - 4) / bh, bw = bh * 2,
            mortar = (y - 4) % bh == 0 || (x - 3 + (row & 1) * bh) % bw == 0;   /* (three courses of bricks, every other one half a brick along) */
        d[(y0 + y) * PK_TS + x0 + x] = !in ? 0xff202020u : mortar ? 0xffd8d8d8u : 0xffc0602cu; }
    if (n < 64) { from[n] = src; to[n] = b; n++; }
    return b; }
/* a ground that grows sprites by itself on P0 .. P2 (user, 2026-11-22 note: "mark which ground textures have automated sprites between p0-p2 eg. tuffs or redwood
   trees"): 1 trees (REDWOOD, FOREST, SHRUB - their tree pictures, course3d.h C3_GroundTrees), 2 grass tufts (a green ground: the game's test, world3d.inc W3IsGreen
   on the picture's average), 3 dry scrub and rocks (dirt: course3d.h C3_TexDirt, C3_DirtRocks); 0 none.  t the picture, g its place among the extra grounds (-1 none) */
static int GroundSprites(int t, int g)
{   static unsigned char kind[8192]; RxTex *x; unsigned *px; double r = 0, gg = 0, b = 0; int i, n = 0, ri, gi, bi;
    if (g >= 0 && g < 16 && g_ra.groundTree[g]) return 1;
    if (t < 0 || t >= g_ra.ntex || t >= 8192) return 0;
    if (kind[t]) return kind[t] - 1;
    kind[t] = 1;
    if (C3_TexDirt(&g_ra, t)) { kind[t] = 4; return 3; }
    if (C3_TexMowed(&g_ra, t)) return 0;   /* (mowed grass: no tufts) */
    x = &g_ra.tex[t];
    if (!(px = RX_Rgba(&g_ra, x))) return 0;
    for (i = 0; i < x->w * x->h; i += 3) if (px[i] >> 24) { r += px[i] & 255; gg += (px[i] >> 8) & 255; b += (px[i] >> 16) & 255; n++; }
    free(px);
    if (!n) return 0;
    ri = (int)(r / n); gi = (int)(gg / n); bi = (int)(b / n);
    if (gi > 40 && gi >= ri * 0.93 && gi > bi * 1.15) kind[t] = 3;   /* (as world3d.inc W3IsGreen) */
    return kind[t] - 1; }
static HBITMAP ThumbSprite(HBITMAP src, int kind)   /* GroundSprites' mark: a dark square in the bottom left corner - a fir (trees), green blades (tufts), tan scrub and a pebble (dirt) */
{   static HBITMAP from[512], to[512]; static int n, ks[512]; BITMAPINFO bi; unsigned *d = NULL; HDC dc, sd, dd; HBITMAP b; int i, x, y, S = PK_TS / 3, x0 = 3, y0 = PK_TS - S - 3;
    if (!kind) return src;
    for (i = 0; i < n; i++) if (from[i] == src && ks[i] == kind) return to[i];
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = GetDC(NULL); b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); sd = CreateCompatibleDC(dc); dd = CreateCompatibleDC(dc); ReleaseDC(NULL, dc);
    if (!b || !d) { DeleteDC(sd); DeleteDC(dd); return src; }
    SelectObject(sd, src); SelectObject(dd, b); BitBlt(dd, 0, 0, PK_TS, PK_TS, sd, 0, 0, SRCCOPY); GdiFlush(); DeleteDC(sd); DeleteDC(dd);
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { unsigned c = 0xff202020u; double fx = (x + 0.5) / S, fy = (y + 0.5) / S;   /* (BGRA) */
        if (kind == 1) { if (fy > 0.12 && fy < 0.78 && fabs(fx - 0.5) < (fy - 0.12) * 0.55) c = 0xff3cb450u; else if (fy >= 0.78 && fy < 0.9 && fabs(fx - 0.5) < 0.07) c = 0xff3c6496u; }   /* (a fir) */
        else { int q; for (q = 0; q < 3; q++) { double bx = 0.25 + 0.25 * q, lean = (q - 1) * 0.18, t = (0.88 - fy) / 0.62;   /* (three blades, leaning out) */
                if (t >= 0 && t <= 1 && fabs(fx - (bx + lean * t)) < 0.06 * (1 - t) + 0.015) c = kind == 2 ? 0xff40d060u : 0xff6eb4d2u; }
            if (kind == 3 && (fx - 0.75) * (fx - 0.75) + (fy - 0.8) * (fy - 0.8) < 0.012) c = 0xffa0a0a0u; }   /* (a pebble) */
        if (x < 2 || y < 2 || x >= S - 2 || y >= S - 2) c = 0xff202020u;
        d[(y0 + y) * PK_TS + x0 + x] = c; }
    if (n < 512) { from[n] = src; ks[n] = kind; to[n] = b; n++; }
    return b; }
/* a footpath picture's raised / flush mark (user, 2026-11-19: "some symbol on the texture to denote raised or not and that should be visible on the 3d part too"): a dark
   square in the bottom left corner with a step (raised, amber) or a flat bar (flush, cyan) - FpMarks draws the same in the 3D view */
static HBITMAP ThumbFp(HBITMAP src, int raised)
{   static HBITMAP from[512], to[512]; static int n, rs[512]; BITMAPINFO bi; unsigned *d = NULL; HDC dc, sd, dd; HBITMAP b; int i, x, y, S = PK_TS / 3, x0 = 3, y0 = PK_TS - S - 3;
    for (i = 0; i < n; i++) if (from[i] == src && rs[i] == raised) return to[i];
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = GetDC(NULL); b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); sd = CreateCompatibleDC(dc); dd = CreateCompatibleDC(dc); ReleaseDC(NULL, dc);
    if (!b || !d) { DeleteDC(sd); DeleteDC(dd); return src; }
    SelectObject(sd, src); SelectObject(dd, b); BitBlt(dd, 0, 0, PK_TS, PK_TS, sd, 0, 0, SRCCOPY); GdiFlush(); DeleteDC(sd); DeleteDC(dd);
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { int on, t = S / 7 > 2 ? S / 7 : 2, lo = S * 2 / 3, hi = S / 3, mid = S / 2;
        if (raised) on = x >= 3 && x < S - 3 && ((x < mid && abs(y - lo) < t / 2 + 1) || (x >= mid && abs(y - hi) < t / 2 + 1) || (abs(x - mid) < t / 2 + 1 && y >= hi && y <= lo));
        else on = x >= 3 && x < S - 3 && abs(y - S / 2) < t / 2 + 1;
        d[(y0 + y) * PK_TS + x0 + x] = on ? (raised ? 0xffffb020u : 0xff40e0ffu) : 0xff202020u; }
    if (n < 512) { from[n] = src; rs[n] = raised; to[n] = b; n++; }
    return b; }
static HBITMAP ThumbEdge(int gut, int st)   /* a curb (gut 0) / gutter (1) style's thumbnail: its cross-section - the road grey on the left, the curb and footpath light, as
                                              course3d.h C3_EdgeStyle draws them in T3D */
{   static HBITMAP tb[2][5]; BITMAPINFO bi; unsigned *d = NULL; HDC dc; int x, y; static const double km[5] = { 1, 0.5, 2, 1, 0 };
    if (tb[gut][st]) return tb[gut][st];
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = GetDC(NULL); tb[gut][st] = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); ReleaseDC(NULL, dc); if (!d) return tb[gut][st];
    for (y = 0; y < PK_TS; y++) for (x = 0; x < PK_TS; x++) {
        double fx = (double)x / PK_TS, base = 0.62, none = gut && st == 3, kerb = gut ? 1 : km[st], top = base - 0.22 * kerb, edge = 0.55, roll = !gut && st == 3 ? 0.12 : 0, gw = gut ? (st == 1 ? 0.3 : st == 2 ? 0.2 : 0.15) : 0.15, gd = gut ? (st == 2 ? 0.12 : 0.04) : 0.04, g;
        if (none) gw = 0.001, gd = 0;   /* ("gutter: none") */
        g = fx < edge - gw ? base : fx < edge ? base + gd * (fx - (edge - gw)) / gw : fx < edge + roll ? base - (base - top) * (fx - edge) / (roll > 0 ? roll : 1) : top;   /* (the surface's height) */
        d[y * PK_TS + x] = (double)y / PK_TS < g ? 0xff9fc6e8u : fx < edge ? 0xff505056u : 0xffb8b8b0u; }   /* (sky, road, curb / footpath) */
    return tb[gut][st]; }
static HBITMAP ThumbCover(int tx)   /* texture tx's thumbnail filled (ThumbMakeEx), kept */
{   static HBITMAP cov[8192]; static const void *covOf; int i;
    if (covOf != g_ra.file) { for (i = 0; i < 8192; i++) if (cov[i]) { DeleteObject(cov[i]); cov[i] = NULL; } covOf = g_ra.file; }
    return tx < 0 || tx >= 8192 ? Thumb(tx) : cov[tx] ? cov[tx] : (cov[tx] = ThumbMakeEx(tx, 1)); }
/* a road surface's thumbnail (user, 2026-11-19: "PLAIN, WHITE, YELLOW ... the thumbnail looks the exact same"): its picture as two lanes side by side - the line
   on each lane's left edge (C3_Lanes) shown: each column of the thumbnail takes the source column that stands out most from the lane's mean (a thin line kept) */
static HBITMAP ThumbRoad(int tx)
{   static HBITMAP rb[8192]; static const void *rbOf; BITMAPINFO bi; unsigned *d = NULL, *px = NULL; HBITMAP b; int w = 0, h = 0, x, y, i, half = PK_TS / 2; HDC dc;
    if (rbOf != g_ra.file) { for (i = 0; i < 8192; i++) if (rb[i]) { DeleteObject(rb[i]); rb[i] = NULL; } rbOf = g_ra.file; }
    if (tx < 0 || tx >= g_ra.ntex) return Thumb(tx);
    if (rb[tx]) return rb[tx];
    px = HdPicture(&g_ra.tex[tx], &w, &h); if (!px) { px = RX_Rgba(&g_ra, &g_ra.tex[tx]); w = g_ra.tex[tx].w; h = g_ra.tex[tx].h; }
    if (!px || w < 2 || h < 1) { free(px); return Thumb(tx); }
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = PK_TS; bi.bmiHeader.biHeight = -PK_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = GetDC(NULL); b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&d, NULL, 0); ReleaseDC(NULL, dc); if (!b || !d) { free(px); return b; }
    {   double mean = 0; int *pick = (int *)malloc(sizeof(int) * half), cnt = 0;
        for (x = 0; x < w; x++) { unsigned c = px[(h / 2) * w + x]; mean += (c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255); cnt++; } mean /= cnt;
        for (x = 0; pick && x < half; x++) { int a = x * w / half, z = (x + 1) * w / half, best = a, sx; double bd = -1; if (z <= a) z = a + 1;
            for (sx = a; sx < z && sx < w; sx++) { double v = 0; int yy; for (yy = 0; yy < h; yy += h / 8 > 0 ? h / 8 : 1) { unsigned c = px[yy * w + sx]; v += fabs((c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255) - mean); }
                if (v > bd) { bd = v; best = sx; } }
            pick[x] = best; }
        for (y = 0; y < PK_TS; y++) for (x = 0; x < PK_TS; x++) { int sx = pick ? pick[x % half] : (x % half) * w / half, sy = y * h / PK_TS; unsigned c = px[sy * w + sx];
            d[y * PK_TS + x] = 0xff000000u | ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff); }
        free(pick); }
    free(px); return rb[tx] = b; }
static const char *RoadName(unsigned val, int tx)   /* a road surface's name in the lists (RoadList): what it is, not its file's name */
{   static char t[40]; int gi = (int)((val >> 2) & 63);
    if ((val & (RRC_BAND | RRC_GEN | RRC_TEXG)) == (RRC_BAND | RRC_GEN)) { sprintf(t, "%.8s", g_ra.tex[tx].name); return t; }
    switch (gi) { case 17: return "no line"; case 18: return "white line"; case 19: return "yellow line"; case 5: return "cross street";
        case 13: return "start grid"; case 14: return "start grid 2"; case 15: return "start grid 3"; case 9: return "finish line"; case 10: return "crosswalk";
        case 7: return "side lane"; case 8: return "side lane 2"; }
    sprintf(t, "%.8s", g_ra.tex[tx].name); return t; }
/* a ground / footpath / curb picture's name in the lists (user, 2026-11-19: "label the footpaths please and the curbs with what they are"): the footpath / kerb
   pictures (category 5, RRC_CAT5) "verge: NAME" - "curb: NAME" in the curb's lists (curb) - the ground's their file's name */
static void PicName(char *lb, unsigned val, int tx, int curb)
{   if (val & RRC_CAT5) sprintf(lb, "%s: %.8s", curb ? "curb" : "verge", g_ra.tex[tx].name); else sprintf(lb, "%.8s", g_ra.tex[tx].name); }
static int ThumbSmall(HIMAGELIST il, HBITMAP tb)   /* thumbnail tb (PK_TS) into il at the palette's size */
{   HBITMAP sb; HDC d1 = CreateCompatibleDC(NULL), d2 = CreateCompatibleDC(NULL), sc = GetDC(NULL); int r;
    sb = CreateCompatibleBitmap(sc, PAL_TS, PAL_TS); ReleaseDC(NULL, sc);
    SelectObject(d1, tb); SelectObject(d2, sb); SetStretchBltMode(d2, HALFTONE); StretchBlt(d2, 0, 0, PAL_TS, PAL_TS, d1, 0, 0, PK_TS, PK_TS, SRCCOPY); DeleteDC(d1); DeleteDC(d2);
    r = ImageList_Add(il, sb, NULL); DeleteObject(sb); return r; }
static int TerrThumb(HIMAGELIST il, int tx)   /* texture tx's thumbnail, the palette's size (filled: ThumbMakeEx) */
{   HBITMAP tb, sb;
    tb = ThumbCover(tx); HDC d1 = CreateCompatibleDC(NULL), d2 = CreateCompatibleDC(NULL), sc = GetDC(NULL); int r;
    sb = CreateCompatibleBitmap(sc, PAL_TS, PAL_TS); ReleaseDC(NULL, sc);
    SelectObject(d1, tb); SelectObject(d2, sb); SetStretchBltMode(d2, HALFTONE); StretchBlt(d2, 0, 0, PAL_TS, PAL_TS, d1, 0, 0, PK_TS, PK_TS, SRCCOPY); DeleteDC(d1); DeleteDC(d2);
    r = ImageList_Add(il, sb, NULL); DeleteObject(sb); return r; }
static void TerrItem(HWND lv, HIMAGELIST il, int *n, const char *lb, int tx, LPARAM v)
{   LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; it.iItem = (*n)++; it.pszText = (char *)lb; it.lParam = v; it.iImage = TerrThumb(il, tx); ListView_InsertItem(lv, &it); }
static int PicList(int k, int h, int pref5, unsigned *val, int *tex, int *where, int max)   /* every ground (category 1) and footpath / kerb (5: RRC_CAT5) picture of the
                                                                                 course, one of each name: val = RRC_BAND value | its set's id << 16, tex its texture,
                                                                                 where it goes (bits: 1 a curb, 2..6 the ground cells - by the rows it is found in: a ground
                                                                                 group's row b is band b's picture, C3_ProfileTex - row 0 also the road side, row 2
                                                                                 past P2; category 5 rows 0 / 2 a path's top: the road side, 1 / 3 a kerb's face: the
                                                                                 road edge) - those of the sets loaded at piece k (-1: none first) first, the footpath /
                                                                                 kerb ones first if pref5; their number */
{   static const int rowWhere[2][4] = { { 0x0c, 0x10, 0x60, 0 }, { 0x04, 0x02, 0x04, 0x02 } }; int pass, i, n = 0;
    for (pass = 0; pass < 4; pass++) { int cat = (pass < 2) != (pref5 != 0) ? 1 : 5, all = pass & 1;
        if (!all && k < 0) continue;
        for (i = 0; i < (all ? g_ra.nset : 4); i++) { RxSet *st = all ? &g_ra.set[i] : RX_SetFor(&g_ra, k, h, i); int e, row;
            if (!st || st->id > 0xffff) continue;
            for (e = 0; e < 63; e++) { unsigned code = (unsigned)((all ? 0 : i) << 6 | e);
                if (!RX_Entry(st, cat, code, NULL, 0)) continue;
                for (row = 0; row < (cat == 5 ? 4 : 3); row++) { unsigned t = RX_Lookup(st, cat, code, &row, 1); int x = t ? RX_TexIn(&g_ra, st, t) : -1, q;
                    if (x < 0) continue;
                    for (q = 0; q < n && tex[q] != x && strcmp(g_ra.tex[tex[q]].name, g_ra.tex[x].name); q++) ;   /* (one of each picture: by name, the sets share some) */
                    if (q < n) { if (where) where[q] |= rowWhere[cat == 5][row]; continue; }
                    if (n >= max) continue;
                    if (where) where[n] = rowWhere[cat == 5][row];
                    val[n] = RRC_BAND | (cat == 5 ? RRC_CAT5 : 0) | code << 2 | (unsigned)row | st->id << 16; tex[n++] = x; } } } }
    return n; }
static int FacIsCabin(unsigned v)   /* a facade value that is a forest building (course3d.h C3_CabCode): its kind (C3_NCAB the mix), else -1 */
{   return (v & (RRC_BAND | RRC_GEN)) == (RRC_BAND | RRC_GEN) && (int)(v & 0xff) >= C3_CABGEN && (int)(v & 0xff) < C3_CABGEN + C3_NCABCODE ? (int)(v & 0xff) - C3_CABGEN : -1; }
static void FacList(void)   /* every building facade of the course into g_facVal ..: the generated ones (the City's), then each sprite set's (category 1 entries whose group
                               has a facade height - RX_FacadeHeight), one of each name */
{   int i, e, q; g_nFac = 0;
    if (g_ra.ncab >= C3_NCABCODE) for (i = 0; i < C3_NCABCODE; i++) { static const int ord[C3_NCABCODE] = { C3_CAB_MIX, C3_CAB_LOG, C3_CAB_AFRAME, C3_CAB_LODGE, C3_CAB_RANGER, C3_CAB_SHED, C3_CAB_CAMP, C3_CAB_LOGPILE, C3_CAB_SAWMILL, C3_CAB_SUBURB, C3_CAB_HOUSE, C3_CAB_HOUSE2, C3_CAB_BEACHMIX, C3_CAB_BEACH, C3_CAB_SHACK }; int kd = ord[i]; g_facVal[g_nFac] = RRC_BAND | RRC_GEN | (unsigned)(C3_CABGEN + kd); g_facSet[g_nFac] = 0; g_facTex[g_nFac++] = g_ra.cab0 + C3C_NTEX + kd; }   /* (the forest buildings first, their mix
                                                                     first: user, 2026-11-26 "more types of houses/buildings ... maybe cabins?" - course3d.h C3_Cabin) */
    for (i = 0; i < g_ra.ngen && g_nFac < 512; i++) { g_facVal[g_nFac] = RRC_BAND | RRC_GEN | (unsigned)i; g_facSet[g_nFac] = 0; g_facTex[g_nFac++] = g_ra.gen0 + i; }
    if (g_ra.ngen > 0 && g_ra.tex[g_ra.gen0].shopV > 0) return;   /* (the City set, CityArt: the game draws it in place of the course's own facades - those not listed) */
    for (i = 0; i < g_ra.nset; i++) { RxSet *st = &g_ra.set[i];
        if (st->id > 0xffff) continue;
        for (e = 0; e < 63 && g_nFac < 512; e++) { const unsigned char *g = (const unsigned char *)RX_W(st, RX_Entry(st, 1, (unsigned)e, NULL, 0), 0x20); unsigned t; int x;
            if (!g || *(const unsigned *)g != 0x434c4750 || g[0x16] * 16 <= 0x10 || !(t = RX_Lookup(st, 1, (unsigned)e, NULL, 0)) || (x = RX_TexIn(&g_ra, st, t)) < 0) continue;
            for (q = 0; q < g_nFac && g_facTex[q] != x && strcmp(g_ra.tex[g_facTex[q]].name, g_ra.tex[x].name); q++) ; if (q < g_nFac) continue;
            g_facVal[g_nFac] = RRC_BAND | (unsigned)e << 2; g_facSet[g_nFac] = (unsigned short)st->id; g_facTex[g_nFac++] = x; } } }
static int RoadList(unsigned *val, int *tex, int max)   /* the track's road surfaces (the global textures, TEXG, the game lays roads with - not its sea / water: user, 2026-11-18
                                                           "why is sea or water right clickable for the road?"), one of each: RRC_TEXG values; their number */
{   static const int road[] = { 17, 18, 19, 5, 13, 14, 15, 9, 10, 7, 8 };   /* (course3d.h C3_Lanes: lanes plain / white / yellow, a cross street's, start grid, finish; C3_Roadside: crosswalk, side lanes) */
    int r, i, n = 0, q;
    for (r = 0; r < (int)(sizeof road / sizeof road[0]) && n < max; r++) { int x = g_ra.global[i = road[r]];
        if (x < 0 || x >= g_ra.ntex) continue;
        for (q = 0; q < n && tex[q] != x; q++) ; if (q < n) continue;
        val[n] = RRC_BAND | RRC_TEXG | (unsigned)i << 2; tex[n++] = x; }
    for (i = 0; i < g_ra.nroad && n < max; i++) { val[n] = RRC_BAND | RRC_GEN | (unsigned)i; tex[n++] = g_ra.road0 + i; }   /* (the extra surfaces: ground_art.h k_c3Road - COBBLE) */
    return n; }
static int GroundFill(HWND lv, HIMAGELIST *il, int k, int h, unsigned cur, int cell)   /* the pictures (PicList) into list lv for cell `cell` of piece k (the footpath / kerb ones
                                                                                         first on the road side / edge; on the road edge the gutter's switches too) - "original" 0, the
                                                                                         item of value cur chosen; their number */
{   static unsigned val[4096]; static int tex[4096]; int i, m, n = 0, sel = 0; char lb[40];
    ListView_DeleteAllItems(lv); if (*il) ImageList_Destroy(*il);
    *il = ImageList_Create(PAL_TS, PAL_TS, ILC_COLOR32, 64, 64); ListView_SetImageList(lv, *il, LVSIL_NORMAL); ListView_SetIconSpacing(lv, PAL_TS + 30, PAL_TS + 40);   /* (after the image list: it resets them; two lines of name) */
    TerrItem(lv, *il, &n, "original", -1, 0);   /* (any row of any ground group: course3d.h C3_ProfileTex reads row band of the side texture's) */
    if (cell == 6) { m = RoadList(val, tex, 64);   /* (the road: its surfaces) */
        for (i = 0; i < m; i++) { if (val[i] == cur) sel = n; sprintf(lb, "%.30s", RoadName(val[i], tex[i])); TerrItem(lv, *il, &n, lb, tex[i], (LPARAM)val[i]); }
        ListView_SetItemState(lv, sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); ListView_EnsureVisible(lv, sel, FALSE); return n; }
    if (cell != 5) for (i = 0; i < g_ra.nground; i++) if (cell == 0 || !C3_GroundIsPath(i)) { unsigned gv = RRC_BAND | RRC_GEN | (unsigned)i; if (gv == cur) sel = n; TerrItem(lv, *il, &n, C3_GroundLabel(i), g_ra.ground0 + i, (LPARAM)gv); }   /* (REDWOOD ...) */
    if (cell == 5) { static const char *const gl[3] = { "gutter on", "gutter off", "gutter as it was" }; static const int gs[3] = { 0, 3, -1 };   /* (their thumbnails: the cross-sections, as the blocks') */
        for (i = 0; i < 3; i++) { LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; it.iItem = n++; it.pszText = (char *)gl[i]; it.lParam = i + 1;
            it.iImage = ThumbSmall(*il, gs[i] >= 0 ? ThumbEdge(1, gs[i]) : Thumb(-1)); ListView_InsertItem(lv, &it); } }   /* (RrcExtra.gutter: BandApply) */
    {   static int wh[4096]; m = PicList(k, h, cell == 0 || cell == 5, val, tex, wh, 4096);   /* (the curb: its faces; the ground cells: the ground and footpath pictures - */
        for (i = 0; i < m; i++) if (cell == 5 ? !(wh[i] & 0x02) : !(wh[i] & 0x7c) || (cell != 0 && (val[i] & RRC_CAT5))) val[i] = 0; }   /* (footpath pictures: the footpath only) */                            /*  as the Curbs / Ground blocks) */
    for (i = 0; i < m; i++) { if (!val[i]) continue; if (val[i] == cur) sel = n; PicName(lb, val[i], tex[i], cell == 5); TerrItem(lv, *il, &n, lb, tex[i], (LPARAM)val[i]); }
    ListView_Arrange(lv, LVA_DEFAULT); ListView_SetItemState(lv, sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); ListView_EnsureVisible(lv, sel, FALSE);
    return n; }
/* right-click a terrain band in the 3D view (user, 2026-11-17: "when i right click terrain on p0, p1, p2 give me options to customise it by showing me a list of
   textures"): a window by the mouse with the ground pictures the sprite sets there offer - a click paints that band of that piece (one undo step each), the
   window stays for another try; Esc / a click elsewhere closes it */
static HWND g_bandWin, g_bandList, g_hwChk, g_hwBar, g_hwLab, g_bandInfo; static int g_hwOn; static HIMAGELIST g_bandImg;   /* (g_hw*: a hole's properties - its water) */ static int g_bmK = -1, g_bmH, g_bmSide, g_bmBand;   /* (g_bmBand: the cell, CellPickAt) */
static unsigned short *CellVal(RrcExtra *x, int hh, int side, int c, unsigned short **set)   /* where cell c's picture is kept (RrcExtra band / cell / edge) and its set */
{   static unsigned short none;
    if (c == 6) { none = 0; *set = &none; return &x->road[hh][side]; }   /* (the road: TEXG, no set) */
    if (c == 5) { *set = &x->edgeSet[hh][side]; return &x->edge[hh][side]; }
    if (c >= 1 && c <= 3) { *set = &x->bandSet[hh][side][c - 1]; return &x->band[hh][side][c - 1]; }
    *set = &x->cellSet[hh][side][c ? 1 : 0]; return &x->cell[hh][side][c ? 1 : 0]; }
static const char *const g_cellName[7] = { "verge", "P0", "P1", "P2", "P3", "curb", "road" };   /* (P3: past P2 - user, 2026-11-22 "anything beyond P2 can we name P3") */
static void BandApply(int i);
/* a hole's properties (user, 2026-11-19: "that height should be controllable when i right click on the hole ... show the properties too ... water height and if water is
   enabled or disabled"): RrcExtra.holeWater of the run of pieces with holes on that side round the one right-clicked - one undo step; T3D: course3d.h C3_HoleWater */
static void HoleWaterLabel(void)
{   char t[96]; int d = (int)SendMessageA(g_hwBar, TBM_GETPOS, 0, 0) * 100;
    sprintf(t, "Water in the hole - its level %d below the ground (the floor: 2000)", d); SetWindowTextA(g_hwChk, t); }
static void HoleWaterSet(void)
{   int on = SendMessageA(g_hwChk, BM_GETCHECK, 0, 0) == BST_CHECKED, d = (int)SendMessageA(g_hwBar, TBM_GETPOS, 0, 0) * 100, lo = g_bmK, hi = g_bmK, k, n = 0;
    short v = (short)(on ? (d == C3_HOLEWD ? 0 : d) : -1);
#define HW_HOLE(kk) ((kk) >= 0 && (kk) < g_c.n && (kk) < g_ra.next && C3_SideCells(&g_ra, g_bmH ? &g_c.piece[kk].halfB : &g_c.piece[kk].halfA, kk, g_bmH, g_bmSide, C3_GHOLE) | C3_SideCells(&g_ra, g_bmH ? &g_c.piece[kk].halfB : &g_c.piece[kk].halfA, kk, g_bmH, g_bmSide, C3_GDHOLE))
    if (g_bmK < 0 || !g_ra.ext || !HW_HOLE(g_bmK)) return;
    while (HW_HOLE(lo - 1)) lo--;
    while (HW_HOLE(hi + 1)) hi++;
#undef HW_HOLE
    TerrBegin(); for (k = lo; k <= hi; k++) if (g_ra.ext[k].holeWater[g_bmH][g_bmSide] != v && TerrRec(k)) { g_ra.ext[k].holeWater[g_bmH][g_bmSide] = v; n++; } TerrEnd();
    if (n) { g_dirty = 1; Redraw(); }
    Status("Hole on pieces %d..%d %s: %s (T3D shows it; Ctrl+Z: undo)", lo, hi, g_bmSide ? "right" : "left", on ? "water at the level chosen" : "no water"); }
static void BandLayout(void)   /* the cell's properties on top, the list under them, the hole's water at the bottom when the cell is a hole */
{   RECT rc, tr; int pr = g_hwOn ? 64 : 0, ih; char t[512]; HDC dc; GetClientRect(g_bandWin, &rc);
    GetWindowTextA(g_bandInfo, t, sizeof t); dc = GetDC(g_bandInfo); SelectObject(dc, g_font); SetRect(&tr, 0, 0, rc.right - 12, 0);   /* (the properties' height: all their lines) */
    DrawTextA(dc, t, -1, &tr, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); ReleaseDC(g_bandInfo, dc); ih = tr.bottom + 12;
    MoveWindow(g_bandInfo, 6, 4, rc.right - 12, ih - 6, TRUE);
    MoveWindow(g_bandList, 0, ih, rc.right, rc.bottom - pr - ih, TRUE);
    ShowWindow(g_hwChk, g_hwOn ? SW_SHOW : SW_HIDE); ShowWindow(g_hwBar, g_hwOn ? SW_SHOW : SW_HIDE);
    if (g_hwOn) { MoveWindow(g_hwChk, 8, rc.bottom - 60, rc.right - 16, 22, TRUE); MoveWindow(g_hwBar, 8, rc.bottom - 34, rc.right - 16, 28, TRUE); } }
static LRESULT CALLBACK BandWinProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_SIZE: if (g_bandList) BandLayout(); return 0;
    case WM_COMMAND: if ((HWND)lp == g_hwChk && HIWORD(wp) == BN_CLICKED) { HoleWaterSet(); return 0; } break;
    case WM_HSCROLL: if ((HWND)lp == g_hwBar) { HoleWaterLabel(); if (LOWORD(wp) != TB_THUMBTRACK) HoleWaterSet(); return 0; } break;
    case WM_ACTIVATE: if (LOWORD(wp) == WA_INACTIVE) ShowWindow(w, SW_HIDE); return 0;
    case WM_CLOSE: ShowWindow(w, SW_HIDE); return 0;
    case WM_NOTIFY: { NMHDR *n = (NMHDR *)lp;
        if (n->hwndFrom == g_bandList && n->code == LVN_KEYDOWN && ((NMLVKEYDOWN *)lp)->wVKey == VK_ESCAPE) { ShowWindow(w, SW_HIDE); return 0; }
        if (n->hwndFrom == g_bandList && n->code == NM_CLICK) { BandApply(((NMITEMACTIVATE *)lp)->iItem); return 0; }
        break; } }
    return DefWindowProcA(w, m, wp, lp); }
static void BandApply(int i)   /* picture i of the list onto the band right-clicked */
{   LVITEMA it; RrcExtra *x; unsigned short *v, *vs;
    if (i < 0 || g_bmK < 0 || g_bmK >= g_c.n || !g_ra.ext || g_bmK >= g_ra.next) return;
    memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = i; ListView_GetItem(g_bandList, &it); x = &g_ra.ext[g_bmK]; v = CellVal(x, g_bmH, g_bmSide, g_bmBand, &vs);
    if (g_bmBand == 5 && it.lParam >= 1 && it.lParam <= 3) { static const unsigned char gv[4] = { 0, 1, 2, 0 }; static const char *const gn[4] = { "", "a gutter", "no gutter", "its gutter as it was" };   /* (the road edge: the gutter) */
        if ((x->gutter[g_bmH][g_bmSide] & 3) == gv[it.lParam]) return;
        TerrBegin(); if (TerrRec(g_bmK)) { unsigned char *g = &g_ra.ext[g_bmK].gutter[g_bmH][g_bmSide]; *g = (unsigned char)((*g & ~3) | gv[it.lParam]); g_dirty = 1; Redraw(); } g_tsOn = 1; TerrEnd();
        Status("Piece %d %s road edge: %s (Ctrl+Z: undo)", g_bmK, g_bmSide ? "right" : "left", gn[it.lParam]); return; }
    if (*v == (unsigned short)it.lParam && *vs == (unsigned short)((unsigned)it.lParam >> 16)) return;
    TerrBegin(); if (TerrRec(g_bmK)) { v = CellVal(&g_ra.ext[g_bmK], g_bmH, g_bmSide, g_bmBand, &vs); *v = (unsigned short)it.lParam; *vs = (unsigned short)((unsigned)it.lParam >> 16); g_dirty = 1; Redraw(); }
    g_tsOn = 1; TerrEnd();
    Status("Piece %d %s %s: %s (Ctrl+Z: undo)", g_bmK, g_bmSide ? "right" : "left", g_cellName[g_bmBand], it.lParam ? "picture painted" : "its original picture"); }
/* the right-clicked cell's properties (user, 2026-11-19: "it should also show me properties of that cell. i want to know what texture its using. eg. i need to identify side walk
   and gutter"): the picture drawn there (painted, or the course's own - its name), the side's footpath (its path / kerb pictures), the road edge's curb and gutter */
static void BandInfo(int k, int hh, int side, int cell, unsigned painted)
{   char t[512], *w = t; RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; int tex[C3_NP - 1], ti, x, sk = C3_SideKind(&g_ra, s, k, hh, side);
    static const char *const kn[8] = { "raised", "low", "high", "rolled", "flush", "raised", "raised", "raised" }, *const gn[4] = { "standard", "wide", "channel", "?" }, *const kd[6] = { "open road (street)", "walls", "walls", "tunnel", "terrain", "side structures" };
    unsigned char g = g_ra.ext[k].gutter[hh][side];
    C3_PieceTex(&g_ra, s, k, hh, tex);
    ti = cell == 5 ? (side ? 8 : 5) : cell == 4 ? (side ? 13 : 0) : cell == 0 ? (side ? 9 : 4) : cell <= 3 ? (side ? 9 + cell : 4 - cell) : -1;
    x = ti >= 0 ? tex[ti] : -1;
    w += sprintf(w, "%s side: %s.   This cell: ", side ? "Right" : "Left", sk >= 0 && sk <= 5 ? kd[sk] : "?");
    if (cell == 6) w += sprintf(w, "the road - lanes %d left, %d right", (int)s->lanesL, (int)s->lanesR);
    else w += sprintf(w, "%s (%s)", x >= 0 && x < g_ra.ntex ? g_ra.tex[x].name : "no picture", painted ? "painted" : "the course's own");
    if (C3_SideWalk(&g_ra, s, k, hh, side)) { int pw = C3_WalkTex(&g_ra, s, k, hh, side, 0), kb = C3_WalkTex(&g_ra, s, k, hh, side, 1);
        w += sprintf(w, "\nVerge: %s, its kerb %s", pw >= 0 ? g_ra.tex[pw].name : "-", kb >= 0 ? g_ra.tex[kb].name : "-"); }
    else if (sk == SEC_OPEN) w += sprintf(w, "\nVerge: the street's own (%s)", tex[side ? 9 : 4] >= 0 ? g_ra.tex[tex[side ? 9 : 4]].name : "the set's");
    else w += sprintf(w, "\nNo verge");
    w += sprintf(w, ".   Verge height: %s.   Gutter: %s", kn[(g >> 2) & 7], (g & 3) == 2 ? "none" : (g & 3) == 1 || sk == SEC_OPEN ? gn[(g >> 5) & 3] : "none (as the side has it)");
    SetWindowTextA(g_bandInfo, t); }
static void BandMenu(int x, int y)   /* the right-click at frame pixel x, y (the band there, if any) */
{   int part, band, k, hh; char t[120]; POINT p; unsigned short *v, *vs;
    k = CellPickAny(x, y, &part, &band);
    if (k < 0 || k >= g_c.n || part < 1 || band < 0 || !g_ra.ext || k >= g_ra.next) { Status("Right-click a cell of the grid beside the road (road side, P0, P1, P2, P3 - past P2) for its pictures"); return; }
    hh = g_half && g_c.piece[k].layout == 2;
    if (!g_bandWin) { WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpfnWndProc = BandWinProc; wc.lpszClassName = "CEBandWin"; RegisterClassA(&wc);
        g_bandWin = CreateWindowExA(WS_EX_TOOLWINDOW, "CEBandWin", "", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, 0, 0, 480, 420, g_main, NULL, wc.hInstance, NULL);
        g_bandList = CreateWindowA(WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_AUTOARRANGE, 0, 0, 10, 10, g_bandWin, NULL, wc.hInstance, NULL);
        SendMessageA(g_bandList, WM_SETFONT, (WPARAM)g_font, 0); ListView_SetExtendedListViewStyle(g_bandList, LVS_EX_DOUBLEBUFFER);
        g_bandInfo = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 10, 10, g_bandWin, NULL, wc.hInstance, NULL); SendMessageA(g_bandInfo, WM_SETFONT, (WPARAM)g_font, 0);
        g_hwChk = CreateWindowA("BUTTON", "", WS_CHILD | BS_AUTOCHECKBOX, 0, 0, 10, 10, g_bandWin, NULL, wc.hInstance, NULL); SendMessageA(g_hwChk, WM_SETFONT, (WPARAM)g_font, 0);
        g_hwBar = CreateWindowA(TRACKBAR_CLASSA, "", WS_CHILD | TBS_HORZ | TBS_AUTOTICKS, 0, 0, 10, 10, g_bandWin, NULL, wc.hInstance, NULL);
        SendMessageA(g_hwBar, TBM_SETRANGE, TRUE, MAKELPARAM(1, 19)); SendMessageA(g_hwBar, TBM_SETTICFREQ, 2, 0); }
    g_bmK = k; g_bmH = hh; g_bmSide = part - 1; g_bmBand = band;
    sprintf(t, "Piece %d, %s %s - click a picture to paint it", k, part == 1 ? "left" : "right", g_cellName[band]); SetWindowTextA(g_bandWin, t);
    v = CellVal(&g_ra.ext[k], hh, part - 1, band, &vs);
    BandInfo(k, hh, part - 1, band, *v);
    g_hwOn = band <= 4 && (*v == (RRC_BAND | RRC_GEN | C3_GHOLE) || *v == (RRC_BAND | RRC_GEN | C3_GDHOLE));   /* (a hole: its water - RrcExtra.holeWater) */
    if (g_hwOn) { short hw = g_ra.ext[k].holeWater[hh][part - 1]; SendMessageA(g_hwChk, BM_SETCHECK, hw < 0 ? BST_UNCHECKED : BST_CHECKED, 0);
        SendMessageA(g_hwBar, TBM_SETPOS, TRUE, (hw > 0 ? hw : (int)C3_HOLEWD) / 100); HoleWaterLabel(); }
    BandLayout();   /* (sized first: the pictures laid out across its width, not in one column) */
    GroundFill(g_bandList, &g_bandImg, k, hh, *v | (unsigned)*vs << 16, band);
    GetCursorPos(&p); SetWindowPos(g_bandWin, HWND_TOP, p.x + 8, p.y + 8, 0, 0, SWP_NOSIZE);
    {   RECT r; HMONITOR mon = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST); MONITORINFO mi; mi.cbSize = sizeof mi; GetMonitorInfoA(mon, &mi); GetWindowRect(g_bandWin, &r);   /* (on the screen) */
        if (r.right > mi.rcWork.right) OffsetRect(&r, mi.rcWork.right - r.right, 0); if (r.bottom > mi.rcWork.bottom) OffsetRect(&r, 0, mi.rcWork.bottom - r.bottom);
        SetWindowPos(g_bandWin, HWND_TOP, r.left, r.top, 0, 0, SWP_NOSIZE); }
    ShowWindow(g_bandWin, SW_SHOW); SetForegroundWindow(g_bandWin); SetFocus(g_bandList); }
static void TerrBarFill(void)   /* the palettes: what the focus piece's sprite sets offer (ground pictures / trees) */
{   int k, h, slot, n = 0, seen[512], nseen = 0;
    if (!g_terrBar || !IsWindowVisible(g_terrBar) || !g_open || g_focus < 0 || g_focus >= g_c.n) return;
    k = g_focus; h = g_half && g_c.piece[k].layout == 2;
    ShowWindow(g_tPal, g_tMd == 0 ? SW_SHOW : SW_HIDE); ShowWindow(g_tTrees, g_tMd == 1 ? SW_SHOW : SW_HIDE);
    for (slot = 0; slot < 5; slot++) ShowWindow(g_tBand[slot], g_tMd == 0 ? SW_SHOW : SW_HIDE);
    for (slot = 0; slot < 3; slot++) ShowWindow(g_tPt[slot], g_tMd == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_tSize, g_tMd == 1 ? SW_SHOW : SW_HIDE); ShowWindow(g_tSizeV, g_tMd == 1 ? SW_SHOW : SW_HIDE);
    SetWindowTextA(g_tLab[1], g_tMd == 0 ? "Band:" : "Trees at:");
    SetWindowTextA(g_tHint, g_tMd == 0 ? "Choose a picture, then click / drag over the terrain bands in the 3D view (P0 yellow, P1 orange, P2 red lines). Terrain pieces (kind 4) only; True 3D shows them."
                                      : "Choose up to 4 trees (Ctrl+click), tick the points, then click / drag beside the road in the 3D view. Untick all and paint = no forest.");
    if (g_tMd == 0 && (g_tFor[0] != k || g_tFor[1] != h)) { GroundFill(g_tPal, &g_tImg, k, h, g_tVal, 1); g_tFor[0] = k; g_tFor[1] = h; }
    if (g_tMd == 1 && (g_tForT[0] != k || g_tForT[1] != h)) {   /* (the object-row pictures that are trees / bushes: course3d.h C3_IsTree) */
        unsigned code; ListView_DeleteAllItems(g_tTrees); if (g_tImgT) ImageList_Destroy(g_tImgT);
        g_tImgT = ImageList_Create(PAL_TS, PAL_TS, ILC_COLOR32, 32, 16); ListView_SetImageList(g_tTrees, g_tImgT, LVSIL_NORMAL);
        for (code = 0; code < 255; code++) { int ax, ay, x, j; char lb[40];
            if ((code & 0x3f) == 0x3f || (x = RX_NarrTex(&g_ra, k, h, code, 0, 0, &ax, &ay)) < 0 || !C3_IsTree(&g_ra, x)) continue;
            for (j = 0; j < nseen && seen[j] != x; j++) ; if (j < nseen) continue; if (nseen < 512) seen[nseen++] = x;
            sprintf(lb, "%.8s", g_ra.tex[x].name); TerrItem(g_tTrees, g_tImgT, &n, lb, x, (LPARAM)code); }
        if (!n) SetWindowTextA(g_tHint, "No trees in the sprite sets here - another stretch of the track (or another track) has them.");
        g_tForT[0] = k; g_tForT[1] = h; } }
static void TerrBarLayout(void)
{   RECT rc; int i; GetClientRect(g_terrBar, &rc);
    MoveWindow(g_tLab[0], 6, 46, 60, 22, TRUE); MoveWindow(g_tLab[1], 6, 80, 60, 22, TRUE);
    for (i = 0; i < 2; i++) MoveWindow(g_tMode[i], 6 + i * 104, 6, 100, 28, TRUE);
    for (i = 0; i < 4; i++) MoveWindow(g_tSide[i], 70 + i * 96, 42, 92, 26, TRUE);
    for (i = 0; i < 5; i++) MoveWindow(g_tBand[i], 70 + i * 96, 76, 92, 26, TRUE);
    for (i = 0; i < 3; i++) MoveWindow(g_tPt[i], 70 + i * 60, 78, 56, 22, TRUE);
    MoveWindow(g_tSize, 260, 76, 200, 28, TRUE); MoveWindow(g_tSizeV, 466, 80, 90, 22, TRUE);
    MoveWindow(g_tHint, 6, 108, rc.right - 12, 34, TRUE);
    MoveWindow(g_tPal, 6, 146, rc.right - 12, rc.bottom - 152, TRUE); MoveWindow(g_tTrees, 6, 146, rc.right - 12, rc.bottom - 152, TRUE); }
static void TerrSizeText(void) { char t[40]; int v = (int)SendMessageA(g_tSize, TBM_GETPOS, 0, 0); sprintf(t, "size %d (%.1fx)", v, v / 8.0); SetWindowTextA(g_tSizeV, t); }   /* (x: the original's trees, 8) */
static LRESULT CALLBACK TerrBarProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_SIZE: TerrBarLayout(); return 0;
    case WM_CLOSE: ShowWindow(w, SW_HIDE); g_tpaint = 0; Status("Terrain off: clicks choose pieces again"); return 0;
    case WM_HSCROLL: if ((HWND)lp == g_tSize) TerrSizeText(); return 0;
    case WM_COMMAND: { int id = LOWORD(wp);
        if (id == IDT_TEX || id == IDT_FOREST) { g_tMd = id - IDT_TEX; TerrBarFill(); Status(g_tMd ? "Terrain: forest - trees at P0 / P1 / P2 of the terrain" : "Terrain: textures - one picture per band"); return 0; }
        if (id >= IDT_SIDE0 && id < IDT_SIDE0 + 4) { g_tSd = id - IDT_SIDE0; return 0; }
        if (id >= IDT_BAND0 && id < IDT_BAND0 + 5) { g_tBd = id - IDT_BAND0; return 0; }
        break; }
    case WM_NOTIFY: { NMHDR *n = (NMHDR *)lp;
        if (n->hwndFrom == g_tPal && n->code == LVN_ITEMCHANGED) { NMLISTVIEW *l = (NMLISTVIEW *)lp;
            if ((l->uNewState & LVIS_SELECTED) && !(l->uOldState & LVIS_SELECTED)) { LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM | LVIF_TEXT; char t[40]; it.pszText = t; it.cchTextMax = sizeof t; it.iItem = l->iItem; ListView_GetItem(g_tPal, &it);
                g_tVal = (unsigned)it.lParam; Status("Terrain: paint with %s - click / drag over the bands", g_tVal ? t : "the original (the side texture's own)"); } }
        break; } }
    return DefWindowProcA(w, m, wp, lp); }
static void TerrBarCreate(void)   /* (at the start, hidden) */
{   HINSTANCE inst = GetModuleHandleA(NULL); RECT r; int i; WNDCLASSA wc; static const char *const sd[4] = { "Where I click", "Left", "Right", "Both" }, *const bn[5] = { "Where I click", "P0", "P1", "P2", "All 3" };
    memset(&wc, 0, sizeof wc); wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = TerrBarProc; wc.lpszClassName = "CETerrBar"; RegisterClassA(&wc);
    GetWindowRect(g_main, &r);
    g_terrBar = CreateWindowExA(WS_EX_TOOLWINDOW, "CETerrBar", "Terrain", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, r.left + 420, r.top + 140, 580, 470, g_main, NULL, inst, NULL);
#define TB_CTL(cls, txt, style, id) CreateWindowA(cls, txt, WS_CHILD | WS_VISIBLE | (style), 0, 0, 10, 10, g_terrBar, (HMENU)(INT_PTR)(id), inst, NULL)
    for (i = 0; i < 2; i++) g_tMode[i] = TB_CTL("BUTTON", i ? "Forest" : "Texture", BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i ? 0 : WS_GROUP), IDT_TEX + i);
    g_tLab[0] = TB_CTL("STATIC", "Side:", 0, 0); g_tLab[1] = TB_CTL("STATIC", "Band:", 0, 0);
    for (i = 0; i < 4; i++) g_tSide[i] = TB_CTL("BUTTON", sd[i], BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i ? 0 : WS_GROUP), IDT_SIDE0 + i);
    for (i = 0; i < 5; i++) g_tBand[i] = TB_CTL("BUTTON", bn[i], BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i ? 0 : WS_GROUP), IDT_BAND0 + i);
    for (i = 0; i < 3; i++) g_tPt[i] = TB_CTL("BUTTON", bn[i + 1], BS_AUTOCHECKBOX, IDT_PT0 + i);
    g_tSize = TB_CTL(TRACKBAR_CLASSA, "", TBS_HORZ | TBS_NOTICKS, IDT_SIZE); g_tSizeV = TB_CTL("STATIC", "", 0, IDT_SIZEV);
    g_tHint = TB_CTL("STATIC", "", 0, IDT_HINT);
    g_tPal = TB_CTL(WC_LISTVIEWA, "", WS_BORDER | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS | LVS_AUTOARRANGE, IDT_PAL);
    g_tTrees = TB_CTL(WC_LISTVIEWA, "", WS_BORDER | LVS_ICON | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS | LVS_AUTOARRANGE, IDT_TREES);
#undef TB_CTL
    {   HWND all[] = { g_tMode[0], g_tMode[1], g_tLab[0], g_tLab[1], g_tSide[0], g_tSide[1], g_tSide[2], g_tSide[3], g_tBand[0], g_tBand[1], g_tBand[2], g_tBand[3], g_tBand[4], g_tPt[0], g_tPt[1], g_tPt[2], g_tSizeV, g_tHint, g_tPal, g_tTrees };
        for (i = 0; i < (int)(sizeof all / sizeof all[0]); i++) SendMessageA(all[i], WM_SETFONT, (WPARAM)g_font, 0); }
    ListView_SetExtendedListViewStyle(g_tPal, LVS_EX_DOUBLEBUFFER); ListView_SetIconSpacing(g_tPal, PAL_TS + 30, PAL_TS + 30);
    ListView_SetExtendedListViewStyle(g_tTrees, LVS_EX_DOUBLEBUFFER); ListView_SetIconSpacing(g_tTrees, PAL_TS + 30, PAL_TS + 30);
    SendMessageA(g_tSize, TBM_SETRANGE, TRUE, MAKELPARAM(4, 80)); SendMessageA(g_tSize, TBM_SETPOS, TRUE, 24); TerrSizeText();   /* (the original's rows: 8 - 10) */
    SendMessageA(g_tMode[0], BM_SETCHECK, BST_CHECKED, 0); SendMessageA(g_tSide[0], BM_SETCHECK, BST_CHECKED, 0); SendMessageA(g_tBand[0], BM_SETCHECK, BST_CHECKED, 0);
    for (i = 0; i < 3; i++) SendMessageA(g_tPt[i], BM_SETCHECK, BST_CHECKED, 0);
    TerrBarLayout(); }
/* Map settings (user, 2026-11-26: "a setting in each map to allow us to specify what cars appear in the map? i dont want taxis appearing in this map"; "reduce the amount of
   cars"): the course's own traffic (percent), the horizon (another track's panorama) and which of the track's vehicles come - saved in the course file (RrcHeader.spare[2], [5], [6]:
   road\course_edit.c rr_CourseEditOpt).  The vehicles are named as the game saw them (world3d\vehicles_t<track>.txt, ddraw\gpuscene.inc GpuCarLearn); a track not raced since:
   the names known for it */
static HWND g_msWnd, g_msTraffic, g_msTrafficLab, g_msHorizon, g_msCar[16]; static int g_msNCar;
static int VehicleNames(char names[16][12])   /* the track's traffic vehicles by variant; how many */
{   static const char *const def[6][5] = { { 0 }, { "GOLF", "TAXI", "TERCEL", "PORSCHE", "MAZDA" }, { "PICKUP", "VAN", "PORSCHE", "HONDA", "RX7" }, { 0 }, { 0 }, { 0 } };
    char fn[MAX_PATH], line[64]; FILE *f; int i, n = 0;
    memset(names, 0, 16 * 12);
    for (i = 0; i < 5; i++) if (g_track >= 1 && g_track <= 5 && def[g_track][i]) { strcpy(names[i], def[g_track][i]); n = i + 1; }
    _snprintf(fn, sizeof fn - 1, "%s\\world3d\\vehicles_t%d.txt", g_dataDir, g_track); fn[sizeof fn - 1] = 0;
    if ((f = fopen(fn, "r")) != NULL) { while (fgets(line, sizeof line, f)) { int k; char w[12]; if (sscanf(line, "%d %11s", &k, w) == 2 && k >= 0 && k < 16) { strcpy(names[k], w); if (k + 1 > n) n = k + 1; } } fclose(f); }
    if (n < 5) n = 5;
    for (i = 0; i < n; i++) if (!names[i][0]) sprintf(names[i], "vehicle %d", i + 1);
    return n; }
static void MapSetLabel(void) { char t[64]; int v = (int)SendMessageA(g_msTraffic, TBM_GETPOS, 0, 0) * 10; sprintf(t, "Traffic: %d %%%s", v, v == 100 ? " (as the game has it)" : ""); SetWindowTextA(g_msTrafficLab, t); }
static LRESULT CALLBACK MapSetProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   int i;
    switch (m) {
    case WM_HSCROLL: if ((HWND)lp == g_msTraffic) { int v = (int)SendMessageA(g_msTraffic, TBM_GETPOS, 0, 0) * 10; g_optTraffic = v == 100 ? 0 : v; g_dirty = 1; MapSetLabel(); } return 0;
    case WM_COMMAND:
        if ((HWND)lp == g_msHorizon && HIWORD(wp) == CBN_SELCHANGE) { g_optHorizon = (int)SendMessageA(g_msHorizon, CB_GETCURSEL, 0, 0); g_dirty = 1; return 0; }
        for (i = 0; i < g_msNCar; i++) if ((HWND)lp == g_msCar[i]) { int on = SendMessageA(g_msCar[i], BM_GETCHECK, 0, 0) == BST_CHECKED; if (on) g_optCars &= ~(1 << i); else g_optCars |= 1 << i; g_dirty = 1;
            Status("Map settings: vehicle %d %s this map (Save: the game races it so)", i + 1, on ? "comes in" : "is left out of"); return 0; }
        break;
    case WM_CLOSE: ShowWindow(w, SW_HIDE); return 0; }
    return DefWindowProcA(w, m, wp, lp); }
static void MapSetShow(void)
{   static const char *const hz[6] = { "The track's own", "The City", "Sierra Nevada", "Peninsula", "Napa Valley", "Pacific Highway" }; char names[16][12]; int i, y;
    HINSTANCE inst = (HINSTANCE)GetModuleHandleA(NULL);
    if (g_msWnd) DestroyWindow(g_msWnd);
    {   static int reg; if (!reg) { WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = MapSetProc; wc.hInstance = inst; wc.lpszClassName = "CeMapSet"; wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassA(&wc); reg = 1; } }
    g_msNCar = VehicleNames(names); if (g_msNCar > 16) g_msNCar = 16;
    g_msWnd = CreateWindowA("CeMapSet", "Map settings", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 240, 140, 340, 200 + g_msNCar * 24, g_main, NULL, inst, NULL);
    g_msTrafficLab = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE, 14, 12, 300, 20, g_msWnd, NULL, inst, NULL);
    g_msTraffic = CreateWindowA(TRACKBAR_CLASSA, "", WS_CHILD | WS_VISIBLE | TBS_HORZ, 10, 34, 300, 28, g_msWnd, NULL, inst, NULL);
    SendMessageA(g_msTraffic, TBM_SETRANGE, TRUE, MAKELPARAM(1, 30)); SendMessageA(g_msTraffic, TBM_SETPOS, TRUE, (g_optTraffic ? g_optTraffic : 100) / 10);
    CreateWindowA("STATIC", "Horizon:", WS_CHILD | WS_VISIBLE, 14, 72, 70, 20, g_msWnd, NULL, inst, NULL);
    g_msHorizon = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 90, 68, 220, 200, g_msWnd, NULL, inst, NULL);
    for (i = 0; i < 6; i++) SendMessageA(g_msHorizon, CB_ADDSTRING, 0, (LPARAM)hz[i]);
    SendMessageA(g_msHorizon, CB_SETCURSEL, g_optHorizon >= 0 && g_optHorizon <= 5 ? g_optHorizon : 0, 0);
    CreateWindowA("STATIC", "Vehicles in the traffic (unticked: never on this map):", WS_CHILD | WS_VISIBLE, 14, 104, 310, 20, g_msWnd, NULL, inst, NULL);
    for (i = 0, y = 128; i < g_msNCar; i++, y += 24) { g_msCar[i] = CreateWindowA("BUTTON", names[i], WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 24, y, 280, 22, g_msWnd, NULL, inst, NULL);
        SendMessageA(g_msCar[i], BM_SETCHECK, (g_optCars >> i & 1) ? BST_UNCHECKED : BST_CHECKED, 0); }
    {   HWND c = GetWindow(g_msWnd, GW_CHILD); for (; c; c = GetWindow(c, GW_HWNDNEXT)) SendMessageA(c, WM_SETFONT, (WPARAM)g_font, 0); }
    MapSetLabel(); ShowWindow(g_msWnd, SW_SHOW); }
static void TerrBarToggle(void)
{   if (IsWindowVisible(g_terrBar)) { SendMessageA(g_terrBar, WM_CLOSE, 0, 0); return; }
    if (IsWindowVisible(g_paintBar)) SendMessageA(g_paintBar, WM_CLOSE, 0, 0);   /* (one painting tool at a time) */
    {   int i; g_bpaint = 0; for (i = 0; i < 6; i++) ListView_SetItemState(g_blk[i], -1, 0, LVIS_SELECTED); }
    ShowWindow(g_terrBar, SW_SHOWNOACTIVATE); g_tpaint = 1; g_tFor[0] = g_tForT[0] = -1; TerrBarFill();
    Status("Terrain on: choose a picture (or Forest), then click / drag over the terrain in the 3D view.  Close the Terrain toolbar to choose pieces again"); }
static HIMAGELIST g_bImg; static int g_bTex[3] = { -2, -2, -2 }, g_bFill = -1;   /* (g_bTex[0]: the Buildings thumbnail's; g_bFill: the category filled for, -1 none yet) */
static HBITMAP ThumbCover(int tx);
static int g_bList;   /* (the list the chosen block is in: 0 Ground, 1 Road, 2 Buildings, 3 Footpaths, 4 Curbs) */
static LPARAM BlockCur(void) { return g_bpaint != 4 ? 0 : g_bpVal == BLK_ORIG && g_bList == 1 && g_bCat == 0 ? BLK_ROADORIG : (LPARAM)g_bpVal; }   /* (the chosen block's item value) */
static int BlockItem(LPARAM v)   /* the item of value v in the chosen block's list (-1 none) */
{   LVFINDINFOA fi; if (!v) return -1; memset(&fi, 0, sizeof fi); fi.flags = LVFI_PARAM; fi.lParam = v; return ListView_FindItem(g_blk[g_bList], -1, &fi); }
static void BlockAdd(HWND lv, HIMAGELIST il, int *n, const char *name, LPARAM v, HBITMAP th)   /* a block into list lv */
{   LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; it.iItem = (*n)++; it.pszText = (char *)name; it.lParam = v; it.iImage = ThumbSmall(il, th); ListView_InsertItem(lv, &it); }
static void BlocksFill(void)   /* the four lists: Ground (its "original", the course's ground pictures: PicList), Footpaths (L 3: their heights and pictures), Road / curbs (the road's "original" and surfaces,
                                  the gutter's switches, the curb faces), Buildings (the mix - its thumbnail the facade of the piece nearest the focus with one - and each
                                  facade: FacList) */
{   static unsigned val[4096]; static int tex[4096], wh[4096]; static HIMAGELIST il[6]; int L, n, m, i, cur, ds, d, fac = -1; char lb[40];
    if (!g_blk[0] || !g_open) return;
    if ((d = BlockDonor(g_focus, 1, 0, &ds)) >= 0) fac = RX_SideTex(&g_ra, &g_c.piece[d].halfA, d, 0, ds, 0);
    if (fac == g_bTex[0] && g_bFill == 3 && ListView_GetItemCount(g_blk[0]) > 0) return;
    g_bTex[0] = fac; g_bFill = 3;
    for (L = 0; L < 6; L++) { HWND lv = g_blk[L]; n = 0;
        SendMessageA(lv, WM_SETREDRAW, FALSE, 0); ListView_DeleteAllItems(lv); if (il[L]) ImageList_Destroy(il[L]);
        il[L] = ImageList_Create(PAL_TS, PAL_TS, ILC_COLOR32, 64, 64); ListView_SetImageList(lv, il[L], LVSIL_NORMAL); ListView_SetIconSpacing(lv, 82, PAL_TS + 34);   /* (two lines of name, the column's width; little room between - user, 2026-11-19 "reduce the spacing between elements more") */
        if (L == 0) { BlockAdd(lv, il[L], &n, "original", BLK_ORIG, Thumb(-1));
            BlockAdd(lv, il[L], &n, "GUARD RAIL", BLK_GRAILP, g_ra.ncab >= C3_NCABCODE ? Thumb(g_ra.cab0 + C3C_NTEX + C3_NCABCODE) : ThumbEdge(1, 3));   /* (the game's guard rail out on P0, paved to it: RailSide) */
            for (i = 0; i < g_ra.nground; i++) if (!C3_GroundIsPath(i) && !GroundIsWall(i)) BlockAdd(lv, il[L], &n, C3_GroundLabel(i), (LPARAM)(RRC_BAND | RRC_GEN | (unsigned)i), ThumbColl(ThumbSprite(i == C3_GBRIDGE || C3_GroundSharp(i) ? ThumbNoBlend(ThumbCover(g_ra.ground0 + i)) : GroundWalls(i) ? ThumbWall(ThumbCover(g_ra.ground0 + i)) : ThumbCover(g_ra.ground0 + i), GroundSprites(g_ra.ground0 + i, i)), C3_GroundColl(i)));   /* (REDWOOD ...: ground_art.h; a bridge's deck:
                                                                     no blend; a wall on P3: its mark) */
            m = PicList(-1, 0, 0, val, tex, wh, 4096);
            for (i = 0; i < m; i++) if ((wh[i] & 0x7c) && !(val[i] & RRC_CAT5)) { PicName(lb, val[i], tex[i], 0); BlockAdd(lv, il[L], &n, lb, (LPARAM)val[i], ThumbSprite(C3_TexBaked(&g_ra, tex[i]) ? ThumbNoBlend(ThumbCover(tex[i])) : ThumbCover(tex[i]), GroundSprites(tex[i], -1))); } }   /* (road painted in: no blend; a sprite mark) */
        else if (L == 5) { for (i = 0; i < g_ra.nground; i++) if (GroundIsWall(i)) BlockAdd(lv, il[L], &n, C3_GroundLabel(i), (LPARAM)(RRC_BAND | RRC_GEN | (unsigned)i), ThumbCover(g_ra.ground0 + i)); }   /* (Walls: the cliffs -
                                                                     user, 2026-11-22 "another wall vertical list ... the cliff ones like in penisula course ... one that goes into the ocean and the other one that goes off into p2") */
        else if (L == 1) { BlockAdd(lv, il[L], &n, "original", BLK_ROADORIG, Thumb(-1));   /* (one-line names: a second line took a whole row - user, 2026-11-19 "reduce the spacing") */
            m = RoadList(val, tex, 4096);
            for (i = 0; i < m; i++) BlockAdd(lv, il[L], &n, RoadName(val[i], tex[i]), (LPARAM)val[i], (val[i] & RRC_TEXG) ? ThumbRoad(tex[i]) : ThumbCover(tex[i]));   /* (the lane lines shown) */
            BlockAdd(lv, il[L], &n, "SNOW STARTS", BLK_SNOW0, g_ra.ncab >= C3_NCABCODE ? Thumb(g_ra.cab0 + C3C_NTEX + C3_NCABCODE + 1) : ThumbEdge(1, 3));   /* (the course's snow: weather.inc) */
            BlockAdd(lv, il[L], &n, "FULL SNOW", BLK_SNOW1, g_ra.ncab >= C3_NCABCODE ? Thumb(g_ra.cab0 + C3C_NTEX + C3_NCABCODE + 1) : ThumbEdge(1, 3)); BlockAdd(lv, il[L], &n, "NO SNOW", BLK_SNOWOFF, ThumbEdge(1, 3));
            if (g_ra.global[5] >= 0) BlockAdd(lv, il[L], &n, "JUNCTION", BLK_JUNCTION, ThumbColl(ThumbRoad(g_ra.global[5]), C3_COLL_JUNCTION));   /* (the Junction collection: a crossing - PicPaintAt) */
        }
        else if (L == 4) { int r;   /* Curbs (user, 2026-11-19: "put curbs into their own category too"): the gutter (none / standard / wide / channel - user, 2026-11-19 "i cant figure out
                                      how to customise the gutters"; True 3D shows them), the curb + gutter as the course had them, the curb faces */
            BlockAdd(lv, il[L], &n, "no gutter", BLK_GUTOFF, ThumbEdge(1, 3));
            {   static const char *const gn[3] = { "gutter", "wide gutter", "channel" };
                for (r = 0; r < 3; r++) BlockAdd(lv, il[L], &n, gn[r], BLK_GSTY0 + r, ThumbEdge(1, r)); }
            BlockAdd(lv, il[L], &n, "original", BLK_GUTORIG, Thumb(-1));
            BlockAdd(lv, il[L], &n, "KERB RETURN", BLK_KRET, ThumbColl(ThumbEdge(1, 3), C3_COLL_JUNCTION));
            BlockAdd(lv, il[L], &n, "FOREST EDGE", BLK_FEDGE, ThumbEdge(1, 3));
            if (g_ra.nground > 25) BlockAdd(lv, il[L], &n, "GRAVEL EDGE", BLK_GEDGE, ThumbNoBlend(ThumbCover(g_ra.ground0 + 25)));
            /* (ASPHALT EDGE - the white line and a paved verge, C3_AsphaltEdge - no longer offered: user note 2026-11-27 "remove asphalt as a option for the verge please it shoudlnt be one"; the renderer still draws a course's old ones) */
            BlockAdd(lv, il[L], &n, "GUARD RAIL", BLK_GRAIL, g_ra.ncab >= C3_NCABCODE ? Thumb(g_ra.cab0 + C3C_NTEX + C3_NCABCODE) : ThumbEdge(1, 3)); BlockAdd(lv, il[L], &n, "NO GUARD RAIL", BLK_NORAIL, ThumbEdge(1, 3));   /* (RrcExtra.rail) */   /* (a trail's road edge: user note 2026-11-26 "more gravel / road texture ... a custom curb") */   /* (a country road's edge: no kerb, no gutter, a white line - user, 2026-11-24 redwood photo) */   /* (the Junction collection: the footpath down to the road at a corner) */
            m = PicList(-1, 0, 1, val, tex, wh, 4096);
            for (i = 0; i < m; i++) if (wh[i] & 0x02) { sprintf(lb, "%.8s", g_ra.tex[tex[i]].name); BlockAdd(lv, il[L], &n, lb, (LPARAM)val[i], ThumbNoBlend(ThumbCover(tex[i]))); } }   /* (curbs: no blend) */
        else if (L == 3) {   /* Footpaths (user, 2026-11-19: "all the footpath textures ... their own category ... and their own list"): the sand footpath (ground_art.h SANDPATH), a bridge's deck (BRIDGE - also in Ground: user, 2026-11-19 "i cant get the bridge footpath to be flush up against the kerb side"),
                                the course's footpath pictures (set category 5: RRSSTA, SAND ...), each raised and flush - no blocks of height alone ("do i need the strictly
                                footpath raised and flush ones now?": the other version of the same picture changes it) - painted on the footpath only (g_bCat 3) */
            BlockAdd(lv, il[L], &n, "GUARD RAIL", BLK_GRAILF, ThumbFp(g_ra.ncab >= C3_NCABCODE ? Thumb(g_ra.cab0 + C3C_NTEX + C3_NCABCODE) : ThumbEdge(1, 3), !g_fpFlat));   /* (raised / flush as the switch says) */   /* (the game's guard rail on the footpath - the verge's middle, paved beneath: RailSide) */
            {   int r = g_fpFlat; {   /* (each picture once, raised or flush as the switch above the list says - g_fpRaiseChk; ThumbFp marks them) */
                for (i = 0; i < g_ra.nground; i++) if (C3_GroundIsPath(i) || i == C3_GBRIDGE || i == C3_GCONCRETE) { sprintf(lb, "%s", k_c3Ground[i]); BlockAdd(lv, il[L], &n, lb, (LPARAM)(RRC_BAND | RRC_GEN | (unsigned)i | (r ? BLK_FPFLAT : BLK_FPUP)), ThumbFp(ThumbCover(g_ra.ground0 + i), !r)); }
                m = PicList(-1, 0, 1, val, tex, wh, 4096);
                for (i = 0; i < m; i++) if ((wh[i] & 0x7c) && (val[i] & RRC_CAT5)) { sprintf(lb, "%.8s", g_ra.tex[tex[i]].name);
                    BlockAdd(lv, il[L], &n, lb, (LPARAM)(val[i] | (r ? BLK_FPFLAT : BLK_FPUP)), ThumbFp(C3_TexBaked(&g_ra, tex[i]) ? ThumbNoBlend(ThumbCover(tex[i])) : ThumbCover(tex[i]), !r)); } } } }
        else { BlockAdd(lv, il[L], &n, "mix", BLK_BUILD, Thumb(fac)); FacList();
            for (i = 0; i < g_nFac; i++) { if (FacIsCabin(g_facVal[i]) >= 0) sprintf(lb, "%s", k_c3CabName[FacIsCabin(g_facVal[i])]); else sprintf(lb, "%.8s", g_ra.tex[g_facTex[i]].name); BlockAdd(lv, il[L], &n, lb, BLK_FAC0 + i, Thumb(g_facTex[i])); } }
        SendMessageA(lv, WM_SETREDRAW, TRUE, 0); InvalidateRect(lv, NULL, TRUE); }
    if ((cur = BlockItem(BlockCur())) >= 0) ListView_SetItemState(g_blk[g_bList], cur, LVIS_SELECTED, LVIS_SELECTED); }
static void BlockSet(int b)   /* the block chosen (0: none - clicks choose pieces again; 4: the picture g_bpVal) */
{   int i;
    if (b) { if (g_paintBar && IsWindowVisible(g_paintBar)) SendMessageA(g_paintBar, WM_CLOSE, 0, 0); if (g_terrBar && IsWindowVisible(g_terrBar)) SendMessageA(g_terrBar, WM_CLOSE, 0, 0);
        g_bpaint = b; g_tpaint = 1; if (b == 4 && (i = BlockItem(BlockCur())) >= 0) ListView_SetItemState(g_blk[g_bList], i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        if (b == 10) Status("Widths: press on an edge (it lights red), drag sideways, let go: the verge edge, P0, P1, P2 - the cells narrower / wider; the road's edge - lanes added / taken away (Shift: the chosen pieces) - Esc to stop");
        else if (b == 9) Status("Flatten: click / drag ground cells in the 3D view - each made level (its corners at their mean height), for a building to stand on - Esc to stop");
        else if (b >= 5) Status("%s: click / drag the grid in the 3D view - curb: its top, verge: its outer edge, P0 / P1 / P2: their points (%s) - Esc or Stop painting to stop", b == 5 ? "Raise" : b == 6 ? "Lower" : "Level",
                           b == 7 ? "press on one, drag to another, let go: they join at the middle height, smoothly" : "the toolbar's step a vertex, Shift 4 x");
        else if (b == 4 && g_bpVal >= BLK_KERB0 && g_bpVal < BLK_KERB0 + 5) Status("Verge %s: click / drag the ground beside a verge (a City street side, or one made with the Verge tool) - "
                                                                          "that side's verge %s; True 3D shows it - Esc to stop", g_bpVal == BLK_KERB0 ? "raised" : "flush", g_bpVal == BLK_KERB0 ? "a step up from the road" : "level with the road");
        else if (b == 4) Status("%s block: click / drag %s in the 3D view to paint it - Esc or Stop painting to stop", g_bCat == 0 ? "Road" : g_bCat == 1 ? "Curb" : g_bCat == 3 ? "Verge" : "Ground",
                           g_bCat == 0 ? "beside the road (its lanes on that side)" : g_bCat == 1 ? "along a side (its curb)" : g_bCat == 3 ? "the verge beside the road (amber step: raised, cyan bar: flush)" : "the ground cells (verge, P0, P1, P2, P3)");
        else Status("%s: click / drag beside the road in the 3D view (P0 / P1 / P2 of the terrain) to paint it - Esc or Stop painting to stop", b == 1 ? "City Side" : b == 2 ? "Terrain Side" : "Verge"); }
    else { if (g_bpaint) { g_bpaint = 0; g_tpaint = 0; Status("Painting stopped: clicks choose pieces again"); } for (i = 0; i < 6; i++) ListView_SetItemState(g_blk[i], -1, 0, LVIS_SELECTED); }
    if (g_stopBtn) EnableWindow(g_stopBtn, g_bpaint != 0);
    for (i = 0; i < 3; i++) if (g_hBtn[i]) SendMessageA(g_hBtn[i], BM_SETCHECK, g_bpaint == 5 + i ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_hFlat) SendMessageA(g_hFlat, BM_SETCHECK, g_bpaint == 9 ? BST_CHECKED : BST_UNCHECKED, 0);
    if (g_wBtn) SendMessageA(g_wBtn, BM_SETCHECK, g_bpaint == 10 ? BST_CHECKED : BST_UNCHECKED, 0); }
static void BlockChoose(int list, int item, int toggle)   /* item `item` of list `list` chosen (toggle: the chosen one again = none) */
{   LVITEMA it; int i; if (item < 0) { if (toggle) BlockSet(0); return; }
    memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = item; ListView_GetItem(g_blk[list], &it);
    if (toggle && list == g_bList && it.lParam == BlockCur()) { BlockSet(0); return; }
    for (i = 0; i < 6; i++) if (i != list) ListView_SetItemState(g_blk[i], -1, 0, LVIS_SELECTED);
    g_bList = list;
    g_bCat = list == 1 ? 0 : list == 4 ? 1 : list == 3 ? 3 : 2;   /* (Walls: ground pictures - its cells) */   /* (Road the lanes, Curbs the curb, Footpaths the footpath, Ground / Buildings the cells) */   /* (Road / curbs: the curb's blocks paint curbs) */
    if (it.lParam == BLK_ROADORIG) it.lParam = BLK_ORIG;
    g_bpVal = (unsigned)it.lParam; BlockSet(4);
    if (BlockColl(g_bpVal)) { char t[300]; lstrcpynA(t, g_status, sizeof t); Status("[%s collection] %s", k_c3CollName[BlockColl(g_bpVal)], t); } }
static void BlockDrop(void)   /* a block dragged from the list let go: over the 3D view, painted there */
{   POINT p; RECT r; g_bdrag = 0; ReleaseCapture(); GetCursorPos(&p); ScreenToClient(g_view, &p); GetClientRect(g_view, &r);
    if (p.x < 0 || p.y < 0 || p.x >= r.right || p.y >= r.bottom) return;
    TerrBegin(); ViewPick(p.x, p.y, 0); TerrEnd(); }
static LRESULT CALLBACK PartWinProc(HWND w, UINT m, WPARAM wp, LPARAM lp)   /* the Edit Part window: the fields list (its messages go on to the main window's) */
{   switch (m) {
    case WM_SIZE: { RECT rc; GetClientRect(w, &rc); if (g_props) MoveWindow(g_props, 0, 0, rc.right, rc.bottom, TRUE); return 0; }
    case WM_CLOSE: ShowWindow(w, SW_HIDE); return 0;
    case WM_NOTIFY: case WM_COMMAND: return SendMessageA(g_main, m, wp, lp); }
    return DefWindowProcA(w, m, wp, lp); }
static void PartWinToggle(void)   /* Edit Part: the chosen pieces' every field, in a window of its own */
{   if (IsWindowVisible(g_partWin)) { ShowWindow(g_partWin, SW_HIDE); return; }
    {   RECT r; GetWindowRect(g_main, &r); SetWindowPos(g_partWin, NULL, r.right - 520, r.top + 110, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); }
    PropsFill(); ShowWindow(g_partWin, SW_SHOW); }
static void OpenFromCombos(void)
{   int t = (int)SendMessageA(g_cbTrack, CB_GETCURSEL, 0, 0) + 1, l = (int)SendMessageA(g_cbLevel, CB_GETCURSEL, 0, 0) + 1;
    if (g_dirty && MessageBoxA(g_main, "The course has unsaved edits. Open another and lose them?", "Course Editor", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    ViewerStop();
    SetCursor(LoadCursor(NULL, IDC_WAIT)); OpenCourse(t, l); TexReset(0); SetCursor(LoadCursor(NULL, IDC_ARROW)); Redraw(); SelectPiece(g_focus, 0); ViewerStart(); }
static LRESULT CALLBACK MainProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_SIZE: if (g_list) Layout(); return 0;
    case WM_MOVE: if (g_hBar && IsWindowVisible(g_hBar)) HBarToggle(); return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_OPEN: OpenFromCombos(); return 0;
        case ID_SAVE: Save(); return 0;
        case ID_UNDO: UndoStep(0); PropsFill(); Redraw(); return 0;
        case ID_REDO: UndoStep(1); PropsFill(); Redraw(); return 0;
        case ID_REVSEL: RevertSel(); return 0;
        case ID_REVALL: RevertAll(); return 0;
        case ID_COPY: if (g_open && g_nsel) { g_clip = g_c.piece[g_sel[0]]; g_haveClip = 1; Status("piece %d copied", g_sel[0]); } return 0;
        case ID_PASTE: Paste(); return 0;
        case ID_DRIVE: TestDrive(0); return 0;
        case ID_AIDRIVE: TestDrive(1); return 0;
        case ID_SEGGO: RaceFromSegment(); return 0;
        case ID_REGEN: ViewerStart(); return 0;
        case ID_ERRORS: if (HIWORD(wp) == CBN_SELCHANGE) { int i = (int)SendMessageA(g_errBox, CB_GETCURSEL, 0, 0);   /* (an error chosen: its piece chosen, the camera there, road B for B's) */
                if (i >= 0 && i < g_nErr && g_open) { const CeErr *e = &g_err[i]; int b = e->half && g_c.piece[e->k < g_c.n ? e->k : g_c.n - 1].layout == 2;
                    SendMessageA(g_half2, BM_SETCHECK, b ? BST_CHECKED : BST_UNCHECKED, 0); g_half = b; g_keepCam = 0; g_camFor = -1; SelectPiece(e->k, 0); g_camS = e->k + 0.5; g_camU = 0; InvalidateRect(g_view, NULL, FALSE);
                    Status("Error at piece %d: %s", e->k, e->t + 7); } SetFocus(g_view); } return 0;
        case ID_TSAVE: TplSave(); return 0;
        case ID_TPASTE: TplPaste(); return 0;
        case ID_TDEL: TplDelete(); return 0;
        case ID_PAINT: PaintBarToggle(); return 0;
        case ID_TERRAIN: TerrBarToggle(); return 0;
        case ID_MAPSET: MapSetShow(); return 0;
        case ID_EDITPART: PartWinToggle(); return 0;
        case ID_STOPPAINT: BlockSet(0); return 0;
        case ID_HRAISE: case ID_HLOWER: case ID_HLEVEL: { int b = 5 + LOWORD(wp) - ID_HRAISE; BlockSet(g_bpaint == b ? 0 : b); SetFocus(g_view); return 0; }   /* (again: off) */
        case ID_HBAR: HBarToggle(); return 0;
        case ID_FPRAISE: g_fpFlat = SendMessageA(g_fpRaiseChk, BM_GETCHECK, 0, 0) != BST_CHECKED;
            if (g_bpaint == 4 && g_bList == 3 && (g_bpVal & (BLK_FPUP | BLK_FPFLAT))) g_bpVal = (g_bpVal & ~(BLK_FPUP | BLK_FPFLAT)) | (g_fpFlat ? BLK_FPFLAT : BLK_FPUP);   /* (the chosen footpath: the same picture, the other height) */
            g_bFill = -1; BlocksFill(); Status(g_fpFlat ? "Verge: flush - level with the road (cyan bar)" : "Verge: raised - on a kerb above the road (amber step)"); return 0;
        case ID_VTXCHK: g_showVtx = SendMessageA(g_vtxChk, BM_GETCHECK, 0, 0) == BST_CHECKED; Status(g_showVtx ? "Vertex points shown: the road's edge (blue), the curb's top, the verge's edge, P0, P1, P2 - Heights... moves them" : "Vertex points hidden (shown while Raise / Lower / Level is on)"); return 0;
        case ID_TEXTCHK: g_showText = SendMessageA(g_textChk, BM_GETCHECK, 0, 0) == BST_CHECKED; Status(g_showText ? "Labels shown: the piece numbers, the finishes and the line along the top of the 3D view" : "Labels hidden (the 3D view's piece numbers, finishes and top line)"); return 0;
        case ID_HFLAT: BlockSet(g_bpaint == 9 ? 0 : 9); SetFocus(g_view); return 0;
        case ID_WDRAG: BlockSet(g_bpaint == 10 ? 0 : 10); SetFocus(g_view); return 0;
        case ID_WAPPLY: WidthsApply(); return 0;
        case ID_WSIDE: if (HIWORD(wp) == CBN_SELCHANGE) WidthsFill(); return 0;
        case ID_HNOTE: NoteDraw(); return 0;

        case ID_GRID: g_grid = SendMessageA(g_gridChk, BM_GETCHECK, 0, 0) == BST_CHECKED; Status(g_grid ? "Grid on: the cells beside the road (road side, P0, P1, P2, P3 - past P2) - right-click one for its pictures" : "Grid off"); return 0;
        case ID_BIGPLAN: PlanBigToggle(); return 0;
        case ID_CLEAR: if (g_open && (getenv("CE_TESTCLEAR") || MessageBoxA(g_main, "Clear the course: every side becomes flat grass - its buildings, walls, trees and lamps gone, the road kept.\n\nCtrl+Z undoes it.", "Clear course", MB_OKCANCEL | MB_ICONQUESTION) == IDOK)) ClearCourse(0); return 0;
        case ID_NEWTRACK: if (g_open && (getenv("CE_TESTNEW") || getenv("CE_TESTPLANNEW") || MessageBoxA(g_main, "New track: the open course becomes a straight, level road on flat grass - every bend, hill, cross street, building, wall, tree and lamp gone; "
            "the number of pieces (and the finish lines) kept.\n\nShape it: drag the plan's points (Enter applies), Heights / Widths for the ground.\nSave puts it in this track's slot (the original stays in the game's data).\n\nCtrl+Z undoes it.",
            "New track", MB_OKCANCEL | MB_ICONQUESTION) == IDOK)) { ClearCourse(1); g_pEnd = g_c.start; g_npv = 0; g_pvSel = -1; g_pZoom = 1; g_pFit = 1; PlanInv();
                Status("New track: the road to the start - Shift+click on the plan to lay it on (each piece the game's length, turning at most 4.4 degrees), drag a point to move it, right-click a point: start / level finishes"); } return 0;
        case ID_TPICS: TplBarToggle(); return 0;
        case ID_MARKS: g_showMarks = SendMessageA(g_marksChk, BM_GETCHECK, 0, 0) == BST_CHECKED; return 0;
        case ID_LEVEL: if (HIWORD(wp) == CBN_SELCHANGE) { g_level = (int)SendMessageA(g_cbLevel, CB_GETCURSEL, 0, 0) + 1; PlanInv();   /* (the course stays: one road) */
            Status("Test drive / the game renderer: level %d - it finishes at piece %d (L%d FINISH)", g_level, g_lvFin[g_level - 1], g_level); } return 0;
        case ID_PART: if (HIWORD(wp) == CBN_SELCHANGE) { g_part = (int)SendMessageA(g_cbPart, CB_GETCURSEL, 0, 0) & 3; Status("Part: %s - what Paste and Save chosen as template carry (in the 3D view: click the road = the whole piece, left / right of it = that side)", g_partName[g_part]); } return 0;
        case ID_TPL: if (HIWORD(wp) == CBN_DROPDOWN) TplList(NULL); return 0;
        case ID_HALF: g_half = SendMessageA(g_half2, BM_GETCHECK, 0, 0) == BST_CHECKED; PropsFill(); Status(g_half ? "Editing carriageway B (the second road of a split; single roads: A)" : "Editing carriageway A"); return 0; }
        break;
    case WM_MOUSEMOVE: if (g_bdrag) { SetCursor(LoadCursor(NULL, IDC_CROSS)); return 0; } break;
    case WM_LBUTTONUP: if (g_bdrag) { BlockDrop(); return 0; } break;
    case WM_CAPTURECHANGED: g_bdrag = 0; break;
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR *)lp;
        {   int L = -1, q; for (q = 0; q < 6; q++) if (n->hwndFrom == g_blk[q]) L = q;   /* (the six lists of blocks) */
            if (L >= 0 && n->code == NM_CLICK) { BlockChoose(L, ((NMITEMACTIVATE *)lp)->iItem, 1); return 0; }
            if (L >= 0 && n->code == LVN_BEGINDRAG) { BlockChoose(L, ((NMLISTVIEW *)lp)->iItem, 0); g_bdrag = 1; SetCapture(g_main); SetCursor(LoadCursor(NULL, IDC_CROSS)); return 0; }
            if (L >= 0 && n->code == LVN_ITEMCHANGING) { NMLISTVIEW *l = (NMLISTVIEW *)lp; return (l->uNewState & LVIS_SELECTED) && !(L == g_bList && l->lParam == BlockCur()); } }   /* (chosen by BlockChoose only) */
        if (n->hwndFrom == g_list && n->code == LVN_GETDISPINFOA) { NMLVDISPINFOA *d = (NMLVDISPINFOA *)lp; static char t[64]; int k = d->item.iItem; RoadSection *s;
            if (!(d->item.mask & LVIF_TEXT) || !g_open || k < 0 || k >= g_c.n) return 0;
            s = &g_c.piece[k].halfA;
            switch (d->item.iSubItem) {
            case 0: { int l; char fl[8] = ""; for (l = 0; l < 5; l++) if (k == g_lvFin[l]) sprintf(fl, " F%d", l + 1);
                sprintf(t, "%d%s%s%s", k, k == g_c.start ? " S" : fl, g_haveGame && g_gameDiff && g_gameDiff[k] ? " G" : "", memcmp((unsigned char *)&g_c.piece[k] + 0x30 + RRC_FROM, (unsigned char *)&g_orig[k] + 0x30 + RRC_FROM, RRC_SECSIZE - RRC_FROM) || memcmp(&g_c.piece[k].halfB, &g_orig[k].halfB, RRC_SECSIZE) ? " *" : ""); break; }
            case 1: sprintf(t, "%s%s", KindName(s->kind), g_c.piece[k].layout == 2 ? " (split)" : ""); break;
            case 2: sprintf(t, "%d", s->curve); break;
            case 3: sprintf(t, "%d", s->hill); break;
            case 4: sprintf(t, "%d + %d", s->lanesL, s->lanesR); break;
            case 5: sprintf(t, "%d", s->width); break;
            default: t[0] = 0; }
            d->item.pszText = t; return 0; }
        if (n->hwndFrom == g_list && (n->code == LVN_ITEMCHANGED || n->code == LVN_ODSTATECHANGED)) { if (!g_bulk) SelFromList(); return 0; }
        if (n->hwndFrom == g_props && n->code == NM_DBLCLK) { PickOpen(ListView_GetNextItem(g_props, -1, LVNI_SELECTED)); return 0; }
        if (n->hwndFrom == g_props && n->code == NM_RETURN) { EditStart(ListView_GetNextItem(g_props, -1, LVNI_SELECTED)); return 0; }
        if (n->hwndFrom == g_props && n->code == LVN_ITEMCHANGED) { int r = ListView_GetNextItem(g_props, -1, LVNI_SELECTED);
            if (r >= 0 && r < NFLD) { Status("%s: %s   (double-click: pick it visually; Enter: type it)", g_fld[r].name, g_fld[r].help); if (g_pick && IsWindowVisible(g_pick) && r != g_pkRow) PickOpen(r); } return 0; }
        break; }
    case WM_CLOSE:
        if (g_dirty) { int r = MessageBoxA(w, "Save the edits before closing?", "Course Editor", MB_YESNOCANCEL | MB_ICONQUESTION); if (r == IDCANCEL) return 0; if (r == IDYES) Save(); }
        DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, wp, lp); }

/* a crash: <data>\courseedit_crash.dmp (a minidump: dbghelp, loaded when needed) and the address in courseedit.log */
typedef BOOL (WINAPI *MiniDumpFn)(HANDLE, DWORD, HANDLE, int, void *, void *, void *);
static LONG WINAPI Crashed(EXCEPTION_POINTERS *ep)
{   char p[MAX_PATH]; HANDLE f; HMODULE dh = LoadLibraryA("dbghelp.dll"); MiniDumpFn md = dh ? (MiniDumpFn)GetProcAddress(dh, "MiniDumpWriteDump") : NULL;
    struct { DWORD tid; EXCEPTION_POINTERS *ep; BOOL client; } mei;
    LOG("CRASH: exception %08lx at %p (CourseEdit.exe base %p)", ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress, (void *)GetModuleHandleA(NULL));
    _snprintf(p, sizeof p - 1, "%s\\courseedit_crash.dmp", g_dataDir); p[sizeof p - 1] = 0;
    if (md && (f = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL)) != INVALID_HANDLE_VALUE) {
        mei.tid = GetCurrentThreadId(); mei.ep = ep; mei.client = FALSE;
        md(GetCurrentProcess(), GetCurrentProcessId(), f, 0x2 | 0x40, &mei, NULL, NULL); CloseHandle(f); }   /* (data segments + indirect memory) */
    return EXCEPTION_CONTINUE_SEARCH; }
static void Defaults(void)   /* the data folder and the game next to the editor: analysis\build\editor -> analysis\build\play\OpenRash.exe, <repo>\data */
{   char exe[MAX_PATH], *p; GetModuleFileNameA(NULL, exe, sizeof exe); if ((p = strrchr(exe, '\\')) != NULL) *p = 0;
    _snprintf(g_gameExe, sizeof g_gameExe - 1, "%s\\..\\play\\OpenRash.exe", exe);
    if (GetFileAttributesA(g_gameExe) == INVALID_FILE_ATTRIBUTES) _snprintf(g_gameExe, sizeof g_gameExe - 1, "%s\\OpenRash.exe", exe);
    _snprintf(g_dataDir, sizeof g_dataDir - 1, "%s\\..\\..\\..\\data", exe);
    if (GetFileAttributesA(g_dataDir) == INVALID_FILE_ATTRIBUTES) _snprintf(g_dataDir, sizeof g_dataDir - 1, "%s", exe);
    GetFullPathNameA(g_gameExe, MAX_PATH, exe, NULL); strcpy(g_gameExe, exe); GetFullPathNameA(g_dataDir, MAX_PATH, exe, NULL); strcpy(g_dataDir, exe); }

/* the sample course (user, 2026-11-23: "replace the test level ... with a sample fork / join (dont overlap the roads) and sample terrains etc and a bridge and
   water"): New track, then bends / hills, a flattened fork (B one sweep out to the right and back - never across A), and stretches of painted ground; saved to
   CE_SAMPLE's path.  Everything laid out between the start and level 1's finish (Test drive races level 1) */
static int SampleChoose(int cat, const char *name)   /* the block `name` of category cat chosen, as a click on it in its list (0: none such) - SamplePaint; test switch CE_TESTBLOCK=<cat>|<name> */
{   int L = cat == 5 ? 5 : cat == 2 ? 0 : cat == 3 ? 2 : cat == 4 ? 3 : cat == 1 ? 4 : 1, j, nb, item = -1;
    g_bFill = -1; BlocksFill(); nb = ListView_GetItemCount(g_blk[L]);
    for (j = 0; j < nb; j++) { char b2[40] = ""; LVITEMA gi; memset(&gi, 0, sizeof gi); gi.pszText = b2; gi.cchTextMax = 40; SendMessageA(g_blk[L], LVM_GETITEMTEXTA, (WPARAM)j, (LPARAM)&gi); if (!strcmp(b2, name)) { item = j; break; } }
    if (item < 0) { LOG("sample: no block \"%s\" in list %d", name, L); return 0; }
    BlockChoose(L, item, 0); ListView_EnsureVisible(g_blk[L], item, FALSE); return 1; }
static int SamplePaint(int cat, const char *name, int k0, int n, int half, int side, int cell)   /* the block `name` of category cat (as CE_TESTGB) on n pieces' cell */
{   int i;
    if (!SampleChoose(cat, name)) return 0;
    g_half = half;
    TerrBegin(); for (i = 0; i < n && k0 + i < g_c.n; i++) if (!half || g_c.piece[k0 + i].layout == 2) PicPaintAt(k0 + i, side + 1, cell); TerrEnd(); g_half = 0;
    return 1; }
static void SampleCells(int cat, const char *name, int k0, int n, int half, int side, int c0, int c1) { int c; for (c = c0; c <= c1; c++) SamplePaint(cat, name, k0, n, half, side, c); }
static void SampleBend(int k0, int P, double C)   /* curves C sin over P pieces: the heading out and back (the road shifted sideways, its way on the same) */
{   int j; for (j = 0; j < P && k0 + j < g_c.n; j++) { RoadSection *s = &g_c.piece[k0 + j].halfA; s->curve += (int)floor(C * sin(6.28318530718 * (j + 0.5) / P) + 0.5); Derive(s, 0xb8); BlockSync(k0 + j); } }
static void SampleHill(int k0, int P, double H)   /* a crest (H > 0) or a dip over P pieces: the height back where it was */
{   int j; for (j = 0; j < P && k0 + j < g_c.n; j++) { RoadSection *s = &g_c.piece[k0 + j].halfA; s->hill += (int)floor(H * sin(6.28318530718 * (j + 0.5) / P) + 0.5); Derive(s, 0xbc); BlockSync(k0 + j); } }
static void SampleBendB(int k0, int P, double C)   /* as SampleBend on a fork's B (its pieces' halfB) */
{   int j; for (j = 0; j < P && k0 + j < g_c.n; j++) if (g_c.piece[k0 + j].layout == 2) { RoadSection *s = &g_c.piece[k0 + j].halfB; s->curve += (int)floor(C * sin(6.28318530718 * (j + 0.5) / P) + 0.5); Derive(s, 0xb8); BlockSync(k0 + j); } }
static void SampleHillB(int k0, int P, double H)   /* as SampleHill on a fork's B */
{   int j; for (j = 0; j < P && k0 + j < g_c.n; j++) if (g_c.piece[k0 + j].layout == 2) { RoadSection *s = &g_c.piece[k0 + j].halfB; s->hill += (int)floor(H * sin(6.28318530718 * (j + 0.5) / P) + 0.5); Derive(s, 0xbc); BlockSync(k0 + j); } }
static double SampleForkGap(int fs, int fe)   /* how near B's centre line comes to A's anywhere past the turn-off and before the join */
{   double mind = 1e30; int a, b;
    for (b = fs + 30; b < fe - 30; b++) for (a = fs - 50; a < fe + 50; a++) { double dx = g_c.frameB[b].x - g_c.frame[a].x, dz = g_c.frameB[b].z - g_c.frame[a].z, d = sqrt(dx * dx + dz * dz); if (d < mind) mind = d; }
    return mind; }
static void SampleEdges(int k0, int k1)   /* the course's default road edge (user, 2026-11-26: "the default side curb should be gravel please and it should have a white stripe splitting the road
                                              from the gravel" - the photo): GRAVEL EDGE on every country side - not streets (buildings from P0), concrete, a bridge or a junction */
{   int k, hh, sd, n = 0, na = 0;
    if (!g_ra.ext) return;
    for (k = k0; k < k1 && k < g_ra.next; k++) for (hh = 0; hh < (g_c.piece[k].layout == 2 ? 2 : 1); hh++) for (sd = 0; sd < 2; sd++) {
        const RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; unsigned char *g = &g_ra.ext[k].gutter[hh][sd];
        if (C3_SideKind(&g_ra, s, k, hh, sd) != SEC_PROFILE || C3_SideBld(&g_ra, s, k, hh, sd) == 4) continue;
        if ((C3_SideCells(&g_ra, s, k, hh, sd, 9) & 1) || ((C3_ExtSideHas(&g_ra, k, hh, sd, C3_GBEACH) || C3_ExtSideHas(&g_ra, k, hh, sd, C3_GSURF)))) {
            if (!(C3_SideCells(&g_ra, s, k, hh, sd, 9) & 1) && !C3_SideWalk(&g_ra, s, k, hh, sd)) { g_ra.ext[k].cell[hh][sd][0] = (unsigned short)(RRC_BAND | RRC_GEN | 9); g_ra.ext[k].cellSet[hh][sd][0] = 0; }   /* (a beach's side: its verge sand, no gravel - user, 2026-11-29 "the safety rails have asphalt underneath they need sand") */ *g = (unsigned char)((*g & ~(7 << 2) & ~3 & ~(3 << 5)) | 2 | 0x80); g_ra.ext[k].lift[hh][sd][0] = 0; continue; }   /* (a sand path: flush, the white line, no gravel strip - user, 2026-11-28 "half sand and half ashaplt"; its sand barrier: course3d.h C3_SandBarrier) */
        if (C3_SideCells(&g_ra, s, k, hh, sd, C3_GCONCRETE) & 1 || C3_SideCells(&g_ra, s, k, hh, sd, C3_GBRIDGE) & 1 || (C3_SideCells(&g_ra, s, k, hh, sd, C3_GSIDEST) | C3_SideCells(&g_ra, s, k, hh, sd, C3_GTLIGHTS) | C3_SideCells(&g_ra, s, k, hh, sd, C3_GSTOP)) & 1) continue;
        {   int tr = C3_SideCells(&g_ra, s, k, hh, sd, 0) | C3_SideCells(&g_ra, s, k, hh, sd, C3_GFOREST) | C3_SideCells(&g_ra, s, k, hh, sd, C3_GDUFF);   /* (the trees' sides: REDWOOD, FOREST, DUFF - P0 / P1) */
            (void)tr; *g =   /* (GRAVEL EDGE by the trees too - no ASPHALT EDGE: user note 2026-11-27) */ (unsigned char)((*g & ~(7 << 2) & ~3 & ~(3 << 5)) | 4 << 2 | 2 | 3 << 5 | 0x80); }
        g_ra.ext[k].lift[hh][sd][0] = 0; n++;
        if (!g_ra.ext[k].cell[hh][sd][0] && !C3_SideWalk(&g_ra, s, k, hh, sd)) { g_ra.ext[k].cell[hh][sd][0] = (unsigned short)(RRC_BAND | RRC_GEN | C3_GGRAVEL); g_ra.ext[k].cellSet[hh][sd][0] = 0; }   /* (gravel, not duff: user, 2026-11-27 "apply the gravel by default on this map") */   /* (an unpainted verge: the course's own picture is sand - user: "no sand at all" - needle duff) */ }
    LOG("sample: road edges on %d sides - %d of them ASPHALT EDGE (the trees), the rest GRAVEL EDGE", n, na); }
/* the verges gravel (user, 2026-11-27: "apply the gravel by default on this map please, feel free to replace the duffs you put there on curb and verge"): every verge cell
   painted REDWOOD DUFF (the sample's, a rail's fence gone) GRAVEL instead, flush - no kerb (ASPHALT EDGE kept), no lift.  Sample course (after SampleEdges) and CE_GRAVELVERGE
   (the saved course as it is - its edits kept) */
static int SampleVergeGravel(int k0, int k1)
{   int k, hh, sd, n = 0, na = 0; unsigned short d = (unsigned short)(RRC_BAND | RRC_GEN | C3_GDUFF), gv = (unsigned short)(RRC_BAND | RRC_GEN | C3_GGRAVEL);
    if (!g_ra.ext) return 0;
    for (k = k0; k < k1 && k < g_ra.next && k < g_c.n; k++) for (hh = 0; hh < 2; hh++) for (sd = 0; sd < 2; sd++) { RrcExtra *x = &g_ra.ext[k]; int hit = 0;
        if (x->cell[hh][sd][0] == d && !x->cellSet[hh][sd][0]) { x->cell[hh][sd][0] = gv; hit = 1; }
        /* (band[0] is P0, not the verge - CellVal: it turned P0's duff into gravel too, put back by SampleTidy's CE_DUFFFROM) */
        if (((x->gutter[hh][sd] >> 2) & 7) == 5) { x->gutter[hh][sd] = (unsigned char)((x->gutter[hh][sd] & ~(7 << 2) & ~3 & ~(3 << 5)) | 4 << 2 | 2 | 3 << 5 | 0x80); na++; }   /* (an ASPHALT EDGE: GRAVEL EDGE - user note 2026-11-27 "remove asphalt") */
        if (hit) { unsigned char *g = &x->gutter[hh][sd]; int ks = (*g >> 2) & 7; if (ks != 4 && ks != 5) *g = (unsigned char)((*g & ~(7 << 2)) | 4 << 2); x->lift[hh][sd][0] = 0; n++; } }
    LOG("verge gravel: %d sides' verges DUFF -> GRAVEL (flush), %d ASPHALT EDGE -> GRAVEL EDGE", n, na); return n; }
/* the whole course one climb (user, 2026-11-27: "ramp up the entire course to be one massive hill please? from start to end and mayhbe some dips here and there"): every piece
   from k0 to k1 rises dh more (hill: the height's change over a piece, 662 units long - 20 is a 3 % grade, ~100 000 units from the start to level 5's finish), a split piece's
   B as much (the fork joins A at its height); then nd dips of ~2500 down and back up, each on single road only (a split piece's B would part from A) */
static void SampleRamp(int k0, int k1, int dh, int nd)
{   int k, d, n = 0, nb = 0;
    for (k = k0; k < k1 && k < g_c.n; k++) { RoadSection *a = &g_c.piece[k].halfA; int old = a->hill; a->hill = dh; Derive(a, 0xbc); n++;   /* (a straight line up: every piece the same
                                                                     rise - the course's own rolling hills gone, user note 2026-11-27 "This is like a sin wave ... it should be just a linear line upwards") */
        if (g_c.piece[k].layout == 2) { RoadSection *b = &g_c.piece[k].halfB; b->hill += dh - old; Derive(b, 0xbc); nb++; } BlockSync(k); }   /* (B: its own hills on A's - the fork's B as hilly as it was, joining A) */
    for (d = 0; d < nd; d++) { int P = 100, at = k0 + (int)((k1 - k0) * (0.2 + 0.6 * d / (nd > 1 ? nd - 1 : 1))), j, ok = 0;
        for (; at + P < k1 && !ok; at += 10) { ok = 1; for (j = -4; j < P + 4 && ok; j++) if (at + j < 0 || at + j >= g_c.n || g_c.piece[at + j].layout == 2 || (at + j > 0 && g_c.piece[at + j - 1].layout == 2)) ok = 0; }
        if (ok) { at -= 10; SampleHill(at, P, -80); LOG("ramp: a dip at %d..%d", at, at + P); } }   /* (~2500 down and back up) */
    LOG("ramp: %d pieces +%d each (%d of B), %d dips", n, dh, nb, nd); }
/* the redwoods on to the start (user, 2026-11-27: "extend the redwood forest out closer to the start position please"): REDWOOD on P0 .. P3 of both sides from k0 to k1
   where nothing is painted yet (the course's own picture) - the verges as they are */
static void SampleRedwoodStart(int k0, int k1)
{   int k, sd, c, n = 0;
    if (!g_ra.ext) return;
    if (k0 < 0) k0 = 0;
    for (sd = 0; sd < 2; sd++) for (c = 1; c <= 4; c++) for (k = k0; k < k1 && k < g_ra.next && k < g_c.n; ) {   /* (painted in runs) */
        int e = k;
        for (; e < k1 && e < g_ra.next && e < g_c.n; e++) { unsigned short *set, *vp = CellVal(&g_ra.ext[e], 0, sd, c, &set); unsigned v = *vp; int gi = (v & (RRC_BAND | RRC_GEN | RRC_TEXG | RRC_CAT5)) == (RRC_BAND | RRC_GEN) ? (int)(v & 0xff) : -1;   /* (any ground
                                                                     but REDWOOD, water, a hole or a bridge: REDWOOD - user, 2026-11-27 "make the redwoods at the start line") */
            if (!((v == 0 && !*set) || (gi > 0 && gi != 1 && gi != 2 && gi != 3 && gi != 14))) break; }
        if (e > k) { SamplePaint(2, "REDWOOD", k, e - k, 0, sd, c); n += e - k; k = e; } else k++; }
    LOG("redwood start: %d cells %d..%d REDWOOD", n, k0, k1); }
/* every level's finish put where the course's own marker (kindArg 7, the level) is (user, 2026-11-27 "fix it so theres a L1-L5 please for sierra nevada": a course ported
   1:1 onto another track's originals kept its markers, but a finish is on the piece made from the track's original finish piece (CourseSet; the game: road\course_edit.c
   MapFinishes) - so levels 1..4 finished where Sierra Nevada's did and level 5, whose original lies past the course's last, nowhere).  PlanFinishAt gives the pieces the
   originals that put it there; the far ones first, again while one had to wait for another (their order is the track's).  1 = every marker has its finish */
static int FinishesAtMarkers(void)
{   int mk[5], i, k, pass, left = 0;
    for (i = 0; i < 5; i++) mk[i] = -1;
    for (k = 0; k < g_c.n; k++) { const RoadSection *q = &g_c.piece[k].halfA; int l = q->kindArg[1]; if (q->kindArg[0] == 7 && l >= 1 && l <= 5 && mk[l - 1] < 0) mk[l - 1] = k; }
    for (i = 0; i < 5; i++) { if (g_lvFin0[i] < 0) { g_lvFin[i] = -1; continue; } for (k = 0; k < g_c.n && g_src[k] < g_lvFin0[i]; k++) ; g_lvFin[i] = k < g_c.n ? k : -1; }   /* (as the pieces' originals have them: CourseSet) */
    LOG("finishes: markers %d %d %d %d %d, now %d %d %d %d %d (the track's originals %d %d %d %d %d of %d)", mk[0], mk[1], mk[2], mk[3], mk[4], g_lvFin[0], g_lvFin[1], g_lvFin[2], g_lvFin[3], g_lvFin[4],
        g_lvFin0[0], g_lvFin0[1], g_lvFin0[2], g_lvFin0[3], g_lvFin0[4], g_n0);
    for (pass = 0; pass < 10; pass++) { int done = 0; left = 0; g_finFreeForks = pass >= 5;   /* (the forks made here kept on their originals first; a finish they bar: with them free) */
        for (i = 4; i >= 0; i--) { if (mk[i] < 0 || g_lvFin[i] == mk[i]) continue;
            if (PlanFinishAt(i + 1, mk[i]) && g_lvFin[i] == mk[i]) done++; else { left++; LOG("finishes: level %d not at %d (%s)", i + 1, mk[i], g_status); } }
        if (!left) break; if (!done) { if (pass >= 5) break; pass = 4; } }
    g_finFreeForks = 0;
    for (i = 0; i < 5; i++) if (g_pEnd >= 0 && g_lvFin[i] > PlanLast()) { LOG("finishes: the plan's end (%d) before level %d's finish - the whole course shown", g_pEnd, i + 1); g_pEnd = -1; }   /* (user, 2026-11-27 "i checked
                                                      the big plan i still cant see the L4 or L5 End point": the course came with City's "being built to piece 48" - the plan drew
                                                      the road to its last fork only, no finish past it; a ported course is a whole road) */
    LOG("finishes: L1 %d  L2 %d  L3 %d  L4 %d  L5 %d%s", g_lvFin[0], g_lvFin[1], g_lvFin[2], g_lvFin[3], g_lvFin[4], left ? " - not every marker has its finish" : "");
    return !left; }
/* another track's course onto this one (user, 2026-11-27: "move this map to the sierra nevada level now and restore the city level back to the original"): the course file
   `path` (track h.track's) laid on the open track - record i made from this track's original piece (i - its start + this track's start: the starts on each other, clamped
   to the originals), its sections (from RRC_FROM: the road, its sides, the level markers ...) and extras as the file has them; the finishes then from its own level markers
   (kindArg 7).  Its settings: traffic, snow; the horizon and the vehicles left out this track's own (another track's variants).  fs: the course's start piece in the file */
static int FinishesAtMarkers(void);
static int PortFrom(const char *path, int fs)
{   FILE *f = fopen(path, "rb"); RrcHeader h; RrcPiece *r = NULL; RrcExtra *x = NULL; RoadPiece *pc; int *sr, i, ok = 0;
    if (!f) { LOG("port: cannot open %s", path); return 0; }
    if (fread(&h, sizeof h, 1, f) == 1 && h.magic == RRC_MAGIC && h.version >= 2 && h.version <= RRC_VERSION && h.secSize == RRC_SECSIZE && h.n > 0 && h.n < 65536
        && (r = (RrcPiece *)malloc(sizeof(RrcPiece) * h.n)) != NULL && fread(r, sizeof(RrcPiece), h.n, f) == (size_t)h.n && (x = (RrcExtra *)calloc(h.n, sizeof(RrcExtra))) != NULL) {
        unsigned xs = RrcExtraSize(h.version); if (fread(x, xs, h.n, f) == (size_t)h.n) { RrcExtraWiden(x, h.n, xs); ok = 1; } }
    fclose(f);
    if (!ok) { LOG("port: %s is not a course file", path); free(r); free(x); return 0; }
    pc = (RoadPiece *)malloc(sizeof(RoadPiece) * h.n); sr = (int *)malloc(sizeof(int) * h.n);
    if (!pc || !sr) { free(pc); free(sr); free(r); free(x); return 0; }
    {   int cap = g_n0 - 1, o2;   /* (this track's own forks out of the way: every record on an original piece before its first split - the game can't take pieces out of a split
                                    block (road\course_edit.c rr_CourseEditMap), and a split original under the course came back as a fork whose B crossed A: user, 2026-11-27) */
        if (getenv("CE_PORTCAP")) for (o2 = 0; o2 < g_n0; o2++) if (g_ext[o2].layout == 2) { cap = o2 - 8 > 0 ? o2 - 8 : 0; break; }   /* (tests only: put in, it crashed the game / finished early) */
        for (i = 0; i < h.n; i++) { int o = i - fs + g_start0; if (o < 0) o = 0;
            if (getenv("CE_PORTSPREAD") && i > fs) o = g_start0 + (int)((double)(i - fs) * (cap - g_start0) / (h.n - fs));   /* (spread: every block before the first split as much longer) */
            if (o > cap) o = cap; sr[i] = o; pc[i] = g_ext[o]; }
        LOG("port: records on this track's originals 0 .. %d (its first split at %d)", cap, cap < g_n0 - 1 ? cap + 8 : -1); }
    CourseSet(h.n, pc, sr);
    for (i = 0; i < h.n && i < g_c.n; i++) {
        if (r[i].used & 1) memcpy((unsigned char *)&g_c.piece[i].halfA + RRC_FROM, r[i].a + RRC_FROM, RRC_SECSIZE - RRC_FROM);
        if (0 && g_ext[sr[i]].layout == 2 && !(r[i].spare[1] & 1)) {   /* (kept, not used: the track's own forks are taken out now - g_optNoTrackForks) */   /* (this track's own fork - the game keeps its split blocks: B as the original has it against A, its curve and
                                                                     hill A's new ones plus the original's difference, so B lies beside A as the track made it - user, 2026-11-27 "the road forks
                                                                     should not overlap": with the file's A and the original's B it crossed A) */
            const RoadPiece *op = &g_ext[sr[i]]; RoadSection *b = &g_c.piece[i].halfB; *b = op->halfB; g_c.piece[i].layout = 2;
            b->curve = g_c.piece[i].halfA.curve + (op->halfB.curve - op->halfA.curve); b->hill = g_c.piece[i].halfA.hill + (op->halfB.hill - op->halfA.hill); Derive(b, 0xb8); Derive(b, 0xbc); }
        else g_c.piece[i].layout = (r[i].spare[1] & 1) ? 2 : g_c.piece[i].layout == 2 ? 0 : g_c.piece[i].layout;   /* (the editor's forks; the file's own track's split pieces made again below) */
        if ((r[i].used & 2) || (r[i].spare[1] & 1)) memcpy((unsigned char *)&g_c.piece[i].halfB + RRC_FROM, r[i].b + RRC_FROM, RRC_SECSIZE - RRC_FROM);
        if (g_ra.ext && i < g_ra.next) g_ra.ext[i] = x[i]; }
    g_c.start = fs;
    for (i = 0; i < 5; i++) g_lvFin[i] = -1;
    for (i = 0; i < g_c.n; i++) { const RoadSection *q = &g_c.piece[i].halfA; int l = q->kindArg[1]; if (q->kindArg[0] == 7 && l >= 1 && l <= 5 && g_lvFin[l - 1] < 0) g_lvFin[l - 1] = i; }
    if (h.spare[1] > 0 && h.spare[1] <= g_c.n + 1) g_pEnd = h.spare[1] - 1;
    g_optTraffic = h.spare[2]; g_optSnow0 = h.spare[3]; g_optSnow1 = h.spare[4]; g_optHorizon = 0; g_optCars = 0; g_optNoTrackForks = 1;   /* (this track's own forks out: CeUnsplitTrack) */
    C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame; for (i = 0; i < g_c.n; i++) BlockSync(i);
    {   int a = -1, nf = 0;   /* the file's own track's forks (B halves, no editor mark): made again here as the editor's (PlanForkRange) - forks the game makes on any track */
        for (i = 0; i <= h.n && i <= g_c.n; i++) { int b = i < h.n && i < g_c.n && (r[i].used & 2) && !(r[i].spare[1] & 1); if (b && a < 0) a = i; if (!b && a >= 0) { int okf = i - a > 40 && PlanForkRange(a, i); if (okf) PlanFlattenAt(a + (i - a) / 2); LOG("port: its track's fork %d..%d made again: %s", a, i - 1, okf ? "yes" : g_status); nf += okf; a = -1; } }
        if (nf) { C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame; } }
    g_dirty = 1; g_meshDirty = 1;
    FinishesAtMarkers();
    LOG("port: %s (track %d, %d pieces) onto track %d (%d originals, start %d): start %d, finishes %d %d %d %d %d", path, h.track, h.n, g_track, g_n0, g_start0, g_c.start, g_lvFin[0], g_lvFin[1], g_lvFin[2], g_lvFin[3], g_lvFin[4]);
    free(r); free(x); return 1; }
/* the mountain past level 1 (user, 2026-11-27: "fill up the entire map please. i want more snow like terrain the further we go up the mountain. also more cliff face like
   turns the further up we go and less terrain and tree like types of turns"): from level 1's finish to level 5's, four zones - level 2 the forest (firs, redwood groves,
   meadows), level 3 the treeline (thinning firs, granite scree, the first snow, cliffs inside the turns), level 4 rock and snow (cliffs inside the turns, a few firs outside),
   level 5 the snowfields (snow, scree, cliffs inside every turn).  The turns S-bends, tighter up the mountain (single road only); the inside of a turn its cliff close to
   the road (P0 .. P2 narrowed), the outside its guard rail (SampleRails, after) */
static unsigned SampleH(unsigned a, unsigned b) { unsigned h = a * 2654435761u ^ b * 2246822519u ^ 0x9e3779b9u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h; }
static int SampleSplitIn(int k0, int n) { int j; for (j = -4; j < n + 4; j++) if (k0 + j < 0 || k0 + j >= g_c.n || g_c.piece[k0 + j].layout == 2) return 1; return 0; }
static void SampleMountains(int F, int L2, int L3, int L4, int L5, int snow0)
{   static const char *const nm[] = { "original", "FOREST", "REDWOOD", "REDWOOD DUFF", "SCREE", "SNOW", "CLIFF" }; enum { OR, FO, RW, DU, SC, SN, CL };
    int k, sd, c, nb = 0, nn = 0; unsigned char (*code)[2][5] = (unsigned char (*)[2][5])calloc((size_t)g_c.n + 1, sizeof *code); signed char *in = (signed char *)calloc((size_t)g_c.n + 1, 1);
    if (!code || !in || !g_ra.ext || L5 <= F) { free(code); free(in); return; }
    {   int z, k0;   /* the turns: S-bends, a straight between, tighter and closer together up the mountain */
        for (z = 0; z < 4; z++) { int a = z == 0 ? F : z == 1 ? L2 : z == 2 ? L3 : L4, b = z == 0 ? L2 : z == 1 ? L3 : z == 2 ? L4 : L5, P = z == 0 ? 110 : z == 1 ? 90 : z == 2 ? 56 : 46, gap = z == 0 ? 70 : z == 1 ? 40 : z == 2 ? 10 : 5;   /* (harder each level: past level 3 tight and one after another - user, 2026-11-27) */
            for (k0 = a + 10; k0 + P < b - 10; ) { unsigned h = SampleH((unsigned)k0, 71u); double C = (z == 0 ? 10 : z == 1 ? 18 : z == 2 ? 32 : 40) + (h % (z >= 2 ? 9 : 7));
                if (SampleSplitIn(k0, P)) { k0 += 20; continue; }
                SampleBend(k0, P, (h >> 8) & 1 ? C : -C); nb++; k0 += P + gap + (int)((h >> 12) % 20); } } }
    for (k = F; k < L5 && k + 1 < g_c.n; k++) { float a0[3], a1[3], b0[3], b1[3]; double dl, dr;   /* the inside of each turn (its shorter edge) */
        if (abs(g_c.piece[k].halfA.curve) < 14 || g_c.piece[k].layout == 2) continue;
        C3_PointF(&g_c, g_c.frame, k, -800, 0, a0); C3_PointF(&g_c, g_c.frame, k + 1, -800, 0, a1); C3_PointF(&g_c, g_c.frame, k, 800, 0, b0); C3_PointF(&g_c, g_c.frame, k + 1, 800, 0, b1);
        dl = (a1[0] - a0[0]) * (a1[0] - a0[0]) + (a1[2] - a0[2]) * (a1[2] - a0[2]); dr = (b1[0] - b0[0]) * (b1[0] - b0[0]) + (b1[2] - b0[2]) * (b1[2] - b0[2]);
        in[k] = dl < dr ? 1 : 2; }
    for (k = F; k < L5; k++) for (sd = 0; sd < 2; sd++) {   /* each cell's ground: by zone, a patch's dice (24 pieces), the inside of a turn */
        unsigned h = SampleH((unsigned)(k / 24), (unsigned)sd * 7 + 3), h2 = SampleH((unsigned)(k / 9), (unsigned)sd * 13 + 5); int r = (int)(h % 100), r2 = (int)(h2 % 100), inside = in[k] == sd + 1;
        double t; unsigned char *q = code[k][sd]; int sn = k >= snow0;   /* (sn: the snow falls from here) */
        if (k < L2) { t = (double)(k - F) / (L2 - F);   /* level 2: the forest */
            if (r < 22) { q[1] = DU; q[2] = RW; q[3] = RW; q[4] = RW; } else if (r < 40) { q[1] = OR; q[2] = OR; q[3] = FO; q[4] = FO; } else { q[1] = DU; q[2] = FO; q[3] = FO; q[4] = FO; }
            if (inside && t > 0.6 && r2 < 30) q[4] = CL; }
        else if (k < L3) { t = (double)(k - L2) / (L3 - L2);   /* level 3: the treeline */
            q[1] = r2 < 40 + 40 * t ? SC : DU; q[2] = r < 70 - 40 * t ? FO : SC; q[3] = r < 80 - 50 * t ? FO : SC; q[4] = FO;
            if (sn && r2 < 15 + 50 * t) { q[3] = SN; q[4] = SN; } if (inside) q[4] = CL; }
        else if (k < L4) { t = (double)(k - L3) / (L4 - L3);   /* level 4: rock and snow */
            q[1] = SC; q[2] = r2 < 55 - 30 * t ? SC : SN; q[3] = SN; q[4] = SN;
            if (!inside && r < 30 - 20 * t) { q[2] = FO; q[3] = FO; } if (inside || r < 25) q[4] = CL; }
        else {   /* level 5: the snowfields */
            q[1] = r2 < 15 ? SC : SN; q[2] = SN; q[3] = SN; q[4] = inside || r < 45 ? CL : SN; }
        q[0] = 0; }
    for (sd = 0; sd < 2; sd++) for (c = 1; c <= 4; c++) for (k = F; k < L5; ) { int e = k, v = code[k][sd][c];   /* painted in runs */
        while (e < L5 && code[e][sd][c] == v) e++;
        if (!SampleSplitIn(k, 0) || e - k > 8) SamplePaint(v == CL ? 5 : 2, nm[v], k, e - k, 0, sd, c);
        nn++; k = e; }
    {   int nw = 0, nd = 0; TerrBegin();   /* the inside of a turn: P0 .. P2 narrow - the cliff (P3) close to the road */
        for (k = F; k < L5; k++) for (sd = 0; sd < 2; sd++) if (code[k][sd][4] == CL && in[k] == sd + 1 && g_c.piece[k].layout != 2 && TerrRec(k)) {
            double ve = VtxOut(k, sd, 1); VtxOutSet(k, sd, 2, ve + 110); VtxOutSet(k, sd, 3, ve + 170); VtxOutSet(k, sd, 4, ve + 230); BlockSync(k); nw++; }
        for (k = L3; k < L5; k++) for (sd = 0; sd < 2; sd++) if (in[k] && in[k] != sd + 1 && g_c.piece[k].layout != 2 && TerrRec(k)) {   /* the outside of a turn past level 3: the ground
                                                                     falls away beyond P0 - a cliff edge (its guard rail: SampleRails), deeper up the mountain (user, 2026-11-27 "more cliff edges past level 3-4") */
            int deep = k < L4 ? 1400 : 2400; VtxAdd(k, sd, 3, -deep / 4); VtxAdd(k, sd, 4, -deep); BlockSync(k); nd++; }
        TerrEnd(); LOG("mountains: %d turn sides narrowed to their cliffs, %d dropping away", nw, nd); }
    LOG("mountains: %d..%d - %d S-bends, %d runs painted (L2 %d, L3 %d, L4 %d)", F, L5, nb, nn, L2, L3, L4);
    free(code); free(in); }
/* the mountain filled in (user note 2026-11-27, piece 4560: "the cliff terrain here has way too many gaps ... also there should be some trees up here in teh mountains ...
   also you can have less empty space in p0-p4"), levels 4 and 5's stretch L3 .. L5 of the saved course:
   - the cliffs (P3 CLIFF) one rock wall along a side: runs less than MF_GAP pieces apart joined (not across a side that drops away - the outside of a turn), a run
     shorter than MF_MIN left alone on its side taken out (snow / scree) - their ends rise out of the ground in the game (course3d.h C3_CLIFFEASE);
   - firs: FOREST on P3 (its wall of trees and the trees before it) in patches where no cliff stands, here and there on P2 too;
   - P0 .. P2 narrow everywhere (the verge's edge + MF_W to P2's, a cliff's side MF_WC as SampleMountains made it), eased along the road - the cliffs, the trees and the
     drops close to the road, no wide empty shelf */
#define MF_GAP 60
#define MF_MIN 16
#define MF_W 520.0
#define MF_WC 230.0
static void SampleMountainFill(int L3, int L4, int L5)
{   unsigned short cl = (unsigned short)(RRC_BAND | RRC_GEN | C3_GCLIFF); int k, sd, nj = 0, nx = 0, nt = 0, nw = 0;
    char (*cf)[2] = (char (*)[2])calloc((size_t)g_c.n + 2, sizeof *cf), (*tr)[2] = (char (*)[2])calloc((size_t)g_c.n + 2, sizeof *tr); signed char *in = (signed char *)calloc((size_t)g_c.n + 2, 1);
    double (*tg)[2] = (double (*)[2])calloc((size_t)g_c.n + 2, sizeof *tg);
    if (!cf || !tr || !in || !tg || !g_ra.ext || L5 <= L3 || L5 > g_c.n || L5 > g_ra.next) { free(cf); free(tr); free(in); free(tg); return; }
    for (k = L3; k < L5 && k + 1 < g_c.n; k++) { float a0[3], a1[3], b0[3], b1[3]; double dl, dr;   /* the inside of each turn (as SampleMountains) */
        if (abs(g_c.piece[k].halfA.curve) < 14 || g_c.piece[k].layout == 2) continue;
        C3_PointF(&g_c, g_c.frame, k, -800, 0, a0); C3_PointF(&g_c, g_c.frame, k + 1, -800, 0, a1); C3_PointF(&g_c, g_c.frame, k, 800, 0, b0); C3_PointF(&g_c, g_c.frame, k + 1, 800, 0, b1);
        dl = (a1[0] - a0[0]) * (a1[0] - a0[0]) + (a1[2] - a0[2]) * (a1[2] - a0[2]); dr = (b1[0] - b0[0]) * (b1[0] - b0[0]) + (b1[2] - b0[2]) * (b1[2] - b0[2]);
        in[k] = dl < dr ? 1 : 2; }
    for (k = L3; k < L5; k++) for (sd = 0; sd < 2; sd++) { unsigned short *set, *v = CellVal(&g_ra.ext[k], 0, sd, 4, &set); cf[k][sd] = *v == cl; }
    for (sd = 0; sd < 2; sd++) {   /* the cliffs: joined, the short ones out */
        int a, e, j;
        for (k = L3; k < L5; k++) if (cf[k][sd] == 1 && (k + 1 >= L5 || !cf[k + 1][sd])) {   /* a run's last piece: on to the next run, if near and no drop / split between */
            int ok = 1; for (e = k + 1; e < L5 && !cf[e][sd]; e++) ;
            if (e >= L5 || e - k - 1 > MF_GAP || e - k - 1 < 1) continue;
            for (j = k + 1; j < e && ok; j++) if ((in[j] && in[j] != sd + 1) || g_c.piece[j].layout == 2) ok = 0;
            if (ok) { for (j = k + 1; j < e; j++) cf[j][sd] = 2; nj++; } }
        for (k = L3; k < L5; k = e) { e = k + 1; if (!cf[k][sd]) continue; a = k; while (e < L5 && cf[e][sd]) e++;
            if (e - a < MF_MIN) { for (j = a; j < e; j++) cf[j][sd] = cf[j][sd] == 1 ? 3 : 0; nx++; } }
        for (k = L3; k < L5; k = e) { int v = cf[k][sd]; e = k + 1; while (e < L5 && cf[e][sd] == v) e++;   /* painted in runs: 2 = a cliff now, 3 = none any more */
            if (v == 2) SamplePaint(5, "CLIFF", k, e - k, 0, sd, 4); else if (v == 3) SamplePaint(2, k < L4 ? "SCREE" : "SNOW", k, e - k, 0, sd, 4); }
        for (k = L3; k < L5; k++) cf[k][sd] = cf[k][sd] == 1 || cf[k][sd] == 2; }
    for (k = L3; k < L5; k++) for (sd = 0; sd < 2; sd++) {   /* the firs: a patch's dice (20 pieces) - more on level 4's stretch than on level 5's snowfields */
        unsigned h = SampleH((unsigned)(k / 20), (unsigned)sd * 11 + 29); int r = (int)(h % 100), r2 = (int)((h >> 9) % 100);
        if (cf[k][sd] || g_c.piece[k].layout == 2) continue;
        if (r < (k < L4 ? 60 : 45)) tr[k][sd] = (char)(r2 < 35 ? 2 : 1); }   /* (1: P3; 2: P2 too) */
    for (sd = 0; sd < 2; sd++) { int e;
        for (k = L3; k < L5; k = e) { int v = tr[k][sd]; e = k + 1; while (e < L5 && tr[e][sd] == v) e++;
            if (v) { SamplePaint(2, "FOREST", k, e - k, 0, sd, 4); if (v == 2) SamplePaint(2, "FOREST", k, e - k, 0, sd, 3); nt += e - k; } } }
    {   int j; TerrBegin();   /* P0 .. P2 narrow: each side's width eased along the road (a box of 13 pieces), in from the stretch's start over 24 */
        for (k = L3; k < L5; k++) for (sd = 0; sd < 2; sd++) tg[k][sd] = cf[k][sd] ? MF_WC : MF_W;
        for (k = L3; k < L5; k++) for (sd = 0; sd < 2; sd++) { double s = 0, ve, cur, w, f; int m = 0, order[3];
            if (g_c.piece[k].layout == 2 || !TerrRec(k)) continue;
            for (j = k - 6; j <= k + 6; j++) if (j >= L3 && j < L5) { s += tg[j][sd]; m++; }
            ve = VtxOut(k, sd, 1); cur = VtxOut(k, sd, 4) - ve; w = s / (m ? m : 1);
            f = k - L3 < 24 ? (k - L3) / 24.0 : L5 - 1 - k < 24 ? (L5 - 1 - k) / 24.0 : 1; w = cur + (w - cur) * f;
            if (w > cur) { order[0] = 4; order[1] = 3; order[2] = 2; } else { order[0] = 2; order[1] = 3; order[2] = 4; }
            for (j = 0; j < 3; j++) VtxOutSet(k, sd, order[j], ve + w * (order[j] == 2 ? 0.47 : order[j] == 3 ? 0.73 : 1.0));
            BlockSync(k); nw++; }
        TerrEnd(); }
    LOG("mountain fill %d..%d: %d cliff gaps joined, %d short cliffs out, firs on %d piece sides, %d sides narrowed", L3, L5, nj, nx, nt, nw);
    free(cf); free(tr); free(in); free(tg); }
/* a fork's B apart from A (user, 2026-11-27: "The road forks should not overlap from road a and road b or get close to eachother can you make sure they are completely
   separated please"): B's own curves plus a swing out just past the fork and its mirror before the join (each a bend and its opposite: B shifted sideways, its heading
   as it was) - B runs beside A at a distance between them and meets it where it did; the side that takes it further away, the swing made stronger until B's middle
   (P past the fork .. P before the join) stays at least `want` from A's centre line everywhere (any piece of A) */
static double SampleForkMid(int fs, int fe, int P)   /* how near B's middle comes to A */
{   double mind = 1e30; int a, b;
    for (b = fs + P; b <= fe - P; b++) for (a = fs - 80; a < fe + 80; a++) { double dx, dz, d; if (a < 0 || a > g_c.n) continue; dx = g_c.frameB[b].x - g_c.frame[a].x; dz = g_c.frameB[b].z - g_c.frame[a].z; d = sqrt(dx * dx + dz * dz); if (d < mind) mind = d; }
    return mind; }
static void SampleForkSeparate(int fs, int fe, double want)
{   int n = fe - fs + 1, P = n / 4 > 70 ? 70 : n / 4, j, sg = 1, *sv = (int *)malloc(sizeof(int) * (n > 0 ? n : 1)); double g0, g = 0, gp, gm, C = 0;
    if (!sv || P < 12 || !g_c.frameB) { free(sv); return; }
    for (j = 0; j < n; j++) sv[j] = g_c.piece[fs + j].halfB.curve;
#define FS_SET(c) { for (j = 0; j < n; j++) { RoadSection *q = &g_c.piece[fs + j].halfB; q->curve = sv[j]; Derive(q, 0xb8); BlockSync(fs + j); } if (c) { SampleBendB(fs + 1, P, (c)); SampleBendB(fe - P, P, -(c)); } g_noRedraw = 0; Redraw(); g_noRedraw = 1; }
    FS_SET(0); g0 = SampleForkMid(fs, fe, P);
    FS_SET(6); gp = SampleForkMid(fs, fe, P); FS_SET(-6); gm = SampleForkMid(fs, fe, P); sg = gp >= gm ? 1 : -1;
    for (C = 4; C <= 60; C += 4) { FS_SET(sg * C); g = SampleForkMid(fs, fe, P); if (g >= want) break; }
#undef FS_SET
    LOG("fork %d..%d apart: B's middle %.0f from A (was %.0f) - swings of %+.0f over %d pieces", fs, fe, g, g0, sg * C, P);
    free(sv); }
/* tidy after the notes (user, 2026-11-27): a fork's B no footpaths ("theres no foot traffic going here") - its verges flush GRAVEL; the ground between a fork's
   roads the forest ("replace the green grass here with just more of the trees from the right hand side fork") - FOREST on A's and B's inner sides; no trails ("i hate
   these left hand side foot tracks ... remove it") - every TRAIL verge GRAVEL */
static int SampleFillEmpty(const char *name, int k0, int k1, int sd, int c)   /* ground `name` on cell c of side sd (half A) of pieces k0 .. k1 - 1 where nothing is painted; the cells done */
{   int k, n = 0; if (!g_ra.ext) return 0;
    for (k = k0; k < k1 && k < g_c.n && k < g_ra.next; ) { int e = k;
        for (; e < k1 && e < g_c.n && e < g_ra.next; e++) { unsigned short *set, *v = CellVal(&g_ra.ext[e], 0, sd, c, &set); if (*v || *set) break; }
        if (e > k) { SamplePaint(2, name, k, e - k, 0, sd, c); n += e - k; k = e; } else k++; }
    return n; }
static void SampleTidy(void)
{   int k, hh, sd, a = -1, nt = 0, nf = 0; unsigned short tr = (unsigned short)(RRC_BAND | RRC_GEN | 23), gv = (unsigned short)(RRC_BAND | RRC_GEN | C3_GGRAVEL);
    if (!g_ra.ext) return;
    for (k = 0; k < g_c.n && k < g_ra.next; k++) for (hh = 0; hh < 2; hh++) for (sd = 0; sd < 2; sd++) { RrcExtra *x = &g_ra.ext[k];
        if (x->cell[hh][sd][0] == tr) { x->cell[hh][sd][0] = gv; x->cellSet[hh][sd][0] = 0;
            { unsigned char *g = &x->gutter[hh][sd]; int ks = (*g >> 2) & 7; if (ks != 4 && ks != 5) *g = (unsigned char)((*g & ~(7 << 2)) | 4 << 2); } nt++; } }
    for (k = 0; k <= g_c.n; k++) { int sp = k < g_c.n && g_c.piece[k].layout == 2;
        if (sp && a < 0) a = k;
        if (!sp && a >= 0) { int n = k - a, fi = C3_FitInner(&g_c, a + n / 2, 0), ia = fi >= 0 ? fi : 1, ib = !ia;
            g_fpFlat = 1; SamplePaint(4, "GRAVEL", a, n, 1, 0, 0); SamplePaint(4, "GRAVEL", a, n, 1, 1, 0); g_fpFlat = 0;
            SampleCells(2, "FOREST", a, n, 0, ia, 1, 4); SampleCells(2, "FOREST", a, n, 1, ib, 1, 4);
            LOG("tidy: fork %d..%d - B's verges gravel, FOREST between the roads (A's %s, B's %s)", a, k - 1, ia ? "right" : "left", ib ? "right" : "left"); nf++; a = -1; } }
    {   int nw = 0, c;   /* no water on the right from the bridge to past the lake: grass (the course's own ground) - user notes 2026-11-27 "just remove the water on the right hand side
                            here ... and fill it up with grass terrain", "remove teh water here too", "grass over water?".  Through CellVal: the verge is cell[0], P0 .. P2 band[0 .. 2],
                            P3 cell[1] - the first pass read cell[..][c] and missed the bands */
        for (k = 860; k < 1300 && k < g_c.n && k < g_ra.next; k++) for (hh = 0; hh < 2; hh++) for (c = 0; c <= 4; c++) { unsigned short *set, *v = CellVal(&g_ra.ext[k], hh, 1, c, &set); unsigned gi;
            if ((*v & (RRC_BAND | RRC_GEN | RRC_TEXG | RRC_CAT5)) != (RRC_BAND | RRC_GEN)) continue; gi = *v & 0xff;
            if (gi == 1 || gi == 2 || gi == 14) { *v = 0; *set = 0; nw++; } }
        LOG("tidy: %d water / hole cells on the right (860..1300) grass", nw); }
    {   /* the bare stretch filled (user note 2026-11-27 "why is there no p0,p1,p2,p3,p4 etc here can you fill this in please" - 770 .. 1046: nothing painted past the verge, the
           ground ended in the open): FOREST where nothing is painted - the left P0 .. P3, the right P0 .. P3 to 860 and P3 (its wall of trees) on to 1300, its P0 .. P2 grass */
        int c, nf2 = 0;
        for (c = 1; c <= 4; c++) nf2 += SampleFillEmpty("FOREST", 770, 1300, 0, c);
        for (c = 1; c <= 3; c++) nf2 += SampleFillEmpty("FOREST", 770, 860, 1, c);
        nf2 += SampleFillEmpty("FOREST", 770, 1300, 1, 4);
        LOG("tidy: %d empty cells 770..1300 FOREST", nf2); }
    if (getenv("CE_DUFFFROM")) {   /* P0's needle duff back (my SampleVergeGravel took band[0] for the verge: it is P0 - the cabins' and the redwood road's duff became gravel): where the
                                      course file named there has DUFF on P0 and this one GRAVEL, DUFF again - level 1's stretch (the mountain is painted anew) */
        FILE *f = fopen(getenv("CE_DUFFFROM"), "rb"); RrcHeader h; RrcExtra *x = NULL; int nd = 0, F = g_lvFin[0] > g_c.start ? g_lvFin[0] : g_c.n - 1;
        unsigned short du = (unsigned short)(RRC_BAND | RRC_GEN | C3_GDUFF), gv2 = (unsigned short)(RRC_BAND | RRC_GEN | C3_GGRAVEL);
        if (f && fread(&h, sizeof h, 1, f) == 1 && h.magic == RRC_MAGIC && h.version == RRC_VERSION && h.n > 0 && h.n < 65536 && !fseek(f, (long)(sizeof h + sizeof(RrcPiece) * (size_t)h.n), SEEK_SET)
            && (x = (RrcExtra *)calloc(h.n, sizeof(RrcExtra))) != NULL && fread(x, sizeof(RrcExtra), h.n, f) == (size_t)h.n)
            for (k = g_c.start - 40 > 0 ? g_c.start - 40 : 0; k <= F + 6 && k < h.n && k < g_c.n && k < g_ra.next; k++) for (hh = 0; hh < 2; hh++) for (sd = 0; sd < 2; sd++)
                if (x[k].band[hh][sd][0] == du && g_ra.ext[k].band[hh][sd][0] == gv2) { g_ra.ext[k].band[hh][sd][0] = du; nd++; }
        if (f) fclose(f); free(x);
        LOG("tidy: P0 duff back on %d sides (from %s)", nd, getenv("CE_DUFFFROM")); }
    {   int nh = 0; TerrBegin();   /* grass hills on the right (user note 2026-11-27 "can you do grass hill please and grass terrain here"): two rolling hills, P0 .. P3 the course's grass */
        SampleCells(2, "original", 640, 130, 0, 1, 1, 4); SampleCells(2, "original", 640, 130, 1, 0, 1, 4); TerrBegin();   /* (inside the first fork: the gap between the roads grass - its start the forest) */
        for (k = 640; k < 770 && k < g_c.n; k++) if (TerrRec(k)) { double t = (k - 640) / 130.0, hgt = sin(3.14159265 * t * 2) * sin(3.14159265 * t * 2);
            VtxAdd(k, 1, 3, (int)(350 * hgt)); VtxAdd(k, 1, 4, (int)(1000 * hgt)); BlockSync(k); nh++; }
        TerrEnd(); LOG("tidy: grass hills on %d pieces (640..770, right)", nh); }
    LOG("tidy: %d trail verges gravel, %d forks", nt, nf); }
/* the Sierra Nevada after the notes of 2026-11-27 evening (CE_SIERRA2 - the saved course, its edits kept):
   - after each join no lanes left of the centre line (the fork's B merging back had left two there over ~12 pieces: user note "can you make these reduce to a smaller amount of
     lanes and straighten it abit") and the bends just after it halved, what they turned taken up gently further on (the road's way on the same);
   - where a side falls away (the outside of a turn past level 2: SampleMountains' drops) P2 and P3 SEA CLIFF: a rock face down to water (note "cliff face just put water there");
   - big dips and crests, one every ~330 pieces, and four huge S-bends between level 1's finish and level 3's (note "massive dips of hills up and down with signs ... on average
     the course should keep going up ... Feel free to put in massive turns") - each undone if the road then comes nearer another stretch of itself than it did; the signs are the
     game's (course3d.h C3_RoadSigns);
   - empty cells (nothing painted) past the verge filled: FOREST up to level 3's finish, SCREE / SNOW past it ("reduce empty spaces throughout the courses") */
static int SampleCellIs(int k, int sd, int c, unsigned g) { unsigned short *set, *v; if (!g_ra.ext || k < 0 || k >= g_ra.next) return 0; v = CellVal(&g_ra.ext[k], 0, sd, c, &set); return *v == (unsigned short)(RRC_BAND | RRC_GEN | g); }
static int SampleSpecialIn(int k0, int n)   /* water, a hole, a bridge, a side street near pieces k0 .. k0 + n - 1: 1 */
{   int k, sd, c;
    for (k = k0 - 6; k < k0 + n + 6; k++) { if (k < 0 || k >= g_c.n || k >= g_ra.next) return 1;
        for (sd = 0; sd < 2; sd++) for (c = 0; c <= 4; c++) if (SampleCellIs(k, sd, c, C3_GWATER) || SampleCellIs(k, sd, c, C3_GHOLE) || SampleCellIs(k, sd, c, C3_GDHOLE) || SampleCellIs(k, sd, c, C3_GBRIDGE) || SampleCellIs(k, sd, c, C3_GSIDEST)) return 1; }
    return 0; }
static void SampleFrames(void) { int i; C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame; for (i = 0; i < g_c.n; i++) BlockSync(i); }
static double SampleSelfGap(int skip)   /* how near two stretches of road A at least `skip` pieces apart come (centre lines; every third piece) */
{   double m = 1e30; int i, j;
    for (i = 0; i < g_c.n; i += 3) for (j = i + skip; j < g_c.n; j += 3) { double dx = g_c.frame[i].x - g_c.frame[j].x, dz = g_c.frame[i].z - g_c.frame[j].z, d = dx * dx + dz * dz; if (d < m) m = d; }
    return sqrt(m); }
static int SampleFinishNear(int k, int d) { int i; if (abs(k - g_c.start) < d + 40) return 1; for (i = 0; i < 5; i++) if (g_lvFin[i] >= 0 && abs(k - g_lvFin[i]) < d) return 1; return 0; }
static void SampleCurveClamp(int k0, int n) { int j; for (j = k0; j < k0 + n && j < g_c.n; j++) { RoadSection *s = &g_c.piece[j].halfA; if (s->curve > CE_MAXCURVE) s->curve = CE_MAXCURVE; if (s->curve < -CE_MAXCURVE) s->curve = -CE_MAXCURVE; Derive(s, 0xb8); BlockSync(j); } }
static void SampleSierra2(void)
{   int k, sd, nj = 0, nh = 0, nt = 0, ns = 0, nf = 0, S = g_c.start, L1 = g_lvFin[0], L2 = g_lvFin[1], L3 = g_lvFin[2], L5 = g_lvFin[4] > 0 ? g_lvFin[4] : g_c.n - 1; double gap0, lim;
    int skip = getenv("CE_S2SKIP") ? atoi(getenv("CE_S2SKIP")) : 0;   /* (tests: parts left out - 1 joins, 2 dips, 4 S-bends, 8 sea cliffs, 16 the empty cells) */
    if (!g_ra.ext || L1 <= S || L2 <= L1 || L3 <= L2) { LOG("sierra2: the course has no level finishes"); return; }
    for (k = 1; k + 40 < g_c.n && !(skip & 1); k++) if (g_c.piece[k - 1].layout == 2 && g_c.piece[k].layout != 2) {   /* each join */
        int j, sum = 0, half = 0; TerrBegin();
        for (j = k; j < k + 24; j++) if (g_c.piece[j].layout != 2 && g_c.piece[j].halfA.laneL > 0 && TerrRec(j)) { LaneSetMin(j, 0, 0, 0); BlockSync(j); nj++; }
        TerrEnd();
        for (j = k; j < k + 36 && j < g_c.n && g_c.piece[j].layout != 2; j++) { RoadSection *s = &g_c.piece[j].halfA; int c2 = s->curve / 2; sum += s->curve - c2; s->curve = c2; Derive(s, 0xb8); BlockSync(j); half++; }
        for (j = k + 36; j < k + 90 && j < g_c.n && sum; j++) { RoadSection *s = &g_c.piece[j].halfA; int add = sum / (k + 90 - j); if (g_c.piece[j].layout == 2) break; s->curve += add; sum -= add; Derive(s, 0xb8); BlockSync(j); }
        SampleCurveClamp(k, 90);
        LOG("sierra2: the join at %d - no lanes left of the centre line, %d pieces' bends halved", k, half); }
    SampleFrames(); gap0 = SampleSelfGap(160); lim = gap0 < 6000 ? gap0 : 6000;
    LOG("sierra2: the road's nearest approach to itself %.0f (kept at least %.0f)", gap0, lim);
    {   int at, dip = 1;   /* big dips and crests */
        for (at = S + 150; at + 140 < L5 - 60 && !(skip & 2); at += 330) { int k0, ok = 0, P = 120, j; int *sv = (int *)malloc(sizeof(int) * P);
            for (k0 = at; k0 < at + 120 && !ok; k0 += 8) ok = !SampleSplitIn(k0, P) && !SampleSpecialIn(k0, P) && !SampleFinishNear(k0, 40) && !SampleFinishNear(k0 + P, 40);
            if (!ok || !sv) { free(sv); continue; } k0 -= 8;
            for (j = 0; j < P; j++) sv[j] = g_c.piece[k0 + j].halfA.hill;
            SampleHill(k0, P, dip ? -95 : 95); nh++; LOG("sierra2: a %s at %d..%d", dip ? "dip" : "crest", k0, k0 + P); dip = !dip; free(sv); } }
    {   static const double zt[4] = { 0.25, 0.70, 0.30, 0.75 }; int z;   /* huge S-bends: two in level 2's stretch, two in level 3's */
        for (z = 0; z < 4 && !(skip & 4); z++) { int a = z < 2 ? L1 : L2, b = z < 2 ? L2 : L3, k0 = a + (int)((b - a) * zt[z]), P = 110, ok = 0, j, *sv = (int *)malloc(sizeof(int) * 110);
            for (; k0 < b - P - 40 && !ok; k0 += 6) ok = !SampleSplitIn(k0, P) && !SampleSpecialIn(k0, P) && !SampleFinishNear(k0, 30) && !SampleFinishNear(k0 + P, 30);
            if (!ok || !sv) { free(sv); continue; } k0 -= 6;
            for (j = 0; j < P; j++) sv[j] = g_c.piece[k0 + j].halfA.curve;
            SampleBend(k0, P, z & 1 ? -38 : 38); SampleCurveClamp(k0, P); SampleFrames();
            {   double g = SampleSelfGap(160); if (g < lim) { for (j = 0; j < P; j++) { RoadSection *s = &g_c.piece[k0 + j].halfA; s->curve = sv[j]; Derive(s, 0xb8); BlockSync(k0 + j); } SampleFrames(); LOG("sierra2: S-bend at %d undone (the road %.0f from itself)", k0, g); }
                else { nt++; LOG("sierra2: a huge S-bend at %d..%d (the road at least %.0f from itself)", k0, k0 + P, g); } }
            free(sv); } }
    {   unsigned char (*dr)[2] = (unsigned char (*)[2])calloc((size_t)g_c.n + 1, 2); int e;   /* the drops: SEA CLIFF on P2 and P3 */
        if (dr && !(skip & 8)) { for (k = L2; k < L5; k++) for (sd = 0; sd < 2; sd++) if (g_c.piece[k].layout != 2 && VtxGet(k, sd, 4) < VtxGet(k, sd, 1) - 900) dr[k][sd] = 1;
            for (sd = 0; sd < 2; sd++) for (k = L2; k < L5; k = e) { e = k + 1; if (!dr[k][sd]) continue; while (e < L5 && dr[e][sd]) e++;
                if (e - k >= 6) { SamplePaint(5, "SEA CLIFF", k, e - k, 0, sd, 3); SamplePaint(5, "SEA CLIFF", k, e - k, 0, sd, 4); ns += e - k; } }
            free(dr); } }
    {   int c;   /* the empty cells */
        for (sd = 0; sd < 2 && !(skip & 16); sd++) for (c = 1; c <= 4; c++) {
            if (sd == 1) { nf += SampleFillEmpty("FOREST", S - 30, 640, sd, c); nf += SampleFillEmpty("FOREST", 770, L3, sd, c); } else nf += SampleFillEmpty("FOREST", S - 30, L3, sd, c);   /* (the grass hills on the right, 640 .. 770, kept: user note) */
            nf += SampleFillEmpty(c == 4 ? "SNOW" : "SCREE", L3, L5 + 20, sd, c); } }
    LOG("sierra2: %d join pieces narrowed, %d dips / crests, %d huge S-bends, %d drop sides sea cliff, %d empty cells filled", nj, nh, nt, ns, nf); }
/* the coast (user, 2026-11-28: "L4 and L5 is beach / palm trees and ocean setting", Pacific Highway "start on the beach"): one side of pieces k0 .. k0 + n - 1 (half A) a beach -
   the verge a sand path, P0 and P1 BEACH (umbrellas, towels, a lifeguard tower), P2 SURF (where the waves wash in), P3 WATER (the sea on out to the horizon), the beach sloping
   down to it; the other side the land - a BOARDWALK (benches, lamps), PALMS on P0, BEACH HOUSES from P1, palms behind */
static void SampleRails(int k0, int k1); static void SampleEdges(int k0, int k1);   /* (below / above) */
static void SampleBeachSide(int k0, int n, int sea, int palms)   /* (palms 0: no palm trees - low shrubs and beach grass instead: the Peninsula, user 2026-11-29 "no tall trees in this one") */
{   int k, land = !sea;
    g_fpFlat = 1; SamplePaint(4, "SANDPATH", k0, n, 0, sea, 0); g_fpFlat = 0; SampleCells(2, "BEACH", k0, n, 0, sea, 1, 2); SamplePaint(2, "SURF", k0, n, 0, sea, 3); SamplePaint(2, "WATER", k0, n, 0, sea, 4);
    g_fpFlat = 1; SamplePaint(4, "BOARDWALK", k0, n, 0, land, 0); g_fpFlat = 0;
    if (palms) { SamplePaint(2, "PALMS", k0, n, 0, land, 1); SampleCells(2, "BEACH", k0, n, 0, land, 2, 2); SampleCells(2, "PALMS", k0, n, 0, land, 3, 4); }
    else { SamplePaint(2, "BEACH", k0, n, 0, land, 1); SampleCells(2, "BEACH", k0, n, 0, land, 2, 2); SamplePaint(2, "SHRUB", k0, n, 0, land, 3); SamplePaint(2, "GREEN SHRUB", k0, n, 0, land, 4); }
    SamplePaint(3, "BEACH HOUSES", k0, n, 0, land, 2);
    TerrBegin(); for (k = k0; k < k0 + n && k < g_c.n; k++) if (g_c.piece[k].layout != 2 && TerrRec(k)) { VtxAdd(k, sea, 3, -40); VtxAdd(k, sea, 4, -110); BlockSync(k); } TerrEnd();   /* (down to the water) */
    LOG("coast: %d..%d - the beach on the %s, beach houses on the %s", k0, k0 + n, sea ? "right" : "left", land ? "right" : "left"); }
static void ClearRange(int k0, int k1)   /* Clear course's work on pieces k0 .. k1 - 1 alone (half A; the road kept): flat terrain, nothing on it */
{   int k, side, ds, d, i; RoadSection dn;
    if (!g_ra.ext || (d = BlockDonor(k0 > 0 ? k0 : 0, 2, 0, &ds)) < 0) { LOG("clear range: no terrain to take the grass from"); return; }
    dn = g_c.piece[d].halfA; TerrBegin();
    for (k = k0 < 0 ? 0 : k0; k < k1 && k < g_c.n; k++) { RoadSection *s = &g_c.piece[k].halfA; RrcExtra *x = &g_ra.ext[k];
        if (g_c.piece[k].layout == 2 || !TerrRec(k)) continue;
        for (side = 0; side < 2; side++) { BlockSideTerrain(s, x, 0, side, &dn, ds);
            for (i = 0; i < 3; i++) { s->profile[(i * 2 + side) * 2] = (int)((side ? s->outerR : s->outerL) + (side ? 1 : -1) * (500 + 1500 * i)); s->profile[(i * 2 + side) * 2 + 1] = 0; }
            x->bld[0][side] = 0; x->walk[0][side] = 0; x->gutter[0][side] = 2; x->fac[0][side] = 0; x->edge[0][side] = 0; x->lift[0][side][0] = x->lift[0][side][1] = 0; x->cell[0][side][0] = x->cell[0][side][1] = 0; }
        if (s->kind != SEC_PROFILE) { s->kind = SEC_PROFILE; Derive(s, 0x3c); }
        s->kindFlags &= ~0x20; s->rowN = 0; s->spriteN = 0; x->forest[0] = 0; BlockSync(k); }
    TerrEnd(); }
/* Pacific Highway, the user's notes of 2026-11-29 (CE_PCHNOTES = the path to save to): on the course as it is - the beach at the start a boardwalk on the sea side ("just make this
   more wooden side walk please"), cliffs behind the beach houses ("maybe do sand cliffs or somethign behind the houses here?", "this is completely blank, it needs a cliff here");
   three beach towns on the original road ("Can you make this a beach town please much the same as the beach with water, and intersections on the left", "More beach town please") -
   the beach on the right, the houses on the left with a cliff behind them, every 24 pieces a side street off to the left with a stop sign */
static void SampleHillsBehind(int k0, int n, int sd)   /* behind a beach's houses (user, 2026-11-29: "i dont like it, can you do something else not a cliff ... maybe just do more
                                                           sand hills, grass hills?"): P2 sand dunes rising, past P2 grass on the hills' top - rolling, a hill now and then */
{   int k, a = SamplePaint(2, "DUNES", k0, n, 0, sd, 3), b = SamplePaint(5, "CLIFF", k0, n, 0, sd, 4);   /* (past P2 a low cliff, green on top - course3d.h: "i shouldnt be able to see empty space") */
    TerrBegin(); for (k = k0; k < k0 + n && k < g_c.n; k++) if (g_c.piece[k].layout != 2 && TerrRec(k)) { double t = k * 0.045, hh = 700 + 550 * sin(t) + 300 * sin(t * 2.7 + 1.3);
        if (hh < 250) hh = 250; VtxAdd(k, sd, 3, (int)(hh * 0.35)); VtxAdd(k, sd, 4, (int)hh); BlockSync(k); } TerrEnd();
    LOG("hills: %d..%d side %d - dunes %d, low cliff %d", k0, k0 + n, sd, a, b); }
/* the Sierra at 953, right (user, 2026-12-01 "make a hill of the p4 in this part please just raise it enough so there doesnt look like a weird absent gap, if there is a gap
   put grass there" - "P3 sorry and beyond"): the flat lawn out to the sky made a grass hill - P1 a little, P2 up (P3 and the ground beyond go on at P2's height), easing in
   over 14 pieces and out over 16, rolling a little; P1 .. P3 the course's grass (CE_HILL953 = the path to save to; NOT idempotent: it raises again each run) */
static void SampleHill953(void)
{   int k, k0 = 938, k1 = 1012, n = 0;
    SampleCells(2, "original", k0, k1 - k0, 0, 1, 2, 4);
    TerrBegin(); for (k = k0; k < k1 && k < g_c.n; k++) if (g_c.piece[k].layout != 2 && TerrRec(k)) {
        double a = (k - k0) / 14.0, b = (k1 - k) / 16.0, e = a < 1 ? a : b < 1 ? b : 1, hg;
        e = e * e * (3 - 2 * e); hg = e * (0.85 + 0.15 * sin((k - k0) * 0.17));
        VtxAdd(k, 1, 3, (int)(420 * hg)); VtxAdd(k, 1, 4, (int)(1500 * hg)); BlockSync(k); n++; }
    TerrEnd(); LOG("hill953: %d pieces raised (%d..%d right)", n, k0, k1); }
static void SamplePchNotes(const char *path)
{   static const int town[3][2] = { { 936, 1014 }, { 1062, 1274 }, { 1712, 1902 } };
    int S = g_c.start, k0 = S - 40 > 0 ? S - 40 : 0, k1 = k0, t, j, nt = 0, nj = 0;
    if (!g_ra.ext) { LOG("pchnotes: no extras"); return; }
    while (k1 < g_c.n && g_c.piece[k1].layout != 2 && g_c.piece[k1].halfA.kind == SEC_PROFILE) k1++;
    g_noRedraw = 1;
    g_fpFlat = 1; SamplePaint(4, "BOARDWALK", k0, k1 - k0, 0, 1, 0); g_fpFlat = 0;
    SampleHillsBehind(k0, k1 - k0, 0); SamplePaint(3, "BEACH HOUSES", k0, k1 - k0, 0, 0, 2); SampleEdges(k0, k1);   /* (P2 its face, past P2 its top; the houses again: ground painted past them took them away) */
    LOG("pchnotes: the beach %d..%d - boardwalk on the sea side, sand and grass hills behind the houses", k0, k1);
    for (t = 0; t < 3; t++) { int a = town[t][0], b = town[t][1], n = b - a;
        if (b >= g_c.n || SampleSplitIn(a, n)) { LOG("pchnotes: town %d..%d skipped (a split or past the end)", a, b); continue; }
        ClearRange(a, b); SampleBeachSide(a, n, 1, 1); SampleEdges(a, b); SampleHillsBehind(a, n, 0); SamplePaint(3, "BEACH HOUSES", a, n, 0, 0, 2);   /* (the houses again, then the streets through them) */
        for (j = a + 14; j + 14 < b; j += 24) {
            SamplePaint(0, "JUNCTION", j, 2, 0, 0, 6); SampleCells(2, "SIDE STREET", j, 2, 0, 0, 0, 2); SamplePaint(2, "STOP SIGN", j + 2, 1, 0, 0, 0); nj++; }   /* (to the cliff's foot) */
        nt++; LOG("pchnotes: beach town %d..%d", a, b); }
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchnotes: %d towns, %d side streets", nt, nj);
    if (path) LOG("pchnotes: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, the user's notes of 2026-12-05 (CE_PCHNOTES6 = the path to save to; CE_PN6SKIP bits skip parts - tests): on the course as it is (t5.rrc after CE_PCHNOTES).
   NOT idempotent (heights are added): run it on t5.rrc.bak_20261205_beforenotes6 */
static double PchHillH(int k) { double t = k * 0.045, hh = 700 + 550 * sin(t) + 300 * sin(t * 2.7 + 1.3); return hh < 250 ? 250 : hh; }   /* (SampleHillsBehind's height at piece k) */
static int PchForkSwap(int k0)   /* the fork from k0 on (user, 2026-12-05 "swap and mirror the fork paths please. the beach can only happen on the right fork here"): A (the left
                                     lanes) takes B's way mirrored - out to the LEFT, inland - and B (the right lanes) A's way along the coast; the beach and the sea on B's right, A's right
                                     (now between the two) the course's own ground.  The game keeps its lanes (A left, B right); only the ways and the painting change.  Returns the pieces */
{   int ks = k0, ke, k, nc = 0, n, *na; double ax0, az0, ax1, az1, L = g_c.L, (*T)[2], px, pz; long slope, slope0, slopeE;
    while (ks < g_c.n && g_c.piece[ks].layout != 2) ks++;
    for (ke = ks; ke < g_c.n && g_c.piece[ke].layout == 2; ke++) {}
    if (ks >= g_c.n || ke >= g_c.n || ke - ks < 40) { LOG("pchnotes6: no fork from %d", k0); return 0; }
    n = ke - ks; T = (double (*)[2])malloc(sizeof(double) * 2 * (n + 8)); na = (int *)malloc(sizeof(int) * n);
    if (!T || !na) { free(T); free(na); return 0; }
    C3_Frames(&g_c); C3_FramesB(&g_c); ax0 = g_c.frame[ke].x; az0 = g_c.frame[ke].z;
    {   long s = 0; for (k = ks; k < ks + 60 && k < ke; k += 6) { int j; for (s = 0, j = ks; j <= k; j++) s += g_c.piece[j].halfB.curve - g_c.piece[j].halfA.curve;
            LOG("pchnotes6: was piece %d splitX %d splitSlope %d (sum B-A %ld) fit %d", k, g_c.piece[k].splitX, g_c.piece[k].splitSlope, s, g_c.bfit ? g_c.bfit[k] : -1); } }
    (void)T; (void)px; (void)pz;
    for (slope = 0, k = 0; k < ks; k++) slope += g_c.piece[k].halfA.curve;
    slope0 = slope; for (slopeE = slope, k = ks; k < ke; k++) slopeE += g_c.piece[k].halfA.curve;   /* (the slope at the join: kept) */
    {   /* A's way: its old way plus the editor's own fork sweep (PlanForkDh, flattened and fitted: out and back) to the LEFT, as wide as B's swing was - B's way mirrored
           in shape - plus two smooth bends (sin, sin 2x of the heading: none at either end) that bring it back onto the join exactly (Newton's method); a turn over the
           game's limit (90) carried on to the next piece */
        double maxB = 0, sc = 0, lo = 0, hi = 2.5, cw[2] = { 0, 0 }, ex = 0, ez = 0; int it, sv = g_forkFlat, q; long *sA = (long *)malloc(sizeof(long) * n);
        if (!sA) { free(T); free(na); return 0; }
        for (k = ks; k < ke; k++) { const C3Frame *fa = &g_c.frame[k], *fb = &g_c.frameB[k]; double lat = (fb->x - fa->x) * cos(fa->heading) - (fb->z - fa->z) * sin(fa->heading); if (!(g_c.bdead && g_c.bdead[k]) && fabs(lat) > maxB) maxB = fabs(lat); }
        for (q = 0, slope = slope0; q < n; q++) { slope += g_c.piece[ks + q].halfA.curve; sA[q] = slope; }
        g_forkFlat = 1; PlanForkFlatFit(n);
        for (it = 0; it < 50; it++) { double m = 0, y = 0; sc = (lo + hi) / 2;   /* (the sweep's size: its widest point B's widest) */
            for (q = 0; q < n; q++) { y += L * sin(sc * PlanForkDh(PlanForkPct(q, n)) * 0.1 * 3.14159265358979 / 180); if (fabs(y) > m) m = fabs(y); }
            if (m > maxB) hi = sc; else lo = sc; }
#define PCH_SIM(c0, c1, X, Z, NC) { long s_ = slope0; double x_ = g_c.frame[ks].x, z_ = g_c.frame[ks].z; int q_; NC = 0; \
            for (q_ = 0; q_ < n; q_++) { double t_ = (q_ + 1.0) / n, h_ = -sc * PlanForkDh(PlanForkPct(q_, n)) * 0.1 * 3.14159265358979 / 180 + (c0) * sin(3.14159265358979 * t_) + (c1) * sin(2 * 3.14159265358979 * t_); \
                long w_ = sA[q_] + (long)floor(h_ * L + 0.5), c_ = w_ - s_; if (q_ == n - 1) c_ = slopeE - s_; \
                if (c_ > 90) { c_ = 90; NC++; } if (c_ < -90) { c_ = -90; NC++; } na[q_] = (int)c_; s_ += c_; x_ += L * sin((double)s_ / L); z_ += L * cos((double)s_ / L); } \
            X = x_; Z = z_; }
        for (it = 0; it < 40; it++) {
            double J[2][2], r[3][2], dd = 0.002, det, s0, s1, mg; int m, ncx;
            for (m = 0; m < 3; m++) { double xx, zz; PCH_SIM(cw[0] + (m == 1 ? dd : 0), cw[1] + (m == 2 ? dd : 0), xx, zz, ncx); r[m][0] = xx - ax0; r[m][1] = zz - az0; }
            ex = r[0][0]; ez = r[0][1];
            if (sqrt(ex * ex + ez * ez) < 3) break;
            for (m = 0; m < 2; m++) { J[0][m] = (r[m + 1][0] - ex) / dd; J[1][m] = (r[m + 1][1] - ez) / dd; }
            det = J[0][0] * J[1][1] - J[0][1] * J[1][0]; if (fabs(det) < 1e-9) break;
            s0 = (J[1][1] * ex - J[0][1] * ez) / det; s1 = (-J[1][0] * ex + J[0][0] * ez) / det; mg = sqrt(s0 * s0 + s1 * s1);
            if (mg > 0.15) { s0 *= 0.15 / mg; s1 *= 0.15 / mg; }   /* (damped: 0.15 of a radian a step at most) */
            cw[0] -= s0; cw[1] -= s1; }
        {   double xx, zz; PCH_SIM(cw[0], cw[1], xx, zz, nc); ex = xx - ax0; ez = zz - az0; }
#undef PCH_SIM
        g_forkFlat = sv; free(sA);
        LOG("pchnotes6: A's new way: the sweep left %.2f (B's widest %.0f), closing bends %.3f / %.3f rad, %d turns at the limit, off the join by %.0f", sc, maxB, cw[0], cw[1], nc, sqrt(ex * ex + ez * ez)); }
    for (k = ks; k < ke; k++) { RoadSection *a = &g_c.piece[k].halfA, *b = &g_c.piece[k].halfB; int ca = a->curve;
        a->curve = na[k - ks]; Derive(a, 0xb8);
        b->curve = ca; Derive(b, 0xb8);   /* (B: A's old way - its slope off the new A is how far the new A turned away from it) */
        if (g_ra.ext && k < g_ra.next) { RrcExtra *x = &g_ra.ext[k];   /* (the sea side: A's right painting to B's right, A's right cleared - the course's own ground) */
#define SWR(f) memcpy(&x->f[1][1], &x->f[0][1], sizeof x->f[0][1]); memset(&x->f[0][1], 0, sizeof x->f[0][1])
            SWR(band); SWR(bandSet); SWR(cell); SWR(cellSet);
#undef SWR
            x->bld[1][1] = x->bld[0][1]; x->bld[0][1] = 0; x->walk[1][1] = x->walk[0][1]; x->walk[0][1] = 0; }
        BlockSync(k); }
    for (k = ks; k < ke; k++) { RoadPiece *pc = &g_c.piece[k]; int first = k == ks;   /* (B's place beside A, as the game keeps it - PlanForkFields: a track's own fork has its original's) */
        pc->splitSlope = (first ? 0 : g_c.piece[k - 1].splitSlope) + pc->halfB.curve - pc->halfA.curve;
        pc->splitX = first ? 0 : g_c.piece[k - 1].splitX + g_c.piece[k - 1].splitSlope; BlockSync(k); }
    free(T); free(na);
    C3_Frames(&g_c); ax1 = g_c.frame[ke].x; az1 = g_c.frame[ke].z;
    SampleFrames();
    LOG("pchnotes6: fork %d..%d swapped and mirrored (%d curves at the limit); A at the join moved %.0f (%.0f, %.0f); B nearest A %.0f", ks, ke, nc, sqrt((ax1 - ax0) * (ax1 - ax0) + (az1 - az0) * (az1 - az0)), ax1 - ax0, az1 - az0, SampleForkGap(ks, ke));
    return ke - ks; }
static void PchTown(int a, int b)   /* a beach town on a .. b - 1, as SamplePchNotes's */
{   int n = b - a, j;
    ClearRange(a, b); SampleBeachSide(a, n, 1, 1); SampleEdges(a, b); SampleHillsBehind(a, n, 0); SamplePaint(3, "BEACH HOUSES", a, n, 0, 0, 2);
    for (j = a + 14; j + 14 < b; j += 24) { SamplePaint(0, "JUNCTION", j, 2, 0, 0, 6); SampleCells(2, "SIDE STREET", j, 2, 0, 0, 0, 2); SamplePaint(2, "STOP SIGN", j + 2, 1, 0, 0, 0); } }
static void SamplePchNotes6(const char *path)
{   static const int town[4][2] = { { 936, 1014 }, { 1014, 1062 }, { 1062, 1274 }, { 1712, 1902 } };
    int skip = getenv("CE_PN6SKIP") ? atoi(getenv("CE_PN6SKIP")) : 0, t, j, k, nv = 0;
    if (!g_ra.ext || g_c.n < 1600) { LOG("pchnotes6: no course"); return; }
    g_noRedraw = 1;
    if (!(skip & 1)) { PchTown(1014, 1062); LOG("pchnotes6: beach town 1014..1062 (\"turn this stretch into beach please\" - the empty band and the fields between the two towns)"); }
    if (!(skip & 2)) {   /* the side streets cut a notch in the dunes behind the houses ("is this corrupt? can you fix instances"): a valley eased into the dunes either side of each street */
        TerrBegin();
        for (t = 0; t < 4; t++) for (j = town[t][0] + 14; j + 14 < town[t][1]; j += 24) { for (k = j - 6; k < j + 8; k++) if (k >= 0 && k < g_c.n && g_c.piece[k].layout != 2 && TerrRec(k)) {
                double d = fabs(k + 0.5 - (j + 1.0)) / 7.0, f = d < 1 ? 0.85 * (0.5 + 0.5 * cos(3.14159265358979 * d)) : 0, hh = PchHillH(k);
                if (f <= 0) continue; VtxAdd(k, 0, 3, -(int)(hh * 0.35 * f)); VtxAdd(k, 0, 4, -(int)(hh * f)); BlockSync(k); }
            nv++; }
        TerrEnd(); LOG("pchnotes6: %d side streets given a valley in the dunes", nv); }
    if (!(skip & 4)) {   /* 939 ("put a wall there of trees please and close the gap"): the dunes behind the first town eased in from 918 - redwoods on them - not a cut face */
        TerrBegin(); for (k = 918; k < 936; k++) if (g_c.piece[k].layout != 2 && TerrRec(k)) { double e = (k - 918 + 0.5) / 18.0; e = e * e * (3 - 2 * e);
            VtxAdd(k, 0, 3, (int)(PchHillH(k) * 0.35 * e)); VtxAdd(k, 0, 4, (int)(PchHillH(k) * e)); BlockSync(k); } TerrEnd();
        SampleCells(2, "REDWOOD", 914, 22, 0, 0, 2, 4); SampleCells(2, "REDWOOD", 936, 10, 0, 0, 3, 4);
        LOG("pchnotes6: redwoods on the dunes' start 914..946, the dunes eased in over 918..936"); }
    if (!(skip & 8)) {   /* 1274..1278 ("a texture that naturally goes from sand to grass"): the dunes eased out over 1274..1292, SANDGRASS between the sand and the grass */
        TerrBegin(); for (k = 1274; k < 1292; k++) if (g_c.piece[k].layout != 2 && TerrRec(k)) { double e = (1292 - k - 0.5) / 18.0; e = e * e * (3 - 2 * e);
            VtxAdd(k, 0, 3, (int)(PchHillH(k) * 0.35 * e)); VtxAdd(k, 0, 4, (int)(PchHillH(k) * e)); BlockSync(k); } TerrEnd();
        SampleCells(2, "SANDGRASS", 1268, 12, 0, 0, 1, 4); SampleCells(2, "SANDGRASS", 1280, 6, 0, 0, 3, 4);
        LOG("pchnotes6: sand to grass 1268..1286 (SANDGRASS), the dunes eased out over 1274..1292"); }
    if (!(skip & 16)) PchForkSwap(1396);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes6: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway's coast (user, 2026-12-05 "have a coastal line on the right hand side ... do all coastal from this point onwards. leave the cliffs as is, where there is
   terrain put beaches with people and beaches without people"): from piece k0 to the end, the right side of every open-ground piece (half A; not a fork, a junction, a wall /
   cliff piece, a hole or a bridge; a fork's pieces too - below) the coast - its ground flattened to the road's level (ClearRange's, the right side alone: its buildings off), the verge a sand path, P0 and
   P1 sand - BEACH (umbrellas, towels, people) and plain sand (SANDW) by turns, ~90 pieces each - P2 SURF, past P2 WATER (the sea on to the horizon), sloping down to it.  The
   left side as it was.  CE_PCHCOAST="<k0> <path>"; CE_PCHCOASTDRY=1: only logs the stretches */
static void SamplePchCoast(const char *arg)
{   int k0 = 0, k, e, sd = 1, ds, d, i, nr = 0, np = 0, ne = 0, dry = getenv("CE_PCHCOASTDRY") != NULL; char path[512] = ""; char *ok; RoadSection dn;
    sscanf(arg, "%d %511[^\n]", &k0, path);
    if (!g_open || !g_ra.ext || k0 < 1 || k0 >= g_c.n) { LOG("pchcoast: bad start %d", k0); return; }
    if ((d = BlockDonor(k0, 2, 0, &ds)) < 0) { LOG("pchcoast: no terrain to take the ground from"); return; }
    dn = g_c.piece[d].halfA;
    ok = (char *)calloc((size_t)g_c.n + 1, 1); if (!ok) return;
    for (k = k0; k < g_c.n - 2 && k < g_ra.next; k++) { const RoadSection *s = &g_c.piece[k].halfA; int c, bad = 0;
        if (dry && k % 25 == 0) LOG("pchcoast: piece %d kind %d side %d layout %d jct %d wall %d %d %d / %d %d %d hgt P3 %d", k, s->kind, C3_SideKind(&g_ra, s, k, 0, sd), g_c.piece[k].layout, C3_JctAt(&g_ra, k),
            s->wall[0], s->wall[1], s->wall[2], s->wall[3], s->wall[4], s->wall[5], (int)VtxGet(k, sd, 4) - (int)VtxGet(k, sd, 1));
        if ((getenv("CE_PCHCOASTNOFORK") && SampleSplitIn(k, 1)) || C3_JctAt(&g_ra, k) || s->kind != SEC_PROFILE || C3_SideKind(&g_ra, s, k, 0, sd) != SEC_PROFILE) continue;
        for (c = 0; c <= 4 && !bad; c++) if (SampleCellIs(k, sd, c, C3_GHOLE) || SampleCellIs(k, sd, c, C3_GDHOLE) || SampleCellIs(k, sd, c, C3_GBRIDGE) || SampleCellIs(k, sd, c, C3_GSIDEST)) bad = 1;
        if (!bad) ok[k] = g_c.piece[k].layout == 2 ? 2 : 1; }
    g_noRedraw = 1;
    for (k = k0; k < g_c.n; k = e) { int n, a;
        e = k + 1; if (!ok[k]) continue; while (e < g_c.n && ok[e] == ok[k]) e++;
        n = e - k; if (n < 12) { LOG("pchcoast: %d..%d too short - left", k, e); continue; }
        nr++; np += n;
        if (dry) { LOG("pchcoast: stretch %d..%d (%d)%s", k, e, n, ok[k] == 2 ? " fork" : ""); continue; }
        if (ok[k] == 2) {   /* a fork (user, 2026-12-06 "this one definitely needs to be coast line on the right fork please it should just continue into the fork"): B's right the
                               coast as above, at the road's level (from A's right edge where B leaves it: on from the beach before, back into the beach after); A's right (between
                               the two roads) B's left mirrored ("Fork A right hand side should just match the style of the Fork B left hand side. keep it simple"), its heights eased
                               in from the road's level over 16 pieces at either end ("smooth these heights please and dont do random cliffs") */
            int sh = g_half;
            TerrBegin();
            for (i = k; i < e; i++) { RoadSection *s = &g_c.piece[i].halfB, *sa = &g_c.piece[i].halfA; RrcExtra *x = &g_ra.ext[i]; int j; double t = (i - k < e - 1 - i ? i - k : e - 1 - i) / 16.0, ez;
                if (!TerrRec(i)) continue;
                BlockSideTerrain(s, x, 1, sd, &dn, ds);
                for (j = 0; j < 3; j++) { s->profile[(j * 2 + sd) * 2] = (int)(s->outerR + 500 + 1500 * j); s->profile[(j * 2 + sd) * 2 + 1] = 0; }
                x->bld[1][sd] = 0; x->walk[1][sd] = 0; x->gutter[1][sd] = 2; x->fac[1][sd] = 0; x->edge[1][sd] = 0; x->lift[1][sd][0] = x->lift[1][sd][1] = 0; x->cell[1][sd][0] = x->cell[1][sd][1] = 0;
                if (t > 1) t = 1; ez = t * t * (3 - 2 * t);
                for (j = 0; j < 3; j++) { sa->profile[(j * 2 + 1) * 2] = (int)(sa->outerR + (s->outerL - s->profile[(j * 2) * 2])); sa->profile[(j * 2 + 1) * 2 + 1] = (int)(s->profile[(j * 2) * 2 + 1] * ez); }
                sa->sideTex[1] = s->sideTex[0]; sa->sideArg[1] = s->sideArg[0];
                memcpy(&x->band[0][1], &x->band[1][0], sizeof x->band[0][1]); memcpy(&x->bandSet[0][1], &x->bandSet[1][0], sizeof x->bandSet[0][1]);
                memcpy(&x->cell[0][1], &x->cell[1][0], sizeof x->cell[0][1]); memcpy(&x->cellSet[0][1], &x->cellSet[1][0], sizeof x->cellSet[0][1]);
                x->bld[0][1] = x->bld[1][0]; x->walk[0][1] = x->walk[1][0]; x->gutter[0][1] = x->gutter[1][0]; x->fac[0][1] = x->fac[1][0]; x->edge[0][1] = x->edge[1][0];
                x->lift[0][1][0] = (int)(x->lift[1][0][0] * ez); x->lift[0][1][1] = (int)(x->lift[1][0][1] * ez);
                BlockSync(i); }
            TerrEnd();
            g_fpFlat = 1; SamplePaint(4, "SANDPATH", k, n, 1, sd, 0); g_fpFlat = 0;
            for (a = k; a < e; ) { int b = a + 90 - ((a - k0) % 90), busy = ((a - k0) / 90) % 2 == 0; if (b > e) b = e;
                SampleCells(2, busy ? "BEACH" : "SANDW", a, b - a, 1, sd, 1, 2); if (!busy) ne += b - a; a = b; }
            SamplePaint(2, "SURF", k, n, 1, sd, 3); SamplePaint(2, "WATER", k, n, 1, sd, 4);
            g_half = 1; TerrBegin(); for (i = k; i < e; i++) if (TerrRec(i)) { VtxAdd(i, sd, 3, -40); VtxAdd(i, sd, 4, -110); BlockSync(i); } TerrEnd(); g_half = sh;
            LOG("pchcoast: the coast on fork %d..%d (B's right; A's right B's left mirrored, eased in)", k, e); continue; }
        TerrBegin();
        for (i = k; i < e; i++) { RoadSection *s = &g_c.piece[i].halfA; RrcExtra *x = &g_ra.ext[i]; int j;
            if (!TerrRec(i)) continue;
            BlockSideTerrain(s, x, 0, sd, &dn, ds);
            for (j = 0; j < 3; j++) { s->profile[(j * 2 + sd) * 2] = (int)(s->outerR + 500 + 1500 * j); s->profile[(j * 2 + sd) * 2 + 1] = 0; }
            x->bld[0][sd] = 0; x->walk[0][sd] = 0; x->gutter[0][sd] = 2; x->fac[0][sd] = 0; x->edge[0][sd] = 0; x->lift[0][sd][0] = x->lift[0][sd][1] = 0; x->cell[0][sd][0] = x->cell[0][sd][1] = 0;
            BlockSync(i); }
        TerrEnd();
        g_fpFlat = 1; SamplePaint(4, "SANDPATH", k, n, 0, sd, 0); g_fpFlat = 0;
        for (a = k; a < e; ) { int b = a + 90 - ((a - k0) % 90), busy = ((a - k0) / 90) % 2 == 0; if (b > e) b = e;
            SampleCells(2, busy ? "BEACH" : "SANDW", a, b - a, 0, sd, 1, 2); if (!busy) ne += b - a; a = b; }
        SamplePaint(2, "SURF", k, n, 0, sd, 3); SamplePaint(2, "WATER", k, n, 0, sd, 4);
        TerrBegin(); for (i = k; i < e; i++) if (TerrRec(i)) { VtxAdd(i, sd, 3, -40); VtxAdd(i, sd, 4, -110); BlockSync(i); } TerrEnd();
        LOG("pchcoast: the coast on %d..%d", k, e); }
    free(ok);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchcoast: %d stretches, %d pieces (%d of them empty sand)%s", nr, np, ne, dry ? " - dry run" : "");
    if (path[0] && !dry) LOG("pchcoast: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, the user's notes of 2026-12-06 (CE_PCHNOTES7 = the path to save to; CE_PN7SKIP bits skip parts; NOT idempotent - heights are added: run it on the course after
   CE_PCHCOAST):
   1 the tunnel (4918 .. 4950) on to 4975 ("extend the tunnel please") - the pieces walls + tunnel arch, the arch's textures the tunnel's;
   2 3464 .. 3475, between the coast's end and the cliffs ("replace these textures please here past this segment here - maybe the red mountains and cliffs, also make it more cliffy
     on both sides. use sprites for props to add more boulders"): the left a red cliff rising to the cliffs' height (CLIFF on P1 on out, eased in), the right a sea cliff down to the
     water, the verges and P0 red sand (SANDR: dirt - the game strews rocks on it);
   4 the road after level 5's finish straightened ("just get rid of the loop at the end please make it straight") */
static void SamplePchNotes7(const char *path)
{   int skip = getenv("CE_PN7SKIP") ? atoi(getenv("CE_PN7SKIP")) : 0, k, n = 0;
    if (!g_ra.ext || g_c.n < 5000) { LOG("pchnotes7: no course"); return; }
    g_noRedraw = 1;
    if (!(skip & 1)) { const RoadSection *t = &g_c.piece[4950].halfA;
        if (t->kind != SEC_WALL_SPLIT) LOG("pchnotes7: piece 4950 is no tunnel (kind %d) - not extended", t->kind);
        else { for (k = 4951; k < 4976; k++) { RoadSection *s = &g_c.piece[k].halfA; if (g_c.piece[k].layout == 2 || (s->kind != SEC_WALL1 && s->kind != SEC_WALL2 && s->kind != SEC_WALL_SPLIT)) break;
                s->kind = SEC_WALL_SPLIT; s->kindArg[1] = t->kindArg[1]; Derive(s, 0x3c); Derive(s, 0x39); BlockSync(k); n++; }
            LOG("pchnotes7: the tunnel on from 4951 over %d pieces (to %d)", n, 4951 + n); } }
    if (!(skip & 2)) { int a = 3464, b = 3476, sd; n = 0;
        for (k = a; k < b; k++) if (g_c.piece[k].layout != 2 && g_c.piece[k].halfA.kind == SEC_PROFILE) n++;
        LOG("pchnotes7: %d..%d - %d terrain pieces", a, b, n);
        for (sd = 0; sd < 2; sd++) { g_fpFlat = 1; SamplePaint(4, "SANDR", a, b - a, 0, sd, 0); g_fpFlat = 0; SampleCells(2, "SANDR", a, b - a, 0, sd, 1, 1); }
        SampleCells(5, "CLIFF", a, b - a, 0, 0, 2, 4); SampleCells(5, "SEA CLIFF", a, b - a, 0, 1, 3, 4);
        TerrBegin();
        for (k = a; k < b; k++) { double e = (k - a + 1.0) / 6.0; if (e > 1) e = 1; e = e * e * (3 - 2 * e);
            if (g_c.piece[k].layout == 2 || g_c.piece[k].halfA.kind != SEC_PROFILE || !TerrRec(k)) continue;
            VtxAdd(k, 0, 2, (int)(250 * e)); VtxAdd(k, 0, 3, (int)(900 * e)); VtxAdd(k, 0, 4, (int)(1250 * e));
            VtxAdd(k, 1, 3, (int)(-350 * e)); VtxAdd(k, 1, 4, (int)(-700 * e)); BlockSync(k); }
        TerrEnd(); LOG("pchnotes7: %d..%d red cliffs left, a sea cliff right, red sand verges", a, b); }
    if (!(skip & 4)) { int f5 = g_lvFin[4] > 0 ? g_lvFin[4] : 5359, a = f5 + 12; long sum = 0; n = 0;
        for (k = a; k < g_c.n; k++) { RoadSection *s = &g_c.piece[k].halfA; if (k % 20 == 0) LOG("pchnotes7: after the finish: piece %d curve %d hill %d", k, s->curve, s->hill);
            sum += s->curve; if (s->curve) { s->curve = 0; Derive(s, 0xb8); if (g_c.piece[k].layout != 2) g_c.piece[k].halfB = *s; BlockSync(k); n++; } }
        SampleFrames(); LOG("pchnotes7: the road after the finish (%d on) straight - %d bends taken out (%ld turn in all)", a, n, sum); }
    if (!(skip & 8)) { int a, ne = 0;   /* 8 a beach meeting a drop to the sea ("make the water from the beach match abit mroe naturally here", 4534): its water (past P2) and its surf eased
                                           down over 10 pieces to the drop's sea level - the painted water stood above the sea there, its edge a band across it */
        TerrBegin();
        for (a = 2347; a < g_c.n - 1; a++) { int nb, dir, j; const RoadSection *w;
            if (g_c.piece[a].layout == 2 || !SampleCellIs(a, 1, 3, C3_GSURF)) continue;
            for (dir = -1; dir <= 1; dir += 2) { nb = a + dir; if (nb < 0 || nb >= g_c.n || SampleCellIs(nb, 1, 3, C3_GSURF)) continue;
                w = &g_c.piece[nb].halfA; LOG("pchnotes7: beach end %d, next %d kind %d right wall %d %d %d", a, nb, w->kind, w->wall[3], w->wall[4], w->wall[5]);
                if ((w->kind == SEC_WALL1 || w->kind == SEC_WALL2) && w->wall[5] > -150 && w->wall[5] < 150) {   /* (the cliffs beside it flat at the road's level - 4533: a drop to the water given them, the
                                                                                               beach's water's depth, easing out over 10 pieces into their own) */
                    int q, nd = 0; for (q = 0; q < 10; q++) { int kk = nb + dir * q; RoadSection *ws; double t = 1 - q / 10.0; int want;
                        if (kk < 0 || kk >= g_c.n || g_c.piece[kk].layout == 2) break; ws = &g_c.piece[kk].halfA; if (ws->kind != SEC_WALL1 && ws->kind != SEC_WALL2) break;
                        t = t * t * (3 - 2 * t); want = (int)(-220 * t + ws->wall[5] * (1 - t)); if (want < ws->wall[5]) { ws->wall[5] = want; Derive(ws, 0x160); BlockSync(kk); nd++; } }
                    LOG("pchnotes7: the cliffs from %d given a drop to the beach's water (%d pieces)", nb, nd); }
                if ((w->kind != SEC_WALL1 && w->kind != SEC_WALL2 && w->kind != SEC_WALL_SPLIT) || w->wall[5] >= -50) continue;
                for (j = 0; j < 10; j++) { int kk = a - dir * j; double t = 1 - j / 10.0, d; if (kk < 0 || kk >= g_c.n || !SampleCellIs(kk, 1, 3, C3_GSURF) || g_c.piece[kk].layout == 2 || !TerrRec(kk)) break;
                    t = t * t * (3 - 2 * t); d = (w->wall[5] - (VtxGet(kk, 1, 4) - VtxGet(kk, 1, 0))) * t; if (d > 0) continue;
                    VtxAdd(kk, 1, 4, (int)d); VtxAdd(kk, 1, 3, (int)(d * 0.5)); BlockSync(kk); }
                ne++; LOG("pchnotes7: the beach's water at %d eased to the drop's sea at %d (depth %d)", a, nb, w->wall[5]); } }
        TerrEnd(); LOG("pchnotes7: %d beach ends eased into the sea", ne); }
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes7: saved as %s: %d", path, SaveRrcTo(path)); }
/* a tunnel over the pieces a..b (user, 2026-12-09, Pacific Highway: "do another tunnel between 2241 - 2385 please. make it look like the other tunnels"; CE_TUNNEL="<a> <b>
   <path>"; idempotent): each wall piece (kind 1 / 2, not a fork) made walls + tunnel arch as SamplePchNotes7's extension did - its footpath style (kindArg[1]) the nearest
   tunnel's; the arch, rock cover and portals come from course3d.h C3_Tunnel on the pieces' own walls */
static void SampleTunnel(const char *arg)
{   int a = 0, b = -1, k, d = -1, n = 0, sk = 0; char path[512] = "";
    sscanf(arg, "%d %d %511[^\n]", &a, &b, path);
    if (!g_ra.ext || a < 1 || b < a || b >= g_c.n) { LOG("tunnel: bad range %d..%d", a, b); return; }
    for (k = 0; k < g_c.n; k++) if (g_c.piece[k].halfA.kind == SEC_WALL_SPLIT && (k < a || k > b) && (d < 0 || abs(k - a) < abs(d - a))) d = k;
    if (d < 0) { LOG("tunnel: the course has no tunnel to copy"); return; }
    g_noRedraw = 1;
    for (k = a; k <= b; k++) { RoadSection *s = &g_c.piece[k].halfA;
        if (g_c.piece[k].layout == 2 || (s->kind != SEC_WALL1 && s->kind != SEC_WALL2 && s->kind != SEC_WALL_SPLIT)) { LOG("tunnel: piece %d skipped (kind %d layout %d)", k, s->kind, g_c.piece[k].layout); sk++; continue; }
        s->kind = SEC_WALL_SPLIT; s->kindArg[1] = g_c.piece[d].halfA.kindArg[1]; Derive(s, 0x3c); Derive(s, 0x39); BlockSync(k); n++; }
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("tunnel: %d..%d - %d pieces a tunnel, %d skipped (style from the tunnel at %d)", a, b, n, sk, d);
    if (path[0]) LOG("tunnel: saved as %s: %d", path, SaveRrcTo(path)); }
/* every fork's B curves smoothed (user, 2026-12-09, Pacific Highway's first fork: "on first fork path b the player bike is still being pushed around by nothing. if you
   ride in a straight line its still bouncing around"; CE_FORKSMOOTH=<path>; idempotent enough - a second run changes little): B's turn off A (B.curve - A.curve) jumped
   piece to piece (-31, +20, ... - 1425..1450), which True 3D's B smooths over but the game's bend push (physics.c rr_RiderSectionRatesBlend, the section's +0xb8) does not -
   the bike shoved sideways on a road that looks straight.  The offsets spread over a Gaussian (sigma 4 pieces, kept inside the fork, each piece's share renormalised so the
   fork's whole turn - B's direction at the join - stays as it was), rounded with the remainder carried, clamped to CE_MAXCURVE */
static void SampleForkSmooth(const char *path)
{   int ks, ke, k, j, nf = 0; const double sig = 4.0; const int R = 12;
    if (!g_ra.ext) { LOG("forksmooth: no course"); return; }
    g_noRedraw = 1;
    for (ks = 0; ks < g_c.n; ks = ke) { int n, po, pn; double *d, *o, w[25], carry = 0; long r0 = 0, r1 = 0, s0 = 0, s1 = 0;
        if (g_c.piece[ks].layout != 2) { ke = ks + 1; continue; }
        for (ke = ks; ke < g_c.n && g_c.piece[ke].layout == 2; ke++) ;
        n = ke - ks; if (n < 8) continue;
        d = (double *)calloc((size_t)n * 2, sizeof(double)); if (!d) break; o = d + n;
        for (j = 0; j < n; j++) d[j] = g_c.piece[ks + j].halfB.curve - g_c.piece[ks + j].halfA.curve;
        for (j = 0; j < n; j++) { double ws = 0; int i;   /* (each piece's offset spread over its neighbours inside the fork, the weights summing to 1: the whole kept) */
            for (i = -R; i <= R; i++) { w[i + R] = (j + i >= 0 && j + i < n) ? exp(-0.5 * i * i / (sig * sig)) : 0; ws += w[i + R]; }
            for (i = -R; i <= R; i++) if (w[i + R] > 0) o[j + i] += d[j] * w[i + R] / ws; }
        for (j = 0, po = pn = 0; j < n; j++) { RoadPiece *pc = &g_c.piece[ks + j]; int ca = pc->halfA.curve, v = (int)floor(o[j] + carry + 0.5), b;
            carry += o[j] - v; b = ca + v;
            if (b > CE_MAXCURVE) b = CE_MAXCURVE; if (b < -CE_MAXCURVE) b = -CE_MAXCURVE;
            if (j) { r0 += labs((long)(pc->halfB.curve - po)); r1 += labs((long)(b - pn)); }
            po = pc->halfB.curve; pn = b;
            s0 += pc->halfB.curve - ca; s1 += b - ca;
            if (pc->halfB.curve != b) { pc->halfB.curve = b; Derive(&pc->halfB, 0xb8); BlockSync(ks + j); } }
        {   /* closed at the join (user, 2026-12-09 "after exiting the fork the player becomes momentarily invisible ... 1699 to 1702"): the game keeps B's place off A
               as the curves add up (road\course_edit.c CeForkEdited: splitSlope += B - A, splitX += splitSlope) - fork 1 ended 2950 units beside A, 5 turned; True 3D
               cut B short to meet A (C3_BTail), but the game's own picture of the player jumped that far across at the join, off the screen, for ~13 frames.  B's turn
               off A given a smooth correction (a sine-squared bump and its tilted twin over the fork) so both add up to nothing, then whole units to finish it */
            int T = 0, *dv = (int *)calloc((size_t)n, sizeof(int)); long X = 0; double a11 = 0, a12 = 0, a21 = 0, a22 = 0, al, be, det, cr = 0;
            if (!dv) break;
            for (j = 0; j < n; j++) { dv[j] = g_c.piece[ks + j].halfB.curve - g_c.piece[ks + j].halfA.curve; T += dv[j]; X += (long)dv[j] * (n - j); }
            LOG("forksmooth: fork %d..%d before closing: turn off A %d, place off A at the join %ld", ks, ke - 1, T, X);
            for (j = 0; j < n; j++) { double t = (j + 0.5) / n, w = sin(3.14159265358979 * t) * sin(3.14159265358979 * t), u = w * (t - 0.5);
                a11 += w; a12 += u; a21 += w * (n - j); a22 += u * (n - j); }
            det = a11 * a22 - a12 * a21; al = det ? (-T * a22 + X * a12) / det : 0; be = det ? (-X * a11 + T * a21) / det : 0;
            for (j = 0; j < n; j++) { double t = (j + 0.5) / n, w = sin(3.14159265358979 * t) * sin(3.14159265358979 * t), c = al * w + be * w * (t - 0.5); int v = (int)floor(c + cr + 0.5); cr += c - v; dv[j] += v; }
            for (j = 0, T = 0, X = 0; j < n; j++) { T += dv[j]; X += (long)dv[j] * (n - j); }
            while (T) { int sg = T > 0 ? -1 : 1; dv[n / 2] += sg; T += sg; X += (long)sg * (n - n / 2); }   /* (whole units left: the turn in the middle, the place by +1 / -1 pairs) */
            while (X) { long st = labs(X) < n / 4 ? labs(X) : n / 4; int sg = X > 0 ? -1 : 1, j0 = (int)(n / 2 - st / 2); dv[j0] += sg; dv[j0 + st] -= sg; X += sg * st; }
            for (j = 0, T = 0, X = 0; j < n; j++) { RoadPiece *pc = &g_c.piece[ks + j]; int b = pc->halfA.curve + dv[j];
                if (b > CE_MAXCURVE) b = CE_MAXCURVE; if (b < -CE_MAXCURVE) b = -CE_MAXCURVE;
                if (pc->halfB.curve != b) { pc->halfB.curve = b; Derive(&pc->halfB, 0xb8); BlockSync(ks + j); }
                T += b - pc->halfA.curve; X += (long)(b - pc->halfA.curve) * (n - j); }
            LOG("forksmooth: fork %d..%d closed: turn off A %d, place off A at the join %ld (correction %.2f / %.2f)", ks, ke - 1, T, X, al, be);
            free(dv); }
        free(d); nf++;
        LOG("forksmooth: fork %d..%d (%d pieces): B's piece-to-piece curve change %ld -> %ld in all, its turn off A %ld -> %ld", ks, ke - 1, n, r0, r1, s0, s1); }
    PlanForkFields();
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("forksmooth: %d forks", nf);
    if (path && path[0]) LOG("forksmooth: saved as %s: %d", path, SaveRrcTo(path)); }
/* one stretch of a fork's road B smoothed (user, 2026-12-11, Pacific Highway's second fork "gets abit crazy ... the camera doesnt move in an expected way";
   CE_BSMOOTH="<a> <b> <path>"): B's own curve over a..b (not its turn off A, which CE_FORKSMOOTH smooths: A's S-bend and its clamp at 51 came through as steps of
   30 at 3049 / 3069 - the bike shoved on a road drawn smooth), Gaussian sigma 6, then a sine-squared bump and its tilted twin over a..b so the stretch turns
   and moves exactly as much as before: B's direction and place from b on, and the join, as they were */
#define HS(pc) (hb ? &(pc)->halfB : &(pc)->halfA)   /* (the half smoothed) */
static void SampleBSmoothH(const char *spec, int hb)
{   int a = 0, b = 0, j, i, n, T = 0; long X = 0; double sig = 6.0, a11 = 0, a12 = 0, a21 = 0, a22 = 0, al, be, det, cr = 0, *o; int *dv; char path[512] = "";
    if (!hb && sscanf(spec, "%d %d %lf %511[^\n]", &a, &b, &sig, path) < 3) sig = 6.0;   /* (road A: "<a> <b> <sigma> <path>") */
    if (hb && sscanf(spec, "%d %d %511[^\n]", &a, &b, path) < 2) a = 0;
    if (g_ra.ext && a > 0 && a < g_c.n && g_c.piece[a].layout == 2) { int f0 = a, f1 = a; while (f0 > 0 && g_c.piece[f0 - 1].layout == 2) f0--; while (f1 + 1 < g_c.n && g_c.piece[f1 + 1].layout == 2) f1++; LOG("smooth: the fork runs %d..%d", f0, f1); }
    if (!g_ra.ext || a < 1 || b - a < 8 || b >= g_c.n - 1 || g_c.piece[a].layout != 2 || g_c.piece[b].layout != 2) { LOG("bsmooth: no course / not a fork stretch"); return; }
    n = b - a + 1; o = (double *)calloc(n, sizeof(double)); dv = (int *)calloc(n, sizeof(int)); if (!o || !dv) return;
    {   /* (a stretch of B ending on its last piece - user note 2026-12-20 City 3262 "fork road b laterals are all messed up it moves the bike too much even going straight": B's
           closing S, -25 -64 -65 -29 +24 +61 +58 +19 over 3255..3262, was left as it was by the eased end; there B goes on as the one road past the join - its curves taken from
           the road after it and its end not eased.  RR_OLDBSMOOTHEND=1 as before) */
        int toJoin = hb && g_c.piece[b + 1].layout != 2 && !getenv("RR_OLDBSMOOTHEND");
        int fromSplit = hb && a > 0 && g_c.piece[a - 1].layout != 2 && !getenv("RR_OLDBSMOOTHEND");   /* (the same at B's first piece: user 2026-12-20 "when entering the fork path b its
                                                                     rough the strafing is obvious there" - B.curve +15 +56 +60 +24 -27 -58 -58 -19 +10 over 2984..2992; B goes on from the road
                                                                     before the split) */
    for (j = 0; j < n; j++) { double s = 0, ws = 0; for (i = -18; i <= 18; i++) { int q = a + j + i, qq = q < 0 ? 0 : q >= g_c.n ? g_c.n - 1 : q; double w; const RoadSection *hs;
            if (g_c.piece[qq].layout != 2 && !(toJoin && q > b) && !(fromSplit && q < a)) continue;
            hs = g_c.piece[qq].layout == 2 ? HS(&g_c.piece[qq]) : &g_c.piece[qq].halfA; w = exp(-0.5 * i * i / (sig * sig)); s += w * hs->curve; ws += w; }
        o[j] = s / ws; }
    for (j = 0; j < n; j++) { int d = HS(&g_c.piece[a + j])->curve; double e = (toJoin && fromSplit ? 6 : toJoin ? j : fromSplit ? n - 1 - j : j < n - 1 - j ? j : n - 1 - j) / 6.0; if (e > 1) e = 1;   /* (the ends eased into what is outside) */
        dv[j] = (int)floor((o[j] - d) * e + cr + 0.5); cr += (o[j] - d) * e - dv[j]; T += dv[j]; X += (long)dv[j] * (n - j); } }
    for (j = 0; j < n; j++) { double t = (j + 0.5) / n, w = sin(3.14159265358979 * t) * sin(3.14159265358979 * t), u = w * (t - 0.5); a11 += w; a12 += u; a21 += w * (n - j); a22 += u * (n - j); }
    det = a11 * a22 - a12 * a21; al = det ? (-T * a22 + X * a12) / det : 0; be = det ? (-X * a11 + T * a21) / det : 0; cr = 0;
    for (j = 0; j < n; j++) { double t = (j + 0.5) / n, w = sin(3.14159265358979 * t) * sin(3.14159265358979 * t), c = al * w + be * w * (t - 0.5); int v = (int)floor(c + cr + 0.5); cr += c - v; dv[j] += v; }
    for (j = 0, T = 0, X = 0; j < n; j++) { T += dv[j]; X += (long)dv[j] * (n - j); }
    while (T) { int sg = T > 0 ? -1 : 1; dv[n / 2] += sg; T += sg; X += (long)sg * (n - n / 2); }
    while (X) { long st = labs(X) < n / 4 ? labs(X) : n / 4; int sg = X > 0 ? -1 : 1, j0 = (int)(n / 2 - st / 2); dv[j0] += sg; dv[j0 + st] -= sg; X += sg * st; }
    g_noRedraw = 1;
    for (j = 0; j < n; j++) if (dv[j]) { RoadPiece *pc = &g_c.piece[a + j]; int v = HS(pc)->curve + dv[j]; if (v > CE_MAXCURVE) v = CE_MAXCURVE; if (v < -CE_MAXCURVE) v = -CE_MAXCURVE;
        HS(pc)->curve = v; Derive(HS(pc), 0xb8); BlockSync(a + j); }
    for (j = 0, T = 0, X = 0; j < n; j++) { T += dv[j]; X += (long)dv[j] * (n - j); }
    PlanForkFields(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("%csmooth: %d..%d - turned by %d, moved by %ld (both 0 = as before), correction %.2f / %.2f", hb ? 'b' : 'a', a, b, T, X, al, be);
    if (path[0]) LOG("%csmooth: saved as %s: %d", hb ? 'b' : 'a', path, SaveRrcTo(path));
    free(o); free(dv); }
#undef HS
static void SampleBSmooth(const char *spec) { SampleBSmoothH(spec, 1); }
/* the same on road A over a fork's stretch (user 2026-12-13 "reduce the turn angles abit on pch fork 2 path A"; CE_ASMOOTH="<a> <b> <sigma> <path>"): its bends spread
   wider, each turning as much in all, A's direction and place from b on as before - so B's join is untouched */
static void SampleASmooth(const char *spec) { SampleBSmoothH(spec, 0); }
/* a ground picture painted on one side of a fork's road B (user, 2026-12-11, Pacific Highway's second fork: "the terrain seems abit wrong on the left side p1
   onwards" - the course's own ploughed fields; CE_BPAINT="<a> <b> <side 0 left|1 right> <c0> <c1> <name> <path>": cells c0..c1, 0 verge, 1..3 P0..P2, 4 P3) */
static void SampleBPaint(const char *spec)
{   int a = 0, b = 0, sd = 0, c0 = 0, c1 = 0; char name[32] = "", path[512] = "";
    if (!g_ra.ext || sscanf(spec, "%d %d %d %d %d %31s %511[^\n]", &a, &b, &sd, &c0, &c1, name, path) < 6 || a < 1 || b < a || b >= g_c.n) { LOG("bpaint: no course / bad spec"); return; }
    g_noRedraw = 1; SampleCells(2, name, a, b - a + 1, 1, sd, c0, c1); g_half = 0;
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("bpaint: %s on %d..%d", name, a, b);
    if (path[0]) LOG("bpaint: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, the user's game notes of 2026-12-06 17:39 .. 17:47 (CE_PCHNOTES8 = the path to save to; idempotent): 1307 ("put a fence here too please or safety rail"):
   the left's guard rail from 1285 to 1335 (on the verge's middle), where the side is terrain with no buildings, footpath or water */
static void SamplePchNotes8(const char *path)
{   int k, n = 0, sd = 0;
    if (!g_ra.ext || g_c.n < 2000) { LOG("pchnotes8: no course"); return; }
    g_noRedraw = 1;
    for (k = 1285; k < 1336; k++) { const RoadSection *s = &g_c.piece[k].halfA;
        if (g_c.piece[k].layout == 2 || C3_SideWalk(&g_ra, s, k, 0, sd) || C3_SideBld(&g_ra, s, k, 0, sd) || (C3_SideCells(&g_ra, s, k, 0, sd, C3_GWATER) & 3) || C3_SideKind(&g_ra, s, k, 0, sd) != SEC_PROFILE
            || (s->kindArg[0] != 0 && s->kindArg[0] != 5)) { LOG("pchnotes8: %d left skipped (kind %d arg %d)", k, s->kind, s->kindArg[0]); continue; }
        RailSide(k, 0, sd, 1, 1); BlockSync(k); n++; }
    LOG("pchnotes8: guard rail on the left at %d pieces of 1285..1335", n);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes8: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway (user, 2026-12-07: "all turns near water on the right needs safety rails. remember dont do asphalt under it"; CE_PCHRAILS = the path to save to; idempotent):
   the game's guard rail (as the GUARD RAIL brush, on the verge's middle, flush - a rail no longer paves: course3d.h C3_SidePave) on the right of every turn (|curve| >= 12, and 3
   pieces more each end) where the right drops to the sea (a wall of negative height) or has water painted on it; not by buildings, a footpath, a bridge, a junction or a fork */
static void SamplePchRails(const char *path)
{   int k, n = 0, sk = 0, sd = 1; unsigned char *on = (unsigned char *)calloc(g_c.n + 1, 1);
    if (!on || !g_ra.ext || g_c.n < 2000 || g_track != 5) { free(on); LOG("pchrails: no course"); return; }
    g_noRedraw = 1;
    for (k = 0; k < g_c.n; k++) if (abs(g_c.piece[k].halfA.curve) >= 12) { int j;   /* (12, not SampleRails' 20: the bend at 2239 runs at 17..19) */ for (j = k - 3; j <= k + 3; j++) if (j >= 0 && j < g_c.n) on[j] = 1; }
    for (k = 0; k < g_c.n; k++) { const RoadSection *s = &g_c.piece[k].halfA; int drop, wat;
        if (!on[k]) continue;
        drop = s->kind >= SEC_WALL1 && s->kind <= SEC_WALL_SPLIT && s->wall[sd * 3 + 2] < 0;
        wat = C3_SideKind(&g_ra, s, k, 0, sd) == SEC_PROFILE && (C3_SideCells(&g_ra, s, k, 0, sd, C3_GWATER) || C3_SideCells(&g_ra, s, k, 0, sd, C3_GSURF));
        if (!drop && !wat) continue;
        if (g_c.piece[k].layout == 2 || C3_SideWalk(&g_ra, s, k, 0, sd) || C3_SideBld(&g_ra, s, k, 0, sd) || (C3_SideCells(&g_ra, s, k, 0, sd, C3_GBRIDGE) & 1)
            || (C3_SideCells(&g_ra, s, k, 0, sd, C3_GSIDEST) | C3_SideCells(&g_ra, s, k, 0, sd, C3_GTLIGHTS) | C3_SideCells(&g_ra, s, k, 0, sd, C3_GSTOP))
            || (s->kindArg[0] != 0 && s->kindArg[0] != 5)) { if (sk++ < 60 || (k > 2190 && k < 2215)) LOG("pchrails: %d skipped (kind %d lay %d arg %d bld %d walk %d)", k, s->kind, g_c.piece[k].layout, s->kindArg[0],
                                                                C3_SideBld(&g_ra, s, k, 0, sd), C3_SideWalk(&g_ra, s, k, 0, sd)); continue; }
        if (!(s->kindArg[0] == 5 && (s->kindArg[3] & 2))) { RailSide(k, 0, sd, 1, 1); BlockSync(k); n++; LOG("pchrails: %d %s curve %d", k, drop ? "drop" : "water", s->curve); } }
    LOG("pchrails: guard rail on the right at %d pieces, %d skipped", n, sk);
    free(on); g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchrails: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, the "gap here" notes of 2026-12-06 (694 / 804 / 1366 / 1465 / 1547 / 1642; CE_PCHNOTES9 = the path to save to; not idempotent - run once): where a hillside
   stood high beside another part of the course, its flat skirt and cut edge showed as a shelf, a step or a pit (found with the game's RR_PIECEID view).  The user: "lower the start
   of the hill so they smooth together" - on each of those sides the hill keeps its top (P2's height, its outer edge smoothed along the road over 13 pieces) but rises to it from
   the road's edge on a smooth S (verge, P0, P1 only ever lowered), blended in over 8 pieces at each end of the stretch */
static void SamplePchNotes9(const char *path)
{   static const int R[][3] = { { 712, 778, 1 }, { 795, 840, 0 }, { 1362, 1425, 1 }, { 1372, 1400, 0 }, { 1478, 1506, 0 }, { 1478, 1506, 1 }, { 1545, 1572, 0 }, { 1660, 1705, 0 } };
    int r, k, v, n = 0;
    if (!g_ra.ext || g_c.n < 2000) { LOG("pchnotes9: no course"); return; }
    g_noRedraw = 1; TerrBegin();
    for (r = 0; r < (int)(sizeof R / sizeof R[0]); r++) { int a = R[r][0], b = R[r][1], sd = R[r][2], m = b - a + 1, j; double *top = (double *)malloc(sizeof(double) * m), *rel = (double *)malloc(sizeof(double) * m); unsigned char *ok = (unsigned char *)calloc(m, 1);
        if (!top || !rel || !ok) { free(top); free(rel); free(ok); continue; }
        for (k = a; k <= b; k++) { const RoadSection *s = &g_c.piece[k].halfA; int i = k - a;
            ok[i] = g_c.piece[k].layout != 2 && C3_SideKind(&g_ra, s, k, 0, sd) == SEC_PROFILE && !C3_SideWalk(&g_ra, s, k, 0, sd) && !C3_SideBld(&g_ra, s, k, 0, sd) && !(C3_SideCells(&g_ra, s, k, 0, sd, C3_GWATER) & 0x1e) && VtxOk(k, sd, 4);
            if (ok[i]) rel[i] = VtxGet(k, sd, 4) - VtxGet(k, sd, 0); }
        for (k = a; k <= b; k++) { int i = k - a, c = 0; double sum = 0; if (!ok[i]) continue;
            for (j = i - 6; j <= i + 6; j++) if (j >= 0 && j < m && ok[j]) { sum += rel[j]; c++; } top[i] = sum / c; }
        for (k = a; k <= b; k++) { int i = k - a; double w = 1, h0, o0, o4; if (!ok[i] || !TerrRec(k)) continue;
            if (i < 8) w = (i + 1) / 9.0; if (m - 1 - i < 8) { double w2 = (m - i) / 9.0; if (w2 < w) w = w2; } w = w * w * (3 - 2 * w);
            h0 = VtxGet(k, sd, 0); o0 = VtxOut(k, sd, 0); o4 = VtxOut(k, sd, 4);
            for (v = 1; v <= 4; v++) { double f = o4 > o0 + 1 ? (VtxOut(k, sd, v) - o0) / (o4 - o0) : 1, want, now = VtxGet(k, sd, v), d;
                if (f < 0) f = 0; if (f > 1) f = 1;
                want = h0 + top[i] * f * f * (3 - 2 * f);
                d = (want - now) * w; if (v < 4 && d > 0) continue;   /* (the start only lowered) */
                if (fabs(d) >= 1) { VtxAdd(k, sd, v, (int)floor(d + 0.5)); n++; } }
            BlockSync(k); }
        LOG("pchnotes9: %d..%d %s eased", a, b, sd ? "right" : "left"); free(top); free(rel); free(ok); }
    TerrEnd(); LOG("pchnotes9: %d heights moved", n);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes9: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, the hill seen from 1642 (user, 2026-12-06: "the cliff sticks out too much it should be smoothed and more gradual"; CE_PCHNOTES10 = the path to save to; not
   idempotent - run once): the left of 1700..1835 - behind the houses' flat yards P2 stood +1525 over 1500 out (a rock wall, 1712..1724), stepping from +316 at 1711 and to 0 at
   1725, and bumping 0 .. 960 on to 1830.  P2's height is averaged along the road (+-6 pieces), at most +700 (behind houses it now also lies 3.5 x its height out: course3d.h
   C3_Side, C3_HILLRUN), and out to 6500 where no houses stand: a gentle rise, not a wall; eased in over 6 pieces at each end */
static void SamplePchNotes10(const char *path)
{   enum { A = 1700, B = 1835, M = B - A + 1, W = 6, E = 6 }; double org[M + 2 * W], out[M]; int k, i, j, n = 0;
    if (!g_ra.ext || g_c.n < 2000) { LOG("pchnotes10: no course"); return; }
    for (i = 0; i < M + 2 * W; i++) { k = A - W + i; org[i] = VtxOk(k, 0, 4) ? VtxGet(k, 0, 4) - VtxGet(k, 0, 0) : 0; }
    for (i = 0; i < M; i++) out[i] = VtxOut(A + i, 0, 4);
    g_noRedraw = 1; TerrBegin();
    for (i = 0; i < M; i++) { double sum = 0, want, w = 1, d; k = A + i;
        if (!VtxOk(k, 0, 4) || !TerrRec(k)) continue;
        for (j = -W; j <= W; j++) sum += org[i + W + j];
        want = sum / (2 * W + 1); if (want > 700) want = 700;
        if (i < E) w = (i + 1) / (E + 1.0); if (M - 1 - i < E) { double w2 = (M - i) / (E + 1.0); if (w2 < w) w = w2; } w = w * w * (3 - 2 * w);
        d = (want - org[i + W]) * w; if (fabs(d) >= 1) { VtxAdd(k, 0, 4, (int)floor(d + 0.5)); n++; }
        if (out[i] < 6500) VtxOutSet(k, 0, 4, out[i] + (6500 - out[i]) * w);
        BlockSync(k); }
    TerrEnd(); LOG("pchnotes10: %d heights moved on the left of %d..%d", n, A, B);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes10: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, note 1946 of 2026-12-06 ("make the cliff face abit more upright"; CE_PCHNOTES11 = the path to save to; not idempotent - run once): the left's rising walls
   (wall height over 300) from 1918 to 2300 - their face's top (wall x1) moved in to 40 % of its run from the foot (x0), at least 350: a face of some 60 degrees, not 35 */
static void SamplePchNotes11(const char *path)
{   int k, n = 0;
    if (!g_ra.ext || g_c.n < 2400) { LOG("pchnotes11: no course"); return; }
    g_noRedraw = 1;
    for (k = 1918; k <= 2300; k++) { RoadSection *s = &g_c.piece[k].halfA; int sk = C3_SideKind(&g_ra, s, k, 0, 0); double run, nr;
        if (g_c.piece[k].layout == 2 || sk < SEC_WALL1 || sk > SEC_WALL_SPLIT || s->wall[2] <= 300) continue;
        run = s->wall[1] - s->wall[0]; nr = run * 0.4; if (fabs(nr) < 350) nr = run < 0 ? -350 : 350; if (fabs(nr) >= fabs(run)) continue;
        s->wall[1] = s->wall[0] + (int)floor(nr + 0.5); BlockSync(k); n++; }
    LOG("pchnotes11: %d left cliff faces made steeper", n);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes11: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, editor notes of 2026-12-07 (CE_PCHNOTES12 = the path to save to; not idempotent - run once): (1) "bring the hill closer to the road please dont leave a gap
   from 1274 all the way to the fork": the left of 1274..1399 lay flat ~2800 out before its hill (P0 at 2804 - at 1270 the hill starts 1224 out) - P0..P2 moved in together so
   P0 is at 1224, eased in over the first 6 pieces; (2) "flatten down the cliffs please should be no cliffs in the water": the fork's road B (1400..1699) right side rose +300..+560
   3000..6000 out, standing out of the sea beside it as a long brown wall - B's right P0..P2 at the sea side's heights before the fork (1396: -10 / -40 / -110), P1..P3 its water */
static void SamplePchNotes12(const char *path)
{   int k, v, n1 = 0, n2 = 0, h0 = g_half; double want[3];
    if (!g_ra.ext || g_c.n < 1800) { LOG("pchnotes12: no course"); return; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = 1274; k <= 1399; k++) { double o2 = VtxOut(k, 0, 2), sh, w = 1;
        if (!VtxOk(k, 0, 4) || o2 < 1500 || !TerrRec(k)) continue;
        if (k - 1274 < 6) { w = (k - 1274 + 1) / 7.0; w = w * w * (3 - 2 * w); }
        sh = (o2 - 1224) * w;
        for (v = 2; v <= 4; v++) VtxOutSet(k, 0, v, VtxOut(k, 0, v) - sh);
        BlockSync(k); n1++; }
    for (v = 2; v <= 4; v++) want[v - 2] = VtxGet(1396, 1, v) - VtxGet(1396, 1, 0);
    g_half = 1;
    for (k = 1400; k <= 1705 && k < g_ra.next; k++) { int c;
        if (g_c.piece[k].layout != 2 || !VtxOk(k, 1, 4) || !TerrRec(k)) continue;
        for (v = 2; v <= 4; v++) { double d = want[v - 2] - (VtxGet(k, 1, v) - VtxGet(k, 1, 0)); if (fabs(d) >= 1) VtxAdd(k, 1, v, (int)floor(d + 0.5)); }
        for (c = 2; c <= 4; c++) { unsigned short *sa, *sb, *va = CellVal(&g_ra.ext[1396], 0, 1, c, &sa), *vb = CellVal(&g_ra.ext[k], 1, 1, c, &sb); *vb = *va; if (sb && sa) *sb = *sa; }
        BlockSync(k); n2++; }
    g_half = h0; TerrEnd();
    LOG("pchnotes12: hill moved in on %d pieces (left of 1274..1399), fork B's right at the sea on %d pieces (want %.0f %.0f %.0f)", n1, n2, want[0], want[1], want[2]);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes12: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, 2026-12-07 ("the fork has like some weird asphalt texture it shoudl be grass"; CE_PCHNOTES13 = the path to save to): the ground between the forks' two roads -
   the inner sides of A and B (C3_FitInner; else A's right, B's left), P0..P3 - the side's own ground (cell 0: the track's hill grass; A's left P0 there was a RAIL FENCE: copied,
   a fence stood in the wedge - user, "the fence should be a safety rail not a fence") */
static void SamplePchNotes13(const char *path)
{   int k, c, n = 0, h;
    if (!g_ra.ext || g_c.n < 3400) { LOG("pchnotes13: no course"); return; }
    for (k = 0; k < g_c.n && k < g_ra.next; k++) {
        if (g_c.piece[k].layout != 2) continue;
        for (h = 0; h < 2; h++) { int fi = C3_FitInner(&g_c, k, h), sd = fi >= 0 ? fi : !h;
            for (c = 1; c <= 4; c++) { unsigned short *ss, *sv = CellVal(&g_ra.ext[k], h, sd, c, &ss); *sv = 0; if (ss) *ss = 0; } }
        BlockSync(k); n++; }
    LOG("pchnotes13: the ground between the roads grass on %d fork pieces", n);
    Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes13: saved as %s: %d", path, SaveRrcTo(path)); }
/* a fork's last pieces before the join (user, 2026-12-13 at Pacific Highway 3239: "it has a grass texture on the road and right ... should only be the same sand etc on
   the right"; CE_COPYBRIGHT="<from> <to> <path>"): road A's right side painted as road B's right - B ends early on its own path (course3d.h C3_BTail, B's last pieces
   left out), the view goes on A's frames and A's right, the inner side's hill grass (CE_PCHNOTES13), stood where B's beach was.  Inside the fork A's right is cut away
   under the middle, so the paint shows only there */
static void CopyBRight(const char *arg)
{   int k0 = 0, k1 = -1, k, i, n = 0; char path[MAX_PATH] = "";
    if (sscanf(arg, "%d %d %259[^\n]", &k0, &k1, path) < 2 || !g_ra.ext) { LOG("copybright: bad args"); return; }
    for (k = k0; k <= k1 && k < g_c.n && k < g_ra.next; k++) { RrcExtra *x = &g_ra.ext[k];
        if (g_c.piece[k].layout != 2) continue;
        for (i = 0; i < 3; i++) { x->band[0][1][i] = x->band[1][1][i]; x->bandSet[0][1][i] = x->bandSet[1][1][i]; }
        for (i = 0; i < 2; i++) { x->cell[0][1][i] = x->cell[1][1][i]; x->cellSet[0][1][i] = x->cellSet[1][1][i]; x->lift[0][1][i] = x->lift[1][1][i]; }
        x->edge[0][1] = x->edge[1][1]; x->edgeSet[0][1] = x->edgeSet[1][1]; x->gutter[0][1] = x->gutter[1][1]; x->walk[0][1] = x->walk[1][1];
        x->sideKind[0][1] = x->sideKind[1][1]; x->bld[0][1] = x->bld[1][1]; x->bldCode[0][1] = x->bldCode[1][1]; x->fac[0][1] = x->fac[1][1]; x->facSet[0][1] = x->facSet[1][1];
        x->holeWater[0][1] = x->holeWater[1][1];
        if (x->band[1][1][0]) {   /* (all of it B's verge sand: what shows past B's end is A's ground, low - B's own sea and surf bands came out a blue wedge there) */
            for (i = 0; i < 3; i++) { x->band[0][1][i] = x->band[1][1][0]; x->bandSet[0][1][i] = x->bandSet[1][1][0]; }
            x->cell[0][1][1] = x->band[1][1][0]; x->cellSet[0][1][1] = x->bandSet[1][1][0]; }
        BlockSync(k); n++; }
    LOG("copybright: road A's right painted as B's on %d pieces (%d..%d)", n, k0, k1);
    Redraw(); g_dirty = 1;
    if (path[0]) LOG("copybright: saved as %s: %d", path, SaveRrcTo(path)); }
/* a quiet stretch of sand made a busy beach (user, 2026-12-13 at Pacific Highway 3939..4105: "the sand on the right put more beach umbrellas and beach things on it";
   CE_BEACHBUSY="<from> <to> <path>"): the right side's P0 / P1 cells of plain sand (SANDW - the coast's quiet stretches, SamplePchCoast) painted BEACH, whose cells grow
   umbrellas, towels, people (course3d.h C3_BeachFloor); single-road pieces, road A */
static int SampleCellHas(int k, int hh, int sd, int c, unsigned g);   /* (below) */
static void BeachBusy(const char *arg)
{   int k0 = 0, k1 = -1, k, c, n = 0, m = 0; char path[MAX_PATH] = "";
    if (sscanf(arg, "%d %d %259[^\n]", &k0, &k1, path) < 2 || !g_ra.ext || !SampleChoose(2, "BEACH")) { LOG("beachbusy: bad args / no BEACH"); return; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = k0; k <= k1 && k < g_c.n && k < g_ra.next; k++) { if (g_c.piece[k].layout == 2) continue; m++;
        for (c = 1; c <= 2; c++) if (SampleCellHas(k, 0, 1, c, 6)) { PicPaintAt(k, 2, c); n++; } }
    TerrEnd();
    LOG("beachbusy: %d plain sand cells painted BEACH on %d pieces (%d..%d)", n, m, k0, k1);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path[0]) LOG("beachbusy: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, editor notes 2026-12-13 13:04 .. 13:05 (CE_PCHNOTES21 = the path to save to): (1) 4120 .. 4160 the left's speckled original ground ("what is this texture
   can we replace it with something nicer on the eyes?") -> SANDGRASS on P0 / P1; (2) 4168 .. 4202 the right's plain sand ("put black boulders or rock surfaces on it ...
   raised ones") -> SCREE on P0 / P1 (course3d.h C3_RockFloor: black boulders by the sea); (3) the WINNERY building on the beach at 4344 ("move this to the left side of the
   road and put beach umbrellas etc here") -> the same distance out on the left, the right's plain sand 4320 .. 4370 BEACH */
static void SamplePchNotes21(const char *path)
{   int k, j, mv = 0; char b[64];
    if (!g_ra.ext || g_c.n < 4400) { LOG("pchnotes21: no course"); return; }
    g_noRedraw = 1;
    SampleCells(2, "SANDG", 4118, 45, 0, 0, 1, 1);   /* (the strip by the road only - dying grass, SANDG with its yellow tufts: user 2026-12-13; LAWN before that, the hill's mowed grass - SANDGRASS on P0 .. P1 was a checkerboard over the whole hillside) */
    for (k = 4118; k <= 4162; k++) { unsigned short *ss, *sv = CellVal(&g_ra.ext[k], 0, 0, 2, &ss); *sv = 0; if (ss) *ss = 0; BlockSync(k); }   /* (P1: the original again) */
    SampleCells(2, "SCREE", 4166, 38, 0, 1, 1, 2);
    for (k = 4340; k <= 4348; k++) { RoadSection *s = &g_c.piece[k].halfA;
        for (j = 0; j < s->rowN && j < 8; j++) if (s->rowX[j] > 1000) { s->rowX[j] = -s->rowX[j]; mv++; }
        BlockSync(k); }
    g_noRedraw = 0;
    _snprintf(b, sizeof b, "4320 4370 %s", ""); BeachBusy(b);
    LOG("pchnotes21: SANDGRASS left 4118..4162, SCREE right 4166..4203, %d far right objects at 4340..4348 to the left, beach 4320..4370", mv);
    Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes21: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Sierra, game notes 2026-12-15 00:29 .. 00:34 (CE_SIERRANOTES6 = the path to save to): (1) 501, fork 1's road B ("put some houses on the right here or fill it up"): B's
   right side where its first band is plain CONCRETE - forest buildings from the verge's edge out (A's left's kind there, else the mix), the band a front LAWN; (2) 961 ("the right
   hand side should be texture grass, it just looks green"): 955 .. 1011's right bands P0 -> P1 and P1 -> P2 as 1012's (the meadow's pictures); (3) 1059 ("there's a gap
   on the far right"): not done (see below); (4) 1386 / 1449 ("bring the terrain closer to the road",
   "way too much space on the left and right of the road"): 1380 .. 1600, each side whose first band is CONCRETE - that band 100 wide, P0 .. P2 brought in with it (the lake's
   railing, the water, the bushes, the walls) */
static void SampleSierraNotes6(const char *path)
{   const unsigned short CONC = (unsigned short)(RRC_BAND | RRC_GEN | C3_GCONCRETE), LAWN = (unsigned short)(RRC_BAND | RRC_GEN | C3_GLAWN), FOR = (unsigned short)(RRC_BAND | RRC_GEN | 0);   /* (REDWOOD: standing trees - FOREST's wall stood up as a block on the crest) */
    int k, sd, nh = 0, ng = 0, nf = 0, nn = 0, h0 = -1, h1 = -1;
    if (!g_ra.ext || g_c.n < 1700 || g_ra.next < 1700) { LOG("sierranotes6: no course"); return; }
    g_noRedraw = 1; TerrBegin();
    for (k = 386; k <= 769; k++) { RrcExtra *x = &g_ra.ext[k]; const RoadSection *s = &g_c.piece[k].halfB; int fa;
        if (g_c.piece[k].layout != 2 || x->band[1][1][0] != CONC || C3_SideKind(&g_ra, s, k, 1, 1) != SEC_PROFILE) continue;
        fa = FacIsCabin(g_ra.ext[k].fac[0][0]) >= 0 ? g_ra.ext[k].fac[0][0] : (int)(RRC_BAND | RRC_GEN | (C3_CABGEN + C3_CAB_MIX));
        if (!x->bldCode[1][1] || x->bldCode[1][1] == 0xff) { int c = FacDonorCode(k); x->bldCode[1][1] = (unsigned char)(c < 0 ? 0xff : c); }
        x->bld[1][1] = (unsigned char)CellBld(1); x->fac[1][1] = (unsigned short)fa; x->facSet[1][1] = 0;
        x->band[1][1][0] = LAWN; x->bandSet[1][1][0] = 0;
        if (h0 < 0) h0 = k; h1 = k; nh++; BlockSync(k); }
    for (k = 955; k <= 1011; k++) { RrcExtra *x = &g_ra.ext[k], *d = &g_ra.ext[1012]; int b;
        if (g_c.piece[k].layout == 2) continue;
        for (b = 1; b < 3; b++) { x->band[0][1][b] = d->band[0][1][b]; x->bandSet[0][1][b] = d->bandSet[0][1][b]; }
        ng++; BlockSync(k); }
    (void)FOR;   /* ((3) not done: FOREST / REDWOOD past P2 stood up as a wall of trunks over the meadow, its crest repainted or 1140 .. 1175 repainted left the grey patch as it was) */
    for (k = 1380; k <= 1600; k++) { int ch = 0;
        if (g_c.piece[k].layout == 2) continue;
        for (sd = 0; sd < 2; sd++) { double o1, o2, d; int v;
            if (g_ra.ext[k].band[0][sd][0] != CONC || C3_SideKind(&g_ra, &g_c.piece[k].halfA, k, 0, sd) != SEC_PROFILE) continue;
            o1 = VtxOut(k, sd, 1); o2 = VtxOut(k, sd, 2); d = (o2 - o1) - 100; if (d < 20) continue;
            if (!ch) { TerrRec(k); ch = 1; }
            for (v = 2; v <= 4; v++) VtxOutSet(k, sd, v, VtxOut(k, sd, v) - d);
            nn++; }
        if (ch) BlockSync(k); }
    TerrEnd(); g_noRedraw = 0;
    LOG("sierranotes6: B right houses %d pieces (%d..%d), meadow right %d, crest green %d, sides narrowed %d", nh, h0, h1, ng, nf, nn);
    Redraw(); g_dirty = 1;
    if (path) LOG("sierranotes6: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Sierra, editor notes 2026-12-15 01:12 .. 01:26 and game notes 00:31 (CE_SIERRANOTES7 = the path to save to):
   (1) 763 / 823 ("the yellow lane should be the middle one", "the yellow lane here is a bit misaligned, it should be the middle of the 4 lanes just before it"): past fork 1's join
       the four lanes 770 .. 811 all ran one way (laneL 0, no centre line) - now two each way (the centre line in the middle, 500), eased over 812 .. 825 onto the three-lane road's
       centre line (0 at 826) - lane edges and road edges as they were;
   (2) 865 ("extend the hill all the way ... p1, p2 should match the height"): the right's hill (P1 +390, P2 +1400, as at 951) on back to 862, eased in over 862 .. 868;
   (3) 943 ("this plain green should be textured like its neighbouring segments"): right cells P1 .. P3 left unpainted on 939 .. 1029 get the nearest earlier piece's picture;
   (4) 1059 / 1070 ("a gap on the far right", "raise the height of this valley ... to fill the gap"): the right's P2 in 990 .. 1170 raised to the lower of the highest within 60
       pieces behind and the highest within 60 ahead (in course heights - the road dips 3700 there and the fields with it), P1 by 0.45 of that, eased over 8 at the ends;
   (5) 2478 / 2542 ("make the water cover the distance and gap", "make this cliff face"): the lake on the left (P3 water) one level - its lowest, where the shore drops 1800 - the
       shore's foot (P2) set to it all along (the water had followed the climbing road, 2400 higher at the far end: planes stacked at the horizon); the steep SCREE face is drawn
       as rock in the game (course3d.h C3_ScreeFace) */
static void SampleSierraNotes7(const char *path)
{   int k, n1 = 0, n2 = 0, n3 = 0, n4 = 0, n5 = 0; double mx4 = 0, Hl = 1e30;
    static double A[8192];
    if (!g_ra.ext || g_c.n < 2700 || g_ra.next < 2700 || !g_c.frame) { LOG("sierranotes7: no course"); return; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = 770; k <= 825; k++) { RoadSection *s = &g_c.piece[k].halfA; double t = k <= 811 ? 0 : (k - 811) / 15.0, C; int lL, lR;   /* (1) */
        if (g_c.piece[k].layout == 2) continue;
        t = t * t * (3 - 2 * t); C = 500 * (1 - t);
        if (C < s->laneEdgeL + 1 || C > s->laneEdgeR - 1) { LOG("sierranotes7: lanes %d centre %.0f outside %d .. %d", k, C, s->laneEdgeL, s->laneEdgeR); continue; }
        lL = (int)floor((C - s->laneEdgeL) * 256.0 / 250 + 0.5); lR = (int)floor((s->laneEdgeR - C) * 256.0 / 250 + 0.5);
        TerrRec(k);
        LOG("sierranotes7: lanes %d off %d -> %.0f, lanes %d/%d -> %d/%d (edges %d %d)", k, s->offset, C, s->laneL, s->laneR, lL, lR, s->laneEdgeL, s->laneEdgeR);
        s->offset = (int)floor(C + 0.5); s->laneL = lL; s->laneR = lR; s->lanesL = (unsigned char)((unsigned)(lL + 0xff) >> 8); s->lanesR = (unsigned char)((unsigned)(lR + 0xff) >> 8);
        BlockSync(k); n1++; }
    for (k = 862; k <= 950; k++) { double w = k < 868 ? (k - 861) / 7.0 : 1, p1, p2, t1, t2, b;   /* (2) */
        if (g_c.piece[k].layout == 2 || !VtxOk(k, 1, 4)) continue;
        w = w * w * (3 - 2 * w); b = VtxGet(k, 1, 0); p1 = VtxGet(k, 1, 3) - b; p2 = VtxGet(k, 1, 4) - b; t1 = 390 * w; t2 = 1400 * w;
        if (p1 >= t1 - 2 && p2 >= t2 - 2) continue;
        TerrRec(k);
        if (t1 > p1 + 2) VtxAdd(k, 1, 3, (int)floor(t1 - p1 + 0.5));
        p2 = VtxGet(k, 1, 4) - VtxGet(k, 1, 0); if (t2 > p2 + 2) VtxAdd(k, 1, 4, (int)floor(t2 - p2 + 0.5));
        BlockSync(k); n2++; }
    {   unsigned short dv[5] = { 0 }, ds[5] = { 0 }; int have[5] = { 0 };   /* (3) */
        for (k = 930; k <= 1029; k++) { RrcExtra *x = &g_ra.ext[k]; int c, ch = 0;
            if (g_c.piece[k].layout == 2) continue;
            for (c = 2; c <= 4; c++) { unsigned short *set = NULL, *v = CellVal(x, 0, 1, c, &set);
                if (!v) continue;
                if (*v) { dv[c] = *v; ds[c] = set ? *set : 0; have[c] = 1; }
                else if (have[c]) { *v = dv[c]; if (set) *set = ds[c]; ch = 1; } }
            if (ch) { BlockSync(k); n3++; } } }
    {   enum { K0 = 990, K1 = 1170, M = 60 }; int j;   /* (4) */
        for (k = K0 - M; k <= K1 + M; k++) A[k] = g_c.piece[k].layout != 2 && VtxOk(k, 1, 4) ? g_c.frame[k].y + VtxGet(k, 1, 4) - VtxGet(k, 1, 0) : -1e30;
        for (k = K0; k <= K1; k++) { double mb = -1e30, ma = -1e30, H, d, w = (double)(k - K0 < K1 - k ? k - K0 : K1 - k) / 8.0;
            if (A[k] < -1e29) continue;
            for (j = k - M; j <= k; j++) if (A[j] > mb) mb = A[j];
            for (j = k; j <= k + M; j++) if (A[j] > ma) ma = A[j];
            H = mb < ma ? mb : ma; if (w > 1) w = 1; d = (H - A[k]) * w;
            if (d < 20) continue;
            TerrRec(k); VtxAdd(k, 1, 3, (int)floor(d * 0.45 + 0.5)); VtxAdd(k, 1, 4, (int)floor(d + 0.5)); BlockSync(k); n4++; if (d > mx4) mx4 = d;
            if (k % 10 == 0) LOG("sierranotes7: valley %d road %.0f P2 %.0f -> %.0f", k, g_c.frame[k].y, A[k], A[k] + d); } }
    for (k = 2455; k <= 2610; k++) { const RoadSection *s = &g_c.piece[k].halfA; double a;   /* (5) the lake's level */
        if (g_c.piece[k].layout == 2 || !(C3_SideCells(&g_ra, s, k, 0, 0, C3_GWATER) & 16) || !VtxOk(k, 0, 4)) continue;
        a = g_c.frame[k].y + VtxGet(k, 0, 4) - VtxGet(k, 0, 0); if (a < Hl) Hl = a; }
    if (Hl < 1e29) for (k = 2455; k <= 2610; k++) { const RoadSection *s = &g_c.piece[k].halfA; double cur, want;
        if (g_c.piece[k].layout == 2 || !(C3_SideCells(&g_ra, s, k, 0, 0, C3_GWATER) & 16) || !VtxOk(k, 0, 4)) continue;
        cur = VtxGet(k, 0, 4) - VtxGet(k, 0, 0); want = Hl - g_c.frame[k].y;
        if (fabs(want - cur) < 3) continue;
        TerrRec(k); VtxAdd(k, 0, 4, (int)floor(want - cur + 0.5)); BlockSync(k); n5++; }
    TerrEnd(); g_noRedraw = 0;
    LOG("sierranotes7: lanes %d, hill %d, cells %d, valley %d (most %.0f), lake %d at %.0f", n1, n2, n3, n4, mx4, n5, Hl);
    Redraw(); g_dirty = 1;
    if (path) LOG("sierranotes7: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Peninsula's notes of 2026-12-15 02:31 .. 02:35 (CE_PENNOTES1=<path to save to>): along the left side's sea cliff (P1 SEA CLIFF, 4064 .. 4485) the game's guard rail on the
   verge (as the GUARD RAIL brush, flush) and P0's scree - its boulders - gravel (note at 4129 "the side props are wrong here on the left, safety rails here please on the left") */
static void SamplePenNotes1(const char *path)
{   int k, n = 0, ng = 0;
    if (!g_ra.ext || g_c.n < 4600 || g_ra.next < 4600) { LOG("pennotes1: no course"); return; }
    g_noRedraw = 1;
    for (k = 4064; k <= 4485; k++) { RoadSection *s = &g_c.piece[k].halfA; RrcExtra *x = &g_ra.ext[k]; unsigned short *set = NULL, *v;
        if (g_c.piece[k].layout == 2 || !C3_ExtSideHas(&g_ra, k, 0, 0, C3_GSEACLIFF) || (s->kindArg[0] != 0 && s->kindArg[0] != 5)) continue;
        RailSide(k, 0, 0, 1, 1); n++;
        v = CellVal(x, 0, 0, 1, &set);
        if (v && (*v & 0xff) == C3_GSCREE && (*v & ~0xffu) == (RRC_BAND | RRC_GEN)) { *v = (unsigned short)(RRC_BAND | RRC_GEN | C3_GGRAVEL); ng++; }
        BlockSync(k); }
    g_noRedraw = 0;
    LOG("pennotes1: guard rails on %d pieces' left, %d P0 scree to gravel", n, ng);
    Redraw(); g_dirty = 1;
    if (path) LOG("pennotes1: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Peninsula's level 3 a marsh (user, 2026-12-15 "for L3 it should be marsh land swamp left and right ... tuffs coming out of dark swampy water. put safety railings on most of
   the road. try to have some space between the swamp and back to grass again for the houses"; CE_PENMARSH=<path to save to>): 2717 .. 3639 both sides - the verge kept, P0 .. P3
   grass (SANDGRASS) for the first and last stretch, WATER between (the game draws it as the marsh: course3d.h C3_Marsh), P0 .. P2 60 under the verge's edge there, flat; the
   game's guard rail on the verge all along the water */
static void SamplePenMarsh(const char *path)
{   enum { K0 = 2717, M0 = 2790, M1 = 3560, K1 = 3639 }; int k, side, nw = 0, ng = 0, nr = 0, nh = 0;
    if (!g_ra.ext || g_c.n < 4600 || g_ra.next < 4600) { LOG("penmarsh: no course"); return; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = K0; k <= K1; k++) { RrcExtra *x = &g_ra.ext[k]; int marsh = k >= M0 && k <= M1, ch = 0;
        if (g_c.piece[k].layout == 2) continue;
        for (side = 0; side < 2; side++) { int c, v, bl = side == 1 && k >= 3028 && k < 3380 && g_c.piece[k].halfA.laneR == 0;   /* (bl: the riders' right-hand lanes run over
                                                                    this side's verge and P0 - the track's own split made single road, B not drawn: P0 kept solid, a concrete shoulder at road level, no rail) */
            unsigned short g = (unsigned short)(RRC_BAND | RRC_GEN | (marsh ? C3_GWATER : C3_GLAWN));
            if (C3_SideBld(&g_ra, &g_c.piece[k].halfA, k, 0, side)) continue;   /* (the houses' lots: left as they are) */
            for (c = 1; c <= 4; c++) { unsigned short gg = bl && c == 1 ? (unsigned short)(RRC_BAND | RRC_GEN | C3_GCONCRETE) : g, *set = NULL, *pv = CellVal(x, 0, side, c, &set); if (pv && *pv != gg) { *pv = gg; if (set) *set = 0; ch = 1; if (marsh) nw++; else ng++; } }
            if (marsh && VtxOk(k, side, 4)) { int moved = 0; for (v = 2; v <= 4; v++) { double want = bl && v == 2 ? 0 : -60, cur = VtxGet(k, side, v) - VtxGet(k, side, 1); if (fabs(cur - want) > 2) { if (!moved) { TerrRec(k); moved = 1; } VtxAdd(k, side, v, (int)floor(want - cur + 0.5)); } } nh += moved; ch |= moved; }
            if (!bl && (marsh || (k >= M0 - 12 && k <= M1 + 12))) { RoadSection *rs = &g_c.piece[k].halfA; if (rs->kindArg[0] == 0 || rs->kindArg[0] == 5) { RailSide(k, 0, side, 1, 1); nr++; ch = 1; } } }
        if (ch) BlockSync(k); }
    TerrEnd(); g_noRedraw = 0;
    LOG("penmarsh: water %d cells, grass %d cells, heights %d sides, rails %d sides", nw, ng, nh, nr);
    Redraw(); g_dirty = 1;
    if (path) LOG("penmarsh: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Peninsula's own forks gone for good (user, 2026-12-15 "there is no fork there so why still list it? remove the fork/join properties if there is no fork there"; "youve also
   removed a lane weirdly there with too much space on the side walk"): the track's splits are single road A (g_optNoTrackForks) but A kept its half of the split - the right lanes
   (B's: 1044..1443, 3028..3380, 4080..4925) missing, the riders riding them over the verge.  Every such piece's A right side out to B's outer edge (lanes, edge, lane lines, verge,
   profile, walls, objects moved with it - LaneSetMin), B made A again, the joins' marker lanes as the road on; then the marsh again (its shoulder rule gone with the lanes).  CE_PENUNFORK=<path> */
static void SamplePenUnfork(const char *path)
{   int k, n = 0, h0 = g_half;
    if (!g_ra.ext || g_c.n < 4600 || g_ra.next < 4600) { LOG("penunfork: no course"); return; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = 1; k < g_c.n && k < g_ra.next; k++) { RoadPiece *p = &g_c.piece[k]; RoadSection *a = &p->halfA; const RoadSection *b = &p->halfB; int want;
        if (p->layout != 0 || b->edgeR <= a->edgeR + 100 || b->edgeR < 400) continue;   /* (layout 0: a split of the track's own made single road - g_optNoTrackForks) */
        want = (b->edgeR * 256 + 125) / 250;
        TerrRec(k); LaneSetMin(k, 1, want, 0); BlockSync(k); n++; }
    for (k = 1; k < g_c.n && k < g_ra.next; k++) { RoadPiece *p = &g_c.piece[k]; RoadSection *a = &p->halfA;   /* (the joins' marker pieces: lanes 257 / 1 with the full edge - as the road on) */
        if (p->layout != 0 || (a->laneR & 0xff) != 1 || k + 1 >= g_c.n) continue;
        {   const RoadSection *q = &g_c.piece[k - 1].halfA; int i;   /* (its right side as the piece before's - lanes, edges, verge, profile points, walls: its verge had stayed on the half road's
                                                                         edge, the rail swinging in across the lanes - seen at 3380) */
            TerrRec(k);
            a->laneR = q->laneR; a->lanesR = q->lanesR; a->edgeR = q->edgeR; a->laneEdgeR = q->laneEdgeR; a->extR = q->extR; a->outerR = q->outerR; a->shoulderW[1] = q->shoulderW[1];
            for (i = 0; i < 3; i++) { a->profile[(i * 2 + 1) * 2] = q->profile[(i * 2 + 1) * 2]; a->profile[(i * 2 + 1) * 2 + 1] = q->profile[(i * 2 + 1) * 2 + 1]; }
            a->wall[3] = q->wall[3]; a->wall[4] = q->wall[4]; a->width = a->laneEdgeR - a->laneEdgeL; }
        p->halfB = p->halfA; BlockSync(k); n++; }
    TerrEnd(); g_noRedraw = 0; g_half = h0;
    LOG("penunfork: %d pieces of the track's own splits made the whole road", n);
    SamplePenMarsh(NULL);
    Redraw(); g_dirty = 1;
    if (path) LOG("penunfork: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Peninsula's notes of 2026-12-15 evening (CE_PENNOTES2=<path>): (1) never more than 2 lanes a side on the single road ("why does this map start with 6 lanes can you just
   reduce it to 4, 2 on either side" at 136, "should really be only 4 lanes here too" at 1111) - LaneSetMin moves the verge and all beyond it in with the edge; (2) 1840 .. 2140 the
   hedges and shrubs nearer the road on both sides ("bring the left wall closer", "too much gap on the right", "both sides ... way too much gap", "still too much space on the left
   here reduce the space between road and shrubs" - 1880, 1985, 2066, 1937): P1 150 past P0, P2 550 past that, eased in over 12 pieces at each end; (3) three T junctions around
   2267, apart ("can you put some intersections here please, space them out abit"): a side street to P3 with a stop sign, right / left / right */
static void SamplePenNotes2(const char *path)
{   int k, sd, nl = 0, nw = 0, nj = 0, nm = 0, h0 = g_half; static const int jk[3][2] = { { 2195, 1 }, { 2267, 0 }, { 2340, 1 } };
    if (!g_ra.ext || g_c.n < 4600 || g_ra.next < 4600) { LOG("pennotes2: no course"); return; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = 0; k < g_c.n && k < g_ra.next; k++) { RoadPiece *p = &g_c.piece[k]; RoadSection *a = &p->halfA; int ch = 0;
        if (p->layout == 2) continue;   /* (the forks as they are) */
        if (a->laneL > 0x200) { if (!ch) TerrRec(k); ch = 1; LaneSetMin(k, 0, 0x200, 0); }
        if (a->laneR > 0x200) { if (!ch) TerrRec(k); ch = 1; LaneSetMin(k, 1, 0x200, 0); }
        if (ch) { BlockSync(k); nl++; } }
    for (k = 1828; k <= 2152 && k < g_c.n; k++) { double w = k < 1840 ? (k - 1827) / 13.0 : k > 2140 ? (2153 - k) / 13.0 : 1.0; int ch = 0;
        if (g_c.piece[k].layout == 2) continue;
        for (sd = 0; sd < 2; sd++) { double o2, o3, o4, n3, n4;
            if (!VtxOk(k, sd, 4)) continue;
            o2 = VtxOut(k, sd, 2); o3 = VtxOut(k, sd, 3); o4 = VtxOut(k, sd, 4);
            if (o3 < o2 + 600) continue;
            n3 = o3 + (o2 + 150 - o3) * w; n4 = o4 + (n3 + 550 - o4) * w;
            if (!ch) TerrRec(k); ch = 1;
            VtxOutSet(k, sd, 3, n3); VtxOutSet(k, sd, 4, n4); }
        if (ch) { BlockSync(k); nw++; } }
    for (k = 2717; k <= 3639 && k < g_ra.next; k++) { int c, ch = 0; unsigned short g = (unsigned short)(RRC_BAND | RRC_GEN | C3_GLAWN);   /* (4) the marsh's land LAWN, not SANDGRASS
                                                                            ("this texture is awful can you change it please" at 2746; "the terrain looks horribel" at 2724) */
        if (g_c.piece[k].layout == 2) continue;
        for (sd = 0; sd < 2; sd++) for (c = 1; c <= 4; c++) { unsigned short *set = NULL, *pv = CellVal(&g_ra.ext[k], 0, sd, c, &set);
            if (pv && *pv == (unsigned short)(RRC_BAND | RRC_GEN | C3_GSANDGRASS)) { *pv = g; if (set) *set = 0; ch = 1; } }
        if (ch) { BlockSync(k); nm++; } }
    TerrEnd(); g_noRedraw = 0; g_half = h0;
    for (k = 0; k < 3; k++) { int j = jk[k][0], s2 = jk[k][1];
        if (SampleSplitIn(j - 6, 14) || SampleSpecialIn(j - 6, 14)) { LOG("pennotes2: junction %d skipped", j); continue; }
        SamplePaint(0, "JUNCTION", j, 2, 0, 0, 6); SampleCells(2, "SIDE STREET", j, 2, 0, s2, 0, 4); SamplePaint(2, "STOP SIGN", j + 2, 1, 0, s2, 0); nj++; }
    LOG("pennotes2: lanes cut to 2 a side on %d pieces, hedges nearer on %d, %d junctions, marsh land lawn on %d", nl, nw, nj, nm);
    Redraw(); g_dirty = 1;
    if (path) LOG("pennotes2: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Peninsula's marsh road bending (user, 2026-12-15 "make it abit more turn" - "More bends in road"; CE_PENBENDS=<path>): S-bends one after another over 2800 .. 3540 - each a
   curve sine over P pieces (the heading out and back: the road's way on the same), alternating, 26 at the most; one that brings the road nearer itself than it was (or than 9000)
   undone */
static int CurveSpread(int a, int b, int lim)   /* pieces a .. b no sharper than lim (RoadSection.curve; CE_STEEP): a piece's turn past lim moved onto its nearest neighbours
                                                   that have room, the same way - the stretch's whole turn as it was (its heading after it the same), the bend longer and gentler
                                                   (user, 2026-12-15 "check the road angles in the marsh dont go above the threshold"); the pieces still too sharp: returned */
{   int k, pass, left = 0;
    for (pass = 0; pass < 40; pass++) { int moved = 0;
        for (k = a; k <= b && k < g_c.n; k++) { RoadSection *s = &g_c.piece[k].halfA; int sg, ex, d;
            if (g_c.piece[k].layout == 2 || (s->curve <= lim && s->curve >= -lim)) continue;
            sg = s->curve > 0 ? 1 : -1; ex = s->curve - sg * lim; s->curve = sg * lim;
            for (d = 1; ex && d < 200; d++) { int side; for (side = 0; side < 2 && ex; side++) { int j = side ? k + d : k - d, room; RoadSection *q;
                if (j < a || j > b || j >= g_c.n || g_c.piece[j].layout == 2) continue;
                q = &g_c.piece[j].halfA; room = sg > 0 ? lim - q->curve : q->curve + lim;
                if (room <= 0) continue;
                { int m = sg > 0 ? (ex < room ? ex : room) : (-ex < room ? -ex : room); q->curve += sg * m; ex -= sg * m; } } }
            if (ex) s->curve += ex;   /* (no room anywhere near: as it was) */
            moved = 1; }
        if (!moved) break; }
    for (k = a; k <= b && k < g_c.n; k++) { RoadPiece *pc = &g_c.piece[k]; Derive(&pc->halfA, 0xb8); if (pc->layout != 2) pc->halfB = pc->halfA; BlockSync(k);
        if (pc->halfA.curve > lim || pc->halfA.curve < -lim) left++; }
    return left; }
static void SamplePenBends(const char *path)
{   int k0 = 2800, nb = 0, z = 0, j; double g0;
    if (!g_ra.ext || g_c.n < 4600) { LOG("penbends: no course"); return; }
    g_noRedraw = 1; SampleFrames(); g0 = SampleSelfGap(160); if (g0 > 9000) g0 = 9000;
    while (k0 + 90 < 3540) { int P = 90 + (z * 37) % 30, sv[130], ok = !SampleSplitIn(k0, P);
        if (!ok) { k0 += 10; continue; }
        for (j = 0; j < P; j++) sv[j] = g_c.piece[k0 + j].halfA.curve;
        SampleBend(k0, P, z & 1 ? -26 : 26);   /* (no clamp: CurveSpread below keeps every piece within CE_STEEP, the turn kept) */
        for (j = 0; j < P; j++) if (g_c.piece[k0 + j].layout != 2) g_c.piece[k0 + j].halfB = g_c.piece[k0 + j].halfA;
        SampleFrames();
        {   double g = SampleSelfGap(160);
            if (g < g0 - 1) { for (j = 0; j < P; j++) { RoadPiece *pc = &g_c.piece[k0 + j]; pc->halfA.curve = sv[j]; Derive(&pc->halfA, 0xb8); if (pc->layout != 2) pc->halfB = pc->halfA; BlockSync(k0 + j); }
                SampleFrames(); LOG("penbends: %d..%d undone (the road %.0f from itself)", k0, k0 + P, g); }
            else { nb++; LOG("penbends: an S-bend at %d..%d", k0, k0 + P); } }
        k0 += P + 12; z++; }
    {   int left = CurveSpread(2717, 3639, CE_STEEP); SampleFrames(); LOG("penbends: the marsh's pieces within %d (%d still sharper); the road at least %.0f from itself", CE_STEEP, left, SampleSelfGap(160)); }
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("penbends: %d S-bends", nb);
    if (path) LOG("penbends: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Peninsula's notes of 2026-12-15 night (CE_PENNOTES3=<path>): (1) 1500 .. 2720 the red hedges green - SHRUB cells GREEN SHRUB (1846 "change the hedge to green please");
   (2) 1820 .. 2140 the original's light plain ground on P0 .. P2 LAWN, as the stretch on (1846 "make it match the neighbour", 2056 "looks very plain"); (3) 2540 .. 2640 the
   right side's P1 / P2 in, 150 / 550 apart, eased over 12 pieces at each end (2587 "bring the right wall closer"); (4) 3561 .. 3625 the left side flat like the right, P1 .. P2
   level with the verge, eased over 15 pieces (3553 "close up this trangle ... or reduce the hill"); (5) 3640 .. 3668 the left's beach on P0 .. P2 SANDGRASS - a break between
   the swamp and the beach (3623 "take up some of the beach") */
static void SamplePenNotes3(const char *path)
{   int k, sd, c, n1 = 0, n2 = 0, n3 = 0, n4 = 0, n5 = 0, h0 = g_half; unsigned short gS = (unsigned short)(RRC_BAND | RRC_GEN | C3_GSHRUB), gG = (unsigned short)(RRC_BAND | RRC_GEN | C3_GSHRUBG),
        gL = (unsigned short)(RRC_BAND | RRC_GEN | C3_GLAWN), gB = (unsigned short)(RRC_BAND | RRC_GEN | C3_GBEACH), gSG = (unsigned short)(RRC_BAND | RRC_GEN | C3_GSANDGRASS);
    if (!g_ra.ext || g_c.n < 4600 || g_ra.next < 4600) { LOG("pennotes3: no course"); return; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = 1500; k <= 2720; k++) { int ch = 0;
        if (g_c.piece[k].layout == 2) continue;
        for (sd = 0; sd < 2; sd++) for (c = 0; c <= 4; c++) { unsigned short *set = NULL, *pv = CellVal(&g_ra.ext[k], 0, sd, c, &set);
            if (pv && *pv == gS) { *pv = gG; if (set) *set = 0; ch = 1; n1++; }
            else if (pv && k >= 1820 && k <= 2140 && c >= 1 && c <= 3 && *pv == 0 && !C3_SideBld(&g_ra, &g_c.piece[k].halfA, k, 0, sd)) { *pv = gL; if (set) *set = 0; ch = 1; n2++; } }
        if (ch) BlockSync(k); }
    for (k = 2528; k <= 2652; k++) { double w = k < 2540 ? (k - 2527) / 13.0 : k > 2640 ? (2653 - k) / 13.0 : 1.0, o2, o3, o4, n3v, n4v;
        if (g_c.piece[k].layout == 2 || !VtxOk(k, 1, 4)) continue;
        o2 = VtxOut(k, 1, 2); o3 = VtxOut(k, 1, 3); o4 = VtxOut(k, 1, 4);
        if (o3 < o2 + 400) continue;
        n3v = o3 + (o2 + 150 - o3) * w; n4v = o4 + (n3v + 550 - o4) * w;
        TerrRec(k); VtxOutSet(k, 1, 3, n3v); VtxOutSet(k, 1, 4, n4v); BlockSync(k); n3++; }
    for (k = 3546; k <= 3640; k++) { double w = k < 3561 ? (k - 3545) / 16.0 : k > 3625 ? (3641 - k) / 16.0 : 1.0; int v, moved = 0;
        if (g_c.piece[k].layout == 2 || !VtxOk(k, 0, 4) || (k <= 3560)) continue;   /* (the water's pieces as they are) */
        for (v = 2; v <= 4; v++) { double cur = VtxGet(k, 0, v) - VtxGet(k, 0, 1), want = cur * (1 - w);
            if (fabs(cur - want) > 2) { if (!moved) { TerrRec(k); moved = 1; } VtxAdd(k, 0, v, (int)floor(want - cur + 0.5)); } }
        if (moved) { BlockSync(k); n4++; } }
    for (k = 3640; k <= 3668 && k < g_ra.next; k++) { int ch = 0;
        if (g_c.piece[k].layout == 2 || C3_SideBld(&g_ra, &g_c.piece[k].halfA, k, 0, 0)) continue;
        for (c = 1; c <= 3; c++) { unsigned short *set = NULL, *pv = CellVal(&g_ra.ext[k], 0, 0, c, &set);
            if (pv && *pv == gB) { *pv = gSG; if (set) *set = 0; ch = 1; n5++; } }
        if (ch) BlockSync(k); }
    TerrEnd(); g_noRedraw = 0; g_half = h0; Redraw(); g_dirty = 1;
    LOG("pennotes3: hedges green %d cells, plain ground lawn %d, right side in %d pieces, left flat %d pieces, beach to sandgrass %d cells", n1, n2, n3, n4, n5);
    if (path) LOG("pennotes3: saved as %s: %d", path, SaveRrcTo(path)); }
/* the marsh's verges grass (user, 2026-12-15 "can you put swampy grass texture near the edges near the sides of the road please for the marash"; CE_PENVERGE=<path>): 2717 .. 3639
   both sides, P0 (cell 1, outside the rail; the verge, cell 0, gravel as it was) LAWN - the game gives the marsh's LAWN its sage and brown tufts (world3d.inc); a house lot's verge as it is */
static void SamplePenVerge(const char *path)
{   int k, sd, n = 0; unsigned short g = (unsigned short)(RRC_BAND | RRC_GEN | C3_GLAWN);
    if (!g_ra.ext || g_c.n < 4600 || g_ra.next < 4600) { LOG("penverge: no course"); return; }
    g_noRedraw = 1;
    for (k = 2717; k <= 3639; k++) { int ch = 0;
        if (g_c.piece[k].layout == 2) continue;
        for (sd = 0; sd < 2; sd++) { unsigned short *set = NULL, *pv;
            if (C3_SideBld(&g_ra, &g_c.piece[k].halfA, k, 0, sd)) continue;
            pv = CellVal(&g_ra.ext[k], 0, sd, 1, &set);   /* (P0: outside the guard rail - user "the grass should be on the outside of the safety rail please not inside it"; the verge gravel) */
            if (pv && *pv != g) { *pv = g; if (set) *set = 0; ch = 1; } }
        if (ch) { BlockSync(k); n++; } }
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("penverge: %d pieces' verges grass", n);
    if (path) LOG("penverge: saved as %s: %d", path, SaveRrcTo(path)); }
/* the course's forks both ways (CE_FORKTWOWAY=<path to save to>; ForkTwoWay): every split piece whose halves are the road's lanes divided (A none our way, B none
   oncoming) - each road's lane grid centred on it */
/* one fork's roads one way each (user note 2026-12-17 Pacific Highway 1598, fork B: "Left hand side of the path should have traffic coming one way, right hand path should be
   outgoing traffic" - ForkTwoWay undone there): the road on the left all oncoming (its lane grid's centre at its right lane edge), the right one all ours (at its left lane
   edge) - no centre line on either.  CE_FORKONEWAY="<piece> <path>": the fork over that piece; the edges as they were, else that piece left */
static int ForkOneWay(RoadSection *s, int ours)
{   RoadSection t = *s; int w = s->laneEdgeR - s->laneEdgeL, l = (int)floor(w * 256.0 / 250 + 0.5);
    if (w < 250) return 0;
    t.offset = ours ? s->laneEdgeL : s->laneEdgeR; t.laneL = ours ? 0 : l; t.laneR = ours ? l : 0;
    Derive(&t, 0x2c);
    if (t.laneEdgeL != s->laneEdgeL || t.laneEdgeR != s->laneEdgeR || t.edgeL != s->edgeL || t.edgeR != s->edgeR || t.outerL != s->outerL || t.outerR != s->outerR) return 0;
    *s = t; return 1; }
static void ForkOneWayAt(int at, const char *path)
{   int a, b, k, na = 0, nb = 0, n = 0, bRight;
    if (at < 0 || at >= g_c.n || g_c.piece[at].layout != 2) { LOG("forkoneway: no fork at %d", at); return; }
    for (a = at; a > 0 && g_c.piece[a - 1].layout == 2; a--) ; for (b = at; b + 1 < g_c.n && g_c.piece[b + 1].layout == 2; b++) ;
    if (!g_c.frameB) { C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame; }
    {   const C3Frame *fa = &g_c.frame[(a + b) / 2], *fb = g_c.frameB ? &g_c.frameB[(a + b) / 2] : fa; double dx = fb->x - fa->x, dz = fb->z - fa->z;
        bRight = dx * cos(fa->heading) - dz * sin(fa->heading) >= 0; }   /* (B right of A half way along: B ours) */
    for (k = a; k <= b; k++) { RoadPiece *pc = &g_c.piece[k]; int x = ForkOneWay(&pc->halfA, !bRight), y = ForkOneWay(&pc->halfB, bRight); na += x; nb += y; if (x || y) { BlockSync(k); n++; } }
    LOG("forkoneway: fork %d..%d, B %s: %d split pieces one way (A %d, B %d)", a, b, bRight ? "right (ours)" : "left (oncoming)", n, na, nb);
    Redraw(); g_dirty = 1;
    if (path && path[0]) LOG("forkoneway: saved as %s: %d", path, SaveRrcTo(path)); }
/* a fork by the rule (user 2026-12-18: "in a fork the left path a has one way traffic, and right path has the opposite way traffic. The 4 lanes start with a yellow lane in the
   middle that split up into the 2 lanes per side"): the road on before it and on from its join two-way, its centre line where A and B divide (S, A's right lane edge at the
   split) - every piece back / on that spans S by 200 either side, up to the next fork or a piece already lined there; the edges as they were - then ForkOneWayAt.
   CE_FORKRULE="<piece> [path]" */
static int ForkLineAt(int k, int S)
{   RoadSection *a = &g_c.piece[k].halfA, t = *a;
    if (g_c.piece[k].layout == 2 || t.laneEdgeL > S - 200 || t.laneEdgeR < S + 200) return -1;
    if (t.offset == S && t.laneL > 0 && t.laneR > 0) return 0;
    t.laneL = (int)floor((S - t.laneEdgeL) * 256.0 / 250 + 0.5); t.laneR = (int)floor((t.laneEdgeR - S) * 256.0 / 250 + 0.5); t.offset = S; Derive(&t, 0x2c);
    if (abs(t.edgeL - a->edgeL) > 2 || abs(t.edgeR - a->edgeR) > 2 || abs(t.outerL - a->outerL) > 2 || abs(t.outerR - a->outerR) > 2 || abs(t.laneEdgeL - a->laneEdgeL) > 2 || abs(t.laneEdgeR - a->laneEdgeR) > 2) return -1;
    *a = t; g_c.piece[k].halfB = t; BlockSync(k); return 1; }
/* where the road widens towards the fork (or narrows after its join) the line eases from the road's own line S0 to S with the right lane edge, our side kept W wide
   (City 2944: the line stepped 250 sideways in one piece where a third lane opened) */
static int ForkLineEase(int k, int S0, int S, int W)
{   RoadSection *a = &g_c.piece[k].halfA, t = *a; int o = t.laneEdgeR - W;
    if (o > S) o = S; if (o < S0) o = S0;
    if (g_c.piece[k].layout == 2 || o == t.offset || o - t.laneEdgeL < 200 || t.laneEdgeR - o < 200) return 0;
    t.laneL = (int)floor((o - t.laneEdgeL) * 256.0 / 250 + 0.5); t.laneR = (int)floor((t.laneEdgeR - o) * 256.0 / 250 + 0.5); t.offset = o; Derive(&t, 0x2c);
    t.extL = a->extL; t.extR = a->extR; t.edgeL = a->edgeL; t.edgeR = a->edgeR;   /* (Derive rounds the edges to whole lanes from the line: the tarmac stays as it was) */
    if (abs(t.laneEdgeL - a->laneEdgeL) > 2 || abs(t.laneEdgeR - a->laneEdgeR) > 2) return 0;
    *a = t; g_c.piece[k].halfB = t; BlockSync(k); return 1; }
/* B's last pieces as its others to the join (user notes 2026-12-18 Sierra 756 "the lanes are all out of whack ... Should be 4 clean lanes and yellow line in the middle", "a smooth
   transition from 2 lanes to 4 lanes on both sides"): Sierra fork 1's B widened left over A's lanes at 761..769 (offset 250 / 0, an oncoming lane back at 767..769) - the two roads'
   surfaces on each other.  Pieces k0..k1's B lanes, offset and edges as piece ref's B, its outer points / walls moved with each edge, its lane marks ref's; as Sierra's other fork
   (2594..2873: B the same to the join).  CE_BJOIN="<k0> <k1> <ref> [path]" */
static void ForkBJoin(int k0, int k1, int ref, const char *path)
{   int k, n = 0; const RoadSection *r;
    if (ref < 0 || ref >= g_c.n || g_c.piece[ref].layout != 2) { LOG("bjoin: piece %d not a fork piece", ref); return; }
    r = &g_c.piece[ref].halfB;
    for (k = k0; k <= k1 && k < g_c.n; k++) { RoadPiece *p = &g_c.piece[k]; RoadSection *q = &p->halfB; int dL, dR;
        if (p->layout != 2) continue;
        dL = r->edgeL - q->edgeL; dR = r->edgeR - q->edgeR;
        q->offset = r->offset; q->laneL = r->laneL; q->laneR = r->laneR; q->lanesL = r->lanesL; q->lanesR = r->lanesR;
        q->edgeL = r->edgeL; q->edgeR = r->edgeR; q->extL = r->extL; q->extR = r->extR; q->laneEdgeL = r->laneEdgeL; q->laneEdgeR = r->laneEdgeR;
        q->profile[0] += dL; q->profile[4] += dL; q->profile[8] += dL; q->wall[0] += dL; q->wall[1] += dL;
        q->profile[2] += dR; q->profile[6] += dR; q->profile[10] += dR; q->wall[3] += dR; q->wall[4] += dR;
        Derive(q, 0x138);
        if (g_ra.ext && k < g_ra.next && ref < g_ra.next) memcpy(g_ra.ext[k].lane[1], g_ra.ext[ref].lane[1], sizeof g_ra.ext[k].lane[1]);
        BlockSync(k); n++; }
    LOG("bjoin: %d pieces (%d..%d) as %d's B: off %d lanes %d/%d edges %d %d", n, k0, k1, ref, r->offset, r->laneL, r->laneR, r->edgeL, r->edgeR);
    Redraw(); g_dirty = 1;
    if (path && path[0]) LOG("bjoin: saved as %s: %d", path, SaveRrcTo(path)); }
static void ForkRuleAt(int at, const char *path)
{   int a, b, k, S, nb = 0, nf = 0, r, kb, kf, eb = 0, ef = 0;
    if (at < 0 || at >= g_c.n || g_c.piece[at].layout != 2) { LOG("forkrule: no fork at %d", at); return; }
    for (a = at; a > 0 && g_c.piece[a - 1].layout == 2; a--) ; for (b = at; b + 1 < g_c.n && g_c.piece[b + 1].layout == 2; b++) ;
    S = g_c.piece[a].halfA.laneEdgeR;
    for (k = a - 1; k >= 0 && a - k <= 800 && (r = ForkLineAt(k, S)) >= 0; k--) nb += r;   /* (lined already: on past it) */
    kb = k;
    for (k = b + 1; k < g_c.n && k - b <= 800 && (r = ForkLineAt(k, S)) >= 0; k++) nf += r;
    kf = k;
    if (kb >= 0 && a > 0 && kb < a - 1) { int W = g_c.piece[a - 1].halfA.laneEdgeR - S, S0 = g_c.piece[kb].halfA.offset;
        for (k = a - 1; k > kb; k--) eb += ForkLineEase(k, S0, S, W); }
    if (kf < g_c.n && b + 1 < g_c.n && kf > b + 1) { int W = g_c.piece[b + 1].halfA.laneEdgeR - S, S0 = g_c.piece[kf].halfA.offset;
        for (k = b + 1; k < kf; k++) ef += ForkLineEase(k, S0, S, W); }
    LOG("forkrule: fork %d..%d, centre line at %d: %d pieces before (from %d), %d after; eased %d before, %d after", a, b, S, nb, a - nb, nf, eb, ef);
    ForkOneWayAt(at, path); }
static void ForkTwoWayAll(const char *path)
{   int k, na = 0, nb = 0, n = 0;
    for (k = 0; k < g_c.n; k++) { RoadPiece *pc = &g_c.piece[k]; int a, b;
        if (pc->layout != 2 || pc->halfA.laneR || pc->halfB.laneL) continue;
        a = ForkTwoWay(&pc->halfA); b = ForkTwoWay(&pc->halfB); na += a; nb += b;
        if (a || b) { BlockSync(k); n++; } }
    LOG("forktwoway: %d split pieces both ways (A %d, B %d)", n, na, nb);
    Redraw(); g_dirty = 1;
    if (path && path[0]) LOG("forktwoway: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway's forks made the editor's (CE_TRACKFORKS, 2026-12-07; CE_PCHNOTES15 = the path to save to): each road's objects on its inner side or on its lanes taken out
   (a tree of A's stood in B's lanes at 1420 - the demo rider hit it; "theres a car in the middle of the grass there"), a guard rail on both inner sides */
static void SamplePchNotes15(const char *path)
{   int k, h, j, n = 0, no = 0;
    if (!g_ra.ext || g_c.n < 3400) { LOG("pchnotes15: no course"); return; }
    for (k = 0; k < g_c.n && k < g_ra.next; k++) {
        if (g_c.piece[k].layout != 2) continue;
        for (h = 0; h < 2; h++) { RoadSection *s = h ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; int fi = C3_FitInner(&g_c, k, h), sd = fi >= 0 ? fi : !h, m = 0;
#define C3_KEEPX(x) (sd ? (x) < s->edgeL : (x) > s->edgeR)   /* (only the outer side, past the road's edge) */
            for (j = 0; j < s->rowN && j < 8; j++) if (C3_KEEPX(s->rowX[j])) { s->rowX[m] = s->rowX[j]; s->rowH[m] = s->rowH[j]; m++; } else no++;
            s->rowN = (unsigned char)m; m = 0;
            for (j = 0; j < s->spriteN && j < 2; j++) if (C3_KEEPX(s->sprite[j].x)) s->sprite[m++] = s->sprite[j]; else no++;
            s->spriteN = (unsigned char)m;
#undef C3_KEEPX
            RailSide(k, h, sd, 1, 0); }
        BlockSync(k); n++; }
    LOG("pchnotes15: %d fork pieces: %d objects off the inner sides / lanes, rails on both inner sides", n, no);
    Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes15: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, game note 1918 of 2026-12-07 ("straighten this please the shadows look odd also remove the holes"; CE_PCHNOTES14 = the path to save to): the left's rising
   walls from 1918 to 2300 wandered piece by piece (foot 474 .. 725 out, top 964 .. 1401, height 850 .. 1260 within 40 pieces - a wavy face, its facets lit every which way) -
   foot, top and height averaged along each run of them over +-12 pieces (twice): one straight, even face */
static void SamplePchNotes14(const char *path)
{   enum { A = 1918, B = 2300, W = 12 }; int k, pass, n = 0, f;
    static double v[3][B - A + 1]; static char on[B - A + 1];
    if (!g_ra.ext || g_c.n < 2400) { LOG("pchnotes14: no course"); return; }
    for (k = A; k <= B; k++) { const RoadSection *s = &g_c.piece[k].halfA; int sk = C3_SideKind(&g_ra, s, k, 0, 0);
        on[k - A] = g_c.piece[k].layout != 2 && sk >= SEC_WALL1 && sk <= SEC_WALL_SPLIT && s->wall[2] > 300;
        for (f = 0; f < 3; f++) v[f][k - A] = s->wall[f]; }
    for (pass = 0; pass < 2; pass++) { static double o[3][B - A + 1];
        for (k = A; k <= B; k++) { int j, m = 0; double sm[3] = { 0, 0, 0 };
            if (!on[k - A]) continue;
            for (j = k - W; j <= k + W; j++) if (j >= A && j <= B && on[j - A]) { int q; for (q = 0; q < 3; q++) sm[q] += v[q][j - A]; m++; }
            for (f = 0; f < 3; f++) o[f][k - A] = sm[f] / m; }
        for (k = A; k <= B; k++) if (on[k - A]) for (f = 0; f < 3; f++) v[f][k - A] = o[f][k - A]; }
    g_noRedraw = 1;
    for (k = A; k <= B; k++) if (on[k - A]) { RoadSection *s = &g_c.piece[k].halfA; for (f = 0; f < 3; f++) s->wall[f] = (int)floor(v[f][k - A] + 0.5); BlockSync(k); n++; }
    LOG("pchnotes14: %d left cliff pieces straightened", n);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchnotes14: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, editor note 2026-12-07 22:30 ("can you just do water for the entire right side of this entire race course please anything p3 and beyond please";
   CE_PCHSEA = the path to save to): every piece's right side, P3 (past P2) WATER - on a fork each road's right where it is not the inner side (that stays grass, CE_PCHNOTES13) */
static void SamplePchSea(const char *path)
{   int k, h, n = 0, a = 0;
    if (!g_ra.ext || g_c.n < 2400 || !SampleChoose(2, "WATER")) { LOG("pchsea: no course / no WATER"); return; }
    g_noRedraw = 1; TerrBegin();
    for (k = 0; k < g_c.n && k < g_ra.next; k++) for (h = 0; h < 2; h++) {
        if (h && g_c.piece[k].layout != 2) continue;
        if (g_c.piece[k].layout == 2 && C3_FitInner(&g_c, k, h) == 1) continue;
        if (g_c.piece[k].layout == 2 && C3_FitInner(&g_c, k, h) < 0 && h == 0) continue;   /* (no fit: A's right is the inner side, as CE_PCHNOTES13) */
        n++; if (SampleCellHas(k, h, 1, 4, C3_GWATER)) { a++; continue; }
        g_half = h; PicPaintAt(k, 2, 4); }
    g_half = 0; TerrEnd();
    LOG("pchsea: %d right sides, %d already water, %d painted", n, a, n - a);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchsea: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, editor note 2026-12-07 22:46 ("make the right water all the same height throughout the entire level. Lower it to match the segments 368, 369 height.
   make the beach smooth into the new height across the map. if theres other types of terrain that arent cliffs then also smooth those into the water too ... make sure you
   keep the cliffs"; CE_PCHSEALEVEL = the path to save to): the sea at 368 / 369 lies at -500 (the drops' feet: road 984 - 1484, 945 - 1445).  The right's sea there
   everywhere - where the road itself runs lower (down to -2008 at 4399) 150 below the lowest road within 30 pieces, so it never floods it.  Drops to the sea (walls,
   height < 0): their foot at it.  Terrain: its outer edge (P2's, where the P3 water starts) at it, eased down - a beach (BEACH / SURF on P0..P2) from the
   verge's edge, other ground from P0's (the strip by the road kept).  Rising walls and sides with CLIFF / SEA CLIFF cells as they were.  On a fork B's right (A's is
   the inner side) */
static double PchSeaRel(int k, int hh)   /* the sea's height there from the road's (C3Frame y).  Game notes 2026-12-08 (1230 "just make the beach smooth out into the water please
   not whatever this is" - the sea stepped where it followed the road's dips; user: "Do one level please -2158"): one level for the whole course, 150 below its lowest road */
{   static double S = 1e30; double y = hh ? g_c.frameB[k].y : g_c.frame[k].y; int j;
    if (S > 1e29) { for (j = 0; j < g_c.n; j++) { if (g_c.frame[j].y - 150 < S) S = g_c.frame[j].y - 150; if (g_c.piece[j].layout == 2 && g_c.frameB[j].y - 150 < S) S = g_c.frameB[j].y - 150; }
        LOG("pchsealevel: the sea at %.0f", S); }
    return S - y; }
static void SamplePchSeaLevel(const char *path)
{   int k, h, nd = 0, nt = 0, nb = 0, nk = 0, nw = 0, h0 = g_half; static const int beachG[2] = { C3_GBEACH, C3_GSURF };
    if (!g_ra.ext || g_c.n < 2400 || !g_c.frame || !g_c.frameB) { LOG("pchsealevel: no course"); return; }
    g_noRedraw = 1; TerrBegin();
    {   /* (game note 2026-12-08 1224 "this cliff face is still here split level for the water.. there should be no split level water": 156 right sides (1274..1399,
           1700..1711, 1902..1919) had WATER on P1 / P2 as well - water on the slope, part way up it, a face down to the sea.  Those cells now the beach's: P1 BEACH,
           P2 SURF - the sand eased into the sea as their neighbours') */
        int pass, nr = 0; static const char *const nm[2] = { "BEACH", "SURF" };
        for (pass = 0; pass < 2; pass++) { if (!SampleChoose(2, nm[pass])) { LOG("pchsealevel: no %s", nm[pass]); continue; }
            for (k = 0; k < g_c.n && k < g_ra.next; k++) for (h = 0; h < 2; h++) { const RoadSection *s = h ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
                if (h && g_c.piece[k].layout != 2) continue;
                if (g_c.piece[k].layout == 2 && (C3_FitInner(&g_c, k, h) == 1 || (C3_FitInner(&g_c, k, h) < 0 && h == 0))) continue;
                if (!(C3_SideCells(&g_ra, s, k, h, 1, C3_GWATER) & 16) || !SampleCellHas(k, h, 1, 2 + pass, C3_GWATER)) continue;
                g_half = h; PicPaintAt(k, 2, 2 + pass); nr++; if (getenv("CE_SEADBG")) LOG("pchsealevel: paint %d h %d c %d", k, h, 2 + pass); } }
        g_half = h0; LOG("pchsealevel: %d water cells on P1 / P2 made beach / surf", nr); }
    for (k = 0; k < g_c.n && k < g_ra.next; k++) for (h = 0; h < 2; h++) { RoadSection *s; int sk, v, beach = 0, g; double T;
        if (h && g_c.piece[k].layout != 2) continue;
        if (g_c.piece[k].layout == 2 && (C3_FitInner(&g_c, k, h) == 1 || (C3_FitInner(&g_c, k, h) < 0 && h == 0))) continue;   /* (the inner side) */
        g_half = h; s = h ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; sk = C3_SideKind(&g_ra, s, k, h, 1); T = PchSeaRel(k, h);
        if (sk >= SEC_WALL1 && sk <= SEC_WALL_SPLIT) {
            if (s->wall[5] < 0) { int w = (int)floor(T + 0.5); if (w > -60) w = -60; if (w != s->wall[5] && TerrRec(k)) { s->wall[5] = w; BlockSync(k); nd++; } }
            continue; }
        if (!VtxOk(k, 1, 4) || !(C3_SideCells(&g_ra, s, k, h, 1, C3_GWATER) & 16)) continue;
        if (C3_SideCells(&g_ra, s, k, h, 1, C3_GCLIFF) || C3_SideCells(&g_ra, s, k, h, 1, C3_GSEACLIFF)) { nk++; continue; }   /* (keep the cliffs) */
        for (g = 0; g < 2; g++) if (C3_SideCells(&g_ra, s, k, h, 1, beachG[g]) & 14) beach = 1;
        {   int vb = beach ? 1 : 2; double ob = VtxOut(k, 1, vb), hb = VtxGet(k, 1, vb), oe = VtxOut(k, 1, 4), ch = 0;
            if (oe - ob < 50 || !TerrRec(k)) continue;
            if (beach) {   /* (user 2026-12-08: "make the beaches p1-p2 outwards extend more to smooth the transition into the water for abit", then "make the beach a little
                              bit less steep across the board and shorten the surf by half": P2's edge out to 3.25 x the fall (at least as it was, at most 11000 from the
                              verge); P1's edge - where the SURF on P2 starts - 77.5 % of the way there (the surf 22.5 % of the beach, half the 45 % it had), else 55 %) */
                double w = 3.25 * fabs(T - hb), o4, o3; int surf = SampleCellHas(k, h, 1, 3, C3_GSURF); if (w > 11000) w = 11000; o4 = ob + w; if (o4 < oe) o4 = oe;
                if (o4 > oe + 1) { VtxOutSet(k, 1, 4, o4); ch = 1; nw++; oe = VtxOut(k, 1, 4); }
                o3 = ob + (surf ? 0.775 : 0.55) * (oe - ob); if (!surf && o3 < VtxOut(k, 1, 3)) o3 = VtxOut(k, 1, 3);
                if (fabs(o3 - VtxOut(k, 1, 3)) > 1) { VtxOutSet(k, 1, 3, o3); ch = 1; } }
            for (v = vb + 1; v <= 4; v++) { double t = (VtxOut(k, 1, v) - ob) / (oe - ob), e, want; int d;
                if (t < 0) t = 0; if (t > 1) t = 1; e = t * t * (3 - 2 * t); want = hb + (T - hb) * e;
                d = (int)floor(want - VtxGet(k, 1, v) + 0.5); if (d) { VtxAdd(k, 1, v, d); ch = 1; } }
            if (ch) { BlockSync(k); nt++; if (beach) nb++; } } }
    g_half = h0; TerrEnd();
    LOG("pchsealevel: %d drops to the sea level, %d terrain sides eased to it (%d beaches, %d widened), %d cliff sides kept", nd, nt, nb, nw, nk);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    if (path) LOG("pchsealevel: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, game notes 2026-12-08 766 / 855 ("close the gaps here please its getting really closer", "close these gaps course extend p1-p3 onwards"): the left's
   ground ended ~4000 out, past it the bay by the 1230 stretch - from the road a flat pale strip behind the hills.  CE_PCHLEFTWIDE="<a> <b> <path>":
   each profile side on the left from a to b out to 10000 (P2's edge; P1's as far in proportion), its heights kept - only as far as stays 6500 clear of every other stretch
   of the road (80 pieces away and more), that reach eased over +-6 pieces so the edge runs smoothly */
static void SamplePchLeftWide(const char *arg)
{   enum { W = 6 }; int a = 0, b = 0, k, j, n = 0; char path[512] = ""; static double D[8192], E[8192];
    sscanf(arg, "%d %d %511[^\n]", &a, &b, path);
    if (!g_ra.ext || !g_c.frame || a < W || b >= g_c.n - W || b >= 8192 - W) { LOG("pchleftwide: bad range %d..%d", a, b); return; }
    for (k = a - W; k <= b + W; k++) { const C3Frame *F = &g_c.frame[k]; double d, cs = cos(F->heading), sn = sin(F->heading);
        D[k] = 0;
        for (d = 1000; d <= 10000; d += 250) { double x = F->x - d * cs, z = F->z + d * sn; int ok = 1;
            for (j = 0; j < g_c.n && ok; j++) { const C3Frame *G; double dx, dz; if (abs(j - k) < 80) continue;
                G = &g_c.frame[j]; dx = G->x - x; dz = G->z - z; if (dx * dx + dz * dz < 6500.0 * 6500.0) ok = 0;
                if (ok && g_c.piece[j].layout == 2 && g_c.frameB) { G = &g_c.frameB[j]; dx = G->x - x; dz = G->z - z; if (dx * dx + dz * dz < 6500.0 * 6500.0) ok = 0; } }
            if (!ok) break; D[k] = d; } }
    for (k = a; k <= b; k++) { double m = 1e30; for (j = k - W; j <= k + W; j++) if (D[j] < m) m = D[j]; E[k] = m; }   /* (the nearest stretch's reach round there) */
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = a; k <= b; k++) { const RoadSection *s = &g_c.piece[k].halfA; double o2, o3, o4, w, sum = 0; int m = 0;
        for (j = k - W; j <= k + W; j++) if (j >= a && j <= b) { sum += E[j]; m++; } w = sum / m;
        if (g_c.piece[k].layout == 2 || C3_SideKind(&g_ra, s, k, 0, 0) != SEC_PROFILE || !VtxOk(k, 0, 4)) continue;
        o2 = VtxOut(k, 0, 2); o3 = VtxOut(k, 0, 3); o4 = VtxOut(k, 0, 4);
        if (w < o4 + 250 || !TerrRec(k)) continue;
        VtxOutSet(k, 0, 4, w); VtxOutSet(k, 0, 3, o2 + (o3 - o2) * (w - o2) / (o4 - o2)); BlockSync(k); n++; }
    TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchleftwide: %d left sides of %d..%d widened", n, a, b);
    for (k = a; k <= b; k += 10) LOG("pchleftwide: %d reach %.0f edge %.0f", k, E[k], VtxOut(k, 0, 4));
    if (path[0]) LOG("pchleftwide: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, game note 2026-12-08 931 ("hill gap here please do a sharp terrain raise maybe or a cliff with the same terrain"): the hill behind the left's beach huts
   (course3d.h C3_SectionAt: past the huts' band P2's own height, out as far as it is high) is P2's height of each piece - ~1000 at 980 .. 1050, ~0 at 950 .. 975: the hill
   stopped short, the mountains seen past its end over the beach.  CE_PCHHILL="<a> <b> <path>": each left profile side from a to b its P2 height at least the highest
   within +-15 pieces, eased over +-6 (heights only ever raised): the hill runs on along the beach */
static void SamplePchHill(const char *arg)
{   enum { M = 15, W = 6 }; int a = 0, b = 0, k, j, n = 0; char path[512] = ""; static int on[8192]; static double h[8192], mx[8192];
    sscanf(arg, "%d %d %511[^\n]", &a, &b, path);
    if (a < M + W || b >= g_c.n - M - W || b >= 8192 - M - W) { LOG("pchhill: bad range %d..%d", a, b); return; }
    for (k = a - M - W; k <= b + M + W; k++) { const RoadSection *s = &g_c.piece[k].halfA; on[k] = g_c.piece[k].layout != 2 && s->kind == SEC_PROFILE; h[k] = on[k] ? s->profile[9] : 0; }
    for (k = a - W; k <= b + W; k++) { double m = -1e30; for (j = k - M; j <= k + M; j++) if (on[j] && h[j] > m) m = h[j]; mx[k] = m; }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = a; k <= b; k++) { RoadSection *s = &g_c.piece[k].halfA; double sm = 0; int m = 0, want;
        if (!on[k]) continue;
        for (j = k - W; j <= k + W; j++) if (mx[j] > -1e29) { sm += mx[j]; m++; }
        want = m ? (int)floor(sm / m + 0.5) : s->profile[9];
        if (want > s->profile[9] + 20 && TerrRec(k)) { LOG("pchhill: %d P2 height %d -> %d", k, s->profile[9], want); s->profile[9] = want; BlockSync(k); n++; } }
    TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchhill: %d left sides of %d..%d raised", n, a, b);
    if (path[0]) LOG("pchhill: saved as %s: %d", path, SaveRrcTo(path)); }
/* Pacific Highway, editor notes 2026-12-08 at 1400 ("these safety barriers don't look like other forks they look segmented and not joined ... two safety barriers
   overlapping. can you remove the segmented one - on both sides"; "Remove this bump here.. the water just goes up for no reason and make the sand continue on p1,p2,p3";
   "this should just be even sand why is it green"; CE_PCHNOTES16 = the path to save to): (1) the guard rails CE_PCHNOTES15 put on both forks' inner sides (the game's
   rail, piece by piece) off - the gore's own rails (course3d.h C3_ForkGore) stay, as on the other courses' forks; (2) the forks' first pieces (layout 0: 1400, 3053) kept
   the original's right side - grass cells, the ground ending 4169 out where the beach before it runs 5800 - their right side now the piece before's: its cells (verge,
   BEACH, BEACH, SURF) and its points */
static void SamplePchNotes16(const char *path)
{   int k, h, nr = 0, nj = 0;
    if (!g_ra.ext || g_c.n < 3400) { LOG("pchnotes16: no course"); return; }
    g_noRedraw = 1; TerrBegin();
    for (k = 0; k < g_c.n && k < g_ra.next; k++) {
        if (g_c.piece[k].layout == 2) for (h = 0; h < 2; h++) { RoadSection *s = h ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; int fi = C3_FitInner(&g_c, k, h), sd = fi >= 0 ? fi : !h;
            if (s->kindArg[0] == 5 && TerrRec(k)) { RailSide(k, h, sd, 0, 0); nr++; } }
        if (g_c.piece[k].layout == 0 && k > 0 && g_c.piece[k - 1].layout == 1 && k + 1 < g_c.n && g_c.piece[k + 1].layout == 2 && TerrRec(k)) { int c, v; unsigned short *set, *set0;
            g_half = 0;
            for (h = 0; h < 2; h++) for (c = 0; c <= 3; c++) { unsigned short *d = CellVal(&g_ra.ext[k], h, 1, c, &set), *s0 = CellVal(&g_ra.ext[k - 1], 0, 1, c, &set0); *d = *s0; *set = *set0; }   /* (both halves: the merged piece draws its right from B's - C3_ForkMerge; B's had WATER on P1 / P2, a waterfall face) */
            for (v = 4; v >= 1; v--) if (VtxOut(k - 1, 1, v) > VtxOut(k, 1, v)) VtxOutSet(k, 1, v, VtxOut(k - 1, 1, v));   /* (outwards: the outer points first) */
            for (v = 1; v <= 4; v++) if (VtxOut(k - 1, 1, v) < VtxOut(k, 1, v)) VtxOutSet(k, 1, v, VtxOut(k - 1, 1, v));
            for (v = 2; v <= 4; v++) { int d = (int)floor(VtxGet(k - 1, 1, v) - VtxGet(k, 1, v) + 0.5); if (d) VtxAdd(k, 1, v, d); }
            BlockSync(k); nj++; LOG("pchnotes16: %d right side from %d: edge %.0f @ %.0f", k, k - 1, VtxGet(k, 1, 4), VtxOut(k, 1, 4)); } }
    {   /* (3) note 2026-12-08 at 1699 ("this join here is very very wrong"): where the two roads still touch (the gore's gap under 300 - the forks' first and last pieces)
           each road's inner side lay across the other's lanes at road height - a green band over the road; there its ground 80 under the road, out of sight */
        int ns = 0; g_half = 0;
        for (k = 1; k + 1 < g_c.n && k < g_ra.next; k++) { int fi = C3_FitInner(&g_c, k, 0); double ea, eb, g;
            if (g_c.piece[k].layout != 2 || fi < 0 || !C3_GoreEdges(&g_c, k, fi, &ea, &eb)) continue;
            g = (eb - ea) * (fi ? 1 : -1); if (g >= 300 || !TerrRec(k)) continue;
            for (h = 0; h < 2; h++) { int sd = C3_FitInner(&g_c, k, h), v; if (sd < 0) sd = h ? !fi : fi;
                g_half = h; if (!VtxOk(k, sd, 4)) continue;
                for (v = 2; v <= 4; v++) { int d = (int)floor(-80 - VtxGet(k, sd, v) + 0.5); if (d) VtxAdd(k, sd, v, d); } }
            g_half = 0; ns++; }
        LOG("pchnotes16: %d fork pieces where the roads touch: the inner sides' ground under the road", ns); }
    TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchnotes16: %d fork inner-side rails off, %d fork first pieces' right side the beach before", nr, nj);
    if (path) LOG("pchnotes16: saved as %s: %d", path, SaveRrcTo(path)); }
/* CE_PCHNOTES17=<path> (user, 2026-12-08, the 1400 notes again: "Remove this bump here.. seems the water just goes up ... make the sand continue on p1,p2,p3"): on the
   forks' split pieces each road's OUTER side (not C3_FitInner's - the inner ones lie under the other road where they touch, on purpose) with its points fallen onto the
   verge (P2 less than 50 past it: fork B's right at 1406 .. 1408 - the beach broke off there, the sea's face rose in the gap) - P0 .. P2's distances and heights
   blended from the good pieces either side (runs of up to 6) */
static void SamplePchNotes17(const char *path)
{   int h, sd, k, nf = 0;
    if (!g_ra.ext || g_c.n < 3400) { LOG("pchnotes17: no course"); return; }
    g_noRedraw = 1; TerrBegin();
    for (h = 0; h < 2; h++) for (sd = 0; sd < 2; sd++) for (k = 1; k + 1 < g_c.n && k < g_ra.next; k++) { int a, b, j, v;
#define N17BAD(q) (g_c.piece[q].layout == 2 && C3_FitInner(&g_c, q, h) != sd && VtxOk(q, sd, 4) && VtxOut(q, sd, 4) - VtxOut(q, sd, 1) < 50)
        g_half = h;
        if (!N17BAD(k)) continue;
        a = k - 1; b = k; while (b + 1 < g_c.n && b - k < 6 && N17BAD(b + 1)) b++; b++;
        if (b - k > 6 || N17BAD(a) || N17BAD(b) || !VtxOk(a, sd, 4) || !VtxOk(b, sd, 4)) { LOG("pchnotes17: half %d side %d pieces %d..%d fallen - no good piece either side, left", h, sd, k, b - 1); k = b; continue; }
        for (j = k; j < b; j++) { double t = (double)(j - a) / (b - a);
            if (!TerrRec(j)) continue;
            for (v = 4; v >= 2; v--) { double o = VtxOut(a, sd, v) + (VtxOut(b, sd, v) - VtxOut(a, sd, v)) * t; if (o > VtxOut(j, sd, v)) VtxOutSet(j, sd, v, o); }   /* (outwards: the outer points first) */
            for (v = 2; v <= 4; v++) { double ra = VtxGet(a, sd, v) - VtxGet(a, sd, 0), rb = VtxGet(b, sd, v) - VtxGet(b, sd, 0);
                int d = (int)floor(ra + (rb - ra) * t + VtxGet(j, sd, 0) - VtxGet(j, sd, v) + 0.5); if (d) VtxAdd(j, sd, v, d); }
            BlockSync(j); nf++;
            LOG("pchnotes17: half %d side %d piece %d from %d / %d: P2 %+.0f @ %.0f", h, sd, j, a, b, VtxGet(j, sd, 4) - VtxGet(j, sd, 0), VtxOut(j, sd, 4)); }
        k = b;
#undef N17BAD
    }
    g_half = 0; TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchnotes17: %d fallen fork sides mended", nf);
    if (path) LOG("pchnotes17: saved as %s: %d", path, SaveRrcTo(path)); }
/* CE_PCHNOTES18="<a> <b> <height> <path>" (user, 2026-12-08 game note at 845 "anything you can do about this gap?" - "Yes fix the gap please"): looking ahead from
   845 the left's field (857 .. 905, the road down in a dip, its outer edge only 300 .. 500 over it) lay under the line to the beach at 946 .. 960 - its sand and
   boardwalk showed in a pale strip between the field and the trees beyond.  The left's P2 (outer edge, 10000 out) of pieces a .. b raised to at least <height> (the
   course's own heights, not from the road), eased in over 6 pieces at each end; P1 not moved (the field rises gently to it) */
static void SamplePchNotes18(const char *arg)
{   int a = 0, b = 0, k, n = 0; double H = 0; char path[300] = ""; const char *p = arg;
    if (sscanf(arg, "%d %d %lf", &a, &b, &H) < 3 || !g_c.frame || b <= a) { LOG("pchnotes18: \"%s\"? (a b height [path])", arg); return; }
    {   int f = 0; while (*p && f < 3) { while (*p == ' ') p++; while (*p && *p != ' ') p++; f++; } while (*p == ' ') p++; strncpy(path, p, sizeof path - 1); }
    g_noRedraw = 1; TerrBegin(); g_half = 0;
    for (k = a; k <= b && k < g_c.n; k++) { double w = (double)(k - a < b - k ? k - a : b - k) / 6.0, cur, want; int d;
        if (w > 1) w = 1; if (w <= 0 || !VtxOk(k, 0, 4) || !TerrRec(k)) continue;
        cur = VtxGet(k, 0, 4) - VtxGet(k, 0, 0); want = H - g_c.frame[k].y;
        if (want <= cur) continue;
        d = (int)floor((want - cur) * w + 0.5); if (!d) continue;
        VtxAdd(k, 0, 4, d); BlockSync(k); n++;
        LOG("pchnotes18: %d left P2 %+.0f -> %+.0f (road %.0f)", k, cur, VtxGet(k, 0, 4) - VtxGet(k, 0, 0), g_c.frame[k].y); }
    TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchnotes18: %d pieces' left edge raised to %.0f", n, H);
    if (path[0]) LOG("pchnotes18: saved as %s: %d", path, SaveRrcTo(path)); }
/* CE_PCHNOTES19=<path> (user, 2026-12-08 notes): (1) editor note at 1536 ("move the sign on the left hand side of the road please and off the road"): the biplane
   billboard (row object BLLBRDD2, piece 1536 road B) stood on B's right edge, half over the lanes - now on B's left, its picture's near end 250 clear of the road's
   edge.  (2) game note at 1542 ("can this just level out to the p3 onwards?"): road A's left hill had a notch down to the sky at 1553 .. 1564 (its outer edge, P2, at
   ~-950 between -600 behind and +200 ahead, in course heights - the road climbs 900 there): each P2 of 1538 .. 1600 raised to the lower of the highest within 20 pieces
   behind and the highest within 20 ahead (a valley filled, no ridge raised), eased over +-3 */
static void SamplePchNotes19(const char *path)
{   enum { A = 1538, B = 1600, M = 20, W = 3 }; int k, j, n = 0, nb = 0; static double H[8192], F[8192]; static char ok[8192];
    if (!g_ra.ext || !g_c.frame || g_c.n < B + M + 1) { LOG("pchnotes19: no course"); return; }
    g_noRedraw = 1; TerrBegin();
    {   /* (1) the billboard */
        RoadPiece *p = &g_c.piece[1536]; RoadSection *s = &p->halfB; int ax, ay, t;
        if (p->layout == 2 && s->rowN && (t = RX_NarrTex(&g_ra, 1536, 1, s->rowCode, 0, 0, &ax, &ay)) >= 0 && !strncmp(g_ra.tex[t].name, "BLLBRD", 6) && TerrRec(1536)) {
            double un = s->rowScale * 0.25, rx = (s->rowFlags & 1) ? un * ax : un * (g_ra.tex[t].w - ax);   /* (how far its picture reaches right of its x) */
            s->rowFlags &= ~2;   /* (bit 2: the right side's) */
            for (j = 0; j < s->rowN && j < 8; j++) { int x0 = s->rowX[j]; s->rowX[j] = (int)floor(s->edgeL - 250 - rx + 0.5); nb++;
                LOG("pchnotes19: billboard %s 1536B x %d -> %d (edges %d %d, reach %.0f)", g_ra.tex[t].name, x0, s->rowX[j], s->edgeL, s->edgeR, rx); }
            BlockSync(1536); }
        else LOG("pchnotes19: no billboard at 1536B"); }
    g_half = 0;   /* (2) road A's left */
    for (k = A - M; k <= B + M; k++) { ok[k] = VtxOk(k, 0, 4); H[k] = ok[k] ? g_c.frame[k].y + VtxGet(k, 0, 4) - VtxGet(k, 0, 0) : -1e30; }
    for (k = A - W; k <= B + W; k++) { int i; F[k] = H[k];   /* (the ridge's upper hull: the highest straight line from any point behind (within M) to any ahead - a dip between two
                                                                 hilltops filled up to the line joining them; filled only to the lower hilltop it still showed as a saddle from the road) */
        for (i = k - M; i < k; i++) for (j = k + 1; j <= k + M; j++) if (H[i] > -1e29 && H[j] > -1e29) { double v = H[i] + (H[j] - H[i]) * (k - i) / (double)(j - i); if (v > F[k]) F[k] = v; } }
    for (k = A; k <= B; k++) { double sm = 0, want; int m = 0, d;
        if (!ok[k]) continue;
        for (j = k - W; j <= k + W; j++) if (ok[j]) { sm += F[j]; m++; }
        want = sm / m; if (want < H[k]) want = H[k];
        d = (int)floor(want - H[k] + 0.5); if (d < 10 || !TerrRec(k)) continue;
        VtxAdd(k, 0, 4, d); BlockSync(k); n++;
        LOG("pchnotes19: %d left P2 %.0f -> %.0f", k, H[k], H[k] + d); }
    g_half = 0; TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchnotes19: %d billboard moved, %d left edges of %d..%d raised", nb, n, A, B);
    if (path && path[0]) LOG("pchnotes19: saved as %s: %d", path, SaveRrcTo(path)); }
/* CE_PCHJOIN="<join> <path>" (user, 2026-12-08, Pacific Highway note at 1698 "the road markings look wrong" - "the fork joins should be the exact same [as Sierra
   Nevada's] the only difference really is the beach on the right"): Sierra's join 769 closes by road B's lanes, not by ground - over its last split pieces B takes a
   lane on its inner side, half (761 .. 765) then whole (766), its surface over the gap to A, then that lane runs out (laneL 488 / 424 / 344, the edge kept: 767 .. 769)
   into the road on.  Here the same on half B's inner (left) side of the 7 pieces before <join> (the first single piece); B's inner side's terrain moved with its edge */
static void SamplePchJoin(const char *arg)
{   static const int ln[7] = { 256, 256, 256, 512, 488, 424, 344 }; int j = 0, i, n = 0; char path[512] = "";
    if (sscanf(arg, "%d %511[^\n]", &j, path) < 1 || j < 8 || j >= g_c.n || g_c.piece[j].layout == 2 || g_c.piece[j - 1].layout != 2) { LOG("pchjoin: %d is not a join", j); return; }
    g_noRedraw = 1; TerrBegin();
    for (i = 0; i < 7; i++) { int k = j - 7 + i, d; RoadSection *b = &g_c.piece[k].halfB;
        if (g_c.piece[k].layout != 2 || C3_FitInner(&g_c, k, 1) != 0 || !TerrRec(k)) { LOG("pchjoin: %d not B left-inner split - left", k); continue; }
        d = b->edgeL; b->laneL = ln[i]; Derive(b, 0x30); d = b->edgeL - d;
        b->profile[0] += d; b->profile[4] += d; b->profile[8] += d; if (b->kind >= SEC_WALL1 && b->kind <= SEC_WALL_SPLIT) { b->wall[0] += d; b->wall[1] += d; }
        if (g_ra.ext && k < g_ra.next && b->lanesL < 8) g_ra.ext[k].lane[1][b->lanesL] = (unsigned short)(RRC_BAND | RRC_TEXG | 18 << 2);   /* (B's centre line - now inside its road,
                                                                     beside A's - white, the lane line it becomes at the join: user, 2026-12-08 "make that right yellow lane white") */
        BlockSync(k); n++;
        LOG("pchjoin: %d B laneL %d edge %d laneEdge %d", k, b->laneL, b->edgeL, b->laneEdgeL); }
    TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchjoin: %d pieces before join %d", n, j);
    if (path[0]) LOG("pchjoin: saved as %s: %d", path, SaveRrcTo(path)); }
/* CE_PCHNOTES20=<path> (user, 2026-12-08 game notes on Pacific Highway's first fork, all on road B along the beach): (1) 1526 "Barn is here? Cows on the beach? remove
   these please", 1678 "Some of these props are out of place remove them": the original's farm objects (cows, barns, hay, the green shed, the water tank, the wind vane)
   off every side with a beach (BEACH / SURF cells, or the SANDPATH verge), the whole course; at 1679 .. 1682 B's right every object (a tree and a row of mailboxes on the
   sand path too).  (2) 1616 "Hale bails in the wrong place remove them here please or move to the left side": B's hay bales (and the cow among them) at 1614 .. 1621
   from its right (the beach) to its left (the grass between the roads), as far from the road.  (The 1691 join's angle: course3d.h C3_JoinEase - reshaping B's curves
   here did not hold, C3_FramesB fits B to the join as a whole) */
static int PchFarmName(const char *nm)
{   static const char *const f[] = { "COW", "BARN", "HAY", "BRNGRN", "WHTTANK", "WINDVN" }; int i;
    for (i = 0; i < (int)(sizeof f / sizeof *f); i++) if (!strncmp(nm, f[i], strlen(f[i]))) return 1;
    return 0; }
static int PchBeachSide(int k, int h, int sd)
{   unsigned short *set; if (!g_ra.ext || k >= g_ra.next) return 0;
    return C3_ExtSideHas(&g_ra, k, h, sd, C3_GBEACH) || C3_ExtSideHas(&g_ra, k, h, sd, C3_GSURF) || *CellVal(&g_ra.ext[k], h, sd, 0, &set) == (unsigned short)(RRC_BAND | RRC_GEN | 9); }
static void SamplePchNotes20(const char *path)
{   int k, h, j, nm = 0, nr = 0;
    if (!g_ra.ext || !g_c.frameB || g_c.n < 1800) { LOG("pchnotes20: no course"); return; }
    g_noRedraw = 1;
    for (k = 1614; k <= 1621; k++) { RoadSection *s = &g_c.piece[k].halfB; int t, ax, ay;   /* (2) the hay bales over the road */
        if (g_c.piece[k].layout != 2 || !s->rowN || (t = RX_NarrTex(&g_ra, k, 1, s->rowCode, 0, 0, &ax, &ay)) < 0 || (strncmp(g_ra.tex[t].name, "HAY", 3) && strncmp(g_ra.tex[t].name, "COW", 3))) continue;
        for (j = 0; j < s->rowN && j < 8; j++) if (s->rowX[j] > s->edgeR) { int x0 = s->rowX[j]; s->rowX[j] = s->edgeL - (x0 - s->edgeR); nm++; LOG("pchnotes20: %s %dB x %d -> %d", g_ra.tex[t].name, k, x0, s->rowX[j]); }
        s->rowFlags &= ~2; BlockSync(k); }
    for (k = 0; k < g_c.n && k < g_ra.next; k++) for (h = 0; h < (g_c.piece[k].layout == 2 ? 2 : 1); h++) {   /* (1) */
        RoadSection *s = h ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; int t, ax, ay, m = 0, all = h && k >= 1679 && k <= 1682; const char *nmT;
        if (!s->rowN || (t = RX_NarrTex(&g_ra, k, h, s->rowCode, 0, 0, &ax, &ay)) < 0) continue;
        nmT = g_ra.tex[t].name;
        if (!all && !PchFarmName(nmT)) continue;
        for (j = 0; j < s->rowN && j < 8; j++) { int x = s->rowX[j], sd = x > s->edgeR ? 1 : x < s->edgeL ? 0 : -1;
            if (sd >= 0 && ((all && sd == 1) || (!all && PchBeachSide(k, h, sd)))) { nr++; LOG("pchnotes20: %.12s %d%c x %d off", nmT, k, h ? 'B' : 'A', x); continue; }
            s->rowX[m] = s->rowX[j]; s->rowH[m] = s->rowH[j]; m++; }
        if (m != s->rowN) { s->rowN = (unsigned char)m; BlockSync(k); } }
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pchnotes20: %d hay bales moved, %d farm objects off beaches", nm, nr);
    if (path && path[0]) LOG("pchnotes20: saved as %s: %d", path, SaveRrcTo(path)); }
/* CE_SIDEDUMP="<k0> <k1> <side>": each piece's side - its kind, vertices' heights (from the road's edge) and distances out, ground cells - to the log */
static void SideDump(const char *arg)
{   int a = 0, b = 0, sd = 0, k, v, h0 = g_half, hb = 0; if (sscanf(arg, "%d %d %d %d", &a, &b, &sd, &hb) < 2) return;   /* (a 4th number 1: carriageway B) */
    g_half = hb;
    for (k = a; k <= b && k < g_c.n; k++) { int h2 = hb && g_c.piece[k].layout == 2; const RoadSection *s = h2 ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; char t[400]; int l;
        l = sprintf(t, "sidedump %d %s curve %d lay %d half %d kind %d sk %d ok %d h0 %.0f y %.0f |", k, sd ? "R" : "L", s->curve, g_c.piece[k].layout, h2, s->kind, C3_SideKind(&g_ra, s, k, h2, sd), VtxOk(k, sd, 4), VtxGet(k, sd, 0), g_c.frame ? (h2 && g_c.frameB ? g_c.frameB[k].y : g_c.frame[k].y) : 0.0);
        for (v = 1; v <= 4; v++) l += sprintf(t + l, " %d:%+.0f@%.0f", v, VtxGet(k, sd, v) - VtxGet(k, sd, 0), VtxOut(k, sd, v));
        l += sprintf(t + l, " | gut %d ka %d %d %d %d wall %d %d %d", g_ra.ext && k < g_ra.next ? g_ra.ext[k].gutter[0][sd] : -1, s->kindArg[0], s->kindArg[1], s->kindArg[2], s->kindArg[3], s->wall[sd * 3], s->wall[sd * 3 + 1], s->wall[sd * 3 + 2]);
        l += sprintf(t + l, " | water %d cliff %d bld %d fit %d", C3_SideCells(&g_ra, s, k, h2, sd, C3_GWATER), C3_SideCells(&g_ra, s, k, h2, sd, C3_GCLIFF), C3_SideBld(&g_ra, s, k, h2, sd), g_c.piece[k].layout == 2 ? C3_FitInner(&g_c, k, h2) : -9);
        if (g_ra.ext && k < g_ra.next) { int c; unsigned short *ss; l += sprintf(t + l, " | cells"); for (c = 0; c <= 4; c++) l += sprintf(t + l, " %x", *CellVal(&g_ra.ext[k], hb, sd, c, &ss)); }
        LOG("%s", t);
        {   const RoadSection *a = &g_c.piece[k].halfA, *b = &g_c.piece[k].halfB; double ea = 0, eb = 0; int gs = g_c.piece[k].layout == 2 ? C3_GoreEdges(&g_c, k, C3_FitInner(&g_c, k, 0), &ea, &eb) : 0;   /* (the lane grids, for the join's markings) */
            LOG("sidedump %d lanes A off %d lane %d/%d edge %d %d laneEdge %d %d | B off %d lane %d/%d edge %d %d laneEdge %d %d | D %.0f gore %d %.0f %.0f", k, a->offset, a->laneL, a->laneR, a->edgeL, a->edgeR, a->laneEdgeL, a->laneEdgeR,
                b->offset, b->laneL, b->laneR, b->edgeL, b->edgeR, b->laneEdgeL, b->laneEdgeR, C3_FitD(&g_c, k), gs, ea, eb); } }
    g_half = h0; LOG("sidedump done"); }
/* Pacific Highway (user, 2026-11-28: "For pacific highway I want it to start on the beach please then the rest of the level"): the track's own road, its first stretch after the
   start a beach - the sea on the side the coast drops to further on (its walls of negative height), else the left - the level as long as before (CE_PCH) */
/* the City's bridge (user, 2026-11-29: "in the city map can you actually put in a part where you have to go over a large bridge and has water on both sides of the bridge ... like san
   francisco bridge"; "put the bridge maybe around the start of level 2 or so and make sure theres city buildings on either side of it"): the original's open stretch past level 1's
   finish (1868 .. 2003, the City's buildings before and after it) - both verges BRIDGE, P0 .. past P2 HOLE (the water below, on to the horizon); the game builds the towers, the
   cables and the lamps on it (course3d.h C3_SuspBridge).  CE_CITYBRIDGE=<path> on track 1 (the original), saved there */
static void SampleCityBridge(const char *path)
{   int a = 1868, b = 2004, k, sd;
    if (!g_open || g_c.n < b) return;
    for (k = a; k < b; k++) { const RoadSection *s = &g_c.piece[k].halfA; if (g_c.piece[k].layout == 2 || s->kind != SEC_PROFILE) { LOG("citybridge: piece %d not open ground (kind %d, layout %d) - not done", k, s->kind, g_c.piece[k].layout); return; } }
    g_noRedraw = 1;
    for (sd = 0; sd < 2; sd++) { SamplePaint(2, "BRIDGE", a, b - a, 0, sd, 0); SampleCells(2, "CLIFF HOLE", a, b - a, 0, sd, 1, 4); }
    for (k = a; k < b; k++) BlockSync(k);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("citybridge: pieces %d..%d a bridge over the water (level 1's finish %d)", a, b - 1, g_lvFin[0]);
    if (path) LOG("citybridge: saved as %s: %d", path, SaveRrcTo(path)); }
/* the City's second bridge (user, 2026-12-02 "in L4 can you put another bridge please but make it a fancy nice city bridge"): pieces a .. b - 1 cleared to open ground
   (ClearRange: the buildings off, the road kept), both verges BRIDGE, P0 .. past P2 HOLE - the game makes it cable-stayed past level 3's finish (course3d.h C3_StayBridge).
   CE_CITYBRIDGE2="<a> <b> <path>"; refused on a fork or a junction */
static void SampleCityBridge2(const char *arg)
{   int a = 0, b = 0, k, sd; char path[512] = "";
    sscanf(arg, "%d %d %511[^\n]", &a, &b, path);
    if (!g_open || a < 1 || b > g_c.n - 1 || b - a < 40) { LOG("citybridge2: bad range %d..%d", a, b); return; }
    for (k = a - 2; k < b + 2; k++) if (g_c.piece[k].layout == 2 || C3_JctAt(&g_ra, k)) { LOG("citybridge2: piece %d is a fork or a junction - not done", k); return; }
    g_noRedraw = 1; ClearRange(a, b);
    for (sd = 0; sd < 2; sd++) { SamplePaint(2, "BRIDGE", a, b - a, 0, sd, 0); SampleCells(2, "CLIFF HOLE", a, b - a, 0, sd, 1, 4); }
    for (k = a; k < b; k++) BlockSync(k);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("citybridge2: pieces %d..%d a bridge over the water (level 3's finish %d, level 4's %d)", a, b - 1, g_lvFin[2], g_lvFin[3]);
    if (path[0]) LOG("citybridge2: saved as %s: %d", path, SaveRrcTo(path)); }
static void SamplePch(const char *path)
{   int S = g_c.start, F = g_lvFin[0] > S ? g_lvFin[0] : g_c.n - 1, N = 360, k, votes[2] = { 0, 0 }, sea, n = g_c.n, D = -1, i, f0[5];
    for (k = S; k < F && k < g_c.n; k++) { const RoadSection *s = &g_c.piece[k].halfA; int sd; if (s->kind >= SEC_WALL1 && s->kind <= SEC_WALL_SPLIT) for (sd = 0; sd < 2; sd++) if (s->wall[sd * 3 + 2] < 0) votes[sd]++; }
    sea = votes[1] > votes[0] ? 1 : 0;
    for (i = 0; i < 5; i++) f0[i] = g_lvFin[i];
    if (!getenv("CE_PCHSHIFT")) {   /* (the beach ON the road's first stretch - the shift below takes originals out, and the game's course-data cursors crash over the objects of the
                                       pieces taken out (render\scenery_draw.c, 2026-11-29): only with CE_PCHSHIFT=1, a test) */
        N = (F - S) / 4; if (N > 320) N = 320;
        for (k = S; k < S + N + 4 && k < g_c.n; k++) if (g_c.piece[k].layout == 2) { N = k - S - 6; break; }
        g_noRedraw = 1; ClearRange(S - 40, S + N); SampleBeachSide(S - 40, N + 40, sea, 1); SampleEdges(S - 40, S + N); g_noRedraw = 0; Redraw(); g_dirty = 1;
        LOG("pch: the beach %d..%d on the road's first stretch (sea on the %s)", S - 40, S + N, sea ? "right" : "left");
        if (path) LOG("pch: saved as %s: %d", path, SaveRrcTo(path));
        return; }
    /* (user, 2026-11-29 "do 7": the beach put IN after the start, the original road after it - the level as long as before: as many single originals of level 1 left out,
       spread over it (none near a split, none at a block's start - the game needs a piece of every block of its course data, PlanSrcOk), each one's curve and hill on the
       piece before - so every finish stays on its piece and levels 2 .. 5 are as they were) */
    {   char *drop = (char *)calloc((size_t)g_n0 + 1, 1); int nd = 0, a0 = g_src[S] + 60, a1 = g_src[F] - 40, o, step; RoadPiece *pc; int *sr, j;
        if (!drop || a1 - a0 < 3 * N) { free(drop); LOG("pch: level 1 too short"); return; }
        step = (a1 - a0) / N;
        for (o = a1; o > a0 && nd < N; o -= step) { int q = o, t;
            for (t = 0; t < step - 1; t++, q--) { int j2, ok = 1;
                for (j2 = q - 12; j2 <= q + 12 && ok; j2++) if (j2 < 0 || j2 >= g_n0 || g_ext[j2].layout == 2) ok = 0;
                if (ok && g_pcur0 && (g_pcur0[q][0] != g_pcur0[q - 1][0] || g_pcur0[q + 1][0] != g_pcur0[q][0])) ok = 0;
                if (ok) { int j3; for (j3 = q - 1; j3 <= q + 1 && ok; j3++) { const RoadSection *h3 = &g_ext[j3].halfA; if (h3->rowN || h3->kindArg[0] || (j3 == q && getenv("CE_PCHNOSPR") && h3->spriteN)) ok = 0; } }   /* (no roadside things of its own or its neighbours': the game's objects hang on the originals - a piece of theirs left out crashed its sprite drawing) */
                if (ok && !drop[q - 1] && !drop[q + 1]) { drop[q] = 1; nd++; break; } } }
        if (nd < N) { LOG("pch: only %d originals of level 1 can be left out (%d wanted)", nd, N); N = nd; }
        pc = (RoadPiece *)malloc(sizeof(RoadPiece) * n); sr = (int *)malloc(sizeof(int) * n);
        if (!pc || !sr) { free(pc); free(sr); free(drop); return; }
        for (i = 0; i < S; i++) { pc[i] = g_c.piece[i]; sr[i] = g_src[i]; }
        for (; i < S + N; i++) { pc[i] = g_c.piece[S]; sr[i] = g_src[S]; pc[i].layout = 0; pc[i].halfA.curve = 0; pc[i].halfA.hill = 0; Derive(&pc[i].halfA, 0xb8); Derive(&pc[i].halfA, 0xbc);
            if (i > S) { pc[i].halfA.kindFlags &= ~0x38; pc[i].halfA.kindArg[0] = 0; } pc[i].halfB = pc[i].halfA; }   /* (one start grid: the copies of the start piece without its marks) */
        for (j = S; j < n && i < n; j++) { if (g_src[j] < g_n0 && drop[g_src[j]] && j < F) { RoadSection *pv = &pc[i - 1].halfA; int cv = pv->curve + g_c.piece[j].halfA.curve;
                pv->curve = cv > CE_MAXCURVE ? CE_MAXCURVE : cv < -CE_MAXCURVE ? -CE_MAXCURVE : cv; pv->hill += g_c.piece[j].halfA.hill; Derive(pv, 0xb8); Derive(pv, 0xbc); if (pc[i - 1].layout != 2) pc[i - 1].halfB = pc[i - 1].halfA; continue; }
            pc[i] = g_c.piece[j]; sr[i] = g_src[j]; i++; }
        free(drop);
        if (i != n || !PlanSrcOk(sr, n)) { LOG("pch: the shifted course does not work out (%d of %d pieces, blocks %d) - not done", i, n, PlanSrcOk(sr, n)); free(pc); free(sr); return; }
        CourseSet(n, pc, sr); D = a0; }
    LOG("pch: the beach %d..%d put in after the start, %d originals from %d on left out (finishes %d %d %d %d %d -> %d %d %d %d %d, start %d)", S, S + N, N, D,
        f0[0], f0[1], f0[2], f0[3], f0[4], g_lvFin[0], g_lvFin[1], g_lvFin[2], g_lvFin[3], g_lvFin[4], g_c.start);
    g_noRedraw = 1; ClearRange(S - 40, S + N);
    SampleBend(S + 30, 150, 9); SampleBend(S + 190, 150, -9);   /* (the beach road: two gentle bends) */
    SampleBeachSide(S - 40, N + 40, sea, 1);
    SampleEdges(S - 40, S + N);
    g_noRedraw = 0; Redraw(); g_dirty = 1;
    LOG("pch: the beach %d..%d (sea on the %s: walls dropping %d left, %d right)", S - 40, S + N, sea ? "right" : "left", votes[0], votes[1]);
    if (path) LOG("pch: saved as %s: %d", path, SaveRrcTo(path)); }
/* The Peninsula (user, 2026-11-28: "I want to start off in the city briefly and then it should start to have suburb houses and then go to L2 which is green/ grass L3, then L4 and
   L5 is beach / palm trees and ocean setting"): New track (the track's own forks out), then by stretch - the city (concrete, the City's buildings), the suburbs to level 1's finish
   (pavement, lawns, the SUBURB houses with their driveways, hedges behind), level 2 green and rolling (grass, shrubs, a wood now and then), level 3 woods and hills, levels 4
   and 5 the coast (SampleBeachSide, now and then a sea cliff with the sea below); bends all the way, hills only inland (CE_PENINSULA) */
static void SamplePeninsula(const char *path)
{   int S, L1, L2, L3, L5, k, sd, j, C0, sea = 0;
    if (!g_open) return;
    ClearCourse(1); g_noRedraw = 1;
    for (k = 0; k < g_c.n; k++) if (g_c.piece[k].layout == 2) { g_c.piece[k].layout = 0; BlockSync(k); } g_optNoTrackForks = 1;   /* (the track's own forks out: single road) */
    if (g_ra.ext) memset(g_ra.ext, 0, sizeof(RrcExtra) * g_ra.next);
    for (k = 0; k < g_c.n; k++) { RoadSection *s = &g_c.piece[k].halfA; if (s->kindFlags & 0x18 && (k < g_c.start - 12 || k > g_c.start + 12)) { s->kindFlags &= ~0x18; BlockSync(k); } }   /* (no junction marks but the start grid's) */
    S = g_c.start; L1 = g_lvFin[0]; L2 = g_lvFin[1]; L3 = g_lvFin[2]; L5 = g_lvFin[4] > 0 ? g_lvFin[4] : g_c.n - 1;
    if (L1 <= S + 300 || L2 <= L1 || L3 <= L2 || L5 <= L3) { LOG("peninsula: the finishes %d %d %d %d (start %d) - too short", L1, L2, L3, L5, S); return; }
    C0 = S + (L1 - S) / 5;   /* (the city: the first fifth of level 1) */
    LOG("peninsula: start %d, city to %d, suburbs to %d, green to %d, woods to %d, the coast to %d (%d pieces)", S, C0, L1, L2, L3, L5, g_c.n);
    /* the road: the original Peninsula's own curves and hills (user, 2026-11-29 "make the New Peninsula copy the heights/curves of the previous version please where possible. its
       too boring at the moment") - each piece's from the original it is made from; the beach stretches level below */
    for (k = 0; k < g_c.n; k++) { RoadSection *s = &g_c.piece[k].halfA; const RoadSection *o = &g_ext[g_src[k] >= 0 && g_src[k] < g_n0 ? g_src[k] : 0].halfA;
        s->curve = o->curve; s->hill = o->hill;
        if (k > C0 && k < L1) { double w = (k - C0) / 40.0, f; if ((L1 - k) / 40.0 < w) w = (L1 - k) / 40.0; if (w > 1) w = 1; f = 1 - 0.65 * w; s->hill = (int)(s->hill * f); }   /* (the suburbs gentler:
                                                                     a third of the hills, eased in and out over 40 pieces - user, 2026-11-29 "make the suburbs a little bit less hilly") */
        Derive(s, 0xb8); Derive(s, 0xbc); BlockSync(k); }
    (void)j;
    g_noRedraw = 0; Redraw(); g_noRedraw = 1;
    /* the city */
    for (sd = 0; sd < 2; sd++) { SampleCells(2, "CONCRETE", S - 40, C0 - S + 40, 0, sd, 0, 1); SamplePaint(3, "mix", S - 40, C0 - S + 40, 0, sd, 2); }
    {   int nw = 0; TerrBegin();   /* (the shops near the road - user note 2026-11-29 "can you bring the shops/city closer to the road please": P0, the pavement before them, 180 wide;
                                      P1 and P2 as wide as they were) */
        for (k = S - 40 > 0 ? S - 40 : 0; k < C0 && k < g_c.n; k++) for (sd = 0; sd < 2; sd++) if (TerrRec(k)) { double ve = VtxOut(k, sd, 1), w1 = VtxOut(k, sd, 3) - VtxOut(k, sd, 2), w2 = VtxOut(k, sd, 4) - VtxOut(k, sd, 3); int q;
            if (VtxOut(k, sd, 2) - ve <= 200) continue;
            for (q = 0; q < 2; q++) { VtxOutSet(k, sd, 2, ve + 180); VtxOutSet(k, sd, 3, ve + 180 + w1); VtxOutSet(k, sd, 4, ve + 180 + w1 + w2); }
            BlockSync(k); nw++; }
        TerrEnd(); LOG("peninsula: %d city sides narrowed", nw); }
    /* the suburbs: a pavement, lawns, the houses from P1, a hedge or the trees behind */
    for (sd = 0; sd < 2; sd++) { SamplePaint(2, "CONCRETE", C0, L1 - C0, 0, sd, 0); SampleCells(2, "LAWN", C0, L1 - C0, 0, sd, 1, 3);
        for (k = C0; k < L1; k += 60) SamplePaint(2, ((k / 60) & 1) ? "GREEN SHRUB" : "SHRUB", k, 60 < L1 - k ? 60 : L1 - k, 0, sd, 4);
        SamplePaint(3, "SUBURB", C0, L1 - C0, 0, sd, 2); }
    {   int nw = 0; TerrBegin();   /* (the suburbs closer to the road - user, 2026-11-29 "bring the houses ... closer to the road please, bring the terrain walls closer too": P0 a strip of
                                      lawn, P1 the lots, P2 narrow - the hedge behind them near) */
        for (k = C0; k < L1 && k < g_c.n; k++) for (sd = 0; sd < 2; sd++) if (TerrRec(k)) { double ve = VtxOut(k, sd, 1); int q;
            for (q = 0; q < 2; q++) { VtxOutSet(k, sd, 2, ve + 200); VtxOutSet(k, sd, 3, ve + 200 + 1950); VtxOutSet(k, sd, 4, ve + 200 + 1950 + 250); }
            BlockSync(k); nw++; }
        TerrEnd(); LOG("peninsula: %d suburb sides narrowed", nw); }   /* (the houses last: ground painted past their first cell after them took them away) */
    {   /* the suburbs' cross streets (user, 2026-11-29 "Put more intersections and crossings between the suburbs houses please maybe every 20 houses"): every 20 lots (C3_CABLOT
           pieces each) a street - a crossing with traffic lights on its four corners, then a T junction (its side street left, then right) with a stop sign; the street on a lot's
           middle two pieces, its corner pieces too short for a house (lawn) */
        int jn = 0, jk;
        for (jk = C0 + 20 * C3_CABLOT; jk + 2 * C3_CABLOT < L1; jk += 20 * C3_CABLOT, jn++) { int j0 = jk - jk % C3_CABLOT + 1, cross = !(jn & 1), ts = (jn >> 1) & 1;
            SamplePaint(0, "JUNCTION", j0, 2, 0, 0, 6);
            for (sd = 0; sd < 2; sd++) if (cross || sd == ts) SampleCells(2, "SIDE STREET", j0, 2, 0, sd, 0, 4);
            if (cross) for (sd = 0; sd < 2; sd++) { SamplePaint(2, "TRAFFIC LIGHTS", j0 - 1, 1, 0, sd, 0); SamplePaint(2, "TRAFFIC LIGHTS", j0 + 2, 1, 0, sd, 0); }
            else SamplePaint(2, "STOP SIGN", j0 + 2, 1, 0, ts, 0);
            LOG("peninsula: %s %d..%d", cross ? "crossing" : ts ? "T junction (right)" : "T junction (left)", j0, j0 + 1); } }
    /* level 2: green and grass - meadows, shrubs, a wood now and then */
    for (sd = 0; sd < 2; sd++) for (k = L1; k < L2; k += 40) { unsigned h = SampleH((unsigned)(k / 40), (unsigned)sd * 5 + 1); int n = 40 < L2 - k ? 40 : L2 - k, r = (int)(h % 100);
        g_fpFlat = 1; SamplePaint(4, "GRAVEL", k, n, 0, sd, 0); g_fpFlat = 0;
        if (r < 55) { SampleCells(2, "original", k, n, 0, sd, 1, 3); SamplePaint(2, r < 25 ? "SHRUB" : "GREEN SHRUB", k, n, 0, sd, 4); }
        else if (r < 80) { SampleCells(2, "original", k, n, 0, sd, 1, 1); SampleCells(2, "SHRUB", k, n, 0, sd, 2, 2); SampleCells(2, "GREEN SHRUB", k, n, 0, sd, 3, 4); }
        else { SampleCells(2, "LAWN", k, n, 0, sd, 1, 2); SampleCells(2, "SHRUB", k, n, 0, sd, 3, 4); } }   /* (no tall trees on this course: user, 2026-11-29) */
    {   int nh = 0; TerrBegin();   /* (the meadows' hills: P2 and P3 up and down along the road) */
        for (k = L1; k < L3; k++) for (sd = 0; sd < 2; sd++) if (TerrRec(k)) { double t = sin((k - L1) * 0.021 + sd * 1.7) * sin((k - L1) * 0.0063 + sd), hg = t > 0 ? t : 0; VtxAdd(k, sd, 3, (int)(500 * hg)); VtxAdd(k, sd, 4, (int)(1600 * hg)); BlockSync(k); nh++; }
        TerrEnd(); (void)nh; }
    /* level 3: woods and hills */
    for (sd = 0; sd < 2; sd++) for (k = L2; k < L3; k += 36) { unsigned h = SampleH((unsigned)(k / 36), (unsigned)sd * 9 + 4); int n = 36 < L3 - k ? 36 : L3 - k, r = (int)(h % 100);
        g_fpFlat = 1; SamplePaint(4, "GRAVEL", k, n, 0, sd, 0); g_fpFlat = 0;
        if (r < 45) { SampleCells(2, "SHRUB", k, n, 0, sd, 1, 2); SampleCells(2, "GREEN SHRUB", k, n, 0, sd, 3, 4); }   /* (scrub and hedgerows - no tall trees) */
        else if (r < 70) { SampleCells(2, "original", k, n, 0, sd, 1, 1); SampleCells(2, "SHRUB", k, n, 0, sd, 2, 4); }
        else { SampleCells(2, "original", k, n, 0, sd, 1, 2); SampleCells(2, "GREEN SHRUB", k, n, 0, sd, 3, 4); } }
    /* levels 4 and 5: the coast - the beach on one side, and now and then (a stretch in five) a sea cliff instead, the sea below */
    {   int zl = (L5 + 20 - L3) / 9, z; if (zl < 60) zl = 60;
        for (z = 0, k = L3; k < L5 + 20; k += zl, z++) { int n = zl < L5 + 20 - k ? zl : L5 + 20 - k; unsigned h = SampleH((unsigned)z, 77u);
            if (h % 5 == 0 && z > 0) { g_fpFlat = 1; SamplePaint(4, "GRAVEL", k, n, 0, sea, 0); g_fpFlat = 0; SamplePaint(2, "SCREE", k, n, 0, sea, 1); SampleCells(5, "SEA CLIFF", k, n, 0, sea, 2, 4);
                g_fpFlat = 1; SamplePaint(4, "GRAVEL", k, n, 0, !sea, 0); g_fpFlat = 0; SampleCells(2, "SHRUB", k, n, 0, !sea, 1, 2); SampleCells(5, "CLIFF", k, n, 0, !sea, 3, 4); LOG("peninsula: sea cliffs %d..%d", k, k + n); }
            else { int q; for (q = k; q < k + n && q < g_c.n; q++) { RoadSection *s = &g_c.piece[q].halfA; s->hill = 0; Derive(s, 0xbc); BlockSync(q); } SampleBeachSide(k, n, sea, 0); } } }   /* (the beach level: the sea at one height) */
    g_noRedraw = 0; Redraw();
    SampleEdges(S - 40, L5 + 20); SampleRails(S > 40 ? S - 40 : 0, L5 + 20 < g_c.n ? L5 + 20 : g_c.n);
    {   int ng = 0;   /* gutters along the streets (user, 2026-11-29 "in the penisula put gutters please for whereever there are shops or houses"): every side with buildings - its gutter
                         on, the plain style, no white edge line; not across a cross street's mouth */
        for (k = 0; k < g_c.n && k < g_ra.next; k++) for (sd = 0; sd < 2; sd++) { const RoadSection *s = &g_c.piece[k].halfA; unsigned char *g = &g_ra.ext[k].gutter[0][sd];
            if (g_c.piece[k].layout == 2 || !C3_SideBld(&g_ra, s, k, 0, sd) || (C3_SideCells(&g_ra, s, k, 0, sd, C3_GSIDEST) & 1)) continue;
            *g = (unsigned char)((*g & ~3 & ~(3 << 5) & ~0x80) | 1); ng++; }
        LOG("peninsula: gutters on %d sides with buildings", ng); }
    g_optTraffic = 80;
    LOG("peninsula: done");
    if (path) LOG("peninsula: saved as %s: %d", path, SaveRrcTo(path)); }
/* the Sierra Nevada after the notes of 2026-11-29 (CE_SIERRA3 - the saved course, its edits kept): the lake bank (pieces 1411 .. 1593 right, P1 and P2 SEA CLIFF - a drop of ~2000
   into water, "a massive hole in the terrain and water looks like its a water fall"): the lake at the ground's height (WATER on P1 and P2), a cliff rising behind it (P3 CLIFF);
   where cabins stand (CABINS and the forest buildings from P1) P0 narrow - the cabins near the road ("bring them closer to the road") */
static void SampleSierra3(void)
{   int k, sd, n = 0, nc = 0, a = -1; unsigned short sc = (unsigned short)(RRC_BAND | RRC_GEN | C3_GSEACLIFF);
    if (!g_ra.ext) return;
    for (sd = 0; sd < 2; sd++) for (k = 0; k <= g_lvFin[1] && k <= g_c.n; k++) {   /* (before level 2's finish: the mountain's drops past it are SampleSierra2's, kept) */
        int has = k < g_lvFin[1] && k < g_c.n && k < g_ra.next && (g_ra.ext[k].band[0][sd][1] == sc || g_ra.ext[k].band[0][sd][0] == sc);
        if (has && a < 0) a = k;
        if (!has && a >= 0) { SampleCells(2, "WATER", a, k - a, 0, sd, 2, 3); SamplePaint(5, "CLIFF", a, k - a, 0, sd, 4); LOG("sierra3: %d..%d %s - a lake with a cliff behind", a, k - 1, sd ? "right" : "left"); n += k - a; a = -1; } }
    TerrBegin();
    for (k = 0; k < g_c.n && k < g_ra.next; k++) for (sd = 0; sd < 2; sd++) {
        if (g_c.piece[k].layout == 2 || FacIsCabin(g_ra.ext[k].fac[0][sd]) < 0 || !TerrRec(k)) continue;
        { double ve = VtxOut(k, sd, 1), p0 = VtxOut(k, sd, 2); if (p0 - ve > 300) { VtxOutSet(k, sd, 2, ve + 260); BlockSync(k); nc++; } } }
    TerrEnd();
    LOG("sierra3: %d lake pieces, %d cabin sides' P0 narrowed", n, nc); }
/* the Sierra Nevada after the notes of 2026-11-30 (CE_SIERRA4 - the saved course, its edits kept; NOT idempotent: the smoothing runs again each time; CE_S4SKIP bits leave parts out):
   - 1: no water from level 2's finish on (user: "Get rid of the water after Level 3. there should be no more water. just replace it"): WATER and SEA CLIFF cells -> FOREST up to
     level 3's finish, SCREE past it; the holes there without their water;
   - 2: the mountain road's back-and-forth taken out (user: "too curvy back and forth. its a cliff face and somehow it manages to have impossible geometry"): carriageway A's curves
     from level 1's finish on smoothed (a Gaussian over CE_S4SIG pieces, 9 by default) outside the forks and 40 pieces either side of them, then clamped; undone if the road then
     comes nearer another stretch of itself than it did (or 6000) */
static int SampleCellHas(int k, int hh, int sd, int c, unsigned g) { unsigned short *set, *v; if (!g_ra.ext || k < 0 || k >= g_ra.next || k >= g_c.n || (hh && g_c.piece[k].layout != 2)) return 0; v = CellVal(&g_ra.ext[k], hh, sd, c, &set); return *v == (unsigned short)(RRC_BAND | RRC_GEN | g); }
static int SampleNoWater(int k0, int k1, const char *with)   /* WATER / SEA CLIFF on pieces k0 .. k1 - 1 (both halves, every cell) -> `with`; returns the cells */
{   int hh, sd, c, k, a, n = 0;
    for (hh = 0; hh < 2; hh++) for (sd = 0; sd < 2; sd++) for (c = 0; c <= 4; c++) for (k = k0, a = -1; k <= k1; k++) {
        int w = k < k1 && (SampleCellHas(k, hh, sd, c, C3_GWATER) || SampleCellHas(k, hh, sd, c, C3_GSEACLIFF));
        if (w && a < 0) a = k;
        if (!w && a >= 0) { SamplePaint(2, with, a, k - a, hh, sd, c); n += k - a; a = -1; } }
    for (k = k0; k < k1 && k < g_ra.next; k++) for (hh = 0; hh < 2; hh++) for (sd = 0; sd < 2; sd++) if (g_ra.ext[k].holeWater[hh][sd] >= 0 && (SampleCellHas(k, hh, sd, 1, C3_GHOLE) || SampleCellHas(k, hh, sd, 2, C3_GHOLE) || SampleCellHas(k, hh, sd, 3, C3_GHOLE) || SampleCellHas(k, hh, sd, 4, C3_GHOLE))) { g_ra.ext[k].holeWater[hh][sd] = -1; n++; }
    return n; }
static void SampleSierra4(void)
{   int k, S = g_c.start, L1 = g_lvFin[0], L2 = g_lvFin[1], L3 = g_lvFin[2], skip = getenv("CE_S4SKIP") ? atoi(getenv("CE_S4SKIP")) : 0;
    if (!g_ra.ext || L1 <= S || L2 <= L1 || L3 <= L2) { LOG("sierra4: the course has no level finishes"); return; }
    if (!(skip & 1)) { int a = SampleNoWater(L2, L3, "FOREST"), b = SampleNoWater(L3, g_c.n, "SCREE"); LOG("sierra4: water gone past level 2's finish - %d cells forest, %d scree", a, b); }
    if (!(skip & 2)) {
        double sig = getenv("CE_S4SIG") ? atof(getenv("CE_S4SIG")) : 9.0, gap0, gap1, lim; int R = (int)(sig * 3), n = g_c.n, j, ns = 0, rev0 = 0, rev1 = 0;
        int *cv = (int *)malloc(sizeof(int) * n), *nv = (int *)malloc(sizeof(int) * n); unsigned char *fix = (unsigned char *)calloc(n, 1);
        if (!cv || !nv || !fix) { free(cv); free(nv); free(fix); return; }
        SampleFrames(); gap0 = SampleSelfGap(160); lim = gap0 < 6000 ? gap0 : 6000;
        for (k = 0; k < n; k++) { cv[k] = nv[k] = g_c.piece[k].halfA.curve; if (k < L1 + 6 || g_c.piece[k].layout == 2) fix[k] = 1; }
        for (k = 0; k < n; k++) if (g_c.piece[k].layout == 2) for (j = k - 40; j <= k + 40; j++) if (j >= 0 && j < n) fix[j] |= 2;   /* (the forks and 40 pieces round them as they are) */
        for (k = 0; k < n; k++) if (!fix[k]) { double sw = 0, sv = 0; for (j = k - R; j <= k + R; j++) { double w; if (j < 0 || j >= n || fix[j]) continue; w = exp(-0.5 * (j - k) * (j - k) / (sig * sig)); sw += w; sv += w * cv[j]; }
            nv[k] = sw > 0 ? (int)floor(sv / sw + 0.5) : cv[k]; }
        for (k = 1; k < n; k++) { if ((cv[k] > 8) != (cv[k - 1] > 8) && (cv[k] < -8 || cv[k - 1] < -8) && !fix[k]) rev0++; if ((nv[k] > 8) != (nv[k - 1] > 8) && (nv[k] < -8 || nv[k - 1] < -8) && !fix[k]) rev1++; }   /* (turn to opposite turn) */
        for (k = 0; k < n; k++) if (nv[k] != cv[k]) { RoadSection *s = &g_c.piece[k].halfA; s->curve = nv[k]; Derive(s, 0xb8); BlockSync(k); ns++; }
        SampleCurveClamp(L1 + 6, n - L1 - 6); SampleFrames(); gap1 = SampleSelfGap(160);
        if (gap1 < lim) { for (k = 0; k < n; k++) if (g_c.piece[k].halfA.curve != cv[k]) { RoadSection *s = &g_c.piece[k].halfA; s->curve = cv[k]; Derive(s, 0xb8); BlockSync(k); } SampleFrames();
            LOG("sierra4: smoothing undone - the road came within %.0f of itself (was %.0f)", gap1, gap0); }
        else LOG("sierra4: curves smoothed (sigma %.1f) on %d pieces - turn reversals %d -> %d; nearest approach %.0f (was %.0f)", sig, ns, rev0, rev1, gap1, gap0);
        free(cv); free(nv); free(fix); }
    if (!(skip & 4)) {   /* 4: the mountain on one side, the drop on the other, all the way up (user, 2026-11-30: "you cant have the cliff on both sides of the road once you start the cliff ...
                            keep the mountain on one side and the cliff and drop on the other side of the road. dont swap them over"): from level 2's finish on, single road only (the
                            forks and 12 pieces round them left), the side with more cliff now the mountain - P3 CLIFF, P0 .. P2 close to the road, no guard rail; the other the
                            drop - no cliff, P2 / P3 falling away (deeper up the mountain, eased in over the first 30 pieces), its guard rail all along */
        int M, cnt[2] = { 0, 0 }, sd, nm = 0, nd = 0, n = g_c.n; unsigned char *ok = (unsigned char *)calloc(n + 1, 1);
        if (!ok) return;
        for (k = L2; k < n; k++) { int j, sp = 0; for (j = k - 12; j <= k + 12; j++) if (j >= 0 && j < n && g_c.piece[j].layout == 2) { sp = 1; break; } ok[k] = !sp; }
        for (k = L2; k < n; k++) for (sd = 0; sd < 2; sd++) if (SampleCellHas(k, 0, sd, 4, C3_GCLIFF)) cnt[sd]++;
        M = cnt[1] > cnt[0] ? 1 : 0;
        for (k = L2; k < n; ) { int e = k, sn; if (!ok[k]) { k++; continue; } sn = k >= g_lvFin[3] && g_lvFin[3] > 0;
            while (e < n && ok[e] && (e >= g_lvFin[3] && g_lvFin[3] > 0) == sn) e++;
            SamplePaint(5, "CLIFF", k, e - k, 0, M, 4);   /* (the mountain) */
            for (sd = 2; sd <= 4; sd++) { int a = -1, j; for (j = k; j <= e; j++) { int cl = j < e && SampleCellHas(j, 0, !M, sd, C3_GCLIFF); if (cl && a < 0) a = j; if (!cl && a >= 0) { SamplePaint(2, sn ? "SNOW" : "SCREE", a, j - a, 0, !M, sd); a = -1; } } }   /* (no cliff on the drop side) */
            k = e; }
        TerrBegin();
        for (k = L2; k < n; k++) { RoadSection *s = &g_c.piece[k].halfA; double ve, ramp = (k - L2) / 30.0; int deep = k < L3 ? 1200 : k < g_lvFin[3] ? 1800 : 2600, *ph3, *ph4;
            if (!ok[k] || !TerrRec(k)) continue;
            if (ramp > 1) ramp = 1;
            if (EnsureTerrain(k, M)) { ve = VtxOut(k, M, 1); VtxOutSet(k, M, 2, ve + 160); VtxOutSet(k, M, 3, ve + 260); VtxOutSet(k, M, 4, ve + 360);
                ph3 = &s->profile[((3 - 2) * 2 + M) * 2 + 1]; ph4 = &s->profile[((4 - 2) * 2 + M) * 2 + 1]; if (*ph3 < 0) *ph3 = 0; if (*ph4 < 0) *ph4 = 0; nm++; }   /* (the mountain's foot: not below the road) */
            if (EnsureTerrain(k, !M)) { int d3 = (int)(-deep * 0.25 * ramp), d4 = (int)(-deep * ramp);
                ph3 = &s->profile[((3 - 2) * 2 + !M) * 2 + 1]; ph4 = &s->profile[((4 - 2) * 2 + !M) * 2 + 1]; if (*ph3 > d3) *ph3 = d3; if (*ph4 > d4) *ph4 = d4; nd++; }
            RailSide(k, 0, M, 0, 1); RailSide(k, 0, !M, 1, 1); BlockSync(k); }
        TerrEnd(); free(ok);
        LOG("sierra4: from level 2's finish the mountain on the %s (%d pieces), the drop on the %s (%d) - cliff cells were %d left / %d right", M ? "right" : "left", nm, M ? "left" : "right", nd, cnt[0], cnt[1]); }
    if (!(skip & 8)) {   /* 8: the forks' B roads (user: "on segment 2.7k fork b replace the green with cliff or trees"; "Sierra nevada's right fork doesnt look right in many places"):
                            each fork's B, where a side's P0 .. P3 is unpainted (the original's grass) or a raw set picture (a code without RRC_GEN: fork 1's inner side 640 .. 769 went
                            picture / bare / picture), FOREST on P0 .. P2 and P3 - P3 CLIFF on the outer side past level 2's finish (the mountain); fork 1's town (CONCRETE, its buildings) kept */
        int sd, c, nb = 0;
        for (sd = 0; sd < 2; sd++) for (c = 1; c <= 4; c++) { int a = -1;
            for (k = 0; k <= g_c.n; k++) { int bad = 0; unsigned short *set, *v;
                if (k < g_c.n && k < g_ra.next && g_c.piece[k].layout == 2) { v = CellVal(&g_ra.ext[k], 1, sd, c, &set); bad = *v == 0 || ((*v & RRC_BAND) && !(*v & RRC_GEN)); if (bad && FacIsCabin(g_ra.ext[k].fac[1][sd]) >= 0) bad = 0; if (bad && g_ra.ext[k].bld[1][sd]) bad = 0; }   /* (buildings on the side: as it is) */
                if (bad && a < 0) a = k;
                if (!bad && a >= 0) { int cl = c == 4 && sd == 1 && a >= L2; SamplePaint(cl ? 5 : 2, cl ? "CLIFF" : "FOREST", a, k - a, 1, sd, c); nb += k - a; a = -1; } } }
        LOG("sierra4: the forks' B - %d bare cells painted", nb); } }
/* the Sierra Nevada after the notes of 2026-11-30 02:08 .. 02:15 (CE_SIERRA5 - the saved course after CE_SIERRA4; CE_S5SKIP bits leave parts out):
   - 1 the mountain side (the right from level 2's finish, single road) P2 and P3 CLIFF: a full wall with its plateau on top, not a low wall with the sky behind it (notes "give these
     cliffs a top please, like rocky textured tops", "this is all malformed can you put tops on these?");
   - 2 the drop side (the left from level 2's finish; carriageway A, forks too - their left is A's outer side): P0 / P1 forest floor (snow past level 4's finish) at the road's
     height, P2 a steep face, P3 far below - WATER up to fork 2 (a lake), REDWOOD up to level 4's finish, SNOW past it (the game fills on out: course3d.h C3_DropFill - the lake, the
     giant redwoods, the clouds); 2745 .. 2885 (notes "put houses instead of just asphalt empty space here") level ground with CABINS from P1 (user: "they should fill with water at the
     start of the mountain but then move onto tall trees and then start to put heavy fog and clouds on the cliff so you cant see down it");
   - 4 short cliffs gone (note "a small clift that start and ends too quickly"): CLIFF runs under 30 pieces on a cell -> FOREST (SNOW past level 4's finish);
   - 8 P0 gravel / scree / bare beside trees on P1 (notes "These gravel p0's ... bring the trees closer", "any instance you see trees p1, and asphalt in p0 just bring the trees in
     closer"): P0 the trees' ground, 90 wide - both carriageways;
   - 16 fork 2's approach (2560 .. 2593) four lanes, two each side of the centre line (notes "just keep it 4 lanes", "split 4 lanes to 2 lanes each side of the fork") */
static void SampleSierra5(void)
{   int k, sd, c, n = g_c.n, L2 = g_lvFin[1], L3 = g_lvFin[2], L4 = g_lvFin[3], F2 = -1, skip = getenv("CE_S5SKIP") ? atoi(getenv("CE_S5SKIP")) : 0, M = 1, D = 0, cnt = 0;
    unsigned short GV = (unsigned short)(RRC_BAND | RRC_GEN | 25), SC = (unsigned short)(RRC_BAND | RRC_GEN | 29);
    if (!g_ra.ext || L2 <= 0 || L3 <= L2 || L4 <= L3) { LOG("sierra5: the course has no level finishes"); return; }
    for (k = L2; k < n; k++) if (g_c.piece[k].layout == 2 && g_c.piece[k - 1].layout != 2) { F2 = k; break; }
    if (F2 < 0) F2 = L3;
    if (!(skip & 4)) { int hh, a, nr = 0; for (hh = 0; hh < 2; hh++) for (sd = 0; sd < 2; sd++) for (c = 1; c <= 4; c++) for (k = 0, a = -1; k <= n; k++) {   /* (first: the mountain's own cliff is laid after) */
            int cl = k < n && SampleCellHas(k, hh, sd, c, C3_GCLIFF);
            if (cl && a < 0) a = k;
            if (!cl && a >= 0) { if (k - a < 30) { SamplePaint(2, a >= L4 ? "SNOW" : "FOREST", a, k - a, hh, sd, c); nr++; } a = -1; } }
        LOG("sierra5: %d short cliff runs gone", nr); }
    if (!(skip & 1)) {
        for (k = L2; k < n; ) { int e = k; if (g_c.piece[k].layout == 2) { k++; continue; } while (e < n && g_c.piece[e].layout != 2) e++;
            SampleCells(5, "CLIFF", k, e - k, 0, M, 3, 4); cnt += e - k; k = e; }
        LOG("sierra5: the mountain (right) P2 + P3 cliff on %d pieces", cnt); }
    if (!(skip & 2)) { int nz[4] = { 0, 0, 0, 0 }, H0 = 2745, H1 = 2885;
        for (k = L2; k < n; ) {   /* (the cells, in runs of one zone) */
            int z = k >= H0 && k < H1 ? 3 : k < F2 ? 0 : k < L4 ? 1 : 2, e = k; static const char *const p3[4] = { "WATER", "REDWOOD", "SNOW", "FOREST" };
            while (e < n && (e >= H0 && e < H1 ? 3 : e < F2 ? 0 : e < L4 ? 1 : 2) == z) e++;
            SampleCells(2, z == 2 ? "SNOW" : "REDWOOD DUFF", k, e - k, 0, D, 1, 2);
            SamplePaint(2, z == 2 ? "SNOW" : z == 3 ? "FOREST" : "SCREE", k, e - k, 0, D, 3);
            SamplePaint(2, p3[z], k, e - k, 0, D, 4);
            if (z == 3) SamplePaint(3, "CABINS", k, e - k, 0, D, 2);
            nz[z] += e - k; k = e; }
        TerrBegin();
        for (k = L2; k < n; k++) { RoadSection *s = &g_c.piece[k].halfA; int z = k >= H0 && k < H1 ? 3 : k < F2 ? 0 : k < L4 ? 1 : 2, deep = z == 0 ? 1800 : z == 1 ? 2600 : 3200, *ph2, *ph3, *ph4; double ve, ramp = (k - L2) / 30.0;
            if (!TerrRec(k) || !EnsureTerrain(k, D)) continue;
            if (ramp > 1) ramp = 1;
            ve = VtxOut(k, D, 1);
            if (z == 3) { VtxOutSet(k, D, 2, ve + 90); VtxOutSet(k, D, 3, ve + 1900); VtxOutSet(k, D, 4, ve + 2900); }   /* (the cabins' lots on P1) */
            else { VtxOutSet(k, D, 2, ve + 90); VtxOutSet(k, D, 3, ve + 700); VtxOutSet(k, D, 4, ve + 960); }   /* (P0 narrow, P1 the floor at the edge, P2 the face) */
            ph2 = &s->profile[((2 - 2) * 2 + D) * 2 + 1]; ph3 = &s->profile[((3 - 2) * 2 + D) * 2 + 1]; ph4 = &s->profile[((4 - 2) * 2 + D) * 2 + 1];
            *ph2 = 0; *ph3 = 0; *ph4 = z == 3 ? 0 : (int)(-deep * ramp);
            BlockSync(k); }
        TerrEnd();
        LOG("sierra5: the drop side - lake %d (to fork 2 at %d), redwoods %d, clouds %d, houses %d pieces", nz[0], F2, nz[1], nz[2], nz[3]); }
    if (!(skip & 8)) { int hh, nb = 0; TerrBegin();
        for (hh = 0; hh < 2; hh++) for (k = 0; k < n; k++) for (sd = 0; sd < 2; sd++) { unsigned short *set, *p0, *p1; int g1;
            if ((hh && g_c.piece[k].layout != 2) || k >= g_ra.next || g_ra.ext[k].bld[hh][sd] || C3_SideWalk(&g_ra, hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA, k, hh, sd)) continue;
            if (!hh && k >= L2 && sd == D) continue;   /* (the drop side: above) */
            p0 = CellVal(&g_ra.ext[k], hh, sd, 1, &set); p1 = CellVal(&g_ra.ext[k], hh, sd, 2, &set);
            if (!(*p0 == GV || *p0 == SC || *p0 == 0)) continue;
            g1 = *p1 == (unsigned short)(RRC_BAND | RRC_GEN | 0) ? 0 : *p1 == (unsigned short)(RRC_BAND | RRC_GEN | C3_GFOREST) ? 1 : *p1 == (unsigned short)(RRC_BAND | RRC_GEN | C3_GDUFF) ? 2 : -1;
            if (g1 < 0 || !TerrRec(k)) continue;
            g_half = hh; SamplePaint(2, g1 == 0 ? "REDWOOD" : g1 == 1 ? "FOREST" : "REDWOOD DUFF", k, 1, hh, sd, 1); g_half = hh;
            { double ve = VtxOut(k, sd, 1), o = VtxOut(k, sd, 2); if (o - ve > 90) VtxOutSet(k, sd, 2, ve + 90); } g_half = 0; BlockSync(k); nb++; }
        TerrEnd(); LOG("sierra5: %d sides' P0 the trees' ground, narrow", nb); }
    if (!(skip & 16) && F2 > 40) { int j, nl = 0; TerrBegin();
        for (j = F2 - 34; j < F2; j++) { RoadSection *s = &g_c.piece[j].halfA; double t = (j - (F2 - 34)) / 14.0; int want; if (t > 1) t = 1; if (!TerrRec(j)) continue;
            want = (int)(0x200 * t + 0x100 * (1 - t)); if (want < 0x100) want = 0x100;
            if (s->laneL < want) LaneSet(j, 0, want); if (s->laneR < want) LaneSet(j, 1, want); BlockSync(j); nl++; }
        TerrEnd(); LOG("sierra5: fork 2's approach %d..%d four lanes (%d pieces)", F2 - 34, F2 - 1, nl); } }
static void SampleRails(int k0, int k1)   /* guard rails on the outside of every turn (user, 2026-11-26: "safety rails that stop cars from crashing into the terrain. dont put them
                                              everywhere but make sure they are on the turns"): a piece of carriageway A curving |curve| >= 20 is a turn - its outside the side whose
                                              edge runs the longer way round; runs of them, 3 pieces more at each end; not where the side has a footpath, buildings from P0 (a street), water, a bridge or
                                              a junction (their own railings / kerbs) */
{   int k, sd, n = 0; unsigned char *on = (unsigned char *)calloc(g_c.n + 1, 1);
    if (!on || !g_ra.ext) { free(on); return; }
    for (k = k0; k < k1 && k + 1 < g_c.n; k++) { float a0[3], a1[3], b0[3], b1[3]; double dl, dr;
        if (abs(g_c.piece[k].halfA.curve) < 20) continue;   /* (the tighter turns only - user: "dont put them everywhere") */
        C3_PointF(&g_c, g_c.frame, k, -800, 0, a0); C3_PointF(&g_c, g_c.frame, k + 1, -800, 0, a1); C3_PointF(&g_c, g_c.frame, k, 800, 0, b0); C3_PointF(&g_c, g_c.frame, k + 1, 800, 0, b1);
        dl = (a1[0] - a0[0]) * (a1[0] - a0[0]) + (a1[2] - a0[2]) * (a1[2] - a0[2]); dr = (b1[0] - b0[0]) * (b1[0] - b0[0]) + (b1[2] - b0[2]) * (b1[2] - b0[2]);
        on[k] = dl > dr ? 1 : 2; }
    for (k = k0; k < k1; k++) if (on[k] && on[k] < 3) { int j, sdk = on[k]; for (j = k - 3; j <= k + 3; j++) if (j >= k0 && j < k1 && !on[j]) on[j] = (unsigned char)(sdk | 4); }   /* (3 more each end) */
    for (k = k0; k < k1; k++) if (on[k]) { const RoadSection *s = &g_c.piece[k].halfA; sd = (on[k] & 3) == 1 ? 0 : 1;
        if (C3_SideWalk(&g_ra, s, k, 0, sd) || C3_SideBld(&g_ra, s, k, 0, sd) || (C3_SideCells(&g_ra, s, k, 0, sd, C3_GWATER) & 3) || (C3_SideCells(&g_ra, s, k, 0, sd, C3_GBRIDGE) & 1)
            || (C3_SideCells(&g_ra, s, k, 0, sd, C3_GSIDEST) | C3_SideCells(&g_ra, s, k, 0, sd, C3_GTLIGHTS) | C3_SideCells(&g_ra, s, k, 0, sd, C3_GSTOP)) || C3_SideKind(&g_ra, s, k, 0, sd) != SEC_PROFILE) continue;
        {   RoadSection *rs = &g_c.piece[k].halfA;   /* (the game's own guard rail: as the GUARD RAIL brush) */
            if (rs->kindArg[0] != 0 && rs->kindArg[0] != 5) continue;
            RailSide(k, 0, sd, 1, 1); BlockSync(k); n++; } }   /* (on the footpath: the verge's middle, paved) */
    {   int nb = 0;   /* (no guard rail where buildings stand on the side, whichever P they start on - houses, cabins: user, 2026-11-29 "where theres houses get rid of the safety
                         rails please. shouldnt have both"; the course's own rails there too) */
        for (k = k0; k < k1 && k < g_c.n; k++) for (sd = 0; sd < 2; sd++) { RoadSection *rs = &g_c.piece[k].halfA;
            if (rs->kindArg[0] == 5 && rs->kindArg[3] & (1 << sd) && C3_SideBld(&g_ra, rs, k, 0, sd)) { RailSide(k, 0, sd, 0, 0); BlockSync(k); nb++; } }
        if (nb) LOG("sample: guard rails taken off %d sides with buildings", nb); }
    free(on); LOG("sample: guard rails on %d pieces' outside", n); }
static void SampleCourse(const char *path)
{   int S, F, D, fl, fs, fe, ok = 0, k, a, b, i; double mind = 1e30;
    if (!g_open) { LOG("sample: no course open"); return; }
    ClearCourse(1); g_noRedraw = 1;
    if (g_ra.ext) memset(g_ra.ext, 0, sizeof(RrcExtra) * g_ra.next);   /* (every extra from scratch - half B's too: a footpath of an older sample was left on B) */
    S = g_c.start; F = g_lvFin[0] > S ? g_lvFin[0] : g_c.n - 1; D = F - S;
    {   /* no junctions (user, 2026-11-23 "remove the junctions please in the test map"): New track takes the cross streets (kind flag 0x20) but left the pieces
           either side of each with flags 8 / 0x10 - True 3D lays the stop line and zebra there (course3d.h C3_Lanes: the "start grid" strips, TEXG 13..15);
           cleared everywhere but the start grid itself (the race's start piece and its neighbours) */
        int nj = 0, keep = 0; char o[400], *w = o; o[0] = 0;
        for (k = 0; k < g_c.n; k++) { RoadSection *s = &g_c.piece[k].halfA; if (!(s->kindFlags & 0x18)) continue;
            if (k >= S - 12 && k <= S + 12) { keep++; if (w - o < 360) w += sprintf(w, " %d:%x", k, s->kindFlags & 0x18); continue; }
            s->kindFlags &= ~0x18; BlockSync(k); nj++; }
        LOG("sample: junction marks cleared on %d pieces, kept %d at the start:%s", nj, keep, o); }
    LOG("sample: start %d level 1 finish %d (%d pieces), course %d", S, F, D, g_c.n);
    if (D < 900) { LOG("sample: level 1 too short"); return; }
#define AT(f) (S + (int)((f) * D))
    /* the road: bends and hills (none over the fork, the bridge or the lake's shore) */
    {   /* the redwood: a winding road over the hills (user, 2026-11-24 "make the redwood more curved and more hilly"; the photo: one bend into the next;
           2026-11-26 "make the course more curvy please and more hilly": 8 bends, 4 hills) */
        int r0 = AT(0.04), r1 = AT(0.20), nb = 8, nh = 4, j, L = (r1 - r0) / nb, Lh = (r1 - r0) / nh;
        for (j = 0; j < nb; j++) SampleBend(r0 + j * L, L, j & 1 ? -25 : 25);
        for (j = 0; j < nh; j++) SampleHill(r0 + j * Lh, Lh, j & 1 ? -45 : 55); }
    SampleBend(AT(0.60), (AT(0.72) - AT(0.60)) / 2, -12); SampleBend(AT(0.60) + (AT(0.72) - AT(0.60)) / 2, AT(0.72) - AT(0.60) - (AT(0.72) - AT(0.60)) / 2, 12);   /* the lake: two bends, level by the water */
    {   /* the logging camp after the lake (the dunes once; user, 2026-11-26 "a logging camp and make the road bendy"): six bends one into the next, three low hills */
        int d0 = AT(0.75), d1 = AT(0.87), j, L = (d1 - d0) / 6, Lh = (d1 - d0) / 3;
        for (j = 0; j < 6; j++) SampleBend(d0 + j * L, L, j & 1 ? -24 : 24);
        for (j = 0; j < 3; j++) SampleHill(d0 + j * Lh, Lh, j == 1 ? -22 : 28); }
    SampleHill(AT(0.90), AT(0.97) - AT(0.90), 35); SampleBend(AT(0.90), AT(0.97) - AT(0.90), 6);   /* the town: up over a hill, a gentle bend (clear of the junction at AT(0.875)) */
    {   /* past level 1's finish, up to level 5's: into the Sierra Nevada (user, 2026-11-26 "as we head towards the level 5 endpoint it should closer and closer to mountain territory"):
           a mountain road - its bends tighter and its crests higher the further it goes */
        int L5 = g_lvFin[4] > F ? g_lvFin[4] : g_c.n - 1, m0 = F + 12, L = 46, j = 0, k2;
        for (k2 = m0; k2 + L < L5 - 10; k2 += L, j++) { double t = (double)(k2 - m0) / (L5 - m0); SampleBend(k2, L, (j & 1 ? -1 : 1) * (12 + 16 * t)); }
        for (k2 = m0, j = 0; k2 + 2 * L < L5 - 10; k2 += 2 * L, j++) { double t = (double)(k2 - m0) / (L5 - m0); SampleHill(k2, 2 * L, (j & 1 ? -1 : 1) * (25 + 45 * t)); }
        LOG("sample: mountain road %d..%d", m0, L5); }
    g_noRedraw = 0; Redraw(); g_noRedraw = 1;
    /* the fork: A straight, B one gentle sweep to the right and back in (flattened - it stays on its side) */
    fl = D / 4 > 600 ? 600 : D / 4; if (fl < 2 * CE_SAME + 30) fl = 2 * CE_SAME + 30;
    for (fs = AT(0.22); fs < AT(0.22) + 60 && !ok; fs++) { fe = fs + fl; ok = PlanForkRange(fs, fe); if (!ok && fs == AT(0.22)) LOG("sample: fork %d..%d: %s", fs, fe, g_status); }
    fs--; fe = fs + fl;
    if (ok) { PlanFlattenAt(fs + fl / 2); LOG("sample: fork %d..%d: %s", fs, fe, g_status); } else LOG("sample: no fork: %s", g_status);
    if (ok) {   /* the left fork (A; B sweeps out to the right) winding over two hills (user, 2026-11-26 "in the course left fork make it curvy and hilly also make it go
                   through a town"): two swings out and back to the same line (each a bend and its opposite: A meets B again where it did), away from B - the side
                   whose swings keep B as far from A as before; then a crest and a dip */
        int m0 = fs + 40, n = (fe - 40) - m0, P = n / 4, j, t, best = -1, *sv = (int *)malloc(sizeof(int) * (n > 0 ? n : 1)); double g0, g[2], mean[2];
        g_noRedraw = 0; Redraw(); g_noRedraw = 1; g0 = SampleForkGap(fs, fe);
        for (j = 0; j < n; j++) sv[j] = g_c.piece[m0 + j].halfA.curve;
        for (t = 0; t < 3 && P > 20; t++) { double C = (t == 2 ? best : t) ? -10 : 10;   /* (both sides tried, then the better one made) */
            for (j = 0; j < n; j++) { RoadSection *s = &g_c.piece[m0 + j].halfA; s->curve = sv[j]; Derive(s, 0xb8); BlockSync(m0 + j); }
            SampleBend(m0, P, C); SampleBend(m0 + P, P, -C); SampleBend(m0 + 2 * P, P, C); SampleBend(m0 + 3 * P, P, -C);
            g_noRedraw = 0; Redraw(); g_noRedraw = 1;
            if (t == 2) break;
            g[t] = SampleForkGap(fs, fe); mean[t] = 0;
            for (j = 0; j < n; j++) { double dx = g_c.frameB[m0 + j].x - g_c.frame[m0 + j].x, dz = g_c.frameB[m0 + j].z - g_c.frame[m0 + j].z; mean[t] += sqrt(dx * dx + dz * dz) / n; }
            LOG("sample: left fork bends %+.0f: B at least %.0f from A (was %.0f), %.0f on average beside the bends", C, g[t], g0, mean[t]);
            if (t == 1) best = (g[1] >= g0 - 50 && (mean[1] > mean[0] || g[0] < g0 - 50)) ? 1 : 0; }
        free(sv);
        for (j = 0; j < 4; j++) SampleHill(m0 + j * P, P, j & 1 ? -35 : 40);
        {   /* the right fork (B): curvy, with a lot of hills (user, 2026-11-26) - six bends, eight crests and dips; undone if B then comes nearer A than 1800 */
            int b0 = fs + 40, bn = (fe - 40) - b0, PB = bn / 6, PH = bn / 8, jj, *sc = (int *)malloc(sizeof(int) * 2 * (bn > 0 ? bn : 1)); double gb;
            if (sc && bn > 120) {
                for (jj = 0; jj < bn; jj++) { sc[2 * jj] = g_c.piece[b0 + jj].halfB.curve; sc[2 * jj + 1] = g_c.piece[b0 + jj].halfB.hill; }
                for (jj = 0; jj < 6; jj++) SampleBendB(b0 + jj * PB, PB, jj & 1 ? -14 : 14);
                for (jj = 0; jj < 8; jj++) SampleHillB(b0 + jj * PH, PH, jj & 1 ? -40 : 48);
                g_noRedraw = 0; Redraw(); g_noRedraw = 1; gb = SampleForkGap(fs, fe);
                if (gb < 1800) { for (jj = 0; jj < bn; jj++) { RoadSection *sb = &g_c.piece[b0 + jj].halfB; sb->curve = sc[2 * jj]; sb->hill = sc[2 * jj + 1]; Derive(sb, 0xbc); BlockSync(b0 + jj); }
                    g_noRedraw = 0; Redraw(); g_noRedraw = 1; LOG("sample: right fork bends undone - B came within %.0f of A", gb); }
                else LOG("sample: right fork curvy and hilly, B at least %.0f from A", gb); }
            free(sc); } }   /* (four short hills: two long ones climbed ~2000 units - the ground's edge showed from the top) */
    {   /* past the join, up to the bridge's pavement (AT(0.55) - 26): two bends over a crest */
        int a0 = (ok ? fe : AT(0.47)) + 8, a1 = AT(0.55) - 30, L = (a1 - a0) / 2;
        if (L > 15) { SampleBend(a0, L, 14); SampleBend(a0 + L, L, -14); SampleHill(a0, 2 * L, 40); LOG("sample: bends %d..%d", a0, a0 + 2 * L); } }
    g_noRedraw = 0; Redraw(); g_noRedraw = 1;
    if (ok) {   /* B against A: the nearest B comes to any of A's pieces (centre lines), past the turn-off and before the join */
        for (b = fs + 30; b < fe - 30; b++) for (a = fs - 50; a < fe + 50; a++) { double dx = g_c.frameB[b].x - g_c.frame[a].x, dz = g_c.frameB[b].z - g_c.frame[a].z, d = sqrt(dx * dx + dz * dz); if (d < mind) mind = d; }
        LOG("sample: B's centre at least %.0f units from A's between %d and %d (B's widest: piece %d %.0f)", mind, fs + 30, fe - 30, fs + fl / 2,
            sqrt((g_c.frameB[fs + fl / 2].x - g_c.frame[fs + fl / 2].x) * (g_c.frameB[fs + fl / 2].x - g_c.frame[fs + fl / 2].x) + (g_c.frameB[fs + fl / 2].z - g_c.frame[fs + fl / 2].z) * (g_c.frameB[fs + fl / 2].z - g_c.frame[fs + fl / 2].z))); }
    /* ground */
    {   /* the redwood road (the photo): needle duff on the verges, the road's edge flush with a white line, a split-rail fence along P0 - on the right, then on the left -
           the giants from P1 out (P0 too where there is no fence); boulders, stumps and stones come with them (course3d.h C3_RedwoodFloor) */
        int r0 = AT(0.04), r1 = AT(0.20), rm = (r0 + r1) / 2;
        SampleCells(2, "REDWOOD", r0, r1 - r0, 0, 0, 1, 4); SampleCells(2, "REDWOOD", r0, r1 - r0, 0, 1, 1, 4);
        SamplePaint(2, "REDWOOD DUFF", r0, r1 - r0, 0, 0, 0); SamplePaint(2, "REDWOOD DUFF", r0, r1 - r0, 0, 1, 0);
        SamplePaint(2, "RAIL FENCE", r0 + 6, rm - r0 - 6, 0, 1, 1); SamplePaint(2, "RAIL FENCE", rm + 10, r1 - rm - 16, 0, 0, 1);
        SamplePaint(1, "FOREST EDGE", r0, r1 - r0, 0, 0, 5); SamplePaint(1, "FOREST EDGE", r0, r1 - r0, 0, 1, 5);
        {   /* a ranger station on the right past the middle (the fence is on the left there): a boardwalk along the verge, duff on P0 and under the station, the giants behind */
            int g0 = (rm + 14) / C3_CABLOT * C3_CABLOT, gn = 2 * C3_CABLOT;
            SampleCells(2, "REDWOOD DUFF", g0, gn, 0, 1, 1, 2);
            g_fpFlat = 1; SamplePaint(4, "BOARDWALK", g0 - 2, gn + 4, 0, 1, 0); g_fpFlat = 0;
            SamplePaint(3, "RANGER STATION", g0, C3_CABLOT, 0, 1, 2); SamplePaint(3, "WOODSHED", g0 + C3_CABLOT, C3_CABLOT, 0, 1, 2);
            LOG("sample: ranger station %d..%d", g0, g0 + gn); } }
    if (ok) { int q = fl / 4, sd;   /* the left fork (A): the red hedge, a settlement in the forest, the dark green hedge (user, 2026-11-26: a town there - "more types of houses/buildings
                                         ... suitable for sierra nevada red wood / forest ... maybe cabins? ... footpaths that are suitable for that. and replace them for the test map"): a dirt trail
                                         on the verges (flush), needle duff on P0 and under the cabins (P1), the redwoods behind them; the CABINS mix from P1, both sides */
        SampleCells(2, "SHRUB", fs, q, 0, 0, 1, 4); SampleCells(2, "GREEN SHRUB", fs + 3 * q, fl - 3 * q, 0, 0, 1, 4);
        for (sd = 0; sd < 2; sd++) { SampleCells(2, "REDWOOD DUFF", fs + q, 2 * q, 0, sd, 1, 2); SampleCells(2, "REDWOOD", fs + q, 2 * q, 0, sd, 3, 4); }
        g_fpFlat = 1; SamplePaint(4, "TRAIL", fs + q, 2 * q, 0, 0, 0); SamplePaint(4, "TRAIL", fs + q, 2 * q, 0, 1, 0); g_fpFlat = 0;
        SamplePaint(1, "GRAVEL EDGE", fs + q, 2 * q, 0, 0, 5); SamplePaint(1, "GRAVEL EDGE", fs + q, 2 * q, 0, 1, 5);   /* (the road crumbling into gravel at the trail: user note 2026-11-26) */
        SamplePaint(3, "CABINS", fs + q, 2 * q, 0, 0, 2); SamplePaint(3, "CABINS", fs + q, 2 * q, 0, 1, 2);
        LOG("sample: left fork cabins %d..%d", fs + q, fs + 3 * q);
        {   int sd, b0 = fs + q, bn = 2 * q;   /* the right fork (B): a little city (user, 2026-11-26 "put the fork b with some city" - and no sand anywhere on this map): pavement on
                                                     both sides, the City's buildings from P1 on its outer side (the inner one faces A), firs before and after */
            for (sd = 0; sd < 2; sd++) { SampleCells(2, "FOREST", fs, q, 1, sd, 1, 4); SampleCells(2, "FOREST", b0 + bn, fl - q - bn, 1, sd, 1, 4); SampleCells(2, "CONCRETE", b0, bn, 1, sd, 0, 1); }
            SampleCells(2, "FOREST", b0, bn, 1, 0, 2, 4); SamplePaint(3, "mix", b0, bn, 1, 1, 2);
            LOG("sample: right fork town %d..%d", b0, b0 + bn); } }   /* (B's outer side) */
    k = AT(0.55); i = 40;   /* the bridge: a gorge with a river in it (hole cells: water at the default depth), railings on both verges */
    SampleCells(2, "CLIFF HOLE", k, i, 0, 0, 1, 4); SampleCells(2, "CLIFF HOLE", k, i, 0, 1, 1, 4);
    SamplePaint(2, "BRIDGE", k - 2, i + 4, 0, 0, 0); SamplePaint(2, "BRIDGE", k - 2, i + 4, 0, 1, 0);
    SamplePaint(2, "CONCRETE", k - 26, 24, 0, 0, 0); SamplePaint(2, "CONCRETE", k - 26, 24, 0, 1, 0); SamplePaint(2, "CONCRETE", k + i + 2, 24, 0, 0, 0); SamplePaint(2, "CONCRETE", k + i + 2, 24, 0, 1, 0);   /* (pavement up to the bridge and on from it) */
    LOG("sample: bridge %d..%d", k - 2, k + i + 1);
    SampleCells(2, "WATER", AT(0.62), AT(0.72) - AT(0.62), 0, 1, 1, 4); { int l0 = AT(0.62), l1 = AT(0.72), lt = (l1 - l0) / 3;   /* (a lakeside path: gravel, a boardwalk along the middle third, the road's edge into gravel; the railing on the water's edge
                                                                  comes by itself - course3d.h C3_LakeRail; user, 2026-11-26 "the foot path next to the lake ... abit more outdoorsy") */
        g_fpFlat = 1; SamplePaint(4, "GRAVEL", l0, l1 - l0, 0, 1, 0); SamplePaint(4, "BOARDWALK", l0 + lt, lt, 0, 1, 0); g_fpFlat = 0; SamplePaint(1, "GRAVEL EDGE", l0, l1 - l0, 0, 1, 5); } SampleCells(2, "FOREST", AT(0.62), AT(0.72) - AT(0.62), 0, 0, 1, 4);   /* the lake (right) */
    {   /* the logging camp (the dunes' place - user, 2026-11-26: "a logging camp ... logs tied up in piles"): the yard's mud on the verges, P0 and P1, the firs behind; the LOGGING CAMP mix
           (log decks, a sawmill, bunkhouses, woodsheds) from P1, both sides; the road's edge into gravel */
        int c0 = AT(0.75), c1 = AT(0.87), sd;
        for (sd = 0; sd < 2; sd++) { SampleCells(2, "LOG YARD", c0, c1 - c0, 0, sd, 0, 2); SampleCells(2, "FOREST", c0, c1 - c0, 0, sd, 3, 4); SamplePaint(1, "GRAVEL EDGE", c0, c1 - c0, 0, sd, 5); }
        SamplePaint(3, "LOGGING CAMP", c0, c1 - c0, 0, 0, 2); SamplePaint(3, "LOGGING CAMP", c0, c1 - c0, 0, 1, 2);
        LOG("sample: logging camp %d..%d", c0, c1); }
    {   int L5 = g_lvFin[4] > F ? g_lvFin[4] : g_c.n - 1; SampleMountains(F + 6, g_lvFin[1], g_lvFin[2], g_lvFin[3], L5, S + (L5 - S) / 2); }   /* (the mountain: levels 2 .. 5) */
    SampleCells(2, "CONCRETE", AT(0.89), AT(0.98) - AT(0.89), 0, 0, 0, 1); SampleCells(2, "CONCRETE", AT(0.89), AT(0.98) - AT(0.89), 0, 1, 0, 1);   /* a small town: concrete pavement on the verge and P0, */
    SamplePaint(3, "mix", AT(0.89), AT(0.98) - AT(0.89), 0, 0, 2); SamplePaint(3, "mix", AT(0.89), AT(0.98) - AT(0.89), 0, 1, 2);   /* the buildings from P1 */
    {   /* the way into town: a T junction (the Junction collection) - a side street on the right, traffic lights before it on both verges, a stop sign after it, kerb returns */
        int jk = AT(0.875);
        SampleCells(2, "CONCRETE", jk - 14, 30, 0, 0, 0, 1); SampleCells(2, "CONCRETE", jk - 14, 30, 0, 1, 0, 1);
        SamplePaint(0, "JUNCTION", jk, 2, 0, 0, 6); SampleCells(2, "SIDE STREET", jk, 2, 0, 1, 0, 4);
        SamplePaint(2, "TRAFFIC LIGHTS", jk - 2, 1, 0, 0, 0); SamplePaint(2, "TRAFFIC LIGHTS", jk - 2, 1, 0, 1, 0); SamplePaint(2, "TRAFFIC LIGHTS", jk + 3, 1, 0, 0, 0);
        SamplePaint(2, "STOP SIGN", jk + 5, 1, 0, 1, 0);
        LOG("sample: junction %d..%d", jk, jk + 1); }
    LOG("sample: redwood %d..%d, fork %d..%d, bridge %d, lake %d..%d, logging camp %d..%d, town %d..%d", AT(0.04), AT(0.20), fs, fe, k, AT(0.62), AT(0.72), AT(0.75), AT(0.87), AT(0.89), AT(0.98));
#undef AT
    g_noRedraw = 0; Redraw();
    {   double hmin = 1e30, hmax = -1e30; for (k = 0; k <= g_c.n; k++) { if (g_c.frame[k].y < hmin) hmin = g_c.frame[k].y; if (g_c.frame[k].y > hmax) hmax = g_c.frame[k].y; } LOG("sample: heights %.0f .. %.0f", hmin, hmax); }
    {   int L5 = g_lvFin[4] > F ? g_lvFin[4] : g_c.n - 1; SampleEdges(S, L5); SampleRails(S, L5); SampleVergeGravel(S, L5); SampleRamp(S, L5, 20, 3); SampleRedwoodStart(S - 30, S + (int)(0.04 * D) + 2); }
    g_optTraffic = 50; g_optHorizon = 2; g_optCars = 1 << 1;   /* (Sierra's peaks on the horizon; no taxis - The City's variant 1: user, 2026-11-26) */   /* (half the usual traffic - user, 2026-11-26 "reduce the amount of cars please in this map") */
    {   int L5 = g_lvFin[4] > S ? g_lvFin[4] : g_c.n - 1; g_optSnow0 = S + (L5 - S) / 2 + 1; g_optSnow1 = g_lvFin[3] > S ? g_lvFin[3] + 280 + 1 : L5 - 60 + 1; }   /* (the Sierra Nevada: snow from half way to level 5's finish, heavy by it - user, 2026-11-26) */
    LOG("sample: traffic %d %%, snow starts at %d, full at %d (of %d)", g_optTraffic, g_optSnow0 - 1, g_optSnow1 - 1, g_c.n);
    if (path) LOG("sample: saved as %s: %d", path, SaveRrcTo(path)); }

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{   WNDCLASSA wc; MSG msg; int i, argc = __argc; char **argv = __argv; LVCOLUMNA col; INITCOMMONCONTROLSEX ic; int x;
    (void)prev; (void)cmd; g_c3GroundSymbols = 1;   /* (the junctions' pictures carry their symbol: the blocks' thumbnails - ground_art.h) */
    Defaults();
    for (i = 1; i + 1 < argc; i++) {
        if (!_stricmp(argv[i], "-data")) { GetFullPathNameA(argv[++i], MAX_PATH, g_dataDir, NULL); }
        else if (!_stricmp(argv[i], "-game")) { GetFullPathNameA(argv[++i], MAX_PATH, g_gameExe, NULL); }
        else if (!_stricmp(argv[i], "-track")) g_track = atoi(argv[++i]);
        else if (!_stricmp(argv[i], "-level")) g_level = atoi(argv[++i]);
        else if (!_stricmp(argv[i], "-pick")) g_pickArg = argv[++i];
        else if (!_stricmp(argv[i], "-gamerenderer")) g_startViewer = atoi(argv[++i]);
        else if (!_stricmp(argv[i], "-piece")) g_startPiece = atoi(argv[++i]);
        else if (!_stricmp(argv[i], "-select") && i + 2 < argc) { g_testSel[0] = atoi(argv[++i]); g_testSel[1] = atoi(argv[++i]); }
        else if (!_stricmp(argv[i], "-testsave")) g_testSave = 1;
        else if (!_stricmp(argv[i], "-testterrain") && i + 2 < argc) { g_testTerr[0] = atoi(argv[++i]); g_testTerr[1] = atoi(argv[++i]); }
        else if (!_stricmp(argv[i], "-testbend") && i + 3 < argc) { g_testBend[0] = atoi(argv[++i]); g_testBend[1] = atoi(argv[++i]); g_testBend[2] = atoi(argv[++i]); }
        else if (!_stricmp(argv[i], "-testpaint") && i + 3 < argc) { g_testPaint[0] = atoi(argv[++i]); g_testPaint[1] = atoi(argv[++i]); g_testPaint[2] = atoi(argv[++i]); if (i + 1 < argc && argv[i + 1][0] != '-') g_testPaint[3] = atoi(argv[++i]); }
        else if (!_stricmp(argv[i], "-testclick") && i + 2 < argc) { g_testClick[0] = atoi(argv[++i]); g_testClick[1] = atoi(argv[++i]); } }
    if (g_startViewer < 0) g_startViewer = !getenv("CE_NOFOCUS");   /* (True 3D on unless asked not to: the automation hooks start no game) */
    if (g_track < 1 || g_track > 5) g_track = 1; if (g_level < 1 || g_level > 5) g_level = 1;
    SetCurrentDirectoryA(g_dataDir);
    { char lp[MAX_PATH]; sprintf(lp, "%s\\courseedit.log", g_dataDir); g_log = fopen(lp, "w"); }
    SetUnhandledExceptionFilter(Crashed);
    ic.dwSize = sizeof ic; ic.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES; InitCommonControlsEx(&ic);
    g_font = CreateFontA(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    memset(&wc, 0, sizeof wc); wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpfnWndProc = MainProc; wc.lpszClassName = "CEMain"; wc.hIcon = LoadIcon(NULL, IDI_APPLICATION); RegisterClassA(&wc);
    wc.lpfnWndProc = PanelProc; wc.lpszClassName = "CEPanel"; wc.hbrBackground = NULL; wc.style = CS_DBLCLKS; RegisterClassA(&wc); wc.style = 0;
    wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "CEView"; RegisterClassA(&wc);
    wc.lpfnWndProc = PickProc; wc.lpszClassName = "CEPick"; wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); RegisterClassA(&wc);
    g_main = CreateWindowA("CEMain", "Open Rash Course Editor", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1700, 1000, NULL, NULL, inst, NULL);
    x = 6;
    g_cbTrack = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, x, 6, 190, 300, g_main, (HMENU)ID_TRACK, inst, NULL); x += 196;
    g_cbLevel = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, x, 6, 90, 300, g_main, (HMENU)ID_LEVEL, inst, NULL); x += 96;
    { static const char *const tn[5] = { "1  The City", "2  Sierra Nevada", "3  The Peninsula", "4  Napa Valley", "5  Pacific Coast Highway" }; char t[16];
      for (i = 0; i < 5; i++) { SendMessageA(g_cbTrack, CB_ADDSTRING, 0, (LPARAM)tn[i]); sprintf(t, "Drive L%d", i + 1); SendMessageA(g_cbLevel, CB_ADDSTRING, 0, (LPARAM)t); }   /* (the level Test drive / the game renderer race: the course is the same) */
      SendMessageA(g_cbTrack, CB_SETCURSEL, g_track - 1, 0); SendMessageA(g_cbLevel, CB_SETCURSEL, g_level - 1, 0);
      SendMessageA(g_cbTrack, WM_SETFONT, (WPARAM)g_font, 0); SendMessageA(g_cbLevel, WM_SETFONT, (WPARAM)g_font, 0); }
    Button("Open", ID_OPEN, x, 60); x += 64; Button("Save  Ctrl+S", ID_SAVE, x, 96); x += 100; Button("Undo", ID_UNDO, x, 56); x += 60; Button("Redo", ID_REDO, x, 56); x += 64;
    Button("Copy piece", ID_COPY, x, 84); x += 88;   /* (no Paste onto chosen / Revert chosen / Revert course: the user's note 2026-11-18 - Ctrl+V still pastes) */
    g_half2 = CreateWindowA("BUTTON", "Edit split road B", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, x, 7, 136, 24, g_main, (HMENU)ID_HALF, inst, NULL); SendMessageA(g_half2, WM_SETFONT, (WPARAM)g_font, 0); x += 144;
    Button("Test drive  F5", ID_DRIVE, x, 116); x += 120;
    Button("AI drive  Shift+F5", ID_AIDRIVE, x, 136); x += 144;   /* (user, 2026-11-18: "two test drive modes please - player and ai") */
    g_hitChk = CreateWindowA("BUTTON", "Hitboxes", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, x, 7, 84, 24, g_main, (HMENU)ID_HITBOX, inst, NULL); SendMessageA(g_hitChk, WM_SETFONT, (WPARAM)g_font, 0); x += 90;   /* (the drives show the solid
                                                                     things' hitboxes, see-through - TestDriveFrom RR_SHOWOBST; user 2026-12-16) */
    Button("Reload game  F6", ID_REGEN, x, 124); x += 132;
    g_errLbl = CreateWindowA("STATIC", "Errors", WS_CHILD | WS_VISIBLE | SS_RIGHT, x, 10, 74, 20, g_main, NULL, inst, NULL); SendMessageA(g_errLbl, WM_SETFONT, (WPARAM)g_font, 0); x += 80;   /* (the Errors box: CourseErrors) */
    g_errBox = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST, x, 6, 360, 420, g_main, (HMENU)ID_ERRORS, inst, NULL); SendMessageA(g_errBox, WM_SETFONT, (WPARAM)g_font, 0);
    SendMessageA(g_errBox, CB_SETDROPPEDWIDTH, 640, 0);
    {   HWND l = CreateWindowA("STATIC", "Templates:", WS_CHILD | SS_RIGHT, 6, 42, 78, 20, g_main, NULL, inst, NULL); SendMessageA(l, WM_SETFONT, (WPARAM)g_font, 0);   /* the second row (its templates / Part / Paint hidden: the user's notes 2026-11-18 - their keys still work) */
        g_cbTpl = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL | CBS_SORT, 90, 38, 240, 300, g_main, (HMENU)ID_TPL, inst, NULL); SendMessageA(g_cbTpl, WM_SETFONT, (WPARAM)g_font, 0);
        {   HWND b; b = CreateWindowA("BUTTON", "Save chosen as template", WS_CHILD | BS_PUSHBUTTON, 338, 37, 176, 26, g_main, (HMENU)ID_TSAVE, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);
            b = CreateWindowA("BUTTON", "Paste template  Ctrl+T", WS_CHILD | BS_PUSHBUTTON, 518, 37, 170, 26, g_main, (HMENU)ID_TPASTE, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);
            b = CreateWindowA("BUTTON", "Delete template", WS_CHILD | BS_PUSHBUTTON, 692, 37, 120, 26, g_main, (HMENU)ID_TDEL, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);
            b = CreateWindowA("STATIC", "Part:", WS_CHILD | SS_RIGHT, 820, 42, 40, 20, g_main, NULL, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);   /* what Paste / templates carry */
            g_cbPart = CreateWindowA("COMBOBOX", "", WS_CHILD | CBS_DROPDOWNLIST, 866, 38, 170, 200, g_main, (HMENU)ID_PART, inst, NULL); SendMessageA(g_cbPart, WM_SETFONT, (WPARAM)g_font, 0);
            SendMessageA(g_cbPart, CB_ADDSTRING, 0, (LPARAM)"Whole piece"); SendMessageA(g_cbPart, CB_ADDSTRING, 0, (LPARAM)"Left side"); SendMessageA(g_cbPart, CB_ADDSTRING, 0, (LPARAM)"Right side"); SendMessageA(g_cbPart, CB_ADDSTRING, 0, (LPARAM)"Both sides");
            SendMessageA(g_cbPart, CB_SETCURSEL, 0, 0);
            b = CreateWindowA("BUTTON", "Paint...", WS_CHILD | BS_PUSHBUTTON, 1046, 37, 80, 26, g_main, (HMENU)ID_PAINT, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);   /* the floating Paint toolbar */
            b = CreateWindowA("BUTTON", "Clear course", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 6, 37, 100, 26, g_main, (HMENU)ID_CLEAR, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);   /* (the user, 2026-11-18) */
            b = CreateWindowA("BUTTON", "New track", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 112, 37, 100, 26, g_main, (HMENU)ID_NEWTRACK, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);   /* (the user, 2026-11-18) */
            b = CreateWindowA("BUTTON", "Big plan  F7", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 218, 37, 100, 26, g_main, (HMENU)ID_BIGPLAN, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);
            b = CreateWindowA("BUTTON", "Templates...", WS_CHILD | BS_PUSHBUTTON, 1234, 37, 96, 26, g_main, (HMENU)ID_TPICS, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);   /* the templates' pictures */
            g_marksChk = CreateWindowA("BUTTON", "Show fields", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 420, 39, 100, 24, g_main, (HMENU)ID_MARKS, inst, NULL); SendMessageA(g_marksChk, WM_SETFONT, (WPARAM)g_font, 0);
            SendMessageA(g_marksChk, BM_SETCHECK, BST_CHECKED, 0);
            b = CreateWindowA("BUTTON", "Terrain...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 324, 37, 86, 26, g_main, (HMENU)ID_TERRAIN, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);
            b = CreateWindowA("BUTTON", "Map settings...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 528, 37, 116, 26, g_main, (HMENU)ID_MAPSET, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0); } }   /* (MapSetShow) */   /* the floating Terrain toolbar */
    {   HWND b = CreateWindowA("BUTTON", "Start race from this segment", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 660, 37, 220, 26, g_main, (HMENU)ID_SEGGO, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0);
        g_segEdit = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER, 886, 38, 70, 24, g_main, NULL, inst, NULL); SendMessageA(g_segEdit, WM_SETFONT, (WPARAM)g_font, 0); }
    g_statusw = CreateWindowA(STATUSCLASSNAMEA, "", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, g_main, (HMENU)ID_STATUS, inst, NULL); SendMessageA(g_statusw, WM_SETFONT, (WPARAM)g_font, 0);
    g_list = CreateWindowA(WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_OWNERDATA | LVS_SHOWSELALWAYS, 0, 0, 10, 10, g_main, (HMENU)ID_LIST, inst, NULL);
    ListView_SetExtendedListViewStyle(g_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER); SendMessageA(g_list, WM_SETFONT, (WPARAM)g_font, 0);
    { static const char *const h[6] = { "Piece", "Kind", "Curve", "Hill", "Lanes", "Width" }; static const int cw[6] = { 66, 90, 46, 46, 50, 50 };
      for (i = 0; i < 6; i++) { memset(&col, 0, sizeof col); col.mask = LVCF_TEXT | LVCF_WIDTH; col.pszText = (char *)h[i]; col.cx = cw[i]; ListView_InsertColumn(g_list, i, &col); } }
    {   WNDCLASSA pc; memset(&pc, 0, sizeof pc); pc.hInstance = inst; pc.hCursor = LoadCursor(NULL, IDC_ARROW); pc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); pc.lpfnWndProc = PartWinProc; pc.lpszClassName = "CEPartWin"; RegisterClassA(&pc);
        g_partWin = CreateWindowExA(WS_EX_TOOLWINDOW, "CEPartWin", "Edit Part - the chosen pieces' fields  (double-click: picker, Enter: type)", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME, 0, 0, 500, 760, g_main, NULL, inst, NULL); }
    g_props = CreateWindowA(WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, 0, 0, 10, 10, g_partWin, (HMENU)ID_PROPS, inst, NULL);
    g_partBtn = CreateWindowA("BUTTON", "Edit Part...", WS_CHILD | BS_PUSHBUTTON, 0, 0, 10, 10, g_main, (HMENU)ID_EDITPART, inst, NULL); SendMessageA(g_partBtn, WM_SETFONT, (WPARAM)g_font, 0);
    g_gridChk = CreateWindowA("BUTTON", "Show grid", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 0, 0, 10, 10, g_main, (HMENU)ID_GRID, inst, NULL); SendMessageA(g_gridChk, WM_SETFONT, (WPARAM)g_font, 0);
    SendMessageA(g_gridChk, BM_SETCHECK, BST_CHECKED, 0);
    g_vtxChk = CreateWindowA("BUTTON", "Show vertex points", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 0, 0, 10, 10, g_main, (HMENU)ID_VTXCHK, inst, NULL); SendMessageA(g_vtxChk, WM_SETFONT, (WPARAM)g_font, 0);
    SendMessageA(g_vtxChk, BM_SETCHECK, BST_CHECKED, 0);
    g_textChk = CreateWindowA("BUTTON", "Show labels", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 0, 0, 10, 10, g_main, (HMENU)ID_TEXTCHK, inst, NULL); SendMessageA(g_textChk, WM_SETFONT, (WPARAM)g_font, 0);
    SendMessageA(g_textChk, BM_SETCHECK, BST_CHECKED, 0);
    g_fpRaiseChk = CreateWindowA("BUTTON", "Raised", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 0, 0, 10, 10, g_main, (HMENU)ID_FPRAISE, inst, NULL); SendMessageA(g_fpRaiseChk, WM_SETFONT, (WPARAM)g_font, 0);
    SendMessageA(g_fpRaiseChk, BM_SETCHECK, BST_CHECKED, 0);
    {   static const char *const fl[6] = { "Ground", "Road", "Buildings", "Verge", "Curbs", "Walls" }; int i;
        for (i = 0; i < 6; i++) { g_blkLab[i] = CreateWindowA("STATIC", fl[i], WS_CHILD | WS_VISIBLE | SS_CENTER, 0, 0, 10, 10, g_main, NULL, inst, NULL); SendMessageA(g_blkLab[i], WM_SETFONT, (WPARAM)g_font, 0); } }
    {   static const char *const hn[3] = { "Raise", "Lower", "Level" }; static const int st[5] = { 25, 50, 100, 200, 400 }; int i; char t[16]; WNDCLASSA wc; RECT vr;   /* (the Heights toolbar) */
        memset(&wc, 0, sizeof wc); wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = HBarProc; wc.lpszClassName = "CEHeightBar"; RegisterClassA(&wc);
        g_hBar = CreateWindowExA(WS_EX_TOOLWINDOW, "CEHeightBar", "Heights", WS_POPUP | WS_CAPTION, 0, 0, 404, 66, g_main, NULL, inst, NULL);
        g_wBar = CreateWindowExA(WS_EX_TOOLWINDOW, "CEHeightBar", "Widths", WS_POPUP | WS_CAPTION, 0, 0, 560, 104, g_main, NULL, inst, NULL);   /* (the same window procedure: buttons to the main window) */
        g_wBtn = CreateWindowA("BUTTON", "Drag edges", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_PUSHLIKE, 4, 4, 100, 28, g_wBar, (HMENU)ID_WDRAG, inst, NULL); SendMessageA(g_wBtn, WM_SETFONT, (WPARAM)g_font, 0);
        {   HWND t = CreateWindowA("STATIC", "road edge: lanes; verge, P0..P2: widths - or type them, Apply: the chosen pieces", WS_CHILD | WS_VISIBLE, 112, 10, 440, 20, g_wBar, NULL, inst, NULL); SendMessageA(t, WM_SETFONT, (WPARAM)g_font, 0); }
        {   static const char *const lb[5] = { "Lanes", "Verge", "P0", "P1", "P2" }; static const int lw[5] = { 40, 40, 22, 22, 22 }, ew[5] = { 34, 50, 50, 50, 50 }; int xx = 82, q; HWND b;   /* (the numbers' row) */
            g_wSideCb = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 4, 40, 74, 200, g_wBar, (HMENU)ID_WSIDE, inst, NULL); SendMessageA(g_wSideCb, WM_SETFONT, (WPARAM)g_font, 0);
            SendMessageA(g_wSideCb, CB_ADDSTRING, 0, (LPARAM)"Left"); SendMessageA(g_wSideCb, CB_ADDSTRING, 0, (LPARAM)"Right"); SendMessageA(g_wSideCb, CB_ADDSTRING, 0, (LPARAM)"Both"); SendMessageA(g_wSideCb, CB_SETCURSEL, 1, 0);
            for (q = 0; q < 5; q++) { HWND l = CreateWindowA("STATIC", lb[q], WS_CHILD | WS_VISIBLE | SS_RIGHT, xx, 44, lw[q], 20, g_wBar, NULL, inst, NULL); SendMessageA(l, WM_SETFONT, (WPARAM)g_font, 0); xx += lw[q] + 3;
                g_wEd[q] = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, xx, 41, ew[q], 24, g_wBar, (HMENU)(INT_PTR)(ID_WF0 + q), inst, NULL); SendMessageA(g_wEd[q], WM_SETFONT, (WPARAM)g_font, 0); xx += ew[q] + 5; }
            b = CreateWindowA("BUTTON", "Apply", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, xx + 2, 40, 60, 26, g_wBar, (HMENU)ID_WAPPLY, inst, NULL); SendMessageA(b, WM_SETFONT, (WPARAM)g_font, 0); }
        for (i = 0; i < 3; i++) { g_hBtn[i] = CreateWindowA("BUTTON", hn[i], WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_PUSHLIKE, 4 + i * 70, 4, 66, 28, g_hBar, (HMENU)(INT_PTR)(ID_HRAISE + i), inst, NULL);
            SendMessageA(g_hBtn[i], WM_SETFONT, (WPARAM)g_font, 0); }
        g_hFlat = CreateWindowA("BUTTON", "Flatten", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_PUSHLIKE, 214, 4, 70, 28, g_hBar, (HMENU)ID_HFLAT, inst, NULL); SendMessageA(g_hFlat, WM_SETFONT, (WPARAM)g_font, 0);
        g_hStepCb = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST, 292, 6, 100, 200, g_hBar, (HMENU)ID_HSTEP, inst, NULL); SendMessageA(g_hStepCb, WM_SETFONT, (WPARAM)g_font, 0);
        for (i = 0; i < 5; i++) { sprintf(t, "step %d", st[i]); SendMessageA(g_hStepCb, CB_ADDSTRING, 0, (LPARAM)t); } SendMessageA(g_hStepCb, CB_SETCURSEL, 0, 0);
        g_hBtn[3] = CreateWindowA("BUTTON", "Heights...", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_PUSHLIKE, 0, 0, 10, 10, g_main, (HMENU)ID_HBAR, inst, NULL); SendMessageA(g_hBtn[3], WM_SETFONT, (WPARAM)g_font, 0);
        g_noteBtn = CreateWindowA("BUTTON", "Note", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, g_main, (HMENU)ID_HNOTE, inst, NULL); SendMessageA(g_noteBtn, WM_SETFONT, (WPARAM)g_font, 0);
        (void)vr; }
    g_stopBtn = CreateWindowA("BUTTON", "Stop painting  (Esc)", WS_CHILD | WS_VISIBLE | WS_DISABLED, 0, 0, 10, 10, g_main, (HMENU)ID_STOPPAINT, inst, NULL); SendMessageA(g_stopBtn, WM_SETFONT, (WPARAM)g_font, 0);
    {   int i; for (i = 0; i < 6; i++) {   /* (one column each) */
        g_blk[i] = CreateWindowA(WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS | LVS_AUTOARRANGE, 0, 0, 10, 10, g_main, (HMENU)(INT_PTR)(ID_BLOCKS), inst, NULL);
        ListView_SetExtendedListViewStyle(g_blk[i], LVS_EX_DOUBLEBUFFER); ListView_SetIconSpacing(g_blk[i], 92, PAL_TS + 30); SendMessageA(g_blk[i], WM_SETFONT, (WPARAM)g_font, 0); }
        g_blocks = g_blk[0]; }
    g_blkHint = CreateWindowA("STATIC", "Click a block (or drag it onto the 3D view), then click / drag the grid. Right-click a cell: its pictures. Esc: stop. Red corner: does not blend. Bricks: stands up as a wall on P3 (past P2). Bottom left: grows by itself on P0..P2 - trees, grass tufts, dry scrub and rocks. Top left, yellow disc with a cross: the Junction collection (JUNCTION, SIDE STREET, KERB RETURN, TRAFFIC LIGHTS, STOP SIGN).", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, g_main, NULL, inst, NULL); SendMessageA(g_blkHint, WM_SETFONT, (WPARAM)g_font, 0);
    ListView_SetExtendedListViewStyle(g_props, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER); SendMessageA(g_props, WM_SETFONT, (WPARAM)g_font, 0);
    { static const char *const h[4] = { "Field", "Value", "Original", "What it is" }; static const int cw[4] = { 130, 84, 64, 600 };
      for (i = 0; i < 4; i++) { memset(&col, 0, sizeof col); col.mask = LVCF_TEXT | LVCF_WIDTH; col.pszText = (char *)h[i]; col.cx = cw[i]; ListView_InsertColumn(g_props, i, &col); } }
    g_edit = CreateWindowA("EDIT", "", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL, 0, 0, 10, 10, g_props, (HMENU)ID_EDIT, inst, NULL); SendMessageA(g_edit, WM_SETFONT, (WPARAM)g_font, 0);
    g_editOld = (WNDPROC)SetWindowLongPtrA(g_edit, GWLP_WNDPROC, (LONG_PTR)EditProc);
    g_plan = CreateWindowA("CEPanel", "", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, g_main, NULL, inst, NULL);
    g_prof = CreateWindowA("CEPanel", "", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, g_main, NULL, inst, NULL);
    g_view = CreateWindowA("CEView", "", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, g_main, NULL, inst, NULL);
    g_noFocus = getenv("CE_NOFOCUS") && getenv("CE_NOFOCUS")[0] == '1';
    if (g_noFocus) SetWindowPos(g_main, HWND_BOTTOM, -4000, -3000, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);   /* (tests: off the screen, under every window) */
    Layout(); ShowWindow(g_main, g_noFocus ? SW_SHOWNOACTIVATE : show); if (g_noFocus) SetWindowPos(g_main, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); UpdateWindow(g_main);
    if (SDL_Init(SDL_INIT_VIDEO)) {   /* the 3D view: an SDL window round our child window, the Direct3D 11 renderer, the True 3D renderer on its device */
        SDL_PropertiesID pr = SDL_CreateProperties(); ID3D11Device *dev;
        SDL_SetPointerProperty(pr, SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER, g_view);
        g_sw = SDL_CreateWindowWithProperties(pr); SDL_DestroyProperties(pr);
        if (g_sw) g_ren = SDL_CreateRenderer(g_sw, "direct3d11");
        if (g_ren && (dev = (ID3D11Device *)SDL_GetPointerProperty(SDL_GetRendererProperties(g_ren), SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, NULL)) != NULL) g_r3ok = R3_Init(&g_r, dev);
        if (!g_r3ok) Status("No 3D view: %s %s", SDL_GetError(), g_r.err); }
    PaintBarCreate(); TerrBarCreate();
    Status("Data %s   game %s", g_dataDir, g_gameExe);
    OpenCourse(g_track, g_level); Redraw(); SelectPiece(g_startPiece >= 0 ? g_startPiece : g_focus, 0); TplList("");
    if (g_testSel[0] >= 0) { SelectPiece(g_testSel[0], 0); SelectPiece(g_testSel[1], 1); }
    if (g_startViewer) ViewerStart();   /* (True 3D straight away - the only 3D view; -gamerenderer 0 / the automation hooks (CE_NOFOCUS): none) */
    if (g_testBend[0] > 0 && getenv("CE_TESTMOVES")) { RECT rc; PlanXf t; int i, n0 = g_c.n, st, k[2];   /* (tests) two moves waiting - the point and the next one - each by dx, dz, applied */
        PlanBigToggle(); GetClientRect(g_planBig, &rc); g_pZoom = 3; g_pFit = 0; g_pCx = g_c.frame[g_testBend[0]].x; g_pCz = g_c.frame[g_testBend[0]].z; PlanView(rc, &t);
        st = PlanStep(&t); k[0] = g_testBend[0] / st * st; k[1] = k[0] + st; g_mv = (PlanMove *)malloc(sizeof(PlanMove) * 2); g_mvN = g_c.n;
        for (i = 0; i < 2; i++) { PlanMove *m = &g_mv[i]; m->k = k[i]; m->half = 0; PlanNeighbours(&t, k[i], k[i], &m->kp, &m->kn, 0);
            m->tx = g_c.frame[k[i]].x + g_testBend[1]; m->tz = g_c.frame[k[i]].z + g_testBend[2]; g_nmv = i + 1; }
        g_pvSel = k[1]; PlanMovesApply();
        LOG("test moves: points %d, %d (%d..%d, %d..%d) moved %d,%d: %+d pieces, the second point now piece %d, off by %.0f; %s", k[0], k[1], g_mv[0].kp, g_mv[0].kn, g_mv[1].kp, g_mv[1].kn,
            g_testBend[1], g_testBend[2], g_c.n - n0, g_pvSel, g_pvSel >= 0 ? sqrt((g_c.frame[g_pvSel].x - g_mv[1].tx) * (g_c.frame[g_pvSel].x - g_mv[1].tx) + (g_c.frame[g_pvSel].z - g_mv[1].tz) * (g_c.frame[g_pvSel].z - g_mv[1].tz)) : -1.0, g_status); }
    if (getenv("CE_TESTH")) { int tool = 5, k = 0, side = 0, cell = 1, cnt = 1, i; char o[400], *w = o;   /* (tests) "<5 raise / 6 lower / 7 level> <piece> <side> <cell> <pieces>": one stroke along them */
        if (sscanf(getenv("CE_TESTH"), "%d %d %d %d %d", &tool, &k, &side, &cell, &cnt) == 5) { int pt = cell >= 4 ? 2 : cell - 1;
            for (i = 0; i < cnt && k + i < g_c.n; i++) w += sprintf(w, "%d ", g_c.piece[k + i].halfA.profile[(pt * 2 + side) * 2 + 1]);
            BlockSet(tool); TerrBegin(); for (i = 0; i < cnt && k + i < g_c.n; i++) { if (tool == 9) FlattenAt(k + i, side, cell); else { HeightAt(k + i, side + 1, cell); HeightAt(k + i, side + 1, cell); } } TerrEnd(); w += sprintf(w, "->");   /* (cell: its vertex, HeightAt) */
            for (i = 0; i < cnt && k + i < g_c.n; i++) w += sprintf(w, " %d", g_c.piece[k + i].halfA.profile[(pt * 2 + side) * 2 + 1]);
            LOG("test height: tool %d pieces %d..%d side %d cell %d: %s; %s", tool, k, k + cnt - 1, side, cell, o, g_status); BlockSet(0); } }
    if (getenv("CE_TESTPLANNEW")) { SendMessageA(g_main, WM_COMMAND, ID_NEWTRACK, 0); LOG("test new: %s", g_status); }   /* (tests: the drag on a New track - CE_TESTNEW comes later) */
    if (getenv("CE_TESTPLANEXT")) { const char *gp = getenv("CE_TESTPLANEXT"); double fw, sd;   /* (tests) "<ahead> <right>;...": Shift+clicks that far from the road's end (world units, along / across its heading) */
        while (gp && sscanf(gp, "%lf %lf", &fw, &sd) == 2) { int e = g_pEnd >= 0 ? PlanBuildEnd() : g_c.start; double h = g_c.frame[e > 0 ? e - 1 : 0].heading;
            PlanExtend(g_c.frame[e].x + sin(h) * fw + cos(h) * sd, g_c.frame[e].z + cos(h) * fw - sin(h) * sd); LOG("test plan extend %.0f %.0f: end %d; %s", fw, sd, g_pEnd, g_status);
            gp = strchr(gp, ';'); if (gp) gp++; } }
    if (getenv("CE_TESTBLOCKRUNS") && g_pcur0) { int i, a = 0; for (i = 1; i <= g_n0 && a < g_n0; i++) if (i == g_n0 || g_pcur0[i][0] != g_pcur0[a][0]) { LOG("test block run: originals %d..%d (%d) word %08x", a, i - 1, i - a, g_pcur0[a][0]); a = i; } }   /* (tests: the course data's blocks?) */
    if (getenv("CE_TESTPLANFIN")) { int lv = 0, k = 0; if (sscanf(getenv("CE_TESTPLANFIN"), "%d %d", &lv, &k) == 2) { PlanFinishAt(lv, k); LOG("test plan finish: %s; finishes %d %d %d %d %d start %d", g_status, g_lvFin[0], g_lvFin[1], g_lvFin[2], g_lvFin[3], g_lvFin[4], g_c.start); } }
    if (getenv("CE_TESTPLANSTART")) { int k = atoi(getenv("CE_TESTPLANSTART")); PlanStartAt(k); LOG("test plan start: %s; n %d end %d finishes %d %d %d %d %d", g_status, g_c.n, g_pEnd, g_lvFin[0], g_lvFin[1], g_lvFin[2], g_lvFin[3], g_lvFin[4]); }
    if (getenv("CE_TESTPLANLOCK")) { int a = -1, b = -1; sscanf(getenv("CE_TESTPLANLOCK"), "%d %d", &a, &b); if (a >= 0) PlanLockToggle(a); if (b >= 0) PlanLockToggle(b); LOG("test plan lock: %d %d; %s", g_lock[0], g_lock[1], g_status); }   /* (tests) "<a> [<b>]": locked */
    if (getenv("CE_TESTPLANCONFORM")) { const char *gp = getenv("CE_TESTPLANCONFORM"); int k; double rt, fw, lx[2] = { 0, 0 }, lz[2] = { 0, 0 }, lh[2] = { 0, 0 }, b0x = 0, b0z = 0, e0x = 0, e0z = 0; int li, last = g_lock[1] >= 0 ? (g_lock[0] > g_lock[1] ? g_lock[0] : g_lock[1]) + 60 : (g_lock[0] >= 0 ? g_lock[0] + 200 : 0);
        for (li = 0; li < 2; li++) if (g_lock[li] >= 0) { lx[li] = g_c.frame[g_lock[li]].x; lz[li] = g_c.frame[g_lock[li]].z; lh[li] = g_c.frame[g_lock[li]].heading; }
        if (g_lock[0] >= 0) { int f = PlanLockBefore(100000) >= 0 ? (g_lock[0] < g_lock[1] || g_lock[1] < 0 ? g_lock[0] : g_lock[1]) : 0; b0x = g_c.frame[f > 2 ? f - 2 : 0].x; b0z = g_c.frame[f > 2 ? f - 2 : 0].z; }
        e0x = g_c.frame[last].x; e0z = g_c.frame[last].z;   /* (tests) "<piece> <right> <ahead>;...": point k right-dragged that far (world units, across / along its heading) */
        while (gp && sscanf(gp, "%d %lf %lf", &k, &rt, &fw) == 3) { RECT rc; PlanXf t; double h, tx, tz, h0; int i, mx = 0;
            GetClientRect(g_plan, &rc); PlanView(rc, &t);
            if (k > 2 && k < g_c.n) { h = g_c.frame[k].heading; h0 = h; tx = g_c.frame[k].x + cos(h) * rt + sin(h) * fw; tz = g_c.frame[k].z - sin(h) * rt + cos(h) * fw;
                g_pvSel = k; PlanConformDrag(&t, k, tx, tz); LOG("test plan conform %d (%+.0f, %+.0f): ok %d from piece %d (%d pieces), off %.1f", k, rt, fw, g_cfOk, g_cfA, g_cfN, g_cfErr);
                if (getenv("CE_TESTPLANHOLD")) { PlanInv(); break; }   /* (held: shown as while dragging - for a screenshot) */
                PlanConformApply();
                for (i = 0; i < g_c.n; i++) { int c = g_c.piece[i].halfA.curve; if (c < 0) c = -c; if (c > mx) mx = c; }
                LOG("test plan conform applied: piece %d at %.0f %.0f (aimed %.0f %.0f), heading %.5f (was %.5f), sharpest curve %d; %s", k, g_c.frame[k].x, g_c.frame[k].z, tx, tz, g_c.frame[k].heading, h0, mx, g_status); }
            gp = strchr(gp, ';'); if (gp) gp++; }
        for (li = 0; li < 2; li++) if (g_lock[li] >= 0) LOG("test plan lock %d after: moved %.2f, heading %.6f -> %.6f", g_lock[li], hypot(g_c.frame[g_lock[li]].x - lx[li], g_c.frame[g_lock[li]].z - lz[li]), lh[li], g_c.frame[g_lock[li]].heading);
        if (g_lock[0] >= 0) { int f = g_lock[1] >= 0 && g_lock[1] < g_lock[0] ? g_lock[1] : g_lock[0]; LOG("test plan lock: before the first lock moved %.2f, piece %d (past the locks) moved %.2f", hypot(g_c.frame[f > 2 ? f - 2 : 0].x - b0x, g_c.frame[f > 2 ? f - 2 : 0].z - b0z), last, hypot(g_c.frame[last].x - e0x, g_c.frame[last].z - e0z)); } }
    if (getenv("CE_TESTPLANAT")) { int kz = 0; float z = 1; sscanf(getenv("CE_TESTPLANAT"), "%d %f", &kz, &z); if (kz >= 0 && kz < g_c.n) { g_pZoom = z; g_pFit = 0; g_pCx = g_c.frame[kz].x; g_pCz = g_c.frame[kz].z; PlanInv(); } }   /* (tests: "<piece> <zoom>": the plan there) */
    if (getenv("CE_TESTRESHAPE")) { if (getenv("CE_TESTFLATTEN")) PlanFlattenAt(atoi(getenv("CE_TESTRESHAPE"))); else PlanReshapeAt(atoi(getenv("CE_TESTRESHAPE"))); LOG("test reshape: %s", g_status); if (getenv("CE_TESTSAVEAS")) LOG("test reshape: saved as %s: %d", getenv("CE_TESTSAVEAS"), SaveRrcTo(getenv("CE_TESTSAVEAS"))); if (getenv("CE_TESTRESHAPEK")) { int kk = 0, hb = 0; sscanf(getenv("CE_TESTRESHAPEK"), "%d %d", &kk, &hb); PlanChoose(kk, hb); } }   /* (CE_TESTRESHAPEK "<piece> <half>": the view there after)   /* (tests: Shape the fork again at that piece) */
    if (getenv("CE_TESTFORKLANES")) { FILE *fl = fopen(getenv("CE_TESTFORKLANES"), "w"); int ks, k;   /* (tests: every split's lanes / edges, A and B, round the fork and the join) */
        if (fl) { fprintf(fl, "split,k,lay,A:lanesL,lanesR,laneL,laneR,edgeL,edgeR,laneEdgeL,laneEdgeR,outerL,outerR,kind,arg0,arg3,half | B:same\n");
            for (ks = 1; ks < g_c.n; ks++) if (g_c.piece[ks].layout == 2 && g_c.piece[ks - 1].layout != 2) { int kj; for (kj = ks; kj < g_c.n && g_c.piece[kj].layout == 2; kj++) ;
                for (k = ks - 3; k <= kj + 3 && k < g_c.n; k++) { const RoadPiece *pc = &g_c.piece[k]; int hh;
                    if (k > ks + 30 && k < kj - 6) continue;
                    fprintf(fl, "%d,%d,%d", ks, k, pc->layout);
                    for (hh = 0; hh < 2; hh++) { const RoadSection *x = hh ? &pc->halfB : &pc->halfA;
                        fprintf(fl, "%s%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", hh ? " | " : ",", x->lanesL, x->lanesR, x->laneL, x->laneR, x->edgeL, x->edgeR, x->laneEdgeL, x->laneEdgeR, x->outerL, x->outerR, x->kind, x->kindArg[0], x->kindArg[3], x->half); }
                    fprintf(fl, "\n"); } }
            fclose(fl); LOG("test fork lanes: %s", getenv("CE_TESTFORKLANES")); } }
    if (getenv("CE_TESTLANEEASE")) { int ks = 0, n = 0, d; Undo *u; sscanf(getenv("CE_TESTLANEEASE"), "%d %d", &ks, &n);   /* (tests / a course mended) "<piece> <pieces>": PlanLanesEase */
        u = UndoBeginWhole(); d = PlanLanesEase(ks, n); UndoEnd(u); g_dirty = 1; LOG("test lane ease %d: %d pieces", ks, d);
        if (getenv("CE_TESTSAVEAS")) LOG("test lane ease: saved as %s: %d", getenv("CE_TESTSAVEAS"), SaveRrcTo(getenv("CE_TESTSAVEAS"))); }
    if (getenv("CE_TESTLANEDUMP")) { int a = 0, b = -1, k; char fn[MAX_PATH] = ""; FILE *fl;   /* (tests) "<a> <b> <file>": pieces a..b's lanes, A and B */
        if (sscanf(getenv("CE_TESTLANEDUMP"), "%d %d %259s", &a, &b, fn) == 3 && (fl = fopen(fn, "w")) != NULL) { fprintf(fl, "k,lay,A:off,laneL,laneR,edgeL,edgeR,sh0,sh1 | B:same\n");
            for (k = a < 0 ? 0 : a; k <= b && k < g_c.n; k++) { const RoadPiece *pc = &g_c.piece[k]; int hh; fprintf(fl, "%d,%d", k, pc->layout);
                for (hh = 0; hh < 2; hh++) { const RoadSection *x = hh ? &pc->halfB : &pc->halfA; fprintf(fl, "%s%d,%d,%d,%d,%d,%d,%d", hh ? " | " : ",", x->offset, x->laneL, x->laneR, x->edgeL, x->edgeR, x->shoulderW[0], x->shoulderW[1]); }
                fprintf(fl, " | kind %d outerL %d L0..2 x %d %d %d\n", pc->halfA.kind, pc->halfA.outerL, pc->halfA.profile[0], pc->halfA.profile[4], pc->halfA.profile[8]); }   /* (and the left terrain points) */
            fclose(fl); } }
    if (getenv("CE_TESTFORKLOG") && g_c.frameB) { FILE *fl = fopen(getenv("CE_TESTFORKLOG"), "w"); int k, ks;   /* (tests: every split's real shape, as True 3D builds it - k, A's piece beside, B's side offset off A, nearest A, heading B - A in degrees, curves, B ended) */
        if (fl) { fprintf(fl, "split,k,j,pa,off,near,dh,ca,cb,dead,len\n");
            for (ks = 0; ks < g_c.n; ) { int kj; if (g_c.piece[ks].layout != 2) { ks++; continue; }
                for (kj = ks; kj < g_c.n && g_c.piece[kj].layout == 2; kj++) ;
                for (k = ks; k <= kj && k < g_c.n; k++) { const C3Frame *B = &g_c.frameB[k]; int pa = g_c.pairA ? g_c.pairA[k] : k, q; const C3Frame *A = &g_c.frame[pa]; double off = (B->x - A->x) * cos(A->heading) - (B->z - A->z) * sin(A->heading), nr = 1e30, dh = B->heading - A->heading;
                    for (q = pa - 60; q <= pa + 60; q++) if (q >= 0 && q <= g_c.n) { double dx = B->x - g_c.frame[q].x, dz = B->z - g_c.frame[q].z, d = sqrt(dx * dx + dz * dz); if (d < nr) nr = d; }
                    while (dh > 3.14159265358979) dh -= 6.28318530717959; while (dh < -3.14159265358979) dh += 6.28318530717959;
                    fprintf(fl, "%d,%d,%d,%d,%.0f,%.0f,%.2f,%d,%d,%d,%d\n", ks, k, k - ks, pa, off, nr, dh * 57.2957795, g_c.piece[k].halfA.curve, g_c.piece[k].halfB.curve, g_c.bdead ? g_c.bdead[k] : 0, kj - ks); }
                ks = kj; }
            fclose(fl); LOG("test fork log: %s", getenv("CE_TESTFORKLOG")); } }
    if (getenv("CE_TESTFORK")) { int k = 0, kj = 0, ok, i, nb = 0; sscanf(getenv("CE_TESTFORK"), "%d %d", &k, &kj); PlanForkFrom(k); ok = PlanForkRange(g_forkFrom, kj);   /* (tests) "<from> <join>": Fork from here, Join here */
        for (i = 0; i < g_c.n; i++) nb += PlanNewFork(i);
        LOG("test fork at %d: %d, %d pieces forked; %s", k, ok, nb, g_status);
        if (getenv("CE_TESTSAVEAS")) LOG("test fork: saved as %s: %d", getenv("CE_TESTSAVEAS"), SaveRrcTo(getenv("CE_TESTSAVEAS"))); }
    if (getenv("CE_TESTPLANSRC")) { int i; char o[600], *w = o; for (i = 44; i < 100 && i < g_c.n && w - o < 560; i++) w += sprintf(w, " %d:%d", i, g_src[i]); LOG("test plan src:%s", o); }   /* (tests) */
    if (getenv("CE_TESTPLANDRAG")) { int kk = 0, dxp = 0, dyp = 0;   /* (tests) "<piece> <dx> <dy>": the big plan open, the plan point nearest that piece dragged dx, dy pixels (and held: its reach dots) */
        const char *gp = getenv("CE_TESTPLANDRAG"); int first = 1;   /* (several: ";" between - each applied before the next when CE_TESTPLANAPPLY) */
        while (gp && sscanf(gp, "%d %d %d", &kk, &dxp, &dyp) == 3) { RECT rc; PlanXf t; int j, vh, v = -1, px = 0, py = 0;
            gp = strchr(gp, ';'); if (gp) gp++;
            if (getenv("CE_TESTPLANZOOM") && abs(kk) < g_c.n) { int kz = abs(kk); g_pZoom = atof(getenv("CE_TESTPLANZOOM")); g_pFit = 0; g_pCx = g_c.frame[kz].x; g_pCz = g_c.frame[kz].z; }   /* (tests: zoomed in there) */
            if (first) PlanBigToggle(); first = 0; GetClientRect(g_planBig, &rc); PlanView(rc, &t);
            {   int onB = kk < 0 && g_c.frameB; const C3Frame *FF = onB ? g_c.frameB : g_c.frame; if (kk < 0) kk = -kk;   /* (a negative piece: carriageway B's point there) */
                for (j = 0; j < 400 && v < 0; j++) { int q = kk + (j & 1 ? -(j / 2) : j / 2); if (q < 1 || q >= g_c.n || (onB && !PlanOnB(q))) continue; px = (int)PX2(&t, FF[q].x); py = (int)PZ2(&t, FF[q].z); v = PlanVertAt(&t, px, py, &vh); if (onB && v >= 0 && !vh) v = -1; } }
            if (v >= 0) { PlanMouse(g_planBig, WM_LBUTTONDOWN, 0, MAKELPARAM(px, py)); PlanMouse(g_planBig, WM_MOUSEMOVE, 0, MAKELPARAM(px + dxp, py + dyp)); ReleaseCapture(); }
            LOG("test plandrag: point %d at %d,%d dragged by %d,%d (%.0f units) - mode %d, %d move(s), moved %.0f units, %s", v, px, py, dxp, dyp, dxp / t.sc, g_pmMode, g_nmv,
                g_nmv ? sqrt((g_mv[0].tx - g_c.frame[g_mv[0].k].x) * (g_mv[0].tx - g_c.frame[g_mv[0].k].x) + (g_mv[0].tz - g_c.frame[g_mv[0].k].z) * (g_mv[0].tz - g_c.frame[g_mv[0].k].z)) : 0.0, g_nmv && PlanMoveBadAt(g_mv[0].k, g_mv[0].half) ? "too sharp" : "fits");
            if (getenv("CE_TESTPLANAPPLY") && (gp || !getenv("CE_TESTPLANHOLD"))) { int nf = 0, q2; g_pmMode = 0; PlanMovesApply(); for (q2 = 0; q2 < g_c.n; q2++) nf += PlanNewFork(q2);
                LOG("test plandrag apply: %s - %d forked pieces", g_status, nf); } } }   /* (tests: then Enter - CE_TESTPLANHOLD: the last one held) */
    if (getenv("CE_TESTLC")) { int sd, ka, kb, c0, c1, k, c, v; char o[400], *w = o;   /* (tests) "<side> <first piece> <last piece> <first cell> <last cell>": a Level stroke
                                                                                      pressed on the first cell, dragged over the rest - every vertex's height logged */
        if (sscanf(getenv("CE_TESTLC"), "%d %d %d %d %d", &sd, &ka, &kb, &c0, &c1) == 5) {
            g_bpaint = 7; TerrBegin(); for (k = ka; k <= kb; k++) for (c = c0; c <= c1; c++) LevelCell(k, sd, c); TerrEnd(); g_bpaint = 0;
            for (k = ka; k <= kb + 1 && w - o < 340; k++) { w += sprintf(w, "%d:", k); for (v = 0; v <= 4; v++) w += sprintf(w, " %.0f", VtxOk(k, sd, v) ? VtxGet(k, sd, v) : -1.0); w += sprintf(w, " |"); }
            LOG("test lc: height %.0f; %s", g_lcH, o); } }
    if (getenv("CE_TESTLV")) { int k0, v0, k1, v1, sd; char o[300], *w = o; int k, v;   /* (tests) "<piece> <vertex> <piece> <vertex> <side>": Level from one to the other (vertex -1 the road's edge) */
        if (sscanf(getenv("CE_TESTLV"), "%d %d %d %d %d", &k0, &v0, &k1, &v1, &sd) == 5) { int ka = k0 < k1 ? k0 : k1, kb = k0 < k1 ? k1 : k0, va = v0 < v1 ? v0 : v1, vb = v0 < v1 ? v1 : v0;
            for (k = ka; k <= kb; k++) { for (v = va; v <= vb; v++) w += sprintf(w, "%.0f ", VtxGet(k, sd, v)); w += sprintf(w, "| "); }
            g_bpaint = 7; TerrBegin(); g_lvlOn = 1; g_lvK0 = k0; g_lvV0 = v0; g_lvK1 = k1; g_lvV1 = v1; g_lvSide = sd; TerrEnd(); g_bpaint = 0; w += sprintf(w, "-> ");
            for (k = ka; k <= kb; k++) { for (v = va; v <= vb; v++) w += sprintf(w, "%.0f ", VtxGet(k, sd, v)); w += sprintf(w, "| "); }
            LOG("test level: %s; %s", o, g_status); } }
    if (getenv("CE_TESTCLEAR")) { SendMessageA(g_main, WM_COMMAND, ID_CLEAR, 0); LOG("test clear: %s", g_status); }   /* (tests: Clear course) */
    if (getenv("CE_TESTWD")) { int k = 0, sd = 0, v = 1, n = 1, i; double du = 0;   /* (tests) "<piece> <side> <vertex 1..4> <units out> [pieces]": that edge moved (Widths) */
        if (sscanf(getenv("CE_TESTWD"), "%d %d %d %lf %d", &k, &sd, &v, &du, &n) >= 4 && v < 0) { BlockSet(10); TerrBegin();   /* (vertex -1: lanes, du / 250 of them) */
            if (LaneBegin(k, k + n - 1, sd)) LaneDrag((int)floor(du / 250.0 + 0.5));
            LOG("test wd: lanes pieces %d..%d side %d -> %d / 256 (piece %d: %d)", k, k + n - 1, sd, sd ? g_c.piece[k].halfA.laneR : g_c.piece[k].halfA.laneL, k - 2, sd ? g_c.piece[k - 2].halfA.laneR : g_c.piece[k - 2].halfA.laneL);
            TerrEnd(); BlockSet(0); }
        else if (sscanf(getenv("CE_TESTWD"), "%d %d %d %lf %d", &k, &sd, &v, &du, &n) >= 4) { BlockSet(10); TerrBegin();
            for (i = 0; i < n && k + i < g_c.n; i++) { double o = VtxOut(k + i, sd, v); if (TerrRec(k + i)) { VtxOutSet(k + i, sd, v, o + du); BlockSync(k + i); } LOG("test wd: piece %d %.0f -> %.0f", k + i, o, VtxOut(k + i, sd, v)); }
            g_dirty = 1; Redraw(); TerrEnd(); BlockSet(0); } }
    if (getenv("CE_TESTNEW")) { SendMessageA(g_main, WM_COMMAND, ID_NEWTRACK, 0); LOG("test new: %s", g_status); }   /* (tests: New track) */
    if (getenv("CE_SAMPLE")) SampleCourse(getenv("CE_SAMPLE"));   /* (the sample course, saved there) */
    if (getenv("CE_ROWDUMP") && g_open) { int k0 = 0, k1 = 0, k, i, sd; sscanf(getenv("CE_ROWDUMP"), "%d %d", &k0, &k1);   /* (tests: the game's cross-section of pieces k0 .. k1, half A: u / h of its 15 points, each side's gutter / walk / cell 0) */
        for (k = k0; k <= k1 && k < g_c.n; k++) { C3Row r; char b[700], *w = b; C3_SectionAt(&g_ra, &g_c.piece[k].halfA, k, 0, 0, &r);
            w += sprintf(w, "row %d:", k); for (i = 0; i < C3_NP; i++) w += sprintf(w, " %.0f/%.0f", r.u[i], r.h[i]);
            for (sd = 0; sd < 2; sd++) w += sprintf(w, " | %c gut %02x walk %d c0 %x", sd ? 'R' : 'L', g_ra.ext[k].gutter[0][sd], g_ra.ext[k].walk[0][sd], g_ra.ext[k].cell[0][sd][0]);
            LOG("%s", b); } LOG("rowdump done"); }
    if (getenv("CE_SPRDUMP") && g_open) { int k0 = 0, k1 = 0, k, i, hh, ax, ay, t; sscanf(getenv("CE_SPRDUMP"), "%d %d", &k0, &k1);   /* (tests: pieces k0 .. k1's sprites and object rows by picture name) */
        for (k = k0; k <= k1 && k < g_c.n; k++) for (hh = 0; hh < (g_c.piece[k].layout == 2 ? 2 : 1); hh++) { const RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
            for (i = 0; i < s->spriteN && i < 2; i++) { t = RX_NarrTex(&g_ra, k, hh, s->sprite[i].code, 4, 1, &ax, &ay); LOG("sprdump %d%c sprite %s code %02x x %d", k, hh ? 'B' : 'A', t >= 0 && t < g_ra.ntex ? g_ra.tex[t].name : "?", s->sprite[i].code, s->sprite[i].x); }
            if (s->rowN && (s->rowCode & 0x3f) != 0x3f) { char b[200], *w = b; t = RX_NarrTex(&g_ra, k, hh, s->rowCode, 0, 0, &ax, &ay); w += sprintf(w, "sprdump %d%c row %s code %02x n %d x", k, hh ? 'B' : 'A', t >= 0 && t < g_ra.ntex ? g_ra.tex[t].name : "?", s->rowCode, s->rowN); for (i = 0; i < s->rowN && i < 8; i++) w += sprintf(w, " %d", s->rowX[i]); LOG("%s", b); } }
        LOG("sprdump done"); }
    if (getenv("CE_PENCITY") && g_open && g_ra.ext) { int S = g_c.start, C0 = S + (g_lvFin[0] - S) / 5, k, sd, n = 0;   /* (Peninsula, the user's note 2026-11-29: "bring the shops and buildings
                                                       closer ... for only the start part before it hits the suburbs" - the city's buildings from P0, the verge's edge: the pavement the verge alone; saved there) */
        for (k = S - 40 > 0 ? S - 40 : 0; k < C0 && k < g_ra.next; k++) for (sd = 0; sd < 2; sd++) if (g_ra.ext[k].bld[0][sd] >= 1 && g_ra.ext[k].bld[0][sd] <= 3 && C3_CabCode(&g_ra, k, 0, sd) < 0) { g_ra.ext[k].bld[0][sd] = 4; BlockSync(k); n++; }
        g_dirty = 1; Redraw(); LOG("pencity: %d city sides' buildings from P0 (pieces %d..%d)", n, S - 40, C0); LOG("pencity: saved as %s: %d", getenv("CE_PENCITY"), SaveRrcTo(getenv("CE_PENCITY"))); }
    if (getenv("CE_PROPDUMP") && g_open) { int k0 = 0, k1 = 0, k, hh, i; sscanf(getenv("CE_PROPDUMP"), "%d %d", &k0, &k1);   /* (tests: "<from> <to>": each half's edges, its object row and its sprites) */
        for (k = k0; k <= k1 && k < g_c.n; k++) for (hh = 0; hh < (g_c.piece[k].layout == 2 ? 2 : 1); hh++) { const RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; char b[600], *w = b;
            w += sprintf(w, "prop %d%c lay %d n %x %x lane %d %d edge %d %d outer %d %d off %d | row %d:", k, hh ? 'B' : 'A', g_c.piece[k].layout, s->laneL, s->laneR, s->laneEdgeL, s->laneEdgeR, s->edgeL, s->edgeR, s->outerL, s->outerR, s->offset, s->rowN);
            for (i = 0; i < s->rowN && i < 8; i++) w += sprintf(w, " %d", s->rowX[i]);
            {   int t, ax, ay; if (s->rowN && (t = RX_NarrTex(&g_ra, k, hh, s->rowCode, 0, 0, &ax, &ay)) >= 0) w += sprintf(w, " [%.12s code %x]", g_ra.tex[t].name, s->rowCode); }
            w += sprintf(w, " | spr %d:", s->spriteN); for (i = 0; i < s->spriteN && i < 2; i++) { int t, ax, ay; w += sprintf(w, " %d", s->sprite[i].x);
                if ((t = RX_NarrTex(&g_ra, k, hh, s->sprite[i].code, 4, 1, &ax, &ay)) >= 0) w += sprintf(w, " [%.12s code %x]", g_ra.tex[t].name, s->sprite[i].code); }
            LOG("%s", b); } LOG("propdump done"); }
    if (getenv("CE_FORKPROPS") && g_open) { int k0 = 0, k1 = 0, k, hh, i, j, n = 0, nd = 0; char out[400] = ""; sscanf(getenv("CE_FORKPROPS"), "%d %d %399s", &k0, &k1, out);   /* (City fork, user
                                                       2026-12-02 "on the fork b all the props are on the road now, they need to back on the side walk": B's object rows were A's, its lamp posts and
                                                       trees on B's road or out between the roads; A's and the join's had some on the road too - each such object back on its own side's footpath, as
                                                       far from the kerb as it stood from the kerb it was made for (-250 / 250 after the fork, -500 / 750 before it), none where a footpath is too thin) */
        for (k = k0; k <= k1 && k < g_c.n; k++) for (hh = 0; hh < (g_c.piece[k].layout == 2 ? 2 : 1); hh++) { RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA; int t, ax, ay, lay2 = g_c.piece[k].layout == 2;
            if (!s->rowN || (s->rowCode & 0x3f) == 0x3f) continue;
            if ((t = RX_NarrTex(&g_ra, k, hh, s->rowCode, 0, 0, &ax, &ay)) >= 0 && C3_PatchKind(&g_ra, t)) continue;   /* (road patches belong on the road) */
            for (i = 0; i < s->rowN && i < 8; i++) { int x = s->rowX[i], side, d, walk;
                int onL = x <= s->edgeL && x >= s->outerL - 10, onR = x >= s->edgeR && x <= s->outerR + 10;
                if (onL || onR || !((x > s->edgeL && x < s->edgeR) || (lay2 && hh == 1 && x < s->outerL) || (lay2 && hh == 0 && x > s->outerR))) continue;
                side = x > 0; d = side ? (x > 750 ? x - 750 : x - 250) : (x < -500 ? -500 - x : -250 - x); walk = side ? s->outerR - s->edgeR : s->edgeL - s->outerL;
                if (walk < 60) { for (j = i; j + 1 < s->rowN && j + 1 < 8; j++) { s->rowX[j] = s->rowX[j + 1]; s->rowH[j] = s->rowH[j + 1]; } s->rowN--; i--; nd++; continue; }
                if (d < 30) d = 30; if (d > walk - 30) d = walk / 2;
                s->rowX[i] = side ? s->edgeR + d : s->edgeL - d; n++; }
            if (!lay2) g_c.piece[k].halfB = g_c.piece[k].halfA; }
        g_dirty = 1; Redraw(); LOG("forkprops: %d objects moved onto a footpath, %d dropped (pieces %d..%d)", n, nd, k0, k1);
        if (out[0]) LOG("forkprops: saved as %s: %d", out, SaveRrcTo(out)); }
    if (getenv("CE_ROWDROP") && g_open) { int k = -1, hh = 0, ax, ay, t; char out[400] = ""; RoadSection *s;   /* "<piece> <half 0 A / 1 B> <path>": that piece's object row taken out, saved there
                                                       (user note 2026-12-17 City 2986 B, the yellow chevron barrels CONTNBY2 on B's footpath - CE_FORKPROPS had moved them off the road: "Why is this here? remove it please") */
        sscanf(getenv("CE_ROWDROP"), "%d %d %399s", &k, &hh, out);
        if (k >= 0 && k < g_c.n && (hh == 0 || g_c.piece[k].layout == 2)) { s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
            t = s->rowN && (s->rowCode & 0x3f) != 0x3f ? RX_NarrTex(&g_ra, k, hh, s->rowCode, 0, 0, &ax, &ay) : -1;
            LOG("rowdrop: piece %d%c row %s n %d code %02x taken out", k, hh ? 'B' : 'A', t >= 0 && t < g_ra.ntex ? g_ra.tex[t].name : "-", s->rowN, s->rowCode);
            s->rowN = 0; if (g_c.piece[k].layout != 2) g_c.piece[k].halfB = g_c.piece[k].halfA;
            g_dirty = 1; Redraw(); if (out[0]) LOG("rowdrop: saved as %s: %d", out, SaveRrcTo(out)); } }
    if (getenv("CE_LANEHOLD") && g_open) {   /* "<k0> <k1> [path]" (user note 2026-12-03 Sierra 2844: "just keep the lane count consistent on this turn plesae it seems to go down and
                                                then immediately go back up"): pieces k0 .. k1 the lanes of piece k0 - 1 on both sides (LaneSet: the terrain points, walls, sprites and rows moved
                                                with the edges) - the dip taken out, the road narrowing once, after it */
        int k0 = 0, k1 = -1, k, n = 0; char path[MAX_PATH] = ""; sscanf(getenv("CE_LANEHOLD"), "%d %d %259[^\n]", &k0, &k1, path);
        if (k0 > 0 && k1 >= k0 && k1 < g_c.n) { int L = g_c.piece[k0 - 1].halfA.laneL, R = g_c.piece[k0 - 1].halfA.laneR; int sh = g_half; g_half = 0; TerrBegin();
            for (k = k0; k <= k1; k++) { RoadSection *q = &g_c.piece[k].halfA; if (g_c.piece[k].layout == 2) continue; TerrRec(k);
                {   /* (the counts were already 2 a side - the lane lines' edges pinched in: worked out from the counts again, as LaneSetMin, all beyond each edge moved by as much) */
                    int o[2], sd, i; o[0] = q->laneEdgeL; o[1] = q->laneEdgeR; q->laneL = L; q->laneR = R; Derive(q, 0x30);
                    for (sd = 0; sd < 2; sd++) { int dE = (sd ? q->laneEdgeR : q->laneEdgeL) - o[sd]; if (!dE) continue;
                        if (q->kind == SEC_PROFILE) for (i = 0; i < 3; i++) q->profile[(i * 2 + sd) * 2] += dE;
                        if (q->kind >= SEC_WALL1 && q->kind <= SEC_WALL_SPLIT) { q->wall[sd * 3] += dE; q->wall[sd * 3 + 1] += dE; }
                        for (i = 0; i < q->spriteN && i < 2; i++) if ((q->sprite[i].x > 0) == (sd != 0)) q->sprite[i].x += dE;
                        for (i = 0; i < q->rowN && i < 8; i++) if ((q->rowX[i] > 0) == (sd != 0)) q->rowX[i] += dE; }
                    g_c.piece[k].halfB = g_c.piece[k].halfA; }
                BlockSync(k); n++; }
            TerrEnd(); g_half = sh; }
        g_dirty = 1; Redraw(); LOG("lanehold: %d pieces %d..%d given piece %d's lanes: saved as %s: %d", n, k0, k1, k0 - 1, path, path[0] ? SaveRrcTo(path) : -1); }
    if (getenv("CE_FORKSHARP") && g_open) {   /* "<piece in the fork> <C> <P> [path]" (user note 2026-12-02 City 2980: "Can you shorten this one please dramatically?" - the long thin divider where
                                                 B leaves A): B swung out over the first P pieces past the turn-off (a bend and its opposite, SampleBendB) and back over the last P before the join, so the
                                                 roads part at once and the sliver of footpath between them is short; logged: B's distance from A piece by piece over the first 16 */
        int at = -1, P = 8, a, b, k; double C = 0; char path[MAX_PATH] = ""; sscanf(getenv("CE_FORKSHARP"), "%d %lf %d %259[^\n]", &at, &C, &P, path);
        if (at >= 0 && at < g_c.n && g_c.piece[at].layout == 2) {
            for (a = at; a > 0 && g_c.piece[a - 1].layout == 2; a--) ; for (b = at; b + 1 < g_c.n && g_c.piece[b + 1].layout == 2; b++) ;
            if (C != 0) { g_noRedraw = 1; SampleBendB(a, P, C); SampleBendB(b - P + 1, P, -C); g_noRedraw = 0; PlanForkFields(); }
            C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame;
            for (k = a; k < a + 16; k++) { const C3Frame *fa = &g_c.frame[k], *fb = &g_c.frameB[k]; LOG("forksharp %d: B right of A %.0f", k, (fb->x - fa->x) * cos(fa->heading) - (fb->z - fa->z) * sin(fa->heading)); }
            for (k = b - 15; k <= b + 1; k++) { const C3Frame *fa = &g_c.frame[k], *fb = &g_c.frameB[k]; LOG("forksharp %d: B right of A %.0f", k, (fb->x - fa->x) * cos(fa->heading) - (fb->z - fa->z) * sin(fa->heading)); }
            g_dirty = 1; Redraw(); LOG("forksharp: fork %d..%d, swings %+.0f over %d: saved as %s: %d", a, b, C, P, path, path[0] ? SaveRrcTo(path) : -1); }
        else LOG("forksharp: no fork at %d", at); }
    if (getenv("CE_TURNREST") && g_open) {   /* "<k0> <P> <degrees> <path>": the rest of the course from k0 on turned by that much, the turn spread over P pieces (a Hann window
                                                on A's curves; split pieces' B the same) - user note 2026-12-09 on Pacific Highway: "Can you make the start and finish go in the same direction
                                                please instaed of folding on itself ... make it just continue on in the angle ive highlighted in yellow" */
        int k0 = 0, P = 0, j, n = 0; double deg = 0, tot, acc = 0, sumw = 0; char out[512] = ""; sscanf(getenv("CE_TURNREST"), "%d %d %lf %511[^\n]", &k0, &P, &deg, out);
        tot = deg / 57.29577951 * g_c.L;
        for (j = 0; j < P; j++) sumw += 0.5 - 0.5 * cos(6.28318530718 * (j + 0.5) / P);
        for (j = 0; j < P && k0 + j < g_c.n && sumw > 0; j++) { RoadPiece *p = &g_c.piece[k0 + j]; double want = tot * (0.5 - 0.5 * cos(6.28318530718 * (j + 0.5) / P)) / sumw; int add;
            acc += want; add = (int)floor(acc + 0.5); acc -= add;   /* (rounding carried on: the whole turn exact) */
            p->halfA.curve += add; Derive(&p->halfA, 0xb8);
            if (p->layout == 2) { p->halfB.curve += add; Derive(&p->halfB, 0xb8); }
            BlockSync(k0 + j); n++; }
        g_dirty = 1; C3_Frames(&g_c); Redraw();
        LOG("turnrest: %d pieces from %d, %.1f degrees (%.0f curve): saved as %s: %d", n, k0, deg, tot, out, out[0] ? SaveRrcTo(out) : -1); }
    if (getenv("CE_TURNEASE") && g_open) {   /* "<k0> <k1> <factor> <path>": the turn(s) on A's curves k0 .. k1 made less extreme - spread out (smoothed [1 2 1] again and again, the ends
                                                held) until the tightest piece is factor of what it was; the whole turn's angle kept, so the rest of the course stays where it was - user note
                                                2026-12-14 Pacific Highway 2824 "can you make this turn 30% less extreme please".  Not over a split */
        int k0 = 0, k1 = 0, k, it = 0, n; double f = 0.7, c[1200], t[1200], mx0 = 0, mx = 0, s0 = 0, s1 = 0, acc = 0; char out[512] = ""; sscanf(getenv("CE_TURNEASE"), "%d %d %lf %511[^\n]", &k0, &k1, &f, out);
        n = k1 - k0 + 1;
        if (k0 > 0 && n > 4 && n <= 1200 && k1 < g_c.n) {
            for (k = 0; k < n; k++) { if (g_c.piece[k0 + k].layout == 2) { n = -1; break; } c[k] = g_c.piece[k0 + k].halfA.curve; s0 += c[k]; if (fabs(c[k]) > mx0) mx0 = fabs(c[k]); }
            if (n > 0) {
                for (it = 0, mx = mx0; it < 4000 && mx > f * mx0; it++) { t[0] = c[0]; t[n - 1] = c[n - 1]; for (k = 1; k < n - 1; k++) t[k] = (c[k - 1] + 2 * c[k] + c[k + 1]) * 0.25;
                    for (k = 0, mx = 0, s1 = 0; k < n; k++) { c[k] = t[k]; s1 += c[k]; }
                    for (k = 1; k < n - 1; k++) c[k] += (s0 - s1) / (n - 2);   /* (the angle kept) */
                    for (k = 0; k < n; k++) if (fabs(c[k]) > mx) mx = fabs(c[k]); }
                for (k = 0; k < n; k++) { RoadPiece *p = &g_c.piece[k0 + k]; int v; acc += c[k]; v = (int)floor(acc + 0.5); acc -= v;   /* (rounding carried on: the angle exact) */
                    if (k < 3 || k > n - 4 || !(k % 10)) LOG("turnease %d: %d -> %d", k0 + k, p->halfA.curve, v);
                    p->halfA.curve = v; Derive(&p->halfA, 0xb8); BlockSync(k0 + k); }
                g_dirty = 1; C3_Frames(&g_c); Redraw(); } }
        LOG("turnease: %d..%d factor %.2f: tightest %.0f -> %.0f (%d passes), angle %.0f: saved as %s: %d", k0, k1, f, mx0, mx, it, s0, out, out[0] && n > 0 ? SaveRrcTo(out) : -1); }
    if (getenv("CE_PLANDUMP") && g_open) { int k, st = atoi(getenv("CE_PLANDUMP")); if (st < 1) st = 10;   /* (tests: "<step>": A's centre line - position, heading (degrees), curve - every step pieces) */
        C3_Frames(&g_c);
        for (k = 0; k < g_c.n; k += st) LOG("plandump %d %.0f %.0f %.1f %d", k, g_c.frame[k].x, g_c.frame[k].z, g_c.frame[k].heading * 57.29578, g_c.piece[k].halfA.curve);
        LOG("plandump done %d", g_c.n); }
    if (getenv("CE_FORKDUMP") && g_open) { int k, j, ks;   /* (tests: each split's B against A - B's centre right of A's, and the nearest A centre to it, every 5th piece) */
        C3_Frames(&g_c); C3_FramesB(&g_c);
        for (ks = 0; ks < g_c.n; ks++) if (g_c.piece[ks].layout == 2 && (ks == 0 || g_c.piece[ks - 1].layout != 2)) { int kj = ks; while (kj < g_c.n && g_c.piece[kj].layout == 2) kj++;
            for (k = ks; k < kj; k++) LOG("forkcv %d A %d %d B %d %d turn A %.5f B %.5f", k, g_c.piece[k].halfA.curve, g_c.piece[k].halfA.hill, g_c.piece[k].halfB.curve, g_c.piece[k].halfB.hill,
                g_c.frame[k + 1].heading - g_c.frame[k].heading, g_c.frameB[k + 1].heading - g_c.frameB[k].heading);
            for (k = ks; k < kj; k += 5) { const C3Frame *a = &g_c.frame[k], *b = &g_c.frameB[k]; double d = (b->x - a->x) * cos(a->heading) - (b->z - a->z) * sin(a->heading), m = 1e30; int mj = -1;
                for (j = ks - 60 > 0 ? ks - 60 : 0; j < kj + 60 && j <= g_c.n; j++) { double dx = b->x - g_c.frame[j].x, dz = b->z - g_c.frame[j].z, e = sqrt(dx * dx + dz * dz); if (e < m) { m = e; mj = j; } }
                LOG("forkxz %d A %.0f %.0f %.0f B %.0f %.0f %.0f", k, a->x, a->z, a->y, b->x, b->z, b->y);
                LOG("forkdump %d..%d piece %d: B right of A %.0f, nearest A %d at %.0f (B wL %d wR %d, A wR %d) dead %d fit %d", ks, kj, k, d, mj, m, g_c.piece[k].halfB.outerL, g_c.piece[k].halfB.outerR, g_c.piece[k].halfA.outerR, g_c.bdead[k], g_c.bfit ? g_c.bfit[k] : -1); } }
        LOG("forkdump done"); }
    if (getenv("CE_DUMP") && g_open) { int k0 = 0, k1 = 0, k, hh, sd, c; sscanf(getenv("CE_DUMP"), "%d %d", &k0, &k1);   /* (tests: "<from> <to>": each piece's cells, bands, kinds, widths) */
        for (k = k0; k <= k1 && k < g_c.n && k < g_ra.next; k++) for (hh = 0; hh < (g_c.piece[k].layout == 2 ? 2 : 1); hh++) for (sd = 0; sd < 2; sd++) { char b[400], *w = b; RrcExtra *x = &g_ra.ext[k]; const RoadSection *s = hh ? &g_c.piece[k].halfB : &g_c.piece[k].halfA;
            w += sprintf(w, "dump %d%c %c kind %d sk %d walk %d edge %d %d outer %d %d out", k, hh ? 'B' : 'A', sd ? 'R' : 'L', s->kind, C3_SideKind(&g_ra, s, k, hh, sd), C3_SideWalk(&g_ra, s, k, hh, sd), s->edgeL, s->edgeR, s->outerL, s->outerR);
            for (c = 1; c <= 4; c++) w += sprintf(w, " %.0f", VtxOut(k, sd, c));
            w += sprintf(w, " | cell"); for (c = 0; c < 7; c++) w += sprintf(w, " %x/%x", x->cell[hh][sd][c], x->cellSet[hh][sd][c]);
            w += sprintf(w, " | band"); for (c = 0; c < 7; c++) w += sprintf(w, " %x", x->band[hh][sd][c]);
            w += sprintf(w, " | wall %d %d %d", s->wall[sd * 3], s->wall[sd * 3 + 1], s->wall[sd * 3 + 2]); LOG("%s", b); } }
    if (getenv("CE_PORTFROM") && g_open) PortFrom(getenv("CE_PORTFROM"), getenv("CE_PORTSTART") ? atoi(getenv("CE_PORTSTART")) : 48);   /* (another track's course onto this one; then CE_RAMP / a save) */
    if (getenv("CE_PORTSAVE") && g_open) LOG("port: saved as %s: %d", getenv("CE_PORTSAVE"), SaveRrcTo(getenv("CE_PORTSAVE")));   /* (tests: the port alone) */
    if (getenv("CE_RAMP") && g_open) { int S = g_c.start, L5 = g_lvFin[4] > S ? g_lvFin[4] : g_c.n - 1, k;   /* (the saved course one climb, the redwoods on to the start - its edits kept; saved there) */
        if (g_lvFin[3] > S) { g_optSnow0 = S + (L5 - S) / 2 + 1; g_optSnow1 = g_lvFin[3] + 280 + 1; }   /* (snow: falling from half way, full just past level 4's finish - weather.inc eases it) */
        { int F = g_lvFin[0] > S ? g_lvFin[0] : g_c.n - 1; SampleMountains(F + 6, g_lvFin[1], g_lvFin[2], g_lvFin[3], L5, g_optSnow0 > 0 ? g_optSnow0 - 1 : S + (L5 - S) / 2); SampleRails(F + 6, L5); SampleEdges(F + 6, L5); SampleVergeGravel(F + 6, L5); }
        SampleRamp(S, L5, 20, 3); SampleRedwoodStart(S - 30, S + (int)(0.04 * ((g_lvFin[0] > S ? g_lvFin[0] : g_c.n - 1) - S)) + 2);
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("ramp: saved as %s: %d", getenv("CE_RAMP"), SaveRrcTo(getenv("CE_RAMP"))); }
    if (getenv("CE_SMOOTHKINK") && g_open) { const int LIM = 36; int k, it, n = 0, any = 1; double *g = (double *)malloc(sizeof(double) * g_c.n), er = 0;   /* (user 2026-12-28, the sweep's 12 "abrupt dip": no joint of the road bends up or down by more than
                                                                     LIM a piece, ~3 degrees - the change spread over its neighbours, every height past it as it was; single road only) */
        for (k = 0; k < g_c.n; k++) g[k] = g_c.piece[k].halfA.hill;
        for (it = 0; it < 4000 && any; it++) for (any = 0, k = 0; k + 1 < g_c.n; k++) { double d = g[k + 1] - g[k];
            if (fabs(d) <= LIM || g_c.piece[k].layout == 2 || g_c.piece[k + 1].layout == 2) continue;
            d = (d > 0 ? d - LIM + 1 : d + LIM - 1) * 0.5; g[k] += d; g[k + 1] -= d; any = 1; }
        for (k = 0; k < g_c.n; k++) { RoadSection *s = &g_c.piece[k].halfA; int v; if (fabs(g[k] - s->hill) < 1e-6) { if (g_c.piece[k].layout != 2 && fabs(er) >= 1) { v = er > 0 ? 1 : -1; s->hill += v; er -= v; Derive(s, 0xbc); BlockSync(k); } continue; }
            v = (int)floor(g[k] + er + 0.5); er += g[k] - v; LOG("smooth: piece %d hill %d -> %d", k, (int)s->hill, v); s->hill = v; Derive(s, 0xbc); BlockSync(k); n++; }
        free(g); g_dirty = 1; LOG("smooth kinks: %d pieces, %d rounds, saved as %s: %d", n, it, getenv("CE_SMOOTHKINK"), SaveRrcTo(getenv("CE_SMOOTHKINK"))); }
    if (getenv("CE_SMOOTHHILL") && g_open) { int k0 = 0, k1 = 0, sg = 12, k, j; char fn[260] = "";   /* (user 2026-12-29 "that peninsula stretch looks abit too bumpy maybe just smoothen the height abit": "<from> <to> <sigma> <file>": the
                                                                     slopes averaged over about sigma pieces either way, eased in and out over 2 sigma; every height past it as it was; single road only.  File "-": only logged) */
        if (sscanf(getenv("CE_SMOOTHHILL"), "%d %d %d %259s", &k0, &k1, &sg, fn) == 4 && k0 > 0 && k1 < g_c.n - 1 && k1 - k0 > 8 * sg && sg > 0) {
            int m = k1 - k0 + 1, bad = 0, n = 0; double *w = (double *)calloc(m, sizeof(double)), *g = (double *)calloc(m, sizeof(double)), sum = 0, ws = 0, er = 0, ho = 0, hn = 0, dv = 0, b0 = 0, b1 = 0;
            for (k = k0; k <= k1; k++) { double a = 0, b = 0, e; int i = k - k0; if (g_c.piece[k].layout == 2) bad = 1;
                for (j = k - 3 * sg; j <= k + 3 * sg; j++) if (j >= 0 && j < g_c.n) { double q = exp(-0.5 * (j - k) * (j - k) / ((double)sg * sg)); a += q * g_c.piece[j].halfA.hill; b += q; }
                e = (i < m - 1 - i ? i : m - 1 - i) / (2.0 * sg); if (e > 1) e = 1; w[i] = e * e * (3 - 2 * e); g[i] = g_c.piece[k].halfA.hill + (a / b - g_c.piece[k].halfA.hill) * w[i]; sum += g[i] - g_c.piece[k].halfA.hill; ws += w[i]; }
            for (k = k0; k <= k1 && !bad; k++) { RoadSection *s = &g_c.piece[k].halfA; int i = k - k0, v, o = s->hill; double x = g[i] - sum * w[i] / ws; v = (int)floor(x + er + 0.5); er += x - v; ho += o; hn += v; if (fabs(hn - ho) > dv) dv = fabs(hn - ho);
                if (k > k0) { b0 += fabs(o - (g_c.piece[k - 1].halfA.hill)); } g[i] = v; if (i) b1 += fabs(g[i] - g[i - 1]); LOG("smoothhill: %d %d %d %.0f %.0f", k, o, v, ho, hn); }
            for (k = k0; k <= k1 && !bad; k++) { RoadSection *s = &g_c.piece[k].halfA; if (s->hill != (int)g[k - k0]) { s->hill = (int)g[k - k0]; Derive(s, 0xbc); n++; } BlockSync(k); }
            LOG("smoothhill: %d..%d sigma %d: %d pieces changed, fork %d, end %.0f -> %.0f, most moved %.0f, bend total %.0f -> %.0f", k0, k1, sg, n, bad, ho, hn, dv, b0, b1);
            if (!bad && strcmp(fn, "-")) { g_dirty = 1; LOG("smoothhill: saved as %s: %d", fn, SaveRrcTo(fn)); } free(w); free(g); } }
    if (getenv("CE_FINFIX") && g_open) { int ok = FinishesAtMarkers(); LOG("finishes: saved as %s: %d", getenv("CE_FINFIX"), ok ? SaveRrcTo(getenv("CE_FINFIX")) : -1); }   /* (the saved course's finishes at its markers, saved there) */
    if (getenv("CE_MTNFILL") && g_open && g_lvFin[2] > 0 && g_lvFin[3] > g_lvFin[2] && g_lvFin[4] > g_lvFin[3]) { int k; SampleMountainFill(g_lvFin[2], g_lvFin[3], g_lvFin[4]); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1;
        LOG("mountain fill: saved as %s: %d", getenv("CE_MTNFILL"), SaveRrcTo(getenv("CE_MTNFILL"))); }   /* (the saved course's mountain: cliffs joined, firs, narrow shelves - saved there; NOT idempotent: the firs' dice paint over) */
    if (getenv("CE_REDSTART") && g_open) { int k; SampleRedwoodStart(0, g_c.start); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("redstart: saved as %s: %d", getenv("CE_REDSTART"), SaveRrcTo(getenv("CE_REDSTART"))); }   /* (the redwoods from piece 0 to the start: the pieces behind the grid were bare - user, 2026-11-29 "the first segment i think it has holes in the map") */
    if (getenv("CE_FORKCITY") && g_open && g_ra.ext) {   /* "<piece> <path>": the ground between a street fork's roads city, not grass (user, 2026-12-02 "The fork in the road in the
                                         city should not be grass ... replace all that grass near the fork with city or city like buildings"): the inner sides paved (SLABS), and where the roads
                                         are far enough apart for a row of buildings on each (centre lines 5000 apart) the street's own buildings again (sideKind 0: the piece's kind) */
        int at = -1, a, b, k, nb = 0, np = 0; char path[MAX_PATH] = ""; double dfar = getenv("CE_FORKCITYD") ? atof(getenv("CE_FORKCITYD")) : 5000;   /* (CE_FORKCITYD=<distance>: buildings from
                                         there - user note 2026-12-17 City 3009 B "Something looks misaligned here": at 5000 the paving ran on to piece 3008, where B's footpath and buildings
                                         began at once beside it; 3000 brings them in nearer the nose) */
        sscanf(getenv("CE_FORKCITY"), "%d %259[^\n]", &at, path);
        if (!g_c.frameB) { C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame; }
        LOG("forkcity: piece %d layout %d frameB %d", at, at >= 0 && at < g_c.n ? g_c.piece[at].layout : -1, g_c.frameB != NULL);
        if (at >= 0 && at < g_c.n && g_c.piece[at].layout == 2 && g_c.frameB) {
            for (a = at; a > 0 && g_c.piece[a - 1].layout == 2; a--) ; for (b = at; b + 1 < g_c.n && g_c.piece[b + 1].layout == 2; b++) ;
            if (getenv("CE_FORKCITYR")) { int r0 = a, r1 = b; sscanf(getenv("CE_FORKCITYR"), "%d %d", &r0, &r1); if (r0 > a) a = r0; if (r1 < b) b = r1; }   /* (CE_FORKCITYR="<k0> <k1>": only those pieces - the rest as they are) */
            SampleCells(2, "CONCRETE", a, b - a + 1, 0, 1, 0, 4); SampleCells(2, "CONCRETE", a, b - a + 1, 1, 0, 0, 4); g_half = 0;
            for (k = a; k <= b && k < g_ra.next; k++) { RrcExtra *x = &g_ra.ext[k]; double dx = g_c.frameB[k].x - g_c.frame[k].x, dz = g_c.frameB[k].z - g_c.frame[k].z;
                if (sqrt(dx * dx + dz * dz) > dfar) { x->sideKind[0][1] = x->sideKind[1][0] = 0; nb++; } else { x->sideKind[0][1] = x->sideKind[1][0] = 2; np++; }
                x->bld[0][1] = x->bld[1][0] = 0; BlockSync(k); }
            g_dirty = 1; LOG("forkcity: fork %d..%d - %d pieces buildings between the roads, %d paved: saved as %s: %d", a, b, nb, np, path, path[0] ? SaveRrcTo(path) : -1); }
        else LOG("forkcity: no fork at %d", at); }
    if (getenv("CE_TRACKFORKS") && g_open) {   /* "<path>": the track's own forks made the editor's, as Sierra's (user note 2026-12-02 City 2983: "it doesnt curve off properly ... it needs to
                                         work properly in the game ... sierra nevada is a good example"): True 3D races only the editor's forks (the track's own: forks off, road A alone - and
                                         the editor drew the original's B beside A, a building on it).  Each run of the track's split pieces: B's lanes back on A, the split taken out, the
                                         track's forks off (g_optNoTrackForks: road\course_edit.c CeUnsplitTrack), then forked again here (PlanForkRange: B turning off A and back, the lanes
                                         divided), levelled, B swung 4000 clear of A (SampleForkSeparate); on a street the inner sides open lawn, no buildings between the roads */
        int k, a = -1, nf = 0; char m[200];
        for (k = 0; k <= g_c.n; k++) { int tf = k < g_c.n && g_c.piece[k].layout == 2 && !PlanNewFork(k);
            if (tf && a < 0) a = k;
            if (!tf && a >= 0) { int e = k, i, ok = 0, ks;
                for (i = a; i < e; i++) { PlanForkMerge(&g_c.piece[i]); g_c.piece[i].layout = 0; if (g_orig) g_orig[i].layout = 0; }
                {   const char *dr = getenv("CE_TFDROP"); int drop = 0;   /* (CE_TFDROP=<piece>[,<piece>..]: the forks over those pieces not made again - one road there; Napa's second and third, user 2026-12-09) */
                    while (dr && *dr && !drop) { int at = atoi(dr); drop = at >= a && at < e; dr = strchr(dr, ','); if (dr) dr++; }
                    if (drop) { LOG("trackforks: the track's fork %d..%d taken out", a, e - 1); a = -1; continue; } }
                {   const char *fr = getenv("CE_TFFROM"); int from = fr ? atoi(fr) : -1, s0 = from > a && from < e ? from : a;   /* (CE_TFFROM=<piece>: the fork over that piece leaves there, not where the track's did - Napa's last, whose B over 700 pieces crossed A) */
                    for (ks = s0; ks < s0 + 20 && !ok; ks++) ok = PlanForkRange(ks, e); }
                ks--;
                if (ok) { int street = g_c.piece[ks].halfA.kind == SEC_OPEN;
                    if (!getenv("CE_TFNOFLAT")) PlanFlattenAt(ks + (e - ks) / 2); C3_Frames(&g_c); C3_FramesB(&g_c); g_c.fr = g_c.frame;   /* (CE_TFNOFLAT=1: B as a new fork's) */
                    if (!getenv("CE_TFNOSEP")) { g_noRedraw = 1; SampleForkSeparate(ks, e - 1, 4000); g_noRedraw = 0; }   /* (CE_TFNOSEP=1: B where the track had it - Pacific Highway's along the coast) */
                    if (street && g_ra.ext) { for (i = ks; i < e && i < g_ra.next; i++) { RrcExtra *x = &g_ra.ext[i]; x->sideKind[0][1] = x->sideKind[1][0] = 2; x->bld[0][1] = x->bld[1][0] = 0; x->walk[0][1] = x->walk[1][0] = 0; }
                        SampleCells(2, "LAWN", ks, e - ks, 0, 1, 0, 4); SampleCells(2, "LAWN", ks, e - ks, 1, 0, 0, 4); g_half = 0; }
                    nf++; }
                sprintf(m, "trackforks: the track's fork %d..%d made the editor's from %d: %s", a, e - 1, ks, ok ? "yes" : g_status); LOG("%s", m); a = -1; } }
        g_optNoTrackForks = 1;
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1;
        LOG("trackforks: %d made: saved as %s: %d", nf, getenv("CE_TRACKFORKS"), SaveRrcTo(getenv("CE_TRACKFORKS"))); }
    if (getenv("CE_FORK4") && g_open) {   /* "<k0> <split> <join> <k1> <path>": a four-lane road into the fork at <split>, each carriageway two lanes (A left of the centre line, B right)
                                             to the join, four lanes again from it to k1 - user note 2026-11-30 (Sierra fork 2594) "just keep it four lanes and split the road with two lanes left
                                             and two lanes right on the fork".  A side's lanes set and its edge moved; its lane lines, verge, profile points and walls moved with the edge */
        int k0 = 0, ks = 0, kj = 0, k1 = 0, k, n = 0, sk4 = getenv("CE_FORK4SKIP") ? atoi(getenv("CE_FORK4SKIP")) : 0; char out[512] = "";   /* (CE_FORK4SKIP bits, tests: 1 the layout-0 piece, 2 B's lane line, 4 after the join, 8 before the split - left) */ sscanf(getenv("CE_FORK4"), "%d %d %d %d %511[^\n]", &k0, &ks, &kj, &k1, out);
#define CE_SIDESET(sec, sd, ln, edge) do { RoadSection *q_ = (sec); int d_ = (edge) - ((sd) ? q_->edgeR : q_->edgeL);   /* (side 0 left, 1 right; ln 24.8 lanes; edge: the road edge) */ \
            if (sd) { q_->laneR = (ln); q_->lanesR = (unsigned char)(((ln) + 255) >> 8); q_->edgeR += d_; q_->laneEdgeR += d_; q_->extR += d_; q_->outerR += d_; q_->profile[2] += d_; q_->profile[6] += d_; q_->profile[10] += d_; q_->wall[3] += d_; q_->wall[4] += d_; } \
            else { q_->laneL = (ln); q_->lanesL = (unsigned char)(((ln) + 255) >> 8); q_->edgeL += d_; q_->laneEdgeL += d_; q_->extL += d_; q_->outerL += d_; q_->profile[0] += d_; q_->profile[4] += d_; q_->profile[8] += d_; q_->wall[0] += d_; q_->wall[1] += d_; } \
            q_->width = q_->laneEdgeR - q_->laneEdgeL; } while (0)
        for (k = k0; k < k1 && k < g_c.n; k++) { RoadPiece *p = &g_c.piece[k];
            if (k >= ks && k < kj && p->layout == 2) { RoadSection *b_ = &p->halfB; int o_ = b_->offset;
                if ((o_ || b_->laneL) && !(sk4 & 2)) {   /* (B on a lane line of its own - Pacific Highway's first fork: offset 250, A 2 + 1 lanes, B 2 - and B's inner lane at the join (CE_PCHJOIN):
                                            user, 2026-12-08 "from piece 1367 never have 5 lanes ... the split occurs evenly on both sides so 2 lanes each - this should work exactly like
                                            sierra nevada fork": B's lanes from its centre line, as Sierra's; its edges / terrain moved with them below) */
                    b_->offset = 0; b_->laneEdgeL = b_->edgeL; b_->laneEdgeR = b_->edgeR;
                    if (b_->laneL && g_ra.ext && k < g_ra.next) { int kp = k - 1;   /* (its lane marks: the last piece's before B took that lane) */
                        while (kp > ks && g_c.piece[kp].halfB.laneL) kp--;
                        memcpy(g_ra.ext[k].lane[1], g_ra.ext[kp].lane[1], sizeof g_ra.ext[k].lane[1]); } }
                CE_SIDESET(&p->halfA, 0, 512, -500); CE_SIDESET(&p->halfA, 1, 0, 0); CE_SIDESET(&p->halfB, 0, 0, 0); CE_SIDESET(&p->halfB, 1, 512, 500); n++;
                if (p->halfA.kind == SEC_OPEN && k < g_ra.next) { RrcExtra *x = &g_ra.ext[k];   /* (a street fork, the City's: no buildings between the carriageways - user note 2026-12-02
                                                                       "there seems to be a building in the way" - the inner sides open ground, flat at the kerb) */
                    x->sideKind[0][1] = x->sideKind[1][0] = 2; x->bld[0][1] = x->bld[1][0] = 0; x->walk[0][1] = x->walk[1][0] = 0;
                    {   int i2; for (i2 = 0; i2 < 3; i2++) { p->halfA.profile[(i2 * 2 + 1) * 2] = p->halfA.outerR + 500 + 1500 * i2; p->halfA.profile[(i2 * 2 + 1) * 2 + 1] = 0;
                            p->halfB.profile[(i2 * 2) * 2] = p->halfB.outerL - 500 - 1500 * i2; p->halfB.profile[(i2 * 2) * 2 + 1] = 0; } } } }
            else if ((k < ks || k >= kj) && p->layout != 2 && !((sk4 & 1) && p->layout == 0) && !((sk4 & 4) && k >= kj) && !((sk4 & 8) && k < ks)) { CE_SIDESET(   /* (layout 0 too: the fork's marker piece before the split - Pacific Highway 1400) */&p->halfA, 0, 512, -500); CE_SIDESET(&p->halfA, 1, 512, 500); n++; } }
#undef CE_SIDESET
        if (ks < kj && g_c.piece[ks].halfA.kind == SEC_OPEN) { SampleCells(2, "LAWN", ks, kj - ks, 0, 1, 0, 4); SampleCells(2, "LAWN", ks, kj - ks, 1, 0, 0, 4); g_half = 0; }   /* (the street fork's
                                                         ground between the carriageways: a lawn - it was bare, black) */
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("fork4: %d pieces (%d..%d, split %d, join %d): saved as %s: %d", n, k0, k1, ks, kj, out, SaveRrcTo(out)); }
    if (getenv("CE_TRAM3") && g_open && g_ra.ext) {   /* "<k0> <k1> <path>": the tram line again (user, 2026-12-02 "make it the same lane please. it looks odd when it changes lanes when theres
                                         more lanes or less lanes. only alternate sides after each intersection"): pieces k0 .. k1 cleared of TRAM, then painted in the second lane from the
                                         centre line (on the right lane L + 1, the riders' way; on the left lane L - 2, oncoming) - the same place across the road whatever the outer lanes do -
                                         changing sides at each junction (C3_JctAt), the rails stopping 3 pieces short of it and starting 3 past it */
        /* (user, 2026-12-02 "it can never be on the far right lane", "also it can never be on the far left lane": a stretch between junctions whose side ever has only two lanes
           - the second from the centre line its outermost there - runs in the lane next to the centre line all along instead, one lane the whole stretch; never on a side of one) */
        int k0 = 0, k1 = -1, k, j, side = 0, inJ = 0, nc = 0, np = 0, nj = 0, seg = 0, *sg, *mn; char out[512] = ""; unsigned tram = RRC_BAND | RRC_GEN | 2u;
        sscanf(getenv("CE_TRAM3"), "%d %d %511[^\n]", &k0, &k1, out);
        if (k0 < 0) k0 = 0; if (k1 > g_c.n - 1) k1 = g_c.n - 1; if (k1 > g_ra.next - 1) k1 = g_ra.next - 1;
        sg = (int *)calloc((size_t)g_c.n + 1, sizeof(int)); mn = (int *)malloc(sizeof(int) * ((size_t)g_c.n + 2));
        for (k = k0; k <= k1; k++) for (j = 0; j < 8; j++) if (g_ra.ext[k].lane[0][j] == tram) { g_ra.ext[k].lane[0][j] = 0; nc++; }
        if (sg && mn) for (k = 0; k <= g_c.n; k++) mn[k] = 99;
        if (sg && mn) for (k = k0; k <= k1; k++) { const RoadSection *q = &g_c.piece[k].halfA; int nearJ = 0, d;   /* (pass 1: each piece's stretch, and each stretch's fewest lanes on its side) */
            sg[k] = -1;
            if (C3_JctAt(&g_ra, k) || (q->kind == SEC_OPEN && (q->kindFlags & 0x20))) { if (!inJ) { nj++; side ^= 1; seg++; } inJ = 1; continue; }   /* (a junction, or the original's cross street) */
            inJ = 0;
            for (d = -3; d <= 3 && !nearJ; d++) if (k + d >= 0 && k + d < g_c.n && (C3_JctAt(&g_ra, k + d) || (g_c.piece[k + d].halfA.kind == SEC_OPEN && (g_c.piece[k + d].halfA.kindFlags & 0x20)))) nearJ = 1;
            if (nearJ || g_c.piece[k].layout == 2) continue;
            sg[k] = seg * 2 + side; { int n = side ? q->lanesL : q->lanesR; if (n < mn[seg]) mn[seg] = n; } }
        if (sg && mn) for (k = k0; k <= k1; k++) { const RoadSection *q = &g_c.piece[k].halfA; int L = q->lanesL, R = q->lanesR, s2, m;   /* (pass 2: the paint) */
            if (sg[k] < 0) continue; s2 = sg[k] & 1; m = mn[sg[k] >> 1];
            if (s2) j = L >= 2 ? (m >= 3 ? L - 2 : L - 1) : -1; else j = R >= 2 ? (m >= 3 ? L + 1 : L) : -1;
            if (j >= 1 && j < L + R - 1 && j < 8) { g_ra.ext[k].lane[0][j] = (unsigned short)tram; np++; } }
        free(sg); free(mn);
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1;
        LOG("tram3: %d TRAM lanes cleared (%d..%d), %d painted, sides changed at %d junctions: saved as %s: %d", nc, k0, k1, np, nj, out, out[0] ? SaveRrcTo(out) : -1); }
    if (getenv("CE_TRAM4") && g_open && g_ra.ext) {   /* "<k0> <k1> <minrun> <path>": CE_TRAM3's line, longer (user, 2026-12-05 "make the tram tracks more longer please they can go
                                         past intersections. the ones you have done end too quickly in the city"): the rails run on through a junction (painted across it) and
                                         change sides only at the first junction <minrun> or more pieces into the run - stopping 3 pieces short of that one, starting 3 past it */
        int k0 = 0, k1 = -1, minrun = 250, k, j, d, side = 0, start, nc = 0, np = 0, nsw = 0, seg = 0, *sg, *mn, *sw; char out[512] = ""; unsigned tram = RRC_BAND | RRC_GEN | 2u;
        sscanf(getenv("CE_TRAM4"), "%d %d %d %511[^\n]", &k0, &k1, &minrun, out);
        if (k0 < 0) k0 = 0; if (k1 > g_c.n - 1) k1 = g_c.n - 1; if (k1 > g_ra.next - 1) k1 = g_ra.next - 1;
        sg = (int *)calloc((size_t)g_c.n + 1, sizeof(int)); mn = (int *)malloc(sizeof(int) * ((size_t)g_c.n + 2)); sw = (int *)calloc((size_t)g_c.n + 1, sizeof(int));
#define CE_JCT(q) (C3_JctAt(&g_ra, (q)) || (g_c.piece[(q)].halfA.kind == SEC_OPEN && (g_c.piece[(q)].halfA.kindFlags & 0x20)))
        for (k = k0; k <= k1; k++) for (j = 0; j < 8; j++) if (g_ra.ext[k].lane[0][j] == tram) { g_ra.ext[k].lane[0][j] = 0; nc++; }
        if (sg && mn && sw) { for (k = 0; k <= g_c.n; k++) mn[k] = 99;
            for (k = k0, start = k0; k <= k1; k++) if (CE_JCT(k)) { int e = k; while (e + 1 <= k1 && CE_JCT(e + 1)) e++;   /* (pass 1: the junctions where the side changes) */
                if (k - start >= minrun) { for (d = k; d <= e; d++) sw[d] = 1; start = e + 1; nsw++; }
                k = e; }
            for (k = k0; k <= k1; k++) { const RoadSection *q = &g_c.piece[k].halfA; int nearS = 0;   /* (pass 2: each piece's stretch, each stretch's fewest lanes on its side) */
                sg[k] = -1;
                if (sw[k]) { if (k == k0 || !sw[k - 1]) { side ^= 1; seg++; } continue; }
                for (d = -3; d <= 3 && !nearS; d++) if (k + d >= 0 && k + d < g_c.n && sw[k + d]) nearS = 1;
                if (nearS || g_c.piece[k].layout == 2) continue;
                sg[k] = seg * 2 + side; if (!CE_JCT(k)) { int n = side ? q->lanesL : q->lanesR; if (n < mn[seg]) mn[seg] = n; } }
            for (k = k0; k <= k1; k++) { const RoadSection *q = &g_c.piece[k].halfA; int L = q->lanesL, R = q->lanesR, s2, m;   /* (pass 3: the paint - CE_TRAM3's lane) */
                if (sg[k] < 0) continue; s2 = sg[k] & 1; m = mn[sg[k] >> 1];
                if (s2) j = L >= 2 ? (m >= 3 ? L - 2 : L - 1) : -1; else j = R >= 2 ? (m >= 3 ? L + 1 : L) : -1;
                if (j >= 1 && j < L + R - 1 && j < 8) { g_ra.ext[k].lane[0][j] = (unsigned short)tram; np++; } } }
#undef CE_JCT
        free(sg); free(mn); free(sw);
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1;
        LOG("tram4: %d TRAM lanes cleared (%d..%d), %d painted, sides changed at %d junctions (runs of %d+): saved as %s: %d", nc, k0, k1, np, nsw, minrun, out, out[0] ? SaveRrcTo(out) : -1); }
    if (getenv("CE_TRAM2") && g_open && g_ra.ext) {   /* "<period> <path>": the tram line moved (user, 2026-12-02 City "the tram needs to be on the 2nd lane to the right, alternate sides every
                                         so often so 2nd lane from the left or 2nd lane from the right. make it abruptly end dont try to merge it into nothing"): over the pieces now painted
                                         TRAM (CE_TRAMLANE's line), in turns of <period> pieces - the second lane from the right (the riders' way), then the second from the left (the oncoming
                                         way) - a gap of 12 pieces between turns, the paint starting and stopping at once; a piece without two lanes that side is left bare */
        int per = 300, k, j, K0 = -1, K1 = -1, nc = 0, np = 0; char out[512] = ""; unsigned tram = RRC_BAND | RRC_GEN | 2u;
        sscanf(getenv("CE_TRAM2"), "%d %511[^\n]", &per, out); if (per < 40) per = 40;
        for (k = 0; k < g_c.n && k < g_ra.next; k++) for (j = 0; j < 8; j++) if (g_ra.ext[k].lane[0][j] == tram) { g_ra.ext[k].lane[0][j] = 0; nc++; if (K0 < 0) K0 = k; K1 = k; }
        if (K0 >= 0) for (k = K0; k <= K1; k++) { const RoadSection *q = &g_c.piece[k].halfA; int t = (k - K0) / per, in = (k - K0) % per, L = q->lanesL, R = q->lanesR;
            if (in >= per - 12 || g_c.piece[k].layout == 2) continue;   /* (the gap at the turn's end) */
            j = (t & 1) ? (L >= 2 ? 1 : -1) : (R >= 2 ? L + R - 2 : -1);
            if (j >= 0 && j < 8) { g_ra.ext[k].lane[0][j] = (unsigned short)tram; np++; } }
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1;
        LOG("tram2: %d TRAM lanes cleared (%d..%d), %d painted in turns of %d: saved as %s: %d", nc, K0, K1, np, per, out, out[0] ? SaveRrcTo(out) : -1); }
    if (getenv("CE_TRAMLANE") && g_open && g_ra.ext) {   /* "<k0> <k1> <path>": a tram line in a lane of its own (user, 2026-12-01 City: "i want trams you made in the city please around level 4
                                             or 5. you might have to make another lane all the way to account for them. only a single lane"): pieces k0 .. k1 (half A, single road, none within
                                             14 pieces of a fork) get one lane more on the right - easing in / out over CE_TRAMEASE pieces, as the original widens (City 157 .. 168 on the left) -
                                             the right edge, lane edge, extents, verge, profile points and wall moved out with it, the right side's sprites and rows too; the new outermost lane
                                             painted TRAM where it is whole (world3d.inc W3TramScan runs the trams on it, going the riders' way) */
#define CE_TRAMEASE 10
        int k0 = 0, k1 = -1, k, n = 0, nt = 0, nrun = 0; char out[512] = ""; float *w; unsigned tram = RRC_BAND | RRC_GEN | 2u;   /* (k_c3Road[2] = TRAM) */
        sscanf(getenv("CE_TRAMLANE"), "%d %d %511[^\n]", &k0, &k1, out);
        if (k0 < 0) k0 = 0; if (k1 > g_c.n - 1) k1 = g_c.n - 1; if (k1 > g_ra.next - 1) k1 = g_ra.next - 1;
        w = (float *)calloc((size_t)g_c.n + 1, sizeof(float));
        if (w && k1 > k0) { int a = -1;
            for (k = k0; k <= k1 + 1; k++) { int ok = k <= k1, j;   /* (the runs of pieces it can go on) */
                if (ok) for (j = k - 14; j <= k + 14 && ok; j++) if (j >= 0 && j < g_c.n && g_c.piece[j].layout == 2) ok = 0;
                if (ok && a < 0) a = k;
                if (!ok && a >= 0) { int b = k - 1;
                    if (b - a + 1 >= 4 * CE_TRAMEASE) { nrun++; for (j = a; j <= b; j++) { int d = j - a < b - j ? j - a : b - j; double t = d >= CE_TRAMEASE ? 1.0 : (d + 0.5) / CE_TRAMEASE; w[j] = (float)(t * t * (3 - 2 * t)); } }
                    a = -1; } } }
        if (w) for (k = k0; k <= k1; k++) { RoadSection *q = &g_c.piece[k].halfA; int d = (int)floor(250.0 * w[k] + 0.5), dl = (int)floor(256.0 * w[k] + 0.5), e0 = q->edgeR, i, j;
            if (!d) continue;
            q->laneR += dl; q->lanesR = (unsigned char)((q->laneR + 255) >> 8); q->edgeR += d; q->laneEdgeR += d; q->extR += d; q->outerR += d;
            q->profile[2] += d; q->profile[6] += d; q->profile[10] += d; q->wall[3] += d; q->wall[4] += d; q->width = q->laneEdgeR - q->laneEdgeL;
            for (i = 0; i < q->spriteN && i < 2; i++) if (q->sprite[i].x > e0 - 30) q->sprite[i].x += d;   /* (the right side's roadside things: out with the edge) */
            for (i = 0; i < q->rowN && i < 8; i++) if (q->rowX[i] > e0 - 30) q->rowX[i] += d;
            n++;
            if (w[k] >= 1.0f && (j = (int)q->lanesL + (int)q->lanesR - 1) >= 0 && j < 8) { g_ra.ext[k].lane[0][j] = (unsigned short)tram; nt++; } }
        free(w);
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1;
        LOG("tramlane: %d pieces widened in %d run(s), %d painted TRAM (%d..%d): saved as %s: %d", n, nrun, nt, k0, k1, out, out[0] ? SaveRrcTo(out) : -1);
#undef CE_TRAMEASE
    }
    if (getenv("CE_NOWALK") && g_open && g_ra.ext) {   /* "<k0> <k1> <side 0 L / 1 R> <path>": no footpath on that side of pieces k0..k1 (half A) - user, 2026-11-30 "Get rid of the asphalt on the right hand side" */
        int k0 = 0, k1 = -1, sd = 1, k, n = 0; char out[512] = ""; sscanf(getenv("CE_NOWALK"), "%d %d %d %511[^\n]", &k0, &k1, &sd, out);
        for (k = k0; k <= k1 && k < g_ra.next && k < g_c.n; k++) if (g_ra.ext[k].walk[0][sd & 1]) { g_ra.ext[k].walk[0][sd & 1] = 0; n++; }
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("nowalk: %d pieces' footpaths off (%d..%d side %d): saved as %s: %d", n, k0, k1, sd, out, SaveRrcTo(out)); }
    if (getenv("CE_BANDCOPY") && g_open && g_ra.ext) {   /* "<k0> <k1> <side 0 L / 1 R> <band from> <band to> <only where to is (hex)> <path>": band `to` painted as band `from` (half A) */
        int k0 = 0, k1 = -1, sd = 1, bf = 0, bt = 1, k, n = 0; unsigned only = 0; char out[512] = "";
        sscanf(getenv("CE_BANDCOPY"), "%d %d %d %d %d %x %511[^\n]", &k0, &k1, &sd, &bf, &bt, &only, out); sd &= 1;
        if (bf >= 0 && bf < 3 && bt >= 0 && bt < 4) for (k = k0; k <= k1 && k < g_ra.next && k < g_c.n; k++) { RrcExtra *x = &g_ra.ext[k];   /* (to 3: the verge - cell 0) */
            unsigned short *t = bt < 3 ? &x->band[0][sd][bt] : &x->cell[0][sd][0], *ts = bt < 3 ? &x->bandSet[0][sd][bt] : &x->cellSet[0][sd][0];
            if (*t == only) { *t = x->band[0][sd][bf]; *ts = x->bandSet[0][sd][bf]; n++; } }
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("bandcopy: %d pieces (%d..%d side %d band %d -> %d where %x): saved as %s: %d", n, k0, k1, sd, bf, bt, only, out, SaveRrcTo(out)); }
    if (getenv("CE_STARTSIDES") && g_open && g_ra.ext && g_c.start > 0 && g_c.start < g_ra.next) {   /* the start piece's side pictures (verge, bands, past P2, kerb, gutter, lift) onto every piece behind
                                     the grid: their verges were bare grass (the gravel verge painted from the start on) - user, 2026-11-30 "fix the hole bottom left please at the start" */
        const RrcExtra *s = &g_ra.ext[g_c.start]; int k, sd, n = 0;
        for (k = 0; k < g_c.start; k++) for (sd = 0; sd < 2; sd++) { RrcExtra *x = &g_ra.ext[k];
            memcpy(x->band[0][sd], s->band[0][sd], sizeof x->band[0][sd]); memcpy(x->bandSet[0][sd], s->bandSet[0][sd], sizeof x->bandSet[0][sd]);
            memcpy(x->cell[0][sd], s->cell[0][sd], sizeof x->cell[0][sd]); memcpy(x->cellSet[0][sd], s->cellSet[0][sd], sizeof x->cellSet[0][sd]);
            x->edge[0][sd] = s->edge[0][sd]; x->edgeSet[0][sd] = s->edgeSet[0][sd]; x->gutter[0][sd] = s->gutter[0][sd];
            x->lift[0][sd][0] = s->lift[0][sd][0]; x->lift[0][sd][1] = s->lift[0][sd][1]; n++; }
        for (k = 0; k < g_c.start; k++) { RoadSection *a = &g_c.piece[k].halfA; const RoadSection *b = &g_c.piece[g_c.start].halfA; int i;   /* (and its lanes: the road behind the grid sat 500 to
                                     the left of the grid's - a jog in its edge and a gap at the seam the ground showed through) */
            if (g_c.piece[k].layout != 1) continue;
            a->laneR = b->laneR; a->laneL = b->laneL; a->lanesR = b->lanesR; a->lanesL = b->lanesL; a->width = b->width; a->offset = b->offset;
            a->extL = b->extL; a->extR = b->extR; a->edgeL = b->edgeL; a->edgeR = b->edgeR; a->laneEdgeL = b->laneEdgeL; a->laneEdgeR = b->laneEdgeR; a->outerL = b->outerL; a->outerR = b->outerR;
            for (i = 0; i < 12; i++) a->profile[i] = b->profile[i];
            for (i = 0; i < 2; i++) { a->shoulderW[i] = b->shoulderW[i]; a->shoulderH[i] = b->shoulderH[i]; }
            for (i = 0; i < 6; i++) a->wall[i] = b->wall[i]; }
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("startsides: %d sides from piece %d: saved as %s: %d", n, g_c.start, getenv("CE_STARTSIDES"), SaveRrcTo(getenv("CE_STARTSIDES"))); }
    if (getenv("CE_HILL953") && g_open) { int k; SampleHill953(); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("hill953: saved as %s: %d", getenv("CE_HILL953"), SaveRrcTo(getenv("CE_HILL953"))); }   /* (Sierra 953's grass hill - saved there; NOT idempotent) */
    if (getenv("CE_TIDY") && g_open) { int k; SampleTidy(); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("tidy: saved as %s: %d", getenv("CE_TIDY"), SaveRrcTo(getenv("CE_TIDY"))); }   /* (the notes' tidy on the saved course) */
    if (getenv("CE_FORKSEP1") && g_open) { int at = -1, a, b, k; double want = 0; char path[MAX_PATH] = "";   /* ("<piece> <distance> <path>": the fork over that piece's B further from A, saved there -
                                                                     user note 2026-11-29 "Separate these fork paths mroe please they are way too close") */
        sscanf(getenv("CE_FORKSEP1"), "%d %lf %259[^\n]", &at, &want, path);
        if (at >= 0 && at < g_c.n && g_c.piece[at].layout == 2) { for (a = at; a > 0 && g_c.piece[a - 1].layout == 2; a--) ; for (b = at; b + 1 < g_c.n && g_c.piece[b + 1].layout == 2; b++) ;
            g_noRedraw = 1; SampleForkSeparate(a, b, want); g_noRedraw = 0; for (k = a; k <= b; k++) BlockSync(k); g_dirty = 1; Redraw();
            LOG("fork at %d (%d..%d): saved as %s: %d", at, a, b, path, path[0] ? SaveRrcTo(path) : -1); }
        else LOG("fork at %d: no fork there", at); }
    if (getenv("CE_FORKSEP") && g_open) { int k, a = -1;   /* (every fork's B apart from A, saved there) */
        for (k = 0; k <= g_c.n; k++) { int sp = k < g_c.n && g_c.piece[k].layout == 2; if (sp && a < 0) a = k; if (!sp && a >= 0) { SampleForkSeparate(a, k - 1, 4000); a = -1; } }
        for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("forks apart: saved as %s: %d", getenv("CE_FORKSEP"), SaveRrcTo(getenv("CE_FORKSEP"))); }
    if (getenv("CE_PENINSULA") && g_open) SamplePeninsula(getenv("CE_PENINSULA"));   /* (the Peninsula built anew, saved there) */
    if (getenv("CE_PCH") && g_open) SamplePch(getenv("CE_PCH"));
    if (getenv("CE_CITYBRIDGE2") && g_open) SampleCityBridge2(getenv("CE_CITYBRIDGE2"));   /* (the City's level 4: a cable-stayed bridge, saved there) */
    if (getenv("CE_CITYBRIDGE") && g_open) SampleCityBridge(getenv("CE_CITYBRIDGE"));   /* (the City: a bridge past level 1's finish, saved there) */   /* (Pacific Highway: its start a beach, saved there) */
    if (getenv("CE_PCHNOTES6") && g_open) SamplePchNotes6(getenv("CE_PCHNOTES6"));
    if (getenv("CE_PCHCOAST") && g_open) SamplePchCoast(getenv("CE_PCHCOAST"));
    if (getenv("CE_PCHNOTES15") && g_open) SamplePchNotes15(getenv("CE_PCHNOTES15"));   /* (Pacific Highway: the forks' inner sides cleared, guard rails) */
    if (getenv("CE_PCHSEALEVEL") && g_open) SamplePchSeaLevel(getenv("CE_PCHSEALEVEL"));   /* (Pacific Highway: the right's sea at one level, the ground eased into it) */
    if (getenv("CE_PCHSEA") && g_open) SamplePchSea(getenv("CE_PCHSEA"));   /* (Pacific Highway: P3 water down the whole right side) */
    if (getenv("CE_PCHNOTES14") && g_open) SamplePchNotes14(getenv("CE_PCHNOTES14"));   /* (Pacific Highway: the left cliff 1918..2300 straightened) */
    if (getenv("CE_PCHNOTES13") && g_open) SamplePchNotes13(getenv("CE_PCHNOTES13"));   /* (Pacific Highway: grass between the forks' roads) */
    if (getenv("CE_COPYBRIGHT") && g_open) CopyBRight(getenv("CE_COPYBRIGHT"));
    if (getenv("CE_BEACHBUSY") && g_open) BeachBusy(getenv("CE_BEACHBUSY"));
    if (getenv("CE_SIERRANOTES6") && g_open) SampleSierraNotes6(getenv("CE_SIERRANOTES6"));   /* (the Sierra: notes of 2026-12-15 00:29 .. 00:34) */
    if (getenv("CE_SIERRANOTES7") && g_open) SampleSierraNotes7(getenv("CE_SIERRANOTES7"));
    if (getenv("CE_PENNOTES1") && g_open) SamplePenNotes1(getenv("CE_PENNOTES1"));
    if (getenv("CE_PENUNFORK") && g_open) SamplePenUnfork(getenv("CE_PENUNFORK"));   /* (the Peninsula: its own forks' half roads made whole, 2026-12-15) */
    if (getenv("CE_PENNOTES2") && g_open) SamplePenNotes2(getenv("CE_PENNOTES2"));   /* (the Peninsula: 2 lanes a side, hedges nearer, junctions - 2026-12-15 evening) */
    if (getenv("CE_PENBENDS") && g_open) SamplePenBends(getenv("CE_PENBENDS"));   /* (the Peninsula: S-bends through the marsh - 2026-12-15) */
    if (getenv("CE_PENVERGE") && g_open) SamplePenVerge(getenv("CE_PENVERGE"));   /* (the Peninsula: the marsh's verges grass - 2026-12-15) */
    if (getenv("CE_PENNOTES3") && g_open) SamplePenNotes3(getenv("CE_PENNOTES3"));   /* (the Peninsula: notes of 2026-12-15 night) */
    if (getenv("CE_PENMARSH") && g_open) SamplePenMarsh(getenv("CE_PENMARSH"));   /* (the Peninsula: level 3 a marsh, 2026-12-15) */
    if (getenv("CE_PCHNOTES21") && g_open) SamplePchNotes21(getenv("CE_PCHNOTES21"));   /* (Pacific Highway: notes of 2026-12-13 13:04 .. 13:05) */   /* (a stretch's plain sand on the right made beach) */
    if (getenv("CE_PAINT") && g_open && g_ra.ext) { int k0 = 0, k1 = -1, hh = 0, sd = 0, c0 = 0, c1 = 0; char nm[40] = "", p[MAX_PATH] = "";   /* "<k0> <k1> <half> <side 0 L / 1 R> <cell from> <cell to> <GROUND> [path]":
                                                       those cells painted that ground picture (cell 0 the verge; user note 2026-12-17 Sierra 2704 "can you put the side of the roads dirt on both sides please") */
        const char *e = getenv("CE_PAINT");   /* (several: "|" between them; the path on the last) */
        while (e && *e) { int nr = sscanf(e, "%d %d %d %d %d %d %39[^| ] %259[^|\n]", &k0, &k1, &hh, &sd, &c0, &c1, nm, p);
            if (nr >= 7 && k1 >= k0) { int gi, k, c, cnt = 0; for (gi = 0; gi < C3_NGROUND && strcmp(k_c3Ground[gi], nm); gi++) ;   /* (the ground by its name - TRAIL, GRAVEL, ...: written straight in, the
                                                                     block lists hold some grounds in other lists) */
                if (gi < C3_NGROUND) for (k = k0; k <= k1 && k < g_ra.next && k < g_c.n; k++) if (!hh || g_c.piece[k].layout == 2) { for (c = c0; c <= c1 && c <= 4; c++) { unsigned short *ss, *v = CellVal(&g_ra.ext[k], hh, sd, c, &ss); if (v) { *v = (unsigned short)(RRC_BAND | RRC_GEN | (unsigned)gi); if (ss) *ss = 0; cnt++; } } BlockSync(k); }
                g_dirty = 1; LOG("paint: %d..%d half %d side %d cells %d..%d %s (%d) - %d cells", k0, k1, hh, sd, c0, c1, nm, gi < C3_NGROUND ? gi : -1, cnt); }
            if (nr < 8) p[0] = 0;
            e = strchr(e, '|'); if (e) e++; }
        Redraw(); if (p[0]) LOG("paint: saved as %s: %d", p, SaveRrcTo(p)); }
    if (getenv("CE_RAISE") && g_open) { int k0 = 0, k1 = -1, sd = 1, p = 4, k, n = 0; double hgt = 0, ei = 12, eo = 12; char path[MAX_PATH] = "";   /* "<k0> <k1> <side 0 L / 1 R> <point> <height>
                                                       <ease in> <ease out> [path]": that profile point (as CE_SIDEDUMP numbers them) raised by height, eased in / out over so many pieces, rolling a little,
                                                       the point inside it a quarter as much (the ground out from a flat stretch rising to the hills beyond it - user note 2026-12-17 Sierra 1389
                                                       "slight gap here can you fix it?": the backdrop under the hills past the flat junction; as SampleHill953).  NOT idempotent */
        if (sscanf(getenv("CE_RAISE"), "%d %d %d %d %lf %lf %lf %259[^\n]", &k0, &k1, &sd, &p, &hgt, &ei, &eo, path) >= 7 && k1 > k0) {
            TerrBegin(); for (k = k0; k <= k1 && k < g_c.n; k++) if (g_c.piece[k].layout != 2 && TerrRec(k)) {
                double a = (k - k0 + 1) / ei, b = (k1 - k + 1) / eo, e = a < 1 ? a : b < 1 ? b : 1; e = e * e * (3 - 2 * e); e *= 0.85 + 0.15 * sin((k - k0) * 0.17);
                if (p > 1) VtxAdd(k, sd, p - 1, (int)(hgt * 0.28 * e)); VtxAdd(k, sd, p, (int)(hgt * e)); BlockSync(k); n++; }
            TerrEnd(); g_dirty = 1; Redraw(); LOG("raise: %d pieces %d..%d side %d point %d by %.0f", n, k0, k1, sd, p, hgt);
            if (path[0]) LOG("raise: saved as %s: %d", path, SaveRrcTo(path)); } }
    if (getenv("CE_ERRDUMP") && g_open) { int i; CourseErrors(); for (i = 0; i < g_nErr; i++) LOG("errdump %s", g_err[i].t); LOG("errdump done: %d", g_nErr); }   /* (the Errors box to the log) */
    if (getenv("CE_FORKLANES") && g_open) { int k = 0;   /* every fork's lanes against the rule (user 2026-12-18: the 4-lane two-way road, yellow line in the middle, splits into A on
                                                       the left all oncoming and B on the right all ours): "forklanes <ks>..<ke> <at> A off L/R | B off L/R" at some pieces round it */
        while (k < g_c.n) { int ks, ke, j; if (g_c.piece[k].layout != 2) { k++; continue; }
            for (ks = k; k < g_c.n && g_c.piece[k].layout == 2; k++) ; ke = k;
            {   int at[8] = { ks - 40, ks - 3, ks + 5, (ks + ke) / 2, ke - 5, ke + 3, ke + 40, ke + 120 };
                for (j = 0; j < 8; j++) if (at[j] >= 0 && at[j] < g_c.n) { const RoadSection *a = &g_c.piece[at[j]].halfA, *b = &g_c.piece[at[j]].halfB; int sp = g_c.piece[at[j]].layout == 2;
                    LOG("forklanes %d..%d at %d%s A off %d lanes %d/%d edges %d %d%s B off %d lanes %d/%d edges %d %d", ks, ke - 1, at[j], sp ? " split" : "", a->offset, a->laneL, a->laneR, a->laneEdgeL, a->laneEdgeR,
                        sp ? " |" : " | (one road)", b->offset, b->laneL, b->laneR, b->laneEdgeL, b->laneEdgeR); } } }
        LOG("forklanes done"); }
    if (getenv("CE_FORKRULE") && g_open) { int at = -1; char p[MAX_PATH] = ""; sscanf(getenv("CE_FORKRULE"), "%d %259[^\n]", &at, p); ForkRuleAt(at, p); }   /* (a fork by the rule) */
    if (getenv("CE_BJOIN") && g_open) { int k0 = -1, k1 = -1, rf = -1; char p[MAX_PATH] = ""; sscanf(getenv("CE_BJOIN"), "%d %d %d %259[^\n]", &k0, &k1, &rf, p); ForkBJoin(k0, k1, rf, p); }   /* (B's last pieces as its others) */
    if (getenv("CE_FORKONEWAY") && g_open) { int at = -1; char p[MAX_PATH] = ""; sscanf(getenv("CE_FORKONEWAY"), "%d %259[^\n]", &at, p); ForkOneWayAt(at, p); }   /* (one fork's roads one way each) */
    if (getenv("CE_FORKTWOWAY") && g_open) ForkTwoWayAll(getenv("CE_FORKTWOWAY"));   /* (every fork's roads both ways) */   /* (a fork's last pieces: A's right painted as B's) */
    if (getenv("CE_PCHNOTES12") && g_open) SamplePchNotes12(getenv("CE_PCHNOTES12"));   /* (Pacific Highway: the hill in at 1274..1399, fork B's right at the sea - editor notes 2026-12-07) */
    if (getenv("CE_PCHNOTES11") && g_open) SamplePchNotes11(getenv("CE_PCHNOTES11"));   /* (Pacific Highway: the left cliffs 1918..2300 steeper - note 1946) */
    if (getenv("CE_PCHNOTES10") && g_open) SamplePchNotes10(getenv("CE_PCHNOTES10"));   /* (Pacific Highway: the hill seen from 1642 made gradual) */
    if (getenv("CE_PCHLEFTWIDE") && g_open) SamplePchLeftWide(getenv("CE_PCHLEFTWIDE"));   /* (Pacific Highway 766 / 855: the left's ground further out) */
    if (getenv("CE_PCHHILL") && g_open) SamplePchHill(getenv("CE_PCHHILL"));   /* (Pacific Highway 931: the hill behind the huts runs on) */
    if (getenv("CE_PCHNOTES16") && g_open) SamplePchNotes16(getenv("CE_PCHNOTES16"));   /* (Pacific Highway's forks: inner rails off, their first pieces' beach) */
    if (getenv("CE_PCHNOTES17") && g_open) SamplePchNotes17(getenv("CE_PCHNOTES17"));   /* (Pacific Highway's forks: outer sides fallen onto the verge, blended back) */
    if (getenv("CE_LEFTRAISE") && g_open) {   /* "<a> <b> <add> [path]" (user note 2026-12-14 Pacific Highway 4374 "can you make the p2,p3 hill here taller so you cant see the terrain hole
                                                 here"): road A's left P2 (P3 joins it) of pieces a .. b raised by add, eased in over 8 pieces at each end; add 0: only logged */
        int a = 0, b = 0, k, n = 0; double D = 0; char path[300] = ""; sscanf(getenv("CE_LEFTRAISE"), "%d %d %lf %299[^\n]", &a, &b, &D, path);
        g_noRedraw = 1; TerrBegin(); g_half = 0;
        for (k = a; k <= b && k < g_c.n; k++) { double w = (double)(k - a < b - k ? k - a : b - k) / 8.0; int d;
            if (w > 1) w = 1; if (!VtxOk(k, 0, 4)) { LOG("leftraise: %d not terrain", k); continue; }
            LOG("leftraise: %d P0 %.0f P1 %.0f P2 %.0f (road %.0f)", k, VtxGet(k, 0, 2), VtxGet(k, 0, 3), VtxGet(k, 0, 4), g_c.frame ? g_c.frame[k].y : 0);
            d = (int)floor(D * w + 0.5); if (!d || !TerrRec(k)) continue;
            VtxAdd(k, 0, 4, d); BlockSync(k); n++; }
        TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
        LOG("leftraise: %d pieces raised by up to %.0f: saved as %s: %d", n, D, path, path[0] && n ? SaveRrcTo(path) : -1); }
    if (getenv("CE_LEFTFILL") && g_open) {   /* "<a> <b> <src> [path]": road A's left P0 .. P2 of pieces a .. b made piece src's (a notch in a hill filled - user note 2026-12-14 Pacific
                                                Highway 4374: 4381 .. 4385 lay flat, 0 / 0 / 0, between 73 / 688 / 662 either side: the terrain hole seen past the hill) */
        int a = 0, b = 0, src = 0, k, v, n = 0; char path[300] = ""; sscanf(getenv("CE_LEFTFILL"), "%d %d %d %299[^\n]", &a, &b, &src, path);
        g_noRedraw = 1; TerrBegin(); g_half = 0;
        if (src >= 0 && src < g_c.n && VtxOk(src, 0, 4)) for (k = a; k <= b && k < g_c.n; k++) { if (!VtxOk(k, 0, 4) || !TerrRec(k)) continue;
            for (v = 2; v <= 4; v++) { int d = (int)floor((VtxGet(src, 0, v) - VtxGet(src, 0, 0)) - (VtxGet(k, 0, v) - VtxGet(k, 0, 0)) + 0.5); if (d) VtxAdd(k, 0, v, d); }
            BlockSync(k); n++; LOG("leftfill: %d P0 %.0f P1 %.0f P2 %.0f", k, VtxGet(k, 0, 2), VtxGet(k, 0, 3), VtxGet(k, 0, 4)); }
        TerrEnd(); g_noRedraw = 0; Redraw(); g_dirty = 1;
        LOG("leftfill: %d pieces from %d: saved as %s: %d", n, src, path, path[0] && n ? SaveRrcTo(path) : -1); }
    if (getenv("CE_PCHNOTES18") && g_open) SamplePchNotes18(getenv("CE_PCHNOTES18"));   /* (Pacific Highway 845: the left's field raised - no beach seen through it) */
    if (getenv("CE_PCHNOTES19") && g_open) SamplePchNotes19(getenv("CE_PCHNOTES19"));   /* (Pacific Highway 1536 billboard off the road, 1542 notch in the left hill filled) */
    if (getenv("CE_PCHJOIN") && g_open) SamplePchJoin(getenv("CE_PCHJOIN"));
    if (getenv("CE_PCHNOTES20") && g_open) SamplePchNotes20(getenv("CE_PCHNOTES20"));   /* (Pacific Highway: farm objects off the beaches, 1614 hay to B's left, the 1700 join eased) */
    if (getenv("CE_SIDEDUMP") && g_open) SideDump(getenv("CE_SIDEDUMP"));
    if (getenv("CE_PCHNOTES9") && g_open)SamplePchNotes9(getenv("CE_PCHNOTES9"));   /* (Pacific Highway: the "gap here" notes of 2026-12-06 - the hills eased) */
    if (getenv("CE_PCHRAILS") && g_open) SamplePchRails(getenv("CE_PCHRAILS"));   /* (Pacific Highway: guard rails on the turns beside the sea on the right - user 2026-12-07) */
    if (getenv("CE_TUNNEL") && g_open) SampleTunnel(getenv("CE_TUNNEL"));   /* ("<a> <b> <path>": a tunnel over the wall pieces a..b, as the course's others) */
    if (getenv("CE_FORKSMOOTH") && g_open) SampleForkSmooth(getenv("CE_FORKSMOOTH"));   /* (every fork's B curves smoothed, saved there) */
    if (getenv("CE_BSMOOTH") && g_open) SampleBSmooth(getenv("CE_BSMOOTH"));   /* (one stretch of a fork's B smoothed, its turn and place kept) */
    if (getenv("CE_ASMOOTH") && g_open) SampleASmooth(getenv("CE_ASMOOTH"));   /* (one stretch of road A smoothed, its turn and place kept) */
    if (getenv("CE_BPAINT") && g_open) SampleBPaint(getenv("CE_BPAINT"));   /* (a ground picture on a stretch of a fork's B) */
    if (getenv("CE_PCHNOTES8") && g_open) SamplePchNotes8(getenv("CE_PCHNOTES8"));   /* (Pacific Highway: the game notes of 2026-12-06 - the guard rail at 1307) */
    if (getenv("CE_PCHNOTES7") && g_open) SamplePchNotes7(getenv("CE_PCHNOTES7"));   /* (Pacific Highway: the notes of 2026-12-06 - after CE_PCHCOAST) */   /* (Pacific Highway: the coast on the right from a piece on) */   /* (Pacific Highway: the notes of 2026-12-05, saved there) */
    if (getenv("CE_PCHNOTES") && g_open) SamplePchNotes(getenv("CE_PCHNOTES"));   /* (Pacific Highway: the notes of 2026-11-29, saved there) */
    if (getenv("CE_SIERRA5") && g_open) { int k; SampleSierra5(); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("sierra5: saved as %s: %d", getenv("CE_SIERRA5"), SaveRrcTo(getenv("CE_SIERRA5"))); }   /* (the notes of 2026-11-30 02:08 on - saved there) */
    if (getenv("CE_SIERRA4") && g_open) { int k; SampleSierra4(); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("sierra4: saved as %s: %d", getenv("CE_SIERRA4"), SaveRrcTo(getenv("CE_SIERRA4"))); }   /* (the notes of 2026-11-30 on the saved course - saved there; NOT idempotent) */
    if (getenv("CE_SIERRA3") && g_open) { int k; SampleSierra3(); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("sierra3: saved as %s: %d", getenv("CE_SIERRA3"), SaveRrcTo(getenv("CE_SIERRA3"))); }
    if (getenv("CE_SIERRA2") && g_open) { int k; SampleSierra2(); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("sierra2: saved as %s: %d", getenv("CE_SIERRA2"), SaveRrcTo(getenv("CE_SIERRA2"))); }   /* (the notes of 2026-11-27 evening on the saved course - saved there; NOT idempotent) */
    if (getenv("CE_GRAVELVERGE") && g_open) { int k; SampleVergeGravel(0, g_c.n); for (k = 0; k < g_c.n; k++) BlockSync(k); g_dirty = 1; LOG("verge gravel: saved as %s: %d", getenv("CE_GRAVELVERGE"), SaveRrcTo(getenv("CE_GRAVELVERGE"))); }   /* (the saved course's verges gravel, saved there) */
    HBarToggle();   /* (Heights and Widths: always shown) */
    if (getenv("CE_TESTTOOL")) { BlockSet(atoi(getenv("CE_TESTTOOL"))); }   /* (tests: a tool on - 5 Raise, 6 Lower, 7 Level) */
    if (getenv("CE_TESTNOGRID")) { g_grid = 0; SendMessageA(g_gridChk, BM_SETCHECK, BST_UNCHECKED, 0); }   /* (tests: no grid) */
    if (getenv("CE_TESTCLEAN")) { g_grid = g_showVtx = g_showText = g_showMarks = 0; SendMessageA(g_gridChk, BM_SETCHECK, BST_UNCHECKED, 0); SendMessageA(g_vtxChk, BM_SETCHECK, BST_UNCHECKED, 0); SendMessageA(g_textChk, BM_SETCHECK, BST_UNCHECKED, 0); if (g_marksChk) SendMessageA(g_marksChk, BM_SETCHECK, BST_UNCHECKED, 0); }   /* (tests: the view alone - no grid, points, labels, fields) */
    if (getenv("CE_TESTGB")) { const char *gp = getenv("CE_TESTGB"); if (getenv("CE_TESTHALF")) g_half = 1;   /* (tests: CE_TESTHALF=1 - painted on carriageway B) */
        while (gp && *gp) { int cat = 2, item = 0, k = 0, side = 0, cell = 0, cnt = 1, i, lane = -1; char spec[120]; const char *sc = strchr(gp, ';');   /* (several: ";" between) */
        sprintf(spec, "%.*s", sc ? (int)(sc - gp) : 100, gp); gp = sc ? sc + 1 : NULL;   /* (tests) "<category> <block item> <piece> <side> <cell> [pieces [lane]]": that block painted there */
        if (sscanf(spec, "%d %d %d %d %d %d %d", &cat, &item, &k, &side, &cell, &cnt, &lane) >= 5) { char nm[40] = ""; LVITEMA it;
            {   int L = cat == 5 ? 5 : cat == 2 ? 0 : cat == 3 ? 2 : cat == 4 ? 3 : cat == 1 ? 4 : 1;   /* (category 0 Road, 1 Curbs, 2 Ground, 3 Buildings, 5 Walls, 4 Footpaths) */
                g_bFill = -1; BlocksFill();
                { const char *bar = strchr(spec, '|'); static char gbn[40]; if (bar) { sprintf(gbn, "%.39s", bar + 1); SetEnvironmentVariableA("CE_TESTGBNAME", gbn); _putenv_s("CE_TESTGBNAME", gbn); } }   /* (tests: "...|NAME" - this entry's block by name) */
                if (item < 0 && getenv("CE_TESTGBNAME")) { int j, nb = ListView_GetItemCount(g_blk[L]); for (j = 0; j < nb; j++) { char b2[40] = ""; LVITEMA gi; memset(&gi, 0, sizeof gi); gi.pszText = b2; gi.cchTextMax = 40; SendMessageA(g_blk[L], LVM_GETITEMTEXTA, (WPARAM)j, (LPARAM)&gi);   /* (tests: item -1 = the block of that name) */
                    if (!strcmp(b2, getenv("CE_TESTGBNAME"))) { item = j; break; } }
                    if (item < 0) LOG("test gb: no block \"%s\" among %d in list %d", getenv("CE_TESTGBNAME"), nb, L); }
                BlockChoose(L, item, 0);
                memset(&it, 0, sizeof it); it.mask = LVIF_TEXT; it.iItem = item; it.pszText = nm; it.cchTextMax = 40; ListView_GetItem(g_blk[L], &it); }
            if (getenv("CE_TESTHALF")) g_half = 1;   /* (again: choosing the block put it back) */
            TerrBegin(); g_pickLane = lane; for (i = 0; i < cnt && k + i < g_c.n; i++) PicPaintAt(k + i, side + 1, cell); g_pickLane = -1; TerrEnd();
            { int f = -1, f2 = -1, ok; double fh = 0; ok = C3_BandFacade(&g_ra, &g_c.piece[k].halfA, k, 0, side, &f, &fh); C3_FacPick(&g_ra, k, 0, side, &f2);
              LOG("test gb: band facade %d tex %d (%s) height %.0f; picked %d; fac %x set %d bld %d code %x", ok, f, f >= 0 ? g_ra.tex[f].name : "-", fh, f2, g_ra.ext[k].fac[0][side], g_ra.ext[k].facSet[0][side], g_ra.ext[k].bld[0][side], g_ra.ext[k].bldCode[0][side]); }
            LOG("test gb: category %d block %d (%s) on pieces %d..%d side %d cell %d: kind %d, sides %d / %d, buildings from %d, cell value %x; %s", cat, item, nm, k, k + cnt - 1, side, cell,
                Sec(k, g_half)->kind, C3_SideKind(&g_ra, Sec(k, g_half), k, g_half && g_c.piece[k].layout == 2, 0), C3_SideKind(&g_ra, Sec(k, g_half), k, g_half && g_c.piece[k].layout == 2, 1), g_ra.ext[k].bld[g_half && g_c.piece[k].layout == 2][side],
                cell >= 0 && cell <= 6 ? *CellVal(&g_ra.ext[k], g_half && g_c.piece[k].layout == 2, side, cell, &(unsigned short *){0}) : 0, g_status);   /* (the half painted: CE_TESTHALF) */
            if (getenv("CE_TESTSAVEAS") && !gp) LOG("test gb: saved as %s: %d", getenv("CE_TESTSAVEAS"), SaveRrcTo(getenv("CE_TESTSAVEAS"))); } } }   /* (tests: the course with it, for the game) */

    if (getenv("CE_TESTCAM")) { float s, u;   /* (tests: "yaw pitch distance [s u]" of the 3D camera - s u: the point it orbits, as a note's camera) */
        if (sscanf(getenv("CE_TESTCAM"), "%f %f %f %f %f", &g_yaw, &g_pitch, &g_dist, &s, &u) == 5) { g_camFor = g_focus; g_camS = s; g_camU = u; }
        if (getenv("CE_TESTCAMB")) { g_half = 1; SendMessageA(g_half2, BM_SETCHECK, BST_CHECKED, 0); } }   /* (tests: CE_TESTCAMB=1 - the camera on carriageway B, a note taken with "Edit split road B" ticked) */
    if (getenv("CE_NOOVERLAY")) {   /* (tests: the 3D view bare - no grid, vertex points or labels: cam_shots -Bare) */
        g_grid = 0; g_showVtx = 0; g_showText = 0;
        SendMessageA(g_gridChk, BM_SETCHECK, BST_UNCHECKED, 0); SendMessageA(g_vtxChk, BM_SETCHECK, BST_UNCHECKED, 0); SendMessageA(g_textChk, BM_SETCHECK, BST_UNCHECKED, 0); }
    if (getenv("CE_TESTGRID")) BlockSet(atoi(getenv("CE_TESTGRID")));   /* (tests: a block chosen - its grid shown) */
    if (getenv("CE_TESTHOVER")) sscanf(getenv("CE_TESTHOVER"), "%d %d", &g_hx, &g_hy);   /* (tests: the mouse there) */
    if (getenv("CE_TESTBLOCK")) { int k = 0, side = 0, band = 0, b = 0, tk, cnt = 1, i;   /* (tests) "<piece> <side 0/1> <band -1..2> <block 1/2> [pieces]": the block painted there */
        if (sscanf(getenv("CE_TESTBLOCK"), "%d %d %d %d %d", &k, &side, &band, &b, &cnt) >= 4 && k < 0) for (k = g_c.start + 1; k < g_c.n - 1 && g_c.piece[k].halfA.kind != SEC_PROFILE; k++) ;   /* (-1: the first terrain piece) */
        if (k >= 0 && k < g_c.n) { const RoadSection *s = &g_c.piece[k].halfA;
            tk = s->kind; BlockSet(b); TerrBegin(); for (i = cnt - 1; i >= 0; i--) if (k + i < g_c.n) BlockPaintAt(k + i, side + 1, band);
            if (getenv("CE_TESTBLOCK2")) { int k2 = 0, s2 = 0, b2 = 0, bl2 = 0, c2 = 1;   /* (a second block after it, the same form) */
                if (sscanf(getenv("CE_TESTBLOCK2"), "%d %d %d %d %d", &k2, &s2, &b2, &bl2, &c2) >= 4) { BlockSet(bl2); for (i = 0; i < c2 && k2 + i < g_c.n; i++) BlockPaintAt(k2 + i, s2 + 1, b2); } } LOG("test block status: %s", g_status); TerrEnd(); BlockSet(getenv("CE_TESTGRID") ? atoi(getenv("CE_TESTGRID")) : 0);
            LOG("test block %d on piece %d side %d band %d: kind %d -> %d, sides %d / %d, facade height %.0f / %.0f, ground %d / %d, bands %x %x %x, buildings from band %d (code %x); %s", b, k, side, band, tk, s->kind,
                C3_SideKind(&g_ra, s, k, 0, 0), C3_SideKind(&g_ra, s, k, 0, 1), C3_FacadeH(&g_c, &g_ra, k, 0, 0), C3_FacadeH(&g_c, &g_ra, k, 0, 1), BlockTerrTex(k, 0, 0), BlockTerrTex(k, 0, 1),
                g_ra.ext[k].band[0][side][0], g_ra.ext[k].band[0][side][1], g_ra.ext[k].band[0][side][2], g_ra.ext[k].bld[0][side], g_ra.ext[k].bldCode[0][side], g_status);
            { char lb[400], *o = lb; for (i = 0; i < cnt && k + i < g_c.n; i++) o += sprintf(o, "%d:%d%c%d ", k + i, g_c.piece[k + i].halfA.kind, C3_FacadeH(&g_c, &g_ra, k + i, 0, side) > 0 ? 'F' : '-', g_ra.ext[k + i].bld[0][side]); LOG("test block pieces: %s", lb); }
            { int fac = -1; double fh = 0; C3Row r; int ok = C3_BandFacade(&g_ra, s, k, 0, side, &fac, &fh); C3_SectionAt(&g_ra, s, k, 0, 0, &r);
              LOG("test block: band facade %d tex %d height %.0f; row %s: %.0f/%.0f %.0f/%.0f %.0f/%.0f %.0f/%.0f", ok, fac, fh, side ? "right" : "left",
                  r.u[side ? 10 : 4], r.h[side ? 10 : 4], r.u[side ? 11 : 3], r.h[side ? 11 : 3], r.u[side ? 12 : 2], r.h[side ? 12 : 2], r.u[side ? 13 : 1], r.h[side ? 13 : 1]); } } }
    else if (g_testBend[0] > 0) { RECT rc; PlanXf t; int v = g_testBend[0], kp, kn, n0 = g_c.n, ck, kn2; double h0, h1, ex0, ez0, ex1, ez1, tx, tz;
        PlanBigToggle(); GetClientRect(g_planBig, &rc); g_pZoom = 3; g_pFit = 0; g_pCx = g_c.frame[v].x; g_pCz = g_c.frame[v].z; PlanView(rc, &t);
        tx = g_c.frame[v].x + g_testBend[1]; tz = g_c.frame[v].z + g_testBend[2];
        PlanNeighbours(&t, v, v, &kp, &kn, 0); h0 = g_c.frame[kn + 5].heading; ex0 = g_c.frame[n0 - 1].x; ez0 = g_c.frame[n0 - 1].z;
        if (getenv("CE_BENDLOG")) { char b[600], *o = b; int k; for (k = kp - 4; k <= kn + 2; k++) o += sprintf(o, "%d ", g_c.piece[k].halfA.curve); LOG("curves %d..%d: %s", kp - 4, kn + 2, b); }
        PlanAdd(v); PlanEditBegin(kp, kn, &v, 1, 0); PlanEditApply(g_testBend[1], g_testBend[2]); ck = g_pe.ck[1]; kn2 = g_pe.kn; PlanEditEnd();
        h1 = g_c.frame[kn2 + 5].heading; ex1 = g_c.frame[g_c.n - 1].x; ez1 = g_c.frame[g_c.n - 1].z;
        LOG("test bend: point %d moved %d,%d: pieces %d..%d -> %d..%d (%+d pieces); the point (now piece %d) off by %.0f; heading after %.5f -> %.5f; the course's end moved by %.0f",
            v, g_testBend[1], g_testBend[2], kp, kn, kp, kn2, g_c.n - n0, ck, sqrt((g_c.frame[ck].x - tx) * (g_c.frame[ck].x - tx) + (g_c.frame[ck].z - tz) * (g_c.frame[ck].z - tz)),
            h0, h1, sqrt((ex1 - ex0) * (ex1 - ex0) + (ez1 - ez0) * (ez1 - ez0)));
        if (g_testSave) { SaveRrc(); LOG("test bend: saved"); }
        if (getenv("CE_TESTUNDO")) { UndoStep(0); LOG("test bend: undone: %d pieces, the course's end at %.0f,%.0f (was %.0f,%.0f)", g_c.n, g_c.frame[g_c.n - 1].x, g_c.frame[g_c.n - 1].z, ex0, ez0);
            UndoStep(1); LOG("test bend: redone: %d pieces", g_c.n); }
        PlanInv(); }
    if (g_testTerr[0] > 0) { int k0 = g_testTerr[0], k, nt; RoadSection *s;
        SelectPiece(k0, 0); TerrBarToggle();
        g_tMd = 1; g_tSd = 3; TerrBarFill(); nt = ListView_GetItemCount(g_tTrees);
        if (nt > 0) ListView_SetItemState(g_tTrees, 0, LVIS_SELECTED, LVIS_SELECTED);
        TerrBegin(); for (k = k0; k < k0 + g_testTerr[1]; k++) TerrPaintAt(k, 1, -1); TerrEnd();
        g_tMd = 0; g_tBd = 2; TerrBarFill();
        if (ListView_GetItemCount(g_tPal) > 1) { LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = 1; ListView_GetItem(g_tPal, &it); g_tVal = (unsigned)it.lParam; }
        TerrBegin(); for (k = k0; k < k0 + g_testTerr[1]; k++) TerrPaintAt(k, 1, -1); TerrEnd();
        s = Sec(k0, 0);
        LOG("test terrain: piece %d kind %d, %d trees offered, %d pictures; forest %08x codes %02x %02x, row n %d code %02x scale %d x %d %d %d %d %d %d; band L/R P1 %04x %04x (picture %04x)",
            k0, s->kind, nt, ListView_GetItemCount(g_tPal), g_ra.ext[k0].forest[0], g_ra.ext[k0].forestCode[0][0], g_ra.ext[k0].forestCode[0][1], s->rowN, s->rowCode, s->rowScale,
            s->rowX[0], s->rowX[1], s->rowX[2], s->rowX[3], s->rowX[4], s->rowX[5], g_ra.ext[k0].band[0][0][1], g_ra.ext[k0].band[0][1][1], g_tVal);
        if (g_testSave) { SaveRrc(); LOG("test terrain: saved"); } }
    if (g_pickArg) { int fi; for (fi = 0; fi < NFLD; fi++) if (!_stricmp(g_fld[fi].name, g_pickArg)) { ListView_SetItemState(g_props, fi, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); PickOpen(fi); break; } }
    if (getenv("CE_TESTBLOCK")) { int cat = atoi(getenv("CE_TESTBLOCK")); const char *nm = strchr(getenv("CE_TESTBLOCK"), '|'); if (nm) SampleChoose(cat, nm + 1); }   /* (tests / screenshots: a block chosen, as a click on it) */
    for (;;) {
        int busy = 0;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            if (g_pick && IsWindowVisible(g_pick) && IsDialogMessageA(g_pick, &msg)) continue;   /* (the picker: Tab, Enter = Set) */
            if (msg.message == WM_KEYDOWN && msg.hwnd == g_segEdit && msg.wParam == VK_RETURN) { RaceFromSegment(); continue; }
            if ((msg.message == WM_KEYDOWN || msg.message == WM_CHAR) && msg.hwnd == g_view && (msg.wParam == 'W' || msg.wParam == 'A' || msg.wParam == 'S' || msg.wParam == 'D' || msg.wParam == 'w' || msg.wParam == 'a' || msg.wParam == 's' || msg.wParam == 'd') && GetKeyState(VK_CONTROL) >= 0) continue;   /* (WASD: the loop below) */
            if (msg.message == WM_KEYDOWN && (GetForegroundWindow() == g_main || (g_planBig && GetForegroundWindow() == g_planBig)) && msg.hwnd != g_edit) {
                int ctrl = GetKeyState(VK_CONTROL) < 0;
                if (ctrl && msg.wParam == 'S') { Save(); continue; } if (ctrl && msg.wParam == 'Z') { UndoStep(0); PropsFill(); Redraw(); continue; }
                if (ctrl && msg.wParam == 'Y') { UndoStep(1); PropsFill(); Redraw(); continue; }
                if (ctrl && msg.wParam == 'T') { TplPaste(); continue; }
                if (ctrl && msg.wParam == 'C') { SendMessageA(g_main, WM_COMMAND, ID_COPY, 0); continue; } if (ctrl && msg.wParam == 'V') { Paste(); continue; }
                if (msg.wParam == VK_F7) { PlanBigToggle(); continue; }
                if (msg.wParam == VK_ESCAPE && g_bpaint && (GetFocus() == g_view || IsChild(g_view, GetFocus()))) { BlockSet(0); continue; }   /* (Esc in the 3D view: stop painting) */
                if (msg.wParam == VK_F5) { TestDrive(GetKeyState(VK_SHIFT) < 0); continue; } if (msg.wParam == VK_F6) { SendMessageA(g_main, WM_COMMAND, ID_REGEN, 0); continue; } }
            TranslateMessage(&msg); DispatchMessageA(&msg); }
        if (g_sw) { SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_MOUSE_MOTION) { g_hx = (int)e.motion.x; g_hy = (int)e.motion.y; if (g_grid || g_showVtx || (g_bpaint >= 5 && g_bpaint <= 7) || g_bpaint == 10) busy = 1; }   /* (the grid's cell under the mouse) */
                else if (e.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) { g_hx = g_hy = -1; busy = 1; }
                if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) { SetFocus(g_view); g_lsel = 1; g_cx = (int)e.button.x; g_cy = (int)e.button.y;   /* left: choose the piece there (Shift: from the anchor) */
                    if (g_tpaint) TerrBegin(); else if (g_paint) PaintBegin();
                    if (g_tpaint && g_bpaint == 4) { int ww = 0, wh = 0, pt, cl, kb; float sc; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f;   /* (a block: a box */
                        kb = CellPickAny((int)(e.button.x * sc), (int)(e.button.y * sc), &pt, &cl);                                                                                         /*  from the cell pressed) */
                        if (kb >= 0 && pt) { g_boxOn = 1; g_boxK0 = g_boxK1 = kb; g_boxQ0 = g_boxQ1 = BoxCol(pt - 1, cl); } }
                    else ViewPick((int)e.button.x, (int)e.button.y, !g_paint && !g_tpaint && (SDL_GetModState() & SDL_KMOD_SHIFT) != 0); }
                else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) { g_lsel = 0;
                    if (g_boxOn) { g_boxOn = 0; busy = 1;
                        if (g_boxK1 == g_boxK0 && g_boxQ1 == g_boxQ0) ViewPick(g_cx, g_cy, 0);   /* (let go on the cell pressed: that cell) */
                        else { int nb = BoxEach(1); Status(nb ? "Block painted on %d cells: pieces %d..%d (Ctrl+Z: undo them all)" : "No cell in the box takes this block", nb, g_boxK0 < g_boxK1 ? g_boxK0 : g_boxK1, g_boxK0 < g_boxK1 ? g_boxK1 : g_boxK0); } }
                    if (g_tpaint) TerrEnd(); else if (g_paint) PaintEnd(); }
                else if (e.type == SDL_EVENT_MOUSE_MOTION && g_lsel && g_boxOn) { int ww = 0, wh = 0, pt, cl, kb; float sc; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f;
                    kb = CellPickAt((int)(e.motion.x * sc), (int)(e.motion.y * sc), &pt, &cl); if (kb >= 0 && pt) { g_boxK1 = kb; g_boxQ1 = BoxCol(pt - 1, cl); } busy = 1; }   /* (the box out to the cell here - off the grid: as it was) */
                else if (e.type == SDL_EVENT_MOUSE_MOTION && g_lsel && (g_paint || g_tpaint || abs((int)e.motion.x - g_cx) >= 4 || abs((int)e.motion.y - g_cy) >= 4)) { ViewPick((int)e.motion.x, (int)e.motion.y, !g_paint && !g_tpaint); busy = 1; }   /* held: the range out to here */
                else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_RIGHT) { g_drag = 1; g_dx = g_rx = (int)e.button.x; g_dy = g_ry = (int)e.button.y; SetFocus(g_view); }   /* right-drag: look round */
                else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_RIGHT) { g_drag = 0;
                    if (abs((int)e.button.x - g_rx) < 4 && abs((int)e.button.y - g_ry) < 4) {   /* (a right-click, not a look round: a terrain band's pictures) */
                        int ww = 0, wh = 0; float sc; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f; BandMenu((int)(e.button.x * sc), (int)(e.button.y * sc)); } }
                else if (e.type == SDL_EVENT_MOUSE_MOTION && g_drag) { g_yaw += (float)(e.motion.x - g_dx) * 0.006f; g_pitch += (float)(e.motion.y - g_dy) * 0.004f; if (g_pitch < -0.2f) g_pitch = -0.2f; if (g_pitch > 1.5f) g_pitch = 1.5f; g_dx = (int)e.motion.x; g_dy = (int)e.motion.y; busy = 1; }
                else if (e.type == SDL_EVENT_MOUSE_WHEEL) { g_dist *= e.wheel.y > 0 ? 0.87f : 1.15f; if (g_dist < 300) g_dist = 300; if (g_dist > 60000) g_dist = 60000; busy = 1; } } }
        if (g_open && GetForegroundWindow() == g_main && GetFocus() == g_view) {   /* WASD (the 3D view has the keyboard: click it): move the camera, Shift = 4 x */
            static LARGE_INTEGER last; LARGE_INTEGER now, fq; double dt, st, fw = 0, rt = 0;
            QueryPerformanceCounter(&now); QueryPerformanceFrequency(&fq); dt = last.QuadPart ? (double)(now.QuadPart - last.QuadPart) / fq.QuadPart : 0; last = now; if (dt > 0.1) dt = 0.1;
            if (GetAsyncKeyState('W') < 0) fw += 1; if (GetAsyncKeyState('S') < 0) fw -= 1; if (GetAsyncKeyState('D') < 0) rt += 1; if (GetAsyncKeyState('A') < 0) rt -= 1;
            if (fw || rt) { st = dt * (600 + g_dist * 0.9) * (GetAsyncKeyState(VK_SHIFT) < 0 ? 4 : 1);   /* (world units this frame: faster when far out) */
                g_camS += (fw * cos(g_yaw) - rt * sin(g_yaw)) * st / CE_L; g_camU += (fw * sin(g_yaw) + rt * cos(g_yaw)) * st;   /* (along the road / across it, from the view's yaw) */
                if (g_camS < 0.5) g_camS = 0.5; if (g_camS > g_c.n - 2.5) g_camS = g_c.n - 2.5; if (g_camU < -60000) g_camU = -60000; if (g_camU > 60000) g_camU = 60000; busy = 1; } }
        ViewerPoll();
        if (g_driveProc && WaitForSingleObject(g_driveProc, 0) == WAIT_OBJECT_0) {   /* (the test drive over: back to the editor) */
            CloseHandle(g_driveProc); g_driveProc = NULL;
            if (IsIconic(g_main)) ShowWindow(g_main, SW_RESTORE); SetForegroundWindow(g_main); Status("Test drive over - back in the editor"); }
        Render3D();   /* (the overlay for the game's picture - or the panel while the game starts) */
        {   static int vhDone; int vk, vs, vv; float t = 0.4f, ax, ay, bx, by;   /* (tests: "piece side vertex [t]" - the mouse t along that vertex's edge to the next piece) */
            if (!vhDone && g_lastOk && getenv("CE_TESTVHOV") && sscanf(getenv("CE_TESTVHOV"), "%d %d %d %f", &vk, &vs, &vv, &t) >= 3) { const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame; int ww = 0, wh = 0; float sc;
                vhDone = 1; SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f;
                if (VtxScreen(F, vk, vs, vv, &ax, &ay) && VtxScreen(F, vk + 1, vs, vv, &bx, &by)) { g_hx = (int)((ax + (bx - ax) * t) / sc); g_hy = (int)((ay + (by - ay) * t) / sc); LOG("test vhov: %d,%d", g_hx, g_hy); Render3D(); } } }
        {   static int boxDone; int b[6];   /* (tests: "k0 side0 cell0 k1 side1 cell1" - the block chosen (CE_TESTGB "... 0" paints none) painted by a box from the one cell to the other, held a moment lit first) */
            if (!boxDone && g_lastOk && getenv("CE_TESTBOX") && sscanf(getenv("CE_TESTBOX"), "%d %d %d %d %d %d", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) == 6) { static DWORD held;
                g_boxK0 = b[0]; g_boxQ0 = BoxCol(b[1], b[2]); g_boxK1 = b[3]; g_boxQ1 = BoxCol(b[4], b[5]);
                if (!held) { g_boxOn = 1; held = GetTickCount(); }
                else if (GetTickCount() - held > 10000) { int nb; boxDone = 1; g_boxOn = 0; TerrBegin(); nb = BoxEach(1); TerrEnd(); LOG("test box %d %d %d .. %d %d %d: %d cells, block cat %d; %s", b[0], b[1], b[2], b[3], b[4], b[5], nb, g_bCat, g_status); } } }
        {   static int pickN; int px, py, pp = 0, pc = -1, pk; const char *gp = getenv("CE_TESTPICK");   /* (tests: "x y;x y...": frame pixels clicked - CellPickAny, logged) */
            if (gp && g_lastOk && pickN < 8) { int i; for (i = 0; i < pickN && gp; i++) { gp = strchr(gp, ';'); if (gp) gp++; }
                if (gp && sscanf(gp, "%d %d", &px, &py) == 2) { pk = CellPickAny(px, py, &pp, &pc); LOG("test pick %d %d: piece %d side %d cell %d half %d", px, py, pk, pp, pc, g_half); }
                pickN++; } }
        {   static int cellDone; int ck, cs, cc, ci = -1; double u[4], h[4]; float pt[3], sx, sy, ax = 0, ay = 0; int q, nq = 0;   /* (tests: "piece side cell [picture]" - the mouse
                                                                                                                                  over that cell's middle, right-clicked there) */
            if (!cellDone && g_lastOk && getenv("CE_TESTCELL") && sscanf(getenv("CE_TESTCELL"), "%d %d %d %d", &ck, &cs, &cc, &ci) >= 3 && CellQuad(ck, cs, cc, u, h)) { int ww = 0, wh = 0; float sc;
                const C3Frame *F = g_half && g_vc->frameB ? g_vc->frameB : g_vc->frame; cellDone = 1;
                for (q = 0; q < 4; q++) { C3_PointF(g_vc, F, ck + 0.5, (u[q < 2 ? 0 : 3] + u[q < 2 ? 1 : 2]) * 0.5 + (q & 1 ? 1 : -1) * 0.0, (h[0] + h[1]) * 0.5 + 4, pt); if (Project(pt, &sx, &sy)) { ax += sx; ay += sy; nq++; } }
                SDL_GetWindowSize(g_sw, &ww, &wh); sc = ww > 0 && g_lastW > 0 ? (float)g_lastW / ww : 1.0f;
                if (nq) { ax /= nq; ay /= nq; g_hx = (int)(ax / sc); g_hy = (int)(ay / sc); LOG("test cell: piece %d side %d cell %d at %.0f,%.0f: u %.0f %.0f %.0f %.0f h %.0f %.0f", ck, cs, cc, ax, ay, u[0], u[1], u[2], u[3], h[0], h[1]); BandMenu((int)ax, (int)ay);
                    if (ci >= 0 && g_bmK >= 0) { int x; unsigned short *v, *vs; BandApply(ci); g_hx = g_hy = -1; ShowWindow(g_bandWin, SW_HIDE);   /* (the result seen) */ v = CellVal(&g_ra.ext[g_bmK], g_bmH, g_bmSide, g_bmBand, &vs); x = C3_CellTex(&g_ra, g_bmK, g_bmH, g_bmSide, g_bmBand);
                        LOG("test cell: menu on piece %d side %d %s, item %d -> value %x set %d, texture %d (%s)", g_bmK, g_bmSide, g_cellName[g_bmBand], ci, *v, *vs, x, x >= 0 ? g_ra.tex[x].name : "-");
                        {   int tx[14], b; char o[200], *w = o; C3_ProfileTex(&g_ra, Sec(g_bmK, g_half), g_bmK, g_bmH, tx);   /* (the side's strip: road side, P0, P1, P2, past P2) */
                            for (b = 0; b < 5; b++) { int t = g_bmSide ? tx[b == 4 ? 13 : 9 + b] : tx[b == 4 ? 0 : 4 - b]; w += sprintf(w, "%s=%s ", g_cellName[b], t >= 0 ? g_ra.tex[t].name : "-"); }
                            LOG("test cell: strip %s", o); } } } } }
        {   static int noteDone; if (!noteDone && g_lastOk && getenv("CE_TESTNOTE")) { noteDone = 1; NoteDraw(); LOG("test note: %s", g_status); } }   /* (tests: a note drawn on) */
        {   static int menuDone; int mx, my; if (!menuDone && g_lastOk && getenv("CE_TESTMENU") && sscanf(getenv("CE_TESTMENU"), "%d %d", &mx, &my) == 2) { int it = -1, tx[14];   /* (tests: a right-click there [, picture it clicked]) */
                menuDone = 1; BandMenu(mx, my); sscanf(getenv("CE_TESTMENU"), "%*d %*d %d", &it);
                if (g_bmK >= 0) LOG("test menu: piece %d side %d %s", g_bmK, g_bmSide, g_cellName[g_bmBand]);
                if (it >= 0 && g_bmK >= 0) { int x; unsigned short *v, *vs; BandApply(it); v = CellVal(&g_ra.ext[g_bmK], g_bmH, g_bmSide, g_bmBand, &vs); x = C3_CellTex(&g_ra, g_bmK, g_bmH, g_bmSide, g_bmBand); (void)tx;
                    LOG("test menu: item %d -> value %x set %d, texture %d (%s)", it, *v, *vs, x, x >= 0 ? g_ra.tex[x].name : "-"); } } }
        if (busy3D) { busy3D = 0; busy = 1; }   /* (the progress bar moving: no waiting) */
        if (!busy) MsgWaitForMultipleObjects(0, NULL, FALSE, 30, QS_ALLINPUT); }
done:
    ViewerStop();
    if (g_log) fclose(g_log);
    return 0; }
