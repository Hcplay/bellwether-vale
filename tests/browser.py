"""Run the compiled game with Chromium and Playwright. See web/README.md."""
import argparse
import functools
import http.server
import os
from pathlib import Path
import shlex
import threading

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
CAMPAIGN = (ROOT / "tests/campaign.mjs").read_text().rstrip().rstrip(";")
SAVE = "JSON.parse(localStorage.getItem('vale-resume-v1'))"


class StaticFiles(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def expose_engine(route):
    # The test's HTTP response is the only place the module becomes a global.
    response = route.fetch()
    body = response.text().replace("native = await factory", "native = window.vale = await factory")
    route.fulfill(response=response, body=body)


def start(page):
    page.click("#play")
    page.wait_for_function("""!document.querySelector('#hud').hidden ||
                            document.querySelector('#play').textContent==='Try again'""", timeout=90000)
    assert page.locator("#hud").is_visible(), page.locator("#status").text_content()
    page.wait_for_function("document.querySelector('#objective').textContent.length>0")


def test_route(browser, url, seed):
    page = browser.new_page(viewport={"width": 960, "height": 540})
    errors = []
    page.on("pageerror", lambda err: errors.append(str(err)))
    page.on("console", lambda msg: print(msg.text, flush=True)
            if msg.type == "error" or msg.text.startswith("Campaign") else None)
    page.route("**/game.mjs*", expose_engine)
    # A compatible save fixes the route, while leaving all objectives incomplete.
    page.add_init_script(f"""
      localStorage.setItem("vale-resume-v1",JSON.stringify({{
        route:{seed},data:[0,0,12.8,0,-.03,100,3,0,0,0,0,0,0,40,0,0],position:false
      }}));
      localStorage.setItem("vale-options",JSON.stringify({{resolution:"320 × 180"}}));
    """)
    page.goto(url)
    start(page)
    assert page.evaluate(SAVE + ".route") == seed
    # Run fixed ticks synchronously, with no second animation loop in the background.
    page.evaluate("() => {window.requestAnimationFrame=()=>0}")
    page.evaluate("() => (" + CAMPAIGN + ")(window.vale)")
    assert not errors, errors
    page.close()


def test_controls(browser, url):
    page = browser.new_page(viewport={"width": 844, "height": 390}, is_mobile=True, has_touch=True)
    errors = []
    page.on("pageerror", lambda err: errors.append(str(err)))
    page.goto(url)
    page.evaluate("""() => {
        localStorage.setItem("vale-resume-v1", JSON.stringify({
          data:[0,0,12.8,0,0,100,3,0,0,1],position:false
        }));
    }""")
    page.reload()
    assert page.locator("#play").inner_text().lower() == "continue"
    page.tap("#options")
    page.uncheck("#auto-full")
    page.select_option("#difficulty", label="Story")
    page.tap("#back")
    start(page)
    page.wait_for_function(SAVE + ".data.length===16")
    assert "flame" in page.inner_text("#objective").lower()
    assert all(page.locator("#" + name).is_visible()
               for name in ("attack", "jump", "guard", "dodge", "map", "heal", "pulse"))
    page.tap("#map")
    for selector in ("#track-vow", "#chart"):
        bounds = page.locator(selector).bounding_box()
        assert bounds and bounds["y"] + bounds["height"] <= 390, bounds
    page.tap("#track-vow")
    page.wait_for_selector('#path[data-vow="true"]')
    record = page.evaluate(SAVE)
    assert record["tracking"]
    page.tap("#pause")
    page.reload()
    start(page)
    page.wait_for_selector('#path[data-vow="true"]')
    assert page.evaluate(SAVE + ".route") == record["route"]
    assert page.locator("#difficulty").input_value() == "Story"
    page.tap("#pause")
    page.tap("#options")
    page.tap("#new-game")
    page.tap("#cancel")
    page.tap("#options")
    page.tap("#new-game")
    page.tap("#accept")
    page.wait_for_function("document.querySelector('#play').textContent==='Begin journey'")
    start(page)
    page.wait_for_function(SAVE + "?.data.length===16")
    different = page.evaluate(SAVE + ".route") ^ record["route"]
    assert different & 7 and different & 24 and different & 96
    assert not errors, errors
    page.close()
    print("Touch controls, save migration, map tracking, settings, reload and new journey passed.", flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("seeds", type=int, nargs="*", default=[i + 40 * (i % 4) for i in range(8)])
    parser.add_argument("--skip-controls", action="store_true")
    parser.add_argument("--controls-only", action="store_true")
    args = parser.parse_args()
    files = functools.partial(StaticFiles, directory=str(ROOT / "dist"))
    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), files) as server, sync_playwright() as pw:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = "http://127.0.0.1:%d/" % server.server_port
        flags = os.getenv("FLAGS", "--use-angle=swiftshader --enable-unsafe-swiftshader")
        browser = pw.chromium.launch(args=shlex.split(flags) + ["--disable-dev-shm-usage"])
        try:
            if not args.controls_only:
                for seed in args.seeds:
                    print("Testing route", seed, flush=True)
                    test_route(browser, url, seed)
            if not args.skip_controls:
                test_controls(browser, url)
        finally:
            browser.close()
            server.shutdown()


if __name__ == "__main__":
    main()
