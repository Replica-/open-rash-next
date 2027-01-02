/* weather.inc - time of day and weather of True 3D races (included by rrddraw.c after hdsky.inc; nothing here changes the game state, Pseudo 3D is untouched).
 *
 *   Time of day   Cycle (a day every g_vid.dayMin minutes of unpaused race time, carried on from race to race) / Dawn / Day / Sunset / Night
 *   Weather       Clear / Rain (overcast, grey fog, streaks, lightning) / Snow (white fog, flakes, snow on what faces up, banks by the road) / Heavy rain / Heavy snow / Torrential rain (three times the heavy rain, pea-soup fog, 20 % darker)
 * Both are changed in the race's Esc pause (the game's "quit?" prompt, race_session.c rr_PromptKey asks RR_PauseKey first): Up / Down = row,
 * Left / Right = value; written to video.ini (time_of_day, weather, day_minutes).  Test switches: RR_TOD=0..4, RR_WEATHER=0..2, RR_TOD_CLOCK=<0..1> (a fixed
 * time of the cycle: 0 = midnight, 0.25 sunrise, 0.5 noon, 0.75 sunset).
 * One colour model (WxCompute) feeds every layer: the sky (WxSky, from HsDraw: tint, graded sky, stars, sun / moon, clouds and skyline tinted), the 3D
 * world (WxWorld, from W3Draw: render3d.h tint / saturation / fog / snow / point lights - the lamps and police lights are world3d.inc's), the game's
 * remaining polygons (WxBatchMod) and the rain / snow in front of it all (WxParticles, before the HUD).  Day + Clear = the picture as before. */
static const char *WpRowName(void); static void WpRowStep(int d); static int WpTorch(void);   /* weapons.inc (a Big Game: the weapons the player owns; the Miner's Lamp charm) */
static float g_wxShelter;   /* 0..1: the camera under a roof (a tunnel, world3d.inc g_w3InTunnel): the rain / snow fades out, its sound muffled */
static int g_wxPause, g_wxSel, g_wxDirty;   /* the Esc prompt is up / its row / a setting changed (saved when it closes) */
static double g_wxClock = 0.30, g_wxTime;  /* the cycle's time of day (0..1, starts mid-morning); seconds of unpaused True 3D race time (animation) */
static LARGE_INTEGER g_wxLast;
typedef struct WxState {
    float t, e, day, tw, dark;             /* time of day, sun height (-1 midnight .. 1 noon), daylight 0..1, twilight 0..1, how much lights show 0..1 */
    float tint[3], sat;                    /* the world's colour multiplier and saturation */
    float skyTop[3], skyHor[3], skyA;      /* sky gradient laid over the panorama (0..1 colours) and its cover */
    float stars, cloud[3], cloudA;         /* stars 0..1; clouds' colour / opacity */
    float fog[3], fogStart, fogEnd, fogMax, mist;   /* fog colour, start / full in segments, strength; 1 = it lies low (ground mist) */
    float snow, flash;                     /* snow cover; lightning 0..1 */
    float hor[3], glint, rain;             /* the colour low in the sky (haze; fog, what water reflects), sun glints on water, rain (puddles) */
    float red, redPm;                      /* the red sky of dawn / sunset 0..1 (WxRedSky), and which: 0 morning, 1 evening */
} WxState;
static WxState g_wx;
#define WX_FLASH 0.09f   /* how much a strike lights the view up at its height, 0..1 */
static int g_wxBoltN;   /* lightning strikes so far (the bolt's shape) */
static float g_wxBolt = 6, g_wxFlashT = 9, g_wxThunderIn, g_wxThunderAmp;   /* seconds to the next lightning, since the last one; to its thunder, how loud */
/* the weather's sound (dsound.dll RR_Ambience / RR_Thunder, synthesised there): kind 0 / 1 rain / 2 snow with a volume, or kind -1 = a thunder of strength v */
static void WxSound(int kind, float v)
{   static void (__stdcall *amb)(int, float); static void (__stdcall *thu)(float); static int init, lastK = -9; static float lastV = -1;
    if (!init) { HMODULE m = GetModuleHandleA("rrdsound.dll"); init = 1; if (m) { amb = (void (__stdcall *)(int, float))GetProcAddress(m, "RR_Ambience"); thu = (void (__stdcall *)(float))GetProcAddress(m, "RR_Thunder"); } }
    if (kind < 0) { if (thu) thu(v); return; }
    if (amb && (kind != lastK || fabsf(v - lastV) > 0.01f)) { amb(kind, v); lastK = kind; lastV = v; } }

static int WxEnv(const char *n, int v, int lo, int hi) { const char *e = getenv(n); if (e && *e) { v = atoi(e); if (v < lo) v = lo; if (v > hi) v = hi; } return v; }
/* weather and time of day by level (user, 2026-12-20, rule RULE_WEATHER - Game Options "Weather by level"; off = the Esc pause's own settings as before):
     level 1  daylight, fixed                          level 2  a random time of day (shown: the day and the time)
     level 3  random weather (not torrential) and time level 4  a random weather, the time changes along the course
     level 5  a random weather, the time cycles the further into the course you go
   one weather the whole run (user, 2026-12-20) - a rainy run at level 4 / 5 builds to torrential rain for one / two stretches of the course (LwPlan nb, LwWxAt)
   rolled again whenever a race ends, won or lost (GpuRaceEnd: LwRoll) and shown on the track page's level panel (RR_LevelWx, ui\menu_screen.c).  The course's
   snow (Sierra Nevada) beats rain: once it sets in, it snows (WxWeatherRaw).  Test switches: RR_TOD / RR_TOD_CLOCK / RR_WEATHER still win; RR_LWSEED=<n> the roll,
   RR_LWLEVEL=<1..5> the level it is made for */
static unsigned g_lwSeed; static int g_lwRolled;
static int CpLevelNow(void);   /* campaign.inc: the player's level 0..4 */
static void LwRoll(void)
{   const char *e = getenv("RR_LWSEED"), *s = getenv("RR_SEED");
    if (e && *e) g_lwSeed = (unsigned)atoi(e) * 2654435761u + 1;
    else if (!g_lwRolled && s && *s) g_lwSeed = (unsigned)atoi(s) * 2246822519u + 7;   /* (repeatable tests: the first roll from the seed) */
    else g_lwSeed = g_lwSeed * 1664525u + 1013904223u + GetTickCount() * (s && *s ? 0u : 2654435761u);
    g_lwRolled = 1; }
/* one weather for the whole run (user, 2026-12-20: "the weather effect should be consistent across the entire run (with the exception of sierra nevada where snow always takes over
   where its been flagged to do so). However, where the weather can be torrential it will transition to torrential for abit of the course periodically depending on the Level"):
   w[0] the run's weather; at levels 4 and 5 a rainy run (rain, heavy rain) builds to torrential rain for nb stretches - centred at bc[k] (0..1 of the course), bl long, easing in
   and out (by the clock since 2026-12-26: LwTick).  nw / w[1..] are no longer used (the old stretches of changing weather) */
typedef struct LwPlan { int lv, nw, w[4], day; double t0, span; int nb; double bc[3], bl; } LwPlan;
static int LwLevel(void) { const char *e = getenv("RR_LWLEVEL"); int l = e && *e ? atoi(e) - 1 : CpLevelNow(); return l < 0 ? 0 : l > 4 ? 4 : l; }
static LwPlan LwMakeLv(int lv, int track)   /* (track 1..5) */
{   LwPlan P; unsigned r; int i;
    static const int pool3[6] = { 0, 0, 1, 2, 3, 4 };   /* (level 3: clear more often; no torrent) */
    if (!g_lwRolled) LwRoll();
    memset(&P, 0, sizeof P); P.lv = lv < 0 ? 0 : lv > 4 ? 4 : lv; r = g_lwSeed ^ (unsigned)(P.lv + 1) * 0x9e3779b9u;
#define LW_R() (r = r * 1103515245u + 12345u, (r >> 8) & 0xffff)
    P.day = LW_R() % 7; P.nw = 1; P.t0 = 0.5;
    if (P.lv >= 1) P.t0 = (LW_R() % 1000) / 1000.0;
    if (P.lv == 2) P.w[0] = pool3[LW_R() % 6];
    if (track == 5 && (P.w[0] == 2 || P.w[0] == 4)) P.w[0]--;   /* never snow on the Pacific Highway: rain / heavy rain instead (user 2026-12-26 "it never snows in the PCH btw") */
    if (P.lv >= 3) { static const int pool45[5] = { 0, 1, 2, 3, 4 };   /* (torrential: only as the rain's stretches below) */
        P.span = P.lv == 3 ? 0.3 : 0.85; P.w[0] = pool45[LW_R() % 5];
        if (track == 5 && (P.w[0] == 2 || P.w[0] == 4)) P.w[0]--;   /* (as below) */
        if (P.w[0] == 1 || P.w[0] == 3) {   /* a rainy run: torrential stretches - level 4 one, level 5 two and longer, spread over the course */
            P.nb = P.lv == 3 ? 1 : 2; P.bl = P.lv == 3 ? 0.08 : 0.11;
            for (i = 0; i < P.nb; i++) { double lo = 0.12 + 0.78 * i / P.nb, hi = 0.12 + 0.78 * (i + 1) / P.nb - P.bl; P.bc[i] = lo + P.bl / 2 + (hi - lo > 0 ? (hi - lo) * (LW_R() % 1000) / 1000.0 : 0); } } }
    (void)i;
#undef LW_R
    return P; }
static LwPlan LwMake(void) { return LwMakeLv(LwLevel(), g_w3hdTrack); }
static int LwOnTime(void) { const char *a = getenv("RR_TOD"), *b = getenv("RR_TOD_CLOCK"); return RuleOn(RULE_WEATHER) && !(a && *a) && !(b && *b); }
static int LwOnWx(void) { const char *a = getenv("RR_WEATHER"); return RuleOn(RULE_WEATHER) && !(a && *a); }
static double LwProgress(void)   /* how far into the course the camera is, 0 .. 1 */
{   int s = g_w3c.start > 0 ? g_w3c.start : 0, f = g_w3c.finish > s ? g_w3c.finish : g_w3c.n; double p;
    if (!g_w3On || f <= s) return 0; p = (double)(g_pfPiece - s) / (double)(f - s); return p < 0 ? 0 : p > 1 ? 1 : p; }
static double LwClock(void) { LwPlan P = LwMake(); double t = P.t0 + P.span * LwProgress(); return t - floor(t); }
/* the weather here: *a the run's, *b what it is turning into (a torrential stretch: 5) and how far (*t, 0 = all *a) */
/* a torrential spell lasts LW_SPELL + LW_FADE = 10 seconds from its first drop to its last however fast he rides (user 2026-12-26 "make it last for 10 seconds at a time"; it was 8 .. 11 % of the course): it starts where the plan's stretch
   does, comes on and eases off over LW_FADE seconds each, stands still in the pause.  g_lwAge: seconds since each began, -1 = not reached */
#define LW_SPELL 8.0
#define LW_FADE 2.0
#define LW_GAP 30.0   /* (at least so long between one's end and the next) */
static double g_lwAge[3] = { -1, -1, -1 };
static void LwTick(double dt)
{   LwPlan P = LwMake(); double p = LwProgress(); int k;
    for (k = 0; k < 3; k++) { double s = P.bc[k] - P.bl / 2;
        if (k >= P.nb || p < s) g_lwAge[k] = -1;
        else if (g_lwAge[k] >= 0) { double o = g_lwAge[k]; g_lwAge[k] += dt; if (o < LW_SPELL + LW_FADE && g_lwAge[k] >= LW_SPELL + LW_FADE) LOG("weather: torrential spell %d over at %.3f of the course", k + 1, p); }
        else if (k && g_lwAge[k - 1] >= 0 && g_lwAge[k - 1] < LW_SPELL + LW_FADE + LW_GAP) continue;   /* ("there has to be a delay between them": the last one not long enough over - it waits) */
        else if (p < s + 0.3) {   /* (room for the wait: at full speed 40 s are a quarter of a course) */
             g_lwAge[k] = 0; LOG("weather: torrential spell %d begins at %.3f of the course", k + 1, p); } } }
static void LwWxAt(int *a, int *b, float *t)
{   LwPlan P = LwMake(); int k; float u = 0;
    *a = *b = P.w[0];
    for (k = 0; k < P.nb && k < 3; k++) { double e = g_lwAge[k]; if (e < 0) continue;
        if (e > LW_SPELL) e = LW_SPELL + LW_FADE - e; e /= LW_FADE; if (e > 1) e = 1; if ((float)e > u) u = (float)e; }
    if (u > 0) { *b = 5; *t = u * u * (3 - 2 * u); } else *t = 0; }
static int LwWeatherNow(void) { int a, b; float t; LwWxAt(&a, &b, &t); return t < 0.5f ? a : b; }
/* the track page's level panel (src\ui\menu_screen.c rr_LevelModsDraw), its icons (user 2026-12-27 "make all the modifiers icons please, weather / time icons, less text"): o[0] the weather 0 clear 1 rain 2 snow 3 heavy rain 4 heavy snow 5 torrential, [1] torrential
   spells to come (0 / 1), [2] the part of the day 0..5 = dawn morning noon afternoon dusk night, [3] the day cycles (0 / 1); 0 = the rule is off */
__declspec(dllexport) int __stdcall RR_LevelWxIcons(int lv, int *o)
{   LwPlan P; const char *e = getenv("RR_LWLEVEL"); int h;
    if (!RuleOn(RULE_WEATHER) || !o) return 0;
    P = LwMakeLv(e && *e ? LwLevel() : lv & 0xff, lv >> 8); h = (int)(P.t0 * 24 * 60 + 0.5) % (24 * 60) / 60;
    o[0] = P.lv >= 2 ? P.w[0] : 0; o[1] = P.lv >= 3 && P.nb > 0 && P.w[0] != 5; o[3] = P.lv >= 4;
    o[2] = P.lv == 0 ? 2 : h < 4 ? 5 : h < 6 ? 0 : h < 11 ? 1 : h < 14 ? 2 : h < 17 ? 3 : h < 20 ? 4 : 5;   /* (level 1: plain daylight) */
    return 1; }
static int WxTod(void) { return LwOnTime() ? 0 : WxEnv("RR_TOD", g_vid.tod, 0, 4); }
/* the course's snow (user, 2026-11-26: "start snow at marker so then the snow gradually builds up to the max level" - the Course Editor's SNOW STARTS / FULL SNOW
   markers, RrxAssets.opt from the course file): 0 before the start, rising to 1 at the full-snow piece (the camera's piece); 0 = none on this course */
static float WxCourseSnow(void)
{   int s0 = g_w3a.opt[0] - 1, s1 = g_w3a.opt[1] - 1, k = g_pfPiece; float t; const char *e = getenv("RR_COURSESNOW");
    if (e && *e) { s0 = atoi(e); s1 = strchr(e, ',') ? atoi(strchr(e, ',') + 1) : s0; }   /* (test switch RR_COURSESNOW=<start>,<full>: the markers there) */
    if (!g_w3On || s0 < 0 || k < s0) return 0;
    if (s1 <= s0) return 1;
    t = (float)(k - s0) / (float)(s1 - s0); if (t > 1) t = 1;
    {   float u = (t - 0.82f) / 0.18f; if (u < 0) u = 0; if (u > 1) u = 1; return 0.35f * t + 0.65f * u * u * (3 - 2 * u); } }   /* (light - a third by 82 % of the way - then
                                                                     heavy fast: user, 2026-11-27 "it needs to ramp up dramatically after the level 4 finish line") */
/* how much taller the horizon's skyline stands (hdsky.inc HsWrap): on a course with snow, from the start to the full-snow piece the panorama stretched up from its foot to
   1.9 times - the mountains closing in, less and less sky (user, 2026-11-27 "the background should slowly show less and less sky over time"); 1 = as it is */
static float HsStretch(void)
{   int s1 = g_w3a.opt[1] - 1, k = g_pfPiece; float t; const char *e = getenv("RR_COURSESNOW");
    if (e && *e) s1 = strchr(e, ',') ? atoi(strchr(e, ',') + 1) : atoi(e);
    if (!g_w3On || s1 <= 0 || k <= 0) return 1;
    t = (float)k / (float)s1; if (t > 1) t = 1; return 1 + 0.9f * t * sqrtf(t); }
