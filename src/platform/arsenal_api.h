/* The player's weapons in a Big Game (Hurt Hardware on The Street, Schmooze deals and bounties) - shared by the game (src\race\arsenal.c: the state,
 * saved with the player file; the race rules) and the shim (src\platform\ddraw\shop.inc: the shop screen; weapons.inc: the picture; weather.inc:
 * the Esc pause row; gpuscene.inc: the bounty on the course map).
 *
 * Weapon classes are the game's own: 0 = fists, 1 = club, 2 = chain (tbl_aiThrottleByClass: hit strength 256 / 320 / 384; RidersAlongside: reach
 * 5 / 7 / 8 x 0x1000).  A weapon here is a class with its own strength and reach (percent of the class's, tenths of 0x1000) and a picture for the
 * club's swing sprites (weapons.inc g_wp: 0 = the game's club, 1 = the hammer, 2 = the tire iron). */
#ifndef ARSENAL_API_H
#define ARSENAL_API_H

#define RRA_N       11                      /* weapons in the shop, 0 = bare knuckles (always owned); 5.. the second counter (user, 2026-12-04) */
#define RRA_N1      5                       /* the first counter's (WEAPONS: the original five) */
#define RRA_MAXLV   3                       /* upgrade levels per weapon (damage, reach) */
#define RRA_DMGSTEP 10                      /* + percent damage per damage level */
#define RRA_REACHSTEP 5                     /* + tenths of reach per reach level */

typedef struct RrWeaponDef {
    const char *name;
    int price;                              /* dollars (0 = not for sale) */
    int cls;                                /* the game's weapon class */
    int pic;                                /* weapons.inc picture over the club (0 = the game's own) */
    int dmg;                                /* percent of the class's hit strength */
    int reach;                              /* tenths of 0x1000 (the class's: 50 / 70 / 80) */
    int swing;                              /* percent of the class's swing time (100 = the game's; more = slower, less = faster) */
    const char *blurb;
} RrWeaponDef;

/* pic: weapons.inc g_wp - 1 hammer, 2 tire iron (drawn there), 3.. the second counter's (data\mod\shop\<key>.png, the shop's pictures too) */
static const RrWeaponDef g_rraWeapons[RRA_N] = {
    { "Bare Knuckles",   0, 0, 0, 100, 50, 100, "What your mother gave you.  Free, and you can't lose them." },
    { "Metal Bat",     300, 1, 4, 110, 72, 105, "Aluminium and grip tape.  Heavier than a club, and it rings off a helmet." },   /* (was the Billy Club; user 2026-12-20: "make the billy club just a metal baseball bat") */
    { "Claw Hammer",   800, 1, 1, 115, 70, 100, "Drives nails, and points home.  Hits harder than a club, and about one hit in three leaves them reeling." },   /* (the stagger: RRA_HAMMER_STAGGER_PCT) */
    { "Tire Iron",    1600, 1, 2, 125, 80, 100, "Cast steel and a long handle: more reach, more hurt." },
    { "Bike Chain",   2600, 2, 0, 110, 90, 100, "Whips out further than anything in the shop.  Mind your knuckles." },
    { "Taser",        1300, 0, 3,  45, 130, 75, "Fifty thousand volts, fired from an outstretched arm: bolts leap across the road and whoever they hit locks up for a moment - no swinging, no steering.  It barely hurts." },   /* (class 0: the punch pose, arm out - user 2026-12-21 "make the tazer shoot animation the pose where the arm is extended ... bolts half the screen length"; reach 62 -> 130; was the Pool Cue - user 2026-12-20: "remove the pool cue ... in exotic can you put taser"; a hit staggers the rider, arsenal.c) */
    { "(retired)",       0, 1, 0, 100, 70, 100, "" },   /* (the wooden Baseball Bat, removed 2026-12-20: never for sale, never offered, hidden in the shop; a save that owned it loses it - arsenal.c rr_ArsenalSet) */
    { "Nunchucks",    1450, 1, 5,  65, 105, 65, "Two sticks and a long chain: they snap out further than a club and before the other guy blinks - but they only sting." },   /* (reach 62 -> 105, damage 90 -> 65: user, 2026-12-04 "it has high range but low damage") */
    { "Sledgehammer", 2400, 1, 7, 165, 72, 165, "Twelve pounds of steel.  Every hit is a wreck - if you can get it round in time." },
    { "Stop Sign",    2000, 1, 6,  60, 55,  85, "Torn off its post at the county line, bullet holes and all.  It bashes like a door, but it turns any blow: a wider parry, and a block soaks up nearly everything." },
    { "Wrench",       1700, 1, 8, 175, 68, 170, "Two feet of chrome-vanadium off a tow truck.  Lands like a truck - but it is slow to swing and you can't block with it." },   /* (user, 2026-12-20: "add a wrench as a weapon please, its slow but does alot of damage and also cant block" - rr_ArsenalGuard) */
};
#define RRA_WRENCH 10   /* (9 was the Katana until 2026-12-04 - user: "get rid of the sword please. ... add shield to the list of weapons please a small one"; a save that owned it owns the shield.
        The shield was a scrap of roadworks barrier, then a stop sign - user, 2026-12-04 "can you change the shield to a stop sign please": data\mod\shop\shield.png from
        analysis\shop\stopsign.py) */
