/* race\ai.c - functions of the original's code range 0x4082f0-0x40a9d0, 0x4414a0-0x441730, 0x443c00-0x443cd0,
   regrouped from the hand ports (port_aipace.c, port_small27.c, port_small8.c, port_small10.c, port_small3.c, legacy_small.c, port_small26.c, legacy_v.c, port_small19.c, port_small13.c, port_small2.c, port_small21.c, port_small5.c, legacy_rider.c, port_small6.c, legacy_u.c, port_small20.c, legacy_n.c, port_small33.c, legacy_s2.c, port_small4.c, port_small12.c, port_small14.c, port_small18.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"
#include "../road/course_edit.h"
#include <mmsystem.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdarg.h>
#include <commctrl.h>

RR_DATA(int,           g_playerRider);
RR_DATA(int,           g_copRider);
RR_DATA(int,           tbl_aiAnims);
RR_DATA(int,           tbl_aiThrottleByClass);
RR_DATA(int,           tbl_levelThreshold);
RR_DATA(unsigned,      tbl_sideKinds);
RR_DATA(char,          tbl_aiProg0);
RR_DATA(char,          tbl_aiProg1);
RR_DATA(char,          tbl_aiProg2);
RR_DATA(char,          g_demoMode);
RR_DATA(char,          g_negLevel);
RR_DATA(int,           tbl_laneInfo);
RR_DATA(int,           tbl_riderLead);
#define tbl_laneSlotsA1_as_char (*(char *)&(*(int *)&rec_laneSlotsA1.tbl_laneSlotsA1))   /* the same variable with the type another part of this file uses */
#define tbl_laneSlotsB1_as_char (*(char *)&(*(int *)&rec_laneSlotsB1.tbl_laneSlotsB1))   /* the same variable with the type another part of this file uses */
#define g_raceTime_as_int (*(int *)&(*(unsigned *)&rec_featureAccum1.g_raceTime))   /* the same variable with the type another part of this file uses */

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define CONCAT44_(hi, lo) (((unsigned long long)(unsigned)(hi) << 32) | (unsigned long long)(unsigned)(lo))
#define CONCAT31_(hi, lo) (((unsigned)(hi) & 0xffffffu) << 8 | ((unsigned)(lo) & 0xffu))
#define I8(p, o)  (*(char *)((char *)(p) + (o)))
#define S8(p, o)  (*(signed char *)((char *)(p) + (o)))

unsigned __fastcall RRF_RiderInLaneSlots (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_RiderInLaneSlots@4=RiderInLaneSlots"))
unsigned __fastcall RRF_AiTargetUpdate (int ctl, int p, int flag);  __pragma(comment(linker, "/alternatename:@RRF_AiTargetUpdate@12=AiTargetUpdate"))
unsigned __fastcall RRF_AiAttackResolve (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_AiAttackResolve@4=AiAttackResolve"))
unsigned __stdcall Random(void);  __pragma(comment(linker, "/alternatename:_Random@0=Random"))
/* ---- rider state steps used by the post-race / pursuit logic ---- */
unsigned __fastcall RRF_AiCatchUpSteer (int self);  __pragma(comment(linker, "/alternatename:@RRF_AiCatchUpSteer@4=AiCatchUpSteer"))
unsigned __fastcall RRF_RiderSteerToRoad (int self);  __pragma(comment(linker, "/alternatename:@RRF_RiderSteerToRoad@4=RiderSteerToRoad"))
int __cdecl Random_x(void);  __pragma(comment(linker, "/alternatename:_Random_x=Random"))

#include "rider_slots.h"
static int is_chaser(int r)   /* (either police rider - rider_slots.c RrCopRec) */
{
    return RrCopRec(I32(r, 0x2fc));
}

/* how hard the rival 'other' is for rider r: 0 = none, 1 = easy, 2 = even, 3 = hard. Compares r's skill in the rival's attribute
   (row byte 0x165 of the rival's AI block: entry { current, target, bonus }) with a threshold that falls with the level and rises
   while the player's bike is badly damaged (+0x1fc < 4). */
static int rival_rating(int r, int other)
{
    char attr;
    int skill = 0, pen, ai;

    if (other == 0)
        return 0;
    attr = *(char *)(I32(I32(other, 0x2fc), 0x1d8) + 0x165);
    if (attr < 10) {
        ai = I32(I32(r, 0x2fc), 0x1d8);
        skill = (I32(ai, 4 + attr * 0xc) - I32(ai, attr * 0xc)) + I32(ai, attr * 0xc + 8);
    }
    pen = g_playerRider == 0 ? 0xf : I32(I32(g_playerRider, 0x2fc), 0x1fc);
    pen = pen < 4 ? 4 - pen : 0;
    if (skill < (int)((0x10 - pen) * 1000 + (unsigned)(*(unsigned char *)&rec_playerRecord.g_playerLevel) * -0x5dc))
        return 1;
    return ((int)((0x10 - pen) * 2000 + (unsigned)(*(unsigned char *)&rec_playerRecord.g_playerLevel) * -3000) <= skill) + 2;
}

/* r = AI rider; ai = its AI block (bike+0x1d8). Once per 60 ticks of ai+0x188 the 10 skill entries { cur, target, ... } drift toward their
   targets by the rates ai+300 / +0x130 / +0x134 (the chaser also counts down its patience ai+0x1a4). Then the nearest riders ahead
   (ai+0x16c) and behind (ai+0x170) within 0xa00 (0x5000 for the chaser) are found (AiFindAheadCandidate) and rated; the harder one (ties: the
   closer one) becomes the rival ai+0x168 with rating ai+0x174. The chaser drops a rival it cannot reach (AiDropRival). For the others
   the target speed ai+0x1a4 is set from the base speed for the level (ai+0x1bc[level]) by position: near the player by the
   tbl_rubberBand rubber band, otherwise by who is ahead / behind; it is cut when the player is down and far away. */
/* the Course Editor's AI drive (system\shutdown.c RR_TESTDRIVE=ai: the game's demo rider on the player's bike): that rider as fast and as aggressive as the AI goes
   (user, 2026-11-27 "the ai drive from course editor ... the best bike and most aggressive ai possible. it should just be a default thing") - its target speed the
   hardest level's base + 25 %, never held back; it takes the attack branch whenever it may (AiAttackTick).  Only in an AI drive: demo mode and RR_TESTDRIVE=ai */
extern int rr_testSkipping;   /* (shutdown.c) */
static int AiDriveRider(int r)
{   static int on = -1; if (on < 0) { char e[8]; on = GetEnvironmentVariableA("RR_TESTDRIVE", e, sizeof e) > 0 && e[0] == 'a'; }
    return (on || rr_testSkipping) && g_demoMode && r != 0 && r == g_playerRider; }
/* the computer riders' edge (user, 2026-12-03: "its currently too easy to win a game and when you are ahead you never see another computer player. can you add an
   additional advantage to the computer please and scale the advantage level 1 - level 5 (max)"): a percentage on top of a computer rider's engine force
   (physics.c RiderSpeedUpdate) and its target speed (AiSpeedControl, else it would only coast at its old target). Two parts, by level 1..5:
     flat      every computer rider, always:                          +3 +6 +9 +12 +15 %
     catch-up  a rider behind the player, by the gap: 0 within 4 pieces,
               growing to full 64 pieces back:                         +10 +16 +22 +28 +35 %
   so the pack stays in touch with a player who gets ahead. Not the player, not the police, not in the Course Editor's AI drive for the player.
   RR_AIEDGE=0 turns it off (comparisons), RR_AIEDGE=<n> scales it to n % of the above (100 = as listed). */
#include "rider_slots.h"
static int AiEdgeScale(void)
{   static int sc = -1; if (sc < 0) { char e[8]; int i; sc = 100; if (GetEnvironmentVariableA("RR_AIEDGE", e, sizeof e) > 0) { sc = 0; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) sc = sc * 10 + (e[i] - '0'); } }
    return sc; }
static const int flat[5] = { 3, 6, 9, 12, 15 }, catchup[5] = { 10, 16, 22, 28, 35 };
int rr_LevelEdgePct(int lv) { return flat[lv < 0 ? 0 : lv > 4 ? 4 : lv]; }   /* (the flat part, level 0..4: the track page's level panel - ui\menu_screen.c LevelModsDraw) */
/* the police at levels 4 and 5 (user, 2026-12-16 "at level 4 and 5 can you make the cops faster to keep up with the player"): the police rider's engine force and
   target speed up by level 4 / 5: flat +15 / +25 %, and behind the player a catch-up growing from 0 at 4 pieces to +20 / +30 % at 64 pieces back; levels 1..3 as
   the original.  RR_COPEDGE=0 off, RR_COPEDGE=<n> n % of it (100 = as listed) */
#define AI_COPCATCH5 150
static int CopEdgePct(int r)
{   static int sc = -1; int lv, gap, pct; static const int cflat[5] = { 0, 0, 0, 15, 25 }, ccatch[5] = { 0, 0, 0, 20, 30 };
    if (sc < 0) { char e[8]; int i; sc = 100; if (GetEnvironmentVariableA("RR_COPEDGE", e, sizeof e) > 0) { sc = 0; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) sc = sc * 10 + (e[i] - '0'); } }
    if (r == 0 || g_playerRider == 0) return 0;
    lv = rec_playerRecord.g_playerLevel; lv = lv < 0 ? 0 : lv > 4 ? 4 : lv;
    pct = cflat[lv];
    gap = (I32(g_playerRider, 0x1c) - I32(r, 0x1c)) >> 8;            /* pieces behind the player */
    {   static int old = -1; if (old < 0) { char e[4]; old = GetEnvironmentVariableA("RR_OLDCOPEDGE", e, sizeof e) > 0; }
        if (lv == 4 && !old) { if (gap > 2) pct += AI_COPCATCH5 * (gap >= 24 ? 22 : gap - 2) / 22; }   /* (level 5: closing in fast - user note 2026-12-19 City 4610 "cops on level 5
                                                                     should be able to speed up to catch up to their target extremely quickly": up to +AI_COPCATCH5 % from 2 pieces back, all
                                                                     of it at 24; RR_OLDCOPEDGE=1 the 2026-12-16 ramp) */
        else if (pct && gap > 4) pct += ccatch[lv] * (gap >= 64 ? 60 : gap - 4) / 60; }
    {   static int lg = -1; static unsigned lastk[2]; int ck = r == rr_cop2; unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime);   /* (test switch RR_COPLOG=1: every 3 s each police rider's speed against the player's) */
        if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_COPLOG", e, sizeof e) > 0; }
        if (lg && t / 90 != lastk[ck]) { char b[160]; static void (__stdcall *dl)(const char *); lastk[ck] = t / 90;
            if (!dl) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; }
            wsprintfA(b, "copedge t=%u lv=%d police%d speed %d lat %d player %d, %d pieces behind, edge %d%%", t, lv + 1, ck + 1, I32(r, 0xec), I32(I32(r, 0x2fc), 0x50) >> 8, I32(g_playerRider, 0xec), gap, pct * sc / 100); if (dl) dl(b); } }
    return pct * sc / 100;
}
int rr_HuntEdgePct(int r); void rr_HuntRival(int r, int *rival, int *sel); void rr_HuntSpeed(int r, int ai);   /* (race\rules.c: riders out for the player) */
int rr_AiEdgePct(int r)
{
    int i, lv, gap, pct, sc = AiEdgeScale();
    {   int h = rr_HuntEdgePct(r); if (h >= 0) return h; }   /* (a rider hunting the player: closing in hard - rules.c) */
    if (r != 0 && r != g_playerRider && is_chaser(r)) return CopEdgePct(r);   /* (the police: above) */
    if (sc == 0 || r == 0 || g_playerRider == 0 || r == g_playerRider || is_chaser(r)) return 0;
    for (i = 1; i < rr_slots - 1; i++) if (RrRiders()[i] == r) break;
    if (i >= rr_slots - 1) return 0;                                   /* not a computer rider (traffic, the police) */
    lv = rec_playerRecord.g_playerLevel; lv = lv < 0 ? 0 : lv > 4 ? 4 : lv;
    pct = flat[lv];
    gap = (I32(g_playerRider, 0x1c) - I32(r, 0x1c)) >> 8;            /* pieces behind the player */
    if (gap > 4) pct += catchup[lv] * (gap >= 64 ? 60 : gap - 4) / 60;
    return pct * sc / 100;
}

