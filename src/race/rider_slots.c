/* race\rider_slots.c - more (or fewer) opponents (not part of the original game; user 2026-11-12: Game Options > Opponents, 1..50).
 *
 * The original races 16 rider slots: 0 = the player, 1..14 = the computer riders, 15 = the police (rec_riders: tbl_riders[15] + g_spawnedRider,
 * tbl_rankRiders[15] + g_copRec), and every slot ("kind") has blocks of its own: the kind parameters (rec_riderKindParams, 0x40 bytes), the rider record
 * (0x204 bytes, RiderRecordBind: slots 0..8 g_recordsTable, 9..14 tbl_riderRecords, 15 g_copRecord), a pair of start values (tbl_bikePairs: lateral
 * position, road position) and a bike per level (tbl_thrashBikes).
 *   up to 14 opponents  the original slots, nothing else changes (slots past the count stay empty, as the Big Game leaves the player's character's)
 *   more                rr_slots = opponents + 2: the police take the last slot, the extra riders 15 .. rr_slots - 2.  The rider arrays and the blocks of
 *                       slots 15 and up are this file's (RrRiders / RrRankRiders, RrKindParams, RrRecord); an extra rider borrows a computer
 *                       rider's character (RrSlotChar: specs, sprites, bike, record values) but gets a name of its own (RrRiderName) and its
 *                       gang's colours (RrSlotColour).  The original data is never written then, so 14 opponents is the original exactly.
 * The count comes from the level (rr_LevelRiders: 14 at level 1 up to 35 at level 5) or the test switch RR_OPPONENTS=<n>. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"

RR_DATA(int, g_riderCount);
RR_DATA(int, g_configBlock);   /* (the riders' name strings: SlotRawName) */
RR_DATA(int, tbl_bikePairsLow);  RR_DATA(int, tbl_bikePairsHigh);

#include "rider_slots.h"   /* (RR_SLOTS_MAX: the player, 50 computer riders, the police) */
int rr_slots = 16;                            /* this race's slots (g_riderCount) */
int rr_opponents = 14;                        /* this race's computer riders */
static int g_riders[RR_SLOTS_MAX], g_rank[RR_SLOTS_MAX];
static char g_kind[RR_SLOTS_MAX][0x40];
static char g_rec[RR_SLOTS_MAX][0x204];

/* the computer riders of a level (0..4) - user 2026-12-24 "reduce the max level of opponents to 35 and scale that number between levels 2,3,4,5 ... Level 1 should just have the leaders
   only and each level should add a wingman to each gang": the seven gangs that race (the player's own does not), each its leader and one member more a level: 7, 14, 21, 28, 35 (before:
   14, 23, 32, 40, 49).  Also the track page's level panel (ui\menu_screen.c LevelModsDraw) */
#define LEADER_SLOTS 8                       /* the leaders ride in slots 1..8, the player's character's slot empty; the members from slot 9 on */
int rr_LevelRiders(int lv) { lv = lv < 0 ? 0 : lv > 4 ? 4 : lv; return 14 + (21 * lv + 2) / 4; }   /* 14 19 25 30 35 (user 2027-01-01 "put 14 as the minimum please then scale it per level" - the original's 14; it was 7 a level): level 1 each leader and one member, the rest shared out in turn */
static int Wanted(void)
{
    char e[8]; int n = -1, i;
    if (GetEnvironmentVariableA("RR_OPPONENTS", e, sizeof e) > 0) { n = 0; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) n = n * 10 + (e[i] - '0'); }
    else n = LEADER_SLOTS + rr_LevelRiders(rec_playerRecord.g_playerLevel) - 7;   /* (the last slot in use: the leaders' eight, one of them empty, and the members) */
    if (n < 1 || n > RR_SLOTS_MAX - 8) n = 14;   /* (the player, the police and the second police's slot RR_COP2KIND) */
    return n;
}

int RrExtended(void) { return rr_slots > 16; }
int RrCopKind(void) { return rr_slots - 1; }
/* the second police rider (user notes 2026-12-19 City 4565 "the two cops should act independently and do their own thing, they kinda look duplicates of eachother just
   offset", 4782 "the dual cops should definitely be separate, increase the bike slots if you need to"; "in levels 4-5 please increase the cop counts across every course"):
   a police rider of its own - its own slot RR_COP2KIND (kind block and rider record copied from the police's, so its own AI state), its own place and lane, its own
   target (rr_AiSpeedControl), dropped on its own (rider.c Cop2Drop).  The old drawn copy of the one police rider (world3d.inc W3CopPair) is off with it */
