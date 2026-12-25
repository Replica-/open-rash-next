/* Rider colours (included by rrddraw.c before videocfg.inc).  Restroom > Gang Colours opens this screen: the player's rider
 * is recoloured per body part by borrowing that part's shades from one of the game's 15 colour schemes (the remap rows of tbl_riderColourRemap, analysis\
 * RIDER_COLOURS.md: a sprite byte = brightness (index >> 5) * 32 + slot (index & 31); helmet = slots 2..5, jacket 8..13, stripes 14..15, trousers 16..19, bike 20..25: read off tools/rider_slots.ps1).
 * Borrowing whole slot groups keeps the original shading.  Saved in rider_colours.ini (cwd, not in tests).  The game asks RR_RiderRow at every race start
 * (race/rider.c RiderColoursApply) and puts the returned row in for the player's row (tests: never a custom row,
 * so always the original).  The game hands the original rows over at start-up (RR_SetRiderTable). ---- */
#include "../logo_tint.h"
#define RC_PARTS 5
#define RC_OWN (-1)
#define RC_CUSTOM 15                                          /* g_rcPart value: the part's own colour g_rcRGB (true colour, GPU renderer) */
static const unsigned char *g_rcTab;                          /* the original 15 x 256 remap rows (the game's copy) */
static int g_rcPart[RC_PARTS] = { RC_OWN, RC_OWN, RC_OWN, RC_OWN, RC_OWN };   /* per part: -1 = the rider's own, 0..14 = that scheme's shades, 15 = custom */
static unsigned g_rcRGB[RC_PARTS] = { 0x2060e0, 0xe02020, 0xf0f0f0, 0x303030, 0x202020 };   /* per part: the custom colour (0x00RRGGBB) */
static int g_rcLogo = RC_OWN; static unsigned g_rcLogoRGB = 0xd02020;   /* the gang logo's colour: RC_OWN = the picture's own colours, RC_CUSTOM = g_rcLogoRGB (logo_tint.h) */
#define RC_LOGOS 20
static int g_rcLogoPic;   /* the logo's picture: 0 = the gang's own symbol (gang_<c>), 1..RC_LOGOS = a generic one (data\mod\shop\logo_NN, analysis\gangs\make_logos.py) */
static int g_rcRow = -1, g_rcLoaded;                          /* g_rcRow: the player's row in the last race (the preview's base) */
static const unsigned char g_rcLo[RC_PARTS] = { 2, 8, 14, 16, 20 }, g_rcHi[RC_PARTS] = { 5, 13, 15, 19, 25 };
static const char *const g_rcName[RC_PARTS] = { "Helmet", "Jacket", "Stripes", "Trousers", "Bike" };
static const char *const g_rcKey[RC_PARTS] = { "helmet", "jacket", "stripes", "trousers", "bike" };
static void RcAssets(void);   /* below */
static int g_rcChar, g_rcPaint;   /* the player's character (the game: RR_GangLook, RR_RiderColoursFor), 0 = not known; g_rcPaint: his pictures to be painted behind the menus (hdrider.inc HrMenuPaint) */

static void RcLoad(void)
{   FILE *f; char l[128]; int i;
    g_rcLoaded = 1;
    {   const char *e = getenv("RR_RIDERCOL");   /* test switch RR_RIDERCOL=h,j,s,t,b[,rgb x 5] (-1 own, 0..14 scheme, 15 custom; rgb hex) instead of the ini */
        const char *lg = getenv("RR_LOGOCOL");   /* test switch RR_LOGOCOL=RRGGBB: the logo in that colour */
        if (lg && *lg) { g_rcLogo = RC_CUSTOM; g_rcLogoRGB = (unsigned)strtoul(lg, NULL, 16) & 0xffffff; }
        if ((lg = getenv("RR_LOGOPIC")) != NULL && *lg) { int n = atoi(lg); if (n >= 0 && n <= RC_LOGOS) g_rcLogoPic = n; }   /* (test switch: the logo's picture) */
        if (e && *e) { sscanf(e, "%d,%d,%d,%d,%d,%x,%x,%x,%x,%x", &g_rcPart[0], &g_rcPart[1], &g_rcPart[2], &g_rcPart[3], &g_rcPart[4], &g_rcRGB[0], &g_rcRGB[1], &g_rcRGB[2], &g_rcRGB[3], &g_rcRGB[4]); return; } }
    if (!g_vidPersist || !(f = fopen("rider_colours.ini", "r"))) return;
    while (fgets(l, sizeof l, f)) { char k[32]; char v[16]; int n;
        if (sscanf(l, " %31[a-z_] = %15s", k, v) != 2) continue;
        n = atoi(v);
        for (i = 0; i < RC_PARTS; i++) { char kr[40];
            if (!strcmp(k, g_rcKey[i]) && n >= -1 && n <= RC_CUSTOM) g_rcPart[i] = n;
            _snprintf(kr, sizeof kr, "%s_rgb", g_rcKey[i]); kr[sizeof kr - 1] = 0; if (!strcmp(k, kr)) g_rcRGB[i] = (unsigned)strtoul(v, NULL, 16) & 0xffffff; }
        if (!strcmp(k, "logo") && (n == RC_OWN || n == RC_CUSTOM)) g_rcLogo = n;
        if (!strcmp(k, "logo_rgb")) g_rcLogoRGB = (unsigned)strtoul(v, NULL, 16) & 0xffffff;
        if (!strcmp(k, "logo_pic") && n >= 0 && n <= RC_LOGOS) g_rcLogoPic = n;
        if (!strcmp(k, "last_row") && n >= -1 && n < 15) g_rcRow = n; }
    fclose(f); }
static void RcSave(void)
{   FILE *f; int i;
    if (!g_vidPersist || !(f = fopen("rider_colours.ini", "w"))) return;
    fprintf(f, "# Rider colours (Restroom > Gang Colours): per body part -1 = the rider's own, 0..14 = that colour scheme's shades,\n# 15 = the part's own colour <part>_rgb (RRGGBB; the original shading is kept: each pixel keeps its lightness and takes the colour's hue / saturation)\n");
    for (i = 0; i < RC_PARTS; i++) fprintf(f, "%s=%d\n%s_rgb=%06x\n", g_rcKey[i], g_rcPart[i], g_rcKey[i], g_rcRGB[i]);
    fprintf(f, "# the gang logo: logo_pic 0 = the gang's own symbol, 1..20 a generic one; logo -1 = the picture's own colours, 15 = logo_rgb\nlogo_pic=%d\nlogo=%d\nlogo_rgb=%06x\n", g_rcLogoPic, g_rcLogo, g_rcLogoRGB);
    fprintf(f, "# the player's colour scheme in the last race (the editor's preview)\nlast_row=%d\n", g_rcRow);
    fclose(f); }
