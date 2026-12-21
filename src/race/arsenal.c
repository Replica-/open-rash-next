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
static char g_note[400], g_noteTitle[48];   /* a message for the next menu screen (the bounty's outcome) */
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
        if (h != INVALID_HANDLE_VALUE) { WriteFile(h, t, (DWORD)strlen(t), &n, NULL); WriteFile(h, "\r\n", 2, &n, NULL); CloseHandle(h); } }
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
        if (g_arsenal.s.dmgLv[w] > RRA_MAXLV) g_arsenal.s.dmgLv[w] = RRA_MAXLV;
        if (g_arsenal.s.reachLv[w] > RRA_MAXLV) g_arsenal.s.reachLv[w] = RRA_MAXLV;
        if (g_arsenal.s.backLv[w] > RRA_MAXLV) g_arsenal.s.backLv[w] = RRA_MAXLV;
        if (g_arsenal.s.wear[w] > RRA_WEAR_BROKEN || !w) g_arsenal.s.wear[w] = w ? RRA_WEAR_BROKEN : 0;
    }
    if (g_arsenal.s.bootDmg > RRA_MAXLV) g_arsenal.s.bootDmg = RRA_MAXLV;
    if (g_arsenal.s.bootPush > RRA_MAXLV) g_arsenal.s.bootPush = RRA_MAXLV;
    if (g_arsenal.s.adrenaline > RRA_ADREN_MAX) g_arsenal.s.adrenaline = RRA_ADREN_MAX;
    if (g_arsenal.s.scanners > RRA_SCAN_MAX) g_arsenal.s.scanners = RRA_SCAN_MAX;
    if (g_arsenal.s.jailCards > RRA_JAIL_MAX) g_arsenal.s.jailCards = RRA_JAIL_MAX;
    g_arsenal.s.gearBits &= 0x7c;   /* (bits 0-1 were the insurance plan: gone, user 2026-12-20) */
    if (g_arsenal.s.scanners) g_arsenal.s.scanners = 1;   /* (the police scanner is a once-off purchase now) */
    if (g_arsenal.s.pad2[2] > RRA_BARM_MAX) g_arsenal.s.pad2[2] = RRA_BARM_MAX;
    if (g_arsenal.s.vest > 2) g_arsenal.s.vest = 2;   /* (0 none, 1 leather, 2 armoured vest) */
    g_arsenal.s.owned &= (unsigned short)~(1 << RRA_RETIRED);   /* (the wooden bat is gone) */
    g_arsenal.s.dmgLv[RRA_RETIRED] = g_arsenal.s.reachLv[RRA_RETIRED] = g_arsenal.s.backLv[RRA_RETIRED] = g_arsenal.s.wear[RRA_RETIRED] = 0;
    if (g_arsenal.s.equipped == RRA_RETIRED) g_arsenal.s.equipped = 0;
    g_arsenal.s.armGuards = g_arsenal.s.armGuards ? 1 : 0;
    g_arsenal.s.charms &= (1 << RRC_N) - 1;
    if (g_arsenal.s.bountyChar > 8) g_arsenal.s.bountyChar = 0;
    if (g_arsenal.s.bribes > RRA_BRIBE_MAX) g_arsenal.s.bribes = RRA_BRIBE_MAX;
    if (g_arsenal.s.koBy > 8) g_arsenal.s.koBy = 0;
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
static int g_wpnEv, g_wpnEvW; /* the event (RrCourseProgress.wpnEvent: 1 broke, 2 stolen, 3 / 4 not taken) and its weapon */
static int g_wpnBroke;        /* weapons that broke this race (bits): the race-end message */
static int g_wpnStolen;       /* weapons the player took this race (bits): the race-end message */
static int g_guardHeld;       /* the block key is held (this race tick) */
static unsigned g_guardDownT; /* race time the block key went down (+1; 0 = up) */
static unsigned g_guardFxT;   /* race time of the last blow blocked / parried (+1; 0 = none): the HUD, the effects' pace */
static int g_guardFxKind;     /* 1 blocked, 2 parried */
static int g_guardCut;        /* the hit being resolved now was blocked: rr_ArsenalStrength cuts it */
static unsigned g_guardHitT[8];   /* race times (+1) of the blows blocked lately (RRA_GUARD_WINDOW: the guard break) */
static unsigned g_guardBrokenT;   /* race time the broken guard holds again (0 = not broken) */
static int g_guardSide;           /* the nearest rival: -1 on the left, 1 on the right (the guard pose) */
static void GuardReset(void);
static void GuardTick(void);
static int GuardCutPct(void);
static int GuardBroken(void);
static int GuardHits(void);
static int GuardHitsMax(void);
int rr_ArsenalDefend(int a, int b);
void rr_ArsenalHit(int a, int b);
int rr_ArsenalSteal(int a, int cls);
static unsigned RaceT(void) { return (*(unsigned *)&rec_featureAccum1.g_raceTime); }
static int Adrenal(void) { return g_adrUntil && RaceT() < g_adrUntil; }
/* rr_ArsenalPlayerTick: the medikit key (an edge) = one kit, health full again (rider record +0x34 full, +0x38 the cap the regeneration climbs to,
   +0x3c now: the race set-up fills all three the same, RiderPutOnGrid); the adrenaline key = one shot, RRA_ADREN_TICKS of harder hits dealt, softer taken */
