/* weapons.inc - True 3D races: the riders' weapon (the overlay picture the game draws over a rider while he swings, render\rider_sprites.c
 * rr_PlayerSpriteDraw -> RR_WeaponFrame) can be drawn as another object.  Included by rrddraw.c after weather.inc.  Drawing only.
 * Test switches: RR_WPLOG=1 logs the weapon records and the player's pictures; RR_WPDUMP=<folder> writes those pictures as .bmp. */
static int WpLogOn(void) { static int v = -1; if (v < 0) v = getenv("RR_WPLOG") != NULL; return v; }
static void WpDump(const char *tag, const BYTE *bits, int w, int h, int pitch)
{   const char *dir = getenv("RR_WPDUMP"); char fn[MAX_PATH]; FILE *o; BITMAPFILEHEADER bh; BITMAPINFOHEADER ih; int x, y; const PALETTEENTRY *pe;
    if (!dir || !bits || w <= 0 || h <= 0 || !g_primary || !g_primary->pal) return;
    pe = g_primary->pal->e;
    _snprintf(fn, sizeof fn, "%s\\%s_%p_%dx%d.bmp", dir, tag, (const void *)bits, w, h); fn[sizeof fn - 1] = 0;
    if (!(o = fopen(fn, "wb"))) return;
    memset(&bh, 0, sizeof bh); memset(&ih, 0, sizeof ih); bh.bfType = 0x4d42; bh.bfOffBits = sizeof bh + sizeof ih; bh.bfSize = bh.bfOffBits + w * h * 4;
    ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = h; ih.biPlanes = 1; ih.biBitCount = 32;
    fwrite(&bh, sizeof bh, 1, o); fwrite(&ih, sizeof ih, 1, o);
    for (y = h - 1; y >= 0; y--) for (x = 0; x < w; x++) { int p = bits[y * (pitch ? pitch : w) + x]; DWORD c = p ? ((DWORD)pe[p].peRed << 16) | ((DWORD)pe[p].peGreen << 8) | pe[p].peBlue : 0xff00ff; fwrite(&c, 4, 1, o); }
    fclose(o); }
/* the game: this frame's weapon overlay of a rider (spr = the sprite record SpriteQueue gets, n = frame 1.., key = the weapon's kind) */
__declspec(dllexport) void __stdcall RR_WeaponFrame(const void *spr, int n, int key)
{   static const void *seen[128]; static int ns; int i;
    if (!WpLogOn() || !spr) return;
    for (i = 0; i < ns; i++) if (seen[i] == spr) return;
    if (ns < 128) seen[ns++] = spr;
    {   const int *w = (const int *)spr; const int *src = (const int *)w[2];
        LOG("weapon spr %p n %d key %d: %08x %08x %08x %08x  src %08x %08x", spr, n, key, w[0], w[1], w[2], w[3], src ? src[0] : 0, src ? src[1] : 0); } }
/* every distinct picture drawn for the player (W3Sprite) - to find which one the weapon is */
static void WpSeePlayer(const GpuTex *tx)
{   static const BYTE *seen[512]; static int ns; int i;
    if (!WpLogOn() || !tx || !tx->bits) return;
    for (i = 0; i < ns; i++) if (seen[i] == tx->bits) return;
    if (ns < 512) seen[ns++] = tx->bits;
    LOG("player picture %p %dx%d", (const void *)tx->bits, tx->w, tx->h);
    WpDump("pl", tx->bits, tx->w, tx->h, tx->pitch); }

/* ---- the weapons to choose from (Esc pause: WEAPON): 0 = the game's own, 1 = a hammer (made here), then every picture in mod\weapons\*.png (any
   size, the object drawn upright: grip at the bottom, the striking end at the top; transparent background) ---- */
#define WP_MAX 32
#define WP_NPH 12   /* the nunchucks' angles (WpNunStep) */
typedef struct WpImg { char name[40]; int w, h; DWORD *px; float len, back; } WpImg;   /* px: ARGB, row 0 = top; len: grip to tip in club lengths (0 = 1.08), back: the part behind the grip (of len) */
static WpImg g_wp[WP_MAX]; static int g_wpN = -1;
static void WpHammer(WpImg *m)   /* a claw hammer: wooden handle, steel head across the top */
{   int W = 40, H = 112, x, y; DWORD *p = (DWORD *)calloc((size_t)W * H, 4);
    strcpy(m->name, "Hammer"); m->w = W; m->h = H; m->px = p; if (!p) return;
    for (y = 22; y < H; y++) for (x = 16; x < 24; x++) {   /* the handle: varnished wood, a darker grip near the end */
        int g = ((x * 7 + y * 3) % 11) < 2 ? -18 : 0, r = 150 + g + (x == 16 || x == 23 ? -40 : x == 18 ? 30 : 0), gg = 98 + g + (x == 18 ? 20 : 0), b = 52 + g;
        if (y > H - 30) { r = 40 + (x == 18 ? 25 : 0); gg = 36; b = 34; if ((y / 3) & 1) { r -= 10; gg -= 10; b -= 10; } }
        p[y * W + x] = 0xff000000u | ((DWORD)r << 16) | ((DWORD)gg << 8) | (DWORD)b; }
    for (y = 6; y < 24; y++) for (x = 2; x < 38; x++) {   /* the head: a face on the left, the split claw curving down on the right */
        int in = 0, shade;
        if (x < 24) in = y >= 6 && y < 24 && !(x < 6 && (y < 8 || y > 21));
        else { float cx = (x - 24) / 14.0f; int top = 6 + (int)(cx * cx * 10), bot = 15 + (int)(cx * cx * 12); in = y >= top && y < bot && !(x > 30 && y > top + 3 && y < bot - 2 && (x & 1)); }
        if (!in) continue;
        shade = 150 + (24 - y) * 3 - (x < 6 ? 30 : 0) + (y < 9 ? 40 : 0);
        if (shade > 235) shade = 235;
        p[y * W + x] = 0xff000000u | ((DWORD)(shade - 6) << 16) | ((DWORD)shade << 8) | (DWORD)(shade + 12 > 255 ? 255 : shade + 12); } }
static void WpTireIron(WpImg *m)   /* a tire iron: a long black steel bar, the lug wrench socket at the top bent off to one side, a flat pry end at the bottom */
{   int W = 36, H = 124, x, y; DWORD *p = (DWORD *)calloc((size_t)W * H, 4);
    strcpy(m->name, "Tire Iron"); m->w = W; m->h = H; m->px = p; if (!p) return;
    for (y = 20; y < H - 2; y++) for (x = 15; x < 21; x++) {   /* the bar: dark steel with a highlight down one side */
        int s = 58 + (x == 16 ? 70 : x == 17 ? 40 : x == 20 ? -18 : 0) + ((y * 5) % 17 < 2 ? 12 : 0);
        p[y * W + x] = 0xff000000u | ((DWORD)s << 16) | ((DWORD)s << 8) | (DWORD)(s + 10); }
    for (y = H - 12; y < H; y++) for (x = 13; x < 23; x++) if (x - 13 < (H - y) + 2 && 22 - x < (H - y) + 2) {   /* the flat pry end */
        int s = 90 + (y & 1) * 10; p[y * W + x] = 0xff000000u | ((DWORD)s << 16) | ((DWORD)s << 8) | (DWORD)(s + 8); }
    for (y = 2; y < 26; y++) for (x = 4; x < 32; x++) {   /* the bend and the socket: a short arm out to the left with the hex socket at its end */
        float bx = 18 - (26 - y) * 0.45f, d = fabsf(x - bx); int in = d < 3.2f && y >= 8, sock = x >= 4 && x < 15 && y >= 2 && y < 13; int s;
        if (!in && !sock) continue;
        s = sock ? ((x == 4 || x == 14 || y == 2 || y == 12) ? 40 : 105 + (x - 4) * 6) : 70 + (d < 1 ? 60 : 0);
        p[y * W + x] = 0xff000000u | ((DWORD)s << 16) | ((DWORD)s << 8) | (DWORD)(s + 10); }
    for (y = 5; y < 10; y++) for (x = 7; x < 12; x++) p[y * W + x] = 0xff141418u; }   /* (the socket's hole) */