RR_DATA(int, g_copRider);
#define I32(p, o) (*(int *)((char *)(p) + (o)))
int rr_cop2;
int rr_assBike[2], rr_assChar = 1;
static char *OrigRecord(int slot);
/* the assassins' blocks: character c's, their own copies (race start, and rules.c once it knows who sends them) */
void RrAssassinSetup(int c)
{   int k; if (c < 1 || c > 8) c = 1; rr_assChar = c;
    for (k = 0; k < 2; k++) { memcpy(g_kind[RR_ASSKIND(k)], &(*(char *)&rec_riderKindParams.tbl_riderKindParams) + c * 0x40, 0x40); memcpy(g_rec[RR_ASSKIND(k)], OrigRecord(c), 0x204); } }
/* the wingmen (user 2026-12-20): the player's own character's blocks, their own copies */
int rr_wingBike[3];
void RrWingSetup(void)
{   int k, c = (unsigned char)rec_playerRecord.g_playerCharacter; if (c < 1 || c > 8) c = 1;
    for (k = 0; k < 3; k++) { memcpy(g_kind[RR_WINGKIND(k)], &(*(char *)&rec_riderKindParams.tbl_riderKindParams) + c * 0x40, 0x40); memcpy(g_rec[RR_WINGKIND(k)], OrigRecord(c), 0x204); } }
int RrWingBike(int b) { return b != 0 && (b == rr_wingBike[0] || b == rr_wingBike[1] || b == rr_wingBike[2]); }
int RrWingRec(int r) { int k; if (!r) return 0; for (k = 0; k < 3; k++) if (rr_wingBike[k] && I32(rr_wingBike[k], 0x2fc) == r) return 1; return 0; }
int RrAssassinBike(int b) { return b != 0 && (b == rr_assBike[0] || b == rr_assBike[1]); }
int RrAssassinRec(int r) { return r != 0 && ((rr_assBike[0] && I32(rr_assBike[0], 0x2fc) == r) || (rr_assBike[1] && I32(rr_assBike[1], 0x2fc) == r)); }
int RrCopBike(int b) { return b != 0 && (b == g_copRider || b == rr_cop2); }
int RrCopRec(int r) { return r != 0 && ((g_copRider != 0 && I32(g_copRider, 0x2fc) == r) || (rr_cop2 != 0 && I32(rr_cop2, 0x2fc) == r)); }
int RrFieldN(void) { return rr_slots + 1; }
int RrCop2Wanted(void)
{   static int sw = -2; char e[8];
    if (sw == -2) { sw = -1; if (GetEnvironmentVariableA("RR_COP2", e, sizeof e) > 0) sw = e[0] == '1'; }   /* (RR_COP2=0 never, =1 every level) */
    if (sw >= 0) return sw;
    { int rr_PoliceLevel(void); return rr_PoliceLevel() >= 3; } }   /* (rules.c: the race's level, or the Course Editor's police level) */