static int g_wxForce = -1;   /* (WxCompute's passes for the course's snow: the setting they are made with) */
static int WxWeatherSet(void) { return LwOnWx() ? LwWeatherNow() : WxEnv("RR_WEATHER", g_vid.weather, 0, 5); }   /* the setting: 0 clear, 1 rain, 2 snow, 3 heavy rain, 4 heavy snow, 5 torrential rain */
static int WxSnowBase(int r) { return r == 0 || (RuleOn(RULE_WEATHER) && (r == 1 || r == 3 || r == 5)); }   /* (the course's snow sets in over this weather: clear - and with the level rule rain, user 2026-12-20 "the rain is overridden by snow always") */
static int WxWeatherRaw(void) { int r = g_wxForce >= 0 ? g_wxForce : WxWeatherSet(); if (g_wxForce < 0 && WxSnowBase(r)) { float s = WxCourseSnow(); if (s > 0.02f) r = s > 0.75f ? 4 : 2; } return r; }   /* (a clear day on a course's snow: snowing) */
static int WxWeather(void) { int r = WxWeatherRaw(); return r == 3 || r == 5 ? 1 : r == 4 ? 2 : r; }   /* its kind: 0 clear, 1 rain, 2 snow */
static int WxHeavy(void) { return WxWeatherRaw() >= 3; }
static float WxSnowShare(void) { int r = WxWeatherSet(); return g_wxForce < 0 && WxSnowBase(r) ? (r == 0 || WxCourseSnow() > 0.02f ? WxCourseSnow() : 1.0f) : 1.0f; }   /* (how much of the snow there is: the course's snow, else all of it) */
static int WxTorrent(void) { return WxWeatherRaw() == 5; }   /* torrential rain (also heavy) */
/* the Fog setting: 0 auto (with the weather), 1 off, 2 light, 3 heavy, 4 haze, 5 medium, 6 pea soup, 7 ground mist (the stored numbers; the pause
   steps through them in WX_FOGORD order, thinnest to thickest) */
#define WX_NFOG 8
static const int g_wxFogOrd[WX_NFOG] = { 0, 1, 4, 2, 5, 3, 6, 7 };
static const char *const g_wxFogName[WX_NFOG] = { "Auto", "Off", "Light", "Heavy", "Haze", "Medium", "Pea soup", "Ground mist" };
static const struct { float start, end, max, sky; } g_wxFogSet[WX_NFOG] = {   /* start / full (segments), strength, how much the sky hazes over */
    { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 4, 60, 0.65f, 0.55f }, { 1, 16, 0.97f, 0.95f }, { 14, 140, 0.45f, 0.3f }, { 2, 32, 0.84f, 0.75f }, { 0.3f, 6, 1.0f, 1.0f }, { 1, 22, 0.95f, 0.25f } };
static int WxFog(void) { return WxEnv("RR_FOG", g_vid.fog, 0, WX_NFOG - 1); }
static double WxT(void)   /* time of day now */
{   static const double fixed[5] = { 0, 0.262, 0.5, 0.738, 0.0 }; const char *e = getenv("RR_TOD_CLOCK"); int tod = WxTod();
    if (e && *e) return atof(e) - floor(atof(e));
    if (LwOnTime()) return LwClock();
    return tod ? fixed[tod] : g_wxClock; }
static float WxS(float a, float b, float x) { float t = (x - a) / (b - a); if (t < 0) t = 0; if (t > 1) t = 1; return t * t * (3 - 2 * t); }
static float WxL(float a, float b, float t) { return a + (b - a) * t; }
static void WxL3(float *o, const float *a, const float *b, float t) { int i; for (i = 0; i < 3; i++) o[i] = WxL(a[i], b[i], t); }
static unsigned WxRnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float WxRf(unsigned *s) { return (WxRnd(s) & 0xffff) / 65535.0f; }

static void WxCompute1(float dt)
{   static const float nTop[3] = { 0.02f, 0.03f, 0.10f }, nHor[3] = { 0.08f, 0.10f, 0.20f }, tTop[3] = { 0.16f, 0.20f, 0.42f },
        dawnHor[3] = { 1.00f, 0.66f, 0.47f }, duskHor[3] = { 1.00f, 0.47f, 0.24f }, nTint[3] = { 0.22f, 0.26f, 0.42f }, twTint[3] = { 1.0f, 0.68f, 0.52f },
        one[3] = { 1, 1, 1 }, nCloud[3] = { 0.16f, 0.18f, 0.28f }, twCloud[3] = { 1.0f, 0.70f, 0.60f };
    WxState *w = &g_wx; float t = (float)WxT(), tw, k, L; int wx = WxWeather(), i;
    w->t = t; w->e = (float)-cos(2 * 3.14159265358979 * t);
    w->day = WxS(-0.2f, 0.3f, w->e); tw = (float)exp(-(w->e / 0.2f) * (w->e / 0.2f)); w->tw = tw;
    w->dark = 1 - WxS(-0.12f, 0.18f, w->e);
    WxL3(w->tint, nTint, one, w->day); for (i = 0; i < 3; i++) w->tint[i] *= WxL(1, twTint[i], tw * 0.75f);
    w->sat = WxL(0.55f, 1, w->day);
    k = WxS(-0.45f, -0.05f, w->e);   /* night -> twilight colours */
    WxL3(w->skyTop, nTop, tTop, k); WxL3(w->skyHor, nHor, t < 0.5f ? dawnHor : duskHor, k);
    w->skyA = 1 - w->day; w->stars = 1 - WxS(-0.35f, -0.05f, w->e);
    WxL3(w->cloud, nCloud, one, w->day); for (i = 0; i < 3; i++) w->cloud[i] *= WxL(1, twCloud[i], tw * 0.8f); w->cloudA = 1;
    memcpy(w->fog, w->skyHor, sizeof w->fog); w->fogStart = 25; w->fogEnd = 150; w->fogMax = 0.55f * (1 - w->day);
    w->snow = 0;
    if (wx == 0) { static const float warm[3] = { 1.0f, 0.95f, 0.84f }; for (i = 0; i < 3; i++) w->tint[i] *= WxL(1, warm[i], w->day); w->sat *= WxL(1, 1.08f, w->day); }   /* sunny: warmer, a little richer light */
    L = WxL(0.10f, 1, w->day);   /* overcast light */
    if (wx == 1) {   /* rain: low grey cloud, wet dull colours, grey fog */
        static const float rTop[3] = { 0.36f, 0.38f, 0.43f }, rHor[3] = { 0.55f, 0.57f, 0.60f }, rTint[3] = { 0.70f, 0.72f, 0.80f };
        for (i = 0; i < 3; i++) { w->skyTop[i] = WxL(w->skyTop[i], rTop[i] * L, 0.85f); w->skyHor[i] = WxL(w->skyHor[i], rHor[i] * L, 0.85f); w->tint[i] *= rTint[i]; w->cloud[i] = 0.55f * L + 0.10f; }
        w->skyA = WxL(w->skyA, 1, 0.9f); w->sat *= 0.7f; w->stars = 0; w->cloudA = 1;
        memcpy(w->fog, w->skyHor, sizeof w->fog); w->fogStart = 3; w->fogEnd = 70; w->fogMax = 0.82f;
        if (w->dark < 0.35f) w->dark = 0.35f;
        if (WxHeavy()) { for (i = 0; i < 3; i++) { w->skyTop[i] *= 0.72f; w->skyHor[i] *= 0.8f; w->tint[i] *= 0.85f; w->cloud[i] *= 0.75f; } memcpy(w->fog, w->skyHor, sizeof w->fog);   /* heavy rain: darker, closer fog */
                         w->fogStart = 1.5f; w->fogEnd = 38; w->fogMax = 0.9f; if (w->dark < 0.5f) w->dark = 0.5f; }
        g_wxBolt -= dt; g_wxFlashT += dt;
        if (getenv("RR_WX_BOLT") && g_wxFlashT > 2.0f) g_wxBolt = 0;   /* test switch RR_WX_BOLT=1: a strike every two seconds */
        if (g_wxBolt <= 0) { static unsigned s = 77; g_wxFlashT = 0; g_wxBoltN++; g_wxBolt = WxHeavy() ? 8 + 8 * WxRf(&s) : 10 + 14 * WxRf(&s); g_wxThunderIn = 0.4f + 2.2f * WxRf(&s); g_wxThunderAmp = 0.5f + 0.5f * WxRf(&s); }
        if (g_wxThunderIn > 0 && (g_wxThunderIn -= dt) <= 0) WxSound(-1, g_wxThunderAmp);   /* the thunder follows the flash (sound is slower than light) */
        {   float f = g_wxFlashT; f = f < 0.3f ? f / 0.3f : f < 1.4f ? 1 - (f - 0.3f) / 1.1f : 0; w->flash = WX_FLASH * f * f * (3 - 2 * f); } }   /* one soft swell, no
                                                  flicker (user 2026-12-23 "tone down the flash of the lightning please i dont want to induce epilepsy"; it was full white, dark, white again within 0.2 s) */
    else w->flash = 0;
    if (wx == 2) {   /* snow: pale overcast, white fog, cold colours, snow cover */
        static const float sTop[3] = { 0.66f, 0.69f, 0.74f }, sHor[3] = { 0.82f, 0.84f, 0.88f }, sTint[3] = { 0.90f, 0.93f, 1.0f };
        for (i = 0; i < 3; i++) { w->skyTop[i] = WxL(w->skyTop[i], sTop[i] * L, 0.85f); w->skyHor[i] = WxL(w->skyHor[i], sHor[i] * L, 0.85f); w->tint[i] *= sTint[i]; w->cloud[i] = 0.85f * L + 0.05f; }
        w->skyA = WxL(w->skyA, 1, 0.88f); w->sat *= 0.75f; w->stars = 0; w->cloudA = 1;
        memcpy(w->fog, w->skyHor, sizeof w->fog); w->fogStart = 2; w->fogEnd = 45; w->fogMax = 0.86f; w->snow = 0.88f;
        if (w->dark < 0.3f) w->dark = 0.3f;
        if (WxHeavy()) { for (i = 0; i < 3; i++) { w->skyTop[i] *= 0.88f; w->tint[i] *= 0.9f; } w->fogStart = 0.6f; w->fogEnd = 12; w->fogMax = 0.97f; w->snow = 1.0f; for (i = 0; i < 3; i++) w->fog[i] = WxL(w->fog[i], 0.92f * L, 0.5f); if (w->dark < 0.4f) w->dark = 0.4f; } }   /* heavy snow: a white-out */
    {   static const float haze[3] = { 0.70f, 0.78f, 0.90f };   /* the colour low in the sky: day haze / the sky's own (dusk, night, overcast) */
        if (wx) memcpy(w->hor, w->skyHor, sizeof w->hor); else WxL3(w->hor, w->skyHor, haze, w->day);
        if (!wx) memcpy(w->fog, w->hor, sizeof w->fog);
        w->glint = wx ? 0 : w->day; w->rain = wx == 1 ? 1.0f : 0.0f; }
    {   /* a red sky (user 2026-12-24, with a picture of violet and coral clouds: "for dawn the sky should be like that cool red colour etc for all courses and it should really
           impact the entire view", "do the same for sunrise please too"): from the first light (about 4.30) through sunrise to about 8, and at sunset the same, more orange.  The
           clouds are a picture of their own (WxRedSky); here the world's light, the haze and what water reflects.  Overcast: only a little of the light.  RR_OLDDAWN=1: as before */
        static const float rT[2][3] = { { 1.06f, 0.70f, 0.76f }, { 1.08f, 0.68f, 0.52f } }, rF[2][3] = { { 0.93f, 0.57f, 0.56f }, { 0.98f, 0.52f, 0.33f } }, rTop[2][3] = { { 0.40f, 0.33f, 0.62f }, { 0.36f, 0.25f, 0.50f } };
        static int old = -1; float m = WxS(0.170f, 0.215f, t) * (1 - WxS(0.285f, 0.335f, t)), v = WxS(0.665f, 0.715f, t) * (1 - WxS(0.785f, 0.830f, t)), r = m > v ? m : v, lum = 0.50f + 0.50f * WxS(-0.42f, 0.05f, w->e), a; int q = v > m;
        if (old < 0) old = getenv("RR_OLDDAWN") != NULL; if (old) r = 0;
        w->redPm = (float)q; w->red = wx ? 0 : r; a = wx ? 0.30f * r : 0.92f * r;
        if (r > 0) { for (i = 0; i < 3; i++) w->tint[i] = wx ? w->tint[i] * WxL(1, rT[q][i], a) : WxL(w->tint[i], rT[q][i] * lum, a);
            if (!wx) { w->sat = WxL(w->sat, 1.12f, r); w->stars *= 1 - r; w->skyA = WxL(w->skyA, 1, r); if (w->fogMax < 0.62f * r) w->fogMax = 0.62f * r; w->fogStart = WxL(w->fogStart, 8, r); w->fogEnd = WxL(w->fogEnd, 135, r);
                for (i = 0; i < 3; i++) { float fc = rF[q][i] * (0.35f + 0.65f * lum); w->fog[i] = WxL(w->fog[i], fc, r); w->hor[i] = WxL(w->hor[i], fc, r); w->skyHor[i] = WxL(w->skyHor[i], fc, r); w->skyTop[i] = WxL(w->skyTop[i], rTop[q][i] * lum, r);
                    w->cloud[i] = WxL(w->cloud[i], rT[q][i] * lum, r); }
                w->cloudA = 1 - 0.85f * r; } } }
    w->mist = 0;
    if (WxFog() == 1) w->fogMax = 0;   /* the pause's Fog setting */
    else if (WxFog() >= 2) {   /* a fog setting: its distances, and the sky hazes over towards the fog's colour too */
        float k2 = g_wxFogSet[WxFog()].sky;
        w->fogStart = g_wxFogSet[WxFog()].start; w->fogEnd = g_wxFogSet[WxFog()].end; if (w->fogMax < g_wxFogSet[WxFog()].max) w->fogMax = g_wxFogSet[WxFog()].max;
        if (WxFog() == 7) {   /* ground mist: pale, lying low (render3d.h: thick on the road, thin above the riders' heads; the valleys fill with it) */
            static const float pale[3] = { 0.80f, 0.83f, 0.88f }; float L2 = WxL(0.12f, 1, w->day); w->mist = 1;
            for (i = 0; i < 3; i++) w->fog[i] = WxL(w->fog[i], pale[i] * L2, 0.6f); }
        for (i = 0; i < 3; i++) { w->skyTop[i] = WxL(w->skyTop[i], w->fog[i], k2); w->skyHor[i] = WxL(w->skyHor[i], w->fog[i], k2); }
        if (w->skyA < k2) w->skyA = k2; w->stars *= 1 - k2; w->cloudA = 1 - k2 * 0.8f; w->red *= 1 - k2; }
    if (WxTorrent()) {   /* torrential rain: pea-soup fog whatever the Fog setting, and everything 20 % darker */
        float k2 = g_wxFogSet[6].sky; w->fogStart = g_wxFogSet[6].start * 1.1f; w->fogEnd = g_wxFogSet[6].end * 1.1f; w->fogMax = g_wxFogSet[6].max; w->mist = 0;   /* (seen 10 % further than the pea-soup setting: user 2026-12-24) */
        for (i = 0; i < 3; i++) { w->skyTop[i] = WxL(w->skyTop[i], w->fog[i], k2); w->skyHor[i] = WxL(w->skyHor[i], w->fog[i], k2); }
        if (w->skyA < k2) w->skyA = k2; w->stars = 0; w->cloudA = 1 - k2 * 0.8f;
        for (i = 0; i < 3; i++) { w->tint[i] *= 0.8f; w->skyTop[i] *= 0.8f; w->skyHor[i] *= 0.8f; w->fog[i] *= 0.8f; w->cloud[i] *= 0.8f; w->hor[i] *= 0.8f; }
        if (w->dark < 0.6f) w->dark = 0.6f; }
    if (WpTorch()) {   /* the Miner's Lamp charm (Big Game, race\arsenal.c): the fog pushed back, the night a little less black */
        float nk = 1 - w->day;
        w->fogStart *= 1.6f; w->fogEnd *= 1.6f; w->fogMax *= 0.85f;
        for (i = 0; i < 3; i++) w->tint[i] *= 1 + 0.35f * nk; }
    if (g_c3GroundTrack == 1 && WxFog() != 1 && !getenv("RR_OLDSMOG")) {   /* the City's industrial stretch (course3d.h C3_CITYIND0 .. 1): the chimneys' smoke hangs over it, brownish grey - the far end of the street and the sky dimmed a bit (user 2026-12-28 "make the smoke dim the visibility abit while in the factory area") */
        float s = WxS(1990, 2090, (float)g_pfPiece) * (1 - WxS(2780, 2870, (float)g_pfPiece)), L3 = WxL(0.10f, 1, w->day); static const float smog[3] = { 0.60f, 0.555f, 0.49f };
        if (s > 0) { float was = w->fogMax; for (i = 0; i < 3; i++) { w->fog[i] = WxL(w->fog[i], smog[i] * L3, s * (was > 0.6f ? 0.4f : 0.9f)); w->skyHor[i] = WxL(w->skyHor[i], smog[i] * L3, 0.8f * s); w->skyTop[i] = WxL(w->skyTop[i], (smog[i] * 0.75f + 0.12f) * L3, 0.6f * s); w->tint[i] *= 1 - 0.07f * s; }
            if (was < 0.72f) { w->fogStart = WxL(w->fogStart, 2.5f, s); w->fogEnd = WxL(w->fogEnd, 62, s); w->fogMax = WxL(was, 0.72f, s); }
            if (w->skyA < 0.62f * s) w->skyA = 0.62f * s; w->sat *= 1 - 0.14f * s; w->stars *= 1 - 0.8f * s; w->cloudA *= 1 - 0.45f * s; } }
    if (w->flash > 0) for (i = 0; i < 3; i++) { float b = w->flash * (WxTorrent() ? 0.35f : 1.0f);   /* (in the torrent's fog a flash only lights it up a little) */
        w->tint[i] += b * 0.9f; w->skyTop[i] = WxL(w->skyTop[i], 0.80f, b * 0.8f); w->skyHor[i] = WxL(w->skyHor[i], 0.90f, b * 0.8f); w->fog[i] = WxL(w->fog[i], 0.85f, b * 0.6f); }
}
/* nobody on the Pacific Highway's and the Peninsula's beaches in the dark, the rain or the snow (user 2026-12-26): 1 = out of there.  Only the course's place, the hour and the weather set
   decide it (the solid things and the pedestrians ask too).  g_bchD: how far from the eye people still are - as the weather turns the beach empties from far off to near, over a few seconds */
