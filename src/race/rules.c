/* race\rules.c - the gameplay rules (user, 2026-12-20), each with its own on/off flag (Restroom > Game Options rows, video.ini keys - the shim's winscale.inc
 * g_ruleKey / RR_Rule; test switch RR_RULES=<hex mask>):
 *
 *   1 Police by level  (RULE_POLICE)    police riders come more often the higher the level (rider.c CopDue: every 0x1000 / 0xd00 / 0xa80 / 0x800 / 0x600 ticks,
 *                                       the second one at levels 4-5 half way between) and on coming out a police rider is out for the player with a chance by
 *                                       level - 15 / 30 / 50 / 75 / 95 % - closing in fast and riding at the player's speed to attack (the hunters below)
 *   2 Grudge riders    (RULE_GRUDGE)    a character who dislikes the player (reputation -25 or worse) may hunt the player: every 10 s, behind the player a chance of
 *                                       20 % and more the worse the reputation, ahead of the player a smaller one; a hunt lasts a minute or until he is knocked off
 *   3 Assassins        (RULE_ASSASSIN)  a character with reputation -60 or worse sends two assassins - black bikes and riders, not in the race (rider.c
 *                                       rr_AssassinSpawn): wherever the player is placed, two come up from behind and hunt the player until each is knocked
 *                                       off - as many visits a race as the level at most (5 on level 5), spread over the course, and never within ASS_REST
 *                                       of the last pair; the gang's name on the course once, at the start (user 2026-12-24)
 *   4 Reputation       (RULE_REP)       the player's standing with each character, -100 .. +100 (saved: RrArsenalSave.rep, savegame.c version 4) - a hit on him -1,
 *                                       knocking him off -12; knocking off a character he has it in for (Schmooze's Who's Who: rr_SchmoozeInfo) +6; a bounty
 *                                       done for him +15, failed -10; a knockout bounty +15, forfeited -20.  Shown on Schmooze's Who's Who
 *   5 Police bribes    (RULE_BRIBE)     Hurt Hardware sells them (shop.inc, RraBribePrice): caught by the police off the bike or stopped, a bribe is used
 *                                       instead of the bust - both police riders leave and none comes for 2 minutes
 *   6 Knockout bounty  (RULE_BOUNTY)    a Schmooze offer (arsenal.c MakeOffer kind 5): knock off N riders next race, never the one who asks
 *   (Weather by level, RULE_WEATHER, is the shim's: weather.inc)
 *
 * The hunters (police, grudge riders, assassins) take the player as their rival when within 16 pieces (ai.c rr_AiSpeedControl: rr_HuntRival), close in with
 * a big edge from behind (rr_HuntEdgePct) and ride at the player's speed once alongside (rr_HuntSpeed).  Grudge riders, assassins, reputation, bribes and
 * the knockout bounty are Big Game only; the police rule every race.  Races stay repeatable: no rand() - an own sequence seeded from the race (RR_SEED).
 * Test switches: RR_RULESLOG=1 (each event in the shim's log), RR_REPSET=<c>:<rep>[,...] (reputations at the race start), RR_ASSNOW=1 (assassins on
 * from the start), RR_ASSN=1 (one assassin, not two: recordings), RR_BRIBES=<n> (bribes held at the race start). */
#include "../rr.h"
#include "../data/records.h"
#include "../platform/arsenal_api.h"
#include "../platform/gpu_api.h"
#include "rider_slots.h"
#include <string.h>

RR_DATA(int,   g_gameMode);
RR_DATA(char,  g_unsavedChanges);
RR_DATA(int,   g_playerRider);
RR_DATA(int,   g_copRider);
RR_DATA(int,   g_riderCount);

#define I32(p, o) (*(int *)((char *)(p) + (o)))
extern RrArsenal g_arsenal;                                  /* arsenal.c */
int __cdecl sprintf(char *dst, const char *fmt, ...);
static int Num(const char *s) { int v = 0, neg = *s == '-'; if (neg) s++; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return neg ? -v : v; }
char * __fastcall rr_CharacterNameOf(unsigned char slot);     /* ui\rider_names.c */
unsigned __fastcall rr_RiderHudObject(int obj);               /* ui\hud.c */
int RrRiderAt(int i);
int rr_SchmoozeInfo(int c, int *a, int *b, int *qa, int *qb); /* ui\menu_pages.c */
int rr_AssassinSpawn(int k, int back, int lat); void rr_AssassinDrop(int k);   /* rider.c */
int rr_WingSpawn(int k, int back, int lat); void rr_WingDrop(int k);              /* rider.c */

enum { RULE_WEATHER, RULE_POLICE, RULE_GRUDGE, RULE_ASSASSIN, RULE_REP, RULE_BRIBE, RULE_BOUNTY, RULE_HARDCORE };
int rr_Rule(int r)
{   static int (__stdcall *f)(int); static int looked;
    if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; f = m ? (int (__stdcall *)(int))GetProcAddress(m, "RR_Rule") : 0; }
    return f ? f(r) : 0; }
static int BigGame(void) { return g_gameMode == 2; }
static unsigned RaceT(void) { return (*(unsigned *)&rec_featureAccum1.g_raceTime); }
static int Level(void) { int l = rec_playerRecord.g_playerLevel; return l < 0 ? 0 : l > 4 ? 4 : l; }
/* the Course Editor's race options (user, 2026-12-20 "in the editor allow me to toggle on certain options for the race eg. player weapons, assassins, cop levels" - courseedit.c
   TestDriveFrom; any race, Big Game or not, nothing saved): RR_TD_ASSASSINS=1 = a pair of assassins from 10 s in whatever the reputations (lethal: the player has no arm guards),
   RR_POLICE=<1..5> = the police as at that level whatever the race's (how often they come, the chance one hunts the player, the second police rider at 4-5) */
static int EnvDigit(const char *n) { char e[4]; return GetEnvironmentVariableA(n, e, sizeof e) > 0 && e[0] >= '0' && e[0] <= '9' ? e[0] - '0' : -1; }
int rr_TdAssassins(void) { static int v = -2; if (v == -2) v = EnvDigit("RR_TD_ASSASSINS") >= 1 || EnvDigit("RR_DUEL") == 1; return v; }
/* ---- the duel test (user 2026-12-21: "show a video of the player fighting an assassin for 2 minutes straight. make them both invulnerable during the test. and log what
   they did, statistics wise. make it a test"): test switch RR_DUEL=1 (analysis\test_duel.ps1) - one assassin, sent 10 s in just ahead of the player (sent again 2 s after he
   is dropped), and for 2 minutes from then neither he nor the player loses health to the other's blows (ai.c rr_AiAttackResolve tops it up before the hit and puts it back
   after, the damage counted) and the katana kills nobody; the AI drive has the player swing his weapon (ai.c) and block / parry the assassin's blows (arsenal.c GuardTick).
   Every blow's outcome, each swing and kick, falls, a summary every 30 s and at the end go to RR_DUEL_LOG; then the game quits */
/* RR_DUEL=2 (user 2026-12-21 "show me a duel between two riders ... on the highest level l5"): the player against one of the race's own riders - the nearest from 10 s in, on a
   retaliation hunt (rules.c rr_HuntRival steers him to the player, ai.c has him swing his weapon - rr_RulesRetaliating) paced alongside as an assassin is (AssPace); apart
   4 s, the next nearest.  Everything else as RR_DUEL=1 */
int rr_Duel(void) { static int v = -2; if (v == -2) v = EnvDigit("RR_DUEL"); return v == 1 || v == 2; }
static int DuelMode(void) { return EnvDigit("RR_DUEL"); }
static int g_dOpp;   /* (RR_DUEL=2: the rider the player duels) */
static struct { int swings, kicks, hits, blocked, bparried, aparried, dmg, lethal, falls; } g_ds[2];
static unsigned g_assDropAt[2], g_dApartT;    /* an assassin knocked off: dropped at this race time; the duel's riders apart since */
static int g_dSwingNo[2], g_dOutNo[2] = { -1, -1 }, g_dMode[2], g_dFrame[2], g_dDone, g_dSpawns, g_dDrops, g_dNear, g_dTicks; static unsigned g_dT0, g_dDrop;
static void DuelLog(const char *t)
{   static int on = -1; static char path[MAX_PATH];
    if (on < 0) on = GetEnvironmentVariableA("RR_DUEL_LOG", path, sizeof path) > 0;
    if (on) { HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL); DWORD n; int l = 0; while (t[l]) l++;
        if (h != INVALID_HANDLE_VALUE) { WriteFile(h, t, (DWORD)l, &n, NULL); WriteFile(h, "\r\n", 2, &n, NULL); CloseHandle(h); } } }
static const char *g_dWho[2] = { "player", "assassin" };
static int DuelWho(int bike) { return !bike ? -1 : bike == g_playerRider ? 0 : (g_dOpp ? bike == g_dOpp : RrAssassinBike(bike)) ? 1 : -1; }
int rr_DuelLive(void) { return rr_Duel() && g_dT0 && !g_dDone; }
int rr_duelDmg;   /* (rider.c: the rider meter loss the duel pair was spared - ai.c reads it round each hit) */
int rr_DuelInvuln(int o) { return rr_DuelLive() && DuelWho(o) >= 0; }
/* rider.c rr_RiderApplyHit: a duel rider would have come off (a crash, a kick into something) - kept on, counted (once a second at most: a crash is felt tick after tick) */
void rr_DuelSavedFall(int r)
{   static unsigned last[2]; int w = DuelWho(r); unsigned t = RaceT(); char m[80];
    if (w < 0 || (last[w] && t - last[w] < 30)) return;
    last[w] = t; g_ds[w].falls++; sprintf(m, "duel t=%u: the %s would have come off - kept on the bike", t - g_dT0, g_dWho[w]); DuelLog(m); }
int rr_DuelPair(int a, int b) { return rr_DuelLive() && DuelWho(a) >= 0 && DuelWho(b) >= 0 && DuelWho(a) != DuelWho(b); }
/* ai.c: rider a's blow on b - out 0 lands, 1 blocked (lands cut), 2 parried by a block, 3 parried by an attack, 4 the katana's kill (not dealt); dmg = health it took */
void rr_DuelBlow(int a, int b, int out, int dmg)
{   static const char *const on[5] = { "lands", "is blocked", "is parried (block)", "is parried (attack)", "would have killed (katana, no arm guards)" };
    int w = DuelWho(a); char m[160];
    if (!rr_DuelPair(a, b)) return;
    g_ds[w].dmg += dmg;
    if (out == 4) { g_ds[w].lethal++; sprintf(m, "duel t=%u: the %s's blow %s", RaceT() - g_dT0, g_dWho[w], on[4]); DuelLog(m); return; }
    if (g_dOutNo[w] == g_dSwingNo[w]) { if (dmg) { sprintf(m, "duel t=%u:   (and %d more damage)", RaceT() - g_dT0, dmg); DuelLog(m); } return; }   /* (one outcome a swing) */
    g_dOutNo[w] = g_dSwingNo[w];
    if (out == 0) g_ds[w].hits++; else if (out == 1) g_ds[w].blocked++; else if (out == 2) g_ds[w].bparried++; else g_ds[w].aparried++;
    sprintf(m, "duel t=%u: the %s's %s %s (damage %d)", RaceT() - g_dT0, g_dWho[w], I32(I32(a, 0x2fc), 0x1d4) == 3 ? "kick" : "blow", on[out], dmg); DuelLog(m); }
static void DuelSummary(const char *head)
{   char m[200]; int w; unsigned s = (RaceT() - g_dT0) / 30;
    sprintf(m, "duel %s at %u:%02u - opponents %d, given up / dropped %d; within reach %d%% of the time", head, s / 60, s % 60, g_dSpawns, g_dDrops, g_dTicks ? g_dNear * 100 / g_dTicks : 0); DuelLog(m);
    for (w = 0; w < 2; w++) { int att = g_ds[w].swings + g_ds[w].kicks, res = g_ds[w].hits + g_ds[w].blocked + g_ds[w].bparried + g_ds[w].aparried;
        sprintf(m, "  %-8s swings %3d  kicks %3d | landed %3d  blocked %3d  parried(block) %3d  parried(attack) %3d  missed %3d | damage dealt %5d  katana kills saved %d  falls saved %d",
            g_dWho[w], g_ds[w].swings, g_ds[w].kicks, g_ds[w].hits, g_ds[w].blocked, g_ds[w].bparried, g_ds[w].aparried, att > res ? att - res : 0, g_ds[w].dmg, g_ds[w].lethal, g_ds[w].falls); DuelLog(m); } }
