/* Game controller support (included by rrddraw.c, after inject.inc).
 * An XInput pad (Xbox / most modern controllers, Steam Input, DS4Windows ...) is translated into keyboard keys with the same SetKey()/PostKey() path as the test scripts:
 * the game polls GetKeyboardState (race) and reads WM_KEYDOWN (menus).  The old winmm joystick code is removed.
 *
 * Two layers:
 *   - menus: fixed navigation (D-pad / left stick = arrows, A / Start = Enter, B / Back = Esc ...), editable only through controller.ini (NAME=KEY, legacy);
 *   - races: every game action (accelerate, brake, turn ...) is bound to up to TWO pad inputs on the "Configure Input" screen (inputcfg.inc).  The pad then types whatever key the player
 *     has set for that action on the keyboard page, so keyboard and controller always agree; an action's second keyboard key (g_icAltVk) types its first one the same way.
 *     By default the D-pad steers (Left / Right), brakes (Down) and boosts (Up) as the actions' second inputs; Start and Back = Esc (pause / quit).  (User 2026-12-16 "also make the d-pad
 *     also steer and break and nitro please / allow multiple key bindings for the same action in the options and settings".)
 * Persisted in "controller.ini" next to the game (cwd), '#' comments:
 *   legacy menu mapping : NAME=KEY      NAME: DPAD_UP DPAD_DOWN DPAD_LEFT DPAD_RIGHT A B X Y LB RB BACK START LS RS LT RT STICK_UP STICK_DOWN STICK_LEFT STICK_RIGHT   (left stick)
 *                         KEY : ENTER ESC SPACE UP DOWN LEFT RIGHT TAB DELETE INSERT HOME END PAGEUP PAGEDOWN CTRL SHIFT ALT BACK, A..Z, 0..9, F1..F12, NUMPAD0..NUMPAD9, DECIMAL, a decimal VK, or NONE
 *   race actions        : ACTION=INPUT  ACTION: ACCELERATE BRAKE TURN_LEFT TURN_RIGHT LEAN_1 LEAN_2 NITRO SWING KICK BACKHAND DISMOUNT BLOCK USE_ITEM NEXT_ITEM MEDIKIT ADRENALINE;
 *                         ACTION_2=INPUT its second input; ALTKEY_ACTION=<decimal VK> its second keyboard key (0 none); VERSION=2 (older files: the items moved off the D-pad)
 *                         INPUT : A B X Y LB RB LT RT LS RS START BACK DPAD_UP/DOWN/LEFT/RIGHT STICK_UP/DOWN/LEFT/RIGHT (left stick) RSTICK_UP/DOWN/LEFT/RIGHT, or NONE
 * RR_CONTROLLER=off disables it; it is never active in the headless / scripted test modes and only while a window of the game is in the foreground (rrddraw.c RrOurFocus).
 */
typedef struct { WORD wButtons; BYTE bLT, bRT; SHORT sLX, sLY, sRX, sRY; } CtlPad;
typedef struct { DWORD packet; CtlPad pad; } CtlState;
typedef DWORD (WINAPI *CtlGetState)(DWORD, CtlState *);
enum { CB_DUP, CB_DDOWN, CB_DLEFT, CB_DRIGHT, CB_START, CB_BACK, CB_LS, CB_RS, CB_LB, CB_RB, CB_A, CB_B, CB_X, CB_Y, CB_LT, CB_RT, CB_SU, CB_SD, CB_SL, CB_SR, CB_N };
static const char *g_ctlName[CB_N] = { "DPAD_UP","DPAD_DOWN","DPAD_LEFT","DPAD_RIGHT","START","BACK","LS","RS","LB","RB","A","B","X","Y","LT","RT","STICK_UP","STICK_DOWN","STICK_LEFT","STICK_RIGHT" };
static int g_ctlVk[CB_N] = { 38,40,37,39, 13,27, 0,0, 9,9, 13,27,32,0x64, 40,38, 38,40,37,39 };   /* menu defaults: pad = arrows, A/Start = Enter, B/Back = Esc, X = Space, Y = NumPad4, RT = up, LT = down,
                                                                                                  LB / RB = Tab (the Configure Input screen's tabs) */