static float g_bchD = -1;
#define BCH_FAR 48000.0f
static int WxBeachOut(void)
{   if (g_c3GroundTrack != 3 && g_c3GroundTrack != 5) return 0;
    return WxWeather() != 0 || 1 - WxS(-0.12f, 0.18f, (float)-cos(2 * 3.14159265358979 * WxT())) > 0.5f; }
static void WxBeachTick(double dt)
{   int out = WxBeachOut(); static int was = -1;
    if (g_bchD < 0 || LwProgress() <= 0 || g_vwHold) g_bchD = out ? 0 : BCH_FAR;   /* (a race's start, the viewer: at once) */
    else { g_bchD += (float)(out ? -9000 * dt : 9000 * dt); if (g_bchD < 0) g_bchD = 0; if (g_bchD > BCH_FAR) g_bchD = BCH_FAR; }
    if (out != was) { was = out; if (g_c3GroundTrack == 3 || g_c3GroundTrack == 5) LOG("weather: the beaches %s at piece %d", out ? "empty" : "busy", g_pfPiece); } }
/* the light on the dashboard (hdhud.inc; user, 2026-12-20: "make the hud be effected by the ingame lighting ... at night the speedometer is lit up so its visible and so is the
   text"): mul = the colour the dash is drawn in (the world's tint, never darker than a dim floor, darker still in a tunnel), night 0..1 = how dark it is (the gauges' own
   light and the lettering take over as it grows) */
static void HhLight(float *mul, float *night)
{   const WxState *w = &g_wx; float lum, n, sh = g_wxShelter; int i;
    mul[0] = mul[1] = mul[2] = 1; *night = 0; if (!g_w3On || getenv("RR_HUDLIGHT0")) return;
    for (i = 0; i < 3; i++) mul[i] = w->tint[i] > 1 ? 1 : w->tint[i];
    lum = 0.30f * mul[0] + 0.59f * mul[1] + 0.11f * mul[2];
    n = (0.78f - lum) / 0.48f; n = n < 0 ? 0 : n > 1 ? 1 : n; if (sh > n) n = sh; *night = n;
    for (i = 0; i < 3; i++) { mul[i] *= 1 - 0.55f * sh; mul[i] = 0.17f + 0.83f * mul[i]; if (mul[i] > 1) mul[i] = 1; } }
/* the weather's colours, fog, cover - on a course's snow (WxCourseSnow) between a clear day's and the snow's: up to 0.6 clear -> snow, then snow -> heavy snow */
static void WxCompute(float dt)
{   int base = WxWeatherSet(); float c = (g_wxForce < 0 && WxSnowBase(base)) ? WxCourseSnow() : 0, *o, *a2, *b2, t; WxState A, B; int i, n = (int)(sizeof(WxState) / sizeof(float));
    if (c <= 0.001f && LwOnWx()) {   /* (weather by level: between the course's stretches - LwWxAt) */
        int wa, wb; float u; LwWxAt(&wa, &wb, &u);
        if (u > 0.001f && u < 0.999f) { g_wxForce = wa; WxCompute1(dt); A = g_wx; g_wxForce = wb; WxCompute1(0); B = g_wx; g_wxForce = -1;
            o = (float *)&g_wx; a2 = (float *)&A; b2 = (float *)&B; for (i = 0; i < n; i++) o[i] = a2[i] + (b2[i] - a2[i]) * u; return; } }
    if (c <= 0.001f) { WxCompute1(dt); return; }
    g_wxForce = c < 0.6f ? (base == 0 || base == 2 || base == 4 ? 0 : base) : 2; WxCompute1(dt); A = g_wx;
    g_wxForce = c < 0.6f ? 2 : 4; WxCompute1(0); B = g_wx; g_wxForce = -1;
    t = c < 0.6f ? c / 0.6f : (c - 0.6f) / 0.4f; t = t * t * (3 - 2 * t);
    o = (float *)&g_wx; a2 = (float *)&A; b2 = (float *)&B;
    for (i = 0; i < n; i++) o[i] = a2[i] + (b2[i] - a2[i]) * t; }
/* once per composed frame of a GPU race (GpuCompose) */
static void WxUpdate(void)
{   LARGE_INTEGER n, fq; double dt;
    FilmQpc(&n); QueryPerformanceFrequency(&fq);
    dt = g_wxLast.QuadPart ? (double)(n.QuadPart - g_wxLast.QuadPart) / fq.QuadPart : 0; g_wxLast = n;
    if (dt < 0 || dt > 0.25) dt = 0;
    if (!g_w3On) { WxSound(0, 0); return; }
    if (getenv("RR_TEST_PAUSE") && !g_wxPause && g_wxTime > atof(getenv("RR_TEST_PAUSE"))) { g_wxPause = 1; g_wxSel = 1; }   /* test switch RR_TEST_PAUSE=<s>: the pause panel shown (a picture of it) */
    WxSound(WxWeather(), (g_wxPause ? 0.25f : WxHeavy() ? 1.0f : 0.8f) * (1 - 0.7f * g_wxShelter) * WxSnowShare());   /* (quieter in the pause, louder when heavy) */
    if (!g_wxPause) LwTick(dt);
    WxBeachTick(dt);
    g_wxTime += dt;   /* (on in the pause too: the rain / snow, clouds, water and a setting changed there keep moving behind the panel - only the day stands still) */
    if (!WxTod() && !g_wxPause) g_wxClock = fmod(g_wxClock + dt / (g_vid.dayMin * 60.0), 1.0);
    WxCompute((float)dt);
    {   /* a tunnel (user note 2026-12-06, Pacific Highway 4919: "can you make this tunnel have very little light so the bike needs to turn its light on while riding through it"): under its
           roof the light falls to a fifth over ~0.4 s - the bikes' headlights full on (WxDark: world3d.inc W3Lights' cones) - and comes back as the camera leaves it */
        static float tun; int i; tun += ((g_w3InTunnel ? 1.0f : 0.0f) - tun) * (float)(dt * 2.5 > 1 ? 1 : dt * 2.5);
        if (getenv("RR_TUNNELDARK")) tun = (float)atof(getenv("RR_TUNNELDARK"));   /* (test switch RR_TUNNELDARK=<0..1>) */
        (void)i; if (tun > 0.001f && g_wx.dark < tun) g_wx.dark = tun; } }   /* (the dark itself: in the world's shader, between the tunnel's openings - world3d.inc W3TunnelPlanes) */
static float WxDark(void) { return g_w3On ? g_wx.dark : 0; }   /* how much the lights show (world3d.inc W3Lights) */
/* the riders' shadows (world3d.inc W3Shadows): the sun's bearing from the view's forward (radians, + = right) - where WxSky draws it on the panorama,
   which turns once round with the view every g_hsPeriod columns - and the shadow's length per unit of height (1 / tan elevation); returns how dark it
   is.  No sun (overcast, night): a faint short shadow straight away from the camera, under the bike */
/* True 3D: the sun stands still in the world - a fixed bearing (WX_SUNAZ, world x / z) that sweeps east to west through the day - so the shadows lie
   still on the road while the view turns; WxView (world3d.inc W3Draw) hands over the view's heading each frame and the sky draws the sun there too */
#define WX_SUNAZ 0.6f
static double g_wxHd; static int g_wxHdOn;
static void WxView(double hd) { g_wxHd = hd; g_wxHdOn = 1;
    { static int sl = -1; if (sl < 0) sl = getenv("RR_SKYLOG") != NULL;   /* (test switch RR_SKYLOG=1: the view's heading against the game's panorama column, each frame) */
      if (sl) LOG("skylog frame %lu vp %.3f hd %.5f skyX %d P %d half %d B %d", (unsigned long)g_frame, (double)g_w3cam.viewPos / 256.0, hd, g_hsX, g_hsPeriod, g_w3cam.half, g_w3camB); } }
static float WxWrapPi(float b) { b = (float)fmod(b + 3.14159265f, 6.2831853f); if (b < 0) b += 6.2831853f; return b - 3.14159265f; }
static float WxSunBear(float tt, int P)   /* the sun's bearing from the view's forward (radians, + = right) */
{   if (g_w3On && g_wxHdOn) return WxWrapPi(WX_SUNAZ + (tt - 0.5f) * 2.4f - (float)g_wxHd);
    return WxWrapPi((g_hsLeft + (0.22f + 0.56f * tt) * P + g_hsX - (float)g_w3cam.centreX) / P * 6.2831853f); }   /* (where the panorama has it) */
#define WX_SHMAXLEN 1.2f   /* the shadows' longest, per unit of height (low sun: was 5, then 2.5, then 2 - still too far stretched at sunset / dawn, user 2026-12-17: "reduce the shadow by 40%"; RR_OLDSHLEN=1: 2 as before) */
static float WxSunShadowRaw(float *bear, float *len);
static float WxSunShadow(float *bear, float *len)
{   static float mx; float op = WxSunShadowRaw(bear, len); if (!mx) mx = getenv("RR_OLDSHLEN") ? 2.0f : WX_SHMAXLEN; if (*len > mx) *len = mx; return op; }
static float WxSunShadowRaw(float *bear, float *len)   /* (the sun's real elevation as a shadow length, up to 5: WxSunDir lights the walls with it) */
{   const WxState *w = &g_wx; int P = g_hsPeriod; float up = WxS(-0.04f, 0.10f, w->e);
    *bear = 3.14159265f; *len = 0.35f;
    if (!g_w3On) return 0;
    if (WxWeather() == 0 && P > 0 && up > 0) {
        float tt = (w->t - 0.25f) / 0.5f, b, el; if (tt < 0) tt = 0; if (tt > 1) tt = 1;
        b = WxSunBear(tt, P);
        el = (float)asin(w->e > 0.08f ? (w->e > 1 ? 1 : w->e) * 0.92f : 0.074f); if (el < 0.12f) el = 0.12f;
        *bear = b; *len = (float)(cos(el) / sin(el)); if (*len > 5) *len = 5;
        return 0.5f * (0.55f * up * (1 - 0.6f * w->fogMax) + 0.12f * (1 - up)); }   /* (half: user) */
    return 0.5f * 0.30f * (0.4f + 0.6f * w->day) + 0.12f; }   /* (no sun: a soft contact shadow under the bike, also at night) */
/* the sun for the buildings' walls (WxWorld -> render3d.h sun): its direction in the world (from the view's forward / right, as WxSunShadow) and how
   strongly it shapes them (0: no sun - overcast, night) */
static float WxSunDir(const float *fwd, const float *right, float *dir)
{   const WxState *w = &g_wx; float bear, len, el, up = WxS(-0.04f, 0.10f, w->e), ch;
    dir[0] = 0; dir[1] = 1; dir[2] = 0;
    if (!g_w3On || WxWeather() != 0 || up <= 0 || g_hsPeriod <= 0) return 0;
    WxSunShadowRaw(&bear, &len); el = (float)atan(1.0 / (len > 0.01f ? len : 0.01f)); ch = cosf(el);
    dir[0] = (fwd[0] * cosf(bear) + right[0] * sinf(bear)) * ch; dir[2] = (fwd[2] * cosf(bear) + right[2] * sinf(bear)) * ch; dir[1] = sinf(el);
    return up * (1 - 0.7f * w->fogMax); }
static double WxSeconds(void) { return g_wxTime; }
/* anything to change in the picture (Day + Clear = nothing) */
static int WxOn(void) { const WxState *w = &g_wx; return g_w3On && (w->skyA > 0.002f || w->fogMax > 0.002f || w->sat < 0.999f || w->tint[0] < 0.999f || w->tint[1] < 0.999f || w->tint[2] < 0.999f || w->flash > 0 || w->snow > 0); }

/* the Peninsula's sea carried on to the horizon: the water fades out at the draw distance, and between there and the foot of the hills' picture the game's own flat ground
   colour showed - a straight-edged grey band over the bay, a "mist" with hard edges (spot check 2026-12-29, Peninsula 4098).  By the sea a strip of hazy sea colour is laid
   under the picture's foot, behind the world (eased in and out; towards the fog's colour in fog).  RR_OLDSEAGAP=1 as before */
static void WxSeaStrip(int fw, int fh)
{   static int old = -1; static float a; static const int ix[18] = { 0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4, 4, 5, 6, 5, 7, 6 }; const WxState *w = &g_wx; SDL_Vertex v[8]; SDL_Rect cr; int k, i, c, on; float y0, H, col[3][3], fm;
    if (old < 0) old = getenv("RR_OLDSEAGAP") != NULL;
    if (old || !g_w3On || g_c3GroundTrack != 3 || g_hsRows <= 0 || !g_hsTex) { a = 0; return; }
    k = (g_w3cam.viewPos - g_w3Piece0) >> 8; on = k >= 0 && k < g_w3c.n && (C3_SeaSideNear(&g_w3c, &g_w3a, k, 0) || C3_SeaSideNear(&g_w3c, &g_w3a, k, 1));
    a += on ? 0.04f : -0.04f; if (a > 1) a = 1; if (a <= 0) { a = 0; return; }
    fm = w->fogMax < 0 ? 0 : w->fogMax > 1 ? 1 : w->fogMax;
    for (c = 0; c < 3; c++) { static const float hz[3] = { 0.50f, 0.60f, 0.68f }, sea[3] = { 0.20f, 0.36f, 0.53f }; float t = w->tint[c] * w->sat + (w->tint[0] + w->tint[1] + w->tint[2]) / 3 * (1 - w->sat);
        col[0][c] = (hz[c] * t) * (1 - fm) + w->fog[c] * fm; col[1][c] = col[2][c] = (sea[c] * t) * (1 - fm) + w->fog[c] * fm; }
    y0 = (float)g_w3cam.horizonY; H = fh * 0.075f;   /* (the picture's own lower part is that flat colour: the strip lies over it from the horizon line down, its top edge soft) */
    { static int lg; if (!lg && getenv("RR_SEALOG")) { lg = 1; LOG("sea strip: y0 %.0f H %.0f clip %d %d %d %d frame %dx%d top %d rows %d yoff %d", y0, H, g_gpuClip[0], g_gpuClip[1], g_gpuClip[2], g_gpuClip[3], fw, fh, g_hsTop, g_hsRows, g_hsYoff); } }
    (void)fw;
    for (i = 0; i < 8; i++) { int q = i / 2, r = q < 2 ? 0 : q - 1; memset(&v[i], 0, sizeof v[i]); v[i].position.x = (i & 1) ? (float)g_gpuClip[2] : (float)g_gpuClip[0]; v[i].position.y = y0 + (q == 0 ? -fh * 0.012f : q == 1 ? 0 : q == 2 ? H * 0.4f : H);
        v[i].color.r = col[r][0]; v[i].color.g = col[r][1]; v[i].color.b = col[r][2]; v[i].color.a = (q == 0 || q == 3) ? 0 : a; }
    cr.x = g_gpuClip[0]; cr.y = g_gpuClip[1]; cr.w = g_gpuClip[2] - g_gpuClip[0]; cr.h = g_gpuClip[3] + 1 - g_gpuClip[1]; SDL_SetRenderClipRect(g_ren, &cr);
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); SDL_RenderGeometry(g_ren, NULL, v, 8, ix, 18); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE); SDL_SetRenderClipRect(g_ren, NULL); }

