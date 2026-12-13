# Browser build notes

The browser entry point is `index.html`. The JS modules handle controls, Web Audio, the field map, settings and local saves. The WebAssembly engine owns collision, combat, progression, rendering and checkpoint restoration.

## Build

Activate Emscripten 4.0.21, then run the following from the repository root.

```sh
bash web/build.sh Bellwether-Vale.html
python3 web/verify_dist.py
python3 -m http.server 8080 --directory dist
```

The optional output path creates a portable HTML containing the game, art, font, music and licenses. Some mobile file viewers block scripts. Use the hosted version in a WebGL 2 browser in that case. Saving a local file depends on browser storage support.

The build reads the original compressed assets in `web/payload`, replaces the shader entries with `web/shaders`, and writes `dist/world.bin`. All versioned imports use a common fingerprint to keep browser code, engine and data in sync. After editing JS, CSS, HTML or GLSL, use `python3 web/bundle.py Bellwether-Vale.html` to repackage an existing build. Recompile after editing C++ or the bridge. To regenerate the asset input from the full original asset tree, install FFmpeg and use `python3 web/package_assets.py assets web/payload`.

## Automated checks

```sh
python3 -m pip install playwright
python3 -m playwright install chromium
python3 tests/browser.py
```

The test runner serves the built files on a loopback port. It exposes the engine only in a test response and loads eight campaigns covering all road variants and all eight vows. It uses the save API to approach objectives on valid ground and the normal fixed-step input API for movement, interaction, combat and checkpoints. Rendering is skipped during accelerated simulation. The controls test uses a touch viewport, an older save, reloads and the new journey confirmation. To isolate a failure use `python3 tests/browser.py 0 --skip-controls` or `python3 tests/browser.py --controls-only`. The optional `FLAGS` environment variable overrides Chromium graphics flags.

## Saves

The local storage record `vale-resume-v1` accepts old 10-number saves and current 16-number saves. The route uses three bits for the flame, Cantor and beacon positions, two for the Vale vow and two for the Citadel vow. This gives 128 combinations. An explicit new journey selects a different road and different vows. Multiple players may draw the same combination. Saves are local to the browser origin and do not require an account.

## Hosting

Publish the contents of `dist/` together, with JavaScript MIME types for `.mjs`. The game works in a subdirectory. The repository workflow builds on matching pushes to `main`, uploads a static artifact and updates `web-release`, retaining the existing CNAME. Keep host settings and secrets out of the source tree.
