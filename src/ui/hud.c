/* ui\hud.c - functions of the original's code range 0x446880-0x447b80,
   regrouped from the hand ports (port_small12.c, port_small14.c, port_small10.c, port_small6.c, port_small11.c, port_small5.c, port_small4.c, port_small7.c, port_hudtext.c, port_small3.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"
#include "../race/rider_slots.h"

RR_DATA(char, tbl_playerSlots);   /* the eight 32-byte player slots */
RR_DATA(int,           g_playerRider);
RR_DATA(char,          g_paused);
RR_DATA(char,          s_pct02dpctcpctd);
RR_DATA(char,          g_chatState);
RR_DATA(char,          s_pcts_4);
RR_DATA(char,          s_pct3dK_pctd_pctd);
RR_DATA(char,          s_pcts_pcts_3);
RR_DATA(char,          s_pcts_pct3dK_pctd_pctd);
RR_DATA(char,          s_pcts_pcts_4);
RR_DATA(char,          s_pcts_pct3dK_pctd_pctd_2);
RR_DATA(char,          s_pctd_pctd_2);
RR_DATA(char,          s_hudFmtA);
RR_DATA(char,          s_hudFmtB);
RR_DATA(char,          s_pctdpctcpct03d);
RR_DATA(int,           g_configBlock);
RR_DATA(unsigned char, g_hiResRace);
RR_DATA(char,          g_windowed);
RR_DATA(int,           g_fbOffsetX);
RR_DATA(int,           g_fbOffsetY);
RR_DATA(int,           g_frameWidth);
RR_DATA(int,           g_frameHeight);
RR_DATA(char,          g_opponentList);
RR_DATA(char,          g_raceRunning);
RR_DATA(int,           g_frameRateSet);
RR_DATA(int *,         g_frameSurface);
RR_DATA(HPEN,          tbl_hudPens);
RR_DATA(char,          g_hudMessage);
RR_DATA(char,          g_hudRiderName);
RR_DATA(int,           g_hudHeading);
RR_DATA(int,           g_hudSpeed);
RR_DATA(int,           g_hudSpeedFrac);
RR_DATA(char,          g_hudLap);
RR_DATA(char,          g_hudPosition);
RR_DATA(unsigned char, g_hudFlashTick);
RR_DATA(char,          g_hudBarA);
RR_DATA(char,          g_hudBarB);
RR_DATA(char,          g_hudBarC);
RR_DATA(int,           g_hudShadow);
RR_DATA(int,           g_nearestObj);
RR_DATA(int,           g_nearestDist);
RR_DATA(HGDIOBJ,       g_fontBig);
RR_DATA(HGDIOBJ,       g_fontSymbols);
RR_DATA(HGDIOBJ,       g_fontCourierSmall);
RR_DATA(HGDIOBJ,       g_hudFont);
RR_DATA(char,          g_cheatSpeed);
RR_DATA(HGDIOBJ,       g_fontMedium);
#define g_hudLap_as_uchar (*(unsigned char *)&g_hudLap)   /* the same variable with the type another part of this file uses */
#define g_hudPosition_as_uchar (*(unsigned char *)&g_hudPosition)   /* the same variable with the type another part of this file uses */
#define g_hudBarA_as_uchar (*(unsigned char *)&g_hudBarA)   /* the same variable with the type another part of this file uses */
#define g_hudBarB_as_uchar (*(unsigned char *)&g_hudBarB)   /* the same variable with the type another part of this file uses */
#define g_hudBarC_as_uchar (*(unsigned char *)&g_hudBarC)   /* the same variable with the type another part of this file uses */

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define LAY(o)   ((char *)&g_chatState + lay + (o))
#define LI(o)    (*(int *)LAY(o))
#define LR(o)    ((LPRECT)LAY(o))
#define ORGX     g_fbOffsetX
#define ORGY     g_fbOffsetY

int __cdecl sprintf(char *dst, const char *fmt, ...);