/* ---- game actions that a pad input can be bound to (the rows of the "Configure Input" screen, see inputcfg.inc) ---- */
enum { IC_ROWS = 20, IC_GAME_ROWS = 11, IC_BLOCK = 11, IC_USEITEM = 12, IC_NEXTITEM = 13, IC_MEDIKIT = 14, IC_ADREN = 15, IC_TASER = 16, IC_PREVW = 17, IC_NEXTW = 18, IC_SWINGONLY = 19, IC_ATTACK = 7, IC_BACKHAND = 9 };   /* (row 7, SWING in the files, is the Attack button since 2026-12-24: a swing or a backhand at random - arsenal.c AttackMix; the plain swing has a row of its own) */
/* rows 0..10: the game's own controls (its 22-byte table); 11..: the shim's own, for race\arsenal.c - Block (user 2026-12-05 "the block button needs a mapping on the
   controller page"), Use item / Next item (the item HUD's selection) and the quick-use Medikit / Adrenaline (user 2026-12-05 "to use an item have an use item button,
   allow quick-use by binding it to a dial on the joystick or on the dpad (or keyboard bindings)"): their keys g_icOwnVk, saved in controller.ini (KEY_<name>) */
static const char *const g_icIni[IC_ROWS] = { "ACCELERATE","BRAKE","TURN_LEFT","TURN_RIGHT","LEAN_1","LEAN_2","NITRO","SWING","KICK","BACKHAND","DISMOUNT","BLOCK","USE_ITEM","NEXT_ITEM","MEDIKIT","ADRENALINE","RANGED","PREV_WEAPON","NEXT_WEAPON","PLAIN_SWING" };
static const int g_icOwnDef[IC_ROWS - IC_GAME_ROWS] = { 'B', 'U', 'I', 'H', 'J', VK_SPACE, VK_NUMPAD1, VK_NUMPAD3, 'K' };
static int g_icOwnVk[IC_ROWS - IC_GAME_ROWS] = { 'B', 'U', 'I', 'H', 'J', VK_SPACE, VK_NUMPAD1, VK_NUMPAD3, 'K' };   /* the shim's rows' keyboard keys */
/* pad inputs (what the player presses on the controller) */
/* (PI_L4 / PI_R4: the back paddles - the Steam Deck's L4 / R4, an Elite / DualSense Edge pad's first pair - which XInput does not report: read through SDL3, CtlPaddles) */
enum { PI_A, PI_B, PI_X, PI_Y, PI_LB, PI_RB, PI_LT, PI_RT, PI_DU, PI_DD, PI_DL, PI_DR, PI_SU, PI_SD, PI_SL, PI_SR, PI_RSU, PI_RSD, PI_RSL, PI_RSR, PI_LS, PI_RS, PI_START, PI_BACK, PI_L4, PI_R4, PI_N };
static const char *const g_piName[PI_N] = { "A","B","X","Y","LB","RB","LT","RT","D-pad Up","D-pad Down","D-pad Left","D-pad Right","Left stick Up","Left stick Down","Left stick Left","Left stick Right",
                                           "Right stick Up","Right stick Down","Right stick Left","Right stick Right","Left stick click","Right stick click","Start","Back","L4 (back left)","R4 (back right)" };
static const char *const g_piIni[PI_N] = { "A","B","X","Y","LB","RB","LT","RT","DPAD_UP","DPAD_DOWN","DPAD_LEFT","DPAD_RIGHT","STICK_UP","STICK_DOWN","STICK_LEFT","STICK_RIGHT",
                                          "RSTICK_UP","RSTICK_DOWN","RSTICK_LEFT","RSTICK_RIGHT","LS","RS","START","BACK","L4","R4" };