RR_REPLACE_FAST(AiSpeedControl, rr_AiSpeedControl, 4);
void __fastcall rr_AiSpeedControl(int r)
{
    int ai, range, ahead, behind, rival, sel, a, b, v, d1, d2;
    int *e;
    char i;

    ai = I32(I32(r, 0x2fc), 0x1d8);
    range = is_chaser(r) ? 0x5000 : 0xa00;
    while (0x3b < I32(ai, 0x188)) {
        if (is_chaser(r)) {
            v = I32(ai, 0x1a4) - 1;
            I32(ai, 0x1a4) = v;
            if (v < 0x32)
                I32(ai, 0x1a4) = I32(ai, 0x1bc + (unsigned)(*(unsigned char *)&rec_playerRecord.g_playerLevel) * 4);
        }
        i = 0;
        do {
            e = (int *)(ai + i * 0xc);
            if (e[0x1e] != e[0]) {
                if (e[0x1e] < e[0]) {
                    e[0] -= I32(ai, 300);
                    if (e[0] < e[0x1e]) e[0] = e[0x1e];
                } else {
                    e[0] += I32(ai, 300);
                    if (e[0x1e] < e[0]) e[0] = e[0x1e];
                }
            }
            if (e[1] != e[0x1f]) {
                if (e[0x1f] < e[1]) {
                    e[1] -= I32(ai, 0x130);
                    if (e[1] < e[0x1f]) e[1] = e[0x1f];
                } else {
                    e[1] += I32(ai, 0x130);
                    if (e[0x1f] < e[1]) e[1] = e[0x1f];
                }
            }
            if (e[2] != e[0x20]) {
                if (e[0x20] < e[2]) {
                    e[2] -= I32(ai, 0x134);
                    if (e[2] < e[0x20]) e[2] = e[0x20];
                } else {
                    e[2] += I32(ai, 0x134);
                    if (e[0x20] < e[2]) e[2] = e[0x20];
                }
            }
            i++;
        } while (i < 10);
        I32(ai, 0x188) = I32(ai, 0x188) - 0x3c;
    }

    ahead = (int)AiFindAheadCandidate(r, 1, range);
    I32(ai, 0x16c) = ahead;
    behind = (int)AiFindAheadCandidate(r, 0, range);
    I32(ai, 0x170) = behind;
    I32(ai, 0x178) = rival_rating(r, ahead);
    a = I32(ai, 0x178);
    I32(ai, 0x17c) = rival_rating(r, behind);
    b = I32(ai, 0x17c);

    /* the harder rival; on a tie the closer one */
    sel = a;
    rival = ahead;
    if ((char)a <= (char)b) {
        sel = b;
        rival = behind;
        if ((char)b <= (char)a) {
            if (behind == 0) {
                sel = a;
                rival = ahead;
                if (ahead == 0)
                    sel = 0, rival = 0;
            } else if (ahead == 0) {
                sel = b;
                rival = behind;
            } else {
                d2 = I32(r, 0x1c) - I32(behind, 0x1c);
                if (d2 < 0) d2 = -d2;
                d1 = I32(r, 0x1c) - I32(ahead, 0x1c);
                if (d1 < 0) d1 = -d1;
                if (d1 <= d2) {
                    sel = a;
                    rival = ahead;
                }
            }
        }
    }
    if (is_chaser(r) && rival != 0 && (I32(rival, 0xe4) == 0 || (I32(rival, 0x324) == 0 && rec_sndPlayerEngine.g_raceState == 4))) {
        rival = 0;
        sel = 0;
    }
    rr_HuntRival(r, &rival, &sel);   /* (rules.c: a police rider / grudge rider / assassin out for the player takes the player) */
    I32(ai, 0x168) = rival;
    I32(ai, 0x174) = sel;
    if (is_chaser(r)) { rr_HuntSpeed(r, ai); return; }

    /* target speed */
    I32(ai, 0x1a4) = I32(ai, 0x1bc + (unsigned)(*(unsigned char *)&rec_playerRecord.g_playerLevel) * 4);
    I32(ai, 0x1a0) = I32(ai, 0x1a8 + (unsigned)(*(unsigned char *)&rec_playerRecord.g_playerLevel) * 4);
    if ((I32(ai, 0x16c) == g_playerRider || I32(ai, 0x170) == g_playerRider) && g_playerRider != 0) {
        /* next to the player: rubber band by distance */
        d1 = (I32(r, 0x1c) - I32(g_playerRider, 0x1c)) >> 8;
        if (d1 < -9) d1 = -9;
        else if (9 < d1) d1 = 10;
        I32(ai, 0x1a4) = ((*(int *)(&(*(char *)&rec_riderStateHandlers.tbl_rubberBand) + d1 * 4) + 100) * I32(ai, 0x1a4)) / 100;
    } else if (I32(ai, 0x168) != 0 && I32(ai, 0x174) == 3) {
        v = I32(ai, 0x1a4);
        I32(ai, 0x1a4) = ((int)(v + (v >> 0x1f & 7U)) >> 3) + v;
    } else {
        v = I32(ai, 0x1a4);
        switch ((I32(ai, 0x16c) != 0 ? 2 : 0) | (I32(ai, 0x170) != 0)) {
        case 0:
            if (g_playerRider == 0 || I32(r, 0x1c) <= I32(g_playerRider, 0x1c))
                I32(ai, 0x1a4) = ((int)(v + (v >> 0x1f & 3U)) >> 2) + v;
            else
                I32(ai, 0x1a4) = (int)(((*(unsigned char *)&rec_playerRecord.g_playerLevel) + 0x2c) * v * 2) / 100;
            break;
        case 1:
            I32(ai, 0x1a4) = ((int)(v + (v >> 0x1f & 0xfU)) >> 4) + v;
            break;
        case 2:
            I32(ai, 0x1a4) = (int)(((*(unsigned char *)&rec_playerRecord.g_playerLevel) + 0x5e) * v) / 100;
            break;
        case 3:
            if (g_playerRider == 0 || I32(r, 0x1c) <= I32(g_playerRider, 0x1c))
                I32(ai, 0x1a4) = ((int)(v + (v >> 0x1f & 0x1fU)) >> 5) + v;
            else
                I32(ai, 0x1a4) = (((int)((*(unsigned char *)&rec_playerRecord.g_playerLevel) - 6) / 2 + 100) * v) / 100;
            break;
        }
    }
    { int edge = rr_AiEdgePct(r); if (edge) I32(ai, 0x1a4) = I32(ai, 0x1a4) * (100 + edge) / 100; }   /* (the computer's edge, above) */
    {   /* RR_AIEDGELOG=1: every 600 ticks, how the field sits around the player (riders ahead, within 30 pieces behind, the nearest behind) */
        static int lg = -1; static unsigned last = 0xffffffffu;
        if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_AIEDGELOG", e, sizeof e) > 0; }
        int first = 0, k0; if (lg) for (k0 = 1; k0 < rr_slots - 1 && !first; k0++) first = RrRiders()[k0];
        if (lg && g_playerRider && r == first &&(*(unsigned *)&rec_featureAccum1.g_raceTime) / 600 != last) {
            int k, o, d, ahead = 0, close = 0, best = 0x7fffffff; char b[120]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll");
            last = (*(unsigned *)&rec_featureAccum1.g_raceTime) / 600;
            for (k = 1; k < rr_slots - 1; k++) { o = RrRiders()[k]; if (!o) continue; d = (I32(g_playerRider, 0x1c) - I32(o, 0x1c)) >> 8;
                if (d < 0) ahead++; else { if (d <= 30) close++; if (d < best) best = d; } }
            wsprintfA(b, "aiedge t=%u lv=%d ahead=%d within30=%d nearestBehind=%d", (*(unsigned *)&rec_featureAccum1.g_raceTime), rec_playerRecord.g_playerLevel + 1, ahead, close, best == 0x7fffffff ? -1 : best);
            dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(b); }
    }
    if (g_playerRider != 0 && I32(g_playerRider, 0x2f4) != 0 && 0xa00 < (int)AbsDiff(I32(g_playerRider, 0x1c), I32(r, 0x1c))) {
        if ((*(unsigned char *)&rec_playerRecord.g_playerLevel) == 3) {
            v = I32(ai, 0x1a4) * 3;
            I32(ai, 0x1a4) = (int)(v + (v >> 0x1f & 3U)) >> 2;
        } else if ((*(unsigned char *)&rec_playerRecord.g_playerLevel) != 4) {
            I32(ai, 0x1a4) = I32(ai, 0x1a4) / 2;
        }
    }
    rr_HuntSpeed(r, ai);   /* (rules.c: at the player's speed once alongside) */
    if (AiDriveRider(r)) { int l, top = 0, top2 = 0; for (l = 0; l < 5; l++) { if (I32(ai, 0x1bc + l * 4) > top) top = I32(ai, 0x1bc + l * 4); if (I32(ai, 0x1a8 + l * 4) > top2) top2 = I32(ai, 0x1a8 + l * 4); }
        I32(ai, 0x1a4) = top + top / 4; I32(ai, 0x1a0) = top2; }   /* (the AI drive: flat out) */
    if (AiDriveRider(r)) { static int sg = -1, n; if (sg < 0) { char e[4]; sg = GetEnvironmentVariableA("RR_TD_SURGE", e, sizeof e) > 0 && e[0] == '1'; }   /* test switch RR_TD_SURGE=1 (the update videos, user 2026-12-30 "dont have the bike sitting on the same RPM should rev up or rev down"): the AI drive eases off to 60 % of its speed every other speed check, then flat out again */
        if (sg && (n++ & 1)) I32(ai, 0x1a4) = I32(ai, 0x1a4) * 60 / 125; }
}

/* ---- AI behaviour chooser ---- */
/* pick the next behaviour state (AiSetState sets it) of AI rider `o` from its mode (+0x2f4), its planner record (+0x2fc -> +0x1d8) and the rival at +0x168 */
RR_REPLACE_FAST(AiChooseBehaviour, rr_AiChooseBehaviour, 4);
void __fastcall rr_AiChooseBehaviour(int o)
{
    int plan = I32(I32(o, 0x2fc), 0x1d8);
    int mode = I32(o, 0x2f4);
    int rival = I32(plan, 0x168);
    int d, idx;

    if (mode != 0) {
        if (mode != 2 && mode != 3) {
            AiSetState(o, 9, 0);
            return;
        }
        AiSetState(o, 8, 0);
        return;
    }
    if (rival == 0 || I32(rival, 0x2c) == 0) {
        if (I32(plan, 0x160) != 1)
            AiSetState(o, 1, 0);
        return;
    }
    if ((char)RiderInLaneSlots(o) != 0)
        return;

    switch (I32(plan, 0x174)) {
    case 1:
        if ((char)RiderIsBehind(o, rival) != 0)
            AiSetState(o, 2, rival);
        else
            AiSetState(o, 1, rival);
        return;
    case 2:
        d = I32(o, 0x28) + I32(I32(o, 0x2c), 0xcc) * -0x100;
        idx = d + (d >> 0x1f & 0xffU);
        idx = (int)((long long)CONCAT44_(idx >> 0x1f, idx >> 8) / 0xfa) - (unsigned)(d < 0);
        if (-1 < idx) {
            int n = I32(I32(o, 0x2c), 0x2c);
            if (idx < (int)(n + (n >> 0x1f & 0xffU)) >> 8) {
                if ((char)AiRidersInteract(o, rival) != 0) {
                    AiSetState(o, 3, rival);
                    return;
                }
            }
        }
        d = I32(rival, 0x28) + I32(I32(rival, 0x2c), 0xcc) * -0x100;
        idx = d + (d >> 0x1f & 0xffU);
        idx = (int)((long long)CONCAT44_(idx >> 0x1f, idx >> 8) / 0xfa) - (unsigned)(d < 0);
        if (-1 < idx) {
            int n = I32(I32(rival, 0x2c), 0x2c);
            if (idx < (int)(n + (n >> 0x1f & 0xffU)) >> 8) {
                if ((char)ObjectsOverlapX(o, rival) != 0) {
                    AiSetState(o, 5, rival);
                    return;
                }
            }
        }
        AiSetState(o, 1, rival);
        return;
    case 3:
        if ((char)AiRidersInteract(o, rival) != 0)
            AiSetState(o, 3, rival);
        else
            AiSetState(o, 4, rival);
        return;
    default:
        return;
    }
}

/* find a kind-8 candidate for the owner that is ahead of the player's own marker; returns its id (+0x1c4) or 0 */
RR_REPLACE_FAST(AiFindAheadCandidate, rr_AiFindAheadCandidate, 12);
int __fastcall rr_AiFindAheadCandidate(int obj, char side, int c)
{
    int *cand = *(int **)(obj + 0x2fc);
    int same = (RrCopRec((int)cand));
    do {
        cand = (int *)ObjectNeighbourSearch((int)cand, 8, side, c);
        if (cand == NULL) return 0;
    } while (((cand[10] >> 8 <= I32(cand[0xb], 0xe0)) || (I32(cand[0xb], 0xe4) <= cand[10] >> 8)) && !same);
    return cand[0x71];
}

/* ---- small state updates ---- */
/* clamp-accumulate the three-vector at lane*3 of the rider's record with the vector at param_3*3, limits +-0x100000 */
RR_REPLACE_FAST(RiderVectorAccumulate, rr_RiderVectorAccumulate, 12);
void __fastcall rr_RiderVectorAccumulate(int a, int b, char which)
{
    int ra = I32(I32(a, 0x2fc), 0x1d8);
    int rb = I32(I32(b, 0x2fc), 0x1d8);
    if (*(char *)(rb + 0x165) < '\n') {
        char i = 0;
        do {
            int *p = (int *)(ra + (*(char *)(rb + 0x165) * 3 + (int)i) * 4);
            int idx;
            *p += I32(ra, 0xf0 + ((int)i + which * 3) * 4);
            idx = *(char *)(rb + 0x165) * 3 + (int)i;
            if (0x100000 < I32(ra, idx * 4)) I32(ra, idx * 4) = 0x100000;
            idx = *(char *)(rb + 0x165) * 3 + (int)i;
            if (I32(ra, idx * 4) < -0x100000) I32(ra, idx * 4) = (int)0xfff00000;
            i++;
        } while (i < 3);
    }
}

/* switch the active state of obj's sub-record to `state` (resets its counters) and remember `arg` */
RR_REPLACE_FAST(AiSetState, rr_AiSetState, 12);
void __fastcall rr_AiSetState(int obj, int state, int arg)
{
    int rec = I32(I32(obj, 0x2fc), 0x1d8);
    if (I32(rec, 0x160) != state) {
        I32(rec, 0x160) = state;
        *(unsigned char *)(rec + 0x164) = 0;
        I32(rec, 0x138 + *(char *)(rec + 0x160) * 4) = 0;
        I32(rec, 0x168) = arg;
    }
}

RR_REPLACE(AiNoop, rr_AiNoop);
void __cdecl rr_AiNoop(void) { }

/* ---- AI overtake target ---- */
/* choose the rival to aim at (nearest within the window, NearestRiderInWindow), set the goal position (+0x194..) beside it and the speed goal (+0x19c); returns 1 unless there is no rival */
RR_REPLACE_FAST(AiChooseOvertakeTarget, rr_AiChooseOvertakeTarget, 4);
unsigned __fastcall rr_AiChooseOvertakeTarget(int *self)
{
    int rec = ((int *)self[0xbf])[0x76];
    int dist;
    int *rival = (int *)NearestRiderInWindow((int)self, self[0xbf], 0x3f, 0, 0x96, 0x960, 0xc000, (int)&dist);
    int *prev;
    int gap, rrec, lane, side, sh, t;
    unsigned dl, sg;
    I32(rec, 0x180) = (int)rival;
    prev = NULL;
    if (rival == NULL || (prev = *(int **)(rec + 0x168), prev == rival)) {
        I32(rec, 0x180) = 0;
        return (unsigned)prev & 0xffffff00u;
    }
    /* (rival size + own size) / 2 + 0x5000, from the two ObjectSizeClass results */
    {
        int sizeRival = (int)ObjectSizeClass((int)rival);
        int sizeSelf = (int)ObjectSizeClass((int)self);
        gap = (sizeSelf + sizeRival) / 2 + 0x5000;
    }
    t = I32(I32(rec, 0x180), 0x28);
    if (self[10] <= t) gap = -gap;
    rrec = I32(I32(rec, 0x180), 0x2c);
    sh = t + I32(rrec, 0xcc) * -0x100 + gap;
    t = sh + ((sh >> 31) & 0xff);
    lane = (int)(char)((char)((long long)CONCAT44_(t >> 31, t >> 8) / 0xfa) - (sh < 0));
    if (((I32(rrec, 0x2c) + ((I32(rrec, 0x2c) >> 31) & 0xff)) >> 8 <= lane) ||
        ((side = (I32(rrec, 0x30) + ((I32(rrec, 0x30) >> 31) & 0xff)) >> 8), (-lane != side && lane <= -side)))
        gap = -gap;
    I32(rec, 0x198) = I32(I32(rec, 0x180), 0x1c) + 0x3c0;
    I32(rec, 0x194) = I32(I32(rec, 0x180), 0x28) + gap;
    dl = (unsigned)(self[7] - I32(I32(rec, 0x180), 0x1c));
    sg = (unsigned)((int)dl >> 31);
    if (0x24 < dist && 799 < (int)((dl ^ sg) - sg)) {
        if (dist < 0x4b) {
            int goal = (int)AiSteeringEstimate((int)self);
            int adj;
            I32(rec, 0x19c) = goal;
            adj = goal + ((goal >> 31) & 3);
            I32(rec, 0x19c) = goal - (adj >> 2);
            return CONCAT31_(adj >> 10, 1);
        }
        gap = (int)AiSteeringEstimate((int)self);
        I32(rec, 0x19c) = gap;
        return CONCAT31_((unsigned)gap >> 8, 1);
    }
    {
        unsigned ang = Angle8Between((int)(self + 7), I32(rec, 0x180) + 0x1c);
        gap = (int)((ang ^ (unsigned)((int)ang >> 31)) - (unsigned)((int)ang >> 31));
        if (gap < 0xf) {
            gap = (int)AiSteeringEstimate((int)self);
            gap = gap / 2;
            I32(rec, 0x19c) = gap;
        }
    }
    return CONCAT31_((unsigned)gap >> 8, 1);
}

RR_REPLACE_FAST(AiOvertakeTick, rr_AiOvertakeTick, 4);
void __fastcall rr_AiOvertakeTick(int p)
{
    if ((char)AiChooseOvertakeTarget(p) == 0) AiSteerBackToLane(p);
    RiderSteerToRoad(p);
}

/* steering estimate: |average heading delta| over 4 nodes decides how much of the base value (+0x1a4) is kept */
RR_REPLACE_FAST(AiSteeringEstimate, rr_AiSteeringEstimate, 4);
int __fastcall rr_AiSteeringEstimate(int obj)
{
    int rec = I32(I32(obj, 0x2fc), 0x1d8);
    int chain = (int)RoadChainStep(I32(obj, 0x2c), 0x800);
    int avg = (int)RoadAngleAverage(chain, 4);
    int base = I32(rec, 0x1a4);
    int mag = (avg ^ (avg >> 31)) - (avg >> 31);
    int low = base - ((base + ((base >> 31) & 3)) >> 2);
    if (0x30000 < mag) {
        int half = low / 2;
        return (low - (((half << 8) / 0x600) * (mag >> 8) >> 8)) + half;
    }
    return base;
}

