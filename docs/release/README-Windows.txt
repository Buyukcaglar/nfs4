Need for Speed: High Stakes - native Windows port, v1.0.6
https://github.com/Buyukcaglar/nfs4

This program is made from a translation of the game's own program. It contains none of the game's
data: you need your own copy of Need for Speed: High Stakes (or Road Challenge) on a PC disc and the
free Modern Patch v0.1.0 by VEG (https://veg.by).

1. MAKE A GAME FOLDER (once)

   The game folder is the game with the Modern Patch v0.1.0 applied: nfs4.exe, nfs4.ini, data and
   savedata. Make it from the disc or a disc image (CloneCD, .cue/.bin, .iso, or a .7z holding one),
   with Python 3 and 7-Zip installed:
       python import_disc.py import "D:\images\nfs4.cue" --patch "C:\Downloads\nfs4_modern_patch.7z" --out "C:\NFS4"
   The game folder is then C:\NFS4\<release name>\game.

   The program checks that the folder's nfs4.exe is the Modern Patch's and says so if it is not.

   Official add-on cars (not included) go into the game folder with the same script, from a .7z, a .zip
   or a folder; the game lists them at its next start:
       python import_disc.py cars "D:\downloads\cars.7z" --game "C:\NFS4\<release name>\game"

2. START THE GAME

   The first time, drag the game folder onto nfs4.exe, or start it with the folder as its argument.
   The folder is remembered (USER\gamefolder.txt): after that, double-click nfs4.exe.
   Or unpack this NFS4 folder into the game folder (so that it holds NFS4\nfs4.exe beside the game's
   own nfs4.exe, data and savedata) and double-click NFS4\nfs4.exe: it finds the game by itself.

   Alt+Enter switches between full screen and a window at any time. To start in full screen, set fullscreen = 1 in USER\port.txt (add
   the line if your file has none) or start nfs4.exe with --fullscreen. The window can be resized. The race is drawn at the screen's own
   resolution; USER\port.txt can set another (resolution). A click on the icon in the title bar (or a
   right click on the title bar) opens the menu with Full screen and About. The window follows
   Windows' dark or light mode.

3. CONTROLS

   In the replay after a race, triangle (Y), the H key or a click on the (-) button hides or shows the
   results.

   The game's own keyboard controls, the mouse in the menus, and the first game controller found. The
   game's Controllers menu changes them.

   Steering wheels with their pedals and buttons work with their own drivers, and the game's force
   feedback turns the wheel. As in the original, the wheel's whole turn is the game's full lock (set
   it in the wheel's driver); USER\port.txt has wheel_rotation, wheel_lock, wheel_force and
   wheel_invert. Other joysticks (flight sticks, HOTAS) work the same way, and the Controllers menu
   can choose any of their first six axes (it calls Z and its rotation "Axis Z" and "Axis z").
   If the forces pull to one side or feel wrong, try wheel_effects = constant in USER\port.txt.
   The cockpit's steering wheel turns 84 degrees, as in the original: wheel_animation = lock in
   USER\port.txt turns it as far as yours, and wheel_animation = 900 (for example) that many degrees
   lock to lock.

   H-shifters: set Transmission to Manual for the car (Player Car), and the car follows the lever;
   left between gears for a second it means neutral. Logitech's shifter on a G29 or G923 (PlayStation version)
   is found by itself, unless one of its gears is bound in the Controllers menu. For others, set
   wheel_gears in USER\port.txt to the shifter's wheel button numbers, counted from 0, 1st gear first
   and reverse last: wheel_gears = 12, 13, 14, 15, 16, 17, 18. wheel_gears = off turns it off. The
   game shifts one gear at a time, and holds a slow car in 3rd until it is fast enough for 4th.

   3D sound: the game's Audio Mode D3D/EAX (Options, Audio; a new USER folder starts with it). The
   sounds the game places in 3D are played around you, on every speaker Windows is set up for
   (stereo, quad, 5.1 or 7.1), with the reverb of where you are driving (tunnels, town, open road), as
   the original did with a 3D sound card with EAX; nothing needs installing. The music and the sounds
   the game mixes itself stay on the front speakers. USER\port.txt: sound_3d, sound_channels.

4. SAVES AND LOG

   Settings, records and saved games are kept in the USER folder beside nfs4.exe, with the log
   (nfs4.log). The game folder is never written to. USER\port.txt holds the port's own options.

   To update, unzip the new version over the old folder, or copy the old USER folder into the new one.

NEEDS: Windows 10 or later (64-bit), a graphics card with OpenGL 2.1.

Need for Speed: High Stakes is (c) Electronic Arts. This project is unaffiliated with Electronic Arts.
The Modern Patch is by VEG. This project's code is under the MIT licence (LICENSE.txt); the libraries
it uses are listed in THIRD_PARTY_NOTICES.md and LICENSES\.

By Onur BUYUKCAGLAR, with Anthropic Claude AI assistance.
