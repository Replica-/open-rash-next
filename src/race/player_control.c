/* race\player_control.c - functions of the original's code range 0x434660-0x434a80,
   regrouped from the hand ports (legacy_rider.c, legacy_b.c, port_small10.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"
#include "../platform/gpu_api.h"
int rr_PlayerGhost(void);   /* (system\shutdown.c: the Course Editor's AI drive - the player a ghost) */

RR_DATA(int,      g_playerRider);
RR_DATA(int,      tbl_aiAnims);
RR_DATA(char,     g_demoMode);
RR_DATA(char,     g_joystickOn);
RR_DATA(int,      g_sfxMuted);
RR_DATA(int,      g_raceSoundOn);

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define U8(p, o)  (*(unsigned char *)((char *)(p) + (o)))
#define S8(p, o)  (*(signed char *)((char *)(p) + (o)))

unsigned __fastcall RRF_RiderCrossFinish (int self);  __pragma(comment(linker, "/alternatename:@RRF_RiderCrossFinish@4=RiderCrossFinish"))
unsigned __fastcall RRF_RiderCrashTick (int self);  __pragma(comment(linker, "/alternatename:@RRF_RiderCrashTick@4=RiderCrashTick"))
unsigned __fastcall RRF_RaceStateSet (int a, int b);  __pragma(comment(linker, "/alternatename:@RRF_RaceStateSet@8=RaceStateSet"))
unsigned __fastcall RRF_RiderInLaneSlots (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_RiderInLaneSlots@4=RiderInLaneSlots"))
unsigned __fastcall RRF_AiStateSlotAlloc (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_AiStateSlotAlloc@4=AiStateSlotAlloc"))
unsigned __fastcall RRF_AiTargetUpdate (int ctl, int p, int flag);  __pragma(comment(linker, "/alternatename:@RRF_AiTargetUpdate@12=AiTargetUpdate"))
unsigned __fastcall RRF_AiAttackResolve (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_AiAttackResolve@4=AiAttackResolve"))
unsigned __fastcall RRF_AnimSetSlot (int st, int ch);  __pragma(comment(linker, "/alternatename:@RRF_AnimSetSlot@8=AnimSetSlot"))
unsigned __fastcall RRF_SfxEventQueue (int kind, int pos, int extra);  __pragma(comment(linker, "/alternatename:@RRF_SfxEventQueue@12=SfxEventQueue"))
unsigned __fastcall RRF_RiderApplyHit (int ctl, int a, int b, int c);  __pragma(comment(linker, "/alternatename:@RRF_RiderApplyHit@16=RiderApplyHit"))
unsigned __fastcall RRF_AnimModeWithFallback (int st, int v);  __pragma(comment(linker, "/alternatename:@RRF_AnimModeWithFallback@8=AnimModeWithFallback"))
unsigned __fastcall RRF_AnimSlotWithFallback (int st, int v);  __pragma(comment(linker, "/alternatename:@RRF_AnimSlotWithFallback@8=AnimSlotWithFallback"))
unsigned __fastcall RRF_HudFlagEvent (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_HudFlagEvent@4=HudFlagEvent"))
unsigned __fastcall RRF_HudFlashCount (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_HudFlashCount@4=HudFlashCount"))
unsigned __fastcall RRF_BikeSteerFromCentre (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_BikeSteerFromCentre@4=BikeSteerFromCentre"))
unsigned __fastcall RRF_RiderLeanMode (int ctl, int v);  __pragma(comment(linker, "/alternatename:@RRF_RiderLeanMode@8=RiderLeanMode"))
unsigned __fastcall RRF_CameraNudge (int ctl, int a, int b);  __pragma(comment(linker, "/alternatename:@RRF_CameraNudge@12=CameraNudge"))
unsigned __fastcall RRF_RiderCameraAnimStep (int ctl);  __pragma(comment(linker, "/alternatename:@RRF_RiderCameraAnimStep@4=RiderCameraAnimStep"))

/* 1 = the player's rider is on road B of a split (its section's half bits +0x36): the painted ground / lanes it is checked against are B's, and there is no tram
   (they run on A's lanes only) */
static int PlayerOnB(int ctl) { int sec = I32(ctl, 0x2c); return (unsigned)sec >= 0x10000u && (*(unsigned char *)(sec + 0x36) & 3) == 2; }

#define KICK_REST 18   /* (ticks, 60 a second: 0.3 s from the end of a kick, 25 long, to the next) */
/* the player's control tick: reads the input bits (g_inputBits) and drives the rider */
RR_REPLACE_FAST(PlayerControlTick, rr_PlayerControlTick, 4);
void __fastcall rr_PlayerControlTick(int self)
{
    int st = self + 0x70;
    int ctl = I32(self, 0x1c4);
    unsigned in;
    int dl, guard;
    int rr_ArsenalGuarding(void);
    int rr_ArsenalRegen(void);

    if (I32(ctl, 0x2f4) == 0 && rr_ArsenalRegen()) {   /* (only with the Lizard's Tail charm: user 2026-12-23 "turn off regeneration ... make a charm to regenerate health too in the shop") */
        int rec = I32(I32(ctl, 0x2fc), 0x1e0);
        int cur = I32(rec, 0x3c), max = I32(rec, 0x38);
        if (max > cur) {
            int n = I32(ctl, 0x18) + cur;
            I32(rec, 0x3c) = n;
            if (I32(rec, 0x38) < n) I32(rec, 0x3c) = I32(rec, 0x38);
        }
    }
    /* (the trams and the speed bumps before the demo / race-state return: the riders the computer drives in the tests (Demo Mode) meet them too) */
    if (rec_sndPlayerEngine.g_raceState == 1) {   /* a tram (the Course Editor's TRAM lanes; the ddraw shim's world3d.inc moves and draws them): solid - riding into one crashes the player (as into a
           car; user, 2026-11-20 "do the 3 above" - the tram made solid) */
        static int (__stdcall *tramAt)(unsigned, int), (__stdcall *tramSide)(unsigned, int); static int looked;
        if (!looked) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); tramAt = sh ? (int (__stdcall *)(unsigned, int))GetProcAddress(sh, "RR_TramAt") : 0;
            tramSide = sh ? (int (__stdcall *)(unsigned, int))GetProcAddress(sh, "RR_TramSide") : 0; looked = 1; }
        if (tramAt && !rr_PlayerGhost() && I32(ctl, 0x2f4) == 0 && !PlayerOnB(ctl) && tramAt((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8)) {
            /* an impact as into a car or any obstacle (user, 2026-12-02 "when hitting a tram it should be like a car obstacle it should impact the player"): RiderCollide,
               as the Course Editor's solid scenery below - it had been only a throw (RiderApplyHit) */
            if (tramSide) I32(self, 0x50) = tramSide((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8) << 8;   /* (beside the tram, not in it) */
            RiderCollide(ctl, 0x2000000, 0x2000000, 2); }
        else if (tramSide && I32(ctl, 0x2f4) != 0 && !PlayerOnB(ctl)) {   /* knocked off and sliding: never into a tram - kept beside it (user, 2026-12-02 "they cant fall inside it they should
                                                                          fall by the side of it") */
            int lat = I32(self, 0x50) >> 8, to = tramSide((unsigned)I32(self, 0x44), lat); if (to != lat) I32(self, 0x50) = to << 8; }
    }
    if (rec_sndPlayerEngine.g_raceState == 1) {   /* a speed bump (rr_CourseEditBump): once a crossing - a fifth of the speed off (at speed), a thump, the True 3D camera jolted (the shim's RR_Bump) */
        int rr_CourseEditBump(unsigned pos, int lat, int half); static unsigned last; static void (__stdcall *cob)(float); static void (__stdcall *bump)(float); static int looked;
        unsigned pc = (unsigned)I32(self, 0x44) >> 8;
        if (I32(ctl, 0x2f4) == 0 && pc != last && rr_CourseEditBump((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8, PlayerOnB(ctl))) { int sp = I32(ctl, 0xec); last = pc;
            if (sp > 3000) I32(ctl, 0xec) = sp * 4 / 5;
            if (!cob) { HMODULE m = GetModuleHandleA("rrdsound.dll"); cob = m ? (void (__stdcall *)(float))GetProcAddress(m, "RR_Cobble") : 0; }
            if (cob) cob(1.0f);
            if (!looked) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); bump = sh ? (void (__stdcall *)(float))GetProcAddress(sh, "RR_Bump") : 0; looked = 1; }
            if (bump) bump(sp / 16000.0f > 1 ? 1.0f : sp / 16000.0f); }
    }
    if (g_demoMode != 0 || rec_sndPlayerEngine.g_raceState != 1) {
        {   /* the Course Editor's AI drive (the demo rider on the player's bike): the race options all the same - the weapon (RR_WEAPON) and the rules' tick (assassins,
               police: race\rules.c), which ran only from below and never in demo mode (user, 2026-12-20 "the ai drive in the map editor doesnt listen to the settings eg.
               weapon doesnt show up").  Not while fast-forwarded to a segment (the computer rides, nothing touches it) */
            int rr_TestDriveKind(void); extern int rr_testSkipping; void rr_ArsenalPlayerTick(int self);
            if (g_demoMode != 0 && rec_sndPlayerEngine.g_raceState == 1 && rr_TestDriveKind() == 2 && !rr_testSkipping) rr_ArsenalPlayerTick(self); }
        RRF_RiderCrashTick(self);
        if ((U8(ctl, 0xc0) & 0x10) && I32(ctl, 0xec) < 0x12c) RRF_RaceStateSet(0x7f, 0xb4);
        return;
    }
    {   /* painted water (road\course_edit.c rr_CourseEditWater; user, 2026-11-18: "if the player lands in the water its instant game lost"): out of the race at once,
           as over the edge of Pacific Highway's coast (ai.c: the bike meter 0, race state 5) */
        int rr_CourseEditWater(unsigned pos, int lat, int half);
        if (!rr_PlayerGhost() && I32(ctl, 0x2f4) == 0 && rr_CourseEditWater((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8, PlayerOnB(ctl))) {
            { char m[96]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "race over: painted water at piece %d lat %d", I32(self, 0x44) >> 8, I32(self, 0x50) >> 8);
              dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
            RiderCollide(ctl, 0x2000000, 0x2000000, 2); I32(ctl, 0x2f0) = 0; RRF_RaceStateSet(5, 0xb4); return; }
    }
    {   /* the Course Editor's solid scenery (REDWOOD's trunks, boulders, stumps, a RAIL FENCE - the shim's True 3D course, world3d.inc RR_ObstacleAt): ridden into, the
           player is knocked off the bike as at any obstacle (user, 2026-11-24) - carriageway A only */
        static int (__stdcall *obst)(unsigned, int); static int looked;
        static int wasOff, back; static unsigned backAt; static int old = -1; unsigned now = (unsigned)rec_featureAccum1.g_raceTime;   /* (back on the bike: 5 s clear of the
           scenery - user note 2026-12-16 Pacific Highway 376 "when the player gets back on the bike ... not be impacted by further obstacles for 5 seconds"; 30 ticks a second;
           RR_OLDREMOUNT=1 as before) */
        if (old < 0) old = getenv("RR_OLDREMOUNT") != NULL;
        if (back && now < backAt) back = 0;   /* (a new race: its clock from 0 again) */
        if (I32(ctl, 0x2f4) != 0) wasOff = 1;
        else if (wasOff) { wasOff = 0; back = 1; backAt = now;
            if (getenv("RR_OBSTLOG")) { char m[96]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "remount: back on the bike at tick %u, clear of the scenery till %u", now, now + 150);
                dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); } }
        static int (__stdcall *obstB)(unsigned, int, int); static int oldB = -1;   /* (on a fork's B: B's own solid things - user 2026-12-18 "Props on road A or B should knock the
                                                                                    rider off"; RR_OLDOBSTB=1 none there, as before) */
        if (oldB < 0) oldB = getenv("RR_OLDOBSTB") != NULL;
        if (!looked) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); obst = sh ? (int (__stdcall *)(unsigned, int))GetProcAddress(sh, "RR_ObstacleAt") : 0;
            obstB = sh ? (int (__stdcall *)(unsigned, int, int))GetProcAddress(sh, "RR_ObstacleAtB") : 0; looked = 1; }
        /* the whole way since the last tick checked, not the bike's place now alone: at speed it goes 0.2 of a piece (133 units) a tick, a lamp post, a sign or a parking meter
           is solid for 102 at most (45 either side of it) and less passed off its middle - ridden straight through as often as not (user 2026-12-22 "alot of the obstacles on
           the verge arent working as obstacles properly ... especially on city map").  Every 14 / 256 of a piece (36 units).  RR_OLDOBSTSTEP=1: the one place, as before */
        static unsigned sweepP; static int sweepX, sweepB = -1, oldStep = -1; int hitS = 0;
        if (oldStep < 0) oldStep = getenv("RR_OLDOBSTSTEP") != NULL;
        static int gl = -1; int ghost; if (gl < 0) gl = getenv("RR_OBSTGHOST") != NULL; ghost = gl || rr_PlayerGhost();   /* (test switch RR_OBSTGHOST=1: the scenery ridden through, what would have been hit logged) */
        if (obst && (!ghost || gl) && I32(ctl, 0x2f4) == 0 && (!PlayerOnB(ctl) || (!oldB && obstB)) && (old || !back || now - backAt >= 150)) {
            unsigned pos = (unsigned)I32(self, 0x44); int x = I32(self, 0x50) >> 8, onB = PlayerOnB(ctl) != 0, d = (int)(pos - sweepP), n = 1, i;
            if (!oldStep && sweepB == onB && d > 14 && d <= 0x200) n = (d + 13) / 14; else { d = 0; sweepX = x; }   /* (a jump - a new race, put back on the road: only where it is) */
            for (i = 1; i <= n && !hitS; i++) { unsigned q = pos - (unsigned)(d - d * i / n); int u = sweepX + (x - sweepX) * i / n; hitS = onB ? obstB(q, u, 0) : obst(q, u); }
            if (ghost) { static int in; if (hitS && !in) { char m[96]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "ghost hit: piece %d.%02d lat %d step %d", pos >> 8, (pos & 255) * 100 / 256, x, (int)(pos - sweepP));
                    dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
                in = hitS; hitS = 0; }
            sweepP = pos; sweepX = x; sweepB = onB; }
        else sweepB = -1;
        if (hitS) {
            /* knocked off (the full knock), but only an ordinary crash's damage to the bike meter: the original's, by the speed of the hit (rr_ObstacleDamage; it was an eighth
               of a full meter at any speed) - the full 0x2000000 emptied the meter = a wrecked bike = the race over (user, 2026-12-03: "crashing in the bushes in sierra nevada
               results in a game over? thats not correct") */
            int rr_ObstacleDamage(int rider); int dmg = rr_ObstacleDamage(ctl);   /* (the original's: by the speed of the hit - race\physics.c) */
            RiderCollide(ctl, 0x2000000, dmg, 2); return; }
        {   static unsigned lastSkip; if (obst && back && now - backAt < 150 && getenv("RR_OBSTLOG") && I32(ctl, 0x2f4) == 0 && !PlayerOnB(ctl) && obst((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8)) {
                if (now != lastSkip + 1) { char m[96]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "remount: rode through a solid thing at tick %u (back on at %u)", now, backAt);
                    dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }
                lastSkip = now; } }   /* (test switch RR_OBSTLOG: the hits the grace let through, one line per run of them) */
    }
    {   /* the snow bank beside the road (the shim's RR_SnowBankAt: 0 .. 256, how deep the tyres are in it): it drags on the bike, a little (user 2026-12-23 "slow the player down
           abit").  Test switch RR_BANKLOG=1: the speed, twice a second */
        static int (__stdcall *bank)(unsigned, int, int); static int lookedS, lg; static unsigned tick;
        if (!lookedS) { HMODULE sh = GetModuleHandleA("rrddraw.dll"); lookedS = 1; bank = sh ? (int (__stdcall *)(unsigned, int, int))GetProcAddress(sh, "RR_SnowBankAt") : 0; lg = getenv("RR_BANKLOG") != NULL; }
        if (bank && I32(ctl, 0x2f4) == 0) { int v = I32(ctl, 0xec), s = bank((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8, PlayerOnB(ctl) != 0);
            if (s > 0 && v > 5000) { v -= (v - 5000) * s / 256 * 3 / 200; I32(ctl, 0xec) = v; }
            if (lg && !(tick++ % 15)) { char m[96]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "snow bank: piece %d lat %d depth %d speed %d", I32(self, 0x44) >> 8, I32(self, 0x50) >> 8, s, v);
                dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); } }
    }
    {   /* cobbles (road\course_edit.c rr_CourseEditCobble): their rattle while the player rides on them (rrdsound.dll RR_Cobble, synthesised there; the speed
           +0xec, 0 .. ~16000 at full) */
        int rr_CourseEditCobble(unsigned pos, int lat, int half); static void (__stdcall *cob)(float);
        int rr_CourseEditOnRoad(unsigned pos, int lat, int half); static void (__stdcall *asph)(float); static int lookedA;
        static int (__stdcall *wood)(unsigned, int); static void (__stdcall *plank)(float); static int lookedW;
        if (!lookedW) { HMODULE sh = GetModuleHandleA("rrddraw.dll"), m = GetModuleHandleA("rrdsound.dll"); lookedW = 1;
            wood = sh ? (int (__stdcall *)(unsigned, int))GetProcAddress(sh, "RR_WoodBridgeAt") : 0; plank = m ? (void (__stdcall *)(float))GetProcAddress(m, "RR_Planks") : 0; }
        if (wood && plank && I32(ctl, 0x2f4) == 0 && I32(ctl, 0xec) > 300 && !PlayerOnB(ctl) && wood((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8))
            plank((float)I32(ctl, 0xec) / 16000.0f);   /* a wooden bridge's planks: their bumpy rumble (rrdsound.dll RR_Planks; user, 2026-12-05 "when riding over a wooden bridge it
                                                          should make the noise on the tyres like bumpy") */
        else if (I32(ctl, 0x2f4) == 0 && rr_CourseEditCobble((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8, PlayerOnB(ctl))) {
            if (!cob) { HMODULE m = GetModuleHandleA("rrdsound.dll"); cob = m ? (void (__stdcall *)(float))GetProcAddress(m, "RR_Cobble") : 0; }
            if (cob) cob((float)I32(ctl, 0xec) / 16000.0f); }
        else if (I32(ctl, 0x2f4) == 0 && I32(ctl, 0xec) > 300 && rr_CourseEditOnRoad((unsigned)I32(self, 0x44), I32(self, 0x50) >> 8, PlayerOnB(ctl))) {   /* the tarmac: the tyres' roar
                                                                    (rrdsound.dll RR_Asphalt; user, 2026-12-01 "when riding on the asphalt can you make asphalt tyre noise") */
            if (!lookedA) { HMODULE m = GetModuleHandleA("rrdsound.dll"); asph = m ? (void (__stdcall *)(float))GetProcAddress(m, "RR_Asphalt") : 0; lookedA = 1; }
            if (asph) asph((float)I32(ctl, 0xec) / 16000.0f); }
    }
    {   /* the player's weapon (arsenal.c: a Big Game's carried weapon, else the Esc pause choice) at the race start and when it changes; the race
           set-up gave the level's weapon */
        void rr_ArsenalPlayerTick(int self);
        rr_ArsenalPlayerTick(self);
    }
    {   /* test switch RR_WPSWING=1: every 45 frames the player swings what it holds (tbl_aiAnims[class + side * 4], sides in turn) - no target needed */
        static int sw = -1, n; char ev[4]; int rr_ArsenalSignSwing(void);   /* (the Stop Sign: the backhand) */
        if (sw < 0) sw = GetEnvironmentVariableA("RR_WPSWING", ev, sizeof ev) > 0;
        if (sw && ++n % 45 == 0) RRF_AnimModeWithFallback(st, rr_ArsenalSignSwing() ? 18 + ((n / 45) & 1) : (&tbl_aiAnims)[(I32(self, 0x1c8) & 3) + ((n / 45) & 1) * 4]);
    }
    if (I32(ctl, 0x2f4) != 0) {
        if (U8(self, 0xc0) & 0x10) {
            RRF_RiderCrossFinish(self);
            RRF_RaceStateSet(0x7f, 0xb4);
        }
        RRF_RiderCrashTick(self);
        return;
    }
    {   /* test switch RR_TESTFALL=<ticks>: the player knocked off after riding that long, again and again (no damage) */
        static int tf = -1, n; char ev[12];
        if (tf < 0) { char *q = ev; tf = 0; if (GetEnvironmentVariableA("RR_TESTFALL", ev, sizeof ev) > 0) while (*q >= '0' && *q <= '9') tf = tf * 10 + *q++ - '0'; }
        if (tf > 0 && I32(ctl, 0xec) > 2000 && ++n >= tf) { n = 0; RiderCollide(ctl, 0x2000000, 0, 2); return; }
    }
    guard = rr_ArsenalGuarding();   /* (the block key held: no swing starts - arsenal.c) */
    static unsigned kickEnd; static int kicking; unsigned kt = (unsigned)rec_featureAccum1.g_raceTime; int swinging = (char)RRF_RiderInLaneSlots(ctl) != 0;
    if (kt < kickEnd) kickEnd = 0;   /* (a new race) */
    if (swinging && I32(self, 0x1d4) == 3) { kicking = 1; kickEnd = kt; }
    else if (kicking) { kicking = 0; kickEnd = kt; }
    if (!swinging) {
        in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
        {   static int held = -1; char ev[4]; if (held < 0) held = GetEnvironmentVariableA("RR_KICKLOG", ev, sizeof ev) > 0 && ev[0] == '2'; if (held) in |= 0x40; }   /* (test: RR_KICKLOG=2, the kick button held) */
        if ((in & 0x40) && kickEnd && kt - kickEnd < KICK_REST) in &= ~0x40u;   /* (no kick yet: the leg back first - user 2026-12-29 "make kicking abit slow between kicks"; a punch may come at once) */
        if ((in & 0xe0) && !guard) {
            unsigned p;
            if (in & 0x40) I32(self, 0x1d4) = 3; else I32(self, 0x1d4) = I32(self, 0x1c8);
            if (getenv("RR_KICKLOG") && (in & 0x40)) { char m[64]; void (__stdcall *dl)(const char *); HMODULE sh = GetModuleHandleA("rrddraw.dll"); wsprintfA(m, "player kick at tick %u, the last over at %u", kt, kickEnd);
                dl = sh ? (void (__stdcall *)(const char *))GetProcAddress(sh, "RR_DbgLog") : 0; if (dl) dl(m); }   /* (test switch RR_KICKLOG=1) */
            p = RRF_AiStateSlotAlloc(ctl);
            RRF_AiTargetUpdate(ctl, (int)p, ((*(unsigned *)&rec_featureAccum1.g_inputBits) & 0x80) != 0);
        }
    }
    dl = S8(st, 0x10);
    if (dl == 0xa || dl == 0xb || dl == 0xc || dl == 0xd) {
        if ((*(unsigned *)&rec_featureAccum1.g_inputBits) & 0xa0) {
            RRF_AnimSetSlot(st, dl);
            if (I32(self, 0x1d4) == 1) RRF_SfxEventQueue(7, self + 0x1c, self + 0xec);
            else if (I32(self, 0x1d4) == 2) RRF_SfxEventQueue(6, self + 0x1c, self + 0xec);
        } else RRF_AnimSetSlot(st, -1);
    } else {
        /* the original: a backhand held started over every tick - its wind-up kept, the blow struck only once the button was let go.  Gone (user 2026-12-24 "the backhand should just
           work like a normal attack so it should fire off as quickly as the normal attack does"); RR_OLDBACKHAND=1: as before */
        static int old = -1; char ev[4]; if (old < 0) old = GetEnvironmentVariableA("RR_OLDBACKHAND", ev, sizeof ev) > 0;
        in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
        if (old && (in & 0x80) && !(in & 0x40) && !guard && (dl == 0x12 || dl == 0x13 || dl == 0x18 || dl == 0x19)) {
            unsigned p = RRF_AiStateSlotAlloc(ctl);
            RRF_AiTargetUpdate(ctl, (int)p, 1);
        }
    }
    { int rr_ArsenalTasing(void); if ((char)RRF_RiderInLaneSlots(ctl) && !rr_ArsenalTasing()) RRF_AiAttackResolve(ctl); }   /* (the taser out: it deals with its own hit - arsenal.c) */

    in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
    if ((in & 0x100) && I32(ctl, 0x2f4) == 0 && I32(ctl, 0xec) < 0x3e8) {
        RRF_RiderApplyHit(ctl, 0, 0, 6);
        RRF_AnimModeWithFallback(st, 0x26);
        RRF_AnimSlotWithFallback(st, 0x26);
        I32(ctl, 0x2f4) = 2;
        I32(ctl, 0x28) -= 0x2328;
    }
    if (U8(ctl, 0xc0) & 0x10) {
        if (I32(ctl, 0xec) < 0x12c) RRF_RaceStateSet(0x7f, 0xb4);
        RRF_HudFlagEvent(ctl);
        RRF_RiderLeanMode(ctl, 2);
    } else {
        in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
        if ((in & 0x10) && (in & 1)) RRF_HudFlashCount(ctl);
        if ((*(unsigned *)&rec_featureAccum1.g_inputBits) & 1) {
            if (g_joystickOn) RRF_BikeSteerFromCentre(ctl);
            else RRF_RiderLeanMode(ctl, 1);
        } else RRF_HudFlagEvent(ctl);
        if ((*(unsigned *)&rec_featureAccum1.g_inputBits) & 2) RRF_RiderLeanMode(ctl, 2);
        else if (!((*(unsigned *)&rec_featureAccum1.g_inputBits) & 1)) RRF_RiderLeanMode(ctl, 0);
    }
    {
        int a;
        int e;
        in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
        a = (in & 0x400) ? 1 : ((int)(in << 28) >> 31);
        in = (*(unsigned *)&rec_featureAccum1.g_inputBits);
        if (in & 4) e = 1;
        else e = ((*(unsigned *)&rec_featureAccum1.g_inputBits) & 0x200) ? 2 : 0;
        {   /* a ranged weapon out: no hard lean (user 2026-12-28) - those buttons just steer.  The Uzi's reload, one hand off the bars: they do nothing, and he steers no farther over than RELOAD_STEER
               ("you cant do any serious maneuvers while reloading") - what is over that comes back by itself */
            enum { RELOAD_STEER = 4700, RELOAD_BACK = 330 };   /* (of 11776) */
            int rr_ArsenalTasing(void), rr_ArsenalReloading(void), rel = ctl == g_playerRider && rr_ArsenalReloading(), was = I32(ctl, 0x288), s;
            if (rel) a = 0; else if (rr_ArsenalTasing()) { if (!e) e = a < 0 ? 1 : a > 0 ? 2 : 0; a = 0; }
            RRF_CameraNudge(ctl, e, a);
            s = I32(ctl, 0x288);
            if (rel && s > RELOAD_STEER && s > was - RELOAD_BACK) I32(ctl, 0x288) = was - RELOAD_BACK > RELOAD_STEER ? was - RELOAD_BACK : RELOAD_STEER;
            if (rel && s < -RELOAD_STEER && s < was + RELOAD_BACK) I32(ctl, 0x288) = was + RELOAD_BACK < -RELOAD_STEER ? was + RELOAD_BACK : -RELOAD_STEER; }
    }
    RRF_RiderCameraAnimStep(ctl);
}

RR_REPLACE_STD(RaceSoundTick, rr_RaceSoundTick, 0);
unsigned __stdcall rr_RaceSoundTick(void)
{
    if ((*(char *)&g_mixer.g_audioDisabled) == '\0' && g_raceSoundOn != 0) {
        EngineSoundsTick();
        if (g_sfxMuted == 0) PlayerBikeSoundTick();
        return RaceSoundEvents();
    }
    return BikeWheelSpeedUpdate(g_playerRider);
}

/* the start (user 2027-01-02 "let the player rev the engine and if they do a perfect start they get a boost of acceleration"): in the countdown the throttle (accelerate) revs the engine - a second and a
   bit from idle to the limiter, back down a little faster when let go.  The revs at GO decide: the needle in the red (gpu_api.h RRL_RED; user 2027-01-02 "the rpm red line is enough for a perfect start no need to put an indicator") a perfect start, LAUNCH_PERFECT percent more drive for 2.5 s;
   just short of it a good one, LAUNCH_GOOD; less an ordinary one, no penalty.  Test switch RR_TESTLAUNCH=<revs 0..1000>: these at GO */
#define LAUNCH_PERFECT 60
#define LAUNCH_GOOD 30
#define LAUNCH_TICKS 150
static int g_lcRev = -1, g_lcPct;
int rr_LaunchRevs(void) { return g_lcRev; }
void rr_LaunchTick(int step, int left)   /* system\race_session.c rr_FramePump: `step` ticks (60 a second) of the countdown gone, `left` to go */
{
    void rr_RulesMsg(const char *t, int good); static int test = -2; int v;
    if (test == -2) { char e[8]; int i; test = -1; if (GetEnvironmentVariableA("RR_TESTLAUNCH", e, sizeof e) > 0) for (test = 0, i = 0; e[i] >= '0' && e[i] <= '9'; i++) test = test * 10 + e[i] - '0'; }
    if (g_lcRev < 0) g_lcRev = 0;
    v = g_lcRev;
    if ((*(unsigned *)&rec_featureAccum1.g_inputBits) & 1) { v += step * 1000 / 68; if (v > 1000) v = 1000 - (left & 4 ? 45 : 0); } else v -= step * 1000 / 52;
    if (v < 0) v = 0;
    if (test >= 0) v = left > 90 ? 0 : test * (90 - left) / 90;
    g_lcRev = v; g_lcPct = 0;
    if (left > 0) return;
    g_lcRev = -1;
    if (v >= RRL_RED) { g_lcPct = LAUNCH_PERFECT; rr_RulesMsg("PERFECT START!", 1); }
    else if (v >= RRL_GOOD) { g_lcPct = LAUNCH_GOOD; rr_RulesMsg("GOOD START", 1); }
}
void rr_LaunchReset(void) { g_lcRev = -1; g_lcPct = 0; }
int rr_LaunchPct(void)   /* physics.c: percent more drive just now */
{   return g_lcPct && (*(unsigned *)&rec_featureAccum1.g_raceTime) < LAUNCH_TICKS ? g_lcPct : 0; }

/* the per-bike steering state: wheel speed (+0x2dc) chases a target derived from speed and gear table, with fixed step sizes */
RR_REPLACE_FAST(BikeWheelSpeedUpdate, rr_BikeWheelSpeedUpdate, 4);
void __fastcall rr_BikeWheelSpeedUpdate(int obj)
{
    int speed = I32(obj, 0xec);
    int cur, target, next;
    if (obj == g_playerRider && g_lcRev > 0) { I32(obj, 0x2dc) = 0x2000 + g_lcRev * (0xffff - 0x2000) / 1000; I32(obj, 0x2e0) = 0x9ffe; I32(obj, 0x2e8) = -1; return; }   /* (revving on the grid) */
    if (I32(obj, 0x2e8) == speed && speed != 0) return;
    if (I32(obj, 0x20) < 0x65 || speed == 0) {
        I32(obj, 0x2e8) = speed;
        target = I32(obj, I32(obj, 0x23c) * 0x10 + 0x1cc) * speed;
        cur = I32(obj, 0x2dc);
        target = ((target + ((target >> 31) & 0xff)) >> 8) + 0x2000;
        if (I32(obj, 0x2f4) == 0 || cur < 0x2001) {
            next = cur + 0x2000;
            if (target <= next) {
                next = target;
                if (target < cur - 0x2000) next = cur - 0x2000;
            }
        } else {
            next = cur - 0x1000;
        }
    } else {
        next = I32(obj, 0x2dc) + 0x1000;
        if (0xffff < next) next = 0xffff;
    }
    I32(obj, 0x2e0) = 0x9ffe;
    I32(obj, 0x2dc) = next;
}
