/* Interface between the game's frame driver and the GPU renderer in the ddraw shim (every race).
 * Included by src\render\gpu_scene.c (game side) and src\platform\ddraw\gpuscene.inc (shim side): both must agree on this layout.
 *
 * Per race frame the game calls (all __stdcall exports of ddraw.dll):
 *   RR_GpuSceneBegin  once, when the frame driver first runs in the frame (after the sky panorama, before any world polygon): the shim keeps the frame
 *                     buffer as the background layer and fills the viewport with a marker colour, so that whatever the game draws after it (HUD,
 *                     messages) can be told apart and laid over the world
 *   RR_GpuQuad        for every world polygon, in the game's painter's order (far to near)
 * and the shim composes  background + world (drawn by the GPU at the window's resolution) + overlay  at the next present.
 */
#ifndef RR_GPU_API_H
#define RR_GPU_API_H

#define RRG_MAXMIP 8
#define RRG_KEY    1        /* palette index 0 is transparent (colour-key objects) */
#define RRG_SNAP   2        /* the bitmap changes during the frame (composed rider tiles): the shim copies it at once */
#define RRG_TRUECOL 4       /* the player's rider tile in true-colour mode: the bytes are template indices, coloured by the shim (ridercol.inc RcTrueLut) */

typedef struct RrGpuQuad {
    float x[4], y[4];                       /* vertices in frame pixels (sub-pixel), in the order the game's rasteriser uses */
    float u[4], v[4];                       /* texture coordinates of the vertices in texels of mip level 0 (texel centres at +0.5) */
    const unsigned char *bits[RRG_MAXMIP];  /* 8-bit palette-indexed bitmaps, level 0 first (level n is half the size of level n - 1) */
    int w, h;                               /* size of level 0 */
    int levels;                             /* number of valid entries in bits[] (0 = flat polygon) */
    int pitch;                              /* row pitch of level 0 in bytes (0 = w) */
    unsigned flags;                         /* RRG_* */
    int colour;                             /* flat polygon: palette index (levels == 0) */
    int clip[4];                            /* viewport in frame pixels: left, top, right (exclusive), bottom (inclusive) */
    int world;                              /* queued by a pass the true-3D world replaces (road / roadside / scenery; world3d_feed.c) */
    float depth;                            /* true-3D world: depth of the view segment it was queued in (segments from the view's start; < 0 unknown) */
    float objDepth;                         /* true-3D world: queued by an object's draw hook (rider, traffic, pedestrian): the object's exact depth in the same units (< 0 none) */
    char name[8];                           /* the texture's name (texture object words 4..5), not terminated */
    int objKind;                            /* true-3D world: what the object is (RRO_*; with objDepth >= 0) */
    float objYaw;                           /* RRO_CAR: its heading relative to the road, in turns (0 = along the road, 0.5 = oncoming) */
    float objLat;                           /* RRO_CAR: its lateral position (road units, record +0x50 / 256) */
    unsigned objId;                         /* the object (its record address): the polygons of one object share it */
    int riderSprite;                        /* rider tile: the HiBob sprite it was made from (its tail lamp: ddraw\riderlamps.inc), -1 = none */
    unsigned objFlags;                      /* true-3D world: RRQ_* */
    int riderRow;                           /* rider tile: its colour row (0..14, the rider's scheme in tbl_riderColourRemap), -1 = none */
} RrGpuQuad;
#define RRQ_SHADOW 1                        /* a bike's shadow pass (rider_sprites.c rr_PlayerSpriteDraw): the 3D world casts its own shadow instead */
#define RRQ_BRAKE  2                        /* RRO_PLAYER: the brake is held (g_inputBits & 2) - its brake light */
#define RRQ_MYBIKE 16                       /* the player's bike left lying when he is thrown off (his rider's own object, draw hook rr_RankSpriteDraw - world3d_feed.c
                                               rr_World3DObjMyBike): drawn in his colours (hdrider.inc HrColours) */
#define RRQ_ONB    4                       /* the object is on carriageway B of a split road (its section's half: world3d_feed.c rr_World3DObjHalf) */
#define RRQ_SPLIT  8                        /* the object is on a split road (A or B: RRQ_ONB) - the shim places one on the other carriageway of a Course Editor fork
                                               on that carriageway's own path (world3d.inc W3MapObj) */

