/* race\physics.c - functions of the original's code range 0x438c70-0x43ae90, 0x44e710-0x44f460,
   regrouped from the hand ports (port_small40.c, port_small20.c, port_small7.c, port_small3.c, legacy_o.c, port_small22.c, port_small12.c, port_small52.c, port_small28.c, port_small39.c, port_small9.c, port_small53.c, port_small17.c, port_wallhit.c, legacy_v.c, legacy_a.c, legacy_rider.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "rider_slots.h"
#include "../data/records.h"
#include "../legacy_decls.h"
#include <mmsystem.h>
#include <string.h>
#include <stdbool.h>

RR_DATA(int,           g_playerRider);
RR_DATA(int,           g_copRider);
RR_DATA(int,           tbl_sideKinds);
RR_DATA(unsigned,      tbl_physCurve);
RR_DATA(int,           g_distanceAccum);
RR_DATA(char,          tbl_physB);
RR_DATA(char,          tbl_physC);
RR_DATA(char,          tbl_physD);
RR_DATA(char,          tbl_physGear);
RR_DATA(char,          g_demoMode);
RR_DATA(signed char,   tbl_sideSign);
RR_DATA(int,           g_ringPos);
RR_DATA(signed char,   g_negLevel);
RR_DATA(char,          g_cheatSpeed);
#define tbl_physCurve_as_int (*(int *)&tbl_physCurve)   /* the same variable with the type another part of this file uses */

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define U8(p, o)  (*(unsigned char *)((char *)(p) + (o)))
#define C8(p, o)  (*(char *)((char *)(p) + (o)))
#define I8(p, o)  (*(char *)((char *)(p) + (o)))

unsigned __fastcall RRF_SfxEventQueue (int kind, int pos, int extra);  __pragma(comment(linker, "/alternatename:@RRF_SfxEventQueue@12=SfxEventQueue"))
int __cdecl rand(void);