static int RcPartPick(int part, unsigned *rgb)   /* hdrider.inc: the player's choice for a part (RC_OWN, 0..14 a scheme, RC_CUSTOM with *rgb) */
{   if (!g_rcLoaded) RcLoad();
    if (part < 0 || part >= RC_PARTS) return RC_OWN;
    *rgb = g_rcRGB[part]; return g_rcPart[part]; }
/* the game (ui\menu_widgets.c DrawGangSymbol): the player's logo colour 0x00RRGGBB, or -1 = the gang's own */
__declspec(dllexport) int __stdcall RR_LogoColour(void) { if (!g_rcLoaded) RcLoad(); return g_rcLogo == RC_CUSTOM ? (int)g_rcLogoRGB : -1; }
/* ... and its picture: 0 = the gang's own symbol, 1..20 = data\mod\shop\logo_NN */
__declspec(dllexport) int __stdcall RR_LogoPic(void) { if (!g_rcLoaded) RcLoad(); return g_rcLogoPic; }
static int RcAny(void) { int i; for (i = 0; i < RC_PARTS; i++) if (g_rcPart[i] != RC_OWN) return 1; return 0; }
static int RcAnyCustom(void) { int i; for (i = 0; i < RC_PARTS; i++) if (g_rcPart[i] == RC_CUSTOM) return 1; return 0; }
static void RcCompose(int row, unsigned char *out)   /* the schemes only (custom parts keep the row's own: they are coloured in true colour, RcLut) */
{   int p, b, s;
    memcpy(out, g_rcTab + row * 256, 256);
    for (p = 0; p < RC_PARTS; p++) if (g_rcPart[p] >= 0 && g_rcPart[p] < 15)
        for (b = 0; b < 8; b++) for (s = g_rcLo[p]; s <= g_rcHi[p]; s++) out[b * 32 + s] = g_rcTab[g_rcPart[p] * 256 + b * 32 + s]; }

/* the ramp: the colour's hue and saturation; the original pixel's lightness through a curve that takes the part's average lightness to the
   colour's own (so black, white and pastels read as such) - the game's shading of the part (8 brightness blocks, the slots' own steps) is kept */
static void RcToHSL(unsigned c, double *h, double *s, double *l)
{   double r = ((c >> 16) & 255) / 255.0, g = ((c >> 8) & 255) / 255.0, b = (c & 255) / 255.0, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx - mn;
    *l = (mx + mn) / 2; *h = 0; *s = 0;
    if (d < 1e-6) return;
    *s = *l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
    if (mx == r) *h = (g - b) / d + (g < b ? 6 : 0); else if (mx == g) *h = (b - r) / d + 2; else *h = (r - g) / d + 4;
    *h /= 6; }
static double RcHue(double p, double q, double t) { if (t < 0) t += 1; if (t > 1) t -= 1; if (t < 1.0 / 6) return p + (q - p) * 6 * t; if (t < 0.5) return q; if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6; return p; }
static unsigned RcFromHSL(double h, double s, double l)
{   double r, g, b, q, p;
    if (s < 1e-6) r = g = b = l;
    else { q = l < 0.5 ? l * (1 + s) : l + s - l * s; p = 2 * l - q; r = RcHue(p, q, h + 1.0 / 3); g = RcHue(p, q, h); b = RcHue(p, q, h - 1.0 / 3); }
    return ((unsigned)(r * 255 + 0.5) << 16) | ((unsigned)(g * 255 + 0.5) << 8) | (unsigned)(b * 255 + 0.5); }
static unsigned g_rcPal[256]; static int g_rcPalOk;   /* the race palette (0x00RRGGBB) */
/* the player's colours as 0x00RRGGBB per template index, for row: schemes and custom parts (the custom ramp from the row's own colours) */
static void RcLut(int row, unsigned *lut)
{   unsigned char sch[256]; int t, p, b, s; double H[RC_PARTS], S[RC_PARTS], G[RC_PARTS];
    RcCompose(row, sch);
    for (p = 0; p < RC_PARTS; p++) { double L, avg = 0, h, ss, l; int n = 0;   /* G: lightness curve l^G taking the part's average to the colour's own */
        RcToHSL(g_rcRGB[p], &H[p], &S[p], &L);
        for (b = 0; b < 8; b++) for (s = g_rcLo[p]; s <= g_rcHi[p]; s++, n++) { RcToHSL(g_rcPal[g_rcTab[row * 256 + b * 32 + s]], &h, &ss, &l); avg += l; }
        avg /= n; if (avg < 0.1) avg = 0.1; if (avg > 0.9) avg = 0.9; if (L < 0.08) L = 0.08; if (L > 0.92) L = 0.92;
        G[p] = log(L) / log(avg); }
    for (t = 0; t < 256; t++) { int slot = t & 31; lut[t] = g_rcPal[sch[t]];
        if (slot == 8 && (t >> 5) >= 3) continue;   /* (slot 8 in brightness blocks 3..7 is the tail lamp's rim - red in every row - not the jacket: analysis\tools\rider_lamps.ps1) */
        for (p = 0; p < RC_PARTS; p++) if (g_rcPart[p] == RC_CUSTOM && slot >= g_rcLo[p] && slot <= g_rcHi[p]) {
            double h, s2, l; RcToHSL(g_rcPal[g_rcTab[row * 256 + t]], &h, &s2, &l); lut[t] = RcFromHSL(H[p], S[p], pow(l, G[p])); } } }

__declspec(dllexport) void __stdcall RR_SetRiderTable(const unsigned char *t) { g_rcTab = t; }
/* the game, at a race start: the player's colour row -> 0 = the original, 1 + out = the row to use (schemes only), 2 = true colour: the player's
   tiles reach the GPU as template indices (RRG_TRUECOL) and are coloured from RcTrueLut */
