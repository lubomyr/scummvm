# Universe (Amiga): функції рушія, які викликають сцени

Виклик: `jsr зсув(a6)`, таблиця переходів на початку `CODE.PRG`.
K = прочитано в коді, P = припущення.

| Зсув | Адреса | Назва | Викликів / сцен | Що робить | |
|---|---|---|---|---|---|
| `$24` | `$3514` | `random` | 182 / 38 | -> d0: 32 random bits | K |
| `$2a` | `$19e4` | `testFlag` | 142 / 38 | d0 = flag (negative: inverted test) -> d0 = -1/0 | K |
| `$18` | `$5724` | `spawnObject` | 133 / 36 | a0 = definition, d0,d1 = x,y; result in lastObject | K |
| `$ba` | `$1a68` | `changeScene` | 109 / 43 | d0 = scene number; does not return | K |
| `$3c` | `$6fa0` | `findObject` | 95 / 35 | d0 = frame number -> a1 = object showing it | K |
| `$c` | `$19a8` | `setFlag` | 83 / 34 | d0 = flag (negative: clear it) | K |
| `$192` | `$8d84` | `heroSay` | 48 / 22 | text number in textId; waits for the end | K |
| `$c0` | `$8816` | `runHotspotAction` | 47 / 24 | d0 = action record number; -> d0 = 0 done, -1 not in the area | K |
| `$150` | `$1868` | `spawnSceneObjects` | 42 / 17 | creates objects from the scene object list | K |
| `$90` | `$2082` | `unpackRNC` | 38 / 17 | a0 = source, a1 = destination | K |
| `$23a` | `$5f6a` | `queueSpeech` | 36 / 19 | d0 = flag for "only once" (negative: always), a1 = list of texts | K |
| `$16e` | `$2b02` | `stampObjectMasks` | 29 / 10 | puts masks of flagged objects into the depth mask | P |
| `$1fe` | `$b79c` | `playMusic` | 27 / 18 | d0 = tune number | K |
| `$180` | `$19ca` | `clearFlag` | 25 / 11 | d0 = flag | K |
| `$de` | `$8102` | `wait20Frames` | 24 / 8 |  | K |
| `$1ce` | `$182e` | `screenOff` | 23 / 9 | bitplanes off after the next frame | K |
| `$48` | `$7ef6` | `approxDistance` | 21 / 14 | d0,d1 - d2,d3 -> d0 = max + min/2 | K |
| `$102` | `$9dbc` | `drawTextBox` | 21 / 3 |  | P |
| `$18c` | `$2850` | `copyBackground` | 20 / 13 | work screen to the second screen and the clean copy | K |
| `$6c` | `$9970` | `dialogOpen` | 19 / 14 |  | P |
| `$72` | `$71b8` | `dialogPalette` | 19 / 14 | switches copper colours for the panel | P |
| `$78` | `$99aa` | `dialogShowChoices` | 19 / 14 | up to 4 choices, each guarded by a flag | K |
| `$7e` | `$9626` | `dialogStart` | 19 / 14 |  | P |
| `$f6` | `$3020` | `waitFrame` | 18 / 6 |  | K |
| `$240` | `$5f84` | `queueSpeechDelayed` | 17 / 8 | as queueSpeech, player input blocked meanwhile | K |
| `$96` | `$2894` | `loadPalette` | 16 / 6 | builds the copper list from the scene palette | K |
| `$cc` | `$1df8` | `gameOver` | 15 / 13 | d2 = text number, a0 = object; stops music, clears screen | P |
| `$60` | `$8c72` | `showText` | 13 / 8 | text number in textId; waits for a click | K |
| `$17a` | `$7e92` | `inventoryAdd` | 13 / 10 | d0 = item (long); 50 slots | K |
| `$11a` | `$aeda` | `showPanel` | 12 / 8 |  | P |
| `$1da` | `$2daa` | `scrollObjects` | 12 / 4 | d0,d1 = shift for all objects | K |
| `$f0` | `$5576` | `waitBlitter` | 11 / 3 |  | K |
| `$114` | `$7524` | `waitButtonsReleased` | 11 / 4 |  | K |
| `$156` | `$1364` | `clearScreen` | 11 / 5 |  | K |
| `$19e` | `$371c` | `unpackSprites` | 11 / 4 | a0 = SP data, a1 = destination | K |
| `$144` | `$1388` | `swapBuffers` | 10 / 8 |  | K |
| `$14a` | `$3566` | `setScreenPointers` | 10 / 9 |  | K |
| `$1d4` | `$1838` | `redrawAndScreenOn` | 10 / 5 |  | K |
| `$1e0` | `$5302` | `drawHero` | 10 / 8 | with scaling by depth | K |
| `$5a` | `$d94` | `gameTick` | 9 / 5 | one full frame of the game | K |
| `$198` | `$2ed4` | `mirrorBackground` | 9 / 5 | a0 = list of areas | K |
| `$24c` | `$88c4` | `restoreHeroUpdate` | 9 / 6 |  | K |
| `$138` | `$7224` | `resetCursor` | 8 / 4 | cursor 1 | K |
| `$1ec` | `$3188` | `copyImageToScreen` | 8 / 3 |  | K |
| `$20a` | `$2a50` | `drawTilesWide` | 8 / 2 | tile map with 16-bit numbers | K |
| `$13e` | `$760c` | `closePanel` | 7 / 5 |  | K |
| `$1b6` | `$346a` | `readKeyboard` | 7 / 3 |  | K |
| `$12` | `$8038` | `removeFromList` | 6 / 6 |  | P |
| `$fc` | `$74bc` | `actionPressed` | 6 / 3 | space/return/mouse/joystick -> d0 | K |
| `$282` | `$75ae` | `getClick` | 6 / 3 | -> d0 = 0 none, -1 or -2 | K |
| `$2ca` | `$1ce4` | `resetLoadBuffer` | 6 / 6 |  | P |
| `$30` | `$1a42` | `toggleFlag` | 5 / 2 | d0 = flag -> d0 = new state | K |
| `$1c8` | `$7eb4` | `inventoryRemove` | 5 / 5 | d0 = item | K |
| `$174` | `$7df0` | `heroStandIdle` | 4 / 2 |  | P |
| `$1c2` | `$561e` | `restoreBackground` | 4 / 3 | erases objects from the screen | K |
| `$1f2` | `$1850` | `screenOn` | 4 / 2 |  | K |
| `$1e` | `$72a4` | `blitPlanes` | 3 / 2 |  | K |
| `$d2` | `$5e9e` | `heroUpdateNormal` | 3 / 3 | walking, zones, exits | K |
| `$e4` | `$7470` | `panelPalette2` | 3 / 3 |  | P |
| `$ea` | `$71dc` | `resetCursorPanel` | 3 / 3 |  | P |
| `$108` | `$7884` | `printText` | 3 / 3 | a0 = text | K |
| `$120` | `$72da` | `drawPortrait` | 3 / 3 |  | P |
| `$132` | `$9262` | `setCursor` | 3 / 3 | d0 = cursor number | K |
| `$168` | `$7246` | `flashCursor3` | 3 / 2 | 30 frames | K |
| `$1bc` | `$498e` | `drawObject` | 3 / 2 |  | P |
| `$258` | `$185c` | `screenOnHighlight` | 3 / 1 | BPLCON0 = $4200 | P |
| `$162` | `$7230` | `flashCursor2` | 2 / 2 | 30 frames | K |
| `$36` | `$a7da` | `openTerminal` | 2 / 2 |  | P |
| `$4e` | `$8df6` | `prepareTextArea` | 2 / 1 |  | P |
| `$84` | `$690a` | `directionFromVector` | 2 / 2 | (d0,d1)-(d2,d3) -> direction | K |
| `$9c` | `$3034` | `fadeIn` | 2 / 2 |  | P |
| `$222` | `$3046` | `fadeInNow` | 2 / 2 |  | P |
| `$a2` | `$2984` | `drawTiledBackground` | 2 / 1 |  | K |
| `$186` | `$39f4` | `mirrorSpriteFrame` | 2 / 1 | d0 = frame | K |
| `$210` | `$16b8` | `scrollScreenHorizontal` | 2 / 1 | next room of a wide scene | P |
| `$216` | `$70dc` | `hideHardwareSprites` | 2 / 2 |  | P |
| `$21c` | `$1510` | `drawAnimations` | 2 / 2 | a0 = list | K |
| `$2a0` | `$7144` | `updatePanel` | 2 / 1 |  | P |
| `$2c4` | `$2044` | `restartMusic` | 2 / 2 |  | K |
| `$1f8` | `$7ed4` | `inventoryHas` | 1 / 1 | d0 = item -> d0 = -1/0 | K |
| `$6` | `$31b6` | `fatalError` | 1 / 1 | flashes the screen forever | K |
| `$d8` | `$8cd0` | `drawTextFrame` | 1 / 1 |  | P |
| `$1e6` | `$622e` | `storeHeroPosition` | 1 / 1 |  | K |
| `$22e` | `$2aea` | `initCopperTail` | 1 / 1 |  | P |
| `$252` | `$e34` | `drawFrame` | 1 / 1 |  | K |
| `$264` | `$2052` | `callHook1` | 1 / 1 |  | K |
| `$26a` | `$205e` | `callHook2` | 1 / 1 |  | K |
| `$288` | `$33f6` | `readArrowKeys` | 1 / 1 |  | K |
| `$28e` | `$477c` | `updateObjects` | 1 / 1 |  | K |
| `$2a6` | `$74e0` | `actionOrCancelPressed` | 1 / 1 |  | K |
| `$2ac` | `$cec` | `restartGame` | 1 / 1 |  | K |
| `$2be` | `$1f0e` | `resetCopper` | 1 / 1 |  | K |
| `$2d0` | `$b86a` | `stopMusic` | 1 / 1 |  | K |
| `$2b2` | `$9ffc` | `loadSavedGame` | 1 / 1 |  | P |
| `$a8` | `$3170` | `drawBackground` | 0 / 0 |  | K |
| `$b4` | `$1612` | `gotoNeighbourScreen` | 0 / 0 |  | K |
| `$1aa` | `$4752` | `project` | 0 / 0 | d0,d1 at depth d7 -> screen x,y | K |
| `$10e` | `$7512` | `clearInput` | 0 / 0 |  | K |
| `$126` | `$7fb6` | `getText` | 0 / 0 | d0 = number (bit 15: scene text) | K |
| `$270` | `$580c` | `clearObjects` | 0 / 0 |  | K |
| `$234` | `$5828` | `removeSceneObjects` | 0 / 0 |  | K |