/* steering target for a rider that left its lane: aim at the lane edge scaled by how fast the heading is changing */
RR_REPLACE_FAST(AiSteerBackToLane, rr_AiSteerBackToLane, 4);
void __fastcall rr_AiSteerBackToLane(int o)
{
    int rec = I32(I32(o, 0x2fc), 0x1d8);
    { int RrWingBike(int b); if (RrWingBike(o)) { AiLookaheadGoal(o); return; } }   /* (in his place through the bends too) */
    if ((I32(o, 0x1c) >> 8) - (I32(rec, 0x198) >> 8) != -0x3c0) {
        int seg = I32(o, 0x2c);
        int avg = (int)RoadAngleAverage(seg, 8);
        int mag = (avg ^ (avg >> 31)) - (avg >> 31);
        int spd, goal, left, half, scaled, ofs;
        if (mag < 0x30000) {
            AiLookaheadGoal(o);
            return;
        }
        spd = I32(o, 0xec);
        goal = (int)AiSteeringEstimate(o);
        if ((spd >> 12) + (spd >> 7) + (spd >> 9) < goal / 2) {
            AiLookaheadGoal(o);
            return;
        }
        left = I32(seg, 0xe0);
        half = (I32(seg, 0x2c) / 2) * 0x100;
        spd = I32(seg, 0x30);
        if (0x60000 < mag) mag = 0x60000;
        ofs = ((mag << 8) / 0x60000) * half >> 8;
        if (avg < 0) ofs = -ofs;
        I32(rec, 0x198) = I32(o, 0x1c) + 0x3c0;
        I32(rec, 0x194) = ofs + (left + spd) * 0x100 + half;
        I32(rec, 0x19c) = goal;
        scaled = I32(o, 0x28);
        if (avg < 1) {
            if (scaled < I32(rec, 0x194)) I32(rec, 0x194) = scaled;
        } else if (I32(rec, 0x194) < scaled) {
            I32(rec, 0x194) = scaled;
            return;
        }
    }
}

/* position of the target along the lookahead; the heading diff for lane kinds 1 / 2 and the lookahead offsets - sets the rider's AI goal fields (+0x194..+0x19c) */
/* a Course Editor fork ahead (user, 2026-11-23 "the ai seems to have problems picking which fork they want to go to, they seem to decide last minute i saw the ai
   hard steer left in the right lane"): the goal lane is counted from the road's lane grid (+0xcc, laneR), and its 4 lanes become 2 on each road at the split -
   a rider's lane 1 of 4 (375) became A's lane 0 (125), one in the right lanes (875) B's lane 0 (625): every one cut across just past the split (the originals' lanes
   sit either side of the centre line, the same lane on both).  Within CE_AIFORKLEAD pieces of the fork the rider picks its road (the side of the split line it is
   on then - A with forks off) and aims at that road's lane there: it moves over early and calmly, and on the fork the goal is the same lane */
#define CE_AIFORKLEAD 40
/* test switch RR_TESTLANE=n (an AI drive): the player's bike rides n road units in from the left edge of its road and takes every fork's A - for riding one lane through a
   stretch (user, 2026-12-03 "in fork A can you try get to the most left lane on the city map").  AiTestLane(0) = on, AiTestLane(1) = n */
static int rr_AiForkMargin(void) { static int v; char e[4]; if (!v) v = GetEnvironmentVariableA("RR_OLDFORKRAIL", e, sizeof e) > 0 ? 60 : 110; return v; }   /* a rider's goal so far inside a fork road's edges: clear of the rails (RR_OLDFORKRAIL=1: 60, as before) */
static int AiTestLane(int want)
{   static int on = -1, n; char e[16];
    if (on < 0) { on = GetEnvironmentVariableA("RR_TESTLANE", e, sizeof e) > 0; { char *q = e; int ng = *q == '-'; n = 0; q += ng; while (on && *q >= '0' && *q <= '9') n = n * 10 + *q++ - '0'; if (ng) n = -n;   /* (-n: outside it, on the footpath) */ } }
    return want ? n : on; }
static int AiForkAheadLane(int obj, int *dist)   /* the section to count the goal lane from: the road this rider takes at an editor fork ahead (*dist pieces on); 0 = none ahead */
{   int s = I32(obj, 0x2c), i, sx, ss, blk, a;
    if (!s || *(char *)(I32(s, 0x28) + 0x1c) == 2) return 0;
    for (i = 1, s = I32(s, 8); i <= CE_AIFORKLEAD && s; i++, s = I32(s, 8)) if (*(char *)(I32(s, 0x28) + 0x1c) == 2) break;
    if (!s || i > CE_AIFORKLEAD || !rr_CeForkSplit(I32(I32(s, 0x28), 8), &sx, &ss)) return 0;   /* (the piece's road position - the section's +4 counts from its course block's start) */
    *dist = i; blk = I32(s, 0x28); a = I32(blk, 0xc);
    {   static int fb = -1; if (fb < 0) { char e[4]; fb = GetEnvironmentVariableA("RR_TESTFORKB", e, sizeof e) > 0; }   /* (test switch RR_TESTFORKB=1: the player's bike (an AI drive) takes every fork's B) */
        if (fb && obj == g_playerRider) return I32(blk, 0x10); }
    if (obj == g_playerRider && AiTestLane(0)) return a;   /* (test switch RR_TESTLANE: the player's bike takes A - B with RR_TESTFORKB) */
    if ((I32(obj, 0x28) >> 8) < I32(a, 0xe4)) return a;
    return I32(blk, 0x10); }

RR_REPLACE_FAST(AiLookaheadGoal, rr_AiLookaheadGoal, 4);
void __fastcall rr_AiLookaheadGoal(int obj)
{
    int rec = I32(I32(obj, 0x2fc), 0x1d8);
    char mode = *(char *)(rec + 0x18c);
    int node = I32(I32(obj, 0x2c), 0x10);
    int k, avg, dist = 0, fk = AiForkAheadLane(obj, &dist), g;
    int lanes, pass, gl[2];   /* (the goal lane on this road, and on the road it takes at a Course Editor fork ahead - eased from the one to the other over the
                                 CE_AIFORKLEAD pieces: the rider drifts across, no snap; the bend ahead its own road's) */
    for (pass = 0; pass < (fk ? 2 : 1); pass++) { lanes = pass ? fk : node;
    if (mode == 0) {
        k = 0;
    } else if (mode == 1) {
        k = (((I32(lanes, 0x2c) + ((I32(lanes, 0x2c) >> 31) & 0xff)) >> 8) - 1) / 2;
    } else if (mode == 2) {
        unsigned u = (unsigned)(((I32(lanes, 0x2c) + ((I32(lanes, 0x2c) >> 31) & 0xff)) >> 8) - 1);
        unsigned s = (int)u >> 31;
        k = (int)((u ^ s) - s);
    } else {
        k = 0;
    }
    gl[pass] = (I32(lanes, 0xcc) + k * 0xfa) * 0x100;
    if (pass && rr_AiForkMargin() != 60 && I32(fk, 0xe4) - I32(fk, 0xe0) >= 300) {   /* (well inside the road it takes before the split: on the line between the two a nudge sent him down the other) */
        int lo = (I32(fk, 0xe0) + rr_AiForkMargin()) << 8, hi = (I32(fk, 0xe4) - rr_AiForkMargin()) << 8; if (gl[1] < lo) gl[1] = lo; else if (gl[1] > hi) gl[1] = hi; } }
    g = gl[0];
    if (fk) { double t = (double)(CE_AIFORKLEAD - dist) / (CE_AIFORKLEAD - 4); if (t > 1) t = 1; if (t < 0) t = 0; g = gl[0] + (int)((gl[1] - gl[0]) * t * t * (3 - 2 * t)); }   /* (on it 4 pieces before the split) */
    if (obj == g_playerRider && AiTestLane(0)) g = (I32(fk ? fk : node, 0xe0) + AiTestLane(1)) << 8;   /* (RR_TESTLANE=n: n in from the left edge of the road it takes) */
    I32(rec, 0x198) = I32(obj, 0x1c) + 0x3c0;
    avg = RoadAngleAverage(node, 8);
    I32(rec, 0x194) = ((avg + ((avg >> 31) & 7)) >> 3) + g + I32(rec, 400);
    { int rr_WingLane(int r, int *lat), wl; if (rr_WingLane(obj, &wl)) I32(rec, 0x194) = ((avg + ((avg >> 31) & 7)) >> 3) + wl; }   /* (a wingman: his place in the formation - rules.c) */
    {   int sx, ss, half = *(char *)(node + 0x36) & 3; static int old = -1; char e[4];   /* on a Course Editor fork's road the goal kept on it, 60 in from its lane edges: a road half as wide as
                                                                                            the one the bends' lead (avg / 8, up to ~200) was made for - Pacific Highway fork 2's A, the rider
                                                                                            carried over its edge in a bend and down (2026-12-13, its roads made both ways).  RR_OLDAIGOAL=1: as before */
        if (old < 0) old = GetEnvironmentVariableA("RR_OLDAIGOAL", e, sizeof e) > 0;
        if (!old && (half == 1 || half == 2) && rr_CeForkSplit(I32(obj, 0x1c), &sx, &ss) && I32(node, 0xe4) - I32(node, 0xe0) >= 300) {
            int mg = rr_AiForkMargin(), lo = (I32(node, 0xe0) + mg) << 8, hi = (I32(node, 0xe4) - mg) << 8;
            if (I32(rec, 0x194) < lo) I32(rec, 0x194) = lo; else if (I32(rec, 0x194) > hi) I32(rec, 0x194) = hi; }
        {   int own = I32(obj, 0x2c), oh;   /* ... and on the road he is on till he is past the join: a rider on A made for the lanes beyond it (B's side) from 8 pieces before - into the rail
                                               between the roads and pinned there (user 2026-12-24 City "the safety rail on the join and riders got stuck in it"; FORKS.md 42) */
            if (!old && rr_AiForkMargin() != 60 && half != 1 && half != 2 && (unsigned)own >= 0x10000u && ((oh = *(char *)(own + 0x36) & 3) == 1 || oh == 2) && rr_CeForkSplit(I32(obj, 0x1c), &sx, &ss) && I32(own, 0xe4) - I32(own, 0xe0) >= 300) {
                int mg = rr_AiForkMargin(), lo = (I32(own, 0xe0) + mg) << 8, hi = (I32(own, 0xe4) - mg) << 8;
                if (I32(rec, 0x194) < lo) I32(rec, 0x194) = lo; else if (I32(rec, 0x194) > hi) I32(rec, 0x194) = hi; } } }
    I32(rec, 0x19c) = AiSteeringEstimate(obj);
    { static int on = -1; char e[4], b[160]; void (__stdcall *dl)(const char *); if (on < 0) on = GetEnvironmentVariableA("RR_AIFORKLOG", e, sizeof e) > 0;
      static int l0 = 90, l1 = 160, rd;
      if (on && !rd) { char r[24]; int n = GetEnvironmentVariableA("RR_AIFORKLOG", r, sizeof r), i = 0, a = 0, z = 0; rd = 1;   /* ("<from> <to>": these road positions logged) */
          if (n > 0 && n < (int)sizeof r && r[0] >= '0' && r[0] <= '9') { while (r[i] >= '0' && r[i] <= '9') a = a * 10 + r[i++] - '0'; while (r[i] == ' ') i++; while (r[i] >= '0' && r[i] <= '9') z = z * 10 + r[i++] - '0'; if (z > a) { l0 = a; l1 = z; } } }
      if (on && (dl = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog")) != 0 && (I32(obj, 0x1c) >> 8) > l0 && (I32(obj, 0x1c) >> 8) < l1) { wsprintfA(b, "aigoal %x road %d x %d mode %d fk %x goal %d | node %x lanes %d cc %d e0 %d e4 %d", obj, I32(obj, 0x1c) >> 8, I32(obj, 0x28) >> 8, mode, fk, I32(rec, 0x194) >> 8,
          node, I32(node, 0x2c) >> 8, I32(node, 0xcc), I32(node, 0xe0), I32(node, 0xe4)); dl(b); } }
}

/* low byte = a.pos + a.size < b.pos - b.size (fields +0x1c, +0x178); upper 24 bits are the raw sum's, as the original left them */
RR_REPLACE_FAST(RiderIsBehind, rr_RiderIsBehind, 8);
unsigned __fastcall rr_RiderIsBehind(int a, int b)
{
    int sum = I32(a, 0x1c) + I32(a, 0x178);
    return ((unsigned)sum & 0xffffff00u) | (unsigned)(sum < I32(b, 0x1c) - I32(b, 0x178));
}

/* ---- AI interaction ---- */
/* do riders a and b touch / interact: both past their cooldown, within the lane-window of rider a's class, and the random roll passes */
RR_REPLACE_FAST(AiRidersInteract, rr_AiRidersInteract, 8);
int __fastcall rr_AiRidersInteract(int a, int b)
{
    int oa = I32(a, 0x2fc);
    int ob, cls, thr, roll;
    unsigned d, s;
    if (*(unsigned *)(oa + 0x1d0) < (*(unsigned *)&rec_featureAccum1.g_raceTime)) {
        ob = I32(b, 0x2fc);
        if (*(unsigned *)(ob + 0x1d0) < (*(unsigned *)&rec_featureAccum1.g_raceTime)) {
            cls = I32(I32(oa, 0x1d8), 0x1d4);
            d = (unsigned)(((I32(a, 0xec) - I32(ob, 0xec)) >> 4) - I32(ob, 0x1c) + I32(a, 0x1c));
            s = (unsigned)((int)d >> 31);
            if ((int)((d ^ s) - s) < cls * 0x10) {
                d = (unsigned)(I32(a, 0x28) - I32(ob, 0x28));
                s = (unsigned)((int)d >> 31);
                if ((int)((d ^ s) - s) < cls * 0x2000) {
                    unsigned r;
                    thr = (&tbl_levelThreshold)[(*(unsigned char *)&rec_playerRecord.g_playerLevel)] * I32(a, 0x18);
                    r = Random();
                    roll = (int)(r & 0xff);
                    if (thr - (int)(r & 0xff) != 0 && roll <= thr) {
                        char lane;
                        if (!RrCopRec(oa)) return 1;
                        if (I32(I32(a, 0x2fc), 0x1d4) != 1) return 0;
                        lane = *(char *)(I32(I32(b, 0x2fc), 0x1d8) + 0x165);
                        if (lane < '\n')
                            return I32(I32(oa, 0x1d8), 0x7c + lane * 0xc) < I32(I32(oa, 0x1d8), 4 + lane * 0xc);
                        return 0;
                    }
                }
            }
        }
    }
    return 0;
}

/* ---- AI / state ---- */
/* find a free slot among types 8 / 0x38 of the state list; mirror its link into the sub-record and return the new one (or 0) */
int RrWingBike(int b);
/* a wingman never attacks the player or another wingman (user 2026-12-23): the game gave a swing that lands to whoever is nearest (AiStateSlotAlloc), the player as well when
   the swing was at a rival next to him.  His target stays the foe rules.c WingTick gave him; a friend as the target = nobody, no swing (AiTargetUpdate, AiAttackTick) */
static int WingFriend(int a, int b) { return b != 0 && RrWingBike(a) && (b == g_playerRider || RrWingBike(b)); }
RR_REPLACE_FAST(AiStateSlotAlloc, rr_AiStateSlotAlloc, 4);
int * __fastcall rr_AiStateSlotAlloc(int obj)
{
    int owner = I32(obj, 0x2fc);
    int *found;
    if (RrWingBike(obj)) { int pl = I32(owner, 0x1d8); if (WingFriend(obj, I32(pl, 0x168))) I32(pl, 0x168) = 0; return NULL; }
    found = (int *)NearestBothSides(owner, 8, 0x1e0);
    if (found == NULL) {
        found = (int *)NearestBothSides(owner, 0x38, 0x1e0);
        I32(I32(owner, 0x1d8), 0x168) = 0;
        return found;
    }
    I32(I32(owner, 0x1d8), 0x168) = found[0x71];
    return NULL;
}

/* (user 2026-12-21: "as the skill level of the opponent gets higher they should ... retaliate more aggressively with weapons and try to kick the player into obstacles"):
   a rider about to attack the player - after a block or a hit of his (race\rules.c rr_RulesRetaliating) swings his weapon if he has one, more surely the higher the level;
   otherwise, from level 2 on, kicks when the player is in the outer quarter of the road on the far side from him (a kick shoves the player away: towards the verge, the
   kerb, the parked cars and posts); own random sequence (the game's Random() calls are kept).  Test switch RR_AIKICKLOG=1: each choice logged */
