/* The player's weapons in a Big Game (Hurt Hardware on The Street, Schmooze deals and bounties) - shared by the game (src\race\arsenal.c: the state,
 * saved with the player file; the race rules) and the shim (src\platform\ddraw\shop.inc: the shop screen; weapons.inc: the picture; weather.inc:
 * the Esc pause row; gpuscene.inc: the bounty on the course map).
 *
 * Weapon classes are the game's own: 0 = fists, 1 = club, 2 = chain (tbl_aiThrottleByClass: hit strength 256 / 320 / 384; RidersAlongside: reach
 * 5 / 7 / 8 x 0x1000).  A weapon here is a class with its own strength and reach (percent of the class's, tenths of 0x1000) and a picture for the
 * club's swing sprites (weapons.inc g_wp: 0 = the game's club, 1 = the hammer, 2 = the tire iron). */
#ifndef ARSENAL_API_H
#define ARSENAL_API_H

#define RRA_N       16                      /* weapons in the shop, 0 = the knuckles (always owned) */
/* (user 2026-12-22: the shop shows primary weapons and secondary - ranged - ones, not "weapons" and "exotic": shop.inc g_shWpOrder) */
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
/* the secondary weapons (user 2026-12-24 "price it according to damage and ammo capacity - increase based on damage ... distribute them evenly per the levels"): one a level by damage
   (RraWeaponReq: bearing gun, shurikens, bo-shurikens, taser, flare gun), dollars = 10 x damage + damage x shots a race, to the nearest 50 - the taser counted as 200 %: its stun
   doubles every hit for 10 s */
/* prices rise with the level a weapon is sold from (user 2026-12-31 "price it by level too"): were Wrench 1700, Bo-Shurikens 1550, Flare Gun 4000, Pepper Uzi 1250, Taser 2400; "and adjust the stats by level": damage up where a later level's weapon hit softer than an earlier one's - Bike Chain 110 -> 130, Pepper Uzi 20 -> 26, Pepper Shotgun 170 -> 210 */
static const RrWeaponDef g_rraWeapons[RRA_N] = {
    { "Knuckles",        0, 0, 0, 100, 50, 100, "What your mother gave you.  Free, and you can't lose them." },
    { "Metal Bat",     300, 1, 4, 110, 72, 105, "Aluminium and grip tape.  Heavier than a club, and it rings off a helmet." },   /* (was the Billy Club; user 2026-12-20: "make the billy club just a metal baseball bat") */
    { "Pepper Gun",    750, 1, 0,  42, 130,  60, "An orange air pistol that fires pepper balls.  Quick, long-legged and plenty of shots, but each one only stings - and the better armour of riders from level 4 on all but stops them." },   /* (user 2026-12-22 "ball bearing gun"; damage 35 before: user 2026-12-25 "maybe 20%" more, the price kept; slot 2 was the
                                                                    claw hammer - "remove the claw hammer as a weapon outright": savegame.c clears it in files before version 6) */
    { "Tire Iron",    1600, 1, 2, 125, 80, 100, "Cast steel and a long handle: more reach, more hurt." },
    { "Bike Chain",   1800, 2, 0, 130, 90, 100, "Whips out further than anything in the shop.  Mind your knuckles." },
    { "Taser",        3300, 0, 3,   0, 130, 75, "Stuns a rider beside you for 10 seconds.  The shock does no harm itself, but a stunned rider takes double damage.  No armour or block stops it." },   /* (class 0: the punch pose, arm out - user 2026-12-21 "make the tazer shoot animation the pose where the arm is extended ... bolts half the screen length"; reach 62 -> 130; was the Pool Cue - user 2026-12-20: "remove the pool cue ... in exotic can you put taser"; a hit staggers the rider, arsenal.c) */
    { "Shurikens",    1500, 1, 0,  60, 130,  75, "Thrown out to your left or right, from well out of a rider's reach.  Each one stings.  A whole pouch of them a race, and every throw uses one." },   /* (user 2026-12-22 "add ninja stars to the ranged weapons"; slot 6 was the wooden bat until 2026-12-20: savegame.c clears it in files before version 5) */
    { "Mace",         2600, 1, 5, 145,  82, 120, "A spiked steel head on a long steel shaft.  Hits hard enough to hear it, and it gets round quicker than the wrench." },   /* (user 2026-12-23 "remove the nunchucks and replace with a mace": who owned them owns it) */
    { "Pepper Uzi",   3000, 1, 0,  26, 130,  60, "A little box of a gun, trimmed in warning orange.  Hold the button and it fires until the clip runs out: a hail of pepper balls, each one no more than a sting." },   /* (user 2026-12-26 "can you do a uzi with orange trimmings"; slot 8 was the sledgehammer - "not exactly a good weapon" -, then a steel shield for an hour: savegame.c clears it in files before version 11) */
    { "Stop Sign",    2000, 1, 6,  60, 55,  85, "Torn off its post at the county line, bullet holes and all.  You do not swing it: it comes up when you block, with a wider parry and a block that soaks up nearly everything.  You hit with your other weapon, or your fists." },
    { "Wrench",       1900, 1, 8, 175, 68, 170, "Two feet of chrome-vanadium off a tow truck.  Lands like a truck - but it is slow to swing and you can't block with it." },   /* (user, 2026-12-20: "add a wrench as a weapon please, its slow but does alot of damage and also cant block" - rr_ArsenalGuard) */
    { "Bo-Shurikens", 2200, 1, 0, 110, 115,  75, "The assassins' own throwing spikes.  They hit nearly twice as hard as a shuriken, but you carry fewer and they do not reach as far across." },   /* (user 2026-12-22) */
    { "Flare Gun",    4000, 1, 0, 250, 135, 110, "A burning flare to your left or right, all the way across the road.  One hit and they are off their bike - two for the heaviest armour, on level 5.  Nobody blocks a burning flare." },   /* (user 2026-12-22 "flare gun goes across the full screen, and is the most powerful") */
    { "Katana",       3000, 1, 9, 155,  88,  95, "The assassins' own blade.  Long, quick and razor sharp: the best thing you can swing, and priced like it." },   /* (user 2026-12-26 "can you put in the katana please"; the assassins' picture, WpList 9; slot 13 was the
                                                                    hockey stick until then: savegame.c pays it back in files before version 12) */
    { "Pepper Shotgun", 3750, 1, 0, 210,  45, 120, "A pump action in warning orange, loaded with pepper balls.  Brutal at arm's length, no use across the road.  Plenty of shells, but every one has to be pumped." },   /* (user 2026-12-26 "a bb shotgun ... its range should be alot more limited", "pump action", "non lethal pellet gun ... short range but strong") */
    { "Pepper Rifle", 1950, 1, 0,  75, 135, 110, "A repeater in warning orange.  Reaches right across the road and far ahead, but each pepper ball only bruises.  Plenty of them, and you spin it round your hand to cock it after every shot." },   /* (user 2026-12-26 "make this weapon long range but lower damage ... flip-cocking (lever-action)") */
};
#define RRA_TIREIRON 3   /* gone (user 2026-12-31 "remove the tire iron please"): not for sale, a file that owns it gets its price and upgrades back (savegame.c); the place stays.
        The same day "also swap the mace with the bike chain": the chain is the level 2 weapon at $1,800 now, the mace the level 3 one at $2,600 */