/* ---- per-frame HUD ---- */
RR_REPLACE_STD(HudTick, rr_HudTick, 0);
void __stdcall rr_HudTick(void)
{
    HudLines();
    HudRivalName();
    HudMenuBarPos();
    HudPickupCounter();
    HudSpeedBar();
    if ((*(char *)&rec_fadeFactors.g_hudMode) == 0) {
        int rr_LaunchRevs(void), lr = rr_LaunchRevs(), v = lr > 0 ? 186 + lr * 1690 / 1000 : I32(g_playerRider, 0x2dc) / 0x2c;   /* (revving on the grid the needle goes on into the red, from 825 of 1000) */
        g_hudHeading = v - 0x400;
        if (g_hudHeading < 0) g_hudHeading = v + 0xc00;
    }
}

/* ---- HUD values ---- */
/* speed-bar value (and the redline variant): scaled sums of shifted speed, wrapped into 0..0xfff */
RR_REPLACE_STD(HudSpeedBar, rr_HudSpeedBar, 0);
void __stdcall rr_HudSpeedBar(void)
{
    unsigned v;
    int t;
    if ((*(char *)&rec_fadeFactors.g_hudMode) == 0) {
        v = *(unsigned *)(g_playerRider + 0xec);
        t = (int)((unsigned)((int)(v & 0xfffff001u) >> 1) + (v & 0xffffff80u) * 0x10 + (v & 0xfffffe00u) * 4) / 200;
        g_hudSpeed = t - 0x400;
        if (g_hudSpeed < 0) g_hudSpeed = t + 0xc00;
    } else {
        unsigned char alt = (unsigned char)UseMetric();
        v = *(unsigned *)(g_playerRider + 0xec);
        if (alt) g_hudSpeed = (((int)(v & 0xfffff0ffu) >> 8) + ((int)(v & 0xffffff87u) >> 3) + ((int)(v & 0xfffffe1fu) >> 5)) / 10;
        else     g_hudSpeed = ((int)v >> 12) + ((int)v >> 7) + ((int)v >> 9);
        if (g_hudSpeed < 0) g_hudSpeed = 0;
        t = I32(g_playerRider, 0x108);
        g_hudSpeedFrac = (t >> 12) + (t >> 7) + (t >> 9);
    }
}

/* pickup indicator counter: runs while the meter is below the limit and the flag is clear, wraps at g_hudFlashCount */
RR_REPLACE_STD(HudPickupCounter, rr_HudPickupCounter, 0);
void __stdcall rr_HudPickupCounter(void)
{
    if (0 < (*(int *)&rec_hudScoreStep.g_hudFlashTime)) {
        if ((((*(int *)&rec_sndPlayerEngine.g_hudScore) + (((*(int *)&rec_sndPlayerEngine.g_hudScore) >> 31) & 0xff)) >> 8 < rec_hudScoreStep.g_hudScoreBase) &&
            (*(unsigned char *)(g_playerRider + 0xc0) & 0x20) == 0) {
            g_hudFlashTick++;
            if (rec_hudScoreStep.g_hudFlashCount < (int)(unsigned)g_hudFlashTick) {
                g_hudFlashTick = 0;
                return;
            }
        } else {
            g_hudFlashTick = (unsigned char)rec_hudScoreStep.g_hudFlashCount;
        }
    }
}

/* menu bar position of the selected slot: two scalings depending on UseMetric */
static int g_hudTenths;   /* the distance ridden in tenths, whole: the original's byte wrapped round past 25.5 (course scan 2027-01-01) */
RR_REPLACE_STD(HudMenuBarPos, rr_HudMenuBarPos, 0);
void __stdcall rr_HudMenuBarPos(void)
{
    int pos = I32(g_playerRider, 0x44);
    if ((unsigned char)UseMetric()) g_hudTenths = ((pos >> 5) - 400) / 0xa5;
    else                               g_hudTenths = ((pos >> 8) - 0x32) / 0x21;
    g_hudPosition = (char)g_hudTenths;
    if (g_hudTenths < 0) g_hudTenths = 0;
}

