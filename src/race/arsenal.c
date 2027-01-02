/* race\arsenal.c - the player's weapons in a Big Game (user, 2026-11-14): Hurt Hardware on The Street sells weapons and upgrades (damage, reach),
 * a new rider starts with bare knuckles (the computer riders keep the level's weapons), the riders in the Klub's Schmooze offer deals and bounties.
 *
 *   state        g_arsenal (platform\arsenal_api.h: the weapon list, RrArsenalSave), saved after the player file's 0xA0 bytes (system\savegame.c)
 *   The Street   a fourth item "Hurt Hardware" (ui\menutrim.c, strings.c): rr_StreetShop opens the shim's shop screen (ddraw shop.inc RR_WeaponShop)
 *   races        rr_ArsenalPlayerTick (player_control.c): the carried weapon's class for the player at the start and when it changes (Esc pause row);
 *                rr_ArsenalStrength / rr_ArsenalReach (ai.c): the player's hit strength and reach with it
 *   Schmooze     rr_ArsenalSchmoozeChar (race_messages.c: who talks), rr_ArsenalScreen (menu_screen.c): now and then that rider offers a cheap weapon,
 *                an upgrade, or a bounty - knock <rival> off the bike in the next race for $, fail and pay half; asked with the shim's message box
 *   bounty       rr_ArsenalHit (ai.c: the player hit someone) + rr_ArsenalDown (rider.c: someone crashed) = the target taken out; rr_ArsenalRaceEnd
 *                (shutdown.c) pays or collects; the course map marks the target (render\gpu_scene.c)
 * Only in a Big Game (g_gameMode 2): demo / test races (mode 0) never see any of it.  Test switches: RR_SCHMOOZE_OFFER=bounty|weapon|upgrade (every
 * Schmooze offers that), RR_ARSLOG=<file> (1 = arsenal.log in the working folder): offers, the bounty's target, the player's weapon per race. */
#include "../rr.h"
#include "../data/records.h"
#include "../platform/arsenal_api.h"
#include "../platform/gpu_api.h"
#include <string.h>

RR_DATA(int, g_startCountdown);
RR_DATA(int,   g_gameMode);
RR_DATA(char,  g_unsavedChanges);
RR_DATA(int,   g_playerRider);
RR_DATA(int,   g_riderCount);
RR_DATA(HWND,  g_mainWindow);

#define I32(p, o) (*(int *)((char *)(p) + (o)))

int __cdecl sprintf(char *dst, const char *fmt, ...);
int __cdecl rand(void);
char * __fastcall rr_CharacterNameOf(unsigned char slot);   /* ui\rider_names.c */
unsigned __fastcall rr_RiderHudObject(int obj);             /* ui\hud.c: a rider's name */
int RrRiderAt(int i); int RrFieldN(void);                                      /* rider_slots.c */
void __stdcall rr_MenuTextRedraw(void);                      /* render\menu_text.c */

RrArsenal g_arsenal;
static int g_schmoozeChar;              /* who talks on the Schmooze page (1..8) */
static int g_offerMade;                 /* an offer was made since the last race / visit to The Street */
static char g_note[1400], g_noteTitle[48];   /* a message for the next menu screen (the bounty's outcome) */
static int g_bountyOwn, g_bountyDone, g_bountyIn;    /* this race: the target's rider record, taken out, in the race */
static unsigned g_bountyHitT;           /* race time of the player's last hit on the target (+1; 0 = none) */

static int g_wheelie;                   /* the player's nitro wheelie is on (rr_ArsenalPlayerTick; rider.c shows it) */
int rr_ArsenalWheelie(void) { return g_wheelie; }

static void ArsLog(const char *t)
{
    static int on = -1;
    static char path[MAX_PATH];
    if (on < 0) { on = GetEnvironmentVariableA("RR_ARSLOG", path, sizeof path) > 0; if (on && !strcmp(path, "1")) strcpy(path, "arsenal.log"); }
    if (on) { HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL); DWORD n;
        if (h != INVALID_HANDLE_VALUE) { static int (__stdcall *fn)(void); static int got; char b[16]; if (!got) { HMODULE m = GetModuleHandleA("rrddraw.dll"); got = 1; fn = m ? (int (__stdcall *)(void))GetProcAddress(m, "RR_FrameNo") : 0; }
            if (fn) { wsprintfA(b, "[%d] ", fn()); WriteFile(h, b, (DWORD)strlen(b), &n, NULL); }   /* (the picture it falls on) */
            WriteFile(h, t, (DWORD)strlen(t), &n, NULL); WriteFile(h, "\r\n", 2, &n, NULL); CloseHandle(h); } }
}

/* race\rules.c: the gameplay rules */
void rr_RulesRaceBegin(void); void rr_RulesTick(void); void rr_RulesHit(int a, int b); void rr_RulesDown(int r); void rr_RulesRaceEnd(char *note, int noteN, char *title, int titleN);
int rr_RulesHud(char *t, int n); int rr_Rule(int r); void rr_RepAdd(int c, int d, const char *why);
static int ShimCall(const char *name)
{
    HMODULE sh = GetModuleHandleA("rrddraw.dll");
    int (__stdcall *f)(void) = sh ? (int (__stdcall *)(void))GetProcAddress(sh, name) : 0;
    return f ? f() : 0;
}
static int Ask(const char *text, const char *title, unsigned type)   /* the shim's message box (msgbox.inc): IDYES / IDNO / IDOK */
{
    HMODULE sh = GetModuleHandleA("rrddraw.dll");
    int (__stdcall *f)(const char *, const char *, unsigned, unsigned) = sh ? (int (__stdcall *)(const char *, const char *, unsigned, unsigned))GetProcAddress(sh, "RR_MessageBox") : 0;
    return f ? f(text, title, type, 0) : IDNO;
}

/* "$1,250" */
static const char *Money(char *b, int v)
{
    if (v >= 1000) sprintf(b, "$%d,%03d", v / 1000, v % 1000); else sprintf(b, "$%d", v);
    return b;
}

/* start-up (shutdown.c rr_WinMainLoop): the shim gets the state */
void rr_ArsenalInit(void)
{
    HMODULE sh = GetModuleHandleA("rrddraw.dll");
    void (__stdcall *bind)(RrArsenal *) = sh ? (void (__stdcall *)(RrArsenal *))GetProcAddress(sh, "RR_ArsenalBind") : 0;
    g_arsenal.cash = &rec_playerRecord.g_playerCash;
    if (bind) bind(&g_arsenal);
}

/* a new rider (game_mode.c: a fresh Big Game; savegame.c: a player file without the block) */
void rr_ArsenalReset(void) { memset(&g_arsenal.s, 0, sizeof g_arsenal.s); g_offerMade = 0; g_note[0] = 0; }
void rr_ArsenalSet(const RrArsenalSave *s)
{
    int w;
    g_arsenal.s = *s;
    if (g_arsenal.s.medikits > RRA_MEDIKIT_MAX) g_arsenal.s.medikits = RRA_MEDIKIT_MAX;
    if (g_arsenal.s.nitroPacks > RRA_NITRO_MAX) g_arsenal.s.nitroPacks = RRA_NITRO_MAX;
    if (g_arsenal.s.equipped >= RRA_N || !RraOwns(&g_arsenal.s, g_arsenal.s.equipped)) g_arsenal.s.equipped = 0;
    for (w = 0; w < RRA_N; w++) {
        if (g_arsenal.s.dmgLv[w] > RraDmgMax(w)) g_arsenal.s.dmgLv[w] = (unsigned char)RraDmgMax(w);
        if (!RraRanged(w) && g_arsenal.s.reachLv[w] > RRA_MAXLV) g_arsenal.s.reachLv[w] = RRA_MAXLV;
        if (g_arsenal.s.backLv[w] > RRA_MAXLV) g_arsenal.s.backLv[w] = RRA_MAXLV;
        if (g_arsenal.s.wear[2] != RRA_SHK_MARK || w >= 3 + 3 * RRA_JOB_N) g_arsenal.s.wear[w] = 0;   /* (weapons do not wear any more; files from before 2026-12-26 had it - wear[0..2] are the shields now, arsenal_api.h) */
    }
    if (g_arsenal.s.bootDmg > RRA_MAXLV) g_arsenal.s.bootDmg = RRA_MAXLV;
    if (g_arsenal.s.bootPush > RRA_MAXLV) g_arsenal.s.bootPush = RRA_MAXLV;
    if (g_arsenal.s.repairKits > RRA_REPAIR_MAX) g_arsenal.s.repairKits = RRA_REPAIR_MAX;
    if (g_arsenal.s.adrenaline > RRA_ADREN_MAX) g_arsenal.s.adrenaline = RRA_ADREN_MAX;
    if (g_arsenal.s.scanners > RRA_SCAN_MAX) g_arsenal.s.scanners = RRA_SCAN_MAX;
    g_arsenal.s.ammoCharms &= (1 << (RRC_N - RRC_BULLET)) - 1;
    if (g_arsenal.s.gearBits & 4) g_arsenal.s.scanners = 1;   /* (an assassin scanner bought before the two became one: the scanner) */
    /* (gearBits bits 0-1 were the insurance plan, cleared here from 2026-12-20 to 2026-12-31: the boots' quick laces now - RraBootFast) */
    if (g_arsenal.s.scanners) g_arsenal.s.scanners = 1;   /* (the police scanner is a once-off purchase now) */
    if (g_arsenal.s.pad2[2] > RRA_BARM_MAX) g_arsenal.s.pad2[2] = RRA_BARM_MAX;
    if (g_arsenal.s.vest > RRA_VEST_MAX) g_arsenal.s.vest = RRA_VEST_MAX;
    if (!RraRanged(RraRangedSlot(&g_arsenal.s)) && RraRangedSlot(&g_arsenal.s) != RRA_RANGED_NONE) RraRangedSlot(&g_arsenal.s) = 0;   /* (the ranged weapon equipped) */
    if (RraRanged(g_arsenal.s.equipped)) {   /* (a save from before 2026-12-22, the taser carried: another weapon he owns, else his fists) */
        g_arsenal.s.equipped = 0; for (w = 1; w < RRA_N; w++) if (!RraRanged(w) && RraOwns(&g_arsenal.s, w)) { RraCarry(&g_arsenal.s, w); break; } }
    for (w = 0; w < 2; w++) if (RraRanged(RraSlot(&g_arsenal.s, w)) || RraSlot(&g_arsenal.s, w) >= RRA_N || !RraOwns(&g_arsenal.s, RraSlot(&g_arsenal.s, w))) RraSlot(&g_arsenal.s, w) = 0;
    if (RraSlot(&g_arsenal.s, 0) == RraSlot(&g_arsenal.s, 1)) RraSlot(&g_arsenal.s, 1) = 0;
    if (g_arsenal.s.equipped) RraCarry(&g_arsenal.s, g_arsenal.s.equipped);   /* (the one in his hand is one of the two) */
    g_arsenal.s.wear[2] = RRA_SHK_MARK;   /* the shields: a file from before them owns the Stop Sign if it owns the shield */
    RraShieldBits(&g_arsenal.s) &= (1 << RRA_SHK_N) - 1;
    if (RraOwns(&g_arsenal.s, RRA_SHIELD) && !RraShieldBits(&g_arsenal.s)) RraShieldBits(&g_arsenal.s) = 1 << RRA_SHK_SIGN;
    if (!RraOwns(&g_arsenal.s, RRA_SHIELD)) RraShieldBits(&g_arsenal.s) = 0;
    if (g_arsenal.s.wear[1] >= RRA_SHK_N || !(RraShieldBits(&g_arsenal.s) >> g_arsenal.s.wear[1] & 1)) { int k; g_arsenal.s.wear[1] = 0; for (k = RRA_SHK_N - 1; k >= 0; k--) if (RraShieldBits(&g_arsenal.s) >> k & 1) g_arsenal.s.wear[1] = (unsigned char)k; }
    g_arsenal.s.armGuards = g_arsenal.s.armGuards ? 1 : 0;
    g_arsenal.s.charms &= (1 << RRC_BULLET) - 1 | 0xc0;   /* (bits 6-7: the Pickpocket's Glove's upgrades - RraThief) */
    if (!(g_arsenal.s.charms >> RRC_THIEF & 1) || (g_arsenal.s.charms >> 6 & 3) > RRA_THIEF_MAX - 1) g_arsenal.s.charms &= ~0xc0;
    RraCharmFix(&g_arsenal.s, RRA_CHARM_TOP);   /* (the level's limit: at the shop and the race start) */
    if (g_arsenal.s.bountyChar > 8) g_arsenal.s.bountyChar = 0;
    if (g_arsenal.s.bribes > RRA_BRIBE_MAX) g_arsenal.s.bribes = RRA_BRIBE_MAX;
    if (g_arsenal.s.koBy > 8) g_arsenal.s.koBy = 0;
    for (w = 0; w < RRA_JOB_N; w++) { unsigned char *j = RraJob(&g_arsenal.s, w); if (j[0] > 8 || !j[0] || !j[1] || j[1] > RRA_JOB_MAX) j[0] = j[1] = j[2] = 0; }   /* (the crash and the chaos job) */
    if (g_arsenal.s.wingmen > 3) g_arsenal.s.wingmen = 3;
}

static int BigGame(void) { return g_gameMode == 2; }

/* ---- supplies: nitro packs and medikits ---- */
/* which bikes have nitro: the bike's spec chunk (tbl_riderSpecChunks[bike]) holds the nitro block the race set-up loads (ParamBlockLoad, chunk + 0x14c:
   boost step, boost factor, meter cap, charges +0xc, meter needed to fire, refill) - all zero on a bike without.  Found: models 6..9, 10 charges each.
   Before the chunks are loaded: those four */
static int g_nitroBase, g_nitroAdded;   /* this race: the bike's own charges, the charges from packs put on top */
static int BikeHasNitro(int bike)
{
    int c;
    if (bike < 0 || bike > 14) return 0;
    c = (&(*(int *)&g_songState.tbl_riderSpecChunks))[bike];
    return c ? *(int *)(c + 0x14c + 0xc) > 0 : bike >= 6 && bike <= 9;
}
/* rider.c race set-up: the player's bike's nitro block was just loaded (g_hudFlashCount = its charges for this race, 0 = no nitro) */
void rr_ArsenalNitroSetup(int bike)
{
    char b[96];
    g_nitroBase = rec_hudScoreStep.g_hudFlashCount; g_nitroAdded = 0;
    if (BigGame() && g_nitroBase > 0 && g_arsenal.s.nitroPacks) { g_nitroAdded = g_arsenal.s.nitroPacks * RRA_NITRO_SHOTS; rec_hudScoreStep.g_hudFlashCount += g_nitroAdded; }
    sprintf(b, "race: bike %d, nitro charges %d (+%d from packs)", bike, g_nitroBase, g_nitroAdded);
    ArsLog(b);
}
/* the item keys: the first of H, M, J, K, L, G, B, V not bound to one of the game's controls (Configure Input) for the medikit, the next one for
   adrenaline - decided at each race start (the menus' binding table is not the race's) */
static int FreeKey(int skip)
{
    static const char keys[] = "HMJKLGBV";
    int i;
    for (i = 0; keys[i]; i++) if (keys[i] != skip && keys[i] != g_arsenal.blockKey && !(&rec_sndPlayerEngine.tbl_joyBindings[0])[(unsigned char)keys[i]]) return keys[i];   /* (nor the block key) */
    return skip == 'H' ? 'J' : 'H';
}
/* the block / parry key: the first of B, N, V, G, L, K, J, M, H no control and neither item key uses (every race) */
static int GuardKey(int skip1, int skip2)
{
    static const char keys[] = "BNVGLKJMH";
    int i;
    for (i = 0; keys[i]; i++) if (keys[i] != skip1 && keys[i] != skip2 && !(&rec_sndPlayerEngine.tbl_joyBindings[0])[(unsigned char)keys[i]]) return keys[i];
    return 'B';
}
static unsigned g_adrUntil;   /* race time the adrenaline shot wears off (0 = none) */
static int g_scanOn;          /* a police scanner works in this race */
static int g_ascanOn;         /* the assassin scanner works in this race (user 2026-12-20) */
static unsigned g_healT;      /* race time of the last medikit (+1): "+HEALTH" on the HUD */
static unsigned g_wpnEvT;     /* race time of the last weapon event (+1; 0 = none): the HUD */
static int g_wpnEv, g_wpnEvW; /* the event (RrCourseProgress.wpnEvent: 2 stolen, 3 / 4 not taken) and its weapon */
static int g_wpnStolen;       /* weapons the player took this race (bits): given back at its end (StolenBack) */
static int g_stolenHits[RRA_N], g_stolenLife[RRA_N];   /* the hits each has landed, and how many it lasts (RRA_STOLEN_MIN .. MAX) */
static unsigned char g_wpnHad[3];   /* what he carried before the first one he took: the two places, the one in his hand */
static int g_guardHeld;       /* the block key is held (this race tick) */
static unsigned g_guardDownT; /* race time the block key went down (+1; 0 = up) */
static unsigned g_guardFxT;   /* race time of the last blow blocked / parried (+1; 0 = none): the HUD, the effects' pace */
static int g_guardFxKind;     /* 1 blocked, 2 parried */
static int g_guardCut;        /* the hit being resolved now was blocked: rr_ArsenalStrength cuts it */
static unsigned g_guardBrokenT;   /* race time the block's reaction is over and the guard blocks again (RRA_BLOCK_LOCK after a block; 0 = free) */
static int g_guardLockBy;         /* the rider whose blow (or kick) was blocked last */
static int g_guardSide;           /* the nearest rival: -1 on the left, 1 on the right (the guard pose) */
static unsigned g_atkDownT;       /* race time (+1) of the last attack press that may parry (0 = none: used, or mashed - arsenal_api.h RRA_ATKPARRY_LOCK) */
static unsigned g_atkLastT;       /* race time (+1) of the last attack press of any kind */
static int g_atkPrev;             /* the attack keys held last tick */
static int g_ripObj, g_ripLastObj; static unsigned g_ripEndT;
static int g_aiCutObj;            /* the rider whose block cut the hit being resolved (rr_ArsenalStrength; rr_ArsenalAiDefend) */   /* the rider parried last and the race time his opening closes (the follow-up: RRA_RIPOSTE_PCT damage) */
static void GuardReset(void);
static void GuardTick(void); static int BlockRaise(void);
static unsigned g_parryT; static int g_parrySide, g_parryObj; int rr_ArsenalStaggered(int o);   /* (the last parry: race time + 1, the attacker's side -1 left / 1 right - GuardTick's RR_PARRYLOG) */
static int GuardCutPct(void);
static int GuardBroken(void);
int rr_ArsenalDefend(int a, int b);
void rr_ArsenalHit(int a, int b);
int rr_ArsenalSteal(int a, int cls);
static unsigned RaceT(void) { return (*(unsigned *)&rec_featureAccum1.g_raceTime); }
static int Adrenal(void) { return g_adrUntil && RaceT() < g_adrUntil; }
/* rr_ArsenalPlayerTick: the medikit key (an edge) = one kit, health full again (rider record +0x34 full, +0x38 the cap the regeneration climbs to,
   +0x3c now: the race set-up fills all three the same, RiderPutOnGrid); the adrenaline key = one shot, RRA_ADREN_TICKS of harder hits dealt, softer taken */
static int g_itemSel;          /* the item HUD's selection: 0 medikit, 1 adrenaline, 2 repair kit (Use item uses it, Next item moves it) */
static unsigned g_repairT;     /* race time of the last repair kit (+1) */
static unsigned g_itemNoT;     /* race time a Use item found nothing to do (+1): the HUD shakes the tile */
static int UseMedikit(int rec)
{
    char b[96];
    if (!g_arsenal.s.medikits || !rec || I32(rec, 0x3c) >= I32(rec, 0x34)) return 0;
    sprintf(b, "race: medikit used (health %d of %d)", I32(rec, 0x3c), I32(rec, 0x34)); ArsLog(b);
    I32(rec, 0x38) = I32(rec, 0x34);
    I32(rec, 0x3c) = I32(rec, 0x34);
    g_arsenal.s.medikits--;
    g_healT = RaceT() + 1;
    return 1;
}
static int UseAdrenaline(void)
{
    if (!g_arsenal.s.adrenaline || Adrenal()) return 0;
    g_adrUntil = RaceT() + RRA_ADREN_TICKS;
    g_arsenal.s.adrenaline--;
    ArsLog("race: adrenaline shot");
    return 1;
}
/* a repair kit: RRA_REPAIR_PCT % of the bike's damage meter back (the player's rider +0x2f0 of +0x2ec: rider.c); none for a whole bike or a wrecked one */
static int UseRepair(void)
{
    char b[96]; int p = g_playerRider, mx = p ? I32(p, 0x2ec) : 0, cur = p ? I32(p, 0x2f0) : 0, v;
    if (!g_arsenal.s.repairKits || cur <= 0 || cur >= mx) return 0;
    v = cur + mx * RRA_REPAIR_PCT / 100; if (v > mx) v = mx;
    I32(p, 0x2f0) = v; g_arsenal.s.repairKits--; g_repairT = RaceT() + 1;
    sprintf(b, "race: repair kit used (bike %d -> %d of %d)", cur, v, mx); ArsLog(b);
    return 1;
}
static int ItemHave(int i) { return i == 0 ? g_arsenal.s.medikits : i == 1 ? g_arsenal.s.adrenaline || Adrenal() : g_arsenal.s.repairKits; }
static void ItemNext(void) { int k; for (k = 1; k < 3; k++) if (ItemHave((g_itemSel + k) % 3)) { g_itemSel = (g_itemSel + k) % 3; return; } }   /* (the next one carried; no other: it stays) */
static void Supplies(int self)
{
    static int was[4];
    BYTE keys[256];
    int d[4] = { 0, 0, 0, 0 }, e[4], i, rec = I32(self, 0x1e0);
    char k4[4];
    {   /* test switch RR_HURT=1: the player's health halved once, 10 s into the race (something for a medikit to mend) */
        static int hurt = -1; char e[4];
        if (hurt < 0) hurt = GetEnvironmentVariableA("RR_HURT", e, sizeof e) > 0;
        if (hurt == 1 && rec && RaceT() > 300) { I32(rec, 0x3c) = I32(rec, 0x38) = I32(rec, 0x34) / 2; hurt = 2; if (g_playerRider) I32(g_playerRider, 0x2f0) = I32(g_playerRider, 0x2ec) * 3 / 10; ArsLog("race: RR_HURT: health halved"); }
        if (hurt == 2 && rec && RaceT() > 360) { I32(rec, 0x3c) = I32(rec, 0x38) = I32(rec, 0x34) * 3 / 10; hurt = 3; ArsLog("race: RR_HURT: health 30 %"); }
    }
    /* the keys (Configure Input; the pad's D-pad types them): Medikit, Adrenaline (quick use), Use item, Next item - each on its press */
    k4[0] = g_arsenal.medKey; k4[1] = g_arsenal.adrKey; k4[2] = g_arsenal.useKey; k4[3] = g_arsenal.nextKey;
    if (GetKeyboardState(keys)) for (i = 0; i < 4; i++) d[i] = k4[i] && (keys[(unsigned char)k4[i]] & 0x80) != 0;
    {   /* test switch RR_ITEMTEST=1: at 12 s Next item, at 13 s Use item, at 14 s Medikit (the item keys without a keyboard) */
        static int it = -1; char e[4]; unsigned t = RaceT();
        if (it < 0) it = GetEnvironmentVariableA("RR_ITEMTEST", e, sizeof e) > 0;
        if (it) { if (t >= 360 && t < 364) d[3] = 1; if (t >= 390 && t < 394) d[2] = 1; if (t >= 420 && t < 424) d[0] = 1; }
    }
    for (i = 0; i < 4; i++) { e[i] = d[i] && !was[i]; was[i] = d[i]; }
    if (BigGame() && RraAutoMed(&g_arsenal.s) && rec && g_playerRider && I32(g_playerRider, 0x2f4) == 0 && I32(rec, 0x3c) > 0 && I32(rec, 0x3c) * 100 <= I32(rec, 0x34) * RRA_AUTOMED_PCT) {   /* the auto medikit: both, at once */
        int m = UseMedikit(rec), d1 = m || g_arsenal.s.adrenaline ? UseAdrenaline() : 0; if (m || d1) ArsLog(m && d1 ? "race: auto medikit: medikit and adrenaline" : m ? "race: auto medikit: medikit" : "race: auto medikit: adrenaline"); }
    if (e[0]) UseMedikit(rec);
    if (e[1]) UseAdrenaline();
    if (e[3]) { ItemNext(); ArsLog(g_itemSel == 2 ? "race: item: repair kit picked" : g_itemSel ? "race: item: adrenaline picked" : "race: item: medikit picked"); }
    if (e[2] && !(g_itemSel == 0 ? UseMedikit(rec) : g_itemSel == 1 ? UseAdrenaline() : UseRepair())) g_itemNoT = RaceT() + 1;
    if (!ItemHave(g_itemSel)) ItemNext();   /* (none left: onto the other) */
}
/* the taser's charges left this race (user 2026-12-21: "at most 5 charges, you can buy more max charges" - arsenal_api.h RRA_TASER_CHARGES; a shot uses one) */
static unsigned g_aimAcq; static int g_aimObj, g_aimRec, g_aimLost, g_aimStep;   /* (the aim: below) */ static unsigned g_low;
static int g_ammoHits, g_ammoBacks, g_ammoN; static unsigned g_ammoT;   /* the ammo charms: blows / backhands since the last shot back, the last refill: how many, race time + 1 */
static unsigned g_uzRel;   /* g_uzRel: the Uzi's clip run out at (+ 1), a new one going in */
#define UZ_LOAD 210                  /* ... ready again: 3.5 s (a race tick is a 60th of a second) (user 2026-12-28 "the clip reload takes 3-4 seconds"; 42 before) */
#define UZ_IN RRA_UZI_IN
static int g_taserCh; static unsigned g_taserShotT;   /* (g_taserShotT: race time + 1 of the last hit) */
static unsigned g_tzT, g_tzLast, g_tzNoT; static int g_tzDone, g_tzVictim;   /* firing since (+1; 0 = not), the last press that did nothing (+1); this shot dealt with; the rider hit last (his record) */
static int RangedW(void) { return BigGame() ? RraRangedOn(&g_arsenal.s) : 0; }
static unsigned g_stT, g_stHitT; static int g_stFly, g_stDir, g_stRec;   /* the shot in the air: let go at (+1; 0 = none), how long it flies, to which side (-1 / 1; 0 = it is over), the record of the rider it hit (0 = nobody yet) */
/* a weapon to carry: owned, and not the taser (it has its own key) */
static void EquipCheck(void)
{   int w; if (!RraRanged(g_arsenal.s.equipped)) return;
    g_arsenal.s.equipped = 0; for (w = 1; w < RRA_N; w++) if (!RraRanged(w) && RraOwns(&g_arsenal.s, w)) { RraCarry(&g_arsenal.s, w); break; } }
