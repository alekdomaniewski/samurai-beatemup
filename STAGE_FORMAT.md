# stage.txt

The game loads the level from `stage.txt` each time a new game starts.

```
<stage width> <number of objects>
<type> <x> <y>
<type> <x> <y>
...
```

All values are integers separated by spaces or new lines. Comments are not supported.

| Type | Object | HP |
|------|--------|----|
| 0 | Rock, blocks the player but not the enemies | - |
| 1 | Charger (lizard) | 30 |
| 2 | Small dragon, shoots fireballs | 40 |
| 3 | Demon | 20 |
| other | Chaser, drawn with the samurai sprites (not used in the default stage) | 40 |

- `x` is the horizontal position from the left end of the stage, `y` is where the object touches the ground.
  A bigger `y` is closer to the camera.
- The player starts at x = 100, y = 350 and can walk between y = 230 and y = 470.
  Enemies stay between y = 340 and y = 470.
- The stage is won by defeating all enemies and walking to within 50 pixels of the right end.
- The stage can have up to 200 objects. If the file lists fewer objects than the first line says, the game
  prints a message and uses the ones it found.
- If the file is missing or the first line is invalid, the game starts an empty stage 3000 pixels wide.

Example, a stage 1000 pixels wide with a rock and a demon:

```
1000 2
0 300 400
3 600 400
```