#define RRA_SHIELD  9
#define RRA_HAMMER  2
#define RRA_HAMMER_STAGGER_PCT 30   /* the claw hammer's special (user, 2026-12-22 "the claw hammer should have a special property to stagger the opponent it hit % wise"): a hit
                                       that lands staggers the rider this often - no swing, no steering, as the taser's but shorter (RRA_HAMMER_STAGGER_T ticks) */
#define RRA_HAMMER_STAGGER_T 30
#define RRA_NUNCHUCKS 7
#define RRA_TASER   5
#define RRA_TASER_CHARGES(lv) (2 + (lv))    /* the taser's charges a race (user 2026-12-21): 2, +1 a battery upgrade (the weapon's backLv, no backhand boost on it), 5 at most */
#define RRA_RETIRED 6                       /* weapon slot 6 is gone (the wooden bat): skipped by the shop, the loot and the saves */

/* block and parry (user, 2026-12-04: "introduce the ability to block and parry. it should be another key button. also when parried it staggers the enemy abit and
   prevents them from attacking more or turning for a short duration and should have a richochet effect with a sound"): the block key held = a rival's hit lands at
   RRA_BLOCK_PCT of its strength (and shove); pressed within RRA_PARRY_TICKS before the hit = a parry: nothing lands, the attacker is thrown off (shoved
   away, slowed) and can neither swing nor steer for RRA_STAGGER_TICKS; sparks fly and steel rings.  The shield: a wider window, a softer block, a longer
   stagger.  While the key is held the player does not swing */
/* (user, 2026-12-20: "change it to parry / block. It becomes a parry if the timing is exact ... otherwise its a block, also block has a block count which
   expires if taken too many hits within a 5 second time frame", "it should also mitigate kicks too"): the parry window cut from 8 ticks to 3 (~100 ms - a race
   tick is 33 ms, the finest there is); (the block count / guard break: dropped 2026-12-21 - RRA_BLOCK_LOCK); a blocked kick's shove cut to RRA_BLOCK_KICK_PCT, a
   kick counted as one blow however many ticks it pushes */
#define RRA_PARRY_TICKS     3               /* race ticks (30 a second) */
/* (user 2026-12-21: "when you attack normally with a weapon at the same time the opponent hits you to execute a parry attack too ... null the damage of the
   attack and open the enemy up for a follow up attack with twice the damage ... the button cant just be held down though for repeat attack it has to be timed
   perfectly. also when you have no weapon you cant parry unless you have arm guards"): an attack (swing / backhand) pressed within RRA_PARRY_TICKS before a
   rival's blow lands parries it like the guard's parry; a press within RRA_ATKPARRY_LOCK ticks of the previous one does not count (no mashing); after any
   parry the player's next hit on that rider within RRA_RIPOSTE_TICKS does RRA_RIPOSTE_PCT damage.  Bare-handed (weapon class 0), no parry of either kind
   without arm guards - the guard key only blocks */
#define RRA_ATKPARRY_LOCK   15
/* (user 2026-12-21: "the weapon parry can only happen if the weapon is extended frame ... tiny ... slower weapons are easier to parry"): an attack-parry needs the player's
   swing at its extended frame (frame 2) within RraAtkParryWin ticks of the blow - by the blow's class: 0 a punch, 1 a club, 2 a chain, 3 a kick */