/* ---- rider steering / grip ---- */
/* per-frame lateral dynamics of rider o: derive the steer-limited speed `grip` from the surface row (RiderRoadBoundsClass picks it) and the lean, update the skid state (+0x164 counter, +0x278 flag bits 1/4/8/0x10), add the lateral force into +0x118 and compute the new heading (+0x60) with VectorAngle */
RR_REPLACE_FAST(RiderLateralDynamics, rr_RiderLateralDynamics, 4);
void __fastcall rr_RiderLateralDynamics(int o)
{
    unsigned char fl;
    unsigned uVar2, uVar5, uVar10;
    int iVar3, iVar4, iVar6, iVar8, iVar9, iVar11;
    char row;
    int q[6];       /* two 3-int vectors: q[0..2] and q[3..5] */

    uVar2 = RiderRoadBoundsClass(I32(o, 0x2c), I32(o, 0x28));
    row = (char)uVar2;
    iVar4 = *(int *)(&(*(char *)&rec_classFlags.tbl_physA) + row * 4);
    iVar9 = row * 4;
    if (I32(o, 0x160) == 0 || I32(o, 0x2f4) != 0) {
        iVar9 = (int)VectorAngle((int)tbl_physCurve, (int)(I32(o, 0x288) + (I32(o, 0x288) >> 0x1f & 0xffU)) >> 8);
        iVar9 = iVar9 * 0x10000;
        I32(o, 0x60) = iVar9;
        if (0x800000 < iVar9)
            I32(o, 0x60) = iVar9 + -0x1000000;
        I32(o, 0x114) = 0;
        I32(o, 0x118) = 0;
        I32(o, 0xf0) = 0;
        *(char *)(o + 0x164) = 0;
        return;
    }
    I32(o, 0x118) = 0;
    if (I32(o, 0xec) < 1)
        I32(o, 0x288) = 0;
    iVar3 = I32(o, 0x298) - I32(o, 0x18);
    I32(o, 0x298) = iVar3;
    if (iVar3 < 0)
        I32(o, 0x298) = 0;
    if (*(char *)(o + 0x164) == '\0') {
        iVar3 = I32(o, 0x298) * 0x1000;
        iVar3 = (I32(o, 0x148) - ((int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8)) * I32(o, 0x294);
    } else {
        iVar3 = I32(o, 0x298) * 0x1000;
        iVar3 = (I32(o, 0x14c) - ((int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8)) * I32(o, 0x294);
    }
    iVar4 = ((int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8) * iVar4;
    iVar4 = ((int)(iVar4 + (iVar4 >> 0x1f & 0xffU)) >> 8) * I32(o, 0x160);
    iVar4 = iVar4 + (iVar4 >> 0x1f & 0xffU);
    iVar4 = iVar4 >> 8;
    if (iVar4 < 0)
        iVar4 = 0;
    if (o == g_playerRider) {
        if (g_demoMode == '\0' && iVar4 < I32(o, 0x290) &&
            (uVar2 = (int)*(unsigned *)(o + 0x288) >> 0x1f,
             I32(o, 0x29c) <= (int)((*(unsigned *)(o + 0x288) ^ uVar2) - uVar2))) {
            *(unsigned char *)(o + 0x278) = 1;
            g_distanceAccum = g_distanceAccum + I32(o, 0x18);
            if (0x19 < g_distanceAccum) {
                q[4] = 0;
                q[5] = 0;
                q[3] = 0xfffffa00;
                q[1] = 0;
                q[2] = 0;
                q[0] = 0x400;
                RiderApplyHit(o, (int)(q + 3), (int)q, 6);
            }
        } else {
            *(unsigned char *)(o + 0x278) = 0;
            g_distanceAccum = 0;
        }
    } else {
        *(unsigned char *)(o + 0x278) = 0;
    }
    uVar2 = *(unsigned *)(o + 0x114);
    if (I32(o, 0x15c) < (int)uVar2) {
        uVar2 = uVar2 - I32(o, 0x15c);
    } else if ((int)uVar2 < 1) {
        uVar2 = (I32(o, 0xec) < 1) - 1 & uVar2;
    } else {
        uVar2 = 0;
    }
    iVar3 = I32(o, 0x288);
    q[3] = (uVar2 ^ (int)uVar2 >> 0x1f) - ((int)uVar2 >> 0x1f);
    uVar5 = ((int)(I32(o, 0xec) + (I32(o, 0xec) >> 0x1f & 0x7ffU)) >> 0xb) * (iVar3 >> 8);
    uVar10 = (int)uVar5 >> 0x1f;
    iVar8 = q[3] + ((uVar5 ^ uVar10) - uVar10);
    if (iVar4 < iVar8 && -1 < I32(o, 0xec)) {
        if ('\x01' < row) {
            iVar6 = (int)(*(int *)(&tbl_physGear + iVar9 + ((*(unsigned *)(o + 0x1c) & 0x700) >> 4)) * iVar3 +
                          (*(int *)(&tbl_physGear + iVar9 + ((*(unsigned *)(o + 0x1c) & 0x700) >> 4)) * iVar3 >> 0x1f & 0xffU)) >> 8;
            I32(o, 0x288) = iVar6;
            iVar3 = I32(o, 0x29c);
            iVar11 = iVar3;
            if (iVar3 < iVar6 || (iVar11 = -iVar3, -iVar6 != iVar3 && iVar6 <= iVar11))
                I32(o, 0x288) = iVar11;
        }
        iVar3 = (I32(o, 0x288) - I32(o, 0x28c)) * *(int *)(&tbl_physC + iVar9);
        q[0] = (int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8;
        iVar3 = *(int *)(&tbl_physB + iVar9) * I32(o, 0x288);
        row = (char)iVar8 - (char)iVar4;
        *(char *)(o + 0x164) = row;
        iVar3 = ((int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8) + q[0];
        if ('(' < row) {
            iVar9 = I32(o, 0xec) - *(int *)(&tbl_physD + iVar9);
            I32(o, 0xec) = iVar9;
            if (iVar9 < 0)
                I32(o, 0xec) = 0;
        }
        fl = *(unsigned char *)(o + 0x278);
        *(unsigned char *)(o + 0x278) = fl | 4;
        if (iVar4 < q[3]) {
            if ((int)uVar2 < 1)
                *(unsigned char *)(o + 0x278) = fl | 0x14;
            else
                *(unsigned char *)(o + 0x278) = fl | 0xc;
        }
    } else {
        *(char *)(o + 0x164) = 0;
        q[0] = iVar3;
    }
    if ((int)uVar2 < 0) {
        iVar3 = I32(o, 0x25c) * iVar3;
        iVar3 = (int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8;
    }
    I32(o, 0x118) = I32(o, 0x118) + (iVar3 >> 8);
    iVar9 = I32(o, 0x288);
    if (I32(o, 0xec) < 4000)
        iVar9 = iVar9 / 2;
    else if (8000 < I32(o, 0xec))
        iVar9 = iVar9 + ((int)(iVar9 + (iVar9 >> 0x1f & 7U)) >> 3);
    iVar9 = (int)VectorAngle((int)tbl_physCurve, (int)(iVar9 + (iVar9 >> 0x1f & 0xffU)) >> 8);
    iVar9 = iVar9 * 0x10000;
    I32(o, 0x60) = iVar9;
    if (0x800000 < iVar9)
        I32(o, 0x60) = iVar9 + -0x1000000;
}

/* ---- physics ---- */
/* speed update (+0xec): drag from the road surface class and bank, thrust from the engine, with separate limits for forward and reverse */
RR_REPLACE_FAST(RiderSpeedUpdate, rr_RiderSpeedUpdate, 4);
void __fastcall rr_RiderSpeedUpdate(int o)
{
    unsigned s;
    int speed, base, drag, thrust, grade, acc;
    s = (unsigned)((int)I32(o, 0xec) >> 31);
    speed = (int)(((unsigned)I32(o, 0xec) ^ s) - s);            /* |speed| */
    if (I32(o, 0x160) == 0) {
        speed >>= 2;
        base = 0;
    } else {
        unsigned cls = RiderRoadBoundsClass(I32(o, 0x2c), I32(o, 0x28));
        char c = (&rec_classFlags.tbl_classFlags)[cls];
        I32(o, 0x158) = (int)c;
        base = (c * speed >> 14) + I32(o, 0x154);
    }
    drag = I32(o, 0x150) * (speed >> 8) >> 8;
    I32(o, 0x15c) = drag;
    drag = drag + base;
    s = (unsigned)(I32(o, 0x118) >> 31);
    I32(o, 0x15c) = drag;
    thrust = (int)(((unsigned)I32(o, 0x118) ^ s) - s);          /* |+0x118| */
    grade = I32(o, 0xec);
    thrust = (thrust + ((thrust >> 31) & 0xf)) >> 4;
    if (-1 < grade) {
        int force = I32(o, 0x114);
        if (force > 0) { int rr_AiEdgePct(int r); int edge = rr_AiEdgePct(o); if (edge) force = force * (100 + edge) / 100; }
        if (force > 0 && o == g_playerRider) { int rr_LaunchPct(void); int lp = rr_LaunchPct(); if (lp) force = force * (100 + lp) / 100; }   /* (a perfect start: player_control.c) */   /* (the computer riders' edge: ai.c) */
        rec_roadTexStart.g_netForce = (force - drag) - thrust;
        grade += I32(o, 0x18) * rec_roadTexStart.g_netForce;
        if (grade < 1) {
            *(unsigned *)(o + 0xec) = ((unsigned)(I32(o, 0x114) < 1) - 1u) & 100;
            return;
        }
        I32(o, 0xec) = grade;
        return;
    }
    acc = thrust + drag;
    {
        unsigned sa = (unsigned)(acc >> 31);
        rec_roadTexStart.g_netForce = I32(o, 0x114) + (int)(((unsigned)acc ^ sa) - sa);
    }
    grade += I32(o, 0x18) * rec_roadTexStart.g_netForce;
    if (0 < grade) {
        I32(o, 0xec) = 0;
        return;
    }
    I32(o, 0xec) = grade;
}

/* gear/segment selector at +0x23c with hysteresis against the value at +0xec and the 16-byte threshold table at +0x1d4 / +0x1d8 */
RR_REPLACE_FAST(RiderGearSelect, rr_RiderGearSelect, 4);
void __fastcall rr_RiderGearSelect(int obj)
{
    int cur;
    if (I32(obj, 0x23c) < 7) {
        if (I32(obj, 0x23c) < 0) I32(obj, 0x23c) = 0;
    } else {
        I32(obj, 0x23c) = 6;
    }
    cur = I32(obj, 0x23c);
    if (I32(obj, cur * 0x10 + 0x1d4) < I32(obj, 0xec)) {
        I32(obj, 0x23c) = cur + 1;
        if (6 < cur + 1) { I32(obj, 0x23c) = 6; return; }
    } else if (I32(obj, 0xec) < I32(obj, cur * 0x10 + 0x1d8)) {
        I32(obj, 0x23c) = cur - 1;
        if (cur - 1 < 0) I32(obj, 0x23c) = 0;
    }
}

RR_REPLACE_FAST(RiderStepBoundary, rr_RiderStepBoundary, 12);
void __fastcall rr_RiderStepBoundary(int a, int b, char flag) { RiderSegmentCross(a, b); if (flag != 0) RiderSectionRatesBlend(a); }

/* steps the scroll offset (+0x12c / +0x130) of an object by a: a is a fixed-point (8 bit fraction) distance, moved in pieces of at most one unit through RiderStepBoundary;
 * with b == 0 only the state is probed (the accumulated offsets are not kept) */
RR_REPLACE_FAST(RiderScrollStep, rr_RiderScrollStep, 12);
void __fastcall rr_RiderScrollStep(int self, int a, int b)
{
    int *s = (int *)self, sign = 0x100, v, d, last, sub, ebp, edi, ebx;
    if (a == 0) {
        if ((char)b != 0) { s[0x130 / 4] = 0; s[0x12c / 4] = 0; }
        return;
    }
    v = s[0x1c / 4];
    d = ((v + a) >> 8) - (v >> 8);
    if (d < 0) { d = -d; sign = -0x100; }
    if (d <= 1) { RiderStepBoundary(self, a, b); return; }
    last = s[0x2c / 4];
    ebp = a < 0 ? -a : a;
    sub = ebp & 0xff;
    if (sign < 0) sub = -sub;
    RiderStepBoundary(self, sub, b);
    edi = s[0x130 / 4]; ebx = s[0x12c / 4];
    if ((int)((unsigned)ebp & 0xffffff00u) > 0) {
        ebp >>= 8;
        do {
            RiderStepBoundary(self, sign, b);
            edi += s[0x130 / 4]; ebx += s[0x12c / 4];
        } while (--ebp != 0);
    }
    s[0x134 / 4] = v; s[0x13c / 4] = last;
    if ((char)b) { s[0x130 / 4] = edi; s[0x12c / 4] = ebx; }
}

/* ---- segment crossing ---- */
/* test switch RR_FORK=A|B (quick manual tests of the split roads): the player's bike / rider take that carriageway.  Over the last 16 pieces before a
   split the lateral position (+0x28, 24.8) is eased toward the chosen side of the split line (section +0xe4 of the first split piece's A half), and at
   the split itself the choice is forced.  Changes the race (never set in tests) */
static int ForkEnv(void)
{   static int w = -1; char e[4];
    if (w < 0) { w = 0; if (GetEnvironmentVariableA("RR_FORK", e, sizeof e) > 0) w = (e[0] == 'A' || e[0] == 'a') ? 1 : ((e[0] == 'B' || e[0] == 'b') ? 2 : 0); }
    return w; }
static int ForkWanted(void) { return ForkEnv(); }   /* (forks are always on - user, 2026-12-07: no Forks = Off any more) */
static int ForkIsPlayer(int o) { return ForkEnv() ? g_playerRider != 0 && (o == g_playerRider || o == I32(g_playerRider, 0x2fc)) : 1; }   /* (RR_FORK: the player only; forks off: every rider) */
/* the riders whose lateral position is eased / snapped toward the chosen carriageway: RR_FORK = the player; forks off = the AI riders only - the player
   rides freely (the clamp felt like an invisible wall, user 2026-11-08), only the choice at the split is forced for everyone */
static int ForkSteered(int o)
{   int player = g_playerRider != 0 && (o == g_playerRider || o == I32(g_playerRider, 0x2fc));
    return ForkEnv() ? player : (!player || g_demoMode); }   /* (Demo Mode: the player's bike is driven by the AI - steered as theirs, or it rode B's grass at Pacific Highway 1402; user note, 2026-12-07) */
/* every frame (the position update below): keep the rider on the chosen carriageway - before the fork eased over the last 16 pieces (forks off: the
   3D road narrowed to A there, the same smooth step), inside the split within its lane edges, after the join (forks off) inside
   the road as it widens back over 40 pieces: a sixth of the excess per frame (the AI steers back out every frame, a once-per-piece pull lost) */
static void ForkKeep(int o, int soft)   /* soft (unused now: 0): the player - only the lead-in before a split, a gentle pull (a 20th of the excess per frame) */
{   int cur = I32(o, 0x140), w = ForkWanted(), i, s, d = 0, ahead = 0, line = 0, x, lim, n; double t, sm;
    if (!cur) return;
    if (soft && (ForkEnv() || *(char *)(I32(cur, 0x28) + 0x1c) == 2)) return;
    if (*(char *)(I32(cur, 0x28) + 0x1c) == 2) {   /* inside the split: within the carriageway's own lane edges (less a margin) - the AI otherwise rode off it */
        int lo = (I32(cur, 0xe0) + 60) << 8, hi = (I32(cur, 0xe4) - 60) << 8; x = I32(o, 0x28);
        if (ForkEnv()) return;   /* (RR_FORK: the player chose the road at the split and rides it freely - verge and grass too, as without the switch; user, 2026-11-23 "i couldnt ride on the grass" on B) */
        if (lo < hi) { if (x < lo) I32(o, 0x28) = x + (lo - x) / 3; else if (x > hi) I32(o, 0x28) = x - (x - hi) / 3; }
        return; }
    for (i = 1, s = I32(cur, 8); i <= 16 && s; i++, s = I32(s, 8)) if (*(char *)(I32(s, 0x28) + 0x1c) == 2) { d = i; ahead = 1; line = I32(s, 0xe4); break; }
    if (!d && !ForkEnv() && !soft) for (i = 1, s = I32(cur, 0x18); i <= 40 && s; i++, s = I32(s, 0x18)) if (*(char *)(I32(s, 0x28) + 0x1c) == 2) { d = i; line = I32(s, 0xe4); break; }
    if (!d) return;
    n = ahead ? 16 : 40; t = (double)d / n; sm = t * t * (3 - 2 * t);
    x = I32(o, 0x28);
    {   int dv = soft ? 20 : 6;
        if (w == 1) { lim = (int)(line + (I32(cur, 0xe4) - line) * sm) - 120; if (x > lim << 8) I32(o, 0x28) = x - (x - (lim << 8)) / dv; }
        else { lim = (int)(line + (I32(cur, 0xe0) - line) * sm) + 120; if (x < lim << 8) I32(o, 0x28) = x + ((lim << 8) - x) / dv; } } }
/* the rider crossed a segment boundary: record the old / new position, switch to the next / previous section and raise the event for the player */
RR_REPLACE_FAST(RiderSegmentCross, rr_RiderSegmentCross, 8);
void __fastcall rr_RiderSegmentCross(int o, int delta)
{
    unsigned oldp = *(unsigned *)(o + 0x1c);
    unsigned newp = delta + oldp;
    int cur;
    unsigned *next;
    unsigned *other;
    int ev;
    I32(o, 0x134) = (int)oldp;
    I32(o, 0x1c) = (int)newp;
    I32(o, 0x138) = (int)newp;
    if (ForkWanted() && ForkSteered(o)) ForkKeep(o, 0);
    if (o == g_playerRider) { static int px = -0x7fffffff; char e[16];   /* (test switch RR_PLAYERX=<lateral>: the player held there - the tyres' spray on sand / earth off the road, world3d.inc W3Splash) */
        if (px == -0x7fffffff) { px = -0x7ffffffe; if (GetEnvironmentVariableA("RR_PLAYERX", e, sizeof e) > 0) { int i = e[0] == '-', v = 0; for (; e[i] >= '0' && e[i] <= '9'; i++) v = v * 10 + e[i] - '0'; px = e[0] == '-' ? -v : v; } }
        if (px != -0x7ffffffe && I32(o, 0x2f4) == 0) { static int soft = -1; if (soft < 0) soft = GetEnvironmentVariableA("RR_PLAYEREASE", e, sizeof e) > 0;   /* (RR_PLAYEREASE=1: drawn back there, a blow still shoves him) */
            I32(o, 0x28) += soft ? ((px << 8) - I32(o, 0x28)) / 20 : (px << 8) - I32(o, 0x28); } }   /* (on the bike only: knocked off, the rider runs back to it freely) */
    if (((newp ^ oldp) & 0xffffff00u) == 0) return;
    cur = I32(o, 0x140);
    if (o == g_playerRider && cur) { static int on = -1; char e[4], t[160]; void (__stdcall *dl)(const char *);   /* (RR_FORKLOG=1: the player each piece - lateral, its section's lane edges / outer edges, split or not) */
        if (on < 0) on = GetEnvironmentVariableA("RR_FORKLOG", e, sizeof e) > 0;
        if (on && (dl = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog")) != 0) {
            wsprintfA(t, "fork: player piece %d x %d le %d %d edge %d %d lay %d", (int)(newp >> 8), I32(o, 0x28) >> 8, I32(cur, 0xe0), I32(cur, 0xe4), I32(cur, 0xdc - 4), I32(cur, 0xdc), *(char *)(I32(cur, 0x28) + 0x1c)); dl(t); } }
    I32(o, 0x13c) = cur;
    if ((int)(oldp & 0xffffff00u) < (int)(newp & 0xffffff00u)) {
        int fw = ForkWanted() && ForkIsPlayer(o);   /* (the easing toward the chosen side: ForkKeep, every frame) */
        next = *(unsigned **)(cur + 8);
        other = *(unsigned **)(cur + 0xc);
        if (next == other) goto commit;
        if (fw && ForkSteered(o)) {   /* entering the split: anyone the easing did not get over yet is put on the chosen side (else they ride into B's inner rail / off A) */
            int line = (int)next[0x39], x = I32(o, 0x28);
            if (ForkWanted() == 1 && x > (line - 60) << 8) I32(o, 0x28) = (line - 60) << 8;
            if (ForkWanted() == 2 && x < (line + 60) << 8) I32(o, 0x28) = (line + 60) << 8; }
        {   static int on = -1; char e[4], t[200]; void (__stdcall *dl)(const char *);   /* (test switch RR_FORKLOG=1: each rider entering a split - its lateral, the split line, both halves' lane edges) */
            if (on < 0) on = GetEnvironmentVariableA("RR_FORKLOG", e, sizeof e) > 0;
            if (on && (dl = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog")) != 0) {
                wsprintfA(t, "fork: rider %x player %d at %d x %d fw %d want %d line %d next le %d %d half %d other le %d %d half %d", o, o == g_playerRider, (int)(newp >> 8), I32(o, 0x28) >> 8, fw, ForkWanted(), (int)next[0x39],
                    (int)next[0x38], (int)next[0x39], *(unsigned char *)((char *)next + 0x36), (int)other[0x38], (int)other[0x39], *(unsigned char *)((char *)other + 0x36)); dl(t); } }
        if (fw ? ForkWanted() == 1 : I32(o, 0x28) >> 8 < (int)next[0x39]) {
            if (o != g_playerRider) goto commit;
            ev = 0;
        } else {
            next = other;
            if (o != g_playerRider) goto commit;
            ev = 1;
        }
    } else {
        int fw = ForkWanted() && ForkIsPlayer(o);
        next = *(unsigned **)(cur + 0x18);
        if (next == *(unsigned **)(cur + 0x1c)) goto commit;
        other = *(unsigned **)(cur + 0x1c);
        if (fw ? ForkWanted() == 2 : (int)next[0x39] <= I32(o, 0x28) >> 8) {   /* (going backwards into a split: the same carriageway) */
            next = other;
            if (o != g_playerRider) goto commit;
            ev = 1;
        } else {
            if (o != g_playerRider) goto commit;
            ev = 0;
        }
    }
    FrameTimeSet(ev);
commit:
    I32(o, 0x140) = (int)next;
    I32(o, 0x2c) = (int)next;
    if (I32(o, 0xc4) == 4) {
        unsigned w = next[1];
        I32(o, 0x304) = (int)next[0];
        I32(o, 0x308) = (int)w;
    }
}

/* blend the yaw/pitch/roll rates of two neighbouring road sections (g[0xb4..0xbc]) over the 8-bit fraction between positions +0x134 and +0x138 */
RR_REPLACE_FAST(RiderSectionRatesBlend, rr_RiderSectionRatesBlend, 4);
void __fastcall rr_RiderSectionRatesBlend(int o)
{
    unsigned a = *(unsigned *)(o + 0x134);
    int secA = I32(o, 0x13c);
    unsigned b = *(unsigned *)(o + 0x138);
    int secB = I32(o, 0x140);
    unsigned fracB;
    int fracA;
    if (((b ^ a) & 0xffffff00u) == 0) {
        int d = (int)(b - a);
        I32(o, 0x128) = I32(o, 0x128) - ((I32(secB, 0xb4) >> 8) * d) / 2;
        I32(o, 0x130) = -(I32(secB, 0xb8) * d);
        I32(o, 0x12c) = I32(secB, 0xbc) * d;
        return;
    }
    fracB = b & 0xff;
    if ((int)b < (int)a) {
        fracA = -(int)(a & 0xff);
        fracB = fracB - 0x100;
    } else {
        fracA = 0x100 - (a & 0xff);
    }
    I32(o, 0x128) = I32(o, 0x128) - (int)((I32(secA, 0xb4) >> 8) * fracA + (I32(secB, 0xb4) >> 8) * fracB) / 2;
    *(unsigned *)(o + 0x130) = -(I32(secB, 0xb8) * fracB + I32(secA, 0xb8) * fracA);
    *(unsigned *)(o + 0x12c) = I32(secB, 0xbc) * fracB + I32(secA, 0xbc) * fracA;
}

/* the bend's sideways push i on the player on a Course Editor fork's road B: B's raw curves jump from piece to piece (its path was fitted between A's ends), the road is drawn smooth - the bike
   was thrown about on a road that looked straight (FORKS.md 5, 39; user 2026-12-24 City "the bike was pushed around alot on path b").  The curve averaged over FORKB_AVG pieces either side, and
   half of it.  RR_OLDFORKPUSH=1 as before.
   Now the bend as it is drawn (the shim's RR_ForkBCurve; user 2026-12-28 Pacific Highway fork 2 "see if they align to the road on path b"): the data's curves were up to 3 times the drawn ones and
   against them in places - the bike slid from lateral 380 to 1800 at 3162 .. 3180 of a road that ends at 500.  Every rider on B, half of it as well.  RR_OLDFORKPUSH=2: the average, the player only */
#define FORKB_AVG 8
static int ForkBPush(int r, int i)
{   static int old = -1; char e[4]; int sec = I32(r, 0x140), s, n, k, sum = 0, cnt = 0, cv, sx, ss; int rr_CeForkSplit(int pos, int *splitX, int *splitSlope);
    if (old < 0) old = GetEnvironmentVariableA("RR_OLDFORKPUSH", e, sizeof e) > 0 ? *e == '2' ? 2 : 1 : 0;
    if ((unsigned)sec >= 0x10000u && old != 1 && (*(unsigned char *)(sec + 0x36) & 3) == 2) {
        static int (__stdcall *bc)(unsigned); static int looked; int c;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); bc = m ? (int (__stdcall *)(unsigned))GetProcAddress(m, "RR_ForkBCurve") : 0; looked = 1; }
        cv = I32(r, 0x138) - I32(r, 0x134);
        if (!old && bc && cv >= 0 && cv <= 0x400 && (c = bc((unsigned)I32(r, 0x138))) != 0x7fffffff) return -(c * cv / 256) / 2; }
    if (r != g_playerRider) return i;
    if (old == 1 || (unsigned)sec < 0x10000u || (*(unsigned char *)(sec + 0x36) & 3) != 2 || !rr_CeForkSplit(I32(r, 0x138), &sx, &ss)) return i;
    for (k = 0; k < 2; k++) for (s = k ? I32(sec, 0x20) : sec, n = 0; (unsigned)s >= 0x10000u && n < FORKB_AVG; s = I32(s, k ? 0x20 : 0x10), n++) { sum += I32(s, 0xb8); cnt++; }
    cv = I32(r, 0x138) - I32(r, 0x134); if (cv < 0 || cv > 0x400 || !cnt) return i / 2;
    return -(sum * cv / cnt) / 2; }

/* ---- rider ground motion for one frame ---- */
/* r = rider or bike part (the owner rider is r itself when r+0xc4 == 4, else r+0x1c4). Builds the frame's speed (r+0x108)
   and lateral speed (r+0x10c), the steering heading r+0x5c
   (VectorAngle = atan2-like, scaled by the grip r+0x2b8 / r+0x2bc, pinned to +-0x3f0000 when locked, +-0x180000 below speed 4000), the
   travelled distance; riders that are out of the race (r+0x324 == -1) or not on the player's team follow their target (owner+0x2fc ...
   +0x1d8) exactly. Then RiderScrollStep moves along the road and the lean (r+0x130) gives the yaw rate r+0x128 and the sideways step. */
RR_REPLACE_FAST(RiderFollowRoad, rr_RiderFollowRoad, 4);
void __fastcall rr_RiderFollowRoad(int r)
{
    int owner, target, v, state, i;
    unsigned lat, spd4, dist;
    int follow = 0;
    int *head = (int *)(r + 0x5c);
    int *src, *dst;
    unsigned char team;

    owner = r;
    if (I32(r, 0xc4) != 4)
        owner = I32(r, 0x1c4);
    target = I32(I32(owner, 0x2fc), 0x1d8);
    if (0 < I32(r, 0x160))
        I32(r, 0x104) = I32(r, 0xf0);
    v = I32(r, 0xec);
    lat = (unsigned)I32(r, 0x104);
    I32(r, 0x108) = v;
    I32(r, 0x10c) = (int)lat;
    I32(r, 0x110) = 0;
    v = I32(r, 0x108);
    if (v < 0) {
        lat = (unsigned)-(int)lat;
        spd4 = (unsigned)(v * -4);
    } else {
        spd4 = (unsigned)(v * 4);
    }
    *head = (int)VectorAngle((int)spd4, (int)lat) << 0x10;
    if (0x800000 < *head)
        *head = *head - 0x1000000;
    v = (U8(r, 0x278) & 4) == 0 ? I32(r, 0x2b8) : I32(r, 700);
    *head = ((int)(v + (v >> 0x1f & 0xffU)) >> 8) * *head;
    if (U8(r, 0x278) & 1)
        *head = *head < 1 ? -0x3f0000 : 0x3f0000;
    if (I32(r, 0xec) < 4000) {
        if (0x180000 < *head) *head = 0x180000;
        else if (*head < -0x180000) *head = -0x180000;
    }
    dist = (unsigned)((I32(r, 0x108) * 2 - rec_roadTexStart.g_netForce * I32(r, 0x18)) * I32(r, 0x18) >> 1);

    /* follow the target exactly: out of the race, or on another team than the player (the team table is compared as unsigned bytes,
       so the 0xff "no team" test of the original never matches here, as in the generated conversion) */
    state = I32(owner, 0x324);
    if (state == -1 || state == 1 || (RrCopBike(owner))) {
        team = (&(*(unsigned char *)&rec_sndPlayerEngine.tbl_riderLink))[*(char *)(owner + 0x328)];
        if (state == -1 || team != *(char *)(g_playerRider + 0x328)) {
            dist = (unsigned)((I32(target, 0x1dc) - I32(owner, 0x1c)) * 0x100);
            I32(r, 0x28) = I32(target, 0x1d8);
            I32(r, 0x20) = I32(target, 0x1ec);
            follow = 1;
            I32(r, 0x58) = I32(target, 0x1f0);
            *head = I32(target, 500);
            I32(r, 0x60) = I32(target, 0x1f8);
        }
    }
    src = (int *)(r + 0x1c);
    dst = (int *)(r + 0x30);
    for (i = 5; i != 0; i--)
        *dst++ = *src++;
    RiderScrollStep(r, (int)(dist + ((int)dist >> 0x1f & 0xffU)) >> 8, 1);

    v = 0;
    i = I32(r, 0x130);
    i = ForkBPush(owner == g_playerRider ? owner : r, i);
    if (i != 0) {
        if ((U8(r, 0x278) & 4) == 0 || *(char *)(r + 0x164) < '3')
            v = i * 400 / I32(r, 0x18);
        else if (r == g_playerRider && g_demoMode == 0)
            v = i * 800 / I32(r, 0x18);
        else
            v = i * 600 / I32(r, 0x18);
        I32(r, 0x10c) = I32(r, 0x10c) + ((int)(v + (v >> 0x1f & 0xffU)) >> 8);
        v = (int)VectorAngle((int)dist, (int)(i * 400 + (i * 400 >> 0x1f & 0xffU)) >> 8) << 0x10;
    }
    if (0x7fffff < v)
        v = v - 0x1000000;
    I32(r, 0x128) = v;
    if (300 < I32(r, 0xec)) {
        I32(r, 0x28) = I32(r, 0x28) + I32(r, 0x18) * I32(r, 0x10c);
        if (follow)
            I32(r, 0x28) = I32(target, 0x1d8);
    }
}

/* fold the accumulated impulse (+0x184..+0x18c) into the velocity (+0xec/+0xf0/+0xf4) when flagged (+0x19c), derive the two ground-speed components +0x108 / +0x10c from the heading (+0x128), copy the 5-word position +0x1c -> +0x30, then feed the forward step into RiderScrollStep and advance +0x28 by speed * +0x10c; riders of mode 8 whose leader link allows it get snapped to the plan's start line first */
RR_REPLACE_FAST(RiderApplyImpulse, rr_RiderApplyImpulse, 4);
void __fastcall rr_RiderApplyImpulse(int o)
{
    int iVar1, iVar2, iVar3, i;
    unsigned step;
    int *src, *dst;
    int skip = 0;

    if (*(char *)(o + 0x19c) != '\0') {
        *(int *)(o + 0xf0) = *(int *)(o + 0xf0) + *(int *)(o + 0x188) / 2;
        iVar3 = *(int *)(o + 0x184);
        *(int *)(o + 0xf4) = *(int *)(o + 0xf4) + *(int *)(o + 0x18c) / 2;
        *(int *)(o + 0x188) = 0;
        *(int *)(o + 0x18c) = 0;
        *(int *)(o + 0x184) = 0;
        *(int *)(o + 0xec) = *(int *)(o + 0xec) + iVar3 / 2;
    }
    if (*(unsigned *)(o + 0x128) == 0) {
        *(int *)(o + 0x10c) = 0;
        *(int *)(o + 0x108) = *(int *)(o + 0xec);
    } else {
        int local_4, local_8;
        AngleVector((int)((*(unsigned *)(o + 0x128) & 0xfff000) << 4) >> 0x10, (int)&local_4, (int)&local_8);
        iVar3 = ((int)(local_8 + (local_8 >> 0x1f & 0xffU)) >> 8) * *(int *)(o + 0xec);
        *(int *)(o + 0x108) = (int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8;
        iVar3 = ((int)(local_4 + (local_4 >> 0x1f & 0xffU)) >> 8) * *(int *)(o + 0xec);
        *(int *)(o + 0x10c) = (int)(iVar3 + (iVar3 >> 0x1f & 0xffU)) >> 8;
    }
    src = (int *)(o + 0x1c);
    dst = (int *)(o + 0x30);
    for (i = 5; i != 0; i--)
        *dst++ = *src++;
    step = (*(int *)(o + 0x108) * 2 - rec_roadTexStart.g_netForce * *(int *)(o + 0x18)) * *(int *)(o + 0x18) >> 9;
    if (*(int *)(o + 0xc4) == 8) {
        iVar3 = *(int *)(o + 0x1d8);
        iVar1 = *(int *)(o + 0x1c4);
        iVar2 = *(int *)(iVar1 + 0x324);
        if (iVar2 != -1) {
            if (iVar2 == 1) {
                if ((&(*(unsigned char *)&rec_sndPlayerEngine.tbl_riderLink))[*(char *)(iVar1 + 0x328)] == *(char *)(g_playerRider + 0x328))
                    skip = 1;
            } else if (!RrCopBike(iVar1)) {
                skip = 1;
            } else if ((&(*(unsigned char *)&rec_sndPlayerEngine.tbl_riderLink))[*(char *)(iVar1 + 0x328)] == *(char *)(g_playerRider + 0x328)) {
                skip = 1;
            }
            /* original: (&tbl_riderLink)[..] == -1 on an unsigned byte table, never true */
        }
        if (!skip) {
            step = *(int *)(iVar3 + 0x1dc) - *(int *)(o + 0x1c);
            *(int *)(o + 0x28) = *(int *)(iVar3 + 0x1d8);
            *(int *)(o + 0x20) = *(int *)(iVar3 + 0x1ec);
        }
    }
    if (*(int *)(o + 0xc4) == 0x10 && (int)step != 0) {   /* a traffic car (kind 0x10 here) behind a tram in its lane (the shim's trams - world3d.inc RR_TramAhead): its move kept short of the tram's rear,
                                                          its speed with it - it waits and moves off as the tram does (user, 2026-11-21: "it has to wait behind it while it moves") */
        static int (__stdcall *ahead)(unsigned, int, int *, int *); static int looked; int rear = 0, dir = 0;
        if (!looked) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); ahead = sh ? (int (__stdcall *)(unsigned, int, int *, int *))GetProcAddress(sh, "RR_TramAhead") : 0; looked = 1; }
        int sec = *(int *)(o + 0x2c), onB = (unsigned)sec >= 0x10000u && (*(unsigned char *)(sec + 0x36) & 3) == 2;   /* (a car on road B of a split: the trams run on A's lanes only) */
        int got = ahead && !onB ? ahead((unsigned)*(int *)(o + 0x1c), *(int *)(o + 0x28) >> 8, &rear, &dir) : -1;
        if (got > 0 && ((int)step > 0) == (dir > 0)) {   /* (going the tram's way: its lane's) */
            int room = (rear - dir * (*(int *)(o + 0x178) + 0x50) - *(int *)(o + 0x1c)) * dir;   /* (how far it may go: its nose a car's gap short of the rear) */
            if (room < (int)step * dir) { int ns = room > 0 ? room * dir : 0;
                {   static int lg = -1; if (lg < 0) lg = GetEnvironmentVariableA("RR_TRAMLOG", 0, 0) > 0;   /* (test switch RR_TRAMLOG=1: each car held back, in the shim's log) */
                    if (lg) { void (__stdcall *dl)(const char *) = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog"); char m[120];
                        if (dl) { wsprintfA(m, "tram follow: car %08x at %d.%03d lane x %d, the tram's rear %d.%03d, step %d -> %d", (unsigned)o, *(int *)(o + 0x1c) >> 8, (*(int *)(o + 0x1c) & 255) * 1000 / 256, *(int *)(o + 0x28) >> 8, rear >> 8, (rear & 255) * 1000 / 256, (int)step, ns); dl(m); } } }
                *(int *)(o + 0xec) = (int)((__int64)*(int *)(o + 0xec) * ns / (int)step); step = (unsigned)ns; }
            {   /* ... and it moves over to the lane beside the tram, to pass it (user, 2026-12-02 "cars should be able to pass on the side of the tram"): its lateral eased
                   towards the outer neighbouring lane (world3d.inc RR_TramPassLat) - out of the tram's lane it is no longer held, and goes by at its own speed */
                static int (__stdcall *pass)(int); static int lk3;
                if (!lk3) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); pass = sh ? (int (__stdcall *)(int))GetProcAddress(sh, "RR_TramPassLat") : 0; lk3 = 1; }
                if (pass) { int to = pass(dir) << 8, at = *(int *)(o + 0x28), mv = 6 << 8; *(int *)(o + 0x28) = to > at ? (to - at < mv ? to : at + mv) : (at - to < mv ? to : at - mv); } } } }
    if (*(int *)(o + 0xc4) == 0x10 && (int)step != 0) {   /* a traffic car coming up to a red light (the Course Editor's junctions: the shim's light cycles, world3d.inc RR_SignalAhead - on the
                                                          race clock, as the lamps it draws): its move kept short of the stop line, its speed with it - it waits, and moves off at green
                                                          (user, 2026-11-24 "make cars just automatically obey traffic lights") */
        static int (__stdcall *sig)(unsigned, int, int, int, int *); static int looked2; int stop = 0, dir = (int)step > 0 ? 1 : -1;
        if (!looked2) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); sig = sh ? (int (__stdcall *)(unsigned, int, int, int, int *))GetProcAddress(sh, "RR_SignalAhead") : 0; looked2 = 1; }
        {   /* a stop sign (world3d.inc RR_StopAhead): the car stops at its line, waits ~40 race ticks, then goes on (the line remembered, so it does not stop there again) */
            static int (__stdcall *sa)(unsigned, int, int *); static int lk; static struct { int car, line, t0; } w[32]; int line = 0, i, t = (int)rec_featureAccum1.g_raceTime;
            if (!lk) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); sa = sh ? (int (__stdcall *)(unsigned, int, int *))GetProcAddress(sh, "RR_StopAhead") : 0; lk = 1; }
            if (sa && sa((unsigned)*(int *)(o + 0x1c), dir, &line) > 0) {
                int room = (line - dir * (*(int *)(o + 0x178) + 0x20) - *(int *)(o + 0x1c)) * dir, held = 1;
                for (i = 0; i < 32 && !(w[i].car == o && w[i].line == line); i++) ;
                if (i < 32 && w[i].t0 >= 0 && t - w[i].t0 > 40) held = 0;   /* (it has waited: on) */
                if (held && room < (int)step * dir) { int ns = room > 0 ? room * dir : 0;
                    if (room <= 0x10 && i == 32) { for (i = 0; i < 32 && w[i].car && t - w[i].t0 < 2000; i++) ; if (i == 32) i = (t & 31); w[i].car = o; w[i].line = line; w[i].t0 = t;
                        {   static int lg = -1; if (lg < 0) lg = GetEnvironmentVariableA("RR_SIGLOG", 0, 0) > 0;   /* (test switch RR_SIGLOG=1) */
                            if (lg) { void (__stdcall *dl)(const char *) = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog"); char m[96];
                                if (dl) { wsprintfA(m, "stop sign: car %08x waits at %d.%03d (going %d), tick %d", (unsigned)o, line >> 8, (line & 255) * 1000 / 256, dir, t); dl(m); } } } }   /* (at the line: the wait starts) */
                    *(int *)(o + 0xec) = (int)((__int64)*(int *)(o + 0xec) * ns / (int)step); step = (unsigned)ns; } } }
        if (sig && sig((unsigned)*(int *)(o + 0x1c), *(int *)(o + 0x28) >> 8, dir, (int)rec_featureAccum1.g_raceTime, &stop) > 0) {
            int room = (stop - dir * (*(int *)(o + 0x178) + 0x20) - *(int *)(o + 0x1c)) * dir;   /* (how far it may go: its nose at the line) */
            if (room < (int)step * dir) { int ns = room > 0 ? room * dir : 0; *(int *)(o + 0xec) = (int)((__int64)*(int *)(o + 0xec) * ns / (int)step); step = (unsigned)ns; } } }
    if (*(int *)(o + 0xc4) == 0x10 && (int)step != 0) {   /* a traffic car coming up to the player on foot, or his bike: it stops for him (ai.c rr_FootCarStep) */
        int rr_FootCarStep(int o, int step); int ns = rr_FootCarStep(o, (int)step);
        if (ns != (int)step) { *(int *)(o + 0xec) = (int)((__int64)*(int *)(o + 0xec) * ns / (int)step); step = (unsigned)ns; } }
    RiderScrollStep(o, (int)step, 1);
    *(int *)(o + 0x28) = *(int *)(o + 0x28) + *(int *)(o + 0x18) * *(int *)(o + 0x10c);
}