/* ---- the 3D world (W3Draw / W3Sprites) ---- */
static void WxWorld(R3Frame *f)
{   const WxState *w = &g_wx;
    if (!g_w3On) return;
    f->useTint = 1; f->tint[0] = w->tint[0]; f->tint[1] = w->tint[1]; f->tint[2] = w->tint[2]; f->tint[3] = w->sat;
    f->fogColour[0] = w->fog[0]; f->fogColour[1] = w->fog[1]; f->fogColour[2] = w->fog[2];
    f->fogColour[3] = 0;   /* (render3d.h fogc.w: ground mist's top, over the eye; 0 = the fog everywhere) */
    if (w->mist > 0) { f->fogColour[3] = (float)(520 - g_w3cam.camY); if (fabsf(f->fogColour[3]) < 1) f->fogColour[3] = 1; }
    f->fogStart = (float)(w->fogStart * W3_L); f->fogScale = (float)(1.0 / ((w->fogEnd - w->fogStart) * W3_L)); f->fogMax = w->fogMax;
    f->snow = w->snow; f->night = w->dark; f->beach = g_bchD >= BCH_FAR || g_bchD < 0 ? 0 : 1 + g_bchD;
    f->fadeStart = (float)(W3Far() * 0.62); f->fadeEnd = (float)(W3Far() * 0.97);   /* the far world fades into the sky: no pop-in at the draw distance */
    f->opt[0] = 1.0f;   /* the improved street textures: road, sidewalk, curb (render3d.h) - always on (user, 2026-11-14: no option) */
    f->opt[1] = g_vid.interior ? 1.0f : 0.0f;   /* True 3D detail > Window interiors: the rooms behind the City set's windows (render3d.h) */
    f->opt[3] = g_grMip;   /* the grass tufts' far alpha boost (render3d.h; the F10 panel) */
    f->opt[2] = (float)W3FxDist();   /* True 3D detail > Effects distance: how far the windows' rooms and depth, the walls' relief, rain on the road reach (as the grass) */
    f->puddles = w->rain * (WxTorrent() ? 2.0f : WxHeavy() ? 1.6f : 1.0f); f->time = (float)fmod(g_wxTime, 3600.0); f->water[0] = w->hor[0]; f->water[1] = w->hor[1]; f->water[2] = w->hor[2]; f->water[3] = w->glint;
    if (getenv("RR_W3WATERDBG")) { f->water[0] = 1; f->water[1] = f->water[2] = 0; } }   /* test switch: the water red */
/* the game's remaining 2D polygons of the race picture */
static void WxBatchMod(SDL_Texture *t, int on)
{   if (!t || !WxOn()) return;
    if (on) SDL_SetTextureColorModFloat(t, g_wx.tint[0] > 1 ? 1 : g_wx.tint[0], g_wx.tint[1] > 1 ? 1 : g_wx.tint[1], g_wx.tint[2] > 1 ? 1 : g_wx.tint[2]);
    else SDL_SetTextureColorModFloat(t, 1, 1, 1); }

/* ---- the sky (HsDraw, inside the panorama's clip cr) ---- */
static SDL_Texture *g_wxGlow;   /* soft round spot (sun / moon halo, snowflakes) */
static void WxGlowMake(void)
{   int x, y, S = 64; DWORD px[64 * 64];
    for (y = 0; y < S; y++) for (x = 0; x < S; x++) { float dx = (x + 0.5f) / S * 2 - 1, dy = (y + 0.5f) / S * 2 - 1, d = dx * dx + dy * dy, a = d < 1 ? (float)(0.55 * exp(-d * 9) + 0.45 * exp(-d * 2.5)) * (1 - d) : 0;
        px[y * S + x] = ((DWORD)(a * 255) << 24) | 0xFFFFFFu; }
    g_wxGlow = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, S, S);
    if (g_wxGlow) { SDL_UpdateTexture(g_wxGlow, NULL, px, S * 4); SDL_SetTextureBlendMode(g_wxGlow, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(g_wxGlow, SDL_SCALEMODE_LINEAR); } }
static int WxSkyOn(void) { return WxOn() || (g_w3On && WxWeather() == 0 && g_wx.e > -0.12f); }   /* (a clear day: the sun) */
static int WxCloudMul(void) { return (g_w3On && WxWeather()) ? 3 : 1; }   /* rain / snow: three times the clouds, the extra ones larger (hdsky.inc ClDraw) */
static void WxSpot(float x, float y, float r, float cr, float cg, float cb, float a, SDL_BlendMode m)
{   SDL_FRect d; if (!g_wxGlow) return; d.x = x - r; d.y = y - r; d.w = d.h = 2 * r;
    SDL_SetTextureBlendMode(g_wxGlow, m); SDL_SetTextureColorModFloat(g_wxGlow, cr, cg, cb); SDL_SetTextureAlphaModFloat(g_wxGlow, a); SDL_RenderTexture(g_ren, g_wxGlow, NULL, &d); }
/* panorama column u (0..P) -> every frame column it shows at inside the viewport (like ClDraw) */
#define WX_NSTAR 420
/* the sun / the moon: ONE copy (user, 2026-11-15: "when the sky wraps i see the moon / sun twice" - the panorama repeats every P, narrower than a wide
   view).  True 3D: where its bearing from the view's forward puts it (b, radians, + = right; nothing when it is behind), else the panorama column u's copy
   nearest the view's centre.  X = its frame column, or < -1e8 for none */
static float WxOnce(float u, int P, int threeD, float b)
{   float c = (g_gpuClip[0] + g_gpuClip[2]) * 0.5f, best = -1e9f; int k;
    if (threeD) { float F = (float)(W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1)); return fabsf(b) < 1.45f ? (float)g_w3cam.centreX + tanf(b) * F : -1e9f; }
    for (k = -1; k <= 2; k++) { float X = g_hsLeft + u + g_hsX + (float)k * P; if (fabsf(X - c) < fabsf(best - c)) best = X; }
    return best; }
#define WX_WRAP(u, ...) { int kk_; for (kk_ = -1; kk_ <= 2; kk_++) { float X = g_hsLeft + (u) + g_hsX + (float)kk_ * P; if (X < g_gpuClip[0] - 64 || X > g_gpuClip[2] + 64) continue; __VA_ARGS__ } }
/* the red sky's clouds (user 2026-12-24): banks of violet cloud lit coral and gold from under by a sun at the horizon, thinning into streaks low down over a strip of clear pale
   sky.  Worked out once a run (value noise, wraps round the panorama), [0] morning: violet and coral, [1] evening: plum and orange */
#define RED_W 1536
#define RED_H 384
static SDL_Texture *g_wxRed[2];
static float RedN(float x, float y, int per, unsigned seed)   /* value noise, x wrapping every per cells */
{   int xi = (int)floorf(x), yi = (int)floorf(y), k; float fx = x - xi, fy = y - yi, c[4]; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    for (k = 0; k < 4; k++) { int a = (xi + (k & 1)) % per; unsigned h; if (a < 0) a += per; h = (unsigned)a * 374761393u + (unsigned)(yi + (k >> 1)) * 668265263u + seed * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; c[k] = ((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
    return WxL(WxL(c[0], c[1], fx), WxL(c[2], c[3], fx), fy); }
static float RedF(float x, float y, int per, int oct, unsigned seed)
{   float a = 0.5f, o = 0, n = 0; while (oct--) { o += a * RedN(x, y, per, seed); n += a; a *= 0.52f; x *= 2; y *= 2; per *= 2; seed += 17; } return o / n; }
static void WxRedMake(void)
{   static const float gap[2][3][3] = { { { 0.42f, 0.40f, 0.72f }, { 0.58f, 0.60f, 0.88f }, { 0.74f, 0.84f, 0.92f } }, { { 0.32f, 0.30f, 0.58f }, { 0.60f, 0.50f, 0.70f }, { 0.98f, 0.82f, 0.62f } } },
        lit[2][3][3] = { { { 0.86f, 0.44f, 0.62f }, { 1.00f, 0.50f, 0.42f }, { 1.00f, 0.80f, 0.55f } }, { { 0.84f, 0.34f, 0.40f }, { 1.00f, 0.44f, 0.22f }, { 1.00f, 0.74f, 0.32f } } },
        shade[2][3] = { { 0.44f, 0.32f, 0.58f }, { 0.38f, 0.22f, 0.40f } };
    int x, y, q, i; DWORD *px[2]; px[0] = (DWORD *)malloc(RED_W * RED_H * 8); if (!px[0]) return; px[1] = px[0] + RED_W * RED_H;
    for (y = 0; y < RED_H; y++) { float v = (y + 0.5f) / RED_H, py = 5.6f / (1.34f - v), cov = WxL(0.35f, 0.54f, WxS(0.70f, 1.0f, v)), dy = 0.13f + 0.10f * v, pt = v / 0.80f > 1 ? 1 : v / 0.80f;   /* (py: the banks flatten towards the horizon) */
        for (x = 0; x < RED_W; x++) { float u = (float)x / RED_W * 8, X = u + (RedF(u, py, 8, 3, 5) - 0.5f) * 0.45f, Y = py * 1.15f + (RedF(u, py + 9, 8, 3, 71) - 0.5f) * 0.40f, det, f, g, d, l, c;
            det = RedF(X * 4, Y * 4, 32, 5, 131); f = RedF(X, Y * 0.8f, 8, 3, 41) * 0.62f + det * 0.38f; g = RedF(X, (Y + dy) * 0.8f, 8, 3, 41) * 0.62f + RedF(X * 4, (Y + dy * 0.5f) * 4, 32, 4, 131) * 0.38f;   /* (py grows downwards: g = the cloud just below) */
            d = WxS(cov, cov + 0.19f, f); l = 0.52f + (f - g) * 5.0f + (det - 0.5f) * 1.7f + 0.36f * WxS(0.15f, 0.62f, v) - 0.75f * WxS(0.52f, 0.74f, f) * (1 - 0.4f * v); l = WxS(-0.05f, 1.05f, l);
            for (q = 0; q < 2; q++) { DWORD o = 0xff000000u; for (i = 0; i < 3; i++) { float t = pt * 2, A, B; int k = t >= 1; t -= k;
                    A = WxL(gap[q][k][i], gap[q][k + 1][i], t); B = WxL(shade[q][i], WxL(lit[q][k][i], lit[q][k + 1][i], t), l); c = WxL(A, B, d * 0.94f); if (c > 1) c = 1; if (c < 0) c = 0; o |= (DWORD)(c * 255 + 0.5f) << (16 - 8 * i); }
                px[q][y * RED_W + x] = o; } } }
    for (q = 0; q < 2; q++) { g_wxRed[q] = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, RED_W, RED_H);
        if (g_wxRed[q]) { SDL_UpdateTexture(g_wxRed[q], NULL, px[q], RED_W * 4); SDL_SetTextureBlendMode(g_wxRed[q], SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(g_wxRed[q], SDL_SCALEMODE_LINEAR); } }
    free(px[0]); }
static void WxRedSky(int P, int R)   /* over the graded sky, turning with the panorama; its foot at the horizon */
{   const WxState *w = &g_wx; SDL_Texture *t = g_wxRed[w->redPm > 0.5f]; float lum = 0.55f + 0.45f * WxS(-0.42f, -0.06f, w->e), top = (float)g_gpuClip[1], bot = g_hsTop + R * 0.88f; int k; SDL_FRect d;
    if (!t || w->red < 0.004f || P <= 0) return; if (top > g_hsTop) top = (float)g_hsTop;
    SDL_SetTextureColorModFloat(t, lum, lum, lum); SDL_SetTextureAlphaModFloat(t, w->red);
    for (k = -2; k <= 3; k++) { d.x = (float)(g_hsLeft + g_hsX + k * P); d.y = top; d.w = (float)P; d.h = bot - top; if (d.x > g_gpuClip[2] || d.x + d.w < g_gpuClip[0]) continue; SDL_RenderTexture(g_ren, t, NULL, &d); } }
static void WxSky(int P, int R, int y0, int y1, int fore, const SDL_Rect *cr)
{   const WxState *w = &g_wx; SDL_Rect vr; SDL_FRect fr; SDL_Vertex v[6]; static const int ix[12] = { 0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4 };
    float ym = y0 + (y1 - y0) * 0.6f, aBot = w->skyA * (fore ? 1.0f : 0.3f), aMid = w->skyA * (fore ? 1.0f : 0.85f), hr = g_hsTop + R * 0.80f; int i;
    if (!g_wxGlow) WxGlowMake();
    if (!g_wxRed[0]) WxRedMake();
    vr.x = g_gpuClip[0]; vr.y = g_gpuClip[1]; vr.w = g_gpuClip[2] - g_gpuClip[0]; vr.h = g_gpuClip[3] - g_gpuClip[1] + 1;   /* the whole background darkened / coloured */
    SDL_SetRenderClipRect(g_ren, &vr); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_MOD);
    SDL_SetRenderDrawColorFloat(g_ren, w->tint[0] > 1 ? 1 : w->tint[0], w->tint[1] > 1 ? 1 : w->tint[1], w->tint[2] > 1 ? 1 : w->tint[2], 1);
    fr.x = (float)vr.x; fr.y = (float)vr.y; fr.w = (float)vr.w; fr.h = (float)vr.h; SDL_RenderFillRect(g_ren, &fr);
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND); SDL_SetRenderClipRect(g_ren, &vr);   /* (geometry without a texture uses the draw blend mode) */
    if (w->skyA > 0.002f) {   /* the graded sky: top colour -> horizon colour (without the HD skyline picture it thins out low down, where the hills are) */
        float xs[2] = { (float)g_gpuClip[0], (float)g_gpuClip[2] }, ys[3] = { (float)g_gpuClip[1], ym, (float)y1 }, as[3] = { w->skyA, aMid, aBot };   /* (from the view's top: above the panorama too) */
        for (i = 0; i < 6; i++) { int r = i / 2; float t = (float)r / 2; v[i].position.x = xs[i & 1]; v[i].position.y = ys[r];
            v[i].color.r = WxL(w->skyTop[0], w->skyHor[0], t * 1.6f > 1 ? 1 : t * 1.6f); v[i].color.g = WxL(w->skyTop[1], w->skyHor[1], t * 1.6f > 1 ? 1 : t * 1.6f); v[i].color.b = WxL(w->skyTop[2], w->skyHor[2], t * 1.6f > 1 ? 1 : t * 1.6f);
            v[i].color.a = as[r]; v[i].tex_coord.x = v[i].tex_coord.y = 0; }
        SDL_RenderGeometry(g_ren, NULL, v, 6, ix, 12); }
    WxRedSky(P, R);
    if (w->stars > 0.01f) {   /* fixed stars on the panorama (they turn with it), twinkling */
        static SDL_Vertex sv[WX_NSTAR * 4]; static int si[WX_NSTAR * 6]; int n = 0; unsigned s = 4242; float hmax = (fore ? 0.75f : 0.45f) * R;
        for (i = 0; i < WX_NSTAR; i++) { float u = WxRf(&s) * P, vv = WxRf(&s) * hmax, b = 0.45f + 0.55f * WxRf(&s), tw = 0.7f + 0.3f * (float)sin(g_wxTime * (1.5 + 3 * WxRf(&s)) + i), sz = b > 0.93f ? 1.6f : (b > 0.7f ? 1.1f : 0.8f), a = w->stars * b * tw;
            WX_WRAP(u, { if (n < WX_NSTAR) { int q; for (q = 0; q < 4; q++) { SDL_Vertex *o = &sv[n * 4 + q]; o->position.x = X + ((q & 1) ? sz : 0); o->position.y = g_hsTop + vv + ((q & 2) ? sz : 0);
                o->color.r = 0.9f; o->color.g = 0.93f; o->color.b = 1; o->color.a = a; o->tex_coord.x = o->tex_coord.y = 0; }
                si[n * 6] = n * 4; si[n * 6 + 1] = n * 4 + 1; si[n * 6 + 2] = n * 4 + 2; si[n * 6 + 3] = n * 4 + 1; si[n * 6 + 4] = n * 4 + 3; si[n * 6 + 5] = n * 4 + 2; n++; } }) }
        if (n) SDL_RenderGeometry(g_ren, NULL, sv, n * 4, si, n * 6); }
    if (WxWeather() == 0) {
        if (w->e > -0.12f) {   /* the sun: rises in the east, crosses the sky, sets in the west - low and orange at dawn / dusk, high and pale at noon (behind the skyline: drawn before it) */
            float tt = (w->t - 0.25f) / 0.5f, u, y, low = 1 - WxS(0.0f, 0.4f, w->e), vis = WxS(-0.12f, -0.02f, w->e), el = (w->e + 0.04f) * 1.6f, gr, gl;
            if (tt < 0) tt = 0; if (tt > 1) tt = 1; if (el > 1) el = 1;
            u = (0.22f + 0.56f * tt) * P; y = hr - el * R * 0.74f;
            if (g_w3On && g_wxHdOn) { u = (float)g_w3cam.centreX + WxSunBear(tt, P) / 6.2831853f * P - g_hsLeft - g_hsX; u = (float)fmod(u, (float)P); if (u < 0) u += P; }   /* (True 3D: where the shadows say it is) */ gr = R * WxL(0.70f, 0.55f, low); gl = WxL(0.30f, 0.55f, low);
            { float X = WxOnce(u, P, g_w3On && g_wxHdOn, WxSunBear(tt, P)); if (X > -1e8f) { static float ClCover(float X, float Y); float cv, dk; if (getenv("RR_SUNCLOUDPIN")) { g_clPinX = X; g_clPinY = y; } cv = getenv("RR_OLDSUNCLOUD") ? 0 : getenv("RR_SUNCLOUDTEST") ? 1 : ClCover(X, y); dk = 1 - 0.8f * cv;   /* (behind a moving cloud: the disc mostly
                             gone - through the cloud's thin picture it stayed a hard white disc, on an HDR display far brighter than the cloud, "in front" of it: user 2026-12-31; a wider soft glow lights the cloud instead) */
                         WxSpot(X, y, gr, 1.0f, WxL(0.95f, 0.55f, low), WxL(0.78f, 0.30f, low), gl * vis, SDL_BLENDMODE_ADD);
                         if (cv > 0.01f) WxSpot(X, y, R * 0.22f, 1.0f, WxL(0.97f, 0.7f, low), WxL(0.88f, 0.45f, low), 0.35f * cv * vis, SDL_BLENDMODE_ADD);
                         WxSpot(X, y, R * WxL(0.06f, 0.075f, low), 1.0f, WxL(1.0f, 0.75f, low), WxL(0.92f, 0.5f, low), 1.0f * vis * dk, SDL_BLENDMODE_BLEND);
                         WxSpot(X, y, R * WxL(0.06f, 0.075f, low), 1.0f, 1.0f, 0.9f, 0.9f * vis * dk, SDL_BLENDMODE_ADD); } } }
        if (w->stars > 0.2f) {   /* the moon */
            float u = 0.55f * P, y = g_hsTop + R * 0.22f, a = WxS(0.2f, 0.6f, w->stars);
            float X = WxOnce(u, P, g_w3On && g_wxHdOn, WxWrapPi(WX_SUNAZ + 3.14159265f - (float)g_wxHd));   /* (True 3D: across the sky from the noon sun) */
            if (X > -1e8f) { WxSpot(X, y, R * 0.42f, 0.55f, 0.62f, 0.85f, 0.4f * a, SDL_BLENDMODE_ADD); WxSpot(X, y, R * 0.075f, 0.95f, 0.96f, 1.0f, a, SDL_BLENDMODE_BLEND); WxSpot(X, y, R * 0.065f, 1, 1, 1, 0.85f * a, SDL_BLENDMODE_ADD); } } }
    if (g_wxGlow) { SDL_SetTextureBlendMode(g_wxGlow, SDL_BLENDMODE_BLEND); SDL_SetTextureColorModFloat(g_wxGlow, 1, 1, 1); SDL_SetTextureAlphaModFloat(g_wxGlow, 1); }
    SDL_SetRenderClipRect(g_ren, cr); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE); }
