/* ui\menu_screen.c - functions of the original's code range 0x421cf0-0x422760,
   regrouped from the hand ports (port_small22.c, port_menuscreen.c, port_small4.c, legacy_w.c, port_small16.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"
#include <string.h>

RR_DATA(int,            tbl_menuItems1);
RR_DATA(int,            tbl_menuItems2);
RR_DATA(int,            tbl_debugText);
RR_DATA(int,            g_menuStep);
RR_DATA(char,           tbl_menuEnable);
RR_DATA(int,            g_configBlock);
RR_DATA(HWND,           g_mainWindow);
RR_DATA(char,           g_musicBusy);
RR_DATA(int *,          g_surfaceA);
RR_DATA(int,            g_surfaceB);
RR_DATA(int *,          g_screenSurface);
RR_DATA(int *,          g_primarySurface);
RR_DATA(HWND,           g_statusWindow);
RR_DATA(unsigned char,  g_statusHotkey);
RR_DATA(int,            g_focusBase);
RR_DATA(HWND,           tbl_controlWindows);
RR_DATA(HWND,           g_hoverWindow);
RR_DATA(HRGN,           g_updateRegion);
RR_DATA(HWND,           g_savedFocus);
RR_DATA(unsigned char,  g_menuRepaint);
RR_DATA(unsigned char,  g_creditKeys);
RR_DATA(int,            g_lastControl);
RR_DATA(int *,          g_currentPage);
RR_DATA(unsigned char,  g_itemHotkey);
RR_DATA(char,           g_lineBuffer);
RR_DATA(char,           g_creditKeysWanted);
RR_DATA(int,            g_controlCount);
RR_DATA(int,            tbl_controlRecords);
#define g_currentPage_as_int (*(int *)&g_currentPage)   /* the same variable with the type another part of this file uses */
#define g_surfaceA_as_int (*(int *)&g_surfaceA)   /* the same variable with the type another part of this file uses */

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define BUTTON(i) ((&tbl_controlWindows)[i])
#define BREC(i)   ((&tbl_controlRecords)[i])
#define SCREEN(s, o) (*(int *)(&(*(char *)&g_menuScreens.g_menuScreenFlag) + (s) * 0x14 + (o)))
#define U32(p, o) (*(unsigned int *)((char *)(p) + (o)))
#define WINDOWS ((HWND *)&tbl_controlWindows)
#define RECS    ((int *)&tbl_controlRecords)

int __cdecl sprintf(char *dst, const char *fmt, ...);

/* ---- dialog focus ---- */
/* refresh the dialog's controls: enable / redraw each registered control and give the keyboard focus to `hwnd`, or (when 0) to the dialog's default control */
RR_REPLACE_FAST(DialogControlsRefresh, rr_DialogControlsRefresh, 4);
void __fastcall rr_DialogControlsRefresh(HWND hwnd)
{
    int i = 0, off;
    unsigned char first;
    int ctl;
    if (GetCurrentThreadId() != g_perfTimer.g_mainThreadId) {
        PostMessageA(g_mainWindow, 0x400, 1, 0);
        return;
    }
    g_menuRepaint = 1;
    if (0 < g_controlCount) {
        off = 0;
        do {
            if (I32(&tbl_controlRecords, off) != 0) {
                EnableWindow(*(HWND *)((char *)&tbl_controlWindows + off), *(unsigned char *)(I32(&tbl_controlRecords, off) + 0x28));
                MenuItemDraw(I32(&tbl_controlRecords, off), (int)g_currentPage);
            }
            off += 4;
            i++;
        } while (i < g_controlCount);
    }
    if (hwnd == NULL) {
        if (g_currentPage == NULL) {
            g_menuRepaint = 0;
            return;
        }
        if (*(char *)((char *)g_currentPage + 0x28) == 0) {
            first = *(unsigned char *)((char *)g_currentPage + 0x20);
            for (;;) {
                ctl = (&tbl_controlRecords)[(unsigned)first + g_focusBase];
                if (*(char *)(ctl + 0x28) != 0 && (*(unsigned *)(ctl + 0x24) & 0x40000) == 0) break;
                first = *(unsigned char *)(ctl + 0x20);
            }
            hwnd = (&tbl_controlWindows)[(unsigned)first + g_focusBase];
        } else {
            if (g_currentPage == NULL) {
                g_menuRepaint = 0;
                return;
            }
            hwnd = (HWND)*g_currentPage;
        }
    }
    SetFocus(hwnd);
    g_menuRepaint = 0;
}