static int g_itemSel;          /* the item HUD's selection: 0 medikit, 1 adrenaline (Use item uses it, Next item moves it) */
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
static void Supplies(int self)
{
    static int was[4];
    BYTE keys[256];
    int d[4] = { 0, 0, 0, 0 }, e[4], i, rec = I32(self, 0x1e0);
    char k4[4];
    {   /* test switch RR_HURT=1: the player's health halved once, 10 s into the race (something for a medikit to mend) */
        static int hurt = -1; char e[4];
        if (hurt < 0) hurt = GetEnvironmentVariableA("RR_HURT", e, sizeof e) > 0;
        if (hurt == 1 && rec && RaceT() > 300) { I32(rec, 0x3c) = I32(rec, 0x38) = I32(rec, 0x34) / 2; hurt = 2; ArsLog("race: RR_HURT: health halved"); }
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
    if (e[0]) UseMedikit(rec);
    if (e[1]) UseAdrenaline();
    if (e[3]) { g_itemSel ^= 1; ArsLog(g_itemSel ? "race: item: adrenaline picked" : "race: item: medikit picked"); }
    if (e[2] && !(g_itemSel == 0 ? UseMedikit(rec) : UseAdrenaline())) g_itemNoT = RaceT() + 1;
    if (g_itemSel == 0 ? !g_arsenal.s.medikits && g_arsenal.s.adrenaline : !g_arsenal.s.adrenaline && !Adrenal() && g_arsenal.s.medikits) g_itemSel ^= 1;   /* (none left: onto the other) */
}
/* the taser's charges left this race (user 2026-12-21: "at most 5 charges, you can buy more max charges" - arsenal_api.h RRA_TASER_CHARGES; a shot uses one) */
static int g_taserCh; static unsigned g_taserShotT;
int rr_ArsenalGuarding(void);
/* render\gpu_scene.c (every race frame): the item HUD - what the player has on board (medikits -1 = not a Big Game: no HUD) */
void rr_ArsenalHud(RrCourseProgress *p)
{
    p->medikits = BigGame() ? g_arsenal.s.medikits : -1;
    p->nitro = BigGame() && g_nitroBase > 0 ? rec_hudScoreStep.g_hudFlashCount : -1;
    p->medKey = g_arsenal.medKey ? g_arsenal.medKey : 'H';
    p->adrenaline = g_arsenal.s.adrenaline; p->adrKey = g_arsenal.adrKey ? g_arsenal.adrKey : 'J';
    p->adrLeft = Adrenal() ? (int)(g_adrUntil - RaceT()) : 0;
    p->healAge = g_healT ? (int)(RaceT() + 1 - g_healT) : -1;
    p->scanner = BigGame() && g_scanOn;
    p->ascanner = BigGame() && g_ascanOn;
    p->vrN = BigGame() && (g_arsenal.s.charms >> RRC_GOGGLES & 1) ? -1 : 0;   /* (the VR goggles: -1 = on, gpu_scene.c lists the riders) */
    p->taser = BigGame() && g_arsenal.s.equipped == RRA_TASER && !RraBroken(&g_arsenal.s, RRA_TASER) ? g_taserCh : -1;
    p->taserMax = RRA_TASER_CHARGES(g_arsenal.s.backLv[RRA_TASER]);
    p->taserAge = g_taserShotT && RaceT() + 1 >= g_taserShotT ? (int)(RaceT() + 1 - g_taserShotT) : -1;
    p->itemSel = g_itemSel; p->useKey = (unsigned char)g_arsenal.useKey; p->nextKey = (unsigned char)g_arsenal.nextKey;
    p->itemNoAge = g_itemNoT ? (int)(RaceT() + 1 - g_itemNoT) : -1;
    p->nitroPacks = g_arsenal.s.nitroPacks; p->jailCards = g_arsenal.s.jailCards; p->brass = g_arsenal.s.dmgLv[0] > 0;
    p->wpnIdx = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0;
    {   unsigned t = RaceT();
        p->blockKey = g_arsenal.blockKey ? (unsigned char)g_arsenal.blockKey : 'B';
        p->guarding = g_guardHeld && !GuardBroken();
        p->guardSide = g_guardSide;
        p->guardHits = GuardHits(); p->guardHitsMax = GuardHitsMax();
        p->guardBroken = GuardBroken() ? (int)(g_guardBrokenT - t) : 0;
        p->guardAge = g_guardFxT && t + 1 >= g_guardFxT ? (int)(t + 1 - g_guardFxT) : -1; p->guardKind = g_guardFxKind;
        p->wpnAge = BigGame() && g_wpnEvT && t + 1 >= g_wpnEvT ? (int)(t + 1 - g_wpnEvT) : -1; p->wpnEvent = g_wpnEv; }
    {   int w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0;
        p->wpnCond = BigGame() && w > 0 ? RraCondition(&g_arsenal.s, w) : -1;
        lstrcpynA(p->wpnName, g_rraWeapons[p->wpnAge >= 0 ? g_wpnEvW : w].name, sizeof p->wpnName); }
    p->rulesAge = rr_RulesHud(p->rulesMsg, sizeof p->rulesMsg);   /* (rules.c: a message on the course - "SOMEONE IS OUT TO GET YOU") */
}
/* a weapon event for the HUD */
static void WpnEvent(int ev, int w) { g_wpnEv = ev; g_wpnEvW = w > 0 && w < RRA_N ? w : 0; g_wpnEvT = RaceT() + 1; }
/* the carried weapon takes n wear (a hit landed, a blow turned); at RRA_WEAR_BROKEN it breaks - the player fights with bare knuckles until it is mended
   (rr_ArsenalPlayerTick sees the class change).  Test switch RR_WEAR=<n>: n times the wear */
static void Wear(int n)
{
    static int mul = -1;
    int w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0, v;
    char b[96];
    if (mul < 0) { char e[8]; int i; mul = 1; if (GetEnvironmentVariableA("RR_WEAR", e, sizeof e) > 0) for (mul = 0, i = 0; e[i] >= '0' && e[i] <= '9'; i++) mul = mul * 10 + e[i] - '0'; }
    if (!BigGame() || w <= 0 || n <= 0 || RraBroken(&g_arsenal.s, w)) return;
    v = g_arsenal.s.wear[w] + n * mul;
    g_arsenal.s.wear[w] = (unsigned char)(v < RRA_WEAR_BROKEN ? v : RRA_WEAR_BROKEN);
    g_unsavedChanges = 1;
    if (g_arsenal.s.wear[w] < RRA_WEAR_BROKEN) return;
    g_wpnBroke |= 1 << w;
    WpnEvent(1, w);
    sprintf(b, "race: the %s broke", g_rraWeapons[w].name); ArsLog(b);
}
/* the shop: does the player's bike have nitro; the item keys as the last race chose them */
static void ShopFacts(void)
{
    g_arsenal.bikeNitro = BikeHasNitro((unsigned char)rec_playerRecord.g_playerBike);
    g_arsenal.level = (unsigned char)rec_playerRecord.g_playerLevel;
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
    { char e[8]; if (GetEnvironmentVariableA("RR_WINGMEN", e, sizeof e) > 0 && BigGame()) g_arsenal.s.wingmen = (unsigned char)(e[0] - '0' > 3 ? 3 : e[0] - '0'); }   /* (test switch: that many wingmen hired) */
    rr_RulesRaceBegin();
    g_arsenal.bigGame = BigGame();
    { char e[4]; if (BigGame() && GetEnvironmentVariableA("RR_TASER", e, sizeof e) > 0) { g_arsenal.s.owned |= 1 << RRA_TASER; g_arsenal.s.wear[RRA_TASER] = 0; g_arsenal.s.equipped = RRA_TASER; if (e[0] > '0') g_arsenal.s.backLv[RRA_TASER] = (unsigned char)(e[0] - '0'); } }   /* (test switch RR_TASER=<battery level>: the taser owned and carried) */
    {   /* the keys of Configure Input's own rows (the shim's RR_ItemKey: 0 Block, 1 Use item, 2 Next item, 3 Medikit, 4 Adrenaline - the pad types them), else free ones */
        static int (__stdcall *ik)(int); static int looked; int k[5] = { 0, 0, 0, 0, 0 }, i;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; ik = m ? (int (__stdcall *)(int))GetProcAddress(m, "RR_ItemKey") : 0; }
        for (i = 0; i < 5; i++) { if (ik) k[i] = ik(i); if (k[i] <= 0 || k[i] >= 256) k[i] = 0; }
        g_arsenal.blockKey = (char)k[0]; g_arsenal.useKey = (char)k[1]; g_arsenal.nextKey = (char)k[2];
        g_arsenal.medKey = (char)k[3]; g_arsenal.adrKey = (char)k[4];
    }
    if (!g_arsenal.medKey) g_arsenal.medKey = (char)FreeKey(0);
    if (!g_arsenal.adrKey) g_arsenal.adrKey = (char)FreeKey(g_arsenal.medKey);
    if (!g_arsenal.blockKey) g_arsenal.blockKey = (char)GuardKey(g_arsenal.medKey, g_arsenal.adrKey);
    g_adrUntil = 0; g_healT = 0; g_scanOn = 0;
    g_wpnEvT = 0; g_wpnEv = 0; g_wpnBroke = 0; g_wpnStolen = 0; g_itemNoT = 0;
    if (!g_arsenal.s.medikits && g_arsenal.s.adrenaline) g_itemSel = 1; else if (g_arsenal.s.medikits) g_itemSel = 0;
    GuardReset();
    {   /* test switch RR_ARS_WEAPON=<w>: the player owns and carries weapon w from this race on */
        char e[8];
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_WEAPON", e, sizeof e) > 0) { int w = 0, i; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) w = w * 10 + e[i] - '0'; if (w > 0 && w < RRA_N) { g_arsenal.s.owned |= (unsigned short)(1 << w); g_arsenal.s.equipped = (unsigned char)w; } }
    }
    {   /* test switch RR_ARS_ITEMS=<medikits>,<adrenaline>,<nitro packs>,<jail cards>,<scanners>: the player holds those from this race on */
        char e[32], *q = e; int v[5] = { -1, -1, -1, -1, -1 }, i;
        if (BigGame() && GetEnvironmentVariableA("RR_ARS_ITEMS", e, sizeof e) > 0) {
            for (i = 0; i < 5 && *q; i++) { v[i] = 0; while (*q >= '0' && *q <= '9') v[i] = v[i] * 10 + *q++ - '0'; if (*q == ',') q++; }
            if (v[0] >= 0) g_arsenal.s.medikits = (unsigned char)v[0]; if (v[1] >= 0) g_arsenal.s.adrenaline = (unsigned char)v[1]; if (v[2] >= 0) g_arsenal.s.nitroPacks = (unsigned char)v[2];
            if (v[3] >= 0) g_arsenal.s.jailCards = (unsigned char)v[3]; if (v[4] >= 0) g_arsenal.s.scanners = (unsigned char)v[4];
            if (!g_arsenal.s.medikits && g_arsenal.s.adrenaline) g_itemSel = 1; }
    }
    if (BigGame() && g_arsenal.s.scanners) { g_scanOn = 1; ArsLog("race: police scanner on"); }   /* (a once-off purchase now - user 2026-12-20) */
    g_ascanOn = BigGame() && RraAScan(&g_arsenal.s);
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

/* every racing frame of the player (player_control.c; self = the player's rider record): at the race start and when the choice changes, the
   player's weapon class - in a Big Game the carried weapon's (bare knuckles = 0), else the shim's Esc choice (weapons.inc RR_PlayerWeapon:
   0 = the game's own, 1 = its club); a rival can still steal it for the rest of the race */
void rr_ArsenalPlayerTick(int self)
{
    static int (__stdcall *pw)(void); static int init, last = -2, lastSelf; static unsigned lastT;
    unsigned t = (*(unsigned *)&rec_featureAccum1.g_raceTime);
    int start = self != lastSelf || t < lastT, w;
    if (!init) { HMODULE m = GetModuleHandleA("rrddraw.dll"); init = 1; pw = m ? (int (__stdcall *)(void))GetProcAddress(m, "RR_PlayerWeapon") : 0; }
    if (start) RaceBegin();
    if (BigGame()) w = RraBroken(&g_arsenal.s, g_arsenal.s.equipped) ? 0 : g_rraWeapons[g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0].cls;   /* (broken: fists) */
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
    if (BigGame() && g_arsenal.s.equipped == RRA_SHIELD && !RraBroken(&g_arsenal.s, RRA_SHIELD) && I32(self, 0x1c8) == 1) {
        /* the Stop Sign is swung only backhanded (user, 2026-12-05: "with the shield ... they both should do the backhand attack"): the swing key
           (input bit 0x20) is a backhand (0x80) - the attack and its pose, the backhand boost */
        unsigned *in = (unsigned *)&rec_featureAccum1.g_inputBits;
        if (*in & 0x20) { static int logged; *in = (*in & ~0x20u) | 0x80; if (logged < 3) { logged++; ArsLog("race: the Stop Sign's swing made a backhand"); } }
    }
    {   /* a taser shot (the swing key pressed with the taser out): one charge */
        static unsigned prevIn; unsigned in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
        if (start) { prevIn = in; g_taserCh = RRA_TASER_CHARGES(g_arsenal.s.backLv[RRA_TASER]); g_taserShotT = 0; }
        if (BigGame() && g_arsenal.s.equipped == RRA_TASER && !RraBroken(&g_arsenal.s, RRA_TASER) && g_taserCh > 0 && (in & 0xa0) && !(prevIn & 0xa0) && !(in & 0x40) && !rr_ArsenalGuarding()) {
            char m[64]; g_taserCh--; g_taserShotT = RaceT() + 1; sprintf(m, "race: taser shot, %d charges left", g_taserCh); ArsLog(m); }
        prevIn = in; }
    GuardTick();
    if (BigGame()) Supplies(self);
    rr_RulesTick();
}

/* the carried weapon when the player swings with class cls (-1: another weapon - a stolen one, a kick) */
static int Carried(int cls)
{
    int w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0;
    if (RraBroken(&g_arsenal.s, w)) w = 0;   /* (broken: bare knuckles - the brass knuckles' upgrades count) */
    if (w == RRA_TASER && g_taserCh <= 0) w = 0;   /* (the taser's charges spent: a plain punch) */
    return BigGame() && cls == g_rraWeapons[w].cls ? w : -1;
}
static int Pct(int t, int pct) { return t / 100 * pct + t % 100 * pct / 100; }
/* ai.c rr_RiderHitBonus: the strength t of a hit by rider object a on b with class cls - dealt by the player: the carried weapon's damage (a kick:
   the boots' steel toes), +50 % on adrenaline; taken by the player: -25 % in the vest, -50 % on adrenaline */
int rr_ArsenalStrength(int a, int b, int cls, int t)
{
    int RrWingBike(int b);
    int w;
    if (g_guardCut && b == g_playerRider) t = Pct(t, GuardCutPct());   /* (a blow blocked: rr_ArsenalDefend) */
    if (!BigGame()) return t;
    if (a == g_playerRider) {
        if (cls == 3) t = Pct(t, 100 + 30 * g_arsenal.s.bootDmg);
        else if ((w = Carried(cls)) >= 0) t = Pct(t, RraDamage(&g_arsenal.s, w));
        if (Adrenal()) t = Pct(t, 150);
    } else if (b == g_playerRider) {
        int RrAssassinBike(int b);
        if (g_arsenal.s.vest == 1) t = Pct(t, 85);        /* leather: -15 % */
        else if (g_arsenal.s.vest >= 2) {                 /* the armoured vest: -30 %, and a blade (an assassin's katana) cuts a third less again */
            t = Pct(t, 70);
            if (RrAssassinBike(a)) t = Pct(t, 67); }
        t = Pct(t, 100 - 8 * g_arsenal.s.pad2[2]);        /* bike armour (RraBikeArm): -8 % a level */
        if (Adrenal()) t = Pct(t, 50);
    } else if (BigGame() && RrWingBike(a)) {              /* the wingmen's weapons upgrade (user 2026-12-20): +15 % a level */
        t = Pct(t, 100 + 15 * RraWingWpn(&g_arsenal.s));
    }
    if (BigGame() && a != g_playerRider && b != g_playerRider && RrWingBike(b)) t = Pct(t, 100 - 12 * RraWingArm(&g_arsenal.s));   /* (and their armour: -12 % a level) */
    return t;
}
/* ai.c rr_AiAttackResolve, a sword blow (class 1 - not a punch or a kick) of rider object a that landed on the player (blocked or not - a parry returns before): an assassin's katana (user, 2026-12-20:
   "assassins are lethal without arm guards") - without arm guards it is lethal: the player's health emptied and he is thrown off (1; ai.c does it), else 0 */
int rr_ArsenalLethal(int a, int b)
{
    int RrAssassinBike(int b), rec;
    int rr_TdAssassins(void);   /* (rules.c: the Course Editor's "Assassins" - lethal there too, no arm guards in a test drive) */
    if (!(BigGame() || rr_TdAssassins()) || b != g_playerRider || !RrAssassinBike(a) || (BigGame() && (g_arsenal.s.armGuards || g_arsenal.s.vest >= 2))) return 0;   /* (arm guards or the armoured vest: the blade is just a hit) */
    if ((rec = I32(I32(b, 0x2fc), 0x1e0)) != 0) I32(rec, 0x3c) = 0;   /* (health now: none - it climbs back to its cap +0x38 as after any knock-off) */
    ArsLog("race: an assassin's katana - lethal (no arm guards)");
    return 1;
}
/* ai.c rr_AiAttackResolve: the sideways shove v of a kick by rider object a (the boots' spring heels: +40 % a level) */
int rr_ArsenalKickPush(int a, int v)
{
    return BigGame() && a == g_playerRider ? Pct(v, 100 + 40 * g_arsenal.s.bootPush) : v;
}
/* render\anim_script.c: the hold (race ticks) of a step of animation script s - the player's swings (modes 10..27: chain, club, fists, kicks,
   tbl_laneSlotsA1/B1) last the carried weapon's swing percent longer or shorter (user, 2026-12-04: "pool cue (long but slow)") */
int rr_ArsenalSwingHold(int s, int hold)
{
    int own, mode, w, cls, pct;
    if (hold <= 0 || !BigGame() || !g_playerRider || !(own = I32(g_playerRider, 0x2fc)) || s != own + 0x70) return hold;   /* (the player's record: player_control.c self, st = self + 0x70) */
    mode = *(unsigned char *)(s + 0x10);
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
static void GuardReset(void) { g_guardHeld = 0; g_guardDownT = 0; g_guardFxT = 0; g_guardFxKind = 0; g_guardCut = 0; memset(g_stag, 0, sizeof g_stag);
    memset(g_guardHitT, 0, sizeof g_guardHitT); g_guardBrokenT = 0; g_guardSide = -1; }
static int GuardShield(void) { return BigGame() && g_arsenal.s.equipped == RRA_SHIELD && !RraBroken(&g_arsenal.s, RRA_SHIELD); }
static int GuardBroken(void) { return g_guardBrokenT && RaceT() < g_guardBrokenT; }
static int GuardHitsMax(void) { return GuardShield() ? RRA_GUARD_HITS_SHIELD : RRA_GUARD_HITS; }
/* the blows blocked within the last RRA_GUARD_WINDOW ticks */
static int GuardHits(void)
{
    unsigned t = RaceT();
    int i, n = 0;
    for (i = 0; i < 8; i++) if (g_guardHitT[i] && t + 1 - g_guardHitT[i] < RRA_GUARD_WINDOW) n++;
    return n;
}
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
    if (BigGame() && g_arsenal.s.equipped == RRA_WRENCH && !RraBroken(&g_arsenal.s, RRA_WRENCH)) down = 0;   /* (the wrench: no block, no parry - arsenal_api.h) */
    if (!down) g_guardDownT = 0;
    else if (!g_guardHeld || test == 1) g_guardDownT = t + 1;
    g_guardHeld = down;
    g_guardCut = 0;
    if (g_guardBrokenT && t >= g_guardBrokenT) { g_guardBrokenT = 0; ArsLog("race: guard holds again"); }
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
    {   /* test switch RR_WEARTEST=1: every 45 ticks a hit of the player's on the nearest rival through rr_ArsenalHit (the wear, the break); once the weapon is
           broken, steal attempts through rr_ArsenalSteal - a club (refused if owned), a chain, a chain again */
        static int wt = -1, tries;
        if (wt < 0) { char e[4]; wt = GetEnvironmentVariableA("RR_WEARTEST", e, sizeof e) > 0 && e[0] == '1'; }
        if (wt && BigGame() && g_playerRider && t > 90 && t % 45 == 0) {
            int i, best = 0, bd = 0x7fffffff, own = I32(g_playerRider, 0x2fc);
            for (i = 1; i < RrFieldN(); i++) { int o = RrRiderAt(i), d; if (!o || o == g_playerRider) continue;
                d = I32(o, 0x1c) - I32(g_playerRider, 0x1c); if (d < 0) d = -d; if (d < bd) { bd = d; best = o; } }
            if (own && I32(own, 0x1d4) != 0 && best) { char m[64]; rr_ArsenalHit(g_playerRider, best); sprintf(m, "race: RR_WEARTEST hit, wear %d", g_arsenal.s.wear[g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0]); ArsLog(m); }
            else if (own && tries < 3) { char m[64]; int cls = tries == 0 ? 1 : 2, k = rr_ArsenalSteal(g_playerRider, cls); tries++; sprintf(m, "race: RR_WEARTEST steal class %d -> %d", cls, k); ArsLog(m); }
        }
    }
}
/* player_control.c: the block key is held - the player does not start a swing */
int rr_ArsenalGuarding(void) { return g_guardHeld && !GuardBroken(); }   /* (a broken guard: he may swing) */
/* ai.c: rider object o is staggered by a parry (no swing, no steering) */
int rr_ArsenalStaggered(int o)
{
    unsigned t = RaceT();
    int i;
    if (!o) return 0;
    for (i = 0; i < STAG_N; i++) if (g_stag[i].obj == o && t < g_stag[i].until) return 1;
    return 0;
}
static void Stagger(int o, unsigned until)
{
    unsigned t = RaceT();
    int i, k = -1;
    for (i = 0; i < STAG_N; i++) if (g_stag[i].obj == o) { k = i; break; }
    if (k < 0) for (i = 0; i < STAG_N; i++) if (t >= g_stag[i].until) { k = i; break; }
    if (k < 0) k = 0;
    g_stag[k].obj = o; g_stag[k].until = until;
}
/* the effects: sparks off the player (the shim, world3d.inc RR_ParryFx) and steel ringing (rrdsound.dll RR_Clang: 1 a blocked blow's clank, 2 a parry's
   clang and ricochet whine) - kind 1 / 2 */
static void GuardFx(int a, int b, int kind)
{
    static int init; static void (__stdcall *fx)(unsigned, unsigned, int); static void (__stdcall *snd)(float, float, int);
    if (!init) { HMODULE m = GetModuleHandleA("rrddraw.dll"), d = GetModuleHandleA("rrdsound.dll"); init = 1;
        fx = m ? (void (__stdcall *)(unsigned, unsigned, int))GetProcAddress(m, "RR_ParryFx") : 0;
        snd = d ? (void (__stdcall *)(float, float, int))GetProcAddress(d, "RR_Clang") : 0; }
    if (fx) fx((unsigned)I32(b, 0x2fc), (unsigned)I32(a, 0x2fc), kind | (I32(a, 0x28) < I32(b, 0x28) ? 0x10 : 0x20));   /* (the 3D pass knows the riders by their records: RrGpuQuad.objId;
                                                                    + 0x10 the attacker on the left, 0x20 on the right - the block reaction: hdrider.inc HrReactOf) */
    if (snd) snd(kind == 2 ? 1.0f : 0.7f, I32(a, 0x28) < I32(b, 0x28) ? 0.3f : 0.7f, kind);
}
/* ai.c rr_AiAttackResolve, a blow of rider object a about to land on rider object b: 0 = it lands, 1 = blocked (it lands cut: rr_ArsenalStrength, the
   shove), 2 = parried (nothing lands; a staggered, shoved away, slowed) */
int rr_ArsenalDefend(int a, int b)
{
    unsigned t = RaceT();
    int shield, kind;
    char m[96];
    g_guardCut = 0;
    if (!a || b != g_playerRider || !g_guardHeld || GuardBroken()) return 0;   /* (a broken guard: the blow lands whole) */
    shield = GuardShield();
    kind = g_guardDownT && t + 1 - g_guardDownT <= (unsigned)(shield ? RRA_PARRY_SHIELD : RRA_PARRY_TICKS) ? 2 : 1;
    if (kind == 2) {
        int own = I32(a, 0x2fc), lim = I32(a, 0x29c), bo = I32(b, 0x2fc);
        Stagger(a, t + (shield ? RRA_STAGGER_SHIELD : RRA_STAGGER_TICKS));
        I32(a, 0x288) += I32(a, 0x28) < I32(b, 0x28) ? -9000 : 9000;   /* (thrown off sideways, away from the player) */
        if (I32(a, 0x288) > lim) I32(a, 0x288) = lim;
        if (I32(a, 0x288) < -lim) I32(a, 0x288) = -lim;
        I32(a, 0xec) -= I32(a, 0xec) / 6;   /* (and out of his stride) */
        if (own) I32(own, 0x1d4) = I32(own, 0x1c8);   /* (a kick broken off: his weapon back in hand) */
        if (bo) I32(bo, 0x1d0) = t + 20;   /* (the player not hit again for 2/3 s) */
        g_guardDownT = 0;   /* (one parry a press: held on, the key blocks) */
    } else g_guardCut = 1;
    if (kind == 2 || !g_guardFxT || t + 1 - g_guardFxT >= 6) {   /* (a kick's shove comes every tick: one clank for it, one blow) */
        GuardFx(a, b, kind);
        Wear(kind == 2 ? RraWearPerHit(g_arsenal.s.equipped) : (RraWearPerHit(g_arsenal.s.equipped) + 1) / 2);   /* (the weapon took the blow) */
        sprintf(m, "race: %s a blow (rider %d, class %d)%s", kind == 2 ? "parried" : "blocked", *(signed char *)(a + 0x328), I32(I32(a, 0x2fc), 0x1d4), shield ? " with the shield" : "");
        ArsLog(m);
        if (kind == 1) {   /* the block count: RRA_GUARD_HITS blows blocked within RRA_GUARD_WINDOW break the guard (parries do not count) */
            int i, old = 0;
            for (i = 1; i < 8; i++) if (g_guardHitT[i] < g_guardHitT[old]) old = i;
            g_guardHitT[old] = t + 1;
            if (GuardHits() >= GuardHitsMax()) {
                g_guardBrokenT = t + RRA_GUARD_BROKEN; memset(g_guardHitT, 0, sizeof g_guardHitT);
                sprintf(m, "race: guard broken (%d blows blocked within %d s)", GuardHitsMax(), RRA_GUARD_WINDOW / 30); ArsLog(m);
            }
        }
    }
    g_guardFxT = t + 1; g_guardFxKind = kind;
    return kind;
}
static int GuardCutPct(void) { return GuardShield() ? RRA_BLOCK_SHIELD : RRA_BLOCK_PCT; }
int rr_ArsenalBlockShove(int v) { return g_guardCut ? Pct(v, GuardCutPct()) : v; }
/* ai.c rr_AiAttackResolve: a kick's shove at the player through a block (cut harder than a blow's: RRA_BLOCK_KICK_PCT) */
int rr_ArsenalBlockKick(int v) { return g_guardCut ? Pct(v, GuardShield() ? RRA_BLOCK_KICK_SHIELD : RRA_BLOCK_KICK_PCT) : v; }

/* ai.c rr_AiAttackResolve, any blow that lands (rider object a on b, every rider): blood out of b's far side (the shim, world3d.inc RR_HitBlow - drawing only) */
void rr_ArsenalBlood(int a, int b)
{
    static int init; static void (__stdcall *fx)(unsigned, unsigned);
    if (!init) { HMODULE m = GetModuleHandleA("rrddraw.dll"); init = 1; fx = m ? (void (__stdcall *)(unsigned, unsigned))GetProcAddress(m, "RR_HitBlow") : 0; }
    if (fx && a && b) fx((unsigned)I32(b, 0x2fc), (unsigned)I32(a, 0x2fc));   /* (the 3D pass knows the riders by their records) */
}
/* ai.c rr_AiAttackResolve: rider object a lands a hit on rider object b */
void rr_ArsenalHit(int a, int b)
{
    int own, rec;
    rr_RulesHit(a, b);
    if (b == g_playerRider && a) { char m[80]; sprintf(m, "race: the player hit by rider %d (class %d)", *(signed char *)(a + 0x328), I32(I32(a, 0x2fc), 0x1d4)); ArsLog(m); }
    if (a != g_playerRider || !b) return;
    if (g_bountyOwn && I32(b, 0x2fc) == g_bountyOwn) g_bountyHitT = RaceT() + 1;
    if (!BigGame()) return;
    own = I32(a, 0x2fc); rec = own ? I32(own, 0x1e0) : 0;
    if (own && Carried(I32(own, 0x1d4)) > 0) Wear(RraWearPerHit(g_arsenal.s.equipped));   /* (a hit with the carried weapon, not a kick / fists) */
    if (own && g_arsenal.s.equipped == RRA_TASER && !RraBroken(&g_arsenal.s, RRA_TASER) && Carried(I32(own, 0x1d4)) > 0) {   /* the taser (user 2026-12-20): whoever it touches locks up - no swing, no steering */
        Stagger(b, RaceT() + (b == g_playerRider ? 45 - 15 * g_arsenal.s.pad2[2] : 45));   /* (bike armour: a third shorter a level) */ I32(b, 0xec) -= I32(b, 0xec) / 5; ArsLog("race: taser hit - rider staggered");
    }
    {   /* a backhand (input bit 0x80: the attack to the other side) that lands: a burst of speed from the carried weapon's backhand upgrade and
           the Rabbit's Foot charm */
        int w = g_arsenal.s.equipped < RRA_N ? g_arsenal.s.equipped : 0, boost = 0;
        if ((*(unsigned *)&rec_featureAccum1.g_inputBits) & 0x80) {
            boost = (w == RRA_TASER ? 0 : RRA_BACK_SPEED * g_arsenal.s.backLv[w]) +((g_arsenal.s.charms >> RRC_BOOST & 1) ? 500 : 0);
            if (boost) { char m[64]; I32(a, 0xec) += boost; sprintf(m, "race: backhand boost +%d", boost); ArsLog(m); }
        }
    }
    if (g_arsenal.s.charms >> RRC_NITRO & 1) {   /* Spark Plug Charm: the nitro meter (24.8) up by a quarter of its cap */
        int cap = rec_hudScoreStep.g_hudScoreBase << 8;
        if (cap > 0) { (*(int *)&rec_sndPlayerEngine.g_hudScore) += cap / 4; if ((*(int *)&rec_sndPlayerEngine.g_hudScore) > cap) (*(int *)&rec_sndPlayerEngine.g_hudScore) = cap; }
    }
    if ((g_arsenal.s.charms >> RRC_LEECH & 1) && rec) {   /* Vampire Fang: 4 % of full health back (the cap the regeneration climbs to as well) */
        int full = I32(rec, 0x34), add = full / 25;
        I32(rec, 0x3c) += add; if (I32(rec, 0x3c) > full) I32(rec, 0x3c) = full;
        if (I32(rec, 0x38) < I32(rec, 0x3c)) I32(rec, 0x38) = I32(rec, 0x3c);
    }
}
/* ai.c rr_AiAttackResolve: rider object a (bare-handed) is about to take weapon class cls off a rival mid-swing - 1 = it is taken.  The player in
   a Big Game keeps what he takes (worn: a stolen weapon has seen some use), but not one he owns already nor a third (RRA_MAXOWN) */
int rr_ArsenalSteal(int a, int cls)
{
    int w = cls == 1 ? 1 : cls == 2 ? 4 : -1;   /* (the rivals' club is the Billy Club, their chain the Bike Chain) */
    char b[96];
    if (a != g_playerRider || !BigGame()) return 1;
    if (w < 0) return 0;
    if (RraOwns(&g_arsenal.s, w)) { WpnEvent(3, w); return 0; }
    if (RraOwnedCount(&g_arsenal.s) >= RRA_MAXOWN) { WpnEvent(4, w); return 0; }
    g_arsenal.s.owned |= (unsigned short)(1 << w);
    g_arsenal.s.wear[w] = (unsigned char)(RRA_STOLEN_WEAR + RaceT() % 31);   /* (not rand(): races stay repeatable) */
    g_arsenal.s.dmgLv[w] = g_arsenal.s.reachLv[w] = g_arsenal.s.backLv[w] = 0;
    g_arsenal.s.equipped = (unsigned char)w;
    g_unsavedChanges = 1;
    g_wpnStolen |= 1 << w;
    WpnEvent(2, w);
    sprintf(b, "race: the player stole a %s (condition %d%%)", g_rraWeapons[w].name, RraCondition(&g_arsenal.s, w)); ArsLog(b);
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

/* menu_pages.c, a bust in a Big Game: a Get Out of Jail Free card handed over instead of the fine - the cards left + 1 (0 = none: the fine stands).
   Test switch RR_JAILCARDS=<n>: the player holds n cards at the bust */
int rr_ArsenalJailCard(void)
{
    char b[64], e[4];
    if (GetEnvironmentVariableA("RR_JAILCARDS", e, sizeof e) > 0) g_arsenal.s.jailCards = (unsigned char)(e[0] >= '0' && e[0] <= '3' ? e[0] - '0' : 0);
    if (!BigGame() || !g_arsenal.s.jailCards) return 0;
    g_arsenal.s.jailCards--; g_unsavedChanges = 1;
    sprintf(b, "bust: Get Out of Jail Free card used (%d left)", g_arsenal.s.jailCards); ArsLog(b);
    return g_arsenal.s.jailCards + 1;
}

/* the race is over (shutdown.c, before the auto save): the insurance premium, the bounty paid or collected, the message for the next menu screen -
   and what became of the weapons (stolen, broken) after it */
static void RaceEndMain(void);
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
    if (!BigGame()) { g_wpnBroke = g_wpnStolen = 0; return; }
    t[0] = 0;
    for (w = 1; w < RRA_N; w++) if (g_wpnStolen >> w & 1 && strlen(t) < 120) { sprintf(t + strlen(t), "%sYou took a %s off a rival - it has seen better days (%d%%).", n++ ? "  " : "", g_rraWeapons[w].name, RraCondition(&g_arsenal.s, w)); }
    for (w = 1; w < RRA_N; w++) if (g_wpnBroke >> w & 1 && strlen(t) < 120) { sprintf(t + strlen(t), "%sYour %s broke.  Hurt Hardware can fix it.", n++ ? "  " : "", g_rraWeapons[w].name); }
    g_wpnBroke = g_wpnStolen = 0;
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
        rr_RepAdd(g_arsenal.s.bountyBy, 15, "bounty done");
    } else {
        int pay = g_arsenal.s.bountyPenalty < rec_playerRecord.g_playerCash ? g_arsenal.s.bountyPenalty : rec_playerRecord.g_playerCash;
        rec_playerRecord.g_playerCash -= pay;
        sprintf(g_note, "%s is still standing.  %s wanted %s for the failed job and takes %s.", tg, by, Money(m1, g_arsenal.s.bountyPenalty), Money(m2, pay));
        strcpy(g_noteTitle, "Bounty failed");
        rr_RepAdd(g_arsenal.s.bountyBy, -10, "bounty failed");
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
    {   /* test switch RR_ARS_OWN=<w>:<wear>[,<w>:<wear>]: the player owns those weapons, worn that much (the first carried), and $5,000 more - the shop's
           repair / sell / two-weapon limit without racing first */
        char e[64], *p = e; int first = 1;
        if (GetEnvironmentVariableA("RR_ARS_OWN", e, sizeof e) > 0) {
            while (*p) { int w = 0, v = 0; while (*p >= '0' && *p <= '9') w = w * 10 + *p++ - '0'; if (*p == ':') { p++; while (*p >= '0' && *p <= '9') v = v * 10 + *p++ - '0'; }
                if (w > 0 && w < RRA_N) { g_arsenal.s.owned |= (unsigned short)(1 << w); g_arsenal.s.wear[w] = (unsigned char)(v < RRA_WEAR_BROKEN ? v : RRA_WEAR_BROKEN); if (first) g_arsenal.s.equipped = (unsigned char)w; first = 0; }
                while (*p && *p != ',') p++; if (*p) p++; }
            rec_playerRecord.g_playerCash += 5000; SetEnvironmentVariableA("RR_ARS_OWN", NULL); }
    }
    if (!ShimCall("RR_WeaponShop")) return 0;
    if (g_arsenal.unsaved) g_unsavedChanges = 1;
    return (*(int *)&rec_menuScreen.g_menuScreen);   /* (rebuilt: the cash line) */
}

/* ---- Schmooze: an offer in the rider's own words, under the quote, answered on the page (Yes / No) ---- */
typedef struct { int kind, price, what, extra, sel, answered, declined; char text[200], reply[120]; } OfferT;
static OfferT g_offer;   /* kind 0 = none on this page */
static OfferT g_offerOf[9];   /* each rider's offer this round (user 2026-12-20: every rider offers; declining keeps it; a race won or lost resets them): kind 0 = taken / none */
static unsigned char g_offerHas[9];   /* rider c's offer was made (taken or not) */
RR_DATA(int, tbl_controlRecords);
void __fastcall rr_MenuItemDraw(unsigned *it, unsigned *it2);   /* ui\menu_widgets.c */

/* the expendables Schmooze sells (offer kind 6): medikit, adrenaline, police scanner, jail free card, nitro pack, police bribe */
#define SUP_N 6
static unsigned char *SupPtr(int i) { RrArsenalSave *a = &g_arsenal.s; return i == 0 ? &a->medikits : i == 1 ? &a->adrenaline : i == 2 ? &a->scanners : i == 3 ? &a->jailCards : i == 4 ? &a->nitroPacks : &a->bribes; }
static int SupHave(int i) { return *SupPtr(i); }
static int SupMax(int i) { return i == 0 ? RRA_MEDIKIT_MAX : i == 1 ? RRA_ADREN_MAX : i == 2 ? RRA_SCAN_MAX : i == 3 ? RRA_JAIL_MAX : i == 4 ? RRA_NITRO_MAX : RRA_BRIBE_MAX; }
static int SupPrice(int i) { return i == 0 ? RRA_MEDIKIT_PRICE : i == 1 ? RRA_ADREN_PRICE : i == 2 ? RRA_SCAN_PRICE : i == 3 ? RRA_JAIL_PRICE : i == 4 ? RRA_NITRO_PRICE : RRA_BRIBE_PRICE; }
static const char *SupName(int i) { static const char *const n[SUP_N] = { "Medikit", "Adrenaline Shot", "Police Scanner", "Jail Free Card", "Nitro Pack", "Police Bribe" }; return n[i]; }
/* the offer of character `by`: 1 = a bounty, 2 = a weapon, 3 = an upgrade (0 = nothing to offer); fills text, *price, *what, *extra.  Short: it is
   drawn under the rider's quote in the page's text box */
const char *rr_GangName(int leader); int rr_SchmoozeInfo(int c, int *a, int *b, int *qa, int *qb);
static int MakeOffer(int by, char *text, int *price, int *what, int *extra)
{
    char e[16], m1[24], m2[24];
    int kinds[5], nk = 0, k, forced = 0, cash = rec_playerRecord.g_playerCash, w, i, lvl = (unsigned char)rec_playerRecord.g_playerLevel;
    int cand[RRA_N], nc, charm[RRC_N], nch;
    if (GetEnvironmentVariableA("RR_SCHMOOZE_OFFER", e, sizeof e) > 0) forced = e[0] == 'b' ? 1 : e[0] == 'w' ? 2 : e[0] == 'u' ? 3 : e[0] == 'c' ? 4 : e[0] == 'k' ? 5 : 0;
    if (!g_arsenal.s.bountyChar) kinds[nk++] = 1;
    /* (user 2026-12-20: "the offers shouldn't offer weapons - only expendables the player hasn't maxed out on": kind 6, a spare of a supply the player is not full of) */
    for (nc = 0, w = 0; w < SUP_N; w++) if (SupHave(w) < SupMax(w) && SupPrice(w) * 60 / 100 <= cash && (w != 5 || rr_Rule(5))) cand[nc++] = w;
    if (nc) kinds[nk++] = 6;
    nch = 0; (void)charm;
    if (!g_arsenal.s.koBy && rr_Rule(6)) kinds[nk++] = 5;   /* (the knockout bounty: rules.c RULE_BOUNTY) */
    if (forced) { for (i = 0; i < nk && kinds[i] != forced; i++) {} if (i == nk) return 0; k = forced; }
    else { if (!nk) return 0; k = kinds[rand() % nk]; }   /* (every rider has something to offer) */
    if (k == 1) {
        int t, c[8], n = 0;
        for (t = 1; t <= 8; t++) if (t != by && t != rec_playerRecord.g_playerCharacter) c[n++] = t;
        if (!n) return 0;
        t = c[rand() % n];
        *what = t;
        *price = 500 + lvl * 600 + rand() % 5 * 50;   /* (cash offers rise with the level reached) */
        *extra = *price / 2;
        sprintf(text, "Knock %s off the bike next race and %s is yours.  Blow it, you owe me %s.", rr_CharacterNameOf((unsigned char)t), Money(m1, *price), Money(m2, *extra));
    } else if (k == 5) {   /* knock off N riders next race - never the one asking (user, 2026-12-20 "bounty for knocking off X amount of players per course - but you have to avoid knocking
                              the person who is requesting it otherwise its forfeit") */
        *what = 1 + lvl / 2 + rand() % 2;
        *price = 250 * *what + lvl * 400 + rand() % 4 * 50;
        {   int ea = 0, eb = 0, qa, qb, pc = (unsigned char)rec_playerRecord.g_playerCharacter, t;
            rr_SchmoozeInfo(by, &ea, &eb, &qa, &qb);
            t = ea >= 1 && ea <= 8 && ea != by && ea != pc ? ea : eb >= 1 && eb <= 8 && eb != by && eb != pc ? eb : 0;
            if (!t) { int c[8], n = 0, q; for (q = 1; q <= 8; q++) if (q != by && q != pc) c[n++] = q; t = c[rand() % n]; }
            *extra = t; }   /* (the rival gang: its leader's character) */
        sprintf(text, "Put down %d of the %s next race and %s is yours.  Touch me or any of my gang and the deal's off.", *what, rr_GangName(*extra), Money(m1, *price));
    } else if (k == 6) {
        w = cand[rand() % nc];
        *what = w;
        *price = SupPrice(w) * (60 + rand() % 4 * 5) / 100 / 10 * 10;
        sprintf(text, "Got a spare %s that fell off a truck.  %s, cash.  Hurt Hardware wants %s.", SupName(w), Money(m1, *price), Money(m2, SupPrice(w)));
    } else if (k == 2) {
        w = cand[rand() % nc];
        *what = w;
        *price = g_rraWeapons[w].price * (55 + rand() % 3 * 5) / 100 / 10 * 10;
        sprintf(text, "Got a %s that fell off a truck.  %s, cash.  Hurt Hardware wants %s.", g_rraWeapons[w].name, Money(m1, *price), Money(m2, g_rraWeapons[w].price));
    } else if (k == 4) {
        int c = charm[rand() % nch];
        *what = c;
        *price = g_rraCharms[c].price * (50 + rand() % 3 * 5) / 100 / 10 * 10;
        sprintf(text, "This %s brought me luck.  Yours for %s.", g_rraCharms[c].name, Money(m1, *price));
    } else {
        int dmg = g_arsenal.s.dmgLv[w] < RRA_MAXLV && (g_arsenal.s.reachLv[w] >= RRA_MAXLV || rand() % 2);
        int lv = dmg ? g_arsenal.s.dmgLv[w] : g_arsenal.s.reachLv[w];
        *what = dmg ? 0 : 1;
        *price = RraUpgradeCost(w, lv) / 2 / 10 * 10;
        if (*price > cash) return 0;
        sprintf(text, dmg ? "I can weight that %s of yours so it hits harder.  %s." : "I can stretch that %s of yours for more reach.  %s.", g_rraWeapons[w].name, Money(m1, *price));
    }
    return k;
}

/* a kept offer whose subject is gone (another rider's deal took the bounty, the weapon / charm is owned now, the upgrade is maxed) */
static int OfferStale(const OfferT *o)
{
    int w = g_arsenal.s.equipped;
    switch (o->kind) {
    case 1: return g_arsenal.s.bountyChar != 0;
    case 5: return g_arsenal.s.koBy != 0;
    case 6: return SupHave(o->what) >= SupMax(o->what);
    case 2: return RraOwns(&g_arsenal.s, o->what) || RraOwnedCount(&g_arsenal.s) >= RRA_MAXOWN;
    case 4: return (g_arsenal.s.charms >> o->what & 1) != 0;
    case 3: return w <= 0 || (o->what == 0 ? g_arsenal.s.dmgLv[w] : g_arsenal.s.reachLv[w]) >= RRA_MAXLV;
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
    case 1: sprintf(t, "Bounty: %s, %s", rr_CharacterNameOf((unsigned char)o->what), m); break;
    case 2: sprintf(t, "%s, %s", g_rraWeapons[o->what].name, m); break;
    case 3: sprintf(t, "Weapon upgrade, %s", m); break;
    case 4: sprintf(t, "%s, %s", g_rraCharms[o->what].name, m); break;
    case 5: sprintf(t, "Knockout %d of %s, %s", o->what, rr_GangName(o->extra), m); break;
    default: sprintf(t, "%s, %s", SupName(o->what), m); break;
    }
    lstrcpynA(out, t, n);
    return o->kind;
}

/* ui\menu_widgets.c (the Schmooze page's standing panel): who is talking (1..8) */
int rr_ArsenalSchmoozeWho(void) { return g_schmoozeChar; }

/* ui\menu_widgets.c (the Schmooze page's Who's Who): the bounty's target (0 = none) and who pays */
/* the offers the player has accepted and not finished (Der Panzer Klub's panel, user 2026-12-20): 0 = the bounty, 1 = the knockout deal; 1 and the text, or 0 when there is none */
int rr_ArsenalAcceptedBrief(int i, char *out, int n)
{
    const char *rr_GangName(int leader);
    if (!BigGame()) return 0;
    if (i == 0 && g_arsenal.s.bountyChar >= 1 && g_arsenal.s.bountyChar <= 8) {
        sprintf(out, "Bounty on %s, $%d from %s", rr_CharacterNameOf(g_arsenal.s.bountyChar), g_arsenal.s.bountyReward, rr_CharacterNameOf(g_arsenal.s.bountyBy)); out[n - 1] = 0; return 1; }
    if (i == 1 && g_arsenal.s.koN && g_arsenal.s.koBy >= 1 && g_arsenal.s.koBy <= 8) {
        sprintf(out, "Knock out %d of %s, $%d from %s", g_arsenal.s.koN, rr_GangName(g_arsenal.s.pad2[1]), g_arsenal.s.koReward, rr_CharacterNameOf(g_arsenal.s.koBy)); out[n - 1] = 0; return 1; }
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
    if (yes) { *d1 = g_offer.kind == 1 || g_offer.kind == 5 ? 4 : 2; if (g_offer.kind == 1) { *c2 = g_offer.what; *d2 = -4; } }
    else *d1 = 0;   /* (turning an offer down costs nothing - user 2026-12-20: "there is no reputation for not taking offers") */
}
int rr_RepShown(void);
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
        else sprintf(t, "%s: %s %+d", i ? "Yes" : "No", nm, da);
        lstrcpynA(out + lstrlenA(out), t, n - lstrlenA(out)); if (i) lstrcpynA(out + lstrlenA(out), "     ", n - lstrlenA(out));
    }
    return 1;
}