static int RraAtkParryWin(int cls) { return cls == 3 ? 2 : cls == 1 || cls == 2 ? 1 : 0; }
/* (user 2026-12-21: "all weapons have a block speed, unarmed is the fastest block, larger weapons have a slower block speed"): ticks from the press until the guard is up -
   a blow before that lands whole; the parry is its first RRA_PARRY_TICKS ticks up */
static int RraBlockRaise(int w) { static const unsigned char r[11] = { 1, 3, 3, 4, 2, 1, 3, 2, 5, 3, 5 }; return w >= 0 && w < 11 ? r[w] : 3; }   /* (fists, bat, hammer, tire iron, chain,
                                                                    taser, -, nunchucks, sledgehammer, stop sign, wrench) */
#define RRA_RIPOSTE_TICKS   60
#define RRA_RIPOSTE_PCT     200
#define RRA_PARRY_SHIELD    5
#define RRA_BLOCK_PCT       40              /* percent of a hit's strength that still lands through a block */
#define RRA_BLOCK_SHIELD    15
#define RRA_BLOCK_KICK_PCT  25              /* percent of a kick's shove that still lands through a block */
#define RRA_BLOCK_KICK_SHIELD 10
/* (the guard break - so many blows blocked and the guard gave way - is gone, user 2026-12-21 "while the block animation is going you cant block again. forget the guard
   break idea"): after a block, for RRA_BLOCK_LOCK ticks - the block's reaction, hdrider.inc HrBlockFrame (320 ms) - no block or guard parry, the next blow lands whole
   (a kick blocked stays blocked through its shove); the opponents' block the same */
#define RRA_BLOCK_LOCK      10              /* race ticks (30 a second) */
#define RRA_STAGGER_TICKS   40
#define RRA_STAGGER_SHIELD  60

/* the price of the next upgrade from level lv (0..2) of weapon w */
static int RraUpgradeCost(int w, int lv)
{
    int base = g_rraWeapons[w].price / 4;
    if (base < 100) base = 100;
    return (base * (lv + 1) + 5) / 10 * 10;
}

/* saved after the player file's 0xA0 bytes (savegame.c, file version 3 - versions 1 (five weapons) and 2 (no wear) are converted when loaded);
   all zero = a new rider: bare knuckles, nothing owned, no bounty */
typedef struct RrArsenalSave {
    unsigned short owned;                   /* bit w = weapon w is the player's (bit 0 implied) */
    unsigned char equipped;                 /* the weapon carried into races */
    unsigned char bountyChar;               /* 0 = no bounty; 1..8 = the character to take out in the next race */
    unsigned char dmgLv[RRA_N], reachLv[RRA_N];
    unsigned char backLv[RRA_N];            /* backhand boost level per weapon (0..RRA_MAXLV): a backhand hit gives the player speed */
    unsigned char bountyBy;                 /* the character who pays (1..8) */
    unsigned char medikits;                 /* first-aid kits: one press of the medikit key in a race = full health again */
    int bountyReward, bountyPenalty;        /* dollars */
    unsigned char nitroPacks;               /* nitro packs: RRA_NITRO_SHOTS charges each on top of a nitro bike's own (used after them) */
    unsigned char bootDmg, bootPush;        /* boots: steel toes (kick damage), spring heels (kick push), 0..RRA_MAXLV */
    unsigned char vest;                     /* body armour worn: 0 none, 1 = leather (hits -15 %), 2 = armoured vest (hits -30 %, a blade is not lethal and cuts less) - 2026-12-20; older saves' 1 (the old vest) reads as leather */
    unsigned char adrenaline;               /* adrenaline shots (the adrenaline key in a race) */
    unsigned char scanners;                 /* the police scanner: 1 = owned, a once-off purchase (user 2026-12-20; older saves' stock of up to 5 reads as owned) */
    unsigned char gearBits;                 /* (was the insurance plan, removed 2026-12-20: bits 0-1 always 0 now) bit 2 = assassin scanner owned, bits 3-4 = wingmen's weapon level, bits 5-6 = wingmen's armour level (0..3) - see RraGear* */
    unsigned char charms;                   /* bit c = charm c owned (and working) */
    unsigned char jailCards;                /* Get Out of Jail Free cards: one is handed over at a bust instead of the fine (user, 2026-12-04) */
    unsigned char wear[RRA_N];              /* (file version 3) weapon w's wear, 0 = like new .. RRA_WEAR_BROKEN = broken (carried as bare knuckles) */
    unsigned char pad2[3];                  /* (pad2[0]: the store's discount - shop.inc ShD) */
    unsigned char armGuards;                /* 1 = arm guards worn (user, 2026-12-20): an assassin's katana is no longer lethal (arsenal.c rr_ArsenalStrength); bare-handed parries need them (2026-12-21) - was pad2[3], 0 in older files */
    /* (file version 4, 2026-12-20: the gameplay rules - race\rules.c) */
    signed char rep[8];                     /* the player's reputation with character c + 1, -100 (hates) .. +100; Schmooze's Who's Who shows it */
    unsigned char bribes;                   /* police bribes (Hurt Hardware): a bust turned into 2 minutes the police leave the player alone */
    unsigned char koBy;                     /* knockout bounty: who asks (1..8, 0 = none) - knock off koN riders next race, never koBy */
    unsigned char koN;
    unsigned char wingmen;                  /* gang wingmen hired at Hurt Hardware (user 2026-12-20): bought once, with the player for the whole game (was koPad: older files read 0) */
    int koReward;                           /* dollars */
} RrArsenalSave;
/* wingmen: gang members riding in the player's colours, never ahead of him, never against him, defending him when he is attacked - how many a level allows (1,1,2,2,3 for
   levels 1-5) and what the next one costs (doubling: 2,500, 5,000, 10,000) */