static void WpList(void)
{   char dirs[2][MAX_PATH]; int nd = 0, d;
    if (g_wpN >= 0) return;
    g_wpN = 0; strcpy(g_wp[g_wpN].name, "Original"); g_wpN++;   /* (0: the game's own picture) */
    WpHammer(&g_wp[g_wpN]); if (g_wp[g_wpN].px) g_wpN++;
    WpTireIron(&g_wp[g_wpN]); if (g_wp[g_wpN].px) g_wpN++;   /* (2: Hurt Hardware's tire iron - arsenal_api.h pic numbers) */
    {   /* 3..7: Hurt Hardware's second counter (user, 2026-12-04), the shop's own pictures (data\mod\shop, upright: grip at the bottom); a slot is kept
           when its file is missing (the game's club is drawn then) so the numbers stay */
        static const struct { const char *key; float len, back; } k2[7] = {
            { "taser", 0.60f, 0.14f }, { "metal_bat", 1.12f, 0.06f }, { "nunchucks", 1.05f, 0.30f }, { "shield", 0.62f, 1.0f }, { "sledgehammer", 1.15f, 0.10f },
            { "wrench", 0.95f, 0.08f }, { "katana", 1.6f, 0.084f } };   /* (8: the wrench, user 2026-12-20; 9 WP_KATANA: the assassins' - 1.6 x the club from the hand, the short handle
                                                                     behind it ("The handle needs to be shorter and the blade longer please its way too short", user 2026-12-20 - the picture reshaped by
                                                                     analysis\shop\katana_reshape.py, drawn on the bigger canvases WP_KATSLOT; preview: rider_hd\scripts\katana_pose.py <root> <out> 1.6 0.084) */   /* (the shield - a stop sign: held at its middle) */
        int i, y;
        for (i = 0; i < 7; i++) { char path[MAX_PATH]; SDL_Surface *s, *c = NULL; WpImg *m = &g_wp[g_wpN++];
            memset(m, 0, sizeof *m); lstrcpynA(m->name, k2[i].key, sizeof m->name); m->len = k2[i].len; m->back = k2[i].back;
            _snprintf(path, sizeof path, "mod\\shop\\%s.png", k2[i].key); path[sizeof path - 1] = 0;
            if ((s = SDL_LoadPNG(path)) != NULL) { c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); }
            if (!c) { LOG("weapon picture: %s missing", path); continue; }
            m->w = c->w; m->h = c->h; m->px = (DWORD *)malloc((size_t)c->w * c->h * 4);
            if (m->px) for (y = 0; y < c->h; y++) memcpy(m->px + y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4);
            SDL_DestroySurface(c); } }
    if (GetModuleFileNameA(NULL, dirs[nd], MAX_PATH - 20)) { char *p = strrchr(dirs[nd], 0x5C); if (p) { strcpy(p + 1, "mod\\weapons"); nd++; } }
    strcpy(dirs[nd++], "mod\\weapons");
    for (d = 0; d < nd; d++) { WIN32_FIND_DATAA fd; char pat[MAX_PATH]; HANDLE h; _snprintf(pat, sizeof pat, "%s\\*.png", dirs[d]); pat[sizeof pat - 1] = 0;
        if ((h = FindFirstFileA(pat, &fd)) == INVALID_HANDLE_VALUE) continue;
        do { char path[MAX_PATH]; SDL_Surface *s, *c; WpImg *m; int y, k, dup = 0;
            if (g_wpN >= WP_MAX) break;
            for (k = 1; k < g_wpN; k++) if (!_strnicmp(g_wp[k].name, fd.cFileName, sizeof g_wp[k].name - 1)) dup = 1;
            if (dup) continue;
            _snprintf(path, sizeof path, "%s\\%s", dirs[d], fd.cFileName); path[sizeof path - 1] = 0;
            if (!(s = SDL_LoadPNG(path))) continue;
            c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); if (!c) continue;
            m = &g_wp[g_wpN]; memset(m, 0, sizeof *m); lstrcpynA(m->name, fd.cFileName, sizeof m->name); { char *e = strrchr(m->name, '.'); if (e) *e = 0; }
            m->w = c->w; m->h = c->h; m->px = (DWORD *)malloc((size_t)c->w * c->h * 4);
            if (m->px) { for (y = 0; y < c->h; y++) memcpy(m->px + y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4); g_wpN++; LOG("weapon picture: %s (%dx%d)", path, c->w, c->h); }
            SDL_DestroySurface(c); } while (FindNextFileA(h, &fd));
        FindClose(h); }
    LOG("weapons: %d to choose from", g_wpN); }
static int WpCount(void) { WpList(); return g_wpN; }
static const char *WpName(int i) { WpList(); return i >= 0 && i < g_wpN ? g_wp[i].name : "Original"; }
/* the player's weapon as chosen in the Esc pause (WEAPON): 0 = the game decides (Original); any other choice gives the player the game's weapon 1 - the
   pipe - whose pictures are then drawn as the chosen object (race\player_control.c rr_PlayerControlTick sets it when this changes and at a race start) */
static int WpChoice(void) { static int t = -2; if (t == -2) { const char *e = getenv("RR_WEAPON"); t = e ? atoi(e) : -1; } return t >= 0 ? t : g_vid.weapon; }   /* (test switch RR_WEAPON=<n>: that one) */
__declspec(dllexport) int __stdcall RR_PlayerWeapon(void) { const char *e = getenv("RR_WEAPON"); if (e && atoi(e) == 0 && *e == '0') return -1; return WpChoice() > 0 ? 1 : 0; }   /* (-1: bare
                                                                     fists - the Course Editor's race option "Fists" is RR_WEAPON=0: arsenal.c gives the class 0) */
/* a Big Game: the player's weapons (src\race\arsenal.c, bound at start-up) decide instead - the carried one's class and picture; the Esc pause row
   WEAPON goes through the weapons the player owns (the game gives the player the new one's class when it changes) */
static RrArsenal *g_ars;
__declspec(dllexport) void __stdcall RR_ArsenalBind(RrArsenal *a) { g_ars = a; }
static int WpBigGame(void) { return g_ars && g_ars->bigGame; }
static int WpPicture(void)   /* the picture over the player's club (0 = the game's own) */
{   if (WpBigGame()) { int w = g_ars->s.equipped; return w < RRA_N && g_rraWeapons[w].cls == 1 ? g_rraWeapons[w].pic : 0; }
    return WpChoice(); }
static int WpTorch(void) { return WpBigGame() && (g_ars->s.charms >> RRC_TORCH & 1); }   /* the Miner's Lamp charm (weather.inc WxCompute, world3d.inc headlight) */
static const char *WpRowName(void) { return WpBigGame() ? g_rraWeapons[g_ars->s.equipped < RRA_N ? g_ars->s.equipped : 0].name : WpName(g_vid.weapon); }
static void WpRowStep(int d)
{   if (WpBigGame()) { int w = g_ars->s.equipped, k; for (k = 0; k < RRA_N; k++) { w = (w + d + RRA_N) % RRA_N; if (RraOwns(&g_ars->s, w)) break; } g_ars->s.equipped = (unsigned char)w; g_ars->unsaved = 1; return; }
    { int n = WpCount(); g_vid.weapon = n > 0 ? (g_vid.weapon + d + n) % n : 0; } }
/* the club in the riders' swing sprites (HiBob 140..142 one side, 159..161 the other; found with RR_WPSWING + RR_WPLOG, ends picked on
   analysis\tools\rider_club.ps1's pictures): sprite size, grip and tip in sprite pixels */
static const struct { int spr, sw, sh; float gx, gy, tx, ty; } g_wpClub[] = {
    { 140,  64, 162,  6, 22, 36,  0 }, { 141,  56, 156, 12, 14, 43,  0 }, { 142, 130, 132, 38, 48,  0, 38 },
    { 159,  62, 152, 49, 20, 16,  0 }, { 160,  60, 152, 36, 10,  0,  1 }, { 161, 128, 132, 94, 47, 126, 37 },
    { 143,  70, 138, 50, 29, 68,  0 }, { 162,  76, 138, 19, 32,  1,  1 } };   /* (the grips moved onto the middle of each fist, frame by frame - user, 2026-12-20 "place the weapons
                                                                    better into the hands per sprite": analysis\rider_hd\scripts\grip_sheet.py close-ups + grip_find.py; 141's was in the air, 142's / 161's at
                                                                    the club's end past the fist) */   /* (143 / 162: the backhand's wind-up, the club up behind the shoulder - user, 2026-12-05: with the
                                                                    nunchucks "sometimes it switches to the bat" when attacking; ends picked by eye: rider_club.ps1's fit is pulled off by the bike there) */
/* the assassins' katana swings on bigger canvases (user, 2026-12-20 "the blade longer please its way too short" - it ran off the tile): HD pictures WP_KATSLOT + k are swing pose
   g_wpKatBase[k] with WP_KATPAD sprite pixels of room on every side (analysis\rider_hd\scripts\katana_canvas.py; hdrider.inc HR_KAT0) */
#define WP_KATSLOT 328
#define WP_KATPAD 40
static const int g_wpKatBase[8] = { 140, 141, 142, 143, 159, 160, 161, 162 };
static int WpKatSlot(int spr) { int k; for (k = 0; k < 8; k++) if (g_wpKatBase[k] == spr) return WP_KATSLOT + k; return -1; }
static int WpClubSprite(int spr) { int i; for (i = 0; i < (int)(sizeof g_wpClub / sizeof g_wpClub[0]); i++) if (g_wpClub[i].spr == spr) return 1; return 0; }
/* the player's swing picture px (w x h ARGB, alpha 0 = see-through): the club taken out (every pixel within 2 of its line) and weapon wpn's picture
   drawn along the same line - upright picture, grip at the bottom, its length the club's + 8 % - 3 x 3 samples a pixel, opaque where half covered */
