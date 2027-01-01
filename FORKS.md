# Fork problems: the checklist

Every fork bug seen so far, so that a fork change or a fork note is checked against all of
them, not only the symptom the note describes. **Run through the whole list after any change
that touches forks** (course3d.h fork code, world3d.inc split pieces, road/course_edit.c,
courseedit.c fork hooks, AI / traffic / spawns) **and before marking a fork note done.**
Add a row whenever a new fork bug turns up.

Words: road **A** = the left / main carriageway, road **B** = the one that turns off.
**Split** = where B leaves A, **join** = where B comes back, **gore** = the wedge at the
split's nose, **inner side** = each road's side facing the other road.

## How to look at a fork

- Shots on both roads, level 5 (both forks; see memory "level 5 for forks"):
  `analysis\pch_fork_shots.ps1 -Track <t> -Level 5 -Segs <split>,<middle>,<join> -Tag <tag> -Roads @('A','B') -Env @{RR_WIDE_DIR='<repo>\data\mod\widescreen'; RR_W3MESH='0'}`
  Pictures go to `analysis\headless\<tag>\<road>\gpu\`, logs to `analysis\headless\<tag>_runs\`.
  Take shots at the split, a few pieces into it, the middle, the last pieces before the join,
  and just past the join, **on both A and B**.
- Fork extents: Course Editor `CE_FORKDUMP` (pieces, fit flag); `RR_ROWLOG=1` (cross-sections).
- Logs: `RR_AIFORKLOG=1` (AI road choice), `RR_SPAWNLOG=1` (traffic / riders placed),
  `RR_POSLOG=1` / `RR_POSLOGALL=1` (positions), `RR_BIKELOG=1` (player every frame),
  `RR_PLAYERHITS=1` (what knocked the player off), `RR_CLAMPAT` / `RR_CLAMPLOG` (fork rows).
- Known forks: Sierra (t2) fork 1 ~482..1011 and fork 2 2594..2874; City (t1) 2986..3264;
  Napa (t4) fork 1 around piece 697; Pacific Highway (t5) ~1350 and ~1400 (ways swapped) and
  fork 2 ~1678..1691; Peninsula (t3) track's own splits 1044..1443, 3028..3380, 4080..4925
  (made one road by CE_PENUNFORK). Check with CE_FORKDUMP: edits move them.

## The checklist

Each row: what it looks like / what caused it before / where to look.

### Road surface and shape
1. **Hole or gap beside the road at the split** (sky / far land showing). Before: A's inner side
   cut at the half-way line while B wasn't built; skirt holes. Look: C3_InnerClamp, skNo, C3_FarLand.
2. **Seam between the roads where they touch** (a strip, a raised kerb, a dark band). Before:
   median mound raised along the seam (6d984da), no road strip under the shared edge. Look:
   fitted forks (bfit), median code, JOINFILL.
3. **Join at a sharp angle instead of easing in**, or lane markings still there past the join
   (yellow lines). Before: Pacific Highway 1350 / 1691 notes. Look: C3_JoinEase, C3_SmoothB,
   CE_FORKSMOOTH, CE_FORKOUT pieces.
4. **Half a road on a single-road split** (missing right lanes, riders on the verge). Before:
   Peninsula's track splits with only A's half (2b1f6e6). Look: CE_PENUNFORK, g_optNoTrackForks.
5. **B jittering / phantom sideways push on the bike while riding B.** Before: B's path not
   smoothed (039029b, 154d41c). Look: C3_SmoothB, CE_FORKSMOOTH. Check RR_BIKELOG lateral.
6. **Camera thrown back / swinging to A's lanes inside the fork.** Before: course block changes
   inside a fork; W3Refind near B's end (0d2b0ed, 2f29a57).
7. **Lanes uneven between A and B**, wrong lane counts after the join. Look: PlanForkLanes, CE_FORK4.
8. **B running too close to A / overlapping it mid-fork.** Look: C3_PushB, C3_MIDREACH.
25. **B's turn off A an S** (it swings out, then back, in its first few pieces). Before: City 2984 (note
    2026-12-17 "smoothen this road turn please"): C3_SmoothB fades out over B's first C3_BSMOOTHEND
    pieces, and there B's distance from A grew 36, 114, 186, 202, 171, 135 a piece. Look: C3_SplitEase
    (one Hermite curve over C3_SPLITEASE pieces where the distance bends both ways; RR_JOINLOG logs
    "splitease"), RR_BHEADLOG=1 (B's turn a piece), RR_OLDSPLITEASE=1 as before.

### Scenery
9. **Scenery on the other road or in the lanes** (buildings sticking out over B, props, trees,
   houses, trunks registered across the lanes). Before: City 3236 building on B, Sierra trunks,
   PCH props in the fork's lanes. Look: C3_ForkBAcross, C3_ForkBlocks, C3_Obst's road-edge refusal,
   CE_FORKPROPS.
10. **Invisible obstacle** (player knocked off with nothing visible). Before: gore rails and nose
    barrels solid (a0801f4). Check: RR_PLAYERHITS=1 says what hit. Look: C3_ForkGore, C3_RailCrash.
11. **Rails doubled or segmented at the gore**, or swinging across the lanes at the join. Before:
    PCH 1350, Peninsula 3381. Look: C3_ForkGore, C3_GuardRail.
12. **Grass tufts missing on B** (or on one side). Before: tuft density and the >9000 cut-off
    measured from A only (a0801f4). Look: W3GrLatMin, T->fork in world3d.inc.
    Tufts of the road left out hanging in the air (PCH fork 2, 2972): W3GrassGpu, W3GrChunk.nA (a
    split piece's tufts are kept A's first, then B's; the hidden road's part is not drawn).
13. **Inner side wrong** (lawn instead of pavement on a street fork, snow bank on the inner side,
    footpath / kerb on a merging side). Look: CE_FORKCITY, C3_InnerClamp.
14. **Sky / far land wrong on B** (sky follows A's heading). Before: PCH fork 2 (9ef8c72).
23. **A removed fork's scenery left behind** (junction signs with no fork, a barn / tower on the verge of
    the road left wide where B split off). Before: Napa 2917 note (2026-12-16, fork 2 dropped by
    CE_TFDROP). Look: course3d.h C3_StaleForkSign (HWYJN* with no layout-2 piece within 150),
    C3_OffRoad (big pictures 80 off the road's edge). RR_OLDOFFROAD=1 shows the old placing.
    Also signs, lamp posts, a phone, trees standing IN the widened road (2026-12-17 Napa 2895 / 2956 /
    3056 notes; HWYJUNC2 is not HWYJN*, so it stayed): C3_OutOfRoad moves a standing picture whose foot's
    middle is on a single road out past the nearer edge (not the City; cones, tyres, roadkill, heaps,
    barricades kept). RR_ONROADLOG=1 lists every move, RR_OLDONROAD=1 as before.

26. **Gore rails running on past the nose** across the ground between the roads, into a building
    (drawn in A's frame, they stop matching B's kerb once B is far off). Before: City 3008 B (note
    2026-12-17). Look: C3_ForkGore - in The City only while C3_Gap < C3_CITYGORE (RR_OLDCITYGORE=1 as before).
27. **A step in the inner side where the paving between the roads ends** (flat paving, no kerb, then a
    footpath with a kerb and a building row all at once). Before: City 3009 B (note 2026-12-17): CE_FORKCITY
    paved wherever the centres were under 5000 apart, B's path since moved - redone over 2984..3030 with
    CE_FORKCITYD=3000 / CE_FORKCITYR. Check: CE_SIDEDUMP="<k0> <k1> <side> 1" (sk 4 paving, sk 0 street).
28. **The course's own object rows left on a footpath at the split** (CE_FORKPROPS moved them off the
    road): City 2986 B chevron barrels CONTNBY2 (note 2026-12-17 "Why is this here?"). Find them with
    RR_SPRLOG=* (logs "row <name> piece <k><A|B>"); take one out with CE_ROWDROP="<piece> <half> <path>".
29. **Lit fork signs missing, in the road, or behind something** (2026-12-26): course3d.h C3_ForkLights puts three pairs 100 / 64 / 28
    pieces before each first split piece, both verges, on the single road only (so once for A and B); a side with a side street or
    tunnel there moves up to 9 pieces. The signs follow the split pieces, no course edit needed. Check: RR_FORKLIGHTLOG=1 (three
    "fork light" pairs a fork), pictures with RR_DUMP_PIECES="<k>,<k>" + RR_DUMP_GPU. RR_NOFORKLIGHTS=1 = without.

### Traffic, riders, objects
15. **Cars or riders jumping across the road** ("zoom from left to right") or driving on the wrong
    road. Objects must stay on their own road through the whole fork. Napa fork 1 B (note 021838_638,
    2026-12-16): logged with RR_W3OBJLOG and RR_TRAFFIC=3 - nothing changed road or lateral at the split, in the
    middle or at the join; on B all traffic runs one way (A keeps the oncoming lanes). Look: rr_World3DObjHalf (world3d_feed.c, the section's half at +0x36),
    world3d.inc RRQ_ONB keep logic (`s->lat > halfA.edgeR`). Check: shots run with
    `RR_W3OBJLOG='<from> <to>'`, `RR_W3FLIPLOG=1`, `RR_TRAFFIC=3` (enough cars), then
    `python analysis\fork_objjumps.py <calls.log>` lists every car / rider that jumps sideways or changes road
    (local script, not in git). `RR_TESTLANE=1` forces the player onto A but rides the oncoming lane: hits there are head-on cars.
16. **Cars / bikes on the other road not drawn** while riding B. Before: City (8c6feca,
    RR_OtherHalfShown).
17. **AI crashes or picks no road** at a fork. Before: AI picks its road 40 pieces early
    (2f29a57). Check: RR_AIFORKLOG.
18. **Things from one road colliding with the other road's riders.** Both halves keep the game's
    half bits (A 13, B 2).
24. **Hitboxes view showing A's solid things in B's lanes** while riding B (red columns, no picture).
    The solid-thing tables are A's only (C3_Obst c->obH) and riders on B are never checked against
    them (player_control.c PlayerOnB, physics.c), but W3ObstShow drew them at A's laterals in B's
    frame. Before: Napa 865 note (2026-12-17, A's dirt boulders from C3_DirtRocks ~18000 away).
    Look: world3d.inc W3ObstShow (g_w3camB && layout 2: skipped), RR_OLDOBSTSHOWB=1 as before.
29. **A fork's roads running the wrong way** - a yellow centre line on a road meant to be one way, a
    car on B's verge (B's oncoming lane where none should be). Before: Pacific Highway fork 1401..1699
    B (note 2026-12-17 1598): two-way since CE_FORKTWOWAY (2026-12-13); now A (left) all oncoming, B
    (right) all ours - CE_FORKONEWAY="<piece> <path>" (courseedit.c ForkOneWayAt: the road on the left
    oncoming, its lane grid at its right lane edge; the edges kept). Check: CE_SIDEDUMP's "lanes" line
    (lane L/R per road), RR_W3OBJLOG + analysis\fork_objjumps.py (cars on A: q falling, inside A's edges).
30. **A car stopped for good at a one-way fork's join** - an oncoming car from the two-way road past
    the join meets roads with no oncoming lane. Before: Sierra fork 1 (386..769, all ours on both
    roads; 770 on two-way) note 2026-12-17 766: HONDAC06 stood at 769.89 on A (lanes 0/512). The
    rule (user 2026-12-18): the 4-lane road before a fork is two-way with a yellow centre line, its
    left lanes become A (all oncoming), its right lanes B (all ours). Sierra 0..385 was 4 lanes all
    ours and both fork roads ours - fixed with CE_FORKRULE="<piece> <path>" (courseedit.c ForkRuleAt:
    the centre line where A and B divide on every piece before / after that spans it, then
    ForkOneWayAt). Check every fork with CE_FORKLANES=1 ("forklanes" lines). Change only the course
    the note is on (user 2026-12-18) - Pacific Highway 2939 (both roads two-way) breaks the rule
    too, left as it is. City 2984 (A 512/256: one ours lane on A, the line at 0 before) fixed on
    the user's yes 2026-12-18: CE_FORKRULE=3100, the line at 250 (3 oncoming + 2 ours), A all
    oncoming. Where the road widens to the fork / narrows after the join (City 2944..2953,
    3305..3318) the line eased with the right lane edge, ours kept 2 lanes (ForkLineEase; the
    first try stepped the line 250 sideways in one piece). Derive rounds the road's edges to whole
    lanes from the line - the ease puts the old edges back, or the tarmac widens.
31. **B widening over A's lanes in its last pieces** - the two roads' surfaces on each other at the
    join, lane lines crossing, a hole / triangle in the road. Before: Sierra fork 1 (note
    2026-12-18 756 "the lanes are all out of whack ... 4 clean lanes and yellow line in the middle"):
    B at 761..765 offset 250 (3 lanes), 766 offset 0 (4 lanes), 767..769 an oncoming lane back, its
    left edge from 500 to 0 - over A's 0..500. Fixed with CE_BJOIN="761 769 760 <path>"
    (courseedit.c ForkBJoin: B's lanes, offset and edges as piece 760's to the join), as Sierra's
    other fork (2594..2873: B the same to the join, A's inner shoulder narrowing to 0). Look:
    CE_TESTLANEDUMP over the last 20 pieces - B's offset / lanes / edges must not change.
32. **Two rails on A's inner side at the gore** (a smaller beam in front of a bigger one). Before: Napa
    fork 699..997 (note 2026-12-18 981): C3_ForkGore's beam facing A plus A's own side-structure rail
    (kindArg[0] 5, bit for that side) - now the gore's A beam is left out where A has its own
    (RR_OLDGOREDOUBLE=1 both). Look: RR_GORERAILDBG=1 / 2 (no gore beam A / B), RR_NOGORE.
33. **A bike left lying on B comes in from the right, then slides across to its place.** Before: Napa
    fork 699..997 (note 2026-12-18 796 "This bike here warped into view", "popped in from the right and
    moved to the left"): a thrown rider's bike is drawn by his rider record's hook rr_RankSpriteDraw,
    which world3d_feed.c rr_World3DObjHalf did not give a carriageway (no RRQ_SPLIT) - placed by A's
    lateral. Now it has one, and its lateral (rr_World3DObjInfo, RRO_NONE), as a riding bike
    (RR_OLDLYINGBIKE=1 as before). Look: RR_W3OBJLOG logs RRO_NONE objects on a split too. Any new
    draw hook of an object that can be on a fork belongs in rr_World3DObjHalf.
34. **An object's lights / tracks / blood / spray on the other road, beside it.** Before (audit
    2026-12-18, "double check all lateral handling for all forks"): world3d.inc put the headlight
    cones, cop light, tyre tracks, blood, dirt / water spray and the hydrant hit of every object at
    its lateral on the CAMERA's road (W3Fr) - one on the other fork road got them on this one, the
    gap between the roads away. Now W3SprFr(oflags): its own road (RR_OLDSPRFR=1 as before). Look:
    any C3_PointF(..., W3Fr(), q, s->lat, ...) of an object is this bug - use W3SprFr(s->oflags).
    Audit result (RR_HOOKLOG=1 logs each draw hook and its section's half): in a race only
    rr_PlayerSpriteDraw / rr_ShadowMarkerDraw / rr_RankSpriteDraw / rr_RoadsideObjectDraw are on
    fork pieces, all four now in rr_World3DObjHalf (rr_ShopBikeDraw: static, no section, off the
    forks); RR_W3OBJLOG over every fork of City, Sierra, Peninsula, Napa on both roads: no lateral
    jump at any split / join (the lateral keeps one reference across them).
35. **Props on B don't knock anyone off.** Before: course3d.h C3_Obst recorded nothing while B was
    built (obH), and the game skipped the check on B (player_control.c PlayerOnB, physics.c half 2)
    - B's trees, rocks, posts were ghosts (user 2026-12-18 "Props on road A or B should knock the
    rider off"). Now each solid thing is tagged with its road (ob[4]: 0 A / the one road, 1 B); on a
    split piece a rider is checked against his own road's only (world3d.inc RR_ObstacleAtB, the
    player and the AI; B's AI from 40 past B's own edges, as a single road); the Hitboxes view shows
    the camera's road's. RR_OLDOBSTB=1 as before. Look: RR_OBSTLOG=1 logs "N of B's, ... from B 1,
    from A 0" at the start and "road 1" on each B hit. A and B often each have their own copy of a
    prop at the same lateral (the sides both build) - expected, not a doubled hit.
    2026-12-20: NONE OF THIS RAN until then - RR_ObstacleAtB was only exported as _RR_ObstacleAtB@12
    (no line in rrddraw.def), the game's GetProcAddress got NULL and skipped B (player and AI). Now in
    the .def. Level 5 City, RR_TESTFORKB=1: 5 AI riders knocked off on B (3204..3219, B's left paving,
    lat 135..207) vs 0 with RR_OLDOBSTB=1. A shim export the game looks up needs its .def line.
36. **A rider on the paving between the roads rides through the other road's props.** Before (note
    2026-12-19 City 3240): row 35 checked a rider against his own road's only - the gore paving's
    sign posts, newspaper boxes are A's, a B rider there passed through them. Now on a split piece
    the other road's are taken to the world and measured along / across the rider's road
    (world3d.inc W3ObstIn, pairA / pairB), none inside his own lanes (RR_OLDOBSTX=1 own road only).
    Look: RR_OBSTLOG=1 "hit the other road's", and at the start "N of A's in B's lanes" (all five
    courses: 3 of ~12600, where the roads still touch at a split - skipped by the lanes rule).
37. **A car flagged for one fork road drawn in the other's wall.** Note 2026-12-19 City 2998: an A
    car (lane 125) appeared on B's frame at 125 = B's left pavement. Not reproduced; guard: a car
    flagged for a road whose lateral is 40 past that road and inside the other's lanes is drawn on
    the other (world3d.inc W3MapObj, one lateral reference). RR_OLDCARROAD=1; log "w3carroad".
    STILL OPEN (2026-12-19 later, level 5 B runs `pch_fork_shots -Track 1 -Level 5 -Roads B` with RR_TESTNOWRECK=1,
    RR_W3OBJLOG, RR_W3LOGCAR): A's cars, flagged A and inside A's lanes (TERCLC09 q 3000 lat -125, PORCHC06 q 3239 lat 125),
    are drawn at the far left of B's view over the paving / in front of building fronts; A and B centres ~2970 apart at
    3001 (RR_W3LOGCAR A x 995327 z 297899, B x 992667 z 296573). Also seen: A's objects first queued ~30 pieces ahead
    while on B (the game's object range, RR_OtherHalfShown) - notes 3204 / 3246 "popped in from the left".
    Not yet worked out whether A's road / buildings between are drawn wrong or the cars' place / depth is.
    FIXED 2026-12-19 (later): the cars' place. Near the camera (objDepth 3 .. 6) W3Place blends from the game's own
    projected place to the true-3D one, and the game's place is on the CAMERA's road - the other road's lane 125 is this
    road's left paving, a block away from where the car really is. An object on the other fork road than the camera's
    (W3MapObj sets g_w3mapOther) is now placed in true 3D at every depth. RR_OLDOTHERNEAR=1 as before. Seen: level 5 B,
    seed 7, piece 3204 - the old build draws A's car at the far left edge, the new one does not.
38. **Painted terrain on an inner side past the nose: flat paving over the lane, no kerb.** Note 2026-12-19
    City 3001 B "the sidewalk here is wrong": t1.rrc RrcExtra.sideKind = 2 (terrain) on A's right and B's left
    over the whole nose 2984..3001 (an earlier fix had cut it back from 3008). From 2994 B is ~1800+ from A, but
    its left side stayed terrain: its paved road-side strip lay flat at road level and reached ~50 into B's left
    lane - the rider (lat 282, camera 335) rode on paving, the kerb only starting at 3002. Data fix: B's left
    sideKind 0 (street: kerb + footpath) from 2994 (backup t1.rrc.bak_20261219_before3001); A's right kept
    terrain (a street side there puts buildings between the roads). Look: RR_SECDUMP="<from> <to>" logs both
    halves' sections and their editor extras (sideKind, walk, gutter, lift, cells) at load.
39. **B's raw curves an S in its last pieces: the bike thrown sideways riding straight, though the road is drawn
    smooth.** Note 2026-12-20 City 3262 B ("laterals are all messed up it moves the bike too much even going straight"):
    B.curve over 3255..3262 was -25 -64 -65 -29 +24 +61 +58 +19 (the fork's closing correction piled at its end); the
    game's bend push (RR_BIKELOG `cv`) took the bike from lateral 267 to 532 and back to 280 in 8 pieces, while True 3D's
    B (C3_SmoothB / C3_JoinEase) closed on A smoothly. Data fix: CE_BSMOOTH="3230 3262 <path>" (courseedit.c
    SampleBSmoothH - a stretch ending on B's last piece now smooths into the joined road's curves, its end not eased;
    RR_OLDBSMOOTHEND=1 as before), B's turn and place at the join kept (backup t1.rrc.bak_20261220_beforejoin3262). Check:
    CE_TESTFORKLOG (cb column) over B's last 40 pieces, RR_BIKELOG on B through the join.
    The same at B's entry (user 2026-12-20 "when entering the fork path b its rough the strafing is obvious there"):
    2984..2992 +15 +56 +60 +24 -27 -58 -58 -19 +10 - CE_BSMOOTH="2984 2997 <path>" (a stretch from B's first piece smooths
    out of the road before the split), now +2 .. +22 .. -15, steps 13 at most; B's place from 2998 on as before (backup
    t1.rrc.bak_20261220_beforesplit2984). A longer stretch (2984..3015, or B's middle 3016..3229) moved B up to 200 / 751
    nearer A - A's inner-side building flush against B's rail at 2994 / 2998: keep the stretch short.
    The editor's Errors list now flags it: "road B pushes the bike sideways" where B.curve changes by more than
    CE_STRAFE (20) in a piece (courseedit.c CeStrafe). 2026-12-20: City none; Pacific Highway 3178 (one jump of 37) left.
40. **City join: a dark wedge between the roads, and no centre line until the one road.** Same note ("this terrain looks
    messed up. the yellow should go to the middle of the join"): A's lanes stop at the line half way to B, B's at its own
    lane edge - on B's last piece 126 and 250 at its near end; the merge strip (4 under the road, darker) showed between. A
    has no lane right of its centre line (all oncoming, row 30), so no yellow until 3263. Now where the streets touch (no
    gore rail: C3_ForkTouch) and on B's last piece, A's surface runs on to B's lanes and the yellow lies on B's left lane
    edge (course3d.h C3_Lanes; RR_OLDJOINYELLOW=1 as before). Check: RR_TESTMERGERED=1 / 2 (the strip red / not drawn),
    RR_LANELOG="<from> <to>". Left: seen from 3264 (past the join) the line behind the bike is white for about a piece -
    there before as well.
    Follow-up (notes 2026-12-20 02:26 City 3262 "the yellow is going on an angle here", "the whole map moves right from
    Path A"): on B's last piece the line's far end took the next piece's laneEdgeL - that piece is the one road (halfA),
    its left lane edge is A's left kerb, so the yellow ran diagonally across A's lanes. Now it ends on the one road's
    centre line (laneEdgeL + laneL; RR_OLDJOINYEND=1 as before). Check from A too (a camera on A at 3261 looking ahead).
41. **Where the streets part again: a black wedge across B's inner lane and under the footpath's start.** Note 2026-12-20
    City 2997 ("seems angled can you fix the heights here and smooth them out"): B's inner lane runs on to the half-way line
    while the streets touch (C3_Gap < 1800, row 40), and its gutter dip goes with it; on the last such piece (2996) the far
    row was flat out to -788 while the next piece's lane started at the kerb (250) with the gutter dipping there - a step
    with the void showing through. Also the footpath starting on 2997 had no end face over the merge cells. Now the lane runs
    on to the line only at an end shared with another such piece, and the footpath's first piece after the merge gets an
    end face (course3d.h C3_Lanes, C3_Roadside; RR_OLDMERGEEND=1 as before). Same check on the join side (3255..3262) and on
    A's inner side. Check: RR_LANELOG="2994 2998" (h 1 j 0: n / f ranges), RR_TESTMERGERED=1.
42. **Riders pinned on the rail at the join.** User 2026-12-24 City "the safety rail on the join and riders got stuck in
    it": the steering goal looks a piece ahead - past the join that is the one road, so a rider still on A made for the
    lanes on B's side, into the rail. Now his goal stays on his own road until he is past the join, 110 inside a fork
    road's edges (was 60), and he is well inside the road he takes before the split - on the dividing line a dodge sent
    him down the other one (race/ai.c rr_AiForkMargin, AiLookaheadGoal; RR_OLDFORKRAIL=1 margin 60, no own-road rule).
    Not near the split: there his own section is still A's while he is bound for B. Check: RR_AIFORKLOG="<from> <to>".
43. **The other road's oncoming cars on this road's pavement as they pass level with the camera.** Same note ("cars
    appearing on the wrong direction"), City 3009.. B: world3d.inc W3MapObj gave up where a corner is behind the eye
    (W < 1) and the game's own place - on the CAMERA's road - was used (what was left of row 37). Now one on the other
    road is not drawn there (RR_OLDOTHERNEAR=1 as before). Check: RR_DUMP_GPU_RANGE over City 3005..3045 on B, traffic 3.
44. **The bike pushed about on B** (rows 5, 39 again, "the bike was pushed around alot on path b"): B's raw curves still
    step up to 16 a piece mid-fork while the road is drawn smooth. The player's bend push on B is now the curve averaged
    over 8 pieces either side, and half of it (race/physics.c ForkBPush; RR_OLDFORKPUSH=1 as before). AI drive over City B:
    sideways travel 1711 -> 1005, direction flips 22 -> 7 (rows 42 and 44 together).
45. **Lanes out of order on the one road some way past the join.** User 2026-12-26 Sierra fork 1 ("after the fork joins there
    is some problem with the road there. Can you check the lanes following it"): the join (771) was 2 + 2 lanes round 500;
    at 820..828 the original's own change came through - the road two lanes to the left in 8 pieces, lane counts 0.5 + 3.4 on
    the way (the yellow line out to one edge and back), then 1 + 2 lanes to 946. Now 2 + 2 all the way to 961, the move eased
    over 780..860 (data: analysis\sierra_lanes772.py, backup t2.rrc.bak_20261226_beforelanes772). Check every fork 200 pieces
    past its join: `python analysis\rrc_lanes.py <course> <from> <to>` prints the lanes where they change - offset, laneL and
    laneR must not jump, and laneL / laneR stay whole lanes except in a plain widening.
46. **The bike slides off B though the road looks nearly straight** (rows 5, 39, 44 again). User 2026-12-28 Pacific Highway fork 2
    ("check the laterals movements ... see if they align to the road on path b"): B's path is fitted between A's ends (C3_FramesB),
    the push used the data's own curves - at 3130..3145 and 3162..3205 2 to 10 times the drawn bend: lateral 1800 on a road ending at
    500. Now every rider on B is pushed by the bend as drawn, half of it (race/physics.c ForkBPush, the shim's RR_ForkBCurve;
    RR_OLDFORKPUSH=2 the average of row 44, =1 the raw curves). AI over B 2941..3239: sideways travel 6598 -> 1454, 129 pieces
    outside the lanes -> 0; City and Napa B 0 too. Check: RR_BIKELOG=1 + RR_BHEADLOG=1 (raw `cv` x 1.5 = the drawn turn x 1000).
47. **A wedge of dirt, a kerb or a streaky strip between the two roads where they still touch.** The 2026-12-29 sweep (Sierra 385,
    2596): the sliver between A's and B's inner edges was drawn as verge, the filler strip before the barrels was a squeezed road
    picture, the inner kerb a purple line. Now touching roads' sliver is road surface (mergeMask), the filler strip has its picture
    at its true width, an inner kerb under 40 high lies flat (course3d.h). RR_OLDFKGROUND=1 the ground as before. Look at the first
    30 pieces after every split and the last 30 before every join, from both roads.
48. **Props standing in the gore.** Before: a wreck, a post box and a barrier in or through the rail (Sierra 760, 2860). Now none stand
    between the roads there, and a gore under 700 wide is verge all across (C3_GoreThin). RR_OLDFKGROUND=1 as before.
49. **City fork: rail on the road's edge, no sidewalk; bare grey shoulder** (3230 .. 3262). The gore rail stands only where the roads
    are close (limit 1500), the island between them is paved to where road A's half is 110 wide (C3_CityPaved: one answer for both
    roads), and B's lane facing A keeps its own edge there - stretched to the middle line it rose through the paving, a dark patch
    by the hydrant at 3244. The City has no guard rails but the gore's.
50. **The barrels at a fork's nose are meant to be there** (user 2026-12-29: "Safety devices" that keep riders off the rail's end).
    Never remove them. They are water-filled ones modelled in Blender now (C3_WaterBarrel, hd\rail\BARREL.png; RR_OLDBARREL=1 before),
    six at every fork, Napa too.
51. **A hole to the sky beside road B where the City's paved island meets the first footpath** (City 2994 .. 2996, seen from B;
    fork check 2026-12-30). The island's paving (C3_CityPaved) on a side that is already a street section was drawn by neither
    C3_Strip (it leaves footpath cells to C3_Roadside) nor C3_Roadside (it skips merge pieces). Now those cells carry
    `paveMask` and C3_Strip draws them. RR_OLDPAVEHOLE=1 as before. Look at the pieces where the gore rail ends, on both
    ends of the fork, from B.
    To photograph road A: RR_TESTDRIVE=ai + RR_TESTLANE=300 (test pictures ride B without it).
52. **Road B's gore rail standing inside B's lane** (City join 3236 .. 3250, the rider rode along the rail; user 2026-12-30
    "the path is not aligned to the road"). C3_ForkGore placed both rails across A's frame, B's edge worked out from the
    distance between the two middles (C3_GoreEdges): right only where the roads run parallel, up to ~90 units inside B's lane
    where they run at an angle. Now B's rail is drawn in B's own frame along B's own inner edge (C3_GOREIN off it); the pieces
    where the two rails meet at the nose are as before. RR_OLDGORERAILB=1 as before. Check: ride B through every split and
    join - the rail must stand off the tarmac, on the verge / paving, never crossing the edge line.
19. **Pedestrians, trams, water / holes, cobbles applied to the wrong road.** Before: tram only on
    A, painted hazards checked on the player's own road; inner-side pedestrians left out.

### Editor and data
20. **A fork lost on reload / not raced.** Before: City fork saved without its mark (99222e8);
    the track's own splits race as A only. Check CE_FORKDUMP after saving.
21. **B's edits applied to A** (or the other way round). Before: e67d6fe loader fix.
22. **Crashes near forks**: stale sprite slots after a rebind, division by zero on a collapsed
    side, shift-table indices (154d41c, 4a08c56).
53. **The dirt verge beside one road is gone: grass and the rail right at the lane.** Before: Napa fork 1, B's right side, 701 .. 725
    and 975 .. 997 (course scan 2027-01-01): the original data narrows B's outer verge to 10 units there. Filled in the drawn copy by
    C3_ForkVerge (course3d.h; RR_OLDFORKVERGE=1 as before). Check RR_ROWAT=<piece> with RR_ROWATB=1: outer - laneEdge under 224 on an outer side.
54. **A bare, dark, sharp-edged hill beside a fork.** Before: Pacific fork 1, B's left, 1569 .. 1585 (course scan 2027-01-01): C3_HillScrub skipped
    every split piece. Now both roads' hills get their scrub, the side between the roads only where they are 9000 apart (RR_OLDHILLSCRUB=1 as before).
    The hill itself (HILL12 / HILL13, 1530 .. 1577, left of both roads) is an earth cliff with a grass top now: C3_HillCliff (RR_OLDHILLCLIFF=1 as before).
