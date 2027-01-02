/* Menu widget painting - hand-converted from MenuItemDraw, MenuTextDraw, MenuLabelDraw and MessagePageShow (checked against the disassembly, analysis\asm\FUN_*.asm;
 * the generated C lost the DC returned by IDirectDrawSurface::GetDC and mislabeled the stack slots of MenuLabelDraw).
 *
 *   MenuItemDraw(item, item2)   __fastcall   redraw one menu item (struct: [0] window, [2] string id, [9] flag bits, [10] enabled byte, [0xc]/[0xd] caption id/flags ...).
 *                                            Called from another thread it posts message 0x400 to the main window instead.
 *   MenuTextDraw(hwnd, dc, colour, text)     draws an item's text on the screen surface DC (font/shadow/underline-hotkey rules depend on which text buffer it is).
 *   MenuLabelDraw(hwnd, text, drawFlags, layout)  help/caption text box: measures (DT_CALCRECT), moves the helper window, repaints, draws the text twice (black +2,+2 and cream).
 *   MessagePageShow(item)                       builds the price/unit text for a shop item (FormatDecimal with the km/h <-> mph scale 1.609) then calls MenuLabelDraw.
 * All text goes to the GDI DC of the 640x480 screen surface g_screenSurface (vtable +0x44 GetDC, +0x68 ReleaseDC).
 */
#include "../platform/logo_tint.h"
#include "../rr.h"
#include "../data/records.h"
/* MoveWindow without the window's old pixels: Wine / Proton drags them along to the new place, and blocks of the last page then lay over the new one (user 2026-12-27, the Steam Deck: "menus
   ... dont really paint properly").  The menus' windows are only places for the mouse and the focus: their picture is the game's own */
#define PLACEWINDOW(w, x, y, cx, cy) SetWindowPos(w, NULL, x, y, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOCOPYBITS)
int __cdecl sprintf(char *dst, const char *fmt, ...);
char *__cdecl strpbrk(const char *s, const char *set);
int _fltused = 0x9875;   /* the C runtime symbol the compiler references when floating point is used */


   RR_DATA(HWND, g_mainWindow);   RR_DATA(void *, g_surfaceA);   RR_DATA(void *, g_surfaceB);   RR_DATA(void *, g_screenSurface);
RR_DATA(HWND, g_hoverWindow);    RR_DATA(HWND, g_statusWindow);   RR_DATA(char, g_statusHotkey);     RR_DATA(char, g_itemHotkey);
RR_DATA(int, g_configBlock);     RR_DATA(int, tbl_bikePrices);    RR_DATA(int, tbl_levelValues);
      RR_DATA(char, g_musicBusy);
RR_DATA(HGDIOBJ, g_fontCourier); RR_DATA(HGDIOBJ, g_fontSmall); RR_DATA(HGDIOBJ, g_fontFutura); RR_DATA(HGDIOBJ, g_fontFuturaDemi); RR_DATA(HGDIOBJ, g_fontTitle);
RR_DATA(HGDIOBJ, g_fontMenu); RR_DATA(HGDIOBJ, g_fontText);
RR_DATA(char, s_cursorChar);    RR_DATA(char, s_hotkeyEscapes);   RR_DATA(char, s_pctdpctcpctd);
RR_DATA(char, tbl_menuEnable);

#define FAST_DECL(ret, name, args, n) ret __fastcall name args; __pragma(comment(linker, "/alternatename:@" #name "@" #n "=" #name))
FAST_DECL(void, WindowInvalidate, (HWND w, void *surface, RECT *r), 12);
FAST_DECL(void, CreditKeysAdd, (int one), 4);
FAST_DECL(void, MenuTextDrawId, (int id, unsigned flags), 8);
FAST_DECL(unsigned char, KeyToControl, (int id), 4);
FAST_DECL(void, HotkeyTextDraw, (HDC dc, COLORREF col, char *text, RECT *r), 16);
FAST_DECL(void, WindowPaint, (HWND w), 4);
FAST_DECL(void, ControlRowRebind, (int item), 4);
FAST_DECL(char *, FormatDecimal, (char *fmt, int v, int d), 12);
FAST_DECL(void, MenuLabelDraw, (HWND w, char *text, unsigned drawFlags, unsigned layout), 16);
FAST_DECL(void, MessagePageShow, (int item), 4);
FAST_DECL(void, StatusLineFormat, (unsigned flags), 4);
unsigned char __stdcall UseMetric(void);
#pragma comment(linker, "/alternatename:_UseMetric@0=UseMetric")
#pragma comment(lib, "msimg32.lib")   /* AlphaBlend: the Schmooze text's see-through panel */

typedef int (__stdcall *GetDCFn)(void *self, HDC *out);
typedef int (__stdcall *ReleaseDCFn)(void *self, HDC dc);
#define GETDC(s, p)     ((GetDCFn)(*(void ***)(s))[0x44 / 4])((s), (p))
#define RELEASEDC(s, d) ((ReleaseDCFn)(*(void ***)(s))[0x68 / 4])((s), (d))
#define STRTAB(i)       (*(char **)(g_configBlock + (i) * 4))

/* ---------------------------------------------------------------------------------------------------------------- MenuTextDraw */
RR_REPLACE_FAST(MenuTextDraw, rr_MenuTextDraw, 16);
void __fastcall rr_MenuTextDraw(HWND hwnd, HDC dc, COLORREF col, char *text)
{
    RECT rc, rc2;
    unsigned flags = 0;
    int shadow = 2, underline = 0;

    if (text == NULL) return;
    /* (label 0xd = the old Mano-A-Mano, now "Load Game": strings.c, game_mode.c rr_GameModeLoad) */
    GetWindowRect(hwnd, &rc);
    SetBkMode(dc, 1);
    if (text == &(*(char *)&rec_sndPlayerEngine.g_editText)) {
        shadow = 1; col = 0xffc480; flags = 0x4852;
        SelectObject(dc, g_fontTitle);
        rc.left -= 0x18;
    } else if (text == &(*(char *)&rec_sndPlayerEngine.g_chatLine)) {
        int n;
        rc2 = rc;
        shadow = 1; col = 0xffff; flags = 0x4850;
        SelectObject(dc, g_fontTitle);
        rc.left -= 0x12;
        n = DrawTextA(dc, &(*(char *)&rec_sndPlayerEngine.g_chatLine), lstrlenA(&(*(char *)&rec_sndPlayerEngine.g_chatLine)) - 1, &rc2, 0x4c50);
        if (rc.bottom < n) rc.top += (rc.bottom - n) - 2;
    } else if ((*(int *)&rec_menuScreen.g_menuScreen) == 0x22) {
        flags = 0x4850;
        SelectObject(dc, g_fontCourier);
    } else if (rc.left == 0 && rc.right == 0x280) {
        col = 0xf0ffde; flags = 0x4851;
        SelectObject(dc, g_fontMenu);
    } else {
        flags = 0x4850;
        SelectObject(dc, g_fontText);
        if (*text == (*(char *)&rec_Controls.g_keyTextPrefix)) {
            text++;
            if (strpbrk(text, &s_hotkeyEscapes) != NULL) underline = 1;
        }
    }
    if (*text == '\0') return;
    if (g_musicBusy == 0) flags |= 0x80; else flags &= ~0x40u;
    rc.left += 0x19;
    rc.top += 2;
    if ((*(int *)&rec_menuScreen.g_menuScreen) != 0x22 && (col == 0x80e1e1 || col == 0xffffff)) {
        HGDIOBJ old = SelectObject(dc, g_fontSmall);
        SetTextColor(dc, 0);
        TextOutA(dc, rc.left + shadow - 0x16, rc.top + shadow + 2, &s_cursorChar, 1);
        SetTextColor(dc, 0xffff);
        TextOutA(dc, rc.left - 0x16, rc.top + 2, &s_cursorChar, 1);
        SelectObject(dc, old);
    }
    if (underline) { HotkeyTextDraw(dc, col, text, &rc); return; }
    if (shadow != 0) {
        SetTextColor(dc, 0);
        DrawTextExA(dc, text, -1, &rc, flags & 0xffffbfff, &(*(DRAWTEXTPARAMS *)&rec_menuScreen.g_drawTextParams));
        OffsetRect(&rc, -shadow, -shadow);
    }
    SetTextColor(dc, col);
    DrawTextExA(dc, text, -1, &rc, flags & 0xffffbfff, &(*(DRAWTEXTPARAMS *)&rec_menuScreen.g_drawTextParams));
}