static void WpClubSwapIn(DWORD *px, int w, int h, const WpImg *m, int nph, int x0, int y0, int x1, int y1, float gx, float gy, float ax, float ay, float nx, float ny, float L, float Lw, float Lt, float bk, float sx);
static void WpClubSwap(DWORD *px, int w, int h, int spr, int wpn)
{   int i, x, y, x0, x1, y0, y1, nph = (wpn >> 8) - 1; float sx, sy, gx, gy, tx, ty, ax, ay, L, Lw, nx, ny, pad, bk, Lt, bx, by; const WpImg *m;
    wpn &= 255;   /* (bits 8..: the nunchucks' angle + 1) */
    WpList(); if (wpn <= 0 || wpn >= g_wpN || !(m = &g_wp[wpn])->px || m->w <= 0 || m->h <= 0) return;
    {   int cp = 0;   /* (hdrider.inc HR_KAT0 + k: swing pose WP_KATCANVAS[k] on a canvas WP_KATPAD sprite pixels bigger each side - the assassins' longer blade) */
        if (spr >= WP_KATSLOT && spr < WP_KATSLOT + 8) { spr = g_wpKatBase[spr - WP_KATSLOT]; cp = WP_KATPAD; }
        for (i = 0; i < (int)(sizeof g_wpClub / sizeof g_wpClub[0]) && g_wpClub[i].spr != spr; i++) {}
        if (i == (int)(sizeof g_wpClub / sizeof g_wpClub[0])) return;
        sx = (float)w / (g_wpClub[i].sw + 2 * cp); sy = (float)h / (g_wpClub[i].sh + 2 * cp);   /* (the tile at another size than the sprite) */
        gx = (g_wpClub[i].gx + cp) * sx + 0.5f; gy = (g_wpClub[i].gy + cp) * sy + 0.5f; tx = (g_wpClub[i].tx + cp) * sx + 0.5f; ty = (g_wpClub[i].ty + cp) * sy + 0.5f; }
    ax = tx - gx; ay = ty - gy; L = sqrtf(ax * ax + ay * ay); if (L < 4) return;
    ax /= L; ay /= L; nx = -ay; ny = ax; Lw = L * (m->len > 0 ? m->len : 1.08f);
    bk = m->back; Lt = Lw * (1 + bk);   /* (the picture: from bk * Lw behind the grip to Lw ahead of it - a pool cue held a third of the way up) */
    tx = gx + ax * Lw; ty = gy + ay * Lw; bx = gx - ax * Lw * bk; by = gy - ay * Lw * bk;
    pad = Lt * m->w / m->h * 0.5f + 3;
    x0 = (int)floorf((bx < tx ? bx : tx) - pad); x1 = (int)ceilf((bx > tx ? bx : tx) + pad); y0 = (int)floorf((by < ty ? by : ty) - pad); y1 = (int)ceilf((by > ty ? by : ty) + pad);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > w - 1) x1 = w - 1; if (y1 > h - 1) y1 = h - 1;
    {   /* the fist over the handle (user, 2026-12-20 "place the weapons better into the hands" / "the glove should cover the handle"): the picture's own pixels within
           4.5 sprite pixels of the grip, and all of them behind the grip (the arm over the weapon's butt), kept here and put back over the weapon below - all but the old
           club's pale grey, so brown gloves (142) count too - so the hand closes around the handle instead of the weapon lying over the hand */
        float hr = 4.5f * sx; int hx0 = x0, hy0 = y0, hx1 = x1, hy1 = y1, hw, hh; DWORD *hand;
        hw = hx1 - hx0 + 1; hh = hy1 - hy0 + 1;
        hand = (nph < 0 && hw > 0 && hh > 0) ? (DWORD *)malloc((size_t)hw * hh * 4) : NULL;
        if (hand) for (y = 0; y < hh; y++) memcpy(hand + y * hw, px + (size_t)(hy0 + y) * w + hx0, (size_t)hw * 4);
        WpClubSwapIn(px, w, h, m, nph, x0, y0, x1, y1, gx, gy, ax, ay, nx, ny, L, Lw, Lt, bk, sx);
        if (hand) { for (y = 0; y < hh; y++) for (x = 0; x < hw; x++) { DWORD c = hand[y * hw + x]; float dx = hx0 + x + 0.5f - gx, dy = hy0 + y + 0.5f - gy;
                int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
                if ((c >> 24) >= 128 && !(r * 0.299f + g * 0.587f + b * 0.114f >= 100 && mx - mn < 60) && (dx * dx + dy * dy <= hr * hr || dx * ax + dy * ay < 0))
                    px[(size_t)(hy0 + y) * w + hx0 + x] = c; }
            free(hand); } }
}
static void WpClubSwapIn(DWORD *px, int w, int h, const WpImg *m, int nph, int x0, int y0, int x1, int y1, float gx, float gy, float ax, float ay, float nx, float ny, float L, float Lw, float Lt, float bk, float sx)
{   int x, y, e = (int)(5.0f * sx) + 1, cx0 = x0 - e, cy0 = y0 - e, cx1 = x1 + e, cy1 = y1 + e;
    if (cx0 < 0) cx0 = 0; if (cy0 < 0) cy0 = 0; if (cx1 > w - 1) cx1 = w - 1; if (cy1 > h - 1) cy1 = h - 1;
    for (y = nph >= 0 ? 0 : cy0; y <= (nph >= 0 ? h - 1 : cy1); y++) for (x = nph >= 0 ? 0 : cx0; x <= (nph >= 0 ? w - 1 : cx1); x++) {   /* the club out */
        float dx = x + 0.5f - gx, dy = y + 0.5f - gy, t = dx * ax + dy * ay, s = dx * nx + dy * ny; DWORD c = px[y * w + x];
        if (t > -1.0f && (t < L * 1.2f + 2.0f * sx || nph >= 0) && fabsf(s) <= 2.6f * sx) { px[y * w + x] = 0; continue; }
        if (t > 3.0f * sx && (t < L * 1.25f + 3.0f * sx || nph >= 0) && fabsf(s) <= 5.0f * sx) {   /* the club's pale edges just outside that band (user, 2026-12-20 "yes please
                clean them up": thin strips of the picture's own club were left beside the cut on 142, 143, 159..162 - analysis\rider_hd\scripts\cut_diag.py): light grey
                pixels and half see-through ones, from 3 sprite px past the grip on - the dark jacket / glove / helmet stay */
            int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            if ((c >> 24) < 200 || (r * 0.299f + g * 0.587f + b * 0.114f >= 70 && mx - mn < 70)) px[y * w + x] = 0; } }   /* (the nunchucks - nothing over the line: from the hand on out
            to the picture's edge, a little wider - the HD picture's pipe ran on past the sprite's tip and its pale edges showed, user 2026-12-04 "i dont think the pipe was
            completely culled if you look carefully you can see the pipe still") */   /* (past the tip a little: the club's last faint pixels showed past the nunchucks) */   /* (sx: an HD rider's 4x picture, hdrider.inc) */
    if (nph >= 0) return;   /* (the nunchucks: the club out only - WpNunOverlay draws them over the picture, live) */
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) {   /* the weapon in */
        int k, n = 0; float r = 0, g = 0, b = 0;
        for (k = 0; k < 9; k++) {
            float dx = x + (k % 3 + 0.5f) / 3 - gx, dy = y + (k / 3 + 0.5f) / 3 - gy, t = ((dx * ax + dy * ay) / Lw + bk) / (1 + bk), s = (dx * nx + dy * ny) / Lt * m->h;
            int u = (int)floorf(s + m->w * 0.5f), v = (int)floorf((1 - t) * m->h); DWORD c;
            if (u < 0 || u >= m->w || v < 0 || v >= m->h) continue;
            c = m->px[v * m->w + u]; if ((c >> 24) < 128) continue;
            r += (c >> 16) & 255; g += (c >> 8) & 255; b += c & 255; n++; }
        if (n >= 5) px[y * w + x] = 0xff000000u | ((DWORD)(r / n) << 16) | ((DWORD)(g / n) << 8) | (DWORD)(b / n); } }

/* ---- the nunchucks (user, 2026-12-04 "animate actual nun chucks please like one stick tied to a chain that has another stick on it waves around
   dynamically"): the stick in the hand along the club's line, a short chain from its end and the free stick swinging on it.  The free stick is a
   pendulum on the held stick's end (gravity, the swing's fling, a little damping - WpNunStep, once a scene, real time); the pictures are made per
   12 angles of the free stick to the held one (the weapon number's bits 8.. = the angle + 1: a texture of its own per angle, gpuscene.inc /
   hdrider.inc).  Drawing only - nothing the race reads. */
static int WpIsNun(int wpn) { WpList(); wpn &= 255; return wpn > 0 && wpn < g_wpN && !strcmp(g_wp[wpn].name, "nunchucks"); }
static float WpWrap(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a <= -3.14159265f) a += 6.2831853f; return a; }
static float WpClubAngle(int spr, int *ok)
{   int i; for (i = 0; i < (int)(sizeof g_wpClub / sizeof g_wpClub[0]); i++) if (g_wpClub[i].spr == spr) { *ok = 1; return atan2f(g_wpClub[i].ty - g_wpClub[i].gy, g_wpClub[i].tx - g_wpClub[i].gx); }
    *ok = 0; return 0; }
/* (user, 2026-12-04 "i want the animation to be abit more dynamic. its two sticks tied with a chain so animating the chain and the second stick"): the picture
   now only has the club taken out (WpClubSwap, the weapon number's bits 8.. = WP_NPH + 1 - one texture a pose); the sticks and the chain are drawn live over the
   rider each frame (WpNunOverlay: flat quads in the 3D pass right after his picture - his depth, his place).  Simulated on the screen (WpNunSim, real time,
   1/240 s steps): the held stick turns towards the pose's club line on a stiff spring; from its end a chain of 4 links (Verlet points, slack - a link only
   pulls when stretched) and the free stick (a rigid pair of heavier points) under gravity - every jump of the pose, every move of the bike on the screen
   whips them round.  The rider's grip moves smoothly between frames inside the steps (no teleport kick) */
/* (user, 2026-12-04 "the nun chucks should extend more. Kind of like this ========-------------========== when unfurled at the peak of the attack. it has high
   range but low damage"): a chain as long as a stick (8 links of NUN_LINK), and on the strike's poses (the wide tiles, 142 / 161: the club straight out) the
   chain and the free stick are drawn out into one straight line from the held stick (WpNunSim ext: a strong pull towards it, eased in and out) */
/* (user, 2026-12-04 "the nun chucks are too stiff and they should flap around in the wind i think abit more, also maybe abit longer"): longer sticks (NUN_STICK) and
   chain (NUN_NL links), lighter (less gravity) and a gusting wind on every point - the chain and the free stick flutter behind the bike (WpNunSim wind) */
#define NUN_NL 10         /* the chain's links */
#define NUN_NP (NUN_NL + 3)   /* points: 0 the held stick's end (pinned), 1..NUN_NL the links, then the free stick's chain end and its far end */
#define NUN_LINK 0.055f   /* a link's length in club lengths (x 10 = 0.55) */
#define NUN_STICK 0.80f   /* a stick's length in club lengths (0.80, not 0.52: user, 2026-12-05 "the nunchucks appear longer on the back and short when attacking" - with
                             WpBackDraw's 0.6 a stick is about as long in the hand as on the back) */