static unsigned g_akRs = 0x2c9e17d3u;
static int AkRnd(int n) { g_akRs = g_akRs * 1103515245u + 12345u; return (int)((g_akRs >> 8) % (unsigned)n); }
static int AiNewVerge(void) { static int o = -1; char e[4]; if (o < 0) o = GetEnvironmentVariableA("RR_OLDVERGEKICK", e, sizeof e) <= 0; return o; }   /* (RR_OLDVERGEKICK=1: as before 2026-12-21) */
static int PlayerByVerge(int self)   /* the player's distance to the road's edge on the side away from rider self, under a quarter of the road */
{   int p = g_playerRider, cur, lo, hi, px, d;
    if (!p || !self || !(cur = I32(p, 0x140))) return 0;
    lo = I32(cur, 0xe0) << 8; hi = I32(cur, 0xe4) << 8; px = I32(p, 0x28);
    if (hi <= lo) return 0;
    d = I32(self, 0x28) < px ? hi - px : px - lo;
    return d < (hi - lo) / 4 && (d >= 0 || AiNewVerge()); }   /* (on the kerb or footpath already - past the edge - counts too: 2026-12-21, he rode there pinned and was never kicked) */
static int SelfOnRoad(int self) { int cur = self ? I32(self, 0x140) : 0, x = self ? I32(self, 0x28) : 0; return cur && x >= I32(cur, 0xe0) << 8 && x <= I32(cur, 0xe4) << 8; }   /* (within his piece's edges) */
static int SelfByVerge(int self)   /* rider self within a quarter of the road of its edge on the side away from the player - the player between him and the road: being squeezed off */
{   int p = g_playerRider, cur, lo, hi, sx, d;
    if (!p || !self || !(cur = I32(self, 0x140))) return 0;
    lo = I32(cur, 0xe0) << 8; hi = I32(cur, 0xe4) << 8; sx = I32(self, 0x28);
    if (hi <= lo) return 0;
    d = I32(p, 0x28) < sx ? hi - sx : sx - lo;
    return d < (hi - lo) / 4; }
/* (user 2026-12-21: "if the ai is being pushed onto the side walk or about to, they are more likely to kick to give them some breathing room to go back onto the road. vise versa,
   if the opponent is able to kick a rider onto the foot path or side of the road they are more likely do that but there is a less chance"): squeezed towards his own verge (the
   player on the road side of him) a rider kicks for room - 35 + 12 a level (35 .. 83 %), before anything else, a retaliation's weapon too; the player by the verge on the far
   side, he kicks him towards it at 10 + 8 a level (10 .. 42 %, was 15 + 15) - the weaker pull */
static int AiChooseAgainstPlayer(int self, int calm)   /* calm: 1 = the weapon, 0 = the boot - returns the choice */
{   int own = I32(self, 0x2fc), tgt = I32(I32(own, 0x1d8), 0x168), lv = (unsigned char)rec_playerRecord.g_playerLevel, rr_RulesRetaliating(int bike), c = calm, why = 0;
    static int lg = -1, old = -1; if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_AIKICKLOG", e, sizeof e) > 0; old = GetEnvironmentVariableA("RR_OLDVERGEKICK", e, sizeof e) > 0; }   /* (RR_OLDVERGEKICK=1: as before 2026-12-21) */
    if (tgt != g_playerRider || !g_playerRider || AiDriveRider(self)) return calm;
    if (lv > 4) lv = 4;
    if (!old && SelfByVerge(self) && AkRnd(100) < 50 + 11 * lv) { c = 0; why = 1; }   /* (the boot: room to get back onto the road - 50 .. 94 %, was 35 .. 83: user 2026-12-21 "make the
                                                                     rider who is about to go onto the verge have a higher chance to kick their opponent to give them more room") */
    else if (!old && lv >= 1 && PlayerByVerge(self) && SelfOnRoad(self) && AkRnd(100) < 10 + 5 * lv) { c = 0; why = 2; }   /* (10 .. 30 % at most, was 10 .. 42: user 2026-12-21 "reduce the
                                                                     chance to kick the enemey onto the foot path abit please maybe cap it at 30%") */   /* (only from the road himself - user 2026-12-21) */   /* (the boot: the player into the roadside - before a retaliation's weapon, which
                                                                     took 93 % of a level 5 rider's attacks first and left the kick ~3 %) */
    else if (rr_RulesRetaliating(self) && I32(own, 0x1c8) != 0 && AkRnd(100) < 45 + 12 * lv) c = 1;   /* (his weapon, hitting back) */
    else if (old && lv >= 1 && PlayerByVerge(self) && AkRnd(100) < 15 + 15 * lv) c = 0;        /* (as before: after the weapon) */
    if (lg) { char m[160]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); int cur = I32(g_playerRider, 0x140);   /* (every choice, with where they were) */
        wsprintfA(m, "aikick: rider %08x %s (rider lat %d, player lat %d, road %d..%d, self by verge %d, player by verge %d)", self, why == 1 ? "kicks for room off his verge" : why == 2 ? "kicks the player towards the verge" : c ? "swings his weapon" : "kicks",
            I32(self, 0x28) >> 8, I32(g_playerRider, 0x28) >> 8, cur ? I32(cur, 0xe0) : 0, cur ? I32(cur, 0xe4) : 0, SelfByVerge(self), PlayerByVerge(self));
        dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
    return c; }
/* the duel test (RR_DUEL, rules.c DuelTick, every tick): the AI drive's player attacks the assassin ab as the keys would (player_control.c: the attack's class, a slot,
   AiTargetUpdate) - when he is alongside within reach, not mid-swing, not staggered, 20 ticks after the last one, one tick in five: a weapon swing (a backhand if he is on
   the left - the game's own side choice) or one time in five a kick; and the swing's blow resolved each tick it is out (the AI drive's own AiAttackTick may never run) */
void rr_DuelPlayerAttack(int ab)
{   static unsigned last; unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime); int p = g_playerRider, own, dz, dx;
    int rr_ArsenalStaggered(int o);
    if (!p || !ab || !(own = I32(p, 0x2fc))) return;
    {   static int lg = -1; char m[128]; static void (__stdcall *dl)(const char *); if (lg < 0) { char e[4]; HMODULE sh = GetModuleHandleA("rrddraw.dll"); lg = GetEnvironmentVariableA("RR_KICKLOG", e, sizeof e) > 0; dl = lg && sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; }
        if (dl) { wsprintfA(m, "kicklog %u rider %08x lat %d lean %d of %d kick %d", t, ab, I32(ab, 0x28) >> 8, I32(ab, 0x288), I32(ab, 0x29c), (char)RRF_RiderInLaneSlots(p) && I32(own, 0x1d4) == 3); dl(m); } }   /* (test switch RR_KICKLOG=1: where the rival is, tick by tick; 1 = the player's kick is out) */
    if ((char)RRF_RiderInLaneSlots(p)) { RRF_AiAttackResolve(p); return; }
    dz = I32(ab, 0x1c) - I32(p, 0x1c); dx = (I32(ab, 0x28) - I32(p, 0x28)) >> 8;
    if (dz < -260 || dz > 260 || dx < -0x48 || dx > 0x48 || t < last + 20 || rr_ArsenalStaggered(p) || AkRnd(5)) return;
    last = t;
    {   int pinned = AiNewVerge() && PlayerByVerge(ab), lv = (unsigned char)rec_playerRecord.g_playerLevel; if (lv > 4) lv = 4;   /* (pinned by his verge, the rival on the road side: the
                                                                    defender's kick back towards the middle, as the riders' own - user 2026-12-21 "for the defender if they are on the edge of the road on
                                                                    the far lane they should try kick their opponent to get back into the center") */
        I32(own, 0x1d4) = (pinned ? AkRnd(100) < 50 + 11 * lv : AkRnd(5) == 0) ? 3 : I32(own, 0x1c8);
        if (pinned) { static int lg = -1; char m[96]; void (__stdcall *dl)(const char *); if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_AIKICKLOG", e, sizeof e) > 0; }
            dl = lg ? (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog") : 0;
            if (dl) { wsprintfA(m, "aikick: the duel's player, pinned by his verge, %s", I32(own, 0x1d4) == 3 ? "kicks back for the middle" : "swings"); dl(m); } } }
    { unsigned s = (unsigned)AiStateSlotAlloc(p); RRF_AiTargetUpdate(p, (int)s, 0); } }
/* a wingman b beside his foe (rules.c WingTick, every tick): he swings his weapon, or one time in five kicks, 24 ticks or more after his last - the riders' own way (the state 3
   roll, rr_AiRidersInteract) hardly ever came up for him: he rode alongside and did nothing (2026-12-23); and the blow resolved while it is out, unless state 3 does it */
void rr_WingAttack(int k, int b, int foe)
{   static unsigned last[3]; unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime); int own = I32(b, 0x2fc), pl, fo, dz, dx, reach;
    int rr_ArsenalStaggered(int o);
    if (!own || !(fo = I32(foe, 0x2fc)) || !(pl = I32(own, 0x1d8)) || I32(pl, 0x160) == 3) return;
    if ((char)RRF_RiderInLaneSlots(b)) { RRF_AiAttackResolve(b); return; }
    if (last[k] > t) last[k] = 0;   /* (another race) */
    reach = I32(own, 0x1c8) == 0 ? 78 : 108;   /* (rr_RidersAlongside: fists 5, a club 7, a chain 8 x 0x1000) */
    dz = I32(fo, 0x1c) - I32(b, 0x1c); dx = (I32(fo, 0x28) - I32(b, 0x28)) >> 8;
    if (dz < -0x3c || dz > 0x3c || dx < -reach || dx > reach || t < last[k] + 24 || rr_ArsenalStaggered(b) || AkRnd(4)) return;
    last[k] = t; I32(own, 0x1d4) = AkRnd(5) == 0 && dx > -76 && dx < 76 ? 3 : I32(own, 0x1c8);
    RRF_AiTargetUpdate(b, 0, 0); }
/* a rider hitting back at the player (rules.c: a retaliation, the two locked in combat - user 2026-12-30 "they are locked in a duel the ai opponent should attack back", level 1 "should be around 40%"
   of the player's blows answered; measured 11 % before, 26 % with the hunt alone: a low-level rider's own attack state came too seldom).  Beside the player and in reach he swings (one time in five a
   kick) every 120 .. 200 ticks, on every level - the floor; his own attacks as before on top of it.  As rr_WingAttack */
void rr_RetalAttack(int b)
{   static struct { int p; unsigned next; } w[16]; unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime); int own = I32(b, 0x2fc), pl, fo, dz, dx, reach, i;
    int rr_ArsenalStaggered(int o);
    if (!g_playerRider || !own || !(fo = I32(g_playerRider, 0x2fc)) || !(pl = I32(own, 0x1d8)) || I32(pl, 0x160) == 3 || I32(pl, 0x168) != g_playerRider) return;
    if ((char)RRF_RiderInLaneSlots(b)) return;   /* (a blow of his under way) */
    for (i = 0; i < 15 && w[i].p && w[i].p != b; i++) ; if (w[i].p != b || w[i].next > t + 400) { w[i].p = b; w[i].next = t + 30 + AkRnd(50); }   /* (new to it, or another race) */
    reach = I32(own, 0x1c8) == 0 ? 78 : 108;
    dz = I32(g_playerRider, 0x1c) - I32(b, 0x1c); dx = (I32(g_playerRider, 0x28) - I32(b, 0x28)) >> 8;
    if (dz < -0x3c || dz > 0x3c || dx < -reach || dx > reach || t < w[i].next || rr_ArsenalStaggered(b)) return;
    w[i].next = t + 120 + AkRnd(80); I32(own, 0x1d4) = AkRnd(5) == 0 && dx > -76 && dx < 76 ? 3 : I32(own, 0x1c8);
    { static int lg = -1; if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_AIKICKLOG", e, sizeof e) > 0; } if (lg) { char m[96]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll");
        wsprintfA(m, "aikick: rider %08x hits back (%s)", b, I32(own, 0x1d4) == 3 ? "kicks" : "swings"); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); } }
    RRF_AiTargetUpdate(b, 0, 0); }
RR_REPLACE_FAST(AiAttackTick, rr_AiAttackTick, 4);
void __fastcall rr_AiAttackTick(int self)
{
    int ebx = I32(self, 0x2fc);
    int edi = I32(ebx, 0x1d8);
    { int rr_ArsenalStaggered(int o); if (rr_ArsenalStaggered(self)) { I32(ebx, 0x1d4) = I32(ebx, 0x1c8); return; } }
    if (RrWingBike(self) && (I32(edi, 0x168) == 0 || WingFriend(self, I32(edi, 0x168)))) { I32(edi, 0x168) = 0; AiLookaheadGoal(self); RRF_RiderSteerToRoad(self); return; }   /* (nobody to fight: his place) */   /* (parried: reeling - no swing, no steering, arsenal.c) */
    RRF_AiCatchUpSteer(self);
    if ((char)RRF_RiderInLaneSlots(self) == 0) {
        unsigned flag;
        int calm = (int)Random() % S8(edi, 0x1d0) != 0; if (AiDriveRider(self)) calm = 0;   /* (the AI drive: always the attack - the roll still made, the game's random sequence kept) */
        { int rr_Duel(void); if (AiDriveRider(self) && rr_Duel()) calm = AkRnd(100) < 75; }   /* (the duel test, rules.c: the player mostly swings his weapon, now and then kicks) */
        { static int all = -1; if (all < 0) { char e[4]; all = GetEnvironmentVariableA("RR_AIATTACK", e, sizeof e) > 0 && e[0] == '1'; } if (all) calm = 0; }   /* (test switch RR_AIATTACK=1: every rider attacks whenever he may - block / parry checks, analysis\shop\guard_race.ps1) */
        if (!RrCopRec(ebx) && !RrAssassinRec(ebx)) calm = AiChooseAgainstPlayer(self, calm);   /* (against the player: the weapon to hit back, the boot towards the verge) */
        if (calm || (RrCopRec(ebx)) || RrAssassinRec(ebx)) {   /* (an assassin: always the katana, never a kick - user 2026-12-20 "thats their weapon") */
            I32(I32(self, 0x2fc), 0x1d4) = I32(I32(self, 0x2fc), 0x1c8);
            flag = ((int)Random() % S8(edi, 0x1d1)) == 0; if (RrAssassinRec(ebx)) { int rr_AssassinBackhand(void), m = rr_AssassinBackhand(); if (m >= 0) flag = m; }
        } else {
            I32(I32(self, 0x2fc), 0x1d4) = 3;
            flag = 0;
        }
        RRF_AiTargetUpdate(self, 0, (int)flag);
        RRF_RiderSteerToRoad(self);
    } else {
        RRF_AiAttackResolve(self);
        RRF_RiderSteerToRoad(self);
    }
}

/* ---- classification / flags ---- */
/* low byte 1 when the object's value at +0x80 appears in any of the four per-lane tables; upper 24 bits = its sign */
RR_REPLACE_FAST(RiderInLaneSlots, rr_RiderInLaneSlots, 4);
int __fastcall rr_RiderInLaneSlots(int obj)
{
    int lane = (int)*(char *)(I32(obj, 0x2fc) + 0x1d4);
    char v = *(char *)(I32(obj, 0x2fc) + 0x80);
    unsigned hi = (unsigned)(v >> 7) << 8;
    if (*(int *)((char *)&(*(int *)&rec_laneSlotsA1.tbl_laneSlotsA1) + lane * 4) != v && *(int *)((char *)&(*(int *)&rec_laneSlotsB1.tbl_laneSlotsB1) + lane * 4) != v &&
        *(int *)((char *)&(*(int *)&rec_laneSlotsA1.tbl_laneSlotsA2) + lane * 4) != v && *(int *)((char *)&(*(int *)&rec_laneSlotsB1.tbl_laneSlotsB2) + lane * 4) != v)
        return (int)hi;
    return (int)(hi | 1);
}

/* ---- lane / slot checks: low byte 1 when the object's value at +0x80 is listed in either of two per-lane tables ---- */
/* the upper 24 bits are the sign of that value (0 or all ones), as the original left them */
static unsigned slot_match(int obj, int *tabA, int *tabB)
{
    int lane = (int)*(char *)(I32(obj, 0x2fc) + 0x1d4);
    char v = *(char *)(I32(obj, 0x2fc) + 0x80);
    unsigned hi = (unsigned)(v >> 7) << 8;
    if (tabA[lane] != (int)v && tabB[lane] != (int)v) return hi;
    return hi | 1;
}