/* (user 2026-12-21: "replace the controller button default nitro with the parry/block action": Y = Parry / Block (the right stick click its second), nitro on the
   D-pad Up; a controller.ini from before (VERSION < 3) with the old Y = nitro / right stick click = block is moved over - CtlLoadIni).  Then (same day, "map the
   nitro buttons to the r4 l4 buttons by default"): nitro = R4, its second L4 (VERSION < 4 with nitro on the D-pad Up alone: moved over); a pad without back
   paddles (no SDL gamepad reports them - CtlPaddles) keeps nitro on the D-pad Up while nitro is bound only to paddles and the D-pad Up to nothing else */
static const int g_padActDef[IC_ROWS] = { PI_RT, PI_LT, PI_SL, PI_SR, PI_LB, PI_RB, PI_R4, PI_X, PI_B, PI_RS, PI_LS, PI_Y, PI_RSU, PI_RSR, PI_RSL, PI_RSD, PI_A, -1, -1, -1 };   /* (the items on the right
                                                                     stick since 2026-12-16 - the D-pad drives: g_padAct2Def) */   /* (Block: the right stick click; the D-pad: Up use item, Right next item, Left medikit, Down adrenaline) */   /* defaults: RT / LT = gas / brake, left stick = steer, LB / RB = lean left / right, Y = parry / block (was nitro until 2026-12-21; nitro now D-pad Up), X = punch (swing), B = kick, A = backhand, left stick click = dismount */
