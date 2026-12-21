/* setup.inc - first-run setup (user 2026-12-22: "make an installer if it hasnt seen the game before 1. roadrash original install directory (Default to
 * steam directory if its there) 2. HD asset folder is mandatory").
 *
 * The game's folder is its working directory (the data folder: DATA, IMAGES, TEXT, VIDEO, AUDIO from the original game; mod, mods, VIDEO_UP, fonts,
 * world3d from the HD pack).  RR_FirstRunSetup is called by the exe before it reads any game file (system\shutdown.c rr_WinMainLoop).  When the folder
 * already has both halves (a release folder, this repo's data folder, every test) it does nothing.  Otherwise it asks for two folders:
 *   1. the original Road Rash install - must hold DATA\GLOBAL.RSC, TEXT\ENU.DLL and IMAGES (or one folder below it does, e.g. ROADRASH); the box starts
 *      at Steam's steamapps\common\RoadRash (any Steam library, from libraryfolders.vdf) when that folder exists;
 *   2. the HD asset folder (mandatory) - its tree is laid out like the game folder and must hold mod\hdrider (or one folder below it does, e.g. data);
 * then copies both into the game folder (original first, then the HD pack over it; files already there at the same size are skipped, so running it
 * again is cheap; no .exe from the original, no cache / saves / screenshots / logs from the pack) and writes setup.ini (the two folders, the next
 * defaults).  Cancel = the game quits.  RR_SETUP=1 shows it even when nothing is missing; quiet runs (RR_HEADLESS) never show it. */
#include <shobjidl.h>

static int SuIsDir(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
static int SuHas(const char *dir, const char *rel, int wantDir)
{   char p[MAX_PATH * 2]; DWORD a; _snprintf(p, sizeof p, "%s\\%s", dir, rel); p[sizeof p - 1] = 0; a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && (wantDir ? (a & FILE_ATTRIBUTE_DIRECTORY) != 0 : (a & FILE_ATTRIBUTE_DIRECTORY) == 0); }
static int SuOrigOk(const char *d) { return SuHas(d, "DATA\\GLOBAL.RSC", 0) && SuHas(d, "TEXT\\ENU.DLL", 0) && SuHas(d, "IMAGES", 1); }
static int SuHdOk(const char *d) { return SuHas(d, "mod\\hdrider", 1); }

static void SuTrim(char *d)   /* no quotes, blanks or trailing backslash ("C:\" keeps its one) */
{   int n; char *s = d; while (*s == ' ' || *s == '"') s++; if (s != d) memmove(d, s, strlen(s) + 1);
    n = (int)strlen(d); while (n > 0 && (d[n-1] == ' ' || d[n-1] == '"' || ((d[n-1] == '\\' || d[n-1] == '/') && n > 3))) d[--n] = 0; }

/* d itself, else the one folder right below it that passes ok(): written back into d.  1 = found */
static int SuResolve(char *d, int (*ok)(const char *))
{   WIN32_FIND_DATAA fd; HANDLE h; char pat[MAX_PATH * 2], sub[MAX_PATH * 2]; int r = 0;
    SuTrim(d); if (!d[0]) return 0; if (ok(d)) return 1;
    _snprintf(pat, sizeof pat, "%s\\*", d); pat[sizeof pat - 1] = 0;
    h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) return 0;
    do { if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
            _snprintf(sub, sizeof sub, "%s\\%s", d, fd.cFileName); sub[sizeof sub - 1] = 0;
            if (strlen(sub) < MAX_PATH && ok(sub)) { strcpy(d, sub); r = 1; break; } } } while (FindNextFileA(h, &fd));
    FindClose(h); return r; }

/* Steam's Road Rash folder: steamapps\common\<a folder whose name, without blanks, contains "roadrash"> in any Steam library.  One that holds the game
 * wins; else the first that exists (the user's Steam copy may be only a save folder - the box still starts there, as asked).  1 = found */
