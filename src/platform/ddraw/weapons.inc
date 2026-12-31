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

/* ---- the weapons to choose from (Esc pause: WEAPON): 0 = the game's own, 1 = none (was a hammer), then every picture in mod\weapons\*.png (any
   size, the object drawn upright: grip at the bottom, the striking end at the top; transparent background) ---- */
#define WP_MAX 32
#define WP_NPH 12   /* the nunchucks' angles (WpNunStep) */
typedef struct WpImg { char name[40]; int w, h; DWORD *px; float len, back; } WpImg;   /* px: ARGB, row 0 = top; len: grip to tip in club lengths (0 = 1.08), back: the part behind the grip (of len) */
static WpImg g_wp[WP_MAX]; static int g_wpN = -1;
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
    g_wpN++;   /* (1: was the claw hammer - gone, user 2026-12-22 "remove the claw hammer as a weapon outright"; the number stays, the others' follow it) */
    WpTireIron(&g_wp[g_wpN]); if (g_wp[g_wpN].px) g_wpN++;   /* (2: Hurt Hardware's tire iron - arsenal_api.h pic numbers) */
    {   /* 3..7: Hurt Hardware's second counter (user, 2026-12-04), the shop's own pictures (data\mod\shop, upright: grip at the bottom); a slot is kept
           when its file is missing (the game's club is drawn then) so the numbers stay */
        static const struct { const char *key; float len, back; } k2[7] = {
            { "taser", 0.60f, 0.14f }, { "metal_bat", 1.232f, 0.06f }, { "mace", 1.32f, 0.06f }, { "shield", 0.62f, 1.0f }, { "sledgehammer", 1.15f, 0.10f },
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
static int WpTorch(void) { return WpBigGame() && RraCharmWorn(&g_ars->s, RRC_TORCH); }   /* the Miner's Lamp charm (weather.inc WxCompute, world3d.inc headlight) */
static const char *WpRowName(void) { return WpBigGame() ? g_rraWeapons[g_ars->s.equipped < RRA_N ? g_ars->s.equipped : 0].name : WpName(g_vid.weapon); }
static void WpRowStep(int d)
{   if (WpBigGame()) { g_ars->s.equipped = (unsigned char)RraNextWeapon(&g_ars->s, d < 0 ? -1 : 1); g_ars->unsaved = 1; return; }
    { int n = WpCount(); g_vid.weapon = n > 0 ? (g_vid.weapon + d + n) % n : 0; if (g_vid.weapon == 1) g_vid.weapon = (1 + d + n) % n; } }
/* the club in the riders' swing sprites (HiBob 140..142 one side, 159..161 the other; found with RR_WPSWING + RR_WPLOG, ends picked on
   analysis\tools\rider_club.ps1's pictures): sprite size, grip and tip in sprite pixels */
static const struct { int spr, sw, sh; float gx, gy, tx, ty; } g_wpClub[] = {
    { 140,  64, 162,  6, 22, 36,  0 }, { 141,  56, 156, 12, 14, 43,  0 }, { 142, 130, 132, 38, 48,  0, 38 },
    { 159,  62, 152, 49, 20, 16,  0 }, { 160,  60, 152, 36, 10,  0,  1 }, { 161, 128, 132, 94, 47, 126, 37 },
    { 143,  70, 138, 50, 29, 68,  0 }, { 162,  76, 138, 19, 32,  1,  1 },
    { 155,  62, 154,  9, 21, 42,  1 }, { 156,  60, 152, 18, 13, 60,  2 }, { 157, 126, 130, 33, 32,  0, 19 }, { 158,  82, 142, 62, 28, 80,  0 } };   /* (155..158: 140..143 seen a little
                                                                    from the side - they were missing, and a swing flickered between the rider's weapon and the game's club as the view of him
                                                                    turned: user 2026-12-24 "the assassin is using a bat to attack the player with instead of the sword") */   /* (the grips moved onto the middle of each fist, frame by frame - user, 2026-12-20 "place the weapons
                                                                    better into the hands per sprite": analysis\rider_hd\scripts\grip_sheet.py close-ups + grip_find.py; 141's was in the air, 142's / 161's at
                                                                    the club's end past the fist) */   /* (143 / 162: the backhand's wind-up, the club up behind the shoulder - user, 2026-12-05: with the
                                                                    nunchucks "sometimes it switches to the bat" when attacking; ends picked by eye: rider_club.ps1's fit is pulled off by the bike there) */
/* the assassins' katana swings on bigger canvases (user, 2026-12-20 "the blade longer please its way too short" - it ran off the tile): HD pictures WP_KATSLOT + k are swing pose
   g_wpKatBase[k] with WP_KATPAD sprite pixels of room on every side (analysis\rider_hd\scripts\katana_canvas.py; hdrider.inc HR_KAT0) */
#define WP_KATSLOT 328
#define WP_KATPAD 40
#define WP_KATN 12
static const int g_wpKatBase[WP_KATN] = { 140, 141, 142, 143, 159, 160, 161, 162, 155, 156, 157, 158 };   /* (the last four have no canvas) */
static int WpKatSlot(int spr) { int k; for (k = 0; k < 8; k++) if (g_wpKatBase[k] == spr) return WP_KATSLOT + k; return -1; }
static int WpClubSprite(int spr) { int i; for (i = 0; i < (int)(sizeof g_wpClub / sizeof g_wpClub[0]); i++) if (g_wpClub[i].spr == spr) return 1; return 0; }
/* the swings' weapons are drawn live (user, 2026-12-22 "can you avoid painting it directly please it makes no sense they should all be live drawn overlays"): the picture
   only has the game's own club taken out (WpClubCut, the worker) and every weapon is a quad of its own over it each frame (WpSwingLive), with the rider's picture drawn
   again over the weapon where his fist / arm is (hdrider.inc HrOccluder - the pose's mask): one picture per pose and colours, whatever the weapon.  The grip and the
   club's line come from g_wpClub (sprite pixels); a picture at another size (the 4x HD one) is scaled */
static int WpClubLine(int spr, int w, int h, float *gx, float *gy, float *ax, float *ay, float *L, float *sx)   /* the club of swing sprite spr on a w x h picture: grip, unit direction to the tip, length; 0 = not a swing */
{   int i; float sy, tx, ty;
    for (i = 0; i < (int)(sizeof g_wpClub / sizeof g_wpClub[0]) && g_wpClub[i].spr != spr; i++) {}
    if (i == (int)(sizeof g_wpClub / sizeof g_wpClub[0])) return 0;
    *sx = (float)w / g_wpClub[i].sw; sy = (float)h / g_wpClub[i].sh;   /* (the tile at another size than the sprite) */
    *gx = g_wpClub[i].gx * *sx + 0.5f; *gy = g_wpClub[i].gy * sy + 0.5f; tx = g_wpClub[i].tx * *sx + 0.5f; ty = g_wpClub[i].ty * sy + 0.5f;
    *ax = tx - *gx; *ay = ty - *gy; *L = sqrtf(*ax * *ax + *ay * *ay); if (*L < 4) return 0;
    *ax /= *L; *ay /= *L; return 1; }
/* the swing picture px (w x h ARGB, alpha 0 = see-through) of sprite spr with the game's own club taken out: every pixel within 2.6 sprite pixels of its line from the
   grip on, and its pale edges - then the fist put back (user, 2026-12-20 "the glove should cover the handle"): the picture's own pixels within 4.5 sprite pixels of the
   grip and behind it, all but the old club's pale grey (brown gloves count too) */
static void WpClubCut(DWORD *px, int w, int h, int spr)
{   int x, y; float gx, gy, ax, ay, nx, ny, L, sx, hr; DWORD *hand;
    if (!WpClubLine(spr, w, h, &gx, &gy, &ax, &ay, &L, &sx)) return;
    nx = -ay; ny = ax; hr = 4.5f * sx;
    hand = (DWORD *)malloc((size_t)w * h * 4); if (hand) memcpy(hand, px, (size_t)w * h * 4);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {   /* the club out (from the hand on out to the picture's edge, a little wider) */
        float dx = x + 0.5f - gx, dy = y + 0.5f - gy, t = dx * ax + dy * ay, s = dx * nx + dy * ny; DWORD c = px[y * w + x];
        if (t > -1.0f && fabsf(s) <= 2.6f * sx) { px[y * w + x] = 0; continue; }
        if (t > 3.0f * sx && fabsf(s) <= 5.0f * sx) {   /* the club's pale edges just outside that band (user, 2026-12-20 "yes please
                clean them up": thin strips of the picture's own club were left beside the cut on 142, 143, 159..162 - analysis\rider_hd\scripts\cut_diag.py): light grey
                pixels and half see-through ones, from 3 sprite px past the grip on - the dark jacket / glove / helmet stay */
            int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            if ((c >> 24) < 200 || (r * 0.299f + g * 0.587f + b * 0.114f >= 70 && mx - mn < 70)) px[y * w + x] = 0; } }   /* (the nunchucks - nothing over the line: from the hand on out
            to the picture's edge, a little wider - the HD picture's pipe ran on past the sprite's tip and its pale edges showed, user 2026-12-04 "i dont think the pipe was
            completely culled if you look carefully you can see the pipe still") */   /* (past the tip a little: the club's last faint pixels showed past the nunchucks) */   /* (sx: an HD rider's 4x picture, hdrider.inc) */
    if (hand) { for (y = 0; y < h; y++) for (x = 0; x < w; x++) { DWORD c = hand[y * w + x]; float dx = x + 0.5f - gx, dy = y + 0.5f - gy;   /* the fist back */
            int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            if ((c >> 24) >= 128 && !(r * 0.299f + g * 0.587f + b * 0.114f >= 100 && mx - mn < 60) && (dx * dx + dy * dy <= hr * hr || dx * ax + dy * ay < 0)) px[y * w + x] = c; }
        free(hand); } }
/* the pose mask of a swing (hdrider.inc HrMaskBuild, mw x mh at mw / (4 x the sprite's width) of the HD picture): where the rider is drawn again over his weapon - within
   4.5 sprite pixels of the grip and everything behind it (the arm over the weapon's butt).  The picture itself has the club cut out, so only his fist and arm show there */
static int WpHandMask(int spr, int mw, int mh, BYTE *mask)
{   int x, y; float gx, gy, ax, ay, L, sx, hr;
    if (!WpClubLine(spr, mw, mh, &gx, &gy, &ax, &ay, &L, &sx)) return 0;
    hr = 4.5f * sx;
    for (y = 0; y < mh; y++) for (x = 0; x < mw; x++) { float dx = x + 0.5f - gx, dy = y + 0.5f - gy; mask[y * mw + x] = (BYTE)(dx * dx + dy * dy <= hr * hr || dx * ax + dy * ay < 0); }
    return 1; }
/* one weapon picture's texture (the live quads; made once) */
static SDL_Texture *WpTex(const WpImg *m)
{   static struct { const DWORD *px; SDL_Texture *t; } c[64]; static int n; int i;
    if (!m || !m->px || m->w <= 0 || m->h <= 0) return NULL;
    for (i = 0; i < n; i++) if (c[i].px == m->px) return c[i].t;
    if (n >= 64) return NULL;
    {   DWORD *px = (DWORD *)malloc((size_t)m->w * m->h * 4), *nx; int w = m->w, h = m->h, nw, nh;   /* (halved while over 256 tall: about the most it is drawn at - one level, no mips) */
        if (!px) return NULL; memcpy(px, m->px, (size_t)w * h * 4);
        while (h > 256 && (nx = GpuHalve(px, w, h, &nw, &nh)) != NULL) { free(px); px = nx; w = nw; h = nh; }
        c[n].px = m->px; c[n].t = GpuUpload(px, w, h); free(px); }
    return c[n++].t; }
/* queue a copy of g_w3s[pi] (a rider's picture: its object, depth, kind - one depth for all an object's polygons, their order decides: world3d.inc W3Sprites) */
static W3Spr *WpQueueLike(int pi)
{   if (pi < 0 || pi >= g_w3ns) return NULL;
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return NULL; g_w3s = nw; g_w3scap = nc; }
    g_w3s[g_w3ns] = g_w3s[pi]; return &g_w3s[g_w3ns++]; }
/* a live weapon quad over the rider's picture g_w3s[pi]: picture t with its corners (top left, top right, bottom right, bottom left) at the points X, Y of the picture
   (0..1 across its canvas: the picture's own texture coordinates - a mirrored tile maps them mirrored, as a weapon painted on it was); rgba: its colour (ABGR, alpha 255) */
static int WpLiveQuad(int pi, SDL_Texture *t, const float *X, const float *Y, unsigned rgba)
{   W3Spr *s; int k; float sx[4], sy[4];
    if (!t || pi < 0 || pi >= g_w3ns) return 0;
    for (k = 0; k < 4; k++) if (!W3TexToScreen(g_w3s[pi].u, g_w3s[pi].v, g_w3s[pi].x, g_w3s[pi].y, X[k], Y[k], &sx[k], &sy[k])) return 0;
    if (!(s = WpQueueLike(pi))) return 0;
    for (k = 0; k < 4; k++) { s->x[k] = sx[k]; s->y[k] = sy[k]; s->u[k] = (k == 1 || k == 2) ? 1.0f : 0.0f; s->v[k] = k >= 2 ? 1.0f : 0.0f; }
    s->t = t; s->tx = NULL; s->mk = NULL; s->id = 0; s->rgba = rgba;   /* (tx NULL: no shadow, no lamp of its own - world3d.inc) */
    return 1; }
/* the rider's picture g_w3s[pi] again, over the weapon just queued, only where mask mk (the pose's: hdrider.inc HrOccluder) says he is in front - vertex alpha 226 */
static void WpOccluder(int pi, SDL_Texture *mk)
{   W3Spr *s; if (!mk || !(s = WpQueueLike(pi))) return;
    s->mk = mk; s->tx = NULL; s->id = 0; s->rgba = 0xe2ffffffu; }
/* the weapon wpn (WpList's picture number) in the swing pose spr of the picture g_w3s[pi] (canvas pw x ph sprite pixels), the fist over it (mask mk, NULL none): along the
   game's club line from the grip, its length the club's x len (0: 1.08), back the part behind the grip - as it was painted (upright picture, grip at the bottom) */
static void WpSwingLive(int pi, int spr, int pw, int ph, int wpn, SDL_Texture *mk)
{   const WpImg *m; float gx, gy, ax, ay, L, sx, Lw, bk, hw, nx, ny, X[4], Y[4]; int k, W = 4 * pw, H = 4 * ph;
    WpList(); wpn &= 255; if (wpn <= 0 || wpn >= g_wpN || !(m = &g_wp[wpn])->px || m->w <= 0 || m->h <= 0) return;
    if (!WpClubLine(spr, W, H, &gx, &gy, &ax, &ay, &L, &sx)) return;
    Lw = L * (m->len > 0 ? m->len : 1.08f); bk = m->back; hw = Lw * (1 + bk) * m->w / m->h * 0.5f; nx = -ay; ny = ax;
    for (k = 0; k < 4; k++) { float a = k < 2 ? Lw : -Lw * bk, s = (k == 0 || k == 3) ? -hw : hw;   /* (0 tip left, 1 tip right, 2 butt right, 3 butt left: the picture's u across, v from the tip) */
        X[k] = (gx + ax * a + nx * s) / W; Y[k] = (gy + ay * a + ny * s) / H; }
    if (WpLiveQuad(pi, WpTex(m), X, Y, 0xffffffffu)) WpOccluder(pi, mk); }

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
    s->t = NULL; s->tx = NULL; s->mk = NULL; s->id = 0; s->oflags = 0; s->rgba = 0xff000000u | ((unsigned)B << 16) | ((unsigned)G << 8) | (unsigned)R; }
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
/* the stop sign's other side, bare steel (user 2026-12-26 "the stop sign is one side the other side should be silver steel"): analysis\shop\sign_back.py */
static const WpImg *WpSignSteel(void)
{   static WpImg m; static int tried; SDL_Surface *s, *c = NULL; int y;
    if (!tried) { tried = 1; if ((s = SDL_LoadPNG("mod\\shop\\shield_steel.png")) != NULL) { c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); }
        if (c) { WpList(); strcpy(m.name, "shield_steel"); m.len = 0.62f; m.back = 1.0f; m.w = c->w; m.h = c->h; m.px = (DWORD *)malloc((size_t)c->w * c->h * 4);
            if (m.px) for (y = 0; y < c->h; y++) memcpy(m.px + y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4); SDL_DestroySurface(c); } }
    return m.px ? &m : NULL; }