static struct { unsigned scene, seen; int on; float beta, wb, gx, gy, L, ext, wt, p[NUN_NP][2], o[NUN_NP][2]; LARGE_INTEGER t;
    unsigned rs; float rw, rg, rph, rpu, rcv, pext; } g_nun;   /* (rs..: each swing's / strike's own dice - user, 2026-12-05 "can you randomise the way the other end of the nunchucks
                                                                 reacts": rw the wind's strength, rg the weight, rph the gusts' phase, rpu how hard the strike snaps it out, rcv its curve) */
static float WpNunRnd(void) { g_nun.rs = g_nun.rs * 1664525u + 1013904223u; return (float)(g_nun.rs >> 8) / 16777216.0f; }   /* 0 .. 1 */
static void WpNunKick(float L, float s)   /* a random flick of the chain and the free stick: more the further out (Verlet: the old positions set back) */
{   float kx = (WpNunRnd() - 0.5f) * 2 * s * L, ky = (WpNunRnd() - 0.6f) * 2 * s * L; int i;
    for (i = 1; i < NUN_NP; i++) { float f = (float)i / (NUN_NP - 1); g_nun.o[i][0] = g_nun.p[i][0] - kx * f; g_nun.o[i][1] = g_nun.p[i][1] - ky * f; } }
static void WpNunSim(float gx, float gy, float ang, float L, float ext)
{   LARGE_INTEGER now, fq; float dt, gx0, gy0, f, im[NUN_NP]; int i, k, it, n;
    for (i = 0; i < NUN_NP; i++) im[i] = i == 0 ? 0 : i >= NUN_NP - 2 ? 0.35f : 1;   /* inverse masses: the sticks heavier than the links */
    if (g_nun.scene == g_gpuFrame) { g_nun.seen = g_gpuFrame; return; }
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&fq);
    if (!g_nun.on || g_gpuFrame - g_nun.seen > 3 || L < 2) {   /* a new swing: the held stick on the pose, the rest hanging straight down from its end */
        float ex = gx + cosf(ang) * NUN_STICK * L, ey = gy + sinf(ang) * NUN_STICK * L;
        g_nun.on = 1; g_nun.beta = ang; g_nun.wb = 0; g_nun.gx = gx; g_nun.gy = gy; g_nun.L = L; g_nun.ext = 0; g_nun.t = now;
        for (i = 0; i < NUN_NP; i++) { g_nun.p[i][0] = g_nun.o[i][0] = ex + (i == NUN_NP - 1 ? 0.3f : 0); g_nun.p[i][1] = g_nun.o[i][1] = ey + (i < NUN_NP - 1 ? i * NUN_LINK * L : (NUN_NL * NUN_LINK + NUN_STICK) * L); }
        if (!g_nun.rs) g_nun.rs = (unsigned)now.QuadPart | 1u;
        g_nun.rw = 0.5f + 1.1f * WpNunRnd(); g_nun.rg = 0.7f + 0.7f * WpNunRnd(); g_nun.rph = 20.0f * WpNunRnd(); g_nun.rpu = 1; g_nun.rcv = 0; g_nun.pext = 0;   /* (this swing's dice) */
        WpNunKick(L, 0.05f); }
    if (ext > 0.5f && g_nun.pext <= 0.5f) { g_nun.rpu = 0.35f + 0.9f * WpNunRnd(); g_nun.rcv = (WpNunRnd() - 0.5f) * 0.7f; WpNunKick(L, 0.08f); }   /* (the strike's dice: how hard it
                                                                    snaps out - a weak one leaves the free end swinging loose - and a bend along it, up or down) */
    g_nun.pext = ext;
    dt = (float)((now.QuadPart - g_nun.t.QuadPart) / (double)fq.QuadPart); g_nun.t = now;
    if (dt < 0) dt = 0; if (dt > 0.05f) dt = 0.05f;
    n = (int)(dt * 240 + 0.5f); if (n < 1) n = 1;
    gx0 = g_nun.gx; gy0 = g_nun.gy;
    for (k = 1; k <= n; k++) { float h = dt / n, w0 = 32.0f, bdd, gxk, gyk, Lk, ux, uy, G, damp = 0.9975f;
        f = (float)k / n; gxk = gx0 + (gx - gx0) * f; gyk = gy0 + (gy - gy0) * f; Lk = g_nun.L + (L - g_nun.L) * f;
        bdd = w0 * w0 * WpWrap(ang - g_nun.beta) - 2 * w0 * g_nun.wb; g_nun.wb += bdd * h; g_nun.beta = WpWrap(g_nun.beta + g_nun.wb * h);
        if (ext > 0.5f) { g_nun.beta = ang; g_nun.wb = 0; }   /* (the strike: the held stick rigid at its angle from the first frame - no spring lagging from the wind-up) */
        ux = cosf(g_nun.beta); uy = sinf(g_nun.beta); G = 13.0f * Lk * g_nun.rg;   /* (gravity in club lengths a second squared: light - the wind plays with it) */
        g_nun.wt += h;
        for (i = 1; i < NUN_NP; i++) { float vx = (g_nun.p[i][0] - g_nun.o[i][0]) * damp, vy = (g_nun.p[i][1] - g_nun.o[i][1]) * damp, T = g_nun.wt + g_nun.rph, fi = (float)i,
                gust = (0.6f + 0.4f * sinf(T * 1.9f)) * g_nun.rw,   /* (the wind: a gust that comes and goes, turbulence along the chain - more the further out; this swing's strength) */
                wx = 11.0f * Lk * gust * (0.65f * sinf(T * 7.3f + fi * 0.9f) + 0.35f * sinf(T * 15.1f + fi * 1.7f)) * (0.4f + fi / NUN_NP),
                wy = -6.0f * Lk * gust * (0.5f + 0.5f * sinf(T * 9.7f + fi * 1.3f)) * (0.4f + fi / NUN_NP);
            g_nun.o[i][0] = g_nun.p[i][0]; g_nun.o[i][1] = g_nun.p[i][1]; g_nun.p[i][0] += vx + wx * h * h; g_nun.p[i][1] += vy + (G + wy) * h * h; }
        g_nun.o[0][0] = g_nun.p[0][0]; g_nun.o[0][1] = g_nun.p[0][1];
        g_nun.p[0][0] = gxk + ux * NUN_STICK * Lk; g_nun.p[0][1] = gyk + uy * NUN_STICK * Lk;   /* (pinned to the held stick's end) */
        for (it = 0; it < 8; it++) for (i = 0; i < NUN_NP - 1; i++) {   /* the links (rope: only stretched), the free stick (rigid) */
            float dx = g_nun.p[i + 1][0] - g_nun.p[i][0], dy = g_nun.p[i + 1][1] - g_nun.p[i][1], d = sqrtf(dx * dx + dy * dy), rest = i == NUN_NP - 2 ? NUN_STICK * Lk : NUN_LINK * Lk, wsum = im[i] + im[i + 1], c;
            if (d < 1e-4f || wsum <= 0 || (i < NUN_NP - 2 && d <= rest)) continue;
            c = (d - rest) / d / wsum;
            g_nun.p[i][0] += dx * c * im[i]; g_nun.p[i][1] += dy * c * im[i]; g_nun.p[i + 1][0] -= dx * c * im[i + 1]; g_nun.p[i + 1][1] -= dy * c * im[i + 1]; }
        g_nun.ext += (ext - g_nun.ext) * (h * (ext > g_nun.ext ? 30.0f : 10.0f) < 1 ? h * (ext > g_nun.ext ? 30.0f : 10.0f) : 1);   /* (unfurls in ~1/30 s, falls loose in ~1/10 s) */
        if (g_nun.ext > 0.001f) { float a = g_nun.ext * h * 45.0f * g_nun.rpu, c = 0, tot = (NUN_NL * NUN_LINK + NUN_STICK) * Lk; if (a > 1) a = 1;   /* the strike: everything drawn out along
                                                                    the held stick - as hard as this strike's dice say, bent a little by them */
            for (i = 1; i < NUN_NP; i++) { float bb, vx2, vy2; c += (i == NUN_NP - 1 ? NUN_STICK : NUN_LINK) * Lk; bb = g_nun.beta + g_nun.rcv * c / tot; vx2 = cosf(bb); vy2 = sinf(bb);
                g_nun.p[i][0] += (g_nun.p[0][0] + vx2 * c - g_nun.p[i][0]) * a; g_nun.p[i][1] += (g_nun.p[0][1] + vy2 * c - g_nun.p[i][1]) * a; } } }
    g_nun.gx = gx; g_nun.gy = gy; g_nun.L = L; g_nun.scene = g_nun.seen = g_gpuFrame; }
/* one flat quad of the nunchucks over the rider (polygon like: his, just drawn) - a segment (x0, y0) -> (x1, y1) of half width r, colour rgb */
static void WpNunQuad(const W3Spr *like, float x0, float y0, float x1, float y1, float r, int R, int G, int B)
{   float dx = x1 - x0, dy = y1 - y0, d = sqrtf(dx * dx + dy * dy), nx, ny; W3Spr *s; int k;
    if (d < 1e-3f) { dx = 1; dy = 0; d = 1; }
    if (r < 0.6f) r = 0.6f;
    nx = -dy / d * r; ny = dx / d * r;
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return; g_w3s = nw; g_w3scap = nc; }
    s = &g_w3s[g_w3ns++]; *s = *like;
    s->x[0] = x0 + nx; s->y[0] = y0 + ny; s->x[1] = x1 + nx; s->y[1] = y1 + ny; s->x[2] = x1 - nx; s->y[2] = y1 - ny; s->x[3] = x0 - nx; s->y[3] = y0 - ny;
    for (k = 0; k < 4; k++) { s->u[k] = 0; s->v[k] = 0; }
    s->t = NULL; s->tx = NULL; s->id = 0; s->oflags = 0; s->rgba = 0xff000000u | ((unsigned)B << 16) | ((unsigned)G << 8) | (unsigned)R; }
