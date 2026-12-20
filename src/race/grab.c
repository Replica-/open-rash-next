/* race\grab.c - the backhand held down (user, 2026-12-20: "if you hold down the backhand attack it becomes a temporary grab and that forces the enemy bike
 * to follow your bikes movement for a brief moment ... if the backhand is held down it then acts as a clothesline attack on people if it didnt immediately
 * grab anyone. If the hand is held out it is harder to control the bike steering wise"):
 *
 *   - the backhand key still down when the blow lands (ai.c rr_AiAttackResolve, the hit frame): the arm stays out (the animation step frozen: the script's
 *     +0x14 expiry pushed away) instead of the normal backhand hit;
 *   - a rider alongside then: GRABBED - for GRAB_TICKS his bike follows the player's (the same speed, the same sideways offset, the same distance along the
 *     road); let go (key up or time up) he is flung off sideways with a backhand's blow;
 *   - nobody alongside: the arm stays out up to ARM_TICKS - a CLOTHESLINE: the first rider it meets takes a blow 1..3 times a backhand's (more the more the
 *     two speeds differ) and loses speed; the arm comes in then;
 *   - arm out or holding someone: the steering works every other frame only.
 * Every race, every rider class (fists, club, chain).  RR_OLDGRAB=1: the backhand as before.  RR_GRABLOG=1: log lines (RR_LOG).  Test switch RR_GRABTEST=1:
 * the backhand pressed and held by itself whenever a rider is alongside (60 ticks between tries). */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"
#include "rider_slots.h"
#include <string.h>

RR_DATA(int, g_playerRider);
#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define INBITS (*(unsigned *)&rec_featureAccum1.g_inputBits)
#define GRAB_TICKS 45
#define ARM_TICKS  90

static unsigned RaceT(void) { return (*(unsigned *)&rec_featureAccum1.g_raceTime); }
static int Env(const char *n) { char e[4]; return GetEnvironmentVariableA(n, e, sizeof e) > 0 && e[0] == '1'; }
static void Log(const char *t)
{   static int on = -1; static void (__stdcall *dl)(const char *);
    if (on < 0) { HMODULE m = GetModuleHandleA("rrddraw.dll"); on = Env("RR_GRABLOG"); dl = m ? (void (__stdcall *)(const char *))GetProcAddress(m, "RR_DbgLog") : 0; }
    if (on && dl) { char b[160]; sprintf(b, "grab t=%u: %s", RaceT(), t); dl(b); } }
static int Off(void) { static int o = -1; if (o < 0) o = Env("RR_OLDGRAB"); return o; }

static unsigned g_bhT;          /* a backhand started (race time + 1), its blow not landed yet */
static int g_arm;               /* the arm held out: 1 */
static unsigned g_armEnd;       /* ... until */
static int g_held;              /* the rider object held (0: none) */
static unsigned g_heldEnd;
static int g_dx, g_dz;          /* his sideways offset (+0x28) and road distance (+0x1c) from the player when grabbed */
static int g_prevKey;
static int g_want;              /* the backhand held past GRAB_HOLD ticks: its blow becomes the grab (the key hidden from the game's own wind-up hold, which
                                   would keep the arm back until the key comes up) */
#define GRAB_HOLD 15
static unsigned g_testT;

static int g_testN;             /* (RR_GRABTEST: tries so far - even: a grab, odd: a clothesline) */
static int Nearest(int a)
{   int i, n = RrFieldN(), best = 0, bz = 1 << 30;
    for (i = 0; i < n; i++) { int o = RrRiderAt(i), z; if (!o || o == a || !I32(o, 0x2fc) || I32(o, 0x2f4) != 0) continue; z = I32(o, 0x1c) - I32(a, 0x1c); if ((z < 0 ? -z : z) < (bz < 0 ? -bz : bz)) { bz = z; best = o; } }
    return best; }
static void PutBeside(int a, int dv)   /* (test: the nearest rider put right beside the player, dv faster) */
{   int b = Nearest(a); char m[80];
    if (!b) return;
    I32(b, 0x1c) = I32(a, 0x1c); I32(b, 0x28) = I32(a, 0x28) + (I32(a, 0x28) > 0 ? -12000 : 12000); I32(b, 0xec) = I32(a, 0xec) + dv;
    sprintf(m, "test: %08x put beside the player (+%d)", b, dv); Log(m); }
