/* Display handling for the SDL3 renderer (included by rrddraw.c): window modes, scaling, filtering, V-sync and the persistent "Video Options" settings (the screen itself is videocfg.inc).
 *
 * The game always renders a 640x480 frame (g_w x g_h).  Everything here is about how that frame gets onto the monitor:
 *   mode      WINDOW (normal movable / resizable window), BORDERLESS (desktop-sized popup window), EXCLUSIVE (real display mode change to fsW x fsH @ fsHz)
 *   scale     ASPECT (largest 4:3 picture that fits, black bars) / INTEGER (whole-number multiples only, black bars) / STRETCH (fill the whole window) /
 *             WIDE (as ASPECT; menu pictures that have widescreen side strips fill the bars, menuwide.inc)
 *   filter    0 = sharp pixels (nearest), 1 = smooth (bilinear)          vsync  0 / 1
 * The same picture-to-window transform is used for races and menus: the game's RashButton child windows are invisible hit targets that sit at fixed 640x480 positions, so they are moved
 * and sized by the same transform (WsSync) and the game is told their ORIGINAL rectangles (HookGetWindowRect -> WsOrigRect); mouse messages sent to the main window are mapped back.
 * Settings are kept in video.ini next to the game (cwd); tests (RR_HEADLESS / RR_SCRIPT) neither read nor write it.
 *
 *   Alt+Enter / F11 = switch between windowed and the last fullscreen mode
 */
enum { VM_WINDOW, VM_BORDERLESS, VM_EXCLUSIVE };
enum { VS_ASPECT, VS_INTEGER, VS_STRETCH, VS_WIDE };   /* VS_WIDE = Keep 4:3 + the menu pictures' widescreen side strips where there are some (menuwide.inc) */
enum { RV_WIDE, RV_BARS, RV_STRETCH };   /* race view: Widescreen (wider field of view, picture keeps its shape) / Black bars (4:3 picture) / Stretched (4:3 picture fills the window) */
enum { DD_NORMAL = 33 };   /* the game's view: 33 road segments (Pseudo 3D always; test switch RR_DRAW_DIST=<n> on the game side, src\render\road_view_tables.c) */
#define W3_FAR 150   /* True 3D: the 3D world drawn 150 segments ahead (Far distance) */
/* gameplay rules (user, 2026-12-20: "Put flags for each thing below so they can be switched on and off"): Restroom > Game Options rows (modscfg.inc), video.ini keys
   g_ruleKey, all on by default; the game asks with RR_Rule (src\race\rules.c).  Test switch RR_RULES=<hex mask>: those on (bit r = rule r), the rest off */
enum { RULE_WEATHER, RULE_POLICE, RULE_GRUDGE, RULE_ASSASSIN, RULE_REP, RULE_BRIBE, RULE_BOUNTY, RULE_HARDCORE, RULE_N };
static const char *const g_ruleKey[RULE_N] = { "level_weather", "police_scaling", "grudge_riders", "assassins", "reputation", "police_bribe", "knockout_bounty", "hardcore" };
typedef struct VidCfg { int mode, winW, winH, fsW, fsH, fsHz, scale, filter, vsync, fsPref, race, map, fps, songs, videos, segpos, opp, tod, weather, dayMin, fog, road, weapon, bldgShadow,
    dist, grass, oshadow, refl, interior, ground, rscale, halfRate, gdist, halos, wxfx, glare, spray, traffic, police, hdEngine, hdRider, camFollow, rules, gtuft, mark[3], hdr; } VidCfg;   /* hdr: Video Options > HDR, 0 off / 1 on whenever the display has HDR on = the default (user 2026-12-30; rrddraw.c g_hdrOn; from the next start) */   /* mark: how the cops / assassins / wingmen are pointed out (gpuscene.inc HudMark) */   /* gtuft: which grass (world3d.inc W3GrType) */   /* camFollow: Game Options > Camera, 0 Road (the original) / 1 Follow bike (world3d.inc W3CamFollow) */   /* traffic: Game Options > Traffic, 0 Default .. 3 Rush hour (RR_Traffic); police: Game Options > Police, 0 Default .. 3 Relentless (RR_Police) */   /* winW/winH 0 = automatic size; fsPref = the fullscreen kind Alt+Enter switches to */
static VidCfg g_vid = { VM_WINDOW, 0,0, 0,0,0, VS_ASPECT, 0, 0, VM_BORDERLESS, RV_WIDE, 1, 1, 0, 0, 0, 14, 0, 0, 5, 0, .hdEngine = 2, .hdRider = 1, .rules = 0x7f, .gtuft = 1, .mark = { 0, 0, 2 }, .hdr = 1 };   /* map / fps = course map, FPS counter; songs = Sound Mix > Music (musicbox.inc, default off); videos = Video Options > Videos (videoplay.inc, default off);
   tod / weather / dayMin = True 3D time of day (0 Cycle, 1 Dawn, 2 Day, 3 Sunset, 4 Night), weather (0 Clear, 1 Rain, 2 Snow), race minutes per day of the Cycle (weather.inc; the race's Esc pause);
   segpos = Video Options > Segment tracker (rrddraw.c ShowRoadPos, default off).  scale / race are not options (2026-11-11, user): widescreen is automatic - menus Keep 4:3 with the
   widescreen mod's side strips (VS_WIDE) whenever the mod folder is there, races widescreen whenever the window is wider than 4:3 (RR_RaceBegin); only the test switches
   RR_MENUSCALE / RR_SCALE / RR_RACEVIEW change them.  The widescreen mod, its upscaled sprites, HD skies and clouds are always on when the folder is there (VidHdArt) */
static int GpuWanted(void);            /* gpuscene.inc: the race world will be drawn by the GPU */
static int VidHdArt(void);            /* menuwide.inc: a widescreen art folder (mod\widescreen) was found - the upscaled sprites and the clouds need it */
/* the game asks for the view distance at the start of every race (src\render\road_view_tables.c): always the original (True 3D draws its own distance) */
__declspec(dllexport) int __stdcall RR_DrawDistance(void){ return DD_NORMAL; }
static int g_inRace, g_seenRace, g_wideW;   /* g_inRace: a race is being shown (race view applies); g_wideW: width of the widened frame (0 = normal 640) */
static void VcTarget(int *tw,int *th);
/* the scaling rule in force now: menus Keep 4:3 (with the widescreen strips when the mod is there), races widescreen (a frame wider than 640 when the window is) */
static int VidScale(void)
{   if(g_inRace){ if(g_vid.race==RV_STRETCH) return VS_STRETCH; if(g_vid.race==RV_WIDE || g_vid.scale==VS_STRETCH || g_vid.scale==VS_WIDE) return VS_ASPECT; }
    { static int env = -2; if (env == -2) { const char *e = getenv("RR_SCALE"); env = (e && *e >= '0' && *e <= '3') ? *e - '0' : -1; } if (env >= 0) return env; }   /* test switch RR_SCALE=0..3 (tests do not read video.ini): 3 = Widescreen */
    return (g_vid.scale==VS_ASPECT && VidHdArt()) ? VS_WIDE : g_vid.scale; }
