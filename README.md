# Need for Speed: High Stakes — native port for PlayStation 3, PS Vita and Windows

A native port of **Need for Speed: High Stakes** (1999; Road Challenge in Europe) with the community
**Modern Patch v0.1.0**, for **PlayStation 3**, **PS Vita** and **Windows**. The game program is
translated to C by this project's own static recompiler. It runs natively with its own renderer, sound
and controls. There is no emulator and no Windows compatibility layer.

**The downloads contain no game data. You need your own copy of the game** (a PC disc) and the free
Modern Patch v0.1.0 by VEG ([veg.by](https://veg.by)).

| PlayStation 3 | PS Vita |
|---|---|
| ![A race on the PS3](screenshots/nfs4-ps3.jpg) | ![A race on the PS Vita](screenshots/nfs4-psvita.png) |

## What it does

- **Native screen sizes and widescreen:**
  - The race runs at 1920x1080 on PS3, 960x544 on PS Vita and at the screen's own resolution on
    Windows (option `resolution`).
  - The view widens to the screen (Hor+) and the HUD keeps its 4:3 shape, with its panels at the
    screen's sides.
  - PS3 on a 4:3 TV: Options > Graphics > Screen Size, 16:9 or 4:3 (option `aspect`).
- **Graphics:** the game's graphics options start at their highest; anti-aliasing, mipmaps and
  anisotropic filtering are port options.
- **Controllers with analog steering and rumble:**
  - The DUALSHOCK 3 on PS3 and the built-in controls on PS Vita.
  - On Windows, any controller SDL knows, plus the keyboard and the mouse in the menus.
  - Steering wheels with force feedback on Windows, and Logitech wheels on USB on PS3; flight sticks
    and other joysticks with all their axes on Windows.
- **3D sound (Windows):** the game's D3D/EAX audio mode, as with a 3D sound card: the sounds it places
  in 3D come from their direction on every speaker Windows is set up for (stereo, quad, 5.1, 7.1),
  with the reverb of where you drive (tunnels, town, open road).
- **Multiplayer:** split screen, and LAN races between Windows, PS3 and PS Vita (the game's IPX
  network, carried over UDP).
- **Saves:** settings, records and saved games are kept apart from the game files (`USER`), with the
  port's own options in `USER/port.txt`.
- **Player names:** typed with the system keyboard on the consoles.
- **Releases:** works with the US High Stakes PC discs (first release, OEM and the 2000 and 2002
  re-releases) and the European Road Challenge disc.

| | Windows | PlayStation 3 | PS Vita |
|---|---|---|---|
| Resolution | the screen's own (any) | 1920x1080 | 960x544 |
| Needs | Windows 10 or later, OpenGL 2.1 | homebrew-enabled firmware (CFW or HEN) | HENkaku/Ensō |

## Install

Each release file comes with a short guide:

| Platform | File | Guide |
|---|---|---|
| Windows | `NFS4-v1.0.6-Windows-x64.zip` | `README.txt` inside |
| PS3 | `NFS4-v1.0.6-PS3-NFS400001-nodata.pkg` | `README-PS3.txt` |
| PS Vita | `NFS4-v1.0.6-PSVita-nodata.vpk` | `README-PSVita.txt` |

In short, every platform needs a **game folder**: the game with the Modern Patch v0.1.0 applied.

1. Make it with `import_disc.py`, which is in the Windows zip and in this repository's `tools/`. It
   needs Python 3 and 7-Zip, and takes the disc or a disc image (CloneCD, `.cue`/`.bin`, `.iso`, or a
   `.7z` holding one):
   ```
   python import_disc.py import "D:\images\nfs4.cue" --patch "C:\Downloads\nfs4_modern_patch.7z" --out "C:\NFS4"
   ```
   It writes the game folder to `C:\NFS4\<release name>\game`.
2. Point the port at the folder:
   - **Windows:** start `nfs4.exe "<game folder>"` once (or drag the folder onto it); it remembers the
     folder. Or unpack the zip's `NFS4` folder into the game folder: `NFS4\nfs4.exe` finds the game by
     itself.
   - **PS3:** copy `nfs4.exe`, `nfs4.ini`, `data` and `savedata` from the game folder to
     `/dev_hdd0/game/NFS400001/USRDIR/GAME/`.
   - **PS Vita:** copy the same four to `ux0:data/NFS4/GAME/`.

### Add-on cars

The official add-on cars (Aston Martin DB7, BMW M Coupe and M Roadster, Ferrari 360 Modena, Jaguar XJR-15,
Lister Storm and the cars of the Australian and Japanese releases) work too. They are not included. Put them into
the game folder with the same script:

```
python import_disc.py cars "D:\downloads\cars.7z" --game "C:\NFS4\<release name>\game"
```

- It takes a `.7z` or `.zip`, or a folder: laid out as the game's own (`Data`, `SaveData\Cars`), or car
  folders that each hold a `car.viv`. Of EA's old `.exe` installers it can open only those that are
  ordinary archives; it never runs them.
- The game's own files stay as they are, and a second run changes nothing.
- The cars are in the game's car list at the next start. On PS3 and PS Vita, copy `data` and `savedata` to
  the console again after that.

## Controls

| Action | PS3 (Windows controller) | PS Vita |
|---|---|---|
| Steer | left stick | left stick |
| Gas / brake | R2 / L2 (analog) | R / square |
| Handbrake | cross (A) | rear touch, right half |
| Shift up / down | triangle (Y) / square (X) | triangle / cross |
| Camera | circle (B) | circle |
| Horn / reset car | L1 / R1 | rear touch, left half / L |
| Spike strip / lights | D-pad down / up | D-pad down / up |
| Look behind | Select (Back) | Select |
| Pause | Start | Start |
| Replay after a race: hide / show the results | triangle (Y) | triangle |

The game's Controllers menu can change all of these. On Windows the game's own keyboard controls work
as well; in the replay after a race, H or a click on the (-) button hides the results. Alt+Enter switches between full screen and a window at any time; to start in full screen, set `fullscreen = 1` in
`USER/port.txt` (add the line if your file has none) or start the program with `--fullscreen`.

## Play through a launcher (Windows)

**[RecompLauncher](https://recomplauncher.com):** the release zip carries `recomplauncher.json`. The
launcher asks for your game folder (the one with `nfs4.exe`, `data` and `savedata`) and starts the port
with it.

## Build it yourself

[docs/BUILDING.md](docs/BUILDING.md) covers it: the recompiler, the Windows build and the PS3 and PS
Vita packages, with or without the game data inside.

## How it works

- **Recompiler:** `tools/lifter` reads the Modern Patch's `nfs4.exe` and writes C, one function per x86
  function (about 7,300).
- **Generated code:** the C keeps every guest memory access byte-order neutral, so the same code runs
  on the big-endian PS3.
- **Runtime:** `src/runtime` stands in for the 224 Windows functions the game calls (files, threads,
  timers, DirectInput, Winsock).
- **Native modules:** `src/thrash` and `src/sound` replace the game's renderer driver and sound DLL.
- **Platform layers:** `src/platform` holds the RSX (PS3), GXM (PS Vita) and OpenGL (Windows)
  renderers, plus each system's audio and input.
- **Hand-written routines:** a few hot game routines have native C versions in
  `src/runtime/native.c`, each checked against the translated code frame by frame.

## Credits and licence

- **Code:** this project's own code is under the [MIT licence](LICENSE).
- **The game:** Need for Speed: High Stakes is © Electronic Arts. Its data and program are not part of
  this project, and this project is unaffiliated with Electronic Arts.
- **Modern Patch:** the Modern Patch is by VEG.
- **Other components:** [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [NOTICE.md](NOTICE.md)
  list them and what was used from them.

By Onur BUYUKCAGLAR, with Anthropic Claude AI assistance.