static int SuSteamFolder(char *out)
{   char steam[MAX_PATH] = "", libs[16][MAX_PATH], line[1024], vdf[MAX_PATH * 2]; DWORD n = sizeof steam; HKEY k; FILE *f; int nl = 0, i, found = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "SteamPath", NULL, NULL, (BYTE *)steam, &n) != ERROR_SUCCESS) steam[0] = 0; RegCloseKey(k); }
    if (!steam[0] && RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Valve\\Steam", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        n = sizeof steam; if (RegQueryValueExA(k, "InstallPath", NULL, NULL, (BYTE *)steam, &n) != ERROR_SUCCESS) steam[0] = 0; RegCloseKey(k); }
    steam[sizeof steam - 1] = 0; if (!steam[0]) return 0;
    for (i = 0; steam[i]; i++) if (steam[i] == '/') steam[i] = '\\';
    strcpy(libs[nl++], steam);
    _snprintf(vdf, sizeof vdf, "%s\\steamapps\\libraryfolders.vdf", steam); vdf[sizeof vdf - 1] = 0;
    if ((f = fopen(vdf, "r")) != NULL) {
        while (nl < 16 && fgets(line, sizeof line, f)) { char *p = strstr(line, "\"path\""), *q, *d; if (!p) continue;
            p = strchr(p + 6, '"'); if (!p) continue; p++; q = strrchr(p, '"'); if (!q || q <= p) continue; *q = 0;
            d = libs[nl]; while (*p && d < libs[nl] + MAX_PATH - 1) { if (p[0] == '\\' && p[1] == '\\') p++; *d++ = *p++; } *d = 0;
            for (i = 0; i < nl && _stricmp(libs[i], libs[nl]); i++) ;
            if (i == nl) nl++; }
        fclose(f); }
    for (i = 0; i < nl && found < 2; i++) { WIN32_FIND_DATAA fd; HANDLE h; char pat[MAX_PATH * 2], cand[MAX_PATH * 2];
        _snprintf(pat, sizeof pat, "%s\\steamapps\\common\\*", libs[i]); pat[sizeof pat - 1] = 0;
        h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) continue;
        do { char nm[MAX_PATH], *s, *d = nm; if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
            for (s = fd.cFileName; *s; s++) if (*s != ' ' && *s != '_' && *s != '-') *d++ = (char)tolower((unsigned char)*s); *d = 0;
            if (!strstr(nm, "roadrash")) continue;
            _snprintf(cand, sizeof cand, "%s\\steamapps\\common\\%s", libs[i], fd.cFileName); cand[sizeof cand - 1] = 0;
            if (strlen(cand) >= MAX_PATH) continue;
            { char t[MAX_PATH]; strcpy(t, cand); if (SuResolve(t, SuOrigOk)) { strcpy(out, t); found = 2; break; } }
            if (!found) { strcpy(out, cand); found = 1; } } while (FindNextFileA(h, &fd));
        FindClose(h); }
    return found > 0; }

/* ---- the copy ---- */
typedef struct { char *src, *dst; unsigned __int64 size; } SuFile;
static SuFile *g_suF; static int g_suN, g_suCap, g_suDirs;
static volatile LONG g_suDone, g_suCancel, g_suAt; static volatile __int64 g_suBytes; static unsigned __int64 g_suTotal; static char g_suErr[MAX_PATH * 2 + 64];
static char g_suGame[MAX_PATH];

static char *SuDup(const char *s) { size_t n = strlen(s) + 1; char *d = (char *)malloc(n); if (d) memcpy(d, s, n); return d; }
static int SuSkipName(const char *nm, int isDir, int orig)
{   const char *x = strrchr(nm, '.');
    if (isDir) return !orig && (!_stricmp(nm, "cache") || !_stricmp(nm, "saves") || !_stricmp(nm, "screenshots"));
    if (x && !_stricmp(x, ".exe")) return 1;   /* the original's ROADRASH.EXE / a pack's OpenRash.exe: the game folder has its own */
    if (orig) return 0;
    return (x && (!_stricmp(x, ".log") || !_stricmp(x, ".tmp") || !_stricmp(x, ".dmp"))) || !_strnicmp(nm, "crash", 5) || !_stricmp(nm, "video.ini") ||
           !_stricmp(nm, "RoadRash.cfg") || !_stricmp(nm, "setup.ini") || !_stricmp(nm, "rrddraw.dll") || !_stricmp(nm, "rrdsound.dll") ||
           !_stricmp(nm, "SDL3.dll") || !_stricmp(nm, "rr_d3dcompiler_47.dll"); }