#define RRA_WRENCH 10   /* (9 was the Katana until 2026-12-04 - user: "get rid of the sword please. ... add shield to the list of weapons please a small one"; a save that owned it owns the shield.
        The shield was a scrap of roadworks barrier, then a stop sign - user, 2026-12-04 "can you change the shield to a stop sign please": data\mod\shop\shield.png from
        analysis\shop\stopsign.py) */
#define RRA_SHIELD  9
#define RRA_UZI 8
#define RRA_BEARING 2
#define RRA_BO      11
#define RRA_FLARE   12
#define RRA_KATANA  13
#define RRA_SHOTGUN 14
#define RRA_RIFLE 15
#define RraLongGun(w) ((w) == RRA_SHOTGUN || (w) == RRA_RIFLE)   /* worked with one hand after every shot, seen on his back, non-lethal: no blood (user 2026-12-26) */
#define RRA_UZI_PELLETS 2     /* rounds that leave with every shot */
#define RRA_UZI_DMG 80        /* percent of its bite (RraShotBite) that lands (user 2026-12-28 "decrease max damage by 20%"): its hits are 2 .. 4 points, so the cut is made on the hit, the rest of a point kept (arsenal.c ShotHit) */
#define RRA_UZI_CLIP 40 /* (2 s of fire, whole clips in 320 + 80 an upgrade; 20, one second of it, until the reload took 3.5 s: 2026-12-28) */      /* rounds a magazine: run out, it drops from the grip, the arm goes down, a new one goes in out of sight (user 2026-12-26 "the ammo clip can be ejected once it runs out ... then the weapon is put down to reload (which the player cant see)") */
#define RRA_UZI_IN 130         /* race ticks after the last shot: the new magazine is home (seen going up into the grip the RRA_UZI_UP before) */
#define RRA_UZI_UP 45
/* (user 2026-12-28 "the player ejects the clip arm out then brings arm back in"): the arm swings straight out to the side, the empty magazine drops at RRA_UZI_EJ, at RRA_UZI_ARMIN the arm comes in -
   the gun low against him, the new magazine up into it */
#define RRA_UZI_EJ 24
#define RRA_UZI_ARMIN 58
#define RraUziEmpty(left, reload) ((reload) >= 0 ? (reload) >= RRA_UZI_EJ && (reload) < RRA_UZI_IN : (left) <= 0)   /* the pictures without a magazine: rounds left, ticks into the reload */
#define RraPellet(w) (RraLongGun(w) || (w) == RRA_UZI)   /* fires BBs: a smack on the leathers, no blood */
#define RRA_MACE    7
#define RRA_TASER   5
#define RRA_STARS   6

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
static int RraBlockRaise(int w) { static const unsigned char r[RRA_N] = { 1, 3, 1, 4, 2, 1, 3, 4, 1, 3, 5, 1, 1, 2, 1, 1 }; return w >= 0 && w < RRA_N ? r[w] : 3; }   /* (fists, bat, -, tire iron, chain,
                                                                    taser, -, mace, -, stop sign, wrench) */
#define RRA_RIPOSTE_TICKS   120             /* (2 s: 60 ticks a second - it was written for 30) */
#define RRA_RIPOSTE_PCT     200
#define RRA_PARRY_SHIELD    5
#define RRA_BLOCK_PCT       40              /* percent of a hit's strength that still lands through a block */
#define RRA_BLOCK_SHIELD    15
#define RRA_BLOCK_KICK_PCT  50              /* percent of a kick's shove that still lands through a block (25 at first; user 2026-12-31 "when blocking a kick the shove should be halved outright") */
#define RRA_BLOCK_KICK_SHIELD 10
/* (the guard break - so many blows blocked and the guard gave way - is gone, user 2026-12-21 "while the block animation is going you cant block again. forget the guard
   break idea"): after a block, for RRA_BLOCK_LOCK ticks - the block's reaction, hdrider.inc HrBlockFrame (320 ms) - no block or guard parry, the next blow lands whole
   (a kick blocked stays blocked through its shove); the opponents' block the same */