/* ---- lateral road offset ---- */
/* the road's lateral offset (16.16 units per 256-step) at world position `pos` for section record `sec`, interpolated by `blend` (0..255, only for kind 4) between the section's own key points and those of the next section (+0xc). Kinds: 0 = plain (999 = "no road" marker), 1 = ramp up / down, 3 = two-level, 4 = blended multi-key, 5 = gap. Returns 0 outside every key range. */
RR_REPLACE_FAST(RoadLateralOffset, rr_RoadLateralOffset, 12);
int __fastcall rr_RoadLateralOffset(int sec, int pos, unsigned blend)
{
    unsigned char flags;
    char k;
    unsigned w;
    int a, b, c, d, e, n, q, r, row, base;
    int lo;                 /* local_8 */

    a = I32(sec, 0xe0);
    r = pos >> 8;
    if (a <= r && r <= I32(sec, 0xe4))
        return 0;
    switch (*(unsigned char *)(sec + 0x3c)) {
    case 0:
        flags = *(unsigned char *)(sec + 0x37);
        if ((flags & 0x20) != 0)
            return 0;
        if (I32(sec, 0xe4) < r) {
            if (I32(sec, 0xec) <= r && (flags & 0x18) == 0 && *(char *)(sec + 0x149) != -1)
                return 999;
            return I32(sec, 0x144);
        }
        if (r <= I32(sec, 0xe8) && (flags & 0x18) == 0 && *(char *)(sec + 0x148) != -1)
            return 999;
        return I32(sec, 0x140);
    case 1:
        c = I32(sec, 0x158);
        if (c < r) {
            b = I32(sec, 0x160);
            a = b;
            if (b < 0)
                a = -b;
            if (b == 0)
                return 0;
            d = I32(sec, 0x15c) - c;
            if (a * 2 < d && r - c < I32(sec, 0x15c))
                return (b * (r - c)) / d;
            return b;
        } else {
            c = I32(sec, 0x14c);
            if (c <= r)
                return 0;
            b = I32(sec, 0x154);
            d = b;
            if (b < 0)
                d = -b;
            if (b == 0)
                return 0;
            e = c - I32(sec, 0x150);
            if (d * 2 < e && I32(sec, 0x150) < c - r)
                return ((a - (c - r)) * b) / e;
            return b;
        }
    case 3:
        if (r <= a)
            return I32(sec, 0x140);
        return I32(sec, 0x144);
    case 4:
        base = I32(sec, 0xc);
        w = blend & 0xff;
        c = I32(sec, 0xe4);
        if (c != I32(base, 0xe4)) {
            d = (I32(base, 0xe4) - c) * w;
            c = c + ((int)(d + (d >> 0x1f & 0xffU)) >> 8);
        }
        if (c < r) {
            a = I32(sec, 0xec);
            if (a != I32(base, 0xec)) {
                c = (I32(base, 0xec) - a) * w;
                a = a + ((int)(c + (c >> 0x1f & 0xffU)) >> 8);
            }
            if (r < a)
                return I32(sec, 0x144);
            c = (I32(base, 0xf8) - I32(sec, 0xf8)) * w;
            c = I32(sec, 0xf8) + ((int)(c + (c >> 0x1f & 0xffU)) >> 8);
            if (c < r) {
                a = (I32(base, 0x108) - I32(sec, 0x108)) * w;
                d = I32(sec, 0x108) + ((int)(a + (a >> 0x1f & 0xffU)) >> 8);
                if (d < r) {
                    a = (I32(base, 0x118) - I32(sec, 0x118)) * w;
                    c = I32(sec, 0x118) + ((int)(a + (a >> 0x1f & 0xffU)) >> 8);
                    if (c < r) {
                        a = (I32(base, 0x11c) - I32(sec, 0x11c)) * w;
                        return ((int)(a + (a >> 0x1f & 0xffU)) >> 8) + I32(sec, 0x11c);
                    }
                    k = '\x02';
                    a = d;
                } else {
                    k = '\x01';
                    a = c;
                    c = d;
                }
                row = k * 0x10;
                lo = I32(sec, row + 0xec);
                d = (I32(base, row + 0xec) - lo) * w;
                lo = lo + ((int)(d + (d >> 0x1f & 0xffU)) >> 8);
                d = I32(sec, row + 0xfc);
                base = I32(base, row + 0xfc);
            } else {
                lo = I32(sec, 0x144);
                if (lo != I32(base, 0x144)) {
                    d = (I32(base, 0x144) - lo) * w;
                    lo = lo + ((int)(d + (d >> 0x1f & 0xffU)) >> 8);
                }
                d = I32(sec, 0xfc);
                base = I32(base, 0xfc);
            }
            base = (base - d) * w;
            if (c == a) return lo;   /* (two side points at one place - a collapsed fork inner side: the original divided by 0, cdb 2026-12-09) */ return (((d + ((int)(base + (base >> 0x1f & 0xffU)) >> 8)) - lo) * (r - a)) / (c - a) + lo;
        }
        if (a != I32(base, 0xe0)) {
            c = (I32(base, 0xe0) - a) * w;
            a = a + ((int)(c + (c >> 0x1f & 0xffU)) >> 8);
        }
        if (r < a) {
            a = I32(sec, 0xe8);
            if (a != I32(base, 0xe8)) {
                c = (I32(base, 0xe8) - a) * w;
                a = a + ((int)(c + (c >> 0x1f & 0xffU)) >> 8);
            }
            if (a < r)
                return I32(sec, 0x140);
            c = (I32(base, 0xf0) - I32(sec, 0xf0)) * w;
            c = I32(sec, 0xf0) + ((int)(c + (c >> 0x1f & 0xffU)) >> 8);
            if (r < c) {
                a = (I32(base, 0x100) - I32(sec, 0x100)) * w;
                d = I32(sec, 0x100) + ((int)(a + (a >> 0x1f & 0xffU)) >> 8);
                if (r < d) {
                    a = (I32(base, 0x110) - I32(sec, 0x110)) * w;
                    c = I32(sec, 0x110) + ((int)(a + (a >> 0x1f & 0xffU)) >> 8);
                    if (r < c) {
                        a = (I32(base, 0x114) - I32(sec, 0x114)) * w;
                        return ((int)(a + (a >> 0x1f & 0xffU)) >> 8) + I32(sec, 0x114);
                    }
                    k = '\x02';
                    a = d;
                } else {
                    k = '\x01';
                    a = c;
                    c = d;
                }
                row = k * 0x10;
                lo = I32(sec, row + 0xe4);
                d = (I32(base, row + 0xe4) - lo) * w;
                lo = lo + ((int)(d + (d >> 0x1f & 0xffU)) >> 8);
                d = I32(sec, row + 0xf4);
                base = I32(base, row + 0xf4);
            } else {
                lo = I32(sec, 0x140);
                if (lo != I32(base, 0x140)) {
                    d = (I32(base, 0x140) - lo) * w;
                    lo = lo + ((int)(d + (d >> 0x1f & 0xffU)) >> 8);
                }
                d = I32(sec, 0xf4);
                base = I32(base, 0xf4);
            }
            base = (base - d) * w;
            if (c == a) return lo; return (((d + ((int)(base + (base >> 0x1f & 0xffU)) >> 8)) - lo) * (r - a)) / (c - a) + lo;
        }
        return 0;
    case 5:
        if (r < I32(sec, 0x158) && I32(sec, 0x14c) < r)
            return 0;
        return 999;
    default:
        return 0;
    }
    (void)n; (void)q;
}

