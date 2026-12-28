# Open Rash Next on the Steam Deck

Open Rash Next is a Windows program, so the Steam Deck runs it through **Proton** (Steam's Windows compatibility layer). It is
built on a Windows PC and the finished folder is copied to the Deck. Nothing needs to be installed on the Deck itself.

You still need your own copy of *Road Rash* for Windows 95 (see [readme.md](readme.md)); its content is not part of this repository.

## What was changed in the code for the Steam Deck

The game ran on Windows but not under Proton. These are the changes that fixed it, with the problem each one solved.

### 1. The DLLs renamed: `ddraw.dll` / `dsound.dll` became `rrddraw.dll` / `rrdsound.dll`

**Problem:** the game's graphics and sound layers were DLLs named after the system ones, `ddraw.dll` and `dsound.dll`, so that
the old exe would load them in place of DirectDraw and DirectSound. Proton (Wine) has its own built-in `ddraw.dll` and `dsound.dll`
and loads those first, ignoring the copies next to the exe. The game then ran on Wine's DirectDraw: menu pictures broke, the
3D world was missing, and Windows-only behaviour the shims had removed came back (for example the native "You have a game in
progress that has not yet been saved" message box). The `WINEDLLOVERRIDES="ddraw,dsound=n,b"` launch option was the workaround,
and it did not take effect on the Deck.

**Change:** names that Windows and Wine do not have, so the game's own DLLs are always loaded and no launch options are needed:

- `scripts\build_ddraw.ps1` / `scripts\build_dsound.ps1`: build `rrddraw.dll` / `rrdsound.dll` (`/Fe:`), and the `.def` files say
  `LIBRARY rrddraw` / `LIBRARY rrdsound`.
- `scripts\link.ps1`: the game no longer links against the system `ddraw.lib` / `dsound.lib`. It imports `DirectDrawCreate` /
  `DirectSoundCreate` through the import libraries the shim builds produce (`analysis\build\sdl\rrddraw.lib` / `rrdsound.lib`).
  An import library made from the `.def` alone gave the decorated name `_DirectDrawCreate@12`, which does not link. If the import
  libraries are missing, `link.ps1` builds the shims first, and `scripts\build_quick.ps1` now builds the shims before the game.
- Every `GetModuleHandleA("ddraw.dll")` / `GetModuleHandleA("dsound.dll")` in the game and the shims (music, jukebox, sound mix,
  splash sounds, weather sounds, video playback, the picture loader) now names `rrddraw.dll` / `rrdsound.dll`.

### 2. The shader compiler under its own name: `rr_d3dcompiler_47.dll`

**Problem:** the True 3D renderer compiles its HLSL shaders at start-up with `d3dcompiler_47.dll`. Proton has a built-in copy of
that DLL too and loads it ahead of one next to the exe. It is Wine's own, separate compiler, not Microsoft's, so the shaders would not
be compiled by the same compiler they are tested with on Windows.

**Change:** `src\platform\world3d\render3d.h` first loads `rr_d3dcompiler_47.dll`: Windows' own 32-bit compiler
(`C:\Windows\SysWOW64\d3dcompiler_47.dll`), shipped next to the exe under a name Proton has no built-in copy of. If that file is
missing it falls back to `d3dcompiler_47.dll`.

### 3. One JPEG decoder on every platform: stb_image instead of Windows' WIC

**Problem:** the menu, story and postcard pictures (the game's `.RRI` files) are JPEGs. They were decoded with Windows Imaging
Component (WIC). Under Proton, WIC decoded some of them to black, so the menus showed their text on black backgrounds.

**Change:** `src\platform\ddraw\jpeg.c` (it replaces `wicjpeg.c`) decodes with
[stb_image](https://github.com/nothings/stb) (`stb_image.h` v2.30, public domain / MIT, JPEG only), the same code on Windows and
on the Deck. The shim exports `RR_DecodeJpeg(data, size, &w, &h)` (24-bit BGR pixels, rows top to bottom) and `RR_FreeImage`.
`src\assets\imgload.c` (the game's `RriLoad`, which replaced the original IJG libjpeg decoder) finds them with
`GetProcAddress(GetModuleHandleA("rrddraw.dll"), ...)`. When a picture fails to load it now says why in the log (`RR_LOG`): no
decoder export, cannot open the file (with the error code), cannot read it, cannot decode it.

The menu test's golden screens were recorded again: the screens are the same, but stb_image's pixels differ slightly from WIC's,
so the picture hashes changed.

### 4. Fonts shipped with the game

**Problem:** the menus and the HUD asked Windows for Impact, Arial and Bahnschrift. The Deck has none of them, so the text came out
in a fallback font with different sizes.

**Change:** `RrFont()` in `src\platform\ddraw\rrddraw.c` loads open-licence look-alikes from `fonts\` (in the game folder, or next to the
exe) with `AddFontResourceExA(..., FR_PRIVATE, 0)`, for the game's process only and nothing installed: **Anton** for Impact,
**Arimo** (regular and bold, Arial's metrics) for Arial, **Barlow Condensed** Medium / SemiBold for Bahnschrift. The same fonts are used
on Windows, so both look alike. If a file is missing, the original Windows font is used.

### 5. The controller under Gamescope

**Problem:** on the Deck the keyboard and trackpad worked but the controller did nothing. The controller code only reads the pad
while the game's window is in the foreground. Under Gamescope / Proton `GetForegroundWindow()` usually returns `NULL`, or a window
of the game other than the main one, so the pad was always ignored.

**Change:** `RrOurFocus()` in `rrddraw.c`, used by `src\platform\ddraw\controller.inc`: no foreground window, or any window that
belongs to the game's process, counts as focused. (On Windows "no foreground window" only happens for a moment.) The pad thread
also logs what it sees every 5 seconds (pad connected, buttons held, the foreground window and its process, read or ignored).

### 6. No settings in the registry

The game keeps all its settings and saves in files in its folder (`video.ini`, `controller.ini`, `RoadRash.cfg`, `*.RRS`). It does not
read or write the registry, so a fresh Proton prefix behaves the same as a Windows PC. The leftover `data\Road Rash.reg` was
deleted.

### 7. Steam Deck detection and the graphics presets

**Change:** `VidOnDeck()` in `src\platform\ddraw\winscale.inc` detects a Deck: the `SteamDeck=1` environment variable that Steam
sets, or the DMI product name `Z:\sys\devices\virtual\dmi\id\product_name` (Proton maps the Linux root to `Z:`) containing
`Jupiter` (LCD Deck) or `Galileo` (OLED Deck). On a Deck the defaults are the **Steam Deck** preset (`VidGfxPreset(1)`): near draw
distance and every optional True 3D effect but the grass off. Each True 3D effect has its own row under Video Options > True 3D detail, so a player
can turn back on what the Deck can afford. `video.ini` stores `gfx_device` (0 = PC, 1 = Steam Deck). If a `video.ini` made on the
other kind of machine is copied over, its detail settings are ignored and the local preset is used.

### 8. Speed (the Deck's CPU)

The game is capped at 60 fps (its logic ticks at 60 Hz). On the Deck it ran at ~50 fps whatever the GPU clock or TDP limit, so
the limit was the CPU: one core runs the game and the shim's per-frame work. Changes:

- **Grass:** the tufts' ground triangles are indexed by road piece (`g_w3grStart`), so each frame only looks at the pieces in view
  (it was ~3 ms a frame walking all 85,000 triangles in the City, now ~0.3 ms).
- **Frame copy** (`GpuCompose` in `src\platform\ddraw\gpuscene.inc`, the game's 8-bit frame turned into the background and
  overlay pictures): two buffers made once instead of 2 x 1.2 MB `malloc`'ed every frame, and each row copied in three runs
  (left of the 3D view, the view, right of it) instead of a test per pixel: ~1.9 ms down to ~0.7 ms a frame on a desktop CPU.
- **Live stretch rebuild** (`W3Live` in `src\platform\ddraw\world3d.inc`, the 3D mesh of the road ring round the camera): rebuilt
  every 8 road pieces instead of every piece. It covers 7 pieces more behind the camera, so it always holds the ring. Average
  ~0.9 ms down to ~0.35 ms a frame. (`RR_W3LIVEQ=1` brings back the old behaviour, for comparison.)
- **Building shadows** (a sun shadow map: one more render of the world each frame) were removed.
- **Profiler:** `RR_PROFILE=1` logs, every 300 frames, the average and worst time of each stage of a frame (CPU) and of the 3D
  passes (GPU timestamp queries), to find what costs the most on the Deck.

### Testing under Proton without the Deck

The fixes above were checked under Proton on a Windows PC: WSL2 (Ubuntu 24.04), [umu-launcher](https://github.com/Open-Wine-Components/umu-launcher)
1.4.4 with GE-Proton and the Steam Linux Runtime, software Vulkan (lavapipe) and a virtual X display (Xvfb). The game folder has to be
copied into the Linux file system: Proton cannot use a `/mnt/c/...` path as the game's drive. With no `WINEDLLOVERRIDES` set it
loads the game's own DLLs, renders True 3D and decodes the pictures, the same as on the Deck.

---

# Playing it on the Deck

## 1. Make the game folder (on the Windows PC)

Build the game (see "Building" in [readme.md](readme.md)):

```powershell
scripts\build_quick.ps1
```

Then make one folder (for example `C:\Games\roadrashnext`) that holds:

| From | Into the folder |
|---|---|
| your game folder `data\` (`AUDIO\`, `DATA\`, `IMAGES\`, `TEXT\`, `VIDEO_UP\`, ..., plus `fonts\` and `mod\` if you have them) | as it is |
| `data\mods\courses\t1.rrc` .. `t5.rrc` (the Course Editor's edits: forks, bends, the Peninsula's marsh, ...) | `mods\courses\` |
| `analysis\build\OpenRash.exe` | `OpenRash.exe` |
| `analysis\build\sdl\rrddraw.dll`, `rrdsound.dll`, `SDL3.dll` | as they are |
| `C:\Windows\SysWOW64\d3dcompiler_47.dll` (the 32-bit shader compiler) | renamed to **`rr_d3dcompiler_47.dll`** |

Leave these out:

- `RoadRash.exe` / `RashMe.exe` (the original game; Open Rash Next does not use them).
- `video.ini` and `RoadRash.cfg` from your PC: they hold your PC's settings. Without them the Deck starts with its own (see section 4).
- Crash dumps, logs (`crash.*`, `rr_log.txt`), test saves and the `screenshots` folder.
- The old `ddraw.dll` / `dsound.dll` / `d3dcompiler_47.dll` from before version 0.1.105, if your folder still has them. Under Proton
  those names load Wine's own DLLs instead of the game's, which gives a black or broken picture.

Why the DLL names matter: Proton puts its own built-in `ddraw.dll`, `dsound.dll` and `d3dcompiler_47.dll` ahead of any copy next
to the exe. The game's are named `rrddraw.dll` / `rrdsound.dll` / `rr_d3dcompiler_47.dll` so Proton loads them as they are, with
no `WINEDLLOVERRIDES` launch option.

### Fonts

The menus use Anton, Arimo and Barlow Condensed. Windows usually has look-alikes; the Deck does not. Put these files in
`data\fonts\` (they are free fonts from [Google Fonts](https://fonts.google.com), under the SIL Open Font License / Apache 2.0):

```
Anton-Regular.ttf  Arimo-Regular.ttf  Arimo-Bold.ttf  BarlowCondensed-Medium.ttf  BarlowCondensed-SemiBold.ttf
```

The game loads them from there at start-up, for itself only. Nothing is installed.

**The course edits matter:** the game reads `mods\courses\t<n>.rrc` at every race start and builds the True 3D course from the
original road plus those edits. Without them the Deck runs the original, unedited courses: no forks as edited, old bends, a
different-looking level (2026-12-16: the Deck showed "an older version of the level" for exactly this reason). Only the five
`t<n>.rrc` files are read; the editor's `.bak_*` / `.now_*` copies are not needed. `world3d\*.rrx` files are not needed either:
the course file is made again at every race start (`CourseFile` in `src\render\world3d_feed.c`; the cache is off unless
`RR_W3CACHE=1`).

## 2. Copy it to the Deck

### The usual way: GitHub Sync's Deck tab

The **GitHub Sync** app (`C:\development\s3\GitHubSync`, installed at `%LOCALAPPDATA%\GitHubSync\GitHubSync.exe`, Desktop / Start
menu shortcut "GitHub Sync") has a Deck release entry **road-rash-next** that copies to `/home/deck/Games/roadrashnext`. Its file
list is `RoadRashNext.Files()` in `DeckGames.cs`:

- `analysis\build\OpenRash.exe`, `analysis\build\sdl\rrddraw.dll`, `rrdsound.dll`, `SDL3.dll`, and `SysWOW64\d3dcompiler_47.dll` as
  `rr_d3dcompiler_47.dll`;
- `data\AUDIO`, `DATA`, `IMAGES`, `TEXT`, `VIDEO_UP`, `fonts`, `mod` (no `.dmp` / `.log` / `.tmp` / `.bak`);
- `data\mods\courses\t<n>.rrc` (added 2026-12-16 - it was missing, see above);
- `data\world3d\t<n>_l<n>.rrx` (not read by the game; harmless).

It never sends `video.ini`, `RoadRash.cfg`, `controller.ini` or saves, so the Deck keeps its own settings. Both
`scripts\build_ddraw.ps1` (the DLL) and `scripts\build.ps1` (the exe) must have been run first: `build.ps1` alone leaves an old DLL.
When you change the list, rebuild the app with `dotnet publish -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true`
and copy `GitHubSync.exe` into `%LOCALAPPDATA%\GitHubSync`.

### Checking the Deck over SSH

`ssh steamdeck` works from this PC (key `~/.ssh/id_ed25519_deck`; details in `D:\development\steam-deck\README.md`). It fails
with a timeout while the Deck sleeps. Useful checks (read-only):

```sh
ssh steamdeck 'cd ~/Games/roadrashnext && ls -la --time-style=+%F_%H:%M; ls mods/courses; head -20 video.ini'
```

Compare file dates and sizes with `analysis\build` and `data\mods\courses`. SSH as `deck` has no sudo and cannot power the Deck off.
A job left behind with `nohup` / `setsid` is killed when the SSH session ends; `systemd-run --user --unit=<name> bash -c "..."` (with
`XDG_RUNTIME_DIR=/run/user/1000`) keeps running.

### By hand

Any of these works:

- **USB stick / microSD card:** copy the folder over, then in Desktop Mode move it to, for example, `/home/deck/Games/roadrashnext`.
- **Network:** a shared folder on the PC, opened in Desktop Mode's file manager (Dolphin), or a tool such as Warpinator or KDE Connect.

The folder is about the size of your game data plus ~10 MB. Copy the whole folder again for each new build, or just the four
files from `analysis\build` if only the code changed.

## 3. Add it to Steam

In **Desktop Mode**:

1. Open Steam, then **Games > Add a Non-Steam Game to My Library > Browse**, and pick `OpenRash.exe` in the folder.
2. In the library, right-click it, then **Properties**:
   - **Start In:** the folder that holds `OpenRash.exe`, for example `"/home/deck/Games/roadrashnext/"`. The game looks for its data,
     settings and saves in the folder it starts in.
   - **Launch Options:** leave this empty. (`RR_LOG=rr_log.txt %command%` writes a log next to the exe, which helps if something goes wrong.)
3. **Compatibility:** tick "Force the use of a specific Steam Play compatibility tool" and choose **Proton Experimental**
   (GE-Proton works too).

Go back to **Gaming Mode** and start it from the library (under Non-Steam).

## 4. Settings on the Deck

- **Graphics preset:** the game detects a Steam Deck and picks the **Steam Deck** preset under Video Options > True 3D detail
  (the near draw distance, grass on, the other effects off, AMD FSR 1 upscaling at Ultra quality). Change any row there to turn effects back
  on (they apply from the next race). The **High (RTX 3080)** preset is for desktop PCs.
- `video.ini` stores the machine its settings were made on (`gfx_device`). If you copy a PC's `video.ini` to the Deck anyway,
  the Deck ignores its detail settings and uses the Steam Deck preset.
- Settings and saves stay in the game folder: `video.ini`, `controller.ini`, `RoadRash.cfg` and the `*.RRS` saved games.
  The game does not use the Windows registry.

## 5. Controls

The Deck's controls appear to the game as an Xbox controller (through Steam Input), so the default **Gamepad** controller layout
works:

- **Menus:** D-pad / left stick to move, **A** or **Start** to choose, **B** or **Back** to go back.
- **Races:** set each action (accelerate, brake, turn, lean, nitro, swing, kick, backhand, dismount) to a button under
  **Game Options > Configure Input**: each action has two columns, "1st" and "2nd" (a second key and a second pad input). By
  default the D-pad steers (left / right), brakes (down) and boosts (up); **Start** pauses. The bindings are saved in `controller.ini`.
- **Display:** on a Deck the default is borderless fullscreen, and for fullscreen (exclusive) 1280×800 at 60 Hz, set when there is
  no `video.ini` yet (and by Video Options > Defaults). A `video.ini` written earlier keeps its own settings: the Deck's own had
  `mode=2`, 1152×720 at 90 Hz, on 2026-12-16. Delete it (or press Defaults) to get the new ones.
- **Refresh rate:** races run 60 frames a second, so set the Deck's screen to 60 Hz too (quick menu > Performance > Refresh rate,
  with a per-game profile). On the 90 Hz OLED panel, 60 frames judder. The game cannot set the panel's rate itself.
- **Menus:** under Proton every menu frame is also drawn into the window with GDI, so changing a menu option no longer flashes
  white (the game's menu buttons are child windows, so Proton composites the window and showed its blank GDI pixels). `RR_GDIMIRROR=0` turns it off.
- The game only reads the controller while its window has focus. In Gaming Mode it always has focus.

## 6. Frame rate

The game runs at **60 frames a second at most**, as the original did (its race logic ticks 60 times a second). If the Deck
shows less than 60:

- Stay on the Steam Deck preset. **Draw distance** costs the most, then **Window interiors** and **Puddle reflections**.
- **Power limits** (measured 2026-12-26 on an OLED Deck, Steam Deck preset, the heaviest course and weather - Sierra, heavy
  snow - with the 60 fps cap): TDP 10 W or GPU 1000 MHz still hold 60; at 9 W it is 59.8 and at 8 W 57; at 900 MHz 56 and at
  800 MHz 50. A whole race at 10 W + 1000 MHz averaged 60.0 fps at 8.2 W. Uncapped at 15 W the same race start runs at ~100 fps.
- **Grass** costs next to nothing since it is drawn by the graphics chip: Sierra uncapped is 168 fps at High and 170 without.
  The power limits above are the same with Grass at High (a whole race at 10 W + 1000 MHz: 59.9 fps, 8.6 W).
  So since 0.1.2002 Grass is On or Off (On = the old High), and On in the Steam Deck preset.
- **All five courses, 0.1.2290** (measured 2026-12-28, Steam Deck preset, level 5). Uncapped, the same frames as the build of 27 December:
  City 156 fps (was 175), Sierra 82 (94), Peninsula 152 (169), Napa 225 (240), Pacific 153 (159) - end to end at skip speed, so harder than riding.
  Riding at the 60 cap through each course's slowest places: 60.0, but the City 59.2 - 59.5 (its fork, and torrential rain). At 10 W + 1000 MHz the same:
  60.0, the City 59.2 - 59.4. The Sierra river (0.1.2295) costs ~2.6 ms of GPU time and still holds 60.0 at 10 W in heavy snow.
- The game shows these settings (10 W, 1000 MHz, 60 fps) once in a box at the first menu on a Deck (`deck_tip` in `video.ini`), and
  under the preset row in Video Options > True 3D detail. It cannot set them itself.
- To see where the time goes, set Launch Options to `RR_PROFILE=1 RR_LOG=rr_log.txt %command%`, play a race, then read
  `rr_log.txt`: every 300 frames it logs the frame rate and the time each stage took (`game`, `present`, `w3 draw`, `live`,
  `grass`, `frame copy`, ..., and the GPU's `world` time) in milliseconds.

### Longer on a battery

- **Video Options > True 3D detail > Race frame rate = 30** draws every second picture: half the drawing work, the biggest saving.
  The race runs just as fast. (Set the Deck's screen to 60 Hz: 30 pictures then line up with it.)
- **AMD FSR upscaling** (same page; Ultra quality in the Steam Deck preset) draws the 3D picture with fewer pixels and brings it
  up to the screen. It saves less in this game than in most: the world costs more in geometry than in pixels.
- At 60 the game now needs far less than a full frame's time, so a lower **TDP limit** in the quick-access menu is worth trying:
  bring it down a watt at a time until the frame rate starts to drop, then go back up one.
- DLSS is not possible: it needs an NVIDIA card and a 64-bit program; the Deck has an AMD chip and the game is 32-bit.

## 7. Troubleshooting

| What you see | Cause and fix |
|---|---|
| Black screen or broken picture | An old `ddraw.dll` / `dsound.dll` / `d3dcompiler_47.dll` is in the folder. Delete them; the game needs `rrddraw.dll`, `rrdsound.dll`, `rr_d3dcompiler_47.dll`. |
| No 3D world in races, only the sky / HUD | `rr_d3dcompiler_47.dll` is missing: copy `C:\Windows\SysWOW64\d3dcompiler_47.dll` under that name. |
| No 3D world on some courses, `crash.txt` says exception 80000001 | A build before 0.1.1998: making the course file probed a guard page, which Proton does not forgive. Copy the new `OpenRash.exe` and `rrddraw.dll`. |
| Menu pictures black, text shows | An old build (before 0.1.105 it used a Windows-only picture decoder). Copy the new `OpenRash.exe` and `rrddraw.dll`. |
| Plain or wrong fonts in the menus | `data\fonts\` is missing (see "Fonts" above). |
| The game closes at once or reports missing files | **Start In** does not point at the game folder, or `AUDIO\`, `DATA\`, ... are not in it. |
| The controller does nothing, the touchscreen / trackpad does | Check that Steam Input is on for the game (controller icon in its properties) and uses a Gamepad layout. With `RR_LOG=rr_log.txt` the log has a line about the controller every 5 seconds. |
| A course looks like an older version (no edited forks, old bends) | `mods\courses\t<n>.rrc` is missing or old on the Deck: copy `data\mods\courses\t1.rrc` .. `t5.rrc`. |
| Napa / scenery changes from the PC missing | An old `rrddraw.dll`: run `scripts\build_ddraw.ps1` before sending (`build.ps1` builds only the exe). |
| Menus flash white when an option changes | An old `rrddraw.dll` (before the menu GDI copy, 2026-12-16). Copy the new one. |
| Wrong resolution / 90 Hz on the Deck | The Deck's `video.ini` keeps what was set before. Delete it or press Video Options > Defaults. |
| Settings from the PC show up on the Deck | A PC `video.ini` was copied. Delete it, or ignore it: the Deck uses its own preset (see section 4). |