int rr_ArsenalGuarding(void);
static int RangedMid(void);
#define ZAP_N 4            /* riders stunned by the taser at once, for how many race ticks (ZapStart below) */
#define ZAP_TICKS 300      /* (10 s; 5 before: user 2026-12-23 "maybe increase for 10 seconds") */
static struct { int obj, rec, dir, spd, hp; unsigned from, blow; } g_zap[ZAP_N]; static int ZapAge(int o);
unsigned __fastcall RiderLeanMode(int obj, int mode); unsigned int __fastcall AnimModeWithFallback(int a1, int a2);
static void CopTaserHud(RrCourseProgress *p); static void AssThrowHud(RrCourseProgress *p);
/* render\gpu_scene.c (every race frame): the item HUD - what the player has on board (medikits -1 = not a Big Game: no HUD) */
void rr_ArsenalHud(RrCourseProgress *p)
{
    p->medikits = BigGame() ? g_arsenal.s.medikits : -1;
    p->nitro = BigGame() && g_nitroBase > 0 ? rec_hudScoreStep.g_hudFlashCount : -1;
    p->autoMed = BigGame() && RraAutoMed(&g_arsenal.s);
    p->medKey = g_arsenal.medKey ? g_arsenal.medKey : 'H';
    p->adrenaline = g_arsenal.s.adrenaline; p->adrKey = g_arsenal.adrKey ? g_arsenal.adrKey : 'J';
    p->adrLeft = Adrenal() ? (int)(g_adrUntil - RaceT()) : 0;
    p->healAge = g_healT ? (int)(RaceT() + 1 - g_healT) : -1;
    p->scanner = BigGame() && g_scanOn;
    p->ascanner = BigGame() && g_ascanOn;
    static int goggles = -1; if (goggles < 0) { char e[4]; goggles = GetEnvironmentVariableA("RR_TESTGOGGLES", e, sizeof e) > 0; }   /* (test switch: the VR Goggles worn) */
    p->vrN = BigGame() && (goggles || RraCharmWorn(&g_arsenal.s, RRC_GOGGLES)) ? -1 : 0;   /* (the VR goggles: -1 = on, gpu_scene.c lists the riders) */
    p->ranged = RangedW(); p->taser = p->ranged ? g_taserCh : -1; p->starAge = g_stT && RaceT() + 1 >= g_stT && RaceT() + 1 - g_stT < 70 ? (int)(RaceT() + 1 - g_stT) : -1; p->starFly = g_stFly; p->starId = (unsigned)g_stRec; p->taserMid = RangedMid(); p->reload = g_uzRel && g_taserCh > 0 ? (int)(RaceT() + 1 - g_uzRel) : -1; p->reloadTicks = UZ_LOAD; p->taserOut = g_tzT != 0 || p->taserMid;
    p->aimStep = p->taserOut ? g_aimStep : 0; p->aimId = g_tzT && (!g_tzDone || p->ranged == RRA_UZI) && !g_low && !g_aimLost && g_aimObj ? (unsigned)g_aimRec : 0; p->aimAge = p->aimId ? (int)(RaceT() + 1 - g_aimAcq) : -1; p->taserHitId = (unsigned)g_tzVictim;
    {   int i; p->zapN = 0; for (i = 0; i < ZAP_N; i++) { int a = ZapAge(g_zap[i].obj); if (a >= 0) { p->zapId[p->zapN] = (unsigned)g_zap[i].rec; p->zapAge[p->zapN] = a; p->zapDir[p->zapN] = g_zap[i].dir; p->zapLeft[p->zapN++] = ZAP_TICKS - a; } } }
    CopTaserHud(p); AssThrowHud(p);
    p->taserNoAge = g_tzNoT && RaceT() + 1 >= g_tzNoT ? (int)(RaceT() + 1 - g_tzNoT) : -1;
    p->ammoGain = p->ranged && g_ammoT && RaceT() + 1 >= g_ammoT && RaceT() + 1 - g_ammoT < 45 ? g_ammoN : 0;
    p->taserMax = p->ranged ? RraRangedShots(&g_arsenal.s, p->ranged) : 0;
    p->taserAge = g_taserShotT && RaceT() + 1 >= g_taserShotT ? (int)(RaceT() + 1 - g_taserShotT) : -1;
    p->repairKits = g_arsenal.s.repairKits; p->repairAge = g_repairT ? (int)(RaceT() + 1 - g_repairT) : -1;
    p->itemSel = g_itemSel; p->useKey = (unsigned char)g_arsenal.useKey; p->nextKey = (unsigned char)g_arsenal.nextKey;
    p->itemNoAge = g_itemNoT ? (int)(RaceT() + 1 - g_itemNoT) : -1;
    p->nitroExtra = p->nitro < 0 ? 0 : p->nitro < g_nitroAdded ? p->nitro : g_nitroAdded; p->brass = g_arsenal.s.dmgLv[0];
    p->wpnIdx = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0;
    {   int i, n = 0, c[3]; c[0] = 0; c[1] = RraSlot(&g_arsenal.s, 0); c[2] = RraSlot(&g_arsenal.s, 1); p->wpnAlt[0] = p->wpnAlt[1] = -1;
        for (i = 0; i < 3 && n < 2; i++) if (c[i] != p->wpnIdx && (!i || c[i])) p->wpnAlt[n++] = c[i]; }
    {   unsigned t = RaceT();
        p->blockKey = g_arsenal.blockKey ? (unsigned char)g_arsenal.blockKey : 'B';
        p->guarding = g_guardHeld;
        p->guardSide = g_guardSide;
        p->guardHits = 0; p->guardHitsMax = 0; p->guardBroken = 0;   /* (no guard break any more: 2026-12-21) */
        p->guardAge = g_guardFxT && t + 1 >= g_guardFxT ? (int)(t + 1 - g_guardFxT) : -1; p->guardKind = g_guardFxKind;
        p->wpnAge = BigGame() && g_wpnEvT && t + 1 >= g_wpnEvT ? (int)(t + 1 - g_wpnEvT) : -1; p->wpnEvent = g_wpnEv; }
    {   int w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0;
        lstrcpynA(p->wpnName, g_rraWeapons[p->wpnAge >= 0 ? g_wpnEvW : w].name, sizeof p->wpnName); }
    { int rr_RulesMsgGood(void), rr_LaunchRevs(void); p->rulesGood = rr_RulesMsgGood(); p->launch = rr_LaunchRevs(); }
    p->rulesAge = rr_RulesHud(p->rulesMsg, sizeof p->rulesMsg);   /* (rules.c: a message on the course - "SOMEONE IS OUT TO GET YOU") */
}
/* a weapon event for the HUD */
static void WpnEvent(int ev, int w) { g_wpnEv = ev; g_wpnEvW = w > 0 && w < RRA_N ? w : 0; g_wpnEvT = RaceT() + 1; }
/* the shop: does the player's bike have nitro; the item keys as the last race chose them */
static void ShopFacts(void)
{
    g_arsenal.bikeNitro = BikeHasNitro((unsigned char)rec_playerRecord.g_playerBike);
    g_arsenal.level = (unsigned char)rec_playerRecord.g_playerLevel;
    { char e[4]; if (GetEnvironmentVariableA("RR_VEST", e, sizeof e) > 0 && e[0] >= '0' && e[0] <= '5') g_arsenal.s.vest = (unsigned char)(e[0] - '0'); }   /* (test switch: body armour 0..5 worn) */
    { char e[4]; if (GetEnvironmentVariableA("RR_TEST_SHOPLEVEL", e, sizeof e) > 0 && e[0] >= '1' && e[0] <= '5') g_arsenal.level = e[0] - '1'; }   if (BigGame()) RraCharmTrim(&g_arsenal.s, RraCharmMax(g_arsenal.level));   /* (test switch: the store as at level 1..5) */
    if (!g_arsenal.medKey) g_arsenal.medKey = 'H';
    if (!g_arsenal.adrKey) g_arsenal.adrKey = 'J';
}

/* ---- races ---- */
/* the race's bounty target: the rider whose name is the character's (the eight characters ride in every Big Game race) */
static void RaceBegin(void)
{
    char b[96];
    int i;
    g_bountyOwn = 0; g_bountyDone = 0; g_bountyIn = 0; g_bountyHitT = 0;
    { char e[8]; if (GetEnvironmentVariableA("RR_WINGFORM", e, sizeof e) > 0 && e[0] >= '0' && e[0] < '0' + RRA_FORMS && BigGame()) { const unsigned char *f = g_rraForm[e[0] - '0']; RraFormSet(&g_arsenal.s, f[0], f[1], f[2]); } }   /* (test switch: the formation) */
    { char e[8]; if (GetEnvironmentVariableA("RR_WINGMEN", e, sizeof e) > 0 && BigGame()) g_arsenal.s.wingmen = (unsigned char)(e[0] - '0' > 3 ? 3 : e[0] - '0'); }   /* (test switch: that many wingmen hired) */
    rr_RulesRaceBegin();
    if (BigGame()) RraCharmTrim(&g_arsenal.s, RraCharmMax((unsigned char)rec_playerRecord.g_playerLevel));
    g_arsenal.bigGame = BigGame();
    { char e[12]; if (BigGame() && GetEnvironmentVariableA("RR_RANGED", e, sizeof e) > 0) {   /* (test switch RR_RANGED=<weapon>[,<upgrades>]: that ranged weapon owned and equipped) */
        int w = 0, k = 0; while (e[k] >= '0' && e[k] <= '9') w = w * 10 + e[k++] - '0';
        if (RraRanged(w)) { g_arsenal.s.owned |= (unsigned short)(1 << w); RraRangedSlot(&g_arsenal.s) = (unsigned char)w; if (e[k] == ',' && e[k + 1] >= '0' && e[k + 1] <= '3') { g_arsenal.s.backLv[w] = (unsigned char)(e[k + 1] - '0'); if (e[k + 2] == ',') g_arsenal.s.dmgLv[w] = (unsigned char)(e[k + 3] - '0'); } } } }   /* (a third number: damage upgrades) */
    { char e[4]; if (BigGame() && GetEnvironmentVariableA("RR_TASER", e, sizeof e) > 0) { g_arsenal.s.owned |= 1 << RRA_TASER; g_arsenal.s.wear[RRA_TASER] = 0; RraRangedSlot(&g_arsenal.s) = RRA_TASER; if (e[0] > '0') g_arsenal.s.backLv[RRA_TASER] = (unsigned char)(e[0] - '0'); } }   /* (test switch RR_TASER=<battery level>: the taser owned) */
    EquipCheck();
    {   /* the keys of Configure Input's own rows (the shim's RR_ItemKey: 0 Block, 1 Use item, 2 Next item, 3 Medikit, 4 Adrenaline, 5 Taser, 6 / 7 Previous / Next weapon - the pad types them), else free ones */
        static int (__stdcall *ik)(int); static int looked; int k[9] = { 0 }, i;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; ik = m ? (int (__stdcall *)(int))GetProcAddress(m, "RR_ItemKey") : 0; }
        for (i = 0; i < 9; i++) { if (ik) k[i] = ik(i); if (k[i] <= 0 || k[i] >= 256) k[i] = 0; }
        g_arsenal.blockKey = (char)k[0]; g_arsenal.useKey = (char)k[1]; g_arsenal.nextKey = (char)k[2];
        g_arsenal.medKey = (char)k[3]; g_arsenal.adrKey = (char)k[4];
        g_arsenal.taserKey = (unsigned char)k[5]; g_arsenal.prevWpnKey = (unsigned char)k[6]; g_arsenal.nextWpnKey = (unsigned char)k[7]; g_arsenal.swingKey = (unsigned char)k[8];
    }
    if (!g_arsenal.medKey) g_arsenal.medKey = (char)FreeKey(0);
    if (!g_arsenal.adrKey) g_arsenal.adrKey = (char)FreeKey(g_arsenal.medKey);
    if (!g_arsenal.blockKey) g_arsenal.blockKey = (char)GuardKey(g_arsenal.medKey, g_arsenal.adrKey);
    g_adrUntil = 0; g_healT = 0; g_repairT = 0; g_scanOn = 0;
    g_wpnEvT = 0; g_wpnEv = 0; g_wpnStolen = 0; g_itemNoT = 0;
    g_itemSel = g_arsenal.s.medikits ? 0 : g_arsenal.s.adrenaline ? 1 : g_arsenal.s.repairKits ? 2 : 0;
    GuardReset();
    { char e[4]; if (BigGame() && GetEnvironmentVariableA("RR_ARS_SHIELD", e, sizeof e) > 0 && e[0] >= '0' && e[0] < '0' + RRA_SHK_N) { RraShieldBits(&g_arsenal.s) |= (unsigned char)(1 << (e[0] - '0')); g_arsenal.s.wear[1] = (unsigned char)(e[0] - '0'); g_arsenal.s.wear[2] = RRA_SHK_MARK; } }   /* (test switch RR_ARS_SHIELD=<0..2>: that kind of shield in use - with RR_ARS_WEAPON=..9) */
    {   /* test switch RR_ARS_WEAPON=<w>: the player owns and carries weapon w from this race on */
        char e[8];
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_WEAPON", e, sizeof e) > 0) { int w = 0, i; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) w = w * 10 + e[i] - '0'; if (w >= 0 && w < RRA_N) { g_arsenal.s.owned |= (unsigned short)(1 << w); if (!RraRanged(w)) RraCarry(&g_arsenal.s, w); }
            if (e[i] == ',' && (w = e[i + 1] - '0') > 0 && w < RRA_N && !RraRanged(w)) { int one = g_arsenal.s.equipped; g_arsenal.s.owned |= (unsigned short)(1 << w); RraCarry(&g_arsenal.s, w); g_arsenal.s.equipped = (unsigned char)one; } }   /* (0: bare knuckles; RR_ARS_WEAPON=<w>,<w2>: the second at hand too) */
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_AUTOMED", e, sizeof e) > 0) g_arsenal.s.gearBits |= 0x80;   /* (test switch RR_ARS_AUTOMED=1: the auto medikit owned) */
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_CHARMS", e, sizeof e) > 0) { g_arsenal.s.charms = (1 << RRC_BULLET) - 1; g_arsenal.s.ammoCharms = (1 << (RRC_N - RRC_BULLET)) - 1; RraCharmMaskSet(&g_arsenal.s, (1 << RRC_N) - 1); }   /* (test switch RR_ARS_CHARMS=1: every charm owned and worn) */
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_ARMGUARDS", e, sizeof e) > 0) g_arsenal.s.armGuards = (unsigned char)(e[0] == '1');   /* (test switch RR_ARS_ARMGUARDS=1 / 0: arm guards worn or not from this race on) */
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_BRASS", e, sizeof e) > 0 && e[0] >= '0' && e[0] <= '3') g_arsenal.s.dmgLv[0] = (unsigned char)(e[0] - '0');   /* (test switch RR_ARS_BRASS=<0..3>: the brass knuckles' level) */
    }
    {   /* test switch RR_ARS_ITEMS=<medikits>,<adrenaline>,<nitro packs>,<repair kits>,<scanners>: the player holds those from this race on */
        char e[32], *q = e; int v[5] = { -1, -1, -1, -1, -1 }, i;
        {   char jb[12]; if (BigGame() && GetEnvironmentVariableA("RR_ARS_JOBS", jb, sizeof jb) >= 4) { int k; for (k = 0; k < 2; k++) { unsigned char *j = RraJob(&g_arsenal.s, k); j[0] = (unsigned char)(jb[k * 2] - '0'); j[1] = (unsigned char)(jb[k * 2 + 1] - '0'); j[2] = j[0] ? 20 : 0; }
            if (jb[4]) { g_arsenal.s.bountyChar = (unsigned char)(jb[4] - '0'); g_arsenal.s.bountyBy = 1; g_arsenal.s.bountyReward = 1000; g_arsenal.s.bountyPenalty = 500;
                if (jb[5]) { g_arsenal.s.pad2[1] = (unsigned char)(jb[5] - '0'); g_arsenal.s.koBy = jb[5] == '0' ? 0 : 1; g_arsenal.s.koN = 2; g_arsenal.s.koReward = 1000; } } } }   /* (test switch RR_ARS_JOBS=<who><n><who><n>[<leader>[<gang>]]: the crash and the chaos job taken,
                                                                     $1,000 each, who 0 = none; a bounty on that leader, a knockout deal for 2 of that gang) */
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_ITEMS", e, sizeof e) > 0) {
            for (i = 0; i < 5 && *q; i++) { v[i] = 0; while (*q >= '0' && *q <= '9') v[i] = v[i] * 10 + *q++ - '0'; if (*q == ',') q++; }
            if (v[0] >= 0) g_arsenal.s.medikits = (unsigned char)v[0]; if (v[1] >= 0) g_arsenal.s.adrenaline = (unsigned char)v[1]; if (v[2] >= 0) g_arsenal.s.nitroPacks = (unsigned char)v[2];
            if (v[2] >= 0 && g_nitroBase > 0) { rec_hudScoreStep.g_hudFlashCount += v[2] * RRA_NITRO_SHOTS - g_nitroAdded; g_nitroAdded = v[2] * RRA_NITRO_SHOTS; }   /* (the race's charges were counted already) */
            if (v[3] >= 0) g_arsenal.s.repairKits = (unsigned char)v[3];
            if (v[4] >= 0) g_arsenal.s.scanners = (unsigned char)v[4];
            g_itemSel = g_arsenal.s.medikits ? 0 : g_arsenal.s.adrenaline ? 1 : g_arsenal.s.repairKits ? 2 : 0; }
    }
    if (BigGame() && g_arsenal.s.scanners) { g_scanOn = 1; ArsLog("race: scanner on"); }   /* (a once-off purchase now - user 2026-12-20) */
    g_ascanOn = g_scanOn;   /* (one scanner for both) */
    if (!BigGame() || !g_arsenal.s.bountyChar) return;
    for (i = 1; i < g_riderCount; i++) {
        int o = RrRiderAt(i), own;
        const char *nm;
        if (!o || !(own = I32(o, 0x2fc))) continue;
        nm = (const char *)rr_RiderHudObject(own);
        if (nm && !strcmp(nm, rr_CharacterNameOf(g_arsenal.s.bountyChar))) { g_bountyOwn = own; g_bountyIn = 1; break; }
    }
    sprintf(b, "race: bounty on %s: %s", rr_CharacterNameOf(g_arsenal.s.bountyChar), g_bountyIn ? "in the race" : "not found");
    ArsLog(b);
}

/* a key of Configure Input held (vk; the keypad's 1 / 3 with Num Lock off come as End / Page Down - unless one of the other keys here is that one) */
static int OwnKeyDown(const BYTE *keys, int vk)
{   int alt = vk == VK_NUMPAD1 ? VK_END : vk == VK_NUMPAD3 ? VK_NEXT : 0;
    if (!vk) return 0;
    if (keys[vk] & 0x80) return 1;
    if (!alt || alt == (unsigned char)g_arsenal.blockKey || alt == (unsigned char)g_arsenal.useKey || alt == (unsigned char)g_arsenal.nextKey || alt == (unsigned char)g_arsenal.medKey
        || alt == (unsigned char)g_arsenal.adrKey || alt == g_arsenal.taserKey || alt == g_arsenal.prevWpnKey || alt == g_arsenal.nextWpnKey || alt == g_arsenal.swingKey) return 0;
    return (keys[alt] & 0x80) != 0; }
/* the Attack button (input bit 0x20; user 2026-12-24 "another button that alternates between backhand and normal attack randomly and make that the normal attack button"): each attack that
   starts is a swing or a backhand (0x80) by a throw of the dice, never more than three alike in a row; the choice stays until the attack is over.  The "Swing only" key is the plain swing.
   Its own dice, not the game's (Random_x) - the rest of the race is the same.  Test switch RR_ATTACKMIX=0: the button is the plain swing */
static void AttackMix(int self, int start)
{   static int on = -1, back, same; static unsigned rs; BYTE keys[256]; unsigned *in = (unsigned *)&rec_featureAccum1.g_inputBits; int st = self ? *(unsigned char *)(self + 0x80) : 0;
    if (on < 0) { char e[4]; on = !(GetEnvironmentVariableA("RR_ATTACKMIX", e, sizeof e) > 0 && e[0] == '0'); }
    if (start || !rs) { rs = 0x9e3779b9u ^ (unsigned)rec_playerRecord.g_playerCash; if (!rs) rs = 1; back = same = 0; }
    if (GetKeyboardState(keys) && OwnKeyDown(keys, g_arsenal.swingKey)) { *in = (*in & ~0x80u) | 0x20; return; }
    if (!on || !(*in & 0x20) || (*in & 0xc0)) return;
    if (st < 10 || st > 27) {   /* (no attack under way: animation modes 10..27) */
        int b; rs = rs * 1664525u + 1013904223u + RaceT(); b = (rs >> 17) & 1;
        if (b == back && same >= 3) b = !b;
        same = b == back ? same + 1 : 1; back = b;
        ArsLog(back ? "race: attack: a backhand" : "race: attack: a swing"); }
    if (back) *in = (*in & ~0x20u) | 0x80; }
/* an assassin's attack the same way (user 2026-12-24 "attacks alternate between backhand and normal attacks for the assassin too, randomly picks an attack to use"): 1 = a backhand;
   an even throw of dice of its own, never more than three alike in a row (ai.c rr_AiRidersInteract - the game's own roll, 1 in +0x1d1, is still made: its random sequence kept) */
int rr_AssassinBackhand(void)
{   static unsigned rs; static int back, same, on = -1; int b; if (on < 0) { char e[4]; on = !(GetEnvironmentVariableA("RR_ATTACKMIX", e, sizeof e) > 0 && e[0] == '0'); } if (!on) return -1;   /* (-1: the game's own roll) */
    if (!rs) rs = 0x51ed270bu ^ (unsigned)rec_playerRecord.g_playerCash; rs = rs * 1664525u + 1013904223u + RaceT() * 2654435761u; b = (rs >> 17) & 1;   /* (the time spread over all bits: else every race began with the same one) */
    if (b == back && same >= 3) b = !b;
    same = b == back ? same + 1 : 1; back = b; ArsLog(b ? "race: an assassin attacks: a backhand" : "race: an assassin attacks: a swing"); return b; }
/* Previous / Next weapon (user 2026-12-22 "change 1,3 on the keypad to cycle weapons"): through the two weapons at hand that still work and the fists, on the press; not in
   the middle of a swing.  rr_ArsenalPlayerTick gives him the new one's class on the next frame */
/* the Stop Sign is carried to block and parry only: what he fights with meanwhile - the weapon he last had in his hand that is not the sign (g_signHand; the other one at hand to
   begin with), else his fists */
static int g_signHand = -1;
static int SignCarried(void) { return BigGame() && RraCarried(&g_arsenal.s, RRA_SHIELD); }
static int SignHand(void)
{   int o = RraSlot(&g_arsenal.s, 0) == RRA_SHIELD ? RraSlot(&g_arsenal.s, 1) : RraSlot(&g_arsenal.s, 0);
    if (g_signHand < 0 || (g_signHand > 0 && g_signHand != o)) g_signHand = o;
    return g_signHand; }
static void WeaponKeys(int self, int start)
{   static int was[2]; BYTE keys[256]; int d[2] = { 0, 0 }, k, md = *(unsigned char *)(self + 0x80);
    if (GetKeyboardState(keys)) { d[0] = OwnKeyDown(keys, g_arsenal.prevWpnKey); d[1] = OwnKeyDown(keys, g_arsenal.nextWpnKey); }
    for (k = 0; k < 2; k++) {
        if (d[k] && !was[k] && !start && BigGame() && !(md >= 10 && md <= 27)) {
            int w = RraNextWeapon(&g_arsenal.s, k ? 1 : -1); char m[80];
            if (w == RRA_SHIELD) { RrArsenalSave tmp = g_arsenal.s; tmp.equipped = (unsigned char)w; w = RraNextWeapon(&tmp, k ? 1 : -1); }   /* (the Stop Sign is never chosen: it comes up with the block key) */
            if (w != g_arsenal.s.equipped) { g_arsenal.s.equipped = (unsigned char)w; g_unsavedChanges = 1; sprintf(m, "race: weapon key: %s", RraName(&g_arsenal.s, w)); ArsLog(m); } }
        was[k] = d[k]; } }
/* the rider ranged weapon w reaches: the nearest one to the left or right of the player (RRA_BESIDE, RrRangedDef.side) on his bike, on the same road, not a wingman of his; 0 none */
/* the stretched arm: the shot leaves after 2 ticks of it, then it goes back (user 2026-12-23 "when the gun or projectile has fired its ok to put the arm back").
   RANGED_GAP: the next shot no sooner than so many ticks after the last press (thrown: the wind-up's 6 on top) */
#define RANGED_ARM (RangedW() == RRA_FLARE ? 7 : RangedW() == RRA_BEARING || RangedW() == RRA_TASER || RraPellet(RangedW()) ? 3 : 4)
/* how long the arm is fully out before the shot leaves (race ticks, 33 ms): the flare gun takes aim first (user 2026-12-23 "too instant can you have a slight delay between fully arm out and firing") */
#define RANGED_AIM (RangedW() == RRA_FLARE ? 6 : 2)
/* the arm half way, before it is stretched (a gun only: a thrown weapon has its wind-up) and after (user 2026-12-23 "find another pose between fully extended arm and at rest it snaps way too quickly"):
   race ticks; the game's punch stays in its arm-out frame, the picture is another (RrCourseProgress.taserMid) */
#define RANGED_OUT 3
#define RANGED_BACK (RANGED_KICK ? 8 + RANGED_LOAD : 4)   /* (a gun: not lowered - user 2026-12-23 "remove that last frame please, the lowering of the gun" -, the arm stays out so long after the kick: the next shot from there) */
/* a gun's kick right after the shot, the arm bent, the muzzle up (user 2026-12-23 "another frame after the gun fires for recoil ... so the arm bends abit"): the flare and the ball bearing gun */
#define RANGED_KICK (RangedW() == RRA_FLARE ? 8 : RangedW() == RRA_SHOTGUN ? 6 : RangedW() == RRA_BEARING || RangedW() == RRA_RIFLE ? 5 : RangedW() == RRA_TASER ? 4 : RangedW() == RRA_UZI ? 2 : 0)   /* (the taser too, a smaller one: user 2026-12-23 "put the recoil on this weapon too"; the guns' were 3: user 2026-12-23 "make the recoil animation last abit longer") */
/* the long guns worked with one hand after every shot (user 2026-12-26 "a cool reload animation like one handed reload animation"): the shotgun held up by its pump and dropped home, the rifle spun round
   its lever.  The kick over, so many ticks - no shot till they are done; the picture runs on the clock (RrCourseProgress.taserMid 6 + tick, ddraw\hdrider.inc HrGunFrame): 15 of 58 ms, 14 of 66 */
#define RANGED_LOAD (RangedW() == RRA_SHOTGUN ? 27 : RangedW() == RRA_RIFLE ? 28 : 0)   /* (with the kick 33 ticks each: the same reload, user 2026-12-26) */
#define RANGED_GAP 10
static int g_tzTest = -1;   /* test switch RR_TASERTEST=1: the ranged weapon fired whenever somebody is in reach */
/* how far across the road rider v is from the player, x 0x1000 */
static int Across(int v) { int d = I32(v, 0x28) - I32(g_playerRider, 0x28); return (d < 0 ? -d : d) >> 12; }
static int g_tzRe;   /* this shot is from the arm already out (user 2026-12-23 "if the gun is fired again it shouldnt re-animate the arm raising again if the arm is already stretched out") */
/* the kick, tick n of it: up in small steps and down again (user 2026-12-23 "the recoil animation might be too extreme ... something you can do inbetween the frames"): 2..4 = the arm bent a
   little, more, most (ddraw\hdrider.inc HR_KICK), 5 = over, the arm out again */
static int KickMid(int n)
{   static const char flare[8] = { 3, 4, 4, 3, 3, 2, 2, 2 }, ball[5] = { 3, 4, 3, 2, 2 }, shot[6] = { 4, 4, 4, 3, 3, 2 }, taser[4] = { 2, 3, 3, 2 }; int k = RANGED_KICK; return n >= k && n < k + RANGED_LOAD ? 6 + n - k : n < 0 || n >= k ? 5 : k == 6 ? shot[n] : k == 8 ? flare[n] : k == 4 ? taser[n] : k == 2 ? 5 : ball[n]; }
static unsigned g_low;
static unsigned g_uzGo;    /* the Uzi's arm on its way out since (+ 1), its first shot to come */
#define UZ_RATE 6                    /* ticks from shot to shot: ten a second, two pellets each (user 2026-12-26 "reduce the rate of fire by half from the uzi please and increase the pellets by 2"; 3 and one before) */
#define UZ_FLY 3                     /* its flight at most */
static int g_shotN = 1;              /* pellets that land with this shot (ShotHit) */
#define UZ_DOWN 9                    /* ticks after the last shot: the arm down */
static int RangedMid(void)   /* 1 = the arm that fires is half way out or back, 2..4 = the gun kicks, 5 = out again after it */
{   int st, left; static unsigned backT; static int backV;   /* (backT: on its way back - or kicking, the last pose of a gun - since, backV which; until the picture is another pose's: the punch's last frame shows the arm out for a tick more) */
    if (g_low && g_uzRel && g_tzT) { backT = 0; return 1; }   /* (put down to reload) */
    if (backT && RaceT() + 1 >= backT && RaceT() + 1 - backT < RANGED_BACK + RANGED_KICK + 3 && (!g_tzT || g_tzT <= backT)) return backV == 1 ? 1 : KickMid((int)(RaceT() + 1 - backT));
    if (g_low && g_tzT) return 1;   /* (lowered without a shot) */
    backT = 0; if (!g_tzT || !g_playerRider || !I32(g_playerRider, 0x2fc)) return 0;
    st = I32(g_playerRider, 0x2fc) + 0x70; if ((*(unsigned char *)(st + 0x10) != 22 && *(unsigned char *)(st + 0x10) != 23) || *(char *)(st + 0x11) != 2 || I32(st, 0x14) == -1) return 0;
    left = I32(st, 0x14) - (int)RaceT(); if (left <= RANGED_BACK + RANGED_KICK) { backT = RaceT() + 1; backV = RANGED_KICK ? 2 : 1; return backV == 1 ? 1 : KickMid(0); }
    return !g_tzRe && left > RANGED_BACK + RANGED_KICK + RANGED_ARM; }
