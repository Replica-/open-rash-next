/* system\rewind.c - the Course Editor's AI drive: hold Down to rewind (user, 2026-12-06: "while driving AI mode ... i should be able to rewind by pushing Down and
 * go faster by pushing up").
 *
 * The game keeps all of a race's state in its own memory: the exe's writable sections (every RR_DATA record and the ports' statics), its private heap (g_heap,
 * crt_mem.c), the draw pool (render\draw_pool.c) and - when it is on - the static pool (memory.c).  Every RW_EVERY game frames that memory is compared page by
 * page with a mirror of the last save: the pages that changed go, as they were, onto an undo stack (newest on top, the oldest dropped past RW_BUDGET bytes),
 * and the mirror takes the new contents.  A rewind step puts the live memory back to the mirror (the last save) - or, when the race is at that save already,
 * pops the next older one into both.  If what the game's memory consists of changes (the heap grew a segment) the history is dropped: no rewinding over that.
 * The bookkeeping lives in its own heap (g_rw*), outside what is saved; the one pointer to it in .bss is set once and never changes.
 * Only in an AI drive (the shim's RR_RewindKey answers -1 otherwise), never in deterministic runs (mainloop.c). */
#include "../rr.h"
#include "../data/records.h"
#include <emmintrin.h>

RR_DATA(HANDLE, g_heap);
RR_DATA(int,    g_drawPoolFirst);
RR_DATA(HGLOBAL, g_poolMemory);
RR_DATA(int,    g_frameCounter);

#define RW_EVERY  30                     /* game frames between saves (0.5 s) */
#define RW_BUDGET (160u << 20)           /* undo bytes kept (~ the last minute or two of a race) */
#define RW_MAXR   512
#define RW_PG     4096u

typedef struct RwRec { struct RwRec *older, *newer; int frame; unsigned n; unsigned *idx; char *data; } RwRec;
typedef struct { char *a; unsigned n; } RwRange;
typedef struct {
    HANDLE heap;                         /* (the bookkeeping's own) */
    int nr; RwRange r[RW_MAXR];          /* what is saved: page aligned ranges */
    unsigned np; char **page; char *mirror; unsigned *tmp;
    int have, frame;                     /* the mirror holds the save of game frame `frame` */
    RwRec *top, *bottom; size_t bytes; int depth;
} RwState;
static RwState *g_rw;

