# Iron Bastion · Bellwether Vale — The Last Flame

A first-person fantasy adventure for desktop and mobile browsers, built with C++17, WebAssembly and WebGL 2.

## Start a journey

Open the standalone HTML in a WebGL 2 browser or serve the contents of `dist/` from a static host. Select **Begin journey** and follow the road to the Keeper. On a phone, play in landscape. Settings let you switch between Story, Knight and Eclipse at any time.

Take the pilgrim flame, recover two seals, silence the Hollow Cantor and relight the northern beacon. Beyond the gate, meet Aldric, free the shrines, find a relic, lift the mire curse and claim the Spire’s Crown. The last two bosses have alternative paths to victory.

Each campaign also assigns one optional **vow** in each chapter. Open the field map and select **Track vow** to switch the compass to its teal marker. Fulfil it before leaving the chapter for 15 maximum health, full healing, a charged bell and 600 points. Finishing a vow returns the compass to the main quest. New journeys change the route and both personal assignments.

| Action | Desktop | Touch |
| --- | --- | --- |
| Move and sprint | WASD, hold Shift | Drag on the left, push fully forward to sprint |
| Look | Click the scene to capture the mouse, or use arrows | Drag on the right |
| Attack and guard | Left and right mouse buttons, or J and F | Hold attack or shield |
| Jump and dodge | Space and Q | Jump and dodge buttons |
| Interact | E | Context button |
| Heal and ring bell | H and R | Flask and bell |
| Field map and pause | M and Esc | Map and pause buttons |

Face a spell and guard to reflect it. Time a guard to stagger a knight. Dodge out of hostile circles. Attacks and parries charge the bell. Ring it at full charge to heal 24 health, interrupt nearby foes and dispel spells.

Progress lives in this browser. Rest at the hearth or a Citadel fire to set a checkpoint. In combat or after defeat the game resumes at a refuge. Use **Settings → Return to refuge** if you get stuck. **New journey** replaces the current save after confirmation.

## Build and test

With Emscripten 4.0.21 and Python 3 active, run these commands at the repository root.

```sh
bash web/build.sh Bellwether-Vale.html
python3 web/verify_dist.py
python3 -m http.server 8080 --directory dist
```

Visit http://localhost:8080. The optional build argument produces a standalone copy for offline play. See [browser build notes](web/README.md) for testing and deployment. See [the license](LICENSE) and [asset credits](web/CREDITS.txt) for the terms covering the game and its dependencies.