/* who the secondary weapon is aimed at (user 2026-12-24 "secondary attack button is a hold down button to prime it and fire to release ... it should show the target its aiming for with a
   reticle ... if there is no reticle then it shouldnt do anything ... an easy limited assist ... if theres no hostile targets on either side of the rider then it should allow you to target
   people in front of you").  AimZone: 1 = he is to the player's side (as far across as the weapon reaches, RrRangedDef.side), 2 = ahead, in a cone 35 degrees either way, AimFar along the
   road; 0 = neither, a wingman, off his bike, on a split's other road.  wide: a little more of everything - for the one already aimed at.  Along the road 0x10 = 0x1000 across */
#define ATKBY_TICKS 90
#define ATKBY_AWAY  0xc0                    /* one who attacks him: so far ahead or behind at most */
#define AIM_BACK    0x60                    /* anybody else: so far behind at most, and "level" ahead */
#define AimFar(w)   (RraRng(w)->side * ((w) == RRA_TASER ? 12 : 24))
static int g_atkBy; static unsigned g_atkByT;   /* the rider whose blow reached the player last (hit, blocked or parried), when + 1 */
void rr_ArsenalAttackedBy(int a) { g_atkBy = a; g_atkByT = RaceT() + 1; }   /* ai.c rr_AiAttackResolve */
static int AimZone(int w, int o, int wide)
{   int RrWingBike(int b); int p = g_playerRider, dz, ax, dy, h = 0, hp = 0, thrown = w == RRA_STARS || w == RRA_BO;
    if (!o || o == p || !I32(o, 0x2fc) || I32(o, 0x2f4) != 0 || RrWingBike(o)) return 0;
    if ((unsigned)I32(p, 0x2c) >= 0x10000u) hp = *(unsigned char *)(I32(p, 0x2c) + 0x36) & 3;
    if ((unsigned)I32(o, 0x2c) >= 0x10000u) h = *(unsigned char *)(I32(o, 0x2c) + 0x36) & 3;
    if (hp + h == 3 && hp && h) return 0;   /* (a split's other road) */
    dz = I32(o, 0x1c) - I32(p, 0x1c); ax = I32(o, 0x28) - I32(p, 0x28); if (ax < 0) ax = -ax; ax >>= 8;
    dy = I32(o, 0x20) - I32(p, 0x20); if (dy < 0) dy = -dy;
    if (dz < (wide ? -ATKBY_AWAY : -AIM_BACK) || dz > 0x4000 || dy > 0x3000 + (dz > 0 ? dz * 0x30 : 0)) return 0;   /* (ahead the road may climb or fall) */
    if (thrown && dz > (wide ? ATKBY_AWAY : AIM_BACK)) return 0;   /* (level with him, not ahead at an angle either: user 2026-12-26 "only left or right") */   /* (thrown to the left or the right only, never ahead: user 2026-12-24 "shurikens and bo-shurikens can only be aimed left or right") */
    if (!thrown && dz > AIM_BACK && ax * 10 <= dz * (wide ? 9 : 7)) return dz <= AimFar(w) + (wide ? 0x60 : 0) ? 2 : 0;
    return ax <= RraRng(w)->side * 16 + (wide ? 0x20 : 0) ? 1 : 0; }
/* the best one: to the side first - whoever swings at the player now, then whose blow reached him last, then the nearest -, and only with nobody there the one ahead nearest the line he
   rides; 0 = nobody.  *cls: 0 swinging at him, 1 hit him last, 2 to the side, 3 ahead */
static int AimPick(int w, int *cls)
{   extern int rr_assBike[2]; int i, n = RrFieldN(), p = g_playerRider, best = 0, bs = 0x7fffffff, why = 9;
    for (i = 1; i < n + 2; i++) { int o = i < n ? RrRiderAt(i) : rr_assBike[i - n], own, dz, ax, md, k, z, s;
        if (!(z = AimZone(w, o, 1))) continue;
        own = I32(o, 0x2fc); dz = I32(o, 0x1c) - I32(p, 0x1c); ax = I32(o, 0x28) - I32(p, 0x28); if (ax < 0) ax = -ax; ax >>= 8; md = *(unsigned char *)(own + 0x80);
        if (z == 1 && dz < ATKBY_AWAY && md >= 10 && md <= 27 && I32(own, 0x1d8) && I32(I32(own, 0x1d8), 0x168) == p) k = 0;
        else if (z == 1 && dz < ATKBY_AWAY && o == g_atkBy && g_atkByT && RaceT() + 1 - g_atkByT < ATKBY_TICKS) k = 1;
        else if (!(z = AimZone(w, o, 0))) continue;
        else k = z == 1 ? 2 : 3;
        s = k == 3 ? dz + 2 * ax : ax + (dz < 0 ? -dz : dz);
        if (k < why || (k == why && s < bs)) { best = o; bs = s; why = k; } }
    *cls = why; return best; }
/* the arm: g_aimT the button held, somebody aimed at (since + 1; 0 = not aiming), g_aimRel let go - it fires as soon as the arm is there -, g_aimObj / g_aimRec / g_aimCls who and why, since
   g_aimAcq, g_aimLost ticks without anybody; g_aimStep how far round the arm is: 0 out to the side .. 9 straight ahead,
   10 degrees each; g_low the arm lowered again without a shot (since + 1) */
static unsigned g_aimT, g_aimAcq, g_low; static int g_aimRel, g_aimObj, g_aimRec, g_aimCls, g_aimLost, g_aimStep;
static int AimStill(int o, int rec) { return o && rec && I32(o, 0x2fc) == rec && I32(o, 0x2f4) == 0; }
static int g_lockObj, g_lockRec;   /* the target kept (AimNext) */
static void AimSet(int o, int cls)
{   static const char *const say[4] = { "swinging at him", "who hit him last", "beside him", "ahead" }; char m[160]; int p = g_playerRider;
    if (o != g_aimObj) { g_aimAcq = RaceT() + 1; sprintf(m, "race: aims at rider %d [%x], %s (%d ahead, %d across)", *(signed char *)(o + 0x328), o, say[cls & 3], I32(o, 0x1c) - I32(p, 0x1c), (I32(o, 0x28) - I32(p, 0x28)) >> 12); ArsLog(m); }
    g_aimObj = g_lockObj = o; g_aimRec = g_lockRec = I32(o, 0x2fc); g_aimCls = cls; }
/* the target, once set, is kept until he is out of range (user 2026-12-25 "when the target is set it shouldnt reset until the target is out of range"; until then one who swung at the player,
   or came up beside him, took his place): nobody else takes it, and the next shot goes to him too (AimNext) - till he is off his bike, out of reach for AIM_GRACE ticks, or given up with Block */
#define AIM_GRACE 5
static int AimNext(int w, int *cls)   /* who a new aim goes to: the last one while he is in range, else AimPick's */
{   int z; if (AimStill(g_lockObj, g_lockRec) && (z = AimZone(w, g_lockObj, 1)) != 0) { *cls = z == 1 ? 2 : 3; return g_lockObj; }
    return AimPick(w, cls); }
static void AimTrack(int w)   /* every tick the button is held */
{   int cls, v, z = AimStill(g_aimObj, g_aimRec) ? AimZone(w, g_aimObj, 1) : 0;
    if (z) { g_aimLost = 0; g_aimCls = z == 1 ? 2 : 3; return; }
    if (AimStill(g_aimObj, g_aimRec) && g_aimLost < AIM_GRACE) { g_aimLost++; return; }
    if ((v = AimPick(w, &cls)) != 0) { AimSet(v, cls); g_aimLost = 0; } else g_aimLost++; }
static void AimSwing(void)   /* the arm turned to him, a step a tick */
{   static const int tn[9] = { 87, 268, 466, 700, 1000, 1428, 2144, 3732, 11430 };   /* (tangents of 5, 15 .. 85 degrees, x 1000) */ int k = 0, dz, ax;
    if (!AimStill(g_aimObj, g_aimRec)) return;
    if (RangedW() == RRA_STARS || RangedW() == RRA_BO) { g_aimStep = 0; return; }   /* (thrown: out to the side) */
    dz = I32(g_aimObj, 0x1c) - I32(g_playerRider, 0x1c) - 0x20; ax = I32(g_aimObj, 0x28) - I32(g_playerRider, 0x28); if (ax < 0) ax = -ax; ax >>= 8;
    if (dz > 0) while (k < 9 && dz * 1000 >= ax * tn[k]) k++;
    if (k > g_aimStep) g_aimStep++; else if (k < g_aimStep) g_aimStep--; }
static int AimRight(int right)   /* which arm: the one on his side; for one almost straight ahead the arm already out */
{   int d = (I32(g_aimObj, 0x28) - I32(g_playerRider, 0x28)) >> 8; return d > (right ? -0x18 : 0x18) ? 1 : d < (right ? -0x18 : 0x18) ? 0 : right; }
/* the player's block against a shot (user 2026-12-22 "These can all be blocked using the block button"): the guard up, past its raise time, no block's reaction playing */
static void GuardFx(int a, int b, int kind); static int BlockRaise(void); static int GuardCutPct(void); static void Stagger(int o, unsigned until);
int rr_ArsenalAiDefend(int a, int b, int kick); void rr_ArsenalResolveBegin(void);
int rr_PoliceLevel(void);
static struct { int bike, n, dir, thrown, hit, fly, lat, uz, left, blk; unsigned aim, next, shot; } g_as[2];
/* ... on level 5 an Uzi in their place (user 2027-01-01 "make the level 5 assassins carry uzi's but they only shoot once they are side by side with the player"): beside the player
   (RRA_BESIDE along, AUZ_NEAR .. AUZ_SIDE across) the arm comes out, AUZ_WIND ticks later a burst of AUZ_BURST shots, one every UZ_RATE; the two no longer side by side, the burst stops at once.
   A guard held up stops the whole burst.  Nearer than AUZ_NEAR the katana.  Test switches RR_ASUZI=1 on every level, RR_ASUZI=0 (the spikes) */
#define AUZ_LEVEL 4
#define AUZ_WIND  18
#define AUZ_BURST 10
#define AUZ_GAP   200
#define AUZ_SIDE  (RRA_SCREEN / 3)
#define AUZ_NEAR  7   /* the katana's reach (ai.c RidersAlongside: under 7 x 0x1000 across; user 2027-01-02 "the assassin should only use the weapon if they are too far to use melee"): in it no shot is fired, a burst going on ends and the katana is his again */
static int AssUzi(void) { static int v = -2; if (v == -2) { char e[4]; v = GetEnvironmentVariableA("RR_ASUZI", e, sizeof e) > 0 ? e[0] != '0' : -1; } return v >= 0 ? v : rr_PoliceLevel() >= AUZ_LEVEL; }
static int g_asBurst;   /* (1 + k: a shot of assassin k's burst is landing - ShotHit) */
static int ShotBlockedByPlayer(int a, int v)
{   unsigned t = RaceT();
    if (g_asBurst && g_guardHeld && g_as[g_asBurst - 1].blk) return 1;   /* (the burst he is already holding off) */
    if (!g_guardHeld || GuardBroken() || (g_guardDownT && t + 1 - g_guardDownT < (unsigned)BlockRaise())) return 0;
    if (g_asBurst) g_as[g_asBurst - 1].blk = 1;
    GuardFx(a, v, 1); g_guardFxT = t + 1; g_guardFxKind = 1; g_guardBrokenT = t + RRA_BLOCK_LOCK; g_guardLockBy = a; return 1; }
/* a shot of ranged weapon w by rider object a lands on rider object v: a blow of the weapon's percent of a club's (ai.c RiderHitBonus), a flinch, a little speed gone; the flare
   gun puts him off his bike, the taser stuns him (ZapStart).  Blocked - the player's block key; a rival tries as he does a blow, the more often the higher the level (rr_ArsenalAiDefend) -:
   a thrown weapon or a ball lands cut as a blocked blow (with arm guards nothing lands: user "the arm guards can nullify thrown weapons too when blocking"); the taser and
   the flare gun "cannot be fully blocked": he keeps his seat, but RrRangedDef.blk percent of the damage lands and he is slowed and dazed */
RR_DATA(int, tbl_aiThrottleByClass);
/* a rider hit by the taser (user 2026-12-23 "the rider should not fall off the bike after being tazered they should just lose control for 5 seconds and with electricity effect on them. they might veer
   slowly left or right but the longer they are stunned the more they steer"; "if they get hit while stunned its double damage by someone else"): ZAP_TICKS with no steering, no swing and no
   block of his own (rr_ArsenalStaggered), his speed kept, drifting to one side - hardly at first, harder and harder.  What he then runs into may still have him off */
static int ZapAge(int o)   /* race ticks since rider object o was stunned, -1 = he is not */
{   int i; unsigned t = RaceT(); if (!o) return -1;
    for (i = 0; i < ZAP_N; i++) if (g_zap[i].obj == o && t >= g_zap[i].from && t < g_zap[i].from + ZAP_TICKS && I32(o, 0x2fc) == g_zap[i].rec && I32(o, 0x2f4) == 0) return (int)(t - g_zap[i].from);
    return -1; }
static void ZapStart(int o)
{   int i, k = 0; unsigned t = RaceT();
    for (i = 0; i < ZAP_N; i++) if (g_zap[i].from < g_zap[k].from || !g_zap[i].obj) k = i;   /* (a free place, else the oldest) */
    for (i = 0; i < ZAP_N; i++) if (g_zap[i].obj == o) k = i;
    g_zap[k].obj = o; g_zap[k].rec = I32(o, 0x2fc); g_zap[k].from = t; g_zap[k].blow = 0; g_zap[k].hp = -1; g_zap[k].spd = I32(o, 0xec); g_zap[k].dir = ((t * 2654435761u) >> 13) & 1 ? 1 : -1; }   /* (which way: by chance, not from the game's own random numbers) */
/* ai.c rr_AiAttackResolve: a rider in the pained pose cannot be struck, the game's rule - a stunned one, who keeps that pose, can: once every half second (1) */
int rr_ArsenalStunOpen(int o)
{   int i; if (o && o == g_ripObj && RaceT() < g_ripEndT) return 1;   /* (parried, reeling in the pained pose: the player's one follow-up lands - it closes the opening) */
    if (ZapAge(o) < 0) return 0;
    for (i = 0; i < ZAP_N; i++) if (g_zap[i].obj == o) return !g_zap[i].blow || RaceT() + 1 >= g_zap[i].blow + 15;
    return 0; }
static void ZapPain(int o, int a)   /* the pained pose, seen from behind (animation 9, a blow's), held while he is stunned (user 2026-12-23 "while electrocuted can you show the rider in pain state") */
{   int st = I32(o, 0x2fc) + 0x70, fr;
    if (a >= ZAP_TICKS - 4) return;   /* (let go: the rest of the animation, back to riding) */
    if (*(unsigned char *)(st + 0x10) != 9) { AnimModeWithFallback(st, 9); return; }
    fr = *(char *)(st + 0x11);
    if (fr >= 1 && I32(st, 0x14) != -1 && I32(st, 0x14) <= (int)RaceT() + 1) { *(char *)(st + 0x11) = 0; I32(st, 0x14) = (int)RaceT() + 10; }   /* (its two pictures over and over, no riding pose between) */
}
#define ZAP_DRAIN 0    /* percent of his full health the current takes over the whole stun (15, user 2026-12-23 "while being electrocuted also lose abit of health"; none since 2026-12-26 "it doesnt hurt players") */
#define ZAP_FLOOR 10   /* ... but never the last tenth: it does not put him off his bike by itself */
static void ZapDrain(int k, int a)
{   int h = I32(g_zap[k].rec, 0x1e0), full, cur, lose, lo; if (!h) return;
    full = I32(h, 0x34); cur = I32(h, 0x3c); lo = full / 100 * ZAP_FLOOR; lose = full / 100 * ZAP_DRAIN; lose = lose * (a + 1) / ZAP_TICKS - lose * a / ZAP_TICKS;
    if (g_zap[k].hp >= 0 && cur > g_zap[k].hp && cur - g_zap[k].hp < full / 20) cur = g_zap[k].hp;   /* (no recovery meanwhile; a medikit's jump stays) */
    if (cur > lo) { if (lose > cur - lo) lose = cur - lo; cur -= lose; I32(h, 0x38) -= lose; }   /* (for good: the cap he recovers to goes down by as much - user 2026-12-23 "health doesnt refill normally. we use medikits") */
    I32(h, 0x3c) = g_zap[k].hp = cur; }
static void ZapTick(void)
{   int i; static int lg = -1; if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_ZAPLOG", e, sizeof e) > 0; }
    if (lg && g_playerRider && RaceT() % 50 == 0) { int h = I32(I32(g_playerRider, 0x2fc), 0x1e0); char m[96]; if (h) { sprintf(m, "race: own health at %u: %d, cap %d of %d", RaceT(), I32(h, 0x3c), I32(h, 0x38), I32(h, 0x34)); ArsLog(m); } }
    for (i = 0; i < ZAP_N; i++) { int o = g_zap[i].obj, a, full, want, cur, step; char m[128];
        if (!o) continue;
        if ((a = ZapAge(o)) < 0) { g_zap[i].obj = 0; ArsLog(I32(o, 0x2f4) ? "race: the stunned rider is off his bike" : "race: the stunned rider has control again"); continue; }
        full = I32(o, 0x29c); want = g_zap[i].dir * (full / 100 * (5 + a * a * 24 / (ZAP_TICKS * ZAP_TICKS)));   /* (5 % of his full lean at first, 29 % at the end: twice as long as it was, or he is off the road long before) */
        cur = I32(o, 0x288); step = full / 60 + 1; cur = cur < want - step ? cur + step : cur > want + step ? cur - step : want;
        I32(o, 0x28c) = I32(o, 0x288); I32(o, 0x288) = cur; I32(o, 0xf0) = cur / 256 * I32(o, 0x2b0);
        ZapPain(o, a); ZapDrain(i, a);
        RiderLeanMode(o, I32(o, 0xec) < g_zap[i].spd);   /* (his hand stays on the throttle: the speed he had, so he is there to be seen and hit) */
        if (lg && a % 10 == 0) { sprintf(m, "race: stunned %d: across %d, lean %d of %d, speed %d, health %d of %d", a, I32(o, 0x28) >> 8, cur, full, I32(o, 0xec), I32(I32(g_zap[i].rec, 0x1e0), 0x3c), I32(I32(g_zap[i].rec, 0x1e0), 0x34)); ArsLog(m); } } }
static void Zap(float vol, int right, float sec)   /* the taser's crackle (rrdsound.dll RR_Zap - user 2026-12-23 "i need a electricity noise") */
{   static void (__stdcall *f)(float, float, float); static int init;
    if (!init) { HMODULE m = GetModuleHandleA("rrdsound.dll"); init = 1; f = m ? (void (__stdcall *)(float, float, float))GetProcAddress(m, "RR_Zap") : 0; }
    if (f) f(vol, right ? 0.7f : 0.3f, sec); }
static void GunShot(int w, int right)   /* the guns' shot (rrdsound.dll RR_Gun - user 2026-12-24 "like an actual gun shot"); a thrown weapon has none */
{   static void (__stdcall *f)(float, float, int); static int init;
    if (w != RRA_BEARING && w != RRA_FLARE && !RraPellet(w) && w >= 0) return;   /* (-1: the shotgun's pump, -2 the rifle's lever) */
    if (!init) { HMODULE m = GetModuleHandleA("rrdsound.dll"); init = 1; f = m ? (void (__stdcall *)(float, float, int))GetProcAddress(m, "RR_Gun") : 0; }
    if (f) f(w == RRA_FLARE ? 0.85f : w < 0 ? 0.70f : w == RRA_SHOTGUN ? 1.0f : w == RRA_UZI ? 0.50f : 0.95f, right ? 0.62f : 0.38f, w == -2 ? 5 : w < 0 ? 3 : w == RRA_SHOTGUN ? 2 : w == RRA_RIFLE ? 4 : w == RRA_UZI ? 6 : w == RRA_FLARE); }
static void Leather(int kind, int v, float vol)   /* a blow on rider v's leathers (rrdsound.dll RR_Leather): 0 a blade, 1 a ball bearing; quieter the further off he is, his side of the road */
{   static void (__stdcall *f)(float, float, int); static int init; int d = I32(v, 0x1c) - I32(g_playerRider, 0x1c), x = (I32(v, 0x28) - I32(g_playerRider, 0x28)) >> 8; float p;
    if (!init) { HMODULE m = GetModuleHandleA("rrdsound.dll"); init = 1; f = m ? (void (__stdcall *)(float, float, int))GetProcAddress(m, "RR_Leather") : 0; }
    if (d < 0) d = -d; vol *= 1.0f - (d > 3000 ? 3000 : d) / 3600.0f; p = 0.5f + x / 400.0f; if (p < 0.2f) p = 0.2f; if (p > 0.8f) p = 0.8f;
    if (f && d < 3000) { f(vol, v == g_playerRider ? 0.5f : p, kind); ArsLog(kind ? "race: a ball bearing on leather" : "race: a blade on leather"); } }
/* ai.c rr_AiAttackResolve: rider a's blow landed on b - an assassin's katana (or the player's own) not blocked: the blade's sound (user 2026-12-24), 1 = instead of the club's thud (rr_RiderHitBonus) */
int rr_bladeHit;
void rr_ArsenalBlade(int a, int b, int guard)
{   int RrAssassinBike(int b);
    rr_bladeHit = !guard && (RrAssassinBike(a) || (a == g_playerRider && BigGame() && g_arsenal.s.equipped == RRA_KATANA)) && I32(I32(a, 0x2fc), 0x1d4) == 1 && g_playerRider != 0;
    if (rr_bladeHit) Leather(0, b, 0.95f); }
/* a ball bearing does a fifth more than it did (user 2026-12-25 "a little bit more powerful ... maybe 20%").  A hit is only 2 or 3 points, so a plain +20 % is lost in the rounding or
   comes out as +50 %: the hit is worked out as before (BB_OLD under the table's figure), the fifth put on it and the rest of a point kept for the next one */
#define BB_OLD 7
/* the armour rider o wears, 0..5: the player's own; a rival's, an assassin's, a cop's by the race's level (arsenal_api.h RraRivalArm); a wingman's none here (his gang's upgrade: rr_ArsenalStrength).
   RivalPct: percent it takes off the player's and his wingmen's blows (a cop's better health by level is his: rider.c) */
static int ArmourOf(int o)
{   int RrWingBike(int b), rr_PoliceLevel(void);
    return !BigGame() || !o ? 0 : o == g_playerRider ? g_arsenal.s.vest : RrWingBike(o) ? 0 : RraRivalArm(rr_PoliceLevel()); }
static int RivalPct(int o) { int RrCopBike(int b); return !o || o == g_playerRider || RrCopBike(o) ? 0 : RraRivalPct(ArmourOf(o)); }
int rr_noBlood;   /* a pellet of a non-lethal gun lands: nobody bleeds (rider.c rr_RiderApplyHit) */
static int g_shotClose;   /* (test RR_SHOOTAI: as if beside him) */
static int g_bbRest[2];   /* hundredths of a point left over: [1] the player's shots, [0] everybody else's */
static void ShotHit(int w, int a, int v)
{   unsigned int __fastcall RiderCollide(int a1, int a2, int a3, int a4), __fastcall SfxEventQueue(int a1, int a2, int a3);
    const RrRangedDef *rd = RraRng(w); int me = a == g_playerRider, heavy = rd->blk >= 0, blk, pct = 100;
    int rec = I32(I32(a, 0x2fc), 0x1e0), base = ((I32(rec, 0x38) << 8) / I32(rec, 0x34)) * I32(rec, 0x30) >> 8, dmg, share = me && BigGame() ? RraShotBite(&g_arsenal.s, w, g_arsenal.s.dmgLv[w], ArmourOf(v)) : 0; char m[128];
    if (w == RRA_SHOTGUN && me && !g_shotClose) { int d = I32(v, 0x1c) - I32(a, 0x1c), x = Across(v); d = (d < 0 ? -d : d) / 16; pct = RraShotFall(w, d > x ? d : x); if (share >= 100 && pct < 100) share = share * pct / 100, pct = 100; }
    if (v == g_playerRider) blk = ShotBlockedByPlayer(a, v); else { blk = me && w != RRA_TASER && w != RRA_FLARE && rr_ArsenalAiDefend(a, v, 0);   /* (a rival cannot block the taser: user 2026-12-23; nor a flare: one shot, two against armour 5 - user 2026-12-26) */ rr_ArsenalResolveBegin(); }   /* (its cut is made here, not in the blow's own way) */
    if (!blk && ZapAge(v) >= 0) pct *= 2;   /* (stunned: double) */
    if (blk) pct = heavy ? pct * rd->blk / 100 : v == g_playerRider ? (g_arsenal.s.armGuards ? 0 : GuardCutPct()) : RRA_BLOCK_PCT;
    pct *= g_shotN;
    if (base < I32(rec, 0x30) / 2) base = I32(rec, 0x30) / 2;
    dmg = (*(int *)((char *)&tbl_aiThrottleByClass + 4) * base / 256) * ((me ? RraDamage(&g_arsenal.s, w) : g_rraWeapons[w].dmg) - (w == RRA_BEARING ? BB_OLD : 0)) / 100 * pct / 100; if (dmg < 1) dmg = pct ? 1 : 0;
    if (share) {   /* the player's: a share of the rider's full health, by his armour */
        int full = I32(I32(I32(v, 0x2fc), 0x1e0), 0x34); dmg = (full / 64 * share * pct / 100 + 99) / 100;
        if (w == RRA_UZI && dmg) { int q = dmg * RRA_UZI_DMG + g_bbRest[me]; dmg = q / 100; g_bbRest[me] = q % 100; if (dmg < 1) dmg = 1, g_bbRest[me] = 0; } }
    else if (g_asBurst) {   /* a pellet of an assassin's burst, in hundredths of a point: a block and the armour count in full (every one did 1 whatever he wore) */
        int q = *(int *)((char *)&tbl_aiThrottleByClass + 4) * base / 256 * g_rraWeapons[w].dmg * pct / 100 * RRA_UZI_DMG / 100 * (BigGame() ? 100 - RraVestPct(g_arsenal.s.vest) : 100) / 100 + g_bbRest[me];
        dmg = q / 100; g_bbRest[me] = q % 100; }
    else if (w == RRA_BEARING && dmg) { int q = dmg * 120 + g_bbRest[me]; dmg = q / 100; g_bbRest[me] = q % 100; }
    if (v == g_playerRider && BigGame() && !g_asBurst) { int k = 100 - RraVestPct(g_arsenal.s.vest); if (dmg) { dmg = (dmg * k + 50) / 100; if (dmg < 1) dmg = 1; } }   /* (armour: arsenal_api.h) */
    if (w == RRA_TASER) dmg = 0;   /* (it only stuns - user 2026-12-26 "it doesnt hurt players") */
    if (me) { rr_RulesHit(a, v); if (g_bountyOwn && I32(v, 0x2fc) == g_bountyOwn) g_bountyHitT = RaceT() + 1; }   /* (his doing: the bounty, the gangs) */
    if (w == RRA_BEARING || RraPellet(w)) Leather(1, v, blk ? 0.45f : 0.95f);
    if (w == RRA_STARS || w == RRA_BO) Leather(0, v, blk ? 0.45f : w == RRA_BO ? 1.0f : 0.85f);   /* (a shuriken or a bo-shuriken: a blade into leather, not the club's thud - user 2026-12-30 "replace the shuriken and boshuriken impact noise") */
    rr_noBlood = RraPellet(w);
    if (dmg) { if (!blk && w != RRA_BEARING && w != RRA_RIFLE && w != RRA_UZI && w != RRA_STARS && w != RRA_BO) SfxEventQueue(9, v + 0x1c, v + 0xec); RiderCollide(v, dmg, 0, 4); }
    if (w == RRA_TASER && !blk) { if (I32(v, 0x2f4) == 0) ZapStart(v); }
    else if (heavy && !blk && (!share || share >= 100) && I32(v, 0x2f4) == 0) RiderCollide(v, 0x2000000, 0, 2);
    rr_noBlood = 0;
    if (dmg && I32(v, 0x2f4) == 0 && (w != RRA_TASER || blk)) {
        int cut = heavy ? 900 : g_asBurst ? 60 : 300;   /* (an assassin's burst: ten of them in a second) */ if (I32(v, 0xec) > 2 * cut) I32(v, 0xec) -= cut;
        if (heavy && v != g_playerRider) Stagger(v, RaceT() + 20); }
    { int vr = I32(I32(v, 0x2fc), 0x1e0); sprintf(m, "race: %s hit rider %d for %d%s%s, health %d of %d", g_rraWeapons[w].name, *(signed char *)(v + 0x328), dmg, blk ? ", blocked" : "", I32(v, 0x2f4) ? ", off his bike" : "", I32(vr, 0x3c) >> 6, I32(vr, 0x34) >> 6); } ArsLog(m); }
