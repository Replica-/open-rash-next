/* Player file (*.RRN) save and load - SavePlayerFile (save) and LoadPlayerFile (load), first hand-converted from the original's .RRS file.
 *
 * The .RRN file (user, 2026-11-15: "save all the settings to the save file please like purchases, progress ... rename the extension for the save
 * files to RRN and do not allow the old saves to be loadable"): everything that is the player's in one block, little endian -
 *   0x00  uint32  magic      "RRN1"
 *   0x04  uint32  version    RRN_VERSION
 *   0x08  uint32  size       sizeof (RrnFile)
 *   0x0c  uint32  checksum   Checksum() over the bytes after it
 *   0x10  uint32  player[8]  the live player block g_playerRecord: character, level, races won, bike, cash, name ... (byte [1] selects the record set)
 *   0x30  uint32  rec[10][3] the player's ten 12-byte records from the table at g_recordsTable (record set * 12 bytes, 0x204 bytes between records)
 *   0xa8  RrArsenalSave      the purchases: weapons and their upgrades, gear, supplies, charms, insurance, the bounty (race\arsenal.c)
 *         RrPlayerCfg        the player's settings: rider colours, Game Options, time of day / weather / fog, the weapon picture (the shim's: RR_PlayerCfg)
 * The save screen's tiles read the first 0x30 bytes (platform\ddraw\savedlg.inc).  An old .RRS file (magic 0xCAFEDEAD) is not loaded.
 * The file name is in g_playerFilePath (set by the menus when a player is chosen/created).
 */
#include "../rr.h"
#include "../data/records.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "../platform/arsenal_api.h"
#include "../platform/playercfg_api.h"

#define RRN_MAGIC     0x314E5252u   /* "RRN1" */
#define RRN_VERSION   12         /* 12: version 11's layout; weapon 13, the hockey stick, is the katana (2026-12-26); 11: version 10's layout; weapon 8, the sledgehammer, is the BB Uzi (2026-12-26); 10: sixteen weapons (the BB shotgun, the BB rifle, 2026-12-26); 9: version 8's layout; five body armours, the armoured vest is 3 (2026-12-26); 8: fourteen weapons (the hockey stick), the repair kits (2026-12-23); 7: version 6's layout; reachLv is the durability upgrades, slot 7 (the nunchucks) is the mace (2026-12-23); 6: thirteen weapons (the bo-shuriken, the flare gun); slot 2 (the claw hammer) is the ball bearing gun (2026-12-22); 5: version 4's layout; weapon slot 6 (the wooden bat, gone since 2026-12-20) is the ninja stars (2026-12-22); 4: the wrench (eleven weapons), reputation, bribes, the knockout bounty (2026-12-20, rrn_from_v3); 3: weapon wear (2026-12-05); 2: ten weapons (2026-12-04, rrn_from_v2); 1: five (rrn_from_v1) - still loaded */
#define REC_COUNT     10
#define REC_STRIDE    0x204      /* bytes between consecutive records of the 10 */
#define REC_SIZE      12

typedef struct RrnFile {
    uint32_t magic;
    uint32_t version;
    uint32_t size;
    uint32_t checksum;
    uint32_t player[8];
    uint32_t rec[REC_COUNT][3];
    RrArsenalSave arsenal;
    RrPlayerCfg cfg;
} RrnFile;
#define RRN_SUMMED(f) ((unsigned char *)(f) + 16)
#define RRN_NSUMMED   ((unsigned)(sizeof (RrnFile) - 16))