/* ---------------------------------------------------------------------------------------------------------------- MenuLabelDraw */
static int g_csBottom = 300, g_csLeft;   /* (the character text sits left of the picture for some characters: drawFlags bit 2 clear) */
static HGDIOBJ HelpFont(unsigned layout)
{
    int scr = (*(int *)&rec_menuScreen.g_menuScreen);
    if (scr == 0x1a || scr == 0xe) {   /* the Schmooze page: a smaller face (user 2026-12-20: "make the text smaller to fit more in - currently the yes and no doesnt fit"); the character page's text smaller too (same day) */
        static HFONT fSm[2]; static HGDIOBJ from; int k = scr == 0xe, h = k ? 19 : 22;
        if (!fSm[k] || from != (HGDIOBJ)g_fontFutura) { LOGFONTA lf; int j;
            for (j = 0; j < 2; j++) { if (fSm[j]) DeleteObject(fSm[j]); fSm[j] = NULL; }
            from = (HGDIOBJ)g_fontFutura;
            for (j = 0; j < 2; j++) if (GetObjectA(g_fontFutura, sizeof lf, &lf) == sizeof lf) { int hh = j ? 19 : 22; lf.lfHeight = lf.lfHeight < 0 ? -hh : hh; lf.lfWidth = 0; fSm[j] = CreateFontIndirectA(&lf); } }
        (void)h;
        return fSm[k] ? (HGDIOBJ)fSm[k] : g_fontFutura;
    }
    return (layout & 0x80) ? g_fontFuturaDemi : g_fontMenu;
}

RR_REPLACE_FAST(MenuLabelDraw, rr_MenuLabelDraw, 16);
void __fastcall rr_MenuLabelDraw(HWND hwnd, char *text, unsigned drawFlags, unsigned layout)
{
    RECT rc;
    HDC dc;
    unsigned fmt = 0;
    int x = 0, y = 0;
    int big = (int)(layout & 0x1000);

    if (rec_slotCount.g_slotCount == 0) {
        char c = (g_hoverWindow == hwnd) ? g_statusHotkey : g_itemHotkey;
        if (c != 0) WindowInvalidate(hwnd, g_surfaceA, NULL);
    } else {
        rec_slotCount.g_slotCount--;
    }
    if (text == NULL) return;
    /* (label 0xd = the old Mano-A-Mano, now "Load Game": strings.c, game_mode.c rr_GameModeLoad) */

    rc.left = rc.top = rc.right = rc.bottom = 0;
    if (big) {
        rc.top = 300; rc.right = 0x280; rc.bottom = 0x1a4;
    } else {
        if (layout & 0x2000) {
            x = 0x10; y = 0x13a; rc.right = 0xf0; rc.bottom = 0x1e; fmt = 0x4c50;   /* course length / bike price: 26 px above the original 0x154, clear of the Player / Level panel */
        } else if (layout & 0x900) {
            x = 0; y = 0; rc.right = 0x280; rc.bottom = 0x1e; fmt = 0x4c70;
        } else {
            rc.bottom = 0x186; rc.right = 300;
            y = (g_statusWindow == hwnd ? 0x102 : 0) + 0x7a;
            x = ((drawFlags & 2) == 0 ? -0x134 : 0) + 0x13c;
            if ((*(int *)&rec_menuScreen.g_menuScreen) == 0xe) { g_csLeft = !(drawFlags & 2); if (g_csLeft) { x = 23; rc.right = 270; } else { x = 0x13c + 14; rc.right = 280; } }   /* (character page: the boxes' left edge is the name panel's, 325; the text starts at the name's, 340) */
            fmt = 0x4c50;
        }
        if (GETDC(g_screenSurface, &dc) == 0) {
            SelectObject(dc, HelpFont(layout));
            DrawTextExA(dc, text, -1, &rc, fmt, NULL);
            RELEASEDC(g_screenSurface, dc);
        }
        if (layout & 0x900) {
            rc.bottom -= 0xe;
            x = (0x270 - rc.right) / 2;
            y = ((*(int *)&rec_menuScreen.g_menuScreen) == 0xb ? 0 : -0x10) + 0x17c;
        }
        (*(int *)&rec_sndPlayerEngine.g_optionsWidth) = rc.right + 0x10;
        PLACEWINDOW(hwnd, x, y, (*(int *)&rec_sndPlayerEngine.g_optionsWidth), rc.bottom + 0x10);
        rc.right = (*(int *)&rec_sndPlayerEngine.g_optionsWidth) + x;
        rc.left = x; rc.top = y;
        rc.bottom = rc.bottom + y + 0x10;
        if ((*(int *)&rec_menuScreen.g_menuScreen) == 0xe) g_csBottom = rc.bottom;   /* (the character text's bottom: the gang's name goes under it) */
    }
    if (layout & 8) WindowInvalidate(NULL, g_surfaceB, &rc);
    if (GETDC(g_screenSurface, &dc) == 0) {
        unsigned df = drawFlags;                   /* the caller's draw flags are edited in place by the original */
        SetBkMode(dc, 1);
        SelectObject(dc, HelpFont(layout));
        if (big) {
            df = 0x4851;
        } else {
            unsigned u = ((layout & 0x900) == 0) ? 8u : 0u;
            rc.left += 10;
            rc.top += (int)u + 2;
            rc.right -= 6;
            rc.bottom += 2 - (int)u;
            if (df == 0x4852 && (layout & 0x80) == 0) df = 0x4850;
            if (u == 0) df |= 0x20;
            if (((*(int *)&rec_menuScreen.g_menuScreen) == 0x1a || (*(int *)&rec_menuScreen.g_menuScreen) == 0xe) && u) {   /* the Schmooze text: a see-through dark panel behind it (user 2026-12-20), easier on the eyes */
                HDC md = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, 1, 1);
                if (md && bm) { BLENDFUNCTION bf = { AC_SRC_OVER, 0, 150, 0 }; HGDIOBJ old = SelectObject(md, bm);
                    SetPixel(md, 0, 0, RGB(10, 8, 20));
                    if ((*(int *)&rec_menuScreen.g_menuScreen) == 0xe) AlphaBlend(dc, g_csLeft ? 10 : 325, rc.top - 6, 307, rc.bottom - rc.top + 8, md, 0, 0, 1, 1, bf);
                    else AlphaBlend(dc, rc.left - 8, rc.top - 6, rc.right - rc.left + 12, rc.bottom - rc.top + 8, md, 0, 0, 1, 1, bf);
                    SelectObject(md, old); }
                if (bm) DeleteObject(bm); if (md) DeleteDC(md);
            }
        }
        SetTextColor(dc, 0);
        DrawTextExA(dc, text, -1, &rc, df, NULL);
        OffsetRect(&rc, -2, -2);
        SetTextColor(dc, 0xf0ffde);
        DrawTextExA(dc, text, -1, &rc, df, NULL);
        RELEASEDC(g_screenSurface, dc);
    }
}

static void SchmoozeWhosWho(void);   /* (below: the Schmooze page's Who's Who) */
static void OfferImpactDraw(HDC dc, int yes, int x, int y, int h);   /* (below: an answer's reputation change, under the buttons) */
static int OfferFailDraw(HDC dc, int x, int y, int h);               /* (below: what failing the deal costs) */
static void OfferOutcomeDraw(HDC dc, int yes, int x, int y, int h, HFONT fSmall, int hs);   /* (below: Success / Failure under the buttons) */
static void DrawGangSymbol(HDC dc, int leader, int x, int y, int size); static int g_gsNoSharp;
/* where text position `end` of `s` lands when `s` is laid out word-wrapped `w` wide in dc's font (as DrawText's word break does: words that do not fit go to the next line;
   "\n" starts one): *line = its line (0..), *x = its distance from the line's left */
