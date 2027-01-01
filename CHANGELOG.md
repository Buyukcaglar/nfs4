# Changelog

## 1.0.6: 2027-01-01

Windows only; the PS3 and PS Vita versions play as v1.0.5.

- **Force feedback still pulling to one side on rough ground with a PXN V99** ([#7](https://github.com/Buyukcaglar/nfs4/issues/7)): the port sent the
  game's square-shaped vibration as a triangle wave. PXN's wheels say they can play that, but their
  Linux driver only ever sends them sine waves. The port now sends sine waves only.
- **`wheel_effects = constant`** in `USER/port.txt`: if a wheel still pulls or feels wrong, the port
  works all forces out itself and sends them as one.
- **Gas and brake in the Controllers menu** ([#8](https://github.com/Buyukcaglar/nfs4/issues/8)): on wheels that Windows lists as joysticks, each pedal
  also moved the other one's axis, so assigning one took the other's place. They are separate now. The
  menu calls them "Axis Z" and "Axis z".
- **Pedals on a joystick's second axis**: such a wheel read full gas or full brake all the time.

## 1.0.5: 2026-12-31

- **Force feedback no longer pulls to one side on rough ground** ([#7](https://github.com/Buyukcaglar/nfs4/issues/7), Windows): on gravel, wood
  and cobblestone the vibration could turn into a steady pull with some wheels' drivers, because the port kept
  sending it again while it played. It is now sent only when it changes, and always plays whole cycles.
- **The cockpit's steering wheel** ([#7](https://github.com/Buyukcaglar/nfs4/issues/7), Windows): `wheel_animation` in
  `USER/port.txt` sets how far it turns: `lock` as far as your own wheel at the game's full lock, or a
  number of degrees lock to lock. The default, `game`, is the original's 84 degrees.
- **Neutral with an H-shifter** ([#6](https://github.com/Buyukcaglar/nfs4/issues/6), Windows): the lever left between gears for a second puts the
  car in neutral; a quicker shift goes straight to the next gear.
- **`wheel_rotation` for every wheel** (Windows): it had no effect on a wheel that Windows' game controller
  list does not know as one, such as the PXN V99.
- **4:3 picture** (PS3): Options > Graphics > Screen Size chooses 16:9 or 4:3 (`aspect` in
  `USER/port.txt`). At 480 and 576 lines 4:3 fills the screen; at 720p and 1080p it stands in the middle.

## 1.0.4: 2026-12-25

- **H-shifter** ([#6](https://github.com/Buyukcaglar/nfs4/issues/6), Windows): with Transmission on Manual
  the car follows the lever of an H-shifter, reverse included. Logitech's shifter on a G29 or G923
  (PlayStation version) is found by itself; for others `wheel_gears` in `USER/port.txt` lists the
  shifter's buttons.
- **Controllers screen** (Windows): it no longer hangs when opened with a shifter in gear or another
  button of a wheel or joystick held down, and a new control can be chosen meanwhile.

## 1.0.3: 2026-12-25

- **Official add-on cars** ([#5](https://github.com/Buyukcaglar/nfs4/issues/5)): `import_disc.py cars` puts
  them into the game folder from an archive or a folder, and the game lists them at its next start.
- **No more quitting as a race starts**: now and then the game ended there with "Timer problem-exiting!"
  in its log, on any platform ([#4](https://github.com/Buyukcaglar/nfs4/issues/4) shows it on Windows).

## 1.0.2: 2026-12-24

- **Start in full screen** ([#3](https://github.com/Buyukcaglar/nfs4/issues/3), Windows):
  `fullscreen = 1` in `USER/port.txt`, or `--fullscreen` on the command line (`--windowed` for a
  window). Alt+Enter switches between the two at any time, however the game was started.
- **Hide the results in the replay after a race** ([#1](https://github.com/Buyukcaglar/nfs4/issues/1)):
  triangle (Y on Windows controllers) hides and shows them on every platform, and H on the keyboard. The
  game had only a mouse button for it, the (-) at the panel's top right, which a controller cannot reach.
- An option the program does not know, such as one a launcher adds, no longer stops it with "The game
  folder does not hold Need for Speed: High Stakes".

## 1.0.1: 2026-12-22

- **Pause menu speed** ([NFS3 #25](https://github.com/Buyukcaglar/NFS3/issues/25), Windows): while the
  race's pause menu was open the game's clock could run slow, and after closing it the race ran too fast
  for a moment while the clock caught up. Both are gone.
- The PS3 and PS Vita programs are the same as in 1.0 apart from the version number.

## 1.0: 2026-12-21

- First version: Windows, PS3 and PS Vita.
- The race at 1920x1080 on PS3, 960x544 on PS Vita and the screen's own resolution on Windows, with a
  widened view and the HUD at its 4:3 shape.
- The game's graphics options at their highest; anti-aliasing, mipmaps and anisotropic filtering.
- DUALSHOCK 3 and PS Vita controls with analog gas and brake and rumble; any SDL controller, the
  keyboard and the mouse on Windows.
- Saves and settings in `USER`, port options in `USER/port.txt`; names typed with the system keyboard
  on the consoles.
- Game folders from every US High Stakes PC disc and the European Road Challenge disc.
- Steering wheels with force feedback on Windows and PS3; flight sticks and other joysticks with all
  their axes on Windows.
- 3D sound on Windows: the game's D3D/EAX audio mode, with the sounds it places in 3D played on every
  speaker (stereo, quad, 5.1, 7.1) and the reverb of where you drive, as with a 3D sound card.
- Split screen, LAN play between Windows, PS3 and PS Vita, replays.
- Windows: started from a folder inside the game folder, it finds the game by itself.