/* the moving clouds / the HD skyline drawn again over them: in the light of the hour (on = 0: back to normal) */
static void WxCloudMod(int on)
{   int i; const WxState *w = &g_wx; int act = on && WxOn();
    for (i = 0; i < CL_NTEX; i++) if (g_clTex[i]) { SDL_SetTextureColorModFloat(g_clTex[i], act ? (w->cloud[0] > 1 ? 1 : w->cloud[0]) : 1, act ? (w->cloud[1] > 1 ? 1 : w->cloud[1]) : 1, act ? (w->cloud[2] > 1 ? 1 : w->cloud[2]) : 1); SDL_SetTextureAlphaModFloat(g_clTex[i], act ? w->cloudA : 1); } }
static void WxForeMod(SDL_Texture *t, int on)
{   const WxState *w = &g_wx; int act = on && WxOn();
    float k = !act ? 0 : WxTorrent() ? g_wxFogSet[6].sky : WxFog() >= 2 ? g_wxFogSet[WxFog()].sky : 0;   /* (a thick fog hides the skyline too) */
    if (t) { SDL_SetTextureColorModFloat(t, act ? (w->tint[0] > 1 ? 1 : w->tint[0]) : 1, act ? (w->tint[1] > 1 ? 1 : w->tint[1]) : 1, act ? (w->tint[2] > 1 ? 1 : w->tint[2]) : 1); SDL_SetTextureAlphaModFloat(t, 1 - 0.95f * k * k); } }
/* over the tinted skyline (hdsky.inc HsDraw, True 3D): haze = 0 its grey copy, as much as the world's colours are washed out (1 - saturation, in the
   light's colour), haze = 1 its white silhouette in the fog / haze colour, as far as the distant world fades into it (a little on a clear day, most of
   the way in rain, snow, fog).  Returns 0 when there is nothing to draw */
static int WxForeLayer(SDL_Texture *t, int haze)
{   const WxState *w = &g_wx; float k, vis, a; int i; float c[3];
    if (!t || !WxOn()) return 0;
    k = WxTorrent() ? g_wxFogSet[6].sky : WxFog() >= 2 ? g_wxFogSet[WxFog()].sky : 0; vis = 1 - 0.95f * k * k;   /* (as WxForeMod) */
    if (!haze) { a = 1 - w->sat; for (i = 0; i < 3; i++) c[i] = w->tint[i] > 1 ? 1 : w->tint[i]; }
    else { a = 0.18f + 0.75f * w->fogMax; if (a > 0.92f) a = 0.92f; for (i = 0; i < 3; i++) c[i] = w->fog[i] > 1 ? 1 : w->fog[i] < 0 ? 0 : w->fog[i]; }
    a *= vis; if (a < 0.01f) return 0;
    SDL_SetTextureColorModFloat(t, c[0], c[1], c[2]); SDL_SetTextureAlphaModFloat(t, a); return 1; }
/* the skyline's night layers (hdsky.inc g_hsNight, added): beacon = 0 the lit windows, coming on as it gets dark; 1 the roof lights, blinking.  Both
   dimmed by the haze / fog as the skyline itself.  Returns 0 when there is nothing to draw */
static int WxNightLayer(SDL_Texture *t, int beacon)
{   const WxState *w = &g_wx; float k, a, d = WxDark();
    if (!t || !g_w3On) return 0;
    k = WxTorrent() ? g_wxFogSet[6].sky : WxFog() >= 2 ? g_wxFogSet[WxFog()].sky : 0;
    a = WxS(beacon ? 0.2f : 0.3f, beacon ? 0.55f : 0.75f, d) * (1 - 0.95f * k * k) * (1 - 0.6f * w->fogMax);
    if (beacon) a *= fmod(WxSeconds(), 1.5) < 0.9 ? 1.0f : 0.1f;
    if (a < 0.01f) return 0;
    SDL_SetTextureColorModFloat(t, 1, 1, 1); SDL_SetTextureAlphaModFloat(t, a > 1 ? 1 : a); return 1; }

/* ---- a sunny day (clear weather, sun up): the sun's glare.  Drawing only ---- */
static float WxSunUp(float *el)   /* how strongly the sun shines (0: none - weather, night) and its elevation (radians) */
{   const WxState *w = &g_wx; float bear, len, up = WxS(-0.04f, 0.10f, w->e);
    *el = 0; if (!g_w3On || WxWeather() != 0 || up <= 0 || g_hsPeriod <= 0) return 0;
    WxSunShadowRaw(&bear, &len); *el = (float)atan(1.0 / (len > 0.01f ? len : 0.01f));
    return up * (1 - w->fogMax); }
/* is the sun behind a building?  The ray from the eye towards it against the buildings' boxes (course3d.h C3_Building footprints, height) */
static int WxSunBlocked(const float *eye, const float *dir)
{   int i, e; float dl = sqrtf(dir[0] * dir[0] + dir[2] * dir[2]);
    if (dl < 1e-4f) return 0;
    for (i = 0; i < g_w3c.nbldg; i++) {
        const C3Bldg *B = &g_w3c.bldg[i]; float cx = 0, cz = 0, t0 = 0, t1 = 60000, dx = B->f[0][0] - eye[0], dz = B->f[0][2] - eye[2];
        if (dx * dx + dz * dz > 60000.0f * 60000.0f) continue;
        for (e = 0; e < 4; e++) { cx += B->f[e][0] * 0.25f; cz += B->f[e][2] * 0.25f; }
        for (e = 0; e < 4 && t0 <= t1; e++) {   /* clip the ray to each side's half plane (the side the middle is on) */
            const float *a = B->f[e], *b = B->f[(e + 1) & 3]; float nx = -(b[2] - a[2]), nz = b[0] - a[0], sg, num, den;
            sg = (cx - a[0]) * nx + (cz - a[2]) * nz; if (sg < 0) { nx = -nx; nz = -nz; }
            num = (eye[0] - a[0]) * nx + (eye[2] - a[2]) * nz; den = dir[0] * nx + dir[2] * nz;   /* inside: num + den t >= 0 */
            if (fabsf(den) < 1e-6f) { if (num < 0) t1 = -1; }
            else if (den > 0) { float tt = -num / den; if (tt > t0) t0 = tt; }
            else { float tt = -num / den; if (tt < t1) t1 = tt; } }
        if (t0 <= t1 && eye[1] + dir[1] * t0 < B->f[0][1] + B->h) return 1; }
    return 0; }
/* the glare: a warm bloom round the sun and a few faint lens ghosts across the picture towards its middle, when the sun is in the view and not
   behind a building (eased in and out) */
static void WxGlare(int fw, int fh)
{   static float g; static double lastT; const WxState *w = &g_wx; float el, s = WxSunUp(&el), bear, len, X = -1e9f, Y = 0, R = (float)g_hsRows, want = 0, edge, dt, dir[3];
    int P = g_hsPeriod, k;
    dt = (float)(WxSeconds() - lastT); lastT = WxSeconds(); if (dt < 0 || dt > 0.5f) dt = 0.5f;
    if (s > 0 && R > 0 && P > 0 && g_vid.glare && !getenv("RR_NOGLARE")) {   /* (test switch RR_NOGLARE=1) */
        float tt = (w->t - 0.25f) / 0.5f, e2 = (w->e + 0.04f) * 1.6f; if (tt < 0) tt = 0; if (tt > 1) tt = 1; if (e2 > 1) e2 = 1;
        WxSunShadow(&bear, &len);
        X = getenv("RR_OLDGLARE") ? (float)g_w3cam.centreX + bear / 6.2831853f * P : WxOnce(0, P, 1, bear); Y = g_hsTop + R * 0.80f - e2 * R * 0.74f;   /* where WxSky draws it (WxOnce: by the view's own angle - by the panorama's it hung far from the sun, a second one: user 2026-12-30) */
        edge = 1 - WxS(0.35f, 0.6f, fabsf(X - fw * 0.5f) / fw) ; if (Y < -0.2f * fh || Y > fh || X < -1e8f) edge = 0;
        if (edge > 0 && !g_w3InTunnel && WxSunDir(g_w3fw, g_w3rt, dir) > 0 && !WxSunBlocked(g_w3eye, dir)) want = s * edge; }   /* (none in a tunnel - user
                                                                                     note 2026-12-08 PCH 477 "in the tunnel remove the sun glare please"; eased out as it comes in) */
    g += (want - g) * (dt * 6 > 1 ? 1 : dt * 6); if (g_w3InTunnel) g = 0;   /* (in a tunnel: gone at once - eased out it still showed a few pieces in) */
    if (g < 0.01f || X < -1e8f) return;
    if (!g_wxGlow) WxGlowMake();
    {   float cx = fw * 0.5f, cy = fh * 0.45f, H = (float)fh; static const float gk[5] = { 0.45f, 0.75f, 1.2f, 1.55f, 1.9f }, gr[5] = { 0.035f, 0.06f, 0.025f, 0.08f, 0.045f };
        static const float gc[5][3] = { { 1.0f, 0.75f, 0.35f }, { 0.5f, 0.9f, 0.6f }, { 1.0f, 0.55f, 0.3f }, { 0.45f, 0.6f, 1.0f }, { 0.9f, 0.85f, 0.5f } };
        float cv = getenv("RR_OLDSUNCLOUD") ? 0 : getenv("RR_SUNCLOUDTEST") ? 1 : ClCover(X, Y), op = 1 - cv;
        if (getenv("RR_SUNLOG")) { static int n; if (n++ % 20 == 0) LOG("sunglare frame %lu cover %.2f glare %.2f at %.0f %.0f", (unsigned long)g_frame, cv, g, X, Y); }   /* (test switches) */   /* (behind a cloud: no bright core or ghosts over the cloud - the cloud lit softly from behind instead; hdsky.inc ClCover) */
        WxSpot(X, Y, H * 0.34f, 1.0f, 0.88f, 0.62f, 0.18f * g * (1 - 0.6f * cv), SDL_BLENDMODE_ADD);   /* the bloom */
        if (cv > 0.01f) WxSpot(X, Y, H * 0.20f, 1.0f, 0.95f, 0.82f, 0.10f * g * cv, SDL_BLENDMODE_ADD);   /* (the cloud's glow) */
        if (op > 0.01f) { WxSpot(X, Y, H * 0.12f, 1.0f, 0.96f, 0.85f, 0.30f * g * op, SDL_BLENDMODE_ADD);
            for (k = 0; k < 5; k++) WxSpot(X + (cx - X) * gk[k], Y + (cy - Y) * gk[k], H * gr[k], gc[k][0], gc[k][1], gc[k][2], 0.14f * g * op, SDL_BLENDMODE_ADD); } } }   /* the ghosts */
/* ---- rain / snow: particles in the camera's space (x right, y up from the eye, z ahead; lateral units), moved by the fall and the ride, drawn over the
 * world and under the HUD (GpuCompose) ---- */
#define WX_NP 9600
typedef struct WxP { float x, y, z, ph; } WxP;
static WxP g_wxp[WX_NP]; static int g_wxpKind = -1; static unsigned g_wxpSeed = 991;
#define WX_ZN 60.0f
#define WX_ZF 7000.0f
#define WX_XW 5000.0f
#define WX_YT 3200.0f
#define WX_FAST 22000.0f   /* the ride (world units / s) at which the rain comes hardest at the camera */
static void WxPSpawn(WxP *p, float ground, int back)
{   p->x = (WxRf(&g_wxpSeed) * 2 - 1) * WX_XW; p->ph = WxRf(&g_wxpSeed) * 6.283f;
    p->z = WX_ZN + WxRf(&g_wxpSeed) * (WX_ZF - WX_ZN); p->y = ground + WxRf(&g_wxpSeed) * (WX_YT - ground); (void)back; }   /* evenly through the whole volume */
/* the wind the rain falls in (world units / s along the ground, in the view's x / z): a steady wind - strong in torrential rain, some in heavy rain,
   light in rain - in gusts (overlapping slow waves), and every 4 .. 14 s a gust front swings it round to a new direction (eased in).  The direction is
   kept in the world, so the rain slants across the picture differently as the road turns */