static void copy14(int *dst, const int *src)
{
    int n;
    for (n = 0xe; n != 0; n--)
        *dst++ = *src++;
}

/* the track page's level panel (user, 2026-12-14: "when selecting a level it should list the level modifiers, these will change as the Level numbers go up. It should show the
   amount of riders and aggressive level of the riders. It should show the amount of cops that can pursue at once"): three lines bottom right, over the background (g_surfaceA,
   so the menu's own redraws keep them), the description's font and shadow:
     Riders            race\rider_slots.c rr_LevelRiders: 7 14 21 28 35
     Aggression        a name for the level, with the computer riders' flat speed edge (race\ai.c rr_LevelEdgePct: +3 .. +15 %); their hits also come quicker and knock
                       the player down more often as the level rises (ai.c: 1 in 6 .. 1 in 2)
     Police at once    1, 2 at levels 4 and 5 (race\rider.c rr_ChaserSpawn, race\rider_slots.c RrCop2Wanted; user 2026-12-19)
   Drawn after every picture the track page puts on the background: the page itself (MenuScreenShow) and each track's picture as it takes the focus (ui\window.c) */
int rr_LevelRiders(int lv); int rr_LevelEdgePct(int lv);
typedef int (__stdcall *MsGetDCFn)(void *self, HDC *out);
typedef int (__stdcall *MsReleaseDCFn)(void *self, HDC dc);
static HFONT s_lmFont;
int rr_lmTrack;   /* the track shown, 1..5 (window.c, the focused track's button) */
void rr_LevelModsDraw(void)
{
    static const char *const agg[5] = { "Low", "Moderate", "High", "Very high", "Ruthless" };
    int lv = rec_playerRecord.g_playerLevel, i, dx, dy, nt = 3, hit = -1, gl = -1, ng = 0, gang[8]; HDC dc = 0; HGDIOBJ old; char t[8][64]; RECT rc = { 300, 262, 636, 362 };
    const int GS = 22, GW = 50;   /* (a gang's symbol and its number: one cell of the "out for you" line) */
    int rr_RepShown(void), rr_Rep(int c); void rr_DrawGangSymbol(HDC dc, int leader, int x, int y, int size);
    if (lv < 0) lv = 0; if (lv > 4) lv = 4;
    if (!g_surfaceA || ((MsGetDCFn)(*(void ***)g_surfaceA)[0x44 / 4])(g_surfaceA, &dc) != 0 || !dc) return;
    wsprintfA(t[0], "Riders: %d", rr_LevelRiders(lv));
    wsprintfA(t[1], "Aggression: %s (+%d%%)", agg[lv], rr_LevelEdgePct(lv));
    {   static const char *const pol[5] = { "Low", "Low", "Medium", "Aggressive (tasers)", "Aggressive (tasers)" };   /* (levels 4 and 5: the police carry tasers - user 2026-12-24, race\arsenal.c CopTaserTick) */   /* (user 2026-12-21: "just name it Police: Low vs Medium vs High - remove the percentage"; race\rules.c: how often they come, how likely one is after you, 2 at once from level 4) */
        wsprintfA(t[2], "Police: %s", pol[lv]); }
    {   /* weather and time of day by level (user, 2026-12-20 "Weather and time of day should be shown during level select as one of the difficulty modifiers"): the shim's
           roll for this level (platform\ddraw\weather.inc RR_LevelWx; nothing when Game Options > Weather by level is off) - two lines more, the panel taller */
        static int (__stdcall *lw)(int, char *, char *, int); static int looked;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; lw = m ? (int (__stdcall *)(int, char *, char *, int))GetProcAddress(m, "RR_LevelWx") : 0; }
        if (lw && lw(lv | rr_lmTrack << 8, t[3], t[4], 64)) { nt = 5; rc.top = 196; } }
    {   /* a price on the player's head (user, 2026-12-20 "That someone is out to get you should appear in the level selection not in the game"): assassins in the next race -
           race\rules.c rr_AssassinThreat; one line more, in red */
        int rr_AssassinThreat(void); char * __fastcall rr_CharacterNameOf(unsigned char slot); int who = rr_AssassinThreat();
        if (who) { wsprintfA(t[nt], "%s has a price on your head", rr_CharacterNameOf((unsigned char)who)); hit = nt++; rc.top -= 25; } }
    if (rr_RepShown()) {   /* the gangs out for the player (user 2026-12-22 "show the aggression level of the opponents on the race select screen along side the other modifiers"): every
                              leader at -3 or worse - his riders and he hunt the player in the race (race\rules.c) - his symbol and the reputation, one line, in red */
        int c; for (c = 1; c <= 8; c++) if (c != (unsigned char)rec_playerRecord.g_playerCharacter && rr_Rep(c) <= -3) gang[ng++] = c;
        if (ng) { lstrcpyA(t[nt], "Out for you:"); gl = nt++; rc.top -= 25; } }
    if (!s_lmFont) s_lmFont = CreateFontA(-21, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, "Arial");   /* (about the
                                                                     description's size; the shim's sharp text draws it again at the window's scale) */
    SetBkMode(dc, TRANSPARENT); old = SelectObject(dc, s_lmFont); SetTextAlign(dc, TA_RIGHT | TA_TOP);
    {   /* a dark translucent panel behind the lines (user 2026-12-21 "why is the text of time of day in the bulletin board black"): the weather and time lines are pale blue, but
           they fall on the board's light paper where only their black outline showed */
        int wmax = 0; SIZE sz; RECT pb; HDC md = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, 1, 1);
        for (i = 0; i < nt; i++) { GetTextExtentPoint32A(dc, t[i], lstrlenA(t[i]), &sz); if (i == gl) sz.cx += 6 + ng * GW; if (sz.cx > wmax) wmax = sz.cx; }
        pb.left = rc.right - 8 - wmax - 12; pb.right = rc.right - 2; pb.top = rc.top + 22 - 4; pb.bottom = rc.top + 22 + nt * 25 + 2;
        if (md && bm) { BLENDFUNCTION bf = { AC_SRC_OVER, 0, 150, 0 }; HGDIOBJ ob = SelectObject(md, bm); SetPixel(md, 0, 0, RGB(10, 8, 20));
            AlphaBlend(dc, pb.left, pb.top, pb.right - pb.left, pb.bottom - pb.top, md, 0, 0, 1, 1, bf); SelectObject(md, ob); }
        if (bm) DeleteObject(bm); if (md) DeleteDC(md); }
    for (i = 0; i < nt; i++) { int y = rc.top + 22 + i * 25, x = rc.right - 8;
        if (i == gl) { int j; x -= 6 + ng * GW;   /* (the symbols right of the words, each with its number) */
            SetTextAlign(dc, TA_LEFT | TA_TOP);
            for (j = 0; j < ng; j++) { char vb[8]; int sx = x + 6 + j * GW, v = rr_Rep(gang[j]);
                rr_DrawGangSymbol(dc, gang[j], sx, y, GS); wsprintfA(vb, "%d", v);
                SetTextColor(dc, 0); for (dy = -1; dy <= 2; dy++) for (dx = -1; dx <= 2; dx++) if (dx || dy) TextOutA(dc, sx + GS + 2 + dx, y + dy, vb, lstrlenA(vb));
                SetTextColor(dc, RGB(255, 95, 75)); TextOutA(dc, sx + GS + 2, y, vb, lstrlenA(vb)); }
            SetTextAlign(dc, TA_RIGHT | TA_TOP); }
        SetTextColor(dc, 0); for (dy = -1; dy <= 2; dy++) for (dx = -1; dx <= 2; dx++) if (dx || dy) TextOutA(dc, x + dx, y + dy, t[i], lstrlenA(t[i]));   /* (a black outline, heavier down-right) */
        SetTextColor(dc, i == hit || i == gl ? RGB(255, 70, 60) : i == 1 ? RGB(255, 210, 120) : i >= 3 ? RGB(170, 220, 255) : RGB(255, 255, 255)); TextOutA(dc, x, y, t[i], lstrlenA(t[i])); }
    SetTextAlign(dc, TA_LEFT | TA_TOP); SelectObject(dc, old);
    ((MsReleaseDCFn)(*(void ***)g_surfaceA)[0x68 / 4])(g_surfaceA, dc);
    WindowInvalidate(0, (int)g_surfaceA, (int)&rc);
}