static void WpNunStick(const W3Spr *like, float x0, float y0, float x1, float y1, float r)   /* a stick: black lacquer, a lit edge, steel caps at both ends */
{   float dx = x1 - x0, dy = y1 - y0, d = sqrtf(dx * dx + dy * dy), nx, ny;
    if (d < 1e-3f) return;
    nx = -dy / d; ny = dx / d;
    WpNunQuad(like, x0, y0, x1, y1, r, 38, 30, 27);
    WpNunQuad(like, x0 + dx * 0.08f - nx * r * 0.45f, y0 + dy * 0.08f - ny * r * 0.45f, x1 - dx * 0.08f - nx * r * 0.45f, y1 - dy * 0.08f - ny * r * 0.45f, r * 0.28f, 105, 88, 76);   /* (the light on its edge) */
    WpNunQuad(like, x0, y0, x0 + dx * 0.08f, y0 + dy * 0.08f, r * 1.05f, 165, 168, 178);
    WpNunQuad(like, x1 - dx * 0.08f, y1 - dy * 0.08f, x1, y1, r * 1.05f, 165, 168, 178); }
/* the player's club sprite spr just went into the 3D pass (W3Sprite returned 1: g_w3s[g_w3ns - 1], tile w x h): with the nunchucks, their sticks and chain over it
   (hdrider.inc / gpuscene.inc) */
static int WpIsSign(int wpn) { WpList(); wpn &= 255; return wpn > 0 && wpn < g_wpN && !strcmp(g_wp[wpn].name, "shield"); }
/* (user, 2026-12-04 "can you double the size of the stop sign please"): at twice the size the stop sign no longer fits in the swing sprite's tile (64 pixels
   wide: it was cut off at the tile's edges), so like the nunchucks the picture only has the club taken out and the sign is drawn over the rider: one quad of
   its own texture, centred on the grip along the club's line (WpNunOverlay below) */
static void WpSignQuad(const W3Spr *like, const WpImg *m, float gx, float gy, float ax, float ay, float L)
{   static SDL_Texture *tex; static const DWORD *made; W3Spr *s; float Lw = L * m->len, hw = Lw * m->w / m->h, nx = -ay, ny = ax; int k;
    if (made != m->px) { if (tex) SDL_DestroyTexture(tex); tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, m->w, m->h); made = m->px;
        if (tex) { SDL_UpdateTexture(tex, NULL, m->px, m->w * 4); SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND); } }
    if (!tex) return;
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return; g_w3s = nw; g_w3scap = nc; }
    s = &g_w3s[g_w3ns++]; *s = *like;
    for (k = 0; k < 4; k++) { float t = (k == 0 || k == 1) ? 1.0f : -1.0f, w = (k == 0 || k == 3) ? -1.0f : 1.0f;   /* (0 top left, 1 top right, 2 bottom right, 3 bottom left: the top towards the club's tip) */
        s->x[k] = gx + ax * Lw * t + nx * hw * w; s->y[k] = gy + ay * Lw * t + ny * hw * w; s->u[k] = w < 0 ? 0.0f : 1.0f; s->v[k] = t > 0 ? 0.0f : 1.0f; }
    s->t = tex; s->tx = NULL; s->id = 0; s->oflags = 0;
    {   /* the club held behind him (the follow-through down his back, the wind-up over the shoulder): the sign is behind the rider, not pasted over his back
           (user, 2026-12-05 "the shield was all messed up") - the grip within the middle of his picture; out at his side (the strike) it stays in front.
           (One depth for the rider's polygons: the order in g_w3s decides - the sign goes before his picture) */
        float x0 = like->x[0], x1 = like->x[0]; int q;
        for (q = 1; q < 4; q++) { if (like->x[q] < x0) x0 = like->x[q]; if (like->x[q] > x1) x1 = like->x[q]; }
        if (g_w3ns >= 2 && gx > x0 + (x1 - x0) * 0.22f && gx < x1 - (x1 - x0) * 0.22f) { W3Spr t = g_w3s[g_w3ns - 1]; g_w3s[g_w3ns - 1] = g_w3s[g_w3ns - 2]; g_w3s[g_w3ns - 2] = t; } } }
static void WpNunOverlay(int spr, int w, int h)
{   int i, k, sign; float umin, umax, vmin, vmax, gx, gy, tx, ty, L, ang, r; W3Spr like; const float *U, *V;
    if (g_w3ns < 1 || w <= 0 || h <= 0) return;
    { int p = WpPicture(); if (p <= 0 || !(WpIsNun(p) || WpIsSign(p))) return; sign = WpIsSign(p) ? p : 0; }
    for (i = 0; i < (int)(sizeof g_wpClub / sizeof g_wpClub[0]) && g_wpClub[i].spr != spr; i++) {}
    if (i == (int)(sizeof g_wpClub / sizeof g_wpClub[0])) return;
    like = g_w3s[g_w3ns - 1]; U = like.u; V = like.v;
    umin = umax = U[0]; vmin = vmax = V[0];
    for (k = 1; k < 4; k++) { if (U[k] < umin) umin = U[k]; if (U[k] > umax) umax = U[k]; if (V[k] < vmin) vmin = V[k]; if (V[k] > vmax) vmax = V[k]; }
    if (!W3TexToScreen(U, V, like.x, like.y, umin + (umax - umin) * g_wpClub[i].gx / g_wpClub[i].sw, vmin + (vmax - vmin) * g_wpClub[i].gy / g_wpClub[i].sh, &gx, &gy)) return;
    if (!W3TexToScreen(U, V, like.x, like.y, umin + (umax - umin) * g_wpClub[i].tx / g_wpClub[i].sw, vmin + (vmax - vmin) * g_wpClub[i].ty / g_wpClub[i].sh, &tx, &ty)) return;
    L = sqrtf((tx - gx) * (tx - gx) + (ty - gy) * (ty - gy)) * 1.05f; if (L < 4) return;
    { static int lg = -1; if (lg < 0) lg = getenv("RR_SIGNLOG") != NULL; if (lg && sign) LOG("wpsign frame %lu spr %d tile %dx%d grip %.1f,%.1f tip %.1f,%.1f L %.1f uv %.3f..%.3f %.3f..%.3f kind %d od %.2f lat %.1f yaw %.2f d %.1f x %.1f..%.1f", (unsigned long)g_gpuFrame, spr, w, h, gx, gy, tx, ty, L, umin, umax, vmin, vmax, like.kind, like.objDepth, like.lat, like.yaw, like.dObj, like.x[0], like.x[2]); }
    if (sign) { WpSignQuad(&like, &g_wp[sign], gx, gy, (tx - gx) / L * 1.05f, (ty - gy) / L * 1.05f, L / 1.05f); return; }
    ang = atan2f(ty - gy, tx - gx);
    if (g_wpClub[i].sw > 100) ang = tx < gx ? -2.3561945f : -0.7853982f;   /* the strike (user, 2026-12-05 "it should be 45 degrees on the angle of the arm"): the arm straight out
                                                                    sideways, the held stick 45 degrees up from it - up and out, whichever side (the screen's: mirrored tiles too) */
    WpNunSim(gx, gy, ang, L, g_wpClub[i].sw > 100 ? 1.0f : 0.0f);   /* (the wide tiles: the strike) */
    r = 0.05f * L;
    WpNunStick(&like, g_nun.p[NUN_NP - 2][0], g_nun.p[NUN_NP - 2][1], g_nun.p[NUN_NP - 1][0], g_nun.p[NUN_NP - 1][1], r);   /* the free stick (under the chain and the held one) */
    for (k = 0; k < NUN_NP - 2; k++) { float ax = g_nun.p[k][0], ay = g_nun.p[k][1], bx = g_nun.p[k + 1][0], by = g_nun.p[k + 1][1], mx = (ax + bx) * 0.5f, my = (ay + by) * 0.5f;   /* the chain: steel links -
            face on (a ring: bright, its hole dark) and edge on (a narrow bar) by turns, each from one point to the next, overlapping a little */
        float ex = (bx - ax) * 0.62f, ey = (by - ay) * 0.62f;
        if (!(k & 1)) { WpNunQuad(&like, mx - ex, my - ey, mx + ex, my + ey, 0.030f * L, 200, 203, 212); WpNunQuad(&like, mx - ex * 0.55f, my - ey * 0.55f, mx + ex * 0.55f, my + ey * 0.55f, 0.011f * L, 45, 45, 50); }
        else WpNunQuad(&like, mx - ex, my - ey, mx + ex, my + ey, 0.012f * L, 150, 153, 162); }
    {   float ux = cosf(g_nun.beta), uy = sinf(g_nun.beta);
        WpNunStick(&like, gx - ux * 0.06f * L, gy - uy * 0.06f * L, g_nun.p[0][0], g_nun.p[0][1], r); } }   /* the held stick, on top */
/* ---- the taser (user 2026-12-21: "the pose where the arm is extended ... shoot out taser bolts half the screen length"): the taser is class 0, the punch
   (arsenal_api.h) - in the punch's arm-out frames (HiBob 178 / 197: the arm to the left of the picture, 193: to the right; 176 / 177 / 191 / 192 / 195 / 196
   the wind-up and the recovery) a taser in the fist and a jagged bolt leaping out half the screen's width, drawn live over his picture (hdrider.inc) ---- */
