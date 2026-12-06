/* ---- P in the game: a note for Claude (user, 2026-12-05 "When i push P can you send the image to annotation mode please make an annotation mode where you open the image
   and let me draw on it to send back to you").  The window as it is now is frozen under an overlay (the game waits: this runs in its frame); draw on it (Pen, Line,
   Arrow, Box, Circle; four colours; Undo, Clear), type the note, Send (or Ctrl+Enter): the picture drawn on - analysis\annotations\shots\<id>.png - and the note, with
   the track, the segment and the lateral position, go to the annotate server (scripts\annotate_server.ps1, http://127.0.0.1:8737 - as the Course Editor's Note tool,
   editor\courseedit.c NoteDraw), or straight into analysis\annotations\inbox.jsonl when it is not running.  Esc / Cancel: back to the game, nothing sent ---- */
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#define GN_PORT 8737
#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501   /* (commctrl.h's ECM_FIRST + 1) */
#endif
static HWND g_gnOvl, g_gnPanel, g_gnEd; static HDC g_gnDC, g_gnOrig, g_gnPrev; static HBITMAP g_gnBm, g_gnOrigBm, g_gnPrevBm; static HFONT g_gnFont;
static int g_gnShown; static int g_gnW, g_gnH, g_gnDraw, g_gnX, g_gnY, g_gnX0, g_gnY0, g_gnRes, g_gnTool = 3, g_gnCol; static char g_gnText[2048];
#define GN_UNDO 12
static HDC g_gnUndo[GN_UNDO]; static HBITMAP g_gnUndoBm[GN_UNDO]; static int g_gnNU;
static const COLORREF g_gnCols[4] = { RGB(255, 30, 30), RGB(255, 220, 0), RGB(0, 220, 255), RGB(255, 255, 255) };
static void GnShape(HDC d, int x0, int y0, int x1, int y1)
{   HPEN pn = CreatePen(PS_SOLID, 4, g_gnCols[g_gnCol]), op = (HPEN)SelectObject(d, pn); HBRUSH ob = (HBRUSH)SelectObject(d, GetStockObject(NULL_BRUSH));
    if (g_gnTool == 3) Rectangle(d, x0, y0, x1, y1);
    else if (g_gnTool == 4) Ellipse(d, x0, y0, x1, y1);
    else { MoveToEx(d, x0, y0, NULL); LineTo(d, x1, y1);
        if (g_gnTool == 2) { double dx = x1 - x0, dy = y1 - y0, l = sqrt(dx * dx + dy * dy); if (l > 1) { double ux = dx / l, uy = dy / l, hl = l < 60 ? l * 0.4 : 24;
            MoveToEx(d, x1, y1, NULL); LineTo(d, (int)(x1 - hl * (ux - 0.5 * uy)), (int)(y1 - hl * (uy + 0.5 * ux)));
            MoveToEx(d, x1, y1, NULL); LineTo(d, (int)(x1 - hl * (ux + 0.5 * uy)), (int)(y1 - hl * (uy - 0.5 * ux))); } } }
    SelectObject(d, ob); SelectObject(d, op); DeleteObject(pn); }
static void GnPush(void)
{   int i; HDC t; HBITMAP tb;
    if (g_gnNU == GN_UNDO) { t = g_gnUndo[0]; tb = g_gnUndoBm[0]; for (i = 1; i < GN_UNDO; i++) { g_gnUndo[i - 1] = g_gnUndo[i]; g_gnUndoBm[i - 1] = g_gnUndoBm[i]; } g_gnUndo[GN_UNDO - 1] = t; g_gnUndoBm[GN_UNDO - 1] = tb; g_gnNU--; }
    if (!g_gnUndo[g_gnNU]) { HDC sc = GetDC(NULL); g_gnUndo[g_gnNU] = CreateCompatibleDC(sc); g_gnUndoBm[g_gnNU] = CreateCompatibleBitmap(sc, g_gnW, g_gnH); ReleaseDC(NULL, sc); SelectObject(g_gnUndo[g_gnNU], g_gnUndoBm[g_gnNU]); }
    BitBlt(g_gnUndo[g_gnNU++], 0, 0, g_gnW, g_gnH, g_gnDC, 0, 0, SRCCOPY); }