static int Down(int r) { return !r || I32(r, 0x2f4) != 0; }
static int Alongside(int a)     /* a rider the player's arm reaches (either side), 0 = none */
{   int i, n = RrFieldN(), cls = I32(I32(a, 0x2fc), 0x1d4);
    if (cls == 3) cls = 0;
    for (i = 0; i < n; i++) { int b = RrRiderAt(i);
        if (!b || b == a || Down(b) || !I32(b, 0x2fc)) continue;
        if ((RidersAlongside(a, b, 0, cls) & 0xff) || (RidersAlongside(a, b, 1, cls) & 0xff)) return b; }
    return 0; }
static void ArmIn(int a)
{   if (g_arm && a && I32(a, 0x2fc)) I32(I32(a, 0x2fc) + 0x70, 0x14) = (int)RaceT();   /* (the frozen step runs on) */
    if (g_arm) Log("arm in");
    g_arm = 0; }
static void Let(int a, int fling)
{   int b = g_held; char m[80];
    g_held = 0;
    if (!b || Down(b) || Down(a)) return;
    if (fling) { I32(b, 0x288) += g_dx >= 0 ? 4000 : -4000; RiderHitBonus(a, b); { void rr_ArsenalHit(int a, int b); rr_ArsenalHit(a, b); } }
    sprintf(m, "let go of %08x (%s)", b, fling ? "flung" : "down"); Log(m); }

/* ai.c rr_AiAttackResolve, the player's blow at its hit frame: 1 = handled here (no normal hit) */
int rr_GrabResolve(int a)
{
    unsigned t = RaceT(); int b; char m[80];
    if (Off() || a != g_playerRider) return 0;
    if (g_arm || g_held) return 1;   /* (the arm out: the clothesline / the hold are rr_GrabTick's) */
    if (!g_want) return 0;   /* (a normal blow: the backhand not held) */
    g_want = 0; g_bhT = 0;
    I32(I32(a, 0x2fc) + 0x70, 0x14) = 0x7fffffff;   /* (the arm stays out) */
    g_arm = 1; g_armEnd = t + ARM_TICKS;
    if ((b = Alongside(a)) != 0) {
        g_held = b; g_heldEnd = t + GRAB_TICKS; g_dx = I32(b, 0x28) - I32(a, 0x28); g_dz = I32(b, 0x1c) - I32(a, 0x1c);
        sprintf(m, "grabbed %08x (dx %d dz %d)", b, g_dx, g_dz); Log(m);
    } else Log("arm out: clothesline");
    return 1;
}

