/* render\anim_script.c - functions of the original's code range 0x43ae90-0x43af60,
   regrouped from the hand ports (port_small15.c).
   Each RR_REPLACE*(FUN_x, rr_FUN_x, n) replaces the original function at link time. */
#include "../rr.h"
#include "../data/records.h"
#include "../legacy_decls.h"


#define I32(p, o) (*(int *)((char *)(p) + (o)))

/* script step: pick the current entry (selector at +0x10, 0xff = none -> entry 0), run it by type (0 = next, 1 = loop count, else switch) */
int rr_ArsenalSwingHold(int s, int hold);   /* (race\arsenal.c: the player's weapon swings slower or faster) */
/* a rider getting up after a fall, evenly paced (user 2026-12-17 "the animation of the player getting up ... seems abit uneven in its pacing"): the original holds
   the 4 get-up poses (mode 0x24 frames 1..4: sit, kneel, crouch, stand) 15 ticks each, a slide show, then the dazed sway after them (mode 0x25: 4 poses, 3 times)
   4 ticks each, a flicker, then runs to the bike at 6 - now 8 and 6 (104 ticks down instead of 108); the climb back on (mode 0x29) 8 too.  A rider's own animation only (rider.c
   rr_RiderCameraAnimStep: the bike + 0x70 player); RR_OLDGETUP=1 as before */
extern int rr_riderOwnAnim;
static int rr_DownHold(int s, int hold)
{   static int old = -1; unsigned char mode = *(unsigned char *)(s + 0x10); char fr = *(char *)(s + 0x11);
    if (!rr_riderOwnAnim) return hold;
    if (old < 0) { char e[4]; old = GetEnvironmentVariableA("RR_OLDGETUP", e, sizeof e) > 0; }
    if (old) return hold;
    if (mode == 0x24 && fr >= 1 && hold == 15) return 8;
    if (mode == 0x25 && hold == 4) return 6;
    if (mode == 0x29 && hold == 16) return 8;   /* (climbing back on: 5 poses 16 ticks each after the run's 6 - user 2026-12-17 "when getting back on the bike the
                                                   animation frames seem oddly paced"; ai.c holds the rider until it ends, so back racing 40 ticks sooner) */
    return hold; }
#define HOLD(e) rr_DownHold(s, rr_ArsenalSwingHold(s, (int)*(char *)((e) + 0xc)))
RR_REPLACE_FAST(AnimScriptStep, rr_AnimScriptStep, 4);
void __fastcall rr_AnimScriptStep(int s)
{
    unsigned char sel = (unsigned char)(((*(unsigned char *)(s + 0x10) == 0xff) - 1u) & *(unsigned char *)(s + 0x10));
    int entry = I32(I32(s, 8), (char)sel * 4) + *(char *)(s + 0x11) * 0x14;
    I32(s, 0xc) = entry;
    if (entry != 0) {
        if (I32(s, 0x14) == -1) *(unsigned *)(s + 0x14) = HOLD(entry) + (*(unsigned *)&rec_featureAccum1.g_raceTime);
        if (*(unsigned *)(s + 0x14) <= (*(unsigned *)&rec_featureAccum1.g_raceTime)) {
            unsigned char kind = *(unsigned char *)(entry + 0xd) & 0xf;
            if (kind == 0) {
                *(char *)(s + 0x11) += 1;
            } else if (kind == 1 && *(char *)(s + 0x12) == -1) {
                *(unsigned char *)(s + 0x11) = *(unsigned char *)(entry + 0xd) >> 4;
                *(char *)(s + 0x18) += 1;
            } else {
                *(unsigned char *)(s + 0x11) = 0;
                *(unsigned char *)(s + 0x18) = 0;
                sel = *(unsigned char *)(s + 0x12);
                *(unsigned char *)(s + 0x10) = sel;
                *(unsigned char *)(s + 0x12) = 0xff;
                sel = (unsigned char)(((sel == 0xff) - 1u) & sel);
            }
            entry = *(char *)(s + 0x11) * 0x14 + I32(I32(s, 8), (char)sel * 4);
            if (entry != 0) *(unsigned *)(s + 0x14) = HOLD(entry) + *(unsigned *)(s + 0x14);
        }
    }
}