/* player_control.c: the arm is out with the taser - no blow of the game's own is dealt */
int rr_ArsenalTasing(void) { return g_tzT != 0; }
int rr_ArsenalReloading(void) { return g_uzRel != 0 && g_taserCh > 0 && RangedW() == RRA_UZI; }   /* the Uzi's reload, its gun seen or not: no leaning (user 2026-12-28) */
/* the secondary weapon (user 2026-12-22 "make a key or button to use a tazer"; 2026-12-24 "a hold down button to prime it and fire to release"): its button held raises the arm at whoever
   AimPick finds - the punch's animation, 22 left / 23 right, kept in its arm-out frame (a gun) or with the arm drawn back (a thrown weapon) - and the arm follows him; let go, it fires, and the
   shot goes to him.  Nobody to aim at: nothing at all, no arm and no shot.  Parry / Block lowers the arm again without a shot */
static void RangedLower(int st, const char *why)
{   g_low = RaceT() + 1; g_aimT = 0; g_aimRel = 0; g_aimObj = 0; g_tzDone = 1; *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)RaceT() + 4; ArsLog(why); }
static void RangedTick(int self, int start)
{   static int was, spent, want, sw, sobj, sn; BYTE keys[256]; int w = RangedW(), down = 0, blk = 0, st = self + 0x70, md = *(unsigned char *)(st + 0x10), v, cls, thrown = w == RRA_STARS || w == RRA_BO; unsigned t = RaceT(); char m[128];
    unsigned int __fastcall AnimModeWithFallback(int a1, int a2);
    {   static int me = -1, vo, n; char e[4]; if (me < 0) { me = 0; if (GetEnvironmentVariableA("RR_SHOOTAI", e, sizeof e) > 0) { char *q = e; while (*q >= '0' && *q <= '9') me = me * 10 + *q++ - '0'; } }   /* (test switch RR_SHOOTAI=<weapon>: the player's shots land on one
                                                                    rival after another, one a second, and how many each took is logged) */
        if (RraRanged(me) && start) vo = n = 0;
        if (RraRanged(me) && t > 60 && t % (me == RRA_TASER || me == RRA_FLARE ? 60 : 20) == 0) { int RrWingBike(int b), i;
            #define SHOOTAI_NEAR(o) (I32(o, 0x2c) && I32(o, 0x1c) - I32(g_playerRider, 0x1c) < 0x1800 && I32(g_playerRider, 0x1c) - I32(o, 0x1c) < 0x800)   /* (a real shot's reach: a rider off the loaded road cannot be thrown off) */
            if (vo && (I32(vo, 0x2f4) || (n > 0 && !SHOOTAI_NEAR(vo)))) vo = 0;
            for (i = 0; !vo && i < RrFieldN(); i++) { int o = RrRiderAt(i); if (o && o != g_playerRider && !RrWingBike(o) && I32(o, 0x2f4) == 0 && SHOOTAI_NEAR(o) && I32(I32(I32(o, 0x2fc), 0x1e0), 0x3c) == I32(I32(I32(o, 0x2fc), 0x1e0), 0x34)) { static int seen[64], ns; int k; if (start) ns = 0;
                for (k = 0; k < ns && seen[k] != o; k++); if (k == ns && ns < 64) { seen[ns++] = o; vo = o; n = 0; } } }
            if (vo) { int h = I32(I32(I32(vo, 0x2fc), 0x1e0), 0x34) >> 6; { char e[4]; g_shotClose = GetEnvironmentVariableA("RR_SHOTFAR", e, sizeof e) == 0; } ShotHit(me, g_playerRider, vo); g_shotClose = 0; n++; if (I32(vo, 0x2f4)) { sprintf(m, "shootai: big game %d, armour %d, %s, rider %d (health %d) down after %d", BigGame(), ArmourOf(vo), g_rraWeapons[me].name, *(signed char *)(vo + 0x328), h, n); ArsLog(m); } } } }
    if (g_tzTest < 0) { char e[4]; g_tzTest = GetEnvironmentVariableA("RR_TASERTEST", e, sizeof e) > 0 ? e[0] - '0' : 0; }
    if (start) { g_taserCh = w ? RraRangedShots(&g_arsenal.s, w) : 0; g_ammoHits = g_ammoBacks = 0; g_ammoT = 0; g_stT = 0; g_atkBy = 0; g_atkByT = 0; g_stDir = g_stRec = 0; g_taserShotT = g_tzT = g_tzLast = g_tzNoT = 0; g_tzVictim = 0; was = spent = 1; want = 0;
        g_uzRel = g_uzGo = 0; g_aimT = g_low = 0; g_lockObj = g_lockRec = 0; g_aimObj = g_aimRec = g_aimRel = g_aimStep = 0; memset(g_zap, 0, sizeof g_zap); }
    ZapTick();
    if (g_stDir && g_stT && t + 1 >= g_stT + g_stFly) {   /* the shot arrives at the one it was aimed at */
        g_stDir = 0;
        if (AimStill(sobj, g_stRec)) { sprintf(m, "race: arrives after %d ticks, %d ahead, %d across", (int)(t + 1 - g_stT), I32(sobj, 0x1c) - I32(g_playerRider, 0x1c), Across(sobj)); ArsLog(m); g_shotN = sw == RRA_UZI && sn > 0 ? sn : 1; ShotHit(sw, g_playerRider, sobj); g_shotN = 1; }
        else ArsLog("race: the shot finds nobody (off his bike meanwhile)"); }
    {   static int me = -1; char e[4]; if (me < 0) { me = 0; if (GetEnvironmentVariableA("RR_SHOTATME", e, sizeof e) > 0) { char *q = e; while (*q >= '0' && *q <= '9') me = me * 10 + *q++ - '0'; } }   /* (test switch
                                                                    RR_SHOTATME=<weapon>: every 2 s - the taser 14 - a shot of it by the rider ahead lands on the player) */
        if (RraRanged(me) && t > 60 && t % (me == RRA_TASER ? 420 : 60) == 0 && I32(g_playerRider, 0x2f4) == 0 && RrRiderAt(1)) ShotHit(me, RrRiderAt(1) != g_playerRider ? RrRiderAt(1) : RrRiderAt(2), g_playerRider); }
    if (w && GetKeyboardState(keys)) { down = OwnKeyDown(keys, g_arsenal.taserKey); blk = OwnKeyDown(keys, (unsigned char)g_arsenal.blockKey); }
    { static int from = -1; if (from < 0) { char e[8]; from = 90; if (GetEnvironmentVariableA("RR_TASERFROM", e, sizeof e) > 0) { char *q = e; from = 0; while (*q >= '0' && *q <= '9') from = from * 10 + *q++ - '0'; } }   /* (RR_TASERFROM=<tick>: the test presses from then on) */
      if (g_tzTest && w && t > (unsigned)from && (g_tzTest == 3 || t % 60 < (g_tzTest == 2 ? 4u : 40u))) down = 1; }   /* (test switch RR_TASERTEST=1: the button held 40 ticks of every 60; 2: a tap every 60; 3: held all the time) */
    if (!down) spent = 0;
    if (g_tzT && (!w || I32(g_playerRider, 0x2f4) != 0 || (md != 22 && md != 23) || (!g_aimT && t + 1 - g_tzT > 45))) {   /* (over, or knocked out of it: his weapon back in hand) */
        g_tzT = g_aimT = g_low = g_uzGo = 0; g_aimRel = g_aimObj = 0; I32(self, 0x1d4) = I32(self, 0x1c8); }
    if (!w) return;
    if (g_uzRel) { unsigned a = t + 1 - g_uzRel;   /* the Uzi's reload */
        if (w != RRA_UZI || a > 1000) g_uzRel = 0;
        else if (a >= UZ_DOWN && a < UZ_LOAD && g_tzT && !g_low && (md == 22 || md == 23)) RangedLower(st, "race: the Uzi's clip is empty: put down to reload");
        else if ((a == RRA_UZI_EJ || a == UZ_IN || a == UZ_LOAD - 14) && g_taserCh > 0) GunShot(-2, md == 23);
        else if (a >= UZ_LOAD) { g_uzRel = 0; ArsLog("race: the Uzi reloaded");
            if (g_low && g_tzT && down && !blk && !spent && g_taserCh > 0 && (md == 22 || md == 23)) {   /* the button still held: up again and on, from where the arm is */
                int j; v = AimNext(w, &cls); g_aimObj = g_aimRec = 0; if (v) AimSet(v, cls); g_aimStep = v ? 0 : 9; for (j = 0; j < 9; j++) AimSwing();
                if (v && AimRight(md == 23) != (md == 23)) AnimModeWithFallback(st, md == 23 ? 22 : 23);
                g_tzT = g_uzGo = t + 1; g_aimT = 0; g_aimRel = g_aimLost = 0; g_tzDone = 1; g_tzRe = 0; g_low = 0; md = *(unsigned char *)(st + 0x10); *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + RANGED_OUT + RANGED_ARM + RANGED_KICK + RANGED_BACK; } }
        else if (g_low && g_tzT && g_taserCh > 0 && (md == 22 || md == 23)) {   /* the gun held low beside him while the new clip goes in (user 2026-12-28 "you need a way to bring the gun in or some way of showing the reload");
                                                                    a blow or a block: put away, the reload goes on */
            if (blk || (*(unsigned *)&rec_featureAccum1.g_inputBits & 0xe0)) { g_tzT = 0; g_low = 0; AnimModeWithFallback(st, 2); ArsLog("race: the reload out of sight (a blow or a block)"); }
            else { g_tzT = t + 1; *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + 4; } } }
    if (w == RRA_UZI && blk && g_tzT && !g_low) { spent = 1; g_uzGo = 0; g_lockObj = 0; RangedLower(st, "race: the Uzi lowered (block)"); }
    if (w == RRA_UZI && (down || g_uzGo) && !blk && !spent && g_tzT && !g_low && !g_uzRel && g_taserCh > 0 && !g_stDir && (g_uzGo ? t + 1 - g_uzGo >= RANGED_OUT + RANGED_AIM : g_stT && t + 1 - g_stT >= UZ_RATE) &&
        (md == 22 || md == 23) && *(char *)(st + 0x11) == 2 && I32(st, 0x14) != -1) {   /* automatic (user 2026-12-26 "the uzi is an automatic weapon so it fires constantly until the clip runs out"): "it should fire while you hold down
                                                                    the fire button"): one every UZ_RATE ticks while the button is held, the arm kept out - at whoever he aims at, the next one when that one is down, and with nobody there on the way it points */
        int r = md == 23, r2, d = RraRng(w)->speed * 3, dz; v = AimNext(w, &cls); g_uzGo = 0; if (!v) g_aimObj = 0;
        if (v) { AimSet(v, cls); g_aimLost = 0; if ((r2 = AimRight(r)) != r) { AnimModeWithFallback(st, r2 ? 23 : 22); md = *(unsigned char *)(st + 0x10); *(char *)(st + 0x11) = 2; } AimSwing();
            d = Across(v); dz = I32(v, 0x1c) - I32(g_playerRider, 0x1c); if (dz < 0) dz = -dz; if (dz / 16 > d) d = dz / 16; d -= RRA_HAND; if (d > RraRng(w)->speed * UZ_FLY) d = RraRng(w)->speed * UZ_FLY; }   /* (there before the next one leaves) */
        GunShot(w, md == 23); sn = g_taserCh % RRA_UZI_CLIP == 1 ? 1 : RRA_UZI_PELLETS; g_taserCh -= sn; if (g_taserCh % RRA_UZI_CLIP == 0) g_uzRel = t + 1;   /* (one left in the clip: that one) */
        g_tzT = g_tzLast = g_stT = t + 1; g_tzRe = 1; g_stDir = md == 23 ? 1 : -1; g_stRec = v ? g_aimRec : 1; sobj = v; sw = w; g_stFly = d > 0 ? (d + RraRng(w)->speed - 1) / RraRng(w)->speed : 1;   /* (record 1: nobody's) */
        I32(st, 0x14) = (int)t + RANGED_BACK + RANGED_KICK + UZ_RATE - UZ_FLY;
        sprintf(m, "race: Pepper Uzi fires on at tick %u, %s, %d ticks away, %d left", t, v ? "at a rider" : "at nobody", g_stFly, g_taserCh); ArsLog(m); }
    if (g_tzT && g_aimT) {   /* aiming */
        int el = (int)(t + 1 - g_aimT), fr = *(char *)(st + 0x11), r = md == 23, r2;
        if (!down) g_aimRel = 1;
        AimTrack(w); AimSwing();
        if (blk) { spent = 1; g_lockObj = 0; RangedLower(st, "race: the aim given up (block)"); }
        else if (g_aimLost > AIM_GRACE || (g_aimLost && g_aimRel)) RangedLower(st, "race: nobody to aim at any more: the arm down, no shot");
        else {
            if (!g_aimLost && (r2 = AimRight(r)) != r) {   /* he is on the other side now: the other arm */
                AnimModeWithFallback(st, r2 ? 23 : 22); md = *(unsigned char *)(st + 0x10); *(char *)(st + 0x11) = (char)(thrown ? (fr < 1 ? 0 : 1) : 2); if (!thrown || fr >= 1) I32(st, 0x14) = (int)t + 3; ArsLog(r2 ? "race: the right arm" : "race: the left arm"); }
            if (thrown) { if (fr == 1 && I32(st, 0x14) != -1) { if (g_aimRel) { g_aimT = 0; g_tzDone = 0; g_tzT = g_tzLast = t + 1; I32(st, 0x14) = (int)t; } else I32(st, 0x14) = (int)t + 3; } }
            else { int fl = RANGED_BACK + RANGED_KICK + RANGED_ARM, left = fl + RANGED_OUT - el; if (left < fl || g_tzRe) left = fl;
                if (g_aimRel && el >= RANGED_OUT + RANGED_AIM) { g_aimT = 0; g_tzDone = 0; g_tzT = g_tzLast = t + 1; left = fl - RANGED_AIM; }
                *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + left; } } }
    if (g_tzT && !g_aimT) AimSwing();
    if (g_tzT && !g_aimT && !g_low && !g_tzDone && (*(char *)(st + 0x11) > 2 || (*(char *)(st + 0x11) == 2 && I32(st, 0x14) != -1 && I32(st, 0x14) - (int)t <= RANGED_BACK + RANGED_KICK + RANGED_ARM - RANGED_AIM))) {
        v = g_aimObj; g_tzDone = 1;
        if (!AimStill(v, g_aimRec) || !AimZone(w, v, 1)) RangedLower(st, "race: he is gone: no shot");
        else if (RraRng(w)->speed) {   /* thrown or shot */
            int dz = I32(v, 0x1c) - I32(g_playerRider, 0x1c), d = Across(v); if (dz < 0) dz = -dz; if (dz / 16 > d) d = dz / 16; d -= RRA_HAND;
            GunShot(w, md == 23);
            g_taserCh--; g_stT = t + 1; g_stDir = md == 23 ? 1 : -1; g_stRec = g_aimRec; sobj = v; sw = w; g_stFly = d > 0 ? (d + RraRng(w)->speed - 1) / RraRng(w)->speed : 1;
            sprintf(m, "race: %s fired at rider %d (%s), arm step %d, %d ticks away, %d left", g_rraWeapons[w].name, *(signed char *)(v + 0x328), g_aimCls == 3 ? "ahead" : md == 23 ? "right" : "left", g_aimStep, g_stFly, g_taserCh); ArsLog(m); }
        else {
            Zap(0.85f, md == 23, 1.1f); g_taserCh--; g_taserShotT = t + 1; g_tzVictim = g_aimRec;
            sprintf(m, "race: taser, rider %d ahead, %d across, arm step %d, %d charges left", I32(v, 0x1c) - I32(g_playerRider, 0x1c), Across(v), g_aimStep, g_taserCh); ArsLog(m);
            ShotHit(w, g_playerRider, v); } }
    if (RANGED_LOAD) { static unsigned done; if (start) done = 0; if (g_stT && done != g_stT && RangedMid() == 6) { done = g_stT; GunShot(w == RRA_RIFLE ? -2 : -1, md == 23); ArsLog(w == RRA_RIFLE ? "race: the rifle spun" : "race: the shotgun pumped"); } }
    {   /* a gun again while the arm is still out after the last shot: aimed from there */
        int out = g_tzT && !g_aimT && !g_low && g_tzDone && RANGED_KICK && (md == 22 || md == 23) && *(char *)(st + 0x11) == 2 && I32(st, 0x14) != -1;
        if (!out || w == RRA_UZI) want = 0; else if (down && !was) want = 1;
        if (want && I32(st, 0x14) - (int)t <= RANGED_BACK - RANGED_LOAD && I32(g_playerRider, 0x2f4) == 0) { want = 0;
            if (g_taserCh <= 0) g_tzNoT = t + 1;
            else if ((v = AimNext(w, &cls)) != 0) { AimSet(v, cls); g_tzT = g_aimT = t + 1; g_aimRel = !down; g_aimLost = 0; g_tzRe = 1; ArsLog("race: again, the arm still out");
                I32(st, 0x14) = (int)t + RANGED_ARM + RANGED_KICK + RANGED_BACK; } } }
    if (down && !spent && !blk && !g_tzT && !g_uzRel && g_startCountdown <= 0 &&   /* (not on the grid before the start) */
        (!g_tzLast || t + 1 - g_tzLast >= (unsigned)(RANGED_GAP + (thrown ? 6 : 0))) && I32(g_playerRider, 0x2f4) == 0 && !(md >= 10 && md <= 27)) {
        if (g_taserCh <= 0) { if (!was) g_tzNoT = t + 1; }
        else if (w == RRA_UZI) {   /* the arm out and firing whether anybody is there or not (above): at him, else straight ahead */
            int j; v = AimNext(w, &cls); g_aimObj = g_aimRec = 0; if (v) AimSet(v, cls); g_aimStep = v ? 0 : 9; for (j = 0; j < 9; j++) AimSwing();
            g_tzT = g_uzGo = t + 1; g_aimT = 0; g_aimRel = g_aimLost = 0; g_tzDone = 1; g_tzRe = 0; g_low = 0; I32(self, 0x1d4) = 0;
            AnimModeWithFallback(st, !v || AimRight(I32(v, 0x28) > I32(g_playerRider, 0x28)) ? 23 : 22); *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + RANGED_OUT + RANGED_ARM + RANGED_KICK + RANGED_BACK; }
        else if ((v = AimNext(w, &cls)) != 0) {
            g_aimObj = 0; AimSet(v, cls); g_tzT = g_aimT = t + 1; g_aimRel = 0; g_aimLost = 0; g_aimStep = 0; { int j; for (j = 0; j < 9; j++) AimSwing(); }   /* (raised towards him at once) */ g_tzDone = 0; g_tzRe = 0; g_low = 0; I32(self, 0x1d4) = 0;
            AnimModeWithFallback(st, AimRight(I32(v, 0x28) > I32(g_playerRider, 0x28)) ? 23 : 22);
            if (!thrown && (*(unsigned char *)(st + 0x10) == 22 || *(unsigned char *)(st + 0x10) == 23)) {   /* a gun: straight to the stretched arm, no wind-up (user
                                                                    2026-12-22 "it should skip the wind up poses for the secondary if its a gun, if its a thrown weapon then keep") */
                *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + RANGED_OUT + RANGED_ARM + RANGED_KICK + RANGED_BACK; } } }
    was = down; }

/* the police's tasers (user 2026-12-24 "cops should use tazers after level 3, it should be on the level modifiers"): from level 4 on a police rider level with whoever he is after - the player
   or another - holds his arm out at him for COPTZ_AIM ticks (time to block, or to get away), then fires: the player's own taser, its stun and its block.  COPTZ_SHOTS a police rider,
   COPTZ_GAP ticks apart.  The punch's animation as the player's (22 left / 23 right), no blow of it dealt (ai.c: rr_ArsenalCopTasing) */
#define COPTZ_LEVEL 3
#define COPTZ_AIM   18
#define COPTZ_SHOTS 2
#define COPTZ_GAP   750
RR_DATA(int, g_copRider); extern int rr_cop2; int rr_PoliceLevel(void); int rr_RulesPoliceIgnore(void); int rr_ArsenalStaggered(int o); int RrCopBike(int b);
static struct { int bike, shots, dir, tgt, done, hit, pose; unsigned aim, next, shot; } g_ct[2];
/* the assassins' bo-shurikens (user 2026-12-24 "Should assassins throw bo-shurikens at you in races? - YES"): level with the player but out of the katana's reach one draws his arm back
   for ASTH_WIND ticks, the spike in his hand (time to block), then throws it straight across at the player - the shop's own weapon, its damage, its flight and its block (with arm guards
   a blocked one does nothing); never lethal as the katana.  ASTH_N an assassin, ASTH_GAP ticks apart.  The punch's animation (22 left / 23 right), no blow of it dealt */
#define ASTH_N    4
#define ASTH_WIND 14
#define ASTH_GAP  150
#define ASTH_NEAR 5                         /* nearer than this (x 0x1000 across) he uses the katana */
/* (g_as, the Uzi's figures: above ShotBlockedByPlayer) */
int rr_ArsenalCopTasing(int o) { return o && ((g_as[0].bike == o && g_as[0].aim) || (g_as[1].bike == o && g_as[1].aim) || (g_ct[0].bike == o && g_ct[0].aim) || (g_ct[1].bike == o && g_ct[1].aim)); }
static int CopReach(int c, int v, int along)
{   int d, a = 0, b = 0; if (!v || !I32(v, 0x2fc) || I32(v, 0x2f4) != 0) return 0;
    if ((unsigned)I32(c, 0x2c) >= 0x10000u) a = *(unsigned char *)(I32(c, 0x2c) + 0x36) & 3;
    if ((unsigned)I32(v, 0x2c) >= 0x10000u) b = *(unsigned char *)(I32(v, 0x2c) + 0x36) & 3;
    if (a + b == 3 && a && b) return 0;   /* (a split's other road) */
    d = I32(v, 0x1c) - I32(c, 0x1c); if (d < 0) d = -d; if (d >= along) return 0;
    d = I32(v, 0x20) - I32(c, 0x20); if (d < 0) d = -d; if (d > 0x3000) return 0;
    d = I32(v, 0x28) - I32(c, 0x28); if (d < 0) d = -d; return d <= RraRng(RRA_TASER)->side * 0x1000; }
static void CopTaserTick(int start)
{   int i; unsigned t = RaceT(); char m[320]; if (start) memset(g_ct, 0, sizeof g_ct);
    for (i = 0; i < 2; i++) { int b = i ? rr_cop2 : g_copRider, own, st, md, v, pl;
        if (b != g_ct[i].bike) { memset(&g_ct[i], 0, sizeof g_ct[i]); g_ct[i].bike = b; g_ct[i].shots = COPTZ_SHOTS; g_ct[i].next = t + 60; }
        if (!b || rr_PoliceLevel() < COPTZ_LEVEL || !(own = I32(b, 0x2fc))) continue;
        st = own + 0x70; md = *(unsigned char *)(st + 0x10);
        { static int lg = -1; char e[4]; if (lg < 0) lg = GetEnvironmentVariableA("RR_COPTZLOG", e, sizeof e) > 0;   /* (test switch RR_COPTZLOG=1: where he is, whom he is after) */
          if (lg && t % 15 == 0) { v = I32(own, 0x1d8) ? I32(I32(own, 0x1d8), 0x168) : 0; sprintf(m, "taser cop %d t=%u: down %d mode %d, player along %d side %d, after %s (along %d side %d), next %u shots %d reach %d stag %d zap %d plan %d hgt %d anims %x %x", i, t, I32(b, 0x2f4), md,
              I32(g_playerRider, 0x1c) - I32(b, 0x1c), I32(g_playerRider, 0x28) - I32(b, 0x28), !v ? "nobody" : v == g_playerRider ? "the player" : "a rider", v ? I32(v, 0x1c) - I32(b, 0x1c) : 0, v ? I32(v, 0x28) - I32(b, 0x28) : 0, g_ct[i].next, g_ct[i].shots, CopReach(b, v, RRA_BESIDE), rr_ArsenalStaggered(b), ZapAge(v), I32(own, 0x1d8) != 0, v ? I32(v, 0x20) - I32(b, 0x20) : 0,
              I32(own, 0x1c8), I32(own, 0x1d4)); ArsLog(m); }
          if (lg && t % 150 == 0) { int q, k = sprintf(m, "taser cop %d poses:", i); for (q = 9; q < 30; q++) { unsigned sl = *(unsigned *)(I32(st, 8) + q * 4); if (sl && *(int *)(sl + 0x10)) k += sprintf(m + k, " %d", q); } sprintf(m + k, ", left alone %d", rr_RulesPoliceIgnore()); ArsLog(m); } }
        if (g_ct[i].aim) {
            { static int lg = -1; char e[4]; if (lg < 0) lg = GetEnvironmentVariableA("RR_COPTZLOG", e, sizeof e) > 0; if (lg) { sprintf(m, "taser cop %d aim tick %d mode %d frame %d until %d", i, (int)(t + 1 - g_ct[i].aim), md, *(char *)(st + 0x11), I32(st, 0x14) - (int)t); ArsLog(m); } }
            if (I32(b, 0x2f4) == 0 && md != g_ct[i].pose && md <= 8 && g_ct[i].pose < 20 && t + 1 - g_ct[i].aim < COPTZ_AIM + 12) { AnimModeWithFallback(st, g_ct[i].pose); md = *(unsigned char *)(st + 0x10); }   /* (his riding pose: turned to him again) */
            if (I32(b, 0x2f4) != 0 || md != g_ct[i].pose || t + 1 - g_ct[i].aim > COPTZ_AIM + 14) { g_ct[i].aim = 0; I32(own, 0x1d4) = I32(own, 0x1c8); continue; }   /* (over, or knocked out of it) */
            if (g_ct[i].done || t + 1 - g_ct[i].aim < COPTZ_AIM) continue;
            v = g_ct[i].tgt; g_ct[i].done = 1; g_ct[i].shots--; g_ct[i].next = t + COPTZ_GAP;
            if (CopReach(b, v, RRA_BESIDE + 0x20) && (I32(v, 0x28) > I32(b, 0x28)) == (g_ct[i].dir > 0)) {
                g_ct[i].shot = t + 1; g_ct[i].hit = I32(v, 0x2fc); Zap(v == g_playerRider ? 0.85f : 0.4f, g_ct[i].dir < 0, 1.1f);
                sprintf(m, "race: a police taser hits %s, %d charges left", v == g_playerRider ? "the player" : "a rider", g_ct[i].shots); ArsLog(m); ShotHit(RRA_TASER, b, v); }
            else { Zap(0.3f, g_ct[i].dir < 0, 0.3f); ArsLog("race: a police taser missed"); }
            continue; }
        if (g_ct[i].shots <= 0 || t < g_ct[i].next || I32(b, 0x2f4) != 0 || (md >= 9 && md <= 27 && md != 16 && md != 17) || rr_ArsenalStaggered(b) || !(pl = I32(own, 0x1d8))) continue;   /* (16 / 17: riding beside him, ready to strike) */
        v = I32(pl, 0x168);
        if (!v || v == b || RrCopBike(v) || (v == g_playerRider && rr_RulesPoliceIgnore()) || !CopReach(b, v, RRA_BESIDE) || ZapAge(v) >= 0) continue;
        g_ct[i].tgt = v; g_ct[i].dir = I32(v, 0x28) > I32(b, 0x28) ? 1 : -1; g_ct[i].done = 0; I32(own, 0x1d4) = 0;
        g_ct[i].pose = g_ct[i].dir > 0 ? 23 : 22; AnimModeWithFallback(st, g_ct[i].pose);
        if (*(unsigned char *)(st + 0x10) != g_ct[i].pose) {   /* (the police's pictures have no punch: turned to him, as they ride beside a rider) */
            I32(own, 0x1d4) = I32(own, 0x1c8); g_ct[i].pose = g_ct[i].dir > 0 ? 17 : 16; if (*(unsigned char *)(st + 0x10) != g_ct[i].pose) continue; }
        g_ct[i].aim = t + 1; if (g_ct[i].pose >= 20) { *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + COPTZ_AIM + 12; }
        sprintf(m, "race: a police rider aims a taser %s at %s", g_ct[i].dir > 0 ? "right" : "left", v == g_playerRider ? "the player" : "a rider"); ArsLog(m); } }

