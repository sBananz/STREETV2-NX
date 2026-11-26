<h1 align="center">STREETV2-NX</h1>

<p align="center">
  <b>NBA Street Vol. 2 running natively on the Nintendo Switch.</b><br>
  Matches at the game's full 50 FPS, widescreen, Switch controls and button prompts.
</p>

<p align="center">
  <img alt="Status: playable" src="https://img.shields.io/badge/status-playable-brightgreen">
  <img alt="Platform: Nintendo Switch homebrew" src="https://img.shields.io/badge/platform-Nintendo%20Switch%20(homebrew)-e60012">
  <img alt="Matches: 50 fps" src="https://img.shields.io/badge/matches-50%20fps%20(PAL)-brightgreen">
  <a href="LICENSE"><img alt="License: GPL-3.0-only" src="https://img.shields.io/badge/license-GPL--3.0--only-green"></a>
</p>

> [!IMPORTANT]
> **You need your own copy of NBA Street Vol. 2 for the original Xbox (PAL / European version).** No game files are
> included and no ready-made game is shared. The NBASV2NX Builder makes the game from your copy, so what you build is
> yours alone: keep it to yourself.

## How to get it

**You need:**
- Your own **NBA Street Vol. 2 for the original Xbox, PAL version**: a disc image (`.iso`) or the game's files
- A **Windows 10/11 PC** with about 15 GB free
- A **Switch with custom firmware** and the Homebrew Menu, with about 7.5 GB free on the SD card

