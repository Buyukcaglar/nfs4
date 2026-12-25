# NFS4 v1.0.3: race start fix, add-on cars

v1.0.3 of the native port of **Need for Speed: High Stakes** (Road Challenge in Europe), with the Modern
Patch v0.1.0, for **Windows, PlayStation 3 and PS Vita**. It installs over any earlier version and keeps the game files and
saves.

**The downloads contain no game data. You need your own copy of the game** (a PC disc) and the free
Modern Patch v0.1.0 by VEG ([veg.by](https://veg.by)). Each release file comes with a guide to making the
game folder.

## New and fixed

- **No more quitting as a race starts** (all platforms): now and then the game ended there, with "Timer
  problem-exiting!" in its log ([#4](https://github.com/Buyukcaglar/nfs4/issues/4)). It now waits for its race
  clock when that comes a little late.
- **Official add-on cars** ([#5](https://github.com/Buyukcaglar/nfs4/issues/5)): `import_disc.py cars` puts cars
  you have into the game folder, from an archive or a folder of unpacked car files, and the game lists them at
  its next start:
  `python import_disc.py cars "<archive or folder>" --game "<game folder>"`. The README's "Add-on cars" section
  has the details. The cars are not in the downloads. EA's original `.exe` installers have not been tested.

## Files

| Platform | File | Guide |
|---|---|---|
| Windows (10 or later, 64-bit) | `NFS4-v1.0.3-Windows-x64.zip` | `README.txt` inside |
| PS3 (CFW or HEN) | `NFS4-v1.0.3-PS3-NFS400001-nodata.pkg` | `README-PS3.txt` |
| PS Vita (HENkaku/Ensō) | `NFS4-v1.0.3-PSVita-nodata.vpk` | `README-PSVita.txt` |

`SHA256SUMS.txt` has the checksums. Changes: [CHANGELOG.md](https://github.com/Buyukcaglar/nfs4/blob/main/CHANGELOG.md).

Need for Speed: High Stakes is © Electronic Arts. This project is unaffiliated with Electronic Arts.
