# SFA-NX

Star Fox Adventures as a native Nintendo Switch homebrew app. It's a port of
[Foxhollow](https://github.com/JackPriceBurns/foxhollow), the PC version built on the
[SFA decompilation](https://github.com/zcanann/SFA-Decomp).

**No game files are included.** You need your own copy of Star Fox Adventures for GameCube (GSAE01, GSAP01 or
GSAJ01), dumped to `.iso` or `.rvz`. We won't help anyone find game files.

This is an AI-assisted project (see [AI-assisted development](#ai-assisted-development)).

## Getting started

You need a Switch with custom firmware (Atmosphère) and the Homebrew Menu.

1. Download `SFA-NX.nro` from the [latest release](https://github.com/digdat0/sfa-nx/releases/latest).
2. Optional: download the shader pack `sfa-shaderdb.bin` from the
   [shaderdb release](https://github.com/digdat0/sfa-nx/releases/tag/shaderdb). If you skip it, the game offers
   to download it on first start.
3. Put both files in `sdmc:/switch/SFA-NX/`.
4. Put your disc image in the same folder. Any name works. It must be `.iso`, `.gcm` or `.rvz`
   (convert `.ciso` with Dolphin first).
5. Open the Homebrew Menu by **holding R while starting a game**, then start SFA-NX.
   The Album won't work: it doesn't have enough memory.

Save from the game's own pause menu.

Your SD card will end up looking like this:

```
sdmc:/switch/SFA-NX/
├── SFA-NX.nro
├── Star Fox Adventures.iso   your disc image (or .rvz)
├── config/                   settings
├── cache/                    shaders
├── user/                     saves
├── logs/                     log files
└── mods/
    ├── hd/                   HD textures (optional)
    └── krystal/              Play As Krystal (optional)
```

## Options menu

Press **−** in game. Pick a page with **A**, go back with **B**, and switch pages with **L** / **R**.

Settings save right away. If a change needs a restart, a **Restart** row shows up at the bottom.

The default buttons match the GameCube pad: ZL / ZR are L / R, and R is Z.
Change them in **System** → **Button Mapping**.

### Gameplay

| Option | What it does |
|---|---|
| **Fast Climbing** | Climb walls and ladders 1.5× faster. |
| **Jump Off Wall** | Press **A** while climbing to let go. |
| **Fast Run (Hold L)** | Hold **L** to run and swim faster (125–200 %). |
| **Quick Turn (Tap L)** | Tap **L** to turn around. The camera follows. |
| **Rumble** | Controller vibration on or off. |
| **Rumble Blur** | Blur the screen briefly when the game rumbles. |

### Controls

| Option | What it does |
|---|---|
| **Invert Look** | Flip up / down for aiming, the viewfinder, the Arwing, the CloudRunner flights and the Dragon Rock gun rides. |
| **D-Pad Spells (Press L Stick)** | Press the left stick to put your spells on the D-Pad. Press it again for Tricky's commands. [More below](#d-pad-spells). |
| **Free Aim** | Your aim stays where you leave it instead of snapping back to the centre. Works for the staff, the viewfinder and the Dragon Rock gun rides. |
| **Aim Slowdown (Hold R)** | Hold **R** while aiming to move slower for precise shots. |
| **Aim Sensitivity** | How fast aiming moves (10–200 %). |
| **Left / Right Stick Sensitivity** | Make small stick pushes softer or stronger (10–200 %). Full tilt is always full speed. |

On the Dragon Rock gun rides you can also **hold A to keep firing**.

### Display

| Option | What it does |
|---|---|
| **Show FPS** | Show the frame rate on screen. |
| **Docked Resolution** | 720p, 900p or 1080p on a TV. Handheld is always 720p. |

### HUD

| Option | What it does |
|---|---|
| **Widescreen HUD** | **Corrected** keeps the HUD its original shape on a 16:9 screen. **Stretched** is how the original game looks. |
| **HUD Edge Distance** | Move the HUD closer to the screen edges. |
| **Minimap Opacity** | Make the minimap see-through (0–100 %). |
| **Hide HUD** | Hide health, magic, buttons and the minimap. |
| **Crosshair Colour** | Draw the crosshair in one solid colour. |
| **Freeze Blast Crosshair** | Also show the crosshair for Freeze Blast. |

### Free Camera

| Option | What it does |
|---|---|
| **Free Camera** | **Press R Stick** (default): press the right stick, then use it to move the camera. Press it again or **B** to stop. **Always**: the right stick always moves the camera, and the D-Pad opens the item menu instead. **Off**: the right stick only opens the item menu. |
| **Invert Free Camera X / Y** | Flip the free camera's directions. |
| **L Stick Cycle** | With **Free Camera: Always**, each left stick press changes what the D-Pad does: map, spells, Tricky or items. |

The free camera pauses whenever the game takes over the camera (talking, aiming, cut scenes).

### Mods

| Option | What it does |
|---|---|
| **HD Textures** | Turn the [HD texture pack](#hd-textures) on or off. |
| **Play As Krystal** | Turn [Play As Krystal](#play-as-krystal) on or off, if installed. |

### System

| Option | What it does |
|---|---|
| **Language** | Change the game's language ([PAL disc only](#languages)). |
| **Button Mapping** | Remap the controls. |
| **Autosave** | Save automatically when a new area loads. |
| **Shader Pack** | Show the [shader pack](#shader-pack) version, or turn it off. |
| **Updates** | Check for a new version ([more](#updates)). |
| **Extra Logging** | More detail in the logs for [bug reports](#reporting-a-problem). |

Options that change the game are off by default. The ones that use extra Switch buttons (Fast Run, Quick
Turn, Free Camera, D-Pad Spells) are on, because they do nothing until you press those buttons.

### D-Pad Spells

Press the left stick to show your spells on the D-Pad, where the minimap usually is:

- **Up** Boost, **Right** Freeze, **Down** Quake, **Left** Fire
- Pick one and it goes on **Y**. Cast it with **Y** as usual.
- Once you have Disguise or Portal, **R** flips to a second page.
- Press the left stick again for Tricky's commands: **Up** Find, **Right** Call, **Down** Flame, **Left** Stay.
- Press it once more, or **B**, to close it.

Only spells and commands you've unlocked are shown.

## Shader pack

The shader pack makes the game run smoothly the first time you see each area or effect. Without it, the game
builds each shader the first time it's needed, which causes short stutters. Either way, anything new is saved
in `cache/`, so it only happens once.

- The pack updates separately from the app. **Updates** checks for both.
- Your own saved shaders are never replaced by an update.
- Deleting `cache/` is safe. It just makes first loads slower again.

**Help make it better:** after playing a while, zip the `cache` folder (leave out any `.nro` files in it)
and attach it to a [new issue](https://github.com/digdat0/sfa-nx/issues/new) titled "Shader cache".
Say roughly how far into the game you are. It contains no saves or personal data.

## Updates

**−** → **System** → **Updates**, then **A** to check. If something new is available, press **A** to download it
and **A** again to restart. Your saves, settings and mods are kept. You need an internet connection.

## Languages

The PAL disc (GSAP01) has English, French, German, Italian and Spanish. Change it in **System** → **Language**,
then choose **Restart**. The US and Japanese discs only have their own language.

## Reporting a problem

1. Turn on **−** → **System** → **Extra Logging**.
2. Play until the problem happens again.
3. Zip `sdmc:/switch/SFA-NX/logs` and attach it to a [new issue](https://github.com/digdat0/sfa-nx/issues/new).
4. Turn Extra Logging off again (it costs a little speed).

## HD textures

1. Download the community HD pack from [GameBanana](https://gamebanana.com/mods/151176).
2. Copy everything inside its `GSA` folder into `sdmc:/switch/SFA-NX/mods/hd/`.

They're on by default. Turn them off in **Mods** → **HD Textures** (applies after a restart).

## Play As Krystal

[Play As Krystal](https://github.com/ThatBranModding/Foxhollow-Play-As-Krystal) by ThatBranModding (MIT) lets
you play the whole game as Krystal. Its code (version 1.0.0) is built into `SFA-NX.nro` with the author's
permission. Krystal's model, textures and voice come from the mod's own download.

1. Download `play-as-krystal-all-platforms.zip` from the mod's
   [releases](https://github.com/ThatBranModding/Foxhollow-Play-As-Krystal/releases).
2. Copy the folder inside it to `sdmc:/switch/SFA-NX/mods/krystal/`. The folder must be named `krystal`.
3. In the **Mods** page, turn **Play As Krystal** on or off, then choose **Restart**.
   **Show Fox Backpack** changes right away.

Other Foxhollow code mods only work if they're built into the NRO.

## Building

See [switch/README.md](switch/README.md) (devkitPro on Windows). [docs/SWITCH_PORT.md](docs/SWITCH_PORT.md)
explains how the port works.

To build with a code mod included, pass its source folder (Git Bash path) and its folder name on the SD card:

```sh
git clone https://github.com/ThatBranModding/Foxhollow-Play-As-Krystal /e/src/krystal
SFA_NX_STATIC_MODS="/e/src/krystal=krystal" ./switch/build.sh
```

The setting is remembered. Build once with `SFA_NX_STATIC_MODS=""` to leave mods out again.

## AI-assisted development

SFA-NX was built with AI help (Claude Code). The Switch code, docs and commit messages were written with AI and
tested on Switch hardware and in Ryujinx.

Foxhollow's author has asked that contributions to Foxhollow be written by people, not AI. We respect that:
SFA-NX is a separate project and nothing from it is sent to Foxhollow. Please don't report SFA-NX problems
to Foxhollow.

## Credits

- [Foxhollow](https://github.com/JackPriceBurns/foxhollow) by Jack Price-Burns: the port this is based on.
- [SFA-Decomp](https://github.com/zcanann/SFA-Decomp) by zcanann and contributors: the decompilation.
- [Aurora](https://github.com/encounter/aurora) by encounter: the GameCube/Wii platform layer.
- [Dawn](https://dawn.googlesource.com/dawn) and Tint (Google): WebGPU and shader translation.
- [SDL](https://github.com/libsdl-org/SDL): input, audio and windowing.
- [devkitPro](https://devkitpro.org/): devkitA64, libnx, deko3d and the portlibs (curl, zlib).
- [uam](https://github.com/devkitPro/uam) by fincs, with Mesa: the deko3d shader compiler.
- [Melee-NX](https://github.com/KawaiiBunga/Melee-NX) by KawaiiBunga, KartPadNX, and
  [centollOS/SwitchWaker](https://github.com/centollOS/SwitchWaker): the deko3d renderer and Switch platform
  layer (MIT and MPL-2.0, see [switch/deko/THIRD_PARTY.md](switch/deko/THIRD_PARTY.md)).
- [borealis](https://github.com/encounter/borealis), MusyX and [nlohmann/json](https://github.com/nlohmann/json).
- [SFA-Amethyst](https://github.com/RenaKunisaki/SFA-Amethyst) by RenaKunisaki: inspired some of the menu
  options. No Amethyst code is used.
- The authors of the [Star Fox Adventures HD texture pack](https://gamebanana.com/mods/151176).
- [Zeedif](https://www.steamgriddb.com/profile/76561198108269802): the app icon, from
  [SteamGridDB](https://www.steamgriddb.com/grid/693481).

## License

Foxhollow, the SFA decompilation and the SFA-NX changes are [CC0 1.0](LICENSE) (public domain).

Some files keep other licenses:
- **GPL-3.0-or-later:** parts of the Switch layer from [Melee-NX](https://github.com/KawaiiBunga/Melee-NX)
  ([LICENSE-GPL-3.0](LICENSE-GPL-3.0), listed in [switch/GPL-FILES.md](switch/GPL-FILES.md)). Because the
  Switch build includes them, the released `SFA-NX.nro` as a whole is GPL-3.0: if you share a modified build,
  share its source too.
- **MIT:** Aurora ([extern/aurora/LICENSE](extern/aurora/LICENSE)).
- **MIT and MPL-2.0:** the deko3d renderer code ([switch/deko/THIRD_PARTY.md](switch/deko/THIRD_PARTY.md)).

Star Fox Adventures is © Nintendo and Rare. This project is not affiliated with or endorsed by Nintendo.