/* ---- HUD lines ---- */
RR_REPLACE_STD(HudLines, rr_HudLines, 0);
void __stdcall rr_HudLines(void)
{
    int rider;
    HudLevelIndicators();
    HudLevelSlot();
    HudNameCopy();
    rider = I32(g_playerRider, 0x2fc);
    if ((*(unsigned char *)(rider + 0xc0) & 0x10) != 0) {
        (*(char *)&rec_riders.g_finishPlace) = (*(char *)&rec_sndPlayerEngine.g_lapIndex) + 1;
        g_hudLap = (*(char *)&rec_sndPlayerEngine.g_lapIndex) + 1;
        return;
    }
    g_hudLap = *(char *)(I32(g_playerRider, 0x2fc) + 0x1fc);
}

/* copy the 0x27-byte string from PlayerName into the 0x49e0b8 buffer */
RR_REPLACE_STD(HudNameCopy, rr_HudNameCopy, 0);
void __stdcall rr_HudNameCopy(void)
{
    unsigned src = PlayerName();
    CrtStrncpy(&g_hudMessage, (char *)src, 0x27);
}

/* ---- level indicators (see HudLevelSlot) ---- */
RR_REPLACE_STD(HudLevelIndicators, rr_HudLevelIndicators, 0);
void __stdcall rr_HudLevelIndicators(void)
{
    int rec = I32(I32(g_playerRider, 0x2fc), 0x1e0);
    int cur = I32(rec, 0x3c);
    if (cur != 0) {
        g_hudBarA = (char)(((cur * 2 - 2) * 0xf) / (I32(rec, 0x34) - 1)) + 1;
        return;
    }
    g_hudBarA = 0;
}

/* menu slot 0..15 of a 0..n-1 range -> 1..15 level indicator, 0 when the count is zero */
RR_REPLACE_STD(HudLevelSlot, rr_HudLevelSlot, 0);
void __stdcall rr_HudLevelSlot(void)
{
    int cur = I32(g_playerRider, 0x2f0);
    if (cur != 0) {
        g_hudBarB = (char)(((cur * 2 - 2) * 0xf) / (I32(g_playerRider, 0x2ec) - 1)) + 1;
        return;
    }
    g_hudBarB = 0;
}

/* rival name + level meter for the tracked rider (g_nearestObj); blank when none */
RR_REPLACE_STD(HudRivalName, rr_HudRivalName, 0);
void __stdcall rr_HudRivalName(void)
{
    int rider = g_nearestObj;
    int cur;
    if (rider == 0) {
        g_hudRiderName = 0;
        g_hudBarC = 0;
        return;
    }
    CrtStrncpy(&g_hudRiderName, (char *)RiderHudObject(rider), 0x27);
    cur = I32(I32(rider, 0x1e0), 0x3c);
    if (cur != 0) {
        g_hudBarC = (char)(((cur * 2 - 2) * 0xf) / (I32(I32(rider, 0x1e0), 0x34) - 1)) + 1;
        return;
    }
    g_hudBarC = 0;
}

/* object for the current rider: the fixed slot from AiFixedSlot for AI (+0x324 == -1), else a per-lane entry via tbl_laneBikeIds */
RR_REPLACE_FAST(RiderHudObject, rr_RiderHudObject, 4);
unsigned __fastcall rr_RiderHudObject(int obj)
{
    int rider = I32(obj, 0x1c4);
    if (I32(rider, 0x324) == -1) return (int)(&tbl_playerSlots + (int)*(char *)(rider + 0x328) * 32);   /* the AI rider's fixed slot (32-byte records) */
    { const char *nm = RrRiderName((const char *)I32(obj, 0x1d8)); if (nm) return (unsigned)nm; }   /* (an extra rider: its own name, race\rider_slots.c) */
    return *(unsigned *)(g_configBlock + (&(*(int *)&rec_laneBikeIds.tbl_laneBikeIds))[*(char *)(I32(obj, 0x1d8) + 0x165)] * 4);
}