/* the chequered flag of a course qualified on, top right under the word (user 2026-12-26 "move the qualified flag maybe top right corner its over lapping the text"): it was painted into the
   Q postcards, under the level panel.  Worked out once, 4 x 4 samples a pixel; on the background like the panel, so the next course's picture clears it */
#define QF_W 90
#define QF_H 112
void rr_QualifiedDraw(void)
{
    static HBITMAP bm; HDC dc = 0, md; HGDIOBJ ob; RECT rc = { 540, 44, 540 + QF_W, 44 + QF_H }; BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    if (!bm) {
        BITMAPINFO bi; unsigned *px = 0; int x, y, k;
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = QF_W; bi.bmiHeader.biHeight = -QF_H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        bm = CreateDIBSection(0, &bi, DIB_RGB_COLORS, (void **)&px, 0, 0); if (!bm || !px) return;
        for (y = 0; y < QF_H; y++) for (x = 0; x < QF_W; x++) { int a = 0, c = 0;
            for (k = 0; k < 16; k++) {
                float fx = x + (k % 4 + 0.5f) / 4, fy = y + (k / 4 + 0.5f) / 4, pole = 72 + fy * 14 / QF_H, u = (pole - fx) / 66, w, v;
                if (fx >= pole - 1.5f && fx <= pole + 2.0f && fy >= 1) { a++; c += fx < pole ? 120 : 45; continue; }
                if (u < 0 || u > 1) continue;
                w = u < 0.5f ? 16 * u * (0.5f - u) : -16 * (u - 0.5f) * (1 - u);   /* (the wave, -1..1) */
                v = (fy - 6 - 6 * u - 5 * w) / 46; if (v < 0 || v >= 1) continue;
                a++; c += (int)((((int)(u * 5.999f) + (int)(v * 4)) & 1 ? 235 : 22) * (0.85f + 0.15f * w)); }
            c = c / 16; px[y * QF_W + x] = (unsigned)(a * 255 / 16) << 24 | (unsigned)(c << 16 | c << 8 | c); }
    }
    if (!g_surfaceA || ((MsGetDCFn)(*(void ***)g_surfaceA)[0x44 / 4])(g_surfaceA, &dc) != 0 || !dc) return;
    md = CreateCompatibleDC(dc); ob = SelectObject(md, bm);
    AlphaBlend(dc, rc.left, rc.top, QF_W, QF_H, md, 0, 0, QF_W, QF_H, bf);
    SelectObject(md, ob); DeleteDC(md);
    ((MsReleaseDCFn)(*(void ***)g_surfaceA)[0x68 / 4])(g_surfaceA, dc);
    WindowInvalidate(0, (int)g_surfaceA, (int)&rc);
}