#define RRA_BLOCK_LOCK      10              /* race ticks (30 a second) */
/* (user 2026-12-24: "the parry effect should stagger the enemy and push them in the opposite direction of the rider who parried"): 40 / 60 before - at 60 ticks a second only 0.7 / 1 s */
#define RRA_STAGGER_TICKS   78              /* 1.3 s */
#define RRA_STAGGER_SHIELD  108
#define RRA_PUSH_TICKS      34              /* the parried rider is driven sideways, away from the parrier, for this long: hard at first, dying away */
#define RRA_PUSH_PCT        80              /* ... at first this much of his full lean's sideways speed */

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
    unsigned char vest;                     /* body armour worn: 0 none, 1..RRA_VEST_MAX = g_rraVests' (2026-12-26; in files before version 9: 1 leather, 2 the armoured vest, 3 now) */
    unsigned char adrenaline;               /* adrenaline shots (the adrenaline key in a race) */
    unsigned char scanners;                 /* the scanner (police and assassins): 1 = owned, a once-off purchase (user 2026-12-20; older saves' stock of up to 5 reads as owned) */
    unsigned char gearBits;                 /* (was the insurance plan, removed 2026-12-20: bits 0-1 always 0 now) bit 2 = the old assassin scanner owned (merged into scanners when loaded), bits 3-4 = wingmen's weapon level, bits 5-6 = wingmen's armour level (0..3) - see RraGear* */
    unsigned char charms;                   /* bit c = charm c owned (and working) */
    unsigned char ammoCharms;               /* bit c - RRC_BULLET = the ammo charm c owned (was the Jail Free Card's count, gone 2026-12-22: always 0 in the files from before the charms) */
    unsigned char wear[RRA_N];              /* (not used since 2026-12-26: the weapons' wear; 0) */
    unsigned char pad2[3];                  /* (pad2[0]: the store's discount - shop.inc ShD) */
    unsigned char armGuards;                /* 1 = arm guards worn (user, 2026-12-20): an assassin's katana is no longer lethal (arsenal.c rr_ArsenalStrength); bare-handed parries need them (2026-12-21) - was pad2[3], 0 in older files */
    /* (file version 4, 2026-12-20: the gameplay rules - race\rules.c) */
    signed char rep[8];                     /* the player's reputation with character c + 1, -100 (hates) .. +100; Schmooze's Who's Who shows it */
    unsigned char bribes;                   /* police bribes (Hurt Hardware): a bust turned into 2 minutes the police leave the player alone */
    unsigned char koBy;                     /* knockout bounty: who asks (1..8, 0 = none) - knock off koN riders next race, never koBy */
    unsigned char koN;
    unsigned char wingmen;                  /* gang wingmen hired at Hurt Hardware (user 2026-12-20): bought once, with the player for the whole game (was koPad: older files read 0) */
    int koReward;                           /* dollars */
    unsigned char repairKits, pad4[3];      /* (file version 8) bike repair kits carried; pad4[0..1] = the charms worn (RraCharmWorn: bit c, bit 15 = chosen; 0 in older files) */
} RrArsenalSave;
/* wingmen: gang members riding in the player's colours, never ahead of him, never against him, defending him when he is attacked - how many a level allows (1,1,2,2,3 for
   levels 1-5) and what the next one costs (doubling: 2,500, 5,000, 10,000) */
static __inline int RraWingMax(int lvl) { static const int m[5] = { 1, 1, 2, 2, 3 }; return m[lvl < 0 ? 0 : lvl > 4 ? 4 : lvl]; }
static __inline int RraWingPrice(int lvl, int have) { (void)lvl; return 2500 << (have < 0 ? 0 : have > 2 ? 2 : have); }   /* ($2,500 / $5,000 / $10,000 at any level: user 2026-12-22 "make it cost at
                                                                     most $10,000 for the 3rd one"; was (2500 + 1500 a level) times the count: 2,500 / 11,000 / 25,500 as levels came) */
/* a police bribe: 20 % of the level's first prize ($1,000 a level: menu_pages.c PrizeOf, a first win) - $200 .. $1,000 for levels 1..5 (user 2026-12-22 "police bribes seem a bit too
   expensive ... scale up per level ... maybe 20% of the win"; was 1,200 at any level).  lvl 0..4 */
static __inline int RraBribePrice(int lvl) { return 1000 * ((lvl < 0 ? 0 : lvl > 4 ? 4 : lvl) + 1) * 20 / 100; }
#define RRA_BRIBE_MAX   3
#define RRA_BRIBE_TICKS 3600                /* race ticks (30 a second): 2 minutes with no police after a bribe */

/* (no wear, no durability: a weapon never breaks - but a pickpocketed one, RRA_STOLEN_MIN - user 2026-12-26 "Remove durability completely".  It wore down and broke from 2026-12-05 on; what a rider steals goes back at the race's end:
   arsenal.c StolenBack) */

/* supplies, gear and charms */
#define RRA_MEDIKIT_PRICE 200
#define RRA_MEDIKIT_MAX   5
#define RRA_REPAIR_PRICE  600               /* a repair kit (user 2026-12-23 "add repair kit"): one use in a race mends RRA_REPAIR_PCT % of the bike's damage meter */
#define RRA_REPAIR_MAX    3
#define RRA_REPAIR_PCT    50
#define RRA_NITRO_PRICE   250
#define RRA_NITRO_MAX     9
#define RRA_NITRO_SHOTS   3                 /* nitro charges in a pack (a nitro bike has 10 of its own per race: bike models 6..9) */
#define RRA_ADREN_PRICE   300
#define RRA_ADREN_MAX     3
#define RRA_ADREN_TICKS   300               /* race ticks (30 a second) an adrenaline shot lasts: hits dealt +50 %, taken -50 % */
#define RRA_SCAN_PRICE    1200              /* once-off: the police and the assassins on one scanner (user 2026-12-22 "combine the police scanner and the assassin scanner into one"; they were 600 and 1,800) */
#define RRA_SCAN_MAX      1
#define RRA_VEST_PRICE    900              /* damage taken -25 % */
#define RRA_ARMGUARD_PRICE 1500            /* arm guards: an assassin's katana blow is an ordinary hit, not a kill (user, 2026-12-20) */
#define RRA_BOOT_PRICE(lv) (150 * ((lv) + 1))   /* each boots upgrade */
#define RRA_BACK_PRICE(lv) (120 * ((lv) + 1))   /* each backhand boost level */
#define RraShotsPrice(w, lv) ((w) == RRA_UZI ? 5000 * ((lv) + 1) : RRA_BACK_PRICE(lv))   /* ... or a ranged weapon's shots; the Uzi's dear: 5000, 10000, 15000 (user 2026-12-28) */
#define RRA_BACK_SPEED    350               /* speed (rider +0xec) a backhand hit adds per backhand level */

/* the auto medikit (user 2026-12-23 "do a auto meditkit under gear which also adminsters adrenaline"): gearBits bit 7, a once-off purchase; in a race, his health at RRA_AUTOMED_PCT % or
   less, it uses a medikit and an adrenaline shot of the ones he carries */