/* ui\menu_widgets.c (the Schmooze page's text): the offer under the quote, and the last line - "[ Yes ]   No" / "Yes   [ No ]" (*sel = the one
   picked) or the reply.  0 = no offer on this page */
int rr_ArsenalOffer(const char **text, const char **last, int *sel)
{
    if (!g_offer.kind || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    *text = g_offer.text; *sel = g_offer.answered ? -1 : g_offer.sel;
    *last = g_offer.answered ? g_offer.reply : g_offer.sel ? "  Yes          [ No ]" : "[ Yes ]          No";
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
static void Answer(int yes)
{
    char b[160], m[24];
    const char *tg = g_offer.kind == 1 ? rr_CharacterNameOf((unsigned char)g_offer.what) : "";
    g_offer.answered = 1;
    if (!yes) {
        int c1, d1, c2, d2; strcpy(g_offer.reply, "Suit yourself.");
        Impact(0, &c1, &d1, &c2, &d2); if (d1) rr_RepAdd(c1, d1, "turned the offer down");
        g_offerOf[g_schmoozeChar >= 1 && g_schmoozeChar <= 8 ? g_schmoozeChar : 0].kind = 0;   /* (turned down: gone for good - it cost reputation - until the next race's new round; user 2026-12-20) */
    }
    else if (g_offer.kind != 1 && g_offer.kind != 5 && g_offer.price > rec_playerRecord.g_playerCash) { sprintf(g_offer.reply, "You're %s short.  Come back with cash.", Money(m, g_offer.price - rec_playerRecord.g_playerCash)); yes = 0; }
    else {
        if (g_offer.kind == 5) {
            g_arsenal.s.koBy = (unsigned char)g_schmoozeChar; g_arsenal.s.koN = (unsigned char)g_offer.what; g_arsenal.s.koReward = g_offer.price; g_arsenal.s.pad2[1] = (unsigned char)g_offer.extra;
            sprintf(g_offer.reply, "Deal.  %d of the %s.  And keep your hands off my gang.", g_offer.what, rr_GangName(g_offer.extra));
        } else if (g_offer.kind == 1) {
            g_arsenal.s.bountyChar = (unsigned char)g_offer.what; g_arsenal.s.bountyBy = (unsigned char)g_schmoozeChar;
            g_arsenal.s.bountyReward = g_offer.price; g_arsenal.s.bountyPenalty = g_offer.extra;
            sprintf(g_offer.reply, "Deal.  %s is marked on your course map.", tg);
        } else {
            int w = g_arsenal.s.equipped;
            rec_playerRecord.g_playerCash -= g_offer.price;
            if (g_offer.kind == 6) { (*SupPtr(g_offer.what))++; sprintf(g_offer.reply, "Pleasure doing business.  You carry %d %s now.", SupHave(g_offer.what), SupName(g_offer.what)); }
            else if (g_offer.kind == 4) { g_arsenal.s.charms |= (unsigned char)(1 << g_offer.what); sprintf(g_offer.reply, "Look after the %s.  It works.", g_rraCharms[g_offer.what].name); }
            else if (g_offer.kind == 2) { g_arsenal.s.owned |= (unsigned short)(1 << g_offer.what); g_arsenal.s.wear[g_offer.what] = 0; g_arsenal.s.equipped = (unsigned char)g_offer.what; sprintf(g_offer.reply, "Pleasure doing business.  You carry the %s now.", g_rraWeapons[g_offer.what].name); }
            else { if (g_offer.what == 0) g_arsenal.s.dmgLv[w]++; else g_arsenal.s.reachLv[w]++; sprintf(g_offer.reply, "Done.  Your %s is better already.", g_rraWeapons[w].name); }
        }
        g_unsavedChanges = 1;
        {   int c1, d1, c2, d2; Impact(1, &c1, &d1, &c2, &d2); if (d1) rr_RepAdd(c1, d1, "took the offer"); if (d2) rr_RepAdd(c2, d2, "marked for a bounty"); }
        if (g_schmoozeChar >= 1 && g_schmoozeChar <= 8) g_offerOf[g_schmoozeChar].kind = 0;   /* (taken: gone; a decline keeps the offer) */
    }
    sprintf(b, "schmooze: answered %s", yes ? "yes" : "no");
    ArsLog(b);
    if (yes) {   /* (user 2026-12-21 "when accepting an offer dont update the message just go to the next offer": no reply shown - an Enter follows at once, as if the player pressed it on the reply) */
        PostMessageA((HWND)(INT_PTR)g_mainWindow, WM_KEYDOWN, VK_RETURN, 0); PostMessageA((HWND)(INT_PTR)g_mainWindow, WM_KEYUP, VK_RETURN, 0); return; }
    Redraw();
}
/* window.c (a key on a menu item): on an open offer Left / Right pick Yes / No, Y / N answer at once.  1 = taken */
int rr_ArsenalOfferKey(int vk)
{
    if (!g_offer.kind || g_offer.answered || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    if (vk == VK_LEFT || vk == VK_RIGHT || vk == 0x64 || vk == 0x66) { g_offer.sel ^= 1; Redraw(); return 1; }
    if (vk == 'Y' || vk == 'N') { Answer(vk == 'Y'); return 1; }
    return 0;
}
/* menu_pages.c rr_ResultPageStep (Enter / a click on the page): an open offer is answered with the choice instead of the next rider.  1 = taken */
int rr_ArsenalOfferEnter(void)
{
    if (!g_offer.kind || g_offer.answered || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    Answer(g_offer.sel == 0);
    return 1;
}
/* window.c (a click on the Schmooze page, frame pixels x, y): on an open offer only a click on the Yes / No line counts - its left part Yes, the rest
   No (a line's height of slack: the window's text may wrap a line more or less).  1 = taken (answered or ignored) */
int rr_ArsenalOfferClick(int x, int y)
{
    int h = g_yesNo[3] - g_yesNo[1];
    if (!g_offer.kind || g_offer.answered || (*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return 0;
    if (x >= g_yesNo[0] - 6 && x < g_yesNo[2] && y >= g_yesNo[1] - h && y < g_yesNo[3] + h) { g_offer.sel = x >= g_yesNo[0] + 90; Answer(g_offer.sel == 0); }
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
