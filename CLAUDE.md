# Field Surveyor (Satisfactory mod)

Field Surveyor (mod reference `FieldSurveyor`) adds a Survey Station: a radar cabinet that uses the
Space Elevator to sweep the whole planet for resource nodes. The world map is split into a 6x6 grid
of tiles that players chart for FICSIT Coupons. A Survey Tablet shows the charted map in the hand.
The MAM's Field Survey tree (opened by the Field Research milestone) adds nine research items:
sweeps for finds (Power Slugs, crash sites, Mercer Spheres, Somersloops; "collectibles" on the
screens, beside the "resources"), Extractor Telemetry
(the building on a claimed node, its clock, shards and output), longer blips, cheaper upkeep, and
Remote Sweep (sweeps from the tablet, through the nearest station that can).
The link with Field Architect (pinning real nodes to a Flowsheet's Source nodes) is gone from the
game and the UI. Its model stays in the core (`PinBoard`, `PinCommands`, `FlowsheetDescription`),
and the survey keeps the pins a save already holds, but nothing in the game makes or shows them.

The design reference is the "Field Surveyor Mod Plan" doc:
https://claude.ai/artifact/HioLUTvQab9pYQHNRBcp3M. Use its glossary terms in code and UI. C++ types
take the prefix `FS` (`AFSSurveyStation`, `UFSGameWorldModule`).

The same user develops **Field Architect** at the same time, in `../satisfactory-planner-table`,
with another Claude session. It is a working example of everything below (C++ game objects,
headless specs, packaging, art scripts): read it for patterns, but never edit it. Anything it
should change for this mod is that session's work: write it a spec instead.

## Layout

- The repo is the Unreal plugin: `FieldSurveyor.uplugin` at the root, linked into this mod's own
  copy of the SML starter project as `Mods/FieldSurveyor`.
- `Source/FieldSurveyorCore/` is the pure C++20 core, an Unreal module that the standalone CMake
  build (`CMakeLists.txt`) also compiles. `Domain/`: the grid and its tiles, charted tiles, nodes,
  sweeps and blip fading, what the map shows (`VisibilityOf`), the power items' spend order, the
  research done and what it changes (`Research`, `UpkeepPerTileMW`, `BlipSecondsFor`), what a
  building gets from a node now (`OutputNow`), and the pins (`PinBoard`). Finds are nodes of their
  own kinds (`IsFind`). `Application/`: the station's commands (`ChartTile`, `StartSweep`,
  `CheckRemoteSweep`) and the `Purse` port they are paid through (what the paying player carries). `Private/` holds only the module boilerplate.
- `Tests/` holds the core's Catch2 tests, mirroring `Source/` (e.g. `Tests/Domain/SweepTests.cpp`).
  Fakes are hand-written, in `Tests/Fakes/`.
