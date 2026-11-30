# Bellwether Vale in the browser

The browser build uses the original C++ engine, levels, enemies, progression, and shaders. Emscripten compiles the engine to WebAssembly and WebGL 2 draws the game. The browser uses the original recorded assets and score, with compressed audio for the web. New browser campaigns save locally on the site's origin.

## Host the game

Connect this repository to a static host. Select the `web-release` branch and publish its root directory. The branch contains the complete game and has no server-side dependencies. Connect your domain in your hosting provider after the site is running. The browser build works in a subdirectory such as `/vale/` as well.

The **Build browser game** GitHub Actions workflow rebuilds the static files and updates the branch. It also publishes a `bellwether-vale-web` artifact that you can unzip into any static web root.

## Build locally

Install and activate Emscripten 4.0.21, then run these commands from the repository root.

```sh
bash web/build.sh
python3 web/verify_dist.py
python3 -m http.server 8080 --directory dist
```

Use a browser with WebGL 2 support. Open http://localhost:8080 and press **Play**. The packed assets in `web/payload` are a build input. To regenerate them from the original Android source tree, install FFmpeg and run `python3 web/package_assets.py assets web/payload`.

On touchscreens, drag left to move and right to look. Hold the shield to guard or flick it to dodge or jump. On desktop, use WASD and click the scene to capture the mouse. Left-click attacks, and right-click or F raises the shield. E interacts, H heals, Space jumps, Q dodges, and Esc pauses. The game begins playing audio after the first click or tap.