static int WpIsSign(int wpn) { WpList(); wpn &= 255; return wpn > 0 && wpn < g_wpN && !strcmp(g_wp[wpn].name, "shield"); }
/* (user, 2026-12-04 "can you double the size of the stop sign please"): at twice the size the stop sign no longer fits in the swing sprite's tile (64 pixels
   wide: it was cut off at the tile's edges), so like the nunchucks the picture only has the club taken out and the sign is drawn over the rider: one quad of
   its own texture, centred on the grip along the club's line (WpNunOverlay below) */
static int g_wpSignFront;   /* WpBackSign: the sign on his back stays over him (the swap below would hide it behind his picture - it is in his middle) */
static void WpSignQuad(const W3Spr *like, const WpImg *m, float gx, float gy, float ax, float ay, float L)
{   SDL_Texture *tex = WpTex(m); W3Spr *s; float Lw = L * m->len, hw = Lw * m->w / m->h, nx = -ay, ny = ax; int k;
    if (!tex) return;
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return; g_w3s = nw; g_w3scap = nc; }
    s = &g_w3s[g_w3ns++]; *s = *like;
    for (k = 0; k < 4; k++) { float t = (k == 0 || k == 1) ? 1.0f : -1.0f, w = (k == 0 || k == 3) ? -1.0f : 1.0f;   /* (0 top left, 1 top right, 2 bottom right, 3 bottom left: the top towards the club's tip) */
        s->x[k] = gx + ax * Lw * t + nx * hw * w; s->y[k] = gy + ay * Lw * t + ny * hw * w; s->u[k] = w < 0 ? 0.0f : 1.0f; s->v[k] = t > 0 ? 0.0f : 1.0f; }
    s->t = tex; s->tx = NULL; s->mk = NULL; s->rgba = 0xffffffffu; s->id = 0; s->oflags = 0; s->tyu = -1;   /* (not his tyre: drawn before him it was taken for the bike's place - the bike jumped sideways, user 2026-12-26 "the stop sign offsets the player a bit") */
    {   /* the club held behind him (the follow-through down his back, the wind-up over the shoulder): the sign is behind the rider, not pasted over his back
           (user, 2026-12-05 "the shield was all messed up") - the grip within the middle of his picture; out at his side (the strike) it stays in front.
           (One depth for the rider's polygons: the order in g_w3s decides - the sign goes before his picture) */
        float x0 = like->x[0], x1 = like->x[0]; int q;
        for (q = 1; q < 4; q++) { if (like->x[q] < x0) x0 = like->x[q]; if (like->x[q] > x1) x1 = like->x[q]; }
        if (g_w3ns >= 2 && !g_wpSignFront && gx > x0 + (x1 - x0) * 0.22f && gx < x1 - (x1 - x0) * 0.22f) { W3Spr t = g_w3s[g_w3ns - 1]; g_w3s[g_w3ns - 1] = g_w3s[g_w3ns - 2]; g_w3s[g_w3ns - 2] = t; } } }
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
    if (sign) {   /* held flat in front of the fist like a shield, its middle on the hand, nearly upright - it covers the glove whatever the arm does (user 2026-12-26 "redo it again it should just be backhand attacks and the
                     hand should be hidden by the shield itself") */
        float x0 = like.x[0], x1 = like.x[0], y0 = like.y[0], y1 = like.y[0], D, t; for (k = 1; k < 4; k++) { if (like.x[k] < x0) x0 = like.x[k]; if (like.x[k] > x1) x1 = like.x[k]; if (like.y[k] < y0) y0 = like.y[k]; if (like.y[k] > y1) y1 = like.y[k]; }
        D = 46.0f * (y1 - y0) / h; t = (gx < (x0 + x1) * 0.5f ? -1 : 1) * (g_wpClub[i].sw > 100 ? 0.24f : 0.10f);   /* (tipped outwards on the strike) */
        if (spr == 143 || spr == 162 || spr == 158) {   /* the backhand's wind-up: held across in front of him, so behind his picture - it sweeps out from there (user 2026-12-26 "for the first frame in front of the player to do a backhand attack") */
            gx += ((x0 + x1) * 0.5f - gx) * 0.35f; { const WpImg *st = WpSignSteel(); if (!st) st = &g_wp[sign]; g_wpSignFront = 1; WpSignQuad(&like, st, gx, gy, 0, -1, D * 0.5f / st->len); }   /* (its back towards us; the strike turns the STOP side round) */ g_wpSignFront = 0;
            if (g_w3ns >= 2) { W3Spr q = g_w3s[g_w3ns - 1]; g_w3s[g_w3ns - 1] = g_w3s[g_w3ns - 2]; g_w3s[g_w3ns - 2] = q; } return; }
        g_wpSignFront = 1; WpSignQuad(&like, &g_wp[sign], gx, gy, sinf(t), -cosf(t), D * 0.5f / g_wp[sign].len); g_wpSignFront = 0; return; }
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
   the wind-up and the recovery) a taser in the fist, drawn live over his picture (hdrider.inc) ---- */
#define HR_KICK 346                 /* (hdrider.inc's: the gun's kick pictures) */
#define HR_AIM 355                  /* (and the arm aimed ahead) */
#include "gun3d.inc"
#include "gun3d_uz.inc"
#include "gun3d_sg.inc"
static const short *G3Muz(int g, int f) { return g >= 3 ? g_lg[g - 3].muz[f] : g_g3Muz[g][f]; }
static const short *G3Back(int g, int f) { return g >= 3 ? g_lg[g - 3].back[f] : g_g3Back[g][f]; }
static int G3Gun(int w) { return w == RRA_FLARE ? 0 : w == RRA_BEARING ? 1 : w == RRA_TASER ? 2 : w == RRA_SHOTGUN ? 3 : w == RRA_RIFLE ? 4 : w == RRA_UZI ? 5 : -1; }
#define HR_GUN 388                  /* (and all of a gun's, the rider upright: the arm and the guns made in Blender) */
#define G3_RT(spr) ((spr) >= HR_UZ ? (spr) >= HR_UZ + HR_UZN : (spr) >= HR_RF ? (spr) >= HR_RF + HR_RFN : (spr) >= HR_BR ? (spr) >= HR_BR + HR_BRN : (spr) >= HR_GUN + G3_N)   /* the right arm's (HR_BR: the shotgun held up by its pump, HR_RF: the rifle swung round, gun3d_sg.inc) */
#define G3_AZ(f) g_g3Az[(f) < 19 ? (f) : (f) < 49 ? ((f) - 19) / 3 * 2 : ((f) - 49) / 4 * 3]   /* picture f of the 3D arm: how far round, degrees */
static int WpTaserPose(int spr, float *fx, float *fy)   /* 1 = arm out (the hand's place on the picture in fx, fy), 2 = another punch frame, 0 = not a punch */
{   if (spr == 178) { *fx = 0.040f; *fy = 0.205f; return 1; }
    if (spr == 197) { *fx = 0.050f; *fy = 0.220f; return 1; }
    if (spr == 193) { *fx = 0.950f; *fy = 0.212f; return 1; }
    if (spr == 176) { *fx = 0.135f; *fy = 0.185f; return 2; }   /* (the arm on its way out: the fist's place here too) */
    if (spr == 177) { *fx = 0.230f; *fy = 0.110f; return 2; }
    if (spr == 142) { *fx = 0.292f; *fy = 0.364f; return 3; }   /* (3 = the arm half way, lowered: the backhand's pose, HrQuad's armMid) */
    if (spr == 161) { *fx = 0.734f; *fy = 0.356f; return 3; }
    if (spr >= HR_KICK && spr < HR_KICK + 9) {   /* (4 = the gun's kick: the stretched arm bent - hdrider.inc HR_KICK) */
        static const float k[9][2] = { { 0.071f, 0.195f }, { 0.111f, 0.186f }, { 0.154f, 0.178f }, { 0.077f, 0.222f }, { 0.111f, 0.219f }, { 0.148f, 0.214f }, { 0.919f, 0.205f }, { 0.878f, 0.195f }, { 0.834f, 0.186f } };
        *fx = k[spr - HR_KICK][0]; *fy = k[spr - HR_KICK][1]; return 4; }
    if (spr >= HR_UZ) { const short *h = g_uzHand[(spr - HR_UZ) % HR_UZN]; *fx = G3_RT(spr) ? 1 - h[0] / 384.0f : h[0] / 384.0f; *fy = h[1] / 576.0f; return 4; }   /* (the Uzi's recoil) */
    if (spr >= HR_BR && spr < HR_RF + 2 * HR_RFN) { const short *h = spr >= HR_RF ? g_rfHand[(spr - HR_RF) % HR_RFN] : g_brHand[(spr - HR_BR) % HR_BRN]; *fx = G3_RT(spr) ? 1 - h[0] / 384.0f : h[0] / 384.0f; *fy = h[1] / 576.0f; return 4; }
    if (spr >= HR_GUN && spr < HR_GUN + 2 * G3_N) { int f = (spr - HR_GUN) % G3_N; float x = g_g3Hand[f][0] / 384.0f;   /* (the 3D arm: aimed, the kick, on its way up) */
        *fx = spr >= HR_GUN + G3_N ? 1 - x : x; *fy = g_g3Hand[f][1] / 576.0f; return f < 19 ? 1 : f < 49 ? 4 : 3; }
    if (spr >= HR_AIM && spr < HR_AIM + 33) {   /* (5 = the arm aimed ahead) */
        static const float k[33][2] = { { 0.050f, 0.187f }, { 0.063f, 0.172f }, { 0.079f, 0.155f }, { 0.101f, 0.139f }, { 0.128f, 0.124f }, { 0.163f, 0.111f }, { 0.208f, 0.101f }, { 0.262f, 0.095f }, { 0.327f, 0.093f }, { 0.331f, 0.076f }, { 0.334f, 0.060f }, { 0.058f, 0.214f }, { 0.068f, 0.198f }, { 0.080f, 0.181f }, { 0.096f, 0.164f }, { 0.117f, 0.149f }, { 0.146f, 0.136f }, { 0.182f, 0.126f }, { 0.229f, 0.119f }, { 0.286f, 0.117f }, { 0.290f, 0.100f }, { 0.293f, 0.083f }, { 0.940f, 0.206f }, { 0.927f, 0.191f }, { 0.911f, 0.174f }, { 0.890f, 0.158f }, { 0.862f, 0.143f }, { 0.827f, 0.130f }, { 0.783f, 0.120f }, { 0.729f, 0.114f }, { 0.664f, 0.112f }, { 0.660f, 0.095f }, { 0.657f, 0.078f } };
        *fx = k[spr - HR_AIM][0]; *fy = k[spr - HR_AIM][1]; return 5; }
    if (spr == 191) { *fx = 0.765f; *fy = 0.128f; return 2; }
    if (spr == 192) { *fx = 0.690f; *fy = 0.156f; return 2; }   /* (the right arm drawn back) */
    if (spr == 195) { *fx = 0.245f; *fy = 0.208f; return 2; }
    if (spr == 196) { *fx = 0.225f; *fy = 0.100f; return 2; }
    *fx = -1; return (spr >= 176 && spr <= 177) || (spr >= 191 && spr <= 192) || (spr >= 195 && spr <= 196) ? 2 : 0; }