static int g_vidPersist, g_vidLegacy, g_vidExcl, g_vidCur=-1, g_vidHaveWinPos; static RECT g_vidWinPos; static char g_vidErr[96];
static float g_wsSx=1.0f, g_wsSy=1.0f; static int g_wsOffX, g_wsOffY, g_wsCw=640, g_wsCh=480, g_wsDirty=1, g_wsAppF=-1, g_wsAppV=-1;
#define VID_STYLE_WIN (WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_THICKFRAME|WS_VISIBLE|WS_CLIPCHILDREN|WS_CLIPSIBLINGS)
#define VID_STYLE_POP (WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN|WS_CLIPSIBLINGS)

/* ---------------------------------------------------------------- settings file */
static int VidClamp(int v,int lo,int hi){ return v<lo?lo:(v>hi?hi:v); }
static void VidSanitize(void)
{   { const char *e=getenv("RR_DISPLAY"); if(e && *e) g_vid.mode=atoi(e); }   /* override of Display mode (0 window, 1 borderless fullscreen, 2 exclusive): the recording
                                                                              (launch.json "Play (debugger) + record video") needs 1 - window capture cannot follow exclusive fullscreen */
    g_vid.dist=VidClamp(g_vid.dist,0,2); g_vid.grass=g_vid.grass>0; g_vid.gtuft=VidClamp(g_vid.gtuft,0,6); { int q; for(q=0;q<3;q++) g_vid.mark[q]=VidClamp(g_vid.mark[q],0,4); } g_vid.oshadow=VidClamp(g_vid.oshadow,0,1); g_vid.refl=VidClamp(g_vid.refl,0,1); g_vid.interior=VidClamp(g_vid.interior,0,1);
    g_vid.ground=VidClamp(g_vid.ground,0,1); g_vid.rscale=VidClamp(g_vid.rscale,0,4); g_vid.halfRate=VidClamp(g_vid.halfRate,0,1); g_vid.bldgShadow=VidClamp(g_vid.bldgShadow,0,1);
    g_vid.gdist=VidClamp(g_vid.gdist,0,2); g_vid.halos=VidClamp(g_vid.halos,0,1); g_vid.wxfx=VidClamp(g_vid.wxfx,0,2); g_vid.glare=VidClamp(g_vid.glare,0,1); g_vid.spray=VidClamp(g_vid.spray,0,1);
    g_vid.mode=VidClamp(g_vid.mode,VM_WINDOW,VM_EXCLUSIVE); g_vid.filter=VidClamp(g_vid.filter,0,1); g_vid.vsync=VidClamp(g_vid.vsync,0,1);
    g_vid.map=VidClamp(g_vid.map,0,1); g_vid.fps=VidClamp(g_vid.fps,0,1); g_vid.songs=VidClamp(g_vid.songs,0,1); g_vid.hdEngine=VidClamp(g_vid.hdEngine,0,2); g_vid.hdRider=VidClamp(g_vid.hdRider,0,1); g_vid.camFollow=VidClamp(g_vid.camFollow,0,1); g_vid.videos=VidClamp(g_vid.videos,0,1); g_vid.segpos=VidClamp(g_vid.segpos,0,1); g_vid.opp=VidClamp(g_vid.opp,1,50); g_vid.traffic=VidClamp(g_vid.traffic,0,3); g_vid.police=VidClamp(g_vid.police,0,3); g_vid.tod=VidClamp(g_vid.tod,0,4); g_vid.weather=VidClamp(g_vid.weather,0,5); g_vid.dayMin=VidClamp(g_vid.dayMin,1,120); g_vid.fog=VidClamp(g_vid.fog,0,7); g_vid.weapon=VidClamp(g_vid.weapon,0,31); g_vid.bldgShadow=VidClamp(g_vid.bldgShadow,0,1);    g_vid.fsPref=(g_vid.fsPref==VM_EXCLUSIVE)?VM_EXCLUSIVE:VM_BORDERLESS;
    if(g_vid.winW<320 || g_vid.winH<240 || g_vid.winW>16384 || g_vid.winH>16384){ g_vid.winW=0; g_vid.winH=0; }
    if(g_vid.fsW<320 || g_vid.fsH<240 || g_vid.fsW>16384 || g_vid.fsH>16384){ g_vid.fsW=0; g_vid.fsH=0; g_vid.fsHz=0; }
    if(g_vid.fsHz<0 || g_vid.fsHz>1000) g_vid.fsHz=0; }
/* True 3D detail (Video Options > True 3D detail, videocfg.inc RR_Video3D; user, 2026-11-14: "Optimised for Steam Deck" ... a preset for "3080 GPU" vs "Steam deck"):
   dist 0 Near / 1 Medium / 2 Far (W3Far: 70 / 105 / 150 segments), grass 0 Off / 1 On (user 2026-12-26 "change it to grass on or off": it was off / low / medium / high), oshadow = trees', lamps', poles' shadows, refl = puddles mirror
   the world (rain), interior = rooms behind the City's windows, ground = rocks, fallen leaves, dry scrub (from the next race: built with the course), rscale
   0 / 1 / 2 = the 3D picture at 50 / 75 / 100 % of the window's pixels, stretched to it; bldgShadow = the buildings' sun shadows.  Presets: 0 High (an RTX 3080:
   everything), 1 Steam Deck (medium distance, light grass, no building shadows, no puddle mirror); the default is the Steam Deck one where Steam says
   it runs on a Deck (SteamDeck=1), else High */
/* rscale (video.ini render_scale) = AMD FSR's modes: 2 Off, 3 Ultra quality (77 % of the window's width and height), 1 Quality (67 %), 4 Balanced (59 %), 0 Performance (50 %) - in the order
   they came (0 / 1 / 2 were 50 / 75 / 100 % before 2026-12-25) */
