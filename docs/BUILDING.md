# Building

The repository holds the recompiler, the runtime and the build scripts. It holds nothing from the game.
Every build starts from your own copy of the game with the Modern Patch v0.1.0. Everything you make
lands in `_work/`, which git ignores. **Never share `_work/`:** it holds the game's data and the code
translated from its program.

The scripts are written for Windows. Run them from the repository's root with `python -I`.

## 1. What you need

- **Python 3.10 or later**, with `pip install capstone pefile`.
- **[7-Zip](https://www.7-zip.org)** in `C:\Program Files\7-Zip`, used by `tools/import_disc.py`.
- **For Windows builds:** [MSYS2](https://www.msys2.org) with its UCRT64 packages:
  ```
  pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
  pacman -S mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-libepoxy
  ```
- **For PS3 builds:**
  - a ps3dev toolchain with ppu-gcc;
  - the PSL1GHT source;
  - scetool with the keys it needs to sign a homebrew `EBOOT.BIN`.
  - optional: the ps3toolchain's `spu-gcc` in WSL (`/usr/local/ps3dev/spu/bin/spu-gcc`, or set
    `NFS4_SPU_GCC`) for the experimental SPU vertex jobs; without it the build leaves them out.

  Set `NFS4_PS3DEV` (the `ps3dev` folder), `NFS4_PSL1GHT_SRC` and `NFS4_SCETOOL` (`scetool.exe`); see
  `tools/ps3/ps3env.py`.
- **For PS Vita builds:** [VitaSDK](https://vitasdk.org). Set `NFS4_VITASDK` to it, or put it in
  `_work/toolchain/vitasdk`.

## 2. The game folder

Make the reference game folder, `_work/game`, from your disc or disc image and the Modern Patch archive:

```
python -I tools/import_disc.py import D:\images\nfs4.cue --patch C:\Downloads\nfs4_modern_patch.7z --name ref
```

Then copy `_work/editions/ref/game` to `_work/game`, and put the unpacked patch in `_work/patch`: the
recompiler reads the patch's own `nfs4.exe` there. The disc's `nfshs.exe` is copy-protected and is never
used.
`import_disc.py` also works without `--patch` once `_work/patch` exists.

A full PC installation with the patch applied also works as `_work/game`.

`import_disc.py` takes a `.7z` holding a BIN/CUE or ISO, a `.cue`, a `.bin`, an `.iso`, or a folder of
them. Each source gets its own folder in `_work/editions`. To set the text and speech language:

```
python -I tools/import_disc.py language _work/editions/<name>/game german
```

To add the official add-on cars from an archive or a folder (test: `tools/tests/test_add_cars.py`):

```
python -I tools/import_disc.py cars cars.7z --game _work/editions/<name>/game
```

## 3. Translate the game program

```
python -I tools/fetch_deps.py                          (once: mbedTLS into _work/ext)
python -I tools/lifter/lift.py _work/patch/nfs4.exe _work/gen
```

- **Input:** it must be the Modern Patch v0.1.0 `nfs4.exe`; the recompiler stops on any other version.
- **Output:** it writes about 7,300 C functions to `_work/gen`, in a minute or two.
- **No hand fixes:** nothing in `_work/gen` is edited by hand. The recompiler is changed instead.

## 4. Windows

```
set PATH=C:\msys64\ucrt64\bin;%PATH%
cmake -S . -B _work/build-pc -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe
cmake --build _work/build-pc
_work\build-pc\nfs4.exe _work\game
```

- **Console output:** this build keeps a console window and logs there.
- **Release build:** `-DNFS4_GUI=ON` builds without a console window and logs to `USER\nfs4.log`.
- **DLLs:** `nfs4.exe` needs `SDL2.dll`, `SDL3.dll`, `libiconv-2.dll`, `libepoxy-0.dll` and
  `libwinpthread-1.dll` from `C:\msys64\ucrt64\bin`, beside it or on `PATH`.

**Debug aids** (environment variables):

| Variable | What it does |
|---|---|
| `NFS4_SHOT=n,...` | saves frames as BMP |
| `NFS4_STALL_DUMP=s` | logs where the game threads sit |
| `NFS4_DET=1` | deterministic mode, used by `tools/det_check.py` |
| `NFS4_KEYS` | a scripted key sequence |
| `--trace-api` | logs every Windows call |

## 5. PS3

```
python -I tools/ps3/build_psl1ght.py                   (once)
python -I tools/ps3/build_cgcomp.py                    (once: the shader compiler)
python -I tools/ps3/build_ps3.py --package              (nfs4.elf, EBOOT.BIN and a PKG with _work/game inside)
python -I tools/ps3/build_ps3.py --package --data _work/editions/<name>/game
python -I tools/ps3/package.py --no-data                (a PKG without the game files)
```

- **Output:** the PKG lands in `_work/ps3`. Install it from the XMB's Package Manager.
- **Game files:** a PKG without them needs `nfs4.exe`, `nfs4.ini`, `data` and `savedata` in
  `/dev_hdd0/game/NFS400001/USRDIR/GAME/`.
- **Remote control:** `tools/ps3/console.py` drives a PS3 running webMAN for test runs: install, launch,
  log, screenshot.
- **SPU vertex jobs (experimental, off):** an empty file `USER/vjob` turns them on for one start. The
  driver's culling and vertex fix-ups then run on six SPUs (`src/thrash/vjob.h`,
  `src/platform/ps3/spu/`). The picture is the same; the frame rate measured no different.

## 6. PS Vita

```
python -I tools/vita/build_vita.py                      (eboot.bin and nfs4_update.vpk, no game files)
python -I tools/vita/build_vita.py --full               (also nfs4_full.vpk, with _work/game inside)
```

- **Game files:** the VPK without them needs the game files in `ux0:data/NFS4/GAME/`.
- **Shaders:**
  - Shaders are compiled on the Vita on the first start. This needs `ur0:data/libshacccg.suprx`.
  - The compiled shaders are cached in `ux0:data/NFS4/shaders`.
  - GXP files put in `_work/vita/shaders` are built into the eboot. A Vita running that build needs no
    shader compiler.

## 7. Release files

```
python -I tools/release.py --version 1.0.4
```

- **What it builds:** the windowed Windows program, the PS3 package and the Vita package.
- **What it writes:** `NFS4-v1.0.4-Windows-x64.zip`, `NFS4-v1.0.4-PS3-NFS400001-nodata.pkg`,
  `NFS4-v1.0.4-PSVita-nodata.vpk`, their READMEs and `SHA256SUMS.txt`, all in `_work/release/v1.0.4`.
- **Game data:** none of them holds any.

## 8. Checking a recompiler change

```
python -I tools/det_check.py --save base                (before the change)
python -I tools/det_check.py --ref base                 (after it)
```

- **How it checks:** the game runs a scripted race on a virtual clock and hashes its memory at every
  frame.
- **Pass:** a correct translation change leaves every hash unchanged.