static float g_wpMzUp; static int g_wpMzFwd;   /* (world3d.inc's: how far up the gun points now; it points ahead) */
static int WpTaserOut(void)   /* the player has the taser in hand: he is firing it (race\arsenal.c RangedTick) */
{   return g_cmHaveProg && g_cmProg.taserOut; }
static SDL_Texture *HudPic(const char *key, int *w, int *h);   /* (gpuscene.inc: data\mod\shop\<key>.png as a texture) */
/* the gun in the fist (user 2026-12-22 "do a proper sprite for all the new weapons"): data\mod\shop\<key>_hand.png - analysis\shop\ranged_pics.py, seen from its left side, the muzzle to the
   left -, turned over when the arm points right.  (hx, hy) the fist, dir -1 / 1 out to the left / right, th the fist's size; its muzzle in *mx, *my */
static int WpGunQuad(const W3Spr *like, int wpn, float hx, float hy, float dir, float th, float lean, float *mx, float *my)
{   static const struct { int w; const char *key; float len, gx, gy, mv; int up; } k3[11] = {   /* len: its length in fists; gx, gy: the fist's place on the picture; mv: the muzzle's height on it */
        { RRA_FLARE, "flare_gun_hand", 4.7f, 0.78f, 0.62f, 0.17f }, { RRA_BEARING, "bearing_gun_hand", 4.7f, 0.80f, 0.60f, 0.16f }, { RRA_TASER, "taser_hand", 4.1f, 0.86f, 0.62f, 0.19f },
        { RRA_SHOTGUN, "bb_shotgun_hand", 7.2f, 0.67f, 0.55f, 0.12f }, { RRA_RIFLE, "bb_rifle_hand", 7.4f, 0.75f, 0.62f, 0.12f }, { RRA_UZI, "bb_uzi_hand", 7.2f, 0.56f, 0.55f, 0.20f }, { RRA_STARS, "ninja_star_hand", 3.4f, 0.50f, 0.80f, 0.5f }, { RRA_BO, "bo_spike", 6.0f, 0.74f, 0.5f, 0.5f, 1 },
        { 101, "brass_hand_1", 1.5f, 0.95f, 0.5f, 0.5f }, { 102, "brass_hand_2", 1.5f, 0.95f, 0.5f, 0.5f }, { 103, "brass_hand_3", 1.5f, 0.95f, 0.5f, 0.5f } };   /* (WpBrassOverlay) */   /* (thrown: in the fist until they leave it, upright - user 2026-12-22; up: the picture lies, its left end goes up) */
    int i, k, pw, ph; SDL_Texture *t; W3Spr *s; float w, h, sl = sinf(lean * 0.0174533f), cl = cosf(lean * 0.0174533f);
    for (i = 0; i < 11 && k3[i].w != wpn; i++) {}
    if (i == 11 || !(t = HudPic(k3[i].key, &pw, &ph)) || pw <= 1) return 0;
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return 0; g_w3s = nw; g_w3scap = nc; }
    w = th * k3[i].len; h = w * ph / pw * (k3[i].up ? 1.7f : 1);   /* (the spike a little thicker than it is: it has to be seen) */ s = &g_w3s[g_w3ns++]; *s = *like;
    for (k = 0; k < 4; k++) { float u = k == 0 || k == 3 ? 0.0f : 1.0f, v = k < 2 ? 0.0f : 1.0f; s->u[k] = u; s->v[k] = v; s->x[k] = hx - dir * (u - k3[i].gx) * w; s->y[k] = hy + (v - k3[i].gy) * h;
        if (k3[i].up) { float al = (u - k3[i].gx) * w, ac = (v - k3[i].gy) * h;   /* leaning out by lean degrees, the way it will fly */
            s->x[k] = hx + dir * (ac * cl - al * sl); s->y[k] = hy + ac * sl + al * cl; } }
    s->t = t; s->tx = NULL; s->mk = NULL; s->rgba = 0xffffffffu; s->id = 0; s->oflags = 0;
    *mx = hx + dir * k3[i].gx * w; *my = hy + (k3[i].mv - k3[i].gy) * h; return 1; }
/* his glove again over what it holds (user 2026-12-22 "for the guns it should put the glove over the gun handle ... thrown weapons ... the glove hand over the top of it"): the piece of his own
   picture round the fist, (u0, v0) on it, rx x ry on the screen */
static void WpGloveQuad(const W3Spr *like, float u0, float v0, float rx, float ry)
{   W3Spr q = *like; float ulo, uhi, vlo, vhi, x0, x1, y0, y1, du, dv; int k;
    ulo = uhi = like->u[0]; vlo = vhi = like->v[0]; x0 = x1 = like->x[0]; y0 = y1 = like->y[0];
    for (k = 1; k < 4; k++) { if (like->u[k] < ulo) ulo = like->u[k]; if (like->u[k] > uhi) uhi = like->u[k]; if (like->v[k] < vlo) vlo = like->v[k]; if (like->v[k] > vhi) vhi = like->v[k];
        if (like->x[k] < x0) x0 = like->x[k]; if (like->x[k] > x1) x1 = like->x[k]; if (like->y[k] < y0) y0 = like->y[k]; if (like->y[k] > y1) y1 = like->y[k]; }
    if (x1 - x0 < 1 || y1 - y0 < 1) return;
    du = rx / (x1 - x0) * (uhi - ulo); dv = ry / (y1 - y0) * (vhi - vlo);
    for (k = 0; k < 4; k++) { float u = u0 + (like->u[k] > (ulo + uhi) / 2 ? du : -du), v = v0 + (like->v[k] > (vlo + vhi) / 2 ? dv : -dv);
        u = u < ulo ? ulo : u > uhi ? uhi : u; v = v < vlo ? vlo : v > vhi ? vhi : v; q.u[k] = u; q.v[k] = v;
        if (!W3TexToScreen(like->u, like->v, like->x, like->y, u, v, &q.x[k], &q.y[k])) return; }
    q.id = 0; q.oflags = 0;
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return; g_w3s = nw; g_w3scap = nc; }
    g_w3s[g_w3ns++] = q; }
/* the brass knuckles on his fist while he punches (user 2026-12-23 "when the brass knuckles are bought the knuckles should look like brass knuckles"): analysis\shop\mace_brass.py */
static void WpBrassOverlay(int spr, int pi)
{   float fx, fy, u0, u1, v0, v1, hx, hy, bx, by, y0, y1, th, mx, my; W3Spr like; int k, lv = WpBigGame() ? g_ars->s.dmgLv[0] : 0;
    if (lv < 1 || lv > 3 || pi < 0 || pi >= g_w3ns || WpTaserOut() || !WpTaserPose(spr, &fx, &fy) || fx < 0) return;
    like = g_w3s[pi]; u0 = u1 = like.u[0]; v0 = v1 = like.v[0]; y0 = y1 = like.y[0];
    for (k = 1; k < 4; k++) { if (like.u[k] < u0) u0 = like.u[k]; if (like.u[k] > u1) u1 = like.u[k]; if (like.v[k] < v0) v0 = like.v[k]; if (like.v[k] > v1) v1 = like.v[k]; if (like.y[k] < y0) y0 = like.y[k]; if (like.y[k] > y1) y1 = like.y[k]; }
    if (!W3TexToScreen(like.u, like.v, like.x, like.y, u0 + (u1 - u0) * fx, v0 + (v1 - v0) * fy, &hx, &hy) || !W3TexToScreen(like.u, like.v, like.x, like.y, u0 + (u1 - u0) * 0.5f, v0 + (v1 - v0) * fy, &bx, &by)) return;
    th = (y1 - y0) * 0.0367f; if (th < 2) th = 2;
    WpGunQuad(&like, 100 + lv, hx, hy, hx < bx ? -1.0f : 1.0f, th, 0, &mx, &my); }
/* a gun in the fist of an arm aimed ahead, deg round from the side (user 2026-12-24): its side picture shorter and shorter, tilted with the arm; from 60 degrees on seen from behind
   (<key>_rear.png - analysis\rider_hd\aim\guns.py).  g: the side picture's quad, made already; up: the kick */
static void WpAimGun(W3Spr *g, int wpn, float hx, float hy, float dir, float th, float deg, float up, float *mx, float *my)
{   float a = deg * 0.0174533f, cf = cosf(a), tilt = 0.30f * sinf(a) + up * (1 - 0.6f * sinf(a)), cs, sn; int k, pw, ph; SDL_Texture *t = NULL; const char *key = wpn == RRA_FLARE ? "flare_gun_rear" : wpn == RRA_BEARING ? "bearing_gun_rear" : wpn == RRA_TASER ? "taser_rear" : NULL;
    if (deg >= 60 && key && (t = HudPic(key, &pw, &ph)) != NULL && pw > 1) {
        float w = th * 2.3f, h = w * ph / pw, yaw = (90 - deg) / 30 * th * 0.5f;
        for (k = 0; k < 4; k++) { float u = k == 0 || k == 3 ? 0.0f : 1.0f, v = k < 2 ? 0.0f : 1.0f; g->u[k] = u; g->v[k] = v; g->x[k] = hx + (u - 0.5f) * w + (v < 0.5f ? dir * yaw : 0); g->y[k] = hy + (v - 0.80f) * h - up * th; }
        g->t = t; *mx = hx + dir * yaw; *my = hy - h * 0.55f - up * th; g_wpMzFwd = 1; g_wpMzUp = 0; return; }
    if (cf < 0.45f) cf = 0.45f; cs = cosf(tilt); sn = -sinf(tilt) * dir;
    for (k = 0; k < 4; k++) { float dx = (g->x[k] - hx) * cf, dy = g->y[k] - hy; g->x[k] = hx + dx * cs - dy * sn; g->y[k] = hy + dx * sn + dy * cs; }
    { float dx = (*mx - hx) * cf, dy = *my - hy; *mx = hx + dx * cs - dy * sn; *my = hy + dx * sn + dy * cs; }
    g_wpMzUp = tilt; }
/* the gun in the 3D arm's hand (user 2026-12-24 "make more frames for the guns ... use blender ... would a 3d blender version of the arm make more sense"): its own picture for each of the arm's
   (gun3d.inc), already cut where the glove, the sleeve and the rider are in front of it.  pi: his picture in g_w3s, spr its number (HR_GUN ..) */
static int g_g3Pi, g_g3Spr, g_g3Want; static double g_g3WantT; static float *g_w3P; static int g_w3Pcap;   /* (his picture + 1 and its number this frame; the aimed picture that points at the target, since when) */
static float g_g3Off; static double g_g3OffT;   /* how far the barrel, as drawn, points past the target (radians on the screen, clockwise), and when that was seen */
static double G3Ms(void) { LARGE_INTEGER t, f; QueryPerformanceCounter(&t); QueryPerformanceFrequency(&f); return t.QuadPart * 1000.0 / f.QuadPart; }
/* how far off (tx, ty) the barrel of picture f points: the angle from it to the target, seen from the muzzle - from up to an arm's length behind it when the target is nearer than that (a rider so near
   that the arm reaches past him is still in front of it; before, always from there: one far ahead was shot at past the barrel - user 2026-12-26 "the bullets look like they are shooting on an angle") */