**Then:**
1. Download **Source code (zip)** from the [latest release](https://github.com/sBananz/STREETV2-NX/releases/latest) and
   extract it to a short folder like `C:\STREETV2-NX`.
2. Double-click **`NBASV2NX Builder.bat`**.
3. Press the four buttons in order:
   **Install / check** → **Disc image...** (pick your `.iso`) → **Build NBASV2NX.nro** → **Copy to SD card**

The first time takes a while: installing the tools (one restart) and a 20–40 minute build. After that, it's done.

📖 Stuck? The **[step-by-step guide](docs/windows-guide.md)** explains every click.

## Playing

On the Switch, **hold R while starting any game** to open the Homebrew Menu, then pick **NBA Street Vol. 2 (NBASV2NX)**.
(Starting it from the Album doesn't give it enough memory.)

The first start takes a few extra minutes while it sets up its emulated Xbox hard disk (about 5.2 GB) on the SD card.

> [!WARNING]
> Your saves are in `switch/nbasv2nx/game/UDATA/45410027/` on the SD card. Don't delete that folder.
> To update to a new version, just replace `NBASV2NX.nro`.

## What's in it

- 🏀 **Matches at 50 FPS**, the speed the PAL game was made for.
- 📺 **Widescreen**: the camera is widened, so players and the court keep their shape and you see more of the court.
- 🎮 **Switch controls**: Switch button prompts everywhere, a Pro Controller on the Controller Layout screen, all four
  shoulder buttons as turbo, and a stick range that matches the Xbox pad's (no accidental jukes on diagonals).
- 💬 "Nintendo Switch" instead of "Xbox" in the save messages.
- 💾 **Saves, music and commentary** all work.

## Controls

| In a match | Offense | Defense |
|---|---|---|
| **A** | Shoot | |
| **B** | Pass | Change players |
| **Y** | Trick move | Steal |
| **X** | Trick move | Block / rebound |
| **L R ZL ZR** | Turbo (any two together: Gamebreaker) | Turbo |
| **Left stick** | Move (click: turbo) | Move (click: turbo) |
| **Right stick click** | Strategy | Strategy |
| **+** | Pause | Pause |

Menus use **A** to confirm and **B** to go back. Joy-Cons and the Pro Controller both work.

## Settings

All the settings are in **`NBA Street Vol. 2 env.txt`** in `switch/nbasv2nx/` on the SD card, each one explained. Open
it with Notepad. Popular ones:

| Setting | What it does |
|---|---|
| `RECOMP_WIDESCREEN=0` | The original 4:3 picture. |
| `RECOMP_FPS_OVERLAY=1` | Shows the frame rate in the corner. |
| `NBASV2NX_SHOULDER_TURBO=0` | Xbox-style shoulders: L / R are the Black / White buttons, ZL / ZR turbo. |
| `NBASV2NX_PS2_CONTROLS=1` | Buttons by their Nintendo label instead of their position (A = pass, B = shoot). |

To turn a setting on, remove the `#` in front of it.

The game runs the Switch at CPU 1785 / GPU 768 / memory 1600 MHz while it plays (the overclock matches were tested at),
even with sys-clk installed. Section 3 of the settings file explains how to change that.

## If something goes wrong

| Problem | Try |
|---|---|
| The builder stops | It shows what went wrong; the full messages are in `build\windows\` in the STREETV2-NX folder. See the [guide](docs/windows-guide.md#if-something-goes-wrong). |
| "Not enough memory" on the Switch | Start it by holding R over a game, not from the Album. |
| Black screen or broken picture | `RECOMP_VK_PRESENT=0` in the settings file |
| Geometry looks wrong | `RECOMP_VSH_INDEXED=0` |
| Crackling music or commentary | `RECOMP_APU_STREAM_CUSHION_MS=120` |

More switches are in section 5 (Troubleshooting) of the settings file.

**Reporting a bug:** set `RECOMP_LOG_LEVEL=info` in the settings file, make it happen again, and
[open an issue](https://github.com/sBananz/STREETV2-NX/issues) with what you did, what happened, and `NBASV2NX.log`
from the SD card.

**Known issues:**
- The PAL game runs at 50 FPS on the Switch's 60 Hz screen, so every fifth frame is shown twice: a slight judder in
  fast motion.
- `RECOMP_TEX_DXT_NATIVE=1` (sending compressed textures to the GPU as they are) turns every player's eyes red. It is
  off by default.
- Not tested much yet: multiplayer with several controllers, and long Be a Legend runs.

## Linux, macOS, or building by hand

See **[docs/building.md](docs/building.md)**. It also explains how the port works.

## Credits and acknowledgments

STREETV2-NX stands on the work of these projects and people:

| Who | What |
|---|---|
| [**sp00nznet**](https://github.com/sp00nznet) | [**xboxrecomp**](https://github.com/sp00nznet/xboxrecomp), the static recompiler and Xbox runtime this whole port is built on (MIT). Also [flatout2-sw](https://github.com/sp00nznet/flatout2-sw), whose Switch clock code the clock handling follows (MIT). |
| [**sBananz**](https://github.com/sBananz) | [**SSX3NX**](https://github.com/sBananz/SSX3NX), the SSX 3 Switch port this port is built from: the Switch runtime, the Vulkan renderer, the builder. |
| [**DevCrashDay**](https://github.com/DevCrashDay) | [**OpenTrickyNX**](https://github.com/DevCrashDay/OpenTrickyNX), the SSX Tricky Switch port. Its Switch platform layer (libnx entry, settings file, clocks, audio, input, Mesa NVK renderer work, Switch save fixes), build scripts and Windows builder were adapted for SSX3NX and this port (GPL-3.0-only). |
| [**Koen Hendriks**](https://github.com/koenhendriks) | [**SSX3-recomp**](https://github.com/koenhendriks/SSX3-recomp), the SSX 3 PC recompilation SSX3NX starts from: its renderer and runtime changes are in this port too (GPL-2.0-or-later). |
| [**xemu**](https://xemu.app) | The Xbox GPU and audio emulation that parts of the renderer and audio are adapted from (LGPL-2.1-or-later), and the accuracy reference. |
| [**devkitPro**](https://devkitpro.org/) | devkitA64, libnx and the Switch portlibs. |
| [**Mesa**](https://mesa3d.org/) | The NVK Vulkan driver, and its Switch build. |
| [Capstone](https://www.capstone-engine.org/) | Disassembly. |
| **EA Canada** | For making *NBA Street Vol. 2*. |

🤖 This port was made with AI assistance from **Claude** (Anthropic).

## Legal

- STREETV2-NX is an unofficial fan project. It is not affiliated with or endorsed by Electronic Arts, the NBA, Microsoft
  or Nintendo. *NBA Street* is a trademark of Electronic Arts, the NBA and team names and logos are trademarks of NBA
  Properties, Xbox is a trademark of Microsoft, and Nintendo Switch is a trademark of Nintendo.
- **No disc image, game data, game code, music or video is distributed.** You need your own copy of the game, and the
  `.nro` you build from it is for your own use.
- Licences: this project is distributed under the **GNU General Public License v3.0 only** (`GPL-3.0-only`, see
  [LICENSE](LICENSE)), because it includes code from OpenTrickyNX and SSX3NX under that licence. Code from SSX3-recomp
  was released under GPL-2.0-or-later and is used here under GPL-3.0. The xboxrecomp changes in `patches/` follow
  xboxrecomp's own licences (MIT, and LGPL-2.1-or-later for the parts adapted from xemu).