/* screen = new screen (0 = rebuild the current one). Off the menu thread the request is posted to the window (WM_USER, 2). Per screen:
   8 = options defaults, 9 = the 60 s Game Mode idle timer, 10 / 12 / 27 = choose the button layout, 14 = fill the 8 standings lines,
   16 = MenuGlobalSet, 30 = the "level done" text. Then the old screen's buttons are released (remembering the focused one), the new
   screen's buttons (plus the debug buttons when a cheat is on, or on screen 11) are attached to the button windows and enabled, the rest
   are disabled; with no buttons the menu loop ends (PostQuitMessage). Draws the background (CommentaryText / PictureShow, screen 0x22 =
   a plain blit), focuses the remembered button - on the track screens the next track not yet won - places the windows, and screens
   7 / 0x23 start their auto-advance timer (TrackListCreate). */
RR_REPLACE_FAST(MenuScreenShow, rr_MenuScreenShow, 4);
void __fastcall rr_MenuScreenShow(int screen)
{
    int prev, s, i, n, focus, rider, rec;
    int *dbg;
    int *surf;
    char *line;
    unsigned short *cash;
    char *bike, *name;
    int rank;
    unsigned cashv;

    if (g_musicBusy != 0)
        return;
    if (GetCurrentThreadId() != g_perfTimer.g_mainThreadId) {
        PostMessageA(g_mainWindow, 0x400, 2, screen);
        return;
    }
    prev = (*(int *)&rec_menuScreen.g_menuScreen);
    if ((*(int *)&rec_menuScreen.g_menuScreen) == 9)
        KillTimer(g_mainWindow, 9);
    s = screen;
    if (screen == 0)
        s = (*(int *)&rec_menuScreen.g_menuScreen);
    {   /* tell the shim which screen is up (musicbox.inc: no songs on the credits splash, screen 7) */
        static void (__stdcall *note)(int); static int looked;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; if (m) note = (void (__stdcall *)(int))GetProcAddress(m, "RR_MenuScreen"); }
        if (note) note(s);
    }
    switch (s) {
    case 8:
        { void rr_GameModeRow(void); rr_GameModeRow(); }   /* (Continue there when there is a save: game_mode.c) */
        (*(int *)&g_menuScreens.tbl_screenGameMode) = 0xce;
        g_creditKeys = 0;
        g_creditKeysWanted = 3;
        break;
    case 9:
        SetTimer(g_mainWindow, 9, 60000, 0);
        break;
    case 10:
        copy14(&(*(int *)&rec_trackMenuItems.tbl_menuItemTemplate), &tbl_menuItems2);
        break;
    case 0xc:
        copy14(&(*(int *)&rec_trackMenuItems.tbl_menuItemTemplate), &(*(int *)&rec_trackMenuItems.tbl_trackMenuItems));
        break;
    case 0xe:
        /* standings: 8 lines "<name> <bike> <rank> <cash>" */
        i = 0;
        rider = 0;
        cash = &(*(unsigned short *)&rec_startCash.tbl_cash);
        line = &g_lineBuffer;
        do {
            i += 4;
            n = (int)DirectionMirror((char)(rider + 1));
            I32(g_configBlock, 0x27c + i) = (int)line;
            cashv = *cash;
            rank = (int)ControlToKey((&(*(unsigned char *)&rec_laneBikeIds.tbl_thrashBikes))[(char)n * 5 + (unsigned)(*(unsigned char *)&rec_playerRecord.g_playerLevel)]);
            bike = (char *)WeightText(*(int *)(&(*(char *)&rec_riderKindParams.tbl_riderProfilesBike) + (char)n * 0x40));
            name = (char *)HeightText(*(int *)(&(*(char *)&rec_riderKindParams.tbl_riderProfiles) + (char)n * 0x40));
            sprintf(line, *(char **)(g_configBlock + 0x9c + i), name, bike, I32(g_configBlock, rank * 4), cashv);
            rider++;
            cash++;
            line += 0x100;
        } while (i < 0x20);
        (*(int *)&rec_trackMenuItems.tbl_menuPrevPage) = prev;
        break;
    case 0x10:
        MenuGlobalSet(0x10, 0);
        break;
    case 0x1b:
        copy14(&(*(int *)&rec_trackMenuItems.tbl_menuItemTemplate), &tbl_menuItems1);
        break;
    case 0x1e:
        rec_demoPage.tbl_trackPage[0] = 1;
        sprintf(&(*(char *)&rec_menuTextBuf.g_menuTextBuf), *(char **)(g_configBlock + 0x324 + (unsigned)(&rec_playerRecord.g_playerBike)[2] * 4), (char *)PlayerTitleName());
        g_menuScreens.tbl_screenPostRace[0] = ((*(unsigned char *)&rec_playerRecord.g_playerLevel) == 4 && (*(unsigned char *)&rec_playerRecord.g_tracksWonMask) == 0x1f) ? 0x178 : 0xb2;
        break;
    }

    /* release the old screen's buttons, remembering the focused one */
    for (i = 0; i < g_controlCount; i++) {
        WindowInvalidate((int)BUTTON(i), (int)g_surfaceA, 0);
        *(int *)BREC(i) = 0;
        if (BREC(i) == g_currentPage_as_int)
            *(int *)(&(*(char *)&g_menuScreens.tbl_screenFocus) + (*(int *)&rec_menuScreen.g_menuScreen) * 0x14) = i;
    }
    g_controlCount = SCREEN(s, 0);
    SetFocus(0);
    for (i = 0; i < g_controlCount; i++) {
        rec = SCREEN(s, 4) + i * 0x38;
        BREC(i) = rec;
        *(HWND *)rec = BUTTON(i);
        EnableWindow(BUTTON(i), *(unsigned char *)(BREC(i) + 0x28));
    }
    (*(int *)&rec_menuScreen.g_menuScreen) = s;
    if (s == 0xb) {
        switch (s) {
        case 8: case 0xb: case 0xc: case 0xd: case 0x10: case 0x11: case 0x12: case 0x13:
        case 0x1c: case 0x1d: case 0x1e: case 0x1f: case 0x20: case 0x21: case 0x22:
            dbg = &tbl_debugText;
            g_controlCount = g_controlCount + g_menuStep;
            for (; i < g_controlCount; i++) {
                BREC(i) = (int)dbg;
                *dbg = (int)BUTTON(i);
                dbg += 0xe;
                EnableWindow(BUTTON(i), 0);
            }
        }
    }
    /* the unused windows */
    for (; i <= g_lastControl; i++) {
        EnableWindow(BUTTON(i), 0);
        WindowInvalidate((int)BUTTON(i), (int)g_surfaceA, 0);
        BREC(i) = 0;
    }
    WindowInvalidate((int)g_hoverWindow, (int)g_surfaceA, 0);
    WindowInvalidate((int)g_statusWindow, (int)g_surfaceA, 0);
    surf = g_surfaceA;
    g_statusHotkey = 0;
    g_itemHotkey = 0;
    if (g_controlCount == 0) {
        g_currentPage_as_int = 0;
        PostQuitMessage(s);
        return;
    }
    focus = *(int *)(&(*(char *)&g_menuScreens.tbl_screenFocus) + s * 0x14);
    if ((*(int *)&rec_menuScreen.g_menuScreen) == 0x22) {
        /* IDirectDrawSurface::BltFast(0, 0, g_surfaceB, NULL, DDBLTFAST_WAIT) */
        (*(int (__stdcall **)(int *, int, int, int, int, int))(*g_screenSurface + 0x1c))(g_screenSurface, 0, 0, g_surfaceB, 0, 0x10);
        InvalidateRect(g_mainWindow, 0, 1);
    } else {
        PictureShow((int)CommentaryText(prev, s, (&g_menuScreens.g_lastTextId)[s * 5]), (int)surf);
        if (s == 10 || s == 0xc || s == 0x1b) rr_LevelModsDraw();   /* (the track page: this level's riders, aggression, police) */
    }
    g_focusBase = 0;
    g_lastControl = g_controlCount - 1;
    if ((s == 10 || s == 0xc || s == 0x1b) && (*(unsigned char *)&rec_playerRecord.g_tracksWonMask) != 0x1f) {
        /* track screens: skip the tracks already won */
        while (((unsigned)(*(unsigned char *)&rec_playerRecord.g_tracksWonMask) & 1 << ((unsigned char)focus & 0x1f)) != 0)
            focus = (focus + 1) % 5;
    }
    g_currentPage_as_int = BREC(focus);
    MenuTextDrawId((&g_menuScreens.g_lastTextId)[s * 5], (&g_menuScreens.g_lastTextFlags)[s * 5]);
    for (i = 0; i < g_controlCount; i++) {
        rec = BREC(i);
        MoveWindow(BUTTON(i), I32(rec, 0xc), I32(rec, 0x10), I32(rec, 0x14), I32(rec, 0x18), 0);
    }
    DialogControlsRefresh(0);
    { void rr_ArsenalScreen(int s); rr_ArsenalScreen(s); }   /* Schmooze offers, the bounty's outcome (race\arsenal.c) */
    if (s == 7)
        TrackListCreate(1000);
    else if (s == 0x23)
        TrackListCreate(2000);
}