static int g_padAct[IC_ROWS] = { PI_RT, PI_LT, PI_SL, PI_SR, PI_LB, PI_RB, PI_R4, PI_X, PI_B, PI_RS, PI_LS, PI_Y, PI_RSU, PI_RSR, PI_RSL, PI_RSD, PI_A, -1, -1, -1 };   /* action row -> pad input (-1 = none), edited on the Configure Input screen */
static const int g_padAct2Def[IC_ROWS] = { -1, PI_DD, PI_DL, PI_DR, -1, -1, PI_L4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };   /* each action's second pad input: the D-pad brakes, steers; nitro L4 (the right stick click, Block's second until 2026-12-22, fires the taser) */
static int g_padAct2[IC_ROWS] = { -1, PI_DD, PI_DL, PI_DR, -1, -1, PI_L4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int g_icAltVk[IC_ROWS];   /* each action's second keyboard key (0 none): held in a race, the action's first key is typed */
static int CtlPadUser(int pi, int *col)   /* the action row holding pad input pi (its column in *col), -1 none */
{   int r; if(pi<0) return -1; for(r=0;r<IC_ROWS;r++){ if(g_padAct[r]==pi){ if(col) *col=0; return r; } if(g_padAct2[r]==pi){ if(col) *col=1; return r; } } return -1; }
static const int g_cbToPi[CB_N] = { PI_DU, PI_DD, PI_DL, PI_DR, PI_START, PI_BACK, PI_LS, PI_RS, PI_LB, PI_RB, PI_A, PI_B, PI_X, PI_Y, PI_LT, PI_RT, PI_SU, PI_SD, PI_SL, PI_SR };
static const WORD g_piMask[PI_N] = { 0x1000,0x2000,0x4000,0x8000,0x0100,0x0200,0,0,0x0001,0x0002,0x0004,0x0008,0,0,0,0,0,0,0,0,0x0040,0x0080,0x0010,0x0020,0,0 };
static int IcActVk(int row);                 /* inputcfg.inc: the keyboard key the player has set for that action (0 = none) */
static volatile int g_icPadCapture;          /* set while the Configure Input screen waits for a pad button: the pad must not type keys then */
static int g_icPersist = 1;                  /* tests (headless / scripted) never write the registry or controller.ini */

static int CtlKeyVk(const char *k)
{   int n;
    if(!_stricmp(k,"NONE") || !strcmp(k,"0")) return 0;   /* "0": none (older controller.ini files wrote unset inputs as 0) */
    if(!_stricmp(k,"TAB")) return 9; if(!_stricmp(k,"CTRL")) return 17; if(!_stricmp(k,"SHIFT")) return 16; if(!_stricmp(k,"ALT")) return 18; if(!_stricmp(k,"BACK")||!_stricmp(k,"BACKSPACE")) return 8;
    if(!_stricmp(k,"PAGEUP")) return 33; if(!_stricmp(k,"PAGEDOWN")) return 34; if(!_stricmp(k,"END")) return 35; if(!_stricmp(k,"HOME")) return 36;
    if(!_stricmp(k,"INSERT")) return 45; if(!_stricmp(k,"DELETE")) return 46; if(!_stricmp(k,"DECIMAL")) return 0x6e;
    if(!_strnicmp(k,"NUMPAD",6) && k[6]>='0' && k[6]<='9' && !k[7]) return 0x60+(k[6]-'0');
    if((k[0]=='F'||k[0]=='f') && (n=atoi(k+1))>=1 && n<=12) return 0x6f+n;
    if(!k[1] && ((k[0]>='A'&&k[0]<='Z')||(k[0]>='a'&&k[0]<='z'))) return toupper((unsigned char)k[0]);
    if(!k[1] && k[0]>='0' && k[0]<='9') return k[0];
    return KeyVk(k);
}
static int g_ctlIniRead, g_ctlOldKeys;   /* g_ctlOldKeys: the saved keys are from before version 6 (or there is no file): CtlSwapKeys */
static void CtlLoadIni(void)
{   FILE *f=fopen("controller.ini","r"); char line[200]; int ver=1;
    g_ctlIniRead=1; g_ctlOldKeys=1; if(!f) return;
    while(fgets(line,sizeof line,f)){ char *eq,*k; int i; if(line[0]=='#'||line[0]==';') continue; eq=strchr(line,'='); if(!eq) continue; *eq=0; k=eq+1;
        { char *e=k+strlen(k); while(e>k && (e[-1]=='\n'||e[-1]=='\r'||e[-1]==' '||e[-1]=='\t')) *--e=0; while(*k==' '||*k=='\t') k++; }
        { char *e=line+strlen(line); while(e>line && (e[-1]==' '||e[-1]=='\t')) *--e=0; }
        if(!_stricmp(line,"VERSION")){ ver=atoi(k); continue; }
        if(!_strnicmp(line,"ALTKEY_",7)){ for(i=0;i<IC_ROWS;i++) if(!_stricmp(line+7,g_icIni[i])){ int v=atoi(k); g_icAltVk[i]=(v>0 && v<256)?v:0; break; } continue; }
        {   size_t n=strlen(line); if(n>2 && !strcmp(line+n-2,"_2")){ line[n-2]=0;   /* ACTION_2: the second input */
                for(i=0;i<IC_ROWS;i++) if(!_stricmp(line,g_icIni[i])){ int p=-1, j; if(_stricmp(k,"NONE")) for(j=0;j<PI_N;j++) if(!_stricmp(k,g_piIni[j])){ p=j; break; } g_padAct2[i]=p; break; }
                continue; } }
        for(i=0;i<IC_ROWS;i++) if(!_stricmp(line,g_icIni[i])){ int p=-1, j; if(_stricmp(k,"NONE")) for(j=0;j<PI_N;j++) if(!_stricmp(k,g_piIni[j])){ p=j; break; } g_padAct[i]=p; break; }
        if(i<IC_ROWS) continue;
        if(!_strnicmp(line,"KEY_",4)){ for(i=IC_GAME_ROWS;i<IC_ROWS;i++) if(!_stricmp(line+4,g_icIni[i])){ int v=CtlKeyVk(k); if(v>0 && v<256) g_icOwnVk[i-IC_GAME_ROWS]=v; break; } continue; }
        for(i=0;i<CB_N;i++) if(!_stricmp(line,g_ctlName[i])){ g_ctlVk[i]=CtlKeyVk(k); break; } }
    fclose(f);
    if(ver<2){ int r, pi;   /* a file from before the second inputs: the items off the D-pad (onto the right stick, where free), the D-pad's second inputs where free, LB / RB = Tab */
        static const int oldItem[4] = { PI_DU, PI_DR, PI_DL, PI_DD };
        for(r=IC_USEITEM;r<IC_USEITEM+4;r++) if(g_padAct[r]==oldItem[r-IC_USEITEM] && CtlPadUser(g_padActDef[r],NULL)<0) g_padAct[r]=g_padActDef[r];
        for(r=0;r<IC_ROWS;r++){ pi=g_padAct2Def[r]; g_padAct2[r]=(pi>=0 && CtlPadUser(pi,NULL)<0)?pi:-1; }
        if(!g_ctlVk[8]) g_ctlVk[8]=9; if(!g_ctlVk[9]) g_ctlVk[9]=9;
        LOG("controller: controller.ini from before version 2 - the D-pad now steers / brakes / boosts"); }
    if(ver<3 && g_padAct[6]==PI_Y){   /* (from before 2026-12-21: Y was nitro) Y = Parry / Block now, nitro on the D-pad Up, Block's old right stick click its second input */
        int oldBlk=g_padAct[IC_BLOCK];
        g_padAct[IC_BLOCK]=PI_Y; g_padAct2[IC_BLOCK]=(oldBlk>=0 && oldBlk!=PI_Y)?oldBlk:-1;
        g_padAct[6]=PI_DU; if(g_padAct2[6]==PI_DU) g_padAct2[6]=-1;
        LOG("controller: controller.ini from before version 3 - Y is Parry / Block now, nitro on the D-pad Up"); }
    if(ver<4 && g_padAct[6]==PI_DU && g_padAct2[6]<0 && CtlPadUser(PI_R4,NULL)<0 && CtlPadUser(PI_L4,NULL)<0){   /* (nitro on the D-pad Up alone: R4 / L4 now - the D-pad Up still boosts on a pad without paddles) */
        g_padAct[6]=PI_R4; g_padAct2[6]=PI_L4;
        LOG("controller: controller.ini from before version 4 - nitro on R4 / L4"); }
    g_ctlOldKeys=ver<6;
    if(ver<5){   /* (from before the taser's own button, user 2026-12-22: the right stick click, if it is free or only Block's second input; never a key another action has) */
        int o, col=0, r; g_padAct[IC_TASER]=-1; o=CtlPadUser(PI_RS,&col);
        if(o==IC_BLOCK && col==1 && g_padAct[IC_BLOCK]>=0){ g_padAct2[IC_BLOCK]=-1; o=-1; }
        if(o<0) g_padAct[IC_TASER]=PI_RS;
        for(o=IC_TASER;o<IC_ROWS;o++) for(r=0;r<IC_TASER;r++) if(g_icAltVk[r]==g_icOwnVk[o-IC_GAME_ROWS] || (r>=IC_GAME_ROWS && g_icOwnVk[r-IC_GAME_ROWS]==g_icOwnVk[o-IC_GAME_ROWS])) g_icOwnVk[o-IC_GAME_ROWS]=0;
        LOG("controller: controller.ini from before version 5 - the taser on the right stick click: %s", g_padAct[IC_TASER]==PI_RS?"yes":"no"); }
    if(ver<6){   /* (user 2026-12-24 "swap the secondary attack button with the backhand button"): both inputs of the two rows, and their second keys; the first keys: CtlSwapKeys */
        int p=g_padAct[IC_BACKHAND]; g_padAct[IC_BACKHAND]=g_padAct[IC_TASER]; g_padAct[IC_TASER]=p;
        p=g_padAct2[IC_BACKHAND]; g_padAct2[IC_BACKHAND]=g_padAct2[IC_TASER]; g_padAct2[IC_TASER]=p;
        p=g_icAltVk[IC_BACKHAND]; g_icAltVk[IC_BACKHAND]=g_icAltVk[IC_TASER]; g_icAltVk[IC_TASER]=p;
        LOG("controller: controller.ini from before version 6 - Backhand and Ranged weapon swapped"); }
}
static void CtlSaveIni(void)
{   FILE *f; int i;
    if(!g_icPersist) return;
    f=fopen("controller.ini","w"); if(!f) return;
    fputs("# Game controller mapping, written by the Configure Input screen (Restroom). Delete a line to get its default back.\n",f);
    fputs("VERSION=6\n",f);
    fputs("# Race actions: ACTION=INPUT, ACTION_2=its second INPUT   (INPUT: A B X Y LB RB LT RT LS RS START BACK L4 R4 DPAD_UP/DOWN/LEFT/RIGHT STICK_UP/DOWN/LEFT/RIGHT RSTICK_UP/DOWN/LEFT/RIGHT NONE)\n",f);
    for(i=0;i<IC_ROWS;i++) fprintf(f,"%s=%s\n%s_2=%s\n",g_icIni[i],g_padAct[i]>=0?g_piIni[g_padAct[i]]:"NONE",g_icIni[i],g_padAct2[i]>=0?g_piIni[g_padAct2[i]]:"NONE");
    fputs("# Each action's second keyboard key (decimal virtual-key code, 0 = none)\n",f);
    for(i=0;i<IC_ROWS;i++) fprintf(f,"ALTKEY_%s=%d\n",g_icIni[i],g_icAltVk[i]);
    fputs("# The keyboard keys of Block, Use item, Next item, Medikit, Adrenaline, Ranged weapon, Previous / Next weapon, Swing only (decimal virtual-key codes)\n",f);
    for(i=IC_GAME_ROWS;i<IC_ROWS;i++) fprintf(f,"KEY_%s=%d\n",g_icIni[i],g_icOwnVk[i-IC_GAME_ROWS]);
    fputs("# Menu navigation: NAME=KEY (key names or a decimal virtual-key code, NONE)\n",f);
    for(i=0;i<CB_N;i++){ int v=g_ctlVk[i];   /* single digits would read back as the keys 0..9 */
        if(!v) fprintf(f,"%s=NONE\n",g_ctlName[i]); else if(v==8) fprintf(f,"%s=BACK\n",g_ctlName[i]); else if(v==9) fprintf(f,"%s=TAB\n",g_ctlName[i]); else fprintf(f,"%s=%d\n",g_ctlName[i],v); }
    fclose(f);
}

/* ---- XInput ---- */
static CtlGetState g_ctlGet; static int g_ctlGetTried;
static CtlGetState CtlXInput(void)
{   HMODULE x; if(g_ctlGetTried) return g_ctlGet; g_ctlGetTried=1;
    x=LoadLibraryA("xinput1_4.dll"); if(!x) x=LoadLibraryA("xinput1_3.dll"); if(!x) x=LoadLibraryA("xinput9_1_0.dll"); if(!x){ LOG("controller: no XInput"); return 0; }
    g_ctlGet=(CtlGetState)GetProcAddress(x,"XInputGetState"); if(g_ctlGet) LOG("controller: XInput ready"); return g_ctlGet; }
/* ---- the back paddles (L4 / R4) through SDL3: XInput has none.  Only the controller thread (CtlThread) calls SDL here - the gamepad subsystem with its
   events off (the game window's SDL_PollEvent must not get a gamepad event stream) and SDL_UpdateGamepads by hand; the first gamepad that reports a right
   paddle is used, looked for again every 2 s while there is none.  CtlPadRead takes the cached bits (it is also called on the game thread: inputcfg.inc) ---- */
static volatile LONG g_padPaddleBits;    /* 1 L4 held, 2 R4 held */
static volatile int g_padHasPaddles;     /* a gamepad with back paddles is open */
static void CtlPaddles(DWORD now)
{   static int state; static SDL_Gamepad *gp; static DWORD lastScan; LONG bits=0;
    if(state<0) return;
    if(!state){ if(!SDL_InitSubSystem(SDL_INIT_GAMEPAD)){ LOG("controller: no SDL gamepads (%s) - no back paddles", SDL_GetError()); state=-1; return; }
        SDL_SetJoystickEventsEnabled(false); SDL_SetGamepadEventsEnabled(false); state=1; lastScan=now-5000; }
    SDL_UpdateGamepads();
    if(gp && !SDL_GamepadConnected(gp)){ SDL_CloseGamepad(gp); gp=NULL; LOG("controller: the pad with back paddles is gone"); }
    if(!gp && now-lastScan>2000){ int n=0, i; SDL_JoystickID *ids=SDL_GetGamepads(&n); static int lastN=-1; lastScan=now;
        for(i=0;ids && i<n && !gp;i++){ SDL_Gamepad *g=SDL_OpenGamepad(ids[i]); int has; if(!g) continue;
            has=SDL_GamepadHasButton(g,SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1) || SDL_GamepadHasButton(g,SDL_GAMEPAD_BUTTON_LEFT_PADDLE1);
            if(n!=lastN) LOG("controller: SDL gamepad %d of %d \"%s\" (type %d): back paddles %s", i+1, n, SDL_GetGamepadName(g) ? SDL_GetGamepadName(g) : "?", (int)SDL_GetGamepadType(g), has ? "yes" : "no");
            if(has) gp=g; else SDL_CloseGamepad(g); }
        if(n!=lastN && !n) LOG("controller: SDL sees no gamepad - no back paddles");
        lastN=n; if(ids) SDL_free(ids); }
    if(gp){ if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_LEFT_PADDLE1)) bits|=1; if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1)) bits|=2; }
    {   static LONG prev; if(bits!=prev && g_log) LOG("controller: back paddles L4 %d R4 %d", (int)(bits&1), (int)((bits>>1)&1)); prev=bits; }
    g_padHasPaddles=gp!=NULL; InterlockedExchange(&g_padPaddleBits,bits); }