static __inline int RraWingMax(int lvl) { static const int m[5] = { 1, 1, 2, 2, 3 }; return m[lvl < 0 ? 0 : lvl > 4 ? 4 : lvl]; }
static __inline int RraWingPrice(int lvl, int have) { (void)lvl; return 2500 << (have < 0 ? 0 : have > 2 ? 2 : have); }   /* ($2,500 / $5,000 / $10,000 at any level: user 2026-12-22 "make it cost at
                                                                     most $10,000 for the 3rd one"; was (2500 + 1500 a level) times the count: 2,500 / 11,000 / 25,500 as levels came) */
#define RRA_BRIBE_PRICE 1200                /* a police bribe - "they can be quite expensive" (user, 2026-12-20) */
#define RRA_BRIBE_MAX   3
#define RRA_BRIBE_TICKS 3600                /* race ticks (30 a second): 2 minutes with no police after a bribe */

/* wear (user, 2026-12-05: "weapons should deterioate and break. you can repair the weapons in the shop. you cant steal a weapon you already have and
   you can only carry 2 weapons at a time" - at most RRA_MAXOWN weapons owned besides bare knuckles; a stolen one is kept, worn RRA_STOLEN_WEAR..+30) */
#define RRA_WEAR_BROKEN 100
#define RRA_MAXOWN      2
#define RRA_STOLEN_WEAR 40
/* the wear a landed hit (or a blow taken on a block / parry) puts on weapon w */
static int RraWearPerHit(int w) { static const unsigned char k[RRA_N] = { 0, 3, 2, 1, 2, 5, 3, 3, 1, 2, 1 }; return w > 0 && w < RRA_N ? k[w] : 0; }
static int RraCondition(const RrArsenalSave *s, int w) { return w <= 0 || w >= RRA_N ? 100 : s->wear[w] >= RRA_WEAR_BROKEN ? 0 : 100 - s->wear[w]; }
static int RraBroken(const RrArsenalSave *s, int w) { return w > 0 && w < RRA_N && s->wear[w] >= RRA_WEAR_BROKEN; }
/* the shop's repair (back to like new) and sale prices of weapon w */
static int RraRepairCost(const RrArsenalSave *s, int w) { int c = g_rraWeapons[w].price * s->wear[w] * 6 / 1000; c = (c + 5) / 10 * 10; return s->wear[w] && c < 20 ? 20 : c; }
static int RraSellPrice(const RrArsenalSave *s, int w) { return g_rraWeapons[w].price * (RRA_WEAR_BROKEN - (s->wear[w] < RRA_WEAR_BROKEN ? s->wear[w] : RRA_WEAR_BROKEN) + 20) / 360 / 10 * 10; }

