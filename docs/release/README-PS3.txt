Need for Speed: High Stakes - native PlayStation 3 port, v1.0.5
https://github.com/Buyukcaglar/nfs4

NFS4-v1.0.5-PS3-NFS400001-nodata.pkg is the program only. It is made from a translation of the game's
own program and contains none of the game's data: you need your own copy of Need for Speed: High
Stakes (or Road Challenge) on a PC disc and the free Modern Patch v0.1.0 by VEG (https://veg.by).

NEEDS: a PS3 with homebrew-enabled firmware (CFW or HEN) and a way to copy files to it (FTP, for
example webMAN's, or a USB stick and a file manager).

1. INSTALL THE PACKAGE

   Copy the .pkg to the PS3 and install it with Package Manager (Install Package Files). The game
   appears as "Need for Speed: High Stakes" under Game.

2. COPY THE GAME FILES (once)

   Make a game folder on a PC: the game with the Modern Patch v0.1.0 applied (see the README on the
   project page: import_disc.py makes it from the disc or a disc image). Copy these from it to
   /dev_hdd0/game/NFS400001/USRDIR/GAME/ :
       nfs4.exe   nfs4.ini   data   savedata
   (about 500 MB). Updating the package later keeps them.
   Official add-on cars: add them to the game folder on the PC (import_disc.py cars, see the README on
   the project page), then copy data and savedata again.

3. CONTROLS (DUALSHOCK 3)

     left stick  steer            R2 / L2   gas / brake (analog)
     cross  handbrake             circle  camera
     triangle / square  shift up / down
     L1  horn     R1  reset car   D-pad down / up  spike strip / lights
     Select  look behind          Start  pause
     In the replay after a race, triangle hides or shows the results.
   In the menus: D-pad to move, cross to choose, circle to go back. The game's Controllers menu
   changes the race controls. The controller rumbles with the game's force feedback. Player names
   are typed with the system keyboard.

4. GOOD TO KNOW

   - The race runs at 1920x1080 in widescreen (the view widens, the HUD keeps its shape), with the
     game's graphics options at their highest.
   - 4:3 TV: set Options > Graphics > Screen Size to 4:3. The race, menus and films then keep their
     proportions: at 480 or 576 lines the picture fills the screen; at 720p and 1080p, whose signal is
     always 16:9, it is the middle of it with black borders at the sides.
   - Saves and the log (nfs4.log) are in /dev_hdd0/game/NFS400001/USRDIR/USER.
   - Quit to System returns to the XMB.
   - Port options (anti-aliasing, filtering, rumble strength, Logitech wheels) are in USER/port.txt,
     explained inside.

Need for Speed: High Stakes is (c) Electronic Arts. This project is unaffiliated with Electronic
Arts. The Modern Patch is by VEG. This project's code is under the MIT licence; the package's
USRDIR/LICENSES lists the libraries it uses.

By Onur BUYUKCAGLAR, with Anthropic Claude AI assistance.