static float VidUpScale(void){ static const float s[5]={ 1/2.0f, 1/1.5f, 1, 1/1.3f, 1/1.7f }; return s[VidClamp(g_vid.rscale,0,4)]; }
#define VID_DECK_SCALE 3   /* the Steam Deck preset's: Ultra quality (measured 2026-12-25: Quality saves no more - the world is geometry, not pixels) */
static void VidGfxPreset(int p)
{   if(p==1){ g_vid.dist=0; g_vid.grass=1 /* (on: next to nothing since the GPU draws it - 168 fps against 170 on the Deck, 2026-12-26) */; g_vid.bldgShadow=0; g_vid.oshadow=0; g_vid.refl=0; g_vid.interior=0; g_vid.ground=0; g_vid.rscale=VID_DECK_SCALE; g_vid.gdist=0; g_vid.halos=0; g_vid.wxfx=0; g_vid.glare=0; g_vid.spray=0; }   /* (Steam Deck: everything optional off - user, 2026-11-15) */
    else { g_vid.dist=2; g_vid.grass=1; g_vid.bldgShadow=0; g_vid.oshadow=1; g_vid.refl=1; g_vid.interior=1; g_vid.ground=1; g_vid.rscale=2; g_vid.gdist=2; g_vid.halos=1; g_vid.wxfx=2; g_vid.glare=1; g_vid.spray=1; } }
static int VidGfxWhich(void)   /* 0 High, 1 Steam Deck, 2 Custom */
{   VidCfg k=g_vid; int p; for(p=0;p<2;p++){ VidGfxPreset(p); if(g_vid.dist==k.dist && g_vid.grass==k.grass && g_vid.bldgShadow==k.bldgShadow && g_vid.oshadow==k.oshadow && g_vid.refl==k.refl
        && g_vid.interior==k.interior && g_vid.ground==k.ground && g_vid.rscale==k.rscale && g_vid.gdist==k.gdist && g_vid.halos==k.halos && g_vid.wxfx==k.wxfx && g_vid.glare==k.glare && g_vid.spray==k.spray){ g_vid=k; return p; } g_vid=k; } return 2; }
/* running on a Steam Deck (user, 2026-11-15: "detect steam deck automatically ... and set the video preset to steamdeck"): Steam's SteamDeck=1, or - under
   Proton, whose Z: drive is the Linux file system - the board's name the Linux kernel reports, Jupiter (the LCD Deck) or Galileo (the OLED one).  Once */
static int VidOnDeck(void)
{   static int deck=-1;
    if(deck<0){ const char *e=getenv("SteamDeck"); FILE *f; char nm[64]; deck=e && *e=='1';
        if(!deck && (f=fopen("Z:\\sys\\devices\\virtual\\dmi\\id\\product_name","r"))!=NULL){ if(fgets(nm,sizeof nm,f) && (strstr(nm,"Jupiter") || strstr(nm,"Galileo"))) deck=1; fclose(f); } }
    return deck; }
/* the Steam Deck's display defaults (user 2026-12-16 "change it to 1280x800 resolution please as the default for steam deck", "60 hz cap for steam deck"): borderless
   fullscreen, and for the fullscreen kind / Alt+Enter its own panel mode 1280x800 at 60 Hz.  The race runs 60 game frames a second (system\mainloop.c, freq / 60) and presents
   one per frame, so 60 Hz lines each frame up with a refresh (on the 90 Hz OLED panel 60 frames judder) */
static void VidDeckDisplay(void){ g_vid.mode=VM_BORDERLESS; g_vid.fsW=1280; g_vid.fsH=800; g_vid.fsHz=60; }
static int g_deckTip;   /* (video.ini deck_tip: videocfg.inc DeckTipProc) */
static void VidLoad(void)
{   FILE *f; char line[160];
    int hasFps=0;   /* (a file from before FSR, 2026-12-25) */
    int iniDeck=-1;   /* (video.ini's gfx_device: the machine its True 3D detail settings were made on - 0 a PC, 1 a Steam Deck) */
    VidGfxPreset(VidOnDeck());   /* (the detail defaults; video.ini overrides them) */
    if(VidOnDeck()) VidDeckDisplay();   /* (the Steam Deck: borderless fullscreen at its own screen mode - 1280x800 - not a 640x480 window, 4:3, so no widescreen
                                                   races: user 2026-12-16 "on the steam deck its not full wide screen by default?"; video.ini overrides it) */
    g_vidPersist = !(getenv("RR_HEADLESS") || getenv("RR_SCRIPT"));
    if(getenv("RR_VIDEOINI")) { g_vidPersist=0; if(!(f=fopen(getenv("RR_VIDEOINI"),"r"))) return; }   /* (test switch RR_VIDEOINI: read, never written) */
    else if(!g_vidPersist || !(f=fopen("video.ini","r"))) return;
    while(fgets(line,sizeof line,f)){ char *eq,*k=line,*e; int v; if(line[0]=='#'||line[0]==';') continue; eq=strchr(line,'='); if(!eq) continue; *eq=0; v=atoi(eq+1);
        while(*k==' '||*k=='\t') k++; e=k+strlen(k); while(e>k && (e[-1]==' '||e[-1]=='\t')) *--e=0;
        if(!_stricmp(k,"mode")) g_vid.mode=v; else if(!_stricmp(k,"window_width")) g_vid.winW=v; else if(!_stricmp(k,"window_height")) g_vid.winH=v;
        else if(!_stricmp(k,"fullscreen_width")) g_vid.fsW=v; else if(!_stricmp(k,"fullscreen_height")) g_vid.fsH=v; else if(!_stricmp(k,"fullscreen_hz")) g_vid.fsHz=v;
        else if(!_stricmp(k,"filter")) g_vid.filter=v; else if(!_stricmp(k,"vsync")) g_vid.vsync=v; else if(!_stricmp(k,"hdr")) g_vid.hdr=v>0; else if(!_stricmp(k,"fullscreen_kind")) g_vid.fsPref=v; else if(!_stricmp(k,"course_map")) g_vid.map=v; else if(!_stricmp(k,"fps_counter")) g_vid.fps=v; else if(!_stricmp(k,"music_songs")) g_vid.songs=v; else if(!_stricmp(k,"hd_engine")) g_vid.hdEngine=v; else if(!_stricmp(k,"hd_rider")) g_vid.hdRider=v; else if(!_stricmp(k,"camera_follow")) g_vid.camFollow=v; else if(!_stricmp(k,"videos")) g_vid.videos=v; else if(!_stricmp(k,"segment_tracker")) g_vid.segpos=v; else if(!_stricmp(k,"opponents")) g_vid.opp=v; else if(!_stricmp(k,"traffic")) g_vid.traffic=v; else if(!_stricmp(k,"police")) g_vid.police=v; else if(!_stricmp(k,"time_of_day")) g_vid.tod=v; else if(!_stricmp(k,"weather")) g_vid.weather=v; else if(!_stricmp(k,"day_minutes")) g_vid.dayMin=v; else if(!_stricmp(k,"fog")) g_vid.fog=v; else if(!_stricmp(k,"weapon")) g_vid.weapon=v; else if(!_stricmp(k,"building_shadows")) g_vid.bldgShadow=v;
        else if(!_stricmp(k,"draw_distance")) g_vid.dist=v; else if(!_stricmp(k,"grass_density")) g_vid.grass=v; else if(!_stricmp(k,"grass")) g_vid.grass=v; else if(!_stricmp(k,"grass_type")) g_vid.gtuft=v; else if(!_stricmp(k,"cop_markers")) g_vid.mark[0]=v; else if(!_stricmp(k,"assassin_markers")) g_vid.mark[1]=v; else if(!_stricmp(k,"wingman_markers")) g_vid.mark[2]=v;   /* (older files' low / medium / high, 1 .. 3: on - VidSanitize) */ else if(!_stricmp(k,"object_shadows")) g_vid.oshadow=v; else if(!_stricmp(k,"puddle_reflections")) g_vid.refl=v;
        else if(!_stricmp(k,"window_interiors")) g_vid.interior=v; else if(!_stricmp(k,"ground_detail")) g_vid.ground=v; else if(!_stricmp(k,"render_scale")) g_vid.rscale=v; else if(!_stricmp(k,"race_fps")){ g_vid.halfRate=v==30; hasFps=1; }
        else if(!_stricmp(k,"gfx_device")) iniDeck=v; else if(!_stricmp(k,"deck_tip")) g_deckTip=v;
        else if(!_stricmp(k,"effects_distance") || !_stricmp(k,"grass_distance")) g_vid.gdist=v; else if(!_stricmp(k,"light_halos")) g_vid.halos=v; else if(!_stricmp(k,"weather_particles")) g_vid.wxfx=v; else if(!_stricmp(k,"sun_glare")) g_vid.glare=v; else if(!_stricmp(k,"spray")) g_vid.spray=v;
        else { int r; for(r=0;r<RULE_N;r++) if(!_stricmp(k,g_ruleKey[r])) g_vid.rules=v?(g_vid.rules|(1<<r)):(g_vid.rules&~(1<<r)); } }   /* (an older video.ini's scaling / race_view / clouds / sprites / widescreen_mod / widescreen_menus are ignored: not options any more) */
    fclose(f);
    if(VidOnDeck() && !hasFps && g_vid.rscale==2) g_vid.rscale=VID_DECK_SCALE;   /* (its own old settings: the 3D picture was at full size - FSR on now) */
    if(VidOnDeck() ? iniDeck!=1 : iniDeck==1) VidGfxPreset(VidOnDeck());   /* (settings made on another kind of machine - a PC's video.ini copied to the Deck: this one's preset) */
    VidSanitize(); }
