# Universe engine (unofficial)

An unofficial port of *Universe* (Core Design, 1994, Amiga floppy version) to ScummVM.

**This engine is not part of ScummVM and is not meant to be submitted to it.** Most of its code
and the analysis behind it were made with AI (Claude), which the ScummVM guidelines
(`AI-GUIDELINES.md`) do not allow for contributions. Please do not report its bugs to ScummVM.

It needs the original game files and is licensed under the GPLv3 or later, like ScummVM.

## Use

- Click to walk, click twice to run. The arrow keys walk too.
- Right click (or Space, or Return) opens the panel with the actions and the inventory. Choose an action, then a thing in the scene. Right click again goes back.
- Games are saved and loaded in the ScummVM menu (F5, Ctrl+F5 or the disk icon of the panel), but not while something is happening, such as a speech or an open terminal.
- Page Up and Page Down switch between scenes. In the debugger console: `scene <number> [entrance]`, `music <number>`, `objects`.
- The files contain English, French, German and Italian. ScummVM asks for the language when the game is added, and it can be changed later in the settings of the game. Saved games work in all of them. On the command line: `--language=<en|fr|de|it>`.
- The CD32 version can be added with the files of its CD. Its music are the audio tracks of the CD, `track02` to `track24` (WAV, or FLAC, Ogg Vorbis or MP3 if ScummVM supports them), in the extra path of the game or next to its files. Without them it plays, but silently. Its data are put into the layout of the floppy version when they are loaded (`cd32.cpp`), so both share the logic of the scenes.
- The floppy version plays these tracks too if it finds them in the same places. Without the extra path, its own music is back.
- DOS version: it is detected by `UNIVERSE.EPF` and `UNIVERSE.EXE`, and needs no files of the Amiga versions. The scenes use the same code. `dos.cpp` puts the data of its scenes and its program in the order of the Amiga version with the tables in `dos_tables.h`, `dosgraphics.cpp` reads the archive and its 256 color pictures. Its own music and sounds are in a file that was not available (`SOUND.EXE`), so the music of the Amiga version is played if its files (`BLOCK*.NP`), or the tracks of the CD32 version, are next to the game or in the extra path. Without them, it is silent. `dosstory.cpp` shows the introduction, the book and the credits, which have other files there. The two flights that the floppy version lacks are shown where the CD32 version has them. Their files are in the archive, but the DOS program itself does not seem to use them.
- `--boot-param=<number>` starts in a scene. `--boot-param=0` saves a picture of every scene to the current folder and quits.

## Known differences from the original

- The language is chosen in ScummVM and not in a menu at the start.
- After Boris dies, the original goes back to the title. Here the player can load a game, or go on from where Boris entered the scene.
- A click on an exit always leads through it. In the original, Boris can stop a few pixels before it.
- If the route finding of the original gives up at an obstacle, another one finds the way.

## State

- Work: backgrounds and their moving parts, animations, music, walking, texts, actions, inventory, terminals, dialogues, saved games. The way from the start (scene 2) through the asteroids (scene 1) over the bridge to the street (scene 3), past the robot (scene 4) through the house (scene 5) out of its window (scene 6) and away in the car (scenes 7 to 9) to the vision of the Baron (scene 15) and the talk with Snorglat (scene 12) can be played. After it, the car can fly to the planets, and the volcanic planet (scene 11, where the droid is found) and the planet with the hermit (scene 10) can be played, too. The crystals from there pay Snorglat for the way to the Wheelworld (scenes 14 and 37), where Boris can fly between the landing bays (scene 16) and walk along the Arcway (scene 17) to the Wheelstreet (scene 18), the Kaleev Way (scene 19), its bar with two arcade machines (scene 20), the chase of the packers (scene 22) and the bridge over the monorail (scene 23) to the roof of the space port (scene 24), its departure lounge (scene 25), the shuttle (scene 21), the lounge of the liner (scene 40), its decks (scene 41) and cabins (scene 42), the explosion there (scene 44) and the launch bay (scene 43), from which Boris flees. After the vision of the fleet (scene 52), the second car (scene 45) can fly to a ship that stops it and swallows it (scene 55) and to other planets. On one of them, Boris finds a way into the crawler of the Mekalien (scene 46) and meets its pilot (scene 47). On another, a shrine opens a portal (scene 48) to an abandoned city (scene 49) with a temple, where the power gem is (scene 50). On the bridge of the ship that swallowed the car, Boris meets the leader of the rebels, and is sent down to Coros (scene 51). Two smugglers take the car on the landing pod there (scene 26), and Doshiv waits on the promenade (scene 27). The cloaking device hides Boris from the sentinels at its end (scene 28), behind which the Baron waits (scene 29). With his chip, a droid in the back street (scene 30) opens the way below the city. The passages there (scene 31) lead past more droids to a giant lizard, which has to get rid of the last one, and out to the roof of the citadel (scene 33), where he makes the droids in front of the prison (scene 34) destroy each other. In the courtyard (scene 35), the leader of the rebels gives him his glove for the fight with the Emperor in front of the temple (scene 36). The ending follows (scene 57), after which Boris finishes his book, and the credits follow (Escape leaves them). Then the game returns to the launcher.
- The intro with the book is shown before a new game. A click or Space turns the page, Escape starts the game. The language is not asked for there as in the original, but chosen in ScummVM.
- The Amiga version has no sound effects, only music. It gets quieter and louder together with the picture when the scene changes.
- The story can be followed to its end, but the game has only been tested in parts. An action that is not rewritten yet does nothing.
- Below the ship of Snorglat (scene 14), steer the car with the arrow keys or by holding the left button, and close the claw with the right button.
- The keypad in the car (scene 8) asks for a number from the printed manual of the game, like the original.
- The arcade machines in the bar (scene 20) are played with the mouse. Q or Escape leaves them.
- The game on the console of Boris' cabin (scene 42) is played with the arrow keys or by clicking where to go. Q or Escape leaves it.
- The car in the chase (scene 22) is steered with the mouse or the arrow keys, and shoots while the left button is held.
- With `--boot-param=9` the game starts in the car (scene 9), where the map can be tried at once.