static int G3Err(const W3Spr *s, int j, int g, int rt, int f, float tx, float ty, float *e)
{   float mx, my, bx, by, dx, dy, l, H = 0, d, X = G3Muz(g, f)[0], B = G3Back(g, f)[0]; int k; if (rt) { X = 384 - X; B = 384 - B; }
    if (!W3TexToScreen(s->u, s->v, g_w3P + 8 * j, g_w3P + 8 * j + 4, X / 384, G3Muz(g, f)[1] / 576.0f, &mx, &my) || !W3TexToScreen(s->u, s->v, g_w3P + 8 * j, g_w3P + 8 * j + 4, B / 384, G3Back(g, f)[1] / 576.0f, &bx, &by)) return 0;
    dx = mx - bx; dy = my - by; l = sqrtf(dx * dx + dy * dy); if (l < 0.01f) return 0; dx /= l; dy /= l;
    for (k = 1; k < 4; k++) { float q = fabsf(g_w3P[8 * j + 4 + k] - g_w3P[8 * j + 4]); if (q > H) H = q; }
    H *= 0.35f; d = (tx - mx) * dx + (ty - my) * dy; H = d >= H ? 0 : d <= 0 ? H : H - d;
    *e = atan2f(ty - (my - dy * H), tx - (mx - dx * H)) - atan2f(dy, dx); if (*e > 3.14159f) *e -= 6.28319f; if (*e < -3.14159f) *e += 6.28319f; return 1; }
/* the picture whose barrel, as drawn, points at (tx, ty), the middle of the reticle (user 2026-12-24 "it looks like its pointing too far to the right": the game's own angle is on the ground,
   the camera behind and above him sees one 15 degrees off as almost straight ahead) */
static void WpG3Aim(float tx, float ty)
{   int j = g_g3Pi - 1, g = G3Gun(g_cmProg.ranged), rt = G3_RT(g_g3Spr), f, best = -1; float be = 1e9f; const W3Spr *s; g_g3Pi = 0;
    if (g < 0 || j < 0 || j >= g_w3ns || g_w3Pcap < g_w3ns) return;
    s = &g_w3s[j];
    for (f = 0; f < 19; f++) { float e; if (!G3Err(s, j, g, rt, f, tx, ty, &e)) continue; e = fabsf(e);
        if (f == g_g3Want) e -= 0.05f;   /* (no flicker between two) */
        if (e < be) { be = e; best = f; } }
    g_g3Want = best; g_g3WantT = G3Ms();
    f = (g_g3Spr >= HR_GUN && g_g3Spr < HR_GUN + 2 * G3_N) ? (g_g3Spr - HR_GUN) % G3_N : g_g3Spr >= HR_UZ ? (g_g3Spr - HR_UZ) % HR_UZN / 2 : 99;   /* (what the picture drawn now is off by) */
    if (f < 19) { float e; if (G3Err(s, j, g, rt, f, tx, ty, &e)) { g_g3Off = e; g_g3OffT = G3Ms(); } }
    { static int lg = -1, n; if (lg < 0) lg = getenv("RR_AIMLOG") != NULL; if (lg && n++ < 400) LOG("gunaim frame %lu step %d picture %d (%.0f degrees) off %.0f spr %d", (unsigned long)g_gpuFrame, g_cmProg.aimStep, best, g_g3Az[best], be * 57.3f, g_g3Spr); } }
static volatile int g_hrReactShot;   /* (hdrider.inc) */
#define GUN_SC 0.90f   /* every gun this much of its pictures' size, in the hand and on the back (user 2026-12-26 "make the guns abit smaller please maybe 10% smaller") */
static int WpGun3D(int spr, int pi)
{   float hu = 0, hv = 0, hx = 192, hy = 0, sc = GUN_SC, hx0 = 192;   int g = G3Gun(g_cmProg.ranged), n = spr - HR_GUN, br = spr >= HR_BR, rt = G3_RT(spr), uz = spr >= HR_UZ, f = uz ? (spr - HR_UZ) % HR_UZN / 2 : br ? 0 : n % G3_N, pw, ph, k; W3Spr like; SDL_Texture *t;
    static const char *const key[6][2] = { { "flare_gun_a1", "flare_gun_a2" }, { "bearing_gun_a1", "bearing_gun_a2" }, { "taser_a1", "taser_a2" }, { "bb_shotgun_a1", "bb_shotgun_a2" }, { "bb_rifle_a1", "bb_rifle_a2" }, { "bb_uzi_a1", "bb_uzi_a2" } };
    int c = f, cw = G3_CELL, chh = G3_CELL; const short *mz, *bk, *q = NULL;
    float X[4], Y[4], x, y, x0, y0, x1, y1, mx, my, bx, by, dir; int sb = 0;
    if (g < 0 || n < 0 || spr >= HR_UZ + 2 * HR_UZN || (br && g != (uz ? 5 : spr >= HR_RF ? 4 : 3)) || pi < 0 || pi >= g_w3ns) return 0;
    if (uz) c = 2 * G3_N + (spr - HR_UZ) % HR_UZN;   /* (driven back, its bolt too) */
    else if (br) c = G3_N + (spr >= HR_RF ? (spr - HR_RF) % HR_RFN : (spr - HR_BR) % HR_BRN);
    if (g == 1 || g == 5) {   /* the slide - the Uzi's bolt, in its recoil's pictures - back at every shot (user 2026-12-26 "in the hand gun and uzi animations (not tazer) make the slide go back please while firing"): pictures of their own for the
                                    aimed and the kicked arm, on the clock */
        static int la = -1; static double t0; int a = g_cmProg.starAge; double ms; if (a >= 0 && (la < 0 || a < la)) t0 = G3Ms(); la = a; ms = G3Ms() - t0; sb = g == 1 ? a >= 0 && ms < 110 && f < 49 : uz;
        { static int n = -1; if (n < 0) { char *e = getenv("RR_KICKDUMP"); n = e ? atoi(e) : 0; } if (n > 0 && a >= 0 && ms < 200) { n--; g_hrReactShot = 1; LOG("gun kick frame %lu age %d %.0f ms slide %d", (unsigned long)g_gpuFrame, a, ms, sb); } }   /* (test switch RR_KICKDUMP=<n>: the first n frames of it saved) */ }
    if (g == 5 && !uz && RraUziEmpty(g_cmProg.taser, g_cmProg.reload)) c += G3_N;   /* (the clip run out: the pictures without the magazine) */
    if (g >= 3) q = g_lg[g - 3].cell[c + (rt ? g_lg[g - 3].n : 0)];
    mz = G3Muz(g, c); bk = G3Back(g, c);
    if (WpTaserPose(spr, &hu, &hv) && hu >= 0) { hx = 384 * (rt ? 1 - hu : hu); hx0 = hx; hy = 576 * hv; } else sc = 1;   /* (made smaller about the fist: the grip stays in the glove) */
    like = g_w3s[pi]; g_g3Pi = pi + 1; g_g3Spr = spr;
#define G3_AT(px, py, ox, oy) W3TexToScreen(like.u, like.v, like.x, like.y, (rt ? 384.0f - (px) : (float)(px)) / 384.0f, (py) / 576.0f, ox, oy)
    if (!G3_AT(0, 0, &x0, &y0) || !G3_AT(384, 576, &x1, &y1) || !G3_AT(hx + (mz[0] - hx) * sc, hy + (mz[1] - hy) * sc, &mx, &my) || !G3_AT(hx + (bk[0] - hx) * sc, hy + (bk[1] - hy) * sc, &bx, &by)) return 0;
#undef G3_AT
    if (!(t = HudPic(sb && g == 1 ? fabsf(y1 - y0) < 576 * 0.65f ? "bearing_gun_b2" : "bearing_gun_b1" : key[g][fabsf(y1 - y0) < 576 * 0.65f], &pw, &ph)) || pw <= 1) return 0;   /* (drawn small: the half-size pictures) */
    if (q) { cw = q[2]; chh = q[3]; x = q[4]; y = q[5]; } else { x = g_g3Pos[g][n][0]; y = g_g3Pos[g][n][1]; }
    if (rt) { x = 384 - cw - x; hx = 384 - hx; }
    for (k = 0; k < 4; k++) { X[k] = x + (k == 1 || k == 2 ? cw : 0); Y[k] = (hy + (y + (k >= 2 ? chh : 0) - hy) * sc) / 576.0f; X[k] = (hx + (X[k] - hx) * sc) / 384.0f; }
    if (!WpLiveQuad(pi, t, X, Y, 0xffffffffu)) return 0;
    if (q) { W3Spr *s = &g_w3s[g_w3ns - 1]; for (k = 0; k < 4; k++) { s->u[k] = (q[0] + (k == 1 || k == 2 ? cw : 0)) / (float)g_lg[g - 3].w; s->v[k] = (q[1] + (k >= 2 ? chh : 0)) / (float)g_lg[g - 3].h; } }
    else for (k = 0; k < 4; k++) { W3Spr *s = &g_w3s[g_w3ns - 1]; s->u[k] = (n % G3_COL + (k == 1 || k == 2)) / (float)G3_COL; s->v[k] = (n / G3_COL + (k >= 2)) / (float)G3_ROW; }
    {   /* the wrist does the rest: the gun turned about the fist till its barrel points at the target (the arm has 19 pictures, up to 9 degrees apart), 24 degrees at most, eased; not while it is worked */
        static float t; static double last; double now = G3Ms(), dt = now - last; float to = br && !uz ? 0 : now - g_g3OffT < 900 ? g_g3Off : 0, d, sx, sy, cs, sn; W3Spr *s = &g_w3s[g_w3ns - 1];
        if (to > 0.42f) to = 0.42f; if (to < -0.42f) to = -0.42f; if (dt > 150) t = 0; last = now; d = to - t; dt *= 0.006; t += d > dt ? (float)dt : d < -dt ? (float)-dt : d;
        if (t != 0 && sc != 1 && W3TexToScreen(like.u, like.v, like.x, like.y, (rt ? 384 - hx0 : hx0) / 384.0f, hy / 576.0f, &sx, &sy)) { cs = cosf(t); sn = sinf(t);
#define G3_TURN(px, py) { float ax_ = (px) - sx, ay_ = (py) - sy; px = sx + ax_ * cs - ay_ * sn; py = sy + ax_ * sn + ay_ * cs; }
            for (k = 0; k < 4; k++) G3_TURN(s->x[k], s->y[k]) G3_TURN(mx, my) G3_TURN(bx, by) }
#undef G3_TURN
    }
    if (g == 5 && g_cmProg.reload >= RRA_UZI_IN - RRA_UZI_UP && g_cmProg.reload < RRA_UZI_IN) {   /* the reload: a full magazine up into the grip (user 2026-12-28 "some way of showing the reload"), faster at the end */
        int mw, mh; SDL_Texture *mt = HudPic("bb_uzi_mag", &mw, &mh); float dx = mx - bx, dy = my - by, l = sqrtf(dx * dx + dy * dy), px, py, L = fabsf(y1 - y0) * 0.085f, hw, gx, gy, o; W3Spr *s;
        if (mt && mw > 1 && l > 0.01f && (s = WpQueueLike(pi))) { dx /= l; dy /= l; if (x1 > x0 ? dx < 0 : dx > 0) { px = x1 > x0 ? dy : -dy; py = x1 > x0 ? -dx : dx; } else { px = 0; py = 1; }   /* (p: along the grip, away from the barrel) */
            o = 1 - (g_cmProg.reload - (RRA_UZI_IN - RRA_UZI_UP)) / (float)RRA_UZI_UP; o = sqrtf(o < 0 ? 0 : o); hw = L * mw / mh / 2;
            gx = mx + (bx - mx) * 3.9f + px * L * (0.35f + 0.75f * o); gy = my + (by - my) * 3.9f + py * L * (0.35f + 0.75f * o);
            for (k = 0; k < 4; k++) { float a = k == 1 || k == 2 ? hw : -hw, b = k >= 2 ? L : 0; s->x[k] = gx + dx * a + px * b; s->y[k] = gy + dy * a + py * b; s->u[k] = k == 1 || k == 2; s->v[k] = k >= 2; }
            s->t = mt; s->tx = NULL; s->mk = NULL; s->id = 0; s->rgba = 0xffffffffu; } }
    dir = x1 > x0 ? -1.0f : 1.0f; g_wpTzDir = dir;   /* (x0: the outer end of the canvas on the arm's side) */
    g_wpMzFwd = G3_AZ(f) >= 60; g_wpMzUp = g_wpMzFwd ? 0 : atan2f(by - my, (mx - bx) * dir);
    WpNunQuad(&like, mx, my, mx + dir, my, 0.6f, 20, 20, 24); if (f < 49 || g_cmProg.starAge >= 0) g_wpTzSpr = g_w3ns - 1;   /* (a quick tap: the shot leaves while the arm is still drawn on its way up) */
    { static int was = -1; int e = g == 5 ? c >= G3_N && c < 2 * G3_N : g == 3 ? c == G3_N + 4 : g == 4 && c >= G3_N && (c - G3_N) % RF_RL >= 4; float bq = g == 5 ? 3.9f : g == 3 ? 2.7f : 3.4f; /* (the Uzi's: the magazine, at the grip) */ if (e && was == 0) { float ex = mx + (bx - mx) * bq, ey = my + (by - my) * bq; WpNunQuad(&like, ex, ey, ex + dir, ey, 0.6f, 120, 20, 15); g_sgEjSpr = g_w3ns - 1; g_sgEjNew = 1; g_sgEjDir = dir; } was = e; }
    /* (a speck at the muzzle: the shot starts there) */
    return 1; }