static void AssThrowTick(int start)
{   extern int rr_assBike[2]; int rr_DuelPair(int a, int b); const RrRangedDef *rd = RraRng(RRA_BO); int i, p = g_playerRider; unsigned t = RaceT(); char m[160]; static int lg = -1;
    if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_ASTHLOG", e, sizeof e) > 0; }   /* (test switch RR_ASTHLOG=1: where he is) */
    static int nd = -1; if (nd < 0) { char e[4]; nd = GetEnvironmentVariableA("RR_NODARTS", e, sizeof e) > 0; }   /* (test switch RR_NODARTS=1: the katana only) */
    if (start) memset(g_as, 0, sizeof g_as);
    for (i = 0; i < 2; i++) { int b = rr_assBike[i], own, st, md, lat, k;
        if (b != g_as[i].bike) { memset(&g_as[i], 0, sizeof g_as[i]); g_as[i].bike = b; g_as[i].n = nd ? 0 : ASTH_N; g_as[i].next = t + 45 + i * 60; }
        if (!b || !p || !(own = I32(b, 0x2fc))) continue;
        st = own + 0x70; md = *(unsigned char *)(st + 0x10); lat = I32(p, 0x28) - I32(b, 0x28); k = (lat < 0 ? -lat : lat) >> 12;
        g_as[i].uz = !nd && AssUzi();
        if (g_as[i].uz) {   /* the Uzi */
            int beside = CopReach(b, p, RRA_BESIDE + (g_as[i].aim ? 0x20 : 0)) && k >= AUZ_NEAR && k <= AUZ_SIDE && (!g_as[i].aim || (lat > 0) == (g_as[i].dir > 0));
            if (lg && t % 15 == 0) { sprintf(m, "ass %d t=%u: uzi, down %d mode %d frame %d, player along %d across %d, beside %d, left %d", i, t, I32(b, 0x2f4), md, *(char *)(st + 0x11), I32(p, 0x1c) - I32(b, 0x1c), lat >> 12, beside, g_as[i].left); ArsLog(m); }
            if (g_as[i].aim) {
                if (I32(b, 0x2f4) != 0 || (md != 22 && md != 23) || rr_ArsenalStaggered(b) || !beside || (!g_as[i].left && t + 1 - g_as[i].shot > 8)) {   /* (over, no longer side by side, or knocked out of it) */
                    if (g_as[i].left) { sprintf(m, "race: an assassin's Uzi stops: %s, %d shots unfired, player along %d across %d", k < AUZ_NEAR ? "near enough for the katana" : !beside ? "not side by side" : "knocked out of it", g_as[i].left, I32(p, 0x1c) - I32(b, 0x1c), k); ArsLog(m); }
                    g_as[i].next = t + (g_as[i].left == AUZ_BURST ? 40 : g_as[i].left > AUZ_BURST / 2 ? 90 : AUZ_GAP + (t * 7u + i * 31u) % 90u); g_as[i].aim = 0; g_as[i].left = 0; I32(own, 0x1d4) = I32(own, 0x1c8); I32(st, 0x14) = (int)t; continue; }
                *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + 8;   /* (the arm stays out) */
                g_as[i].lat = k;
                if (g_as[i].left && t + 1 - g_as[i].aim >= AUZ_WIND && (!g_as[i].shot || t + 1 - g_as[i].shot >= UZ_RATE)) {
                    g_as[i].left--; g_as[i].shot = t + 1; g_as[i].hit = 1; g_as[i].fly = 2; GunShot(RRA_UZI, g_as[i].dir < 0);
                    sprintf(m, "race: an assassin's Uzi fires, %d left, player along %d across %d", g_as[i].left, I32(p, 0x1c) - I32(b, 0x1c), k); ArsLog(m);
                    g_asBurst = 1 + i; ShotHit(RRA_UZI, b, p); g_asBurst = 0; if (rr_assBike[i] != b) continue; }
                continue; }
            if (!beside || t < g_as[i].next || I32(b, 0x2f4) != 0 || (md >= 9 && md <= 27 && md != 16 && md != 17) || rr_ArsenalStaggered(b) || rr_DuelPair(b, p)) continue;
            g_as[i].dir = lat > 0 ? 1 : -1; I32(own, 0x1d4) = 0; AnimModeWithFallback(st, g_as[i].dir > 0 ? 23 : 22);
            if (*(unsigned char *)(st + 0x10) != 22 && *(unsigned char *)(st + 0x10) != 23) { I32(own, 0x1d4) = I32(own, 0x1c8); g_as[i].next = t + 30; continue; }
            *(char *)(st + 0x11) = 2; I32(st, 0x14) = (int)t + 8; g_as[i].aim = t + 1; g_as[i].left = AUZ_BURST; g_as[i].shot = 0; g_as[i].blk = 0; g_as[i].lat = k; ArsLog("race: an assassin points an Uzi at the player"); continue; }
        if (lg && t % 15 == 0) { sprintf(m, "ass %d t=%u: down %d mode %d frame %d, player along %d across %d, %d left", i, t, I32(b, 0x2f4), md, *(char *)(st + 0x11), I32(p, 0x1c) - I32(b, 0x1c), lat >> 12, g_as[i].n); ArsLog(m); }
        if (g_as[i].shot && !g_as[i].hit && t + 1 > g_as[i].shot && (int)(t + 1 - g_as[i].shot) <= g_as[i].fly) {   /* in the air */
            int age = (int)(t + 1 - g_as[i].shot), d = RRA_HAND + rd->speed * age;
            if ((lat > 0) == (g_as[i].dir > 0) && k <= d && k >= d - rd->speed - 3 && CopReach(b, p, RRA_BESIDE + 0x20)) {
                g_as[i].hit = 1; g_as[i].fly = age; g_as[i].lat = k; ArsLog("race: an assassin's bo-shuriken finds the player"); ShotHit(RRA_BO, b, p); if (rr_assBike[i] != b) continue; }
            else if (age >= g_as[i].fly) ArsLog("race: an assassin's bo-shuriken missed"); }
        if (g_as[i].aim) {
            if (I32(b, 0x2f4) != 0 || (md != 22 && md != 23) || t + 1 - g_as[i].aim > 50) { g_as[i].aim = 0; I32(own, 0x1d4) = I32(own, 0x1c8); continue; }   /* (over, or knocked out of it: the katana again) */
            if (!g_as[i].thrown && *(char *)(st + 0x11) >= 2) { g_as[i].thrown = 1; g_as[i].n--; g_as[i].next = t + ASTH_GAP + (t * 7u + i * 31u) % 90u;
                g_as[i].shot = t + 1; g_as[i].hit = 0; g_as[i].lat = k; g_as[i].fly = (rd->side - RRA_HAND + rd->speed - 1) / rd->speed;
                sprintf(m, "race: an assassin throws a bo-shuriken %s, %d across, %d left", g_as[i].dir > 0 ? "right" : "left", k, g_as[i].n); ArsLog(m); }
            continue; }
        if (g_as[i].n <= 0 || t < g_as[i].next || I32(b, 0x2f4) != 0 || (md >= 9 && md <= 27 && md != 16 && md != 17) || k < ASTH_NEAR || k > rd->side - 2 || rr_ArsenalStaggered(b) || rr_DuelPair(b, p) || !CopReach(b, p, RRA_BESIDE)) continue;
        g_as[i].dir = lat > 0 ? 1 : -1; g_as[i].thrown = 0; I32(own, 0x1d4) = 0; AnimModeWithFallback(st, g_as[i].dir > 0 ? 23 : 22);
        if (*(unsigned char *)(st + 0x10) != 22 && *(unsigned char *)(st + 0x10) != 23) { I32(own, 0x1d4) = I32(own, 0x1c8); g_as[i].next = t + 30; continue; }
        g_as[i].aim = t + 1; I32(st, 0x14) = (int)t + ASTH_WIND; ArsLog("race: an assassin draws a bo-shuriken"); } }

static void AssThrowHud(RrCourseProgress *p)   /* (what the picture needs: ddraw\world3d.inc W3AssThrow) */
{   int i; unsigned t = RaceT() + 1; for (i = 0; i < 2; i++) { int b = g_as[i].bike, fly = g_as[i].shot && t >= g_as[i].shot && (int)(t - g_as[i].shot) < g_as[i].fly + 10;
        p->asThId[i] = b && ((g_as[i].aim && !g_as[i].thrown) || fly) ? (unsigned)I32(b, 0x2fc) : 0; p->asThTgt[i] = g_playerRider ? (unsigned)I32(g_playerRider, 0x2fc) : 0;
        p->asThGun[i] = b && g_as[i].uz && g_as[i].aim; if (g_as[i].uz) { p->asThId[i] = p->asThGun[i] ? (unsigned)I32(b, 0x2fc) : 0; fly = g_as[i].shot && t - g_as[i].shot < 12; }
        p->asThDir[i] = g_as[i].dir; p->asThAge[i] = fly && (g_as[i].uz || !g_as[i].aim || g_as[i].thrown) ? (int)(t - g_as[i].shot) : -1; p->asThFly[i] = g_as[i].fly; p->asThHit[i] = g_as[i].hit; p->asThLat[i] = g_as[i].lat; } }
static void CopTaserHud(RrCourseProgress *p)   /* (what the picture needs: ddraw\world3d.inc W3CopTaser) */
{   int i; unsigned t = RaceT() + 1; for (i = 0; i < 2; i++) {
        p->copTzId[i] = g_ct[i].aim && g_ct[i].bike && t >= g_ct[i].aim ? (unsigned)I32(g_ct[i].bike, 0x2fc) : 0; p->copTzDir[i] = g_ct[i].dir;
        p->copTzArm[i] = g_ct[i].bike && I32(g_ct[i].bike, 0x2f4) == 0 && rr_PoliceLevel() >= COPTZ_LEVEL && (g_ct[i].shots > 0 || g_ct[i].aim) ? (unsigned)I32(g_ct[i].bike, 0x2fc) : 0;
        p->copTzHit[i] = (unsigned)g_ct[i].hit; p->copTzAge[i] = g_ct[i].shot && t >= g_ct[i].shot && t - g_ct[i].shot < 45 ? (int)(t - g_ct[i].shot) : -1; } }
/* a blow of the player's with class cls landed: one with a pickpocketed weapon counts towards its end */
static int Carried(int cls);
static void StolenHit(int cls)
{   int w = Carried(cls); char m[80];
    if (w <= 0 || !(g_wpnStolen >> w & 1)) return;
    g_stolenHits[w]++; sprintf(m, "race: stolen %s: hit %d of %d", g_rraWeapons[w].name, g_stolenHits[w], g_stolenLife[w]); ArsLog(m); }
/* a pickpocketed weapon that has landed its last hit breaks (from the player's tick, not in the blow: that one still has its damage): out of his hand, what it took the place of back at hand, and it can be
   stolen again */
static void StolenBreak(void)
{   int w, i; char m[96];
    for (w = 1; w < RRA_N; w++) { if (!(g_wpnStolen >> w & 1) || g_stolenHits[w] < g_stolenLife[w]) continue;
        g_wpnStolen &= ~(1 << w); g_arsenal.s.owned &= (unsigned short)~(1 << w);
        for (i = 0; i < 2; i++) if (RraSlot(&g_arsenal.s, i) == w) { RraSlot(&g_arsenal.s, i) = 0; if (g_wpnHad[i] && !RraCarried(&g_arsenal.s, g_wpnHad[i])) RraSlot(&g_arsenal.s, i) = g_wpnHad[i]; }
        if (g_arsenal.s.equipped == w) g_arsenal.s.equipped = RraCarried(&g_arsenal.s, g_wpnHad[2]) ? g_wpnHad[2] : 0;   /* (what he had in his hand before - stolen bare-handed: his fists) */
        g_unsavedChanges = 1; WpnEvent(5, w);
        sprintf(m, "race: the stolen %s broke after %d hits, in hand %d, carried %d %d", g_rraWeapons[w].name, g_stolenHits[w], g_arsenal.s.equipped, RraSlot(&g_arsenal.s, 0), RraSlot(&g_arsenal.s, 1)); ArsLog(m); } }
/* every racing frame of the player (player_control.c; self = the player's rider record): at the race start and when the choice changes, the
   player's weapon class - in a Big Game the carried weapon's (bare knuckles = 0), else the shim's Esc choice (weapons.inc RR_PlayerWeapon:
   0 = the game's own, 1 = its club) */
void rr_ArsenalPlayerTick(int self)
{
    static int (__stdcall *pw)(void); static int init, last = -2, lastSelf; static unsigned lastT;
    unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime);
    int start = self != lastSelf || t < lastT, w;
    if (!init) { HMODULE m = GetModuleHandleA("rrddraw.dll"); init = 1; pw = m ? (int (__stdcall *)(void))GetProcAddress(m, "RR_PlayerWeapon") : 0; }
    if (start) RaceBegin();
    if (BigGame()) StolenBreak();
    if (BigGame()) w = g_rraWeapons[g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0].cls;
    else { w = pw ? pw() : 0; w = w == 0 ? -1 : w < 0 ? 0 : w; }   /* (0 the level's own: kept; -1 bare fists: class 0) */
    if (start || w != last) { if (w >= 0) { I32(self, 0x1c8) = w; I32(self, 0x1d4) = w; } last = w; lastSelf = self;
        if (BigGame()) { char b[96]; int e = g_arsenal.s.equipped; sprintf(b, "race: player carries %s (class %d, damage %d%%, reach %d)", RraName(&g_arsenal.s, e), w, RraDamage(&g_arsenal.s, e), RraReach(&g_arsenal.s, e)); ArsLog(b); } }
    lastT = t;
    {   /* the nitro wheelie (user, 2026-12-05 "possible to do a wheelie when nitro is used only temporarily or until the player tries to turn?"): a nitro shot
           (the bike's charges, g_hudFlashCount, one down) lifts the front for up to 2.5 s; steering (input bits 4 / 8) puts it down at once.  The game's
           own wheelie - its pulling-away pose, animation 4 (rider sprite 41 at the race start: user, "a sprite was already there to handle the wheelie?
           when you start a race it does a wheelie") - chosen by rider.c while g_wheelie is on.  Every race, every bike with nitro.  Test switch
           RR_WHEELIE=1: a wheelie every 6 s */
        static int lastCh, test = -1; static unsigned upT, downT;
        int ch = rec_hudScoreStep.g_hudFlashCount; unsigned in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
        if (test < 0) { char e[4]; test = GetEnvironmentVariableA("RR_WHEELIE", e, sizeof e) > 0 && e[0] == '1'; }
        if (start) upT = downT = 0;
        else if ((ch < lastCh && ch >= 0) || (test && t > 90 && t % 180 == 0)) { upT = t + 1; downT = t + 75; ArsLog("race: nitro wheelie"); }
        lastCh = ch;
        if (upT && (in & 0xc) && t + 1 > upT + 4) { if (downT > t) downT = t; }   /* (a turn: down - after the first few ticks of it) */
        if (upT && t >= downT) { upT = 0; ArsLog("race: wheelie down"); }
        g_wheelie = upT != 0;
    }
    AttackMix(self, start);
    if (BigGame() && g_arsenal.s.equipped == RRA_SHIELD) {
        /* the Stop Sign does not attack (user 2026-12-31 "can you make it so stop sign doesnt attack its just used for blocking and parrying. if you have anotehr weapon fixed it
           should use that to attack by default, or fallback to fists"; it was swung backhanded before): a swing or backhand key with it in his hand is dropped this tick and the
           other weapon at hand - else his fists - comes to hand (SignHand), so the blow starts with that one on the next */
        unsigned *in = (unsigned *)&rec_featureAccum1.g_inputBits;
        if (*in & 0xa0) { static int logged; *in &= ~0xa0u; g_arsenal.s.equipped = (unsigned char)SignHand(); if (logged < 3) { logged++; ArsLog("race: the Stop Sign put away for the blow"); } }
    }
    {   /* test switch RR_STEERLOG=1: the player's steering a tick - input, lean, place across, speed, animation mode */
        static int on = -1; char e[4], b[128]; if (on < 0) on = GetEnvironmentVariableA("RR_STEERLOG", e, sizeof e) > 0;
        if (on) { sprintf(b, "steer %u: in %x lean %d of %d across %d speed %d mode %d", t, *(unsigned *)&rec_featureAccum1.g_inputBits & 0x60f, I32(g_playerRider, 0x288), I32(g_playerRider, 0x29c), I32(g_playerRider, 0x28), I32(g_playerRider, 0xec), *(unsigned char *)(self + 0x80)); ArsLog(b); } }
    WeaponKeys(self, start);
    RangedTick(self, start);
    CopTaserTick(start);
    AssThrowTick(start);
    GuardTick();
    if (BigGame()) Supplies(self);
    rr_RulesTick();
}

/* the carried weapon when the player swings with class cls (-1: another weapon - a stolen one, a kick) */
static int Carried(int cls)
{
    int w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0;
    return BigGame() && cls == g_rraWeapons[w].cls ? w : -1;
}
static int Pct(int t, int pct) { return t / 100 * pct + t % 100 * pct / 100; }
/* ai.c rr_RiderHitBonus: the strength t of a hit by rider object a on b with class cls - dealt by the player: the carried weapon's damage (a kick:
   the boots' steel toes), +50 % on adrenaline; taken by the player: less by his armour, -50 % on adrenaline */
int rr_ArsenalStrength(int a, int b, int cls, int t)
{
    int RrWingBike(int b);
    int w;
    if (g_guardCut && b == g_playerRider) t = Pct(t, GuardCutPct());   /* (a blow blocked: rr_ArsenalDefend) */
    else if (g_guardCut && b && b == g_aiCutObj) t = Pct(t, RRA_BLOCK_PCT);   /* (a blow of the player's an opponent blocked: rr_ArsenalAiDefend) */
    if (a == g_playerRider && b && b == g_ripObj && RaceT() < g_ripEndT) {   /* the follow-up on a rider just parried: double damage, once */
        char m[64]; t = Pct(t, RRA_RIPOSTE_PCT); g_ripObj = 0; sprintf(m, "race: follow-up on a parried rider: %d%% damage", RRA_RIPOSTE_PCT); ArsLog(m); }
    if (a != b && ZapAge(b) >= 0) { int i; for (i = 0; i < ZAP_N; i++) if (g_zap[i].obj == b) g_zap[i].blow = RaceT() + 1; t = Pct(t, 200); ArsLog(a == g_playerRider ? "race: a blow on a stunned rider: double damage" : "race: another rider's blow on a stunned rider: double damage"); }
    if (!BigGame()) return t;
    if (a == g_playerRider) {
        if (cls == 3) t = Pct(t, 100 + 30 * g_arsenal.s.bootDmg);
        else if ((w = Carried(cls)) >= 0) { int t0 = t; t = Pct(t, RraDamage(&g_arsenal.s, w));
            if (w > 0 && g_wpnStolen >> w & 1) { char m[80]; int t1 = t; t = Pct(t, RRA_STOLEN_PCT); sprintf(m, "race: stolen weapon's blow: %d -> %d (base %d)", t1, t, t0); ArsLog(m); } }   /* (pickpocketed: twice as hard) */
        if (Adrenal()) t = Pct(t, 150);
    } else if (b == g_playerRider) {
        int RrAssassinBike(int b);
        t = Pct(t, 100 - RraVestPct(g_arsenal.s.vest));   /* body armour; from the armoured vest on a blade (an assassin's katana) cuts a third less again */
        if (g_arsenal.s.vest >= RRA_VEST_BLADE && RrAssassinBike(a)) t = Pct(t, 67);
        t = Pct(t, 100 - 8 * g_arsenal.s.pad2[2]);        /* bike armour (RraBikeArm): -8 % a level */
        if (Adrenal()) t = Pct(t, 50);
    } else if (BigGame() && RrWingBike(a)) {              /* the wingmen's weapons upgrade (user 2026-12-20): +15 % a level */
        t = Pct(t, 100 + 15 * RraWingWpn(&g_arsenal.s));
    }
    if (a == g_playerRider || RrWingBike(a)) t = Pct(t, 100 - RivalPct(b));   /* (the rivals' armour) */
    if (BigGame() && a != g_playerRider && b != g_playerRider && RrWingBike(b)) t = Pct(t, 100 - 12 * RraWingArm(&g_arsenal.s));   /* (and their armour: -12 % a level) */
    return t;
}
/* ai.c rr_AiAttackResolve, a sword blow (class 1 - not a punch or a kick) of rider object a that landed on the player (blocked or not - a parry returns before): an assassin's katana (user, 2026-12-20:
   "assassins are lethal without arm guards") - without arm guards it is lethal: the player's health emptied and he is thrown off (1; ai.c does it), else 0 */
int rr_ArsenalLethal(int a, int b)
{
    int RrAssassinBike(int b), rec;
    int rr_TdAssassins(void);   /* (rules.c: the Course Editor's "Assassins" - lethal there too, no arm guards in a test drive) */
    if (!(BigGame() || rr_TdAssassins()) || b != g_playerRider || !RrAssassinBike(a) || (BigGame() && (g_arsenal.s.armGuards || g_arsenal.s.vest >= RRA_VEST_BLADE))) return 0;   /* (arm guards or the armoured vest: the blade is just a hit) */
    if ((rec = I32(I32(b, 0x2fc), 0x1e0)) != 0) I32(rec, 0x3c) = 0;   /* (health now: none - full again when he is back on the bike) */
    ArsLog("race: an assassin's katana - lethal (no arm guards)");
    return 1;
}
/* ai.c rr_AiAttackResolve: the sideways shove v of a kick by rider object a (the boots' spring heels: +40 % a level; the
   player's without any: KICK_PLAIN percent - user 2027-01-02 "the kick without upgrades is kicking the bikers too far off that needs to be reduced by 30%") */
#define KICK_PLAIN 82   /* (the force: the distance falls faster - 70 took 45 % off it, 80 37 %, 84 24 %, measured with analysis\shop\kick_push.ps1) */
int rr_ArsenalPlainKick(int a)   /* a's kick is the player's, no spring heels (RR_OLDPLAINKICK=1: as before): KICK_PLAIN, else 0 */
{   static int old = -1; char e[4]; if (old < 0) old = GetEnvironmentVariableA("RR_OLDPLAINKICK", e, sizeof e) > 0;
    return !old && a == g_playerRider && !(BigGame() && g_arsenal.s.bootPush) ? KICK_PLAIN : 0; }
int rr_ArsenalKickPush(int a, int v)
{
    int lv = BigGame() ? g_arsenal.s.bootPush : 0;
    if (a != g_playerRider) return v;
    return lv ? Pct(v, 100 + 40 * lv) : rr_ArsenalPlainKick(a) ? Pct(v, KICK_PLAIN) : v;
}
/* render\anim_script.c: the hold (race ticks) of a step of animation script s - the player's swings (modes 10..27: chain, club, fists, kicks,
   tbl_laneSlotsA1/B1) last the carried weapon's swing percent longer or shorter (user, 2026-12-04: "pool cue (long but slow)") */
int rr_ArsenalSwingHold(int s, int hold)
{
    int own, mode, w, cls, pct;
    if (hold <= 0 || !BigGame() || !g_playerRider || !(own = I32(g_playerRider, 0x2fc)) || s != own + 0x70) return hold;   /* (the player's record: player_control.c self, st = self + 0x70) */
    mode = *(unsigned char *)(s + 0x10);
    if (g_tzT && (mode == 22 || mode == 23)) {   /* the ranged weapon (user 2026-12-22 "can you animate the arm coming out like a normal punch frame before the weapon is thrown or
                                                    fired"): the punch's two frames on the way out long enough to be seen, then the stretched arm - the shot leaves there (RangedTick) */
        int fr = *(char *)(s + 0x11);
        {   static int lg; if (lg < 8) { char b[80]; lg++; sprintf(b, "race: arm step %d (mode %d), %d ticks as a punch, tick %u", fr, mode, hold, RaceT()); ArsLog(b); } }
        return fr == 2 ? RANGED_ARM + RANGED_KICK + RANGED_BACK : 3; }
    if ((mode == 26 || mode == 27) && RraBootFast(&g_arsenal.s) < RRA_MAXLV) {   /* a kick: each step that much longer for every level of quick laces he has not got - with all of them, as it always was (arsenal_api.h) */
        static int lg; int h0 = hold; hold = (hold * (100 + RRA_BOOT_FAST_PCT * (RRA_MAXLV - RraBootFast(&g_arsenal.s))) + 50) / 100; if (hold <= h0) hold = h0 + 1;
        if (lg < 6) { char b[96]; lg++; sprintf(b, "race: kick step (mode %d) %d -> %d ticks (quick laces %d)", mode, h0, hold, RraBootFast(&g_arsenal.s)); ArsLog(b); }
        return hold; }
    if (mode < 10 || mode > 25) return hold;   /* (26, 27: kicks - the boots, not the weapon) */
    cls = I32(own, 0x1d4); w = Carried(cls);
    if (w < 0 || (pct = RraSwing(w)) == 100) return hold;
    {   static int logged; int h0 = hold;
        hold = (hold * pct + 50) / 100; if (hold < 1) hold = 1;
        if (logged < 6) { char b[96]; logged++; sprintf(b, "race: swing step (mode %d) %d -> %d ticks (%s, %d%%)", mode, h0, hold, g_rraWeapons[w].name, pct); ArsLog(b); } }
    return hold;
}

/* ai.c rr_RidersAlongside: the reach (x 0x1000 lateral units, the class's own = limit) of rider object a swinging class cls */
int rr_ArsenalReach(int a, int cls, int limit)
{
    int w;
    if (a != g_playerRider || (w = Carried(cls)) < 0) return limit * 0x1000;
    return RraReach(&g_arsenal.s, w) * 0x1000 / 10;
}

/* ---- block and parry (arsenal_api.h RRA_PARRY_TICKS ...): the block key (every race), a blow at the player turned in ai.c rr_AiAttackResolve, the
   attacker staggered (no swing, no steering: ai.c rr_AiAttackTick, rr_RiderSteerToRoad) ---- */
#define STAG_N 16
static struct { int obj; unsigned until; } g_stag[STAG_N];
static struct { int obj, rec, dir; unsigned from, until; } g_push[4];   /* the riders parried just now, driven off sideways (PushTick) */
static int Pushed(int o) { int i; for (i = 0; i < 4; i++) if (g_push[i].obj == o) return 1; return 0; }
static void PushTick(void);
static int g_shieldZaps;
static void GuardReset(void) { g_shieldZaps = 0; g_guardHeld = 0; g_guardDownT = 0; g_guardFxT = 0; g_guardFxKind = 0; g_guardCut = 0; memset(g_stag, 0, sizeof g_stag); memset(g_push, 0, sizeof g_push);
    g_guardBrokenT = 0; g_guardLockBy = 0; g_guardSide = -1; g_atkDownT = g_atkLastT = 0; g_atkPrev = 0; g_ripObj = 0; g_ripEndT = 0; g_bbRest[0] = g_bbRest[1] = 0; }
/* a parry can be had: not with the wrench (arsenal_api.h), and bare-handed (weapon class 0) only in arm guards (user 2026-12-21) */
static int CanParry(void)
{   int own = g_playerRider ? I32(g_playerRider, 0x2fc) : 0;
    if (BigGame() && g_arsenal.s.equipped == RRA_SHIELD) return 1;   /* (the sign just raised: the game still has the class of what he held) */
    if (BigGame() && g_arsenal.s.equipped == RRA_WRENCH) return 0;
    return (own && I32(own, 0x1c8) != 0) || g_arsenal.s.armGuards; }