/* rr_RulesTick, every tick in a duel */
static void DuelOpp(unsigned t);
int rr_DuelOpponent(void) { return DuelMode() == 2 ? g_dOpp : rr_assBike[0]; }   /* (arsenal.c: whose swings the AI drive's guard watches) */
static void DuelTick(unsigned t)
{   int w, ab = rr_assBike[0];
    if (DuelMode() == 2) { DuelOpp(t); ab = g_dOpp; }
    if (!g_dT0 || g_dDone) return;
    for (w = 0; w < 2; w++) { int b = w ? ab : g_playerRider, own = b ? I32(b, 0x2fc) : 0, md, fr, hr; char m[96];
        if (!own) { g_dMode[w] = -1; continue; }
        if ((hr = I32(own, 0x1e0)) != 0 && I32(hr, 0x3c) < I32(hr, 0x38)) I32(hr, 0x3c) = I32(hr, 0x38);   /* (invulnerable: the rider meter kept full - rider.c spares its losses too) */
        md = *(unsigned char *)(own + 0x70 + 0x10); fr = *(char *)(own + 0x70 + 0x11);
        if ((md != g_dMode[w] || fr < g_dFrame[w]) && md >= 10 && md <= 27) {   /* (a new swing: another animation, or the same one started over) */ if (md >= 26) g_ds[w].kicks++; else g_ds[w].swings++; g_dSwingNo[w]++;
            sprintf(m, "duel t=%u: the %s %s (animation %d)", t - g_dT0, g_dWho[w], md >= 26 ? "kicks" : "swings", md); DuelLog(m); }
        g_dMode[w] = md; g_dFrame[w] = fr; }
    { void rr_DuelPlayerAttack(int ab); rr_DuelPlayerAttack(ab); }   /* (ai.c: the player's attacks) */
    if (DuelMode() == 1 && ab && g_playerRider && !g_assDropAt[0]) { int dz = I32(ab, 0x1c) - I32(g_playerRider, 0x1c); if (dz < -1500 || dz > 1500) { if (!g_dApartT) g_dApartT = t; } else g_dApartT = 0;
        if (g_dApartT && t - g_dApartT > 120) { char m[80]; sprintf(m, "duel t=%u: apart 4 s (%d units) - the assassin sent again", t - g_dT0, dz); DuelLog(m);   /* (kept together) */
            g_dApartT = 0; rr_AssassinDrop(0); g_dDrop = t - 45; g_dDrops++; ab = 0; } }
    if (ab && g_playerRider) { int dz = I32(ab, 0x1c) - I32(g_playerRider, 0x1c), dx = (I32(ab, 0x28) - I32(g_playerRider, 0x28)) >> 8; g_dTicks++;
        if (dz > -400 && dz < 400 && dx > -0x50 && dx < 0x50) g_dNear++; }
    if (ab && g_playerRider && (t - g_dT0) % 30 == 0) { int c = I32(g_playerRider, 0x140); char m[120];   /* (once a second: where both ride against the road's edges) */
        sprintf(m, "duel t=%u: pos player lat %d, %s lat %d, road %d..%d, gap %d", t - g_dT0, I32(g_playerRider, 0x28) >> 8, g_dWho[1], I32(ab, 0x28) >> 8, c ? I32(c, 0xe0) : 0, c ? I32(c, 0xe4) : 0,
            (I32(ab, 0x1c) - I32(g_playerRider, 0x1c)) >> 4); DuelLog(m); }
    if ((t - g_dT0) % 900 == 0 && t != g_dT0) DuelSummary("so far");
    if (t - g_dT0 >= 3600) { g_dDone = 1; DuelSummary("OVER (2 minutes)"); DuelLog("duel end"); ExitProcess(0); } }
static int TdPolice(void) { static int v = -2; if (v == -2) { v = EnvDigit("RR_POLICE"); v = v >= 1 && v <= 5 ? v - 1 : -1; } return v; }
int rr_PoliceLevel(void) { return TdPolice() >= 0 ? TdPolice() : Level(); }   /* (0..4 - rider_slots.c RrCop2Wanted) */
static void Log(const char *t)
{   static int on = -1; static void (__stdcall *dl)(const char *);
    if (on < 0) { char e[4]; HMODULE m = GetModuleHandleA("rrddraw.dll"); on = GetEnvironmentVariableA("RR_RULESLOG", e, sizeof e) > 0; dl = m ? (void (__stdcall *)(const char *))GetProcAddress(m, "RR_DbgLog") : 0; }
    if (on && dl) { char b[200]; sprintf(b, "rules t=%u: %s", RaceT(), t); dl(b); } }
static unsigned g_rs = 1;   /* the race's own random sequence */
static int Rnd(int n) { g_rs = g_rs * 1103515245u + 12345u; return n > 0 ? (int)((g_rs >> 8) % (unsigned)n) : 0; }

/* ---- reputation ---- */
/* (user 2026-12-21: "you dont lose reputation for hitting gangs at the end of the race / you only lose 1 point to a maximum of one gang per race depending on who you
   annoyed the most. if you didnt knock anyone off you didnt piss anyone off ... do a max of +10 -10"): the reputation runs -10 .. +10 (REP_MAX); a race costs -1 with the
   one gang the player knocked off the most riders of (its leader counts double), nothing for hits; hostile at REP_HOSTILE or worse, friendly at REP_FRIENDLY, assassins
   at REP_ASSASSIN.  Saves from before (-100 .. +100) are divided by 10 when read (RepFix) */
#define REP_MAX       10
#define REP_HOSTILE  (-3)
#define REP_FRIENDLY   3
#define REP_ASSASSIN (-6)
static void RepFix(void)
{   int i, big = 0;
    for (i = 0; i < 8; i++) if (g_arsenal.s.rep[i] > REP_MAX || g_arsenal.s.rep[i] < -REP_MAX) big = 1;
    if (big) for (i = 0; i < 8; i++) g_arsenal.s.rep[i] = (signed char)(g_arsenal.s.rep[i] / 10); }
static int RepOn(void) { return BigGame() && rr_Rule(RULE_REP); }
/* the leaders' relationships (user 2026-12-20 "lore friendly relationships ... Axle is dating Pearl" - the Road Rash wiki): Axle and Pearl are a couple, Slim Jim is Axle's one
   friend, Bose is the pacifist the fighters hate and Cydney's friend, Milwaukee Jon likes everyone but Bose, Rhonda is friendly to all but Bose (and Mike), Mike likes the good
   racers.  rr_LeaderRel: what leader c starts out feeling for leader o - REP_PARTNER, REP_FRIENDLY, REP_HOSTILE or 0 (ui\menu_widgets.c shows it on the character page) */
#define REP_PARTNER 5
static const unsigned char g_relPartner[9] = { 0, 5, 0, 0, 0, 1, 0, 0, 0 };
static const unsigned short g_relLike[9] = { 0, 1 << 7, 1 << 3, 1 << 2, 1 << 1 | 1 << 3 | 1 << 5 | 1 << 6 | 1 << 7 | 1 << 8, 1 << 4 | 1 << 8, 1 << 4 | 1 << 5 | 1 << 7, 1 << 1 | 1 << 6, 1 << 3 | 1 << 5 | 1 << 7 };
static const unsigned short g_relHate[9] = { 0, 1 << 2 | 1 << 4 | 1 << 8, 1 << 1 | 1 << 4 | 1 << 5 | 1 << 6 | 1 << 7 | 1 << 8, 1 << 1 | 1 << 4 | 1 << 5 | 1 << 7, 1 << 2, 1 << 2 | 1 << 3 | 1 << 6, 1 << 2 | 1 << 8, 1 << 2 | 1 << 3 | 1 << 4 | 1 << 8, 1 << 2 | 1 << 6 };
int rr_LeaderRel(int c, int o)   /* (+1 / -1: user 2026-12-22 "starting reputation should be +1 or -1 not +3 -3" - the partner +1 too; was +5 / +3 / -3) */
{   if (c < 1 || c > 8 || o < 1 || o > 8 || c == o) return 0;
    if (getenv("RR_OLDREPSTART")) { if (g_relPartner[c] == o) return REP_PARTNER; if (g_relLike[c] >> o & 1) return REP_FRIENDLY; if (g_relHate[c] >> o & 1) return REP_HOSTILE; return 0; }
    if (g_relPartner[c] == o || (g_relLike[c] >> o & 1)) return 1;
    if (g_relHate[c] >> o & 1) return -1;
    return 0; }
/* a new Big Game's character picked (ui\menu_actions.c rr_CharacterSelect): the other leaders' reputation with the player starts as his leader's relationships - his friends
   friendly, his rivals hostile (user 2026-12-22 "when the player selects a leader it should apply the reputations to the player on a new game") */
void rr_RepStart(int c)
{   int o; char b[96];
    for (o = 1; o <= 8; o++) g_arsenal.s.rep[o - 1] = (signed char)rr_LeaderRel(c, o);
    g_unsavedChanges = 1; sprintf(b, "reputation: a new game as %s - the leader's relationships", rr_CharacterNameOf((unsigned char)c)); Log(b); }
int rr_RepShown(void) { return RepOn(); }   /* (ui\menu_widgets.c: Who's Who shows the numbers) */
int rr_Rep(int c) { RepFix(); return c >= 1 && c <= 8 ? g_arsenal.s.rep[c - 1] : 0; }
static int g_annoy[9];   /* this race: riders of gang c the player knocked off (its leader counts 2) - the race end's -1 goes to the most */
static int g_annoyLeader[9];   /* ... and the leader himself among them */
static int g_charBike[9];          /* character c's bike in this race (0 = not in it) */
/* reputation changes made in a race wait until the race is over (user 2026-12-20: "the reputation impacts only happen at the end of the race ... the win / loss screen should
   show what happened to the reputation and why"): queued here, merged by character and reason, applied and listed by rr_RulesRaceEnd.  Schmooze answers (outside a race) apply at once */
static int g_inRace;
static struct { int c, d, n; char why[64]; } g_rq[40]; static int g_rqN;
static void RepApply(int c, int d, const char *why)
{   int v; char b[120];
    v = g_arsenal.s.rep[c - 1] + d; if (v < -REP_MAX) v = -REP_MAX; if (v > REP_MAX) v = REP_MAX;
    g_arsenal.s.rep[c - 1] = (signed char)v; g_unsavedChanges = 1;
    sprintf(b, "reputation %s %+d = %d (%s)", rr_CharacterNameOf((unsigned char)c), d, v, why); Log(b); }
void rr_RepAdd(int c, int d, const char *why)
{   int i;
    if (!RepOn() || c < 1 || c > 8 || c == (unsigned char)rec_playerRecord.g_playerCharacter || !d) return;
    if (!g_inRace) { RepApply(c, d, why); return; }
    for (i = 0; i < g_rqN; i++) if (g_rq[i].c == c && !strcmp(g_rq[i].why, why)) { g_rq[i].d += d; g_rq[i].n++; return; }
    if (g_rqN < 40) { g_rq[g_rqN].c = c; g_rq[g_rqN].d = d; g_rq[g_rqN].n = 1; lstrcpynA(g_rq[g_rqN].why, why, sizeof g_rq[0].why); g_rqN++; }
}
static const char *RepWhy(const char *w)
{   static const char *const m[][2] = { { "hit", "you hit them" }, { "hit one of his gang", "you hit their gang" }, { "knocked off", "you knocked them off their bike" },
        { "knocked off one of his gang", "you knocked off their gang" }, { "knocked off an enemy of his", "you knocked off someone they hate" }, { "bounty done", "you finished their bounty" },
        { "annoyed most", "you knocked off their riders the most" }, { "annoyed most, him too", "you knocked them and their riders off the most" },
        { "bounty failed", "you failed their bounty" }, { "knockout bounty done", "you did their gang job" }, { "knockout bounty forfeited", "you touched them or their gang" }, { "crash job done", "you did their crash job" }, { "chaos job done", "you did their chaos job" },
        { "crash job forfeited", "you put down one of their own" } };
    int i; for (i = 0; i < (int)(sizeof m / sizeof m[0]); i++) if (!strcmp(m[i][0], w)) return m[i][1]; return w; }
/* the race is over: apply the queue, and the lines for the win / loss screen (appended to *note) */
const char *rr_GangName(int leader);   /* rider_slots.c */
static void RepFlush(char *note, int noteN, char *title, int titleN)
{   char t[1100]; int i, any = 0, c, most = 0, who = 0, lost = rec_sndPlayerEngine.g_raceState != 2; t[0] = 0;   /* (lost: wrecked, busted or beaten - session.c's result screens) */
    for (c = 1; c <= 8; c++) if (g_annoy[c] > most) { most = g_annoy[c]; who = c; }   /* (the one gang annoyed the most: -1; nobody knocked off, nobody annoyed) */
    if (who && !lost) rr_RepAdd(who, -1, g_charBike[who] && g_annoy[who] >= 2 && g_annoyLeader[who] ? "annoyed most, him too" : "annoyed most");
    if (lost) { int k = 0; for (i = 0; i < g_rqN; i++) if (g_rq[i].d > 0) g_rq[k++] = g_rq[i]; if (k < g_rqN) Log("reputation: race lost - its losses dropped"); g_rqN = k; }   /* (a race lost costs
                                                                    no reputation - user 2026-12-22 "when you completely crash out / or lose forget the reputation hit, the damage is bad enough") */
    memset(g_annoy, 0, sizeof g_annoy); memset(g_annoyLeader, 0, sizeof g_annoyLeader);
    g_inRace = 0;
    /* a line for each gang leader, for the message box to draw as a card (msgbox.inc MbRepCards: the emblem, the gang's colours, before -> after, up or down - user 2027-01-01 "make this more
       visual show the gang colours and -1 +1 etc or down arrow show before nad after reputation"): \x01 leader | before | after | name | gang | why; several reasons for one leader: one line, the net change */
    for (c = 1; c <= 8; c++) { char l[200], why[96]; int before = g_arsenal.s.rep[c - 1], k = 0; why[0] = 0;
        for (i = 0; i < g_rqN; i++) if (g_rq[i].c == c && g_rq[i].d) { const char *w = RepWhy(g_rq[i].why); RepApply(c, g_rq[i].d, g_rq[i].why);
            if (strlen(why) + strlen(w) + 3 < sizeof why) { if (k) strcat(why, ", "); strcat(why, w); } k++; }
        if (!k) continue;
        sprintf(l, "%s\x01%d|%d|%d|%s|%s|%s", any ? "\n" : "", c, before, g_arsenal.s.rep[c - 1], rr_CharacterNameOf((unsigned char)c), rr_GangName(c), why); any = 1;
        if (strlen(t) + strlen(l) < sizeof t) strcat(t, l); }
    g_rqN = 0;
    if (!any) return;
    if (note[0] && (int)(strlen(note) + strlen(t) + 4) < noteN) { strcat(note, "\n\n"); strcat(note, t); }
    else if (!note[0]) { lstrcpynA(note, t, noteN); lstrcpynA(title, "Reputation", titleN); }
}

