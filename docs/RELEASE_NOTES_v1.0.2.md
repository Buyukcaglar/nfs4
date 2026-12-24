# NFS4 v1.0.2: full screen start, results hidden in replays

v1.0.2 of the native port of **Need for Speed: High Stakes** (Road Challenge in Europe), with the Modern
Patch v0.1.0, for **Windows, PlayStation 3 and PS Vita**. It installs over v1.0 or v1.0.1 and keeps the game files and
saves.

**The downloads contain no game data. You need your own copy of the game** (a PC disc) and the free
Modern Patch v0.1.0 by VEG ([veg.by](https://veg.by)). Each release file comes with a guide to making the
game folder.

## New and fixed

- **Start in full screen** ([#3](https://github.com/Buyukcaglar/nfs4/issues/3), Windows): set
  `fullscreen = 1` in `USER/port.txt`, or start with `--fullscreen` (`--windowed` for a window). Alt+Enter
  switches between the two at any time.
- **Hide the results in the replay after a race** ([#1](https://github.com/Buyukcaglar/nfs4/issues/1), all
  platforms): press triangle (Y on Xbox-style controllers) to hide the list and again to bring it back; on
  Windows the H key does the same.
- **Unknown start options** (Windows), such as one a launcher adds, no longer stop the game with "The game
  folder does not hold Need for Speed: High Stakes".

## Files

| Platform | File | Guide |
|---|---|---|
| Windows (10 or later, 64-bit) | `NFS4-v1.0.2-Windows-x64.zip` | `README.txt` inside |
| PS3 (CFW or HEN) | `NFS4-v1.0.2-PS3-NFS400001-nodata.pkg` | `README-PS3.txt` |
| PS Vita (HENkaku/Ensō) | `NFS4-v1.0.2-PSVita-nodata.vpk` | `README-PSVita.txt` |

`SHA256SUMS.txt` has the checksums. Changes: [CHANGELOG.md](https://github.com/Buyukcaglar/nfs4/blob/main/CHANGELOG.md).

Need for Speed: High Stakes is © Electronic Arts. This project is unaffiliated with Electronic Arts.
