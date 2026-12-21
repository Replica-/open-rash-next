/* road\debris.c - functions of the original's code range 0x440630-0x440b80, 0x440dd0-0x4414a0,
   regrouped from the hand ports (legacy_a.c, legacy_v.c, port_small6.c, port_small26.c, legacy_u.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include <commctrl.h>

RR_DATA(int,   g_playerRider);
RR_DATA(char,  tbl_debrisSpec);
RR_DATA(int,   tbl_debrisDrift);
RR_DATA(int *, g_debrisPool);
RR_DATA(int,   g_debrisSerial);
#define g_raceTime_as_unsigned (*(unsigned *)&rec_featureAccum1.g_raceTime)   /* the same variable with the type another part of this file uses */

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define I8(p, o)  (*(char *)((char *)(p) + (o)))

int __cdecl Random_x(void);  __pragma(comment(linker, "/alternatename:_Random_x=Random"))

void __fastcall rr_RiderPhysicsStep(int p);
int * __fastcall rr_ObjectNeighbourSearch(int *obj, unsigned mask, char ahead, int limit);

RR_REPLACE_STD(RoadObjectListFirst, rr_RoadObjectListFirst, 0);
unsigned __stdcall rr_RoadObjectListFirst(void) { return WheelMarksEnable(1); }

/* the towns' pedestrians (render\anim_cursor.c TownPeds): each one's picture code names a set slot (bits 6..7 - assets\banks.c BankEntry2); the slots are reloaded as the
   course streams in, and one spawned after the course data's own could still be about when its slot held another set - its cached pictures freed: StripCellPick / EntrySelect
   read freed memory (the Peninsula).  Each remembers its slot's set; once that is gone it is left alone - not drawn, moved or hit (given another code and its pictures built
   again, RiderPartTablesBuild / StripCellPick crashed) */
int g_tpTag = -1;   /* (TownPeds: the set id around its DebrisSpawn) */
#define TP_MAX 64
static struct { int p, slot, set, mem, flip, run, x0; } s_tp[TP_MAX]; static int s_tpN;
int TpJogOld(void) { static int old = -1; char e[4]; if (old < 0) old = GetEnvironmentVariableA("RR_OLDJOGSIDE", e, sizeof e) > 0; return old; }   /* (PedestrianTick: joggers along their footpath) */
static int TpJogRunOn(void) { static int o = -1; char e[4]; if (o < 0) o = GetEnvironmentVariableA("RR_OLDJOGRUN", e, sizeof e) > 0; return o; }   /* (PedestrianTick: a jogger across the road runs on) */
#define TP_JOGRIGHT 0x400000   /* (a jogger's heading across the road to the right - a quarter turn) */
int TpJogInfo(unsigned rec) { int i; if (!rec) return 0; for (i = 0; i < TP_MAX; i++) if (s_tp[i].p == (int)rec) return s_tp[i].flip; return 0; }   /* (render\gpu_scene.c: a town jogger's
                                                                     picture faced its way) */
int g_tpCourse;   /* (1 around a DebrisSpawn of the course data's own jogger - render\anim_cursor.c rr_ScriptRowEmit) */
int g_tpFlip;   /* (TownPeds: 1 around a DebrisSpawn whose pedestrian runs the other way - render\anim_cursor.c, the Peninsula's joggers) */
/* the towns' pedestrians' OWN copies of their picture sets (user, 2026-11-30 "Yes, try it" - pedestrians in the Highway's later towns, where the course streams no
   pedestrian set): each set a course pedestrian is spawned from is also loaded once into memory of its own (ResourceCopy into a fresh buffer, as SlotBind loads a slot),
   never reloaded or freed (a few hundred KB a set; on a later race a set of the same id from another file is told apart by its file entry).  A town pedestrian whose set
   has a copy is spawned, ticked, drawn and hit with its code's slot pointing at that copy for the call (TpIn / TpOut) - its pictures never go stale, whatever the slot holds */