/* ---- this race ---- */
static unsigned g_lastHit[64]; static int g_lastHitBike[64];   /* the player's last hit on a rider (race time + 1) */
#define HUNT_N 12
static struct { int bike, kind; unsigned until; } g_hunt[HUNT_N];   /* kind 1 police, 2 grudge, 3 assassin; until 0 = no end */
static unsigned g_immuneUntil;     /* a bribe paid: the police leave the player alone until then */
static int g_jobCount[RRA_JOB_N], g_jobOff;   /* the crash and the chaos job: riders put down this race / the crash job's asker or his gang touched */
static int g_koCount, g_koForfeit; /* knockout bounty: riders the player knocked off this race / knocked off the one who asked */
static int g_assOn, g_assChar;     /* assassins this race, sent by character g_assChar */
static int g_assStep, g_assVisits, g_assPair, g_assMet; static unsigned g_assWait;   /* pairs that reached the player so far; a pair is out; ... and one of them has been near him; none before this race time */
#define ASS_REST 5400   /* (ticks, 90 s at 60 a second - measured 2026-12-24: user 2026-12-24 "when an assassin is neutralised it takes awhile for them to come back again") */
static int g_assNextDist;          /* the player's distance to go (rider +0x1f8) at which the next pair comes; 0 = not yet set */
static unsigned g_grudgeBeat;     /* the grudge roll's last 300-tick block */
static unsigned g_wingDropAt[3], g_wingSpawnAt[3];   /* the wingmen (user 2026-12-20): one knocked off is dropped at this race time; one gone comes back at this one */
static int WingTest(void) { static int v = -1; char e[4]; if (v < 0) v = GetEnvironmentVariableA("RR_WINGPUSH", e, sizeof e) > 0 ? e[0] - '0' : 0; return v; }   /* (test switch RR_WINGPUSH=1: the player boxed in - they ride right beside and in front of him - steers into the nearest one; 2: and none gives way) */
#define WING_THROUGH 10                    /* touching him this many ticks on end: he brakes whatever is behind him and the player goes through, never held up */
static unsigned g_wingT0[3], g_wingT1[3];  /* the contact going on: since / last race tick + 1 */
static int WingThrough(int k) { unsigned t = RaceT() + 1; return k >= 0 && g_wingT1[k] && t - g_wingT1[k] < 6 && g_wingT1[k] - g_wingT0[k] >= WING_THROUGH; }
static unsigned g_wingYield[3]; static int g_wingSideY[3];   /* race tick + 1 he gives way until (0 = no) / to which side of the player (1 right) */
static int g_wingFoe[3], g_wingHits;   /* each wingman's foe (WingPick), their blows this race */
static int g_atkBike; static unsigned g_atkT;        /* the last rider to hit the player (not police, not a wingman) and when (race time + 1): the wingmen go for him */
static char g_msg[64]; static int g_msgGood; static unsigned g_msgT;   /* a message on the course (the HUD: rr_RulesHud) */
static void Msg(const char *t) { lstrcpynA(g_msg, t, sizeof g_msg); g_msgGood = 0; g_msgT = RaceT() + 1; Log(t); }
void rr_RulesMsg(const char *t, int good) { Msg(t); g_msgGood = good; }
int rr_RulesMsgGood(void) { return g_msgGood; }
int rr_RulesHud(char *t, int n)   /* arsenal.c rr_ArsenalHud: the message's age in race ticks (-1 = none) and its text */
{   unsigned now = RaceT(); if (!g_msgT || now + 1 < g_msgT || now + 1 - g_msgT > 180) return -1; lstrcpynA(t, g_msg, n); return (int)(now + 1 - g_msgT); }

static int CharOf(int bike) { int c; if (!bike) return 0; for (c = 1; c <= 8; c++) if (g_charBike[c] == bike) return c; return 0; }
/* the gang leader (character 1..8) whose gang rider `bike` rides in (0 = none: police, assassins, the player), and the slot of a bike */
static int GangOfBike(int bike)
{   int i; if (!bike || bike == g_playerRider || bike == g_copRider || bike == rr_cop2 || RrAssassinBike(bike)) return 0;
    for (i = 1; i < RrFieldN(); i++) if (RrRiderAt(i) == bike) return rr_GangOf(i);
    return 0; }
/* ui\hud.c (user, 2026-12-20 note "put the symbol of the gang next to the player name please and the reputation with that gang Friendly or Hostile"): the gang (its leader 1..8,
   0 none - the police, assassins, wingmen) of the rider whose name is on the dash, and the player's reputation with its leader (*rep; 0x7fff = not shown: no Big Game / no Reputation rule) */
int rr_HudRivalGang(int bike, int *rep) { int g = GangOfBike(bike); *rep = g && RepOn() ? g_arsenal.s.rep[g - 1] : 0x7fff; return g; }
static int Hunt(int bike) { int i; if (!bike) return -1; for (i = 0; i < HUNT_N; i++) if (g_hunt[i].bike == bike) return i; return -1; }
static void HuntAdd(int bike, int kind, unsigned until, const char *why)
{   int i = Hunt(bike); char b[120];
    if (i < 0) for (i = 0; i < HUNT_N && g_hunt[i].bike; i++) {}
    if (i >= HUNT_N) return;
    g_hunt[i].bike = bike; g_hunt[i].kind = kind; g_hunt[i].until = until;
    sprintf(b, "hunter %d (%s) out for the player: %s", kind, kind == 1 ? "police" : kind == 3 ? "assassin" : CharOf(bike) ? rr_CharacterNameOf((unsigned char)CharOf(bike)) : "gang member", why); Log(b); }
static void HuntEnd(int i) { if (i >= 0 && i < HUNT_N) memset(&g_hunt[i], 0, sizeof g_hunt[i]); }
int rr_HuntKind(int bike) { int i = Hunt(bike); return i < 0 ? 0 : g_hunt[i].kind; }
/* RR_DUEL=2 (DuelTick, every tick): the player's rival - kept on a retaliation hunt and at the assassins' pace alongside; apart 4 s, given up for the next nearest */
static void DuelOpp(unsigned t)
{   int i, best = 0, bd = 3000; char m[120]; int AssPace(int b);
    if (g_dDone || !g_playerRider || t <= 300) return;
    if (g_dOpp) { int dz = I32(g_dOpp, 0x1c) - I32(g_playerRider, 0x1c), v = AssPace(g_dOpp), h = Hunt(g_dOpp);
        if (v >= 0) I32(g_dOpp, 0xec) = v;
        if (h < 0 || g_hunt[h].kind != 2) HuntAdd(g_dOpp, 2, t + 600, "the duel"); else g_hunt[h].until = t + 600;
        if (dz < -1500 || dz > 1500) { if (!g_dApartT) g_dApartT = t; } else g_dApartT = 0;
        if (g_dApartT && t - g_dApartT > 120) { sprintf(m, "duel t=%u: apart 4 s (%d units) - the next nearest rider", t - g_dT0, dz); DuelLog(m); HuntEnd(Hunt(g_dOpp)); g_dOpp = 0; g_dApartT = 0; g_dDrops++; }
        return; }
    for (i = 1; i < RrFieldN(); i++) { int o = RrRiderAt(i), d; if (!o || o == g_playerRider || RrCopBike(o) || RrAssassinBike(o) || RrWingBike(o)) continue;
        d = I32(o, 0x1c) - I32(g_playerRider, 0x1c); if (d < 0) d = -d; if (d < bd) { bd = d; best = o; } }
    if (!best) return;
    g_dOpp = best; if (!g_dT0) g_dT0 = t; g_dSpawns++; g_dWho[1] = "rival";
    HuntAdd(best, 2, t + 600, "the duel");
    sprintf(m, "duel t=%u: the player's rival: %s (weapon class %d), %d units away", t - g_dT0, CharOf(best) ? rr_CharacterNameOf((unsigned char)CharOf(best)) : "a gang member",
        I32(I32(best, 0x2fc), 0x1c8), bd); DuelLog(m); }
static int PlayerUp(void) { return g_playerRider && I32(g_playerRider, 0x2f4) == 0 && I32(g_playerRider, 0x324) != -1; }
static int Gap(int bike) { return (I32(g_playerRider, 0x1c) - I32(bike, 0x1c)) >> 8; }   /* pieces the rider is behind the player (- = ahead) */

/* the track page (ui\menu_screen.c rr_LevelModsDraw - user, 2026-12-20 "That someone is out to get you should appear in the level selection not in the game"): the character
   who has put a price on the player's head - assassins in the next race, as rr_RulesRaceBegin decides it - or 0 */