/* every file under src (into dst), skipping what the game folder already has at the same size; folders are made as they are met */
static int SuWalk(const char *src, const char *dst, int orig)
{   WIN32_FIND_DATAA fd; HANDLE h; char pat[MAX_PATH * 2], s[MAX_PATH * 2], d[MAX_PATH * 2];
    _snprintf(pat, sizeof pat, "%s\\*", src); pat[sizeof pat - 1] = 0;
    h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) return 1;
    do { int isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0; WIN32_FILE_ATTRIBUTE_DATA have;
        if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;   /* no junctions / links (analysis\data_* point back into data) */
        if (SuSkipName(fd.cFileName, isDir, orig)) continue;
        _snprintf(s, sizeof s, "%s\\%s", src, fd.cFileName); s[sizeof s - 1] = 0; _snprintf(d, sizeof d, "%s\\%s", dst, fd.cFileName); d[sizeof d - 1] = 0;
        if (strlen(s) >= MAX_PATH || strlen(d) >= MAX_PATH) continue;
        if (isDir) { if (!SuIsDir(d)) { CreateDirectoryA(d, NULL); g_suDirs++; } if (!SuWalk(s, d, orig)) { FindClose(h); return 0; } continue; }
        { unsigned __int64 sz = ((unsigned __int64)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
          if (GetFileAttributesExA(d, GetFileExInfoStandard, &have) && !(have.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
              (((unsigned __int64)have.nFileSizeHigh << 32) | have.nFileSizeLow) == sz) continue;
          if (g_suN == g_suCap) { int nc = g_suCap ? g_suCap * 2 : 1024; SuFile *nf = (SuFile *)realloc(g_suF, nc * sizeof *nf); if (!nf) { FindClose(h); return 0; } g_suF = nf; g_suCap = nc; }
          g_suF[g_suN].src = SuDup(s); g_suF[g_suN].dst = SuDup(d); g_suF[g_suN].size = sz; g_suTotal += sz; g_suN++; } } while (FindNextFileA(h, &fd));
    FindClose(h); return 1; }
static int SuSame(const char *a, const char *b)
{   char fa[MAX_PATH], fb[MAX_PATH]; if (!GetFullPathNameA(a, MAX_PATH, fa, NULL) || !GetFullPathNameA(b, MAX_PATH, fb, NULL)) return 0; SuTrim(fa); SuTrim(fb); return !_stricmp(fa, fb); }
static DWORD CALLBACK SuCopyProgress(LARGE_INTEGER total, LARGE_INTEGER done, LARGE_INTEGER sTot, LARGE_INTEGER sDone, DWORD sn, DWORD why, HANDLE a, HANDLE b, LPVOID base)
{   (void)total; (void)sTot; (void)sDone; (void)sn; (void)why; (void)a; (void)b;
    g_suBytes = *(__int64 *)base + done.QuadPart; return g_suCancel ? PROGRESS_CANCEL : PROGRESS_CONTINUE; }
static DWORD WINAPI SuCopyThread(LPVOID unused)
{   int i; __int64 base = 0; (void)unused;
    for (i = 0; i < g_suN && !g_suCancel; i++) { BOOL cancel = FALSE; g_suAt = i;
        SetFileAttributesA(g_suF[i].dst, FILE_ATTRIBUTE_NORMAL);   /* (a read-only copy from a CD would block the next run) */
        if (!CopyFileExA(g_suF[i].src, g_suF[i].dst, SuCopyProgress, &base, &cancel, 0)) {
            if (!g_suCancel) _snprintf(g_suErr, sizeof g_suErr - 1, "Could not copy\n%s\n(error %lu)", g_suF[i].src, GetLastError());
            break; }
        SetFileAttributesA(g_suF[i].dst, FILE_ATTRIBUTE_NORMAL);
        base += (__int64)g_suF[i].size; g_suBytes = base; }
    g_suAt = i; InterlockedExchange(&g_suDone, 1); return 0; }

/* ---- the window ---- */
enum { SU_ORIG = 101, SU_ORIGB, SU_HD, SU_HDB, SU_GO, SU_CANCEL, SU_STATUS };
static HWND g_suWnd; static int g_suResult = -1, g_suCopying; static HFONT g_suFont, g_suBold;

static int SuPickFolder(HWND owner, char *path, const char *title)   /* the Windows folder picker (IFileOpenDialog, folders only), starting at path */
{   IFileOpenDialog *dlg = NULL; IShellItem *it = NULL; HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); int ok = 0; WCHAR w[MAX_PATH];
    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&dlg))) {
        DWORD o = 0; IFileOpenDialog_GetOptions(dlg, &o); IFileOpenDialog_SetOptions(dlg, o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        MultiByteToWideChar(CP_ACP, 0, title, -1, w, MAX_PATH); IFileOpenDialog_SetTitle(dlg, w);
        if (path[0] && SuIsDir(path)) { IShellItem *start = NULL; MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH);
            if (SUCCEEDED(SHCreateItemFromParsingName(w, NULL, &IID_IShellItem, (void **)&start))) { IFileOpenDialog_SetFolder(dlg, start); IShellItem_Release(start); } }
        if (SUCCEEDED(IFileOpenDialog_Show(dlg, owner)) && SUCCEEDED(IFileOpenDialog_GetResult(dlg, &it))) { WCHAR *fs = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &fs)) && fs) {
                ok = WideCharToMultiByte(CP_ACP, 0, fs, -1, path, MAX_PATH, NULL, NULL) > 0; CoTaskMemFree(fs); }
            IShellItem_Release(it); }
        IFileOpenDialog_Release(dlg); }
    if (SUCCEEDED(co)) CoUninitialize();
    return ok; }