RR_DATA(unsigned char *, tbl_waveSets);  RR_DATA(unsigned, tbl_waveSetBusy);  RR_DATA(unsigned, g_loaderBusy);
static void TpLog(const char *f, int a, int b, int c);
#define TP_PRIV 16
static struct { int set, off, size, mem; } s_priv[TP_PRIV]; static int s_privN;
int TpPrivMem(int set, int load)   /* the copy of set `set` (loaded now if `load` and the loader is idle), or 0 */
{   int i, outer, inner, e, mem = 0;
    if (set <= 0) return 0;
    e = (int)ResourceFind(0x46414d20, set, (int)&outer, (int)&inner);
    if (!e) return 0;
    for (i = 0; i < TP_PRIV; i++) if (s_priv[i].mem && s_priv[i].set == set && s_priv[i].off == I32(e, 8) && s_priv[i].size == I32(e, 0xc)) return s_priv[i].mem;
    if (!load || SetIfChanged((int)&g_loaderBusy, 1) != 1) return 0;   /* (the loader thread reading a set - another time) */
    TpLog("town ped: copying set %d (entry size %d) pool %d", set, I32(e, 0xc), StaticPoolGet() & 0xff);
    {   unsigned char pool = (unsigned char)StaticPoolGet(); StaticPoolSet(0);   /* (from the heap: ResourceDecode grows the buffer with realloc - a bump-pool buffer hung there) */
        FrameResourceCopy(set, (int)&mem);
        StaticPoolSet(pool); }
    GlobalGet((int)&g_loaderBusy);
    TpLog("town ped: copied set %d -> %x", set, mem, 0);
    if (!mem) return 0;
    ResourceTreeNode(mem);
    TpLog("town ped: set %d ready", set, 0, 0);
    i = s_privN++ % TP_PRIV;   /* (one pushed out stays allocated: town pedestrians may still draw from it) */
    s_priv[i].set = set; s_priv[i].off = I32(e, 8); s_priv[i].size = I32(e, 0xc); s_priv[i].mem = mem;
    return mem; }
static int TpIn(int p, unsigned *save)   /* a town pedestrian with its own set copy: its slot pointed at the copy (the slot index; -1 none, -2 the slot being loaded - skip) */
{   int i, sl; if (!s_tpN) return -1;
    for (i = 0; i < TP_MAX; i++) if (s_tp[i].p == p) break;
    if (i == TP_MAX || !s_tp[i].mem) return -1;
    sl = s_tp[i].slot;
    if ((&tbl_waveSetBusy)[sl]) return -2;
    *save = (unsigned)(&tbl_waveSets)[sl]; (&tbl_waveSets)[sl] = (unsigned char *)s_tp[i].mem;
    return sl; }
static void TpOut(int sl, unsigned save) { if (sl >= 0) (&tbl_waveSets)[sl] = (unsigned char *)save; }
static int TpStale(int p)
{   int i; if (!s_tpN) return 0;
    for (i = 0; i < TP_MAX; i++) if (s_tp[i].p == p) return !s_tp[i].mem && (&(*(int *)&rec_featureAccum1.tbl_spriteSetIds))[s_tp[i].slot] != s_tp[i].set;
    return 0; }