/* which pad inputs are held on any connected pad: on[PI_N] (sticks with hysteresis: press > 50 %, release < 30 %); returns 1 when a pad is connected */
static int CtlPadRead(int *on)
{   static int stick[8]; CtlGetState get=CtlXInput(); int pad, any=0, i;
    for(i=0;i<PI_N;i++) on[i]=0;
    { LONG b=g_padPaddleBits; if(b&1) on[PI_L4]=1; if(b&2) on[PI_R4]=1; }
    if(!get) return 0;
    for(pad=0;pad<4;pad++)
    {   CtlState st; int k; if(get((DWORD)pad,&st)!=0) continue; any=1;
        for(i=0;i<PI_N;i++) if(g_piMask[i] && (st.pad.wButtons&g_piMask[i])) on[i]=1;
        if(st.pad.bLT>100) on[PI_LT]=1; if(st.pad.bRT>100) on[PI_RT]=1;
        for(k=0;k<8;k++){ int ax = k<4 ? ((k==0||k==1)?st.pad.sLY:st.pad.sLX) : ((k==4||k==5)?st.pad.sRY:st.pad.sRX), dir=(k==0||k==3||k==4||k==7)?1:-1, mag=ax*dir;   /* order: up down left right (k&3) */
            stick[k]= stick[k] ? (mag>10000) : (mag>16000); if(stick[k]) on[PI_SU+k]=1; }
    }
    return any; }