static void SuStatus(const char *t) { SetDlgItemTextA(g_suWnd, SU_STATUS, t); }
static void SuEnable(int on) { int id; for (id = SU_ORIG; id <= SU_GO; id++) EnableWindow(GetDlgItem(g_suWnd, id), on); }

static void SuStart(HWND w)
{   char o[MAX_PATH], hd[MAX_PATH], msg[MAX_PATH * 3];
    GetDlgItemTextA(w, SU_ORIG, o, MAX_PATH); GetDlgItemTextA(w, SU_HD, hd, MAX_PATH);
    if (!SuResolve(o, SuOrigOk)) { _snprintf(msg, sizeof msg - 1, "That is not a Road Rash install:\n%s\n\nPick the folder that holds the original game's DATA, IMAGES and TEXT folders (DATA\\GLOBAL.RSC, TEXT\\ENU.DLL).", o[0] ? o : "(no folder)"); msg[sizeof msg - 1] = 0;
        MessageBoxA(w, msg, "Road Rash setup", MB_OK | MB_ICONWARNING); SetFocus(GetDlgItem(w, SU_ORIG)); return; }
    if (!SuResolve(hd, SuHdOk)) { _snprintf(msg, sizeof msg - 1, "The HD asset folder is needed - that folder has no HD assets:\n%s\n\nPick the HD asset folder (it holds mod\\hdrider).", hd[0] ? hd : "(no folder)"); msg[sizeof msg - 1] = 0;
        MessageBoxA(w, msg, "Road Rash setup", MB_OK | MB_ICONWARNING); SetFocus(GetDlgItem(w, SU_HD)); return; }
    SetDlgItemTextA(w, SU_ORIG, o); SetDlgItemTextA(w, SU_HD, hd);
    SuEnable(0); SuStatus("Looking at the files...");
    g_suN = 0; g_suTotal = 0; g_suBytes = 0; g_suDone = 0; g_suCancel = 0; g_suErr[0] = 0;
    if ((!SuSame(o, g_suGame) && !SuWalk(o, g_suGame, 1)) || (!SuSame(hd, g_suGame) && !SuWalk(hd, g_suGame, 0))) {
        MessageBoxA(w, "Out of memory while listing the files.", "Road Rash setup", MB_OK | MB_ICONERROR); SuEnable(1); return; }
    WritePrivateProfileStringA("setup", "roadrash", o, ".\\setup.ini"); WritePrivateProfileStringA("setup", "hdassets", hd, ".\\setup.ini");
    LOG("setup: %s + %s -> %s: %d files, %.1f MB to copy, %d folders made", o, hd, g_suGame, g_suN, g_suTotal / 1048576.0, g_suDirs);
    g_suCopying = 1; CloseHandle(CreateThread(NULL, 0, SuCopyThread, NULL, 0, NULL)); SetTimer(w, 1, 100, NULL); }