/* object kinds (RrGpuQuad.objKind): the true-3D world places each object's pictures on the 3D road (world3d.inc W3MapObj) and gives riders their lights */
#define RRO_NONE 0
#define RRO_CAR  1                          /* traffic car: draw hook rr_ShadowMarkerDraw (src\render\rider_sprites.c); record +0x44 road position,
                                               +0x50 lateral (24.8), +0x48 height (24.8), +0x68 yaw (0x1000000 = a turn; the sprite angle, rr_CameraYawRate) */
#define RRO_COP  2                          /* the police rider (g_copRider's object): flashing red / blue lights (world3d.inc) */
#define RRO_RIDER 3                         /* an opponent's bike (draw hook rr_PlayerSpriteDraw; objLat = its lateral position, objYaw = its bike model 0..14, 10..14 = super bikes): headlights, tail / brake light, snow tracks (world3d.inc) */
#define RRO_PLAYER 4                        /* the player's bike (the same) */

/* Course map (Video Options > Course map, GPU races): the whole course, built once at the race start (src\road\road_build.c, rr_CourseMapBuild) and handed
 * to RR_GpuCourse; every frame RR_GpuCourseProgress gives the riders' places on it.  Segment i is road position start + i * 0x100. */
#define RRC_MAX 8192                        /* (level 5 courses run to ~5600 segments: at 4096 the map lost the last miles) */
typedef struct RrCourseMap {
    int n;                                  /* segments recorded (from the start line to a little past the finish) */
    int finish;                             /* segment of the finish line (-1 = not found) */
    float curve[RRC_MAX];                   /* change of the road's lateral slope over the segment (the game's curve value of the main carriageway) */
    float width[RRC_MAX];                   /* road width in the same lateral units (the scale for the curves) */
    float sep[RRC_MAX];                     /* split road: lateral offset of the second carriageway from the first (0 = one road) */
} RrCourseMap;
typedef struct RrCourseProgress {
    float player;                           /* player's distance to the finish line in segments (the game's own value, rider + 0x1f8) */
    float miles;                            /* the same in miles */
    int nRivals;
    float rival[64];                        /* the other riders' distances to the finish line in segments (up to 50 opponents + the police: race\rider_slots.c) */
    int target;                             /* Big Game bounty (race\arsenal.c): the rival[] entry to take out, -1 = none in this race */
    int targetDone;                         /* 1 = taken out */
    char targetName[32];
    float wingDx[3];                        /* how far a wingman is to the player's right, metres (the HUD's arrow) */
    int wingHp[3], wingM[3];                /* the player's wingmen (race\rules.c rr_WingInfo): health percent (-1 = not riding) and metres behind the player (negative = ahead) */
    unsigned wingId[3];                     /* ... their records (the 3D pass's ids: is he in the picture) */
    int targetChar;                         /* the target's character 1..8 = its gang's symbol (data\mod\shop\gang_<n>.png), 0 = none */
    int medikits;                           /* Big Game supplies on board (-1 = not a Big Game: no item HUD) */
    int nitro;                              /* nitro charges left (-1 = no nitro on this bike) */
    int autoMed;                            /* the auto medikit is fitted */
    int medKey;                             /* the medikit key's letter */
    int adrenaline, adrKey;                 /* adrenaline shots left, their key */
    int adrLeft;                            /* race ticks of the running shot (0 = none) */
    int healAge;                            /* race ticks since the last medikit (-1 = none) */
    int scanner;                            /* a police scanner works this race */
    int cop;                                /* the rival[] entry of the police (-1 = none) */
    int vrN;                                /* the VR Goggles charm (user 2026-12-20): the riders to label - their records (RrGpuQuad.objId), health percent and gang (1..8, 0 = none, RRV_*) */
#define RRV_SHOWN 5   /* labelled at most: the nearest to the player (user 2026-12-23 "only show the closest ones to the player maybe 5 at most") */
#define RRV_MAX 72   /* (the whole field - 50 - , the police, wingmen and assassins; 20 until 2026-12-23: riders past the 20th had no label) */
#define RRV_COP 9
#define RRV_ASS 10
#define RRV_OWN 11   /* the player's own gang: his logo */
    unsigned vrId[RRV_MAX]; int vrHp[RRV_MAX], vrGang[RRV_MAX];
    int taserAge;                           /* ticks since the taser last hit someone (-1 = not this race): the lightning is drawn for a moment after it */
    int taser, taserMax;                   /* the taser: its charges left / the most (-1 = not owned) */
    int ascanner;                          /* the assassin scanner works this race (user 2026-12-20) */
    int ass[2];                             /* the rival[] entries of the assassins on the course (-1 = none) */
    int blockKey;                           /* the block / parry key's letter (every race; 0 = no guard HUD) */
    int guarding;                           /* 1 = the block key is held */
    int guardAge, guardKind;                /* race ticks since the last blow turned (-1 = none), 1 blocked / 2 parried */
    int wpnPad;                             /* (was the weapon's condition: gone, user 2026-12-26) */
    int wpnAge, wpnEvent;                   /* race ticks since the last weapon event (-1 = none): 2 stolen, 3 not taken (owned), 4 not taken (two carried), 5 a stolen one broke */
    char wpnName[24];                       /* the weapon of the condition / the event */
    int wpnAlt[2];                          /* the two other choices of the weapon switch - of fists and the two weapons at hand (-1 = none) */
    int wpnIdx, brass;                      /* the weapon carried (arsenal_api.h g_rraWeapons; its picture), the brass knuckles' level (0 none, 1..3) */
    int itemSel;                            /* the item HUD's selection: 0 medikit, 1 adrenaline, 2 repair kit */
    int repairKits, repairAge;              /* repair kits left; race ticks since the last one was used (-1 = none) */
    int useKey, nextKey;                    /* Use item / Next item keys */
    int itemNoAge;                          /* race ticks since a Use item found nothing to use (-1 = none) */
    int nitroExtra, ammoGain;             /* the charges from nitro packs left, used after the bike's own (they are in `nitro` too) / the shots an ammo charm just gave back (0 = none lately) */
    int rulesAge;                           /* race ticks since the rules' message (race\rules.c: an assassin, a bribe, a grudge; -1 = none) */
    char rulesMsg[64]; int rulesGood;       /* (rulesGood: 1 = good news, drawn green) */
    int launch;                             /* the start countdown: the player's revs 0..1000 (race\player_control.c rr_LaunchTick), -1 = not in the countdown */
#define RRL_RED 825   /* the needle at the dial's red line (src\ui\hud.c rr_HudTick): a perfect start */
#define RRL_GOOD 680   /* just short of it: a good one */
    /* the bounties accepted (race\rules.c rr_JobsHud; user 2027-01-02 "show Bounty accepted x/y on the level and show the targets above the enemy riders and in the list on the right"): kind 0 a leader,
       1 a gang's riders, 2 the crash job, 3 chaos; so many done of so many; the gang (0 = none); off = its own gang was touched; the nearest target's metres behind the player (negative = ahead) and to his right,
       jobNear 0 = none left on a bike */
    int jobN, jobKind[4], jobHave[4], jobNeed[4], jobGang[4], jobOff[4], jobNear[4], jobM[4]; float jobDx[4];
#define RRB_MAX 24
    int btN; unsigned btId[RRB_MAX]; int btKind[RRB_MAX], btGang[RRB_MAX];   /* the riders who count, nearest first: their records (RrGpuQuad.objId), the job they are marked for (kind above, a leader before a gang before anyone), their gang */
    int guardSide;                          /* the guard pose (ddraw\hdrider.inc): -1 the nearest rival on the left, 1 on the right (race\arsenal.c) */
    int guardHits, guardHitsMax;            /* blows blocked within the last 5 s, and how many break the guard */
    int guardBroken;                        /* race ticks the guard stays broken (0 = not broken) */
    int taserOut;                           /* 1 = the player is firing the taser (it is in his hand) */
    unsigned taserHitId;                    /* the rider it hit last (his record, RrGpuQuad.objId): the lightning runs over him while taserAge is small */
    int ranged;                             /* the ranged weapon equipped (arsenal_api.h RRA_TASER / RRA_STARS; 0 = none): taser / taserMax / taserOut / taserNoAge are its */
    int starAge, starFly;                   /* race ticks since a ninja star left the hand (-1 = none in the air) / ticks it flies (it is drawn a few more: the impact) */
    unsigned starId;                        /* the rider it hit (his record, RrGpuQuad.objId; 0 = nobody, so far) */
    int reload, reloadTicks;                /* the Uzi's new clip going in: race ticks since the old one ran out (-1 = not reloading), of so many */
    int taserNoAge;                         /* race ticks since the taser key did nothing - empty, or nobody in reach (-1 = none) */
    int chN;                                /* the scanner's chasers (user 2026-12-23): the police riders and the assassins on the course, 0 without a scanner */
    unsigned chId[4], meId;                 /* their records (RrGpuQuad.objId), the player's own */
    int chKind[4], chM[4], chDx[4];         /* 0 police / 1 assassin; metres behind the player (negative = ahead); how far to his right, x 1/256 of 0x1000 across the road */
    int taserMid;                           /* 1 = the arm that fires is half way (on its way out or back): drawn with the lowered-arm pose (ddraw\hdrider.inc); 2..4 = the gun's kick: the arm bent a little, more, most; 5 = out again after it */
    int aimStep, aimAge; unsigned aimId;    /* the secondary weapon aimed (user 2026-12-24): how far round the arm is (0 out to the side .. 9 straight ahead, 10 degrees each); the rider aimed at (his record,
                                               RrGpuQuad.objId; 0 = nobody) - the reticle - and race ticks since he is */
    int zapN, zapAge[4], zapLeft[4], zapDir[4];   /* the riders stunned by the taser (race\arsenal.c ZapStart): race ticks since, ticks left, the side he veers to (1 right) */
    unsigned zapId[4];                      /* their records (RrGpuQuad.objId) */
    unsigned copTzId[2], copTzHit[2];       /* a police rider with his taser out (his record; 0 = none) / the rider he hit last */
    unsigned copTzArm[2];                   /* a police rider with charges left (his record): his baton is live - it glows whenever it is out */
    int copTzDir[2], copTzAge[2];           /* the side he holds it to (1 right) / race ticks since it hit (-1 = not lately) */
    unsigned asThId[2], asThTgt[2];         /* an assassin throwing a bo-shuriken (his record; 0 = none) / the rider he throws at */
    int asThDir[2], asThAge[2], asThFly[2]; /* to which side (1 right) / race ticks since it left his hand (-1 = still in it) / ticks it flies */
    int asThGun[2];                         /* 1 = it is an Uzi, held out at him (level 5): asThAge since its last shot, -1 none yet */
    int asThHit[2], asThLat[2];             /* 1 = it landed / how far across the road the two are, x 0x1000 */
} RrCourseProgress;