## Структура об'єкта (62 байти)

Герой - перший об'єкт, за ним ще 31.

- `+0` frame
- `+2` x
- `+4` y
- `+6` depth
- `+8` dx
- `+10` dy
- `+16` update
- `+20` flags
- `+26`, `+34`, `+42` власні дані підпрограми об'єкта
- `+50` позиція в списку об'єктів сцени

## Змінні рушія (зсув від a5)

- `4` joyFire
- `7` mouseLeft
- `8` mouseRight
- `15` panelOpen
- `34` inputBlocked
- `40` musicVolume
- `76` frameCounter
- `78` lastKey
- `106` heroScreenX
- `108` heroScreenY
- `132` musicOverride
- `198` hookEachFrame1
- `202` hookEachFrame2
- `1370` api
- `1440` sceneNumber
- `1452` scrollX
- `1454` scrollY
- `1458` screenNumber
- `1556` textId
- `1564` delayFrames
- `1626` entranceNumber
- `1814` freeMemory
- `1822` paletteData
- `1826` tiles
- `1830` tileMasks
- `1834` tileMap
- `1846` drawScreen
- `1866` heroX
- `1870` heroY
- `1874` heroDepth
- `1886` spriteTableEnd
- `1890` lastObject
- `1902` objectList
- `1930` exitTable
- `1938` exitZones
- `1942` behindZones
- `1954` panelUpdate
- `1970` objectDefs
- `1974` hotspots
- `1978` sceneTexts
- `1994` delayedCall
- `2006` actionRecords
- `2010` currentAction
- `2062` dialogs
- `2110` sceneData
- `2130` triggers
- `2154` heroUpdateSaved
- `5242` hero.frame
- `5244` hero.x
- `5246` hero.y
- `5248` hero.depth
- `5258` hero.update
