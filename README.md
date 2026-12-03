# SFA-NX

Star Fox Adventures for Nintendo Switch homebrew: a native `.nro` port of
[Foxhollow](https://github.com/JackPriceBurns/foxhollow), the PC port built on the
[SFA decompilation](https://github.com/zcanann/SFA-Decomp).

SFA-NX does not include any Nintendo assets. You need your own legally obtained copy of Star Fox Adventures for
GameCube (GSAE01, GSAP01 or GSAJ01), dumped to an `.iso` file or compressed to an `.rvz` file with Dolphin.
We do not condone piracy and will not respond to requests for game image files!

Note: This is an AI assisted project.

## Getting started

1. You need a Switch running custom firmware (Atmosphère) and the Homebrew Menu.
2. Download `SFA-NX.nro` from the [latest release](https://github.com/digdat0/sfa-nx/releases/latest), and
   the shader pack `sfa-shaderdb.bin` from the [shaderdb release](https://github.com/digdat0/sfa-nx/releases/tag/shaderdb).
3. Copy both to `sdmc:/switch/SFA-NX/` on your SD card. The shader pack is optional: without it, SFA-NX offers
   to download it at the first start.
4. Copy your disc image into the same folder. Any file name works, but it must be an `.iso`, `.gcm`
   or `.rvz` (Dolphin's compressed format, about a third of the size). Convert `.ciso` with Dolphin
   first. If both an `.iso` and an `.rvz` are there, the `.iso` is used.
5. Start SFA-NX from the Homebrew Menu, opened by holding **R** while launching a game (title takeover).
   Applet mode (from the Album) does not have enough memory.

Save from the game's own menu.

### Shader pack

The shader pack, `sfa-shaderdb.bin`, holds about 1,300 precompiled shaders and the list of graphics states the
game uses, collected from test play on the Switch and the PC version, and from tours in Ryujinx. When the
game meets a shader that isn't in the pack, it compiles it on the spot, which can cause a short stutter the
first time you enter an area or see an effect. Each new shader is saved in the `cache/` folder, so it only
happens once.

- **First start:** a pack next to the `.nro` is moved into `cache/shaderdb/` and unpacked. Without one, SFA-NX
  offers to download it (**Download**, **Not now**, or **Don't ask again**).
- **Updates:** the pack has its own version and is updated separately from the `.nro`. **−** → **System** → **Updates** checks
  for both; a new pack is used from the next start.
- **Your own shaders stay yours.** The pack is added to the shaders your console compiled; an update replaces only
  the pack, never your own (`cache/deko/`, `cache/pipeline_cache_deko.db`).
- **−** → **System** → **Shader Pack** shows the installed version and turns the pack off, for example to test with only your
  own shaders. Deleting `cache/` costs only slower first loads.

You can help everyone get a smoother first play: after a long session or reaching new areas, share your cache.

1. Copy the `cache` folder from `sdmc:/switch/SFA-NX/` to your computer and zip it. Leave out any `.nro`
   files in it (`update.nro`, `previous.nro`): they are only update downloads.
2. Open a [new issue](https://github.com/digdat0/sfa-nx/issues/new) titled "Shader cache", say roughly how far
   into the game you are, and attach the zip.

New shaders from shared caches are merged into the next release. The cache holds no saves or personal data.

SFA-NX creates its own folders next to the `.nro` on the first start:

```
sdmc:/switch/SFA-NX/
├── SFA-NX.nro
├── Star Fox Adventures.iso   (your disc image, or Star Fox Adventures.rvz)
├── config/                   settings
├── sfa-shaderdb.bin          shader pack (moved into cache/shaderdb/ at the first start)
├── cache/                    shaders: shaderdb/ (the pack), deko/ (compiled on your console)
├── user/                     saves
├── logs/                     log files
└── mods/
    ├── hd/                   HD texture pack (optional, see below)
    └── krystal/              Play As Krystal (optional, see below)
```

## Options menu

Press **−** in game to open the options menu. It opens on a list of pages: press **A** to open one and **B**
to go back to the list. While a page is open, **L** / **R** step to the previous / next page. The left stick
works like the D-Pad.

**Gameplay**

| Option | What it does |
|---|---|
| **Fast Climbing** | Climbs walls and ladders 1.5 times faster. |
| **Jump Off Wall** | Press **A** while climbing a wall to let go and drop down. |
| **Fast Run (Hold L)** | Hold **L** to run and swim faster: 125 %, 150 % (default), 175 % or 200 % of the normal top speed, or Off. Not while strafing or in the air. |
| **Quick Turn (Tap L)** | Tap **L** to turn round on the spot; the camera swings behind Fox. Works standing or running on foot. With Fast Run also on, a press shorter than a fifth of a second is a tap, so the fast run starts after that delay. |
| **Rumble** | Controller vibration on or off. |
| **Rumble Blur** | Blurs the picture briefly whenever the game would rumble the controller (explosions, hits, quakes), stronger for longer rumbles. Works with **Rumble** on or off. |

**Controls**

| Option | What it does |
|---|---|
| **Invert Look** | Flips the vertical stick for the camera, aiming, the Arwing and the CloudRunner flights. |
| **D-Pad Spells (Press L Stick)** | Press the left stick to show your staff spells on the D-Pad where the minimap is. Press a direction to put that spell on **Y** (yellow = on **Y** now), then cast it with **Y** as usual. The minimap's own D-Pad icon shows with each spell's short name on its side, in the game's own HUD font: **Boost** up, **Freeze** right, **Quake** down, **Fire** left. Only the spells you have are listed; new ones appear as you get them. Once you have **Disguise** or **Portal**, **R** flips to a second page: **Portal** up, **Freeze** right, **Disguise** down, **Fire** left. Press the left stick a second time for **Tricky's commands** (while he is with you): **Find** up, **Call** right, **Flame** down, **Stay** left. A direction gives him that command at once, with his usual reply; commands he can't do right now are grey. Only the commands he has learned are listed. Press the left stick once more or **B** to close it and bring the minimap back. |
| **Free Aim** | Staff aiming: the stick moves the cursor and it stays where you leave it, instead of springing back to the centre. Fox turns only while you push toward the side. |
| **Aim Slowdown (Hold R)** | Staff aiming: hold **Z** (R by default) to move the cursor at about a third of the speed, for precise shots. |
| **Aim Sensitivity** | Staff aiming cursor speed, 10 % to 200 % in steps of 10. |
| **Left / Right Stick Sensitivity** | Response curve for each stick, 10 % to 200 % in steps of 10 (100 % unchanged). Full tilt always stays full tilt: below 100 % small and medium pushes do less, for finer walking, aiming and camera moves; above 100 % full speed comes sooner. The right stick's covers the C-Stick and the free camera. |

**Display**

| Option | What it does |
|---|---|
| **Show FPS** | Shows the frame rate at the top centre of the screen, as plain text. |
| **Docked Resolution** | Render size on a TV: 720p, 900p or 1080p. Applies at once. Handheld always renders at 720p. |

**HUD**

| Option | What it does |
|---|---|
| **Widescreen HUD** | **Corrected** (default) keeps the HUD, icons and menus at their original shape in 16:9; **Stretched** shows them stretched to the screen's width, as the original game does. |
| **HUD Edge Distance** | In 16:9 with the corrected HUD: **Default** keeps the original margins; **Reduced** and **Minimal** move the corner panels (hearts, buttons, minimap, counters, and the Arwing's shields, bombs and rings) closer to the screen's sides and its top or bottom. Applies at once. |
| **Minimap Opacity** | How solid the minimap is (box, map, compass, text and its D-Pad icon), and the D-Pad Spells panel shown in its place: 0 % to 100 % in steps of 10. 100 % is the stock look. |
| **Hide HUD** | Hides the always-on HUD: health, magic, counters, the A/B/Y buttons, Tricky's icon and the minimap. The crosshair, C-menu, dialogue, air meter and D-Pad Spells panel still show when needed. |
| **Crosshair Colour** | Draws the aiming crosshair in one solid colour (white, red, yellow, green, cyan, blue, pink or black). **Default** keeps the original. |
| **Freeze Blast Crosshair** | Keeps the crosshair on screen while Freeze Blast is the selected spell (the original shows it only for Fire Blaster). The beam follows the staff, so the crosshair marks about where it goes. |

**Free Camera**

| Option | What it does |
|---|---|
| **Free Camera** | **Press R Stick** (default): press the right stick to move the camera yourself: the right stick turns it round Fox and raises or lowers it. Press the right stick again or **B** to hand it back; it swings behind Fox. While it is on, the right stick does not open the item menu and **B** does nothing else. A press while the item menu is open, or while you are pushing the right stick, is left to the item menu. **Always**: the right stick always moves the camera and nothing turns it off. The D-Pad opens and steers the item menu instead, the left stick press steps through the **L Stick Cycle** and the right stick press puts the camera back to its stock view behind Fox (the free camera stays on). **Off**: the right stick only opens the item menu. Either way the free camera stops while the game takes the camera (talking, aiming, first person, vehicles, cut scenes) and, with **Always**, comes back afterwards. |
| **Invert Free Camera X / Y** | Flip the free camera's left / right or up / down. These are separate from **Invert Look**. |
| **L Stick Cycle** | Only with **Free Camera: Always**. Each left stick press changes what the D-Pad does, and that stays until the next press. **D-Pad: Map** shows for a moment above the minimap. The modes are: **Map** (the game's own minimap controls), **Spells** (the D-Pad Spells panel, then **Spells 2** for the second page), **Tricky** (his commands) and **Items** (the D-Pad opens and steers the item menu the way the right stick does with the other settings). Turn **Map**, **Spells** or **Tricky** off to leave them out. **Items** is always in the cycle. Modes with nothing to show yet (no spells, Tricky away) are skipped. With **Always**, the left stick press steps the cycle instead of opening D-Pad Spells, and **B** does not close the panel. |

**Mods**

| Option | What it does |
|---|---|
| **HD Textures** | Turns the HD texture pack on or off (see [HD textures](#hd-textures)). Applies at the next start. |
| Code mods | Each installed mod built into the NRO and its options, such as [Play As Krystal](#play-as-krystal). |

**System**

| Option | What it does |
|---|---|
| **Language** | The game's language (see [Languages](#languages)). Applies at the next start. |
| **Button Mapping** | Remaps the controls. **Reset To Defaults** restores the GameCube layout. |
| **Autosave** | Saves to your current slot whenever a new map starts loading (at most once a minute; not during cut scenes, conversations, the bike or the test of strength). The pause menu's **Save** then saves at once, without the Yes / No prompt. Stored in `switch_menu.ini`, not in the save file. |
| **Shader Pack** | Shows the installed shader pack's version; turns it off or on (see [Shader pack](#shader-pack)). Applies at the next start. |
| **Updates** | Checks GitHub for a newer release and shader pack (see [Updates](#updates)). |
| **Extra Logging** | Writes more detail to the log for bug reports (see [Reporting a problem](#reporting-a-problem)). |

The gameplay changes (Autosave, Fast Climbing, Jump Off Wall, the aim and crosshair options, Rumble Blur) are off
by default and apply at once. Fast Run, Quick Turn, Free Camera and D-Pad Spells are on by default: they use
Switch buttons the GameCube pad did not have (L and the stick presses), so they do nothing until you press them.
Each stays off while its button is bound to a game button under **Button Mapping**. Settings are saved at once. When a change needs a restart, a **Restart** row
appears at the bottom of the menu.

Default controls follow the GameCube layout: ZL / ZR are the L / R triggers and R is Z. You can change them
under **System** → **Button Mapping**.

## Languages

The PAL disc (GSAP01) contains English, French, German, Italian and Spanish. The game starts in English; to
change the language, open **−** → **System** → **Language**, pick one with **Left** / **Right**, then choose **Restart**. The
options menu switches to the new language after the restart too. The US (GSAE01) and Japanese (GSAJ01) discs only contain
their own language, so the option shows "PAL disc only" there.

## Reporting a problem

SFA-NX writes `logs/log.txt`, which holds the last 10 times you played. If the game crashes or misbehaves,
turn on **−** → **System** → **Extra Logging** (it adds more detail and costs a little speed), play until the problem
happens again, then zip the whole `sdmc:/switch/SFA-NX/logs` folder and attach it to your report. Turn Extra
Logging off again afterwards.

## Updates

Open **−** → **System** → **Updates** and press **A** to check GitHub for a newer release and a newer shader pack. If either
is available, press **A** to download it, then **A** again to restart into the new version. Your saves,
settings, mods and your own shaders are kept. The console needs an internet connection.

## HD textures

SFA-NX supports the community HD texture pack.

1. Download the pack from [GameBanana](https://gamebanana.com/mods/151176).
2. Open the `GSA` folder inside the download and copy everything in it (`Bosses`, `Cape Claw`, ...) into
   `sdmc:/switch/SFA-NX/mods/hd/`.
3. HD textures are on by default. You can turn them off with **−** → **Mods** → **HD Textures**; the change applies at
   the next start.

## Play As Krystal

[Play As Krystal](https://github.com/ThatBranModding/Foxhollow-Play-As-Krystal) by ThatBranModding (MIT)
lets you play the whole game as Krystal instead of Fox. The Switch has no way to load a mod's code from the SD
card, so the release `SFA-NX.nro` has the mod's code (version 1.0.0) built in, with its author's permission.
Tested on Switch hardware with the mod's 1.0.0 release. Its files (Krystal's model, textures and voice clips) are not part of SFA-NX: get them from the mod's own
release.

1. Download `play-as-krystal-all-platforms.zip` from the mod's
   [releases](https://github.com/ThatBranModding/Foxhollow-Play-As-Krystal/releases).
2. Copy the folder inside it (with `mod.json`, `assets/` and `overlay/`) to the SD card and name it `krystal`:
   `sdmc:/switch/SFA-NX/mods/krystal/`. The folder name matters: SFA-NX finds the mod by it. Without the folder
   the mod stays off and its rows are not shown on the **Mods** page.
3. Start SFA-NX, open **−**, then the **Mods** page.
   - **Play As Krystal** turns the mod on or off (it starts on once the folder is there). A change applies at
     the **next start**: choose the **Restart** row that appears. Switching between Krystal and Fox during play
     is not supported.
   - **Show Fox Backpack** (only while Krystal is on) applies at once.

Your choices are saved in `config.json` in the mod's folder; the mod's `mod.json` is never changed, so you can update
the mod's files by copying a new version over the folder. Other Foxhollow code mods work only when they are built
into the NRO; their folders are ignored otherwise.

Building your own NRO with a mod built in (see [Building](#building) for the tools): clone the mod's source and
pass its folder as a Git Bash path (`/e/...`, not `E:\...`), followed by `=<folder name>` for the SD card:

```sh
git clone https://github.com/ThatBranModding/Foxhollow-Play-As-Krystal /e/src/krystal
SFA_NX_STATIC_MODS="/e/src/krystal=krystal" ./switch/build.sh
```

The setting is remembered for later builds; build once with `SFA_NX_STATIC_MODS=""` to leave mods out.

## Building

See [switch/README.md](switch/README.md). It needs devkitPro (devkitA64, libnx, deko3d) on Windows.
[docs/SWITCH_PORT.md](docs/SWITCH_PORT.md) describes how the port works and how it was optimised for the Switch.

## AI-assisted development

SFA-NX was built with AI assistance (Claude Code): the Switch code, documentation and commit messages were
written with AI and tested on Switch hardware and in Ryujinx.

Foxhollow's author has asked that contributions to Foxhollow be written by humans, without AI-generated
commit messages, pull requests or code comments. We respect that. SFA-NX is an independent project: nothing
from it is submitted to Foxhollow, and please don't send it there or report SFA-NX problems to Foxhollow.

SFA-NX follows its own standards: code and changes are documented thoroughly so the port is easy to follow
and maintain.

## Credits

SFA-NX is built on the work of these projects and people:

- [Foxhollow](https://github.com/JackPriceBurns/foxhollow) by Jack Price-Burns: the native Star Fox Adventures
  port this is based on.
- [SFA-Decomp](https://github.com/zcanann/SFA-Decomp) by zcanann and contributors: the decompilation.
- [Aurora](https://github.com/encounter/aurora) by encounter: the GameCube/Wii platform layer.
- [Dawn](https://dawn.googlesource.com/dawn) and Tint (Google): WebGPU and shader translation.
- [SDL](https://github.com/libsdl-org/SDL): input, audio and windowing.
- [devkitPro](https://devkitpro.org/): devkitA64, libnx, deko3d and the portlibs (curl, zlib).
- [uam](https://github.com/devkitPro/uam) by fincs, with Mesa: the deko3d shader compiler.
- [Melee-NX](https://github.com/KawaiiBunga/Melee-NX) by KawaiiBunga, KartPadNX, and [centollOS/SwitchWaker](https://github.com/centollOS/SwitchWaker): the
  deko3d renderer and Switch platform layer (MIT and MPL-2.0, see [switch/deko/THIRD_PARTY.md](switch/deko/THIRD_PARTY.md)).
- [borealis](https://github.com/encounter/borealis), MusyX and
  [nlohmann/json](https://github.com/nlohmann/json).
- [SFA-Amethyst](https://github.com/RenaKunisaki/SFA-Amethyst) by RenaKunisaki: we tried to port the Amethyst
  Edition to SFA-NX but could not make it compatible. Some of the improvements in the options menu were inspired
  by it; no Amethyst code is used.
- The authors of the [Star Fox Adventures HD texture pack](https://gamebanana.com/mods/151176).
- [Zeedif](https://www.steamgriddb.com/profile/76561198108269802): the app icon, from
  [SteamGridDB](https://www.steamgriddb.com/grid/693481).

## License

SFA-NX carries Foxhollow's license: Foxhollow, the SFA decompilation and the SFA-NX changes are
[CC0 1.0](LICENSE), dedicated to the public domain.

Some files keep other licenses:
- **GPL-3.0-or-later:** parts of the Switch layer come from [Melee-NX](https://github.com/KawaiiBunga/Melee-NX)
  and keep its license ([LICENSE-GPL-3.0](LICENSE-GPL-3.0)). [switch/GPL-FILES.md](switch/GPL-FILES.md) lists
  them. Because the Switch build includes them, the released `SFA-NX.nro` as a whole is distributed under the
  GPL-3.0: if you share a modified build, share its source too.
- **MIT:** Aurora ([extern/aurora/LICENSE](extern/aurora/LICENSE)).
- **MIT and MPL-2.0:** the deko3d renderer code ([switch/deko/THIRD_PARTY.md](switch/deko/THIRD_PARTY.md)).

Star Fox Adventures is © Nintendo and Rare. This project is not affiliated with or endorsed by Nintendo.