static float g_wxWx, g_wxWz;   /* this frame's wind (WxParticles) */
static void WxWind(float dt, double hd, float *wx, float *wz)
{   static float dir = 0.7f, want = 0.7f, next = 6; static unsigned s = 4711; float t = (float)g_wxTime, base, gust;
    base = WxTorrent() ? 1700.0f : WxHeavy() ? 700.0f : 260.0f;
    if ((next -= dt) <= 0) { next = 4 + 10 * WxRf(&s); want = dir + (WxRf(&s) * 2 - 1) * (WxTorrent() ? 1.4f : 0.8f); }   /* a gust front */
    dir += (want - dir) * (dt * 0.6f > 1 ? 1 : dt * 0.6f);
    gust = 0.55f * sinf(t * 0.31f) + 0.30f * sinf(t * 0.77f + 1.3f) + 0.15f * sinf(t * 1.9f + 2.1f);   /* -1 .. 1 */
    base *= 1 + 0.6f * gust; if (base < 0) base = 0;
    *wx = base * sinf(dir - (float)hd); *wz = base * cosf(dir - (float)hd); }
/* the rain drawn by the GPU (render3d.h vsrain, R3_Rain; user 2026-12-25 "abit more realistic to a bike travelling fast"): the drops come out of the distance ahead, long and thin the
   faster the ride, falling almost straight down when he stands still; more of them and gusting sheets in heavy and torrential rain.  Off with the Rain and snow setting; low = 40 % */
static int WxRainGpu(void) { static int old = -1; if (old < 0) old = getenv("RR_OLDRAIN") != NULL; return !old && g_w3r.vsRain && g_w3r.psRain && g_w3r.cbRain; }   /* (RR_OLDRAIN=1: the SDL streaks as before) */
static void WxWaterLight(float *o, float a, float d) { int k; float l = 0.3f * g_wx.fog[0] + 0.59f * g_wx.fog[1] + 0.11f * g_wx.fog[2]; static const float cool[3] = { 0.95f, 1.0f, 1.07f };   /* water in the air: the haze's light, greyer and a little cooler */
    for (k = 0; k < 3; k++) o[k] = (a + 0.95f * (0.35f * g_wx.fog[k] + 0.65f * l) + d * g_wx.day) * cool[k]; }
static void WxRainDraw(const R3Frame *f, const float *fwd)
{   static const float size[3] = { 1500, 4200, 10500 }; static const int cnt[3][3] = { { 700, 2300, 1800 }, { 1500, 5200, 4500 }, { 1900, 7500, 9000 } };
    static double lastT = -1, off[3][3], gx, gz; static int lastPos; static float vs, sh; float c[36], dt, sp, rush, v[3], wx = 0, wz = 0, e, l; int i, k, n[3], tot = 0, lv = WxTorrent() ? 2 : WxHeavy() ? 1 : 0; double hd = atan2(fwd[0], fwd[2]);
    if (WxWeather() != 1 || !g_vid.wxfx || !WxRainGpu()) { lastT = -1; return; }
    dt = lastT < 0 ? 0 : (float)(g_wxTime - lastT); if (dt < 0) dt = 0; if (dt > 0.1f) dt = 0.1f;
    sp = lastT < 0 || dt <= 0 ? 0 : (float)((g_w3cam.viewPos - lastPos) / 256.0 * W3_L); if (sp < 0 || sp > 4000) sp = 0;   /* (a re-found road offset, W3Track) */
    if (lastT < 0) { vs = 0; sh = g_w3InTunnel ? 1.0f : 0.0f; } lastT = g_wxTime; lastPos = g_w3cam.viewPos;
    if (dt > 0) vs += (sp / dt - vs) * (dt * 7 > 1 ? 1 : dt * 7);   /* (the road position moves in the game's steps: smoothed) */
    sh += ((g_w3InTunnel ? 1.0f : 0.0f) - sh) * (dt * 4 > 1 ? 1 : dt * 4); if (sh > 0.98f) return;   /* (none in a tunnel) */
    {   static int old = -1; if (old < 0) old = getenv("RR_OLDRAINLEN") != NULL; if (!old && vs > 1.25f * WX_FAST) vs = 1.25f * WX_FAST; }   /* (never more than a flat-out ride's: a jump on down the road drew them right across the sky, spot check 2026-12-29; RR_OLDRAINLEN=1) */
    rush = vs / WX_FAST; if (rush > 1) rush = 1; sp = vs * (1 + 0.9f * rush);   /* (at speed they come at him faster than the road does: user 2026-12-22) */
    WxWind(dt, hd, &wx, &wz);   /* (in the view's x / z -> the world's) */
    l = (float)sqrt(fwd[0] * fwd[0] + fwd[2] * fwd[2]); if (l < 1e-4f) return;
    {   float cx = fwd[2] / l, cz = -fwd[0] / l, fx = fwd[0] / l, fz = fwd[2] / l, wwx = wx * cx + wz * fx, wwz = wx * cz + wz * fz;
        v[0] = wwx - fwd[0] * sp; v[1] = -2900.0f - fwd[1] * sp; v[2] = wwz - fwd[2] * sp;   /* a drop's way past the camera, a second */
        gx -= wwx * 0.6 * dt; gz -= wwz * 0.6 * dt; if (fabs(gx) > 1e6 || fabs(gz) > 1e6) gx = gz = 0; }
    for (i = 0; i < 3; i++) { for (k = 0; k < 3; k++) { off[i][k] += v[k] * dt / size[i]; off[i][k] -= floor(off[i][k]); c[i * 4 + k] = (float)off[i][k]; } c[i * 4 + 3] = size[i]; n[i] = g_vid.wxfx == 1 ? cnt[lv][i] * 2 / 5 : cnt[lv][i]; tot += n[i]; }
    c[12] = (float)n[0]; c[13] = (float)n[1]; c[14] = (float)n[2]; c[15] = lv == 2 ? 0.9f : lv == 1 ? 0.7f : 0.35f;
    e = getenv("RR_OLDRAINLEN") ? 1 / 55.0f : 1 / (55.0f + 75.0f * rush); for (k = 0; k < 3; k++) c[16 + k] = v[k] * e; c[19] = 0;   /* the shutter: 1/55 s, flat out 1/130 (long lines right across the sky) */
    c[20] = fwd[0]; c[21] = fwd[1]; c[22] = fwd[2]; c[23] = 0.5f * f->h * (float)sqrt(f->vp[1] * f->vp[1] + f->vp[5] * f->vp[5] + f->vp[9] * f->vp[9]);
    c[24] = 0.5f * f->w; c[25] = 0.5f * f->h; c[26] = (lv == 2 ? 0.52f : lv == 1 ? 0.78f : 0.92f) * (1 - 0.30f * rush) * (1 - sh); c[27] = 1.15f;
    WxWaterLight(c + 28, 0.17f, 0.14f); c[31] = 1.7f;   /* (the lamps and headlights catch them at night) */
    c[32] = (float)gx; c[33] = (float)gz; c[34] = c[35] = 0;
    SDL_FlushRenderer(g_ren); R3_Drops(&g_w3r, f, g_w3r.vsRain, g_w3r.psRain, c, 36, tot); }
/* the water off the tyres (render3d.h vsspray): where W3Splash found a bike on a wet road this frame */
static void WxSprayDraw(const R3Frame *f)
{   float c[104]; int i; if (g_syN <= 0 || !g_w3r.vsSpray) return;
    memset(c, 0, sizeof c); for (i = 0; i < g_syN; i++) { memcpy(c + i * 4, g_sy[i].a, 16); memcpy(c + 48 + i * 4, g_sy[i].b, 16); }
    if (g_sy[0].b[3] < 0) WxWaterLight(c + 96, 0.30f, 0.16f); else WxWaterLight(c + 96, 0.16f, 0.09f);   /* (snow: whiter) */
    c[99] = (float)fmod(g_wxTime, 600.0);
    c[100] = 0.5f * f->w; c[101] = 0.5f * f->h; c[102] = 0.5f * f->h * (float)sqrt(f->vp[1] * f->vp[1] + f->vp[5] * f->vp[5] + f->vp[9] * f->vp[9]); c[103] = 0.7f;
    SDL_FlushRenderer(g_ren); R3_Drops(&g_w3r, f, g_w3r.vsSpray, g_w3r.psSpray, c, 104, g_syN * 520); }
static void WxParticles(int fw, int fh)
{   static double lastT = -1; static int lastPos; static double lastHd; static SDL_Vertex *vx; static int *ix, cap;
    int kind = WxWeather(), n = kind == 1 ? (WxTorrent() ? 9600 : WxHeavy() ? 3200 : 1400) : (WxHeavy() ? 2800 : 1200), i, nq = 0; float dt, F, cx, hy, ground, fall, speed, dh, ca, sa, rush, back; double hd;
    (void)fw; (void)fh;
    if (!g_vid.wxfx) { g_wxpKind = -1; return; } if (g_vid.wxfx == 1) n = n * 2 / 5;   { float sh = WxSnowShare() * 1.4f; if (sh < 1) n = (int)(n * sh); }   /* (a course's snow coming on: fewer flakes) */   /* (True 3D detail > Weather particles: off / low 40 % / high) */
    if (!g_w3On || !g_w3HaveCam || !kind) { g_wxpKind = -1; return; }
    if (!g_wxGlow) WxGlowMake();
    F = (float)(W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1)); cx = (float)g_w3cam.centreX; hy = (float)g_w3cam.horizonY;
    ground = (float)-g_w3cam.camY; if (ground > -50) ground = -50;
    {   double vp = (g_w3cam.viewPos - g_w3Piece0) / 256.0; int kk = (int)floor(vp); const C3Frame *Fr = W3Fr(); double fr = vp - kk;   /* the camera's heading */
        if (kk < 0) kk = 0; if (kk >= g_w3c.n) kk = g_w3c.n - 1; hd = Fr[kk].heading + (Fr[kk + 1].heading - Fr[kk].heading) * fr; }
    if (kind == 1 && WxRainGpu()) n = 0;   /* (WxRainDraw has drawn it) */
    if (kind != g_wxpKind) { for (i = 0; i < WX_NP; i++) WxPSpawn(&g_wxp[i], ground, 0); g_wxpKind = kind; lastT = -1; }
    dt = lastT < 0 ? 0 : (float)(g_wxTime - lastT); if (dt > 0.1f) dt = 0.1f;
    speed = lastT < 0 || dt <= 0 ? 0 : (float)((g_w3cam.viewPos - lastPos) / 256.0 * W3_L);   /* units ridden since the last frame */
    if (speed < 0 || speed > 4000) speed = 0;   /* (a re-found road offset, W3Track) */
    dh = lastT < 0 ? 0 : (float)(hd - lastHd); if (dh > 0.3f || dh < -0.3f) dh = 0;
    lastT = g_wxTime; lastPos = g_w3cam.viewPos; lastHd = hd;
    g_wxShelter += ((g_w3InTunnel ? 1.0f : 0.0f) - g_wxShelter) * (dt * 4 > 1 ? 1 : dt * 4);   /* (in a tunnel: none falls - faded over ~0.25 s) */
    {   /* rain and the ride (user 2026-12-22 "the faster i ride the faster the rain should appear to the camera maybe more heading into the camera"): the speed smoothed over ~0.15 s
           (the road position moves in the game's steps: streaks of one frame long, the next none), then up to 2.5 times it at full speed - the drops come at the camera out of the
           distance, their streaks fanned out from the road ahead.  Snow the same, half as strong.  RR_OLDRAINSPEED=1 as before */
        static float vs; static int old = -1; if (old < 0) old = getenv("RR_OLDRAINSPEED") != NULL;
        if (dt > 0) vs += (speed / dt - vs) * (dt * 7 > 1 ? 1 : dt * 7);
        rush = old ? 0 : vs / WX_FAST; if (rush > 1) rush = 1; if (rush < 0) rush = 0;
        if (!old) speed = vs * dt * (1 + (kind == 1 ? 1.5f : 0.75f) * rush);
        back = old ? speed : vs * (1 + 1.5f * rush) * (1 + rush) / 30.0f; }   /* (how much further off the streak's tail is: 1/30 s of it, to 1/15 s at full speed) */
    fall = kind == 1 ? 2600.0f : 230.0f; ca = (float)cos(dh); sa = (float)sin(dh);
    {   float wcx = 0, wcz = 0; if (kind == 1 && n) WxWind(dt, hd, &wcx, &wcz); g_wxWx = wcx; g_wxWz = wcz; }   /* rain: blown by the wind (WxWind) */
    if (cap < n) { cap = n; vx = (SDL_Vertex *)realloc(vx, sizeof(SDL_Vertex) * 4 * cap); ix = (int *)realloc(ix, sizeof(int) * 6 * cap); if (!vx || !ix) { cap = 0; return; } }
    for (i = 0; i < n; i++) {
        WxP *p = &g_wxp[i]; float x, z, sx0, sy0, sx1, sy1, wd, a; SDL_FColor c;
        x = p->x * ca - p->z * sa; z = p->x * sa + p->z * ca; p->x = x; p->z = z;   /* the view turned by dh */
        p->z -= speed; p->y -= fall * dt;
        if (kind == 1) { p->x += (g_wxWx * (0.85f + 0.15f * sinf(p->ph)) + sinf((float)g_wxTime * 2.7f + p->ph * 3) * 60) * dt; p->z += g_wxWz * dt; }   /* (a little turbulence each) */
        if (kind == 2) p->x += (float)sin(g_wxTime * 1.3 + p->ph) * 60 * dt;
        /* wrapped round the volume (not respawned in one place): the density stays even - no waves of rain */
        if (p->z < WX_ZN) { p->z += WX_ZF - WX_ZN; p->x = (WxRf(&g_wxpSeed) * 2 - 1) * WX_XW; } else if (p->z > WX_ZF) p->z -= WX_ZF - WX_ZN;
        if (p->x < -WX_XW) p->x += 2 * WX_XW; else if (p->x > WX_XW) p->x -= 2 * WX_XW;
        if (p->y < ground) { p->y += WX_YT - ground; p->x = (WxRf(&g_wxpSeed) * 2 - 1) * WX_XW; }
        sx0 = cx + F * p->x / p->z; sy0 = hy - F * p->y / p->z;
        if (sx0 < g_gpuClip[0] - 20 || sx0 > g_gpuClip[2] + 20 || sy0 < g_gpuClip[1] - 40 || sy0 > g_gpuClip[3] + 40) continue;
        if (kind == 1) {   /* a streak: where the drop was 1/30 s ago (higher, further) to where it is */
            float zb = p->z + back + 1 - g_wxWz / 30.0f, yb = p->y + fall / 30.0f, xb = p->x - g_wxWx / 30.0f, dx, dy, l;   /* (along its real path: fall, wind, the ride) */
            if (zb < WX_ZN) zb = WX_ZN; sx1 = cx + F * xb / zb; sy1 = hy - F * yb / zb;
            wd = F * 2.6f / p->z; if (wd < 0.45f) wd = 0.45f; if (wd > 1.8f + 1.4f * rush) wd = 1.8f + 1.4f * rush;
            a = (0.30f + 0.25f * (1 - p->z / WX_ZF)) * (1 - g_wxShelter); c.r = 0.78f; c.g = 0.82f; c.b = 0.92f; c.a = a;
            dx = sx1 - sx0; dy = sy1 - sy0; l = (float)sqrt(dx * dx + dy * dy); if (l < 0.5f) { dx = 0; dy = -0.5f; l = 0.5f; }
            dx = -dy / l * wd * 0.5f; dy = (sx1 - sx0) / l * wd * 0.5f;
            vx[nq * 4 + 0].position.x = sx0 - dx; vx[nq * 4 + 0].position.y = sy0 - dy; vx[nq * 4 + 1].position.x = sx0 + dx; vx[nq * 4 + 1].position.y = sy0 + dy;
            vx[nq * 4 + 2].position.x = sx1 - dx; vx[nq * 4 + 2].position.y = sy1 - dy; vx[nq * 4 + 3].position.x = sx1 + dx; vx[nq * 4 + 3].position.y = sy1 + dy;
            {   int q; for (q = 0; q < 4; q++) { vx[nq * 4 + q].color = c; if (q >= 2) vx[nq * 4 + q].color.a = 0; vx[nq * 4 + q].tex_coord.x = 0.5f; vx[nq * 4 + q].tex_coord.y = 0.5f; } } }
        else {   /* a soft flake */
            wd = F * 11.0f / p->z; if (wd < 0.7f) wd = 0.7f; if (wd > 7) wd = 7;
            a = (0.55f + 0.4f * (1 - p->z / WX_ZF)) * (1 - g_wxShelter); c.r = c.g = 1; c.b = 1; c.a = a;
            {   int q; for (q = 0; q < 4; q++) { SDL_Vertex *o = &vx[nq * 4 + q]; o->position.x = sx0 + ((q & 1) ? wd : -wd); o->position.y = sy0 + ((q & 2) ? wd : -wd); o->color = c; o->tex_coord.x = (q & 1) ? 1.0f : 0.0f; o->tex_coord.y = (q & 2) ? 1.0f : 0.0f; } } }
        ix[nq * 6] = nq * 4; ix[nq * 6 + 1] = nq * 4 + 1; ix[nq * 6 + 2] = nq * 4 + 2; ix[nq * 6 + 3] = nq * 4 + 1; ix[nq * 6 + 4] = nq * 4 + 3; ix[nq * 6 + 5] = nq * 4 + 2; nq++;
    }
    {   SDL_Rect vr; vr.x = g_gpuClip[0]; vr.y = g_gpuClip[1]; vr.w = g_gpuClip[2] - g_gpuClip[0]; vr.h = g_gpuClip[3] - g_gpuClip[1] + 1;
        SDL_SetRenderClipRect(g_ren, &vr);
        SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        if (nq) { if (kind == 2 && g_wxGlow) { SDL_SetTextureBlendMode(g_wxGlow, SDL_BLENDMODE_BLEND); SDL_SetTextureColorModFloat(g_wxGlow, 1, 1, 1); SDL_SetTextureAlphaModFloat(g_wxGlow, 1); }
                  SDL_RenderGeometry(g_ren, kind == 2 ? g_wxGlow : NULL, vx, nq * 4, ix, nq * 6); }
        if (g_wx.flash > 0.02f) {   /* lightning: the whole view lit up a moment */
            SDL_FRect fr; fr.x = (float)vr.x; fr.y = (float)vr.y; fr.w = (float)vr.w; fr.h = (float)vr.h;
            SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_ADD); { float fk = g_wx.flash * (WxTorrent() ? 0.35f : 1.0f); SDL_SetRenderDrawColorFloat(g_ren, 0.55f * fk, 0.58f * fk, 0.7f * fk, 1); }   /* (dimmer in the torrent's fog) */ SDL_RenderFillRect(g_ren, &fr);
            SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE); }
        SDL_SetRenderClipRect(g_ren, NULL); } }