#define RRA_AUTOMED_PRICE 2000
#define RRA_AUTOMED_PCT   35
static __inline int RraAutoMed(const RrArsenalSave *s) { return s->gearBits >> 7 & 1; }
/* the boots' third upgrade, quick laces (user 2026-12-31 "add faster boot kick as an upgrade"): gearBits bits 0-1 = its level 0..RRA_MAXLV; a kick's animation RRA_BOOT_FAST_PCT percent
   LONGER for every level not bought, so that he kicks less often, and as it always was with all three (user: "reduce how often the player kick by default and full upgrade will restore
   it back to the original delay"; arsenal.c rr_ArsenalSwingHold).  (The bits were the insurance plan's until 2026-12-20 and zero since.) */
#define RRA_BOOT_FAST_PCT 15
static __inline int RraBootFast(const RrArsenalSave *s) { return s->gearBits & 3; }
/* the assassin scanner and the wingmen's upgrades live in gearBits (user 2026-12-20) */
/* body armour (user 2026-12-26 "make 5 armour upgrade levels ... each armour upgrade should be locked behind the level"; leather and the armoured vest only before): one after the other, armour n
   from level n.  pct = percent less from every hit.  From RRA_VEST_BLADE on a blade is just a hit.  The rivals wear the armour of the race's level: RraRivalArm */
#define RRA_VEST_MAX   5
#define RRA_VEST_BLADE 3
typedef struct RrVest { const char *name, *key; int price, pct; const char *blurb; } RrVest;
static const RrVest g_rraVests[RRA_VEST_MAX + 1] = {
    { "Body Armour", "leather_armour", 0, 0, "Nothing but a T-shirt between you and the road.  Start with leather; every level opens a better set." },
    { "Leather Armour", "leather_armour", 500, 15, "Heavy riding leathers: hits do 15% less." },
    { "Padded Leathers", "padded_leathers", 900, 22, "Racing leathers with hard pads at the shoulders, elbows and chest: hits do 22% less." },
    { "Armoured Vest", "armoured_vest", 1400, 30, "Hard plates over the leather: hits do 30% less, and a blade or spike is just another hit - an assassin's katana no longer kills." },
    { "Kevlar Suit", "kevlar_suit", 2400, 38, "Woven ballistic cloth from neck to wrist: hits do 38% less, and blades cannot kill you." },
    { "Riot Armour", "riot_armour", 3800, 45, "Steel plate, collar to belt: hits do 45% less, and blades cannot kill you.  Nothing better is made." } };
static __inline int RraVestPct(int v) { return v < 0 ? 0 : g_rraVests[v > RRA_VEST_MAX ? RRA_VEST_MAX : v].pct; }
/* the rivals' armour, 1..5 at race levels 0..4 (user 2026-12-26 "Enemy riders should wear armour appropiate to their level.  The idea is to upgrade weapons to compensate for it"): percent less
   from the player's and his wingmen's blows and thrown weapons - about what the damage upgrades a level opens put back (+10 % each, and better weapons) */
static __inline int RraRivalArm(int lvl) { return (lvl < 0 ? 0 : lvl > 4 ? 4 : lvl) + 1; }
static __inline int RraRivalPct(int arm) { static const unsigned char k[6] = { 0, 5, 12, 20, 30, 40 }; return k[arm < 0 ? 0 : arm > 5 ? 5 : arm]; }
/* a secondary weapon's bite by the armour it meets, percent of the rider's full health, + 10 % of it a damage upgrade (user 2026-12-26 "the bb gun on level 1 should take maybe 3 shots at most and
   scale that up depending on the armour level ... only be good until maybe level 3 at most", "rebalance the secondary weapons to follow suite with the BB gun.  The flare gun is a 1-shot weapon ...
   available at the end of the game roughly but maybe at level 5 it takes two shots per rider.  Tazer - armour doesnt help with this but it doesnt hurt players").  Shots against armour 1..5:
   ball bearings 3 5 8 17 25, shurikens 2 3 4 4 5 (more when he blocks some), bo-shurikens 1 2 2 3 4, a flare 1 1 1 1 1 (100 = off his bike at once; user 2026-12-30 "the flare gun is meant to be a one shot hit": the fifth armour took two before), the taser stuns and does no harm; the BB shotgun 1 1 2 2 3 close up (RraShotFall: less farther off), the BB rifle 2 3 4 5 6 (undamaged riders, no block) at any distance */
/* the damage upgrades a weapon takes: the bearing gun one only, and it is worth one level of armour (user 2026-12-26 "it can have its damage upgraded but only for 1 level worth"); the taser none; the Uzi four (user
   2026-12-26 "the uzi can be upgraded to level 4 damage wise"): the fourth opens at the last race level (RraUpgradeReq) */
static __inline int RraDmgMax(int w) { return w == 2 ? 1 : w == 5 ? 0 : w == 8 ? 4 : RRA_MAXLV; }
static int RraShotPct(int w, int arm)
{   static const unsigned char k[7][6] = { { 40, 34, 21, 13, 6, 4 }, { 70, 55, 35, 30, 26, 22 }, { 100, 100, 60, 52, 35, 26 }, { 100, 100, 100, 100, 100, 100 }, { 100, 100, 100, 70, 52, 36 }, { 62, 50, 42, 34, 28, 22 }, { 24, 20, 14, 10, 7, 5 } };
    int i = w == RRA_BEARING ? 0 : w == RRA_STARS ? 1 : w == RRA_BO ? 2 : w == RRA_FLARE ? 3 : w == RRA_SHOTGUN ? 4 : w == RRA_RIFLE ? 5 : w == RRA_UZI ? 6 : -1; return i < 0 ? 0 : k[i][arm < 0 ? 0 : arm > 5 ? 5 : arm]; }
#define RRA_WINGUP_MAX    3
/* bike armour (user 2026-12-20): 0..3 plating levels, kept in pad2[2] (0 in older files): -8 % damage taken a level, and a taser holds the rider a third shorter a level */
#define RRA_BARM_MAX      5   /* (3 at first; user 2026-12-31 "bike armour should be levels 1-5 too please and locked per level": plating n from race level n, still 8 % a level - 40 % with all five) */
#define RraBikeArm(s)     ((s)->pad2[2])
static __inline int RraBikeArmPrice(int lv) { return 700 * (lv + 1); }
/* the store releases its stock by level (user 2026-12-20: "upgrades are locked behind levels ... the store will release items per level, weapons too"): the player's level
   (0..4, shown as 1..5) a weapon is for sale from, and the level an upgrade of tier lv (0..2: the tier it makes is lv + 1) needs */
