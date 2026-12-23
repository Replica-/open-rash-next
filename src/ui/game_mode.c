/* ui\game_mode.c - functions of the original's code range 0x445070-0x4450e0,
   regrouped from the hand ports (legacy_t.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"

RR_DATA(int,  g_gameMode);

void __fastcall rr_GameModeSwitch(int page);

/* switches the game mode (2 = Big Game, the only one left: Thrash Mode and Mano-A-Mano are removed): a different mode starts with a fresh character
   (player, level, bike record set) before the page's items are rebuilt */
RR_REPLACE_FAST(GameModeSwitch, rr_GameModeSwitch, 4);
void __fastcall rr_GameModeSwitch(int page)
{
    if (page != 2) return;
    if (g_gameMode != page) {
        rec_playerRecord.g_playerLevel = 0; rec_playerRecord.g_tracksWonMask = 0; rec_playerRecord.g_playerCharacter = 0; rec_fadeFactors.g_selectedRecordSet = 0;
        SkillTablesRegenerate();
        { void rr_ArsenalReset(void); rr_ArsenalReset(); }   /* bare knuckles, no bounty (race\arsenal.c) */
    }
    MenuEnableBuild(page);
}

/* the Game Mode page's third item (was Mano-A-Mano, record 2 of tbl_gameModeMenu; menutrim.c rr_MenuTrimInit points it here, strings.c renames it):
   "Load Game" - the load screen (the Restroom's Load Game, options.c rr_GameLoad); after a load (Big Game mode, a character) straight on to the
   Big Game hub, the page character select leads to (g_bigGameHub); else stay */
RR_DATA(int, g_bigGameHub);
int __cdecl rr_GameLoad(void);
int __fastcall rr_GameModeLoad(int *item)
{
    (void)item;
    rec_playerRecord.g_playerCharacter = 0;   /* (a load sets it: success = a character again) */
    rr_GameLoad();
    return (g_gameMode == 2 && rec_playerRecord.g_playerCharacter != 0) ? g_bigGameHub : 0;
}

/* the "Big Game Mode" item of the Game Mode page: select the mode, return the item's target page */
RR_REPLACE_FAST(BigGameModePick, rr_BigGameModePick, 4);
int __fastcall rr_BigGameModePick(int item) { rr_GameModeSwitch(2); return ((int *)item)[1]; }

/* ---- the Game Mode page's row (tbl_gameModeMenu: four 0x38-byte records, screen 8) ----
   Continue (when there is a save: user 2026-12-23 "on the first menu screen can you "Continue" which just loads the last save"), Big Game Mode, Load Game, Restroom.
   Thrash Mode and Custom Race are gone: record 0 (first, where the cursor starts) is Continue - without a save it is greyed out and passed over (user
   2026-12-23 "disable the option if there is no save file"), the cursor on Big Game Mode.  Target +4, label +8, x +0x0c, y +0x10, width +0x14, keyboard links +0x1c left, +0x1d right, +0x20 next, +0x21 previous, on +0x28, action +0x2c, help +0x30.
   Laid out again each time the page opens.  Not in the automated tests unless RR_CONTINUE is set: there the three-item row, record 1 off below the screen */
RR_DATA(unsigned char, tbl_gameModeMenu);
RR_DATA(char, g_playerFilePath);
extern int g_continueTextId;
void __stdcall rr_LoadPlayerFile(void);
char __cdecl rr_ExitConfirm(void);
static int LastSave(char *path, int n)
{
    HMODULE sh = GetModuleHandleA("rrddraw.dll");
    int (__stdcall *f)(char *, int) = sh ? (int (__stdcall *)(char *, int))GetProcAddress(sh, "RR_LastSave") : 0;
    char e[4];
    if (GetEnvironmentVariableA("RR_CONTINUE", e, sizeof e) && e[0] == '0') return 0;   /* (test switch RR_CONTINUE=0: as with no save) */
    if (!GetEnvironmentVariableA("RR_CONTINUE", e, sizeof e) && (GetEnvironmentVariableA("RR_HEADLESS", e, sizeof e) || GetEnvironmentVariableA("RR_SCRIPT", e, sizeof e) || GetEnvironmentVariableA("RR_STEPS", e, sizeof e))) return 0;
    return f ? f(path, n) : 0;
}
static int __fastcall ContinuePick(int *item)
{
    char path[MAX_PATH];
    (void)item;
    if (!rr_ExitConfirm() || !LastSave(path, sizeof path)) return 0;
    rec_playerRecord.g_playerCharacter = 0;   /* (as rr_GameModeLoad) */
    lstrcpyA(&g_playerFilePath, path);
    rr_LoadPlayerFile();
    return (g_gameMode == 2 && rec_playerRecord.g_playerCharacter != 0) ? g_bigGameHub : 0;
}
void rr_ContinueCard(void *it)   /* menu_widgets.c: item `it` is highlighted */
{
    static void (__stdcall *f)(int); static int looked;
    if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; f = m ? (void (__stdcall *)(int))GetProcAddress(m, "RR_SaveCard") : 0; }
    if (f) f((unsigned char *)it == &tbl_gameModeMenu && *(unsigned *)(&tbl_gameModeMenu + 0x2c) == (unsigned)ContinuePick);
}
void rr_GameModeRow(void)
{
    static const int rec4[4] = { 0, 1, 2, 3 }, x4[5] = { 0, 140, 320, 480, 640 }, rec3[3] = { 0, 2, 3 }, x3[4] = { 0, 260, 480, 640 };   /* (the labels sit at the left of their box: Restroom stays where the original had it) */
    unsigned char *gm = &tbl_gameModeMenu, *big;
    char e[4];
    int test = !GetEnvironmentVariableA("RR_CONTINUE", e, sizeof e) && (GetEnvironmentVariableA("RR_HEADLESS", e, sizeof e) || GetEnvironmentVariableA("RR_SCRIPT", e, sizeof e) || GetEnvironmentVariableA("RR_STEPS", e, sizeof e));
    int four = g_continueTextId && !test, cont = four && LastSave(0, 0), n = four ? 4 : 3, k;
    const int *rec = four ? rec4 : rec3, *x = four ? x4 : x3;
    big = gm + (four ? 0x38 : 0);
    *(int *)(big + 4) = 14; *(int *)(big + 8) = 4; *(int *)(big + 0x30) = 5; *(unsigned *)(big + 0x2c) = (unsigned)rr_BigGameModePick; big[0x28] = 1;
    if (four) { *(int *)(gm + 4) = 0; *(int *)(gm + 8) = g_continueTextId; *(int *)(gm + 0x30) = g_continueTextId + 1; *(unsigned *)(gm + 0x2c) = (unsigned)ContinuePick; gm[0x28] = (unsigned char)(cont != 0); }
    else gm[0x38 + 0x28] = 0;
    *(int *)(gm + 0x38 + 0x10) = four ? *(int *)(gm + 0x10) : 520;
    for (k = 0; k < n; k++) { unsigned char *r = gm + rec[k] * 0x38; *(int *)(r + 0x0c) = x[k]; *(int *)(r + 0x14) = x[k + 1] - x[k]; }
    if (four && !cont) { rec++; n--; }   /* (the keys go round the other three) */
    for (k = 0; k < n; k++) {
        unsigned char *r = gm + rec[k] * 0x38;
        r[0x1c] = r[0x21] = (unsigned char)rec[(k + n - 1) % n];
        r[0x1d] = r[0x20] = (unsigned char)rec[(k + 1) % n];
    }
}
