/* Asset streaming ("eFido" thread) - hand-converted from LoaderRequestRun, checked against the disassembly.
 *
 * The game keeps its sprite / animation resource sets ('FAM ' chunks: bikes, riders, scenery ...) in a few slots (tbl_spriteSetIds[slot] = id of the set that is loaded, negative while
 * loading / failed).  Each frame EventQueueAdvance hands the next queued request (id, slot, mode) to LoaderRequestRun, which stores it in g_loadRequest..580 and wakes a WORKER THREAD
 * (LoaderThread, event g_loaderEvent) that does the loading.  The frame that needs a set simply uses whatever is loaded at that moment, so WHICH SPRITE VARIANT IS DRAWN depends on
 * how quickly the worker thread ran: this was the remaining source of run-to-run differences in the race (found by diffing the game's memory between two runs with the same
 * seed: g_loaderStatus / tbl_spriteSetIds / g_resourceSeed differed first).
 *
 * Always (since 2026-12-01; RR_ASSET_SYNC=0 brings the thread back): the request is processed right here on the game thread - exactly the worker's loop body - instead of waking the thread.
 */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"

RR_DATA(unsigned, g_loaderBusy);  RR_DATA(unsigned, tbl_waveSetBusy);
RR_DATA(HANDLE, g_loaderEvent);  RR_DATA(unsigned char *, tbl_waveSets);  RR_DATA(int, g_loaderStatus);

static int g_syncInit, g_sync;

/* the body of the worker loop (LoaderThread) for one request */
static void WorkerStep(void)
{
    int slot = rec_loadRequest.g_loadRequestSlot;
    int *cur = &(&(*(int *)&rec_featureAccum1.tbl_spriteSetIds))[slot];
    if (rec_loadRequest.g_loadRequest != *cur && rec_loadRequest.g_loadRequest + *cur != 0) {
        int failed = 0;
        FamChunkFind((int)&rec_loadRequest.g_loadRequest);                       /* looks the set up: g_loaderStatus = status */
        if (g_loaderStatus == 0) {
            if ((*(int *)&rec_loadRequest.g_loadRequestMode) == 3) { SlotBind((int)&rec_loadRequest.g_loadRequest); if (g_loaderStatus != 0) failed = 1; }
        } else failed = 1;
        if (failed) { unsigned char *p = (&tbl_waveSets)[slot]; *cur = -rec_loadRequest.g_loadRequest; *p = 0; }
    }
}

RR_REPLACE_FAST(LoaderRequestRun, rr_LoaderRequestRun, 4);
unsigned __fastcall rr_LoaderRequestRun(int *req)
{
    unsigned *slotFlag = &(&tbl_waveSetBusy)[req[1]];
    unsigned ok;
    int cur = (&(*(int *)&rec_featureAccum1.tbl_spriteSetIds))[req[1]];
    if (cur == req[0] || req[0] + cur == 0) return 0;                /* already loaded (or already failed) */
    if (SetIfChanged((int)&g_loaderBusy, 1) == 0) return 1;           /* the loader is busy */
    if (req[2] == 3) {
        ok = SetIfChanged((int)slotFlag, 1);
    } else {
        GlobalGet((int)&g_loaderBusy);
        ok = 0;
        if (SetIfChanged((int)slotFlag, 1) != 0) { GlobalGet((int)slotFlag); ok = 1; }
    }
    if (ok != 1) { GlobalGet((int)&g_loaderBusy); return 1; }
    rec_loadRequest.g_loadRequest = req[0]; rec_loadRequest.g_loadRequestSlot = req[1]; (*(int *)&rec_loadRequest.g_loadRequestMode) = req[2];
    if (!g_syncInit) { char e[8]; g_syncInit = 1; g_sync = 1;   /* (always on the game thread now - user, 2026-12-01: with the worker thread, Peninsula L5 races crashed on 4 seeds in 6 - the
                                                                   frame drew a slot's set the worker was still filling (SlotRecordCopy read a null frame table; rrddraw GpuHashBits read
                                                                   01010101) and memory grew to 1.4 GB; a load takes 4 us typically, 4.2 ms at most: RR_LOADTIME=1 logs each) */
                       if (GetEnvironmentVariableA("RR_ASSET_SYNC", e, sizeof e) > 0) g_sync = (e[0] == '1'); }   /* (RR_ASSET_SYNC=0: the worker thread, as the original) */
    if (g_sync) { LARGE_INTEGER t0, t1, f; char e[4]; QueryPerformanceCounter(&t0); WorkerStep(); QueryPerformanceCounter(&t1);
        if (GetEnvironmentVariableA("RR_LOADTIME", e, sizeof e) > 0) { void (__stdcall *dl)(const char *) = (void (__stdcall *)(const char *))GetProcAddress(GetModuleHandleA("rrddraw.dll"), "RR_DbgLog"); char s[120];
            QueryPerformanceFrequency(&f); wsprintfA(s, "asset load: set %d slot %d mode %d: %d us", req[0], req[1], req[2], (int)((t1.QuadPart - t0.QuadPart) * 1000000 / f.QuadPart)); if (dl) dl(s); } }   /* (test switch RR_LOADTIME=1) */
    else SetEvent(g_loaderEvent);
    return 0;
}