static DWORD g_rcTrue[256], g_rcOrig[256]; static int g_rcTrueOk;   /* g_rcOrig: the same template indices in the player's original colours (no custom parts) */
__declspec(dllexport) int __stdcall RR_RiderRow(int row, unsigned char *out)
{   if (!g_rcLoaded) RcLoad();
    g_rcTrueOk = 0;
    if (row >= 0 && row < 15 && g_w3On) { g_hrGameRow = row; HrLoadPreload(); }   /* (a race: the player's HD Rider pictures, every one, made now - hdrider.inc) */
    if (!g_rcTab || row < 0 || row >= 15) return 0;
    if (RcAnyCustom()) { int i; RcAssets(); for (i = 0; i < 256; i++) g_rcOrig[i] = g_rcPal[g_rcTab[row * 256 + i]]; }
    if (row != g_rcRow && g_vidPersist) { g_rcRow = row; RcSave(); }
    if (!GpuWanted() || !RcAny()) return 0;
    if (!RcAnyCustom()) { RcCompose(row, out); return 1; }
    {   unsigned lut[256]; int i; RcAssets(); RcLut(row, lut);
        for (i = 0; i < 256; i++) g_rcTrue[i] = 0xFF000000u | lut[i];
        g_rcTrueOk = 1; }
    return 2; }
/* world3d.inc W3RedSpots: 0x00RRGGBB per template index in the colours the player's row has without the custom parts (the tail lamp is found in those:
   it is never recoloured, but a custom red helmet / orange jacket would look like it); NULL = not in true-colour mode */
static const DWORD *RcOrigLut(void) { return g_rcTrueOk ? g_rcOrig : NULL; }
/* world3d.inc W3RedSpots: the race palette as stored in the game's files (0x00RRGGBB) - not the live one, which fades in and out; NULL = not found */
static const DWORD *RcRacePal(void) { RcAssets(); return g_rcPalOk ? g_rcPal : NULL; }
/* gpuscene.inc GpuTexFor: ARGB per template index for an RRG_TRUECOL tile, darkened with the live palette during fades (textures are remade when the
   palette changes); NULL = none */
static const DWORD *RcTrueLut(void)
{   static DWORD lit[256]; double a = 0, b = 0, f = 1; int i;
    if (!g_rcTrueOk) return NULL;
    if (g_primary && g_primary->pal) { for (i = 0; i < 256; i++) { a += g_primary->pal->e[i].peRed + g_primary->pal->e[i].peGreen + g_primary->pal->e[i].peBlue; b += ((g_rcPal[i] >> 16) & 255) + ((g_rcPal[i] >> 8) & 255) + (g_rcPal[i] & 255); }
        if (b > 0) { f = a / b; if (f > 1) f = 1; if (f < 0) f = 0; } }
    for (i = 0; i < 256; i++) { DWORD c = g_rcTrue[i]; lit[i] = 0xFF000000u | ((DWORD)(((c >> 16) & 255) * f) << 16) | ((DWORD)(((c >> 8) & 255) * f) << 8) | (DWORD)((c & 255) * f); }
    return lit; }
/* ---- the screen ---- */
static unsigned char *g_rcBob; static long g_rcBobN;  /* Data\Bikers\HIBOB.DAT */
static void RcAssets(void)
{   FILE *f; if (!g_rcPalOk) {   /* the race palette from a course file's PAL chunk (the menus run on another palette), else Data\Palette.RAW */
        unsigned hdr[16], ch[2]; int i; g_rcPalOk = 1;
        if ((f = fopen("world3d\\t1_l1.rrx", "rb")) != NULL) {
            if (fread(hdr, 4, 16, f) == 16 && hdr[0] == 0x31585252 && hdr[1] >= 2) {
                fseek(f, (long)(64 + (size_t)hdr[3] * hdr[2] + hdr[10] * 4), SEEK_SET);
                while (fread(ch, 4, 2, f) == 2 && ch[0] != 0x20444e45) {
                    if (ch[0] == 0x204c4150 && ch[1] >= 1024) { unsigned p[256], mx = 0; if (fread(p, 4, 256, f) != 256) break;
                        for (i = 0; i < 256; i++) { unsigned c = p[i]; if ((c & 0xff) > mx) mx = c & 0xff; if (((c >> 8) & 0xff) > mx) mx = (c >> 8) & 0xff; if (((c >> 16) & 0xff) > mx) mx = (c >> 16) & 0xff; }
                        for (i = 0; i < 256; i++) { unsigned c = p[i]; if (mx < 128) c = (c & 0x7f7f7fu) << 1; g_rcPal[i] = ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff); }   /* (stored at half intensity: rrx_assets.h) */
                        g_rcPalOk = 2; break; }
                    fseek(f, (long)((ch[1] + 3) & ~3u), SEEK_CUR); } }
            fclose(f); }
        if (g_rcPalOk != 2 && (f = fopen("Data\\Palette.RAW", "rb")) != NULL) { unsigned char b[1024];
            if (fread(b, 1, 1024, f) == 1024) for (i = 0; i < 256; i++) g_rcPal[i] = ((unsigned)b[i * 4 + 2] << 16) | ((unsigned)b[i * 4 + 1] << 8) | b[i * 4];   /* (B, G, R, x) */
            fclose(f); } }
    if (!g_rcBob && (f = fopen("Data\\Bikers\\HIBOB.DAT", "rb")) != NULL) {
        fseek(f, 0, SEEK_END); g_rcBobN = ftell(f); fseek(f, 0, SEEK_SET);
        if ((g_rcBob = (unsigned char *)malloc(g_rcBobN)) != NULL && fread(g_rcBob, 1, g_rcBobN, f) != (size_t)g_rcBobN) { free(g_rcBob); g_rcBob = NULL; }
        fclose(f); } }
static const unsigned char *RcSprite(int n, int *w, int *h)   /* sprite n of HIBOB.DAT: 1 byte width, 1 byte height, w*h bytes (FORMATS.md) */
{   long o = 0; int i;
    if (!g_rcBob) return NULL;
    for (i = 0; i <= n && o + 2 <= g_rcBobN; i++) { int sw = g_rcBob[o], sh = g_rcBob[o + 1]; if (i == n) { *w = sw; *h = sh; return sw && sh && o + 2 + sw * sh <= g_rcBobN ? g_rcBob + o + 2 : NULL; } o += 2 + sw * sh; }
    return NULL; }
/* px (w x h, 0x00RRGGBB) shrunk to dw x dh by area averaging and copied 1:1 to (x, y) - GDI's HALFTONE dithers on the 16-bit screen (a faint box round the sprite) */
static void RcBlitShrunk(HDC dc, const unsigned *px, int w, int h, int x, int y, int dw, int dh)
{   unsigned *o; int X, Y; BITMAPINFO bi;
    if (dw < 1 || dh < 1 || !(o = (unsigned *)malloc((size_t)dw * dh * 4))) return;
    for (Y = 0; Y < dh; Y++) for (X = 0; X < dw; X++) { int x0 = X * w / dw, x1 = (X + 1) * w / dw, y0 = Y * h / dh, y1 = (Y + 1) * h / dh, xx, yy, n = 0; unsigned r = 0, g = 0, b = 0;
        if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
        for (yy = y0; yy < y1 && yy < h; yy++) for (xx = x0; xx < x1 && xx < w; xx++) { unsigned c = px[yy * w + xx]; r += c >> 16 & 255; g += c >> 8 & 255; b += c & 255; n++; }
        o[Y * dw + X] = n ? ((r / n) << 16) | ((g / n) << 8) | (b / n) : 0; }
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = dw; bi.bmiHeader.biHeight = -dh; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, x, y, dw, dh, 0, 0, 0, dh, o, &bi, DIB_RGB_COLORS);
    free(o); }