/* supplies, gear and charms */
#define RRA_MEDIKIT_PRICE 200
#define RRA_MEDIKIT_MAX   5
#define RRA_NITRO_PRICE   250
#define RRA_NITRO_MAX     9
#define RRA_NITRO_SHOTS   3                 /* nitro charges in a pack (a nitro bike has 10 of its own per race: bike models 6..9) */
#define RRA_ADREN_PRICE   300
#define RRA_ADREN_MAX     3
#define RRA_ADREN_TICKS   300               /* race ticks (30 a second) an adrenaline shot lasts: hits dealt +50 %, taken -50 % */
#define RRA_SCAN_PRICE    600               /* once-off now (was 150 a race) */
#define RRA_SCAN_MAX      1
#define RRA_JAIL_PRICE    500               /* a Get Out of Jail Free card: no fine at a bust */
#define RRA_JAIL_MAX      3
#define RRA_VEST_PRICE    900              /* damage taken -25 % */
#define RRA_ARMGUARD_PRICE 1500            /* arm guards: an assassin's katana blow is an ordinary hit, not a kill (user, 2026-12-20) */
#define RRA_BOOT_PRICE(lv) (150 * ((lv) + 1))   /* each boots upgrade */
#define RRA_BACK_PRICE(lv) (120 * ((lv) + 1))   /* each backhand boost level */
#define RRA_BACK_SPEED    350               /* speed (rider +0xec) a backhand hit adds per backhand level */

/* the assassin scanner and the wingmen's upgrades live in gearBits (user 2026-12-20) */
#define RRA_ASCAN_PRICE   1800              /* once-off: the assassins' bikes on the course map */
#define RRA_LEATHER_PRICE 500               /* body armour: leather (hits -15 %) ... */
#define RRA_ARMOURED_PRICE 1400             /* ... upgraded to the armoured vest (hits -30 %, blades) - the upgrade's price */
#define RRA_WINGUP_MAX    3
/* bike armour (user 2026-12-20): 0..3 plating levels, kept in pad2[2] (0 in older files): -8 % damage taken a level, and a taser holds the rider a third shorter a level */
#define RRA_BARM_MAX      3
#define RraBikeArm(s)     ((s)->pad2[2])
static __inline int RraBikeArmPrice(int lv) { return 700 * (lv + 1); }
/* the store releases its stock by level (user 2026-12-20: "upgrades are locked behind levels ... the store will release items per level, weapons too"): the player's level
   (0..4, shown as 1..5) a weapon is for sale from, and the level an upgrade of tier lv (0..2: the tier it makes is lv + 1) needs */
static __inline int RraWeaponReq(int w) { static const unsigned char r[11] = { 0, 0, 0, 1, 2, 1, 0, 1, 3, 2, 2 }; return w >= 0 && w < 11 ? r[w] : 0; }
static __inline int RraUpgradeReq(int lv) { return lv + 1; }
static __inline int RraAScan(const RrArsenalSave *s) { return s->gearBits >> 2 & 1; }
static __inline int RraWingWpn(const RrArsenalSave *s) { return s->gearBits >> 3 & 3; }
static __inline int RraWingArm(const RrArsenalSave *s) { return s->gearBits >> 5 & 3; }
static __inline int RraWingWpnPrice(int lv) { return 1500 * (lv + 1); }   /* wingmen's weapons: +15 % damage a level */
static __inline int RraWingArmPrice(int lv) { return 1200 * (lv + 1); }   /* wingmen's armour: -12 % damage taken a level */

/* charms: bought once, work from then on */
enum { RRC_NITRO, RRC_BOOST, RRC_LEECH, RRC_TORCH, RRC_GOGGLES, RRC_THIEF, RRC_N };
/* the Pickpocket's Glove (user 2026-12-21: "remove steal weapon by default if you have just bare fists, can you add a charm that does it please low percent chance to start
   with but can be upgraded to 3 levels to match the existing logic"): bare-handed, the player takes a rival's weapon only with the charm - level 1..3 (owned = charms
   bit RRC_THIEF, the upgrades in charms bits 6-7), RRA_THIEF_PCT(lv) of the blows that could take one (the game's own rule: every rider, 25 %).  Upgrades as the others':
   tier lv (0..1) needs level RraUpgradeReq(lv) + 1 */