static void RepSetEnv(void)   /* test switch RR_REPSET=<c>:<rep>[,...]: reputations (at the race start, and on the track page) */
{
    char e[64];
    RepFix();
    if (BigGame() && GetEnvironmentVariableA("RR_REPSET", e, sizeof e) > 0) {
        char *p = e; while (*p) { int cc = 0, v = 0, neg = 0; while (*p >= '0' && *p <= '9') cc = cc * 10 + *p++ - '0'; if (*p == ':') { p++; if (*p == '-') { neg = 1; p++; } while (*p >= '0' && *p <= '9') v = v * 10 + *p++ - '0'; }
            if (v > REP_MAX) v = REP_MAX;
            if (cc >= 1 && cc <= 8) g_arsenal.s.rep[cc - 1] = (signed char)(neg ? -v : v); while (*p && *p != ',') p++; if (*p) p++; } }
}
int rr_AssassinThreat(void)
{
    int c, worst = 0, who = 0;
    RepSetEnv();
    if (!BigGame() || !rr_Rule(RULE_ASSASSIN) || !rr_Rule(RULE_REP)) return 0;
    for (c = 1; c <= 8; c++) if (c != (unsigned char)rec_playerRecord.g_playerCharacter && g_arsenal.s.rep[c - 1] < worst) { worst = g_arsenal.s.rep[c - 1]; who = c; }
    return worst <= REP_ASSASSIN ? who : 0;
}
static void GangMsg(int c)   /* "THE <gang> ARE GOING AFTER YOU", once a race for each gang */
{   char m[80], *p;
    sprintf(m, "THE %s ARE GOING AFTER YOU", rr_GangName(c)); for (p = m + 4; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; Msg(m); }
/* arsenal.c RaceBegin (the player's first race frame) */
void rr_PrizeRaceBegin(void);   /* ui\menu_pages.c: the courses qualified on before this race (a repeat's top 3 pays 30 % less) */
void rr_RulesRaceBegin(void)
{
    int i, c, worst = 0; char e[64], b[120];
    rr_PrizeRaceBegin();
    g_inRace = BigGame(); g_rqN = 0; memset(g_annoy, 0, sizeof g_annoy); memset(g_annoyLeader, 0, sizeof g_annoyLeader);
    memset(g_charBike, 0, sizeof g_charBike); memset(g_lastHit, 0, sizeof g_lastHit); memset(g_lastHitBike, 0, sizeof g_lastHitBike); memset(g_hunt, 0, sizeof g_hunt);
    g_immuneUntil = 0; g_koCount = g_koForfeit = 0; g_jobCount[0] = g_jobCount[1] = g_jobOff = 0; g_assOn = 0; g_assChar = 0; g_assNextDist = 0; g_msgT = 0; g_assDropAt[0] = g_assDropAt[1] = 0; g_grudgeBeat = 0;
    g_assVisits = g_assPair = g_assMet = 0; g_assWait = 0;
    memset(g_wingDropAt, 0, sizeof g_wingDropAt); memset(g_wingSpawnAt, 0, sizeof g_wingSpawnAt); g_atkBike = 0; g_atkT = 0; memset(g_wingFoe, 0, sizeof g_wingFoe); memset(g_wingYield, 0, sizeof g_wingYield); memset(g_wingT1, 0, sizeof g_wingT1); g_wingHits = 0;
    g_rs = 0x2545f491u ^ (unsigned)Level() * 977u ^ (unsigned)rec_playerRecord.g_playerCash * 7u;
    if (GetEnvironmentVariableA("RR_SEED", e, sizeof e) > 0) g_rs ^= (unsigned)Num(e) * 2654435761u; else g_rs ^= GetTickCount();
    for (i = 1; i < g_riderCount; i++) {   /* the eight characters: their bikes by name (as arsenal.c finds the bounty's target) */
        int o = RrRiderAt(i), own; const char *nm;
        if (!o || !(own = I32(o, 0x2fc))) continue;
        nm = (const char *)rr_RiderHudObject(own);
        for (c = 1; c <= 8; c++) if (nm && !g_charBike[c] && !strcmp(nm, rr_CharacterNameOf((unsigned char)c))) { g_charBike[c] = o; break; }
        { char m[120]; sprintf(m, "field: slot %d \"%s\" gang %d (%s)", i, nm ? nm : "?", rr_GangOf(i), rr_GangName(rr_GangOf(i))); Log(m); } }   /* (RR_RULESLOG: who rides for whom) */
    RepSetEnv();
    if (BigGame() && GetEnvironmentVariableA("RR_BRIBES", e, sizeof e) > 0) g_arsenal.s.bribes = (unsigned char)Num(e);
    if (BigGame() && rr_Rule(RULE_ASSASSIN) && rr_Rule(RULE_REP)) {   /* (assassins: the worst reputation -60 or less) */
        for (c = 1; c <= 8; c++) if (c != (unsigned char)rec_playerRecord.g_playerCharacter && g_arsenal.s.rep[c - 1] < worst) { worst = g_arsenal.s.rep[c - 1]; g_assChar = c; }
        if (worst <= REP_ASSASSIN) { g_assOn = 1; RrAssassinSetup(g_assChar); sprintf(b, "%s has put a price on your head", rr_CharacterNameOf((unsigned char)g_assChar)); Log(b);
        } }
    if (BigGame() && rr_Rule(RULE_REP) && (g_assOn || rr_Rule(RULE_GRUDGE))) {   /* the gang that hates the player most, once, at the start - no gang's message after it (user 2026-12-24
                                                                     "just put the message once "X Gang is going after you" at the start of the race. dont show it again after that") */
        int w = 0, who = 0;
        for (c = 1; c <= 8; c++) if (c != (unsigned char)rec_playerRecord.g_playerCharacter && g_arsenal.s.rep[c - 1] < w) { w = g_arsenal.s.rep[c - 1]; who = c; }
        if (who && w <= REP_HOSTILE) GangMsg(who); }
    if (rr_TdAssassins() && !g_assOn) {   /* (the Course Editor's "Assassins": sent by the first character who is not the player) */
        for (c = 1; c <= 8 && c == (unsigned char)rec_playerRecord.g_playerCharacter; c++) {}
        g_assChar = c <= 8 ? c : 1; g_assOn = 1; RrAssassinSetup(g_assChar); Log("assassins: the Course Editor's race option"); }
    sprintf(b, "race begin: big game %d, rules %d%d%d%d%d%d%d, worst rep %d (character %d), assassins %d", BigGame(), rr_Rule(0), rr_Rule(1), rr_Rule(2), rr_Rule(3), rr_Rule(4), rr_Rule(5), rr_Rule(6), worst, g_assChar, g_assOn); Log(b);
}

/* police: CopDue (rider.c) - 1 = this rule decides (*due) */
int rr_RulesCopDue(unsigned t, int *due)
{
    static const unsigned iv[5] = { 0x1000, 0xd00, 0xa80, 0x800, 0x600 };
    int lv = rr_PoliceLevel(); unsigned v;
    if (!rr_Rule(RULE_POLICE) && TdPolice() < 0) return 0;
    if (g_immuneUntil && t < g_immuneUntil) { *due = 0; return 1; }   /* (a bribe: none comes) */
    v = iv[lv];
    { int rr_CourseEditRamp(void); int g = rr_CourseEditRamp(); if (g > 100) { unsigned r = 0x1000u * 100u / (unsigned)g; if (r > 0 && r < v) v = r; } }   /* (the City's downtown ramp, as before) */
    *due = (t % v) == 0 || (lv >= 3 && (t % v) == v / 2);
    return 1;
}
/* rider.c: a police rider has just come out */
void rr_RulesCopSpawned(int bike)
{
    static const int pct[5] = { 15, 30, 50, 75, 95 };
    int RrRiderAt(int i); int RrFieldN(void); int RrCopRec(int rec);
    if ((!rr_Rule(RULE_POLICE) && TdPolice() < 0) || !bike) return;
    {   /* (user 2026-12-21 "police should always chase the player if they are the only one they are near": no other rider within 14 pieces of the police rider - the chance is 100 %) */
        int i, others = 0;
        if (g_playerRider) for (i = 1; i < RrFieldN(); i++) { int o = RrRiderAt(i), d; if (!o || o == bike || o == g_playerRider || RrCopRec(I32(o, 0x2fc))) continue;
            d = (I32(o, 0x1c) - I32(bike, 0x1c)) >> 8; if (d < 0) d = -d; if (d <= 14) others++; }
        if (g_playerRider && !others && Gap(bike) >= -14 && Gap(bike) <= 14) { HuntAdd(bike, 1, 0, "the police - the player alone near"); return; } }
    if (Rnd(100) < pct[rr_PoliceLevel()]) HuntAdd(bike, 1, 0, "the police");
}
int rr_RulesPoliceIgnore(void) { return g_immuneUntil && RaceT() < g_immuneUntil; }
/* rider.c, a bust about to happen: 1 = a bribe was used instead */
int rr_RulesBribe(void)
{
    char b[80];
    if (!BigGame() || !rr_Rule(RULE_BRIBE) || !g_arsenal.s.bribes) return 0;
    g_arsenal.s.bribes--; g_unsavedChanges = 1;
    g_immuneUntil = RaceT() + RRA_BRIBE_TICKS;
    sprintf(b, "BRIBE PAID - NO POLICE FOR 2 MINUTES (%d LEFT)", g_arsenal.s.bribes); Msg(b);
    { int i; for (i = 0; i < HUNT_N; i++) if (g_hunt[i].kind == 1) HuntEnd(i); }
    return 1;
}

/* ---- the hunters (ai.c) ---- */
/* the wingmen's formation (user 2026-12-23 "your gang formation should have 1 biker in front of you fighting anyone in range, 2 biker slightly behind you which will engage cops or
   assassins or rivals as soon as they try to start a fight"; until then all rode behind him): wingman 0 WING_LEAD road units ahead of the player in his line, 1 and 2 WING_BACK behind
   him, WING_SIDE units to his left / right.  Each has a foe (g_wingFoe, picked every 5 ticks) or rides in his place; rr_WingLane = where ai.c steers him with no foe,
   WingPace his speed, every tick */
#define WING_LEAD 0x300
#define WING_BACK 165     /* (at the edges of the picture: 190 only just peeked in, 145 a little too near - "slightly back more please but keep them visible", user 2026-12-23; before that: user 2026-12-23 "make the rear wingmen hang back abit and not get in the way", "barely visible behind the player on the edge of the screen"; 72 was in full view, 210 out of it) */
#define WING_SIDE 205     /* (240: out of the picture at WING_BACK 165 with the player mid-road) */
#define WING_REAR 0x2c0   /* (the place right behind him) */
static int WingFront(int k) { return RraPlace(&g_arsenal.s, k) <= RRA_PL_AHEADR; }   /* (a place ahead of the player: he fights anyone in range) */
static int WingBack(void) { static int v = -1; if (v < 0) { char e[8]; v = WING_BACK; if (GetEnvironmentVariableA("RR_WINGBACK", e, sizeof e) > 0) { char *q = e; for (v = 0; *q >= '0' && *q <= '9'; q++) v = v * 10 + *q - '0'; } } return v; }   /* (test switch RR_WINGBACK=<road units>) */
static int WingAhead(int k) { int p = RraPlace(&g_arsenal.s, k); if (WingTest()) return p == RRA_PL_AHEAD ? (WingTest() == 3 ? 0x88 : 0xc0) : WingTest() == 3 ? -WingBack() : 0; return p == RRA_PL_AHEAD ? WING_LEAD : p <= RRA_PL_AHEADR ? 0x200 : p == RRA_PL_BACK ? -WING_REAR : -WingBack(); }
/* the taunt (user 2026-12-23 "the wing men are there to taunt enemies off you ... if they go down then the rival/assassin/cop would go back to you"): the wingman, up and within 3 pieces,
   whose foe rider o is - o fights him, not the player, and keeps pace with him (rr_HuntRival, rr_HuntSpeed, AssPace).  None left: o is after the player again */
static int WingTaunter(int o)
{   int k, d, bd = 0x300, best = 0; if (!o) return 0;
    for (k = 0; k < 3; k++) { int b = rr_wingBike[k]; if (!b || g_wingFoe[k] != o || I32(b, 0x2f4) != 0 || !I32(b, 0x2fc)) continue; d = I32(o, 0x1c) - I32(b, 0x1c); if (d < 0) d = -d; if (d >= 0x300) continue;
        { int fp = I32(o, 0x2fc) ? I32(I32(o, 0x2fc), 0x1d8) : 0; if (fp && I32(fp, 0x168) == b) return b; }   /* (the one he already fights) */
        if (d < bd) { bd = d; best = b; } }
    return best; }
static int WingNo(int b) { int k; if (b) for (k = 0; k < 3; k++) if (rr_wingBike[k] == b) return k; return -1; }
/* giving way (user 2026-12-24 "when the player pushes into them the wingmen back off or move out of the way immediately. best ... by going slower"): the player's bike touches a wingman's
   (collision.c) - he drops his fight and brakes at once till he is WING_CLEAR behind, and stays behind for WING_YIELD ticks after the last touch.  One right in front of the player first
   goes on at the player's speed and swings aside: braking there would block him the more */
#define WING_YIELD 90
#define WING_CLEAR 0x180
#define WING_BRAKE 4000
static int WingYields(int k) { return k >= 0 && g_wingYield[k] != 0; }
int rr_WingTouch(int a, int b)   /* 1 = through him: no contact */
{   int k, w = b == g_playerRider ? a : b, side, sec; if ((a != g_playerRider && b != g_playerRider) || (k = WingNo(w)) < 0 || !PlayerUp() || I32(w, 0x2f4) != 0) return 0;
    if (WingTest()) { char m[96]; sprintf(m, "wingtouch %d t=%u: %d ahead, side %d", k, RaceT(), I32(w, 0x1c) - I32(g_playerRider, 0x1c), (I32(w, 0x28) - I32(g_playerRider, 0x28)) >> 8); Log(m); if (WingTest() == 2) return 0; }
    { unsigned t = RaceT() + 1; if (!g_wingT1[k] || t - g_wingT1[k] >= 6) g_wingT0[k] = t; g_wingT1[k] = t; }
    if (!g_wingYield[k]) { side = (I32(w, 0x28) - I32(g_playerRider, 0x28)) >> 8; g_wingSideY[k] = side >= 0 ? 1 : -1; sec = I32(w, 0x2c);
        if (side > -40 && side < 40 && (unsigned)sec >= 0x10000u) g_wingSideY[k] = I32(sec, 0xe4) - (I32(g_playerRider, 0x28) >> 8) > (I32(g_playerRider, 0x28) >> 8) - I32(sec, 0xe0) ? 1 : -1;   /* (in line: to the side with the room) */
        Log("a wingman gives way to the player"); }
    g_wingYield[k] = RaceT() + 1 + WING_YIELD; g_wingFoe[k] = 0; return WingThrough(k); }
int rr_WingLane(int r, int *lat)   /* ai.c AiLookaheadGoal: wingman r's lateral goal (1/256 units) on the road he is on; 0 = no wingman */
{
    int k = WingNo(r), x, d, sec, lo, hi;
    if (k < 0 || !g_playerRider || !PlayerUp()) return 0;
    x = I32(g_playerRider, 0x28) >> 8; d = I32(r, 0x1c) - I32(g_playerRider, 0x1c);
    { int p = RraPlace(&g_arsenal.s, k);
        if (WingYields(k)) { int s = (I32(r, 0x28) >> 8) - x; x = d > 0x40 && s > -70 && s < 70 ? x + g_wingSideY[k] * WING_SIDE : I32(r, 0x28) >> 8; }   /* (aside only from in front of him; else he keeps his line and brakes: pushed at the kerb he swung off the road) */
        else if (p == RRA_PL_AHEADL || p == RRA_PL_BACKL) x -= WING_SIDE; else if (p == RRA_PL_AHEADR || p == RRA_PL_BACKR) x += WING_SIDE;
        else if (p == RRA_PL_AHEAD ? d < 0x180 : d > -0x100) x += I32(r, 0x28) >> 8 < x ? -WING_SIDE : WING_SIDE; }   /* (his place is in the player's line and he is still beside him: past him with room, not through him) */
    if ((unsigned)(sec = I32(r, 0x2c)) < 0x10000u) return 0;
    lo = I32(sec, 0xe0) + 50; hi = I32(sec, 0xe4) - 50; if (hi < lo) return 0;
    if (x < lo) x = lo; if (x > hi) x = hi;
    *lat = x << 8; return 1;
}
/* is rider o starting a fight with the player: the police after him, an assassin, a grudge, whoever hit him in the last 15 seconds, or a rider alongside whose rival he is */
static int WingThreat(int o)
{
    int h = Hunt(o), pl, d = Gap(o) < 0 ? -Gap(o) : Gap(o);
    if (RrAssassinBike(o)) return 1;
    if (RrCopBike(o) && rr_RulesPoliceIgnore()) return 0;
    if (h >= 0) return 1;
    if (o == g_atkBike && g_atkT && RaceT() + 1 - g_atkT < 450) return 1;
    pl = I32(I32(o, 0x2fc), 0x1d8);
    return pl && d <= 4 && (I32(pl, 0x168) == g_playerRider || RrWingBike(I32(pl, 0x168))) && I32(pl, 0x174) == 3;   /* (one drawn onto a wingman still counts: else he was let go the moment he turned) */
}
static int WingPick(int k)
{
    int w = rr_wingBike[k], best = 0, bs = 1 << 30, i, n = RrFieldN(), dp, dw, s, thr;
    if (!w || I32(w, 0x2f4) != 0 || !PlayerUp()) return 0;
    for (i = 1; i < n + 2; i++) {
        int o = i < n ? RrRiderAt(i) : rr_assBike[i - n];
        if (!o || o == g_playerRider || RrWingBike(o) || !I32(o, 0x2fc) || I32(o, 0x2f4) != 0 || I32(o, 0x2c) == 0) continue;
        dp = Gap(o); if (dp < 0) dp = -dp; dw = (I32(w, 0x1c) - I32(o, 0x1c)) >> 8; if (dw < 0) dw = -dw;
        thr = WingThreat(o);
        if (dp > (thr ? 14 : 9) || dw > (thr ? 18 : 6)) continue;   /* (not led away from the player) */
        if (!thr && (!WingFront(k) || RrCopBike(o))) continue;                  /* (the two behind: only who starts it; nobody picks a fight with the police) */
        s = dw * 4 - (thr ? 12 : 0) - (o == g_wingFoe[k] ? 8 : 0);
        { int q; for (q = 0; q < 3; q++) if (q != k && g_wingFoe[q] == o) s += 24; }   /* (one each, while there are enough) */
        if (s < bs) { bs = s; best = o; } }
    return best;
}
static void WingTick(int k, unsigned t)
{
    int b = rr_wingBike[k], pl, foe, d, base, want, v, lim;
    if (!b || !I32(b, 0x2fc)) { g_wingFoe[k] = 0; return; }
    if (!PlayerUp() || I32(b, 0x2f4) != 0) { g_wingFoe[k] = 0; return; }
    pl = I32(I32(b, 0x2fc), 0x1d8);
    if (g_wingYield[k] && t + 1 >= g_wingYield[k]) g_wingYield[k] = 0;
    if (!WingYields(k) && (t % 5 == (unsigned)k || (g_wingFoe[k] && I32(g_wingFoe[k], 0x2f4) != 0))) { foe = WingPick(k);
        if (foe != g_wingFoe[k]) { char m[112]; sprintf(m, "wingman %d: %s%s (gap to the player %d)", k, !foe ? "back to his place" : RrAssassinBike(foe) ? "goes for an assassin" : RrCopBike(foe) ? "goes for a cop" : "goes for a rival",
            foe && !WingThreat(foe) ? " in range" : "", foe ? Gap(foe) : Gap(b)); Log(m); g_wingFoe[k] = foe; } }
    foe = g_wingFoe[k];
    if (pl) { I32(pl, 0x168) = foe; I32(pl, 0x174) = foe ? 3 : 0; }
    if (foe) {   /* level with him, but not led away from the player: one still closing in from behind is met beside the player - at the foe's own speed a wingman raced off ahead */
        int tp = I32(foe, 0x1c), p = I32(g_playerRider, 0x1c), lo = p - 0x280, hi = p + (WingFront(k) ? 0x900 : 0x280);
        if (tp < lo) tp = lo; if (tp > hi) tp = hi;
        d = tp - I32(b, 0x1c); lim = I32(foe, 0x1c) - I32(b, 0x1c); base = lim > -0x180 && lim < 0x180 && !WingThreat(foe) ? I32(foe, 0xec) : I32(g_playerRider, 0xec);   /* (a threat comes to him: the taunt) */
        if (WingTaunter(foe) == b) { int fp = I32(I32(foe, 0x2fc), 0x1d8);
            if (fp) { if (I32(fp, 0x168) != b) { char m[80]; sprintf(m, "taunt: wingman %d draws %s to him", k, RrAssassinBike(foe) ? "an assassin" : RrCopBike(foe) ? "a cop" : "a rival"); Log(m); }
                I32(fp, 0x168) = b; I32(fp, 0x174) = 3; } } }
    else { int pp = RraPlace(&g_arsenal.s, k), side = (I32(b, 0x28) - I32(g_playerRider, 0x28)) >> 8;
        d = I32(g_playerRider, 0x1c) + WingAhead(k) - I32(b, 0x1c);
        if (!WingTest() && (pp == RRA_PL_BACKL || pp == RRA_PL_BACKR) && side > -145 && side < 145) d -= 0x140;   /* (no room beside the player, he rides by the kerb: further back, out of the picture, not in the middle of it) */
        base = I32(g_playerRider, 0xec); }
    want = d > 0 ? d * 4 : d * 5; lim = d > 0x800 ? 5000 : 2500; if (want > lim) want = lim; if (want < -2500) want = -2500;
    want += base; if (want < 0) want = 0;
    if (WingYields(k)) { int al = I32(b, 0x1c) - I32(g_playerRider, 0x1c), sd = (I32(b, 0x28) - I32(g_playerRider, 0x28)) >> 8, pv = I32(g_playerRider, 0xec);
        if (al > 0x40 && sd > -70 && sd < 70 && !WingThrough(k)) want = pv + 600;   /* (in his way: on, and aside) */
        else if (al > -WING_CLEAR) { want = pv - WING_BRAKE; if (want < 0) want = 0; if (I32(b, 0xec) > want) I32(b, 0xec) = want; }   /* (the brake: at once) */
        else if (want > pv) want = pv; }
    v = I32(b, 0xec); if (v < want) { v += 450; if (v > want) v = want; } else { v -= 600; if (v < want) v = want; }
    I32(b, 0xec) = v;
    if (foe) { void rr_WingAttack(int k, int b, int foe); rr_WingAttack(k, b, foe); }
    if (t % 30 == 0) { char m[128]; sprintf(m, "wingplace %d: %d units ahead, lat %d, speed %d (player %d), foe %d state %d", k, I32(b, 0x1c) - I32(g_playerRider, 0x1c), (I32(b, 0x28) - I32(g_playerRider, 0x28)) >> 8,
        v, I32(g_playerRider, 0xec), foe != 0, pl ? I32(pl, 0x160) : -1); Log(m);
        if (!k) { int q; for (q = 0; q < 2; q++) { int c = q ? rr_cop2 : g_copRider, cp; if (!c || !I32(c, 0x2fc)) continue; cp = I32(I32(c, 0x2fc), 0x1d8);
            sprintf(m, "cop %d: gap %d, hunt %d, down %d, threat %d, after %s", q, Gap(c), rr_HuntKind(c), I32(c, 0x2f4), WingThreat(c), !cp || !I32(cp, 0x168) ? "nobody" : I32(cp, 0x168) == g_playerRider ? "the player" : RrWingBike(I32(cp, 0x168)) ? "a wingman" : "a rider"); Log(m); } } }
}
/* the hunters' edge; a wingman closes in only while well behind (WingTick has his speed) */
int rr_HuntEdgePct(int r)   /* -1 = not hunting: the usual edge */
{
    int i = Hunt(r), gap;
    if (RrWingBike(r)) return g_playerRider && PlayerUp() ? (Gap(r) > 5 ? 60 : 0) : -1;
    if (i < 0 || !g_playerRider || !PlayerUp()) return -1;
    if (g_hunt[i].kind == 1 && rr_RulesPoliceIgnore()) return -1;
    gap = Gap(r);
    if (gap <= 1) return 0;
    return 40 + (gap > 22 ? 22 : gap) * 5;   /* (+45 % a piece back .. +150 % at 22) */
}
void rr_HuntRival(int r, int *rival, int *sel)
{
    int i = Hunt(r), gap;
    if (RrWingBike(r)) { int k = WingNo(r); *rival = k >= 0 ? g_wingFoe[k] : 0; *sel = *rival ? 3 : 0; return; }   /* (WingPick: never the player) */
    { int w = WingTaunter(r); if (w) { *rival = w; *sel = 3; return; } }
    if (i < 0 || !g_playerRider || !PlayerUp() || I32(g_playerRider, 0xe4) == 0) return;
    if (g_hunt[i].kind == 1 && rr_RulesPoliceIgnore()) { if (*rival == g_playerRider) { *rival = 0; *sel = 0; } return; }
    gap = Gap(r); if (gap < 0) gap = -gap;
    if (gap <= 16) { *rival = g_playerRider; *sel = 3; }
}
void rr_HuntSpeed(int r, int ai)
{
    int i = Hunt(r), gap, pv, v;
    (void)ai;
    if (RrWingBike(r)) return;   /* (WingTick) */
    if (i < 0 || !g_playerRider || !PlayerUp() || I32(r, 0x2f4) != 0) return;
    if (g_hunt[i].kind == 1 && rr_RulesPoliceIgnore()) return;
    if (g_hunt[i].kind == 3) { int AssPace(int b); if ((v = AssPace(r)) >= 0) { I32(r, 0xec) = v; return; } }   /* (an assassin near: below) */
    if (WingTaunter(r)) { int AssPace(int b); if ((v = AssPace(r)) >= 0) { I32(r, 0xec) = v; return; } }   /* (a wingman has him: he keeps pace with the wingman) */
    gap = Gap(r); pv = I32(g_playerRider, 0xec); v = I32(r, 0xec);
    if (gap > 2) { int want = pv + 2500; if (v < want) { v += 450; if (v > want) v = want; } }   /* (closing in from behind) */
    else if (gap >= -1) v = pv + (gap > 0 ? 250 : 0);                                         /* (alongside: the player's speed - "matching their speed") */
    else { int want = pv - 1500; if (want < 0) want = 0; if (v > want) { v -= 450; if (v < want) v = want; } }   /* (ahead: dropping back to him) */
    I32(r, 0xec) = v;
}

/* an assassin's speed within 2 pieces of the player (-1 = not pacing: further back he closes in with rr_HuntEdgePct's edge).  The original's side by side
   (AiChooseBehaviour: the rival picked with selection 3 -> state 3 AiAttackTick / state 4 AiCatchUpSteer - SteerApproachClamp steers him to a lane beside the
   rival and brings his speed to the rival's) works on the rival's speed alone, and the cap it had here (the player's speed anywhere in the last piece) left him
   up to a piece behind for good - user 2026-12-20 "always behind the player not matching speed".  Now his speed is the player's plus a pull on the road gap
   itself (road units, 256 a piece): 5 speed a unit behind, 6 a unit ahead, at most +-1500 - he settles level with the player (|gap| < 0x40: RidersAlongside's
   reach) wherever the player's speed goes; AiCatchUpSteer keeps the lane beside him */
int AssPace(int b)
{
    int d, pv, want, p = WingTaunter(b);
    if (!g_playerRider || I32(b, 0x2f4) != 0) return -1;
    if (!p) p = g_playerRider;   /* (else the wingman who has him) */
    d = I32(p, 0x1c) - I32(b, 0x1c); pv = I32(p, 0xec);
    { static int ah = -1; if (ah < 0) { ah = EnvDigit("RR_DUEL_AHEAD") * 100; if (ah < 0) ah = 0; } if (ah && rr_Duel()) d += ah; }   /* (test switch RR_DUEL_AHEAD=<1..9, hundreds of units, 256 a road piece>: the duel's rival holds that far ahead of the player - the update videos' ranged weapons) */
    if (d > 0x200) return -1;
    want = d > 0 ? d * 5 : d * 6; if (want > 1500) want = 1500; if (want < -1500) want = -1500;
    want += pv;
    return want < 0 ? 0 : want;
}
/* an assassin further back than AssPace's two pieces: his chase, every tick (user 2026-12-25 "i noticed one assassin coudlnt keep up").  It was rr_HuntSpeed's, which runs only with the AI's
   speed control (every ~2 s): between two of them the throttle let him slip back, for good behind a fast bike.  Now the rider he is after's speed and 1500, more the further back, up to 4500 */
static int AssChase(int b)   /* -1 = not chasing */
{
    int rr_ArsenalStaggered(int o); int d, v, want, p = WingTaunter(b);
    if (!g_playerRider || I32(b, 0x2f4) != 0 || rr_ArsenalStaggered(b)) return -1;
    if (!p) p = g_playerRider;
    d = I32(p, 0x1c) - I32(b, 0x1c); if (d <= 0x200) return -1;
    want = 1500 + (d - 0x200); if (want > 4500) want = 4500; want += I32(p, 0xec);
    v = I32(b, 0xec); if (v < want) { v += 300; if (v > want) v = want; }
    return v;
}
/* ... and one the player lost by coming off his bike: the assassins rode on while he was down, up to 70 pieces ahead, and were dropped.  Well ahead of him one slows - to a crawl while he is
   down, else the more the further ahead - till he is with him again */
static int AssWait(int b)   /* -1 = not waiting */
{
    int rr_ArsenalStaggered(int o); int d, v, want;
    if (!g_playerRider || I32(b, 0x2f4) != 0 || WingTaunter(b) || rr_ArsenalStaggered(b)) return -1;
    d = I32(b, 0x1c) - I32(g_playerRider, 0x1c); if (d <= 0x400) return -1;
    if (!PlayerUp()) want = 1000; else { want = 1500 + (d - 0x400) * 2; if (want > 5000) want = 5000; want = I32(g_playerRider, 0xec) - want; if (want < 1000) want = 1000; }
    v = I32(b, 0xec); if (v > want) { v -= 300; if (v < want) v = want; }
    return v;
}
/* is hunter o fighting a wingman (the scanner's indicator: user 2026-12-25 "show if the assassin is in combat with the wingman on the indicator"): one has drawn him, and they are close */
int rr_FightsWingman(int o)
{   int b = o && I32(o, 0x2f4) == 0 ? WingTaunter(o) : 0, d; if (!b) return 0;
    d = I32(o, 0x1c) - I32(b, 0x1c); return d > -0x200 && d < 0x200; }
/* the race's pace (user 2027-01-01 "i want to make it so that the ai always outpaces you until 60% of the course otherwise the race gets boring" / "you should be able to reach one by one
   atleast, just not all should be outpaced"): until LEAD_PCT of the course the leader cannot be caught, and the riders between keep their distance, so they are passed one by one
   ("its ok to pass 50% of the bikes before the 40% mark but space the other ones out"):
     the back half            may be passed from the start; the front half is held ahead till LEAD_HALF of the course, then let go in turn from its back, the leader last, at LEAD_PCT
     the next rider ahead     if not of those held, rides as he always did: he can be reached, fought, passed
     the LEAD_HELD after him  each LEAD_GAP pieces further on at least: nearer, he goes faster than the player whatever the player's bike
     the leader               LEAD_FIRST pieces ahead at least, even when he is the only one left ahead; off his bike, the next one standing is the leader - from behind if need be
   A held rider knocked off, or got past all the same, is beaten: only the leader comes back up.  Only ever faster, never slowed: a rider further on than that is left alone.  Nothing while the player is down.  Past LEAD_PCT the riders race as before.
   Test switch RR_LEADPCT=<0..100> (0 = off, as before) */
#define LEAD_PCT 60
#define LEAD_HALF 40
#define LEAD_GAP 5
#define LEAD_HELD 8
#define LEAD_FIRST 10
static void LeadTick(unsigned t)
{   static int pct = -1; int i, j, n = 0, o[RR_SLOTS_MAX], gone, togo, prog, ahead = 0, all = 0, held, half;
    if (pct < 0) { char e[8]; pct = LEAD_PCT; if (GetEnvironmentVariableA("RR_LEADPCT", e, sizeof e) > 0) { pct = 0; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) pct = pct * 10 + (e[i] - '0'); } }
    if (t < 90 || rr_Duel() || !g_playerRider || !I32(g_playerRider, 0x2fc) || rec_sndPlayerEngine.g_raceState != 1) return;
    gone = I32(g_playerRider, 0x1c) >> 8; togo = I32(I32(g_playerRider, 0x2fc), 0x1f8) >> 8; if (gone < 0 || togo <= 0 || togo > 0x400000) return;
    prog = gone * 100 / (gone + togo);
    for (i = 1; i < RrFieldN(); i++) { int b = RrRiderAt(i);   /* (the racers on their bikes, the furthest on first) */
        if (!b || b == g_playerRider || RrCopBike(b) || RrAssassinBike(b) || RrWingBike(b) || !I32(b, 0x2fc)) continue;
        all++;
        if (I32(b, 0x2f4) != 0 || I32(b, 0x324) == -1 || (*(unsigned char *)(b + 0xc0) & 0x10)) continue;
        for (j = n++; j > 0 && I32(o[j - 1], 0x1c) < I32(b, 0x1c); j--) o[j] = o[j - 1];
        o[j] = b; if (Gap(b) < 0) ahead++; }
    half = pct * LEAD_HALF / LEAD_PCT; held = (all + 1) / 2;   /* (how many from the front are held now: half the field, from LEAD_HALF on fewer and fewer, one to the end) */
    if (prog >= half) held = pct > half && prog < pct ? 1 + (held - 1) * (pct - prog) / (pct - half) : 0;
    if (t % 300 < 2) { static unsigned last; if (t / 300 != last) { char m[120]; last = t / 300; sprintf(m, "lead: t=%u, %d%% of the course, %d of %d riders ahead (%d held), the next %d pieces on, the leader %d", t, prog, ahead, all, held, ahead ? -Gap(o[ahead - 1]) : 0, n ? -Gap(o[0]) : 0); Log(m); } }
    if (!n || prog >= pct || !PlayerUp()) return;
    for (i = 0; i < n; i++) { int b = o[i], k = ahead - 1 - i, want, d, v;   /* (k: how many are between the player and him) */
        if (i && (k < (i < held ? 0 : 1) || k > LEAD_HELD)) continue;
        want = (k > LEAD_HELD + 1 ? LEAD_HELD + 1 : k) * LEAD_GAP;   /* (the leader of a big field no further on than that: he was sent 130 pieces off at level 5) */ if (i < held && want < LEAD_GAP) want = LEAD_GAP; if (!i && want < LEAD_FIRST) want = LEAD_FIRST;
        d = want * 256 - (I32(b, 0x1c) - I32(g_playerRider, 0x1c)); if (d <= 0) continue;
        d = d * 2; if (d > 4500) d = 4500;
        v = I32(b, 0xec); want = I32(g_playerRider, 0xec) + d; if (v < want) { v += 450; if (v > want) v = want; I32(b, 0xec) = v; } } }