/* the character an extra slot borrows (1..14; the police slots: 15) */
int RrSlotChar(int kind) { if (kind == RR_COP2KIND) return 15; if (kind >= RR_WINGKIND(0) && kind <= RR_WINGKIND(2)) { int c = (unsigned char)rec_playerRecord.g_playerCharacter; return c >= 1 && c <= 8 ? c : 1; } if (kind == RR_ASSKIND(0) || kind == RR_ASSKIND(1)) return rr_assChar; if (!RrExtended() || kind < 15) return kind; if (kind == rr_slots - 1) return 15; return 1 + (kind - 15) % 14; }
int *RrRiders(void) { return RrExtended() ? g_riders : &rec_riders.tbl_riders; }
int *RrRankRiders(void) { return RrExtended() ? g_rank : &rec_riders.tbl_rankRiders; }
/* slot i of the whole field, the police included (the original's index 15 is g_spawnedRider / g_copRec; index rr_slots: the second police rider) */
int RrRiderAt(int i) { if (i == rr_slots) return rr_cop2; if (RrExtended() && i == rr_slots - 1) return rec_riders.g_spawnedRider; return RrRiders()[i]; }
int RrRankAt(int i) { if (i == rr_slots) return rr_cop2 ? I32(rr_cop2, 0x2fc) : 0; if (RrExtended() && i == rr_slots - 1) return rec_riders.g_copRec; return RrRankRiders()[i]; }
char *RrKindParams(int kind) { if (kind >= RR_WINGKIND(0)) return g_kind[kind]; if (!RrExtended() || kind < 15) return &(*(char *)&rec_riderKindParams.tbl_riderKindParams) + kind * 0x40; return g_kind[kind]; }
/* the rider record of a slot (RiderRecordBind) */
static char *OrigRecord(int slot)
{
    if (slot < 9) return (char *)(&(*(unsigned *)&rec_sndPlayerEngine.g_recordsTable) + slot * 0x81);
    if (slot == 15) return &(*(char *)&rec_sndPlayerEngine.g_copRecord);
    return &(*(char *)&rec_sndPlayerEngine.tbl_riderRecords) + slot * 0x204;
}
char *RrRecord(int slot)
{
    if (slot >= RR_WINGKIND(0)) return g_rec[slot];
    if (!RrExtended() || slot < 15) {
        if (slot >= 9 && slot < 15) (&(*(char *)&rec_sndPlayerEngine.tbl_riderRecordsSlot))[slot * 0x204] = (char)(slot + 1);   /* (as the original) */
        return OrigRecord(slot); }
    if (slot == rr_slots - 1) return OrigRecord(15);
    return g_rec[slot];
}
/* the colour scheme row of a slot (rankings.c: the sprite remap row; the original's row is the slot) */
int RrSlotColour(int slot)
{
    int g;
    if (slot == RR_COP2KIND) slot = rr_slots - 1;
    if ((g = rr_GangOf(slot)) != 0) return g;   /* (a gang rides in its leader's colours: bike, jacket, helmet - user 2026-12-20) */
    return slot;   /* (no gang: the player's character's own slot, empty in a race, and the police - raw tiles, not a colour row) */
}
/* the colour rows in use (user 2026-12-21, "it should only be the gangs + the assassin set"): the 8 gangs' (1..8), the assassins' 15 - and the player's, his character's
   row (was his bike's, 0..14: a 9th..16th set of HD Rider pictures, and a gang on his bike's row was drawn in row 0's).  His character's gang never races (rr_GangOf),
   so no rival shares it; his wingmen ride in it with him (rankings.c) */
int RrPlayerColourRow(void) { int c = (unsigned char)rec_playerRecord.g_playerCharacter; return c >= 1 && c <= 8 ? c : 1; }
/* ---- gangs (user 2026-12-20: "each person represents a gang, the 50 bikes represent a division of the above players as their leaders"): the eight characters lead
   one gang each (the player's own character leads none); every other rider belongs to one of them, shared out evenly.  A gang's colours are its leader's own colour
   scheme row (the original's: character c = row c), so the riders match their leader's bike and clothes.  Their mood is the leader's: rules.c ---- */
static const char *const g_gangNames[9] = { "", "Villains", "Giants", "Silver Spoons", "Brew Devils", "Rebel Punks", "Wolves MC", "Gypsy Jokers", "Gonzo Canucks" };
/* (named after each leader's personality on the Road Rash wiki: Axle the cruel bad guy raised on action films, Bose Jefferson the gentle giant, Cydney Bass the spoiled rich girl,
   Milwaukee Jon the friendly ex-con daredevil from Milwaukee, Pearl McKurdy the lawless retro-punk, Rhonda Rash the rabid ex-New Yorker "hard as asphalt", Slim Jim the class clown
   "most likely to die young", Teflon Mike the gonzo Canadian wild man) */
const char *rr_GangName(int leader) { return leader >= 1 && leader <= 8 ? g_gangNames[leader] : ""; }
/* the leader riding in original slot `slot` (1..14), by the name on his record (+0x165: the name index, as ui\hud.c reads it) - the game deals the characters' names out
   to the slots its own way: a race at level 1 had Mike in slot 1, Cydney in 2, Jim in 3 ... (RR_RULESLOG "field:" lines), so slot c is not character c.  0 = no leader */
char * __fastcall rr_CharacterNameOf(unsigned char slot);
static const char *SlotRawName(int slot)
{   const char *rec; if (slot < 1 || slot >= 15) return 0; rec = RrRecord(slot); if (!rec || !g_configBlock) return 0;
    return *(const char **)(g_configBlock + (&(*(int *)&rec_laneBikeIds.tbl_laneBikeIds))[*(char *)(rec + 0x165)] * 4); }