/* classify a rider position against the road bounds (+0xe0..+0xec): 0 inside, 1 / 2 / 3 outside by how far and by flags */
RR_REPLACE_FAST(RiderRoadBoundsClass, rr_RiderRoadBoundsClass, 8);
unsigned __fastcall rr_RiderRoadBoundsClass(int obj, int pos)
{
    unsigned char fl;
    char mode;
    int p = pos >> 8;
    if (I32(obj, 0xe0) < p && p < I32(obj, 0xe4)) return 0;
    fl = *(unsigned char *)(obj + 0x37);
    if (fl != 0) {
        if ((fl & 0x20) != 0) return 0;
        if ((fl & 0x18) != 0) return 2 - (*(char *)(obj + 0x3c) == 0);
    }
    mode = *(char *)(obj + 0x3c);
    if (mode == 3) return 1;
    if (I32(obj, 0xe4) < p) {
        if (I32(obj, 0xec) <= p) return 3;
        if (mode == 0) return 1;
        return ((unsigned)(p <= I32(obj, 0xe4) + 0x30) - 1) & 2;
    }
    if (p <= I32(obj, 0xe8)) return 3;
    if (mode == 0) return 1;
    return ((unsigned)(I32(obj, 0xe0) - 0x30 <= p) - 1) & 2;
}

/* ---- rider / bike vertical motion: ground contact, jumps and hard landings ---- */
/* r = rider or bike. Height of the ground under it (RoadLateralOffset) -> r+0x24. Airborne objects (r+0xc4 & 0x20) just reset. Otherwise
   'fall' = how far the ground dropped this frame, 'over' = how far the object would sink into the ground. Sinking deeper than the
   suspension limit is a landing (a crash - RiderCollide + a sound for the player, a 6-word shake RiderApplyHit - on the jump sections
   (section+0x3c == 1) when hard enough), rising off a crest above the limit starts a jump (r+0x164 = 1 when fast enough). The last part
   smooths the pitch r+0xfc toward the new height offset (r+0x20) and keeps it within +-0x2000. */
int rr_OnTheBeach(int sec, int x);   /* ai.c */
/* a fall onto the beach below the coast road: an eighth of the bike's meter (as a solid-scenery hit) */
static int BeachFallDamage(int ctl)
{   int d = I32(ctl, 0x2ec) / 8; return d < 1 ? 1 : d; }
/* a solid True 3D scenery hit's damage to the bike meter, as the original's own crashes (race\rider.c, the collision with an object: the rider's speed - its three velocity
   parts +0x184 / +0x188 / +0x18c added up - over 1024; RiderCollide's class 2 then takes 7/4 of it): a bump costs little, a crash at full speed a lot (user 2026-12-16 "it
   should use the originals logic" - it was a flat eighth of the meter, ~22 % at any speed).  RR_OLDOBSTDMG=1 the flat eighth as before */