static LRESULT CALLBACK SuProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{   switch (m) {
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case SU_ORIGB: case SU_HDB: { char p[MAX_PATH]; int id = LOWORD(wp) == SU_ORIGB ? SU_ORIG : SU_HD; GetDlgItemTextA(w, id, p, MAX_PATH); SuTrim(p);
            if (SuPickFolder(w, p, id == SU_ORIG ? "The original Road Rash install folder" : "The HD asset folder")) SetDlgItemTextA(w, id, p); return 0; }
        case SU_GO: if (!g_suCopying) SuStart(w); return 0;
        case SU_CANCEL: if (g_suCopying) { InterlockedExchange(&g_suCancel, 1); SuStatus("Stopping..."); } else { g_suResult = 0; DestroyWindow(w); } return 0; }
        break;
    case WM_TIMER: {
        char t[256]; int at = g_suAt; if (at > g_suN) at = g_suN;
        _snprintf(t, sizeof t - 1, "Copying: %d of %d files, %.2f of %.2f GB", at, g_suN, g_suBytes / 1073741824.0, g_suTotal / 1073741824.0); t[sizeof t - 1] = 0; SuStatus(t);
        if (g_suDone) { KillTimer(w, 1); g_suCopying = 0;
            if (g_suErr[0]) { LOG("setup: %s", g_suErr); MessageBoxA(w, g_suErr, "Road Rash setup", MB_OK | MB_ICONERROR); SuEnable(1); SuStatus("Copy failed - fix it and press Install again (files already copied are kept)."); }
            else if (g_suCancel) { LOG("setup: cancelled after %d of %d files", at, g_suN); g_suResult = 0; DestroyWindow(w); }
            else if (!SuOrigOk(g_suGame) || !SuHdOk(g_suGame)) { MessageBoxA(w, "The copy finished but the game folder is still missing files.", "Road Rash setup", MB_OK | MB_ICONERROR); SuEnable(1); }
            else { LOG("setup: done, %d files", g_suN); g_suResult = 1; DestroyWindow(w); } }
        return 0; }
    case WM_CTLCOLORSTATIC: SetBkMode((HDC)wp, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_CLOSE: SendMessageA(w, WM_COMMAND, SU_CANCEL, 0); return 0;
    case WM_DESTROY: if (g_suResult < 0) g_suResult = 0; return 0; }
    return DefWindowProcA(w, m, wp, lp); }

