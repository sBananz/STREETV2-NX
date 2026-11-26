NBA Street Vol. 2 for Nintendo Switch (NBASV2NX)
================================================

A native Switch port of NBA Street Vol. 2 (PAL Xbox version), built from a
static recompilation of the game. It runs as homebrew (.nro): matches at the
game's full 50 FPS, in widescreen, with Switch controls and button prompts.

This package does NOT contain the game's data. You need your own copy
of the PAL Xbox disc.


WHAT YOU NEED
-------------
- A Switch running custom firmware (Atmosphere) with the Homebrew Menu.
- Your own dump of the PAL Xbox NBA Street Vol. 2 disc: default.xbe and
  the folders next to it (anim, cscripts, fe, xf, ...).
- About 7.5 GB free on the SD card: ~2.1 GB for the game files, plus ~5.2 GB
  of emulated Xbox hard disk that the game creates the first time it starts.


INSTALLING
----------
1. Copy the "nbasv2nx" folder to sdmc:/switch/ on your SD card.
   You should end up with:

     sdmc:/switch/nbasv2nx/NBASV2NX.nro
     sdmc:/switch/nbasv2nx/NBA Street Vol. 2 env.txt
     sdmc:/switch/nbasv2nx/README.txt

2. Copy your disc dump into a "game" folder next to it:

     sdmc:/switch/nbasv2nx/game/default.xbe
     sdmc:/switch/nbasv2nx/game/anim/...
     sdmc:/switch/nbasv2nx/game/xf/...       (and the other folders)

3. Start the Homebrew Menu by opening a game while holding R
   (title override). Don't use the Album: homebrew started from there
   doesn't get enough memory to run the game.

4. Pick NBA Street Vol. 2 (NBASV2NX). The first start takes a few minutes
   longer while the emulated hard disk (Partition0-5.img) is created.


CONTROLS
--------
In a match (Xbox layout by button position):

  Offense:  A shoot,  B pass,  Y and X trick moves
  Defense:  B change players,  Y steal,  X block / rebound
  L R ZL ZR       turbo (any two together: Gamebreaker)
  left stick      move;  click: turbo
  right stick     click: strategy
  +               pause

Menus use the Nintendo buttons: A to confirm, B to go back.

The on-screen button prompts and the Controller Layout screen show the
Switch buttons and a Pro Controller. Other layouts are in section 1 of
the settings file.


SETTINGS
--------
"NBA Street Vol. 2 env.txt" holds every setting, with an explanation next to
each one. The defaults are the tested ones; you don't need to change
anything. Popular changes:

- The original 4:3 picture:    remove the '#' in front of RECOMP_WIDESCREEN=0
- Show the frame rate:         remove the '#' in front of RECOMP_FPS_OVERLAY=1
- Xbox-style shoulders:        remove the '#' in front of
                               NBASV2NX_SHOULDER_TURBO=0

The game sets its own clocks while it runs (CPU 1785, GPU 768, memory
1600 MHz -- the overclock matches were tested at), even if sys-clk is
installed. Section 3 of the settings file explains how to change them.


SAVES
-----
Your saves (Be a Legend, Create-a-Baller, unlocks, settings) are ordinary
files in:

  sdmc:/switch/nbasv2nx/game/UDATA/45410027/

Deleting that folder deletes your saves. Back it up if you reinstall.
When updating to a new version, replace only NBASV2NX.nro (and the
settings file if you want the new defaults). Keep the Partition*.img
files too: the game expects its hard disk to be there.


IF SOMETHING GOES WRONG
-----------------------
- "default.xbe was not found": check the game folder layout in step 2.
- Black screen, broken textures, odd geometry or crackling audio: section 5
  (Troubleshooting) of the settings file has one switch per symptom.
- To report a bug: set RECOMP_LOG_LEVEL=info in the settings file,
  reproduce the problem, and include sdmc:/switch/nbasv2nx/NBASV2NX.log.


KNOWN ISSUES
------------
- The game runs at 50 FPS (it is the PAL version) on a 60 Hz screen, so
  every fifth frame is shown twice: a slight judder in fast motion.
- RECOMP_TEX_DXT_NATIVE=1 (faster texture loading) turns every player's
  eyes red. It is off by default.
- Not tested much yet: multiplayer with several controllers, and long
  Be a Legend runs.
