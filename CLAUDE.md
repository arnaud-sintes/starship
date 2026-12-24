# Starship

Personal 2D space shooter: C++ (latest std), Win32 + OpenGL + NanoVG (vector graphics), miniaudio (sound), MSVC solution, x64 only.

## Build

```bash
"/c/Program Files/Microsoft Visual Studio/18/Community/MSBuild/Current/Bin/MSBuild.exe" starship.sln \
  -p:Configuration=Release -p:Platform=x64 -p:PostBuildEventUseInBuild=false -m -v:m -nologo
```

- Always build BOTH `Release` and `Debug` before declaring work done.
- `-p:PostBuildEventUseInBuild=false` skips `package/package.bat` (zip packaging), which fails outside real release flows; the pre-build step (packer.exe -> `resource.dat`) still runs.
- Output: `.runtime/<Config>/starship.exe`, run it from that directory (loads `./resource.dat`).
- The exe links as SUBSYSTEM:WINDOWS with `/ENTRY:mainCRTStartup` (plain `main`, no console — do not "fix" this back to Console).

## Architecture (one class = one job; keep it that way)

- `main.cpp` — window/GL/NanoVG setup, fixed-timestep loop: simulation ticks at exactly 60Hz via a wall-clock accumulator (late frames trigger catch-up ticks, capped at 5), rendering paced separately to 60fps by `core/Timer` (vsync off).
- `Game` — composition root: input decoding, prologue / stage / game-over state machine, click-to-retry (rebuilds `World` through `unique_ptr`).
- `World` — the simulation only: entities in `std::vector` (mark-dead + `erase_if` compaction), collisions, score, plasma shield, alerts, audio *events*. Knows nothing about rendering or Win32.
- `SceneRenderer` / `Hud` — drawing only, take `const World &`; everything is culled against the ship-centered screen rect before touching NanoVG. `SceneRenderer` orchestrates the frame: gather lights and planets, backdrop (gas, stars, planets), smoke and plumes, halos / bosses / rings (NanoVG), the small solids (`_AddModels`: hulls, mines, goodies, turret, decoy), the letters of the goodies, energy shield, beams and sparks, then the development. The HUD, the menus and the cursor come after it (`Game::_DrawOverlay`), so they stay sharp.
- `Graphics` — what a frame is drawn with: NanoVG + the shader passes, the GPU time and the quality (automatic fallback to low). Owns GL objects: created AND destroyed with the context current (see `main.cpp`).
    - `Gpu` — thin helpers over GL (`ShaderProgram`, `RenderTarget`, `GpuTimer`, blending, shared GLSL noise); shader errors throw at startup with the compiler log.
    - `Backdrop` — procedural gas clouds (lit, with the shadows of the planets) and the attractors as planets; `SpriteBatch` — glows, beams, smoke, shards, flares in one instanced draw; `MeshBatch` — every small solid in one indexed draw, shaded on the CPU (face paints by index, for what changes with time); `EnergyShield` — the plasma bubble; `PostProcess` — HDR targets, gravity lens, shockwaves, heat, bloom, tone mapping, grade.
