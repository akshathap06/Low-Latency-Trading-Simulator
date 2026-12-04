#!/usr/bin/env python3
"""Record docs/demo.gif from the live web demo.

Serves web/ locally, drives it with headless Chromium (Playwright), captures
screenshot frames, and converts them to an optimized GIF with ffmpeg.

usage: python3 scripts/record_demo_gif.py   (after scripts/build_wasm.sh)
needs: pip install playwright && playwright install chromium; ffmpeg on PATH
"""
import functools
import http.server
import pathlib
import shutil
import subprocess
import tempfile
import threading
import time

from playwright.sync_api import sync_playwright

ROOT = pathlib.Path(__file__).resolve().parent.parent
WEB = ROOT / "web"
OUT = ROOT / "docs" / "demo.gif"
FPS = 8


def serve(directory: pathlib.Path) -> http.server.ThreadingHTTPServer:
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(directory))
    handler.log_message = lambda *a, **k: None
    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        site = pathlib.Path(tmp) / "site"
        shutil.copytree(WEB, site)
        (site / "results").mkdir(exist_ok=True)
        shutil.copy(ROOT / "docs" / "results" / "summary.json", site / "results" / "summary.json")
        httpd = serve(site)
        url = f"http://127.0.0.1:{httpd.server_address[1]}/index.html"
        frames = pathlib.Path(tmp) / "frames"
        frames.mkdir()
        n = 0

        def capture(page, seconds: float) -> None:
            # Real screenshots (not a lossy screen video) keep the chart colors exact.
            nonlocal n
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                t0 = time.monotonic()
                page.screenshot(path=str(frames / f"{n:05d}.png"))
                n += 1
                time.sleep(max(0.0, 1 / FPS - (time.monotonic() - t0)))

        with sync_playwright() as p:
            try:
                browser = p.chromium.launch()
            except Exception:  # fall back to an installed Google Chrome
                browser = p.chromium.launch(channel="chrome")
            page = browser.new_page(viewport={"width": 1200, "height": 860})
            page.goto(url)
            page.wait_for_selector("#native-table th")
            capture(page, 6.0)                                # strategy trading the live feed
            page.fill("#speed", "5")
            page.dispatch_event("#speed", "input")
            capture(page, 2.0)                                # speed it up
            page.click("#bench")                              # 10M events in-browser
            while "again" not in page.inner_text("#bench"):
                capture(page, 0.2)
            capture(page, 3.0)
            browser.close()
        httpd.shutdown()

        OUT.parent.mkdir(parents=True, exist_ok=True)
        vf = "scale=860:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=128:stats_mode=diff[p];[b][p]paletteuse=dither=none:diff_mode=rectangle"
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(FPS), "-i", str(frames / "%05d.png"),
                        "-vf", vf, str(OUT)], check=True)
        print(f"wrote {OUT} ({OUT.stat().st_size / 1e6:.2f} MB)")


if __name__ == "__main__":
    main()