static int WpTaserPose(int spr, float *fx, float *fy)   /* 1 = arm out (the hand's place on the picture in fx, fy), 2 = another punch frame, 0 = not a punch */
{   if (spr == 178) { *fx = 0.075f; *fy = 0.205f; return 1; }
    if (spr == 197) { *fx = 0.085f; *fy = 0.220f; return 1; }
    if (spr == 193) { *fx = 0.915f; *fy = 0.212f; return 1; }
    return (spr >= 176 && spr <= 177) || (spr >= 191 && spr <= 192) || (spr >= 195 && spr <= 196) ? 2 : 0; }
static int WpTaserOut(void)   /* the player has the taser in hand (a Big Game, not broken) */
{   return g_cmHaveProg && g_cmProg.taser >= 0; }
static void WpTaserOverlay(int spr)
{   float fx, fy, umin, umax, vmin, vmax, hx, hy, bx, by, dir, len, th; W3Spr like; const float *U, *V; int k, n, age;
    unsigned seed;
    if (g_w3ns < 1 || !WpTaserOut() || WpTaserPose(spr, &fx, &fy) != 1) return;
    age = g_cmProg.taserAge; if (!(g_cmProg.taser > 0 || (age >= 0 && age < 45))) return;   /* (empty: a plain punch - but the shot that emptied it still shows) */
    {   static int n = -1; static unsigned long last;   /* (test switch RR_TASERDUMP=<n> + RR_DUMP_GPU: the first n arm-out frames read back as gpu801.bmp ...) */
        if (n < 0) { const char *e = getenv("RR_TASERDUMP"); n = e ? atoi(e) : 0; }
        if (n > 0 && (unsigned long)g_gpuFrame > last + 20) { g_gpuReq = 800 + n; n--; last = (unsigned long)g_gpuFrame; } }
    like = g_w3s[g_w3ns - 1]; U = like.u; V = like.v;
    umin = umax = U[0]; vmin = vmax = V[0];
    for (k = 1; k < 4; k++) { if (U[k] < umin) umin = U[k]; if (U[k] > umax) umax = U[k]; if (V[k] < vmin) vmin = V[k]; if (V[k] > vmax) vmax = V[k]; }
    if (!W3TexToScreen(U, V, like.x, like.y, umin + (umax - umin) * fx, vmin + (vmax - vmin) * fy, &hx, &hy)) return;
    if (!W3TexToScreen(U, V, like.x, like.y, umin + (umax - umin) * 0.5f, vmin + (vmax - vmin) * fy, &bx, &by)) return;
    dir = hx < bx ? -1.0f : 1.0f;   /* (out from the body, whichever way the picture is turned) */
    th = fabsf(hx - bx) * 0.105f; if (th < 3) th = 3;   /* (the stun gun: a dark body in the fist, its two prongs ahead) */
    WpNunQuad(&like, hx - dir * th * 0.9f, hy, hx + dir * th * 2.2f, hy, th * 0.62f, 28, 28, 34);
    WpNunQuad(&like, hx - dir * th * 0.6f, hy - th * 0.18f, hx + dir * th * 1.8f, hy - th * 0.18f, th * 0.14f, 235, 200, 40);
    WpNunQuad(&like, hx + dir * th * 2.2f, hy - th * 0.38f, hx + dir * th * 3.4f, hy - th * 0.38f, th * 0.10f, 190, 195, 205);
    WpNunQuad(&like, hx + dir * th * 2.2f, hy + th * 0.38f, hx + dir * th * 3.4f, hy + th * 0.38f, th * 0.10f, 190, 195, 205);
    if (!(g_cmProg.taserAge >= 0 && g_cmProg.taserAge < 45) && g_cmProg.taser <= 0) return;
    len = 215.0f;   /* (user 2026-12-21: "reduce the width of it by 50 % and dont do lightning, just do sparks at the ends of it. it should have two taser bolts" - 430 -> 215) */
    seed = (unsigned)g_gpuFrame * 2654435761u + (unsigned)spr;
    for (n = 0; n < 2; n++) {   /* two bolts (the two probes of a stun gun): straight wires, spreading a little, a bright probe and a burst of sparks at the end of each */
        float px = hx + dir * th * 3.4f, py = hy, ex = px + dir * (len - th * 3.4f), ey = py + (n ? 14.0f : -14.0f); int i;
        WpNunQuad(&like, px, py, ex, ey, 1.9f, 60, 110, 255);   /* (the wire: a thin blue glow over a white core) */
        WpNunQuad(&like, px, py, ex, ey, 0.8f, 235, 245, 255);
        WpNunQuad(&like, ex - dir * 7, ey - (n ? 0.45f : -0.45f) * 7, ex, ey, 3.0f, 255, 250, 200);   /* (the probe) */
        for (i = 0; i < 9; i++) {   /* the sparks: short rays out of the end, new ones every frame */
            float a, l, c, s;
            seed = seed * 1664525u + 1013904223u; a = (float)((seed >> 8) & 0xffff) * (6.2831853f / 65536.0f);
            seed = seed * 1664525u + 1013904223u; l = 5.0f + (float)((seed >> 8) & 0xff) * (16.0f / 255.0f);
            c = cosf(a); s = sinf(a);
            WpNunQuad(&like, ex + c * 3.0f, ey + s * 3.0f, ex + c * l, ey + s * l, 1.1f, i & 1 ? 255 : 150, i & 1 ? 235 : 200, i & 1 ? 120 : 255); } } }
/* the player's weapon picture for sprite spr (gpuscene.inc / hdrider.inc): WpPicture; the nunchucks: the club taken out only (WpNunOverlay draws them) */
static int WpPlayerPic(int spr)
{   int w = WpPicture();
    {   static int lg = -1, last = -1, m; if (lg < 0) lg = getenv("RR_WPPOSELOG") != NULL; if (lg && spr != last && m++ < 400) { last = spr; LOG("wppose frame %lu spr %d", (unsigned long)g_gpuFrame, spr); } }   /* (test switch RR_WPPOSELOG=1: the player's pose as it changes) */
    if (w > 0 && (WpIsNun(w) || WpIsSign(w))) w |= (WP_NPH + 1) << 8; return w; }   /* (the stop sign too: drawn over him, WpSignQuad) */

/* ---- the riders' weapons on their backs (user, 2026-12-04 "all bike riders should show their weapons on their back kind of strapped to them"):
   HD Rider pictures only (their part maps say where the jacket is - hdrider.inc): a leather strap across the back and the weapon's shop picture
   (data\mod\shop) diagonally over it, the handle up over the right shoulder.  The player in a Big Game: the weapon equipped (arsenal); everyone else
   (and the player outside a Big Game): the game's class of the weapon carried (object +0x1c8: 1 club, 2 chain).  Not while the club is swung (the
   weapon is in the hand then).  The weapon number is the HD rider job's bits 16.. (hdrider.inc).  Drawing only. */
#define WP_KATANA 9                 /* the assassins' katana: g_wp's picture (WpList) */
#define WP_BACK_KATANA RRA_N        /* ... and its slot in g_wpBack, past the arsenal's weapons (not one of them: only the assassins carry it) */
#define WP_BACK_N (RRA_N + 1)
static WpImg g_wpBack[WP_BACK_N]; static int g_wpBackLoaded;
static void WpBackLoad(void)   /* (the main thread: the worker only looks at them) */
{   static const char *key[WP_BACK_N] = { NULL, "metal_bat", "claw_hammer", "tire_iron", "bike_chain", "taser", "metal_bat", "nunchucks", "sledgehammer", "shield", "wrench", "katana" };
    int i, y; if (g_wpBackLoaded) return; g_wpBackLoaded = 1;
    for (i = 1; i < WP_BACK_N; i++) { char path[MAX_PATH]; SDL_Surface *s, *c = NULL; WpImg *m = &g_wpBack[i];
        if (!key[i]) continue;
        _snprintf(path, sizeof path, "mod\\shop\\%s.png", key[i]); path[sizeof path - 1] = 0;
        if ((s = SDL_LoadPNG(path)) != NULL) { c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); }
        if (!c) continue;
        lstrcpynA(m->name, key[i], sizeof m->name); m->w = c->w; m->h = c->h; m->px = (DWORD *)malloc((size_t)c->w * c->h * 4);
        if (m->px) for (y = 0; y < c->h; y++) memcpy(m->px + y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4);
        SDL_DestroySurface(c); } }
/* the chain's swing poses (HiBob 81..89, 100..117: the HD Rider pack draws the chain as a thin grey whip there): no chain on the back while one is swung (user,
   2026-12-06 "chain is still on back while waving the chain"), and the whip drawn as a chain - steel links, dark and bright by turns, a dark rim a pixel
   out, as the game's own sprite has it (user, 2026-12-06 "replace the attack chain please with something that looks more like the sprite") */
static int WpChainPose(int spr) { return (spr >= 81 && spr <= 89) || (spr >= 100 && spr <= 117); }
/* the poses with the rider on his bike (HiBob 0..232 and 252..255); the rest (241..247, 256..: thrown off, tumbling, lying, standing, walking, running back,
   picking the bike up, the bike alone) carry no weapon on the back (user, 2026-12-13 "when the biker falls off the bike dont show the weapon on them. it
   should only be on their back while they are riding") */