/* ---- leaves (user, 2026-11-24: "in the red wood, can you make leaves fly down from the trees please, and the more trees there are the more it should blow leaves
 * around"): bits of redwood foliage and dry leaves drifting down round the camera - as many as the REDWOOD trees near it (course3d.h C3Course.ntr, from the pieces
 * just behind to a dozen ahead), each fluttering, turning over, carried by a breeze that gusts; drawn as the rain is (over the world, under the HUD) ---- */
#define WX_NL 1600
#include "leaf_art.h"   /* (16 real leaves, cut from Fooocus pictures: user, 2026-11-27 "make them actual leafs of different colours") */
typedef struct WxLeaf { float x, y, z, ph, sp, sz; unsigned col; int pic; } WxLeaf;
static WxLeaf g_wxl[WX_NL]; static unsigned g_wxlSeed = 4243; static int g_wxlOn; static SDL_Texture *g_wxLeafTex;
static void WxLeafSpawn(WxLeaf *l, float ground, int top)
{   static const unsigned cols[6] = { 0xc06a2e, 0x9a4a22, 0xd89a3a, 0x6e7a2a, 0x8a5a2a, 0xb07a40 };   /* (RGB: rust, bark brown, gold, olive, tan) */
    l->x = (WxRf(&g_wxlSeed) * 2 - 1) * 3200; l->z = 80 + WxRf(&g_wxlSeed) * 4200; l->y = top ? 2600 + WxRf(&g_wxlSeed) * 600 : ground + WxRf(&g_wxlSeed) * (3000 - ground);
    l->ph = WxRf(&g_wxlSeed) * 6.283f; l->sp = 0.6f + WxRf(&g_wxlSeed) * 1.4f; l->sz = 7 + WxRf(&g_wxlSeed) * 9; l->col = cols[(int)(WxRf(&g_wxlSeed) * 5.99f)]; l->pic = (int)(WxRf(&g_wxlSeed) * 15.99f); }   /* (pic: its leaf in leaf_art.h) */
static void WxLeaves(int fw, int fh)
{   static double lastT = -1; static int lastPos; static double lastHd; static SDL_Vertex *vx; static int *ix, cap;
    int n = 0, i, nq = 0, k, k0, k1; float dt, F, cx, hy, ground, speed, dh, ca, sa, bx, bz; double hd, vp;
    (void)fw; (void)fh;
    if (!g_w3On || !g_w3HaveCam || !g_w3c.ntr || g_w3c.obN < g_w3c.n) { g_wxlOn = 0; return; }
    vp = (g_w3cam.viewPos - g_w3Piece0) / 256.0; k0 = (int)vp - 2; k1 = (int)vp + 12; if (k0 < 0) k0 = 0; if (k1 > g_w3c.n) k1 = g_w3c.n;
    for (k = k0; k < k1; k++) { int a = g_w3c.ntr[k], b = g_w3lo >= 0 && g_w3l.ntr && k < g_w3l.obN ? g_w3l.ntr[k] : 0; n += a > b ? a : b; }   /* (the live stretch's trees: its own build) */
    n *= 9; if (n > WX_NL) n = WX_NL; n = n * 3 / 5;   /* (user 2027-01-02 "reduce the falling leaf effect by 40%": off the most there can be too) */ if (g_vid.wxfx == 1) n = n * 2 / 5;
    if (n <= 0) { g_wxlOn = 0; return; }
    if (!g_wxLeafTex && (g_wxLeafTex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, WX_LEAFW, WX_LEAFH)) != NULL) {
        SDL_UpdateTexture(g_wxLeafTex, NULL, k_wxLeafPx, WX_LEAFW * 4); SDL_SetTextureBlendMode(g_wxLeafTex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(g_wxLeafTex, SDL_SCALEMODE_LINEAR); }
    F = (float)(W3_F * (g_w3cam.pxPerUnit > 0 ? g_w3cam.pxPerUnit : 1)); cx = (float)g_w3cam.centreX; hy = (float)g_w3cam.horizonY;
    ground = (float)-g_w3cam.camY; if (ground > -50) ground = -50;
    {   int kk = (int)floor(vp); const C3Frame *Fr = W3Fr(); double fr = vp - kk; if (kk < 0) kk = 0; if (kk >= g_w3c.n) kk = g_w3c.n - 1; hd = Fr[kk].heading + (Fr[kk + 1].heading - Fr[kk].heading) * fr; }
    if (!g_wxlOn) { for (i = 0; i < WX_NL; i++) WxLeafSpawn(&g_wxl[i], ground, 0); g_wxlOn = 1; lastT = -1; }
    dt = lastT < 0 ? 0 : (float)(g_wxTime - lastT); if (dt > 0.1f) dt = 0.1f;
    speed = lastT < 0 || dt <= 0 ? 0 : (float)((g_w3cam.viewPos - lastPos) / 256.0 * W3_L); if (speed < 0 || speed > 4000) speed = 0;
    dh = lastT < 0 ? 0 : (float)(hd - lastHd); if (dh > 0.3f || dh < -0.3f) dh = 0;
    lastT = g_wxTime; lastPos = g_w3cam.viewPos; lastHd = hd; ca = (float)cos(dh); sa = (float)sin(dh);
    {   float t = (float)g_wxTime, g = 0.6f + 0.4f * sinf(t * 0.23f) + 0.35f * sinf(t * 0.61f + 1.1f), dir = 0.9f + 0.6f * sinf(t * 0.05f);   /* the breeze: gusting, slowly veering */
        bx = 140 * g * sinf(dir - (float)hd); bz = 140 * g * cosf(dir - (float)hd); }
    if (cap < n) { cap = n; vx = (SDL_Vertex *)realloc(vx, sizeof(SDL_Vertex) * 4 * cap); ix = (int *)realloc(ix, sizeof(int) * 6 * cap); if (!vx || !ix) { cap = 0; return; } }
    for (i = 0; i < n; i++) {
        WxLeaf *l = &g_wxl[i]; float x, z, sx, sy, w, h, an, c0, s0, flip; SDL_FColor c; int q;
        x = l->x * ca - l->z * sa; z = l->x * sa + l->z * ca; l->x = x; l->z = z;
        l->z -= speed; l->y -= (55 + 45 * l->sp) * dt;   /* (slow: a leaf, not a drop) */
        l->x += (bx * l->sp + sinf((float)g_wxTime * 1.7f * l->sp + l->ph) * 90) * dt; l->z += bz * l->sp * dt;   /* flutter, carried by the breeze */
        if (l->z < 80) { l->z += 4200; l->x = (WxRf(&g_wxlSeed) * 2 - 1) * 3200; } else if (l->z > 4280) l->z -= 4200;
        if (l->x < -3200) l->x += 6400; else if (l->x > 3200) l->x -= 6400;
        if (l->y < ground) WxLeafSpawn(l, ground, 1);
        sx = cx + F * l->x / l->z; sy = hy - F * l->y / l->z;
        if (sx < g_gpuClip[0] - 20 || sx > g_gpuClip[2] + 20 || sy < g_gpuClip[1] - 20 || sy > g_gpuClip[3] + 20) continue;
        w = F * l->sz / l->z * (g_wxLeafTex ? 1.5f : 1); if (w < 0.8f) w = 0.8f; if (w > 20) w = 20;   /* (a picture: a little bigger - its edges are see-through) */
        flip = cosf((float)g_wxTime * 3.1f * l->sp + l->ph); h = w * (g_wxLeafTex ? 0.15f + 0.85f * fabsf(flip) : 0.25f + 0.45f * fabsf(flip));   /* (turning over: thin edge-on, wide face-on) */
        an = (float)g_wxTime * 1.3f * l->sp + l->ph * 2; c0 = cosf(an); s0 = sinf(an);
        if (g_wxLeafTex) c.r = c.g = c.b = flip > 0 ? 1.0f : 0.72f;   /* (the picture's own colours; its back darker) */
        else { c.r = ((l->col >> 16) & 255) / 255.0f * (flip > 0 ? 1.0f : 0.72f); c.g = ((l->col >> 8) & 255) / 255.0f * (flip > 0 ? 1.0f : 0.72f); c.b = (l->col & 255) / 255.0f * (flip > 0 ? 1.0f : 0.72f); }
        c.a = 0.95f * (1 - l->z / 4400) * (1 - g_wxShelter);
        for (q = 0; q < 4; q++) { SDL_Vertex *o = &vx[nq * 4 + q]; float px = (q & 1) ? w : -w, py = (q & 2) ? h : -h; if (!g_wxLeafTex && (q == 1 || q == 2)) px *= 0.6f;   /* (no picture: a little lopsided, a leaf) */
            o->position.x = sx + px * c0 - py * s0; o->position.y = sy + px * s0 + py * c0; o->color = c;
            o->tex_coord.x = g_wxLeafTex ? ((l->pic & 7) + ((q & 1) ? 0.98f : 0.02f)) / 8.0f : 0.5f; o->tex_coord.y = g_wxLeafTex ? ((l->pic >> 3) + ((q & 2) ? 0.98f : 0.02f)) / 2.0f : 0.5f; }
        ix[nq * 6] = nq * 4; ix[nq * 6 + 1] = nq * 4 + 1; ix[nq * 6 + 2] = nq * 4 + 2; ix[nq * 6 + 3] = nq * 4 + 1; ix[nq * 6 + 4] = nq * 4 + 3; ix[nq * 6 + 5] = nq * 4 + 2; nq++;
    }
    if (nq) { SDL_Rect vr; vr.x = g_gpuClip[0]; vr.y = g_gpuClip[1]; vr.w = g_gpuClip[2] - g_gpuClip[0]; vr.h = g_gpuClip[3] - g_gpuClip[1] + 1;
        SDL_SetRenderClipRect(g_ren, &vr); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(g_ren, g_wxLeafTex, vx, nq * 4, ix, nq * 6); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE); SDL_SetRenderClipRect(g_ren, NULL); } }

/* ---- the race's Esc pause: the settings panel (drawn with GDI at twice the frame's resolution, shown under the game's own question) ---- */
static void IcBox(HDC dc, int x, int y, int w, int h, COLORREF fill, COLORREF frame, int r);   /* inputcfg.inc */
static void IcPoly(HDC dc, const POINT *pt, int n, COLORREF fill, COLORREF frame);
static SDL_Texture *g_ppTex; static char g_ppKey[96]; static SDL_FRect g_ppRect; static int g_wxBtn, g_wxHot = -1, g_wxCur;   /* panel: where it is drawn; the button row's choice (0 ride on, 1 exit race); the item under the mouse; cursor shown */
/* the panel's picture (W x H, drawn at half size): the screen rows (y 66 + 58 r), then the button row.  The rows open the Restroom's settings screens over the
   paused race (user, 2026-12-14: "remove all the in-game bike gameplay options please and put the system / video / keys options instead" - the time of day /
   weather / fog / weapon rows are gone; their video.ini values still apply): SYSTEM = Sound Mix, VIDEO = Video Options, KEYS = Configure Input
   (race_session.c rr_PromptKey opens them: RR_PauseKey / RR_PauseMouse answer 4 + row) */
enum { WX_NROW = 3, WX_PW = 900, WX_BY = 66 + WX_NROW * 58 + 12, WX_BH = 56, WX_B0 = 50, WX_B1 = 470, WX_BW = 380, WX_KY = WX_BY + WX_BH + 22, WX_KH = 42 + 10 * 30 + 8,
       WX_PH = WX_KY + WX_KH + 64 };   /* (screen rows, then the buttons, then the controls preview - inputcfg.inc IcControlsPreview) */
static int IcControlsPreview(HDC dc, int x, int y, int w, HFONT fTitle, HFONT fRow);   /* (inputcfg.inc) */
static void WxText(HDC dc, int x, int y, const char *t, COLORREF c, UINT al) { SetTextColor(dc, c); SetTextAlign(dc, al); TextOutA(dc, x, y, t, (int)strlen(t)); SetTextAlign(dc, TA_LEFT | TA_TOP); }
static void WxPanelMake(void)
{   enum { W = WX_PW, H = WX_PH }; BITMAPINFO bi; void *bits = NULL; HDC dc; HBITMAP bm; HGDIOBJ ob, of; HFONT ft, fr, fh; int i, r; DWORD *px;
    static const char *lab[WX_NROW] = { "SYSTEM", "VIDEO", "KEYS" }, *val[WX_NROW] = { "Sound volumes", "Screen, detail, effects", "Keyboard and controller" };
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    if (!(dc = CreateCompatibleDC(NULL))) return;
    if (!(bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0)) || !bits) { DeleteDC(dc); return; }
    ob = SelectObject(dc, bm); px = (DWORD *)bits;
    for (i = 0; i < W * H; i++) px[i] = 0x00FF00FFu;   /* (key: transparent) */
    SetBkMode(dc, TRANSPARENT);
    IcBox(dc, 0, 0, W, H, RGB(16, 16, 34), RGB(90, 90, 130), 28);
    ft = CreateFontA(40, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_IMPACT));
    fr = CreateFontA(34, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_ARIAL));
    fh = CreateFontA(21, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_ARIAL));
    of = SelectObject(dc, ft); WxText(dc, 28, 12, "OPTIONS", RGB(255, 96, 40), TA_LEFT | TA_TOP);
    for (r = 0; r < WX_NROW; r++) { int y = 66 + r * 58, on = r == g_wxSel, hot = g_wxHot == 10 + r; COLORREF c = on ? RGB(255, 235, 80) : RGB(225, 225, 240);
        if (on) { POINT a[3]; IcBox(dc, 16, y - 6, W - 32, 50, RGB(70, 58, 16), RGB(255, 235, 80), 16); a[0].x = 30; a[0].y = y + 7; a[1].x = 30; a[1].y = y + 31; a[2].x = 44; a[2].y = y + 19; IcPoly(dc, a, 3, c, c); }
        else if (hot) IcBox(dc, 16, y - 6, W - 32, 50, RGB(40, 40, 70), RGB(110, 110, 150), 16);
        SelectObject(dc, fr); WxText(dc, 58, y, lab[r], c, TA_LEFT | TA_TOP);
        WxText(dc, W - 40, y, val[r], on ? c : RGB(170, 200, 235), TA_RIGHT | TA_TOP); }
    for (r = 0; r < 2; r++) {   /* the buttons: ride on / exit race */
        int x = r ? WX_B1 : WX_B0, on = g_wxSel == WX_NROW && g_wxBtn == r, hot = g_wxHot == 40 + r; COLORREF c = on ? RGB(255, 235, 80) : RGB(225, 225, 240);
        IcBox(dc, x, WX_BY, WX_BW, WX_BH, on ? (r ? RGB(120, 30, 20) : RGB(30, 90, 40)) : hot ? RGB(60, 60, 95) : RGB(36, 36, 62), on ? c : RGB(110, 110, 150), 16);
        SelectObject(dc, fr); WxText(dc, x + WX_BW / 2, WX_BY + 9, r ? "EXIT RACE" : "CLOSE", c, TA_CENTER | TA_TOP); }
    {   HFONT fk = CreateFontA(24, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_ARIAL));   /* the controls preview (user 2026-12-22) */
        IcBox(dc, 16, WX_KY - 8, W - 32, WX_KH, RGB(24, 24, 46), RGB(70, 70, 105), 16);
        IcControlsPreview(dc, 24, WX_KY, W - 48, ft, fk); DeleteObject(fk); }
    SelectObject(dc, fh); WxText(dc, W / 2, H - 38, "Up / Down choose  -  Enter or a click opens it  -  Esc exits the race", RGB(150, 150, 175), TA_CENTER | TA_TOP);
    SelectObject(dc, of); DeleteObject(ft); DeleteObject(fr); DeleteObject(fh); GdiFlush();
    for (i = 0; i < W * H; i++) px[i] = (px[i] & 0xFFFFFFu) == 0xFF00FFu ? 0 : (px[i] & 0xFFFFFFu) | 0xF0000000u;
    if (!g_ppTex) { g_ppTex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H); if (g_ppTex) { SDL_SetTextureBlendMode(g_ppTex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(g_ppTex, SDL_SCALEMODE_LINEAR); } }
    if (g_ppTex) SDL_UpdateTexture(g_ppTex, NULL, px, W * 4);
    SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); }