/* text in a layout rectangle, shifted to the view origin (+ the shadow offset g_hudShadow) while it is drawn */
/* the shim draws the HUD's lettering itself, sharp, in its own font and light (ddraw hdhud.inc RR_HudText; 0 = it does not: the game's own text below) */
static int s_hudTag;   /* 1 = the rival's name (the gang symbol follows it), 2 = the nitro charges (smaller) */
static int hud_shim_text(LPCSTR s, LPRECT r, UINT fmt, COLORREF col)
{
    static int (__stdcall *fn)(LPCSTR, int, int, int, int, UINT, COLORREF, int, int);
    static int looked;
    if (!looked) {
        HMODULE m = GetModuleHandleA("rrddraw.dll");
        looked = 1;
        if (m) fn = (int (__stdcall *)(LPCSTR, int, int, int, int, UINT, COLORREF, int, int))GetProcAddress(m, "RR_HudText");
    }
    return fn ? fn(s, r->left + ORGX, r->top + ORGY, r->right + ORGX, r->bottom + ORGY, fmt, col, s_hudTag, g_hiResRace != 0) : 0;
}

static void hud_text(HDC dc, LPCSTR s, LPRECT r, UINT fmt, COLORREF col)
{
    if (hud_shim_text(s, r, fmt, col))
        return;
    OffsetRect(r, ORGX + g_hudShadow, ORGY + g_hudShadow);
    ShadowTextDraw((int)dc, (int)s, (int)r, fmt, col);
    OffsetRect(r, -ORGX, -ORGY);
}

/* the high word of a signed 32 x 32 product (16.16 / 0.32 fixed point) */
static int mulhi(int a, int b)
{
    return (int)((unsigned __int64)((__int64)a * (__int64)b) >> 0x20);
}

/* seconds (x1000) -> time units of the race clock (0xccf per second in the original timing, 0x14a0 otherwise) */
static int to_clock(int ms)
{
    return (ms >> 4) / (UseMetric() & 0xff ? 0xccf : 0x14a0);
}

/* Draws, unless the HUD is off (g_mainLoopRunning): the gauges (MeterDraw x 3, needles IntroStripBlit, damage bar GaugeDraw), then on the
   surface's DC the HUD texts of the current style g_hudMode / view g_hiResRace: position, lap, race message (g_hudMessage, yellow when
   g_cheatsOn), the time gap to the rival with its arrow, the speedometer / tachometer needles (style 0) or the speed in figures; the
   countdown / wrong-way text g_logBuf. Returns low byte 1. */
/* widescreen: the shim shrinks the dashboard strip (rows from 480 - its height g_hudPicture down) to HUD_WIDE_PCT % around what the HUD draws
   in between (RR_HudBegin / RR_HudEnd); on the normal 640 frame both calls do nothing */
RR_DATA(int, g_hudPicture);
#define HUD_WIDE_PCT 80
static void hud_wide(int end)
{
    static void (__stdcall *begin)(int *, int);
    static void (__stdcall *finish)(int *, int, int);
    static int looked;
    if (!looked) {
        HMODULE m = GetModuleHandleA("rrddraw.dll");
        looked = 1;
        if (m) {
            begin = (void (__stdcall *)(int *, int))GetProcAddress(m, "RR_HudBegin");
            finish = (void (__stdcall *)(int *, int, int))GetProcAddress(m, "RR_HudEnd");
        }
    }
    if (g_hiResRace == 0 || (*(char *)&rec_fadeFactors.g_hudMode) != 0)   /* full-screen view with the dashboard only */
        return;
    if (!end && begin) begin(g_frameSurface, 0x1e0 - g_hudPicture);
    if (end && finish) finish(g_frameSurface, 0x1e0 - g_hudPicture, HUD_WIDE_PCT);
}

/* the speedometer (0) / tachometer (1) needle just drawn, from x0, y0 to x1, y1 (DC pixels of dc): the shim draws its own over the HD dashboard (hdhud.inc) */
static void hud_needle(HDC dc, int which, int x0, int y0, int x1, int y1)
{
    static void (__stdcall *fn)(HDC, int, int, int, int, int);
    static int looked;
    if (!looked) {
        HMODULE m = GetModuleHandleA("rrddraw.dll");
        looked = 1;
        if (m) fn = (void (__stdcall *)(HDC, int, int, int, int, int))GetProcAddress(m, "RR_HudNeedle");
    }
    if (fn) fn(dc, which, x0, y0, x1, y1);
}