/* version 1: the arsenal with the first five weapons (frozen; never written any more) */
typedef struct RrArsenalSaveV1 {
    unsigned char owned, equipped, dmgLv[5], reachLv[5], bountyChar, bountyBy, medikits, nitroPacks;
    int bountyReward, bountyPenalty;
    unsigned char backLv[5], bootDmg, bootPush, vest, adrenaline, scanners, insurance, charms, jailCards, pad2[3];
} RrArsenalSaveV1;
typedef struct RrnFileV1 {
    uint32_t magic, version, size, checksum, player[8], rec[REC_COUNT][3];
    RrArsenalSaveV1 arsenal;
    RrPlayerCfg cfg;
} RrnFileV1;
typedef char rrn_v1_arsenal_is_40_bytes[sizeof (RrArsenalSaveV1) == 40 ? 1 : -1];
static void rrn_from_v1(const RrnFileV1 *o, RrnFile *f)
{
    const RrArsenalSaveV1 *a = &o->arsenal;
    RrArsenalSave *s = &f->arsenal;
    int w;
    memset(f, 0, sizeof *f);
    memcpy(f->player, o->player, sizeof f->player);
    memcpy(f->rec, o->rec, sizeof f->rec);
    f->cfg = o->cfg;
    s->owned = a->owned; s->equipped = a->equipped;
    for (w = 0; w < 5; w++) { s->dmgLv[w] = a->dmgLv[w]; s->reachLv[w] = a->reachLv[w]; s->backLv[w] = a->backLv[w]; }
    s->bountyChar = a->bountyChar; s->bountyBy = a->bountyBy; s->medikits = a->medikits; s->nitroPacks = a->nitroPacks;
    s->bountyReward = a->bountyReward; s->bountyPenalty = a->bountyPenalty;
    s->bootDmg = a->bootDmg; s->bootPush = a->bootPush; s->vest = a->vest; s->adrenaline = a->adrenaline; s->scanners = a->scanners;
    s->gearBits = a->insurance; s->charms = a->charms; s->ammoCharms = 0;
}

/* version 3's arsenal (frozen: ten weapons; 68 bytes) - versions 2 and 3 are read into it, then rrn_arsenal_v3 makes today's (eleven weapons - the wrench,
   2026-12-20 - and the rules' fields, all zero: neutral reputation) */
typedef struct RrArsenalSaveV3 {
    unsigned short owned;
    unsigned char equipped, bountyChar, dmgLv[10], reachLv[10], backLv[10], bountyBy, medikits;
    int bountyReward, bountyPenalty;
    unsigned char nitroPacks, bootDmg, bootPush, vest, adrenaline, scanners, insurance, charms, jailCards, wear[10], pad2[4];
} RrArsenalSaveV3;
typedef char rrn_v3_arsenal_is_68_bytes[sizeof (RrArsenalSaveV3) == 68 && offsetof(RrArsenalSaveV3, wear) == 53 ? 1 : -1];
static void rrn_arsenal_v3(const RrArsenalSaveV3 *a, RrArsenalSave *s)
{
    int w;
    memset(s, 0, sizeof *s);
    s->owned = a->owned; s->equipped = a->equipped; s->bountyChar = a->bountyChar; s->bountyBy = a->bountyBy; s->medikits = a->medikits;
    for (w = 0; w < 10; w++) { s->dmgLv[w] = a->dmgLv[w]; s->reachLv[w] = a->reachLv[w]; s->backLv[w] = a->backLv[w]; s->wear[w] = a->wear[w]; }
    s->bountyReward = a->bountyReward; s->bountyPenalty = a->bountyPenalty;
    s->nitroPacks = a->nitroPacks; s->bootDmg = a->bootDmg; s->bootPush = a->bootPush; s->vest = a->vest; s->adrenaline = a->adrenaline;
    s->scanners = a->scanners; s->gearBits = a->insurance; s->charms = a->charms; s->ammoCharms = 0;
}
/* version 2: the arsenal without the wear (frozen: the first 53 bytes are version 3's, then 7 bytes of zero padding) */
typedef struct RrnFileV2 {
    uint32_t magic, version, size, checksum, player[8], rec[REC_COUNT][3];
    unsigned char arsenal[60];
    RrPlayerCfg cfg;
} RrnFileV2;
static void rrn_from_v2(const RrnFileV2 *o, RrnFile *f)
{
    memset(f, 0, sizeof *f);
    memcpy(f->player, o->player, sizeof f->player);
    memcpy(f->rec, o->rec, sizeof f->rec);
    f->cfg = o->cfg;
    {   RrArsenalSaveV3 a; memset(&a, 0, sizeof a); memcpy(&a, o->arsenal, offsetof(RrArsenalSaveV3, wear)); rrn_arsenal_v3(&a, &f->arsenal); }   /* (wear: all like new) */
}

