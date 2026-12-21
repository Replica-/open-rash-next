/* race\rider_slots.c - more (or fewer) opponents (not part of the original game; user 2026-11-12: Game Options > Opponents, 1..50).
 *
 * The original races 16 rider slots: 0 = the player, 1..14 = the computer riders, 15 = the police (rec_riders: tbl_riders[15] + g_spawnedRider,
 * tbl_rankRiders[15] + g_copRec), and every slot ("kind") has blocks of its own: the kind parameters (rec_riderKindParams, 0x40 bytes), the rider record
 * (0x204 bytes, RiderRecordBind: slots 0..8 g_recordsTable, 9..14 tbl_riderRecords, 15 g_copRecord), a pair of start values (tbl_bikePairs: lateral
 * position, road position) and a bike per level (tbl_thrashBikes).
 *   up to 14 opponents  the original slots, nothing else changes (slots past the count stay empty, as the Big Game leaves the player's character's)
 *   more                rr_slots = opponents + 2: the police take the last slot, the extra riders 15 .. rr_slots - 2.  The rider arrays and the blocks of
 *                       slots 15 and up are this file's (RrRiders / RrRankRiders, RrKindParams, RrRecord); an extra rider borrows a computer
 *                       rider's character (RrSlotChar: specs, sprites, bike, record values) but gets a name of its own (RrRiderName) and a random
 *                       colour scheme of the 15 (RrSlotColour).  The original data is never written then, so 14 opponents is the original exactly.
 * The count comes from the level (Wanted: 14 at level 1 up to 49 at level 5) or the test switch RR_OPPONENTS=<n>. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"

RR_DATA(int, g_riderCount);
RR_DATA(int, tbl_bikePairsLow);  RR_DATA(int, tbl_bikePairsHigh);

#include "rider_slots.h"   /* (RR_SLOTS_MAX: the player, 50 computer riders, the police) */
int rr_slots = 16;                            /* this race's slots (g_riderCount) */
int rr_opponents = 14;                        /* this race's computer riders */
static int g_riders[RR_SLOTS_MAX], g_rank[RR_SLOTS_MAX];
static char g_kind[RR_SLOTS_MAX][0x40];
static char g_rec[RR_SLOTS_MAX][0x204];
static unsigned char g_colour[RR_SLOTS_MAX];

/* the computer riders of a level (0..4) - by level (user, 2026-11-30: "the opposing riders they should increase per level - remove the option from the game to override it. it
   should start by default i think 14, and it should do 49 bikers by the end of it. evenly distribute the bikers per level"): 14, 23, 32, 40, 49 - level 5 fifty bikes with the
   player.  Also the track page's level panel (ui\menu_screen.c LevelModsDraw) */
int rr_LevelRiders(int lv) { static const int perLevel[5] = { 14, 23, 32, 40, 49 }; return perLevel[lv < 0 ? 0 : lv > 4 ? 4 : lv]; }
static int Wanted(void)
{
    char e[8]; int n = -1, i;
    if (GetEnvironmentVariableA("RR_OPPONENTS", e, sizeof e) > 0) { n = 0; for (i = 0; e[i] >= '0' && e[i] <= '9'; i++) n = n * 10 + (e[i] - '0'); }
    else n = rr_LevelRiders(rec_playerRecord.g_playerLevel);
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
    return (RrExtended() && slot >= 15) ? g_colour[slot] : slot;
}
/* ---- gangs (user 2026-12-20: "each person represents a gang, the 50 bikes represent a division of the above players as their leaders"): the eight characters lead
   one gang each (the player's own character leads none); every other rider belongs to one of them, shared out evenly.  A gang's colours are its leader's own colour
   scheme row (the original's: character c = row c), so the riders match their leader's bike and clothes.  Their mood is the leader's: rules.c ---- */
static const char *const g_gangNames[9] = { "", "Villains", "Giants", "Silver Spoons", "Brew Devils", "Rebel Punks", "Wolves MC", "Gypsy Jokers", "Gonzo Canucks" };
/* (named after each leader's personality on the Road Rash wiki: Axle the cruel bad guy raised on action films, Bose Jefferson the gentle giant, Cydney Bass the spoiled rich girl,
   Milwaukee Jon the friendly ex-con daredevil from Milwaukee, Pearl McKurdy the lawless retro-punk, Rhonda Rash the rabid ex-New Yorker "hard as asphalt", Slim Jim the class clown
   "most likely to die young", Teflon Mike the gonzo Canadian wild man) */
const char *rr_GangName(int leader) { return leader >= 1 && leader <= 8 ? g_gangNames[leader] : ""; }
int rr_GangOf(int slot)
{
    int pc = (unsigned char)rec_playerRecord.g_playerCharacter, lead[8], n = 0, c;
    if (slot < 1 || slot >= RR_WINGKIND(0) || slot == rr_slots - 1) return 0;   /* (the police, the wingmen and the assassins ride for no gang) */
    if (slot <= 8) return slot == pc ? 0 : slot;
    for (c = 1; c <= 8; c++) if (c != pc) lead[n++] = c;
    return lead[(slot - 9) % n];
}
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
    if (!RrExtended()) return 0;
    for (s = 15; s < rr_slots - 1; s++) if (rec == g_rec[s]) return g_names[(s - 15) % (int)(sizeof g_names / sizeof g_names[0])];
    return 0;
}

/* race start (RaceSpawnRiders, before any rider is made): this race's count, the extra slots' blocks from their characters' */
void RrSlotsBegin(void)
{
    int s; unsigned r;
    rr_opponents = Wanted();
    rr_slots = rr_opponents > 14 ? rr_opponents + 2 : 16;
    { char b[80]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0;
      wsprintfA(b, "riders: level %d, %d opponents, %d slots", rec_playerRecord.g_playerLevel + 1, rr_opponents, rr_slots); if (dl) dl(b); }
    rr_cop2 = 0;
    memcpy(g_kind[RR_COP2KIND], &(*(char *)&rec_riderKindParams.tbl_riderKindParams) + 15 * 0x40, 0x40);   /* (the second police rider: the police's blocks, its own copies) */
    memcpy(g_rec[RR_COP2KIND], OrigRecord(15), 0x204);
    rr_assBike[0] = rr_assBike[1] = 0; rr_wingBike[0] = rr_wingBike[1] = rr_wingBike[2] = 0;
    RrAssassinSetup(rr_assChar); RrWingSetup();
    if (!RrExtended()) return;
    memset(g_riders, 0, sizeof g_riders); memset(g_rank, 0, sizeof g_rank);
    r = GetTickCount() * 2654435761u;
    for (s = 15; s < rr_slots; s++) {
        int c = RrSlotChar(s);
        memcpy(g_kind[s], &(*(char *)&rec_riderKindParams.tbl_riderKindParams) + c * 0x40, 0x40);
        if (s < rr_slots - 1) { memcpy(g_rec[s], OrigRecord(c), 0x204); r = r * 1103515245u + 12345u; g_colour[s] = (unsigned char)(1 + (r >> 16) % 14); }
    }
}

/* race end (RidersFree): the extra slots' rider pointers go with the riders */
void RrSlotsEnd(void) { memset(g_riders, 0, sizeof g_riders); memset(g_rank, 0, sizeof g_rank); rr_cop2 = 0; rr_assBike[0] = rr_assBike[1] = 0; rr_wingBike[0] = rr_wingBike[1] = rr_wingBike[2] = 0; }
