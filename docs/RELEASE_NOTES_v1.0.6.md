# NFS4 v1.0.6: wheel fixes on Windows

v1.0.6 of the native port of **Need for Speed: High Stakes** (Road Challenge in Europe), with the Modern Patch v0.1.0.
This version changes the **Windows** program only. The PS3 and PS Vita packages play as v1.0.5; there is no
need to update them.

**The downloads contain no game data. You need your own copy of the game** (a PC disc) and the patch.
Each release file comes with a guide to making the game folder.

## Fixed

- **Force feedback still pulling to one side on rough ground with a PXN V99** ([#7](https://github.com/Buyukcaglar/nfs4/issues/7)): the port sent the
  game's square-shaped vibration as a triangle wave. PXN's wheels say they can play that, but their
  Linux driver only ever sends them sine waves. The port now sends sine waves only.
- **`wheel_effects = constant`** in `USER\port.txt`: if a wheel still pulls or feels wrong, the port
  works all forces out itself and sends them as one.
- **Gas and brake in the Controllers menu** ([#8](https://github.com/Buyukcaglar/nfs4/issues/8)): on wheels that Windows lists as joysticks, each pedal
  also moved the other one's axis, so assigning one took the other's place. They are separate now. The
  menu calls them "Axis Z" and "Axis z".
- **Pedals on a joystick's second axis**: such a wheel read full gas or full brake all the time.

## Good to know

- **Updating**: your settings and saves are in the `USER` folder beside `nfs4.exe`. Unzip a new version over
  the old folder, or copy `USER` into the new one; a folder without it starts with a new `port.txt`.
- These changes were tested with a simulated wheel, not with a real one.

## Files

| Platform | File | Guide |
|---|---|---|
| Windows (10 or later, 64-bit) | `NFS4-v1.0.6-Windows-x64.zip` | `README.txt` inside |
| PS3 (CFW or HEN) | `NFS4-v1.0.6-PS3-NFS400001-nodata.pkg` | `README-PS3.txt` |
| PS Vita (HENkaku/Ensō) | `NFS4-v1.0.6-PSVita-nodata.vpk` | `README-PSVita.txt` |

`SHA256SUMS.txt` has the checksums.