int rr_ObstacleDamage(int rider)
{   static int old = -1; int d;
    if (old < 0) old = getenv("RR_OLDOBSTDMG") != NULL;
    if (old) d = I32(rider, 0x2ec) / 8;
    else d = abs(I32(rider, 0xec)) >> 10;   /* (the thing hit stands still: the speed of the hit is the bike's own, +0xec (0 .. ~16000) - the original's +0x184.. are the two
                                               bodies' velocity difference, only set in a collision between them: read here they were ~0, every hit the least) */
    return d < 1 ? 1 : d; }
/* a rider knocked off the bike (the thrown figure is the bike-side object, kind 8, of a rider in crash mode +0x2f4 == 1: RiderApplyHit lifts it 0x4b00 and gives it the bike's speed)
   used to land and slide.  Now its first touchdown bounces it (user 2026-12-21): it goes back up to 30 % of the height it fell from, and its speed (forward +0xec, sideways +0xf0,
   the figure's and the rider's) is cut by 30 %.  Once per fall; the second touchdown slides as before.  Height here is the lift +0x20 (y' = (y + vy - c) * 100 / 99, vy' = vy + gravity
   +0x11c, c = rec[3] the ground-following speed - it varies with the road's slope, so the bounce is driven here by its own upward speed over the road, not by +0xf4, until it lands
   again).  Test switch RR_FALLBOUNCE=0: no bounce.
   Called with the object, the step, `over` (the lift this tick would give), `lim`, c and where to put the lift; 1 = handled this tick (bouncing: the caller takes *lift) */
static int rr_FallBounce(int r, int step, int over, int lim, int c, int *lift)
{
    static struct { int r, done, peak, active, w, g, ticks, p0, v0, x0; } fb[16]; static int on = -1, n, lg0 = -1;
    int own = I32(r, 0x1c4), i, g, u;
    if (on < 0) { char e[8]; on = !(GetEnvironmentVariableA("RR_FALLBOUNCE", e, sizeof e) > 0 && e[0] == '0'); }
    if (lg0 < 0) lg0 = GetEnvironmentVariableA("RR_FALLLOG", (char[4]){0}, 4) > 0;
    for (i = 0; i < n && fb[i].r != r; i++) ;
    if (i == n) { if (n < 16) n++; else i = 0; fb[i].r = r; fb[i].done = 0; fb[i].peak = 0; fb[i].active = 0; fb[i].ticks = 0; }
    if (!own || I32(own, 0x2f4) != 1) {   /* (not knocked off: the next fall starts afresh) */
        if (fb[i].ticks && lg0) { char m[200]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "fall: END obj %x crash ticks %d bounced %d start piece %d speed %d lat %d", r, fb[i].ticks, fb[i].done, fb[i].p0, fb[i].v0, fb[i].x0); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }   /* (test log: how long the rider was down) */
        fb[i].ticks = 0; fb[i].done = 0; fb[i].peak = 0; fb[i].active = 0; return 0; }
    if (fb[i].ticks++ == 0) { fb[i].p0 = I32(r, 0x1c) >> 8; fb[i].v0 = I32(r, 0xec); fb[i].x0 = I32(r, 0x28) >> 8; }   /* (where and how fast the fall began: test log) */
    if (!on) return 0;
    if (fb[i].active) {   /* the bounce flight: height over the road y += w, w -= gravity; down again = on the ground, from the next tick the engine's own */
        int y = I32(r, 0x20) + fb[i].w * step;
        fb[i].w -= fb[i].g * step;
        if (y <= 0) { y = 0; fb[i].active = 0; I32(r, 0xf4) = c; }
        else I32(r, 0xf4) = c + fb[i].w;
        *lift = y; return 1; }
    if (I32(r, 0x20) > fb[i].peak) fb[i].peak = I32(r, 0x20);
    if (fb[i].done || fb[i].peak < 4 * lim || over > lim) return 0;   /* (only when it comes down out of the air) */
    fb[i].done = 1;
    g = -I32(r, 0x11c); if (g < 1) g = I32(r, 0x1b4) > 0 ? I32(r, 0x1b4) : 74;
    {   /* the rise A = 30 % of the peak: sum of (u - g k) for k = 0.. ~ u u / 2g + u / 2 = A -> u = (sqrt(g g + 8 g A) - g) / 2, integer: no C maths library here */
        unsigned long long v = (unsigned long long)g * g + 8ull * g * ((unsigned)fb[i].peak * 3u / 10u), lo = 0, hi = 1u << 22;
        while (lo < hi) { unsigned long long mid = (lo + hi + 1) / 2; if (mid * mid <= v) lo = mid; else hi = mid - 1; }
        u = ((int)lo - g) / 2 + 1; if (u < 1) u = 1; }
    fb[i].active = 1; fb[i].w = u; fb[i].g = g;
    I32(r, 0xf4) = c + u;
    I32(r, 0xec) = I32(r, 0xec) * 7 / 10; I32(r, 0xf0) = I32(r, 0xf0) * 7 / 10;
    I32(own, 0xec) = I32(own, 0xec) * 7 / 10; I32(own, 0xf0) = I32(own, 0xf0) * 7 / 10;
    *lift = 0;
    { static int lg = -1; if (lg < 0) lg = GetEnvironmentVariableA("RR_FALLLOG", (char[4]){0}, 4) > 0;
      if (lg) { char m[160]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "fall: BOUNCE obj %x peak %d up %d speed now %d", r, fb[i].peak, u, I32(r, 0xec)); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); } }
    return 1;
}
RR_REPLACE_FAST(RiderPitchSmooth, rr_RiderPitchSmooth, 4);
void __fastcall rr_RiderPitchSmooth(int r)
{
    unsigned rec[6];            /* local_18: rec[0..2] / rec[3..5] = the two vectors of RiderApplyHit; rec[0] / rec[3] double as scalars */
    unsigned kind;
    int ground, step, over, lift, lim, top, who, v, d;

    ground = (int)RoadLateralOffset(I32(r, 0x140), I32(r, 0x28), I32(r, 0x138));
    if (r == g_playerRider && I32(r, 0x140)) { static int on = -1; char e[4], t[200]; void (__stdcall *dl)(const char *); int s = I32(r, 0x140);   /* (test switch RR_BIKELOG=1: the player every frame - piece, lateral, ground, height, half) */
        if (on < 0) on = GetEnvironmentVariableA("RR_BIKELOG", e, sizeof e) > 0;
        if (on && (dl = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog")) != 0) {
            wsprintfA(t, "bike: p %d x %d gr %d y %d dy %d ht %d le %d %d half %d mode %d fl %x cv %d vx %d", I32(r, 0x138) >> 8, I32(r, 0x28) >> 8, ground, I32(r, 0x20), I32(r, 0xf4), I32(r, 0x38), I32(s, 0xe0), I32(s, 0xe4),
                *(unsigned char *)(s + 0x36), *(char *)(s + 0x3c), *(unsigned char *)(s + 0x37), I32(s, 0xb8), I32(r, 0x10c)); dl(t); } }
    kind = (unsigned)I32(r, 0xc4);
    I32(r, 0x24) = ground;
    if (kind & 0x20) {
        I32(r, 0xf4) = 0;
        I32(r, 0x20) = 0;
        I32(r, 0x160) = tbl_physCurve_as_int;
        return;
    }
    step = I32(r, 0x18);
    rec[3] = (unsigned)((ground - I32(r, 0x38)) * 0x100 + I32(r, 300));
    over = (I32(r, 0xf4) * step - (int)rec[3]) + I32(r, 0x20);
    lift = over * 100 / 99;
    rec[0] = (unsigned)(I32(r, 0x11c) * step + I32(r, 0xf4));
    top = I32(r, 0x34);
    I32(r, 0xf4) = (int)rec[0];
    lim = (step * 4 - 3) * I32(r, 0x16c);
    if (kind == 8 && rr_FallBounce(r, step, over, lim, (int)rec[3], &lift)) { I32(r, 0x160) = 0; I32(r, 0x11c) = -I32(r, 0x1b4); goto pitch; }   /* (a thrown rider's first touchdown and its bounce flight: rr_FallBounce) */
    if (lim < over) {
        /* landing */
        if (kind == 4)
            *(unsigned char *)(r + 0x278) |= 0x20;
        if (top < lim) {
            v = I32(r, 0x1b4) * I32(r, 0x1b8);
            if (v < (int)rec[0])
                I32(r, 0xf4) = v;
            if (step * 0x4600 <= over) {
                if (kind == 4) {
                    who = r;
                    if (*(char *)(I32(r, 0x140) + 0x3c) == 1 && r == g_playerRider && rr_OnTheBeach(I32(r, 0x140), I32(r, 0x28) >> 8))
                        RiderCollide(r, 0x2000000, BeachFallDamage(r), 2);   /* down the slope onto the beach: a crash, not the end */
                    else if (*(char *)(I32(r, 0x140) + 0x3c) == 1) {
                        RiderCollide(r, 0x2000000, 0x2000000, 2);
                        if (r == g_playerRider) {
                            { char m[120]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "race over: a hard landing (rider) at piece %d lat %d - over %d, ground %d", I32(r, 0x1c) >> 8, I32(r, 0x28) >> 8, over, ground);
                              dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
                            RaceStateSet(5, 0xb4); }
                    }
                } else {
                    if (kind != 8 || *(char *)(I32(r, 0x140) + 0x3c) != 1)
                        goto landed;
                    if (I32(r, 0x1c4) == g_playerRider && rr_OnTheBeach(I32(r, 0x140), I32(r, 0x28) >> 8))
                        RiderCollide(I32(r, 0x1c4), 0x2000000, BeachFallDamage(I32(r, 0x1c4)), 2);   /* the bike down onto the beach: a crash */
                    else {
                    RiderCollide(I32(r, 0x1c4), 0x2000000, 0x2000000, 2);
                    if (I32(r, 0x1c4) == g_playerRider) {
                        { char m[120]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "race over: a hard landing (bike) at piece %d lat %d - over %d, ground %d; section kind %d edges %d..%d walls %d/%d/%d %d/%d/%d", I32(r, 0x1c) >> 8, I32(r, 0x28) >> 8, over, ground,
                            *(char *)(I32(r, 0x2c) + 0x3c), I32(I32(r, 0x2c), 0xe0), I32(I32(r, 0x2c), 0xe4), I32(I32(r, 0x2c), 0x14c), I32(I32(r, 0x2c), 0x150), I32(I32(r, 0x2c), 0x154), I32(I32(r, 0x2c), 0x158), I32(I32(r, 0x2c), 0x15c), I32(I32(r, 0x2c), 0x160));
                          dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
                        RaceStateSet(5, 0xb4); }
                    }
                    who = I32(r, 0x1c4);
                }
                rec[5] = 0x50;
                rec[4] = 0;
                rec[3] = 0;
                rec[2] = 0xffffffb0;
                rec[1] = 0;
                rec[0] = 0;
                lift = 0;
                RiderApplyHit(who, (int)rec, (int)(rec + 3), 6);
            }
        }
landed:
        I32(r, 0x160) = 0;
        I32(r, 0x11c) = -I32(r, 0x1b4);
        goto pitch;
    }
    if (lim < top) {
        /* leaving the ground over a crest */
        if (I32(r, 0x168) <= (int)rec[0]) {
            *(unsigned char *)(r + 0x164) = 1;
            goto follow;
        }
        if (kind == 4) {
            v = I32(r, 0x29c) * 2;
            d = ((int)((((int)rec[0] ^ (int)rec[0] >> 0x1f) - ((int)rec[0] >> 0x1f)) * I32(r, 0x288)) >> 0xc) + 1;
            I32(r, 0x288) = d;
            if (v < d || (v = I32(r, 0x29c) * -2, d < v))
                I32(r, 0x288) = v;
        }
        v = I32(r, 0x170) * (int)rec[0];
        v = -((int)(v + (v >> 0x1f & 0xffU)) >> 8);
        I32(r, 0xf4) = v;
        if (I32(r, 0xec) < 0)
            d = -5 - I32(I32(r, 0x140), 0xbc);
        else
            d = I32(I32(r, 0x140), 0xbc) + 5;
        I32(r, 0xf4) = d * (I32(r, 0xec) >> 7) + v;
        I32(r, 0x11c) = I32(r, 0x1b4) * -2;
        I32(r, 0xfc) = (int)0xfffff000;
        I32(r, 0x160) = tbl_physCurve_as_int;
        if (r == g_playerRider) {
            lift = 0;
            SfxEventQueue(0x14, r + 0x1c, r + 0xec);
            goto pitch;
        }
    } else {
follow:
        /* on the ground: follow it */
        if (step != 1) {
            if (step == 0x10)
                rec[3] = (unsigned)((int)rec[3] >> 4);
            else
                rec[3] = (unsigned)((int)rec[3] / step);
        }
        I32(r, 0xf4) = (int)rec[3];
        v = (I32(I32(r, 0x140), 0xbc) - I32(I32(r, 0x13c), 0xbc)) * I32(r, 0xec);
        v = v + (v >> 0x1f & 0xffU);
        v = ((int)((v >> 8) + (v >> 0x1f & 7U)) >> 3) + tbl_physCurve_as_int;
        I32(r, 0x160) = v;
        if (v < 0)
            I32(r, 0x160) = 0;
    }
    lift = 0;
pitch:
    v = lift - I32(r, 0xfc);
    I32(r, 0x20) = lift;
    v = ((int)(v + (v >> 0x1f & 0x3fU)) >> 6) + I32(r, 0xfc);
    I32(r, 0xfc) = v;
    if (0x2000 < v) I32(r, 0xfc) = 0x2000;
    else if (v < -0x2000) I32(r, 0xfc) = (int)0xffffe000;
    I32(r, 0x100) = I32(r, 0xfc) - lift;
    {   static int lg = -1; if (lg < 0) lg = GetEnvironmentVariableA("RR_FALLLOG", (char[4]){0}, 4) > 0;   /* test switch RR_FALLLOG=1: every crashed rider's (and its bike's) height, vertical / forward speed, ground, each tick */
        if (lg) { int own = kind == 8 ? I32(r, 0x1c4) : r; if (own && I32(own, 0x2f4) == 1) { char m[320]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll");
            wsprintfA(m, "fall: obj %x kind %d own %x y %d vy %d gy %d vz %d vx %d ground %d over %d lim %d ht38 %d top34 %d c12c %d b4 %d b8 %d step %d d160 %d", r, (int)kind, own, I32(r, 0x20), I32(r, 0xf4), I32(r, 0x11c), I32(r, 0xec), I32(r, 0xf0), ground, over, lim,
                I32(r, 0x38), I32(r, 0x34), I32(r, 300), I32(r, 0x1b4), I32(r, 0x1b8), step, I32(r, 0x160));
            dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); } } }
}