static const char *StrFind(const char *s, const char *k)   /* (strstr: the exe links no C runtime's) */
{   int n = lstrlenA(k); for (; *s; s++) { int i = 0; while (i < n && s[i] == k[i]) i++; if (i == n) return s; } return NULL; }
static void TextPosOf(HDC dc, const char *s, int end, int w, int *line, int *x)
{
    int i = 0, ln = 0, cx = 0; SIZE z;
    while (s[i] && i < end) {
        if (s[i] == '\r') { i++; continue; }
        if (s[i] == '\n') { ln++; cx = 0; i++; continue; }
        {   int j = i, sp = 0, k, ww; while (s[j] == ' ') j++;   /* (the spaces, then the word up to the next space or line break) */
            if (j > i) { GetTextExtentPoint32A(dc, s + i, j - i, &z); sp = z.cx; }
            for (k = j; s[k] && s[k] != ' ' && s[k] != '\n' && s[k] != '\r'; k++) ;
            GetTextExtentPoint32A(dc, s + j, k - j, &z); ww = z.cx;
            if (cx > 0 && cx + sp + ww > w) { ln++; cx = 0; sp = 0; }   /* (the word goes to the next line) */
            if (end <= k) { GetTextExtentPoint32A(dc, s + j, (end > j ? end : j) - j, &z); *line = ln; *x = cx + sp + z.cx; return; }
            cx += sp + ww; i = k; } }
    *line = ln; *x = cx;
}
static void CharSelectGang(int c);    /* (below: the character select page's gang symbol and name) */
static int g_schX = 8, g_schBottom = 300;   /* the Schmooze text's left edge and bottom (frame pixels): the standing panel goes under it */
static void SchMeasure(const char *text, unsigned df, unsigned layout)
{
    HDC dc; RECT m = { 0, 0, 300, 0x186 };
    if ((*(int *)&rec_menuScreen.g_menuScreen) != 0x1a || !text) return;
    if (GETDC(g_screenSurface, &dc) == 0) {
        SelectObject(dc, HelpFont(layout)); DrawTextExA(dc, (char *)text, -1, &m, 0x4c50, NULL);
        RELEASEDC(g_screenSurface, dc);
        g_schX = (df & 2) == 0 ? 8 : 316; g_schBottom = 0x7a + 8 + m.bottom + 8;
    }
}
/* ---------------------------------------------------------------------------------------------------------------- MessagePageShow */
RR_REPLACE_FAST(MessagePageShow, rr_MessagePageShow, 4);
void __fastcall rr_MessagePageShow(int item)
{
    unsigned *it = (unsigned *)item;
    if (it[9] & 0x4000) {
        int id = (int)it[2];
        int v = (&tbl_levelValues)[(unsigned)(*(unsigned char *)&rec_playerRecord.g_playerLevel) + id * 5 - 0x50];
        int unitId = 0x1b;
        if (UseMetric()) { v = (int)((double)(unsigned)v * 1.609); unitId = 0x1c; }   /* 1.609 = the double at 0x462008 */
        { char *s = FormatDecimal(&s_pctdpctcpctd, v, 10);
          sprintf(&(*(char *)&rec_menuTextBuf.g_menuTextBuf), STRTAB(0x15 + (id - 0x10)), s, STRTAB(unitId)); }
        {   /* the course length is the text's last line, after a run of blank lines that puts it on the Player / Level panel's row: one line break less lifts it clear */
            char *t = &(*(char *)&rec_menuTextBuf.g_menuTextBuf), *nl = NULL, *p;
            for (p = t; *p; p++) if (*p == '\n') nl = p;   /* the last line break */
            if (nl && nl > t && nl[-1] == '\r') nl--;
            if (nl && nl > t && nl[-1] == '\n') { char *q = nl + (*nl == '\r' ? 2 : 1); while ((*nl++ = *q++) != 0) ; } }
    }
    {   /* the Schmooze page: a rider's offer (race\arsenal.c) goes on under the quote, then "[ Yes ]   No" (the choice in brackets) or the rider's reply -
           all one text, so the sharp-text replay at the window's size (which may wrap the lines differently) keeps it together.  Where the last line is
           (frame pixels, as laid out here) goes back to arsenal.c for clicks: MenuLabelDraw's box is up to 300 wide, left at 8 (or 0x13c with DT_RIGHT
           in the style), the text from +8,+8 */
        int rr_ArsenalOffer(const char **text, const char **last, int *sel);
        void rr_ArsenalOfferPlaces(const int *line);
        const char *offer, *last; int sel;
        if ((*(int *)&rec_menuScreen.g_menuScreen) == 0x1a) {   /* (the page drawn afresh: the last rider's sharp symbols go - the shim's menupics.inc; they are named again as they are drawn) */
            static void (__stdcall *pc)(int, int, int, int); static int looked;
            if (!looked) { HMODULE hm = GetModuleHandleA("rrddraw.dll"); looked = 1; pc = hm ? (void (__stdcall *)(int, int, int, int))GetProcAddress(hm, "RR_MenuPicClear") : 0; }
            if (pc) pc(0, 0, 640, 480); }
        if (rr_ArsenalOffer(&offer, &last, &sel)) {
            static char buf[1200];
            const char *q = STRTAB(it[0xc]);
            unsigned df = it[0xd];
            HDC dc;
            sprintf(buf, "%s\n\n%s\n\n%s", q ? q : "", offer, last);   /* (quotes are a few lines; offer < 200, last < 120 characters: arsenal.c) */
            SchMeasure(buf, df, it[9] & 0xfffff6ff);
            MenuLabelDraw(g_hoverWindow, buf, df, it[9] & 0xfffff6ff);
            if (sel >= 0 && GETDC(g_screenSurface, &dc) == 0) {
                RECT m = { 0, 0, 300, 0x186 }; TEXTMETRICA tm; int x0 = ((df & 2) == 0 ? -0x134 : 0) + 0x13c + 8, y0 = 0x7a + 8, line[4];
                SelectObject(dc, HelpFont(it[9] & 0xfffff6ff));
                DrawTextExA(dc, buf, -1, &m, 0x4c50, NULL); GetTextMetricsA(dc, &tm);
                {   /* the three free lines at the end (arsenal.c): the Yes / No buttons side by side, then the picked answer's reputation change under them (user 2026-12-22 "make
                       the yes and no buttons abit more visual please it looks very text based ... side by side ... just show the impact of the current selection below") */
                    int nl = 1, h = tm.tmHeight, top, bh = h * 3 / 2 + 2, gap = 12, bw = (300 - 16 - gap) / 2, b; const char *pq;
                    for (pq = last; *pq; pq++) if (*pq == '\n') nl++;   /* (the free lines arsenal.c left: OfferLines) */
                    top = y0 + m.bottom - nl * h;   /* (five free lines; the buttons fill the text's width - user
                                                                     2026-12-22 "fully justify the yes no buttons") */
                    {   /* the target gang's symbol after its name in the offer (user 2026-12-22 "where it says the gang name it should put the symbol next to it"): in the gap of
                           non-breaking spaces arsenal.c leaves there (GANG_GAP) */
                        int rr_ArsenalOfferTarget(void); const char *rr_GangName(int leader); int tg = rr_ArsenalOfferTarget(); const char *nm = tg ? rr_GangName(tg) : NULL, *f = NULL, *o = StrFind(buf, offer ? offer : "");
                        if (nm && *nm && o) { char key[40]; wsprintfA(key, "%s\xA0", nm); f = StrFind(o, key); }
                        if (f) { int ln, lx, sz = tm.tmHeight; TextPosOf(dc, buf, (int)(f - buf) + lstrlenA(nm), 300, &ln, &lx);
                            DrawGangSymbol(dc, tg, x0 + lx + 4, y0 + ln * tm.tmHeight + (tm.tmHeight - sz) / 2, sz); } }
                    SetBkMode(dc, TRANSPARENT);
                    for (b = 0; b < 2; b++) {
                        int on = sel == b, bx = x0 + b * (bw + gap); RECT tr; HBRUSH br, ob; HPEN pn, op;
                        COLORREF fill = on ? (b ? RGB(150, 36, 28) : RGB(34, 120, 52)) : RGB(32, 32, 54), edge = on ? RGB(255, 225, 90) : RGB(100, 100, 135);
                        br = CreateSolidBrush(RGB(0, 0, 0)); pn = CreatePen(PS_NULL, 0, 0); ob = (HBRUSH)SelectObject(dc, br); op = (HPEN)SelectObject(dc, pn);
                        RoundRect(dc, bx + 2, top + 3, bx + bw + 2, top + bh + 3, 12, 12);   /* (a drop shadow) */
                        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(br); DeleteObject(pn);
                        br = CreateSolidBrush(fill); pn = CreatePen(PS_SOLID, on ? 2 : 1, edge); ob = (HBRUSH)SelectObject(dc, br); op = (HPEN)SelectObject(dc, pn);
                        RoundRect(dc, bx, top, bx + bw, top + bh, 12, 12);
                        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(br); DeleteObject(pn);
                        if (on) { HPEN hl = CreatePen(PS_SOLID, 1, b ? RGB(205, 90, 75) : RGB(90, 190, 110)); op = (HPEN)SelectObject(dc, hl);   /* (a light top edge: raised) */
                            MoveToEx(dc, bx + 7, top + 3, NULL); LineTo(dc, bx + bw - 7, top + 3); SelectObject(dc, op); DeleteObject(hl); }
                        SetTextColor(dc, on ? RGB(255, 245, 200) : RGB(150, 150, 175));
                        SetRect(&tr, bx, top, bx + bw, top + bh); DrawTextA(dc, b ? "NO" : "YES", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX); }
                    {   /* the outcome a size up from the text (user 2026-12-22 "make the impacts abit larger") */
                        LOGFONTA lf; HFONT big, of, fSm = (HFONT)GetCurrentObject(dc, OBJ_FONT); GetObjectA(fSm, sizeof lf, &lf); lf.lfHeight = lf.lfHeight * 6 / 5; if (!lf.lfHeight) lf.lfHeight = -20;
                        big = CreateFontIndirectA(&lf); of = (HFONT)SelectObject(dc, big);
                        { TEXTMETRICA t2; GetTextMetricsA(dc, &t2); OfferOutcomeDraw(dc, sel == 0, x0 + 2, top + bh + 10, t2.tmHeight, fSm, tm.tmHeight); }
                        SelectObject(dc, of); DeleteObject(big); }
                    line[0] = x0; line[1] = top; line[2] = x0 + 2 * bw + gap; line[3] = top + bh; }
                {   /* what was drawn over the offer text's box goes into the sharp-text layer's copies (the shim's textup.inc): the text stays sharp, the pictures stay */
                    static void (__stdcall *od)(HDC, int, int, int, int); static int looked;
                    if (!looked) { HMODULE hm = GetModuleHandleA("rrddraw.dll"); looked = 1; od = hm ? (void (__stdcall *)(HDC, int, int, int, int))GetProcAddress(hm, "RR_TxOverdraw") : 0; }
                    if (od) od(dc, x0 - 8, y0 - 8, x0 + 300, y0 + m.bottom + 8); }
                RELEASEDC(g_screenSurface, dc);
                rr_ArsenalOfferPlaces(line);
            }
            SchmoozeWhosWho();
            return;
        }
    }
    SchMeasure(STRTAB(it[0xc]), it[0xd], it[9] & 0xfffff6ff);
    MenuLabelDraw(g_hoverWindow, STRTAB(it[0xc]), it[0xd], it[9] & 0xfffff6ff);
    SchmoozeWhosWho();
    CharSelectGang((int)((unsigned char *)it)[4]);
}