static __inline int RraWeaponReq(int w) { static const unsigned char r[RRA_N] = { 0, 0, 0, 1, 1, 3, 0, 2, 3, 2, 2, 2, 3, 3, 3, 1 }; return w >= 0 && w < RRA_N ? r[w] : 0; }   /* (ranged, user 2026-12-31: "pepper gun and shurikens available on level 1, pepper rifle on level 2, flare gun level 3, level 4 uzi and shotgun" - were shurikens 2, uzi 2, flare gun 4, shotgun 3) */
static __inline int RraUpgradeReq(int lv) { return lv + 1; }
static __inline int RraWingWpn(const RrArsenalSave *s) { return s->gearBits >> 3 & 3; }
static __inline int RraWingArm(const RrArsenalSave *s) { return s->gearBits >> 5 & 3; }
static __inline int RraWingWpnPrice(int lv) { return 1500 * (lv + 1); }   /* wingmen's weapons: +15 % damage a level */
static __inline int RraWingArmPrice(int lv) { return 1200 * (lv + 1); }   /* wingmen's armour: -12 % damage taken a level */

/* charms: bought once, work from then on */
enum { RRC_NITRO, RRC_BOOST, RRC_LEECH, RRC_TORCH, RRC_GOGGLES, RRC_THIEF, RRC_BULLET, RRC_FEATHER, RRC_TAIL, RRC_N };
/* the Pickpocket's Glove (user 2026-12-21: "remove steal weapon by default if you have just bare fists, can you add a charm that does it please low percent chance to start
   with but can be upgraded to 3 levels to match the existing logic"): bare-handed, the player takes a rival's weapon only with the charm - level 1..3 (owned = charms
   bit RRC_THIEF, the upgrades in charms bits 6-7), RRA_THIEF_PCT(lv) of the blows that could take one (the game's own rule: every rider, 25 %).  Upgrades as the others':
   tier lv (0..1) needs level RraUpgradeReq(lv) + 1 */
#define RRA_THIEF_MAX     3
#define RRA_STOLEN_PCT    200               /* a pickpocketed weapon (user 2027-01-01 "pick pocketed weapons are 100% more powerful but only last a few hits randomly between 10-15"): twice its
                                               damage, and it breaks after RRA_STOLEN_MIN .. MAX hits that land (arsenal.c StolenHit, StolenBreak) */
#define RRA_STOLEN_MIN    10
#define RRA_STOLEN_MAX    15
#define RRA_THIEF_PCT(lv) ((lv) <= 1 ? 8 : (lv) == 2 ? 16 : 25)
static __inline int RraThief(const RrArsenalSave *s) { return s->charms >> RRC_THIEF & 1 ? 1 + (s->charms >> 6 & 3) : 0; }
static __inline int RraThiefPrice(int lv) { return lv <= 0 ? 1900 : lv == 1 ? 2300 : 2900; }   /* buy (lv 0, from level 3), then the upgrades (levels 4 and 5) */
/* level = the level (0..4, shown 1..5) Hurt Hardware sells it from, price with its power: user 2026-12-24 "Charms unlock per level so can you unlock them accordingly based on
   progression and power - also price them accordingly too" */
typedef struct RrCharm { const char *name; int level, price; const char *blurb; } RrCharm;
static const RrCharm g_rraCharms[RRC_N] = {
    { "Spark Plug Charm", 1, 1200, "Every hit you land tops up your nitro meter.  Worthless on a bike without nitro." },
    { "Rabbit's Foot", 0, 800, "A backhand that lands kicks you forward: a burst of speed on top of any backhand upgrade." },
    { "Vampire Fang", 3, 3800, "Each hit you land patches you up a little.  Bleed them, heal yourself." },
    { "Miner's Lamp", 0, 500, "See further in the dark, the fog and the rain: a brighter headlight and the murk pushed back." },
    { "VR Goggles", 1, 1500, "Augmented-reality lenses: the five riders closest to you get a health bar and their gang's symbol floating over their head." },   /* (user 2026-12-20) */
    { "Pickpocket's Glove", 2, 1900, "Light fingers.  Swing bare-handed at an armed rider and now and then their weapon ends up in your hand.  A stolen weapon hits twice as hard, but breaks after 10 to 15 hits.  Upgrade it twice for quicker fingers." },
    /* (user 2026-12-22 "can you make more charms to refill ammo on melee attacks from level 3 on wards": they give back shots of the secondary weapon equipped, never more than it carries) */
    { "Lucky Bullet", 2, 2400, "Every fourth blow you land by hand, boot or weapon puts one shot back in your secondary weapon." },
    { "Magpie Feather", 3, 3200, "Every second backhand that lands steals back a shot for your secondary weapon." },
    { "Lizard's Tail", 4, 5500, "What you lose grows back: your health slowly returns while you ride.  Without it, lost health stays lost until something heals you." },   /* (user 2026-12-23) */
};
#define RRA_BULLET_HITS  4                  /* Lucky Bullet: a shot back every so many blows */
#define RRA_FEATHER_HITS 2                  /* Magpie Feather: every so many backhands */
static __inline int RraCharm(const RrArsenalSave *s, int c) { return c < RRC_BULLET ? s->charms >> c & 1 : s->ammoCharms >> (c - RRC_BULLET) & 1; }
/* as many charms as the player's level are worn at once, 1 .. 5 (user 2026-12-25 "the charm limit should be based on the level so 5 charms for level 5"; three at any level before): the others
   are owned but do nothing.  Worn = pad4[0..1], bit 15 = the player's own choice (a file from before: RraCharmFix wears the dearest he owns).  max = RraCharmMax(level 0..4) */