RR_REPLACE_FAST(RiderInLaneSlotsA, rr_RiderInLaneSlotsA, 4);
unsigned __fastcall rr_RiderInLaneSlotsA(int obj) { return slot_match(obj, &(*(int *)&rec_laneSlotsA1.tbl_laneSlotsA1), &(*(int *)&rec_laneSlotsA1.tbl_laneSlotsA2)); }

RR_REPLACE_FAST(RiderInLaneSlotsB, rr_RiderInLaneSlotsB, 4);
unsigned __fastcall rr_RiderInLaneSlotsB(int obj) { return slot_match(obj, &(*(int *)&rec_laneSlotsB1.tbl_laneSlotsB1), &(*(int *)&rec_laneSlotsB1.tbl_laneSlotsB2)); }

/* ---- AI target bookkeeping ---- */
RR_REPLACE_FAST(AiTargetUpdate, rr_AiTargetUpdate, 12);
void __fastcall rr_AiTargetUpdate(int a, int b, unsigned char kind)
{
    int owner = I32(a, 0x2fc);
    int other = I32(I32(owner, 0x1d8), 0x168);
    int cmp, side;
    char lane;
    int expected;
    if (WingFriend(a, other) || WingFriend(a, b)) return;
    if (b == 0) {
        if (other == 0) side = (-1 < I32(a, 0x60));
        else            side = I32(a, 0x28) < I32(I32(other, 0x2fc), 0x28);
    } else {
        side = I32(a, 0x28) < I32(b, 0x28);
    }
    lane = (char)I32(owner, 0x1d4);
    { int rr_ArsenalSignSwing(void); if (a == g_playerRider && lane == 1 && rr_ArsenalSignSwing()) kind = 1; }   /* (the Stop Sign: backhanded only, whatever started the blow - arsenal.c) */
    if (side) cmp = *(int *)(&tbl_laneSlotsB1_as_char + ((int)lane + (unsigned)kind * 4) * 4);
    else      cmp = *(int *)(&tbl_laneSlotsA1_as_char + ((int)lane + (unsigned)kind * 4) * 4);
    expected = cmp;
    if (other != 0 && *(char *)(owner + 0x80) != expected) {
        int orec = I32(I32(other, 0x2fc), 0x1d8);
        char row = *(char *)(I32(owner, 0x1d8) + 0x165);
        if (row < '\n') {
            int e = orec + row * 0xc;
            int ref;
            if (row < '\n') {
                int *p = (int *)(orec + row * 0xc);
                ref = (p[1] - p[0]) + p[2];
            } else {
                ref = 0;
            }
            if ((I32(orec, 0x80 + row * 0xc) - I32(e, 0x78)) + I32(e, 0x7c) == ref) RiderVectorAccumulate(other, a, 1);
        }
        RiderVectorAccumulate(other, a, 0);
        RiderVectorAccumulate(a, other, 3);
    }
    AnimModeWithFallback(owner + 0x70, (int)(char)expected);
}

int rr_ArsenalSteal(int a, int cls);   /* arsenal.c: may rider object a take weapon class cls (1 = it is taken) */
int rr_DuelPair(int a, int b); void rr_DuelBlow(int a, int b, int out, int dmg);   /* rules.c: the duel test (RR_DUEL) */
int rr_ArsenalStealRoll(int a, int orig);   /* arsenal.c: the steal's dice - orig = the game's 1-in-4 roll; a computer rider never steals */
/* A rider's celebration after a blow (anim slot 6, a quarter of the blows that land): up to level 3 at once, as the original; from level 4 only when the one he hit
   - his target - actually comes off the bike within 8 s of the blow (user 2026-12-22: "after level 3 they should only celebrate until their rival target is actually
   knocked off the bike not after they've landed a hit").  The blow is noted here (AiCelebLater) and rider.c rr_RiderApplyHit calls rr_AiCelebDown when someone comes off. */
#define CELEB_N 16
static struct { int atk, victim; unsigned from, until; } g_celeb[CELEB_N];
static void AiCelebLater(int a, int b)
{   unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime); int i, k = 0;
    for (i = 0; i < CELEB_N; i++) if (g_celeb[i].atk == a || g_celeb[i].until < t || g_celeb[i].from > t) { k = i; break; } else if (g_celeb[i].until < g_celeb[k].until) k = i;
    g_celeb[k].atk = a; g_celeb[k].victim = b; g_celeb[k].from = t; g_celeb[k].until = t + 240; }
void rr_AiCelebDown(int r)   /* rider r comes off his bike: whoever hit him lately celebrates now, if still on his own bike */
{   unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime); int i;
    for (i = 0; i < CELEB_N; i++) if (g_celeb[i].victim == r && g_celeb[i].atk) {
        int a = g_celeb[i].atk; g_celeb[i].atk = g_celeb[i].victim = 0;
        if (g_celeb[i].from > t || g_celeb[i].until < t || a == r || *(int *)(a + 0x2f4) != 0) continue;
        AnimSlotWithFallback(*(int *)(a + 0x2fc) + 0x70, 6); } }

RR_REPLACE_FAST(AiAttackResolve, rr_AiAttackResolve, 4);
void __fastcall rr_AiAttackResolve(int a)
{
    int pa = *(int *)(a + 0x2fc);                 /* A's rider record */
    int b = *(int *)(pa + 0x1d8);                 /* the other rider (or 0) */
    int *obj;
    int pbAnim = pa + 0x70, pb, bAnim, state, guard = 0, was;   /* (was: b's lean before this blow) */
    char bHit;
    { int rr_ArsenalCopTasing(int o); if (rr_ArsenalCopTasing(a)) return; }   /* (a police rider's arm out with the taser: no punch) */
    { int rr_ArsenalStaggered(int o); if (rr_ArsenalStaggered(a)) return; }   /* (parried: his blows go nowhere for a moment - arsenal.c) */
    { void rr_ArsenalResolveBegin(void); rr_ArsenalResolveBegin(); }   /* (no block cut carried over from another blow) */
    if (!(*(unsigned *)(*(int *)(*(int *)(pa + 0x7c) + 0x10) + 4) & 0x600000) && *(char *)(pbAnim + 0x11) != 2) return;
    obj = (int *)AiStateSlotAlloc(a);
    b = *(int *)(b + 0x168);
    { static int hl = -1; if (hl < 0) { char e[4]; hl = GetEnvironmentVariableA("RR_HITLOG", e, sizeof e) > 0; }   /* (test switch RR_HITLOG=1: every blow resolved - who on whom) */
      if (hl) { char m[120]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "hitlog a %08x b %08x player %08x cls %d%s%s", a, b, g_playerRider, *(int *)(pa + 0x1d4), RrWingBike(a) ? " by a wingman" : "", b == g_playerRider ? " at the player" : "");
          dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); } }
    if (a == g_playerRider || b == g_playerRider) {
        if (*(int *)(pa + 0x1d4) == 1) SfxEventQueue(7, a + 0x1c, a + 0xec);
        else if (*(int *)(pa + 0x1d4) == 2) SfxEventQueue(6, a + 0x1c, a + 0xec);
    }
    if (b == 0) {
        if (!obj || obj[0x31] != 0x20) return;
        if (!(char)RidersAlongside(a, (int)obj, (unsigned char)RiderInLaneSlotsB(a), *(int *)(pa + 0x1d4))) return;
        obj[0x68] = a;
        if (obj[0x69]) ((void (__fastcall *)(int *))obj[0x69])(obj);
        return;
    }
    pb = *(int *)(b + 0x2fc); was = *(int *)(b + 0x288);
    bAnim = pb + 0x70;
    { int rr_ArsenalStunOpen(int o); if (*(char *)(pb + 0x80) == 9 && !rr_ArsenalStunOpen(b)) return; }   /* (stunned by the taser he holds this pose, and can be struck: arsenal.c) */
    if (!(char)RidersAlongside(a, pb, (unsigned char)RiderInLaneSlotsB(a), *(int *)(pa + 0x1d4))) return;
    if (b == g_playerRider) { void rr_ArsenalAttackedBy(int a); rr_ArsenalAttackedBy(a); }   /* (the side his ranged weapon goes to: arsenal.c RangedSide) */
    if (*(unsigned *)(pb + 0x1cc) < (*(unsigned *)&rec_featureAccum1.g_raceTime) && *(signed char *)(bAnim + 0x11) <= 1 && *(int *)(*(int *)(a + 0x2fc) + 0x1d4) == 0 &&
        (state = *(int *)(pb + 0x1d4)) != 0 && state != 3 && (char)RiderInLaneSlots(b) && !RrAssassinBike(a) && !RrAssassinBike(b) && rr_ArsenalStealRoll(a, ((unsigned char)Random_x() & 3) == 3) &&   /* (an assassin's katana is never taken, nor does he take another weapon: user 2026-12-20;
                                                                         the player's chance: the Pickpocket's Glove's - arsenal.c, the game's roll still made) */
        rr_ArsenalSteal(a, *(int *)(pb + 0x1c8))) {   /* (the player in a Big Game: not a weapon he owns, not a third one - arsenal.c) */
        *(int *)(*(int *)(a + 0x2fc) + 0x1c8) = *(int *)(pb + 0x1c8);
        *(int *)(*(int *)(a + 0x2fc) + 0x1d4) = *(int *)(pb + 0x1c8);
        *(int *)(pb + 0x1c8) = 0;
        *(int *)(pb + 0x1d4) = 0;
        *(unsigned *)(*(int *)(a + 0x2fc) + 0x1cc) = (*(unsigned *)&rec_featureAccum1.g_raceTime) + 300;
        AnimModeWithFallback(pbAnim, (&tbl_aiAnims)[*(int *)(*(int *)(a + 0x2fc) + 0x1d4) + ((unsigned char)RiderInLaneSlotsA(b)) * 4]);
        AnimSlotWithFallback(pbAnim, 2);
        AnimModeWithFallback(bAnim, 2);
        AnimSlotWithFallback(bAnim, 2);
        return;
    }
    { int rr_PlayerGhostRiders(void); if (b == g_playerRider && rr_PlayerGhostRiders()) return; }   /* (the AI drive: the player is never hit) */
    {   static int nh = -1; if (nh < 0) { char e[4]; nh = GetEnvironmentVariableA("RR_TESTNOHIT", e, sizeof e) > 0; }   /* (test switch RR_TESTNOHIT=1: no rider's blow or kick lands on the player - the full-race tests'
            throttle-only rider cannot steer back once shoved: at Pacific Highway frame 11641 it was knocked past the rail onto the cliff-top shoulder, crashed at a sign there and lost the race, 2026-12-31) */
        if (b == g_playerRider && nh) return; }
    if (b == g_playerRider && (*(unsigned *)(*(int *)(b + 0x2fc) + 0x1d0) < (*(unsigned *)&rec_featureAccum1.g_raceTime) || *(int *)(pa + 0x1d4) == 3)) {
        int rr_ArsenalDefend(int a, int b);   /* (the player's block key: a blow blocked - cut - or parried - nothing lands: arsenal.c) */
        if ((guard = rr_ArsenalDefend(a, b)) == 2) { int rr_ArsenalLastByAtk(void); rr_DuelBlow(a, b, rr_ArsenalLastByAtk() ? 3 : 2, 0); return; }
    } else if (a == g_playerRider && b && (*(unsigned *)(*(int *)(b + 0x2fc) + 0x1d0) < (*(unsigned *)&rec_featureAccum1.g_raceTime) || *(int *)(pa + 0x1d4) == 3)) {
        int rr_ArsenalAiDefend(int a, int b, int kick);   /* (the player's blow or kick on a rider: he may block it, more often the higher the level: arsenal.c) */
        guard = rr_ArsenalAiDefend(a, b, *(int *)(pa + 0x1d4) == 3);
    }
    if (guard == 1) rr_DuelBlow(a, b, 1, 0);   /* (the duel test's count, rules.c) */
    bHit = (char)RiderInLaneSlotsB(a);
    if (*(unsigned *)(*(int *)(b + 0x2fc) + 0x1d0) < (*(unsigned *)&rec_featureAccum1.g_raceTime)) {
        int r;
        { void rr_ArsenalHit(int a, int b); rr_ArsenalHit(a, b); }   /* (a hit that lands: the bounty, backhand boost, charms - arsenal.c) */
        { void rr_ArsenalBlood(int a, int b); rr_ArsenalBlood(a, b); }   /* (and blood out of b's far side, carried back by the wind: the shim - drawing only) */
        {   extern int rr_duelDmg; int dl = rr_DuelPair(a, b);   /* (the duel test: both invulnerable - rider.c spares the meter, the loss counted) */
            rr_duelDmg = 0;
            { void rr_ArsenalBlade(int a, int b, int guard); rr_ArsenalBlade(a, b, guard); }   /* (a katana on leather: arsenal.c) */
            RiderHitBonus(a, b);
            if (dl) rr_DuelBlow(a, b, guard ? 1 : 0, rr_duelDmg); }
        { int rr_ArsenalLethal(int a, int b); if (b == g_playerRider && *(int *)(pa + 0x1d4) == 1 && rr_ArsenalLethal(a, b)) { if (rr_DuelPair(a, b)) rr_DuelBlow(a, b, 4, 0); else RiderCollide(b, 0x2000000, 1, 2); } }   /* (an assassin's
                                                                    katana without arm guards: thrown off, as by a crash - arsenal.c; not in the duel test) */
        RiderVectorAccumulate(b, a, 2);
        RiderVectorAccumulate(a, b, 4);
        r = Random_x() % (6 - (*(unsigned char *)&rec_playerRecord.g_playerLevel));
        if (r == 0) AnimSlotWithFallback(pbAnim, *(signed char *)(pa + 0x80));
        else if (a != g_playerRider && ((unsigned char)Random_x() & 3) == 2) {   /* (his celebration, slot 6: at level 4-5 only once b is off his bike - AiCelebLater) */
            if ((*(unsigned char *)&rec_playerRecord.g_playerLevel) <= 3) AnimSlotWithFallback(pbAnim, 6); else AiCelebLater(a, b); }
        *(unsigned *)(*(int *)(b + 0x2fc) + 0x1d0) = (*(unsigned *)&rec_featureAccum1.g_raceTime) + (5 - (*(unsigned char *)&rec_playerRecord.g_playerLevel)) * 6;
        if ((char)RiderInLaneSlotsAB(a)) { *(int *)(b + 0xec) -= 300; *(int *)(a + 0xec) += 300; }
        { int rr_ArsenalBlockShove(int v), sv = (bHit == 0 ? 0xffffe890 : 0) + 3000; *(int *)(b + 0x288) += guard ? rr_ArsenalBlockShove(sv) : sv; }   /* (blocked: the shove cut too) */
        *(int *)(a + 0x288) += (bHit == 0 ? 0x7d0 : 0) - 0x3e8;
    }
    if (*(int *)(*(int *)(a + 0x2fc) + 0x1d4) == 3) { int rr_ArsenalKickPush(int a, int v), rr_ArsenalBlockKick(int v), sv; sv = rr_ArsenalKickPush(a, (bHit == 0 ? 0xffffc180 : 0) + 8000);
        if (a != g_playerRider) { int lv = (unsigned char)rec_playerRecord.g_playerLevel; char e[4]; if (lv > 4) lv = 4; if (GetEnvironmentVariableA("RR_OLDKICK", e, sizeof e) <= 0) sv = sv / 8 * (4 + lv); }   /* (an opponent's kick: half the shove on level 1, 5/8, 3/4, 7/8, all of it on level 5 - user 2026-12-31 "on level 1 can you change the kick strength and scale it to level 5"; RR_OLDKICK=1: full on every level) */
        *(int *)(b + 0x288) += guard ? rr_ArsenalBlockKick(sv) : sv; }   /* (a kick's shove; the boots: arsenal.c; blocked: cut harder than a blow's) */
    { int lim = *(int *)(a + 0x29c); if (*(int *)(a + 0x288) > lim) *(int *)(a + 0x288) = lim; if (*(int *)(a + 0x288) < -lim) *(int *)(a + 0x288) = -lim; }
    if (*(int *)(*(int *)(a + 0x2fc) + 0x1d4) == 3) { int rr_ArsenalPlainKick(int a), pl = rr_ArsenalPlainKick(a), lim = *(int *)(b + 0x29c) / 100 * pl;   /* (the shove comes every tick of the kick, up to his
            full lean: the player's plain kick stops at that share of it - else a weaker shove only got there a tick later) */
        if (pl && bHit != 0 && *(int *)(b + 0x288) > lim) *(int *)(b + 0x288) = was > lim ? was : lim;
        if (pl && bHit == 0 && *(int *)(b + 0x288) < -lim) *(int *)(b + 0x288) = was < -lim ? was : -lim; }
    { int lim = *(int *)(b + 0x29c); if (*(int *)(b + 0x288) > lim) *(int *)(b + 0x288) = lim; if (*(int *)(b + 0x288) < -lim) *(int *)(b + 0x288) = -lim; }
}