static LRESULT CALLBACK GnProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; HDC d = BeginPaint(w, &ps); BitBlt(d, 0, 0, g_gnW, g_gnH, g_gnDC, 0, 0, SRCCOPY); EndPaint(w, &ps); return 0; }
    case WM_LBUTTONDOWN: GnPush(); g_gnDraw = 1; g_gnX = g_gnX0 = (short)LOWORD(lp); g_gnY = g_gnY0 = (short)HIWORD(lp); BitBlt(g_gnPrev, 0, 0, g_gnW, g_gnH, g_gnDC, 0, 0, SRCCOPY); SetCapture(w); return 0;
    case WM_MOUSEMOVE: if (g_gnDraw) { int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            if (g_gnTool == 0) { RECT r; HPEN pn = CreatePen(PS_SOLID, 4, g_gnCols[g_gnCol]), op = (HPEN)SelectObject(g_gnDC, pn);
                MoveToEx(g_gnDC, g_gnX, g_gnY, NULL); LineTo(g_gnDC, x, y); SelectObject(g_gnDC, op); DeleteObject(pn);
                r.left = (x < g_gnX ? x : g_gnX) - 4; r.right = (x > g_gnX ? x : g_gnX) + 4; r.top = (y < g_gnY ? y : g_gnY) - 4; r.bottom = (y > g_gnY ? y : g_gnY) + 4; InvalidateRect(w, &r, FALSE); }
            else { BitBlt(g_gnDC, 0, 0, g_gnW, g_gnH, g_gnPrev, 0, 0, SRCCOPY); GnShape(g_gnDC, g_gnX0, g_gnY0, x, y); InvalidateRect(w, NULL, FALSE); }
            g_gnX = x; g_gnY = y; } return 0;
    case WM_LBUTTONUP: if (g_gnDraw) { g_gnDraw = 0; ReleaseCapture(); } return 0;
    case WM_COMMAND: { int id = LOWORD(wp);
        if (id == IDOK) { GetWindowTextA(g_gnEd, g_gnText, sizeof g_gnText); g_gnRes = 1; return 0; }
        if (id == IDCANCEL) { g_gnRes = 2; return 0; }
        if (id == 102) { GnPush(); BitBlt(g_gnDC, 0, 0, g_gnW, g_gnH, g_gnOrig, 0, 0, SRCCOPY); InvalidateRect(g_gnOvl, NULL, FALSE); return 0; }
        if (id == 103) { if (g_gnNU > 0) { BitBlt(g_gnDC, 0, 0, g_gnW, g_gnH, g_gnUndo[--g_gnNU], 0, 0, SRCCOPY); InvalidateRect(g_gnOvl, NULL, FALSE); } return 0; }
        if (id >= 110 && id <= 114) { g_gnTool = id - 110; return 0; }
        if (id >= 120 && id <= 123) { g_gnCol = id - 120; return 0; }
        break; }
    case WM_CLOSE: g_gnRes = 2; return 0; }
    return DefWindowProcA(w, m, wp, lp); }
static LRESULT CALLBACK GnPanelProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   if (m == WM_COMMAND) return GnProc(g_gnOvl, m, wp, lp);
    if (m == WM_CLOSE) { g_gnRes = 2; return 0; }
    return DefWindowProcA(w, m, wp, lp); }