#define RRA_CHARM_TOP 5
static __inline int RraCharmMax(int lvl) { return lvl < 0 ? 1 : lvl >= RRA_CHARM_TOP ? RRA_CHARM_TOP : lvl + 1; }
static __inline int RraCharmMask(const RrArsenalSave *s) { return s->pad4[0] | s->pad4[1] << 8; }
static __inline void RraCharmMaskSet(RrArsenalSave *s, int m) { m |= 0x8000; s->pad4[0] = (unsigned char)m; s->pad4[1] = (unsigned char)(m >> 8); }
static __inline int RraCharmWorn(const RrArsenalSave *s, int c) { return RraCharm(s, c) && (RraCharmMask(s) >> c & 1); }   /* owned and worn: it works */
static __inline int RraCharmsOn(const RrArsenalSave *s) { int c, n = 0; for (c = 0; c < RRC_N; c++) n += RraCharmWorn(s, c); return n; }
static __inline int RraCharmWear(RrArsenalSave *s, int c, int on, int max)   /* 0 = as many as he may are worn already */
{   if (on && !RraCharmWorn(s, c) && RraCharmsOn(s) >= max) return 0;
    RraCharmMaskSet(s, on ? RraCharmMask(s) | 1 << c : RraCharmMask(s) & ~(1 << c)); return 1; }
static __inline int RraCharmBuy(RrArsenalSave *s, int c, int max)   /* owned from now on, and worn if there is room (1) */
{   if (c < RRC_BULLET) s->charms |= (unsigned char)(1 << c); else s->ammoCharms |= (unsigned char)(1 << (c - RRC_BULLET));
    return RraCharmWear(s, c, 1, max); }
static __inline void RraCharmTrim(RrArsenalSave *s, int max)   /* no more worn than the level allows */
{   int c; for (c = RRC_N - 1; c >= 0 && RraCharmsOn(s) > max; c--) if (RraCharmWorn(s, c)) RraCharmWear(s, c, 0, max); }
static __inline void RraCharmFix(RrArsenalSave *s, int max)   /* a file just loaded */
{   int c, b, own = 0, m = RraCharmMask(s), had = m & 0x8000;
    for (c = 0; c < RRC_N; c++) if (RraCharm(s, c)) own |= 1 << c;
    RraCharmMaskSet(s, had ? m & own : 0);
    if (!had) for (;;) { for (b = -1, c = 0; c < RRC_N; c++) if ((own >> c & 1) && !RraCharmWorn(s, c) && (b < 0 || g_rraCharms[c].price > g_rraCharms[b].price)) b = c; if (b < 0 || !RraCharmWear(s, b, 1, max)) break; }
    RraCharmTrim(s, max); }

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
    unsigned char taserKey, prevWpnKey, nextWpnKey, swingKey;   /* (swingKey: Swing only, user 2026-12-24) */   /* Taser, Previous / Next weapon (Configure Input; user 2026-12-22) */
} RrArsenal;

/* the player's strength (percent of the class) and reach (tenths of 0x1000) with weapon w */
static int RraDamage(const RrArsenalSave *s, int w) { return g_rraWeapons[w].dmg + (w ? RRA_DMGSTEP : 25) * s->dmgLv[w]; }   /* (bare knuckles: +25 % a level - brass knuckles) */
static int RraReach(const RrArsenalSave *s, int w) { (void)s; return g_rraWeapons[w].reach; }   /* (no reach upgrades - user 2026-12-21; reachLv in old saves is ignored) */
static int RraOwns(const RrArsenalSave *s, int w) { return w == 0 || (s->owned >> w & 1); }
/* ranged weapons (user 2026-12-22 "the + key fires the secondary weapon. it is a ranged weapon - limited in supply and you can only equip one ranged weapon at a time"):
   carried beside the main weapon, never `equipped`, fired on their own key, so many shots a race.  One is equipped at a time: RraRangedSlot (the ninja stars' reach
   byte, unused as reach is not upgraded), 255 = none equipped, 0 = nothing chosen yet: the first one owned.  A new ranged weapon: a bit in RRA_RANGED_BITS, its RraRangedShots and its shot in race\arsenal.c RangedTick */
#define RRA_RANGED_BITS (1 << RRA_TASER | 1 << RRA_STARS | 1 << RRA_BEARING | 1 << RRA_BO | 1 << RRA_FLARE | 1 << RRA_SHOTGUN | 1 << RRA_RIFLE | 1 << RRA_UZI)
#define RRA_SCREEN 72                       /* the screen's width at the player's bike, x 0x1000 across */
#define RRA_HAND 6                          /* the stretched hand: so far out from him, x 0x1000 (a shot starts there) */
#define RRA_BESIDE 0x40                     /* beside him: so far ahead or behind at most - as a blow (ai.c RidersAlongside) */
typedef struct RrRangedDef {
    const char *shots;                      /* what the shop calls them */
    int n, step;                            /* so many a race, + step an upgrade (the weapon's backLv, 0..RRA_MAXLV) */
    int side;                               /* how far to the left or right it reaches, x 0x1000 across the road - only riders beside the player, never ahead of him: RRA_BESIDE (user
                                               2026-12-22 "weapons should only work on the left and right they shouldnt aim at things in front of the player").  The flare gun the whole
                                               screen across, the taser half of it (at first a quarter: "flare gun goes across the full screen ... The tazer range is 1/4 of the screen") */
    int speed;                              /* its flight: x 0x1000 across a race tick, straight out to the side (0: it hits at once) */
    int blk;                                /* percent of its damage that lands through a block; -1: an ordinary block's cut, and nothing at all with arm guards */
} RrRangedDef;
static const RrRangedDef *RraRng(int w)
{   static const RrRangedDef r[8] = {
        { "Charges", 2, 1, RRA_SCREEN / 2,      0, 60 },    /* taser (user 2026-12-23: twice the quarter it was) */
        { "Stars",  15, 5, RRA_SCREEN / 2,      5, -1 },    /* ninja stars (user 2026-12-26 "they have a lot more"; 6 before) */
        { "Balls",  12, 4, RRA_SCREEN * 3 / 4,  9, -1 },    /* ball bearing gun */
        { "Spikes",  4, 1, RRA_SCREEN * 3 / 8,  6, -1 },    /* bo-shuriken */
        { "Shells", 12, 3, RRA_SCREEN / 4,      7, 40 },    /* BB shotgun (twice the flare gun's shots, but pumped after each: user 2026-12-26 "a lot more ammo than flare gun but slow reload per shot"; 5 before): a third of the bearing gun's reach (user 2026-12-26 "its range should be alot more limited"); a block stops most of it, not all */
        { "Pellets",16, 4, RRA_SCREEN,         12, -1 },    /* BB rifle ("same with bb rifle has less damage but same reload speed"; 8 before): the longest reach there is, with the flare gun's */
        { "Rounds", 320, 80, RRA_SCREEN / 2,     24, -1 },    /* (400 and 100 until 2026-12-28 "reduce the max ammo for uzi by 20%": 560 at most) BB Uzi: the button held, it fires on (race\arsenal.c); fast enough that one shot lands before the next leaves; 400, 100 more an upgrade, each at a price (RraShotsPrice; user 2026-12-28 "make the uzi shots to 400 ... can be upgraded but its really expensive"; 40 and 20 before) */
        { "Flares",  4, 1, RRA_SCREEN,         10, 50 } };  /* flare gun (4 shots, 7 with every upgrade, and for sale from level 4 at $4,000 again: user 2026-12-31 "make it level 4 but it has alot less ammo than regular guns" - they carry 12 and more; before that 6 shots, 9 with every upgrade: user 2026-12-23 "give more flare charges please by default"; before 3 .. 6: user 2026-12-23 "give the flare gun more charges"; was 1 .. 4) */
    return &r[w == RRA_TASER ? 0 : w == RRA_STARS ? 1 : w == RRA_BEARING ? 2 : w == RRA_BO ? 3 : w == RRA_SHOTGUN ? 4 : w == RRA_RIFLE ? 5 : w == RRA_UZI ? 6 : 7]; }