int rr_ArsenalSignSwing(void) { return BigGame() && g_arsenal.s.equipped == RRA_SHIELD; }
static int GuardShield(void) { return BigGame() && g_arsenal.s.equipped == RRA_SHIELD; }
static int GuardBroken(void) { return g_guardBrokenT && RaceT() < g_guardBrokenT; }   /* (the block's reaction still playing: RRA_BLOCK_LOCK) */
/* every racing frame of the player: the block key (test switch RR_GUARD=1: a fresh press every tick - every blow parried; 2: held - every blow blocked) */
static void GuardTick(void)
{
    static int test = -1;
    BYTE keys[256];
    int down = 0;
    unsigned t = RaceT();
    if (test < 0) { char e[4]; test = GetEnvironmentVariableA("RR_GUARD", e, sizeof e) > 0 ? e[0] - '0' : 0; }
    if (g_arsenal.blockKey && GetKeyboardState(keys)) down = (keys[(unsigned char)g_arsenal.blockKey] & 0x80) != 0;
    if (test == 1 || test == 2) down = 1;
    if (test >= 3 && test <= 5) { unsigned p = t % 60; down = p >= (test == 3 ? 48u : test == 4 ? 60u - (unsigned)BlockRaise() : 59u) || p <= 12; }   /* (5: pressed a tick before - the guard
                                                                    not up yet, the blow lands: RraBlockRaise) */   /* (RR_GUARD=3 / 4: idle, the guard up 12 / 2 ticks before each RR_GUARDTEST
                                                                                                    blow and down after it - a block / a parry from an idle rider: analysis films) */
    if (test >= 6 && test <= 8 && g_playerRider) {   /* (RR_GUARD=6 / 7 / 8: the guard as a player would use it, for films - raised as a blow beside him comes (frame 1, its landing tick at + 0x14):
                                                        6 at once = a block, 7 just as it lands = a parry, 8 one of each in turn) */
        static unsigned from, to, seen; static int n; int i;
        for (i = -1; i < RrFieldN(); i++) { extern int rr_assBike[2]; int o = i < 1 ? rr_assBike[i + 1] : RrRiderAt(i), s, d, md; if (!o || o == g_playerRider || !I32(o, 0x2fc)) continue;
            d = I32(o, 0x1c) - I32(g_playerRider, 0x1c); if (d < -6000 || d > 6000) continue;
            s = I32(o, 0x2fc) + 0x70; md = *(unsigned char *)(s + 0x10);
            if (md >= 10 && md <= 27 && *(char *)(s + 0x11) == 1 && I32(s, 0x14) > (int)t && seen != (unsigned)I32(s, 0x14)) { unsigned e = seen = (unsigned)I32(s, 0x14);
                if (test == 6 || (test == 8 && !(n & 1))) from = t; else from = e + 1 - (unsigned)BlockRaise();
                to = e + 14; n++; { char m[96]; sprintf(m, "race: RR_GUARD film: t %u, blow lands %u, %d along, weapon %d", t, e, d, g_arsenal.s.equipped); ArsLog(m); } } }
        if (t >= from && t <= to) down = 1; }
    {   /* the duel test (RR_DUEL, rules.c): the AI drive blocks and parries the assassin - as each of his swings comes (frame 1, the tick it lands known: + 0x14) one roll:
           35 % the guard up now (a block), 35 % pressed just as it lands (a block parry - or a tick or two late / early), 30 % nothing; the player's own swings count as
           presses for the attack-parry (the AI drive has no keys) */
        int rr_Duel(void), rr_DuelOpponent(void), opp = rr_Duel() ? rr_DuelOpponent() : 0; static unsigned gFrom, gTo, seen; static int pm = -1; static unsigned rs = 0x51d3a7u;
        if (rr_Duel() && g_playerRider && opp && I32(opp, 0x2fc)) { int s = I32(opp, 0x2fc) + 0x70, md = *(unsigned char *)(s + 0x10), fr = *(char *)(s + 0x11), e = I32(s, 0x14), ps, pmd;
            if (md >= 10 && md <= 27 && fr == 1 && e > (int)t && seen != (unsigned)e) { int r; seen = (unsigned)e; rs = rs * 1103515245u + 12345u; r = (int)((rs >> 8) % 100u);
                if (r < 35) { gFrom = t; gTo = (unsigned)e + 8; }
                else if (r < 70) { int off = (int)((rs >> 16) % 5u) - 2; gFrom = (unsigned)(e + 1 - BlockRaise() + off); gTo = (unsigned)e + 8; } }
            if (t >= gFrom && t <= gTo) down = 1;
            ps = I32(g_playerRider, 0x2fc) + 0x70; pmd = *(unsigned char *)(ps + 0x10);
            if (pmd != pm && pmd >= 10 && pmd <= 25) { g_atkDownT = t + 1; g_atkLastT = t + 1; }
            pm = pmd; } }
    {   static int old = -1; int i; if (old < 0) { char e[4]; old = GetEnvironmentVariableA("RR_OLDSTAGLEAN", e, sizeof e) > 0; }   /* a staggered rider's lean (+ 0x288) eased back a sixth
                                                                    a tick: he skips his steering while staggered - what straightens it - and the parry's shove held him heeled over the whole stagger, 7000 ..
                                                                    11776 for 30+ ticks (user 2026-12-21 "the person who is parried goes leaning opposite direction of their opponent its a really dramatic hard
                                                                    lean"); RR_OLDSTAGLEAN=1: as before */
        PushTick();
        if (!old) for (i = 0; i < STAG_N; i++) if (g_stag[i].obj && !Pushed(g_stag[i].obj) && t < g_stag[i].until && g_stag[i].obj != g_playerRider) { int o = g_stag[i].obj, cap = I32(o, 0x29c) / 5;
            I32(o, 0x288) -= I32(o, 0x288) / 6;
            if (cap > 0 && I32(o, 0x288) > cap) I32(o, 0x288) = cap; if (cap > 0 && I32(o, 0x288) < -cap) I32(o, 0x288) = -cap; } }   /* (and never past a fifth of his full lean while
                                                                    staggered: the lean pictures follow + 0x288 - he was drawn at nearly full lean, about to tip over (user 2026-12-21 "the left biker looks like he
                                                                    is about to tip over the pose / angle looks way too extreme")) */
    {   static int lg = -1; if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_PARRYLOG", e, sizeof e) > 0; }   /* (test switch RR_PARRYLOG=1: the parrier's place and sideways speed for
                                                                    20 ticks after each parry - does he go off sideways) */
        if (lg && g_parryT && g_playerRider && t + 1 - g_parryT <= 90) { char m[200]; int o = g_parryObj; sprintf(m, "parry+%u: player lat %d, sideways %d, steer %d | parried lat %d, sideways %d, steer %d, staggered %d (on the %s)", t + 1 - g_parryT,
            I32(g_playerRider, 0x28) >> 8, I32(g_playerRider, 0x288), I32(g_playerRider, 0x240), o ? I32(o, 0x28) >> 8 : 0, o ? I32(o, 0x288) : 0, o ? I32(o, 0x240) : 0, o ? rr_ArsenalStaggered(o) : 0, g_parrySide < 0 ? "left" : "right"); ArsLog(m); } }
    if (SignCarried() && g_playerRider && I32(g_playerRider, 0x2fc)) {   /* the Stop Sign: up with the block key (and while a block's reaction plays), away otherwise - never in the middle of a blow */
        int md = *(unsigned char *)(I32(g_playerRider, 0x2fc) + 0x80), atk = (*(unsigned *)&rec_featureAccum1.g_inputBits & 0xa0) != 0, want;
        if (g_arsenal.s.equipped != RRA_SHIELD) g_signHand = g_arsenal.s.equipped;
        want = !atk && (down || GuardBroken()) ? RRA_SHIELD : SignHand();
        if (!(md >= 10 && md <= 27) && g_arsenal.s.equipped != want) { static int logged; g_arsenal.s.equipped = (unsigned char)want; if (logged < 6) { char m[80]; logged++; sprintf(m, "race: the %s %s (in hand %d)", RraShield(&g_arsenal.s)->name, want == RRA_SHIELD ? "raised" : "put away", want); ArsLog(m); } } }
    if (BigGame() && g_arsenal.s.equipped == RRA_WRENCH) down = 0;   /* (the wrench: no block, no parry - arsenal_api.h) */
    {   static int old = -1; if (old < 0) { char e[4]; old = GetEnvironmentVariableA("RR_OLDGUARDMIDATK", e, sizeof e) > 0; }   /* no guard while his own swing or kick plays (animation modes 10..27):
                                                                    the guard came up mid-kick, its picture over the kick, and the kick landed after (user 2026-12-21 "Was the kick animation interrupted by
                                                                    the parry?"); RR_OLDGUARDMIDATK=1: as before */
        if (!old && down && test != 1 && test != 2 && g_playerRider && I32(g_playerRider, 0x2fc)) { int md = *(unsigned char *)(I32(g_playerRider, 0x2fc) + 0x70 + 0x10); if (md >= 10 && md <= 27) down = 0; } }
    if (!down) g_guardDownT = 0;
    else if (test == 1) g_guardDownT = t + 1 - (unsigned)BlockRaise();   /* (every tick a press made just as the guard comes up: every blow parried) */
    else if (!g_guardHeld) g_guardDownT = t + 1;
    g_guardHeld = down;
    g_guardCut = 0;
    {   /* the attack-parry's press: a fresh press of swing / backhand (the Stop Sign's swing is a backhand by now), not a key held; a press within
           RRA_ATKPARRY_LOCK ticks of the one before does not count (mashing).  Test switch RR_ATKPARRY=1: a press 2 ticks before each RR_GUARDTEST blow,
           and every other one mashed (a press 5 ticks before it as well) - those must not parry */
        static int at = -1; unsigned *in = (unsigned *)&rec_featureAccum1.g_inputBits; int k;
        if (at < 0) { char e[4]; at = GetEnvironmentVariableA("RR_ATKPARRY", e, sizeof e) > 0 && e[0] == '1'; }
        static int sw = -1; if (sw < 0) { char e[4]; sw = GetEnvironmentVariableA("RR_ATKSWING", e, sizeof e) > 0 && e[0] == '1'; }
        if (at && t > 90) { unsigned p = t % 60, pp = (t / 60) & 1 ? 38u : 41u; if (p == pp && !sw) *in |= 0x20;   /* (the swing pressed so it is out on the blow - a katana's swing is out
                                                                    19 ticks after the press: even periods on the blow, odd ones 3 ticks off - a miss; with RR_ATKSWING the press is taken here and the
                                                                    swing started below, not by the key as well - two starts a tick apart) */
            if (p == pp && sw) { g_atkDownT = t + 1; g_atkLastT = t + 1; }
            if (sw && p == pp && g_playerRider && I32(g_playerRider, 0x2fc)) {   /* (test switch RR_ATKSWING=1, with RR_ATKPARRY) */   /* (and the swing itself drawn - in an AI drive the AI has the bike's attacks: started as the AI starts one, the
                                                                              weapon in hand and the swing towards the nearest rider - ai.c AiAttackTick) */
                int i, best = 0, bd = 0x7fffffff, own = I32(g_playerRider, 0x2fc); unsigned int __fastcall AnimModeWithFallback(int a1, int a2);
                for (i = 1; i < RrFieldN(); i++) { int o = RrRiderAt(i), d; if (!o || o == g_playerRider) continue; d = I32(o, 0x1c) - I32(g_playerRider, 0x1c); if (d < 0) d = -d; if (d < bd) { bd = d; best = o; } }
                if (best) { I32(own, 0x1d4) = I32(own, 0x1c8); AnimModeWithFallback(own + 0x70, I32(g_playerRider, 0x28) < I32(best, 0x28) ? 17 : 16); } }   /* (the club swing's two
                                                                    animations, towards the right / left - logged: modes 17 / 16; ai.c AiTargetUpdate itself, run on the player, left the AI's rival
                                                                    pointer on his record and his own blow then jumped through it) */
            static int nhit; if ((p == 10 || p == 12) && nhit < 4 && (p == 10 ? g_ripObj : g_ripLastObj) && ++nhit) {   /* (and the follow-up: a hit of the player's on the rider parried - p 10 his
                    opening, p 12 a plain hit to compare; the first two parries only: hit after hit straight through RiderHitBonus, outside the game's own blow, crashed a long race) */
                int v = p == 10 ? g_ripObj : g_ripLastObj, r = I32(I32(v, 0x2fc), 0x1e0), h0 = I32(r, 0x38), h1; char m[80];
                void __fastcall rr_RiderHitBonus(int a, int b);   /* (ai.c: the hit's damage) */
                g_ripLastObj = v; rr_RiderHitBonus(g_playerRider, v); h1 = I32(r, 0x38);
                sprintf(m, "race: RR_ATKPARRY test hit (%s): health %d -> %d", p == 10 ? "the opening" : "plain", h0, h1); ArsLog(m); } }
        {   static int lg = -1, pm = -1, pf = -1; if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_SWINGLOG", e, sizeof e) > 0; }
            if (lg && g_playerRider) { int s = I32(g_playerRider, 0x2fc) + 0x70, en = I32(s, 0xc), md = *(unsigned char *)(s + 0x10), fr = *(char *)(s + 0x11);
                if (md != pm || fr != pf) { char m[120]; sprintf(m, "swing t=%u: player mode %d frame %d hold %d (class %d)", t, md, fr, en ? *(char *)(en + 0xc) : -1, I32(I32(g_playerRider, 0x2fc), 0x1d4)); ArsLog(m); pm = md; pf = fr; } } }
        {   static int sh = -1, sn; if (sh < 0) { char e[4]; sh = GetEnvironmentVariableA("RR_SWINGHOLD", e, sizeof e) > 0; }   /* (test switch RR_SWINGHOLD=1: in an AI drive too, attack held - the next swing as the last one ends, sides in turn) */
            if (sh && t > 90 && g_playerRider && I32(g_playerRider, 0x2fc)) { int own = I32(g_playerRider, 0x2fc), md = *(unsigned char *)(own + 0x80); unsigned int __fastcall AnimModeWithFallback(int a1, int a2);
                if (md < 10 || md > 27) { I32(own, 0x1d4) = I32(own, 0x1c8); AnimModeWithFallback(own + 0x70, ++sn & 1 ? 17 : 16); } } }
        k = (*in & 0xa0) != 0;
        if (k && !g_atkPrev) { g_atkDownT = g_atkLastT && t + 1 - g_atkLastT < RRA_ATKPARRY_LOCK ? 0 : t + 1; g_atkLastT = t + 1; }
        g_atkPrev = k; }
    if (g_guardBrokenT && t >= g_guardBrokenT) g_guardBrokenT = 0;   /* (the block's reaction over: the guard blocks again) */
    if (down && g_playerRider) {   /* the guard pose's side: the nearest rival's (by distance along the road), as GuardFx pans */
        int i, best = 0, bd = 0x7fffffff;
        for (i = 1; i < RrFieldN(); i++) { int o = RrRiderAt(i), d; if (!o || o == g_playerRider) continue;
            d = I32(o, 0x1c) - I32(g_playerRider, 0x1c); if (d < 0) d = -d; if (d < bd) { bd = d; best = o; } }
        if (best) g_guardSide = I32(best, 0x28) < I32(g_playerRider, 0x28) ? -1 : 1;
    }
    {   /* test switch RR_GUARDTEST=1: every 60 ticks a blow from the nearest rival at the player through rr_ArsenalDefend (the guard as RR_GUARD sets it) - the
           parry / block, stagger, sparks, sound and HUD without waiting for a rival to line up (in scripted races they hardly ever do) */
        static int gt = -1;
        if (gt < 0) { char e[4]; gt = GetEnvironmentVariableA("RR_GUARDTEST", e, sizeof e) > 0 && e[0] == '1'; }
        if (gt && g_playerRider && t > 90 && t % 60 == 0) {
            int i, best = 0, bd = 0x7fffffff;
            for (i = 1; i < RrFieldN(); i++) { int o = RrRiderAt(i), d; if (!o || o == g_playerRider) continue;
                d = I32(o, 0x1c) - I32(g_playerRider, 0x1c); if (d < 0) d = -d; if (d < bd) { bd = d; best = o; } }
            if (best) { char m[64]; int k = rr_ArsenalDefend(best, g_playerRider); sprintf(m, "race: RR_GUARDTEST blow -> %d", k); ArsLog(m);
                if (!k) { void rr_ArsenalBlood(int a, int b); rr_ArsenalBlood(best, g_playerRider); } }   /* (not turned: it bleeds, as a blow that lands) */
        }
    }
    {   /* test switch RR_STEALTEST=1: the player takes a club (refused if owned), a chain, a chain again off a rival, 90 ticks apart, through rr_ArsenalSteal */
        static int wt = -1, tries;
        if (wt < 0) { char e[4]; wt = GetEnvironmentVariableA("RR_STEALTEST", e, sizeof e) > 0 && (e[0] == '1' || e[0] == '2'); }
        if (wt && BigGame() && g_playerRider && t > 90 && t % 90 == 0 && tries < 3) { char m[64]; int cls = tries == 0 ? 1 : 2, k = rr_ArsenalSteal(g_playerRider, cls);
            tries++; sprintf(m, "race: RR_STEALTEST class %d -> %d", cls, k); ArsLog(m);
        }
        {   /* RR_STEALTEST=2: and then a blow with what is in hand on the first rider every 12 ticks, through the game's own strength and hit code, and that rider's own grab at the player's weapon */
            static int two = -1, n; int o = RrRiderAt(1); if (two < 0) { char e[4]; two = GetEnvironmentVariableA("RR_STEALTEST", e, sizeof e) > 0 && e[0] == '2'; if (two) wt = 1; }
            if (two && BigGame() && g_playerRider && o && o != g_playerRider && tries >= 3 && t % 12 == 0 && n < 40) { int own = I32(g_playerRider, 0x2fc), was, s, w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0; char m[96];
                was = I32(own, 0x1d4); I32(own, 0x1d4) = g_rraWeapons[w].cls; s = rr_ArsenalStrength(g_playerRider, o, g_rraWeapons[w].cls, 1000); rr_ArsenalHit(g_playerRider, o); I32(own, 0x1d4) = was; n++;
                sprintf(m, "race: RR_STEALTEST blow %d with %s: 1000 -> %d, the rider's grab %d", n, g_rraWeapons[w].name, s, rr_ArsenalStealRoll(o, 1)); ArsLog(m); } }
    }
}
/* player_control.c: the block key is held - the player does not start a swing */
int rr_ArsenalGuarding(void) { return g_guardHeld; }
/* ai.c: rider object o is staggered by a parry (no swing, no steering) */
int rr_ArsenalStaggered(int o)
{
    unsigned t = RaceT();
    int i;
    if (!o) return 0;
    if (ZapAge(o) >= 0) return 1;   /* (stunned by the taser) */
    for (i = 0; i < STAG_N; i++) if (g_stag[i].obj == o && t < g_stag[i].until) return 1;
    return 0;
}
/* a parried rider reels (user 2026-12-24 "the parry effect should stagger the enemy and push them in the opposite direction of the rider who parried the attack"): driven off sideways, away
   from the parrier, RRA_PUSH_TICKS long, the bike rocking out and back under him, in the pained pose until just before he has control again.  The sideways speed is his own (+ 0xf0), so
   the kerb, the wall or a car he is pushed into count as ever.  The lean (+ 0x288) stays small: a push drawn as a heavy lean looked like tipping over (user 2026-12-21) */
static void PushStart(int o, int dir, unsigned until)
{   int i, k = 0; for (i = 0; i < 4; i++) if (g_push[i].from < g_push[k].from || !g_push[i].obj) k = i;
    for (i = 0; i < 4; i++) if (g_push[i].obj == o) k = i;
    g_push[k].obj = o; g_push[k].rec = I32(o, 0x2fc); g_push[k].dir = dir; g_push[k].from = RaceT(); g_push[k].until = until; }
#define PARRY_HOLD 16   /* ticks (0.27 s) */
static void PushTick(void)
{   static const signed char rock[8] = { 16, 17, 9, -3, -9, -6, 0, 3 };   /* percent of his full lean, every 10 ticks */
    unsigned t = RaceT(); int i;
    for (i = 0; i < 4; i++) { int o = g_push[i].obj, a, full, st, r = 0, hold = 0;
        if (!o) continue;
        if (t >= g_push[i].until || t < g_push[i].from || I32(o, 0x2fc) != g_push[i].rec || I32(o, 0x2f4) != 0 || ZapAge(o) >= 0) { g_push[i].obj = 0; continue; }
        a = (int)(t - g_push[i].from); full = I32(o, 0x29c); st = g_push[i].rec + 0x70;
        if (a < PARRY_HOLD && *(unsigned char *)(st + 0x10) >= 10 && *(unsigned char *)(st + 0x10) <= 25) {   /* (his weapon out where it met the guard for a moment - the katana was on his back
                again the tick it was parried: user 2026-12-24 "while the assassin was attacking the weapon was still on his back") */
            if (I32(st, 0x14) != -1 && I32(st, 0x14) < (int)t + 3) I32(st, 0x14) = (int)t + 3; hold = 1; }
        if (a / 10 < 7) r = (rock[a / 10] * (10 - a % 10) + rock[a / 10 + 1] * (a % 10)) / 10;
        I32(o, 0x28c) = I32(o, 0x288); I32(o, 0x288) = g_push[i].dir * (full / 100 * r);
        I32(o, 0xf0) = a < RRA_PUSH_TICKS ? g_push[i].dir * (full / 256 * I32(o, 0x2b0) / 100 * (RRA_PUSH_PCT * (RRA_PUSH_TICKS - a) / RRA_PUSH_TICKS)) : 0;
        if (!hold && (int)(g_push[i].until - t) > 14) {   /* the pained pose, its two pictures over and over (ZapPain) */
            if (*(unsigned char *)(st + 0x10) != 9) AnimModeWithFallback(st, 9);
            else if (*(char *)(st + 0x11) >= 1 && I32(st, 0x14) != -1 && I32(st, 0x14) <= (int)t + 1) { *(char *)(st + 0x11) = 0; I32(st, 0x14) = (int)t + 16; } } } }
static void Stagger(int o, unsigned until)
{
    unsigned t = RaceT();
    int i, k = -1;
    for (i = 0; i < STAG_N; i++) if (g_stag[i].obj == o) { k = i; break; }
    if (k < 0) for (i = 0; i < STAG_N; i++) if (t >= g_stag[i].until) { k = i; break; }
    if (k < 0) k = 0;
    g_stag[k].obj = o; g_stag[k].until = until;
}
/* the effects: sparks off the player (the shim, world3d.inc RR_ParryFx) and the block's clank or the parry's ring (rrdsound.dll RR_Clang) - kind 1 / 2 */
static void GuardFx(int a, int b, int kind)
{
    static int init; static void (__stdcall *fx)(unsigned, unsigned, int); static void (__stdcall *snd)(float, float, int);
    if (!init) { HMODULE m = GetModuleHandleA("rrddraw.dll"), d = GetModuleHandleA("rrdsound.dll"); init = 1;
        fx = m ? (void (__stdcall *)(unsigned, unsigned, int))GetProcAddress(m, "RR_ParryFx") : 0;
        snd = d ? (void (__stdcall *)(float, float, int))GetProcAddress(d, "RR_Clang") : 0; }
    if (fx) fx((unsigned)I32(b, 0x2fc), (unsigned)I32(a, 0x2fc), (kind & 3) | (kind & 4 ? 0x40 : 0) | (I32(a, 0x28) < I32(b, 0x28) ? 0x10 : 0x20));   /* (the 3D pass knows the riders by their
                                                                    records: RrGpuQuad.objId; + 0x10 the attacker on the left, 0x20 on the right - the block reaction: hdrider.inc HrReactOf;
                                                                    + 0x40 a parry made with an attack - kind + 4 here) */
    kind &= 3;
    if (snd) snd(kind == 2 ? 0.85f : 0.7f, I32(a, 0x28) < I32(b, 0x28) ? 0.3f : 0.7f, kind == 2 ? 2 : 1);
}
/* ai.c rr_AiAttackResolve, a blow of rider object a about to land on rider object b: 0 = it lands, 1 = blocked (it lands cut: rr_ArsenalStrength, the
   shove), 2 = parried (nothing lands; a staggered, shoved away, slowed) */
/* the guard's raise time (race ticks) with what the player carries (user 2026-12-21: "all weapons have a block speed, unarmed is the fastest block, larger weapons have a
   slower block speed"): a Big Game's weapon by the table (arsenal_api.h RraBlockRaise), elsewhere by the weapon class */
static int g_lastByAtk;
static int BlockRaise(void)
{   int own = g_playerRider ? I32(g_playerRider, 0x2fc) : 0, cls = own ? I32(own, 0x1c8) : 0;
    if (BigGame() && g_arsenal.s.equipped == RRA_SHIELD) return RraShield(&g_arsenal.s)->raise;
    if (BigGame()) return RraBlockRaise(g_arsenal.s.equipped);
    return cls == 0 ? 1 : cls == 2 ? 2 : 3; }
/* the attack-parry's timing (user 2026-12-21: "the weapon parry can only happen if the weapon is extended frame. the parry window for the weapon parry is tiny and can only
   occur if the weapon attack frames match in milisecond timing ... also slower weapons are easier to parry"): the player's swing (animation modes 10..25, his record + 0x70)
   reaches its extended frame - frame 2, the frame the game lands a blow on (ai.c rr_AiAttackResolve) - within RraAtkParryWin of the tick rider object a's blow lands: by the
   blow's class, a punch the very tick (33 ms), a club or chain one either side, a kick (the slowest) two; an assassin's katana the very tick */
static int AtkParryTiming(int a, int b, unsigned t)
{   int own = I32(b, 0x2fc), s = own + 0x70, en = I32(s, 0xc), md = *(unsigned char *)(s + 0x10), fr = *(char *)(s + 0x11), e, w, cls = I32(I32(a, 0x2fc), 0x1d4), d;
    int RrAssassinBike(int b);
    if (md < 10 || md > 25 || !en) return 0;   /* (not swinging - a kick is the boot, no parry) */
    en = I32(I32(s, 8), md * 4) + fr * 0x14;   /* (this frame's step - + 0xc still names the step before until render\anim_script.c runs again) */
    if (fr == 2) e = I32(s, 0x14) - rr_ArsenalSwingHold(s, (int)*(char *)(en + 0xc)) + 1;   /* (out now: since when - + 1, the tick it is first seen) */
    else if (fr == 1) e = I32(s, 0x14) + 1;   /* (still coming: when) */
    else return 0;
    w = RrAssassinBike(a) ? 0 : RraAtkParryWin(cls);
    d = (int)t - e; if (d < 0) d = -d;
    {   char m[160]; sprintf(m, "race: attack-parry timing: swing out %+d ticks from the blow (window %d, attacker class %d)%s", e - (int)t, w, cls, d <= w ? "" : " - missed"); ArsLog(m); }
    return d <= w; }