static HWND SuCtl(HWND p, const char *cls, const char *txt, DWORD st, int x, int y, int cx, int cy, int id, HFONT f)
{   HWND h = CreateWindowExA(!strcmp(cls, "EDIT") ? WS_EX_CLIENTEDGE : 0, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, cx, cy, p, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
    SendMessageA(h, WM_SETFONT, (WPARAM)f, TRUE); return h; }

__declspec(dllexport) int __stdcall RR_FirstRunSetup(void)
{   char force[8] = "", hl[8] = "", o[MAX_PATH] = "", hd[MAX_PATH] = "", gp[MAX_PATH]; WNDCLASSA wc; NONCLIENTMETRICSA nm; HDC dc; int dpi, W, H, s, y; RECT r; MSG msg;
    GetCurrentDirectoryA(MAX_PATH, g_suGame); SuTrim(g_suGame);
    GetEnvironmentVariableA("RR_SETUP", force, sizeof force); GetEnvironmentVariableA("RR_HEADLESS", hl, sizeof hl);
    if (GetEnvironmentVariableA("RR_SETUP_FROM", gp, sizeof gp) > 0) {   /* unattended: RR_SETUP_FROM=<original folder>|<HD asset folder> (tests, scripts) - no window */
        char *bar = strchr(gp, '|'); int ok;
        if (!bar) { LOG("setup: RR_SETUP_FROM needs <original folder>|<HD asset folder>"); return 0; }
        *bar = 0; lstrcpynA(o, gp, MAX_PATH); lstrcpynA(hd, bar + 1, MAX_PATH);
        if (!SuResolve(o, SuOrigOk) || !SuResolve(hd, SuHdOk)) { LOG("setup: unattended - %s is not usable", !SuOrigOk(o) ? "the original folder" : "the HD asset folder"); return 0; }
        g_suN = 0; g_suTotal = 0; g_suBytes = 0; g_suDone = 0; g_suCancel = 0; g_suErr[0] = 0;
        if ((!SuSame(o, g_suGame) && !SuWalk(o, g_suGame, 1)) || (!SuSame(hd, g_suGame) && !SuWalk(hd, g_suGame, 0))) return 0;
        LOG("setup: unattended %s + %s -> %s: %d files, %.1f MB", o, hd, g_suGame, g_suN, g_suTotal / 1048576.0);
        SuCopyThread(NULL);
        ok = !g_suErr[0] && SuOrigOk(g_suGame) && SuHdOk(g_suGame);
        if (ok) { WritePrivateProfileStringA("setup", "roadrash", o, ".\\setup.ini"); WritePrivateProfileStringA("setup", "hdassets", hd, ".\\setup.ini"); }
        LOG("setup: unattended %s (%s)", ok ? "done" : "FAILED", g_suErr[0] ? g_suErr : "-");
        { int i; for (i = 0; i < g_suN; i++) { free(g_suF[i].src); free(g_suF[i].dst); } free(g_suF); g_suF = NULL; g_suN = g_suCap = 0; }
        return ok; }
    if (force[0] != '1' && SuOrigOk(g_suGame) && SuHdOk(g_suGame)) return 1;   /* seen before: both halves are here */
    GetPrivateProfileStringA("setup", "roadrash", "", o, MAX_PATH, ".\\setup.ini"); GetPrivateProfileStringA("setup", "hdassets", "", hd, MAX_PATH, ".\\setup.ini");
    if (!o[0]) SuSteamFolder(o);   /* default: Steam's Road Rash folder, when there is one */
    if (hl[0] && hl[0] != '0') { LOG("setup: the game folder %s is missing the %s - quiet run, no setup (the box would start at \"%s\")", g_suGame, !SuOrigOk(g_suGame) ? "original game files" : "HD assets", o); return 1; }
    LOG("setup: shown for %s (original files %s, HD assets %s; starts at \"%s\")", g_suGame, SuOrigOk(g_suGame) ? "there" : "missing", SuHdOk(g_suGame) ? "there" : "missing", o);
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = SuProc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "RRSetup"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW); wc.hIcon = LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1)); RegisterClassA(&wc);
    dc = GetDC(NULL); dpi = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc); s = dpi ? dpi : 96;
