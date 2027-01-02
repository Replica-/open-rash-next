/* GPU renderer, game side (every race; not part of the original game).
 *
 * The frame driver (frame_draw.c) does not rasterise the world into the 8-bit frame: every draw node goes to the shim's GPU renderer
 * (RR_GpuQuad, src\platform\gpu_api.h) with its sub-pixel vertices, texture coordinates and the texture's whole mip chain, in the game's painter's order.
 * The shim draws them at the window's own resolution with perspective-correct, filtered textures and lays the game's HUD over them.  Everything the
 * game decides (what is drawn, where, with which texture, in which order) is unchanged, and so is the game state: only the pixels are made elsewhere.
 *
 * Also here: the perspective model for draw distances beyond the original 33 road segments.  The game projects everything as
 * offset * scale(depth), scale read from the table tbl_perspectiveScale (depth in 1/256 segment, entry = depth / 2, 128 entries per segment, 34 segments).  Near
 * the camera the table is a true perspective curve (about K / (i - 143)); further out it flattens towards ~1400 and never reaches 0, and past 34 segments
 * the original read unrelated data.  For longer views the table is kept for the first 8 segments and continued by K / (i - c), matched in value and slope
 * there, so the road keeps shrinking towards the horizon (rr_ScaleFar, used through RR_SCALE in scale_model.h).
 */
#include "../rr.h"
#include "../data/records.h"
#include "../platform/gpu_api.h"
#include "../race/rider_slots.h"
RR_DATA(int, g_riderCount);

RR_DATA(int, g_fbOffsetX);            /* frame buffer x / y offset of that origin */
RR_DATA(int, g_fbOffsetY);

int rr_gpuRace;                        /* this race's world is drawn by the GPU renderer */
int rr_farModel;                       /* 1 = the scale table is continued by rr_ScaleFar (draw distance > 33 segments) */

static void (__stdcall *g_gpuQuad)(const RrGpuQuad *);
static void (__stdcall *g_gpuProgress)(const RrCourseProgress *);   /* course map (shim) */
static void (__stdcall *g_gpuBegin)(unsigned char *, int, int, int, const int *);

/* start of every race (rr_RaceSetup), after the shim chose the frame width */
void rr_GpuRaceBegin(void)
{
    HMODULE sh = GetModuleHandleA("rrddraw.dll");
    int (__stdcall *on)(void) = sh ? (int (__stdcall *)(void))GetProcAddress(sh, "RR_GpuRace") : 0;
    g_gpuQuad = sh ? (void (__stdcall *)(const RrGpuQuad *))GetProcAddress(sh, "RR_GpuQuad") : 0;
    g_gpuBegin = sh ? (void (__stdcall *)(unsigned char *, int, int, int, const int *))GetProcAddress(sh, "RR_GpuSceneBegin") : 0;
    g_gpuProgress = sh ? (void (__stdcall *)(const RrCourseProgress *))GetProcAddress(sh, "RR_GpuCourseProgress") : 0;
    rr_gpuRace = on && g_gpuQuad && g_gpuBegin && on();
}

/* ---------------------------------------------------------------- far perspective model */
#define FAR_I0 1024                    /* table entry where the model takes over (8 segments) */
static double g_farK, g_farC;

void rr_FarModelInit(int on)
{
    const int *t = &(*(int *)&rec_ShadoC.tbl_perspectiveScale);
    double s0 = t[FAR_I0], slope = (t[FAR_I0 + 32] - t[FAR_I0 - 32]) / 64.0, d = s0 / -slope;
    g_farC = FAR_I0 - d;               /* s(i) = K / (i - c) with s(I0) = s0 and s'(I0) = slope */
    g_farK = s0 * d;
    rr_farModel = on;
}

int __fastcall rr_ScaleFar(unsigned depth)
{
    int d = (int)depth, i;
    if (d < 0) d = 0;                  /* "negative" depths (behind the camera): the table's nearest value */
    i = d >> 1;
    if (i < FAR_I0) return (&(*(int *)&rec_ShadoC.tbl_perspectiveScale))[i];
    return (int)(g_farK / ((double)d * 0.5 - g_farC));
}