/* (the game links no C runtime: page compare / copy in SSE2) */
static int RwDiff(const void *a, const void *b)
{
    const __m128i *x = (const __m128i *)a, *y = (const __m128i *)b; int i;
    for (i = 0; i < (int)(RW_PG / 16); i += 4) {
        __m128i c = _mm_and_si128(_mm_and_si128(_mm_cmpeq_epi8(_mm_loadu_si128(x + i), _mm_loadu_si128(y + i)), _mm_cmpeq_epi8(_mm_loadu_si128(x + i + 1), _mm_loadu_si128(y + i + 1))),
                                  _mm_and_si128(_mm_cmpeq_epi8(_mm_loadu_si128(x + i + 2), _mm_loadu_si128(y + i + 2)), _mm_cmpeq_epi8(_mm_loadu_si128(x + i + 3), _mm_loadu_si128(y + i + 3))));
        if (_mm_movemask_epi8(c) != 0xffff) return 1; }
    return 0;
}
static void RwCopy(void *d, const void *s)
{
    __m128i *x = (__m128i *)d; const __m128i *y = (const __m128i *)s; int i;
    for (i = 0; i < (int)(RW_PG / 16); i += 4) { __m128i a = _mm_loadu_si128(y + i), b = _mm_loadu_si128(y + i + 1), c = _mm_loadu_si128(y + i + 2), e = _mm_loadu_si128(y + i + 3);
        _mm_storeu_si128(x + i, a); _mm_storeu_si128(x + i + 1, b); _mm_storeu_si128(x + i + 2, c); _mm_storeu_si128(x + i + 3, e); }
}
static int RwWritable(DWORD p) { return p == PAGE_READWRITE || p == PAGE_WRITECOPY; }
static void RwAdd(RwRange *r, int *n, char *a, SIZE_T sz)   /* (merged with the last range when they touch) */
{
    if (*n > 0 && r[*n - 1].a + r[*n - 1].n == a) { r[*n - 1].n += (unsigned)sz; return; }
    if (*n >= RW_MAXR) return;
    r[*n].a = a; r[*n].n = (unsigned)sz; (*n)++;
}
static void RwAlloc(RwRange *r, int *n, const void *any)   /* every committed, writable part of the allocation holding `any` */
{
    MEMORY_BASIC_INFORMATION m; char *base, *p;
    if (!any || !VirtualQuery(any, &m, sizeof m) || m.State != MEM_COMMIT) return;
    base = (char *)m.AllocationBase;
    for (p = base; VirtualQuery(p, &m, sizeof m) && m.AllocationBase == base; p += m.RegionSize)
        if (m.State == MEM_COMMIT && RwWritable(m.Protect & 0xff) && !(m.Protect & PAGE_GUARD)) RwAdd(r, n, (char *)m.BaseAddress, m.RegionSize);
}
static int RwSeen(const RwRange *r, int n, const void *a) { int i; for (i = 0; i < n; i++) if ((const char *)a >= r[i].a && (const char *)a < r[i].a + r[i].n) return 1; return 0; }
static int RwRanges(RwRange *r)   /* what the game's memory is now */
{
    int n = 0, i, j; IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)GetModuleHandleA(NULL); IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)((char *)dos + dos->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt); PROCESS_HEAP_ENTRY e;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {   /* the exe's data (not its code) */
        char *a = (char *)dos + s->VirtualAddress, *end = a + ((s->Misc.VirtualSize + RW_PG - 1) & ~(RW_PG - 1)), *p; MEMORY_BASIC_INFORMATION m;
        if (!(s->Characteristics & IMAGE_SCN_MEM_WRITE) || (s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        for (p = a; p < end && VirtualQuery(p, &m, sizeof m); p = (char *)m.BaseAddress + m.RegionSize) {
            char *q = (char *)m.BaseAddress + m.RegionSize; if (q > end) q = end;
            if (m.State == MEM_COMMIT && RwWritable(m.Protect & 0xff)) RwAdd(r, &n, p, q - p); }
    }
    if (g_heap && HeapLock(g_heap)) {   /* the private heap: its segments and its big blocks */
        e.lpData = NULL;
        while (HeapWalk(g_heap, &e)) if (e.lpData && !RwSeen(r, n, e.lpData)) RwAlloc(r, &n, e.lpData);
        HeapUnlock(g_heap);
    }
    if (g_drawPoolFirst && !RwSeen(r, n, (void *)g_drawPoolFirst)) RwAlloc(r, &n, (void *)g_drawPoolFirst);
    if (g_poolMemory && !RwSeen(r, n, g_poolMemory)) RwAlloc(r, &n, g_poolMemory);
    for (i = 1; i < n; i++) { RwRange t = r[i]; for (j = i; j > 0 && r[j - 1].a > t.a; j--) r[j] = r[j - 1]; r[j] = t; }   /* (by address) */
    for (i = 0, j = 0; i < n; i++) { if (j > 0 && r[j - 1].a + r[j - 1].n >= r[i].a) { char *e2 = r[i].a + r[i].n; if (e2 > r[j - 1].a + r[j - 1].n) r[j - 1].n = (unsigned)(e2 - r[j - 1].a); } else r[j++] = r[i]; }
    return j;
}
static void RwFreeRecs(void)
{
    RwRec *k = g_rw->top, *o;
    while (k) { o = k->older; HeapFree(g_rw->heap, 0, k->data); HeapFree(g_rw->heap, 0, k->idx); HeapFree(g_rw->heap, 0, k); k = o; }
    g_rw->top = g_rw->bottom = NULL; g_rw->bytes = 0; g_rw->depth = 0;
}
static void RwLog(const char *t)
{
    static void (__stdcall *dl)(const char *); static int looked;
    if (!looked) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; looked = 1; }
    if (dl) dl(t);
}