static int CtlInRace(void){ return g_lastSceneTick && (int)(GetTickCount()-g_lastSceneTick)<600; }

static DWORD WINAPI CtlThread(LPVOID unused)
{   BYTE have[256]; DWORD since[256]; DWORD lastRep[256];
    (void)unused;
    if(!CtlXInput()) return 0;
    memset(have,0,sizeof have); memset(since,0,sizeof since); memset(lastRep,0,sizeof lastRep);
    for(;;)
    {   BYTE want[256]; int on[PI_N], vk, race; DWORD now;
        memset(want,0,sizeof want); Sleep(8); now=GetTickCount(); race=CtlInRace();
        CtlPaddles(now);
        if(g_log){ static DWORD lastLog; if(now-lastLog>5000){ int tmp[PI_N], pads=CtlPadRead(tmp), held=0, i; HWND fg=GetForegroundWindow(); DWORD pid=0; lastLog=now; for(i=0;i<PI_N;i++) held+=tmp[i]; if(fg) GetWindowThreadProcessId(fg,&pid);   /* (RR_LOG: what the pad thread sees - the Steam Deck: user, "steam deck controls didnt work") */
            LOG("controller: pad %s, %d inputs held, foreground %p (process %lu, ours %lu, game window %p) -> %s", pads ? "connected" : "none", held, (void*)fg, (unsigned long)pid, (unsigned long)GetCurrentProcessId(), (void*)g_hwnd, RrOurFocus() ? "reading" : "ignored (not focused)"); } }
        if(g_hwnd && RrOurFocus() && !g_icPadCapture)
        {   CtlPadRead(on);   /* (no pad: all off - the second keyboard keys below still work) */
            if(race)
            {   int r;
                for(r=0;r<IC_ROWS;r++){ int p=g_padAct[r], p2=g_padAct2[r]; if((p>=0 && on[p]) || (p2>=0 && on[p2])){ int v=IcActVk(r); if(v) want[v]=1; } }   /* (either of its inputs) */
                if(!g_padHasPaddles && on[PI_DU] && CtlPadUser(PI_DU,NULL)<0){   /* (no back paddles: nitro bound only to them boosts on the D-pad Up) */
                    int p=g_padAct[6], p2=g_padAct2[6]; if((p==PI_L4||p==PI_R4||p<0) && (p2==PI_L4||p2==PI_R4||p2<0) && (p>=0||p2>=0)){ int v=IcActVk(6); if(v) want[v]=1; } }
                if(on[PI_START]||on[PI_BACK]) want[27]=1;
            }
            if(race){ int r; for(r=0;r<IC_ROWS;r++){ int a2=g_icAltVk[r]; if(a2 && (GetAsyncKeyState(a2)&0x8000)){ int v=IcActVk(r); if(v && v!=a2) want[v]=1; } } }   /* an action's second key held: its first key */

            else
            {   int b; for(b=0;b<CB_N;b++){ int v=g_ctlVk[b]; if(v && on[g_cbToPi[b]]) want[v]=1; } }
        }
        for(vk=1;vk<256;vk++)
        {   if(want[vk]!=have[vk]){ SetKey(vk,want[vk]); have[vk]=want[vk]; since[vk]=now; lastRep[vk]=now; }
            else if(want[vk] && !race && vk>=37 && vk<=40 && now-since[vk]>350 && now-lastRep[vk]>110){ PostKey(vk,1); lastRep[vk]=now; }   /* menu auto-repeat for the arrows */
        }
    }
}
static void StartController(void)
{   char *e=getenv("RR_CONTROLLER"); static int started;
    if(started) return; if(e && !_stricmp(e,"off")) return;
    if((getenv("RR_HEADLESS") || getenv("RR_SCRIPT")) && !getenv("RR_PADTEST")) return;   /* tests: never (test switch RR_PADTEST=1: the pad thread in a quiet run too - it reads, but types nothing while the game is not in front) */
    started=1; CtlLoadIni(); CreateThread(NULL,0,CtlThread,NULL,0,NULL);
}
