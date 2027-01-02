/* "Hurt Hardware" - the shop on The Street (included by rrddraw.c after modscfg.inc; user, 2026-11-14).  The game opens it from The Street's fourth
 * item (src\race\arsenal.c rr_StreetShop -> RR_WeaponShop); the state - what the player owns, the upgrades, the weapon carried - is the game's g_arsenal
 * (bound at start-up: weapons.inc RR_ArsenalBind), the lists and prices are platform\arsenal_api.h.
 *
 *   tabs        PRIMARY (Knuckles, Metal Bat ...), SECONDARY (the ranged weapons), GEAR (Boots, Armoured Vest, Insurance),
 *               SUPPLIES (Medikit, Adrenaline Shot, Police Scanner, Nitro Pack, Police Bribe), CHARMS (eight)
 *   the grid    the tab's goods as thumbnail tiles (3 x 2): the picture, the name, a badge (price, OWNED / EQUIPPED, how many)
 *   the panel   for the tile picked: name, what it does, its bars, and the buttons - a weapon's Buy / Carry, damage, reach, backhand boost; the boots'
 *               two upgrades; the vest; the insurance plans; a supply's Buy 1 / Buy 3; a charm's Buy (label left, price right)
 *   Leave the shop (under the grid)
 * Keys: arrows move over the grid (Left / Right past its edge: the next counter, Tab too), Down from the bottom row = Leave; Enter on a tile steps into
 * its buttons (Up / Down there, Enter does it), Left or Esc steps back; Esc on the grid leaves.  The mouse picks any tile, button or tab.
 * Same look as the other own screens (Game Options, the message box).  Purchases take the player's cash at once; the game marks the player file as
 * changed.  RR_TEST_SHOP=<tab> + RR_DUMP_DIR: that tab shown, the screen saved as <RR_DUMP_DIR>\shop.bmp and closed.
 */
enum { G_W0 = 0, G_BOOTS = RRA_N, G_VEST, G_ARMG, G_BARM, G_PSCAN, G_AUTO, G_MED, G_ADR, G_KIT, G_NOS, G_BRIBE, G_CH0, G_WING = G_CH0 + RRC_N, G_SHT, G_SHA, G_N };   /* (G_SHT, G_SHS: the Taser Shield and the Steel Shield - kinds of the shield weapon with a tile of their own, arsenal_api.h g_rraShields; the Stop Sign's tile is RRA_SHIELD) */
#define SH_TABS 6
static const char *const g_shTab[SH_TABS] = { "PRIMARY", "SECONDARY", "GEAR", "SUPPLIES", "CHARMS", "GANG" };
/* (user 2026-12-22 "categorise primary weapons vs secondary weapons. (Not weapons vs exotic)"): a tab's goods are places g_shTabFirst[t] .. in ShGd's order: the primary weapons by
   price, then the secondary - ranged - ones by the level they come at; every other goods in its own place */
#define SH_NPRIM 10
#define SH_NWP (RRA_N + 2)   /* the two weapon tabs' places: the weapons and the two shields (user 2026-12-31 "i dont see the tazer shield on the primary weapons screen"); every later goods is in place its number + 2 */
static const unsigned char g_shWpOrder[SH_NWP] = { 0, 1, 4, RRA_WRENCH, RRA_SHIELD, RRA_MACE, RRA_KATANA, G_SHT, G_SHA, RRA_TIREIRON,  RRA_BEARING, RRA_STARS, RRA_RIFLE, RRA_BO, RRA_UZI, RRA_TASER, RRA_SHOTGUN, RRA_FLARE };   /* (each counter in the order of the level its goods are sold from, RraWeaponReq: user 2026-12-31 "sort them in the game menu according to level availabilitly") */
static const unsigned char g_shChOrder[RRC_N] = { RRC_TORCH, RRC_BOOST, RRC_NITRO, RRC_GOGGLES, RRC_THIEF, RRC_BULLET, RRC_FEATHER, RRC_LEECH, RRC_TAIL };   /* (the charms by the level they come at, then price) */
static int ShGd(int p) { if (p < SH_NWP) return g_shWpOrder[p]; p -= 2; return p >= G_CH0 && p < G_WING ? G_CH0 + g_shChOrder[p - G_CH0] : p; }
static int ShPl(int g) { int p; for (p = 0; p < G_WING + 2 && ShGd(p) != g; p++) {} return p; }
static const int g_shTabFirst[SH_TABS + 1] = { G_W0, SH_NPRIM, SH_NWP, G_MED + 2, G_CH0 + 2, G_WING + 2, G_WING + 3 };
#define SH_A 100       /* sel: action row SH_A + j */
#define SH_LEAVE 200   /* sel: Leave the shop */
typedef struct ShState { int tab, sel, cur; DWORD msgT; char msg[120]; } ShState;   /* sel = goods row k (0..), SH_A + j or SH_LEAVE; cur = the goods shown */
static int ShGoodsY(int k) { return 112 + k * 26; }
static int ShActY(int j) { return 256 + j * 24; }
#define SH_LEAVE_Y 356
static int ShIsAction(int sel) { return sel >= SH_A && sel < SH_LEAVE; }
static int ShWeapon(int g) { return g < RRA_N; }
static int ShShK(int g) { return g == RRA_SHIELD ? RRA_SHK_SIGN : g == G_SHT ? RRA_SHK_TASER : g == G_SHA ? RRA_SHK_ARM : -1; }   /* the kind of shield of a tile, -1 none */
static int ShShOwn(int k) { return RraOwns(&g_ars->s, RRA_SHIELD) && (RraShieldBits(&g_ars->s) >> k & 1); }
static int ShShOn(int k) { return ShShOwn(k) && RraShieldKind(&g_ars->s) == k && RraCarried(&g_ars->s, RRA_SHIELD); }
static int ShCharm(int g) { return g >= G_CH0 && g < G_WING; }
static int ShSupply(int g) { return g >= G_MED && g <= G_BRIBE; }
/* (user 2026-12-21) a nitro item - the Nitro Pack, the Spark Plug Charm (not owned yet) - that cannot be bought: the player's bike has no nitro */
static int ShNeedsNitro(int g) { return !g_ars->bikeNitro && (g == G_NOS || (g == G_CH0 + RRC_NITRO && !(g_ars->s.charms >> RRC_NITRO & 1))); }
static int ShTabOf(int g) { int t, p = ShPl(g); for (t = 0; t < SH_TABS - 1 && p >= g_shTabFirst[t + 1]; t++) {} return t; }
/* goods the player cannot get are not shown at all (user 2026-12-22 "hide the items in hardware store that the player cannot get due to level restrictions no need to show
   them" / "nitro should not be shown until a bike has nitro"): a tab's tiles are its goods less those (ShHidden, below) */
static int ShHidden(int g);
/* a tab's tiles, row by row, three a row (SH_COLS): its goods that are not hidden.  The Primary counter keeps its third column for the shields (user 2026-12-31 "can you right
   align the shields please on the 3rd column"): the weapons fill the first two columns, a shield a row the third; -1 = an empty place (never chosen: ShPick) */
static int ShShK(int g);
static int ShSlots(int tab, int *o)
{   int p, n = 0, w[SH_NWP], s[RRA_SHK_N + 1], nw = 0, ns = 0, r, rows;
    if (tab != 0) { for (p = g_shTabFirst[tab]; p < g_shTabFirst[tab + 1]; p++) if (!ShHidden(ShGd(p))) o[n++] = ShGd(p); return n; }
    for (p = g_shTabFirst[tab]; p < g_shTabFirst[tab + 1]; p++) { int g = ShGd(p); if (ShHidden(g)) continue; if (ShShK(g) >= 0) { if (ns < RRA_SHK_N) s[ns++] = g; } else w[nw++] = g; }
    rows = (nw + 1) / 2 > ns ? (nw + 1) / 2 : ns;
    for (r = 0; r < rows; r++) { o[n++] = 2 * r < nw ? w[2 * r] : -1; o[n++] = 2 * r + 1 < nw ? w[2 * r + 1] : -1; o[n++] = r < ns ? s[r] : -1; }
    while (n && o[n - 1] < 0) n--;
    return n; }
static int ShGoodsN(int tab) { int o[G_N + 8]; return ShSlots(tab, o); }
static int ShAt(int tab, int k) { int o[G_N + 8], n = ShSlots(tab, o); return k >= 0 && k < n ? o[k] : n ? o[0] : ShGd(g_shTabFirst[tab]); }   /* (no such tile: the tab's first goods - an empty tab is skipped: ShTab) */
static int ShIdx(int tab, int g) { int o[G_N + 8], n = ShSlots(tab, o), k; for (k = 0; k < n && o[k] != g; k++) {} return k < n ? k : 0; }

static void ShMoney(char *b, size_t n, int v) { if (v >= 1000) _snprintf(b, n, "$%d,%03d", v / 1000, v % 1000); else _snprintf(b, n, "$%d", v); b[n - 1] = 0; }
/* the store's discount (user 2026-12-20: random 10-20 %% off after every race, win or loss - arsenal.c RaceEndMain; saved in pad2[0]) */
static int ShD(int p) { int d = g_ars ? g_ars->s.pad2[0] : 0; return d ? p - p * d / 100 : p; }
static int ShCash(void) { return g_ars && g_ars->cash ? *g_ars->cash : 0; }
/* the store releases its stock by level (user 2026-12-20): ShReq = the level (0..4, shown 1..5) a goods is for sale from; a goods already owned never locks */
static int ShReq(int g)
{   if (ShShK(g) >= 0) return g_rraShields[ShShK(g)].level;
    if (ShWeapon(g)) return RraWeaponReq(g);
    if (ShCharm(g)) return g_rraCharms[g - G_CH0].level;
    switch (g) { case G_ARMG: case G_PSCAN: case G_AUTO: case G_ADR: return 1; }   /* (the Police Bribe from level 1: user 2026-12-22) */
    return 0; }
static int ShLocked(int g)
{   const RrArsenalSave *a = &g_ars->s;
    if (g_ars->level >= ShReq(g)) return 0;
    if (ShShK(g) >= 0) return !ShShOwn(ShShK(g));
    if (ShWeapon(g)) return !(g > 0 && RraOwns(a, g));
    if (ShCharm(g)) return !RraCharm(a, g - G_CH0);
    return g == G_ARMG ? !a->armGuards : g == G_PSCAN ? !a->scanners : g == G_AUTO ? !RraAutoMed(a) : 1; }
static int ShHidden(int g) { return g == RRA_TIREIRON || ShLocked(g) || ShNeedsNitro(g); }   /* (the tire iron is gone: arsenal_api.h) */
static int ShBootReq(int lv) { return lv + 2; }   /* the boots' upgrade of tier lv (0..2): from race level 3 / 4 / 5 - the last one at the last level (user 2026-12-31 "lock the boots upgrade behind level. max boot upgrade should be level 5"; it was 2 / 3 / 4 as the weapons') */
static int ShUpLocked(int lv) { return g_ars->level < RraUpgradeReq(lv); }   /* an upgrade of tier lv (0..2) */
static void ShMsg(ShState *s, const char *t) { strncpy(s->msg, t, sizeof s->msg - 1); s->msg[sizeof s->msg - 1] = 0; s->msgT = GetTickCount(); }

static const char *ShName(int g)
{   static const char *const n[] = { "Boots", "Leather Armour", "Arm Guards", "Bike Armour", "Scanner", "Auto Medikit", "Medikit", "Adrenaline Shot", "Repair Kit", "Nitro Pack", "Police Bribe" };
    if (ShShK(g) >= 0) return g_rraShields[ShShK(g)].name;
    if (ShWeapon(g)) return RraName(&g_ars->s, g);
    if (ShCharm(g)) return g_rraCharms[g - G_CH0].name;
    if (g == G_WING) return "Gang Wingmen";
    if (g == G_VEST) return g_rraVests[g_ars->s.vest].name;
    return n[g - G_BOOTS]; }