/* ---------------------------------------------------------------- frame driver -> GPU */
/* course map (road_build.c builds it): where the riders are - their distances to the finish line, which the game keeps up to date in rider + 0x1f8
   (24.8 units, 856 per hundredth of a mile; the player's rider is g_playerRider + 0x2fc, the others hang off the 15 rider slots tbl_riders1..) */
RR_DATA(int, g_playerRider);
RR_DATA(int, g_copRider);
int rr_ArsenalIsTarget(int o, int *done);   /* race\arsenal.c: the bounty's target */
const char *rr_ArsenalTargetName(void);
void rr_ArsenalHud(RrCourseProgress *p);   /* race\arsenal.c: the Big Game item HUD */
unsigned __fastcall rr_RiderRankSweep(int rider);   /* race\rankings.c: the rider's colour row = its gang's leader (1..8) */
/* the VR Goggles charm: rider object o's label - its record (the 3D pass's id), health percent, gang; the list in order of the distance to the player along the road,
   nearest first (world3d.inc labels the first RRV_SHOWN in the picture) */
static void VrAdd(RrCourseProgress *p, int *o, int gang)
{
    int mx = o[0x2ec / 4], cur = o[0x2f0 / 4], hp = mx > 0 ? cur * 100 / mx : 100; unsigned id = (unsigned)o[0x2fc / 4];
    if (!id || o == (int *)g_playerRider || p->vrN >= RRV_MAX || o[0x2f4 / 4] != 0) return;   /* (off his bike: not listed until he is back on it, the next nearest instead - user 2026-12-24) */
    if (hp < 0) hp = 0; if (hp > 100) hp = 100;
    {   static int dist[RRV_MAX]; int k = p->vrN++, d = o[0x1c / 4] - *(int *)(g_playerRider + 0x1c); if (d < 0) d = -d;
        for (; k > 0 && dist[k - 1] > d; k--) { dist[k] = dist[k - 1]; p->vrId[k] = p->vrId[k - 1]; p->vrHp[k] = p->vrHp[k - 1]; p->vrGang[k] = p->vrGang[k - 1]; }
        dist[k] = d; p->vrId[k] = id; p->vrHp[k] = hp; p->vrGang[k] = gang; }
}
/* assassin k (0 / 1) is busy with one of the wingmen: no marker, no dot on the map (user, 2026-12-29 "if they are being engaged by wingmen then you dont need to see the indicators
   anymore"); held 0.7 s, so a marker does not flicker as the two drift apart and together */