static void WxPanel(int w, int h)
{   char key[96]; SDL_FRect d; (void)h;
    if (!g_w3On || !g_wxPause || !g_ren) return;
    _snprintf(key, sizeof key, "%d|%d|%d", g_wxSel, g_wxBtn, g_wxHot); key[sizeof key - 1] = 0;
    if (!g_ppTex || strcmp(key, g_ppKey)) { WxPanelMake(); strcpy(g_ppKey, key); }
    if (!g_ppTex) return;
    d.w = WX_PW / 2; d.h = WX_PH / 2; d.x = (w - d.w) / 2; d.y = g_gpuClip[3] - d.h - 24; if (d.y < g_gpuClip[1]) d.y = (float)g_gpuClip[1];
    g_ppRect = d;
    SDL_RenderTexture(g_ren, g_ppTex, NULL, &d); }
static void WxCursor(int on)   /* the mouse pointer while the panel is up (the race hides it) */
{   if (on && !g_wxCur) { int n = 0; while (ShowCursor(TRUE) < 0 && n < 20) n++; g_wxCur = n + 1; SetCursor(LoadCursorA(NULL, (LPCSTR)IDC_ARROW)); }
    else if (!on && g_wxCur) { while (g_wxCur-- > 0) ShowCursor(FALSE); g_wxCur = 0; } }
/* the game's Esc prompt (race_session.c rr_PromptKey): -1 = it opens, -2 = it closes, else a released key.  Returns 0 = not taken (the game's answer),
   1 = taken here (the prompt stays), 2 = close the prompt and ride on, 3 = exit the race, 4 + r = open row r's screen (4 Sound Mix, 5 Video Options,
   6 Configure Input; the prompt stays) */
__declspec(dllexport) int __stdcall RR_FrameNo(void) { return (int)g_frame; }   /* (arsenal.c ArsLog: the picture number a weapon event falls on - cutting the update videos) */
__declspec(dllexport) int __stdcall RR_PauseKey(int code)
{   if (code == -1) { g_wxPause = 1; g_wxSel = WX_NROW; g_wxBtn = 0; g_wxHot = -1; if (g_w3On) WxCursor(1); return g_w3On; }   /* (the cursor starts on Close) */
    if (code == -2) { g_wxPause = 0; WxCursor(0); if (g_wxDirty) { VidSave(); g_wxDirty = 0; } return 0; }
    if (!g_w3On || !g_wxPause) return 0;
    switch (code) {
    case VK_UP: g_wxSel = (g_wxSel + WX_NROW) % (WX_NROW + 1); return 1;
    case VK_DOWN: g_wxSel = (g_wxSel + 1) % (WX_NROW + 1); return 1;
    case VK_LEFT: case VK_RIGHT: if (g_wxSel == WX_NROW) g_wxBtn ^= 1; return 1;
    case VK_RETURN: return g_wxSel == WX_NROW ? 2 + g_wxBtn : 4 + g_wxSel;
    default: return 0; } }
/* a mouse message during the prompt (rr_PromptKey): hovering lights the item, a click acts on it.  Returns as RR_PauseKey */
__declspec(dllexport) int __stdcall RR_PauseMouse(const MSG *m)
{   int x, y, px, py, hit = -1, r;
    if (!g_w3On || !g_wxPause || !m || g_ppRect.w <= 0) return 0;
    MsgFramePos(m, &x, &y);
    px = (int)((x - g_ppRect.x) * WX_PW / g_ppRect.w); py = (int)((y - g_ppRect.y) * WX_PH / g_ppRect.h);
    for (r = 0; r < WX_NROW; r++) { int ry = 66 + r * 58; if (px >= 16 && px < WX_PW - 16 && py >= ry - 6 && py < ry + 44) hit = 10 + r; }   /* (rows 10 + r) */
    if (py >= WX_BY && py < WX_BY + WX_BH) { if (px >= WX_B0 && px < WX_B0 + WX_BW) hit = 40; else if (px >= WX_B1 && px < WX_B1 + WX_BW) hit = 41; }   /* (buttons 40 / 41) */
    if (m->message == WM_MOUSEMOVE) { g_wxHot = hit; if (hit >= 40) { g_wxSel = WX_NROW; g_wxBtn = hit - 40; } SetCursor(LoadCursorA(NULL, (LPCSTR)IDC_ARROW)); return 1; }
    if (m->message != WM_LBUTTONUP) return 1;   /* (the other mouse messages: nothing to the game) */
    if (hit >= 40) return 2 + (hit - 40);
    if (hit >= 10) { g_wxSel = hit - 10; return 4 + g_wxSel; }
    return 1; }

/* a lightning strike's bolt in the sky (HsDraw: over the clouds, behind the skyline): a jagged line from the cloud base down to the horizon with a branch or
   two, white with a blue glow, swelling and fading with the flash */
static void WxBoltSeg(SDL_Vertex *v, int *ix, int *n, float x0, float y0, float x1, float y1, float wd, float r, float g, float b, float a)
{   float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy), nx, ny; int q, k = *n;
    if (l < 0.01f) return; nx = -dy / l * wd * 0.5f; ny = dx / l * wd * 0.5f;
    v[k].position.x = x0 - nx; v[k].position.y = y0 - ny; v[k + 1].position.x = x0 + nx; v[k + 1].position.y = y0 + ny;
    v[k + 2].position.x = x1 - nx; v[k + 2].position.y = y1 - ny; v[k + 3].position.x = x1 + nx; v[k + 3].position.y = y1 + ny;
    for (q = 0; q < 4; q++) { v[k + q].color.r = r; v[k + q].color.g = g; v[k + q].color.b = b; v[k + q].color.a = a; v[k + q].tex_coord.x = v[k + q].tex_coord.y = 0; }
    ix[k / 4 * 6] = k; ix[k / 4 * 6 + 1] = k + 1; ix[k / 4 * 6 + 2] = k + 2; ix[k / 4 * 6 + 3] = k + 1; ix[k / 4 * 6 + 4] = k + 3; ix[k / 4 * 6 + 5] = k + 2; *n = k + 4; }
static void WxBolt(int P, int R, int y0, int y1)
{   static SDL_Vertex v[4 * 3 * 64]; static int ix[6 * 3 * 64]; float px[64], py[64]; int n = 0, np = 0, i, br; unsigned s = 9001u + (unsigned)g_wxBoltN * 7919u;
    float f = g_wx.flash / WX_FLASH * 0.6f, x, y, step = R * 0.07f, bottom = g_hsTop + R * 0.86f; (void)P;
    if (!g_w3On || WxWeather() != 1 || f < 0.02f) return;
    x = g_gpuClip[0] + (0.15f + 0.7f * WxRf(&s)) * (g_gpuClip[2] - g_gpuClip[0]); y = (float)(y0 > g_hsTop ? y0 : g_hsTop) + R * 0.04f;
    while (y < bottom && np < 40) { px[np] = x; py[np] = y; np++; x += (WxRf(&s) * 2 - 1) * R * 0.05f; y += step * (0.6f + 0.8f * WxRf(&s)); }
    px[np] = x; py[np] = bottom; np++;
    for (i = 0; i + 1 < np; i++) { WxBoltSeg(v, ix, &n, px[i], py[i], px[i + 1], py[i + 1], 7.0f, 0.45f, 0.55f, 1.0f, 0.35f * f); WxBoltSeg(v, ix, &n, px[i], py[i], px[i + 1], py[i + 1], 1.8f, 1, 1, 1, f); }
    for (br = 0; br < 2; br++) {   /* branches off the main bolt */
        int a = 1 + (int)(WxRf(&s) * (np / 2)); float bx = px[a], by = py[a], dir = WxRf(&s) < 0.5f ? -1.0f : 1.0f; int k;
        for (k = 0; k < 4 && n + 8 <= 4 * 3 * 64; k++) { float nx2 = bx + dir * R * (0.03f + 0.04f * WxRf(&s)), ny2 = by + step * (0.4f + 0.6f * WxRf(&s));
            WxBoltSeg(v, ix, &n, bx, by, nx2, ny2, 4.0f, 0.45f, 0.55f, 1.0f, 0.25f * f); WxBoltSeg(v, ix, &n, bx, by, nx2, ny2, 1.0f, 0.9f, 0.92f, 1, 0.8f * f); bx = nx2; by = ny2; } }
    (void)y1;
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_ADD); SDL_RenderGeometry(g_ren, NULL, v, n, ix, n / 4 * 6); SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE); }

/* ---- the race start: the countdown undimmed (no voice: user, 2026-12-13 "get rid of the voice announcer for the 3 2 1", then "remove the go voice too please just remove the assets too" - the Windows speech and the <mod>\voice clips are gone) ---- */
/* race_session.c rr_FramePump, every frame of the start countdown: ticks left (180 .. 0) and the race palette */
static volatile int g_cdLeft; static double g_cdGoT = -10;   /* (the fancy countdown, CdDraw) */
static double CdNow(void) { LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); return (double)n.QuadPart / f.QuadPart; }
/* the HUD (src\ui\hud.c) asks: draw the start countdown's number ourselves (CdDraw) - not in the deterministic test runs (their pictures stay the game's) */
__declspec(dllexport) int __stdcall RR_FancyCountdown(void) { static int det = -1; if (det < 0) det = getenv("RR_DETERMINISTIC") != NULL; return g_ren && !det; }
static BYTE *SgMask(HDC dc, const char *t, int w, int h, int x, int y);   /* musicbox.inc */
static SDL_Texture *g_cdTex[4]; static int g_cdW[4], g_cdH[4];
static void CdMake(int k)   /* "1" "2" "3" "GO!": white, a thick dark outline, 220 px high */
{   static const char *txt[4] = { "1", "2", "3", "GO!" }; HDC dc = CreateCompatibleDC(NULL); HFONT f, o; SIZE sz; int w, h, x, y, R = 10, i, j; BYTE *m; DWORD *out;
    if (!dc) return;
    f = CreateFontA(-220, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, RrFont(RR_FONT_IMPACT)); o = (HFONT)SelectObject(dc, f);
    GetTextExtentPoint32A(dc, txt[k], (int)strlen(txt[k]), &sz); w = sz.cx + 2 * R + 8; h = sz.cy + 2 * R + 8;
    free(SgMask(dc, txt[k], 1, 1, 0, 0)); m = SgMask(dc, txt[k], w, h, R + 4, R + 4);
    if (m && (out = (DWORD *)malloc((size_t)w * h * 4)) != NULL) {
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int t = m[y * w + x], ol = 0, a, l;
            for (j = -R; j <= R && ol < 255; j += 2) for (i = -R; i <= R; i += 2) { int xx = x + i, yy = y + j; if (i * i + j * j > R * R || xx < 0 || yy < 0 || xx >= w || yy >= h) continue; if (m[yy * w + xx] > ol) ol = m[yy * w + xx]; }
            a = t + ol * 220 / 255 * (255 - t) / 255; l = a ? t * 255 / a : 0;   /* white letters over a dark rim */
            l = l * (200 + 55 * (h - y) / h) / 255;   /* (a little lighter at the top) */
            out[y * w + x] = ((DWORD)a << 24) | ((DWORD)l << 16) | ((DWORD)l << 8) | (DWORD)l; }
        g_cdTex[k] = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
        if (g_cdTex[k]) { SDL_UpdateTexture(g_cdTex[k], NULL, out, w * 4); SDL_SetTextureBlendMode(g_cdTex[k], SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(g_cdTex[k], SDL_SCALEMODE_LINEAR); g_cdW[k] = w; g_cdH[k] = h; }
        free(out); }
    free(m); SelectObject(dc, o); DeleteObject(f); DeleteDC(dc); }
static void CdPrewarm(void) { int k; if (!RR_FancyCountdown()) return; for (k = 0; k < 4; k++) if (!g_cdTex[k]) CdMake(k); }   /* (2026-12-21, Steam Deck frame dips: the race load makes the four pictures - not the frame each first shows in, ~20 ms there) */
/* the fancy start countdown (gpuscene.inc GpuCompose, over the HUD): each number punches in big, settles, then swells and fades - 3 red, 2 amber,
   1 yellow - then GO! in green, growing as it goes; a soft glow of its colour behind */
static void CdDraw(int fw, int fh)
{   static const float col[4][3] = { { 1.0f, 0.92f, 0.25f }, { 1.0f, 0.62f, 0.12f }, { 1.0f, 0.22f, 0.15f }, { 0.35f, 1.0f, 0.35f } };
    int left = g_cdLeft, k; float p, sc, a; double go = CdNow() - g_cdGoT; SDL_FRect d;
    if (!RR_FancyCountdown()) return;
    if (left > 0) { k = (left - 1) / 60; if (k > 2) k = 2; p = 1 - (float)((left - 1) % 60 + 1) / 60.0f; }
    else if (go >= 0 && go < 0.9) { k = 3; p = (float)(go / 0.9); }
    else return;
    if (!g_cdTex[k]) CdMake(k); if (!g_cdTex[k]) return;
    if (k < 3) { float q = p < 0.22f ? p / 0.22f : 1; q = 1 - (1 - q) * (1 - q) * (1 - q);
        sc = p < 0.22f ? 2.6f + (1.0f - 2.6f) * q : (p > 0.8f ? 1 + (p - 0.8f) * 1.8f : 1 + 0.03f * sinf(p * 25));
        a = p < 0.12f ? p / 0.12f : (p > 0.8f ? 1 - (p - 0.8f) / 0.2f : 1); }
    else { sc = 1 + p * 0.9f; a = p < 0.5f ? 1 : 1 - (p - 0.5f) / 0.5f; }
    {   float hgt = fh * 0.30f * sc, wid = hgt * g_cdW[k] / g_cdH[k], cx = fw * 0.5f, cy = fh * 0.36f;
        if (!g_wxGlow) WxGlowMake();
        WxSpot(cx, cy, hgt * 0.9f, col[k][0], col[k][1], col[k][2], 0.35f * a, SDL_BLENDMODE_ADD);
        d.x = cx - wid / 2; d.y = cy - hgt / 2; d.w = wid; d.h = hgt;
        SDL_SetTextureColorModFloat(g_cdTex[k], col[k][0], col[k][1], col[k][2]); SDL_SetTextureAlphaModFloat(g_cdTex[k], a < 0 ? 0 : a);
        SDL_RenderTexture(g_ren, g_cdTex[k], NULL, &d); } }
__declspec(dllexport) void __stdcall RR_RaceCountdown(int left, const void *pal)
{   static int last;
    if (left <= 0 && last > 0) g_cdGoT = CdNow();
    g_cdLeft = left > 0 ? left : 0;
    g_cdPal = left > 0 ? (const PALETTEENTRY *)pal : NULL;
    last = left; }