RR_REPLACE_STD(HudDraw, rr_HudDraw, 0);
unsigned __stdcall rr_HudDraw(void)
{
    int r = 0, lay, me = 0, hx, hy, t;
    HDC dc;
    int dcv;
    HGDIOBJ oldFont, oldPen;
    char *num, *fmt;
    RECT gap, cnt;
    COLORREF col;
    char buf[40];

    if ((*(int *)&rec_Controls.g_mainLoopRunning) == 0)
        return (r & 0xffffff00) | 1;
    lay = ((int)(*(char *)&rec_fadeFactors.g_hudMode) + (unsigned)g_hiResRace * 2) * 0xdc;
    SurfaceRestore((int)g_frameSurface);
    hud_wide(0);
    if ((*(char *)&rec_fadeFactors.g_hudMode) != 2) {
        MeterDraw(g_hudBarA_as_uchar, LI(0xac), LI(0xb0), (char)LI(0xa8));
        MeterDraw(g_hudBarB_as_uchar, LI(0xc0), LI(0xc4), (char)LI(0xbc));
        if ((*(char *)&rec_fadeFactors.g_hudMode) == 0 || g_hudRiderName != 0)
            MeterDraw(g_hudBarC_as_uchar, LI(0xd4), LI(0xd8), (char)LI(0xd0));
        if ((*(char *)&rec_fadeFactors.g_hudMode) == 0)
            IntroStripBlit();
        if (0 < (*(int *)&rec_hudScoreStep.g_hudFlashTime))
            GaugeDraw(g_hudFlashTick, LI(0x98), LI(0x9c));
    }
    /* IDirectDrawSurface::GetDC */
    r = (*(int (__stdcall **)(int *, int *))(*g_frameSurface + 0x44))(g_frameSurface, &dcv);
    dc = (HDC)dcv;
    if (r != 0) {
        hud_wide(1);
        return (r & 0xffffff00) | 1;
    }
    g_hudShadow = g_hiResRace + 1;
    SetBkColor(dc, 0);
    SetTextColor(dc, 0xffffff);
    oldFont = SelectObject(dc, g_fontMedium);
    SetBkMode(dc, 1);
    if ((*(char *)&rec_fadeFactors.g_hudMode) != 2) {
        num = (char *)FormatDecimal((int)&s_pct02dpctcpctd, g_hudTenths, 10);     /* position (static buffer of FormatDecimal) */
        hud_text(dc, num, LR(0x84), (UINT)LI(0x80), 0xffffff);
        sprintf(buf, &(*(char *)&rec_Controls.s_pctd), (unsigned)g_hudLap_as_uchar);                   /* lap */
        hud_text(dc, buf, LR(0x70), (UINT)LI(0x6c), 0xffffff);
        if (0 < (*(int *)&rec_hudScoreStep.g_hudFlashTime)) {   /* the nitro charges left, all of them, right of the red dots (user 2026-12-23 "put a number of charges remaining to the right of the nitro display") */
            RECT nr; int hi = g_hiResRace != 0;
            nr.left = LI(0x98) + (hi ? 0x6e + 8 : 0x32 + 4); nr.right = nr.left + 60;
            nr.top = LI(0x9c) + (hi ? 5 - 16 : 3 - 9); nr.bottom = nr.top + 32;
            sprintf(buf, "x%d", rec_hudScoreStep.g_hudFlashCount);
            s_hudTag = 2;
            hud_text(dc, buf, &nr, 0, rec_hudScoreStep.g_hudFlashCount > 0 ? 0xffffff : 0x909090);
            s_hudTag = 0;
        }
        hud_text(dc, &g_hudMessage, LR(0xc), (UINT)LI(8), g_songMessages.g_cheatsOn == 0 ? 0xffffff : 0xffff);
        if (g_hudRiderName != 0) {
            /* time gap to the rival; FormatDecimal rewrites the buffer 'num' points to */
            gap = *LR(0x34);
            {   /* the rider's gang symbol and the player's standing with it, after his name (user, 2026-12-20 note): the name's place in frame pixels to the shim, which draws
                   them sharp over the dash (gpuscene.inc RR_HudRival; race\rules.c rr_HudRivalGang) */
                static void (__stdcall *hr)(int, int, int, int, int, int); static int lk;
                if (!lk) { HMODULE m = GetModuleHandleA("rrddraw.dll"); lk = 1; hr = m ? (void (__stdcall *)(int, int, int, int, int, int))GetProcAddress(m, "RR_HudRival") : 0; }
                if (hr && g_nearestObj) { int rr_HudRivalGang(int bike, int *rep); int rep, g = rr_HudRivalGang(I32(g_nearestObj, 0x1c4), &rep);
                    { char e[4]; if (!g && GetEnvironmentVariableA("RR_HUDREPTEST", e, sizeof e) > 0) g = 1; }   /* (test switch RR_HUDREPTEST: the label on any name - the shim sets the standing) */
                    if (g) { RECT nr = *LR(0x20); SIZE sz; UINT f = (UINT)LI(0x1c); int l, len = (int)strlen(&g_hudRiderName);
                        static char kn[64]; static SIZE ks; OffsetRect(&nr, ORGX, ORGY); sz.cx = sz.cy = 0;
                        if (len < 64 && !strcmp(kn, &g_hudRiderName)) sz = ks; else { GetTextExtentPoint32A(dc, &g_hudRiderName, len, &sz); if (len < 64) { strcpy(kn, &g_hudRiderName); ks = sz; } }   /* (measured once a name) */
                        l = (f & DT_CENTER) ? (nr.left + nr.right - sz.cx) / 2 : (f & DT_RIGHT) ? nr.right - sz.cx : nr.left;
                        hr(l, nr.top, l + sz.cx, nr.top + sz.cy, g, rep); } } }
            s_hudTag = 1;
            hud_text(dc, &g_hudRiderName, LR(0x20), (UINT)LI(0x1c), 0xffffff);
            s_hudTag = 0;
            t = to_clock((g_nearestDist < 0 ? -g_nearestDist : g_nearestDist) * 1000);
            FormatDecimal((int)&s_pctdpctcpct03d, t, 1000);
            SelectObject(dc, g_fontSymbols);
            if (g_nearestDist < 1) {
                col = 0x10e7;
                fmt = &s_hudFmtA;
                t = g_hiResRace == 0 ? 3 : 9;
            } else {
                col = 0x1ca328;
                fmt = &s_hudFmtB;
                t = g_hiResRace == 0 ? 5 : 0xb;
            }
            OffsetRect(&gap, ORGX - (g_hiResRace == 0 ? 9 : 0xc), ORGY + t);
            {   /* (the arrow: the same picture every frame - the shim keeps it, hdhud.inc RR_TextMemo) */
                static int (__stdcall *tm)(HDC, const RECT *, int, int); static int lk; RECT mr = gap; int key = (g_nearestDist < 1) | (g_hiResRace != 0) << 2;
                if (!lk) { HMODULE m = GetModuleHandleA("rrddraw.dll"); lk = 1; tm = m ? (int (__stdcall *)(HDC, const RECT *, int, int))GetProcAddress(m, "RR_TextMemo") : 0; }
                mr.left -= g_hudShadow; mr.top -= g_hudShadow;
                if (!tm || !tm(dc, &mr, key, 0)) { ShadowTextDraw((int)dc, (int)fmt, (int)&gap, 0, 0xffffff); if (tm) tm(dc, &mr, key, 1); }
            }
            SelectObject(dc, g_fontMedium);
            hud_text(dc, num, LR(0x34), (UINT)LI(0x30), col);
        }
        if ((*(char *)&rec_fadeFactors.g_hudMode) == 0) {
            /* speedometer and tachometer needles (own: the shim draws them, not GDI) */
            static int (__stdcall *no)(void); static int nl; int own;
            if (!nl) { HMODULE m = GetModuleHandleA("rrddraw.dll"); nl = 1; no = m ? (int (__stdcall *)(void))GetProcAddress(m, "RR_HudNeedleOwn") : 0; }
            own = no && no();
            if ((&tbl_hudPens)[g_hiResRace] == 0)
                (&tbl_hudPens)[g_hiResRace] = CreatePen(0, g_hiResRace + 2, 0x81172);
            oldPen = SelectObject(dc, (&tbl_hudPens)[g_hiResRace]);
            AngleVector(g_hudSpeed, (int)&hx, (int)&hy);
            MoveToEx(dc, LI(0x5c) + ORGX, LI(0x60) + ORGY, 0);
            if (!own) LineTo(dc, LI(0x5c) + ORGX + mulhi(hx, LI(0x64)), (LI(0x60) - mulhi(hy, LI(0x68))) + ORGY);
            hud_needle(dc, 0, LI(0x5c) + ORGX, LI(0x60) + ORGY, LI(0x5c) + ORGX + mulhi(hx, LI(0x64)), (LI(0x60) - mulhi(hy, LI(0x68))) + ORGY);
            AngleVector(g_hudHeading, (int)&hx, (int)&hy);
            MoveToEx(dc, LI(0x48) + ORGX, LI(0x4c) + ORGY, 0);
            if (!own) LineTo(dc, LI(0x48) + mulhi(hx, LI(0x50)) + ORGX, (LI(0x4c) - mulhi(hy, LI(0x54))) + ORGY);
            hud_needle(dc, 1, LI(0x48) + ORGX, LI(0x4c) + ORGY, LI(0x48) + mulhi(hx, LI(0x50)) + ORGX, (LI(0x4c) - mulhi(hy, LI(0x54))) + ORGY);
            SelectObject(dc, oldPen);
        } else {
            if ((*(char *)&g_songMessages.tbl_cheatFlags) == 0)
                sprintf(buf, &(*(char *)&rec_Controls.s_pctd), g_hudSpeed);
            else
                sprintf(buf, &s_pctd_pctd_2, g_hudSpeed, g_hudSpeedFrac);
            hud_text(dc, buf, LR(0x5c), (UINT)LI(0x58), 0xffffff);
        }
    }
    if (g_raceRunning != 0 || g_frameRateSet != 0 || rec_sndPlayerEngine.g_raceActive != 0) {
        /* countdown / centre message */
        cnt.top = ORGY;
        cnt.right = g_frameWidth;
        cnt.left = 0;
        cnt.bottom = ORGY + g_frameHeight;
        if (g_raceRunning == 0 && rec_sndPlayerEngine.g_raceActive == 0) {
            SelectObject(dc, g_fontBig);
            sprintf(&(*(char *)&rec_sndPlayerEngine.g_logBuf), &(*(char *)&rec_Controls.s_pctd), g_frameRateSet / 0x3c + 1);
        }
        if (ORGX != 0)
            cnt.right = 0x280;
        cnt.top = cnt.top + (0x78 >> (1 - g_hiResRace & 0x1f));
        {   /* the start countdown's number: the shim may draw its own (ddraw weather.inc RR_FancyCountdown) - drawing only */
            static int (__stdcall *fc)(void); static int init;
            if (!init) { HMODULE m = GetModuleHandleA("rrddraw.dll"); init = 1; fc = m ? (int (__stdcall *)(void))GetProcAddress(m, "RR_FancyCountdown") : 0; }
            if (!(g_raceRunning == 0 && rec_sndPlayerEngine.g_raceActive == 0 && fc && fc()))
                ShadowTextDraw((int)dc, (int)&(*(char *)&rec_sndPlayerEngine.g_logBuf), (int)&cnt, 0x4851, 0xffffff);
        }
    }

    SelectObject(dc, oldFont);
    /* IDirectDrawSurface::ReleaseDC */
    r = (*(int (__stdcall **)(int *, HDC))(*g_frameSurface + 0x68))(g_frameSurface, dc);
    hud_wide(1);
    return (r & 0xffffff00) | 1;
}

/* drop shadow: draw the text black, shifted back by the global offset, then in the real colour */
RR_REPLACE_FAST(ShadowTextDraw, rr_ShadowTextDraw, 20);
void __fastcall rr_ShadowTextDraw(HDC dc, LPCSTR text, LPRECT rc, UINT fmt, COLORREF color)
{
    SetTextColor(dc, 0);
    DrawTextA(dc, text, -1, rc, fmt);
    OffsetRect(rc, -g_hudShadow, -g_hudShadow);
    SetTextColor(dc, color);
    DrawTextA(dc, text, -1, rc, fmt);
}