/* every race frame of the player (arsenal.c rr_ArsenalPlayerTick, before player_control.c reads the keys) */
void rr_GrabTick(int a)
{
    unsigned t = RaceT(); int key, b; char m[96];
    static int test = -1;
    if (Off() || !a || a != g_playerRider) return;
    if (test < 0) test = Env("RR_GRABTEST");
    if (t < 2) { g_want = 0; g_bhT = 0; g_arm = 0; g_held = 0; g_prevKey = 0; g_testT = 0; }
    {   static int wasDown; int st = I32(a, 0x2fc) + 0x70;
        if (Down(a) != wasDown || (test && Down(a) && t % 150 == 0)) { wasDown = Down(a); sprintf(m, "player %s: state %d anim mode %d frame %d expiry %d (now %u) speed %d", wasDown ? "down" : "up", I32(a, 0x2f4),
            *(unsigned char *)(st + 0x10), *(signed char *)(st + 0x11), I32(st, 0x14), t, I32(a, 0xec)); Log(m); } }
    if (Down(a)) { g_want = 0; g_arm = 0; g_held = 0; g_bhT = 0; g_prevKey = 0; return; }
    {   static unsigned nextT; int beat = 0; if (t < 2 || nextT > t + 600) nextT = 0;
        if (test && !nextT) Log("grab test on");
        if (test && t >= nextT) { nextT = t + 300; beat = 1; }
    if (beat) {   /* (test: the nearest rider every 10 s) */
        int i, n = RrFieldN(), best = 0, bz = 1 << 30;
        for (i = 0; i < n; i++) { int o = RrRiderAt(i), z; if (!o || o == a || !I32(o, 0x2fc)) continue; z = I32(o, 0x1c) - I32(a, 0x1c); if ((z < 0 ? -z : z) < (bz < 0 ? -bz : bz)) { bz = z; best = o; } }
        if (best) { sprintf(m, "nearest %08x dz %d dx %d cls %d", best, bz, I32(best, 0x28) - I32(a, 0x28), I32(I32(a, 0x2fc), 0x1d4)); Log(m); }
        if (best && !g_arm && !g_held && !Down(best) && t > 200 && !Alongside(a)) {   /* (test: that rider put alongside, so the backhand has someone to grab) */
            I32(best, 0x1c) = I32(a, 0x1c) + 8; I32(best, 0x28) = I32(a, 0x28) + (I32(a, 0x28) > 0 ? -14000 : 14000); I32(best, 0xec) = I32(a, 0xec);
            sprintf(m, "test: %08x put alongside (now %d)", best, Alongside(a)); Log(m); } } }
    if (test && (g_arm || g_held || g_want || (g_bhT && t + 1 - g_bhT < 120) || (t > 120 && t >= g_testT && Alongside(a)))) {   /* (test: press and hold) */
        if (!g_arm && !g_held && !g_bhT) g_testT = t + 60;
        INBITS |= 0x80; }
    key = (INBITS & 0x80) != 0;
    if (key && !g_prevKey && !g_arm && !g_held) { g_bhT = t + 1; g_want = 0; if (test) Log("backhand pressed"); }   /* (a backhand: its blow comes to rr_GrabResolve) */
    g_prevKey = key;
    if (!key) g_want = 0;   /* (let go before the blow: the game's own backhand) */
    else if (g_bhT && !g_want && !g_arm && !g_held && t + 1 - g_bhT >= GRAB_HOLD) { g_want = 1; if (test) { Log("held: a grab"); g_testN++; } }
    if (test && g_want && (g_testN & 1) == 1 && !Alongside(a)) PutBeside(a, 0);   /* (test, odd tries: someone to grab when the blow lands) */
    if (test && g_arm && !g_held && (g_testN & 1) == 0 && t + 30 < g_armEnd && t % 20 == 0) PutBeside(a, 3000);   /* (even tries: someone overtaking into the arm) */
    if (g_bhT && t + 1 - g_bhT > 240) { g_bhT = 0; g_want = 0; }   /* (no blow came) */
    if (g_held) {
        b = g_held;
        if (Down(b) || !key || t >= g_heldEnd) { Let(a, !Down(b)); ArmIn(a); }
        else {   /* (his bike follows the player's) */
            I32(b, 0x28) = I32(a, 0x28) + g_dx; I32(b, 0x1c) = I32(a, 0x1c) + g_dz; I32(b, 0xec) = I32(a, 0xec); I32(b, 0x288) = I32(a, 0x288); }
    } else if (g_arm) {
        if (!key || t >= g_armEnd) ArmIn(a);
        else if ((b = Alongside(a)) != 0) {   /* the clothesline */
            int dv = I32(b, 0xec) - I32(a, 0xec), k;
            if (dv < 0) dv = -dv;
            k = 1 + dv / 2500; if (k > 3) k = 3;
            while (k-- > 0 && !Down(b)) RiderHitBonus(a, b);
            { void rr_ArsenalHit(int a, int b); rr_ArsenalHit(a, b); }
            I32(b, 0xec) -= dv / 2 + 600; if (I32(b, 0xec) < 0) I32(b, 0xec) = 0;
            I32(b, 0x288) += I32(b, 0x28) >= I32(a, 0x28) ? 3000 : -3000;
            sprintf(m, "clothesline %08x (dv %d)", b, dv); Log(m);
            ArmIn(a); }
    }
    if (g_want || g_arm || g_held) INBITS &= ~0x80u;   /* (the game sees the key up: the swing goes on, no new backhand) */
    if ((g_arm || g_held) && (t & 1)) INBITS &= ~3u;   /* (an arm out: the steering every other frame) */
}