static int g_gunDrawn;   /* (hdrider.inc) */
static void WpTaserOverlay(int spr, int pi)   /* pi: his own picture in g_w3s (the last one may be the weapon on his back) */
{   float fx, fy, umin, umax, vmin, vmax, hx, hy, bx, by, dir, th; W3Spr like, own; const float *U, *V; int k, out, half, thrown = g_cmProg.ranged == RRA_STARS || g_cmProg.ranged == RRA_BO;
    if (g_w3ns < 1 || !WpTaserOut()) return;
    {   static int n = -1000; static unsigned long last;   /* (test switch RR_TASERDUMP=<n> + RR_DUMP_GPU: the first n arm-out frames read back as gpu801.bmp ...; -<n>: the first n frames of the firing, each) */
        if (n == -1000) { const char *e = getenv("RR_TASERDUMP"); n = e ? atoi(e) : 0; }
        if (n < 0) { { const W3Spr *q = &g_w3s[g_w3ns - 1]; LOG("taserdump %d spr %d quad %.0f %.0f %.0f %.0f u %.3f %.3f", 800 - n, spr, q->x[0], q->y[0], q->x[2], q->y[2], q->u[0], q->u[2]); } g_gpuReq = 800 - n; n++; }
        else if (n > 0 && WpTaserPose(spr, &fx, &fy) == 1 && (unsigned long)g_gpuFrame > last + 20) { g_gpuReq = 800 + n; n--; last = (unsigned long)g_gpuFrame; } }
    if (spr >= HR_GUN && !thrown) { g_gunDrawn = WpGun3D(spr, pi); return; }
    if (!(k = WpTaserPose(spr, &fx, &fy)) || fx < 0) return;
    out = k == 1; half = k >= 3 ? k - 2 : 0;
    like = own = g_w3s[pi >= 0 && pi < g_w3ns ? pi : g_w3ns - 1]; U = like.u; V = like.v;
    umin = umax = U[0]; vmin = vmax = V[0];
    for (k = 1; k < 4; k++) { if (U[k] < umin) umin = U[k]; if (U[k] > umax) umax = U[k]; if (V[k] < vmin) vmin = V[k]; if (V[k] > vmax) vmax = V[k]; }
    if (!W3TexToScreen(U, V, like.x, like.y, umin + (umax - umin) * fx, vmin + (vmax - vmin) * fy, &hx, &hy)) return;
    if (!W3TexToScreen(U, V, like.x, like.y, umin + (umax - umin) * 0.5f, vmin + (vmax - vmin) * fy, &bx, &by)) return;
    dir = hx < bx ? -1.0f : 1.0f; g_wpTzDir = dir;   /* (out from the body, whichever way the picture is turned) */
    {   float mx, my, y0 = like.y[0], y1 = like.y[0]; for (k = 1; k < 4; k++) { if (like.y[k] < y0) y0 = like.y[k]; if (like.y[k] > y1) y1 = like.y[k]; }
        th = (y1 - y0) * 0.0367f; if (th < 3) th = 3;   /* (his height: one size in every frame) */
        /* (the bo-shuriken's lean from upright: 45 degrees out with the arm stretched; the wind-up: 5 back towards him, then straight up - user 2026-12-22) */
        if ((!thrown || (!out && !half) || g_cmProg.starAge < 0 || g_cmProg.starAge > 12) && WpGunQuad(&like, g_cmProg.ranged, hx, hy, dir, th, spr == 176 ? -5.0f : spr == 177 ? 0.0f : 45.0f, &mx, &my)) { if (thrown) { mx = hx; my = hy; }
            g_wpMzUp = 0; g_wpMzFwd = 0;
            if (half == 3) {   /* aimed ahead (HR_AIM) */
                int st = (spr - HR_AIM) % 11 + 1; float deg = 10.0f * (st > 9 ? 9 : st), up = g_cmProg.taserMid == 2 ? 0.25f : g_cmProg.taserMid == 3 ? 0.50f : g_cmProg.taserMid == 4 ? 0.70f : 0;
                if (!thrown) WpAimGun(&g_w3s[g_w3ns - 1], g_cmProg.ranged, hx, hy, dir, th, deg, up, &mx, &my);
                WpGloveQuad(&own, umin + (umax - umin) * fx, vmin + (vmax - vmin) * fy, th * (1.6f - 0.006f * deg), th * (1.25f - 0.004f * deg));
                WpNunQuad(&like, mx, my, mx + dir, my, 0.6f, 20, 20, 24); g_wpTzSpr = g_w3ns - 1; return; }
            if (half) { W3Spr *g = &g_w3s[g_w3ns - 1]; int kk = (spr - HR_KICK) % 3; float up = half != 2 ? 0 : kk == 0 ? 0.25f : kk == 1 ? 0.50f : 0.70f, cs = half == 2 ? cosf(up) : 0.883f, sn = half == 2 ? -sinf(up) * dir : 0.469f * dir;   /* (28 degrees down, along the lowered arm, about the fist; the kick: up with the forearm and a little more, 14 / 29 / 40) */
                for (k = 0; k < 4; k++) { float dx = g->x[k] - hx, dy = g->y[k] - hy; g->x[k] = hx + dx * cs - dy * sn; g->y[k] = hy + dx * sn + dy * cs; }
                WpGloveQuad(&own, umin + (umax - umin) * fx, vmin + (vmax - vmin) * fy, th * 1.6f, th * 1.25f);
                if (half == 2) { g_wpMzUp = up; float dx = mx - hx, dy = my - hy; mx = hx + dx * cs - dy * sn; my = hy + dx * sn + dy * cs; WpNunQuad(&like, mx, my, mx + dir, my, 0.6f, 20, 20, 24); g_wpTzSpr = g_w3ns - 1; }   /* (a slow machine that never drew the stretched arm: the shot leaves from here) */
                return; }
            WpNunQuad(&like, mx, my, mx + dir, my, 0.6f, 20, 20, 24); if (out) g_wpTzSpr = g_w3ns - 1;
            WpGloveQuad(&own, umin + (umax - umin) * fx, vmin + (vmax - vmin) * fy, th * 1.6f, th * 1.25f); return; } }   /* (a speck at the muzzle: the shot, the lightning start there) */
    if (!out && half != 3) return;
    if (thrown) { WpNunQuad(&like, hx - 1, hy, hx + 1, hy, 1, 30, 30, 34); g_wpTzSpr = g_w3ns - 1; return; }   /* (a ninja star: it leaves from here - world3d.inc W3StarDraw) */
    th = fabsf(hx - bx) * 0.105f; if (th < 3) th = 3;   /* (the stun gun: a dark body in the fist, its two prongs ahead) */
    WpNunQuad(&like, hx - dir * th * 0.9f, hy, hx + dir * th * 2.2f, hy, th * 0.62f, 28, 28, 34);
    WpNunQuad(&like, hx - dir * th * 0.6f, hy - th * 0.18f, hx + dir * th * 1.8f, hy - th * 0.18f, th * 0.14f, 235, 200, 40);
    WpNunQuad(&like, hx + dir * th * 2.2f, hy - th * 0.38f, hx + dir * th * 3.4f, hy - th * 0.38f, th * 0.10f, 190, 195, 205);
    WpNunQuad(&like, hx + dir * th * 2.2f, hy + th * 0.38f, hx + dir * th * 3.4f, hy + th * 0.38f, th * 0.10f, 190, 195, 205);
    g_wpTzSpr = g_w3ns - 1; }   /* (the lightning only when it hits, from here to the rider hit - user 2026-12-22 "the attack should hit the enemy adn then only hit them with lightning") */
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
#define WP_BACK_KATANA RRA_N        /* ... and its slot in g_wpBack, past the arsenal's weapons (the player's own is RRA_KATANA, 2026-12-26) */
#define WP_BACK_N (RRA_N + 1)
static WpImg g_wpBack[WP_BACK_N]; static int g_wpBackLoaded; static WpImg g_wpShK[RRA_SHK_N], g_wpShFlat[RRA_SHK_N]; static int g_wpSh3d;   /* (g_wpShFlat: the flat pictures - on his back; g_wpSh3d: the kinds with a turned picture, bit k) */
static void WpBackLoad(void)   /* (the main thread: the worker only looks at them) */
{   static const char *key[WP_BACK_N] = { NULL, "metal_bat", NULL, "tire_iron", "bike_chain", NULL, NULL, "mace", NULL, "shield", "wrench", NULL, NULL, "katana", "bb_shotgun_back", "bb_rifle_back", "katana" };
    int i, y; if (g_wpBackLoaded) return; g_wpBackLoaded = 1;
    for (i = 1; i < WP_BACK_N; i++) { char path[MAX_PATH]; SDL_Surface *s, *c = NULL; WpImg *m = &g_wpBack[i];
        if (!key[i]) continue;
        _snprintf(path, sizeof path, "mod\\shop\\%s.png", key[i]); path[sizeof path - 1] = 0;
        if ((s = SDL_LoadPNG(path)) != NULL) { c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); }
        if (!c) continue;
        lstrcpynA(m->name, key[i], sizeof m->name); m->w = c->w; m->h = c->h; m->px = (DWORD *)malloc((size_t)c->w * c->h * 4);
        if (m->px) for (y = 0; y < c->h; y++) memcpy(m->px + y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4);
        SDL_DestroySurface(c); }
    g_wpShK[0] = g_wpBack[RRA_SHIELD];   /* the other kinds of shield (arsenal_api.h g_rraShields): their pictures, put in the shield's place by WpShieldSync */
    /* (user 2026-12-31 "make the shields 3d in blender and angle them a little bit like they are protecting the player": <key>_3d.png, a Blender render of the
       picture as a plate turned outward - analysis\shop\s3d; drawn for the raised shield where it is there, the shop keeps the flat picture) */
    for (i = 0; i < 2 * RRA_SHK_N; i++) { char path[MAX_PATH]; SDL_Surface *s, *c = NULL; WpImg *m = &g_wpShK[i % RRA_SHK_N]; int d3 = i >= RRA_SHK_N;
        if (!d3 && i == 0) continue;
        _snprintf(path, sizeof path, d3 ? "mod\\shop\\%s_3d.png" : "mod\\shop\\%s.png", g_rraShields[i % RRA_SHK_N].key); path[sizeof path - 1] = 0;
        if ((s = SDL_LoadPNG(path)) != NULL) { c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888); SDL_DestroySurface(s); }
        if (!c) continue;
        if (d3) { g_wpSh3d |= 1 << (i % RRA_SHK_N); g_wpShFlat[i % RRA_SHK_N] = *m; }
        lstrcpynA(m->name, "shield", sizeof m->name); m->w = c->w; m->h = c->h; m->px = (DWORD *)malloc((size_t)c->w * c->h * 4);
        if (m->px) for (y = 0; y < c->h; y++) memcpy(m->px + y * c->w, (BYTE *)c->pixels + (size_t)y * c->pitch, (size_t)c->w * 4);
        SDL_DestroySurface(c); } }
static void WpShieldSync(void) { int k = g_ars ? RraShieldKind(&g_ars->s) : 0; if (g_wpShK[k].px && g_wpBack[RRA_SHIELD].px != g_wpShK[k].px) g_wpBack[RRA_SHIELD] = g_wpShK[k]; }
/* the chain's swing poses (HiBob 81..89, 100..117: the HD Rider pack draws the chain as a thin grey whip there): no chain on the back while one is swung (user,
   2026-12-06 "chain is still on back while waving the chain"), and the whip drawn as a chain - steel links, dark and bright by turns, a dark rim a pixel
   out, as the game's own sprite has it (user, 2026-12-06 "replace the attack chain please with something that looks more like the sprite") */
static int WpChainPose(int spr) { return (spr >= 81 && spr <= 89) || (spr >= 100 && spr <= 117); }
/* ---- the chain whip, live (user, 2026-12-22 "it should be like a whip motion when attacking"): the HD pack paints the whip into each chain pose; its path (whip.inc,
   generated by analysis\shop\whip_find.py: 13 points from the glove to the tip) is cut out of the picture when it is painted (WpWhipCut, a picture worker) and a live
   chain is drawn in its place (WpWhipLive): a Verlet chain per rider, pinned at his glove, pulled towards the pose's painted shape - hard near the glove, softly towards
   the tip - with each link kept at the shape's length from the one before.  A new pose moves the shape and the chain follows it from the glove out: the tip trails and
   snaps round - the whip's crack */