static int SlotLeader(int slot)
{   const char *nm = SlotRawName(slot); int c; if (!nm) return 0;
    for (c = 1; c <= 8; c++) { const char *cn = rr_CharacterNameOf((unsigned char)c); if (cn && !strcmp(nm, cn)) return c; }
    return 0; }
/* the gang of a slot (user 2026-12-22 "make sure the leaders are in the correct gang while riding"): a leader rides in his own gang (the player's own character in none), every
   other rider is shared out among the gangs whose leader is not the player's character */
int rr_GangOf(int slot)
{
    int pc = (unsigned char)rec_playerRecord.g_playerCharacter, lead[8], n = 0, c, L;
    if (slot < 1 || slot >= RR_WINGKIND(0) || slot == rr_slots - 1) return 0;   /* (the police, the wingmen and the assassins ride for no gang) */
    if ((L = SlotLeader(slot)) != 0) return L == pc ? 0 : L;
    for (c = 1; c <= 8; c++) if (c != pc) lead[n++] = c;
    return n ? lead[(slot > LEADER_SLOTS ? slot - LEADER_SLOTS - 1 : slot) % n] : 0;   /* (the members in turn from slot 9: the gangs' sizes one apart at most) */
}
/* the gang members' names (user 2026-12-22 "give gang member names that correspond with the gang theme (Dont rename the leaders)"): each gang's own, by its leader's character
   (the Road Rash wiki, as the gangs' names above) - a member is the k-th of his gang in the field, his name the k-th of its list */
static const char *const g_memberNames[9][12] = { { 0 },
    { "Knuckles", "Viper", "Mad Dog", "Scarface", "Brutus", "Venom", "Cutthroat", "Snake Eyes", "Grim", "Dagger", "Bruiser", "Thorn" },                    /* Villains: Axle's action-film heavies */
    { "Big Ben", "Moose", "Tank", "Goliath", "Boulder", "Hoss", "Titan", "Grizzly", "Mountain", "Bigfoot", "Atlas", "Ox" },                               /* Giants: Bose's gentle big men */
    { "Chad", "Muffy", "Biff", "Trust Fund Trey", "Buffy", "Sterling", "Prescott", "Tiffany", "Chip", "Bitsy", "Thurston", "Courtney" },                  /* Silver Spoons: Cydney's rich kids */
    { "Hops", "Lager Larry", "Stout", "Barley", "Six-Pack", "Keg", "Pilsner Pete", "Foam", "Tap", "Brewski", "Bock", "Growler" },                         /* Brew Devils: Milwaukee Jon's */
    { "Sid", "Mohawk", "Anarchy", "Safety Pin", "Riot", "Sneer", "Spiky", "Chaos", "Gobber", "Rotten", "Static", "Glue" },                                /* Rebel Punks: Pearl's */
    { "Lobo", "Fang", "Howler", "Moon Dog", "Lone Wolf", "Timber", "Snarl", "Lupa", "Grey", "Alpha", "Ripper", "Pack Rat" },                              /* Wolves MC: Rhonda's */
    { "Bozo", "Jester", "Giggles", "Pranks", "Wildcard", "Slapstick", "Banana Pete", "Chuckles", "Ace", "Joker Joe", "Whoopee", "Trixie" },               /* Gypsy Jokers: Slim Jim's clowns */
    { "Moose Jaw", "Mountie", "Poutine", "Hoser", "Lumberjack", "Maple", "Beaver", "Puck", "Yukon", "Loonie", "Toque", "Mukluk" } };                      /* Gonzo Canucks: Teflon Mike's */
static const char *MemberName(int slot)
{   int g = rr_GangOf(slot), k = 0, t;
    if (!g || SlotLeader(slot)) return 0;
    for (t = 1; t < slot; t++) if (rr_GangOf(t) == g && !SlotLeader(t)) k++;
    return g_memberNames[g][k % 12]; }