/* lap-time / scoring bonus for rider `a` vs `b` (see RiderCollide): the position-dependent term from the rider's record, event 8..11 for the player */
RR_REPLACE_FAST(RiderHitBonus, rr_RiderHitBonus, 8);
void __fastcall rr_RiderHitBonus(int a, int b)
{
    int owner = I32(a, 0x2fc);
    int rec = I32(owner, 0x1e0);
    int base, floorv, t, v, ev, bonus;
    base = ((I32(rec, 0x38) << 8) / I32(rec, 0x34)) * I32(rec, 0x30) >> 8;
    floorv = I32(rec, 0x30) / 2;
    if (base < floorv) base = floorv;
    t = *(int *)((char *)&tbl_aiThrottleByClass + I32(owner, 0x1d4) * 4) * base;
    { int rr_ArsenalStrength(int a, int b, int cls, int t); t = rr_ArsenalStrength(a, b, I32(owner, 0x1d4), t); }   /* (the player's weapon upgrades, vest, adrenaline: arsenal.c) */
    t = t + ((t >> 31) & 0xff);
    v = t >> 8;
    if (a == g_playerRider || b == g_playerRider) {
        switch (I32(owner, 0x1d4)) {
        case 0: ev = 0xb; break;
        case 1: ev = 9;   break;
        case 2: ev = 8;   break;
        case 3: ev = ((*(unsigned *)&rec_featureAccum1.g_raceTime) & 1) + 10; break;
        default: goto skip;
        }
        { extern int rr_bladeHit; if (!rr_bladeHit) SfxEventQueue(ev, a + 0x1c, a + 0xec); rr_bladeHit = 0; }
    }
skip:
    bonus = 0;
    if (I32(owner, 0x1d4) == 3) bonus = ((v + ((t >> 31) & 3)) >> 2) + 1;
    RiderCollide(b, v, bonus, 5 - (unsigned)(bonus == 0));
}

RR_REPLACE_FAST(RiderInLaneSlotsAB, rr_RiderInLaneSlotsAB, 4);
unsigned __fastcall rr_RiderInLaneSlotsAB(int obj) { return slot_match(obj, &(*(int *)&rec_laneSlotsA1.tbl_laneSlotsA2), &(*(int *)&rec_laneSlotsB1.tbl_laneSlotsB2)); }

/* two riders alongside each other: same side, close in x, close enough along the road for the bike class; upper bits as the original left them */
RR_REPLACE_FAST(RidersAlongside, rr_RidersAlongside, 16);
unsigned __fastcall rr_RidersAlongside(int a, int b, unsigned char side, int cls)
{
    unsigned v = (unsigned)(I32(a, 0x28) < I32(b, 0x28));
    if (v == side) {
        unsigned d = I32(a, 0x1c) - I32(b, 0x1c);
        int limit;
        v = (int)d >> 31;
        v = (d ^ v) - v;
        if ((int)v < 0x40) {
            d = I32(a, 0x28) - I32(b, 0x28);
            v = (int)d >> 31;
            v = (d ^ v) - v;
            limit = 5;
            if (cls == 1) limit = 7;
            else if (cls == 2) limit = 8;
            { int rr_ArsenalReach(int a, int cls, int limit); limit = rr_ArsenalReach(a, cls, limit); }   /* (x 0x1000; the player's weapon: arsenal.c) */
            if ((int)v < limit) {
                unsigned e = I32(a, 0x20) - I32(b, 0x20);
                unsigned s = (int)e >> 31;
                int dist = (e ^ s) - s;
                return ((unsigned)dist & 0xffffff00u) | (unsigned)(dist < 0x3000);
            }
        }
    }
    return v & 0xffffff00u;
}

/* ---- AI rider catch-up steering towards the rider it follows (steer target, throttle level) ---- */
RR_REPLACE_FAST(AiCatchUpSteer, rr_AiCatchUpSteer, 4);
void __fastcall rr_AiCatchUpSteer(int p)
{
    int rider = I32(p, 0x2fc);
    int st = I32(rider, 0x1d8);
    int other, dx, adx, limit, target, cmp;
    int isPlayer;
    if (I32(st, 0x168) == 0) {
        if (RrCopRec(rider)) SfxEventQueue(0x13, 0, 0);
        rr_AiOvertakeTick(p);
        return;
    }
    other = I32(I32(st, 0x168), 0x2fc);
    dx = I32(other, 0x1c) - I32(p, 0x1c);
    adx = (dx < 0 ? -dx : dx) >> 4;
    isPlayer = RrCopRec(rider);
    limit = isPlayer ? 500 : 0xa0;
    if (dx > 0 && limit < adx) {
        rr_AiOvertakeTick(p);
        return;
    }
    if ((char)AiChooseOvertakeTarget(p) == 0) {
        int mode = I32(I32(st, 0x168), 0x324);
        int a, b, sum;
        target = (mode == -1 || mode == 0) ? I32(other, 0x108) : I32(other, 0xec);
        cmp = adx << 4;
        if (I32(p, 0x178) * 4 > cmp) {
            int fall = (adx << 12) + 14000, q;
            if (fall > 28000) fall = 28000;
            a = fall - (I32(I32(other, 0x2c), 0xcc) << 8) + I32(other, 0x28);
            if (I32(other, 0x28) < I32(p, 0x28)) {
                int t = a + ((a >> 31) & 0xff);
                q = (t >> 8) / 250 - (a < 0);
                if (q >= 0) {
                    int w = I32(I32(other, 0x2c), 0x2c);
                    if (((w + ((w >> 31) & 0xff)) >> 8) > q) fall = -fall;
                }
            }
            I32(st, 0x198) = I32(other, 0x1c) + 0x3c0;
            I32(st, 0x194) = I32(other, 0x28) - fall;
            {   int cur = I32(p, 0x140), g = I32(I32(st, 0x168), 0x140);   /* (user 2026-12-21 "they shouldnt follow onto the footpath after them. Their opponent will either crash or try
                                                                    their best to get back on the road"): the player off the road (past his piece's edge) - the chaser keeps to the road, 60 in from its
                                                                    edge; RR_OLDVERGEKICK=1 after him, as before */
                if (AiNewVerge() && I32(st, 0x168) == g_playerRider && cur && g) { int px = I32(g_playerRider, 0x28), lo = I32(cur, 0xe0), hi = I32(cur, 0xe4);
                    if (hi - lo > 240 && (px > I32(g, 0xe4) << 8 || px < I32(g, 0xe0) << 8)) {
                        if (I32(st, 0x194) > (hi - 60) << 8) I32(st, 0x194) = (hi - 60) << 8;
                        if (I32(st, 0x194) < (lo + 60) << 8) I32(st, 0x194) = (lo + 60) << 8; } } }
        } else {
            AiSteerBackToLane(p);
        }
        b = I32(p, 0xec);
        sum = (target >> 7) + (target >> 9) + (target >> 12);
        I32(st, 0x19c) = (int)SteerApproachClamp(p + 0x1c, (b >> 12) + (b >> 7) + (b >> 9), I32(st, 0x1a4), I32(st, 0x1a0), other + 0x1c, sum, 5, limit, 1, 0);
        a = target - I32(p, 0xec);
        if ((a < 0 ? -a : a) < 2000 && I32(p, 0x178) * 4 > cmp && I32(p, 0xec) > 4000) {
            I32(p, 0xec) = I32(st, 0x19c) * 100;
        } else if (RrCopRec(rider) && I32(I32(rider, 0x1d8), 0x168) != 0) {
            int m = I32(I32(I32(rider, 0x1d8), 0x168), 0x2f4);
            if (m == 1) {
                I32(st, 0x19c) = 0;
            } else if (m != 0) {
                int v = I32(st, 0x19c);
                if (v >= 0x14) v = 0x14;
                I32(st, 0x19c) = v;
            }
        }
    }
    RiderSteerToRoad(p);
}

/* ---- a rider on foot (user 2026-12-22: "when riders fall off their bikes their bikes are no further than 5 seconds away from them ... other opponents should do their best to
   avoid the player and cars should stop and not hit the player while they are walking back to their bike").  Off the bike (+0x2f4 1 tumbling, 2 walking back, 3 getting on) the
   rider's record is the figure on foot, the rider object the bike.  He walks at 0x4b0 (rr_RiderLeanNoop): 0x4b0 / 256 road units each step unit (+0x18), 60 units a second.
   RR_OLDONFOOT=1: all three as before; RR_FOOTLOG=1: each fall, the walk back and what touched the player on foot, in the shim's log */
#define FOOT_MAX 260   /* 0.9 s of walking after the 2.2 s he takes to get up: 3 s from where he stopped (user 2026-12-23 "reduce the walk distance to the bike to 3 seconds the
                          bike should always be close to where the rider stopped"; 1290 before, 4.6 s of walking and the getting up on top) */