/* no rewinding back past here (not in a race) */
void rr_RewindDrop(void) { if (g_rw && g_rw->have) { RwFreeRecs(); g_rw->have = 0; } }

/* a save every RW_EVERY game frames (call after each frame of a race) */
void rr_RewindSave(void)
{
    static RwRange nr[RW_MAXR];   /* (scratch - in what is saved, but only ever filled and read here) */
    int n, i; unsigned k, c = 0; LARGE_INTEGER t0, fq;
    QueryPerformanceCounter(&t0);
    if (!g_rw) { HANDLE h = HeapCreate(HEAP_NO_SERIALIZE, 1 << 20, 0); if (!h) return; g_rw = (RwState *)HeapAlloc(h, HEAP_ZERO_MEMORY, sizeof *g_rw); if (!g_rw) return; g_rw->heap = h; }
    if (g_rw->have && g_frameCounter >= g_rw->frame && g_frameCounter < g_rw->frame + RW_EVERY) return;
    n = RwRanges(nr);
    if (!g_rw->have || n != g_rw->nr || memcmp(nr, g_rw->r, n * sizeof *nr)) {   /* (first, or the memory changed shape: start again) */
        char b[160]; unsigned np = 0; int j;
        RwFreeRecs(); g_rw->have = 0;
        if (g_rw->mirror) { VirtualFree(g_rw->mirror, 0, MEM_RELEASE); g_rw->mirror = NULL; }
        if (g_rw->page) { HeapFree(g_rw->heap, 0, g_rw->page); HeapFree(g_rw->heap, 0, g_rw->tmp); g_rw->page = NULL; }
        for (i = 0; i < n; i++) np += nr[i].n / RW_PG;
        g_rw->page = (char **)HeapAlloc(g_rw->heap, 0, np * sizeof(char *)); g_rw->tmp = (unsigned *)HeapAlloc(g_rw->heap, 0, np * sizeof(unsigned));
        g_rw->mirror = (char *)VirtualAlloc(NULL, (SIZE_T)np * RW_PG, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!g_rw->page || !g_rw->tmp || !g_rw->mirror) { wsprintfA(b, "rewind: no memory for %u pages", np); RwLog(b); return; }
        for (i = 0, k = 0; i < n; i++) for (j = 0; j < (int)(nr[i].n / RW_PG); j++) g_rw->page[k++] = nr[i].a + j * RW_PG;
        g_rw->np = np; g_rw->nr = n; memcpy(g_rw->r, nr, n * sizeof *nr);
        for (k = 0; k < np; k++) RwCopy(g_rw->mirror + (size_t)k * RW_PG, g_rw->page[k]);
        g_rw->have = 1; g_rw->frame = g_frameCounter;
        wsprintfA(b, "rewind: saving %d ranges, %u KB, frame %d", n, np * 4, g_frameCounter); RwLog(b);
        return;
    }
    for (k = 0; k < g_rw->np; k++) if (RwDiff(g_rw->page[k], g_rw->mirror + (size_t)k * RW_PG)) g_rw->tmp[c++] = k;
    {   RwRec *rc = (RwRec *)HeapAlloc(g_rw->heap, 0, sizeof *rc);
        if (!rc) return;
        rc->idx = (unsigned *)HeapAlloc(g_rw->heap, 0, (c ? c : 1) * sizeof(unsigned)); rc->data = (char *)HeapAlloc(g_rw->heap, 0, (SIZE_T)(c ? c : 1) * RW_PG);
        if (!rc->idx || !rc->data) { if (rc->idx) HeapFree(g_rw->heap, 0, rc->idx); if (rc->data) HeapFree(g_rw->heap, 0, rc->data); HeapFree(g_rw->heap, 0, rc); RwFreeRecs(); }
        else {
            rc->n = c; rc->frame = g_rw->frame; memcpy(rc->idx, g_rw->tmp, c * sizeof(unsigned));
            for (k = 0; k < c; k++) { char *m = g_rw->mirror + (size_t)rc->idx[k] * RW_PG; RwCopy(rc->data + (size_t)k * RW_PG, m); RwCopy(m, g_rw->page[rc->idx[k]]); }
            rc->older = g_rw->top; rc->newer = NULL; if (g_rw->top) g_rw->top->newer = rc; else g_rw->bottom = rc; g_rw->top = rc;
            g_rw->bytes += (size_t)c * RW_PG + sizeof *rc; g_rw->depth++;
            while (g_rw->bytes > RW_BUDGET && g_rw->bottom && g_rw->bottom != g_rw->top) {   /* (the oldest go) */
                RwRec *o = g_rw->bottom; g_rw->bottom = o->newer; g_rw->bottom->older = NULL;
                g_rw->bytes -= (size_t)o->n * RW_PG + sizeof *o; g_rw->depth--;
                HeapFree(g_rw->heap, 0, o->data); HeapFree(g_rw->heap, 0, o->idx); HeapFree(g_rw->heap, 0, o); }
        }
    }
    g_rw->frame = g_frameCounter;
    if (g_rw->depth % 20 == 1) { char b[120]; LARGE_INTEGER t1; QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq);
        wsprintfA(b, "rewind: save at frame %d (segment %d), %u pages changed, %d saves, %u KB, %d us", g_frameCounter, rec_stepSaved.g_camRoadPos >> 8, c, g_rw->depth, (unsigned)(g_rw->bytes >> 10), (int)((t1.QuadPart - t0.QuadPart) * 1000000 / fq.QuadPart)); RwLog(b); }
}