static int AssEngaged(int k)
{
    extern int rr_assBike[2]; int rr_FightsWingman(int o); static int who[2]; static DWORD at[2]; int b = rr_assBike[k]; DWORD now = GetTickCount();
    if (!b || b != who[k]) { who[k] = b; at[k] = now - 5000; }
    if (b && rr_FightsWingman(b)) at[k] = now;
    return b && now - at[k] < 700;
}
static void CourseProgress(void)
{
    RrCourseProgress p;
    int *player, i, vrOn;
    if (!g_gpuProgress || !g_playerRider) return;
    player = *(int **)(g_playerRider + 0x2fc);
    if (!player) return;
    p.player = player[0x1f8 / 4] / 256.0f;
    p.miles = player[0x1f8 / 4] / 85600.0f;
    p.nRivals = 0;
    p.target = -1; p.targetDone = 0; p.targetName[0] = 0; p.targetChar = 0;
    { int rr_WingInfo(int k, int *metres, int *hp, float *dx); int k; for (k = 0; k < 3; k++) { int m = 0, hp = 0; if (rr_WingInfo(k, &m, &hp, &p.wingDx[k])) { extern int rr_wingBike[3]; p.wingHp[k] = hp; p.wingM[k] = m; p.wingId[k] = (unsigned)((int *)rr_wingBike[k])[0x2fc / 4]; } else { p.wingHp[k] = -1; p.wingM[k] = 0; p.wingId[k] = 0; } } }
    { void rr_JobsHud(RrCourseProgress *p); rr_JobsHud(&p); }
    rr_ArsenalHud(&p); p.cop = -1; p.ass[0] = p.ass[1] = -1; vrOn = p.vrN != 0; p.vrN = 0; if (!vrOn) p.btN = 0;   /* (the bounties' crosshairs: the goggles show them) */
    for (i = 1; i < RrFieldN() && p.nRivals < 64; i++) {   /* (every slot, the police last, then the second police rider: race\rider_slots.c) */
        int *o = (int *)RrRiderAt(i), *r, done;
        if (!o) continue;
        r = (int *)o[0x2fc / 4];
        if (!r || r == player) continue;
        if (rr_ArsenalIsTarget((int)o, &done)) { p.target = p.nRivals; p.targetDone = done; lstrcpynA(p.targetName, rr_ArsenalTargetName(), sizeof p.targetName); { int rr_ArsenalTargetChar(void); p.targetChar = rr_ArsenalTargetChar(); } }
        if (i >= g_riderCount - 1) { float dn = r[0x1f8 / 4] / 256.0f - p.player, dc = p.cop >= 0 ? p.rival[p.cop] - p.player : 0; if (dn < 0) dn = -dn; if (dc < 0) dc = -dc; if (p.cop < 0 || dn < dc) p.cop = p.nRivals; }   /* (the police: the last slot, the second police rider past it - the nearer one) */
        if (vrOn) VrAdd(&p, o, RrCopBike((int)o) ? RRV_COP : rr_GangOf(i) ? rr_GangOf(i) : RrPlayerColourRow());   /* (no gang of his own: the leader of the player's, by his symbol) */
        p.rival[p.nRivals++] = r[0x1f8 / 4] / 256.0f;
    }
    if (vrOn) { extern int rr_wingBike[3], rr_assBike[2]; int k; for (k = 0; k < 3; k++) if (rr_wingBike[k]) VrAdd(&p, (int *)rr_wingBike[k], RRV_OWN); for (k = 0; k < 2; k++) if (rr_assBike[k]) VrAdd(&p, (int *)rr_assBike[k], RRV_ASS); }
    if (p.ascanner) {   /* the assassin scanner's dots (user 2026-12-20): the assassins ride in slots of their own, past the field */
        extern int rr_assBike[2]; int k;
        for (k = 0; k < 2; k++) if (rr_assBike[k] && p.nRivals < 64 && !AssEngaged(k)) { int *r = (int *)((int *)rr_assBike[k])[0x2fc / 4]; if (r) { p.ass[k] = p.nRivals; p.rival[p.nRivals++] = r[0x1f8 / 4] / 256.0f; } }
    }
    p.chN = 0; p.meId = (unsigned)player;
    if (p.scanner) {   /* the scanner's markers for whoever is behind him (ddraw\gpuscene.inc GpuChaserHud) */
        extern int rr_cop2, rr_assBike[2]; int c[4], k; c[0] = g_copRider; c[1] = rr_cop2; c[2] = rr_assBike[0]; c[3] = rr_assBike[1];
        for (k = 0; k < 4; k++) { int *o = (int *)c[k], *me = (int *)g_playerRider;
            if (!o || !o[0x2fc / 4] || (k >= 2 && AssEngaged(k - 2))) continue;
            p.chId[p.chN] = (unsigned)o[0x2fc / 4]; p.chKind[p.chN] = k >= 2; p.chM[p.chN] = (int)((double)(me[0x1c / 4] - o[0x1c / 4]) * 1609.0 / 85600.0); p.chDx[p.chN] = (o[0x28 / 4] - me[0x28 / 4]) / 16; p.chN++; }
    }
    g_gpuProgress(&p);
}

