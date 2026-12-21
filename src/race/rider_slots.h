/* race\rider_slots.h - more (or fewer) opponents: the rider slots past the original 16 (race\rider_slots.c) */
#ifndef RIDER_SLOTS_H
#define RIDER_SLOTS_H
#define RR_SLOTS_MAX 58
#define RR_COP2KIND (RR_SLOTS_MAX - 1)
#define RR_WINGKIND(k) (RR_SLOTS_MAX - 6 + (k))   /* the three wingmen's slots (user 2026-12-20, race\rules.c, rider.c rr_WingSpawn): past the field, before the assassins' */
#define RR_ASSKIND(k) (RR_SLOTS_MAX - 3 + (k))   /* the two assassins' slots (race\rules.c, rider.c rr_AssassinSpawn): past the field and the second police rider's */   /* the second police rider's slot ("kind"): past every race's field - its own kind block, record, rider pool entry */
extern int rr_slots, rr_opponents;
extern int rr_cop2;   /* the second police bike (0 none) - the first is g_copRider */
int RrCopBike(int bike);   /* 1 = either police bike */
int RrCopRec(int rec);     /* 1 = either police bike's rider record (bike +0x2fc) */
int RrFieldN(void);        /* field indexes for RrRiderAt / RrRankAt: the slots, then the second police rider */
int RrCop2Wanted(void);
extern int rr_assBike[2];  /* the assassins' bikes (0 none) - not racers: no slot in the field, never ranked, never finish */
extern int rr_assChar;     /* the character whose record and bike they borrow (1..8) */
int RrAssassinBike(int bike); int RrAssassinRec(int rec); void RrAssassinSetup(int c);    /* 1 = a second police rider may be out (levels 4 and 5, every course) */
extern int rr_wingBike[3]; /* the wingmen's bikes (0 none): the player's gang, hired once in Hurt Hardware - not racers either */
int RrWingBike(int bike); int RrWingRec(int rec); void RrWingSetup(void);
int RrExtended(void);
int RrCopKind(void);
int RrSlotChar(int kind);
int *RrRiders(void);
int *RrRankRiders(void);
int RrRiderAt(int i);
int RrRankAt(int i);
char *RrKindParams(int kind);
char *RrRecord(int slot);
int RrSlotColour(int slot);
int RrPlayerColourRow(void);           /* the player's colour row: his character's (1..8) - its gang never races, so the row is his and his wingmen's alone */
int rr_GangOf(int slot);               /* the gang of a slot: its leader's character 1..8 (0 = police, assassins) - the gang's colour row is the leader's slot number */
const char *rr_GangName(int leader);   /* a gang's name (leader 1..8) */
int RrSlotBike(int kind, int level);
void RrSlotStart(int i, int high, int *lat, int *road);
const char *RrRiderName(const char *rec);
void RrSlotsBegin(void);
void RrSlotsEnd(void);
#endif