static int FootOld(void) { static int old = -1; if (old < 0) old = GetEnvironmentVariableA("RR_OLDONFOOT", 0, 0) > 0; return old; }
static int FootTestFall(void) { static int on = -1; if (on < 0) on = GetEnvironmentVariableA("RR_TESTFALL", 0, 0) > 0; return on; }   /* (player_control.c: Up held by the script does not walk him away) */
static int FootLogOn(void) { static int on = -1; if (on < 0) on = GetEnvironmentVariableA("RR_FOOTLOG", 0, 0) > 0; return on; }
static void FootSay(const char *m)
{   void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
static int FootRoot(int v) { int lo = 0, hi = 46340; while (lo < hi) { int m = (lo + hi + 1) / 2; if (m * m <= v) lo = m; else hi = m - 1; } return lo; }
static int FootHalf(int o) { int s = I32(o, 0x2c); return (unsigned)s >= 0x10000u ? *(unsigned char *)(s + 0x36) & 3 : 0; }   /* (1 / 2: a split's road A / B; else the whole road) */
static int FootSameRoad(int a, int b) { int x = FootHalf(a), y = FootHalf(b); return x == y || x == 0 || y == 0 || x == 3 || y == 3; }

/* the bike p and its thrown rider, each tick after the bike has moved: whichever is ahead of the other goes no faster than leaves them FOOT_MAX apart - eased, no jerk */
void rr_FootGap(int p)
{
    int f = I32(p, 0x2fc), st = I32(p, 0x2f4), d, lat, room, lead, trail, s, vl, vt, top;
    static struct { int p, st, t; } w[24]; int i;
    if (!f || st == 0) { if (FootLogOn()) for (i = 0; i < 24; i++) if (w[i].p == p) w[i].p = 0; return; }
    d = I32(p, 0x1c) - I32(f, 0x1c); lat = (I32(p, 0x28) - I32(f, 0x28)) >> 8;
    if (FootLogOn()) { char m[160];
        for (i = 0; i < 24 && w[i].p != p; i++) ;
        if (i == 24) { for (i = 0; i < 23 && w[i].p; i++) ; w[i].p = p; w[i].st = 0; w[i].t = 0; }
        if (st != w[i].st) { wsprintfA(m, "foot: %s %x state %d->%d after %d, bike %d along %d across, piece %d", p == g_playerRider ? "PLAYER" : "rider", p, w[i].st, st, w[i].t, d, lat, I32(f, 0x1c) >> 8); FootSay(m); w[i].st = st; w[i].t = 0; }
        w[i].t += I32(p, 0x18); }
    if (FootOld() || st == 3) return;
    if (lat < 0) lat = -lat;
    if (lat > FOOT_MAX * 3 / 4) lat = FOOT_MAX * 3 / 4;
    room = FootRoot(FOOT_MAX * FOOT_MAX - lat * lat) - (d < 0 ? -d : d);
    s = d < 0 ? -1 : 1; lead = p; trail = f;
    if (st == 1 && I32(f, 0xec) * s < 0) { lead = f; trail = p; s = -s; }   /* (the figure going the other way) */
    if (st == 1 && d < 0 && I32(f, 0xec) > I32(p, 0xec)) { lead = f; trail = p; s = 1; }   /* (the figure slides on past the bike) */
    vl = I32(lead, 0xec) * s; vt = st == 1 ? I32(trail, 0xec) * s : 0;
    if (vt < 0) vt = 0;
    top = vt + (room > 0 ? room * 8 : 0);
    if (vl > top) I32(lead, 0xec) = top * s;
}

/* how far a traffic car (o, going `dir`) may go before the player on foot or his bike: big = nothing in its way.  It minds the whole strip he walks across to the bike */
int rr_FootCarStep(int o, int step)
{
    int pl = g_playerRider, f, k, x, lo, hi, dir = step > 0 ? 1 : -1, best = 0x7fffffff, cap, n = I32(o, 0x18);
    if (step == 0 || !pl || I32(pl, 0x2f4) == 0 || FootOld() || (f = I32(pl, 0x2fc)) == 0) return step;
    x = I32(o, 0x28) >> 8; lo = I32(pl, 0x28) >> 8; hi = I32(f, 0x28) >> 8;
    if (lo > hi) { k = lo; lo = hi; hi = k; }
    k = ((I32(o, 0x174) + I32(f, 0x174)) >> 8) + 40;
    if (x < lo - k || x > hi + k) return step;
    for (k = 0; k < 2; k++) { int q = k ? pl : f, g = (I32(q, 0x1c) - I32(o, 0x1c)) * dir;
        if (g <= 0 || g > 0x1400 || !FootSameRoad(o, q)) continue;
        g -= I32(o, 0x178) + I32(q, 0x178) + 0x50; if (g < 0) g = 0;
        if (g < best) best = g; }
    if (best == 0x7fffffff) return step;
    if (n < 1) n = 1;
    cap = best * n / 24; if (cap == 0 && best > 12) cap = 1;   /* (eased to a stand over the last few pieces) */
    return step * dir > cap ? cap * dir : step;
}

/* a computer rider (not the police: they come to arrest him) coming up to the player on foot: its goal moved to pass him and his bike on the side it is on, if the road has the
   room there, else on the other; still on course for him close up, it brakes */
static void FootSteer(int self, int *goal, int *lim)
{
    int pl = g_playerRider, f, x, g, m, lo, hi, sec, el, er, t, da, db, v, near_;
    if (!pl || self == pl || I32(pl, 0x2f4) == 0 || I32(self, 0x2f4) != 0 || FootOld() || RrCopBike(self) || (f = I32(pl, 0x2fc)) == 0) return;
    da = I32(f, 0x1c) - I32(self, 0x1c); db = I32(pl, 0x1c) - I32(self, 0x1c); m = I32(self, 0x178) + I32(f, 0x178);
    if (da < -m || da > 0x2000 || !FootSameRoad(self, f)) da = -1; else if (da < 0) da = 0;
    if (db < -m || db > 0x2000 || !FootSameRoad(self, pl)) db = -1; else if (db < 0) db = 0;
    if (da < 0 && db < 0) return;
    x = I32(self, 0x28) >> 8; g = *goal >> 8; m = ((I32(self, 0x174) + I32(f, 0x174)) >> 8) + 60;
    lo = hi = (da >= 0 ? I32(f, 0x28) : I32(pl, 0x28)) >> 8; near_ = da >= 0 ? da : db;
    if (da >= 0 && db >= 0) { int b = I32(pl, 0x28) >> 8; if (b < lo) lo = b; if (b > hi) hi = b; if (db < near_) near_ = db; }   /* (he walks across from the one to the other) */
    lo -= m; hi += m;
    sec = I32(self, 0x2c); if ((unsigned)sec < 0x10000u) return;
    el = I32(sec, 0xe0) + 40; er = I32(sec, 0xe4) - 40;
    t = x < (lo + hi) / 2;   /* (1: past him on the left) */
    if (t && lo < el && hi <= er) t = 0; else if (!t && hi > er && lo >= el) t = 1;
    if (t) { if (g > lo) g = lo; } else if (g < hi) g = hi;
    *goal = g << 8;
    v = I32(self, 0xec); if (v < 1) v = 1;
    if (x > lo + 30 && x < hi - 30 && near_ < v * 70 / 256 && *lim > 12) *lim = 12;   /* (still in his way with about a second to go) */
}

/* test log (RR_FOOTLOG): what touches the player on foot */
void rr_FootTouch(int a, int b)
{
    int f, o; char m[160]; static int last, lastO;
    if (!FootLogOn() || !g_playerRider || I32(g_playerRider, 0x2f4) == 0 || (f = I32(g_playerRider, 0x2fc)) == 0) return;
    if (a == f || a == g_playerRider) o = b; else if (b == f || b == g_playerRider) { o = a; a = b; } else return;
    if (o == f || o == g_playerRider || (lastO == o && g_raceTime_as_int - last < 20)) return;
    last = g_raceTime_as_int; lastO = o;
    wsprintfA(m, "foot: TOUCH player's %s state %d by kind %d%s speed %d at piece %d", a == f ? "body" : "bike", I32(g_playerRider, 0x2f4), I32(o, 0xc4), I32(o, 0xc4) == 4 && RrCopBike(o) ? " (police)" : "", I32(o, 0xec), I32(a, 0x1c) >> 8); FootSay(m);
}

/* decides how a rider steers back towards the road: derives a lateral target from the rider's position, hands it to RiderLeanToLateral when needed, then picks the lean mode (0/1/2) with RiderLeanMode */
RR_REPLACE_FAST(RiderSteerToRoad, rr_RiderSteerToRoad, 4);
void __fastcall rr_RiderSteerToRoad(int self)
{
    int *s = (int *)self;
    int *road = (int *)((int *)s[0x2fc / 4])[0x1d8 / 4];
    int mode = s[0x324 / 4];
    int fast = (signed char)*(char *)(self + 0x164) > 0x28;
    int a, e, ecx, ebp, tgt, goal, slim;
    int cond;
    {   /* test switch RR_EDGETRACE=1: each computer rider as he leaves a single road (40 past its edge) - where, the line he steered for, his speed, his AI state, and his lateral 8, 16 and 32 calls back */
        static int on = -1; static struct { int p, out, n, h[32], g[32]; } w[48]; char ev[4]; int sec = s[0x2c / 4], x = s[0x28 / 4] >> 8, i;
        if (on < 0) on = GetEnvironmentVariableA("RR_EDGETRACE", ev, sizeof ev) > 0;
        if (on && self != g_playerRider && (unsigned)sec >= 0x10000u && (*(unsigned char *)(sec + 0x36) & 3) == 3) { int o = x > I32(sec, 0xe4) + 40 || x < I32(sec, 0xe0) - 40;
            for (i = 0; i < 47 && w[i].p && w[i].p != self; i++) ; w[i].p = self;
            if (o && !w[i].out && s[0x2f4 / 4] == 0) { char m[256]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); int n = w[i].n;
                wsprintfA(m, "edgetrace: rider %x piece %d lat %d (road %d..%d) goal %d speed %d state %d mode %d fast %d rival %d; lat -8 %d -16 %d -32 %d; goal -8 %d -32 %d", self, s[0x1c / 4] >> 8, x, I32(sec, 0xe0), I32(sec, 0xe4), road[0x194 / 4] >> 8, s[0xec / 4], road[0x160 / 4], mode, fast, road[0x168 / 4] == g_playerRider ? 1 : road[0x168 / 4] ? 2 : 0,
                    w[i].h[(n + 24) & 31], w[i].h[(n + 16) & 31], w[i].h[n & 31], w[i].g[(n + 24) & 31], w[i].g[n & 31]);
                dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
            w[i].out = o; w[i].h[w[i].n & 31] = x; w[i].g[w[i].n & 31] = road[0x194 / 4] >> 8; w[i].n++; } }
    if (mode == -1) return;
    { int rr_ArsenalStaggered(int o); if (rr_ArsenalStaggered(self)) return; }   /* (parried: no steering for a moment - arsenal.c) */
    cond = (mode == 1) || (RrCopBike(self));
    if (cond) {
        unsigned char tab = (&(*(unsigned char *)&rec_sndPlayerEngine.tbl_riderLink))[*(signed char *)(self + 0x328)];
        if (tab != *(unsigned char *)(g_playerRider + 0x328)) {
            if (tab != 0xff) return;
        }
    }
    ecx = road[0x198 / 4] - s[0x1c / 4];
    {   /* off a single road (past its edge, on the dirt - bumped or punched out there): back on it three times as sharply, aiming a third as far ahead - it came back over 4 pieces,
           riding the rocks beside the road (user 2026-12-17 "shouldnt the ai always try to steer away from the sides of the road", note Pacific Highway 3666); the
           player's bike (an AI drive) too; RR_OLDAIOFFROAD=1 as before */
        static int old = -1; char ev[4]; int sec = s[0x2c / 4], x = s[0x28 / 4] >> 8;
        if (old < 0) old = GetEnvironmentVariableA("RR_OLDAIOFFROAD", ev, sizeof ev) > 0;
        {   static int oe = -1; if (oe < 0) oe = GetEnvironmentVariableA("RR_OLDAIEDGE", ev, sizeof ev) > 0;   /* (a single road's half byte is 7 - & 3 = 3 - never 0 (road_types.h; physics.c found the same of its
                                                                     obstacle rule 2026-12-19): this never fired off a fork; RR_OLDAIEDGE=1 as before) */
            if (!old && (unsigned)sec >= 0x10000u && ((*(unsigned char *)(sec + 0x36) & 3) == 0 || (!oe && (*(unsigned char *)(sec + 0x36) & 3) == 3)) && (x > I32(sec, 0xe4) + 20 || x < I32(sec, 0xe0) - 20)) ecx /= 3;
            /* a rider run wide in a turn - within 40 of a single road's edge or past it: he steers back sharply and comes off the throttle, 1/48 of his speed a tick down to 4500, the harder the
               higher the level (levels 3 - 5; half as much below).  The line kept inside the edges (below) alone changed nothing: 110 came off against 98, at 11000 .. 15000 well past the edge in
               the turns at 576 - 614 and 2203 - 2212 - carried out by their speed */
            if (!oe && self != g_playerRider && (unsigned)sec >= 0x10000u && (*(unsigned char *)(sec + 0x36) & 3) == 3 && (x > I32(sec, 0xe4) - 40 || x < I32(sec, 0xe0) + 40)) {
                int lv = (unsigned char)rec_playerRecord.g_playerLevel, v = s[0xec / 4]; if (x <= I32(sec, 0xe4) + 20 && x >= I32(sec, 0xe0) - 20) ecx /= 3;
                if (v > 4500) { v -= v / (lv >= 2 ? 48 : 96); if (v < 4500) v = 4500; s[0xec / 4] = v; }
                /* shoved past the edge by another rider (the trace, RR_EDGETRACE=1, 2026-12-30: his line 30 .. 260 inside the road all the while, and he 100 units further out in 8 calls - bumped and
                   kicked off a road 500 wide by a field of 22 .. 36): he holds on - carried back towards the edge 9 units a call on levels 3 - 5, 4 below, so that only a hard shove takes him the
                   40 further to the things beside the road */
                {   int pull = (lv >= 2 ? 9 : 4) << 8; if (x > I32(sec, 0xe4)) s[0x28 / 4] -= pull; else if (x < I32(sec, 0xe0)) s[0x28 / 4] += pull; } } } }
    a = s[0x18 / 4];
    ebp = -1 - ((a + (a < 0 ? 7 : 0)) >> 3);
    ebp = ebp * (fast ? 4 : 1);
    ebp = (int)(((unsigned)ebp * (unsigned)s[0x288 / 4]) << 2);
    {   /* test switch RR_TESTFALLAI=<ticks>: every computer rider near the player knocked off after riding that long, again and again (no damage) */
        static int tf = -1; static struct { int p, n; } w[24]; char ev[12]; int i;
        if (tf < 0) { char *q = ev; tf = 0; if (GetEnvironmentVariableA("RR_TESTFALLAI", ev, sizeof ev) > 0) while (*q >= '0' && *q <= '9') tf = tf * 10 + *q++ - '0'; }
        if (tf > 0 && self != g_playerRider && s[0x2f4 / 4] == 0 && s[0xec / 4] > 2000) { for (i = 0; i < 23 && w[i].p && w[i].p != self; i++) ; w[i].p = self;
            if (++w[i].n >= tf + i * 7) { w[i].n = 0; RiderCollide(self, 0x2000000, 0, 2); return; } } }
    goal = road[0x194 / 4]; slim = road[0x19c / 4]; FootSteer(self, &goal, &slim);   /* (round the player on foot) */
    {   /* the line a rider steers for kept inside a single road's edges (user 2026-12-30 "improve opponent ai when handling obstacles and turns ... all the ai crash in the same spots", "on the higher
           levels i definitely want them crashing maybe 20% less"): measured on the Pacific Highway (levels 3 - 5, 8 minutes each) 98 riders came off on things beside the road, every one 65 .. 400
           past the edge of a road 250 wide each way - their line, the original's for its wider roads, ran out there (pieces 313 - 328: 13 of them).  The margin grows with the level: 30 + 15 a level.
           RR_OLDAIEDGE=1 as before */
        static int oe = -1; char ev[4]; int sec = s[0x2c / 4], lv = (unsigned char)rec_playerRecord.g_playerLevel, m; if (oe < 0) oe = GetEnvironmentVariableA("RR_OLDAIEDGE", ev, sizeof ev) > 0;
        if (lv > 4) lv = 4; m = 30 + 15 * lv;
        if (!oe && self != g_playerRider && (unsigned)sec >= 0x10000u && (*(unsigned char *)(sec + 0x36) & 3) == 3 && I32(sec, 0xe4) - I32(sec, 0xe0) > 2 * m + 60) {
            int lo = (I32(sec, 0xe0) + m) << 8, hi = (I32(sec, 0xe4) - m) << 8; if (goal < lo) goal = lo; if (goal > hi) goal = hi; } }
    ebp = ebp - s[0x28 / 4] + goal;
    e = (ebp + (ebp < 0 ? 0xff : 0)) >> 8;
    tgt = (int)((unsigned)(VectorAngle(ecx, e) & 0xff) << 16);
    if (tgt >= 0x800000) tgt -= 0x1000000;
    if (s[0x160 / 4] != 0 || (s[0x60 / 4] < 0 ? -s[0x60 / 4] : s[0x60 / 4]) >= 0xe)
        RiderLeanToLateral(self, tgt * 8, 0);
    {
        int v = s[0xec / 4], lim = slim;
        ebp = (v >> 12) + (v >> 7) + (v >> 9);
        if (ebp < lim) {
            if (fast && ((lim - (lim >> 31)) >> 1) <= ebp) RiderLeanMode(self, 0);
            else RiderLeanMode(self, 1);
        } else if (ebp == lim) RiderLeanMode(self, 0);
        else RiderLeanMode(self, 2);
    }
}

/* ---- AI route follow ---- */
/* fetch the next route target for rider (or its leader's rider) `rider` from its planner record (+0x2fc -> +0x1d8): returns through *dist the distance still to go (+0x1dc - own +0x1c) and through *lateral the lateral offset to steer towards; copies the target's velocity (+0x1e0 / +0x1e4 / +0x1e8) to the rider (+0xec / +0xf0 / +0xf4); when the target is reached either picks the next route point (MotionPathKey) or stops the rider */
RR_REPLACE_FAST(AiRouteNextTarget, rr_AiRouteNextTarget, 12);
unsigned __fastcall rr_AiRouteNextTarget(int self, int *dist, int *lateral)
{
    int mode = I32(self, 0xc4);
    int r = self;
    int rec, plan, v, n, t, speed, lat, s28, s288, rt;
    char skill, lead;
    unsigned char fl, flag;
    unsigned u;
    unsigned *next;
    int s18;

    if (mode != 4)
        r = I32(self, 0x1c4);
    rec = I32(r, 0x2fc);
    skill = *(char *)(r + 0x164);
    plan = I32(rec, 0x1d8);
    lead = *(char *)((int)&tbl_riderLead + *(char *)(r + 0x328) * 0x18 + 1);
    fl = *(unsigned char *)((int)&tbl_laneInfo + *(char *)(r + 0x328) * 0x30 + 1) & 2;
    flag = fl >> 1;
    if (fl != 0 && lead != '\0' && I32(I32(rec, 0x1c4), 0x2f4) != 0)
        UnusedRiderNetClear(r);

    if (flag == 0) {
        if (mode == 4) {
            u = 0xffffffff;   /* the network sync record: never filled */
            if (u != 0)
                return u & 0xffffff00;
            u = I32(r, 0x2f4);
            if (u != 2 && u != 1)
                return u & 0xffffff00;
        } else if (I32(I32(rec, 0x1c4), 0x2f4) == 0) {
            u = 0xffffffff;   /* the network sync record: never filled */
            if (u != 0)
                return u & 0xffffff00;
        } else {
            u = 0xffffffff;
            if (u != 0 && lead == '\0')
                return u & 0xffffff00;
            v = 0;
            I32(plan, 0x1dc) = I32(plan, 0x1dc) + v;
            if (lead != '\0') {
                u = UnusedRiderNetClear(r);
                return u & 0xffffff00;
            }
            if (I32(I32(rec, 0x1c4), 0x2f4) != 0)
                return *(unsigned *)(rec + 0x1c4) & 0xffffff00;
        }
    }
    v = 0;
    I32(plan, 0x1dc) = I32(plan, 0x1dc) + v;
    if (flag == 0) {
        next = (unsigned *)MotionPathKey(*(char *)(r + 0x328), g_raceTime_as_int);
        if (next == 0)
            return 0;
        v = next[2];
        I32(plan, 0x1dc) = v;
        t = 0;
        I32(plan, 0x1dc) = t + v;
        I32(plan, 0x1d8) = next[0];
        I32(plan, 0x1ec) = next[1];
        I32(plan, 0x1e4) = next[4];
        I32(plan, 0x1e8) = next[5];
        I32(plan, 0x1e0) = next[3];
    }
    n = I32(plan, 0x1dc) - I32(r, 0x1c);
    s18 = I32(r, 0x18);
    s28 = I32(r, 0x28);
    s288 = I32(r, 0x288);
    rt = I32(plan, 0x1d8);
    if (0 < n && I32(plan, 0x1e0) == 0)
        I32(plan, 0x1e0) = 20000;
    if (dist != 0)
        *dist = n;
    if (lateral != 0)
        *lateral = ((-1 - ((int)(s18 + (s18 >> 0x1f & 7U)) >> 3)) * ((-(unsigned)(skill < ')') & 0xfffffffd) + 4) * s288 * 4 - s28) + rt;
    speed = I32(plan, 0x1e4);
    I32(r, 0xf0) = speed;
    I32(r, 0xf4) = I32(plan, 0x1e8);
    I32(r, 0xec) = I32(plan, 0x1e0);
    if (n < 1) {
        if (flag != 0) {
            u = UnusedRiderNetSync(r);
            return u & 0xffffff00;
        }
        I32(plan, 0x1e0) = 0;
        I32(r, 0x240) = 0;
        I32(r, 0xec) = 0;
        I32(r, 0xf0) = 0;
        I32(r, 0xf4) = 0;
        I32(r, 0x114) = 0;
        I32(r, 0x118) = 0;
        I32(r, 0x11c) = 0;
        return 0;
    }
    return (((unsigned)speed >> 8) << 8) | 1;
}

/* steering response of a bike: asks AiRouteNextTarget for the two values and turns the angle into a lean push */
RR_REPLACE_FAST(BikeSteeringResponse, rr_BikeSteeringResponse, 4);
void __fastcall rr_BikeSteeringResponse(int *self)
{
    int *m = self;
    int v4, v8;
    if (self[0xc4 / 4] != 4) m = (int *)self[0x1c4 / 4];
    if ((char)AiRouteNextTarget((int)self, (int)&v8, (int)&v4)) {
        int t = (int)VectorAngle(v8, (v4 + ((v4 >> 31) & 0xff)) >> 8);
        int a;
        t = (t & 0xff) << 16;
        if (t >= 0x800000) t -= 0x1000000;
        a = m[0x60 / 4];
        a = a < 0 ? -a : a;
        if (m[0x160 / 4] != 0 || a >= 0xe) RiderLeanToLateral((int)m, t * 8, 0);
    }
}

/* horizontal overlap test between two objects: low byte 1 when they overlap by < 0xf0 and the lane distance is < 0x8000;
   the upper 24 bits keep whatever the original left (lane distance, or the overlap) */
RR_REPLACE_FAST(ObjectsOverlapX, rr_ObjectsOverlapX, 8);
unsigned __fastcall rr_ObjectsOverlapX(int a, int b)
{
    unsigned d = I32(a, 0x1c) - I32(a, 0x178);
    int edge = I32(b, 0x1c) + I32(b, 0x178);
    if (edge < (int)d && (d = d - edge, (int)d < 0xf0)) {
        unsigned lane = I32(a, 0x28) - I32(b, 0x28);
        unsigned sign = (int)lane >> 31;
        int dist = (lane ^ sign) - sign;
        return ((unsigned)dist & 0xffffff00u) | (unsigned)(dist < 0x8000);
    }
    return d & 0xffffff00u;
}

RR_REPLACE_FAST(AiFollowTick, rr_AiFollowTick, 4);
void __fastcall rr_AiFollowTick(int p)
{
    int rider = I32(p, 0x2fc);
    int obj = I32(rider, 0x1d8);
    if ((char)AiChooseOvertakeTarget(p) == 0) {
        int t, d;
        AiLookaheadGoal(p);
        t = I32(I32(obj, 0x168), 0x28);
        d = I32(obj, 0x194) - t;
        if ((d < 0 ? -d : d) >= 0x9000 && (!RrCopRec(rider))) {
            rr_AiOvertakeTick(p);
            return;
        }
        I32(obj, 0x194) = t;
    }
    RiderSteerToRoad(p);
}

static void RaceOverWhy(const char *why, int obj)   /* (the log: why the race ended, where) */
{   char m[120]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll");
    wsprintfA(m, "race over: %s at piece %d lat %d", why, I32(obj, 0x1c) >> 8, I32(obj, 0x28) >> 8);
    dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
/* lateral x past the edge of a walled section (kind 1: +0x14c / +0x158 the walls' feet, +0x150 / +0x15c their far points, +0x154 / +0x160 their heights) - the race lost.
   Past a wall's foot: lost, as the original.  Past a drop's (height < 1: the coast) only out at its far point - where True 3D has the water; between the drop's edge and
   there it is the beach / the slope down (user, 2026-12-03: "the fence in penisula highway is also a game over, its only if i go over too far into the beach should it be a
   game over"; RiderOffRoad holds the player at that far point) */
static int OffTheEdge(int sec, int x)
{   if (x < I32(sec, 0x14c)) return I32(sec, 0x154) >= 1 || x <= I32(sec, 0x150) + 60;
    if (x > I32(sec, 0x158)) return I32(sec, 0x160) >= 1 || x >= I32(sec, 0x15c) - 60;
    return 0; }
/* a hard landing on a walled section short of the edge (the verge, or past a drop's foot on the beach / slope but short of the water): a crash, not a
   lost race (physics.c's hard landing; the original ended the race for any hard landing there) */
int rr_OnTheBeach(int sec, int x)
{   static int old = -1; if (old < 0) old = getenv("RR_OLDBEACHLAND") != NULL;   /* (test switch RR_OLDBEACHLAND=1: past the foot a crash too, as before) */
    if (!old) return I8(sec, 0x3c) == 1 && x >= I32(sec, 0x14c) && x <= I32(sec, 0x158);   /* the verge only: the bike landing past the feet - on the beach, the slope down to it - the race
                                                                                             lost (user 2026-12-13 "landing the bike on the beach should be immediate loss") */
    return I8(sec, 0x3c) == 1 && !OffTheEdge(sec, x); }
RR_REPLACE_FAST(AiBehaviourTick, rr_AiBehaviourTick, 4);
void __fastcall rr_AiBehaviourTick(int p)
{
    int r = I32(p, 0x2fc);
    int st = I32(r, 0x1d8);
    int ob = r + 0x70;
    int dx, dy, sx, sy, lim;
    if (I32(p, 0x324) == -1) { UnusedAiNetTick(p); return; }
    if (I32(p, 0x2f4) == 3) {
        if (I8(ob, 0x10) != 0x29) RiderResetAfterCrash(p);
        return;
    }
    if (I32(p, 0x2f4) != 2) return;

    if (I32(st, 0x138 + I8(st, 0x160) * 4) > 0x4b0 && (!RrCopRec(r))) {
        {   static int nw = -1; if (nw < 0) { char e[4]; nw = GetEnvironmentVariableA("RR_TESTNOWRECK", e, sizeof e) > 0; }   /* (test switch RR_TESTNOWRECK: up again, meter full) */
            if (nw && g_playerRider == p && I32(p, 0x2f0) == 0) I32(p, 0x2f0) = I32(p, 0x2ec); }
        if (I32(p, 0x2f0) == 0) {
            if (g_playerRider == p) { RaceOverWhy("down too long with the bike wrecked", p); RaceStateSet(5, 0xb4); }
            I32(r, 0xec) = 0;
            if (I8(ob, 0x10) != 0x25) AnimModeWithFallback(ob, 0x25);
        } else {
            AnimModeWithFallback(ob, 0x29);
            AnimSlotWithFallback(ob, 2);
            I32(p, 0x2f4) = 3;
        }
    }
    if (I8(ob, 0x10) == 0x26) {
        if (g_playerRider == p && !(I8(r, 0xc0) & 0x10)) {
            int a = I32(p, 0x140);
            if (I8(a, 0x3c) == 1) {
                int b;
                sx = I32(p, 0x28) >> 8;
                if (OffTheEdge(a, sx)) { RaceOverWhy("the rider off the edge (a drop)", p); RaceStateSet(5, 0xb4); I32(p, 0x2f0) = 0; return; }
                b = I32(r, 0x140);
                sy = I32(r, 0x28) >> 8;
                {   static int old = -1; if (old < 0) old = getenv("RR_OLDDROPCHK") != NULL;   /* (the bike tested against its own piece's drop only when that piece has one - kind 1,
                       the sea side; the edge fields mean other things on other kinds: test_3d Pacific Highway level 5 lost "the bike off the edge (a drop)" at piece 2837, a kind 4
                       piece, its left edge 84 / "drop" 1218, the bike 562 left of the road on flat grass with the rider one piece back on a kind 1 piece; RR_OLDDROPCHK=1 as before) */
                    if (!old && I8(b, 0x3c) != 1) b = 0; }
                if (b && OffTheEdge(b, sy)) { RaceOverWhy("the bike off the edge (a drop)", r); RaceStateSet(5, 0xb4); I32(p, 0x2f0) = 0; return; }
            }
        }
        dx = I32(p, 0x1c) - I32(r, 0x1c);
        dy = (I32(p, 0x28) - I32(r, 0x28)) - 6000;
        {
            int v = (int)RiderLeanNoop();
            lim = (v + ((v >> 31) & 0x7f)) >> 7;
        }
        if (lim >= (dx < 0 ? -dx : dx) && (dy < 0 ? -dy : dy) <= 0x1770) {
            if (I32(p, 0x2f0) == 0) {
                I32(r, 0xec) = 0;
                AnimModeWithFallback(ob, 0x25);
                return;
            }
            I32(r, 0x28) = I32(r, 0x28) + 6000;
            I32(p, 0x28) = I32(r, 0x28);
            I32(r, 0xec) = 0;
            AnimModeWithFallback(ob, 0x29);
            AnimSlotWithFallback(ob, 2);
            I32(p, 0x2f4) = 3;
            return;
        }
        if (((*(int *)&rec_featureAccum1.g_inputBits) & 0x7800) && !FootTestFall() && g_playerRider == p && g_demoMode == 0 && rec_sndPlayerEngine.g_raceState == 1) {
            if (((*(int *)&rec_featureAccum1.g_inputBits) & 0x1000) && dx < 0) dx = -1;
            else if (((*(int *)&rec_featureAccum1.g_inputBits) & 0x800) && dx > 0) dx = 1;
            else dx = 0;
            dy = ((*(int *)&rec_featureAccum1.g_inputBits) & 0x4000) ? -256 : (int)((unsigned)((*(int *)&rec_featureAccum1.g_inputBits) & 0x2000) >> 5);
            I32(st, 0x138 + I8(st, 0x160) * 4) = 0;
        }
        {
            unsigned int v = (VectorAngle(dx, (dy + ((dy >> 31) & 0xff)) >> 8) & 0xff) << 16;
            I32(r, 0x128) = v;
            if ((int)v > 0x800000) I32(r, 0x128) = v - 0x1000000;
        }
        I32(r, 0xec) = (int)RiderLeanNoop();
        I32(r, 0x5c) = I32(r, 0x128);
        return;
    }
    if (I8(ob, 0x10) == 0x25) {
        if (I32(p, 0x2f0) == 0 && (int)AbsDiff(I32(r, 0x1c), I32(p, 0x1c)) < 0x50) {
            if (I8(ob, 0x18) < 1) return;
            if (g_playerRider == p && !(I8(r, 0xc0) & 0x10)) {
                {   static int nw = -1; if (nw < 0) { char e[4]; nw = GetEnvironmentVariableA("RR_TESTNOWRECK", e, sizeof e) > 0; }   /* (test switch RR_TESTNOWRECK=1: the meter full again, the race on -
                                                                     a test drive reaching a course's far pieces) */
                    if (nw) { I32(p, 0x2f0) = I32(p, 0x2ec); return; } }
                { char m[96]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "race over: the bike wrecked (meter 0) at piece %d lat %d", I32(p, 0x1c) >> 8, I32(p, 0x28) >> 8);
                  dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
                RaceStateSet(5, 0xb4); return; }
            {
                int v = I32(p, 0x2ec);
                I32(p, 0x2f0) = (v + ((v >> 31) & 3)) >> 2;
            }
            return;
        }
        if (I8(ob, 0x18) >= 2) AnimSlotWithFallback(ob, 0x26);
    }
}

/* true when obj's position (+0x28) is on the far side of the midpoint of the target's bounds (axis chosen by +0x1ec); upper bits are the midpoint's */
RR_REPLACE_FAST(ObjectPastTargetMid, rr_ObjectPastTargetMid, 4);
unsigned __fastcall rr_ObjectPastTargetMid(int obj)
{
    int t = I32(obj, 0x2c);
    int mid;
    if (I32(obj, 0x1ec) == 1) {
        mid = (I32(t, 0xe4) + I32(t, 0xec)) / 2;
        return ((unsigned)mid & 0xffffff00u) | (unsigned)(mid * 0x100 < I32(obj, 0x28));
    }
    mid = (I32(t, 0xe0) + I32(t, 0xe8)) / 2;
    return ((unsigned)mid & 0xffffff00u) | (unsigned)(I32(obj, 0x28) < mid * 0x100);
}

/* is the gap to the car ahead (found at lane + laneOff) large enough for the overtake the AI wants?  (bool in the low byte) */
RR_REPLACE_FAST(AiOvertakeGapOk, rr_AiOvertakeGapOk, 12);
int __fastcall rr_AiOvertakeGapOk(int *self, int scale, int laneOff)
{
    char base = (char)SlotOffset((int)self, 0);
    int *other = (int *)CandidateMatch((int)self, (char)(laneOff + base), (unsigned)(((unsigned)((laneOff + base) < 0) - 1) & 2), 0x14, -1);
    unsigned absv, sgn, sum, z;
    int y, diff, lhs, rhs;
    if (other == NULL) return 1;
    sgn = other[0x42] >> 31;
    absv = (other[0x42] ^ sgn) - sgn;
    sum = (unsigned)(((int)(absv & 0xfffff00fu) >> 4) + ((int)(absv & 0xfffffe01u) >> 1) + (absv & 0xffffff80u) * 2);
    y = (int)sum / (g_negLevel + 1);
    z = (unsigned)(scale * 0x191) >> 8;
    lhs = (int)(((unsigned)y * z) & 0xffffff0fu) >> 4;
    diff = self[7] - other[7];
    sgn = diff >> 31;
    rhs = (int)((((unsigned)diff ^ sgn) - sgn) & 0xfffffff0u);
    return lhs <= rhs;
}

/* the nearest overtaking target within 0x800 along the road: its id (+0xf0), or -1 */
RR_REPLACE_FAST(AiNearestOvertakeTarget, rr_AiNearestOvertakeTarget, 4);
int __fastcall rr_AiNearestOvertakeTarget(int *self)
{
    char lane = (char)SlotOffset((int)self, 0);
    if ((*(unsigned char *)(self[0xb] + 0x37) & 0x18) != 0) {
        unsigned kind = *(unsigned *)((char *)&tbl_sideKinds + (char)(((unsigned)(-1 < lane) - 1u) & 2) * 4);
        int *ahead = (int *)ObjectNeighbourSearch((int)self, (int)kind, 1, 0x1e0);
        int *behind = (int *)ObjectNeighbourSearch((int)self, (int)kind, 0, 0x1e0);
        if (behind != NULL) {
            int takeBehind = (ahead == NULL);
            if (!takeBehind) {
                unsigned d1 = behind[7] - self[7], s1 = (int)d1 >> 31;
                unsigned d2 = ahead[7] - self[7], s2 = (int)d2 >> 31;
                takeBehind = (int)((d1 ^ s1) - s1) <= (int)((d2 ^ s2) - s2);
            }
            if (takeBehind) ahead = behind;
        }
        if (ahead != NULL) {
            unsigned sg = (ahead[7] - self[7]) >> 31;
            if ((int)(((ahead[7] - self[7]) ^ sg) - sg) < 0x801) return ahead[0x3c];
        }
    }
    return -1;
}

/* ---- AI / physics steps ---- */
/* run the five "zone" actions selected by the byte program at tbl_aiProg0 / 30 / 38 (picked by which half of the road the segment is in) */
extern int rr_farModel;   /* gpu_scene.c */
void rr_World3DBegin(void); void rr_World3DEnd(void);   /* world3d_feed.c: the side structures are part of the true-3D world */
RR_REPLACE_FAST(AiZoneActions, rr_AiZoneActions, 4);
void __fastcall rr_AiZoneActions(int *seg)
{
    int rec = seg[3];
    char *prog = &tbl_aiProg1;
    int limit = (rec_Controls.g_projWidth >> 1) * 0x10000;
    int n = 5;
    if (seg[0x18] < limit) {
        if (seg[0x1a] <= limit) prog = &tbl_aiProg2;
    } else {
        prog = &tbl_aiProg0;
    }
    do {
        int lo, hi;
        switch (*prog) {
        case 0:
            hi = I32(rec, 0xe8);
            lo = -10000;
            VisibleObjectsHooks((int)seg, lo, hi);
            break;
        case 1:
            if ((*(unsigned char *)(seg[3] + 0x3b) & 1) != 0 && !(rr_farModel && seg[6] > 0x2100)) { rr_World3DBegin(); GroundMarkQueue((int)seg, 0); rr_World3DEnd(); }   /* not beyond the original 33 segments (RR_FAR_ZONE); true-3D world: replaced */
            break;
        case 2:
            hi = I32(rec, 0xec);
            lo = I32(rec, 0xe8);
            VisibleObjectsHooks((int)seg, lo, hi);
            break;
        case 3:
            if ((*(unsigned char *)(seg[3] + 0x3b) & 2) != 0 && !(rr_farModel && seg[6] > 0x2100)) { rr_World3DBegin(); GroundMarkQueue((int)seg, 1); rr_World3DEnd(); }
            break;
        case 4:
            hi = 10000;
            lo = I32(rec, 0xec);
            VisibleObjectsHooks((int)seg, lo, hi);
            break;
        }
        n--;
        prog++;
    } while (n != 0);
}