static void VidSave(void)
{   FILE *f; if(!g_vidPersist) return; f=fopen("video.ini","w"); if(!f) return;
    fprintf(f,"# Road Rash video settings (written by the Restroom > Video Options screen)\n");
    fprintf(f,"# mode: 0 = window, 1 = borderless fullscreen, 2 = fullscreen (display mode change)\nmode=%d\n",g_vid.mode);
    fprintf(f,"# window size in pixels (0 = automatic: the largest whole multiple of 640x480 that fits the desktop)\nwindow_width=%d\nwindow_height=%d\n",g_vid.winW,g_vid.winH);
    fprintf(f,"# fullscreen display mode (mode 2); 0 = the desktop's current mode\nfullscreen_width=%d\nfullscreen_height=%d\nfullscreen_hz=%d\n",g_vid.fsW,g_vid.fsH,g_vid.fsHz);
    fprintf(f,"# what Alt+Enter / F11 switch to: 1 = borderless, 2 = fullscreen\nfullscreen_kind=%d\n",g_vid.fsPref);
    fprintf(f,"# filter: 0 = sharp pixels, 1 = smooth\nfilter=%d\n# vsync: 0 / 1\nvsync=%d\n# hdr: 1 = HDR output whenever the display has HDR switched on, 0 = never (from the next start)\nhdr=%d\n",g_vid.filter,g_vid.vsync,g_vid.hdr);
    fprintf(f,"# race extras: course map on the right of the race view, frames-per-second counter (0 / 1)\ncourse_map=%d\nfps_counter=%d\n",g_vid.map,g_vid.fps);   /* (no true_3d key: every race is True 3D) */
    fprintf(f,"# Sound Mix > Music: 0 = the game's own music, 1 = random songs from AUDIO\\MUSIC (*.RRA) in menus and races, with a now-playing title\nmusic_songs=%d\n",g_vid.songs);
    fprintf(f,"# Game Options > Cops / Assassins / Wingmen shown (cops and assassins: with the scanner): 0 = arrows at the bottom of the screen, 1 = arrows around the bike, 2 = the list on the right, 3 = on the course map only, 4 = off\ncop_markers=%d\nassassin_markers=%d\nwingman_markers=%d\n",g_vid.mark[0],g_vid.mark[1],g_vid.mark[2]);
    fprintf(f,"# Sound Mix > Bike engines: 0 = the original game's engine sounds; 1 = HD, recorded engines, each bike its own with its gear changes; 2 = HD softer, less harsh (the default)\nhd_engine=%d\n",g_vid.hdEngine);
    fprintf(f,"# Game Options > HD Rider: 1 = the riders redrawn in high resolution (mod\\hdrider), each in bright colours of its own, their moves smoothed; 0 = the original sprites\nhd_rider=%d\n",g_vid.hdRider);
    fprintf(f,"# Game Options > Camera: 0 = Road (the original, looking down the road), 1 = Follow bike (behind the bike, turned the way it travels)\ncamera_follow=%d\n",g_vid.camFollow);
    {   int r; fprintf(f,"# Game Options > rules (1 on, 0 off): level_weather = weather / time of day by level (shown on the track page), police_scaling = more police by level, out for you,\n"
            "# grudge_riders = riders who dislike you chase you down, assassins = black bikers sent by riders who hate you, reputation = hits / favours change it (Schmooze),\n# police_bribe = Hurt Hardware sells bribes, knockout_bounty = Schmooze asks you to knock off a number of riders\n");
        for(r=0;r<RULE_N;r++) fprintf(f,"%s=%d\n",g_ruleKey[r],(g_vid.rules>>r)&1); }
    fprintf(f,"# Video Options > Videos: 1 = play the game's videos (VIDEO_UP\\*.mp4), 0 = skip them all\nvideos=%d\n",g_vid.videos);
    fprintf(f,"# Video Options > Segment tracker: 1 = the course position (track, road segment, lateral position) top left during races, 0 = off\nsegment_tracker=%d\n",g_vid.segpos);
    fprintf(f,"# Restroom > Game Options > Opponents: the computer riders in a race, 1..50 (14 = the original field)\nopponents=%d\n",g_vid.opp);
    fprintf(f,"# Restroom > Game Options > Traffic: 0 = Default (the original), 1 = More, 2 = Heavy, 3 = Rush hour (cars spawn 1.5 / 2 / 3 times as often)\ntraffic=%d\n",g_vid.traffic);
    fprintf(f,"# Restroom > Game Options > Police: 0 = Default (the original), 1 = Sometimes, 2 = Often, 3 = Relentless (a police rider comes up behind you every 90 / 45 / 20 s while none is about)\npolice=%d\n",g_vid.police);
    fprintf(f,"# True 3D races (Esc in a race): time_of_day 0 = cycle, 1 = dawn, 2 = day, 3 = sunset, 4 = night; weather 0 = clear, 1 = rain, 2 = snow, 3 = heavy rain, 4 = heavy snow, 5 = torrential rain; day_minutes = race minutes per day of the cycle; fog 0 = auto (with the weather), 1 = off, 2 = light, 3 = heavy, 4 = haze, 5 = medium, 6 = pea soup, 7 = ground mist\ntime_of_day=%d\nweather=%d\nday_minutes=%d\nfog=%d\n# weapon 0 = the game's own, 1 = hammer, 2 = tire iron, 3.. = the pictures in mod\\weapons (alphabetical)\nweapon=%d\n",g_vid.tod,g_vid.weather,g_vid.dayMin,g_vid.fog,g_vid.weapon);   /* (building_shadows: removed - user, 2026-11-15) */
    fprintf(f,"# Video Options > True 3D detail: draw_distance 0 near / 1 medium / 2 far; grass_density 0 off / 1 on; grass_type 0 standard / 1 by course / 2 meadow / 3 lush / 4 dry / 5 wild / 6 mountain; object_shadows, puddle_reflections, window_interiors, ground_detail 0 / 1;\n# render_scale: AMD FSR upscaling of the 3D picture, 2 off, 3 ultra quality, 1 quality, 4 balanced, 0 performance\ndraw_distance=%d\ngrass_density=%d\ngrass_type=%d\nobject_shadows=%d\npuddle_reflections=%d\nwindow_interiors=%d\nground_detail=%d\nrender_scale=%d\n",g_vid.dist,g_vid.grass,g_vid.gtuft,g_vid.oshadow,g_vid.refl,g_vid.interior,g_vid.ground,g_vid.rscale);
    fprintf(f,"# effects_distance (the grass, window interiors and depth, wall relief, rain on the road - all alike) 0 near / 1 medium / 2 far; light_halos, sun_glare, spray (tyre / hydrant water, dirt, grass) 0 / 1; weather_particles 0 off / 1 low / 2 high\neffects_distance=%d\nlight_halos=%d\nweather_particles=%d\nsun_glare=%d\nspray=%d\n",g_vid.gdist,g_vid.halos,g_vid.wxfx,g_vid.glare,g_vid.spray);
    fprintf(f,"# race_fps: 60, or 30 = races draw every second frame (battery saver; the race runs as fast)\nrace_fps=%d\n",g_vid.halfRate?30:60);
    fprintf(f,"# gfx_device: the machine the True 3D detail settings above were made on, 0 = a PC, 1 = a Steam Deck (another kind: its own preset instead)\ngfx_device=%d\n",VidOnDeck());
    fprintf(f,"# deck_tip: 1 = the Steam Deck's recommended power settings were shown once (0: shown at the next start on a Deck)\ndeck_tip=%d\n",g_deckTip);
    fclose(f); }
