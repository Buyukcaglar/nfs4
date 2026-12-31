# NFS4 v1.0.5: 4:3 picture on PS3, force feedback fixes on Windows

v1.0.5 of the native port of **Need for Speed: High Stakes** (Road Challenge in Europe), with the Modern
Patch v0.1.0, for **Windows, PlayStation 3 and PS Vita**. It installs over any earlier version and keeps the game files and
saves.

**The downloads contain no game data. You need your own copy of the game** (a PC disc) and the free
Modern Patch v0.1.0 by VEG ([veg.by](https://veg.by)). Each release file comes with a guide to making the
game folder.

## New and fixed

- **4:3 picture** (PS3): Options > Graphics > Screen Size chooses 16:9 or 4:3. At 480 and 576 lines 4:3
  fills the screen; at 720p and 1080p it stands in the middle. Not tried on a real 4:3 TV yet.
- **Force feedback pulling to one side on rough ground** (Windows, [#7](https://github.com/Buyukcaglar/nfs4/issues/7)): the port kept sending the
  vibration again while it played, which some wheels' drivers turn into a steady pull. It is now sent only
  when it changes, in whole cycles.
- **The cockpit's steering wheel** (Windows, [#7](https://github.com/Buyukcaglar/nfs4/issues/7)): `wheel_animation` in `USER\port.txt` sets how far it
  turns: `lock` as far as your own wheel, or a number of degrees lock to lock.
- **Neutral with an H-shifter** (Windows, [#6](https://github.com/Buyukcaglar/nfs4/issues/6)): the lever left between gears for a second puts the car in
  neutral; a quicker shift goes straight to the next gear.
- **`wheel_rotation`** (Windows) also works for wheels that Windows lists as joysticks, such as the PXN V99.
- The wheel changes were tested with a simulated wheel, not with a real one.

## Files

| Platform | File | Guide |
|---|---|---|
| Windows (10 or later, 64-bit) | `NFS4-v1.0.5-Windows-x64.zip` | `README.txt` inside |
| PS3 (CFW or HEN) | `NFS4-v1.0.5-PS3-NFS400001-nodata.pkg` | `README-PS3.txt` |
| PS Vita (HENkaku/Ensō) | `NFS4-v1.0.5-PSVita-nodata.vpk` | `README-PSVita.txt` |

`SHA256SUMS.txt` has the checksums. Changes: [CHANGELOG.md](https://github.com/Buyukcaglar/nfs4/blob/main/CHANGELOG.md).

Need for Speed: High Stakes is © Electronic Arts. This project is unaffiliated with Electronic Arts.