/* the Course Editor's AI drive (RR_TESTDRIVE=ai): when the demo rider has made no headway (under 2 pieces) for 5 seconds of race time, it hops 12 pieces on, to the middle of
   its lanes, facing down the road (user, 2026-12-14: "if the demo driver gets stuck for 5 seconds with no movement just make them teleport a bit in front of themselves").
   The time counts only while the race runs (each call adds the time since the last, at most 100 ms: a pause adds nothing).
   Test switch RR_AISTUCK=<piece>: the rider held still from that piece until the first hop (shows that it works). */
static void AiDriveUnstick(int o)
{
    static int on = -1, base, acc, hold = -1; static DWORD last;
    DWORD now; int dt, p, cur; char e[16];
    if (on < 0) { on = GetEnvironmentVariableA("RR_TESTDRIVE", e, sizeof e) > 0 && e[0] == 'a';
        if (GetEnvironmentVariableA("RR_AISTUCK", e, sizeof e) > 0) { int i; hold = 0; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) hold = hold * 10 + e[i] - '0'; } }
    if (!on || !g_demoMode || o == 0 || o != g_playerRider) return;
    now = GetTickCount(); dt = (int)(now - last); last = now; if (dt < 0 || dt > 100) dt = 100;
    p = I32(o, 0x1c);
    if (hold >= 0 && (p >> 8) >= hold) { I32(o, 0xec) = 0; I32(o, 0x108) = 0; }   /* (RR_AISTUCK: held still) */
    if (p - base > 0x200 || p < base - 0x2000) { base = p; acc = 0; return; }   /* (headway, or a new race / a restart further back) */
    if ((acc += dt) < 5000) return;
    RiderScrollStep(o, 12 << 8, 1);
    cur = I32(o, 0x140);
    if (cur && I32(cur, 0xe0) < I32(cur, 0xe4)) I32(o, 0x28) = ((I32(cur, 0xe0) + I32(cur, 0xe4)) / 2) << 8;   /* (the middle of its lanes: the split roads' too) */
    I32(o, 0x5c) = 0; I32(o, 0x104) = 0; I32(o, 0xf0) = 0;   /* (facing down the road, no sideways drift) */
    { char t[120]; void (__stdcall *dl)(const char *) = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog");
      if (dl) { wsprintfA(t, "ai drive: stuck 5 s at piece %d - moved on to piece %d, lateral %d", p >> 8, I32(o, 0x1c) >> 8, I32(o, 0x28) >> 8); dl(t); } }
    hold = -1; base = I32(o, 0x1c); acc = 0;
}

/* per-frame update for one rider: run the four sub-steps, then (unless a network rider's lane is remapped) the movement step, and always the final step */
RR_REPLACE_FAST(RiderPhysicsTick, rr_RiderPhysicsTick, 4);
static int g_obstOnly;   /* (1: rr_RiderOffRoad runs its scenery check only - the police bike, below) */
void __fastcall rr_RiderOffRoad(int r);
void __fastcall rr_RiderPhysicsTick(int o)
{
    int mode;
    RiderLateralDynamics(o);
    RiderSpeedUpdate(o);
    RiderGearSelect(o);
    RiderFollowRoad(o);
    mode = I32(o, 0x324);
    if (mode == -1) goto final;
    if (mode == 1 || (RrCopBike(o))) {
        int mapped = (int)(&(*(unsigned char *)&rec_sndPlayerEngine.tbl_riderLink))[*(char *)(o + 0x328)];   /* unsigned byte, as the original declared it */
        if (mapped != (int)*(char *)(g_playerRider + 0x328) && mapped != -1) {
            static int old = -1; if (old < 0) old = getenv("RR_OLDCOPOBST") != NULL;   /* (the police bike skips the road's walls here - but not the scenery: it rode the City's
                                                                     pavement through every prop, user note 2026-12-19 City 1089 "The cop survived like 20 side props in a row ... he should have
                                                                     been knocked off"; the scenery part of rr_RiderOffRoad only; RR_OLDCOPOBST=1 none, as before) */
            if (!old && RrCopBike(o)) { g_obstOnly = 1; rr_RiderOffRoad(o); g_obstOnly = 0; }
            goto final; }
    }
    RiderOffRoad(o);
final:
    RiderPitchSmooth(o);
    AiDriveUnstick(o);
}

/* height of a section's divider (byte 0x3b, low 2 bits = which sides have one) */
static int divider_height(int sec)
{
    return (U8(sec, 0x3b) & 0xfc) == 0 ? 0x40 : (U8(sec, 0x3b) & 0xfffffffc) << 8;
}

/* edge position of section sec at the object's fractional position frac (low byte of +0x1c / +0x30): field off (0xe8 left, 0xec right)
   interpolated toward the next section (sec+8 / sec+0xc) */
static int edge_at(int sec, int next, int off, unsigned frac)
{
    int e = I32(sec, off);
    int d = I32(next, off) - e;
    if (d != 0) {
        d = (int)(frac & 0xff) * d;
        e = e + ((int)(d + (d >> 0x1f & 0xffU)) >> 8);
    }
    return e;
}

/* r = rider (+0xc4 == 4) or bike (8). Its lateral extent lo..hi (+0x28 +- half width +0x174, in road units) is tested against the section
   r+0x2c: the centre divider of kind-5 sections (the road splits around it: a hit bounces back, a hit above the divider height jumps it
   = hit 3, crash for the rider), then by section kind (+0x3c): 0 = road edges (with soft shoulders when byte 0x148/0x149 is -1; a glancing
   hit on a wall side = hard hit 2), 1 = tunnel / bridge walls (the player and his bike use the narrower +0x14c..+0x160 limits), 3 = walls,
   5 = narrow passage. A hit puts the object back inside (new +0x28), bounces the lateral speed (-100/256), clears the steering; a hard hit
   at speed stops the rider or throws it (RiderScrollStep / SfxEventQueue sound 5 / RiderApplyHit shake). */