static int ShSupplyPrice(int g) { return g == G_BRIBE ? RraBribePrice(g_ars->level) : g == G_MED ? RRA_MEDIKIT_PRICE : g == G_ADR ? RRA_ADREN_PRICE : g == G_KIT ? RRA_REPAIR_PRICE : RRA_NITRO_PRICE; }
static int ShSupplyMax(int g) { return g == G_BRIBE ? RRA_BRIBE_MAX : g == G_MED ? RRA_MEDIKIT_MAX : g == G_ADR ? RRA_ADREN_MAX : g == G_KIT ? RRA_REPAIR_MAX : RRA_NITRO_MAX; }
static unsigned char *ShSupplyHave(int g) { RrArsenalSave *a = &g_ars->s; return g == G_BRIBE ? &a->bribes : g == G_MED ? &a->medikits : g == G_ADR ? &a->adrenaline : g == G_KIT ? &a->repairKits : &a->nitroPacks; }
static const char *ShBlurb(int g)
{   static char b[200];
    if (ShShK(g) >= 0) return g_rraShields[ShShK(g)].blurb;
    if (ShWeapon(g)) return g == 0 && g_ars->s.dmgLv[0] ? "Knuckle dusters: punches that land like a hammer.  Nobody can knock them out of your hand." : g == RRA_SHIELD ? RraShield(&g_ars->s)->blurb : g_rraWeapons[g].blurb;
    if (ShCharm(g)) return g_rraCharms[g - G_CH0].blurb;
    if (g == G_WING) return "Riders in your colours who taunt enemies off you.  If one goes down, the rival, assassin or cop they were fighting comes back for you.  Hired once, for the whole game.";
    switch (g) {
    case G_BOOTS: return "Your kicks.  Steel toes make them hurt; spring heels shove riders off the road; quick laces make them faster.";
    case G_VEST: return g_rraVests[g_ars->s.vest].blurb;
    case G_ARMG: return "Steel-plated forearm guards.  Parry bare-handed - without them only a weapon can turn a blow.  And an assassin's katana, one cut that kills, is just another hit.  Block, and a star, spike or ball bearing does nothing at all.";
    case G_BARM: return "Steel plating bolted to the bike: fork guards, crash bars, a skid plate.  Every level: hits do 8% less to you.";
    case G_PSCAN: return "Picks up the police and the black bikes: cops and assassins show on your course map and at the edge of the screen, every race.  Yours for good.";
    case G_AUTO: return "Strapped to your chest and wired to your pulse.  When you are badly hurt in a race it uses a medikit and an adrenaline shot by itself - from the ones you carry.";
    case G_MED: _snprintf(b, sizeof b, "Gauze, tape and something that might be morphine.  Press %c in a race: full health again.", g_ars->medKey ? g_ars->medKey : 'H'); b[sizeof b - 1] = 0; return b;
    case G_ADR: _snprintf(b, sizeof b, "Press %c in a race: ten seconds of hitting half as hard again and feeling half the pain.", g_ars->adrKey ? g_ars->adrKey : 'J'); b[sizeof b - 1] = 0; return b;
    case G_KIT: { char u[24], x[24]; IcHudLabel(12, u, sizeof u); IcHudLabel(13, x, sizeof x); _snprintf(b, sizeof b, "Wrenches, wire and a lot of tape.  Mends half of your bike's damage meter in the middle of a race.  Pick it with %s, use it with %s.", x, u); b[sizeof b - 1] = 0; return b; }
    case G_BRIBE: return RuleOn(RULE_BRIBE) ? "A fat envelope for the boys in blue.  Caught off your bike or stopped: they take it, ride off and leave you alone for two minutes." : "Not for sale: Game Options > Police bribes is off.";
    default: return "A bottle of the good stuff: three more nitro shots, used after your bike's own.  No nitro on the bike, no use."; } }
static int ShBadge(int g, char *b, size_t n, COLORREF *c)   /* the goods row's right column */
{   const RrArsenalSave *a = &g_ars->s; char m[24];
    *c = RGB(235, 235, 240);
    if (ShLocked(g)) { _snprintf(b, n, "LEVEL %d", ShReq(g) + 1); *c = RGB(200, 110, 100); b[n - 1] = 0; return 1; }
    if (ShShK(g) >= 0) { int k = ShShK(g); if (ShShOn(k)) { _snprintf(b, n, "EQUIPPED"); *c = RGB(140, 235, 120); } else if (ShShOwn(k)) { _snprintf(b, n, "OWNED"); *c = RGB(150, 200, 255); } else { ShMoney(b, n, ShD(g_rraShields[k].price)); if (ShD(g_rraShields[k].price) > ShCash()) *c = RGB(200, 110, 100); } }
    else if (ShWeapon(g)) {
        if (RraRangedOn(a) == g && g) { _snprintf(b, n, "EQUIPPED"); *c = RGB(140, 235, 120); }
        else if (g == 0 || RraCarried(a, g)) { _snprintf(b, n, "EQUIPPED"); *c = RGB(140, 235, 120); }
        else if (RraOwns(a, g)) { _snprintf(b, n, "OWNED"); *c = RGB(150, 200, 255); }
        else { ShMoney(b, n, ShD(g_rraWeapons[g].price)); if (ShD(g_rraWeapons[g].price) > ShCash()) *c = RGB(200, 110, 100); } }
    else if (g == G_WING) { int mx = RraWingMax(g_ars->level); if (a->wingmen >= mx) { _snprintf(b, n, "%d/%d", a->wingmen, mx); *c = RGB(150, 200, 255); } else { ShMoney(m, sizeof m, ShD(RraWingPrice(g_ars->level, a->wingmen))); _snprintf(b, n, "%d/%d   %s", a->wingmen, mx, m); } }
    else if (ShCharm(g)) { if (RraCharmWorn(a, g - G_CH0)) { _snprintf(b, n, "WORN"); *c = RGB(140, 235, 120); } else if (RraCharm(a, g - G_CH0)) { _snprintf(b, n, "OWNED"); *c = RGB(150, 200, 255); } else ShMoney(b, n, ShD(g_rraCharms[g - G_CH0].price)); }
    else if (ShSupply(g)) { ShMoney(m, sizeof m, ShD(ShSupplyPrice(g))); _snprintf(b, n, "%d/%d   %s", *ShSupplyHave(g), ShSupplyMax(g), m); if (*ShSupplyHave(g)) *c = RGB(150, 200, 255); }
    else if (g == G_BOOTS) _snprintf(b, n, "%d/%d  %d/%d  %d/%d", a->bootDmg, RRA_MAXLV, a->bootPush, RRA_MAXLV, RraBootFast(a), RRA_MAXLV);
    else if (g == G_VEST) { if (a->vest) { _snprintf(b, n, "ARMOUR %d/%d", a->vest, RRA_VEST_MAX); *c = a->vest >= RRA_VEST_MAX ? RGB(140, 235, 120) : RGB(150, 200, 255); } else ShMoney(b, n, ShD(g_rraVests[1].price)); }
    else if (g == G_ARMG) { if (a->armGuards) { _snprintf(b, n, "WEARING"); *c = RGB(140, 235, 120); } else ShMoney(b, n, ShD(RRA_ARMGUARD_PRICE)); }
    else if (g == G_AUTO) { if (RraAutoMed(a)) { _snprintf(b, n, "OWNED"); *c = RGB(150, 200, 255); } else ShMoney(b, n, ShD(RRA_AUTOMED_PRICE)); }
    else if (g == G_BARM) { _snprintf(b, n, "%d/%d", RraBikeArm(a), RRA_BARM_MAX); if (RraBikeArm(a)) *c = RGB(150, 200, 255); }
    else { if (a->scanners) { _snprintf(b, n, "OWNED"); *c = RGB(150, 200, 255); } else ShMoney(b, n, ShD(RRA_SCAN_PRICE)); }
    b[n - 1] = 0; return 1; }

/* the action buttons of goods g: label, price ("" = none), usable now (1) or not (0); returns how many (SH_NA at most).  A weapon owned (not the
   knuckles) has Equip / Unequip and its upgrades - nothing is sold back (user 2026-12-22), nothing repaired (2026-12-26) - SH_WPUP is the first upgrade's button */
#define SH_NA 7
static const char *const g_shForm[RRA_FORMS] = { "3 front", "3 back", "1 front 2 back", "2 front 1 back" };
static int ShWpOwned(int g) { return g > 0 && g < RRA_N && RraOwns(&g_ars->s, g); }
#define SH_WPUP 1
static void ShCharmWearAct(const RrArsenalSave *a, int c, char *t, char *pr)   /* a charm owned: Wear it / Take it off, how many are worn */
{   _snprintf(t, 48, RraCharmWorn(a, c) ? "Take it off" : "Wear it"); _snprintf(pr, 16, "%d/%d worn", RraCharmsOn(a), RraCharmMax(g_ars->level)); }
static int ShActions(int g, char t[SH_NA][48], char pr[SH_NA][16], int en[SH_NA])
{   const RrArsenalSave *a = &g_ars->s; int n = 0, i, k;
    for (i = 0; i < SH_NA; i++) t[i][0] = pr[i][0] = 0;
    if (ShLocked(g)) { _snprintf(t[0], 48, "Unlocks at level %d", ShReq(g) + 1); en[0] = 0; return 1; }
    if (ShShK(g) >= 0) { int k = ShShK(g);   /* a shield: bought, or the one carried - no upgrades */
        if (!ShShOwn(k)) { _snprintf(t[0], 48, "Buy"); ShMoney(pr[0], 16, ShD(g_rraShields[k].price)); } else _snprintf(t[0], 48, ShShOn(k) ? "Unequip" : "Equip");
        en[0] = 1; return 1; }
    if (ShWeapon(g)) {
        static const char *const what[3] = { "Damage", "", "Backhand" };
        if (g == 0) { _snprintf(t[n], 48, "Always with you"); en[n++] = 0; }
        else if (!RraOwns(a, g)) { _snprintf(t[n], 48, "Buy"); ShMoney(pr[n], 16, ShD(g_rraWeapons[g].price)); en[n++] = 1; }
        else if (RraCarried(a, g) || g == RraRangedOn(a)) { _snprintf(t[n], 48, "Unequip"); en[n++] = 1; }   /* (two main weapons, one ranged: arsenal_api.h RraRangedOn) */
        else { _snprintf(t[n], 48, "Equip"); en[n++] = 1; }
        for (k = 0; k < 2; k++) {   /* (damage, backhand; no durability - user 2026-12-26; no reach upgrades - user 2026-12-21: "makes no sense"; a weapon's reach is its own) */
            int i = k == 0 ? 0 : 2, lv = i == 0 ? a->dmgLv[g] : a->backLv[g];
            if (g == RRA_TASER && i == 0) { _snprintf(t[n], 48, "Stuns, does no damage"); en[n++] = 0; continue; }   /* (no damage to upgrade) */
            if (RraRanged(g) && i == 2) _snprintf(t[n], 48, "%s %d/%d", RraRng(g)->shots, RraShotsAt(g, lv), RraShotsAt(g, RRA_MAXLV));   /* (user 2026-12-21: "you can buy more max charges") */
            else _snprintf(t[n], 48, "%s %d/%d", g == 0 && i == 0 ? "Brass" : what[i], lv, i == 0 ? RraDmgMax(g) : RRA_MAXLV);
            if (lv >= (i == 0 ? RraDmgMax(g) : RRA_MAXLV)) { _snprintf(pr[n], 16, "max"); en[n++] = 0; continue; }
            if (ShUpLocked(lv)) { _snprintf(pr[n], 16, "Level %d", RraUpgradeReq(lv) + 1); en[n++] = 0; continue; }
            ShMoney(pr[n], 16, ShD(i == 2 ? RraShotsPrice(g, lv) : RraUpgradeCost(g, lv))); en[n++] = RraOwns(a, g); } }
    else if (g == G_BOOTS) {
        int lv[3] = { a->bootDmg, a->bootPush, RraBootFast(a) }; static const char *const what[3] = { "Steel toes", "Spring heels", "Quick laces" };
        for (i = 0; i < 3; i++) { _snprintf(t[n], 48, "%s %d/%d", what[i], lv[i], RRA_MAXLV);
            if (lv[i] >= RRA_MAXLV) { _snprintf(pr[n], 16, "max"); en[n++] = 0; } else if (g_ars->level < ShBootReq(lv[i])) { _snprintf(pr[n], 16, "Level %d", ShBootReq(lv[i]) + 1); en[n++] = 0; }
            else { ShMoney(pr[n], 16, ShD(RRA_BOOT_PRICE(lv[i]))); en[n++] = 1; } } }
    else if (g == G_BARM) {
        int lv = RraBikeArm(a); _snprintf(t[n], 48, "Bike armour %d/%d", lv, RRA_BARM_MAX);
        if (lv >= RRA_BARM_MAX) { _snprintf(pr[n], 16, "max"); en[n++] = 0; } else if (g_ars->level < lv) { _snprintf(pr[n], 16, "Level %d", lv + 1); en[n++] = 0; }   /* (plating n from race level n) */
        else { ShMoney(pr[n], 16, ShD(RraBikeArmPrice(lv))); en[n++] = 1; } }
    else if (g == G_VEST) {
        int nx = a->vest + 1;   /* (armour nx from level nx) */
        if (nx > RRA_VEST_MAX) { _snprintf(t[n], 48, "Wearing the best there is"); en[n++] = 0; }
        else { _snprintf(t[n], 48, "%s %s", nx == 1 ? "Buy" : "Upgrade:", g_rraVests[nx].name); if (g_ars->level + 1 < nx) { _snprintf(pr[n], 16, "Level %d", nx); en[n++] = 0; } else { ShMoney(pr[n], 16, ShD(g_rraVests[nx].price)); en[n++] = 1; } } }
    else if (g == G_ARMG) { if (a->armGuards) { _snprintf(t[n], 48, "Wearing them"); en[n++] = 0; } else { _snprintf(t[n], 48, "Buy"); ShMoney(pr[n], 16, ShD(RRA_ARMGUARD_PRICE)); en[n++] = 1; } }
    else if (g == G_PSCAN) { if (a->scanners) { _snprintf(t[n], 48, "Owned - it works"); en[n++] = 0; } else { _snprintf(t[n], 48, "Buy"); ShMoney(pr[n], 16, ShD(RRA_SCAN_PRICE)); en[n++] = 1; } }
    else if (g == G_AUTO) { if (RraAutoMed(a)) { _snprintf(t[n], 48, "Owned - it works"); en[n++] = 0; } else { _snprintf(t[n], 48, "Buy"); ShMoney(pr[n], 16, ShD(RRA_AUTOMED_PRICE)); en[n++] = 1; } }
    else if (ShNeedsNitro(g)) { _snprintf(t[n], 48, "Needs a nitro bike"); en[n++] = 0; }   /* (user 2026-12-21: "nitro related items should not be buyable in the store unless the bike has nitro installed") */
    else if (ShSupply(g)) {
        int have = *ShSupplyHave(g), mx = ShSupplyMax(g), k;
        for (k = 1; k <= 3; k += 2) { _snprintf(t[n], 48, "Buy %d", k); ShMoney(pr[n], 16, ShD(ShSupplyPrice(g) * k)); en[n++] = have + k <= mx; } }
    else if (g == G_WING) {
        int mx = RraWingMax(g_ars->level);
        if (a->wingmen >= mx) { _snprintf(t[n], 48, a->wingmen >= 3 ? "Full gang" : "Level up for more"); en[n++] = 0; }
        else { _snprintf(t[n], 48, "Hire wingman %d", a->wingmen + 1); ShMoney(pr[n], 16, ShD(RraWingPrice(g_ars->level, a->wingmen))); en[n++] = 1; }
        for (i = 0; i < 2; i++) {   /* the gang's upgrades (user 2026-12-20): weapons (they hit harder), armour (they take less) - for every wingman, hired or to be */
            int lv = i == 0 ? RraWingWpn(a) : RraWingArm(a);
            _snprintf(t[n], 48, "Gang %s %d/%d", i == 0 ? "weapons" : "armour", lv, RRA_WINGUP_MAX);
            if (lv >= RRA_WINGUP_MAX) { _snprintf(pr[n], 16, "max"); en[n++] = 0; } else if (ShUpLocked(lv)) { _snprintf(pr[n], 16, "Level %d", RraUpgradeReq(lv) + 1); en[n++] = 0; } else { ShMoney(pr[n], 16, ShD(i == 0 ? RraWingWpnPrice(lv) : RraWingArmPrice(lv))); en[n++] = 1; } }
        _snprintf(t[n], 48, "Formation"); _snprintf(pr[n], 16, "%s", g_shForm[RraFormOf(a)]); en[n++] = 1;   /* (free: the three known ones in turn, then each man's own place) */
        }
    else if (g == G_CH0 + RRC_THIEF) {   /* the Pickpocket's Glove: bought, then two upgrades (level-locked as the others) */
        int lv = RraThief(a);
        if (!lv) { _snprintf(t[n], 48, "Buy"); ShMoney(pr[n], 16, ShD(RraThiefPrice(0))); en[n++] = 1; }
        else { ShCharmWearAct(a, RRC_THIEF, t[n], pr[n]); en[n++] = 1;
            _snprintf(t[n], 48, "Quick fingers %d/%d  (%d%%)", lv, RRA_THIEF_MAX, RRA_THIEF_PCT(lv));
            if (lv >= RRA_THIEF_MAX) { _snprintf(pr[n], 16, "max"); en[n++] = 0; } else if (ShUpLocked(lv + 1)) { _snprintf(pr[n], 16, "Level %d", RraUpgradeReq(lv + 1) + 1); en[n++] = 0; }
            else { ShMoney(pr[n], 16, ShD(RraThiefPrice(lv))); en[n++] = 1; } } }
    else {
        int c = g - G_CH0;
        if (RraCharm(a, c)) { ShCharmWearAct(a, c, t[n], pr[n]); en[n++] = 1; }
        else { _snprintf(t[n], 48, "Buy"); ShMoney(pr[n], 16, ShD(g_rraCharms[c].price)); en[n++] = 1; } }
    for (i = 0; i < n; i++) { t[i][47] = 0; pr[i][15] = 0; }
    return n; }
