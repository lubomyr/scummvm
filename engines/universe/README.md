# Universe engine (unofficial)

An unofficial port of *Universe* (Core Design, 1994, Amiga floppy version) to ScummVM.

**This engine is not part of ScummVM and is not meant to be submitted to it.** Most of its code
and the analysis behind it were made with AI (Claude), which the ScummVM guidelines
(`AI-GUIDELINES.md`) do not allow for contributions. Please do not report its bugs to ScummVM.

It needs the original game files and is licensed under the GPLv3 or later, like ScummVM.

## Use

- Click to walk, click twice to run. The arrow keys walk too.
- Right click (or Space, or Return) opens the panel with the actions and the inventory. Choose an action, then a thing in the scene. Right click again goes back.
- Games are saved and loaded in the ScummVM menu (Ctrl+F5 or the disk icon of the panel), but not while something is happening, such as a speech or an open terminal.
- Page Up and Page Down switch between scenes. In the debugger console: `scene <number> [entrance]`, `music <number>`, `objects`.
- The disk icon opens the ScummVM menu.
- `--boot-param=<number>` starts in a scene. `--boot-param=0` saves a picture of every scene to the current folder and quits.

## Known differences from the original

- The speed of walking and of animations differs from the Amiga (noticed in the first scene). To be looked at once the rest works.
- After Boris dies, the original goes back to the title. Here the player can load a game, or go on from where Boris entered the scene.
- A click on an exit always leads through it. In the original, Boris can stop a few pixels before it.
- If the route finding of the original gives up at an obstacle, another one finds the way.

## State

- Work: backgrounds and their moving parts, animations, music, walking, texts, actions, inventory, terminals, dialogues, saved games. The way from the start (scene 2) through the asteroids (scene 1) over the bridge to the street (scene 3), past the robot (scene 4) through the house (scene 5) out of its window (scene 6) and away in the car (scenes 7 to 9) can be played.
- Missing: sound effects, the intro, and the logic of the scenes after the flight from the car park (scene 15, and the planets in scenes 10 and 11). An action that is not rewritten yet does nothing.
- The keypad in the car (scene 8) asks for a number from the printed manual of the game, like the original.
- The map in the car (scene 9) opens later in the story. With `--boot-param=9` it can be tried at once.