/* the frame driver locked the frame buffer for this frame: the sky panorama is in it, no world polygon yet */
void rr_World3DFrame(void);   /* world3d_feed.c */
int rr_World3DObjInfo(float *yaw, float *lat, unsigned *id);   /* world3d_feed.c: what the object of the last W3_OBJ lookup is (RRO_*) */
unsigned rr_World3DObjHalf(void);   /* world3d_feed.c: its carriageway (RRQ_SPLIT | RRQ_ONB) */
unsigned rr_World3DObjMyBike(void);   /* world3d_feed.c: the player's bike left lying (RRQ_MYBIKE) */
int rr_World3DObjShadow(void);   /* world3d_feed.c: ... and whether that record is a bike's shadow */
static unsigned ObjFlags(const RrGpuQuad *g)
{
    if (g->objDepth < 0) return 0;
    return (rr_World3DObjShadow() ? RRQ_SHADOW : 0) | (g->objKind == RRO_PLAYER && ((*(int *)&rec_featureAccum1.g_inputBits) & 2) ? RRQ_BRAKE : 0) | rr_World3DObjHalf() | rr_World3DObjMyBike();
}
void rr_GpuSceneBegin(void)
{
    int clip[4];
    CourseProgress();
    rr_World3DFrame();
    unsigned char *frame = (unsigned char *)(rec_featureAccum1.g_fbOrigin - rec_featureAccum1.g_fbPitch * g_fbOffsetY - g_fbOffsetX);
    clip[0] = rec_featureAccum1.g_viewport; clip[1] = rec_featureAccum1.g_viewportTop; clip[2] = rec_featureAccum1.g_viewportRight; clip[3] = rec_featureAccum1.g_viewportBottom;
    g_gpuBegin(frame, rec_featureAccum1.g_fbPitch, rec_featureAccum1.g_viewportRight + g_fbOffsetX, 480, clip);
}

static void Clip(RrGpuQuad *g)
{
    g->clip[0] = rec_featureAccum1.g_viewport; g->clip[1] = rec_featureAccum1.g_viewportTop; g->clip[2] = rec_featureAccum1.g_viewportRight; g->clip[3] = rec_featureAccum1.g_viewportBottom;
}

/* a flat-colour polygon (billboard stand-in / the game's flat objects): vertices hv (sub-pixel) or v (integer) */
void rr_GpuFlat(const int *v, const double *hv, unsigned char colour, int world, float depth, float objDepth)
{
    RrGpuQuad g;
    int i;
    for (i = 0; i < 4; i++) {
        g.x[i] = hv ? (float)hv[i * 2] : (float)v[i * 2];
        g.y[i] = hv ? (float)hv[i * 2 + 1] : (float)v[i * 2 + 1];
        g.u[i] = g.v[i] = 0;
    }
    g.levels = 0; g.w = g.h = 0; g.pitch = 0; g.flags = 0; g.colour = colour; g.world = world; g.depth = depth; g.objDepth = objDepth; memset(g.name, 0, sizeof g.name);
    g.objKind = objDepth >= 0 ? rr_World3DObjInfo(&g.objYaw, &g.objLat, &g.objId) : (g.objYaw = g.objLat = 0, g.objId = 0, RRO_NONE);
    for (i = 0; i < RRG_MAXMIP; i++) g.bits[i] = 0;
    g.riderSprite = -1; g.riderRow = -1;
    g.objFlags = ObjFlags(&g);
    Clip(&g);
    g_gpuQuad(&g);
}

/* a textured node: v / hv = its vertices after QuadShapeClassify (shape fix + reorder, the order the rasteriser takes them in), obj = its texture object.
   Texture coordinates exactly as the frame driver hands them to the rasteriser: vertex 0 = left/top, 1 = right/top, 2 = right/bottom, 3 = left/bottom
   of the node's texture rectangle (node[2..5]), mirrored by the node's bytes +0x3d / +0x3e. */