/* the pictures: the club and the chain made here, the hammer and the tire iron are weapons.inc's (g_wp 1 / 2) */
static WpImg g_shClub, g_shChain;
static void ShMakeClub(WpImg *m)   /* a billy club: black lacquered hardwood, a ridged grip, the wrist strap */
{   int W = 30, H = 120, x, y; DWORD *p = (DWORD *)calloc((size_t)W * H, 4);
    strcpy(m->name, "Billy Club"); m->w = W; m->h = H; m->px = p; if (!p) return;
    for (y = 4; y < H - 6; y++) { float r = y < 84 ? 6.5f - (84 - y) * 0.012f : 5.0f; for (x = 0; x < W; x++) { float d = fabsf(x + 0.5f - 15); int s;
        if (d > r) continue; s = 34 + (int)((1 - d / r) * 30) + (x == 12 || x == 13 ? 55 : 0); if (y >= 84 && (y / 3) & 1) s -= 14; if (y < 7) s += 20;
        p[y * W + x] = 0xff000000u | ((DWORD)(s + 6) << 16) | ((DWORD)s << 8) | (DWORD)(s - 4 > 0 ? s - 4 : 0); } }
    for (y = H - 6; y < H; y++) for (x = 9; x < 21; x++) p[y * W + x] = 0xff3a2a1cu;   /* (the end cap) */
    for (y = 96; y < 118; y++) for (x = 0; x < W; x++) { float ex = (x - 15) / 13.0f, ey = (y - 107) / 11.0f, e = ex * ex + ey * ey; if (e > 0.75f && e < 1.0f && x < 9) p[y * W + x] = 0xff6b4220u; } }
static void ShMakeChain(WpImg *m)   /* a bike chain hanging down: steel links, side plates alternating with rollers */
{   int W = 26, H = 124, x, y, k; DWORD *p = (DWORD *)calloc((size_t)W * H, 4);
    strcpy(m->name, "Bike Chain"); m->w = W; m->h = H; m->px = p; if (!p) return;
    for (k = 0; k < 11; k++) { int cy = 6 + k * 11; float sway = sinf(k * 0.6f) * 3; for (y = cy - 7; y <= cy + 7; y++) for (x = 0; x < W; x++) {
        float ex = (x - 13 - sway) / ((k & 1) ? 6.0f : 8.0f), ey = (y - cy) / 7.0f, e = ex * ex + ey * ey; int s;
        if (y < 0 || y >= H || e > 1 || e < ((k & 1) ? 0.30f : 0.42f)) continue;
        s = 120 + (int)((1 - e) * 90) - (k & 1) * 30 + (ex < -0.3f ? 40 : 0); if (s > 235) s = 235;
        p[y * W + x] = 0xff000000u | ((DWORD)s << 16) | ((DWORD)s << 8) | (DWORD)(s + 12 > 255 ? 255 : s + 12); } } }

/* small drawing helpers for the other pictures (ARGB, row 0 = top): filled ellipses, boxes and thick lines with a light from the upper left */
static DWORD ShRgb(int r, int g, int b) { r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b; return 0xff000000u | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b; }
static int ShNew(WpImg *m, const char *name, int w, int h) { strcpy(m->name, name); m->w = w; m->h = h; m->px = (DWORD *)calloc((size_t)w * h, 4); return m->px != NULL; }
static void ShEll(WpImg *m, float cx, float cy, float rx, float ry, int r, int g, int b)   /* a shaded ellipse */
{   int x, y; for (y = 0; y < m->h; y++) for (x = 0; x < m->w; x++) { float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, e = dx * dx + dy * dy; int s;
        if (e > 1) continue; s = (int)(40 * (1 - e) - 30 * (dx + dy) * 0.5f); m->px[y * m->w + x] = ShRgb(r + s, g + s, b + s); } }
static void ShBox(WpImg *m, int x0, int y0, int x1, int y1, int r, int g, int b)   /* a shaded box: lighter top / left edge */
{   int x, y; for (y = y0; y < y1 && y < m->h; y++) for (x = x0; x < x1 && x < m->w; x++) { int s = (y == y0 || x == x0) ? 40 : (y == y1 - 1 || x == x1 - 1) ? -40 : (y1 - y) * 20 / (y1 - y0 + 1);
        if (x >= 0 && y >= 0) m->px[y * m->w + x] = ShRgb(r + s, g + s, b + s); } }
static void ShLine(WpImg *m, float x0, float y0, float x1, float y1, float wd, int r, int g, int b)   /* a thick line, rounded ends */
{   int x, y; float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    for (y = 0; y < m->h; y++) for (x = 0; x < m->w; x++) { float px = x + 0.5f - x0, py = y + 0.5f - y0, t = l2 > 0 ? (px * dx + py * dy) / l2 : 0, qx, qy, d;
        if (t < 0) t = 0; if (t > 1) t = 1; qx = px - t * dx; qy = py - t * dy; d = sqrtf(qx * qx + qy * qy);
        if (d <= wd * 0.5f) { int s = (int)(30 * (1 - d / (wd * 0.5f + 0.01f))); m->px[y * m->w + x] = ShRgb(r + s, g + s, b + s); } } }