/* version 3: the arsenal up to pad2 (frozen: 67 bytes, then a byte of padding) - version 4 adds the rules' fields after it (all zero: neutral reputation) */
typedef struct RrnFileV3 {
    uint32_t magic, version, size, checksum, player[8], rec[REC_COUNT][3];
    unsigned char arsenal[68];
    RrPlayerCfg cfg;
} RrnFileV3;
static void rrn_from_v3(const RrnFileV3 *o, RrnFile *f)
{
    memset(f, 0, sizeof *f);
    memcpy(f->player, o->player, sizeof f->player);
    memcpy(f->rec, o->rec, sizeof f->rec);
    f->cfg = o->cfg;
    {   RrArsenalSaveV3 a; memcpy(&a, o->arsenal, sizeof a); rrn_arsenal_v3(&a, &f->arsenal); }
}

/* versions 4 and 5: eleven weapons (frozen) - the four lists a weapon has are two shorter, the rest is today's */
#define V5N 11
typedef struct RrArsenalSaveV5 {
    unsigned short owned;
    unsigned char equipped, bountyChar, dmgLv[V5N], reachLv[V5N], backLv[V5N], bountyBy, medikits;
    int bountyReward, bountyPenalty;
    unsigned char nitroPacks, bootDmg, bootPush, vest, adrenaline, scanners, gearBits, charms, jailCards, wear[V5N], pad2[3], armGuards;
    signed char rep[8];
    unsigned char bribes, koBy, koN, wingmen;
    int koReward;
} RrArsenalSaveV5;
typedef struct RrnFileV5 {
    uint32_t magic, version, size, checksum, player[8], rec[REC_COUNT][3];
    RrArsenalSaveV5 arsenal;
    RrPlayerCfg cfg;
} RrnFileV5;
static void rrn_from_v5(const RrnFileV5 *o, RrnFile *f)
{
    const RrArsenalSaveV5 *a = &o->arsenal;
    RrArsenalSave *s = &f->arsenal;
    int w;
    memset(f, 0, sizeof *f);
    memcpy(f->player, o->player, sizeof f->player);
    memcpy(f->rec, o->rec, sizeof f->rec);
    f->cfg = o->cfg;
    s->owned = a->owned; s->equipped = a->equipped; s->bountyChar = a->bountyChar; s->bountyBy = a->bountyBy; s->medikits = a->medikits;
    for (w = 0; w < V5N; w++) { s->dmgLv[w] = a->dmgLv[w]; s->reachLv[w] = a->reachLv[w]; s->backLv[w] = a->backLv[w]; s->wear[w] = a->wear[w]; }
    s->bountyReward = a->bountyReward; s->bountyPenalty = a->bountyPenalty;
    s->nitroPacks = a->nitroPacks; s->bootDmg = a->bootDmg; s->bootPush = a->bootPush; s->vest = a->vest; s->adrenaline = a->adrenaline;
    s->scanners = a->scanners; s->gearBits = a->gearBits; s->charms = a->charms; s->ammoCharms = 0;
    memcpy(s->pad2, a->pad2, sizeof s->pad2); s->armGuards = a->armGuards; memcpy(s->rep, a->rep, sizeof s->rep);
    s->bribes = a->bribes; s->koBy = a->koBy; s->koN = a->koN; s->wingmen = a->wingmen; s->koReward = a->koReward;
}