/* every race frame of the player (arsenal.c rr_ArsenalPlayerTick) */
void rr_RulesTick(void)
{
    unsigned t = RaceT(); int i, c;
    if (!g_playerRider) return;
    {   /* test switch RR_KOTEST=1: knockoffs by the player without a fight - at 10, 12 and 14 s a rider of the first gang found, at 16 s one of another gang (the race end
           must take one point off the first gang only) */
        static int bt = -1; int rr_ArsenalAiDefend(int a, int b, int kick); int rr_RulesRetaliating(int bike);   /* (test switch RR_AIBLOCKTEST=1: from 10 s, a blow of the player's every second on the nearest
                                                                                 rider - through the opponents' block, arsenal.c rr_ArsenalAiDefend - logged, with any retaliation) */
        if (bt < 0) { char e[4]; bt = GetEnvironmentVariableA("RR_AIBLOCKTEST", e, sizeof e) > 0 && e[0] == '1'; }
        {   static unsigned lb; if (t / 100 == lb) bt &= 1; else { lb = t / 100; bt |= 2; } }   /* (once in each 100 ticks: the race time steps by more than 1, t % 30 == 0 never came) */
        if (bt && t >= 300) { int best = 0, bg = 1 << 30, v; int AssPace(int b);   /* (and the nearest rider held level with the player, as the duel's - the AI drive outruns the field, nobody stayed beside it to be hit; no hunt given: that is what is measured) */
            for (i = 1; i < RrFieldN(); i++) { int b = RrRiderAt(i), g; if (!b || b == g_playerRider || RrCopBike(b) || RrAssassinBike(b) || RrWingBike(b) || I32(b, 0x2f4) != 0) continue; g = I32(b, 0x1c) - I32(g_playerRider, 0x1c); if (g < 0) g = -g; if (g < bg) { bg = g; best = b; } }
            if (best && bg < 0x200 && (v = AssPace(best)) >= 0) I32(best, 0xec) = v; }
        if (bt == 3 && t >= 300 && (bt = 1)) { int best = 0, bg = 1 << 30; char m[96];
            for (i = 1; i < RrFieldN(); i++) { int b = RrRiderAt(i), g; if (!b || b == g_playerRider || RrCopBike(b) || RrAssassinBike(b)) continue; g = I32(b, 0x1c) - I32(g_playerRider, 0x1c); if (g < 0) g = -g; if (abs((I32(b, 0x28) - I32(g_playerRider, 0x28)) >> 8) >= 320 || I32(b, 0x2f4) != 0) continue; if (g < bg) { bg = g; best = b; } }
            if (best && bg < 0x100) {   /* (only a rider beside the player, within a piece and 320 across: a blow he could really land) */ int r = rr_ArsenalAiDefend(g_playerRider, best, 0); sprintf(m, "RR_AIBLOCKTEST: blow on rider %08x (gap %d): %s%s", best, bg, r ? "blocked" : "lands", rr_RulesRetaliating(best) ? ", he is after the player" : ""); Log(m); } }
    }
    {   static unsigned lt; unsigned q = t / 50; char m[80]; if (q != lt && t <= 300) { sprintf(m, "start: t=%u, speed %d, %d along", t, I32(g_playerRider, 0xec), I32(g_playerRider, 0x1c)); Log(m); } lt = q; }   /* (RR_RULESLOG: the first seconds - what a perfect start gains) */
    {   static int kt = -1; static int g1; void rr_RulesDown(int r);
        if (kt < 0) { char e[4]; kt = GetEnvironmentVariableA("RR_KOTEST", e, sizeof e) > 0 && e[0] == '1'; }
        if (kt && (t == 300 || t == 360 || t == 420 || t == 480)) {
            for (i = 1; i < RrFieldN(); i++) { int b = RrRiderAt(i), L = GangOfBike(b), k; char m[80];
                if (!b || !L || CharOf(b) || (t < 480 ? (g1 && L != g1) : L == g1)) continue;
                if (t == 300) g1 = L;
                for (k = 0; k < 64 && g_lastHitBike[k] && g_lastHitBike[k] != b; k++) {}
                if (k == 64) k = 0;
                g_lastHitBike[k] = b; g_lastHit[k] = t + 1; rr_RulesDown(b);
                sprintf(m, "RR_KOTEST: a rider of %s's gang knocked off (annoyed now %d)", rr_CharacterNameOf((unsigned char)L), g_annoy[L]); Log(m); break; } } }
    for (i = 0; i < HUNT_N; i++) {   /* (hunts that are over: time up, the police rider gone, an assassin gone) */
        int b = g_hunt[i].bike; if (!b) continue;
        if ((g_hunt[i].until && t >= g_hunt[i].until) || (g_hunt[i].kind == 1 && b != g_copRider && b != rr_cop2) || (g_hunt[i].kind == 3 && !RrAssassinBike(b))) HuntEnd(i); }
    if (BigGame() && rr_Rule(RULE_GRUDGE) && rr_Rule(RULE_REP)  && t / 300 != g_grudgeBeat && PlayerUp() && (g_grudgeBeat = t / 300, 1)) {   /* grudge riders: every 10 s (once in each 300 ticks: the race time can step more than 1) */
        for (c = 1; c <= 8; c++) { int b = g_charBike[c], rep = g_arsenal.s.rep[c - 1] * 10, gap, pct;   /* (rep * 10: the chances as on the old -100 .. +100 scale) */
            if (!b || rep > REP_HOSTILE * 10 || Hunt(b) >= 0 || I32(b, 0x2f4) != 0) continue;
            gap = Gap(b); if (gap > 60 || gap < -40) continue;
            pct = gap > 0 ? 20 + (-rep - 25) / 2 : 8 + (-rep - 25) / 4;
            if (Rnd(100) < pct) HuntAdd(b, 2, t + 1800, gap > 0 ? "a grudge, from behind" : "a grudge, waiting ahead"); }   /* (told nothing on the course: user 2026-12-24 "forget the mid game messages they are too distracting") */
        {   /* the gangs (user 2026-12-20: "if their leaders are unhappy with you everyone would act more aggressive to you"): the members of a gang whose leader dislikes the
               player are out for him too - a lower chance each than the leader's, the same hunt */
            for (i = 1; i < RrFieldN(); i++) { int b = RrRiderAt(i), L, rep, gap, pct;
                if (i <= 8 || !b || (L = GangOfBike(b)) == 0) continue;
                rep = g_arsenal.s.rep[L - 1] * 10;
                if (rep > REP_HOSTILE * 10 || Hunt(b) >= 0 || I32(b, 0x2f4) != 0) continue;
                gap = Gap(b); if (gap > 60 || gap < -40) continue;
                pct = gap > 0 ? 8 + (-rep - 25) / 4 : 3 + (-rep - 25) / 8;
                if (Rnd(100) < pct) { HuntAdd(b, 2, t + 1800, gap > 0 ? "a gang member, from behind" : "a gang member, waiting ahead");
                } } } }
    if (g_assPair) {   /* the pair out now: have they reached the player?  Both gone: the next one after a rest - a pair he never met is not counted and comes again soon */
        for (i = 0; i < 2; i++) { int b = rr_assBike[i]; if (b && Gap(b) <= 2 && Gap(b) >= -2) g_assMet = 1; }
        if (!rr_assBike[0] && !rr_assBike[1]) { char m[80]; g_assPair = 0; if (g_assMet) g_assVisits++; else g_assNextDist = 0x7fffffff; g_assWait = t + (g_assMet ? ASS_REST : 900);
            sprintf(m, "assassins gone, %s: %d visits of %d", g_assMet ? "met" : "never met", g_assVisits, Level() + 1); Log(m); } }
    if (g_assOn && (rr_Rule(RULE_ASSASSIN) || rr_TdAssassins()) && PlayerUp() && !rr_assBike[0] && !rr_assBike[1]) {   /* assassins: a pair, at most level visits (user 2026-12-24
                                                                     "maybe 5 times on a level 5 race at most, and 4 times on a level 4 race at most") */
        int most = Level() + 1, step, dist = I32(I32(g_playerRider, 0x2fc), 0x1f8), now; char e[4] = "1";
        now = GetEnvironmentVariableA("RR_ASSNOW", e, sizeof e) > 0 || (rr_TdAssassins() && EnvDigit("RR_TD_ASSASSINS") != 2);   /* (test switch: a pair 10 s in - the Course Editor's option too; RR_TD_ASSASSINS=2: as in the Big Game, the visits by level) */
        if (!g_assNextDist) { g_assNextDist = dist - 85600 * 3 / 4; g_assStep = (dist - 85600 * 5 / 4) / most; if (g_assStep < 85600 / 2) g_assStep = 85600 / 2; }   /* (the first pair three quarters of a mile in, the
                                                                     rest spread over what is left.  Until 2026-12-24 only while the player led, from a mile and a half in: "i didnt actually end up seeing the assassins at any point") */
        step = g_assStep;
        if (rr_Duel() ? t > 300 && !g_dDone && (!g_dDrop || t >= g_dDrop + 60) : now ? t > 300 && g_assNextDist > 0 : g_assVisits < most && t >= g_assWait && dist <= g_assNextDist && dist > 85600 / 2 && t > 300) {
            int ahead = (now && e[0] == '2') || rr_Duel();   /* (RR_ASSNOW=2: the pair just ahead of the player, in view - for screenshots; a duel too) */
            int a = rr_AssassinSpawn(0, ahead ? 0x100 : -0x1400, 16384), b = rr_Duel() || EnvDigit("RR_ASSN") == 1 ? 0 : rr_AssassinSpawn(1, ahead ? 0x200 : -0x1800, 36864);   /* (lanes as the extra riders' - rider_slots.c RrSlotStart;
                                                                    a duel: one) */
            if (rr_Duel() && a) { char m[64]; if (!g_dT0) g_dT0 = t; g_dSpawns++; sprintf(m, "duel t=%u: an assassin rides", t - g_dT0); DuelLog(m); }
            if (a) HuntAdd(a, 3, 0, "an assassin"); if (b) HuntAdd(b, 3, 0, "an assassin");
            if (a || b) { g_assPair = 1; g_assMet = 0; Log("assassins ride"); }
            g_assNextDist = dist - step * (85 + Rnd(21)) / 100; } }
    if (BigGame() && PlayerUp()) {   /* the wingmen: the ones hired ride from a few seconds in; one knocked off, or left behind, comes back after a spell */
        static const int lane[3] = { 16384, 36864, 24576 }; int n = g_arsenal.s.wingmen > 3 ? 3 : g_arsenal.s.wingmen;
        for (i = 0; i < 3; i++) { int b = rr_wingBike[i];
            if (i >= n) { if (b) rr_WingDrop(i); continue; }
            if (b && g_wingDropAt[i] && t >= g_wingDropAt[i]) { g_wingDropAt[i] = 0; rr_WingDrop(i); g_wingSpawnAt[i] = t + 450; Log("a wingman knocked off: back in 15 s"); }
            else if (b && (Gap(b) > 80 || Gap(b) < -30)) { rr_WingDrop(i); g_wingSpawnAt[i] = t + 150; Log("a wingman out of reach: dropped"); }
            else if (!b && t > 90 && t >= g_wingSpawnAt[i]) { if (rr_WingSpawn(i, -0x1000 - i * 0x400, lane[i])) { g_wingDropAt[i] = 0; Log("a wingman rides"); } else g_wingSpawnAt[i] = t + 150; }
            WingTick(i, t); }
        if (WingTest() == 3) { int q = rr_wingBike[0], d = q ? I32(q, 0x1c) - I32(g_playerRider, 0x1c) : 0; if (t > 400 && t % 300 < 150 && q && d > 0x40 && d < 0x400) { I32(g_playerRider, 0xec) += 250; I32(g_playerRider, 0x28) += (I32(q, 0x28) - I32(g_playerRider, 0x28)) / 4; } }   /* (RR_WINGPUSH=3: into the back of the one in front) */
        else if (WingTest() && t > 400) { int bb = 0, bd = 0x7fffffff, q; for (i = 0; i < 3; i++) if ((q = rr_wingBike[i]) != 0 && I32(q, 0x2f4) == 0) { int d = I32(q, 0x1c) - I32(g_playerRider, 0x1c); if (d < 0) d = -d; d += abs(I32(q, 0x28) - I32(g_playerRider, 0x28)) >> 8; if (d < bd) { bd = d; bb = q; } }
            if (bb && bd < 0x300 && t % 300 < 150) I32(g_playerRider, 0x28) += I32(bb, 0x28) > I32(g_playerRider, 0x28) ? 0x500 : -0x500; } }
    {   /* a rider hitting back (a retaliation or a grudge: hunt kind 2) gets level with the player as an assassin does, every tick - rr_HuntSpeed's "the player's speed once alongside" left him up to a
           piece behind, out of reach: measured 2026-12-30 at level 1, hunted 69 of 83 seconds, not one swing.  RR_OLDRETAL=1 as before */
        static int orp = -1; if (orp < 0) { char e[4]; orp = GetEnvironmentVariableA("RR_OLDRETAL", e, sizeof e) > 0; }
        if (!orp && PlayerUp()) for (i = 0; i < HUNT_N; i++) { int b = g_hunt[i].bike, v;
            if (!b || g_hunt[i].kind != 2 || b == g_dOpp || RrWingBike(b) || I32(b, 0x2f4) != 0 || I32(g_playerRider, 0x1c) - I32(b, 0x1c) < -0x100 || I32(g_playerRider, 0x1c) - I32(b, 0x1c) > 0x100) continue;   /* (only within a piece of him: locked in combat, no chase) */
            if ((v = AssPace(b)) >= 0) I32(b, 0xec) = v;
            { void rr_RetalAttack(int b); rr_RetalAttack(b); } } }   /* (ai.c: and he swings - the floor) */
    if (PlayerUp()) for (i = 0; i < 2; i++) { int b = rr_assBike[i], want = b ? AssPace(b) : -1;   /* the assassins' pace, every tick: rr_HuntSpeed runs only with the AI's speed control
                                                                     (every ~2 s) and the throttle took them straight past the player - found 2026-12-20, they rode off ahead at 9000 against 7000 */
        if (b) { int c = AssChase(b); if (c < 0) c = AssWait(b); if (c >= 0) want = c; }
        if (want >= 0) I32(b, 0xec) = want;
        if (b && t % 30 == 0) { char m[128]; int pl = I32(I32(b, 0x2fc), 0x1d8);   /* (RR_RULESLOG: each assassin once a second - his road gap, lateral gap, speeds, AI state) */
            sprintf(m, "assassin %d: %d units behind, lat %d, speed %d (player %d), state %d rival %d wingfight %d", i, I32(g_playerRider, 0x1c) - I32(b, 0x1c), (I32(b, 0x28) - I32(g_playerRider, 0x28)) >> 8,
                I32(b, 0xec), I32(g_playerRider, 0xec), pl ? I32(pl, 0x160) : -1, pl ? I32(pl, 0x168) == g_playerRider : -1, rr_FightsWingman(b)); Log(m); } }
    if (!PlayerUp()) for (i = 0; i < 2; i++) { int b = rr_assBike[i], want = b ? AssWait(b) : -1; if (want >= 0) I32(b, 0xec) = want; }
    for (i = 0; i < 2; i++) { int b = rr_assBike[i];
        if (b && g_assDropAt[i] && t >= g_assDropAt[i]) { g_assDropAt[i] = 0; Log("an assassin knocked off: gone"); rr_AssassinDrop(i); if (rr_DuelLive()) { g_dDrop = t; g_dDrops++; DuelLog("duel: the assassin came off - dropped, another in 2 s"); } }   /* (3 s after he came off) */
        else if (b && (Gap(b) > 70 || Gap(b) < -70)) { g_assDropAt[i] = 0; Log("an assassin left behind: dropped"); rr_AssassinDrop(i); if (rr_DuelLive()) { char m[80]; g_dDrop = t; g_dDrops++;
            sprintf(m, "duel: the assassin out of reach (gap %d) - dropped, another in 2 s", Gap(b)); DuelLog(m); } } }   /* (out of reach) */
    if (rr_Duel()) DuelTick(t);
    LeadTick(t);
}

