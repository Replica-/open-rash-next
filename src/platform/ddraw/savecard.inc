/* Game Mode page > Continue (included by rrddraw.c after savedlg.inc, musicbox.inc) - user 2026-12-23 "Continue" which just loads the last save ... when i highlight the
 * continue button could you show the save details ... top right".  RR_LastSave: the newest save's file (the auto saves too), for src\ui\game_mode.c; RR_SaveCard: its card
 * above the item (portrait, name, level, money, bike, the five races, when), drawn at the window's resolution from Present while Continue is highlighted. */
static SdEntry g_scE; static int g_scTexFor = -1; static SDL_Renderer *g_scRen; static SDL_Texture *g_scFace, *g_scTrack[5][2];
static int ScLast(SdEntry *out)
{   SdEntry *l = (SdEntry *)calloc(SD_MAX, sizeof *l), a; int i, n, have = 0; if (!l) return 0;
    n = SdList(l, SD_MAX);
    for (i = 0; i < n + 2; i++) { SdEntry *e = &l[i]; if (i >= n) { memset(&a, 0, sizeof a); strcpy(a.name, g_sdAuto[i - n]); SdRead(&a); e = &a; }
        if (!e->valid || e->chr < 1 || e->chr > 8) continue;
        if (!have || CompareFileTime(&e->ft, &out->ft) > 0) { *out = *e; have = 1; } }
    free(l); return have; }
/* 1 = there is a save: its full path in path (NULL: only asked) */
__declspec(dllexport) int __stdcall RR_LastSave(char *path, int n)
{   SdEntry e; char cwd[MAX_PATH]; int k; if (!ScLast(&e)) return 0; if (!path) return 1;
    if (!GetCurrentDirectoryA(sizeof cwd, cwd)) return 0;
    k = _snprintf(path, n, "%s\\saves\\%s.RRN", cwd, e.name); if (k < 0 || k >= n) return 0; return 1; }
__declspec(dllexport) void __stdcall RR_SaveCard(int on)
{   if (on && !g_scOn && !ScLast(&g_scE)) on = 0; g_scOn = on != 0; }

static SDL_Texture *ScTex(const char *path, int cx, int cy, int cw, int ch, int w, int h, int gain)
{   SdPic p; SDL_Texture *t = NULL; memset(&p, 0, sizeof p); SdLoadPic(&p, path, cx, cy, cw, ch, w, h, gain); if (!p.px) return NULL;
    if ((t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STATIC, w, h)) != NULL) { SDL_UpdateTexture(t, NULL, p.px, w * 2); SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR); }
    free(p.px); return t; }