/* control index 1..14 -> 0x81.. key code (0x80 otherwise) */
RR_REPLACE_FAST(ControlToKey, rr_ControlToKey, 4);
unsigned __fastcall rr_ControlToKey(unsigned char idx)
{
    switch (idx) {
    case 1:    return 0x81;
    case 2:    return 0x82;
    case 3:    return 0x84;
    case 4:    return 0x83;
    case 5:    return 0x8a;
    case 6:    return 0x8d;
    case 7:    return 0x8b;
    case 8:    return 0x8e;
    case 9:    return 0x8c;
    case 10:   return 0x85;
    case 0xb:  return 0x88;
    case 0xc:  return 0x86;
    case 0xd:  return 0x89;
    case 0xe:  return 0x87;
    default:   return 0x80;
    }
}

/* Open a modal layer: disable the base windows, enable <count> records starting at <rec> (56 bytes each),
 * remember the focus window and give the focus to window [base + focusIdx] (0 = 1). */
RR_REPLACE_FAST(ModalLayerOpen, rr_ModalLayerOpen, 12);
void __fastcall rr_ModalLayerOpen(int count, int *rec, int focusIdx)
{
    int n = 0;

    g_savedFocus = GetFocus();
    while (n < g_controlCount) {
        EnableWindow(WINDOWS[n], 0);
        U32(RECS[n], 0x24) |= 0x80000;
        MenuItemDraw(RECS[n], g_currentPage_as_int);
        n++;
    }
    while (n < g_controlCount + count) {
        rec[0] = (int)WINDOWS[n];
        RECS[n] = (int)rec;
        MoveWindow(WINDOWS[n], rec[3], rec[4], rec[5], rec[6], 0);
        EnableWindow(WINDOWS[n], *(unsigned char *)(rec + 10));
        MenuItemDraw(RECS[n], g_currentPage_as_int);
        rec += 14;
        n++;
    }
    g_lastControl = n - 1;
    g_focusBase = g_controlCount;
    if (focusIdx == 0) focusIdx = 1;
    SetFocus(WINDOWS[g_focusBase + focusIdx]);
    rec_sndPlayerEngine.g_screenLocked = 1;
}