/* retaliation (user 2026-12-21: "as the skill level of the opponent gets higher they should block more often and retaliate more aggressively with weapons and try to kick
   the player into obstacles"): a rider who blocked a blow of the player's (strong) or took one (weak) may come after him - a hunt (as a grudge's: rr_HuntRival steers him to
   the player) of 4 s + 1 s a level, more likely the higher the level; while it lasts ai.c AiAttackTick has him swing his weapon rather than kick (rr_RulesRetaliating).
   Every race (the police and the assassins hunt anyway) */
static unsigned g_retRs = 0x1f3a9c27u;
static int RetRnd(int n) { g_retRs = g_retRs * 1103515245u + 12345u; return (int)((g_retRs >> 8) % (unsigned)n); }
void rr_RulesRetaliate(int bike, int strong)
{   int lv = Level(), h; unsigned t = RaceT();
    if (!bike || bike == g_playerRider || RrCopBike(bike) || RrAssassinBike(bike) || RrWingBike(bike) || !PlayerUp()) return;
    if ((h = Hunt(bike)) >= 0) { if (g_hunt[h].kind == 2 && g_hunt[h].until && g_hunt[h].until < t + 120 + 30 * lv) g_hunt[h].until = t + 120 + 30 * lv; return; }   /* (already after him: a little longer) */
    {   static int old = -1; if (old < 0) { char e[4]; old = GetEnvironmentVariableA("RR_OLDRETAL", e, sizeof e) > 0; }   /* (test switch RR_OLDRETAL=1: the chances before 2026-12-30) */
        if (old) { if (RetRnd(100) >= (strong ? 35 + 15 * lv : 10 + 8 * lv) || (!strong && RetRnd(100) >= 15 + 10 * lv)) return; }
        else {   /* (the floor only for a rider locked in combat with the player - beside him, within a piece and a swing's reach: user 2026-12-30 "this is not what i meant i meant only when locked in combat"; any other blow - a shot from afar - as before) */
            int dz = I32(bike, 0x1c) - I32(g_playerRider, 0x1c), dx = (I32(bike, 0x28) - I32(g_playerRider, 0x28)) >> 8, lock = dz > -0x100 && dz < 0x100 && dx > -320 && dx < 320;
            if (lock ? RetRnd(100) >= (strong ? 60 + 10 * lv : 50 + 10 * lv) : (RetRnd(100) >= (strong ? 35 + 15 * lv : 10 + 8 * lv) || (!strong && RetRnd(100) >= 15 + 10 * lv))) return; } }   /* (a floor on every level: user 2026-12-30 "even on level 1 and onwards there should be a minimum level of aggression where the player attacks another bike and they are locked in a duel the ai opponent should attack back" - 35 + 15 / 10 + 8 a level before; test switch RR_OLDRETAL=1) */
    HuntAdd(bike, 2, t + 120 + 30 * lv, strong ? "retaliation for a blocked blow" : "retaliation for a hit");
}
int rr_RulesRetaliating(int bike) { int h = Hunt(bike); return h >= 0 && g_hunt[h].kind == 2; }   /* (a grudge or a retaliation: ai.c - his weapon, not his boot) */
/* the player hits rider b (arsenal.c rr_ArsenalHit) */
void rr_RulesHit(int a, int b)
{
    int i, c;
    if (b == g_playerRider && a && a != g_playerRider && !RrWingBike(a) && !RrCopBike(a)) { g_atkBike = a; g_atkT = RaceT() + 1; }   /* (the wingmen defend him) */
    if (a && b && RrWingBike(a)) { char m[96]; sprintf(m, "wingman %d hits %s (%d so far)", WingNo(a), RrAssassinBike(b) ? "an assassin" : RrCopBike(b) ? "a cop" : "a rival", ++g_wingHits); Log(m); }
    if (a != g_playerRider || !b) return;
    for (i = 0; i < 64 && g_lastHitBike[i] && g_lastHitBike[i] != b; i++) {}
    if (i == 64) i = (int)(RaceT() % 64);
    g_lastHitBike[i] = b; g_lastHit[i] = RaceT() + 1;
    (void)c;   /* (hits cost no reputation - user 2026-12-21: only knocking riders off annoys a gang, rr_RulesDown) */
}
/* the crash and the chaos job (arsenal_api.h RraJob): a rider of gang L put down by the player counts for both; the crash job's asker and his gang are off limits.  The counts go on the course's
   message, after the knockout bounty's if that one counted him too */