static WpImg g_shPic[G_N];
static void ShMakePic(int g, WpImg *m)
{   int i;
    switch (g) {
    case 0:   /* brass knuckles (the upgraded fists): four rings over a grip bar */
        if (!ShNew(m, "Brass", 96, 60)) return;
        ShBox(m, 8, 34, 88, 50, 190, 150, 60);
        for (i = 0; i < 4; i++) { ShEll(m, 18 + i * 20.0f, 22, 11, 13, 200, 160, 70); ShEll(m, 18 + i * 20.0f, 22, 6, 8, 0, 0, 0); }
        for (i = 0; i < m->w * m->h; i++) if (m->px[i] == 0xff000000u) m->px[i] = 0;   /* (the finger holes see-through) */
        break;
    case G_BOOTS:   /* a biker boot: black leather shaft, a steel toe cap, a thick heel */
        if (!ShNew(m, "Boots", 80, 100)) return;
        ShBox(m, 20, 4, 50, 66, 52, 42, 36); ShBox(m, 18, 2, 52, 8, 70, 58, 48);   /* (the shaft, its collar) */
        ShEll(m, 44, 74, 28, 14, 52, 42, 36); ShBox(m, 20, 60, 50, 84, 52, 42, 36); ShEll(m, 64, 77, 10, 9, 140, 145, 155);   /* (the foot, the steel toe cap) */
        ShBox(m, 14, 84, 78, 92, 28, 24, 22); ShBox(m, 16, 92, 34, 100, 34, 30, 26);   /* (the sole, the heel) */
        for (i = 0; i < 5; i++) ShLine(m, 26, 14 + i * 10.0f, 44, 18 + i * 10.0f, 2, 150, 130, 100);   /* (the laces) */
        ShLine(m, 52, 30, 52, 62, 3, 170, 170, 180);   /* (the side buckle strap) */
        break;
    case G_VEST:   /* an armoured vest: dark panels, straps, plates */
        if (!ShNew(m, "Vest", 90, 104)) return;
        ShBox(m, 12, 22, 78, 100, 48, 56, 44); ShBox(m, 12, 4, 30, 26, 48, 56, 44); ShBox(m, 60, 4, 78, 26, 48, 56, 44);
        for (i = 0; i < 3; i++) { ShBox(m, 18, 34 + i * 22, 42, 52 + i * 22, 70, 78, 64); ShBox(m, 48, 34 + i * 22, 72, 52 + i * 22, 70, 78, 64); }
        ShBox(m, 44, 22, 46, 100, 20, 20, 20);
        break;
    case G_ARMG:   /* arm guards: two steel forearm plates, tapered to the wrist, riveted, two leather straps each */
        if (!ShNew(m, "Arm Guards", 90, 104)) return;
        for (i = 0; i < 2; i++) { int x0 = 8 + i * 42, y, x;
            for (y = 6; y < 100; y++) { float hw = 15 - (y - 6) * 0.06f; for (x = 0; x < 34; x++) { float d = fabsf(x + 0.5f - 17) / hw; int s;
                if (d > 1) continue; s = 120 + (int)(70 * (1 - d * d)) - (x < 17 ? 0 : 25) + (y < 9 ? 30 : 0); m->px[y * 90 + x0 + x] = ShRgb(s - 8, s, s + 10); } }
            ShBox(m, x0 + 1, 28, x0 + 33, 36, 92, 56, 30); ShBox(m, x0 + 3, 74, x0 + 31, 82, 92, 56, 30);   /* (the straps) */
            ShEll(m, x0 + 17, 16, 2.5f, 2.5f, 60, 60, 66); ShEll(m, x0 + 17, 56, 2.5f, 2.5f, 60, 60, 66); ShEll(m, x0 + 17, 92, 2.5f, 2.5f, 60, 60, 66); }   /* (rivets) */
        break;
    case G_MED:   /* a first-aid tin: white with a red cross, a handle on top */
        if (!ShNew(m, "Medikit", 64, 56)) return;
        ShBox(m, 20, 0, 44, 10, 80, 80, 88); ShBox(m, 24, 4, 40, 10, 0, 0, 0); for (i = 0; i < m->w * 10; i++) if (m->px[i] == 0xff000000u || m->px[i] == ShRgb(0, 0, 0)) m->px[i] = 0;
        ShBox(m, 0, 8, 64, 56, 225, 225, 225); ShBox(m, 26, 16, 38, 50, 210, 30, 30); ShBox(m, 14, 27, 50, 39, 210, 30, 30);
        break;
    case G_ADR:   /* an adrenaline syringe: barrel, yellow fluid, plunger, needle */
        if (!ShNew(m, "Adrenaline", 40, 120)) return;
        ShLine(m, 20, 100, 20, 118, 2, 200, 200, 210); ShBox(m, 11, 30, 29, 100, 205, 215, 225); ShBox(m, 13, 56, 27, 98, 240, 200, 40);
        ShBox(m, 17, 8, 23, 34, 150, 150, 160); ShBox(m, 6, 2, 34, 10, 90, 90, 100); ShBox(m, 4, 28, 36, 34, 120, 120, 130);
        break;
    case G_BARM:   /* bike armour: a steel plate with two bolts, a crash bar above */
        if (!ShNew(m, "Bike Armour", 100, 90)) return;
        ShBox(m, 14, 40, 86, 80, 70, 74, 84); ShBox(m, 10, 14, 90, 24, 100, 104, 116); ShEll(m, 26, 60, 4, 4, 180, 184, 196); ShEll(m, 74, 60, 4, 4, 180, 184, 196);
        break;
    case G_PSCAN:   /* a scanner: a handheld radio, an antenna, a red light */
        if (!ShNew(m, "Scanner", 60, 120)) return;
        ShLine(m, 42, 4, 42, 40, 5, 40, 40, 44); ShBox(m, 8, 34, 52, 116, 52, 54, 60); ShBox(m, 14, 44, 46, 70, 60, 120, 80);
        for (i = 0; i < 4; i++) ShBox(m, 14, 78 + i * 8, 46, 82 + i * 8, 30, 30, 34); ShEll(m, 20, 40, 3, 3, 240, 40, 40);
        break;
    case G_NOS:   /* a nitrous bottle: blue cylinder, a white band, a chrome valve */
        if (!ShNew(m, "Nitro", 34, 110)) return;
        ShBox(m, 12, 0, 22, 18, 170, 175, 185); ShEll(m, 17, 30, 16, 12, 30, 80, 190); ShBox(m, 1, 30, 33, 110, 30, 80, 190); ShBox(m, 1, 46, 33, 56, 225, 225, 230);
        break;
    case G_WING:   /* the gang: three helmeted riders in a row, the middle one bigger */
        if (!ShNew(m, "Gang", 120, 90)) return;
        ShEll(m, 22, 46, 15, 15, 70, 110, 200); ShBox(m, 12, 60, 34, 84, 60, 60, 70); ShEll(m, 98, 46, 15, 15, 70, 110, 200); ShBox(m, 86, 60, 108, 84, 60, 60, 70);
        ShEll(m, 60, 30, 20, 20, 235, 120, 40); ShBox(m, 40, 52, 80, 88, 50, 50, 60); ShEll(m, 60, 32, 13, 6, 40, 40, 60);
        break;
    case G_BRIBE:   /* a police bribe (user, 2026-12-20): a brown envelope, banknotes showing */
        if (!ShNew(m, "Bribe", 110, 70)) return;
        ShBox(m, 0, 10, 110, 70, 170, 130, 80); ShBox(m, 12, 0, 98, 22, 90, 150, 90); ShBox(m, 18, 4, 92, 18, 120, 180, 110); ShBox(m, 0, 34, 110, 40, 140, 100, 60);
        break;
    case G_CH0 + RRC_NITRO:   /* the Spark Plug Charm: a spark plug on a cord, a blue spark */
        if (!ShNew(m, "Spark", 56, 120)) return;
        ShLine(m, 28, 0, 28, 20, 2, 60, 50, 40); ShBox(m, 20, 18, 36, 52, 235, 235, 230); ShBox(m, 16, 52, 40, 68, 170, 170, 175); ShBox(m, 22, 68, 34, 96, 150, 150, 155);
        ShLine(m, 28, 96, 28, 104, 3, 120, 120, 125); ShLine(m, 28, 106, 18, 114, 3, 120, 190, 255); ShLine(m, 28, 106, 40, 116, 3, 120, 190, 255); ShEll(m, 28, 106, 4, 4, 200, 230, 255);
        break;
    case G_CH0 + RRC_BOOST:   /* the Rabbit's Foot: a furry foot on a chain */
        if (!ShNew(m, "Rabbit", 56, 120)) return;
        for (i = 0; i < 4; i++) ShEll(m, 28, 6 + i * 9.0f, 4, 5, 190, 180, 120);
        ShEll(m, 28, 64, 16, 26, 220, 205, 180); ShEll(m, 28, 96, 13, 18, 230, 215, 190); ShEll(m, 22, 108, 5, 5, 200, 170, 160); ShEll(m, 34, 108, 5, 5, 200, 170, 160);
        break;
    case G_CH0 + RRC_LEECH:   /* the Vampire Fang: a curved white fang with a red tip, on a cord */
        if (!ShNew(m, "Fang", 56, 120)) return;
        ShLine(m, 28, 0, 28, 24, 2, 60, 50, 40); ShEll(m, 28, 30, 9, 8, 200, 170, 60);
        for (i = 0; i < 70; i++) { float t = i / 70.0f, x = 28 + 14 * t * t, y = 36 + i * 1.1f, r = 10 * (1 - t) + 1; ShEll(m, x, y, r, 2, i > 56 ? 200 : 235, i > 56 ? 30 : 230, i > 56 ? 30 : 215); }
        break;
    case G_CH0 + RRC_TORCH:   /* the Miner's Lamp: a brass lamp with a bright lens */
        if (!ShNew(m, "Lamp", 80, 110)) return;
        ShLine(m, 40, 2, 40, 18, 3, 140, 110, 60); ShBox(m, 22, 18, 58, 30, 170, 130, 60); ShBox(m, 18, 30, 62, 92, 180, 140, 70);
        ShEll(m, 40, 60, 16, 16, 255, 245, 190); ShEll(m, 40, 60, 9, 9, 255, 255, 235); ShBox(m, 14, 92, 66, 104, 150, 115, 55);
        break;
    case G_CH0 + RRC_GOGGLES:   /* the VR Goggles: a dark visor, two cyan lenses, a strap */
        if (!ShNew(m, "Goggles", 110, 70)) return;
        ShBox(m, 6, 14, 104, 56, 40, 42, 52); ShEll(m, 32, 36, 20, 16, 40, 200, 230); ShEll(m, 78, 36, 20, 16, 40, 200, 230); ShEll(m, 32, 36, 10, 8, 200, 250, 255); ShEll(m, 78, 36, 10, 8, 200, 250, 255);
        ShBox(m, 0, 26, 8, 40, 30, 30, 36); ShBox(m, 102, 26, 110, 40, 30, 30, 36);
        break;
    case G_CH0 + RRC_THIEF:   /* the Pickpocket's Glove: a black fingerless glove, a palm, four finger stubs and a thumb, a gold coin on a cord */
        if (!ShNew(m, "Glove", 80, 120)) return;
        ShLine(m, 40, 0, 40, 18, 2, 60, 50, 40); ShEll(m, 40, 24, 8, 8, 230, 190, 60); ShEll(m, 40, 24, 4, 4, 255, 225, 110);
        ShBox(m, 20, 60, 60, 104, 35, 35, 40); ShBox(m, 22, 104, 58, 116, 70, 60, 55);
        for (i = 0; i < 4; i++) { ShBox(m, 20 + i * 10, 40, 29 + i * 10, 62, 35, 35, 40); ShBox(m, 21 + i * 10, 34, 28 + i * 10, 42, 225, 185, 150); }
        ShLine(m, 18, 78, 6, 60, 8, 35, 35, 40); ShEll(m, 6, 58, 4, 4, 225, 185, 150);
        break; } }
/* the goods' HD pictures (user, 2026-12-04: "can you do sprites for the items please in the shop"): data\mod\shop\<key>.png (analysis\shop\items.py), ARGB
   with alpha, taken over the pictures drawn here; a missing file falls back to those (tried once) */
static const char *ShKey(int g)
{   static const char *const w[RRA_N] = { "bare_knuckles", "metal_bat", "bearing_gun", "tire_iron", "bike_chain", "taser", "ninja_star", "mace", "bb_uzi", "shield", "wrench", "bo_shuriken", "flare_gun", "katana", "bb_shotgun", "bb_rifle" };
    static const char *const o[] = { "boots", "armoured_vest", "arm_guards", "bike_armour", "police_scanner", "auto_medikit", "medikit", "adrenaline_shot", "repair_kit", "nitro_pack", "police_bribe" };
    static const char *const c[RRC_N] = { "spark_plug_charm", "rabbits_foot", "vampire_fang", "miners_lamp", "vr_goggles", "pickpockets_glove", "lucky_bullet", "magpie_feather", "lizards_tail" };
    if (g == 0) { static const char *const k[4] = { "bare_knuckles", "brass_knuckles", "brass_knuckles_2", "brass_knuckles_3" }; return k[g_ars->s.dmgLv[0] & 3]; }
    if (ShShK(g) >= 0) return g_rraShields[ShShK(g)].key;
    if (ShWeapon(g)) return w[g];
    if (ShCharm(g)) return c[g - G_CH0];
    if (g == G_WING) return "wingmen";
    if (g == G_VEST) return g_rraVests[g_ars->s.vest].key;
    return g - G_BOOTS < (int)(sizeof o / sizeof o[0]) ? o[g - G_BOOTS] : NULL; }
static const WpImg *ShHdPicture(int g)
{   static WpImg hd[G_N + 3]; static char tried[G_N + 3]; int i = g == 0 && g_ars->s.dmgLv[0] ? G_N - 1 + (g_ars->s.dmgLv[0] & 3) : g;   /* (G_N ..: brass knuckles, studded, spiked) */
    const char *k = ShKey(g); char path[MAX_PATH]; SDL_Surface *s, *c; int y;
    if (!k || i < 0 || i > G_N + 2) return NULL;
    if (hd[i].px && lstrcmpA(hd[i].name, k)) { free(hd[i].px); hd[i].px = NULL; tried[i] = 0; }   /* (the picture of this good changed: the armour upgraded) */
    if (hd[i].px) return &hd[i];
    if (tried[i]) return NULL;
    tried[i] = 1; _snprintf(path, sizeof path, "mod\\shop\\%s.png", k); path[sizeof path - 1] = 0;
    if (!(s = SDL_LoadPNG(path))) return NULL;
    c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); if (!c) return NULL;
    lstrcpynA(hd[i].name, k, sizeof hd[i].name); hd[i].w = c->w; hd[i].h = c->h; hd[i].px = (DWORD *)malloc((size_t)c->w * c->h * 4);
    if (hd[i].px) { for (y = 0; y < c->h; y++) memcpy(hd[i].px + y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4); LOG("shop picture: %s (%dx%d)", path, c->w, c->h); }
    SDL_DestroySurface(c);
    return hd[i].px ? &hd[i] : NULL; }
static const WpImg *ShPicture(int g)
{   const WpImg *hdp = ShHdPicture(g);
    if (hdp) return hdp;
    WpList();
    if (ShWeapon(g) && g > 0) {
        if (g == 1) { if (!g_shClub.px) ShMakeClub(&g_shClub); return &g_shClub; }
        if (g == 4) { if (!g_shChain.px) ShMakeChain(&g_shChain); return &g_shChain; }
        { int i = g_rraWeapons[g].pic; return i > 0 && i < g_wpN ? &g_wp[i] : NULL; } }
    if (g == 0 && !g_ars->s.dmgLv[0]) {   /* bare knuckles: a clenched fist (skin, four knuckles, the thumb across) */
        static WpImg fist; int i;
        if (!fist.px && ShNew(&fist, "Fist", 90, 80)) {
            ShEll(&fist, 46, 46, 38, 30, 225, 170, 130);
            for (i = 0; i < 4; i++) ShEll(&fist, 18 + i * 19.0f, 26, 11, 13, 230, 178, 138);
            ShLine(&fist, 14, 56, 56, 52, 14, 215, 160, 120); }
        return fist.px ? &fist : NULL; }
    if (!g_shPic[g].px) ShMakePic(g, &g_shPic[g]);
    return g_shPic[g].px ? &g_shPic[g] : NULL; }