RR_REPLACE_FAST(RiderOffRoad, rr_RiderOffRoad, 4);
void __fastcall rr_RiderOffRoad(int r)
{
    int rec[6];         /* local_18: the two shake vectors */
    int sec, hi, lo, h, e, other, nx = 0, side = 0, depth;
    unsigned hit = 0;
    int hard = 0;

    sec = I32(r, 0x2c);
    hi = (I32(r, 0x28) + I32(r, 0x174)) >> 8;
    lo = (I32(r, 0x28) - I32(r, 0x174)) >> 8;
    {   /* the scenery knocks the AI riders off too (user, 2026-12-15 "make sure the entire course for all courses respect obstacles that can impact the bikers ... Yes, AI too"):
           an AI rider - or its bike, carrying it - in a solid thing of the True 3D course (the shim's RR_ObstacleAtRider: trees, rocks, props, fences, houses - carriageway A's
           ground only, as the player's: race\player_control.c) gets the player's knock (the full knock, the original's damage by the speed of the hit: rr_ObstacleDamage); not again until it is 2 pieces on, so
           one tree is one crash (by position, not the clock: the races stay repeatable).  RR_NOAIOBST=1 off */
        static int (__stdcall *obst)(unsigned, int); static int looked, off = -1; static int who[16]; static unsigned past[16];
        int rd = I32(r, 0xc4) == 4 ? r : I32(r, 0xc4) == 8 ? I32(r, 0x1c4) : 0;
        if (off < 0) off = getenv("RR_NOAIOBST") != NULL;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); obst = m ? (int (__stdcall *)(unsigned, int))GetProcAddress(m, "RR_ObstacleAtRider") : 0; looked = 1; }
        static int oldGate = -1; if (oldGate < 0) oldGate = getenv("RR_OLDAIOBSTGATE") != NULL;
        static int oldSingle = -1; if (oldSingle < 0) oldSingle = getenv("RR_OLDAIOBSTSINGLE") != NULL;   /* (a single road's half byte is 7 (road_types.h), never 0: the "40 past its
                                                                     own edges" rule below never fired off a fork - every AI rider kept the 700-out rule and rode the City's pavement through
                                                                     hydrants, bins, newspaper boxes untouched: user note 2026-12-19 City 1089 "The cop survived like 20 side props in a row";
                                                                     RR_OLDAIOBSTSINGLE=1 as before) */
        static int (__stdcall *obstB)(unsigned, int, int); static int lookedB, oldB = -1; int onB = (unsigned)sec >= 0x10000u && (U8(sec, 0x36) & 3) == 2;   /* (a fork's B: its own solid
                                                                     things, checked as a single road's from 40 past its edges - user 2026-12-18 "Props on road A or B should knock the rider off";
                                                                     RR_OLDOBSTB=1 none there, as before) */
        if (oldB < 0) oldB = getenv("RR_OLDOBSTB") != NULL;
        if (!lookedB) { HMODULE m = GetModuleHandleA("rrddraw.dll"); obstB = m ? (int (__stdcall *)(unsigned, int, int))GetProcAddress(m, "RR_ObstacleAtB") : 0; lookedB = 1; }
        if (obst && !off && rd && rd != g_playerRider && I32(rd, 0x2f4) == 0 && (!onB || (!oldB && obstB))
            && (unsigned)sec >= 0x10000u && (!oldGate && ((U8(sec, 0x36) & 3) == 0 || ((U8(sec, 0x36) & 3) == 3 && !oldSingle) || onB) ?(I32(r, 0x28) >> 8) > I32(sec, 0xe4) + 40 || (I32(r, 0x28) >> 8) < I32(sec, 0xe0) - 40
                                         : abs(I32(r, 0x28) >> 8) > 200 + (-I32(sec, 0xe0) > I32(sec, 0xe4) ? (-I32(sec, 0xe0) > 500 ? -I32(sec, 0xe0) : 500) : (I32(sec, 0xe4) > 500 ? I32(sec, 0xe4) : 500)))) {
                                                                     /* (a single road (not split): checked from 40 past its own edges - the 500-each-way floor and the 200 left every rider on
                                                                     a 250-wide road unchecked up to 700 out, riding through rock fields beside it untouched: user note 2026-12-17 Pacific Highway
                                                                     3666 "how are the npcs surviving these obstacles?" - its rocks at 300 .. 550; they steer back off the dirt harder now too,
                                                                     ai.c rr_RiderSteerToRoad.  RR_OLDAIOBSTGATE=1 as before; a split road keeps the old rule:) */
                                                                     /* (only off the original's road and its shoulder (200: they ride it, overtaking - Napa 546..573, a post there knocked a dozen
                                                                     off) - the road at least 500 each way: a piece's section can be its 2-lane half while the riders use the 4 lanes of the
                                                                     other (Napa 576..585: the rail fence at 420 stood in their lanes), both
                                                                     halves - the lanes they keep to: a split road's section is one half (-500..0) while the riders of the other keep to 0..500, A's
                                                                     median posts there knocked them off; where the True 3D road was edited narrower (the Peninsula's marsh, 3028..3379) they rode
                                                                     its verge's posts; a boulder lying in the lanes knocked the whole field off, one after another - they cannot steer round what
                                                                     they do not know) */
            unsigned pos = (unsigned)I32(r, 0x1c); int i, slot = -1;
            for (i = 0; i < 16; i++) if (who[i] == rd) { slot = i; break; }
            if (slot < 0 || pos > past[slot] + 0x200 || pos + 0x200 < past[slot]) {
                if (onB ? obstB(pos, I32(r, 0x28) >> 8, 1) : obst(pos, I32(r, 0x28) >> 8)) { int dmg = rr_ObstacleDamage(rd);
                    if (slot < 0) { for (i = 0; i < 16; i++) if (!who[i]) { slot = i; break; } if (slot < 0) slot = (int)(((unsigned)rd >> 4) & 15); who[slot] = rd; }
                    past[slot] = pos;
                    { char m[256]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "obstacle: %s %x knocked off at piece %d lat %d (road %d..%d, kind %d) damage %d (x7/4) at speed %d, %d of %d left", RrCopBike(rd) ? "police rider" : "AI rider", rd, pos >> 8, I32(r, 0x28) >> 8, I32(sec, 0xe0), I32(sec, 0xe4), *(char *)(sec + 0x3c), dmg, I32(rd, 0xec), I32(rd, 0x2f0), I32(rd, 0x2ec));
                      dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
                    RiderCollide(rd, 0x2000000, dmg < 1 ? 1 : dmg, 2); } } }
    }
    if (g_obstOnly) return;
    {   /* the Sierra's rails (the shim's RR_RailLimit): a rider run wide before one begins is eased in to the road's side of it, 8 a frame - he came back through it from behind; and
           the AI riders are held at them as the player is (RR_CliffLimits) */
        static int (__stdcall *rl)(unsigned, int, int *, int *); static int lk; int lim, sd, q, rd = I32(r, 0xc4) == 4 ? r : I32(r, 0xc4) == 8 ? I32(r, 0x1c4) : 0;
        if (!lk) { HMODULE m = GetModuleHandleA("rrddraw.dll"); rl = m ? (int (__stdcall *)(unsigned, int, int *, int *))GetProcAddress(m, "RR_RailLimit") : 0; lk = 1; }
        if (rl && rd && I32(rd, 0x2f4) == 0 && !((unsigned)sec >= 0x10000u && (U8(sec, 0x36) & 3) == 2) && (q = rl((unsigned)I32(r, 0x1c), I32(r, 0x28) >> 8, &lim, &sd)) != 0
            && (q == 2 || !(rd == g_playerRider))) {
            int t = sd ? (lim - 30) * 0x100 - I32(r, 0x174) : (lim + 30) * 0x100 + I32(r, 0x174), d;
            if (q == 1) t = sd ? lim * 0x100 - I32(r, 0x174) : lim * 0x100 + I32(r, 0x174);
            d = t - I32(r, 0x28);
            if (sd ? d < 0 : d > 0) { if (q == 2 && d > 0x800) d = 0x800; if (q == 2 && d < -0x800) d = -0x800;
                I32(r, 0x28) += d; if (sd ? I32(r, 0xf0) > 0 : I32(r, 0xf0) < 0) I32(r, 0xf0) = 0;
                hi = (I32(r, 0x28) + I32(r, 0x174)) >> 8; lo = (I32(r, 0x28) - I32(r, 0x174)) >> 8; } } }
    if (g_playerRider && (r == g_playerRider || I32(g_playerRider, 0x2fc) == r)) {
        /* the True 3D ground's cliffs (user note 2026-12-03 Sierra: "the player cant clip through the cliffs. the cliffs should block them and also act like obstacles"; then
           "instead of bouncing. just make it stop the player"): the player and its bike kept off a cliff face (the shim's RR_CliffLimits: from the road out to the foot of the
           first steep rise) - put back at its foot; hitting it (the first frame of a touch, moving into it) stops it dead, a thump at speed; while it stays against the face
           only held off it (no sideways speed), free to ride on along it or away (zeroing the speed every frame of the touch held the bike there for good) */
        int rr_PlayerGhost(void); static int (__stdcall *cliff)(unsigned, int, int *, int *); static int looked, touch[2]; int clo, chi, w = r == g_playerRider ? 0 : 1;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); cliff = m ? (int (__stdcall *)(unsigned, int, int *, int *))GetProcAddress(m, "RR_CliffLimits") : 0; looked = 1; }
        if (cliff && !rr_PlayerGhost() && !((unsigned)sec >= 0x10000u && (U8(sec, 0x36) & 3) == 2) && cliff(   /* (carriageway A's ground only: on a split road's B its
                                                                                   lateral is B's own - A's buildings there blocked the rider for nothing, user note 2026-12-03
                                                                                   City 2976 "i seem to be blocked by something ivisible") */(unsigned)I32(r, 0x1c), I32(r, 0x28) >> 8, &clo, &chi) && (hi > chi || lo < clo) && chi - clo > 2 * (I32(r, 0x174) >> 8)) {
            int into = (hi > chi && I32(r, 0xf0) > 0) || (lo < clo && I32(r, 0xf0) < 0);
            I32(r, 0x28) = hi > chi ? chi * 0x100 - I32(r, 0x174) : I32(r, 0x174) + clo * 0x100;
            if (into) { I32(r, 0xf0) = 0;
                if (!touch[w]) { int sp = I32(r, 0xec);   /* (the hit) */
                    if (I32(r, 0xc4) == 4 && sp > 0x9c4 && I32(r, 0x324) == 0) SfxEventQueue(5, r + 0x1c, r + 0xec);
                    I32(r, 0xec) = 0; I32(r, 0x60) = 0; if (I32(r, 0xc4) == 4) { I32(r, 0x288) = 0; I32(r, 0x5c) = 0; } } }
            touch[w] = 1;
            return; }
        touch[w] = 0;
    }
    if (lo > I32(sec, 0xe0) && hi < I32(sec, 0xe4))
        return;
    if (C8(sec, 0x38) == 5 && (I32(r, 0xc4) == 4 || (I32(r, 0xc4) == 8 && I32(I32(r, 0x1c4), 0x2f4) == 1))) {
        /* centre divider */
        if (divider_height(sec) <= I32(r, 0x20))
            goto by_kind;
        if (U8(sec, 0x3b) & 1) {
            e = edge_at(sec, I32(sec, 8), 0xe8, (unsigned)I32(r, 0x1c)) - C8(sec, 0x3a);
            if (lo < e && e < hi) {
                hit = 1;
                other = I32(r, 0x40);
                depth = edge_at(other, I32(other, 8), 0xe8, (unsigned)I32(r, 0x30)) - C8(other, 0x3a);
                if (I32(r, 0x3c) < depth * 0x100)
                    nx = (e - 4) * 0x100 - I32(r, 0x174);
                else
                    nx = (e + 4) * 0x100 + I32(r, 0x174);
            }
        }
        if (hit == 0) {
            if (U8(sec, 0x3b) & 2) {
                e = edge_at(sec, I32(sec, 0xc), 0xec, (unsigned)I32(r, 0x1c)) + C8(sec, 0x3a);
                if (lo < e && e < hi) {
                    hit = 1;
                    other = I32(r, 0x40);
                    depth = edge_at(other, I32(other, 0xc), 0xec, (unsigned)I32(r, 0x30));
                    if ((depth + C8(other, 0x3a)) * 0x100 < I32(r, 0x3c))
                        nx = I32(r, 0x174) + (e + 4) * 0x100;
                    else
                        nx = (e - 4) * 0x100 - I32(r, 0x174);
                }
            }
            goto by_kind;
        }
divider_hit:
        if (I32(r, 0x160) == 0 && divider_height(sec) < I32(r, 0x17c) + I32(r, 0x20)) {
            /* over the top of the divider */
            if (I32(r, 0xc4) == 4) {
                if (I32(r, 0x2f4) == 0)
                    hit = 3;
            } else if (I32(r, 0xc4) == 8) {
                hit = 0;
            }
        }
    } else {
by_kind:
        if (hit != 0)
            goto divider_hit;
        switch (U8(sec, 0x3c)) {
        case 0:
            /* open road: the two edges, wider by a soft shoulder where the side byte is -1 */
            if (U8(sec, 0x37) & 0x38)
                return;
            e = I32(sec, 0xec);
            if (C8(sec, 0x149) == -1)
                e = e + ((int)((I32(r, 0x1c) & 0xff) * 0xfa / 3) >> 8);
            if (e < hi) {
                hit = 1;
                nx = e * 0x100 - I32(r, 0x174);
                depth = hi - e;
                side = 1;
            } else {
                e = I32(sec, 0xe8);
                if (C8(sec, 0x148) == -1)
                    e = e - ((int)((I32(r, 0x1c) & 0xff) * 0xfa / 3) >> 8);
                if (lo < e) {
                    hit = 1;
                    nx = I32(r, 0x174) + e * 0x100;
                    depth = e - lo;
                    side = 0;
                }
            }
            if (hit == 0)
                return;
            if (((U8(I32(r, 0x40), 0x37) & 0x18) != 0 || (C8(sec, side + 0x148) != -1 && C8(I32(r, 0x40), side + 0x148) == -1)) &&
                ((I32(r, 0x174) + I32(r, 0x174) / 2) >> 8) < depth) {
                hard = 1;
                if (depth < I32(r, 0x174) * 2 >> 8)
                    hit = 2;
            }
            break;
        case 1:
            if (r == g_playerRider || I32(g_playerRider, 0x2fc) == r) {
                if (hi <= I32(sec, 0x158)) {
                    e = I32(sec, 0x14c);
                    if (lo < e) {
                        if (I32(sec, 0x154) < 1) {
                            e = I32(sec, 0x150);
                            goto left_limit;
                        }
                        goto left_hit;
                    }
                    break;
                }
                if (I32(sec, 0x160) < 1) {
                    if (hi <= I32(sec, 0x15c))
                        break;
                    nx = I32(sec, 0x15c) * 0x100 - I32(r, 0x174);
                } else {
                    nx = I32(sec, 0x158) * 0x100 - I32(r, 0x174);
                }
            } else if (I32(sec, 0xec) < hi) {
                nx = I32(sec, 0xec) * 0x100 - I32(r, 0x174);
            } else {
                e = I32(sec, 0xe8);
                if (e <= lo)
                    break;
left_hit:
                nx = I32(r, 0x174) + e * 0x100;
            }
set_hit:
            hit = 1;
            break;
        default:
            return;
        case 3:
            /* walls on both sides */
            e = I32(sec, 0xec);
            if (e < hi) {
                hit = 1;
                nx = e * 0x100 - I32(r, 0x174);
                depth = hi - e;
            } else {
                e = I32(sec, 0xe8);
                if (lo < e) {
                    hit = 1;
                    nx = I32(r, 0x174) + e * 0x100;
                    depth = e - lo;
                }
            }
            if (hit == 0)
                return;
            if ((U8(I32(r, 0x40), 0x37) & 0x40) == 0 && (h = I32(r, 0x174) / 2, h >> 8 < depth)) {
                hard = 1;
                if (depth < ((h + I32(r, 0x174)) >> 8))
                    hit = 2;
            }
            break;
        case 5:
            if (I32(sec, 0x158) < hi) {
                nx = I32(sec, 0x158) * 0x100 - I32(r, 0x174);
                goto set_hit;
            }
            e = I32(sec, 0x14c);
left_limit:
            if (lo < e)
                goto left_hit;
        }
    }
    if (hit == 0)
        return;


    if (hard) {
        if (((I32(r, 0xec) ^ I32(r, 0xec) >> 0x1f) - (I32(r, 0xec) >> 0x1f)) < 0x9c4) {
            hard = 0;
        } else if (hit != 2) {
            I32(r, 0xec) = 0;
            RiderScrollStep(r, I32(r, 0x30) - I32(r, 0x1c), 0);
        }
    } else {
        if (hit < 3) {
            h = I32(r, 0xf0) * -100;
            I32(r, 0xf0) = (int)(h + (h >> 0x1f & 0xffU)) >> 8;
        } else if (hit == 3 && I32(r, 0xc4) == 4) {
            RiderApplyHit(r, 0, 0, 3);
            if (I32(r, 0x17c) + I32(r, 0x20) < divider_height(sec)) {
                h = I32(r, 0xf0) * -100;
                I32(r, 0xf0) = (int)(h + (h >> 0x1f & 0xffU)) >> 8;
            } else {
                nx = I32(r, 0x28);
            }
        }
        I32(r, 0x60) = 0;
        if (I32(r, 0xc4) == 4) {
            if ((0 < I32(r, 0xf0) && 0 < I32(r, 0x288)) || (I32(r, 0xf0) < 0 && I32(r, 0x288) < 0))
                I32(r, 0x288) = 0;
            I32(r, 0x5c) = 0;
        } else if (I32(r, 0xc4) == 8) {
            I32(r, 0x5c) = (int)((unsigned)((-1 < I32(r, 0x108)) - 1) & 0x800000);
        } else {
            I32(r, 0x5c) = 0;
        }
    }
    if ((hard || (0x9c3 < ((I32(r, 0xf0) ^ I32(r, 0xf0) >> 0x1f) - (I32(r, 0xf0) >> 0x1f)) && hit != 3)) && I32(r, 0xc4) == 4) {
        if (hard && I32(r, 0x324) == 0)
            SfxEventQueue(5, r + 0x1c, r + 0xec);
        rec[4] = 0;
        rec[1] = 0;
        rec[5] = 0x50;
        rec[2] = 0x10;
        rec[3] = 0;
        rec[0] = 0;
        RiderApplyHit(r, (int)(rec + 3), (int)rec, 6);
    }
    I32(r, 0x28) = nx;
}

RR_REPLACE_FAST(RiderPhysicsStep, rr_RiderPhysicsStep, 4);
void __fastcall rr_RiderPhysicsStep(int p)
{
    if (I32(p, 0x160) == 0) {
        I32(p, 0x114) = 0;
        I32(p, 0x118) = 0;
        I8(p, 0x164) = 0;
    }
    RiderSpeedUpdate(p);
    RiderApplyImpulse(p);
    RiderOffRoad(p);
    if (I32(p, 0xc4) != 0x10) RiderPitchSmooth(p);
}

/* ---- state machines ---- */
/* switch the entry's mode: -1 = off (timer set 0xe10 ticks ahead), else a mode whose slot must exist and be live; returns the success flag */
RR_REPLACE_FAST(AnimSetMode, rr_AnimSetMode, 8);
unsigned __fastcall rr_AnimSetMode(int obj, char mode)
{
    unsigned slot;
    int t;
    if (mode != -1) {
        slot = *(unsigned *)(I32(obj, 8) + mode * 4);
        if (slot == 0 || *(int *)(slot + 0x10) == 0) return slot & 0xffffff00u;
    }
    *(char *)(obj + 0x10) = mode;
    *(unsigned char *)(obj + 0x11) = 0;
    *(unsigned char *)(obj + 0x18) = 0;
    if (mode != -1) {
        I32(obj, 0x14) = -1;
        return 1;
    }
    t = rec_featureAccum1.g_raceTime + 0xe10;
    I32(obj, 0x14) = t;
    return ((unsigned)t & 0xffffff00u) | 1;
}