/* the shotgun's balls spread: percent of the bite that lands d (x 0x1000, across or as far ahead) away - all of it to half its reach to the side, 60 at the end of its reach ahead */
static __inline int RraShotFall(int w, int d) { int n = RraRng(w)->side / 2, f = RraRng(w)->side * 3 / 2; return w != RRA_SHOTGUN || d <= n ? 100 : d >= f ? 60 : 100 - 40 * (d - n) / (f - n); }
#define RRA_RANGED_NONE 255
#define RraRangedSlot(s) ((s)->reachLv[RRA_STARS])
#define RraShotsAt(w, lv) ((RraRng(w)->n + RraRng(w)->step * (lv)) * ((w) == RRA_SHOTGUN && (lv) >= RRA_MAXLV ? 2 : 1))   /* (the shotgun with every shells upgrade: twice as many - user 2026-12-30 "double the ammo on the shotgun on max upgrades") */
#define RraRangedShots(s, w) RraShotsAt(w, (s)->backLv[w])   /* the shots a race */
static __inline int RraRanged(int w) { return w > 0 && w < RRA_N && (RRA_RANGED_BITS >> w & 1); }
static __inline int RraRangedOn(const RrArsenalSave *s)   /* the ranged weapon equipped (0 = none owned) */
{   int w = RraRangedSlot(s); if (w == RRA_RANGED_NONE) return 0; if (RraRanged(w) && RraOwns(s, w)) return w;
    for (w = 1; w < RRA_N; w++) if (RraRanged(w) && RraOwns(s, w)) return w; return 0; }
/* what one of the player's shots takes with his upgrades, percent of the full health of a rider in armour arm */
static int RraShotBite(const RrArsenalSave *s, int w, int lv, int arm) { (void)s; return w == RRA_BEARING ? RraShotPct(w, arm > lv ? arm - lv : 0) : RraShotPct(w, arm) * (100 + (w == RRA_UZI ? RRA_DMGSTEP / 2 : RRA_DMGSTEP) * lv) / 100 * (w == RRA_SHOTGUN && lv >= RraDmgMax(w) ? 2 : 1); }   /* (the shotgun with every damage upgrade: twice the bite - user 2026-12-30 "double the damage of the shotgun on max level"; the Uzi: 5 % a damage level, not 10 - 120 % with all four, was 140: user 2026-12-30 "reduce the damage of the max level uzi") */
/* two primary weapons at hand (user 2026-12-23 "the player should be able to equip two primary weapons and switch between them and the fists"): `equipped` is the one in his hand - 0 the
   fists - and always one of the two.  Kept where the secondary weapons' reach upgrades were (never used; savegame.c clears them in files before version 7) */
#define RraSlot(s, i) ((s)->reachLv[(i) ? RRA_BEARING : RRA_TASER])
static __inline int RraCarried(const RrArsenalSave *s, int w) { return w > 0 && (RraSlot(s, 0) == w || RraSlot(s, 1) == w); }
static __inline int RraCarry(RrArsenalSave *s, int w)   /* w in hand, in a free place - else in that of the one not in his hand, which is returned (0 none) */
{   int i, old = 0; if (w > 0 && !RraCarried(s, w)) { i = !RraSlot(s, 0) ? 0 : !RraSlot(s, 1) ? 1 : RraSlot(s, 1) == s->equipped ? 0 : 1; old = RraSlot(s, i); RraSlot(s, i) = (unsigned char)w; }
    s->equipped = (unsigned char)w; return old; }
static __inline void RraPutAway(RrArsenalSave *s, int w)
{   int i; for (i = 0; i < 2; i++) if (RraSlot(s, i) == w) RraSlot(s, i) = 0; if (s->equipped == w) s->equipped = RraSlot(s, 0) ? RraSlot(s, 0) : RraSlot(s, 1); }
static __inline int RraNextWeapon(const RrArsenalSave *s, int d)   /* the next (d 1) / previous (-1) of fists, first, second that still works */
{   int o[3], i, c = 0; o[0] = 0; o[1] = RraSlot(s, 0); o[2] = RraSlot(s, 1); for (i = 1; i < 3; i++) if (s->equipped && o[i] == s->equipped) c = i;
    for (i = 0; i < 3; i++) { c = (c + d + 3) % 3; if (c == 0 || o[c]) return o[c]; } return 0; }
/* the gang's formation (user 2026-12-23 "allow customisation of the formations"): each wingman k (0..2) has a place of his own, RRA_PLACES of them - the first three ahead of the player
   (they fight anyone in range), the rest behind him (they take on cops, assassins and rivals who start on him).  One byte: 0 = the usual arrowhead, else 1 + p0 + 6 p1 + 36 p2; kept in
   the bo-shuriken's unused reach upgrade (0 in every older file) */