static int WpWhipIdx(int spr) { int i; for (i = 0; i < (int)(sizeof g_whipPath / sizeof g_whipPath[0]); i++) if (g_whipPath[i].spr == spr) return i; return -1; }
static void WpWhipCut(DWORD *px, const BYTE *lab, int W, int H, int spr)   /* (a picture worker) the painted whip of chain pose spr out of px (W x H, its part map lab): grey within R of its path */
{   int i = WpWhipIdx(spr), k, x, y; const float R = 7.0f;
    if (i < 0 || !px || !lab) return;
    for (k = 0; k < WHIP_NP - 1; k++) { float ax = g_whipPath[i].p[k][0] * W, ay = g_whipPath[i].p[k][1] * H, bx = g_whipPath[i].p[k + 1][0] * W, by = g_whipPath[i].p[k + 1][1] * H, dx = bx - ax, dy = by - ay, dd = dx * dx + dy * dy;
        int x0 = (int)((ax < bx ? ax : bx) - R), x1 = (int)((ax > bx ? ax : bx) + R) + 1, y0 = (int)((ay < by ? ay : by) - R), y1 = (int)((ay > by ? ay : by) + R) + 1;
        if (k == WHIP_NP - 2) { x0 -= 4; x1 += 4; y0 -= 4; y1 += 4; }   /* (a little past the tip) */
        if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > W) x1 = W; if (y1 > H) y1 = H;
        for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) { DWORD c = px[y * W + x]; int r, g, b, mx, mn; float t, ex, ey;
            if (!(c >> 24) || lab[y * W + x] != 0) continue;
            t = dd > 0 ? ((x - ax) * dx + (y - ay) * dy) / dd : 0; if (t < 0) t = 0; if (t > 1) t = 1;
            ex = x - (ax + dx * t); ey = y - (ay + dy * t); if (ex * ex + ey * ey > R * R * (k == WHIP_NP - 2 ? 1.6f : 1.0f)) continue;
            r = (c >> 16) & 255; g = (c >> 8) & 255; b = c & 255; mx = r > g ? (r > b ? r : b) : (g > b ? g : b); mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            if (mx - mn < 55 && mx > 45) px[y * W + x] = 0; } } }
#define WHIP_SIMS 16
static struct { unsigned key, frame; float p[WHIP_NP][2], o[WHIP_NP][2]; } g_whipSim[WHIP_SIMS];
static void WpWhipLive(int pi, unsigned key, int spr)   /* the chain whip of chain pose spr over the picture g_w3s[pi] (rider key: his own chain's motion) */
{   int i = WpWhipIdx(spr), k, s = -1, it, init = 0; unsigned old = 0xffffffffu; W3Spr like; float T[WHIP_NP][2], rest[WHIP_NP], sx0, sy0, sc, r;
    if (i < 0 || pi < 0 || pi >= g_w3ns) return;
    like = g_w3s[pi];
    for (k = 0; k < WHIP_NP; k++) if (!W3TexToScreen(like.u, like.v, like.x, like.y, g_whipPath[i].p[k][0], g_whipPath[i].p[k][1], &T[k][0], &T[k][1])) return;
    if (!W3TexToScreen(like.u, like.v, like.x, like.y, g_whipPath[i].p[0][0], g_whipPath[i].p[0][1] + 0.01f, &sx0, &sy0)) return;
    sc = sqrtf((sx0 - T[0][0]) * (sx0 - T[0][0]) + (sy0 - T[0][1]) * (sy0 - T[0][1])) / 0.01f;   /* (screen pixels the picture's height) */
    if (sc < 1) return;
    for (k = 0; k < WHIP_SIMS; k++) { if (g_whipSim[k].key == key) { s = k; break; } if (g_gpuFrame - g_whipSim[k].frame < old || !g_whipSim[k].key) { old = g_whipSim[k].key ? g_gpuFrame - g_whipSim[k].frame : 0; if (s < 0 || !g_whipSim[k].key) s = k; } }
    if (g_whipSim[s].key != key) { g_whipSim[s].key = key; init = 1; }
    else if (g_gpuFrame - g_whipSim[s].frame > 8) init = 1;   /* (a new swing after a while: from the pose's shape) */
    else { float dx = g_whipSim[s].p[0][0] - T[0][0], dy = g_whipSim[s].p[0][1] - T[0][1]; if (dx * dx + dy * dy > 0.04f * sc * sc) init = 1; }   /* (a jump: the camera) */
    if (init) { memcpy(g_whipSim[s].p, T, sizeof T); memcpy(g_whipSim[s].o, T, sizeof T); g_whipSim[s].frame = g_gpuFrame; }
    for (k = 1; k < WHIP_NP; k++) rest[k] = sqrtf((T[k][0] - T[k - 1][0]) * (T[k][0] - T[k - 1][0]) + (T[k][1] - T[k - 1][1]) * (T[k][1] - T[k - 1][1]));
    while (g_whipSim[s].frame != g_gpuFrame) {   /* one step a frame (a frame's catch-up: at most 8) */
        float (*p)[2] = g_whipSim[s].p, (*o)[2] = g_whipSim[s].o;
        g_whipSim[s].frame++;
        p[0][0] = o[0][0] = T[0][0]; p[0][1] = o[0][1] = T[0][1];   /* (the glove: pinned) */
        for (k = 1; k < WHIP_NP; k++) { float f = (float)k / (WHIP_NP - 1), kf = 0.42f * powf(1 - f, 1.4f) + 0.05f, vx = (p[k][0] - o[k][0]) * 0.86f, vy = (p[k][1] - o[k][1]) * 0.86f;
            o[k][0] = p[k][0]; o[k][1] = p[k][1]; p[k][0] += vx + (T[k][0] - p[k][0]) * kf; p[k][1] += vy + (T[k][1] - p[k][1]) * kf; }   /* (inertia, then the pull to the pose's shape) */
        for (it = 0; it < 3; it++) for (k = 1; k < WHIP_NP; k++) { float dx = p[k][0] - p[k - 1][0], dy = p[k][1] - p[k - 1][1], d = sqrtf(dx * dx + dy * dy);   /* (the links: each its length from the one before) */
            if (d > 1e-4f) { float m = rest[k] / d; p[k][0] = p[k - 1][0] + dx * m; p[k][1] = p[k - 1][1] + dy * m; } } }
    r = 0.0062f * sc;   /* (a link's half width: the painted whip's ~3 picture pixels) */
    for (k = 0; k < WHIP_NP - 1; k++) { int h; float (*p)[2] = g_whipSim[s].p;   /* two links a segment: face on (bright, its hole dark) and edge on by turns - as the nunchucks' chain */
        for (h = 0; h < 2; h++) { float ax = p[k][0] + (p[k + 1][0] - p[k][0]) * h * 0.5f, ay = p[k][1] + (p[k + 1][1] - p[k][1]) * h * 0.5f, bx = p[k][0] + (p[k + 1][0] - p[k][0]) * (h + 1) * 0.5f,
                by = p[k][1] + (p[k + 1][1] - p[k][1]) * (h + 1) * 0.5f, mx = (ax + bx) * 0.5f, my = (ay + by) * 0.5f, ex = (bx - ax) * 0.62f, ey = (by - ay) * 0.62f;
            if (!h) { WpNunQuad(&like, mx - ex, my - ey, mx + ex, my + ey, r, 196, 199, 207); WpNunQuad(&like, mx - ex * 0.55f, my - ey * 0.55f, mx + ex * 0.55f, my + ey * 0.55f, r * 0.38f, 40, 40, 45); }
            else WpNunQuad(&like, mx - ex, my - ey, mx + ex, my + ey, r * 0.42f, 146, 149, 158); } } }
/* the poses with the rider on his bike (HiBob 0..232 and 252..255); the rest (241..247, 256..: thrown off, tumbling, lying, standing, walking, running back,
   picking the bike up, the bike alone) carry no weapon on the back (user, 2026-12-13 "when the biker falls off the bike dont show the weapon on them. it
   should only be on their back while they are riding") */
static int WpRidingPose(int spr) { return (spr >= 0 && spr <= 232) || (spr >= 252 && spr <= 255) || spr == 326 || spr == 327; }   /* (326 / 327: hdrider.inc's guard poses) */
static int WpBackOfPic(int pic)   /* the g_wpBack slot of WpList picture pic (2 the tire iron .. 9 the katana; a mod's own picture: the club) */
{   static const int map[10] = { 0, 1, 3, 5, 6, 7, 9, 8, 10, WP_BACK_KATANA }; pic &= 255; return pic > 0 && pic < 10 ? map[pic] : 1; }
static int WpBackShield(const RrGpuQuad *q)   /* 1: the player carries a shield that is not in his hand - on his back, over the weapon there (user 2026-12-31 "show me the shields on the back of the rider": put away it was not drawn at all) */
{   if (q->riderSprite < 0 || q->objKind != RRO_PLAYER || WpClubSprite(q->riderSprite) || WpChainPose(q->riderSprite) || !WpRidingPose(q->riderSprite) || !WpBigGame()) return 0;
    return RraCarried(&g_ars->s, RRA_SHIELD) && g_ars->s.equipped != RRA_SHIELD; }
static int WpBackOf(const RrGpuQuad *q)   /* the weapon on rider q's back: an arsenal weapon number (arsenal_api.h), 0 = none */
{   int w;
    if (q->riderSprite < 0 || (q->objKind != RRO_PLAYER && q->objKind != RRO_RIDER) || WpClubSprite(q->riderSprite) || WpChainPose(q->riderSprite)
        || !WpRidingPose(q->riderSprite)) return 0;
    WpBackLoad();

    if (q->objKind == RRO_PLAYER && WpBigGame()) w = g_ars->s.equipped;
    else if (q->objKind == RRO_RIDER && q->riderRow == 15) w = WP_BACK_KATANA;   /* (an assassin - colour row 15, race\rankings.c: his katana) */
    else if (q->objKind == RRO_PLAYER && WpChoice() > 0 && (size_t)q->objId >= 0x10000u && *(const int *)((size_t)q->objId + 0x1c8) == 1) w = WpBackOfPic(WpChoice());   /* (a plain race / the
                                                                     Course Editor's race option: the chosen weapon - it was the class's billy club, a katana chosen showed a club on the back) */
    else { int cls; if ((size_t)q->objId < 0x10000u) return 0; cls = *(const int *)((size_t)q->objId + 0x1c8); w = cls == 1 ? 1 : cls == 2 ? 4 : 0; }
    return w > 0 && w < WP_BACK_N && g_wpBack[w].px ? w : 0; }
static int WpRiderPic(const RrGpuQuad *q)   /* a computer rider's picture over his club on a swing (0 = the game's own): an assassin's katana */
{   return q->objKind == RRO_RIDER && q->riderRow == 15 && WpClubSprite(q->riderSprite) ? WP_KATANA : 0; }
/* the weapon on a rider's back, live (user, 2026-12-22 "can you avoid painting it directly please it makes no sense they should all be live drawn overlays" - it was
   painted onto every riding picture: a picture per pose, colours and weapon): where it hangs is the pose's own (WpBackAnchor, worked out once with the pose's mask -
   hdrider.inc HrMaskBuild), the weapon is a quad over the rider each frame (WpBackLive) and the rider's picture is drawn again over it where his helmet, his bike or
   anything below the jacket but clothes is (the mask, WpBackMask) - as it was painted: behind the helmet and the bike, over the jacket */
/* the back of a 4x rider picture px (W x H ARGB) with its part map lab (0 keep, 1 helmet, 2 jacket, 3 stripes, 4 trousers, 5 bike), in 4x pixels: a[0] the back's middle x,
   a[1] its top (under the helmet), a[2] its height, a[3] its width, a[4] the rider from the helmet's top to the jacket's end (the weapon's scale), a[5] the jacket's last
   row; 0 = no back.  anc: where the stop sign hangs (WpBackSign: the collar, his middle, in fractions of the picture) */
static int WpBackAnchor(const DWORD *px, const BYTE *lab, int W, int H, float *a, float *anc)
{   int x, y, n = 0, top = -1, bot = -1, hbot = -1, htop = -1; double sx = 0; float cx, th, tw, S;
    if (anc) anc[7] = 0;
    if (!lab || !px) return 0;
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) { int l = lab[y * W + x]; if (!(px[y * W + x] >> 24)) continue;
        if (l == 1) { if (htop < 0) htop = y; hbot = y; }
        if (l == 2 || l == 3) { if (top < 0) top = y; bot = y; } }
    if (top < 0 || bot - top < 24) return 0;
    if (hbot > top && hbot < bot) top = hbot;   /* (the back: from under the helmet to the jacket's end) */
    for (y = top; y <= bot; y++) for (x = 0; x < W; x++) { int l = lab[y * W + x]; if ((l == 2 || l == 3) && (px[y * W + x] >> 24)) { sx += x; n++; } }
    th = (float)(bot - top); if (n < 200 || th < 24) return 0;
    cx = (float)(sx / n); tw = n / th;
    if (tw > th * 1.2f) tw = th * 1.2f;   /* (arms out: the back is not that wide) */
    S = htop >= 0 && htop < top ? (float)(bot - htop) : th * 1.5f;
    a[0] = cx; a[1] = (float)top; a[2] = th; a[3] = tw; a[4] = S; a[5] = (float)bot;
    if (anc) { anc[0] = cx / W; anc[1] = (float)top / H; anc[7] = 1; }   /* (the stop sign: drawn over the rider at the size it has in the hand - user, 2026-12-04) */
    return 1; }
/* the back's mask (mw x mh, a whole fraction of the 4x picture): where the rider stays in front of the weapon on his back - his helmet, his bike, and below the jacket's end
   (bot, 4x rows) anything but clothes; set where half the picture's pixels there are.  The visor (no part of its own) goes with the helmet, and a speck of the bike's colour
   on his sleeve is left out: the long guns pass behind the one and over the other */