int rr_ArsenalDefend(int a, int b)
{
    unsigned t = RaceT();
    int shield, kind, byAtk = 0;
    char m[96];
    g_guardCut = 0;
    if (!a || b != g_playerRider) return 0;
    {   static int lg = -1; if (lg < 0) { char e[4]; lg = GetEnvironmentVariableA("RR_SWINGLOG", e, sizeof e) > 0; }   /* (test switch RR_SWINGLOG=1: both riders' animation at each blow) */
        if (lg) { int sa = I32(a, 0x2fc) + 0x70, sb = I32(b, 0x2fc) + 0x70, ea = I32(sa, 0xc), eb = I32(sb, 0xc); char m[160];
            sprintf(m, "swing t=%u: attacker mode %d frame %d hold %d ends %d | player mode %d frame %d hold %d ends %d | atkDown %u", t, *(unsigned char *)(sa + 0x10), *(char *)(sa + 0x11), ea ? *(char *)(ea + 0xc) : -1,
                I32(sa, 0x14) - (int)t, *(unsigned char *)(sb + 0x10), *(char *)(sb + 0x11), eb ? *(char *)(eb + 0xc) : -1, I32(sb, 0x14) - (int)t, g_atkDownT); ArsLog(m); } }
    shield = GuardShield();
    if (g_atkDownT && t + 1 - g_atkDownT <= 60 && CanParry() && AtkParryTiming(a, b, t)) { kind = 2; byAtk = 1; g_atkDownT = 0; }   /* the attack-parry: the swing out as the blow lands */
    else if (!g_guardHeld) return 0;
    else if (g_guardDownT && t + 1 - g_guardDownT < (unsigned)BlockRaise()) return 0;   /* (the guard still coming up: the blow lands whole - arsenal_api.h RraBlockRaise) */
    else if (GuardBroken() && !(a == g_guardLockBy && t + 1 - g_guardFxT <= 2)) return 0;   /* (the block's reaction still playing: no block, no parry - the blow lands whole; a kick
                                                                                            blocked goes on being blocked, its shove comes every tick) */
    else {
        kind = g_guardDownT && t + 1 - g_guardDownT < (unsigned)(BlockRaise() + (shield ? RraShield(&g_arsenal.s)->parry : RRA_PARRY_TICKS)) ? 2 : 1;   /* (the parry: the first ticks the guard is up) */
        if (kind == 2 && !CanParry()) { kind = 1; ArsLog("race: no parry bare-handed without arm guards - blocked"); }
    }
    if (kind == 2) {
        g_ripObj = a; g_ripEndT = t + RRA_RIPOSTE_TICKS;   /* (his opening: the player's next hit on him within 2 s does double) */
        int own = I32(a, 0x2fc), lim = I32(a, 0x29c), bo = I32(b, 0x2fc);
        Stagger(a, t + (shield ? RRA_STAGGER_SHIELD : RRA_STAGGER_TICKS));
        PushStart(a, I32(a, 0x28) < I32(b, 0x28) ? -1 : 1, t + (shield ? RRA_STAGGER_SHIELD : RRA_STAGGER_TICKS));
        I32(a, 0x288) += (I32(a, 0x28) < I32(b, 0x28) ? -1 : 1) * (lim > 0 ? lim / 5 : 2400);   /* (a fifth of his full lean - GuardTick keeps him under it while staggered; 7000 drew him nearly
                                                                             tipping over: user 2026-12-21) */   /* (was 16000 - its lean too heavy: user 2026-12-21 "the parry is too extreme i think the bike angle") */   /* (thrown off sideways, away from the player - a mini kick: user 2026-12-21 "when an opponent is parried
                                                                             deflected back like a mini kick"; a kick shoves 8000 a tick, this once) */
        if (I32(a, 0x288) > lim) I32(a, 0x288) = lim;
        if (I32(a, 0x288) < -lim) I32(a, 0x288) = -lim;
        I32(a, 0xec) -= I32(a, 0xec) / 6;   /* (and out of his stride) */
        if (own) I32(own, 0x1d4) = I32(own, 0x1c8);   /* (a kick broken off: his weapon back in hand) */
        if (bo) I32(bo, 0x1d0) = t + 20;   /* (the player not hit again for 2/3 s) */
        g_guardDownT = 0;   /* (one parry a press: held on, the key blocks) */
    } else g_guardCut = 1;
    if (kind == 2 || !g_guardFxT || t + 1 - g_guardFxT >= 6) {   /* (a kick's shove comes every tick: one clank for it, one blow) */
        GuardFx(a, b, kind | (byAtk ? 4 : 0));
        sprintf(m, "race: %s a blow (rider %d, class %d)%s%s", kind == 2 ? "parried" : "blocked", *(signed char *)(a + 0x328), I32(I32(a, 0x2fc), 0x1d4), shield && !byAtk ? " with the shield" : "", byAtk ? " with an attack" : "");
        ArsLog(m);
        if (kind == 1) { g_guardBrokenT = t + RRA_BLOCK_LOCK; g_guardLockBy = a; }   /* (while the block's reaction plays, no block again: user 2026-12-21 "while the block animation is
                                                                                          going you cant block again. forget the guard break idea") */
    }
    if (shield && !byAtk && RraShield(&g_arsenal.s)->zaps && g_shieldZaps < RraShield(&g_arsenal.s)->zaps && I32(a, 0x2f4) == 0 && ZapAge(a) < 0) {   /* the Taser Shield: who hits it is stunned, so many riders a race */
        ZapStart(a); g_shieldZaps++; sprintf(m, "race: the Taser Shield stuns rider %d (%d of %d)", *(signed char *)(a + 0x328), g_shieldZaps, RraShield(&g_arsenal.s)->zaps); ArsLog(m); }
    g_guardFxT = t + 1; g_guardFxKind = kind; g_lastByAtk = byAtk; if (kind == 2) { g_parryT = t + 1; g_parryObj = a; g_parrySide = I32(a, 0x28) < I32(b, 0x28) ? -1 : 1; }
    return kind;
}
int rr_ArsenalLastByAtk(void) { return g_lastByAtk; }   /* (ai.c: the last parry was made with an attack - the duel test's count) */
/* the opponents' block (user 2026-12-21: "can the opponents use block more often to defend themselves from attacks? but they can only do so a few times in a row. as the
   skill level of the opponent gets higher they should block more often"): a blow of the player's on a rider is blocked - cut to RRA_BLOCK_PCT, the shove too, sparks and
   clank as the player's block - with a chance that grows with the level (AIB_PCT); while his block's reaction plays (RRA_BLOCK_LOCK) he cannot block again - as the
   player (the guard break is gone: user 2026-12-21 "while the block animation is going you cant block again. forget the guard break idea").
   A block (and, less often, a blow that lands) makes him retaliate: race\rules.c rr_RulesRetaliate.  Own random sequence: the game's Random() is left as it was.
   Test switch RR_AIBLOCK=<pct>: that chance at every level; RR_AIBLOCK=0: never */
#define AIB_PCT(lv)  (12 + 10 * (lv))     /* level 0..4: 12 .. 52 % */
static struct { int obj; unsigned lockT; } g_aib[32];
static unsigned g_aibRs = 0x6b43a9b5u;
static int AibRnd(int n) { g_aibRs = g_aibRs * 1103515245u + 12345u; return (int)((g_aibRs >> 8) % (unsigned)n); }
static int Lv(void) { int l = (unsigned char)rec_playerRecord.g_playerLevel; return l < 0 ? 0 : l > 4 ? 4 : l; }
static void GuardFx(int a, int b, int kind);
/* ai.c rr_AiAttackResolve, before each blow is resolved */
void rr_ArsenalResolveBegin(void) { g_aiCutObj = 0; g_guardCut = 0; }
/* ai.c rr_AiAttackResolve: the player's blow (rider object a) about to land on rider object b - 1 = he blocks it (it lands cut) */
int rr_ArsenalAiDefend(int a, int b, int kick)
{
    static int test = -2; unsigned t = RaceT(); int i, slot = -1, lv = Lv(), pct; char m[96];
    static int kObj, kRes; static unsigned kT;   /* (a kick shoves every tick: one decision a kick - the same rider within 8 ticks keeps it) */
    void rr_RulesRetaliate(int bike, int strong);
    if (test == -2) { char e[8]; test = -1; if (GetEnvironmentVariableA("RR_AIBLOCK", e, sizeof e) > 0) { char *q = e; test = 0; while (*q >= '0' && *q <= '9') test = test * 10 + *q++ - '0'; } }
    if (!a || a != g_playerRider || !b || b == g_playerRider || ZapAge(b) >= 0) return 0;   /* (stunned by the taser: no block) */
    if (kick && b == kObj && t + 1 - kT <= 8) { kT = t + 1; if (kRes) { g_guardCut = 1; g_aiCutObj = b; } return kRes; }
    kObj = kick ? b : 0; kT = t + 1; kRes = 0;
    for (i = 0; i < 32; i++) if (g_aib[i].obj == b) { slot = i; break; }
    if (slot < 0) { for (i = 0; i < 32 && g_aib[i].obj; i++) {} slot = i < 32 ? i : (int)(t % 32); memset(&g_aib[slot], 0, sizeof g_aib[slot]); g_aib[slot].obj = b; }
    pct = test >= 0 ? test : AIB_PCT(lv);
    if ((g_aib[slot].lockT && t < g_aib[slot].lockT) || AibRnd(100) >= pct) {   /* (his last block's reaction still playing: it lands) */
        rr_RulesRetaliate(b, 0);   /* (a blow that lands: he may hit back - rules.c has the chance; it was 15 + 10 a level here first, 1.5 % in all at level 1: user 2026-12-30) */
        return 0; }
    g_aib[slot].lockT = t + RRA_BLOCK_LOCK;
    g_guardCut = 1; g_aiCutObj = b;
    GuardFx(a, b, 1);
    sprintf(m, "race: rider %d blocked the player's blow (level %d)", *(signed char *)(b + 0x328), lv + 1); ArsLog(m);
    rr_RulesRetaliate(b, 1);
    kRes = 1;
    return 1;
}
static int GuardCutPct(void) { return GuardShield() ? RraShield(&g_arsenal.s)->through : RRA_BLOCK_PCT; }
int rr_ArsenalBlockShove(int v) { return g_guardCut ? Pct(v, g_aiCutObj ? RRA_BLOCK_PCT : GuardCutPct()) : v; }
/* ai.c rr_AiAttackResolve: a kick's shove at the player through a block (cut harder than a blow's: RRA_BLOCK_KICK_PCT) */
int rr_ArsenalBlockKick(int v) { return g_guardCut ? Pct(v, g_aiCutObj ? RRA_BLOCK_KICK_PCT : GuardShield() ? RraShield(&g_arsenal.s)->kick : RRA_BLOCK_KICK_PCT) : v; }

/* ai.c rr_AiAttackResolve, any blow that lands (rider object a on b, every rider): blood out of b's far side (the shim, world3d.inc RR_HitBlow - drawing only) */
void rr_ArsenalBlood(int a, int b)
{
    static int init; static void (__stdcall *fx)(unsigned, unsigned);
    if (!init) { HMODULE m = GetModuleHandleA("rrddraw.dll"); init = 1; fx = m ? (void (__stdcall *)(unsigned, unsigned))GetProcAddress(m, "RR_HitBlow") : 0; }
    if (fx && a && b) fx((unsigned)I32(b, 0x2fc), (unsigned)I32(a, 0x2fc));   /* (the 3D pass knows the riders by their records) */
}
/* ai.c rr_AiAttackResolve: rider object a lands a hit on rider object b */
/* n shots back in the ranged weapon equipped (the ammo charms: why), up to what it carries */
static void AmmoBack(int n, const char *why)
{   int w = RangedW(), mx = w ? RraRangedShots(&g_arsenal.s, w) : 0; char m[96];
    if (n > mx - g_taserCh) n = mx - g_taserCh;
    if (n <= 0) return;
    g_taserCh += n; g_ammoN = n; g_ammoT = RaceT() + 1;
    sprintf(m, "race: %s: +%d %s, %d of %d", why, n, g_rraWeapons[w].name, g_taserCh, mx); ArsLog(m); }
/* a blow of the player's that lands (not a shot: user 2026-12-22 "refill ammo on melee attacks") */
/* is the blow his record's animation shows a backhand (modes 12 13 / 18 19 / 24 25: chain, club, fists)?  By the attack itself - the button may be up again when it lands */
static int BackhandOut(int own) { int m = own ? *(unsigned char *)(own + 0x80) : 0; return m == 12 || m == 13 || m == 18 || m == 19 || m == 24 || m == 25; }
static void AmmoCharms(int backhand)
{
    if (RraCharmWorn(&g_arsenal.s, RRC_BULLET) && ++g_ammoHits >= RRA_BULLET_HITS) { g_ammoHits = 0; AmmoBack(1, "Lucky Bullet"); }
    if (RraCharmWorn(&g_arsenal.s, RRC_FEATHER) && backhand && ++g_ammoBacks >= RRA_FEATHER_HITS) { g_ammoBacks = 0; AmmoBack(1, "Magpie Feather"); } }
void rr_ArsenalHit(int a, int b)
{
    int own, rec;
    rr_RulesHit(a, b);
    if (b == g_playerRider && a) { char m[80]; sprintf(m, "race: the player hit by rider %d (class %d)", *(signed char *)(a + 0x328), I32(I32(a, 0x2fc), 0x1d4)); ArsLog(m); }
    if (a != g_playerRider || !b) return;
    if (g_bountyOwn && I32(b, 0x2fc) == g_bountyOwn) g_bountyHitT = RaceT() + 1;
    if (!BigGame()) return;
    own = I32(a, 0x2fc); rec = own ? I32(own, 0x1e0) : 0;
    {   /* a backhand (BackhandOut) that lands: a burst of speed from the carried weapon's backhand upgrade and
           the Rabbit's Foot charm */
        int w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0, boost = 0;
        if (BackhandOut(own)) {
            boost = RRA_BACK_SPEED * g_arsenal.s.backLv[w] + (RraCharmWorn(&g_arsenal.s, RRC_BOOST) ? 500 : 0);
            if (boost) { char m[64]; I32(a, 0xec) += boost; sprintf(m, "race: backhand boost +%d", boost); ArsLog(m); }
        }
    }
    if (own && Carried(I32(own, 0x1d4)) > 0 && g_arsenal.s.equipped == RRA_MACE) {   /* (user 2026-12-23 "when the mace hits an enemy give it a punchy sound") */
        static void (__stdcall *f)(float, float); static int init;
        if (!init) { HMODULE m = GetModuleHandleA("rrdsound.dll"); init = 1; f = m ? (void (__stdcall *)(float, float))GetProcAddress(m, "RR_Punch") : 0; }
        if (f) { f(0.9f, I32(a, 0x28) < I32(b, 0x28) ? 0.65f : 0.35f); ArsLog("race: the mace's thump"); } }
    if (own) StolenHit(I32(own, 0x1d4));
    AmmoCharms(BackhandOut(own));
    if (RraCharmWorn(&g_arsenal.s, RRC_NITRO)) {   /* Spark Plug Charm: the nitro meter (24.8) up by a quarter of its cap */
        int cap = rec_hudScoreStep.g_hudScoreBase << 8;
        if (cap > 0) { (*(int *)&rec_sndPlayerEngine.g_hudScore) += cap / 4; if ((*(int *)&rec_sndPlayerEngine.g_hudScore) > cap) (*(int *)&rec_sndPlayerEngine.g_hudScore) = cap; }
    }
    if (RraCharmWorn(&g_arsenal.s, RRC_LEECH) && rec) {   /* Vampire Fang: 4 % of full health back (the cap the regeneration climbs to as well) */
        int full = I32(rec, 0x34), add = full / 25;
        I32(rec, 0x3c) += add; if (I32(rec, 0x3c) > full) I32(rec, 0x3c) = full;
        if (I32(rec, 0x38) < I32(rec, 0x3c)) I32(rec, 0x38) = I32(rec, 0x3c);
    }
}
/* rider.c rr_RiderResetAfterCrash: rider o back on his bike, full health again (the log) */
void rr_ArsenalRemount(int o, int hp, int full) { char m[96]; sprintf(m, "race: %s back on the bike, health %d -> %d", o == g_playerRider ? "the player" : "a rider", hp, full); ArsLog(m); }
/* player_control.c: 1 = the player's health comes back by itself, a point a tick up to its cap (the Lizard's Tail charm; without it only a medikit, the Vampire Fang or getting back on the bike) */
int rr_ArsenalRegen(void) { return BigGame() && RraCharmWorn(&g_arsenal.s, RRC_TAIL); }
/* ai.c rr_AiAttackResolve: rider object a (bare-handed) is about to take weapon class cls off a rival mid-swing - 1 = it is taken.  The player in
   a Big Game has what he takes to the end of the race, but not one he owns already */
/* the steal's dice for rider object a (ai.c rr_AiAttackResolve: a bare-handed blow on an armed rider): a computer rider never takes a weapon, off the player or
   another rider (user 2027-01-01 "make it so ai opponents cant steal weapons"; his blow lands as a punch; test switch RR_OLDAISTEAL=1: the game's own roll, orig, 1 in 4); the player takes nothing without the Pickpocket's Glove, with it RRA_THIEF_PCT of its level (own random sequence).  Test switch RR_ARS_THIEF=<0..3>:
   the glove's level for this run */
int rr_ArsenalStealRoll(int a, int orig)
{
    static unsigned rs = 0x51c7e3a9u; static int tst = -2; int lv, r; char m[80];
    if (a != g_playerRider) { static int os = -1; if (os < 0) { char e[4]; os = GetEnvironmentVariableA("RR_OLDAISTEAL", e, sizeof e) > 0; } if (orig && !os) ArsLog("race: a rider's grab: never"); return os ? orig : 0; }
    if (!BigGame()) return orig;
    if (tst == -2) { char e[4]; tst = GetEnvironmentVariableA("RR_ARS_THIEF", e, sizeof e) > 0 && e[0] >= '0' && e[0] <= '3' ? e[0] - '0' : -1; }
    lv = tst >= 0 ? tst : RraCharmWorn(&g_arsenal.s, RRC_THIEF) ? RraThief(&g_arsenal.s) : 0;
    if (!lv) return 0;
    rs = rs * 1103515245u + 12345u; r = (int)((rs >> 8) % 100u) < RRA_THIEF_PCT(lv);
    sprintf(m, "race: Pickpocket's Glove %d: %s", lv, r ? "a grab" : "no grab"); ArsLog(m);
    return r;
}
int rr_ArsenalSteal(int a, int cls)
{
    int w = cls == 1 ? 1 : cls == 2 ? 4 : -1;   /* (the rivals' club is the Billy Club, their chain the Bike Chain) */
    char b[96];
    if (a != g_playerRider || !BigGame()) return 1;
    if (w < 0) return 0;
    if (RraOwns(&g_arsenal.s, w)) { WpnEvent(3, w); return 0; }
    if (!g_wpnStolen) { g_wpnHad[0] = RraSlot(&g_arsenal.s, 0); g_wpnHad[1] = RraSlot(&g_arsenal.s, 1); g_wpnHad[2] = g_arsenal.s.equipped; }
    g_arsenal.s.owned |= (unsigned short)(1 << w);
    g_arsenal.s.dmgLv[w] = g_arsenal.s.reachLv[w] = g_arsenal.s.backLv[w] = 0;
    RraCarry(&g_arsenal.s, w);
    g_unsavedChanges = 1;
    g_wpnStolen |= 1 << w;
    { static unsigned rs = 0x2b7e1516u; rs = rs * 1103515245u + 12345u + RaceT(); g_stolenHits[w] = 0; g_stolenLife[w] = RRA_STOLEN_MIN + (int)((rs >> 12) % (RRA_STOLEN_MAX - RRA_STOLEN_MIN + 1)); }   /* (its own random sequence) */
    WpnEvent(2, w);
    sprintf(b, "race: the player stole a %s, good for %d hits", g_rraWeapons[w].name, g_stolenLife[w]); ArsLog(b);
    return 1;
}
/* rider.c rr_RiderApplyHit: rider object r comes off the bike.  The target down within 4 s of the player's last hit on it = taken out */
void rr_ArsenalDown(int r)
{
    unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime);
    rr_RulesDown(r);
    if (!g_bountyOwn || g_bountyDone || I32(r, 0x2fc) != g_bountyOwn || !g_bountyHitT || t + 1 - g_bountyHitT > 240) return;
    g_bountyDone = 1;
    ArsLog("race: bounty target taken out");
}
/* render\gpu_scene.c (course map): 1 = rider object o is the bounty's target; *done = taken out already */
int rr_ArsenalIsTarget(int o, int *done)
{
    *done = g_bountyDone;
    return g_bountyOwn && o && I32(o, 0x2fc) == g_bountyOwn;
}
int rr_ArsenalTargetChar(void) { return g_arsenal.s.bountyChar; }
const char *rr_ArsenalTargetName(void) { return g_arsenal.s.bountyChar ? rr_CharacterNameOf(g_arsenal.s.bountyChar) : ""; }

/* menu_pages.c (the bill after a bust - the fine - or a wreck - the repair): insurance is gone (user 2026-12-20), the player pays the whole bill */
unsigned rr_ArsenalInsure(unsigned cost, int bust) { (void)bust; return cost; }


/* the race is over (shutdown.c, before the auto save): the insurance premium, the bounty paid or collected, the message for the next menu screen -
   and what became of the weapons he stole after it */
static void RaceEndMain(void);
/* the end of the race (user 2026-12-26 "remove durability between matches ... any weapon stolen is given back at the end of the round"): what he took goes back to its owner and he carries
   what he did before it (one a rival took off him was only ever gone for the race) */
static void StolenBack(void)
{
    char b[96];
    if (g_wpnStolen) {
        g_arsenal.s.owned &= (unsigned short)~g_wpnStolen;
        RraSlot(&g_arsenal.s, 0) = g_wpnHad[0]; RraSlot(&g_arsenal.s, 1) = g_wpnHad[1];
        if (g_arsenal.s.equipped != g_wpnHad[0] && g_arsenal.s.equipped != g_wpnHad[1]) g_arsenal.s.equipped = g_wpnHad[2];
        g_unsavedChanges = 1;
        sprintf(b, "race end: stolen weapons given back (bits %x), in hand %d, carried %d %d", g_wpnStolen, g_arsenal.s.equipped, g_wpnHad[0], g_wpnHad[1]); ArsLog(b);
    }
}
void rr_ArsenalRaceEnd(void)
{
    char t[200];
    int w, n = 0;
    RaceEndMain();
    rr_RulesRaceEnd(g_note, sizeof g_note, g_noteTitle, sizeof g_noteTitle);
    if (BigGame() && rr_Rule(7) && rec_playerRecord.g_playerCash <= 0) {   /* hardcore mode (user 2026-12-20): out of money = game over, the saves are wiped */
        void rr_HardcoreGameOver(void);
        strcpy(g_note, "GAME OVER.  You're flat broke - and this is hardcore mode.  Your saved games have been wiped.  Start a new Big Game to ride again."); strcpy(g_noteTitle, "Game Over");
        rr_HardcoreGameOver(); ArsLog("hardcore: game over, saves wiped");
    }
    if (!BigGame()) { g_wpnStolen = 0; return; }
    StolenBack();
    t[0] = 0;
    for (w = 1; w < RRA_N; w++) if (g_wpnStolen >> w & 1 && strlen(t) < 120) { sprintf(t + strlen(t), "%sThe %s you stole went back to its owner.", n++ ? "  " : "", g_rraWeapons[w].name); }
    g_wpnStolen = 0;
    if (!n) return;
    if (g_note[0] && strlen(g_note) + strlen(t) + 4 < sizeof g_note) { strcat(g_note, "\n\n"); strcat(g_note, t); }
    else if (!g_note[0]) { strcpy(g_note, t); strcpy(g_noteTitle, "Weapons"); }
    ArsLog(t);
}
static void RaceEndMain(void)
{
    char m1[24], m2[24];
    const char *by, *tg;
    g_offerMade = 0;   /* (Schmooze offers: one round per race) */
    g_adrUntil = 0;
    if (BigGame()) { static unsigned ds; ds = ds * 1103515245u + 12345u + GetTickCount(); g_arsenal.s.pad2[0] = (unsigned char)(10 + (ds >> 16) % 11); g_unsavedChanges = 1; }   /* (the shop's discount: 10-20 % off until the next race - user 2026-12-20) */
    if (BigGame() && g_nitroAdded) {   /* the nitro packs burnt: the charges used beyond the bike's own */
        int used = g_nitroAdded - rec_hudScoreStep.g_hudFlashCount, packs;   /* (base + added - left, less the base: the bike's own go first) */
        char b[64];
        if (used > g_nitroAdded) used = g_nitroAdded;
        packs = used > 0 ? (used + RRA_NITRO_SHOTS - 1) / RRA_NITRO_SHOTS : 0;   /* (a pack opened is a pack gone) */
        if (packs) { g_arsenal.s.nitroPacks = (unsigned char)(g_arsenal.s.nitroPacks - packs); g_unsavedChanges = 1; }
        sprintf(b, "race end: %d pack charges used, %d packs gone", used > 0 ? used : 0, packs); ArsLog(b);
        g_nitroAdded = 0;
    }
    if (!BigGame() || !g_arsenal.s.bountyChar) return;
    by = rr_CharacterNameOf(g_arsenal.s.bountyBy); tg = rr_CharacterNameOf(g_arsenal.s.bountyChar);
    if (!g_bountyIn) {
        sprintf(g_note, "%s never showed up for that race.  The deal with %s stands for your next one.", tg, by);
        strcpy(g_noteTitle, "Bounty");
        return;
    }
    if (g_bountyDone) {
        rec_playerRecord.g_playerCash += g_arsenal.s.bountyReward;
        sprintf(g_note, "You put %s on the pavement.  %s slips you %s.", tg, by, Money(m1, g_arsenal.s.bountyReward));
        strcpy(g_noteTitle, "Bounty collected");
        rr_RepAdd(g_arsenal.s.bountyBy, 2, "bounty done");   /* (the -10 .. +10 scale since 2026-12-21: race\rules.c) */
    } else {
        int pay = g_arsenal.s.bountyPenalty < rec_playerRecord.g_playerCash ? g_arsenal.s.bountyPenalty : rec_playerRecord.g_playerCash;
        rec_playerRecord.g_playerCash -= pay;
        sprintf(g_note, "%s is still standing.  %s wanted %s for the failed job and takes %s.", tg, by, Money(m1, g_arsenal.s.bountyPenalty), Money(m2, pay));
        strcpy(g_noteTitle, "Bounty failed");
        rr_RepAdd(g_arsenal.s.bountyBy, -1, "bounty failed");
    }
    ArsLog(g_note);
    g_arsenal.s.bountyChar = 0; g_arsenal.s.bountyBy = 0; g_arsenal.s.bountyReward = g_arsenal.s.bountyPenalty = 0;
    g_unsavedChanges = 1;
}

/* ---- The Street: Hurt Hardware (menutrim.c points the item's action here) ---- */
int __fastcall rr_StreetShop(int *item)
{
    (void)item;
    g_arsenal.bigGame = BigGame();
    g_arsenal.unsaved = 0;
    ShopFacts();
    {   /* test switch RR_ARS_OWN=<w>:<wear>[,<w>:<wear>]: the player owns those weapons (<wear> is ignored since 2026-12-26; the first carried), and $5,000 more - the shop's
           repair / sell / two-weapon limit without racing first */
        char e[64], *p = e; int first = 1;
        if (GetEnvironmentVariableA("RR_ARS_OWN", e, sizeof e) > 0) {
            while (*p) { int w = 0, v = 0; while (*p >= '0' && *p <= '9') w = w * 10 + *p++ - '0'; if (*p == ':') { p++; while (*p >= '0' && *p <= '9') v = v * 10 + *p++ - '0'; }
                if (w > 0 && w < RRA_N) { g_arsenal.s.owned |= (unsigned short)(1 << w); (void)v; if (!RraRanged(w)) { if (first) RraCarry(&g_arsenal.s, w); else if (!RraSlot(&g_arsenal.s, 1)) RraSlot(&g_arsenal.s, 1) = (unsigned char)w; first = 0; } }
                while (*p && *p != ',') p++; if (*p) p++; }
            rec_playerRecord.g_playerCash += 5000; SetEnvironmentVariableA("RR_ARS_OWN", NULL);
            if (GetEnvironmentVariableA("RR_WINGMEN", e, sizeof e) > 0) g_arsenal.s.wingmen = (unsigned char)(e[0] - '0' > 3 ? 3 : e[0] - '0'); }
    }
    if (!ShimCall("RR_WeaponShop")) return 0;
    if (g_arsenal.unsaved) g_unsavedChanges = 1;
    return (*(int *)&rec_menuScreen.g_menuScreen);   /* (rebuilt: the cash line) */
}

/* ---- Schmooze: an offer in the rider's own words, under the quote, answered on the page (Yes / No) ---- */
typedef struct { int kind, price, what, extra, sel, answered, declined; char text[200], reply[120]; } OfferT;
static OfferT g_offer;   /* kind 0 = none on this page */
static OfferT g_offerOf[8 + 1];   /* each rider's offer this round (user 2026-12-20: every rider offers; declining keeps it; a race won or lost resets them): kind 0 = taken / none */
static unsigned char g_offerHas[8 + 1];   /* rider c's offer was made (taken or not) */
RR_DATA(int, tbl_controlRecords);
void __fastcall rr_MenuItemDraw(unsigned *it, unsigned *it2);   /* ui\menu_widgets.c */

/* the expendables Schmooze sells (offer kind 6): medikit, adrenaline, police scanner, nitro pack, police bribe */
#define SUP_N 6   /* (5: the repair kit) */
static unsigned char *SupPtr(int i) { RrArsenalSave *a = &g_arsenal.s; return i == 0 ? &a->medikits : i == 1 ? &a->adrenaline : i == 2 ? &a->scanners : i == 3 ? &a->nitroPacks : i == 4 ? &a->bribes : &a->repairKits; }
static int SupHave(int i) { return *SupPtr(i); }
static int SupMax(int i) { return i == 0 ? RRA_MEDIKIT_MAX : i == 1 ? RRA_ADREN_MAX : i == 2 ? RRA_SCAN_MAX : i == 3 ? RRA_NITRO_MAX : i == 4 ? RRA_BRIBE_MAX : RRA_REPAIR_MAX; }
static int SupPrice(int i) { return i == 0 ? RRA_MEDIKIT_PRICE : i == 1 ? RRA_ADREN_PRICE : i == 2 ? RRA_SCAN_PRICE : i == 3 ? RRA_NITRO_PRICE : i == 5 ? RRA_REPAIR_PRICE : RraBribePrice((unsigned char)rec_playerRecord.g_playerLevel); }
static const char *SupName(int i) { static const char *const n[SUP_N] = { "Medikit", "Adrenaline Shot", "Scanner", "Nitro Pack", "Police Bribe", "Repair Kit" }; return n[i]; }
/* the offer of character `by`: 1 = a bounty, 2 = a weapon, 3 = an upgrade (0 = nothing to offer); fills text, *price, *what, *extra.  Short: it is
   drawn under the rider's quote in the page's text box */