void rr_GpuTextured(const int *node, const int *v, const double *hv, const int *obj, int world, float depth, float objDepth)
{
    RrGpuQuad g;
    int i, n;
    float l, t, r, b, x0, x1, y0, y1;
    char mx = *((const char *)node + 0x3d), my = *((const char *)node + 0x3e);
    for (i = 0; i < 4; i++) {
        g.x[i] = hv ? (float)hv[i * 2] : (float)v[i * 2];
        g.y[i] = hv ? (float)hv[i * 2 + 1] : (float)v[i * 2 + 1];
    }
    g.w = obj[8]; g.h = obj[9];        /* object dwords 8 / 9 = size of mip level 0 */
    g.pitch = 0; g.flags = (obj[3] & 2) ? RRG_KEY : 0; g.colour = -1; g.world = world; g.depth = depth; g.objDepth = objDepth; memcpy(g.name, obj + 4, sizeof g.name);   /* name: texture object words 4..5 */
    g.objKind = objDepth >= 0 ? rr_World3DObjInfo(&g.objYaw, &g.objLat, &g.objId) : (g.objYaw = g.objLat = 0, g.objId = 0, RRO_NONE);   /* (W3_OBJ just looked this record up) */
    { extern int TpJogInfo(unsigned rec); static int on = -1; char e[4]; if (on < 0) on = GetEnvironmentVariableA("RR_JOGLOG", e, sizeof e) > 0;   /* (test switch: a town jogger's place and picture's way) */
      if (on && g.objKind == RRO_NONE && (TpJogInfo(g.objId) & 2)) { void (__stdcall *dl)(const char *) = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog"); char b[120];
          if (dl) { wsprintfA(b, "jogpic %x flip %d mx %d pos %d lat %d sx %d", g.objId, TpJogInfo(g.objId), (int)mx, (int)(objDepth * 1000.0f), *(int *)(g.objId + 0x50), (int)g.x[0]); dl(b); } } }
    { extern int TpJogInfo(unsigned rec); int ji = g.objKind == RRO_NONE ? TpJogInfo(g.objId) : 0;   /* (a town jogger, the Peninsula: facing the way it runs - its pictures run
                                                                     to the left; away from the camera that is toward the road's far end (left of the screen on the road's right, right of it on
                                                                     the left), toward the camera the other way - road\debris.c g_tpFlip, bit 0: toward the camera) */
      extern int TpJogOld(void);   /* (crossing the road - road\debris.c PedestrianTick, bit 0 to the right: mirrored to the right; across (bit 2), on away from the camera along its footpath) */
      if ((ji & 2) && TpJogOld()) mx = (char)(((ji & 1) != 0) ^ (*(int *)(g.objId + 0x50) < 0));
      else if (ji & 2) mx = (char)((ji & 4) ? (*(int *)(g.objId + 0x50) >= 0) : (ji & 1) != 0); }
    for (i = 0; i < RRG_MAXMIP; i++) g.bits[i] = 0;
    g.riderSprite = -1; g.riderRow = -1;
    g.objFlags = ObjFlags(&g);
    if (obj[3] & 0x2000) {             /* rider tile: just composed into the object's 256-wide level-0 bitmap by TileCopy256, the next rider reuses it */
        g.bits[0] = *(const unsigned char **)((const char *)obj + 0x38);
        { extern const unsigned char *rr_tileSprDst; extern int rr_tileSpr;   /* (road_view.c: the HiBob sprite of that copy) */
          if (g.bits[0] == rr_tileSprDst) { g.riderSprite = rr_tileSpr; g.riderRow = *((const unsigned char *)node + 0x3c); } }
        g.w = node[4]; g.h = node[5]; g.pitch = 256; g.levels = 1; g.flags |= RRG_SNAP;
        { extern int rr_rcTrueRow; if (rr_rcTrueRow >= 0 && *((const unsigned char *)node + 0x3c) == (unsigned)rr_rcTrueRow) g.flags |= RRG_TRUECOL; }   /* (template indices: race/rider.c) */
        if (g.w <= 0 || g.h <= 0 || g.w > 256) return;
    } else {
        n = obj[0xa];                  /* mip levels; level k = { bitmap, ... } 12 bytes per level from +0x38 */
        if (n < 1) n = 1;
        if (n > RRG_MAXMIP) n = RRG_MAXMIP;
        for (i = 0; i < n; i++) g.bits[i] = *(const unsigned char **)((const char *)obj + 0x38 + i * 0xc);
        g.levels = n;
    }
    if (!g.bits[0] || g.w <= 0 || g.h <= 0) return;
    l = node[2] + 0.5f; t = node[3] + 0.5f; r = node[4] + 0.5f; b = node[5] + 0.5f;
    if (r > g.w - 0.5f) r = g.w - 0.5f;
    if (b > g.h - 0.5f) b = g.h - 0.5f;
    x0 = mx ? r : l; x1 = mx ? l : r;  /* left / right of the picture after mirroring */
    y0 = my ? b : t; y1 = my ? t : b;
    g.u[0] = x0; g.v[0] = y0;
    g.u[1] = x1; g.v[1] = y0;
    g.u[2] = x1; g.v[2] = y1;
    g.u[3] = x0; g.v[3] = y1;
    Clip(&g);
    g_gpuQuad(&g);
}