/* the bike of a slot at the current level (tbl_thrashBikes: 5 levels per character) */
int RrSlotBike(int kind, int level) { return (&(*(unsigned char *)&rec_laneBikeIds.tbl_thrashBikes))[level + RrSlotChar(kind) * 5]; }
/* the start values of a computer rider: lateral position, road position (extra riders: spread over the original lanes and road, half a segment off) */
void RrSlotStart(int i, int high, int *lat, int *road)
{
    const int *t = high ? &tbl_bikePairsHigh : &tbl_bikePairsLow;
    static const int lanes[5] = { 8192, 16384, 20480, 36864, 40960 };
    if (!RrExtended() || i < 15) { *lat = t[2 * i]; *road = t[2 * i + 1]; return; }
    *lat = lanes[(i - 15) % 5]; *road = (60 + ((i - 15) * 7) % 60) * 256 + 128;
}

static const char *const g_names[] = { "Razor", "Mad Max Mona", "Spike", "Vinnie Volts", "Lucky Lou", "Scar", "Big Tex", "Dusty Rhodes", "Nails", "Rattler",
    "Smokey Joe", "Crash Kowalski", "Vixen", "Moe Torque", "Brass Knuckles", "Turbo Tina", "Gravel Gus", "Hammer", "Lady Luck", "Wrench",
    "Two-Stroke Tony", "Slick", "Bonebreaker", "Cherry Bomb", "Diesel", "Road Kill Ray", "Tiny", "Mongoose", "Wild Bill", "Sparks",
    "Ice Queen", "Grease Monkey", "Howlin' Hank", "Rust Bucket", "Lead Foot", "Zapata" };
/* the name of the rider of record `rec` (0 = not an extra rider: the original's name lookup) */
const char *RrRiderName(const char *rec)
{
    int s;
    if (rec == g_rec[RR_ASSKIND(0)] || rec == g_rec[RR_ASSKIND(1)]) return "Assassin";
    if (rec == g_rec[RR_WINGKIND(0)] || rec == g_rec[RR_WINGKIND(1)] || rec == g_rec[RR_WINGKIND(2)]) return "Wingman";
    for (s = 1; s < 15 && s < rr_slots - 1; s++) if (rec == RrRecord(s)) return MemberName(s);   /* (an original slot: a member gets his gang's name, a leader keeps his own) */
    if (!RrExtended()) return 0;
    for (s = 15; s < rr_slots - 1; s++) if (rec == g_rec[s]) { const char *m = MemberName(s); return m ? m : g_names[(s - 15) % (int)(sizeof g_names / sizeof g_names[0])]; }
    return 0;
}

/* race start (RaceSpawnRiders, before any rider is made): this race's count, the extra slots' blocks from their characters' */
void RrSlotsBegin(void)
{
    int s;
    rr_opponents = Wanted();
    rr_slots = rr_opponents > 14 ? rr_opponents + 2 : 16;
    { char b[80]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0;
      wsprintfA(b, "riders: level %d, opponents in slots 1..%d, %d slots", rec_playerRecord.g_playerLevel + 1, rr_opponents, rr_slots); if (dl) dl(b); }
    rr_cop2 = 0;
    memcpy(g_kind[RR_COP2KIND], &(*(char *)&rec_riderKindParams.tbl_riderKindParams) + 15 * 0x40, 0x40);   /* (the second police rider: the police's blocks, its own copies) */
    memcpy(g_rec[RR_COP2KIND], OrigRecord(15), 0x204);
    rr_assBike[0] = rr_assBike[1] = 0; rr_wingBike[0] = rr_wingBike[1] = rr_wingBike[2] = 0;
    RrAssassinSetup(rr_assChar); RrWingSetup();
    if (!RrExtended()) return;
    memset(g_riders, 0, sizeof g_riders); memset(g_rank, 0, sizeof g_rank);
    for (s = 15; s < rr_slots; s++) {
        int c = RrSlotChar(s);
        memcpy(g_kind[s], &(*(char *)&rec_riderKindParams.tbl_riderKindParams) + c * 0x40, 0x40);
        if (s < rr_slots - 1) memcpy(g_rec[s], OrigRecord(c), 0x204);   /* (its colours: its gang's, RrSlotColour) */
    }
}

/* race end (RidersFree): the extra slots' rider pointers go with the riders */
void RrSlotsEnd(void) { memset(g_riders, 0, sizeof g_riders); memset(g_rank, 0, sizeof g_rank); rr_cop2 = 0; rr_assBike[0] = rr_assBike[1] = 0; rr_wingBike[0] = rr_wingBike[1] = rr_wingBike[2] = 0; }