- `Source/FieldSurveyor/` is the game module (from Alpakit's C++ template): game objects, game
  adapters and presentation, depending on FactoryGame, SML and FieldSurveyorCore.
  `Infrastructure/FSWorldReader` reads the world: nodes, wells and geysers, the finds (from the
  game's planet-wide `AFGScannableSubsystem` lists), the buildings on nodes, the Space Elevator,
  the map's bounds, and what the player can sweep for.
  `Survey/AFSSurveySubsystem` is the save's survey (charted tiles, pins, recent sweeps; the finds'
  taken bits and the buildings on nodes, for every player): spawned on the server, replicated to
  every client, changed only on the server. It reads the research bought from the game's
  schematic manager; specs set it with `UseResearch`. Clients ask through
  their `UFSSurveyRemote`, which `UFSGameInstanceModule` registers.
  `UFSGameWorldModule` is its root game world module (`bRootModule = true`), which SML finds and
  which holds the mod's subsystems.
  `GameObjects/`: the Survey Station and Survey Tablet, their items, recipes and unlocks
  (`FSContentRegistration`), and the research and its MAM tree (`FSResearch`, `FSResearchTree`,
  built as Field Architect's are; their icons are the game's until `Content/Art/Icons` has
  `IC_FS<Research>_256`). `Presentation/`: the Slate screens (the Survey Map, the station's
  screen, the tablet's). `Docs/FieldArchitectLink.md` tells Field Architect's session that the
  link is gone.
- `Scripts/Art/` draws and models the art (Pillow, Blender) and imports it headless into
  `Content/Art` (`/FieldSurveyor/Art`): `distrobox enter sfmod -- Scripts/build-art.sh [--previews]`.
  Renders and previews land in `Saved/Art`. The code falls back to stand-ins when an asset is missing.
- This mod's starter project: `~/dev/git/satisfactorymodding/SML-Surveyor`, a
  copy of Field Architect's (`.../SatisfactoryModLoader`) made by `Scripts/setup-starter-project.sh`.
  Keep its path short. The Win64 build runs MSVC under wine, which fails (LNK1104) on paths over
  260 characters. The starter project's OnlineIntegration libraries already come within 3 of that
  at Field Architect's path length. Moving the folder rebuilds everything, which takes several minutes.
  Never link this mod into Field Architect's starter project, nor Field Architect into this one.
  A plugin's binaries are written inside its own folder, so two projects building it overwrite
  each other's. And one mod's broken build would fail the other's editor build.

Content gets into the game from C++, not from a game feature:
- **The root module** holds the mod's subsystems and unlocks.
- **Class defaults:** setup that needs game assets runs from `FCoreDelegates::OnPostEngineInit`.

See Field Architect's `FAGameWorldModule.cpp`, `FieldArchitect.cpp` and `FAContentRegistration.cpp`.

## Toolchain (shared with Field Architect)

- **The `sfmod` container.** It's a distrobox (Fedora) holding clang, CMake, Ninja, wine,
  msitools, Python with Pillow, and Blender. Run every command through
  `distrobox enter sfmod -- ...`.
- **The editor.** Unreal Engine 5.6.1-CSS, in `~/UnrealEngineCSS/5.6.1-css-87`.
- **MSVC for Win64**, through msvc-wine in `~/msvc-wine-17.8`. It needs `UE_WINE_MSVC`, which sits
  in `~/.profile`, but login shells (distrobox) read `~/.bash_profile`. So export it yourself:
  `export UE_WINE_MSVC=$HOME/msvc-wine-17.8`. The packaging script does this.
- **Wwise.** The starter project's Wwise project and sound banks already exist (copied).
  wwise-cli needs the user's Audiokinetic login, in `WWISE_EMAIL` / `WWISE_PASSWORD` in
  `~/.bashrc`. Never print them. Downloads and licence prompts are the user's to run.

## Build, test, package

```sh
# The core: configure, build and run all tests, in seconds. Then one tag at a time:
distrobox enter sfmod -- cmake --workflow --preset dev
distrobox enter sfmod -- ./build/dev/FieldSurveyorCoreTests "[Sweep]"

P=$HOME/dev/git/satisfactorymodding/SML-Surveyor
export UE_WINE_MSVC=$HOME/msvc-wine-17.8

# Editor build (Linux): FactoryGame, SML and this plugin. About 3 minutes from scratch, seconds after.
distrobox enter sfmod -- ~/UnrealEngineCSS/5.6.1-css-87/Engine/Build/BatchFiles/Linux/Build.sh \
  FactoryEditor Linux Development -project="$P/FactoryGame.uproject" -waitmutex

# Automation Specs, headless (name specs "FieldSurveyor.Something")
distrobox enter sfmod -- ~/UnrealEngineCSS/5.6.1-css-87/Engine/Binaries/Linux/UnrealEditor-Cmd \
  "$P/FactoryGame.uproject" -ExecCmds="Automation RunTests FieldSurveyor; Quit" \
  -unattended -nullrhi -nosplash -nosound -stdout | grep "Test Completed"

# Package for Win64 (Alpakit's UAT command) and copy into the game's Mods folder
distrobox enter sfmod -- Scripts/package-win64.sh
```

`Scripts/run-specs.sh [Filter]` does the editor build and the spec run in one, and prints each
spec's result (full log in `Saved/spec-run.log`).

`Scripts/screenshots.sh [folder]` draws the station's and the tablet's screens offscreen into
`Saved/FSShots` (the `FSShots` test, `Private/Tests/FSScreenshots.cpp`; it needs the GPU, so build
first with `run-specs.sh`). Look at the pictures after any change to a screen: the specs never paint
Slate. The test fails a picture that is mostly white. The starter project's map slices and resource
icons are plain white stubs, so charted tiles show only their green tint there.

A spec run also logs many `LogClass: Error: ... is not initialized properly` lines and a few
`RelativePath` errors. They come from the starter project and the engine, not from us.

Field Architect's session builds with the same engine, and UnrealBuildTool runs one instance per
engine. So every build queues: `-waitmutex` on Build.sh, `-ubtargs="-WaitMutex"` in the packaging
script. Without it a build fails at once with `ConflictingInstance`.

`-stdout` prints only Display level and up. Our `Log` lines are in the project's
`Saved/Logs/FactoryGame.log`.

## The game

- **Install.** Steam under Proton, in `~/.local/share/Steam/steamapps/common/Satisfactory`:
  stable branch, SML 3.12.1.
- **Mods folder.** `FactoryGame/Mods` holds SML, Field Architect, and the user's mods from the
  Satisfactory Mod Manager.
- **Both of ours together.** They can be installed side by side and packaged at any time (separate
  folders). The game loads a new build only when it is restarted.
- **Testing.** The user plays and tests, one game at a time, with every installed mod loaded. We
  can't test in the game ourselves, so say what only specs have checked.
- **Crashes.** The log names the mod at fault:
  `~/.local/share/Steam/steamapps/compatdata/526870/pfx/drive_c/users/steamuser/AppData/Local/FactoryGame/Saved/Logs/FactoryGame.log`.

## The starter project is stubs

- **Code.** FactoryGame's headers are real, but its .cpp files are stubs: many instance getters
  return defaults, and the game's logic is missing.
  - Read class default objects directly where needed.
  - Open protected or private fields with lines like
    `Friend=(Class="AFGBuildable", FriendClass="FMyClass")` in `Config/AccessTransformers.ini`.
- **Art.** Its textures and master materials are stubs too. Judge looks in the game or in
  offline renders, not in the editor.
- **What the real game does.** The shipped game DLL exports its functions. This is how Field
  Architect found why the dismantle gun skipped its actors:

  ```sh
  G=~/.local/share/Steam/steamapps/common/Satisfactory/FactoryGame/Binaries/Win64/FactoryGameSteam-FactoryGame-Win64-Shipping.dll
  distrobox enter sfmod -- objdump -p "$G" > exports.txt   # exports and imports: names and RVAs
  # Disassemble one function: ImageBase 0x180000000 + its RVA
  distrobox enter sfmod -- objdump -d -M intel --no-show-raw-insn --start-address=0x1805ee490 --stop-address=0x1805ee640 "$G"
  ```

  To name the call targets, map them back through the export table, and the import thunks
  (`# 0x...` comments) through the import table. A short Python script does it. Take
  conclusions from this, not code.
- **The game's asset paths.** The starter project has only some of the game's assets (as
  stubs). `python3 -I Scripts/list-game-assets.py | grep Name` lists every asset in the shipped
  game's IoStore container, as `/Game/...` paths.
- **Abstract node classes.** `AFGResourceNode` and the well classes are abstract: specs place the
  game's Blueprints (`/Game/FactoryGame/Resource/BP_ResourceNode` and the others beside it).

## Rules for the core (Domain and Application)

- Test-first, with Catch2 v3 (Fedora's `catch-devel` in the container; CMake downloads it if missing).
- No Unreal headers, UObjects or Unreal containers: the code must build in the standalone CMake build.
- Each module builds as its own shared library with hidden symbols. Mark a class or free function
  that has code in a .cpp with `FS_CORE_API` (`Domain/CoreApi.h`). Header-only code needs nothing.
  Missing marks show up only in the Unreal link, never in CMake.
- No exceptions and no RTTI. Report failure through return values (`std::optional`, a result enum).
- Warnings are errors in CMake (`-Wall -Wextra -Wpedantic -Wconversion -Wshadow`).
- Namespaces `FieldSurveyor::Domain` and `FieldSurveyor::Application`. Types and methods in
  PascalCase, as in Unreal.
- Times are server seconds (`double`). World points are centimetres, with Y growing down the map,
  so north is -Y (`Domain/WorldPoint.h`).

## Unreal and Satisfactory lessons from Field Architect

**Compiling:**
- Exceptions and RTTI are off in plugins.
- Unity builds put several .cpp files in one translation unit. Names in anonymous namespaces must
  be unique across the module.
- A class or function that another module calls, with code in a .cpp, needs the module's API
  macro. Missing ones show up only at link time.
- Windows headers define `near` and `far` as empty macros, so never name anything that: the Win64
  build alone fails on it (`auto near = ...` becomes `auto = ...`).

**The cooked game:**
- Class default objects sit in the GC's disregard pool, whose references are never followed. An
  asset held only by a class default is freed at the first collection, and the editor never shows
  this. Load such assets and `AddToRoot` them (Field Architect's `FAArt::Load`).
- Materials may only be instances of the game's own materials that set textures and colours
  (Field Architect uses the paintable `MI_Barrier_01`). Never a new material and never a static
  switch: they need shaders that the Linux cook can't be trusted to compile.
- Equipment made only in C++ gets no hand pose or first-person model from the game. That needs an
  equipment Blueprint, which Field Architect hasn't solved yet.

**Input:**
- The game uses Enhanced Input. Add a mapping context with
  `AFGPlayerController::BindMappingContext(Context, Priority, Owner)` and remove it with
  `UnbindMappingContext`.
- For a modifier plus a key, use `UInputTriggerChordAction`. A chorded mapping doesn't consume the
  key: the mouse wheel still cycles equipment.
- Key names for prompts come from `UFGInputLibrary::GetInputActionNameAsText(PC, Name, true)`, for
  example with `PlayerActions_Use`, `PlayerActions_PrimaryFire` or `PlayerActions_SecondaryFire`.
  It returns nothing in the editor, so keep fallbacks.

**Collision and the build gun:**
- The game's trace channels (in the starter project's `Config/DefaultEngine.ini`) are
  GameTraceChannel1 Projectile, 2 Hologram, 3 Resource, 4 Clearance, 5 BuildGun,
  6 WeaponInstantHit, 13 Interact, 14 BlueprintProxy and 16 WireMesh.
- The dismantle gun takes any actor with `IFGDismantleInterface`, but it skips one whose
  `ShouldBlockDismantleSample` is true.
- The actor outlines itself in `StartIsLookedAtForDismantle`, with
  `ByCharacter->GetOutline()->ShowOutline(this, EOutlineColor::OC_DISMANTLE)`.

**Slate:**
- `FSlateDrawElement::MakeBox` fills with the tint passed to it (white by default) and ignores the
  brush's `TintColor`. Only widgets (SImage, SBorder, SButton) multiply the brush's tint in. A rounded
  box's outline takes `OutlineSettings.Color`. So draw a hollow rounded box with
  `FLinearColor::Transparent` as the tint. Our screen's glass once filled the whole screen white this way.

**Specs:**
- Make spec worlds with `UWorld::CreateWorld(EWorldType::Game, false)`, plus
  `InitializeActorsForPlay(FURL())` when actors must get save events.
- `Execute_` calls on the game's interfaces need `FEditorScriptExecutionGuard`.
- Pictures of Slate widgets need the GPU, so no `-nullrhi` for those runs.

**Assets made headless:**
- Use Unreal Python through
  `UnrealEditor-Cmd ... -ExecutePythonScript="script.py args" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nullrhi`.
  See `../satisfactory-planner-table/Scripts/build-art.sh`.
- The editor may crash while quitting after the script has saved, so have the script write a
  report file.

## Working with the user

- Commit each green step without asking, and push it to `origin` (GitHub) without asking.
- Licence prompts, logins and account linking are the user's to do.