/* versions 6 and 7: thirteen weapons (frozen) */
#define V7N 13
typedef struct RrArsenalSaveV7 {
    unsigned short owned;
    unsigned char equipped, bountyChar, dmgLv[V7N], reachLv[V7N], backLv[V7N], bountyBy, medikits;
    int bountyReward, bountyPenalty;
    unsigned char nitroPacks, bootDmg, bootPush, vest, adrenaline, scanners, gearBits, charms, ammoCharms, wear[V7N], pad2[3], armGuards;
    signed char rep[8];
    unsigned char bribes, koBy, koN, wingmen;
    int koReward;
} RrArsenalSaveV7;
typedef struct RrnFileV7 {
    uint32_t magic, version, size, checksum, player[8], rec[REC_COUNT][3];
    RrArsenalSaveV7 arsenal;
    RrPlayerCfg cfg;
} RrnFileV7;
static void rrn_from_v7(const RrnFileV7 *o, RrnFile *f)
{
    const RrArsenalSaveV7 *a = &o->arsenal;
    RrArsenalSave *s = &f->arsenal;
    int w;
    memset(f, 0, sizeof *f);
    memcpy(f->player, o->player, sizeof f->player);
    memcpy(f->rec, o->rec, sizeof f->rec);
    f->cfg = o->cfg;
    s->owned = a->owned; s->equipped = a->equipped; s->bountyChar = a->bountyChar; s->bountyBy = a->bountyBy; s->medikits = a->medikits;
    for (w = 0; w < V7N; w++) { s->dmgLv[w] = a->dmgLv[w]; s->reachLv[w] = a->reachLv[w]; s->backLv[w] = a->backLv[w]; s->wear[w] = a->wear[w]; }
    s->bountyReward = a->bountyReward; s->bountyPenalty = a->bountyPenalty;
    s->nitroPacks = a->nitroPacks; s->bootDmg = a->bootDmg; s->bootPush = a->bootPush; s->vest = a->vest; s->adrenaline = a->adrenaline;
    s->scanners = a->scanners; s->gearBits = a->gearBits; s->charms = a->charms; s->ammoCharms = a->ammoCharms;
    memcpy(s->pad2, a->pad2, sizeof s->pad2); s->armGuards = a->armGuards; memcpy(s->rep, a->rep, sizeof s->rep);
    s->bribes = a->bribes; s->koBy = a->koBy; s->koN = a->koN; s->wingmen = a->wingmen; s->koReward = a->koReward;
}

/* versions 8 and 9: fourteen weapons (frozen) */
#define V9N 14
typedef struct RrArsenalSaveV9 {
    unsigned short owned;
    unsigned char equipped, bountyChar, dmgLv[V9N], reachLv[V9N], backLv[V9N], bountyBy, medikits;
    int bountyReward, bountyPenalty;
    unsigned char nitroPacks, bootDmg, bootPush, vest, adrenaline, scanners, gearBits, charms, ammoCharms, wear[V9N], pad2[3], armGuards;
    signed char rep[8];
    unsigned char bribes, koBy, koN, wingmen;
    int koReward;
    unsigned char repairKits, pad4[3];
} RrArsenalSaveV9;
typedef struct RrnFileV9 {
    uint32_t magic, version, size, checksum, player[8], rec[REC_COUNT][3];
    RrArsenalSaveV9 arsenal;
    RrPlayerCfg cfg;
} RrnFileV9;
typedef char rrn_v9_file_is_376_bytes[sizeof (RrnFileV9) == 376 ? 1 : -1];
static void rrn_from_v9(const RrnFileV9 *o, RrnFile *f)
{
    const RrArsenalSaveV9 *a = &o->arsenal;
    RrArsenalSave *s = &f->arsenal;
    int w;
    memset(f, 0, sizeof *f);
    memcpy(f->player, o->player, sizeof f->player);
    memcpy(f->rec, o->rec, sizeof f->rec);
    f->cfg = o->cfg;
    s->owned = a->owned; s->equipped = a->equipped; s->bountyChar = a->bountyChar; s->bountyBy = a->bountyBy; s->medikits = a->medikits;
    for (w = 0; w < V9N; w++) { s->dmgLv[w] = a->dmgLv[w]; s->reachLv[w] = a->reachLv[w]; s->backLv[w] = a->backLv[w]; s->wear[w] = a->wear[w]; }
    s->bountyReward = a->bountyReward; s->bountyPenalty = a->bountyPenalty;
    s->nitroPacks = a->nitroPacks; s->bootDmg = a->bootDmg; s->bootPush = a->bootPush; s->vest = a->vest; s->adrenaline = a->adrenaline;
    s->scanners = a->scanners; s->gearBits = a->gearBits; s->charms = a->charms; s->ammoCharms = a->ammoCharms;
    memcpy(s->pad2, a->pad2, sizeof s->pad2); s->armGuards = a->armGuards; memcpy(s->rep, a->rep, sizeof s->rep);
    s->bribes = a->bribes; s->koBy = a->koBy; s->koN = a->koN; s->wingmen = a->wingmen; s->koReward = a->koReward;
    s->repairKits = a->repairKits; memcpy(s->pad4, a->pad4, sizeof s->pad4);
}
extern RrArsenal g_arsenal;      /* race\arsenal.c */
void rr_ArsenalReset(void);
void rr_ArsenalSet(const RrArsenalSave *s);