/* a gang's colours (the shim's hdrider.inc: part 1..5 = helmet, jacket, stripes, trousers, bike as 0xRRGGBB in rgb[0..4]); the gang's colour row is its leader's number */
static int GangColours(int leader, unsigned *rgb)
{   static int (__stdcall *f)(int, unsigned *); static int looked;
    if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; f = m ? (int (__stdcall *)(int, unsigned *))GetProcAddress(m, "RR_GangColours") : 0; }
    return f && leader >= 1 && leader <= 8 ? f(leader, rgb) : 0; }
/* the leader's gang symbol, 48 x 48 premultiplied BGRA (data\mod\shop\gang_<n>.raw: int w, int h, pixels - made from the Fooocus picture, analysis\gangs), at (x, y) */
static int g_gsNoSharp;   /* (1: DrawGangSymbol draws the low-res copy only - the Schmooze offer line's symbols: the shim's sharp copy could stay over the next page) */
/* a symbol picture: data\<path> (int w, int h, premultiplied BGRA) as a DIB section; *bits its pixels */
static HBITMAP SymLoad(const char *path, int *w, int *h, unsigned **bits)
{   HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); HBITMAP b = NULL; *bits = NULL;
    if (f != INVALID_HANDLE_VALUE) { int hd[2]; DWORD n;
        if (ReadFile(f, hd, 8, &n, NULL) && n == 8 && hd[0] > 0 && hd[0] <= 256 && hd[1] > 0 && hd[1] <= 256) {
            BITMAPINFO bi; void *px = NULL; memset(&bi, 0, sizeof bi);
            bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = hd[0]; bi.bmiHeader.biHeight = -hd[1]; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
            b = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &px, NULL, 0);
            if (b && px && ReadFile(f, px, (DWORD)(hd[0] * hd[1] * 4), &n, NULL)) { *w = hd[0]; *h = hd[1]; *bits = (unsigned *)px; }
            else if (b) { DeleteObject(b); b = NULL; } }
        CloseHandle(f); }
    return b; }
/* the player's gang logo (Restroom > Gang Colours, the shim's ridercol.inc - user 2026-12-22 "customise the colour of the logo", "change the logo from a series of logos"):
   *pic 0 = his gang's own symbol, 1..20 = a generic one (data\mod\shop\logo_NN); returns its colour 0x00RRGGBB, -1 = the picture's own */
static int PlayerLogo(int *pic)
{   static int (__stdcall *fc)(void), (__stdcall *fp)(void); static int looked;
    if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; if (m) { fc = (int (__stdcall *)(void))GetProcAddress(m, "RR_LogoColour"); fp = (int (__stdcall *)(void))GetProcAddress(m, "RR_LogoPic"); } }
    *pic = fp ? fp() : 0; if (*pic < 0 || *pic > 20) *pic = 0;
    return fc ? fc() : -1; }
static void DrawGangSymbol(HDC dc, int leader, int x, int y, int size)
{   static HBITMAP bm[18]; static int tried[18], W[18], H[18]; const int big = size > 48, v = leader + (big ? 9 : 0);   /* (size > 48: gang_<n>_big.raw, 96 x 96) */
    static HBITMAP lb[2]; static int lk[2][3] = { { -1, -1, -1 }, { -1, -1, -1 } }, LW[2], LH[2];   /* the player's logo, small / big: made for (picture, colour, leader) */
    HBITMAP use = NULL; int uw = 0, uh = 0, pic = 0, col = -1; char p[MAX_PATH];
    if (leader < 1 || leader > 8) return;
    if (leader == (unsigned char)rec_playerRecord.g_playerCharacter && (*(int *)&rec_menuScreen.g_menuScreen) != 0xe) col = PlayerLogo(&pic);   /* (his own gang - not on the character select) */
    if (pic || col >= 0) {
        if (lk[big][0] != pic || lk[big][1] != col || lk[big][2] != leader) { unsigned *px; int i;
            if (lb[big]) { DeleteObject(lb[big]); lb[big] = NULL; }
            lk[big][0] = pic; lk[big][1] = col; lk[big][2] = leader;
            if (pic) wsprintfA(p, big ? "mod\\shop\\logo_%02d_big.raw" : "mod\\shop\\logo_%02d.raw", pic); else wsprintfA(p, big ? "mod\\shop\\gang_%d_big.raw" : "mod\\shop\\gang_%d.raw", leader);
            lb[big] = SymLoad(p, &LW[big], &LH[big], &px);
            if (lb[big] && px && col >= 0) for (i = 0; i < LW[big] * LH[big]; i++) { unsigned a = px[i] >> 24, c;   /* (premultiplied: out of it, recoloured, back in) */
                if (!a) continue;
                c = (((px[i] >> 16) & 255) * 255 / a) << 16 | (((px[i] >> 8) & 255) * 255 / a) << 8 | ((px[i] & 255) * 255 / a);
                c = LogoTint(c, (unsigned)col, pic != 0);
                px[i] = a << 24 | (((c >> 16) & 255) * a / 255) << 16 | (((c >> 8) & 255) * a / 255) << 8 | ((c & 255) * a / 255); } }
        use = lb[big]; uw = LW[big]; uh = LH[big]; }
    else {
        if (!tried[v]) { unsigned *px; tried[v] = 1; wsprintfA(p, big ? "mod\\shop\\gang_%d_big.raw" : "mod\\shop\\gang_%d.raw", leader); bm[v] = SymLoad(p, &W[v], &H[v], &px); }
        use = bm[v]; uw = W[v]; uh = H[v]; }
    if (use) { HDC md = CreateCompatibleDC(dc); BLENDFUNCTION bf; HGDIOBJ old;
        bf.BlendOp = AC_SRC_OVER; bf.BlendFlags = 0; bf.SourceConstantAlpha = 255; bf.AlphaFormat = AC_SRC_ALPHA;
        old = SelectObject(md, use); AlphaBlend(dc, x, y, size, size, md, 0, 0, uw, uh, bf); SelectObject(md, old); DeleteDC(md); }
    {   /* and the full picture over it at the window's resolution (user, 2026-12-20 "the icons are abit low res": the shim's menupics.inc; "#RRGGBB": recoloured there too) */
        static void (__stdcall *mp)(const char *, int, int, int, int); static int looked;
        if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; mp = m ? (void (__stdcall *)(const char *, int, int, int, int))GetProcAddress(m, "RR_MenuPic") : 0; }
        if (mp && use && !g_gsNoSharp) {
            if (pic) wsprintfA(p, "mod\\shop\\logo_%02d.png", pic); else wsprintfA(p, "mod\\shop\\gang_%d.png", leader);
            if (col >= 0) wsprintfA(p + lstrlenA(p), "#%06x", col);
            mp(p, x, y, size, size); } }   /* (the Schmooze page clears them when it is drawn again -
                                                                     RR_MenuPicClear: a small one passed the shim's "still shown" colour check on the next rider's purple page and stayed over it) */
}

/* the character select page (user 2026-12-20 "in the character selection screen can you put the symbol and name of the gang"): the highlighted character's gang - its
   symbol and name - in the top right corner, over the name's dark panel */