#define RRA_PLACES 6
enum { RRA_PL_AHEAD, RRA_PL_AHEADL, RRA_PL_AHEADR, RRA_PL_BACKL, RRA_PL_BACKR, RRA_PL_BACK };
#define RRA_FORMS 4
#define RraFormByte(s) ((s)->reachLv[RRA_BO])
/* user 2026-12-24 "formations should basically cycle between the options 3 front, 3 back, 1 front 2 back, 2 front 1 back": these four, no places of their own any more - a file from before
   with other places rides in the one with as many ahead */
static const unsigned char g_rraForm[RRA_FORMS][3] = { { RRA_PL_AHEAD, RRA_PL_AHEADL, RRA_PL_AHEADR }, { RRA_PL_BACK, RRA_PL_BACKL, RRA_PL_BACKR }, { RRA_PL_AHEAD, RRA_PL_BACKL, RRA_PL_BACKR }, { RRA_PL_AHEADL, RRA_PL_AHEADR, RRA_PL_BACK } };
static __inline int RraFormOf(const RrArsenalSave *s)   /* which of g_rraForm it is */
{   static const unsigned char byAhead[4] = { 1, 2, 3, 0 }; int v = RraFormByte(s), n; if (v < 1 || v > 216) return 2; v--;
    n = (v % 6 <= RRA_PL_AHEADR) + (v / 6 % 6 <= RRA_PL_AHEADR) + (v / 36 <= RRA_PL_AHEADR); return byAhead[n]; }
static __inline int RraPlace(const RrArsenalSave *s, int k) { return g_rraForm[RraFormOf(s)][k]; }
static __inline void RraFormSet(RrArsenalSave *s, int a, int b, int c) { RraFormByte(s) = (unsigned char)(1 + a + 6 * b + 36 * c); }
/* the taser is no weapon to carry (user 2026-12-22 "the tazer doesnt count as a weapon btw, you cant block with it and you cant equip, it should just be a quick
   fire weapon"): never `equipped`; its own key fires it (race\arsenal.c RangedTick).  whom it reaches: RraRng */
static int RraSwing(int w) { return w >= 0 && w < RRA_N ? g_rraWeapons[w].swing : 100; }
/* bare knuckles with damage upgrades are brass knuckles */
/* the shields (user 2026-12-31 "add 2 more shields, one of them a light weight tazer shield"): the shield weapon (RRA_SHIELD, carried to block and parry only) is one of three
   kinds - each bought on its own, one in use.  All 16 weapon places of the save are taken, so they live in its unused wear bytes: wear[0] bit k = kind k owned, wear[1] = the
   kind in use, wear[2] = RRA_SHK_MARK (a file without it has old wear there: arsenal.c clears it).
   through / kick: percent of a blocked blow / kick that still lands; parry: ticks of the parry window; raise: ticks until it is up; stag: ticks a parried rider staggers;
   zaps: blocked or parried riders it stuns a race (as the taser: 10 s, double damage) */
#define RRA_SHK_N 3
#define RRA_SHK_SIGN 0
#define RRA_SHK_TASER 1
#define RRA_SHK_ARM 2     /* the Cross Shield (user 2026-12-31 "make the forearm shield a shield the shape of a cross", an X of two bars with a circle in the middle: their picture), with the old Steel Shield's values; before it a steel forearm shield; the Steel Shield - a buckler - and a Riot Shield were there for a day: "get rid of teh riot shield and steel shield") */
#define RRA_SHK_MARK 0xA5
/* Schmooze's two open jobs (user 2027-01-02 "bounty related missions to crash x amount ... chaos bounties that just want you to knock everyone off their bike"): k = 0 the crash job (anyone but the
   asker's gang), 1 the chaos job (anyone at all).  Three bytes each in the save's unused wear bytes, after the shields': who asks (1..8, 0 = none), how many riders, the pay / 50 */
#define RRA_JOB_N 2
#define RRA_JOB_MAX 6                       /* (never more riders than that) */
#define RraJob(s, k) (&(s)->wear[3 + (k) * 3])
#define RraShieldBits(s) ((s)->wear[0])
#define RraShieldKind(s) ((s)->wear[1] < RRA_SHK_N ? (s)->wear[1] : 0)
/* size: percent of the Stop Sign's size in his hand - small ones (user 2026-12-31 "need to make a shield suitable for a bike. a large mass would be bad for a bike because of wind
   resistance"): the Taser Shield an open mesh disc, the Forearm Shield a narrow plate */
typedef struct RrShieldDef { const char *name, *key; int price, level, through, kick, parry, raise, stag, zaps, size; const char *blurb; } RrShieldDef;
static const RrShieldDef g_rraShields[RRA_SHK_N] = {
    { "Stop Sign",    "shield",       2000, 2, 15, 10, 5, 3, 0, 0, 100, "Torn off its post, bullet holes and all.  You do not swing it: it comes up when you block, with a wide parry and a block that soaks up most of a blow." },
    { "Taser Shield", "taser_shield", 3200, 3, 30, 25, 4, 1, 0, 4,  70, "A small wired mesh disc the wind goes straight through.  Up in an instant, stops less than steel - and the first four riders a race who hit it are stunned for ten seconds." },
    { "Cross Shield", "cross_shield", 4200, 4,  5,  5, 3, 5, 0, 0,  80, "Two thick steel bars crossed, a round boss where they meet.  Slow to raise, with a short parry - but once it is up almost nothing gets through." } };
static __inline const RrShieldDef *RraShield(const RrArsenalSave *s) { return &g_rraShields[RraShieldKind(s)]; }
static const char *RraName(const RrArsenalSave *s, int w) { static const char *const brass[4] = { "Knuckles", "Brass Knuckles", "Studded Brass", "Spiked Brass" }; return w == 0 ? brass[s->dmgLv[0] < 4 ? s->dmgLv[0] : 3] : w == RRA_SHIELD && RraShieldBits(s) ? RraShield(s)->name : g_rraWeapons[w].name; }

#endif