/* picture m into the 16-bit surface: fitted into the box, turned by `ang` radians round its middle, 3 x 3 samples a pixel, blended by alpha */
static void ShBlit(Surf *s, const WpImg *m, int bx, int by, int bw, int bh, float ang)
{   float ca = cosf(ang), sa = sinf(ang), ew, eh, sc, cx = bx + bw * 0.5f, cy = by + bh * 0.5f; int x, y;
    if (!m || !m->px || s->bpp != 16) return;
    ew = fabsf(m->w * ca) + fabsf(m->h * sa); eh = fabsf(m->w * sa) + fabsf(m->h * ca); sc = (float)bw / ew;
    if ((float)bh / eh < sc) sc = (float)bh / eh;
    for (y = by; y < by + bh && y < s->h; y++) { WORD *row = (WORD *)(s->bits + (size_t)y * s->pitch); for (x = bx; x < bx + bw && x < s->w; x++) {
        int k, n = 0; float r = 0, g = 0, b = 0, al = 0;
        for (k = 0; k < 9; k++) { float dx = (x + (k % 3 + 0.5f) / 3 - cx) / sc, dy = (y + (k / 3 + 0.5f) / 3 - cy) / sc; int u = (int)floorf(dx * ca + dy * sa + m->w * 0.5f), v = (int)floorf(-dx * sa + dy * ca + m->h * 0.5f); DWORD c;
            if (u < 0 || u >= m->w || v < 0 || v >= m->h) continue; c = m->px[v * m->w + u]; if ((c >> 24) == 0) continue;
            {   float wa = (c >> 24) / 255.0f; r += ((c >> 16) & 255) * wa; g += ((c >> 8) & 255) * wa; b += (c & 255) * wa; al += wa; n++; } }   /* (weighted by alpha: soft edges) */
        if (!n || al <= 0) continue; r /= al; g /= al; b /= al; al /= 9.0f;
        {   WORD o = row[x]; float orr = (float)((o >> 11) << 3), og = (float)(((o >> 5) & 63) << 2), ob = (float)((o & 31) << 3);
            r = orr + (r - orr) * al; g = og + (g - og) * al; b = ob + (b - ob) * al;
            row[x] = (WORD)((((int)r >> 3) << 11) | (((int)g >> 2) << 5) | ((int)b >> 3)); } } } }

static void ShBar(HDC dc, int x, int y, int w, float v, float next, COLORREF c)   /* a stat bar: v (0..1) filled, up to next lighter (the next upgrade) */
{   IcBox(dc, x, y, w, 10, RGB(30, 30, 52), RGB(80, 80, 120), 4);
    if (next > v) IcBox(dc, x + 1, y + 1, (int)((w - 2) * (next > 1 ? 1 : next)), 8, IcDim(c, 40), IcDim(c, 40), 3);
    IcBox(dc, x + 1, y + 1, (int)((w - 2) * (v > 1 ? 1 : v)), 8, c, c, 3); }
static void ShWrap(HDC dc, int x, int y, int w, const char *t, COLORREF c, int lh)   /* words wrapped into width w */
{   char line[160]; int n = 0; const char *p = t;
    while (*p) { const char *e = p; int k; SIZE sz; while (*e == ' ') e++; k = 0; while (e[k] && e[k] != ' ') k++;
        if (n + 1 + k >= (int)sizeof line) break;
        { char tr[160]; memcpy(tr, line, n); tr[n] = 0; if (n) strcat(tr, " "); strncat(tr, e, k); GetTextExtentPoint32A(dc, tr, (int)strlen(tr), &sz);
          if (sz.cx > w && n) { line[n] = 0; IcText(dc, x, y, line, c, TA_LEFT | TA_TOP); y += lh; n = 0; continue; } strcpy(line, tr); n = (int)strlen(line); }
        p = e + k; }
    if (n) { line[n] = 0; IcText(dc, x, y, line, c, TA_LEFT | TA_TOP); } }


/* the layout (frame pixels): tabs, a 3 x 3 grid of tiles (user 2026-12-22 "Put 3 rows of weapons"), the detail panel on the right with its buttons, Leave top left ("put the Leave ... top left corner") */
#define SH_COLS 3
static void ShTabRect(int t, RECT *r) { SetRect(r, 16 + t * 100, 62, 16 + t * 100 + 96, 82); }
static void ShTileRectT(int tab, int k, RECT *r)   /* a tile's place.  The Primary counter's third column - the shields - holds more than three: short tiles then, all in the three rows' height */
{   int x = 16 + (k % SH_COLS) * 134, y = 90 + (k / SH_COLS) * 104, o[G_N + 8], n, i, ns = 0;
    SetRect(r, x, y, x + 128, y + 99);
    if (tab != 0 || k % SH_COLS != 2) return;
    n = ShSlots(tab, o); for (i = 2; i < n; i += SH_COLS) if (o[i] >= 0) ns++;
    if (ns > 3) { int pitch = 312 / ns; y = 90 + (k / SH_COLS) * pitch; SetRect(r, x, y, x + 128, y + pitch - 5); } }
static int ShShort(const RECT *r) { return r->bottom - r->top < 90; }
static void ShButRect(int j, int n, RECT *r) { if (n > 6) SetRect(r, 432, 250 + j * 19, 624, 250 + j * 19 + 17); else if (n > 4) SetRect(r, 432, 272 + j * 19, 624, 272 + j * 19 + 17); else SetRect(r, 432, 282 + j * 24, 624, 282 + j * 24 + 21); }   /* (six: a weapon owned - packed tighter) */
static void ShLeaveRect(RECT *r) { SetRect(r, 16, 16, 136, 46); }
/* the Gang page's free space: the formation seen from above, and what the wingmen do (user 2026-12-23 "in the wingman screen can you allow customisation of the formations and an
   explanation of what the wingmen do") */
static void ShGang(HDC dc, const RrArsenalSave *a, HFONT fBig, HFONT fMid, HFONT fSm)
{   static const int px[RRA_PLACES] = { 0, -76, 76, -76, 76, 0 }, py[RRA_PLACES] = { -54, -36, -36, 34, 34, 54 }; int k, x, y, cx = 282, cy = 172; char t[8]; RECT r;
    IcBox(dc, 154, 90, 256, 164, RGB(34, 34, 40), RGB(90, 90, 130), 10);
    for (y = 98; y < 248; y += 22) { SetRect(&r, cx - 39, y, cx - 37, y + 12); FillRect(dc, &r, (HBRUSH)GetStockObject(GRAY_BRUSH)); SetRect(&r, cx + 37, y, cx + 39, y + 12); FillRect(dc, &r, (HBRUSH)GetStockObject(GRAY_BRUSH)); }
    SelectObject(dc, fSm); IcText(dc, 162, 94, "AHEAD", RGB(255, 170, 90), TA_LEFT | TA_TOP); IcText(dc, 162, 236, "BEHIND", RGB(120, 190, 255), TA_LEFT | TA_TOP);
    IcBox(dc, cx - 15, cy - 14, 30, 28, RGB(90, 78, 16), RGB(255, 235, 80), 8); SelectObject(dc, fMid); IcText(dc, cx, cy - 8, "You", RGB(255, 235, 80), TA_CENTER | TA_TOP);
    for (k = 0; k < 3; k++) { int p = RraPlace(a, k), on = k < a->wingmen, fr = p <= RRA_PL_AHEADR; COLORREF c = !on ? RGB(95, 95, 105) : fr ? RGB(255, 170, 90) : RGB(120, 190, 255);
        x = cx + px[p]; y = cy + py[p]; IcBox(dc, x - 12, y - 12, 24, 24, !on ? RGB(40, 40, 48) : fr ? RGB(96, 48, 14) : RGB(20, 50, 92), c, 8); _snprintf(t, sizeof t, "%d", k + 1); IcText(dc, x, y - 8, t, c, TA_CENTER | TA_TOP); }
    IcBox(dc, 14, 256, 396, 136, RGB(18, 18, 38), RGB(90, 90, 130), 12);
    SelectObject(dc, fBig); IcText(dc, 24, 260, "What your wingmen do", RGB(255, 235, 80), TA_LEFT | TA_TOP); SelectObject(dc, fSm);
    IcText(dc, 24, 286, "Taunt: an enemy they take on fights them instead of you.", RGB(225, 225, 240), TA_LEFT | TA_TOP);
    IcText(dc, 24, 303, "Ahead of you: they fight anyone in range.", RGB(255, 170, 90), TA_LEFT | TA_TOP);
    IcText(dc, 24, 320, "Behind you: they go for cops, assassins and rivals who start on you.", RGB(120, 190, 255), TA_LEFT | TA_TOP);
    IcText(dc, 24, 337, "Knocked off: whoever they were fighting comes back for you.", RGB(255, 120, 100), TA_LEFT | TA_TOP);
    IcText(dc, 24, 354, "They catch up again after about 15 seconds.", RGB(225, 225, 240), TA_LEFT | TA_TOP);
    IcText(dc, 24, 371, "Gang weapons and armour make all of them hit harder and last longer.", RGB(225, 225, 240), TA_LEFT | TA_TOP); }
static const char *ShHelp(const ShState *s)   /* one line for the selected button (the tiles explain themselves) */
{   static char b[160]; int g = s->cur, j = s->sel - SH_A;
    b[0] = 0;
    if (!ShIsAction(s->sel)) return b;
    if (ShShK(g) >= 0) { _snprintf(b, sizeof b, "A shield takes one of your two weapon places.  It comes up when you block; you hit with your other weapon or your fists."); b[sizeof b - 1] = 0; return b; }
    if (ShWeapon(g)) { int u = j - SH_WPUP;
        if (j == 0) _snprintf(b, sizeof b, RraRanged(g) ? "One secondary weapon at a time, on its own button: hold it to aim at a rider beside or ahead of you, let go to fire." : "Carry two primary weapons.  Prev / Next weapon switch between them and your fists in a race.");
        else if (RraRanged(g) && u == 1) _snprintf(b, sizeof b, "%d more a race (%d at most).  %s uses one; they come back at the next race.", RraRng(g)->step, RraShotsAt(g, RRA_MAXLV), g == RRA_TASER ? "Every hit" : "Every shot");
        else _snprintf(b, sizeof b, u == 0 ? (g == RRA_BEARING ? "One upgrade only: it hits as if riders wore one level less armour." : g == RRA_TASER ? "It stuns, and leaves the hurting to you and your gang." : g ? "+10 %% hitting power a level." : "Brass on your knuckles: +25 %% punching power a level.") : "A backhand that lands (the attack to your other side) gives you a burst of speed."); }
    else if (g == G_BOOTS) _snprintf(b, sizeof b, j == 0 ? "Steel toes: kicks do +30 %% damage a level." : j == 1 ? "Spring heels: each level makes your kicks shove riders harder." : "Quick laces: each level makes your kicks quicker; all three give full speed.");
    else if (g == G_VEST) { int nx = g_ars->s.vest + 1; if (nx > RRA_VEST_MAX) _snprintf(b, sizeof b, "Hits do %d%% less to you.", RraVestPct(g_ars->s.vest)); else _snprintf(b, sizeof b, "Next: %s, hits do %d%% less.%s  Your rivals wear better armour every level too.", g_rraVests[nx].name, g_rraVests[nx].pct, nx == RRA_VEST_BLADE ? "  Blades cannot kill you." : ""); }
    else if (g == G_WING) _snprintf(b, sizeof b, j == 0 ? "Hire a wingman (the level caps how many)." : j == 1 ? "Gang weapons: your wingmen hit +15%% harder a level." : j == 2 ? "Gang armour: your wingmen take 12%% less a level."
        : "Enter: the next formation.  Wingmen in front fight anyone in range, those behind guard you.");
    else if (g == G_NOS) _snprintf(b, sizeof b, g_ars->bikeNitro ? "%d nitro shots a pack, used after your bike's own." : "%d shots a pack - only sold for a bike with nitro.", RRA_NITRO_SHOTS);
    else if (g == G_AUTO) _snprintf(b, sizeof b, "Works at %d%% health or less.  No supplies on you, nothing to use: stock up under Supplies.", RRA_AUTOMED_PCT);
    else if (g == G_MED || g == G_ADR) _snprintf(b, sizeof b, "Carried until used: press %c in a race.", g == G_MED ? (g_ars->medKey ? g_ars->medKey : 'H') : (g_ars->adrKey ? g_ars->adrKey : 'J'));
    else if (g == G_KIT) _snprintf(b, sizeof b, "Carry up to %d.  Fixes %d%% of the bike each - it cannot save a bike already wrecked.", RRA_REPAIR_MAX, RRA_REPAIR_PCT);
    else if (ShCharm(g)) _snprintf(b, sizeof b, g == G_CH0 + RRC_THIEF && j == 1 ? "Quicker fingers: more of your bare-handed swings take a weapon." : "Only the charms you wear work: %d at once at your level.", RraCharmMax(g_ars->level));
    else if (g == G_BRIBE) _snprintf(b, sizeof b, "Carry up to %d.  Used when the police catch you: no bust, no police for 2 minutes.", RRA_BRIBE_MAX);
    b[sizeof b - 1] = 0; return b; }

/* behind the shop: data\mod\shop\background.png, a 16:9 picture (user 2026-12-23: a hardware store background, "make sure its widescreen to fit").  Its middle
   640x480 goes into the frame; ShBackDraw then draws the picture itself across the window at full size and the frame over it, see-through where the frame still
   shows that middle.  No file: the Street's picture as before */