/* sprite n through row, fitted into the cell (cw x ch at x, y) on dc: whole pixels up to 2x where it fits, else shrunk smoothly; transparent bytes (0)
   left as the background colour bg */
static void RcDrawSprite(HDC dc, int n, const unsigned *lut, int x, int y, int cw, int ch, unsigned bg)   /* lut: 0x00RRGGBB per template index (RcLut) */
{   int w, h, i, dw, dh, sc; const unsigned char *s = RcSprite(n, &w, &h); unsigned *px; BITMAPINFO bi;
    if (!s || !(px = (unsigned *)malloc((size_t)w * h * 4))) return;
    for (i = 0; i < w * h; i++) px[i] = s[i] ? lut[s[i]] : bg;
    sc = cw / w < ch / h ? cw / w : ch / h; if (sc > 2) sc = 2;
    if (sc < 1) { double f = (double)cw / w < (double)ch / h ? (double)cw / w : (double)ch / h; dw = (int)(w * f + 0.5); dh = (int)(h * f + 0.5);
        RcBlitShrunk(dc, px, w, h, x + (cw - dw) / 2, y + (ch - dh) / 2, dw, dh); free(px); return; }
    dw = w * sc; dh = h * sc; SetStretchBltMode(dc, COLORONCOLOR);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    StretchDIBits(dc, x + (cw - dw) / 2, y + (ch - dh) / 2, dw, dh, 0, 0, w, h, px, &bi, DIB_RGB_COLORS, SRCCOPY);
    free(px); }
/* Game Options > HD Rider on: sprite n's HD picture in the player's colours (hdrider.inc HrPreview), fitted into the cell (cw x ch at x, y) on background bg */
static int RcDrawHd(HDC dc, int n, int row, int x, int y, int cw, int ch, unsigned bg)
{   int W, H, i, dw, dh; const DWORD *hp = HrPreview(n, row, &W, &H); unsigned *px; double f;
    if (!hp || !(px = (unsigned *)malloc((size_t)W * H * 4))) return 0;
    for (i = 0; i < W * H; i++) { unsigned a = hp[i] >> 24, c = hp[i], r = ((c >> 16 & 255) * a + (bg >> 16 & 255) * (255 - a)) / 255, g = ((c >> 8 & 255) * a + (bg >> 8 & 255) * (255 - a)) / 255, b = ((c & 255) * a + (bg & 255) * (255 - a)) / 255;
        px[i] = (r << 16) | (g << 8) | b; }   /* (its soft outline over the cell's colour) */
    f = (double)cw / W < (double)ch / H ? (double)cw / W : (double)ch / H; dw = (int)(W * f + 0.5); dh = (int)(H * f + 0.5);
    RcBlitShrunk(dc, px, W, H, x + (cw - dw) / 2, y + (ch - dh) / 2, dw, dh);
    free(px); return 1; }

/* the palette (user 2026-12-22 "dont show the colour swatch by default ... give me more colours on the swatch"): shown once a part or the logo is picked (Enter or a
   click), under the rows - 18 hues in four shades and a column of greys; a swatch makes the picked part that custom colour */
#define RC_PCOLS 19
#define RC_PROWS 4
#define RC_PX 30
#define RC_PY 272
#define RC_PW 19
#define RC_PH 21

#define RC_LOGO RC_PARTS          /* the rows: the parts 0..4, the logo, Outfit, Done */
#define RC_OUTFIT (RC_PARTS + 1)
#define RC_DONE (RC_PARTS + 2)
#define RC_ROWS (RC_PARTS + 3)
#define RC_Y0 66
#define RC_DY 28
static int RcRowY(int i) { return i == RC_OUTFIT ? RC_Y0 : i <= RC_LOGO ? RC_Y0 + 36 + i * RC_DY : RC_PY + RC_PROWS * RC_PH + 10; }
static int RcStep(int sel, int dir)   /* Up / Down in screen order: Outfit, the parts, Logo, Done */
{   static const int order[RC_ROWS] = { RC_OUTFIT, 0, 1, 2, 3, 4, RC_LOGO, RC_DONE }; int k;
    for (k = 0; k < RC_ROWS && order[k] != sel; k++) {}
    return order[(k + dir + RC_ROWS) % RC_ROWS]; }
static int RcIsColour(int sel) { return sel >= 0 && sel <= RC_LOGO; }   /* (a row the palette colours: a part or the logo) */
static int *RcPickP(int sel) { return sel == RC_LOGO ? &g_rcLogo : &g_rcPart[sel]; }
static unsigned *RcRGBP(int sel) { return sel == RC_LOGO ? &g_rcLogoRGB : &g_rcRGB[sel]; }
static unsigned RcSwatch(int i)
{   static const double sat[RC_PROWS] = { 0.85, 0.9, 0.85, 0.75 }, lit[RC_PROWS] = { 0.78, 0.58, 0.42, 0.26 };
    static const unsigned grey[RC_PROWS] = { 0xf0f0f0, 0xa8a8a8, 0x606060, 0x1c1c1c };
    int c = i % RC_PCOLS, r = i / RC_PCOLS;
    return c == RC_PCOLS - 1 ? grey[r] : RcFromHSL(c * 20 / 360.0, sat[r], lit[r]); }
#define RC_PDEF (RC_PCOLS * RC_PROWS)   /* the palette's last cell, "Default": the part's / logo's own colours (RC_OWN), a button under the swatches */
#define RC_DEFX 250
#define RC_DEFY (RC_PY + RC_PROWS * RC_PH + 6)
#define RC_DEFW 140
#define RC_DEFH 20
static int RcSwatchAt(int x, int y) { int c = (x - RC_PX) / RC_PW, r = (y - RC_PY) / RC_PH;
    if (x >= RC_DEFX && x < RC_DEFX + RC_DEFW && y >= RC_DEFY && y < RC_DEFY + RC_DEFH) return RC_PDEF;
    return x >= RC_PX && y >= RC_PY && c < RC_PCOLS && r < RC_PROWS ? r * RC_PCOLS + c : -1; }