/* one step back: to the last save, or - at it already - the one before; 0 = nothing to go back to */
int rr_RewindStep(void)
{
    int f = g_frameCounter, back = 0; unsigned k;
    if (!g_rw || !g_rw->have) return 0;
    if (f <= g_rw->frame + 1 && !g_rw->top) return 0;
    for (k = 0; k < g_rw->np; k++) { char *m = g_rw->mirror + (size_t)k * RW_PG; if (RwDiff(g_rw->page[k], m)) RwCopy(g_rw->page[k], m); }   /* (to the save: g_frameCounter too) */
    if (f <= g_rw->frame + 1 && g_rw->top) {   /* (at it: the one before) */
        RwRec *rc = g_rw->top;
        for (k = 0; k < rc->n; k++) { const char *d = rc->data + (size_t)k * RW_PG; RwCopy(g_rw->mirror + (size_t)rc->idx[k] * RW_PG, d); RwCopy(g_rw->page[rc->idx[k]], d); }
        g_rw->frame = rc->frame; g_rw->top = rc->older; if (g_rw->top) g_rw->top->newer = NULL; else g_rw->bottom = NULL;
        g_rw->bytes -= (size_t)rc->n * RW_PG + sizeof *rc; g_rw->depth--;
        HeapFree(g_rw->heap, 0, rc->data); HeapFree(g_rw->heap, 0, rc->idx); HeapFree(g_rw->heap, 0, rc); back = 1;
    }
    {   char b[96]; wsprintfA(b, "rewind: frame %d -> %d, view at segment %d (%d saves left, %u KB)", f, g_frameCounter, rec_stepSaved.g_camRoadPos >> 8, g_rw->depth, (unsigned)(g_rw->bytes >> 10)); RwLog(b); }
    (void)back;
    return 1;
}