static SdPic g_shBg; static SDL_Surface *g_shBgS; static const Surf *g_shBgOn;   /* g_shBgOn: the open shop's frame */
#define SH_BGGAIN 80   /* % of the picture's brightness */
static int ShBackLoad(void)
{   static int tried; SDL_Surface *s; int x, y, x0;
    if (tried) return g_shBg.px != NULL; tried = 1;
    if (!(s = SDL_LoadPNG("mod\\shop\\background.png"))) return 0;
    g_shBgS = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); if (!g_shBgS) return 0;
    for (y = 0; y < g_shBgS->h; y++) { DWORD *q = (DWORD *)((BYTE *)g_shBgS->pixels + (size_t)y * g_shBgS->pitch);   /* dimmed, for the text on it */
        for (x = 0; x < g_shBgS->w; x++) q[x] = 0xff000000u | ((((q[x] >> 16) & 255) * SH_BGGAIN / 100) << 16) | ((((q[x] >> 8) & 255) * SH_BGGAIN / 100) << 8) | ((q[x] & 255) * SH_BGGAIN / 100); }
    if (!(g_shBg.px = (WORD *)malloc(640 * 480 * 2))) return 0;
    g_shBg.w = 640; g_shBg.h = 480; x0 = (g_shBgS->w - g_shBgS->h * 4 / 3) / 2; if (x0 < 0) x0 = 0;
    for (y = 0; y < 480; y++) { const DWORD *q = (const DWORD *)((const BYTE *)g_shBgS->pixels + (size_t)(y * g_shBgS->h / 480) * g_shBgS->pitch);
        for (x = 0; x < 640; x++) { int sx = x0 + x * (g_shBgS->h * 4 / 3) / 640; DWORD c = q[sx < g_shBgS->w ? sx : g_shBgS->w - 1]; g_shBg.px[y * 640 + x] = (WORD)((((c >> 19) & 31) << 11) | (((c >> 10) & 63) << 5) | ((c >> 3) & 31)); } }
    LOG("shop background: %dx%d", g_shBgS->w, g_shBgS->h); return 1; }
static int ShBackDraw(const Surf *s, const DWORD *px)
{   static SDL_Renderer *ren; static SDL_Texture *big, *fr; static DWORD *k; SDL_FRect pic, src, dst; int i;
    if (!g_shBgOn || s != g_shBgOn || !g_shBg.px || s->w != 640 || s->h != 480) return 0;
    if (ren != g_ren) { ren = g_ren; big = SDL_CreateTextureFromSurface(g_ren, g_shBgS); fr = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 640, 480);
        if (big) { SDL_SetTextureBlendMode(big, SDL_BLENDMODE_NONE); SDL_SetTextureScaleMode(big, SDL_SCALEMODE_LINEAR); } if (fr) SDL_SetTextureBlendMode(fr, SDL_BLENDMODE_BLEND); }
    if (!k) k = (DWORD *)malloc(640 * 480 * 4);
    if (!big || !fr || !k || !SDL_GetRenderLogicalPresentationRect(g_ren, &pic) || pic.w <= 0) return 0;
    for (i = 0; i < 640 * 480; i++) { WORD v = g_shBg.px[i]; DWORD r = v >> 11, g = (v >> 5) & 63, b = v & 31;   /* (as ToRGB32) */
        DWORD c = 0xff000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2)); k[i] = px[i] == c ? c & 0xffffff : px[i]; }
    SDL_UpdateTexture(fr, NULL, k, 640 * 4); SDL_SetTextureScaleMode(fr, g_vid.filter ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    SDL_SetRenderLogicalPresentation(g_ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED); SDL_SetRenderScale(g_ren, 1.0f, 1.0f);
    src.y = 0; src.h = (float)g_shBgS->h; dst.y = pic.y; dst.h = pic.h;
    if (VidScale() == VS_WIDE) { src.x = 0; src.w = (float)g_shBgS->w; dst.w = pic.w * (src.w / src.h) * 0.75f; dst.x = pic.x + (pic.w - dst.w) / 2; }
    else { src.w = src.h * 4 / 3; src.x = (g_shBgS->w - src.w) / 2; dst.x = pic.x; dst.w = pic.w; }   /* (a 4:3 / stretched view: its middle) */
    SDL_RenderTexture(g_ren, big, &src, &dst); SDL_RenderTexture(g_ren, fr, NULL, &pic);
    g_mwDrawn = 1; WsApplyRenderer(); return 1; }

static void ShDraw(Surf *tmp, const Surf *base, const ShState *s, DWORD now)
{   HDC dc; HFONT title, fSm, fMid, fBig, fTab, old; int i, g = s->cur, na, en[SH_NA], first = g_shTabFirst[s->tab], ng = ShGoodsN(s->tab); char t[128], m[24], at[SH_NA][48], pr[SH_NA][16]; const RrArsenalSave *a = &g_ars->s; RECT r;
    static const int clsBase[3] = { 256, 320, 384 };
    {   /* behind the shop: the Street's own picture, dimmed, without its menu text (user, 2026-12-04: "remove the black background from the shop");
           no picture: the Street's frame as it was, blacked out */
        static SdPic bg; int own = ShBackLoad(); if (!own) SdLoadPic(&bg, "Images\\STREET.RRI", 0, 0, 640, 480, 640, 480, 40);
        if (own && tmp->w == 640 && tmp->h == 480) SdBlit(tmp, &g_shBg, 0, 0);
        else if (bg.px && tmp->w >= 640 && tmp->h >= 480) { memset(tmp->bits, 0, (size_t)tmp->pitch * tmp->h); SdBlit(tmp, &bg, (tmp->w - 640) / 2, (tmp->h - 480) / 2); }
        else { memcpy(tmp->bits, base->bits, (size_t)tmp->pitch * tmp->h); SdDarken(tmp, 0, 0, tmp->w, tmp->h); SdDarken(tmp, 8, 8, 632, 472); SdDarken(tmp, 8, 8, 632, 472); } }
    S_GetDC(&tmp->itf, &dc); SetBkMode(dc, TRANSPARENT);
    title = CreateFontA(40, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_IMPACT)); fTab = CreateFontA(17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_IMPACT));
    fBig = CreateFontA(24, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_IMPACT));
    fSm = CreateFontA(13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_ARIAL)); fMid = CreateFontA(14, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_ARIAL));
    old = (HFONT)SelectObject(dc, title); IcText(dc, 152, 10, "Hurt Hardware", RGB(255, 96, 40), TA_LEFT | TA_TOP);
    SelectObject(dc, fBig); ShMoney(m, sizeof m, ShCash()); _snprintf(t, sizeof t, "Cash: %s", m); t[sizeof t - 1] = 0; IcText(dc, 620, 20, t, RGB(140, 235, 120), TA_RIGHT | TA_TOP);
    if (g_ars && g_ars->s.pad2[0]) { SelectObject(dc, fMid); _snprintf(t, sizeof t, "SALE: %d%% OFF everything today", g_ars->s.pad2[0]); t[sizeof t - 1] = 0; IcText(dc, 620, 45, t, RGB(255, 215, 90), TA_RIGHT | TA_TOP); SelectObject(dc, fBig); }
    SelectObject(dc, fTab);
    for (i = 0; i < SH_TABS; i++) { int on = i == s->tab; ShTabRect(i, &r);   /* the tabs */
        IcBox(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, on ? RGB(70, 58, 16) : RGB(26, 26, 50), on ? RGB(255, 235, 80) : RGB(80, 80, 120), 6);
        IcText(dc, (r.left + r.right) / 2, r.top + 1, g_shTab[i], on ? RGB(255, 235, 80) : RGB(170, 170, 195), TA_CENTER | TA_TOP); }
    for (i = 0; i < ng; i++) {   /* the tiles: a plate, the badge top right, the name under the picture (drawn after the text, below) */
        int gg = ShAt(s->tab, i), on = s->sel == i, cur = gg == g; COLORREF bc;
        if (gg < 0) continue;
        ShTileRectT(s->tab, i, &r);
        IcBox(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, on ? RGB(60, 52, 22) : RGB(20, 20, 42), on ? RGB(255, 235, 80) : cur ? RGB(200, 160, 90) : RGB(70, 70, 110), 10);
        ShBadge(gg, t, sizeof t, &bc); SelectObject(dc, fMid); IcText(dc, r.right - 6, r.top + 4, t, bc, TA_RIGHT | TA_TOP);
        SelectObject(dc, fMid); if (ShShort(&r)) IcText(dc, r.right - 6, r.bottom - 19, ShName(gg), on ? RGB(255, 235, 80) : RGB(225, 225, 235), TA_RIGHT | TA_TOP);   /* (a short tile: the picture left, the words right) */
        else IcText(dc, (r.left + r.right) / 2, r.bottom - 19, ShName(gg), on ? RGB(255, 235, 80) : RGB(225, 225, 235), TA_CENTER | TA_TOP); }
    ShLeaveRect(&r);   /* Leave the shop */
    IcBox(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, s->sel == SH_LEAVE ? RGB(60, 52, 22) : RGB(26, 26, 50), s->sel == SH_LEAVE ? RGB(255, 235, 80) : RGB(80, 80, 120), 8);
    SelectObject(dc, fTab); IcText(dc, (r.left + r.right) / 2, r.top + 5, "Leave Hardware", s->sel == SH_LEAVE ? RGB(255, 235, 80) : RGB(225, 225, 235), TA_CENTER | TA_TOP);
    IcBox(dc, 422, 88, 206, 300, RGB(18, 18, 38), RGB(90, 90, 130), 12);   /* the detail panel */
    SelectObject(dc, fBig); IcText(dc, 432, 94, ShName(g), RGB(255, 235, 80), TA_LEFT | TA_TOP);
    SelectObject(dc, fSm); ShWrap(dc, 432, 124, 186, ShBlurb(g), RGB(215, 215, 230), 14);
    SelectObject(dc, fSm);
    if (ShShK(g) >= 0) { const RrShieldDef *d = &g_rraShields[ShShK(g)]; int y0 = 192, dy = 16;   /* a shield's bars: how much it stops, how fast it is up, its parry */
        IcText(dc, 432, y0, "Block", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + 3, 118, (100 - d->through) / 100.0f, 0, RGB(235, 90, 60));
        IcText(dc, 432, y0 + dy, "Raise", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + dy + 3, 118, (6 - d->raise) / 5.0f, 0, RGB(250, 210, 70));
        IcText(dc, 432, y0 + 2 * dy, "Parry", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + 2 * dy + 3, 118, d->parry / 5.0f, 0, RGB(90, 170, 250));
        IcText(dc, 432, y0 + 3 * dy, "Stuns", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + 3 * dy + 3, 118, d->zaps / 4.0f, 0, RGB(120, 200, 250)); }
    else if (ShWeapon(g)) {   /* the bars: damage, reach, swing speed, block, backhand boost */
        int cls = g_rraWeapons[g].cls, y0 = 192, dy = 16; float dmg = clsBase[cls] * RraDamage(a, g) / 100.0f, rch = (float)RraReach(a, g), spd = 65.0f / RraSwing(g);
        float blk = g == RRA_WRENCH || RraRanged(g) ? 0.0f : (6 - RraBlockRaise(g)) / 5.0f;   /* (the guard's raise time: fists the fastest - user 2026-12-21; the wrench and the ranged weapons cannot block) */
        if (RraRanged(g)) rch = 135.0f * RraRng(g)->side / RRA_SCREEN;   /* (against the flare gun's: arsenal_api.h RraRng) */
        IcText(dc, 432, y0, "Damage", RGB(190, 190, 215), TA_LEFT | TA_TOP);
        if (RraRanged(g)) { int ar = RraRivalArm(g_ars->level), lv = a->dmgLv[g]; float pn = g == RRA_UZI ? RRA_UZI_PELLETS * RRA_UZI_DMG / 100.0f : 1, a0 = pn * RraShotBite(a, g, lv, ar) / 100.0f, a1 = lv < RraDmgMax(g) ? pn * RraShotBite(a, g, lv + 1, ar) / 100.0f : 0;   /* (against this level's armour: how much of a rider's health a shot takes) */
            ShBar(dc, 500, y0 + 3, 118, a0 > 1 ? 1 : a0, a0 < 1 ? (a1 > 1 ? 1 : a1) : 0, RGB(235, 90, 60)); }
        else ShBar(dc, 500, y0 + 3, 118, dmg / 640.0f, a->dmgLv[g] < RRA_MAXLV ? clsBase[cls] * (RraDamage(a, g) + (g ? RRA_DMGSTEP : 25)) / 100.0f / 640.0f : 0, RGB(235, 90, 60));
        IcText(dc, 432, y0 + dy, "Reach", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + dy + 3, 118, rch / 135.0f, 0, RGB(90, 170, 255));
        IcText(dc, 432, y0 + 2 * dy, "Speed", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + 2 * dy + 3, 118, spd, 0, RGB(240, 210, 80));
        IcText(dc, 432, y0 + 3 * dy, "Block", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + 3 * dy + 3, 118, blk, 0, RGB(200, 200, 225));
        if (RraRanged(g)) { float mx = (float)RraShotsAt(g, RRA_MAXLV); IcText(dc, 432, y0 + 4 * dy, RraRng(g)->shots, RGB(190, 190, 215), TA_LEFT | TA_TOP);
            ShBar(dc, 500, y0 + 4 * dy + 3, 118, RraShotsAt(g, a->backLv[g]) / mx, a->backLv[g] < RRA_MAXLV ? RraShotsAt(g, a->backLv[g] + 1) / mx : 0, RGB(120, 200, 255)); }
        else { IcText(dc, 432, y0 + 4 * dy, "Backhand", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, y0 + 4 * dy + 3, 118, a->backLv[g] / 3.0f, a->backLv[g] < RRA_MAXLV ? (a->backLv[g] + 1) / 3.0f : 0, RGB(120, 230, 120)); } }
    else if (g == G_BOOTS) {
        IcText(dc, 432, 222, "Kick hurt", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, 225, 118, (1 + a->bootDmg) / 4.0f, a->bootDmg < RRA_MAXLV ? (2 + a->bootDmg) / 4.0f : 0, RGB(235, 90, 60));
        IcText(dc, 432, 242, "Kick shove", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, 245, 118, (1 + a->bootPush) / 4.0f, a->bootPush < RRA_MAXLV ? (2 + a->bootPush) / 4.0f : 0, RGB(90, 170, 255));
        IcText(dc, 432, 262, "Kick speed", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, 265, 118, (1 + RraBootFast(a)) / 4.0f, RraBootFast(a) < RRA_MAXLV ? (2 + RraBootFast(a)) / 4.0f : 0, RGB(120, 220, 120)); }
    else if (g == G_WING) { SelectObject(dc, fMid); _snprintf(t, sizeof t, "You have %d of %d (level %d allows %d)", a->wingmen, 3, g_ars->level + 1, RraWingMax(g_ars->level)); t[sizeof t - 1] = 0; ShGang(dc, a, fBig, fMid, fSm); SelectObject(dc, fMid); IcText(dc, 432, 226, t, RGB(150, 200, 255), TA_LEFT | TA_TOP); }
    else if (g == G_VEST) { IcText(dc, 432, 236, "Protection", RGB(190, 190, 215), TA_LEFT | TA_TOP); ShBar(dc, 500, 239, 118, RraVestPct(a->vest) / 50.0f, a->vest < RRA_VEST_MAX ? RraVestPct(a->vest + 1) / 50.0f : 0, RGB(90, 170, 255)); }
    else if (ShSupply(g)) { SelectObject(dc, fMid); _snprintf(t, sizeof t, "You have %d of %d", *ShSupplyHave(g), ShSupplyMax(g)); t[sizeof t - 1] = 0; IcText(dc, 432, 250, t, RGB(150, 200, 255), TA_LEFT | TA_TOP);
        if (ShNeedsNitro(g)) { SelectObject(dc, fSm); IcText(dc, 432, 266, "Your bike has no nitro", RGB(255, 120, 100), TA_LEFT | TA_TOP); } }
    na = ShActions(g, at, pr, en);
    for (i = 0; i < na; i++) {   /* the buttons: label left, price right */
        int on = s->sel == SH_A + i; COLORREF c = !en[i] ? RGB(110, 110, 130) : on ? RGB(255, 235, 80) : RGB(235, 235, 240);
        ShButRect(i, na, &r);
        IcBox(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, on ? RGB(70, 58, 16) : RGB(30, 30, 58), on ? RGB(255, 235, 80) : RGB(70, 70, 110), 6);
        SelectObject(dc, fMid); IcText(dc, r.left + 8, r.top + (r.bottom - r.top - 15) / 2, at[i], c, TA_LEFT | TA_TOP); IcText(dc, r.right - 8, r.top + (r.bottom - r.top - 15) / 2, pr[i], c, TA_RIGHT | TA_TOP); }
    if (a->bountyChar) { SelectObject(dc, fSm); IcText(dc, 18, 445, "A bounty is waiting: see your HUD in the next race.", RGB(255, 120, 100), TA_LEFT | TA_TOP); }
    SelectObject(dc, fSm); IcText(dc, 18, 404, ShHelp(s), RGB(225, 225, 240), TA_LEFT | TA_TOP);
    SelectObject(dc, fMid); if (s->msg[0] && now - s->msgT < 3500) IcText(dc, 18, 428, s->msg, RGB(255, 200, 90), TA_LEFT | TA_TOP);
    SelectObject(dc, fSm); IcText(dc, 18, 462, ShIsAction(s->sel) ? "Up/Down: choose   Enter: buy / do it   Left or Esc: back to the goods" : "Arrows: choose (Left / Right past the edge: the next counter)   Enter: buy or upgrade   Esc: leave", RGB(150, 150, 175), TA_LEFT | TA_TOP);
    SelectObject(dc, old); DeleteObject(title); DeleteObject(fTab); DeleteObject(fBig); DeleteObject(fSm); DeleteObject(fMid); GdiFlush();
    for (i = 0; i < ng; i++) { int gg = ShAt(s->tab, i), big = (ShWeapon(gg) && gg > 0) || ShShK(gg) >= 0; const WpImg *p = gg < 0 ? NULL : ShPicture(gg); ShTileRectT(s->tab, i, &r); if (gg < 0) continue;   /* the thumbnails */
        if (p && ShShort(&r)) { ShBlit(tmp, p, r.left + 4, r.top + 4, 40, r.bottom - r.top - 8, 0.0f); continue; }
        if (p) ShBlit(tmp, p, r.left + 10, r.top + 20, 108, 59, big && gg != 4 && p->h > p->w * 1.4f ? 1.2f : 0.0f);   /* (a tall weapon laid across the tile) */
        else { HDC d2; S_GetDC(&tmp->itf, &d2); SetBkMode(d2, TRANSPARENT); IcText(d2, (r.left + r.right) / 2, r.top + 46, "(knuckles)", RGB(150, 150, 175), TA_CENTER | TA_TOP); GdiFlush(); } } }