static HWND GnCtl(const char *cls, const char *txt, DWORD st, int x, int y, int w, int h, int id)
{   HWND c = CreateWindowExA(!strcmp(cls, "EDIT") ? WS_EX_CLIENTEDGE : 0, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, w, h, g_gnPanel, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)g_gnFont, 0); return c; }
static void GnJson(char *o, size_t n, const char *t)   /* t as a JSON string (quoted) */
{   size_t j = 0; if (n < 3) return; o[j++] = '"';
    for (; *t && j + 7 < n; t++) { unsigned char c = (unsigned char)*t;
        if (c == '"' || c == '\\') { o[j++] = '\\'; o[j++] = (char)c; } else if (c == '\n') { o[j++] = '\\'; o[j++] = 'n'; } else if (c == '\r') continue;
        else if (c < 0x20 || c >= 0x80) j += sprintf(o + j, "\\u%04x", c); else o[j++] = (char)c; }
    o[j++] = '"'; o[j] = 0; }
static int GnPost(const char *json)
{   HINTERNET hs = WinHttpOpen(L"OpenRash", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), hc = NULL, hr = NULL; DWORD st = 0, sz = sizeof st, n = (DWORD)strlen(json); int ok = 0;
    if (hs) { WinHttpSetTimeouts(hs, 800, 800, 1500, 1500); hc = WinHttpConnect(hs, L"127.0.0.1", GN_PORT, 0); }
    if (hc) hr = WinHttpOpenRequest(hc, L"POST", L"/note", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (hr && WinHttpSendRequest(hr, L"Content-Type: application/json\r\n", (DWORD)-1, (LPVOID)json, n, n, 0) && WinHttpReceiveResponse(hr, NULL)
        && WinHttpQueryHeaders(hr, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sz, WINHTTP_NO_HEADER_INDEX)) ok = st == 200;
    if (hr) WinHttpCloseHandle(hr); if (hc) WinHttpCloseHandle(hc); if (hs) WinHttpCloseHandle(hs);
    return ok; }
static void GameNote(const DWORD *px, int w, int h)   /* the overlay over the game window (px: what it shows, w x h ARGB), then the note sent */
{   static int reg; static const char *const tn[5] = { "Pen", "Line", "Arrow", "Box", "Circle" }, *const cn[4] = { "Red", "Yellow", "Cyan", "White" };
    HINSTANCE in = GetModuleHandleA(NULL); RECT cr; POINT o = { 0, 0 }; HDC sc; MSG msg; BITMAPINFO bi; int i, relMouse = 0; RECT clip; BOOL hadClip;
    LARGE_INTEGER qa, qb;
    if (!g_hwnd || g_gnOvl) return;
    QueryPerformanceCounter(&qa);   /* (the time the note is open: the race stands still - RR_TakePaused, mainloop.c) */
    if (!reg) { WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.hInstance = in; wc.hCursor = LoadCursor(NULL, IDC_CROSS); wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); wc.lpfnWndProc = GnProc; wc.lpszClassName = "RRNoteOverlay"; RegisterClassA(&wc);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpfnWndProc = GnPanelProc; wc.lpszClassName = "RRNotePanel"; RegisterClassA(&wc); reg = 1;
        g_gnFont = CreateFontA(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI"); }
    GetClientRect(g_hwnd, &cr); ClientToScreen(g_hwnd, &o);
    g_gnW = w; g_gnH = h;
    sc = GetDC(NULL); g_gnDC = CreateCompatibleDC(sc); g_gnOrig = CreateCompatibleDC(sc); g_gnPrev = CreateCompatibleDC(sc);
    g_gnBm = CreateCompatibleBitmap(sc, w, h); g_gnOrigBm = CreateCompatibleBitmap(sc, w, h); g_gnPrevBm = CreateCompatibleBitmap(sc, w, h); ReleaseDC(NULL, sc);
    SelectObject(g_gnDC, g_gnBm); SelectObject(g_gnOrig, g_gnOrigBm); SelectObject(g_gnPrev, g_gnPrevBm);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    {   DWORD *cp = (DWORD *)malloc((size_t)w * h * 4); const DWORD *src = px;   /* (the read-back's see-through pixels - the clouds: alpha < 255, colour premultiplied - over white, as the window shows them) */
        if (cp) { for (i = 0; i < w * h; i++) { DWORD p = px[i], a = p >> 24, r, g, b; if (a == 255) { cp[i] = p; continue; }
                r = ((p >> 16) & 255) + (255 - a); g = ((p >> 8) & 255) + (255 - a); b = (p & 255) + (255 - a); cp[i] = 0xFF000000u | ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b); }
            src = cp; }
        SetDIBitsToDevice(g_gnOrig, 0, 0, w, h, 0, 0, 0, h, src, &bi, DIB_RGB_COLORS); free(cp); }
    BitBlt(g_gnDC, 0, 0, w, h, g_gnOrig, 0, 0, SRCCOPY);
    g_gnRes = 0; g_gnDraw = 0; g_gnText[0] = 0; g_gnNU = 0;
    hadClip = GetClipCursor(&clip); ClipCursor(NULL);   /* (the game's mouse: free to draw) */
    if (g_win && SDL_GetWindowRelativeMouseMode(g_win)) { relMouse = 1; SDL_SetWindowRelativeMouseMode(g_win, false); }
    {   int k = 0; while (ShowCursor(TRUE) < 0) k++; g_gnShown = k + 1; }
    g_gnOvl = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "RRNoteOverlay", "Note", WS_POPUP | WS_VISIBLE, o.x, o.y, cr.right > 0 ? cr.right : w, cr.bottom > 0 ? cr.bottom : h, g_hwnd, NULL, in, NULL);
    g_gnPanel = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "RRNotePanel", "Note for Claude", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, o.x + (cr.right > 400 ? cr.right - 400 : 0), o.y + 60, 380, 330, g_gnOvl, NULL, in, NULL);
    for (i = 0; i < 5; i++) GnCtl("BUTTON", tn[i], BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i == 0 ? WS_GROUP : 0), 8 + i * 72, 8, 68, 28, 110 + i);
    for (i = 0; i < 4; i++) GnCtl("BUTTON", cn[i], BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i == 0 ? WS_GROUP : 0), 8 + i * 72, 40, 68, 26, 120 + i);
    g_gnTool = 3; CheckDlgButton(g_gnPanel, 110 + g_gnTool, BST_CHECKED); CheckDlgButton(g_gnPanel, 120 + g_gnCol, BST_CHECKED);   /* (Box first, as the editor's Note) */
    GnCtl("BUTTON", "Undo", 0, 8, 72, 80, 26, 103); GnCtl("BUTTON", "Clear drawing", 0, 92, 72, 110, 26, 102);
    g_gnEd = GnCtl("EDIT", "", WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_TABSTOP, 8, 106, 356, 140, 100);
    SendMessageA(g_gnEd, EM_SETCUEBANNER, TRUE, (LPARAM)L"Your note for Claude (Ctrl+Enter sends, Esc cancels)");
    GnCtl("BUTTON", "Send to Claude", BS_DEFPUSHBUTTON, 8, 254, 140, 30, IDOK); GnCtl("BUTTON", "Cancel", 0, 284, 254, 80, 30, IDCANCEL);
    if (getenv("RR_TESTNOTE")) { int tl; for (tl = 0; tl < 5; tl++) { g_gnTool = tl; GnShape(g_gnDC, 60 + tl * 140, h / 3, 160 + tl * 140, h / 3 + 90); } g_gnTool = 3;   /* (test: each tool, the text, sent) */
        strncpy(g_gnText, getenv("RR_TESTNOTE"), sizeof g_gnText - 1); g_gnRes = 1; }
    else { SetForegroundWindow(g_gnPanel); SetFocus(g_gnEd); }
    while (!g_gnRes && GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) { g_gnRes = 2; break; }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && msg.hwnd == g_gnEd && GetKeyState(VK_CONTROL) < 0) { GetWindowTextA(g_gnEd, g_gnText, sizeof g_gnText); g_gnRes = 1; break; }
        if (msg.hwnd == g_hwnd || IsChild(g_hwnd, msg.hwnd)) { if (msg.message >= WM_KEYFIRST && msg.message <= WM_MOUSELAST) continue; }   /* (the game's own window: no input while the note is open) */
        TranslateMessage(&msg); DispatchMessageA(&msg); }
    DestroyWindow(g_gnPanel); g_gnPanel = NULL; DestroyWindow(g_gnOvl); g_gnOvl = NULL;
    for (i = 0; i < GN_UNDO; i++) if (g_gnUndo[i]) { DeleteDC(g_gnUndo[i]); DeleteObject(g_gnUndoBm[i]); g_gnUndo[i] = NULL; g_gnUndoBm[i] = NULL; }
    if (g_gnRes == 1 && !g_gnText[0]) g_gnRes = 2;
    if (g_gnRes == 1) {   /* the note: the picture drawn on, the place, the text */
        char cwd[MAX_PATH], dir[MAX_PATH + 40], shot[MAX_PATH + 120], name[64], txt[4300], *js; SYSTEMTIME t; DWORD *out = (DWORD *)malloc((size_t)w * h * 4); SDL_Surface *s; int ok = 0, road = g_posRoad ? *g_posRoad : 0;
        GetCurrentDirectoryA(sizeof cwd, cwd); GetLocalTime(&t);
        sprintf(name, "game_%04d%02d%02d_%02d%02d%02d_%03d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        sprintf(dir, "%s\\..\\analysis\\annotations", cwd); CreateDirectoryA(dir, NULL); sprintf(shot, "%s\\shots", dir); CreateDirectoryA(shot, NULL); sprintf(shot, "%s\\shots\\%s.png", dir, name);
        if (out && GetDIBits(g_gnDC, g_gnBm, 0, h, out, &bi, DIB_RGB_COLORS)) { for (i = 0; i < w * h; i++) out[i] |= 0xFF000000u;
            if ((s = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_ARGB8888, out, w * 4)) != NULL) { ok = SDL_SavePNG(s, shot); SDL_DestroySurface(s); } }
        free(out);
        GnJson(txt, sizeof txt, g_gnText);
        if ((js = (char *)malloc(8192)) != NULL) { FILE *f;
            sprintf(js, "{\"id\":\"%s\",\"time\":\"%04d-%02d-%02d %02d:%02d:%02d\",\"kind\":\"game\",\"track\":%d,\"level\":0,\"piece\":%d,\"half\":0,\"side\":\"\",\"cell\":\"\","
                        "\"camera\":{\"s\":%d.%02d,\"u\":%d,\"yaw\":0,\"pitch\":0,\"dist\":0},\"edited\":0,\"shot\":\"%s%s%s\",\"text\":%s,\"state\":\"new\"}",
                    name, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, g_posTrack ? *g_posTrack : 0, road >> 8, road >> 8, (road & 255) * 100 / 256, g_posLat ? *g_posLat : 0,
                    ok ? "shots/" : "", ok ? name : "", ok ? ".png" : "", txt);
            if (GnPost(js)) LOG("game note sent: %s", name);
            else { char ib[MAX_PATH + 60]; sprintf(ib, "%s\\inbox.jsonl", dir); if ((f = fopen(ib, "ab")) != NULL) { fprintf(f, "%s\n", js); fclose(f); LOG("game note written to %s", ib); } }
            free(js); } }
    DeleteDC(g_gnDC); DeleteDC(g_gnOrig); DeleteDC(g_gnPrev); DeleteObject(g_gnBm); DeleteObject(g_gnOrigBm); DeleteObject(g_gnPrevBm);
    while (g_gnShown > 0) { ShowCursor(FALSE); g_gnShown--; }   /* (the cursor as the game had it) */
    if (relMouse) SDL_SetWindowRelativeMouseMode(g_win, true);
    if (hadClip) ClipCursor(&clip);
    SetForegroundWindow(g_hwnd);
    QueryPerformanceCounter(&qb); g_pausedQpc += qb.QuadPart - qa.QuadPart; }