/* Sound Mix > HD engine (src\audio\engine_sound.c asks every frame; the dsound shim's engine_synth.inc makes the sound); test switch RR_HDENGINE=0 / 1 / 2 */
__declspec(dllexport) int __stdcall RR_HdEngine(void){ static int env=-2; if(env==-2){ const char *e=getenv("RR_HDENGINE"); env=(e && *e>='0' && *e<='2')?*e-'0':-1; } return env>=0?env:g_vid.hdEngine; }
/* a gameplay rule on (1) or off (0) - g_ruleKey */
static int RuleOn(int r)
{   static int env = -2; if (env == -2) { const char *e = getenv("RR_RULES"); env = e && *e ? (int)strtol(e, NULL, 16) : -1; }
    if (r < 0 || r >= RULE_N) return 0; return ((env >= 0 ? env : g_vid.rules) >> r) & 1; }
__declspec(dllexport) int __stdcall RR_Rule(int r){ return RuleOn(r); }
/* the opponents of the next race (src\race\rider_slots.c; Game Options > Opponents) */
__declspec(dllexport) int __stdcall RR_Opponents(void){ return g_vid.opp; }
/* how often traffic spawns, percent of the original (src\road\road_features.c; Game Options > Traffic); test switch RR_TRAFFIC=<0..3> */
static const int g_trafficPct[4] = { 100, 150, 200, 300 };
static const char *const g_trafficName[4] = { "Default", "More", "Heavy", "Rush hour" };
/* the police: 0 = the original, else the seconds between police riders (src\system\game_step.c police_tick; Game Options > Police); test switch RR_POLICE=<0..3> */
static const int g_policeSecs[4] = { 0, 90, 45, 20 };
__declspec(dllexport) int __stdcall RR_Police(void){ static int env=-2; if(env==-2){ const char *e=getenv("RR_POLICE"); env=(e && *e)?VidClamp(atoi(e),0,3):-1; } return g_policeSecs[env>=0?env:0]; }   /* (no option any more: the level's and course's own police - user 2026-12-16; video.ini's police= is ignored; test switch RR_POLICE kept) */
__declspec(dllexport) int __stdcall RR_Traffic(void){ static int env=-2; if(env==-2){ const char *e=getenv("RR_TRAFFIC"); env=(e && *e)?VidClamp(atoi(e),0,3):-1; } return g_trafficPct[env>=0?env:0]; }   /* (the Game Options row is gone, 2026-11-30: the original rate unless a test sets RR_TRAFFIC) */

/* ---------------------------------------------------------------- window modes */
static int VidMonitor(MONITORINFOEXA *mi)
{   HMONITOR mon; POINT z; z.x=0; z.y=0; memset(mi,0,sizeof *mi); mi->cbSize=sizeof *mi;
    mon=g_hwnd?MonitorFromWindow(g_hwnd,MONITOR_DEFAULTTONEAREST):MonitorFromPoint(z,MONITOR_DEFAULTTOPRIMARY); return GetMonitorInfoA(mon,(MONITORINFO*)mi); }