#define RRA_THIEF_MAX     3
#define RRA_THIEF_PCT(lv) ((lv) <= 1 ? 8 : (lv) == 2 ? 16 : 25)
static __inline int RraThief(const RrArsenalSave *s) { return s->charms >> RRC_THIEF & 1 ? 1 + (s->charms >> 6 & 3) : 0; }
static __inline int RraThiefPrice(int lv) { return lv == 0 ? 800 : 700 * (lv + 1); }   /* buy (lv 0), then 1400, 2100 */
typedef struct RrCharm { const char *name; int price; const char *blurb; } RrCharm;
static const RrCharm g_rraCharms[RRC_N] = {
    { "Spark Plug Charm", 900, "Every hit you land tops up your nitro meter.  Worthless on a bike without nitro." },
    { "Rabbit's Foot", 700, "A backhand that lands kicks you forward: a burst of speed on top of any backhand upgrade." },
    { "Vampire Fang", 1100, "Each hit you land patches you up a little.  Bleed them, heal yourself." },
    { "Miner's Lamp", 600, "See further in the dark, the fog and the rain: a brighter headlight and the murk pushed back." },
    { "VR Goggles", 1500, "Augmented-reality lenses: every rider you can see gets a health bar and his gang's symbol floating over his head." },   /* (user 2026-12-20) */
    { "Pickpocket's Glove", 800, "Light fingers.  Swing bare-handed at an armed rider and now and then his weapon ends up in your hand.  Without it, fists just hit.  Upgrade it twice for quicker fingers." },
};

typedef struct RrArsenal {
    RrArsenalSave s;
    int *cash;                              /* the player's cash (rec_playerRecord.g_playerCash) */
    int bigGame;                            /* 1 = a Big Game is in play: the arsenal decides the player's weapon */
    int unsaved;                            /* the shop set it after a purchase: the game marks its unsaved changes */
    int bikeNitro;                          /* the player's bike has nitro (the packs work only there) */
    int level;                              /* the player's level 0..4 (the wingmen: how many a level allows, what they cost) */
    char medKey;                            /* the medikit key's letter (decided at each race start: a key no control uses) */
    char adrKey;                            /* the adrenaline key's letter */
    char blockKey;                          /* the block / parry key's letter (every race, not only a Big Game) */
    char useKey, nextKey;                   /* Use item / Next item (Configure Input) */
} RrArsenal;

/* the player's strength (percent of the class) and reach (tenths of 0x1000) with weapon w */
static int RraDamage(const RrArsenalSave *s, int w) { return g_rraWeapons[w].dmg + (w ? RRA_DMGSTEP : 25) * s->dmgLv[w]; }   /* (bare knuckles: +25 % a level - brass knuckles) */
static int RraReach(const RrArsenalSave *s, int w) { (void)s; return g_rraWeapons[w].reach; }   /* (no reach upgrades - user 2026-12-21; reachLv in old saves is ignored) */
static int RraOwns(const RrArsenalSave *s, int w) { return w == 0 || (s->owned >> w & 1); }
/* the weapons owned that count towards RRA_MAXOWN: the taser is a utility, owned alongside them (user, 2026-12-22 "the player can own a taser alongside a weapon") */
static int RraOwnedCount(const RrArsenalSave *s) { int w, n = 0; for (w = 1; w < RRA_N; w++) if (w != RRA_TASER) n += s->owned >> w & 1; return n; }
static int RraRoomFor(const RrArsenalSave *s, int w) { return w == RRA_TASER || RraOwnedCount(s) < RRA_MAXOWN; }   /* (may weapon w be added: the taser always) */
static int RraSwing(int w) { return w >= 0 && w < RRA_N ? g_rraWeapons[w].swing : 100; }
/* bare knuckles with damage upgrades are brass knuckles */
static const char *RraName(const RrArsenalSave *s, int w) { static const char *const brass[4] = { "Bare Knuckles", "Brass Knuckles", "Studded Brass", "Spiked Brass" }; return w == 0 ? brass[s->dmgLv[0] < 4 ? s->dmgLv[0] : 3] : g_rraWeapons[w].name; }

#endif