/* ready-made outfits (Outfit row): per part own (RC_OWN) or a custom colour */
typedef struct { const char *name; int part[RC_PARTS]; unsigned rgb[RC_PARTS]; } RcOutfit;
#define C_ RC_CUSTOM
static const RcOutfit g_rcOutfit[] = {
    { "Original",     { RC_OWN, RC_OWN, RC_OWN, RC_OWN, RC_OWN }, { 0, 0, 0, 0, 0 } },
    { "Fire",         { C_, C_, C_, C_, RC_OWN }, { 0xe02010, 0xff7a00, 0xffd000, 0x202020, 0 } },
    { "Police",       { C_, C_, C_, C_, RC_OWN }, { 0xf0f0f0, 0x1c2c80, 0xf0f0f0, 0x1c2c80, 0 } },
    { "Stealth",      { C_, C_, C_, C_, RC_OWN }, { 0x282828, 0x282828, 0x707070, 0x282828, 0 } },
    { "Jungle",       { C_, C_, C_, C_, RC_OWN }, { 0x4a6b2a, 0x2f5a1e, 0xc8b060, 0x3a3a20, 0 } },
    { "Ice",          { C_, C_, C_, C_, RC_OWN }, { 0xe0f4ff, 0x60b0ff, 0xffffff, 0x2050a0, 0 } },
    { "Pink",         { C_, C_, C_, C_, RC_OWN }, { 0xff40a0, 0xff80c0, 0xffffff, 0x303030, 0 } },
    { "Gold rush",    { C_, C_, C_, C_, RC_OWN }, { 0xffd040, 0x202020, 0xffd040, 0x202020, 0 } },
    { "Royal",        { C_, C_, C_, C_, RC_OWN }, { 0x6020c0, 0x6020c0, 0xffd040, 0x202020, 0 } },
};
#undef C_
#define RC_OUTFITS ((int)(sizeof g_rcOutfit / sizeof g_rcOutfit[0]))
static int RcOutfitNow(void)   /* the outfit the parts match, -1 = the player's own mix */
{   int o, p;
    for (o = 0; o < RC_OUTFITS; o++) { for (p = 0; p < RC_PARTS; p++) if (g_rcPart[p] != g_rcOutfit[o].part[p] || (g_rcPart[p] == RC_CUSTOM && g_rcRGB[p] != g_rcOutfit[o].rgb[p])) break;
        if (p == RC_PARTS) return o; }
    return -1; }
static void RcOutfitSet(int o) { int p; for (p = 0; p < RC_PARTS; p++) { g_rcPart[p] = g_rcOutfit[o].part[p]; if (g_rcPart[p] == RC_CUSTOM) g_rcRGB[p] = g_rcOutfit[o].rgb[p]; } }

/* the player's gang logo (data\mod\shop\gang_<c>.png) in his logo colour, size x size at (x, y) over background bg */
/* (g_rcChar 0: his colour row of the last race, his character's) */
static int RcLogoChar(void) { return g_rcChar >= 1 && g_rcChar <= 8 ? g_rcChar : g_rcRow >= 1 && g_rcRow <= 8 ? g_rcRow : 0; }
static void RcDrawLogo(HDC dc, int x, int y, int size, unsigned bg)
{   static DWORD *lp; static int lw, lh, lc; int c = g_rcLogoPic ? 100 + g_rcLogoPic : RcLogoChar(), i; unsigned *px;   /* (c: the picture - a gang 1..8, a logo 101..) */
    if (!c) return;
    if (lc != c) { char p[64]; SDL_Surface *s, *a; free(lp); lp = NULL; lc = c; if (c > 100) _snprintf(p, sizeof p, "mod\\shop\\logo_%02d.png", c - 100); else _snprintf(p, sizeof p, "mod\\shop\\gang_%d.png", c); p[sizeof p - 1] = 0;
        if ((s = SDL_LoadPNG(p)) != NULL) { if ((a = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888)) != NULL) { int yy;
                if ((lp = (DWORD *)malloc((size_t)a->w * a->h * 4)) != NULL) { lw = a->w; lh = a->h; for (yy = 0; yy < lh; yy++) memcpy(lp + yy * lw, (BYTE *)a->pixels + (size_t)yy * a->pitch, (size_t)lw * 4); }
                SDL_DestroySurface(a); } SDL_DestroySurface(s); } }
    if (!lp || !(px = (unsigned *)malloc((size_t)lw * lh * 4))) return;
    for (i = 0; i < lw * lh; i++) { unsigned a = lp[i] >> 24, cc = g_rcLogo == RC_CUSTOM ? LogoTint(lp[i], g_rcLogoRGB, c > 100) : lp[i] & 0xffffff;
        px[i] = ((((cc >> 16) & 255) * a + ((bg >> 16) & 255) * (255 - a)) / 255) << 16 | ((((cc >> 8) & 255) * a + ((bg >> 8) & 255) * (255 - a)) / 255) << 8 | (((cc & 255) * a + (bg & 255) * (255 - a)) / 255); }
    RcBlitShrunk(dc, px, lw, lh, x, y, size, size); free(px); }
static SDL_Texture *RcLogoTex(int *w, int *h)   /* the same as a texture (the VR Goggles over his wingmen, world3d.inc); NULL = none */
{   static SDL_Texture *t; static int tw, th, lc = -1; static unsigned lk; static SDL_Renderer *lr; int c = g_rcLogoPic ? 100 + g_rcLogoPic : RcLogoChar(), x, y; unsigned k = g_rcLogo == RC_CUSTOM ? g_rcLogoRGB : 0xffffffffu;
    if (c != lc || k != lk || lr != g_ren) { char p[64]; SDL_Surface *s, *a; if (t && lr == g_ren) SDL_DestroyTexture(t); t = NULL; lc = c; lk = k; lr = g_ren;
        if (c > 100) _snprintf(p, sizeof p, "mod\\shop\\logo_%02d.png", c - 100); else _snprintf(p, sizeof p, "mod\\shop\\gang_%d.png", c); p[sizeof p - 1] = 0;
        if (c && (s = SDL_LoadPNG(p)) != NULL) { if ((a = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888)) != NULL) {
                if (g_rcLogo == RC_CUSTOM) for (y = 0; y < a->h; y++) { DWORD *q = (DWORD *)((BYTE *)a->pixels + (size_t)y * a->pitch); for (x = 0; x < a->w; x++) q[x] = (q[x] & 0xff000000u) | (LogoTint(q[x], g_rcLogoRGB, c > 100) & 0xffffff); }
                if ((t = SDL_CreateTextureFromSurface(g_ren, a)) != NULL) { tw = a->w; th = a->h; SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR); }
                SDL_DestroySurface(a); } SDL_DestroySurface(s); } }
    *w = tw; *h = th; return t; }