static int WpRidingPose(int spr) { return (spr >= 0 && spr <= 232) || (spr >= 252 && spr <= 255) || spr == 326 || spr == 327; }   /* (326 / 327: hdrider.inc's guard poses) */
static int WpBackOfPic(int pic)   /* the g_wpBack slot of WpList picture pic (1 hammer .. 9 the katana; a mod's own picture: the club) */
{   static const int map[10] = { 0, 2, 3, 5, 6, 7, 9, 8, 10, WP_BACK_KATANA }; pic &= 255; return pic > 0 && pic < 10 ? map[pic] : 1; }
static int WpBackOf(const RrGpuQuad *q)   /* the weapon on rider q's back: an arsenal weapon number (arsenal_api.h), 0 = none */
{   int w;
    if (q->riderSprite < 0 || (q->objKind != RRO_PLAYER && q->objKind != RRO_RIDER) || WpClubSprite(q->riderSprite) || WpChainPose(q->riderSprite)
        || !WpRidingPose(q->riderSprite)) return 0;
    WpBackLoad();
    if (q->objKind == RRO_PLAYER && WpBigGame() && g_ars->s.equipped == RRA_TASER) { float a, b; if (WpTaserPose(q->riderSprite, &a, &b)) return 0; }   /* (the taser is in his hand in a punch) */
    if (q->objKind == RRO_PLAYER && WpBigGame()) w = RraBroken(&g_ars->s, g_ars->s.equipped) ? 0 : g_ars->s.equipped;   /* (broken: nothing on the back) */
    else if (q->objKind == RRO_RIDER && q->riderRow == 15) w = WP_BACK_KATANA;   /* (an assassin - colour row 15, race\rankings.c: his katana) */
    else if (q->objKind == RRO_PLAYER && WpChoice() > 0 && (size_t)q->objId >= 0x10000u && *(const int *)((size_t)q->objId + 0x1c8) == 1) w = WpBackOfPic(WpChoice());   /* (a plain race / the
                                                                     Course Editor's race option: the chosen weapon - it was the class's billy club, a katana chosen showed a club on the back) */
    else { int cls; if ((size_t)q->objId < 0x10000u) return 0; cls = *(const int *)((size_t)q->objId + 0x1c8); w = cls == 1 ? 1 : cls == 2 ? 4 : 0; }
    return w > 0 && w < WP_BACK_N && g_wpBack[w].px ? w : 0; }
static int WpRiderPic(const RrGpuQuad *q)   /* a computer rider's picture over his club on a swing (0 = the game's own): an assassin's katana */
{   return q->objKind == RRO_RIDER && q->riderRow == 15 && WpClubSprite(q->riderSprite) ? WP_KATANA : 0; }
/* picture m painted on a 4x rider picture px (W x H, part map lab): from (gx, gy) along (ax, ay) for Lw (its top there), Ww wide across (nx, ny); behind the
   helmet and the bike, and under the jacket's end (bot) only over clothes */
static void WpBackPaint(DWORD *px, const BYTE *lab, int W, int H, const WpImg *m, float gx, float gy, float ax, float ay, float nx, float ny, float Lw, float Ww, int bot)
{   int x, y, k, x0, x1, y0, y1;
    x0 = (int)floorf((gx < gx + ax * Lw ? gx : gx + ax * Lw) - Ww - 2); x1 = (int)ceilf((gx > gx + ax * Lw ? gx : gx + ax * Lw) + Ww + 2);
    y0 = (int)floorf((gy < gy + ay * Lw ? gy : gy + ay * Lw) - Ww - 2); y1 = (int)ceilf((gy > gy + ay * Lw ? gy : gy + ay * Lw) + Ww + 2);   /* (either way up) */
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > W - 1) x1 = W - 1; if (y1 > H - 1) y1 = H - 1;
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) { int l = lab[y * W + x], cnt = 0; float r = 0, g = 0, b = 0; DWORD o = px[y * W + x];
        if ((o >> 24) && (l == 1 || l == 5 || (y > bot && l != 2 && l != 3 && l != 4))) continue;   /* (behind the helmet; the bike - and below the jacket anything but clothes - in front of it) */
        for (k = 0; k < 4; k++) { float dx = x + (k & 1 ? 0.75f : 0.25f) - gx, dy = y + (k & 2 ? 0.75f : 0.25f) - gy, t = (dx * ax + dy * ay) / Lw, s = (dx * nx + dy * ny) / Ww;
            int u = (int)floorf((s + 0.5f) * m->w), v = (int)floorf((1 - t) * m->h); DWORD c;
            if (u < 0 || u >= m->w || v < 0 || v >= m->h) continue;
            c = m->px[v * m->w + u]; if ((c >> 24) < 128) continue;
            r += ((c >> 16) & 255) * 0.88f; g += ((c >> 8) & 255) * 0.88f; b += (c & 255) * 0.88f; cnt++; }
        if (cnt >= 2) px[y * W + x] = 0xff000000u | ((DWORD)(r / cnt) << 16) | ((DWORD)(g / cnt) << 8) | (DWORD)(b / cnt); } }
/* the weapon on the back of a 4x rider picture px (W x H ARGB) with its part map lab (0 keep, 1 helmet, 2 jacket, 3 stripes, 4 trousers, 5 bike); the stop sign
   is not painted (anc: where it hangs - WpBackSign) */
static void WpBackDraw(DWORD *px, const BYTE *lab, int W, int H, int back, float *anc)
{   const WpImg *m; int x, y, n = 0, top = -1, bot = -1, hbot = -1, htop = -1, k, mir = back & 0x80; double sx = 0; float cx, th, tw, gx, gy, ax, ay, nx, ny, Lw, Ww, S;
    back &= 0x7f;   /* (+ 0x80: the picture is drawn mirrored - the weapon painted mirrored here, the same way round on the screen: hdrider.inc HrQuad) */
    if (!lab || back <= 0 || back >= WP_BACK_N || !(m = &g_wpBack[back])->px || m->w <= 0 || m->h <= 0) return;
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) { int l = lab[y * W + x]; if (!(px[y * W + x] >> 24)) continue;
        if (l == 1) { if (htop < 0) htop = y; hbot = y; }
        if (l == 2 || l == 3) { if (top < 0) top = y; bot = y; } }
    if (top < 0 || bot - top < 24) return;
    if (hbot > top && hbot < bot) top = hbot;   /* (the back: from under the helmet to the jacket's end) */
    for (y = top; y <= bot; y++) for (x = 0; x < W; x++) { int l = lab[y * W + x]; if ((l == 2 || l == 3) && (px[y * W + x] >> 24)) { sx += x; n++; } }
    th = (float)(bot - top); if (n < 200 || th < 24) return;
    cx = (float)(sx / n); tw = n / th;
    if (tw > th * 1.2f) tw = th * 1.2f;   /* (arms out: the back is not that wide) */
    S = htop >= 0 && htop < top ? (float)(bot - htop) : th * 1.5f;   /* (the rider from the helmet's top to the jacket's end: the weapon's scale) */
    /* the strap: from the left shoulder down to the right hip, over the jacket (and the trousers: a rider leaning forward shows them under the jacket) */
    for (k = 0; k < 1; k++) {
        float s0x = cx - 0.40f * tw, s0y = top + 0.05f * th, s1x = cx + 0.40f * tw, s1y = top + 1.25f * th, dx = s1x - s0x, dy = s1y - s0y, dl = sqrtf(dx * dx + dy * dy), r = S * 0.028f;
        int yb = (int)s1y + 2; if (yb > H - 1) yb = H - 1;
        if (r < 2) r = 2;
        if (anc) {   /* the stop sign: drawn over the rider at the size it has in the hand (user, 2026-12-04 "why does the stop sign size change
               dramatically when its attacking vs when its on the rider back. it should be the same size" - painted here it was held to the picture's width, half
               that): where it hangs (the collar, his middle), in fractions of the picture - WpBackSign draws it.  The pose's alone, whatever the weapon (the pictures
               are shared by all the riders: another's club on the same pose cleared it) */
            anc[0] = cx / W; anc[1] = (float)top / H; anc[7] = 1; }
        break;   /* (no strap at all: first not with the stop sign - user, 2026-12-04 "forget the strap it looks odd" - then on no rider, user 2026-12-04 "can you
                    remove the strap from the bikers please"; the painting below is kept, unused) */
        for (y = top; y <= yb; y++) for (x = 0; x < W; x++) { int l = lab[y * W + x]; float t, d, e; DWORD c; int sh;
            if (!(l == 2 || l == 3 || l == 4) || !(px[y * W + x] >> 24)) continue;
            t = ((x - s0x) * dx + (y - s0y) * dy) / (dl * dl); if (t < 0 || t > 1) continue;
            d = ((x - s0x) * -dy + (y - s0y) * dx) / dl; if (fabsf(d) > r) continue;
            e = d / r; sh = (int)(62 + 26 * (1 - e * e) - (fabsf(e) > 0.8f ? 18 : 0));
            if (t > 0.46f && t < 0.54f && fabsf(e) < 0.9f) { c = 0xff000000u | ((DWORD)(150 + sh) << 16) | ((DWORD)(140 + sh) << 8) | (DWORD)(110 + sh / 2); }   /* (the buckle) */
            else c = 0xff000000u | ((DWORD)(sh + 30) << 16) | ((DWORD)(sh + 8) << 8) | (DWORD)(sh - 10 > 0 ? sh - 10 : 0);
            px[y * W + x] = c; } }
    /* the weapon: grip end over the right shoulder, the striking end down to the left hip */
    Lw = S * (back == RRA_SHIELD ? 0.70f : back == RRA_NUNCHUCKS ? 0.60f : back == 4 ? 0.55f : 0.95f); Ww = Lw * m->w / m->h;   /* (4, the bike chain: a coil over the back, smaller -
                                                                    user, 2026-12-06 "chain is too big, reduce it please") */   /* (the shield: a sheet over most of the back; the nunchucks: their sticks
                                                                    as long as in the hand - WpNunSim's NUN_STICK) */
    if (Ww > tw * 0.9f) { Lw *= tw * 0.9f / Ww; Ww = tw * 0.9f; }   /* (a wide picture: smaller - a sledgehammer's head is the wide part) */
    ax = mir ? 0.42f : -0.42f; ay = 0.907f; nx = mir ? ay : -ay; ny = mir ? -ax : ax;   /* (grip -> tip: down and to the left; mirrored: to the right, the picture flipped across) */
    gx = cx + (mir ? -0.05f : 0.05f) * tw - ax * Lw * 0.5f; gy = top + 0.30f * th - ay * Lw * 0.5f;   /* (the middle high on the back: the grip up past the right shoulder) */
    if (back == RRA_SHIELD) return;   /* (the shield, a stop sign: drawn over him - WpBackSign) */
    WpBackPaint(px, lab, W, H, m, gx, gy, ax, ay, nx, ny, Lw, Ww, bot); }