- `LightField` — the lights of the frame (the 32 strongest), shared by the shaders and by the CPU shading (`Mesh3D`, `MeshBatch`, smoke). Gathered in `SceneRenderer::_GatherLights`: something new that burns needs its line there.
- `Effects` — particles, flashes, shockwaves, camera (shake, punch, bars, white-out): observes the `World` after each tick (`World::Explosions()`, `Blasts()`, `Losses()`, `BossWreck()`...), NEVER feeds back into it. Owns `Wreckage`.
- `Wreckage` — the parts of what was destroyed (`World::Losses()`, cleared every tick: something new that can die must push its `Loss`), and the plates the ship sheds: hot, tumbling, cooling, gone. Always darker than the threats, touches nothing. `Piece::skin` = how much its surface glows (metal does, rock doesn't); paint 1 = the broken sides.
- `Staging` — the shows, owned by `Game`: the jump between missions (`eStep::jump`), the boss entrances (`eStep::bossEntrance`, once per game), the slow motion and push-in of the last kill and of the boss deaths. Gives a pace and a `SceneRenderer::Shot` (zoom, offset, tunnel, flash); a click skips jump and entrance (`Skip`), a retry has neither. The world is frozen during them.
- `Scenery` — the place, drawn by `SceneRenderer` from the mission progress: blockade fleet (stage 1), size and position of the planet Stellis Secura (`Scenery::Planet`, drawn by the `Backdrop` shader), asteroids and wrecks on 3 parallax layers, blurred rocks close to the camera (never near the center). Endless, everything from the hash of its cell; hazy and dark so that nothing looks solid.
- `Hulls` — the 3D ships and missiles, generated from the `Rocket` stats (armor ring = shield = the hit circle, tanks = propellant, bell = engine, pods = rotators, guns = laser beams) and cached by those stats; the state (shield, fuel bands, thrust) is only paint. `Hulls::MainNozzles` is where flames and heat start: keep it in step with the meshes. A new stat that must be seen goes in its `Build` AND in the cache key. The builders return separate parts (`Hulls::Parts`): that is what `Wreckage` throws; plates are lost in the order of `Hulls::LostPlates`.
- `Items` — the 3D mines, goodies (medallion + tumbling ring, the letter written on the tilted plate with `Frame::TextOn`), decoy and turret, with their halos.
- `Mesh3D` (`Mesh3D` solids + `Scene3D`) — fake-3D drawing helpers (draw only): convex solids rotated and projected obliquely (ground plane = the game's, heights shift up the screen), back faces culled, painter's order, lit by the sun and by the lights passed to it. `Scene3D` draws the bosses (NanoVG), `MeshBatch` everything small. Hit boxes stay 2D, and what is hit must be where it is projected.
- `ShipUpgrades` — skill points earned per mission and the ship system levels, applied to the ship (`World::Upgrade`, upgrade screen in `Game`).
- `PointerInput` (+ `core/Gamepad`, XInput) — the pointer the game reads (logical cursor + two buttons) from the mouse OR the gamepad, whichever was touched last (auto-detected, hot-plug, no jump: the system cursor follows the virtual one); `Game` never reads the mouse directly. Gamepad: the left stick aims around the ship while flying (with a hysteresis aim assist sticking to the line to the closest enemy) and moves the cursor in menus, R2 = left button (shoot), A = right button (thrust) and B = hold the missiles/mines stocks (like the middle mouse button) while flying, A or R2 click in menus.
- `SplashScreen` — the title screen shown first (`Game::eStep::splash`): warp streaks, tumbling rings, technical circles, the title settling out of a chromatic glitch; drawing only. `Game` puts the menu on it ("start new game" + the tutorial checkbox, unchecked by default; mouse, up/down keys or pad), then the mission briefing (`stage11_prologue`) follows. The test options skip both.
- `UpdateChecker` — at startup, a background thread asks the GitHub API (`Win32::HttpsGet`, WinHTTP) for the latest release tag; if it is newer than `VERSION`, `Game` shows a clickable notice on the menu screens that opens the releases page (`Win32::OpenUrl`). Silent when offline or on any error; the link is a constant, only the version text comes from the network.
- `AttractorField` — static strange-attractor field over a uniform spatial grid (physics + visibility queries visit only nearby cells).
- `AudioDirector` — game events -> sounds: positional volume/pan, per-sound cooldown ticks (prevents same-sample spam), looped sounds via `Loop` handles.
- `Audio` — thin facade over miniaudio's `ma_engine` (the ONLY backend-aware file); slot+generation handles, stale handles no-op.
- Entities (`Rocket`, `Laser`, `Missile`, `Enemy`, `Mine`, `Goody`, `Particule`) — plain aggregates; ALL derived/physics state (bounding radius, burst anchors) is computed in `Update()`/`RefreshGeometry()`. They do not draw themselves: see `Hulls` and `Items` (only visual flicker counters are `mutable`).
- `View` — logical<->physical mapping (see below).
- `core/` — Win32 window/input, Timer (NT high-resolution), Maths/Vector, resource Packer.

## Rules & conventions

- **HDR**: scene colors may go beyond 1, which is what makes them bloom (`Color_d::Lit( k )` brightens without touching the alpha, `color * k` also scales it). Threats (slugs, mines, missiles) must stay the brightest and most saturated things on screen. Overlay colors (HUD, menus) stay in [ 0, 1 ].
- **Slow motion** (`Staging::Advance`, through `Game::Pace`: boss deaths, last kill of a mission): the ticks are spaced out, never altered; the renderer extrapolates with `Moment::subTick`.
- Match the existing style: `_parameter` prefix, `m_member`, `_PrivateMethod()`, braced init everywhere (`const auto x{ ... }`), 4 spaces, opening brace on the same line.
- **Logical coordinates**: the game is designed at a fixed logical HEIGHT of 900; logical width follows the monitor aspect ratio (no letterbox bars). All gameplay/HUD code speaks logical units; conversion happens only in `View` (input via `View::ToLogical`, output via viewport + `nvgBeginFrame` devicePixelRatio). Never use physical pixels inside `Game`/`World`/renderers.
- **Durations are ticks**: the simulation is frame-count based at `m_frameRate` (60); express times as `m_frameRate * seconds`.
- Cross-entity references use rocket `id`s (or index+generation handles), never raw pointers/references that outlive a tick.
- Entity vectors: mark dead during passes (`dead`/`alive` flags, guard iterations), compact once with `std::erase_if`.
- Looped sounds must be stopped explicitly when their owner dies (see `World::~World`); no destructor side effects in entities.
- The process is Per-Monitor-V2 DPI aware: every Win32 metric is physical pixels.
- Windows headers: define `NOMINMAX` before including `windows.h`/miniaudio to keep `std::min/max`.

## Testing / verification

- Test options (marked TEMPORARY in the code, shipped as they are): `--fps` shows the frame rate, the CPU share of the frame and the GPU milliseconds, `--quality=low|high` forces the quality (default: automatic), `--cheats` activates the `F9` and `F10` keys (`Game::Options::cheats`): `F9` skips banners / brings the objective or boss phase close (`World::DebugSkip`), `F10` toggles invincibility, and the command line options `--mines` (mines layout sandbox), `--maxed` (free play with every ship upgrade and the laser at their maximum, plus big stocks), `--stocks` (free play with big missile/mine stocks), `--upgrades` (the upgrade screen), `--singularity` (a singularity deployed again and again), `--foreman` and `--warden` (straight into the boss, invincible) parsed in `main.cpp` into `Game::Options`.
- To look at a drawing change in game, launch the exe from `.runtime/Release` with one of these plus `--screenshot=2,5` (TEMPORARY too): it saves `screenshot1.bmp`, `screenshot2.bmp`... read back from the GL frame buffer (no focus or desktop capture issue), then quits; convert to PNG to look at it. Don't grab the desktop: it shows whatever else is on it.
- No unit tests; verify by building both configs + launching briefly.
- The developer is usually AT the machine: launched windows steal focus — keep test runs short (a few seconds), and prefer asking them to play for gameplay-feel changes.
- Screenshot automation gotcha: the desktop is 2560x1440 @ 125%; PowerShell capture/click tooling is DPI-unaware (virtual 2048x1152 coords, captures may be physical crops) while the game is DPI-aware — account for the 1.25 factor before concluding anything is misaligned.
- Sound issues can't be heard from here: reason from code + ask the developer to listen.

## Git

- Commit ONLY when explicitly asked; never push. Message style: short, lowercase, descriptive (see history).
- Bump `version.h` (and the readme title) when a release is cut; `package.bat` extracts the version for the zip name.
- Keep `readme.md` (player-facing) in sync with gameplay/technical changes, and prune the `World.cpp` TODO list when items land.
- Pending work lives in two places: the gameplay TODO list at the top of `World.cpp` and `TODO.md` at the repo root (currently: missing dedicated sounds).