/* pc >= 0: the palette is open (the keyboard's), its cursor on swatch pc - closed, it is not drawn */
static void RcDraw(Surf *tmp, const Surf *base, int sel, int pc)
{   HDC dc; HFONT title, rowf, fSm, fMid, old; int i, row = g_rcRow >= 0 ? g_rcRow : 0, hd = HrWanted(); unsigned cur[256]; char t[64];
    static const struct { int spr, x, y, w, h; } cell[3] = {   /* the preview: the rider riding, swinging the chain, walking towards the camera (the bike-alone poses went - user 2026-12-22
                                                                  "only 3 is necessary") */
        { 197, 408, 62, 72, 186 }, { 89, 481, 62, 72, 186 }, { 292, 554, 62, 72, 186 } };
    memcpy(tmp->bits, base->bits, (size_t)tmp->pitch * tmp->h); SdDarken(tmp, 0, 0, tmp->w, tmp->h); SdDarken(tmp, 8, 8, 632, 472);
    S_GetDC(&tmp->itf, &dc); SetBkMode(dc, TRANSPARENT);
    title = CreateFontA(44, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_IMPACT)); rowf = CreateFontA(22, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_IMPACT));
    fSm = CreateFontA(13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_ARIAL)); fMid = CreateFontA(15, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_ARIAL));
    old = (HFONT)SelectObject(dc, title); IcText(dc, 18, 8, "Gang Colours", RGB(255, 96, 40), TA_LEFT | TA_TOP);
    if (g_rcTab) RcLut(row, cur);
    for (i = 0; i < RC_ROWS; i++) { int y = RcRowY(i), on = i == sel; COLORREF c = on ? (pc >= 0 ? RGB(255, 200, 120) : RGB(255, 235, 80)) : RGB(235, 235, 240);
        if (on) { POINT a[3]; a[0].x = 16; a[0].y = y + 5; a[1].x = 16; a[1].y = y + 17; a[2].x = 26; a[2].y = y + 11; IcPoly(dc, a, 3, c, c); }
        SelectObject(dc, rowf); IcText(dc, 36, y, i < RC_PARTS ? g_rcName[i] : i == RC_LOGO ? "Logo" : i == RC_OUTFIT ? "Outfit" : "Done", c, TA_LEFT | TA_TOP);
        if (i == RC_DONE || (i < RC_PARTS && !g_rcTab)) continue;
        if (i == RC_OUTFIT) { int o = RcOutfitNow(); _snprintf(t, sizeof t, "%s", o >= 0 ? g_rcOutfit[o].name : "Your own mix"); }
        else if (i == RC_LOGO) { if (g_rcLogoPic) _snprintf(t, sizeof t, "Logo %d of %d", g_rcLogoPic, RC_LOGOS); else _snprintf(t, sizeof t, "Gang's own"); }
        else if (g_rcPart[i] < 0) _snprintf(t, sizeof t, "Own colours"); else if (g_rcPart[i] == RC_CUSTOM) _snprintf(t, sizeof t, "Custom #%06X", g_rcRGB[i]); else _snprintf(t, sizeof t, "Scheme %d", g_rcPart[i] + 1);
        SelectObject(dc, fMid); IcText(dc, 150, y + 4, on ? "<" : "", c, TA_LEFT | TA_TOP); IcText(dc, 166, y + 4, t, on ? c : RGB(190, 230, 255), TA_LEFT | TA_TOP); { SIZE sz; GetTextExtentPoint32A(dc, t, (int)strlen(t), &sz); if (on) IcText(dc, 174 + sz.cx, y + 4, ">", c, TA_LEFT | TA_TOP); }
        if (i == RC_LOGO) { IcBox(dc, 282, y - 1, 24, 24, RGB(28, 32, 56), RGB(90, 90, 130), 0); RcDrawLogo(dc, 283, y, 22, 0x1c2038);
            if (g_rcLogo == RC_CUSTOM) IcBox(dc, 312, y + 3, 64, 16, RGB((g_rcLogoRGB >> 16) & 255, (g_rcLogoRGB >> 8) & 255, g_rcLogoRGB & 255), RGB(20, 20, 30), 0); }   /* (its colour beside it) */
        else if (i < RC_PARTS && hd) { unsigned v = HrPlayerColour(row, i + 1); IcBox(dc, 282, y + 3, 94, 16, RGB((v >> 16) & 255, (v >> 8) & 255, v & 255), RGB(20, 20, 30), 0); }   /* (HD Rider: one bright colour per part) */
        else if (i < RC_PARTS) { int s, b = 5, x; for (s = g_rcLo[i], x = 282; s <= g_rcHi[i]; s++, x += 16) { unsigned v = cur[b * 32 + s]; IcBox(dc, x, y + 3, 14, 16, RGB((v >> 16) & 255, (v >> 8) & 255, v & 255), RGB(20, 20, 30), 0); } } }
    if (pc >= 0 && RcIsColour(sel)) {   /* the palette: the picked part's colour framed white, the keyboard cursor yellow */
        for (i = 0; i < RC_PCOLS * RC_PROWS; i++) { unsigned v = RcSwatch(i); int x = RC_PX + (i % RC_PCOLS) * RC_PW, y = RC_PY + (i / RC_PCOLS) * RC_PH;
            int mine = *RcPickP(sel) == RC_CUSTOM && *RcRGBP(sel) == v;
            if (i == pc) IcBox(dc, x - 2, y - 2, RC_PW, RC_PH, RGB(255, 235, 80), RGB(255, 235, 80), 0); else if (mine) IcBox(dc, x - 1, y - 1, RC_PW - 2, RC_PH - 2, RGB(240, 240, 250), RGB(240, 240, 250), 0);
            IcBox(dc, x, y, RC_PW - 4, RC_PH - 4, RGB((v >> 16) & 255, (v >> 8) & 255, v & 255), RGB(20, 20, 30), 0); }
        {   int own = *RcPickP(sel) == RC_OWN; COLORREF fr = pc == RC_PDEF ? RGB(255, 235, 80) : own ? RGB(240, 240, 250) : RGB(90, 90, 130);   /* the Default button */
            IcBox(dc, RC_DEFX, RC_DEFY, RC_DEFW, RC_DEFH, RGB(40, 44, 70), fr, 4);
            SelectObject(dc, fMid); IcText(dc, RC_DEFX + RC_DEFW / 2, RC_DEFY + 2, sel == RC_LOGO ? "Default (logo's own)" : "Default (own colours)", pc == RC_PDEF ? RGB(255, 235, 80) : RGB(225, 225, 240), TA_CENTER | TA_TOP); } }
    else if (RcIsColour(sel)) { SelectObject(dc, fMid); IcText(dc, 36, RC_PY + 30, "Enter or click: pick a colour", RGB(150, 150, 175), TA_LEFT | TA_TOP); }
    /* preview: the rider in the colours chosen, and the logo under it */
    IcBox(dc, 404, 58, 226, 196, RGB(28, 32, 56), RGB(90, 90, 130), 8);
    if (g_rcTab && g_rcBob) { int k;   /* each sprite centred and scaled to fit its cell (HD Rider: its HD picture) */
        for (k = 0; k < 3; k++) { if (hd && RcDrawHd(dc, cell[k].spr, row, cell[k].x, cell[k].y, cell[k].w, cell[k].h, 0x1c2038)) continue;
            RcDrawSprite(dc, cell[k].spr, cur, cell[k].x, cell[k].y, cell[k].w, cell[k].h, 0x1c2038); } }
    else { SelectObject(dc, fSm); IcText(dc, 516, RC_Y0 + 90, "no preview (game data not found)", RGB(200, 200, 225), TA_CENTER | TA_TOP); }
    IcBox(dc, 404, 262, 226, 126, RGB(28, 32, 56), RGB(90, 90, 130), 8);
    if (g_rcLogoPic || RcLogoChar()) RcDrawLogo(dc, 404 + 113 - 56, 269, 112, 0x1c2038);
    else { SelectObject(dc, fSm); IcText(dc, 516, 316, "your gang's logo: pick a character first", RGB(200, 200, 225), TA_CENTER | TA_TOP); }
    SelectObject(dc, fSm); IcBox(dc, 18, 394, 614, 48, RGB(16, 16, 34), RGB(90, 90, 130), 8);
    IcText(dc, 28, 400, pc >= 0 ? "Palette: arrows try a colour, Enter keeps it, Esc goes back to what it was.  The shading stays."
                                : sel == RC_LOGO ? "Logo: Left/Right picks the picture (your gang's own or one of 20), Enter or click its colour, Delete its own colours."
                                : "Pick a part or the logo, then Enter or click for its colours.  Left/Right: own colours, the game's 15 schemes or custom.", RGB(225, 225, 240), TA_LEFT | TA_TOP);
    IcText(dc, 28, 417, "Applies from the next race.  Outfit: ready-made sets.  The logo's colour shows wherever your gang's symbol does.", RGB(225, 225, 240), TA_LEFT | TA_TOP);
    IcText(dc, 18, 462, pc >= 0 ? "Arrows: colour   Enter / click: keep   Esc: back" : "Up/Down: part   Enter: its colours   Left/Right: change   Esc: done", RGB(150, 150, 175), TA_LEFT | TA_TOP);
    SelectObject(dc, old); DeleteObject(title); DeleteObject(rowf); DeleteObject(fSm); DeleteObject(fMid); GdiFlush(); }