static void WpBackMask(const DWORD *px, const BYTE *lab, int W, int H, int bot, int mw, int mh, BYTE *mask)
{   int x, y, i, j, fx = W / mw, fy = H / mh, hb = -1, x0 = W, x1 = -1;
    if (fx < 1) fx = 1; if (fy < 1) fy = 1;
    for (y = 0; y < H && y < bot; y++) { int c = 0; for (x = 0; x < W; x++) c += lab[y * W + x] == 1 && (px[y * W + x] >> 24); if (c >= 24) { hb = y; for (x = 0; x < W; x++) if (lab[y * W + x] == 1) { if (x < x0) x0 = x; if (x > x1) x1 = x; } } }   /* the helmet's place */
    for (y = 0; y < mh; y++) for (x = 0; x < mw; x++) { int c = 0;
        for (j = 0; j < fy; j++) for (i = 0; i < fx; i++) { int X = x * fx + i, Y = y * fy + j, l; if (X >= W || Y >= H) continue; l = lab[Y * W + X];
            if ((px[Y * W + X] >> 24) && (l == 1 || l == 5 || (l == 0 && Y <= hb && X >= x0 - 12 && X <= x1 + 12) || (Y > bot && l != 2 && l != 3 && l != 4))) c++; }
        mask[y * mw + x] = (BYTE)(2 * c >= fx * fy); }
    {   int *st = (int *)malloc(mw * mh * sizeof(int)), k, id = 1, big = 0, mid = 0, any; struct { int n, x0, x1, mean, low; } part[256]; if (!st) return;   /* its parts, one by one */
        memset(part, 0, sizeof part);
        for (k = 0; k < mw * mh; k++) if (mask[k] == 1) { int n = 0, q, a0 = mw, a1 = -1, c = 253, sx = 0; if (id < 252) c = ++id; st[n++] = k; mask[k] = (BYTE)c;
            for (q = 0; q < n; q++) { int cx = st[q] % mw, cy = st[q] / mw; sx += cx; if (cx < a0) a0 = cx; if (cx > a1) a1 = cx;
                for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) { int X = cx + i, Y = cy + j; if (X >= 0 && Y >= 0 && X < mw && Y < mh && mask[Y * mw + X] == 1) { mask[Y * mw + X] = (BYTE)c; st[n++] = Y * mw + X; } } }
            if (c > 252) { for (q = 0; q < n; q++) mask[st[q]] = 0; continue; }
            part[c].n = n; part[c].x0 = a0; part[c].x1 = a1; part[c].mean = sx / n; part[c].low = k / mw * fy > hb;   /* (k: its topmost cell; low: a part of the bike) */
            if (part[c].low && n > big) { big = n; mid = part[c].mean; } }
        /* a speck (less than 60 cells together) goes, and so do the bike's panels ahead of him, off to a side: the gun on his back is nearer than they are.  Its tail and wheel stay (254) */
        for (k = 0; k < mw * mh; k++) if (mask[k]) { int c = mask[k]; mask[k] = (BYTE)(part[c].n < 60 ? 0 : !part[c].low ? 1 : part[c].x0 <= mid && part[c].x1 >= mid ? 254 : 0); }
        for (x = 0; x < mw; x++) { any = 0;   /* and what the tail has round it - its lamp, no part of its own, the dark under it: the tail above it and on both sides */
            for (y = 0; y < mh; y++) { if (mask[y * mw + x] == 254) any = 1; else if (any && !mask[y * mw + x]) {
                for (i = x - 1; i >= 0 && mask[y * mw + i] != 254; i--) ; for (j = x + 1; j < mw && mask[y * mw + j] != 254; j++) ;
                if (i >= 0 && j < mw) mask[y * mw + x] = 1; } } }
        for (k = 0; k < mw * mh; k++) mask[k] = mask[k] != 0; free(st); } }
/* the pose (user 2026-12-26 "when attacking and there's a weapon on the back can you make it adjust the angles and position based on what the pose is doing", "use the helmet for your point
   of reference of where it should be placed"): a[5] his spine's lean, radians to the right of upright (waist -> helmet), a[6], a[7] the helmet's middle from a[0], a[1], a[8] its radius (4x
   pixels; 0: not found).  WpSpineAt: the point k helmet radii below the helmet's middle, down his spine; WpLean: the degrees what hangs there is turned by - about half his lean */
static float WpLean(const float *a, int mir) { float d = (mir ? -a[5] : a[5]) * 57.29578f; d *= d > 0 ? 0.6f : 0.45f; return d < -20 ? -20 : d > 22 ? 22 : d; }
static void WpSpineAt(const float *a, float k, float *x, float *y) { *x = a[0] + a[6] - sinf(a[5]) * k * a[8]; *y = a[1] + a[7] + cosf(a[5]) * k * a[8]; }
static void WpLeanOf(const DWORD *px, const BYTE *lab, int W, int H, float *a)
{   int x, y, n = 0, m = 0, h0 = -1, h1 = -1, y1 = (int)(a[1] + a[2]); double s = 0, b = 0; float r, l;
    a[5] = a[6] = a[7] = a[8] = 0;
    for (y = 0; y < y1 && y < H; y++) { int c = 0; for (x = 0; x < W; x++) c += lab[y * W + x] == 1 && (px[y * W + x] >> 24); if (c >= 24) { if (h0 < 0) h0 = y; h1 = y; } }
    if (h0 < 0 || h1 - h0 < 24) return;
    r = (h1 - h0) * 0.5f;
    for (y = h0 + (int)(r * 0.5f); y <= h1 - (int)(r * 0.5f); y++) {   /* across it, row by row: the visor too, no part of its own */
        int c = 0, p = 0, x0, x1; for (x = 0; x < W; x++) if (lab[y * W + x] == 1 && (px[y * W + x] >> 24)) { p += x; c++; }
        if (c < 8) continue; p /= c;
        for (x0 = p; x0 > 0 && p - x0 < r * 1.3f && (px[y * W + x0 - 1] >> 24) && lab[y * W + x0 - 1] <= 1; x0--) ;
        for (x1 = p; x1 < W - 1 && x1 - p < r * 1.3f && (px[y * W + x1 + 1] >> 24) && lab[y * W + x1 + 1] <= 1; x1++) ;
        s += (x0 + x1) * 0.5; n++; }
    for (y = (int)(a[1] + a[2] * 0.7f); y < y1 && y < H; y++) for (x = 0; x < W; x++) if (lab[y * W + x] >= 2 && lab[y * W + x] <= 4 && (px[y * W + x] >> 24)) { b += x; m++; }   /* (his waist: a stretched arm does not count) */
    if (n < 8 || m < 50) return;
    a[6] = (float)(s / n) - a[0]; a[7] = (h0 + h1) * 0.5f - a[1]; a[8] = r;
    l = a[1] + a[2] * 0.85f - (h0 + h1) * 0.5f; if (l > r) a[5] = atan2f((float)(s / n - b / m), l); }
/* the weapon back (an arsenal number, + 0x80: the tile is drawn mirrored) on the back of the picture g_w3s[pi] (canvas pw x ph sprite pixels; a: WpBackAnchor's), the rider
   over it where mask mk says: the grip up over his right shoulder, the striking end down to his left hip (mirrored: the same way round on the screen); the stop sign is
   not drawn here (WpBackSign) */
static void WpBackLive(int pi, int pw, int ph, int back, int act, const float *a, SDL_Texture *mk)
{   const WpImg *m; int mir = back & 0x80, W = 4 * pw, H = 4 * ph, k; float cx, top, th, tw, S, Lw, Ww, ax, ay, nx, ny, gx, gy, X[4], Y[4];
    back &= 0x7f;
    if (back == RRA_SHIELD) WpShieldSync();
    if (!a || a[2] <= 0 || back <= 0 || back >= WP_BACK_N || back == RRA_TASER || !(m = &g_wpBack[back])->px || m->w <= 0 || m->h <= 0) return;
    if (back == RRA_SHIELD && g_ars && g_wpShFlat[RraShieldKind(&g_ars->s)].px) m = &g_wpShFlat[RraShieldKind(&g_ars->s)];   /* (flat on his back, not the turned picture of the guard) */
    cx = a[0]; top = a[1]; th = a[2]; tw = a[3]; S = a[4];
    Lw = S * (back == RRA_MACE ? 0.84f : back == 4 ? 0.55f : 0.80f); Ww = Lw * m->w / m->h;   /* (0.80 of the rider from the helmet's top to the jacket's end - was 0.95: user, 2026-12-22
                                                                    "make the weapon on the back abit smaller please it seems too long"; 4, the bike chain: a coil over the back, smaller - user, 2026-12-06 "chain is
                                                                    too big, reduce it please"; the mace: a short weapon) */
    if (back == 1) { Lw *= 0.88f; Ww *= 1.14f; }   /* (30 % thicker for its length: user 2026-12-23 "make the bat abit thicker on the back") */   /* (the metal bat: shorter on the back - user, 2026-12-22 20 %; then the whole bat 10 % bigger, here and in the hand, 2026-12-23) */

    if (back == RRA_SHIELD) { Lw = 190 * (g_ars ? RraShield(&g_ars->s)->size / 100.0f : 1); Ww = Lw * m->w / m->h; }   /* (as big as in his hand - WpSignQuad: 2 x 0.62 x the club's 37.5 sprite pixels -, over his whole back, one size in every pose: user 2026-12-24 "the stop sign on the back seems to have gone small again can you make it bigger", "way too small still") */   /* (the stop sign: on his back like the rest now, behind his helmet and arms - user, 2026-12-22 "the stop sign should be angled on
                                                                    the back, seems to be in front of the sprite not behind it"; it was hung over him, WpBackSign) */
    else if (Ww > tw * 0.9f) { Lw *= tw * 0.9f / Ww; Ww = tw * 0.9f; }   /* (a wide picture: smaller) */
    {   float kd = (back == RRA_KATANA || back == WP_BACK_KATANA) ? (getenv("RR_OLDKATBACK") ? 0.0f : 12.0f) : 0.0f, d0 = (39.8f + kd) * 0.0174533f;   /* (the katana: 12 degrees more over to the right, 52 off upright - the long gun
                                                                    beside it hangs at 46, the two read as one: user 2026-12-30 "angle the katana slightly more right ... to differentiate it between that and a shotgun"; RR_OLDKATBACK=1 as before) */
    ax = mir ? sinf(d0) : -sinf(d0); ay = cosf(d0); if (act && back != RRA_SHIELD && a[8] > 0) { float d = (39.8f + kd + WpLean(a, mir)) * 0.0174533f; ax = mir ? sinf(d) : -sinf(d); ay = cosf(d); WpSpineAt(a, 2.6f, &cx, &top); top -= 0.18f * th; } }   /* (attacking: with his body) */
    nx = mir ? ay : -ay; ny = mir ? -ax : ax;   /* (grip -> tip: down and to the left, 40 degrees off upright - was 25: user, 2026-12-22 "angle the
                                                                    weapon abit more please its obscured by the bike; move the weapon up abit too"; mirrored: to the right, the picture flipped across) */
    if (back == 4) {   /* the bike chain: one strand of links slung over his right shoulder and down across his back to the left hip, sagging a little (user, 2026-12-22 "the bike chain
                          should be a single chain over the shoulder please" - it was the shop picture's coil) */
        W3Spr like = g_w3s[pi]; float px[17], py[17], L2 = S * 0.95f, ok = 1, sx0, sy0, sc; int n = 16, i;
        float x0 = cx + (mir ? -0.28f : 0.28f) * th, y0 = top + 0.02f * th;   /* (over the right shoulder - placed from the back's height: tw, the jacket's mean width, is narrow) */
        float x1 = cx + (mir ? 0.30f : -0.30f) * th, y1 = top + 0.62f * th, dx, dy, d, ox, oy;   /* (the left side of the waist: on the jacket, above the seat - flatter, user 2026-12-22 "angle the chain on the back abit more") */
        dx = x1 - x0; dy = y1 - y0; d = sqrtf(dx * dx + dy * dy); if (d > L2) { x1 = x0 + dx * L2 / d; y1 = y0 + dy * L2 / d; dx = x1 - x0; dy = y1 - y0; d = L2; }
        if (d < 1) return;
        ox = dy / d; oy = -dx / d; if (oy < 0) { ox = -ox; oy = -oy; }   /* (the sag: downward) */
        for (i = 0; i <= n && ok; i++) { float t = (float)i / n, sg = 0.07f * d * sinf(3.14159265f * t);
            ok = W3TexToScreen(like.u, like.v, like.x, like.y, (x0 + dx * t + ox * sg) / W, (y0 + dy * t + oy * sg) / H, &px[i], &py[i]); }
        if (!ok || !W3TexToScreen(like.u, like.v, like.x, like.y, (x0 + 1) / W, y0 / H, &sx0, &sy0)) return;
        { static int lg = -1; if (lg < 0) lg = getenv("RR_CHAINLOG") != NULL; if (lg) LOG("chain back: W %d H %d cx %.1f top %.1f th %.1f tw %.1f S %.1f -> 4x %.1f,%.1f .. %.1f,%.1f screen %.1f,%.1f .. %.1f,%.1f", W, H, cx, top, th, tw, S, x0, y0, x1, y1, px[0], py[0], px[n], py[n]); }
        sc = sqrtf((sx0 - px[0]) * (sx0 - px[0]) + (sy0 - py[0]) * (sy0 - py[0]));   /* (screen pixels a 4x picture pixel) */
        for (i = 0; i < n; i++) { float mx = (px[i] + px[i + 1]) * 0.5f, my = (py[i] + py[i + 1]) * 0.5f, ex = (px[i + 1] - px[i]) * 0.62f, ey = (py[i + 1] - py[i]) * 0.62f;   /* (links: face on and
                                                                    edge on by turns, as the nunchucks' chain - in the jacket's shade) */
            if (!(i & 1)) { WpNunQuad(&like, mx - ex, my - ey, mx + ex, my + ey, 4.5f * sc, 176, 179, 187); WpNunQuad(&like, mx - ex * 0.55f, my - ey * 0.55f, mx + ex * 0.55f, my + ey * 0.55f, 1.7f * sc, 40, 40, 45); }
            else WpNunQuad(&like, mx - ex, my - ey, mx + ex, my + ey, 1.8f * sc, 132, 135, 143); }
        WpOccluder(pi, mk); return; }
    if (back == RRA_SHIELD) { ax = 0; ay = -1; nx = 1; ny = 0; }   /* (a shield hangs upright, its top up - not slung across as a weapon: the Stop Sign read upside down) */
    gx = cx + (mir ? -0.05f : 0.05f) * tw - ax * Lw * 0.5f; gy = top + (back == RRA_SHIELD ? 0.30f : 0.18f) * th - ay * Lw * 0.5f;   /* (the middle high on the back - 0.18 of it down, was 0.30: the grip up past the right shoulder) */
    for (k = 0; k < 4; k++) { float t = k < 2 ? Lw : 0, s = (k == 0 || k == 3) ? -Ww * 0.5f : Ww * 0.5f;   /* (0 tip left, 1 tip right, 2 grip right, 3 grip left: u across, v from the tip) */
        X[k] = (gx + ax * t + nx * s) / W; Y[k] = (gy + ay * t + ny * s) / H; }
    if (WpLiveQuad(pi, WpTex(m), X, Y, 0xffe0e0e0u)) WpOccluder(pi, mk); }   /* (0.88 of its colours, as painted: in the jacket's shade) */