static void ScDraw(void)
{   int ow = 0, oh = 0, lw = 0, lh = 0, k, c; SDL_RendererLogicalPresentation lm = SDL_LOGICAL_PRESENTATION_DISABLED; const SdEntry *e = &g_scE; char b[96], p[64]; float u, x, y, w, h; SDL_FRect d;
    const SDL_Color wht = { 240, 240, 245, 255 }, gry = { 175, 175, 200, 255 }, org = { 255, 170, 90, 255 }, grn = { 120, 235, 120, 255 }, dim = { 120, 120, 145, 255 };
    if (!g_scOn || g_modalSurf || !g_ren) return;
    c = e->chr - 1;
    if (g_scRen != g_ren) { g_scRen = g_ren; g_scFace = NULL; memset(g_scTrack, 0, sizeof g_scTrack); g_scTexFor = -1; }
    if (g_scTexFor != c) { static const short at[8][2] = { {40,0},{20,40},{20,20},{40,0},{240,0},{320,20},{240,30},{300,40} };   /* (as SdFace) */
        if (g_scFace) SDL_DestroyTexture(g_scFace); g_scTexFor = c; _snprintf(p, sizeof p, "Images\\Chars\\%s-N.RRI", g_sdChar[c]); p[sizeof p - 1] = 0; g_scFace = ScTex(p, at[c][0], at[c][1], 320, 320, 200, 200, 100); }
    SDL_GetRenderLogicalPresentation(g_ren, &lw, &lh, &lm);
    if (lm != SDL_LOGICAL_PRESENTATION_DISABLED) SDL_SetRenderLogicalPresentation(g_ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_GetCurrentRenderOutputSize(g_ren, &ow, &oh);
    if (ow > 0 && oh > 0) {
        u = oh / 480.0f; w = 212 * u; h = 172 * u; x = (ow - 640 * u) / 2 + 14 * u; if (x < 6 * u) x = 6 * u; y = 398.7f * u - h;   /* (right above the Continue item, the page's bottom left - user 2026-12-23; top right before) */
        HudPlate(x, y, w, h, 7 * u, (SDL_FColor){ 0.05f, 0.05f, 0.11f, 0.88f }, (SDL_FColor){ 1, 0.92f, 0.31f, 0.9f });
        HudText(x + 10 * u, y + 7 * u, SdIsAuto(e->name) ? "LAST SAVE - AUTO" : "LAST SAVE", (int)(12 * u), RR_FONT_IMPACT, org, 0);
        if (e->ft.dwLowDateTime || e->ft.dwHighDateTime) { SYSTEMTIME st, lt; static const char *const mon[12] = { "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec" };
            FileTimeToSystemTime(&e->ft, &st); SystemTimeToTzSpecificLocalTime(NULL, &st, &lt); _snprintf(b, sizeof b, "%d %s %d  %02d:%02d", lt.wDay, mon[(lt.wMonth + 11) % 12], lt.wYear, lt.wHour, lt.wMinute); b[sizeof b - 1] = 0;
            HudText(x + w - 10 * u, y + 8 * u, b, (int)(10 * u), RR_FONT_ARIAL, gry, 2); }
        d.x = x + 10 * u; d.y = y + 27 * u; d.w = d.h = 78 * u; if (g_scFace) SDL_RenderTexture(g_ren, g_scFace, NULL, &d);
        HudText(x + 97 * u, y + 26 * u, e->player[0] ? e->player : g_sdChar[c], (int)(19 * u), RR_FONT_IMPACT, wht, 0);
        _snprintf(b, sizeof b, "%s%sLevel %d", e->player[0] ? g_sdChar[c] : "", e->player[0] ? "  -  " : "", e->level + 1); b[sizeof b - 1] = 0; HudText(x + 97 * u, y + 50 * u, b, (int)(13 * u), RR_FONT_IMPACT, org, 0);
        {   char m[24]; int L, o = 0; _snprintf(m, sizeof m, "%u", e->cash); m[sizeof m - 1] = 0; L = (int)strlen(m); b[o++] = '$'; for (k = 0; k < L; k++) { b[o++] = m[k]; if (k < L - 1 && (L - 1 - k) % 3 == 0) b[o++] = ','; } b[o] = 0;
            HudText(x + 97 * u, y + 67 * u, b, (int)(16 * u), RR_FONT_IMPACT, grn, 0); }
        if (e->bike <= 14) { _snprintf(b, sizeof b, "%s %s", g_sdBike[e->bike][0], g_sdBike[e->bike][1]); b[sizeof b - 1] = 0; HudText(x + 97 * u, y + 91 * u, b, (int)(12 * u), RR_FONT_ARIAL, wht, 0); }
        for (k = 0; k < 5; k++) { int won = (e->won >> k) & 1; SDL_Texture **t = &g_scTrack[k][won]; float tx = x + (10 + k * 39) * u, ty = y + 114 * u, fr = won ? 1.6f * u : 0.8f * u;   /* the races qualified at this level bright, framed green */
            if (!*t) { _snprintf(p, sizeof p, "Images\\Postcard\\%s.RRI", g_sdTrack[k][0]); p[sizeof p - 1] = 0; *t = ScTex(p, 50, 15, 300, 280, 96, 90, won ? 110 : 30); }
            d.x = tx - fr; d.y = ty - fr; d.w = 36 * u + 2 * fr; d.h = 34 * u + 2 * fr; if (won) SDL_SetRenderDrawColor(g_ren, 110, 220, 110, 255); else SDL_SetRenderDrawColor(g_ren, 70, 70, 95, 255); SDL_RenderFillRect(g_ren, &d);
            d.x = tx; d.y = ty; d.w = 36 * u; d.h = 34 * u; if (*t) SDL_RenderTexture(g_ren, *t, NULL, &d);
            HudText(tx + 18 * u, ty + 37 * u, g_sdTrack[k][1], (int)(10 * u), RR_FONT_ARIAL, won ? grn : dim, 1); } }
    if (lm != SDL_LOGICAL_PRESENTATION_DISABLED) SDL_SetRenderLogicalPresentation(g_ren, lw, lh, lm); }