static int RcRowAt(int x, int y) { int i; if (x < 0 || x >= 400) return -1; for (i = 0; i < RC_ROWS; i++) { int yy = RcRowY(i); if (y >= yy && y < yy + RC_DY - 6) return i; } return -1; }
static int RcAdjust(int sel, int dir)   /* 1 = the screen is finished */
{   if (sel < RC_PARTS) { g_rcPart[sel] += dir; if (g_rcPart[sel] < RC_OWN) g_rcPart[sel] = RC_CUSTOM; if (g_rcPart[sel] > RC_CUSTOM) g_rcPart[sel] = RC_OWN; return 0; }   /* own, schemes 1..15, custom */
    if (sel == RC_LOGO) { g_rcLogoPic = (g_rcLogoPic + dir + RC_LOGOS + 1) % (RC_LOGOS + 1); return 0; }   /* (the picture: the gang's own, logos 1..20) */
    if (sel == RC_OUTFIT) { int o = RcOutfitNow(); o = o < 0 ? (dir > 0 ? 0 : RC_OUTFITS - 1) : (o + dir + RC_OUTFITS) % RC_OUTFITS; RcOutfitSet(o); return 0; }
    return 1; }
static int RcSwatchOf(int p) { int i; if (*RcPickP(p) == RC_OWN) return RC_PDEF; if (*RcPickP(p) == RC_CUSTOM) for (i = 0; i < RC_PCOLS * RC_PROWS; i++) if (RcSwatch(i) == *RcRGBP(p)) return i; return RC_PCOLS + 11; }   /* (else mid blue) */
/* Restroom > Gang Colours (ui\options.c rr_RestroomBlankItem: RR_RiderColoursFor, with the player's character - his logo) */
__declspec(dllexport) int __stdcall RR_RiderColours(void)
{   Surf *tmp, base; MSG m; int done = 0, dirty = 1, sel = RC_OUTFIT, pc = -1, keepPart = 0; unsigned keepRGB = 0; Surf *prevModal = g_modalSurf; DWORD lastDraw = 0;
    const char *test = getenv("RR_TEST_RIDERCOL");   /* test: picture + close; "pal" = with the palette open on the jacket */
    int was[RC_PARTS + 2]; unsigned wasRGB[RC_PARTS + 1];
    if (!g_rcLoaded) RcLoad();
    memcpy(was, g_rcPart, sizeof g_rcPart); was[RC_PARTS] = g_rcLogo; was[RC_PARTS + 1] = g_rcLogoPic; memcpy(wasRGB, g_rcRGB, sizeof g_rcRGB); wasRGB[RC_PARTS] = g_rcLogoRGB;
    RcAssets();
    if (!g_primary || !(tmp = NewSurf(g_primary->w, g_primary->h, 16))) return 0;
    base = *tmp; base.bits = (BYTE *)malloc((size_t)tmp->pitch * tmp->h); if (!base.bits) { FreeSurf(tmp); return 0; }
    { Surf *keep = g_modalSurf; g_modalSurf = NULL; SdBaseFrame(&base); g_modalSurf = keep; }
    g_modalSurf = tmp; LOG("rider colours: open");
    if (test && !_stricmp(test, "logo")) { sel = RC_LOGO; keepPart = g_rcLogo; keepRGB = g_rcLogoRGB; pc = RcSwatchOf(RC_LOGO); }   /* (test: the palette open on the logo) */
    if (test && !_stricmp(test, "pal")) { sel = 1; keepPart = g_rcPart[1]; keepRGB = g_rcRGB[1]; pc = RcSwatchOf(1); }
    while (!done) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); done = 1; break; }
            if (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) { int vk = (int)m.wParam; dirty = 1;
                if (pc >= 0) {   /* palette: every move tries the colour on the chosen part */
                    static int lastC = RC_PCOLS / 2; int c = pc == RC_PDEF ? lastC : pc % RC_PCOLS, r = pc == RC_PDEF ? RC_PROWS : pc / RC_PCOLS;   /* (row RC_PROWS: the Default button) */
                    if (vk == VK_ESCAPE) { *RcPickP(sel) = keepPart; *RcRGBP(sel) = keepRGB; pc = -1; continue; }
                    if (vk == VK_RETURN || vk == VK_SPACE) { pc = -1; continue; }
                    if (vk == VK_LEFT) { if (r < RC_PROWS) c = (c + RC_PCOLS - 1) % RC_PCOLS; } else if (vk == VK_RIGHT) { if (r < RC_PROWS) c = (c + 1) % RC_PCOLS; }
                    else if (vk == VK_UP) r = (r + RC_PROWS) % (RC_PROWS + 1); else if (vk == VK_DOWN) r = (r + 1) % (RC_PROWS + 1); else continue;
                    lastC = c;
                    if (r == RC_PROWS) { pc = RC_PDEF; *RcPickP(sel) = RC_OWN; continue; }
                    pc = r * RC_PCOLS + c; *RcPickP(sel) = RC_CUSTOM; *RcRGBP(sel) = RcSwatch(pc); continue; }
                if (vk == VK_ESCAPE) done = 1;
                else if (vk == VK_DELETE && sel == RC_LOGO) g_rcLogo = RC_OWN;   /* (the logo back in its picture's own colours) */
                else if (vk == VK_UP) sel = RcStep(sel, -1); else if (vk == VK_DOWN || vk == VK_TAB) sel = RcStep(sel, 1);
                else if (vk == VK_LEFT) RcAdjust(sel, -1); else if (vk == VK_RIGHT) RcAdjust(sel, 1);
                else if (vk == VK_RETURN || vk == VK_SPACE) { if (RcIsColour(sel)) { keepPart = *RcPickP(sel); keepRGB = *RcRGBP(sel); pc = RcSwatchOf(sel); } else done = RcAdjust(sel, 1); }
                continue; }
            if (MSG_LDOWN(m) || MSG_RDOWN(m)) { int x, y, r; dirty = 1; MsgFramePos(&m, &x, &y);
                if (pc >= 0 && (r = RcSwatchAt(x, y)) >= 0) { if (r == RC_PDEF) *RcPickP(sel) = RC_OWN; else { *RcPickP(sel) = RC_CUSTOM; *RcRGBP(sel) = RcSwatch(r); } pc = -1; continue; }   /* (a swatch: that colour, the palette closes) */
                if ((r = RcRowAt(x, y)) >= 0) { pc = -1; sel = r;
                    if (RcIsColour(r) && !MSG_RDOWN(m)) { keepPart = *RcPickP(r); keepRGB = *RcRGBP(r); pc = RcSwatchOf(r); }   /* (a part or the logo: its palette) */
                    else done = RcAdjust(r, MSG_RDOWN(m) ? -1 : 1); }
                continue; }
            if (m.message == WM_MOUSEMOVE) { int x, y, r; MsgFramePos(&m, &x, &y); if (pc < 0 && m.wParam == 0 && (r = RcRowAt(x, y)) >= 0 && r != sel) { sel = r; dirty = 1; } continue; }
            if (m.message == WM_KEYUP || m.message == WM_SYSKEYUP || m.message == WM_CHAR || m.message == WM_LBUTTONUP || m.message == WM_RBUTTONUP) continue;
            DispatchMessageA(&m); }
        if (GetTickCount() - lastDraw > 250) dirty = 1;   /* a resized / uncovered window */
        if (dirty && !done) { RcDraw(tmp, &base, sel, pc); Present(tmp); dirty = 0; lastDraw = GetTickCount();
            { const char *dd = getenv("RR_DUMP_DIR"); if (test && dd) { char p[MAX_PATH]; _snprintf(p, sizeof p, "%s\\ridercol.bmp", dd); p[sizeof p - 1] = 0; DumpBmp(tmp, p); done = 1; } } }
        Sleep(15); }
    RcSave();
    g_modalSurf = prevModal; g_lastShown = g_primary; free(base.bits); FreeSurf(tmp);
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
    if (g_primary && !prevModal) Present(g_primary);   /* (back to the screen it was opened from) */
    {   int body = memcmp(was, g_rcPart, sizeof g_rcPart) || memcmp(wasRGB, g_rcRGB, sizeof g_rcRGB), logo = was[RC_PARTS] != g_rcLogo || was[RC_PARTS + 1] != g_rcLogoPic || wasRGB[RC_PARTS] != g_rcLogoRGB;
        if (body) g_rcPaint = 1;   /* (his and his wingmen's pictures in the new colours: painted now, behind the menus) */
        ModalEatClick(); LOG("rider colours: closed%s", body || logo ? " (changed)" : ""); return body || logo ? 2 : 1; } }
/* the same with the player's character known (his gang's logo) */
__declspec(dllexport) int __stdcall RR_RiderColoursFor(int character) { g_rcChar = character; if (character >= 1 && character <= 8) g_rcRow = character; return RR_RiderColours(); }
/* the game: who the player is now (user 2026-12-25 "When starting a new game the player gang colours should just be one of the characters selected. It should be saved against the fule"):
   fresh = a new game, this character picked (ui\menu_actions.c) - his gang's own colours and logo, not the last game's; 0 = a save loaded (system\savegame.c), its colours are in
   (RR_PlayerCfg).  Either way the pictures are painted behind the menus */
__declspec(dllexport) void __stdcall RR_GangLook(int character, int fresh)
{   int i; if (character < 1 || character > 8) return;
    if (!g_rcLoaded) RcLoad();
    g_rcChar = g_rcRow = character; g_rcPaint = 1;
    if (fresh && !getenv("RR_RIDERCOL")) { for (i = 0; i < RC_PARTS; i++) g_rcPart[i] = RC_OWN; g_rcLogo = RC_OWN; g_rcLogoPic = 0; }
    if (fresh) RcSave();
    LOG("gang colours: character %d, %s", character, fresh ? "a new game - his gang's own" : "from the save"); }