/* the long gun slung on his back (user 2026-12-26 "both these weapons should be visible on the riders back"): the shotgun or the rifle, whichever he carries, while it is not in his hand - slim, about where the main weapon hangs
   and nearly at its angle, the muzzle up over his right shoulder, 46 degrees off upright to that one's 40 ("just match the existing weapon position and angle and change the
   angle slightly", "tilt it so it doesnt clip into the helmet"), under the main weapon; as WpBackLive, the same place and mask */
static int WpGunBackOf(const RrGpuQuad *q, int inHand)
{   if (q->objKind != RRO_PLAYER || inHand || !g_cmHaveProg || !RraLongGun(g_cmProg.ranged) || (q->objFlags & RRQ_SHADOW) || q->riderSprite < 0) return 0;
    if (!WpRidingPose(q->riderSprite)) return 0;
    WpBackLoad(); return g_wpBack[g_cmProg.ranged].px ? g_cmProg.ranged : 0; }
/* the swings (140 / 141, 155 / 156, 159 / 160; user 2026-12-26 "during those poses the rider twists their body completely side ways"): his back faces the left edge of the picture as he swings to the
   right, the right edge as he swings to the left, so the long gun stands there nearly upright, the muzzle still over his right shoulder.  Where its middle is, across from the helmet's middle on the
   screen in helmet-to-saddle heights (a[4]); 155 mirrored and 159 as the user placed them in the drag page, the others fitted to the jacket.  0: not a swing */
static float WpSwingBack(int spr, int mir)
{   static const struct { short spr; float asIs, mirrored; } k[] = { { 140, 0.165f, -0.15f }, { 141, 0.165f, -0.145f }, { 155, 0.15f, -0.168f }, { 156, 0.125f, -0.13f }, { 159, -0.168f, 0.155f },
        { 160, -0.13f, 0.12f } }; int i;
    for (i = 0; i < (int)(sizeof k / sizeof k[0]); i++) if (k[i].spr == spr) return mir ? k[i].mirrored : k[i].asIs;
    return 0; }
static void WpBackGun(int pi, int pw, int ph, int gun, int spr, int mir, const float *a, SDL_Texture *mk)
{   const WpImg *m = &g_wpBack[gun]; int W = 4 * pw, H = 4 * ph, k; float th, Lw, Ww, ax, ay, nx, ny, gx, gy, X[4], Y[4], low, ang, ln, t9;
    float sw = WpSwingBack(spr, mir);
    if (!a || a[2] <= 0 || !m->px || m->w <= 0 || m->h <= 0) return;
    th = a[2]; Lw = GUN_SC * a[4] * (gun == RRA_RIFLE ? 0.84f : 0.82f); Ww = Lw * m->w / m->h * 0.72f;
    /* its angle, degrees off upright: 46, more upright as he leans to the left; two poses as the user drew them (2026-12-26): the strike to the left, his head over there, 21, and the swing to
       either side, his body turned sideways, 11.7 */
    ln = (mir ? -a[5] : a[5]) * 57.29578f; low = ln * (ln > 0 ? 0.1f : 0.45f); ang = 46 + (low < -20 ? -20 : low);
    t9 = (-ln - 11) / 8; if (t9 < 0) t9 = 0; if (t9 > 1) t9 = 1; ang += (21 - ang) * t9; if (sw != 0) ang = 11.7f;
    ax = sinf(ang * 0.0174533f); ay = -cosf(ang * 0.0174533f); nx = -ay; ny = mir ? -ax : ax;   /* (stock -> muzzle; ax to the right on the screen till below) */
    /* its place, from the helmet: the muzzle level with the helmet's middle ("raise the weapon ... approximately half way of the helmet always"), the gun across his spine under it, but the muzzle far
       enough to the right that the barrel passes the helmet */
    if (a[8] > 0) { float R = a[8] > 0.125f * a[4] ? a[8] : 0.125f * a[4], hx = a[0] + a[6], m = (mir ? 1 : -1) * sinf(a[5]) * 3.3f * a[8] - 0.046f * t9 * a[4] + ax * Lw * 0.5f, c = (ln > 10 ? 1.4f : 1.2f) * R / -ay;
        if (m < c) m = c;
        m -= ax * Lw * 0.5f; gx = hx + (mir ? -m : m); gy = a[1] + a[7] - ay * Lw * 0.5f;
        if (sw != 0) { gx = hx + (mir ? -sw : sw) * a[4]; gy = a[1] + a[7] + 0.327f * a[4]; } }   /* (a swing: at the edge his back is turned to) */
    else { gx = a[0]; gy = a[1] + 0.26f * th; }
    if (mir) ax = -ax;
    for (k = 0; k < 4; k++) { float t = k < 2 ? Lw * 0.5f : -Lw * 0.5f, s = (k == 0 || k == 3) ? -Ww * 0.5f : Ww * 0.5f; if (mir) s = -s; X[k] = (gx + ax * t + nx * s) / W; Y[k] = (gy + ay * t + ny * s) / H; }
    if (WpLiveQuad(pi, WpTex(m), X, Y, 0xffe0e0e0u)) WpOccluder(pi, mk); }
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
    { 0, 0 }, { 1.0f, 0.12f }, { 1.0f, 0.10f }, { 1.0f, 0.08f }, { 0.9f, 0.05f }, { 1.10f, 0.55f }, { 1.12f, 0.06f }, { 1.38f, 0.23f }, { 1.15f, 0.10f }, { 0.62f, 1.0f }, { 0.95f, 0.08f }, { 0, 0 }, { 0, 0 }, { 1.6f, 0.084f }, { 0, 0 }, { 0, 0 }, { 1.6f, 0.084f } };   /* (11, 12, 14, 15: ranged; the player's katana and the assassins') */
static void WpGuardWeapon(int right, int back, int pw, int ph, float fx, float fy, float ang, int front)
{   static struct { const DWORD *px; SDL_Texture *t; } tex[WP_BACK_N]; const WpImg *m; W3Spr like, *s; float umin, umax, vmin, vmax, dx, dy, gx, gy, ex, ey, ax, ay, nx, ny, sc, Lw, bk, hw; int k, flip;
    if (back == RRA_SHIELD) WpShieldSync();
    if (g_w3ns < 1 || back <= 0 || back >= WP_BACK_N || pw <= 0 || ph <= 0 || !(m = &g_wpBack[back])->px || m->w <= 0 || m->h <= 0) return;
    if (tex[back].px != m->px) { if (tex[back].t) SDL_DestroyTexture(tex[back].t); tex[back].px = m->px;
        tex[back].t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, m->w, m->h);
        if (tex[back].t) { SDL_UpdateTexture(tex[back].t, NULL, m->px, m->w * 4); SDL_SetTextureBlendMode(tex[back].t, SDL_BLENDMODE_BLEND); } }
    if (!tex[back].t) return;
    like = g_w3s[g_w3ns - 1];
    umin = umax = like.u[0]; vmin = vmax = like.v[0];
    for (k = 1; k < 4; k++) { if (like.u[k] < umin) umin = like.u[k]; if (like.u[k] > umax) umax = like.u[k]; if (like.v[k] < vmin) vmin = like.v[k]; if (like.v[k] > vmax) vmax = like.v[k]; }
    if (back == RRA_SHIELD && g_ars && RraShieldKind(&g_ars->s) == RRA_SHK_SIGN) fx -= 5.0f;   /* the Stop Sign a little out from him (user 2026-12-31 "hold it further away from the rider just slightly"): 5 sprite pixels, before the mirror */
    if (right) fx = pw - fx;
    ang *= 0.0174533f; dx = (right ? -10.0f : 10.0f) * cosf(ang); dy = -10.0f * sinf(ang);   /* (10 sprite pixels along the weapon, in the picture) */
    if (!W3TexToScreen(like.u, like.v, like.x, like.y, umin + (umax - umin) * fx / pw, vmin + (vmax - vmin) * fy / ph, &gx, &gy)) return;
    if (!W3TexToScreen(like.u, like.v, like.x, like.y, umin + (umax - umin) * (fx + dx) / pw, vmin + (vmax - vmin) * (fy + dy) / ph, &ex, &ey)) return;
    ax = ex - gx; ay = ey - gy; sc = sqrtf(ax * ax + ay * ay);
    { static int lg = -1, n; if (lg < 0) lg = getenv("RR_GUARDLOG") != NULL; if (lg && n++ < 30) LOG("guardwpn frame %lu back %d right %d pic %dx%d fist %.1f,%.1f dir %.1f,%.1f uv %.2f..%.2f %.2f..%.2f dObj %.1f", (unsigned long)g_gpuFrame, back, right, pw, ph, gx, gy, ax, ay, umin, umax, vmin, vmax, like.dObj); }   /* (test switch RR_GUARDLOG=1) */
    if (sc < 0.5f) return;
    ax /= sc; ay /= sc; sc /= 10.0f;   /* (screen pixels a sprite pixel) */
    Lw = 37.5f * g_wpgShape[back].len * sc; if (back == RRA_SHIELD && g_ars) Lw *= RraShield(&g_ars->s)->size / 100.0f;   /* (the smaller kinds of shield: arsenal_api.h) */ bk = g_wpgShape[back].back; hw = Lw * (1 + bk) * m->w / m->h * 0.5f;
    nx = -ay; ny = ax; flip = back == RRA_SHIELD ? (g_ars && (g_wpSh3d >> RraShieldKind(&g_ars->s) & 1) && !right) : ny > 0;   /* (a turned shield: its far edge outward on either side) */   /* (the picture's right side - a katana's spine - up) */
    if (g_w3ns == g_w3scap) { int nc = g_w3scap ? g_w3scap * 2 : 1024; W3Spr *nw = (W3Spr *)realloc(g_w3s, sizeof(W3Spr) * nc); if (!nw) return; g_w3s = nw; g_w3scap = nc; }
    s = &g_w3s[g_w3ns++]; *s = like;
    for (k = 0; k < 4; k++) { int tip = k == 0 || k == 1; float w = (k == 0 || k == 3) ? -1.0f : 1.0f, a = tip ? Lw : -Lw * bk;   /* (0 tip left, 1 tip right, 2 butt right, 3 butt left) */
        s->x[k] = gx + ax * a + nx * hw * w; s->y[k] = gy + ay * a + ny * hw * w; s->u[k] = (w < 0) != flip ? 0.0f : 1.0f; s->v[k] = tip ? 0.0f : 1.0f; }
    s->t = tex[back].t; s->tx = NULL; s->mk = NULL; s->rgba = 0xffffffffu; s->id = 0; s->oflags = 0; s->tyu = -1;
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
    g_wpSignFront = 1; WpSignQuad(&like, &g_wp[p], Tx, Ty + D * 0.5f, 0.70710678f, -0.70710678f, D * 0.5f / g_wp[p].len); g_wpSignFront = 0; }   /* (no strap: user, 2026-12-04 "forget the strap it looks odd";
        turned 45 degrees on his back, its top to the right - user, 2026-12-04 "when the sign is resting on the back of the rider can you just rotate it by 45 degrees") */