/* where the mouse is: a tab (-10 - t), a tile (k), a button (SH_A + j), Leave (SH_LEAVE), nothing (-1) */
static int ShRowAt(const ShState *s, int x, int y)
{   int i, n, en[SH_NA]; char at[SH_NA][48], pr[SH_NA][16]; RECT r; POINT p; p.x = x; p.y = y;
    for (i = 0; i < SH_TABS; i++) { ShTabRect(i, &r); if (PtInRect(&r, p)) return -10 - i; }
    for (i = 0; i < ShGoodsN(s->tab); i++) { ShTileRectT(s->tab, i, &r); if (PtInRect(&r, p) && ShAt(s->tab, i) >= 0) return i; }
    n = ShActions(s->cur, at, pr, en);
    for (i = 0; i < n; i++) { ShButRect(i, n, &r); if (PtInRect(&r, p)) return SH_A + i; }
    ShLeaveRect(&r); if (PtInRect(&r, p)) return SH_LEAVE;
    return -1; }
static void ShPick(ShState *s, int sel) { if (sel > 0 && sel < SH_A && ShAt(s->tab, sel) < 0) { sel--; while (sel > 0 && (ShAt(s->tab, sel) < 0 || sel % SH_COLS == 2)) sel--; }   /* (an empty place: the weapon before it) */
    s->sel = sel; if (sel >= 0 && sel < SH_A) s->cur = ShAt(s->tab, sel); }
static void ShTab(ShState *s, int t, int k)
{   int dir = (t - s->tab + 2 * SH_TABS) % SH_TABS == SH_TABS - 1 ? -1 : 1, i;   /* (a tab with nothing the player can get is passed over, the way he was going) */
    for (i = 0; i < SH_TABS && !ShGoodsN((t + 2 * SH_TABS) % SH_TABS); i++) t += dir;
    s->tab = (t + 2 * SH_TABS) % SH_TABS; if (k >= ShGoodsN(s->tab)) k = ShGoodsN(s->tab) - 1; ShPick(s, k < 0 ? 0 : k); }   /* (ShTab) */
static int ShPay(ShState *s, int cost)   /* 1 = paid */
{   char t[96], m[24]; cost = ShD(cost);
    if (cost > ShCash()) { ShMoney(m, sizeof m, cost - ShCash()); _snprintf(t, sizeof t, "Not enough cash: you need %s more.", m); t[sizeof t - 1] = 0; ShMsg(s, t); return 0; }
    *g_ars->cash -= cost; g_ars->unsaved = 1; return 1; }