/* Close the modal layer again: disable + detach the layer's windows, re-enable the base windows, restore the focus. */
RR_REPLACE_STD(ModalLayerClose, rr_ModalLayerClose, 0);
void __stdcall rr_ModalLayerClose(void)
{
    int i = g_lastControl;

    while (i >= g_controlCount) {
        EnableWindow(WINDOWS[i], 0);
        WindowInvalidate((int)WINDOWS[i], g_surfaceA_as_int, 0);
        RECS[i] = 0;
        i--;
    }
    while (i >= 0) {
        EnableWindow(WINDOWS[i], *(unsigned char *)(RECS[i] + 0x28));
        U32(RECS[i], 0x24) &= 0xfff7ffff;
        MenuItemDraw(RECS[i], g_currentPage_as_int);
        i--;
    }
    g_lastControl = g_controlCount - 1;
    g_focusBase = 0;
    g_currentPage_as_int = 0;
    SetFocus(g_savedFocus);
    rec_sndPlayerEngine.g_screenLocked = 0;
}

/* WM_PAINT: collect the update region (or mark everything dirty), remember the paint rect and blit */
RR_REPLACE_FAST(WindowPaint, rr_WindowPaint, 4);
void __fastcall rr_WindowPaint(HWND hwnd)
{
    PAINTSTRUCT ps;
    if (GetUpdateRgn(hwnd, g_updateRegion, FALSE) == COMPLEXREGION) {
        GetRegionData(g_updateRegion, 0xa0, (LPRGNDATA)&(*(char *)&rec_regionData.g_regionData));
    } else {
        (*(int *)&rec_regionData.g_dirtyRectCount) = 1;
    }
    BeginPaint(hwnd, &ps);
    if ((*(int *)&rec_regionData.g_dirtyRectCount) == 1) (*(RECT *)&rec_regionData.tbl_dirtyRects) = ps.rcPaint;
    DirtyRectsBlit((int)g_primarySurface, (int)g_screenSurface);
    EndPaint(hwnd, &ps);
}