static int VidFitsWork(int cw,int ch,const RECT *wa)
{   RECT r; r.left=0; r.top=0; r.right=cw; r.bottom=ch; AdjustWindowRect(&r,VID_STYLE_WIN,FALSE); return (r.right-r.left)<=(wa->right-wa->left) && (r.bottom-r.top)<=(wa->bottom-wa->top); }
/* client size of the window in windowed mode: the setting, or the largest whole multiple that fits the work area */
static void VidWinClient(const RECT *wa,int *cw,int *ch)
{   int n, h, w;   /* (widescreen is forced, user 2026-12-20: the window is always 16:9 - a saved 4:3 size keeps its height) */
    if(g_vid.winW>0 && g_vid.winH>0){ h=g_vid.winH; w=(h*16/9+1)&~1; if(VidFitsWork(w,h,wa)){ *cw=w; *ch=h; return; } }
    for(n=16;n>1;n--){ h=g_h*n; w=(h*16/9+1)&~1; if(VidFitsWork(w,h,wa)) break; }
    h=g_h*n; *ch=h; *cw=(h*16/9+1)&~1; }
static void VidLeaveExclusive(void){ if(g_vidExcl){ ChangeDisplaySettingsA(NULL,0); g_vidExcl=0; } }
static int VidSetExclusive(const MONITORINFOEXA *mi)
{   DEVMODEA dm; LONG r; int w=g_vid.fsW, h=g_vid.fsH, hz=g_vid.fsHz; memset(&dm,0,sizeof dm); dm.dmSize=sizeof dm;
    if(w<=0 || h<=0){ if(!EnumDisplaySettingsA(mi->szDevice,ENUM_CURRENT_SETTINGS,&dm)) return 0; w=(int)dm.dmPelsWidth; h=(int)dm.dmPelsHeight; hz=(int)dm.dmDisplayFrequency; }   /* "desktop": the current mode */
    memset(&dm,0,sizeof dm); dm.dmSize=sizeof dm; dm.dmPelsWidth=w; dm.dmPelsHeight=h; dm.dmBitsPerPel=32; dm.dmFields=DM_PELSWIDTH|DM_PELSHEIGHT|DM_BITSPERPEL;
    if(hz>0){ dm.dmDisplayFrequency=hz; dm.dmFields|=DM_DISPLAYFREQUENCY; }
    r=ChangeDisplaySettingsExA(mi->szDevice,&dm,NULL,CDS_FULLSCREEN,NULL);
    if(r!=DISP_CHANGE_SUCCESSFUL && hz>0){ dm.dmFields&=~DM_DISPLAYFREQUENCY; dm.dmDisplayFrequency=0; r=ChangeDisplaySettingsExA(mi->szDevice,&dm,NULL,CDS_FULLSCREEN,NULL); }
    if(r==DISP_CHANGE_SUCCESSFUL){ g_vidExcl=1; return 1; }
    LOG("video: display mode %dx%d@%d refused (%ld)",w,h,hz,(long)r); return 0; }

/* puts the game window into the state g_vid asks for (no-op for headless / test runs) */
static void VidApply(void)
{   MONITORINFOEXA mi; RECT wr;
    g_vidErr[0]=0; g_wsDirty=1; if(!g_hwnd || g_quiet || g_headless) return;
    if(!VidMonitor(&mi)) return;
    if(IsIconic(g_hwnd)) ShowWindow(g_hwnd,SW_RESTORE);
    if(g_vidCur==VM_WINDOW && !IsZoomed(g_hwnd) && GetWindowRect(g_hwnd,&wr)){ g_vidWinPos=wr; g_vidHaveWinPos=1; }   /* remember where the window was */
    if(g_vid.mode==VM_EXCLUSIVE){
        if(!VidSetExclusive(&mi)){ strcpy(g_vidErr,"That display mode was refused - using borderless fullscreen"); g_vid.mode=VM_BORDERLESS; }
        else VidMonitor(&mi); }
    else VidLeaveExclusive();
    if(g_vid.mode==VM_WINDOW){
        RECT r; int cw,ch,w,h,x,y; if(IsZoomed(g_hwnd)) ShowWindow(g_hwnd,SW_RESTORE);
        VidWinClient(&mi.rcWork,&cw,&ch); r.left=0; r.top=0; r.right=cw; r.bottom=ch; AdjustWindowRect(&r,VID_STYLE_WIN,FALSE); w=r.right-r.left; h=r.bottom-r.top;
        if(g_vidCur==VM_WINDOW){ RECT cur; GetWindowRect(g_hwnd,&cur); x=cur.left; y=cur.top; }
        else if(g_vidHaveWinPos){ x=g_vidWinPos.left; y=g_vidWinPos.top; }
        else { x=mi.rcWork.left+((mi.rcWork.right-mi.rcWork.left)-w)/2; y=mi.rcWork.top+((mi.rcWork.bottom-mi.rcWork.top)-h)/2; }
        if(x+w>mi.rcWork.right) x=mi.rcWork.right-w; if(y+h>mi.rcWork.bottom) y=mi.rcWork.bottom-h; if(x<mi.rcWork.left) x=mi.rcWork.left; if(y<mi.rcWork.top) y=mi.rcWork.top;
        SetWindowLongA(g_hwnd,GWL_STYLE,VID_STYLE_WIN); SetWindowLongA(g_hwnd,GWL_EXSTYLE,0);
        SetWindowPos(g_hwnd,HWND_NOTOPMOST,x,y,w,h,SWP_FRAMECHANGED|SWP_SHOWWINDOW); }
    else {
        SetWindowLongA(g_hwnd,GWL_STYLE,VID_STYLE_POP); SetWindowLongA(g_hwnd,GWL_EXSTYLE,0);
        SetWindowPos(g_hwnd,g_vid.mode==VM_EXCLUSIVE?HWND_TOPMOST:HWND_TOP,mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,SWP_FRAMECHANGED|SWP_SHOWWINDOW);
        SetForegroundWindow(g_hwnd); }
    g_vidCur=g_vid.mode; LOG("video: mode %d applied",g_vid.mode); }
static void VidToggleFullscreen(void)
{   if(g_vid.mode==VM_WINDOW) g_vid.mode=g_vid.fsPref; else { g_vid.fsPref=g_vid.mode; g_vid.mode=VM_WINDOW; }
    VidApply(); VidSave(); }

