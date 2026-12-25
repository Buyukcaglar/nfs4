Need for Speed: High Stakes - native PS Vita port, v1.0.4
https://github.com/Buyukcaglar/nfs4

NFS4-v1.0.4-PSVita-nodata.vpk is the program only. It is made from a translation of the game's own
program and contains none of the game's data: you need your own copy of Need for Speed: High Stakes
(or Road Challenge) on a PC disc and the free Modern Patch v0.1.0 by VEG (https://veg.by).

NEEDS: a PS Vita or PlayStation TV with HENkaku/Enso and VitaShell, about 550 MB free on ux0:.

1. INSTALL THE PACKAGE

   Copy the .vpk to the Vita (VitaShell's FTP or USB) and install it with VitaShell. The bubble is
   "Need for Speed: High Stakes" (title ID NFS400001).

2. COPY THE GAME FILES (once)

   Make a game folder on a PC: the game with the Modern Patch v0.1.0 applied (see the README on the
   project page: import_disc.py makes it from the disc or a disc image). Copy these from it to
   ux0:data/NFS4/GAME/ :
       nfs4.exe   nfs4.ini   data   savedata
   (about 500 MB). Updating the package later keeps them.
   Official add-on cars: add them to the game folder on the PC (import_disc.py cars, see the README on
   the project page), then copy data and savedata again.

   The first start compiles the shaders on the Vita if the build carries none; that needs
   ur0:data/libshacccg.suprx (the usual ShaRKF00D install).

3. CONTROLS

     left stick  steer            R  gas      square  brake
     rear touch, right half  handbrake        triangle / cross  shift up / down
     circle  camera               L  reset car       rear touch, left half  horn
     D-pad down / up  spike strip / lights
     Select  look behind          Start  pause
     In the replay after a race, triangle hides or shows the results.
   In the menus: D-pad to move, cross to choose, circle to go back. The game's Controllers menu
   changes the race controls. Player names are typed with the system keyboard.

4. GOOD TO KNOW

   - The race runs at 960x544 in widescreen with 4x anti-aliasing and the game's graphics options
     at their highest.
   - Saves and the log (nfs4.log) are in ux0:data/NFS4/USER.
   - Quit to System returns to LiveArea.
   - Port options (anti-aliasing, rumble strength) are in USER/port.txt, explained inside.

Need for Speed: High Stakes is (c) Electronic Arts. This project is unaffiliated with Electronic
Arts. The Modern Patch is by VEG. This project's code is under the MIT licence.

By Onur BUYUKCAGLAR, with Anthropic Claude AI assistance.