void rr_DrawGangSymbol(HDC dc, int leader, int x, int y, int size) { DrawGangSymbol(dc, leader, x, y, size); }   /* (ui\menu_screen.c: the track page's "out for you" line) */
/* a small icon of the menus, data\mod\shop\mod_<name>.raw and the sharp .png over it (made by analysis\shop\mods\make.py): the track page's level modifiers (user 2026-12-27) */
void rr_DrawMenuIcon(HDC dc, const char *name, int x, int y, int size)
{   static struct { char nm[16]; HBITMAP b; int w, h; } c[24]; static int n; int i; char p[MAX_PATH];
    static void (__stdcall *mp)(const char *, int, int, int, int); static int looked;
    for (i = 0; i < n && lstrcmpA(c[i].nm, name); i++) ;
    if (i == n) { unsigned *px; if (n == 24) return; n++; lstrcpynA(c[i].nm, name, 16); wsprintfA(p, "mod\\shop\\mod_%s.raw", name); c[i].b = SymLoad(p, &c[i].w, &c[i].h, &px); }
    if (!c[i].b) return;
    {   HDC md = CreateCompatibleDC(dc); BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; HGDIOBJ old = SelectObject(md, c[i].b);
        AlphaBlend(dc, x, y, size, size, md, 0, 0, c[i].w, c[i].h, bf); SelectObject(md, old); DeleteDC(md); }
    if (!looked) { HMODULE m = GetModuleHandleA("rrddraw.dll"); looked = 1; mp = m ? (void (__stdcall *)(const char *, int, int, int, int))GetProcAddress(m, "RR_MenuPic") : 0; }
    if (mp) { wsprintfA(p, "mod\\shop\\mod_%s.png", name); mp(p, x, y, size, size); }
}
static void RepText(char *b, int v); static COLORREF RepCol(int v);   /* (below, with the Who's Who) */
/* gang g's standing after it at (x, y) on a text line h tall in the selected font: its symbol, then the number it ends on, in its colour (user 2027-01-02 "just put the end result not the before
   and after value for each gang"; it was "-3 -> -2" with an arrow since 2026-12-22).  Returns the x after it */
static int RepChangeDraw(HDC dc, int x, int y, int h, int g, int v1)
{
    int sz = h + 2; char s[24]; SIZE z;   /* (the symbol a little taller than the digits) */
    if (v1 > 10) v1 = 10; if (v1 < -10) v1 = -10;
    DrawGangSymbol(dc, g, x, y + (h - sz) / 2, sz); x += sz + 4;
    RepText(s, v1); SetTextColor(dc, RepCol(v1)); TextOutA(dc, x, y, s, lstrlenA(s)); GetTextExtentPoint32A(dc, s, lstrlenA(s), &z);
    return x + z.cx + 14;
}
static int TextAt(HDC dc, int x, int y, const char *s, COLORREF c) { SIZE z; SetTextColor(dc, c); TextOutA(dc, x, y, s, lstrlenA(s)); GetTextExtentPoint32A(dc, s, lstrlenA(s), &z); return x + z.cx; }
/* what answer `yes` does to the reputation, drawn at (x, y) on a text line h tall in the selected font, under the buttons (user 2026-12-22 "put the reputation impacts near the
   buttons", "just show the impact of the current selection below"): each gang changed - RepChangeDraw; "max - better deal" when the one asking is at the top already,
   "no change" when the answer changes nothing */
static void OfferImpactDraw(HDC dc, int yes, int x, int y, int h)
{
    int rr_ArsenalOfferImpactParts(int yes, int *a, int *da, int *b, int *db, int *top), rr_Rep(int c);
    int ga, da, gb, db, top, k2;
    if (!rr_ArsenalOfferImpactParts(yes, &ga, &da, &gb, &db, &top)) return;
    if (!da && !db) { TextAt(dc, x, y, "no change", RGB(170, 170, 185)); return; }
    for (k2 = 0; k2 < 2; k2++) { int g = k2 ? gb : ga, d = k2 ? db : da; if (!d || g < 1 || g > 8) continue;
        if (!k2 && top) { int sz = h + 2; g_gsNoSharp = 1; DrawGangSymbol(dc, g, x, y + (h - sz) / 2, sz); g_gsNoSharp = 0; x = TextAt(dc, x + sz + 4, y, "max - better deal", RGB(120, 230, 140)) + 12; continue; }
        x = RepChangeDraw(dc, x, y, h, g, rr_Rep(g) + d); }
}
/* the accepted deal's failure (user 2026-12-22 "it should show the impact of failing the offer too"), at (x, y), h tall: a bounty - "If you fail:" the one asking's standing
   after accepting -> one less, and the money owed; a knockout deal - "If you fail: no pay", and touching the one asking's gang: his standing -> two less.  Returns 1 if drawn */
static int OfferFailDraw(HDC dc, int x, int y, int h) { (void)dc; (void)x; (void)y; (void)h; return 0; }   /* (replaced by OfferOutcomeDraw) */
/* the picked answer's outcome under the buttons (user 2026-12-22 "Do Success: <Impacts>  Failure: <Impacts>"), from (x, y) down, lines h tall in the selected font (the money line
   in font fSmall, hs tall): Yes on a deal - "Success:" each gang's standing now -> after the job is done (the one asking: +1 for taking it, +2 for doing it; the target: -1),
   "Failure:" now -> after it went wrong (a bounty: +1 - 1 and the money owed; a knockout deal: +1 and no pay), a knockout deal's "Hit their gang:" (+1 - 2, the deal off);
   Yes on a sale - "Deal:" its +1; No - "No change" */