/* ---------------------------------------------------------------- picture -> window transform */
static void WsCompute(void)
{   float sx=(float)g_wsCw/g_w, sy=(float)g_wsCh/g_h, s; int sc=VidScale();
    if(sc==VS_STRETCH){ g_wsSx=sx; g_wsSy=sy; g_wsOffX=0; g_wsOffY=0; return; }
    s=sx<sy?sx:sy; if(sc==VS_INTEGER && s>=1.0f) s=(float)(int)s;
    g_wsSx=g_wsSy=s; g_wsOffX=(int)((g_wsCw-g_w*s)/2); g_wsOffY=(int)((g_wsCh-g_h*s)/2); }
static void WsToFrame(int *x,int *y){ *x=(int)((*x-g_wsOffX)/g_wsSx); *y=(int)((*y-g_wsOffY)/g_wsSy); }
/* mouse messages on the shim's own screens (Sound Mix, Video Options, Configure Input, Rider Colours, save / load, message box, dialogs):
   the position in frame pixels taken from the message itself. lParam is relative to whichever window got the message - often one of the game's
   menu child windows, which stay in place under these screens - so it is mapped into the game window first, then scaled */
static void MsgFramePos(const MSG *m,int *x,int *y){ POINT p; p.x=(short)LOWORD(m->lParam); p.y=(short)HIWORD(m->lParam);
    if(g_hwnd && m->hwnd && m->hwnd!=g_hwnd) MapWindowPoints(m->hwnd,g_hwnd,&p,1); *x=p.x; *y=p.y; WsToFrame(x,y); }
/* a button press: a quick second click arrives as ...BUTTONDBLCLK (the game's windows have CS_DBLCLKS) and must count as a click too */
#define MSG_LDOWN(m) ((m).message==WM_LBUTTONDOWN || (m).message==WM_LBUTTONDBLCLK)
#define MSG_RDOWN(m) ((m).message==WM_RBUTTONDOWN || (m).message==WM_RBUTTONDBLCLK)
/* the shim's own screens act on a button press: before one closes, wait for the release (at most 2 s) and drop the mouse messages still queued, so the
   release does not reach the game's menu button under the cursor (a click on Done would open the Restroom item there again) */
static void ModalEatClick(void)
{   MSG m; DWORD t0=GetTickCount();
    while(((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON))&0x8000) && GetTickCount()-t0<2000) Sleep(10);
    while(PeekMessageA(&m,NULL,WM_MOUSEFIRST,WM_MOUSELAST,PM_REMOVE)) {} }
static void WsApplyRenderer(void)
{   int sc=VidScale(), integer=(sc==VS_INTEGER && g_wsSx>=1.0f);
    /* SDL3: one logical presentation mode replaces SDL2's logical size + integer-scale flag */
    SDL_SetRenderViewport(g_ren,NULL);
    if(sc==VS_STRETCH){ SDL_SetRenderLogicalPresentation(g_ren,0,0,SDL_LOGICAL_PRESENTATION_DISABLED); SDL_SetRenderScale(g_ren,g_wsSx,g_wsSy); }
    else { SDL_SetRenderScale(g_ren,1.0f,1.0f); SDL_SetRenderLogicalPresentation(g_ren,g_w,g_h,integer?SDL_LOGICAL_PRESENTATION_INTEGER_SCALE:SDL_LOGICAL_PRESENTATION_LETTERBOX); } }

/* ---------------------------------------------------------------- the invisible menu windows */
typedef struct WsChild { HWND h; RECT o, a; } WsChild;   /* o = the rectangle the game gave the window (client coordinates of the 640x480 frame), a = what was applied */
static WsChild g_wsc[64]; static int g_nwsc;
static int WsFind(HWND h){ int i; for(i=0;i<g_nwsc;i++) if(g_wsc[i].h==h) return i; return -1; }
static int WsIdentity(void){ return g_wsSx==1.0f && g_wsSy==1.0f && g_wsOffX==0 && g_wsOffY==0; }
/* remember the game's rectangle of a child window (when the game moved it) and put the scaled one in place; returns the slot or -1 */
static int WsSync(HWND h)
{   RECT r, cur, ap; POINT p; int k=WsFind(h);
    if(!GetWindowRect(h,&r)) return -1;
    p.x=r.left; p.y=r.top; ScreenToClient(g_hwnd,&p); cur.left=p.x; cur.top=p.y; cur.right=p.x+(r.right-r.left); cur.bottom=p.y+(r.bottom-r.top);
    if(k<0){ if(g_nwsc>=64) return -1; k=g_nwsc++; g_wsc[k].h=h; g_wsc[k].o=cur; g_wsc[k].a=cur; }
    else if(!EqualRect(&cur,&g_wsc[k].a)) g_wsc[k].o=cur;   /* the game moved or resized the control itself */
    ap.left=g_wsOffX+(int)(g_wsc[k].o.left*g_wsSx+0.5f); ap.top=g_wsOffY+(int)(g_wsc[k].o.top*g_wsSy+0.5f);
    ap.right=g_wsOffX+(int)(g_wsc[k].o.right*g_wsSx+0.5f); ap.bottom=g_wsOffY+(int)(g_wsc[k].o.bottom*g_wsSy+0.5f);
    if(ap.right<=ap.left) ap.right=ap.left+1; if(ap.bottom<=ap.top) ap.bottom=ap.top+1;
    if(!EqualRect(&cur,&ap)) SetWindowPos(h,NULL,ap.left,ap.top,ap.right-ap.left,ap.bottom-ap.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOCOPYBITS|SWP_NOREDRAW);   /* (NOCOPYBITS: Proton dragged the old pixels along - scrambled blocks on the menus, user 2026-12-27) */
    g_wsc[k].a=ap; return k; }
/* HookGetWindowRect: the game asks for the rectangle of a menu window and must see its own coordinates, not the scaled ones */
static int WsOrigRect(HWND h,RECT *out)
{   int k; if(!g_hwnd || h==g_hwnd || GetParent(h)!=g_hwnd) return 0;
    k=WsFind(h); if(k<0 && WsIdentity()) return 0;
    if((k=WsSync(h))<0) return 0; *out=g_wsc[k].o; return 1; }
static BOOL CALLBACK WsEnum(HWND h, LPARAM lp)
{   int *any=(int*)lp; if(GetParent(h)!=g_hwnd || h==g_hdrWnd) return TRUE; if(IsWindowVisible(h)) *any=1; return TRUE; }
static BOOL CALLBACK WsMove(HWND h, LPARAM lp){ (void)lp; if(GetParent(h)==g_hwnd && h!=g_hdrWnd) WsSync(h); return TRUE; }