RR_DATA(char,    g_playerFilePath);  /* path of the current player file */
RR_DATA(int, g_gameMode);      /* 2 = Big Game (rr_CharacterStartMoney) */
/* hardcore mode (user 2026-12-20, Game Options > Hardcore mode, Big Game): no manual saving, one autosave only, out of money = game over and the saves are wiped */
int rr_Rule(int r);
int rr_hcDead;
static int Hardcore(void) { return g_gameMode == 2 && rr_Rule(7); }
RR_DATA(char,    g_unsavedChanges);  /* "unsaved changes" flag */
RR_DATA(int,     g_configBlock);  /* pointer to the string/config block */
void rr_HardcoreGameOver(void)
{
    DeleteFileA("saves\\Autosave1.RRN"); DeleteFileA("saves\\Autosave2.RRN");
    if (g_playerFilePath) DeleteFileA(&g_playerFilePath);
    rr_hcDead = 1; g_unsavedChanges = 0;
}

/* original helpers (called by their bare original names; the originals or their replacements are used) */
unsigned int __fastcall Checksum(unsigned char *data, unsigned int count);      /* checksum (already converted) */
#pragma comment(linker, "/alternatename:@Checksum@8=Checksum")
void __cdecl CrtStrerror(int err);                                                 /* remember last error text */
#pragma comment(linker, "/alternatename:_CrtStrerror=CrtStrerror")
void __cdecl MessageBoxShow(LPCSTR title, char *fmt, ...);                            /* message box / log (src\game\messages.c) */
#pragma comment(linker, "/alternatename:_MessageBoxShow=MessageBoxShow")
void __stdcall SkillTablesRegenerate(void);                                                  /* reset player state before a load */
#pragma comment(linker, "/alternatename:_SkillTablesRegenerate@0=SkillTablesRegenerate")
int  __fastcall DirectionMirror(char v);                                               /* maps player byte -> record set */
#pragma comment(linker, "/alternatename:@DirectionMirror@4=DirectionMirror")
void __fastcall MenuEnableBuild(int mode);                                             /* refresh after load */
#pragma comment(linker, "/alternatename:@MenuEnableBuild@4=MenuEnableBuild")

static uint32_t *record_ptr(int set, int i)
{
    return (uint32_t *)(&(*(uint8_t *)&rec_sndPlayerEngine.g_recordsTable) + set * REC_SIZE + i * REC_STRIDE);
}

/* the shim's player settings (platform\ddraw\playercfg.inc): set = 0 read them into c, 1 put c in; 0 = no shim */
static int player_cfg(RrPlayerCfg *c, int set)
{
    HMODULE sh = GetModuleHandleA("rrddraw.dll");
    int (__stdcall *f)(RrPlayerCfg *, int) = sh ? (int (__stdcall *)(RrPlayerCfg *, int))GetProcAddress(sh, "RR_PlayerCfg") : 0;
    return f ? f(c, set) : 0;
}

/* the player's whole state into f */
static void rrn_make(RrnFile *f)
{
    int i, k;
    memset(f, 0, sizeof *f);
    for (i = 0; i < 8; i++)
        f->player[i] = (&(*(uint32_t *)&rec_playerRecord.g_playerRecord))[i];
    for (i = 0; i < REC_COUNT; i++) {
        const uint32_t *src = record_ptr(rec_fadeFactors.g_selectedRecordSet, i);
        for (k = 0; k < 3; k++)
            f->rec[i][k] = src[k];
    }
    f->arsenal = g_arsenal.s;
    if (!player_cfg(&f->cfg, 0)) memset(&f->cfg, 0, sizeof f->cfg);   /* (cfg.size 0: no settings, a load keeps the current ones) */
    f->magic = RRN_MAGIC;
    f->version = RRN_VERSION;
    f->size = sizeof *f;
    f->checksum = Checksum(RRN_SUMMED(f), RRN_NSUMMED);
}

