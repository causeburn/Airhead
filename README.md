# Airhead!

A bounce-and-steer game for the Shanling Q2 running [Q2 Pod](https://github.com/DiamondBond/q2-pod).
Bounce up an endless shaft from platform to platform. But beware! Miss one platform and you might recover, but fall too far and Szath-Zog'r is waiting for its crunchy snack, you!

![Airhead!](docs/banner.png)

![Choosing a hero](docs/screens.png)

## Install

1. Download [airhead.zip](release/airhead.zip) (click **Download raw file** on that page) and unzip it. It holds one folder, `.airhead` (the dot makes it hidden on Mac and Linux).
2. Plug the Q2 into your computer and copy `.airhead` to the **root** of the microSD card.
3. Eject, then open **Library → Games → Airhead!**

## Controls

| Control | Title screen | In the game |
| --- | --- | --- |
| Return (top) | Quit to the Q2 | Move up (hold) |
| Play/Pause | Sound: all, effects only (no music), muted (the speaker button: green, amber, red) | Move down (hold) |
| Previous / Next | Pick a hero | Move left / right (hold) |
| Drag a finger | | Steer any way |
| Centre (or tap) | Play | Pause (then Return to give up) |
| Centre / Return on Game Over | Play again with the same hero / back to the title | |
| Hold Return + Centre | Quit (Q2 Pod's own game exit) | Quit |

Sound plays through the headphone jack or a USB DAC (not Bluetooth yet): music during a run (it picks up where it left off), a bounce on every landing, a chime on level-up, and an "oh no!" and a crunch when the monster gets you.

## How it plays

You bounce on your own. Steer so you're over the next platform when it comes down to you.
Miss, and the monster opens wide and snaps you up.
The shadow under you grows as you get close. Every platform is a floor, and every 100 floors a
rainbow platform takes you up a level, where platforms get smaller and new kinds join in:
drifting (green), crumbling (purple, shrinks once you land), and tiny (yellow).
Plain platforms change colour every 20 floors, and each level brings more small ones.
From floor 200, once in every 50 floors, a small black platform with a red X turns up beside
the real one. Land on it and the monster gets you.

Every 100 floors you reach unlocks the next of the 12 heroes (MISO, CLOH, ALYS, DUHG, NORI, ALIX,
STEL, IKEE, SHAN, ISLA, MISH and ALBA, each with a name tag), waiting on the start screen.
The bar at the bottom counts to the next unlock: blue, then flickering with lightning from
the 30th floor of each hundred, then glowing red and crackling from the 60th.

Your music keeps playing. Your best floor and heroes are saved in `.airhead/userdata/`.

## Building

`./build.sh` makes `dist/airhead.zip`. It needs Python 3 with Pillow, ffmpeg (for the sounds), clang, ld.lld and zip.
The game has no libraries: it talks to the Q2 with raw system calls (`src/q2.c`).
`tests/run.sh` (after `./build.sh`) builds `src/host.c`, a PC preview that plays a run with a bot and
writes screenshots to `build/shots/`, and runs the regression tests in `tests/`.

Credits: mechanics from OBONO's Hopper for Arduboy (MIT); Q2 start-up code from Diamond Bond's
Buddy (MIT); Pixuf font by erytau (CC BY 4.0). See LICENSE.