/* called once per presented frame (before drawing) */
static void WinFit(void)
{   RECT cr; int menu=0, cw, ch; if(!g_ren || !g_hwnd) return;   /* also in quiet GPU mode (RR_HEADLESS=2): the off-screen window then shows the real scaling path */
    GetClientRect(g_hwnd,&cr); cw=cr.right; ch=cr.bottom; if(cw<=0 || ch<=0) return;
    {   static int skip; if(g_sceneThis && !g_wsDirty && cw==g_wsCw && ch==g_wsCh && (++skip&15)) menu=-1; else EnumChildWindows(g_hwnd,WsEnum,(LPARAM)&menu); }   /* (a race: the menu's windows are looked at every 16th frame only) */
    if((cw!=g_wsCw || ch!=g_wsCh) && g_win){ int sw=0,sh=0; SDL_GetWindowSize(g_win,&sw,&sh); if(sw!=cw || sh!=ch) SDL_SetWindowSize(g_win,cw,ch); }   /* the window was created from the game's HWND: SDL does not see WM_SIZE (its window procedure is not installed), so tell it, otherwise the renderer keeps the old swap-chain size (black screen in fullscreen) */
    if(cw!=g_wsCw || ch!=g_wsCh || g_wsDirty){
        g_wsCw=cw; g_wsCh=ch; g_wsDirty=0; g_fullRect.w=g_w; g_fullRect.h=g_h; WsCompute(); WsApplyRenderer();
        LOG("WinFit: client %dx%d scale %.3fx%.3f off %d,%d (scaling %d, frame %dx%d)",cw,ch,g_wsSx,g_wsSy,g_wsOffX,g_wsOffY,VidScale(),g_w,g_h); }
    if(g_tex && g_wsAppF!=g_vid.filter){ SDL_SetTextureScaleMode(g_tex,g_vid.filter?SDL_SCALEMODE_LINEAR:SDL_SCALEMODE_NEAREST); g_wsAppF=g_vid.filter; }
    if(g_wsAppV!=g_vid.vsync){ SDL_SetRenderVSync(g_ren,g_vid.vsync?1:0); g_wsAppV=g_vid.vsync; }
    if(menu>0) EnumChildWindows(g_hwnd,WsMove,0); else if(!menu) g_nwsc=0; }

/* The mouse and the keys (or the pad) in the menus (user 2026-12-24 "the mouse and keyboard controls are clashing in the game menus"): Windows sends WM_MOUSEMOVE without the mouse moving
   (a page changes under it, a window is shown), and a mouse lying on the desk jitters - every menu and own screen then moved its highlight back under the cursor, away from the item the keys
   had chosen.  A message hook of the game's thread, so all of them are covered: a move counts only when the cursor really moved, and after a key only when it moved MI_KEYPX pixels from where
   it was at the last key; a click always counts. */
#define MI_KEYPX 8
static HHOOK g_miHook; static int g_miKeys, g_miTest; static POINT g_miAt, g_miTestAt;   /* (g_miTest: the test step "mouse" places the cursor) */
static void MiCursor(POINT *p) { if(g_miTest) *p=g_miTestAt; else GetCursorPos(p); }
static LRESULT CALLBACK MiMsgHook(int code, WPARAM w, LPARAM l)
{   MSG *m=(MSG*)l; POINT p;
    if(code==HC_ACTION && w==PM_REMOVE && g_hwnd && m->hwnd && (m->hwnd==g_hwnd || IsChild(g_hwnd,m->hwnd))){
        if(m->message==WM_KEYDOWN || m->message==WM_SYSKEYDOWN){ g_miKeys=1; MiCursor(&g_miAt); }
        else if(MSG_LDOWN(*m) || MSG_RDOWN(*m)){ g_miKeys=0; MiCursor(&g_miAt); }
        else if(m->message==WM_MOUSEMOVE && !(m->wParam & (MK_LBUTTON|MK_RBUTTON|MK_MBUTTON))){
            int dx, dy, need=g_miKeys?MI_KEYPX:1; MiCursor(&p); dx=abs(p.x-g_miAt.x); dy=abs(p.y-g_miAt.y);
            if(dx<need && dy<need) m->message=WM_NULL; else { g_miKeys=0; g_miAt=p; } } }
    return CallNextHookEx(g_miHook,code,w,l); }
static void MiHookOn(void) { if(!g_miHook && g_hwnd){ GetCursorPos(&g_miAt); g_miHook=SetWindowsHookExA(WH_GETMESSAGE,MiMsgHook,NULL,GetWindowThreadProcessId(g_hwnd,NULL)); LOG("menu input hook: %s",g_miHook?"on":"failed"); } }

static LRESULT CALLBACK WinProc(HWND h, UINT m, WPARAM w, LPARAM l)
{   if(m==WM_SYSCOMMAND && (w&0xfff0)==SC_CLOSE){   /* Alt+F4 (the game's keyboard hook sends it from every screen) / the close box: quit - the game's own procedure
                                                     ignores every system command but SC_RESTORE.  As PumpSdl: the game's WM_CLOSE, then a sure exit */
        static int quitting; if(!quitting){ quitting=1; LOG("close requested: quit"); CallWindowProcA(g_origProc,h,WM_CLOSE,0,0); CreateThread(NULL,0,ExitLater,NULL,0,NULL); } return 0; }
    if(m==WM_SYSKEYDOWN && w==VK_RETURN && (l&(1<<29))){ VidToggleFullscreen(); return 0; }
    if(m==WM_KEYDOWN && w==VK_F11){ VidToggleFullscreen(); return 0; }
    if(m==WM_SYSKEYUP && w==VK_RETURN) return 0;
    if(m==WM_ACTIVATEAPP && g_vid.mode==VM_EXCLUSIVE){   /* alt-tab out of a display mode change: give the desktop back, take the mode again on return */
        if(!w && g_vidExcl){ VidLeaveExclusive(); ShowWindow(h,SW_MINIMIZE); }
        else if(w && !g_vidExcl){ LRESULT r=CallWindowProcA(g_origProc,h,m,w,l); VidApply(); return r; } }
    if((m>=WM_MOUSEMOVE && m<=WM_MBUTTONDBLCLK) && !WsIdentity()){   /* window pixels -> 640x480 frame pixels */
        int x=(short)LOWORD(l), y=(short)HIWORD(l); WsToFrame(&x,&y); l=MAKELPARAM((short)x,(short)y); }
    /* SDL3 tracks the window's size / position (and so the renderer's output size) only through its own window procedure: let it see these
       messages - it passes them on to the game's procedure itself */
    if(g_sdlProc && (m==WM_WINDOWPOSCHANGED || m==WM_SIZE || m==WM_MOVE || m==WM_DPICHANGED || m==WM_DISPLAYCHANGE)) return CallWindowProcA(g_sdlProc,h,m,w,l);
    return CallWindowProcA(g_origProc,h,m,w,l); }
