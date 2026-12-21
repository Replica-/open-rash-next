/* race\rules.c - the gameplay rules (user, 2026-12-20), each with its own on/off flag (Restroom > Game Options rows, video.ini keys - the shim's winscale.inc
 * g_ruleKey / RR_Rule; test switch RR_RULES=<hex mask>):
 *
 *   1 Police by level  (RULE_POLICE)    police riders come more often the higher the level (rider.c CopDue: every 0x1000 / 0xd00 / 0xa80 / 0x800 / 0x600 ticks,
 *                                       the second one at levels 4-5 half way between) and on coming out a police rider is out for the player with a chance by
 *                                       level - 15 / 30 / 50 / 75 / 95 % - closing in fast and riding at the player's speed to attack (the hunters below)
 *   2 Grudge riders    (RULE_GRUDGE)    a character who dislikes the player (reputation -25 or worse) may hunt the player: every 10 s, behind the player a chance of
 *                                       20 % and more the worse the reputation, ahead of the player a smaller one; a hunt lasts a minute or until he is knocked off
 *   3 Assassins        (RULE_ASSASSIN)  a character with reputation -60 or worse sends two assassins - black bikes and riders, not in the race (rider.c
 *                                       rr_AssassinSpawn): while the player leads the race, every 4-5 miles two come up from behind and hunt the player
 *                                       until each is knocked off; a warning on the course ("SOMEONE IS OUT TO GET YOU")
 *   4 Reputation       (RULE_REP)       the player's standing with each character, -100 .. +100 (saved: RrArsenalSave.rep, savegame.c version 4) - a hit on him -1,
 *                                       knocking him off -12; knocking off a character he has it in for (Schmooze's Who's Who: rr_SchmoozeInfo) +6; a bounty
 *                                       done for him +15, failed -10; a knockout bounty +15, forfeited -20.  Shown on Schmooze's Who's Who
 *   5 Police bribes    (RULE_BRIBE)     Hurt Hardware sells them (shop.inc, RRA_BRIBE_PRICE): caught by the police off the bike or stopped, a bribe is used
 *                                       instead of the bust - both police riders leave and none comes for 2 minutes
 *   6 Knockout bounty  (RULE_BOUNTY)    a Schmooze offer (arsenal.c MakeOffer kind 5): knock off N riders next race, never the one who asks
 *   (Weather by level, RULE_WEATHER, is the shim's: weather.inc)
 *
 * The hunters (police, grudge riders, assassins) take the player as their rival when within 16 pieces (ai.c rr_AiSpeedControl: rr_HuntRival), close in with
 * a big edge from behind (rr_HuntEdgePct) and ride at the player's speed once alongside (rr_HuntSpeed).  Grudge riders, assassins, reputation, bribes and
 * the knockout bounty are Big Game only; the police rule every race.  Races stay repeatable: no rand() - an own sequence seeded from the race (RR_SEED).
 * Test switches: RR_RULESLOG=1 (each event in the shim's log), RR_REPSET=<c>:<rep>[,...] (reputations at the race start), RR_ASSNOW=1 (assassins on
 * from the start, the player need not lead), RR_BRIBES=<n> (bribes held at the race start). */
#include "../rr.h"
#include "../data/records.h"
#include "../platform/arsenal_api.h"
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
int rr_TdAssassins(void) { static int v = -2; if (v == -2) v = EnvDigit("RR_TD_ASSASSINS") == 1; return v; }
static int TdPolice(void) { static int v = -2; if (v == -2) { v = EnvDigit("RR_POLICE"); v = v >= 1 && v <= 5 ? v - 1 : -1; } return v; }
int rr_PoliceLevel(void) { return TdPolice() >= 0 ? TdPolice() : Level(); }   /* (0..4 - rider_slots.c RrCop2Wanted) */
static void Log(const char *t)
{   static int on = -1; static void (__stdcall *dl)(const char *);
    if (on < 0) { char e[4]; HMODULE m = GetModuleHandleA("rrddraw.dll"); on = GetEnvironmentVariableA("RR_RULESLOG", e, sizeof e) > 0; dl = m ? (void (__stdcall *)(const char *))GetProcAddress(m, "RR_DbgLog") : 0; }
    if (on && dl) { char b[200]; sprintf(b, "rules t=%u: %s", RaceT(), t); dl(b); } }
