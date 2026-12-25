# NFS4 v1.0.4: H-shifters on Windows

v1.0.4 of the native port of **Need for Speed: High Stakes** (Road Challenge in Europe), with the Modern
Patch v0.1.0, for **Windows, PlayStation 3 and PS Vita**. It installs over any earlier version and keeps the game files and
saves.

**The downloads contain no game data. You need your own copy of the game** (a PC disc) and the free
Modern Patch v0.1.0 by VEG ([veg.by](https://veg.by)). Each release file comes with a guide to making the
game folder.

## New and fixed

- **H-shifters** (Windows, [#6](https://github.com/Buyukcaglar/nfs4/issues/6)): with Transmission on Manual
  the car follows the shifter's lever, reverse included. Logitech's shifter on a G29 or G923 (PlayStation
  version) is found by itself; for others, list the shifter's buttons as `wheel_gears` in `USER\port.txt`
  (see `README.txt`). Tested with a simulated wheel so far, not yet with a real shifter.
- **Controllers screen** (Windows): it no longer hangs when opened with a shifter in gear or another button of
  a wheel or joystick held down, and a new control can be chosen meanwhile.
- The PS3 and PS Vita programs play the same as in v1.0.3; only the version number is new.

## Files

| Platform | File | Guide |
|---|---|---|
| Windows (10 or later, 64-bit) | `NFS4-v1.0.4-Windows-x64.zip` | `README.txt` inside |
| PS3 (CFW or HEN) | `NFS4-v1.0.4-PS3-NFS400001-nodata.pkg` | `README-PS3.txt` |
| PS Vita (HENkaku/Ensō) | `NFS4-v1.0.4-PSVita-nodata.vpk` | `README-PSVita.txt` |

`SHA256SUMS.txt` has the checksums. Changes: [CHANGELOG.md](https://github.com/Buyukcaglar/nfs4/blob/main/CHANGELOG.md).

Need for Speed: High Stakes is © Electronic Arts. This project is unaffiliated with Electronic Arts.