/* True-3D world (analysis\TRUE3D_PROJECT.md M4; game side src\render\world3d_feed.c, shim src\platform\ddraw\world3d.inc).
 *   RR_World3DWanted()          race start: the shim wants the 3D world (GPU race + Video Options)
 *   RR_World3DLoad(path, live)  race start: the course file (RR_EXTRACT format) for this race; live = the game's own road as the set-up generated it
 *                               (to refuse a wrong / stale file); 1 = the shim draws the world from now on
 *   RR_World3DFrame(cam)        every race frame (with RR_GpuSceneBegin): the game's camera
 * The game then leaves the world polygons it replaces (road, roadside, scenery sprites) out of RR_GpuQuad; riders, traffic, debris still come that way. */
#define RRW_LIVE 128
typedef struct RrWorld3DLive {
    int piece0;                             /* road position of live piece 0 (= the file's piece 0) */
    int n;                                  /* pieces below */
    int curve[RRW_LIVE], hill[RRW_LIVE], edgeL[RRW_LIVE], edgeR[RRW_LIVE];   /* carriageway A */
} RrWorld3DLive;
typedef struct RrWorld3DCam {
    int viewPos;                            /* road position (24.8) where the view starts (g_camRoadPos) */
    int camX, camY;                         /* camera lateral position and height above the road (g_camLateral / g_camHeight) */
    int centreX, horizonY;                  /* projection centre in frame pixels (half the frame width, 90 projection units down) */
    int frameW, frameH;                     /* frame size in pixels */
    int pxPerUnit;                          /* frame pixels per projection unit: the projector works in a 320-wide space, hi-res races double it (2) */
    int half;                               /* split road: 1 = the view's lateral reference is carriageway B (g_viewOnRoadB) */
    int nSeg;                               /* the original's projection of the view segments, near to far (lane record of rr_rvSeg[i]): */
    struct { int depth, cx, ry, s; } seg[80]; /* depth (1/256 segment, +0x18), screen x of lateral 0 (+0x48), road surface y (+0x4c), scale (+0x20): 16.16 projection px */
    int ringBack;                           /* road position (24.8) of the road ring's back piece (g_roadRingBack) */
    const void *ring[RRW_LIVE];             /* the ring's piece records from the back (road_types.h RoadPiece; read only): the decoration the course file cannot
                                               have (wall corners, terrain heights: generated from time-animated records, so they depend on when a piece was made) */
    int raceTime;                           /* the game's race clock (g_raceTime, ticks): what moves by itself in the world (the trams) runs on it, not on frames drawn */} RrWorld3DCam;

#endif
