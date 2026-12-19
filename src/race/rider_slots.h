/* race\rider_slots.h - more (or fewer) opponents: the rider slots past the original 16 (race\rider_slots.c) */
#ifndef RIDER_SLOTS_H
#define RIDER_SLOTS_H
#define RR_SLOTS_MAX 53
#define RR_COP2KIND (RR_SLOTS_MAX - 1)   /* the second police rider's slot ("kind"): past every race's field - its own kind block, record, rider pool entry */
extern int rr_slots, rr_opponents;
extern int rr_cop2;   /* the second police bike (0 none) - the first is g_copRider */
int RrCopBike(int bike);   /* 1 = either police bike */
int RrCopRec(int rec);     /* 1 = either police bike's rider record (bike +0x2fc) */
int RrFieldN(void);        /* field indexes for RrRiderAt / RrRankAt: the slots, then the second police rider */
int RrCop2Wanted(void);    /* 1 = a second police rider may be out (levels 4 and 5, every course) */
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
int RrSlotBike(int kind, int level);
void RrSlotStart(int i, int high, int *lat, int *road);
const char *RrRiderName(const char *rec);
void RrSlotsBegin(void);
void RrSlotsEnd(void);
#endif