RR_REPLACE_STD(SavePlayerFile, rr_SavePlayerFile, 0);
void __stdcall rr_SavePlayerFile(void)
{
    HANDLE h;
    DWORD written;
    RrnFile f;

    if (rr_hcDead || Hardcore()) return;   /* (hardcore: no manual saving) */
    h = CreateFileA(&g_playerFilePath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    rrn_make(&f);
    if (!WriteFile(h, &f, sizeof f, &written, NULL) || written != sizeof f) {
        CrtStrerror((int)GetLastError());
        MessageBoxShow(NULL, *(char **)(g_configBlock + 0x5bc));
    } else
        g_unsavedChanges = 0;
    CloseHandle(h);
}

RR_REPLACE_STD(LoadPlayerFile, rr_LoadPlayerFile, 0);
void __stdcall rr_LoadPlayerFile(void)
{
    HANDLE h;
    DWORD got = 0;
    int i, k;
    RrnFile f;
    union { RrnFile v2; RrnFileV1 v1; RrnFileV2 old2; RrnFileV3 old3; RrnFileV5 old5; RrnFileV7 old7; RrnFileV9 old9; } raw;
    int v1 = 0, v2 = 0, v3 = 0, v5 = 0, v7 = 0, v9 = 0;

    rr_hcDead = 0;   /* (a player loaded: saving is allowed again) */
    h = CreateFileA(&g_playerFilePath, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;

    memset(&raw, 0, sizeof raw);
    if (!ReadFile(h, &raw, sizeof raw, &got, NULL)) {
        CrtStrerror((int)GetLastError());
        MessageBoxShow(NULL, *(char **)(g_configBlock + 0x5c0));
    } else if (got < 16 || raw.v2.magic != RRN_MAGIC
               || !((v1 = raw.v2.version == 1 && got == sizeof raw.v1 && raw.v2.size == sizeof raw.v1)
                    || (v2 = raw.v2.version == 2 && got == sizeof raw.old2 && raw.v2.size == sizeof raw.old2)
                    || (v3 = raw.v2.version == 3 && got == sizeof raw.old3 && raw.v2.size == sizeof raw.old3)
                    || (v5 = (raw.v2.version == 4 || raw.v2.version == 5) && got == sizeof raw.old5 && raw.v2.size == sizeof raw.old5)
                    || (v7 = (raw.v2.version == 6 || raw.v2.version == 7) && got == sizeof raw.old7 && raw.v2.size == sizeof raw.old7)
                    || (v9 = (raw.v2.version == 8 || raw.v2.version == 9) && got == sizeof raw.old9 && raw.v2.size == sizeof raw.old9)
                    || ((raw.v2.version == RRN_VERSION || raw.v2.version == 11 || raw.v2.version == 10) && got == sizeof raw.v2 && raw.v2.size == sizeof raw.v2))) {   /* (an old .RRS file too) */
        MessageBoxShow(NULL, *(char **)(g_configBlock + 0x5c4));
    } else if (Checksum((unsigned char *)&raw + 16, raw.v2.size - 16) != raw.v2.checksum) {
        MessageBoxShow(NULL, *(char **)(g_configBlock + 0x5c8));
    } else {
        if (v1) rrn_from_v1(&raw.v1, &f); else if (v2) rrn_from_v2(&raw.old2, &f); else if (v3) rrn_from_v3(&raw.old3, &f); else if (v5) rrn_from_v5(&raw.old5, &f); else if (v7) rrn_from_v7(&raw.old7, &f); else if (v9) rrn_from_v9(&raw.old9, &f); else f = raw.v2;
        if (raw.v2.version < 11) { f.arsenal.owned &= (unsigned short)~(1 << RRA_UZI); if (f.arsenal.equipped == RRA_UZI) f.arsenal.equipped = 0;   /* (an old file's sledgehammer is not the Uzi) */
            f.arsenal.dmgLv[RRA_UZI] = f.arsenal.reachLv[RRA_UZI] = f.arsenal.backLv[RRA_UZI] = f.arsenal.wear[RRA_UZI] = 0;
            for (i = 0; i < 2; i++) if (RraSlot(&f.arsenal, i) == RRA_UZI) RraSlot(&f.arsenal, i) = 0; }
        for (i = RRA_BEARING; i <= RRA_STARS; i += RRA_STARS - RRA_BEARING) if (raw.v2.version < (i == RRA_STARS ? 5u : 6u)) {   /* (an old file's wooden bat is not the ninja stars, its claw hammer not the bearing gun) */
            f.arsenal.owned &= (unsigned short)~(1 << i); if (f.arsenal.equipped == i) f.arsenal.equipped = 0;
            if (i != RRA_STARS && f.arsenal.reachLv[RRA_STARS] == i) f.arsenal.reachLv[RRA_STARS] = 0;
            f.arsenal.dmgLv[i] = f.arsenal.reachLv[i] = f.arsenal.backLv[i] = f.arsenal.wear[i] = 0; }
#define RRA_HOCKEY RRA_KATANA   /* (its number) */
#define RRA_HOCKEY_PRICE 1400
        int back = 0;   /* (the hockey stick is gone, user 2026-12-26: its price and its upgrades' back) */
        if (raw.v2.version < 12 && RraOwns(&f.arsenal, RRA_HOCKEY)) { back = RRA_HOCKEY_PRICE; f.arsenal.owned &= (unsigned short)~(1 << RRA_HOCKEY); if (f.arsenal.equipped == RRA_HOCKEY) f.arsenal.equipped = 0;
            for (i = 0; i < 2; i++) if (RraSlot(&f.arsenal, i) == RRA_HOCKEY) RraSlot(&f.arsenal, i) = 0;
            for (i = 0; i < f.arsenal.dmgLv[RRA_HOCKEY] && i < RRA_MAXLV; i++) back += RraUpgradeCost(RRA_HOCKEY, i) * RRA_HOCKEY_PRICE / g_rraWeapons[RRA_KATANA].price;
            for (i = 0; i < f.arsenal.reachLv[RRA_HOCKEY] && i < RRA_MAXLV; i++) back += RraUpgradeCost(RRA_HOCKEY, i) * RRA_HOCKEY_PRICE / g_rraWeapons[RRA_KATANA].price;
            for (i = 0; i < f.arsenal.backLv[RRA_HOCKEY] && i < RRA_MAXLV; i++) back += RRA_BACK_PRICE(i);
            f.arsenal.dmgLv[RRA_HOCKEY] = f.arsenal.reachLv[RRA_HOCKEY] = f.arsenal.backLv[RRA_HOCKEY] = f.arsenal.wear[RRA_HOCKEY] = 0; }
        if (RraOwns(&f.arsenal, RRA_TIREIRON)) {   /* (the tire iron is gone, user 2026-12-31: its price and its upgrades' back - nobody can come by one any more, so no version asked) */
            back += 1600; f.arsenal.owned &= (unsigned short)~(1 << RRA_TIREIRON); if (f.arsenal.equipped == RRA_TIREIRON) f.arsenal.equipped = 0;
            for (i = 0; i < 2; i++) if (RraSlot(&f.arsenal, i) == RRA_TIREIRON) RraSlot(&f.arsenal, i) = 0;
            for (i = 0; i < f.arsenal.dmgLv[RRA_TIREIRON] && i < RRA_MAXLV; i++) back += RraUpgradeCost(RRA_TIREIRON, i);
            for (i = 0; i < f.arsenal.backLv[RRA_TIREIRON] && i < RRA_MAXLV; i++) back += RRA_BACK_PRICE(i);
            f.arsenal.dmgLv[RRA_TIREIRON] = f.arsenal.backLv[RRA_TIREIRON] = 0; }
        if (raw.v2.version < 7) for (i = 0; i < RRA_N; i++) if (i != RRA_STARS) f.arsenal.reachLv[i] = 0;
        if (raw.v2.version < 12) for (i = 1; i < RRA_N; i++) if (!RraRanged(i)) { int l;   /* (durability is gone, user 2026-12-26: its upgrades' price back; the ranged weapons' places hold other things) */
            for (l = 0; l < f.arsenal.reachLv[i] && l < RRA_MAXLV; l++) back += RraUpgradeCost(i, l); f.arsenal.reachLv[i] = 0; }
        if (raw.v2.version < 7) for (i = 1; i < RRA_N; i++) if (i != f.arsenal.equipped && !RraRanged(i) && RraOwns(&f.arsenal, i)) RraSlot(&f.arsenal, 1) = (unsigned char)i;   /* (his dearest other weapon: the second at hand) */   /* (old reach upgrades are not durability; the stars' is the secondary weapon equipped) */
        if (raw.v2.version < 9 && f.arsenal.vest >= 2) f.arsenal.vest = RRA_VEST_BLADE;   /* (the armoured vest) */
        SkillTablesRegenerate();
        for (i = 0; i < 8; i++)
            (&(*(uint32_t *)&rec_playerRecord.g_playerRecord))[i] = f.player[i];
        rec_fadeFactors.g_selectedRecordSet = (char)DirectionMirror(rec_playerRecord.g_playerCharacter);
        for (i = 0; i < REC_COUNT; i++) {
            uint32_t *dst = record_ptr(rec_fadeFactors.g_selectedRecordSet, i);
            for (k = 0; k < 3; k++)
                dst[k] = f.rec[i][k];
        }
        rec_playerRecord.g_playerCash += back;
        rr_ArsenalSet(&f.arsenal);
        if (f.cfg.size == sizeof f.cfg) player_cfg(&f.cfg, 1);
        {   HMODULE sh = GetModuleHandleA("rrddraw.dll");   /* (his pictures in the save's colours: painted behind the menus - platform\ddraw\ridercol.inc) */
            void (__stdcall *look)(int, int) = sh ? (void (__stdcall *)(int, int))GetProcAddress(sh, "RR_GangLook") : 0; if (look) look((unsigned char)rec_playerRecord.g_playerCharacter, 0); }
        MenuEnableBuild(2);
        g_unsavedChanges = 0;
    }
    CloseHandle(h);
}

/* test switch RR_TEST_SAVEAS=<file>: at start-up, after the player file named on the command line was loaded, the player is saved to <file> at once
 * (a save / load round trip: the two files must be the same) */
void rr_TestSaveAs(void)
{
    char path[MAX_PATH], keep[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("RR_TEST_SAVEAS", path, sizeof path);
    if (n == 0 || n >= sizeof path) return;
    lstrcpynA(keep, &g_playerFilePath, sizeof keep);
    lstrcpyA(&g_playerFilePath, path);
    rr_SavePlayerFile();
    lstrcpyA(&g_playerFilePath, keep);
}

/* Auto save (the first two slots of the save screen, platform\ddraw\savedlg.inc): after every Big Game race the player file is also written to
 * saves\Autosave1.RRN or saves\Autosave2.RRN, whichever is missing or older.  The game's own state (the "unsaved changes" flag, the current file
 * name) is left as it was.  Not in the automated tests (they never write files). */
void rr_AutoSave(void)
{
    static const char *const name[2] = { "saves\\Autosave1.RRN", "saves\\Autosave2.RRN" };
    WIN32_FILE_ATTRIBUTE_DATA fa[2];
    int have[2], i, pick;
    RrnFile f;
    HANDLE h;
    DWORD written;
    char e[4];
    if (g_gameMode != 2 || rr_hcDead || (unsigned char)rec_playerRecord.g_playerCharacter < 1 || (unsigned char)rec_playerRecord.g_playerCharacter > 8) return;
    if (GetEnvironmentVariableA("RR_AUTORACE", e, sizeof e) || GetEnvironmentVariableA("RR_SCRIPT", e, sizeof e) || GetEnvironmentVariableA("RR_HEADLESS", e, sizeof e)) return;
    CreateDirectoryA("saves", NULL);
    for (i = 0; i < 2; i++) have[i] = GetFileAttributesExA(name[i], GetFileExInfoStandard, &fa[i]) != 0;
    pick = !have[0] ? 0 : !have[1] ? 1 : (CompareFileTime(&fa[0].ftLastWriteTime, &fa[1].ftLastWriteTime) <= 0 ? 0 : 1);
    if (Hardcore()) { pick = 0; DeleteFileA(name[1]); }   /* (hardcore: one autosave only, overwritten every race) */
    rrn_make(&f);
    h = CreateFileA(name[pick], GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    WriteFile(h, &f, sizeof f, &written, NULL);
    CloseHandle(h);
}