static int ShActivate(ShState *s, int sel)   /* 1 = leave */
{   RrArsenalSave *a = &g_ars->s; int g = s->cur, j = sel - SH_A, n, en[SH_NA]; char at[SH_NA][48], pr[SH_NA][16], t[120];
    if (sel == SH_LEAVE) return 1;
    if (sel < SH_A) { ShPick(s, sel); n = ShActions(g, at, pr, en); for (j = 0; j < n && !en[j]; j++) {} s->sel = SH_A + (j < n ? j : 0); return 0; }   /* (Enter on a tile: its first usable button) */
    n = ShActions(g, at, pr, en);
    if (j < 0 || j >= n) return 0;
    {
    if (!en[j]) { if (ShNeedsNitro(g)) ShMsg(s, "Your bike has no nitro - get a nitro bike at Olley's first.");
        else if (ShLocked(g)) { _snprintf(t, sizeof t, "The shop stocks it from level %d.", ShReq(g) + 1); ShMsg(s, t); }
        else if (!strncmp(pr[j], "Level ", 6)) { _snprintf(t, sizeof t, "That upgrade comes at level %s.", pr[j] + 6); ShMsg(s, t); }
        else if (g == G_WING && j >= 4) ShMsg(s, "Hire them first.");
        else if (ShWeapon(g) && !RraOwns(a, g)) ShMsg(s, "Buy it first."); return 0; }
    if (ShShK(g) >= 0) { int k = ShShK(g); const RrShieldDef *d = &g_rraShields[k];   /* a shield: buy it (carried at once), put it away, or carry it in place of another kind */
        if (!ShShOwn(k)) { if (!ShPay(s, d->price)) return 0; if (!RraOwns(a, RRA_SHIELD)) RraShieldBits(a) = 0; a->owned |= (unsigned short)(1 << RRA_SHIELD); RraShieldBits(a) |= (unsigned char)(1 << k); a->wear[2] = RRA_SHK_MARK; }
        else if (ShShOn(k)) { RraPutAway(a, RRA_SHIELD); g_ars->unsaved = 1; _snprintf(t, sizeof t, "%s unequipped.", d->name); t[sizeof t - 1] = 0; ShMsg(s, t); return 0; }
        a->wear[1] = (unsigned char)k; { int was = a->equipped, old = RraCarried(a, RRA_SHIELD) ? 0 : RraCarry(a, RRA_SHIELD); if (was && was != RRA_SHIELD && RraCarried(a, was)) a->equipped = (unsigned char)was;
            if (old) _snprintf(t, sizeof t, "%s carried.  The %s stays home: two at a time.", d->name, ShName(old)); else _snprintf(t, sizeof t, "%s carried: it comes up when you block.", d->name); }
        g_ars->unsaved = 1; t[sizeof t - 1] = 0; ShMsg(s, t); return 0; }
    if (ShWeapon(g)) {
        int u = j - SH_WPUP;
        if (j == 0) {
            if (g && RraOwns(a, g) && (RraCarried(a, g) || g == RraRangedOn(a))) {   /* Unequip */
                if (RraRanged(g)) RraRangedSlot(a) = RRA_RANGED_NONE; else RraPutAway(a, g);
                g_ars->unsaved = 1; _snprintf(t, sizeof t, RraRanged(g) ? "%s unequipped: no secondary weapon." : "%s unequipped.", ShName(g)); t[sizeof t - 1] = 0; ShMsg(s, t); return 0; }
            if (!RraOwns(a, g)) {
                if (!ShPay(s, g_rraWeapons[g].price)) return 0; a->owned |= (unsigned short)(1 << g); if (g == RRA_SHIELD) { RraShieldBits(a) = 1 << RRA_SHK_SIGN; a->wear[1] = RRA_SHK_SIGN; a->wear[2] = RRA_SHK_MARK; } }
            if (RraRanged(g)) { RraRangedSlot(a) = (unsigned char)g; _snprintf(t, sizeof t, "%s equipped: your secondary weapon.", ShName(g)); } else { int old = RraCarry(a, g); if (old) _snprintf(t, sizeof t, "%s equipped.  The %s stays home: two at a time.", ShName(g), ShName(old)); else _snprintf(t, sizeof t, "You'll ride with the %s.", ShName(g)); }
            g_ars->unsaved = 1; }
        else { unsigned char *lv = u == 0 ? &a->dmgLv[g] : &a->backLv[g]; if (!ShPay(s, u == 1 ? RraShotsPrice(g, *lv) : RraUpgradeCost(g, *lv))) return 0; (*lv)++;   /* (u: 0 damage, 1 backhand) */
            _snprintf(t, sizeof t, u == 0 ? (g ? "The %s hits harder now." : "Now: %s.") : RraRanged(g) ? "%s: more shots a race now." : "Backhands with the %s give you more speed now.", ShName(g)); } }
    else if (g == G_BOOTS && j == 2) { int lv = RraBootFast(a); if (lv >= RRA_MAXLV || g_ars->level < ShBootReq(lv)) return 0; if (!ShPay(s, RRA_BOOT_PRICE(lv))) return 0; a->gearBits = (unsigned char)((a->gearBits & ~3) | (lv + 1)); _snprintf(t, sizeof t, "Quick laces fitted: your kicks come out faster."); }
    else if (g == G_BOOTS) { unsigned char *lv = j == 0 ? &a->bootDmg : &a->bootPush; if (*lv >= RRA_MAXLV || g_ars->level < ShBootReq(*lv)) return 0; if (!ShPay(s, RRA_BOOT_PRICE(*lv))) return 0; (*lv)++; _snprintf(t, sizeof t, j == 0 ? "Steel toes fitted: your kicks hurt more." : "Spring heels fitted: your kicks shove harder."); }
    else if (g == G_VEST) {
        if (a->vest >= RRA_VEST_MAX || g_ars->level < a->vest || !ShPay(s, g_rraVests[a->vest + 1].price)) return 0;
        a->vest++; _snprintf(t, sizeof t, "%s on: hits do %d%% less to you%s.", g_rraVests[a->vest].name, RraVestPct(a->vest), a->vest == RRA_VEST_BLADE ? ", and no blade can end you" : ""); }
    else if (g == G_BARM) { if (RraBikeArm(a) >= RRA_BARM_MAX || g_ars->level < RraBikeArm(a)) return 0; if (!ShPay(s, RraBikeArmPrice(RraBikeArm(a)))) return 0; RraBikeArm(a)++; _snprintf(t, sizeof t, "Bike armour %d/%d fitted: hits do %d%% less to you.", RraBikeArm(a), RRA_BARM_MAX, 8 * RraBikeArm(a)); }
    else if (g == G_PSCAN) { if (!ShPay(s, RRA_SCAN_PRICE)) return 0; a->scanners = 1; _snprintf(t, sizeof t, "Scanner fitted: cops and assassins, every race."); }
    else if (g == G_AUTO) { if (!ShPay(s, RRA_AUTOMED_PRICE)) return 0; a->gearBits |= 0x80; _snprintf(t, sizeof t, "Fitted.  Carry medikits and adrenaline: it does the rest."); }
    else if (g == G_ARMG) { if (!ShPay(s, RRA_ARMGUARD_PRICE)) return 0; a->armGuards = 1; _snprintf(t, sizeof t, "Steel on your forearms: you can parry bare-handed, turn thrown weapons with a block, and a katana is no longer the end."); }
    else if (g == G_BRIBE && !RuleOn(RULE_BRIBE)) { _snprintf(t, sizeof t, "Not for sale: Game Options > Police bribes is off."); }
    else if (ShSupply(g)) { int k = j == 0 ? 1 : 3; if (!ShPay(s, ShSupplyPrice(g) * k)) return 0; *ShSupplyHave(g) = (unsigned char)(*ShSupplyHave(g) + k);
        _snprintf(t, sizeof t, g == G_NOS && !g_ars->bikeNitro ? "Sold - but your bike has no nitro: they wait for one that does." : "Sold!  You have %d now.", *ShSupplyHave(g)); }
    else if (g == G_WING && j == 3) { int f = (RraFormOf(a) + 1) % RRA_FORMS; RraFormSet(a, g_rraForm[f][0], g_rraForm[f][1], g_rraForm[f][2]); g_ars->unsaved = 1; _snprintf(t, sizeof t, "Formation: %s.", g_shForm[f]); }
    else if (g == G_WING && j >= 1) {   /* the gang's upgrades (j 1 weapons, 2 armour) */
        int lv = j == 1 ? RraWingWpn(a) : RraWingArm(a);
        if (!ShPay(s, j == 1 ? RraWingWpnPrice(lv) : RraWingArmPrice(lv))) return 0;
        if (j == 1) a->gearBits = (unsigned char)((a->gearBits & ~(3 << 3)) | ((lv + 1) << 3)); else a->gearBits = (unsigned char)((a->gearBits & ~(3 << 5)) | ((lv + 1) << 5));
        _snprintf(t, sizeof t, j == 1 ? "Your gang is better armed now." : "Your gang is better armoured now."); }
    else if (g == G_WING) { if (a->wingmen >= RraWingMax(g_ars->level)) { _snprintf(t, sizeof t, "No more wingmen at your level."); } else { if (!ShPay(s, RraWingPrice(g_ars->level, a->wingmen))) return 0; a->wingmen++; _snprintf(t, sizeof t, "Hired.  You have %d wingm%s now - they ride with you from the next race.", a->wingmen, a->wingmen == 1 ? "an" : "en"); } }
    else if (ShCharm(g) && j == 0 && RraCharm(a, g - G_CH0)) {   /* a charm owned: on / off, as many as his level */
        int c = g - G_CH0, on = !RraCharmWorn(a, c);
        if (!RraCharmWear(a, c, on, RraCharmMax(g_ars->level))) { int mx = RraCharmMax(g_ars->level); _snprintf(t, sizeof t, "You can wear %d charm%s at level %d.  Take one off first.", mx, mx == 1 ? "" : "s", mx); t[sizeof t - 1] = 0; ShMsg(s, t); return 0; }
        g_ars->unsaved = 1; _snprintf(t, sizeof t, on ? "You wear the %s now." : "You took off the %s.", ShName(g)); }
    else if (g == G_CH0 + RRC_THIEF) { int lv = RraThief(a); if (lv >= RRA_THIEF_MAX || !ShPay(s, RraThiefPrice(lv))) return 0;
        if (!lv) RraCharmBuy(a, RRC_THIEF, RraCharmMax(g_ars->level)); else a->charms = (unsigned char)((a->charms & ~0xc0) | (lv << 6));
        if (lv) _snprintf(t, sizeof t, "Quicker fingers: %d%% of your bare-handed swings at an armed rider take their weapon.", RRA_THIEF_PCT(lv + 1));
        else _snprintf(t, sizeof t, "The %s is yours: now and then a bare-handed swing takes a rider's weapon.", ShName(g)); }
    else { if (!ShPay(s, g_rraCharms[g - G_CH0].price)) return 0; _snprintf(t, sizeof t, RraCharmBuy(a, g - G_CH0, RraCharmMax(g_ars->level)) ? "The %s is yours, and you wear it." : "The %s is yours.  You wear all you can at your level: take one off to wear it.", ShName(g)); }
    t[sizeof t - 1] = 0; ShMsg(s, t); LOG("shop: %s: %s %s (cash %d)", ShName(g), at[j], pr[j], ShCash());
    return 0; } }
static int ShKeyDown(ShState *s, int vk)
{   int n, en[SH_NA], ng = ShGoodsN(s->tab), k; char at[SH_NA][48], pr[SH_NA][16];
    if (ShIsAction(s->sel)) {
        n = ShActions(s->cur, at, pr, en);
        if (vk == VK_ESCAPE || vk == VK_LEFT) { ShPick(s, ShIdx(s->tab, s->cur)); return 0; }
        if (vk == VK_UP) { s->sel = SH_A + (s->sel - SH_A + n - 1) % n; return 0; }
        if (vk == VK_DOWN || vk == VK_TAB) { s->sel = SH_A + (s->sel - SH_A + 1) % n; return 0; }
        if (vk == VK_RETURN || vk == VK_SPACE) return ShActivate(s, s->sel);
        return 0; }
    if (vk == VK_ESCAPE) return 1;
    if (s->sel == SH_LEAVE) {   /* (Leave, above the grid: Down back into it, Enter leaves) */
        if (vk == VK_DOWN || vk == VK_TAB || vk == VK_RIGHT) ShPick(s, 0);
        else if (vk == VK_RETURN || vk == VK_SPACE) return 1;
        return 0; }
    k = s->sel;
    if (vk == VK_LEFT) { if (k % SH_COLS == 0) ShTab(s, s->tab - 1, (k / SH_COLS) * SH_COLS + SH_COLS - 1); else ShPick(s, k - 1); return 0; }
    if (vk == VK_RIGHT) { if (k % SH_COLS == SH_COLS - 1 || k + 1 >= ng || ShAt(s->tab, k + 1) < 0) ShTab(s, s->tab + 1, (k / SH_COLS) * SH_COLS); else ShPick(s, k + 1); return 0; }
    if (vk == VK_UP) { ShPick(s, k >= SH_COLS ? k - SH_COLS : SH_LEAVE); return 0; }
    if (vk == VK_DOWN) { if (k + SH_COLS < ng) { if (ShAt(s->tab, k + SH_COLS) >= 0) ShPick(s, k + SH_COLS); } else if (k / SH_COLS < (ng - 1) / SH_COLS && s->tab != 0) ShPick(s, ng - 1); return 0; }
    if (vk == VK_TAB) { ShTab(s, s->tab + 1, 0); return 0; }
    if (vk == VK_RETURN || vk == VK_SPACE) return ShActivate(s, s->sel);
    return 0; }

/* the game's menus (window.c, the Schmooze page's Yes / No): a mouse message's position (lParam of window h) in frame pixels */
__declspec(dllexport) void __stdcall RR_FramePos(HWND h, LPARAM lp, int *x, int *y) { MSG m; memset(&m, 0, sizeof m); m.hwnd = h; m.lParam = lp; MsgFramePos(&m, x, y); }

/* The Street > Hurt Hardware (arsenal.c rr_StreetShop): 1 = shown; 0 = the screen cannot be shown */
__declspec(dllexport) int __stdcall RR_WeaponShop(void)
{   Surf *tmp, base; MSG m; ShState s; int done = 0, dirty = 1, i; Surf *prevModal = g_modalSurf; DWORD lastDraw = 0;
    if (!g_ars || !g_primary || !(tmp = NewSurf(g_primary->w, g_primary->h, 16))) return 0;
    base = *tmp; base.bits = (BYTE *)malloc((size_t)tmp->pitch * tmp->h); if (!base.bits) { FreeSurf(tmp); return 0; }
    { Surf *keep = g_modalSurf; g_modalSurf = NULL; SdBaseFrame(&base); g_modalSurf = keep; }
    g_modalSurf = tmp; g_shBgOn = tmp; memset(&s, 0, sizeof s);
    for (i = 1; i < RRA_N && (RraOwns(&g_ars->s, ShGd(i)) || ShHidden(ShGd(i))); i++) {}   /* (starts on the first weapon not owned yet, else the carried one) */
    { int g0 = i < RRA_N ? ShGd(i) : g_ars->s.equipped, t0 = ShTabOf(g0); ShTab(&s, t0, ShIdx(t0, g0)); }
    LOG("shop: open (cash %d)", ShCash());
    while (!done) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); done = 1; break; }
            if (m.message == WM_SYSKEYDOWN && m.wParam == VK_RETURN) { VidToggleFullscreen(); dirty = 1; continue; }
            if (m.message == WM_KEYDOWN && m.wParam == VK_F11) { VidToggleFullscreen(); dirty = 1; continue; }
            if (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) { if (ShKeyDown(&s, (int)m.wParam)) done = 1; dirty = 1; continue; }
            if (MSG_LDOWN(m)) { int x, y, r; MsgFramePos(&m, &x, &y); r = ShRowAt(&s, x, y);
                if (r <= -10) ShTab(&s, -10 - r, 0); else if (r >= 0 && r < SH_A && r != s.sel) ShPick(&s, r); else if (r >= 0 && ShActivate(&s, r)) done = 1;
                dirty = 1; continue; }
            if (m.message == WM_MOUSEMOVE) continue;   /* (the mouse only chooses by a click - user 2026-12-31 "stop it from allowing mouse hover to change the menu item selection": on its way to an upgrade button it crossed other tiles, and the panel changed to theirs under it) */
            if (m.message == WM_KEYUP || m.message == WM_SYSKEYUP || m.message == WM_CHAR || m.message == WM_LBUTTONUP || m.message == WM_RBUTTONUP || MSG_RDOWN(m)) continue;
            DispatchMessageA(&m); }
        if (GetTickCount() - lastDraw > 250) dirty = 1;
        if (dirty && !done) { ShDraw(tmp, &base, &s, GetTickCount()); Present(tmp); dirty = 0; lastDraw = GetTickCount();
            {   const char *dd = getenv("RR_DUMP_DIR"), *t = getenv("RR_TEST_SHOP");
                if (t && dd && *t >= '0' && *t < '0' + SH_TABS) { char p[MAX_PATH]; int tb = *t - '0', k = t[1] == ',' ? atoi(t + 2) : 0;   /* (RR_TEST_SHOP=<tab>[,<tile>]) */
                    if (s.tab != tb || (k > 0 && s.cur != ShAt(tb, k))) { ShTab(&s, tb, k); dirty = 1; continue; }
                    _snprintf(p, sizeof p, "%s\\shop.bmp", dd); p[sizeof p - 1] = 0; DumpBmp(tmp, p); done = 1; } } }
        Sleep(15); }
    ModalEatClick();
    g_modalSurf = prevModal; g_shBgOn = NULL; g_lastShown = g_primary; free(base.bits); FreeSurf(tmp);
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
    if (g_primary && !prevModal) Present(g_primary);
    LOG("shop: closed (cash %d)", ShCash()); return 1; }