static unsigned g_rs = 1;   /* the race's own random sequence */
static int Rnd(int n) { g_rs = g_rs * 1103515245u + 12345u; return n > 0 ? (int)((g_rs >> 8) % (unsigned)n) : 0; }

/* ---- reputation ---- */
static int RepOn(void) { return BigGame() && rr_Rule(RULE_REP); }
int rr_RepShown(void) { return RepOn(); }   /* (ui\menu_widgets.c: Who's Who shows the numbers) */
int rr_Rep(int c) { return c >= 1 && c <= 8 ? g_arsenal.s.rep[c - 1] : 0; }
/* reputation changes made in a race wait until the race is over (user 2026-12-20: "the reputation impacts only happen at the end of the race ... the win / loss screen should
   show what happened to the reputation and why"): queued here, merged by character and reason, applied and listed by rr_RulesRaceEnd.  Schmooze answers (outside a race) apply at once */
static int g_inRace;
static struct { int c, d, n; char why[64]; } g_rq[40]; static int g_rqN;
static void RepApply(int c, int d, const char *why)
{   int v; char b[120];
    v = g_arsenal.s.rep[c - 1] + d; if (v < -100) v = -100; if (v > 100) v = 100;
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
{   static const char *const m[][2] = { { "hit", "you hit him" }, { "hit one of his gang", "you hit his gang" }, { "knocked off", "you knocked him off his bike" },
        { "knocked off one of his gang", "you knocked off his gang" }, { "knocked off an enemy of his", "you knocked off someone he hates" }, { "bounty done", "you finished his bounty" },
        { "bounty failed", "you failed his bounty" }, { "knockout bounty done", "you did his gang job" }, { "knockout bounty forfeited", "you touched him or his gang" } };
    int i; for (i = 0; i < (int)(sizeof m / sizeof m[0]); i++) if (!strcmp(m[i][0], w)) return m[i][1]; return w; }
/* the race is over: apply the queue, and the lines for the win / loss screen (appended to *note) */
static void RepFlush(char *note, int noteN, char *title, int titleN)
{   char t[420]; int i, any = 0; t[0] = 0;
    g_inRace = 0;
    for (i = 0; i < g_rqN; i++) { char l[100]; int c = g_rq[i].c, d = g_rq[i].d, before = g_arsenal.s.rep[c - 1];
        RepApply(c, d, g_rq[i].why);
        if (!d) continue;
        if (!any) { lstrcpyA(t, "Reputation:"); any = 1; }
        if (strlen(t) > 300) continue;
        sprintf(l, "\n%s %+d (now %d): %s%s", rr_CharacterNameOf((unsigned char)c), d, g_arsenal.s.rep[c - 1], RepWhy(g_rq[i].why), g_rq[i].n > 1 ? "" : ""); (void)before; strcat(t, l); }
    g_rqN = 0;
    if (!any) return;
    if (note[0] && (int)(strlen(note) + strlen(t) + 4) < noteN) { strcat(note, "\n\n"); strcat(note, t); }
    else if (!note[0]) { lstrcpynA(note, t, noteN); lstrcpynA(title, "Reputation", titleN); }
}

/* ---- this race ---- */
static int g_charBike[9];          /* character c's bike in this race (0 = not in it) */
static unsigned g_lastHit[64]; static int g_lastHitBike[64];   /* the player's last hit on a rider (race time + 1) */
#define HUNT_N 12
static struct { int bike, kind; unsigned until; } g_hunt[HUNT_N];   /* kind 1 police, 2 grudge, 3 assassin; until 0 = no end */
static unsigned g_immuneUntil;     /* a bribe paid: the police leave the player alone until then */
static int g_koCount, g_koForfeit; /* knockout bounty: riders the player knocked off this race / knocked off the one who asked */
static int g_assOn, g_assChar;     /* assassins this race, sent by character g_assChar */
static int g_assNextDist;          /* the player's distance to go (rider +0x1f8) at which the next pair comes; 0 = not yet set */
static unsigned g_grudgeBeat;     /* the grudge roll's last 300-tick block */
static unsigned g_assDropAt[2];    /* an assassin knocked off: dropped at this race time */
static unsigned g_wingDropAt[3], g_wingSpawnAt[3];   /* the wingmen (user 2026-12-20): one knocked off is dropped at this race time; one gone comes back at this one */
static int g_atkBike; static unsigned g_atkT;        /* the last rider to hit the player (not police, not a wingman) and when (race time + 1): the wingmen go for him */
static char g_msg[64]; static unsigned g_msgT;   /* a message on the course (the HUD: rr_RulesHud) */
static void Msg(const char *t) { lstrcpynA(g_msg, t, sizeof g_msg); g_msgT = RaceT() + 1; Log(t); }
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
static int PlayerUp(void) { return g_playerRider && I32(g_playerRider, 0x2f4) == 0 && I32(g_playerRider, 0x324) != -1; }
static int Gap(int bike) { return (I32(g_playerRider, 0x1c) - I32(bike, 0x1c)) >> 8; }   /* pieces the rider is behind the player (- = ahead) */

/* the track page (ui\menu_screen.c rr_LevelModsDraw - user, 2026-12-20 "That someone is out to get you should appear in the level selection not in the game"): the character
   who has put a price on the player's head - assassins in the next race, as rr_RulesRaceBegin decides it - or 0 */
static void RepSetEnv(void)   /* test switch RR_REPSET=<c>:<rep>[,...]: reputations (at the race start, and on the track page) */
{
    char e[64];
    if (BigGame() && GetEnvironmentVariableA("RR_REPSET", e, sizeof e) > 0) {
        char *p = e; while (*p) { int cc = 0, v = 0, neg = 0; while (*p >= '0' && *p <= '9') cc = cc * 10 + *p++ - '0'; if (*p == ':') { p++; if (*p == '-') { neg = 1; p++; } while (*p >= '0' && *p <= '9') v = v * 10 + *p++ - '0'; }
            if (cc >= 1 && cc <= 8) g_arsenal.s.rep[cc - 1] = (signed char)(neg ? -v : v); while (*p && *p != ',') p++; if (*p) p++; } }
}
int rr_AssassinThreat(void)
{
    int c, worst = 0, who = 0;
    RepSetEnv();
    if (!BigGame() || !rr_Rule(RULE_ASSASSIN) || !rr_Rule(RULE_REP)) return 0;
    for (c = 1; c <= 8; c++) if (c != (unsigned char)rec_playerRecord.g_playerCharacter && g_arsenal.s.rep[c - 1] < worst) { worst = g_arsenal.s.rep[c - 1]; who = c; }
    return worst <= -60 ? who : 0;
}
/* arsenal.c RaceBegin (the player's first race frame) */
void rr_RulesRaceBegin(void)
{
    int i, c, worst = 0; char e[64], b[120];
    g_inRace = BigGame(); g_rqN = 0;
    memset(g_charBike, 0, sizeof g_charBike); memset(g_lastHit, 0, sizeof g_lastHit); memset(g_lastHitBike, 0, sizeof g_lastHitBike); memset(g_hunt, 0, sizeof g_hunt);
    g_immuneUntil = 0; g_koCount = g_koForfeit = 0; g_assOn = 0; g_assChar = 0; g_assNextDist = 0; g_msgT = 0; g_assDropAt[0] = g_assDropAt[1] = 0; g_grudgeBeat = 0;
    memset(g_wingDropAt, 0, sizeof g_wingDropAt); memset(g_wingSpawnAt, 0, sizeof g_wingSpawnAt); g_atkBike = 0; g_atkT = 0;
    g_rs = 0x2545f491u ^ (unsigned)Level() * 977u ^ (unsigned)rec_playerRecord.g_playerCash * 7u;
    if (GetEnvironmentVariableA("RR_SEED", e, sizeof e) > 0) g_rs ^= (unsigned)Num(e) * 2654435761u; else g_rs ^= GetTickCount();
    for (i = 1; i < g_riderCount; i++) {   /* the eight characters: their bikes by name (as arsenal.c finds the bounty's target) */
        int o = RrRiderAt(i), own; const char *nm;
        if (!o || !(own = I32(o, 0x2fc))) continue;
        nm = (const char *)rr_RiderHudObject(own);
        for (c = 1; c <= 8; c++) if (nm && !g_charBike[c] && !strcmp(nm, rr_CharacterNameOf((unsigned char)c))) { g_charBike[c] = o; break; } }
    RepSetEnv();
    if (BigGame() && GetEnvironmentVariableA("RR_BRIBES", e, sizeof e) > 0) g_arsenal.s.bribes = (unsigned char)Num(e);
    if (BigGame() && rr_Rule(RULE_ASSASSIN) && rr_Rule(RULE_REP)) {   /* (assassins: the worst reputation -60 or less) */
        for (c = 1; c <= 8; c++) if (c != (unsigned char)rec_playerRecord.g_playerCharacter && g_arsenal.s.rep[c - 1] < worst) { worst = g_arsenal.s.rep[c - 1]; g_assChar = c; }
        if (worst <= -60) { g_assOn = 1; RrAssassinSetup(g_assChar); sprintf(b, "%s has put a price on your head", rr_CharacterNameOf((unsigned char)g_assChar)); Log(b); } }   /* (told on the
                                                                     track page, not in the race - user 2026-12-20: ui\menu_screen.c rr_LevelModsDraw, rr_AssassinThreat below) */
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
/* a wingman (user 2026-12-20: "they never go ahead of you they match your speed or run slower than you"): closes in only while well behind, never past the player */
int rr_HuntEdgePct(int r)   /* -1 = not hunting: the usual edge */
{
    int i = Hunt(r), gap;
    if (RrWingBike(r)) return g_playerRider && PlayerUp() ? (Gap(r) > 3 ? 60 : 0) : -1;
    if (i < 0 || !g_playerRider || !PlayerUp()) return -1;
    if (g_hunt[i].kind == 1 && rr_RulesPoliceIgnore()) return -1;
    gap = Gap(r);
    if (gap <= 1) return 0;
    return 40 + (gap > 22 ? 22 : gap) * 5;   /* (+45 % a piece back .. +150 % at 22) */
}
void rr_HuntRival(int r, int *rival, int *sel)
{
    int i = Hunt(r), gap;
    if (RrWingBike(r)) {   /* never the player; whoever hit him in the last 15 seconds, when he is within 16 pieces of the wingman */
        *rival = 0; *sel = 0;
        if (g_playerRider && PlayerUp() && g_atkBike && RaceT() + 1 - g_atkT < 450 && I32(g_atkBike, 0x2f4) == 0) { int d = (I32(r, 0x1c) - I32(g_atkBike, 0x1c)) >> 8; if (d < 0) d = -d; if (d <= 16) { *rival = g_atkBike; *sel = 3; } }
        return; }
    if (i < 0 || !g_playerRider || !PlayerUp() || I32(g_playerRider, 0xe4) == 0) return;
    if (g_hunt[i].kind == 1 && rr_RulesPoliceIgnore()) { if (*rival == g_playerRider) { *rival = 0; *sel = 0; } return; }
    gap = Gap(r); if (gap < 0) gap = -gap;
    if (gap <= 16) { *rival = g_playerRider; *sel = 3; }
}
void rr_HuntSpeed(int r, int ai)
{
    int i = Hunt(r), gap, pv, v;
    (void)ai;
    if (RrWingBike(r)) {   /* at the player's speed alongside or behind him, slower when level with or ahead of him, a little quicker only to catch up */
        if (!g_playerRider || !PlayerUp() || I32(r, 0x2f4) != 0) return;
        gap = Gap(r); pv = I32(g_playerRider, 0xec); v = I32(r, 0xec);
        { int want = gap > 4 ? pv + 1500 : gap >= 1 ? pv : pv - 1500; if (want < 0) want = 0; if (v < want) { v += 450; if (v > want) v = want; } else if (v > want) { v -= 450; if (v < want) v = want; } }
        I32(r, 0xec) = v; return; }
    if (i < 0 || !g_playerRider || !PlayerUp() || I32(r, 0x2f4) != 0) return;
    if (g_hunt[i].kind == 1 && rr_RulesPoliceIgnore()) return;
    if (g_hunt[i].kind == 3) { int AssPace(int b); if ((v = AssPace(r)) >= 0) { I32(r, 0xec) = v; return; } }   /* (an assassin near: below) */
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
    int d, pv, want;
    if (!g_playerRider || I32(b, 0x2f4) != 0) return -1;
    d = I32(g_playerRider, 0x1c) - I32(b, 0x1c); pv = I32(g_playerRider, 0xec);
    if (d > 0x200) return -1;
    want = d > 0 ? d * 5 : d * 6; if (want > 1500) want = 1500; if (want < -1500) want = -1500;
    want += pv;
    return want < 0 ? 0 : want;
}
/* every race frame of the player (arsenal.c rr_ArsenalPlayerTick) */
void rr_RulesTick(void)
{
    unsigned t = RaceT(); int i, c;
    if (!g_playerRider) return;
    for (i = 0; i < HUNT_N; i++) {   /* (hunts that are over: time up, the police rider gone, an assassin gone) */
        int b = g_hunt[i].bike; if (!b) continue;
        if ((g_hunt[i].until && t >= g_hunt[i].until) || (g_hunt[i].kind == 1 && b != g_copRider && b != rr_cop2) || (g_hunt[i].kind == 3 && !RrAssassinBike(b))) HuntEnd(i); }
    if (BigGame() && rr_Rule(RULE_GRUDGE) && rr_Rule(RULE_REP)  && t / 300 != g_grudgeBeat && PlayerUp() && (g_grudgeBeat = t / 300, 1)) {   /* grudge riders: every 10 s (once in each 300 ticks: the race time can step more than 1) */
        for (c = 1; c <= 8; c++) { int b = g_charBike[c], rep = g_arsenal.s.rep[c - 1], gap, pct; char m[80];
            if (!b || rep > -25 || Hunt(b) >= 0 || I32(b, 0x2f4) != 0) continue;
            gap = Gap(b); if (gap > 60 || gap < -40) continue;
            pct = gap > 0 ? 20 + (-rep - 25) / 2 : 8 + (-rep - 25) / 4;
            if (Rnd(100) < pct) { HuntAdd(b, 2, t + 1800, gap > 0 ? "a grudge, from behind" : "a grudge, waiting ahead");
                sprintf(m, "%s IS OUT FOR REVENGE", rr_CharacterNameOf((unsigned char)c)); Msg(m); } }
        {   /* the gangs (user 2026-12-20: "if their leaders are unhappy with you everyone would act more aggressive to you"): the members of a gang whose leader dislikes the
               player are out for him too - a lower chance each than the leader's, the same hunt */
            static unsigned gangMsg;
            for (i = 1; i < RrFieldN(); i++) { int b = RrRiderAt(i), L, rep, gap, pct; char m[80];
                if (i <= 8 || !b || (L = GangOfBike(b)) == 0) continue;
                rep = g_arsenal.s.rep[L - 1];
                if (rep > -25 || Hunt(b) >= 0 || I32(b, 0x2f4) != 0) continue;
                gap = Gap(b); if (gap > 60 || gap < -40) continue;
                pct = gap > 0 ? 8 + (-rep - 25) / 4 : 3 + (-rep - 25) / 8;
                if (Rnd(100) < pct) { HuntAdd(b, 2, t + 1800, gap > 0 ? "a gang member, from behind" : "a gang member, waiting ahead");
                    if (!gangMsg || t < gangMsg || t - gangMsg > 900) { gangMsg = t + 1; sprintf(m, "THE %s ARE OUT FOR YOU", rr_GangName(L)); { char *p; for (p = m + 4; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; } Msg(m); } } } } }
    if (g_assOn && (rr_Rule(RULE_ASSASSIN) || rr_TdAssassins()) && PlayerUp() && !rr_assBike[0] && !rr_assBike[1]) {   /* assassins: a pair while the player leads, every 4-5 miles */
        int lead = 1, dist = I32(I32(g_playerRider, 0x2fc), 0x1f8), now; char e[4] = "1";
        now = GetEnvironmentVariableA("RR_ASSNOW", e, sizeof e) > 0 || rr_TdAssassins();   /* (test switch: a pair 10 s in, wherever the player is - the Course Editor's option too) */
        if (!now)
            for (i = 1; i < RrFieldN() && lead; i++) { int o = RrRiderAt(i); if (o && o != g_copRider && o != rr_cop2 && I32(o, 0x1c) > I32(g_playerRider, 0x1c)) lead = 0; }
        if (!g_assNextDist) g_assNextDist = dist - 85600 * 3 / 2;   /* (the first pair a mile and a half in) */
        if (now ? t > 300 && g_assNextDist > 0 : lead && dist <= g_assNextDist && dist > 85600 / 2 && t > 300) {
            int ahead = now && e[0] == '2';   /* (RR_ASSNOW=2: the pair just ahead of the player, in view - for screenshots) */
            int a = rr_AssassinSpawn(0, ahead ? 0x100 : -0x1400, 16384), b = rr_AssassinSpawn(1, ahead ? 0x200 : -0x1800, 36864);   /* (lanes as the extra riders' - rider_slots.c RrSlotStart) */
            if (a) HuntAdd(a, 3, 0, "an assassin"); if (b) HuntAdd(b, 3, 0, "an assassin");
            if (a || b) Log("assassins ride");   /* (the warning is on the track page now: rr_AssassinThreat) */
            g_assNextDist = dist - 85600 * 4 - Rnd(85600); } }
    if (BigGame() && PlayerUp()) {   /* the wingmen: the ones hired ride from a few seconds in; one knocked off, or left behind, comes back after a spell */
        static const int lane[3] = { 16384, 36864, 24576 }; int n = g_arsenal.s.wingmen > 3 ? 3 : g_arsenal.s.wingmen;
        for (i = 0; i < 3; i++) { int b = rr_wingBike[i];
            if (i >= n) { if (b) rr_WingDrop(i); continue; }
            if (b && g_wingDropAt[i] && t >= g_wingDropAt[i]) { g_wingDropAt[i] = 0; rr_WingDrop(i); g_wingSpawnAt[i] = t + 450; Log("a wingman knocked off: back in 15 s"); }
            else if (b && (Gap(b) > 80 || Gap(b) < -30)) { rr_WingDrop(i); g_wingSpawnAt[i] = t + 150; Log("a wingman out of reach: dropped"); }
            else if (!b && t > 90 && t >= g_wingSpawnAt[i]) { if (rr_WingSpawn(i, -0x1000 - i * 0x400, lane[i])) { g_wingDropAt[i] = 0; Log("a wingman rides"); } else g_wingSpawnAt[i] = t + 150; } } }
    if (PlayerUp()) for (i = 0; i < 2; i++) { int b = rr_assBike[i], want = b ? AssPace(b) : -1;   /* the assassins' pace, every tick: rr_HuntSpeed runs only with the AI's speed control
                                                                     (every ~2 s) and the throttle took them straight past the player - found 2026-12-20, they rode off ahead at 9000 against 7000 */
        if (want >= 0) I32(b, 0xec) = want;
        if (b && t % 30 == 0) { char m[128]; int pl = I32(I32(b, 0x2fc), 0x1d8);   /* (RR_RULESLOG: each assassin once a second - his road gap, lateral gap, speeds, AI state) */
            sprintf(m, "assassin %d: %d units behind, lat %d, speed %d (player %d), state %d rival %d", i, I32(g_playerRider, 0x1c) - I32(b, 0x1c), (I32(b, 0x28) - I32(g_playerRider, 0x28)) >> 8,
                I32(b, 0xec), I32(g_playerRider, 0xec), pl ? I32(pl, 0x160) : -1, pl ? I32(pl, 0x168) == g_playerRider : -1); Log(m); } }
    for (i = 0; i < 2; i++) { int b = rr_assBike[i];
        if (b && g_assDropAt[i] && t >= g_assDropAt[i]) { g_assDropAt[i] = 0; Log("an assassin knocked off: gone"); rr_AssassinDrop(i); }   /* (3 s after he came off) */
        else if (b && (Gap(b) > 70 || Gap(b) < -70)) { g_assDropAt[i] = 0; Log("an assassin left behind: dropped"); rr_AssassinDrop(i); } }   /* (out of reach) */
}

/* the player hits rider b (arsenal.c rr_ArsenalHit) */
void rr_RulesHit(int a, int b)
{
    int i, c;
    if (b == g_playerRider && a && a != g_playerRider && !RrWingBike(a) && !RrCopBike(a)) { g_atkBike = a; g_atkT = RaceT() + 1; }   /* (the wingmen defend him) */
    if (a != g_playerRider || !b) return;
    for (i = 0; i < 64 && g_lastHitBike[i] && g_lastHitBike[i] != b; i++) {}
    if (i == 64) i = (int)(RaceT() % 64);
    g_lastHitBike[i] = b; g_lastHit[i] = RaceT() + 1;
    if ((c = CharOf(b)) != 0 && RaceT() % 2 == 0) rr_RepAdd(c, -1, "hit");   /* (every other hit: a fight is a run of them) */
    else if (!c && RaceT() % 4 == 0 && (c = GangOfBike(b)) != 0) rr_RepAdd(c, -1, "hit one of his gang");
}
/* rider r comes off the bike (arsenal.c rr_ArsenalDown) */
void rr_RulesDown(int r)
{
    int i, c, k; unsigned t = RaceT(); char b[96];
    for (k = 0; k < 2; k++) if (r && r == rr_assBike[k] && !g_assDropAt[k]) g_assDropAt[k] = t + 90;
    for (k = 0; k < 3; k++) if (r && r == rr_wingBike[k] && !g_wingDropAt[k]) g_wingDropAt[k] = t + 90;
    if (RrWingBike(r)) return;   /* (dropped by rr_RulesTick, not here: the hit is still being dealt with) */
    { int h = Hunt(r); if (h >= 0 && g_hunt[h].kind != 1) HuntEnd(h); }
    for (i = 0; i < 64; i++) if (g_lastHitBike[i] == r) break;
    if (i == 64 || !g_lastHit[i] || t + 1 - g_lastHit[i] > 240 || RrAssassinBike(r) || r == g_copRider || r == rr_cop2) return;   /* (not the player's doing) */
    g_lastHit[i] = 0;
    c = CharOf(r);
    {   /* the knockout bounty (user 2026-12-20): put down N riders of the rival gang the asker named; knock off the asker or anyone of his gang and the deal is off */
        int L = GangOfBike(r), by = g_arsenal.s.koBy;
        if (by && L == by && !g_koForfeit) { g_koForfeit = 1; sprintf(b, "YOU TOUCHED THE %s - THE DEAL'S OFF", rr_GangName(by)); { char *p; for (p = b + 10; *p && *p != '-'; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; } Msg(b); }
        else if (by && !g_koForfeit && rr_Rule(RULE_BOUNTY) && L == g_arsenal.s.pad2[1]) { g_koCount++; sprintf(b, "RIVAL GANG DOWN %d OF %d", g_koCount, g_arsenal.s.koN); Msg(b); }
        if (!c && L != 0) { rr_RepAdd(L, -3, "knocked off one of his gang"); }
    }
    if (c) {
        int o;
        rr_RepAdd(c, -12, "knocked off");
        for (o = 1; o <= 8; o++) { int ea = 0, eb = 0, qa, qb; if (o == c) continue; rr_SchmoozeInfo(o, &ea, &eb, &qa, &qb); if (ea == c || eb == c) rr_RepAdd(o, 6, "knocked off an enemy of his"); } }
}

/* the race is over (arsenal.c RaceEndMain): the knockout bounty paid or not; the note for the next menu (appended to *note) */
static void RaceEndKo(char *note, int noteN, char *title, int titleN);
void rr_RulesRaceEnd(char *note, int noteN, char *title, int titleN)
{
    RaceEndKo(note, noteN, title, titleN);
    RepFlush(note, noteN, title, titleN);
}
static void RaceEndKo(char *note, int noteN, char *title, int titleN)
{
    char t[200], m[24]; int by = g_arsenal.s.koBy;
    int i; for (i = 0; i < 2; i++) rr_assBike[i] = 0;   /* (the riders are freed with the race) */
    for (i = 0; i < 3; i++) rr_wingBike[i] = 0;
    memset(g_hunt, 0, sizeof g_hunt); g_immuneUntil = 0;
    if (!BigGame() || !by) return;
    if (g_koForfeit) { sprintf(t, "You touched %s or his gang.  The deal is off - and %s won't forget it.", rr_CharacterNameOf((unsigned char)by), rr_CharacterNameOf((unsigned char)by)); rr_RepAdd(by, -20, "knockout bounty forfeited"); }
    else if (g_koCount >= g_arsenal.s.koN) { rec_playerRecord.g_playerCash += g_arsenal.s.koReward; sprintf(m, "$%d", g_arsenal.s.koReward);
        sprintf(t, "%d of the %s down.  %s pays up: %s.", g_koCount, rr_GangName(g_arsenal.s.pad2[1]), rr_CharacterNameOf((unsigned char)by), m); rr_RepAdd(by, 15, "knockout bounty done"); }
    else sprintf(t, "Only %d of the %d rival riders %s wanted down.  No pay.", g_koCount, g_arsenal.s.koN, rr_CharacterNameOf((unsigned char)by));
    Log(t);
    g_arsenal.s.koBy = 0; g_arsenal.s.koN = 0; g_arsenal.s.koReward = 0; g_unsavedChanges = 1;
    if (note[0] && (int)(strlen(note) + strlen(t) + 4) < noteN) { strcat(note, "\n\n"); strcat(note, t); }
    else if (!note[0]) { lstrcpynA(note, t, noteN); lstrcpynA(title, "Knockout bounty", titleN); }
}

/* the HUD's wingmen list (arsenal.c rr_ArsenalCourse -> gpu_scene.c): wingman k (0..2) alive - his distance from the player in metres (+ = behind) and his health in percent */
int rr_WingInfo(int k, int *metres, int *hp)
{
    int b, mx, cur;
    if (k < 0 || k > 2 || !(b = rr_wingBike[k]) || !g_playerRider) return 0;
    *metres = (int)((double)(I32(g_playerRider, 0x1c) - I32(b, 0x1c)) * 1609.0 / 85600.0);
    mx = I32(b, 0x2ec); cur = I32(b, 0x2f0);
    *hp = mx > 0 ? cur * 100 / mx : 100; if (*hp < 0) *hp = 0; if (*hp > 100) *hp = 100;
    return 1;
}