static void JobDown(int L)
{
    static const char *const what[RRA_JOB_N] = { "CRASHED", "CHAOS" }; const int fresh = g_msgT == RaceT() + 1; int good = 1; char t[sizeof g_msg]; int k;
    lstrcpynA(t, fresh ? g_msg : "", sizeof t);
    for (k = 0; k < RRA_JOB_N; k++) { const unsigned char *j = RraJob(&g_arsenal.s, k); char m[40];
        if (!j[0] || !rr_Rule(RULE_BOUNTY) || (k == 0 && g_jobOff)) continue;
        if (k == 0 && L == j[0]) { if (g_jobCount[0] >= j[1]) continue; g_jobOff = 1; good = 0; strcpy(m, "CRASH JOB OFF - THEIR GANG"); }   /* (the job already done stays done) */
        else { if (g_jobCount[k] >= j[1]) continue; g_jobCount[k]++; if (g_jobCount[k] >= j[1]) sprintf(m, "%s %d OF %d - DONE", what[k], g_jobCount[k], j[1]); else sprintf(m, "%s %d OF %d", what[k], g_jobCount[k], j[1]); }
        if (strlen(t) + strlen(m) + 4 < sizeof t) { if (t[0]) strcat(t, "   "); strcat(t, m); } }
    if (t[0] && (!fresh || strcmp(t, g_msg))) rr_RulesMsg(t, good);
}
/* render\gpu_scene.c, every frame: the bounties accepted and the riders who count for them (gpu_api.h jobN .. btGang) */
void rr_JobsHud(RrCourseProgress *p)
{
    int rr_ArsenalIsTarget(int o, int *done); int RrWingBike(int b); int i, j, k, slot[4] = { -1, -1, -1, -1 }, dist[RRB_MAX], best[4]; const RrArsenalSave *s = &g_arsenal.s;
    p->jobN = p->btN = 0;
    if (!BigGame() || !g_playerRider) return;
#define JOB(kd, hv, nd, gg, of) do { slot[kd] = j = p->jobN++; p->jobKind[j] = (kd); p->jobHave[j] = (hv) > (nd) ? (nd) : (hv); p->jobNeed[j] = (nd); p->jobGang[j] = (gg); p->jobOff[j] = (of); p->jobNear[j] = 0; p->jobM[j] = 0; p->jobDx[j] = 0; best[j] = 0; } while (0)
    if (s->bountyChar) { int done; rr_ArsenalIsTarget(0, &done); JOB(0, done != 0, 1, s->bountyChar, 0); }
    if (s->koBy && rr_Rule(RULE_BOUNTY)) JOB(1, g_koCount, s->koN, s->pad2[1], g_koForfeit);
    for (k = 0; k < RRA_JOB_N; k++) { const unsigned char *b = RraJob(s, k); if (b[0] && rr_Rule(RULE_BOUNTY)) JOB(2 + k, g_jobCount[k], b[1], k == 0 ? b[0] : 0, k == 0 && g_jobOff); }
#undef JOB
    if (!p->jobN) return;
    for (i = 1; i < RrFieldN(); i++) { int o = RrRiderAt(i), L, done, kd = -1, d, m;
        if (!o || o == g_playerRider || !I32(o, 0x2fc) || I32(o, 0x2f4) != 0 || RrCopBike(o) || RrAssassinBike(o) || RrWingBike(o)) continue;
        L = GangOfBike(o); d = I32(o, 0x1c) - I32(g_playerRider, 0x1c); m = d < 0 ? -d : d;
        for (k = 3; k >= 0; k--) { j = slot[k]; if (j < 0 || p->jobOff[j] || p->jobHave[j] >= p->jobNeed[j]) continue;   /* (the lowest kind he counts for is what he is marked as) */
            if (k == 0 ? !rr_ArsenalIsTarget(o, &done) : k == 1 ? L != p->jobGang[j] : k == 2 ? L == RraJob(s, 0)[0] : 0) continue;
            kd = k; if (!p->jobNear[j] || m < best[j]) { p->jobNear[j] = 1; best[j] = m; p->jobM[j] = (int)(-(double)d * 1609.0 / 85600.0); p->jobDx[j] = (I32(o, 0x28) - I32(g_playerRider, 0x28)) / 16 / 1120.0f; } }
        /* (never one whose fall would cost another deal: the gang that asked for the crash or the knockout job) */
        if (kd > 1 && ((slot[2] >= 0 && !p->jobOff[slot[2]] && p->jobHave[slot[2]] < p->jobNeed[slot[2]] && L == RraJob(s, 0)[0]) || (slot[1] >= 0 && !g_koForfeit && L == s->koBy))) kd = -1;
        if (kd < 0 || p->btN >= RRB_MAX) continue;
        for (k = p->btN++; k > 0 && dist[k - 1] > m; k--) { dist[k] = dist[k - 1]; p->btId[k] = p->btId[k - 1]; p->btKind[k] = p->btKind[k - 1]; p->btGang[k] = p->btGang[k - 1]; }
        dist[k] = m; p->btId[k] = (unsigned)I32(o, 0x2fc); p->btKind[k] = kd; p->btGang[k] = L; }
}
/* rider r comes off the bike (arsenal.c rr_ArsenalDown) */
void rr_RulesDown(int r)
{
    int i, c, k; unsigned t = RaceT(); char b[96];
    if (rr_DuelLive() && DuelWho(r) >= 0) { char m[80]; sprintf(m, "duel t=%u: the %s comes off the bike (past the test's hold)", t - g_dT0, g_dWho[DuelWho(r)]); DuelLog(m); }   /* (test_duel.ps1: a FAIL) */
    for (k = 0; k < 2; k++) if (r && r == rr_assBike[k] && !g_assDropAt[k]) g_assDropAt[k] = t + 90;
    for (k = 0; k < 3; k++) if (r && r == rr_wingBike[k] && !g_wingDropAt[k]) { g_wingDropAt[k] = t + 90; if (g_wingFoe[k]) { Log("wingman down: his foe is after the player again"); g_wingFoe[k] = 0; } }
    if (RrWingBike(r)) return;   /* (dropped by rr_RulesTick, not here: the hit is still being dealt with) */
    { int h = Hunt(r); if (h >= 0 && g_hunt[h].kind != 1) HuntEnd(h); }
    for (i = 0; i < 64; i++) if (g_lastHitBike[i] == r) break;
    if (i == 64 || !g_lastHit[i] || t + 1 - g_lastHit[i] > 240 || RrAssassinBike(r) || r == g_copRider || r == rr_cop2) return;   /* (not the player's doing) */
    g_lastHit[i] = 0;
    c = CharOf(r);
    {   /* the knockout bounty (user 2026-12-20): put down N riders of the rival gang the asker named; knock off the asker or anyone of his gang and the deal is off */
        int L = GangOfBike(r), by = g_arsenal.s.koBy;
        if (by && L == by && !g_koForfeit) { g_koForfeit = 1; sprintf(b, "YOU TOUCHED THE %s - THE DEAL'S OFF", rr_GangName(by)); { char *p; for (p = b + 10; *p && *p != '-'; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; } Msg(b); }
        else if (by && !g_koForfeit && rr_Rule(RULE_BOUNTY) && L == g_arsenal.s.pad2[1]) { if (++g_koCount <= g_arsenal.s.koN) { sprintf(b, "RIVAL GANG DOWN %d OF %d%s", g_koCount, g_arsenal.s.koN, g_koCount == g_arsenal.s.koN ? " - DONE" : ""); rr_RulesMsg(b, 1); } }
        JobDown(L);
        if (!c && L >= 1 && L <= 8) g_annoy[L]++;   /* (a gang rider knocked off: his gang annoyed - the race end decides who loses a point) */
    }
    if (c) { g_annoy[c] += 2; g_annoyLeader[c] = 1; }   /* (the leader himself: twice as annoying) */
}

/* the race is over (arsenal.c RaceEndMain): the knockout bounty paid or not; the note for the next menu (appended to *note) */
static void RaceEndKo(char *note, int noteN, char *title, int titleN);
static void RaceEndJobs(char *note, int noteN, char *title, int titleN);
void rr_RulesRaceEnd(char *note, int noteN, char *title, int titleN)
{
    RaceEndKo(note, noteN, title, titleN);
    RaceEndJobs(note, noteN, title, titleN);
    RepFlush(note, noteN, title, titleN);
}
static void RaceEndJobs(char *note, int noteN, char *title, int titleN)   /* the crash and the chaos job paid or not */
{
    int k;
    for (k = 0; k < RRA_JOB_N; k++) { unsigned char *j = RraJob(&g_arsenal.s, k); const int by = j[0], n = j[1], pay = j[2] * 50; char t[200]; const char *nm;
        if (!BigGame() || !by) continue;
        nm = rr_CharacterNameOf((unsigned char)by);
        if (k == 0 && g_jobOff) { sprintf(t, "You put down one of %s's own.  The crash job is off - and that won't be forgotten.", nm); rr_RepAdd(by, -2, "crash job forfeited"); }
        else if (g_jobCount[k] >= n) { rec_playerRecord.g_playerCash += pay; sprintf(t, k ? "Chaos!  %d riders off their bikes.  %s pays up: $%d." : "%d crashed, as ordered.  %s pays up: $%d.", g_jobCount[k], nm, pay); rr_RepAdd(by, 2, k ? "chaos job done" : "crash job done"); }
        else sprintf(t, k ? "Only %d of the %d riders %s wanted off their bikes.  No pay." : "Only %d of the %d crashes %s wanted.  No pay.", g_jobCount[k], n, nm);
        Log(t);
        j[0] = j[1] = j[2] = 0; g_unsavedChanges = 1;
        if (note[0] && (int)(strlen(note) + strlen(t) + 4) < noteN) { strcat(note, "\n\n"); strcat(note, t); }
        else if (!note[0]) { lstrcpynA(note, t, noteN); lstrcpynA(title, k ? "Chaos job" : "Crash job", titleN); } }
}
static void RaceEndKo(char *note, int noteN, char *title, int titleN)
{
    char t[200], m[24]; int by = g_arsenal.s.koBy;
    int i; for (i = 0; i < 2; i++) rr_assBike[i] = 0;   /* (the riders are freed with the race) */
    for (i = 0; i < 3; i++) rr_wingBike[i] = 0;
    memset(g_hunt, 0, sizeof g_hunt); g_immuneUntil = 0;
    if (!BigGame() || !by) return;
    if (g_koForfeit) { sprintf(t, "You touched %s or their gang.  The deal is off - and %s won't forget it.", rr_CharacterNameOf((unsigned char)by), rr_CharacterNameOf((unsigned char)by)); rr_RepAdd(by, -2, "knockout bounty forfeited"); }
    else if (g_koCount >= g_arsenal.s.koN) { rec_playerRecord.g_playerCash += g_arsenal.s.koReward; sprintf(m, "$%d", g_arsenal.s.koReward);
        sprintf(t, "%d of the %s down.  %s pays up: %s.", g_koCount, rr_GangName(g_arsenal.s.pad2[1]), rr_CharacterNameOf((unsigned char)by), m); rr_RepAdd(by, 2, "knockout bounty done"); }
    else sprintf(t, "Only %d of the %d rival riders %s wanted down.  No pay.", g_koCount, g_arsenal.s.koN, rr_CharacterNameOf((unsigned char)by));
    Log(t);
    g_arsenal.s.koBy = 0; g_arsenal.s.koN = 0; g_arsenal.s.koReward = 0; g_unsavedChanges = 1;
    if (note[0] && (int)(strlen(note) + strlen(t) + 4) < noteN) { strcat(note, "\n\n"); strcat(note, t); }
    else if (!note[0]) { lstrcpynA(note, t, noteN); lstrcpynA(title, "Knockout bounty", titleN); }
}

/* the HUD's wingmen list (arsenal.c rr_ArsenalCourse -> gpu_scene.c): wingman k (0..2) alive - his distance from the player in metres (+ = behind) and his health in percent */
int rr_WingInfo(int k, int *metres, int *hp, float *dx)   /* dx: metres to the player's right */
{
    int b, mx, cur;
    if (k < 0 || k > 2 || !(b = rr_wingBike[k]) || !g_playerRider) return 0;
    *metres = (int)((double)(I32(g_playerRider, 0x1c) - I32(b, 0x1c)) * 1609.0 / 85600.0);
    *dx = (I32(b, 0x28) - I32(g_playerRider, 0x28)) / 256.0f / 70.0f;   /* (a road of 1000 units: some 14 m) */
    mx = I32(b, 0x2ec); cur = I32(b, 0x2f0);
    *hp = mx > 0 ? cur * 100 / mx : 100; if (*hp < 0) *hp = 0; if (*hp > 100) *hp = 100;
    return 1;
}