static void OfferOutcomeDraw(HDC dc, int yes, int x, int y, int h, HFONT fSmall, int hs)
{
    int rr_ArsenalOfferImpactParts(int yes, int *a, int *da, int *b, int *db, int *top), rr_ArsenalOfferFail(int *by, int *dWin, int *dFail, int *money, int *dForfeit), rr_Rep(int c);
    int ga, da, gb, db, top, by, dw, df, money, dff, k, lx = x, labW; char s[48]; SIZE z; HGDIOBJ of;
    if (!rr_ArsenalOfferImpactParts(yes, &ga, &da, &gb, &db, &top)) return;
    if (!yes || (!da && !db)) { TextAt(dc, x, y, "No change", RGB(170, 170, 185)); return; }
    k = rr_ArsenalOfferFail(&by, &dw, &df, &money, &dff);
    GetTextExtentPoint32A(dc, "Success:", 8, &z); labW = z.cx + 10; x = lx + labW;   /* (the gangs in a column after the widest label) */
    TextAt(dc, lx, y, k ? "Success:" : "Deal:", RGB(120, 230, 140));
    if (ga >= 1 && ga <= 8) x = RepChangeDraw(dc, x, y, h, ga, rr_Rep(ga) + da + dw);
    if (db && gb >= 1 && gb <= 8) RepChangeDraw(dc, x, y, h, gb, rr_Rep(gb) + db);
    if (!k) return;
    y += h + 6; x = lx + labW;
    TextAt(dc, lx, y, "Failure:", RGB(240, 110, 95));
    if (ga >= 1 && ga <= 8) x = RepChangeDraw(dc, x, y, h, ga, rr_Rep(ga) + da + df);
    if (db && gb >= 1 && gb <= 8) RepChangeDraw(dc, x, y, h, gb, rr_Rep(gb) + db);
    y += h + 2; of = SelectObject(dc, fSmall);
    if (k == 1) wsprintfA(s, "and you pay $%d", money); else lstrcpyA(s, "and no pay");
    TextAt(dc, lx + labW, y, s, RGB(240, 110, 95)); SelectObject(dc, of);
    if (k == 5) { y += hs + 6; x = TextAt(dc, lx, y, "Hit their gang:", RGB(240, 110, 95)) + 10;   /* (the deal off) */
        if (ga >= 1 && ga <= 8) RepChangeDraw(dc, x, y, h, ga, rr_Rep(ga) + da + dff); }
    (void)top;
}
static void CharSelectGang(int c)
{
    static HFONT fG; HDC dc; const char *gn; RECT r; int k;
    const char *rr_GangName(int leader);
    if ((*(int *)&rec_menuScreen.g_menuScreen) != 0xe || c < 1 || c > 8) return;   /* (screen 0xe: the character list, item byte +4 = the character) */
    gn = rr_GangName(c);
    if (!fG) fG = CreateFontA(15, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    if (GETDC(g_screenSurface, &dc) != 0) return;
    SetBkMode(dc, TRANSPARENT);
    {   /* the group under the text (user 2026-12-20): the symbol with the gang's name below it on the left, the starting relationships beside them, one translucent panel.
           Friends and rivals are their gangs' symbols, each with the reputation it starts at (race\rules.c rr_LeaderRel, applied by rr_RepStart when he is picked) - not their
           names (user 2026-12-22 "replace all the friends / enemies mention of the leader name with the actual symbol instead ... it should just have the number indicator next
           to it depending on the reputation") */
        static HFONT fR, fV; int rr_LeaderRel(int c, int o);
        int PX = g_csLeft ? 10 : 325, INS = g_csLeft ? 23 : 15, PY = g_csBottom + 10, RX = PX + 90 + INS, PR = PX + 303;
        if (!fR) fR = CreateFontA(13, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
        if (!fV) fV = CreateFontA(14, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
        {   const int IS = 22, CW = 46, LW = 54;   /* (a symbol, its number beside it: one cell; the label's width) */
            int fr[8], ri[8], nf = 0, nr = 0, i, perRow = (PR - RX - LW) / CW, yF = PY + 28, yR, rowsF, rowsR; RECT pb = { PX, PY, PX + 307, PY + 122 };
            HDC md = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, 1, 1);
            if (perRow < 1) perRow = 1;
            for (i = 1; i <= 8; i++) { int v = rr_LeaderRel(c, i); if (v > 0) fr[nf++] = i; else if (v < 0) ri[nr++] = i; }
            rowsF = nf ? (nf + perRow - 1) / perRow : 1; rowsR = nr ? (nr + perRow - 1) / perRow : 1;
            yR = yF + rowsF * (IS + 2) + 4;
            pb.bottom = yR + rowsR * (IS + 2) + 26 > PY + 122 ? yR + rowsR * (IS + 2) + 26 : PY + 122;
            if (md && bm) { BLENDFUNCTION bf = { AC_SRC_OVER, 0, 150, 0 }; HGDIOBJ old = SelectObject(md, bm); SetPixel(md, 0, 0, RGB(10, 8, 20));
                AlphaBlend(dc, pb.left, pb.top, pb.right - pb.left, pb.bottom - pb.top, md, 0, 0, 1, 1, bf); SelectObject(md, old); }
            if (bm) DeleteObject(bm); if (md) DeleteDC(md);
            DrawGangSymbol(dc, c, PX + INS, PY + 8, 72);   /* (his own symbol, then the gang's name right under it) */
            for (k = 0; k < 2; k++) { int o = 1 - k;
                {   SIZE gz; SelectObject(dc, fG); GetTextExtentPoint32A(dc, gn, lstrlenA(gn), &gz); if (gz.cx > 100) SelectObject(dc, fR); }   /* (a long name in the smaller font, not cut) */
                SetTextColor(dc, k ? RGB(255, 170, 80) : 0); SetRect(&r, PX + INS - 14 + o, PY + 84 + o, PX + INS + 86 + o, PY + 106); DrawTextA(dc, gn, -1, &r, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
                SelectObject(dc, fR);
                SetTextColor(dc, k ? RGB(255, 150, 60) : 0); SetRect(&r, RX + o, PY + 8 + o, PR, PY + 26); DrawTextA(dc, "Starting relationships", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                SetTextColor(dc, k ? RGB(130, 235, 120) : 0); SetRect(&r, RX + o, yF + 4 + o, RX + LW, yF + IS); DrawTextA(dc, "Friends", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                SetTextColor(dc, k ? RGB(255, 100, 80) : 0); SetRect(&r, RX + o, yR + 4 + o, RX + LW, yR + IS); DrawTextA(dc, "Rivals", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                if (!nf) { SetTextColor(dc, k ? RGB(160, 160, 175) : 0); SetRect(&r, RX + LW + o, yF + 4 + o, PR, yF + IS); DrawTextA(dc, "-", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX); }
                if (!nr) { SetTextColor(dc, k ? RGB(160, 160, 175) : 0); SetRect(&r, RX + LW + o, yR + 4 + o, PR, yR + IS); DrawTextA(dc, "-", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX); }
                SelectObject(dc, fV);
                for (i = 0; i < nf + nr; i++) { int g = i < nf ? fr[i] : ri[i - nf], j = i < nf ? i : i - nf, y0 = i < nf ? yF : yR, x = RX + LW + (j % perRow) * CW, y = y0 + (j / perRow) * (IS + 2), v = rr_LeaderRel(c, g); char vb[8];
                    RepText(vb, v); SetTextColor(dc, k ? RepCol(v) : 0); SetRect(&r, x + IS + 2 + o, y + 4 + o, x + CW, y + IS); DrawTextA(dc, vb, -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                    if (k) DrawGangSymbol(dc, g, x, y, IS); } }
            {   unsigned col[5]; if (GangColours(c, col)) {   /* the gang's three main colours (jacket, helmet, bike) just below the rivals, one swatch each */
                static const int part[3] = { 1, 0, 4 }; int yS = yR + rowsR * (IS + 2) + 4, j; HBRUSH frb = CreateSolidBrush(RGB(10, 8, 20));
                SelectObject(dc, fR); SetTextColor(dc, RGB(235, 235, 235)); SetRect(&r, RX, yS - 1, RX + 62, yS + 15); DrawTextA(dc, "Colours:", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                for (j = 0; j < 3; j++) { RECT sw; HBRUSH b = CreateSolidBrush(RGB(col[part[j]] >> 16 & 255, col[part[j]] >> 8 & 255, col[part[j]] & 255));
                    SetRect(&sw, RX + 62 + j * 30, yS, RX + 62 + j * 30 + 26, yS + 14); FillRect(dc, &sw, b); FrameRect(dc, &sw, frb); DeleteObject(b); }
                DeleteObject(frb); } } }
    }
    RELEASEDC(g_screenSurface, dc);
}

/* one accepted offer in symbols at (x, y), a row h tall: "Bounty [target] $500", "Knock out 2 [target] $300", "Crash 3 $900", "Chaos 4 $1500", then with `from` the gang that pays.
   i = race\\arsenal.c rr_ArsenalAcceptedParts' (0..ACC_N-1).  The x after it, 0 = no such offer */
#define ACC_N 4
int rr_ArsenalAcceptedParts(int i, int *target, int *n, int *reward, int *by);
static void DrawGangSymbol(HDC dc, int leader, int x, int y, int size);
static int AcceptedDraw(HDC dc, int i, int x, int y, int h, HFONT f, HFONT fSm, int from)
{
    static const char *const nm[ACC_N] = { "Bounty", "Knock out %d", "Crash %d", "Chaos %d" }; int tg, n, rw, by, ty; char mt[24]; SIZE z;
    if (!rr_ArsenalAcceptedParts(i, &tg, &n, &rw, &by)) return 0;
    SelectObject(dc, f); wsprintfA(mt, nm[i], n); GetTextExtentPoint32A(dc, mt, lstrlenA(mt), &z); ty = y + (h - z.cy) / 2;
    SetTextColor(dc, RGB(255, 215, 120)); TextOutA(dc, x, ty, mt, lstrlenA(mt)); x += z.cx + 4;
    if (tg) { DrawGangSymbol(dc, tg, x, y, h); x += h + 4; }
    wsprintfA(mt, "$%d", rw); SetTextColor(dc, RGB(120, 230, 140)); TextOutA(dc, x, ty, mt, lstrlenA(mt)); GetTextExtentPoint32A(dc, mt, lstrlenA(mt), &z); x += z.cx;
    if (from) { SelectObject(dc, fSm); GetTextExtentPoint32A(dc, "from", 4, &z); SetTextColor(dc, RGB(170, 170, 190)); TextOutA(dc, x + 6, y + (h - z.cy) / 2, "from", 4); x += 6 + z.cx + 5;
        DrawGangSymbol(dc, by, x, y, h); x += h; }
    return x;
}
/* the Schmooze page's Who's Who (user, 2026-12-04: "in the schmooze area can you show rivals and dispositions with all the main characters"): along the
   bottom of the page, the eight characters - each one's mood towards the player (the page's own F / N / H, menu_pages.c rr_SchmoozeInfo) in its colour, and
   the character it has it in for (its table row's own lines); the bounty (race\arsenal.c) marked.  Drawn after the page's text, on the frame */
int rr_SchmoozeInfo(int c, int *a, int *b, int *qa, int *qb);
int rr_ArsenalBounty(int *by);   /* race\arsenal.c: the bounty's target (0 none), *by who pays */
char * __fastcall rr_CharacterNameOf(unsigned char slot);
/* the reputation (-10 .. +10, race\rules.c) as shown everywhere (user 2026-12-21: "+1 or -5 / Colour code it"): "+3", "-5", "0"; green for good, red for bad, the stronger
   the further from 0, grey at 0 (the shim's HUD: hdhud.inc HhRepCol - the same colours) */
static void RepText(char *b, int v) { if (v) wsprintfA(b, "%s%d", v > 0 ? "+" : "", v); else lstrcpyA(b, "0"); }
static COLORREF RepCol(int v)
{   int k = v < 0 ? -v : v; if (k > 10) k = 10;
    if (!v) return RGB(200, 200, 205);
    return v > 0 ? RGB(190 - 10 * k, 215 + 3 * k, 170 - 9 * k) : RGB(245 + k, 175 - 11 * k, 160 - 10 * k); }
static void SchmoozeWhosWho(void)
{
    static HFONT fN, fS; HDC dc; int c, bounty, by = 0;
    static const char *const mood[3] = { "Friendly", "Neutral", "Hates you" };
    static const COLORREF mc[3] = { RGB(120, 235, 110), RGB(225, 225, 210), RGB(255, 90, 70) };
    if ((*(int *)&rec_menuScreen.g_menuScreen) != 0x1a) return;
    bounty = rr_ArsenalBounty(&by);
    {   static int lg = -1; static char path[MAX_PATH];   /* (test switch RR_WHOSWHO_LOG=<file>: each character's mood and its two table lines, once) */
        if (lg < 0) lg = GetEnvironmentVariableA("RR_WHOSWHO_LOG", path, sizeof path) > 0;
        if (lg) { HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL); DWORD n;
            if (h != INVALID_HANDLE_VALUE) { for (c = 1; c <= 8; c++) { static char ln[1400]; int a, b, qa, qb, t = rr_SchmoozeInfo(c, &a, &b, &qa, &qb);
                sprintf(ln, "%d %s mood %c | a %d (%s) \"%.500s\" | b %d (%s) \"%.500s\"\r\n", c, rr_CharacterNameOf((unsigned char)c), "FNH"[t >= 0 && t <= 2 ? t : 1], a,
                        a >= 1 && a <= 8 ? rr_CharacterNameOf((unsigned char)a) : "-", qa > 0 && STRTAB(qa) ? STRTAB(qa) : "", b, b >= 1 && b <= 8 ? rr_CharacterNameOf((unsigned char)b) : "-",
                        qb > 0 && STRTAB(qb) ? STRTAB(qb) : "");
                WriteFile(h, ln, (DWORD)lstrlenA(ln), &n, NULL);
                {   int rr_SchmoozeLine(int c, int which, int tag); int w, tg;
                    for (w = 2; w < 4; w++) for (tg = 0; tg < 3; tg++) { int id = rr_SchmoozeLine(c, w, tg);
                        sprintf(ln, "    %s %c: \"%.500s\"\r\n", w == 2 ? "a" : "b", "FNH"[tg], id > 0 && STRTAB(id) ? STRTAB(id) : ""); WriteFile(h, ln, (DWORD)lstrlenA(ln), &n, NULL); } } }
            CloseHandle(h); } lg = 0; } }
    if (!fN) { fN = CreateFontA(16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
               fS = CreateFontA(13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial"); }
    if (GETDC(g_screenSurface, &dc) != 0) return;
    SetBkMode(dc, TRANSPARENT);
    {   /* a strip along the page's top: the offers he has taken already (user 2027-01-02 "it should also show the currently accepted offers"; they were on the Klub's own page only) */
        RECT s = { 8, 4, 632, 32 }, r; HBRUSH br = CreateSolidBrush(RGB(14, 12, 24)), ln = CreateSolidBrush(RGB(120, 100, 60)); int i, x, any = 0;
        FillRect(dc, &s, br); FrameRect(dc, &s, ln); DeleteObject(br); DeleteObject(ln);
        SelectObject(dc, fN); SetTextColor(dc, RGB(255, 150, 60)); SetRect(&r, s.left + 8, s.top, s.left + 90, s.bottom); DrawTextA(dc, "Accepted", -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX); x = s.left + 84;
        for (i = 0; i < ACC_N; i++) { int e = AcceptedDraw(dc, i, x, s.top + 4, 20, fN, fS, 0); if (e) { x = e + 12; any = 1; } }
        if (!any) { SelectObject(dc, fS); SetTextColor(dc, RGB(150, 150, 170)); SetRect(&r, x, s.top, s.right, s.bottom); DrawTextA(dc, "no offers yet", -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX); } }
    /* a panel at the top right (user, 2026-12-04: "put it at the right of the screen please and just show their standing towards you"): a title, then one row a
       character - the name left, its standing towards the player right, in its colour */
    {   /* (user 2026-12-20: only the one talking, with their gang's name beside it, below the text - not at the top right) */
        int rr_ArsenalSchmoozeWho(void); const char *rr_GangName(int leader); int rr_ArsenalOfferImpact(char *out, int n);
        const int X0 = g_schX, X1 = g_schX + 300, RH = 22, who = rr_ArsenalSchmoozeWho();
        const int hasImp = 0; (void)rr_ArsenalOfferImpact;   /* (the impact row moved next to the Yes / No buttons - user 2026-12-22) */
        int PH = 26 + 48 + (hasImp ? 22 : 0) + 6;
        int Y0 = 0x7a - PH - 6; int Y1; RECT box, r; int k;   /* (above the text box - user 2026-12-22 "move the standing box at the top of the text"; was under it, at g_schBottom) */
        if (Y0 < 4) Y0 = 4;
        Y1 = Y0 + PH; box.left = X0; box.top = Y0; box.right = X1; box.bottom = Y1;
        {   HBRUSH br = CreateSolidBrush(RGB(14, 12, 24)), ln = CreateSolidBrush(RGB(120, 100, 60));
            FillRect(dc, &box, br); FrameRect(dc, &box, ln); DeleteObject(br); DeleteObject(ln); }
        SelectObject(dc, fN); SetTextColor(dc, RGB(255, 150, 60)); SetRect(&r, X0 + 8, Y0 + 5, X1 - 6, Y0 + 24); DrawTextA(dc, "Standing with you", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        {   /* the gang's primary colours (its leader's colour scheme: the jacket, the helmet, the bike), top right */
            unsigned rgb[5]; int i;
            if (GangColours(who, rgb)) { static const int part[3] = { 1, 0, 4 };
                SelectObject(dc, fS); SetTextColor(dc, RGB(190, 190, 205)); SetRect(&r, X0 + 120, Y0 + 7, X1 - 8 - 3 * 20 - 4, Y0 + 24); DrawTextA(dc, "Colours", -1, &r, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                for (i = 0; i < 3; i++) { unsigned v = rgb[part[i]]; RECT sw; HBRUSH sb = CreateSolidBrush(RGB((v >> 16) & 255, (v >> 8) & 255, v & 255)), fb = CreateSolidBrush(RGB(230, 230, 240));
                    sw.left = X1 - 8 - (3 - i) * 20 + 4; sw.top = Y0 + 6; sw.right = sw.left + 16; sw.bottom = sw.top + 16; FillRect(dc, &sw, sb); FrameRect(dc, &sw, fb); DeleteObject(sb); DeleteObject(fb); } } }
        for (c = 1; c <= 8; c++) {
            int a, b, qa, qb, t, y = Y0 + 28, you = c == (unsigned char)rec_playerRecord.g_playerCharacter, repOn = 0, repV = 0;
            char lm[40];
            if (c != who) continue;
            t = rr_SchmoozeInfo(c, &a, &b, &qa, &qb);
            if (t < 0 || t > 2) t = 1;
            sprintf(lm, "%s", you ? "(you)" : c == bounty ? "Bounty" : mood[t]);
            {   /* the reputation (race\rules.c, Game Options > Reputation - user 2026-12-20 "Players can piss off their opponents reputation wise which is seen in schmooze"):
                   its number after the mood; 25 either way decides the mood */
                int rr_RepShown(void), rr_Rep(int c);
                if (!you && c != bounty && rr_RepShown()) { repV = rr_Rep(c); RepText(lm, repV); repOn = 1; } }   /* (just the number, coloured: user 2026-12-21 "instead of doing neutral, enemy, friend ... +1 or -5") */
            for (k = 0; k < 2; k++) {   /* a black shadow, then the colour */
                int o = 1 - k; const char *nm = rr_CharacterNameOf((unsigned char)c);
                SelectObject(dc, fN); SetTextColor(dc, k ? RGB(240, 240, 255) : 0);
                SetRect(&r, X0 + 62 + o, y + 4 + o, X1 - 96, y + 4 + RH); DrawTextA(dc, nm, -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                SelectObject(dc, fS); SetTextColor(dc, k ? RGB(255, 170, 80) : 0);   /* (the gang, under the name) */
                SetRect(&r, X0 + 62 + o, y + 26 + o, X1 - 8, y + 44); DrawTextA(dc, rr_GangName(c), -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
                SelectObject(dc, repOn ? fN : fS); SetTextColor(dc, k ? (you ? RGB(170, 170, 190) : c == bounty ? RGB(255, 200, 60) : repOn ? RepCol(repV) : mc[t]) : 0);
                SetRect(&r, X1 - 100 + o, y + 7 + o, X1 - 8, y + 4 + RH); DrawTextA(dc, lm, -1, &r, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX); }
            DrawGangSymbol(dc, c, X0 + 8, y, 48);   /* (the leader's symbol) */
            /* (the answers' reputation changes are beside the Yes / No buttons now: OfferImpactDraw, from rr_MessagePageShow) */ } }
    RELEASEDC(g_screenSurface, dc);
}

/* Der Panzer Klub's own page (screen 0x19, not the Schmooze page - user 2026-12-20) */
static void KlubInfoPanel(void)
{
    static HFONT fN, fS; HDC dc; int c;
    if ((*(int *)&rec_menuScreen.g_menuScreen) != 0x19) return;
    if (!fN) { fN = CreateFontA(16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
               fS = CreateFontA(13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial"); }
    if (GETDC(g_screenSurface, &dc) != 0) return;
    SetBkMode(dc, TRANSPARENT);
    {   /* the top right panel (user 2026-12-20: "show which offers are currently active ... and show all my reputation standing on the top right"): the offers still open, then
           every character's reputation with the player */
        int rr_RepShown(void), rr_Rep(int c); const char *rr_GangName(int leader);
        const int PX1 = 636, PW = 232, PX0 = PX1 - PW, RH2 = 23;
        int nOff = 0, i, y, PHt; RECT box, r; HBRUSH br, ln;
        PHt = 22 + 4 * RH2 + 8 + (rr_RepShown() ? 22 + 2 * 30 : 0) + 6;   /* (a fixed height: a panel that shrank would leave the rows of the old one behind) */
        box.left = PX0; box.top = 6; box.right = PX1; box.bottom = 6 + PHt;
        br = CreateSolidBrush(RGB(14, 12, 24)); ln = CreateSolidBrush(RGB(120, 100, 60)); FillRect(dc, &box, br); FrameRect(dc, &box, ln); DeleteObject(br); DeleteObject(ln);
        y = 10; SelectObject(dc, fN); SetTextColor(dc, RGB(255, 150, 60)); SetRect(&r, PX0 + 8, y, PX1 - 6, y + 18); DrawTextA(dc, "Accepted offers", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX); y += 22;
        for (i = 0; i < ACC_N; i++) if (AcceptedDraw(dc, i, PX0 + 8, y, 21, fN, fS, 1)) { y += RH2; nOff++; }   /* one row each, in symbols (user 2026-12-22 "use the symbols to simplify the message") */
        SelectObject(dc, fS);
        if (!nOff) { SetTextColor(dc, RGB(150, 150, 170)); SetRect(&r, PX0 + 8, y, PX1 - 6, y + RH2); DrawTextA(dc, "none", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX); }
        if (rr_RepShown()) {
            y = 10 + 22 + 4 * RH2 + 8; SelectObject(dc, fN); SetTextColor(dc, RGB(255, 150, 60)); SetRect(&r, PX0 + 8, y, PX1 - 6, y + 18); DrawTextA(dc, "Reputation", -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX); y += 22;
            {   /* each gang's symbol with the reputation beside it, four to a row - no names (user 2026-12-22 "replace all the friends / enemies mention of the leader name
                   with the actual symbol ... that also includes the der panzer club listing. it should just have the number indicator next to it"); the player's own gang left out */
                int n = 0; SelectObject(dc, fN);
                for (c = 1; c <= 8; c++) { char vb[8]; int v = rr_Rep(c), x, yy;   /* (all 8 in an even grid, the player's own "-": user 2026-12-22) */
                    x = PX0 + 8 + (n % 4) * 56; yy = y + (n / 4) * 30; n++;
                    DrawGangSymbol(dc, c, x, yy, 26); RepText(vb, v);
                    if (c == (unsigned char)rec_playerRecord.g_playerCharacter) { lstrcpyA(vb, "You"); v = 0; }   /* (user 2026-12-22 "replace - with You") */
                    SetTextColor(dc, 0); SetRect(&r, x + 29, yy + 6, x + 56, yy + 26); DrawTextA(dc, vb, -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                    SetTextColor(dc, RepCol(v)); SetRect(&r, x + 28, yy + 5, x + 56, yy + 25); DrawTextA(dc, vb, -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX); }
                SelectObject(dc, fS); } }
        {   /* symbols drawn beside text: into the sharp-text layer's copies (the shim's textup.inc), so the text stays sharp */
            static void (__stdcall *od)(HDC, int, int, int, int); static int looked;
            if (!looked) { HMODULE hm = GetModuleHandleA("rrddraw.dll"); looked = 1; od = hm ? (void (__stdcall *)(HDC, int, int, int, int))GetProcAddress(hm, "RR_TxOverdraw") : 0; }
            if (od) od(dc, box.left, box.top, box.right, box.bottom); } }
    RELEASEDC(g_screenSurface, dc);
}

/* ---------------------------------------------------------------------------------------------------------------- MenuItemDraw */
/* Olley's: the player's own bike marked in the shop (user, 2026-12-28 "in the bike shop it should show which bike you own"): 1 the bike's own item on its class's page, 2 its class on the page before */
static int ShopOwned(const unsigned *it)
{
    unsigned b = (unsigned char)rec_playerRecord.g_playerBike;   /* 0 .. 4 the Rats, 5 .. 9 the Supers, 10 .. 14 the Sports */
    if ((it[9] & 0x2000) != 0 && it[0xc] >= 0x80 && it[0xc] <= 0x8e) return KeyToControl((int)it[0xc]) == b;
    return (it[2] == 0x3a && b < 5) || (it[2] == 0x3e && b >= 5 && b < 10) || (it[2] == 0x3c && b >= 10 && b < 15) ? 2 : 0;
}
static void ShopOwnedTag(HWND hwnd, HDC dc, const char *label)   /* OWNED, green as in Hurt Hardware, after the item's name (rr_MenuTextDraw's place and font) */
{
    RECT rc; SIZE sz; int k;
    if (label == NULL) return;
    GetWindowRect(hwnd, &rc); SelectObject(dc, g_fontText); SetBkMode(dc, 1);
    if (*label == (*(char *)&rec_Controls.g_keyTextPrefix)) label++;
    GetTextExtentPoint32A(dc, label, lstrlenA(label), &sz);
    rc.left += 0x19 + sz.cx + 9; rc.top += 2;
    for (k = 0; k < 2; k++) { SetTextColor(dc, k ? RGB(140, 235, 120) : 0); DrawTextExA(dc, "OWNED", -1, &rc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP, NULL); OffsetRect(&rc, -2, -2); }
}

RR_REPLACE_FAST(MenuItemDraw, rr_MenuItemDraw, 8);
void rr_TestTick(void);   /* src\test\test_switches.c: the menus redraw items constantly, a convenient place for the test switches (RR_CASH) */
void __fastcall rr_MenuItemDraw(unsigned *it, unsigned *it2)
{
    HDC dc;
    COLORREF col;
    unsigned flags;
    unsigned char step;

    if (GetCurrentThreadId() != g_perfTimer.g_mainThreadId) { PostMessageA(g_mainWindow, 0x400, (WPARAM)it, (LPARAM)it2); return; }
    rr_TestTick();
    if (it == NULL) return;
    KlubInfoPanel();
    if ((char *)it == &rec_keyBindings.tbl_keyBindings - 0x2a8) *((char *)it + 0x28) = 0;   /* also the "Joystick defaults" item of Configure Input (0x465d10): there is no winmm joystick any more, game controllers are handled by the shim */   /* network play is off: the Mano-A-Mano item of the Game Mode page (0x473668) stays disabled (greyed, skipped by the cursor) */
    flags = it[9];
    if ((flags & 0x20) == 0) WindowInvalidate((HWND)it[0], g_surfaceB, NULL);
    else if (it[2] != 0) WindowInvalidate((HWND)it[0], g_surfaceA, NULL);

    if (*(char *)(it + 10) == 0) {
        col = ((flags & 0x40) == 0 ? 0xffafa0c2u : 0u) + 0xf0ffde;
    } else if (it2 != it && (flags & 0x10000) == 0) {
        if ((flags & 0x40000) == 0) col = ((flags & 0x80000) == 0 ? 0x505f3eu : 0u) + 0xa0a0a0;
        else col = 0x3264ff;
    } else {
        unsigned f2;
        { void rr_ContinueCard(void *it); rr_ContinueCard(it); }   /* (Game Mode > Continue highlighted: the last save's card - game_mode.c) */
        if ((it[9] & 1) != 0) MenuTextDrawId((int)it[2], it[0xd]);
        else if ((it[9] & 2) != 0) MenuTextDrawId((int)it[0xc], it[0xd]);
        if ((it[9] & 0x2000) != 0) {
            char buf[32]; unsigned char b = KeyToControl((int)it[0xc]);
            if (ShopOwned(it) == 1) lstrcpyA(buf, "You own this bike");
            else sprintf(buf, STRTAB(0x27c / 4), (&tbl_bikePrices)[b]);
            MenuLabelDraw(g_hoverWindow, buf, 0x4850, 0x2004);
            g_statusHotkey = 1;
        }
        if ((it[9] & 4) == 0) {
            if (g_statusHotkey != 0 && (it[9] & 0x10) == 0) { WindowInvalidate(g_hoverWindow, g_surfaceA, NULL); g_statusHotkey = 0; }
        } else {
            MessagePageShow((int)it);
            g_statusHotkey = 1;
        }
        f2 = it[9] & 0x20f00;
        if (f2 == 0 || (it[9] & 0x20000) != 0) {
            if (g_itemHotkey != 0) { WindowInvalidate(g_statusWindow, g_surfaceA, NULL); g_itemHotkey = 0; }
        } else {
            StatusLineFormat(f2);
            g_itemHotkey = 1;
        }
        col = (it[2] == 0xb8 ? 0x7f1e1eu : 0u) + 0x80e1e1;
    }
    if (GETDC(g_screenSurface, &dc) == 0) {
        rr_MenuTextDraw((HWND)it[0], dc, col, *(char **)(g_configBlock + it[2] * 4));
        if (ShopOwned(it)) ShopOwnedTag((HWND)it[0], dc, *(char **)(g_configBlock + it[2] * 4));
        RELEASEDC(g_screenSurface, dc);
    }
    step = (it[2] == 0xef) ? 8 : (it[2] == 0x177) ? 4 : 2;
    CreditKeysAdd(step);
    if (*(char *)(it + 10) != 0 && (it[9] & 0x10000) != 0) { WindowPaint(g_mainWindow); ControlRowRebind((int)it); }
}