static void TpLog(const char *f, int a, int b, int c)
{   static int on = -1, nl; char e[4], s[120]; void (__stdcall *dl)(const char *); if (on < 0) on = GetEnvironmentVariableA("RR_PEDLOG", e, sizeof e) > 0;   /* (RR_PEDLOG=1) */
    if (on && nl < 3000 && (dl = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog")) != 0) { nl++; wsprintfA(s, f, a, b, c); dl(s); } }
static void TpNote(int r, int code)
{   int i, fr = -1;
    for (i = 0; i < TP_MAX; i++) if (s_tp[i].p == r) s_tp[i].p = 0;   /* (the pool's record used again) */
    if (g_tpTag >= 0) TpLog("town ped spawned %x code %d set %d", r, code, g_tpTag);
    if (g_tpTag < 0 || !r) return;
    for (i = 0; i < TP_MAX && fr < 0; i++) if (!s_tp[i].p) fr = i;
    if (fr < 0) fr = s_tpN % TP_MAX;
    s_tp[fr].p = r; s_tp[fr].slot = (code >> 6) & 3; s_tp[fr].set = g_tpTag; s_tp[fr].mem = TpPrivMem(g_tpTag, 0); s_tp[fr].flip = g_tpFlip; s_tp[fr].run = 0; s_tpN++; }
static void RoadsideObjectDrawBody(int p, int q);
RR_REPLACE_FAST(RoadsideObjectDraw, rr_RoadsideObjectDraw, 8);
void __fastcall rr_RoadsideObjectDraw(int p, int q)
{   unsigned sv; int sl = TpIn(p, &sv);
    if (sl == -2) return;
    RoadsideObjectDrawBody(p, q); TpOut(sl, sv); }
static void RoadsideObjectDrawBody(int p, int q)
{
    bool b = false;
    if (TpStale(p)) { static int ns; if (ns++ % 100 == 0) TpLog("town ped stale %x (%d) pieces ahead %d", p, ns, g_playerRider ? (I32(p, 0x1c) - I32(g_playerRider, 0x1c)) >> 8 : 0); return; }
    if (BankEntry2(I32(p, 0x1dc), 2, 0) && BankEntry2(I32(p, 0x1dc), 2, 1)) b = true;
    {   int i; static int nd; for (i = 0; i < TP_MAX; i++) if (s_tp[i].p == p) { if (nd++ % 300 == 0) TpLog("town ped drawn %x b %d vis %d", p, b, I8(p, 0x1e0)); break; } }
    if (I8(p, 0x1e0) == 0) {
        if (!b) return;
        RiderPartTablesBuild(p);
    }
    if (b && I8(p, 0x1e0) != 0) {
        int h;
        StripCellPick(p, q);
        if (I32(p, 0xa8)) {
            h = I32(p, 0x50);
            SpriteQueue(q, p + 0xa8, 0x200, (h + ((h >> 31) & 0xff)) >> 8, (I32(p, 0x48) >> 8) + I32(p, 0x4c), I32(p, 0x44), 1);
        }
    }
}

/* byte-reverse a dword */
RR_REPLACE_FAST(ByteSwap32, rr_ByteSwap32, 4);
unsigned __fastcall rr_ByteSwap32(unsigned v)
{
    return (v << 24) | ((v & 0xff00) << 8) | ((v >> 8) & 0xff00) | (v >> 24);
}

static void RoadsideObjectHitBody(int p);
RR_REPLACE_FAST(RoadsideObjectHit, rr_RoadsideObjectHit, 4);
void __fastcall rr_RoadsideObjectHit(int p)
{   unsigned sv; int sl = TpIn(p, &sv);
    if (sl == -2) return;
    RoadsideObjectHitBody(p); TpOut(sl, sv); }
static void RoadsideObjectHitBody(int p)
{
    int other, v, local;
    if (I8(p, 0x1e0) == 0 || TpStale(p)) return;
    if (I32(p, 0x1e8) != 2) {
        other = I32(p, 0x1a0);
        if ((I32(other, 0xc4) == 4 && (char)RiderInLaneSlots(other) != 0) ||
            ((I32(other, 0xec) < 0 ? -I32(other, 0xec) : I32(other, 0xec)) > 1000 &&
             (I32(other, 0xc4) != 8 || I32(I32(other, 0x1c4), 0x2f4) != 2))) {
            int d = I32(p, 0x1c) - rec_featureAccum1.g_camDist;
            if (d >= 0 && d <= 0x400 && (unsigned)(rec_featureAccum1.g_raceTime - I32(p, 0x200)) > 0xb4 && (v = (int)BankEntry2(I32(p, 0x1dc), 2, 2)) != 0) {
                local = (int)ByteSwap32(I32(v, 8));
                I32(p, 0x200) = rec_featureAccum1.g_raceTime;
                SfxEventQueue(0x16, (int)&local, 0);
            }
            I32(p, 0x1e8) = 2;
            AnimSetMode(p + 0x70, 3);
            AnimSetSlot(p + 0x70, -1);
            I32(p, 0x154) = 0x19;
            ObjectAccumulateSpeed(p, 0, 20000, 0);
        } else {
            I32(p, 0x1e8) = 3;
            if (I32(p, 0x210)) AnimSetMode(p + 0x70, 2);
            if (I32(p, 0x218) == 0 || (I32(p, 0x21c) != 0 && ((Random() & 7) == 0))) {
                AnimSetSlot(p + 0x70, I32(p, 0x21c) == 0 ? 1 : 5);
            } else {
                AnimSetSlot(p + 0x70, 4);
                if ((unsigned)(rec_featureAccum1.g_raceTime - I32(p, 0x200)) > 0xb4 && (v = (int)BankEntry2(I32(p, 0x1dc), 2, 3)) != 0) {
                    local = (int)ByteSwap32(I32(v, 8));
                    I32(p, 0x200) = rec_featureAccum1.g_raceTime;
                    SfxEventQueue(0x16, (int)&local, 0);
                }
            }
        }
    }
    v = I32(I32(p, 0x1a0), 0xec);
    if (I32(p, 0x1e8) != 2) {
        int s = (v + ((v >> 31) & 0xf)) >> 4;
        I32(p, 0xec) = s;
        if (s < 0) I32(p, 0xec) = 0;
        I32(p, 0x128) = ((v > 0) - 1) & 0x7f;
    }
}

RR_REPLACE_FAST(RoadsideObjectTick, rr_RoadsideObjectTick, 4);
void __fastcall rr_RoadsideObjectTick(int p)
{
    int d;
    rr_RiderPhysicsStep(p);
    d = I32(p, 0x1c8) - I32(p, 0x1c);
    if ((d < 0 ? -d : d) >= 0x200) {
        RiderScrollStep(p, d >= 0 ? d - 0x1ff : d + 0x1ff, 1);
        I32(p, 0xec) = 0;
    }
}

/* ---- debris ---- */
/* kind < 0xb: spawn a debris record (template at tbl_debrisSpec) with random lifetime; otherwise place a wreck at a random offset ahead of the player */
RR_REPLACE_FAST(DebrisSpawn, rr_DebrisSpawn, 20);
void __fastcall rr_DebrisSpawn(int kind, int a2, int a3, int a4, int a5)
{
    int base;
    if (g_playerRider == 0) base = 0;
    else                   base = I32(I32(g_playerRider, 0x2fc), 0x1c);
    {   static int on = -1; char e[4], b[160]; void (__stdcall *dl)(const char *); if (on < 0) on = GetEnvironmentVariableA("RR_DEBRISLOG", e, sizeof e) > 0;   /* (test switch RR_DEBRISLOG=1: each spawn) */
        if (on && (dl = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog")) != 0) {
            wsprintfA(b, "debris spawn kind %d id %d lat %d a4 %d piece %d", kind, a2, a3 >> 8, a4, a5 && I32(a5, 0x28) ? I32(I32(a5, 0x28), 8) >> 8 : -1); dl(b); } }
    if (kind < 0xb) {
        extern int *g_tpPool;   /* (system\core_helpers.c: a town pedestrian's record from its own pool) */
        int *r = (int *)SpawnFromTemplate((int)(g_tpTag >= 0 && g_tpPool ? g_tpPool : g_debrisPool), (int)&tbl_debrisSpec, a3, a4, a5);
        if (!r && g_tpCourse) r = (int *)SpawnFromTemplate((int)g_debrisPool, (int)&tbl_debrisSpec, a3, a4, a5);   /* (the course data's own jogger: its own pool's record when the towns' are all out) */
        if (g_tpTag >= 0 && !r) TpLog("town ped: no record (pool %x, the course's %x) kind %d", (int)g_tpPool, (int)g_debrisPool, kind);
        TpNote((int)r, a2);
        if (r != NULL) {
            int *s = r + 7;
            int *d = r + 0x72;
            int n, rnd;
            for (n = 5; n != 0; n--) *d++ = *s++;
            r[0x77] = a2;
            n = 3;
            r[0x79] = kind;
            if (a3 < 1) n = 1;
            r[0x7b] = n;
            r[0x7c] = 0;
            r[0x7d] = 0;
            *(unsigned char *)((char *)r + 0x1fd) = 1;
            r[0x80] = 0;
            rnd = (int)Random();
            r[0x7e] = base + rnd % 0x4fb1;
            r[0x7a] = 0;
            *(unsigned char *)(r + 0x78) = 0;
            *(short *)(r + 0x71) = (short)g_debrisSerial;
            g_debrisSerial++;
            r[0x82] = 0;
            r[0x83] = 0;
            r[0x84] = 0;
            r[0x85] = 0;
            r[0x86] = 0;
            r[0x87] = 0;
            r[0x88] = 0;
            r[0x1c] = 0;
            r[0x1d] = 0;
            r[0x1e] = (int)(r + 0x82);
            r[0x1f] = 0;
            *(unsigned char *)(r + 0x20) = 0xff;
            *(unsigned char *)((char *)r + 0x81) = 0;
            *(unsigned char *)((char *)r + 0x82) = 0xff;
            r[0x21] = 0;
            *(unsigned char *)(r + 0x22) = 0;
        }
    } else if (g_playerRider != 0) {
        int rx = (int)Random();
        int ry = (int)Random();
        int sec = (int)RoadChainStep(I32(g_playerRider, 0x2c), (ry % 0x81 + 0x200) * 0x10);
        ChaserSpawn(sec, (rx % 0x81 + 0x200) * 0x10);
    }
}

static void PedestrianTickBody(int *t);
RR_REPLACE_FAST(PedestrianTick, rr_PedestrianTick, 4);
void __fastcall rr_PedestrianTick(int *t)
{   unsigned sv; int sl = TpIn((int)t, &sv);
    if (sl == -2) return;
    PedestrianTickBody(t); TpOut(sl, sv); }
static void PedestrianTickBody(int *t)
{
#define B(off) (*((unsigned char *)t + (off)))
    int *anim = t + 0x70 / 4;
    int maxPos = g_playerRider ? *(int *)(*(int *)(g_playerRider + 0x2fc) + 0x1c) : 0;
    int r, has, st, tmp = 0;
    unsigned char bv = 0;
    if (TpStale((int)t)) return;   /* (a town pedestrian whose pictures are gone - TpStale) */
    if (t[0x1e8 / 4] != 2) {   /* (in front of the True 3D buildings - world3d.inc RR_PedFront: the course data's first pedestrians are spawned as the race loads, before the 3D course is
                                  there to ask (render\anim_cursor.c rr_ScriptRowEmit asks too); not one knocked flying) */
        static int (__stdcall *front)(int, int); static int lk; int x, nx;
        if (!lk) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); front = sh ? (int (__stdcall *)(int, int))GetProcAddress(sh, "RR_PedFront") : 0; lk = 1; }
        if (front && (nx = front(t[0x1c / 4], x = t[0x28 / 4] >> 8)) != x) t[0x28 / 4] += (nx - x) << 8; }
    {   int i; for (i = 0; i < TP_MAX && s_tp[i].p != (int)t; i++) ;   /* a town jogger (the Peninsula: g_tpFlip bit 1) - always running along its path, either way (bit 0), its run
                                                                     animation started once; it never stops to wait for the rider as the course's people do (user 2026-12-16 "the joggers should run
                                                                     in both directions please from left to right, and right to left just make it random") */
        if (i < TP_MAX && (s_tp[i].flip & 2) && t[0x1e8 / 4] != 2 && t[0x1e8 / 4] < 3) {
            if (!s_tp[i].run) { s_tp[i].run = 1; t[0x1e8 / 4] = 1; if (B(0x1e0)) AnimSetMode((int)anim, 5);
                if (!TpJogOld()) { s_tp[i].flip = (s_tp[i].flip & ~5) | (t[0x28 / 4] < 0 ? 1 : 0); s_tp[i].x0 = t[0x28 / 4]; }
                TpLog("town jogger %x starts at lateral %d flip %d", (int)t, t[0x28 / 4] >> 8, s_tp[i].flip); }
            if (!(s_tp[i].run++ % 30)) { TpLog("town jogger %x at lateral %d flip %d", (int)t, t[0x28 / 4] >> 8, s_tp[i].flip); TpLog("town jogger %x speed %d state %x", (int)t, t[0xec / 4], t[0x1e8 / 4] | (B(0x1e0) << 8) | (*((unsigned char *)anim + 0x11) << 16)); }   /* (state: + its animation frame << 16) */   /* (RR_PEDLOG: every 30 of its ticks) */
            if (TpJogOld()) t[0x1f0 / 4] = (s_tp[i].flip & 1) ? 0 : -0x800000;
            else {   /* across the road from the side it started on to the other (user 2026-12-17 "all joggers must run left to right side of the road, or vise versa. joggers cant start
                        on the left side and run left" - they ran along their footpath, their side-on pictures facing away from the road): bit 0 = to the right; once as far out on
                        the other side as it started (bit 2), on along that footpath, away from the camera.  RR_OLDJOGSIDE=1 along the footpath, either way at random, as before */
                if (!(s_tp[i].flip & 4) && ((s_tp[i].flip & 1) ? t[0x28 / 4] >= -s_tp[i].x0 : t[0x28 / 4] <= -s_tp[i].x0)) { s_tp[i].flip |= 4; TpLog("town jogger %x across at lateral %d flip %d", (int)t, t[0x28 / 4] >> 8, s_tp[i].flip); }
                t[0x1f0 / 4] = (s_tp[i].flip & 4) ? 0 : (s_tp[i].flip & 1) ? TP_JOGRIGHT : -TP_JOGRIGHT; }
            if ((s_tp[i].flip & 4) && !TpJogOld() && !TpJogRunOn()) {   /* across: stopped where it got to, its picture held on the frame it reached (user 2026-12-21 "once the jogger reaches
                                                                     the opposite side they should stop and freeze frame") - no speed, the animation's step never ending (render\anim_script.c
                                                                     steps on when the race time reaches + 0x14).  RR_OLDJOGRUN=1: on along the footpath, as before */
                t[0x1f4 / 4] = 0; anim[0x14 / 4] = 0x7fffffff; goto apply; }
            t[0x1f4 / 4] = 8;
            goto apply; } }
    r = (int)AiNearestOvertakeTarget((int)t);
    has = (r != -1);
    t[0x1f4 / 4] = 0;
    if (t[0x1e8 / 4] == 2) goto done;
    t[0x1f0 / 4] = (&tbl_debrisDrift)[t[0x1ec / 4]];
    st = t[0x1e4 / 4] - 4;
    if ((unsigned)st > 6) goto apply;
    switch (st) {
    case 0: t[0x1f0 / 4] = 0xff800800; goto apply;
    case 1: bv = 0xff; break;
    case 2: bv = 0x80; break;
    case 3: bv = 1; break;
    case 4: case 5: goto apply;
    case 6:
        if (B(0x1e0) && t[0x1e8 / 4] != 7) { t[0x1e8 / 4] = 7; AnimSetMode((int)anim, 6); }
        goto apply;
    }
    switch (t[0x1e8 / 4]) {
    case 0:
        B(0x1fc) = (unsigned char)SlotOffset((int)t, 0);
        if (!(t[0x208 / 4] != 0 || t[0x21c / 4] != 0 || B(0x1e0) == 0)) goto apply;
        if (t[0x1f8 / 4] >= maxPos) goto apply;
        if (!((unsigned char)Random_x() & 1)) goto apply;
        if (has) { if (r != 2) goto apply; }
        else {
            if (!(char)AiOvertakeGapOk((int)t, bv, 0)) goto apply;
            if (!(char)AiOvertakeGapOk((int)t, bv, t[0x1ec / 4] == 1 ? 1 : -1)) goto apply;
        }
        t[0x1e8 / 4] = 1;
        t[0x1f4 / 4] = t[0x208 / 4] == 0 ? 8 : 4;
        if (B(0x1e0)) AnimSetMode((int)anim, t[0x208 / 4] == 0 ? 5 : 0); else AnimSetMode((int)anim, 0);
        goto apply;
    case 1:
        if (t[0x208 / 4]) { AnimSetSlot((int)anim, 0); t[0x1f4 / 4] = 4; }
        else if (t[0x21c / 4]) { AnimSetSlot((int)anim, 5); t[0x1f4 / 4] = 8; }
        else if (!B(0x1e0)) t[0x1f4 / 4] = 4;
        else { AnimSetSlot((int)anim, 1); t[0x1f4 / 4] = 0; }
        if (!has) {
            unsigned char a = (unsigned char)SlotOffset((int)t, 0);
            if (a != B(0x1fc)) {
                a = (unsigned char)SlotOffset((int)t, 0);
                B(0x1fc) = a;
                if ((char)AiOvertakeGapOk((int)t, bv, 0)) goto apply;
                goto reset;
            }
        }
        if (!((unsigned char)Random_x() & 3) || (char)AiOvertakeGapOk((int)t, (bv >> 2) + 0x10, 0)) {
            if ((char)ObjectPastTargetMid((int)t)) {
                t[0x1e8 / 4] = 0;
                maxPos += 0xa0;
                AnimSetSlot((int)anim, 1);
                t[0x1f4 / 4] = 0;
                t[0x1f8 / 4] = maxPos;
                t[0x1ec / 4] = ((signed char)B(0x1ec) + 2) & 3;
            } else if (has && r != 2 && t[0x21c / 4]) AnimSetSlot((int)anim, 5);
            goto apply;
        }
        t[0x1e8 / 4] = 3;
        if (t[0x210 / 4]) AnimSetMode((int)anim, 2);
        if (t[0x218 / 4] && (!t[0x21c / 4] || ((unsigned char)Random_x() & 7))) {
            if (g_raceTime_as_unsigned - (unsigned)t[0x200 / 4] > 0xb4) {
                int x = (int)BankEntry2(t[0x1dc / 4], 2, 3);
                if (x) {
                    int v = (int)ByteSwap32(*(int *)(x + 8));
                    t[0x200 / 4] = g_raceTime_as_unsigned;
                    SfxEventQueue(0x16, (int)&v, 0);
                }
            }
            AnimSetSlot((int)anim, 4);
        } else if (t[0x21c / 4]) AnimSetSlot((int)anim, 5);
        goto apply;
    case 3: {
        unsigned char b = B(0x80);
        if (b == 2) goto apply;
        if (b == 4 || b == 5) {
            t[0x1e8 / 4] = b;
            AnimSetSlot((int)anim, t[0x208 / 4] ? 0 : t[0x21c / 4] ? 5 : 1);
            goto apply;
        }
        if (t[0x208 / 4]) { t[0x1e8 / 4] = 1; t[0x1f4 / 4] = 4; AnimSetMode((int)anim, 0); AnimSetSlot((int)anim, -1); goto apply; }
        if (t[0x21c / 4]) { AnimSetSlot((int)anim, 5); goto apply; }
        goto reset;
    }
    case 4:
        if (B(0x80) == 4) goto apply;
        if (t[0x208 / 4]) { t[0x1e8 / 4] = 1; t[0x1f4 / 4] = 4; AnimSetMode((int)anim, 0); AnimSetSlot((int)anim, -1); goto apply; }
        if (t[0x21c / 4]) { AnimSetSlot((int)anim, 5); goto apply; }
        goto reset;
    case 5:
        t[0x1f4 / 4] = 8;
        if (!(char)AiOvertakeGapOk((int)t, bv, 0)) goto apply;
        if (t[0x208 / 4]) { t[0x1e8 / 4] = 1; t[0x1f4 / 4] = 4; AnimSetMode((int)anim, 0); AnimSetSlot((int)anim, -1); goto apply; }
        if (t[0x21c / 4]) { AnimSetSlot((int)anim, 5); goto apply; }
        goto reset;
    default: goto apply;
    }
reset:
    t[0x1e8 / 4] = 0;
    AnimSetMode((int)anim, 1);
    AnimSetSlot((int)anim, -1);
    t[0x1f4 / 4] = 0;
apply:
    B(0x1fd) = 0;
    {   int i; for (i = 0; i < TP_MAX; i++) if (s_tp[i].p == (int)t) { if ((s_tp[i].flip & 3) == 1) { int v = (t[0x1f0 / 4] + 0x800000) & 0xffffff; t[0x1f0 / 4] = v > 0x7fffff ? v - 0x1000000 : v; }
            {   static int on = -1, nl; char e[4]; if (on < 0) on = GetEnvironmentVariableA("RR_JOGLOG", e, sizeof e) > 0;   /* (test switch: town pedestrians' way and place) */
                if (on && (nl++ % 97) == 0 && nl < 40000) { char b[200]; void (__stdcall *dl)(const char *) = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog"); if (dl) { wsprintfA(b, "jogdir %x flip %d at %d f %d %d %d %d %d %d %d %d", (int)t, s_tp[i].flip | (t[0x1f0 / 4] < 0 ? 2 : 0), t[0x134 / 4], t[0x5c / 4], t[0xec / 4], t[0x1c / 4], t[0x20 / 4], t[0x24 / 4], t[0x30 / 4], t[0x34 / 4], t[0x38 / 4]); dl(b); } } }
            break; } }   /* (a town pedestrian running the other way:
                                                                     its heading, a 24-bit angle, turned half round - g_tpFlip) */
    { int n = t[0x1f4 / 4] * 100; ObjectAccumulateSpeed((int)t, t[0x1f0 / 4], n, n); }
done:
    if (B(0x1e0)) {
        if (**(int **)(anim + 1) == 0x5252414e) { AnimScriptStep((int)anim); return; }
        B(0x1e0) = 0;
        anim[3] = 0; anim[1] = 0; anim[0] = 0;
    }
}