const char *rr_GangName(int leader); int rr_SchmoozeInfo(int c, int *a, int *b, int *qa, int *qb);
#define GANG_GAP "\xA0\xA0\xA0\xA0"   /* (non-breaking spaces after a gang's name in an offer: ui\menu_widgets.c draws the gang's symbol there - user 2026-12-22 "where it says the gang
                                                name it should put the symbol next to it") */
static int MakeOffer(int by, char *text, int *price, int *what, int *extra)
{
    char e[16], m1[24], m2[24];
    int kinds[8], nk = 0, nm, k, forced = 0, cash = rec_playerRecord.g_playerCash, w, i, lvl = (unsigned char)rec_playerRecord.g_playerLevel;
    int cand[RRA_N], nc, charm[RRC_N], nch, rr_RepShown(void), rr_Rep(int c);
    int top = rr_RepShown() && rr_Rep(by) >= 10;   /* (the reputation with him at its +10 top: a deal can't raise it - he gives a bit more cash instead, user 2026-12-22 "for the offers
                                                      if you have max reputation it just gives abit more cash": a bounty / knockout pays 25 % more, a sale is 15 % cheaper) */
#define TOPPAY(p) (top ? ((p) * 5 / 4 + 25) / 50 * 50 : (p))
#define TOPSALE(p) (top ? (p) * 85 / 100 / 10 * 10 : (p))
    if (GetEnvironmentVariableA("RR_OFFERLEVEL", e, sizeof e) > 0 && e[0] >= '1' && e[0] <= '5') lvl = e[0] - '1';   /* (test switch: the offers as at level 1..5) */
    if (GetEnvironmentVariableA("RR_SCHMOOZE_OFFER", e, sizeof e) > 0) forced = e[0] == 'b' ? 1 : e[0] == 'w' ? 2 : e[0] == 'u' ? 3 : e[0] == 'c' ? (e[1] == 'r' ? 7 : e[1] && e[2] == 'a' && e[3] == 'o' ? 8 : 4) : e[0] == 'k' ? 5 : e[0] == 's' ? 6 : 0;   /* (bounty, weapon, upgrade, charm, knockout, supply, crash, chaos) */
    if (!g_arsenal.s.bountyChar) kinds[nk++] = 1;
    if (!g_arsenal.s.koBy && rr_Rule(6)) kinds[nk++] = 5;   /* (the knockout bounty: rules.c RULE_BOUNTY) */
    if (!RraJob(&g_arsenal.s, 0)[0] && rr_Rule(6)) kinds[nk++] = 7;
    if (!RraJob(&g_arsenal.s, 1)[0] && rr_Rule(6)) kinds[nk++] = 8;
    nm = nk;   /* (the jobs; then what the store sells too) */
    /* (user 2026-12-20: "the offers shouldn't offer weapons - only expendables the player hasn't maxed out on": kind 6, a spare of a supply the player is not full of) */
    for (nc = 0, w = 0; w < SUP_N; w++) if (SupHave(w) < SupMax(w) && SupPrice(w) * 60 / 100 <= cash && (w != 4 || rr_Rule(5))) cand[nc++] = w;
    if (nc) kinds[nk++] = 6;
    nch = 0; (void)charm;
    if (forced) { for (i = 0; i < nk && kinds[i] != forced; i++) {} if (i == nk) return 0; k = forced; }
    else { if (!nk) return 0; k = nm && (nk == nm || rand() % 100 >= 15) ? kinds[rand() % nm] : kinds[nk - 1]; }   /* (every rider has something to offer: mostly a job - a store item about one time in
                                                                     seven, user 2027-01-02 "offer less hardware shop items and it should be more bounty related missions"; it was one in three) */
    if (k == 1) {
        int t, c[8], n = 0;
        for (t = 1; t <= 8; t++) if (t != by && t != rec_playerRecord.g_playerCharacter) c[n++] = t;
        if (!n) return 0;
        t = c[rand() % n];
        *what = t;
        *price = TOPPAY(500 + lvl * 600 + rand() % 5 * 50);   /* (cash offers rise with the level reached) */
        *extra = *price / 2;
        sprintf(text, "Knock the leader of the %s" GANG_GAP " off the bike next race and %s is yours.  Blow it, you owe me %s.", rr_GangName(t), Money(m1, *price), Money(m2, *extra));   /* (the gang, not the leader's
                                                                     name - user 2026-12-22; GANG_GAP: room for its symbol) */
    } else if (k == 5) {   /* knock off N riders next race - never the one asking (user, 2026-12-20 "bounty for knocking off X amount of players per course - but you have to avoid knocking
                              the person who is requesting it otherwise its forfeit") */
        *what = 1 + lvl / 2 + rand() % 2;
        *price = TOPPAY(250 * *what + lvl * 400 + rand() % 4 * 50);
        {   int ea = 0, eb = 0, qa, qb, pc = (unsigned char)rec_playerRecord.g_playerCharacter, t;
            rr_SchmoozeInfo(by, &ea, &eb, &qa, &qb);
            t = ea >= 1 && ea <= 8 && ea != by && ea != pc ? ea : eb >= 1 && eb <= 8 && eb != by && eb != pc ? eb : 0;
            if (!t) { int c[8], n = 0, q; for (q = 1; q <= 8; q++) if (q != by && q != pc) c[n++] = q; t = c[rand() % n]; }
            *extra = t; }   /* (the rival gang: its leader's character) */
        sprintf(text, "Put down %d of the %s" GANG_GAP " next race and %s is yours.  Touch me or any of my gang and the deal's off.", *what, rr_GangName(*extra), Money(m1, *price));
    } else if (k == 7) {   /* make N riders crash, any gang but the asker's: 1-2 of them at level 1, 4-5 at level 5 */
        static const unsigned char cn[5] = { 1, 2, 2, 3, 4 };
        *what = cn[lvl > 4 ? 4 : lvl] + rand() % 2;
        *price = TOPPAY(250 * *what + lvl * 350 + rand() % 4 * 50);
        *extra = 0;
        sprintf(text, "Make %d rider%s crash next race, any gang but mine, and %s is yours.  Put down me or any of my gang and the deal's off.", *what, *what == 1 ? "" : "s", Money(m1, *price));
    } else if (k == 8) {   /* chaos: anyone at all, 2 at level 1 .. RRA_JOB_MAX at level 5 (user 2027-01-02 "at most it will be 6 but much lower at lower levels ... the bounty should also increase") */
        *what = 2 + (lvl > 4 ? 4 : lvl);
        *price = TOPPAY(300 * *what + lvl * 400 + rand() % 4 * 50);
        *extra = 0;
        sprintf(text, "I want chaos.  Knock %d riders off their bikes next race - anybody, I don't care who - and %s is yours.", *what, Money(m1, *price));
    } else if (k == 6) {
        w = cand[rand() % nc];
        *what = w;
        *price = TOPSALE(SupPrice(w) * (60 + rand() % 4 * 5) / 100 / 10 * 10);
        sprintf(text, "Got a spare %s that fell off a truck.  %s, cash.  Hurt Hardware wants %s.", SupName(w), Money(m1, *price), Money(m2, SupPrice(w)));
    } else if (k == 2) {
        w = cand[rand() % nc];
        *what = w;
        *price = TOPSALE(g_rraWeapons[w].price * (55 + rand() % 3 * 5) / 100 / 10 * 10);
        sprintf(text, "Got a %s that fell off a truck.  %s, cash.  Hurt Hardware wants %s.", g_rraWeapons[w].name, Money(m1, *price), Money(m2, g_rraWeapons[w].price));
    } else if (k == 4) {
        int c = charm[rand() % nch];
        *what = c;
        *price = TOPSALE(g_rraCharms[c].price * (50 + rand() % 3 * 5) / 100 / 10 * 10);
        sprintf(text, "This %s brought me luck.  Yours for %s.", g_rraCharms[c].name, Money(m1, *price));
    } else {
        int lv = g_arsenal.s.dmgLv[w];   /* (damage only: no reach upgrades - user 2026-12-21) */
        if (lv >= RraDmgMax(w)) return 0;
        *what = 0;
        *price = TOPSALE(RraUpgradeCost(w, lv) / 2 / 10 * 10);
        if (*price > cash) return 0;
        sprintf(text, "I can weight that %s of yours so it hits harder.  %s.", g_rraWeapons[w].name, Money(m1, *price));
    }
    return k;
#undef TOPPAY
#undef TOPSALE
}

/* a kept offer whose subject is gone (another rider's deal took the bounty, the weapon / charm is owned now, the upgrade is maxed) */
static int OfferStale(const OfferT *o)
{
    int w = g_arsenal.s.equipped;
    switch (o->kind) {
    case 1: return g_arsenal.s.bountyChar != 0;
    case 5: return g_arsenal.s.koBy != 0;
    case 7: case 8: return RraJob(&g_arsenal.s, o->kind - 7)[0] != 0;
    case 6: return SupHave(o->what) >= SupMax(o->what);
    case 2: return RraOwns(&g_arsenal.s, o->what);
    case 4: return RraCharm(&g_arsenal.s, o->what);
    case 3: return w <= 0 || g_arsenal.s.dmgLv[w] >= RraDmgMax(w);
    }
    return 0;
}

/* race_messages.c (CommentaryText, the Schmooze page): character c talks - in a Big Game, once between races, maybe with an offer */
static void RollOffer(int c)   /* rider c's offer for this round */
{
    char b[300];
    memset(&g_offerOf[c], 0, sizeof g_offerOf[c]);
    g_offerOf[c].kind = MakeOffer(c, g_offerOf[c].text, &g_offerOf[c].price, &g_offerOf[c].what, &g_offerOf[c].extra);
    g_offerHas[c] = 1;
    if (g_offerOf[c].kind) {
        sprintf(b, "schmooze: offer %d from %d (what %d, $%d): %s", g_offerOf[c].kind, c, g_offerOf[c].what, g_offerOf[c].price, g_offerOf[c].text);
        ArsLog(b);
    }
}
/* the round's offers: all eight riders' rolled together the first time they are wanted after a race (user 2026-12-20: "each time i go into schmooze it shouldn't refresh
   the offers. only on win or lose should new offers come in") - a visit only shows what is already there */
static void EnsureRound(void)
{
    int c;
    if (g_offerMade) return;
    memset(g_offerOf, 0, sizeof g_offerOf); memset(g_offerHas, 0, sizeof g_offerHas); g_offerMade = 1;   /* (reset by every race end) */
    for (c = 1; c <= 8; c++) { if (c == (unsigned char)rec_playerRecord.g_playerCharacter) { g_offerHas[c] = 1; continue; } RollOffer(c); }   /* (not the player's own character: he offers himself nothing) */
}
void rr_ArsenalSchmoozeChar(int c)
{
    g_schmoozeChar = c;
    memset(&g_offer, 0, sizeof g_offer);
    if (!BigGame() || c < 1 || c > 8) return;
    EnsureRound();
    if (OfferStale(&g_offerOf[c])) RollOffer(c);   /* (what it offered is gone - another deal took it: a fresh one) */
    g_offer = g_offerOf[c];   /* (a declined offer is still there on the next visit) */
    { char e[4]; if (GetEnvironmentVariableA("RR_TEST_OFFERNO", e, sizeof e) > 0) g_offer.sel = 1; }   /* (test switch: the offer opens with No picked - a picture of that state) */
}
/* ui\menu_widgets.c (the Schmooze page's top right panel): rider c's open offer in a few words; 0 = none */
int rr_ArsenalOfferBrief(int c, char *out, int n)
{
    const OfferT *o; char m[24], t[80];
    if (!BigGame() || c < 1 || c > 8) return 0;
    EnsureRound();
    o = &g_offerOf[c];
    if (!o->kind || OfferStale(o)) return 0;
    Money(m, o->price);
    switch (o->kind) {
    case 1: sprintf(t, "Bounty: leader of the %s, %s", rr_GangName(o->what), m); break;
    case 2: sprintf(t, "%s, %s", g_rraWeapons[o->what].name, m); break;
    case 3: sprintf(t, "Weapon upgrade, %s", m); break;
    case 4: sprintf(t, "%s, %s", g_rraCharms[o->what].name, m); break;
    case 5: sprintf(t, "Knockout %d of %s, %s", o->what, rr_GangName(o->extra), m); break;
    case 7: sprintf(t, "Crash %d riders, %s", o->what, m); break;
    case 8: sprintf(t, "Chaos: knock %d off, %s", o->what, m); break;
    default: sprintf(t, "%s, %s", SupName(o->what), m); break;
    }
    lstrcpynA(out, t, n);
    return o->kind;
}

/* ui\menu_widgets.c (the Schmooze page's standing panel): who is talking (1..8) */
int rr_ArsenalSchmoozeWho(void) { return g_schmoozeChar; }

/* ui\menu_widgets.c (the Schmooze page's Who's Who): the bounty's target (0 = none) and who pays */
/* the offers the player has accepted and not finished (Der Panzer Klub's panel, user 2026-12-20): 0 = the bounty, 1 = the knockout deal; 2 the crash job, 3 the chaos job */
/* in parts, for the panels' rows of symbols (user 2026-12-22 "on the der panzer club accepted offers can you use the symbols to simplify the message"): *target = the
   gang (leader) to hit, *n = how many (a knockout deal; 1 a bounty), *reward dollars, *by = the gang paying.  0 = none */
int rr_ArsenalAcceptedParts(int i, int *target, int *n, int *reward, int *by)
{
    if (!BigGame()) return 0;
    if (i == 0 && g_arsenal.s.bountyChar >= 1 && g_arsenal.s.bountyChar <= 8) { *target = g_arsenal.s.bountyChar; *n = 1; *reward = g_arsenal.s.bountyReward; *by = g_arsenal.s.bountyBy; return 1; }
    if (i == 1 && g_arsenal.s.koN && g_arsenal.s.koBy >= 1 && g_arsenal.s.koBy <= 8) { *target = g_arsenal.s.pad2[1]; *n = g_arsenal.s.koN; *reward = g_arsenal.s.koReward; *by = g_arsenal.s.koBy; return 1; }
    if (i == 2 || i == 3) { const unsigned char *j = RraJob(&g_arsenal.s, i - 2); if (!j[0]) return 0; *target = 0; *n = j[1]; *reward = j[2] * 50; *by = j[0]; return 1; }
    return 0;
}
int rr_ArsenalBounty(int *by) { *by = g_arsenal.s.bountyBy; return BigGame() ? g_arsenal.s.bountyChar : 0; }

/* what an answer does to the reputation (user 2026-12-20: "show the impact of the decision on the schmooze screen on the reputation"): accepting pleases the one asking
   (+4 a bounty or a knockout deal, +2 a sale); a bounty also marks its target (-4); turning an offer down costs -1, the first time only */
static void Impact(int yes, int *c1, int *d1, int *c2, int *d2)
{
    *c1 = *c2 = *d1 = *d2 = 0;
    if (!g_offer.kind || g_schmoozeChar < 1 || g_schmoozeChar > 8) return;
    *c1 = g_schmoozeChar;
    if (yes) { *d1 = 1; if (g_offer.kind == 1) { *c2 = g_offer.what; *d2 = -1; } else if (g_offer.kind == 5) { *c2 = g_offer.extra; *d2 = -1; } }   /* (+1 / -1 on the -10 .. +10 scale since
                                                                     2026-12-21; was +4 / +2 / -4 of 100.  The knockout deal's target gang -1 too: user 2026-12-22 "when putting down another gang it
                                                                     should show the reputation impact should be -1 of the target gang") */
    else *d1 = 0;   /* (turning an offer down costs nothing - user 2026-12-20: "there is no reputation for not taking offers") */
}
int rr_RepShown(void), rr_Rep(int c);
/* ui\menu_widgets.c (under the standing): "Yes: Axle +4, Jon -4   No: Axle -1" for the open offer; 0 = none */
int rr_ArsenalOfferImpact(char *out, int n)
{
    char *nm; int a, da, b, db, i; char t[96];
    if (!g_offer.kind || g_offer.answered || !rr_RepShown() || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    out[0] = 0;
    for (i = 1; i >= 0; i--) {
        Impact(i, &a, &da, &b, &db);
        nm = rr_CharacterNameOf((unsigned char)a);
        if (!da && !db) sprintf(t, "%s: no change", i ? "Yes" : "No");
        else if (db) { char n2[24]; lstrcpynA(n2, rr_CharacterNameOf((unsigned char)b), sizeof n2); sprintf(t, "%s: %s %+d, %s %+d", i ? "Yes" : "No", nm, da, n2, db); }
        else if (da > 0 && rr_Rep(a) >= 10) sprintf(t, "%s: %s at max - a better deal", i ? "Yes" : "No", nm);   /* (MakeOffer: the price is the reward) */
        else sprintf(t, "%s: %s %+d", i ? "Yes" : "No", nm, da);
        lstrcpynA(out + lstrlenA(out), t, n - lstrlenA(out)); if (i) lstrcpynA(out + lstrlenA(out), "     ", n - lstrlenA(out));
    }
    return 1;
}
/* the same, in parts, for the Schmooze panel's drawn line (user 2026-12-22 "it should list the gang name and show the symbol and the impact to the reputation of that symbol next
   to it"): what answer `yes` does - gang a by da, gang b by db (0 = none); *top = a's at the most already (a better deal instead).  0 = no open offer */
int rr_ArsenalOfferImpactParts(int yes, int *a, int *da, int *b, int *db, int *top)
{
    if (!g_offer.kind || g_offer.answered || !rr_RepShown() || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    Impact(yes, a, da, b, db); *top = *da > 0 && rr_Rep(*a) >= 10;
    return 1;
}
/* the open offer's target gang (its leader 1..8: a bounty's or a knockout deal's), 0 = none - its symbol goes after its name in the text (GANG_GAP) */
int rr_ArsenalOfferTarget(void)
{
    if (!g_offer.kind || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    return g_offer.kind == 1 ? g_offer.what : g_offer.kind == 5 ? g_offer.extra : 0;
}
/* what failing the accepted deal costs (user 2026-12-22 "it should show the impact of failing the offer too"): 1 = a bounty - the one asking *dFail (-1) and *money (the
   penalty, dollars); 5 = a knockout deal - no pay (*dFail 0) but touching the one asking or his gang forfeits it, *dForfeit (-2); 0 = nothing to fail.  *by = the one asking
   (rules: arsenal.c RaceEndBounty "bounty failed", race\rules.c RaceEndKo "knockout bounty forfeited") */
int rr_ArsenalOfferFail(int *by, int *dWin, int *dFail, int *money, int *dForfeit)   /* (*dWin: what doing the job adds for the one asking: +2, both kinds) */
{
    *by = g_schmoozeChar; *dWin = *dFail = *money = *dForfeit = 0;
    if (!g_offer.kind || g_offer.answered || !rr_RepShown() || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a || g_schmoozeChar < 1 || g_schmoozeChar > 8) return 0;
    if (g_offer.kind == 1) { *dWin = 2; *dFail = -1; *money = g_offer.extra; return 1; }
    if (g_offer.kind == 5 || g_offer.kind == 7) { *dWin = 2; *dForfeit = -2; return 5; }
    if (g_offer.kind == 8) { *dWin = 2; return 8; }   /* (chaos: nobody is off limits, nothing to forfeit) */
    return 0;
}
/* how many lines the offer's answer area needs (ui\menu_widgets.c draws there): the buttons, then Success / Failure (and the knockout deal's "hit their gang") */
static int OfferLines(void) { return g_offer.kind == 1 || g_offer.kind == 8 ? 7 : g_offer.kind == 5 || g_offer.kind == 7 ? 8 : 4; }

/* ui\menu_widgets.c (the Schmooze page's text): the offer under the quote, and the last line - "[ Yes ]   No" / "Yes   [ No ]" (*sel = the one
   picked) or the reply.  0 = no offer on this page */
int rr_ArsenalOffer(const char **text, const char **last, int *sel)
{
    if (!g_offer.kind || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    *text = g_offer.text; *sel = g_offer.answered ? -1 : g_offer.sel;
    {   static char rep[200], pad[40]; int i, n = OfferLines(); pad[0] = 0; for (i = 1; i < n; i++) strcat(pad, " \n"); strcat(pad, " ");   /* (OfferLines free lines) */
        sprintf(rep, "%.120s\n%s", g_offer.reply, pad);   /* (the reply as tall as the buttons it replaces: a shorter text left the old standing panel under the new one) */
        *last = g_offer.answered ? rep : pad; }   /* (three lines kept free: ui\menu_widgets.c draws the Yes / No buttons there side by side and the picked answer's reputation
                                                                     change under them - user 2026-12-22 "make the yes and no buttons abit more visual ... side by side ... just show the impact of the
                                                                     current selection below") */
    return 1;
}
static int g_yesNo[4];   /* the Yes / No line as laid out in the frame (left, top, right, bottom; the window's sharp text may wrap a line more or less) */
void rr_ArsenalOfferPlaces(const int *line) { memcpy(g_yesNo, line, sizeof g_yesNo); }

static void Redraw(void)
{
    unsigned *it = (unsigned *)(&tbl_controlRecords)[0];
    if (it) rr_MenuItemDraw(it, it);
    InvalidateRect(g_mainWindow, NULL, TRUE);
}
static int Answer(int yes)   /* 1 = done with this rider: on to the next one; 0 = the page stays (not enough cash) */
{
    char b[160], m[24];
    const char *tg = g_offer.kind == 1 ? rr_CharacterNameOf((unsigned char)g_offer.what) : "";
    const int declined = !yes;   /* (a No picked: no reply either, on to the next offer - user 2026-12-22 "when pushing no or yes dont have the reply just go to the next offer") */
    g_offer.answered = 1;
    if (!yes) {
        int c1, d1, c2, d2; strcpy(g_offer.reply, "Suit yourself.");
        Impact(0, &c1, &d1, &c2, &d2); if (d1) rr_RepAdd(c1, d1, "turned the offer down");
        g_offerOf[g_schmoozeChar >= 1 && g_schmoozeChar <= 8 ? g_schmoozeChar : 0].kind = 0;   /* (turned down: gone for good - it cost reputation - until the next race's new round; user 2026-12-20) */
    }
    else if (g_offer.kind != 1 && g_offer.kind != 5 && g_offer.kind < 7 && g_offer.price > rec_playerRecord.g_playerCash) { sprintf(g_offer.reply, "You're %s short.  Come back with cash.", Money(m, g_offer.price - rec_playerRecord.g_playerCash)); yes = 0; }
    else {
        if (g_offer.kind == 5) {
            g_arsenal.s.koBy = (unsigned char)g_schmoozeChar; g_arsenal.s.koN = (unsigned char)g_offer.what; g_arsenal.s.koReward = g_offer.price; g_arsenal.s.pad2[1] = (unsigned char)g_offer.extra;
            sprintf(g_offer.reply, "Deal.  %d of the %s.  And keep your hands off my gang.", g_offer.what, rr_GangName(g_offer.extra));
        } else if (g_offer.kind >= 7) {
            unsigned char *j = RraJob(&g_arsenal.s, g_offer.kind - 7); int p = g_offer.price / 50;
            j[0] = (unsigned char)g_schmoozeChar; j[1] = (unsigned char)g_offer.what; j[2] = (unsigned char)(p > 255 ? 255 : p); strcpy(g_offer.reply, "Deal.");
        } else if (g_offer.kind == 1) {
            g_arsenal.s.bountyChar = (unsigned char)g_offer.what; g_arsenal.s.bountyBy = (unsigned char)g_schmoozeChar;
            g_arsenal.s.bountyReward = g_offer.price; g_arsenal.s.bountyPenalty = g_offer.extra;
            sprintf(g_offer.reply, "Deal.  %s is marked on your course map.", tg);
        } else {
            int w = g_arsenal.s.equipped;
            rec_playerRecord.g_playerCash -= g_offer.price;
            if (g_offer.kind == 6) { (*SupPtr(g_offer.what))++; sprintf(g_offer.reply, "Pleasure doing business.  You carry %d %s now.", SupHave(g_offer.what), SupName(g_offer.what)); }
            else if (g_offer.kind == 4) { RraCharmBuy(&g_arsenal.s, g_offer.what, RraCharmMax(rec_playerRecord.g_playerLevel)); sprintf(g_offer.reply, "Look after the %s.  It works.", g_rraCharms[g_offer.what].name); }
            else if (g_offer.kind == 2) { g_arsenal.s.owned |= (unsigned short)(1 << g_offer.what); if (RraRanged(g_offer.what)) RraRangedSlot(&g_arsenal.s) = (unsigned char)g_offer.what; else RraCarry(&g_arsenal.s, g_offer.what); sprintf(g_offer.reply, RraRanged(g_offer.what) ? "Pleasure doing business.  The %s is your ranged weapon now." : "Pleasure doing business.  You carry the %s now.", g_rraWeapons[g_offer.what].name); }
            else { g_arsenal.s.dmgLv[w]++; sprintf(g_offer.reply, "Done.  Your %s is better already.", g_rraWeapons[w].name); }
        }
        g_unsavedChanges = 1;
        {   int c1, d1, c2, d2; Impact(1, &c1, &d1, &c2, &d2); if (d1) rr_RepAdd(c1, d1, "took the offer"); if (d2) rr_RepAdd(c2, d2, g_offer.kind == 5 ? "his gang marked for a knockout deal" : "marked for a bounty"); }
        if (g_schmoozeChar >= 1 && g_schmoozeChar <= 8) g_offerOf[g_schmoozeChar].kind = 0;   /* (taken: gone; a decline keeps the offer) */
    }
    sprintf(b, "schmooze: answered %s", yes ? "yes" : "no");
    ArsLog(b);
    if (yes || declined) return 1;   /* (user 2026-12-21 "when accepting an offer dont update the message just go to the next offer", a No too since 2026-12-22: no reply shown, the same press
                                goes on to the next rider.  An Enter was posted to the main window for that, which the page's item never saw: the answer went in but the page stayed until
                                he pressed again - user 2027-01-02 "i have to push the ok button twice".  "You're $X short" still shows: that Yes did not go through) */
    Redraw();
    return 0;
}
/* window.c (a key on a menu item): on an open offer Left / Right pick Yes / No, Y / N answer at once.  1 = taken, 2 = answered: on to the next rider */
int rr_ArsenalOfferKey(int vk)
{
    if (!g_offer.kind || g_offer.answered || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    if (vk == VK_LEFT || vk == VK_RIGHT || vk == 0x64 || vk == 0x66 || vk == VK_UP || vk == VK_DOWN || vk == 0x68 || vk == 0x62) { g_offer.sel ^= 1; Redraw(); return 1; }   /* (Up / Down too: Yes over No) */
    if (vk == 'Y' || vk == 'N') return 1 + Answer(vk == 'Y');
    return 0;
}
/* menu_pages.c rr_ResultPageStep (Enter / a click on the page): an open offer is answered with the choice, then the next rider comes.  1 = taken: the page stays */
int rr_ArsenalOfferEnter(void)
{
    if (!g_offer.kind || g_offer.answered || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    return !Answer(g_offer.sel == 0);
}
/* window.c (a click on the Schmooze page, frame pixels x, y): on an open offer only a click on the Yes / No line counts - its left part Yes, the rest
   No (a line's height of slack: the window's text may wrap a line more or less).  1 = taken (ignored, or not enough cash), 0 = answered: on to the next rider */
int rr_ArsenalOfferClick(int x, int y)
{
    int h = (g_yesNo[3] - g_yesNo[1]) / 2, mid = (g_yesNo[0] + g_yesNo[2]) / 2;   /* (the two buttons side by side: Yes left, No right) */
    if (!g_offer.kind || g_offer.answered || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    if (x >= g_yesNo[0] - 6 && x < g_yesNo[2] + 6 && y >= g_yesNo[1] - h && y < g_yesNo[3] + h) { g_offer.sel = x >= mid; return !Answer(g_offer.sel == 0); }
    return 1;
}

static void CALLBACK ArsTimer(HWND h, UINT msg, UINT_PTR id, DWORD t)
{
    static int busy;
    (void)msg; (void)t;
    KillTimer(h, id);
    if (busy || !g_note[0]) return;
    busy = 1;
    {   char n[sizeof g_note], tt[sizeof g_noteTitle];
        strcpy(n, g_note); strcpy(tt, g_noteTitle); g_note[0] = 0;
        Ask(n, tt, MB_OK); }
    busy = 0;
}

/* menu_screen.c rr_MenuScreenShow: screen s is up.  A message left by the race comes on the first screen
   after it (a timer: once the page is drawn) */
void rr_ArsenalScreen(int s)
{
    if (s != 0x1a) memset(&g_offer, 0, sizeof g_offer);
    if (g_note[0]) SetTimer(g_mainWindow, 0x5a11, 400, ArsTimer);
}