/* the stop sign on the player's back (hdrider.inc, right after his picture went into the 3D pass: g_w3s[g_w3ns - 1]; anc from WpBackDraw, ph: the picture's
   height in sprite pixels): hung upright from his collar, as big as in his hand (WpSignQuad: there half its length is the club's x len - the club ~37.5 sprite
   pixels in every swing pose) */
/* the weapon in the guard (user, 2026-12-20 "If the player has a weapon can you pick a pose that blocks with the weapon or put the weapon in the pose"): the guard pictures
   (hdrider.inc HR_GUARD_L / _R: the arm up over the helmet) with the weapon carried held in the raised fist, across above the helmet and tilted up WPG_TILT - off his back
   while he blocks.  One quad of the weapon's shop picture (g_wpBack: every weapon, the billy club and the chain too), as long as in a swing (the club ~37.5 sprite pixels x
   its length), drawn just behind his picture so the glove closes over the handle; the side of the picture that faces up chosen so a curved blade bows upward.  Called right
   after the guard picture went into the 3D pass (g_w3s[g_w3ns - 1], its canvas pw x ph sprite pixels); right: the mirrored picture (HR_GUARD_R, HR_BLK's second
   half).  fx, fy: the fist on the left-hand picture (sprite pixels); ang: the weapon's angle in it, degrees up from level pointing across to the right, over the helmet
   (90 straight up, more leans it out to the left - analysis\rider_hd\block\mock176.py's); front: drawn over his picture - the stop sign (user, 2026-12-20 "dont show the glove in front of the
   stop sign") */
#define WPG_TILT 0.26f                     /* radians (15 degrees): HR_GUARD_L's weapon, up from across (WpGuardWeapon's ang) */
static const float g_wpgFist[2] = { 15.5f, 3.5f };   /* HR_GUARD_L's fist (sprite pixels: analysis\rider_hd\block\block_L.png at 4x, the glove's middle) */
static const struct { float len, back; } g_wpgShape[WP_BACK_N] = {   /* g_wpBack's: the length (x the club's) and the part behind the fist (x the length) - weapons.inc WpList's where it has them */
    { 0, 0 }, { 1.0f, 0.12f }, { 1.0f, 0.10f }, { 1.0f, 0.08f }, { 0.9f, 0.05f }, { 1.10f, 0.55f }, { 1.12f, 0.06f }, { 1.05f, 0.30f }, { 1.15f, 0.10f }, { 0.62f, 1.0f }, { 0.95f, 0.08f }, { 1.6f, 0.084f } };
static void WpGuardWeapon(int right, int back, int pw, int ph, float fx, float fy, float ang, int front)
{   static struct { const DWORD *px; SDL_Texture *t; } tex[WP_BACK_N]; const WpImg *m; W3Spr like, *s; float umin, umax, vmin, vmax, dx, dy, gx, gy, ex, ey, ax, ay, nx, ny, sc, Lw, bk, hw; int k, flip;
    if (g_w3ns < 1 || back <= 0 || back >= WP_BACK_N || pw <= 0 || ph <= 0 || !(m = &g_wpBack[back])->px || m->w <= 0 || m->h <= 0) return;
    if (tex[back].px != m->px) { if (tex[back].t) SDL_DestroyTexture(tex[back].t); tex[back].px = m->px;
        tex[back].t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, m->w, m->h);
        if (tex[back].t) { SDL_UpdateTexture(tex[back].t, NULL, m->px, m->w * 4); SDL_SetTextureBlendMode(tex[back].t, SDL_BLENDMODE_BLEND); } }
    if (!tex[back].t) return;
    like = g_w3s[g_w3ns - 1];
    umin = umax = like.u[0]; vmin = vmax = like.v[0];
    for (k = 1; k < 4; k++) { if (like.u[k] < umin) umin = like.u[k]; if (like.u[k] > umax) umax = like.u[k]; if (like.v[k] < vmin) vmin = like.v[k]; if (like.v[k] > vmax) vmax = like.v[k]; }
    if (right) fx = pw - fx;
    ang *= 0.0174533f; dx = (right ? -10.0f : 10.0f) * cosf(ang); dy = -10.0f * sinf(ang);   /* (10 sprite pixels along the weapon, in the picture) */
    if (!W3TexToScreen(like.u, like.v, like.x, like.y, umin + (umax - umin) * fx / pw, vmin + (vmax - vmin) * fy / ph, &gx, &gy)) return;
    if (!W3TexToScreen(like.u, like.v, like.x, like.y, umin + (umax - umin) * (fx + dx) / pw, vmin + (vmax - vmin) * (fy + dy) / ph, &ex, &ey)) return;
    ax = ex - gx; ay = ey - gy; sc = sqrtf(ax * ax + ay * ay);
    { static int lg = -1, n; if (lg < 0) lg = getenv("RR_GUARDLOG") != NULL; if (lg && n++ < 30) LOG("guardwpn frame %lu back %d right %d pic %dx%d fist %.1f,%.1f dir %.1f,%.1f uv %.2f..%.2f %.2f..%.2f dObj %.1f", (unsigned long)g_gpuFrame, back, right, pw, ph, gx, gy, ax, ay, umin, umax, vmin, vmax, like.dObj); }   /* (test switch RR_GUARDLOG=1) */
    if (sc < 0.5f) return;
    ax /= sc; ay /= sc; sc /= 10.0f;   /* (screen pixels a sprite pixel) */
    Lw = 37.5f * g_wpgShape[back].len * sc; bk = g_wpgShape[back].back; hw = Lw * (1 + bk) * m->w / m->h * 0.5f;
    nx = -ay; ny = ax; flip = ny > 0 && back != RRA_SHIELD;   /* (the picture's right side - a katana's spine - up) */
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return; g_w3s = nw; g_w3scap = nc; }
    s = &g_w3s[g_w3ns++]; *s = like;
    for (k = 0; k < 4; k++) { int tip = k == 0 || k == 1; float w = (k == 0 || k == 3) ? -1.0f : 1.0f, a = tip ? Lw : -Lw * bk;   /* (0 tip left, 1 tip right, 2 butt right, 3 butt left) */
        s->x[k] = gx + ax * a + nx * hw * w; s->y[k] = gy + ay * a + ny * hw * w; s->u[k] = (w < 0) != flip ? 0.0f : 1.0f; s->v[k] = tip ? 0.0f : 1.0f; }
    s->t = tex[back].t; s->tx = NULL; s->id = 0; s->oflags = 0;
    if (front) s->dObj -= 6;   /* (a hair nearer than his picture, as WpBackSign's: at his own depth his quad, drawn first, hid it) */
    if (!front) { W3Spr t = g_w3s[g_w3ns - 1]; g_w3s[g_w3ns - 1] = g_w3s[g_w3ns - 2]; g_w3s[g_w3ns - 2] = t; } }   /* (behind his picture: the glove over the handle, as WpSignQuad's held behind) */
static void WpBackSign(const float *anc, int ph)
{   W3Spr like; float Tx, Ty, bx, by, sc, D; int i, p = 0;
    static int lg = -1; if (lg < 0) lg = getenv("RR_SIGNLOG") != NULL;
    if (lg) LOG("wpback frame %lu anc %s %.3f,%.3f ph %d", (unsigned long)g_gpuFrame, anc && anc[7] > 0 ? "ok" : "none", anc ? anc[0] : 0.0f, anc ? anc[1] : 0.0f, ph);
    if (g_w3ns < 1 || !anc || anc[7] <= 0 || ph <= 0) return;
    WpList(); for (i = 1; i < g_wpN; i++) if (WpIsSign(i) && g_wp[i].px) { p = i; break; }
    if (!p) { if (lg) LOG("wpback: no sign picture"); return; }
    like = g_w3s[g_w3ns - 1]; like.dObj -= 6;   /* (a hair nearer than his picture: at his own depth his quad, drawn first, hid it all - the depth test) */
    if (!W3TexToScreen(like.u, like.v, like.x, like.y, anc[0], anc[1], &Tx, &Ty) || !W3TexToScreen(like.u, like.v, like.x, like.y, anc[0], anc[1] + 0.1f, &bx, &by)) { if (lg) LOG("wpback: no screen point"); return; }
    sc = sqrtf((bx - Tx) * (bx - Tx) + (by - Ty) * (by - Ty)) / (0.1f * ph); if (sc <= 0) return;   /* (screen pixels a sprite pixel) */
    if (lg) LOG("wpback: #%d top %.1f,%.1f sc %.3f uv %.3f..%.3f", g_w3ns, Tx, Ty, sc, like.u[0], like.u[2]);
    D = 2 * g_wp[p].len * 37.5f * sc;
    WpSignQuad(&like, &g_wp[p], Tx, Ty + D * 0.5f, 0.70710678f, -0.70710678f, D * 0.5f / g_wp[p].len); }   /* (no strap: user, 2026-12-04 "forget the strap it looks odd";
        turned 45 degrees on his back, its top to the right - user, 2026-12-04 "when the sign is resting on the back of the rider can you just rotate it by 45 degrees") */