#define SU(v) MulDiv(v, s, 96)
    memset(&nm, 0, sizeof nm); nm.cbSize = sizeof nm; SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof nm, &nm, 0);
    g_suFont = CreateFontIndirectA(&nm.lfMessageFont); nm.lfMessageFont.lfWeight = FW_BOLD; nm.lfMessageFont.lfHeight = nm.lfMessageFont.lfHeight * 4 / 3; g_suBold = CreateFontIndirectA(&nm.lfMessageFont);
    r.left = 0; r.top = 0; r.right = SU(560); r.bottom = SU(300); AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU, FALSE); W = r.right - r.left; H = r.bottom - r.top;
    g_suWnd = CreateWindowExA(0, "RRSetup", "Road Rash setup", WS_CAPTION | WS_SYSMENU, (GetSystemMetrics(SM_CXSCREEN) - W) / 2, (GetSystemMetrics(SM_CYSCREEN) - H) / 2, W, H, NULL, NULL, wc.hInstance, NULL);
    if (!g_suWnd) return 1;
    y = SU(14);
    SuCtl(g_suWnd, "STATIC", "Welcome to Road Rash", 0, SU(16), y, SU(528), SU(26), 0, g_suBold); y += SU(30);
    SuCtl(g_suWnd, "STATIC", "The game needs the files of the original Road Rash and the HD assets. They are copied into this game's folder once.", 0, SU(16), y, SU(528), SU(34), 0, g_suFont); y += SU(42);
    SuCtl(g_suWnd, "STATIC", "1. The original Road Rash install folder:", 0, SU(16), y, SU(528), SU(18), 0, g_suFont); y += SU(20);
    SuCtl(g_suWnd, "EDIT", o, ES_AUTOHSCROLL | WS_TABSTOP, SU(16), y, SU(440), SU(24), SU_ORIG, g_suFont);
    SuCtl(g_suWnd, "BUTTON", "Browse...", BS_PUSHBUTTON | WS_TABSTOP, SU(464), y, SU(80), SU(24), SU_ORIGB, g_suFont); y += SU(36);
    SuCtl(g_suWnd, "STATIC", "2. The HD asset folder (needed):", 0, SU(16), y, SU(528), SU(18), 0, g_suFont); y += SU(20);
    SuCtl(g_suWnd, "EDIT", hd, ES_AUTOHSCROLL | WS_TABSTOP, SU(16), y, SU(440), SU(24), SU_HD, g_suFont);
    SuCtl(g_suWnd, "BUTTON", "Browse...", BS_PUSHBUTTON | WS_TABSTOP, SU(464), y, SU(80), SU(24), SU_HDB, g_suFont); y += SU(40);
    _snprintf(gp, sizeof gp - 1, "Game folder: %s", g_suGame); gp[sizeof gp - 1] = 0;
    SuCtl(g_suWnd, "STATIC", gp, SS_PATHELLIPSIS, SU(16), y, SU(528), SU(18), SU_STATUS, g_suFont);
    SuCtl(g_suWnd, "BUTTON", "Install", BS_DEFPUSHBUTTON | WS_TABSTOP, SU(376), SU(258), SU(80), SU(28), SU_GO, g_suFont);
    SuCtl(g_suWnd, "BUTTON", "Cancel", BS_PUSHBUTTON | WS_TABSTOP, SU(464), SU(258), SU(80), SU(28), SU_CANCEL, g_suFont);
#undef SU
    ShowWindow(g_suWnd, SW_SHOWNORMAL); UpdateWindow(g_suWnd); SetForegroundWindow(g_suWnd);
    SetFocus(GetDlgItem(g_suWnd, o[0] && hd[0] ? SU_GO : o[0] ? SU_HD : SU_ORIG));
    while (g_suResult < 0 && GetMessageA(&msg, NULL, 0, 0) > 0) { if (!IsDialogMessageA(g_suWnd, &msg)) { TranslateMessage(&msg); DispatchMessageA(&msg); } }
    if (IsWindow(g_suWnd)) DestroyWindow(g_suWnd);
    g_suWnd = NULL; UnregisterClassA("RRSetup", wc.hInstance); DeleteObject(g_suFont); DeleteObject(g_suBold);
    { int i; for (i = 0; i < g_suN; i++) { free(g_suF[i].src); free(g_suF[i].dst); } free(g_suF); g_suF = NULL; g_suN = g_suCap = 0; }
    return g_suResult == 1; }