RR_REPLACE_FAST(AnimSetSlot, rr_AnimSetSlot, 8);
unsigned char __fastcall rr_AnimSetSlot(int p1, int p2)
{
    char slot = (char)p2;
    unsigned v;
    if (slot == -1 || ((v = *(unsigned *)(*(int *)(p1 + 8) + slot * 4), v != 0) && *(int *)(v + 0x10) != 0)) { *(char *)(p1 + 0x12) = slot; return 1; }
    return 0;
}

RR_REPLACE_FAST(RoadObjectTick, rr_RoadObjectTick, 4);
void __fastcall rr_RoadObjectTick(int p)
{
    int *q = (int *)p;
    unsigned int uVar1;
    int bVar2 = 0, bVar3 = 0, bVar4 = 0, bVar5;
    int iVar7, iVar8, iVar9, iVar10, iVar11, iVar14, iVar15, iVar16;
    int *piVar12;
    char cVar13;
    int local_1c, local_14, local_10;

    if ((char)RiderStaysInPlay(p) == 0) return;
    if (q[0x7e] != 0) {
        q[0x7e] = q[0x7e] - q[6];
        if (q[0x7e] < 0) q[0x7e] = 0;
    }
    if ((q[0x73] & 1U) != 0) {
        unsigned char b6 = *(unsigned char *)(q + 0x30);
        if ((unsigned int)(q[7] - g_ringPos) + 0x400U < 0x2801) b6 |= 3; else b6 &= 0xfc;
        *(unsigned char *)(q + 0x30) = b6;
    }
    iVar8 = ((int)g_negLevel * q[0x71]) >> 8;
    iVar7 = q[0x3b];
    iVar9 = (iVar7 >> 9) + (iVar7 >> 12) + (iVar7 >> 7);
    iVar10 = (iVar9 * 0x300) >> 8;
    iVar7 = iVar10;
    if (iVar10 < 0x15) iVar7 = 0x14;
    iVar15 = iVar7 * 2;
    local_14 = 1000;
    if (q[0x7b] == 0 && ((uVar1 = (unsigned int)q[0x73]) & 1) == 0)
        q[0x7b] = (int)ObjectNeighbourFind(p, (&tbl_sideKinds)[uVar1], (int)uVar1, (iVar15 + 0x80) * 0x10);
    piVar12 = (int *)CandidateMatch(p, (char)q[0x7a], q[0x73], 0x3f, iVar7 << 5);
    q[0x7c] = (int)piVar12;
    local_1c = iVar8;
    if (piVar12 != 0) {
        local_14 = (int)PointDistance(p + 0x1c, (int)(piVar12 + 7), q[0x73]);
        if (local_14 < (iVar7 * 3) / 2) {
            uVar1 = *(unsigned int *)(q[0x7c] + 0xc4);
            if ((uVar1 & 0x10) == 0) {
                if (q[0x73] == 0) {
                    if (*(int *)(q[0x7c] + 0x108) < q[0x42]) {
                        cVar13 = (char)q[0x7a];
                        if (cVar13 == 0) {
                            int t = *(int *)(q[0x50] + 0x2c);
                            if (((t + ((t >> 31) & 0xff)) >> 8) < 2) goto LAB_e914;
                            cVar13 = 1;
                        } else {
                            goto LAB_e907;
                        }
                        goto LAB_e909;
                    }
                } else if (q[0x73] == 2 && (uVar1 & 0xc) == 0) {
                    cVar13 = (char)q[0x7a];
                    if (cVar13 < -1) {
                        cVar13 = cVar13 + 1;
                        goto LAB_e909;
                    }
                    {
                        int t = *(int *)(q[0x50] + 0x30);
                        if (-(int)cVar13 < ((t + ((t >> 31) & 0xff)) >> 8)) goto LAB_e907;
                    }
                }
            }
        }
        goto LAB_e914;
LAB_e907:
        cVar13 = cVar13 - 1;
LAB_e909:
        bVar2 = 1;
        *(char *)(q + 0x7a) = cVar13;
LAB_e914:
        if (!bVar2 && local_14 < iVar15) {
            iVar11 = q[0x73];
            if (iVar11 == 0) {
                iVar14 = *(int *)(q[0x7c] + 0x108);
            } else if (iVar11 == 1) {
                iVar14 = *(int *)(q[0x7c] + 0x10c);
            } else {
                if (iVar11 == 2) iVar14 = *(int *)(q[0x7c] + 0x108);
                else             iVar14 = *(int *)(q[0x7c] + 0x10c);
                iVar14 = -iVar14;
            }
            local_1c = (int)SteerApproachClamp(p + 0x1c, iVar9, iVar8, 0, q[0x7c] + 0x1c,
                                         (iVar14 >> 9) + (iVar14 >> 12) + (iVar14 >> 7), 300, iVar15, -iVar7, iVar11);
            bVar3 = 1;
        }
    }
    uVar1 = (unsigned int)q[0x73];
    if ((uVar1 & 1) == 0) {
        cVar13 = (char)q[0x7a];
        if (uVar1 == 0) {
            int t = *(int *)(q[0x50] + 0x2c);
            bVar5 = !(cVar13 < 0 || ((t + ((t >> 31) & 0xff)) >> 8) <= (int)cVar13);
        } else {
            int t = *(int *)(q[0x50] + 0x30);
            bVar5 = !(-1 < cVar13 || ((t + ((t >> 31) & 0xff)) >> 8) < -(int)cVar13);
        }
        if (!bVar5) {
            iVar7 = q[0x50];
            iVar11 = *(int *)(*(int *)(iVar7 + 0x28) + 0x2c);
            if (uVar1 == 0) {
                if (iVar11 != 3) iVar7 = *(int *)(iVar7 + 8);
            } else if (iVar11 != 1) {
                iVar7 = *(int *)(iVar7 + 0x18);
            }
            if (uVar1 == 0) {
                int t = *(int *)(iVar7 + 0x2c);
                bVar5 = !((char)q[0x7a] < 0 || ((t + ((t >> 31) & 0xff)) >> 8) <= (int)(char)q[0x7a]);
            } else {
                int t = *(int *)(iVar7 + 0x30);
                cVar13 = (char)q[0x7a];
                iVar11 = (t + ((t >> 31) & 0xff)) >> 8;
                bVar5 = !(-1 < cVar13 || (-iVar11 != (int)cVar13 && iVar11 <= -(int)cVar13));
            }
            if (!bVar5) {
                iVar14 = (-(unsigned int)(uVar1 == 0) & 0xfffffffe) + 1;
                iVar11 = (char)q[0x7a] + iVar14;
                if (uVar1 == 0) {
                    int t = *(int *)(iVar7 + 0x2c);
                    bVar5 = !(iVar11 < 0 || ((t + ((t >> 31) & 0xff)) >> 8) <= iVar11);
                } else {
                    int t = *(int *)(iVar7 + 0x30);
                    bVar5 = !(-1 < iVar11 || ((t + ((t >> 31) & 0xff)) >> 8) < -iVar11);
                }
                if (bVar5) *(char *)(q + 0x7a) = (char)q[0x7a] + (char)iVar14;
                if (q[0x73] == 0) {
                    int t = *(int *)(iVar7 + 0x2c);
                    iVar11 = (char)q[0x7a] - iVar14;
                    bVar5 = !(iVar11 < 0 || ((t + ((t >> 31) & 0xff)) >> 8) <= iVar11);
                } else {
                    int t = *(int *)(iVar7 + 0x30);
                    bVar5 = !(-1 < (char)q[0x7a] - iVar14 || ((t + ((t >> 31) & 0xff)) >> 8) < iVar14 - (char)q[0x7a]);
                }
                if (bVar5) {
                    *(char *)(q + 0x7a) = (char)q[0x7a] - (char)iVar14;
                } else {
                    bVar3 = 1;
                    local_1c = 0;
                    local_14 = 0;
                }
            }
        }
    }
    iVar7 = q[0x7b];
    if (iVar7 == 0 || local_1c < 1) goto LAB_edfc;
    uVar1 = (unsigned int)q[0x73];
    if (uVar1 == 0) {
        iVar11 = q[0x5e];
        iVar16 = *(int *)(*(int *)(iVar7 + 0xec) + 0x108) + 0xa0;
        iVar14 = iVar16 - q[7];
        local_10 = (*(int *)(iVar7 + 0x1c) - iVar16) + iVar11;
        iVar11 = (iVar14 - iVar11) >> 4;
    } else if (uVar1 == 1) {
        int t = *(int *)(iVar7 + 0x28);
        iVar11 = *(int *)(q[0xb] + 0xe0) - 0x60;
        local_10 = (q[0x5d] >> 8) + (((t + ((t >> 31) & 0xff)) >> 8) - iVar11);
        iVar11 = ((iVar11 * 0x100 - q[10]) - q[0x5d]) >> 12;
    } else if (uVar1 == 2) {
        iVar11 = q[0x5e];
        iVar14 = *(int *)(*(int *)(iVar7 + 0xec) + 0x10c) - 0xa0;
        local_10 = (iVar14 - *(int *)(iVar7 + 0x1c)) + iVar11;
        iVar14 = q[7] - iVar14;
        iVar11 = (iVar14 - iVar11) >> 4;
    } else {
        int t = *(int *)(iVar7 + 0x28);
        iVar11 = *(int *)(q[0xb] + 0xe4) + 0x60;
        local_10 = ((q[0x5d] >> 8) - ((t + ((t >> 31) & 0xff)) >> 8)) + iVar11;
        iVar11 = ((q[10] + iVar11 * -0x100) - q[0x5d]) >> 12;
    }
    if (0 < local_1c) {
        if ((uVar1 & 1) == 0 && iVar11 * 0x1000 < q[6] * local_1c * 200) {
            if (uVar1 == 0) iVar14 = *(int *)(*(int *)(iVar7 + 0x2c) + 0x2c);
            else            iVar14 = *(int *)(*(int *)(iVar7 + 0x2c) + 0x30);
            iVar14 = iVar14 + ((iVar14 >> 31) & 0xff);
            if ((iVar14 >> 8) < 1) local_1c = 0;
        }
        if (0 < local_1c && iVar11 <= local_14) {
            local_10 = local_10 >> 4;
            if (iVar11 < -6 && (-iVar11 != local_10 && iVar11 <= -local_10)) {
                q[0x7b] = 0;
            } else {
                iVar14 = *(int *)(iVar7 + 0xf0);
                if (iVar14 == 1 || iVar14 == 2) {
                    if (iVar14 == 2) iVar10 = -6;
                    if (iVar15 < 0x1a) iVar15 = 0x19;
                    if (iVar10 < iVar11) {
                        if (iVar11 < iVar15 && (local_1c = 0, 0 < iVar11)) {
                            local_1c = (int)SteerApproachClamp(p + 0x1c, iVar9, iVar8, 0, iVar7 + 0x1c, 0, 300, iVar15, -local_10, (int)uVar1);
                            for (; iVar11 * 0x1000 < q[6] * local_1c * 100; local_1c = local_1c / 2) {}
                        }
                    } else if (!bVar3) {
                        bVar4 = 1;
                    }
                }
            }
        }
    }
LAB_edfc:
    piVar12 = q + 0x77;
    q[0x78] = (int)(&tbl_sideSign)[q[0x73]] * 800;
    if (bVar2) {
        *piVar12 = (((*(int *)(q[0xb] + 0xcc) + (char)q[0x7a] * 0xfa + 0x7d) * 0x100 - q[10]) - *piVar12) / 2 + *piVar12;
    } else {
        *piVar12 = (*(int *)(q[0xb] + 0xcc) + (char)q[0x7a] * 0xfa + 0x7d) * 0x100 - q[10];
    }
    if (q[0x73] == 1) { *piVar12 = 0x32000;  q[0x78] = 0; }
    if (q[0x73] == 3) { *piVar12 = -0x32000; q[0x78] = 0; }
    if (0 < q[0x7e]) local_1c = 0;
    if (local_1c < 0) local_1c = 0;
    if (bVar4) local_1c = local_1c * 2;
    iVar7 = 0x12;
    if (iVar9 < local_1c / 2 || bVar4) iVar7 = 0x24;
    ObjectSetPositionWrap(p, (int)piVar12, local_1c * 100, (q[0x71] * iVar7) >> 8);
    iVar7 = (int)AbsDiff(q[7], rec_featureAccum1.g_camDist);
    if (iVar7 < 0xa01 || **(int **)(q[0x1e] + 8) == -1) {
        if (iVar7 < 0x501 || **(int **)(q[0x1e] + 4) == -1) cVar13 = 0; else cVar13 = 1;
    } else {
        cVar13 = 2;
    }
    AnimSetMode(p + 0x70, cVar13);
    AnimScriptStep(p + 0x70);
}

RR_REPLACE_FAST(RoadObjectHitReaction, rr_RoadObjectHitReaction, 4);
void __fastcall rr_RoadObjectHitReaction(int self)
{
    if (I32(self, 0x1a0) == g_playerRider && rand() % 10 == 1 && I32(self, 0x1cc) != 0)
        RRF_SfxEventQueue(0x12, self + 0x1c, self + 0xec);
    U8(self, 0x1f4) = 1;
    if ((I32(self, 0x1cc) & 1) && I32(self, 0x1f8) == 0) {
        I32(self, 0x1f8) = 0x3c;
        if (I32(I32(self, 0x1a0), 0xc4) & 0xc) I32(self, 0x1f8) = 0xf0;
    }
}
